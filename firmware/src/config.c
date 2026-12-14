#include "config.h"
#include <string.h>
#define FIELD(o, k) cJSON_GetObjectItemCaseSensitive(o, k)

bool number(const cJSON *o, const char *k, int min, int max, int *value) {
    const cJSON *p = FIELD(o, k);
    if (!cJSON_IsNumber(p) || p->valuedouble != p->valueint || p->valueint < min || p->valueint > max)
        return false;
    *value = p->valueint;
    return true;
}
static bool boolean(const cJSON *o, const char *k, bool *v) {
    const cJSON *p = FIELD(o, k);
    if (!cJSON_IsBool(p))
        return false;
    *v = cJSON_IsTrue(p);
    return true;
}
/* Full settings can omit credentials or echo an empty SSID while offline.
 * A Wi-Fi-only request must explicitly name a network or forget it. */
static bool credentials(config_t *cfg, const cJSON *o, bool wifi_only) {
    const cJSON *ssid = FIELD(o, "ssid"), *pass = FIELD(o, "password"), *forget = FIELD(o, "forget");
    if (forget && !cJSON_IsBool(forget))
        return false;
    if (cJSON_IsTrue(forget)) {
        if (wifi_only && (ssid || pass))
            return false;
        memset(cfg->ssid, 0, sizeof(cfg->ssid));
        memset(cfg->password, 0, sizeof(cfg->password));
        return true;
    }
    if (!ssid)
        return !wifi_only && !pass;
    const char *name = cJSON_GetStringValue(ssid);
    if (!name || strlen(name) > 32 || (!*name && (wifi_only || cfg->ssid[0])))
        return false;
    if (!pass)
        return !strcmp(name, cfg->ssid);
    const char *password = cJSON_GetStringValue(pass);
    if (!password || strlen(password) > 63 || (*password && (strlen(password) < 8 || !*name)))
        return false;
    memset(cfg->ssid, 0, sizeof(cfg->ssid));
    memset(cfg->password, 0, sizeof(cfg->password));
    strcpy(cfg->ssid, name);
    strcpy(cfg->password, password);
    return true;
}
bool update_wifi(config_t *cfg, const cJSON *o) {
    /* Keep the selected wallpaper even if future downloads will be offline. */
    return credentials(cfg, o, true);
}
/* The caller commits the candidate only if every field was validated. */
bool update_config(config_t *cfg, const cJSON *o) {
    settings_t *s = &cfg->ui;
    ce_config_t *t = &s->timers;
    int n;
#define READ(obj, k, low, high, target)                                                                 \
    do {                                                                                                \
        if (!number(obj, k, low, high, &n))                                                             \
            return false;                                                                               \
        target = n;                                                                                     \
    } while (0)
    READ(o, "focus", 1, 99, t->focus_min);
    READ(o, "short", 1, 99, t->short_min);
    READ(o, "long", 1, 99, t->long_min);
    READ(o, "rounds", 1, 12, t->rounds);
    READ(o, "countdown", 1, 5999, t->countdown_sec);
    READ(o, "brightness", 5, 100, s->brightness);
    READ(o, "volume", 0, 100, s->volume);
    READ(o, "tone", 0, 2, s->tone);
    READ(o, "scene", 0, BING, s->scene);
    READ(o, "tz", -720, 840, s->tz);
    if (!boolean(o, "autoNext", &t->auto_next) || !boolean(o, "seconds", &s->seconds) ||
        !boolean(o, "night", &s->night) || !boolean(o, "flip", &s->flip))
        return false;
    if (FIELD(o, "lang")) {
        const char *lang = cJSON_GetStringValue(FIELD(o, "lang"));
        if (!lang || (strcmp(lang, "zh") && strcmp(lang, "en")))
            return false;
        s->english = !strcmp(lang, "en");
    }
    const cJSON *alarms = FIELD(o, "alarms");
    if (!cJSON_IsArray(alarms) || cJSON_GetArraySize(alarms) != CE_ALARM_COUNT)
        return false;
    for (int i = 0; i < CE_ALARM_COUNT; i++) {
        const cJSON *a = cJSON_GetArrayItem(alarms, i);
        ce_alarm_t *b = &t->alarms[i];
        READ(a, "hour", 0, 23, b->hour);
        READ(a, "minute", 0, 59, b->minute);
        READ(a, "days", 0, 127, b->days);
        if (!boolean(a, "enabled", &b->enabled) || (b->enabled && !b->days))
            return false;
    }
#undef READ
    return credentials(cfg, o, false) && (s->scene != BING || cfg->ssid[0]);
}
cJSON *public_config(const config_t *cfg) {
    const settings_t *s = &cfg->ui;
    const ce_config_t *t = &s->timers;
    cJSON *o = cJSON_CreateObject();
    cJSON_AddNumberToObject(o, "focus", t->focus_min);
    cJSON_AddNumberToObject(o, "short", t->short_min);
    cJSON_AddNumberToObject(o, "long", t->long_min);
    cJSON_AddNumberToObject(o, "rounds", t->rounds);
    cJSON_AddBoolToObject(o, "autoNext", t->auto_next);
    cJSON_AddNumberToObject(o, "countdown", t->countdown_sec);
    cJSON_AddNumberToObject(o, "brightness", s->brightness);
    cJSON_AddNumberToObject(o, "volume", s->volume);
    cJSON_AddNumberToObject(o, "tone", s->tone);
    cJSON_AddNumberToObject(o, "scene", s->scene);
    cJSON_AddNumberToObject(o, "tz", s->tz);
    cJSON_AddBoolToObject(o, "night", s->night);
    cJSON_AddBoolToObject(o, "seconds", s->seconds);
    cJSON_AddBoolToObject(o, "flip", s->flip);
    cJSON_AddStringToObject(o, "lang", s->english ? "en" : "zh");
    cJSON_AddStringToObject(o, "ssid", cfg->ssid);
    cJSON *alarms = cJSON_AddArrayToObject(o, "alarms");
    for (int i = 0; i < CE_ALARM_COUNT; i++) {
        const ce_alarm_t *a = &t->alarms[i];
        cJSON *v = cJSON_CreateObject();
        cJSON_AddNumberToObject(v, "hour", a->hour);
        cJSON_AddNumberToObject(v, "minute", a->minute);
        cJSON_AddNumberToObject(v, "days", a->days);
        cJSON_AddBoolToObject(v, "enabled", a->enabled);
        cJSON_AddItemToArray(alarms, v);
    }
    return o;
}
uint32_t picture_crc(const void *bytes, unsigned length) {
    uint32_t crc = 0xffffffff;
    const uint8_t *p = bytes;
    while (length--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++)
            crc = (crc >> 1) ^ (crc & 1 ? 0xedb88320U : 0U);
    }
    return ~crc;
}
