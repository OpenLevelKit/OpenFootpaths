# Builds a private editor host and checks a new report on every run.
[CmdletBinding()]
param([string]$EngineRoot=$env:UE_59_ROOT)
$ErrorActionPreference='Stop'
$Root=& "$PSScriptRoot/engine.ps1" -Root $EngineRoot
$Project=(Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
$File=Join-Path $Project 'TrailLab.uproject'
$Folder=Join-Path "$Project/Saved/Automation" ([guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $Folder | Out-Null
& "$Root/Engine/Build/BatchFiles/Build.bat" TrailLabEditor Win64 Development "-Project=$File" -WaitMutex -MaxParallelActions=6 -NoUBA *> "$Folder/build.log"
if ($LASTEXITCODE) { throw 'Failed to build TrailLabEditor. Inspect the private build log in Saved/Automation.' }
& "$Root/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $File -RenderOffscreen -unattended -NoP4 -nosound `
    -nosplash -NoCrashDialog -NoLiveCoding -d3d12 -sm6 -rhivalidation -FootpathTestSession '-ExecCmds=Automation RunTests OpenFootpaths.' `
    '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$Folder/report" "-AbsLog=$Folder/editor.log" *> "$Folder/console.log"
if ($LASTEXITCODE -or !(Test-Path -LiteralPath "$Folder/report/index.json")) { throw 'No successful automation report.' }
$Report=Get-Content -LiteralPath "$Folder/report/index.json" -Raw | ConvertFrom-Json
$Passed=@($Report.tests | Where-Object state -eq 'Success' | ForEach-Object fullTestPath)
$Required='OpenFootpaths.Runtime.Walker','OpenFootpaths.Runtime.Persistence','OpenFootpaths.Runtime.DirtyUpload','OpenFootpaths.Editor.KeepRoute'
$Missing=@($Required | Where-Object { $_ -notin $Passed })
if ($Report.failed -or $Report.notRun -or $Missing.Count -or
    !(Select-String -LiteralPath "$Folder/editor.log" -Quiet -SimpleMatch 'RHI D3D12 with Feature Level SM6 is supported') -or
    (Select-String -LiteralPath "$Folder/editor.log" -Quiet -Pattern 'Log(?:D3D12)?RHI: (?:Error|Fatal):')) {
    throw 'Missing or failed test or RHI validation. Inspect the private report in Saved/Automation.'
}
"Passed $($Passed.Count) Unreal automation tests under D3D12 with validation."
