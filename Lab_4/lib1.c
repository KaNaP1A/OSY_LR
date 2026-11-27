#include "contracts.h"
#include <math.h>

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

        result += sin(x) * (right - x);
        x = right;
    }

    return (float)result;
}

int prime_count(int a, int b) {
    int count = 0;

    for (long long n = a; n <= b; n++) {
        if (n < 2) {
            continue;
        }

        int is_prime = 1;

        for (int d = 2; d < n; d++) {
            if (n % d == 0) {
                is_prime = 0;
                break;
            }
        }

        if (is_prime) {
            count++;
        }
    }

    return count;
}