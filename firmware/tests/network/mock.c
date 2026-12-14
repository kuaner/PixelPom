#include "mock.h"
#include "pictures.h"
#include "esp32s3/rom/tjpgd.h"
#include <pthread.h>
#include <string.h>

simulation_t sim;

/* Let one real worker at a time run from one event wait to the next. No
 * sleeps or wall-clock deadlines. Each worker preserves its own stack. */
typedef struct {
    pthread_t thread;
    void (*run)(void *);
    void *arg;
    bool entered;
} task_t;
static task_t tasks[2], *selected;
static _Thread_local task_t *self;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t turn = PTHREAD_COND_INITIALIZER;
static bool quitting;

static void *worker(void *task) {
    self = task;
    pthread_mutex_lock(&lock);
    self->run(self->arg);
    abort(); /* Both workers should keep running until shutdown. */
}
int xTaskCreate(void (*run)(void *), const char *name, int stack, void *arg, int priority, int *id) {
    task_t *task = &tasks[!strcmp(name, "station") ? STATION : WALLPAPER];
    assert(!task->run);
    task->run = run;
    task->arg = arg;
    assert(pthread_create(&task->thread, NULL, worker, task) == 0);
    return pdPASS;
}
unsigned xEventGroupWaitBits(EventGroupHandle_t group, unsigned mask, int clear, int all, int timeout) {
    assert(clear && !all);
    if (self->entered) {
        selected = NULL;
        pthread_cond_broadcast(&turn);
    }
    self->entered = true;
    while (!quitting && selected != self)
        pthread_cond_wait(&turn, &lock);
    if (quitting) {
        pthread_mutex_unlock(&lock);
        pthread_exit(NULL);
    }
    unsigned bits = *group;
    *group &= ~mask;
    return bits;
}
void advance(worker_t task, int elapsed_ms) {
    pthread_mutex_lock(&lock);
    sim.ms += elapsed_ms;
    selected = &tasks[task];
    pthread_cond_broadcast(&turn);
    while (selected)
        pthread_cond_wait(&turn, &lock);
    pthread_mutex_unlock(&lock);
}
void shutdown_workers(void) {
    pthread_mutex_lock(&lock);
    quitting = true;
    pthread_cond_broadcast(&turn);
    pthread_mutex_unlock(&lock);
    for (int i = 0; i < 2; ++i)
        pthread_join(tasks[i].thread, NULL);
}

void current_config(config_t *cfg) { *cfg = sim.cfg; }
int picture_date(int scene) { return sim.cached_date; }
bool store_picture(int scene, const uint16_t *pixels, int date) {
    assert(scene == BING);
    for (int i = 0; i < PIXELS; ++i)
        assert(pixels[i]); /* The frame was zero-filled before decoding. */
    sim.cached_date = date;
    sim.writes++;
    return true;
}

static size_t cursor;
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *cfg) {
    assert(cfg->crt_bundle_attach && cfg->disable_auto_redirect);
    assert(sim.replies && sim.replies->url && !strcmp(sim.replies->url, cfg->url));
    desk_t d = {.options = sim.cfg.ui};
    network_status(&d);
    assert(d.downloading && !d.download_failed);
    cursor = 0;
    return sim.replies;
}
int esp_http_client_read(esp_http_client_handle_t client, char *out, int size) {
    int remaining = strlen(client->body) - cursor;
    int count = remaining < size ? remaining : size;
    if (count > 7) count = 7; /* Split the JSON and JPEG across multiple reads. */
    memcpy(out, client->body + cursor, count);
    cursor += count;
    return count;
}
bool esp_http_client_is_complete_data_received(esp_http_client_handle_t client) {
    return cursor == strlen(client->body);
}

/* Fake only the ROM codec. Exercise the firmware's real source and RGB callbacks. */
JRESULT jd_prepare(JDEC *d, UINT (*read)(JDEC *, BYTE *, UINT), void *work, UINT size, void *device) {
    BYTE header[3];
    d->device = device;
    d->width = 640;
    d->height = 360;
    return read(d, header, 3) == 3 && header[2] == 'G' ? JDR_OK : JDR_FMT1;
}
JRESULT jd_decomp(JDEC *d, UINT (*draw)(JDEC *, void *, JRECT *), BYTE scale) {
    assert(scale == 1);
    if (sim.during_decode) sim.during_decode();
    BYTE line[320 * 3];
    memset(line, 128, sizeof(line));
    for (int y = 0; y < 180; ++y)
        assert(draw(d, line, &(JRECT){0, 319, y, y}));
    return JDR_OK;
}
