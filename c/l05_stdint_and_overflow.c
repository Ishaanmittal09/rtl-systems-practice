/*
 * L5: Fixed-Width Integer Types, Wraparound, and Promotion Pitfalls
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l05_stdint_and_overflow.c -o l05_stdint_and_overflow.out
 */

#include <inttypes.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/*
 * Safe saturating addition for signed 16-bit sensor values (e.g., accelerometer
 * or current readings). In C, signed integer overflow is Undefined Behavior
 * (the compiler is allowed to assume it never happens and optimize checks away),
 * so we check the bound BEFORE adding.
 */
static int16_t saturating_add_i16(int16_t a, int16_t b) {
    if (b > 0 && a > INT16_MAX - b) {
        return INT16_MAX;
    }
    if (b < 0 && a < INT16_MIN - b) {
        return INT16_MIN;
    }
    return (int16_t)(a + b);
}

int main(void) {
    /*
     * 1. Why <stdint.h> instead of plain int/short/long?
     *
     * On an 8-bit AVR (Arduino Uno), `int` is 16 bits.
     * On a 32-bit ARM Cortex-M or x86_64 Linux, `int` is 32 bits.
     * Hardware registers and communication packets have exact bit widths, so
     * embedded C always uses uint8_t, int16_t, uint32_t, etc.
     */
    printf("=== 1. Fixed-Width Type Sizes ===\n");
    printf("sizeof(uint8_t)   = %zu byte  (max = %" PRIu8 ")\n",
           sizeof(uint8_t), (uint8_t)UINT8_MAX);
    printf("sizeof(int16_t)   = %zu bytes (range = %" PRId16 " .. %" PRId16 ")\n",
           sizeof(int16_t), (int16_t)INT16_MIN, (int16_t)INT16_MAX);
    printf("sizeof(uint32_t)  = %zu bytes (max = %" PRIu32 ")\n",
           sizeof(uint32_t), (uint32_t)UINT32_MAX);
    printf("sizeof(size_t)    = %zu bytes (used for sizes and array indices)\n",
           sizeof(size_t));
    printf("sizeof(uintptr_t) = %zu bytes (unsigned int wide enough to hold a pointer)\n\n",
           sizeof(uintptr_t));

    /*
     * 2. Unsigned wraparound is well-defined (modulo 2^N).
     *
     * Hardware timers constantly roll over (e.g., 16-bit timer wraps from
     * 65535 back to 0). Subtracting `now - start` in unsigned arithmetic
     * STILL gives the exact elapsed ticks as long as the true elapsed time
     * is less than 2^16 ticks.
     */
    printf("=== 2. Unsigned Wraparound & Hardware Timer Trick ===\n");
    uint8_t counter_8bit = 255U;
    counter_8bit = (uint8_t)(counter_8bit + 1U); /* wraps cleanly to 0 */
    printf("uint8_t 255 + 1 = %" PRIu8 "\n", counter_8bit);

    uint16_t timer_start = 65500U;
    uint16_t timer_now   = 20U; /* wrapped past 65535 -> 0 -> 20 */
    /*
     * Note the cast back to uint16_t: in C, operands narrower than `int` are
     * promoted to signed `int` before subtraction (`20 - 65500 = -65480`).
     * Casting back to uint16_t applies modulo 65536 -> 56 ticks.
     */
    uint16_t elapsed_ticks = (uint16_t)(timer_now - timer_start);
    printf("16-bit timer start=%" PRIu16 ", now=%" PRIu16 " -> elapsed=%" PRIu16 " ticks\n\n",
           timer_start, timer_now, elapsed_ticks);

    /*
     * 3. Silent truncation when storing an intermediate sum back into uint8_t.
     *
     * Choosing the smallest type saves RAM, which L5/L6 emphasize, BUT you must
     * widen to a larger type whenever intermediate arithmetic can exceed the
     * narrow type's max value (here 200 + 100 = 300 > 255).
     */
    printf("=== 3. Narrow Type Truncation vs Widening ===\n");
    uint8_t  adc_a     = 200U;
    uint8_t  adc_b     = 100U;
    uint8_t  truncated = (uint8_t)(adc_a + adc_b);          /* 300 mod 256 = 44! */
    uint16_t safe_sum  = (uint16_t)adc_a + (uint16_t)adc_b; /* 300 */
    printf("200 + 100 stored in uint8_t  = %" PRIu8 " (overflow wrapped!)\n", truncated);
    printf("200 + 100 stored in uint16_t = %" PRIu16 " (correct)\n\n", safe_sum);

    /*
     * 4. Signed vs Unsigned conversion pitfall.
     *
     * If you mix `int32_t` and `uint32_t` in the same expression (e.g.,
     * `temp_c < threshold_u32`), C's usual arithmetic conversions convert the
     * signed value to unsigned! Negative numbers turn into huge positive values.
     * `-Wextra` catches accidental mixing via `-Wsign-compare`.
     */
    printf("=== 4. Signed-to-Unsigned Conversion Trap ===\n");
    int32_t  temp_c        = -5;
    uint32_t threshold_u32 = 10U;
    uint32_t temp_as_u32   = (uint32_t)temp_c; /* -5 becomes 0xFFFFFFFB = 4294967291 */
    printf("int32_t -5 converted to uint32_t = %" PRIu32 " (0x%08" PRIX32 ")\n",
           temp_as_u32, temp_as_u32);
    printf("Is (uint32_t)(-5) < 10U ? %s (classic bug if types are mixed!)\n\n",
           (temp_as_u32 < threshold_u32) ? "true" : "false");

    /*
     * 5. Signed saturation instead of signed overflow UB.
     */
    printf("=== 5. Safe Saturating Signed Arithmetic ===\n");
    printf("saturating_add_i16(30000, 10000)   = %" PRId16 " (clamped at INT16_MAX)\n",
           saturating_add_i16(30000, 10000));
    printf("saturating_add_i16(-30000, -10000) = %" PRId16 " (clamped at INT16_MIN)\n",
           saturating_add_i16(-30000, -10000));
    printf("saturating_add_i16(1200, -450)     = %" PRId16 "\n\n",
           saturating_add_i16(1200, -450));

    /*
     * 6. L5 Lecture Recap: enum (State Machine) + if/else Water-Level Controller.
     *
     * L5 highlights enums for constructing readable embedded state machines and
     * uses a water-level sensor controlling a pump motor as a classic control-flow
     * example (turn motor ON when level is low, OFF when tank reaches high limit).
     */
    printf("=== 6. L5 Recap: enum State Machine & Water-Level Control ===\n");
    typedef enum {
        PUMP_OFF = 0,
        PUMP_ON  = 1
    } PumpState;

    PumpState pump = PUMP_OFF;
    const uint8_t levels_pct[] = {15U, 55U, 92U, 40U, 18U};
    for (size_t i = 0U; i < sizeof(levels_pct) / sizeof(levels_pct[0]); i++) {
        uint8_t level = levels_pct[i];
        if (level <= 20U) {
            pump = PUMP_ON;  /* low water -> start filling */
        } else if (level >= 90U) {
            pump = PUMP_OFF; /* tank full -> stop motor */
        }
        printf("  water=%2" PRIu8 "%% -> pump=%s\n",
               level, (pump == PUMP_ON) ? "ON" : "OFF");
    }

    /*
     * 7. L5 Lecture Recap: union (Two Views of the Same Bits in Memory).
     *
     * L5 notes that a `union` lets you inspect the exact same memory location
     * through two different types — here a 32-bit register word vs its 4 raw
     * bytes (also reveals host CPU endianness: byte[0] == 0x78 -> little-endian).
     */
    printf("\n=== 7. L5 Recap: union Dual View of 32-bit Word vs Bytes ===\n");
    typedef union {
        uint32_t word;
        uint8_t  bytes[4];
    } WordBytes;

    WordBytes reg_view;
    reg_view.word = 0x12345678U;
    printf("  word = 0x%08" PRIX32 " -> bytes = [%02" PRIX8 ", %02" PRIX8
           ", %02" PRIX8 ", %02" PRIX8 "] (%s-endian)\n",
           reg_view.word,
           reg_view.bytes[0], reg_view.bytes[1], reg_view.bytes[2], reg_view.bytes[3],
           (reg_view.bytes[0] == 0x78U) ? "little" : "big");

    return 0;
}
