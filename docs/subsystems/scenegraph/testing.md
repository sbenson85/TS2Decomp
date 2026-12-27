# Scenegraph: conventions, test patterns, fixtures (sgfx, lighting) and pitfalls

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
Read before writing a scenegraph test.

## Conventions and test patterns

- **Standalone shape** (`docs/standalone-shape.md`): whole classes with our vtables; the factory hook is the switch;
  bisect switch per class = its factory, constructor and any inline builder (0x36e400 for the censor strategy, Init
  0xa4cbb0 for the singletons and cMaterialParser, cLightingManager vf3 0x2d98c0 for cDiffusionManager).
- **Templates**: write the C++ templates once (N0) with the Impl classes as members at the original offsets; each
  instantiation lane adds its explicit instantiation and the status entries of its copies. Folded `shared_vf_*` bodies
  shared across unrelated families are `verified` without a hook, entered once in the defining class's group
  (`docs/verification.md`); a body only one family references may be hooked once every reference is ours.
- **Shader controller copies** (cShaderComponentT 21, cShaderControllerT 19, ~202 B each, not folded): one test body
  parameterised by the copy's RVA and interface, one status entry per copy.
- **Float maths** (bounds, frustum, lighting, diffusion, camera): compare results bit-exact (`memcmp`), not with a
  tolerance; a mismatch means a different operation order, not noise.
- **Owner-inferred groups**: confirm the owner of each function before writing it (vtable slot, this-type of callers);
  record corrections with `tools/ghidra.py annotate --lane <x>`.
- **Original calls**: world-lot, animation, effects and cChoreoQueue callees through `OriginalFunction<Fn, 0xRVA>()`.
- **Float inputs and NaNs** (lane NY, tests/compgeom_linear.cpp): generate small integers, decimals, wide exponents,
  denormals, signed zeros, infinities and NaNs, and nudge values by a few ulps around the branch thresholds (the ulp step
  never makes a NaN). Allow at most one NaN per case, and then no infinities or values of 1e6 and above (so the maths
  makes no second NaN): with two NaNs the operand order decides which payload survives, and the original's order is not
  worth reproducing. `NearlyEqual` (32 ulps on ordered bits) is the game's containment tolerance: compare its result
  exactly. Require minimum counts of each outcome (true / false, origin hits) so a generator change can't hollow a test.
- **Vtable RVAs stay out of `src/`** except in comments: `tools/callers.py` reads a hex literal of a vtable RVA in src as
  "our code holds the game's vtable" and then refuses the slot hooks. Tests may name them (`GameVTable`).
- **Node classes** (lane NZ): Impl members are plain non-virtual members taking the outer node as a parameter, hooked
  at their RVAs and difftested on a raw Impl block (`ctx.Original<thiscall>(rva)(block, outer, ...)` against our member
  on the same block) with fake outer / child nodes. A concrete node is `class X : public <Level>T<Iface, Impl, Traits>`
  plus its own slots (Clone, the iterator builders: each instantiation names its Impl's), `kSize` static_asserted; the
  template's virtual destructor lands in the slot after the interface's last (61 for the composition family).
- **Instantiation tests**: each side builds its nodes with its own factory (`ctx.Original<sgfx::Factory>(rva)` and our
  Create) and drives them through the slots; compare every node's words except the two vtable words (+0 and +8: skip
  mask 0b101), never against a node of the other side.
- **Status of an instantiation**: the factory carries the class (`verified`, hooked); the class's game slot bodies stay
  unhooked while the game's constructor still has other callers, and are listed in the factory entry's notes.
- **Transform-family pilots** (lane OB, tests/sg_transform_pilot.h): one driver, `Pilot<Cfg>`, for both pilots (a Cfg
  names the factory, size, interface, level and behaviour cell); the explicit-bound level adds the bound, holder and shape
  ops. Real nodes on both sides, so the tree code (propagation 0xa39820 / 0xa39920, the world-transform refresh 0xa39b70)
  runs as original code; three scopes put its statics in place per test (`sgfx::kNodeRegistry`, `kTransformRegistry`
  for 0x2640f0, and `RefreshScope` for the refresh's table, worklist and guard at 0x10f5fa0-0x10f5ff0). Fakes: the shape
  (cIBound slots 3, 20, 37, 38), a linear (cILinear3 slots 18, 29) and the holder (80 slots; the propagation calls 78 and
  79). Mutants on the template bodies need `--force-filter` (they have no status entry of their own).
- **Constructors set flags** (the first run of the pilots found it): every template level's constructor sets flags on its
  own node: transform flag 0 (0xa39fa0), bounded 1 and 11 (0xa4b350), explicit-bound 9 (0xa4b3d0). A template that
  leaves them out passes every Impl-level test and fails the first node comparison.
- **Event bodies** (cSubordinateListChanged, cGraphConnChanged): compare them through their own slots (type, sizes,
  Assign, CloneInto), the game's vtable over a raw body against ours; a fake that receives a body notes it with
  `sgfx::NoteBody`.
- **A switched node class's status** (lane OG, db/status/cResourceNode.jsonl, generated by a small script from the
  survey): once the factory is the only builder (the game's constructor reached only by the factory and the game's own
  Clone), every body only the game's vtables of that class hold is `in_effect: callers` with the factory's trap; the
  template-level bodies of the instantiation (behaviour, object-graph and composition levels: constructor, destructors,
  Release, the event copies) too. Adjustor thunks need no in_effect field; vtordisp thunks do. Two kinds of references
  `status.py --check` reports need `callers_handled`: the C++ EH unwind funclets (`code:0xd723e3` jumping to a base
  destructor; they belong to the game constructor's and Clone's frames, which never run) and the destructor <-> deleting
  destructor cycle (handle the code reference in the base destructor, not the deleting destructor's vtable slot, or its
  trap rests on no hook).
- **Uncounted QI answers** (lane OG): the original's QueryInterface answers some iids without AddRef (0xdb01d4b2, the
  raw composition face, and 0xfb859324, the behaviour type). A test that releases after every successful QI crashes the
  original; release only when the count grew (tests/sg_resource_node.cpp op 0, as sg_composition_tree_node.cpp does).
- **More nodes than `sgfx::Nodes::kMax`** (lane OG): chained clones make more nodes than the 16 a test holds. Name the
  extra ones past kMax (`drawfx::AddRange(n, size, kNodeTag | ((kMax + k) << 8))`) so their pointers normalise, and
  never walk a node that was not held (it may be freed): tests/sg_resource_node.cpp `Hold` returns false and the clone
  helper then answers null.
- **Line and ray share bodies** in the game (Reframe 0x18fa30, Transform 0x18fab0, the direction / origin getters): one
  adapter per body, registered once; the hook table's aliases (`L`, `R`, `S`) name which instantiation's adapter it is.
- **Partition nodes** (lane OI, tests/sg_loose_octree_partition_node.cpp): the transform pilot drives level 3 (the
  partition level: its Cfg names the octree's factory, size and behaviour cell; `kSkipWords` per class) for the tree,
  persist, clone and event slots; the class's own work gets its own driver over fakes: content nodes (cIRenderableNode,
  84 slots: holder 67 / 68, bound 70 / 71, flags, Draw 82), sub-partitions (cIPartitionNode, 89 slots) and the query
  visitors, each fake's answers from seeded state so both sides see the same world. Compare after every step, not
  only at the end: the octree's words, its cells walked from the root, its item list, and the pools.
- **A class with its own pools** (the octree's cRZFastFixedAllocator2 cells 0x10f620c / 0x10f6218): point the pool at a
  test region and fake its NewPage / FreePage slots (`Pool<Rva, Log2, BlockBytes>` in the octree test), reset to the
  same bytes per side and seed; then the blocks, and every pointer to them the class stores, compare as they are.

- **Pilot switches for nodes the tree code treats specially** (lane OK, tests/sg_transform_pilot.h): a Cfg may set
  `kRootsOnly` (no parents: MakeTree links nothing, op 1 never links, op 13's subtree is the node alone) and
  `kFixedFlags` (a mask of flag bits ops 2 and 20 never flip). cSceneNode needs both (tests/sg_scene_node.cpp says
  why); other classes leave them out and run as before.
- **A system slot called from a constructor** (lane OK): the node is not named (`drawfx::AddRange`) yet when its
  constructor calls out, so its pointer does not normalise and differs per side. Record the argument as presence only
  (`W0`) and keep the real list in the fixture (sgfx `Resources::sceneNodes`, `SceneNodeIndex`): the test then notes
  each node's index in that list, after it is named.
- **Pointer answers through Norm** (lane OK): a slot that answers a pointer (GetFromParent31 / 32: a scene node answers
  itself; GetOwnerInfo: the virtual base) is noted through `drawfx::Norm`, never raw: raw it is a per-side heap address.
- **A content fake whose call carries the tree code's record** (lane OK): the refresh 0xa39b70 hands OnContentChanged
  (slot 60) record+4 in a table it allocates per side (the static 0x10f5fc4): log the pointee (`F7`), not the pointer.
- **Tree-code tests over fakes** (lane OM, tests/sg_tree_code.cpp): one 97-slot table (kNode's 0-60, then GetHolder 69,
  Clear 77, RemovePartition / RemoveNode 78 / 79, QueueNode / UnqueueNode 95 / 96) serves the nodes, the scenes and the
  holders; each node fake keeps its flags, links, limit, scene and holder in `value[]` and answers SetFlag / TestFlag /
  GetFlags from them, so both sides walk the same tree and the final flags compare. NotifyListeners logs its body's
  vtable word (`F1`), which is the game's cNullEvent vtable on both sides. Random 15-bit flags reach every branch
  (bounded / partition / stale / queued), and a mixed test interleaves the four entries so one call's flags feed the
  next.
- **A system with singletons and COM objects** (lane OM, tests/sg_scene_graph_system.cpp): stand in the singleton
  getters with `shape::CodePatch` over their RVAs (both sides reach them: the original directly, ours through
  OriginalFunction), the COM getter with `shape::StandIn`, and give the fakes the vbtables the real objects have when
  the code reaches a face through a virtual base (the factory's face, the material parser's).
- **The refresh over fakes** (lane OP, tests/sg_world_transform_refresh.cpp): the original side still needs the game's
  function-local work table, so every test that reaches 0xa39b70 on the original side opens a `sgtp::RefreshScope`
  (tests/sg_transform_pilot.h; ours ignores it). Node fakes come from `sgfx::MakeFlagNode` with slot 57 (ToParent) a
  deterministic function of the node id and the input transform (logged `F7`), slot 60 logged `F7@2x8u` (the
  transform, then the limits array of args[2] records of 8 words) and slot 41 a child range whose end the fake picks,
  so early range ends are reached.
- **Iterators over node fakes** (lane OP, tests/sg_tree_iterators.cpp): the iterators' pools are the game's
  cRZFastFixedAllocator2 objects on both sides; the test resets them to a test region (the octree test's pattern) and
  notes their pages at the end, mapping the default filter word (each side's own object) to one label.
- **Light layout** (lane OR, `src/sg/SGLightTemplates.h`): `class cLightT<I, Traits> : public cSGResource, public
  cReferentNodeT<I, Traits>` puts the cSGResource part first (+0, vbptr +0x1c, name +0x20, segment +0x24, flags +0x28),
  the node face I at +0x2c (count +0x30), its persist face at +0x34, the cReferentNodeImpl at +0x38 (referrer vector
  +0x40..+0x48), the derived fields from +0x4c, then the vtordisp and the virtual base last. The light's count is the
  node's (+0x30; the cSGResource part's own count at +4 stays 0): every face's AddRef / Release / GetRefCount is the
  node's. MSVC gives the game's layout from the declaration order (static_asserts in src/sg/cStandardLight.cpp).
  Sizes: ambient / directional 0x70, draw state 0x58, linear fog 0x68, point 0x90, env cube 0x98, spot 0xa4.
- **A light test** (tests/sg_lights_standard.cpp): the resource node's pattern (per-side factories, four faces, word
  dump with vtables / vbptr / the +0x28 word's padding skipped) plus the referrer vector noted by content (ids, size,
  capacity) instead of its three heap pointers, referrer fakes (kBehavior, slot 4 answering at random) and the lights'
  own event registry placed with `RegistryScope{0x10f6138, 0x10f6140, 0x10f6150, 0x10f6158}` (0xa49210, the same
  shape as the node registry). Mixed classes in one world (ambient and directional at random) test the shared bodies
  once for both.
- **Classes the nTSSG lights derive from keep their game bodies live** (lane OR): hooking a light's factory makes the
  director's lights ours, but nTSSG classes built on the same game constructor (cAmbientFromLightMapLight on the
  ambient light, cHeightMap(Binary)ShadowLight on the directional, cHalfspacePointLight on the point light) still run
  the game's bodies through their own vtables, so those bodies get no status until the nTSSG class is ours (or until
  each is hooked to an adapter tested on the game-built nTSSG objects, which nobody has tried). The factory entries list the bodies ours
  replace. Spot, env cube, fog and draw-state lights have no nTSSG derivation: their own bodies can be claimed in
  effect through their factories.
- **A value union whose stale words getters read keeps the game's layout** (lane OX, cDataListItem): getters of
  another type read the old words (GetCount of a vector, GetSint32 of a float), so ours stores the same words at the
  same places, and its tests compare cross-type reads only after a value that wrote all of them.
- **COM-made children on both sides** (lane OX): stand in for the framework getter 0x1ae18d on both sides
  (`shape::StandIn{0x1ae18d, &GZCOM, stand}`) with a fake cIGZCOM whose GetClassObject makes the
  running side's object; then Read / Parse of a list build each side's own children (tests/sg_data_list_item.cpp).
- **A virtual-base class hooked on the game's layout** (lane OY, cExtension): bodies take `this` as the subobject the
  game passes, each hooked at its RVA, the game's vtordisp thunks left original; a game-derived test runs a real
  derived class's constructor and destructor (cTagExtension 0xa962d0 / 0xa96390) on both sides, ours with every hooked
  RVA patched to the hook table's target (tests/sg_extension.cpp, Extension_GameDerived).
- **An interface with its own vbptr has no IUnknown slots** (lane OY): cIDataListExtension's slot 0 is SetListName;
  release or QI such a face through its virtual base (`static_cast<cIDataListExtension *>(p)->Release()` reaches
  cIExtension's), never by casting the face pointer to cIGZUnknown.

## Shared fixture: sgfx

**`tests/sgfx.h`, the node world (lane NZ)**: documented at its top; extend it there rather than copying it. It holds:
- slot tables for the node interfaces (kNode: cICompositionTreeNode's 62 slots, the first 29 being cIObjectGraphNode's)
  and their helpers (extension, tag face, referent, string pool, persist reader / writer, clone context, traversal,
  behaviour);
- state-backed fake nodes (links, children range, extension list, events noted) and fake extensions (with the
  cITagExtension face behind a vbptr);
- the string pool in its cell 0x10f9070, a queue-driven reader and a noting writer;
- our cConnectionManager in a behaviour's cell (`Manager`) and the node event registry placed at its static
  (`RegistryScope`, `kNodeRegistry`);
- `Nodes` (real nodes from either side's factory, ranges named, linked through AddChild, NoteShape / NoteWords) and
  `CheckSides` (build per side, a seeded run, `MarkStep` so a runner that dies reports the step).

Still to build (D1 / M2 on):
1. **Interface fakes**: fx_slots tables (`tools/slotsig.py --header`) for the other SG interfaces (cISceneNode, cIShape,
   cIGeometryNode, cIMaterialDefinition, cIDisplayList, cIViewer, cILight, cISGResource) and the nGZGraphic4 device
   interfaces, recording through `tests/drawfx_core.h` (argument kinds i/u/b/f/r/R/p/P/F/W/@/s/w/S). Wide fakes with a
   vbtable at +4 for virtual-base faces: `tests/sg_tssg_wide.h` (lane JD).
2. **Node world, further levels**: done to slot 78 (transform 61-65, bounded 66-76, explicit 77-78: tests/sgfx.h kNode...kExplicitBoundNode, tests/sg_transform_pilot.h); the partition level (pilot level 3, traversal slot 13 `VisitPartition`; `Nodes::NoteWords` takes a 64-bit skip mask) and its fakes for slots 77-88 live in tests/sg_loose_octree_partition_node.cpp (lane OI; move them into sgfx when cSceneNode needs them). Resources (lane OE): `sgfx::gResources`, the
   framework in its cell 0x10c9378 (slot 5 GetSystemService answers the resource manager for service 0x056b906e / iid
   0x656b8efc), the resource manager (slot 34 FindSegmentWithKey hands out three segment fakes in turn, every fourth
   null; 9 / 14 return what the test sets) and the segments (slot 21). Still missing: a COM fake that answers class ids
   through the side's factory.
3. **Persist reader**: our cGZPersistBinaryReader over synthetic byte buffers (resource Read / Write round trips:
   cGeometryDataContainer, cShape, cMaterialDefinition, cImageData, cSceneNode); `tests/ts_persist_world.h` for the
   world side.
4. **Device world**: our cGraphicSystemDX, cDeviceDX and cDeviceStateDX over the fake Direct3D device
   (`tests/fx_d3d9.h`, `tests/d3dfx.h`: Answers, Creates, Script, Buffer, Declaration); the recorded device call stream
   is the result for M2-M4, DL, TS1, LG6 and LT2.
5. Reused: `tests/shape.h`, `tests/sg_deleting_destructors.h`, `tests/ts_services_fixture.h`, `tests/code_patch.h`,
   `tests/game_allocator.h`.

## Lighting test fixtures

The cLightingManager tests (rows LG1-LG4, lane 261109s) share three headers. Each header's top comment lists what it
fakes. Include the highest one you need and extend it there rather than copying it. Every header is in an anonymous
namespace, so each test file gets its own copy.
- **`tests/sg_lighting_common.h`** (no fakes). It holds:
  - the log `gLog` and `L`, the bit casts `U` / `Fl` / `P`, and `LF` (floats logged);
  - `Hash`, a null-safe FNV-1a over a string;
  - the two seed hashes `Mix` (world, eval, life) and `Mix2` (rebuild, room portals). They are different functions: keep
    the one your draws were made with;
  - `Word<T>`, `PutWord` and `PutFloat`;
  - the draws `Nice` and `NaN`, and `Wide`;
  - `AtBothPrecisions(ctx, what, cases, run(seed, label))` and `SidesAtBothPrecisions(ctx, what, cases, count,
    side(draw, s))`. The second runs the original (s 0) and ours (s 1) from one draw at 53-bit, then at 24-bit (draw + 0x100000),
    compares them with svcfx::Same and, with `count`, adds one ctx.cases per seed;
  - `SavedGlobals`: `Save(rva, bytes)` in a derived constructor, restored by the destructor, and `Append(blob)`.
- **`tests/sg_lighting_world.h`**. Used by eval, passes, sky, LG4a's builder fixture `sg_lighting_build.h` (and so
  build and portals), and through `sg_lighting_tiles.h` by vertex, walls and edges. It holds the 0x548-byte manager
  object, the light sets, the name / map / terrain fakes and `Build(seed)`. config and life use only common.h.
- **`tests/sg_lighting_fakes.h`**, namespace `lightfx` (LG4: rebuild, room portals, portals). Call `FillShared()` first
  in a test's FillTables, then set the test's own `gIdOf` (references as ids in the log), `gMake` (the object for a COM
  class id) and `LotValues(table)`. It holds:
  - FakeRef nodes, lights and texture lights over `gNodeVT` / `gLightVT` / `gTextureVT`;
  - the framework 0x1ae18d's GetClassObject, the scene manager, the name 0xae78f0 and direction setters, and the
    manager's slot-36 lot value;
  - the light constructors 0x3c7fd0 / 0x3c8120 / 0x3c7de0 (`gMade`);
  - the lerp sets: the pool `gLerps`, Construct into `gNewLerps`, and the Lerp* fakes;
  - `StandSprintf`.
  - For LG4h (tests/sg_lighting_shadow.cpp, tests/sg_lighting_step.cpp): `FakeGrid` behind the system's slot 40 (the
    terrain: slots 7 size, 8 point, 9 normal); `FakeTexture` by class 0x1c4a276c through `MakeTexture` (slots 1/2, 6
    create, 9 lock, 18 fill, 28 pitch); the texture handle 0xae8730, its face and the cached object 0xae8900
    (`ShadowServices`); `Builders`, stand-ins on both sides for the 14 builders the Rebuilds call and 0x2d2a70, each
    calling `gAfterBuilder` (a test can flip globals mid-run); `Stopwatches` (0x1c9030 / 0x1c9256 / 0x1c982b on both
    sides, 0x1c95ec patched in the image: each watch numbered at +4 in construction order, Elapsed answering the
    scripted `gReadings`); `StandSceneFlags` for 0xaeeea0 with the scene manager's slot 17.
- **`tests/sg_lighting_init.cpp`** (LG3g, Init and Shutdown) uses none of these: it builds on `tests/ts_services_fixture.h`
  (svcfx; `kSlots` raised to 96 for cILightRefNode's SetLight, slot 93) with its own heap watch (`Ident`: fakes, heap
  blocks by allocation number, the +0x2c holder), `Snapshot` (the manager's words logged at every call), `Tick` (the
  n-th call writes drawn words into the manager, so members read again after a call are seen; 16 per run, half within
  the first 16 calls: 4 per run at 300 seeds missed the +0x18 re-read after one Release) and stand-ins for the
  walk, the cDiffusionManager and cLerpLightSet constructors, SetKeys, the texture manager and registry getters and
  the texture handle. Every `Globals::Set` / `SetWord` goes before `StartSide()` (the globals' vector grows).
- Tests keep their own: config (`sg_lighting_config.cpp`: a smaller FakeRef whose SetIntensity does not store), portals'
  build.h world (its own gLerps / LerpClearActive, so it uses `lightfx::` qualified names), and each test's id function,
  maker and lot table.
- **Moving a test onto the headers**:
  - before: save its per-test case counts (`difftest.ps1 -Filter ...` without `-Summary`, the `cases)` lines);
  - after: compare them with Compare-Object;
  - rerun a few of its old mutants.

## Pitfalls and risks

General pitfalls. Class-specific ones ("What bit lane X") are in each class's section.

- **Virtual bases and vtordisp.** cSGResource puts a vbptr at +0x1c and a vtordisp at +0x2c; its derived classes keep
  the cSGResource part at their last vtable offset (152 in cShape, 128 in cGeometryDataContainer, 304 in cGeometryNode).
  The vtordisp thunks are `sub ecx,[ecx-4]` (VtordispThunks). Decided (N0 part 1): MSVC's own `virtual` inheritance
  matches (`docs/standalone-shape.md`, "Virtual bases and vtordisp"; tests/sg_virtual_base_layout.cpp). What to carry
  into N1 and later:
  - Bodies of the virtual base's slots take ecx = object + 0x30 (cSGResource's static offset), whatever the real
    placement; their hook adapters subtract 0x30 by hand (`reinterpret_cast`; C++ has no static_cast from a virtual base).
  - Derived classes get vtordisp thunks in their virtual-base vtable like the game's (tested with a user-declared
    constructor, which every game derived class has; a derived class without one is untested).
  - **Base constructors called with flag 0** (0xa3c270 from 20 derived constructors; cGeometryNode's 0xa3dd80 from the
    world-lot nodes): a hook cannot be `new (p) X`, which sets the vbptr and builds the virtual base at X's own offset.
    Decided (lane OE, N1): the hook is our compiler's constructor itself (`??0X@...@QAE@XZ`, same thiscall + flag + `ret 4`
    ABI; with flag 0 it is the base part), its address through a linker `/alternatename` (src/sg/cSGResource.h and
    cSGResourceClass.cpp; docs/standalone-shape.md). D3 does the same for 0xa3dd80. Test it as
    tests/sg_resource_class.cpp does: the base part alone at several virtual-base placements, and inside a game-derived
    constructor with the hooks patched over (`shape::CodePatch`). Keep the hook row a constant initializer
    (`&OE_X_Constructor`, not a function call): one dynamic row hides the whole table from matchcheck.
  - **No two sources with one file name in a target.** CMake then names both objects `src/<dir>/X.cpp.obj`, and
    matchcheck (which looks for `X.obj`) loses every recorded match of both files. That is why the class lives in
    src/sg/cSGResourceClass.cpp next to the hook-shaped bodies in src/gz/cSGResource.cpp; name later classes' files so
    they don't collide either (src/sg vs the src/gz bodies of cSceneNode / cResourceNode, if any).
  - **A hooked base part changes what game-derived objects carry**: between a game derived constructor's base-part call
    and its own vtable store (and in its destructor after the base-part destructor) the object carries our vtables;
    every game derived class's own words are untouched. The game's cSGResource vtables are then stored by nothing that
    runs: their slots and thunks are in effect through callers (db/status/cSGResource.jsonl).
  - **Write's eax.** cSGResource's 0xa3ced0 returns the writer's slot 23 answer, and the writer's WriteSerialized
    (0x9c0a60) returns whatever eax the object's Write slot (slot 5) leaves; a derived Write leaves its last writer
    call's answer (cResourceNode 0xa50c00: slot 10's), not 0xa3ced0's. The shared referent interface
    (sg/SGNodeInterfaces.h) declares Write `void`, so our Write slots leave no defined eax. Whether any caller of
    WriteSerialized reads it is not settled (lane OE): check before relying on it, and retype the shared slot (a shared
    fact: full suite) if one does. cSGResource keeps a named `WriteResource` that returns the answer for the 0xa3ced0
    adapter, which game code calls directly.
- **Shared template layouts.** The node templates are used by world-lot, animation (cIObjectV with cBoundedNodeImpl),
  effects and the UI. A layout mistake in N0 shows up in four campaigns; N0's tests cover every instantiation's size
  and vtable.
- **Folded bodies.** Many template slots are `shared_vf_*` across unrelated node families; never hook those
  (CLAUDE.md), and check the family before claiming one.
- **Owner inference** in the large groups (above): sizes move between lanes after the owner check.
- **Inline construction**: some classes are built inside other constructors or getters (the list under Creators); the
  switch must cover those sites too.
- **Per-frame hot path**: DL and TS1 run every frame; an error shows as a wrong frame, not a crash. Device-stream
  comparison is the acceptance, not the smoke test alone.
- **Particles inside the display list**: cDisplayList reaches cTSParticlesGeometry (9.9 KB) by virtual calls; those
  stay original until effects (rendering E2).
- **Node tests, what bit lane NZ** (each one cost a crash or a hang before it was understood):
  - drawfx's Dispatch treats slots 1 and 2 as AddRef / Release (counting `refs`) unless the slot has a handler: a face
    whose slot 1 is something else (cITagExtension's GetTagText) needs `On(1, ...)`.
  - A slot table that is one entry short shifts every later slot's arity: the callee pops the wrong byte count and the
    caller's stack breaks far from the cause. sgfx static_asserts its table sizes and some names; do the same.
  - Slots with a hidden out (GetChildren 41 / 42, the transforms 53 / 54) must write it in a fake: the tree propagation
    0xa39820 iterates the cChildRange it gets. sgfx's node fake writes all four (its transforms are distinct per id,
    so a world transform that skips its parent shows under a fake parent: a pilot mutant survived until it did).
  - Flag bit 1 marks a bounded node: the propagation 0xa39820 calls its slot 69 (the holder getter, beyond the
    composition family's 62) and, when the holder is non-null, the holder's slot 79 with the node (slot 78 without
    arguments under flag 6). Don't set it on a plain composition node; a bounded node's holder fake needs 80 slots.
    The other propagation, 0xa39920, calls slot 95 (the brief said 96; 0x17c / 4) on its second argument when that is
    non-null: the tests' root lookup (slot 32 of the node) is null, so it does not run.
  - Slot tables are easy to miscount: a cILinear3 table with two entries too many put "IntersectsBoundIn" at slot 20 and
    the original called a null slot (`exception at 0x0 outside the original`). Build long tables with a constexpr
    function that fills unsettled entries and sets the few used slots by index.
  - The refresh 0xa39b70 allocates its table in a function-local static behind a thread-safe-static guard: without
    `RefreshScope` the first bounded-node query that finds flag 12 set dies of heap corruption later, in unrelated code.
  - The behaviour's event manager cell (0x10f5f98) must hold a manager: when it is null the original asks the framework
    service, which the harness has not set up. The node event registry 0x263f30 is a thread-safe static: place it
    (`sgfx::RegistryScope`) or the original's first use corrupts the heap.
  - A clone context fake that answers one node for every source makes that node its own child under mode 1 (the
    Impl's CloneInto 0xa384f0 asks it for each child): the run hangs.
  - Freshly made nodes (clones and their children) must be named (`drawfx::AddRange`) before their pointers are noted.
- **NaN payloads follow operand order** (lane PC): when both operands of an SSE add, multiply or subtract are NaNs the
  result is the first one, quieted; MSVC may swap the operands of + and *, and a float returned from a non-inlined
  function is combined on the x87 stack, where the NaN with the larger significand wins. Frame and box maths that must
  match bit for bit with two NaNs computes plainly and, only when the result is a NaN, again with each operation's
  first operand spelled out (src/compgeom/Frames.h `AddInOrder`, Frames.cpp `Ordered`). Tests with up to two NaNs per
  case find this; one NaN per case never does.
- **x87 precision control** (lane PJ): the game's D3D9 device is created without D3DCREATE_FPU_PRESERVE, so the
  device thread's x87 can run at 24-bit while the harness runs at 53. Our SSE2 code is unaffected; the original's
  x87 chains (values kept on the x87 stack, or double arithmetic) round differently, and so must any emulation of them
  in doubles: use `x87::Rounded` (src/misc/X87.h) after each operation. Test such functions at both precisions
  (`difftest::X87Precision`, or the whole suite with `TS2_X87_PC=24`; docs/lane/test/floats.md). And check our own .obj:
  MSVC does x87 arithmetic on values returned in st(0) even under /arch:SSE2 (docs/lane/test/floats.md, same section).
