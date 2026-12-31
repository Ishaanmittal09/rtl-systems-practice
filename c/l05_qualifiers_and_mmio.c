/*
 * L5: Qualifiers (const, static, volatile) & Pointer-Based MMIO Access
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l05_qualifiers_and_mmio.c -o l05_qualifiers_and_mmio.out
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/*
 * L5 Lecture Slide ("Similarities and Differences"):
 *
 * On a real MCU, Prof. Chandrachoodan contrasts desktop C (`fgets(..., stdin)`)
 * with reading a memory-mapped hardware sensor register directly via a pointer:
 *
 *   #define SENSOR_DATA_REGISTER (*(volatile uint8_t *)0x40001000)
 *   uint8_t sensorData = SENSOR_DATA_REGISTER;
 *
 * Here we back SENSOR_DATA_REGISTER with static volatile storage so the exact
 * macro idiom compiles and runs safely on Linux.
 */
static volatile uint8_t s_sensor_hw_reg = 0x3AU; /* simulated sensor byte = 58 */
#define SENSOR_DATA_REGISTER (*(volatile uint8_t *)&s_sensor_hw_reg)

/*
 * `static const` at file scope:
 *   - `const` tells the compiler/linker this table is read-only, so on an MCU
 *     it gets placed in Flash (.rodata) instead of consuming precious SRAM.
 *   - `static` restricts visibility to this .c file (internal linkage), so
 *     another driver file can safely have its own table with the same name.
 */
static const uint32_t BAUD_TABLE_BPS[] = {9600U, 19200U, 38400U, 115200U};

/* File-private module state: persists for program lifetime, hidden from other files. */
static uint32_t s_tx_byte_count = 0U;

/*
 * `static` inside a function:
 *   - Allocated once in static RAM (.bss/.data), NOT on the stack.
 *   - Retains its value across calls while keeping its name private to this function.
 */
static uint32_t next_frame_seq(void) {
    static uint32_t seq = 0U;
    seq++;
    return seq;
}

/*
 * Simulated Memory-Mapped I/O (MMIO) peripheral register block.
 *
 * On a real microcontroller, peripheral registers sit at fixed physical addresses
 * documented in the datasheet, and firmware maps a struct pointer directly onto
 * that address, e.g.:
 *
 *     #define UART0_BASE  0x4000C000UL
 *     #define UART0       ((UartRegs *)UART0_BASE)
 *
 * Every register field MUST be `volatile`:
 *   - Hardware can change STATUS asynchronously (outside CPU instructions).
 *   - Writing CTRL or TX_DATA has physical side effects even if the CPU never
 *     reads that variable back.
 * Without `volatile`, an optimizing compiler (-O2) may cache a register read in
 * a CPU core register and turn a polling loop into an infinite loop, or delete
 * repeated writes to TX_DATA thinking only the last write matters.
 */
typedef struct {
    volatile uint32_t CTRL;    /* bit 0: TX_EN, bit 1: RX_EN */
    volatile uint32_t STATUS;  /* bit 0: TX_READY */
    volatile uint32_t TX_DATA; /* low 8 bits: byte to transmit */
} UartRegs;

#define UART_CTRL_TX_EN    (1U << 0)
#define UART_STATUS_TX_RDY (1U << 0)

/*
 * On Linux we cannot dereference a raw MCU address like 0x4000C000 without
 * triggering a segfault, so we back the register block with normal memory and
 * access it through a fixed pointer (`UartRegs * const`) just like firmware does.
 */
static UartRegs s_hw_uart0_backing = {0U, 0U, 0U};

/*
 * Helper pretending to be the hardware peripheral completing a byte shift-out.
 * After 3 polls, hardware sets the TX_READY bit in STATUS.
 */
static void simulate_hw_tick(UartRegs *hw, uint32_t poll_cycle) {
    if (poll_cycle >= 3U) {
        hw->STATUS |= UART_STATUS_TX_RDY;
    }
}

static void uart_send_byte(UartRegs * const uart, uint8_t byte) {
    /*
     * Pointer qualifier check (read right-to-left around `*`):
     *   - `UartRegs * const uart`       -> fixed pointer (address cannot change),
     *                                      pointing to mutable volatile registers.
     *   - `const volatile uint32_t *st` -> pointer to a READ-ONLY hardware register:
     *                                      CPU cannot write *st (`const`), yet
     *                                      hardware can still update it (`volatile`).
     */
    const volatile uint32_t *status_reg = &uart->STATUS;

    /* Clear TX_READY to model a busy transmitter, then wait for hardware. */
    uart->STATUS &= ~UART_STATUS_TX_RDY;

    uint32_t polls = 0U;
    while ((*status_reg & UART_STATUS_TX_RDY) == 0U) {
        polls++;
        simulate_hw_tick(uart, polls);
    }

    uart->TX_DATA = (uint32_t)byte;
    s_tx_byte_count++;

    printf("  Sent 0x%02" PRIX8 " ('%c') after %" PRIu32 " status polls (total TX = %" PRIu32 ")\n",
           byte, (byte >= 32U && byte <= 126U) ? (char)byte : '.',
           polls, s_tx_byte_count);
}

int main(void) {
    printf("=== 0. L5 Lecture Slide: Reading SENSOR_DATA_REGISTER ===\n");
    uint8_t sensorData = SENSOR_DATA_REGISTER; /* direct MMIO byte read (no OS/stdin) */
    printf("  SENSOR_DATA_REGISTER = 0x%02" PRIX8 " (%" PRIu8 ")\n\n",
           sensorData, sensorData);

    printf("=== 1. const Table (Flash / .rodata Candidate) ===\n");
    size_t count = sizeof(BAUD_TABLE_BPS) / sizeof(BAUD_TABLE_BPS[0]);
    for (size_t i = 0U; i < count; i++) {
        printf("  baud[%zu] = %" PRIu32 " bps\n", i, BAUD_TABLE_BPS[i]);
    }

    printf("\n=== 2. static Local State Across Function Calls ===\n");
    for (int i = 0; i < 3; i++) {
        printf("  frame seq = %" PRIu32 "\n", next_frame_seq());
    }

    printf("\n=== 3. volatile MMIO Pointer Access ===\n");
    UartRegs * const uart0 = &s_hw_uart0_backing;
    uart0->CTRL = UART_CTRL_TX_EN;
    printf("  UART0 base address (simulated) = %p, CTRL = 0x%08" PRIX32 "\n",
           (const void *)uart0, uart0->CTRL);

    uart_send_byte(uart0, (uint8_t)'O');
    uart_send_byte(uart0, (uint8_t)'K');

    return 0;
}
