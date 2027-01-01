/*
 * L31: 4-Tier Layered Lighting Stack & Event-Driven Circular FIFO Queue
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l31_layered_driver_and_event_queue.c -o l31_layered_driver_and_event_queue.out
 *
 * Covers the two verbatim code patterns shown in L31:
 *   1. Layered architecture: HW -> HAL_GPIO_* -> LightDriver_* -> Controller -> App
 *   2. Event-driven architecture: circular FIFO event_queue + EventManager_Run()
 *      dispatching across registered multi-handler slots.
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* ============================================================================
 * PART 1: 4-Tier Layered Architecture (Lighting Stack)
 * ============================================================================ */
/* Tier 0: Hardware pin register stub */
static uint8_t hw_gpio_port = 0U;

/* Tier 1: HAL (verbatim L31 names) */
static void HAL_GPIO_WritePin(uint8_t pin, bool high) {
    if (high) {
        hw_gpio_port |= (uint8_t)(1U << pin);
    } else {
        hw_gpio_port &= (uint8_t)~(1U << pin);
    }
}

static bool HAL_GPIO_ReadPin(uint8_t pin) {
    return ((hw_gpio_port >> pin) & 1U) != 0U;
}

/* Tier 2: Device Driver (verbatim L31 names) */
static uint8_t light_pin_num = 5U;

static void LightDriver_Init(uint8_t pin) {
    light_pin_num = pin;
    HAL_GPIO_WritePin(light_pin_num, false);
}

static void LightDriver_On(void) {
    HAL_GPIO_WritePin(light_pin_num, true);
}

static void LightDriver_Off(void) {
    HAL_GPIO_WritePin(light_pin_num, false);
}

/* Tier 3: Controller */
static void LightController_Toggle(void) {
    if (HAL_GPIO_ReadPin(light_pin_num)) {
        LightDriver_Off();
    } else {
        LightDriver_On();
    }
}

/* ============================================================================
 * PART 2: Event-Driven Circular FIFO Queue (verbatim EventManager_Run pattern)
 * ============================================================================ */
typedef enum {
    EVT_NONE = 0,
    EVT_MOTION,
    EVT_DOOR_OPEN,
    EVT_TYPE_COUNT
} EventType;

typedef struct {
    EventType type;
    int       payload;
} Event;

typedef void (*EventHandler)(const Event *evt);

#define EVENT_QUEUE_CAP 8
#define MAX_HANDLERS    4

typedef struct {
    EventHandler handlers[MAX_HANDLERS];
    int          count;
} HandlerSlot;

static Event       event_queue[EVENT_QUEUE_CAP];
static int         q_head  = 0;
static int         q_tail  = 0;
static int         q_count = 0;
static HandlerSlot event_handlers[EVT_TYPE_COUNT];

static bool EventQueue_Push(Event evt) {
    if (q_count >= EVENT_QUEUE_CAP) {
        return false;
    }
    event_queue[q_head] = evt;
    q_head = (q_head + 1) % EVENT_QUEUE_CAP;
    q_count++;
    return true;
}

static bool EventQueue_Pop(Event *out) {
    if (q_count == 0) {
        return false;
    }
    *out = event_queue[q_tail];
    q_tail = (q_tail + 1) % EVENT_QUEUE_CAP;
    q_count--;
    return true;
}

static void EventManager_Register(EventType type, EventHandler fn) {
    assert(type > EVT_NONE && type < EVT_TYPE_COUNT);
    HandlerSlot *slot = &event_handlers[type];
    if (slot->count < MAX_HANDLERS) {
        slot->handlers[slot->count++] = fn;
    }
}

static int EventManager_Run(void) {
    Event evt;
    int dispatched = 0;
    while (EventQueue_Pop(&evt)) {
        HandlerSlot *slot = &event_handlers[evt.type];
        for (int j = 0; j < slot->count; j++) {
            slot->handlers[j](&evt);
            dispatched++;
        }
    }
    return dispatched;
}

static int motion_light_calls = 0;
static int motion_log_calls   = 0;
static int door_alarm_calls   = 0;

static void on_motion_turn_on_light(const Event *evt) {
    (void)evt;
    LightDriver_On();
    motion_light_calls++;
    printf("  [Handler] Motion -> LightDriver_On() (pin=%d)\n",
           (int)HAL_GPIO_ReadPin(light_pin_num));
}

static void on_motion_log(const Event *evt) {
    motion_log_calls++;
    printf("  [Handler] Motion logged (zone=%d)\n", evt->payload);
}

static void on_door_alarm(const Event *evt) {
    door_alarm_calls++;
    printf("  [Handler] Door open alert (door=%d)\n", evt->payload);
}

int main(void) {
    /* Part 1: Tiered calls only talk to the layer immediately below. */
    LightDriver_Init(5U);
    assert(!HAL_GPIO_ReadPin(5U));
    LightController_Toggle();
    assert(HAL_GPIO_ReadPin(5U));
    LightController_Toggle();
    assert(!HAL_GPIO_ReadPin(5U));
    printf("Layered Lighting Stack: Init -> On -> Off verified via HAL\n");

    /* Part 2: Smart home security style event dispatch. */
    EventManager_Register(EVT_MOTION, on_motion_turn_on_light);
    EventManager_Register(EVT_MOTION, on_motion_log);
    EventManager_Register(EVT_DOOR_OPEN, on_door_alarm);

    assert(EventQueue_Push((Event){ .type = EVT_MOTION,    .payload = 2 }));
    assert(EventQueue_Push((Event){ .type = EVT_DOOR_OPEN, .payload = 1 }));

    printf("EventManager_Run():\n");
    int calls = EventManager_Run();
    assert(calls == 3);
    assert(motion_light_calls == 1 && motion_log_calls == 1 && door_alarm_calls == 1);
    assert(HAL_GPIO_ReadPin(5U));
    return 0;
}
