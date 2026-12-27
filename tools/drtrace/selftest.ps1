# Proves the ts2drtrace client without the game: builds it and drtrace_selftest.exe (tools/drtrace/build.ps1), runs the
# program under drrun with the client on its own module's range, and checks the file's counts for the program's known
# calls (selftest.cpp). Then a run killed with Stop-Process -Force after a periodic write (-interval 1), which has no
# exit event, must keep that write's file. Prints PASS or FAIL lines; exit code 1 on any failure.
#   tools/drtrace/selftest.ps1
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\common.ps1"
$client = & "$PSScriptRoot\build.ps1" | Select-Object -Last 1
$out = "$root\build-drtrace\selftest-out"
$exe = "$root\build-drtrace\drtrace_selftest.exe"
$drrun = Get-ChildItem "$local\tools\dynamorio\*\DynamoRIO-Windows-*\bin32\drrun.exe" | Sort-Object FullName | Select-Object -Last 1
New-Item -ItemType Directory -Force $out | Out-Null
Get-ChildItem $out -Filter 'ts2drtrace-*' | Remove-Item
$failed = 0
function Check([bool]$ok, [string]$what) { if ($ok) { "PASS $what" } else { "FAIL $what"; $script:failed++ } }

# The program prints its targets' rvas: "A_Get 3adf" ...
function Read-Targets([string[]]$lines) {
    $t = @{}
    foreach ($l in $lines) { if ($l -match '^(A_Get|B_Get|Twice|Thrice) ([0-9a-f]+)$') { $t[$Matches[1]] = $Matches[2] } }
    $t
}
# The trace's (site -> target -> count) and site shapes.
function Read-Trace([string]$path) {
    $sites = @{}
    foreach ($l in Get-Content $path) {
        if ($l -match '^([IJ]) ([0-9a-f]+) (\S+) (\S+) (\S+) (\d+)$') {
            $s = "$($Matches[2]) $($Matches[3]) $($Matches[4])"
            if (-not $sites[$s]) { $sites[$s] = @{} }
            $sites[$s][$Matches[5]] = [int]$Matches[6]
        }
    }
    $sites
}
function Check-Counts($sites, $t, [string]$run) {
    $virt = $sites.Keys | Where-Object { $sites[$_][$t.A_Get] -eq 1700 -and $sites[$_][$t.B_Get] -eq 500 }
    Check ([bool]$virt) "${run}: one site calls A::Get 1700 times (two threads) and B::Get 500 times"
    if ($virt) { Check (@($virt)[0] -match ' mem 8$') "${run}: that site is call [reg+8] (slot 2): '$(@($virt)[0])'" }
    $fp = $sites.Keys | Where-Object { $sites[$_][$t.Twice] -eq 300 -and $sites[$_][$t.Thrice] -eq 200 }
    Check ([bool]$fp) "${run}: one site calls Twice 300 times and Thrice 200 times"
}

# 1. A whole run: the file written at exit.
$env:DRTRACE_SELFTEST_HANG = $null
$lines = & $drrun -msgbox_mask 0 -c $client -module main -out $out -interval 0 -- $exe 2>&1 | ForEach-Object { "$_" }
Check ($LASTEXITCODE -eq 0) "exit run: drrun exit code 0 ($LASTEXITCODE)"
$t = Read-Targets $lines
$file = Get-ChildItem $out -Filter 'ts2drtrace-*.txt' | Select-Object -First 1
Check ([bool]$file) 'exit run: trace file written'
if ($file) {
    $text = Get-Content $file.FullName
    Check ([bool]($text -match '^written at exit')) 'exit run: written at exit'
    Check ($text[-1] -eq 'end') 'exit run: file ends with "end"'
    Check-Counts (Read-Trace $file.FullName) $t 'exit run'
    Remove-Item $file.FullName
}

# 2. A killed run: only the periodic write survives.
$env:DRTRACE_SELFTEST_HANG = '1'
$p = Start-Process $drrun -ArgumentList '-msgbox_mask', '0', '-c', "`"$client`"", '-module', 'main', '-out', "`"$out`"", '-interval', '1', '--', "`"$exe`"" `
     -WindowStyle Hidden -PassThru
$env:DRTRACE_SELFTEST_HANG = $null
$deadline = (Get-Date).AddSeconds(30)
$file = $null
while ((Get-Date) -lt $deadline) {
    $file = Get-ChildItem $out -Filter 'ts2drtrace-*.txt' | Select-Object -First 1
    if ($file -and (Select-String -Path $file.FullName -Pattern '^I .* 1700$' -Quiet)) { break }
    Start-Sleep -Milliseconds 300
}
$child = Get-Process drtrace_selftest -ErrorAction SilentlyContinue | Where-Object Path -eq $exe
Check ([bool]$child) 'killed run: the program runs as its own process under drrun'
$child | Stop-Process -Force
$p | Wait-Process -Timeout 10 -ErrorAction SilentlyContinue
if (-not $p.HasExited) { $p | Stop-Process -Force }
Check ([bool]$file) 'killed run: trace file written before the kill'
if ($file) {
    $text = Get-Content $file.FullName
    Check ([bool]($text -match '^written periodically')) 'killed run: the surviving file is a periodic write'
    Check ($text[-1] -eq 'end') 'killed run: file ends with "end"'
    Check-Counts (Read-Trace $file.FullName) $t 'killed run'
}
if ($failed) { "$failed check(s) failed"; exit 1 }
'all checks passed'
