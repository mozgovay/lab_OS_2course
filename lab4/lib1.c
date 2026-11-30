#include <math.h>
#include "contract.h"

float cos_derivative(float a, float dx) {
    return (cosf(a + dx) - cosf(a)) / dx;
}

float e(int x) {
    if (x == 0) return 0.0f;
    float base = 1.0f + 1.0f / (float)x;
    return powf(base, (float)x);
}
