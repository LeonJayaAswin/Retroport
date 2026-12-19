@echo off
cd /d "%~dp0"
set PORT=4173
start "" /min cmd /c "timeout /t 2 >nul & start http://127.0.0.1:4173"
node server.mjs
pause
