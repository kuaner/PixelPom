#pragma once
#include "connection.h"
#include "esp_bit_defs.h"
#include <assert.h>
#include <stdlib.h>
#include <sys/time.h>

typedef enum { STATION, WALLPAPER } worker_t;
typedef struct { const char *url, *body; } reply_t;
enum { ESP_OK, WIFI_EVENT, IP_EVENT, IP_EVENT_STA_GOT_IP, IP_EVENT_STA_LOST_IP,
       WIFI_EVENT_STA_DISCONNECTED, WIFI_AUTH_OPEN, WIFI_AUTH_WPA_PSK };
typedef int esp_event_base_t;
typedef void (*handler_t)(void *, esp_event_base_t, int32_t, void *);
typedef struct {
    config_t cfg;
    int64_t ms;
    time_t epoch;
    bool link, lease, fail_start;
    unsigned bits, connects, disconnects, syncs, interval, writes;
    handler_t handlers[WIFI_EVENT_STA_DISCONNECTED + 1];
    void (*on_sync)(struct timeval *);
    int netif, cached_date;
    const reply_t *replies;
    void (*during_decode)(void);
} simulation_t;
extern simulation_t sim;
void advance(worker_t task, int elapsed_ms);
void shutdown_workers(void);

#define time(ptr) (sim.epoch)
#define esp_timer_get_time() (sim.ms * 1000)
#define heap_caps_malloc(bytes, caps) calloc(1, bytes)
#define heap_caps_free free
typedef unsigned EventBits_t;
typedef EventBits_t *EventGroupHandle_t;
typedef int TaskHandle_t;
enum { pdFALSE, pdTRUE, pdPASS = pdTRUE };
#define pdMS_TO_TICKS(ms) (ms)
#define xEventGroupCreate() (&sim.bits)
#define xEventGroupGetBits(g) (*(g))
#define xEventGroupSetBits(g, mask) (*(g) |= (mask))
#define xEventGroupClearBits(g, mask) (*(g) &= ~(mask))
unsigned xEventGroupWaitBits(EventGroupHandle_t group, unsigned mask, int clear, int all, int timeout);
int xTaskCreate(void (*run)(void *), const char *name, int stack, void *arg, int priority, TaskHandle_t *id);
#define vTaskDelete(id) abort()

typedef int esp_netif_t, wifi_init_config_t;
typedef struct { struct { unsigned addr; } ip; } esp_netif_ip_info_t;
typedef struct { struct { char ssid[32], password[64]; struct { int authmode; } threshold; } sta; } wifi_config_t;
typedef struct { bool start, wait_for_sync; void (*sync_cb)(struct timeval *); } esp_sntp_config_t;
#define esp_netif_init() ESP_OK
#define esp_event_loop_create_default() ESP_OK
#define esp_netif_create_default_wifi_sta() (&sim.netif)
#define WIFI_INIT_CONFIG_DEFAULT() 0
#define esp_wifi_init(init) ((void)(init), ESP_OK)
#define esp_wifi_set_storage(mode) ESP_OK
#define esp_wifi_set_mode(mode) ESP_OK
#define esp_event_handler_register(base, id, fn, arg) (sim.handlers[id] = fn, ESP_OK)
#define esp_wifi_set_config(port, wifi) ((void)(wifi), ESP_OK)
#define esp_wifi_start() sim.fail_start
#define esp_wifi_connect() (sim.connects++, ESP_OK)
#define esp_wifi_stop() (sim.link = sim.lease = false)
#define esp_wifi_disconnect() (sim.disconnects++, esp_wifi_stop())
#define esp_netif_is_netif_up(sta) sim.link
#define esp_netif_get_ip_info(sta, out) ((out)->ip.addr = sim.lease, ESP_OK)
#define ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(count, servers) {true, true, NULL}
#define esp_sntp_set_sync_interval(ms) (sim.interval = (ms))
#define esp_netif_sntp_init(cfg) (sim.on_sync = (cfg)->sync_cb, ESP_OK)
#define esp_netif_sntp_start() (sim.syncs++, ESP_OK)

typedef struct {
    const char *url, *user_agent;
    int crt_bundle_attach, disable_auto_redirect, timeout_ms, buffer_size;
} esp_http_client_config_t;
typedef const reply_t *esp_http_client_handle_t;
#define esp_crt_bundle_attach 1
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *cfg);
int esp_http_client_read(esp_http_client_handle_t client, char *out, int size);
bool esp_http_client_is_complete_data_received(esp_http_client_handle_t client);
#define esp_http_client_set_header(client, key, value) ((void)0)
#define esp_http_client_open(client, size) (!(client)->body)
#define esp_http_client_fetch_headers(client) 0 /* chunked */
#define esp_http_client_get_status_code(client) 200
#define esp_http_client_cleanup(client) (++sim.replies)
