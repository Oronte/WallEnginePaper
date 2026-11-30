# Empaquette une version : zip portable (exe + assets), symboles a part (pdb), installateur Inno Setup.
#   powershell -File tools/package.ps1 -BuildDir build/ci/Release -Version 2.0.0 [-Installer]
param(
    [Parameter(Mandatory = $true)][string]$BuildDir,
    [Parameter(Mandatory = $true)][string]$Version,
    [string]$OutDir = "dist",
    [switch]$Installer
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$build = Resolve-Path (Join-Path $root $BuildDir)
$out = Join-Path $root $OutDir
New-Item -ItemType Directory -Force $out | Out-Null

# Dossier portable : l'executable (CRT statique, aucune DLL) et les fonds fournis.
$stage = Join-Path $out "WallEnginePaper-$Version"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item (Join-Path $build "WallEnginePaper.exe") $stage
Copy-Item -Recurse (Join-Path $build "assets") (Join-Path $stage "assets")
Copy-Item (Join-Path $root "README.md") $stage

$portable = Join-Path $out "WallEnginePaper-$Version-portable.zip"
$symbols = Join-Path $out "WallEnginePaper-$Version-symbols.zip"
Remove-Item -Force -ErrorAction SilentlyContinue $portable, $symbols
Compress-Archive -Path $stage -DestinationPath $portable
Compress-Archive -Path (Join-Path $build "WallEnginePaper.pdb") -DestinationPath $symbols
Write-Output "Portable : $portable"
Write-Output "Symboles : $symbols"

if ($Installer) {
    $iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
    if (-not (Test-Path $iscc)) {
        choco install innosetup -y --no-progress | Out-Null
    }
    & $iscc "/DAppVersion=$Version" "/DSourceDir=$stage" "/O$out" (Join-Path $root "installer\WallEnginePaper.iss")
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup a echoue ($LASTEXITCODE)" }
    Write-Output "Installateur : $(Join-Path $out "WallEnginePaper-$Version-setup.exe")"
}
