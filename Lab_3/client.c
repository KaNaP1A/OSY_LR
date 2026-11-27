#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/mman.h>
#include "shared.h"

typedef struct {
    double sum, number, factor;
    int sign, decimal;
} Parser;

static void finishNumber(Parser *p) {
    p->sum += p->sign * p->number;
    p->number = 0;
    p->factor = 0.1;
    p->sign = 1;
    p->decimal = 0;
}

static void sumFragment(Parser *p, const char *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        char c = data[i];
        if (c == ' ' || c == '\t' || c == '\r') {
            finishNumber(p);
        } else if (c == '-') {
            p->sign = -1;
        } else if (c == '.') {
            p->decimal = 1;
        } else if (c != '+') {
            int digit = c - '0';
            if (p->decimal) {
                p->number += digit * p->factor;
                p->factor *= 0.1;
            } else {
                p->number = p->number * 10 + digit;
            }
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc != 5) return 1;
    sem_t *res = sem_open(argv[3], 0);

    if (res == SEM_FAILED) return 1;
    sem_t *req = sem_open(argv[2], 0);

    int fd = shm_open(argv[1], O_RDWR, 0);
    SharedBlock *m = MAP_FAILED;
    
    if (fd != -1) {
        m = mmap(NULL, sizeof(SharedBlock), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        close(fd);
    }
    int out = open(argv[4], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    int result = 1;

    if (req == SEM_FAILED || m == MAP_FAILED || out == -1) {
        sem_post(res);
        goto cleanup;
    }
    m->failed = 0;
    if (sem_post(res) == -1) goto cleanup;

    Parser p = {.factor = 0.1, .sign = 1};
    while (waitSemaphore(req) == 0) {
        if (m->type == MSG_FINISH) {
            result = sem_post(res) == 0 ? 0 : 1;
            break;
        }

        sumFragment(&p, m->input, m->len);
        if (m->type == MSG_LINE) {
            finishNumber(&p);
            snprintf(m->output, sizeof(m->output), "%.4f\n", p.sum);
            if (writeAll(out, m->output, strlen(m->output)) == -1)
                m->failed = 1;
            p.sum = 0;
        }
        int failed = m->failed;
        if (sem_post(res) == -1 || failed) break;
    }

cleanup:
    if (out != -1) close(out);
    if (m != MAP_FAILED) munmap(m, sizeof(SharedBlock));
    if (req != SEM_FAILED) sem_close(req);
    sem_close(res);
    return result;
}
