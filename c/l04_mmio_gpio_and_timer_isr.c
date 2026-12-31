/*
 * L4: Embedded C Hardware Patterns - Direct GPIO Register Access & Timer ISR
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l04_mmio_gpio_and_timer_isr.c -o l04_mmio_gpio_and_timer_isr.out
 *
 * Includes BOTH verbatim code patterns from L4 ("Embedded Programming" slide):
 *   1. Configuring GPIO Port F pin PF2 as digital output and driving it HIGH.
 *   2. Timer0 interrupt handler clearing its interrupt flag and toggling PA0.
 */

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

/*
 * On the real ARM Cortex-M MCU shown in L4 (TI TM4C / Tiva-C), these macros
 * point directly to physical memory-mapped peripheral addresses from the datasheet:
 *
 *   #define GPIO_PORTF_DATA_R  (*((volatile uint32_t *)0x400253FC))
 *   #define GPIO_PORTF_DIR_R   (*((volatile uint32_t *)0x40025400))
 *   #define GPIO_PORTF_DEN_R   (*((volatile uint32_t *)0x4002551C))
 *   #define GPIO_PORTA_DATA_R  (*((volatile uint32_t *)0x400043FC))
 *
 * On Linux we cannot dereference raw MCU physical addresses (OS memory protection
 * triggers SIGSEGV), so we back those exact register macros with static volatile
 * variables. Notice the register access syntax below stays 100% identical!
 */
static volatile uint32_t s_portf_data_hw = 0U;
static volatile uint32_t s_portf_dir_hw  = 0U;
static volatile uint32_t s_portf_den_hw  = 0U;
static volatile uint32_t s_porta_data_hw = 0U;
static volatile uint32_t s_timer0_icr_hw = 0U;

#define GPIO_PORTF_DATA_R  (*((volatile uint32_t *)&s_portf_data_hw))
#define GPIO_PORTF_DIR_R   (*((volatile uint32_t *)&s_portf_dir_hw))
#define GPIO_PORTF_DEN_R   (*((volatile uint32_t *)&s_portf_den_hw))
#define GPIO_PORTA_DATA_R  (*((volatile uint32_t *)&s_porta_data_hw))
#define Timer0ICR          (*((volatile uint32_t *)&s_timer0_icr_hw))

/*
 * L4 Lecture Snippet 1: Direct GPIO Port F Pin 2 (PF2) setup.
 *
 * Bit mask 0x04 = 0b0000_0100 targets bit 2 (pin PF2):
 *   - `|=` (read-modify-write OR) sets ONLY bit 2 without disturbing pins PF0/1/3/4.
 *   - DIR = 1 selects output direction.
 *   - DEN = 1 enables the digital I/O buffer on the pin.
 *   - DATA = 1 drives the output voltage HIGH (e.g., turns on an LED).
 */
static void demo_l4_gpio_portf_setup(void) {
    printf("=== 1. L4 Lecture Snippet: GPIO Port F (PF2) Setup ===\n");
    printf("  Before: DIR=0x%02" PRIX32 " DEN=0x%02" PRIX32 " DATA=0x%02" PRIX32 "\n",
           GPIO_PORTF_DIR_R, GPIO_PORTF_DEN_R, GPIO_PORTF_DATA_R);

    GPIO_PORTF_DIR_R  |= 0x04U; /* Set PF2 as output */
    GPIO_PORTF_DEN_R  |= 0x04U; /* Enable PF2 digital function */
    GPIO_PORTF_DATA_R |= 0x04U; /* Set PF2 to high */

    printf("  After:  DIR=0x%02" PRIX32 " DEN=0x%02" PRIX32 " DATA=0x%02" PRIX32
           " (PF2 is %s)\n\n",
           GPIO_PORTF_DIR_R, GPIO_PORTF_DEN_R, GPIO_PORTF_DATA_R,
           ((GPIO_PORTF_DATA_R & 0x04U) != 0U) ? "HIGH" : "LOW");
}

/*
 * L4 Lecture Snippet 2: Timer0 Interrupt Service Routine (ISR).
 *
 * Every time the hardware timer expires, the CPU jumps to this handler:
 *   1. Write 1 to Timer0ICR bit 0 to acknowledge/clear the interrupt flag
 *      (otherwise the CPU would immediately re-enter the ISR forever!).
 *   2. XOR bit 0 (`0x01`) of GPIO_PORTA_DATA_R to toggle pin PA0 (0->1->0->1).
 */
static void Timer0IntHandler(void) {
    Timer0ICR = 0x01U;           /* Clear the timer interrupt */
    GPIO_PORTA_DATA_R ^= 0x01U;  /* Toggle PA0 */
}

/*
 * Extra Demo: Why L4 says C is portable across MCU families (ARM vs ESP32).
 *
 * By passing register pointers (or changing only the #define header per chip),
 * the exact same bit-manipulation logic controls any microcontroller's GPIO
 * without rewriting the application like Assembly would require.
 */
static void portable_toggle_pin(volatile uint32_t *data_reg, uint32_t pin_mask) {
    *data_reg ^= pin_mask;
}

int main(void) {
    demo_l4_gpio_portf_setup();

    printf("=== 2. L4 Lecture Snippet: Timer0IntHandler() Toggling PA0 ===\n");
    for (int tick = 1; tick <= 4; tick++) {
        Timer0IntHandler();
        printf("  Timer IRQ #%d -> Timer0ICR=0x%02" PRIX32 ", PA0=%s (PORTA_DATA=0x%02" PRIX32 ")\n",
               tick, Timer0ICR,
               ((GPIO_PORTA_DATA_R & 0x01U) != 0U) ? "HIGH" : "LOW ",
               GPIO_PORTA_DATA_R);
    }

    printf("\n=== 3. Extra Demo: Portable C Logic Across Different Register Addresses ===\n");
    volatile uint32_t fake_esp32_gpio_out = 0U;
    portable_toggle_pin(&fake_esp32_gpio_out, (1U << 5));
    printf("  Toggled bit 5 on simulated ESP32 GPIO_OUT -> 0x%02" PRIX32 "\n",
           fake_esp32_gpio_out);
    portable_toggle_pin(&fake_esp32_gpio_out, (1U << 5));
    printf("  Toggled bit 5 again                       -> 0x%02" PRIX32 "\n",
           fake_esp32_gpio_out);

    return 0;
}
