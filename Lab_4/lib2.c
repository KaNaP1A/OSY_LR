#include "contracts.h"
#include <math.h>
#include <stdlib.h>

float sin_integral(float a, float b, float e) {
    if (e <= 0 || a > b) {
        return NAN;
    }

    double result = 0;

    for (double x = a; x < b;) {
        double right = fmin(x + e, b);

        if (right <= x) {
            return NAN;
        }

        result += (sin(x) + sin(right)) * (right - x) / 2;
        x = right;
    }

    return (float)result;
}

int prime_count(int a, int b) {
    if (a > b || b < 2) {
        return 0;
    }

    if (a < 2) {
        a = 2;
    }

    char *composite = calloc((size_t)b + 1, sizeof(char));

    if (composite == NULL) {
        return -1;
    }

    for (long long i = 2; i * i <= b; i++) {
        if (!composite[i]) {
            for (long long j = i * i; j <= b; j += i) {
                composite[j] = 1;
            }
        }
    }

    int count = 0;

    for (long long i = a; i <= b; i++) {
        if (!composite[i]) {
            count++;
        }
    }

    free(composite);

    return count;
}