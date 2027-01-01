# Builds WallPlayer into build\.
# Needs: VS Build Tools (C++ + CMake), Qt 6 in C:\Qt\<version>\msvc*_64, 7-Zip.
param([string]$QtDir, [string]$Config = 'Release', [switch]$Test)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot

if (-not $QtDir) {
    $QtDir = Get-ChildItem C:\Qt -Directory -ErrorAction SilentlyContinue |
        ForEach-Object { Get-ChildItem $_.FullName -Directory -Filter 'msvc*_64' } |
        Sort-Object FullName | Select-Object -Last 1 -ExpandProperty FullName
}
if (-not $QtDir) { throw 'Qt not found (C:\Qt\<version>\msvc*_64). Pass -QtDir.' }

& "$PSScriptRoot\get-mpv.ps1"

# A stray quote in PATH (left by some installers) breaks the Visual Studio batch files.
$env:PATH = $env:PATH -replace '"', ''
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null

# An update of Visual Studio moves the compiler: the old path in the cache would stop CMake.
$fresh = @()
$cache = "$root\build\CMakeCache.txt"
if (Test-Path $cache) {
    $known = (Select-String -Path $cache -Pattern '^CMAKE_CXX_COMPILER:\w+=(.+)$').Matches
    if ($known -and -not (Test-Path -LiteralPath $known[0].Groups[1].Value)) { $fresh = @('--fresh') }
}
cmake @fresh -S $root -B "$root\build" -G Ninja "-DCMAKE_BUILD_TYPE=$Config" "-DCMAKE_PREFIX_PATH=$QtDir"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build "$root\build"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
if ($Test) {
    $env:PATH = "$QtDir\bin;$env:PATH"
    ctest --test-dir "$root\build" --output-on-failure
    exit $LASTEXITCODE
}
