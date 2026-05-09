# Bumrad Function Mapping

This document maps Ghidra offsets to recovered C++ functions.

| Ghidra Address | Decompiled Name | Recovered Function | Description |
|----------------|-----------------|--------------------|-------------|
| 10022740       | FUN_10022740    | `VRAD_Main`        | Main entry point for the compiler |
| 10040c90       | FUN_10040c90    | `VRAD_LoadBSP`     | Loads BSP file and lumps |
| 10021f60       | FUN_10021f60    | `RadWorld_Go`      | Main radiosity passes orchestrator |
| 10020100       | FUN_10020100    | `RunBounce`        | Single bounce iteration loop |
| 1001f320       | FUN_1001f320    | `ExecuteRadiosity` | Core 4-way solver logic |
| 1001cd90       | FUN_1001cd90    | `MakeTransfer`     | Geometric transfer calculation |
| 10014800       | FUN_10014800    | `BuildBumradAO`    | AO lighting pass entry point |
| 1000faf0       | FUN_1000faf0    | `ProcessFaceAO`    | Per-face AO accumulation |
| 1007d890       | FUN_1007d890    | `stricmp` wrapper  | Command line flag comparison |
| 1527cdca       | DAT_1527cdca    | `g_bBumradAO`      | Ambient Occlusion enabled flag |
| 1014721c       | DAT_1014721c    | `g_bAO_Internal`   | Enables Monte Carlo sampling loop |
| 11292650       | DAT_11292650    | `g_dfaces`         | Pointer to the Faces array (56 bytes/struct) |
| 13463628       | DAT_13463628    | `numfaces`         | Total number of faces in the BSP |
| 11b4e5e8       | DAT_11b4e5e8    | `g_faces_copy`     | Working copy of the faces lump |

## BSP Lump Pointers (Portal 2 v21)
- **Faces (Lump 7):** `DAT_130c3618` (Original), `DAT_11292650` (Active)
- **Edges (Lump 8):** `DAT_13b0af74`
- **Surfedges (Lump 13?):** `DAT_10130278`
- **Vertices (Lump 3):** `DAT_11ecf5f0` (Likely)
- **TexInfo (Lump 6):** `DAT_11a4ddd8` (Likely)

## Identified Features
- **-bumrad_ao**: Sets `DAT_1527cdca`. Triggers AO passes in `RadWorld_Go`.
- **-soften_cosine**: Likely modifies light falloff or basis distribution.
