#ifndef BSP_TYPES_H
#define BSP_TYPES_H

#include "mathlib/vector.h"

#define IDBSPHEADER (('P'<<24)+('S'<<16)+('B'<<8)+'V')
#define HEADER_LUMPS 64

struct lump_t
{
	int		fileofs, filelen;
	int		version;
	int		uncompressedSize;
};

#define SURF_BUMPLIGHT 0x0800

struct dheader_t
{
	int			ident;
	int			version;
	lump_t		lumps[HEADER_LUMPS];
	int			mapRevision;
};

struct dface_t
{
    unsigned short  planenum;
    unsigned char   side;
    unsigned char   onnode;
    int             firstedge;
    short           numedges;
    short           texinfo;
    short           dispinfo;
    short           surfaceinfo;
    unsigned char   styles[4];
    int             lightofs;
    float           area;
    int             LightmapTextureMinsInLuxels[2];
    int             LightmapTextureSizeInLuxels[2];
    int             origFace;
    unsigned short  numprims;
    unsigned short  firstprim;
    unsigned int    firstleaf;
};

struct dedge_t
{
    unsigned short  v[2];
};

struct dplane_t
{
    Vector  normal;
    float   dist;
    int     type;
};

struct dtexinfo_t
{
    float   textureVecsTexelsPerWorldUnits[2][4];
    float   lightmapVecsLuxelsPerWorldUnits[2][4];
    int     flags;
    int     texdata;
};

struct dtexdata_t
{
    Vector  reflectivity;
    int     nameStringTableID;
    int     width, height;
    int     view_width, view_height;
};

struct ddispinfo_t
{
    Vector          startPos;
    int             dispVertStart;
    int             dispTriStart;
    int             power;
    int             minTess;
    float           smoothingAngle;
    int             contents;
    unsigned short  mapFace;
    int             lightmapAlphaStart;
    int             lightmapSamplePositionStart;
    // ... padding to 176 bytes
    unsigned char   pad[84];
};

struct ddispvert_t
{
    Vector  vec;
    float   dist;
    float   alpha;
};

// GameLump / Static Props
struct dgamelump_t
{
    int             id;
    unsigned short  flags;
    unsigned short  version;
    int             fileofs;
    int             filelen;
};

struct dgamelumpheader_t
{
    int             lumpCount;
    dgamelump_t     lump[1]; // Flexible array
};

struct StaticProp_t
{
    Vector          origin;
    Vector          angles;
    unsigned short  dictIdx;
    unsigned short  firstLeaf;
    unsigned short  leafCount;
    unsigned char   solid;
    unsigned char   flags;
    int             skin;
    float           fadeMinDist;
    float           fadeMaxDist;
    Vector          lightingOrigin;
    float           forcedFadeScale;
    unsigned char   minCPULevel, maxCPULevel;
    unsigned char   minGPULevel, maxGPULevel;
    unsigned char   diffuseModulation[4];
    bool            disableShadows;
    // ... padding
};

enum emittype_t
{
    emit_surface,
    emit_point,
    emit_spotlight,
    emit_skylight,
    emit_quakelight,
    emit_skyambient
};

struct dworldlight_t
{
    Vector      origin;
    Vector      intensity;
    Vector      normal;
    int         cluster;
    emittype_t  type;
    int         style;
    float       stopdot;
    float       stopdot2;
    float       exponent;
    float       radius;
    float       constant_attn;
    float       linear_attn;
    float       quadratic_attn;
    int         flags;
    int         texinfo;
    int         owner;
};

// Globals from decompilation
extern dface_t* g_dfaces;
extern int numfaces;
extern Vector* g_dverts;
extern dedge_t* g_dedges;
extern int* g_dsurfedges;
extern dplane_t* g_dplanes;
extern dtexinfo_t* g_texinfo;
extern ddispinfo_t* g_dispinfo;
extern int numdispinfo;
extern ddispvert_t* g_dispverts;
extern StaticProp_t* g_StaticProps;
extern int numstaticprops;

extern dheader_t g_BSPHeader;
extern void *g_LumpData[HEADER_LUMPS];

#endif // BSP_TYPES_H
