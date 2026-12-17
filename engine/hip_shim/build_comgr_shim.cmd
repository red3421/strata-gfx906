@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /O2 /EHsc /c comgr_shim.cpp
if errorlevel 1 echo CLFAIL=%ERRORLEVEL%& exit /b 1
lib /def:comgr_driver.def /machine:x64 /out:amd_comgr_drv.lib
if errorlevel 1 echo LIBFAIL=%ERRORLEVEL%& exit /b 1
link /DLL /NOI /OUT:..\..\build-906-win\amd_comgr.dll comgr_shim.obj amd_comgr_drv.lib @exports_comgr.rsp
echo LINK=%ERRORLEVEL%
endlocal