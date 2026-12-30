/*
 * L7: Memory Layout, Struct Alignment/Padding, and Static Memory Pool
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l07_memory_layout_and_static_pool.c -o l07_memory_layout_and_static_pool.out
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * PART 1: Where variables live in C memory segments
 *
 *   Flash / ROM (non-volatile):
 *     .text   -> compiled machine instructions (functions)
 *     .rodata -> `const` globals and string literals
 *
 *   SRAM (volatile, tiny on MCUs — often 2 KB to 256 KB):
 *     .data   -> globals/statics initialized to a non-zero value
 *     .bss    -> globals/statics initialized to zero (startup code zeros this)
 *     Stack   -> local variables, return addresses, saved registers (grows down)
 *     Heap    -> dynamic allocation via malloc/free (avoided in hard real-time!)
 * ============================================================================ */

static const uint32_t g_rodata_const = 0xCAFEBABEU; /* .rodata (Flash on MCU) */
static uint32_t       g_data_init    = 42U;         /* .data   (SRAM) */
static uint32_t       g_bss_zero;                   /* .bss    (SRAM, auto-zeroed) */

static void inspect_nested_stack(const void *caller_stack_addr) {
    uint32_t inner_local = 0x99U;
    printf("  stack (caller)  = %p\n", caller_stack_addr);
    printf("  stack (callee)  = %p  (stack grew %s)\n",
           (const void *)&inner_local,
           ((uintptr_t)&inner_local < (uintptr_t)caller_stack_addr) ? "DOWN" : "UP");
}

/* ============================================================================
 * PART 2: Struct Alignment & Padding (Free RAM Optimization)
 *
 * CPUs prefer reading a 4-byte uint32_t at an address divisible by 4, and a
 * 2-byte uint16_t at an address divisible by 2. If you interleave small and
 * large fields, the compiler silently inserts wasted padding bytes!
 *
 * Rule of thumb: order struct members from LARGEST alignment to SMALLEST.
 * ============================================================================ */

typedef struct {
    uint8_t  sensor_id;    /* offset 0, followed by 3 padding bytes! */
    uint32_t timestamp_ms; /* offset 4 (4-byte aligned) */
    uint8_t  flags;        /* offset 8, followed by 1 padding byte! */
    uint16_t raw_adc;      /* offset 10 (2-byte aligned) */
} SensorPacketBad;         /* total = 12 bytes (4 bytes wasted!) */

typedef struct {
    uint32_t timestamp_ms; /* offset 0 */
    uint16_t raw_adc;      /* offset 4 */
    uint8_t  sensor_id;    /* offset 6 */
    uint8_t  flags;        /* offset 7 */
} SensorPacketGood;        /* total = 8 bytes (0 bytes wasted!) */

/* ============================================================================
 * PART 3: Zero-malloc Static Fixed-Block Memory Pool
 *
 * Why firmware avoids malloc()/free():
 *   1. Fragmentation: repeated alloc/free of different sizes leaves Swiss-cheese
 *      holes; after days of uptime, malloc() can fail even with free bytes left.
 *   2. Non-determinism: allocator search time varies unpredictably.
 *   3. Silent OOM: many MCUs have no swap and no OS to kill/restart a process.
 *
 * Fix: pre-allocate a fixed array of equal-sized blocks statically at compile
 * time. Every alloc/free is bounded O(N_BLOCKS) (or O(1) with a free list),
 * fragmentation is IMPOSSIBLE, and RAM usage is known 100% at link time.
 * ============================================================================ */

#define POOL_NUM_BLOCKS  4U
#define POOL_BLOCK_BYTES 32U

typedef struct {
    /* _Alignas(max_align_t) ensures every block can safely hold any C type. */
    _Alignas(max_align_t) uint8_t storage[POOL_NUM_BLOCKS][POOL_BLOCK_BYTES];
    bool in_use[POOL_NUM_BLOCKS];
} StaticBlockPool;

static void pool_init(StaticBlockPool *pool) {
    memset(pool->storage, 0, sizeof(pool->storage));
    for (size_t i = 0U; i < POOL_NUM_BLOCKS; i++) {
        pool->in_use[i] = false;
    }
}

static void *pool_alloc(StaticBlockPool *pool) {
    for (size_t i = 0U; i < POOL_NUM_BLOCKS; i++) {
        if (!pool->in_use[i]) {
            pool->in_use[i] = true;
            return pool->storage[i];
        }
    }
    return NULL; /* Pool exhausted — caller handles cleanly without crashing */
}

static bool pool_free(StaticBlockPool *pool, void *ptr) {
    if (ptr == NULL) {
        return false;
    }

    uintptr_t base = (uintptr_t)&pool->storage[0][0];
    uintptr_t end  = base + sizeof(pool->storage);
    uintptr_t addr = (uintptr_t)ptr;

    /* Reject pointers outside the pool or misaligned to a block boundary. */
    if (addr < base || addr >= end || ((addr - base) % POOL_BLOCK_BYTES) != 0U) {
        return false;
    }

    size_t idx = (size_t)((addr - base) / POOL_BLOCK_BYTES);
    if (!pool->in_use[idx]) {
        return false; /* Catch double-free safely */
    }

    pool->in_use[idx] = false;
    return true;
}

static size_t pool_free_count(const StaticBlockPool *pool) {
    size_t count = 0U;
    for (size_t i = 0U; i < POOL_NUM_BLOCKS; i++) {
        if (!pool->in_use[i]) {
            count++;
        }
    }
    return count;
}

/* Allocated in .bss — zero runtime heap overhead! */
static StaticBlockPool g_packet_pool;

int main(void) {
    printf("=== 1. Memory Segment Addresses ===\n");
    uint32_t stack_local = 7U;
    void    *heap_demo   = malloc(16U); /* strictly for comparing address regions */

    printf("  .rodata (const) = %p  (val = 0x%08" PRIX32 ")\n",
           (const void *)&g_rodata_const, g_rodata_const);
    printf("  .data   (init)  = %p  (val = %" PRIu32 ")\n",
           (const void *)&g_data_init, g_data_init);
    printf("  .bss    (zero)  = %p  (val = %" PRIu32 ")\n",
           (const void *)&g_bss_zero, g_bss_zero);
    printf("  heap    (demo)  = %p\n", heap_demo);
    inspect_nested_stack(&stack_local);

    free(heap_demo);

    printf("\n=== 2. Struct Padding Before vs After Field Reordering ===\n");
    printf("  SensorPacketBad  size = %2zu bytes (offsets: id=%zu, ts=%zu, flags=%zu, adc=%zu)\n",
           sizeof(SensorPacketBad),
           offsetof(SensorPacketBad, sensor_id),
           offsetof(SensorPacketBad, timestamp_ms),
           offsetof(SensorPacketBad, flags),
           offsetof(SensorPacketBad, raw_adc));
    printf("  SensorPacketGood size = %2zu bytes (offsets: ts=%zu, adc=%zu, id=%zu, flags=%zu)\n",
           sizeof(SensorPacketGood),
           offsetof(SensorPacketGood, timestamp_ms),
           offsetof(SensorPacketGood, raw_adc),
           offsetof(SensorPacketGood, sensor_id),
           offsetof(SensorPacketGood, flags));
    printf("  Array of 256 packets: %zu bytes -> %zu bytes (saved %zu bytes of SRAM!)\n",
           256U * sizeof(SensorPacketBad),
           256U * sizeof(SensorPacketGood),
           256U * (sizeof(SensorPacketBad) - sizeof(SensorPacketGood)));

    printf("\n=== 3. Zero-malloc Static Fixed-Block Pool ===\n");
    pool_init(&g_packet_pool);
    printf("  Initial free blocks: %zu/%u\n", pool_free_count(&g_packet_pool), POOL_NUM_BLOCKS);

    void *blocks[POOL_NUM_BLOCKS];
    for (size_t i = 0U; i < POOL_NUM_BLOCKS; i++) {
        blocks[i] = pool_alloc(&g_packet_pool);
        printf("  alloc[%zu] -> %p (free=%zu)\n", i, blocks[i], pool_free_count(&g_packet_pool));
    }

    void *extra = pool_alloc(&g_packet_pool);
    printf("  alloc when full -> %s (graceful NULL, no heap crash)\n",
           (extra == NULL) ? "NULL" : "UNEXPECTED");

    /* Free slot 1 and verify reuse + double-free detection.
     * Note: call pool_free() BEFORE printf() rather than inside printf's
     * argument list because C leaves function-argument evaluation order
     * unspecified — pool_free_count() could otherwise run before pool_free()! */
    bool first_free  = pool_free(&g_packet_pool, blocks[1]);
    printf("  free(blocks[1]) -> %s (free=%zu)\n",
           first_free ? "ok" : "rejected",
           pool_free_count(&g_packet_pool));
    bool second_free = pool_free(&g_packet_pool, blocks[1]);
    printf("  double-free(blocks[1]) -> %s\n",
           second_free ? "BUG" : "safely rejected");

    void *reused = pool_alloc(&g_packet_pool);
    printf("  re-alloc -> %p (same slot as blocks[1]? %s)\n",
           reused, (reused == blocks[1]) ? "YES" : "NO");

    /* Clean up remaining blocks. */
    pool_free(&g_packet_pool, blocks[0]);
    pool_free(&g_packet_pool, reused);
    pool_free(&g_packet_pool, blocks[2]);
    pool_free(&g_packet_pool, blocks[3]);
    printf("  Final free blocks: %zu/%u\n", pool_free_count(&g_packet_pool), POOL_NUM_BLOCKS);

    return 0;
}
