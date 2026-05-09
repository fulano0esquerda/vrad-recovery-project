#include "mathlib/mathlib.h"
#include "mathlib/vector.h"

// Reconstructed math functions for Bumrad VRAD
// Based on decompiled vrad_dll.dll (Ghidra addresses shown in comments)

// VectorAdd and VectorSubtract are defined as FORCEINLINE in mathlib.h

// FUN_100022f0 - CrossProduct
void CrossProduct(const float *v1, const float *v2, float *cross) {
    cross[0] = v1[1] * v2[2] - v1[2] * v2[1];
    cross[1] = v1[2] * v2[0] - v1[0] * v2[2];
    cross[2] = v1[0] * v2[1] - v1[1] * v2[0];
}

// FUN_10079890 - AngleVectors (Euler angles to forward, right, up vectors)
void AngleVectors(const QAngle &angles, Vector *forward, Vector *right, Vector *up) {
    float sr, sp, sy, cr, cp, cy;
    SinCos(DEG2RAD(angles[YAW]), &sy, &cy);
    SinCos(DEG2RAD(angles[PITCH]), &sp, &cp);
    SinCos(DEG2RAD(angles[ROLL]), &sr, &cr);

    if (forward) {
        forward->x = cp * cy;
        forward->y = cp * sy;
        forward->z = -sp;
    }

    if (right) {
        right->x = (-1 * sr * sp * cy + -1 * cr * -sy);
        right->y = (-1 * sr * sp * sy + -1 * cr * cy);
        right->z = -1 * sr * cp;
    }

    if (up) {
        up->x = (cr * sp * cy + -sr * -sy);
        up->y = (cr * sp * sy + -sr * cy);
        up->z = cr * cp;
    }
}
