/*
 * L37: Producer-Consumer Queue (Back-Pressure) & Counting Semaphore (3/3)
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l37_rtos_queue_and_semaphore.c -o l37_rtos_queue_and_semaphore.out
 *
 * Models the two verbatim FreeRTOS synchronization demos from L37:
 *   1. xQueueCreate(5, sizeof(int)): Producer every 1000 ms vs Consumer every 1500 ms
 *      Once the gap reaches 5 items, portMAX_DELAY blocks the producer (back-pressure).
 *   2. xSemaphoreCreateCounting(3, 3): 4 tasks (User1..User4) contending for 3 slots.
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
        return false; /* full -> caller blocks under portMAX_DELAY */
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

static void run_producer_consumer_queue(void) {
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

    printf("Queue(5) [producer 1000ms, consumer 1500ms]: produced=%d consumed=%d in_queue=%d blocks=%d\n",
           produced, consumed, q.count, blocked_events);
    assert(q.count == 5 && blocked_events > 0);
}

static void run_counting_semaphore(void) {
    const char *users[4] = { "User1", "User2", "User3", "User4" };
    int sem_count = 3; /* xSemaphoreCreateCounting(3, 3) */
    int acquired = 0;
    int blocked = 0;

    printf("\nCounting Semaphore (3/3):\n");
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

int main(void) {
    run_producer_consumer_queue();
    run_counting_semaphore();
    return 0;
}
