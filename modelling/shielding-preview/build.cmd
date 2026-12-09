@echo off
rem preview.cpp and the client's own h9_shielding_calc.h to preview.wasm, with the emsdk of the sources. Again after every change of either.
setlocal
cd /d "%~dp0"
set "EM_CONFIG=%~dp0..\..\emsdk\.emscripten"
..\..\emsdk\upstream\emscripten\em++.exe preview.cpp -O2 -std=c++17 -fno-exceptions -fno-rtti --no-entry -sSTANDALONE_WASM -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864 -o preview.wasm
