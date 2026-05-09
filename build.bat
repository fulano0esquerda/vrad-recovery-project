@echo off
set VCVARS="C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat"
set INCLUDE_PATH=/I.\bumrad_recovered\src\vrad /I.\bumrad_recovered\src\public /I.\bumrad_recovered\src\public\mathlib

echo Setting up environment...
call %VCVARS% x64

echo Building Bumrad Recovery Project...

cl.exe /EHsc /O2 /W3 /std:c++17 /openmp /D_CRT_SECURE_NO_WARNINGS %INCLUDE_PATH% ^
    bumrad_recovered\src\vrad\vrad.cpp ^
    bumrad_recovered\src\vrad\geometry.cpp ^
    bumrad_recovered\src\vrad\bsp_loader.cpp ^
    bumrad_recovered\src\vrad\raytrace.cpp ^
    bumrad_recovered\src\vrad\staticproplighting.cpp ^
    bumrad_recovered\src\mathlib\mathlib_base.cpp ^
    /Fe:vrad_recovered.exe

if %ERRORLEVEL% EQU 0 (
    echo Build Successful! vrad_recovered.exe created.
) else (
    echo Build Failed with error %ERRORLEVEL%
)
