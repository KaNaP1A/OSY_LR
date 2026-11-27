#ifndef SHARED_H
#define SHARED_H

#include <errno.h>
#include <semaphore.h>
#include <unistd.h>

#define INPUT_SIZE 4096
#define OUTPUT_SIZE 320

enum { MSG_PART, MSG_LINE, MSG_FINISH };

typedef struct {
    int type;
    int failed;
    size_t len;
    char input[INPUT_SIZE];
    char output[OUTPUT_SIZE];
} SharedBlock;

static inline int waitSemaphore(sem_t *sem) {
    int result;
    do {
        result = sem_wait(sem);
    } while (result == -1 && errno == EINTR);
    return result;
}

static inline int writeAll(int fd, const char *data, size_t len) {
    while (len > 0) {
        ssize_t n = write(fd, data, len);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) return -1;
        data += n;
        len -= (size_t)n;
    }
    return 0;
}

#endif
