# Indirect calls of the original's own code, recorded by DynamoRIO (a trial, lane 261122d; docs/coverage.md "Indirect
# calls of the original's own code (DynamoRIO trial)"). The game runs under drrun with our client
# (tools/drtrace/drtrace.c), which counts every indirect call and jump executed in the mapped image by (site, target);
# tools/drcalls.py names them.
#   drtrace.ps1 -Setup                 download DynamoRIO 11.3.0 into local\tools\dynamorio (once; never committed)
#                                      and build the client (build-drtrace\, tools/drtrace/build.ps1)
#   drtrace.ps1 'STEPS' [-Reference] [-Quiet] [-ResetUserData] [-Interval 10]
#                                      tools/scenario.ps1 STEPS with the game under DynamoRIO (TS2_DRTRACE=1, which
#                                      game.ps1 start honours), then copies the run's trace to
#                                      local\drtrace\<stamp>-<ours|ref>.txt with the host log and drrun's output beside
#                                      it. End STEPS with quit: (a clean exit writes the whole run); after stop: (or a
#                                      crash) the file is the last periodic write, every -Interval seconds.
#   drtrace.ps1 -Collect [-Name X]     copy the newest trace of the game folder to local\drtrace (after a manual
#                                      `$env:TS2_DRTRACE=1; game.ps1 start` run)
# Internal: game.ps1 start, with TS2_DRTRACE set, runs `drtrace.ps1 -Launch -Bin B -Exe E -GameArgs A`: it starts E under
# drrun and returns the game's process, not drrun's, so game.ps1's exit watcher and stop and scenario.ps1's waits all act
# on the game.
param([string]$Steps, [switch]$Setup, [switch]$Collect, [string]$Name, [switch]$Reference, [switch]$Quiet,
      [switch]$ResetUserData, [int]$Interval = 10,
      [switch]$Launch, [string]$Bin, [string]$Exe, [string[]]$GameArgs)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\common.ps1"

$drVersion = '11.3.0'
$drUrl = 'https://github.com/DynamoRIO/dynamorio/releases/download/release_11.3.0-1/DynamoRIO-Windows-11.3.0.zip'
$drSha256 = '5516b8b4c929885dc4172e088ed11ea5db967f80ed739a3e7925fe2cdd798c6d'
$drHome = "$local\tools\dynamorio"
$traceDir = "$local\drtrace"

function Get-DrRun {
    $d = Get-ChildItem "$drHome\*\DynamoRIO-Windows-*\bin32\drrun.exe" -ErrorAction SilentlyContinue | Sort-Object FullName | Select-Object -Last 1
    if (-not $d) { throw "no DynamoRIO in ${drHome}: tools/drtrace.ps1 -Setup" }
    $d.FullName
}

# The image's SizeOfImage (the client's range is kGameBase .. + this; host/main.cpp logs the same as "image mapped at").
function Get-ImageSize([string]$Bin) {
    $path = if ($env:TS2HOST_IMAGE) { $env:TS2HOST_IMAGE } else { "$Bin\Sims2EP9.unpacked.exe" }
    $fs = [IO.File]::OpenRead($path)
    try { $b = New-Object byte[] 4096; $null = $fs.Read($b, 0, 4096) } finally { $fs.Close() }
    [BitConverter]::ToUInt32($b, [BitConverter]::ToInt32($b, 0x3c) + 0x50)
}

# Starts $Exe under drrun with the client; returns the game's process (the one named like $Exe, from that path, that
# wasn't running before). -Launch.
function Start-DrTrace([string]$Bin, [string]$Exe, [string[]]$ArgList) {
    $procName = [IO.Path]::GetFileNameWithoutExtension($Exe)
    $client = "$root\build-drtrace\ts2drtrace.dll"
    if (-not (Test-Path $client)) { $client = & "$PSScriptRoot\drtrace\build.ps1" | Select-Object -Last 1 }
    $drrun = Get-DrRun
    $size = Get-ImageSize $Bin
    $interval = if ($env:TS2_DRTRACE_INTERVAL) { $env:TS2_DRTRACE_INTERVAL } else { '10' }
    Remove-Item "$Bin\ts2drtrace-*.txt", "$Bin\ts2drtrace-*.txt.tmp", "$Bin\ts2drrun.log", "$Bin\ts2drrun.err.log" -ErrorAction SilentlyContinue
    $before = @(Get-Process $procName -ErrorAction SilentlyContinue | ForEach-Object Id)
    # -msgbox_mask 0: DynamoRIO's own errors go to drrun's output (ts2drrun*.log), never a message box on the desktop.
    # TS2_DRTRACE_DROPTS: extra DynamoRIO options for the run (e.g. "-thread_private"), space separated
    # Default -disable_traces: with our hooks in, DynamoRIO 11.3 crashes in its own fragment lists about 30 s into
    # start-up (twice of two, 2026-11-22; the reference build does not); with traces off, or -thread_private, it runs.
    $extra = if ($env:TS2_DRTRACE_DROPTS) { @($env:TS2_DRTRACE_DROPTS -split ' ' | Where-Object { $_ }) } else { @('-disable_traces') }
    $drArgs = @('-msgbox_mask', '0') + $extra + @('-c', "`"$client`"", '-base', '0xa0000000', '-size', ('0x{0:x}' -f $size),
                '-interval', $interval, '--', "`"$Exe`"") + $ArgList
    # No -WindowStyle: drrun's start-up information could reach the game's first ShowWindow.
    $d = Start-Process $drrun -WorkingDirectory $Bin -ArgumentList $drArgs -PassThru `
         -RedirectStandardOutput "$Bin\ts2drrun.log" -RedirectStandardError "$Bin\ts2drrun.err.log"
    $deadline = (Get-Date).AddSeconds(60)
    while ((Get-Date) -lt $deadline) {
        $g = Get-Process $procName -ErrorAction SilentlyContinue | Where-Object { $_.Id -notin $before -and $_.Path -eq $Exe } | Select-Object -First 1
        if ($g) { "drtrace: drrun pid $($d.Id), game pid $($g.Id), range a0000000+$('{0:x}' -f $size)" | Out-Host; return $g }
        if ($d.HasExited) { break }
        Start-Sleep -Milliseconds 200
    }
    throw "drtrace: the game did not start under drrun (exit $(if ($d.HasExited) { $d.ExitCode } else { 'none, still running' })); see $Bin\ts2drrun.err.log"
}

function Save-Trace([string]$Bin, [string]$Tag) {
    $t = Get-ChildItem "$Bin\ts2drtrace-*.txt" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime | Select-Object -Last 1
    if (-not $t) { "drtrace: no ts2drtrace-*.txt in ${Bin} (did the client load? see ts2drrun.err.log)"; return }
    New-Item -ItemType Directory -Force $traceDir | Out-Null
    $stem = "$traceDir\$(Get-Date -Format 'yyyyMMdd-HHmmss')-$Tag"
    Copy-Item $t.FullName "$stem.txt"
    foreach ($f in 'ts2host.log', 'ts2drrun.log', 'ts2drrun.err.log', 'ts2exit.txt') {
        if (Test-Path "$Bin\$f") { Copy-Item "$Bin\$f" "$stem.$f" }
    }
    $head = Get-Content "$stem.txt" -TotalCount 8
    "drtrace: kept $stem.txt ($(($head | Select-String '^written') -replace '^written ', 'written ')); $(($head | Select-String '^pairs'))"
    "drtrace: names: .venv\Scripts\python -I tools\drcalls.py $stem.txt --unowned"
}

if ($Launch) { return Start-DrTrace $Bin $Exe $GameArgs }
$bin = (Get-Instance 0).Bin

if ($Setup) {
    if (-not (Get-ChildItem "$drHome\$drVersion\DynamoRIO-Windows-*\bin32\drrun.exe" -ErrorAction SilentlyContinue)) {
        New-Item -ItemType Directory -Force "$drHome\dl", "$drHome\$drVersion" | Out-Null
        $zip = "$drHome\dl\DynamoRIO-Windows-$drVersion.zip"
        if (-not (Test-Path $zip)) { & curl.exe -sL -o $zip $drUrl; if ($LASTEXITCODE) { throw "download failed: $drUrl" } }
        $sha = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
        if ($sha -ne $drSha256) { throw "$zip has sha256 $sha, expected $drSha256" }
        Expand-Archive $zip "$drHome\$drVersion"
    }
    "DynamoRIO: $(Get-DrRun)"
    & "$PSScriptRoot\drtrace\build.ps1"
    return
}
if ($Collect) { Save-Trace $bin $(if ($Name) { $Name } else { 'manual' }); return }
if (-not $Steps) { throw 'usage: drtrace.ps1 -Setup | drtrace.ps1 STEPS [-Reference] [-Quiet] | drtrace.ps1 -Collect' }

$null = Get-DrRun
$env:TS2_DRTRACE = '1'
$env:TS2_DRTRACE_INTERVAL = "$Interval"
try {
    & "$PSScriptRoot\scenario.ps1" $Steps -Reference:$Reference -Quiet:$Quiet -ResetUserData:$ResetUserData
} finally {
    Remove-Item Env:TS2_DRTRACE, Env:TS2_DRTRACE_INTERVAL -ErrorAction SilentlyContinue
}
# drrun ends with the game; a killed game's last periodic write is already in place.
$deadline = (Get-Date).AddSeconds(15)
while ((Get-Process drrun -ErrorAction SilentlyContinue | Where-Object Path -like "$drHome\*") -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 300 }
Save-Trace $bin $(if ($Reference) { 'ref' } else { 'ours' })
