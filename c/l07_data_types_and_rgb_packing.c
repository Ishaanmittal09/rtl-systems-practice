/*
 * L7: Memory Optimization - Data Type Selection, Delay Loops, and 16-bit RGB Packing
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l07_data_types_and_rgb_packing.c -o l07_data_types_and_rgb_packing.out
 *
 * Contains all 3 verbatim C code snippets shown on slides in L7:
 *   1. sumValues()  - choosing right-sized array & accumulator types
 *   2. delay_ms()   - volatile busy-wait loop & loop-counter width trade-off
 *   3. packRGB()    - packing 24-bit RGB (8+8+8) into 16-bit RGB565 (5+6+5)
 * Plus companion demos illustrating overflow safety and RGB565 unpacking.
 */

#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* ============================================================================
 * L7 Lecture Snippet 1: Memory Optimization - Data Type Selection (~27:10)
 *
 * Storing 8-bit values in `uint8_t[]` instead of `int[]` cuts array RAM usage
 * by 4x on a 32-bit MCU.
 *
 * Subtle caveat to watch for: returning `uint8_t` works ONLY if the total sum
 * is guaranteed <= 255; otherwise it wraps modulo 256 (see demo below!).
 * ============================================================================ */
static uint8_t sumValues(uint8_t values[], size_t numValues) {
    uint8_t sum = 0;
    for (size_t i = 0; i < numValues; i++) {
        sum += values[i];
    }
    return sum; /* Return the sum as uint8_t */
}

/* Extra companion: keep the compact uint8_t[] array, widen ONLY the accumulator. */
static uint16_t sumValuesSafe16(const uint8_t values[], size_t numValues) {
    uint16_t sum = 0U;
    for (size_t i = 0U; i < numValues; i++) {
        sum = (uint16_t)(sum + values[i]);
    }
    return sum;
}

/* ============================================================================
 * L7 Lecture Snippet 2: Loop Variable Type Selection & volatile (~27:35)
 *
 * Two key teaching points from L7:
 *   1. `volatile int j` stops an optimizing compiler (-O2) from deleting the
 *      empty inner loop completely as dead code!
 *   2. Type width trade-off: `uint32_t milliseconds` handles up to ~4e9 ms
 *      (~49.7 days). Shrinking `j` from `int` to `uint16_t` might look smaller,
 *      but on a 32-bit MCU loop counters live in 32-bit registers — forcing a
 *      narrower type can actually add extra masking instructions (L6 & L7!).
 * ============================================================================ */
static void delay_ms(uint32_t milliseconds) {
    for (uint32_t i = 0; i < milliseconds; i++) {
        for (volatile int j = 0; j < 1000; j++) {
            /* Busy wait loop for roughly 1 millisecond (target-clock dependent) */
        }
    }
}

/* ============================================================================
 * L7 Lecture Snippet 3: Data Packing - 24-bit RGB888 -> 16-bit RGB565 (~30:46)
 *
 * Compresses three 8-bit channels (24 bits = 3 bytes/pixel) into a single
 * uint16_t (16 bits = 2 bytes/pixel, saving 33% framebuffer RAM):
 *
 *   Bits [4:0]   (5 bits) = Red   (top 5 bits of r: r >> 3)
 *   Bits [10:5]  (6 bits) = Green (top 6 bits of g: g >> 2, shifted left 5)
 *   Bits [15:11] (5 bits) = Blue  (top 5 bits of b: b >> 3, shifted left 11)
 *
 * Operator precedence note: `>>` and `<<` share the same precedence and
 * associate LEFT-TO-RIGHT, so `(uint16_t)g >> 2 << 5` parses as
 * `((uint16_t)g >> 2) << 5`.
 * ============================================================================ */
static uint16_t packRGB(uint8_t r, uint8_t g, uint8_t b) {
    uint16_t packed = 0;
    packed |= (uint16_t)r >> 3;        /* 5 bits for red   */
    packed |= (uint16_t)g >> 2 << 5;   /* 6 bits for green */
    packed |= (uint16_t)b >> 3 << 11;  /* 5 bits for blue  */
    return packed;
}

/* Extra companion: unpack RGB565 back to 8-bit channels to see the quantization loss. */
static void unpackRGB(uint16_t packed, uint8_t *r, uint8_t *g, uint8_t *b) {
    *r = (uint8_t)((packed & 0x001FU) << 3);         /* restore 5 bits to MSBs [7:3] */
    *g = (uint8_t)(((packed >> 5) & 0x003FU) << 2);  /* restore 6 bits to MSBs [7:2] */
    *b = (uint8_t)(((packed >> 11) & 0x001FU) << 3); /* restore 5 bits to MSBs [7:3] */
}

int main(void) {
    printf("=== 1. L7 Lecture Snippet: sumValues() ===\n");
    uint8_t small_vals[] = {10U, 20U, 30U, 40U};
    uint8_t big_vals[]   = {100U, 100U, 100U};
    printf("  sumValues({10,20,30,40})    = %" PRIu8 " (fits in uint8_t)\n",
           sumValues(small_vals, 4U));
    printf("  sumValues({100,100,100})    = %" PRIu8 " (wrapped 300 mod 256!)\n",
           sumValues(big_vals, 3U));
    printf("  sumValuesSafe16({100,100,100}) = %" PRIu16 " (compact array + wide accumulator)\n\n",
           sumValuesSafe16(big_vals, 3U));

    printf("=== 2. L7 Lecture Snippet: delay_ms() with volatile loop counter ===\n");
    delay_ms(5U);
    printf("  Completed delay_ms(5) busy-wait (volatile j prevented compiler dead-code removal)\n\n");

    printf("=== 3. L7 Lecture Snippet: packRGB() 24-bit -> 16-bit RGB565 ===\n");
    const uint8_t test_colors[4][3] = {
        {255U,   0U,   0U}, /* pure red   */
        {  0U, 255U,   0U}, /* pure green */
        {  0U,   0U, 255U}, /* pure blue  */
        {200U, 150U, 100U}  /* mixed color — shows mild LSB quantization loss */
    };

    for (size_t i = 0U; i < 4U; i++) {
        uint8_t  r = test_colors[i][0];
        uint8_t  g = test_colors[i][1];
        uint8_t  b = test_colors[i][2];
        uint16_t p = packRGB(r, g, b);
        uint8_t  ur, ug, ub;
        unpackRGB(p, &ur, &ug, &ub);
        printf("  RGB(%3" PRIu8 ",%3" PRIu8 ",%3" PRIu8 ") -> packed 0x%04" PRIX16
               " -> unpacked RGB(%3" PRIu8 ",%3" PRIu8 ",%3" PRIu8 ")\n",
               r, g, b, p, ur, ug, ub);
    }

    printf("\n  Framebuffer savings (320x240 display): %u KB (24-bit) -> %u KB (16-bit RGB565)\n",
           (320U * 240U * 3U) / 1024U, (320U * 240U * 2U) / 1024U);

    return 0;
}
