#include <stdio.h>
#include "contracts.h"

int main(void) {
    int command;

    while (scanf("%d", &command) == 1) {
        if (command == 1) {
            float a, b, e;

            if (scanf("%f %f %f", &a, &b, &e) != 3) {
                return 1;
            }

            printf("%.6f\n", sin_integral(a, b, e));

        } else if (command == 2) {
            int a, b;

            if (scanf("%d %d", &a, &b) != 2) {
                return 1;
            }

            printf("%d\n", prime_count(a, b));

        } else {
            printf("Unknown command\n");
        }
    }

    return 0;
}