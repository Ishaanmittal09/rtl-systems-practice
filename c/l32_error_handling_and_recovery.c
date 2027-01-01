/*
 * L32: Return Codes, Module Error Flag, Assertions, Partial Reset & Heisenbug Math
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l32_error_handling_and_recovery.c -o l32_error_handling_and_recovery.out
 *
 * Covers the verbatim L32 mechanisms:
 *   1. Return code: read_sensor_data(int *data)
 *   2. Static error_flag with set_error() / get_error()
 *   3. assert(kelvin >= 0) for catching programmer mistakes in dev builds
 *   4. Fault isolation + partial module reset recovery (graceful degradation)
 *   5. 9600 bps printf Heisenbug timing distortion at 1 MHz vs 48 MHz
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* ---- Verbatim L32 error_flag pattern ---- */
static int error_flag = 0;

static void set_error(int code) {
    error_flag = code;
}

static int get_error(void) {
    return error_flag;
}

/* ---- Verbatim L32 return-code pattern ---- */
static int read_sensor_data(int *data, bool hw_fault) {
    if (data == NULL) {
        set_error(-1);
        return -1;
    }
    if (hw_fault) {
        set_error(-2);
        return -2;
    }
    *data = 26;
    set_error(0);
    return 0;
}

static int kelvin_to_celsius(int kelvin) {
    /* Development-time sanity assertion (like L32 assert(value >= 0)). */
    assert(kelvin >= 0);
    return kelvin - 273;
}

/* ---- Graceful degradation + partial module reset ---- */
typedef struct {
    bool wifi_up;
    bool control_loop_up;
    int  wifi_resets;
} SystemHealth;

static void handle_wifi_fault(SystemHealth *sys) {
    /* Isolate comms failure so control_loop keeps running while Wi-Fi resets. */
    sys->wifi_up = false;
    assert(sys->control_loop_up);
    sys->wifi_resets++;
    sys->wifi_up = true; /* partial module reset restored comms */
}

int main(void) {
    int reading = 0;

    int rc = read_sensor_data(&reading, false);
    assert(rc == 0 && reading == 26 && get_error() == 0);
    printf("read_sensor_data (OK): rc=%d reading=%d error_flag=%d\n",
           rc, reading, get_error());

    rc = read_sensor_data(&reading, true);
    assert(rc == -2 && get_error() == -2);
    printf("read_sensor_data (Fault): rc=%d error_flag=%d\n", rc, get_error());

    int temp_c = kelvin_to_celsius(300);
    assert(temp_c == 27);
    printf("kelvin_to_celsius(300) = %d C\n", temp_c);

    SystemHealth sys = { .wifi_up = true, .control_loop_up = true, .wifi_resets = 0 };
    handle_wifi_fault(&sys);
    assert(sys.wifi_up && sys.control_loop_up && sys.wifi_resets == 1);
    printf("Partial reset: wifi_resets=%d, control_loop stayed alive\n", sys.wifi_resets);

    /* Heisenbug calculation: 9600 bps, 10 bits/char (8N1), 24-byte printf. */
    const uint32_t baud = 9600U;
    const uint32_t bits_per_char = 10U;
    const uint32_t chars = 24U;
    uint32_t tx_ms = (chars * bits_per_char * 1000U) / baud;
    uint32_t cycles_1mhz  = tx_ms * 1000U;
    uint32_t cycles_48mhz = tx_ms * 48000U;
    printf("Heisenbug printf cost (24 bytes @ 9600 bps): ~%u ms (%u cycles @ 1 MHz, %u cycles @ 48 MHz)\n",
           (unsigned)tx_ms, (unsigned)cycles_1mhz, (unsigned)cycles_48mhz);
    assert(tx_ms == 25U);
    return 0;
}
