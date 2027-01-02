/*
 * L41: Worked Power Budget & Battery Lifetime Estimator
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l41_power_budget_and_battery_life.c -o l41_power_budget_and_battery_life.out
 *
 * Reproduces the worked power estimation table and battery calculation from L41:
 *   MCU:    active 50 mW,  sleep 1.0 mW, duty 20% -> 10.800 mW
 *   Sensor: active 10 mW,  sleep 0.1 mW, duty  5% ->  0.595 mW
 *   Radio:  active 100 mW, sleep 0.5 mW, duty  2% ->  2.490 mW
 *   Total average = 13.885 mW, peak = 160 mW
 *   Battery: 3.7 V, 400 mAh = 1480 mWh -> ~106.6 hours (~100 h ballpark)
 *
 * Also shows why a single always-on 10 mA status LED (@ 3.3 V = 33 mW)
 * dwarfs the entire rest of the system.
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>

typedef struct {
    const char *name;
    double active_mw;
    double sleep_mw;
    double duty_cycle; /* 0.0 .. 1.0 */
} PowerComponent;

static double avg_power_mw(const PowerComponent *c) {
    return c->active_mw * c->duty_cycle + c->sleep_mw * (1.0 - c->duty_cycle);
}

int main(void) {
    const PowerComponent components[3] = {
        { "MCU",             50.0, 1.0, 0.20 },
        { "Sensor",          10.0, 0.1, 0.05 },
        { "Radio (BLE/WiFi)", 100.0, 0.5, 0.02 },
    };

    double total_avg_mw  = 0.0;
    double total_peak_mw = 0.0;

    printf("Component          Active    Sleep   Duty   Avg (mW)\n");
    for (size_t i = 0; i < 3U; i++) {
        double avg = avg_power_mw(&components[i]);
        total_avg_mw  += avg;
        total_peak_mw += components[i].active_mw;
        printf("%-18s %5.1f mW  %4.1f mW  %3.0f%%  %7.3f mW\n",
               components[i].name,
               components[i].active_mw,
               components[i].sleep_mw,
               components[i].duty_cycle * 100.0,
               avg);
    }

    const double batt_v       = 3.7;
    const double batt_mah     = 400.0;
    const double batt_mwh     = batt_v * batt_mah;
    const double runtime_h    = batt_mwh / total_avg_mw;

    /* Always-on 10 mA status LED on a 3.3 V rail. */
    const double led_mw       = 10.0 * 3.3;
    const double with_led_mw  = total_avg_mw + led_mw;
    const double with_led_h   = batt_mwh / with_led_mw;

    printf("\nPeak power:    %.1f mW\n", total_peak_mw);
    printf("Average power: %.3f mW\n", total_avg_mw);
    printf("Battery:       %.1f V x %.0f mAh = %.0f mWh -> %.1f h\n",
           batt_v, batt_mah, batt_mwh, runtime_h);
    printf("With 10 mA LED always ON (+%.1f mW): %.3f mW -> %.1f h\n",
           led_mw, with_led_mw, with_led_h);

    assert(fabs(total_peak_mw - 160.0) < 1e-6);
    assert(fabs(total_avg_mw - 13.885) < 1e-6);
    assert(fabs(batt_mwh - 1480.0) < 1e-6);
    assert(runtime_h > 106.0 && runtime_h < 107.0);
    assert(with_led_h < runtime_h * 0.35);
    return 0;
}
