# Controls the game copy in local/game (never the Steam install). The game runs through our host exe,
# ts2host.exe (host/), with our replacements installed; deploy.ps1 builds and copies it (start does).
#   game.ps1 start [-GameArgs '-w']   launch (refuses if an instance is already running)
#   game.ps1 stop                     force-close the game copy and its helper processes (writes
#                                     "killed: ..." to ts2exit.txt when the game was still running)
#   ts2exit.txt (beside ts2host.log)  after start: "exit code N (0x...)" once the game ends by
#                                     itself (a watcher started with it), with "trap fired" /
#                                     "trap not armed" for the host traps' codes; or the stop line
#   game.ps1 status                   print whether it's running
#   game.ps1 boot [-Wait 30]          start, wait, screenshot, stop: a boot smoke test
#   -Quiet (start/boot)               window off-screen, focus kept by the user's window, audio
#                                     muted (the host does it; for runs while the user is around)
#   -Original (start/boot)            run the untouched Sims2EP9.exe instead, without our code
#                                     (for comparing behaviour with the original)
#   -Reference (start/boot)           run the host without replacements (TS2HOST_NOHOOKS): the
#                                     original code with the host's control layer (milestone B)
#   -Seed N (start/boot)              replace the game's clock seeds with a fixed sequence from N
#                                     (TS2HOST_SEED, host/control_seed.cpp)
#   -Draws (start/boot, with -Seed)   count generator draws for the "draws" control command
#                                     (TS2HOST_DRAWS; replacement runs only)
#   -Coverage LIST (start/boot)       first-call breakpoints on the original functions in LIST (a site
#                                     list from tools/coverage.py sites; TS2HOST_COVERAGE, a diagnostic):
#                                     the host writes ts2coverage.txt beside its log
#   -FrameClock (start/boot)          the clocks the game reads advance by a fixed frame time per
#                                     framework tick (TS2HOST_FRAMECLOCK=1, docs/ui-testing.md)
#   -DeviceLog SPEC (start/boot)      log the game's Direct3D 9 calls (TS2HOST_DEVLOG): SPEC 'on' for
#                                     per-frame digests only, or frames to list in full ('900,4000-4002');
#                                     the host writes ts2devlog.txt beside its log (tools/devlog.py)
#   -Instance N                      act on local/game-N (tools/instances.ps1) instead of local/game:
#                                     never deploys (deploy.ps1 or smoke.py first), only refuses when
#                                     that instance runs; other instances may run beside it
#   -NoDeploy (start/boot)            instance 0: start what is deployed, without building
#   -DryRun (start)                   print what would be launched, launch nothing
#   -FastPresent SPEC (start/boot)    TS2HOST_PRESENT_EVERY=SPEC: only every Nth Present ('10') or one per N ms ('250ms')
#                                     reaches Direct3D, for faster test runs (src/hook/frameshot.h; off by default; without
#                                     the switch the caller's TS2HOST_PRESENT_EVERY, if any, is left as it is)
#   -Unmapped (start)                 our own standalone exe instead of the host, with nothing of Sims2EP9.exe mapped:
#                                     build\Release\boot_window_unmapped.exe (Invoke-Build boot_window_unmapped), copied into
#                                     the instance for the run and removed when it ends. Takes the host's control commands
#                                     and writes ts2host.log and ts2exit.txt as it does (standalone/boot_control.h;
#                                     docs/subsystems/startup/boot-gate.md). Only with -Instance 1..99: never instance 0,
#                                     whose user data is the player's own. A class we haven't built ends it (exit code 3).
#                                     stop fails when Documents\EA Games is not as it was at the start.
#   TS2_DRTRACE=1 in the environment  start runs the host under DynamoRIO (tools/drtrace.ps1, a trial)
#   TS2HOST_PROFILE=1 in the environment  the host's sampling profiler (host/control_profile.cpp; TS2HOST_PROFILE_MS,
#                                     TS2HOST_PROFILE_THREADS): ts2profile-<start>-<pid>.txt and the host's map beside it
#                                     in local/profile/ (tools/profile.py; docs/coverage.md "Where the time goes")
param(
    [Parameter(Mandatory)][ValidateSet('start', 'stop', 'status', 'boot')][string]$Action,
    [string]$GameArgs = '-w',
    [int]$Wait = 30,
    [switch]$Quiet,
    [switch]$Original,
    [switch]$Reference,
    [string]$Seed,
    [switch]$Draws,
    [string]$Coverage,
    [switch]$FrameClock,
    [string]$DeviceLog,
    [int]$Instance = 0,
    [switch]$NoDeploy,
    [string]$FastPresent,
    [switch]$Unmapped,
    [switch]$DryRun
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\common.ps1"
$inst = Get-Instance $Instance
$bin  = $inst.Bin

# The standalone exe (-Unmapped) running from this instance's folder; common.ps1 knows the host and the original only.
$unmappedExe = "$bin\boot_window_unmapped.exe"
function Get-Unmapped {
    Get-Process boot_window_unmapped -ErrorAction SilentlyContinue | Where-Object {
        $path = try { $_.Path } catch { $null }
        if (-not $path) { $path = (Get-CimInstance Win32_Process -Filter "ProcessId=$($_.Id)" -ErrorAction SilentlyContinue).ExecutablePath }
        $path -eq $unmappedExe
    }
}
function Get-Game { Get-InstanceProcess $Instance; Get-Unmapped }

# How the last run ended: start removes ts2exit.txt (next to ts2host.log) and starts a hidden watcher that holds a handle
# on the game process and, when it ends, writes one line there: "exit code N (0xNNNNNNNN)", plus what a host code means
# (trap fired / trap not armed, lane GE's traps). stop writes "killed: ..." there first when it force-closes a running
# game, and the watcher then leaves that line alone, so a killed run never reports the kill's code as the game's.
$exitFile = "$bin\ts2exit.txt"
# A -Unmapped run's watcher then removes the copied exe ($Remove): its being gone says that the line is final. It makes the
# file $Ready once it holds the process, whose code nobody could tell after an end before that.
$watcherScript = @'
param([int]$Id, [string]$Out, [string]$HostLog, [string]$Remove, [string]$Ready)
try { $p = [System.Diagnostics.Process]::GetProcessById($Id); $null = $p.Handle } catch { exit }
if ($Ready) { Set-Content -Path $Ready -Value $Id }
$p.WaitForExit()
$code = $p.ExitCode
$line = 'exit code {0} (0x{1:X8})' -f $code, $code
if ($code -eq 0x54524150) { $line += ': trap fired (the host log has a "trap: original" line)' }
elseif ($code -eq 1 -and (Test-Path $HostLog) -and (Select-String -Path $HostLog -SimpleMatch "can't be guarded" -Quiet)) { $line += ': trap not armed (see the host log)' }
Start-Sleep -Milliseconds 300   # stop writes its "killed" line before Stop-Process; let it land
if (-not ((Test-Path $Out) -and (Select-String -Path $Out -Pattern '^killed' -Quiet))) { Set-Content -Path $Out -Value $line -Encoding ascii }
for ($i = 0; $Remove -and (Test-Path $Remove) -and $i -lt 20; $i++) { Remove-Item $Remove -Force -ErrorAction SilentlyContinue; Start-Sleep -Milliseconds 100 }
'@
function Start-ExitWatcher([int]$Id, [string]$Remove, [string]$Ready) {
    $text = "& { $watcherScript } -Id $Id -Out '$exitFile' -HostLog '$bin\ts2host.log' -Remove '$Remove' -Ready '$Ready'"
    $encoded = [Convert]::ToBase64String([System.Text.Encoding]::Unicode.GetBytes($text))
    Start-Process powershell.exe -WindowStyle Hidden -ArgumentList '-NoProfile', '-NonInteractive', '-EncodedCommand', $encoded | Out-Null
}

# A traced run's map (TS2_SLOTTRACE build, TS2HOST_SLOTTRACE armed; src/hook/slottrace.h, tools/slotrecv.py): the host's
# vtables are named from the linker map of the same link, so the run keeps it: <run>.map beside
# ts2slottrace-<start>-<pid>.txt, the map's stamp, base and `??_7` (vtable) lines only. The build's map is taken only when
# its "Timestamp is" is the deployed ts2host.exe's PE stamp (the run header's `host` stamp); slotrecv checks it again.
function Get-PeStamp([string]$Path) {
    $fs = [IO.File]::OpenRead($Path)
    try { $b = New-Object byte[] 4096; $null = $fs.Read($b, 0, 4096) } finally { $fs.Close() }
    [BitConverter]::ToUInt32($b, [BitConverter]::ToInt32($b, 0x3c) + 8)
}
# A profiled run (TS2HOST_PROFILE, host/control_profile.cpp; tools/profile.py) keeps its map the same way, function symbol
# lines only, beside ts2profile-<start>-<pid>.txt in local/profile/ (TS2HOST_PROFILE_DIR, set here).
function Save-RunMap([int]$GamePid, [string]$Kind, [string]$Dir, [string]$Keep) {
    $from = if ($env:TS2_DEPLOY_BUILD) { Join-Path $root $env:TS2_DEPLOY_BUILD } else { $build }
    $map = "$from\Release\ts2host.map"
    if (-not (Test-Path $map)) { "${Kind}: no $map; host code of this run can't be named"; return }
    $lines = [Collections.Generic.List[string]]::new()
    $stamp = $null
    foreach ($l in [IO.File]::ReadLines($map)) {
        if ($l -match 'Timestamp is ([0-9a-fA-F]+)') { $stamp = [Convert]::ToUInt32($Matches[1], 16); $lines.Add($l) }
        elseif ($l -match 'Preferred load address' -or $l -match $Keep) { $lines.Add($l) }
    }
    $exeStamp = Get-PeStamp "$bin\ts2host.exe"
    if ($stamp -ne $exeStamp) { '{3}: {0} is not the deployed host''s (stamp {1:x8}, exe {2:x8}); no map kept' -f $map, $stamp, $exeStamp, $Kind; return }
    $deadline = (Get-Date).AddSeconds(60)
    while (-not ($run = Get-ChildItem "$Dir\ts2$Kind-*-$GamePid.txt" -ErrorAction SilentlyContinue | Select-Object -First 1)) {
        if ((Get-Date) -gt $deadline -or -not (Get-Process -Id $GamePid -ErrorAction SilentlyContinue)) {
            "${Kind}: no ts2$Kind-*-$GamePid.txt within 60 s; no map kept"; return
        }
        Start-Sleep -Milliseconds 500
    }
    # the source commit the deployed build was made from (every start rebuilds the working tree, so HEAD now is the
    # build's; " dirty" when tracked files differ from it): tools/slotrecv.py takes it as the rows' --since
    $symbols = $lines.Count - 2
    $head = (& git -C $root rev-parse HEAD 2>$null)
    if ($LASTEXITCODE -eq 0 -and $head) {
        $dirty = (& git -C $root status --porcelain --untracked-files=no 2>$null)
        $lines.Insert(0, "Source commit is $($head.Trim())$(if ($dirty) { ' dirty' })")
    }
    $out = [IO.Path]::ChangeExtension($run.FullName, '.map')
    [IO.File]::WriteAllLines($out, $lines)
    "${Kind}: kept $symbols symbol line(s) of the map as $out"
}

# ---- -Unmapped ----
# Documents\EA Games, a line for each file (name, size, time): an -Unmapped run must leave it alone. Kept from start to stop.
$playersListing = "$bin\ts2documents.txt"
$changedListing = "$bin\ts2documents-changed.txt" # what stop found, until the next unmapped start
$watching = "$bin\ts2watching.txt" # the exit watcher holds the process
# A listing still there at a start is of an unmapped run nobody stopped. Too late to compare: the player may have played since.
function Remove-OldListing {
    if (-not (Test-Path $playersListing)) { return }
    "note: an unmapped run in instance $Instance was never stopped (game.ps1 stop): whether it changed Documents\EA Games was not checked"
    Remove-Item $playersListing
}
function Get-PlayersListing {
    'listing of Documents\EA Games' # never empty: Compare-Object refuses that
    Get-ChildItem -LiteralPath (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'EA Games') -Recurse -Force -ErrorAction SilentlyContinue |
        ForEach-Object { "$($_.FullName)|$(if ($_.PSIsContainer) { 'dir' } else { $_.Length })|$($_.LastWriteTimeUtc.Ticks)" }
}

function Start-Unmapped {
    if ($Instance -lt 1 -or $Instance -gt 99) { throw "-Unmapped needs -Instance 1..99, not $Instance (0 is the shared local\game source copy)" }
    $hostOnly = @{ Original = $Original; Reference = $Reference; Seed = $Seed; Draws = $Draws; Coverage = $Coverage; FrameClock = $FrameClock; DeviceLog = $DeviceLog }
    $given = @($hostOnly.Keys | Where-Object { $hostOnly[$_] } | Sort-Object)
    if ($given) { throw "-Unmapped has no -$($given -join ', -'): the host does these (host/control.cpp)" }
    foreach ($folder in $bin, $inst.UserData, $inst.AllUsers) {
        if (-not $folder.StartsWith("$local\", [StringComparison]::OrdinalIgnoreCase)) { throw "$folder is not under $local" }
        if ($folder -match '\s') { throw "the game splits its command line at spaces: $folder" }
    }
    $built = "$build\Release\boot_window_unmapped.exe"
    $arguments = @($GameArgs -split ' ' | Where-Object { $_ }) + '-nosound', "-activeUserDataDir:$($inst.UserData)", "-activeAllUsersDataDir:$($inst.AllUsers)"
    if ($DryRun) {
        "would start $unmappedExe in $bin with '$arguments'" + $(if ($Quiet) { ', quiet' }) + $(if ($FastPresent) { ", fast present $FastPresent" })
        if (Test-Path -LiteralPath $built) { "built: $((Get-Item -LiteralPath $built).LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'))" } else { "not built: $built (Invoke-Build boot_window_unmapped)" }
        return
    }
    if (-not (Test-Path -LiteralPath $built)) { throw "$built is not built (Invoke-Build boot_window_unmapped)" }
    if (-not (Test-Path $bin)) { throw "no instance $Instance ($($inst.Root)): tools/instances.ps1 create" }
    if (Get-Game | Where-Object ProcessName -ne 'crashpad_handler') { throw "instance $Instance is already running" }
    if (Get-InstanceProcess 0) { throw 'the game is running from local\game: it writes to Documents\EA Games, which an unmapped run checks' }

    New-Item -ItemType Directory -Force $inst.UserData, $inst.AllUsers | Out-Null
    Remove-OldListing
    # what earlier runs left, the host's included: never read as this run's
    Remove-Item $changedListing, "$bin\ts2host.log", "$bin\ts2control.txt", $exitFile, $watching, "$bin\ts2wintree.txt", "$bin\ts2services.txt", "$bin\ts2devlog.txt", "$bin\ts2coverage.txt", "$bin\ts2frame-*.bmp" -ErrorAction SilentlyContinue
    Get-PlayersListing | Set-Content $playersListing -Encoding utf8
    $settings = @{
        TS2_BOOT_CONTROL = '1'; TS2_UNBUILT = 'stop'; TS2REIMPL_QUIET = $(if ($Quiet) { '1' })
        TS2_BOOT_STOP = $null; TS2_BOOT_NEIGHBORHOOD = $null; TS2_BOOT_LOT = $null
        TS2HOST_PRESENT_EVERY = $(if ($FastPresent) { $FastPresent } else { $env:TS2HOST_PRESENT_EVERY })
    }
    $before = @{}
    foreach ($name in $settings.Keys) { $before[$name] = [Environment]::GetEnvironmentVariable($name) }
    try {
        foreach ($name in $settings.Keys) { [Environment]::SetEnvironmentVariable($name, $settings[$name]) }
        Copy-Item -LiteralPath $built $unmappedExe -Force
        # What it prints before it has opened ts2host.log (a refusal) goes to these two.
        $p = Start-Process $unmappedExe -WorkingDirectory $bin -ArgumentList $arguments -PassThru -NoNewWindow -RedirectStandardOutput "$bin\ts2boot.out" -RedirectStandardError "$bin\ts2boot.err"
        $null = $p.Handle # kept open, or the exit code is lost
    } finally {
        foreach ($name in $before.Keys) { [Environment]::SetEnvironmentVariable($name, $before[$name]) }
    }
    Start-ExitWatcher $p.Id $unmappedExe $watching
    # It opens the log once its own checks have passed (exit code 2: they did not).
    for ($i = 0; $i -lt 600 -and -not $p.HasExited -and -not ((Test-Path "$bin\ts2host.log") -and (Test-Path $watching)); $i++) { Start-Sleep -Milliseconds 50 }
    if (-not (Test-Path "$bin\ts2host.log")) {
        $why = if ($p.HasExited) { "ended with code $($p.ExitCode)" } else { 'opened no log within 30 s' }
        $said = (Get-Content "$bin\ts2boot.err" -ErrorAction SilentlyContinue) -join ' / '
        Stop-Game
        throw "boot_window_unmapped ${why}: $said"
    }
    if ($p.HasExited) { # perhaps before the watcher was there
        Set-Content -Path $exitFile -Value ('exit code {0} (0x{0:X8})' -f $p.ExitCode) -Encoding ascii
        Remove-Item -LiteralPath $unmappedExe -Force -ErrorAction SilentlyContinue
    }
    "started pid $($p.Id) with '$arguments' (instance $Instance, unmapped)"
}

# Ends an -Unmapped run, or clears up after one that has ended: the copied exe goes, and Documents\EA Games is compared.
function Complete-Unmapped {
    # Windows holds the exe for a moment after its process is gone.
    for ($i = 0; (Test-Path -LiteralPath $unmappedExe) -and $i -lt 50; $i++) {
        Remove-Item -LiteralPath $unmappedExe -Force -ErrorAction SilentlyContinue
        if (Test-Path -LiteralPath $unmappedExe) { Start-Sleep -Milliseconds 100 }
    }
    if (Test-Path -LiteralPath $unmappedExe) { Write-Warning "could not remove $unmappedExe" }
    Remove-Item $watching -ErrorAction SilentlyContinue
    if (-not (Test-Path $playersListing)) { return }
    $changed = @(Compare-Object (Get-Content $playersListing -Encoding utf8) @(Get-PlayersListing))
    if ($changed) {
        $lines = @($changed | ForEach-Object { "$($_.SideIndicator) $($_.InputObject)" })
        $lines | Set-Content $changedListing -Encoding utf8
    }
    Remove-Item $playersListing
    if ($changed) { throw "Documents\EA Games changed during the unmapped run ($($lines.Count) lines in $changedListing): $(($lines | Select-Object -First 5) -join '; ')" }
}

function Stop-Game {
    $g = @(Get-Game)
    if ($g | Where-Object ProcessName -in 'Sims2EP9', 'ts2host', 'boot_window_unmapped') {
        Set-Content -Path $exitFile -Value 'killed: game.ps1 stop force-closed the game (Stop-Process -Force); no exit code of its own' -Encoding ascii
    }
    $g | Stop-Process -Force
    Complete-Unmapped
}

switch ($Action) {
    'status' { $g = Get-Game; if ($g) { $g | Select-Object Id, ProcessName, Responding, @{n = 'MB'; e = { [int]($_.WS / 1MB) } } } else { 'not running' } }
    'stop' {
        Stop-Game
        'stopped'
    }
    'start' {
        if ($Unmapped) { Start-Unmapped; return }
        if ($Instance -gt 0) {
            if (-not (Test-Path $bin)) { throw "no instance $Instance ($($inst.Root)): tools/instances.ps1 create" }
            if ($Original) { throw '-Original runs the untouched exe, which uses the shared mutex, Steam and Documents: not in an instance' }
            if (Get-Game | Where-Object ProcessName -ne 'crashpad_handler') { throw "instance $Instance is already running" }
            if (-not (Test-Path "$bin\ts2deploy.txt")) { throw "instance $Instance has no deployed host: run deploy.ps1 (or smoke.py) first" }
        } elseif (-not $DryRun -and (Get-SharedGameProcess)) { throw 'A game instance is already running' }
        # Quiet mode is our code (the host); the untouched exe would show its window.
        if ($Original -and $Quiet) { throw '-Quiet needs the host: the original exe runs visibly (only when the user is away)' }
        if (-not $Original -and $Instance -eq 0 -and -not $NoDeploy -and -not $DryRun) { & "$PSScriptRoot\deploy.ps1" | Out-Null }
        $exe = if ($Original) { "$bin\Sims2EP9.exe" } else { "$bin\ts2host.exe" }
        $argList = @($GameArgs -split ' ' | Where-Object { $_ })
        if ($Instance -eq 0) {
            foreach ($folder in $inst.UserData, $inst.AllUsers) {
                if (-not $folder.StartsWith("$local\", [StringComparison]::OrdinalIgnoreCase)) { throw "$folder is not under $local" }
                if ($folder -match '\s') { throw "the game splits its command line at spaces: $folder" }
            }
            if (-not ($argList | Where-Object { $_ -imatch '^[-/\\]activeUserDataDir:' })) { $argList += "-activeUserDataDir:$($inst.UserData)\" }
            if (-not ($argList | Where-Object { $_ -imatch '^[-/\\]activeAllUsersDataDir:' })) { $argList += "-activeAllUsersDataDir:$($inst.AllUsers)\" }
        }
        $shownArgs = $argList -join ' '
        if ($DryRun) {
            "would start $exe in $bin with '$shownArgs'" + $(if ($Quiet) { ', quiet' } else { '' }) + $(if ($Seed) { ", seed $Seed" } else { '' }) + $(if ($FrameClock) { ', frame clock' } else { '' }) + $(if ($DeviceLog) { ", device log $DeviceLog" } else { '' }) + $(if ($FastPresent) { ", fast present $FastPresent" } else { '' })
            if (Test-Path "$bin\ts2deploy.txt") { "deployed: $(Get-Content "$bin\ts2deploy.txt" -TotalCount 1)" }
            return
        }
        if ($Instance -eq 0) { New-Item -ItemType Directory -Force $inst.UserData, $inst.AllUsers | Out-Null }
        Remove-OldListing
        if (-not (Test-Path "$bin\steam_appid.txt")) { Set-Content "$bin\steam_appid.txt" '3314070' -Encoding ascii -NoNewline }
        if ($Quiet) { $env:TS2REIMPL_QUIET = '1' } else { Remove-Item Env:TS2REIMPL_QUIET -ErrorAction SilentlyContinue }
        if ($Reference) { $env:TS2HOST_NOHOOKS = '1' } else { Remove-Item Env:TS2HOST_NOHOOKS -ErrorAction SilentlyContinue }
        if ($Seed) { $env:TS2HOST_SEED = $Seed } else { Remove-Item Env:TS2HOST_SEED -ErrorAction SilentlyContinue }
        if ($Draws) { $env:TS2HOST_DRAWS = '1' } else { Remove-Item Env:TS2HOST_DRAWS -ErrorAction SilentlyContinue }
        if ($Coverage) { $env:TS2HOST_COVERAGE = (Resolve-Path $Coverage).Path } else { Remove-Item Env:TS2HOST_COVERAGE -ErrorAction SilentlyContinue }
        Remove-Item "$bin\ts2coverage.txt" -ErrorAction SilentlyContinue # a previous run's: never read as this run's
        if ($FrameClock) { $env:TS2HOST_FRAMECLOCK = '1' } else { Remove-Item Env:TS2HOST_FRAMECLOCK -ErrorAction SilentlyContinue }
        if ($DeviceLog) { $env:TS2HOST_DEVLOG = $DeviceLog } else { Remove-Item Env:TS2HOST_DEVLOG -ErrorAction SilentlyContinue }
        $presentBefore = $env:TS2HOST_PRESENT_EVERY # put back after the start: the switch is for this run only
        if ($FastPresent) { $env:TS2HOST_PRESENT_EVERY = $FastPresent }
        # TS2HOST_PROFILE (set by the caller): the profile goes to local/profile/, where Save-RunMap puts the map beside it
        if ($env:TS2HOST_PROFILE -and $env:TS2HOST_PROFILE -ne '0') {
            $env:TS2HOST_PROFILE_DIR = "$local\profile"
            New-Item -ItemType Directory -Force $env:TS2HOST_PROFILE_DIR | Out-Null
        }
        # wintree, services: control commands' files (host/control_wintree.cpp, host/control_services.cpp)
        Remove-Item "$bin\ts2devlog.txt", "$bin\ts2wintree.txt", "$bin\ts2services.txt" -ErrorAction SilentlyContinue
        # frameshot captures (src/hook/frameshot.h) a run that stopped early left unconverted: never read as this run's
        Remove-Item "$bin\ts2frame-*.bmp" -ErrorAction SilentlyContinue
        # control commands: cleared here, not by the host, whose start can outlast a scenario's first "wait" (host/control.cpp)
        Remove-Item "$bin\ts2control.txt" -ErrorAction SilentlyContinue
        Remove-Item $exitFile -ErrorAction SilentlyContinue
        # TS2_DRTRACE: under DynamoRIO with the indirect-call client (tools/drtrace.ps1, a trial); $p is still the game
        $p = if ($env:TS2_DRTRACE -and -not $Original) { & "$PSScriptRoot\drtrace.ps1" -Launch -Bin $bin -Exe $exe -GameArgs $argList }
             elseif ($argList) { Start-Process $exe -WorkingDirectory $bin -ArgumentList $argList -PassThru }
             else { Start-Process $exe -WorkingDirectory $bin -PassThru }
        if ($FastPresent) { if ($null -eq $presentBefore) { Remove-Item Env:TS2HOST_PRESENT_EVERY -ErrorAction SilentlyContinue } else { $env:TS2HOST_PRESENT_EVERY = $presentBefore } }
        Start-ExitWatcher $p.Id
        "started pid $($p.Id) with '$GameArgs'" + $(if ($Instance -gt 0) { " (instance $Instance)" } else { '' })
        if ($env:TS2_SLOTTRACE -and $env:TS2HOST_SLOTTRACE -and -not $Original) { Save-RunMap $p.Id 'slottrace' $bin '\?\?_7' }
        if ($env:TS2HOST_PROFILE -and $env:TS2HOST_PROFILE -ne '0' -and -not $Original) {
            Save-RunMap $p.Id 'profile' $env:TS2HOST_PROFILE_DIR '^\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+\S+\s+[0-9a-fA-F]{8}\s+f\s'
        }
    }
    'boot' {
        if ($Unmapped) { throw 'boot takes a screenshot of the host''s window: for -Unmapped use tools/boot_window.ps1 or scenario.ps1' }
        & $PSCommandPath start -GameArgs $GameArgs -Quiet:$Quiet -Original:$Original -Reference:$Reference -Seed $Seed -Draws:$Draws -Coverage $Coverage -FrameClock:$FrameClock -DeviceLog $DeviceLog -Instance $Instance -NoDeploy:$NoDeploy
        Start-Sleep $Wait
        $g = Get-Game | Where-Object ProcessName -in 'Sims2EP9', 'ts2host'
        if (-not $g) { 'game exited during boot'; exit 1 }
        & "$PSScriptRoot\screenshot.ps1" -Instance $Instance
        & $PSCommandPath stop -Instance $Instance | Out-Null
        'boot ok'
    }
}
