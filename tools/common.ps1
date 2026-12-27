# Shared paths for the tools, dot-sourced: . "$PSScriptRoot\common.ps1"
#   $root      this checkout (the main one, or a git worktree of it)
#   $mainRoot  the main checkout, which holds local/ (game copy, unpacked exe) and .venv/
#   $local     $mainRoot\local
#   $build     this checkout's build directory
$root     = (Resolve-Path "$PSScriptRoot\..").Path
$gitCommon = git -C $root rev-parse --path-format=absolute --git-common-dir 2>$null
$mainRoot = if ($gitCommon) { (Resolve-Path (Split-Path $gitCommon -Parent)).Path } else { $root }
$local    = "$mainRoot\local"
$build    = "$root\build"
# TS2_SLOTTRACE=1 in the environment: the runtime receiver map's diagnostic build (CMakeLists.txt, src/hook/slottrace.h) in
# its own folder, so everything built, tested and deployed through this file is that build until the variable is cleared,
# and the next ordinary build is build\'s, untouched (docs/coverage.md, "Runtime receivers of slot calls").
if ($env:TS2_SLOTTRACE) { $build = "$root\build-slottrace" }
# TS2_ESPCHECK=1 in the environment: the run-time esp check build (CMakeLists.txt, src/game/espcheck.h) in build-espcheck,
# selected the same way; slow (/Od): give scenario runs TS2_SCENARIO_TIMEOUT_SCALE.
if ($env:TS2_ESPCHECK) { $build = "$root\build-espcheck" }
# TS2_ENTRYTRACE=1 in the environment: the own-function entry build (CMakeLists.txt, src/hook/entrytrace.h) in
# build-entrytrace, selected the same way (docs/coverage.md, "Own functions entered").
if ($env:TS2_ENTRYTRACE) {
    if ($env:TS2_SLOTTRACE -or $env:TS2_ESPCHECK) { throw 'TS2_ENTRYTRACE cannot be combined with TS2_SLOTTRACE or TS2_ESPCHECK' }
    $build = "$root\build-entrytrace"
}
# TS2_COV_SELECTION=<cmake -C script setting TS2_COV_TESTS> (tools/coverage_lines.py --selective): build-cov\, where
# difftest holds only those test files (CMakeLists.txt); build\ is left alone.
if ($env:TS2_COV_SELECTION) {
    if ($env:TS2_SLOTTRACE -or $env:TS2_ESPCHECK -or $env:TS2_ENTRYTRACE) { throw 'TS2_COV_SELECTION cannot be combined with TS2_SLOTTRACE, TS2_ESPCHECK or TS2_ENTRYTRACE' }
    $build = "$root\build-cov"
}
# TS2_SEL_SELECTION=<the same for TS2_SEL_TESTS> (tools/mutate.py; tools/difftest.ps1 -Selective sets it for its build):
# build-sel\, a Release difftest of only those test files.
if ($env:TS2_SEL_SELECTION) {
    if ($env:TS2_COV_SELECTION -or $env:TS2_SLOTTRACE -or $env:TS2_ESPCHECK -or $env:TS2_ENTRYTRACE) { throw 'TS2_SEL_SELECTION cannot be combined with TS2_COV_SELECTION, TS2_SLOTTRACE, TS2_ESPCHECK or TS2_ENTRYTRACE' }
    $build = "$root\build-sel"
}
$isWorktree = $root -ne $mainRoot

# A game instance's paths. Every instance (0 included) keeps its own user-data folder under local/
# (local/userdata-N, <root>/allusers) and never writes to Documents\EA Games\The Sims 2 Legacy:
# N = 0 is local/game (game.ps1 passes -activeUserDataDir / -activeAllUsersDataDir on the command line);
# N > 0 is local/game-N (tools/instances.ps1; ts2reimpl.ini [Instance], host/instance.cpp).
function Get-Instance([int]$N = 0) {
    $root = if ($N -gt 0) { "$local\game-$N" } else { "$local\game" }
    [pscustomobject]@{
        Id       = $N
        Root     = $root
        Bin      = "$root\EP9\TSBin"
        UserData = "$local\userdata-$N"
        AllUsers = "$root\allusers"
    }
}

# The executable path of a running game process. Process.Path reads the main module, which fails or comes back empty
# for a busy, starting or exiting process (under load that silently dropped a running game: "Game copy is not running").
# Then asks WMI (Win32_Process: ExecutablePath, else the command line's program); $Wmi caches one query across calls.
function Get-GameProcessPath($Process, [hashtable]$Wmi) {
    $path = $null
    try { $path = $Process.Path } catch { }
    if ($path) { return $path }
    if ($Wmi.Count -eq 0) {
        $Wmi['_queried'] = $true
        $filter = "Name='Sims2EP9.exe' OR Name='ts2host.exe' OR Name='boot_window.exe' OR Name='boot_window_unmapped.exe' OR Name='crashpad_handler.exe'"
        $rows = @()
        try { $rows = @(Get-CimInstance Win32_Process -Filter $filter -ErrorAction Stop) }
        catch { try { $rows = @(Get-WmiObject Win32_Process -Filter $filter -ErrorAction Stop) } catch { } }
        foreach ($r in $rows) {
            $exe = $r.ExecutablePath
            if (-not $exe -and $r.CommandLine -match '^\s*"([^"]+)"|^\s*(\S+)') { $exe = if ($Matches[1]) { $Matches[1] } else { $Matches[2] } }
            if ($exe) { $Wmi[[int]$r.ProcessId] = $exe }
        }
    }
    $Wmi[[int]$Process.Id]
}

# The game processes (host, original exe, unmapped standalone, crash handler) running from one instance's folder.
function Get-InstanceProcess([int]$N = 0) {
    $i = Get-Instance $N
    $wmi = @{}
    Get-Process Sims2EP9, ts2host, boot_window, boot_window_unmapped, crashpad_handler -ErrorAction SilentlyContinue |
        Where-Object { (Get-GameProcessPath $_ $wmi) -like "$($i.Root)\*" }
}

# Instances at or above this number are reserved for a game lane (docs/orchestrator.md): the shared deploy, the smoke
# batches and instance 0's start leave them alone, and a game running there does not count as "a game is running".
$reservedInstanceFrom = 19
function Test-ReservedPath([string]$Path) {
    $Path -match '[\\/]game-(\d+)[\\/]' -and [int]$Matches[1] -ge $reservedInstanceFrom
}
# The game processes of instance 0 and the shared instances (not a game lane's reserved ones).
function Get-SharedGameProcess {
    $wmi = @{}
    Get-Process Sims2EP9, ts2host, boot_window, boot_window_unmapped -ErrorAction SilentlyContinue | Where-Object { -not (Test-ReservedPath (Get-GameProcessPath $_ $wmi)) }
}

function Get-VisualStudio {
    & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -products * -latest -property installationPath
}

function Get-CMake {
    "$(Get-VisualStudio)\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
}

# The Ninja that ships beside Visual Studio's CMake (same component, no download).
function Get-Ninja {
    $ninja = "$(Get-VisualStudio)\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
    if (-not (Test-Path -LiteralPath $ninja)) { throw "No ninja.exe at $ninja (Visual Studio's C++ CMake tools component)" }
    $ninja
}

# Ninja takes the compiler from the environment, where the Visual Studio generator took it from -T v143,version=14.40:
# this is that toolset, on the same 64-bit host tools for x86. Kept in the build tree as what vcvarsall changes, not a
# whole environment, so later runs keep their own variables (TS2_CHECKOUT_LOCK) and PATH.
function Use-MsvcEnvironment([string]$BuildDir) {
    if ($env:TS2_MSVC_ENV -eq $BuildDir) { return }
    $saved = "$BuildDir\msvc-env.txt"
    $added = @{}
    if (Test-Path -LiteralPath $saved) {
        foreach ($line in Get-Content -LiteralPath $saved -Encoding utf8) {
            $i = $line.IndexOf('=')
            if ($i -gt 0) { $added[$line.Substring(0, $i)] = $line.Substring($i + 1) }
        }
    }
    if (-not $added.VCToolsInstallDir -or -not (Test-Path -LiteralPath "$($added.VCToolsInstallDir)bin\Hostx64\x86\cl.exe")) {
        $vcvars = "$(Get-VisualStudio)\VC\Auxiliary\Build\vcvarsall.bat"
        $before = @{}
        foreach ($line in (cmd /c set)) {
            $i = $line.IndexOf('=')
            if ($i -gt 0) { $before[$line.Substring(0, $i)] = $line.Substring($i + 1) }
        }
        $added = @{}
        foreach ($line in (cmd /c "`"$vcvars`" x64_x86 -vcvars_ver=14.40 >nul 2>&1 && set")) {
            $i = $line.IndexOf('=')
            if ($i -le 0) { continue }
            $name = $line.Substring(0, $i)
            $value = $line.Substring($i + 1)
            if ($name -eq 'Path') {
                $known = $before.Path -split ';'
                $value = ($value -split ';' | Where-Object { $_ -and $known -notcontains $_ }) -join ';'
            }
            # The toolset's own variables always: a process that already has them (a developer prompt) changes nothing.
            if ($value -cne $before[$name] -or $name -match '^(INCLUDE|LIB|LIBPATH|VCTools\w+)$') { $added[$name] = $value }
        }
        if ($added.VCToolsVersion -notlike '14.40.*') { throw "vcvarsall gave toolset '$($added.VCToolsVersion)', not 14.40" }
        New-Item -ItemType Directory -Force $BuildDir | Out-Null
        $added.GetEnumerator() | ForEach-Object { "$($_.Key)=$($_.Value)" } | Set-Content -LiteralPath $saved -Encoding utf8
    }
    foreach ($name in $added.Keys) {
        if ($name -eq 'Path') { $env:PATH = "$($added.Path);$env:PATH" }
        else { [Environment]::SetEnvironmentVariable($name, $added[$name], 'Process') }
    }
    $env:TS2_MSVC_ENV = $BuildDir
}

# A lane's (a worktree's) builds and test runs yield to the main checkout's, whose validations and deploys must not
# starve. Children inherit a below-normal class; the main checkout keeps the class it was started with.
function Set-LanePriority {
    # TS2_NO_YIELD: the validation worktree (tools/validate.sh), whose builds and game runs must not be slowed.
    if ($isWorktree -and -not $env:TS2_NO_YIELD) { (Get-Process -Id $PID).PriorityClass = 'BelowNormal' }
}

# A new Ninja tree's shared compile cache (the end of CMakeLists.txt, docs/lane/build.md): nothing without ccache.exe.
# TS2_COMPILE_CACHE_DIR in the environment when the tree is first configured: another cache folder (experiments with the
# cache's flags, so the shared cache's contents and statistics stay as they are); the tree keeps it in its CMakeCache.
function Get-CompileCacheArguments {
    $ccache = "$local\tools\ccache-4.14.2\ccache-4.14.2-windows-x86_64\ccache.exe"
    $dir = if ($env:TS2_COMPILE_CACHE_DIR) { $env:TS2_COMPILE_CACHE_DIR } else { "$local\compile-cache" }
    if (Test-Path -LiteralPath $ccache) { @("-DTS2_COMPILE_CACHE=$ccache", "-DTS2_COMPILE_CACHE_DIR=$dir") }
}

# The diagnostic build's option (see $build above): nothing in an ordinary build.
function Get-DiagnosticArguments {
    if ($env:TS2_SLOTTRACE) { '-DTS2_SLOTTRACE=ON' }
    if ($env:TS2_ESPCHECK) { '-DTS2_ESPCHECK=ON' }
    if ($env:TS2_ENTRYTRACE) { '-DTS2_ENTRYTRACE=ON' }
}

# difftest.exe's linker for CMake (TS2_DIFFTEST_LINKER, CMakeLists.txt): the environment variable of that name, else
# auto. A tree configured with another value is reconfigured, so the variable (tools/difftest.ps1 -Linker) always wins.
function Get-DifftestLinker {
    $want = if ($env:TS2_DIFFTEST_LINKER) { $env:TS2_DIFFTEST_LINKER.ToLowerInvariant() } else { 'auto' }
    if ($want -notin @('auto', 'lld', 'msvc')) { throw "TS2_DIFFTEST_LINKER is auto, lld or msvc, not '$want'" }
    $want
}

# The selection script a build is configured with, if any, and CMake's name for its kind: build-cov\ or build-sel\.
function Get-TestSelection {
    if ($env:TS2_COV_SELECTION) { [pscustomobject]@{ Script = $env:TS2_COV_SELECTION; Kind = 'COV' } }
    elseif ($env:TS2_SEL_SELECTION) { [pscustomobject]@{ Script = $env:TS2_SEL_SELECTION; Kind = 'SEL' } }
}

# True when a selective tree wasn't last configured for this selection script (-cne: test file names keep their case).
function Test-CoverageSelectionChanged([string]$Wanted, [string]$Applied) {
    -not (Test-Path -LiteralPath $Applied) -or
        (Get-Content -LiteralPath $Applied -Raw) -cne (Get-Content -LiteralPath $Wanted -Raw)
}

# Stale-safe reader for the checkpoint validation-difftest contention marker written by tools/validate.sh
# (local\locks\validation-difftest.active). Separate from validation.lock\heavy (in-game smoke) and the
# full-suite lease (difftest-full-*.lock). Returns $null if absent, unreadable, dead PID, or older than $MaxAgeHours.
function Get-ValidationDifftestMarker([string]$LocalDir = $local, [double]$MaxAgeHours = 4.0) {
    $path = Join-Path $LocalDir 'locks\validation-difftest.active'
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { return $null }
    $kv = @{}
    foreach ($line in @(Get-Content -LiteralPath $path -ErrorAction SilentlyContinue)) {
        $idx = $line.IndexOf('=')
        if ($idx -gt 0) { $kv[$line.Substring(0, $idx).Trim()] = $line.Substring($idx + 1).Trim() }
    }
    $vdpid = 0
    if (-not $kv.ContainsKey('pid') -or -not [int]::TryParse($kv['pid'], [ref]$vdpid) -or $vdpid -le 0) { return $null }
    if (-not (Get-Process -Id $vdpid -ErrorAction SilentlyContinue)) { return $null }
    $started = if ($kv.ContainsKey('started')) { $kv['started'] } else { '' }
    if ($started) {
        $dto = [DateTimeOffset]::MinValue
        if ([DateTimeOffset]::TryParse($started, [System.Globalization.CultureInfo]::InvariantCulture,
                [System.Globalization.DateTimeStyles]::AssumeUniversal, [ref]$dto)) {
            if (([DateTimeOffset]::UtcNow - $dto).TotalHours -gt $MaxAgeHours) { return $null }
        }
    }
    [pscustomobject]@{
        Pid     = $vdpid
        Started = $started
        Run     = if ($kv.ContainsKey('run')) { $kv['run'] } else { '' }
        Path    = $path
    }
}

# Registers this process as an active build or test run (tools/activebuilds.py: <main>\local\locks\active-builds, shared by
# all worktrees) and returns how many are active and this one's share of the machine's threads. Always pass the result to
# Exit-ActiveBuild in a finally; an entry whose process was killed is dropped by the next reader. A registry that can't be
# used never stops a build: Share 0 then means no limit. $Waited: the seconds it waited before it could start, for the
# telemetry (local\build-queue-telemetry.jsonl; activebuilds.py writes the start, Exit-ActiveBuild the end).
function Enter-ActiveBuild([string]$What, [int]$Floor = 2, [double]$Waited = 0) {
    $entry = [pscustomobject]@{ Name = $null; Previous = $env:TS2_ACTIVE_BUILD; Active = 1; Share = 0 }
    $before = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $line = & "$mainRoot\.venv\Scripts\python.exe" -I "$root\tools\activebuilds.py" --local $local join --pid $PID --what $What --floor $Floor --waited $Waited.ToString('0.0', [cultureinfo]::InvariantCulture) 2>$null
        if ("$line" -match '^(\S+) (\d+) (\d+)$') {
            $entry.Active = [int]$Matches[2]
            $entry.Share = [int]$Matches[3]
            if ($Matches[1] -ne '-') { $entry.Name = $Matches[1]; $env:TS2_ACTIVE_BUILD = $entry.Name }
        }
    } catch { } finally { $ErrorActionPreference = $before }
    $entry
}
function Exit-ActiveBuild($Entry) {
    if (-not $Entry -or -not $Entry.Name) { return } # nested in a registered build, or never registered
    $file = "$local\locks\active-builds\$($Entry.Name)"
    $end = $null
    # The telemetry line, written here: a python call would change the caller's $LASTEXITCODE.
    try {
        $kv = @{}
        foreach ($l in [IO.File]::ReadAllLines($file)) { if ($l -match '^(\w+)=(.*)$') { $kv[$Matches[1]] = $Matches[2] } }
        $now = [DateTime]::UtcNow
        $end = [ordered]@{ event = 'end'; time = $now.ToString("yyyy-MM-dd'T'HH:mm:ss.ffffff'Z'", [cultureinfo]::InvariantCulture)
            name = $Entry.Name; kind = $kv['kind']; what = $kv['what']; root = $kv['root']
            active = @([IO.Directory]::GetFiles("$local\locks\active-builds", '*.build')).Count
            seconds = [math]::Round(($now - [DateTime]'1970-01-01').TotalSeconds - [double]::Parse($kv['start'], [cultureinfo]::InvariantCulture), 1) }
    } catch { $end = $null }
    Remove-Item -LiteralPath $file -Force -ErrorAction SilentlyContinue
    $env:TS2_ACTIVE_BUILD = $Entry.Previous
    if ($end) {
        try { [IO.File]::AppendAllText("$local\build-queue-telemetry.jsonl", (ConvertTo-Json $end -Compress) + "`n") } catch { }
    }
}

# Ninja job cap for worktree builds: 2 during the 5-instance smoke; during the checkpoint validation's difftest (its
# marker is written after deploy and smoke, and removed before the later game runs) 4 with more than 20 GB of free virtual
# commit, else 2; otherwise 4 when free virtual commit < 8 GB, else max(4, floor(cores * 3 / 8)) (default 6 if unknown).
# $Share (Enter-ActiveBuild; 0: none) only ever lowers that.
function Get-WorktreeNinjaJobs([bool]$HeavyActive = $false, [bool]$ValidationDifftestActive = $false,
                              [int]$Cores = 0, [int]$FreeCommitMB = -1, [int]$Share = 0) {
    if ($HeavyActive) { return 2 }
    if ($Share -gt 0) {
        $alone = Get-WorktreeNinjaJobs -ValidationDifftestActive $ValidationDifftestActive -Cores $Cores -FreeCommitMB $FreeCommitMB
        return [Math]::Min($alone, $Share)
    }
    $worktreeJobs = if ($ValidationDifftestActive) { 2 } else { 6 }  # what an unreadable free commit leaves
    try {
        if ($Cores -le 0 -and $env:NUMBER_OF_PROCESSORS) { $Cores = [int]$env:NUMBER_OF_PROCESSORS }
        if ($Cores -gt 0 -and -not $ValidationDifftestActive) {
            $worktreeJobs = [Math]::Max(4, [int][Math]::Floor($Cores * 3 / 8))
        }
        if ($FreeCommitMB -lt 0) {
            $FreeCommitMB = [math]::Round((Get-CimInstance Win32_OperatingSystem -ErrorAction Stop).FreeVirtualMemory / 1024, 0)
        }
        if ($ValidationDifftestActive) { return $(if ($FreeCommitMB -gt 20480) { 4 } else { 2 }) }
        if ($FreeCommitMB -lt 8192) { $worktreeJobs = [Math]::Min($worktreeJobs, 4) }
    } catch { }
    $worktreeJobs
}

# Configures (when needed) and builds a target, at below-normal priority in a worktree (Set-LanePriority).
# A new tree uses Ninja. A tree keeps the generator in its CMakeCache: delete build/ to move one from Visual Studio.
function Invoke-Build([string]$Target, [string]$Config = 'Release') {
    # A mutation run or validation holding this checkout's lock (tools/checkout_lock.py) owns build/: refuse unless
    # we are its child (TS2_CHECKOUT_LOCK inherited).
    $busy = & "$mainRoot\.venv\Scripts\python.exe" -I "$root\tools\checkout_lock.py" check 2>&1
    if ($LASTEXITCODE -eq 1) { throw "$busy" }
    # Yield heavy lane builds only when an in-game 5-instance smoke batch holds local/validation.lock/heavy AND
    # Windows free virtual commit is actually tight (< 12 GB); when commit headroom is plentiful, proceed right away
    # with Ninja capped to -j 2 below instead of stalling worktrees for the full validation. Never blocks the
    # validation worktree (TS2_NO_YIELD=1), single-TU mutation rebuilds (TS2_NO_VALIDATION_WAIT=1), main-checkout
    # builds, or a stale lock whose Windows PID has already exited.
    $asked = [DateTime]::UtcNow
    $heavyActive = $false
    if ($isWorktree -and -not $env:TS2_NO_YIELD -and -not $env:TS2_NO_VALIDATION_WAIT) {
        $heavy = "$local\validation.lock\heavy"
        $announced = $false
        while (Test-Path -LiteralPath $heavy) {
            $rawPid = (Get-Content -LiteralPath $heavy -ErrorAction SilentlyContinue | Select-Object -First 1)
            $vpid = 0
            if ($rawPid -and [int]::TryParse($rawPid.Trim(), [ref]$vpid) -and $vpid -gt 0) {
                if (-not (Get-Process -Id $vpid -ErrorAction SilentlyContinue)) { break }
            } else {
                break
            }
            $heavyActive = $true
            $freeCommitMB = 16384
            try {
                $freeCommitMB = [math]::Round((Get-CimInstance Win32_OperatingSystem -ErrorAction Stop).FreeVirtualMemory / 1024, 0)
            } catch { }
            if ($freeCommitMB -ge 12288) { break }
            if (-not $announced) {
                Write-Host "Waiting for in-game smoke (PID $vpid, free virtual commit ${freeCommitMB} MB < 12288 MB) before building $Target..."
                $announced = $true
            }
            Start-Sleep -Seconds 15
        }
    }
    $waited = ([DateTime]::UtcNow - $asked).TotalSeconds
    $cmake = Get-CMake
    Set-LanePriority
    # Configure unless tools/configure_state.py can show it would change nothing: a new or deleted file in
    # src/ or tests/ must be in the very next build, and CONFIGURE_DEPENDS alone only catches it on the build after.
    $state = @('--build', $build, '--main', $mainRoot, '--cmake', $cmake)
    $python = "$mainRoot\.venv\Scripts\python.exe"
    $generator = ''
    if (Test-Path "$build\CMakeCache.txt") {
        $line = Select-String -LiteralPath "$build\CMakeCache.txt" -Pattern '^CMAKE_GENERATOR:INTERNAL=(.*)$' | Select-Object -First 1
        if ($line) { $generator = $line.Matches[0].Groups[1].Value }
    }
    $fresh = -not $generator
    $useNinja = $fresh -or $generator -like 'Ninja*'
    if ($useNinja) { Use-MsvcEnvironment $build }
    $tool = "$root\tools\configure_state.py"
    $linker = Get-DifftestLinker
    $linkerChanged = $false
    if (-not $fresh) {
        $line = Select-String -LiteralPath "$build\CMakeCache.txt" -Pattern '^TS2_DIFFTEST_LINKER:[A-Z]+=(.*)$' | Select-Object -First 1
        $linkerChanged = if ($line) { $line.Matches[0].Groups[1].Value -ne $linker } else { $linker -ne 'auto' }
        if (-not $linkerChanged) { & $python -I $tool check @state }
    }
    $needsConfigure = $fresh -or $linkerChanged -or $LASTEXITCODE
    # A selective tree also reconfigures when it was last configured for another selection.
    $covArgs = @()
    $selection = Get-TestSelection
    if ($selection) {
        $covApplied = "$build\.$($selection.Kind.ToLowerInvariant())-applied.cmake"
        $covArgs = @('-C', $selection.Script, "-DTS2_$($selection.Kind)_BUILD=ON")
        if (Test-CoverageSelectionChanged $selection.Script $covApplied) { $needsConfigure = $true }
    }
    if ($needsConfigure) {
        if ($selection) { Remove-Item -LiteralPath $covApplied -Force -ErrorAction SilentlyContinue }
        & $python -I $tool begin @state
        # Reuse the main checkout's already-fetched Zydis / FreeType trees so worktrees configure offline
        # (and never stall or fail when savannah.gnu.org or github.com is slow/unreachable).
        $fcArgs = @()
        $mainZydis = "$mainRoot\build\_deps\zydis-src"
        if (Test-Path -LiteralPath "$mainZydis\Zydis.c") {
            $fcArgs += "-DFETCHCONTENT_SOURCE_DIR_ZYDIS=$($mainZydis -replace '\\','/')"
        }
        $mainFreetype = "$mainRoot\build\_deps\freetype-src"
        if (Test-Path -LiteralPath "$mainFreetype\include\ft2build.h") {
            $fcArgs += "-DFETCHCONTENT_SOURCE_DIR_FREETYPE=$($mainFreetype -replace '\\','/')"
        }
        if ($fresh) {
            $tools = "$($env:VCToolsInstallDir)bin\Hostx64\x86"
            & $cmake @covArgs @fcArgs -S $root -B $build -G 'Ninja Multi-Config' "-DCMAKE_MAKE_PROGRAM=$(Get-Ninja)" "-DCMAKE_C_COMPILER=$tools\cl.exe" `
                "-DCMAKE_CXX_COMPILER=$tools\cl.exe" "-DCMAKE_ASM_MASM_COMPILER=$tools\ml.exe" @(Get-CompileCacheArguments) @(Get-DiagnosticArguments) `
                "-DTS2_DIFFTEST_LINKER=$linker" | Out-Null
        } else {
            & $cmake @covArgs @fcArgs -S $root -B $build @(Get-DiagnosticArguments) "-DTS2_DIFFTEST_LINKER=$linker" | Out-Null
        }
        if ($LASTEXITCODE) { throw 'CMake configure failed' }
        & $python -I $tool commit @state
        if ($selection) { Copy-Item -LiteralPath $selection.Script -Destination $covApplied -Force }
    }
    # The build's stderr lines are text, never errors: under a caller's $ErrorActionPreference = 'Stop' a redirected
    # stderr line ends the script, and ninja writes warnings there that are no failure ("premature end of file;
    # recovering" after a stopped build truncated .ninja_log, lane 261113c). The exit code decides.
    $before = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $activeBuild = Enter-ActiveBuild "build $Target" -Waited $waited
    try {
        if ($useNinja) {
            # Cap Ninja concurrency in worktrees so 3-4 parallel lanes don't spawn 60+ cl.exe processes on a 16-thread
            # box: see Get-WorktreeNinjaJobs.
            $ninjaArgs = @('--quiet', '-k', '0')
            if ($isWorktree -and -not $env:TS2_NO_YIELD) {
                $vdMarker = if (-not $heavyActive) { Get-ValidationDifftestMarker $local } else { $null }
                $worktreeJobs = Get-WorktreeNinjaJobs -HeavyActive $heavyActive -ValidationDifftestActive ([bool]$vdMarker) -Share $activeBuild.Share
                if ($vdMarker) {
                    Write-Host "common: validation difftest active (pid $($vdMarker.Pid), started $($vdMarker.Started)); capping ninja jobs to $worktreeJobs"
                }
                if ($activeBuild.Active -gt 1) {
                    Write-Host "common: $($activeBuild.Active) builds or test runs active on this machine; ninja -j $worktreeJobs"
                }
                $ninjaArgs = @('-j', "$worktreeJobs") + $ninjaArgs
            }
            # --quiet: errors and warnings without a status line per file. -k 0: every error, not the first (as MSBuild).
            & $cmake --build $build --config $Config --target $Target -- @ninjaArgs 2>&1 | ForEach-Object { "$_" }
        } else {
            & $cmake --build $build --config $Config --target $Target -- /nologo /verbosity:minimal 2>&1 | ForEach-Object { "$_" }
        }
    }
    finally {
        $ErrorActionPreference = $before
        Exit-ActiveBuild $activeBuild
    }
    if ($LASTEXITCODE) { throw 'Build failed' }
}
