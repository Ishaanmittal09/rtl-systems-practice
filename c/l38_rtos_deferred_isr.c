/*
 * L38: Deferred ISR Handling (Semaphore + Queue & Direct Task Notification)
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l38_rtos_deferred_isr.c -o l38_rtos_deferred_isr.out
 *
 * Models the deferred interrupt patterns from L38 on host C:
 *   1. freertos-example-ard: vSensorTask -> xSensorQueue(5),
 *      button vISRHandler -> xSemaphoreGiveFromISR(xProcessingSemaphore)
 *      -> vProcessingTask wakes and drains all 5 queued readings
 *   2. Direct task notification (lowest overhead):
 *      vTaskNotifyGiveFromISR() / ulTaskNotifyTake()
 */

#include <assert.h>
#include <stdbool.h>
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
        return false;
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

static void run_semaphore_deferred_isr(void) {
    Queue5 xSensorQueue;
    q_init(&xSensorQueue);
    int xProcessingSemaphore = 0;

    /* vSensorTask queues 5 samples before the button interrupt arrives. */
    for (int s = 1; s <= 5; s++) {
        assert(q_send(&xSensorQueue, s * 10));
    }

    /* vISRHandler: minimal work, just signal the deferred task. */
    xProcessingSemaphore = 1;

    int drained = 0;
    int last_val = 0;
    printf("Deferred ISR via binary semaphore (freertos-example-ard):\n");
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

static void run_direct_task_notify(void) {
    /* Each task owns one lightweight notification counter (no separate semaphore object). */
    int task_notify_value = 0;

    /* Three rapid ISR events call vTaskNotifyGiveFromISR(). */
    task_notify_value++;
    task_notify_value++;
    task_notify_value++;

    /* Handler task wakes and takes pending count via ulTaskNotifyTake(pdTRUE, ...). */
    int taken = task_notify_value;
    task_notify_value = 0;

    printf("\nDirect task notification: ISR posted 3 events -> task took %d (remaining=%d)\n",
           taken, task_notify_value);
    assert(taken == 3 && task_notify_value == 0);
}

int main(void) {
    run_semaphore_deferred_isr();
    run_direct_task_notify();
    return 0;
}
