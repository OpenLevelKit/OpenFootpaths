# Run test_engine.ps1 first. Never attach to an existing editor process.
[CmdletBinding()]
param([string]$EngineRoot=$env:UE_59_ROOT)
$ErrorActionPreference='Stop'
$Root=& "$PSScriptRoot/engine.ps1" -Root $EngineRoot
Push-Location "$PSScriptRoot/.."
try {
    & python Tools/mcp_smoke.py "$Root/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" (Resolve-Path -LiteralPath TrailLab.uproject).Path
    if ($LASTEXITCODE) { throw 'MCP checks failed.' }
} finally { Pop-Location }
