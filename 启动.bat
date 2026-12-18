@echo off
setlocal EnableDelayedExpansion
rem ============================================================
rem  Strata gfx906 portable launcher.
rem  Extract the zip to ANY folder, then double-click this file.
rem  Everything (paths, engine, runtime) is self-located.
rem ============================================================
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

set "STRATA_REAL_ENGINE=1"
set "STRATA_PORT=8801"
set "STRATA_HOME=%ROOT%\.strata"
set "APPDATA=%ROOT%\appdata"
set "LOCALAPPDATA=%ROOT%\appdata"
set "STRATA_COMPONENTS_DIR=%ROOT%\appdata\Strata\components"

rem Rewrite bundled C:\ paths if extracted somewhere other than C:\ root.
if not "%ROOT%"=="C:" powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\fix-paths.ps1" -Root "%ROOT%"

rem Use the bundled Node if present, else fall back to system Node.
set "NODE=%ROOT%\node\node.exe"
if not exist "%NODE%" set "NODE=node"

rem Open the browser once the host answers /api/health.
start "" cmd /c ":loop & curl -s -o nul http://127.0.0.1:8801/api/health & if errorlevel 1 (ping -n 2 127.0.0.1 >nul & goto loop) else (start "" http://127.0.0.1:8801)"

cd /d "%ROOT%\strata\app\host"
"%NODE%" server\index.mjs --dist dist