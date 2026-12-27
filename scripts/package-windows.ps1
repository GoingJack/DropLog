#Requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string] $QtDir,
    [string] $BuildDir = 'build-win',
    [string] $OutputDir = 'dist',
    [string] $QtSourceArchive = 'build\qtbase-everywhere-src-6.8.3.tar.xz'
)

$ErrorActionPreference = 'Stop'
$QtDir = (Resolve-Path -LiteralPath $QtDir).Path
$BuildDir = (Resolve-Path -LiteralPath $BuildDir).Path
$bin = Join-Path $QtDir 'bin'
$exe = Join-Path $BuildDir 'Release\DropLog.exe'
$root = Split-Path $PSScriptRoot -Parent

if ((& "$bin\qmake.exe" -query QT_VERSION) -ne '6.8.3') {
    throw 'This packaging recipe expects the Qt 6.8.3 MSVC 2022 x64 open source build.'
}
if (-not (Test-Path -LiteralPath $exe)) { throw "Missing release executable: $exe" }
$base = 'qtbase-everywhere-src-6.8.3.tar.xz'
$sha = '56001B905601BB9023D399F3BA780D7FA940F3E4861E496A7C490331F49E0B80'
if (-not (Test-Path -LiteralPath $QtSourceArchive)) {
    New-Item -ItemType Directory -Path (Split-Path -Parent ([IO.Path]::GetFullPath($QtSourceArchive))) -Force | Out-Null
    Invoke-WebRequest -Uri "https://download.qt.io/archive/qt/6.8/6.8.3/submodules/$base" -OutFile $QtSourceArchive
}
$QtSourceArchive = (Resolve-Path -LiteralPath $QtSourceArchive).Path
if ((Get-FileHash -LiteralPath $QtSourceArchive).Hash -ne $sha) { throw 'Unexpected Qt source checksum.' }
$version = (Get-Item -LiteralPath $exe).VersionInfo.ProductVersion
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw 'Unexpected DropLog version.' }
$name = "DropLog-$version-windows-x64"
$dest = Join-Path $OutputDir $name
if ((Test-Path -LiteralPath $dest) -or (Test-Path -LiteralPath "$dest.zip")) {
    throw 'Choose a new -OutputDir to avoid including stale files.'
}
$dest = (New-Item -ItemType Directory -Path $dest -Force).FullName
Copy-Item -LiteralPath $exe -Destination $dest
$oldPath=$env:Path
try {
    $env:Path="$bin;$oldPath"
    & "$bin\windeployqt.exe" --release --no-compiler-runtime --no-opengl-sw --no-system-d3d-compiler --no-system-dxc-compiler --no-translations --no-plugins "$dest\DropLog.exe"
    if ($LASTEXITCODE -ne 0) { throw 'windeployqt failed.' }
} finally { $env:Path=$oldPath }
foreach ($plugin in @('platforms\qwindows.dll','sqldrivers\qsqlite.dll','networkinformation\qnetworklistmanager.dll','tls\qschannelbackend.dll','imageformats\qico.dll')) {
    New-Item -ItemType Directory -Path (Join-Path $dest (Split-Path -Parent $plugin)) -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $QtDir "plugins\$plugin") -Destination (Join-Path $dest $plugin)
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$crt = Get-ChildItem "$vs\VC\Redist\MSVC\14.*\x64\Microsoft.VC143.CRT" -Directory |
    Sort-Object FullName -Descending | Select-Object -First 1
if (-not $crt) { throw 'MSVC 2022 x64 redistributable runtime is missing.' }
foreach ($dll in @('msvcp140.dll','msvcp140_1.dll','msvcp140_2.dll','vcruntime140.dll','vcruntime140_1.dll')) {
    Copy-Item -LiteralPath (Join-Path $crt.FullName $dll) -Destination $dest
}

$notices = (New-Item -ItemType Directory -Path (Join-Path $dest 'licenses')).FullName
Copy-Item -LiteralPath "$root\LICENSE","$root\docs\THIRD_PARTY.md" -Destination $dest
Copy-Item -LiteralPath "$QtDir\sbom\qtbase-6.8.3.spdx" -Destination $notices
& tar -xf $QtSourceArchive -C $notices --strip-components=2 'qtbase-everywhere-src-6.8.3/LICENSES'
if ($LASTEXITCODE -ne 0 -or -not (Test-Path "$notices\LGPL-3.0-only.txt")) { throw 'Qt license extraction failed.' }
$sourceCopy = Join-Path (Split-Path $dest -Parent) $base
if (-not (Test-Path -LiteralPath $sourceCopy)) { Copy-Item -LiteralPath $QtSourceArchive -Destination $sourceCopy }
if ((Get-FileHash -LiteralPath $sourceCopy).Hash -ne $sha) { throw 'Mismatched Qt source in output directory.' }

Compress-Archive -LiteralPath $dest -DestinationPath "$dest.zip" -CompressionLevel Optimal
Get-FileHash -LiteralPath "$dest.zip",$sourceCopy | Format-List
Write-Host "Ready: $dest\DropLog.exe"
Write-Host "Keep $base alongside the package for corresponding Qt source."
