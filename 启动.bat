@echo off
setlocal EnableDelayedExpansion
rem ============================================================
rem  Strata gfx906 launcher (this machine, C:\strata layout).
rem ============================================================
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

set "STRATA_REAL_ENGINE=1"
set "STRATA_PORT=8801"

rem Open the browser once the host answers /api/health.
start "" cmd /c ":loop & curl -s -o nul http://127.0.0.1:8801/api/health & if errorlevel 1 (ping -n 2 127.0.0.1 >nul & goto loop) else (start "" http://127.0.0.1:8801)"

cd /d "%ROOT%\app\host"
node server\index.mjs --dist dist