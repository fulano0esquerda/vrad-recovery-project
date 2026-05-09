#include "vraddll.h"
#include "vrad.h"
#include "lightmap.h"
#include "threads.h"

static CVRadDLL g_VRadDLL;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CVRadDLL, IVRadDLL, VRAD_INTERFACE_VERSION, g_VRadDLL );
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CVRadDLL, ILaunchableDLL, LAUNCHABLE_DLL_INTERFACE_VERSION, g_VRadDLL );

int CVRadDLL::main( int argc, char **argv )
{
	return VRAD_Main( argc, argv );
}

bool CVRadDLL::Init( char const *pFilename )
{
	VRAD_Init();
	
	// Default options for Portal 2 Bumrad
	do_fast = false;
	g_bLowPriorityThreads = true;
	
	VRAD_LoadBSP( pFilename );
	return true;
}

void CVRadDLL::Release()
{
}

void CVRadDLL::GetBSPInfo( CBSPInfo *pInfo )
{
	// To be implemented as we reconstruct data structures
}

bool CVRadDLL::DoIncrementalLight( char const *pVMFFile )
{
    // Portal 2 VRAD might not support this the same way, but keeping the interface
	return false;
}

bool CVRadDLL::Serialize()
{
	return false;
}

float CVRadDLL::GetPercentComplete()
{
	return (float)g_iCurFace / numfaces;
}

void CVRadDLL::Interrupt()
{
	g_bInterrupt = true;
}
