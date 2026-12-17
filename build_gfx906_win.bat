@echo off
rem Strata engine for the modded MI50 (gfx906) on Windows: the CUDA tree compiled as HIP through the compat layer,
rem TheRock ROCm 10.2 wheels (device-gfx906), q4_lite geometry (Qwen4-35B-A3B).
setlocal EnableDelayedExpansion
set "SRC=C:\Users\Administrator\AppData\Local\Temp\strata-src\Strata-main"
set "ROCM=%SRC%\.rocm-win\lib\site-packages\_rocm_sdk_devel"
set "ROCM_F=%ROCM:\=/%"
set "BITCODE=%ROCM_F%/lib/llvm/amdgcn/bitcode"
set "PATH=%APPDATA%\Python\Python315\Scripts;%PATH%"
rem MSVC: the linker, the CRT and the Windows SDK (ROCm's clang targets the MSVC ABI)
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS="
for /f "delims=" %%V in ('"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "VS=%%V"
if not defined VS (echo Visual Studio Build Tools with the C++ workload are needed & exit /b 1)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "HIP_PLATFORM=amd"
set "HIP_PATH=%ROCM%"
set "ROCM_PATH=%ROCM%"
set "PATH=%ROCM%\bin;%ROCM%\lib\llvm\bin;%PATH%"
if not exist "%SRC%\build-906-win\build.ninja" (
  cmake -G Ninja -S "%SRC%\engine" -B "%SRC%\build-906-win" -DCMAKE_BUILD_TYPE=Release ^
    -DSTRATA_HIP_GFX906=ON -DSTRATA_ENABLE_HIP=OFF -DSTRATA_ENABLE_CUDA=ON ^
    -DSTRATA_BUILD_TESTS=OFF -DSTRATA_NATIVE_EXPERTS=ON -DSTRATA_PORTABLE=ON ^
    -DSTRATA_BUILD_INKLING=OFF -DSTRATA_BUILD_INKLING2=OFF ^
    -DSTRATA_GEOMETRY=q4_lite -DCMAKE_HIP_ARCHITECTURES=gfx906 ^
    "-DCMAKE_C_COMPILER=%ROCM_F%/lib/llvm/bin/clang.exe" "-DCMAKE_CXX_COMPILER=%ROCM_F%/lib/llvm/bin/clang++.exe" ^
    "-DCMAKE_HIP_COMPILER=%ROCM_F%/lib/llvm/bin/clang++.exe" "-DCMAKE_HIP_COMPILER_ROCM_ROOT=%ROCM_F%" ^
    "-DCMAKE_PREFIX_PATH=%ROCM_F%" "-DCMAKE_HIP_FLAGS=--rocm-path=%ROCM_F% --rocm-device-lib-path=%BITCODE% -mcode-object-version=5" || exit /b 1
)
cmake --build "%SRC%\build-906-win" --target strata strata-device || exit /b 1
echo GFX906 BUILD DONE
endlocal