$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot/.."
try {
    $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    $installation=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$installation) {throw 'Install MSVC with the x64 build tools.'}
    $tools=Join-Path $installation 'Common7/Tools/VsDevCmd.bat'
    $dir='Plugins/OpenFootpaths/Source/OpenFootpaths/Private'
    New-Item -ItemType Directory -Force -Path build | Out-Null
    & cmd.exe /d /c "call `"$tools`" -no_logo -arch=x64 && cl /nologo /std:c++20 /EHsc /W4 /WX /O2 /I$dir Tests/model.cpp $dir/FootpathGrid.cpp $dir/FootpathRoute.cpp /Fo:build/ /Fe:build/model.exe"
    if ($LASTEXITCODE) {throw 'Portable model compilation failed.'}
    & ./build/model.exe
    if ($LASTEXITCODE) {throw 'Portable test failed.'}
} finally { Pop-Location }
