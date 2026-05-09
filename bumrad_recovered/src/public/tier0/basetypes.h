#ifndef BASETYPES_H
#define BASETYPES_H

#include <stdint.h>

typedef uint8_t byte;
typedef int32_t qboolean;
typedef float vec_t;
typedef unsigned int uint;

#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif

#ifndef NULL
#define NULL 0
#endif

#define FORCEINLINE __forceinline
#define FASTCALL __fastcall

#define PLATFORM_INTEL 1
#define PLATFORM_64BITS 1
#define PLATFORM_WINDOWS 1
#define PLATFORM_WINDOWS_PC64 1

#define ALIGN16 __declspec(align(16))
#define ALIGN16_POST
#define ALIGN8 __declspec(align(8))
#define ALIGN8_POST

#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define IsFinite(x) _finite(x)

#define VEC_T_NAN 1.0e30f // Dummy NAN

#define VALVE_RAND_MAX 32767

inline float FloatMakePositive( float f ) { return fabsf( f ); }
inline float fpmin( float a, float b ) { return (a < b) ? a : b; }
inline float fpmax( float a, float b ) { return (a > b) ? a : b; }

#ifndef MIN
#define MIN(a,b) (((a)<(b))?(a):(b))
#endif
#ifndef MAX
#define MAX(a,b) (((a)>(b))?(a):(b))
#endif

#endif // BASETYPES_H
