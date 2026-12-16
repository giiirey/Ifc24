param(
    [string]$Version = "",
    [string]$Exe = "target/release/ifctauri.exe",
    [string]$RuntimeLibs = "runtime-libs/windows",
    [string]$OutputDir = "dist"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath $Exe -PathType Leaf)) {
    throw "Executable not found: $Exe"
}
if (-not (Test-Path -LiteralPath $RuntimeLibs -PathType Container)) {
    throw "Runtime library directory not found: $RuntimeLibs"
}
if (-not (Test-Path -LiteralPath (Join-Path $RuntimeLibs "ifc_wrapper.dll") -PathType Leaf)) {
    throw "ifc_wrapper.dll is missing from $RuntimeLibs"
}

if (-not $Version) {
    $config = Get-Content -LiteralPath "tauri.conf.json" -Raw | ConvertFrom-Json
    $Version = $config.version
}

$bundleName = "IFC24-$Version-windows-x64"
$stageDir = Join-Path $OutputDir $bundleName
$zipPath = Join-Path $OutputDir "$bundleName.zip"

New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null
if (Test-Path -LiteralPath $stageDir) {
    Remove-Item -LiteralPath $stageDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $stageDir | Out-Null

Copy-Item -LiteralPath $Exe -Destination (Join-Path $stageDir "IFC24.exe") -Force
Get-ChildItem -LiteralPath $RuntimeLibs -File -Filter "*.dll" |
    Copy-Item -Destination $stageDir -Force

$readme = @"
IFC24 $Version (Windows x64 portable)

Run IFC24.exe. All required IfcOpenShell and OpenCASCADE DLLs are bundled
next to the executable; no separate installation is required.

The application uses the Microsoft Edge WebView2 runtime, which is included
with Windows 10/11.
"@
Set-Content -LiteralPath (Join-Path $stageDir "README.txt") -Value $readme -Encoding UTF8

if (Test-Path -LiteralPath $zipPath) {
    Remove-Item -LiteralPath $zipPath -Force
}
Compress-Archive -LiteralPath $stageDir -DestinationPath $zipPath -Force

Write-Host "Created $zipPath"
