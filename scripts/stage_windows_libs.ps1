param(
    [string]$WrapperDll = "target/release/ifc_wrapper.dll",
    [string]$Exe = "target/release/ifctauri.exe",
    [string]$OutputDir = "runtime-libs/windows"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

if (-not $env:CONDA_PREFIX) {
    throw "CONDA_PREFIX must point to the conda environment"
}
if (-not (Get-Command dumpbin -ErrorAction SilentlyContinue)) {
    throw "dumpbin was not found. Run from a Visual Studio developer environment."
}
if (-not (Test-Path -LiteralPath $WrapperDll -PathType Leaf)) {
    throw "Wrapper DLL not found: $WrapperDll"
}
if (-not (Test-Path -LiteralPath $Exe -PathType Leaf)) {
    throw "Executable not found: $Exe"
}

$condaBin = Join-Path $env:CONDA_PREFIX "Library\bin"
if (-not (Test-Path -LiteralPath $condaBin -PathType Container)) {
    $condaBin = Join-Path $env:CONDA_PREFIX "bin"
}
$condaBin = (Resolve-Path -LiteralPath $condaBin).Path
$system32 = (Resolve-Path -LiteralPath (Join-Path $env:SystemRoot "System32")).Path

New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null
Get-ChildItem -LiteralPath $OutputDir -File -Filter "*.dll" | Remove-Item -Force

$wrapperDest = Join-Path $OutputDir "ifc_wrapper.dll"
Copy-Item -LiteralPath $WrapperDll -Destination $wrapperDest -Force

$searchDirs = @($condaBin)
if ($env:VCToolsRedistDir) {
    $searchDirs += $env:VCToolsRedistDir
}

function Find-LocalDependency([string]$Name) {
    foreach ($dir in $searchDirs) {
        if (-not (Test-Path -LiteralPath $dir -PathType Container)) {
            continue
        }

        $candidate = Join-Path $dir $Name
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }

        if ($dir -eq $env:VCToolsRedistDir) {
            $found = Get-ChildItem -LiteralPath $dir -Filter $Name -File -Recurse -ErrorAction SilentlyContinue |
                Select-Object -First 1
            if ($found) {
                return $found.FullName
            }
        }
    }

    $systemCandidate = Join-Path $system32 $Name
    if (Test-Path -LiteralPath $systemCandidate -PathType Leaf) {
        return (Resolve-Path -LiteralPath $systemCandidate).Path
    }

    return $null
}

function Get-DirectDependencies([string]$FilePath) {
    $output = & dumpbin /nologo /dependents $FilePath 2>&1
    if ($LASTEXITCODE -ne 0) {
        throw "dumpbin failed for $FilePath`n$($output -join "`n")"
    }

    foreach ($line in $output) {
        if ($line -match '^\s+([A-Za-z0-9_.+\-]+\.dll)\s*$') {
            $Matches[1]
        }
    }
}

$queue = [System.Collections.Generic.Queue[string]]::new()
$seen = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)

$queue.Enqueue($wrapperDest)
$queue.Enqueue((Resolve-Path -LiteralPath $Exe).Path)
[void]$seen.Add("ifc_wrapper.dll")

while ($queue.Count -gt 0) {
    $current = $queue.Dequeue()
    foreach ($dependency in Get-DirectDependencies $current) {
        if ($dependency -match '^(api-ms-win-|ext-ms-win-)') {
            continue
        }
        if ($seen.Contains($dependency)) {
            continue
        }
        [void]$seen.Add($dependency)

        $dependencyPath = Find-LocalDependency $dependency
        if (-not $dependencyPath) {
            throw "Dependency $dependency (needed by $current) was not found"
        }

        if ($dependencyPath.StartsWith($system32, [System.StringComparison]::OrdinalIgnoreCase)) {
            continue
        }

        $destination = Join-Path $OutputDir $dependency
        Copy-Item -LiteralPath $dependencyPath -Destination $destination -Force
        $queue.Enqueue($destination)
    }
}

# Ensure the MSVC runtime DLLs are present even if a delay-loaded import did not
# show up in dumpbin's regular dependency section.
foreach ($runtimeDll in @(
    "vcruntime140.dll",
    "vcruntime140_1.dll",
    "msvcp140.dll",
    "msvcp140_1.dll",
    "msvcp140_2.dll",
    "concrt140.dll"
)) {
    if ($seen.Contains($runtimeDll)) {
        continue
    }
    $runtimePath = Find-LocalDependency $runtimeDll
    if ($runtimePath -and -not $runtimePath.StartsWith($system32, [System.StringComparison]::OrdinalIgnoreCase)) {
        Copy-Item -LiteralPath $runtimePath -Destination (Join-Path $OutputDir $runtimeDll) -Force
        [void]$seen.Add($runtimeDll)
    }
}

# Bundle the Universal CRT locally so the portable app does not depend on the
# Windows version's UCRT implementation.
$ucrtBase = Join-Path $condaBin "ucrtbase.dll"
if (Test-Path -LiteralPath $ucrtBase -PathType Leaf) {
    Copy-Item -LiteralPath $ucrtBase -Destination (Join-Path $OutputDir "ucrtbase.dll") -Force
    [void]$seen.Add("ucrtbase.dll")
}
Get-ChildItem -LiteralPath $condaBin -Filter "api-ms-win-crt-*.dll" -File | ForEach-Object {
    if (-not $seen.Contains($_.Name)) {
        Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $OutputDir $_.Name) -Force
        [void]$seen.Add($_.Name)
    }
}

$count = (Get-ChildItem -LiteralPath $OutputDir -File -Filter "*.dll").Count
Write-Host "Staged $count runtime DLLs in $OutputDir"
