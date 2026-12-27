# Build (unless -NoBuild) and run all Phase 1 binary-independent standalone golden test suites
# registered under standalone/tests/golden_*.cmake. Zero game files or original binary required.
param(
    [switch]$NoBuild,
    [string]$Filter = "",
    [string]$Config = "Release"
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'common.ps1')

$suites = Get-ChildItem (Join-Path $repoRoot 'standalone\tests\golden_*.cmake') |
    Sort-Object Name |
    ForEach-Object { [System.IO.Path]::GetFileNameWithoutExtension($_.Name) }

if ($Filter) {
    $suites = $suites | Where-Object { $_ -like "*$Filter*" }
}

if (-not $suites) {
    Write-Error "No golden suites matched filter '$Filter'."
    exit 1
}

$swTotal = [System.Diagnostics.Stopwatch]::StartNew()
$passed = 0
$failed = @()

foreach ($name in $suites) {
    if (-not $NoBuild) {
        Invoke-Build -Target $name -Config $Config
        if ($LASTEXITCODE -ne 0) {
            Write-Host "[BUILD FAIL] $name" -ForegroundColor Red
            $failed += $name
            continue
        }
    }

    $exe = Join-Path $repoRoot "build\$Config\$name.exe"
    if (-not (Test-Path $exe)) {
        Write-Host "[MISSING] $exe (run without -NoBuild first)" -ForegroundColor Red
        $failed += $name
        continue
    }

    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $out = & $exe 2>&1
        $rc = $LASTEXITCODE
    } finally {
        $ErrorActionPreference = $prevEap
    }
    $sw.Stop()

    $stdoutLines = @($out | Where-Object { $_ -isnot [System.Management.Automation.ErrorRecord] })
    $summary = if ($stdoutLines.Count -gt 0) { $stdoutLines[-1] } else { ($out | Select-Object -Last 1) }
    if ($rc -eq 0) {
        $passed++
        Write-Host ("[PASS] {0,-18} ({1:0.00}s)  {2}" -f $name, $sw.Elapsed.TotalSeconds, $summary)
    } else {
        $failed += $name
        Write-Host ("[FAIL] {0,-18} (rc={1}, {2:0.00}s)" -f $name, $rc, $sw.Elapsed.TotalSeconds) -ForegroundColor Red
        $out | ForEach-Object { Write-Host "  $_" }
    }
}

$swTotal.Stop()
$total = @($suites).Count
Write-Host ("golden: {0}/{1} suite(s) passed in {2:0.00}s" -f $passed, $total, $swTotal.Elapsed.TotalSeconds)

if ($failed.Count -gt 0) {
    Write-Host ("failed: " + ($failed -join ', ')) -ForegroundColor Red
    exit 1
}
exit 0
