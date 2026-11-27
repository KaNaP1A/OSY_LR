#ifndef OSY_QUICKSORT_H
#define OSY_QUICKSORT_H

#include <stddef.h>

typedef struct {
    int requested_threads;
    int peak_reserved;
    unsigned long created_total;
    unsigned long create_failures;
} SortStats;

void sequential_range(int *arr, size_t left, size_t right);

int quicksort_parallel(int *arr, size_t n, int max_threads, size_t grain, SortStats *stats);

#endif
