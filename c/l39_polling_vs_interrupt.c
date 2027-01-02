/*
 * L39: Polling vs Interrupts, ISR Print Stall & Hybrid Wake-Then-Poll
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l39_polling_vs_interrupt.c -o l39_polling_vs_interrupt.out
 *
 * Models the L39 Wokwi poll-interrupt lesson:
 *   1. Polling with delay(200) misses brief 10 ms button presses at 120/240/360 ms
 *   2. Falling-edge interrupt (attachInterrupt(..., FALLING)) catches all 3/3
 *   3. Printing 20 chars at 9600 bps inside an ISR stalls ~20 ms (~20,000 cycles @ 1 MHz)
 *   4. Hybrid pattern: sleep until periodic timer IRQ (every 100 ms), then poll sensors
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static void run_poll_vs_interrupt(void) {
    const uint32_t press_times[3] = { 120U, 240U, 360U };
    const uint32_t press_width_ms = 10U;

    int poll_caught = 0;
    int irq_caught  = 0;

    for (uint32_t t = 0U; t <= 400U; t += 1U) {
        bool btn_low = false;
        bool falling_edge = false;
        for (int i = 0; i < 3; i++) {
            if (t >= press_times[i] && t < press_times[i] + press_width_ms) {
                btn_low = true;
            }
            if (t == press_times[i]) {
                falling_edge = true;
            }
        }

        if ((t % 200U) == 0U && btn_low) {
            poll_caught++;
        }
        if (falling_edge) {
            irq_caught++;
        }
    }

    uint32_t isr_print_ms = 20U; /* ~20 chars @ 9600 bps (~1 ms/char) */
    uint32_t stalled_cycles_1mhz = isr_print_ms * 1000U;

    printf("Button presses (120/240/360 ms): polling(delay 200ms)=%d/3, interrupt(FALLING)=%d/3\n",
           poll_caught, irq_caught);
    printf("20-char print inside ISR @ 9600 bps: ~%u ms stall (%u cycles @ 1 MHz)\n",
           (unsigned)isr_print_ms, (unsigned)stalled_cycles_1mhz);
    assert(poll_caught == 0 && irq_caught == 3);
}

static void run_hybrid_wake_then_poll(void) {
    /* Wake once every 100 ms over 1000 ms (10 wakeups) instead of busy-polling 1000 times. */
    int busy_polls   = 0;
    int hybrid_polls = 0;
    for (uint32_t t = 0U; t < 1000U; t++) {
        busy_polls++;
        if ((t % 100U) == 0U) {
            hybrid_polls++;
        }
    }
    printf("Hybrid timer-wake + poll (1 s window): %d wakeups vs %d busy polls\n",
           hybrid_polls, busy_polls);
    assert(hybrid_polls == 10 && busy_polls == 1000);
}

int main(void) {
    run_poll_vs_interrupt();
    run_hybrid_wake_then_poll();
    return 0;
}
