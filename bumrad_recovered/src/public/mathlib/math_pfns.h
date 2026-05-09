#ifndef MATH_PFNS_H
#define MATH_PFNS_H

#include <math.h>

inline float FastSqrt(float x) { return sqrtf(x); }
inline void SinCos(float radians, float *sine, float *cosine) {
    *sine = sinf(radians);
    *cosine = cosf(radians);
}

#define FastRSqrt(x) (1.0f / sqrtf(x))

#endif // MATH_PFNS_H
