#include "connection.h"
#include "chime.h"
#include "pictures.h"
#include "esp_bsp.h"
#include "display.h"
#include "esp_heap_caps.h"
#include "lv_port.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <string.h>

static desk_t desk;
static config_t saved;
static nvs_handle_t handle;
static lv_obj_t *canvas;
static uint16_t *frame;
static uint32_t *lcd;
static bool audio;
static uint64_t save_at;
static int last_brightness = -1;
static uint32_t ringing, touches;
static uint8_t ringing_tone, ringing_volume;
void runtime_status(cJSON *reply) {
    cJSON_AddNumberToObject(reply, "uptime", monotonic_ms() / 1000);
    cJSON_AddNumberToObject(reply, "unix", time(NULL));
    cJSON_AddNumberToObject(reply, "i2sFrames", chime_frames());
    chime_status_t measurement;
    chime_status(&measurement);
    cJSON_AddNumberToObject(reply, "audioTests", measurement.tests);
    cJSON_AddNumberToObject(reply, "audioErrors", measurement.errors);
    cJSON_AddNumberToObject(reply, "bclkHz", measurement.bclk_hz);
    cJSON_AddNumberToObject(reply, "lrclkHz", measurement.lrclk_hz);
    cJSON_AddNumberToObject(reply, "dataEdges", measurement.data_edges);
    cJSON_AddBoolToObject(reply, "networkInitialized", network_initialized());
    cJSON_AddNumberToObject(reply, "lcdTransfers", lcd_transfers());
    cJSON_AddNumberToObject(reply, "internalFree",
                            heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    bsp_display_lock(0);
    network_status(&desk);
    cJSON_AddBoolToObject(reply, "syncing", desk.syncing);
    cJSON_AddBoolToObject(reply, "today", desk.today);
    cJSON_AddBoolToObject(reply, "downloading", desk.downloading);
    cJSON_AddBoolToObject(reply, "downloadFailed", desk.download_failed);
    cJSON_AddNumberToObject(reply, "touches", touches);
    cJSON_AddNumberToObject(reply, "page", desk.page);
    cJSON_AddNumberToObject(reply, "alerts", desk.engine.alerts);
    cJSON_AddNumberToObject(reply, "brightness", last_brightness);
    bsp_display_unlock();
}

bool audio_available(void) {
    return audio;
}
bool audio_busy(void) {
    bsp_display_lock(0);
    bool busy = desk.engine.alerts != 0;
    bsp_display_unlock();
    return busy;
}
void current_config(config_t *out) {
    bsp_display_lock(0);
    *out = saved;
    out->ui = desk.options;
    bsp_display_unlock();
}
static bool persist(const config_t *cfg) {
    return handle && nvs_set_blob(handle, "settings", cfg, sizeof(*cfg)) == ESP_OK &&
           nvs_commit(handle) == ESP_OK;
}
static bool commit(config_t *cfg, bool wifi_only) {
    bsp_display_lock(0);
    /* Fold in taps made since the serial request took its snapshot. */
    if (wifi_only)
        cfg->ui = desk.options;
    bool change = strcmp(saved.ssid, cfg->ssid) || strcmp(saved.password, cfg->password);
    if (!persist(cfg)) {
        bsp_display_unlock();
        return false;
    }
    saved = *cfg;
    if (!wifi_only)
        desk_configure(&desk, &cfg->ui, monotonic_ms());
    desk.configured = saved.ssid[0] != 0;
    desk.dirty = false;
    bsp_display_unlock();
    if (change)
        network_set(cfg);
    return true;
}
bool commit_config(const config_t *cfg) {
    config_t candidate = *cfg;
    return commit(&candidate, false);
}
bool commit_wifi(config_t *cfg) {
    return commit(cfg, true);
}
/* Coalesce consecutive local brightness, alarm and duration taps. */
static void save_local(lv_timer_t *timer) {
    if (!desk.dirty || monotonic_ms() < save_at)
        return;
    saved.ui = desk.options;
    desk.dirty = !persist(&saved);
    save_at = monotonic_ms() + 15000;
}
static void redraw(lv_timer_t *timer) {
    struct tm t;
    const struct tm *local = calendar(&t, desk.options.tz);
    uint64_t ms = monotonic_ms();
    if (desk.sync_now || desk.refresh_wallpaper) {
        network_request(desk.sync_now, desk.refresh_wallpaper);
        desk.sync_now = desk.refresh_wallpaper = false;
    }
    network_status(&desk);
    desk_tick(&desk, ms, local);
    uint32_t alerts = desk.engine.alerts;
    if (alerts != ringing || (alerts && (ringing_tone != desk.options.tone ||
                                         ringing_volume != desk.options.volume))) {
        if (alerts)
            chime_play(desk.options.tone, desk.options.volume, true);
        else
            chime_stop();
        ringing = alerts;
        ringing_tone = desk.options.tone;
        ringing_volume = desk.options.volume;
    }
    if (!alerts && desk.test_sound)
        chime_play(CHIME_TEST, CHIME_TEST_VOLUME, false);
    else if (!alerts && desk.preview)
        chime_play(desk.options.tone, desk.options.volume, false);
    desk.preview = desk.test_sound = false;
    int brightness = desk_brightness(&desk, local);
    if (brightness != last_brightness) {
        bsp_display_brightness_set(brightness);
        last_brightness = brightness;
    }
    desk_render(&desk, frame, scene_pixels(desk.options.scene), ms, local);
    /* A pair of physical pixels is one aligned word. LVGL uses byte-swapped RGB565. */
    for (int y = 0; y < 160; y++) {
        uint32_t *row = lcd + y * 480;
        for (int x = 0; x < 240; x++) {
            int pos = y * 240 + x;
            uint32_t c = __builtin_bswap16(frame[desk.options.flip ? PIXELS - 1 - pos : pos]);
            row[x] = row[x + 240] = c | (c << 16);
        }
    }
    lv_obj_invalidate(canvas);
}
static void tapped(lv_event_t *event) {
    lv_point_t p;
    lv_indev_get_point(lv_indev_get_act(), &p);
    uint64_t ms = monotonic_ms();
    struct tm t;
    desk_tick(&desk, ms, calendar(&t, desk.options.tz));
    ++touches;
    int x = p.x / 2, y = p.y / 2;
    desk_tap(&desk, desk.options.flip ? 239 - x : x, desk.options.flip ? 159 - y : y, ms);
    if (desk.dirty)
        save_at = ms + 1500;
    redraw(NULL);
}
void app_main(void) {
    desk_defaults(&saved.ui);
    if (nvs_flash_init() == ESP_OK && nvs_open("pixelpom", NVS_READWRITE, &handle) == ESP_OK) {
        config_t candidate = {0};
        size_t n = sizeof(candidate);
        if (nvs_get_blob(handle, "settings", &candidate, &n) == ESP_OK && n == sizeof(candidate) &&
            candidate.ui.scene <= BING && !candidate.ssid[32] && !candidate.password[64])
            saved = candidate;
    }
    desk_init(&desk, &saved.ui);
    desk.configured = saved.ssid[0] != 0;
    pictures_init();
    bsp_display_cfg_t cfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        .buffer_size = EXAMPLE_LCD_QSPI_H_RES * EXAMPLE_LCD_QSPI_V_RES,
        .rotate = LV_DISP_ROT_270,
    };
    cfg.lvgl_port_cfg.task_stack = 8192;
    cfg.lvgl_port_cfg.task_max_sleep_ms = 30;
    if (!bsp_display_start_with_config(&cfg))
        return;
    frame = heap_caps_malloc(PIC_SIZE, MALLOC_CAP_SPIRAM);
    lcd = heap_caps_malloc(4 * PIC_SIZE, MALLOC_CAP_SPIRAM);
    if (!frame || !lcd)
        return;
    audio = chime_init();
    bsp_display_lock(0);
    canvas = lv_canvas_create(lv_scr_act());
    lv_canvas_set_buffer(canvas, lcd, 480, 320, LV_IMG_CF_TRUE_COLOR);
    lv_obj_add_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(canvas, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(canvas, tapped, LV_EVENT_CLICKED, NULL);
    redraw(NULL);
    lv_timer_create(redraw, 250, NULL);
    lv_timer_create(save_local, 500, NULL);
    bsp_display_unlock();
    network_start();
    network_set(&saved);
    serial_service();
}
