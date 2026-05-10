#include "vrad.h"
#include "vrad_types.h"
#include "bsp_types.h"
#include "light_entities.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define MAX_STATIC_PROPS 2048

// Light entity globals
vradlight_t g_Lights[MAX_VRAD_LIGHTS];
int g_NumLights = 0;

// ---- Entity Lump Parser ----
// BSP lump 0 is a text block of Quake-style key-value entities:
//   { "classname" "light" "origin" "0 0 64" "_light" "255 255 128 200" ... }

static const char* SkipWhitespace(const char* p)
{
    while (*p && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    return p;
}

static const char* ParseQuotedString(const char* p, char* out, int maxlen)
{
    if (*p != '"') return p;
    p++;
    int i = 0;
    while (*p && *p != '"' && i < maxlen - 1)
    {
        out[i++] = *p++;
    }
    out[i] = '\0';
    if (*p == '"') p++;
    return p;
}

static void ParseVector(const char* str, Vector& v)
{
    v.Init(0, 0, 0);
    sscanf(str, "%f %f %f", &v.x, &v.y, &v.z);
}

// Parse "_light" value: "R G B brightness" or "R G B"
static void ParseLightValue(const char* str, Vector& intensity)
{
    float r = 255, g = 255, b = 255, brightness = 255; // Default brightness 255
    int count = sscanf(str, "%f %f %f %f", &r, &g, &b, &brightness);
    
    // Fix 2: Standard Valve scaling: intensity = (color/255) * (brightness/255) * 255? 
    // Actually, it's usually (color) * (brightness/255).
    float brightnessScale = brightness / 255.0f;
    intensity.x = r * brightnessScale;
    intensity.y = g * brightnessScale;
    intensity.z = b * brightnessScale;
}

// Parse "angles" or "pitch" + main angle to get light direction
static void ParseLightDirection(const char* angles_str, const char* pitch_str, Vector& normal)
{
    float pitch = 0, yaw = 0, roll = 0;
    
    if (angles_str[0])
        sscanf(angles_str, "%f %f %f", &pitch, &yaw, &roll);
    
    // Override pitch if explicit pitch key exists
    if (pitch_str[0])
        pitch = (float)atof(pitch_str);
    
    // Convert angles to direction vector
    float yr = yaw * (float)(M_PI / 180.0);
    float pr = pitch * (float)(M_PI / 180.0);
    
    normal.x = cosf(pr) * cosf(yr);
    normal.y = cosf(pr) * sinf(yr);
    normal.z = sinf(pr);
    normal.NormalizeInPlace();
}

void ParseEntities()
{
    g_NumLights = 0;
    
    char* entityData = (char*)g_LumpData[0];
    if (!entityData || g_BSPHeader.lumps[0].filelen <= 0)
    {
        printf("Warning: No entity lump found.\n");
        return;
    }
    
    int lumpLen = g_BSPHeader.lumps[0].filelen;
    const char* p = entityData;
    const char* end = entityData + lumpLen;
    
    while (p < end)
    {
        p = SkipWhitespace(p);
        if (*p != '{') break;
        p++; // skip '{'
        
        // Temporary storage for this entity's key-values
        char classname[256] = "";
        char origin_str[256] = "";
        char light_str[256] = "";
        char angles_str[256] = "";
        char pitch_str[256] = "";
        char inner_cone_str[256] = "";
        char cone_str[256] = "";
        char constant_attn_str[256] = "";
        char linear_attn_str[256] = "";
        char quadratic_attn_str[256] = "";
        char ambient_str[256] = "";
        char model_str[256] = "";  // ADD THIS
        
        while (p < end)
        {
            p = SkipWhitespace(p);
            if (*p == '}') { p++; break; }
            
            char key[256] = "", value[1024] = "";
            p = ParseQuotedString(p, key, sizeof(key));
            p = SkipWhitespace(p);
            p = ParseQuotedString(p, value, sizeof(value));
            
            if (stricmp(key, "classname") == 0)       strncpy(classname, value, sizeof(classname)-1);
            else if (stricmp(key, "origin") == 0)      strncpy(origin_str, value, sizeof(origin_str)-1);
            else if (stricmp(key, "_light") == 0)      strncpy(light_str, value, sizeof(light_str)-1);
            else if (stricmp(key, "angles") == 0)      strncpy(angles_str, value, sizeof(angles_str)-1);
            else if (stricmp(key, "pitch") == 0)       strncpy(pitch_str, value, sizeof(pitch_str)-1);
            else if (stricmp(key, "_inner_cone") == 0) strncpy(inner_cone_str, value, sizeof(inner_cone_str)-1);
            else if (stricmp(key, "_cone") == 0)       strncpy(cone_str, value, sizeof(cone_str)-1);
            else if (stricmp(key, "_constant_attn") == 0)  strncpy(constant_attn_str, value, sizeof(constant_attn_str)-1);
            else if (stricmp(key, "_linear_attn") == 0)    strncpy(linear_attn_str, value, sizeof(linear_attn_str)-1);
            else if (stricmp(key, "_quadratic_attn") == 0) strncpy(quadratic_attn_str, value, sizeof(quadratic_attn_str)-1);
            else if (stricmp(key, "_ambient") == 0)        strncpy(ambient_str, value, sizeof(ambient_str)-1);
            else if (stricmp(key, "model") == 0)     strncpy(model_str, value, sizeof(model_str)-1);  // ADD THIS
        }
        
        // ===== ADD THIS ENTIRE BLOCK =====
        // Check if this is a prop entity
		if (strcmp(classname, "prop_static") == 0 || strcmp(classname, "prop_dynamic") == 0)
		{
			if (numstaticprops >= MAX_STATIC_PROPS)
			{
				printf("Warning: Too many static props (max %d)\n", MAX_STATIC_PROPS);
				continue;
			}
    
			StaticProp_t* prop = &g_StaticProps[numstaticprops];
			memset(prop, 0, sizeof(StaticProp_t));
    
			ParseVector(origin_str, prop->origin);
			// Don't try to set modelname or dynamic — they don't exist
    
			printf("  Prop (%s) at (%.1f, %.1f, %.1f)\n", 
				classname, prop->origin.x, prop->origin.y, prop->origin.z);
    
			numstaticprops++;
			continue;
		}
        // ===== END ADD =====
        
        // Check if this is a light entity
        if (strncmp(classname, "light", 5) != 0) continue;
        if (strcmp(classname, "light_dynamic") == 0) continue; // skip dynamic lights
        if (g_NumLights >= MAX_VRAD_LIGHTS) continue;
        
        vradlight_t* light = &g_Lights[g_NumLights];
        memset(light, 0, sizeof(vradlight_t));
        
        // Parse origin
        ParseVector(origin_str, light->origin);
        
        // Parse light color/intensity
        if (light_str[0])
            ParseLightValue(light_str, light->intensity);
        else
            light->intensity.Init(300, 300, 300); // default white light

        printf("  Light at (%.1f, %.1f, %.1f): Intensity(%.1f, %.1f, %.1f)\n", 
               light->origin.x, light->origin.y, light->origin.z,
               light->intensity.x, light->intensity.y, light->intensity.z);
        
        // Parse attenuation
        light->constant_attn = constant_attn_str[0] ? (float)atof(constant_attn_str) : 0.0f;
        light->linear_attn = linear_attn_str[0] ? (float)atof(linear_attn_str) : 0.0f;
        light->quadratic_attn = quadratic_attn_str[0] ? (float)atof(quadratic_attn_str) : 0.0f;
        
        // Default attenuation: constant=1 if nothing specified
        if (light->constant_attn < 0.0001f && light->linear_attn < 0.0001f && light->quadratic_attn < 0.0001f)
            light->constant_attn = 1.0f;
        
        if (strcmp(classname, "light") == 0)
        {
            light->type = VRAD_EMIT_POINT;
        }
        else if (strcmp(classname, "light_spot") == 0)
        {
            light->type = VRAD_EMIT_SPOT;
            
            ParseLightDirection(angles_str, pitch_str, light->normal);
            
            float inner_cone = inner_cone_str[0] ? (float)atof(inner_cone_str) : 10.0f;
            float outer_cone = cone_str[0] ? (float)atof(cone_str) : inner_cone;
            if (outer_cone < inner_cone) outer_cone = inner_cone;
            if (inner_cone > 90.0f) inner_cone = 90.0f;
            if (outer_cone > 90.0f) outer_cone = 90.0f;
            
            light->stopdot = cosf(inner_cone * (float)(M_PI / 180.0));
            light->stopdot2 = cosf(outer_cone * (float)(M_PI / 180.0));
        }
        else if (strcmp(classname, "light_environment") == 0)
        {
            // Sun directional light
            light->type = VRAD_EMIT_SKYLIGHT;
            ParseLightDirection(angles_str, pitch_str, light->normal);
            
            g_NumLights++;
            
            // Also create sky ambient light
            if (g_NumLights < MAX_VRAD_LIGHTS)
            {
                vradlight_t* ambient = &g_Lights[g_NumLights];
                memset(ambient, 0, sizeof(vradlight_t));
                ambient->type = VRAD_EMIT_SKYAMBIENT;
                ambient->origin = light->origin;
                
                if (ambient_str[0])
                    ParseLightValue(ambient_str, ambient->intensity);
                else
                {
                    // Default: 50% of sun intensity
                    ambient->intensity = light->intensity * 0.5f;
                }
                ambient->normal = light->normal;
                g_NumLights++;
            }
            continue; // already incremented
        }
        
        g_NumLights++;
    }
    
    printf("Parsed %d light entities.\n", g_NumLights);
    printf("Parsed %d static props.\n", numstaticprops);  // please work
}
dheader_t g_BSPHeader;
void *g_LumpData[HEADER_LUMPS];

// BSP Lump Globals (from bsp_types.h)
dface_t* g_dfaces = NULL;
// int numfaces = 0; // Defined in vrad.cpp
Vector* g_dverts = NULL;
dedge_t* g_dedges = NULL;
int* g_dsurfedges = NULL;
dplane_t* g_dplanes = NULL;
dtexinfo_t* g_texinfo = NULL;
ddispinfo_t* g_dispinfo = NULL;
int numdispinfo = 0;
ddispvert_t* g_dispverts = NULL;
StaticProp_t* g_StaticProps = NULL;  // Keep this declaration
int numstaticprops = 0;

bool VRAD_LoadBSP(char const *pFilename);
void VRAD_SaveBSP(char const *pFilename);
void VRAD_FreeBSP();

bool VRAD_LoadBSP(char const *pFilename)
{
    printf("Loading BSP: %s\n", pFilename);
    
    FILE *f = fopen(pFilename, "rb");
    if (!f)
    {
        printf("Error: Could not open %s\n", pFilename);
        return false;
    }
    
    fread(&g_BSPHeader, sizeof(dheader_t), 1, f);
    
    if (g_BSPHeader.ident != IDBSPHEADER)
    {
        printf("Error: %s is not a VBSP file\n", pFilename);
        fclose(f);
        return false;
    }
    
    printf("BSP Version: %d\n", g_BSPHeader.version);
    
    if (g_BSPHeader.version < 19 || g_BSPHeader.version > 21)
    {
        printf("Warning: BSP version %d may not be fully supported. Continuing...\n", g_BSPHeader.version);
    }
    
    // Load all lumps
    for (int i = 0; i < HEADER_LUMPS; i++)
    {
        lump_t *l = &g_BSPHeader.lumps[i];
        if (l->filelen == 0)
        {
            g_LumpData[i] = NULL;
            continue;
        }
        
        g_LumpData[i] = malloc(l->filelen);
        fseek(f, l->fileofs, SEEK_SET);
        fread(g_LumpData[i], l->filelen, 1, f);
        
        // printf("Loaded Lump %d: %d bytes\n", i, l->filelen);
	
	if (g_StaticProps == NULL)
	{
		g_StaticProps = (StaticProp_t*)malloc(MAX_STATIC_PROPS * sizeof(StaticProp_t));
		numstaticprops = 0;
	}
	
    }
    
    fclose(f);

    // Populate lump globals
    g_dfaces = (dface_t*)g_LumpData[7];
	
    numfaces = g_BSPHeader.lumps[7].filelen / sizeof(dface_t);
    
    g_dverts = (Vector*)g_LumpData[3];
    g_dedges = (dedge_t*)g_LumpData[12];
    g_dsurfedges = (int*)g_LumpData[13];
    g_dplanes = (dplane_t*)g_LumpData[1];
    g_texinfo = (dtexinfo_t*)g_LumpData[6];
    
    g_dispinfo = (ddispinfo_t*)g_LumpData[26];
    numdispinfo = g_BSPHeader.lumps[26].filelen / sizeof(ddispinfo_t);
    g_dispverts = (ddispvert_t*)g_LumpData[33];

// Process GameLump for Static Props
dgamelumpheader_t* gl = (dgamelumpheader_t*)g_LumpData[35];
if (gl && gl->lumpCount > 0)
{
    printf("GameLump has %d sublumps\n", gl->lumpCount);
    
    for (int i = 0; i < gl->lumpCount; i++)
    {
        printf("  Sublump %d: id=0x%x, offset=%d, size=%d\n", 
               i, gl->lump[i].id, gl->lump[i].fileofs, gl->lump[i].filelen);
        
/* if (gl->lump[i].id == 0x73707270) // 'sprp'
{
    printf("Found Static Prop lump (sprp).\n");
    
    // Correct offset: file-absolute minus GameLump start
    int sprp_offset = gl->lump[i].fileofs - g_BSPHeader.lumps[35].fileofs;
    int sprp_size = gl->lump[i].filelen;
    
    char* sprp_data = ((char*)gl) + sprp_offset;
    
    // Skip sprp header (4 bytes version + 4 bytes count = 8 bytes)
    int* version = (int*)sprp_data;
    int* count = (int*)(sprp_data + 4);
    
    printf("  sprp version=%d, count=%d, offset=%d\n", *version, *count, sprp_offset);
    
    // Props start AFTER the 8-byte header
    StaticProp_t* sprp_props = (StaticProp_t*)(sprp_data + 8);
    int prop_count = *count;
    
    if (prop_count > MAX_STATIC_PROPS)
        prop_count = MAX_STATIC_PROPS;
    
    memcpy(g_StaticProps, sprp_props, prop_count * sizeof(StaticProp_t));
    numstaticprops = prop_count;
    
    printf("Loaded %d static props from sprp.\n", numstaticprops);
    break;
} */
    }
}
else
{
    printf("No GameLump found or empty.\n");
}

    printf("BSP loaded successfully. (%d faces, %d displacements)\n", numfaces, numdispinfo);
    
    // Parse light entities from entity lump
    ParseEntities();
    
    return true;
}

void VRAD_FreeBSP()
{
    // Free all lump memory
    for (int i = 0; i < 64; i++)
    {
        if (g_LumpData[i]) free(g_LumpData[i]);
    }
}

void FloatToRGBExp32(const Vector& color, unsigned char* pOut)
{
    // Apply light scale
    Vector scaledColor = color * g_fLightScale;
    
    float maxVal = scaledColor.x;
    if (scaledColor.y > maxVal) maxVal = scaledColor.y;
    if (scaledColor.z > maxVal) maxVal = scaledColor.z;

    if (maxVal <= 1e-6f)
    {
        pOut[0] = pOut[1] = pOut[2] = pOut[3] = 0;
        return;
    }

    int exponent;
    float normalizedMax = frexpf(maxVal, &exponent);
    
    // Valve's RGBExp32 format: val = (r,g,b) * 2^exp / 255
    float scale = 255.0f / powf(2.0f, (float)exponent);
    
    // Fix 2: Test for BGR vs RGB (Swapping x and z)
    pOut[0] = (unsigned char)fminf(fmaxf(scaledColor.z * scale + 0.5f, 0.0f), 255.0f); // B
    pOut[1] = (unsigned char)fminf(fmaxf(scaledColor.y * scale + 0.5f, 0.0f), 255.0f); // G
    pOut[2] = (unsigned char)fminf(fmaxf(scaledColor.x * scale + 0.5f, 0.0f), 255.0f); // R
    pOut[3] = (unsigned char)(signed char)exponent;
}

void CopyLump(int srcLump, int destLump)
{
    if (srcLump < 0 || srcLump >= 64 || destLump < 0 || destLump >= 64) return;
    
    // Free existing dest lump data if any
    if (g_LumpData[destLump])
    {
        free(g_LumpData[destLump]);
        g_LumpData[destLump] = nullptr;
    }
    
    // Copy header
    g_BSPHeader.lumps[destLump] = g_BSPHeader.lumps[srcLump];
    
    // Copy data
    if (g_LumpData[srcLump] && g_BSPHeader.lumps[srcLump].filelen > 0)
    {
        int len = g_BSPHeader.lumps[srcLump].filelen;
        g_LumpData[destLump] = (unsigned char*)malloc(len);
        memcpy(g_LumpData[destLump], g_LumpData[srcLump], len);
    }
}

void VRAD_SaveBSP(char const *pFilename)
{
    printf("Saving BSP to %s...\n", pFilename);
    
    // Lightmap data is already packed into g_LumpData[8] by FinalLightFace().
    
    // Mirror Lighting (LDR) to HDR Lump (53) so Portal 2 HDR mode works
    if (g_LumpData[53]) free(g_LumpData[53]);
    if (g_LumpData[8] && g_BSPHeader.lumps[8].filelen > 0)
    {
        g_LumpData[53] = malloc(g_BSPHeader.lumps[8].filelen);
        memcpy(g_LumpData[53], g_LumpData[8], g_BSPHeader.lumps[8].filelen);
        g_BSPHeader.lumps[53].filelen = g_BSPHeader.lumps[8].filelen;
    }
    
    // Mirror Faces to HDR Faces (58)
    if (g_LumpData[58]) free(g_LumpData[58]);
    if (g_LumpData[7] && g_BSPHeader.lumps[7].filelen > 0)
    {
        g_LumpData[58] = malloc(g_BSPHeader.lumps[7].filelen);
        memcpy(g_LumpData[58], g_LumpData[7], g_BSPHeader.lumps[7].filelen);
        g_BSPHeader.lumps[58].filelen = g_BSPHeader.lumps[7].filelen;
    }
    
    // Mirror Worldlights (15) to HDR Worldlights (54)
    if (g_LumpData[54]) free(g_LumpData[54]);
    if (g_LumpData[15] && g_BSPHeader.lumps[15].filelen > 0)
    {
        g_LumpData[54] = malloc(g_BSPHeader.lumps[15].filelen);
        memcpy(g_LumpData[54], g_LumpData[15], g_BSPHeader.lumps[15].filelen);
        g_BSPHeader.lumps[54].filelen = g_BSPHeader.lumps[15].filelen;
    }
    
    // Recalculate all lump offsets sequentially
    FILE* f = fopen(pFilename, "wb");
    if (!f) { printf("Error: Could not write %s\n", pFilename); return; }
    
    // Recalculate all lump offsets sequentially
    int current_offset = sizeof(dheader_t);
    for (int i = 0; i < HEADER_LUMPS; i++)
    {
        if (g_BSPHeader.lumps[i].filelen > 0 && g_LumpData[i] != NULL)
        {
            int old_ofs = g_BSPHeader.lumps[i].fileofs;
            int new_ofs = current_offset;
            
            // Special handling for Game Lump (35): update internal sub-lump offsets
            if (i == 35)
            {
                dgamelumpheader_t* gl = (dgamelumpheader_t*)g_LumpData[35];
                for (int j = 0; j < gl->lumpCount; j++)
                {
                    // Adjust absolute file offset based on the move of the parent Game Lump
                    gl->lump[j].fileofs = (gl->lump[j].fileofs - old_ofs) + new_ofs;
                }
            }
            
            g_BSPHeader.lumps[i].fileofs = current_offset;
            current_offset += g_BSPHeader.lumps[i].filelen;
            current_offset = (current_offset + 3) & ~3; // Align to 4 bytes
        }
    }
    
	/* // Update GameLump with modified static props before saving
dgamelumpheader_t* gl = (dgamelumpheader_t*)g_LumpData[35];
if (gl && numstaticprops > 0)
{
    for (int i = 0; i < gl->lumpCount; i++)
    {
        if (gl->lump[i].id == 0x73707270) // 'sprp'
        {
            int sprp_offset = gl->lump[i].fileofs - g_BSPHeader.lumps[35].fileofs;
			StaticProp_t* sprp_props = (StaticProp_t*)( ((char*)gl) + sprp_offset );
            
            // Copy modified props back
            int prop_count = (gl->lump[i].filelen / sizeof(StaticProp_t));
            if (prop_count > numstaticprops) prop_count = numstaticprops;
            
            memcpy(sprp_props, g_StaticProps, prop_count * sizeof(StaticProp_t));
            printf("Updated %d props in GameLump sprp.\n", prop_count);
            break;
        }
    }
} */
	
    fwrite(&g_BSPHeader, 1, sizeof(dheader_t), f);
    for (int i = 0; i < HEADER_LUMPS; i++)
    {
        if (g_BSPHeader.lumps[i].filelen > 0 && g_LumpData[i] != NULL)
        {
            fseek(f, g_BSPHeader.lumps[i].fileofs, SEEK_SET);
            fwrite(g_LumpData[i], 1, g_BSPHeader.lumps[i].filelen, f);
        }
    }
    fclose(f);
    
    // Mirror to HDR lumps for Portal 2
    CopyLump(8, 53);
    
    printf("BSP saved successfully.\n");
}
