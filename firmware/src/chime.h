#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { CHIME_BELL, CHIME_CHIRPS, CHIME_ARCADE, CHIME_COUNT };
#define CHIME_RATE 48000U
/* A separate, deliberate speaker check. Never saved as an alarm sound. */
#define CHIME_TEST 254U
#define CHIME_TEST_VOLUME 40U

typedef struct {
    uint32_t tests, bclk_hz, lrclk_hz, data_edges, errors;
} chime_status_t;

/* Initialize the board's stereo I2S output once. Commands replace the current
 * sound without blocking the UI. A volume of zero is equivalent to stop. */
bool chime_init(void);
uint32_t chime_frames(void);
void chime_status(chime_status_t *out);
void chime_play(uint8_t tone, uint8_t volume, bool repeat);
void chime_stop(void);

/* Interleaved signed 16-bit stereo. Offset and return value count frames.
 * Renders up to capacity frames, returning zero at the end of the motif. */
size_t chime_render(uint8_t tone, uint8_t volume, uint32_t offset,
                    int16_t *stereo, size_t capacity);

#ifdef __cplusplus
}
#endif
