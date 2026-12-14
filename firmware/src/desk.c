/* Device and interactive WebAssembly preview share this pixel renderer.
 * All coordinates are half the physical size. The screen scales exactly 2x. */
#include "desk.h"
#include <string.h>
#include "glyphs.h"

#define RGB(r, g, b) (((r) >> 3) << 11 | ((g) >> 2) << 5 | ((b) >> 3))
#define WHITE RGB(255, 252, 221)
#define INK RGB(12, 28, 52)
#define SHADOW RGB(12, 47, 76)
#define SLATE RGB(44, 67, 94)
#define SUN RGB(255, 215, 108)
#define MINT RGB(98, 235, 185)
#define RED RGB(250, 94, 67)
#define ICE RGB(174, 219, 238)
#define MIST RGB(142, 172, 193)
#define TEAL RGB(22, 102, 107)

enum { PAGE_SETTINGS = 3, PAGE_NETWORK = 4 };
enum { ALARMS_END = 78, SYNC_TOP = 28, SYNC_END = 65, WALLPAPER_TOP = 90 };
enum { SCENE, WIFI, LIGHT, LANGUAGE, SPEAKER, VOLUME, TILES };
/* Leave extra room for English on the language switch. Rendering and taps
 * share the same edges in both languages. */
static const uint8_t tile_x[TILES + 1] = {0, 40, 76, 112, 160, 200, 240};
static int tile_center(int i) {
    return (tile_x[i] + tile_x[i + 1]) / 2;
}

static const uint8_t digit[][9] = {
    {62, 99, 99, 99, 99, 99, 99, 99, 62},  {12, 28, 60, 12, 12, 12, 12, 12, 62},
    {62, 99, 3, 3, 30, 48, 96, 96, 127},   {126, 3, 3, 3, 62, 3, 3, 3, 126},
    {6, 14, 30, 54, 102, 102, 127, 6, 6},  {127, 96, 96, 96, 126, 3, 3, 99, 62},
    {62, 96, 96, 96, 126, 99, 99, 99, 62}, {127, 3, 3, 6, 12, 24, 24, 24, 24},
    {62, 99, 99, 99, 62, 99, 99, 99, 62},  {62, 99, 99, 99, 63, 3, 3, 3, 62},
    {0, 0, 3, 3, 0, 3, 3, 0, 0},           {0, 0, 0, 0, 62, 0, 0, 0, 0}};

void desk_defaults(settings_t *s) {
    *s = (settings_t){.brightness = 75, .volume = 35, .tz = 480, .night = true};
    ce_defaults(&s->timers);
}
void desk_init(desk_t *d, const settings_t *s) {
    *d = (desk_t){.options = *s};
    if (s->scene < LOCAL_SCENES)
        d->local_scene = s->scene;
    ce_init(&d->engine, &s->timers);
}
void desk_configure(desk_t *d, const settings_t *s, uint64_t ms) {
    ce_configure(&d->engine, &s->timers, ms);
    d->options = *s;
    if (s->scene < LOCAL_SCENES)
        d->local_scene = s->scene;
    if (s->scene != BING)
        d->refresh_wallpaper = false;
}

static void use_local(desk_t *d) {
    if (d->options.scene < LOCAL_SCENES)
        d->local_scene = (d->options.scene + 1) % LOCAL_SCENES;
    d->options.scene = d->local_scene;
    d->refresh_wallpaper = false;
    d->dirty = true;
}

static bool can_sync(const desk_t *d) {
    return d->configured && !d->syncing;
}
static bool can_refresh(const desk_t *d) {
    return d->configured && (d->options.scene != BING || !d->downloading);
}
static void network_tap(desk_t *d, int x, int y) {
    /* Configured devices can queue a request while disconnected. The local
     * wallpaper remains available even when there is no saved network. */
    if (y >= SYNC_TOP && y < SYNC_END && x >= 120 && can_sync(d))
        d->sync_now = true;
    if (y < WALLPAPER_TOP)
        return;
    if (x >= 120) {
        if (d->options.scene >= LOCAL_SCENES)
            use_local(d);
    } else if (can_refresh(d)) {
        if (d->options.scene != BING) {
            d->options.scene = BING;
            d->dirty = true;
        }
        d->refresh_wallpaper = true;
    }
}
int desk_brightness(const desk_t *d, const struct tm *t) {
    int b = d->options.brightness;
    return b > 14 && d->options.night && t && (t->tm_hour >= 22 || t->tm_hour < 7) ? 14 : b;
}
void desk_tick(desk_t *d, uint64_t ms, const struct tm *t) {
    if (ce_tick(&d->engine, ms, t))
        d->ringing_until = ms + 30000;
    if (d->engine.alerts && ms >= d->ringing_until)
        ce_dismiss(&d->engine, d->engine.alerts);
}

void desk_tap(desk_t *d, int x, int y, uint64_t ms) {
    if (x < 0 || x >= 240 || y < 0 || y >= 160)
        return;
    ce_engine_t *e = &d->engine;
    if (e->alerts) {
        if (y >= 88 && y <= 129) {
            if (x < 120)
                ce_snooze(e, CE_ALL_ALERTS, ms);
            else
                ce_dismiss(e, e->alerts);
        }
        return;
    }
    if (!d->page) {
        bool menu = ms < d->menu_until;
        /* The countdown replaces the signal icon. Do not leave an invisible
         * shortcut in its place, or let it intercept the Settings tab. */
        if (!e->countdown.running && x >= 216 && (menu ? y >= 102 && y < 130 : y >= 130)) {
            d->page = PAGE_NETWORK;
            d->menu_until = 0;
            return;
        }
        if (!menu) {
            d->menu_until = ms + 6000;
            return;
        }
    }
    if (y >= 130) {
        d->page = x / 60;
        d->menu_until = 0;
        return;
    }
    if (!d->page) {
        d->menu_until = 0;
        return;
    }
    if (d->page == 1 && y >= 90) {
        ce_pomo(e, x < 66 ? CE_RESET : x < 174 ? CE_TOGGLE : CE_SKIP, ms);
    } else if (d->page == 2) {
        if (y >= 90)
            ce_countdown(e, x < 82 ? CE_RESET : CE_TOGGLE, ms);
        else if (y >= 61 && !e->countdown.running) {
            int seconds = (int)e->cfg.countdown_sec + (int[]){-60, -10, 10, 60}[x / 60];
            ce_set_countdown(e, seconds < 1 ? 1 : seconds, ms);
            d->options.timers = e->cfg;
            d->dirty = true;
        }
    } else if (d->page == PAGE_SETTINGS) {
        if (y < ALARMS_END) {
            ce_config_t c = e->cfg;
            ce_alarm_t *a = &c.alarms[y / 26];
            a->enabled = !a->enabled;
            if (!a->days)
                a->days = 127;
            ce_configure(e, &c, ms);
            d->options.timers = e->cfg;
        } else if (x < tile_x[SCENE + 1]) {
            use_local(d);
            return;
        } else if (x < tile_x[WIFI + 1]) {
            d->page = PAGE_NETWORK;
            return;
        } else if (x < tile_x[LIGHT + 1]) {
            d->options.brightness =
                d->options.brightness >= 100 ? 20 : (d->options.brightness / 20 + 1) * 20;
        } else if (x < tile_x[LANGUAGE + 1]) {
            d->options.english = !d->options.english;
        } else if (x < tile_x[SPEAKER + 1]) {
            if (ms >= d->test_until) {
                d->test_sound = true;
                d->test_until = ms + 2400;
            }
            return;
        } else {
            d->options.volume = d->options.volume >= 100 ? 0 : (d->options.volume / 20 + 1) * 20;
            d->preview = true;
        }
        d->dirty = true;
    } else if (d->page == PAGE_NETWORK)
        network_tap(d, x, y);
}

static void rect(uint16_t *p, int x, int y, int w, int h, uint16_t c) {
    if (x < 0 || y < 0 || x + w > 240 || y + h > 160)
        return;
    for (int i = 0; i < h; i++) {
        uint16_t *q = p + (y + i) * 240 + x;
        for (int j = 0; j < w; j++)
            q[j] = c;
    }
}
static void box(uint16_t *p, int x, int y, int w, int h, uint16_t c) {
    rect(p, x + 3, y, w - 6, h, c);
    rect(p, x, y + 3, w, h - 6, c);
    rect(p, x + 1, y + 1, w - 2, h - 2, c);
}
/* 16 x 12 sprites share the text baseline. */
enum icon { ICON_SIGNAL, ICON_SIGNAL_BOLD, ICON_LANDSCAPE, ICON_SPEAKER, ICON_CLOCK, ICON_GLOBE };
static void icon(uint16_t *p, int x, int y, enum icon id, uint16_t c) {
    static const uint16_t rows[][12] = {
        /* Two open arcs. A lighter weight sits alongside the date, while
         * the heavier one matches the other sprites in Settings. */
        [ICON_SIGNAL] = {0, 0x07c0, 0x1830, 0x2008, 0x4384, 0x0c60, 0x1010},
        [ICON_SIGNAL_BOLD] = {0, 0x07c0, 0x1ff0, 0x3018, 0x600c, 0x07c0, 0x0c60, 0x1830},
        [ICON_LANDSCAPE] = {0x7ffe, 0xffff, 0xc01b, 0xc61b, 0xcf03, 0xdfb3,
                            0xff7b, 0xfeff, 0xfdff, 0xc003, 0xffff, 0x7ffe},
        [ICON_SPEAKER] = {0x0380, 0x0786, 0x0fb3, 0xff9b, 0xff8b, 0xff8b,
                          0xff8b, 0xff8b, 0xff9b, 0x0fb3, 0x0786, 0x0380},
        [ICON_CLOCK] = {0x07e0, 0x0ff0, 0x1998, 0x318c, 0x318c, 0x318c,
                        0x31ec, 0x30ec, 0x300c, 0x1818, 0x0ff0, 0x07e0},
        [ICON_GLOBE] = {0x07e0, 0x1db8, 0x1818, 0x3ffc, 0x324c, 0x324c,
                        0x324c, 0x324c, 0x3ffc, 0x1818, 0x1db8, 0x07e0},
    };
    for (int j = 0; j < 12; j++)
        for (int i = 0; i < 16; i++)
            if (rows[id][j] & (0x8000u >> i))
                p[(y + j) * 240 + x + i] = c;
}
/* Echo the four-point glints in the sky. One pixel of shadow keeps the
 * icon legible on a photo without covering it with a solid badge. */
static void wifi_icon(uint16_t *p, int cx, int y, const desk_t *d, bool bold) {
    uint16_t arcs = d->online ? WHITE : MIST;
    uint16_t light = d->online ? MINT : d->configured ? SUN : ICE;
    int cy = y + (bold ? 9 : 8);
    for (int shadow = 1; shadow >= 0; --shadow) {
        icon(p, cx - 7, y + shadow, bold ? ICON_SIGNAL_BOLD : ICON_SIGNAL, shadow ? INK : arcs);
        rect(p, cx - 1, cy + shadow, 3, 1, shadow ? INK : light);
        rect(p, cx, cy - 1 + shadow, 1, 3, shadow ? INK : light);
    }
}
static void dim(uint16_t *p, int start, int end) {
    for (int i = start * 240; i < end * 240; i++)
        p[i] = ((p[i] & 0xf7de) >> 1) + ((INK & 0xf7de) >> 1);
}
/* Only compile-time strings and decimal digits pass through this UTF-8 decoder. */
static unsigned next(const char **s) {
    unsigned ch = (unsigned char)*(*s)++;
    if (ch < 128)
        return ch;
    unsigned n = ch < 224 ? 1 : 2;
    ch &= n == 1 ? 31 : 15;
    while (n--)
        ch = (ch << 6) | (*(*s)++ & 63);
    return ch;
}
static void text(uint16_t *p, int x, int y, const char *s, uint16_t c) {
    while (*s) {
        unsigned u = next(&s);
        int lo = 0, hi = (int)(sizeof(glyphs) / sizeof(*glyphs));
        while (lo < hi) {
            int a = (lo + hi) / 2;
            if (glyphs[a][0] < u) {
                lo = a + 1;
                continue;
            }
            if (glyphs[a][0] > u) {
                hi = a;
                continue;
            }
            for (int j = 0; j < 12; j++) {
                unsigned bits = glyphs[a][j + 1];
                for (int i = 0; bits; i++, bits >>= 1)
                    if (bits & 1)
                        p[(y + j) * 240 + x + i] = c;
            }
            break;
        }
        x += u < 128 ? 6 : 12;
    }
}
static void label(uint16_t *p, int x, int y, const char *s, uint16_t c) {
    const char *q = s;
    while (*q)
        x -= next(&q) < 128 ? 3 : 6;
    text(p, x, y + 1, s, INK);
    text(p, x, y, s, c);
}
static void pair(char *p, int n) {
    p[0] = '0' + (n / 10) % 10;
    p[1] = '0' + n % 10;
}
static void smalltime(uint16_t *p, int x, int y, int h, int m, uint16_t c) {
    char str[] = "00:00";
    pair(str, h);
    pair(str + 3, m);
    label(p, x, y, str, c);
}
static void large(uint16_t *p, int y, int a, int b, int size, uint16_t color) {
    const int codes[] = {a < 0 ? 11 : a / 10, a < 0 ? 11 : a % 10, 10, b < 0 ? 11 : b / 10,
                         b < 0 ? 11 : b % 10};
    for (int j = 2; j >= 0; j--) {
        int x = 120 - 17 * size + (j == 2 ? 1 : 0);
        for (int k = 0; k < 5; k++) {
            int w = k == 2 ? 2 : 7;
            for (int row = 0; row < 9; row++) {
                for (int col = 0; col < w; col++)
                    if (digit[codes[k]][row] & (1 << (w - 1 - col)))
                        rect(p, x + col * size, y + j + row * size, size, size, j ? SHADOW : color);
            }
            x += (w + 1) * size;
        }
    }
}
static void button(uint16_t *p, int x, int y, int w, int h, const char *s, uint16_t c) {
    box(p, x, y + 2, w, h, INK);
    box(p, x, y, w, h, c);
    label(p, x + w / 2, y + (h - 12) / 2, s, WHITE);
}
static void navbar(uint16_t *p, int page, bool en) {
    rect(p, 0, 130, 240, 30, INK);
    static const char *const titles[][4] = {{"时钟", "番茄", "倒计时", "设置"},
                                           {"Clock", "Pomodoro", "Timer", "Settings"}};
    for (int i = 0; i < 4; i++) {
        if (page == i)
            box(p, i * 60 + 2, 133, 56, 24, SLATE);
        label(p, 30 + i * 60, 139, titles[en][i], i == page ? SUN : WHITE);
    }
}
static void countdown_label(uint16_t *p, int x, int y, const ce_timer_t *timer, uint16_t color) {
    int s = (int)((timer->remaining_ms + 999) / 1000);
    smalltime(p, x, y, s / 60, s % 60, color);
}
static void home(desk_t *d, uint16_t *p, uint64_t ms, const struct tm *t) {
    ce_engine_t *e = &d->engine;
    bool en = d->options.english;
    bool menu = ms < d->menu_until;
    /* Soft glints, placed in the sky and left clear of the clock face. */
    for (int i = 0; i < 6; i++) {
        int x = 7 + (i * 73) % 226, y = 5 + (i * 13) % 42;
        if (x > 29 && x < 211 && y > 12)
            continue;
        int step = (ms / 400 + i * 3) % 15;
        if (step < 5)
            rect(p, x, y, 1, 1, WHITE);
        if (step == 2) {
            rect(p, x - 1, y, 3, 1, WHITE);
            rect(p, x, y - 1, 1, 3, WHITE);
        }
    }
    large(p, 14, t ? t->tm_hour : -1, t ? t->tm_min : -1, 5, WHITE);
    if (t && d->options.seconds) {
        char s[] = "00";
        pair(s, t->tm_sec);
        label(p, 217, 47, s, WHITE);
    }
    int y = menu ? 111 : 139;
    dim(p, y - 4, y + 16);
    if (!t) {
        const char *hint = d->configured ? "Sync via Wi-Fi" : "Sync via web";
        label(p, en ? 52 : 63, y, en ? hint : "网页校时或连接网络", SUN);
    } else if (en) {
        static const char *const day[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
        static const char *const month[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                            "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
        char date[] = "Mon, Jan 00";
        memcpy(date, day[t->tm_wday], 3);
        memcpy(date + 5, month[t->tm_mon], 3);
        pair(date + 9, t->tm_mday);
        label(p, 44, y, date, WHITE);
    } else {
        const char *dow[] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};
        char date[] = "00 / 00";
        pair(date, t->tm_mon + 1);
        pair(date + 5, t->tm_mday);
        label(p, 35, y, date, WHITE);
        label(p, 75, y, dow[t->tm_wday], WHITE);
    }
    if (e->pomo.running) {
        bool focus = e->phase == CE_FOCUS;
        label(p, en ? 117 : 139, y, en ? (focus ? "Focus" : "Break") : (focus ? "专注" : "休息"), SUN);
        countdown_label(p, en ? 153 : 171, y, &e->pomo, SUN);
    }
    if (e->countdown.running)
        countdown_label(p, 213, y, &e->countdown, MINT);
    else {
        int status_x = en ? 194 : 204;
        if (e->snoozed)
            label(p, status_x, y, en ? "Snoozed" : "稍后", SUN);
        else if (!d->options.volume)
            label(p, status_x, y, en ? "Muted" : "静音", ICE);
        else if (e->cfg.alarms[0].enabled || e->cfg.alarms[1].enabled || e->cfg.alarms[2].enabled)
            label(p, status_x, y, en ? "Alarm" : "闹钟", SUN);
        wifi_icon(p, 225, y, d, false);
    }
    if (menu)
        navbar(p, 0, en);
}
static void timers(desk_t *d, uint16_t *p) {
    ce_engine_t *e = &d->engine;
    bool pom = d->page == 1;
    bool en = d->options.english;
    ce_timer_t *timer = pom ? &e->pomo : &e->countdown;
    int s = (timer->remaining_ms + 999) / 1000;
    dim(p, 0, 130);
    if (pom) {
        char progress[] = "00 / 00";
        pair(progress, e->round);
        pair(progress + 5, e->cfg.rounds);
        static const char *const phases[][3] = {{"专注", "短休息", "长休息"},
                                               {"Focus", "Short break", "Long break"}};
        label(p, en ? 83 : 89, 6, phases[en][e->phase],
              e->phase == CE_FOCUS ? SUN : MINT);
        label(p, en ? 154 : 147, 6, progress, WHITE);
        uint32_t total = (e->phase == CE_FOCUS   ? e->cfg.focus_min
                          : e->phase == CE_SHORT ? e->cfg.short_min
                                                 : e->cfg.long_min) *
                         60000u;
        rect(p, 35, 77, 170, 4, SLATE);
        rect(p, 35, 77, 170 - (int)(170 * timer->remaining_ms / total), 4,
             e->phase == CE_FOCUS ? SUN : MINT);
        button(p, 6, 94, 56, 29, en ? "Reset" : "重置", SLATE);
        button(p, 178, 94, 56, 29, en ? "Skip" : "跳过", SLATE);
    } else {
        static const char *const steps[][4] = {{"-1分", "-10秒", "+10秒", "+1分"},
                                              {"-1 min", "-10 s", "+10 s", "+1 min"}};
        label(p, 120, 5, en ? "Countdown" : "倒计时", MINT);
        if (!timer->running)
            for (int i = 0; i < 4; i++)
                button(p, 4 + 60 * i, 63, 52, 21, steps[en][i], SLATE);
        button(p, 6, 94, 70, 29, en ? "Reset" : "重置", SLATE);
    }
    large(p, 21, s / 60, s % 60, pom ? 5 : 4, WHITE);
    const char *action = timer->running ? (en ? "Pause" : "暂停") : (en ? "Start" : "开始");
    button(p, pom ? 68 : 82, 94, pom ? 104 : 152, 29, action, RED);
    navbar(p, d->page, en);
}
static void level(uint16_t *p, int x, int value, uint16_t color) {
    char percent[] = "100%";
    pair(percent + 1, value);
    label(p, x, 85, percent + (value < 10 ? 2 : value < 100 ? 1 : 0), color);
    rect(p, x - 14, 100, 28, 3, INK);
    rect(p, x - 14, 100, 28 * value / 100, 3, color);
}
static void settings(desk_t *d, uint16_t *p, uint64_t ms) {
    bool en = d->options.english;
    static const char *const days[][7] = {{"一", "二", "三", "四", "五", "六", "日"},
                                         {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"}};
    dim(p, 0, 130);
    dim(p, 0, 130);
    for (int i = 0; i < 3; i++) {
        int y = i * 26 + 7;
        const ce_alarm_t *a = &d->engine.cfg.alarms[i];
        label(p, 23, y, en ? "Alarm" : "闹钟", ICE);
        smalltime(p, 61, y, a->hour, a->minute, WHITE);
        for (int k = 0; k < 7; k++)
            label(p, en ? 90 + k * 15 : 95 + k * 13, y, days[en][k],
                  a->days & (1 << k) ? SUN : SLATE);
        box(p, 193, y - 3, 40, 18, a->enabled ? MINT : SLATE);
        box(p, a->enabled ? 217 : 195, y - 1, 14, 14, WHITE);
    }
    /* Always name the target language in that language, even before setup. */
    static const char *const titles[][TILES] = {
        {"换壁纸", "网络", "亮度", "English", "测试音", "音量"},
        {"Scene", "Wi-Fi", "Light", "中文", "Test", "Volume"},
    };
    bool testing = ms < d->test_until;
    for (int i = 0; i < TILES; i++) {
        int x = tile_x[i], width = tile_x[i + 1] - x - 2;
        box(p, x + 1, 82, width, 44, INK);
        box(p, x + 1, 80, width, 44, i == SPEAKER && testing ? TEAL : SLATE);
        label(p, tile_center(i), 106, titles[en][i], WHITE);
    }
    icon(p, tile_center(SCENE) - 8, 88, ICON_LANDSCAPE, ICE);
    wifi_icon(p, tile_center(WIFI), 88, d, true);
    level(p, tile_center(LIGHT), d->options.brightness, MINT);
    icon(p, tile_center(LANGUAGE) - 8, 88, ICON_GLOBE, MINT);
    icon(p, tile_center(SPEAKER) - 8, 88, ICON_SPEAKER, testing && ms % 500 < 250 ? WHITE : SUN);
    level(p, tile_center(VOLUME), d->options.volume, SUN);
    navbar(p, PAGE_SETTINGS, en);
}
static void network_button(uint16_t *p, int x, int y, const char *title, bool enabled) {
    if (enabled)
        button(p, x, y, 110, 28, title, TEAL);
    else {
        box(p, x, y, 110, 28, SHADOW);
        label(p, x + 55, y + 8, title, ICE);
    }
}
static void network_page(desk_t *d, uint16_t *p, bool has_time) {
    bool en = d->options.english;
    bool daily = d->options.scene == BING;
    bool syncing = d->online && d->syncing;
    dim(p, 0, 130);
    dim(p, 0, 130);
    box(p, 6, 3, 228, 24, INK);
    wifi_icon(p, 22, 9, d, true);
    text(p, 36, 9, en ? "Network" : "网络", WHITE);
    const char *wifi = !d->configured ? (en ? "Set Wi-Fi on web" : "网页设置 Wi-Fi")
                       : d->online    ? (en ? "Wi-Fi connected" : "Wi-Fi 已连接")
                                      : (en ? "Wi-Fi offline" : "Wi-Fi 未连接");
    label(p, 175, 9, wifi, d->online ? MINT : SUN);

    icon(p, 14, 40, ICON_CLOCK, ICE);
    const char *ntp = syncing  ? (en ? "NTP syncing" : "NTP 校时中")
                      : d->ntp ? (en ? "NTP synced" : "NTP 已同步")
                               : (en ? "NTP not synced" : "NTP 未同步");
    text(p, 36, 40, ntp, syncing ? SUN : d->ntp ? MINT : WHITE);
    network_button(p, 124, 32, en ? "Sync now" : "立即校时", can_sync(d));
    rect(p, 6, 66, 228, 1, SLATE);

    icon(p, 14, 73, ICON_LANDSCAPE, ICE);
    text(p, 36, 73, en ? "Bing Daily" : "Bing 每日壁纸", WHITE);
    const char *status;
    uint16_t color = SUN;
    if (!daily) {
        status = d->configured ? (en ? "Update to enable" : "更新后开启") : (en ? "Off" : "未开启");
        color = ICE;
    } else if (!d->online)
        status = en ? "Waiting for Wi-Fi" : "等待联网";
    else if (!has_time)
        status = en ? "Waiting for time" : "等待校时";
    else if (d->downloading)
        status = en ? "Downloading" : "下载中";
    else if (d->download_failed)
        status = en ? "Retry pending" : "失败待重试";
    else if (d->today) {
        status = en ? "Updated today" : "今日已更新";
        color = MINT;
    } else
        status = en ? "Update pending" : "等待更新";
    label(p, 179, 73, status, color);
    network_button(p, 6, 94, en ? "Update wallpaper" : "更新壁纸", can_refresh(d));
    network_button(p, 124, 94, en ? "Use local" : "切回本地", d->options.scene >= LOCAL_SCENES);
    navbar(p, PAGE_SETTINGS, en);
}
void desk_render(desk_t *d, uint16_t *p, const uint16_t *bg, uint64_t ms, const struct tm *t) {
    memcpy(p, bg, PIC_SIZE);
    if (d->page == 0)
        home(d, p, ms, t);
    else if (d->page < 3)
        timers(d, p);
    else if (d->page == PAGE_NETWORK)
        network_page(d, p, t != NULL);
    else
        settings(d, p, ms);
    unsigned a = d->engine.alerts;
    if (a) {
        dim(p, 0, 160);
        box(p, 18, 30, 204, 100, INK);
        label(p, 120, 41, "*  P I X E L P O M  *", ms % 1000 < 500 ? MINT : SUN);
        bool en = d->options.english;
        const char *message;
        if (a & (a - 1))
            message = en ? "Multiple reminders" : "有多项到时提醒";
        else if (a & CE_FOCUS_DONE)
            message = en ? "Focus complete. Take a break!" : "专注完成，休息一下";
        else if (a & CE_BREAK_DONE)
            message = en ? "Break over. Time to focus!" : "休息结束，准备专注";
        else if (a & CE_COUNTDOWN_DONE)
            message = en ? "Time's up!" : "倒计时结束";
        else
            message = en ? "Alarm" : "闹钟响了";
        label(p, 120, 64, message, WHITE);
        button(p, 26, 89, 91, 31, en ? "Snooze 5 min" : "稍后 5 分", SLATE);
        button(p, 123, 89, 91, 31, en ? "Dismiss" : "知道了", RED);
    }
}
