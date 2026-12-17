# Run test_engine.ps1 first. This uses a standalone game in a private offscreen process.
[CmdletBinding()]
param(
    [string]$EngineRoot=$env:UE_59_ROOT,
    [ValidateSet('Landscape','Portable')][string]$Mode='Landscape'
)
$ErrorActionPreference='Stop'
$Root=& "$PSScriptRoot/engine.ps1" -Root $EngineRoot
$Project=(Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
$Id=[guid]::NewGuid().ToString('N')
$Folder="$Project/Saved/Screenshots/TrailLab/$Id"
New-Item -ItemType Directory -Path $Folder | Out-Null
$Backend=@('-d3d12','-sm6','-rhivalidation')
$Overrides='-ini:Engine:[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False'
if ($Mode -eq 'Portable') {
    $Backend=@('-d3d11','-FeatureLevelES31')
    $Overrides+=',[/Script/Engine.RendererSettings]:r.Mobile.ShadingPath=0,[/Script/Engine.RendererSettings]:r.Mobile.AllowFramebufferFetch=0'
    $Overrides+=',[SystemSettings]:r.ForceDebugViewModes=2'
}
& "$Root/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$Project/TrailLab.uproject" -game -RenderOffscreen -windowed `
    -ForceRes -ResX=1920 -ResY=1080 -NoTextureStreaming -unattended -nosplash -nosound -NoP4 -NoCrashDialog `
    -NoLiveCoding -seconds=300 "-TrailCapture=$Id" $Overrides `
    @Backend "-AbsLog=$Folder/game.log" *> "$Folder/console.log"
if ($LASTEXITCODE) { throw 'Unreal capture failed. Inspect Saved/Screenshots/TrailLab locally.' }
& python "$PSScriptRoot/check_capture.py" $Folder $Mode
if ($LASTEXITCODE) { throw 'Visual regression test failed.' }
"Local captures and private logs in Saved/Screenshots/TrailLab/$Id"
