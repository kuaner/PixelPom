#pragma once
#include "desk.h"
#include "cJSON.h"
#define VERSION "1.3.0"

typedef struct {
    settings_t ui;
    char ssid[33], password[65];
} config_t;

bool number(const cJSON *object, const char *key, int min, int max, int *value);
bool update_config(config_t *cfg, const cJSON *in);
bool update_wifi(config_t *cfg, const cJSON *in);
cJSON *public_config(const config_t *cfg);
uint32_t picture_crc(const void *bytes, unsigned length);
