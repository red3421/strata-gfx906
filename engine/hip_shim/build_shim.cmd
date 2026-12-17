@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
set ROCM=C:\Users\Administrator\AppData\Local\Temp\strata-src\Strata-main\.rocm-win\lib\site-packages\_rocm_sdk_devel
cl /O2 /EHsc /D__HIP_PLATFORM_AMD__ /I"%ROCM%\include" /c shim.cpp
if errorlevel 1 echo CLFAIL=%ERRORLEVEL%& exit /b 1
link /DLL /NOI /OUT:..\..\build-906-win\amdhip64_7.dll shim.obj amdhip64_driver.lib @exports.rsp
echo LINK=%ERRORLEVEL%
endlocal
