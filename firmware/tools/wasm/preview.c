#include "chime.h"
#include "desk.h"
#include "string.h"
void *memset(void *s, int v, size_t n) {
  unsigned char *p = s;
  while (n--)
    *p++ = v;
  return s;
}
void *memcpy(void *dest, const void *source, size_t n) {
  unsigned char *d = dest;
  const unsigned char *s = source;
  while (n--)
    *d++ = *s++;
  return dest;
}
static desk_t view;
static uint16_t bg[PIXELS], image[PIXELS];
static struct tm now;
static uint64_t ms, sync_until, download_until;
uint16_t *start(void) {
  settings_t s;
  desk_defaults(&s);
  desk_init(&view, &s);
  /* This is an independent demo. Never inspect a visitor's Wi-Fi or USB. */
  view.configured = view.online = view.ntp = true;
  ms = sync_until = download_until = 0;
  return bg;
}
void timers(int a, int b, int c, int n, int sec, int auto_next, int seconds,
            int volume, int tone, int brightness) {
  settings_t s = view.options;
  s.timers.focus_min = a;
  s.timers.short_min = b;
  s.timers.long_min = c;
  s.timers.rounds = n;
  s.timers.countdown_sec = sec;
  s.timers.auto_next = auto_next;
  s.seconds = seconds;
  s.volume = volume;
  s.tone = tone;
  if (brightness >= 5 && brightness <= 100)
    s.brightness = brightness;
  desk_configure(&view, &s, ms);
}
void alarm(int i, int h, int m, int days, int on) {
  if (i < 0 || i > 2)
    return;
  settings_t s = view.options;
  s.timers.alarms[i] = (ce_alarm_t){h, m, days, on};
  desk_configure(&view, &s, ms);
}
/* Keep a user gesture and its Web Audio request in the same JS call. */
int tap(int x, int y) {
  desk_tap(&view, x, y, ms);
  if (view.sync_now)
    sync_until = ms + 1200;
  if (view.refresh_wallpaper)
    download_until = ms + 1600;
  if (view.options.scene != BING)
    download_until = 0;
  int sound = view.test_sound ? 2 : view.preview ? 1 : 0;
  view.test_sound = view.preview = view.sync_now = view.refresh_wallpaper = false;
  return sound;
}
/* A studio image or a fallback may be displayed for the same scene ID. */
__attribute__((export_name("scene"))) void scene(int id) {
  if (id < 0 || id > BING || id == view.options.scene)
    return;
  settings_t s = view.options;
  s.scene = id;
  desk_configure(&view, &s, ms);
  download_until = 0;
}
__attribute__((export_name("language"))) void language(int english) {
  view.options.english = english != 0;
}
void show(int i) {
  if (i >= 0 && i <= 4) {
    view.page = i;
    view.menu_until = 0;
  }
}
int status(void) {
  return view.page | (view.options.scene << 4) |
         (view.engine.alerts ? 256 : 0) | (view.options.english << 9) |
         (view.options.volume << 10);
}
uint16_t *draw(double t, int year, int month, int day, int week, int h, int m,
               int s) {
  ms = (uint64_t)t;
  now = (struct tm){s, m, h, day, month, year - 1900, week};
  view.syncing = ms < sync_until;
  view.downloading = ms < download_until;
  view.today = view.options.scene == BING && !view.downloading;
  desk_tick(&view, ms, &now);
  desk_render(&view, image, bg, ms, &now);
  return image;
}
