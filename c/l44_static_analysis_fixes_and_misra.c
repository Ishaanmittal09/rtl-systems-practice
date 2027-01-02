/*
 * L44: Static Analysis Issue Fixes & MISRA Mandatory Loop-Brace Rule
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l44_static_analysis_fixes_and_misra.c -o l44_static_analysis_fixes_and_misra.out
 *
 * Clean, analyzer-safe C11 counterparts to the bug classes demonstrated in L44:
 *   1. Bounded copy instead of unbounded strcpy(buf[5], "This is too long")
 *   2. Initialized variable before read
 *   3. Paired malloc/free + NULL assignment (prevents leak & use-after-free)
 *   4. NULL pointer guard before dereference
 *   5. Overflow-checked addition before INT_MAX
 *   6. Division-by-zero guard
 *   7. MISRA loop-brace rule: contrasting stray semicolon bug vs compliant braces
 */

#include <assert.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void safe_copy_demo(void) {
    char buffer[5];
    const char *src = "This is too long";
    strncpy(buffer, src, sizeof(buffer) - 1U);
    buffer[sizeof(buffer) - 1U] = '\0';
    assert(strcmp(buffer, "This") == 0);
    printf("  [OK] Bounded copy: \"%s\" (no buffer overflow)\n", buffer);
}

static int initialized_var_example(void) {
    int x = 0; /* initialized before use */
    return x;
}

static void safe_heap_demo(void) {
    int *ptr = (int *)malloc(sizeof(int));
    if (ptr == NULL) {
        return;
    }
    *ptr = 10;
    assert(*ptr == 10);
    free(ptr);
    ptr = NULL; /* prevents accidental use-after-free */
    assert(ptr == NULL);
    printf("  [OK] Paired malloc/free + ptr=NULL (no leak, no use-after-free)\n");
}

static bool safe_write_ptr(int *ptr, int value) {
    if (ptr == NULL) {
        return false;
    }
    *ptr = value;
    return true;
}

static bool safe_add_int(int a, int b, int *out) {
    if ((b > 0 && a > INT_MAX - b) || (b < 0 && a < INT_MIN - b)) {
        return false;
    }
    *out = a + b;
    return true;
}

static bool safe_divide(int num, int den, int *out) {
    if (den == 0) {
        return false;
    }
    *out = num / den;
    return true;
}

/* Contrasts L44's non_compliant_function (for (...); x += i;) vs MISRA braces. */
static int non_compliant_loop_effect(int x) {
    int i;
    for (i = 0; i < 10; i++) {
        /* empty body mirrors stray semicolon: loop exits with i == 10 */
    }
    x += i; /* runs only ONCE with i=10 instead of summing 0..9 */
    return x;
}

static int compliant_function(int x) {
    int i;
    for (i = 0; i < 10; i++) {
        x += i; /* clearly inside braces: adds 0+1+...+9 = 45 */
    }
    return x;
}

int main(void) {
    printf("L44 Static Analysis Safe Patterns:\n");
    safe_copy_demo();
    assert(initialized_var_example() == 0);
    safe_heap_demo();

    int target = 0;
    assert(!safe_write_ptr(NULL, 10));
    assert(safe_write_ptr(&target, 10) && target == 10);

    int sum = 0;
    assert(!safe_add_int(INT_MAX, 1, &sum));
    assert(safe_add_int(40, 2, &sum) && sum == 42);

    int quot = 0;
    assert(!safe_divide(10, 0, &quot));
    assert(safe_divide(10, 2, &quot) && quot == 5);
    printf("  [OK] NULL guard, INT_MAX overflow check, div-by-zero guard passed\n");

    int bad_x  = non_compliant_loop_effect(0);
    int good_x = compliant_function(0);
    printf("  [MISRA] stray semicolon result=%d vs braced loop result=%d\n", bad_x, good_x);
    assert(bad_x == 10 && good_x == 45);
    return 0;
}
