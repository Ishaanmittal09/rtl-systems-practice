/*
 * L12: UART Asynchronous Framing, Parity Error Detection & _write() Console Hook
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l12_uart_framing_and_console.c -o l12_uart_framing_and_console.out
 *
 * Covers Lecture 12:
 *   - Frame layout: Idle(1) -> Start(0) -> 8 data bits LSB-first -> [Parity] -> Stop(1)
 *   - Exact L12 parity examples: 0xE9 (5 ones -> even parity 1), 0xC9 (4 ones -> even parity 0)
 *   - Parity error & Stop-bit framing error detection
 *   - How C printf() routes characters through low-level _write() to UART
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef enum {
    PARITY_NONE = 0,
    PARITY_EVEN = 1,
    PARITY_ODD  = 2
} UartParity;

typedef struct {
    uint8_t    bits[11]; /* [start, d0..d7, optional parity, stop] */
    size_t     len;
    UartParity parity;
} UartFrame;

static uint8_t count_ones_u8(uint8_t v) {
    uint8_t count = 0U;
    for (int i = 0; i < 8; i++) {
        count = (uint8_t)(count + ((v >> i) & 1U));
    }
    return count;
}

static uint8_t compute_parity_bit(uint8_t data, UartParity mode) {
    uint8_t ones = count_ones_u8(data);
    if (mode == PARITY_EVEN) {
        return (uint8_t)(ones & 1U); /* make total 1s even */
    }
    return (uint8_t)((ones & 1U) ^ 1U); /* make total 1s odd */
}

static UartFrame uart_encode(uint8_t data, UartParity parity) {
    UartFrame f;
    f.parity = parity;
    size_t idx = 0U;

    f.bits[idx++] = 0U; /* Start bit is always LOW */
    for (int b = 0; b < 8; b++) {
        f.bits[idx++] = (uint8_t)((data >> b) & 1U);
    }
    if (parity != PARITY_NONE) {
        f.bits[idx++] = compute_parity_bit(data, parity);
    }
    f.bits[idx++] = 1U; /* Stop bit is always HIGH */
    f.len = idx;
    return f;
}

typedef enum {
    UART_RX_OK = 0,
    UART_RX_START_ERR,
    UART_RX_PARITY_ERR,
    UART_RX_FRAMING_ERR
} UartRxStatus;

static UartRxStatus uart_decode(const UartFrame *f, uint8_t *out_byte) {
    if (f->bits[0] != 0U) {
        return UART_RX_START_ERR;
    }

    uint8_t byte = 0U;
    for (int b = 0; b < 8; b++) {
        byte |= (uint8_t)(f->bits[1 + b] << b);
    }

    size_t idx = 9U;
    if (f->parity != PARITY_NONE) {
        uint8_t rx_p  = f->bits[idx++];
        uint8_t exp_p = compute_parity_bit(byte, f->parity);
        if (rx_p != exp_p) {
            return UART_RX_PARITY_ERR;
        }
    }

    if (f->bits[idx] != 1U) {
        return UART_RX_FRAMING_ERR; /* Stop bit was 0 -> discard byte */
    }

    *out_byte = byte;
    return UART_RX_OK;
}

static const char *rx_status_str(UartRxStatus st) {
    switch (st) {
        case UART_RX_OK:          return "OK";
        case UART_RX_START_ERR:   return "START_ERROR";
        case UART_RX_PARITY_ERR:  return "PARITY_ERROR (discard)";
        case UART_RX_FRAMING_ERR: return "FRAMING_ERROR (stop=0, discard)";
        default:                  return "?";
    }
}

static void print_frame(const UartFrame *f) {
    printf("[S=%u] ", f->bits[0]);
    for (int i = 0; i < 8; i++) {
        putchar(f->bits[1 + i] ? '1' : '0');
    }
    if (f->parity != PARITY_NONE) {
        printf(" [P=%u] [STOP=%u]", f->bits[9], f->bits[10]);
    } else {
        printf(" [STOP=%u]", f->bits[9]);
    }
}

/* Simulated low-level _write() hook: printf() ultimately emits ASCII bytes here. */
static size_t sim_uart_tx_count = 0U;

static int sim_uart_write(const char *buf, size_t len) {
    for (size_t i = 0U; i < len; i++) {
        /* On a real MCU, wait for TXE flag then write UART->TDR = (uint8_t)buf[i]; */
        putchar(buf[i]);
        sim_uart_tx_count++;
    }
    return (int)len;
}

static void uart_print_str(const char *s) {
    size_t len = 0U;
    while (s[len] != '\0') {
        len++;
    }
    (void)sim_uart_write(s, len);
}

static void uart_print_u32(uint32_t val) {
    char tmp[11]; /* max uint32_t has 10 digits */
    size_t n = 0U;
    if (val == 0U) {
        tmp[n++] = '0';
    } else {
        while (val > 0U) {
            tmp[n++] = (char)('0' + (val % 10U));
            val /= 10U;
        }
    }
    char out[11];
    for (size_t i = 0U; i < n; i++) {
        out[i] = tmp[n - 1U - i];
    }
    (void)sim_uart_write(out, n);
}

int main(void) {
    printf("=== 1. L12 UART 8E1 Parity Examples (0xE9 and 0xC9) ===\n");
    const uint8_t samples[] = {0xE9U, 0xC9U}; /* 5 ones vs 4 ones */
    for (size_t i = 0U; i < 2U; i++) {
        UartFrame f = uart_encode(samples[i], PARITY_EVEN);
        uint8_t decoded = 0U;
        UartRxStatus st = uart_decode(&f, &decoded);
        printf("  0x%02" PRIX8 " (ones=%u) -> ", samples[i], count_ones_u8(samples[i]));
        print_frame(&f);
        printf(" -> %s (0x%02" PRIX8 ")\n", rx_status_str(st), decoded);
    }

    printf("\n=== 2. Error Detection: Bit Flip & Framing Error ===\n");
    UartFrame noisy = uart_encode(0xE9U, PARITY_EVEN);
    noisy.bits[3] ^= 1U; /* inject 1-bit noise flip */
    uint8_t dummy = 0U;
    printf("  flipped data bit  -> %s\n", rx_status_str(uart_decode(&noisy, &dummy)));

    UartFrame bad_stop = uart_encode(0x55U, PARITY_NONE);
    bad_stop.bits[9] = 0U; /* corrupt Stop bit */
    printf("  corrupted stop    -> %s\n", rx_status_str(uart_decode(&bad_stop, &dummy)));

    printf("\n=== 3. L12 8N1 @ 9600 Throughput Math ===\n");
    /* 1 start + 8 data + 1 stop = 10 wire bits per 8 payload bits (20% overhead). */
    printf("  Wire bits/byte (8N1) = 10 -> max payload at 9600 bps = %u bytes/s\n",
           9600U / 10U);
    printf("  Wire bits/byte (8E1) = 11 -> max payload at 9600 bps = %u bytes/s\n\n",
           9600U / 11U);

    printf("=== 4. L12 Console Hook (_write sends ASCII bytes over UART) ===\n  ");
    uart_print_str("TEMP=");
    uart_print_u32(27U);
    uart_print_str("C\n");
    printf("  Total ASCII bytes pushed through _write() = %zu\n", sim_uart_tx_count);

    return 0;
}
