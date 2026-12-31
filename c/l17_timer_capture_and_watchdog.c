/*
 * L17: 16-bit Timer Prescaler, Input Capture & Watchdog Timer (WDT) Recovery
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l17_timer_capture_and_watchdog.c -o l17_timer_capture_and_watchdog.out
 *
 * Covers Lecture 17:
 *   - 48 MHz 16-bit timer rollover (~1.365 ms without prescaler)
 *   - Using prescalers to reach ms / second windows
 *   - Input capture pulse-width measurement (including 16-bit wraparound!)
 *   - Watchdog timer countdown: healthy patting vs hung task -> automatic reset
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static void print_timer_window(uint32_t tim_clk_hz, uint32_t prescaler) {
    uint32_t tick_hz = tim_clk_hz / prescaler;
    /* Full 16-bit rollover spans 65536 ticks (0..65535 -> wrap). */
    uint64_t rollover_us = (UINT64_C(65536) * UINT64_C(1000000)) / tick_hz;
    uint64_t rollover_ms = rollover_us / UINT64_C(1000);
    uint64_t rollover_fr = rollover_us % UINT64_C(1000);
    printf("  PSC=%5" PRIu32 " -> f_tick=%8" PRIu32 " Hz -> 16-bit rollover = %" PRIu64 " us"
           " (%" PRIu64 ".%03" PRIu64 " ms)\n",
           prescaler, tick_hz, rollover_us, rollover_ms, rollover_fr);
}

/* Input capture delta on a 16-bit wrapping up-counter (safe across 65535 -> 0). */
static uint16_t capture_pulse_ticks(uint16_t rising_cnt, uint16_t falling_cnt) {
    return (uint16_t)(falling_cnt - rising_cnt);
}

/* Simulated independent Watchdog Timer (counts down once per 1 ms tick). */
typedef struct {
    uint32_t reload_ms;
    uint32_t counter_ms;
    bool     reset_triggered;
} WatchdogTimer;

static void wdt_init(WatchdogTimer *w, uint32_t timeout_ms) {
    w->reload_ms       = timeout_ms;
    w->counter_ms      = timeout_ms;
    w->reset_triggered = false;
}

static void wdt_pat(WatchdogTimer *w) {
    w->counter_ms = w->reload_ms;
}

static bool wdt_tick_1ms(WatchdogTimer *w) {
    if (w->counter_ms > 0U) {
        w->counter_ms--;
    }
    if (w->counter_ms == 0U) {
        w->reset_triggered = true;
        return true; /* MCU reset! */
    }
    return false;
}

int main(void) {
    printf("=== 1. L17 16-bit Timer Rollover & Prescaler (48 MHz Input Clock) ===\n");
    print_timer_window(48000000U, 1U);     /* ~1.365 ms */
    print_timer_window(48000000U, 48U);    /* 1 us/tick -> 65.536 ms */
    print_timer_window(48000000U, 48000U); /* 1 ms/tick -> 65.536 s */
    printf("\n");

    printf("=== 2. L17 Input Capture Pulse-Width Measurement (1 us/tick) ===\n");
    uint16_t p1 = capture_pulse_ticks(1000U, 2500U);
    uint16_t p2 = capture_pulse_ticks(65500U, 140U); /* counter wrapped past 65535! */
    printf("  normal: rising= 1000, falling=2500 -> width=%" PRIu16 " us\n", p1);
    printf("  wrap  : rising=65500, falling= 140 -> width=%" PRIu16 " us\n\n", p2);

    printf("=== 3. L17 Watchdog Timer: Healthy Task vs Hung Loop (timeout=50 ms) ===\n");
    WatchdogTimer wdt;

    /* Scenario A: healthy loop pats the watchdog every 20 ms over 100 ms. */
    wdt_init(&wdt, 50U);
    for (uint32_t t = 1U; t <= 100U; t++) {
        if ((t % 20U) == 0U) {
            wdt_pat(&wdt);
        }
        if (wdt_tick_1ms(&wdt)) {
            printf("  Scenario A: UNEXPECTED RESET at t=%" PRIu32 " ms\n", t);
            break;
        }
    }
    printf("  Scenario A (pats every 20 ms): reset=%s (remaining=%" PRIu32 " ms)\n",
           wdt.reset_triggered ? "YES" : "NO", wdt.counter_ms);

    /* Scenario B: radiation/bug hangs CPU in an infinite loop at t=30 ms. */
    wdt_init(&wdt, 50U);
    uint32_t reset_time = 0U;
    for (uint32_t t = 1U; t <= 100U; t++) {
        bool cpu_hung = (t >= 30U);
        if (!cpu_hung && (t % 20U) == 0U) {
            wdt_pat(&wdt);
        }
        if (wdt_tick_1ms(&wdt)) {
            reset_time = t;
            break;
        }
    }
    printf("  Scenario B (hung at t=30 ms):  reset=%s at t=%" PRIu32 " ms (auto-recovered!)\n",
           wdt.reset_triggered ? "YES" : "NO", reset_time);

    return 0;
}
