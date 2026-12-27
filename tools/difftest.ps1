# Configures (when needed), builds and runs the differential test runner against the unpacked exe.
# Works from the main checkout or a git worktree (the exe is read from the main checkout's local/).
# Usage: tools/difftest.ps1 [-Filter <name substring | tests/ file stem>[,...] | @file>] [-Config Release|Debug]
#                           [-Trace <n>] [-Summary] [-NoBuild] [-Force] [-Tag <name>]
# -Filter prints estimated test/file counts and hints for misses before building (except @file). Macro-generated
#   names may be missing from estimates. Match a case-sensitive name substring or case-insensitive file stem
#   (`.cpp` optional: every test that file registers); a comma list (`-Filter rz_istream,Prim03`) runs every test any
#   part matches. Before building, a part that no file in tests/ could match (not a stem, not in any file's text, nor
#   all its `_`-separated parts in one file) stops the run with exit 3 (-Force builds anyway); a run where nothing
#   matched prints "NO TESTS MATCHED" and exits 3. After the run, each part must have selected a test that ran (a name
#   containing it, or a tests/ file of that stem that registers tests): one that didn't is named in a "FILTER PART(S)
#   MATCHED NO TEST" line and the exit code is 3 (with -Summary that line comes first; without, last, as the runner
#   prints as it goes). Not for an @file.
#   A part with `*` or `?` is a glob (`gz_gimex*`, `sg_resource_*.cpp`): the tests/ file stems it matches (any case),
#   then the test names it matches; one that matches nothing stops the run with exit 3. A part that is no stem and in
#   no test name but begins some stems (`sg_resource`) is a prefix: it runs those files too. Both print a "difftest:
#   -Filter ..." note, and after the run count as matched when any of their stems or names selected a test
#   (tools/testfilter.py; tools/bt.py expands globs the same way).
#   A part that is a whole stem (`cas_bin_catalog`) runs that file alone, however many `cas_bin_catalog_*.cpp` there are;
#   a "difftest: SKIPPED SIBLINGS" line then names those the run leaves out. It changes neither the filter nor the exit code.
# Without -Summary, a failed build repeats its first error lines (error C/LNK, FAILED:) under "first build errors:".
# -Summary prints build errors, every [fail]/[error] line with its failure lines (exception address included), the
#   "N run, M failed" totals and, when the runner itself dies, the monitor's "DIED in test ..." report (test, ctx.cases,
#   exit code, fault address/symbol; harness/monitor.h) or else its exit code and last lines. The runner's stdout and
#   stderr go to build\difftest.out.txt and build\difftest.err.txt (stderr, e.g. the Bcon tests' expected crash notes,
#   never hides the summary).
# -Tag <name> writes build\difftest.<name>.json, .out.txt and .err.txt instead of build\difftest.*, so a side run leaves
#   the results that review_packet.py --final reads alone.
# -NoBuild runs the existing build\<Config>\difftest.exe without building; -BuildOnly builds and runs nothing.
#   -BuildOnly -MutantLink builds build\mut\<Config>\difftest.exe instead, the runner without a linker map that only
#   tools/mutate.py uses (CMakeLists.txt difftest_mut); build\<Config>\difftest.exe is left alone.
# -Selective: builds and runs a runner with only the tests/ files the -Filter needs (tools/covselect.py), in build-sel\, so
#   a cold worktree doesn't compile some 1,800 unrelated test files. It is the default (Release) in a worktree that has no
#   build\Release\difftest.exe yet; -NoSelective builds the whole runner, as does a run without -Filter. build\ is left alone but
#   for the results, which go to build\difftest.* as always. When the files can't be told from source, or the subset still
#   doesn't link with the files its link asks for, it says "fallback" and builds the whole runner; a compile error, or a missing
#   function that no other test file names, stops as it would there. A selected test that the runner turns out not to hold is
#   named in a WARNING line, and such a run never passes: when nothing else failed, the whole runner is built and runs the
#   filter instead ("fallback"; its exit code counts); with -NoBuild the exit code is 3.
#   -NoBuild takes build-sel\'s runner when it is the only one (or with -Selective) and holds the filter's files.
# -Trace n also traces the first n calls of each tested original (record/tracer.h).
# -Log <file> also writes everything this prints to <file> (its folder is created: a fresh worktree has no build\ yet,
#   where `*> build\x.log` fails before the script starts), for background runs; the exit code is kept. The file is
#   UTF-8 (a PowerShell `>` redirect writes UTF-16, which bash grep does not match: use -Log for a file to wait on).
# -MinFreeGB n (default 5): refuse (exit 4) when the worktree's disk has less than n GB free.
# -Jobs n (default: half the logical processors, in a worktree at most its share while other builds and test runs are
#   active on the machine, tools/activebuilds.py; a given n is kept): runs the tests in n difftest.exe processes at once, at below-normal
#   priority (harness/shards.h): contiguous ranges of the registry order, balanced on each test's time from earlier runs
#   (local\difftest-times.txt in the main checkout, shared by the worktrees); the output is one run's (the shards' in
#   order, one totals line), so -Summary, the files and their readers are unchanged. A shard whose runner dies keeps its
#   DIED report and goes on with the tests after it. -Jobs 1 is a single runner, as before. -Trace runs one.
# -Shuffle s (s > 0): one runner, the selected tests in an order shuffled with seed s (harness/main.cpp --shuffle), to
#   find tests that depend on state an earlier test left; the same seed repeats the order (overrides -Jobs).
# -Repeat n (n > 1): one runner runs the selected tests n times over in one process (harness/main.cpp --repeat; overrides
#   -Jobs), to measure an intermittent failure's rate; each result line names its iteration, and -Summary prints one
#   "repeat: <test> failed k of n iterations (...)" line per failing test. With -Shuffle s, iteration k uses seed s + k.
#   To repeat a full-suite shard as it ran, pass its tests as -Filter @<file of names> (registry order).
# -StackFill: sets TS2_STACK_FILL=1, so the runner fills 64 KB of stack below each test body with 0xCDCDCDCD first
#   (harness/main.cpp FillStackBelow; a test may call difftest::FillStackBelow() itself before a side). A read of an
#   uninitialised local then shows as 0xcdcdcdcd / -431602080.0 in a diff; run a failing test with and without it.
# -Linker auto|lld|msvc: difftest.exe's linker (CMakeLists.txt TS2_DIFFTEST_LINKER; the same as setting the environment
#   variable TS2_DIFFTEST_LINKER). auto (the default) links with lld-link when the main checkout has
#   local\tools\lld\lld-link.exe, several times faster; msvc goes back to link.exe (a suspected lld-link difference).
#   RelWithDebInfo always uses link.exe. Changing it reconfigures the tree and relinks.
# A fault address inside the original is named from build\difftest.funcs.txt (tools/difftest_funcs.py, regenerated from
#   db/ when stale; DIFFTEST_FUNCS names it for the runner): "rva 0x.. (the original) in function 0x.. Name+0x..".
# After a run, sandbox folders in %TEMP%\ts2difftest left by runners that are no longer running (no difftest.exe with
#   that process id) are deleted.
param([string[]]$Filter = @(), [string]$Config = 'Release', [int]$Trace = 0, [switch]$Summary, [switch]$NoBuild,
      [switch]$Force, [switch]$BuildOnly, [string]$Log = '', [double]$MinFreeGB = 5, [int]$Jobs = 0,
      [int]$Shuffle = 0, [switch]$StackFill, [int]$Repeat = 0, [ValidateSet('', 'auto', 'lld', 'msvc')][string]$Linker = '',
      [switch]$Changed, [string]$ChangedBase = 'main', [switch]$MutantLink, [switch]$Selective, [switch]$NoSelective,
      [ValidatePattern('^[\w-]*$')][string]$Tag = '')
$ErrorActionPreference = 'Stop'
# Antigravity/T3 sessions set TEMP/TMP under a path containing "\." (e.g. \.t3\...), which the original game's
# IsCanonicalAbsolutePath (src/app/IniFile.cpp) rejects, breaking tests that pass %TEMP% paths to the original.
if (($env:TEMP -and $env:TEMP -match '[\\/]\.') -or ($env:TMP -and $env:TMP -match '[\\/]\.')) {
    $fallbackTemp = if ($env:LOCALAPPDATA) { Join-Path $env:LOCALAPPDATA 'Temp' } else { '' }
    if ($fallbackTemp -and (Test-Path -LiteralPath $fallbackTemp)) { $env:TEMP = $fallbackTemp; $env:TMP = $fallbackTemp }
}
# -Filter a,b,c arrives as an array from PowerShell and as one "a,b,c" string from powershell -File: the same list.
$filterText = (@($Filter) | ForEach-Object { "$_".Trim() } | Where-Object { $_ }) -join ','
if ($Log) {
    $Log = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Log)
    $dir = Split-Path -Parent $Log
    if ($dir) { New-Item -ItemType Directory -Force $dir | Out-Null }
    $pass = @{} + $PSBoundParameters
    $pass.Remove('Log')
    # UTF-8 without a BOM, flushed per line (Tee-Object writes UTF-16 here, which a bash `until grep` wait never matches).
    $writer = New-Object System.IO.StreamWriter($Log, $false, (New-Object System.Text.UTF8Encoding($false)))
    $writer.AutoFlush = $true
    try {
        & $PSCommandPath @pass *>&1 | ForEach-Object { $line = "$_"; $writer.WriteLine($line); $line }
        $rc = $LASTEXITCODE
    } finally { $writer.Close() }
    exit $rc
}
if ($MutantLink -and -not $BuildOnly) { Write-Output 'difftest: -MutantLink is for tools/mutate.py, with -BuildOnly'; exit 2 }
# This run again on the whole runner: what a selective run that left out a selected test falls back to.
$wholeRun = @{} + $PSBoundParameters
$wholeRun.Remove('Selective')
$wholeRun['NoSelective'] = $true
if ($Selective -and $NoSelective) { Write-Output 'difftest: -Selective and -NoSelective exclude each other'; exit 2 }
. "$PSScriptRoot\common.ps1"
Set-LanePriority # also for -NoBuild: a worktree's runner yields to the main checkout's work

if ($Changed) {
    $autoFilter = (& "$mainRoot\.venv\Scripts\python.exe" -I "$PSScriptRoot\testfilter.py" --root $root --changed --base $ChangedBase).Trim()
    if (-not $autoFilter) {
        Write-Output "difftest: -Changed found no affected tests/*.cpp against $ChangedBase. Nothing built."
        exit 3
    }
    $count = ($autoFilter -split ',').Count
    if (-not $filterText -and $autoFilter.Length -gt 5500) {
        Write-Output "difftest: -Changed ($ChangedBase) selected $count test file(s) ($($autoFilter.Length) chars, over command-line limit); running full suite"
    } else {
        Write-Output "difftest: -Changed ($ChangedBase) selected $count test file(s): $autoFilter"
        $filterText = if ($filterText) { "$filterText,$autoFilter" } else { $autoFilter }
    }
}

# Globs (`gz_gimex*`) and file-stem prefixes (`sg_resource`) become the tests/ stems and test names they stand for
# (tools/testfilter.py). Each part the caller gave stays a group of its members: the checks before the build and after
# the run judge the part, so a glob or prefix counts as matched when any of its stems or names selected a test.
$filterGroups = @()
if ($filterText -and -not $filterText.StartsWith('@')) {
    $expanded = $null
    try {
        $json = & "$mainRoot\.venv\Scripts\python.exe" -I "$PSScriptRoot\testfilter.py" --root $root $filterText
        if (-not $LASTEXITCODE) { $expanded = ($json -join "`n") | ConvertFrom-Json }
    } catch { }
    if ($expanded) {
        "difftest: -Filter estimates $($expanded.test_count) DIFF_TEST(s) in $($expanded.file_count) file(s)"
        foreach ($hint in @($expanded.suggestions)) {
            "difftest: $hint (DIFF_TEST names are case-sensitive; file stems are not)"
        }
        foreach ($note in @($expanded.notes)) { "difftest: $note" }
        # -Changed names every affected file itself: what it leaves out is meant.
        if (-not $Changed) { foreach ($note in @($expanded.siblings)) { "difftest: SKIPPED SIBLINGS: $note" } }
        if (@($expanded.unmatched).Count) {
            "NO TESTS CAN MATCH -Filter glob '$(@($expanded.unmatched) -join "', '")': no tests/ file stem (any case) or" +
                " DIFF_TEST name (case-sensitive) matches it. Nothing built."
            exit 3
        }
        if ($expanded.filter.Length -gt 6000) {
            "-Filter expands to $($expanded.filter.Length) characters (over 6000, near the command-line limit): narrow" +
                " the list. Nothing built."
            exit 3
        }
        $filterGroups = @($expanded.groups)
        $filterText = $expanded.filter
    } else {
        "difftest: WARNING tools/testfilter.py failed, so -Filter globs and stem prefixes are passed on unexpanded"
        $filterGroups = @($filterText -split ',' | Where-Object { $_ } |
            ForEach-Object { [pscustomobject]@{ part = $_; kind = 'plain'; members = @($_) } })
    }
}

# A full disk fails builds and runs half-way (2026-10-18: C: down to 48 MB). Exit 4 below the floor.
$drive = [System.IO.DriveInfo]::new([System.IO.Path]::GetPathRoot($root))
if ($drive.AvailableFreeSpace -lt $MinFreeGB * 1GB) {
    Write-Output ("difftest: only {0:N1} GB free on {1} (floor {2} GB, -MinFreeGB): free space first (tools/diskuse.py shows what uses it; tools/snapstore.py gc, old trace batches)" -f ($drive.AvailableFreeSpace / 1GB), $drive.Name, $MinFreeGB)
    exit 4
}

# A mutation run stopped outright (TaskStop) leaves its mutant in the source until the next mutate.py start (lane QG).
# -BuildOnly is mutate.py's own build, which runs while the backup exists.
if (-not $BuildOnly -and (Test-Path (Join-Path $root 'build\mutate-backup.json'))) {
    Write-Output "difftest: WARNING build\mutate-backup.json exists: a stopped mutation run may have left a mutant in src/. If no mutate.py is running: tools/py -I tools/mutate.py --restore (tools\py.cmd from PowerShell)"
}

if ($filterText -and -not $Force -and -not $filterText.StartsWith('@')) {
    # Cheap check before a (possibly cold) build: could any test match? Names built by macros (`LotInfo_##Name`)
    # don't appear verbatim, so all `_`-separated parts in one file count as a possible match.
    # Each part of a comma list must be able to match on its own (an expanded glob or prefix already names stems).
    $files = @(Get-ChildItem "$root\tests" -Filter *.cpp -Recurse)
    $texts = $null
    $impossible = @()
    foreach ($one in @($filterGroups | Where-Object { $_.kind -eq 'plain' } | ForEach-Object { $_.part })) {
        $stem = $one -replace '\.cpp$', ''
        $possible = [bool]($files | Where-Object { $_.BaseName -ieq $stem })
        if (-not $possible) {
            if (-not $texts) { $texts = @($files | ForEach-Object { [IO.File]::ReadAllText($_.FullName) }) }
            $parts = @($one -split '_' | Where-Object { $_.Length -ge 3 })
            foreach ($text in $texts) {
                if ($text.Contains($one) -or ($parts.Count -and -not ($parts | Where-Object { -not $text.Contains($_) }))) {
                    $possible = $true; break
                }
            }
        }
        if (-not $possible) { $impossible += $one }
    }
    if ($impossible) {
        "NO TESTS CAN MATCH -Filter '$($impossible -join ',')': not a tests/ file stem and no tests/*.cpp mentions it"
        "(names are case-sensitive). Nothing built. Use test-name substrings or file stems (a comma list runs every test"
        "any part matches); -Force builds and runs anyway."
        exit 3
    }
}

# Builds $target in one tree and prints what the caller should see of it. $script:buildFailed: why it failed, else $null;
# $script:buildErrors: its error lines, which -Hold (a selective build that may be tried again) keeps back with -Summary.
$errorLine = ' error |error (C|LNK)\d|: error: |^\s*>>> ' # lld-link: `lld-link: error: undefined symbol: f`, `>>> referenced by g`
function Build-Runner([string]$Tree, [switch]$Hold) {
    $build = $Tree # Invoke-Build (tools/common.ps1) reads the caller's
    $script:buildFailed = $null
    $script:buildErrors = New-Object System.Collections.Generic.List[string]
    $warnings = 0
    $first = New-Object System.Collections.Generic.List[string]
    try {
        # -Summary: errors only (a cold build prints thousands of warnings); the count of compiler warnings at the end.
        # Without: everything as it comes, and at a failure the first error lines again: in a cold build's thousands of
        # warning lines the error that stopped it is otherwise hard to find (lane 261202j).
        Invoke-Build $target $Config *>&1 | ForEach-Object {
            $line = "$_"
            if ($line -match $errorLine) {
                $script:buildErrors.Add($line)
                if ($Summary -and -not $Hold) { $line }
            } elseif ($line -match 'warning C4') { $warnings++ }
            if (-not $Summary) {
                if ($first.Count -lt 8 -and $line -match '\b(fatal )?error (C|LNK)\d+|^FAILED: |\berror MSB\d+|: error: ' -and
                    -not $first.Contains($line)) { $first.Add($line) }
                $line
            }
        }
        if ($Summary -and $warnings) { "($warnings compiler warning lines; build without -Summary to see them)" }
    } catch {
        $script:buildFailed = "$_"
        if (-not $Hold) {
            "$_"
            if ($first.Count) { "first build errors:"; $first | ForEach-Object { "  $_" } }
        }
    }
}
function Get-Selection([string[]]$Ask) {
    $json = & "$mainRoot\.venv\Scripts\python.exe" -I "$PSScriptRoot\covselect.py" --filter $filterText @Ask
    if ($LASTEXITCODE -or -not $json) { return [pscustomobject]@{ ok = $false; reason = 'tools/covselect.py failed' } }
    ($json -join "`n") | ConvertFrom-Json
}

# The selective runner (-Selective above). $runnerTree: the tree whose runner this run uses; $selection: covselect.py's answer
# for it when that is build-sel\.
$runnerTree = $build
$selection = $null
$selTree = "$root\build-sel"
$otherTree = $env:TS2_SEL_SELECTION -or $env:TS2_COV_SELECTION -or $env:TS2_SLOTTRACE -or $env:TS2_ESPCHECK -or $env:TS2_ENTRYTRACE
if ($Selective -and ($otherTree -or -not $filterText)) {
    $why = if ($otherTree) { "can't be combined with a TS2_*_SELECTION, TS2_SLOTTRACE, TS2_ESPCHECK or TS2_ENTRYTRACE build" } else { 'needs a -Filter' }
    "difftest: -Selective $why"
    exit 2
}
$trySelective = [bool]$Selective
if (-not $Selective -and -not $NoSelective -and -not $otherTree -and $isWorktree -and -not $env:TS2_NO_YIELD -and
    $Config -eq 'Release' -and -not $MutantLink -and $filterText -and -not $filterText.StartsWith('@') -and
    -not (Test-Path -LiteralPath "$build\Release\difftest.exe")) {
    $trySelective = -not $NoBuild -or (Test-Path -LiteralPath "$selTree\Release\difftest.exe")
}

# -Linker sets TS2_DIFFTEST_LINKER (read by Invoke-Build, tools/common.ps1) for this build only: the previous value
# comes back afterwards, so it never leaks into later calls in the same PowerShell session.
$previousLinker = $env:TS2_DIFFTEST_LINKER
try {
    if ($Linker) { $env:TS2_DIFFTEST_LINKER = $Linker }
    $target = if ($MutantLink) { 'difftest_mut' } else { 'difftest' }
    if ($trySelective -and $NoBuild) {
        $selection = Get-Selection @('--sel-covers')
        if (-not $selection.ok) { "difftest: $($selection.reason): run without -NoBuild"; exit 1 }
        $runnerTree = $selTree
    } elseif ($trySelective) {
        $plan = Get-Selection @('--sel-plan')
        for ($round = 1; $plan.ok; $round++) {
            "difftest: selective build in build-sel\: $($plan.files) of $($plan.of) test files, $($plan.matched) with a selected test" +
                ' (-NoSelective: the whole runner)'
            $env:TS2_SEL_SELECTION = $plan.script
            try { Build-Runner $selTree -Hold } finally { Remove-Item Env:\TS2_SEL_SELECTION -ErrorAction SilentlyContinue }
            if (-not $buildFailed) { $selection = $plan; $runnerTree = $selTree; break }
            # What the whole runner's build would hit as well: a source that doesn't compile, a full disk, a held checkout.
            $stop = $buildFailed -notmatch '^(Build|CMake configure) failed$' -or
                [bool]($buildErrors -match '\berror C\d+|\bLNK1180\b|not enough space|no space left')
            if (-not $stop) {
                $listed = "$selTree\.sel-errors.txt"
                [IO.File]::WriteAllLines($listed, [string[]]$buildErrors)
                $next = Get-Selection @('--sel-plan', '--link-errors', $listed)
                if ($next.ok -and $round -lt 4) {
                    "difftest: selective: the link needs $(@($next.added).Count) more test file(s): $(@($next.added | Select-Object -First 4) -join ', ')"
                    $plan = $next
                    continue
                }
                $plan = [pscustomobject]@{ ok = $false; reason = if ($next.ok) { "the subset still doesn't link after $round builds" } else { $next.reason } }
                $stop = $next.whole -eq $false
            }
            if ($Summary) { $buildErrors }
            if ($stop) { if (-not $plan.ok) { "difftest: selective: $($plan.reason)" }; $buildFailed; exit 1 }
        }
        if (-not $selection) { "difftest: selective: fallback to the whole runner in build\: $($plan.reason)" }
    }
    if (-not $NoBuild -and -not $selection) {
        Build-Runner $build
        if ($buildFailed) { exit 1 }
    }
} finally {
    $env:TS2_DIFFTEST_LINKER = $previousLinker
}
if ($BuildOnly) { exit 0 }

$t   = Get-Content "$root\target\legacy-1.18.0.187.json" -Raw | ConvertFrom-Json
$exe = "$local\original\$(Split-Path $t.file -Leaf).unpacked.exe"
$runner = "$runnerTree\$Config\difftest.exe"
if (-not (Test-Path $runner)) { "no $runner (build first, without -NoBuild)"; exit 1 }
New-Item -ItemType Directory -Force $build | Out-Null # the results' folder, which a selective build doesn't make
$results = "$build\difftest" + $(if ($Tag) { ".$Tag" })
$runArgs = @('--image', $exe, '--json', "$results.json")
if ($filterText) { $runArgs += @('--filter', $filterText) }
if ($Trace) { $runArgs += @('--trace', $Trace) }
if ($Shuffle -gt 0) { $runArgs += @('--shuffle', $Shuffle); $Jobs = 1 }
if ($Repeat -gt 1) { $runArgs += @('--repeat', $Repeat); $Jobs = 1 }
$defaultJobs = $Jobs -le 0
if ($defaultJobs) { $Jobs = [Math]::Max(1, [Math]::Floor([Environment]::ProcessorCount / 2)) }
# Only unfiltered Release full-suite runs may update the shared local\difftest-times.txt; filtered, Debug, or
# diagnostic runs still read it for shard balancing via a read-only temp snapshot (protecting even older -NoBuild runners).
$canWriteTimes = (-not $filterText) -and ($Config -eq 'Release') -and (-not $Trace) -and ($Shuffle -le 0) -and ($Repeat -le 1) -and ($Jobs -gt 1)
$previousWriteTimes = $env:TS2_DIFFTEST_WRITE_TIMES
$tempTimesFile = $null
if ($Jobs -gt 1 -and -not $Trace) {
    $sharedTimes = "$local\difftest-times.txt"
    if ($canWriteTimes) {
        $runArgs += @('--jobs', $Jobs, '--times', $sharedTimes)
    } else {
        $tempTimesFile = "$build\difftest-times-$PID.read.txt"
        $runArgs += @('--jobs', $Jobs, '--times', $tempTimesFile)
    }
}
# The function table that names a fault address inside the original (best effort: a failure here only loses the names).
$funcsFile = "$build\difftest.funcs.txt"
try {
    & "$mainRoot\.venv\Scripts\python.exe" -I "$PSScriptRoot\difftest_funcs.py" $funcsFile | Out-Null
    if (Test-Path $funcsFile) { $env:DIFFTEST_FUNCS = $funcsFile }
} catch { }
$env:TS2_LOCAL = "$local"   # tests that read the game copy (fonts) find it from any worktree location
if ($StackFill) { $env:TS2_STACK_FILL = '1' } else { Remove-Item Env:\TS2_STACK_FILL -ErrorAction SilentlyContinue }

# After a run: the parts of a comma -Filter that selected no test (as harness/main.cpp selects: a test-name substring,
# case-sensitive, or the stem of a tests/ file that registers tests). The pre-build check above is lenient (names built
# by macros); this one reads what ran, so a part that matched nothing can't hide behind the other parts' results.
function Test-PartSelected([string]$one, [string[]]$names) {
    if (@($names | Where-Object { $_.Contains($one) }).Count) { return $true }
    $stem = if ($one.Length -gt 4) { $one -creplace '\.cpp$', '' } else { $one }
    $file = Join-Path "$root\tests" "$stem.cpp"
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {  # a stem a glob or prefix found in a tests/ subfolder
        $file = @(Get-ChildItem "$root\tests" -Filter "$stem.cpp" -Recurse -File | Select-Object -First 1 |
            ForEach-Object { $_.FullName })[0]
        if (-not $file) { return $false }
    }
    $text = [IO.File]::ReadAllText($file)
    if ($text -match '\bDIFF_TEST\b|\bRegistrar\s*\(') { return $true }
    foreach ($m in [regex]::Matches($text, '(?m)^[ \t]*#[ \t]*include[ \t]*"([^"]+)"')) {
        # a wrapper macro from a tests/ header (FACE_TEST in DIFF_TEST's place)
        $h = Join-Path "$root\tests" $m.Groups[1].Value
        if ((Test-Path -LiteralPath $h -PathType Leaf) -and ([IO.File]::ReadAllText($h) -match '\bDIFF_TEST\b')) {
            return $true
        }
    }
    return $false
}
function Get-UnmatchedParts([string[]]$names) {
    if (-not $filterText -or $filterText.StartsWith('@')) { return @() }
    $out = @()
    foreach ($group in $filterGroups) {
        if (-not @($group.members | Where-Object { Test-PartSelected $_ $names }).Count) { $out += $group.part }
    }
    return $out
}
# After a run to its end of a selective runner: the tests tools/covselect.py read from the selected files that didn't register
# (one behind an #if, or a file covselect.py misreads). Nothing else in the output shows that they are missing, so a run that
# otherwise passed goes on with Resolve-Missing.
function Get-MissingExpected([string[]]$names) {
    if (-not $selection) { return }
    $ran = New-Object System.Collections.Generic.HashSet[string]
    foreach ($n in $names) { [void]$ran.Add($n) }
    $missing = @($selection.expected | Where-Object { $_ -and -not $ran.Contains($_) })
    if ($missing.Count) {
        "difftest: WARNING selective runner: $($missing.Count) selected test(s) of tests/ did not run: $(@($missing | Select-Object -First 5) -join ', ')"
    }
}
# After Get-MissingExpected named tests in a run that would have passed: runs the filter on the whole runner, or refuses where
# that may not be built. Sets $script:wholeCode, the exit code this script ends with.
function Resolve-Missing {
    if ($NoBuild) {
        'difftest: selective: this run says nothing about those tests, and -NoBuild keeps the whole runner from being built: ' +
            'run without -NoBuild, or with -NoSelective (exit 3)'
        $script:wholeCode = 3
        return
    }
    'difftest: selective: fallback to the whole runner in build\: a selected test is missing from the selective one'
    & $PSCommandPath @wholeRun
    $script:wholeCode = $LASTEXITCODE
}
function Get-RanNames([string[]]$lines) {
    foreach ($l in $lines) {
        if ($l -match '^\[(pass|fail|error)\] (\S+) \(rva') { $Matches[2] }
        elseif ($l -match '^difftest\.exe died in test (\S+)') { $Matches[1] }
    }
}
function Format-Unmatched([string[]]$parts) {
    "FILTER PART(S) MATCHED NO TEST: '$($parts -join "', '")' (not in any test name that ran, case-sensitive, and no" +
        " tests/ file with that stem registers tests). This run's results leave that part's tests out: fix or drop it" +
        " (exit 3)."
}
# Tests print expected crash notes to stderr (Bcon_GetBconTable): never let that end the script.
$ErrorActionPreference = 'Continue'

# After a run: the sandbox folders runners left in %TEMP%\ts2difftest (harness/sandbox.cpp names each by its runner's
# process id and deletes it at a normal exit; a runner that died or was killed leaves it). Only folders whose name is a
# process id that no running difftest process has are removed (a reused id of another program doesn't keep a folder),
# so a runner of another worktree keeps its own.
function Remove-StaleSandboxes {
    $sandboxRoot = Join-Path ([System.IO.Path]::GetTempPath()) 'ts2difftest'
    if (-not (Test-Path -LiteralPath $sandboxRoot)) { return }
    $live = @{}
    foreach ($proc in [System.Diagnostics.Process]::GetProcesses()) {
        try {
            if ($proc.ProcessName -like 'difftest*') { $live[[string]$proc.Id] = $true }
        } catch {}
    }
    $cutoff = (Get-Date).AddMinutes(-2)
    foreach ($d in @(Get-ChildItem -LiteralPath $sandboxRoot -Directory -ErrorAction SilentlyContinue)) {
        if ($d.Name -notmatch '^\d+$' -or $live.ContainsKey($d.Name) -or $d.LastWriteTime -gt $cutoff) { continue }
        try { Remove-Item -LiteralPath $d.FullName -Recurse -Force -ErrorAction Stop } catch {}
    }
}

# Serialize concurrent full-suite runs across worktrees via OS-enforced file locks in the main checkout's local/locks/
# (auto-released by Windows if a process exits or is killed). Two concurrent 8-shard runs (16 shards) plus builds/Ghidra
# still occasionally exhausted Windows virtual commit charge and caused spurious VirtualAlloc/malloc OOM (0xe06d7363) or
# fixed-base (0xa0000000) shard deaths (notes/decisions.md 2026-12-06); serializing full runs (Slots = 1 by default,
# overridable with TS2_DIFFTEST_SLOTS) keeps peak commit low and finishes the first runner ~4 min sooner.
# Filtered runs (-Filter) are short and never wait.
function Acquire-FullSuiteLease([int]$Slots = 1) {
    if ($env:TS2_DIFFTEST_SLOTS -match '^\d+$' -and [int]$env:TS2_DIFFTEST_SLOTS -ge 1) {
        $Slots = [int]$env:TS2_DIFFTEST_SLOTS
    }
    $lockDir = Join-Path $local 'locks'
    New-Item -ItemType Directory -Force $lockDir | Out-Null
    $announced = $false
    while ($true) {
        for ($s = 0; $s -lt $Slots; $s++) {
            $path = Join-Path $lockDir "difftest-full-$s.lock"
            try {
                $fs = [System.IO.File]::Open($path, [System.IO.FileMode]::OpenOrCreate,
                                             [System.IO.FileAccess]::ReadWrite, [System.IO.FileShare]::None)
                $info = [System.Text.Encoding]::UTF8.GetBytes("pid=$PID root=$root`n")
                $fs.SetLength(0); $fs.Write($info, 0, $info.Length); $fs.Flush()
                return $fs
            } catch [System.IO.IOException] { }
        }
        if (-not $announced) {
            [Console]::Error.WriteLine("difftest: waiting for one of $Slots full-suite slots ($lockDir)...")
            $announced = $true
        }
        Start-Sleep -Seconds 2
    }
}

# Registers the run as active (tools/common.ps1; after the lease, so a waiting run doesn't count) and, in a lane without
# an explicit -Jobs, lowers --jobs to its share. A full suite keeps at least 4 shards: only one runs at a time, and the
# others wait for its lease.
function Enter-TestRun {
    $floor = if ($filterText) { 2 } else { 4 }
    $entry = Enter-ActiveBuild 'difftest run' $floor -Waited $waited
    $at = [Array]::IndexOf($runArgs, '--jobs')
    if ($defaultJobs -and $at -ge 0 -and $isWorktree -and -not $env:TS2_NO_YIELD -and $entry.Share -gt 0 -and $entry.Share -lt $Jobs) {
        $runArgs[$at + 1] = $entry.Share
        [Console]::Error.WriteLine("difftest: $($entry.Active) builds or test runs active on this machine; --jobs $($entry.Share) (-Jobs n overrides)")
    }
    $entry
}

function Copy-ReadOnlyTimesSnapshot {
    if ($tempTimesFile -and (Test-Path -LiteralPath "$local\difftest-times.txt" -PathType Leaf)) {
        try { Copy-Item -LiteralPath "$local\difftest-times.txt" -Destination $tempTimesFile -Force -ErrorAction Stop }
        catch { }
    }
}

if (-not $Summary) {
    # The runner prints as it goes; which tests ran comes from its --json file afterwards (removed first: a runner
    # that dies writes none, and then nothing is said about the parts).
    Remove-Item -LiteralPath "$results.json" -ErrorAction SilentlyContinue
    $asked = [DateTime]::UtcNow
    $fullLease = if (-not $filterText -and $Jobs -gt 1) { Acquire-FullSuiteLease } else { $null }
    $waited = ([DateTime]::UtcNow - $asked).TotalSeconds
    $testRun = $null
    try {
        Copy-ReadOnlyTimesSnapshot
        $env:TS2_DIFFTEST_WRITE_TIMES = if ($canWriteTimes) { '1' } else { '0' }
        $testRun = Enter-TestRun
        & $runner @runArgs
        $code = $LASTEXITCODE
    } finally {
        Exit-ActiveBuild $testRun
        $env:TS2_DIFFTEST_WRITE_TIMES = $previousWriteTimes
        if ($tempTimesFile) { Remove-Item -LiteralPath $tempTimesFile -Force -ErrorAction SilentlyContinue }
        if ($fullLease) { $fullLease.Dispose() }
    }
    Remove-StaleSandboxes
    $names = @()
    $wrote = Test-Path -LiteralPath "$results.json"
    if ($filterText -and $wrote) {
        try { $names = @((Get-Content -Raw "$results.json" | ConvertFrom-Json).tests | ForEach-Object { $_.name }) } catch { }
    }
    $missing = if ($wrote -or -not $code) { Get-MissingExpected $names } # a runner that died leaves out the tests after it
    if ($missing) {
        $missing
        if (-not $code) { Resolve-Missing; exit $wholeCode }
    }
    if ($filterText -and $wrote) {
        $unmatched = @(Get-UnmatchedParts $names)
        if ($unmatched.Count) { Format-Unmatched $unmatched; exit 3 }
    }
    exit $code
}

$out = "$results.out.txt"
$err = "$results.err.txt"
$shownAs = "build\$(Split-Path -Leaf $results)"
$asked = [DateTime]::UtcNow
$fullLease = if (-not $filterText -and $Jobs -gt 1) { Acquire-FullSuiteLease } else { $null }
$waited = ([DateTime]::UtcNow - $asked).TotalSeconds
$testRun = $null
try {
    Copy-ReadOnlyTimesSnapshot
    $env:TS2_DIFFTEST_WRITE_TIMES = if ($canWriteTimes) { '1' } else { '0' }
    $testRun = Enter-TestRun
    $quoted = $runArgs | ForEach-Object { '"' + "$_" + '"' }
    # Not -Wait: it waits for every process the runner ever started, so one left behind would hold this run for ever.
    $p = Start-Process -FilePath $runner -ArgumentList $quoted -NoNewWindow -PassThru `
            -RedirectStandardOutput $out -RedirectStandardError $err
    $null = $p.Handle # kept open, or the exit code is gone with the process
    $p.WaitForExit()
    $code = $p.ExitCode
} finally {
    Exit-ActiveBuild $testRun
    $env:TS2_DIFFTEST_WRITE_TIMES = $previousWriteTimes
    if ($tempTimesFile) { Remove-Item -LiteralPath $tempTimesFile -Force -ErrorAction SilentlyContinue }
    if ($fullLease) { $fullLease.Dispose() }
}
$lines = @(Get-Content $out)
$missing = Get-MissingExpected @(Get-RanNames $lines)
if ($missing -and -not $code) { # before anything that could read as this run's result
    $missing
    Remove-StaleSandboxes
    Resolve-Missing
    exit $wholeCode
}
# A filter part that selected nothing comes first, before any line that could read as a pass ("repeat: no test failed").
$unmatched = @(Get-UnmatchedParts @(Get-RanNames $lines))
if ($unmatched.Count) { Format-Unmatched $unmatched }
$totals = $null
$keep = $false
$shown = 0
$died = $false
$inDied = $false
foreach ($l in $lines) {
    # The monitor's report when the runner dies (harness/monitor.h): shown whole, to its "difftest.exe died ..." line
    # (with -Jobs, the other shards' results and the restarted shard's follow it).
    if ($l -match '^DIED ') { $died = $true; $inDied = $true; $keep = $false; $l; continue }
    if ($inDied) { $l; if ($l -match '^difftest\.exe died') { $inDied = $false }; continue }
    # -Jobs: a shard restarted after a death or that never ran a test, and the shards' times.
    if ($l -match '^difftest: shard') { $keep = $false; $l; continue }
    if ($l -match '^\[(fail|error)\]') { $keep = $true; $shown = 0; $l; continue }
    if ($l -match '^\[') { $keep = $false; continue }
    if ($l -match '^\d+ run, \d+ failed$') { $totals = $l; $keep = $false; continue }
    if ($l -match '^NO TESTS MATCHED') { $l; continue }
    if ($l -match '^repeat: ') { $keep = $false; $l; continue }
    if ($keep -and $l -match '^\s' -and $shown -lt 12) { $l; $shown++ }
    elseif ($keep -and $l -match '^\s' -and $shown -eq 12) { "    ... (more in $shownAs.out.txt)"; $shown++ }
}
$errLines = @(Get-Content $err -ErrorAction SilentlyContinue).Count
if ($totals) {
    if (-not $died) { $missing }
    $totals
    # -Jobs: a shard's runner died and the rest of its tests ran in a new one (died tests count as failed).
    if ($died) { 'a runner died (report above; its shard went on after the test): exit code {0} (0x{1:x8})' -f $code, $code }
} elseif ($died) {
    'difftest.exe ended without its totals line: exit code {0} (0x{1:x8}); report above' -f $code, $code
    if ($errLines) { 'last stderr lines:'; Get-Content $err | Select-Object -Last 5 | ForEach-Object { "    $_" } }
} else {
    # The runner died mid-test: the last test it started is the last [..] line's successor; show the tail.
    'difftest.exe ended without its totals line: exit code {0} (0x{1:x8}); last output lines:' -f $code, $code
    $lines | Select-Object -Last 8 | ForEach-Object { "    $_" }
    if ($errLines) { 'last stderr lines:'; Get-Content $err | Select-Object -Last 5 | ForEach-Object { "    $_" } }
}
if ($errLines) { "($errLines stderr lines in $shownAs.err.txt)" }
Remove-StaleSandboxes
if ($unmatched.Count) { exit 3 }
exit $code
