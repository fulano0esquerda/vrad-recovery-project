# Bumrad Recovered — VRAD DLL Reconstruction

This directory contains the reconstructed source code for the custom Portal 2 VRAD compiler DLL.

## Approach
We use the Source SDK 2013 VRAD as a baseline and apply identified custom modifications
from the Ghidra decompilation output.

## Directory Structure
```
bumrad_recovered/
├── analysis/              # Analysis scripts and reports
│   ├── analyze_decompiled.py
│   ├── analysis_report.txt
│   └── function_catalog.json
├── src/                   # Reconstructed source code
│   ├── vrad/              # Core VRAD (from SDK + mods)
│   ├── mathlib/           # Math library
│   ├── public/            # Public headers
│   └── tier0/             # Tier0 support
├── tests/                 # Unit tests
└── docs/                  # Reconstruction notes
```

## Build Requirements
- Visual Studio 2013 (or compatible MSVC)
- 32-bit x86 target
- Source SDK 2013 headers
