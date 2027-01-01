/*
 * L37-L38: Producer-Consumer Queue, Counting Semaphore & Deferred ISR Handling
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l37_l38_rtos_queue_semaphore_and_isr_defer.c -o l37_l38_rtos_queue_semaphore_and_isr_defer.out
 *
 * Models three verbatim FreeRTOS demos from L37 & L38 on host C:
 *   1. L37 Queue back-pressure: xQueueCreate(5, sizeof(int)),
 *      Producer every 1000 ms, Consumer every 1500 ms (gap hits 5 -> blocks)
 *   2. L37 Counting semaphore: xSemaphoreCreateCounting(3, 3) with User1..User4
 *   3. L38 freertos-example-ard deferred ISR:
 *      vSensorTask -> xSensorQueue(5), button vISRHandler -> xProcessingSemaphore
 *      -> vProcessingTask drains queued items
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    int items[5];
    int head;
    int tail;
    int count;
} Queue5;

static void q_init(Queue5 *q) {
    q->head = 0;
    q->tail = 0;
    q->count = 0;
}

static bool q_send(Queue5 *q, int val) {
    if (q->count >= 5) {
        return false; /* full -> portMAX_DELAY caller blocks */
    }
    q->items[q->head] = val;
    q->head = (q->head + 1) % 5;
    q->count++;
    return true;
}

static bool q_recv(Queue5 *q, int *out) {
    if (q->count == 0) {
        return false;
    }
    *out = q->items[q->tail];
    q->tail = (q->tail + 1) % 5;
    q->count--;
    return true;
}

/* L37 Part 1: Producer (1000 ms) vs slower Consumer (1500 ms). */
static void run_l37_queue_demo(void) {
    Queue5 q;
    q_init(&q);

    int produced = 0;
    int consumed = 0;
    int blocked_events = 0;

    for (uint32_t t = 1000U; t <= 16000U; t += 500U) {
        if ((t % 1500U) == 0U) {
            int v = 0;
            if (q_recv(&q, &v)) {
                consumed++;
            }
        }
        if ((t % 1000U) == 0U) {
            if (q_send(&q, produced + 1)) {
                produced++;
            } else {
                blocked_events++; /* back-pressure with portMAX_DELAY */
            }
        }
    }

    printf("L37 Queue(5): produced=%d consumed=%d in_queue=%d backpressure_blocks=%d\n",
           produced, consumed, q.count, blocked_events);
    assert(q.count == 5 && blocked_events > 0);
}

/* L37 Part 2: Counting semaphore (3 max, 3 initial) with 4 users. */
static void run_l37_counting_sem_demo(void) {
    const char *users[4] = { "User1", "User2", "User3", "User4" };
    int sem_count = 3;
    int acquired = 0;
    int blocked = 0;

    printf("\nL37 Counting Semaphore (3/3):\n");
    for (int i = 0; i < 4; i++) {
        if (sem_count > 0) {
            sem_count--;
            acquired++;
            printf("  %s acquired slot (remaining=%d)\n", users[i], sem_count);
        } else {
            blocked++;
            printf("  %s BLOCKED (remaining=%d)\n", users[i], sem_count);
        }
    }
    assert(acquired == 3 && blocked == 1 && sem_count == 0);
}

/* L38: freertos-example-ard deferred ISR handling. */
static void run_l38_deferred_isr_demo(void) {
    Queue5 xSensorQueue;
    q_init(&xSensorQueue);
    int xProcessingSemaphore = 0; /* binary semaphore given from ISR */

    /* vSensorTask pushes 5 readings into xSensorQueue. */
    for (int s = 1; s <= 5; s++) {
        assert(q_send(&xSensorQueue, s * 10));
    }

    /* Button press triggers vISRHandler: minimal work, just give semaphore. */
    xProcessingSemaphore = 1;

    /* Deferred vProcessingTask wakes on semaphore and drains the queue. */
    int drained = 0;
    int last_val = 0;
    printf("\nL38 Deferred ISR (freertos-example-ard):\n");
    if (xProcessingSemaphore > 0) {
        xProcessingSemaphore = 0;
        int val = 0;
        while (q_recv(&xSensorQueue, &val)) {
            printf("  [vProcessingTask] drained sensor=%d\n", val);
            last_val = val;
            drained++;
        }
    }
    assert(drained == 5 && last_val == 50 && xSensorQueue.count == 0);
}

int main(void) {
    run_l37_queue_demo();
    run_l37_counting_sem_demo();
    run_l38_deferred_isr_demo();
    return 0;
}
