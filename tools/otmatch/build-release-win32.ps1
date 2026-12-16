# Build both Win95 products and verify the complete images against the CD.
# Relative paths start at the repository root, including when Make runs in src.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$VcToolsRoot,

    [Parameter(Mandatory = $true)]
    [string]$ResourceRoot,

    [Parameter(Mandatory = $true)]
    [string]$OutputDirectory,

    [string]$Python = "python",
    [string]$OriginalDirectory = "Sample\Oregon Trail CD\OTWIN32"
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

function Confirm-FunctionMatches {
    param([string]$Report, [switch]$Product)

    $rows = @(Import-Csv -LiteralPath $Report)
    if ($rows.Count -ne 857) {
        throw "Expected 857 function checks in '$Report', found $($rows.Count)."
    }
    foreach ($row in $rows) {
        if ($row.verification_status -ne "pass" -or $row.actual_status -ne "match") {
            throw "Verification failed for $($row.name) in '$Report'."
        }
        if ($Product -and ($row.raw_match -ne "True" -or $row.candidate_rva -ne $row.original_rva)) {
            throw "Product bytes or address differ for $($row.name) in '$Report'."
        }
    }
}

# PowerShell's location and .NET's working directory can differ. The compiler
# and the CSV writer use both, so keep them aligned for the child scripts.
$previousDirectory = [Environment]::CurrentDirectory
Push-Location -LiteralPath (Join-Path $PSScriptRoot "..\..")
try {
    [Environment]::CurrentDirectory = (Get-Location).Path
    $vc = [IO.Path]::GetFullPath($VcToolsRoot)
    $resources = [IO.Path]::GetFullPath($ResourceRoot)
    $out = [IO.Path]::GetFullPath($OutputDirectory)
    $original = [IO.Path]::GetFullPath($OriginalDirectory)
    $originalExe = Join-Path $original "Oregon32.exe"
    $originalDll = Join-Path $original "OREGON32.DLL"
    $review = Join-Path $out "review-build"
    $products = Join-Path $out "products"
    $candidate = Join-Path $review "otwin-match-candidates"
    $exe = Join-Path $products "cd-order\OREGON.cd.exe"
    $dll = Join-Path $products "OREGON32-DLL-repro.dll"
    $reviewCsv = Join-Path $review "function-match-results.csv"
    $productCsv = Join-Path $out "cd-pair.csv"

    $verification = @{
        ManifestPath = Join-Path $PSScriptRoot "functions.vc40-real-cpp.csv"
        OriginalPath = $originalExe
        OriginalDllPath = $originalDll
        SummaryOnly = $true
    }
    $link = @{
        VcToolsRoot = $vc
        ResourceRoot = $resources
        OutputDirectory = $products
    }

    & "$PSScriptRoot\build-match-candidates.ps1" -Toolchain LegacyMsvc -VcToolsRoot $vc `
        -Python $Python -OriginalExe $originalExe -OutputDirectory $review -DefaultOptimization /Od -SemanticOptimization /O2
    if (-not $?) { throw "VC4 candidate build failed." }

    # The EXE linker reads the object ownership from this complete report.
    & "$PSScriptRoot\match-functions.ps1" @verification -ResultsCsvPath $reviewCsv `
        -CandidatePath "$candidate.dll" -CandidateMapPath "$candidate.map" `
        -CandidateLcmtPath "$candidate-lcmt.dll" -CandidateLcmtMapPath "$candidate-lcmt.map" `
        -CandidateDllcrtPath "$candidate-dllcrt.dll" -CandidateDllcrtMapPath "$candidate-dllcrt.map"
    if (-not $?) { throw "VC4 candidate verification failed." }
    Confirm-FunctionMatches $reviewCsv

    & "$PSScriptRoot\build-vc4-products.ps1" @link -Target Oregon32Dll -ReproduceDll
    if (-not $?) { throw "VC4 DLL link failed." }
    & "$PSScriptRoot\build-vc4-products.ps1" @link -Target Oregon32Exe `
        -CandidateObjectDirectory $review -UseCdOrder
    if (-not $?) { throw "VC4 EXE link failed." }

    & "$PSScriptRoot\compare-pe-images.ps1" -OriginalPath $originalDll -CandidatePath $dll `
        -ResultsJsonPath (Join-Path $out "dll-compare.json") -RequireExact
    if (-not $?) { throw "The Win95 DLL differs from the CD." }
    & "$PSScriptRoot\compare-pe-images.ps1" -OriginalPath $originalExe -CandidatePath $exe `
        -ResultsJsonPath (Join-Path $out "exe-compare.json") -RequireExact
    if (-not $?) { throw "The Win95 EXE differs from the CD." }

    & "$PSScriptRoot\match-functions.ps1" @verification -ResultsCsvPath $productCsv `
        -CandidatePath $exe -CandidateMapPath (Join-Path $products "cd-order\OREGON.map") `
        -ProductDllPath $dll -ProductDllMapPath (Join-Path $products "OREGON32-DLL-repro.linked.map")
    if (-not $?) { throw "Win95 product verification failed." }
    Confirm-FunctionMatches $productCsv -Product
    Write-Host "Both Win95 images and all 857 function ranges match the CD."
}
finally {
    [Environment]::CurrentDirectory = $previousDirectory
    Pop-Location
}
