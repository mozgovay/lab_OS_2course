#include <stdio.h>
#include <stdlib.h>
#include <dlfcn.h>

typedef float (*cos_deriv_t)(float, float);
typedef float (*e_t)(int);

int main(void) {
    const char *libs[2] = { "./lib1.so", "./lib2.so" };
    int cur = 0;

    void *handle = dlopen(libs[cur], RTLD_LAZY);
    if (!handle) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 1; }

    cos_deriv_t cos_derivative = (cos_deriv_t)dlsym(handle, "cos_derivative");
    e_t e_func = (e_t)dlsym(handle, "e");
    if (!cos_derivative || !e_func) {
        fprintf(stderr, "dlsym: %s\n", dlerror());
        return 1;
    }

    printf("Программа №2 (dlopen). Текущая реализация: %s\n", libs[cur]);
    printf("Команды: 0 - сменить реализацию | 1 a dx | 2 x | q - выход\n");

    char line[256];
    while (1) {
        printf("> ");
        if (!fgets(line, sizeof(line), stdin)) break;

        if (line[0] == 'q') break;

        int cmd;
        if (sscanf(line, "%d", &cmd) != 1) continue;

        if (cmd == 0) {
            int next = 1 - cur;
            void *new_handle = dlopen(libs[next], RTLD_LAZY);
            if (!new_handle) {
                fprintf(stderr, "dlopen: %s\n", dlerror());
                continue;
            }
            cos_deriv_t new_cd = (cos_deriv_t)dlsym(new_handle, "cos_derivative");
            e_t new_e          = (e_t)dlsym(new_handle, "e");
            if (!new_cd || !new_e) {
                fprintf(stderr, "dlsym: %s\n", dlerror());
                dlclose(new_handle);
                continue;
            }

            dlclose(handle);
            handle = new_handle;
            cos_derivative = new_cd;
            e_func = new_e;
            cur = next;
            printf("Переключено на %s\n", libs[cur]);
        } else if (cmd == 1) {
            float a, dx;
            if (sscanf(line, "%*d %f %f", &a, &dx) == 2)
                printf("cos'(%.4f) = %.6f\n", a, cos_derivative(a, dx));
            else
                printf("Ошибка аргументов: 1 a dx\n");
        } else if (cmd == 2) {
            int x;
            if (sscanf(line, "%*d %d", &x) == 1)
                printf("e(%d) = %.6f\n", x, e_func(x));
            else
                printf("Ошибка аргументов: 2 x\n");
        } else {
            printf("Неизвестная команда\n");
        }
    }

    dlclose(handle);
    return 0;
}
