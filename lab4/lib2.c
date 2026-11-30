#include <math.h>
#include "contract.h"

float cos_derivative(float a, float dx) {
    return (cosf(a + dx) - cosf(a - dx)) / (2.0f * dx);
}

float e(int x) {
    if (x < 0) return 0.0f;
    float sum = 1.0f;
    float fact = 1.0f;
    for (int n = 1; n <= x; n++) {
        fact *= (float)n;
        sum += 1.0f / fact;
    }
    return sum;
}
