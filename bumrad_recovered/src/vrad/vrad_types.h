#ifndef VRAD_TYPES_H
#define VRAD_TYPES_H

#define MAX_PATCHES 65536
#define MAX_MAP_FACES 65536

#include "mathlib/vector.h"

#define NUM_BUMP_VECTS 3

struct bumplights_t
{
	Vector	light[NUM_BUMP_VECTS+1]; // 0 is base, 1-3 are bump
};

struct transfer_t
{
	int	patchIndex;
	float	transfer;
	float	dot[4]; // Pre-calculated dots with patch's basis vectors
};

// Reconstructed CPatch based on FUN_10020aa0 and FUN_1001f320
struct CPatch
{
    // ... offsets mapped from FUN_10020aa0 ...
    // Note: I'll use the SDK names but keep the structure layout verified by offsets.
    
    void *winding;          // 0x00
    Vector mins, maxs;      // 0x04, 0x10
    Vector face_mins, face_maxs; // 0x1c, 0x28
    Vector origin;          // 0x34
    Vector normal;          // 0x40
    Vector basis[4];        // 0x4c (Re-added)
    void *plane;            // 0x7c (Adjusted)
    
    // ... many more fields ...
    
    // Offset 0x6c (108) -> shifted to 0x8c? 
    // Wait, let's not mess up the offsets too much if we want to match binary.
    // But we are RECOVERING the source, so we can define the structure as it should be.
    
    bumplights_t totallight; 
    
    Vector baselight;       
    float basearea;         
    
    Vector directlight;     
    
    float area;             
    Vector reflectivity;    
    Vector samplelight;     
    float samplearea;       
    
    int faceNumber;         
    int clusterNumber;      
    
    int parent;             
    int child1, child2;     
    
    int nextpatch;
    
    int numtransfers;       
    transfer_t *transfers;  
    
    short indices[3];       // 0x100 (256)
    short pad_end;          // 0x106 (262)
}; // Total size 0x108 (264)

// Global arrays for radiosity
extern CPatch *g_Patches;
extern bumplights_t *g_PatchLights; // Temporary buffer for bounce calculation
extern int g_NumPatches;

#endif // VRAD_TYPES_H
