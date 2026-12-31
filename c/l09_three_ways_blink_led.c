/*
 * L9: Three Ways to Blink an LED (Simulated STM32 NUCLEO-C031C6, D13 = PA5)
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l09_three_ways_blink_led.c -o l09_three_ways_blink_led.out
 *
 * Demonstrates all 3 approaches shown in Wokwi in Lecture 9:
 *   1. Arduino style  (sketch.ino: pinMode / digitalWrite)
 *   2. Bare-metal C   (direct MODER + ODR + atomic BSRR register writes)
 *   3. STM32 HAL      (RCC clock enable, GPIO_InitTypeDef, osSystickHandler)
 */

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

/* ============================================================================
 * Simulated STM32C031C6 Hardware Registers (GPIOA + RCC)
 *
 * Real datasheet/reference manual offsets on STM32C031 GPIOA:
 *   +0x00 MODER  (2 bits per pin: 00=Input, 01=Output, 10=AF, 11=Analog)
 *   +0x14 ODR    (Output Data Register: 1 bit per pin)
 *   +0x18 BSRR   (Bit Set/Reset Register: [15:0]=SET, [31:16]=RESET)
 * ============================================================================ */
typedef struct {
    volatile uint32_t MODER;
    volatile uint32_t ODR;
    volatile uint32_t BSRR;
} SimGpioPort;

typedef struct {
    volatile uint32_t IOPENR;
} SimRcc;

#define RCC_IOPENR_GPIOAEN (1U << 0)
#define LED_PIN_NUM        5U /* D13 on NUCLEO-C031C6 maps to PA5 */

static SimGpioPort s_gpioa = {0U, 0U, 0U};
static SimRcc      s_rcc   = {0U};

/* Models STM32 silicon applying a write to BSRR onto ODR atomically. */
static void hw_apply_bsrr(SimGpioPort *port, uint32_t bsrr_val) {
    uint32_t set_mask   = bsrr_val & 0x0000FFFFU;
    uint32_t reset_mask = (bsrr_val >> 16) & 0x0000FFFFU;
    port->BSRR = bsrr_val;
    port->ODR |= set_mask;
    port->ODR &= ~reset_mask;
}

static void hw_reset(void) {
    s_gpioa.MODER = 0U;
    s_gpioa.ODR   = 0U;
    s_gpioa.BSRR  = 0U;
    s_rcc.IOPENR  = 0U;
}

/* ============================================================================
 * WAY 1: Arduino Style (hides pin mapping, clock gating, and main/while loop)
 * ============================================================================ */
#define LED    LED_PIN_NUM
#define OUTPUT 1U
#define HIGH   1U
#define LOW    0U

static void arduino_pinMode(uint32_t pin, uint32_t mode) {
    s_rcc.IOPENR |= RCC_IOPENR_GPIOAEN;
    uint32_t shift = pin * 2U;
    s_gpioa.MODER = (s_gpioa.MODER & ~(0x03U << shift)) | ((mode & 0x03U) << shift);
}

static void arduino_digitalWrite(uint32_t pin, uint32_t level) {
    if (level == HIGH) {
        hw_apply_bsrr(&s_gpioa, (1U << pin));
    } else {
        hw_apply_bsrr(&s_gpioa, (1U << (pin + 16U)));
    }
}

static void demo_way1_arduino(void) {
    printf("=== Way 1: Arduino Style (sketch.ino wrapper) ===\n");
    hw_reset();
    arduino_pinMode(LED, OUTPUT);
    for (int cycle = 0; cycle < 2; cycle++) {
        arduino_digitalWrite(LED, HIGH);
        printf("  t=%4dms digitalWrite(D13, HIGH) -> ODR=0x%08" PRIX32 " (PA5=%u)\n",
               cycle * 1000, s_gpioa.ODR, (unsigned)((s_gpioa.ODR >> LED) & 1U));
        arduino_digitalWrite(LED, LOW);
        printf("  t=%4dms digitalWrite(D13, LOW)  -> ODR=0x%08" PRIX32 " (PA5=%u)\n",
               cycle * 1000 + 500, s_gpioa.ODR, (unsigned)((s_gpioa.ODR >> LED) & 1U));
    }
    printf("\n");
}

/* ============================================================================
 * WAY 2: Bare-Metal Register Access (verbatim L9 initGPIO + toggle_pin logic)
 * ============================================================================ */
static void bare_initGPIO(void) {
    /* Pin 5 occupies MODER bits [11:10] -> mask 0x00000C00 (0b11 << 10). */
    uint32_t mask = 0x00000C00U;
    uint32_t x = s_gpioa.MODER;
    x = (x & ~mask) | (0x01U << 10); /* MODER = 01 -> general-purpose output */
    s_gpioa.MODER = x;
}

static void bare_toggle_pin(SimGpioPort *gpio, uint16_t pin) {
    /* Read present state from ODR (real offset +0x14). */
    uint32_t x = gpio->ODR;
    uint32_t pin_mask = 1U << pin;
    /* Compute BSRR (real offset +0x18):
     *   - If pin was 1: set RESET bit in upper half (pin + 16)
     *   - If pin was 0: set SET bit in lower half (pin) */
    uint32_t bsrr = ((x & pin_mask) << 16) | ((~x) & pin_mask);
    hw_apply_bsrr(gpio, bsrr);
}

static void demo_way2_bare_metal(void) {
    printf("=== Way 2: Bare-Metal Registers (MODER + ODR + BSRR) ===\n");
    hw_reset();
    bare_initGPIO();
    printf("  After initGPIO(): MODER=0x%08" PRIX32 " (bits [11:10]=%u, output=1)\n",
           s_gpioa.MODER, (unsigned)((s_gpioa.MODER >> 10) & 0x03U));

    for (int step = 1; step <= 4; step++) {
        bare_toggle_pin(&s_gpioa, LED_PIN_NUM);
        printf("  toggle #%d -> BSRR=0x%08" PRIX32 " -> ODR=0x%08" PRIX32 " (PA5=%u)\n",
               step, s_gpioa.BSRR, s_gpioa.ODR, (unsigned)((s_gpioa.ODR >> LED_PIN_NUM) & 1U));
    }
    printf("\n");
}

/* ============================================================================
 * WAY 3: STM32 HAL + SysTick Interrupt (verbatim L9 architecture)
 * ============================================================================ */
#define GPIO_MODE_OUTPUT_PP  0x01U
#define GPIO_NOPULL          0x00U
#define GPIO_SPEED_FREQ_HIGH 0x03U
#define GPIO_PIN_5           (1U << 5)

typedef struct {
    uint32_t Pin;
    uint32_t Mode;
    uint32_t Pull;
    uint32_t Speed;
} GPIO_InitTypeDef;

static uint32_t s_hal_tick_ms = 0U;

static uint32_t HAL_GetTick(void) {
    return s_hal_tick_ms;
}

static void HAL_GPIO_Init(SimGpioPort *port, const GPIO_InitTypeDef *cfg) {
    for (uint32_t pin = 0U; pin < 16U; pin++) {
        if ((cfg->Pin & (1U << pin)) != 0U) {
            uint32_t shift = pin * 2U;
            port->MODER = (port->MODER & ~(0x03U << shift)) | ((cfg->Mode & 0x03U) << shift);
        }
    }
}

static void HAL_GPIO_TogglePin(SimGpioPort *port, uint16_t pin_mask) {
    uint32_t x = port->ODR;
    uint32_t bsrr = ((x & pin_mask) << 16) | ((~x) & pin_mask);
    hw_apply_bsrr(port, bsrr);
}

static void hal_initGPIO(void) {
    GPIO_InitTypeDef GPIO_Config;
    GPIO_Config.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_Config.Pull  = GPIO_NOPULL;
    GPIO_Config.Speed = GPIO_SPEED_FREQ_HIGH;
    GPIO_Config.Pin   = GPIO_PIN_5;

    s_rcc.IOPENR |= RCC_IOPENR_GPIOAEN; /* SET_BIT(RCC->IOPENR, RCC_IOPENR_GPIOAEN) */
    HAL_GPIO_Init(&s_gpioa, &GPIO_Config);
}

static void osSystickHandler(void) {
    /* Runs every 1 ms from hardware SysTick timer -> main while(1) stays empty. */
    if ((HAL_GetTick() % 500U) == 0U) {
        HAL_GPIO_TogglePin(&s_gpioa, (uint16_t)GPIO_PIN_5);
        printf("  SysTick @ %4" PRIu32 "ms -> PA5=%u (ODR=0x%08" PRIX32 ")\n",
               HAL_GetTick(), (unsigned)((s_gpioa.ODR >> LED_PIN_NUM) & 1U), s_gpioa.ODR);
    }
}

static void demo_way3_hal_systick(void) {
    printf("=== Way 3: STM32 HAL + SysTick Interrupt (1500 ms simulated) ===\n");
    hw_reset();
    hal_initGPIO();
    printf("  RCC->IOPENR=0x%08" PRIX32 ", GPIOA->MODER=0x%08" PRIX32 "\n",
           s_rcc.IOPENR, s_gpioa.MODER);

    for (s_hal_tick_ms = 0U; s_hal_tick_ms <= 1500U; s_hal_tick_ms++) {
        osSystickHandler();
    }
}

int main(void) {
    demo_way1_arduino();
    demo_way2_bare_metal();
    demo_way3_hal_systick();
    return 0;
}
