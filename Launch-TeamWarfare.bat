@echo off
setlocal
set "GAME_EXE=%~dp0build\TeamWarfare\WiiCompiled.exe"

if not exist "%GAME_EXE%" (
    echo Team Warfare WiiCompiled executable was not found:
    echo "%GAME_EXE%"
    echo.
    echo Run Build-TeamWarfare.ps1 first.
    pause
    exit /b 1
)

start "Mario Kart Wii Team Warfare" "%GAME_EXE%" --mod-profile=team-warfare %*
exit /b %ERRORLEVEL%
