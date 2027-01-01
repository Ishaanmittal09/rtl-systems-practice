/*
 * L27: Interrupt Vector Table, Masking, Priority Arbitration & Short UART ISR
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l27_interrupt_vector_table_and_nvic.c -o l27_interrupt_vector_table_and_nvic.out
 *
 * L27 is conceptual (no code in the video). This file models:
 *   1. Function-pointer Vector Table (RESET, NMI, DIV0 exception, TIMER, UART)
 *   2. Masking rule: Reset and NMI cannot be masked off
 *   3. Priority arbitration (lower numeric priority wins when two IRQs are pending)
 *   4. Short UART ISR pushing byte into a ring buffer and setting a flag for main()
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef enum {
    VEC_RESET = 0,
    VEC_NMI   = 1,
    VEC_DIV0  = 2, /* synchronous CPU exception */
    VEC_TIMER = 3, /* maskable peripheral IRQ */
    VEC_UART  = 4, /* maskable peripheral IRQ */
    VEC_COUNT = 5
} VectorId;

typedef void (*IsrHandler)(void);

#define RX_BUF_CAP 8U

static volatile uint8_t  uart_rx_buf[RX_BUF_CAP];
static volatile uint8_t  uart_rx_head = 0U;
static volatile uint8_t  uart_rx_tail = 0U;
static volatile uint8_t  uart_rx_pending_hw_byte = 0U;
static volatile bool     uart_byte_ready_flag = false;
static volatile uint32_t timer_ticks = 0U;
static volatile uint32_t fault_count = 0U;
static volatile uint32_t nmi_count   = 0U;
static volatile uint32_t reset_count = 0U;

static void isr_reset(void) {
    reset_count++;
    printf("  [ISR] RESET handled (non-maskable)\n");
}

static void isr_nmi(void) {
    nmi_count++;
    printf("  [ISR] NMI handled (non-maskable)\n");
}

static void isr_div0(void) {
    fault_count++;
    printf("  [EXC] DIV0 synchronous exception handler invoked\n");
}

static void isr_timer(void) {
    timer_ticks++;
    printf("  [ISR] TIMER tick #%u\n", (unsigned)timer_ticks);
}

/* Keep ISRs short: enqueue byte + set flag, defer parsing to main loop. */
static void isr_uart_rx(void) {
    uint8_t next = (uint8_t)((uart_rx_head + 1U) % RX_BUF_CAP);
    if (next != uart_rx_tail) {
        uart_rx_buf[uart_rx_head] = uart_rx_pending_hw_byte;
        uart_rx_head = next;
        uart_byte_ready_flag = true;
    }
    printf("  [ISR] UART RX buffered 0x%02X ('%c')\n",
           (unsigned)uart_rx_pending_hw_byte, (char)uart_rx_pending_hw_byte);
}

static const IsrHandler vector_table[VEC_COUNT] = {
    [VEC_RESET] = isr_reset,
    [VEC_NMI]   = isr_nmi,
    [VEC_DIV0]  = isr_div0,
    [VEC_TIMER] = isr_timer,
    [VEC_UART]  = isr_uart_rx,
};

typedef struct {
    bool     pending[VEC_COUNT];
    bool     enabled[VEC_COUNT];
    uint8_t  priority[VEC_COUNT]; /* lower number = higher urgency */
    bool     global_irq_enable;
} NvicModel;

static bool nvic_is_nonmaskable(VectorId id) {
    return (id == VEC_RESET) || (id == VEC_NMI) || (id == VEC_DIV0);
}

static void nvic_service_one(NvicModel *nvic) {
    int chosen = -1;
    uint8_t best_prio = 255U;

    for (int i = 0; i < VEC_COUNT; i++) {
        VectorId id = (VectorId)i;
        bool allowed = nvic_is_nonmaskable(id) ||
                       (nvic->global_irq_enable && nvic->enabled[i]);
        if (nvic->pending[i] && allowed && nvic->priority[i] < best_prio) {
            best_prio = nvic->priority[i];
            chosen = i;
        }
    }

    if (chosen >= 0) {
        nvic->pending[chosen] = false;
        vector_table[chosen]();
    }
}

int main(void) {
    NvicModel nvic = {
        .pending           = { false },
        .enabled           = { true, true, true, true, true },
        .priority          = { 0U, 1U, 2U, 5U, 3U }, /* UART(3) preempts TIMER(5) */
        .global_irq_enable = false,                  /* masked initially */
    };

    /* With global IRQs masked, UART & TIMER wait, while NMI fires immediately. */
    nvic.pending[VEC_TIMER] = true;
    nvic.pending[VEC_UART]  = true;
    nvic.pending[VEC_NMI]   = true;
    uart_rx_pending_hw_byte = (uint8_t)'A';

    printf("Dispatch with global IRQs MASKED:\n");
    nvic_service_one(&nvic);
    assert(nmi_count == 1U && timer_ticks == 0U && !uart_byte_ready_flag);

    /* Unmask IRQs -> UART (prio 3) runs before TIMER (prio 5). */
    printf("Dispatch with global IRQs ENABLED:\n");
    nvic.global_irq_enable = true;
    nvic_service_one(&nvic);
    assert(uart_byte_ready_flag && timer_ticks == 0U);
    nvic_service_one(&nvic);
    assert(timer_ticks == 1U);

    /* Main loop drains deferred UART work. */
    if (uart_byte_ready_flag) {
        uint8_t ch = uart_rx_buf[uart_rx_tail];
        uart_rx_tail = (uint8_t)((uart_rx_tail + 1U) % RX_BUF_CAP);
        uart_byte_ready_flag = (uart_rx_head != uart_rx_tail);
        printf("  [MAIN] Deferred processing of UART byte '%c'\n", (char)ch);
        assert(ch == (uint8_t)'A');
    }

    /* Synchronous divide-by-zero exception also routes via vector table. */
    nvic.pending[VEC_DIV0] = true;
    nvic_service_one(&nvic);
    assert(fault_count == 1U);
    return 0;
}
