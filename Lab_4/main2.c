#include <stdio.h>
#include <string.h>
#include <dlfcn.h>

typedef float (*IntegralFunc)(float, float, float);
typedef int (*PrimeFunc)(int, int);

int main(int argc, char *argv[]) {
    const char *path;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <1|2>\n", argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "1") == 0) {
        path = "./lib1.dylib";
    } else if (strcmp(argv[1], "2") == 0) {
        path = "./lib2.dylib";
    } else {
        fprintf(stderr, "Unknown library\n");
        return 1;
    }

    void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);

    if (library == NULL) {
        fprintf(stderr, "%s\n", dlerror());
        return 1;
    }

    IntegralFunc sin_integral = (IntegralFunc)dlsym(library, "sin_integral");

    PrimeFunc prime_count = (PrimeFunc)dlsym(library, "prime_count");

    if (sin_integral == NULL || prime_count == NULL) {
        fprintf(stderr, "Cannot load functions\n");
        dlclose(library);
        return 1;
    }

    int command;
    int status = 0;

    while (scanf("%d", &command) == 1) {
        if (command == 1) {
            float a, b, e;

            if (scanf("%f %f %f", &a, &b, &e) != 3) {
                status = 1;
                break;
            }

            printf("%.6f\n", sin_integral(a, b, e));

        } else if (command == 2) {
            int a, b;

            if (scanf("%d %d", &a, &b) != 2) {
                status = 1;
                break;
            }

            printf("%d\n", prime_count(a, b));

        } else {
            printf("Unknown command\n");
        }
    }

    dlclose(library);

    return status;
}