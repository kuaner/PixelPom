/* Run in firmware/
 * cc -std=c11 -Wall -Wextra -Werror -Isrc \
 *   tests/test_clock_engine.c src/clock_engine.c src/chime.c \
 *   -lm -o /tmp/pixelpom-clock && /tmp/pixelpom-clock */
#include "clock_engine.h"
#include "chime.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void manual_cycles(void)
{
    ce_engine_t e;
    ce_init(&e, NULL);
    assert(e.round == 1 && e.completed == 0 && !e.pomo.running);
    assert(!e.cfg.auto_next && e.cfg.rounds == 4 && e.cfg.countdown_sec == 600);
    uint64_t now = 10000;
    for (int round = 1; round <= 4; ++round) {
        assert(e.phase == CE_FOCUS && e.round == round && e.pomo.remaining_ms == 25 * 60000);
        ce_pomo(&e, CE_START, now);
        assert(e.alerts == 0);
        now += 25 * 60000;
        assert(!ce_tick(&e, now - 1, NULL) && e.pomo.remaining_ms == 1);
        assert(ce_tick(&e, now, NULL) == CE_FOCUS_DONE);
        assert(e.phase == (round == 4 ? CE_LONG : CE_SHORT));
        assert(e.round == round && e.completed == (unsigned)round && !e.pomo.running);
        uint32_t rest = (round == 4 ? 15 : 5) * 60000;
        now += 15000;
        assert(!ce_tick(&e, now, NULL) && e.alerts == CE_FOCUS_DONE);
        assert(e.pomo.remaining_ms == rest);
        ce_pomo(&e, CE_TOGGLE, now);
        assert(e.pomo.running && !e.alerts);
        now += rest;
        assert(ce_tick(&e, now, NULL) == CE_BREAK_DONE && !e.pomo.running);
    }
    assert(e.round == 1 && e.phase == CE_FOCUS && e.completed == 4);
    ce_pomo(&e, CE_RESET, now);
    assert(!e.alerts && !e.pomo.running && e.completed == 4);
}

static void pause_and_skip(void)
{
    ce_engine_t e;
    ce_init(&e, NULL);
    ce_pomo(&e, CE_START, 0);
    ce_set_countdown(&e, 10, 0);
    ce_countdown(&e, CE_TOGGLE, 0);
    ce_countdown(&e, CE_START, 3);
    ce_countdown(&e, CE_PAUSE, 3333);
    assert(!ce_tick(&e, 10000, NULL) && e.countdown.remaining_ms == 6667);
    ce_pomo(&e, CE_TOGGLE, 10000);
    assert(!e.pomo.running && e.pomo.remaining_ms == 25 * 60000 - 10000);
    ce_countdown(&e, CE_START, 10000);
    assert(!ce_tick(&e, 16666, NULL) && e.countdown.remaining_ms == 1);
    assert(ce_tick(&e, 16667, NULL) == CE_COUNTDOWN_DONE);
    assert(!e.countdown.running && e.countdown.remaining_ms == 0);
    ce_countdown(&e, CE_TOGGLE, 17000);
    assert(e.countdown.running && e.countdown.deadline_ms == 27000 && !e.alerts);
    ce_countdown(&e, CE_RESET, 17001);
    assert(!e.countdown.running && e.countdown.remaining_ms == 10000);
    ce_pomo(&e, CE_SKIP, 18000);
    assert(e.phase == CE_SHORT && e.completed == 0 && !e.pomo.running);
    ce_pomo(&e, CE_START, 20000);
    ce_pomo(&e, CE_SKIP, 20500);
    assert(e.phase == CE_FOCUS && e.round == 1 && e.pomo.running && e.completed == 0);
    uint64_t deadline = e.pomo.deadline_ms;
    assert(ce_tick(&e, deadline, NULL) == CE_FOCUS_DONE);
    ce_pomo(&e, CE_SKIP, deadline);
    assert(e.round == 2 && e.completed == 1 && !e.pomo.running && !e.alerts);
}

static void configure_and_auto_advance(void)
{
    ce_engine_t e;
    ce_config_t cfg;
    ce_defaults(&cfg);
    cfg.focus_min = 0;
    cfg.long_min = 200;
    cfg.rounds = 0;
    cfg.alarms[0] = (ce_alarm_t){24, 60, 255, true};
    cfg.alarms[1] = (ce_alarm_t){7, 30, 0, true};
    ce_init(&e, &cfg);
    assert(e.cfg.focus_min == 1 && e.cfg.long_min == 99 && e.cfg.rounds == 1);
    assert(!e.cfg.alarms[0].enabled && !e.cfg.alarms[1].enabled);
    ce_set_countdown(&e, 0, 0);
    assert(e.cfg.countdown_sec == 1);
    ce_set_countdown(&e, UINT32_MAX, 0);
    assert(e.cfg.countdown_sec == 5999);
    ce_defaults(&cfg);
    ce_configure(&e, &cfg, 0);
    ce_pomo(&e, CE_START, 0);
    ce_countdown(&e, CE_START, 0);
    cfg.auto_next = true;
    cfg.short_min = 4;
    ce_configure(&e, &cfg, 5000);
    assert(e.pomo.running && e.pomo.deadline_ms == 25 * 60000 && e.countdown.running);
    cfg.focus_min = 3;
    ce_configure(&e, &cfg, 5000);
    assert(e.countdown.running && !e.pomo.running && e.pomo.remaining_ms == 180000);
    ce_pomo(&e, CE_START, 5000);
    assert(ce_tick(&e, 185700, NULL) == CE_FOCUS_DONE);
    assert(e.pomo.running && e.phase == CE_SHORT && e.pomo.remaining_ms == 239300);
    assert(e.alerts == CE_FOCUS_DONE && e.countdown.remaining_ms == 414300);
    ce_dismiss(&e, CE_ALL_ALERTS);
    /* Roughly two months elapse between ticks. Preserve the absolute phase. */
    uint64_t cycles = 2000;
    uint64_t late = 5000 + cycles * (4 * 3 + 3 * 4 + 15) * 60000 + 700;
    assert(ce_tick(&e, late, NULL) == (CE_BREAK_DONE | CE_FOCUS_DONE | CE_COUNTDOWN_DONE));
    assert(e.completed == cycles * 4 && e.phase == CE_FOCUS && e.round == 1);
    assert(e.pomo.running && e.pomo.remaining_ms == 179300 && !ce_tick(&e, late, NULL));
    cfg.rounds = 1;
    ce_configure(&e, &cfg, late);
    assert(!e.pomo.running && e.round == 1 && e.alerts == CE_COUNTDOWN_DONE);
    ce_pomo(&e, CE_START, late);
    assert(ce_tick(&e, late + 180000, NULL) == CE_FOCUS_DONE && e.phase == CE_LONG);
}

static void independent_alerts(void)
{
    ce_engine_t e;
    ce_config_t cfg;
    ce_defaults(&cfg);
    cfg.focus_min = 1;
    cfg.countdown_sec = 60;
    for (unsigned i = 0; i < CE_ALARM_COUNT; i++)
        cfg.alarms[i] = (ce_alarm_t){7, 30, i == 1 ? 64 : 127, true};
    ce_init(&e, &cfg);
    ce_pomo(&e, CE_START, 0);
    ce_countdown(&e, CE_START, 0);
    struct tm t = {.tm_year = 126, .tm_mon = 11, .tm_mday = 13, .tm_wday = 0,
                   .tm_hour = 7, .tm_min = 30, .tm_sec = 5};
    uint32_t all = CE_FOCUS_DONE | CE_COUNTDOWN_DONE | CE_ALARM(0) | CE_ALARM(1) | CE_ALARM(2);
    assert(!ce_tick(&e, 59999, NULL));
    assert(ce_tick(&e, 60000, &t) == all && e.alerts == all);
    ce_snooze(&e, CE_ALARM(2) | CE_COUNTDOWN_DONE, 60000);
    ce_snooze(&e, CE_ALARM(0), 62000);
    ce_dismiss(&e, CE_ALARM(1));
    assert(e.alerts == CE_FOCUS_DONE);
    ce_pomo(&e, CE_START, 62000);
    t.tm_sec = 14;
    assert(!ce_tick(&e, 69000, &t) && !e.alerts);
    cfg.alarms[2].enabled = false;
    ce_configure(&e, &cfg, 69000);
    assert(e.snoozed == (CE_ALARM(0) | CE_COUNTDOWN_DONE));
    assert(!ce_tick(&e, 359999, NULL));
    assert(ce_tick(&e, 360000, NULL) == CE_COUNTDOWN_DONE);
    assert(ce_tick(&e, 362000, NULL) == (CE_ALARM(0) | CE_BREAK_DONE));
    assert(e.alerts == (CE_ALARM(0) | CE_BREAK_DONE | CE_COUNTDOWN_DONE));
    ce_dismiss(&e, CE_ALL_ALERTS);
    assert(!ce_tick(&e, 363000, &t)); /* Same wall minute after a clock correction. */
    ++t.tm_mday;
    ++t.tm_wday;
    assert(ce_tick(&e, 86400000, &t) == CE_ALARM(0));
    ce_snooze(&e, CE_ALL_ALERTS, 86400000);
    ce_dismiss(&e, CE_ALL_ALERTS);
    assert(!ce_tick(&e, 86400000 + CE_SNOOZE_MS, NULL));
}

static void original_chimes(void)
{
    static int16_t full[2 * CHIME_RATE];
    int16_t block[2 * 157]; /* Deliberately does not divide a note boundary. */
    unsigned ms[] = {980, 765, 780};
    for (unsigned tone = 0; tone < CHIME_COUNT; ++tone) {
        size_t length = chime_render(tone, 100, 0, full, CHIME_RATE);
        assert(length == ms[tone] * CHIME_RATE / 1000);
        assert(full[0] == 0 && full[2 * length - 1] == 0);
        int peak = 0;
        for (size_t i = 0; i < length; ++i) {
            assert(full[2 * i] == full[2 * i + 1]);
            if (abs(full[2 * i]) > peak) peak = abs(full[2 * i]);
        }
        assert(peak > 7500 && peak <= 15000);
        size_t offset = 0;
        while (offset < length) {
            size_t n = chime_render(tone, 255, offset, block, 157);
            assert(n && n <= 157);
            assert(!memcmp(block, full + 2 * offset, 2 * n * sizeof(int16_t)));
            assert(chime_render(tone, 0, offset, block, 157) == n);
            for (size_t i = 0; i < n * 2; ++i) assert(block[i] == 0);
            offset += n;
        }
        assert(chime_render(tone, 30, length, block, 157) == 0);
        assert(chime_render(tone, 50, 0, block, 157) == 157);
        for (size_t i = 0; i < 314; ++i) assert(abs(2 * block[i] - full[i]) <= 1);
    }
    assert(!chime_render(CHIME_COUNT, 100, 0, full, CHIME_RATE));
}

static void speaker_test(void)
{
    /* Three steady tones and two 70 ms rests at the fixed test gain. */
    const int hz[] = {523, 784, 1047};
    int16_t pcm[2 * 293];
    int crossings[3] = {0}, peak[3] = {0}, previous = 0;
    unsigned frame = 0;
    for (;;) {
        size_t n = chime_render(CHIME_TEST, CHIME_TEST_VOLUME, frame, pcm, 293);
        if (!n) break;
        for (size_t i = 0; i < n; ++i, ++frame) {
            int sample = pcm[2 * i];
            assert(pcm[2 * i + 1] == sample);
            unsigned note = frame / (770 * CHIME_RATE / 1000);
            assert(note < 3);
            if (frame % (770 * CHIME_RATE / 1000) >= 700 * CHIME_RATE / 1000)
                assert(sample == 0);
            if (sample > 0 && previous <= 0) ++crossings[note];
            if (abs(sample) > peak[note]) peak[note] = abs(sample);
            previous = sample;
        }
    }
    assert(frame == 2240 * CHIME_RATE / 1000 && previous == 0);
    for (int i = 0; i < 3; ++i) {
        assert(abs(crossings[i] - hz[i] * 7 / 10) <= 1);
        assert(peak[i] >= 5990 && peak[i] <= 6000);
    }
}

int main(void)
{
    manual_cycles();
    pause_and_skip();
    configure_and_auto_advance();
    independent_alerts();
    original_chimes();
    speaker_test();
    puts("PixelPom clock, alarm and PCM tests passed");
    return 0;
}
