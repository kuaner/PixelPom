/* Run in firmware/
 * cc -std=c11 -Wall -Wextra -Werror -Isrc \
 *   -fsanitize=address,undefined -fno-omit-frame-pointer tests/test_desk.c \
 *   src/desk.c src/clock_engine.c -o /tmp/pixelpom-desk && /tmp/pixelpom-desk */
#include "desk.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

/* A synthetic RGB565 background keeps these tests independent of filesystem,
 * firmware assets, the clock, local timezone and display hardware. */
static uint16_t background[PIXELS];
static struct {
    uint16_t before[32], pixels[PIXELS], after[32];
} frame;
static const struct tm monday = {
    .tm_year = 126, .tm_mon = 11, .tm_mday = 14, .tm_wday = 1, .tm_hour = 7, .tm_min = 30,
};

static void render(desk_t *d, uint64_t ms, const struct tm *local)
{
    memset(frame.before, 0xa5, sizeof(frame.before));
    memset(frame.after, 0x5a, sizeof(frame.after));
    memset(frame.pixels, 0, sizeof(frame.pixels));
    for (unsigned i = 0; i < PIXELS; ++i) background[i] = (uint16_t)(0x4000u + i % 256u);
    desk_render(d, frame.pixels, background, ms, local);
    for (unsigned i = 0; i < 32; ++i) {
        assert(frame.before[i] == 0xa5a5 && frame.after[i] == 0x5a5a);
    }
    for (unsigned i = 0; i < PIXELS; ++i) assert(background[i] == 0x4000u + i % 256u);
    assert(memcmp(frame.pixels, background, PIC_SIZE) != 0);
    if (!d->page && !d->engine.alerts) assert(frame.pixels[240 * 80] == background[240 * 80]);
}

/* Compare regions instead of freezing the entire image into a golden file.
 * Animated stars and network status should not mask a missing clock digit. */
static uint32_t region(int x, int y, int w, int h)
{
    uint32_t hash = 2166136261u;
    for (int row = y; row < y + h; row++)
        for (int col = x; col < x + w; col++)
            hash = (hash ^ frame.pixels[row * 240 + col]) * 16777619u;
    return hash;
}

static desk_t fresh(void)
{
    settings_t s;
    desk_t d;
    desk_defaults(&s);
    desk_init(&d, &s);
    return d;
}

static void clock_faces_and_brightness(void)
{
    desk_t d = fresh();
    assert(d.options.brightness == 75 && d.options.night && !d.options.seconds);
    assert(desk_brightness(&d, NULL) == 75);
    struct tm t = monday;
    for (int hour = 0; hour < 24; ++hour) {
        t.tm_hour = hour;
        assert(desk_brightness(&d, &t) == (hour < 7 || hour >= 22 ? 14 : 75));
    }
    settings_t s = d.options;
    s.night = false;
    desk_configure(&d, &s, 0);
    assert(desk_brightness(&d, &t) == 75);
    s.night = true;
    s.brightness = 10;
    desk_configure(&d, &s, 0);
    assert(desk_brightness(&d, &t) == 10);

    render(&d, 0, NULL);
    uint32_t placeholder = region(35, 14, 170, 48);
    uint32_t prompt = region(0, 139, 120, 13);
    t.tm_min = 59;
    t.tm_sec = 59;
    render(&d, 0, &t);
    assert(region(35, 14, 170, 48) != placeholder && region(0, 139, 120, 13) != prompt);
    uint32_t hidden = region(210, 47, 15, 13);
    uint32_t offline = region(221, 139, 16, 13);
    d.online = true;
    s.seconds = true;
    desk_configure(&d, &s, 0);
    render(&d, 0, &t);
    assert(region(210, 47, 15, 13) != hidden && region(221, 139, 16, 13) != offline);

    /* Exercise every digit, midnight, noon, all weekday labels and 23:59. */
    uint32_t previous = placeholder;
    for (int minute = 0; minute < 1440; minute++) {
        t.tm_hour = minute / 60;
        t.tm_min = minute % 60;
        t.tm_wday = minute % 7;
        render(&d, 60000ull * minute, &t);
        uint32_t digits = region(35, 14, 170, 48);
        assert(digits != previous && digits != placeholder);
        previous = digits;
    }
}

static void menu_and_settings(void)
{
    desk_t d = fresh();
    desk_tap(&d, -1, 130, 1);
    desk_tap(&d, 240, 130, 1);
    desk_tap(&d, 120, -1, 1);
    desk_tap(&d, 120, 160, 1);
    assert(!d.page && !d.menu_until);
    desk_tap(&d, 215, 159, 100); /* Immediately left of the Wi-Fi shortcut. */
    assert(!d.page && d.menu_until == 6100);
    render(&d, 6099, NULL);
    uint32_t menu = region(0, 130, 240, 30);
    render(&d, 6100, NULL);
    assert(region(0, 130, 240, 30) != menu);
    desk_tap(&d, 210, 145, 6101); /* Expired menu requires a new first touch. */
    assert(!d.page && d.menu_until > 6101);
    desk_tap(&d, 120, 40, 6102);
    assert(!d.menu_until);
    desk_tap(&d, 30, 40, 6103);
    for (int page = 1; page <= 3; page++) {
        desk_tap(&d, page * 60 + 30, 145, 6103 + page);
        assert(d.page == page && !d.menu_until);
        render(&d, 6103 + page, NULL);
        uint32_t selected = region(0, 130, 240, 30);
        assert(selected != menu);
        menu = selected;
    }
    for (int i = 0; i < CE_ALARM_COUNT; ++i) {
        d.dirty = false;
        desk_tap(&d, 213, 13 + 26 * i, 6110 + i);
        assert(d.dirty && d.engine.cfg.alarms[i].enabled && d.options.timers.alarms[i].enabled);
    }
    render(&d, 6113, &monday);
    for (int i = 1; i <= LOCAL_SCENES; i++) {
        desk_tap(&d, 20, 100, 6120 + i);
        assert(d.options.scene == i % LOCAL_SCENES);
    }
    desk_tap(&d, 94, 100, 6200);
    assert(d.options.brightness == 80 && !d.preview);
    desk_tap(&d, 200, 100, 6201);
    assert(d.preview && d.options.volume == 40);
    desk_tap(&d, 30, 145, 6202);
    assert(!d.page && !d.menu_until);
}

static void settings_controls(void)
{
    desk_t d = fresh();
    desk_tap(&d, 120, 90, 0);
    desk_tap(&d, 228, 145, 1); /* Nav bar is never obscured by the Wi-Fi shortcut. */
    assert(d.page == 3);
    desk_tap(&d, 168, 77, 2);
    assert(d.engine.cfg.alarms[2].enabled && !d.test_sound);
    d.dirty = false;
    d.options.volume = 0;
    render(&d, 2, NULL);
    uint32_t speaker = region(160, 79, 40, 50);
    uint32_t muted = region(200, 79, 40, 50);
    desk_tap(&d, 180, 104, 3);
    assert(d.test_sound && d.test_until == 2403 && !d.preview && !d.options.volume && !d.dirty);
    d.test_sound = false; /* Device consumes this one-shot request immediately. */
    render(&d, 100, NULL);
    assert(region(160, 79, 40, 50) != speaker && region(200, 79, 40, 50) == muted);
    desk_tap(&d, 199, 129, 2402);
    assert(!d.test_sound && !d.preview && !d.dirty);
    render(&d, 2403, NULL);
    assert(region(160, 79, 40, 50) == speaker);
    desk_tap(&d, 160, 78, 2403);
    assert(d.test_sound && !d.options.volume && !d.preview && !d.dirty);
    d.test_sound = false;

    /* Check both sides of shared boundaries, also at the upper and lower tap limits. */
    desk_tap(&d, 200, 78, 4900);
    assert(d.options.volume == 20 && d.preview && d.dirty && !d.test_sound);
    d.preview = d.dirty = false;
    d.options.volume = 100;
    desk_tap(&d, 239, 129, 4901);
    assert(!d.options.volume && d.preview && d.dirty && !d.test_sound);
    d.preview = d.dirty = false;
    desk_tap(&d, 111, 129, 4902);
    desk_tap(&d, 76, 78, 4903);
    assert(d.options.brightness == 100 && d.dirty && !d.preview && !d.test_sound);
    render(&d, 4903, NULL);
    desk_tap(&d, 39, 78, 4904);
    assert(d.options.scene == 1 && d.page == 3);
    d.dirty = false;
    desk_tap(&d, 40, 78, 4905);
    assert(d.page == 4 && !d.dirty);
    desk_tap(&d, 210, 145, 4906);
    assert(d.page == 3);
    desk_tap(&d, 75, 129, 4907);
    assert(d.page == 4 && !d.dirty && d.options.scene == 1);
}

static void network_shortcut(void)
{
    desk_t d = fresh();
    render(&d, 0, &monday);
    uint32_t unconfigured = region(216, 136, 24, 18);
    uint32_t date = region(0, 136, 100, 18);
    d.configured = true;
    render(&d, 0, &monday);
    uint32_t connecting = region(216, 136, 24, 18);
    assert(unconfigured != connecting);
    d.online = true;
    render(&d, 0, &monday);
    assert(region(216, 136, 24, 18) != connecting && region(216, 136, 24, 18) != unconfigured);
    assert(region(0, 136, 100, 18) == date);
    d.online = d.configured = false;
    desk_tap(&d, 228, 145, 0);
    assert(d.page == 4 && !d.menu_until && !d.dirty);
    desk_tap(&d, 30, 145, 1);
    desk_tap(&d, 120, 80, 2);
    desk_tap(&d, 228, 117, 3);
    assert(d.page == 4 && !d.menu_until);
    desk_tap(&d, 30, 145, 4);
    desk_tap(&d, 216, 130, 5);
    assert(d.page == 4);
    desk_tap(&d, 30, 145, 6);
    desk_tap(&d, 239, 159, 7);
    assert(d.page == 4);

    /* Running countdown replaces the icon. Both the normal menu and the
     * dedicated network tile must stay reachable without pausing it. */
    desk_tap(&d, 150, 145, 8);
    desk_tap(&d, 130, 110, 9);
    desk_tap(&d, 30, 145, 10);
    desk_tap(&d, 228, 145, 11);
    assert(d.page == 0 && d.menu_until == 6011 && d.engine.countdown.running);
    desk_tap(&d, 228, 117, 12);
    assert(!d.page && !d.menu_until);
    desk_tap(&d, 228, 145, 13);
    desk_tap(&d, 228, 145, 14);
    desk_tap(&d, 58, 104, 15);
    assert(d.page == 4 && d.engine.countdown.running);
    desk_tick(&d, 600009, NULL);
    assert(d.engine.alerts == CE_COUNTDOWN_DONE);
    d.configured = true;
    render(&d, 600009, NULL);
    desk_tap(&d, 180, 46, 600010);
    assert(!d.sync_now && d.engine.alerts);
    desk_tap(&d, 60, 108, 600011); /* Snooze captures the lower left button. */
    assert(d.engine.snoozed && !d.refresh_wallpaper && d.options.scene == 0);
}

static void network_actions(bool english)
{
    desk_t d = fresh();
    settings_t s = d.options;
    s.english = english;
    s.scene = 4;
    desk_configure(&d, &s, 0);
    desk_tap(&d, 228, 145, 1);
    render(&d, 1, NULL);
    uint32_t setup = region(120, 4, 110, 22);
    uint32_t disabled = region(6, 94, 110, 28);
    desk_tap(&d, 180, 46, 2);
    desk_tap(&d, 60, 108, 3);
    desk_tap(&d, 180, 108, 4);
    assert(!d.sync_now && !d.refresh_wallpaper && !d.dirty && d.options.scene == 4);

    d.configured = true;
    render(&d, 5, NULL);
    uint32_t offline = region(120, 4, 110, 22);
    assert(offline != setup && region(6, 94, 110, 28) != disabled);
    desk_tap(&d, 119, 46, 6);
    desk_tap(&d, 180, 27, 7);
    desk_tap(&d, 180, 65, 8);
    desk_tap(&d, 60, 89, 9);
    assert(!d.sync_now && !d.refresh_wallpaper && !d.dirty);
    desk_tap(&d, 120, 28, 10);
    assert(d.sync_now && !d.dirty);
    d.sync_now = false;
    desk_tap(&d, 119, 90, 11);
    assert(d.refresh_wallpaper && d.options.scene == BING && d.dirty);
    d.refresh_wallpaper = d.dirty = false;
    render(&d, 11, NULL);
    uint32_t wait_network = region(126, 72, 106, 15);

    d.online = true;
    render(&d, 12, NULL);
    assert(region(120, 4, 110, 22) != offline);
    uint32_t wait_time = region(126, 72, 106, 15);
    uint32_t unsynced = region(34, 39, 82, 15);
    assert(wait_time != wait_network);
    desk_tap(&d, 180, 46, 13);
    assert(d.sync_now && !d.dirty);
    d.sync_now = false;
    d.syncing = true;
    render(&d, 13, NULL);
    uint32_t syncing = region(34, 39, 82, 15);
    assert(syncing != unsynced);
    desk_tap(&d, 180, 46, 14);
    assert(!d.sync_now);
    d.ntp = true;
    d.syncing = false;
    render(&d, 15, &monday);
    assert(region(34, 39, 82, 15) != syncing && region(34, 39, 82, 15) != unsynced);
    uint32_t waiting = region(126, 72, 106, 15);
    assert(waiting != wait_time);
    d.downloading = true;
    render(&d, 16, &monday);
    uint32_t downloading = region(126, 72, 106, 15);
    assert(downloading != waiting && region(6, 94, 110, 28) == disabled);
    desk_tap(&d, 60, 108, 17);
    assert(!d.refresh_wallpaper && !d.dirty);
    d.downloading = false;
    d.download_failed = true;
    render(&d, 18, &monday);
    uint32_t failed = region(126, 72, 106, 15);
    assert(failed != downloading && failed != waiting);
    desk_tap(&d, 60, 108, 19);
    assert(d.refresh_wallpaper && !d.dirty); /* Retry does not rewrite NVS. */
    d.refresh_wallpaper = d.download_failed = false;
    d.today = true;
    render(&d, 20, &monday);
    assert(region(126, 72, 106, 15) != failed && region(126, 72, 106, 15) != waiting);
    desk_tap(&d, 60, 108, 21);
    assert(d.refresh_wallpaper && !d.dirty); /* Also allow an explicit re-fetch. */
    d.online = false;
    desk_tap(&d, 120, 129, 22);
    assert(!d.refresh_wallpaper && d.dirty && d.options.scene == 4);
    d.online = true;
    render(&d, 23, &monday);
    uint32_t local = region(0, 68, 240, 61);
    d.downloading = d.download_failed = true;
    render(&d, 24, &monday);
    assert(region(0, 68, 240, 61) == local); /* Stale network state stays hidden. */

    s.scene = BING;
    desk_init(&d, &s); /* Cold boot on Bing with no remembered local scene. */
    desk_tap(&d, 228, 145, 25);
    desk_tap(&d, 180, 108, 26);
    assert(d.dirty && !d.refresh_wallpaper && d.options.scene == 0);
}

static void timer_controls(bool english)
{
    desk_t d = fresh();
    d.options.english = english;
    desk_tap(&d, 10, 10, 0);
    desk_tap(&d, 90, 145, 1);
    desk_tap(&d, 120, 105, 100);
    assert(d.engine.pomo.running);
    desk_tick(&d, 1100, NULL);
    desk_tap(&d, 120, 105, 1100);
    assert(!d.engine.pomo.running && d.engine.pomo.remaining_ms == 1499000);
    desk_tap(&d, 210, 105, 1200);
    assert(d.engine.phase == CE_SHORT && !d.engine.completed);
    render(&d, 1200, NULL);
    desk_tap(&d, 30, 105, 1300);
    assert(d.engine.phase == CE_FOCUS && d.engine.pomo.remaining_ms == 1500000);

    desk_tap(&d, 150, 145, 1400);
    const unsigned expected[] = {540, 530, 540, 600};
    for (int i = 0; i < 4; i++) {
        desk_tap(&d, 30 + i * 60, 70, 1500 + i);
        assert(d.options.timers.countdown_sec == expected[i] && d.dirty);
        assert(d.engine.countdown.remaining_ms == 1000u * expected[i]);
    }
    for (int i = 0; i < 10; i++) desk_tap(&d, 30, 70, 1600 + i);
    assert(d.engine.cfg.countdown_sec == 1);
    desk_tap(&d, 150, 105, 2000);
    desk_tap(&d, 210, 70, 2001);
    assert(d.engine.countdown.running && d.engine.cfg.countdown_sec == 1);
    render(&d, 2001, NULL);
    desk_tick(&d, 3000, NULL);
    assert(d.engine.alerts == CE_COUNTDOWN_DONE);
    render(&d, 3000, NULL);
    desk_tap(&d, 180, 105, 3001);
    assert(!d.engine.alerts && !d.engine.countdown.running);
    desk_tap(&d, 30, 105, 3002);
    assert(d.engine.countdown.remaining_ms == 1000);
    settings_t s = d.options;
    s.timers.countdown_sec = 5999;
    desk_configure(&d, &s, 4000);
    desk_tap(&d, 210, 70, 4001);
    assert(d.engine.cfg.countdown_sec == 5999);
    render(&d, 4001, NULL);
}

static void background_timers(bool english)
{
    desk_t d = fresh();
    settings_t s = d.options;
    s.english = english;
    s.timers.focus_min = s.timers.long_min = s.timers.rounds = 1;
    s.timers.countdown_sec = 60;
    s.timers.auto_next = true;
    desk_configure(&d, &s, 0);
    desk_tap(&d, 10, 10, 0);
    desk_tap(&d, 90, 145, 1);
    desk_tap(&d, 120, 105, 2);
    desk_tap(&d, 150, 145, 2);
    desk_tap(&d, 150, 105, 2);
    desk_tap(&d, 30, 145, 3);
    desk_tick(&d, 30002, NULL);
    assert(!d.page && d.engine.pomo.remaining_ms == 30000 && d.engine.countdown.remaining_ms == 30000);
    render(&d, 30002, NULL);
    uint32_t both = region(122, 139, 110, 13);
    desk_tick(&d, 60002, NULL);
    assert(d.engine.alerts == (CE_FOCUS_DONE | CE_COUNTDOWN_DONE));
    assert(d.engine.pomo.running && d.engine.phase == CE_LONG && !d.engine.countdown.running);
    render(&d, 60002, NULL);
    uint32_t multiple = region(40, 64, 160, 13);
    desk_tap(&d, 210, 145, 60003);
    assert(!d.page && !d.menu_until && d.engine.alerts); /* Modal absorbs navigation. */
    desk_tap(&d, 180, 105, 60004);
    render(&d, 60004, NULL);
    assert(!d.engine.alerts && region(122, 139, 110, 13) != both);
    desk_tap(&d, 10, 10, 60005);
    desk_tap(&d, 90, 145, 60006);
    render(&d, 60006, NULL);
    desk_tick(&d, 120002, &monday);
    assert(d.engine.alerts == CE_BREAK_DONE && d.engine.phase == CE_FOCUS);
    render(&d, 120002, &monday);
    assert(region(40, 64, 160, 13) != multiple);
    desk_tick(&d, 150002, &monday);
    assert(!d.engine.alerts && d.engine.pomo.running);
    desk_tick(&d, 180002, &monday);
    assert(d.engine.alerts == CE_FOCUS_DONE);
    render(&d, 180002, &monday);
}

static void alarm_and_independent_snooze(bool english)
{
    desk_t d = fresh();
    settings_t s = d.options;
    s.english = english;
    s.timers.alarms[0] = (ce_alarm_t){7, 30, 1, true};
    s.timers.alarms[1] = (ce_alarm_t){7, 31, 1, true};
    s.timers.alarms[2] = (ce_alarm_t){7, 32, 1, true};
    desk_configure(&d, &s, 0);
    struct tm t = monday;
    t.tm_wday = 0;
    t.tm_mday--;
    desk_tick(&d, 100, &t);
    assert(!d.engine.alerts);
    desk_tick(&d, 1000, &monday);
    assert(d.engine.alerts == CE_ALARM(0) && d.ringing_until == 31000);
    render(&d, 1000, &monday);
    desk_tap(&d, 60, 105, 2000);
    desk_tick(&d, 3000, &monday);
    assert(d.engine.snoozed == CE_ALARM(0) && !d.engine.alerts);
    render(&d, 3000, &monday);

    /* Neither a manual nor a timed dismissal may drop another alarm's snooze. */
    t = monday;
    ++t.tm_min;
    desk_tick(&d, 61000, &t);
    assert(d.engine.alerts == CE_ALARM(1));
    desk_tap(&d, 180, 105, 61001);
    assert(!d.engine.alerts && d.engine.snoozed == CE_ALARM(0));
    ++t.tm_min;
    desk_tick(&d, 121000, &t);
    desk_tick(&d, 150999, &t);
    assert(d.engine.alerts == CE_ALARM(2));
    desk_tick(&d, 151000, &t);
    assert(!d.engine.alerts && d.engine.snoozed == CE_ALARM(0));
    desk_tick(&d, 301999, NULL);
    assert(!d.engine.alerts);
    desk_tick(&d, 302000, NULL);
    assert(d.engine.alerts == CE_ALARM(0) && !d.engine.snoozed);
    desk_tap(&d, 180, 105, 302001);
    assert(!d.engine.alerts);
}

static void offline_language_switch(void)
{
    desk_t d = fresh();
    assert(!d.options.english && !d.configured && !d.online);
    desk_tap(&d, 120, 80, 1);
    desk_tap(&d, 90, 145, 2);
    desk_tap(&d, 120, 105, 3);
    desk_tap(&d, 150, 145, 4);
    desk_tap(&d, 150, 105, 5);
    desk_tap(&d, 210, 145, 6);
    desk_tap(&d, 20, 104, 7);
    desk_tap(&d, 213, 13, 8);
    desk_tick(&d, 1000, &monday);
    assert(d.engine.alerts == CE_ALARM(0));
    desk_tap(&d, 136, 84, 1001);
    assert(!d.options.english); /* An alert always takes priority over Settings. */
    desk_tap(&d, 60, 105, 1002);
    assert(d.engine.snoozed == CE_ALARM(0) && d.engine.pomo.running && d.engine.countdown.running);

    ce_engine_t before;
    memcpy(&before, &d.engine, sizeof before);
    d.dirty = false;
    render(&d, 1003, &monday);
    uint32_t chinese = region(0, 0, 240, 160);
    uint32_t clock = region(46, 7, 30, 13);
    uint32_t wifi = region(49, 88, 18, 13);
    uint32_t globe = region(128, 88, 16, 12);
    uint32_t toggle = region(112, 105, 48, 15);
    desk_tap(&d, 136, 104, 1003);
    assert(d.options.english && d.page == 3 && d.dirty && d.options.scene == 1);
    assert(d.options.tz == 480 && d.options.brightness == 75 && d.options.volume == 35);
    assert(!d.preview && !d.test_sound && !d.sync_now && !d.refresh_wallpaper);
    assert(!memcmp(&before, &d.engine, sizeof before));
    render(&d, 1003, &monday);
    assert(region(0, 0, 240, 160) != chinese && region(112, 105, 48, 15) != toggle);
    assert(region(46, 7, 30, 13) == clock && region(49, 88, 18, 13) == wifi);
    assert(region(128, 88, 16, 12) == globe);

    /* A saved preference also selects English immediately after initialization. */
    desk_t other;
    desk_init(&other, &d.options);
    assert(other.options.english && other.options.scene == 1 && other.engine.cfg.alarms[0].enabled);
    d.dirty = false;
    desk_tap(&d, 112, 78, 1004);
    assert(!d.options.english && d.dirty);
    render(&d, 1004, &monday);
    assert(region(0, 0, 240, 160) == chinese);
    desk_tap(&d, 159, 129, 1005);
    assert(d.options.english && d.page == 3 && !d.test_sound);
    assert(!memcmp(&before, &d.engine, sizeof before));
    desk_tap(&d, 58, 104, 1006);
    assert(d.page == 4 && d.options.english);
    desk_tap(&d, 30, 145, 1007);
    desk_tick(&d, 3000, &monday);
    assert(!d.engine.alerts && d.engine.snoozed == CE_ALARM(0));
    assert(d.engine.pomo.remaining_ms == before.pomo.remaining_ms - 2000);
    assert(d.engine.countdown.remaining_ms == before.countdown.remaining_ms - 2000);
}

static void english_layout(void)
{
    desk_t d = fresh();
    struct tm t = monday;
    d.menu_until = 6000;
    for (int page = 0; page <= 4; ++page) {
        d.page = page;
        d.options.english = false;
        render(&d, 0, &t);
        uint32_t body = region(0, 0, 240, 130);
        uint32_t nav = region(0, 130, 240, 30);
        d.options.english = true;
        render(&d, 0, &t);
        assert(body != region(0, 0, 240, 130) && nav != region(0, 130, 240, 30));
    }
    d.page = 0;
    d.menu_until = 0;
    render(&d, 0, NULL);
    uint32_t prompt = region(0, 139, 100, 13);
    d.configured = true;
    render(&d, 0, NULL);
    assert(region(0, 139, 100, 13) != prompt);
    d.configured = false;
    uint32_t days[7], months[12];
    for (int i = 0; i < 12; ++i) {
        t.tm_mon = i;
        t.tm_wday = i % 7;
        render(&d, 0, &t);
        assert(region(0, 139, 100, 13) != prompt);
        months[i] = region(41, 139, 18, 13);
        for (int j = 0; j < i; j++) assert(months[i] != months[j]);
        if (i < 7) {
            days[i] = region(11, 139, 18, 13);
            for (int j = 0; j < i; j++) assert(days[i] != days[j]);
        }
    }
    uint32_t date = region(0, 139, 100, 13);
    uint32_t signal = region(216, 139, 24, 13);
    ce_pomo(&d.engine, CE_START, 0);
    render(&d, 0, NULL);
    assert(region(0, 139, 100, 13) == prompt);
    uint32_t focus = region(100, 139, 70, 13);
    d.engine.snoozed = CE_ALARM(0);
    render(&d, 0, &t);
    assert(region(0, 139, 100, 13) == date && region(216, 139, 24, 13) == signal);
    assert(region(100, 139, 70, 13) == focus);
    const unsigned events[] = {CE_FOCUS_DONE, CE_BREAK_DONE, CE_COUNTDOWN_DONE,
                               CE_ALARM(0), CE_ALARM(0) | CE_COUNTDOWN_DONE};
    uint32_t messages[5];
    for (unsigned i = 0; i < sizeof events / sizeof *events; ++i) {
        d.engine.alerts = events[i];
        d.options.english = false;
        render(&d, 0, &t);
        uint32_t message = region(20, 64, 200, 13);
        uint32_t buttons = region(26, 89, 188, 31);
        d.options.english = true;
        render(&d, 0, &t);
        messages[i] = region(20, 64, 200, 13);
        assert(messages[i] != message && region(26, 89, 188, 31) != buttons);
        for (unsigned j = 0; j < i; j++) assert(messages[i] != messages[j]);
    }
}

int main(void)
{
    clock_faces_and_brightness();
    menu_and_settings();
    settings_controls();
    network_shortcut();
    offline_language_switch();
    english_layout();
    for (int en = 0; en <= 1; en++) {
        network_actions(en);
        timer_controls(en);
        background_timers(en);
        alarm_and_independent_snooze(en);
    }
    puts("PixelPom bilingual desk renderer, touch and notification tests passed");
    return 0;
}
