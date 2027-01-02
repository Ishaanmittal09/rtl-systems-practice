/*
 * L49: FMEA Risk Priority Number (RPN), Fail-Safe Policies & Graceful Degradation
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l49_fmea_rpn_and_failsafe_control.c -o l49_fmea_rpn_and_failsafe_control.out
 *
 * L49 is conceptual (no C code in the video). This host model encodes its key concepts:
 *   1. FMEA table: RPN = SEV * OCCUR * DETEC (select highest-priority hazard)
 *   2. Fail-safe design:
 *      - ABS electronic fault -> fall back to mechanical/hydraulic braking
 *      - Power-loss door lock: fail-open (emergency egress) vs fail-closed (vault)
 *   3. Graceful degradation: pacemaker keeps baseline fixed pacing if sensor fails
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>

typedef struct {
    const char *mode;
    int         sev;   /* 1..10 */
    int         occur; /* 1..10 */
    int         detec; /* 1..10 (higher = harder to detect) */
} FmeaEntry;

static int compute_rpn(const FmeaEntry *e) {
    return e->sev * e->occur * e->detec;
}

typedef enum {
    LOCK_CONTEXT_FIRE_EXIT,
    LOCK_CONTEXT_BANK_VAULT
} LockContext;

/* Returns true if lock opens (unlocks) on power failure. */
static bool door_lock_on_power_loss(LockContext ctx) {
    return (ctx == LOCK_CONTEXT_FIRE_EXIT);
}

static const char *abs_brake_mode(bool ecu_healthy) {
    return ecu_healthy ? "ABS_ELECTRONIC" : "HYDRAULIC_FALLBACK";
}

static int pacemaker_target_bpm(bool activity_sensor_ok, int adaptive_bpm) {
    const int BASELINE_SAFE_BPM = 70;
    return activity_sensor_ok ? adaptive_bpm : BASELINE_SAFE_BPM;
}

int main(void) {
    const FmeaEntry table[4] = {
        { "Sensor noise spike",      3, 6, 4 }, /* RPN = 72  */
        { "Brake ECU hang",         10, 2, 3 }, /* RPN = 60  */
        { "Hidden race condition",   9, 3, 8 }, /* RPN = 216 (highest!) */
        { "LED indicator burnout",   2, 4, 2 }, /* RPN = 16  */
    };

    int best_idx = 0;
    int best_rpn = compute_rpn(&table[0]);
    printf("FMEA Risk Priority Numbers (RPN = SEV x OCCUR x DETEC):\n");
    for (int i = 0; i < 4; i++) {
        int rpn = compute_rpn(&table[i]);
        printf("  %-24s  %2d x %d x %d = %3d\n",
               table[i].mode, table[i].sev, table[i].occur, table[i].detec, rpn);
        if (rpn > best_rpn) {
            best_rpn = rpn;
            best_idx = i;
        }
    }
    printf("  -> Highest priority: %s (RPN=%d)\n", table[best_idx].mode, best_rpn);
    assert(best_idx == 2 && best_rpn == 216);

    /* Fail-safe decisions */
    assert(door_lock_on_power_loss(LOCK_CONTEXT_FIRE_EXIT) == true);   /* fail-open */
    assert(door_lock_on_power_loss(LOCK_CONTEXT_BANK_VAULT) == false); /* fail-closed */
    printf("\nFail-safe policies:\n");
    printf("  Fire exit on power loss -> %s\n",
           door_lock_on_power_loss(LOCK_CONTEXT_FIRE_EXIT) ? "FAIL-OPEN" : "FAIL-CLOSED");
    printf("  Bank vault on power loss -> %s\n",
           door_lock_on_power_loss(LOCK_CONTEXT_BANK_VAULT) ? "FAIL-OPEN" : "FAIL-CLOSED");
    printf("  ABS on ECU fault         -> %s\n", abs_brake_mode(false));

    /* Graceful degradation */
    int bpm_normal = pacemaker_target_bpm(true, 110);
    int bpm_degrad = pacemaker_target_bpm(false, 110);
    printf("  Pacemaker BPM (healthy=%d, sensor fault=%d baseline)\n", bpm_normal, bpm_degrad);
    assert(bpm_normal == 110 && bpm_degrad == 70);
    return 0;
}
