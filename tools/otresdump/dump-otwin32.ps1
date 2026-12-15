param(
    [string]$ExePath = "Sample\Oregon Trail CD\OTWIN32\Oregon32.exe",
    [string]$DllPath = "Sample\Oregon Trail CD\OTWIN32\OREGON32.DLL",
    [string]$OutputRoot = "resources\otwin32",
    [string]$BuildDirectory = "build",
    [switch]$PreserveResourceOrder,
    [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$exeFullPath = Join-Path $repoRoot $ExePath
$dllFullPath = Join-Path $repoRoot $DllPath
$outputFullRoot = Join-Path $repoRoot $OutputRoot
$buildFullPath = Join-Path $repoRoot $BuildDirectory
$dumperPath = Join-Path $buildFullPath "bin\otresdump.exe"

function Resolve-RequiredPath {
    param(
        [string]$Path,
        [string]$Description
    )

    if (-not (Test-Path -LiteralPath $Path)) {
        throw "$Description was not found at '$Path'."
    }
    return (Resolve-Path -LiteralPath $Path).Path
}

if (-not $SkipBuild.IsPresent) {
    if (-not (Test-Path -LiteralPath $buildFullPath -PathType Container)) {
        throw "Build directory '$buildFullPath' does not exist. Run cmake to configure first, or pass -SkipBuild."
    }
    Write-Host "Building otresdump..."
    & cmake --build $buildFullPath --target otresdump
    if ($LASTEXITCODE -ne 0) {
        throw "otresdump build failed (exit $LASTEXITCODE)."
    }
}

$dumperFullPath = Resolve-RequiredPath $dumperPath "otresdump.exe"
$exeResolved = Resolve-RequiredPath $exeFullPath "Oregon32.exe"
$dllResolved = Resolve-RequiredPath $dllFullPath "OREGON32.DLL"

$jobs = @(
    [pscustomobject]@{
        Source     = $exeResolved
        OutputDir  = Join-Path $outputFullRoot "oregon32_exe"
        RcFileName = "oregon32.rc"
        ResFileName = "oregon32.res"
    },
    [pscustomobject]@{
        Source     = $dllResolved
        OutputDir  = Join-Path $outputFullRoot "oregon32_dll"
        RcFileName = "oregon32_dll.rc"
        ResFileName = "oregon32_dll.res"
    }
)

foreach ($job in $jobs) {
    Write-Host ""
    Write-Host "=== $(Split-Path $job.Source -Leaf) ==="
    Write-Host "Source: $($job.Source)"
    Write-Host "Output: $($job.OutputDir)"

    if (Test-Path -LiteralPath $job.OutputDir) {
        Remove-Item -Recurse -Force -LiteralPath $job.OutputDir
    }
    New-Item -ItemType Directory -Force -Path $job.OutputDir | Out-Null

    $rcPath  = Join-Path $job.OutputDir $job.RcFileName
    $resPath = Join-Path $job.OutputDir $job.ResFileName

    & $dumperFullPath $job.Source --dump-all-raw $job.OutputDir
    if ($LASTEXITCODE -ne 0) { throw "--dump-all-raw failed for $($job.Source) (exit $LASTEXITCODE)." }

    & $dumperFullPath $job.Source --emit-rc $rcPath
    if ($LASTEXITCODE -ne 0) { throw "--emit-rc failed for $($job.Source) (exit $LASTEXITCODE)." }

    $emitResArguments = @($job.Source, "--emit-res", $resPath)
    if ($PreserveResourceOrder.IsPresent) {
        $emitResArguments += "--preserve-resource-order"
    }
    & $dumperFullPath @emitResArguments
    if ($LASTEXITCODE -ne 0) { throw "--emit-res failed for $($job.Source) (exit $LASTEXITCODE)." }
}

Write-Host ""
Write-Host "Done. Resources extracted under $outputFullRoot."
