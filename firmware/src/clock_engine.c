#include "clock_engine.h"

#include <string.h>

#define POMO_ALERTS (CE_FOCUS_DONE | CE_BREAK_DONE)

static uint32_t clamp(uint32_t value, uint32_t max)
{
    return value < 1 ? 1 : value > max ? max : value;
}

void ce_defaults(ce_config_t *cfg)
{
    *cfg = (ce_config_t){
        .focus_min = 25, .short_min = 5, .long_min = 15,
        .rounds = 4, .auto_next = false, .countdown_sec = 600,
        .alarms = {{7, 30, 31, false}, {12, 30, 127, false}, {18, 0, 31, false}},
    };
}

static ce_config_t sanitize(ce_config_t cfg)
{
    cfg.focus_min = clamp(cfg.focus_min, 99);
    cfg.short_min = clamp(cfg.short_min, 99);
    cfg.long_min = clamp(cfg.long_min, 99);
    cfg.rounds = clamp(cfg.rounds, 12);
    cfg.countdown_sec = clamp(cfg.countdown_sec, 5999);
    for (unsigned i = 0; i < CE_ALARM_COUNT; i++) {
        ce_alarm_t *a = &cfg.alarms[i];
        a->days &= 127;
        if (!a->days || a->hour >= 24 || a->minute >= 60) a->enabled = false;
        if (a->hour >= 24) a->hour = 0;
        if (a->minute >= 60) a->minute = 0;
    }
    return cfg;
}

static uint32_t duration(const ce_config_t *cfg, ce_phase_t phase)
{
    uint32_t minutes = phase == CE_FOCUS ? cfg->focus_min
                     : phase == CE_SHORT ? cfg->short_min : cfg->long_min;
    return 60000U * minutes;
}

static void load_phase(ce_engine_t *e, ce_phase_t phase, bool running, uint64_t ms)
{
    uint32_t len = duration(&e->cfg, phase);
    e->phase = phase;
    e->pomo = (ce_timer_t){running, len, running ? ms + len : 0};
}

void ce_init(ce_engine_t *e, const ce_config_t *cfg)
{
    ce_config_t settings;
    if (cfg) settings = *cfg;
    else ce_defaults(&settings);
    memset(e, 0, sizeof(*e));
    e->cfg = sanitize(settings);
    ce_pomo(e, CE_RESET, 0);
    ce_countdown(e, CE_RESET, 0);
}

void ce_configure(ce_engine_t *e, const ce_config_t *cfg, uint64_t ms)
{
    ce_config_t old = e->cfg;
    e->cfg = sanitize(*cfg);
    if (old.rounds != e->cfg.rounds) {
        ce_pomo(e, CE_RESET, ms);
    } else if (duration(&old, e->phase) != duration(&e->cfg, e->phase)) {
        load_phase(e, e->phase, false, ms);
        ce_dismiss(e, POMO_ALERTS);
    }
    if (old.countdown_sec != e->cfg.countdown_sec) ce_countdown(e, CE_RESET, ms);
    for (unsigned i = 0; i < CE_ALARM_COUNT; i++) {
        ce_alarm_t a = old.alarms[i], b = e->cfg.alarms[i];
        if (!b.enabled || a.hour != b.hour || a.minute != b.minute || a.days != b.days)
            ce_dismiss(e, CE_ALARM(i));
    }
}

void ce_dismiss(ce_engine_t *e, uint32_t mask)
{
    e->alerts &= ~mask;
    e->snoozed &= ~mask;
}

void ce_snooze(ce_engine_t *e, uint32_t mask, uint64_t ms)
{
    mask &= e->alerts;
    e->alerts &= ~mask;
    e->snoozed |= mask;
    for (unsigned i = 0; i < 3 + CE_ALARM_COUNT; i++) {
        if (mask & (1U << i)) e->snooze_until[i] = ms + CE_SNOOZE_MS;
    }
}

static void control(ce_timer_t *timer, ce_action_t action, uint64_t ms)
{
    if (action == CE_TOGGLE) action = timer->running ? CE_PAUSE : CE_START;
    if (action == CE_START && !timer->running) {
        timer->deadline_ms = ms + timer->remaining_ms;
        timer->running = true;
    } else if (action == CE_PAUSE && timer->running) {
        timer->remaining_ms = ms < timer->deadline_ms ? timer->deadline_ms - ms : 0;
        timer->running = false;
    }
}

static void advance(ce_engine_t *e, bool finished, bool running, uint64_t at)
{
    if (e->phase == CE_FOCUS) {
        if (finished) e->completed++;
        e->credit_round = finished;
        bool rest = finished && e->round == e->cfg.rounds;
        load_phase(e, rest ? CE_LONG : CE_SHORT, running, at);
    } else {
        if (e->credit_round) e->round = e->round % e->cfg.rounds + 1;
        e->credit_round = false;
        load_phase(e, CE_FOCUS, running, at);
    }
}

void ce_pomo(ce_engine_t *e, ce_action_t action, uint64_t ms)
{
    if (action != CE_PAUSE) ce_dismiss(e, POMO_ALERTS);
    if (action == CE_RESET) {
        e->round = 1;
        e->credit_round = false;
        load_phase(e, CE_FOCUS, false, ms);
    } else if (action == CE_SKIP) {
        advance(e, false, e->pomo.running, ms);
    } else {
        control(&e->pomo, action, ms);
    }
}

void ce_countdown(ce_engine_t *e, ce_action_t action, uint64_t ms)
{
    if (action == CE_SKIP) return;
    if (action != CE_PAUSE) ce_dismiss(e, CE_COUNTDOWN_DONE);
    if (action == CE_RESET || (!e->countdown.remaining_ms && action != CE_PAUSE)) {
        e->countdown = (ce_timer_t){.remaining_ms = 1000U * e->cfg.countdown_sec};
    }
    control(&e->countdown, action, ms);
}

void ce_set_countdown(ce_engine_t *e, uint32_t seconds, uint64_t ms)
{
    e->cfg.countdown_sec = clamp(seconds, 5999);
    ce_countdown(e, CE_RESET, ms);
}

/* A late UI tick must not stretch subsequent phases. Anchor each deadline to
 * the previous one and skip whole cycles arithmetically after a long stall. */
static uint32_t tick_pomo(ce_engine_t *e, uint64_t ms)
{
    uint32_t events = 0;
    while (e->pomo.running && ms >= e->pomo.deadline_ms) {
        uint64_t boundary = e->pomo.deadline_ms;
        events |= e->phase == CE_FOCUS ? CE_FOCUS_DONE : CE_BREAK_DONE;
        advance(e, true, e->cfg.auto_next, boundary);
        if (e->pomo.running && e->phase == CE_FOCUS && e->round == 1) {
            const ce_config_t *c = &e->cfg;
            uint32_t cycle = c->rounds * duration(c, CE_FOCUS) +
                             (c->rounds - 1) * duration(c, CE_SHORT) + duration(c, CE_LONG);
            uint64_t cycles = (ms - boundary) / cycle;
            if (cycles) {
                e->completed += (uint32_t)(cycles * c->rounds);
                e->pomo.deadline_ms += cycles * cycle;
                events |= POMO_ALERTS;
            }
        }
    }
    if (e->pomo.running) e->pomo.remaining_ms = e->pomo.deadline_ms - ms;
    return events;
}

/* Key each alarm by its local calendar minute, even if the clock is synced
 * mid-minute, the DST hour repeats or the user dismissed it immediately. */
static uint32_t tick_alarms(ce_engine_t *e, const struct tm *t)
{
    if (!t || t->tm_wday < 0 || t->tm_wday > 6) return 0;
    uint32_t events = 0;
    unsigned day = 1U << ((t->tm_wday + 6) % 7);
    uint64_t date = ((uint64_t)t->tm_year * 12 + t->tm_mon) * 32 + t->tm_mday;
    uint64_t minute = (date * 24 + t->tm_hour) * 60 + t->tm_min + 1;
    for (unsigned i = 0; i < CE_ALARM_COUNT; i++) {
        const ce_alarm_t *a = &e->cfg.alarms[i];
        if (a->enabled && (a->days & day) && a->hour == t->tm_hour &&
            a->minute == t->tm_min && e->last_alarm[i] != minute) {
            e->last_alarm[i] = minute;
            events |= CE_ALARM(i);
        }
    }
    return events;
}

uint32_t ce_tick(ce_engine_t *e, uint64_t ms, const struct tm *local)
{
    uint32_t events = tick_pomo(e, ms) | tick_alarms(e, local);
    if (e->countdown.running) {
        if (ms >= e->countdown.deadline_ms) {
            e->countdown = (ce_timer_t){0};
            events |= CE_COUNTDOWN_DONE;
        } else {
            e->countdown.remaining_ms = e->countdown.deadline_ms - ms;
        }
    }
    for (unsigned i = 0; i < 3 + CE_ALARM_COUNT; i++) {
        if ((e->snoozed & (1U << i)) && ms >= e->snooze_until[i]) events |= 1U << i;
    }
    e->snoozed &= ~events;
    e->alerts |= events;
    return events;
}
