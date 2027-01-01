/*
 * L35-L36: Periodic RTOS Tasks (800 ms vs 500 ms), Priority Queues & Priority Inversion
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l35_l36_rtos_tasks_and_priority_scheduler.c -o l35_l36_rtos_tasks_and_priority_scheduler.out
 *
 * Part 1 (L35): Tick-based model of the verbatim FreeRTOS example:
 *   Task1 runs every 800 ms with persistent count
 *   Task2 runs every 500 ms with persistent count
 *   Over 4000 ms, counts hit an exact 8:5 ratio (Task2=8, Task1=5).
 *
 * Part 2 (L36): Multi-level ready priority queues (HIGH -> MED -> LOW -> IDLE)
 *   and a trace showing the classic Mars Pathfinder-style Priority Inversion.
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* ============================================================================
 * PART 1: L35 Periodic Tasks (800 ms vs 500 ms over 4000 ms)
 * ============================================================================ */
typedef struct {
    const char *name;
    uint32_t    period_ms;
    uint32_t    next_wake_ms;
    int         count;
} PeriodicTask;

static void run_l35_periodic_demo(void) {
    PeriodicTask t1 = { "Task 1", 800U, 800U, 0 };
    PeriodicTask t2 = { "Task 2", 500U, 500U, 0 };

    /* 100 ms simulated tick matches exact wake instants cleanly. */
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

    printf("L35 Periodic Demo (4000 ms): %s count=%d, %s count=%d (ratio %d:%d)\n",
           t1.name, t1.count, t2.name, t2.count, t2.count, t1.count);
    assert(t1.count == 5 && t2.count == 8);
}

/* ============================================================================
 * PART 2: L36 Multi-Level Priority Queues + Priority Inversion Trace
 * ============================================================================ */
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

static const char *pick_next_task(SimTask tasks[], size_t n) {
    for (int p = (int)PRIO_HIGH; p >= (int)PRIO_IDLE; p--) {
        for (size_t i = 0; i < n; i++) {
            if (tasks[i].ready && !tasks[i].blocked_on_mutex && (int)tasks[i].prio == p) {
                return tasks[i].name;
            }
        }
    }
    return "NONE";
}

static void run_l36_priority_inversion_demo(void) {
    SimTask tasks[4] = {
        { "Idle", PRIO_IDLE, true,  false },
        { "Low",  PRIO_LOW,  true,  false }, /* acquires shared mutex */
        { "Med",  PRIO_MED,  false, false }, /* CPU-bound unrelated work */
        { "High", PRIO_HIGH, false, false }, /* wants the same mutex */
    };

    printf("\nL36 Priority Inversion trace:\n");
    printf("  t=0: Low holds mutex        -> running: %s\n", pick_next_task(tasks, 4U));

    /* High wakes and blocks waiting for mutex held by Low. */
    tasks[3].ready = true;
    tasks[3].blocked_on_mutex = true;
    /* Med becomes ready and preempts Low (inversion!). */
    tasks[2].ready = true;
    const char *who = pick_next_task(tasks, 4U);
    printf("  t=1: High blocked, Med rdy  -> running: %s  (High is inverted behind Med!)\n", who);
    assert(who == tasks[2].name);

    /* With priority inheritance, Low temporarily runs at High's priority and finishes. */
    tasks[1].prio = PRIO_HIGH;
    who = pick_next_task(tasks, 4U);
    printf("  t=2: Inheritance boosts Low -> running: %s\n", who);
    assert(who == tasks[1].name);

    /* Low releases mutex, drops back to LOW, High runs immediately. */
    tasks[1].prio = PRIO_LOW;
    tasks[3].blocked_on_mutex = false;
    who = pick_next_task(tasks, 4U);
    printf("  t=3: Mutex released         -> running: %s\n", who);
    assert(who == tasks[3].name);
}

int main(void) {
    run_l35_periodic_demo();
    run_l36_priority_inversion_demo();
    return 0;
}
