# Step-wise game control (docs/ui-testing.md, "Step-wise mode"): one host control command per call, against a running
# game instance, with the host's answer and a frame capture back. For working out a scenario a step at a time.
#   gamectl.ps1 -Instance 19 start [-Seed N] [-ResetUserData]   start the instance quietly (game.ps1 start -Quiet)
#   gamectl.ps1 -Instance 19 stop                               force-close it (game.ps1 stop)
#   gamectl.ps1 -Instance 19 <control command...>                e.g. state, press a001/b2, whenwin 0/a dismiss a,
#                                                               camera, modal, loadlot 10 (host/control*.cpp)
# After a command: the host log's new "control:" lines (until none came for -Settle ms, or -Wait s passed), then
# unless -NoShot a frameshot (local/screenshots/<stamp>-i<N>-ctl-<word>.png). -Until REGEX waits for that log line
# instead (up to -Wait s), e.g. -Until 'state: changed: .*hood-ui 1' after a press that loads.
# The game must be quiet (-Quiet): no visible window, no real input. Never for instance 0 while validations run.
# No positional binding: every word not after a -Name is the command's (else "start" would bind to -Wait).
[CmdletBinding(PositionalBinding = $false)]
param([Parameter(Mandatory)][int]$Instance, [Parameter(ValueFromRemainingArguments)][string[]]$Command,
      [int]$Wait = 15, [int]$Settle = 1500, [string]$Until, [switch]$NoShot, [string]$Seed, [switch]$ResetUserData)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\common.ps1"
$inst = Get-Instance $Instance
$bin = $inst.Bin
$log = "$bin\ts2host.log"
$text = ($Command -join ' ').Trim()
if (-not $text) { throw 'no command (start, stop, or a host control command)' }

if ($text -eq 'start') {
    if ($ResetUserData) {
        if (-not $inst.UserData.StartsWith("$local\", [StringComparison]::OrdinalIgnoreCase)) {
            throw "refusing to -ResetUserData outside $local : $($inst.UserData)"
        }
        robocopy "$local\userdata-baseline" $inst.UserData /MIR /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
        if ($LASTEXITCODE -ge 8) { throw "restoring user data failed ($LASTEXITCODE)" }
    }
    $startedAt = (Get-Date).AddSeconds(-1)
    & "$PSScriptRoot\game.ps1" start -GameArgs '-w' -Quiet -Seed $Seed -Instance $Instance
    # Back once this run's host log is up (the host rewrites the last run's; its first line is stamped with the time
    # of day) and the control worker reads commands: later calls count log lines from there.
    $deadline = (Get-Date).AddSeconds(60)
    for (;;) {
        $first = if (Test-Path $log) { Get-Content $log -TotalCount 1 -ErrorAction SilentlyContinue } else { $null }
        $fresh = $false
        if ($first -match '^(\d\d:\d\d:\d\d)') { $fresh = [datetime]::ParseExact($Matches[1], 'HH:mm:ss', $null) -ge $startedAt } # (today's date: a start just before midnight waits out the deadline)
        if ($fresh -and (Select-String -Path $log -Pattern 'control: window .* subclassed' -Quiet)) { 'gamectl: host log up, control commands read'; return }
        if ((Get-Date) -gt $deadline) { throw 'gamectl: no fresh host log with the control worker within 60 s' }
        Start-Sleep -Milliseconds 250
    }
}
if ($text -eq 'stop') { & "$PSScriptRoot\game.ps1" stop -Instance $Instance; return }
if (-not (Get-InstanceProcess $Instance | Where-Object ProcessName -in 'Sims2EP9', 'ts2host')) { throw "instance $Instance is not running (gamectl.ps1 -Instance $Instance start)" }

# The host keeps its log open for writing: read it shared, whole, as lines (the last one may still be partial).
function Read-Lines {
    if (-not (Test-Path $log)) { return ,@() }
    $fs = [System.IO.File]::Open($log, 'Open', 'Read', 'ReadWrite, Delete')
    try { $text = [System.IO.StreamReader]::new($fs).ReadToEnd() } finally { $fs.Dispose() }
    return ,($text -split "`r?`n")
}
# Whole lines only: the last element (empty after the final newline, or a line still being written) is read again.
function Get-LineCount { [Math]::Max(0, (Read-Lines).Count - 1) }
function Send([string]$line) {
    for ($i = 0; ; $i++) {
        try { [System.IO.File]::AppendAllText("$bin\ts2control.txt", "$line`r`n", [System.Text.Encoding]::ASCII); return }
        catch { if ($i -ge 200) { throw }; Start-Sleep -Milliseconds 50 }
    }
}
function Read-NewLines([int]$from) { $all = Read-Lines; if ($all.Count -gt $from) { $all[$from..($all.Count - 1)] } }

$before = Get-LineCount
Send $text
$deadline = (Get-Date).AddSeconds($Wait)
$seen = 0
$quietSince = Get-Date
for (;;) {
    $new = @(Read-NewLines $before | Where-Object { $_ -match 'control: ' })
    if ($Until) {
        if ($new | Where-Object { $_ -match $Until }) { break }
    } elseif ($new.Count -ne $seen) {
        $seen = $new.Count
        $quietSince = Get-Date
    } elseif ($seen -gt 0 -and ((Get-Date) - $quietSince).TotalMilliseconds -ge $Settle) {
        break
    }
    if ((Get-Date) -gt $deadline) {
        if ($Until) { Write-Output "gamectl: '$Until' not seen within $Wait s" }
        break
    }
    Start-Sleep -Milliseconds 200
}
Read-NewLines $before | Where-Object { $_ -match 'control: ' } | ForEach-Object { $_ }

if ($NoShot) { return }
$word = ($text -split ' ')[0] -replace '[^A-Za-z0-9_-]', ''
$label = "$(Get-Date -Format 'yyyyMMdd-HHmmss')-i$Instance-ctl-$word"
$from = Get-LineCount
Send "frameshot $label"
$deadline = (Get-Date).AddSeconds(15)
$outcome = $null
while (-not $outcome -and (Get-Date) -lt $deadline) {
    $outcome = Read-NewLines $from | Where-Object { $_ -match "control: frameshot $([regex]::Escape($label)): (\d+x\d+ written|failed)" } | Select-Object -Last 1
    if (-not $outcome) { Start-Sleep -Milliseconds 250 }
}
$bmp = "$bin\ts2frame-$label.bmp"
if ($outcome -and (Test-Path $bmp)) {
    Add-Type -AssemblyName System.Drawing
    if (-not (Test-Path "$local\screenshots")) { New-Item -ItemType Directory "$local\screenshots" | Out-Null }
    $png = "$local\screenshots\$label.png"
    $image = [System.Drawing.Bitmap]::new($bmp)
    try { $image.Save($png, [System.Drawing.Imaging.ImageFormat]::Png) } finally { $image.Dispose() }
    Remove-Item $bmp -Force
    Write-Output "frame: $png"
} else {
    Write-Output "frame: none within 15 s ($(if ($outcome) { $outcome } else { 'no frameshot outcome line' }))"
}
