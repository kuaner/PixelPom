#include "chime.h"

#include <math.h>
#include <string.h>

typedef struct {
    uint16_t hz, ms;
} note_t;

static const note_t melodies[CHIME_COUNT][6] = {
    [CHIME_BELL]   = {{659, 220}, {988, 260}, {1319, 500}},
    [CHIME_CHIRPS] = {{784, 100}, {988, 100}, {1175, 145}, {0, 85}, {988, 110}, {1568, 225}},
    [CHIME_ARCADE] = {{523, 90}, {659, 90}, {784, 90}, {1047, 155}, {784, 85}, {1047, 270}},
};
static const note_t test_notes[6] = {{523, 700}, {0, 70}, {784, 700}, {0, 70}, {1047, 700}};

/* Work in note-local frames, so a new buffer never resets the oscillator.
 * A short attack and a taper at both ends avoid clicks at note boundaries. */
static float sample(uint8_t tone, uint16_t hz, uint32_t frame, uint32_t frames)
{
    if (!hz) return 0;
    float phase = 6.283185307f * hz / CHIME_RATE * frame;
    float progress = (float)frame / (frames - 1);
    float fade = fminf(1.f, (float)frame / (CHIME_RATE / 200)) *
                 fminf(1.f, (float)(frames - 1 - frame) / (CHIME_RATE / 100));
    switch (tone) {
    case CHIME_TEST:
        return fade * sinf(phase);
    case CHIME_CHIRPS:
        /* A small rising pitch bend, softening as the bird calls fade. */
        return fade * (1.f - .6f * progress) * sinf(phase * (.96f + .04f * progress));
    case CHIME_ARCADE:
        /* Band-limited square-like voice with only odd harmonics. */
        return fade * (1.f - .35f * progress) *
               (.72f * sinf(phase) + .18f * sinf(3 * phase) + .10f * sinf(5 * phase));
    default:
        return fade * (1.f - progress) * (1.f - progress) *
               (.82f * sinf(phase) + .18f * sinf(2 * phase));
    }
}

size_t chime_render(uint8_t tone, uint8_t volume, uint32_t offset,
                    int16_t *stereo, size_t capacity)
{
    if ((tone >= CHIME_COUNT && tone != CHIME_TEST) || !stereo) return 0;
    float gain = 150.f * (volume > 100 ? 100 : volume);
    size_t written = 0;
    const note_t *notes = tone == CHIME_TEST ? test_notes : melodies[tone];
    for (size_t i = 0; i < sizeof(melodies[0]) / sizeof(note_t) && written < capacity; ++i) {
        uint32_t frames = notes[i].ms * CHIME_RATE / 1000;
        if (offset >= frames) {
            offset -= frames;
            continue;
        }
        while (offset < frames && written < capacity) {
            int16_t mono = (int16_t)(gain * sample(tone, notes[i].hz, offset, frames));
            stereo[2 * written] = mono;
            stereo[2 * written + 1] = mono;
            ++written;
            ++offset;
        }
        offset = 0;
    }
    return written;
}

#ifdef ESP_PLATFORM
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "driver/pulse_cnt.h"
#include "hal/gpio_ll.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define BLOCK_FRAMES (CHIME_RATE / 200) /* 5 ms of stereo */
#define DMA_BLOCKS 6
#define WARMUP_BLOCKS 30 /* Give the NS4168 150 ms of valid clocks before the first note. */

enum { BCLK, LRCLK, DATA_OUT, SIGNALS };
static const gpio_num_t pins[SIGNALS] = {GPIO_NUM_42, GPIO_NUM_2, GPIO_NUM_41};
static pcnt_unit_handle_t counters[SIGNALS];
static bool can_measure;
static portMUX_TYPE stats_lock = portMUX_INITIALIZER_UNLOCKED;
static chime_status_t stats;

void chime_status(chime_status_t *out)
{
    portENTER_CRITICAL(&stats_lock);
    *out = stats;
    portEXIT_CRITICAL(&stats_lock);
}

/* Configure input taps before I2S owns the GPIO matrix outputs. Counters stay
 * stopped except during an explicit speaker test. Audio works without PCNT. */
static bool init_counters(void)
{
    const pcnt_unit_config_t unit = {.low_limit = -32767, .high_limit = 32767};
    for (int i = 0; i < SIGNALS; ++i) {
        pcnt_chan_config_t config = {.edge_gpio_num = pins[i], .level_gpio_num = -1,
                                     .flags.io_loop_back = true};
        pcnt_channel_handle_t chan;
        if (pcnt_new_unit(&unit, &counters[i]) != ESP_OK ||
            pcnt_new_channel(counters[i], &config, &chan) != ESP_OK ||
            pcnt_channel_set_edge_action(chan, PCNT_CHANNEL_EDGE_ACTION_INCREASE,
                                        PCNT_CHANNEL_EDGE_ACTION_HOLD) != ESP_OK ||
            pcnt_unit_enable(counters[i]) != ESP_OK) return false;
    }
    return true;
}

/* Read the actual pad input paths, not the configured clock values. These
 * readings cannot see the power amplifier or measure acoustic output. */
static int64_t measure_start(void)
{
    if (!can_measure) return 0;
    for (int i = 0; i < SIGNALS; ++i) {
        pcnt_unit_clear_count(counters[i]);
        pcnt_unit_start(counters[i]);
    }
    return esp_timer_get_time();
}

static bool measure_end(int64_t start)
{
    int64_t us = esp_timer_get_time() - start;
    int count[SIGNALS] = {0};
    for (int i = 0; i < SIGNALS; ++i) {
        pcnt_unit_stop(counters[i]);
        pcnt_unit_get_count(counters[i], &count[i]);
    }
    /* With 32 bits per stereo frame BCLK reaches the limit in 21.3 ms.
     * Retry after long scheduling stalls or an unusually short DMA wait. */
    if (us < 4000 || us > 18000) return false;
    portENTER_CRITICAL(&stats_lock);
    stats.bclk_hz = (uint64_t)count[BCLK] * 1000000 / us;
    stats.lrclk_hz = (uint64_t)count[LRCLK] * 1000000 / us;
    stats.data_edges = count[DATA_OUT];
    ++stats.tests;
    portEXIT_CRITICAL(&stats_lock);
    return true;
}

typedef struct {
    uint8_t tone, volume;
    bool repeat;
} command_t;

static i2s_chan_handle_t tx;
static QueueHandle_t requests;
static uint32_t frames_sent;
uint32_t chime_frames(void) { return __atomic_load_n(&frames_sent,__ATOMIC_RELAXED); }

static bool play_once(command_t request)
{
    if (i2s_channel_enable(tx) != ESP_OK) return false;
    int16_t block[2 * BLOCK_FRAMES];
    uint32_t offset = 0;
    unsigned silent_blocks = 0, warmup = WARMUP_BLOCKS;
    bool finished = false, ok = true, measured = false;
    int64_t started = 0;
    while (silent_blocks < DMA_BLOCKS) {
        size_t frames = 0;
        if (warmup) {
            if (uxQueueMessagesWaiting(requests)) break;
            --warmup;
        } else if (!finished) {
            frames = chime_render(request.tone, request.volume, offset, block, BLOCK_FRAMES);
            offset += frames;
            if (uxQueueMessagesWaiting(requests)) {
                /* Fade to silence before stopping or changing the melody. */
                for (size_t i = 0; i < frames; ++i) {
                    block[2 * i] = (int32_t)block[2 * i] * (int)(frames - 1 - i) / (int)frames;
                    block[2 * i + 1] = block[2 * i];
                }
                finished = true;
            }
            if (frames < BLOCK_FRAMES) finished = true;
        }
        /* Empty the entire DMA ring before disabling, including the tail of
         * a final partial block. Starting again must never replay old PCM. */
        if (finished && !frames) ++silent_blocks;
        memset(block + 2 * frames, 0, (BLOCK_FRAMES - frames) * 2 * sizeof(int16_t));
        size_t sent = 0;
        if (request.tone == CHIME_TEST && !measured && !started &&
            offset >= CHIME_RATE / 4 && offset < CHIME_RATE / 2)
            started = measure_start();
        if (i2s_channel_write(tx, block, sizeof(block), &sent, 100) != ESP_OK ||
            sent != sizeof(block)) {
            ok = false;
            break;
        }
        if (started && esp_timer_get_time() - started >= 7000) {
            measured = measure_end(started);
            started = 0;
        }
        __atomic_fetch_add(&frames_sent, (uint32_t)frames,__ATOMIC_RELAXED);
    }
    if (started) measure_end(started);
    return i2s_channel_disable(tx) == ESP_OK && ok;
}

static void player(void *arg)
{
    (void)arg;
    command_t request = {0};
    for (;;) {
        /* On timeout the last repeating request is still valid. Any newer
         * request, including a stop, wakes the task immediately. */
        TickType_t wait = request.repeat ? pdMS_TO_TICKS(1400) : portMAX_DELAY;
        xQueueReceive(requests, &request, wait);
        if (request.volume && !play_once(request)) {
            portENTER_CRITICAL(&stats_lock);
            ++stats.errors;
            portEXIT_CRITICAL(&stats_lock);
            ESP_LOGW("chime", "I2S playback interrupted");
            request.repeat = false;
        }
    }
}

bool chime_init(void)
{
    if (requests) return true;
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.auto_clear = true;
    channel.dma_desc_num = DMA_BLOCKS;
    channel.dma_frame_num = BLOCK_FRAMES;
    const i2s_std_config_t format = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(CHIME_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = pins[BCLK],
            .ws = pins[LRCLK],
            .dout = pins[DATA_OUT],
            .din = I2S_GPIO_UNUSED,
        },
    };
    if (i2s_new_channel(&channel, &tx, NULL) != ESP_OK) return false;
    can_measure = init_counters();
    if (i2s_channel_init_std_mode(tx, &format) != ESP_OK) goto fail;
    if (can_measure) {
        for (int i = 0; i < SIGNALS; ++i) {
            gpio_pullup_dis(pins[i]);
            gpio_ll_input_enable(&GPIO, pins[i]);
        }
    }
    requests = xQueueCreate(1, sizeof(command_t));
    if (!requests) goto fail;
    if (xTaskCreate(player, "chime", 6144, NULL, 4, NULL) == pdPASS) return true;
    vQueueDelete(requests);
    requests = NULL;
fail:
    i2s_del_channel(tx);
    tx = NULL;
    return false;
}

void chime_play(uint8_t tone, uint8_t volume, bool repeat)
{
    if (!requests) return;
    if (tone >= CHIME_COUNT && tone != CHIME_TEST) volume = 0;
    command_t cmd = {tone, volume, volume && repeat};
    xQueueOverwrite(requests, &cmd);
}

void chime_stop(void)
{
    chime_play(0, 0, false);
}
#endif
