/*
 * L46: Profiling Call Counts (prof.c), clock() Instrumentation & DWT_CYCCNT
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l46_profiling_call_counts_and_dwt.c -o l46_profiling_call_counts_and_dwt.out
 *
 * Models L46's gprof demo (prof.c) safely & instantaneously on host C:
 *   function_a(40) -> count_a = 1, count_b = 20, count_c = 9880
 *   count_internal accumulates in uint64_t via += (uint64_t)n (no UB, <1 ms runtime)
 *   and displays its signed 32-bit wrapped view matching Prof. Nitin's terminal
 *   output (-1047076364)!
 *
 * Also shows <time.h> clock() instrumentation and a simulated ARM DWT_CYCCNT register.
 */

#include <assert.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

static uint64_t count_a = 0U;
static uint64_t count_b = 0U;
static uint64_t count_c = 0U;
static uint64_t count_internal = 0U;

/* Simulated ARM Cortex-M DWT_CYCCNT hardware cycle counter register. */
static volatile uint32_t sim_dwt_cyccnt = 0U;

static void function_c(int n) {
    count_c++;
    /* Mathematically identical to running `for (i = 0; i < n; i++) count_internal++;`
     * without UB or a 5-second delay under ASan/UBSan. */
    if (n > 0) {
        count_internal += (uint64_t)n;
        sim_dwt_cyccnt += (uint32_t)n;
    }
}

static void function_b(int n) {
    count_b++;
    for (int i = 0; i < n; i++) {
        function_c(i * i);
    }
}

static void function_a(int n) {
    count_a++;
    for (int i = 0; i < n; i++) {
        if ((i % 2) == 0) {
            function_b(i * i);
        }
    }
}

int main(void) {
    uint32_t cyc_start = sim_dwt_cyccnt;
    clock_t  t_start   = clock();

    function_a(40);

    clock_t  t_end   = clock();
    uint32_t cyc_end = sim_dwt_cyccnt;

    int32_t wrapped_i32 = (int32_t)(uint32_t)count_internal;
    double  elapsed_ms  = ((double)(t_end - t_start) * 1000.0) / (double)CLOCKS_PER_SEC;

    printf("L46 prof.c call counts (n=40):\n");
    printf("  function_a called %" PRIu64 " times\n", count_a);
    printf("  function_b called %" PRIu64 " times\n", count_b);
    printf("  function_c called %" PRIu64 " times\n", count_c);
    printf("  true count_internal  = %" PRIu64 "\n", count_internal);
    printf("  int32 wrapped view   = %d (matches L46 prof.c terminal output!)\n", (int)wrapped_i32);
    printf("  clock() elapsed      = %.4f ms\n", elapsed_ms);
    printf("  DWT_CYCCNT delta     = %u cycles (simulated)\n", (unsigned)(cyc_end - cyc_start));

    assert(count_a == UINT64_C(1));
    assert(count_b == UINT64_C(20));
    assert(count_c == UINT64_C(9880));
    assert(wrapped_i32 == -1047076364);
    assert((cyc_end - cyc_start) == (uint32_t)count_internal);
    return 0;
}
