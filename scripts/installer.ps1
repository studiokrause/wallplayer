# Builds dist\WallPlayer-<version>-setup.exe from the packed folder: run scripts\package.ps1 first.
# Needs Inno Setup 6 (winget install JRSoftware.InnoSetup).
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
if (-not (Test-Path "$root\dist\stage\WallPlayer\WallPlayer.exe")) { throw 'No package in dist\stage. Run scripts\package.ps1 first.' }

$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
    "$env:ProgramFiles\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'Inno Setup 6 (ISCC.exe) not found' }

$version = (Select-String -Path "$root\CMakeLists.txt" -Pattern 'project\(WallPlayer VERSION (\d+\.\d+)').Matches[0].Groups[1].Value
& $iscc "/DAppVersion=$version" /Qp "$root\installer\WallPlayer.iss"
if ($LASTEXITCODE) { throw 'The installer did not build' }

$setup = "$root\dist\WallPlayer-$version-setup.exe"
"Installer: $setup  ($([math]::Round((Get-Item $setup).Length / 1MB)) MB)"
"SHA-256: $((Get-FileHash $setup -Algorithm SHA256).Hash.ToLower())"
