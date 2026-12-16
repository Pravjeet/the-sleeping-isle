@echo off
rem Rebuilds /Game/Maps/Island_Main from the original PCGCabin map (headless), then
rem opens the full editor once to generate the PCG forests, take check screenshots and save.
rem WARNING: every actor tagged "Hollowmere" in Island_Main is deleted and recreated.
setlocal
set UE=C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\Win64
set PROJ=%~dp0..\PCGCabin.uproject

echo [1/2] Building the island (headless, about 1 minute)...
"%UE%\UnrealEditor-Cmd.exe" "%PROJ%" -run=pythonscript -script="%~dp0Python\build_island.py" -unattended -nosplash -nullrhi -nop4
type "%~dp0..\Saved\BuildIsland.log"

echo [2/2] Generating forests and saving in the full editor (closes itself when done)...
"%UE%\UnrealEditor.exe" "%PROJ%" -ExecutePythonScript="%~dp0Python\finalize_island.py" -unattended -nop4
type "%~dp0..\Saved\FinalizeIsland.log"
echo Screenshots: %~dp0..\Saved\Screenshots\Hollowmere
pause
