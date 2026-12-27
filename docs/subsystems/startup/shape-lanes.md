# Startup: what is verified, and the shape lanes (S1, F1-F3, D1-D2, A1-A2c)

Part of the startup notes (`docs/subsystems/startup.md`: what the subsystem is, the list of pages, open questions).
Read when working on the framework, cGZCOM, the directors or cTSAppFW: one heading per handoff item, with what is ours,
what stays the image's and how it is tested.

## What is verified

See `docs/startup-map.md` section 6 for the per-group table. In short: the framework 70/76, cGZCOM
38/38, cRZCmdLine 34/34, cRZString 38/38, the directors 196/197, the application constructor and
its services' constructors all verified, WinMain's helpers 21/23 plus four `replaced`. Not done:
the 16 mapped cTSAppFW / cTSAppCommonImpl functions (Init 3375 B, PreFrameworkInit 1500 B,
AddDynamicLibrariesHere 1680 B, AddApplicationServicesHere 1018 B, the option parser 4414 B, ...),
seven director OnStarts, the cGZFramework base slots 40..48, the faces' forwards and thunks (the
shape makes them the compiler's), WinMain (blocked on the CRT seam), and every class's shape.

### S1 done: rz::cRZUnknownMT and rz::cRZSystemService in the shape (lane EI)

* Bodies in `src/rz/RZSystemServiceBase.size.cpp` (QueryInterface 0x1b9650 in `RZSystemServiceBase.cpp`: the game built
  it for speed), adapters `rz::cRZUnknownMTAdapters` / `rz::cRZSystemServiceAdapters`, table
  `src/hook/tables/RZSystemService.cpp`, status `db/status/RZSystemService.jsonl`, tests `tests/rz_system_service.cpp`
  (Construct, Destructors, RefCount, Slots, Adapters).
* Hooks moved here from cGZAllocatorService (0x1b9584, 0x1b95fe), cRZRefCount (0x1b9517, 0x1b9544, 0x1b912e, 0x1b90ab)
  and QueryInterfaces (0x1b9650), now adapters; new: 0x1b9078 (cRZUnknownMT constructor), 0x1b95bf (the three-argument
  constructor), 0x1b961a (the deleting destructor; db/names had a std::pair name for it by shape).
* The hook-shaped structs stay for our own hook-shaped code: `::cRZSystemService::Construct/Destruct`
  (rz/cGZAllocatorService.h, ~60 services build their base with it, game vtables), `::cRZUnknownMT` (rz/cRZRefCount.h;
  its Release / RemoveRef / DeletingDestructor members are no longer hooked, only tested by tests/rz_refcount.cpp), and
  `qi::SystemServiceQueryInterface` (the services' QueryInterface tail calls). When a service class takes the shape it
  derives from rz::cRZSystemService and stops using them; the last one deletes them.
* A class deriving from rz::cRZSystemService gets QueryInterface / AddRef / Release from it by overriding (forward to
  `rz::cRZSystemService::QueryInterface(riid, out)` for the default case, as the originals' `jmp 0x1b9650`); its +4
  (cRZUnknownMT) face's slots 4 / 5 stay the base's (0x1b9544 / 0x147a30 in every game vtable checked).
* Interface aliases (lane EI): `ComFramework`, `NbrFramework` = cIGZCOM (slot 3 is `GetClassObject`, the callers were
  renamed from `CreateInstance`), `SimServiceHub` = cIGZFrameWork (slot 5 `GetSystemService`, was `GetInterface`).
  cIGZCOM::AddLibrary's fact now takes `cIGZString *` (the generated view could not name `const cIGZString &`).

### F1 done: cGZCOM and cGZCOMLibrary in the shape (lane EN)

* `::cGZCOM : cIGZCOM, rz::cRZThreadSafeObject, rz::cRZSystemService` (0x70 B) and `::cGZCOMLibrary : cIGZCOMLibrary`
  (0x34 B, new interface header `src/gz/cIGZCOMLibrary.h`) in `src/gz/GZCOM.h`; the hook-shaped `gz::cGZCOM` is gone from
  FrameworkShape.h. Bodies in `src/gz/GZCOM.size.cpp`, adapters `cGZCOMAdapters` / `cGZCOMLibraryAdapters`, table
  `src/hook/tables/GZCOM.cpp`, status `db/status/GZCOM.jsonl`, tests `tests/gz_com_*.cpp` (new: `gz_com_guid.cpp`,
  `gz_com_adapters.cpp`).
* New: CreateGuid 0x145325 and CreateGuids 0x1453ab (both byte-match; the quarter-second wait 0x1b9f95 stays an original
  call). The six adjustor-thunk hooks (0x14510c, 0x145b36, 0x145b3e, 0x145c04, 0x145c0c, 0x145c24) were dropped: the game's
  thunks jump into the hooked primaries, ours are the compiler's.
* Creation: the game builds the framework (and cGZCOM at fw+8) before the hooks go in, so in game the live object keeps the
  game's three vtables and is served by the adapters; our vtables are only used by objects we build (the tests, and
  `fw_lifecycle::ConstructBase` / the 0x144e52 hook, which now placement-new our class). The libraries in the set are ours from
  AddLibrary on (the set's nodes are built by our std::set), so in game they carry our vtable, and the game's callers reach them
  through it (EnumerateLibraries hands them out).
* Bisect switch: the GZCOM table (all adapters) together with the fw_lifecycle construct/destruct hooks: with them off, the
  game's own cGZCOM code runs and nothing of ours is reached.

### D1 done: the directors in the shape (lane EO)

* `rz::cRZCOMDllDirector` (base, every slot ours; slot 13 is `_purecall` as in the game's vtable), `rz::cGZCOMDirector`
  (root: id 0x1448f1, slot 17 0x1448f7 `StoreFrameWork`: **no argument**, stores RZFramework() at +0x34 and
  returns whether it is non-null; EC's plan had an argument) and `rz::cCOMDirectorT<N>` for the 41 game directors.
  Bodies: `src/rz/RZCOMDllDirector.cpp` (slots), `RZCOMDllDirector.size.cpp` (constructors, destructor, GetCOMDirector),
  `src/rz/COMDirectors.cpp` (the 15 verified OnStarts, the getters, InitMadCow). Adapters in the shape header; table
  `src/hook/tables/COMDirectors.cpp` (the base / root constructors, base destructor and GetCOMDirector moved here from
  StaticGetters).
* Creation: all 42 statics are built by our getters / GetCOMDirector / InitMadCow with placement new; the base
  constructor 0x1adffa has no other callers than those (now hooked) functions and the audio constructor. The audio
  director (cTSAudioCOMDirector, three faces) stays hook-shaped, deriving from a thin `comdir::COMDirector`.
* Left for D2: seven OnStarts (TSPersist 0x1d3e20, TSSG 0x2454c0, TSSim 0x416370, TSUI 0x5b72e7, TSAppFW 0xc2beec,
  TSCommon 0xcb5110, TSCAS 0xcb54a0) and six hooks-face slots (TSUI 0x5b7722 / 0x5b763c, Sound 0xb224d9 / 0xb2252e,
  HitMan 0xb2a4c3 / 0xb2a568): our vtable slots forward to them through OriginalFunction (listed in the getters'
  `original_calls`); they are not tracked in db/status yet.
* Bisect switch: the getters, GetCOMDirector (0x14491b), the constructors (0x1adffa, 0x144897, the 41 directors') and
  InitMadCow (0x1408d0) together decide whose vtables the directors carry; the slot adapters only matter for game
  vtables, which no director carries once those are on.
* Class factories (lane 261223zy): a row of `src/rz/COMDirectorData.cpp` whose factory is verified and hooked names our
  function (`OURS(cFoo::Create)`), and the director registers that; the others (`nullptr`) register the game's address.
  `tools/gen_com_factories.py --write` fills the rows in and regenerates `src/rz/factories/*.cpp` (each including the
  real class headers, no partial declarations); `--stats` counts them by director. `RunSteps` sits with the 41 directors
  in `COMDirectors.cpp`, not with the base class, so that a program that
  only uses the root director (the image-free ones) doesn't link every class.
  **Consequence for the hooks:** our directors no longer pass through the hook at a wired factory's address. Its call
  count in the log is only what the game's own direct calls make, and `[Hooks] <factory>=0` no longer brings the game's
  class back (nor does `tools/hookbisect.py`): to bisect a class, put `nullptr` in its row.

### A1 (part): ts::cTSAppCommonImpl, the option store, in the shape (lane EP)

* Class `src/ts/cTSAppCommonImpl.{h,cpp}` (moved out of `cTSAppFWShape.h`, which includes it), adapters
  `ts::cTSAppCommonImplAdapters`, table `src/hook/tables/cTSAppCommonImpl.cpp` (13 entries; bisect switch), status
  `db/status/cTSAppCommonImpl.jsonl`, tests `tests/ts_app_common_impl.cpp`.
* **Open question 4 answered.** Both maps are MSVC 14.40 `std::map<uint32_t, OptionValue>` (node 0x20: the key at +0x10,
  not an 8-byte key; the next word is the value's alias), `OptionValue{uint32_t alias; std::list<OptionEntry>}`,
  `OptionEntry{cRZString text; uint32_t mask}` (list node 0x2c). +4 holds the defaults, +0xc the overrides. The
  difftests compare the trees node for node (shape, colours, links) after every AddOption, so the type is settled.
  Library helpers by shape: 0xca9b00 list push_front, 0xca4b10 list copy, 0xca4e60 map operator[], 0xca49a0 the value's
  move assignment, 0xca9990 map erase(key), 0xca4ac0 std::find over entries.
* **Arguments.** AddOption(key, alias, text, toOverrides (low byte), mask): null text erases; an existing key keeps its
  alias; an equal entry (mask, then case-sensitive IsEqual) is not added again; new entries go to the front; the result
  is undefined. Readers (slots 11 / 12, and 4 / 5 which clear the output first): (id, out, a, defaultsOnly, mask): `a`
  is only passed on; the overrides are searched first unless the low byte of defaultsOnly is set. An alias makes the
  aliased option's value (read with entry mask & mask) a prefix. GetOptionList's list is a `std::list<std::string>` on
  the allocator-service allocator.
* **Names corrected.** "ParseOptions" 0xca75c0 finds the install and product directories (registry, ini 'Directories',
  file system; options 0x6bcfce93 and 0x4bcfce5e); "ClearOptions" 0xca6c10 reads the resource-configuration ini
  (sections ResourceFactories, DBSegments, DBSegmentDirectoryFiles). These two and 0xca8710 (base
  SetupUserDataDirectories, overridden by cTSAppFW) are `mapped`: our slots call the originals.
* The only creation site, cTSAppFW's constructor, is still hook-shaped (game vtable 0xe98510), so in game the adapters
  serve that object; our vtable is exercised by the difftests. Our class gives the game's `_purecall` slots 1, 2 and 13
  bodies that call `_purecall`, so it is not abstract (`tests/startup_shape_layout.cpp`).

### F2 done: gz::cGZFramework, the base, in the shape (lane ER)

* `gz::cGZFramework : cIGZFrameWork, cIGZFrameWorkW32` (0x180 B) in `src/gz/FrameworkShape.h`, bodies in
  `src/gz/GZFramework.size.cpp`, adapters `gz::cGZFrameworkAdapters` (one statement each, written out; the two +4-face ones in
  the `__assume` form), table `src/hook/tables/Framework.cpp` (the constructor 0x141d76 and destructor 0x141f5c moved here from
  the GZCOM table). Slots 0..40 and the W32 face are ours; slots 41..46 and 48 (cCTGFramework's overrides in game) call the
  originals through `OriginalFunction` until F3, 47 is empty as in the original.
* New: the deleting destructor 0x142207, StdOut / StdErr / StdIn 0x143887 / 0x1437e7 / 0x143837 (the stream constructors
  cRZNullOStream / cRZNullIStream 0x1b4dbe / 0x1b4da6, ours since lane 261201l), SetCommandLine 0x143660 and
  CommitCommandLine 0x1427a7 (byte match). AbortiveQuit 0x142270 is written and difftested but not hooked (it ends in `exit`, the
  game's CRT; ours would skip the game's atexit list): `cGZFramework::sExit` is the seam the tests redirect.
* The hook-shaped `::cGZFramework` (src/gz/Framework.h) keeps the layout and forwards its non-virtuals to ours, for the
  hook-shaped cCTGFramework code (Framework.size.cpp, FrameworkLifecycle.size.cpp); `fw_lifecycle::ConstructBase` /
  `DestructBase` call our adapters. (Retired by F3, below.)
* Creation: the only caller of 0x141d76 is cCTGFramework's constructor 0xc2ccdb, which WinMain's static runs before the hooks go
  in. In game the live object keeps the game's vtables (0xd9b544 / 0xd9b60c are overwritten by cCTGFramework's anyway) and every
  call reaches us through an adapter; our vtables are only used by objects we build (the tests). The folded one-liners
  (shared_vf_*) are not hooked: the game's shared bodies serve the live object.
* F3 (cCTGFramework) needs: derive `gz::cCTGFramework : gz::cGZFramework, cIGZMessageTarget2`, override 41..46 and 48 (then
  delete the `OriginalFunction` placeholders and their `original_calls` on 0x141d76), turn the hook-shaped `::cGZFramework`
  forwards and `fw_lifecycle` into calls on the class, and keep the creation order (built by WinMain's static before the hooks).
* Bisect switch: the Framework table's base entries (all `gz::cGZFrameworkAdapters` and `CommitCommandLine`); with them off the
  game's own base code runs. The CTG entries in the same table are separate.

### F3 done: gz::cCTGFramework, the live framework, in the shape (lane EX)

* `gz::cCTGFramework : gz::cGZFramework, cIGZMessageTarget2` (0x198 B; vtables 0xe995cc / 0xe99694 / 0xe996b4) in
  `src/gz/FrameworkShape.h`, bodies in `src/gz/Framework.size.cpp`: constructor (the two message ids, then the fifteen
  manual service ids in the original's order), defaulted destructor, the class's own cIGZUnknown entries (forwards to the
  base), OnTick (running services only), the six bands (the +0x18c set initialised but not started; InitHigh's persist
  message, the message server's subscriptions and service), MainLoop (tick flag through slot 17, the application's
  message hook) and DoMessage. Adapters `gz::cCTGFrameworkAdapters` (one statement each; Construct, Destruct and the
  deleting destructor written out) in the Framework table; the constructor and destructors moved there from the GZCOM
  table. `FrameworkLifecycle.*` and the hook-shaped members are gone: `gz/Framework.h` is now layout views only (tests,
  WinMain's code). GZFrameWork_Run / Shutdown / ReleaseFrameworkGlobals and GZFrameWork_Startup call the class's members
  on g_Framework (slots through the object's vtable, as the original).
* The base's slots 41..46 and 48 (0x14307f, 0x1425c7, 0x142f87, 0x143133, 0x142662, 0x142ffb, 0x1435c2) are our own bodies
  now, hooked through `gz::cGZFrameworkAdapters` though never run in game (overridden); the `OriginalFunction` placeholders
  and 0x141d76's `original_calls` are gone. The base framework calls no original code (the stream constructors
  0x1b4dbe / 0x1b4da6 were the last; lane 261201l replaced them).
* Not hooked: 0xc2d995 / 0xc2ceeb / 0xc2d9ad (5-byte jumps to the base's QI / AddRef / Release; hookspec refuses them as
  thunks) and the six adjustor thunks of the +4 and +0x180 faces; verified through our vtables in FW_Basics.
* Creation order unchanged: WinMain's static (0x10fdb50) runs 0xc2ccdb before the hooks go in, so the live object keeps the
  game's vtables and every call reaches us through an adapter. Milestone E: our constructor can build it now, and WinMain's
  candidate (`src/app/WinMainInfra.cpp`, unhooked until E1) does (`::new (storage) gz::cCTGFramework`).
* Tests (`tests/framework.cpp`, `tests/framework_startup.cpp`, `tests/gz_com_framework.cpp`): three routes (adapters on
  original-built objects with trap vtables; base vtable on base objects; cCTGFramework vtable on objects from our
  constructor). FW_BaseBands and FW_MainLoopScripted (a scripted queue through the patched user32 import slots) cover the
  base's slots; FrameworkStartup_Startup runs the bands for real on fake services (on side B through the band adapters or our
  vtable). 34 mutants, all killed.
* Byte matches: matchcheck v7 = v6 = 14/72 (324 B; F2 had 13/65): ER's matches kept, plus GZFrameWork_Run and
  ReleaseFrameworkGlobals (one of them new). The seven new base bodies and the cCTGFramework bodies don't match (EH
  prologue / register allocation). Every adapter that is a `jmp` shows "size 5 vs
  original N": v7's vtable tie keys on the RTTI name, which carries the gz:: namespace.
* Bisect switch: the Framework table's cCTGFramework entries (`gz::cCTGFrameworkAdapters`: OnTick, the bands, MainLoop,
  DoMessage, the constructor and destructors) plus GZFrameWork_Run / Shutdown / ReleaseFrameworkGlobals; the base entries
  (`gz::cGZFrameworkAdapters`) are separate (F2's switch). The seven base band entries never run in game.

### D2 done (partly): the directors' own overrides (lane ET)

* Ours now, in the explicit specialisations of `rz::cCOMDirectorT<N>` (src/rz/COMDirectors.cpp), hooked through
  one-statement adapters (new: the hooks-face adapters PreAppInit / PostAppInit / PreAppShutdown in
  `rz::cCOMDirectorAdapters<N>`): OnStart of TSPersist 0x1d3e20, TSSG 0x2454c0, TSSim 0x416370, TSAppFW 0xc2beec, TSCommon
  0xcb5110, TSCAS 0xcb54a0; StartEngineDirectors 0x14107c (`comdir::StartEngineDirectors`, cdecl, hooked directly); Sound
  PostAppInit 0xb224d9 / PreAppShutdown 0xb2252e; HitMan PreAppInit 0xb2a4c3 / PreAppShutdown 0xb2a568; TSUI PreFrameWorkInit 0x5b7722. Tests:
  `tests/com_directors_start.cpp` (fake world, three routes, exceptions at every call; see its header).
* Original callees left (the services they build; their own lanes): the constructors of the persist system 0x1d8b90
  (0x268 B), the scene-graph system 0x246110 (0x3b8 B, added through its +0xc face), the sim system 0x416810 (0x170 B), the
  realtime debug display 0x9704bb (0x34 B), and the cached sound-service getter 0x9c5b7e, and TSUI's 0x5b7a9c (builds a small game object, 0xdd87d8 vtables, and hands it
  to a service's slot 40).
* Byte matches: none (v7 = v6: 0/12). Seven of the originals are size-built (EH prologue `_EH_prolog`); the bodies sit in
  the speed-built COMDirectors.cpp. Moving them to a .size.cpp is a cheap follow-up but EO saw no gain for this group.
* The 37-byte "GetSystemService into a fresh holder" functions (0x20db8e, 0x20db69, 0x212e8c, 0x22b0b2, 0xb29d53, ...: one
  per id pair, `ref = 0; if (service) service->slot5(id, iid, &ref)`) are one local helper (`QueryService`); they are not
  hooked (many copies, shared by unrelated callers).
* The hooks-face overrides have no EH frame: an exception leaves their holders unreleased. Ours use plain holders
  (ScopedRef, RZAutoRef, AllocatorServiceHolder, released by our replacements) so they do the same.
* Still forwarding (OriginalFunction, listed in the TSUI getter 0x5b6847's `original_calls`): TSUI OnStart 0x5b72e7 (853 B: the
  XBreak option parse with cRZString tokens and _wtoi, cheat tool registrations), TSUI PostAppInit 0x5b763c (an AnyBoolean
  local carrying a game vtable, a std::string on the service allocator, RZMemory::Malloc and a message object sent to the
  message server); cTSAudio DoMessage 0x20e7c7 (2 KB) not started. They need cIGZAny / cRZString / message classes in the
  shape first.
* Test fix: `COMDirectors_Construct_TSAppFW` (and any Construct_ test run first) failed in a fresh image: `IsBuilt` took
  the MadCow static's zero word for "built", so EnsureMadCow never built it and the application director's constructor
  added a director with a null vtable (fault at 0x1ae0f1 in AddDirector). IsBuilt now treats a zero word as not built.
* Bisect switch: the eleven ET entries in src/hook/tables/COMDirectors.cpp only matter for game vtables; since every
  director carries our vtables (D1), the real switch for our bodies is the getters / constructors (D1's switch). To
  isolate ET alone, restore the specialisations' OriginalFunction forwards (git history) or disable the specialisations.

### A1 (rest): gz::cGZApp and two of the directory slots (lane EV)

* `gz::cGZApp` in `src/gz/cGZApp.{h,size.cpp}` (moved out of `cTSAppFWShape.h`, which includes it), adapters
  `gz::cGZAppAdapters`, table `src/hook/tables/cGZApp.cpp` (5 entries: constructor, destructor body, deleting destructor
  0xc59fc7 (new), QueryInterface, AddApplicationService; moved from WinMain / AppCtor / TSApp), status `db/status/cGZApp.jsonl`
  (12 entries incl. the five compiler thunks 0xc59fbf, 0xc5a01e, 0xc5a026, 0xc5a02e, 0xc5a036), tests `tests/gz_app.cpp`
  (ConstructDestruct, Slots: all 34 slots of the three faces, Adapters). AddRef is the folded 0x1cc320 (an override calling
  the base's), Release the folded 0xb359c9 (`return RemoveRef();` through the +4 vtable); the name stays a hook-shaped
  cRZString in an anonymous union. Creation: only cTSAppFW's constructor 0xc26147 calls 0xc59f5a, and the three vtables are
  stored only by 0xc59f5a / 0xc59f91, so until A2 the live application keeps the game's vtables and the adapters serve it.
  The hook-shaped `appctor::DestructGZApp` and `tsapp::GZApp*` stay (cTSAppFW's hook-shaped
  code calls them directly); they go with A2.
* **cITSAppCommon slots 13-16 return bool** (al): 0xc2a7bb (InitOptions) tail-calls slot 14; 0xca75c0, 0xca8710 and 0xca6c10
  end in `mov al, 1` (0xca8710 `xor al, al` when slot 13 fails). Renamed: slot 14 `FindProductDirectories`, slot 16
  `ReadResourceConfiguration` (cITSAppFW.h, cTSAppFWShape.h's two declarations follow).
* Ported, `src/ts/cTSAppCommonImplDirs.cpp`, tests `tests/ts_app_common_impl_dirs.cpp`: **0xca8710** SetupUserDataDirectories
  (the base; reached in game: cTSAppFW's 0xc2a7de calls it directly before its own options) and **0xca6c10**
  ReadResourceConfiguration with its three section callbacks 0xca74b0 / 0xca7020 / 0xca7130 (hooked; only 0xca6c10 uses them).
  The tests read nothing real: g_Framework is a fake (command line switches, the registry service), the registry reader
  0xcb4690, `cRZFile::PathExists` (0x1c1242 and ours) and the ini's ProcessSection 0x9c5ef2 are redirected to fakes on both
  sides, the forwarders' cached cITSAppCommon (0x10cc040) is the side's own object, filled with synthesised paths.
  Left as original calls: 0xcb4690 (registry reader), 0x1c2732 (MakePath), 0xb39360 (product mask, `mov eax, 0x20000`),
  0x9c5df3 / 0x9c5ef2 (cRZIniFile constructor and ProcessSection).
* **Ported (lane FC): 0xca75c0** FindProductDirectories (4.4 KB, slot 14) and its flag test **0xca6910** (`HasFlags`,
  the word at +0x14, now `mFlags`; bit 0 = development layout), both hooked through adapters, in
  `src/ts/cTSAppCommonImplDirs.cpp`. What it does: the file-system service's application directory (0x9c59d9 = the cached
  cIGZFileSystem face 0x10f51c4; slot 4), '/'-normalised -> option 0x6bcfce93. Development layout: '../TSData' made absolute
  if DirectoryExists, else switch 'ep0dir' + 'TSData'; masks 1 and 0x20000. Installed layout: 0xcb4690('Sims2.exe') writes
  the products' registry key ('Software\Electronic Arts\The Sims 2 Ultimate Collection 25\') and the base game's directory
  (the executable's, three levels up + product name; it reads no registry itself, only GetModuleFileNameA); 0xcb4bb0 reads
  the installed products' directories from the registry (malloc'ed array, freed by the caller). The 'ep' switch lists the
  enabled products (',' tokens through atoi 0x830972, 1..31; db/ calls it `_wtoi`, whose wrapper is byte-identical, but
  its parser 0x82fdbf reads chars, so it is atoi: the difftest settles it); product 0
  always, all without the switch. Per product n the switch **and** ini key is `ep<n>dir` (format 'ep%ddir'): switch, else
  the 'Directories' section of the ini at option 0x6c253729, else the base directory (n 0) / the product list entry n-1 /
  for n 17 (this executable's product, mask 0x20000) the executable's directory cut at its last '/out/' or its absolute
  '../'. Non-empty: + 'TSData' -> option 0x4bcfce5e, mask 1 << n, if PathExists; n 17 also 'TSDataNonShip' (mask
  0x20000) and the directory always goes to the file system's SetDataDirectory (slot 19).
  Test `CommonImplDirs_FindProductDirectories` fakes on both sides: the file-system face, 0xcb4690, 0xcb4bb0, PathExists,
  DirectoryExists, AbsolutePathString, the cTSIniFile constructor / GetString / destructor (original 0xcb2a20 / 0xcb2e90 /
  0xcb2cc0 and ours), the command line; the product list's frees are logged through the game's free 0x831a54 and our
  CRT's `free`. Left as original calls: 0xcb4690, 0xcb4bb0 (registry, GetModuleFileNameA, _access), 0x9c59d9.
* Bisect switch: the cGZApp table (all adapters; with it off the game's own cGZApp code runs) and, for the directory
  slots, the five EV entries and the two FC entries at the end of the cTSAppCommonImpl table. A wrong directory shows at startup as missing
  packages, a missing Logs / Downloads folder or the resource ini not found.

### D2 rest: audio DoMessage, TSUI OnStart and PostAppInit (lane FB)

* Every director slot is now ours (D2 done): cTSAudioCOMDirector::DoMessage 0x20e7c7 is
  `comdir::AudioMessageTarget::DoMessage` (the audio director is still hook-shaped: hooked straight to the member, no
  adapter); TSUI OnStart 0x5b72e7 and PostAppInit 0x5b763c are bodies of the `rz::cCOMDirectorT<kDir_TSUI>`
  specialisation behind the existing adapters. Tests: `tests/com_directors_msg.cpp` (DoMessage, its own fake world) and
  two cases in `tests/com_directors_start.cpp` (ET's world, extended: an options object, a real message object with the
  image's vtable slots recorded, the class map's keys compared).
* DoMessage: 0xca creates nine services into the director's references (+0x68..+0x8c), registers two cheats
  (cTSAudioEventCheat / cTSAudioEventHandlerCheat, our classes since lane 261224zc: `docs/subsystems/audio.md`) and hands reference 9 to the sound service; 0xcb shuts the references down;
  0xeded3807 runs 0x20f60e and 0x20f028 (ours too).
* TSUI OnStart: no cheat registration there; it erases five tool classes from its own class map (+0x44) when the
  dispatchers 0x5b68ba / 0x5b69c2 say so (find then erase, end() not tested: kept, ORIGINAL-BUG). 0x830972 is `atoi`
  (named `_wtoi`; it parses bytes). The 37-byte 0x5b7b88 is inlined as a local helper (not hooked); its third argument,
  a service name, is unused.
* Original callees left then: 0xb39640 (cheat registration), 0x9c5b7e, 0x9c5a89 (cached sound service / message server), and TSUI's eight dispatchers 0x5b696a,
  0x5b6a72, 0x5b68ba, 0x5b69c2, 0x5b6aca, 0x5b6912, 0x5b6b22, 0x5b6a1a (each calls a hook pointer at 0x103c364 or a default).

### A2a done: ts::cTSAppFW, the application, in the shape (lane FG)

* `ts::cTSAppFW : gz::cGZApp, cITSAppFW, cTSAppCommonImpl, cIGZMessageTarget2` in `src/ts/cTSAppFW.{h,size.cpp}`
  (`cTSAppFWShape.h` now only includes the three class headers), adapters `ts::cTSAppFWAdapters`, table
  `src/hook/tables/cTSAppFW.cpp` (9 entries: constructor 0xc26147, destructor body 0xc266b9, deleting destructor 0xc267d9,
  QueryInterface 0xc297fa, InitOptions 0xc2a7bb, AddCOMDirectorsHere 0xc26bf5, and new: AddApplicationServicesHere 0xc267fb,
  PreTranslateMessage 0xc296b4, DoMessage 0xc27605), status `db/status/cTSAppFW.jsonl` (36 entries: AppCtor's five,
  every TSApp entry, AppCOMDirectors' 0xc26bf5; `TSApp.jsonl` is gone). The hook-shaped `appctor::cTSAppFW`, `src/app/TSApp.*`,
  `appcom::AppFace` and their tests are removed; `src/app/AppCtor.*` keeps only the container teardown helpers 0x1d8450,
  0x1d5e50, 0xca49f0. The reporter (+0x98) and the string at +0x244 stay hook-shaped members in anonymous unions.
* The compiler's thunks replace the game's (recorded as DK / DW / DZ did: verified, not hooked, test named): QueryInterface
  0xc29852..0xc29872, AddRef 0xc274bb..0xc274db, Release 0xc29897..0xc298b7, the deleting destructor's 0xc26780 (+4 slot 3)
  and 0xc26788 (+0x44 slot 10). AddRef / Release are cGZApp's (0xc274b6 / 0xc29892 are 5-byte jumps, 0xb359c9 is folded).
* **Creation site**: only WinMain 0xc2b87c (the game's, not hooked) builds the application, in its function-local static at
  0x10fdcf0, through 0xc26147; the six vtables are referenced only by 0xc26147 and 0xc266b9 (atexit 0xd988f0 destroys the
  static). **The host installs the hooks before the image's entry point** (`host/main.cpp`; the last in-game log shows
  `cTSAppFW_Construct=1` and `cCTGFramework_Construct=1`), so WinMain's call reaches our adapter and **the live application
  is our class with our vtables** from this lane on (the hook-shaped constructor stored the game's): the own-vtable route
  of the tests is the in-game route, the adapters serve direct calls to the RVAs. (The F2 / F3 notes above, "built before
  the hooks go in", are contradicted by the same log for the framework: its live object carries our vtables too.)
  `src/app/WinMainInfra.cpp`'s candidate (unhooked until E1) placement-news `ts::cTSAppFW` into the static's storage and
  destroys it with our destructor.
* **Tests** (`tests/app_ctor.cpp`, all on both routes: own vtable, i.e. each side's object built by its own constructor and
  called through its own vtables; adapter, i.e. game-built objects on both sides, the adapter's own slot trapped in a copy
  of the game's vtable): AppCtor_Construct (the six face words compared as codes, the only words normalised),
  AppCtor_Destruct / _DeletingDestructor / the two thunks, cTSAppFW_Slots (QueryInterface / AddRef / Release from every face,
  SetAppName, InitOptions, GetWord70 and the six forwards), cTSAppFW_PreTranslateMessage, cTSAppFW_DoMessage (the
  string-table case with the resource-manager fake of `tests/ts_string_fake.h`), cTSAppFW_AddApplicationServicesHere (the
  12 constructors, both helpers and the options reader redirected at the original RVA and at ours; failing allocations).
  Filesystem and registry: nothing real is reached (imports and helpers are fakes on both sides; the crash reporter is only
  constructed / destroyed, never driven: `replaced` scope).
* **Left for A2b** (our members forward through OriginalFunction; not hooked, which would turn the forward into a loop;
  listed on 0xc26147's original_calls; cTSAppFW_Slots checks each gets the face and arguments the game's vtable gives):
  Init 0xc27c3e (3.4 KB: control%d.dat, the registry, many services, the reporter), PreFrameworkInit 0xc290d8 (1.5 KB:
  config, locale, file-system roots), SetupUserDataDirectories 0xc2a7de (2.2 KB; calls the base 0xca8710 directly, then
  string / map code), Shutdown 0xc2a1e3 (a scoped reporter 0x1baa57 / 0x1bbf19 / 0x1bab4e, a 0x2c-byte message, framework
  slot 10, the key map at +0x64 via 0x1c081e, the object at +0x60 via 0xcb28b0 / 0xcb0ad0, 0xc28b7d), OnTick 0xc28fcc
  (+0x6c skip byte, 0x1cbaf3, Sleep, the cached singletons 0x20dde0 / 0x20df9a / 0x20de51 / 0x211da3, 0x18ae10), and
  **AddDynamicLibrariesHere 0xc26c30** (1.7 KB; not ported here: seven unverified methods of a local list class 0xcb3640,
  0xcb3e10, 0xcb3870, 0xcb3740, 0xcb3b70, 0xcb3a80, 0xcb36f0, plus cRZVersion, 0x1bdb55, 0x140fd0 / 0x140fe0). The new
  bodies' own original calls: DoMessage 0xc2a3d6 (state query apply), 0xcb28b0 (object at +0x60), 0xc28de0 (fatal message),
  0xc28e32 (crash data; reporter side), 0xc27961 (text expansion); PreTranslateMessage 0x9c5a89 (message server getter).
* Byte matches (9 hooked entries): v8, v7 and v6 each 1/9, InitOptions 0xc2a7bb (35 B; its adapter uses `__assume` + a
  reference cast; the one-statement form matched only through v8's tie). Before the lane the group's one match was the same
  function in hook-shaped form. Mutants: 60, 56 killed, 4 equivalent (notes/feedback/FG.md).
* **Bisect switch**: the cTSAppFW table. With it off, the game's constructor builds the object with the game's vtables and
  the game's slots run (the bases still reach the cGZApp / cTSAppCommonImpl adapters). With it on, every slot the game calls
  on the application runs through our vtables: our members, the compiler's thunks, and the A2b forwards (game bodies on our
  object). New bodies: AddApplicationServicesHere (startup: a missing or misregistered service shows at once),
  PreTranslateMessage (every window message; the launcher's shutdown request) and DoMessage (the application's messages:
  string tables on language load, 0xce, the crash-report messages). Risk: game code that takes the application's RTTI
  (`dynamic_cast` / `typeid` on it) would see our type names (`ts::cTSAppFW`); none was found in this lane, not searched
  exhaustively.

### A2b done (part): four of cTSAppFW's six forwards have bodies (lane FM)

* **Bodies, verified by difftest** (4343 B, all four hooked through new cTSAppFWAdapters entries; in game the live
  application runs them through our own vtables): OnTick 0xc28fcc (268 B), Shutdown 0xc2a1e3 (373 B), PreFrameworkInit
  0xc290d8 (1500 B), SetupUserDataDirectories 0xc2a7de (2202 B). What each does is in its status entry; the main facts:
  * OnTick: +0x6c is a skip-one-tick flag; the sleep is the settings service's (0x1cbaf3 getter) `onTickSleepTime`; the
    state machine 0x20dde0 slot 5 == 0xbea28c2 steps 0x20df9a; then 0x20de51 slot 36 -> slot 10, 0x211da3 slot 17, and the
    view service (0x18ae10 getter) slot 25 unless its slot 31 has bit 8.
  * Shutdown: 0x1baa57 / 0x1bbf19 / 0x1bab4e are a psapi memory snapshot (vtable 0xda31e0, 0x18 bytes), not a reporter; the
    0x2c-byte object is a cRZMessage2Standard with id 0xb466ab3 sent to the server from 0x9c5a89; the configuration at +0x60
    is saved by 0xcb28b0 **without a null test** (it faults on null: Shutdown without PreFrameworkInit crashes), then
    destroyed and freed. The EsperSession switch runs the esper service (0xc260e1 getter) slot 4 and 0xc28b7d(this, 0, 1, 1).
  * PreFrameworkInit: the package directories option 0xcc9f6e91 is walked last to first; eCAS.package / uitext.package are
    opened and kept in the +0x78 list; the reporter gets the Logs directory and the +0x5c face as listener; 0xc28b7d gets
    `noExceptionUpload`'s raw al (not a bool); Locale = "Locale/<language service slot 15>/" under the resources; the IME
    services 0x2ac4516b / 0x2ac4516d are added unless IME is "off" / "disabled" (any case); the 0xf0-byte configuration
    object is built and loaded without null tests; the message ids at +0x64 are registered with the +0x5c face (0x1c0458).
  * SetupUserDataDirectories: **+0x70 (cITSAppFW slot 4, GetWord70) is the develop-mode flag**: 1 for
    `userDataMode=develop` (case-insensitive), else 0. Install mode registers the 12 user-data folders under "UserData/"
    and roots the user data at `<Documents>/EA Games/<product>/` (product "The Sims 2", or the registry's DisplayName via
    0xc27a16), unless `activeUserDataDir` (made absolute, '/') differs from the UserData option; `templatedev` / `nhdev`
    redirect the neighbourhoods; `activeAllUsersDataDir` or `<all users>/EA Games/<product>/`. Develop mode keeps the
    user data under the resources ("UserData/", "AllUsersData/"), falling back to the Documents / all-users roots when
    those directories do not exist.
* Tests: tests/app_lifecycle.cpp (OnTick, Shutdown) and tests/app_dirs.cpp (PreFrameworkInit, SetupUserDataDirectories),
  300 runs on each route (own vtable and adapter); the shared fixture moved from tests/app_ctor.cpp to tests/app_fixture.h.
  Callees are recording fakes on both sides (and our own versions redirected where the body calls ours); compared: al, the
  log, the whole object with heap words masked. Mutants in notes/feedback/FM.md.
* **Still forwarded** after FM (both have bodies since A2c, below; OriginalFunction from our members, not hooked): Init 0xc27c3e (3375 B: control%d.dat, registry
  reads and writes, the disk-space check, string-table messages, the fatal-message dialog 0xc2dbf1 / 0xc2da5a, a message
  box, the property set) and AddDynamicLibrariesHere 0xc26c30 (1680 B: debug DLL names "GZLogMFCWinD.dll" ...
  "TSAutomation.dll" through the local list class 0xcb3640 / 0xcb3e10 / 0xcb3870 / 0xcb3740 / 0xcb3b70 / 0xcb3a80 /
  0xcb36f0 and 0x1bdb55, the bench / metrics / perfTrackExecution switches, cRZVersion and 0x140fd0 / 0x140fe0). Both are
  next for this group; AddDynamicLibrariesHere first wants the list class mapped.
* Original calls the new bodies keep: 0x20df9a, 0x211da3 (OnTick); 0x1bbf19, 0x9c5a89, 0xcb28b0, 0xcb0ad0, 0xc28b7d
  (Shutdown); 0xc28b7d, 0xcb0890, 0xcb0f40, 0xcb18a0, 0xcb1790 (PreFrameworkInit); 0xc27a16, 0x1c50d6, 0x1c5031
  (SetupUserDataDirectories). 0xc28b7d starts ExceptionUploader.exe (crash-reporting scope) and stays faked in tests.
* **In game**: the four hooks are new; the bodies run at every start (PreFrameworkInit, SetupUserDataDirectories from
  AddApplicationServicesHere), every frame (OnTick) and at exit (Shutdown). A smoke run that reaches a loaded lot and quits
  cleanly covers all four; a wrong user-data root shows as missing neighbourhoods or a new empty Documents tree.

### A2c done: the last two forwards have bodies (lane FW)

* **Bodies, verified by difftest** (5055 B, both hooked through new cTSAppFWAdapters entries): AddDynamicLibrariesHere
  0xc26c30 (1680 B) and Init 0xc27c3e (3375 B). cTSAppFW has no forwarded slot left; the constructor's original_calls
  are empty. What each does is in its status entry; the main facts:
  * AddDynamicLibrariesHere: the local list (0x1c bytes) is a struct in our file with its seven members as original calls
    (0xcb3640 constructor, 0xcb3e10 version requirement, 0xcb3870 read the configuration, 0xcb3740 add, 0xcb3b70 load all,
    0xcb3a80 report, 0xcb36f0 destructor). 0x140fd0 is the text "monolithic"; 0x140fe0 is a bare `ret` (not called). The
    al is the list destructor's (the caller ignores it).
  * Init: 0xcb4690 fills the product key ("Software\Electronic Arts\The Sims 2 Ultimate Collection 25\") and the install
    directory and ignores its first argument; 0xcb4cc0 (a newer product) answers 0 for EP9, so the DisplayName / 0xb5/9 branch
    is dead in practice; 0xc2896d is an elevation check whose result is unused; 0xc2dbf1 is the yes/no box (the disk-space
    question below 2,000,000,000 free bytes), 0xc2da5a the fatal box (winmain::ShowFatalMessage, ours). The second half
    (our private StartUp) registers the .Sims2Skin file type in HKEY_CLASSES_ROOT on every start where the install
    directory is known (writes: the user's machine, as the original), adds the application to the tick, takes the +0x80
    delegate (service 0x9b3798f7), posts the start message (installUserData / load / default) and hands a string property
    set to the configuration (0xcb1780) and to the globals' target (slot 21, its slot 17).
* Tests: tests/app_dlls.cpp and tests/app_init.cpp, both routes; every import and every callee with effects outside the
  process is a fake on both sides (the fatal box and the question are never shown). Mutants in notes/feedback/FW.md.
* Original calls kept: the list's seven members (AddDynamicLibrariesHere); 0xcb4cc0, 0xcb4690, 0xc2896d, 0x1c48da,
  0x1c49eb, 0xb417c0, 0xc2dbf1, 0x9c5a89, 0x1c9e49, 0xcb1780 (Init).
* **In game**: both run once at every start (AddDynamicLibrariesHere from FrameworkStartup, Init as the application's
  system-service Init). A start that reaches the main menu covers both; a regression in Init shows as the fatal box
  (wrong control-file path or user-data check) or as no neighbourhood loading (wrong start message). Bisect switch: the
  hook table entries cTSAppFW_Init and cTSAppFW_AddDynamicLibrariesHere.
