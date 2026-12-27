<#
Starts our own exe of the game (standalone/boot_window.cpp) in a game instance and says how far the start came.

    tools\boot_window.ps1 -Instance 3 [-Stop OpenWindow|NeighborhoodChooser|Neighborhood|Lot] [-Neighborhood N001] [-Lot 6] [-Unmapped] [-StopUnbuilt] [-Sound] [-ExtraArgs @('-l:german')] [-Quiet] [-TimeoutSec 300] [-DryRun]

    -Instance     local\game-N (tools\instances.ps1 makes it); the user data goes to local\userdata-N
    -Stop         startup state or game mode (NeighborhoodChooser, Neighborhood, Lot) after which the game quits
                  (TS2_BOOT_STOP); none: it runs until closed or the timeout
    -Neighborhood once in NeighborhoodChooser, load this neighbourhood by prefix (e.g. N001, E001; TS2_BOOT_NEIGHBORHOOD)
    -Lot          once in Neighborhood, load this lot by numeric id (e.g. 6 -> "*6") or lot name (TS2_BOOT_LOT)
    -Unmapped     boot_window_unmapped: a use of the game's image crashes with the RVA it wanted (docs/subsystems/startup/boot-gate.md)
    -StopUnbuilt  end at the first class asked for that isn't built (TS2_UNBUILT=stop)
    -Sound        omit -nosound so the EA audio renderer / iSND mixer runs live
    -ExtraArgs    additional command-line switches appended to the game invocation (e.g. -l:german)
    -Quiet        off-screen window with focus returned (TS2REIMPL_QUIET=1); safe for unattended runs
    -DryRun       every check and the command line, but nothing copied or started

Build it first (Invoke-Build boot_window). It is a real start of the game, so only whoever may run the game runs this
(docs/orchestrator.md). It never runs beside another game: they share a mutex, and a game writes where this looks. The
player's own folder, Documents\EA Games, is listed before and after; any difference fails the run. The program makes its own
checks too (exit code 2).

Output: local\boot_window\<instance>-<time>.out and .err. Exit code: the program's; 5 after the timeout, 6 when the
player's folder changed.
#>
param(
    [Parameter(Mandatory)][ValidateRange(1, 99)][int]$Instance,
    [string]$Stop,
    [string]$Neighborhood,
    [string]$Lot,
    [switch]$Unmapped,
    [switch]$StopUnbuilt,
    [switch]$Sound,
    [string[]]$ExtraArgs = @(),
    [switch]$Quiet,
    [int]$TimeoutSec = 300,
    [string]$Config = 'Release',
    [switch]$DryRun
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\common.ps1"

# Name, size and time of everything in a folder, a line each.
function Get-Listing([string]$Folder) {
    if (-not (Test-Path -LiteralPath $Folder)) { return @() }
    @(Get-ChildItem -LiteralPath $Folder -Recurse -Force | ForEach-Object {
        $size = if ($_.PSIsContainer) { 'dir' } else { $_.Length }
        "$($_.FullName)|$size|$($_.LastWriteTimeUtc.Ticks)"
    } | Sort-Object)
}

$i = Get-Instance $Instance
$name = if ($Unmapped) { 'boot_window_unmapped' } else { 'boot_window' }
$built = "$build\$Config\$name.exe"
$exe = "$($i.Bin)\$name.exe"

if (-not (Test-Path -LiteralPath $built)) { throw "$built is not built (Invoke-Build $name)" }
if (-not (Test-Path -LiteralPath $i.Bin)) { throw "instance $Instance does not exist: $($i.Bin) (tools\instances.ps1)" }
foreach ($folder in $i.Bin, $i.UserData, $i.AllUsers) {
    if (-not $folder.StartsWith("$local\", [StringComparison]::OrdinalIgnoreCase)) { throw "$folder is not under $local" }
    if ($folder -match '\s') { throw "the game splits its command line at spaces: $folder" }
}
$running = @(Get-Process Sims2EP9, ts2host, boot_window, boot_window_unmapped -ErrorAction SilentlyContinue)
if ($running) { throw "a game is running: $(($running | ForEach-Object { "$($_.Name) ($($_.Id))" }) -join ', ')" }

$arguments = @('-w')
if (-not $Sound) { $arguments += '-nosound' }
$arguments += @("-activeUserDataDir:$($i.UserData)", "-activeAllUsersDataDir:$($i.AllUsers)")
if ($ExtraArgs) { $arguments += $ExtraArgs }
"$exe $($arguments -join ' ')"
if ($DryRun) { 'dry run: not started'; return }

$logs = "$local\boot_window"
New-Item -ItemType Directory -Force $logs, $i.UserData, $i.AllUsers | Out-Null
$log = "$logs\$Instance-$(Get-Date -Format yyyyMMdd-HHmmss)"
$players = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'EA Games'
$before = Get-Listing $players
$saved = $env:TS2_BOOT_STOP, $env:TS2_BOOT_NEIGHBORHOOD, $env:TS2_BOOT_LOT, $env:TS2_BOOT_CONTROL, $env:TS2_UNBUILT, $env:TS2REIMPL_QUIET
$timedOut = $false
try {
    $env:TS2_BOOT_STOP = if ($Stop) { $Stop } else { $null }
    $env:TS2_BOOT_NEIGHBORHOOD = if ($Neighborhood) { $Neighborhood } else { $null }
    $env:TS2_BOOT_LOT = if ($Lot) { $Lot } else { $null }
    $env:TS2_BOOT_CONTROL = $null
    $env:TS2_UNBUILT = if ($StopUnbuilt) { 'stop' } else { $null }
    $env:TS2REIMPL_QUIET = if ($Quiet) { '1' } else { $null }
    Copy-Item -LiteralPath $built $exe -Force
    $startParams = @{
        FilePath               = $exe
        ArgumentList           = $arguments
        WorkingDirectory       = $i.Bin
        PassThru               = $true
        NoNewWindow            = $true
        RedirectStandardOutput = "$log.out"
        RedirectStandardError  = "$log.err"
    }
    $process = Start-Process @startParams
    $null = $process.Handle # kept open, or the exit code is lost
    if (-not $process.WaitForExit($TimeoutSec * 1000)) {
        $timedOut = $true
        $process.Kill()
        $process.WaitForExit()
    }
} finally {
    $env:TS2_BOOT_STOP, $env:TS2_BOOT_NEIGHBORHOOD, $env:TS2_BOOT_LOT, $env:TS2_BOOT_CONTROL, $env:TS2_UNBUILT, $env:TS2REIMPL_QUIET = $saved
    Remove-Item -LiteralPath $exe -Force -ErrorAction SilentlyContinue
}
Get-Content -LiteralPath "$log.out", "$log.err"
"output: $log.out, $log.err"
$changed = @(Compare-Object $before (Get-Listing $players))
if ($changed) {
    "FAILED: the player's folder changed ($players):"
    $changed | ForEach-Object { "  $($_.SideIndicator) $($_.InputObject)" }
    exit 6
}
if ($timedOut) { "still running after $TimeoutSec s: ended"; exit 5 }
"exit code $($process.ExitCode)"
exit $process.ExitCode
