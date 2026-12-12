# Fetches libmpv into third_party\mpv and builds the MSVC import library.
# The build is pinned: change the tag, file name and checksum together.
param([switch]$Force)
$ErrorActionPreference = 'Stop'

$tag = '20261210'
$file = 'mpv-dev-x86_64-20261210-git-afd386480c.7z'
$sha256 = '9f7cb0c52e4e1297aa5ab2e33fe59273b81646a8d93b9361042d8d4c875d3af5'

$root = Split-Path $PSScriptRoot
$dl = Join-Path $root 'third_party\download'
$dst = Join-Path $root 'third_party\mpv'
$archive = Join-Path $dl $file
New-Item -ItemType Directory -Force $dl, $dst | Out-Null

if (-not (Test-Path $archive)) {
    Invoke-WebRequest "https://github.com/shinchiro/mpv-winbuild-cmake/releases/download/$tag/$file" -OutFile $archive -UseBasicParsing
}
if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne $sha256) { throw "Checksum mismatch: $archive" }

if ($Force -or -not (Test-Path "$dst\libmpv-2.dll")) {
    & "$env:ProgramFiles\7-Zip\7z.exe" x -y -bso0 -bsp0 "-o$dst" $archive
    if ($LASTEXITCODE) { throw '7-Zip failed' }
}

if ($Force -or -not (Test-Path "$dst\mpv.lib")) {
    $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
    $bin = Get-ChildItem "$vs\VC\Tools\MSVC" | Sort-Object Name | Select-Object -Last 1 |
        ForEach-Object { Join-Path $_.FullName 'bin\Hostx64\x64' }
    $names = & "$bin\dumpbin.exe" /exports "$dst\libmpv-2.dll" |
        ForEach-Object { if ($_ -match '^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]{8}\s+(mpv_\S+)') { $Matches[1] } }
    if (-not $names) { throw 'No mpv_* exports found' }
    @('LIBRARY libmpv-2.dll', 'EXPORTS') + $names | Set-Content "$dst\mpv.def" -Encoding ascii
    & "$bin\lib.exe" /nologo /def:"$dst\mpv.def" /machine:x64 /out:"$dst\mpv.lib" | Out-Null
    if ($LASTEXITCODE) { throw 'lib.exe failed' }
}
# The dev package lacks the Direct3D 11 header; take it from the same mpv commit.
$d3dHeader = "$dst\include\mpv\render_d3d11.h"
if (-not (Test-Path $d3dHeader)) {
    Invoke-WebRequest "https://raw.githubusercontent.com/mpv-player/mpv/afd386480c/include/mpv/render_d3d11.h" -OutFile $d3dHeader -UseBasicParsing
}
if ((Get-FileHash $d3dHeader -Algorithm SHA256).Hash -ne '7b880453ee3c780b0d0f1c3f8ecaa1d23b289522f4c687e6857c8475f4a3f6fb') {
    throw "Checksum mismatch: $d3dHeader"
}
Write-Host "libmpv ready in $dst"
