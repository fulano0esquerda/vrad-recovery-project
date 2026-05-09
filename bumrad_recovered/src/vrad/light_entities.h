#ifndef LIGHT_ENTITIES_H
#define LIGHT_ENTITIES_H

#include "mathlib/vector.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Light types matching Source engine emit_type_t
enum vradlighttype_t
{
    VRAD_EMIT_POINT = 0,
    VRAD_EMIT_SPOT = 1,
    VRAD_EMIT_SKYLIGHT = 2,
    VRAD_EMIT_SKYAMBIENT = 3,
    VRAD_EMIT_SURFACE = 4,
};

struct vradlight_t
{
    Vector origin;
    Vector intensity;       // RGB color * brightness
    Vector normal;          // direction for spots/sun
    vradlighttype_t type;
    float stopdot, stopdot2;    // spot cone inner/outer (cosine)
    float constant_attn;
    float linear_attn;
    float quadratic_attn;
    float radius;
};

#define MAX_VRAD_LIGHTS 8192

extern vradlight_t g_Lights[];
extern int g_NumLights;

// Parse entity lump (lump 0) to extract light entities
void ParseEntities();

#endif // LIGHT_ENTITIES_H
