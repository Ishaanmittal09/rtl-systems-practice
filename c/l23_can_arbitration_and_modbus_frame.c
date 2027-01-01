/*
 * L23: CAN 11-bit Priority Arbitration, Fault Confinement & Modbus RTU CRC-16
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l23_can_arbitration_and_modbus_frame.c -o l23_can_arbitration_and_modbus_frame.out
 *
 * L23 is conceptual (no code in the lecture video). This host-side C model makes
 * the two fieldbus protocols concrete:
 *   1. CAN non-destructive bitwise arbitration (lower 11-bit ID wins)
 *   2. CAN TEC fault confinement states (Error Active / Passive / Bus-Off)
 *   3. Modbus RTU frame builder + CRC-16 (poly 0xA001, LSB-first) verification
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* ============================================================================
 * PART 1: CAN Non-Destructive Bitwise Arbitration & Fault Confinement
 *
 * Dominant bit = 0, Recessive bit = 1.
 * Every transmitting node listens while it drives the bus: the first node that
 * tries to send a 1 (recessive) while seeing 0 (dominant) backs off cleanly
 * without corrupting the winning frame.
 * ============================================================================ */
static int can_arbitrate(const uint16_t ids[], const bool active[], size_t count) {
    bool still_in[8];
    assert(count > 0 && count <= 8);

    for (size_t i = 0; i < count; i++) {
        still_in[i] = active[i];
    }

    for (int bit = 10; bit >= 0; bit--) {
        uint16_t bus_bit = 1U; /* idle/recessive unless any node drives 0 */
        for (size_t i = 0; i < count; i++) {
            if (still_in[i] && (((ids[i] >> bit) & 1U) == 0U)) {
                bus_bit = 0U;
            }
        }
        /* Nodes sending recessive (1) when bus is dominant (0) lose arbitration. */
        for (size_t i = 0; i < count; i++) {
            if (still_in[i] && (((ids[i] >> bit) & 1U) != bus_bit)) {
                still_in[i] = false;
            }
        }
    }

    for (size_t i = 0; i < count; i++) {
        if (still_in[i]) {
            return (int)i;
        }
    }
    return -1;
}

typedef enum {
    CAN_ERROR_ACTIVE,
    CAN_ERROR_PASSIVE,
    CAN_BUS_OFF
} CanNodeState;

static CanNodeState can_fault_state(uint16_t tec) {
    if (tec >= 256U) {
        return CAN_BUS_OFF;
    }
    if (tec >= 128U) {
        return CAN_ERROR_PASSIVE;
    }
    return CAN_ERROR_ACTIVE;
}

static const char *can_state_name(CanNodeState s) {
    switch (s) {
    case CAN_ERROR_ACTIVE:  return "Error Active";
    case CAN_ERROR_PASSIVE: return "Error Passive";
    case CAN_BUS_OFF:       return "Bus-Off";
    default:                return "Unknown";
    }
}

/* ============================================================================
 * PART 2: Modbus RTU Frame & CRC-16 (IBM/Modbus reflected poly 0xA001)
 *
 * Frame layout for Function 0x03 (Read Holding Registers):
 *   [SlaveAddr (1..247)] [Func 0x03] [StartHi] [StartLo] [QtyHi] [QtyLo] [CRCLo] [CRCHi]
 * ============================================================================ */
static uint16_t modbus_crc16(const uint8_t *buf, size_t len) {
    uint16_t crc = 0xFFFFU;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)buf[i];
        for (int b = 0; b < 8; b++) {
            if ((crc & 1U) != 0U) {
                crc = (uint16_t)((crc >> 1) ^ 0xA001U);
            } else {
                crc = (uint16_t)(crc >> 1);
            }
        }
    }
    return crc;
}

static size_t modbus_build_read_req(uint8_t out[8], uint8_t slave_addr,
                                    uint16_t start_reg, uint16_t reg_count) {
    assert(slave_addr >= 1U && slave_addr <= 247U);
    out[0] = slave_addr;
    out[1] = 0x03U; /* Read Holding Registers */
    out[2] = (uint8_t)(start_reg >> 8);
    out[3] = (uint8_t)(start_reg & 0xFFU);
    out[4] = (uint8_t)(reg_count >> 8);
    out[5] = (uint8_t)(reg_count & 0xFFU);

    uint16_t crc = modbus_crc16(out, 6U);
    /* Modbus sends CRC low byte first on the wire. */
    out[6] = (uint8_t)(crc & 0xFFU);
    out[7] = (uint8_t)(crc >> 8);
    return 8U;
}

static bool modbus_verify_frame(const uint8_t *frame, size_t total_len) {
    if (total_len < 4U) {
        return false;
    }
    uint16_t calc = modbus_crc16(frame, total_len - 2U);
    uint16_t recv = (uint16_t)((uint16_t)frame[total_len - 2U] |
                               ((uint16_t)frame[total_len - 1U] << 8));
    return calc == recv;
}

int main(void) {
    /* Part 1: Brake message (0x100) beats Telemetry (0x300) and Diagnostics (0x501). */
    const uint16_t ids[3]    = { 0x300U, 0x100U, 0x501U };
    const bool     active[3] = { true, true, true };
    int winner = can_arbitrate(ids, active, 3U);
    assert(winner == 1);
    printf("CAN arbitration winner: node %d (ID 0x%03X beats 0x300 & 0x501)\n",
           winner, (unsigned)ids[winner]);

    const uint16_t tec_samples[] = { 0U, 96U, 128U, 200U, 256U };
    printf("CAN fault confinement:\n");
    for (size_t i = 0; i < sizeof(tec_samples) / sizeof(tec_samples[0]); i++) {
        printf("  TEC = %3u -> %s\n", (unsigned)tec_samples[i],
               can_state_name(can_fault_state(tec_samples[i])));
    }
    assert(can_fault_state(96U) == CAN_ERROR_ACTIVE);
    assert(can_fault_state(128U) == CAN_ERROR_PASSIVE);
    assert(can_fault_state(256U) == CAN_BUS_OFF);

    /* Part 2: Build a Modbus RTU frame for slave 17, read 2 regs from 0x0010. */
    uint8_t frame[8];
    size_t len = modbus_build_read_req(frame, 17U, 0x0010U, 2U);
    assert(modbus_verify_frame(frame, len));

    printf("\nModbus RTU Read Req (slave 17, reg 0x0010, qty 2): ");
    for (size_t i = 0; i < len; i++) {
        printf("%02X ", (unsigned)frame[i]);
    }
    printf("(CRC valid)\n");

    /* Flip one bit in transit -> CRC check catches corruption immediately. */
    frame[3] ^= 0x01U;
    assert(!modbus_verify_frame(frame, len));
    printf("Modbus RTU with 1-bit flip -> CRC rejected as expected\n");
    return 0;
}
