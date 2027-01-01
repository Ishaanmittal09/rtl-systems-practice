/*
 * L34: AVR Bare-Metal UART Driver & Hardware-Independent HAL Wrapper
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l34_avr_uart_driver_and_hal.c -o l34_avr_uart_driver_and_hal.out
 *
 * Preserves the exact AVR register names and setup lines from L34:
 *   UBRR0H = 0; UBRR0L = 8;
 *   UCSR0B = (1 << TXEN0) | (1 << RXEN0);
 *   UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
 *   polling UDRE0 / RXC0 against UDR0
 *
 * Wrapped behind L34's HAL_UART_Init / Transmit / Receive API:
 *   Application -> HAL -> Driver -> Hardware Registers (simulated in RAM)
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Bit positions matching ATmega328P datasheet names used in L34. */
#define TXEN0  3U
#define RXEN0  4U
#define UCSZ00 1U
#define UCSZ01 2U
#define UDRE0  5U
#define RXC0   7U

/* Simulated volatile memory-mapped AVR UART registers. */
static volatile uint8_t UBRR0H = 0U;
static volatile uint8_t UBRR0L = 0U;
static volatile uint8_t UCSR0A = (uint8_t)(1U << UDRE0); /* TX buffer empty at reset */
static volatile uint8_t UCSR0B = 0U;
static volatile uint8_t UCSR0C = 0U;
static volatile uint8_t UDR0   = 0U;

/* Simple loopback wire buffer to verify TX and RX end-to-end on host. */
static uint8_t wire_buf[16];
static size_t  wire_head = 0U;
static size_t  wire_tail = 0U;

/* ---- Driver Layer (verbatim L34 AVR style) ---- */
static void avr_uart_init(void) {
    UBRR0H = 0U;
    UBRR0L = 8U;
    UCSR0B = (uint8_t)((1U << TXEN0) | (1U << RXEN0));
    UCSR0C = (uint8_t)((1U << UCSZ01) | (1U << UCSZ00)); /* 8-bit char size */
}

static void avr_uart_tx_byte(uint8_t b) {
    while ((UCSR0A & (1U << UDRE0)) == 0U) {
        /* wait until transmit buffer empty */
    }
    UDR0 = b;
    /* Simulated wire latch immediately moves UDR0 onto loopback RX queue. */
    wire_buf[wire_head % sizeof(wire_buf)] = UDR0;
    wire_head++;
    UCSR0A |= (uint8_t)(1U << RXC0);
}

static uint8_t avr_uart_rx_byte(void) {
    while ((UCSR0A & (1U << RXC0)) == 0U) {
        /* wait until byte received */
    }
    uint8_t b = wire_buf[wire_tail % sizeof(wire_buf)];
    wire_tail++;
    if (wire_tail == wire_head) {
        UCSR0A &= (uint8_t)~(1U << RXC0);
    }
    UDR0 = b;
    return UDR0;
}

/* ---- HAL Layer (verbatim L34 names) ---- */
static void HAL_UART_Init(void) {
    avr_uart_init();
}

static void HAL_UART_Transmit(const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        avr_uart_tx_byte(data[i]);
    }
}

static void HAL_UART_Receive(uint8_t *out, size_t len) {
    for (size_t i = 0; i < len; i++) {
        out[i] = avr_uart_rx_byte();
    }
}

int main(void) {
    const uint8_t msg[4] = { 'R', 'T', 'O', 'S' };
    uint8_t rx[5] = { 0 };

    HAL_UART_Init();
    assert(UBRR0H == 0U && UBRR0L == 8U);
    assert(UCSR0B == ((1U << TXEN0) | (1U << RXEN0)));
    assert(UCSR0C == ((1U << UCSZ01) | (1U << UCSZ00)));

    HAL_UART_Transmit(msg, 4U);
    HAL_UART_Receive(rx, 4U);
    rx[4] = '\0';

    printf("AVR regs: UBRR0L=%u  UCSR0B=0x%02X  UCSR0C=0x%02X\n",
           (unsigned)UBRR0L, (unsigned)UCSR0B, (unsigned)UCSR0C);
    printf("HAL_UART loopback received: \"%s\"\n", (char *)rx);
    assert(strcmp((char *)rx, "RTOS") == 0);
    return 0;
}
