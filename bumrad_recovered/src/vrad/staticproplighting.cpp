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
    
    // TEMPORARY: Just set default lighting for all props
    for (int i = 0; i < numstaticprops; i++)
    {
        StaticProp_t* prop = &g_StaticProps[i];
        
        // Set neutral white lighting
        prop->diffuseModulation[0] = 200;  // B
        prop->diffuseModulation[1] = 200;  // G
        prop->diffuseModulation[2] = 200;  // R
        prop->diffuseModulation[3] = 255;  // A
    }
    
    printf("Static prop lighting completed (using default values).\n");
}

/* void ComputeStaticPropLighting()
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
    Vector lighting(0,0,0);
    int patches_tested = 0, patches_blocked = 0;
    
    for (int j = 0; j < g_NumPatches; j++)
    {
        CPatch* patch = &g_Patches[j];
        
        Vector delta = prop->origin - patch->origin;
        float distSq = delta.LengthSqr();
        float dist = sqrt(distSq);
        
        if (dist < 1.0f) continue;
        
        delta = delta * (1.0f / dist);
        float dot = patch->normal.Dot(delta);
        if (dot <= 0) continue;
        
        patches_tested++;
        
        // Test visibility
        if (!TestLine(patch->origin + patch->normal * 0.1f, prop->origin))
        {
            patches_blocked++;
            continue;
        }
        
        float formFactor = (dot * patch->area) / (M_PI * distSq);
        lighting = lighting + patch->totallight.light[0] * formFactor;
    }
    
    lighting.x = fminf(fmaxf(lighting.x, 0.0f), 255.0f);
    lighting.y = fminf(fmaxf(lighting.y, 0.0f), 255.0f);
    lighting.z = fminf(fmaxf(lighting.z, 0.0f), 255.0f);
    
    prop->lightingOrigin = prop->origin;
    prop->diffuseModulation[0] = (unsigned char)lighting.z;
    prop->diffuseModulation[1] = (unsigned char)lighting.y;
    prop->diffuseModulation[2] = (unsigned char)lighting.x;
    prop->diffuseModulation[3] = 255;
    
    printf("  Prop %d at (%.1f, %.1f, %.1f): tested=%d, blocked=%d, lighting=(%.0f, %.0f, %.0f)\n", 
           i, prop->origin.x, prop->origin.y, prop->origin.z, patches_tested, patches_blocked,
           lighting.x, lighting.y, lighting.z);
}
    
    printf("Static prop lighting completed.\n");
}
 */