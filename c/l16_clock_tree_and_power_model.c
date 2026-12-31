/*
 * L16: Microcontroller Clock Tree, RC Oscillator Drift & CMOS Power (P ~ C*V^2*f)
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l16_clock_tree_and_power_model.c -o l16_clock_tree_and_power_model.out
 *
 * Covers Lecture 16:
 *   - STM32C031 clock tree prescalers (SYSCLK -> HCLK -> PCLK -> TCLK + LSE RTC)
 *   - Internal RC drift (1% & 5% error over 1 min, 1 hr, 24 hr)
 *   - CMOS dynamic power scaling P = C * V^2 * f (5 V vs 2.5 V, DFS, clock gating)
 */

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    uint32_t src_hz;
    uint32_t sys_div;
    uint32_t ahb_div;
    uint32_t apb_div;
    uint32_t lse_hz;
    uint32_t rtc_div;
} ClockTree;

static void print_clock_tree(const ClockTree *c) {
    uint32_t sysclk = c->src_hz / c->sys_div;
    uint32_t hclk   = sysclk / c->ahb_div;
    uint32_t pclk   = hclk / c->apb_div;
    uint32_t rtc_hz = c->lse_hz / c->rtc_div;

    printf("  SRC    = %" PRIu32 " MHz\n", c->src_hz / 1000000U);
    printf("  SYSCLK = %" PRIu32 " MHz (/%u)\n", sysclk / 1000000U, (unsigned)c->sys_div);
    printf("  HCLK   = %" PRIu32 " MHz (/%u) -> CPU, AHB, DMA, SysTick\n",
           hclk / 1000000U, (unsigned)c->ahb_div);
    printf("  PCLK   = %" PRIu32 " MHz (/%u) -> APB peripherals & timers\n",
           pclk / 1000000U, (unsigned)c->apb_div);
    printf("  RTC    = %" PRIu32 " Hz (LSE %" PRIu32 " Hz / %" PRIu32 ")\n\n",
           rtc_hz, c->lse_hz, c->rtc_div);
}

/*
 * Dynamic CMOS power in microwatts (uW):
 *   P = C * V^2 * f
 * Scaled cleanly in integer units: C in pF (1e-12), V in mV (1e-3), f in kHz (1e3):
 *   C_pF * V_mV^2 * f_kHz * 10^(-12 - 6 + 3) = * 10^-15 W = * 10^-9 uW.
 * Divide by 1e9 to obtain microwatts (uW).
 */
static uint64_t cmos_dynamic_power_uw(uint32_t cap_pf, uint32_t vdd_mv, uint32_t freq_khz) {
    uint64_t v2 = (uint64_t)vdd_mv * (uint64_t)vdd_mv; /* up to 2.5e7 */
    /* Split divide to guarantee zero uint64_t overflow. */
    uint64_t c_v2_scaled = ((uint64_t)cap_pf * v2) / 1000ULL;
    return (c_v2_scaled * (uint64_t)freq_khz) / 1000000ULL;
}

int main(void) {
    printf("=== 1. L16 STM32C031 Clock Tree Configuration ===\n");
    ClockTree cfg = {
        .src_hz  = 48000000U, /* HSI48 RC or 4->48 MHz PLL */
        .sys_div = 1U,
        .ahb_div = 1U,
        .apb_div = 2U,        /* slow APB peripherals to 24 MHz to save power */
        .lse_hz  = 32768U,    /* 2^15 Hz external watch crystal */
        .rtc_div = 32768U     /* exact 1 Hz tick */
    };
    print_clock_tree(&cfg);

    printf("=== 2. L16 Internal RC Oscillator Drift (1%% vs 5%% Tolerance) ===\n");
    const uint32_t errs_pct[] = {1U, 5U};
    for (int i = 0; i < 2; i++) {
        uint32_t e = errs_pct[i];
        uint32_t per_min_ms = (60U * 1000U * e) / 100U;
        uint32_t per_hr_s   = (3600U * e) / 100U;
        uint32_t per_day_s  = (86400U * e) / 100U;
        printf("  +/-%" PRIu32 "%% RC error -> %" PRIu32 ".%" PRIu32 " s/min | "
               "%" PRIu32 " s/hr | %" PRIu32 " min %" PRIu32 " s / day\n",
               e, per_min_ms / 1000U, (per_min_ms % 1000U) / 100U,
               per_hr_s, per_day_s / 60U, per_day_s % 60U);
    }
    printf("\n");

    printf("=== 3. L16 CMOS Dynamic Power (P = C * V^2 * f, C_eff = 200 pF) ===\n");
    const uint32_t c_eff_pf = 200U;
    uint64_t p_5v_48  = cmos_dynamic_power_uw(c_eff_pf, 5000U, 48000U);
    uint64_t p_2v5_48 = cmos_dynamic_power_uw(c_eff_pf, 2500U, 48000U);
    uint64_t p_2v5_12 = cmos_dynamic_power_uw(c_eff_pf, 2500U, 12000U);
    uint64_t p_gated  = cmos_dynamic_power_uw(c_eff_pf, 2500U, 0U);

    printf("  5.0 V @ 48 MHz -> %" PRIu64 " uW (baseline)\n", p_5v_48);
    printf("  2.5 V @ 48 MHz -> %" PRIu64 " uW (%" PRIu64 "x lower: V^2 scaling!)\n",
           p_2v5_48, p_5v_48 / p_2v5_48);
    printf("  2.5 V @ 12 MHz -> %" PRIu64 " uW (%" PRIu64 "x lower: V^2 + DFS)\n",
           p_2v5_12, p_5v_48 / p_2v5_12);
    printf("  Clock gated (f=0) -> %" PRIu64 " uW dynamic\n", p_gated);

    return 0;
}
