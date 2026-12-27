# Neighbourhood: the neighbourhood view and its decorations (subsystem notes)

Working notes for lanes in the `neighbourhood` subsystem (db/subsystems.jsonl, `tools/subsystems.py --summary`). The data
classes of a neighbourhood (cTSNeighborhood, cTSNeighborManager, cTSNeighborhoodManager, cTSNHoodOccupantManager, the lot
infos ...) are covered in docs/subsystems/persistence.md and are nearly all
verified and in the standalone shape. This file is for what is left: the scene side of the neighbourhood view, the
decoration occupants and the neighbourhood UI.

## What is left (lane GO, 2026-10-18)

Unverified game code in the subsystem, by class (subsystem basis `vtable:` / `ctor:`), largest first:
nTSSG::cNHoodOccupantManager (all done, lanes GR, GW, HB), nTSSG::cNHoodFloraGeometryNode (2.9 KB),
cTSNHoodRoadOccupant (2.4 KB), nTSSG::cNHoodAutomata (1.9 KB), cTSNHoodFloraOccupant (1.7 KB), cTSNHoodRoadOccupantWithModel,
cTSNHoodPropOccupant and their base cTSNHoodOccupant (together with Road and Flora about 5.8 KB: a family of small data
classes, the next sensible lane), then the cTSWinProc* neighbourhood panels (UI, 0.2-0.8 KB each). About 25 KB more is in
helpers assigned `called-only-from` (0x4aaf80 and 0x4a8640 are cTSNHoodOccupantManager's road tracer, done in lane 261216k; 0x471570 / 0x471980 / 0x471790 are cTSNeighborhood::Import's).

## nTSSG::cNHoodOccupantManager (lanes GO, GR)

src/ts/nTSSGNHoodOccupantManager.{h,cpp}, src/hook/tables/nTSSGNHoodOccupantManager.cpp, tests/ts_nhood_sg_manager.cpp,
db/status/nTSSGNHoodOccupantManager.jsonl.

- **What it is**: the scene side of the neighbourhood decorations. It listens for ten message ids, watches the property
  "neighborhoodPropFadeDistance", builds scene-graph nodes for the occupants cTSNHoodOccupantManager holds under one root group
  node (four layer nodes at +0x64 shown / hidden by slot 6, a merged flora node at +0x94 unless "dontMergeNHFlora"), and
  detaches them from the scene (DetachScene 0x2a56d0).
- **Faces**: rz::cRZUnknown (+0, 6 slots: QI 0x2a8da0, the folded AddRef / Release, the deleting destructor 0x2a5310, the
  base's RemoveRef / RefCount), nTSSG::cINHoodOccupantManager (+8, 12 slots, declared in the class header),
  cIGZMessageTarget2 (+0xc). 0xd4 bytes; layout in the header (every field from the constructor and destructor).
- **Creation**: the creator 0x2a7b70 (cdecl, `new 0xd4`, the +8 face; its address is stored by the nTSSG cDllCOMDirector
  constructor 0x244e30) calls the constructor 0x2a4a00, its only caller. The vtables are referenced only by the constructor
  and the destructor 0x2a50f0 (called only by 0x2a5310). The switch is the creator hook plus the constructor hook.
- **Done** (GO): constructor, creator, destructor and deleting destructor, QueryInterface and its two thunks, Initialize,
  Shutdown, SetLayerVisible, MarkDirty / ClearDirty, Update (slot 10), DetachScene. (GR): BuildScene (slot 5), SetMergeFlora
  (slot 9), UpdateFade (slot 11), DoMessage, and DoMessage's member helpers RefreshOccupant 0x2a9ba0, ApplyRef78Setting
  0x2a8020 (both byte match), HighlightOccupant 0x2a8040, ClearOccupantHighlight 0x2a8e30, ApplyTexts 0x2a9260. Every slot is
  ours; difftests run three routes (original; our object through our vtable; the adapter on a game-built object with a trap
  vtable). The adapters stay: `callers.py --vtable-only` rests each slot verdict on two hooks (Construct and Destruct).
- **What the slots do**: BuildScene(all) builds the root group node and four layers (framework slot 3), either for the whole
  neighbourhood or only the occupants whose footprint (0x2a8570) lies in the viewed lot's rectangle (grown by 3), merges flora
  per layer unless "dontMergeNHFlora", builds the app slot 12 "others", registers the root with the scene and sets mDirty = 1
  ("scene built"; DoMessage's occupant messages act only then). SetMergeFlora(merge) moves flora between the merged node
  and per-occupant nodes (ORIGINAL-BUG: a null occupant's layer -1 reads the byte at +0xb7). UpdateFade(view) fades props
  by distance: the camera service (0x4a037ee3), the view position (slot 140) on the ground (0x7ddd30, z = 0), each prop's
  box (slot 72), alpha = 1 - pow(d / fade, 4) as colour (0x2a55e0) and the ShapeColor flag (0x2a5560). DoMessage handles
  ten ids: occupant added / removed / changed / highlighted, rebuilds (BuildScene(0) unless build-all), the fade distance
  property (squared into mFadeDistanceSq; 0 unfades every faded prop), text pairs, the +0x78 setting.
- **Helpers done** (lane GW, hooked at their RVAs, difftested original vs our member): ChangeNodeFlags 0x2a5560 and
  SetNodeColor 0x2a55e0 (cdecl, recursive over a node's children: slot 42 gives {first, ?, end}, a child's slot 38 the next;
  slot 48(4) gates the work; the colour is a nGZEvent::cVectorEvent on the stack, vtable 0xdb07d4, sent through slot 7 with id
  0x8c798726; 0x2a55e0 is also called by 0x2b0d30), LayerOf 0x2a7f20, FootprintIn 0x2a8570, MergeOccupant 0x2a5340,
  ClearLayers1And2 0x2a5860, AddOccupant 0x2a7500 (dispatch by face: 0x4bd0e45b flora, 0xabd4c3f4, 0x6bd4d6ce, 0x2c0c10c8
  others), RemoveOccupant 0x2a8e70 (the node's object 0xbb263d5 is counted through a virtual base), HandOnPending 0x2a9100
  (reached through the thunk 0x2a8560; the props list is a vector of 0x34-byte entries, two allocator-service strings and a
  word, destroyed by the shared tidy 0x2a4ef0, which our PropsList does itself), RebuildMergedLayers 0x2a5d70, BuildFloraNode
  0x2a5a40.
- **Node builders done** (lane HB, hooked, difftested on the same fakes with the callees stood in, every caller switched):
  PrepareBuildAll 0x2a81f0, MergeLayerChildren 0x2a7be0, AddFaceCOccupant 0x2a7130, AddFloraOccupant 0x2a5ef0,
  AddOtherOccupant 0x2a63a0, AddRoadOccupant 0x2a69b0 (face 0xabd4c3f4: the road's quad and its triangle pieces as meshes
  named "neighborhood-roads-<hood>-%08x" / "neighborhood-roads-%08x"; the quad's two triangles come from the index table
  at 0xdb3544, now the inline table {0,2,1,0,3,2}). The class has no helpers of its own left.
- **Occupant builders, typed (lane 261219ab)**: the builders of `nTSSGNHoodOccupantManagerOccupants.cpp` call the scene
  graph through named interfaces, not slot numbers, and have no original calls left. The callees they used to call in the
  game are ported: 0x2a4410 / 0x2a9c60 are `std::vector::push_back` (no functions of ours), AddLightingSample 0x2a9000,
  StartSceneTreeEffects 0xb3c070 and AttachOccupantNode 0x2a53f0 (which builds `cNHoodOccupantExtension`, a real class
  with compiler vtables: its QueryInterface 0x2a8d50, SetOccupant 0x2a8fd0, IsKindOf 0x2a938a, GetTypeName 0x2a7b40 and
  deleting destructor 0x2a5280; the folded slots IsPersistent 0x147480, AsExtension 0x2a56a0 and GetOccupant 0x147a30
  share bodies with other classes and are not hook points). A by-value return (GetBoundBox) is read through the returned
  pointer by the compiler's callers: a test fake must return its out pointer.
- **Pitfalls (HB)**: the fixture's dispatcher logs pointer arguments raw, so a name in a heap block on one side differs:
  give the callee its own slot that logs the text. The svcfx fakes have 80 slots: past that, copy the table into a longer
  one (`Extend` in the test). The meshes of AddRoadOccupant and the extras of AddOtherOccupant are counted through a virtual
  base (vbtable at +4); a group's "answers a group" slot is on the second virtual base (`VirtualBaseAt(obj, 2)`). Size every
  out-buffer from the original's frame, not from the words it reads: +0x78's entry iterator (slot 5) fills 16 bytes though
  only two words are read; an 8-byte buffer passed the difftest and crashed in game (fakes now fill the whole 16).
- **Pitfalls**: the property set and notifier are called without a null test (the original's too); the option mask
  (0x10faf94) must be non-zero in tests or HasOptionBits queries the app; the property names are longer than 15 characters,
  so 0x1773e0 allocates through the game's allocator service (tests need `AllocatorScope`). The vectors at +0x7c (pairs of
  cRZString), +0x88 (counted node, faded byte) and +0xbc (counted pointers) are filled by game code: tests build them by hand.
  UpdateFade's bounds come back through x87 and the half extents are computed in double; keep that order or results differ in
  the last bit. 0x2a8020 pushes `[0xffac34]`, a pointer cell in the image's data, not the global 0x10fac34. The constructor
  writes bytes at +0x24 and +0x60 only, so a snapshot must mask the padding after them.
- **Next**: the class is done; its remaining original calls belong to other classes (the scene-graph helpers at 0xae....,
  the vectors' template instances), best taken with those classes.

## Left (from the backlog, 2026-11-03)

- cTSNeighborManager CollectReferenced: AddSourceKey returns bool in the shared interface but the original ORs the raw byte (FR). cTSNHoodOccupantManager: 8 slots still game code (FO list).

## cTSNHoodOccupant / cTSNHoodFloraOccupant / cTSNHoodPropOccupant (lane 261216a)

`src/ts/cTSNHoodOccupant.{h,cpp}`, `src/hook/tables/cTSNHoodOccupant.cpp`, `tests/ts_nhood_occupant.cpp`, `db/status/cTSNHoodOccupant.jsonl` (plus `GetCachedCatalog` `0x20ddbf` in `src/rz/Singleton_20ddfb.{h,size.cpp}` and `db/status/Singleton_20ddfb.jsonl`).

- **Done (261216a):** whole standalone-shape MI family: `cTSNHoodOccupant` (`0x28` B, vtable `0xdd46c4`), `cTSNHoodFloraOccupant` (`0x34` B, vtables `0xdd4710`+0 / `0xdd475c`+0x28), `cTSNHoodPropOccupant` (`0x34` B, vtables `0xdd4934`+0 / `0xdd4980`+0x28), and the two shared CRES model-bounds/height helpers (`0x559390`, `0x558f80`), with `cTSNHoodOccupantManager::CreateFloraOccupant` (`0x4a8ef0`) and `CreatePropOccupant` (`0x4a8f50`) switched to construct our C++ classes directly (`0` `original_calls`).
- **Hooks vs traps:** `cTSNHoodOccupant`'s base methods (`0x558ae0`, `0x558bf0`, `0x559dd0`, `0x55a530`, `0x55a5f0`, `0x5598c0`, `0x5597a0`, `0x559ac0`, `0x559c90`, `0x55a840`, `0x55a0a0`) and the two CRES helpers (`0x559390`, `0x558f80`) remain hooked because unported `cTSNHoodRoadOccupant` / `cTSNHoodRoadOccupantWithModel` vtables still inherit/call them. All 20 Flora/Prop bodies and adjustor thunks (`>= 5` B) are `in_effect: "callers"` and trapped under `Hooks.cTSNHoodOccupantManager_Construct=1&Hooks.cTSNHoodOccupantManager_vf3=1`. Cross-family folded `shared_vf_146a40` (`AddRef`) and `shared_vf_18c4d0` (`Prop::GetLayer`) are implemented natively without hooking.
- **Next:** `cTSNHoodRoadOccupant` and `cTSNHoodRoadOccupantWithModel` can now derive cleanly from our `cTSNHoodOccupant`.

## nTSSG::cNHoodAutomata (lane 261216b)

`src/ts/nTSSGNHoodAutomata.{h,cpp}`, `src/hook/tables/nTSSGNHoodAutomata.cpp`, `tests/ts_nhood_automata.cpp`, `db/status/cNHoodAutomata.jsonl`.

- **What it is**: manages neighbourhood road automata visual effects (CLSID `0x6c9d07cd`, `0x7c` bytes). Listens for road occupant changes (`0x4c095286`) and `"carsOnRight"` (`0xec3f4948`), loads the 32 per-tile road track splines from `[AutomataTracks]` INI files (tracks `0..3` parsed, `4..15` rotated 90/180/270°, `16..31` reversed for left-hand drive), traces up to 10 road groups from `cITSNHoodOccupantManager` into 3D world-space splines sampled against `cITSNHoodTerrain::GetInterpolatedHeight`, and drives one `cITSVisualEffectFull` per group via `cITSEffectsManager`.
- **Faces**: `rz::cRZUnknown` (+0, `0xdb3a28`, 6 slots), `nTSSG::cINHoodAutomata` (+8, `0xdb3a44`, 8 slots, iid `0x4c9d07be`: `Initialize`, `Shutdown`, `Update`, `SetCarsOnRight`, `SetEffectName`), `cIGZMessageTarget2` (+0xc, `0xdb3a68`, 4 slots).
- **Done (261216b)**: all 21 EA functions verified (5,323 B, 0 `original_calls`, 0 structural `shape.py` findings with `unknown 3` on header, 25/25 mutants killed). `Create` (`0x2b48b0`) and `Construct` (`0x2b3c60`) are the switch hooks; `SetEffectName` (`0x2b5480`, library tail-jump to `std::basic_string<char>::assign` `0x154bb0`, no status row) is implemented natively and unhooked; all remaining 19 slots, adjustor thunks, and private/static helpers are `in_effect: "callers"` trapped under `Hooks.nTSSG_cNHoodAutomata_Construct=1`. (MSVC STL `0x2b3670` has no status row or trap.)
- **Owned statics**: `0x10d9110` (`AutomataTracksLoaded`) and `0x10d9114` (`AutomataTracks`, destroyed at exit by `StaticInitHT` slot 166 `0xd918a0`). Three trailing fields (`+0x60` `RefPtrVector`, `+0x6c` `std::vector<uint32_t>`, `+0x78` 4 bytes) are untouched by all methods and marked `// UNKNOWN:`.

## cTSNHoodRoadOccupant / cTSNHoodRoadOccupantWithModel (lane 261216f)

`src/ts/cTSNHoodRoadOccupant.{h,cpp}`, `tests/ts_nhood_road_occupant.cpp`, `db/status/cTSNHoodOccupant.jsonl` (completes all 5 `cTSNHoodOccupant` classes and clears the last 2 `OriginalFunction` factory calls in `src/ts/cTSNHoodOccupantManager.cpp`).

- **Done (261216f):** whole standalone-shape MI classes `cTSNHoodRoadOccupant` (`0x98` B, 2-face MI: `cTSNHoodOccupant` at `+0x00` vtable `0xdd478c`, `cITSNHoodRoadOccupant` at `+0x28` vtable `0xdd47d8`) and `cTSNHoodRoadOccupantWithModel` (`0xc4` B, 3-face MI: `cTSNHoodRoadOccupant` at `+0x00`/`+0x28` vtables `0xdd4848`/`0xdd4894`, `cITSNHoodRoadOccupantWithModel` at `+0x98` vtable `0xdd4904`), with `cTSNHoodOccupantManager::CreateRoadOccupant` (`0x4a8fb0`) and `CreateModelRoadOccupant` (`0x4a9010`) switched to construct our C++ classes directly (`0` `original_calls`).
- **Traps & folded bodies:** all 37 own `>= 5` B bodies and compiler-emitted adjustor thunks are `in_effect: "callers"` and trapped under `Hooks.cTSNHoodOccupantManager_Construct=1&Hooks.cTSNHoodOccupantManager_vf3=1` (0 new hooks). Cross-family folded `shared_vf_55a5e0` (`SetRoadType`), `shared_vf_1fc130` (`SetUnidentified80`), and `shared_vf_147790` (`GetModelRotation`) are recorded `verified` without hooks; `0x15e570` (`GetLayer` override returning `2`, differing from base `0x15e510` returning `1`) is implemented natively as an override. `GetConnectedTileCorners` (`0x559950`) uses `GZServiceAllocator` matching the allocator-backed `std::vector` growth in `0x41e030`.
- **Unidentified fields:** `+0x80` (`mUnidentified80`, set by `cSC4Importer` from tile `+0x64`), `+0x85` (`mUnidentifiedFlags`, bit 0 set by `cSC4Importer`), and `+0xb8` (`mUnidentifiedB8`, persisted Vec3 rescaled by `1.25` for legacy `version < 2` in `cTSNHoodRoadOccupantWithModel::Read`).

## cTSWeatherInfo and the road tracer of cTSNHoodOccupantManager (lane 261216k)

`src/ts/cTSWeatherInfo.{h,cpp}`, `src/hook/tables/cTSWeatherInfo.cpp`, `tests/ts_weather_info.cpp`, `db/status/cTSWeatherInfo.jsonl`; `src/ts/cTSNHoodOccupantManagerRoads.cpp`, tests in `tests/ts_nhood_occupants.cpp`.

- **cTSWeatherInfo:** the season and weather of a neighbourhood or a lot (`0x78` B, class id `0xb21be28b`). Faces: `cITSWeatherInfo` (+0, vtable `0xdce268`, iid `0xd21be2b7`), `cIGZSerializable` (+4, `0xdce314`), `cIGZSelfDescribing` (+8, `0xdce330`), `cRZUnknown` (+0xc, `0xdce348`). Field names come from the game's Lua binding (`0x56e280`). Saved versions are 0 to 3; version 0 holds nothing and means the defaults.
- **Hooks vs traps:** the factory `Create` (`0x4f4570`) is the only hook: the constructor is inline in it and has no RVA. It is referenced only as data (`src/rz/COMDirectorData.cpp`). The other bodies and the class's own adjustor thunks are `in_effect: "callers"`, trapped under `Hooks.cTSWeatherInfo_Create=1`. The getters are folded `shared_vf_*` bodies: native overrides without hook or status row. `GetDaytime` (`0x4f4460`, 4 B) has no row either.
- **Road tracer:** `SnapRoad` (`0x4aaf80`) gives each step of a straight run one height, pinned to the terrain at lots, marked roads and run ends and relaxed in between; `CollectStraightRoadRun` (`0x4a8640`) and `HasMarkedRoadInRect` (`0x4a8e10`) are its helpers. `TraceRoadGroup` (`0x4a8930`) follows roads at random for the automata, at most 220 tiles and four passes per road. `SnapOccupantsAtVertex` (`0x4a9850`) re-heights what stands round a changed vertex and posts `0x4c095286`. The remaining callees (`0x42fe80`, `0x42f340`, `0x22589e`, `0x4a7490`, `0x38c9a0`) are STL; the manager has no original calls left.
- **Left:**
  - The generated `ifaces::cITSWeatherInfo` has wrong or placeholder slot names: 25/26 are PrecipitationType, 27/28 PrecipitationIntensity, 29/30 AccumulationLevel, 31/32 AccumulationType, 36 SetSkyClarity. Rename them together with their users.
  - `cITSPersistResource.h` has placeholders at slots 12 and 13 (`GetName`, `SetName`), so our `cITSWeatherInfo` declares slots 12 to 15 itself. Re-base it once they are named.
  - `cITSLotExtraInfo` in `src/ts/cTSLotInfo.cpp` is this interface with pad slots; use the real one.

## nTSSG::cNHoodFloraGeometryNode (lane 261216h)

`src/sg/cNHoodFloraGeometryNode.{h,cpp}`, `src/hook/tables/cNHoodFloraGeometryNode.cpp`, `tests/sg_nhood_flora_geometry_node.cpp`, `db/status/cNHoodFloraGeometryNode.jsonl`.

- **What it is**: merges neighbourhood flora occupants (`cITSNHoodFloraOccupant`) into spatially bucketed (`floor(pos)/256` sectors, with random `id` split when `indexCount > 1500`) static vertex/index buffers. Twin of `cMergedGeometryNode`, deriving from `virtual cINHoodFloraGeometryNode` + `cBaseGeometryNode` (`0x158` B, CLSID/typeId `0x4ef8f0c0`, IID `0x4ef8f0b9`).
- **Faces**: +0 (`0xdb9bc4`, 56 slots), +8 (`0xdb9ca8`, persist), +20 (`0xdb9cc8`, resource), +64 (`0xdb9d00`, render), +332 (`0xdb9d28`, `cINHoodFloraGeometryNode`: `AddSource`, `RemoveSource`, `Clear`, `ListSubsetNames`), +340 (`0xdb9d48`, `cISGResource`), vbtable `0xdb9dac`, plus nested `cFloraOccPiece` (`0xdb9ba8`, `0x94` B; folded deleting dtor `0x34b6f0` shared with `cMergedGeometryNode::cPiece`).
- **Done (261216h)**: all 24 EA functions (plus 2 unhooked compiler vtordisp thunks `0x34c3b1`/`0x34cd53` whose bodies `0x34c3c0`/`0x34cd60` are hooked directly) verified (8,671 B including `cGroup::~cGroup` `0x34b470`, 0 `original_calls`, 28/28 mutants killed, 0 `shape.py` structural findings, 0 `slotaudit.py` unaccounted slots). Folded `Read` (`0x2ef8a0`) implemented natively without hooking; `cGroup::~cGroup` (`0x34b470`, 92 B, 0 direct callers, referenced only from `AddPiece` `0x34b820` EH unwind thunk `0xd2faf8`) is verified natively without a hook. Field `+0x144` (`mUnidentified144`) is zeroed in ctor and released in dtor, unused elsewhere.

## Neighbourhood load-stack leaf helpers (lane 261216l)

`src/ts/TSNeighborhoodPaths.{h,cpp}`, `src/ts/TSNeighborhoodHelpers.{h,cpp}`, `src/rz/PathFileOps.{h,size.cpp}` (`PrepareTreeForDelete`), hook tables `src/hook/tables/TSNeighborhoodPaths.cpp` and `src/hook/tables/TSNeighborhoodHelpers.cpp` (plus `PathFileOps.cpp`), tests `tests/ts_neighborhood_helpers.cpp` and `tests/rz_prepare_tree.cpp`, status `db/status/TSNeighborhoodPaths.jsonl`, `db/status/TSNeighborhoodHelpers.jsonl`, and `db/status/PathFileOps.jsonl`.

- **Done (261216l):** all 14 leaf functions (2,626 B total, 0 `original_calls`, 0 `shape.py` structural findings, 24/24 aimed mutants killed across 5 batches) verified and hooked:
  - 9 neighbourhood path builders (`0xc0b150`..`0xc0b492`, 955 B): `BuildNeighborhood{Characters,Lots,Storytelling,Thumbnails}Path` and `*FromChars`.
  - `PrepareTreeForDelete` (`0x1c628f`, 325 B): recursive tree walk calling `PathSetAttributes` on all non-directory entries (non-short-circuiting AND).
  - `ForgetVisitedNeighborhood` (`0x4a5570`, 459 B): erases a neighbourhood key from the visited-neighbourhoods hash map (`std::_Hash` starts at `+0x04` after a leading dword in the `cIGZPropertySetString` value; keyed by `nGZLog::HashChars`).
  - `RemoveUnknownGroupResources` (`0x4eaa70`, 370 B): removes unknown resource records of types `0xaf74f8cd`, `0xaf74f8e0`, `0x4f6fd33d` (signed `int32_t` comparison) and flushes.
  - `GetLotBusinessInfo` (`0x54c930`, 169 B) and `ComputeBusinessLotValue` (`0x54ca20`, 348 B): business lot info lookup and scaled value calculation (clamped `>= 0`).
- **Callers switched:** all 17 `OriginalFunction` sites across 8 files (`cTSNeighborhoodManager.cpp`, `cTSNeighborhoodManagerLoad.cpp`, `cTSNeighborhoodLotFiles.cpp`, `cTSNeighborhoodLots.cpp`, `cTSNeighborhoodLotValue.cpp`, `cTSNeighborhoodValidate.cpp`, `cTSObjectFolder.cpp`, `cTSAppFW.size.cpp`) switched to native calls; `tests/app_fw_helpers.cpp`, `tests/ts_object_folder.cpp`, and `tests/ts_neighborhood_manager_fu.cpp` stand-ins updated to patch both original and ours.

## Lane 261216t: the neighbourhood's data loaded without the game's image (`standalone/hood_load`)

The program loads a shipped neighbourhood with our classes only and prints one line: per section the number of answers
and their 64-bit hash, then the hash of all. `tests/hood_load_acceptance.cpp` (`HoodLoad_*`) asks the game's classes and
ours the same questions and compares each answer word for word, floats by their bits and texts by length and 64-bit
hash. All 24,809 answers are equal.

| Neighbourhood | Package | Answers | Hash of all |
| --- | --- | ---: | --- |
| N001 | base game | 4,108 | `d74d2e1b8349d309` |
| N002 | base game | 2,405 | `06917d166ae9a2a6` |
| N003 | base game | 5,670 | `cc95d18d081bec5d` |
| G001 | EP5 | 4,978 | `04e81455d7ae67c8` |
| E001 | EP8 | 3,901 | `839680a5f25fdeda` |
| F001 | EP7 | 3,747 | `9844732479746bb5` |

- **Run it:** `hood_load <product folder> <neighbourhood folder>`, for example `local/game/EP5` and its
  `TSData/Res/UserData/Neighborhoods/G001`. `--answers` prints every answer, to find the question behind a changed hash.
  The files: `standalone/hood_load.cpp`, `hood_load_world.h` (the classes and the load), `hood_load_summary.h` (the
  questions, shared with the test), `hood_load_standins.h`.
- **Sections:** N the neighbourhood, I its info record, T terrain (heights, water, normals, paint), L lots, F families
  and their history, P neighbours with their attributes and family ties, R relationship tables, W weather, O occupants
  (flora, props, roads), D road queries. G001, E001 and F001 carry the saved weather; the base game's three answer with
  the defaults.
- **Reach:** the original side runs 629 to 668 of the game's functions (about 100 to 108 KB). Our side enters four, all
  in the test's own fixture (`kFixtureReach`); none is code under test.
- **AddressSanitizer:** no findings, and the same answers, once the program rounds x87 results to single precision. With
  `/fsanitize=address` the compiler ends `GetInterpolatedHeight` in x87 instructions instead of SSE, and 32 of N001's
  8,839 words of interpolated heights then differ by one unit in the last place. `hood_load.cpp` sets the precision in
  that build only.
- **Mutants:** 113, all killed (`notes/feedback/261216t.md` lists five cases the shipped packages cannot show).
- **Not in the program:**
  - `cTSNeighborhoodManager::Load` creates the tutorial's missing folders, and nothing may be written beside the game's
    files. The neighbourhood's record is read by its key and given to the manager.
  - UI, scene graph and the automata. The product catalogue is a stand-in (every guid is a product of height 0), so the
    branch of `cTSNHoodOccupantManager::Read` that drops an occupant without a product is not taken.
  - The genetic table's records (`0x2c310f46`) and the extra data tables (`0x3053cf74`): their classes are not ours yet.
  - Inventories' tokens and the people's person data, which need the object definitions.
- **Questions left out** because the answer is not a property of the loaded data: those that write, need the objects
  above, or crash without a running lot (listed in `hood_load_summary.h`). `QueryNeighbor` 2, 7, 8 and 10 are compared as
  the 16 bits they define.
- **The original reads its own uninitialised memory in two places.** The questions leave these out:
  - `RecomputeNormals` never writes the last vertex row (ORIGINAL-BUG in `cTSNHoodTerrainQueries.cpp`), and
    `ComputePaintWeights` reads those normals and spreads the result over the paint's radius. Rows within the largest
    radius of the last one are not compared.
  - The road occupant's constructor `0x558990` leaves its corners, type, `+0x80`, orientation and connection mask as
    they were. `Read` fills all but the orientation, which is not compared.

**Functions added because the link needs them:**
- `src/ts/NeighborQueries.{h,cpp}`: six free functions from a neighbour, a person or a person-data id to the objects
  around it (`0x54a5e0` to `0x54ac40`).
- `src/ts/cTSLearnedBehavior.{h,cpp}`: a pet's learned behaviours, `cITSLearnedBehavior` and the stack-built collector
  `cTSLearnedBehaviors`. The collector's deleting destructor is trapped. The behaviour's is hooked, because two
  functions of `cTSPerson` that are still original (`0x55c810`, `0x55cfe0`) make behaviours too.
  The scores come from table 3 of the neighbour's `cTSDataTables`, through its interface `cITSDataTables`
  (`src/ts/cITSDataTables.h`, slot 23 `GetEntries`, `0xb62eb0`). `cTSNeighbor::GetRecord` answers that type. The class
  behind it is still the original's.
- `cTSNeighborhood::HighlightLot` (`0x472e10`), which lays the highlight on the drawn terrain
  (`nTSSG::cINHoodTerrain::AddLotTerrain`; the generated facts call that object `SGRenderIdRegistry`), and `cTSFamilyRelationship` as a real class.
- Image addresses of internal strings and constants in the load stack became literals and named constants.

## cTSAttractionManager (lane 261222zf)

`src/ts/cTSAttractionManager.*`, the whole class: the catalogue of the 34 turn-ons and turn-offs, held by cTSGlobals (+0x4c,
slot 19, still `void *` there), filled by cTSStartupController::Startup (slot 3) and emptied by the teardown 0xc3a866
(slot 4). A Sim's choices are bit masks in its person data: turn-ons in words 0xb6 / 0xb7 / 0xc9, turn-offs in 0xb8 / 0xb9 /
0xca, 14 + 16 + 4 attractions in the order of their bits. Callers of the lookups (original code): 0x5eddd3, 0x5ee4c0,
0x5eec20 and the thumbnails 0x75d6bd, 0x75d931. An attraction's on-screen name is string 1 to 34 of table 0xe1, group
0x7fa7dc7c; the English label at +0x1c is not read by any of them.

## Fields named late (lane 261226zr)

`cTSFamily`: the neighbourhood's type, the order of creation, the funds as last saved and whether the friends are stale.
`cTSLotInfo`: the family, the apartment lot, the control room, the roommate and the lot's owner. An imported lot's package gets
an 'EXPi' record, which has the lot's objects refreshed when it is next loaded (`cTSLoadLotController`).
