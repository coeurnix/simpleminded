@echo off
setlocal
if not defined UE_ROOT set "UE_ROOT=%USERPROFILE%\Epic Games\UE_5.8"
set "EDITOR=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" (
    echo Set UE_ROOT to the Unreal Engine 5.8 directory and try again.
    pause
    exit /b 1
)
start "Simpleminded" /D "%~dp0." "%EDITOR%" "%~dp0Simpleminded.uproject" /Game/Maps/L_MainMenu -game -windowed -ResX=1600 -ResY=900 -ExecCmds="t.MaxFPS 60" -nosplash
