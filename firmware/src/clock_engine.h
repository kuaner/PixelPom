#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CE_ALARM_COUNT 3
#define CE_FOCUS_DONE     (1U << 0)
#define CE_BREAK_DONE     (1U << 1)
#define CE_COUNTDOWN_DONE (1U << 2)
#define CE_ALARM(i)       (1U << (3 + (i))) /* i = 0..2 */
#define CE_ALL_ALERTS     ((1U << (3 + CE_ALARM_COUNT)) - 1U)
#define CE_SNOOZE_MS      300000U

typedef enum { CE_FOCUS, CE_SHORT, CE_LONG } ce_phase_t;
typedef enum { CE_START, CE_PAUSE, CE_TOGGLE, CE_RESET, CE_SKIP } ce_action_t;

typedef struct {
    uint8_t hour, minute, days; /* Days: Mon=1, Tue=2, ..., Sun=64. */
    bool enabled;
} ce_alarm_t;

typedef struct {
    uint8_t focus_min, short_min, long_min; /* 1..99 */
    uint8_t rounds;                        /* 1..12 */
    bool auto_next;                        /* Start the next phase at the boundary. */
    uint32_t countdown_sec;                /* 1..5999 */
    ce_alarm_t alarms[CE_ALARM_COUNT];
} ce_config_t;

typedef struct {
    bool running;
    uint64_t remaining_ms, deadline_ms;
} ce_timer_t;

typedef struct {
    ce_config_t cfg;
    ce_phase_t phase;
    uint32_t completed;       /* Completed focus intervals since initialization. */
    uint8_t round;            /* 1-based, stays on the same number during a break. */
    ce_timer_t pomo, countdown;
    uint32_t alerts, snoozed; /* A bit for each independent notification source. */

    /* Internal state. Use the functions below to mutate the engine. */
    bool credit_round;
    uint64_t snooze_until[3 + CE_ALARM_COUNT];
    uint64_t last_alarm[CE_ALARM_COUNT];
} ce_engine_t;

void ce_defaults(ce_config_t *cfg);
void ce_init(ce_engine_t *e, const ce_config_t *cfg);
void ce_configure(ce_engine_t *e, const ce_config_t *cfg, uint64_t ms);

/* Call regularly and before actions. ms is monotonic time in milliseconds.
 * Pass a local calendar time from localtime_r(), or NULL until synchronized.
 * Returns just the events raised by this tick. e->alerts latches them until
 * dismissed/snoozed or the corresponding timer is started/reset/skipped.
 * Auto-advance leaves the alert active even while the next phase is running. */
uint32_t ce_tick(ce_engine_t *e, uint64_t ms, const struct tm *local);

/* Reset returns to round 1 without erasing completed. Skipping an unfinished
 * focus gives a short break without credit. Skip preserves paused/running. */
void ce_pomo(ce_engine_t *e, ce_action_t action, uint64_t ms);
void ce_countdown(ce_engine_t *e, ce_action_t action, uint64_t ms);
void ce_set_countdown(ce_engine_t *e, uint32_t seconds, uint64_t ms);
void ce_dismiss(ce_engine_t *e, uint32_t mask);
void ce_snooze(ce_engine_t *e, uint32_t mask, uint64_t ms);

#ifdef __cplusplus
}
#endif
