# The Python test changes the in-memory level in this child only. No map is saved.
[CmdletBinding()]
param([string]$EngineRoot=$env:UE_59_ROOT)
$ErrorActionPreference='Stop'
$Root=& "$PSScriptRoot/engine.ps1" -Root $EngineRoot
$File=(Resolve-Path -LiteralPath "$PSScriptRoot/../TrailLab.uproject").Path
$Test=(Resolve-Path -LiteralPath "$PSScriptRoot/test_pcg.py").Path
$Report=Join-Path "$PSScriptRoot/../Saved/Automation" ([guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $Report | Out-Null
& "$Root/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $File "-ExecutePythonScript=$Test" -FootpathTestSession `
    -RenderOffscreen -unattended -nosound -nosplash -NoP4 -NoLiveCoding -NoCrashDialog -stdout -FullStdOutLogOutput `
    "-AbsLog=$Report/editor.log" *> "$Report/console.log"
if ($LASTEXITCODE -or !(Select-String -LiteralPath "$Report/editor.log" -SimpleMatch 'TRAIL_PCG_PASSED' -Quiet) -or
    (Select-String -LiteralPath "$Report/editor.log" -Pattern 'Log\w+: (Error|Fatal):|Ensure condition failed' -Quiet)) {
    throw 'Check Python and PCG in the private report under Saved/Automation.'
}
'Passed the Python and PCG spline conversion test.'
