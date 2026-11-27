#define _POSIX_C_SOURCE 200809L
#include "quicksort.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef enum { 
    RANDOM, 
    SORTED, 
    REVERSE, 
    EQUAL, 
    FEW 
} Pattern;

static uint32_t next_random(uint32_t *s) {
    uint32_t x = *s;
    x ^= x << 13; 
    x ^= x >> 17; 
    x ^= x << 5;
    return *s = x;
}

static void fill_array(int *a, size_t n, Pattern p) {
    uint32_t seed = 42;
    for (size_t i = 0; i < n; ++i) {
        switch (p) {
            case SORTED:  
                a[i] = (int)i; 
                break;
            case REVERSE: 
                a[i] = (int)(n - i); 
                break;
            case EQUAL:   
                a[i] = 7; 
                break;
            case FEW:     
                a[i] = (int)(next_random(&seed) % 8); 
                break;
            default:      
                a[i] = (int)(next_random(&seed) % 1000001) - 500000;
        }
    }
}

static int parse_positive(const char *text, unsigned long long *value) {
    if (!text || !*text || *text == '-') return 0;
    char *end;
    errno = 0;
    unsigned long long x = strtoull(text, &end, 10);
    if (errno || end == text || *end || x == 0) return 0;
    *value = x;
    return 1;
}

static double ms_diff(struct timespec start, struct timespec finish) {
    return (finish.tv_sec - start.tv_sec) * 1000.0 +
           (finish.tv_nsec - start.tv_nsec) / 1000000.0;
}

static double median(double *a, int n) {
    for (int i = 1; i < n; ++i) {
        double v = a[i];
        int j = i - 1;
        while (j >= 0 && a[j] > v) {
            a[j+1] = a[j];
            --j;
        }
        a[j+1] = v;
    }
    return n % 2 ? a[n/2] : (a[n/2-1] + a[n/2]) / 2.0;
}

static int is_sorted(const int *a, size_t n) {
    for (size_t i = 1; i < n; ++i)
        if (a[i-1] > a[i]) return 0;
    return 1;
}

static void usage(const char *exe) {
    fprintf(stderr, "Использование: %s -t <потоки> [-n <размер>] [-r <повторы>] "
                    "[-d random|sorted|reverse|equal|few] [-g <порог>] [--csv]\n", exe);
}

int main(int argc, char **argv) {
    int threads = 8, runs = 10, csv = 0;
    size_t n = 1000000, grain = 8192;
    Pattern pattern = RANDOM;
    const char *pattern_name = "random";

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--csv") == 0) { 
            csv = 1; 
            continue; 
        }
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage(argv[0]); 
            return 0;
        }

        if (i + 1 >= argc) { 
            usage(argv[0]); 
            return 1; 
        }

        const char *key = argv[i++];
        const char *val = argv[i];
        if (strcmp(key, "-d") == 0) {
            pattern_name = val;
            if (strcmp(val, "random") == 0) 
                pattern = RANDOM;
            else if (strcmp(val, "sorted") == 0)
                pattern = SORTED;
            else if (strcmp(val, "reverse") == 0) 
                pattern = REVERSE;
            else if (strcmp(val, "equal") == 0) 
                pattern = EQUAL;
            else if (strcmp(val, "few") == 0) 
                pattern = FEW;
            else { 
                usage(argv[0]); 
                return 1; 
            }
            continue;
        }

        unsigned long long x;
        if (!parse_positive(val, &x)) { 
            usage(argv[0]); 
            return 1; 
        }
        if (strcmp(key, "-t") == 0 && x <= INT_MAX)
            threads = (int)x;
        else if (strcmp(key, "-r") == 0 && x <= 1000) 
            runs = (int)x;
        else if (strcmp(key, "-n") == 0 && x <= (unsigned long long)INT_MAX && x <= SIZE_MAX / sizeof(int)) 
            n = (size_t)x;
        else if (strcmp(key, "-g") == 0 && x >= 4 && x <= SIZE_MAX) 
            grain = (size_t)x;
        else { 
            usage(argv[0]); 
            return 1; 
        }
    }

    size_t bytes = n * sizeof(int);
    int *original = malloc(bytes);
    int *seq = malloc(bytes);
    int *par = malloc(bytes);
    double *seq_times = malloc((size_t)runs * sizeof(double));
    double *par_times = malloc((size_t)runs * sizeof(double));

    if (!original || !seq || !par || !seq_times || !par_times) {
        fprintf(stderr, "Ошибка выделения памяти\n");
        free(original); 
        free(seq); 
        free(par); 
        free(seq_times); 
        free(par_times);
        return 1;
    }

    fill_array(original, n, pattern);
    SortStats peak_stats = {0};
    int correct = 1;

    for (int round = 0; round < runs; ++round) {
        memcpy(seq, original, bytes);
        memcpy(par, original, bytes);
        struct timespec start, finish;
        SortStats stats;
        int err;

        if (round % 2 == 0) {
            clock_gettime(CLOCK_MONOTONIC, &start);
            sequential_range(seq, 0, n);
            clock_gettime(CLOCK_MONOTONIC, &finish);
            seq_times[round] = ms_diff(start, finish);
            clock_gettime(CLOCK_MONOTONIC, &start);
            err = quicksort_parallel(par, n, threads, grain, &stats);
            clock_gettime(CLOCK_MONOTONIC, &finish);
            par_times[round] = ms_diff(start, finish);
        } else {
            clock_gettime(CLOCK_MONOTONIC, &start);
            err = quicksort_parallel(par, n, threads, grain, &stats);
            clock_gettime(CLOCK_MONOTONIC, &finish);
            par_times[round] = ms_diff(start, finish);
            clock_gettime(CLOCK_MONOTONIC, &start);
            sequential_range(seq, 0, n);
            clock_gettime(CLOCK_MONOTONIC, &finish);
            seq_times[round] = ms_diff(start, finish);
        }
        if (err || stats.create_failures) {
            fprintf(stderr, "Ошибка создания потоков (код %d, неудач %lu). "
                "Замер нельзя использовать в отчёте.\n", err, stats.create_failures);
            correct = 0;
            break;
        }
        if (!is_sorted(seq, n) || !is_sorted(par, n) || memcmp(seq, par, bytes)) {
            fprintf(stderr, "Ошибка проверки сортировки на повторе %d\n", round+1);
            correct = 0;
            break;
        }
        if (stats.peak_reserved > peak_stats.peak_reserved)
            peak_stats.peak_reserved = stats.peak_reserved;
        peak_stats.created_total += stats.created_total;
    }

    if (correct) {
        double ts = median(seq_times, runs), tp = median(par_times, runs);
        double s = ts / tp, e = s / threads;
        if (csv) {
            printf("%zu,%s,%d,%d,%.3f,%.3f,%.4f,%.4f,%d,%lu,OK\n",
                    n, pattern_name, threads, runs, ts, tp, s, e,
                    peak_stats.peak_reserved, peak_stats.created_total);
        } else {
            printf("Массив: %zu | Данные: %s | Повторов: %d | Порог: %zu\n",
                   n, pattern_name, runs, grain);
            printf("Лимит потоков: %d | Пик зарезервированных: %d\n",
                   threads, peak_stats.peak_reserved);
            printf("Создано дополнительных потоков за все повторы: %lu\n",
                   peak_stats.created_total);
            printf("Последовательная: %.3f мс | Параллельная: %.3f мс\n", ts, tp);
            printf("Ускорение: %.4f | Эффективность относительно лимита: %.2f%%\n",
                   s, 100*e);
            puts("Проверка: OK");
        }
    }
    free(original); free(seq); free(par); free(seq_times); free(par_times);
    return correct ? 0 : 1;
}
