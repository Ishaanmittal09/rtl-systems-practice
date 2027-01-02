/*
 * L42: Algorithm Comparison (sort-compare.c) & Loop Unrolling
 *
 * Playlist: IIT Madras BS Electronic Systems - Embedded C Programming (CS2101)
 * Compile:  gcc -std=c11 -Wall -Wextra -Werror l42_sort_benchmark_and_unrolling.c -o l42_sort_benchmark_and_unrolling.out
 *
 * Preserves the verbatim sorting routines from L42's sort-compare.c:
 *   bubbleSort, insertionSort, hybridSort (INSERTION_SORT_THRESHOLD = 10 + qsort),
 *   copyArray, and measureExecutionTime.
 * Uses a deterministic seed and sizes { 10, 100, 1000 } so ASan/UBSan runs fast.
 * (Lecture terminal times at n=10000: Bubble 0.3001s, Insertion 0.0806s, Hybrid 0.0013s.)
 *
 * Also checks L42's verbatim loop unrolling transformation (i += 4).
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void bubbleSort(int arr[], int n) {
    for (int i = 0; i < n - 1; i++) {
        int swapped = 0;
        for (int j = 0; j < n - i - 1; j++) {
            if (arr[j] > arr[j + 1]) {
                int temp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = temp;
                swapped = 1;
            }
        }
        if (swapped == 0) {
            break;
        }
    }
}

static void insertionSort(int arr[], int n) {
    for (int i = 1; i < n; i++) {
        int key = arr[i];
        int j = i - 1;
        while (j >= 0 && arr[j] > key) {
            arr[j + 1] = arr[j];
            j = j - 1;
        }
        arr[j + 1] = key;
    }
}

static int compare(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;
    return (x > y) - (x < y); /* overflow-safe comparator */
}

static void hybridSort(int arr[], int n) {
    const int INSERTION_SORT_THRESHOLD = 10;
    if (n <= INSERTION_SORT_THRESHOLD) {
        insertionSort(arr, n);
    } else {
        qsort(arr, (size_t)n, sizeof(int), compare);
    }
}

static void copyArray(const int src[], int dest[], int n) {
    for (int i = 0; i < n; i++) {
        dest[i] = src[i];
    }
}

static double measureExecutionTime(void (*sortFunction)(int[], int), int arr[], int n) {
    clock_t start = clock();
    sortFunction(arr, n);
    clock_t end = clock();
    return ((double)(end - start)) / (double)CLOCKS_PER_SEC;
}

static void assert_sorted_equal(const int a[], const int b[], int n) {
    for (int i = 0; i < n; i++) {
        assert(a[i] == b[i]);
        if (i > 0) {
            assert(a[i - 1] <= a[i]);
        }
    }
}

/* Verbatim L42 loop-unrolling comparison (i += 4 reduces loop-control overhead). */
static int sum_rolled(const int data[], int n) {
    int total = 0;
    for (int i = 0; i < n; i++) {
        total += data[i];
    }
    return total;
}

static int sum_unrolled_4(const int data[], int n) {
    int total = 0;
    for (int i = 0; i < n; i += 4) {
        total += data[i];
        total += data[i + 1];
        total += data[i + 2];
        total += data[i + 3];
    }
    return total;
}

int main(void) {
    enum { MAX_N = 1000 };
    const int sizes[3] = { 10, 100, 1000 };
    int base[MAX_N];
    int b1[MAX_N];
    int b2[MAX_N];
    int b3[MAX_N];

    uint32_t rng = 0x12345678U;
    for (size_t s = 0; s < 3U; s++) {
        int n = sizes[s];
        for (int i = 0; i < n; i++) {
            rng = rng * 1103515245U + 12345U;
            base[i] = (int)((rng >> 16) & 0x7FFFU);
        }

        copyArray(base, b1, n);
        copyArray(base, b2, n);
        copyArray(base, b3, n);

        double t_bubble = measureExecutionTime(bubbleSort, b1, n);
        double t_insert = measureExecutionTime(insertionSort, b2, n);
        double t_hybrid = measureExecutionTime(hybridSort, b3, n);

        assert_sorted_equal(b1, b2, n);
        assert_sorted_equal(b2, b3, n);

        printf("n=%4d  bubble=%.6f s  insertion=%.6f s  hybrid=%.6f s\n",
               n, t_bubble, t_insert, t_hybrid);
    }

    int data[100];
    for (int i = 0; i < 100; i++) {
        data[i] = i + 1;
    }
    int r1 = sum_rolled(data, 100);
    int r4 = sum_unrolled_4(data, 100);
    printf("Loop unrolling (100 elems): rolled=%d unrolled_x4=%d\n", r1, r4);
    assert(r1 == 5050 && r4 == 5050);
    return 0;
}
