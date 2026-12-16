@echo off
rem Cooks and packages The Sleeping Isle (Win64 Shipping) into <project>\Build\Windows.
rem The first run compiles every shader for the cooked game: expect 1-3 hours.
setlocal
set UAT=C:\Program Files\Epic Games\UE_5.6\Engine\Build\BatchFiles\RunUAT.bat
set PROJ=%~dp0..\PCGCabin.uproject
call "%UAT%" BuildCookRun -project="%PROJ%" -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -compressed -prereqs -archive -archivedirectory="%~dp0..\Build" -nop4 -utf8output -unattended
echo.
echo Done. The game is in %~dp0..\Build\Windows  (run PCGCabin.exe)
pause
