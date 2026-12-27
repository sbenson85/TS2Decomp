# Startup: the classes, their creation order and the services

Part of the startup notes (`docs/subsystems/startup.md`: what the subsystem is, the list of pages, open questions).
Read when working on one of these classes, or to see who builds what and when.

## The classes

All of them are real C++ classes in the original (RTTI). The standalone-shape headers (declarations
and layouts only, checked by `tests/startup_shape_layout.cpp`) are new in this pass; the hook-shaped
ones are what the verified functions use today.

| Class | Size | Faces (offset: interface, game vtable, slots) | Ctor / dtor | Shape header | Hook-shaped header |
|---|---|---|---|---|---|
| `cRZUnknownMT` | 8 | +0 own (0xda2fec, 6) | 0x1b9078 / deleting 0x1b912e | `rz/RZSystemServiceBase.h` (rz::) | - |
| `cRZSystemService` | 0x1c | +0 cIGZSystemService (0xda3058, 13), +4 cRZUnknownMT (0xda3090, 6) | 0x1b9584 (id, prio), 0x1b95bf (id, prio, tickPrio) / 0x1b95fe, deleting 0x1b961a | `rz/RZSystemServiceBase.h` (rz::) | `rz/cGZAllocatorService.h` |
| `cGZCOM` | 0x70 | +0 cIGZCOM (0xd9b84c, 14), +4 cRZSystemService (0xd9b888, 13; cRZUnknownMT 0xd9b8c0 at +8), cRZThreadSafeObject +0x20 (no vtable) | 0x144e52 / 0x145075, deleting 0x145114 | `gz/FrameworkShape.h` (gz::) | `gz/GZCOM.h` |
| `cGZFramework` | 0x180 | +0 cIGZFrameWork (0xd9b544, 40 + own 9), +4 cIGZFrameWorkW32 (0xd9b60c, 7) | 0x141d76 / 0x141f5c, deleting 0x142207 | `gz/FrameworkShape.h` | `gz/Framework.h` |
| `cCTGFramework` | 0x198 | the above (0xe995cc, 0xe99694) + cIGZMessageTarget2 +0x180 (0xe996b4, 4) | 0xc2ccdb / 0xc2ce90, deleting 0xc2cec9 | `gz/FrameworkShape.h` | `gz/Framework.h` |
| `cRZCOMDllDirector` | 0x64 | +0 cIGZCOMDirector (0xda265c, 16 + deleting dtor), +4 cIGZFrameWorkHooks (0xda26a4, 11) | 0x1adffa / 0x1ae048, deleting 0x1448ca | `rz/RZCOMDllDirectorShape.h` (rz::) | `rz/StaticGetters.h`, `rz/COMDirectors.h` |
| `cGZCOMDirector` (root) | 0x64 | as the base (0xd9b754, 18; 0xd9b7a0) | 0x144897 | same | `rz/StaticGetters.h` |
| `cGZApp` | 0x40 | cRZSystemService +0 (0xe9d118, 0xe9d150), cIGZApp +0x1c (0xe9d16c, 15) | 0xc59f5a / 0xc59f91, deleting 0xc59fbf | `ts/cTSAppFWShape.h` (gz::) | `app/AppBase.h` (adapters only) |
| `cTSAppCommonImpl` | 0x18 | cITSAppCommon +0 (0xeb5468, 18; slots 1, 2, 13 pure) | 0xca4cb0 / 0xca4de0, deleting 0xca4f50 | `ts/cTSAppFWShape.h` (ts::) | `app/AppBase.h` (adapters only) |
| `cTSAppFW` | 0x268 | cGZApp +0 (0xe98464, 0xe9849c, 0xe984b8), cITSAppFW +0x40 (0xe984f8, 5), cTSAppCommonImpl +0x44 (0xe98510), cIGZMessageTarget2 +0x5c (0xe9855c) | 0xc26147 / 0xc266b9, deleting 0xc267d9 | `ts/cTSAppFWShape.h` (ts::) | `app/AppCtor.h` |

Interfaces (new shared headers, global names as their RTTI): `gz/cIGZSystemService.h`,
`gz/cIGZFrameWork.h` (cIGZFrameWork, cIGZFrameWorkW32, cIGZUnknownEnumerator),
`gz/cIGZFrameWorkHooks.h`, `gz/cIGZMessageTarget2.h`, `gz/cIGZApp.h`, `gz/cIGZCOM.h`,
`gz/cIGZCOMDirector.h`, `ts/cITSAppFW.h` (cITSAppFW, cITSAppCommon); cIGZCmdLine is in
`rz/cRZCmdLine.h`, cIGZString in `gz/cIGZString.h`. The slot facts are in the Ghidra program and
`db/methods/{Framework,GZCOM,cRZSystemService,cRZCOMDllDirector,cTSAppFW}.jsonl`.

Shape notes (for the implementation lanes):

* MSVC puts bases without a vfptr after those with one: cGZCOM's cRZThreadSafeObject lands at +0x20
  although it is declared second. The static_asserts check it.
* One override covers every face that declares the slot, which is what the original's vtables show:
  cGZCOM's SetServiceRunning fills cIGZCOM slot 11 and cIGZSystemService slot 7 (thunk 0x145c24);
  cTSAppFW's destructor fills cRZUnknownMT slot 3 (thunk 0xc26780) and cITSAppCommon slot 10 (thunk
  0xc26788).
* cITSAppCommon's virtual destructor sits at slot 10, in the middle of the interface: it is declared
  in place.
* cGZFramework's slots 40..48 are its own virtuals (destructor, the six band loops, an empty slot 47,
  MainLoop). cCTGFramework overrides all but 47.
* The class shapes hold still-hook-shaped members (cRZCriticalSection, cRZCmdLine, cRZString,
  cRZRandom, the exception reporter): their constructors install the game's vtables. They keep the
  layout right, but each must be taken to the shape before the build can run without the image
  (handoff S0).
* cGZApp's slots 11 and 12 are 0x140fe0, a bare `ret` (al undefined). cTSAppFW overrides both, so the
  value is never read.

## Creation order

1. Static initialisers before WinMain: the cGZMadCowCOMDirector static (0x1408d0) and ~800 others.
2. WinMain 0xc2b87c: crash reporter, Steam init, analytics, handlers (all `replaced` or
   replaceable), the cRZCmdLine on its stack, then two function-local statics: the **framework**
   (cCTGFramework at 0x10fdb50, ctor 0xc2ccdb -> cGZFramework 0x141d76 -> the embedded **cGZCOM**
   0x144e52 and cRZCmdLine) and the **application** (cTSAppFW at 0x10fdcf0, ctor 0xc26147 -> cGZApp
   0xc59f5a -> cRZSystemService 0x1b9584, cTSAppCommonImpl 0xca4cb0, the exception reporter
   0x1ba914). Each registers its destructor with atexit (0xd988fa, 0xd988f0).
3. RunApp 0xc2d23b -> RunFramework 0xc2d0a8: g_Framework (0x10c9378/0x10c937c), g_App (0x10c9380,
   the cIGZApp face), g_AppForMsgHook (0x10fdfe8).
4. GZFrameWork_Startup 0x144514, state 0: the command line, `cGZCOM::RealInit` (which builds the
   **root director** on first use: GetCOMDirector 0x14491b, ctor 0x144897) and registers cGZCOM as
   the first service; then the app's AddApplicationServicesHere (12 services), AddCOMDirectorsHere
   (the app director cTSAppFWCOMDirector and its 40-odd sub-directors, then their OnStarts, which
   create most engine services), AddDynamicLibrariesHere. Then PreFrameworkInit, the hooks, and the
   three init bands.

## The services

Registration is `cIGZFrameWork::AddSystemService` (slot 3, 0x14234f): the service goes into the
priority multimap (+0x84, key = GetServicePriority) and the id hash map (+0x8c). Init and shutdown
run in three bands (cCTGFramework slots 41..46): high (priority > -2,000,000; Init in descending
priority), the app band ([-2,999,999, -2,000,000]: only cTSAppFW), low (< -2,999,999: the CAS
catalogs and UI script). Shutdown runs the bands in reverse, ascending within each. Lookup is slot 5
`GetSystemService(id, iid, out)`. Who registers what: `docs/startup-map.md` 4.4 (directors' OnStart)
and 4.5 (the application's twelve, with the table of ids and priorities).

### Milestone I: the services still of the image's class (lane PU sizing, 2026-10-29)

At the main menu 55 of 66 services were ours before lane PU (56 expected after it, 58 after lane PW, 59 after lane PZ) (`tools/services.py <dump> --todo`). The small standalone ones among the 11 left,
sized by `tools/classinfo.py <rtti> --todo` (open bytes: functions of the class not yet ours; "slots": the class's distinct
vtable functions). Every one still carries the game's vtables, so the creator must build our class before any slot counts.

| Class (service id) | Open | Slot functions | Still original, besides its own code | Order |
|---|---|---|---|---|
| cGZPropertyManagerT<string traits> (0x0ac1887e) | 1,074 B | 40 (19 already verified: the cGZPropertySetString slots it inherits, cRZSystemService's) | nothing: its constructor (AppInit, hook-shaped) and cGZPropertySetString / cRZSystemService / cRZMessage2Standard are ours; two cGZPropertySetString helpers (SetDefault 0x1bf595 / 0x1bf539) only it calls | done (lane PU): src/gz/cGZPropertyManager.h, 20 entries verified in db/status/cGZPropertyManager.jsonl, the constructor hook 0xc26045 builds our class |
| cRZNetSSLManager (0x2c805c54) | 1,590 B | 36 | OpenSSL 0.9.7d (third party: SSL_CTX_free, RAND_seed, SSL_SESSION_free; called through OriginalFunction), `_time64`; constructor ours but hook-shaped (AppInit) | done (lane PW): src/rz/cRZNetSSLManager.h, 32 entries verified in db/status/cRZNetSSLManager.jsonl, the constructor hook 0xc644aa builds our class; OpenSSL, its callbacks and the SSL socket are ours since lane 261224f |
| nGZLog::cService (0x09b69c4e) | 23 B | 49 (47 verified) | only the two `shared_vf_*` slots 0x14a260 [8], 0x470710 [26]; the class is hook-shaped (three faces 0xeb4620 / 0xeb4658 / 0xeb4674 at +0x1c), so the retrofit is the whole class's shape, not new behaviour | done (lane PW): class nGZLog::cService (rz::cRZSystemService + cIService, src/rz/nGZLog.h) with our vtables on all three faces, built by cServiceAdapters::Construct (hook 0xc9c309, and cTSAppFW::AddApplicationServicesHere); the two folded slots are our overrides, never hooked; the Service* bodies keep their hooks and the faces forward to them |
| cRZNetManager (0x654383c9) | 2,689 B | 42 | registry (RegOpenKeyExA / RegQueryValueExA / RegSetValueExA), GlobalAlloc, the winsock thunks 0xd1800d / 0xd18013 / 0xd18019, strncpy, `_time64`; built by cTSAppFW's NewObject (hook-shaped Construct) | done (lane PZ): src/rz/cRZNetManager.h, 31 entries verified in db/status/cRZNetManager.jsonl (the 0xc65a40 clear, the shared 0x530460 GetDialTarget included), the constructor hook 0xc65932 builds our class through cRZNetManagerAdapters::Construct; the sockets are ours since lane 261224f. Untested because the original faults there: a null dial-params / hang-up function in Dial, a null projection function in Disconnect, a failed reallocation in EnumEntries, the RAS callback's null global |
| cTSCheatSystem | 1,441 B | 85 (67 open) | nGZCommandParser::cBaseParser, rz::cRZSystemService and cITSCheatSystem, virtual bases (six faces) | done (lane 261224g): `src/ts/cTSCheatSystem.{h,cpp}`, a real C++ class with the compiler's tables; the factory 0xcbe1c0 and the constructor 0xcbdfd0 hooked, the rest in effect through them (`db/status/cTSCheatSystem.jsonl`) |
| cTSWinCheatConsole | 3,907 B | 63 | a UI window (cGZWinGen-family bases) | done (lane 261219an): `src/app/cTSWinCheatConsole.{h,cpp}`, real polymorphic C++ class across all 6 faces (`+0 cITSWinCheatConsole`, `+4 cIGZWinProc`, `+8 cIGZMessageTarget2`, `+12 cRZTextOStream`, `+28 rz::cRZSystemService`, `+32 cRZUnknownMT`), 0 `shape.py` findings, 0 `slotaudit` gaps, 0 `original_calls`; 42 new entries (console slots, helpers, 4 console cheat commands, factory `0xcaaaf0`, `AcquireCheatSystem` `0x1d0979`, `WriteLineGZString` `0x1c4323`) verified in `db/status/AppDebugger.jsonl`; constructor hook `0xca9bf0` (`cTSWinCheatConsoleAdapters::Construct`), factory hook `0xcaaaf0` (`cTSWinCheatConsole::Create`), and `SetupLogging` build our class |
| cTSWebService (0x8bfc2f67) | 8,218 B | 53 | HTTP work, the nested cCheckIfFilesExistOnServerList; faces +0, +4, cIGZMessageTarget2 +0x1c, cITSWebService +0x20 (31 slots) | done (lane 261223zc): `framework-gz.md` |
| cGZWinDragAndDropManager (0x0c0874c6) | 14,489 B | 201 | the window base class (most of its 201 functions) | 8 |

Also of the image's class at the main menu, on other campaigns: nGZSceneDBAnim::cSceneDBAnimSystem (5,258 B), cHitMan
(4,763 B), nTSSG::cTSSGSystem (110 B).
