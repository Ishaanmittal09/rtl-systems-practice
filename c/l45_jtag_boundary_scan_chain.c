/*
 * L45: JTAG (IEEE 1149.1) 3-Device Daisy Chain & Conditional Breakpoint / Logpoint
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l45_jtag_boundary_scan_chain.c -o l45_jtag_boundary_scan_chain.out
 *
 * Models L45 concepts:
 *   1. JTAG boundary-scan daisy chain: TDI -> Device1 -> Device2 -> Device3 -> TDO
 *      with TCK shift pulses and bypass mode (1-bit pass-through on unselected chips)
 *   2. Conditional breakpoint (halt when i == 101) vs non-halting logpoint
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    const char *name;
    bool        bypass;     /* true: 1-bit bypass reg; false: 4-bit scan chain */
    uint8_t     scan_reg;   /* 4-bit register (LSB shifted out to TDO) */
    uint8_t     bypass_bit;
} JtagDevice;

static uint8_t jtag_tick(JtagDevice devs[3], uint8_t tdi) {
    uint8_t wire = (uint8_t)(tdi & 1U);
    for (int d = 0; d < 3; d++) {
        if (devs[d].bypass) {
            uint8_t tdo = devs[d].bypass_bit;
            devs[d].bypass_bit = wire;
            wire = tdo;
        } else {
            uint8_t tdo = (uint8_t)(devs[d].scan_reg & 1U);
            devs[d].scan_reg = (uint8_t)((devs[d].scan_reg >> 1) | (wire << 3));
            wire = tdo;
        }
    }
    return wire; /* final TDO returning to host */
}

static uint8_t jtag_shift_4bit(JtagDevice devs[3], uint8_t data_in, int total_clks) {
    uint8_t captured = 0U;
    for (int clk = 0; clk < total_clks; clk++) {
        uint8_t tdi = (uint8_t)((data_in >> clk) & 1U);
        uint8_t tdo = jtag_tick(devs, tdi);
        if (clk >= total_clks - 4) {
            int bit_idx = clk - (total_clks - 4);
            captured |= (uint8_t)(tdo << bit_idx);
        }
    }
    return captured;
}

static void run_conditional_bp_and_logpoint(void) {
    int halted_at = -1;
    int log_hits  = 0;

    for (int i = 0; i < 120; i++) {
        /* Logpoint records state every 40 iterations without stopping execution. */
        if ((i % 40) == 0) {
            log_hits++;
        }
        /* Conditional breakpoint triggers only when i > 100 (at i == 101). */
        if (i > 100 && halted_at < 0) {
            halted_at = i;
        }
    }
    printf("Conditional BP halted at i=%d; Logpoint recorded %d samples\n",
           halted_at, log_hits);
    assert(halted_at == 101 && log_hits == 3);
}

int main(void) {
    /* Select Device 2 (4-bit scan reg) while Device 1 & 3 sit in 1-bit bypass. */
    JtagDevice chain[3] = {
        { "Dev1", true,  0x0U, 0U },
        { "Dev2", false, 0xAU, 0U }, /* initial internal state: 0b1010 */
        { "Dev3", true,  0x0U, 0U },
    };

    /* Chain length = 1 (Dev1 bypass) + 4 (Dev2 scan) + 1 (Dev3 bypass) = 6 TCKs.
     * Shift 0x5 (0b0101) in while reading Dev2's original 0xA out on TDO.
     * Because Dev1 adds 1 leading bypass bit, 5 TCKs align Dev2's LSB to TDO after 1 cycle. */
    uint8_t dev2_out = 0U;
    (void)jtag_shift_4bit(chain, 0x0U, 1); /* flush Dev3's initial 0 bypass bit */
    for (int i = 0; i < 4; i++) {
        uint8_t tdo = jtag_tick(chain, (uint8_t)((0x5U >> i) & 1U));
        dev2_out |= (uint8_t)(tdo << i);
    }
    /* One extra TCK finishes shifting bit 3 past Dev1 bypass into Dev2. */
    (void)jtag_tick(chain, 0U);

    printf("JTAG Daisy Chain (Dev1/Dev3 bypass, Dev2 selected):\n");
    printf("  Read Dev2 old reg = 0x%X (expected 0xA), wrote new reg = 0x%X (expected 0x5)\n",
           (unsigned)dev2_out, (unsigned)chain[1].scan_reg);
    assert(dev2_out == 0xAU);
    assert(chain[1].scan_reg == 0x5U);

    run_conditional_bp_and_logpoint();
    return 0;
}
