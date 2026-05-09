@echo off
set VCVARS="C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat"
call %VCVARS% x64
set CFLAGS=/EHsc /W3 /std:c++17 /D_CRT_SECURE_NO_WARNINGS /I.\bumrad_recovered\src\vrad /I.\bumrad_recovered\src\public /I.\bumrad_recovered\src\public\mathlib /c

echo Compiling mathlib...
cl.exe %CFLAGS% bumrad_recovered\src\mathlib\mathlib_base.cpp

echo Compiling vrad...
cl.exe %CFLAGS% bumrad_recovered\src\vrad\vrad.cpp

echo Compiling geometry...
cl.exe %CFLAGS% bumrad_recovered\src\vrad\geometry.cpp

echo Compiling bsp_loader...
cl.exe %CFLAGS% bumrad_recovered\src\vrad\bsp_loader.cpp

echo Compiling raytrace...
cl.exe %CFLAGS% bumrad_recovered\src\vrad\raytrace.cpp

echo Compiling staticproplighting...
cl.exe %CFLAGS% bumrad_recovered\src\vrad\staticproplighting.cpp

echo Linking...
link.exe /OUT:vrad_recovered.exe vrad.obj geometry.obj bsp_loader.obj raytrace.obj staticproplighting.obj mathlib_base.obj

echo Done!
