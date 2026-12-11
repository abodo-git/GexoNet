@echo off
rem Dumps the Kernel-Network provider manifest from the machine this runs on,
rem so the event ids in docs/etw-ids.md can be checked against a real system.
setlocal
set OUT=%~dp0..\docs\etw-manifest.txt
wevtutil gp Microsoft-Windows-Kernel-Network /ge /gm > "%OUT%"
echo Wrote %OUT%
endlocal
