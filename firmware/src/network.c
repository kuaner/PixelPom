#include "connection.h"
#include "bing.h"
#include "pictures.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_sntp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include <stdlib.h>
#include <string.h>

/* Status bits are never consumed by a wait. Each command has just one reader. */
#define ONLINE          BIT0
#define GOT_TIME        BIT1
#define SYNCING         BIT2
#define DOWNLOADING     BIT3
#define DOWNLOAD_FAILED BIT4
#define APPLY_WIFI      BIT5
#define DISCONNECTED    BIT6
#define IP_CHANGED      BIT7
#define SYNC_NOW        BIT8
#define SYNC_DONE       BIT9
#define CHECK_PICTURE   BIT10
#define REFRESH_NOW     BIT11
#define RECONNECTED     BIT12

enum { RETRY_MS = 5000, DHCP_MS = 30000, NTP_MS = 3600000, SYNC_DISPLAY_MS = 30000,
       PICTURE_RETRY_MS = 15 * 60000, MIN_EPOCH = 1704067200 };
static EventGroupHandle_t network;
static bool started;

bool network_initialized(void) {
    return __atomic_load_n(&started, __ATOMIC_ACQUIRE);
}
static EventBits_t status(void) {
    return network_initialized() ? xEventGroupGetBits(network) : 0;
}
bool network_time(void) {
    return status() & GOT_TIME;
}
void manual_time(void) {
    if (network_initialized()) {
        xEventGroupClearBits(network, GOT_TIME);
        xEventGroupSetBits(network, CHECK_PICTURE);
    }
}
int64_t monotonic_ms(void) {
    return esp_timer_get_time() / 1000;
}
const struct tm *calendar(struct tm *out, int minutes_east) {
    time_t seconds = time(NULL);
    if (seconds < MIN_EPOCH)
        return NULL;
    seconds += 60 * minutes_east;
    return gmtime_r(&seconds, out);
}
/* The zh-CN archive rolls over at UTC+8 regardless of the display timezone. */
static int archive_date(void) {
    struct tm t;
    if (!calendar(&t, 480))
        return 0;
    return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}
bool network_ready(void) {
    return status() & ONLINE;
}
void network_status(desk_t *d) {
    EventBits_t bits = status();
    int date = archive_date();
    d->online = bits & ONLINE;
    d->ntp = date && (bits & GOT_TIME);
    d->syncing = d->online && (bits & (SYNC_NOW | SYNCING));
    d->today = date && picture_date(BING) == date;
    d->downloading = d->options.scene == BING && d->online && date &&
                     (bits & (REFRESH_NOW | DOWNLOADING));
    d->download_failed = d->options.scene == BING && date && !d->downloading &&
                         (bits & DOWNLOAD_FAILED);
}
void network_request(bool sync_now, bool refresh_wallpaper) {
    EventBits_t requests = (sync_now ? SYNC_NOW : 0) | (refresh_wallpaper ? REFRESH_NOW : 0);
    if (requests && network_initialized())
        xEventGroupSetBits(network, requests);
}
void network_set(const config_t *cfg) {
    if (!network_initialized())
        return;
    /* The station reads the latest committed settings, even after rapid saves. */
    xEventGroupClearBits(network, ONLINE | SYNCING | DOWNLOAD_FAILED |
                                  (cfg->ssid[0] ? 0 : REFRESH_NOW));
    xEventGroupSetBits(network, APPLY_WIFI | CHECK_PICTURE);
}
static void synced(struct timeval *tv) {
    if (tv->tv_sec >= MIN_EPOCH) {
        xEventGroupClearBits(network, SYNCING);
        xEventGroupSetBits(network, GOT_TIME | SYNC_DONE | CHECK_PICTURE);
    }
}
static void wifi_event(void *ctx, esp_event_base_t base, int32_t id, void *data) {
    if (base == IP_EVENT && (id == IP_EVENT_STA_GOT_IP || id == IP_EVENT_STA_LOST_IP))
        xEventGroupSetBits(network, IP_CHANGED);
    else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
        xEventGroupSetBits(network, DISCONNECTED);
}
static bool start_wifi(const config_t *cfg) {
    wifi_config_t wifi = {0};
    memcpy(wifi.sta.ssid, cfg->ssid, strlen(cfg->ssid));
    memcpy(wifi.sta.password, cfg->password, strlen(cfg->password));
    wifi.sta.threshold.authmode = cfg->password[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
    return esp_wifi_set_config(WIFI_IF_STA, &wifi) == ESP_OK && esp_wifi_start() == ESP_OK;
}
static bool has_ip(esp_netif_t *sta) {
    /* The lost-IP event can lag by 120 seconds. A down netif also retains its
     * last address, so require both link state and a current DHCP address. */
    esp_netif_ip_info_t ip;
    return esp_netif_is_netif_up(sta) && esp_netif_get_ip_info(sta, &ip) == ESP_OK && ip.ip.addr;
}
/* Own all station operations in one task. A slow HTTPS request cannot delay
 * DHCP recovery, a change of credentials or a manual time request. */
static void station(void *sta) {
    config_t cfg = {0};
    bool running = false, connecting = false;
    int64_t retry_at = 0, restart_sntp = 0, next_poll = 0, syncing_until = 0;
    for (;;) {
        EventBits_t cmd = xEventGroupWaitBits(network, APPLY_WIFI | DISCONNECTED | IP_CHANGED |
                                              SYNC_NOW | SYNC_DONE, pdTRUE, pdFALSE,
                                              pdMS_TO_TICKS(1000));
        int64_t now = monotonic_ms();
        if (cmd & APPLY_WIFI) {
            xEventGroupClearBits(network, ONLINE | SYNCING);
            if (running)
                esp_wifi_stop();
            running = connecting = false;
            current_config(&cfg);
            retry_at = 0;
        }
        if (!cfg.ssid[0])
            continue;
        if (!running || !has_ip(sta)) {
            if (running && (network_ready() || (cmd & DISCONNECTED) ||
                            (connecting && now >= retry_at))) {
                xEventGroupClearBits(network, ONLINE | SYNCING);
                if (!(cmd & DISCONNECTED))
                    esp_wifi_disconnect(); /* Stalled DHCP or expired lease. */
                connecting = false;
                retry_at = now + RETRY_MS;
            }
            if (now >= retry_at || ((cmd & SYNC_NOW) && !connecting)) {
                if (!running)
                    running = start_wifi(&cfg);
                connecting = running && esp_wifi_connect() == ESP_OK;
                if (!connecting && running) {
                    esp_wifi_stop();
                    running = false;
                }
                retry_at = now + (connecting ? DHCP_MS : RETRY_MS);
            }
            continue;
        }
        connecting = false;
        bool joined = !network_ready() || (cmd & IP_CHANGED);
        if (joined)
            xEventGroupSetBits(network, ONLINE | RECONNECTED);
        /* lwIP schedules its own hourly polls and rotates through the servers
         * on failure. Only restart for a new lease, explicit request or error. */
        if (cmd & SYNC_DONE)
            next_poll = now + NTP_MS;
        bool restart = joined || (cmd & SYNC_NOW) || (restart_sntp && now >= restart_sntp);
        if (restart || (next_poll && now >= next_poll)) {
            next_poll = 0;
            syncing_until = now + SYNC_DISPLAY_MS;
            xEventGroupSetBits(network, SYNCING);
            restart_sntp = 0;
            if (restart && esp_netif_sntp_start() != ESP_OK) {
                restart_sntp = now + RETRY_MS;
                xEventGroupClearBits(network, SYNCING);
            }
        } else if (syncing_until && now >= syncing_until) {
            xEventGroupClearBits(network, SYNCING);
            syncing_until = 0;
        }
    }
}
static void daily(void *arg) {
    int64_t retry_at = 0;
    int failed_date = 0;
    bool force = false;
    for (;;) {
        EventBits_t cmd = xEventGroupWaitBits(network, REFRESH_NOW | CHECK_PICTURE | RECONNECTED,
                                              pdTRUE, pdFALSE, pdMS_TO_TICKS(2000));
        config_t cfg;
        current_config(&cfg);
        if (cfg.ui.scene != BING || !cfg.ssid[0]) {
            force = false;
            failed_date = 0;
            xEventGroupClearBits(network, DOWNLOAD_FAILED);
            continue;
        }
        /* Keep a manual request until both the clock and the link are ready. */
        force |= (cmd & REFRESH_NOW) != 0;
        int date = archive_date();
        if (!network_ready() || !date)
            continue;
        if (failed_date && failed_date != date) {
            failed_date = 0;
            xEventGroupClearBits(network, DOWNLOAD_FAILED);
        }
        if (!force && !failed_date && picture_date(BING) == date)
            continue;
        if (!force && failed_date && !(cmd & RECONNECTED) && monotonic_ms() < retry_at)
            continue;
        force = false;
        xEventGroupClearBits(network, DOWNLOAD_FAILED);
        xEventGroupSetBits(network, DOWNLOADING);
        uint16_t *pixels = heap_caps_malloc(PIC_SIZE, MALLOC_CAP_SPIRAM);
        bool done = pixels && bing_fetch(pixels, date);
        current_config(&cfg);
        /* A long request can span midnight, a clock correction or disabling
         * daily updates. Only publish a complete picture for this date. */
        bool wanted = cfg.ui.scene == BING && cfg.ssid[0] && archive_date() == date;
        if (done && wanted)
            done = store_picture(BING, pixels, date);
        free(pixels);
        failed_date = wanted && !done ? date : 0;
        if (failed_date) {
            xEventGroupSetBits(network, DOWNLOAD_FAILED);
            retry_at = monotonic_ms() + PICTURE_RETRY_MS;
        }
        xEventGroupClearBits(network, DOWNLOADING);
    }
}
void network_start(void) {
    network = xEventGroupCreate();
    if (!network || esp_netif_init() != ESP_OK || esp_event_loop_create_default() != ESP_OK)
        return;
    esp_netif_t *sta = esp_netif_create_default_wifi_sta();
    if (!sta)
        return;
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&init) != ESP_OK || esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK ||
        esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK)
        return;
    if (esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, wifi_event, NULL) != ESP_OK ||
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL) != ESP_OK ||
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_LOST_IP, wifi_event, NULL) != ESP_OK)
        return;
    esp_sntp_config_t sync = ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(
        3, ESP_SNTP_SERVER_LIST("ntp.aliyun.com", "time.cloudflare.com", "pool.ntp.org"));
    sync.start = false;
    sync.wait_for_sync = false;
    sync.sync_cb = synced;
    esp_sntp_set_sync_interval(NTP_MS);
    if (esp_netif_sntp_init(&sync) != ESP_OK)
        return;
    TaskHandle_t wallpaper;
    if (xTaskCreate(daily, "daily", 10240, NULL, 2, &wallpaper) != pdPASS)
        return;
    if (xTaskCreate(station, "station", 4096, sta, 3, NULL) != pdPASS) {
        vTaskDelete(wallpaper);
        return;
    }
    __atomic_store_n(&started, true, __ATOMIC_RELEASE);
}
