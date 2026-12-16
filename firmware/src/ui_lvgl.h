#pragma once
#include "desk.h"
#include <stdbool.h>
#include <stdint.h>
#include <time.h>

typedef void (*ui_interaction_cb_t)(bool mark_dirty);

bool ui_lvgl_init(desk_t *desk, ui_interaction_cb_t on_interaction);
void ui_lvgl_sync(uint64_t ms, const struct tm *local);
void ui_lvgl_on_config_changed(uint64_t ms, const struct tm *local);
