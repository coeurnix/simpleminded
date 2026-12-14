# Record one voiced rescue for the gameplay reel. Close the game, editor and WanGP first.
# Writes Saved/Reels/<timestamp>/ (JPEG frames named by ms + Game.wav) and Saved/Logs/<Log>.log.
param([string]$Log = "Reel", [int]$Clock = 480, [int]$Width = 2560, [int]$Height = 1440)
$project = Resolve-Path "$PSScriptRoot/../../.."
$editor = "$env:USERPROFILE\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
$logPath = Join-Path $project "Saved/Logs/$Log.log"
& $editor "$project\Simpleminded.uproject" /Game/Maps/L_Factory -game -fullscreen "-resx=$Width" "-resy=$Height" `
    -smtest -smrescue -smrecord -smreel -smnomusic "-smclock=$Clock" -nosplash `
    "-ini:Engine:[Audio]:UnfocusedVolumeMultiplier=1.0" -AudioMixer -unattended "-abslog=$logPath" | Out-Null
Write-Host "Done: $logPath"
