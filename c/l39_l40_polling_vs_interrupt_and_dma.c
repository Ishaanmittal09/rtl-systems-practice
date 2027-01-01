/*
 * L39-L40: Polling vs Interrupts, Bad ISR Print Cost & Cycle-Stealing DMA
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l39_l40_polling_vs_interrupt_and_dma.c -o l39_l40_polling_vs_interrupt_and_dma.out
 *
 * Part 1 (L39): Reproduces the Wokwi poll-interrupt lesson:
 *   - Polling with delay(200) misses rapid button presses (120 ms apart)
 *   - Falling-edge interrupt catches all 3 presses
 *   - Printing 20 chars at 9600 bps inside an ISR stalls ~20 ms (~20,000 cycles @ 1 MHz)
 *
 * Part 2 (L40): DMA bus arbiter + cycle-stealing 16-word transfer:
 *   - CPU (Primary Master) configures DmaRegs (start, length, dest, ctrl)
 *   - Cache hits keep CPU off the external memory bus, letting DMA transfer in parallel
 *   - DMA fires completion IRQ when done (never run bulk DMA copy inside an ISR)
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* ============================================================================
 * PART 1: L39 Polling vs Interrupts
 * ============================================================================ */
static void run_l39_poll_vs_interrupt(void) {
    /* Three brief 10 ms button presses at 120 ms, 240 ms, 360 ms. */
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

        /* Polling loop checks only once every 200 ms because of delay(200). */
        if ((t % 200U) == 0U && btn_low) {
            poll_caught++;
        }
        /* Interrupt reacts directly on FALLING edge. */
        if (falling_edge) {
            irq_caught++;
        }
    }

    uint32_t isr_print_ms = 20U; /* ~20 chars @ 9600 bps (~1 ms/char) */
    uint32_t stalled_cycles_1mhz = isr_print_ms * 1000U;

    printf("L39 Button presses (120/240/360 ms): polling(delay 200ms)=%d/3, interrupt(FALLING)=%d/3\n",
           poll_caught, irq_caught);
    printf("L39 20-char print inside ISR @ 9600 bps: ~%u ms stall (%u cycles @ 1 MHz)\n",
           (unsigned)isr_print_ms, (unsigned)stalled_cycles_1mhz);
    assert(poll_caught == 0 && irq_caught == 3);
}

/* ============================================================================
 * PART 2: L40 Cycle-Stealing DMA & Bus Arbiter Simulation
 * ============================================================================ */
typedef struct {
    const uint32_t *src;
    uint32_t       *dst;
    size_t          length;
    bool            start;
    bool            irq_done;
} DmaRegs;

static void run_l40_dma_demo(void) {
    uint32_t src_buf[16];
    uint32_t dst_buf[16];
    for (size_t i = 0; i < 16U; i++) {
        src_buf[i] = 0x1000U + (uint32_t)i;
        dst_buf[i] = 0U;
    }

    /* CPU configures DMA slave registers and starts transfer. */
    DmaRegs dma = {
        .src      = src_buf,
        .dst      = dst_buf,
        .length   = 16U,
        .start    = true,
        .irq_done = false,
    };

    size_t dma_idx = 0U;
    int cpu_cache_ticks = 0;
    int dma_bus_ticks   = 0;
    int total_ticks     = 0;

    /* Cycle-stealing: every tick CPU either hits cache (bus free for DMA!)
     * or accesses main memory (CPU wins arbiter, DMA waits 1 tick). */
    while (dma.start) {
        bool cpu_needs_mem_bus = ((total_ticks % 4) == 0);
        if (cpu_needs_mem_bus) {
            /* CPU holds bus this tick; DMA waits. */
        } else {
            /* CPU executes from cache (~1 cycle) while DMA steals the idle memory bus. */
            cpu_cache_ticks++;
            dma.dst[dma_idx] = dma.src[dma_idx];
            dma_idx++;
            dma_bus_ticks++;
            if (dma_idx == dma.length) {
                dma.start    = false;
                dma.irq_done = true; /* raise DMA completion IRQ */
            }
        }
        total_ticks++;
    }

    for (size_t i = 0; i < 16U; i++) {
        assert(dst_buf[i] == src_buf[i]);
    }
    assert(dma.irq_done && dma_bus_ticks == 16);

    printf("\nL40 Cycle-Stealing DMA (16 words): completed in %d ticks "
           "(dma_cycles=%d, overlapped_cpu_cache_ticks=%d, irq_done=%d)\n",
           total_ticks, dma_bus_ticks, cpu_cache_ticks, (int)dma.irq_done);
}

int main(void) {
    run_l39_poll_vs_interrupt();
    run_l40_dma_demo();
    return 0;
}
