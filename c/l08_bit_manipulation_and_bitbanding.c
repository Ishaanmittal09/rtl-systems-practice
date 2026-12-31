/*
 * L8: Bit Manipulation, ARM Bit-Banding, Volatile MMIO Pointers & Pointer Safety
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l08_bit_manipulation_and_bitbanding.c -o l08_bit_manipulation_and_bitbanding.out
 *
 * Includes the lecture's core C idioms:
 *   - 8-bit register bit ops (set, clear, toggle, check)
 *   - set_led_state() & is_button_pressed() using volatile uint32_t pointers
 *   - toggle_led() with volatile uint32_t * const
 *   - ARM Cortex BITBAND_PERIPH(addr, bit) macro formula + simulated atomic write
 *   - Pointer safety checks (explicit init, NULL guard, const read-only pointer)
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* Simulated peripheral registers (on an MCU these are fixed datasheet addresses). */
static volatile uint32_t s_gpio_odr_hw = 0x00000000U;
static volatile uint32_t s_gpio_idr_hw = 0x00000000U;

#define LED_PIN    5U
#define BUTTON_PIN 13U

/* Print an 8-bit value in binary (MSB -> LSB) to make bit masks easy to inspect. */
static void print_bin8(uint8_t val) {
    for (int bit = 7; bit >= 0; bit--) {
        putchar(((val >> bit) & 1U) ? '1' : '0');
        if (bit == 4) {
            putchar('_');
        }
    }
}

/*
 * Lecture L8 Slide: "Example: turn LED on or off"
 *
 * Note: using `1U << LED_PIN` instead of `1 << LED_PIN` prevents signed-shift
 * undefined behavior if someone later shifts to bit 31.
 */
static void set_led_state(int state) {
    volatile uint32_t *odr = &s_gpio_odr_hw;
    if (state) {
        *odr |= (1U << LED_PIN);   /* Set bit corresponding to LED pin */
    } else {
        *odr &= ~(1U << LED_PIN);  /* Clear bit corresponding to LED pin */
    }
}

/* Lecture L8 (Ch. 5): check whether a button input bit is set in IDR. */
static int is_button_pressed(void) {
    const volatile uint32_t *idr = &s_gpio_idr_hw;
    return ((*idr & (1U << BUTTON_PIN)) != 0U) ? 1 : 0;
}

/*
 * Lecture L8 Slide: "Volatile pointers"
 *
 * `volatile uint32_t * const` means:
 *   - The pointer address itself cannot change (`const` after `*`).
 *   - Every read/write to `*gpio_port_out` MUST happen in hardware (`volatile`),
 *     so the compiler cannot delete this void function as a "dead store".
 */
static volatile uint32_t * const gpio_port_out = &s_gpio_odr_hw;

static void toggle_led(uint32_t pin) {
    *gpio_port_out ^= (1U << pin);
}

/*
 * Verbatim Lecture L8 Slide: ARM Cortex Bit-Banding Macro
 *
 * Maps a 1 MB peripheral region (0x40000000..0x400FFFFF) onto a 32 MB alias
 * region (0x42000000..0x43FFFFFF). Each single bit of a 32-bit register gets
 * its own 32-bit word address: writing 1 or 0 atomically sets or clears just
 * that bit in hardware (no 3-step Read-Modify-Write race condition!).
 */
#define PERIPH_BASE         0x40000000UL
#define BITBAND_PERIPH_BASE 0x42000000UL
#define BITBAND_PERIPH(addr, bit) \
    (BITBAND_PERIPH_BASE + (((addr) - PERIPH_BASE) * 32UL) + ((bit) * 4UL))

/* Extra demo: model the hardware effect of an atomic bit-band alias write. */
static void sim_bitband_write(volatile uint32_t *reg, uint32_t bit, uint32_t value) {
    if (bit >= 32U) {
        return;
    }
    if (value != 0U) {
        *reg |= (1U << bit);
    } else {
        *reg &= ~(1U << bit);
    }
}

/* Pointer safety helper: always check != NULL before dereferencing. */
static bool safe_read_u32(const uint32_t *ptr, uint32_t *out) {
    if (ptr == NULL || out == NULL) {
        return false;
    }
    *out = *ptr;
    return true;
}

int main(void) {
    printf("=== 1. L8 8-bit Register Bit Operations (B7..B0) ===\n");
    uint8_t data = 0xEBU; /* 1110_1011 (same starting pattern used in L8!) */
    printf("  initial     : 0x%02" PRIX8 " (0b", data);
    print_bin8(data);
    printf(")\n");

    data |= (uint8_t)(1U << 3); /* Set bit 3 (0 -> 1) */
    printf("  set B3      : 0x%02" PRIX8 " (0b", data);
    print_bin8(data);
    printf(")\n");

    data &= (uint8_t)~(1U << 4); /* Clear bit 4 (1 -> 0) */
    printf("  clear B4    : 0x%02" PRIX8 " (0b", data);
    print_bin8(data);
    printf(")\n");

    data ^= (uint8_t)(1U << 5); /* Toggle bit 5 (1 -> 0) */
    printf("  toggle B5   : 0x%02" PRIX8 " (0b", data);
    print_bin8(data);
    printf(")\n");

    bool b6_set = (data & (uint8_t)(1U << 6)) != 0U;
    printf("  check B6    : %s\n\n", b6_set ? "SET (1)" : "CLEAR (0)");

    printf("=== 2. L8 set_led_state(), toggle_led() & is_button_pressed() ===\n");
    set_led_state(1);
    printf("  set_led_state(1)  -> ODR=0x%08" PRIX32 "\n", s_gpio_odr_hw);
    toggle_led(LED_PIN);
    printf("  toggle_led(5)     -> ODR=0x%08" PRIX32 "\n", s_gpio_odr_hw);
    set_led_state(0);
    printf("  set_led_state(0)  -> ODR=0x%08" PRIX32 "\n", s_gpio_odr_hw);

    s_gpio_idr_hw = (1U << BUTTON_PIN);
    printf("  button (IDR=0x%08" PRIX32 ") -> pressed=%d\n",
           s_gpio_idr_hw, is_button_pressed());
    s_gpio_idr_hw = 0U;
    printf("  button (IDR=0x%08" PRIX32 ") -> pressed=%d\n\n",
           s_gpio_idr_hw, is_button_pressed());

    printf("=== 3. L8 ARM Cortex Bit-Banding Alias Addresses ===\n");
    unsigned long sample_odr_addr = 0x40020014UL; /* example peripheral ODR address */
    unsigned long alias_bit5      = BITBAND_PERIPH(sample_odr_addr, 5UL);
    unsigned long alias_bit6      = BITBAND_PERIPH(sample_odr_addr, 6UL);
    printf("  ODR addr           = 0x%08lX\n", sample_odr_addr);
    printf("  alias for bit 5    = 0x%08lX (stride = 4 bytes/bit)\n", alias_bit5);
    printf("  alias for bit 6    = 0x%08lX\n", alias_bit6);

    s_gpio_odr_hw = 0x00000004U; /* sibling bit 2 already set */
    sim_bitband_write(&s_gpio_odr_hw, 5U, 1U);
    printf("  bitband set bit 5  -> ODR=0x%08" PRIX32 " (bit 2 untouched)\n", s_gpio_odr_hw);
    sim_bitband_write(&s_gpio_odr_hw, 5U, 0U);
    printf("  bitband clr bit 5  -> ODR=0x%08" PRIX32 " (bit 2 untouched)\n\n", s_gpio_odr_hw);

    printf("=== 4. L8 Pointer Safety (NULL check & const read-only) ===\n");
    const uint32_t sensor_val = 42U;
    uint32_t out = 0U;
    printf("  safe_read(NULL)        -> %s\n",
           safe_read_u32(NULL, &out) ? "ok" : "rejected");
    bool read_ok = safe_read_u32(&sensor_val, &out);
    printf("  safe_read(&sensor_val) -> %s, value=%" PRIu32 "\n",
           read_ok ? "ok" : "rejected", out);

    return 0;
}
