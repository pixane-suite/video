@echo off
rem Vulkan (en-têtes, chargeur, shaderc/glslc) pour compiler whisper.cpp avec la carte graphique
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set VCPKG_DISABLE_METRICS=1
set VCPKG_DEFAULT_BINARY_CACHE=D:\dev-pixane\vcpkg-cache
cd /d D:\dev-pixane\deps-ia
D:\dev-pixane\vcpkg\vcpkg.exe install --triplet x64-windows --x-install-root=D:\dev-pixane\deps-ia\vcpkg_installed || exit /b 2
echo DEPS IA OK
