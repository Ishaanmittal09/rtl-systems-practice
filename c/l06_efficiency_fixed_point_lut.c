/*
 * L6: Efficiency Strategies - Fixed-Point Math, LUTs, and Ring-Buffer Shifts
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l06_efficiency_fixed_point_lut.c -o l06_efficiency_fixed_point_lut.out
 */

#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/*
 * 1. Fixed-point ADC scaling (zero floating-point operations).
 *
 * Small MCUs (AVR, MSP430, Cortex-M0/M0+/M3) have NO hardware FPU. Using `float`
 * pulls in kilobytes of software emulation code and costs tens/hundreds of extra
 * cycles per operation.
 *
 * For a 12-bit ADC (0..4095) with Vref = 3300 mV:
 *     mV = round(adc_raw * 3300 / 4095)
 *
 * Adding half the divisor (4095 / 2 = 2047) before integer division gives
 * nearest-millivolt rounding instead of floor truncation.
 * Note: 4095 * 3300 = 13,513,500 -> fits comfortably in uint32_t (NOT uint16_t!).
 */
#define ADC_MAX_COUNT 4095U
#define ADC_VREF_MV   3300U

static uint32_t adc_to_millivolts(uint16_t adc_raw) {
    if (adc_raw > ADC_MAX_COUNT) {
        adc_raw = ADC_MAX_COUNT;
    }
    return ((uint32_t)adc_raw * ADC_VREF_MV + (ADC_MAX_COUNT / 2U)) / ADC_MAX_COUNT;
}

/*
 * Q8.8 fixed-point example:
 *   - 8 integer bits + 8 fractional bits (1.0 is represented as 256 = 1 << 8).
 *   - Convert Celsius (in Q8.8) to Fahrenheit: F = C * 1.8 + 32.
 *   - 1.8 * 256 = 460.8 -> 461 (error < 0.05%).
 *   - Multiply in int32_t so intermediate product never overflows int16_t, then
 *     arithmetic right shift by 8 (or divide by 256 cleanly).
 */
#define Q8_SHIFT  8
#define Q8_SCALE  256
#define Q8_1_8    461 /* round(1.8 * 256) */

static int16_t celsius_to_fahrenheit_q8(int16_t c_q8) {
    int32_t scaled = ((int32_t)c_q8 * Q8_1_8);
    /* Signed division by 256 is portable across all C11 compilers (avoids
     * implementation-defined right-shift of negative signed integers). */
    int32_t f_q8 = (scaled / Q8_SCALE) + (32 * Q8_SCALE);
    return (int16_t)f_q8;
}

/*
 * 2. Precomputed const Lookup Table (LUT) in Flash (.rodata).
 *
 * Instead of computing sin(theta) at runtime (expensive series expansion),
 * precompute 16 evenly spaced 8-bit PWM duty values (0..255, centered at 128)
 * for one full sine period. Lookup is O(1) — just one array index.
 */
static const uint8_t SINE_PWM_LUT[16] = {
    128U, 176U, 218U, 245U, 255U, 245U, 218U, 176U,
    128U,  80U,  38U,  11U,   1U,  11U,  38U,  80U
};

/*
 * 3. Power-of-2 Moving Average Filter (strength reduction).
 *
 * Picking N = 8 (a power of 2) gives TWO free hardware optimizations:
 *   - Ring buffer index wrap: `(idx + 1U) & 7U` instead of slow `% 8`.
 *   - Average division:       `sum >> 3U` instead of slow `/ 8`.
 * Maintaining a running `sum` also makes each new sample O(1) instead of O(N).
 */
#define AVG_WINDOW_SHIFT 3U
#define AVG_WINDOW_SIZE  (1U << AVG_WINDOW_SHIFT) /* 8 */
#define AVG_WINDOW_MASK  (AVG_WINDOW_SIZE - 1U)   /* 7 */

typedef struct {
    uint16_t samples[AVG_WINDOW_SIZE];
    uint32_t running_sum;
    uint8_t  head;
    uint8_t  filled;
} MovingAvg8;

static void mavg_init(MovingAvg8 *f) {
    for (size_t i = 0U; i < AVG_WINDOW_SIZE; i++) {
        f->samples[i] = 0U;
    }
    f->running_sum = 0U;
    f->head        = 0U;
    f->filled      = 0U;
}

static uint16_t mavg_push(MovingAvg8 *f, uint16_t sample) {
    /* Subtract oldest sample leaving the window, add the new sample. */
    f->running_sum -= f->samples[f->head];
    f->samples[f->head] = sample;
    f->running_sum += sample;

    /* Power-of-2 bitmask wrap (no modulo instruction needed). */
    f->head = (uint8_t)((f->head + 1U) & AVG_WINDOW_MASK);

    if (f->filled < AVG_WINDOW_SIZE) {
        f->filled++;
        return (uint16_t)(f->running_sum / f->filled);
    }
    /* Once full, divide by 8 with a single logical shift right by 3. */
    return (uint16_t)(f->running_sum >> AVG_WINDOW_SHIFT);
}

/*
 * 4. Loop efficiency: hoisting invariants & counting down to zero.
 *
 * On many MCU ISAs (ARM Cortex-M, AVR), decrementing a loop counter and
 * branching on non-zero (`SUBS + BNE`) saves an explicit compare instruction
 * every iteration. Computing `gain * offset` outside the loop avoids
 * repeating invariant work on every element.
 */
static void apply_scale_offset(uint16_t *buf, size_t len, uint16_t gain, uint16_t offset) {
    const uint32_t bias = (uint32_t)gain * (uint32_t)offset; /* hoisted invariant */
    for (size_t i = len; i > 0U; --i) {
        size_t idx = i - 1U;
        buf[idx] = (uint16_t)((uint32_t)buf[idx] * gain + bias);
    }
}

/*
 * 5. L6 Lecture Ch. 4: Packing Non-Standard 10-bit ADC Samples into 5 Bytes.
 *
 * In L6, Prof. Chandrachoodan asks what to do with a 10-bit ADC when C has no
 * uint10_t type:
 *   - Store in uint16_t: simple, but wastes 6 bits per sample (4 samples = 8 bytes).
 *   - Drop 2 LSBs into uint8_t: saves RAM, but loses precision.
 *   - Bit-pack 4 x 10-bit = 40 bits into 5 bytes: zero precision loss, 37.5% less RAM!
 *
 * Bit layout across 5 bytes (LSB-first packing):
 *   byte[0] = s0[7:0]
 *   byte[1] = s1[5:0] << 2 | s0[9:8]
 *   byte[2] = s2[3:0] << 4 | s1[9:6]
 *   byte[3] = s3[1:0] << 6 | s2[9:4]
 *   byte[4] = s3[9:2]
 */
static void pack_4x10bit(const uint16_t in[4], uint8_t out[5]) {
    uint16_t s0 = in[0] & 0x03FFU;
    uint16_t s1 = in[1] & 0x03FFU;
    uint16_t s2 = in[2] & 0x03FFU;
    uint16_t s3 = in[3] & 0x03FFU;

    out[0] = (uint8_t)(s0 & 0xFFU);
    out[1] = (uint8_t)(((s0 >> 8) & 0x03U) | ((s1 & 0x3FU) << 2));
    out[2] = (uint8_t)(((s1 >> 6) & 0x0FU) | ((s2 & 0x0FU) << 4));
    out[3] = (uint8_t)(((s2 >> 4) & 0x3FU) | ((s3 & 0x03U) << 6));
    out[4] = (uint8_t)((s3 >> 2) & 0xFFU);
}

static void unpack_4x10bit(const uint8_t in[5], uint16_t out[4]) {
    out[0] = (uint16_t)((uint16_t)in[0]        | (((uint16_t)(in[1] & 0x03U)) << 8));
    out[1] = (uint16_t)(((uint16_t)in[1] >> 2) | (((uint16_t)(in[2] & 0x0FU)) << 6));
    out[2] = (uint16_t)(((uint16_t)in[2] >> 4) | (((uint16_t)(in[3] & 0x3FU)) << 4));
    out[3] = (uint16_t)(((uint16_t)in[3] >> 6) | (((uint16_t)in[4])           << 2));
}

/*
 * 6. L6 Lecture Ch. 12: Macro vs `static inline` (ABS example).
 *
 * A #define macro expands at compile time (zero call overhead), BUT evaluates
 * its argument twice — passing `x++` increments `x` TWICE!
 * A `static inline` function gives the same zero call overhead with type safety
 * and single argument evaluation.
 */
#define ABS_MACRO(x) (((x) < 0) ? -(x) : (x))

static inline int32_t abs_inline(int32_t x) {
    return (x < 0) ? -x : x;
}

int main(void) {
    printf("=== 1. Fixed-Point 12-bit ADC to Millivolts (No float) ===\n");
    const uint16_t adc_tests[] = {0U, 1024U, 2048U, 3072U, 4095U};
    for (size_t i = 0U; i < sizeof(adc_tests) / sizeof(adc_tests[0]); i++) {
        uint16_t raw = adc_tests[i];
        uint32_t mv  = adc_to_millivolts(raw);
        printf("  ADC=%4" PRIu16 " -> %4" PRIu32 " mV (%u.%03u V)\n",
               raw, mv, (unsigned)(mv / 1000U), (unsigned)(mv % 1000U));
    }

    printf("\n=== 2. Q8.8 Fixed-Point Celsius -> Fahrenheit ===\n");
    /* 25.5 C in Q8.8 = 25 * 256 + 128 = 6528 */
    int16_t c_q8 = (int16_t)(25 * Q8_SCALE + 128);
    int16_t f_q8 = celsius_to_fahrenheit_q8(c_q8);
    /* Print with 2 decimal digits using integer scaling (frac * 100 / 256). */
    int32_t f_whole = f_q8 / Q8_SCALE;
    int32_t f_frac  = ((f_q8 % Q8_SCALE) * 100) / Q8_SCALE;
    printf("  25.50 C -> %" PRId32 ".%02" PRId32 " F (exact is 77.90 F)\n",
           f_whole, f_frac);

    printf("\n=== 3. O(1) const Sine LUT for PWM ===\n");
    uint8_t phase = 0U;
    printf("  Full-cycle PWM duties (step=2): ");
    for (int step = 0; step < 8; step++) {
        printf("%" PRIu8 " ", SINE_PWM_LUT[phase]);
        phase = (uint8_t)((phase + 2U) & 0x0FU); /* wrap mod 16 with mask */
    }
    printf("\n");

    printf("\n=== 4. Power-of-2 Moving Average (Window=8, Shift >> 3) ===\n");
    MovingAvg8 filter;
    mavg_init(&filter);
    const uint16_t noisy_stream[] = {100U, 104U, 98U, 102U, 101U, 99U, 103U, 101U, 140U, 140U};
    for (size_t i = 0U; i < sizeof(noisy_stream) / sizeof(noisy_stream[0]); i++) {
        uint16_t avg = mavg_push(&filter, noisy_stream[i]);
        printf("  in=%3" PRIu16 " -> avg=%3" PRIu16 "\n", noisy_stream[i], avg);
    }

    printf("\n=== 5. Hoisted Invariant + Countdown Loop ===\n");
    uint16_t data[] = {1U, 2U, 3U, 4U};
    apply_scale_offset(data, 4U, 3U, 10U); /* out = x*3 + 3*10 */
    printf("  transformed: %" PRIu16 ", %" PRIu16 ", %" PRIu16 ", %" PRIu16 "\n",
           data[0], data[1], data[2], data[3]);

    printf("\n=== 6. L6 Strategy: Packing 4 x 10-bit ADC Samples into 5 Bytes ===\n");
    const uint16_t adc10_in[4] = {0U, 511U, 777U, 1023U};
    uint8_t        packed5[5];
    uint16_t       adc10_out[4];
    pack_4x10bit(adc10_in, packed5);
    unpack_4x10bit(packed5, adc10_out);
    printf("  packed 4x10-bit (5 bytes instead of 8): %02" PRIX8 " %02" PRIX8
           " %02" PRIX8 " %02" PRIX8 " %02" PRIX8 "\n",
           packed5[0], packed5[1], packed5[2], packed5[3], packed5[4]);
    printf("  unpacked back: %" PRIu16 ", %" PRIu16 ", %" PRIu16 ", %" PRIu16 "\n",
           adc10_out[0], adc10_out[1], adc10_out[2], adc10_out[3]);

    printf("\n=== 7. L6 Strategy: Macro vs static inline (ABS side-effect trap) ===\n");
    int32_t m_val = -5;
    int32_t i_val = -5;
    int32_t m_res = ABS_MACRO(m_val++); /* BUG: evaluates m_val++ twice -> m_val ends at -3! */
    int32_t i_res = abs_inline(i_val++); /* SAFE: evaluates i_val++ once -> i_val ends at -4 */
    printf("  ABS_MACRO(m_val++)  -> result=%" PRId32 ", m_val after=%" PRId32 " (incremented twice!)\n",
           m_res, m_val);
    printf("  abs_inline(i_val++) -> result=%" PRId32 ", i_val after=%" PRId32 " (safe)\n",
           i_res, i_val);

    return 0;
}
