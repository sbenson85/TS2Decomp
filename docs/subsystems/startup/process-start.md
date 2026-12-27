# Startup: E1, taking over the process start

Part of the startup notes (`docs/subsystems/startup.md`: what the subsystem is, the list of pages, open questions).
Read when working on the CRT entry, WinMain, `[Startup] OwnStart` or milestone E's runs.

## E1: taking over the process start

Design by lane GC (2026-10-18) for milestone E. Facts first (disassembly, the PE file, xrefs), then the options, the
recommendation, the step done in this lane and the acceptance text proposed for the coordinator.

### What the original start does

* `entry` 0x8248a3 (10 B): `__security_init_cookie` 0x8258a9 (the image's /GS cookie at 0x104f540, complement 0x104f580),
  then a jump to `__scrt_common_main_seh` 0x824727 (318 B, an SEH4 frame whose filter is `_seh_filter_exe` 0x842b14).
* 0x824727, in order (try level 0 from after the CRT initialisation to the returns):
  1. `__scrt_initialize_crt(1)` 0x824af8; false -> `__scrt_fastfail(7)` 0x82595c (outside the try).
  2. `__scrt_acquire_startup_lock` 0x824ac6 (al = "nested", kept for step 4).
  3. The native start-up state 0x10df7e8: 1 -> fastfail(7); 0 -> state 1, `_initterm_e` over the XI table 0xd9b3ac..0xd9b3d8
     (11 slots, 10 entries: section 1 of `docs/startup-map.md`), a non-zero result returns **255** at once (no exit, no
     lock release); then `_initterm` over the XC table 0xd9a724..0xd9b3a8 (801 slots, 800 entries: section 2), state 2;
     2 -> "already initialised" (a flag in bl, read on the managed exit paths).
  4. `__scrt_release_startup_lock(nested)` 0x824c4c.
  5. The dynamic TLS callbacks: slots 0x110a388 (init, called `(0, DLL_THREAD_ATTACH, 0)` after the CFG check through
     0xd9a71c, which points at the bare `ret` 0x140fe0) and 0x110a384 (dtor, `_register_thread_local_exe_atexit_callback`
     0x82f699), each only when non-null and `__scrt_is_nonwritable_in_current_image` 0x824bb8 says so. **Both slots are in
     .data and zero in the file: never called in this game.**
  6. `WinMain(0xA0000000, 0, __get_narrow_winmain_command_line() 0x8434c1, __scrt_get_show_window_mode() 0x825a71)`
     (WinMain ignores all four).
  7. `__scrt_is_managed_app` 0x825aa2: false for this native exe -> **`exit(code)` 0x82f6bf** (db name `_loaddll` is
     wrong), which runs the game CRT's atexit list and ends the process. The managed branch (`_cexit` 0x82f674 unless
     "already initialised", `__scrt_uninitialize_crt(1, 0)` 0x824c69, return the code) is dead here.
  8. Exception path: the filter `_seh_filter_exe(code, info)`; if it selects the handler: not managed -> `_exit(code)`
     0x82f683 (db `_Exit`); managed -> `_c_exit` 0x82f665 unless already initialised, return the code.
* What WinMain itself takes from the game's CRT: `atexit` 0x824cbe for the two statics' destructors (thunks 0xd988fa,
  0xd988f0), the thread-safe-statics protocol for the two guards (0x10fdce8, 0x10fdf58, compared with the thread's
  epoch in the image's TLS slot), and **`exit(0)` 0x82f6bf** on the Steam-failure path (not `_exit`: the atexit list
  runs). The storage 0x10fdb50 / 0x10fdcf0 and the guards are referenced only by WinMain and the two thunks (xrefs).
* Two CRTs are in the process today. The host is an MSVC 14.40 `/MT` exe whose own CRT started first (our code, our
  statics, our `std::atexit`); the image's CRT (libcmt / libucrt of the same family: `atexit`, `_Init_thread_header`
  0x824d4f, `setlocale` 0x837dcc, `rand` 0x83c90a / `srand` 0x83c92b are byte-matched) is started by `entry`. Both
  allocate from the process heap, which is why memory crosses freely between our code and the game's. Everything
  else is per CRT: the atexit list, the statics epoch, stdio, locale (game code calls `setlocale`: 0x1b18b5, 0x32d62,
  0x33014, 0x448c4, 0x449b1), `errno`, the `rand` state (`srand` from 0x766a92), the terminate / purecall / new
  handlers, `exit`. The host's own atexit list never runs: the game's `exit` ends the process.

### The options

| | (a) keep the game's start, hook WinMain | (b) our start sequencer drives the image's CRT | (c) one CRT: ours for the image too |
|---|---|---|---|
| What runs | `entry`, 0x824727, XI, XC: the game's; WinMain 0xc2b87c hooked to `WinMainBody` | the host calls our sequencer instead of `entry`; it calls the image's CRT steps (cookie, `__scrt_initialize_crt`, the lock, `exit`) as a library, runs XI / XC with our toolchain's `_initterm_e` / `_initterm`, then `WinMainBody` directly | every game-CRT entry point game code reaches is hooked to our toolchain's function; the image's CRT is never initialised; XC run by our start; `exit` is ours |
| atexit | the game CRT's (the seam bound to the image's `atexit`) | the game CRT's (same binding); order as the original: framework and application registered last, destroyed first | ours: one list, our statics, the image's ~610 destructors and the two statics in true LIFO order |
| statics epoch | the game's for game code; WinMain's two guards written as "done" (1) by ours, read by nobody else | same | ours |
| exit | the game's `exit` (Steam failure, return of WinMain) | the game's `exit` (bound), the original's path; the host's own atexit list still never runs (unchanged) | ours: our list runs, then ExitProcess |
| What breaks | nothing new if the seams are bound to the image's CRT; **but a hook is on by default** (hook tables have no default-off entry), so it changes the default start at once | nothing by construction: the sequencer is difftested against `entry` with every callee recorded; the risk is `WinMainBody`'s first run in game, isolated by the switch's two values | all or nothing per state family: one missed function (one of the 31 `crt-equivalents`, an inlined access, `_purecall` in game vtables, the EH runtime's per-thread data, `FILE` / locale objects handed between functions) works on a CRT nobody initialised; only testable in game |
| Tests | WinMainInfra_WinMain (exists); in game: hook counts | WinMainStart_Entry (new: our sequencer vs the original `entry`, both driving the same recorders) + WinMainInfra_WinMain; in game: `[Startup] OwnStart=1` (our sequencer, the game's WinMain), then `=2` (ours) | per family contract tests against our CRT; in game for everything |
| Milestone E | not met (the CRT entry is the game's) | met: the start sequence, WinMain, RunApp, Startup state 0 and the framework constructor are ours; the image's CRT is a library we call, as stage 4 allows | met |
| Left for stage 5 | everything about the start | the sequencer's image bindings (cookie, CRT init, XI, lock, `exit`), deleted with the image, and the XC entries not yet owned (stage 3, entry by entry, through a skip list, without touching the sequencer). What remains is our exe's own CRT start calling `WinMainBody`, which the toolchain provides | the hooks vanish with the image; same XC work. Least to undo, but stage 5 doesn't need it: once no game code runs there is no second CRT |

**Recommendation: (b).** It meets milestone E's text, changes nothing until the switch is on, has a real difftest
for the new code (the sequencer against `entry` / 0x824727 with every callee recorded), splits its in-game risk
into two switch values, and leaves for stage 5 only bindings that disappear with the image. (c) is not needed for
E or for stage 5; keep it as a per-family fix for the day a CRT split bites (locale-dependent CRT calls in our
replacements while game code has called `setlocale`; a replacement that must share `rand`'s state with game
code: those call the image's function through a binding, or move the family to one CRT, decided case by case).
(a) is (b) with `OwnStart=1`'s sequencer removed: no reason to do it separately.

Rules that follow, for this and later lanes:
* src/ never names an image-CRT function: the host binds them (`winmainstart::ImageCrt`, `winmaininfra::Seams()`
  `registerAtExit` / `exit`). The bindings are the stage-5 removal list. (kImageCrt's two data writes in the
  handler installer predate this and stay as they are.)
* Exit-time work registered by our code that must run at the game's exit goes through the bound `atexit`, not
  `std::atexit` (the host's list never runs). Code that ends the process goes through the bound `exit`
  (`cGZFramework::sExit` for AbortiveQuit can be bound the same way, which would unblock hooking 0x142270).
* The two statics keep the game's storage for now (nothing else reads it); in the standalone build they become
  ordinary function-local statics of `WinMainBody`.

### The switch and the in-game runbook (for the coordinator)

`ts2reimpl.ini` next to the host: `[Startup] OwnStart=0` (or absent) is today's start, byte for byte (`entry()`).
`OwnStart=1`: our sequencer with the game's WinMain 0xc2b87c bound as the WinMain step. `OwnStart=2`: our sequencer
with `winmaininfra::WinMainBody`, its `registerAtExit` / `exit` seams bound to the image's `atexit` 0x824cbe / `exit`
0x82f6bf. The host logs `own start: mode N`, the sequencer's steps (`XI` / `XC` counts, `WinMain`), and for mode 2
the framework and application constructions and their destructors at exit (logging wrappers around the seams).
Runbook: mode 1 to the main menu and quit; then mode 2, the usual smoke (load a lot, quit from the menu). Look for: the
`own start` lines (`mode N`, `10 XI initialisers`, `800 XC initialisers`, `XC initialisers done`, `calling ... WinMain`),
no fault-log entry, the same hook counts as a default run in mode 1; in mode 2 `WinMain_RunApp`, `cCTGFramework_Construct`
and `cTSAppFW_Construct` stay 0 (our WinMain calls our RunApp and constructs both directly, not through the hooked
RVAs), the two `constructing ... (ours)` lines, and at exit `exit(0) through the image's CRT` followed by the
destructor lines (application first, then framework); exit code 0. A failure in mode 1 is the
sequencer or a binding; one only in mode 2 is `WinMainBody` (its callees are verified, it has never run in game).

### Done in this lane (first step of (b))

* `src/app/WinMainStart.{h,cpp}`: `winmainstart::RunImageStart` (entry) and `CommonMain` (0x824727) on the
  `ImageCrt` binding table. Difftest `WinMainStart_Entry` (`tests/winmain_start.cpp`): the original `entry` against
  ours, all nineteen callees recorders on both sides (redirected in the original, bound in ours), 600 scenarios over
  the CRT-init answer, the lock's answer, the start-up state (0, 1, 2, other), XI failing, both TLS slots filled or not
  with either section answer, junk in the upper bytes of every bool / `ax` answer, WinMain returning, raising an SEH
  exception or ending in a nested exit, managed or not, the filter handling or passing on; compares the call log with
  arguments, the result, how the run ended and the state variable; fails if any of 14 paths is never reached.
* `host/main.cpp`: `[Startup] OwnStart` (above); default unchanged. Builds (`ts2host`); not run (lanes don't run the game).
* `winmaininfra::WinMainSeams::exit` (was `exitProcess`, default `_exit`): the original's Steam-failure path calls
  `exit` 0x82f6bf, so the default is now `std::exit`, and mode 2 binds the image's.
* Next: the coordinator's runs (mode 1, mode 2); RunApp 0xc2d23b to `verified` (done, lane GH: below);
  then, as stage 3 work, a skip list in the host's XC runner for initialisers whose objects our build defines.

### Milestone E acceptance (draft for the coordinator to propose)

> **E. The startup path to the framework's first state.** Run: `local/game` with `[Startup] OwnStart=2`, the
> standard smoke scenario (main menu, load a neighbourhood lot, quit from the menu). Evidence: (1) the host log shows
> our start (`own start: mode 2`, 10 XI and 800 XC entries run by our sequencer, our WinMain called; the image's
> `entry` and WinMain 0xc2b87c are not run), the framework and application constructed by our constructors at the
> game's static storage, the game reaching the main menu and a lot, and the two destructors run from the image CRT's
> atexit list at exit; (2) the process exits
> with code 0 and no fault-log entry; (3) the same scenario with `OwnStart=0` is unchanged; (4) status: the
> sequencer (entry 0x8248a3, `__scrt_common_main_seh` 0x824727) and WinMain 0xc2b87c verified by difftest, RunApp
> 0xc2d23b verified (done by lane GH: the unwind difference was gone since the /GS- build, see below), RunFramework 0xc2d0a8
> and GZFrameWork_Startup verified. Not part of E: the static initialisers from our source (stage 3), our CRT for
> image code (option (c)). After acceptance the switch's default becomes 2.

### Milestone E: the exact run (lane GH, for the coordinator)

Evidence item (4) as of lane GH (2026-10-18):
* RunApp 0xc2d23b: `verified` (difftest, hooked). The "SEH3 vs SEH4" hold was obsolete: since the /GS- build
  (c943df9) our `__try` is `__SEH_prolog` + `_except_handler3` from our toolchain, byte-identical library code to the
  original's (0x824dc0, 0x826a30, 0x829a60, 0x829ae0, 0x829a19), so the crash path unwinds the same way (thrown object
  destroyed, then RtlUnwind without a record: no /EHs destructors, `__finally` blocks run). The difftest now shows
  each of these in its log and kills a /GS (SEH4) build of WinMain.size.cpp. Keep game code at /GS-: the
  TS2_ESPCHECK build is SEH4 here and fails WinMain_RunApp.
* RunFramework 0xc2d0a8 and GZFrameWork_Startup 0x144514: `verified` and hooked; under `OwnStart=2` ours call
  each other directly (RunApp -> RunFramework -> `fw_startup::GZFrameWork_Startup`), so their hooks only matter
  for modes 0/1. Nothing missing.
* Framework and application constructors (0xc2ccdb, 0xc26147): `verified`, hooked; mode 2 builds both through the
  seams instead (the hooks then count 0).
* entry 0x8248a3, `__scrt_common_main_seh` 0x824727, WinMain 0xc2b87c: `mapped`, difftested (WinMainStart_Entry,
  WinMainInfra_WinMain). They move to `verified` with `"in_effect": "callers"` only after: GE's trap and
  callers check for these three, and a passing mode-2 run below. WinMain keeps one known difference (its two
  statics' guard words get 1, not the game CRT's epoch; nothing else reads them, xrefs).

Before the run counts: lane GE's host trap on the image's `entry` 0x8248a3, `__scrt_common_main_seh` 0x824727 and
WinMain 0xc2b87c (a log line and a stop if reached) and its `tools/callers.py` check of those three are merged; RunApp
is `verified` (lane GH). The two tool gaps lane GH found are closed (lane GI): the scenario step `quit` asks the game to
quit through its own request, and game.ps1 records the process exit code (`stop` is still `Stop-Process -Force`, and
says so instead of a code).

**How `quit` quits** (host control `quit`, host/control.cpp; lane GI, read from the binary): it posts the game's quit
request, a cRZMessage2Standard with id 0x4beb45bb and only value 0 = 0x40000, to the message server. The same message is
posted by the options panel's Quit button once its "quit?" dialog is answered yes (cTSWinProcOptionsPanel slot 25
0x649eef, control 0xa220) and by the launcher's shutdown request (cTSAppFW::PreTranslateMessage 0xc296b4).
cTSGameStateController::DoMessage 0xc31a9e (case at 0xc32d26) passes value 0 to 0xc3be33 when the controller's input
count (+0x7c, the edi face's +0x78; 0xcd91ece9 moves it) is above 0, otherwise 0x40001. 0xc3be33 by state: bit 0 would
ask (0xc2f1e8 shows the "quit?"/"save first?" dialogs), bits 0x1800 would save; 0x40000 has neither. From a lot
(0xbea28c2) it posts 0x6d03d837 to leave the lot first; from the neighbourhood/main menu it runs the shutdown state
0xc3a866 ("inShutdown"), which ends with the framework's Quit(0) (cIGZFrameWork slot 19, 0x1431fc: PostQuitMessage),
so MainLoop sees WM_QUIT, RunApp returns g_ExitCode, WinMain returns and the CRT's exit runs the atexit list. Nothing is
called through `OriginalFunction`: the host posts the message with the game's own allocator and constructor, as its
`post`/`loadlot` commands do. A count at or below 0 (input disabled, e.g. mid-load) turns it into 0x40001, which shows
the "quit?" dialog and waits: send `quit` once the lot runs (after the scenario's `until:`), not during a load.

1. **Switch.** `local/game/EP9/TSBin/ts2reimpl.ini`, section `[Startup]`, key `OwnStart` (deploy does not touch the
   ini; an instance has its own in `local/game-N/EP9/TSBin`). Runs in this order: `OwnStart=0` (reference), `1`, `2`.
2. **Scenario** (one file for all three runs; `-ResetUserData` each time): `load-check` up to `shot:lot; log`
   (boot, Belladonna Cove, lot 6, 600 simulator frames), then `quit:300` (the game's own quit, no dialog, no save;
   the step waits up to 300 s for the process to end by itself and fails, killing it, otherwise); the `log` step
   before it gives the hook counts of item 4, and the rest is in `ts2host.log`. For modes 1/2 add
   `until:own start: atexit destroys the framework,5` after `quit` (it reads the finished log). No `stop` step.
   Record it once as e.g. `tools/scenarios/own-start.txt`.
3. **Exit code.** The scenario prints one line from `<bin>\ts2exit.txt` (game.ps1's watcher, beside `ts2host.log`)
   after the quit step: expected **`exit code 0 (0x00000000)`** in all three modes. `killed: ...` means `stop` (or a
   failed step) force-closed it; `exit code 1414676816 (0x54524150): trap fired` is lane GE's trap (the log has a
   `trap: original` line); `exit code 1 (0x00000001): trap not armed` is GE's arming failure. Modes 1/2 also log it:
   `own start: exit(0) through the image's CRT` is the code WinMain returned, passed to the image CRT's `exit` (which
   ends the process with it).
4. **Log lines** (`ts2host.log`), in order:
   * mode 0: `calling the image's entry point`; no `own start:` line.
   * mode 1: `own start: mode 1 (the game's WinMain)`, `own start: 10 XI initialisers`, `own start: 800 XC
     initialisers`, `own start: XC initialisers done`, `own start: calling the game's WinMain`, the usual game
     run, `own start: exit(0) through the image's CRT`. No destructor lines (the game's WinMain registers its own
     thunks 0xd988fa / 0xd988f0).
   * mode 2: as mode 1 with `mode 2 (our WinMain)` and `calling our WinMain`, then `own start: constructing the
     framework (ours) at <0x10fdb50 + image base>`, `own start: constructing the application (ours) at <0x10fdcf0
     + base>`; at the end `own start: exit(0) through the image's CRT`, `own start: atexit destroys the
     application`, `own start: atexit destroys the framework` (that order: LIFO).
   * all modes: no trap line from GE's guard, no `exception 0x...` / `c++ exception` fault-log lines that the mode-0
     run does not have too, and the last `log` line's hook counts: mode 1 the same hooks called as mode 0;
     mode 2 additionally `WinMain_RunApp`, `cCTGFramework_Construct`, `cTSAppFW_Construct` at 0 (our WinMain calls
     our RunApp and builds both objects itself), `GZFrameWork_Startup` non-zero only if a caller still reaches
     the game's address (ours calls `fw_startup::GZFrameWork_Startup` directly).
5. **Reading a failure.** Mode 1 failing: the sequencer or an image-CRT binding (host/main.cpp `ownstart`). Only
   mode 2: `WinMainBody` (its callees are verified; it has never run in game). A missing destructor line after
   `exit(0)`: the atexit binding (`ImageAtExit`). Exit code -1 with a message box: RunFrameworkGuarded's handlers
   (a cError / D3D exception: a real graphics failure, also in mode 0?); exit code 0 without `exit(0)` logged and
   with a reporter dump: RunApp's crash path (ExitProcess(0) after the report).

Note for the status rules: entry, 0x824727 and WinMain are not hooked under (b) (a hook is on by default, and the
host calls ours instead of the image's start). CLAUDE.md's `verified` asks for a hook; the coordinator should agree
with the user that "called by the host instead of the original, under the accepted switch" stands in for it here.
