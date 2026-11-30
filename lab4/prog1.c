#include <stdio.h>
#include <stdlib.h>
#include "contract.h"

int main(void) {
    char line[256];
    printf("Программа №1 (статическая линковка с lib1)\n");
    printf("Команды: 1 a dx | 2 x | q - выход\n");

    while (1) {
        printf("> ");
        if (!fgets(line, sizeof(line), stdin)) break;
        if (line[0] == 'q') break;

        int cmd;
        if (sscanf(line, "%d", &cmd) != 1) continue;
        if (cmd == 0) {
            printf("Переключение реализаций недоступно в программе №1\n");
            continue;
        }
        if (cmd == 1) {
            float a, dx;
            if (sscanf(line, "%*d %f %f", &a, &dx) == 2) {
                printf("cos'(%.4f) ? %.6f\n", a, cos_derivative(a, dx));
            } else {
                printf("Ошибка аргументов: 1 a dx\n");
            }
        } else if (cmd == 2) {
            int x;
            if (sscanf(line, "%*d %d", &x) == 1) {
                printf("e(%d) ? %.6f\n", x, e(x));
            } else {
                printf("Ошибка аргументов: 2 x\n");
            }
        } else {
            printf("Неизвестная команда\n");
        }
    }
    return 0;
}
