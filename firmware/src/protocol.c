#include "protocol.h"
#include "connection.h"
#include "pictures.h"
#include "chime.h"
#include "mbedtls/base64.h"
#include <string.h>
#include <stdlib.h>
#include <sys/time.h>
#define FIELD(o, k) cJSON_GetObjectItemCaseSensitive(o, k)
static struct {
    uint8_t *bytes;
    int port, offset;
    int64_t expires;
    uint32_t crc;
} upload;
static const char *picture_command(const char *op, const cJSON *r, int port) {
    int64_t now = monotonic_ms();
    if (!strcmp(op, "begin")) {
        const cJSON *crc = FIELD(r, "crc");
        if (!cJSON_IsNumber(crc) || !(crc->valuedouble >= 0 && crc->valuedouble <= UINT32_MAX) ||
            crc->valuedouble != (uint32_t)crc->valuedouble)
            return "invalid";
        if (upload.expires > now && upload.port != port)
            return "busy";
        if (!upload.bytes)
            upload.bytes = malloc(PIC_SIZE);
        if (!upload.bytes)
            return "busy";
        upload.port = port;
        upload.offset = 0;
        upload.crc = crc->valuedouble;
        upload.expires = now + 20000;
        return NULL;
    }
    if (!upload.bytes || upload.expires <= now || upload.port != port)
        return "offset";
    if (!strcmp(op, "chunk")) {
        int offset;
        if (!number(r, "offset", 0, PIC_SIZE - 1, &offset) || upload.offset != offset)
            return "offset";
        const char *b64 = cJSON_GetStringValue(FIELD(r, "data"));
        size_t count = 0;
        if (!b64 || !*b64 || strlen(b64) > 1024 || strlen(b64) % 4 ||
            mbedtls_base64_decode(upload.bytes + offset, PIC_SIZE - offset, &count,
                                  (const unsigned char *)b64, strlen(b64)) != 0 ||
            !count)
            return "invalid";
        upload.offset += count;
        upload.expires = now + 20000;
        return NULL;
    }
    if (upload.offset != PIC_SIZE)
        return "offset";
    upload.expires = 0;
    const char *error = NULL;
    if (picture_crc(upload.bytes, PIC_SIZE) != upload.crc)
        error = "crc";
    else if (!store_picture(CUSTOM, (uint16_t *)upload.bytes, 1))
        error = "write";
    free(upload.bytes);
    upload.bytes = NULL;
    return error;
}
static const char *execute(const cJSON *r, cJSON *reply, int port) {
    const char *op = cJSON_GetStringValue(FIELD(r, "cmd"));
    if (!op)
        return "invalid";
    if (!strcmp(op, "begin") || !strcmp(op, "chunk") || !strcmp(op, "finish"))
        return picture_command(op, r, port);
    bool preview = !strcmp(op, "preview");
    bool stop = !strcmp(op, "stop");
    if (preview || stop || !strcmp(op, "speakerTest")) {
        if (audio_busy())
            return "busy";
        if (stop) {
            chime_stop();
            return NULL;
        }
        int tone = CHIME_TEST, volume = CHIME_TEST_VOLUME;
        if (preview && (!number(r, "tone", 0, CHIME_COUNT - 1, &tone) ||
                        !number(r, "volume", 0, 100, &volume)))
            return "invalid";
        if (!audio_available())
            return "audio";
        chime_play(tone, volume, false);
        return NULL;
    }
    config_t cfg;
    current_config(&cfg);
    bool sync = !strcmp(op, "sync");
    if (!strcmp(op, "wifi")) {
        if (!update_wifi(&cfg, FIELD(r, "config")))
            return "invalid";
        if (!commit_wifi(&cfg))
            return "write";
    } else if (sync || !strcmp(op, "set")) {
        const cJSON *epoch = FIELD(r, "unix");
        bool write = true;
        if (!sync) {
            if (!update_config(&cfg, FIELD(r, "config")) ||
                (cfg.ui.scene == CUSTOM && !picture_date(CUSTOM)))
                return "invalid";
        } else {
            int zone;
            if (!number(r, "tz", -720, 840, &zone))
                return "invalid";
            write = cfg.ui.tz != zone;
            cfg.ui.tz = zone;
        }
        /* Configured boards can wait for SNTP. Offline saves and explicit
         * clock syncs still need a valid timestamp from the browser. */
        if (!epoch && (sync || !cfg.ssid[0]))
            return "invalid";
        if (epoch && (!cJSON_IsNumber(epoch) ||
                      !(epoch->valuedouble >= 1704067200 && epoch->valuedouble < 4102444800.0)))
            return "invalid";
        if (epoch && (sync || !network_time())) {
            struct timeval tv = {.tv_sec = (time_t)epoch->valuedouble};
            if (settimeofday(&tv, NULL) != 0)
                return "write";
            manual_time();
        }
        if (write && !commit_config(&cfg))
            return "write";
    } else if (strcmp(op, "get"))
        return "unknown";
    struct tm local;
    cJSON_AddStringToObject(reply, "version", VERSION);
    cJSON_AddItemToObject(reply, "config", public_config(&cfg));
    cJSON_AddBoolToObject(reply, "synced", calendar(&local, 0) != NULL);
    cJSON_AddBoolToObject(reply, "online", network_ready());
    cJSON_AddBoolToObject(reply, "ntp", network_time());
    runtime_status(reply);
    cJSON_AddBoolToObject(reply, "audio", audio_available());
    cJSON_AddBoolToObject(reply, "custom", picture_date(CUSTOM) != 0);
    cJSON_AddBoolToObject(reply, "daily", picture_date(BING) != 0);
    return NULL;
}
cJSON *respond(const cJSON *request, int port) {
    int id;
    if (!number(request, "id", 0, INT32_MAX, &id))
        return NULL;
    cJSON *reply = cJSON_CreateObject();
    if (!reply)
        return NULL;
    cJSON_AddNumberToObject(reply, "id", id);
    const char *error = execute(request, reply, port);
    cJSON_AddBoolToObject(reply, "ok", !error);
    if (error)
        cJSON_AddStringToObject(reply, "error", error);
    return reply;
}
