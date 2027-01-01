/*
 * L25: Simulated STM32C031 Linker Symbols & Reset_Handler Startup Copy
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l25_linker_sections_and_startup_copy.c -o l25_linker_sections_and_startup_copy.out
 *
 * Mirrors the STM32C031 linker script (.ld) shown verbatim in L25:
 *   RAM   (xrw) : ORIGIN = 0x20000000, LENGTH = 12K
 *   FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 32K
 *   _Min_Heap_Size  = 0x200;
 *   _Min_Stack_Size = 0x200;
 *
 * Host C simulates Flash and RAM byte arrays and runs a Reset_Handler() that:
 *   1. Checks static RAM + min heap + min stack fit inside 12 KB
 *   2. Copies .data from Flash (_sidata) to RAM ([_sdata, _edata))
 *   3. Zero-fills .bss in RAM ([_sbss, _ebss))
 *   4. Hands control to app_main()
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define STM32_FLASH_ORIGIN 0x08000000U
#define STM32_FLASH_LEN    (32U * 1024U)
#define STM32_RAM_ORIGIN   0x20000000U
#define STM32_RAM_LEN      (12U * 1024U)
#define MIN_HEAP_SIZE      0x200U
#define MIN_STACK_SIZE     0x200U

typedef struct {
    uint32_t data_lma_offset; /* _sidata offset inside Flash */
    uint32_t data_vma_offset; /* _sdata offset inside RAM */
    uint32_t data_size;       /* _edata - _sdata */
    uint32_t bss_vma_offset;  /* _sbss offset inside RAM */
    uint32_t bss_size;        /* _ebss - _sbss */
    uint32_t text_size;
    uint32_t rodata_size;
} LinkerSymbols;

static uint8_t sim_flash[STM32_FLASH_LEN];
static uint8_t sim_ram[STM32_RAM_LEN];

static bool check_memory_budget(const LinkerSymbols *sym) {
    uint32_t flash_used = sym->text_size + sym->rodata_size + sym->data_size;
    uint32_t ram_used   = sym->data_size + sym->bss_size + MIN_HEAP_SIZE + MIN_STACK_SIZE;

    printf("Memory budget (STM32C031):\n");
    printf("  FLASH: %5u / %u bytes used (text=%u, rodata=%u, .data load=%u)\n",
           (unsigned)flash_used, (unsigned)STM32_FLASH_LEN,
           (unsigned)sym->text_size, (unsigned)sym->rodata_size, (unsigned)sym->data_size);
    printf("  RAM:   %5u / %u bytes used (.data=%u, .bss=%u, min_heap=0x%X, min_stack=0x%X)\n",
           (unsigned)ram_used, (unsigned)STM32_RAM_LEN,
           (unsigned)sym->data_size, (unsigned)sym->bss_size,
           (unsigned)MIN_HEAP_SIZE, (unsigned)MIN_STACK_SIZE);
    printf("  _estack = 0x%08X\n", (unsigned)(STM32_RAM_ORIGIN + STM32_RAM_LEN));

    return (flash_used <= STM32_FLASH_LEN) && (ram_used <= STM32_RAM_LEN);
}

static void app_main(const LinkerSymbols *sym) {
    uint32_t calib = 0U;
    uint32_t counter = 0U;
    memcpy(&calib,   &sim_ram[sym->data_vma_offset], sizeof(calib));
    memcpy(&counter, &sim_ram[sym->bss_vma_offset],  sizeof(counter));

    printf("\napp_main() started:\n");
    printf("  .data[0] @ 0x%08X = 0x%08X (copied from Flash _sidata @ 0x%08X)\n",
           (unsigned)(STM32_RAM_ORIGIN + sym->data_vma_offset), (unsigned)calib,
           (unsigned)(STM32_FLASH_ORIGIN + sym->data_lma_offset));
    printf("  .bss[0]  @ 0x%08X = 0x%08X (zeroed before main)\n",
           (unsigned)(STM32_RAM_ORIGIN + sym->bss_vma_offset), (unsigned)counter);

    assert(calib == 0xCAFEBABEU);
    assert(counter == 0U);
}

static void reset_handler(const LinkerSymbols *sym) {
    /* 1. Copy initialized globals (.data) from Flash LMA to RAM VMA. */
    for (uint32_t i = 0U; i < sym->data_size; i++) {
        sim_ram[sym->data_vma_offset + i] = sim_flash[sym->data_lma_offset + i];
    }
    /* 2. Zero-fill uninitialized globals (.bss). */
    for (uint32_t i = 0U; i < sym->bss_size; i++) {
        sim_ram[sym->bss_vma_offset + i] = 0U;
    }
    /* 3. Enter application. */
    app_main(sym);
}

int main(void) {
    /* Pretend RAM held random garbage across cold boot. */
    memset(sim_ram, 0xAA, sizeof(sim_ram));

    const uint32_t initial_data[2] = { 0xCAFEBABEU, 0x00001234U };
    LinkerSymbols sym = {
        .text_size       = 4096U,
        .rodata_size     = 512U,
        .data_lma_offset = 4608U, /* right after .text + .rodata in Flash */
        .data_vma_offset = 0U,    /* .data starts at 0x20000000 */
        .data_size       = sizeof(initial_data),
        .bss_vma_offset  = sizeof(initial_data),
        .bss_size        = 16U,
    };

    memcpy(&sim_flash[sym.data_lma_offset], initial_data, sizeof(initial_data));

    assert(check_memory_budget(&sym));
    reset_handler(&sym);
    return 0;
}
