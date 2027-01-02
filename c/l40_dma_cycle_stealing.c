/*
 * L40: Cycle-Stealing DMA, Cache Overlap & Double-Buffered Audio Ping-Pong
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l40_dma_cycle_stealing.c -o l40_dma_cycle_stealing.out
 *
 * L40 is conceptual (no code in the lecture video). This host C model covers:
 *   1. CPU (Primary Master) configures DmaRegs slave interface (src, dst, length, start)
 *   2. Bus Arbiter cycle-stealing: cache hits (~1 cycle) keep CPU off external bus
 *      so DMA moves words without blocking the CPU
 *   3. Double-buffering (~100 audio samples per half): DMA fills one buffer while
 *      CPU processes the other, swapping cleanly on each completion IRQ
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    const uint32_t *src;
    uint32_t       *dst;
    size_t          length;
    bool            start;
    bool            irq_done;
} DmaRegs;

static void run_cycle_stealing_demo(void) {
    uint32_t src_buf[16];
    uint32_t dst_buf[16];
    for (size_t i = 0; i < 16U; i++) {
        src_buf[i] = 0x1000U + (uint32_t)i;
        dst_buf[i] = 0U;
    }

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

    while (dma.start) {
        bool cpu_needs_mem_bus = ((total_ticks % 4) == 0);
        if (!cpu_needs_mem_bus) {
            /* CPU hits cache (~1 cycle); DMA steals the free external memory bus. */
            cpu_cache_ticks++;
            dma.dst[dma_idx] = dma.src[dma_idx];
            dma_idx++;
            dma_bus_ticks++;
            if (dma_idx == dma.length) {
                dma.start    = false;
                dma.irq_done = true; /* completion IRQ wakes CPU */
            }
        }
        total_ticks++;
    }

    for (size_t i = 0; i < 16U; i++) {
        assert(dst_buf[i] == src_buf[i]);
    }
    assert(dma.irq_done && dma_bus_ticks == 16);

    printf("Cycle-Stealing DMA (16 words): %d ticks "
           "(dma_cycles=%d, overlapped_cpu_cache_ticks=%d, irq_done=%d)\n",
           total_ticks, dma_bus_ticks, cpu_cache_ticks, (int)dma.irq_done);
}

static void run_double_buffer_audio_demo(void) {
    enum { HALF_SAMPLES = 100 };
    uint16_t audio_buf[2][HALF_SAMPLES];
    uint32_t cpu_sum[2] = { 0U, 0U };

    int dma_bank = 0;
    for (int block = 0; block < 2; block++) {
        /* DMA fills active bank while CPU processes the opposite bank. */
        for (int i = 0; i < HALF_SAMPLES; i++) {
            audio_buf[dma_bank][i] = (uint16_t)(block * 100 + i);
        }
        if (block > 0) {
            int cpu_bank = dma_bank ^ 1;
            for (int i = 0; i < HALF_SAMPLES; i++) {
                cpu_sum[cpu_bank] += audio_buf[cpu_bank][i];
            }
        }
        dma_bank ^= 1; /* swap on DMA completion IRQ */
    }
    /* Drain final filled bank on completion. */
    int last_bank = dma_bank ^ 1;
    for (int i = 0; i < HALF_SAMPLES; i++) {
        cpu_sum[last_bank] += audio_buf[last_bank][i];
    }

    printf("Double-buffered audio (2 x %d samples): bank0_sum=%u bank1_sum=%u\n",
           HALF_SAMPLES, (unsigned)cpu_sum[0], (unsigned)cpu_sum[1]);
    assert(cpu_sum[0] == 4950U && cpu_sum[1] == 14950U);
}

int main(void) {
    run_cycle_stealing_demo();
    run_double_buffer_audio_demo();
    return 0;
}
