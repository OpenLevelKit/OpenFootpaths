# Run test_engine.ps1 first. This uses a standalone game in a private offscreen process.
[CmdletBinding()]
param([string]$EngineRoot=$env:UE_59_ROOT)
$ErrorActionPreference='Stop'
$Root=& "$PSScriptRoot/engine.ps1" -Root $EngineRoot
$Project=(Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
$Id=[guid]::NewGuid().ToString('N')
$Folder="$Project/Saved/Screenshots/TrailLab/$Id"
New-Item -ItemType Directory -Path $Folder | Out-Null
& "$Root/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$Project/TrailLab.uproject" -game -RenderOffscreen -windowed `
    -ForceRes -ResX=1920 -ResY=1080 -NoTextureStreaming -unattended -nosplash -nosound -NoP4 -NoCrashDialog `
    -NoLiveCoding -seconds=300 "-TrailCapture=$Id" '-ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False' `
    -d3d12 -sm6 -rhivalidation "-AbsLog=$Folder/game.log" *> "$Folder/console.log"
if ($LASTEXITCODE) { throw 'Unreal capture failed. Inspect Saved/Screenshots/TrailLab locally.' }
& python "$PSScriptRoot/check_capture.py" $Folder
if ($LASTEXITCODE) { throw 'Visual regression test failed.' }
"Local captures and private logs in Saved/Screenshots/TrailLab/$Id"
