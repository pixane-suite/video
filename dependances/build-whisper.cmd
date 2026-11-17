@echo off
rem Compile whisper.cpp 1.9.5 (MIT) avec Vulkan (carte graphique) pour les sous-titres automatiques
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set V=D:\dev-pixane\deps-ia\vcpkg_installed\x64-windows
cmake -S D:\dev-pixane\whisper-src -B D:\dev-pixane\whisper-build -G Ninja ^
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=D:\dev-pixane\whisper -DCMAKE_PREFIX_PATH=%V% ^
  -DBUILD_SHARED_LIBS=ON -DWHISPER_BUILD_EXAMPLES=OFF -DWHISPER_BUILD_TESTS=OFF -DWHISPER_BUILD_SERVER=OFF ^
  -DGGML_VULKAN=ON -DGGML_NATIVE=OFF -DGGML_BACKEND_DL=ON -DGGML_CPU_ALL_VARIANTS=ON -DGGML_OPENMP=OFF ^
  -DVulkan_INCLUDE_DIR=%V%\include -DVulkan_LIBRARY=%V%\lib\vulkan-1.lib ^
  -DVulkan_GLSLC_EXECUTABLE=%V%\tools\shaderc\glslc.exe || exit /b 2
cmake --build D:\dev-pixane\whisper-build || exit /b 3
cmake --install D:\dev-pixane\whisper-build || exit /b 4
echo WHISPER OK
