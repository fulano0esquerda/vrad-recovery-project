#ifndef RAYTRACE_H
#define RAYTRACE_H

#include "mathlib/vector.h"

struct Ray_t
{
    Vector  m_Start;
    Vector  m_Delta;
    Vector  m_StartOffset;
    Vector  m_Extents;
    bool    m_IsRay;
    bool    m_IsSwept;

    void Init(const Vector& start, const Vector& end)
    {
        m_Delta = end - start;
        m_IsSwept = (m_Delta.LengthSqr() != 0);
        m_Extents.Init(0,0,0);
        m_IsRay = true;
        m_StartOffset.Init(0,0,0);
        m_Start = start;
    }
};

struct Trace_t
{
    Vector  startpos;
    Vector  endpos;
    float   fraction;
    int     contents;
    unsigned short dispFlags;
    bool    allsolid;
    bool    startsolid;
    
    struct plane_t
    {
        Vector  normal;
        float   dist;
    } plane;

    int     faceIndex;
    
    Trace_t() { fraction = 1.0f; faceIndex = -1; }
};

struct BVHNode
{
    Vector  mins;
    Vector  maxs;
    int     left;   // If >= 0, index to left child. If < 0, -(first_tri + 1)
    int     count;  // Number of triangles (if leaf)
};

struct BVHTriangle
{
    Vector  v[3];
    int     faceIndex;
};

// Global Ray-Trace interface
bool TestLine(const Vector& start, const Vector& end, int skipFace = -1);
void BuildRayTraceStructure();

#endif // RAYTRACE_H
