#include "vrad.h"
#include "bsp_types.h"
#include "vrad_types.h"
#include "raytrace.h"
#include <stdio.h>

void ComputeStaticPropLighting()
{
    printf("Computing static prop lighting...\n");
    
    if (numstaticprops == 0)
    {
        printf("No static props found.\n");
        return;
    }
    
    for (int i = 0; i < numstaticprops; i++)
    {
        StaticProp_t* prop = &g_StaticProps[i];
        
        // Calculate lighting at prop origin
        Vector lighting(0,0,0);
        
        // 1. Direct light from patches (Radiosity)
        for (int j = 0; j < g_NumPatches; j++)
        {
            CPatch* patch = &g_Patches[j];
            
            Vector delta = prop->origin - patch->origin;
            float distSq = delta.LengthSqr();
            float dist = sqrt(distSq);
            
            if (dist < 1.0f) continue;
            
            delta = delta * (1.0f / dist);
            
            // Backface cull from patch
            float dot = patch->normal.Dot(delta);
            if (dot <= 0) continue;
            
            // Visibility test
            if (!TestLine(patch->origin + patch->normal * 0.1f, prop->origin))
                continue;
                
            // Form factor: (cosTheta * patchArea) / (PI * dist^2)
            float formFactor = (dot * patch->area) / (M_PI * distSq);
            
            lighting = lighting + patch->totallight.light[0] * formFactor;
        }
        
        // 2. TODO: Store lighting back into prop structure
        // In a real VRAD, this is written to the GameLump 'sprp' section.
    }
    
    printf("Static prop lighting completed.\n");
}
