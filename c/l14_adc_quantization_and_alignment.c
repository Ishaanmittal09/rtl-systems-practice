/*
 * L14: ADC Quantization, Successive Approximation (SAR) & Data Alignment
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l14_adc_quantization_and_alignment.c -o l14_adc_quantization_and_alignment.out
 *
 * Covers Lecture 14:
 *   - Step size = (V_max - V_min) / 2^N  (10-bit @ 3.3 V -> ~3.22 mV/step)
 *   - SAR ADC binary search conversion (showing why fewer bits = faster conversion)
 *   - Right-aligned vs Left-aligned 10-bit result inside a 16-bit register
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static void print_bin16(uint16_t v) {
    for (int b = 15; b >= 0; b--) {
        putchar(((v >> b) & 1U) ? '1' : '0');
        if (b == 12 || b == 8 || b == 4) {
            putchar('_');
        }
    }
}

/* Step size in microvolts (uV) using pure integer math (no float). */
static uint32_t adc_step_uv(uint32_t vref_mv, uint8_t bits) {
    uint32_t levels = 1U << bits; /* safe for bits in 1..24 */
    return (uint32_t)(((uint64_t)vref_mv * 1000ULL) / levels);
}

/*
 * Models a Successive Approximation Register (SAR) ADC.
 *
 * Starts at the MSB and tests each bit for 1 clock cycle:
 *   - Tentatively set bit b = 1 in `trial`.
 *   - Compare DAC voltage of `trial` against sampled `input_mv`.
 *   - Keep bit b = 1 if V_dac <= V_in, otherwise clear bit b back to 0.
 * That's why an N-bit SAR takes N comparison steps (8-bit is faster than 12-bit!).
 */
static uint16_t sar_adc_convert(uint32_t input_mv, uint32_t vref_mv,
                                uint8_t bits, bool verbose) {
    if (input_mv > vref_mv) {
        input_mv = vref_mv;
    }

    uint32_t levels = 1U << bits;
    uint16_t code   = 0U;

    for (int b = (int)bits - 1; b >= 0; b--) {
        uint16_t trial = (uint16_t)(code | (uint16_t)(1U << b));
        uint32_t v_dac_mv = (uint32_t)(((uint64_t)trial * vref_mv) / levels);
        bool keep = (v_dac_mv <= input_mv);
        if (keep) {
            code = trial;
        }
        if (verbose) {
            printf("    bit %2d: trial=%4" PRIu16 " (DAC=%4" PRIu32 " mV) -> %s\n",
                   b, trial, v_dac_mv, keep ? "KEEP 1" : "CLR  0");
        }
    }
    return code;
}

int main(void) {
    const uint32_t vref_mv = 3300U;

    printf("=== 1. L14 ADC Resolution & Step Size (Vref = 3.3 V) ===\n");
    const uint8_t widths[] = {8U, 10U, 12U};
    for (int i = 0; i < 3; i++) {
        uint8_t n = widths[i];
        uint32_t step = adc_step_uv(vref_mv, n);
        printf("  %2u-bit: codes=[0..%4u], step=%" PRIu32 " uV (%" PRIu32 ".%02" PRIu32 " mV)\n",
               n, (unsigned)((1U << n) - 1U), step, step / 1000U, (step % 1000U) / 10U);
    }

    printf("\n=== 2. L14 10-bit SAR Conversion Trace for 1650 mV (Midpoint) ===\n");
    uint16_t mid = sar_adc_convert(1650U, vref_mv, 10U, true);
    uint32_t reconstructed_mv = (uint32_t)(((uint64_t)mid * vref_mv) / 1024ULL);
    printf("  Final 10-bit code = %" PRIu16 " (~%" PRIu32 " mV, quantization error = %" PRIu32 " mV)\n",
           mid, reconstructed_mv, 1650U - reconstructed_mv);

    uint16_t sample_2v5 = sar_adc_convert(2500U, vref_mv, 10U, false);
    printf("  2500 mV -> 10-bit code = %" PRIu16 "\n\n", sample_2v5);

    printf("=== 3. L14 Data Alignment: 10-bit Code Inside 16-bit Register ===\n");
    /* Use the exact 10-bit example pattern from the L14 slide: 0b01_0000_1101 (269). */
    uint16_t raw10       = 0x010DU;
    uint16_t right_align = raw10;
    uint16_t left_align  = (uint16_t)(raw10 << 6);

    printf("  Right-aligned : 0x%04" PRIX16 " (0b", right_align);
    print_bin16(right_align);
    printf(") -> direct value = %" PRIu16 "\n", right_align);

    printf("  Left-aligned  : 0x%04" PRIX16 " (0b", left_align);
    print_bin16(left_align);
    printf(") -> top 8 bits = %u (fast 8-bit read via >> 8)\n",
           (unsigned)(left_align >> 8));

    return 0;
}
