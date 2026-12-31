/*
 * L15: PWM Timer Setup, Duty Cycle Average Voltage & Potentiometer Mapping
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l15_pwm_timer_and_duty.c -o l15_pwm_timer_and_duty.out
 *
 * Covers Lecture 15:
 *   - DAC voltage formula (10-bit code 400 -> 1.289 V at 3.3 V ref)
 *   - Verbatim L15 setupPWM() timer configuration (16 MHz / 16, PERIOD=1000, COMPARE=500)
 *   - Cycle-by-cycle waveform for L15's 2-high / 3-low (40% duty) example
 *   - Wokwi Arduino map(pot, 0, 1023, 0, 255) check (72 -> 17, 644 -> 160)
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define PWM_MODE 1U

typedef struct {
    volatile uint32_t PRESCALER;
    volatile uint32_t PERIOD;
    volatile uint32_t COMPARE;
    volatile uint32_t MODE;
    volatile bool     RUNNING;
} TimerRegs;

static TimerRegs s_tim_hw = {0U, 0U, 0U, 0U, false};
#define TIMER (&s_tim_hw)

static void timer_start(TimerRegs *t) {
    t->RUNNING = true;
}

/* Verbatim L15 Timer PWM setup (adapted with timer_start() for standard C11). */
static void setupPWM(void) {
    /* 16 MHz input clock / 16 prescaler = 1 MHz tick (1 us per count).
     * Period = 1000 counts -> 1000 us = 1 ms -> 1 kHz PWM frequency. */
    TIMER->PRESCALER = 16U;
    TIMER->PERIOD    = 1000U;

    /* Duty cycle = 500 / 1000 = 50%. */
    TIMER->COMPARE   = 500U;

    TIMER->MODE = PWM_MODE;
    timer_start(TIMER);
}

static void print_pwm_summary(const TimerRegs *t, uint32_t clk_hz, uint32_t vdd_mv) {
    uint32_t tick_hz  = clk_hz / t->PRESCALER;
    uint32_t pwm_hz   = tick_hz / t->PERIOD;
    uint32_t duty_pct = (t->COMPARE * 100U) / t->PERIOD;
    uint32_t v_avg_mv = (uint32_t)(((uint64_t)t->COMPARE * vdd_mv) / t->PERIOD);

    printf("  PSC=%" PRIu32 " -> tick=%" PRIu32 " kHz | PERIOD=%" PRIu32 " -> f_pwm=%" PRIu32 " Hz"
           " | CMP=%" PRIu32 " -> duty=%" PRIu32 "%% | V_avg=%" PRIu32 " mV (running=%s)\n",
           t->PRESCALER, tick_hz / 1000U, t->PERIOD, pwm_hz,
           t->COMPARE, duty_pct, v_avg_mv, t->RUNNING ? "yes" : "no");
}

/* Exact Arduino integer map() implementation used in L15's Wokwi sketch. */
static int32_t map_range(int32_t x, int32_t in_min, int32_t in_max,
                         int32_t out_min, int32_t out_max) {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

int main(void) {
    const uint32_t clk_hz = 16000000U;
    const uint32_t vdd_mv = 3300U;

    printf("=== 1. L15 Ideal 10-bit DAC Reference Example ===\n");
    uint32_t dac_code = 400U;
    uint32_t dac_mv   = (dac_code * vdd_mv) / 1024U;
    printf("  10-bit code=%" PRIu32 " @ 3.3 V -> %" PRIu32 " mV (1.289 V)\n\n",
           dac_code, dac_mv);

    printf("=== 2. L15 setupPWM() Timer Register Config ===\n");
    setupPWM();
    print_pwm_summary(TIMER, clk_hz, vdd_mv);

    TIMER->COMPARE = 300U; /* change duty cycle to 30% on the fly */
    print_pwm_summary(TIMER, clk_hz, vdd_mv);
    printf("\n");

    printf("=== 3. L15 5-Cycle Waveform (2 High / 3 Low = 40%% Duty) ===\n  ");
    uint32_t high_cycles = 0U;
    const uint32_t period_cycles = 5U;
    const uint32_t on_cycles     = 2U;
    for (uint32_t tick = 0U; tick < 10U; tick++) {
        bool out = (tick % period_cycles) < on_cycles;
        if (tick < period_cycles && out) {
            high_cycles++;
        }
        printf("%s", out ? "‾‾" : "__");
    }
    uint32_t duty40 = (high_cycles * 100U) / period_cycles;
    uint32_t vavg40 = (high_cycles * vdd_mv) / period_cycles;
    printf("  (duty=%" PRIu32 "%%, V_avg=%" PRIu32 " mV)\n\n", duty40, vavg40);

    printf("=== 4. L15 Wokwi Potentiometer -> 8-bit PWM Mapping ===\n");
    const int32_t pots[] = {0, 72, 512, 644, 1023};
    for (int i = 0; i < 5; i++) {
        int32_t pwm = map_range(pots[i], 0, 1023, 0, 255);
        uint32_t est_mv = ((uint32_t)pwm * vdd_mv) / 255U;
        printf("  pot=%4" PRId32 " -> pwm=%3" PRId32 "/255 (~%" PRIu32 " mV)\n",
               pots[i], pwm, est_mv);
    }

    return 0;
}
