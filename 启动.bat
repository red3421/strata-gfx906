@echo off
rem Strata host launcher (gfx906 port). Double-click to start; UI at http://127.0.0.1:8801
set STRATA_REAL_ENGINE=1
set STRATA_PORT=8801
cd /d C:\strata\app\host
node server\index.mjs --dist dist
pause