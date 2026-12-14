/* Host-only board adapter for test_protocol.mjs. The firmware protocol and
 * configuration modules link separately, unmodified, against cJSON + Mbed TLS. */
#include "protocol.h"
#include "connection.h"
#include "pictures.h"
#include "chime.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

#ifndef settimeofday
#error Build with test_protocol.mjs, which redirects settimeofday to the function below
#endif

static config_t saved;
static long long elapsed;
static time_t epoch;
static bool ntp;
static char fault[16];
static int commits, pictures, tone = -1, volume;
static const char *image_file;

int pixelpom_test_settimeofday(const struct timeval *tv, const struct timezone *zone)
{
    assert(!zone);
    if (!strcmp(fault, "clock")) return -1;
    epoch = tv->tv_sec;
    return 0;
}

int64_t monotonic_ms(void) { return elapsed; }
const struct tm *calendar(struct tm *out, int minutes_east)
{
    time_t local = epoch + 60 * minutes_east;
    return epoch ? gmtime_r(&local, out) : NULL;
}

void current_config(config_t *out) { *out = saved; }
bool commit_config(const config_t *cfg)
{
    if (!strcmp(fault, "flash")) return false;
    saved = *cfg;
    commits++;
    return true;
}
bool commit_wifi(config_t *cfg)
{
    /* Simulate a brightness tap after the serial task took its snapshot. */
    if (!strcmp(fault, "tap")) saved.ui.brightness = 60;
    cfg->ui = saved.ui;
    return commit_config(cfg);
}

bool network_time(void) { return ntp; }
void manual_time(void) { ntp = false; }
void runtime_status(cJSON *reply) { (void) reply; }
bool network_ready(void) { return saved.ssid[0] != 0; }
bool audio_available(void) { return strcmp(fault, "audio") != 0; }
bool audio_busy(void) { return !strcmp(fault, "ringing"); }
void chime_play(uint8_t selection, uint8_t level, bool repeat)
{
    assert(!repeat && audio_available() && !audio_busy());
    tone = selection;
    volume = level;
}
void chime_stop(void) { assert(!audio_busy()); tone = -1; volume = 0; }

int picture_date(int scene) { return scene == CUSTOM && pictures; }
bool store_picture(int scene, const uint16_t *image, int date)
{
    assert(scene == CUSTOM && date == 1);
    if (!strcmp(fault, "flash")) return false;
    FILE *file = fopen(image_file, "wb");
    assert(file && fwrite(image, 1, PIC_SIZE, file) == PIC_SIZE);
    assert(fclose(file) == 0);
    pictures++;
    return true;
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    image_file = argv[1];
    desk_defaults(&saved.ui);
    char line[2200];
    while (fgets(line, sizeof(line), stdin)) {
        /* The test runner prepends its port number, monotonic time and fault
         * selection. The rest is a real PP1 line from the web transport. */
        int port, start = 0;
        assert(sscanf(line, "%d %lld %15s %n", &port, &elapsed, fault, &start) == 3);
        if (!strcmp(fault, "ntp")) {
            epoch = 1797112923;
            ntp = true;
        }
        const char *frame = line + start;
        assert(!strncmp(frame, "PP1 ", 4) && strlen(frame) <= 2048);
        cJSON *request = cJSON_Parse(frame + 4);
        assert(request);
        cJSON *reply = respond(request, port);
        cJSON_Delete(request);
        char out[1536] = "PP1 ";
        if (reply) {
            assert(cJSON_PrintPreallocated(reply, out + 4, sizeof(out) - 6, false));
            assert(!strstr(out, "\"password\""));
            assert(!saved.password[0] || !strstr(out, saved.password));
            puts(out);
            cJSON_Delete(reply);
        } else puts("IGNORED");
        /* Observation channel for assertions, never forwarded to PixelPort. */
        printf("{\"epoch\":%lld,\"commits\":%d,\"hasPassword\":%d,\"pictures\":%d,"
               "\"tone\":%d,\"volume\":%d}\n", (long long)epoch, commits,
               saved.password[0] != 0, pictures, tone, volume);
        fflush(stdout);
    }
    return 0;
}
