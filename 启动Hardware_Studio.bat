@echo off
chcp 65001 >nul
setlocal
set "SCRIPT=%~dp0run_backend.sh"
for /f "delims=" %%I in ('wsl.exe wslpath -a "%SCRIPT%"') do set "WSLSCRIPT=%%I"
start "AscendC Hardware Studio Backend" wsl.exe -- bash "%WSLSCRIPT%"
timeout /t 2 >nul
start "" "http://127.0.0.1:17860"
endlocal
