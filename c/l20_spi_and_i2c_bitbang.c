/*
 * L20: Bit-Banged SPI (Full-Duplex + Daisy Chain) & I2C (Open-Drain + ACK/NACK)
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l20_spi_and_i2c_bitbang.c -o l20_spi_and_i2c_bitbang.out
 *
 * Covers Lecture 20 concepts in runnable C:
 *   1. SPI 4-wire full-duplex 8-bit shift exchange (SS active-low, SCLK, MOSI, MISO)
 *   2. SPI 3-slave Daisy Chain (common SS; shifts through S1 -> S2 -> S3 -> Master)
 *   3. I2C 2-wire open-drain bus (pull-ups, START/STOP timing rule check,
 *      7-bit address + R/W + ACK/NACK, data byte transfer)
 */

#include <assert.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* ============================================================================
 * PART 1: SPI Full-Duplex Shift Register Exchange (MSB-first, Mode 0 style)
 * ============================================================================ */
static uint8_t spi_transfer_byte(uint8_t master_tx, uint8_t slave_preload,
                                 uint8_t *slave_rx_out) {
    uint8_t master_rx = 0U;
    uint8_t slave_tx  = slave_preload;
    uint8_t slave_rx  = 0U;

    /* SS pulled LOW -> slave active. 8 SCLK pulses shift MOSI & MISO simultaneously! */
    for (int bit = 7; bit >= 0; bit--) {
        uint8_t mosi = (uint8_t)((master_tx >> bit) & 1U);
        uint8_t miso = (uint8_t)((slave_tx  >> 7) & 1U);

        /* Rising edge of SCLK: both sides sample incoming data bit. */
        slave_rx  = (uint8_t)((slave_rx  << 1) | mosi);
        master_rx = (uint8_t)((master_rx << 1) | miso);

        /* Falling edge of SCLK: slave shifts next MISO bit out. */
        slave_tx = (uint8_t)(slave_tx << 1);
    }

    *slave_rx_out = slave_rx;
    return master_rx;
}

/* L20 Daisy Chain: Master MOSI -> Slave1 -> Slave2 -> Slave3 -> Master MISO (common SS). */
static uint8_t spi_daisy_chain_byte(uint8_t master_tx, uint8_t slaves[3]) {
    uint8_t chain_in = master_tx;
    for (int s = 0; s < 3; s++) {
        uint8_t shifted_out = slaves[s];
        slaves[s] = chain_in;
        chain_in  = shifted_out;
    }
    return chain_in; /* byte shifted out of Slave3 back into Master MISO */
}

/* ============================================================================
 * PART 2: I2C Open-Drain Bus & Bit-Bang Timing Rule Checker
 *
 * Protocol invariant verified on every transition:
 *   SDA may ONLY change while SCL is HIGH for START (1->0) and STOP (0->1).
 * ============================================================================ */
typedef struct {
    bool sda;             /* true = HIGH (released to pull-up), false = LOW (pulled down) */
    bool scl;
    bool in_transaction;
    bool protocol_ok;
} I2cBus;

static void i2c_init(I2cBus *bus) {
    /* Mandatory pull-up resistors keep idle SDA and SCL HIGH. */
    bus->sda            = true;
    bus->scl            = true;
    bus->in_transaction = false;
    bus->protocol_ok    = true;
}

static void i2c_set_sda(I2cBus *bus, bool next_sda, bool is_start_or_stop) {
    if (bus->sda != next_sda && bus->scl && !is_start_or_stop) {
        bus->protocol_ok = false; /* Illegal data transition while SCL is HIGH! */
    }
    bus->sda = next_sda;
}

static void i2c_start(I2cBus *bus) {
    i2c_set_sda(bus, true, false);
    bus->scl = true;
    i2c_set_sda(bus, false, true); /* START: SDA falls while SCL is HIGH */
    bus->scl = false;
    bus->in_transaction = true;
}

static void i2c_stop(I2cBus *bus) {
    bus->scl = false;
    i2c_set_sda(bus, false, false);
    bus->scl = true;
    i2c_set_sda(bus, true, true);  /* STOP: SDA rises while SCL is HIGH */
    bus->in_transaction = false;
}

/* Shifts 8 bits out MSB-first; returns true if addressed slave pulls SDA LOW (ACK). */
static bool i2c_write_byte_bitbang(I2cBus *bus, uint8_t byte, bool slave_acks) {
    for (int bit = 7; bit >= 0; bit--) {
        bus->scl = false;
        bool level = ((byte >> bit) & 1U) != 0U;
        i2c_set_sda(bus, level, false); /* change SDA only while SCL is LOW */
        bus->scl = true;                /* receiver samples SDA on SCL HIGH */
        bus->scl = false;
    }

    /* 9th clock pulse: while SCL is LOW, master releases SDA and slave pulls
     * SDA LOW to ACK (or leaves it HIGH to NACK); master then samples on SCL HIGH. */
    bus->scl = false;
    bool ack = slave_acks;
    i2c_set_sda(bus, !ack, false); /* LOW = ACK, HIGH = NACK */
    bus->scl = true;               /* master samples ACK/NACK while SCL is HIGH */
    bool sampled_ack = !bus->sda;
    bus->scl = false;
    return sampled_ack;
}

static void i2c_sim_write_tx(uint8_t target_addr7, uint8_t reg_data, uint8_t known_slave_addr7) {
    I2cBus bus;
    i2c_init(&bus);

    i2c_start(&bus);
    uint8_t addr_rw = (uint8_t)((target_addr7 << 1) | 0U); /* bit 0 = 0 (Write) */
    bool addr_ack = i2c_write_byte_bitbang(&bus, addr_rw, (target_addr7 == known_slave_addr7));

    if (!addr_ack) {
        i2c_stop(&bus);
        printf("  addr=0x%02" PRIX8 " -> NACK (no slave matched), sent STOP | protocol_ok=%s\n",
               target_addr7, bus.protocol_ok ? "YES" : "NO");
        assert(bus.protocol_ok);
        return;
    }

    bool data_ack = i2c_write_byte_bitbang(&bus, reg_data, true);
    i2c_stop(&bus);
    printf("  addr=0x%02" PRIX8 " (ACK) -> data=0x%02" PRIX8 " (%s) -> STOP | protocol_ok=%s\n",
           target_addr7, reg_data, data_ack ? "ACK" : "NACK",
           bus.protocol_ok ? "YES" : "NO");
    assert(bus.protocol_ok);
}

int main(void) {
    printf("=== 1. L20 SPI Full-Duplex 8-bit Exchange (SS LOW, 8 SCLK pulses) ===\n");
    uint8_t slave_rx = 0U;
    uint8_t master_rx = spi_transfer_byte(0xA5U, 0x3CU, &slave_rx);
    printf("  Master TX=0xA5 -> Slave RX=0x%02" PRIX8
           " | Slave TX=0x3C -> Master RX=0x%02" PRIX8 "\n\n",
           slave_rx, master_rx);

    printf("=== 2. L20 SPI 3-Slave Daisy Chain (Common SS) ===\n");
    uint8_t chain[3] = {0x11U, 0x22U, 0x33U}; /* initial contents in S1, S2, S3 */
    const uint8_t cmds[3] = {0xAAU, 0xBBU, 0xCCU};
    for (int step = 0; step < 3; step++) {
        uint8_t ret = spi_daisy_chain_byte(cmds[step], chain);
        printf("  push 0x%02" PRIX8 " -> chain=[0x%02" PRIX8 ", 0x%02" PRIX8 ", 0x%02" PRIX8 "]"
               ", returned to MISO=0x%02" PRIX8 "\n",
               cmds[step], chain[0], chain[1], chain[2], ret);
    }
    printf("\n");

    printf("=== 3. L20 I2C Bit-Bang Write Transaction (Slave @ 0x48) ===\n");
    i2c_sim_write_tx(0x48U, 0x7EU, 0x48U); /* matching slave ACKs address & data */
    i2c_sim_write_tx(0x52U, 0x7EU, 0x48U); /* missing slave NACKs -> master aborts with STOP */

    return 0;
}
