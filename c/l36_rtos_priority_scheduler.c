/*
 * L36: Multi-Level Priority Queues, vTaskDelayUntil & Priority Inversion
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l36_rtos_priority_scheduler.c -o l36_rtos_priority_scheduler.out
 *
 * Models three L36 scheduling concepts on host C:
 *   1. Multi-level ready priority queues (HIGH -> MED -> LOW -> IDLE)
 *   2. vTaskDelay() drift vs vTaskDelayUntil() fixed-period scheduling
 *   3. Classic 1997 Mars Pathfinder Priority Inversion + Priority Inheritance fix
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef enum {
    PRIO_IDLE = 0,
    PRIO_LOW  = 1,
    PRIO_MED  = 2,
    PRIO_HIGH = 3
} Priority;

typedef struct {
    const char *name;
    Priority    prio;
    bool        ready;
    bool        blocked_on_mutex;
} SimTask;

static const char *pick_next_task(const SimTask tasks[], size_t n) {
    for (int p = (int)PRIO_HIGH; p >= (int)PRIO_IDLE; p--) {
        for (size_t i = 0; i < n; i++) {
            if (tasks[i].ready && !tasks[i].blocked_on_mutex && (int)tasks[i].prio == p) {
                return tasks[i].name;
            }
        }
    }
    return "NONE";
}

static void compare_delay_vs_delay_until(void) {
    const uint32_t period_ms = 100U;
    const uint32_t work_ms   = 15U;

    uint32_t t_rel = 0U; /* vTaskDelay(100): sleeps 100 ms AFTER work finishes */
    uint32_t t_abs = 0U; /* vTaskDelayUntil(&last, 100): fixed 100 ms schedule */

    for (int iter = 0; iter < 5; iter++) {
        t_rel += work_ms + period_ms;
        t_abs += period_ms;
    }

    printf("Drift check (5 cycles, period=100 ms, work=15 ms):\n");
    printf("  vTaskDelay()      ends at %u ms (accumulated drift = +%u ms)\n",
           (unsigned)t_rel, (unsigned)(t_rel - t_abs));
    printf("  vTaskDelayUntil() ends at %u ms (zero drift)\n", (unsigned)t_abs);
    assert(t_rel == 575U && t_abs == 500U);
}

static void trace_priority_inversion(void) {
    SimTask tasks[4] = {
        { "Idle", PRIO_IDLE, true,  false },
        { "Low",  PRIO_LOW,  true,  false }, /* acquires shared mutex */
        { "Med",  PRIO_MED,  false, false }, /* CPU-bound unrelated work */
        { "High", PRIO_HIGH, false, false }, /* wants the same mutex */
    };

    printf("\nPriority Inversion trace (Mars Pathfinder pattern):\n");
    printf("  t=0: Low holds mutex        -> running: %s\n", pick_next_task(tasks, 4U));

    /* High wakes and blocks on mutex held by Low; Med preempts Low. */
    tasks[3].ready = true;
    tasks[3].blocked_on_mutex = true;
    tasks[2].ready = true;
    const char *who = pick_next_task(tasks, 4U);
    printf("  t=1: High blocked, Med rdy  -> running: %s  (High inverted behind Med!)\n", who);
    assert(who == tasks[2].name);

    /* Priority inheritance boosts Low temporarily so it finishes and releases mutex. */
    tasks[1].prio = PRIO_HIGH;
    who = pick_next_task(tasks, 4U);
    printf("  t=2: Inheritance boosts Low -> running: %s\n", who);
    assert(who == tasks[1].name);

    tasks[1].prio = PRIO_LOW;
    tasks[3].blocked_on_mutex = false;
    who = pick_next_task(tasks, 4U);
    printf("  t=3: Mutex released         -> running: %s\n", who);
    assert(who == tasks[3].name);
}

int main(void) {
    compare_delay_vs_delay_until();
    trace_priority_inversion();
    return 0;
}
