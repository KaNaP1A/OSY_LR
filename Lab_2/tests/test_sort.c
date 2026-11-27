#include "quicksort.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static int compare_int(const void *a, const void *b) {
    int x = *(const int *)a;
    int y = *(const int *)b;

    return (x > y) - (x < y);
}

static uint32_t next_random(uint32_t *state) {
    uint32_t x = *state;

    x ^= x << 13; 
    x ^= x >> 17; 
    x ^= x << 5;

    return *state = x;
}

static void check_case(size_t n, int mode, int thread_limit, size_t grain) {
    int *expected = malloc((n ? n : 1) * sizeof(int));
    int *seq = malloc((n ? n : 1) * sizeof(int));
    int *par = malloc((n ? n : 1) * sizeof(int));

    assert(expected && seq && par);
    uint32_t state = 42;

    for (size_t i = 0; i < n; ++i) {
        switch (mode) {
            case 0: 
                expected[i] = (int)(next_random(&state) % 100001) - 50000; 
                break;
            case 1: 
                expected[i] = (int)i; 
                break;
            case 2: 
                expected[i] = (int)(n - i);
                break;
            case 3:    
                expected[i] = 11; 
                break;
            case 4: 
                expected[i] = (int)(next_random(&state) % 3); 
                break;
            default: 
                expected[i] = i % 2 ? INT32_MIN : INT32_MAX;
        }
    }
    memcpy(seq, expected, n * sizeof(int));
    memcpy(par, expected, n * sizeof(int));

    qsort(expected, n, sizeof(int), compare_int);
    sequential_range(seq, 0, n);

    SortStats st;
    int err = quicksort_parallel(par, n, thread_limit, grain, &st);
    assert(err == 0);
    assert(st.peak_reserved >= 1 && st.peak_reserved <= thread_limit);
    assert(memcmp(expected, seq, n * sizeof(int)) == 0);
    assert(memcmp(expected, par, n * sizeof(int)) == 0);
    free(expected); 
    free(seq); 
    free(par);
}

int main(void) {
    size_t sizes[] = {0, 1, 2, 3, 9, 15, 100, 999, 4096, 100000};
    int limits[] = {1, 2, 4, 8, 16, 64};
    int checks = 0;
    for (size_t i = 0; i < sizeof(sizes)/sizeof(sizes[0]); ++i){
        for (int p = 0; p < 6; ++p){
            for (size_t t = 0; t < sizeof(limits)/sizeof(limits[0]); ++t) {
                check_case(sizes[i], p, limits[t], 256);
                ++checks;
            }
        }
    }

    int *a = malloc(100000 * sizeof(int));
    assert(a);

    uint32_t seed = 42;
    for (int i = 0; i < 100000; ++i){
        a[i] = (int)(next_random(&seed) % 1000001);
    }

    SortStats st;
    assert(quicksort_parallel(a, 100000, 2, 256, &st) == 0);
    assert(st.peak_reserved == 2);
    
    free(a);
    printf("OK: %d наборов + проверка двух потоков\n", checks);
    return 0;
}
