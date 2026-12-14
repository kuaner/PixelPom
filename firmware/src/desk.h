#pragma once
#include "clock_engine.h"

#define PIXELS (240 * 160)
#define PIC_SIZE (PIXELS * 2)
#define LOCAL_SCENES 6
#define CUSTOM 6
#define BING 7

typedef struct {
    ce_config_t timers;
    uint8_t brightness, volume, tone, scene;
    bool night, seconds, flip;
    int16_t tz;
    bool english;
} settings_t;

typedef struct {
    ce_engine_t engine;
    settings_t options;
    uint64_t menu_until, ringing_until, test_until;
    uint8_t page; /* 0 clock, 1 Pomodoro, 2 countdown, 3 settings, 4 network */
    uint8_t local_scene; /* Last built-in wallpaper used during this session. */
    bool online, dirty, preview;
    bool configured, ntp, syncing, downloading, today, download_failed;
    bool sync_now, refresh_wallpaper, test_sound; /* Consumed by the device or demo. */
} desk_t;

void desk_defaults(settings_t *settings);
void desk_init(desk_t *d, const settings_t *settings);
void desk_configure(desk_t *d, const settings_t *settings, uint64_t ms);
void desk_tick(desk_t *d, uint64_t ms, const struct tm *local);
void desk_tap(desk_t *d, int x, int y, uint64_t ms);
void desk_render(desk_t *d, uint16_t *out, const uint16_t *background, uint64_t ms,
                 const struct tm *local);
int desk_brightness(const desk_t *d, const struct tm *local);
