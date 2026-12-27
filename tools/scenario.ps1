# Runs a scripted in-game scenario against the game copy. Steps are separated by ';':
#   start            launch the game (windowed)       wait:N        sleep N seconds
#   click:X,Y        left-click client coordinates     key:0xNN      press a virtual key
#   type:TEXT        post TEXT as WM_CHAR messages (the focused text field; click.ps1 -Text)
#   shot[:name]      screenshot to local/screenshots   stop          force-close the game (no exit code)
#   quit[:N]         the game's own quit (host control "quit": no dialog, no save), then wait up to N s
#                    (default 120) for the process to end by itself; prints the exit line
#                    "exit code N (0x...)" from ts2exit.txt (game.ps1). Fails (and kills) at the deadline.
#                    Runs without a quit step print the line at the end ("killed: ..." after stop).
#   frame:NAME       capture the next frame the game presents, from Direct3D inside the process (host control
#                    "frameshot <stamp>-NAME", src/hook/frameshot.h): works in quiet runs and with the display asleep,
#                    unlike shot:. Waits up to 15 s for the host's "written" or "failed" line and prints it. At the end
#                    of the run every ts2frame-*.bmp in the game folder (also from ctl:frameshot X or ctl:atframe N
#                    frameshot X, named <stamp>-X) becomes local/screenshots/<stamp>-NAME.png and the BMPs are deleted.
#   log              print the last host log line (hook call counts)
#   cheat:TEXT       run a cheat-console command on the game's main thread (host/control.cpp)
#   ctl:TEXT         send a host control command (host/control.cpp), e.g. ctl:loadlot 6
#   press:PATH[,N]   press the UI button a window path names (host control "whenwin PATH press PATH", docs/ui-testing.md)
#                    as soon as it is shown, and wait (up to N s, default 60) for the host to say it was pressed. Fails when
#                    the window never shows, is disabled or isn't a button. The host reads commands in order, so the next
#                    step runs after the press: no fixed wait, and the same path may be pressed again. (ctl:press only
#                    logs a miss, and the run goes on.)
#   until:REGEX[,N]  wait (up to N s, default 120) until the host log matches REGEX
#   saved[:N]        wait (up to N s, default 120) for a finished neighbourhood save: a *_Neighborhood.package in the
#                    user data written since the last ctl: or until: step (or the last saved: step's writes), then 3 s
#                    without writes there. A lot load writes the neighbourhood too: put saved: right after the step
#                    that presses Save (ctl:press ...) or that sees it pressed (until:control: mark ...)
#   snap:NAME        copy the user-data folder to local/saves/<stamp>-NAME (for tools/savediff.py),
#                    and the host log beside it; keeps the newest -KeepSnapshots (12) snapshot folders.
#   keep:NAME        only the run's small files: local/saves/<stamp>-NAME.ts2host.log, .ts2devlog.txt,
#                    .ts2wintree.txt, .ts2services.txt, .ts2coverage.txt (those that exist) and .run.json
#                    Unchanged files are hardlinks into local/snapstore (tools/snapstore.py): never edit a
#                    snapshot's files in place (copy it first, or snapstore.break_link as setfunds.py does)
# Example (load Belladonna Cove from the main menu):
#   scenario.ps1 'start;wait:20;click:1004,660;wait:60;shot:hood;log;stop'
#   scenario.ps1 @live-belladonna -ResetUserData
# -Quiet starts the game in quiet mode; -Original runs the untouched exe instead of our host (game.ps1);
# -Reference runs the host without replacements; -Seed N fixes the game's clock seeds, -Draws counts
# generator draws (game.ps1). -Coverage LIST arms first-call coverage on the original functions in LIST (game.ps1;
# ts2coverage.txt in the game folder, copied beside each snap's host log; tools/coverage.py). -FrameClock runs the
# game's clocks at a fixed time per frame; -DeviceLog SPEC logs its Direct3D calls (game.ps1; ts2devlog.txt, copied
# beside each snap's host log as <stamp>-NAME.ts2devlog.txt; tools/devlog.py, docs/ui-testing.md); the "wintree" and
# "services" control commands' ts2wintree.txt and ts2services.txt are copied the same way (tools/services.py). -Baseline DIR makes -ResetUserData restore DIR (a prepared or edited
# user-data folder, kept under local/baselines/) instead of local/userdata-baseline.
# Parallel runs (tools/smoke.py): -Instance N runs in local/game-N (tools/instances.ps1) with its own
# user-data folder local/userdata-N (what -ResetUserData resets and snap: copies), never deploys (as
# -NoDeploy does for instance 0), and warns if the real Documents user-data folder changed meanwhile.
# Snapshots of instance runs are named <stamp>-iN-NAME; -SnapDir DIR puts them in DIR (not pruned).
# -FastPresent SPEC: the fast-present option for the run (game.ps1; TS2HOST_PRESENT_EVERY: N or Nms, off by default).
# -Unmapped runs our own standalone exe, without the original's image, in place of the host (game.ps1 -Unmapped;
# docs/subsystems/startup/boot-gate.md, "Scenarios without the image"). Only with -Instance 1..99. The steps are the same:
# click:, key: and type: go through the exe's control commands, and shot: is a frame: capture, since click.ps1 and
# screenshot.ps1 find the host's window only. The run also fails when Documents\EA Games changed.
# -DryRun prints the resolved steps and paths and runs nothing.
param([Parameter(Mandatory)][string]$Steps, [switch]$ResetUserData, [switch]$Quiet, [switch]$Original, [switch]$Reference, [string]$Seed, [switch]$Draws, [string]$Coverage, [switch]$FrameClock, [string]$DeviceLog, [string]$Baseline, [int]$KeepSnapshots = 12,
      [int]$Instance = 0, [switch]$NoDeploy, [string]$SnapDir, [string]$FastPresent, [switch]$Unmapped, [switch]$DryRun)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\common.ps1"
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$inst = Get-Instance $Instance
$bin = $inst.Bin
$live = $inst.UserData
$tag = if ($Instance -gt 0) { "$stamp-i$Instance" } else { $stamp }
# How the game is started. game.ps1 also says which switches go together: asked first, before anything is reset or started.
$startArguments = @{ GameArgs = '-w'; Quiet = $Quiet; Original = $Original; Reference = $Reference; Seed = $Seed; Draws = $Draws; Coverage = $Coverage;
    FrameClock = $FrameClock; DeviceLog = $DeviceLog; FastPresent = $FastPresent; Instance = $Instance; NoDeploy = $NoDeploy; Unmapped = $Unmapped }
if ($Unmapped) { $wouldStart = & "$PSScriptRoot\game.ps1" start @startArguments -DryRun }
# The game's processes: the host or the original (common.ps1), or the standalone exe of an -Unmapped run.
$programs = 'Sims2EP9', 'ts2host', 'boot_window_unmapped'
$unmappedExe = "$bin\boot_window_unmapped.exe"
function Get-RunProcess {
    if (-not $Unmapped) { return Get-InstanceProcess $Instance }
    Get-Process boot_window_unmapped -ErrorAction SilentlyContinue | Where-Object {
        $path = try { $_.Path } catch { $null }
        if (-not $path) { $path = (Get-CimInstance Win32_Process -Filter "ProcessId=$($_.Id)" -ErrorAction SilentlyContinue).ExecutablePath }
        $path -eq $unmappedExe
    }
}
$saves = if ($SnapDir) { $SnapDir } else { "$local\saves" }
# The run's conditions, written beside each snapshot as <stamp>-NAME.run.json (tools/lotcheck.py binds
# fixtures to them): the scenario text, the baseline restored by -ResetUserData, the seed and flags.
function Get-Sha256Text([string]$text) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    -join ($sha.ComputeHash([System.Text.Encoding]::UTF8.GetBytes($text)) | ForEach-Object { $_.ToString('x2') })
}
# Same digest as tree_digest() in tools/lotcheck.py: sorted "relpath<TAB>sha256" lines (lower-case,
# forward slashes, ordinal order), each ending in a newline.
function Get-TreeDigest([string]$dir) {
    $root = (Resolve-Path $dir).Path.TrimEnd('\') + '\'
    [string[]]$lines = Get-ChildItem $dir -Recurse -File | ForEach-Object {
        $rel = $_.FullName.Substring($root.Length).Replace('\', '/').ToLowerInvariant()
        "$rel`t$((Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant())"
    }
    [Array]::Sort($lines, [StringComparer]::Ordinal)
    Get-Sha256Text (($lines | ForEach-Object { "$_`n" }) -join '')
}
function Get-Deployed {
    if ($Unmapped) {
        $built = Get-Item "$build\Release\boot_window_unmapped.exe" -ErrorAction SilentlyContinue
        if (-not $built) { return $null }
        $dirty = if (& git -C $root status --porcelain --untracked-files=no) { ' dirty' }
        return "boot_window_unmapped, checkout $(& git -C $root rev-parse --short HEAD)$dirty, built $($built.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'))"
    }
    if (Test-Path "$bin\ts2deploy.txt") { Get-Content "$bin\ts2deploy.txt" -TotalCount 1 } else { $null }
}
# The newest write in the real Documents user-data folder: no tooling run may change it.
function Get-DocumentsStamp {
    $docs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'EA Games\The Sims 2 Legacy'
    if (-not (Test-Path $docs)) { return 'absent' }
    $newest = Get-ChildItem $docs -Recurse -Force -ErrorAction SilentlyContinue | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
    "$((Get-ChildItem $docs -Recurse -Force -ErrorAction SilentlyContinue | Measure-Object).Count) $($newest.FullName) $($newest.LastWriteTimeUtc.Ticks)"
}
$manifest = [ordered]@{ scenario = $Steps; seed = $Seed; reference = [bool]$Reference; draws = [bool]$Draws; coverage = [bool]$Coverage;
    frameclock = [bool]$FrameClock; devlog = $(if ($DeviceLog) { $DeviceLog } else { $null }); original = [bool]$Original; reset_userdata = [bool]$ResetUserData; baseline = $null; baseline_sha256 = $null }
if ($Instance -gt 0) { $manifest.instance = $Instance }
if ($Unmapped) { $manifest.unmapped = $true }
# '@name' runs tools/scenarios/name.txt (steps separated by ';' or newlines, '#' comments).
if ($Steps.StartsWith('@')) {
    $file = "$PSScriptRoot\scenarios\$($Steps.Substring(1)).txt"
    $manifest.scenario_sha256 = (Get-FileHash $file -Algorithm SHA256).Hash.ToLowerInvariant()
    $Steps = (Get-Content $file | ForEach-Object { ($_ -split '#')[0] }) -join ';'
} else {
    $manifest.scenario_sha256 = Get-Sha256Text $Steps
}
$stepList = @($Steps -split '[;\r\n]' | ForEach-Object { $_.Trim() } | Where-Object { $_ })
if ($DryRun) {
    "instance $Instance : game $bin, user data $live, snapshots $saves\$tag-NAME"
    "deployed: $(Get-Deployed)"
    $wouldStart
    if ($ResetUserData) { "reset user data from $(if ($Baseline) { $Baseline } else { "$local\userdata-baseline" })" }
    $stepList | ForEach-Object { "step: $_" }
    return
}
if ($Instance -gt 0 -and -not (Test-Path $bin)) { throw "no instance $Instance ($($inst.Root)): tools/instances.ps1 create" }
$documentsBefore = Get-DocumentsStamp
# -ResetUserData restores the game's user-data folder from the baseline first, so runs start from the
# same state. It mirrors the baseline (removing anything else in that folder), strictly under local/.
if ($ResetUserData) {
    if (-not $live.StartsWith("$local\", [StringComparison]::OrdinalIgnoreCase)) {
        throw "refusing to -ResetUserData outside $local : $live"
    }
    $Baseline = (Resolve-Path $(if ($Baseline) { $Baseline } else { "$local\userdata-baseline" })).Path
    $manifest.baseline = $Baseline
    $manifest.baseline_sha256 = Get-TreeDigest $Baseline
    robocopy $Baseline $live /MIR /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "restoring user data failed ($LASTEXITCODE)" }
}
# Appends a host control command. The host polls the file, so a write can meet it briefly open: retry.
function Add-Control([string]$text) {
    for ($i = 0; ; $i++) {
        # .NET's append (write access only): Add-Content also opens the file for reading and failed with "Stream was
        # not readable" while the host had it open (smoke-1a96f5f-i3, three instances).
        try { [System.IO.File]::AppendAllText("$bin\ts2control.txt", "$text`r`n", [System.Text.Encoding]::ASCII); return }
        catch { if ($i -ge 200) { throw }; Start-Sleep -Milliseconds 50 }
    }
}

# The host log's text from byte $from on, and its length now. The host keeps the log open for writing.
function Read-HostLog([long]$from) {
    $fs = [System.IO.File]::Open("$bin\ts2host.log", 'Open', 'Read', 'ReadWrite, Delete')
    try {
        $end = $fs.Length
        [void]$fs.Seek($from, 'Begin')
        $text = [System.IO.StreamReader]::new($fs, [System.Text.Encoding]::ASCII).ReadToEnd()
    } finally { $fs.Dispose() }
    @{ Text = $text; End = $end }
}
# The press: step.
function Invoke-Press([string]$path, [int]$limit) {
    $from = (Read-HostLog ([System.IO.FileInfo]::new("$bin\ts2host.log").Length)).End
    Add-Control "whenwin $path press $path"
    $scale = if ($env:TS2_SCENARIO_TIMEOUT_SCALE) { [double]$env:TS2_SCENARIO_TIMEOUT_SCALE } else { 1 }
    $deadline = (Get-Date).AddSeconds($scale * $limit)
    # What control_ui.cpp logs for a press: "press PATH: <class> id ..." when it was pressed, else "press: disabled, not
    # pressed: PATH: ...", "press: not a button: PATH: ...", "press PATH: no shown window ..." or "... raised exception ...".
    $p = [regex]::Escape($path)
    $outcome = [regex]"(?m)control: (press ${p}(?::| raised) .*|press: (?:disabled, not pressed|not a button): ${p}: .*)\r?\n"
    for (;;) {
        $m = $outcome.Match((Read-HostLog $from).Text)
        if ($m.Success) {
            $line = $m.Groups[1].Value.Trim()
            if ($line -notmatch "^press ${p}: \S+ id ") { throw "press: $line" }
            return
        }
        if ((Get-Date) -gt $deadline) { throw "press: $path was not shown within $limit s" }
        if (-not (Get-RunProcess)) { throw "press: $path was not pressed and the game has exited" }
        Start-Sleep -Milliseconds 100
    }
}

# How the game ended (game.ps1 writes ts2exit.txt next to the host log: "exit code N (0x...)" when the game ended by itself,
# "killed: ..." when stop force-closed it): printed once, after a quit step or at the end of the run, and kept in the
# manifest (snap: steps after it carry it).
$exitReported = $false
function Write-ExitLine {
    # The watcher writes the line moments after the process ends. The standalone exe has written its own by then, without a
    # crash on its way out: the watcher's is there once the copied exe is gone. Test-Path throws Access is denied during
    # Windows's brief DELETE_PENDING window while the exe is being unlinked, which means it is still disappearing.
    $exeGone = { try { -not (Test-Path $unmappedExe) } catch { $false } }
    for ($i = 0; $i -lt 40 -and (-not (Test-Path "$bin\ts2exit.txt") -or ($Unmapped -and -not (& $exeGone))); $i++) { Start-Sleep -Milliseconds 250 }
    $line = if (Test-Path "$bin\ts2exit.txt") { (Get-Content "$bin\ts2exit.txt" -TotalCount 1) } else { 'exit code unknown: no ts2exit.txt (game started without game.ps1 start?)' }
    $manifest.exit = [string]$line
    Write-Output $line
    $script:exitReported = $true
}

# The run's frame captures (frame: steps, ctl:frameshot): each <bin>\ts2frame-LABEL.bmp becomes
# local/screenshots/LABEL.png (LABEL gets the run's stamp in front unless it has it already) and the BMP is deleted.
# A BMP that can't be read or converted stays, with a warning.
function Convert-Frames {
    $frames = @(Get-ChildItem "$bin\ts2frame-*.bmp" -ErrorAction SilentlyContinue)
    if (-not $frames.Count) { return }
    Add-Type -AssemblyName System.Drawing
    if (-not (Test-Path "$local\screenshots")) { New-Item -ItemType Directory "$local\screenshots" | Out-Null }
    foreach ($f in $frames) {
        $label = $f.BaseName.Substring('ts2frame-'.Length)
        if (-not $label.StartsWith($tag)) { $label = "$tag-$label" }
        $out = "$local\screenshots\$label.png"
        try {
            $image = [System.Drawing.Bitmap]::new($f.FullName)
            try { $image.Save($out, [System.Drawing.Imaging.ImageFormat]::Png); $size = "$($image.Width)x$($image.Height)" }
            finally { $image.Dispose() }
            Remove-Item $f.FullName -Force
            Write-Output "frame: $out ($size)"
        } catch {
            Write-Warning "frame: could not convert $($f.FullName): $($_.Exception.Message)"
        }
    }
}

# The frame: step (and -Unmapped's shot:).
function Invoke-FrameShot([string]$name) {
    $label = "$tag-$name"
    Add-Control "frameshot $label"
    # The capture happens at the next Present: wait for its outcome line (not an error if it never comes; the
    # game may be minimised or loading, and the BMP may still come later).
    $scale = if ($env:TS2_SCENARIO_TIMEOUT_SCALE) { [double]$env:TS2_SCENARIO_TIMEOUT_SCALE } else { 1 }
    $deadline = (Get-Date).AddSeconds($scale * 15)
    $pattern = "control: frameshot $([regex]::Escape($label)): (\d+x\d+ written|failed)"
    $outcome = $null
    while (-not $outcome -and (Get-Date) -lt $deadline) {
        $outcome = Select-String -Path "$bin\ts2host.log" -Pattern $pattern -ErrorAction SilentlyContinue | Select-Object -Last 1
        if (-not $outcome) { Start-Sleep -Milliseconds 250 }
    }
    if ($outcome) { Write-Output "frame: $($outcome.Line)" }
    else { Write-Output "frame: no outcome for '$label' within 15 s (see the host log's 'control: frameshot' lines)" }
}

# A failed run (a step throws, e.g. until: after the game faulted) keeps its host log and manifest as
# local/saves/<stamp>-failed.*, since the next run overwrites the live log.
$runStarted = Get-Date
$savedSince = $null
$stepMark = $null
try {
foreach ($step in $stepList) {
    $name, $arg = $step.Trim() -split ':', 2
    switch ($name) {
        'start' {
            & "$PSScriptRoot\game.ps1" start @startArguments
            # [string]: Get-Content's string carries PSPath and friends, which ConvertTo-Json wrote into run.json.
            $deployedLine = Get-Deployed
            $manifest.deployed = if ($deployedLine) { [string]$deployedLine } else { $null }
            if ($Instance -gt 0) { "deployed: $($manifest.deployed)" }
        }
        'stop'  { & "$PSScriptRoot\game.ps1" stop -Instance $Instance }
        'quit'  {
            # The game's own quit (host control "quit"), then wait for the process to end by itself.
            Add-Control 'quit'
            $scale = if ($env:TS2_SCENARIO_TIMEOUT_SCALE) { [double]$env:TS2_SCENARIO_TIMEOUT_SCALE } else { 1 }
            $deadline = (Get-Date).AddSeconds($scale * $(if ($arg) { [int]$arg } else { 120 }))
            while (Get-RunProcess | Where-Object ProcessName -in $programs) {
                if ((Get-Date) -gt $deadline) { throw "quit: the game did not exit within $(if ($arg) { $arg } else { 120 }) s" }
                Start-Sleep -Milliseconds 250
            }
            Write-ExitLine
        }
        'wait'  { Start-Sleep ([int]$arg) }
        'click' { $x, $y = $arg -split ','; if ($Unmapped) { Add-Control "click $x $y" } else { & "$PSScriptRoot\click.ps1" -X ([int]$x) -Y ([int]$y) -Instance $Instance } }
        'key'   { if ($Unmapped) { Add-Control "key $([Convert]::ToInt32($arg, 16))" } else { & "$PSScriptRoot\click.ps1" -Key ([Convert]::ToInt32($arg, 16)) -Instance $Instance } }
        'type'  { if ($Unmapped) { Add-Control "type $arg" } else { & "$PSScriptRoot\click.ps1" -Text $arg -Instance $Instance } }
        'shot'  { if ($Unmapped) { Invoke-FrameShot $(if ($arg) { $arg } else { 'shot' }) } else { & "$PSScriptRoot\screenshot.ps1" -Out "$local\screenshots\$tag-$(if ($arg) { $arg } else { 'shot' }).png" -Instance $Instance } }
        'frame' { Invoke-FrameShot $(if ($arg) { $arg } else { 'frame' }) }
        'log'   { Get-Content "$bin\ts2host.log" -Tail 1 }
        'ctl'   { Add-Control $arg; $stepMark = Get-Date }
        'press' {
            $path, $limit = $arg -split ',', 2
            Invoke-Press $path $(if ($limit) { [int]$limit } else { 60 })
            $stepMark = Get-Date
        }
        'cheat' { Add-Control "cheat $arg" }
        'snap'  {
            if (-not (Test-Path $saves)) { New-Item -ItemType Directory $saves | Out-Null }
            # The game's files can stay locked for a moment after a forced stop (smoke-f2daf79: the two Thumbnails
            # packages): wait for the instance's processes to be gone; snapstore retries locked files and prints errors.
            $deadline = (Get-Date).AddSeconds(30)
            while ((Get-RunProcess | Where-Object ProcessName -in $programs) -and (Get-Date) -lt $deadline) {
                Start-Sleep -Milliseconds 250
            }
            # tools/snapstore.py: the files the run left as they were are hardlinks to a content-addressed store
            # (local/snapstore), so a snapshot costs its changed files only (~60 MB of ~1 GB for lot-resave); it reads
            # as a robocopy copy did (contents and modification times). It retries files still locked for 30 s. Its
            # errors go to stderr as they are (2>&1 under ErrorActionPreference Stop would throw on the first line).
            $copyLog = & "$mainRoot\.venv\Scripts\python.exe" -I "$PSScriptRoot\snapstore.py" snap $live "$saves\$tag-$arg"
            if ($LASTEXITCODE -ne 0) {
                $copyLog | Select-Object -Last 10 | ForEach-Object { Write-Output "snapshot: $_" }
                throw "snapshot failed ($LASTEXITCODE)"
            }
            $copyLog | Select-Object -Last 1 | ForEach-Object { Write-Output "$_" }
            Copy-Item "$bin\ts2host.log" "$saves\$tag-$arg.ts2host.log"
            if (Test-Path "$bin\ts2coverage.txt") { Copy-Item "$bin\ts2coverage.txt" "$saves\$tag-$arg.ts2coverage.txt" }
            if (Test-Path "$bin\ts2devlog.txt") { Copy-Item "$bin\ts2devlog.txt" "$saves\$tag-$arg.ts2devlog.txt" }
            if (Test-Path "$bin\ts2wintree.txt") { Copy-Item "$bin\ts2wintree.txt" "$saves\$tag-$arg.ts2wintree.txt" }
            if (Test-Path "$bin\ts2services.txt") { Copy-Item "$bin\ts2services.txt" "$saves\$tag-$arg.ts2services.txt" }
            $manifest | ConvertTo-Json | Set-Content "$saves\$tag-$arg.run.json" -Encoding utf8
            Write-Output "snapshot: $saves\$tag-$arg"
            # Each snapshot is ~1 GB: keep the newest $KeepSnapshots folders (agreed with the user 2026-10-15, after the
            # disk filled). Their small .ts2host.log / .run.json files stay. Fixtures live in local\fixtures, untouched.
            # -SnapDir folders (smoke.py batches) are pruned by smoke.py, not here.
            if (-not $SnapDir) {
                $old = @(Get-ChildItem "$local\saves" -Directory | Where-Object { $_.Name -match '^\d{8}-\d{6}-' } |
                    Sort-Object Name -Descending | Select-Object -Skip $KeepSnapshots)
                $old | ForEach-Object {
                        # A file still open elsewhere must not fail the run: warn and leave it for the next snapshot.
                        try { Remove-Item $_.FullName -Recurse -Force -ErrorAction Stop }
                        catch { Write-Warning "could not prune $($_.TargetObject): $($_.Exception.Message)" }
                    }
                # Store objects no snapshot links any more (safe while other runs snapshot: snapstore retries).
                if ($old.Count) { & "$mainRoot\.venv\Scripts\python.exe" -I "$PSScriptRoot\snapstore.py" gc }
            }
        }
        'keep'  { # the run's small files only, no user-data snapshot (docs/ui-testing.md)
            if (-not (Test-Path $saves)) { New-Item -ItemType Directory $saves | Out-Null }
            foreach ($f in 'ts2host.log', 'ts2devlog.txt', 'ts2wintree.txt', 'ts2services.txt', 'ts2coverage.txt') {
                if (Test-Path "$bin\$f") { Copy-Item "$bin\$f" "$saves\$tag-$arg.$f" }
            }
            $manifest | ConvertTo-Json | Set-Content "$saves\$tag-$arg.run.json" -Encoding utf8
            Write-Output "kept: $saves\$tag-$arg.*"
        }
        'until' {
            $pattern, $limit = $arg -split ',', 2
            # TS2_SCENARIO_TIMEOUT_SCALE stretches every limit (slow diagnostic builds, e.g. build-espcheck).
            $scale = if ($env:TS2_SCENARIO_TIMEOUT_SCALE) { [double]$env:TS2_SCENARIO_TIMEOUT_SCALE } else { 1 }
            $deadline = (Get-Date).AddSeconds($scale * $(if ($limit) { [int]$limit } else { 120 }))
            while (-not (Select-String -Path "$bin\ts2host.log" -Pattern $pattern -Quiet -ErrorAction SilentlyContinue)) {
                if ((Get-Date) -gt $deadline) { throw "until: '$pattern' not seen in the host log" }
                # A game that has exited will never log it: fail now rather than at the deadline (unless -Original,
                # whose process also counts; Get-RunProcess finds both).
                if (-not (Get-RunProcess)) {
                    Start-Sleep -Milliseconds 500
                    if (-not (Select-String -Path "$bin\ts2host.log" -Pattern $pattern -Quiet -ErrorAction SilentlyContinue)) {
                        throw "until: '$pattern' not seen and the game has exited"
                    }
                }
                Start-Sleep -Milliseconds 250
            }
            $stepMark = Get-Date
        }
        'saved' {
            # A finished save: a neighbourhood's <hood>_Neighborhood.package written since the last ctl: or until:
            # step ended (or the last saved: step's last write, whichever is later), then no user-data file under Neighborhoods written for 3 s (the save writes the
            # characters' packages, the neighbourhood's and NeighborhoodManager.package within ~2 s).
            $scale = if ($env:TS2_SCENARIO_TIMEOUT_SCALE) { [double]$env:TS2_SCENARIO_TIMEOUT_SCALE } else { 1 }
            $deadline = (Get-Date).AddSeconds($scale * $(if ($arg) { [int]$arg } else { 120 }))
            if (-not $savedSince) { $savedSince = $runStarted }
            if ($stepMark -and $stepMark -gt $savedSince) { $savedSince = $stepMark }
            $hoods = "$live\Neighborhoods"
            for (;;) {
                $written = @(Get-ChildItem $hoods -Filter '*_Neighborhood.package' -Recurse -File -ErrorAction SilentlyContinue |
                    Where-Object { $_.LastWriteTime -gt $savedSince })
                if ($written.Count) {
                    $newest = Get-ChildItem $hoods -Recurse -File -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
                    if (((Get-Date) - $newest.LastWriteTime).TotalSeconds -ge 3) {
                        Write-Output "saved: $(($written | ForEach-Object Name) -join ', ') at $($written[0].LastWriteTime.ToString('HH:mm:ss')); last write $($newest.LastWriteTime.ToString('HH:mm:ss'))"
                        $savedSince = $newest.LastWriteTime
                        break
                    }
                }
                if ((Get-Date) -gt $deadline) { throw "saved: no neighbourhood save finished within $(if ($arg) { $arg } else { 120 }) s" }
                if (-not (Get-RunProcess)) { throw "saved: no neighbourhood save and the game has exited" }
                Start-Sleep -Milliseconds 500
            }
        }
        default { throw "unknown step '$step'" }
    }
}
if (-not $exitReported -and ($stepList | Where-Object { $_ -match '^(start|stop)\b' })) {
    if (Get-RunProcess | Where-Object ProcessName -in $programs) { Write-Output 'exit code: none yet, the game is still running' }
    else { Write-ExitLine }
}
# Compares Documents\EA Games with the start's listing and throws when it changed.
if ($Unmapped -and -not (Get-RunProcess)) { & "$PSScriptRoot\game.ps1" stop -Instance $Instance | Out-Null }
} catch {
    if (-not (Test-Path $saves)) { New-Item -ItemType Directory $saves | Out-Null }
    # A game that ended by itself (a fault, a trap) has its exit code; one still running is killed below.
    if (-not $exitReported -and -not (Get-RunProcess | Where-Object ProcessName -in $programs)) { Write-ExitLine }
    Copy-Item "$bin\ts2host.log" "$saves\$tag-failed.ts2host.log" -ErrorAction SilentlyContinue
    if ($DeviceLog) { Copy-Item "$bin\ts2devlog.txt" "$saves\$tag-failed.ts2devlog.txt" -ErrorAction SilentlyContinue }
    $manifest | ConvertTo-Json | Set-Content "$saves\$tag-failed.run.json" -Encoding utf8
    Write-Output "failed: $_ (host log kept as $saves\$tag-failed.ts2host.log)"
    # Don't leave the instance running: the next run would refuse to start.
    # -Unmapped: stop is also what compares Documents\EA Games, so what it says belongs to the failure.
    try { & "$PSScriptRoot\game.ps1" stop -Instance $Instance | Out-Null } catch { Write-Output "failed: game.ps1 stop: $_" }
    if ($Unmapped) { Copy-Item "$bin\ts2documents-changed.txt" "$saves\$tag-failed.ts2documents-changed.txt" -ErrorAction SilentlyContinue }
    throw
} finally {
    try { Convert-Frames } catch { Write-Warning "frame: converting the captures failed: $($_.Exception.Message)" }
    if ($null -ne $documentsBefore -and $documentsBefore -ne (Get-DocumentsStamp)) {
        Write-Output "WARNING: the Documents user-data folder changed during this scenario run (another game running, or a path the instance didn't redirect)"
    }
}
