#ifndef VRAD_RECOVERED_H
#define VRAD_RECOVERED_H

#include "mathlib/vector.h"

// VRAD Globals
extern bool do_fast;
extern int g_num_bounces;
extern bool g_bLowPriorityThreads;
extern int numfaces;
extern int g_iCurFace;
extern bool g_bInterrupt;
extern int* g_FacePatches;
extern bool g_bBumradAO;
extern bool g_bSoftenCosine;
extern float g_fSoftenCosineAmount;
extern float g_fLightScale;

// Function prototypes
int VRAD_Main(int argc, char **argv);
void VRAD_Init();
bool VRAD_LoadBSP(char const *pFilename);
void VRAD_SaveBSP(char const *pFilename);
void VRAD_FreeBSP();
bool RadWorld_Go();
void ExecuteRadiosity(int patchNum);
void MakePatches();
void BuildRayTraceStructure();

#endif // VRAD_RECOVERED_H
