/*
 * L10: GPIO Modes, Floating Inputs, Pull Resistors, Bus Contention & Open-Drain
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l10_gpio_modes_and_open_drain.c -o l10_gpio_modes_and_open_drain.out
 *
 * Models the electrical realities behind GPIO registers taught in Lecture 10:
 *   1. Output vs Input bus contention (why pins reset to INPUT at boot).
 *   2. Floating High-Z input vs internal pull-up / pull-down resistor.
 *   3. Multi-device Open-Drain shared bus (pull-up + N devices safely wired together).
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef enum {
    GPIO_INPUT = 0,
    GPIO_OUTPUT,
    GPIO_OPEN_DRAIN
} GpioMode;

typedef enum {
    PULL_NONE = 0,
    PULL_UP,
    PULL_DOWN
} PullConfig;

typedef enum {
    LINE_LOW = 0,
    LINE_HIGH = 1,
    LINE_FLOATING = 2,
    LINE_SHORT_CIRCUIT = 3
} LineState;

static const char *line_name(LineState s) {
    switch (s) {
        case LINE_LOW:           return "LOW (0)";
        case LINE_HIGH:          return "HIGH (1)";
        case LINE_FLOATING:      return "FLOATING (UNKNOWN / High-Z)";
        case LINE_SHORT_CIRCUIT: return "SHORT CIRCUIT (CONTENTION!)";
        default:                 return "?";
    }
}

/* Evaluates a single-pin electrical connection (MCU pin + optional external driver). */
static LineState eval_pin(GpioMode mode, PullConfig pull, int mcu_out,
                          bool ext_driven, int ext_level) {
    bool mcu_drives_high = (mode == GPIO_OUTPUT && mcu_out == 1);
    bool mcu_drives_low  = ((mode == GPIO_OUTPUT || mode == GPIO_OPEN_DRAIN) && mcu_out == 0);
    bool ext_drives_high = (ext_driven && ext_level == 1);
    bool ext_drives_low  = (ext_driven && ext_level == 0);

    /* Direct VDD-to-GND conflict between strong push-pull drivers! */
    if ((mcu_drives_high && ext_drives_low) || (mcu_drives_low && ext_drives_high)) {
        return LINE_SHORT_CIRCUIT;
    }
    if (mcu_drives_high || ext_drives_high) {
        return LINE_HIGH;
    }
    if (mcu_drives_low || ext_drives_low) {
        return LINE_LOW;
    }

    /* Neither side is actively driving -> internal pull resistor decides state. */
    if (pull == PULL_UP) {
        return LINE_HIGH;
    }
    if (pull == PULL_DOWN) {
        return LINE_LOW;
    }
    return LINE_FLOATING;
}

/* Evaluates N open-drain devices sharing one wire with an external pull-up resistor. */
static LineState eval_open_drain_bus(const bool pulling_low[], size_t num_devices) {
    for (size_t i = 0U; i < num_devices; i++) {
        if (pulling_low[i]) {
            /* Any device closing its switch to GND safely pulls the wire LOW. */
            return LINE_LOW;
        }
    }
    /* All switches open -> pull-up resistor cleanly brings bus back to VDD. */
    return LINE_HIGH;
}

int main(void) {
    printf("=== 1. Bus Contention Hazard (Why Pins Reset to INPUT) ===\n");
    LineState boot_safe = eval_pin(GPIO_INPUT, PULL_NONE, 0, true, 0);
    LineState conflict  = eval_pin(GPIO_OUTPUT, PULL_NONE, 1, true, 0);
    printf("  MCU=INPUT,  ext sensor drives LOW  -> %s\n", line_name(boot_safe));
    printf("  MCU=OUTPUT(1), ext sensor drives 0 -> %s\n\n", line_name(conflict));

    printf("=== 2. Floating Input vs Pull-Up / Pull-Down Resistors ===\n");
    printf("  Unconnected, PULL_NONE  -> %s\n", line_name(eval_pin(GPIO_INPUT, PULL_NONE, 0, false, 0)));
    printf("  Unconnected, PULL_DOWN  -> %s\n", line_name(eval_pin(GPIO_INPUT, PULL_DOWN, 0, false, 0)));
    printf("  Push-button (PULL_UP): released -> %s\n",
           line_name(eval_pin(GPIO_INPUT, PULL_UP, 0, false, 0)));
    printf("  Push-button (PULL_UP): pressed  -> %s\n\n",
           line_name(eval_pin(GPIO_INPUT, PULL_UP, 0, true, 0)));

    printf("=== 3. Multi-Device Open-Drain Bus (3 Devices + Pull-Up) ===\n");
    const bool cases[4][3] = {
        {false, false, false}, /* all idle -> HIGH */
        {true,  false, false}, /* dev 0 active -> LOW */
        {false, true,  true }, /* dev 1 & 2 both pull LOW -> still LOW, NO short! */
        {false, false, true }  /* dev 2 active -> LOW */
    };
    for (size_t i = 0U; i < 4U; i++) {
        LineState st = eval_open_drain_bus(cases[i], 3U);
        printf("  dev={%d, %d, %d} pulling LOW -> bus=%s\n",
               cases[i][0] ? 1 : 0, cases[i][1] ? 1 : 0, cases[i][2] ? 1 : 0,
               line_name(st));
    }

    return 0;
}
