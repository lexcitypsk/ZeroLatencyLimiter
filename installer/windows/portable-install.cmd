@echo off
rem Zero Latency Limiter - per-user install (no administrator rights needed).
rem Copies the plug-in to the per-user VST3 folder that DAWs scan.

setlocal
set "SRC=%~dp0ZeroLatencyLimiter.vst3"
set "DST=%LOCALAPPDATA%\Programs\Common\VST3"

if not exist "%SRC%" (
    echo ERROR: ZeroLatencyLimiter.vst3 not found next to this script.
    pause
    exit /b 1
)

if not exist "%DST%" mkdir "%DST%"

copy /Y "%SRC%" "%DST%\ZeroLatencyLimiter.vst3" >nul
if errorlevel 1 (
    echo ERROR: could not copy the plug-in. Close your DAW and try again.
    pause
    exit /b 1
)

echo Installed: "%DST%\ZeroLatencyLimiter.vst3"
echo Restart your DAW and rescan VST3 plug-ins.
pause
