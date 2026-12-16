/* Native LVGL 8.4 modern card/vector UI for PixelPom (480x320 landscape).
 * Shares state via desk_t while providing smooth animations, swipeable pages,
 * native arcs/sliders/switches, and full bilingual (ZH/EN) support. */

#include "ui_lvgl.h"
#include "ui_fonts.h"
#include "connection.h"
#include "display.h"
#include "esp_bsp.h"
#include "esp_heap_caps.h"
#include "pictures.h"
#include "lvgl.h"
#include <stdio.h>
#include <string.h>

#define LCD_W 480
#define LCD_H 320
#define DOCK_W 448
#define DOCK_H 46
#define DOCK_Y_SHOW (LCD_H - DOCK_H - 8)
#define DOCK_Y_HIDE (LCD_H + 10)
#define HOME_PILL_Y_LOW (LCD_H - 54)
#define HOME_PILL_Y_HIGH (DOCK_Y_SHOW - 50)

enum { PAGE_CLOCK = 0, PAGE_POMO = 1, PAGE_TIMER = 2, PAGE_SETTINGS = 3, PAGE_NETWORK = 4 };

/* Color palette */
#define C_BG_DARK     lv_color_hex(0x0B1322)
#define C_CARD        lv_color_hex(0x131F33)
#define C_CARD_LIGHT  lv_color_hex(0x1C2C46)
#define C_PILL        lv_color_hex(0x1A2942)
#define C_BORDER      lv_color_hex(0xFFFFFF)
#define C_TEXT        lv_color_hex(0xF8FAFC)
#define C_MUTED       lv_color_hex(0x94A3B8)
#define C_SUN         lv_color_hex(0xFFD166)
#define C_MINT        lv_color_hex(0x3EE6B0)
#define C_CORAL       lv_color_hex(0xFF5E5B)
#define C_TEAL        lv_color_hex(0x1B8A90)
#define C_ICE         lv_color_hex(0x90D5F0)
#define C_SLATE       lv_color_hex(0x334868)

typedef struct {
    desk_t *desk;
    ui_interaction_cb_t on_interact;

    /* Background wallpaper (480x320 byte-swapped RGB565 in PSRAM) */
    uint16_t *bg_buf;
    lv_img_dsc_t bg_dsc;
    lv_obj_t *bg_img;
    lv_obj_t *scrim;
    int last_scene;
    uint32_t last_pic_rev;
    int last_flip;

    /* Main navigation */
    lv_obj_t *tileview;
    lv_obj_t *tiles[4];
    lv_obj_t *dock;
    lv_obj_t *dock_btns[4];
    lv_obj_t *dock_lbls[4];
    bool dock_visible;
    bool network_open;
    int last_scrim_opa;

    /* Page 0: Clock Home */
    lv_obj_t *home_time_shadow;
    lv_obj_t *home_time;
    lv_obj_t *home_sec_badge;
    lv_obj_t *home_sec_lbl;
    lv_obj_t *home_pill;
    lv_obj_t *home_date_lbl;
    lv_obj_t *home_pomo_badge;
    lv_obj_t *home_pomo_lbl;
    lv_obj_t *home_timer_badge;
    lv_obj_t *home_timer_lbl;
    lv_obj_t *home_status_lbl;
    lv_obj_t *home_wifi_btn;
    lv_obj_t *home_wifi_icon;
    lv_obj_t *home_wifi_dot;

    /* Page 1: Pomodoro */
    lv_obj_t *pomo_arc;
    lv_obj_t *pomo_phase_lbl;
    lv_obj_t *pomo_time_lbl;
    lv_obj_t *pomo_round_lbl;
    lv_obj_t *pomo_hint_title;
    lv_obj_t *pomo_hint_desc;
    lv_obj_t *pomo_toggle_btn;
    lv_obj_t *pomo_toggle_lbl;
    lv_obj_t *pomo_reset_btn;
    lv_obj_t *pomo_reset_lbl;
    lv_obj_t *pomo_skip_btn;
    lv_obj_t *pomo_skip_lbl;
    int last_pomo_pct;
    int last_pomo_phase;
    int last_pomo_running;

    /* Page 2: Countdown Timer */
    lv_obj_t *cd_title_lbl;
    lv_obj_t *cd_bar;
    lv_obj_t *cd_time_lbl;
    lv_obj_t *cd_step_btns[4];
    lv_obj_t *cd_step_lbls[4];
    lv_obj_t *cd_reset_btn;
    lv_obj_t *cd_reset_lbl;
    lv_obj_t *cd_toggle_btn;
    lv_obj_t *cd_toggle_lbl;
    int last_cd_pct;
    int last_cd_running;

    /* Page 3: Settings */
    lv_obj_t *set_alarm_hdr;
    lv_obj_t *alarm_rows[3];
    lv_obj_t *alarm_time_lbls[3];
    lv_obj_t *alarm_days_lbls[3];
    lv_obj_t *alarm_switches[3];
    lv_obj_t *bright_title_lbl;
    lv_obj_t *bright_val_lbl;
    lv_obj_t *bright_slider;
    lv_obj_t *vol_title_lbl;
    lv_obj_t *vol_val_lbl;
    lv_obj_t *vol_slider;
    bool dragging_bright;
    bool dragging_vol;
    lv_obj_t *qa_scene_lbl;
    lv_obj_t *qa_wifi_lbl;
    lv_obj_t *qa_wifi_dot;
    lv_obj_t *qa_lang_lbl;
    lv_obj_t *qa_test_btn;
    lv_obj_t *qa_test_lbl;
    int last_testing;
    int last_wifi_tier;

    /* Page 4: Network & Wallpaper overlay */
    lv_obj_t *net_panel;
    lv_obj_t *net_back_lbl;
    lv_obj_t *net_title_lbl;
    lv_obj_t *net_wifi_badge;
    lv_obj_t *net_wifi_lbl;
    lv_obj_t *net_ntp_title;
    lv_obj_t *net_ntp_status;
    lv_obj_t *net_sync_btn;
    lv_obj_t *net_sync_lbl;
    lv_obj_t *net_bing_title;
    lv_obj_t *net_bing_status;
    lv_obj_t *net_update_btn;
    lv_obj_t *net_update_lbl;
    lv_obj_t *net_local_btn;
    lv_obj_t *net_local_lbl;
    int last_net_wifi_col;
    int last_net_ntp_col;
    int last_net_bing_col;

    /* Alert Modal */
    lv_obj_t *alert_backdrop;
    lv_obj_t *alert_card;
    lv_obj_t *alert_brand_lbl;
    lv_obj_t *alert_msg_lbl;
    lv_obj_t *alert_snooze_lbl;
    lv_obj_t *alert_dismiss_lbl;
    bool alert_visible;
    int last_alert_blink;

    /* Cached flags */
    int last_en;
    int last_home_date_col;
    int last_home_status_col;
    int last_home_pomo_focus;
    bool syncing_widgets;
} ui_state_t;

static ui_state_t ui;

/* ---------- Zero-waste LVGL helpers ---------- */

static void set_label_smart(lv_obj_t *lbl, const char *text) {
    if (!lbl || !text)
        return;
    const char *cur = lv_label_get_text(lbl);
    if (cur && strcmp(cur, text) == 0)
        return;
    lv_label_set_text(lbl, text);
}

static void set_hidden_if(lv_obj_t *obj, bool hide) {
    bool is_hidden = lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN);
    if (hide && !is_hidden)
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else if (!hide && is_hidden)
        lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

static void set_state_if(lv_obj_t *obj, lv_state_t st, bool on) {
    bool has = lv_obj_has_state(obj, st);
    if (on && !has)
        lv_obj_add_state(obj, st);
    else if (!on && has)
        lv_obj_clear_state(obj, st);
}

static void notify_interact(bool mark_dirty) {
    if (mark_dirty && ui.desk)
        ui.desk->dirty = true;
    if (ui.on_interact)
        ui.on_interact(mark_dirty);
}

static void anim_y_cb(void *var, int32_t v) {
    lv_obj_set_y((lv_obj_t *)var, (lv_coord_t)v);
}

static void anim_x_cb(void *var, int32_t v) {
    lv_obj_set_x((lv_obj_t *)var, (lv_coord_t)v);
}

static void anim_opa_cb(void *var, int32_t v) {
    lv_obj_set_style_bg_opa((lv_obj_t *)var, (lv_opa_t)v, 0);
}

static void animate_prop(lv_obj_t *obj, lv_anim_exec_xcb_t cb, int32_t from, int32_t to,
                         uint32_t dur_ms) {
    if (from == to) {
        cb(obj, to);
        return;
    }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, obj);
    lv_anim_set_exec_cb(&a, cb);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_time(&a, dur_ms);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

static void net_panel_hidden_cb(lv_anim_t *a) {
    lv_obj_t *obj = (lv_obj_t *)a->var;
    if (!ui.network_open)
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

static void style_card(lv_obj_t *obj, lv_coord_t radius, lv_opa_t opa) {
    lv_obj_set_style_bg_color(obj, C_CARD, 0);
    lv_obj_set_style_bg_opa(obj, opa, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_border_color(obj, C_BORDER, 0);
    lv_obj_set_style_border_opa(obj, LV_OPA_20, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

static void style_pill_btn(lv_obj_t *btn, lv_color_t bg, lv_coord_t radius) {
    lv_obj_set_style_bg_color(btn, bg, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, radius, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_80, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(btn, C_SLATE, LV_STATE_DISABLED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_60, LV_STATE_DISABLED);
    lv_obj_set_style_text_opa(btn, LV_OPA_50, LV_STATE_DISABLED);
}

/* ---------- Wallpaper Upscaling (240x160 -> 480x320 byte-swapped RGB565) ---------- */

static inline uint16_t blend_rgb565_half(uint16_t a, uint16_t b) {
    return (uint16_t)(((a & 0xF7DEu) >> 1) + ((b & 0xF7DEu) >> 1) + (a & b & 0x0821u));
}

static void update_wallpaper_buffer(int scene) {
    const uint16_t *src = scene_pixels(scene);
    if (!src || !ui.bg_buf)
        return;

    if (scene < LOCAL_SCENES) {
        /* Crisp 2x nearest-neighbor upscale preserves pixel-art sharpness */
        for (int y = 0; y < 160; y++) {
            const uint16_t *srow = src + y * 240;
            uint32_t *d0 = (uint32_t *)(ui.bg_buf + (y * 2) * LCD_W);
            uint32_t *d1 = (uint32_t *)(ui.bg_buf + (y * 2 + 1) * LCD_W);
            for (int x = 0; x < 240; x++) {
                uint32_t c = __builtin_bswap16(srow[x]);
                uint32_t pair = c | (c << 16);
                d0[x] = pair;
                d1[x] = pair;
            }
        }
    } else {
        /* Smooth bilinear 2x upscale for Bing Daily & Custom photos */
        for (int y = 0; y < 160; y++) {
            int y1 = y < 159 ? y + 1 : 159;
            const uint16_t *r0 = src + y * 240;
            const uint16_t *r1 = src + y1 * 240;
            uint16_t *d0 = ui.bg_buf + (y * 2) * LCD_W;
            uint16_t *d1 = ui.bg_buf + (y * 2 + 1) * LCD_W;
            for (int x = 0; x < 240; x++) {
                int x1 = x < 239 ? x + 1 : 239;
                uint16_t c00 = r0[x];
                uint16_t c10 = r0[x1];
                uint16_t c01 = r1[x];
                uint16_t c11 = r1[x1];
                uint16_t ch0 = blend_rgb565_half(c00, c10);
                uint16_t cv0 = blend_rgb565_half(c00, c01);
                uint16_t ch1 = blend_rgb565_half(c01, c11);
                uint16_t cc = blend_rgb565_half(ch0, ch1);
                d0[x * 2] = __builtin_bswap16(c00);
                d0[x * 2 + 1] = __builtin_bswap16(ch0);
                d1[x * 2] = __builtin_bswap16(cv0);
                d1[x * 2 + 1] = __builtin_bswap16(cc);
            }
        }
    }
    lv_obj_invalidate(ui.bg_img);
}

/* ---------- Dock, Scrim & Page Navigation ---------- */

static void set_scrim_for_page(int page, bool animate) {
    int target_opa = (page == PAGE_CLOCK && !ui.network_open) ? 35 : 185;
    if (target_opa == ui.last_scrim_opa)
        return;
    int from = ui.last_scrim_opa < 0 ? target_opa : ui.last_scrim_opa;
    ui.last_scrim_opa = target_opa;
    if (animate)
        animate_prop(ui.scrim, anim_opa_cb, from, target_opa, 220);
    else
        lv_obj_set_style_bg_opa(ui.scrim, (lv_opa_t)target_opa, 0);
}

static void set_dock_visible(bool show, bool animate) {
    if (ui.dock_visible == show)
        return;
    ui.dock_visible = show;
    int from_dock = lv_obj_get_y(ui.dock);
    int to_dock = show ? DOCK_Y_SHOW : DOCK_Y_HIDE;
    int from_pill = lv_obj_get_y(ui.home_pill);
    int to_pill = show ? HOME_PILL_Y_HIGH : HOME_PILL_Y_LOW;
    if (animate) {
        animate_prop(ui.dock, anim_y_cb, from_dock, to_dock, 220);
        animate_prop(ui.home_pill, anim_y_cb, from_pill, to_pill, 220);
    } else {
        lv_obj_set_y(ui.dock, to_dock);
        lv_obj_set_y(ui.home_pill, to_pill);
    }
}

static void update_dock_active(int page) {
    int active = (page == PAGE_NETWORK) ? PAGE_SETTINGS : page;
    for (int i = 0; i < 4; i++) {
        bool sel = (i == active);
        lv_obj_set_style_bg_color(ui.dock_btns[i], sel ? C_CARD_LIGHT : C_CARD, 0);
        lv_obj_set_style_bg_opa(ui.dock_btns[i], sel ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_color(ui.dock_lbls[i], sel ? C_SUN : C_TEXT, 0);
    }
}

static void open_network_panel(bool open, bool animate) {
    if (ui.network_open == open)
        return;
    ui.network_open = open;
    if (open) {
        ui.desk->page = PAGE_NETWORK;
        ui.desk->menu_until = 0;
        lv_obj_clear_flag(ui.net_panel, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(ui.net_panel);
        lv_obj_move_foreground(ui.dock);
        if (ui.alert_visible)
            lv_obj_move_foreground(ui.alert_backdrop);
        set_dock_visible(true, animate);
        set_scrim_for_page(PAGE_NETWORK, animate);
        update_dock_active(PAGE_NETWORK);
        if (animate)
            animate_prop(ui.net_panel, anim_x_cb, LCD_W, 0, 220);
        else
            lv_obj_set_x(ui.net_panel, 0);
    } else {
        lv_obj_t *act = lv_tileview_get_tile_act(ui.tileview);
        int tile_page = PAGE_CLOCK;
        for (int i = 0; i < 4; i++) {
            if (act == ui.tiles[i])
                tile_page = i;
        }
        ui.desk->page = tile_page;
        set_scrim_for_page(tile_page, animate);
        update_dock_active(tile_page);
        if (tile_page == PAGE_CLOCK) {
            ui.desk->menu_until = 0;
            set_dock_visible(false, animate);
        }
        if (animate) {
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, ui.net_panel);
            lv_anim_set_exec_cb(&a, anim_x_cb);
            lv_anim_set_values(&a, lv_obj_get_x(ui.net_panel), LCD_W);
            lv_anim_set_time(&a, 200);
            lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
            lv_anim_set_ready_cb(&a, net_panel_hidden_cb);
            lv_anim_start(&a);
        } else {
            lv_obj_set_x(ui.net_panel, LCD_W);
            lv_obj_add_flag(ui.net_panel, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

/* ---------- Event Callbacks ---------- */

static void on_tile_changed(lv_event_t *e) {
    (void)e;
    if (ui.syncing_widgets)
        return;
    lv_obj_t *act = lv_tileview_get_tile_act(ui.tileview);
    int page = PAGE_CLOCK;
    for (int i = 0; i < 4; i++) {
        if (act == ui.tiles[i])
            page = i;
    }
    if (ui.network_open)
        open_network_panel(false, false);
    ui.desk->page = page;
    if (page == PAGE_CLOCK) {
        ui.desk->menu_until = (uint64_t)monotonic_ms() + 5000;
        set_dock_visible(true, true);
    } else {
        ui.desk->menu_until = 0;
        set_dock_visible(true, true);
    }
    set_scrim_for_page(page, true);
    update_dock_active(page);
    notify_interact(false);
}

static void on_dock_tab(lv_event_t *e) {
    int page = (int)(intptr_t)lv_event_get_user_data(e);
    if (ui.network_open)
        open_network_panel(false, true);
    ui.desk->page = page;
    ui.desk->menu_until = 0;
    lv_obj_set_tile_id(ui.tileview, (uint32_t)page, 0, LV_ANIM_ON);
    set_scrim_for_page(page, true);
    set_dock_visible(page != PAGE_CLOCK, true);
    update_dock_active(page);
    notify_interact(false);
}

static void on_home_tap(lv_event_t *e) {
    if (lv_event_get_target(e) != ui.tiles[PAGE_CLOCK])
        return;
    uint64_t now = (uint64_t)monotonic_ms();
    if (ui.dock_visible) {
        ui.desk->menu_until = 0;
        set_dock_visible(false, true);
    } else {
        ui.desk->menu_until = now + 6000;
        set_dock_visible(true, true);
    }
    notify_interact(false);
}

static void on_open_network(lv_event_t *e) {
    (void)e;
    open_network_panel(true, true);
    notify_interact(false);
}

static void on_close_network(lv_event_t *e) {
    (void)e;
    open_network_panel(false, true);
    notify_interact(false);
}

static void on_pomo_action(lv_event_t *e) {
    int action = (int)(intptr_t)lv_event_get_user_data(e);
    ce_pomo(&ui.desk->engine, (ce_action_t)action, (uint64_t)monotonic_ms());
    notify_interact(false);
}

static void on_cd_action(lv_event_t *e) {
    int action = (int)(intptr_t)lv_event_get_user_data(e);
    ce_countdown(&ui.desk->engine, (ce_action_t)action, (uint64_t)monotonic_ms());
    notify_interact(false);
}

static void on_cd_step(lv_event_t *e) {
    int delta = (int)(intptr_t)lv_event_get_user_data(e);
    ce_engine_t *eng = &ui.desk->engine;
    if (eng->countdown.running)
        return;
    int sec = (int)eng->cfg.countdown_sec + delta;
    if (sec < 1)
        sec = 1;
    ce_set_countdown(eng, (uint32_t)sec, (uint64_t)monotonic_ms());
    ui.desk->options.timers = eng->cfg;
    notify_interact(true);
}

static void on_alarm_toggle(lv_event_t *e) {
    if (ui.syncing_widgets)
        return;
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= 3)
        return;
    ce_config_t c = ui.desk->engine.cfg;
    bool checked = lv_obj_has_state(ui.alarm_switches[idx], LV_STATE_CHECKED);
    c.alarms[idx].enabled = checked;
    if (checked && !c.alarms[idx].days)
        c.alarms[idx].days = 127;
    ce_configure(&ui.desk->engine, &c, (uint64_t)monotonic_ms());
    ui.desk->options.timers = ui.desk->engine.cfg;
    notify_interact(true);
}

static void on_alarm_row_tap(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= 3)
        return;
    if (lv_obj_has_state(ui.alarm_switches[idx], LV_STATE_CHECKED))
        lv_obj_clear_state(ui.alarm_switches[idx], LV_STATE_CHECKED);
    else
        lv_obj_add_state(ui.alarm_switches[idx], LV_STATE_CHECKED);
    lv_event_send(ui.alarm_switches[idx], LV_EVENT_VALUE_CHANGED, NULL);
}

static void on_bright_event(lv_event_t *e) {
    if (ui.syncing_widgets)
        return;
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        ui.dragging_bright = true;
    } else if (code == LV_EVENT_VALUE_CHANGED) {
        int val = lv_slider_get_value(ui.bright_slider);
        if (val < 5)
            val = 5;
        if (val > 100)
            val = 100;
        ui.desk->options.brightness = (uint8_t)val;
        char buf[16];
        snprintf(buf, sizeof(buf), "%d%%", val);
        set_label_smart(ui.bright_val_lbl, buf);
        bsp_display_brightness_set(val);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        ui.dragging_bright = false;
        notify_interact(true);
    }
}

static void on_vol_event(lv_event_t *e) {
    if (ui.syncing_widgets)
        return;
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        ui.dragging_vol = true;
    } else if (code == LV_EVENT_VALUE_CHANGED) {
        int val = lv_slider_get_value(ui.vol_slider);
        if (val < 0)
            val = 0;
        if (val > 100)
            val = 100;
        ui.desk->options.volume = (uint8_t)val;
        char buf[16];
        snprintf(buf, sizeof(buf), "%d%%", val);
        set_label_smart(ui.vol_val_lbl, buf);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        ui.dragging_vol = false;
        ui.desk->preview = true;
        notify_interact(true);
    }
}

static void on_qa_scene(lv_event_t *e) {
    (void)e;
    if (ui.desk->options.scene < LOCAL_SCENES)
        ui.desk->local_scene = (uint8_t)((ui.desk->options.scene + 1) % LOCAL_SCENES);
    ui.desk->options.scene = ui.desk->local_scene;
    ui.desk->refresh_wallpaper = false;
    notify_interact(true);
}

static void on_qa_lang(lv_event_t *e) {
    (void)e;
    ui.desk->options.english = !ui.desk->options.english;
    notify_interact(true);
}

static void on_qa_test(lv_event_t *e) {
    (void)e;
    uint64_t now = (uint64_t)monotonic_ms();
    if (now >= ui.desk->test_until) {
        ui.desk->test_sound = true;
        ui.desk->test_until = now + 2400;
    }
    notify_interact(false);
}

static void on_net_sync(lv_event_t *e) {
    (void)e;
    if (ui.desk->configured && !ui.desk->syncing)
        ui.desk->sync_now = true;
    notify_interact(false);
}

static void on_net_update_bing(lv_event_t *e) {
    (void)e;
    if (!ui.desk->configured)
        return;
    if (ui.desk->options.scene == BING && ui.desk->downloading)
        return;
    bool changed = false;
    if (ui.desk->options.scene != BING) {
        ui.desk->options.scene = BING;
        changed = true;
    }
    ui.desk->refresh_wallpaper = true;
    notify_interact(changed);
}

static void on_net_use_local(lv_event_t *e) {
    (void)e;
    if (ui.desk->options.scene >= LOCAL_SCENES) {
        ui.desk->options.scene = ui.desk->local_scene;
        ui.desk->refresh_wallpaper = false;
        notify_interact(true);
    }
}

static void on_alert_snooze(lv_event_t *e) {
    (void)e;
    ce_snooze(&ui.desk->engine, CE_ALL_ALERTS, (uint64_t)monotonic_ms());
    notify_interact(false);
}

static void on_alert_dismiss(lv_event_t *e) {
    (void)e;
    ce_dismiss(&ui.desk->engine, ui.desk->engine.alerts);
    notify_interact(false);
}

/* ---------- Widget Tree Construction ---------- */

static void build_home_tile(lv_obj_t *parent) {
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(parent, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(parent, on_home_tap, LV_EVENT_CLICKED, NULL);

    /* Subtle drop shadow behind hero time for readability on bright scenes */
    ui.home_time_shadow = lv_label_create(parent);
    lv_obj_set_style_text_font(ui.home_time_shadow, &ui_font_clock_84, 0);
    lv_obj_set_style_text_color(ui.home_time_shadow, lv_color_hex(0x060D1A), 0);
    lv_obj_set_style_text_opa(ui.home_time_shadow, LV_OPA_60, 0);
    lv_label_set_text(ui.home_time_shadow, "--:--");
    lv_obj_align(ui.home_time_shadow, LV_ALIGN_TOP_MID, 0, 56);

    ui.home_time = lv_label_create(parent);
    lv_obj_set_style_text_font(ui.home_time, &ui_font_clock_84, 0);
    lv_obj_set_style_text_color(ui.home_time, C_TEXT, 0);
    lv_label_set_text(ui.home_time, "--:--");
    lv_obj_align(ui.home_time, LV_ALIGN_TOP_MID, 0, 52);

    /* Optional seconds pill */
    ui.home_sec_badge = lv_obj_create(parent);
    lv_obj_set_size(ui.home_sec_badge, 46, 28);
    style_card(ui.home_sec_badge, 14, LV_OPA_70);
    lv_obj_set_style_pad_all(ui.home_sec_badge, 0, 0);
    lv_obj_align(ui.home_sec_badge, LV_ALIGN_TOP_MID, 146, 100);
    ui.home_sec_lbl = lv_label_create(ui.home_sec_badge);
    lv_obj_set_style_text_font(ui.home_sec_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.home_sec_lbl, C_SUN, 0);
    lv_label_set_text(ui.home_sec_lbl, "00");
    lv_obj_center(ui.home_sec_lbl);
    lv_obj_add_flag(ui.home_sec_badge, LV_OBJ_FLAG_HIDDEN);

    /* Floating glass status pill near bottom */
    ui.home_pill = lv_obj_create(parent);
    lv_obj_set_size(ui.home_pill, 444, 42);
    lv_obj_set_pos(ui.home_pill, (LCD_W - 444) / 2, HOME_PILL_Y_LOW);
    style_card(ui.home_pill, 21, LV_OPA_80);
    lv_obj_set_style_pad_hor(ui.home_pill, 14, 0);
    lv_obj_set_style_pad_ver(ui.home_pill, 0, 0);
    lv_obj_set_flex_flow(ui.home_pill, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ui.home_pill, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    ui.home_date_lbl = lv_label_create(ui.home_pill);
    lv_obj_set_style_text_font(ui.home_date_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.home_date_lbl, C_TEXT, 0);
    lv_label_set_text(ui.home_date_lbl, "");

    lv_obj_t *right_grp = lv_obj_create(ui.home_pill);
    lv_obj_set_size(right_grp, 0, 36);
    lv_obj_set_flex_grow(right_grp, 1);
    lv_obj_set_style_bg_opa(right_grp, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right_grp, 0, 0);
    lv_obj_set_style_pad_all(right_grp, 0, 0);
    lv_obj_set_style_pad_column(right_grp, 8, 0);
    lv_obj_set_flex_flow(right_grp, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(right_grp, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(right_grp, LV_OBJ_FLAG_SCROLLABLE);

    /* Live Pomodoro mini-pill */
    ui.home_pomo_badge = lv_obj_create(right_grp);
    lv_obj_set_size(ui.home_pomo_badge, LV_SIZE_CONTENT, 26);
    lv_obj_set_style_bg_color(ui.home_pomo_badge, lv_color_hex(0x3A2E14), 0);
    lv_obj_set_style_bg_opa(ui.home_pomo_badge, LV_OPA_90, 0);
    lv_obj_set_style_radius(ui.home_pomo_badge, 13, 0);
    lv_obj_set_style_border_width(ui.home_pomo_badge, 1, 0);
    lv_obj_set_style_border_color(ui.home_pomo_badge, C_SUN, 0);
    lv_obj_set_style_border_opa(ui.home_pomo_badge, LV_OPA_50, 0);
    lv_obj_set_style_pad_hor(ui.home_pomo_badge, 10, 0);
    lv_obj_set_style_pad_ver(ui.home_pomo_badge, 0, 0);
    lv_obj_set_flex_flow(ui.home_pomo_badge, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ui.home_pomo_badge, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(ui.home_pomo_badge, LV_OBJ_FLAG_SCROLLABLE);
    ui.home_pomo_lbl = lv_label_create(ui.home_pomo_badge);
    lv_obj_set_style_text_font(ui.home_pomo_lbl, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.home_pomo_lbl, C_SUN, 0);
    lv_obj_add_flag(ui.home_pomo_badge, LV_OBJ_FLAG_HIDDEN);

    /* Live Countdown mini-pill */
    ui.home_timer_badge = lv_obj_create(right_grp);
    lv_obj_set_size(ui.home_timer_badge, LV_SIZE_CONTENT, 26);
    lv_obj_set_style_bg_color(ui.home_timer_badge, lv_color_hex(0x10362D), 0);
    lv_obj_set_style_bg_opa(ui.home_timer_badge, LV_OPA_90, 0);
    lv_obj_set_style_radius(ui.home_timer_badge, 13, 0);
    lv_obj_set_style_border_width(ui.home_timer_badge, 1, 0);
    lv_obj_set_style_border_color(ui.home_timer_badge, C_MINT, 0);
    lv_obj_set_style_border_opa(ui.home_timer_badge, LV_OPA_50, 0);
    lv_obj_set_style_pad_hor(ui.home_timer_badge, 10, 0);
    lv_obj_set_style_pad_ver(ui.home_timer_badge, 0, 0);
    lv_obj_set_flex_flow(ui.home_timer_badge, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ui.home_timer_badge, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(ui.home_timer_badge, LV_OBJ_FLAG_SCROLLABLE);
    ui.home_timer_lbl = lv_label_create(ui.home_timer_badge);
    lv_obj_set_style_text_font(ui.home_timer_lbl, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.home_timer_lbl, C_MINT, 0);
    lv_obj_add_flag(ui.home_timer_badge, LV_OBJ_FLAG_HIDDEN);

    /* Status badge (Alarm / Muted / Snoozed) */
    ui.home_status_lbl = lv_label_create(right_grp);
    lv_obj_set_style_text_font(ui.home_status_lbl, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.home_status_lbl, C_SUN, 0);
    lv_label_set_text(ui.home_status_lbl, "");

    /* Wi-Fi shortcut button */
    ui.home_wifi_btn = lv_btn_create(right_grp);
    lv_obj_set_size(ui.home_wifi_btn, 40, 28);
    style_pill_btn(ui.home_wifi_btn, C_PILL, 14);
    lv_obj_add_event_cb(ui.home_wifi_btn, on_open_network, LV_EVENT_CLICKED, NULL);

    ui.home_wifi_icon = lv_label_create(ui.home_wifi_btn);
    lv_obj_set_style_text_font(ui.home_wifi_icon, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(ui.home_wifi_icon, C_TEXT, 0);
    lv_label_set_text(ui.home_wifi_icon, LV_SYMBOL_WIFI);
    lv_obj_align(ui.home_wifi_icon, LV_ALIGN_CENTER, -3, 0);

    ui.home_wifi_dot = lv_obj_create(ui.home_wifi_btn);
    lv_obj_set_size(ui.home_wifi_dot, 7, 7);
    lv_obj_set_style_radius(ui.home_wifi_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ui.home_wifi_dot, 0, 0);
    lv_obj_set_style_bg_color(ui.home_wifi_dot, C_ICE, 0);
    lv_obj_align(ui.home_wifi_dot, LV_ALIGN_TOP_RIGHT, -4, 4);
}

static void build_pomo_tile(lv_obj_t *parent) {
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    /* Left card: Circular progress ring */
    lv_obj_t *ring_card = lv_obj_create(parent);
    lv_obj_set_size(ring_card, 232, 238);
    lv_obj_set_pos(ring_card, 16, 16);
    style_card(ring_card, 22, LV_OPA_80);
    lv_obj_set_style_pad_all(ring_card, 0, 0);

    ui.pomo_arc = lv_arc_create(ring_card);
    lv_obj_set_size(ui.pomo_arc, 200, 200);
    lv_obj_center(ui.pomo_arc);
    lv_arc_set_rotation(ui.pomo_arc, 270);
    lv_arc_set_bg_angles(ui.pomo_arc, 0, 360);
    lv_arc_set_range(ui.pomo_arc, 0, 1000);
    lv_arc_set_value(ui.pomo_arc, 0);
    lv_obj_remove_style(ui.pomo_arc, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(ui.pomo_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(ui.pomo_arc, 12, LV_PART_MAIN);
    lv_obj_set_style_arc_width(ui.pomo_arc, 12, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(ui.pomo_arc, C_CARD_LIGHT, LV_PART_MAIN);
    lv_obj_set_style_arc_color(ui.pomo_arc, C_SUN, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(ui.pomo_arc, true, LV_PART_INDICATOR);

    ui.pomo_phase_lbl = lv_label_create(ring_card);
    lv_obj_set_style_text_font(ui.pomo_phase_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.pomo_phase_lbl, C_SUN, 0);
    lv_obj_align(ui.pomo_phase_lbl, LV_ALIGN_CENTER, 0, -48);

    ui.pomo_time_lbl = lv_label_create(ring_card);
    lv_obj_set_style_text_font(ui.pomo_time_lbl, &ui_font_timer_52, 0);
    lv_obj_set_style_text_color(ui.pomo_time_lbl, C_TEXT, 0);
    lv_obj_align(ui.pomo_time_lbl, LV_ALIGN_CENTER, 0, 0);

    ui.pomo_round_lbl = lv_label_create(ring_card);
    lv_obj_set_style_text_font(ui.pomo_round_lbl, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.pomo_round_lbl, C_MUTED, 0);
    lv_obj_align(ui.pomo_round_lbl, LV_ALIGN_CENTER, 0, 48);

    /* Right column: Info card + Primary CTA + Secondary row */
    lv_obj_t *info_card = lv_obj_create(parent);
    lv_obj_set_size(info_card, 204, 102);
    lv_obj_set_pos(info_card, 260, 16);
    style_card(info_card, 20, LV_OPA_80);
    lv_obj_set_style_pad_all(info_card, 14, 0);

    ui.pomo_hint_title = lv_label_create(info_card);
    lv_obj_set_style_text_font(ui.pomo_hint_title, &ui_font_22, 0);
    lv_obj_set_style_text_color(ui.pomo_hint_title, C_TEXT, 0);
    lv_obj_align(ui.pomo_hint_title, LV_ALIGN_TOP_LEFT, 0, 2);

    ui.pomo_hint_desc = lv_label_create(info_card);
    lv_obj_set_style_text_font(ui.pomo_hint_desc, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.pomo_hint_desc, C_MUTED, 0);
    lv_label_set_long_mode(ui.pomo_hint_desc, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(ui.pomo_hint_desc, 174);
    lv_obj_align(ui.pomo_hint_desc, LV_ALIGN_TOP_LEFT, 0, 38);

    ui.pomo_toggle_btn = lv_btn_create(parent);
    lv_obj_set_size(ui.pomo_toggle_btn, 204, 62);
    lv_obj_set_pos(ui.pomo_toggle_btn, 260, 130);
    style_pill_btn(ui.pomo_toggle_btn, C_CORAL, 18);
    lv_obj_add_event_cb(ui.pomo_toggle_btn, on_pomo_action, LV_EVENT_CLICKED, (void *)CE_TOGGLE);
    ui.pomo_toggle_lbl = lv_label_create(ui.pomo_toggle_btn);
    lv_obj_set_style_text_font(ui.pomo_toggle_lbl, &ui_font_22, 0);
    lv_obj_set_style_text_color(ui.pomo_toggle_lbl, C_TEXT, 0);
    lv_obj_center(ui.pomo_toggle_lbl);

    ui.pomo_reset_btn = lv_btn_create(parent);
    lv_obj_set_size(ui.pomo_reset_btn, 96, 50);
    lv_obj_set_pos(ui.pomo_reset_btn, 260, 204);
    style_pill_btn(ui.pomo_reset_btn, C_CARD_LIGHT, 16);
    lv_obj_add_event_cb(ui.pomo_reset_btn, on_pomo_action, LV_EVENT_CLICKED, (void *)CE_RESET);
    ui.pomo_reset_lbl = lv_label_create(ui.pomo_reset_btn);
    lv_obj_set_style_text_font(ui.pomo_reset_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.pomo_reset_lbl, C_TEXT, 0);
    lv_obj_center(ui.pomo_reset_lbl);

    ui.pomo_skip_btn = lv_btn_create(parent);
    lv_obj_set_size(ui.pomo_skip_btn, 96, 50);
    lv_obj_set_pos(ui.pomo_skip_btn, 368, 204);
    style_pill_btn(ui.pomo_skip_btn, C_CARD_LIGHT, 16);
    lv_obj_add_event_cb(ui.pomo_skip_btn, on_pomo_action, LV_EVENT_CLICKED, (void *)CE_SKIP);
    ui.pomo_skip_lbl = lv_label_create(ui.pomo_skip_btn);
    lv_obj_set_style_text_font(ui.pomo_skip_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.pomo_skip_lbl, C_TEXT, 0);
    lv_obj_center(ui.pomo_skip_lbl);
}

static void build_timer_tile(lv_obj_t *parent) {
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, 448, 238);
    lv_obj_set_pos(card, 16, 16);
    style_card(card, 22, LV_OPA_80);
    lv_obj_set_style_pad_all(card, 14, 0);

    ui.cd_title_lbl = lv_label_create(card);
    lv_obj_set_style_text_font(ui.cd_title_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.cd_title_lbl, C_MINT, 0);
    lv_obj_align(ui.cd_title_lbl, LV_ALIGN_TOP_LEFT, 6, 0);

    ui.cd_bar = lv_bar_create(card);
    lv_obj_set_size(ui.cd_bar, 270, 8);
    lv_bar_set_range(ui.cd_bar, 0, 1000);
    lv_bar_set_value(ui.cd_bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(ui.cd_bar, C_SLATE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(ui.cd_bar, C_MINT, LV_PART_INDICATOR);
    lv_obj_set_style_radius(ui.cd_bar, 4, LV_PART_MAIN);
    lv_obj_set_style_radius(ui.cd_bar, 4, LV_PART_INDICATOR);
    lv_obj_align(ui.cd_bar, LV_ALIGN_TOP_RIGHT, -6, 8);

    ui.cd_time_lbl = lv_label_create(card);
    lv_obj_set_style_text_font(ui.cd_time_lbl, &ui_font_clock_84, 0);
    lv_obj_set_style_text_color(ui.cd_time_lbl, C_TEXT, 0);
    lv_obj_align(ui.cd_time_lbl, LV_ALIGN_TOP_MID, 0, 26);

    static const int deltas[4] = {-60, -10, 10, 60};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = lv_btn_create(card);
        lv_obj_set_size(b, 98, 36);
        lv_obj_set_pos(b, 4 + i * 104, 118);
        style_pill_btn(b, C_PILL, 12);
        lv_obj_add_event_cb(b, on_cd_step, LV_EVENT_CLICKED, (void *)(intptr_t)deltas[i]);
        lv_obj_t *l = lv_label_create(b);
        lv_obj_set_style_text_font(l, &ui_font_18, 0);
        lv_obj_set_style_text_color(l, C_ICE, 0);
        lv_obj_center(l);
        ui.cd_step_btns[i] = b;
        ui.cd_step_lbls[i] = l;
    }

    ui.cd_reset_btn = lv_btn_create(card);
    lv_obj_set_size(ui.cd_reset_btn, 132, 48);
    lv_obj_set_pos(ui.cd_reset_btn, 4, 162);
    style_pill_btn(ui.cd_reset_btn, C_CARD_LIGHT, 16);
    lv_obj_add_event_cb(ui.cd_reset_btn, on_cd_action, LV_EVENT_CLICKED, (void *)CE_RESET);
    ui.cd_reset_lbl = lv_label_create(ui.cd_reset_btn);
    lv_obj_set_style_text_font(ui.cd_reset_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.cd_reset_lbl, C_TEXT, 0);
    lv_obj_center(ui.cd_reset_lbl);

    ui.cd_toggle_btn = lv_btn_create(card);
    lv_obj_set_size(ui.cd_toggle_btn, 272, 48);
    lv_obj_set_pos(ui.cd_toggle_btn, 144, 162);
    style_pill_btn(ui.cd_toggle_btn, C_CORAL, 16);
    lv_obj_add_event_cb(ui.cd_toggle_btn, on_cd_action, LV_EVENT_CLICKED, (void *)CE_TOGGLE);
    ui.cd_toggle_lbl = lv_label_create(ui.cd_toggle_btn);
    lv_obj_set_style_text_font(ui.cd_toggle_lbl, &ui_font_22, 0);
    lv_obj_set_style_text_color(ui.cd_toggle_lbl, C_TEXT, 0);
    lv_obj_center(ui.cd_toggle_lbl);
}

static lv_obj_t *make_slider_card(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_color_t accent,
                                  int min_v, int max_v, lv_event_cb_t cb, lv_obj_t **out_title,
                                  lv_obj_t **out_val) {
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, 220, 64);
    lv_obj_set_pos(card, x, y);
    style_card(card, 16, LV_OPA_80);
    lv_obj_set_style_pad_hor(card, 12, 0);
    lv_obj_set_style_pad_ver(card, 8, 0);

    *out_title = lv_label_create(card);
    lv_obj_set_style_text_font(*out_title, &ui_font_14, 0);
    lv_obj_set_style_text_color(*out_title, C_TEXT, 0);
    lv_obj_align(*out_title, LV_ALIGN_TOP_LEFT, 0, -2);

    *out_val = lv_label_create(card);
    lv_obj_set_style_text_font(*out_val, &ui_font_14, 0);
    lv_obj_set_style_text_color(*out_val, accent, 0);
    lv_obj_align(*out_val, LV_ALIGN_TOP_RIGHT, 0, -2);

    lv_obj_t *sl = lv_slider_create(card);
    lv_obj_set_size(sl, 188, 10);
    lv_slider_set_range(sl, min_v, max_v);
    lv_obj_align(sl, LV_ALIGN_BOTTOM_MID, 0, -4);
    /* Prevent horizontal slider drag from swiping the parent tileview */
    lv_obj_clear_flag(sl, LV_OBJ_FLAG_SCROLL_CHAIN);
    lv_obj_set_style_bg_color(sl, C_SLATE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sl, accent, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sl, C_TEXT, LV_PART_KNOB);
    lv_obj_set_style_pad_all(sl, 5, LV_PART_KNOB);
    lv_obj_set_ext_click_area(sl, 10);
    lv_obj_add_event_cb(sl, cb, LV_EVENT_ALL, NULL);
    return sl;
}

static void build_settings_tile(lv_obj_t *parent) {
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    /* Left Card: 3 Alarms with native LVGL switches */
    lv_obj_t *alarm_card = lv_obj_create(parent);
    lv_obj_set_size(alarm_card, 224, 240);
    lv_obj_set_pos(alarm_card, 14, 14);
    style_card(alarm_card, 20, LV_OPA_80);
    lv_obj_set_style_pad_all(alarm_card, 10, 0);

    ui.set_alarm_hdr = lv_label_create(alarm_card);
    lv_obj_set_style_text_font(ui.set_alarm_hdr, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.set_alarm_hdr, C_ICE, 0);
    lv_obj_align(ui.set_alarm_hdr, LV_ALIGN_TOP_LEFT, 4, 0);

    for (int i = 0; i < 3; i++) {
        lv_obj_t *row = lv_obj_create(alarm_card);
        lv_obj_set_size(row, 202, 58);
        lv_obj_set_pos(row, 0, 30 + i * 64);
        lv_obj_set_style_bg_color(row, C_PILL, 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_80, 0);
        lv_obj_set_style_radius(row, 14, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_hor(row, 10, 0);
        lv_obj_set_style_pad_ver(row, 6, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(row, on_alarm_row_tap, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        ui.alarm_time_lbls[i] = lv_label_create(row);
        lv_obj_set_style_text_font(ui.alarm_time_lbls[i], &ui_font_22, 0);
        lv_obj_set_style_text_color(ui.alarm_time_lbls[i], C_TEXT, 0);
        lv_obj_align(ui.alarm_time_lbls[i], LV_ALIGN_TOP_LEFT, 0, 0);

        ui.alarm_days_lbls[i] = lv_label_create(row);
        lv_obj_set_style_text_font(ui.alarm_days_lbls[i], &ui_font_14, 0);
        lv_obj_set_style_text_color(ui.alarm_days_lbls[i], C_SUN, 0);
        lv_obj_align(ui.alarm_days_lbls[i], LV_ALIGN_BOTTOM_LEFT, 0, 0);

        lv_obj_t *sw = lv_switch_create(row);
        lv_obj_set_size(sw, 48, 26);
        lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_set_style_bg_color(sw, C_SLATE, LV_PART_MAIN);
        lv_obj_set_style_bg_color(sw, C_MINT, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_add_event_cb(sw, on_alarm_toggle, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)i);

        ui.alarm_rows[i] = row;
        ui.alarm_switches[i] = sw;
    }

    /* Right Column: Brightness + Volume Sliders + 2x2 Quick Action Grid */
    ui.bright_slider = make_slider_card(parent, 246, 14, C_MINT, 5, 100, on_bright_event,
                                        &ui.bright_title_lbl, &ui.bright_val_lbl);
    ui.vol_slider = make_slider_card(parent, 246, 84, C_SUN, 0, 100, on_vol_event,
                                     &ui.vol_title_lbl, &ui.vol_val_lbl);

    /* Quick Action 2x2 buttons */
    lv_obj_t *b_scene = lv_btn_create(parent);
    lv_obj_set_size(b_scene, 106, 46);
    lv_obj_set_pos(b_scene, 246, 156);
    style_pill_btn(b_scene, C_CARD_LIGHT, 14);
    lv_obj_add_event_cb(b_scene, on_qa_scene, LV_EVENT_CLICKED, NULL);
    ui.qa_scene_lbl = lv_label_create(b_scene);
    lv_obj_set_style_text_font(ui.qa_scene_lbl, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.qa_scene_lbl, C_TEXT, 0);
    lv_obj_center(ui.qa_scene_lbl);

    lv_obj_t *b_wifi = lv_btn_create(parent);
    lv_obj_set_size(b_wifi, 106, 46);
    lv_obj_set_pos(b_wifi, 360, 156);
    style_pill_btn(b_wifi, C_CARD_LIGHT, 14);
    lv_obj_add_event_cb(b_wifi, on_open_network, LV_EVENT_CLICKED, NULL);
    ui.qa_wifi_lbl = lv_label_create(b_wifi);
    lv_obj_set_style_text_font(ui.qa_wifi_lbl, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.qa_wifi_lbl, C_TEXT, 0);
    lv_obj_center(ui.qa_wifi_lbl);
    ui.qa_wifi_dot = lv_obj_create(b_wifi);
    lv_obj_set_size(ui.qa_wifi_dot, 8, 8);
    lv_obj_set_style_radius(ui.qa_wifi_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ui.qa_wifi_dot, 0, 0);
    lv_obj_set_style_bg_color(ui.qa_wifi_dot, C_ICE, 0);
    lv_obj_align(ui.qa_wifi_dot, LV_ALIGN_TOP_RIGHT, -6, 6);

    lv_obj_t *b_lang = lv_btn_create(parent);
    lv_obj_set_size(b_lang, 106, 46);
    lv_obj_set_pos(b_lang, 246, 208);
    style_pill_btn(b_lang, C_CARD_LIGHT, 14);
    lv_obj_add_event_cb(b_lang, on_qa_lang, LV_EVENT_CLICKED, NULL);
    ui.qa_lang_lbl = lv_label_create(b_lang);
    lv_obj_set_style_text_font(ui.qa_lang_lbl, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.qa_lang_lbl, C_MINT, 0);
    lv_obj_center(ui.qa_lang_lbl);

    ui.qa_test_btn = lv_btn_create(parent);
    lv_obj_set_size(ui.qa_test_btn, 106, 46);
    lv_obj_set_pos(ui.qa_test_btn, 360, 208);
    style_pill_btn(ui.qa_test_btn, C_CARD_LIGHT, 14);
    lv_obj_add_event_cb(ui.qa_test_btn, on_qa_test, LV_EVENT_CLICKED, NULL);
    ui.qa_test_lbl = lv_label_create(ui.qa_test_btn);
    lv_obj_set_style_text_font(ui.qa_test_lbl, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.qa_test_lbl, C_SUN, 0);
    lv_obj_center(ui.qa_test_lbl);
}

static void build_network_panel(lv_obj_t *scr) {
    ui.net_panel = lv_obj_create(scr);
    lv_obj_set_size(ui.net_panel, LCD_W, LCD_H);
    lv_obj_set_pos(ui.net_panel, LCD_W, 0);
    lv_obj_set_style_bg_color(ui.net_panel, C_BG_DARK, 0);
    lv_obj_set_style_bg_opa(ui.net_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(ui.net_panel, 0, 0);
    lv_obj_set_style_radius(ui.net_panel, 0, 0);
    lv_obj_set_style_pad_all(ui.net_panel, 14, 0);
    lv_obj_clear_flag(ui.net_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ui.net_panel, LV_OBJ_FLAG_HIDDEN);

    /* Header row */
    lv_obj_t *back = lv_btn_create(ui.net_panel);
    lv_obj_set_size(back, 84, 36);
    lv_obj_set_pos(back, 2, 0);
    style_pill_btn(back, C_CARD_LIGHT, 12);
    lv_obj_add_event_cb(back, on_close_network, LV_EVENT_CLICKED, NULL);
    ui.net_back_lbl = lv_label_create(back);
    lv_obj_set_style_text_font(ui.net_back_lbl, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.net_back_lbl, C_TEXT, 0);
    lv_obj_center(ui.net_back_lbl);

    ui.net_title_lbl = lv_label_create(ui.net_panel);
    lv_obj_set_style_text_font(ui.net_title_lbl, &ui_font_22, 0);
    lv_obj_set_style_text_color(ui.net_title_lbl, C_TEXT, 0);
    lv_obj_set_pos(ui.net_title_lbl, 98, 5);

    ui.net_wifi_badge = lv_obj_create(ui.net_panel);
    lv_obj_set_size(ui.net_wifi_badge, LV_SIZE_CONTENT, 30);
    lv_obj_set_style_bg_color(ui.net_wifi_badge, C_PILL, 0);
    lv_obj_set_style_bg_opa(ui.net_wifi_badge, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(ui.net_wifi_badge, 15, 0);
    lv_obj_set_style_border_width(ui.net_wifi_badge, 0, 0);
    lv_obj_set_style_pad_hor(ui.net_wifi_badge, 12, 0);
    lv_obj_set_style_pad_ver(ui.net_wifi_badge, 0, 0);
    lv_obj_set_flex_flow(ui.net_wifi_badge, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ui.net_wifi_badge, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(ui.net_wifi_badge, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(ui.net_wifi_badge, LV_ALIGN_TOP_RIGHT, -2, 3);
    ui.net_wifi_lbl = lv_label_create(ui.net_wifi_badge);
    lv_obj_set_style_text_font(ui.net_wifi_lbl, &ui_font_14, 0);

    /* Card 1: NTP Time Sync */
    lv_obj_t *ntp_card = lv_obj_create(ui.net_panel);
    lv_obj_set_size(ntp_card, 448, 82);
    lv_obj_set_pos(ntp_card, 2, 48);
    style_card(ntp_card, 18, LV_OPA_90);
    lv_obj_set_style_pad_all(ntp_card, 14, 0);

    ui.net_ntp_title = lv_label_create(ntp_card);
    lv_obj_set_style_text_font(ui.net_ntp_title, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.net_ntp_title, C_TEXT, 0);
    lv_obj_align(ui.net_ntp_title, LV_ALIGN_TOP_LEFT, 0, 2);

    ui.net_ntp_status = lv_label_create(ntp_card);
    lv_obj_set_style_text_font(ui.net_ntp_status, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.net_ntp_status, C_MUTED, 0);
    lv_obj_align(ui.net_ntp_status, LV_ALIGN_BOTTOM_LEFT, 0, -2);

    ui.net_sync_btn = lv_btn_create(ntp_card);
    lv_obj_set_size(ui.net_sync_btn, 140, 44);
    lv_obj_align(ui.net_sync_btn, LV_ALIGN_RIGHT_MID, 0, 0);
    style_pill_btn(ui.net_sync_btn, C_TEAL, 14);
    lv_obj_add_event_cb(ui.net_sync_btn, on_net_sync, LV_EVENT_CLICKED, NULL);
    ui.net_sync_lbl = lv_label_create(ui.net_sync_btn);
    lv_obj_set_style_text_font(ui.net_sync_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.net_sync_lbl, C_TEXT, 0);
    lv_obj_center(ui.net_sync_lbl);

    /* Card 2: Bing Daily Wallpaper */
    lv_obj_t *bing_card = lv_obj_create(ui.net_panel);
    lv_obj_set_size(bing_card, 448, 102);
    lv_obj_set_pos(bing_card, 2, 140);
    style_card(bing_card, 18, LV_OPA_90);
    lv_obj_set_style_pad_all(bing_card, 14, 0);

    ui.net_bing_title = lv_label_create(bing_card);
    lv_obj_set_style_text_font(ui.net_bing_title, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.net_bing_title, C_TEXT, 0);
    lv_obj_align(ui.net_bing_title, LV_ALIGN_TOP_LEFT, 0, 0);

    ui.net_bing_status = lv_label_create(bing_card);
    lv_obj_set_style_text_font(ui.net_bing_status, &ui_font_14, 0);
    lv_obj_set_style_text_color(ui.net_bing_status, C_SUN, 0);
    lv_obj_align(ui.net_bing_status, LV_ALIGN_TOP_RIGHT, 0, 2);

    ui.net_update_btn = lv_btn_create(bing_card);
    lv_obj_set_size(ui.net_update_btn, 204, 42);
    lv_obj_align(ui.net_update_btn, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    style_pill_btn(ui.net_update_btn, C_TEAL, 14);
    lv_obj_add_event_cb(ui.net_update_btn, on_net_update_bing, LV_EVENT_CLICKED, NULL);
    ui.net_update_lbl = lv_label_create(ui.net_update_btn);
    lv_obj_set_style_text_font(ui.net_update_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.net_update_lbl, C_TEXT, 0);
    lv_obj_center(ui.net_update_lbl);

    ui.net_local_btn = lv_btn_create(bing_card);
    lv_obj_set_size(ui.net_local_btn, 204, 42);
    lv_obj_align(ui.net_local_btn, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    style_pill_btn(ui.net_local_btn, C_CARD_LIGHT, 14);
    lv_obj_add_event_cb(ui.net_local_btn, on_net_use_local, LV_EVENT_CLICKED, NULL);
    ui.net_local_lbl = lv_label_create(ui.net_local_btn);
    lv_obj_set_style_text_font(ui.net_local_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.net_local_lbl, C_TEXT, 0);
    lv_obj_center(ui.net_local_lbl);
}

static void build_dock(lv_obj_t *scr) {
    ui.dock = lv_obj_create(scr);
    lv_obj_set_size(ui.dock, DOCK_W, DOCK_H);
    lv_obj_set_pos(ui.dock, (LCD_W - DOCK_W) / 2, DOCK_Y_HIDE);
    style_card(ui.dock, 23, LV_OPA_90);
    lv_obj_set_style_pad_all(ui.dock, 4, 0);
    lv_obj_set_style_pad_column(ui.dock, 4, 0);
    lv_obj_set_flex_flow(ui.dock, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ui.dock, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = lv_btn_create(ui.dock);
        lv_obj_set_size(b, 106, 36);
        style_pill_btn(b, C_CARD_LIGHT, 18);
        lv_obj_add_event_cb(b, on_dock_tab, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        lv_obj_t *l = lv_label_create(b);
        lv_obj_set_style_text_font(l, &ui_font_18, 0);
        lv_obj_set_style_text_color(l, C_TEXT, 0);
        lv_obj_center(l);
        ui.dock_btns[i] = b;
        ui.dock_lbls[i] = l;
    }
    ui.dock_visible = false;
    update_dock_active(PAGE_CLOCK);
}

static void build_alert_modal(lv_obj_t *scr) {
    ui.alert_backdrop = lv_obj_create(scr);
    lv_obj_set_size(ui.alert_backdrop, LCD_W, LCD_H);
    lv_obj_set_pos(ui.alert_backdrop, 0, 0);
    lv_obj_set_style_bg_color(ui.alert_backdrop, lv_color_hex(0x050A14), 0);
    lv_obj_set_style_bg_opa(ui.alert_backdrop, LV_OPA_80, 0);
    lv_obj_set_style_border_width(ui.alert_backdrop, 0, 0);
    lv_obj_set_style_radius(ui.alert_backdrop, 0, 0);
    lv_obj_clear_flag(ui.alert_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ui.alert_backdrop, LV_OBJ_FLAG_HIDDEN);

    ui.alert_card = lv_obj_create(ui.alert_backdrop);
    lv_obj_set_size(ui.alert_card, 396, 200);
    lv_obj_center(ui.alert_card);
    style_card(ui.alert_card, 24, LV_OPA_COVER);
    lv_obj_set_style_border_width(ui.alert_card, 2, 0);
    lv_obj_set_style_border_color(ui.alert_card, C_SUN, 0);
    lv_obj_set_style_border_opa(ui.alert_card, LV_OPA_70, 0);
    lv_obj_set_style_pad_all(ui.alert_card, 18, 0);

    ui.alert_brand_lbl = lv_label_create(ui.alert_card);
    lv_obj_set_style_text_font(ui.alert_brand_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.alert_brand_lbl, C_SUN, 0);
    lv_label_set_text(ui.alert_brand_lbl, LV_SYMBOL_BELL "  PIXELPOM");
    lv_obj_align(ui.alert_brand_lbl, LV_ALIGN_TOP_MID, 0, 2);

    ui.alert_msg_lbl = lv_label_create(ui.alert_card);
    lv_obj_set_style_text_font(ui.alert_msg_lbl, &ui_font_22, 0);
    lv_obj_set_style_text_color(ui.alert_msg_lbl, C_TEXT, 0);
    lv_obj_set_style_text_align(ui.alert_msg_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(ui.alert_msg_lbl, 356);
    lv_obj_align(ui.alert_msg_lbl, LV_ALIGN_CENTER, 0, -10);

    lv_obj_t *snooze = lv_btn_create(ui.alert_card);
    lv_obj_set_size(snooze, 170, 50);
    lv_obj_align(snooze, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    style_pill_btn(snooze, C_CARD_LIGHT, 16);
    lv_obj_add_event_cb(snooze, on_alert_snooze, LV_EVENT_CLICKED, NULL);
    ui.alert_snooze_lbl = lv_label_create(snooze);
    lv_obj_set_style_text_font(ui.alert_snooze_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.alert_snooze_lbl, C_TEXT, 0);
    lv_obj_center(ui.alert_snooze_lbl);

    lv_obj_t *dismiss = lv_btn_create(ui.alert_card);
    lv_obj_set_size(dismiss, 170, 50);
    lv_obj_align(dismiss, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    style_pill_btn(dismiss, C_CORAL, 16);
    lv_obj_add_event_cb(dismiss, on_alert_dismiss, LV_EVENT_CLICKED, NULL);
    ui.alert_dismiss_lbl = lv_label_create(dismiss);
    lv_obj_set_style_text_font(ui.alert_dismiss_lbl, &ui_font_18, 0);
    lv_obj_set_style_text_color(ui.alert_dismiss_lbl, C_TEXT, 0);
    lv_obj_center(ui.alert_dismiss_lbl);
}

/* ---------- Bilingual Static Label Updates ---------- */

static void apply_language(bool en) {
    static const char *const dock_titles[2][4] = {
        {"时钟", "番茄", "倒计时", "设置"},
        {"Clock", "Focus", "Timer", "Settings"},
    };
    for (int i = 0; i < 4; i++)
        set_label_smart(ui.dock_lbls[i], dock_titles[en][i]);

    set_label_smart(ui.pomo_reset_lbl, en ? "Reset" : "重置");
    set_label_smart(ui.pomo_skip_lbl, en ? "Skip" : "跳过");

    set_label_smart(ui.cd_title_lbl, en ? "Countdown" : "倒计时");
    static const char *const steps[2][4] = {
        {"-1分", "-10秒", "+10秒", "+1分"},
        {"-1m", "-10s", "+10s", "+1m"},
    };
    for (int i = 0; i < 4; i++)
        set_label_smart(ui.cd_step_lbls[i], steps[en][i]);
    set_label_smart(ui.cd_reset_lbl, en ? "Reset" : "重置");

    set_label_smart(ui.set_alarm_hdr, en ? LV_SYMBOL_BELL " Alarms" : LV_SYMBOL_BELL " 闹钟");
    set_label_smart(ui.bright_title_lbl, en ? "Brightness" : "屏幕亮度");
    set_label_smart(ui.vol_title_lbl, en ? "Volume" : "提示音量");
    set_label_smart(ui.qa_scene_lbl, en ? LV_SYMBOL_IMAGE " Scene" : LV_SYMBOL_IMAGE " 换壁纸");
    set_label_smart(ui.qa_wifi_lbl, en ? LV_SYMBOL_WIFI " Wi-Fi" : LV_SYMBOL_WIFI " 网络");
    /* Always name the target language in that language */
    set_label_smart(ui.qa_lang_lbl, en ? "切换中文" : "English");
    set_label_smart(ui.qa_test_lbl, en ? LV_SYMBOL_AUDIO " Test" : LV_SYMBOL_AUDIO " 测试音");

    set_label_smart(ui.net_back_lbl, en ? LV_SYMBOL_LEFT " Back" : LV_SYMBOL_LEFT " 返回");
    set_label_smart(ui.net_title_lbl, en ? "Network" : "网络与壁纸");
    set_label_smart(ui.net_ntp_title, en ? "NTP Time Sync" : "网络校时 (NTP)");
    set_label_smart(ui.net_sync_lbl, en ? "Sync now" : "立即校时");
    set_label_smart(ui.net_bing_title, en ? "Bing Daily Wallpaper" : "Bing 每日壁纸");
    set_label_smart(ui.net_update_lbl, en ? "Update" : "更新壁纸");
    set_label_smart(ui.net_local_lbl, en ? "Use local" : "切回本地");

    set_label_smart(ui.alert_snooze_lbl, en ? "Snooze 5 min" : "稍后 5 分");
    set_label_smart(ui.alert_dismiss_lbl, en ? "Dismiss" : "知道了");
}

/* ---------- Periodic State Synchronization ---------- */

static void format_days(char *out, size_t cap, uint8_t mask, bool en) {
    if (mask == 0x7F) {
        snprintf(out, cap, "%s", en ? "Every day" : "每天");
        return;
    }
    if (mask == 0x1F) {
        snprintf(out, cap, "%s", en ? "Weekdays" : "工作日");
        return;
    }
    if (mask == 0x60) {
        snprintf(out, cap, "%s", en ? "Weekends" : "周末");
        return;
    }
    static const char *const cn_d[7] = {"一", "二", "三", "四", "五", "六", "日"};
    static const char *const en_d[7] = {"M", "T", "W", "T", "F", "S", "S"};
    out[0] = '\0';
    size_t pos = 0;
    for (int i = 0; i < 7; i++) {
        if (mask & (1u << i)) {
            int n = snprintf(out + pos, cap - pos, "%s%s", pos ? (en ? " " : "") : "",
                             en ? en_d[i] : cn_d[i]);
            if (n > 0 && pos + (size_t)n < cap)
                pos += (size_t)n;
        }
    }
    if (!pos)
        snprintf(out, cap, "%s", en ? "Once" : "单次");
}

static void sync_wifi_dots(void) {
    desk_t *d = ui.desk;
    int tier = d->online ? 2 : d->configured ? 1 : 0;
    if (tier == ui.last_wifi_tier)
        return;
    ui.last_wifi_tier = tier;
    lv_color_t dot = (tier == 2) ? C_MINT : (tier == 1) ? C_SUN : C_ICE;
    lv_obj_set_style_bg_color(ui.home_wifi_dot, dot, 0);
    lv_obj_set_style_text_color(ui.home_wifi_icon, tier == 2 ? C_TEXT : C_MUTED, 0);
    lv_obj_set_style_bg_color(ui.qa_wifi_dot, dot, 0);
}

static void sync_home(uint64_t ms, const struct tm *t) {
    desk_t *d = ui.desk;
    ce_engine_t *e = &d->engine;
    bool en = d->options.english;

    /* Auto-hide floating dock on Home when timer expires */
    if (d->page == PAGE_CLOCK && !ui.network_open && ui.dock_visible && ms >= d->menu_until) {
        set_dock_visible(false, true);
    }

    char tbuf[16];
    if (t)
        snprintf(tbuf, sizeof(tbuf), "%02d:%02d", t->tm_hour, t->tm_min);
    else
        snprintf(tbuf, sizeof(tbuf), "--:--");

    set_label_smart(ui.home_time_shadow, tbuf);
    set_label_smart(ui.home_time, tbuf);

    bool show_sec = (t != NULL) && d->options.seconds;
    set_hidden_if(ui.home_sec_badge, !show_sec);
    if (show_sec) {
        char sbuf[16];
        snprintf(sbuf, sizeof(sbuf), "%02d", t->tm_sec);
        set_label_smart(ui.home_sec_lbl, sbuf);
    }

    char dbuf[64];
    int date_col = t ? 1 : 0;
    if (!t) {
        snprintf(dbuf, sizeof(dbuf), "%s",
                 en ? (d->configured ? "Sync via Wi-Fi" : "Sync via web") : "网页校时或连接网络");
    } else if (en) {
        static const char *const day[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
        static const char *const mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                          "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
        snprintf(dbuf, sizeof(dbuf), "%s, %s %02d", day[t->tm_wday % 7], mon[t->tm_mon % 12],
                 t->tm_mday);
    } else {
        static const char *const dow[] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};
        snprintf(dbuf, sizeof(dbuf), "%02d月%02d日 %s", t->tm_mon + 1, t->tm_mday,
                 dow[t->tm_wday % 7]);
    }
    if (date_col != ui.last_home_date_col) {
        ui.last_home_date_col = date_col;
        lv_obj_set_style_text_color(ui.home_date_lbl, date_col ? C_TEXT : C_SUN, 0);
    }
    set_label_smart(ui.home_date_lbl, dbuf);

    set_hidden_if(ui.home_pomo_badge, !e->pomo.running);
    if (e->pomo.running) {
        int s = (int)((e->pomo.remaining_ms + 999) / 1000);
        int focus = (e->phase == CE_FOCUS) ? 1 : 0;
        char pbuf[48];
        snprintf(pbuf, sizeof(pbuf), "%s %02d:%02d",
                 en ? (focus ? "Focus" : "Break") : (focus ? "专注" : "休息"), s / 60, s % 60);
        set_label_smart(ui.home_pomo_lbl, pbuf);
        if (focus != ui.last_home_pomo_focus) {
            ui.last_home_pomo_focus = focus;
            lv_obj_set_style_text_color(ui.home_pomo_lbl, focus ? C_SUN : C_MINT, 0);
            lv_obj_set_style_border_color(ui.home_pomo_badge, focus ? C_SUN : C_MINT, 0);
        }
    }

    set_hidden_if(ui.home_timer_badge, !e->countdown.running);
    if (e->countdown.running) {
        int s = (int)((e->countdown.remaining_ms + 999) / 1000);
        char cbuf[24];
        snprintf(cbuf, sizeof(cbuf), "%02d:%02d", s / 60, s % 60);
        set_label_smart(ui.home_timer_lbl, cbuf);
    }

    const char *st = "";
    int st_col = 0;
    if (!e->countdown.running) {
        if (e->snoozed) {
            st = en ? "Snoozed" : "稍后";
            st_col = 1;
        } else if (!d->options.volume) {
            st = en ? "Muted" : "静音";
            st_col = 2;
        } else if (e->cfg.alarms[0].enabled || e->cfg.alarms[1].enabled ||
                   e->cfg.alarms[2].enabled) {
            st = LV_SYMBOL_BELL;
            st_col = 1;
        }
    }
    if (st_col != ui.last_home_status_col) {
        ui.last_home_status_col = st_col;
        lv_obj_set_style_text_color(ui.home_status_lbl, st_col == 2 ? C_ICE : C_SUN, 0);
    }
    set_label_smart(ui.home_status_lbl, st);
    sync_wifi_dots();
}

static void sync_pomo(void) {
    desk_t *d = ui.desk;
    ce_engine_t *e = &d->engine;
    bool en = d->options.english;
    int s = (int)((e->pomo.remaining_ms + 999) / 1000);

    static const char *const phases[2][3] = {
        {"专注中", "短休息", "长休息"},
        {"Focus", "Short Break", "Long Break"},
    };
    bool focus = (e->phase == CE_FOCUS);
    if (e->phase != ui.last_pomo_phase) {
        ui.last_pomo_phase = e->phase;
        lv_color_t accent = focus ? C_SUN : C_MINT;
        lv_obj_set_style_text_color(ui.pomo_phase_lbl, accent, 0);
        lv_obj_set_style_arc_color(ui.pomo_arc, accent, LV_PART_INDICATOR);
    }
    set_label_smart(ui.pomo_phase_lbl, phases[en][e->phase]);

    char tbuf[24];
    snprintf(tbuf, sizeof(tbuf), "%02d:%02d", s / 60, s % 60);
    set_label_smart(ui.pomo_time_lbl, tbuf);

    char rbuf[32];
    snprintf(rbuf, sizeof(rbuf), en ? "Round %d / %d" : "第 %d / %d 轮", e->round, e->cfg.rounds);
    set_label_smart(ui.pomo_round_lbl, rbuf);

    uint32_t total = (e->phase == CE_FOCUS   ? e->cfg.focus_min
                      : e->phase == CE_SHORT ? e->cfg.short_min
                                             : e->cfg.long_min) *
                     60000u;
    int pct = total ? (int)(1000u - (uint32_t)((uint64_t)e->pomo.remaining_ms * 1000u / total)) : 0;
    if (pct < 0)
        pct = 0;
    if (pct > 1000)
        pct = 1000;
    if (pct != ui.last_pomo_pct) {
        ui.last_pomo_pct = pct;
        lv_arc_set_value(ui.pomo_arc, (int16_t)pct);
    }

    set_label_smart(ui.pomo_hint_title, en ? (focus ? "Stay Focused" : "Recharge")
                                           : (focus ? "保持专注" : "放松休息"));
    char hbuf[96];
    if (en)
        snprintf(hbuf, sizeof(hbuf), "Focus %dm / Break %dm\nLong break %dm", e->cfg.focus_min,
                 e->cfg.short_min, e->cfg.long_min);
    else
        snprintf(hbuf, sizeof(hbuf), "专注 %d 分 · 短休 %d 分\n长休 %d 分钟", e->cfg.focus_min,
                 e->cfg.short_min, e->cfg.long_min);
    set_label_smart(ui.pomo_hint_desc, hbuf);

    int running = e->pomo.running ? 1 : 0;
    if (running != ui.last_pomo_running) {
        ui.last_pomo_running = running;
        lv_obj_set_style_bg_color(ui.pomo_toggle_btn, running ? C_TEAL : C_CORAL, 0);
    }
    set_label_smart(ui.pomo_toggle_lbl,
                    running ? (en ? LV_SYMBOL_PAUSE "  Pause" : LV_SYMBOL_PAUSE "  暂停")
                            : (en ? LV_SYMBOL_PLAY "  Start" : LV_SYMBOL_PLAY "  开始"));
}

static void sync_timer(void) {
    desk_t *d = ui.desk;
    ce_engine_t *e = &d->engine;
    bool en = d->options.english;
    int s = (int)((e->countdown.remaining_ms + 999) / 1000);

    char tbuf[24];
    snprintf(tbuf, sizeof(tbuf), "%02d:%02d", s / 60, s % 60);
    set_label_smart(ui.cd_time_lbl, tbuf);

    uint32_t total = e->cfg.countdown_sec * 1000u;
    int pct = total ? (int)(1000u - (uint32_t)((uint64_t)e->countdown.remaining_ms * 1000u / total))
                    : 0;
    if (pct < 0)
        pct = 0;
    if (pct > 1000)
        pct = 1000;
    if (pct != ui.last_cd_pct) {
        ui.last_cd_pct = pct;
        lv_bar_set_value(ui.cd_bar, pct, LV_ANIM_OFF);
    }

    int running = e->countdown.running ? 1 : 0;
    for (int i = 0; i < 4; i++)
        set_state_if(ui.cd_step_btns[i], LV_STATE_DISABLED, running != 0);

    if (running != ui.last_cd_running) {
        ui.last_cd_running = running;
        lv_obj_set_style_bg_color(ui.cd_toggle_btn, running ? C_TEAL : C_CORAL, 0);
    }
    set_label_smart(ui.cd_toggle_lbl,
                    running ? (en ? LV_SYMBOL_PAUSE "  Pause" : LV_SYMBOL_PAUSE "  暂停")
                            : (en ? LV_SYMBOL_PLAY "  Start" : LV_SYMBOL_PLAY "  开始"));
}

static void sync_settings(uint64_t ms) {
    desk_t *d = ui.desk;
    bool en = d->options.english;

    ui.syncing_widgets = true;
    for (int i = 0; i < 3; i++) {
        const ce_alarm_t *a = &d->engine.cfg.alarms[i];
        char tbuf[16];
        snprintf(tbuf, sizeof(tbuf), "%02d:%02d", a->hour, a->minute);
        set_label_smart(ui.alarm_time_lbls[i], tbuf);
        char dbuf[40];
        format_days(dbuf, sizeof(dbuf), a->days, en);
        set_label_smart(ui.alarm_days_lbls[i], dbuf);
        bool was_on = lv_obj_has_state(ui.alarm_switches[i], LV_STATE_CHECKED);
        if (a->enabled != was_on) {
            set_state_if(ui.alarm_switches[i], LV_STATE_CHECKED, a->enabled);
            lv_obj_set_style_text_color(ui.alarm_days_lbls[i], a->enabled ? C_SUN : C_MUTED, 0);
        }
    }

    if (!ui.dragging_bright) {
        if (lv_slider_get_value(ui.bright_slider) != d->options.brightness)
            lv_slider_set_value(ui.bright_slider, d->options.brightness, LV_ANIM_OFF);
        char bbuf[16];
        snprintf(bbuf, sizeof(bbuf), "%d%%", d->options.brightness);
        set_label_smart(ui.bright_val_lbl, bbuf);
    }
    if (!ui.dragging_vol) {
        if (lv_slider_get_value(ui.vol_slider) != d->options.volume)
            lv_slider_set_value(ui.vol_slider, d->options.volume, LV_ANIM_OFF);
        char vbuf[16];
        snprintf(vbuf, sizeof(vbuf), "%d%%", d->options.volume);
        set_label_smart(ui.vol_val_lbl, vbuf);
    }
    ui.syncing_widgets = false;

    sync_wifi_dots();

    int testing = (ms < d->test_until) ? 1 : 0;
    if (testing != ui.last_testing) {
        ui.last_testing = testing;
        lv_obj_set_style_bg_color(ui.qa_test_btn, testing ? C_TEAL : C_CARD_LIGHT, 0);
    }
}

static void sync_network(bool has_time) {
    desk_t *d = ui.desk;
    bool en = d->options.english;
    bool daily = (d->options.scene == BING);
    bool syncing = d->online && d->syncing;

    const char *wifi = !d->configured ? (en ? "Set Wi-Fi on web" : "网页设置 Wi-Fi")
                       : d->online    ? (en ? "Wi-Fi connected" : "Wi-Fi 已连接")
                                      : (en ? "Wi-Fi offline" : "Wi-Fi 未连接");
    set_label_smart(ui.net_wifi_lbl, wifi);
    int wcol = d->online ? 1 : 0;
    if (wcol != ui.last_net_wifi_col) {
        ui.last_net_wifi_col = wcol;
        lv_obj_set_style_text_color(ui.net_wifi_lbl, wcol ? C_MINT : C_SUN, 0);
    }

    const char *ntp = syncing  ? (en ? "Syncing..." : "NTP 校时中...")
                      : d->ntp ? (en ? "Synced" : "NTP 已同步")
                               : (en ? "Not synced" : "NTP 未同步");
    set_label_smart(ui.net_ntp_status, ntp);
    int ncol = syncing ? 2 : d->ntp ? 1 : 0;
    if (ncol != ui.last_net_ntp_col) {
        ui.last_net_ntp_col = ncol;
        lv_obj_set_style_text_color(ui.net_ntp_status,
                                    ncol == 2 ? C_SUN : ncol == 1 ? C_MINT : C_MUTED, 0);
    }

    set_state_if(ui.net_sync_btn, LV_STATE_DISABLED, !(d->configured && !d->syncing));

    const char *bst;
    int bcol = 0; /* 0: SUN, 1: MINT, 2: ICE */
    if (!daily) {
        bst = d->configured ? (en ? "Update to enable" : "更新后开启") : (en ? "Off" : "未开启");
        bcol = 2;
    } else if (!d->online) {
        bst = en ? "Waiting for Wi-Fi" : "等待联网";
    } else if (!has_time) {
        bst = en ? "Waiting for time" : "等待校时";
    } else if (d->downloading) {
        bst = en ? "Downloading..." : "下载中...";
    } else if (d->download_failed) {
        bst = en ? "Retry pending" : "失败待重试";
    } else if (d->today) {
        bst = en ? "Updated today" : "今日已更新";
        bcol = 1;
    } else {
        bst = en ? "Update pending" : "等待更新";
    }
    set_label_smart(ui.net_bing_status, bst);
    if (bcol != ui.last_net_bing_col) {
        ui.last_net_bing_col = bcol;
        lv_obj_set_style_text_color(ui.net_bing_status,
                                    bcol == 1 ? C_MINT : bcol == 2 ? C_ICE : C_SUN, 0);
    }

    bool can_refresh = d->configured && (d->options.scene != BING || !d->downloading);
    set_state_if(ui.net_update_btn, LV_STATE_DISABLED, !can_refresh);
    set_state_if(ui.net_local_btn, LV_STATE_DISABLED, d->options.scene < LOCAL_SCENES);
}

static void sync_alert(uint64_t ms) {
    desk_t *d = ui.desk;
    unsigned a = d->engine.alerts;
    if (a) {
        bool en = d->options.english;
        const char *msg;
        if (a & (a - 1))
            msg = en ? "Multiple reminders" : "有多项到时提醒";
        else if (a & CE_FOCUS_DONE)
            msg = en ? "Focus complete. Take a break!" : "专注完成，休息一下";
        else if (a & CE_BREAK_DONE)
            msg = en ? "Break over. Time to focus!" : "休息结束，准备专注";
        else if (a & CE_COUNTDOWN_DONE)
            msg = en ? "Time's up!" : "倒计时结束";
        else
            msg = en ? "Alarm ringing" : "闹钟响了";
        set_label_smart(ui.alert_msg_lbl, msg);
        int blink = (ms % 1000 < 500) ? 1 : 0;
        if (blink != ui.last_alert_blink) {
            ui.last_alert_blink = blink;
            lv_obj_set_style_text_color(ui.alert_brand_lbl, blink ? C_MINT : C_SUN, 0);
        }
        if (!ui.alert_visible) {
            ui.alert_visible = true;
            lv_obj_clear_flag(ui.alert_backdrop, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(ui.alert_backdrop);
            animate_prop(ui.alert_backdrop, anim_opa_cb, 0, LV_OPA_80, 180);
        }
    } else if (ui.alert_visible) {
        ui.alert_visible = false;
        lv_obj_add_flag(ui.alert_backdrop, LV_OBJ_FLAG_HIDDEN);
    }
}

/* ---------- Public API ---------- */

bool ui_lvgl_init(desk_t *desk, ui_interaction_cb_t on_interaction) {
    memset(&ui, 0, sizeof(ui));
    ui.desk = desk;
    ui.on_interact = on_interaction;
    ui.last_scene = -1;
    ui.last_flip = -1;
    ui.last_en = -1;
    ui.last_scrim_opa = -1;
    ui.last_pomo_pct = -1;
    ui.last_pomo_phase = -1;
    ui.last_pomo_running = -1;
    ui.last_cd_pct = -1;
    ui.last_cd_running = -1;
    ui.last_testing = -1;
    ui.last_wifi_tier = -1;
    ui.last_net_wifi_col = -1;
    ui.last_net_ntp_col = -1;
    ui.last_net_bing_col = -1;
    ui.last_alert_blink = -1;
    ui.last_home_date_col = -1;
    ui.last_home_status_col = -1;
    ui.last_home_pomo_focus = -1;

    ui.bg_buf = heap_caps_malloc(LCD_W * LCD_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    if (!ui.bg_buf)
        return false;

    ui.bg_dsc.header.always_zero = 0;
    ui.bg_dsc.header.w = LCD_W;
    ui.bg_dsc.header.h = LCD_H;
    ui.bg_dsc.header.cf = LV_IMG_CF_TRUE_COLOR;
    ui.bg_dsc.data_size = LCD_W * LCD_H * sizeof(uint16_t);
    ui.bg_dsc.data = (const uint8_t *)ui.bg_buf;

    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, C_BG_DARK, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    /* Layer 0: Wallpaper image */
    ui.bg_img = lv_img_create(scr);
    lv_img_set_src(ui.bg_img, &ui.bg_dsc);
    lv_obj_set_pos(ui.bg_img, 0, 0);
    lv_obj_set_size(ui.bg_img, LCD_W, LCD_H);

    /* Layer 1: Animated translucent dark scrim */
    ui.scrim = lv_obj_create(scr);
    lv_obj_set_size(ui.scrim, LCD_W, LCD_H);
    lv_obj_set_pos(ui.scrim, 0, 0);
    lv_obj_set_style_bg_color(ui.scrim, C_BG_DARK, 0);
    lv_obj_set_style_bg_opa(ui.scrim, 35, 0);
    lv_obj_set_style_border_width(ui.scrim, 0, 0);
    lv_obj_set_style_radius(ui.scrim, 0, 0);
    lv_obj_clear_flag(ui.scrim, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    /* Layer 2: Horizontal swipeable Tileview */
    ui.tileview = lv_tileview_create(scr);
    lv_obj_set_size(ui.tileview, LCD_W, LCD_H);
    lv_obj_set_pos(ui.tileview, 0, 0);
    lv_obj_set_style_bg_opa(ui.tileview, LV_OPA_TRANSP, 0);
    lv_obj_set_scrollbar_mode(ui.tileview, LV_SCROLLBAR_MODE_OFF);
    lv_obj_add_event_cb(ui.tileview, on_tile_changed, LV_EVENT_VALUE_CHANGED, NULL);

    for (int i = 0; i < 4; i++) {
        lv_dir_t dirs = (i == 0)   ? LV_DIR_RIGHT
                        : (i == 3) ? LV_DIR_LEFT
                                   : (LV_DIR_LEFT | LV_DIR_RIGHT);
        ui.tiles[i] = lv_tileview_add_tile(ui.tileview, (uint8_t)i, 0, dirs);
        lv_obj_set_style_bg_opa(ui.tiles[i], LV_OPA_TRANSP, 0);
        lv_obj_set_style_pad_all(ui.tiles[i], 0, 0);
    }

    build_home_tile(ui.tiles[PAGE_CLOCK]);
    build_pomo_tile(ui.tiles[PAGE_POMO]);
    build_timer_tile(ui.tiles[PAGE_TIMER]);
    build_settings_tile(ui.tiles[PAGE_SETTINGS]);

    /* Layer 3: Slide-in Network & Wallpaper panel */
    build_network_panel(scr);

    /* Layer 4: Floating Bottom Pill Dock */
    build_dock(scr);

    /* Layer 5: Alert Modal */
    build_alert_modal(scr);

    set_scrim_for_page(PAGE_CLOCK, false);
    /* Pre-populate all tiles so swiping immediately shows crisp content */
    apply_language(desk->options.english);
    ui.last_en = desk->options.english ? 1 : 0;
    sync_pomo();
    sync_timer();
    sync_settings(0);
    sync_network(false);
    return true;
}

void ui_lvgl_sync(uint64_t ms, const struct tm *local) {
    desk_t *d = ui.desk;
    if (!d)
        return;

    /* 180-degree display + touch flip */
    int flip = d->options.flip ? 1 : 0;
    if (flip != ui.last_flip) {
        ui.last_flip = flip;
        bsp_display_set_flip(d->options.flip);
    }

    /* Wallpaper update only when scene or picture revision changes */
    uint32_t rev = picture_revision(d->options.scene);
    if (d->options.scene != ui.last_scene || rev != ui.last_pic_rev) {
        ui.last_scene = d->options.scene;
        ui.last_pic_rev = rev;
        update_wallpaper_buffer(d->options.scene);
    }

    /* Bilingual text refresh on language change */
    int en = d->options.english ? 1 : 0;
    if (en != ui.last_en) {
        ui.last_en = en;
        apply_language(d->options.english);
        /* Refresh all tiles so adjacent pages also reflect the new language */
        sync_pomo();
        sync_timer();
        sync_settings(ms);
        sync_network(local != NULL);
    }

    /* Keep Clock Home & active page up to date without redundant invalidations */
    sync_home(ms, local);
    if (d->page == PAGE_POMO)
        sync_pomo();
    else if (d->page == PAGE_TIMER)
        sync_timer();
    else if (d->page == PAGE_SETTINGS)
        sync_settings(ms);
    else if (d->page == PAGE_NETWORK)
        sync_network(local != NULL);

    sync_alert(ms);
}

void ui_lvgl_on_config_changed(uint64_t ms, const struct tm *local) {
    ui.last_en = -1;
    ui.last_pomo_pct = -1;
    ui.last_cd_pct = -1;
    ui_lvgl_sync(ms, local);
}
