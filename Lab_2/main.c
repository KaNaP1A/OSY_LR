#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <time.h>
#include <errno.h>

#define MIN_PARALLEL_SIZE 4096

typedef struct {
    int maxThreads;
    int activeThreads;
    int peakThreads;
    pthread_mutex_t mutex;
} ThreadContext;

typedef struct{
    int *arr;
    int left;
    int right;
    ThreadContext *ctx;
} SortTask;

int reserveThread(ThreadContext *ctx){
    pthread_mutex_lock(&ctx->mutex);

    if(ctx->activeThreads >= ctx->maxThreads){
        pthread_mutex_unlock(&ctx->mutex);
        return 0;
    }

    ctx->activeThreads++;

    if (ctx->activeThreads > ctx->peakThreads) {
        ctx->peakThreads = ctx->activeThreads;

        fprintf(stderr, "DEBUG: peakThreads = %d\n", ctx->peakThreads);
    }
    
    pthread_mutex_unlock(&ctx->mutex);
    return 1;
}

void releaseThread(ThreadContext *ctx){
    pthread_mutex_lock(&ctx->mutex);
    ctx->activeThreads--;
    pthread_mutex_unlock(&ctx->mutex);
}

void parallelQuickSort(int arr[], int left, int right, ThreadContext *ctx);

void *sortInThread(void *arg){
    SortTask *task = (SortTask *)arg;

    parallelQuickSort(task->arr, task->left, task->right, task->ctx);

    return NULL;
}

void swap(int *a, int *b){
    int tmp = *a;
    *a = *b;
    *b = tmp;
}

int partition(int arr[], int left, int right){
    int pivot = arr[right];
    int i = left;
    for(int j = left; j < right; j++){
        if(arr[j] < pivot){
            swap(&arr[j], &arr[i]);
            i++;
        }
    }
    swap(&arr[i], &arr[right]);
    return i;
}

void parallelQuickSort(int arr[], int left, int right, ThreadContext *ctx){
    if (left >= right) return;

    int pivotInd = partition(arr, left, right);

    pthread_t thread;
    int created = 0;

    SortTask task = {arr, pivotInd + 1, right, ctx};

    if(right - pivotInd > MIN_PARALLEL_SIZE && reserveThread(ctx)){
        int err = pthread_create(&thread, NULL, sortInThread, &task);

        if (err != 0) {
            releaseThread(ctx);
            fprintf(stderr, "Ошибка создания потока: %d\n", err);
            abort();
        }

        created = 1;
    }

    parallelQuickSort(arr, left, pivotInd - 1, ctx);

    if (created) {
        int err = pthread_join(thread, NULL);

        if(err != 0){
            fprintf(stderr, "Ошибка ожидания потока: %d\n", err);
            abort();
        }

        releaseThread(ctx);
    }else{
        parallelQuickSort(arr, pivotInd + 1, right, ctx);
    }
}

void quickSort(int arr[], int left, int right) {
    if (left >= right) {
        return;
    }

    int pivotInd = partition(arr, left, right);

    quickSort(arr, left, pivotInd - 1);
    quickSort(arr, pivotInd + 1, right);
}

double elapsedMs(struct timespec start, struct timespec end) {
    return (end.tv_sec - start.tv_sec) * 1000.0 +
           (end.tv_nsec - start.tv_nsec) / 1000000.0;
}

double medianMs(double times[], int n) {
    for (int i = 1; i < n; i++) {
        double value = times[i];
        int j = i - 1;

        while (j >= 0 && times[j] > value) {
            times[j + 1] = times[j];
            j--;
        }

        times[j + 1] = value;
    }

    if (n % 2 == 0) {
        return (times[n / 2 - 1] + times[n / 2]) / 2.0;
    }

    return times[n / 2];
}

int main(int argc, char *argv[]) {
    if ((argc != 3 && argc != 5) ||
        strcmp(argv[1], "-t") != 0 ||
        (argc == 5 && strcmp(argv[3], "-n") != 0)) {
        fprintf(stderr, "Использование: %s -t <потоки> [-n <размер>]\n", argv[0]);
        return 1;
    }

    char *end;

    errno = 0;
    long threads = strtol(argv[2], &end, 10);

    if (errno == ERANGE || end == argv[2] ||
        *end != '\0' || threads < 1 || threads > INT_MAX) {
        fprintf(stderr, "Некорректное количество потоков\n");
        return 1;
    }

    long size = 1000000;

    if (argc == 5) {
        errno = 0;
        size = strtol(argv[4], &end, 10);

        if (errno == ERANGE || end == argv[4] ||
            *end != '\0' || size < 1 || size > INT_MAX) {
            fprintf(stderr, "Некорректный размер массива\n");
            return 1;
        }
    }

    int n = (int)size;
    size_t bytes = (size_t)n * sizeof(int);

    int *original = malloc(bytes);
    int *seqArr = malloc(bytes);
    int *parArr = malloc(bytes);

    if (!original || !seqArr || !parArr) {
        fprintf(stderr, "Ошибка выделения памяти\n");
        free(original);
        free(seqArr);
        free(parArr);
        return 1;
    }

    srand(42);

    for (int i = 0; i < n; i++) {
        original[i] = rand();
    }

    ThreadContext ctx = {0};

    ctx.maxThreads = (int)threads;
    ctx.activeThreads = 1;
    ctx.peakThreads = 1;

    if (pthread_mutex_init(&ctx.mutex, NULL) != 0) {
        fprintf(stderr, "Ошибка инициализации мьютекса\n");
        free(original);
        free(seqArr);
        free(parArr);
        return 1;
    }

    const int runs = 10;

    double seqTimes[10];
    double parTimes[10];

    struct timespec start, finish;

    for (int i = 0; i < runs; i++) {
        memcpy(seqArr, original, bytes);
        memcpy(parArr, original, bytes);

        // Последовательная сортировка
        clock_gettime(CLOCK_MONOTONIC, &start);

        quickSort(seqArr, 0, n - 1);

        clock_gettime(CLOCK_MONOTONIC, &finish);

        seqTimes[i] = elapsedMs(start, finish);

        // Параллельная сортировка
        clock_gettime(CLOCK_MONOTONIC, &start);

        parallelQuickSort(parArr, 0, n - 1, &ctx);

        clock_gettime(CLOCK_MONOTONIC, &finish);

        parTimes[i] = elapsedMs(start, finish);
    }

    double seqTime = medianMs(seqTimes, runs);
    double parTime = medianMs(parTimes, runs);

    double speedup = seqTime / parTime;

    printf("Размер массива: %d\n", n);
    printf("Лимит потоков: %ld\n", threads);
    printf("Пик зарезервированных потоков: %d\n", ctx.peakThreads);
    printf("Количество измерений: %d\n", runs);

    printf("Последовательная: %.3f мс\n", seqTime);
    printf("Параллельная: %.3f мс\n", parTime);
    printf("Ускорение: %.3f\n", speedup);

    int correct = memcmp(seqArr, parArr, bytes) == 0;

    for (int i = 1; i < n && correct; i++) {
        if (parArr[i - 1] > parArr[i]) {
            correct = 0;
        }
    }

    printf("Проверка сортировки: %s\n",
           correct ? "OK" : "ERROR");

    pthread_mutex_destroy(&ctx.mutex);

    free(original);
    free(seqArr);
    free(parArr);

    return correct ? 0 : 1;
}



