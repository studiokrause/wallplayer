# Builds, tests and packs dist\WallPlayer-<version>-win64.zip: one folder that runs without installing anything.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot

& "$PSScriptRoot\build.ps1" -Test
if ($LASTEXITCODE) { throw 'Build or tests failed' }

$qt = Get-ChildItem C:\Qt -Directory | ForEach-Object { Get-ChildItem $_.FullName -Directory -Filter 'msvc*_64' } |
    Sort-Object FullName | Select-Object -Last 1 -ExpandProperty FullName
$version = (Select-String -Path "$root\CMakeLists.txt" -Pattern 'project\(WallPlayer VERSION (\d+\.\d+)').Matches[0].Groups[1].Value

$stage = "$root\dist\stage"
$app = "$stage\WallPlayer"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force "$app\licenses\qt", "$app\docs" | Out-Null

Copy-Item "$root\build\WallPlayer.exe", "$root\third_party\mpv\libmpv-2.dll" $app
# No Direct3D compiler, DXC or software OpenGL: Windows has what is needed, and the program uses no TLS.
& "$qt\bin\windeployqt.exe" --release --no-translations --no-compiler-runtime --no-system-d3d-compiler `
    --no-system-dxc-compiler --no-opengl-sw --verbose 0 "$app\WallPlayer.exe"
if ($LASTEXITCODE) { throw 'windeployqt failed' }
Remove-Item "$app\icuuc.dll" -ErrorAction SilentlyContinue  # part of Windows
Remove-Item "$app\tls", "$app\networkinformation" -Recurse -ErrorAction SilentlyContinue

# The Visual C++ libraries beside the program, so that an older system needs nothing.
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$crt = Get-ChildItem "$vs\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT" -Directory | Sort-Object FullName | Select-Object -Last 1
if (-not $crt) { throw 'Visual C++ redistributable libraries not found' }
Copy-Item "$($crt.FullName)\*.dll" $app

Copy-Item "$root\LICENSE" "$app\LICENSE.txt"
Copy-Item "$root\THIRD-PARTY-NOTICES.md", "$root\CHANGELOG.md" $app
Copy-Item "$root\docs\User-Guide.md" "$app\docs"
Copy-Item "$root\licenses\*.txt" "$app\licenses"
Copy-Item "$root\LICENSE" "$app\licenses\GPL-3.0.txt"
foreach ($module in 'qtbase', 'qtsvg') {
    Copy-Item (Get-ChildItem "$qt\sbom" -Filter "$module-*.spdx" | Where-Object Name -notlike '*source*').FullName "$app\licenses\qt"
}

$zip = "$root\dist\WallPlayer-$version-win64.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path $app -DestinationPath $zip -CompressionLevel Optimal
"ZIP: $zip  ($([math]::Round((Get-Item $zip).Length / 1MB)) MB)"
"SHA-256: $((Get-FileHash $zip -Algorithm SHA256).Hash.ToLower())"
