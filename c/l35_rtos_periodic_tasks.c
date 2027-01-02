/*
 * L35: Periodic RTOS Tasks (800 ms vs 500 ms) & Task Lifecycle State Trace
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l35_rtos_periodic_tasks.c -o l35_rtos_periodic_tasks.out
 *
 * Models the FreeRTOS example shown in L35 on host C:
 *   1. Task1 runs every 800 ms (vTaskDelay(800 / portTICK_PERIOD_MS)) with persistent count
 *   2. Task2 runs every 500 ms (vTaskDelay(500 / portTICK_PERIOD_MS)) with persistent count
 *      Over 4000 ms, their execution counts hit an exact 8:5 ratio (Task2=8, Task1=5).
 *   3. Task state transitions:
 *      Created -> Ready -> Running -> Blocked -> Ready -> Suspended -> Deleted
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    const char *name;
    uint32_t    period_ms;
    uint32_t    next_wake_ms;
    int         count;
} PeriodicTask;

typedef enum {
    TASK_CREATED,
    TASK_READY,
    TASK_RUNNING,
    TASK_BLOCKED,
    TASK_SUSPENDED,
    TASK_DELETED
} TaskState;

static const char *state_name(TaskState s) {
    switch (s) {
    case TASK_CREATED:   return "Created";
    case TASK_READY:     return "Ready";
    case TASK_RUNNING:   return "Running";
    case TASK_BLOCKED:   return "Blocked";
    case TASK_SUSPENDED: return "Suspended";
    case TASK_DELETED:   return "Deleted";
    default:             return "Unknown";
    }
}

static void run_periodic_tasks(void) {
    PeriodicTask t1 = { "Task 1", 800U, 800U, 0 };
    PeriodicTask t2 = { "Task 2", 500U, 500U, 0 };

    /* 100 ms simulated tick matches 500 ms and 800 ms wakes cleanly. */
    for (uint32_t now_ms = 0U; now_ms <= 4000U; now_ms += 100U) {
        if (now_ms == t1.next_wake_ms) {
            t1.count++;
            t1.next_wake_ms += t1.period_ms;
        }
        if (now_ms == t2.next_wake_ms) {
            t2.count++;
            t2.next_wake_ms += t2.period_ms;
        }
    }

    printf("Periodic tasks (4000 ms): %s count=%d, %s count=%d (ratio %d:%d)\n",
           t1.name, t1.count, t2.name, t2.count, t2.count, t1.count);
    assert(t1.count == 5 && t2.count == 8);
}

static void trace_task_lifecycle(void) {
    const TaskState path[] = {
        TASK_CREATED,
        TASK_READY,
        TASK_RUNNING,
        TASK_BLOCKED,   /* vTaskDelay() */
        TASK_READY,     /* delay expired */
        TASK_SUSPENDED, /* vTaskSuspend() */
        TASK_DELETED    /* vTaskDelete() */
    };
    const size_t n = sizeof(path) / sizeof(path[0]);

    printf("Task lifecycle: ");
    for (size_t i = 0; i < n; i++) {
        printf("%s%s", state_name(path[i]), (i + 1U < n) ? " -> " : "\n");
    }
    assert(path[0] == TASK_CREATED && path[n - 1U] == TASK_DELETED);
}

int main(void) {
    run_periodic_tasks();
    trace_task_lifecycle();
    return 0;
}
