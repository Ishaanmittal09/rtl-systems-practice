/*
 * L24: Compiler Optimization (-O0 vs -O3), volatile Loops & Cortex-M4 Cycles
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l24_compiler_opt_and_volatile_loop.c -o l24_compiler_opt_and_volatile_loop.out
 *
 * Includes the verbatim L24 example:
 *   void testfor() { for (int i=0; i<100; i++); }
 *
 * In L24, cross-compiling this for ARM32 showed:
 *   -O0: 17 instructions (push {fp} ... ldr/add/str/cmp/ble ... pop {fp}; bx lr)
 *   -O3:  1 instruction  (bx lr)  -- dead loop completely eliminated!
 *
 * Plus a Cortex-M4 TRM cycle-count estimator using the rules quoted in L24:
 *   MOV / simple ALU = 1 cycle, LDR / STR = 2 cycles, PUSH / POP = N + 1 cycles.
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

/* Verbatim L24 function (with standard C11 prototype (void)). */
static void testfor(void) {
    for (int i = 0; i < 100; i++) {
        /* empty body: zero observable side effects -> removed at -O2/-O3 */
    }
}

/* Making the loop counter volatile forces reads/writes to stay in the binary. */
static uint32_t volatile_busy_loop(uint32_t iterations) {
    volatile uint32_t i = 0U;
    uint32_t touches = 0U;
    while (i < iterations) {
        i = i + 1U;
        touches++;
    }
    return touches;
}

typedef enum {
    OP_MOV_ALU,
    OP_LDR_STR,
    OP_PUSH_POP,
    OP_BRANCH_TAKEN
} ArmOpKind;

typedef struct {
    const char *mnemonic;
    ArmOpKind   kind;
    uint32_t    reg_count; /* used only for PUSH/POP */
    uint32_t    exec_count;
} AsmLine;

static uint32_t estimate_cycles(const AsmLine *prog, size_t n) {
    uint32_t total = 0U;
    for (size_t i = 0; i < n; i++) {
        uint32_t c = 1U;
        switch (prog[i].kind) {
        case OP_MOV_ALU:      c = 1U; break;
        case OP_LDR_STR:      c = 2U; break;
        case OP_PUSH_POP:     c = prog[i].reg_count + 1U; break;
        case OP_BRANCH_TAKEN: c = 2U; break;
        }
        total += c * prog[i].exec_count;
    }
    return total;
}

int main(void) {
    testfor();
    uint32_t count = volatile_busy_loop(100U);
    assert(count == 100U);

    /* Model the ARM32 -O0 disassembly shown in L24 for testfor(100 iterations). */
    const AsmLine o0_prog[] = {
        { "push {fp}",       OP_PUSH_POP,     1U,   1U },
        { "add fp, sp, #0",  OP_MOV_ALU,      0U,   1U },
        { "sub sp, sp, #12", OP_MOV_ALU,      0U,   1U },
        { "mov r3, #0",      OP_MOV_ALU,      0U,   1U },
        { "str r3, [fp,-8]", OP_LDR_STR,      0U,   1U },
        { "b check",         OP_BRANCH_TAKEN, 0U,   1U },
        { "ldr r3, [fp,-8]", OP_LDR_STR,      0U, 100U },
        { "add r3, r3, #1",  OP_MOV_ALU,      0U, 100U },
        { "str r3, [fp,-8]", OP_LDR_STR,      0U, 100U },
        { "ldr r3, [fp,-8]", OP_LDR_STR,      0U, 101U },
        { "cmp r3, #99",     OP_MOV_ALU,      0U, 101U },
        { "ble loop",        OP_BRANCH_TAKEN, 0U, 100U },
        { "nop; nop",        OP_MOV_ALU,      0U,   2U },
        { "add sp, fp, #0",  OP_MOV_ALU,      0U,   1U },
        { "pop {fp}",        OP_PUSH_POP,     1U,   1U },
        { "bx lr",           OP_BRANCH_TAKEN, 0U,   1U },
    };

    const AsmLine o3_prog[] = {
        { "bx lr",           OP_BRANCH_TAKEN, 0U,   1U },
    };

    uint32_t c_o0 = estimate_cycles(o0_prog, sizeof(o0_prog) / sizeof(o0_prog[0]));
    uint32_t c_o3 = estimate_cycles(o3_prog, sizeof(o3_prog) / sizeof(o3_prog[0]));

    printf("testfor() with 100 iterations:\n");
    printf("  -O0 estimated cycles (17 insns, stack-spilled i): %u\n", (unsigned)c_o0);
    printf("  -O3 estimated cycles (1 insn: bx lr):             %u\n", (unsigned)c_o3);
    printf("  volatile_busy_loop(100) preserved iterations:     %u\n", (unsigned)count);
    assert(c_o0 > c_o3 * 100U);
    return 0;
}
