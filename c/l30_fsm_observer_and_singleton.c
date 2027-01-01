/*
 * L30: FSM, Observer, Zero-malloc Singleton & Strategy Patterns
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l30_fsm_observer_and_singleton.c -o l30_fsm_observer_and_singleton.out
 *
 * Covers L30 patterns:
 *   1. Verbatim LED FSM (STATE_OFF/ON/BLINKING, EVENT_BUTTON_PRESS/TIMER_TICK)
 *   2. Verbatim Observer callback registry (MAX_OBSERVERS 10)
 *   3. Singleton: L30 showed malloc-based UART_GetInstance(); here we use a
 *      zero-malloc static instance to keep embedded RAM deterministic.
 *   4. Strategy: RC car swapping linear PWM vs PID control based on battery %.
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

/* ============================================================================
 * PART 1: Verbatim L30 LED Finite State Machine
 * ============================================================================ */
typedef enum {
    STATE_OFF,
    STATE_ON,
    STATE_BLINKING
} LedState;

typedef enum {
    EVENT_BUTTON_PRESS,
    EVENT_TIMER_TICK
} LedEvent;

typedef struct {
    LedState current_state;
    int      blink_count;
} LedControl;

static void led_handle_event(LedControl *led, LedEvent event) {
    switch (led->current_state) {
    case STATE_OFF:
        if (event == EVENT_BUTTON_PRESS) {
            led->current_state = STATE_ON;
            led->blink_count   = 0;
        }
        break;
    case STATE_ON:
        if (event == EVENT_BUTTON_PRESS) {
            led->current_state = STATE_BLINKING;
            led->blink_count   = 0;
        }
        break;
    case STATE_BLINKING:
        if (event == EVENT_BUTTON_PRESS) {
            led->current_state = STATE_OFF;
            led->blink_count   = 0;
        } else if (event == EVENT_TIMER_TICK) {
            led->blink_count++;
            if (led->blink_count >= 5) {
                led->current_state = STATE_OFF;
                led->blink_count   = 0;
            }
        }
        break;
    }
}

/* ============================================================================
 * PART 2: Verbatim L30 Observer Pattern
 * ============================================================================ */
typedef void (*ObserverCallback)(int event);
#define MAX_OBSERVERS 10

static ObserverCallback observers[MAX_OBSERVERS];
static int observer_count = 0;

static void register_observer(ObserverCallback cb) {
    if (observer_count < MAX_OBSERVERS) {
        observers[observer_count++] = cb;
    }
}

static void notify_observers(int event) {
    for (int i = 0; i < observer_count; i++) {
        observers[i](event);
    }
}

static int obs_logger_hits = 0;
static int obs_alarm_hits  = 0;

static void logger_observer(int event) {
    obs_logger_hits++;
    printf("  [Observer:Logger] event=%d\n", event);
}

static void alarm_observer(int event) {
    obs_alarm_hits++;
    printf("  [Observer:Alarm]  event=%d\n", event);
}

/* ============================================================================
 * PART 3: Singleton (Zero-malloc Static Variant of L30 UART_GetInstance)
 *
 * L30 used: static UART_Config* uart_instance = NULL; + malloc(sizeof(...)).
 * Returning &static_instance gives identical single-instance semantics with
 * zero heap usage or NULL-check failure paths on bare-metal MCUs.
 * ============================================================================ */
typedef struct {
    uint32_t baud_rate;
    uint8_t  initialized;
} UART_Config;

static UART_Config *UART_GetInstance(void) {
    static UART_Config uart_instance = { .baud_rate = 115200U, .initialized = 1U };
    return &uart_instance;
}

/* ============================================================================
 * PART 4: Strategy Pattern (RC Car Control Mode by Battery Level)
 * ============================================================================ */
typedef int (*DriveStrategy)(int error);

static int strategy_linear_pwm(int error) { return error * 2; }
static int strategy_pid_stub(int error)   { return error * 3 + 5; }

static DriveStrategy select_strategy(int battery_pct) {
    return (battery_pct < 30) ? strategy_linear_pwm : strategy_pid_stub;
}

int main(void) {
    /* 1. FSM */
    LedControl led = { .current_state = STATE_OFF, .blink_count = 0 };
    led_handle_event(&led, EVENT_BUTTON_PRESS);
    assert(led.current_state == STATE_ON);
    led_handle_event(&led, EVENT_BUTTON_PRESS);
    assert(led.current_state == STATE_BLINKING);
    for (int t = 0; t < 4; t++) {
        led_handle_event(&led, EVENT_TIMER_TICK);
        assert(led.current_state == STATE_BLINKING);
    }
    led_handle_event(&led, EVENT_TIMER_TICK); /* 5th tick -> STATE_OFF */
    assert(led.current_state == STATE_OFF);
    printf("FSM: OFF -> ON -> BLINKING -> (5 ticks) -> OFF verified\n");

    /* 2. Observer */
    register_observer(logger_observer);
    register_observer(alarm_observer);
    printf("Observer notify(42):\n");
    notify_observers(42);
    assert(obs_logger_hits == 1 && obs_alarm_hits == 1);

    /* 3. Singleton */
    UART_Config *u1 = UART_GetInstance();
    UART_Config *u2 = UART_GetInstance();
    assert(u1 == u2);
    u1->baud_rate = 9600U;
    assert(u2->baud_rate == 9600U);
    printf("Singleton: u1 == u2 (%p), shared baud=%u\n", (void *)u1, (unsigned)u2->baud_rate);

    /* 4. Strategy */
    DriveStrategy s_full = select_strategy(80);
    DriveStrategy s_low  = select_strategy(20);
    printf("Strategy: battery 80%% -> out=%d, battery 20%% -> out=%d\n",
           s_full(10), s_low(10));
    assert(s_full(10) == 35 && s_low(10) == 20);
    return 0;
}
