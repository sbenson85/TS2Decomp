# Scenegraph classes: cShape, behaviour event registries, shape refs, cDisplayList

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
One `##` section per class or class family; read the section of the class you work on.

## cShape

### H1a result: cShape, structure and read path (lane RY, 2026-11-01)

- **Ours:** `nGZSceneGraph::cShape` (src/sg/cShape.h/.cpp), its four vtables built by the compiler: cSGResource face
  +0, node face +0x2c (cIShape, slots 0-60), persist face +0x34, the virtual base. It is `cSGResource` plus
  `cReferentNodeT<cIShape, cShapeBehaviorTraits>`, size 0x9c. Members (struct `cShapeLayout` in Ghidra): parts +0x4c
  (0x20 each), bindings +0x58 (a map from subset to material, group mask and word), the five first-part words +0x60,
  the level deque +0x74, the part names +0x88 ((cell, level) pairs, 8 bytes each). Ported: the factory 0xa5d3b0
  (hooked, 32 bytes), constructor 0xa5bd40, destructor 0xa5c140, QueryInterface 0xa5e4f0, Clone 0xa5d070 and
  CopyContentTo 0xa5d8a0, IsKindOf 0xa5f9f0, the object-name helper 0xa5d470, Read 0xa5e580 (versions 3-8), GetTypeInfo
  0xa5fb00 and Write 0xa5fef0. The bodies the factory hook stops reaching are in effect through callers (trap
  `Hooks.nGZSceneGraph_cShape_Create=1`, from callers.py).
- **Still the game's** (OriginalFunction, listed in `original_calls`): the cIShape slots 34-48, 51-57, 59 and 60, and
  OnEvent 0xa5d710. Read's helpers: 0xae7340 (resource-key lookup), 0xa5c840 (the one-part name step), 0xa5e280 ->
  0xa5de40 -> 0xa5fa10 (choosing the level), 0xa5fbb0 (binding the parts' materials, also used by Copy), and the
  registry 0xa5f010. Slots 49/50 (0xa5d420) and 58 (0xa5e170) go through SGShapeGeometry's hooked bodies.
- **render_object:** `{0xfc6eb1f7, &NotOursYet<0xa5d3b0>}` can become
  `reinterpret_cast<Factory>(&nGZSceneGraph::cShape::Create)` (the cMaterialDefinition row's form). The class uses the
  original's statics (the type-info cells 0x10f6324 and 0x10f6310/14, the event registry 0x10f8fcc, the allocator cache
  0x10c95d4), and the OriginalFunction bodies above still count against the NOIMAGE gate until H1b.
- **Tests** (tests/sg_shape.cpp): `SG_Shape_Factory` (8 seeds: words, counts, QueryInterface and IsKindOf over ten
  iids, type info), `SG_Shape_Parts` (64 seeds: parts through slots 41/42 and the binding slots, Clone in three modes,
  Write) and `SG_Shape_Persist` (128 seeds: Read through either face on streams the test builds, versions 3-8, by
  name or by reference, then Write and Clone). Both sides run the image's slot bodies on our object.
- **Allocator fake:** Read reaches a GZServiceString (0xa5e280's "systemSpecifiedPreferredLOD"), and without a service
  that falls back to the image's allocator path and corrupts the harness heap (0xc0000374). The test plants a fake
  allocator (slots 3 alloc, 4 free) at the cache 0x10c95d4 with the guard 0x10c95d8 set.
- **Original bug, avoided by the tests and not reproduced:** with two or more parts, 0xa5fa10 looks the chosen level
  up through 0xa5db60. That lookup returns end() when no part has the level, and the code then reads end()+4 (fault at
  0xa5fa52). The level comes from 0xa5de40, which picks among the part names' levels. So reading into a shape that
  already has parts, mixing by-name and by-reference parts, or reading two or more unnamed reference parts crashes
  the game's Read. Game files don't do this (one fresh shape per load), and our Read leaves it to the same helpers.
- **Part-name copies:** Read pushes each name as the original does: the opened cell, a (cell, level) pair, push_back's
  copy, then the vector's. That is three handle counts up and three down per name. The string-pool call order is part
  of the comparison, so a copy fewer shows up as a diff.

#### H1b plan: the render-facing slots

Port the remaining slots through the same tests (add cases rather than new worlds). Sizes in bytes:

| Slot | RVA | Size | Role (tentative) |
|------|-----|------|------------------|
| 34 BindMaterial | a5f5b0 | 107 | subset -> material binding (Read's material step) |
| 35 | a5f620 | 227 | binding lookup by subset |
| 36 AddRenderGroup | a5cad0 | 49 | |
| 37 SetRenderGroupMask | a5cb10 | 102 | -1 is all groups |
| 38, 39 | a5f180, a5f1c0 | 49, 104 | |
| 40 SetSubsetWord | a5f7d0 | 100 | binding +0x1c |
| 41 AddPart | a5c520 | 463 | |
| 42 RemovePart | a5f230 | 362 | |
| 43 | a5dd50 | 231 | |
| 44 UpdateLods | a5efe0 | 43 | 0xa5e280 -> 0xa5de40 -> 0xa5fa10 |
| 45 | a5d9c0 | 196 | |
| 46 | a5c6f0 | 326 | six arguments |
| 47, 48 | a5d430 | 50 | one body |
| 51 | a5f540 | 112 | the levels |
| 52 | a5d7f0 | 161 | returns out |
| 53 MaterialNameOf | a5cfd0 | 150 | null without one |
| 54 | a5f840 | 426 | returns out |
| 55, 56, 57 | a5e1d0, a5dca0, a5dc60 | 67, 165, 63 | |
| 59, 60 | a5d590, a5d4f0 | 312, 147 | |
| OnEvent | a5d710 | 209 | registry 0xa5f010 (216) |

Callees: a5fbb0 BindPartMaterials 814, a5c840 630, a5e280 PreferredLod 491, a5dfa0 460, a5af90 349, a5de40
ChooseNamedLod 346, a5db60 FindPartRange 247, a5c350 241, a5fa10 KeepLodPart 206, a5daa0 172, a5f710 162, a5c090
155, a34370 145, a5e470 102, a5c1f0 44, a5bea0 25. That makes about 5.4 KB of slots and 4.3 KB of callees.
Do the binding slots (34-40) together with 0xa5fbb0 first, then parts and levels (41-46, 0xa5c520 / 0xa5f230 /
0xa5e280 / 0xa5de40 / 0xa5fa10). Whether our 0xa5fa10 keeps the end()+4 read needs a decision (`// ORIGINAL-BUG:`
if kept, input never reaches it from game files). Lessons from the fakes: declare every slot an original calls with
its arity (undeclared slots unbalance the stack and crash somewhere unrelated later); QueryInterface for 0xfb859324
answers uncounted; any test that reaches a GZServiceString needs the allocator cache.

### H1b result: cShape, binding slots and small readers (lane SB, 2026-11-01), partial
Ours now (tests/sg_shape.cpp, SG_Shape_Parts / Persist): slots 34 and 36-40 (binding, render-group mask set / remove /
clear, bounds), BindPartMaterials 0xa5fbb0 (whole, with the subset binding 0xa5f710), 47 and 48 (0xa5d430), 52 (0xa5d7f0),
55 (0xa5e1d0), 56 (0xa5dca0, the levels vector) and FindPartRange 0xa5db60. Left on OriginalFunction: 35 (0xa5f620, needs a
subset-name iterator fake), 41 AddPart 0xa5c520, 42 RemovePart 0xa5f230, 43 0xa5dd50, 44 UpdateLods and its chain (0xa5e280,
0xa5de40, 0xa5fa10, 0xa5c840), 45 0xa5d9c0, 46 0xa5c6f0, 51 0xa5f540, 53 0xa5cfd0, 54 0xa5f840, 57 0xa5dc60, 59 0xa5d590,
60 0xa5d4f0 and OnEvent 0xa5d710.
- **Facts:** BindPartMaterials takes the shape at +0 (the face slots take +0x2c). The handle Assign releases the old index
  unconditionally, the destructor only when it is not -1. Material manager slots 19 FindOrLoad, 20 AddRefIndex, 21
  ReleaseIndex, 33 GetInfo. Slot 52's last word is word 3 of the first part's slot-49 record; slot 55 counts the
  none-cell too (0xaeb710 always calls the string pool). Slot 51 resizes mLods to the count and copies the words in.
  OnEvent: type 0x1d05597b fires 0xdd041f30, the material-bindings-updated body (id 0x3d44b140, flag 1), then 0xedf79966;
  type -0x644dbd7e runs BindPartMaterials.
- **Test lessons:** allocation inside the original goes through the game's allocator fake (#762): any container the original
  grows must be reserved up front on the test side (slot 56), and a deque (slot 51) can't be, so slot 51 needs the
  allocator fake routed to the toolchain's before it can be compared.
- **Gaps:** the LOD auto-bind and groups-cleared mutants of BindPartMaterials survive until AddPart is ours (the original
  AddPart runs the original BindPartMaterials); the event argument needs a listener fake. 0xa5fbb0 is status `mapped` until
  0xa5c520, 0xa5f230 and 0xa5d710 are ours (they call it at its RVA).
- **Decision kept for the rest:** reproduce 0xa5fa10's end()+4 read through 0xa5db60 with `// ORIGINAL-BUG:`; tests avoid it.

### H1b part 2 result: AddPart and RemovePart (lane SC, 2026-11-01), partial

- **Ours:** slot 41 AddPart (0xa5c520) and slot 42 RemovePart (0xa5f230), with the part machinery they use: the
  insertion sort of 0xa5b600 (up to 32 parts; more fall back to `std::sort`, whose moves differ but whose result is
  the same since levels are unique), the ShapePart copy, move and destructor (0xa5bbb0, 0xa5c090) and the vector
  growth. Bodies only our vtable reaches need no hook. The call order is the test: the copy constructor AddRefs the
  object before it copies the materials; move assignment AddRefs the new object then Releases the old (only when
  different); the destructor frees groups, then materials, then Releases the object. A plain `std::vector` and
  `std::sort` port logs different AddRef/Release orders and fails SG_Shape_Parts/Persist at once.
- **Passing:** SG_Shape_Factory, SG_Shape_Parts (64 seeds), SG_Shape_Persist (128 seeds), shapes with 0-3 parts.
- **Not done (still the game's bodies, in `original_calls`):** the level chain (UpdateLods slot 44 0xa5efe0, slot 43
  0xa5dd50, and 0xa5c840 / 0xa5e280 / 0xa5de40 / 0xa5fa10 with the end()+4 read to mark `// ORIGINAL-BUG:`), OnEvent
  0xa5d710, slots 35, 45, 46, 51, 53, 54, 57, 59, 60. The level chain was read through (preferred level from a
  preferences-service property cached in statics 0x10f6310/0x10f6314, a named-part pass, a keep-part pass); the
  statics need the thread-safe-init pattern of src/app/AppDebugger.cpp and the tests need fakes for the preferences
  service, the level cell and part-name resolution.
- **BindPartMaterials (0xa5fbb0)** stays `mapped`: OnEvent still calls it at its RVA, so it is not yet in effect
  through callers. Its "no upper LOD" and "groups kept" survivors can be rerun once OnEvent is ours.

### H1b part 3 result: OnEvent, test fixes (lane SD, 2026-11-01), partial

- **Ours:** OnEvent (0xa5d710): the behaviour's, then on the subordinate-list event 0x1d05597b the three listener
  notifications (null event, cMaterialBindingsUpdated with flag 1, null event) and on 0x9bb24282 BindPartMaterials.
  BindPartMaterials (0xa5fbb0) has no image caller left (callers.py), so it, AddPart and RemovePart are `verified` in effect
  through callers.
- **Tests:** SG_Shape_Parts slot 56 (0xa5dca0) uses a vector on the game heap with no reserve under `svcfx::AllocatorScope`;
  registry bits of 16 and up are handed out (a `& 0x0f` mutant dies); listener fakes are connected to shapes and compare the
  bodies of the three notifications (the three padding bytes of the materials-updated body are uninitialised in the
  original, so size and flag are compared). Mutants killed: flag 0, first or last notification dropped, no rebind, no base
  call, adding/removing/added/removed notifications dropped, no upper LOD, groups kept, group mask 0x0f.
- **The FreeInternal crash:** not reproduced. Cause found in our source: slot 56's growth of the caller's vector went to
  RZMemory while the original grows it through the allocator service, and the test's fake service sat on operator
  new/delete, so a block crossed heaps on the free. The slot now allocates and frees through
  `as2::AllocateViaAllocatorService` / `FreeViaAllocatorService`, and the test's fake service allocates from RZMemory like
  the game's.
- **Not done (still the game's bodies, in `original_calls`):** the level chain (0xa5efe0 slot 44, 0xa5dd50 slot 43, 0xa5c840,
  0xa5e280, 0xa5de40, 0xa5fa10, plus 0xa5dfa0 and 0xa5e470 which they call), slots 35, 45, 46, 51, 53, 54, 57, 59, 60.
  Read for the next lane: 0xa5e280 asks the framework for the preferences service, property "systemSpecifiedPreferredLOD",
  with a fallback cached in statics 0x10f6310/0x10f6314 (thread-safe init, AppDebugger.cpp pattern); 0xa5c840 is the
  heaviest (string formatting, level deque iteration at +0x74/+0x80/+0x84, pushes (cell, level) to the part names).
  The preferences fake (PrefsProperty, w.preferredLod), ManagerGet and the allocator fake already exist in the test.

### H1b part 4 result: the level chain, slots 43/44/51/53/57 (lane SF, 2026-11-01), partial

- **Ours (verified, in effect through callers):** UpdateLods slot 44 (0xa5efe0), slot 43 (0xa5dd50), ChooseNamedLod
  (0xa5de40), KeepLodPart (0xa5fa10), LoadNamedPart (0xa5dfa0), the name touch (0xa5e470), the single-part level names
  (0xa5c840), slot 51 (0xa5f540), slot 53 (0xa5cfd0) and slot 57 (0xa5dc60 with 0xa5daa0 inlined). 0xae7340 is ours now
  (`ResolveResourceName`). PreferredLod (0xa5e280) is `reimplemented` only: slot 46 (0xa5c6f0, still original) calls it.
  Its fallback statics 0x10f6310/0x10f6314 are `TS2_OWNED_STATIC`s with the MSVC thread-safe init; the test never takes
  the init path (the guard stays at INT_MIN with the cell pre-seeded).
- **ORIGINAL-BUG:** 0xa5fa10 reads the object of the word after the last part when the level has no part (`end()+4`,
  0xa5fa52). Reproduced and marked in src; the tests only run the chain when every part name's level has a part
  (`SafeToUpdate` in tests/sg_shape.cpp), so the faulting case is not exercised (the status note says so).
- **Tests:** SG_Shape_Parts operate cases 20-24 (slots 43, 44, 51, 53, 57), a fallback-object fake for 0xa5e280's cached
  service, and SG_Shape_Persist `AfterRead` (the same slots on a shape the stream has filled, which is where parts have
  names). Preferred levels of 0..3, 7, 15; stream levels include 30, 31, 40.
- **Mutants (19, all killed):** fallback -1 mapping, search compare, step-back test, drop choice, bounds-copy condition, size
  guard, slot 51 resize, slot 57 step-back, slot 43 and 44 names guards, level bound 0x1f, no second key, no name touch,
  slot 43 no release, no AddPart. Four survived the first test set (slot 57 step-back, the two `> 1` guards, bound 0x1f)
  because the Operate shapes have no part names and the stream levels never held 31; AfterRead and the added levels killed them.
- **Not done (still `OriginalFunction`):** slots 35 (0xa5f620; needs a subset-name iterator fake), 45 (0xa5d9c0, calls
  0xaeaf30), 46 (0xa5c6f0), 54 (0xa5f840), 59 (0xa5d590), 60 (0xa5d4f0), the event registry 0xa5f010, and the name
  formatter 0xaed160 inside 0xa5c840. Slots 46/54/59 were not read.

### H1b part 5 result: slots 46/35/59/60, the name formatter (lane SG, 2026-11-01), partial

- **Ours (verified, in effect through callers):** slot 46 (0xa5c6f0: the shown part's render, materials and groups to a
  sink's slot 28, then the two position words moved on by the first part info), slot 60 (0xa5d4f0) and slot 59
  (0xa5d590) (a box grown by the first part's usable bounds boxes; 59 carries each by its index's rigid transform),
  slot 35 (0xa5f620: BindMaterial per subset name through the part's subset-name iterators), the name formatter
  0xaed160 (`FormatLodName`; only caller 0xa5c840), PartToShow (0xa5daa0) and PreferredLod (0xa5e280, now verified: its
  last caller, slot 46, is ours). 0xa5c840 has no original calls left.
- **Tests:** SG_Shape_Parts cases 25-28 (slots 60, 59, 46, 35) with fakes for the part object's slots 30 and 42, the
  subset-name iterators, the bounds record (slot 49) and the sink; SG_Shape_Persist covers the formatter through
  single-part streams.
- **Mutants:** 15 first set (14 killed; "46 posA uses word 0" survived until the position words were made nonzero more
  often), 3 rerun, all killed.
- **original_calls left in cShape.cpp:** 0xa5d9c0 (slot 45), 0xa5f840 (slot 54) and the event registry 0xa5f010. So cShape.cpp
  still calls originals; nothing here is complete.
- **Whose is 0xa5f010:** the shape behaviour type's (the `cAbstractBehaviorTypeT<cIShape>` registry methods, map 0x10f6318),
  not cShape's; it depends on 0xa59480 and 0xa480c0, which are not ported. Left.
- **Left and why:** slot 45 needs 0xaeaf30 (material manager singleton 0xae8900, an iterator and a map find) plus
  GetCachedQueriedObject fakes. Slot 54 needs a new iterator class family (pool objects 0xa5bea0 / 0xa5c1f0) for the
  binding-range iterators. The dead static 0x10f6308 / guard 0x10f630c that slot 46 writes is skipped (nothing reads it).

### H1b part 6 result: slots 45 and 54, the subset-binding iterator (lane SH, 2026-11-01)

- **Ours (verified):** slot 45 (0xa5d9c0, `PrepareSubsetVariants`: for each part, each material whose subset is bound
  to the asked subset, or every material when the subset is null, asks for its draw variants), its only callee
  0xaeaf30 (ported as the free function `RequestDrawVariants`, not a class: its only caller is slot 45; it walks the
  material's variant iterators from slot 35, builds a key from the render element's format index (`& 0x7f) << 4` and
  flag byte +0x34, checks IsSupported when the record's first word is set, then GetVariant on the material manager
  0xae8900; the std::_Tree find 0x1463b0 is our `std::map::find`), slot 54 (0xa5f840, `GetSubsetBindings`: an
  equal_range over mBindings for a name, or the whole map for a null name, as two pool iterators), and the iterator
  class `cSubsetBindingIterator` (vtable 0xe6f6d8: ctor 0xa5bea0, copy 0xa5be80, dtor 0xa5c1e0, deleting dtor
  0xa5c4e0, pool new/delete 0xa5c1f0 / 0xa5c220 on cRZFastFixedAllocator2<0xc> 0x10f62f0, Clone 0xa5d0f0, Get 0xa5d1e0;
  QI accepts riid 1 only, Next/Prev step the map node). All in effect through callers (vtables 0xe6f54c and 0xe6f6d8
  are referenced only from our cShape). The name-cell helper 0xaed300 (`MakeNameCell`: an empty or null name gives
  0xffffffff, otherwise the cell opens the word) has about 20 outside callers, so it is **hooked**.
- **cShape is complete apart from 0xa5f010** (the behaviour type's event registry, not cShape's; left).
- **Slot 45's result:** the original leaves eax from the last step: the last part's material count when there are
  parts, 0 on the early outs (null subset with no parts, unbound subset), and whatever Close/Reset left otherwise
  (undefined). Ours returns the defined values; the test notes the result only where it is defined.
- **Tests:** SG_Shape_Parts and SG_Shape_Persist cases 30 (slot 45 over random subsets: bound, unbound, empty, null)
  and 31 (slot 54: range, QI riids 1/2/other and null out, AddRef/Release, forward walk with Get, Clone of the end and
  a backward walk, then the pool's live count); new SG_Shape_NameCell (0xaed300 against ours over null, empty, known
  and fresh names). Fakes: render element format and flags, the material's variant iterators and records, and a
  `BindingPool` that points the pool's current page at a test arena.
- **Mutants:** 17 (variant key, IsSupported, cursor, GetVariant; slot 45 filters and result; slot 54 bounds, cursor
  count, order; the empty name cell; iterator Get, Prev, Clone, QI, Release), all killed on the first run.

## Behaviour event registries (shape, object graph, lights, nodes, builders, TSSG)

### H1b part 7 result: the shape behaviour's event registry (lane SK, 2026-11-01)

- **Ours (verified):** 0xa5f010 (`cShapeBehaviorTraits::RegistryFor(id, attribute)`, cdecl, 216 bytes) and its holder
  0xa59480 (folded into it). Hooked: the cAbstractBehaviorTypeT<cIShape> template slots 0xa5cba0, 0xa5ce10 and 0xa5e230
  still call it. The map is a function-local static `std::optional<cEventAttributeMap>` built on first use.
- **What the first-use build is:** the holder runs 0x2570a0's work (the base events into 0x10c94f4, the connection and
  subordinates events into the object-graph registry 0x10cc9f4), gives the parent's shared map (0x3a5d00, map 0x10da02c)
  the record 0xdd041f30 (image data 0x106ba08), then 0xa5f010 copies that shared map (0xa480c0 is `0x3a5d00(0)`) and the
  holder stores four shape events: 0x9bb24282 (record 0x106ba50, last word 4), 0x2a7e3a48 (0x106ba68, last word 0xc),
  0x3d44b140 (0x106ba20) and 0xedf79966 (0x106ba38). An id other than 0 stores the passed record under that id; every
  call returns the same map.
- **0xa480c0 stays the game's** (65 bytes): 0xa49210 (another registry) calls it too. Not folded, not hooked.
- **cShape's remaining original calls** are what the first-use build reaches: 0x3a5d00 (the simple lights' shared map,
  also used by the fog and draw-state lights) and 0x264010 (the object graph's registry). Create's entry lists exactly
  those two.
- **Test:** SG_Shape_Registry, 600 seeds of 1-6 calls; the original side starts from the state the build leaves (the
  harness cannot run the thread-safe static init), ours from nothing. Four registries compared after every call.
  The existing sg_shape tests now stand ours in over 0xa5f010 (`shape::StandIn` with `pdfx::StandRegistry`).
- **Mutants (5, all killed on the first run):** a shape event id changed; the last word 4 changed to 5; the
  id-storing step disabled; the 0x2a7e3a48 record taken from the wrong image record; the 0xdd041f30 parent record skipped.

### H1b part 8 result: the object-graph and shared light event registries (lane SL, 2026-11-01)

- **Ours (verified):** 0x264010 (`cObjectGraphBehaviorTraits::RegistryFor`, src/sg/cObjectGraphNodeImpl.cpp, 216 bytes) with
  its holder 0x255910 folded in and its id-0 form 0x25f030 (also called by the node registry 0x263f30, so it stays original; only compared here); 0x3a5d00
  (`cSimpleLightBehaviorTraits::RegistryFor`, src/sg/cLinearFogLight.cpp, 216 bytes) with its holders 0x3a3e60 and 0x3a4090
  folded in, and its id-0 form 0xa480c0 (65 bytes, hooked: the standard lights' registry 0xa49210 and the holder 0xa457f0 still
  reach it). Hooked: 0x264010, 0x3a5d00, 0xa480c0 (the game's template slots, holders and registries call them).
- **What they are:** both are function-local static maps built on first use. The object-graph map is a copy of the base
  registry (after the base events) plus the connection (0x7b54c99c, record 0xff832c) and subordinates (0x1d05597b, 0xff8344)
  events. The shared map ("simple light" registry: cAbstractBehaviorTypeT<cILight>, the parent of the standard lights' and the
  shape's) is a copy of the object-graph map plus 0xdd041f30 (record 0x100b6e8; the shape's holder and 0xa457f0 store their
  own records under the same id later). A non-zero id stores the passed record. The holders' small objects (0x10cca20,
  0x10da040) are read by nothing.
- **Callers switched to ours:** cShape.cpp, cGeometryNodeClass.cpp and cLinearFogLight.cpp no longer name 0x3a5d00 / 0x264010
  (cShape's, cGeometryNode's and the lights' original_calls for them are gone). 0xa49210 (the standard lights' registry, its
  holder 0xa457f0) stays the game's: next candidate, with cStandardLight's `StandardLightEventRegistry`.
- **Test:** tests/sg_event_registries.cpp, SG_ObjectGraph_Registry and SG_SimpleLight_Registry, 600 seeds of 1-6 calls each; the
  original side starts from the state its first-use build leaves (the thread-safe static cannot run in the harness), made with
  the real 0x1464f0 / 0x2570a0 / 0x3a4090; 0x25f030 and 0xa480c0 called on the original side must return the same map.
  The older registry tests (sg_shape_registry, sg_geometry_node_registry, sg_lights_fog_drawstate) now stand ours in over
  0x264010 / 0x3a5d00 on both sides over the planted maps.

### H1b part 9 result: the node, light, builder and TSSG event registries (lane SM, 2026-11-01)

- **Ported (each beside its class, hooked, its holder folded in as first-use code):** 0x263f30 (composition tree node, holder
  0x255860), 0x2640f0 (transform node, holder 0x2559c0), 0xa49210 (standard light, holder 0xa457f0), 0xa453a0 (geometry
  builder, holder 0xa44a20), 0x253de0 (nTSSG::cTSSGSystem, holder 0x2455e0). All five are function-local static maps built on
  first use as a copy of the parent's map plus their own records (0xff835c/0xff8374, 0xff838c/0xff83d4/0xff83a4/0xff83bc,
  0x106acf8 on top of the simple-light map, 0x106ab4c, 0xff7890/0xff78a8 with the last word 4).
- **Left original on purpose:** 0x2570a0, 0x257030, 0x257110 (base+object-graph, +node, +transform event sets): other game
  holders still call them, so ours repeats their work in `RegisterEvents()` helpers rather than hooking them. 0x25f030 stays
  original too (other callers).
- **Callers switched:** `StandardLightEventRegistry`, the builder's `Registry()` and the TSSG system's readers call ours; the
  five RVAs are gone from every `original_calls`.
- **Test:** tests/sg_event_registries.cpp, SG_CompositionTree_Registry, SG_TransformNode_Registry, SG_StandardLight_Registry,
  SG_GeometryBuilder_Registry, SG_TSSGSystem_Registry (600 seeds, the maps compared after every call; mutants: record swapped,
  id store skipped, parent copy skipped: all killed). tests/sgfx.h `RegistryScope` now also stands ours in over 0x263f30,
  0xa49210 and 0x2640f0 on both sides.
- **Not ported:** the other holders' registries (see the report); 0xaeb710 looked like a string-pool cell constructor, not a
  registry.
- **render_object gate (before -> after):** 149 -> 159 image references. Original functions 48 -> 46 (11617 -> 11185 bytes);
  address data 79 -> 91 (the registries' records at 0xff7890.. / 0x106ab4c.. are read from the image until they get owned
  statics); vtables 21 unchanged. Moving those record tables into owned statics removes the 12.

## cShapeRefNode / cShapeRefNodeT / cScreenShapeRef

### H2: cShapeRefNode (lane SN, 2026-11-01)

The node a CRES's shape reference makes (director factory 0xa55270): 0xd0 bytes, cShapeRefNodeT over
cRenderableNodeT / cBoundedNodeT / cTransformNodeT / cCompositionTreeNodeT / cObjectGraphNodeT, Impl
cShapeRefNodeImpl (0xc4, from +0xc, derived from cRenderableNodeImpl). Vtables 0xe6ef70 (101 slots) and the +8
persist face 0xe6f108 (7). Ours: src/sg/cShapeRefNode.h/.cpp, src/sg/SGRenderableTemplates.h (the renderable
level, reusable for the viewer and light references and cTSParticlesRenderable).

#### The slot map

- **Template bodies we already own (reused through SGNodeTemplates.h / SGRenderableTemplates.h; all shared_vf, so
  ours only in our vtable, never hooked):** 1, 11, 16-24, 26-29, 31-49, 52-59, 61-69, 76-81, 84-90, 98 and face 1 / 6.
  The renderable level (0 via 0xa58020, 77-81, 84-86) is new in this lane; 87-90 are one-line shared constants
  (GetRefKind 2 and three zero/false returns).
- **shared_vf bodies never to hook:** every one in the list above (0xa58000, slot 98, is also cTSCatalog's
  GetTerrainBrushCount). The status file names none of them.
- **cShapeRefNode's own bodies:** 0, 2-10, 12-15, 25, 30/50, 51, 60, 70-75, 82, 83, 91-97, 99, 100, face 0 and 2-5,
  plus their Impl bodies (sizes): OnEvent 0xa560f0 (175), OnQuery 0xa561a0 (71), SetAttribute 0xa575a0 (1492),
  GetAttribute 0xa56b00 (396), slot 51's 0xa55830 (1690), slot 60's 0xa572f0 (677), the bounds and hit tests
  0xa569e0 / 0xa56930 / 0xa56230 / 0xa564b0 / 0xa56720 (275 / 172 / 637 / 618 / 519), Draw 0xa555d0 (370), slot 83's
  0xa55430 (403), AddShape 0xa55750 (223), RemoveShape 0xa570f0 (293), 0xa561f0 (61), Read 0xa56c90 (1115),
  GetTypeInfo 0xa57240 (172), Write 0xa57b80 (361), CloneInto 0xa57d00 (220) with 0xa53aa0 (584) and 0xa580f0 (1198),
  the material pass 0xa589a0 (2417) and 0xa59340 (89), the behaviour's 0xa54990 (617), 0xa55f00 (491), 0xa55030 (118),
  0xa552f0, 0xa55230, 0xa58850, and the registry 0xa585a0 (216) with its holder 0xa53800 (671). About 16.5 KB.

#### The finding that shapes the plan: cScreenShapeRef shares the vtable

cScreenShapeRef (vtables 0xe91708 / 0xe918a0, built by 0xc09820: operator new 0xd0, the game's constructor 0xa541e0,
then its own vtables) has every cShapeRefNode slot but 70 (0x144910 for 0xa57cf0), the deleting destructor 0xa54880
included. The game's Clone 0xa54ec0 (in both vtables) builds game cShapeRefNodes. So hooking the factory makes only
the factory's nodes ours; every body above stays live through cScreenShapeRef and the game's clones, and none can be
"in effect through callers". Part 1 therefore records one verified entry (Create, hooked) and the rest `mapped`
with their tests. To make the class count, the next lane hooks, as in-place Construct / Destruct (the pattern of
src/hook/tables/cBoundedNodeImpl.cpp): the constructor 0xa541e0 (cScreenShapeRef then lays its vtables over our
layout, which matches word for word), the destructors 0xa543d0 / 0xa544f0, and the shape-ref-only bodies the two
vtables share (each referenced only by the shape-ref family: check with `tools/callers.py`). Clone 0xa54ec0 (240
bytes, both vtables only) is hookable once the constructor is.

#### What 0xa589a0 needs

OnEvent's events 0x1d05597b (iid 0x3c6eb1f0, sent by AddShape / RemoveShape) and 0x3d44b140 run 0xa589a0: the
material manager by GetCachedQueriedObject 0xae8900 (cache 0x10f8fcc), each shape's slot 52 (+0xd0), the records at
+0x7c, 0xa580f0, and thread-safe statics at 0x10f62a0..0x10f62bc. A test that adds shapes needs that manager as a
stand-in; part 1's tests plant the shape list instead. Note the ORIGINAL quirk: RemoveShape of a shape not in the
list reads past the records.

#### The remaining work, in lanes (each 10-15 bodies)

| Lane | Bodies | About |
|---|---|---|
| H2b | the constructor / destructor hooks (in-place), Clone 0xa54ec0, AddShape 0xa55750 + 94, RemoveShape 0xa570f0 + 95, OnEvent 0xa560f0 + 3, OnQuery 0xa561a0 + 4, 0xa589a0, 0xa59340, 0xa561f0 + 97 | 4.4 KB; the material-manager stand-in; makes the part 1 bodies count |
| H2c | persist: Read 0xa56c90 + face 3, GetTypeInfo 0xa57240 + face 4, Write 0xa57b80 + face 5, CloneInto 0xa57d00, 0xa53aa0, 0xa580f0 | 3.7 KB; stream-only state checked after a Read |
| H2d | bounds and hits: 0xa569e0, 0xa56930, 0xa56230, 0xa564b0, 0xa56720 and adapters 71-75, 0xa572f0 + 60 | 2.9 KB; the bounded node world (lane PX's fixtures) |
| H2e | Draw 0xa555d0 + 82, 0xa55430 + 83, SetAttribute 0xa575a0 + 7, GetAttribute 0xa56b00 + 10, 0xa55830 + 51, 0xa57220 + 25 | 4.4 KB; the sgfx device world |
| H2f | the behaviour: 5, 6, 8, 9, 12, 13 (0xa54990), 14 (0xa54ea0 / 0xa55f00), 0xa55030, 0xa552f0, the registry 0xa585a0 with 0xa53800 | 2.3 KB; as H1b part 7 (RegistryScope over 0xa585a0) |

#### H2 part 1 result (lane SN, 2026-11-01)

- **Ported:** the layout (node 0xd0, Impl 0xc4, static_asserts), the constructors of every level (0xa541e0,
  0xa54070, 0xa54010, Impl 0xa54200), the destructors (0xa543d0, Impl 0xa544f0, deleting 0xa54880), the factory
  (0xa55270, hooked), QueryInterface (0xa58060, renderable 0xa58020), IsKindOf, Clone 0xa54ec0, Accept 0xa58950,
  slot 70, the shape-list readers 92/93/96/98/99, the cIShapeRefNode accessors and the renderable level. Our own
  vtables; every unported slot forwards to its game body through OriginalFunction.
- **Tests:** tests/sg_shape_ref_node.cpp, SG_ShapeRefNode_Factory (8), _Slots (64 seeds x 24 operations over planted
  shape lists), _Clone (64: modes, contexts, iids). tests/sgfx.h's traversal fake now settles slot 8 (VisitShapeRef).
- **Status:** Create verified (hooked); 14 others mapped with their tests (not in effect, cScreenShapeRef above).
- **Left:** the persist slots (H2c); the destructor with a non-empty list and Add/RemoveShape (H2b, need 0xa589a0's
  world).
- **Mutants:** 26 + 3: 25 killed (the destructor's block free after a strengthening: a block planted at +0xbc). Survivors:
  the Impl destructor's shape releases (equivalent: ~cShapeRefNode has emptied the list) and ~cShapeRefNode's
  front-first order (untested until H2b can destroy a node with shapes).
- **render_object gate (before -> after):** 158 -> 158 distinct references, nothing removed or exposed (original
  functions 45, 11993 bytes; address data 91; vtables 21). render_object does not link the shape-ref node yet: it moves
  when the CRES clone path (N3 part 3) reaches the factory.

#### H2b result (lane SP, 2026-11-01)

- **Hooked:** the constructor 0xa541e0 (in-place `Construct`), the destructors 0xa543d0 / Impl 0xa544f0 (`Destruct`, the
  qualified destructor) and the deleting destructor 0xa54880, Clone 0xa54ec0, and part 1's slot bodies (QueryInterface
  0xa58060, Accept 0xa58950, 92 0xa588e0, 99 0xa55400). Each slot hook runs a one-statement qualified adapter
  (`Hook*`): cScreenShapeRef's vtable 0xe91708 holds these slot RVAs, so in game they run ours on its objects.
- **Ported and hooked:** AddShape 0xa55750 (+ 94 0xa548f0), RemoveShape 0xa570f0 (+ 95 0xa58710), OnEvent 0xa560f0 (+ 3
  0xa55370), OnQuery 0xa561a0 (+ 4 0xa553b0), RebuildMaterialBlock 0xa589a0, RefreshDetailKeys 0xa59340,
  AnyShapeSlot52 0xa561f0 (+ 97 0xa553f0). 0xa589a0's three function-local vectors (0x10f62a0 / b0 / c0) are statics of
  ours. 0xa580f0 (H2c), 0xae7aa0 / 0xae7910 (the root's limits walk) and the detail object 0xaead80 stay the game's
  (OriginalFunction).
- **Tests:** SG_ShapeRefNode_Shapes (64 seeds x 32 operations): the fake material manager in cell 0x10f8fcc, materials,
  binding cursors and the shapes' slot 52 / 54. Every block is noted whole, with pointers as offsets. Nodes are released
  still holding shapes. **The game-shaped route:** in half the seeds of Slots / Clone / Shapes, our nodes are built by
  Construct in fresh memory and get a vtable copy holding the hook replacements, so the adapters and destructor hooks
  run as they do in game. In half of Factory's seeds, 0xa541e0 is run against Construct, in place.
- **Status:** 26 newly verified (the group's 27 all verified). 0xa54070 / 0xa54010 / 0xa54200 are in effect through callers (trap: the Construct hook).
  0xa57cf0 likewise (trap: Construct, Destruct and the slot-100 hook). The folded 0xa58020 counts through our vtables.
  The rest are hooked.
- **Mutants:** 48, all killed after three strengthenings:
  - the stale flags are cleared before half the events (the transform event);
  - the fake material leaves some vector parameters unset (the vector events start zeroed);
  - half the nodes' listener answers query 0x1234 (the slot-4 adapter's behaviour half).

  A fourth strengthening covers in-place construction: 0xa541e0 runs on the original side of Factory. SN's surviving
  front-first removal-order mutant is killed.
- **Not exercised:** a material named by an index list but by no binding (the original reads past its offsets vector; the
  generator keeps bindings a superset).
- **render_object gate (before -> after):** 158 -> 158 distinct references, nothing removed or exposed (original
  functions 45, 11993 bytes). The shape-ref node is still not linked by render_object.

#### H2c / H2d result (lane TB, 2026-11-01)

- **H2c, hooked:** Read 0xa56c90 (+ face 3), GetTypeInfo 0xa57240 (+ face 4), Write 0xa57b80 (+ face 5), CloneInto
  0xa57d00, RebuildMorphs 0xa580f0, MakeMorphName 0xa53aa0 and AllNearZero 0xa54930. SG_ShapeRefNode_Persist round-trips
  streams by version (0x13 colour, 0x15 names, the weights count checked) and compares the stream-only state after a
  Read. 17 of 17 mutants killed.
- **H2d, hooked:** OnContentChanged 0xa572f0 (+ 60 0xa59330), GetBoundBoxIn 0xa569e0 (+ 71 0xa57f60), GetBoundBox
  0xa56930 (+ 72 0xa57f80), IntersectsBound 0xa56230 (+ 73 0xa57de0), IntersectsLinear 0xa564b0 (+ 74 0xa57e00) and
  FirstHitLinear 0xa56720 (+ 75 0xa57f30). Impl +0x88 / +0x94 are the half box and its centre (mHalf / mCentre).
  OnContentChanged fills every block transform with record 0 and then each in-range record. The box grows from
  FLT_MAX through shape slot 60, or through slot 59 (the inverted world and the block's transforms) when the block has
  transforms; an empty box gives half 0 and the world translation as its centre. FirstHit does no box test and asks
  every part. The parts are the level info's word +0x1c. With block transforms each part sits at its own transform
  (min of the info's and the block's counts); otherwise part 0 sits at the cached frame. RigidInvert 0x19cd80 stays
  the game's.
- **H2d test:** SG_ShapeRefNode_Bounds (64 seeds x 40 operations). Fake shapes grow the box (slots 59 / 60, some inside
  out), and fake bounds / linears answer from bit patterns. 11 of 11 mutants killed.
- **Left:** H2e (Draw / attributes), H2f (the behaviour), cShapeRefAttributeNameIterator, the M1a iterators
  0xac95e0-0xacc480 and GetDetailObject 0xaead80. cScreenShapeRef needs no vtable of its own: its vtable 0xe91708 holds
  the template's slot RVAs, so every slot hooked at its RVA runs ours on its objects; only slot 70 differs (0xe918a0).

#### H2e result (lane TD, 2026-11-01)

- **Hooked:** Draw 0xa555d0 (+ 82 0xa548d0), DrawInPass 0xa55430 (+ 83 0xa548b0), SetAttribute 0xa575a0 (+ 7 0xa593a0),
  GetAttribute 0xa56b00 (+ 10 0xa580a0), MakeIterator51 0xa55830 (+ 51 0xa54970) and IsKindOf 0xa57220 (+ 25 0xa58930).
  cShapeRefAttributeNameIterator (src/sg/cShapeRefAttributeNameIterator.*: 0xa541a0, 0xa54160, 0xa54480, 0xa54840,
  0xa54fb0, 0xa550b0, 0xa57f50, 0xa58010, 0xa54920, 0xa550f0), its pool allocate 0xa545e0 and the counted name list
  0xa54740 are ours, in effect through callers (only 0xa55830 and the iterator's Clone build them). The pool free
  0xa54610 stays reachable from unwind code (0xd727xx), so it is not claimed.
- **Facts:** the name pool's object is 0x10f625c, its current-page word at +4. Cursor slot 5 writes a 0x10-byte
  cSubsetBinding. Draw skips the frustum test when the shape flag 0x100 (slot 70's bit) is set or the mask has all
  planes; it updates only the mask's low byte. DrawInPass counts mByteA2 down from 10 after a content change; at 0 it
  checks each shape's rest transforms (composed with the block's first) against the block's and sets the stale flag
  0x10, then parks the counter at 11. The display list's slot 25 0xa9f4c0 stays the game's (the cut).
- **Tests:** SG_ShapeRefNode_Attributes and SG_ShapeRefNode_Draw (64 seeds each). 28 of 28 mutants killed (two after
  strengthening Draw: the 0x100 flag flipped before draws, and a content change followed by eleven 83 calls).
- **For H2f, the registry 0xa585a0:** a function-local static map at 0x10f62d0 (guard 0x10f62d8), copy-constructed on
  first use from the transform registry (0xa57e10 calls 0x2640f0(0, defaults); ours is
  cTransformNodeBehaviorTraits::RegistryFor). It runs the holder 0xa53800 first: a once byte at 0x10f62e0 (guard
  0x10f62e8) and a zeroed 0x14-byte object at 0x10f62e4 that nothing reads. The holder registers the transform events
  (0x257110), then these ten records (id, name, words; the last word for the first four is 8 in the image and the
  holder sets it to 4; the others keep 0xc):
  0x106b76c 0xdd041f30 BoundsUpdated (1, 0x7b256782, 2); 0x106b79c 0x2a7e3a48 HandleGeometryNodeUpdated
  (1, 0x7b256782, 1); 0x106b7cc 0x3d44b140 MaterialBindingsUpdated (1, 0x2c27f3de, 2); 0x106b7e4 0xedf79966
  PartCountUpdated (1, 0x7b256782, 2); 0x106b7fc 0x69c7eb40 MorphWeight (0, 0xbb22dd17, 3); 0x106b814 0x09f5fdb0
  MaterialFloat1 (0, 0xbb22dd17, 3); 0x106b82c 0x09f5fdb6 MaterialFloat2 (0, 0x9b5b3300, 3); 0x106b844 0x09f5fdbc
  MaterialFloat3 (0, 0x7b5b330c, 3); 0x106b85c 0x09f5fdc0 MaterialFloat4 (0, 0x5b5b331a, 3); 0x106b874 0x8c798726
  ShapeColor (1, 0x5b5b331a, 3). The pattern is cShapeBehaviorTraits::RegistryFor (src/sg/cShape.cpp); the test
  pattern is tests/sg_event_registries.cpp, and tests/sg_behavior_copies.cpp already names 0xa585a0 / 0x10f62dc.
- **Left:** H2f whole (behaviour slots 5 0xa58850, 6 0xa55230, 8, 9, 12 0xa57fa0, 13 0xa54990, 14 0xa54ea0 /
  0xa55f00; Release 0xa586e0 / 0xa586e5; face0 0xa58092; the registry and holder above, then the OriginalFunction in
  src/sg/SGBehaviorCopies.cpp and cShapeRefNodeBehaviorTraits::Registry() switched to ours), the M1a iterators
  0xac95e0-0xacc480 and GetDetailObject 0xaead80.

#### H2f result (lane TF, 2026-11-01)

- **Hooked:** NotifyListeners 5 0xa58850, AskListeners 6 0xa55230, GetEventCount 12 0xa57fa0, GetEventIds 13 0xa54990,
  GetEventAttribute 14 0xa54ea0 and the Impl's 0xa55f00, the +8 face's QueryInterface 0xa58092 and Release 0xa586e5
  (`sub ecx,8` thunks: __fastcall static adapters), and the registry 0xa585a0 (cShapeRefNodeBehaviorTraits::RegistryFor,
  the RegistryFor pattern of lanes SE-SR: owned record statics, gMissingRecord for the missing record). The holder
  0xa53800 is folded into RegistryFor, in effect through callers (its only caller is 0xa585a0). 0xa586e0 is a 5-byte
  jump to SV's 0xa58680 (no entry). Slots 8 / 9 (0xa55010 / 0xa550d0) were already verified. SGBehaviorCopies.cpp's
  ShapeRefRegistryFor now calls ours; sgfx::RegistryScope stands 0xa585a0 in on both sides (map 0x10f62d0).
- **Facts:** 0xa55f00 returns the image's missing record 0x106b620 for an unknown event; the morph weight 0x69c7eb40
  gets word 2 = the node's morph count (byte) with or without a block; with a block, MaterialFloat1-4 get word 2 = the
  block's parameter list k's count (0 when the list is null); everything else is the record as found. The registry's
  first use runs 0x257110's work (the node events, then BoneID / BoneTransform / BoneTranslation / BoneOrientation
  through the transform registry), copies the transform map, then stores the ten records listed under H2e.
- **Tests:** SG_ShapeRefNode_Registry (tests/sg_shape_ref_registry.cpp, 600 seeds: the original side planted from the
  state its first-use build leaves, ours built from nothing; the five registries compared after every call) and
  SG_ShapeRefNode_Behavior (64 seeds, through our vtable and the game-shaped route, the face hooks laid in a copy of
  the +8 vtable). Mutants: 22, 20 killed, 1 equivalent (gMissingRecord for DefaultAttribute(): same content), 1 did
  not build (replaced by the slot 5 argument mutant, killed). Killed: registry record words, name, last word, a bone
  event, the node events, id 0 stored, emplace for assign; the Impl's morph count, morph needing a block, list index,
  missing list, missing record's id; slots 5, 6, 12, 13 and 14; the face Release and QueryInterface.
- **Left:** the M1a iterators 0xac95e0-0xacc480 and GetDetailObject 0xaead80 (114 B: when the cell 0x10f9028 is null,
  asks the service object's slot 5 for (0xe5074b6b, 0x25074b4d), keeps slot 9 of the result in the cell, releases the
  reference through 0x1cbd79). Its callers are other lanes' files (cTSSGSystemFrame.cpp, cTSSGSystemMessages.cpp,
  cTSSGSystemSlots.cpp, nTSSGNHoodOccupantManager.cpp, cRenderableNodeImpl.cpp) and tests/sg_renderable_fx.h,
  tests/ts_nhood_sg_manager.cpp and tests/sg_tssg_system_messages.cpp patch the cell or the function on the game's
  side only: switch them to shape::StandIn on both sides with the hook.

## cDisplayList (with cRenderGroupManager and cFrameCache)

### DLa result: cDisplayList's structure and its sort block (lane TQ, 2026-11-02)

cDisplayList is ours: a real class with the game's 0x160-byte layout and its own two vtables
(src/sg/cDisplayList.{h,cpp}, the interface in src/sg/cIDisplayList.h; cSceneGraphSystem.h now includes it instead of
its empty stand-in). The factory 0xaa0e00 is hooked (the COM director's creator for class 0x49d02f15 is its only
reference), so the constructor, destructor and every slot are in effect through it. 50 status entries: 43 verified
(14.5 KB), 7 reimplemented (1.4 KB). The layout is in the header comment.
- **The sort block 0xa9a120-0xa9d420 belongs to the class.** Every reference comes from cDisplayList code or from
  inside the block. It is three MSVC STL sort instantiations: DrawItem with DrawItemOrder, DrawItem with
  DrawItemLayerOrder, and float with less<>.
  - The 15 functions (introsort, insertion, partition, med3, make_heap, pop_heap_hole, and the float guess-median) are
    hooked forwarders to our STL's templates with the class's comparators (src/sg/DisplayListSort.{h,cpp}).
  - Our MSVC 14.40 templates give the same element order as the originals for every input, ties included.
    tests/sg_display_list_sort.cpp (15 tests) compares the sorted bytes and the results on adversarial arrays: ties,
    equal keys, high-bit keys and pointers, +-0 and NaN depths, counts 0-47 and up to 1500, and a small `ideal` to
    force the heap path.
  - Not recorded: 0xa9a120, the Pass vector's destroy range. Its one reference is 0xa9df20, referenced from 0xd75185
    (an EH funclet, original), so it stays open.
- **The comparators** are in cDisplayList.h.
  - DrawItemOrder orders by sort key. Even keys then go by material, geometry and the sub key's low 16 bits; odd keys
    go back to front (a larger depth first).
  - DrawItemLayerOrder: by sort key, then material and sub key; odd keys by layer (descending), then depth
    (ascending).
  - InsertDrawItem 0xaa1290 is a lower-bound insert into the first mSortedCount items. It is hooked, because DLb's
    vf24 still calls it.
- **Constructor 0xa9d460 leaves bytes uninitialised:** pad byte +0x33, +0xe4 and the vectors at +0x140..+0x157. Ours
  zeroes them. The lifecycle test checks that the original leaves them untouched (0xcd) and masks them.
- **Slot return types:**
  - IsDrawing (shared_vf_6175c0, `mov al`) and HasPass (`setne al`) set only al, so they are bool.
  - TakeStats 0xaa2d90 leaves `out` in eax, and GetBufferSizes 0xaa0890 leaves the index pointer there. These are
    declared to return that pointer.
- **Folded getters, no entries here:** IsDrawing shared_vf_6175c0, GetRenderStrategy 0x142870, GetFrame 0x147800
  (their defining classes' groups). The +8 QueryInterface thunk 0xaa2192 has no entry either.
- **Tests:**
  - tests/sg_display_list.cpp: slots, passes, insert, query, config, slot order, and lifecycle. Both sides go through
    their own vtables; ours is read from an object that our constructor built.
  - The world is svcfx fakes: the framework, the graphic-system cache (device or none, readiness drawn), the COM
    director handing out four fake dynamic arrays, and the graphics behaviour's Connect.
  - The lifecycle test runs 400 seeds. Every fourth seed builds through the factories (0xaa0e00 against ours). The
    other seeds build with the constructor on a 0xcd block against placement new. Then up to 11 vtable steps, and
    the deleting destructor 0xa9e580 (slot 48) with flags 1. Compared: the object after every step and every fake
    call.
- **Verified (lane 261226zze completed the remaining 4 settings/lifecycle functions):**
  - Init 0xaa0fd0, Shutdown 0xaa2d10, OpenLog 0xaa07f0, DoMessage 0xaa06c0 (and OnEvent 0xaa0f80 / DeviceChanged 0xaa0eb0 / AddGeometry 0xa9f460) are all verified.
- **DLb, still the image's:**
  - Our vtable forwards slots 21 0xa9fae0, 22 0xaa08b0, 23 0xa9fb40, 24 0xaa0920, 25 0xa9f4c0, 26 0xa9f3c0, 28
    0xa9e700 and 30 0xa9f140 to the originals. They are the constructor entry's original_calls.
  - vf23 DrawViewer returns `uint32_t`: the whole of eax, from the viewer's texture count loop.
  - vf24 and vf28 call the hooked sorts (0xa9cf70, 0xa9d100, 0xa9cc30) and InsertDrawItem. Those are the sorts'
    remaining open references, which is why the sorts stay hooked.
  - The default strategy's constructor 0xa9d450 is called as an original (cDefaultDisplayListRenderStrategy, 8 bytes).
  - Also left for DLb: cRenderGroupManager, the frame cache's 0xa9e3f0, GetRenderGroupRegistry 0xaeb370, and the G0b
    rest.
- Mutants: 20, all killed. They cover the comparators (ties, layer, geometry, depth), the Med3 / ideal / float forwarders, BeginFrame, AllocSlots, FreeSlots, SetPassCount links, TakeStats, RecreateBuffers, the constructor's array order, QI, the insert bound, and the two pointer returns. The Med3 mutant first survived: the test only used spans of at most 6, and it now has spans over 40.

### DLb result, part 1: cRenderGroupManager and the scene slots 21, 22, 25, 26 (lane TT, 2026-11-02)

12 verified, 0 reimplemented-only. The rest of DLb (slots 23, 24, 28, 30 and what they own) is still the image's; see
"DLb, left" below.
- **cRenderGroupManager is ours** (src/sg/cRenderGroupManager.{h,cpp}, 8 entries in db/status/cRenderGroupManager.jsonl).
  - It is the render-group registry: render-group names mapped to layer-mask bits. The first time a name is asked for,
    it gets the next free bit. There are at most 32 names. Names compare without case (_stricmp order in a
    std::map). The constructor registers "Practical" as bit 0.
  - Layout: 0x1c bytes, vtable 0xe7585c, the names by bit in a vector at +8, and the map at +0x14.
  - The factory 0xaa37f0 is hooked. It is the COM director's creator and its only reference, so the class is in effect
    through it.
  - RenderGroupRegistry 0xaeb370 is hooked. It is the scene graph service's slot 7, cached in 0x10f905c.
  - Callers switched to ours: cRenderGroupNameIterator, cRenderableNodeImpl and nTSSGNHoodOccupantManagerMessages.
    Their 0xaeb370 original_calls are gone. tests/sg_renderable_fx.h and tests/ts_nhood_sg_manager.cpp call the
    image's getter on the original side and ours on ours.
  - Test: tests/sg_render_group_manager.cpp. Mutants: 10/10 killed. One of them ("QI no addref") is caught as a hang.
- **Slots 21, 22, 25 and 26 are ours** (src/sg/cDisplayList.cpp). The names are now in cIDisplayList.h.
  - BeginScene 0xa9fae0 (slot 21) calls the device's BeginScene (slot 29), sets drawing, and clears the pass stack.
    With a log open it writes "-----Scene-----\n", "Frame number: ", the frame number (log slot 9) and "\n"
    (g_DescribeNewline 0xd9e644).
  - EndScene 0xaa08b0 (slot 22) clears the stack and the drawing flag. It then resets the device state with flags 8
    (device slot 20, state slot 9) before calling the device's EndScene (slot 30). The log is released when its frame
    count reaches 0, and only if the count was non-zero.
  - DrawNode 0xa9f4c0 (slot 25) appends a node record to the top pass. The vector grows by one when count == size.
    - The record comes from the node's slots: 86 gives the two layer-state words, 88 the frame the node was last
      drawn, and 90 is stamped with this frame. The current flag (+0xc) is set when the node's last frame equals ours.
    - The record also holds the plane mask byte (+0xd), the placement (+0x10) and the bounds (+0x44).
  - AddLightNode 0xa9f3c0 (slot 26) only adds when switch 0 is on. The vector grows when size <= count. It appends
    {node, plane mask byte}.
- **Pass layout names (cDisplayList.h):** these were DLa's "state" fields.
  - NodeRecord is 0x5c bytes.
  - A pass's +0x288 is the current record pointer. It points at the viewer record (+0x2f4).
  - +0x2e4 / +0x2e8 are the node count and std::vector<NodeRecord>.
- **Record growth leaves garbage in two bytes.** 0xa9d420, the original's default construction for vector<NodeRecord>,
  sets only the placement's first word (0x1f) and leaves everything else. The pad bytes at +0xe and +0xf therefore
  keep heap garbage on the original's side. The scene test masks those two bytes. Every other byte is compared.
- **Test sg_display_list_scene** (tests/sg_display_list.cpp, 1500 seeds).
  - The operations are random sequences of BeginScene, EndScene, pushed passes (with preset counts), DrawNode,
    AddLightNode, reconfiguration and frame changes. Both sides go through their own vtables.
  - The world is the svcfx device, the device state and a log fake with text logging. The nodes are three fakes on a
    hand-made vtable, whose slots 86, 88 and 90 log their calls.
  - Compared after every step: the object, each pass's records, and the node states. At the end: every fake call in
    order, and the log's refs.
  - Mutants: see the status notes.
- **The 15 sort hooks stay.** vf24 0xaa0920 and vf28 0xa9e700 are still the image's, and they call 0xa9cf70, 0xa9d100,
  0xa9cc30 and InsertDrawItem 0xaa1290. Once both slots are ours and call our sorts, the 15 sort instantiations
  (0xa9a120-0xa9d420) and InsertDrawItem have no reference left from original code. They can then become in effect
  through callers: drop the hooks and trap them.
- **DLb, left: nothing.** Since part 5 (lane TY) no cDisplayList entry has original_calls: vf28 (part 4), vf30 and the
  default strategy (part 3), the sort hooks (now traps, part 4), the light selection 0xaa0130 and the item log 0xaa1640
  (part 5) are ours. What the display list still reaches in the image is other classes' (the geometry, material,
  shader, light and node interfaces, through their vtables). cDisplayListDynamicRenderStrategy (0x36f220) is a
  different class, not part of this one.

### DLb result, part 2: the view slots 23 and 24 and the frame cache (lane TV, 2026-11-02)

9 verified (7 new, AddGeometry 0xa9f460 moved up from reimplemented, the frame cache's deleting destructor 0xa9e5b0
re-verified by test), in src/sg/cDisplayListDraw.cpp and src/sg/cFrameCache.cpp (cFrameCache moved out of
src/misc/ClassesRound3.* with its two IC entries):
- 0xaa24c0 RenderWithStrategy (strategy BeginPass and Render over the top pass inside `__try`/`__except(1)`),
  0xaa2540 SetupTopPass (the pass reset), 0xaeae00 BuildDrawItem, vf23 DrawViewer 0xa9fb40, vf24 DrawPass 0xaa0920,
  the frame cache's Flip 0xaa2e10 and destructor body 0xa9e3f0. All in effect through callers (our vtable slots; the
  frame cache's body only from the hooked 0xa9e5b0, trap Hooks.nGZSceneGraph_cFrameCache_vf3).
- Facts:
  - DrawViewer returns the pushed pass (a pointer, the whole eax). The texture loop is not bounded by the pass's four
    texture words (ORIGINAL-BUG marked). The viewport rectangle rounds with the 1.5 * 2^23 bias and a tie rule
    (RoundViewport); the holder's QueryInterface hands out the frame cache, which is flipped twice when more than a
    frame behind and released at the end (neither null-checked).
  - The item's word 0 is uninitialised by the builder (the caller's stack): tests mask it.
- Tests (tests/sg_display_list_draw.cpp, world shared with sg_display_list.cpp through tests/sg_display_list_world.h):
  build_item 3000 seeds, pass_helpers 1500, frame_cache 3000, draw 2500 (random sequences of DrawViewer, AddGeometry,
  entries, nodes, light records, DrawPass, reconfiguration and frames on both sides, every viewer, device, strategy,
  material, frame-cache and holder call compared with arguments and order, the pass stack, passes, items, stats and
  refs), and strategy_exception (one-sided).
- **The harness cannot run the original's SEH.** An exception raised under the original 0xaa24c0 kills the test
  process (the original image's frame handlers are not registered with the harness's dispatcher). The exception path
  is tested one-sided: ours raising at the first or second strategy call against the calls the original makes up to
  that point, then returning normally.
- 0xaa1640 is patched to a logging stub on both sides (CodePatch) so the log's call is compared without running it.

### DLb result, part 3: the default render strategy and the lights (lane TW, 2026-11-02)

7 verified, in src/sg/cDefaultDisplayListRenderStrategy.* (new class) and src/sg/cDisplayListScene.cpp:
- cDefaultDisplayListRenderStrategy (8 bytes, a refcount): constructor 0xa9d450, Render slot 4 0xaa2350, the deleting
  destructor 0xa9e560 and the destructor 0xa9e080. Its other slots (QueryInterface, AddRef, Release, BeginPass) are
  ours too, covered by the life test (no status entries of their own).
  In effect through callers: our SetRenderStrategy builds ours, the game's vtable 0xe754e0
  is never installed. Render: the view's handle texture (slot 12) or a reset of 8, the projection, viewport and depth
  range commands, the viewer's slot 104 (GetClearInfo, cViewerClearInfo, colour preset {1,0,0,0}) and Clear with
  `(flags&2 ? 6 : 0) | (flags&1)`, the item count added to the pass's first stat, each item's variant slot 11.
- AddLight slot 30 0xa9f140, its growth 0xaa2890 (GrowLights) and the record constructor 0xa9d320 (inlined into ours).
  LightRecord (0x80: light, node, type, layer state, flag, current, frame, inverse frame) and AmbientRecord (0x10) are
  in cDisplayList.h; Pass::Shows is the pass's layer test (also used by the scene slots).
- Facts:
  - A new light record has only the two frames' first words set (0x1f) by 0xa9d320; AddLight writes the rest except
    the two pad bytes after the current flag (the heap's).
  - GrowLights rebases the current-light list when the block moves: `((p - old) & ~0x7f) + new`, with old taken as 0
    while no light is in use (count 0x54 == 0), so numbers in the list are rebased as offsets from 0. The game never has
    current lights while none is in use; the add-light test seeds the same, the growth test covers the numbers too.
  - AddLight's ambient path (type 0) appends to the ambient records and counts current ones in word 0x84; the typed
    path calls the node's slot 96 with the record index before filling it and lists the record as current when the
    node's detail limit equals the object's frame.
- Tests: tests/sg_default_render_strategy.cpp (render 600 seeds, life 400) and tests/sg_display_list_lights.cpp
  (add_light 3000, grow_lights 3000): every call with its arguments in order and the state left. Render has no SEH (C++
  EH only).
- Left of DLb: vf28 0xa9e700 (2059 bytes, Render28 still forwards: helpers 0xaa0130, 0xaa2920, 0xaa34c0, 0xaf2200,
  0xaf2340, the material manager slots, the draw item building and the depth sort), then the 15 sort hooks and
  InsertDrawItem 0xaa1290 to traps (vf28 is their last original caller), and the item log 0xaa1640.

### DLb result, part 4: slot 28 and the sorts' traps (lane TX, 2026-11-02)

4 verified, in src/sg/cDisplayListSubsets.cpp (with the GeometryInfo / GeometrySubset / cIGeometryFormat views in
src/sg/cIGeometryRender.h, and mBoneFrames / mDepths in cDisplayList.h):
- AddGeometrySubsets, slot 28 0xa9e700: a geometry's subsets as draw items in the current pass. It is the image body's
  only path; our vtable no longer forwards (Render28 removed, the constructor entry has no original_calls left).
  GrowBoneFrames 0xaa2920 (the bone frame block, rebasing items that point into it, rounded down to whole 0x34-byte
  placements, from 0 while none is in use), CentreDepth 0xaf2200 (returns out) and NearestCornerDepth 0xaf2340 (both
  __cdecl; depth = z/w of the view-space point, 0 when w <= 1e-5; the nearest corner starts at 1e6 and a NaN keeps the
  least so far).
- Facts:
  - Flags: 1 no lights, 2 own lights per subset (and sub key bit 19), 0x10 bones (with poses and switch 3), 0x20 blend
    (with word24 and switch 4), 0x40 centre depth, 0x80 cull by the frustum, 0x100 sub key bit 18.
  - One item is reused across subsets and written field by field, so the light selection 0xaa0130 sees the previous
    subset's material, sort key and depth. Without either light flag the items copy the light state of the item at
    mWordE4 (the node's first) when there is one, else select against the record's box.
  - When any subset's shader has m84 bit 0, the new items are sorted in layer order (0xa9d100), and the depth-sorted
    ones get their depths (each plus index * 1e-5) sorted ascending (0xa9cc30) and written back in order.
  - 0xaa34c0 is std::vector<DrawItem>::resize (library, no entry); an stlprobe for the 0x44-byte element would confirm it.
- The 15 DisplayListSort hooks and InsertDrawItem 0xaa1290 are now traps (in effect through callers, the factory hook
  cDisplayList_Create): slots 24, 28 and 29 are their only callers. The InsertDrawItem adapter is gone; the hook table
  keeps the factory and the frame cache's two slots.
- Tests: tests/sg_display_list_subsets.cpp: subsets 3000 seeds (1-6 calls on one list with the inputs changed between
  them), grow_bone_frames 3000, depths 20000 (+-0, NaN, inf, huge). 0xaa0130 is CodePatched to a logging stub on both
  sides; every fake call with its arguments in order, and the items, bone frames, depths, records and refs left. Slot 28
  has no SEH frame of its own (the vector growth's allocation failure is the library's).
- Left of DLb: the light selection 0xaa0130 and its tree (still an original_call of slot 28), and the item log 0xaa1640.

### DLb result, part 5: the light selection and the item log (lane TY, 2026-11-02)

8 verified; cDisplayList has no original calls left.
- Light selection, in src/sg/cDisplayListLights.cpp and src/sg/cFrameCache.cpp. SelectLights 0xaa0130 picks an item's
  lights, either fresh or reused from last frame. It returns al only. Its helpers:
  - FindCachedLights 0xaa2f40: last frame's lights, when still valid;
  - InsertLight 0xaa1430: strength order, ties by node address, a full list refuses weaker lights;
  - GrowLightBytes 0xaa27e0: resizes the light bytes and rebases the sorted items' blocks;
  - cFrameCache::CopyLastFrame 0xa9e5d0 and StoreLights 0xa9ef10.

  Slot 28 calls ours. Tests: tests/sg_display_list_select_lights.cpp (select 6000 seeds, grow 6000) and tests/sg_display_list_lights.h
  (the light world, shared with the subsets test, which now runs the selection for real).
- The item log, in src/sg/cDisplayListLog.cpp. LogDrawItems 0xaa1640 (cdecl: log, items, count) writes every sorted
  item through cIDisplayListLog:
  - the index, sort key, variant, material name and index, geometry, user data and sub index (SetUint16);
  - the sub flags in the order 4, 2, 1, 8;
  - layer, depth, node and the node's slot 88;
  - the shader context;
  - a seven-row light table, each column padded to one more than the widest;
  - the ambient colour (the three floats before the light block, zero without one).

  DescribeShaderContext 0xaf4c90 (cdecl: string, state words) builds the shader context text:
  - the vertex format's Describe and three counts from state word 2;
  - the flags, where the last one set goes without its separator;
  - the lights per type, when state word 1 has its header nibble. The separator depends on how many are left.

  All the texts are game strings (GameAddress). Formatting goes through cRZString::Sprintf. In the harness the
  original's side uses the image's own CRT, and the text matched character for character, including NaN, infinities,
  denormals and huge values.

  Tests: tests/sg_display_list_log.cpp (log_items 4000 seeds, describe_context 4000). The draw test now runs the log
  for real: the log, material manager and formats manager are fakes, and the viewer and nodes have slot 88.
- Test fix: the light pointer normalisation (LightPointers in tests/sg_display_list_lights.h) remembers each item's
  record from before a call. The reason is that the heap can give a new light block an old block's address on one
  side only, and then a stale pointer reads differently on the two sides.
