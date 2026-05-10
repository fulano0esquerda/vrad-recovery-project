#include "vrad.h"
#include "bsp_types.h"
#include "vrad_types.h"
#include <malloc.h>
#include <string.h>
#include <math.h>
#include <stdio.h>

// Forward declarations
void GetFaceCentroid(int faceIdx, Vector& centroid);
void LuxelToWorld(int faceIdx, float s, float t, Vector& worldP);
void ProcessDisplacement(int dispIdx);

// Global patch list head for each face
int* g_FacePatches = NULL; // DAT_1129267c
int* g_FacePatchesTail = NULL;

// Standard Valve Bump Basis vectors (in tangent space)
static const float g_BumpBasisTangent[3][3] = {
    {  0.81649658f,  0.0f,         0.57735027f },
    { -0.40824829f,  0.70710678f,  0.57735027f },
    { -0.40824829f, -0.70710678f,  0.57735027f }
};

// Build bump basis vectors for a patch using the face's tangent space
// SDK 2013 Style coordinate math for maximum precision
void LuxelToWorld(int faceIdx, float s, float t, Vector& worldP)
{
    dface_t* f = &g_dfaces[faceIdx];
    dtexinfo_t* tex = &g_texinfo[f->texinfo];
    dplane_t* p = &g_dplanes[f->planenum];

    Vector sVec(tex->lightmapVecsLuxelsPerWorldUnits[0][0], tex->lightmapVecsLuxelsPerWorldUnits[0][1], tex->lightmapVecsLuxelsPerWorldUnits[0][2]);
    Vector tVec(tex->lightmapVecsLuxelsPerWorldUnits[1][0], tex->lightmapVecsLuxelsPerWorldUnits[1][1], tex->lightmapVecsLuxelsPerWorldUnits[1][2]);
    
    Vector normal = p->normal;
    float dist = p->dist;

    Vector luxelSpaceCross = CrossProduct(tVec, sVec);
    float det = -normal.Dot(luxelSpaceCross);

    if (fabs(det) < 1e-12f) { GetFaceCentroid(faceIdx, worldP); return; }

    Vector luxelToWorldSpace[2];
    luxelToWorldSpace[0].x = (normal.z * tVec.y - normal.y * tVec.z) / det;
    luxelToWorldSpace[1].x = (normal.y * sVec.z - normal.z * sVec.y) / det;
    luxelToWorldSpace[0].y = (normal.x * tVec.z - normal.z * tVec.x) / det;
    luxelToWorldSpace[1].y = (normal.z * sVec.x - normal.x * sVec.z) / det;
    luxelToWorldSpace[0].z = (normal.y * tVec.x - normal.x * tVec.y) / det;
    luxelToWorldSpace[1].z = (normal.x * sVec.y - normal.y * sVec.x) / det;

    Vector luxelOrigin;
    luxelOrigin.x = -(dist * luxelSpaceCross.x) / det;
    luxelOrigin.y = -(dist * luxelSpaceCross.y) / det;
    luxelOrigin.z = -(dist * luxelSpaceCross.z) / det;

    // Adjust for offsets
    luxelOrigin = luxelOrigin - luxelToWorldSpace[0] * tex->lightmapVecsLuxelsPerWorldUnits[0][3];
    luxelOrigin = luxelOrigin - luxelToWorldSpace[1] * tex->lightmapVecsLuxelsPerWorldUnits[1][3];

    worldP = luxelOrigin + luxelToWorldSpace[0] * s + luxelToWorldSpace[1] * t;
}

// Build bump basis vectors for a patch
static void InitPatchBasis(CPatch* patch, dface_t* f, dplane_t* p)
{
    patch->basis[0] = patch->normal;
    if (!(g_texinfo[f->texinfo].flags & SURF_BUMPLIGHT))
    {
        for (int b = 1; b < 4; b++) patch->basis[b] = patch->normal;
        return;
    }

    dtexinfo_t* tex = &g_texinfo[f->texinfo];
    Vector sVec(tex->textureVecsTexelsPerWorldUnits[0][0], tex->textureVecsTexelsPerWorldUnits[0][1], tex->textureVecsTexelsPerWorldUnits[0][2]);
    Vector tVec(tex->textureVecsTexelsPerWorldUnits[1][0], tex->textureVecsTexelsPerWorldUnits[1][1], tex->textureVecsTexelsPerWorldUnits[1][2]);
    
    sVec.NormalizeInPlace();
    tVec.NormalizeInPlace();
    
    Vector normal = patch->normal;
    
    Vector binormal = CrossProduct(normal, sVec);
    binormal.NormalizeInPlace();
    
    if (DotProduct(binormal, tVec) < 0.0f)
        binormal = binormal * -1.0f;
        
    for (int b = 0; b < 3; b++)
    {
        patch->basis[b + 1] = sVec * g_BumpBasisTangent[b][0] +
                              binormal * g_BumpBasisTangent[b][1] +
                              normal * g_BumpBasisTangent[b][2];
        patch->basis[b + 1].NormalizeInPlace();
    }
}

void MakePatches()
{
    printf("Making patches...\n");
    
    // Allocate patch head array
    g_FacePatches = (int*)malloc(numfaces * sizeof(int));
    g_FacePatchesTail = (int*)malloc(numfaces * sizeof(int));
    for (int i = 0; i < numfaces; i++)
    {
        g_FacePatches[i] = -1;
        g_FacePatchesTail[i] = -1;
    }
    
    g_Patches = (CPatch*)malloc(MAX_PATCHES * sizeof(CPatch));
    g_NumPatches = 0;
    
    for (int i = 0; i < numfaces; i++)
    {
        dface_t* f = &g_dfaces[i];
        
        // Skip faces with no area or invalid texture
        if (f->area <= 0) continue;

        // Special handling for displacements
        if (f->dispinfo != -1)
        {
            ProcessDisplacement(f->dispinfo);
            continue;
        }
        
        // 1. Calculate face plane and basis
        dplane_t* p = &g_dplanes[f->planenum];
        Vector face_normal = p->normal;
        
        // 2. Subdivide face into patches based on lightmap scale
        dtexinfo_t* tex = &g_texinfo[f->texinfo];
        
        // Find face bounds in lightmap space
        float minS = 1e30f, minT = 1e30f;
        float maxS = -1e30f, maxT = -1e30f;
        
        for (int j = 0; j < f->numedges; j++)
        {
            int surfedge = g_dsurfedges[f->firstedge + j];
            int vertIdx = (surfedge > 0) ? g_dedges[surfedge].v[0] : g_dedges[-surfedge].v[1];
            Vector& v = g_dverts[vertIdx];
            
            float s = DotProduct(v, Vector(tex->lightmapVecsLuxelsPerWorldUnits[0][0], tex->lightmapVecsLuxelsPerWorldUnits[0][1], tex->lightmapVecsLuxelsPerWorldUnits[0][2])) + tex->lightmapVecsLuxelsPerWorldUnits[0][3];
            float t = DotProduct(v, Vector(tex->lightmapVecsLuxelsPerWorldUnits[1][0], tex->lightmapVecsLuxelsPerWorldUnits[1][1], tex->lightmapVecsLuxelsPerWorldUnits[1][2])) + tex->lightmapVecsLuxelsPerWorldUnits[1][3];
            
            if (s < minS) minS = s; if (s > maxS) maxS = s;
            if (t < minT) minT = t; if (t > maxT) maxT = t;
        }
        
        int minLuxelS = f->LightmapTextureMinsInLuxels[0];
        int minLuxelT = f->LightmapTextureMinsInLuxels[1];
        int numS = f->LightmapTextureSizeInLuxels[0] + 1; // Size + 1 for sample grid
        int numT = f->LightmapTextureSizeInLuxels[1] + 1;
        
        if (numS <= 0) numS = 1;
        if (numT <= 0) numT = 1;
		
		const int LUXEL_SCALE = 2;  // Try 2, 4, or 8 to reduce patches
		numS = (numS + LUXEL_SCALE - 1) / LUXEL_SCALE;  // Divide and round up
		numT = (numT + LUXEL_SCALE - 1) / LUXEL_SCALE;
        
        // Create patches for each luxel in the grid defined by the BSP
        for (int t = 0; t < numT; t++)
        {
            for (int s = 0; s < numS; s++)
            {
                if (g_NumPatches >= MAX_PATCHES) break;
                
                int patchIdx = g_NumPatches++;
                CPatch* patch = &g_Patches[patchIdx];
                memset(patch, 0, sizeof(CPatch));
                
                patch->faceNumber = i;
                patch->normal = face_normal;
                
                // Calculate world position for the center of this luxel
                float worldS = (float)(s + minLuxelS);
                float worldT = (float)(t + minLuxelT);
                LuxelToWorld(i, worldS, worldT, patch->origin);
                
                patch->area = f->area / (float)((numS > 1 ? numS - 1 : 1) * (numT > 1 ? numT - 1 : 1));
                
                // Initialize bump basis vectors from face tangent space
                InitPatchBasis(patch, f, p);
                
                // Link into face's patch list (O(1) with tail pointer)
                patch->nextpatch = -1;
                if (g_FacePatches[i] == -1)
                {
                    g_FacePatches[i] = patchIdx;
                }
                else
                {
                    g_Patches[g_FacePatchesTail[i]].nextpatch = patchIdx;
                }
                g_FacePatchesTail[i] = patchIdx;
            }
        }
    }
    
    printf("Created %d patches.\n", g_NumPatches);
}

// Map the decompiled offset-based access to our structure
// Based on FUN_10020100 analysis
void GetFaceCentroid(int faceIdx, Vector& centroid)
{
    dface_t* f = &g_dfaces[faceIdx];
    centroid.Init(0,0,0);
    int count = 0;
    
    for (int i = 0; i < f->numedges; i++)
    {
        int surfedge = g_dsurfedges[f->firstedge + i];
        int edgeIdx = (surfedge > 0) ? surfedge : -surfedge;
        dedge_t* e = &g_dedges[edgeIdx];
        int vertIdx = (surfedge > 0) ? e->v[0] : e->v[1];
        
        centroid = centroid + g_dverts[vertIdx];
        count++;
    }
    
    if (count > 0)
        centroid = centroid * (1.0f / count);
}

void ProcessDisplacement(int dispIdx)
{
    ddispinfo_t* di = &g_dispinfo[dispIdx];
    int power = di->power;
    int size = (1 << power) + 1;
    
    for (int y = 0; y < size - 1; y++)
    {
        for (int x = 0; x < size - 1; x++)
        {
            if (g_NumPatches >= MAX_PATCHES) break;
            
            int patchIdx = g_NumPatches++;
            CPatch* patch = &g_Patches[patchIdx];
            memset(patch, 0, sizeof(CPatch));
            
            patch->faceNumber = di->mapFace;
            
            int v0 = di->dispVertStart + y * size + x;
            int v1 = di->dispVertStart + y * size + (x + 1);
            int v2 = di->dispVertStart + (y + 1) * size + x;
            
            Vector p0 = di->startPos + g_dispverts[v0].vec * g_dispverts[v0].dist;
            Vector p1 = di->startPos + g_dispverts[v1].vec * g_dispverts[v1].dist;
            Vector p2 = di->startPos + g_dispverts[v2].vec * g_dispverts[v2].dist;
            
            patch->origin = (p0 + p1 + p2) * (1.0f / 3.0f);
            
            patch->normal = CrossProduct(p1 - p0, p2 - p0);
            patch->normal.NormalizeInPlace();
            
            patch->area = CrossProduct(p1 - p0, p2 - p0).Length() * 0.5f;
            
            patch->nextpatch = g_FacePatches[di->mapFace];
            g_FacePatches[di->mapFace] = patchIdx;
        }
    }
}
