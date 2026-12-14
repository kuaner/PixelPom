#pragma once
#include "config.h"
void network_start(void);
bool network_initialized(void);
/* Notify the worker after committing the new credentials. */
void network_set(const config_t *cfg);
/* Safe from the display task. Requests coalesce, including while offline. */
void network_request(bool sync_now, bool refresh_wallpaper);
/* Snapshot only. The caller owns the display lock and sets d->configured. */
void network_status(desk_t *d);
bool network_ready(void);
bool network_time(void);
void manual_time(void);
void runtime_status(cJSON *reply);
int64_t monotonic_ms(void);
const struct tm *calendar(struct tm *out, int minutes_east);
void serial_service(void);
void current_config(config_t *out);
bool commit_config(const config_t *cfg);
bool commit_wifi(config_t *cfg);
bool audio_available(void);
bool audio_busy(void);
