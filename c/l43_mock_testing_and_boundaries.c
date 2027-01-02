/*
 * L43: Mock Functions via Function Pointers & Boundary Overflow Tests
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l43_mock_testing_and_boundaries.c -o l43_mock_testing_and_boundaries.out
 *
 * Reproduces the verbatim L43 mocking pattern:
 *   real:  hw_read_temperature() / hw_set_alarm()
 *   mock:  mock_read_temperature() / mock_set_alarm()
 *   swapped via function pointers read_temperature & set_alarm so unit tests
 *   verify control logic without touching physical sensors or actuators.
 *
 * Plus an integer squaring boundary test (L43: don't only test 1, 2, 3, 4, 5).
 */

#include <assert.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>

/* ---- Real hardware implementations (verbatim behavior from L43) ---- */
static int hw_read_temperature(void) {
    return 25;
}

static void hw_set_alarm(int state) {
    (void)state; /* avoid unused parameter warning */
}

/* Swappable function pointers (default to real hardware). */
static int  (*read_temperature)(void) = hw_read_temperature;
static void (*set_alarm)(int state)   = hw_set_alarm;

/* ---- Function under test ---- */
static void check_temperature_alarm(int threshold_c) {
    int temp = read_temperature();
    if (temp > threshold_c) {
        set_alarm(1);
    } else {
        set_alarm(0);
    }
}

/* ---- Verbatim L43 mock state & mock functions ---- */
static int mock_temperature = 0;
static int mock_alarm_state = -1;

static int mock_read_temperature(void) {
    return mock_temperature;
}

static void mock_set_alarm(int state) {
    mock_alarm_state = state;
}

static void test_temperature_below_threshold(void) {
    mock_temperature = 24;
    mock_alarm_state = -1;
    check_temperature_alarm(30);
    assert(mock_alarm_state == 0);
    printf("  [PASS] test_temperature_below_threshold (temp=%d, alarm=%d)\n",
           mock_temperature, mock_alarm_state);
}

static void test_temperature_above_threshold(void) {
    mock_temperature = 35;
    mock_alarm_state = -1;
    check_temperature_alarm(30);
    assert(mock_alarm_state == 1);
    printf("  [PASS] test_temperature_above_threshold (temp=%d, alarm=%d)\n",
           mock_temperature, mock_alarm_state);
}

/* Boundary test: check squaring safely detects overflow before multiplying. */
static bool safe_square_int(int x, int *out) {
    if (x == INT_MIN) {
        return false;
    }
    int mag = (x < 0) ? -x : x;
    if (mag > 0 && mag > (INT_MAX / mag)) {
        return false; /* would overflow 32-bit signed int */
    }
    *out = mag * mag;
    return true;
}

int main(void) {
    /* Replace real functions with mocks via function pointers. */
    read_temperature = mock_read_temperature;
    set_alarm = mock_set_alarm;

    printf("L43 Unit Tests (mocked sensor & alarm):\n");
    test_temperature_below_threshold();
    test_temperature_above_threshold();

    /* Boundary & overflow checks for squaring function. */
    int sq = 0;
    assert(safe_square_int(0, &sq) && sq == 0);
    assert(safe_square_int(46340, &sq) && sq == 2147395600);
    assert(!safe_square_int(46341, &sq)); /* 46341^2 > INT_MAX (2147483647) */
    assert(!safe_square_int(INT_MIN, &sq));
    printf("  [PASS] safe_square_int boundary checks (46340 OK, 46341 & INT_MIN rejected)\n");
    return 0;
}
