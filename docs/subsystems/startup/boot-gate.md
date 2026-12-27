# Startup: what the standalone build must own, and the boot gate

Part of the startup notes (`docs/subsystems/startup.md`: what the subsystem is, the list of pages, open questions).
Read when working on `standalone/boot_check.cpp` or `boot_window.cpp`, their reference count in `tools/noimage_gates.json`, or the standalone start.

## What the standalone build must own

* **The CRT seam.** Our own entry: `entry` 0x8248a3 / `__scrt_common_main_seh` 0x824727 are the
  game's CRT; while it runs WinMain, the atexit list, the thread-safe-statics epoch (WinMain's two
  statics, GetCOMDirector's) and `exit` belong to it, which is what blocks the WinMain candidate.
  Milestone E needs our CRT start (MSVC 14.40 `/MT`), our WinMain, our statics. **Design and first step: "E1" (`startup/process-start.md`)**
  (our start sequencer drives the image's CRT as a library; WinMain's two statics stay in the game's storage with
  their destructors on the image CRT's atexit list; the 800 XC statics are stage 3).
* **Our vtables for the five startup objects** (framework, cGZCOM, root and app directors,
  application): the shape headers of this pass. A shape framework calling `OnStart` on an
  original director is fine (it calls through the interface), so the order of the shape lanes is
  free once the interfaces exist.
* **The application's own policy**: cTSAppFW::Init, PreFrameworkInit, the option store
  (cTSAppCommonImpl), the user-data directories. These are game behaviour, not infrastructure:
  verified by difftest, never `replaced`.
* **Inside the `replaced` scope** (roadmap list; eligible, contracts in `docs/contracts/`): crash
  reporting (WinMain steps 1-3, the reporter at app+0x98, already replaced: 0xc2b206), analytics
  (0xc2df67, replaced), the terminate / purecall / unhandled-exception handlers (0xcac1f0, 0xcac170,
  replaced), Steam glue (SteamInit 0xc2a358, the SteamID query, SteamAPI_RunCallbacks in OnIdle,
  SteamAPI_Shutdown), process setup (IME 0xc2a3a4, the single-instance mutexes and the launcher
  shutdown message in the app constructor), and from 2026-10-17 the window (`cCanvasW32::Init`
  0x155e90, RegisterClassExA / CreateWindowExA), the Direct3D device and device-level input. The
  framework, the COM registry, the directors, the service bands and the app's options are not in
  that scope.

## The boot gate: what our start still needs from the image

Lane 261223zzg (2026-12-23), refreshed 2026-12-25 (`cc66ebd9d` / Snapshot 102, incorporating Fable 5.2's standalone
audits in `local/reviews/2026-12-25-standalone-critical-path-fable52.md`, `2026-12-25-boot-mainmenu-blueprint-fable52.md`,
and `2026-12-25-standalone-hazards-fable52.md`).

`standalone/boot_check.cpp` links our own start with no game image and no stand-ins:
`WinMainBody` -> `RunApp` -> `GZFrameWork_Startup` -> `cTSAppFW` (services, directors, libraries) -> the 41 directors and
the audio director -> every class their factories make -> `cCTGFramework::MainLoop` -> `GZFrameWork_Shutdown`. It and
`boot_window` (below), which links the same start, are the only no-image gates with `"trap": true` in
`tools/noimage_gates.json`: **31 image references** are left (from 1,116 at first), and `tools/noimage_gates.py` fails when
the number rises.

```
tools/py -I tools/noimage_gates.py --program boot_check                      # build it and compare with its entry
tools/py -I tools/noimage.py --gate boot_check --by-function --no-save       # who refers to what
build/Release/boot_check.exe --check                                         # run the stages that work
```

**The number can rise for a good reason.** A factory in `rz/COMDirectorData.cpp` that becomes ours adds its class, and all
the class reaches, to the link. Raise the entry in the commit that wires it, and say so. Two numbers describe the distance
together: the references, and the **283 of 837 class factories that are still the game's** (`554/837` wired since
lane 261224zn), which no reference shows. `tools/noimage_gates.json` holds that number too (`unwired_factories`): a gate run
fails when it rises, and a commit that wires a factory lowers it. `--check` prints them per director; most are TSUI (159 of
256), TSAudio (49 of 57), TSSim (14 of 80), ResMan (10 of 15), SceneGraph (9 of 73), and GZWin (9 of 32).

**A class not built says so.** For an open row a director registers `comdir::UnbuiltFactory(rva)`: in ts2host and difftest
the game's own factory (`src/rz/UnbuiltFactoryHosted.cpp`), in the boot programs one of
`standalone/unbuilt_factories.cpp`, which links in its place. Asked for, that prints
`class not built: <class> (class 0x..., director <D>, factory 0x...)` once and gives no object, so `GetClassObject` answers as
for a class nobody registered; at exit comes the list of all that were asked for. `TS2_UNBUILT=stop` ends the process at the
first (exit code 3). Its table, `unbuilt_factories_table.h`, is generated with the rest by `tools/gen_com_factories.py --write`.

**The unmapped programs** `boot_check_unmapped` and `boot_window_unmapped` are for finding what a start runs into; no gate
counts them. In the ordinary link a use of the image reaches the trap, which ends the process without a word. Here the same
symbols have the addresses of a hosted game (`0xa0000000` + RVA) with nothing mapped there, so the use crashes, and
`standalone/crash_report.cpp` prints `the game's image, which isn't here: executing image RVA 0xcf8960` (or reading, writing).

### What runs today (`--check`, about half a second, headless)

The general allocator; `cCTGFramework` built in place and made global, with a command line; `cGZCOM` started and registered
as a service; all 42 directors, with every class id registered and every factory of ours the one in the table; the six
services `cTSAppFW`'s director makes itself, through `GZCOM()->GetClassObject`; `OnStart` of **24 directors** registering
**32 exact services** (checked by ID and priority); the containers emptied as `GZFrameWork_Shutdown` does; then the exit
handlers. No window is made.

### The 31 remaining references (2026-12-25, after `261224zp` + `261225g`)

| Count | Category | Details |
|---:|---|---|
| 24 | `cGZSndEaRenderer` (deferred) | EA device-layer sound mixer (`0xe7362..0xe78bc`); `-nosound` bypasses audio for initial standalone milestones (`notes/decisions.md` 2026-12-23, 2026-12-25) |
| 3 | In flight (2026-12-25) | `0x99134b` (`cRZHTTPClient` worker, `261224zo`), `0xe8f6c0`/`0xe900c8` (`ParticleCommands`, `261224zt`) |
| 3 | Small non-sound tail | `0x9985f6` (`cRZFTPClient` worker, after `261224zo`), `0x7731f6` (toolbar cheats registrar, after `261225b`), `0x10f5194` (`cTSCASSystem::Init`: 1-line switch to `CachedFrameworkService()`) |
| 1 | `address 0x0` | `GameAddress(rva)` of a variable in `cTSEffectsParser.cpp` (the unported effect command vtables, `261224zt`) |

### `boot_window`: the start itself

`standalone/boot_window.cpp` calls our `WinMainBody` with its window and the game's files, with sound off. It is a real game
start that writes user data, so it first checks where it is and exits with code 2, saying why, unless

* the exe is in `local\game-N\EP9\TSBin` (an instance of `tools/instances.ps1`),
* `-activeUserDataDir:` and `-activeAllUsersDataDir:` are both given, and they and every other `-...Dir:` switch lead, with links
  followed, into a `userdata-N` or `game-N` folder of that `local\`, and not into the player's `Documents\EA Games`,
* `-userDataMode` isn't used (its develop mode ignores the two switches).

`tools/boot_window.ps1 -Instance N [-Stop <state>] [-Unmapped] [-StopUnbuilt]` puts the exe there and starts it, only when no
game runs, and fails when `Documents\EA Games` isn't the same before and after. It counts as running the game
(`docs/orchestrator.md`). The program prints each state of `cTSStartupController` as it comes, read once per framework tick
(`cCTGFramework::sTickObserver`; the controller does at most one state per tick), and with `TS2_BOOT_STOP=<state>` asks the
framework to quit when that state is done. A crash inside `RunApp`, which would end in the game's crash log and exit code 0,
is printed and ends with code 4. **Not run yet** (lane 261225g built it and tested the refusals, `tools/tests/test_boot_window.py`):
the first run is `-Unmapped -Stop OpenWindow`.

### Scenarios without the image

The scenarios of `tools/scenarios/` also run on `boot_window_unmapped`, with nothing of `Sims2EP9.exe` mapped:

```
tools/scenario.ps1 @tour-belladonna -Unmapped -Instance 18 -Quiet -ResetUserData   # one run; -DryRun prints it only
tools/py -I tools/smoke.py --unmapped --scenario tour-belladonna --scenario cas    # a batch: builds, runs, judges
tools/game.ps1 start -Unmapped -Instance 18 -Quiet                                  # by hand; then stop -Instance 18
```

It is a run of the game like any other (`docs/orchestrator.md`). `game.ps1` takes only instances 1 to 99, copies the exe into
the instance for the run and removes it afterwards, sets `TS2_BOOT_CONTROL=1` and `TS2_UNBUILT=stop`, and lists
`Documents\EA Games` before and after: `stop`, and so the scenario, fails when it changed. No deploy, no hooks. `smoke.py`
fails a run on a class not built, a crash (with the image RVA it wanted), any exit code but 0, or a scenario step that failed.

`TS2_BOOT_CONTROL=1` turns on `standalone/boot_control.h`: the host's control commands (`docs/ui-testing.md`) through our own
interfaces, with the host's file names and log lines, so scenarios and tools need no second dialect. What differs:

* **Simulator frames** (`aftersimframes`, `whenstate lot`) are counted by our interpreter's observer
  (`stepobserver::gRunPrimitive`, `src/simantics/StepObserver.h`), set by the first command that needs the count: a framework
  tick in which at least one primitive ran is one, as in the host, which patches the call sites.
* **The window tree** starts at the window manager's main window, not above the focused one, so it needs no focus.
* **A fault in a command** is not caught: it is a crash of our code and ends the run with code 4.
* `coverage` does nothing and says so; `cheat`, `probe`, `draws`, `clocks`, `frameclock`, `devlog` and `simtrace` are the
  host's instruments and log that they are not available. `game.ps1 -Unmapped` refuses their switches.
* `shot:` is a frame capture, and `click:`, `key:` and `type:` go through the control file, because `screenshot.ps1` and
  `click.ps1` only find the host's window.
* `ts2host.log` also holds what the program prints: start-up states, modes, classes not built, the crash report.
* `ts2control.txt` is cleared by `game.ps1` before the start. The program deletes one only when it is older than the process:
  emptying it at start-up once lost commands a scenario had already written (`host/control.cpp`).
* The two single-instance mutexes get the instance's number in their names, as the host does, so instances run side by side.

`tools/common.ps1` doesn't know the exe: `deploy.ps1` and a host start don't see an unmapped run. `smoke.py` does.

### Beyond `boot_check`: standalone milestone ladder (`2026-12-25`)

Cross-checking our 6 reference coverage runs (2026-11-03) shows only **78 KB** of original code left on the live
start → main-menu path under `-nosound` (`99 KB` with audio), and **84 KB** in the neighbourhood (`104 KB` with audio).
Full specs and lane breakdown live in `local/reviews/2026-12-25-boot-mainmenu-blueprint-fable52.md` and
`local/reviews/2026-12-25-standalone-hazards-fable52.md`:

1. **`boot_clean`** (done, lane 261225g): the unmapped programs, the named classes not built, the ratchet on their number, and
   the 37 statics that a start-up routine of the game fills in and our storage left at zero (8 audio keys, 24 UI sound keys and
   constants, 1 camera quaternion, 4 hair-physics bounds). `tools/ownedcheck.py` now finds such a static by itself.
2. **`boot_window`** (built, not run): see above. Then the 14-factory sweep.
3. **`boot_resources`:** Runs through `AwaitAnswer` (`0x4ce93d2d`) and `LoadEffects` — requires **Wave 1** loading screen
   (`cTSWinProcGameLoad` + `cTSWinReiaPlayer`, `261224zv`), the MadCow/DirectShow video players (`cGZMadCowPlayer`,
   `261226zw`, and `cGZVideoDecoderDshow`, `261227m`, retiring the earlier `video-skip` contract), `cTSWinProcMain`, object factories + `cEdithLanguage`'s 289 B startup (15-slot gate allowance until last), and the 14 remaining effect commands.
4. **`boot_mainmenu`:** Neighbourhood chooser drawn on screen (Waves 2–3: `cTSUIActionQueue`, `cTSUICollegeSupport`,
   `cTSTutorialManager`, `cTSUIDialogManager`, thumbnail factories `SimHead`/`CAS`/`Family`, and menu stragglers).
5. **`boot_nhood` & `boot_sound`:** Neighbourhood loaded and drawn (`-nosound`), with audio (`cGZSndEaRenderer` backend
   contract + remaining audio factories) joining in parallel after the menu.

**The start's own texts** (`WinMain.h`, `0x10fda54..0x10fdaf4`) are worded by us in `standalone/owned_statics.cpp`.
`0x10fda54` is the caption of window and message boxes and the application's name (`SetAppName` -> `ModuleName()`, written by
`cTSSaveGameInfo::Fill` and used by `CheckCDDrive` as a `Maxis.ini` section, with no path or registry key; string tables
normally replace the placeholder). `0x10fda74` is a format whose one conversion is **`%s`**: the original prints the
exception's text. Our `cD3DException::GetError()` gives a number there (`WinMain.size.cpp`, `RunFrameworkGuarded`), which would
crash if such an exception were ever thrown; nothing in the game or in our source throws one.
