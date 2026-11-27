#include "quicksort.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>

static void swap_int(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

static size_t partition(int *arr, size_t left, size_t right) {
    int pivot = arr[left + (right - left) / 2];
    size_t i = left;
    size_t j = right - 1;

    for (;;) {
        while (arr[i] < pivot) ++i;
        while (arr[j] > pivot) --j;

        if (i >= j) return i;

        swap_int(&arr[i], &arr[j]);
        ++i;
        --j;
    }
}

void sequential_range(int *arr, size_t left, size_t right) {
    if (right - left <= 1) return;

    size_t middle = partition(arr, left, right);

    sequential_range(arr, left, middle);
    sequential_range(arr, middle, right);
}

typedef struct {
    pthread_mutex_t mutex;
    int max_threads;
    int reserved;
    int peak_reserved;
    unsigned long created_total;
    unsigned long failures;
    size_t grain;              
} ThreadContext;

typedef struct {
    int *arr;
    size_t left;
    size_t right;
    ThreadContext *ctx;
} SortTask;

static int reserve_thread(ThreadContext *ctx) {
    int success = 0;

    pthread_mutex_lock(&ctx->mutex);

    if (ctx->reserved < ctx->max_threads) {
        ctx->reserved++;
        success = 1;

        if (ctx->reserved > ctx->peak_reserved) {
            ctx->peak_reserved = ctx->reserved;
        }
    }

    pthread_mutex_unlock(&ctx->mutex);
    
    return success;
}

static void release_thread(ThreadContext *ctx) {
    pthread_mutex_lock(&ctx->mutex);
    ctx->reserved--;
    pthread_mutex_unlock(&ctx->mutex);
}

static void record_create(ThreadContext *ctx, int success) {
    pthread_mutex_lock(&ctx->mutex);
    if (success) ctx->created_total++;
    else ctx->failures++;
    pthread_mutex_unlock(&ctx->mutex);
}

static void parallel_range(int *arr, size_t left, size_t right, ThreadContext *ctx);

static void *thread_entry(void *arg) {
    SortTask *task = (SortTask *)arg;
    parallel_range(task->arr, task->left, task->right, task->ctx);
    return NULL;
}

static void parallel_range(int *arr, size_t left, size_t right, ThreadContext *ctx) {
    while (right - left > 1) {
        if (right - left < ctx->grain) {
            sequential_range(arr, left, right);
            return;
        }

        size_t middle = partition(arr, left, right);

        size_t big_left, big_right, small_left, small_right;
        if (middle - left >= right - middle) {
            big_left = left;
            big_right = middle;
            small_left = middle;
            small_right = right;
        } else {
            big_left = middle;
            big_right = right;
            small_left = left;
            small_right = middle;
        }

        size_t big_size = big_right - big_left;
        size_t small_size = small_right - small_left;

        if (big_size >= ctx->grain && small_size >= ctx->grain / 4 && reserve_thread(ctx)) {
            pthread_t thread;
            SortTask task = {arr, big_left, big_right, ctx};
            int err = pthread_create(&thread, NULL, thread_entry, &task);

            if (err == 0) {
                record_create(ctx, 1);
                parallel_range(arr, small_left, small_right, ctx);

                err = pthread_join(thread, NULL);
                if (err != 0) {
                    abort();
                }
                release_thread(ctx);
                return;
            }

            record_create(ctx, 0);
            release_thread(ctx);
        }

        sequential_range(arr, small_left, small_right);
        left = big_left;
        right = big_right;
    }
}

int quicksort_parallel(int *arr, size_t n, int max_threads, size_t grain, SortStats *stats) {
    if (!arr || max_threads < 1 || grain < 1 || !stats) return EINVAL;

    ThreadContext ctx = {0};
    ctx.max_threads = max_threads;
    ctx.reserved = 1;
    ctx.peak_reserved = 1;
    ctx.grain = grain;

    int err = pthread_mutex_init(&ctx.mutex, NULL);
    if (err != 0) return err;

    if (n > 1) parallel_range(arr, 0, n, &ctx);

    stats->requested_threads = max_threads;
    stats->peak_reserved = ctx.peak_reserved;
    stats->created_total = ctx.created_total;
    stats->create_failures = ctx.failures;
    pthread_mutex_destroy(&ctx.mutex);
    return ctx.failures ? EAGAIN : 0;
}
