/*
 * L6: Low-Power Firmware Design - Busy-Wait vs Event-Driven Sleep (WFI)
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l06_low_power_event_loop.c -o l06_low_power_event_loop.out
 *
 * Core insight:
 *   Average current = (I_active * t_active + I_sleep * t_sleep) / t_total
 *
 * Keeping the CPU spinning in a polling loop burns active current 100% of the
 * time. Putting the MCU into sleep mode (e.g., ARM `WFI` = Wait For Interrupt)
 * whenever no event is pending, AND turning peripheral clocks on only while
 * actively sampling, cuts average current by 10x-50x.
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* Typical low-power MCU current draw in microamps (uA). */
#define CPU_ACTIVE_UA   5000U /* 5.0 mA in active run mode */
#define CPU_SLEEP_UA      10U /* 10 uA in sleep mode */
#define ADC_PERIPH_UA    800U /* 0.8 mA whenever ADC peripheral clock is left ON */

#define SIM_DURATION_MS 1000U /* 1 second timeline at 1 ms resolution */

/* Event flags set by ISRs (volatile because an ISR mutates them asynchronously). */
#define EVT_TIMER_SAMPLE (1U << 0)
#define EVT_BUTTON_PRESS (1U << 1)

typedef struct {
    uint32_t active_ms;
    uint32_t sleep_ms;
    uint32_t adc_on_ms;
    uint32_t samples_taken;
    uint32_t buttons_handled;
} PowerStats;

/*
 * Deterministic event schedule for a 1000 ms window:
 *   - Periodic timer interrupt every 100 ms -> triggers a 2 ms ADC measurement.
 *   - Asynchronous user button press at t = 237 ms and t = 712 ms -> 3 ms handler.
 */
static uint32_t hardware_events_at_tick(uint32_t t_ms) {
    uint32_t flags = 0U;
    if ((t_ms % 100U) == 0U) {
        flags |= EVT_TIMER_SAMPLE;
    }
    if (t_ms == 237U || t_ms == 712U) {
        flags |= EVT_BUTTON_PRESS;
    }
    return flags;
}

/*
 * Simulates one 1000 ms run under a chosen power policy:
 *   - use_sleep:       if false, CPU stays ACTIVE polling every ms;
 *                      if true, CPU executes WFI (sleep) whenever no work remains.
 *   - gate_adc_clock:  if false, ADC peripheral stays powered for the whole second;
 *                      if true, ADC clock is enabled ONLY during the 2 ms sample.
 */
static PowerStats run_power_sim(bool use_sleep, bool gate_adc_clock) {
    PowerStats stats = {0U, 0U, 0U, 0U, 0U};

    volatile uint32_t pending_events = 0U;
    uint32_t cpu_busy_remaining_ms   = 0U;
    uint32_t adc_busy_remaining_ms   = 0U;

    for (uint32_t t = 0U; t < SIM_DURATION_MS; t++) {
        /* 1. Hardware ISRs fire and set event bits (wakes CPU if sleeping). */
        pending_events |= hardware_events_at_tick(t);

        /* 2. Dispatch pending events if CPU is ready to process them. */
        if ((pending_events & EVT_TIMER_SAMPLE) != 0U) {
            pending_events &= ~EVT_TIMER_SAMPLE;
            cpu_busy_remaining_ms += 2U; /* 2 ms to acquire + filter ADC sample */
            adc_busy_remaining_ms += 2U; /* ADC peripheral needed during these 2 ms */
            stats.samples_taken++;
        }
        if ((pending_events & EVT_BUTTON_PRESS) != 0U) {
            pending_events &= ~EVT_BUTTON_PRESS;
            cpu_busy_remaining_ms += 3U; /* 3 ms debounce + UI update (no ADC) */
            stats.buttons_handled++;
        }

        /* 3. Account for CPU state during this 1 ms slice. */
        if (cpu_busy_remaining_ms > 0U) {
            stats.active_ms++;
            cpu_busy_remaining_ms--;
        } else if (use_sleep) {
            /* Nothing pending -> enter low-power sleep (`__WFI()` on Cortex-M). */
            stats.sleep_ms++;
        } else {
            /* Busy-wait polling loop keeps core running at full active current! */
            stats.active_ms++;
        }

        /* 4. Account for ADC peripheral power during this 1 ms slice. */
        if (gate_adc_clock) {
            if (adc_busy_remaining_ms > 0U) {
                stats.adc_on_ms++;
                adc_busy_remaining_ms--;
            }
        } else {
            /* Peripheral clock left enabled permanently (common beginner mistake). */
            stats.adc_on_ms++;
        }
    }

    return stats;
}

static void print_report(const char *mode_name, const PowerStats *s) {
    /*
     * Compute average current in microamps using pure 64-bit integer arithmetic:
     *   avg_uA = (active_ms * I_active + sleep_ms * I_sleep + adc_on_ms * I_adc) / 1000
     */
    uint64_t charge_uA_ms = (uint64_t)s->active_ms * CPU_ACTIVE_UA
                          + (uint64_t)s->sleep_ms  * CPU_SLEEP_UA
                          + (uint64_t)s->adc_on_ms * ADC_PERIPH_UA;
    uint32_t avg_uA = (uint32_t)(charge_uA_ms / SIM_DURATION_MS);

    /* Estimate runtime on a 220 mAh CR2032 coin cell: hours = (220,000 uAh) / avg_uA */
    uint32_t cr2032_hours = 220000U / (avg_uA > 0U ? avg_uA : 1U);

    printf("%-42s | active=%4" PRIu32 "ms sleep=%4" PRIu32 "ms adc=%4" PRIu32 "ms"
           " | avg=%4" PRIu32 " uA | CR2032 ~%" PRIu32 " h\n",
           mode_name, s->active_ms, s->sleep_ms, s->adc_on_ms, avg_uA, cr2032_hours);
}

int main(void) {
    printf("=== 1-Second Low-Power Policy Comparison (10 ADC samples + 2 button IRQs) ===\n\n");

    PowerStats busy_wait   = run_power_sim(false, false);
    PowerStats sleep_only  = run_power_sim(true,  false);
    PowerStats sleep_gated = run_power_sim(true,  true);

    print_report("1. Busy-wait polling + ADC always ON",     &busy_wait);
    print_report("2. Event-driven WFI sleep + ADC always ON", &sleep_only);
    print_report("3. Event-driven WFI sleep + ADC gated",     &sleep_gated);

    printf("\nNotice: Strategy 2 sleeps 97%% of the time yet still wastes 800 uA on an idle ADC.\n");
    printf("Combining WFI sleep + peripheral clock gating (Strategy 3) maximizes battery life.\n");

    return 0;
}
