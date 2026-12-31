/*
 * L11: LED Current-Limiting Resistor, Current Limits & Software Switch Debouncing
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l11_gpio_resistor_and_debounce.c -o l11_gpio_resistor_and_debounce.out
 *
 * Covers Lecture 11 (+ L13 Multicomp Red LED thermal derating curve):
 *   1. LED series resistor calculation R = (V_supply - V_f) / I_f
 *   2. Thermal derating above 50 C (0.4 mA/C from L13 datasheet)
 *   3. GPIO source/sink current limit check (why motors need BJT/MOSFET/relay)
 *   4. Software switch debouncer filtering ~10 ms mechanical contact bounce
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Integer-safe resistor math in Ohms:
 *   V in millivolts (mV), I in milliamps (mA) -> (mV / mA) = Ohms directly!
 * Adds half divisor for nearest-ohm rounding. */
static uint32_t calc_led_resistor_ohm(uint32_t v_supply_mv, uint32_t v_forward_mv,
                                      uint32_t i_target_ma) {
    if (v_supply_mv <= v_forward_mv || i_target_ma == 0U) {
        return 0U;
    }
    uint32_t v_drop_mv = v_supply_mv - v_forward_mv;
    return (v_drop_mv + (i_target_ma / 2U)) / i_target_ma;
}

/* L13 Multicomp Red LED rating: 20 mA continuous up to 50 C, derate 0.4 mA/C above 50 C. */
static uint32_t led_max_current_ma_x10(int32_t temp_c) {
    if (temp_c <= 50) {
        return 200U; /* 20.0 mA stored in tenths of a milliamp */
    }
    uint32_t drop = (uint32_t)(temp_c - 50) * 4U; /* 0.4 mA/C = 4 tenths/C */
    return (drop >= 200U) ? 0U : (200U - drop);
}

/* Software debouncer: accepts a new button state only after N consecutive identical ticks. */
#define DEBOUNCE_STABLE_MS 10U

typedef struct {
    uint8_t stable_state;
    uint8_t last_raw;
    uint8_t stable_count;
} DebounceFilter;

static void debounce_init(DebounceFilter *f, uint8_t initial_state) {
    f->stable_state = initial_state;
    f->last_raw     = initial_state;
    f->stable_count = 0U;
}

/* Returns true ONLY on a verified rising edge (button cleanly pressed). */
static bool debounce_update(DebounceFilter *f, uint8_t raw_sample) {
    if (raw_sample == f->last_raw) {
        if (f->stable_count < DEBOUNCE_STABLE_MS) {
            f->stable_count++;
        }
    } else {
        f->last_raw     = raw_sample;
        f->stable_count = 1U;
    }

    if (f->stable_count >= DEBOUNCE_STABLE_MS && raw_sample != f->stable_state) {
        f->stable_state = raw_sample;
        return (f->stable_state == 1U);
    }
    return false;
}

int main(void) {
    printf("=== 1. L11 LED Current-Limiting Resistor Calculator ===\n");
    uint32_t r_5v  = calc_led_resistor_ohm(5000U, 2000U, 20U);
    uint32_t r_3v3 = calc_led_resistor_ohm(3300U, 2200U, 20U);
    printf("  5.0 V supply, Red Vf=2.0 V, If=20 mA -> R = %" PRIu32 " ohm (L11 exact example)\n", r_5v);
    printf("  3.3 V supply, Red Vf=2.2 V, If=20 mA -> R = %" PRIu32 " ohm (L13 typ Vf)\n\n", r_3v3);

    printf("=== 2. L13 LED Thermal Derating (0.4 mA/C above 50 C) ===\n");
    const int32_t temps[] = {25, 50, 65, 80};
    for (size_t i = 0U; i < sizeof(temps) / sizeof(temps[0]); i++) {
        uint32_t ma_x10 = led_max_current_ma_x10(temps[i]);
        printf("  Ta=%2" PRId32 " C -> max If = %" PRIu32 ".%" PRIu32 " mA\n",
               temps[i], ma_x10 / 10U, ma_x10 % 10U);
    }
    printf("\n");

    printf("=== 3. L11 GPIO Source/Sink Current Limit Check ===\n");
    const uint32_t mcu_pin_max_ma = 20U;
    const struct { const char *load; uint32_t ma; } loads[] = {
        {"Status Red LED (with R)", 10U},
        {"Bright Indicator LED",    20U},
        {"Small DC Motor",         100U},
    };
    for (size_t i = 0U; i < 3U; i++) {
        bool ok = (loads[i].ma <= mcu_pin_max_ma);
        printf("  %-24s (%3" PRIu32 " mA vs %" PRIu32 " mA pin max) -> %s\n",
               loads[i].load, loads[i].ma, mcu_pin_max_ma,
               ok ? "OK direct drive" : "USE BJT / MOSFET / RELAY!");
    }
    printf("\n");

    printf("=== 4. L11 Software Switch Debouncing (1 ms samples, 10 ms stable) ===\n");
    /* Mechanical contact bounce on a SINGLE press, followed by steady 1s then release. */
    const uint8_t raw_trace[] = {
        0, 0,
        1, 0, 1, 1, 0, 1,             /* 6 ms of noisy contact bounce */
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, /* 10 ms stable HIGH */
        1, 0, 1, 0, 0, 0, 0, 0        /* release with small bounce */
    };
    size_t n = sizeof(raw_trace) / sizeof(raw_trace[0]);

    uint32_t raw_presses = 0U;
    uint32_t debounced_presses = 0U;
    uint8_t  prev_raw = 0U;

    DebounceFilter db;
    debounce_init(&db, 0U);

    for (size_t t = 0U; t < n; t++) {
        if (raw_trace[t] == 1U && prev_raw == 0U) {
            raw_presses++;
        }
        prev_raw = raw_trace[t];

        if (debounce_update(&db, raw_trace[t])) {
            debounced_presses++;
            printf("  t=%2zu ms -> CLEAN PRESS ACCEPTED\n", t);
        }
    }
    printf("  Raw edge count (noisy) = %" PRIu32 " | Debounced presses = %" PRIu32 "\n",
           raw_presses, debounced_presses);

    return 0;
}
