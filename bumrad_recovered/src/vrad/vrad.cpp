#include "vrad.h"
#include "vrad_types.h"
#include "bsp_types.h"
#include "raytrace.h"
#include "light_entities.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <omp.h>
#include <malloc.h>
#include <math.h>

#ifdef _WIN32
#include <windows.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include <queue>
#include <functional>
#include <vector> 

// Priority queue comparator - sorts by power (max heap)
struct PatchComparator
{
    bool operator()(const std::pair<int, float>& a, const std::pair<int, float>& b) const
    {
        return a.second < b.second;  // Max heap: larger power comes first
    }
};

// Global priority queue
std::priority_queue<std::pair<int, float>, std::vector<std::pair<int, float>>, PatchComparator> g_BrightestPatchQueue;

// Globals implementation
bool do_fast = false;
int g_num_bounces = 2; // Gap 4 fix: default 2 bounces (standard VRAD default)
bool g_bLowPriorityThreads = true;
int numfaces = 0;
int g_iCurFace = 0;
bool g_bInterrupt = false;
float g_sun_angular_extent = 0.0f;
bool g_bBumradAO = false;
bool g_bBumradAO_Internal = false; // DAT_1014721c
bool g_bSoftenCosine = false;
float g_fSoftenCosineAmount = 1.0f;
float g_fLightScale = 2.0f;
void MakePatches();
void BuildBumradAO();
void BasisVectors(const Vector& up, Vector& right, Vector& forward);
// Forward decls
void FinalLightFace();
void BuildFacelights();
void RunBounce(int bounceNum);
void ComputeStaticPropLighting();

// Mapping decompiled FUN_1001dbe0 to C++
void ParseCommandLine(int argc, char **argv)
{
    for (int i = 1; i < argc; i++)
    {
        if (stricmp(argv[i], "-fast") == 0)
        {
            do_fast = true;
            g_num_bounces = 0; // Standard VRAD behavior for -fast
        }
        else if (stricmp(argv[i], "-bounce") == 0)
        {
            if (++i < argc)
            {
                g_num_bounces = atoi(argv[i]);
            }
        }
        else if (stricmp(argv[i], "-sunextent") == 0)
        {
            if (++i < argc)
            {
                g_sun_angular_extent = (float)atof(argv[i]);
            }
        }
        else if (stricmp(argv[i], "-bumrad_ao") == 0)
        {
            g_bBumradAO = true;
        }
        else if (stricmp(argv[i], "-soften_cosine") == 0)
        {
            g_bSoftenCosine = true;
            if (i + 1 < argc && argv[i+1][0] != '-')
            {
                g_fSoftenCosineAmount = (float)atof(argv[++i]);
            }
        }
        else if (stricmp(argv[i], "-lightscale") == 0)
        {
            if (++i < argc)
            {
                g_fLightScale = (float)atof(argv[i]);
            }
        }
        else if (stricmp(argv[i], "-low") == 0)
        {
            g_bLowPriorityThreads = true;
        }
        else if (stricmp(argv[i], "-normal") == 0)
        {
            g_bLowPriorityThreads = false;
        }
        // ... more flags to be added as discovered ...
    }
}

int VRAD_Main(int argc, char **argv)
{
    printf("Bumrad VRAD Recovery Project\n");
    
    VRAD_Init();
    
    ParseCommandLine(argc, argv);
    
#ifdef _WIN32
    if (g_bLowPriorityThreads)
    {
        SetPriorityClass(GetCurrentProcess(), IDLE_PRIORITY_CLASS);
        printf("Set process priority to low (IDLE_PRIORITY_CLASS).\n");
    }
#endif

    // Cap CPU usage to 80% to keep system responsive
    int max_threads = omp_get_max_threads();
    int target_threads = (int)(max_threads * 0.8f);
    if (target_threads < 1) target_threads = 1;
    omp_set_num_threads(target_threads);
    printf("Setting OpenMP threads to %d (Max: %d)\n", target_threads, max_threads);
    
    // In Portal 2 VRAD, the BSP filename is usually the last argument if not specified with -game
    const char *pRawFilename = argv[argc - 1];
    
    // Auto-append .bsp extension if not present (matching real VRAD behavior)
    static char bspPath[1024];
    strncpy(bspPath, pRawFilename, sizeof(bspPath) - 5);
    bspPath[sizeof(bspPath) - 5] = '\0';
    
    size_t len = strlen(bspPath);
    if (len < 4 || stricmp(bspPath + len - 4, ".bsp") != 0)
    {
        strcat(bspPath, ".bsp");
    }
    
    if (!VRAD_LoadBSP(bspPath))
    {
        printf("Error: Failed to load BSP. Aborting.\n");
        return 1;
    }
    
    if (!g_bInterrupt)
    {
        RadWorld_Go();
        VRAD_SaveBSP(bspPath);
    }
    
    VRAD_FreeBSP();
    
    return 0;
}

void VRAD_Init()
{
    // Initialize mathlib and other subsystems
    // AngleVectors initialization, etc.
}

// Global arrays implementation
CPatch *g_Patches = NULL;
bumplights_t *g_PatchLights = NULL;
int g_NumPatches = 0;

// ============================================================================
// Gap 2 Fix: Real BuildFacelights implementation
// For each patch, compute direct light from all parsed light entities
// ============================================================================

// Compute attenuation for a point/spot light at a given distance
static float ComputeAttenuation(const vradlight_t* light, float dist)
{
    float atten = light->constant_attn + 
                  light->linear_attn * dist + 
                  light->quadratic_attn * dist * dist;
    if (atten < 0.0001f) atten = 0.0001f;
    return 1.0f / atten;
}


void BuildFacelights()
{
	printf("Building Facelights (Direct Lighting)...\n");
    
    if (g_NumLights == 0)
    {
        printf("WARNING: No light entities found! Map will be dark.\n");
        return;
    }
    
    // Fix 2: Log first few lights to verify parsing
    for (int i = 0; i < 5 && i < g_NumLights; i++)
    {
        printf("Light %d: type=%d, intensity=(%.1f, %.1f, %.1f)\n", 
               i, g_Lights[i].type, g_Lights[i].intensity.x, g_Lights[i].intensity.y, g_Lights[i].intensity.z);
    }
    
    int patchesLit = 0;
    
    #pragma omp parallel for schedule(dynamic, 100)
    for (int i = 0; i < g_NumPatches; i++)
    {
        CPatch* patch = &g_Patches[i];
        bool wasLit = false;
        
        for (int j = 0; j < g_NumLights; j++)
        {
            const vradlight_t* light = &g_Lights[j];
            
            if (light->type == VRAD_EMIT_SKYAMBIENT)
            {
                // Sky ambient: uniform light from all directions above the surface
                // Apply a hemisphere average factor
                float ambientFactor = 0.5f; // half-hemisphere average
                
                for (int b = 0; b < 4; b++)
                {
                    // Sky ambient contributes to all basis directions equally
                    // scaled by how much that basis faces upward
                    float basisUp = patch->basis[b].z * 0.5f + 0.5f; // remap -1..1 to 0..1
                    Vector contribution = light->intensity * (ambientFactor * basisUp);
                    g_PatchLights[i].light[b] = g_PatchLights[i].light[b] + contribution;
                }
                wasLit = true;
                continue;
            }
            
            if (light->type == VRAD_EMIT_SKYLIGHT)
            {
                // Directional sun light
                // Check if patch normal faces the sun at all
                float sunDot = patch->normal.Dot(light->normal * -1.0f);
                if (sunDot <= 0) continue;
                
                // Fix 4: Add jittering to prevent patterns, but keep it small to avoid edge artifacts
                unsigned int seed = (unsigned int)i * 1337U + (unsigned int)j;
                float rx = ((float)(seed % 100) / 100.0f - 0.5f) * 2.0f;
                float ry = ((float)((seed/100) % 100) / 100.0f - 0.5f) * 2.0f;
                Vector jitter = (patch->basis[1] * rx + patch->basis[2] * ry) * 0.05f;
                
                // Trace shadow ray in sun direction - use 0.5 offset for better robustness
                Vector sunEnd = patch->origin + light->normal * -10000.0f;
                Vector sunDir = light->normal * -1.0f;  // Direction TO the sun
				Vector sunRayEnd = patch->origin + sunDir * 10000.0f;
				if (!TestLine(patch->origin + patch->normal * 0.5f, sunRayEnd, patch->faceNumber))
					continue;
                
                // Accumulate for each bump basis direction
                for (int b = 0; b < 4; b++)
                {
                    float dot = patch->basis[b].Dot(light->normal * -1.0f);
                    if (dot <= 0) continue;
                    
                    Vector contribution = light->intensity * dot;
                    g_PatchLights[i].light[b] = g_PatchLights[i].light[b] + contribution;
                }
                wasLit = true;
                continue;
            }
            
            // Point lights and spot lights
            Vector delta = light->origin - patch->origin;
            float distSq = delta.LengthSqr();
            float dist = sqrtf(distSq);
            
            if (dist < 1.0f) continue;
            
            Vector dir = delta * (1.0f / dist);
            
            // Check if patch faces the light
            float faceDot = patch->normal.Dot(dir);
            if (faceDot <= 0) continue;
            
            // Spot light cone check
            float spotMult = 1.0f;
            if (light->type == VRAD_EMIT_SPOT)
            {
                float lightDot = dir.Dot(light->normal * -1.0f);
                if (lightDot < light->stopdot2) continue; // outside outer cone
                
                if (lightDot < light->stopdot)
                {
                    // In the falloff fringe between inner and outer cone
                    float range = light->stopdot - light->stopdot2;
                    if (range > 0.0001f)
                        spotMult = (lightDot - light->stopdot2) / range;
                    else
                        spotMult = 0.0f;
                }
            }
            
            // Attenuation
            float falloff = ComputeAttenuation(light, dist);
            
            // Visibility test - use 0.5 offset for better robustness
            unsigned int seed = (unsigned int)i * 7331U + (unsigned int)j;
            float rx = ((float)(seed % 100) / 100.0f - 0.5f) * 2.0f;
            float ry = ((float)((seed/100) % 100) / 100.0f - 0.5f) * 2.0f;
            Vector jitter = (patch->basis[1] * rx + patch->basis[2] * ry) * 0.05f;

            if (!TestLine(patch->origin + patch->normal * 0.5f + jitter, light->origin, patch->faceNumber))
                continue; // occluded
            
            // Accumulate light for each bump basis direction
            for (int b = 0; b < 4; b++)
            {
                float dot = patch->basis[b].Dot(dir);
                if (dot <= 0) continue;
                
                Vector contribution = light->intensity * (dot * falloff * spotMult);
                patch->totallight.light[b] = patch->totallight.light[b] + contribution;
            }
            wasLit = true;
        }
        
        if (wasLit) patchesLit++;
    }
    
    printf("Direct lighting: %d / %d patches received light.\n", patchesLit, g_NumPatches);
}

// ============================================================================
// Gap 5 Fix: FinalLightFace now packs patch light data into the lightmap buffer
// ============================================================================


// Forward declaration from bsp_loader.cpp
void FloatToRGBExp32(const Vector& color, unsigned char* pOut);

void FinalLightFace()
{
    printf("FinalLightFace (Allocating and packing lightmaps)...\n");
    
    // Pass 1: Calculate total lightmap size and assign offsets
    int current_lightofs = 0;
    
    for (int i = 0; i < numfaces; i++)
    {
        dface_t* f = &g_dfaces[i];
        
        // Ensure the face has a light style if we're going to light it
        // If it's completely unlit (all styles 255), we give it style 0
        if (f->styles[0] == 255) f->styles[0] = 0;

        int numStyles = 0;
        for (int s = 0; s < 4; s++)
        {
            if (f->styles[s] != 255) numStyles++;
        }
        
        if (numStyles == 0)
        {
            f->lightofs = -1;
            continue;
        }
        
        int width = f->LightmapTextureSizeInLuxels[0] + 1;
        int height = f->LightmapTextureSizeInLuxels[1] + 1;
        int luxelCount = width * height;
        
        // Check if the face is bumped
        int numSamples = (g_texinfo[f->texinfo].flags & SURF_BUMPLIGHT) ? 4 : 1;

        // bytes per luxel = numStyles * numSamples * 4 bytes (RGBExp32)
        int sizeInBytes = luxelCount * numStyles * numSamples * 4;
        
        f->lightofs = current_lightofs;
        current_lightofs += sizeInBytes;
    }
    
    printf("Total lightmap size: %d bytes\n", current_lightofs);
    
    if (g_LumpData[8]) free(g_LumpData[8]);
    
    if (current_lightofs <= 0)
    {
        g_LumpData[8] = NULL;
        g_BSPHeader.lumps[8].filelen = 0;
        return;
    }
    
    g_LumpData[8] = malloc(current_lightofs);
    memset(g_LumpData[8], 0, current_lightofs);
    g_BSPHeader.lumps[8].filelen = current_lightofs;
    
    // Pass 2: Pack patch light data into the lightmap buffer
    int facesWritten = 0;
    
    for (int i = 0; i < numfaces; i++)
    {
        dface_t* f = &g_dfaces[i];
        if (f->lightofs == -1) continue;
        
        unsigned char* pLightmap = (unsigned char*)g_LumpData[8] + f->lightofs;
        
        int width = f->LightmapTextureSizeInLuxels[0] + 1;
        int height = f->LightmapTextureSizeInLuxels[1] + 1;
        int luxelCount = width * height;
        
        // Collect patches for this face in correct order
        // Patches were linked in reverse, so we need to reverse them
        int patchCount = 0;
        for (int p = g_FacePatches[i]; p != -1; p = g_Patches[p].nextpatch)
            patchCount++;
        
        if (patchCount == 0)
        {
            // No patches — write black (already zeroed)
            continue;
        }
        
        // Build array of patches in correct order (they are already in order in the list)
        CPatch** facePatches = (CPatch**)malloc(patchCount * sizeof(CPatch*));
        int idx = 0;
        for (int p = g_FacePatches[i]; p != -1; p = g_Patches[p].nextpatch)
        {
            if (idx < patchCount)
                facePatches[idx++] = &g_Patches[p];
        }
        
        int numSamples = (g_texinfo[f->texinfo].flags & SURF_BUMPLIGHT) ? 4 : 1;
        
        unsigned char* pStyleLightmap = pLightmap;
        for (int s = 0; s < 4; s++)
        {
            if (f->styles[s] == 255) continue;

            // Write each patch's light into the lightmap
            // Layout: Source engine expects all luxels for bump 0, THEN all luxels for bump 1, etc.
            int numToWrite = (patchCount < luxelCount) ? patchCount : luxelCount;
            
            for (int b = 0; b < numSamples; b++)
            {
                unsigned char* pBumpOut = pStyleLightmap + (b * luxelCount * 4);
                
                for (int j = 0; j < numToWrite; j++)
                {
                    Vector& color = facePatches[j]->totallight.light[b];
                    FloatToRGBExp32(color, pBumpOut + (j * 4));
                }
                
                // If we have fewer patches than luxels, fill remaining with average
                if (numToWrite > 0 && numToWrite < luxelCount)
                {
                    Vector avgLight(0,0,0);
                    for (int j = 0; j < numToWrite; j++)
                    {
                        avgLight = avgLight + facePatches[j]->totallight.light[b];
                    }
                    avgLight = avgLight * (1.0f / (float)numToWrite);
                    
                    for (int j = numToWrite; j < luxelCount; j++)
                        FloatToRGBExp32(avgLight, pBumpOut + (j * 4));
                }
            }
            
            pStyleLightmap += luxelCount * numSamples * 4;
        }
        
        free(facePatches);
        facesWritten++;
    }
    
    printf("Packed lightmaps for %d faces.\n", facesWritten);
}

void RunBounce(int bounceNum)
{
    printf("Progressive Bounce %d:\n", bounceNum);
    
    // Clear received light for this bounce
    for (int i = 0; i < g_NumPatches; i++)
        g_Patches[i].directlight.Init(0,0,0);
    
    // Build initial priority queue from current patch lights
    while (!g_BrightestPatchQueue.empty())
        g_BrightestPatchQueue.pop();
    
    float initialTotalPower = 0.0f;
    for (int i = 0; i < g_NumPatches; i++)
    {
        Vector& light = g_PatchLights[i].light[0];
        float power = (light.x + light.y + light.z) / 3.0f * g_Patches[i].area;
        initialTotalPower += power;
        g_BrightestPatchQueue.push(std::make_pair(i, power));
    }
    
    printf("  Initial unshot power: %.3e\n", initialTotalPower);
    const float CONVERGENCE_THRESHOLD = 0.01f;
    
    int shots = 0;
    
    // ===== DEBUG CODE STARTS HERE =====
    printf("  Debug: Queue contents (first 5 patches):\n");
    auto tempQueue = g_BrightestPatchQueue;  // Copy the queue
    int debugCount = 0;
    while (!tempQueue.empty() && debugCount < 5)
    {
        auto topPair = tempQueue.top();
        tempQueue.pop();
        printf("    Patch %d: queued power = %.3e\n", topPair.first, topPair.second);
        debugCount++;
    }
    printf("  Debug: Queue size = %d\n", (int)g_BrightestPatchQueue.size());
    // ===== DEBUG CODE ENDS HERE =====
    
    // Shooting loop - pop from priority queue instead of scanning
    while (!g_BrightestPatchQueue.empty() && shots < 10000)
    {
        // Pop brightest patch
        auto topPair = g_BrightestPatchQueue.top();
        g_BrightestPatchQueue.pop();
        
        int shooterIdx = topPair.first;
        float shooterPower = topPair.second;
        
        // FIRST: Double-check this patch still has light (might be stale queue entry)
        Vector& shooterLight = g_PatchLights[shooterIdx].light[0];
        float actualPower = (shooterLight.x + shooterLight.y + shooterLight.z) / 3.0f * g_Patches[shooterIdx].area;
        
        if (actualPower < 1e-9f)
            continue;  // Skip if already shot (stale entry)
        
        // ===== ADDITIONAL DEBUG (first iteration only) =====
        if (shots == 0)
        {
            printf("  Debug: First patch popped: idx=%d, queued_power=%.3e, actual_power=%.3e, threshold=%.3e\n", 
                   shooterIdx, shooterPower, actualPower, initialTotalPower * CONVERGENCE_THRESHOLD);
        }
        // ===== END ADDITIONAL DEBUG =====
        
        CPatch* shooter = &g_Patches[shooterIdx];
        Vector shooterLightCopy = shooterLight;
        
        // Shoot to all other patches (parallelized)
        #pragma omp parallel for schedule(dynamic, 256)
        for (int receiverIdx = 0; receiverIdx < g_NumPatches; receiverIdx++)
        {
            if (shooterIdx == receiverIdx) continue;
            
            CPatch* receiver = &g_Patches[receiverIdx];
            
            // Distance/orientation culling
            Vector delta = receiver->origin - shooter->origin;
            float distSq = delta.LengthSqr();
            if (distSq < 0.1f || distSq > (300.0f * 300.0f)) continue;
            
            float dist = sqrtf(distSq);
            Vector dir = delta * (1.0f / dist);
            
            float dotShooter = shooter->normal.Dot(dir);
            if (dotShooter <= 0.001f) continue;
            
            float dotReceiver = receiver->normal.Dot(dir * -1.0f);
            if (dotReceiver <= 0.001f) continue;
            
            float weight = (dotReceiver * receiver->area) / (M_PI * distSq);
            if (weight < 1e-9f) continue;
            
            // Visibility test
            if (TestLine(shooter->origin + shooter->normal * 0.5f, 
                         receiver->origin + receiver->normal * 0.5f, 
                         shooter->faceNumber))
            {
                Vector baseContribution = shooterLightCopy * (weight * 0.5f);
                
                for (int b = 0; b < 4; b++)
                {
                    float dot = dir.Dot(receiver->basis[b]);
                    if (dot > 0)
                    {
                        if (g_bSoftenCosine)
                            dot = powf(dot, g_fSoftenCosineAmount);
                        
                        Vector contribution = baseContribution * dot;
                        g_Patches[receiverIdx].totallight.light[b] = 
                            g_Patches[receiverIdx].totallight.light[b] + contribution;
                        
                        if (b == 0)
                            g_Patches[receiverIdx].directlight = 
                                g_Patches[receiverIdx].directlight + contribution;
                    }
                }
            }
        }
        
        // Mark as shot - zero out this patch's light
        g_PatchLights[shooterIdx].light[0].Init(0, 0, 0);
        shots++;
        
        if (shots % 1000 == 0)
            printf("  Shot %d patches\n", shots);
    }
    
    printf("  Total shots: %d\n", shots);
    
    // Move gathered light to shooting buffer for next bounce
    for (int i = 0; i < g_NumPatches; i++)
        g_PatchLights[i].light[0] = g_Patches[i].directlight;
}

bool RadWorld_Go()
{
    printf("Starting radiosity solver...\n");
    
    MakePatches();
    BuildRayTraceStructure();
    
    // Allocate shooting patch lights
    g_PatchLights = (bumplights_t*)malloc(g_NumPatches * sizeof(bumplights_t));
    memset(g_PatchLights, 0, g_NumPatches * sizeof(bumplights_t));
    
    BuildFacelights();
    
    // Fix: Initialize the radiosity shooting buffer with direct light
    // Otherwise, the first bounce gathers from black patches (Face Isolation bug)
    for (int i = 0; i < g_NumPatches; i++)
    {
        g_PatchLights[i].light[0] = g_Patches[i].totallight.light[0];
    }

    if (g_bBumradAO)
    {
        BuildBumradAO();
    }
    
    
    for (int bounce = 1; bounce <= g_num_bounces; bounce++)
    {
        RunBounce(bounce);
    }
    
    // totallight already contains direct + all bounces from ExecuteRadiosity
    
    FinalLightFace();
    // Gap Fix: Populate LUMP_WORLDLIGHTS (15) and LUMP_WORLDLIGHTS_HDR (54)
    // This allows the engine to know about the light sources for dynamic objects.
    int worldLightSize = g_NumLights * sizeof(dworldlight_t);
    if (g_LumpData[15]) free(g_LumpData[15]);
    g_LumpData[15] = malloc(worldLightSize);
    
    dworldlight_t* pWL = (dworldlight_t*)g_LumpData[15];
    for (int i = 0; i < g_NumLights; i++)
    {
        memset(&pWL[i], 0, sizeof(dworldlight_t));
        pWL[i].origin = g_Lights[i].origin;
        pWL[i].intensity = g_Lights[i].intensity;
        pWL[i].normal = g_Lights[i].normal;
        
        // Map types: VRAD types -> Source emittype_t
        if (g_Lights[i].type == VRAD_EMIT_POINT) pWL[i].type = emit_point;
        else if (g_Lights[i].type == VRAD_EMIT_SPOT) pWL[i].type = emit_spotlight;
        else if (g_Lights[i].type == VRAD_EMIT_SKYLIGHT) pWL[i].type = emit_skylight;
        else if (g_Lights[i].type == VRAD_EMIT_SKYAMBIENT) pWL[i].type = emit_skyambient;
        else if (g_Lights[i].type == VRAD_EMIT_SURFACE) pWL[i].type = emit_surface;
        
        pWL[i].stopdot = g_Lights[i].stopdot;
        pWL[i].stopdot2 = g_Lights[i].stopdot2;
        pWL[i].constant_attn = g_Lights[i].constant_attn;
        pWL[i].linear_attn = g_Lights[i].linear_attn;
        pWL[i].quadratic_attn = g_Lights[i].quadratic_attn;
        pWL[i].radius = g_Lights[i].radius;
    }
    
    g_BSPHeader.lumps[15].filelen = worldLightSize;
    
    ComputeStaticPropLighting();
    
    return true;
}



void BuildBumradAO()
{
    printf("Building Bumrad AO (Per-Basis)...\n");
    
    #pragma omp parallel for schedule(dynamic, 64)
    for (int i = 0; i < g_NumPatches; i++)
    {
        CPatch* patch = &g_Patches[i];
        float visibility[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        int numSamples = 128;
        
        // Setup local basis for the patch
        Vector up = patch->normal;
        Vector right, forward;
        BasisVectors(up, right, forward);
        
        for (int s = 0; s < numSamples; s++)
        {
            float u = (float)s / (float)numSamples;
            // Use unsigned math to prevent overflow and NaNs
            unsigned int seed = (unsigned int)s * 1566083941U + (unsigned int)i;
            float v = (float)(seed % 1000000) / 1000000.0f;
            
            float phi = 2.0f * M_PI * u;
            float cosTheta = sqrtf(fminf(fmaxf(v, 0.0f), 1.0f));
            float sinTheta = sqrtf(fminf(fmaxf(1.0f - v, 0.0f), 1.0f));
            
            Vector localDir(cosf(phi) * sinTheta, sinf(phi) * sinTheta, cosTheta);
            Vector worldDir = right * localDir.x + forward * localDir.y + up * localDir.z;
            
            // Check if this ray is blocked
            if (TestLine(patch->origin + patch->normal * 0.5f, patch->origin + worldDir * 500.0f, patch->faceNumber))
            {
                // Accumulate visibility for each bump basis direction
                for (int b = 0; b < 4; b++)
                {
                    float dot = worldDir.Dot(patch->basis[b]);
                    if (dot > 0) visibility[b] += dot;
                }
            }
        }
        
        // Apply per-basis AO
        for (int b = 0; b < 4; b++)
        {
            // Normalize AO factor. 
            // Flat normal (index 3) has a different hemisphere integral than bump vectors (0,1,2)
            float norm = (b == 3) ? 0.66f : 0.5f;
            float aoFactor = (visibility[b] / (float)numSamples) / norm;
            
            // Soften the AO effect so it never goes completely black
            aoFactor = 0.4f + 0.6f * fminf(aoFactor, 1.0f);
            
            patch->totallight.light[b] = patch->totallight.light[b] * aoFactor;
        }
    }
    
    printf("AO Pass Completed.\n");
}

void BasisVectors(const Vector& up, Vector& right, Vector& forward)
{
    if (fabs(up.x) < 0.9f)
        right = CrossProduct(up, Vector(1,0,0));
    else
        right = CrossProduct(up, Vector(0,1,0));
        
    right.NormalizeInPlace();
    forward = CrossProduct(up, right);
    forward.NormalizeInPlace();
}

int main(int argc, char **argv)
{
    return VRAD_Main(argc, argv);
}
