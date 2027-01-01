/*
 * L29: Modular Home Automation Superloop (No Globals, Pointer Passing)
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l29_modular_home_automation_loop.c -o l29_modular_home_automation_loop.out
 *
 * Adapted into one standalone host-runnable file from the verbatim L29 layout:
 *   main.c / sensors.{h,c} / actuators.{h,c} / communication.{h,c} / utils.{h,c}
 * Preserves the exact SensorData struct, System_Init(), thresholds, and loop order:
 *   read_sensors(&data) -> process_data(&data) -> control_actuators(&data)
 *   -> send_status(&data) -> delay(1000)
 */

#include <assert.h>
#include <stdio.h>

/* Verbatim L29 struct fields. */
typedef struct {
    float temperature;
    float humidity;
    int   toohot;
    int   count;
} SensorData;

/* ---- sensors module ---- */
static const float kTempSamples[4] = { 23.5f, 27.0f, 32.5f, 29.0f };
static const float kHumSamples[4]  = { 45.0f, 28.0f, 25.0f, 52.0f };

static void System_Init(SensorData *data) {
    data->temperature = 0.0f;
    data->humidity    = 0.0f;
    data->toohot      = 0;
    data->count       = 0;
    printf("System_Init(): modules ready\n");
}

static void read_sensors(SensorData *data) {
    int idx = data->count % 4;
    data->temperature = kTempSamples[idx];
    data->humidity    = kHumSamples[idx];
    data->count++;
}

/* ---- processing / utils module ---- */
static void process_data(SensorData *data) {
    /* Verbatim L29 rule: toohot flag triggers strictly above 30 C. */
    data->toohot = (data->temperature > 30.0f) ? 1 : 0;
}

/* ---- actuators module ---- */
static void control_actuators(const SensorData *data, int *fan_on, int *hum_on) {
    /* Verbatim L29 thresholds: fan > 25.0 C, humidifier < 30.0 %. */
    *fan_on = (data->temperature > 25.0f) ? 1 : 0;
    *hum_on = (data->humidity < 30.0f) ? 1 : 0;
}

/* ---- communication module ---- */
static void send_status(const SensorData *data, int fan_on, int hum_on) {
    printf("[cycle %d] temp=%.1f C  hum=%.1f%%  toohot=%d  fan=%s  humidifier=%s\n",
           data->count,
           (double)data->temperature,
           (double)data->humidity,
           data->toohot,
           fan_on ? "ON" : "OFF",
           hum_on ? "ON" : "OFF");
}

static void delay_ms_stub(int ms) {
    (void)ms; /* host simulation advances immediately instead of sleeping 1 s */
}

int main(void) {
    SensorData data;
    int fan_on = 0;
    int hum_on = 0;

    System_Init(&data);

    for (int cycle = 0; cycle < 4; cycle++) {
        read_sensors(&data);
        process_data(&data);
        control_actuators(&data, &fan_on, &hum_on);
        send_status(&data, fan_on, hum_on);
        delay_ms_stub(1000);

        if (cycle == 0) {
            assert(!fan_on && !hum_on && !data.toohot);
        } else if (cycle == 1) {
            assert(fan_on && hum_on && !data.toohot);
        } else if (cycle == 2) {
            assert(fan_on && hum_on && data.toohot);
        } else {
            assert(fan_on && !hum_on && !data.toohot);
        }
    }
    return 0;
}
