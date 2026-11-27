#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <signal.h>
#include "shared.h"

extern char **environ;

typedef struct {
    char buffer[INPUT_SIZE];
    size_t pos, len;
} Reader;

static int readByte(Reader *r, char *c) {
    if (r->pos == r->len) {
        ssize_t n;
        do {
            n = read(STDIN_FILENO, r->buffer, sizeof(r->buffer));
        } while (n == -1 && errno == EINTR);
        if (n <= 0) return (int)n;
        r->pos = 0;
        r->len = (size_t)n;
    }
    *c = r->buffer[r->pos++];
    return 1;
}

static int sendRequest(SharedBlock *m, sem_t *req, sem_t *res, int type, size_t len) {
    m->type = type;
    m->len = len;
    if (sem_post(req) == -1 || waitSemaphore(res) == -1 || m->failed)
        return -1;
    if (type == MSG_LINE)
        return writeAll(STDOUT_FILENO, m->output, strlen(m->output));
    return 0;
}

static int processInput(Reader *r, SharedBlock *m, sem_t *req, sem_t *res) {
    size_t len = 0;
    int partial = 0, rc;
    char c;
    while ((rc = readByte(r, &c)) == 1) {
        if (c == '\n') {
            if (sendRequest(m, req, res, MSG_LINE, len) == -1) return -1;
            len = 0;
            partial = 0;
        } else {
            m->input[len++] = c;
            if (len == INPUT_SIZE) {
                if (sendRequest(m, req, res, MSG_PART, len) == -1) return -1;
                len = 0;
                partial = 1;
            }
        }
    }
    if (rc == -1) return -1;
    if (len || partial)
        return sendRequest(m, req, res, MSG_LINE, len);
    return 0;
}

int main(void) {
    Reader reader = {0};
    char path[4096], c;
    size_t len = 0;
    int rc;
    while ((rc = readByte(&reader, &c)) == 1 && c != '\n') {
        if (len == sizeof(path) - 1) return 1;
        path[len++] = c;
    }
    if (rc == -1 || len == 0) return 1;
    path[len] = '\0';

    char name[32], req_name[32], res_name[32];
    long pid_value = (long)getpid();
    snprintf(name, sizeof(name), "/osy3_%ld", pid_value);
    snprintf(req_name, sizeof(req_name), "/osy3_req_%ld", pid_value);
    snprintf(res_name, sizeof(res_name), "/osy3_res_%ld", pid_value);

    int result = 1;
    SharedBlock *m = MAP_FAILED;
    sem_t *req = SEM_FAILED, *res = SEM_FAILED;
    int fd = shm_open(name, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd == -1) {
        const char msg[] = "shm_open failed\n";
        writeAll(STDERR_FILENO, msg, sizeof(msg) - 1);
        return 1;
    }
    if (ftruncate(fd, sizeof(SharedBlock)) == -1) goto cleanup;
    m = mmap(NULL, sizeof(SharedBlock), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (m == MAP_FAILED) goto cleanup;
    m->failed = 1;

    req = sem_open(req_name, O_CREAT | O_EXCL, 0600, 0);
    if (req == SEM_FAILED) goto cleanup;
    res = sem_open(res_name, O_CREAT | O_EXCL, 0600, 0);
    if (res == SEM_FAILED) goto cleanup;
    close(fd);
    fd = -1;

    pid_t pid = fork();
    if (pid == -1) goto cleanup;
    if (pid == 0) {
        char *args[] = {"./client", name, req_name, res_name, path, NULL};
        execve("./client", args, environ);
        sem_post(res);
        _exit(1);
    }

    // Client signals that it has opened the shared resources and output file.
    if (waitSemaphore(res) == 0 && !m->failed &&
        processInput(&reader, m, req, res) == 0 &&
        sendRequest(m, req, res, MSG_FINISH, 0) == 0) {
        result = 0;
    } else {
        kill(pid, SIGTERM);
    }

    int status;
    pid_t waited;
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);
    if (waited == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
        result = 1;

cleanup:
    if (res != SEM_FAILED) { sem_close(res); sem_unlink(res_name); }
    if (req != SEM_FAILED) { sem_close(req); sem_unlink(req_name); }
    if (m != MAP_FAILED) munmap(m, sizeof(SharedBlock));
    if (fd != -1) close(fd);
    shm_unlink(name);
    if (result) {
        const char msg[] = "Server failed\n";
        writeAll(STDERR_FILENO, msg, sizeof(msg) - 1);
    }
    return result;
}
