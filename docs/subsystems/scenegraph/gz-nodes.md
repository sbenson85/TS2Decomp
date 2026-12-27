# Scenegraph classes: resources, nodes, partitions, the system, tree code, template copies, lights

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
One `##` section per class or class family; read the section of the class you work on.

## cSGResource (resource base, virtual bases)

The base of every resource class (Subsystem map, "Classes deriving from cSGResource"); the virtual-base and
base-constructor rules are in Pitfalls ("Virtual bases and vtordisp").

### Result (lane OE, N1 part 1)

- N1 part 1 (lane OE, 2026-10-27): **cSGResource as a whole class** and the base-constructor decision (Pitfalls, `testing.md`,
  docs/standalone-shape.md). `src/sg/cSGResource.h` + `src/sg/cSGResourceClass.cpp`, group cSGResource: 27 new verified
  entries (~1.2 KB; 35 in the group): the constructor 0xa3c270 (hooked to our compiler's constructor), destructor
  0xa3c2f0, QueryInterface 0xa3c4d0, Read 0xa3c540 and Write 0xa3ced0 hooked to adapters; GetTypeInfo 0xa3ce10 and the
  deleting destructor 0xa3c380 in effect through callers (trapped); the game vtable's 20 vtordisp thunks verified
  unhooked (ours are our compiler's). Tests: tests/sg_resource_class.cpp (SGResource_BasePart 16 seeds, _Slots 96,
  _GameDerived 48: cResourceNode's own constructor and destructor run with our base part patched in); sgfx gains the
  framework, resource manager and segment fakes. 37 mutants killed. Original calls left: none. Gaps: Write's eax (the
  shared interface's Write slot is void; Pitfalls), cIGZPersistResource2's slot split tentative.

### For every cSGResource-derived class (lane OG)

5. **For every cSGResource-derived class** (N2 lights, D1 cGeometryDataContainer, D3 cGeometryNode, M2, H1, the world-lot
   nodes): the class derives from our `cSGResource` (src/sg/cSGResource.h); the virtual base's slot bodies are
   cSGResource's (hooked at their RVAs, shared by every derived class's vtordisp thunks); a derived Write calls
   `cSGResource::WriteResource` where the original calls 0xa3ced0 (Pitfalls, "Write's eax"). A derived class whose constructor stays game
   code still works: 0xa3c270 / 0xa3c2f0 are ours and build our base part inside it (SGResource_GameDerived).
   cResourceNode (lane OG) is the worked example: the class file, a test file over the sgfx world with the cSGResource
   part's padding skipped, and a status file in the "switched node class" shape (Conventions). The vtordisp thunks
   in the class's own address range (the virtual base's slots the class overrides) are entries of their own, in effect
   through callers.

## cResourceNode

### Result (lane OG, N1 part 2)

- N1 part 2 (lane OG, 2026-10-27): **cResourceNode as a whole class**, the first class derived from our cSGResource.
  `src/sg/cResourceNode.{h,cpp}`, group cResourceNode: 70 verified entries (~3.9 KB). The factory 0xa503a0 is hooked to
  `Create` (the switch), and the class-id static 0xa50400 (`mov eax, 0xe519c933`, called by cSceneGraphSystem's Init)
  to `GetClassId`. The class's own bodies, the template levels' bodies of this instantiation, the 8 adjustor thunks and the
  21 vtordisp thunks are verified unhooked: the bodies in effect through callers (trapped), the thunks per
  docs/verification.md. `class cResourceNode : public cCompositionTreeNodeT<cIResourceNode, cCompositionTreeNodeImpl,
  cResourceNodeBehaviorTraits>, public cSGResource`, members mSource +0x54 (counted) and mWord +0x58; MSVC gives the
  game's layout from the declaration (static_asserts). Interfaces: cIResourceNode (kIid 0xe519c92c, slots 61-64) and
  traversal slot 12 `VisitResource`; writer slot 27 `WriteFlaggedObject` (method fact). Tests:
  tests/sg_resource_node.cpp (6: Factory 4, ClassId 1, Slots 64 x 20 ops, Persist 64, Clone 64, Events 48). Mutants:
  41, all killed (the main status entry lists them). Original calls left: the Impl's CloneInto 0xa384f0 (ours since lane OR), and
  the iterator builders the template calls (slots 43 / 44 / 51, untested).

### What bit lane OG

  - cSGResource's flags are two bytes at its part's +0x28 / +0x29 (cResourceNode +0x50 / +0x51); the next two bytes are
    padding that neither side writes, so they hold heap leftovers and differ between runs. Skip that word and note its
    low half (tests/sg_resource_node.cpp `kSkipWords`, word 20). Every cSGResource-derived node has the same padding.
  - `callers.py --write-traps` changes src/hook/trap_table.cpp, which leaves the ts2host build stale; `status.py --check`
    and `callers.py` then report problems in unrelated groups (cWorldDB) until ts2host is rebuilt
    (`. .\tools\common.ps1; Invoke-Build ts2host`).
  - The behaviour's missing-event record (each instantiation's `kMissingAttribute`, 0x106b328 here) is reached only for
    an event the registry lacks, and `sgfx::kRegistryIds` registers 0x1234 as well, so asking for 0x1234 never reads
    it: ask for an unregistered id (the Events test uses 0x5678). The record is image data the harness maps without running any
    initialiser (likely zeros there), so a wrong record address may read the same bytes: the test also fills
    it with a pattern and restores it after (tests/sg_resource_node.cpp `MissingRecordScope`).
  - The original Write's eax gap (above) applies to cResourceNode's Write 0xa50c00 too: ours is void, the original
    leaves slot 10's (SetUint32's) answer.

## cPartitionNodeImpl / cPartitionNodeT / cLooseOctreePartitionNode

### Result (lane OI, N1 part 3)

- N1 part 3 (lane OI, 2026-10-27): **the partition level and cLooseOctreePartitionNode as a whole class.**
  - **cPartitionNodeImpl** (`src/sg/cPartitionNodeImpl.{h,cpp}`, group cPartitionNodeImpl): 0x60 bytes, the bounded
    Impl's state plus a type record ("cPartitionNode", version 3, iid 0x1c8e36aa). Constructor 0xadfe10, IsKindOf
    0xadfe40, GetTypeInfo 0xadfe60, Write 0xadff10 hooked and verified (tests/sg_partition_node_impl.cpp, 5 tests);
    its destructor 0xadfe30 is a 5-byte jump to cBoundedNodeImpl's and its Read is 0xa4bd60, folded with
    cExplicitBoundNodeImpl's (verified there).
  - **cPartitionNodeT** (`src/sg/SGNodeTemplates.h`): the bounded level plus flag 6 in the constructor, QI for
    cIPartitionNode (shared 0xa4ef20), Accept / AcceptReadOnly through the traversal's slot 13 `VisitPartition`
    (shared 0xa4f700) and slot 80 (shared 0xa4ee60: RemovePartition, then false). Interfaces: cIPartitionNode (slots
    77-88) and cILooseOctreePartitionNode in `src/sg/SGNodeInterfaces.h`.
  - **cLooseOctreePartitionNode** (`src/sg/cLooseOctreePartitionNode.{h,cpp}`, group cLooseOctreePartitionNode): 73
    entries. The factory 0xa51ab0 is hooked to `Create` (the switch); the class's own bodies (slots 25, 60, 71-75,
    77-88, the +8 face's Read / GetTypeInfo / Write, the cell walks, the pool helpers) and the instantiation's template
    levels (constructors, destructors, deleting destructors, Release and the event copies) are verified in effect
    through callers; the class-id static 0xa51b10 too (its one caller is the COM director's constructor, ours); 3
    adjustor thunks. Tests: tests/sg_loose_octree_partition_node.cpp (8: Factory, ClassId, Slots / Persist / Clone /
    Events through the transform pilot at level 3, Content 96 x 40 and ContentLong 24 x 120 over content-node and
    sub-partition fakes, both pools in test regions). Original calls: nGZCompGeom only (16 functions, tentative names
    in Ghidra: the rigid-transform helpers, box containment, the cuboid boxes, the slab test, the 4x4 product, the
    frustum and the translated cuboid shape), plus the tree code and iterator builders through the shared wrappers.

### What bit lane OI

  - nGZCompGeom's rigid-to-matrix 0x19c1c0 writes a full 4x4 matrix (0x40 bytes, the translation in the last column),
    not an AffineTransform3 (0x34): a buffer sized for the latter is overrun on our stack and the run dies later in
    unrelated code. Size out buffers to what the callee writes (read the callee, not its caller's local).
  - The translated cuboid shape's constructor 0x18fc10 stores half the extents it is given: the octree passes twice
    the loose half edge. Don't "simplify" the factor away.
  - Slot 75's first-hit query hands cILinear3's FirstHitCuboidIn (slot 28) an uninitialised local for t (an out only):
    a fake that logs the pointee logs stack garbage that differs per side. Log it as a pointer (`'i'`).
  - The octree's constructor 0xa50ef0 never writes the half size (slot 88 does): a fresh node holds what the allocator
    left, so the pilot skips those words; the content tests set the size first.
  - Each std::vector member's three words are heap addresses: skip them and note sizes, capacities and elements.
  - The level constructors' EH unwind funclets (0xd724e0-0xd72560) and the deleting-destructor cycles need
    `callers_handled` in the status entries, as lane OG's (db/status/cLooseOctreePartitionNode.jsonl shows each).
  - Random boxes leave a loose octree sparse: one item per cell, and rays that cross at most one populated child. Ten
    mutants survived that (the item run order, the fit test's `>=`, the radius's sum order, the ray's sort, direction and
    stop). What killed them (tests/sg_loose_octree_partition_node.cpp): boxes gathered at anchors a cell boundary apart,
    at the anchor's depth or anywhere on its path; boxes nudged by ulps onto the fit test's boundary; lines through two
    anchors from outside the octree (every child starts past t 0), now and then axis-aligned (ties on entry); a nearer
    visitor that can set t to 0. The ray walk's stop is only visible through items held directly in a later child's cell:
    its descendants start further along and are filtered anyway.
  - Cull's plane mask: classifying a box against a full mask (0x3f) tests no plane and returns -1, and a child's loose
    box lies inside its parent's (3/4 of the parent's half extent from its centre), so skipping the test under a full
    mask, or handing children the parent's mask, only saves work: those two mutants are equivalent.

## cSceneNode

### Result (lane OK, N1 part 4)

- N1 part 4 (lane OK, 2026-10-28): **cSceneNode as a whole class.** `src/sg/cSceneNode.{h,cpp}`, group cSceneNode:
  88 verified entries (~7.7 KB). `class cSceneNode : public cPartitionNodeT<cISceneNode, cPartitionNodeImpl,
  cSceneNodeBehaviorTraits>, public cSGResource` (0xec bytes: the resource part at +0x6c, mInQuery +0x98, six
  std::vectors +0x9c-+0xe0 (sub-partitions, nodes, their two free lists, the two pending queues), the virtual base at
  +0xe8; static_asserts). The factory 0xa4e9b0 is hooked to `Create` (the switch) and the class-id static 0xa4ea10 to
  `GetClassId` (0x25232b11, the id Init registers). Everything else is in effect through callers with the factory's trap:
  the class's own bodies (QI, IsKindOf, Accept, the bound slots 71 / 72 / 75, the lists 77-87, the scene slots 88-96,
  the +8 face's Read / GetTypeInfo / Write, the resource face's GetRefCount / GetOwnerInfo), the instantiation's
  template levels, 7 adjustor and 9 vtordisp thunks, and the partition level's bodies the octree shares (slot 80
  0xa4ee60, QI 0xa4ef20, Accept 0xa4f700, IsKindOf 0xa4f6d0, the partition part's Write 0xa4fbd0: traps on both
  factories, `Hooks.nGZSceneGraph_cLooseOctreePartitionNode_Create=1&Hooks.nGZSceneGraph_cSceneNode_Create=1`).
  Interfaces: cISceneNode (slots 88-96: GetResource twice, the four scene queries, FlushPending, QueueNode 95, UnqueueNode 96)
  and cISceneGraphSystemPrivate slots 13 / 14 (AddSceneNode / RemoveSceneNode; method facts db/methods/SGSystem.jsonl).
  Tests: tests/sg_scene_node.cpp (10: Factory, ClassId, EventRecord, Slots / Persist / Clone / Events through the
  transform pilot at level 3 with roots only, Resource 64 seeds over the +0x6c face and the virtual base, Content 96 x
  40 and ContentLong 24 x 160 over the octree test's kind of content and sub-partition fakes plus a strategy, nearer
  visitor, filter and viewer). Mutants: 46, all killed (the factory entry lists them). Original calls left: the tree code (0xa39710 directly; 0xa39ae0,
  0xa39b70 and the iterator builders through the shared wrappers). Not counted: the virtual base's slots 7-17 and 20-24
  (vtordisp thunks folded with nTSSG::cHeightMapShadowLight's), shared_vf_a4c3b0 (Read's callee, folded). Status gap:
  15 entries (the destructor ~cObjectGraphNodeT 0xa4e020 and what hangs off it: 0xa4dfb0, 0xa4e3c0, 0xa4e420, the event
  copies 0xa4e560-0xa4f440, the adjustor 0xa4f165) show as open in `status.py --check` only because FreeType's
  af_blue_strings data in ts2host holds the bytes 20 e0 a4 a0 (Pitfalls, "What bit lane OK").
- cSceneNode's compaction tie (lane OP, 2026-10-28): SG_SceneNode_CompactTie (tests/sg_scene_node.cpp) runs the flush
  at the threshold's float ties (3 free of 20 and 6 of 40, where `free * 6.6666665f` equals the size and nothing is
  compacted; 4 of 20 and 7 of 40, compacted). It kills the coordinator's surviving mutant `>` -> `>=`.

### What bit lane OK

  - A scene node answers slots 31 / 32 with itself, so the tree code treats every scene node as the root of its own
    scene. Nest one under another and the original asks the wrong scene for slot 96 (UnqueueNode): its erase then runs
    on a queue that lacks the node and copies past the end (heap corruption in the memcpy 0x8264a0, seen at 0x8264ee).
    Keep scene nodes as roots in a test (`kRootsOnly`).
  - Flipping flag 1, 6 or 13 on a queued scene node from outside breaks the queue's invariant: the destructor's loop
    (`while queue not empty: 0xa39710(front)`) never ends, or the erase runs past the end as above. Leave those flags
    to the class (`kFixedFlags`). A hung difftest burns a core until killed: kill it by command line.
  - The +8 face's Read reads the cSGResource record between the class's record and the partition level's (Cfg's
    ReadResource in the pilot); the class's type record is version 4 and named "cSceneNode".
  - The deleting destructor lives in slot 97 (the interface ends at 96); slots 88 and 89 both hold 0xa4e540 (GetResource:
    the virtual base).
  - The functions 0xa4ead0 / 0xa4eac0 named as GetRecord18 / 19 in early surveys are not function starts: they are the
    bodies inside the vtordisp thunks 0xa4eac6 / 0xa4eaad (the thunk falls through). Status entries are on the thunks.
  - `status.py --check` / `callers.py` read our built ts2host's data too: FreeType's af_blue_strings (ts2freetype
    autofit.obj) holds the UTF-8 bytes 20 e0 a4 a0 (a space and Devanagari U+0920), which read as the game address
    0xa0a4e020 (cSceneNode's ~cObjectGraphNodeT). callers.py records it as a `bin:` reference of kind src, which
    `callers_handled` cannot answer, and its address moves with every build (0x8309e4, then 0x831f34). It holds 15
    entries open (Done above). The fix is in the tools (skip data hits inside third-party objects, db/third-party.jsonl),
    not in the status file. Any class whose functions' addresses spell UTF-8 text may meet it.
  - UpdateNode (0xa4eda0) pushes a removed node's index onto the sub-partitions' free list, not the nodes' (0xa4ee17):
    reproduced, `// ORIGINAL-BUG:` in src/sg/cSceneNode.cpp. A content test that removes nodes and then adds
    sub-partitions sees it.

## cSceneGraphSystem

### Result (lane OM, N1 step 4)

- N1 step 4 (lane OM, 2026-10-28): **cSceneGraphSystem as a whole class** (`src/sg/cSceneGraphSystem.{h,cpp}`, group
  cSceneGraphSystem, 25 verified). Our class (0x40 bytes): cISceneGraphSystemPrivate at +0 (slots 3-14, method facts
  db/methods/SGSystem.jsonl, tentative names), rz::cRZSystemService at +4, the std::set<cISceneNode *> at +0x20 (our
  toolchain's set: the game's node layout, so the set's tree compares node by node), the factory face +0x28, render
  groups +0x2c, display list +0x30, file parser +0x34, material parser face +0x38, LOD store +0x3c; and its iterator
  cSceneNodeIterator (12 bytes from the pool 0x10f617c, the cConnectionIterator pattern). The factory 0xa4cb40 is the
  switch; the constructor, destructor, QI (and its two thunks), GetSceneNodes, the getters, Add / RemoveSceneNode, Init,
  Shutdown, OnTick and the iterator's own bodies are in effect through it. What reads the set: only the system itself
  (slot 3, GetSceneNodes, hands out iterators over it; nothing else in the image touches +0x20). Init registers 19 node
  classes with the scene graph factory (cSceneNode's and cResourceNode's class ids are ours, the 17 others original
  statics), sets up the string pool, the four COM objects, the material parser (its constructor 0xacec90 original) and
  the file parser, and adds the system to the tick; Shutdown undoes it and advances the resource manager's cache
  generations (slot 45). Tests: tests/sg_scene_graph_system.cpp (SG_SceneGraphSystem_Set, _Service, 48 seeds each:
  each side builds its own system and drives it through its faces; the singletons, the factory static 0xa4d660, the
  parser constructor and the COM getter stand in on both sides). Mutants: 30, all killed. Original calls left: the
  factory static 0xa4d660, the singletons 0xacc040 / 0xade2e0 / 0xadf8b0, cMaterialParser's constructor 0xacec90 and
  17 class-id statics (Init's entry lists them). sgfx: the framework's AddToTick / RemoveFromTick (9 / 10) and the
  resource manager's slot 45 are settled.

### Survey and facts (lanes OG, OK)

4. **cSceneGraphSystem**: done (lane OM, Done above). Left for it: the 22 original calls (Init's entry), each moving
   when its class is ours (the factory static with cSceneGraphFactory, the singletons with M1 / TS1, cMaterialParser).
   The survey it was written from (kept for the RVAs):
   (0x40 bytes; vtables 0xe6c474 +0 (15), 0xe6c4b4 +4 (13), 0xe6c4ec +8 (6); factory 0xa4cb40 ->
   ctor 0xa4c6f0; 34 functions, 21 verified, 13 to do): QI 0xa4d060 (+ thunks 0xa4d09d / 0xa4d0a5), vf3 0xa4d0c0 (->
   0xa4c820, 0xa4c930), the singleton getters 5 / 6 / 8 (0xa4d030 -> 0xacc040, 0xa4d300 -> 0xade2e0, 0xa4d2f0 ->
   0xadf8b0), vf13 0xa4ca40 (a std::map insert), vf14 0xa4d0b0 (-> 0x17bc20), +8 slot 3 0xa4c9d8 (-> 0xa4c9e0), Init
   0xa4cbb0 (1151 B), Shutdown 0xa4d190 (337 B), OnTick 0xa4d040. Init's 27 callees: the singletons' getters / builders
   (0xacc040, 0xade2e0, 0xadf8b0, cMaterialParser's ctor 0xacec90, 0xa4d660), what look like the class-id statics of
   the node classes it registers (0xa50400 is cResourceNode's, hooked and verified by lane OG: `mov eax, 0xe519c933`; 0xa4ea10, 0xa47d50 / 0xa47d60 /
   0xa47da0 / 0xa47db0 (in the lights' range), 0xa5d410, 0xa66080, 0xa70b10, 0xa80020, 0xa839b0, 0xa85110, 0xa86c70,
   0xa8f2f0, 0xa925d0, 0xaadf80, 0xab1660 / 0xab1670, 0xa425f0; 0xa4ea10 (0x25232b11, in cSceneNode's range: check
   against its GetTypeInfo), 0xa5d410 and 0xa425f0 are checked 6-byte `mov eax, id; ret` statics too, the rest
   unchecked), the director framework getter 0x1ae18d, operator new 0x824632 and 0x14323f. Keep them all as
   original calls (the brief: the singletons stay original); a test needs the framework / director fakes that record
   the registrations. Init is the bisect switch for the singletons and cMaterialParser (Conventions), so hooking it
   moves them all at once.
   What lane OK learned about it (cSceneNode's constructor and destructor call it): a scene node finds it through the
   framework's GetSystemService (service 0xe5074b6b, iid 0x894978cd, the interface cISceneGraphSystemPrivate generated from
   db/methods/SGSystem.jsonl, a tentative name). QI 0xa4d060 answers 0x25074b4d and 0x894978cd with the main (+0) face and
   hands every other iid to the cRZSystemService part at +4. Its slot 13 (0xa4ca40,
   `AddSceneNode`) inserts the node into the std::set at +0x20 (the plan above said map: it is a set of node pointers),
   slot 14 (0xa4d0b0, `RemoveSceneNode`) erases it (-> 0x17bc20, the tree erase). The node's constructor calls 13 with no
   null check on the system (ORIGINAL-BUG in src/sg/cSceneNode.cpp), the destructor calls 14 only when there is one.
   sgfx's system fake records 13 / 14 (tests/sgfx.h `Resources::sceneNodes`, slot 13's argument as `W0`: the node is
   not named yet when its constructor calls). What the set is read by (OnTick 0xa4d040? the renderer?) is not checked:
   read it before writing the class. The class-id static 0xa4ea10 that Init calls is cSceneNode's (0x25232b11, hooked).

### What bit lane OM (the system)

  - The system's base constructor 0x1b9584 stores the running flag as a byte (`mov byte ptr [edi + 0x18], 0`): the
    word's upper bytes are whatever the heap held, so a word comparison of the object masks them.
  - The factory static 0xa4d660 can answer null (the constructor checks it); the factory face is reached through a
    vbptr (+0x10, entry 2) and its cIGZUnknown through the face's own vbptr: a fake factory needs both vbtables, or
    the AddRef lands in the fake's vtable words.

## cSceneGraphFactory and cIStreamStringBehaviourAdaptor

The game's resource read path is `cSceneGraphFactory::Read` (0xa4d750), which wraps the record's stream in a
`cIStreamStringBehaviourAdaptor` (Milestone N, "The adaptor").

#### N1 rest result (lane RC, 2026-10-30)

cSceneGraphFactory (`src/sg/cSceneGraphFactory.h`, 0x40 bytes) and the 16 class-id statics Init called are ours; the
group is `db/status/cSceneGraphFactory.jsonl`, the tests `tests/sg_scene_graph_factory.cpp`.
- **Layout.** Primary part at +0 (vtable 0xe6c568: refcount +4, lock +8), vbptr at +0x10 (vbtable 0xe6c5cc), option14
  +0x14, option18 +0x18, an unused word +0x1c, writer source +0x20, reader +0x24, writer +0x28, the virtual cIGZUnknown
  at +0x30, the cISceneGraphFactory face at +0x38 (8 slots, vbtable 0xe6c5d8 with two entries). The compiler lays it
  out (virtual inheritance); `SG_SceneGraphFactory_Layout` compares the words of both constructors' objects.
- **Hooked and verified:** the getter 0xa4d660 (global 0x10f61b0), the creator 0xa4d600 (the COM director's class
  creator for 0xe5259c1b; hooked by address, the coordinator wires it from COMDirectorData), the 17 class-id statics
  (6 bytes each), and two O-adapter bodies (cOStreamStringBehaviourAdaptor, vtable 0xe6c5e4: Flush 0xa4d5f0 and the
  deleting destructor 0xa4d510).
- **In effect through callers** (trap `Hooks.nGZSceneGraph_GetSceneGraphFactory=1`): the constructor 0xa4d310, the
  destructor body 0xa4d3e0, the slots, Read 0xa4d750, Write 0xa4da90, the face slots and their adjustor thunks.
  0xa4d5b0 (3 bytes, `GetResourceFactory`) has no entry: under 5 bytes, nothing to trap.
- **Findings.** CreateResource (slot 9) returns the low byte of the COM's raw word, not a bool (a mutant on it is
  killed). The original never null-checks the resource manager in RegisterClass, the class object in GetBinaryWriter,
  the serial in Write, or the created resource in CreateInstance: the test scripts keep clear of those (they crash the
  original).
- **Tests.** The script test runs seeded sequences of slot calls through the three faces on the original's own object
  and on ours, every callee a recording fake, and compares the log and the object's words. 31 mutants run, none of the
  valid ones survived (one did not build and was replaced by two creator mutants).
- **render_object gate.** Image references left in the linked render_object.exe: 149 (lane RB's figure) -> 134; the new
  O-adapter vtable 0xe6c5e4 is among them until it is wired in standalone/owned_statics.cpp (with the `/alternatename`
  for e6c5e4 and the 10f61b0 definition).

## Tree code: SGTreeCode, the slot-51 builder, the pre- / postorder iterators, the world-transform refresh, CloneInto / cNodeCloneContext

### Results (lanes OM, OP, OR)

- N0 part 3 step 4 (lane OM, 2026-10-28): **the tree code** (`src/sg/SGTreeCode.{h,cpp}`, group SGTreeCode, 8 verified):
  NodeConnected 0xa396d0, NodeDisconnecting 0xa39710, NodeTransformChanged 0xa39690 (the jump stub 0xa39700 needs no
  entry) and NodeBoundFlagChanged 0xa39ae0 hooked; FindPropagationRoot 0xa39620 and the recursions PropagateConnected
  0xa39740, PropagateDisconnecting 0xa39820 and PropagateTransform 0xa39920 in effect through them. Every src caller
  calls ours (the `game_code::BoundFlagChanged` / `TransformChanged` wrappers are gone; the octree, cSceneNode, the
  Impls and the templates call `NodeBoundFlagChanged` / `NodeTransformChanged`). The flags it reads are in the header
  (1 bounded, 6 partition, 7 stops the root climb, 12 stale, 13 queued). Tests: tests/sg_tree_code.cpp (one per entry
  and SG_TreeCode_Mixed, 64 seeds each, on a tree of node fakes). The transform pilots and the cSceneNode / octree
  tests, which ran the game's tree code on both sides, now run ours on our side.
- N0 part 3 step 4, the slot-51 builder (lane OM, 2026-10-28): **the empty attribute-entry range and its null iterator**
  (`src/sg/cNullArrayAttributeEntryIterator.{h,cpp}`, group cNullArrayAttributeEntryIterator, 4 verified):
  MakeEmptyAttributeEntryRange 0xa37d80 hooked (every composition-family node's slot 51; our
  cCompositionTreeNode::MakeIterator51 and node_family::BuildIterator51 call it); the iterator
  cRZNullRandomAccessIterator<cArrayAttributeEntryName> (8 bytes, game vtable 0xe68db0) has its Clone 0xa37630, Get
  0xa37720 and deleting destructor 0xa37080 in effect through the hook (only those three and the builder store the
  vtable); its other slots are folded bodies (QI, AddRef, Release, IsEqual, Next / Previous, Advance, At) we implement
  for our objects only. Test: tests/sg_attribute_entry_range.cpp (64 seeds of random slot calls and releases).
- N0 part 3 step 4, the iterators (lane OP, 2026-10-28): **the pre- / postorder tree iterators as whole classes**
  (`src/sg/cCompositionTreeIterators.{h,cpp}`, group cCompositionTreeIterators, 44 verified, 8823 B). One template
  `cCompositionTreeIteratorT<Order, kConst>` gives the four classes (0x9c bytes: vtable, count, filter, depth, 16
  inline {node, cursor} entries of counted pointers, a std::vector of deeper entries), each derived class with its own
  0x9c pool (0x10f5f54 / 60 / 6c / 78, the game's cRZFastFixedAllocator2 objects, reached through `GameAddress`) for
  the builders' blocks. The builders MakeConstTreeIterators 0xa37fd0 and MakeTreeIterators 0xa37e40 (slots 43 / 44)
  are hooked: they are the switch. Every other body (the template's ConstructEnd / ConstructBegin / CopyConstruct /
  Clone / Destruct / deleting destructor, the derived deleting destructors and pool operator new / delete, the shared
  slots IsEqual 0xa37760, Get 0xa37700, Next 0xa38a80 / 0xa38840, the entry helpers 0xa36ef0 / 0xa36990) is in effect
  through them; the pool frees reached from unwind funclets are `callers_handled`. OM's pool-vs-heap question: Clone
  takes plain `operator new 0x9c` and the template's deleting destructor frees with the sized delete, while the
  derived classes' deleting destructors (the slot the builders' objects carry) return the block to the pool: each
  object is freed the way it was allocated, so no ORIGINAL-BUG. Our callers (cCompositionTreeNode,
  cTransformNode, node_family) call ours. Test: tests/sg_tree_iterators.cpp (SG_TreeIterators: trees of 1-40 node
  fakes, deep chains past the 16 inline entries, both orders, const and not, filters answering 0 / 1 / 2 per node,
  clones mid-walk, IsEqual across iterators, releases in random order; the four pools' pages are noted). Mutants:
  28, 27 killed; the survivor (dropping cTreeNodeRef::Assign's same-pointer check) is equivalent: no reachable
  assignment is of the same non-null pointer (the builder entries say why).
- N0 part 3 step 4, the refresh (lane OP, 2026-10-28): **the world-transform refresh** (`src/sg/SGWorldTransformRefresh.
  {h,cpp}`, group SGWorldTransformRefresh, 5 verified, 1520 B). RefreshWorldTransforms 0xa39b70 is hooked; the walk
  0xa39a10 and the three list appends 0xa39430 / 0xa39500 / 0xa39590 are in effect through it. The work table's atexit
  destructor 0xd95bd0 (271 B) is held at mapped: only 0xa39b70's first run registers it, so nothing reaches it now,
  and no differential test reaches an exit handler. Our work lists are a function-local static of ours (three std::vectors of 32-byte {word, transform}
  records; the limits reserve 50 like the game's), shared across re-entrant calls as the game's are (a content node's
  slot 60 may call the refresh again: the inner call appends to and clears the same lists, and the outer loops re-read
  the sizes). The semantics are in the header. Every src caller calls ours (cBoundedNodeImpl's RefreshIfStale,
  cSceneNode's flush; the `game_code::RefreshWorldTransform` wrapper is gone). Test:
  tests/sg_world_transform_refresh.cpp (SG_WorldTransformRefresh: 160 seeds of 1-40 node fakes with random flags 4 /
  12, limits 0 / 0x7fffffff / small, chains and early range ends; a quarter of the seeds re-enter from slot 60).
  Mutants: 20, all killed.
- N0 part 3 step 4, CloneInto (lane OR, 2026-10-28): **the composition Impl's CloneInto 0xa384f0 and the anonymous
  cNodeCloneContext** (`src/sg/cNodeCloneContext.{h,cpp}`, group cNodeCloneContext, 5 verified). CloneInto is hooked
  (a `__fastcall` free function `CloneCompositionInto`); the context's FindClone 0xa37980, QueryInterface 0xa38ce0 and
  its +8 thunk 0xa38d08 and the deleting destructor 0xa371d0 are in effect through it (only CloneInto builds the
  context). Our callers (cCompositionTreeNode::Clone, cResourceNode::CopyContentTo, cTransformNodeImpl::CloneInto) call
  ours. The context is 0x30 bytes, a std::unordered_map from source to counted clone with the game's identity hash
  (Pitfalls). Test: tests/sg_clone_context.cpp (SG_CloneContext, 160 seeds: child fakes whose slot 15 calls the context
  they are given). Mutants: 19, all killed.

### What bit lanes OM and OP

  - The tree code's "scene" is the root's slot 32, handed down to every node of the subtree (the children's own slot
    32 is never asked); NodeBoundFlagChanged asks the node itself. Slot 77 on a partition (flag 6) is Clear: a
    connected or moved partition is emptied (what refills it was not traced).
  - The tree code is cdecl and recursive; FindPropagationRoot climbs only past nodes whose limit (slot 55) is not 0
    and returns the node itself when the climb runs out of parents or the found ancestor has flag 7: a test tree needs
    limits of 0, 0x7fffffff and small values, and parents several levels up, to reach each way out.
  - Tests that ran the game's tree code on both sides (the transform pilots, cSceneNode's, the octree's) now compare
    the game's against ours: a failure there after a tree-code change is real. The first such failure was the fixture's:
    the pilot's holder fake (tests/sg_transform_pilot.h) declared slot 78 (RemovePartition) without its argument, so
    it popped nothing; the original's frame-pointer code survived the extra 4 bytes, ours (frame pointer omitted)
    crashed later in SG_LooseOctree_Slots. A fake slot's argument count must be the real callee's `ret N`
    (`tools/arity.py --rets`), not the decompiler's call display.
  - The slot-51 null iterator's Get reads a static (0x10f5f90) that only looks like data: it is bss and nothing writes
    it, so it is the zero entry. Most of the iterator's slots are folded bodies (`mov al, 1; ret 4` IsEqual, the
    shared QI / AddRef / Release): once the builder is hooked only its three own bodies are claimable.
- **What bit lane OP** (the iterators, the refresh):
  - A preorder iterator whose root the filter answers 2 (skip the branch) still walks the root's children: the begin
    constructor steps with Next, and Next pushes children before it asks the filter. Postorder descends through
    HasChildren and the first child; a fake answering HasChildren true with no first child crashes the original. Next
    at the end iterator is undefined (it pops the sentinel): tests stop at IsEqual(end).
  - Freed pool blocks keep the filter word, and each side's default filter is its own object (the game's 0x1069ffc,
    ours `DefaultBranchFilter()`): a test that notes the pools' blocks maps that word to one label per side.
  - The refresh's limit list starts at 50 records; past 50 the original reallocates and frees the old buffer, which
    under `sgtp::RefreshScope` is the scope's own memory. Tests that re-enter the refresh keep their trees at 24 nodes
    or fewer so the list never grows (tests/sg_world_transform_refresh.cpp says why).
  - Pool frees and destructors reached only from unwind funclets show OPEN in callers.py: record them under
    `callers_handled` with the funclet's address (`"code:0x..."`) and why it is ours.

## Template copies (F1): cAbstractBehaviorTypeT copies, node-level copies, SGBehaviorCopies, SGNodeCopies

Progress of lanes SV, SY and TA (2026-11-01); the F1 row it reports on is in the archive.

**F1 progress (lane SV, 2026-11-01).** Done: the cAbstractBehaviorTypeT copies' bodies, 153 of them (19.9 KB, all
verified): Release, OnEvent, NotifyListeners, AskListeners, Connect, Disconnect, GetEventAttribute and the cdecl
GetEventManager for the 20 interfaces (the row's "dtor 118" is GetEventManager, the cell getter; the row's 9.1 KB
undercounted). src/sg/SGBehaviorCopies.h: cBehaviorCopy<deleting slot, cell, registry> adapts our
cAbstractBehaviorTypeST over a face padded to the copy's deleting-destructor slot; the 20 cells are owned statics, the
five registries nobody owns yet (shape ref 0xa585a0, light ref 0xa633d0, viewer ref 0xa68db0, display list 0xaa2210,
camera effects 0x361720) are OriginalFunction calls; the missing record is gMissingRecord. Not hooked: the geometry
copy's Release / Connect / Disconnect / GetEventAttribute (cGeometryNode's), 0xa46ec0 (GetEventAttribute shared by the
draw-state, fog and texture lights' copies, all game vtables), slots 12 / 13 (folded across families). The object-graph
copy's registry is 0x264010 (not 0x25f030). Tests: tests/sg_behavior_copies.cpp.
**F1b part 1 (lane SY, 2026-11-01): 60 verified, 2.6 KB.** The game's complete constructors of cTransformNode
(0xa3a000) and cCompositionTreeNode (0xa36900) are hooked (src/sg/SGNodeCopies.h: an adapter builds our class in the
memory given; tests/sg_node_copies.cpp, in place against the game's constructor, plus the transform pilot over the
adapter). With those and lane SP's shape-ref constructor / destructor hooks, nothing stores the game's vtables of the
three instantiations, so 58 copies are `in_effect: callers` in db/status/SGNodeCopies.jsonl (tests: the three in-place
tests, whose original side runs the game's chains; level-only slots through the class tests):
the BT / OG / CT / TN (/ BN / RN / SR) constructors, level destructors, deleting stubs, slots and Release thunks. The
destructor <-> deleting-stub references and the 0xd7xxxx unwind funclets are `callers_handled`. Each note says whether
the copy runs on the original side of the class tests (code-reached) or is held only by a level vtable.
Findings: the "cWorldTransformWork" 0xa392e0 and 0xa35110 / 0xa35300 / 0xa39030 / 0xa39160 / 0xa391f0 / 0xa39250 in the
iterator range are STL (vector reallocate, hash rehash): library code, left. The explicit-bound base 0xa4b500 is not
switched: nTSSG::cExplicitShearBoundNode's constructor 0x3cffc0 calls it and then lays its own vtables, so a switch would
put a game-derived class over our base and its copies would stay reachable. Shape ref: cScreenShapeRef (0xc09820, vtables
0xe91708) still holds 0xa55230 (AskListeners) and 0xa58850 (NotifyListeners), and the original 0xa586e0 reaches Release
0xa586d0 / 0xa586d5; those, the "3 classes share it" bodies and 0xa54130 / 0xa54160 / 0xa541a0 (called from original
0xa55f00 / 0xa54fb0 / 0xa55830) stay open. The class-id getters 0xa3a720 / 0xa37970 (6 B) are covered only through the
hooked cDllCOMDirector and have no test: left.
**F1b (left):** the BT constructor / destructor stubs of the other interfaces; the light-ref, viewer, viewer-recursive,
renderable, geometry and shape instantiations (light ref and viewer classes are not ours: per-copy adapters as in SV;
cGeometryNode and cShape are ours: check their constructors' callers for the same switch); explicit bound (needs
cExplicitShearBoundNode first); the postorder iterator's non-STL bodies and traversal stubs; the light-ref, viewer and
viewer-recursive Impls' constructors and destructors.
**F1b part 2 (lane TA, 2026-11-01): 4 verified (hooked), 0.5 KB.** The light-ref Impl's constructor / destructor 0xa60c20 /
0xa60ec0 (src/sg/cLightRefNodeImpl.{h,cpp}: the renderable Impl plus the light +0x70, a reference +0x74, -1 +0x78, a flag
+0x7c and the configuration service's "lightBoundsInflate" as a float +0x80) and the viewer-ref Impl's 0xa644c0 / 0xa64840
(src/sg/cViewerRefNodeImpl.{h,cpp}: the viewer base plus a vector of 0xcc-byte entries +0xe8, each holding a vector of
ShapeMaterialHandle at +0xb4 (the game's element destructor is 0xae8870, the handle's), three words, a scale 1.0 +0x100).
Tests: SG_NodeCopies_LightRefImpl / SG_NodeCopies_ViewerRefImpl. Findings, for the next lane:
- Postorder iterator: nothing non-STL is left (0xa35110 / 0xa35300 / 0xa39030 / 0xa39160 / 0xa391f0 / 0xa39250 are STL;
  0xa37970 is 6 B). 0xa64780 (the viewer entries' vector tidy) is STL too.
- Geometry (trap Hooks.cGeometryNode_Construct=1) can go `callers`: 0xa3dd00 / 0xa3dd10 clean; 0xa3e110 (handle 0xa3e153,
  0xa3e6a3, funclet 0xd71813), 0xa3e120 (0xa3e6c3, 0xd71843), 0xa3e6a0 / 0xa3e6c0, 0xa433e0. Not: 0xa43090 / 0xa43095 /
  0xa430b0 (nTSSG geometry classes), 0xa3e6e0 (cShapeGeometry's vtable 0xe6987c holds it).
- Shape (trap Hooks.nGZSceneGraph_cShape_Create=1): 0xa5baa0 / 0xa5bab0 / 0xa5bb10 / 0xa5bb30 clean; the destructors
  0xa5bf20 (0xa5bf63, 0xa5c453, funclet 0xd72b83), 0xa5bf30 (0xa5bf7d, 0xa5c473), 0xa5bf70 (0xa5c493, funclet 0xd72bee)
  are cycle sites / funclets only; then the level vtables' slots (0xa5c450 / 470 / 490, 0xa5cba0, 0xa5cef0, 0xa5d370,
  0xa5e230, 0xa5f140 / 145, 0xa5f4c0, 0xa5f4f0) should clear. Both need their status test to name the RVAs: the natural
  tests are tests/sg_geometry_node.cpp and tests/sg_shape.cpp (their worlds), so a lane owning those files records them.
- Viewer-recursive Impl (0xa69f70 / 0xa6a150, 0xa6a000 7 B; 0xa6a030 / 0xa6a070 its CT / OG level destructors) is
  polymorphic (own vtable 0xe71de4 at +0, the viewer base at +4, slots such as 0xa6a650 not ours): its slots first.
- Light-ref (0xa60920-0xa610e0) and renderable (cTSParticlesRenderable 0xbb48d0...) level copies and the BT stubs of
  those interfaces: their node classes are not ours, so no constructor switch; they need the classes (or per-copy
  adapters over a game-derived class). Explicit bound stays deferred until cExplicitShearBoundNode (0x3cffc0) is ours.

## Lights: cReferentNodeImpl, cLightT, cStandardLightBase, cAmbientLight, cDirectionalLight, cPointLight, cSpotLight, cLinearFogLight, cDrawStateLight, cEnvironmentCubeLight

Still unexplained: the game's cLightT is a template over (interface, int): 0 for cIStandardLight, 1000 cITextureLight,
2000 cILinearFogLight, 3000 cIDrawStateLight and one cILight copy, 4000 another cILight copy; what the int does is not
known (not the type-info record: cLightT's Write 0xa4ad50 is shared by all of them), and our template does not carry it
(lanes OR, OT). The nTSSG lights (cAmbientFromLightMapLight, cHeightMapShadowLight, cHeightMapBinaryShadowLight,
cHalfspacePointLight, cShadeLight) derive from the game's standard lights and keep their game bodies live until they
are ours (Conventions, "Classes the nTSSG lights derive from keep their game bodies live").

### Results (lane OR, N2 part 1; lane OT, N2 part 2)

- N2 part 1 (lane OR, 2026-10-28): **cReferentNodeImpl, the light templates, cStandardLightBase, cAmbientLight and
  cDirectionalLight.**
  - **cReferentNodeImpl** (`src/sg/cReferentNodeImpl.{h,cpp}`, group cReferentNodeImpl, 10 verified, hooked at their
    RVAs): the object-graph Impl plus a std::vector of referrers (raw cIAbstractBehavior pointers; 0x14 bytes, vector at
    +0x8): Construct 0xa446b0, Destruct 0xa44710, AddReferrer 0xa44770 (push_back, duplicates allowed), RemoveReferrer
    0xa44850 (the first match erased; the caller checks it is there), Ask 0xa447a0 (asks every referrer's slot 4, answers
    false whatever they say), Notify 0xa44880 (every referrer's slot 3 with the node as sender), Read 0xa447e0 / Write
    0xa449a0 (the record "cReferentNodeImpl" version 1, then the object-graph Impl's part), IsKindOf 0xa448d0,
    GetTypeInfo 0xa448f0. Our vector grows as the game's (capacities compared). Test: tests/sg_referent_node_impl.cpp (10,
    each over a world of referrer fakes). Mutants: 17, all killed.
  - **Templates** (`src/sg/SGLightTemplates.h`): `cReferentNodeT<I, Traits>` (the object-graph node on a
    cReferentNodeImpl: QI 0x3a5b50, NotifyListeners 0x3c9930 and AskListeners 0x3c87b0 through the referrers first, slots
    29-31) and `cLightT<I, Traits> : cSGResource, cReferentNodeT<I, Traits>` (QI 0x3a5a60, Read 0x3a5c30 / Write
    0xa4ad50 / type info 0xa4a610 "cLightT" version 1, IsKindOf 0x3a6460, record 18 "_lght"). Interfaces cIReferentNode
    (0x9c6ab984), cILight (0x9c5ed164) and cIStandardLight (0xea932e72): `src/sg/SGLightInterfaces.h`.
  - **cStandardLightBase, cAmbientLight, cDirectionalLight** (`src/sg/cStandardLight.{h,cpp}`, group cStandardLight, 2
    verified: the factories). The director's factories 0xa47ab0 / 0xa47b10 are hooked to `Create` (the switch): every
    ambient and directional light the director makes is ours (0x70 bytes; layout in Conventions). The game's class
    bodies are NOT claimed: the nTSSG lights derived from them (cAmbientFromLightMapLight 0x3c7d30,
    cHeightMapBinaryShadowLight 0x3c7e80, cHeightMapShadowLight 0x3c7fd0; cHalfspacePointLight 0x3c7de0 derives from
    the point light) call the game's constructors 0xa45d40 / 0xa45db0 and run the vtable bodies, so they stay live and
    keep no status until those nTSSG classes are ours (the factory entries list the bodies ours replace). Test:
    tests/sg_lights_standard.cpp (Factory 4, Slots 64 x 24 ops through all four faces, Persist 64, Events 48; each side
    builds ambient and directional lights at random with its own factories). Original call: the lights' event registry
    0xa49210. Mutants: 46 over cStandardLight.cpp and SGLightTemplates.h (`--force-filter`), 45 killed (2 after
    strengthening), 1 equivalent (CopyTo's mode, unused by the object-graph Impl).
- N2 part 2 (lane OT, 2026-10-28): **the point, spot, linear fog and draw-state lights.** Each is a whole class on
  `cLightT` with the director's factory hooked to its `Create` (the switch); notes and tests as lane OR's standard
  lights.
  - **cPointLight** (`src/sg/cPointLight.{h,cpp}`, group cPointLight, factory 0xa47c90, class 0xc9c81ba9, 0x90 bytes)
    and **cSpotLight** (`src/sg/cSpotLight.{h,cpp}`, group cSpotLight, factory 0xa47cf0, class 0xc9c81bad, 0xa4 bytes):
    cStandardLightBase plus falloff, range, strength and an embedded shape (`src/sg/SGLightShapes.{h,cpp}`: the sphere
    for the point light, the cone Fit for the spot, StrengthOverBox / StrengthAt, the radiance cutoff). OnLightChanged
    reads the "lightRadianceRangeCutoff" setting through the framework (service 0x0ac1887e / 0x4bb0d269, settings slot
    9), so these tests build the game's allocator service (`svcfx::AllocatorScope`, Pitfalls). Bit-exact against the
    original (libm tan / cos / sqrt match). cHalfspacePointLight (nTSSG, 0x3c7de0) derives from the point light, so
    the point bodies stay live; the spot light has no nTSSG derivation, its bodies are in effect through its factory.
  - **cLinearFogLight** (`src/sg/cLinearFogLight.{h,cpp}`, factory 0xa47c30, class 0xac06a66f, 0x68 bytes: near
    +0x4c = 10, far +0x50 = 100, colour +0x54 = white) and **cDrawStateLight** (`src/sg/cDrawStateLight.{h,cpp}`,
    factory 0xa47b70, class 0xac06a676, 0x58 bytes: two flag bytes at +0x4c / +0x4d, both 1). Constant strengths 2000 /
    3000, records "5lf" / "5ds", their own event-manager cells (0x10f6148 / 0x10f614c) and missing-attribute record
    0x106ab68; the shared event registry 0x3a5d00 is an original call of the fog entry (the draw state's sits in the
    same file). Interfaces cILinearFogLight / cIDrawStateLight and kDrawState = 6 in `SGLightInterfaces.h`.
  - Tests: tests/sg_lights_point_spot.cpp (Factory x2, Slots, Persist, Events; 64 seeds) and
    tests/sg_lights_fog_drawstate.cpp (the same shape). Original calls left: 0xa49210 (point / spot registry),
    0x3a5d00 (fog / draw-state registry). Mutants: see notes/feedback/OT.md.
  - **Not done:** cEnvironmentCubeLight and cLightRefNode (Left: plans below). Slot 51 `GetColor` returns its out
    pointer (a coordinator catch); setter and GetParams eax returns are unverified (callers seen so far ignore them).

### cEnvironmentCubeLight and the rests (lane TC, N2r)

**N2r, lane TC (2026-11-01).** Done: cEnvironmentCubeLight whole (src/sg/cEnvironmentCubeLight.h: texture handle
at +0x4c through the texture manager 0xae8750 (slots 17 FindOrLoad, 18 / 19 refs, 24 GetInfo), four RGBA colours at
+0x50, all 1; Read takes the colours only at version 2; the game's Clone copies the texture but not the colours, kept;
factory hooked, 58 entries with its three template levels); the draw-state (36), fog (39) and spot (30) rests in effect
through their factory hooks, the destructor <-> deleting-destructor cycles and the cube constructor's unwind funclet
0xd71de3 in callers_handled. 0xa46ec0 is `shared_vf` over 17 classes: owning these lights doesn't change it (no entry, no
hook). Left: cLightRefNodeT / cLightRefNode and its level copies (below); the point light, cStandardLightBase, ambient
and directional rests and the standard levels (0x3c9030 etc.), live while the nTSSG lights derive from them; the nine
SGLights spot hooks (fold into cSpotLight, then callers); the cLightT copies 0x3c7cb0 / 0xa45a40 / 0xa45ac0 (not looked at).

### The SGLights spot hooks and the cLightT copies (lane TL, N2r)

**N2r, lane TL (2026-11-02).** Done: (1) the nine SGLights spot hooks (resource-face slots 7 / 8 / 9 / 11 / 15 / 16 and
IStandardLight 47 / 48 / 50 / 39) folded into cSpotLight: they were a hook-shaped class duplicating bodies our cSpotLight
already has; the class, hook table, status file and test (SGLights) are gone, nine entries joined cSpotLight.jsonl as
in effect through callers (the factory 0xa47cf0 makes ours). SG_PointSpotLights gained identity ops (slots 7 / 8, 9, 11)
on both sides, which close the coverage the removed test gave. (2) The cLightT copies: 0xa45a40 is
`cLightT<cIStandardLight, standard behaviour>`'s constructor, called by cStandardLightBase's 0xa46250 only (the ambient,
directional, point, spot and, through them, the nTSSG standard-derived lights); 0x3c7cb0 is `cLightT<cILight>` (cell
0x10da038), called by the nTSSG shade lights' 0x3c80b0 / 0x3c8120 only; 0xa45ac0 is the cube light's, already ours.
Both are base-part constructors that game-derived classes still call, so they are hooked, not callers: like cSGResource's
0xa3c270 (lane OE) the hook is our compiler's own constructor of the template, its address through a linker
`/alternatename` C name (src/sg/cLightLevels.{h,cpp}, table src/hook/tables/cLightLevels.cpp). Two linker facts: an
/alternatename does not make the linker pull an object out of a static library (a `/include` of a real symbol in the
object does: `TL_cLightLevels_Anchor`), and an explicit instantiation emits only user-provided members (cLightT's
constructor was `= default`, now `{}`). Tests: SG_StandardLights_Level (the game's ambient and directional lights, 0xa45a40
patched on one side, the whole Slots operation set) and SG_ShadeLightLevel (tests/sg_light_levels.cpp: the game's
cShadeLight by its own constructor, 0x3c7cb0 patched). Left: the inner constructors 0xa45d00 / 0xa45c00 / 0x3a4000 (now
reached only from dead originals) could become callers; the standard lights' bases (cStandardLightBase 0xa46250) are game code.

### cStandardLightBase, cAmbientLight and cDirectionalLight whole (lane VW, N2r)

**N2r, lane VW (2026-11-03).** Done: the three classes are ours in the game (src/sg/cStandardLight.{h,cpp}, table
src/hook/tables/cStandardLight.cpp, db/status/cStandardLight.jsonl): 77 functions, 5,012 B, verified.
- **Constructors and destructors.** cStandardLightBase's 0xa46250 / 0xa467e0 and the leaves' 0xa45d40 / 0xa45db0 /
  0xa465f0 / 0xa46630 are hooked to our compiler's own (the `/alternatename:_X=??0cX@nGZSceneGraph@@QAE@XZ` pattern of
  cLightLevels). The game's lights built on the base (the point light 0xa46060, the nTSSG AmbientFromLightMap 0x3c7d30,
  the binary-shadow 0x3c7e80 / 0x3c7fd0 and HalfspacePoint 0x3c7de0 lights) now run our base constructor and destructor,
  so the three classes' image vtables are stored by nothing that runs.
- **Slot bodies those game lights still reach** (their own vtables keep the image's entries) are hooked to static
  `__fastcall` adapters (`cStandardLightAdapters`: ecx the face, +0 the part, +0x2c the node, +0x34 persist) calling the
  class's bodies: 40 hooks. 28 more bodies are in effect through callers (the copy 0xa47eb0, GetTypeInfo 0xa4ac70, the
  deleting destructors and their thunks, the persist thunks, the level constructors 0xa45d00 / 0xa45c00 / 0xa45920 and
  the 6-byte shared StrengthOverBox / StrengthAt 0xa49520 / 0xa49530, referenced only by this family).
- **The level destructor cycle.** 0xa463d0 / 0xa465b0 / 0xa464f0 / 0xa46310 and their deleting destructors store the
  level vtables only among themselves: callers.py sees a cycle. It is cut with `callers_handled` on the deleting
  destructors' code calls and the two unwind funclets (0xd71e63 of the hooked 0xa46250, 0xd71da3 of 0xa45c00), so the 9
  entries rest on the constructor and destructor hooks (`traps.py --sync` names them).
- **Kept the game's** (other classes still reach them; not hooked under the family rule): the shared Amb/Dir Read
  0xa48ce0 (nTSSG vtables 0xdbf128 / 0xdbf2e4 / 0xdbfaa4 and the jmps 0x3c8f1f / 0x3c8f2a / 0x3c8f35), 0xa4a610
  (shared_vf_a4a5f6, vtable 0xe6a0bc), 0xa4ad50 (shared_vf_a4ad3a, 0xe6a0bc), 0x3a59c0 (nTSSG / ProjectiveTexture /
  point thunks), and the point light's 0xa47440 / 0xa4a170 (the HalfspacePoint vtables).
- **Test.** SG_StandardLights_GameBuilt (tests/sg_lights_standard.cpp): 64 seeds; each side builds 1-5 lights of any kind
  (its standard lights, the game's point light by 0xa47c90, the three nTSSG lights by their game constructors), then 24
  steps (event ids, Read into a fresh light through either persist face, more lights, the Slots operations); every hooked
  RVA is patched to ours on the second side. The point light's OnLightChanged 0xa48330 asks the framework for the
  settings service (0x0ac1887e / 0x4bb0d269) and its slot 9 GetProperty "lightRadianceRangeCutoff": the test fakes it
  with a seeded cutoff, present or not. Strengthened in passing: the Slots strength op had read past two stack arrays
  (a real box and AffineTransform3 now), and the reader queue is reset per record.
- **Gate.** The render_object noimage gate stays at 23: the rig isn't linked into render_object. Linking the
  thumbnail's ambient and directional lights would need cStandardLight.cpp and its levels (SGLightTemplates, the
  referent node Impl, the event registry 0xa49210, cSGResource) in render_object's object list, and the thumbnail's light
  setup to call `cAmbientLight::Create` / `cDirectionalLight::Create` instead of the factories through the director.
- **Left.** (Done since by lane 261124l, see SG-LIGHT near the end; kept for the record.) The rest of cPointLight (constructor 0xa46060, destructor 0xa46740, the slot bodies 0x3c90a0, 0xa47300,
  0xa48330, 0xa48bc0, 0xa48f30, 0xa4a2d0, 0xa4aaf0, 0xa4b0e0, 0xa48190 and the copy 0xa47f50 as adapters; then 0xa46b40,
  0xa4686a, 0xa49540, its persist thunks and 0xa48186 through callers; 0xa47440 / 0xa4a170 stay the game's for the
  HalfspacePoint vtables): the same pattern, and GameBuilt already builds the game's point light. shared_vf_2c4080
  (21 B, in cRenderTargetTexture's vtable and nTSSG::cLightRigManager's 0xdb582c) may not be hooked: the two are
  unrelated classes, so the family rule doesn't apply.

### What bit lanes OR and OT

  - **One name, two bases.** A light is a cSGResource and a node: a method on the node's interface with the same name
    and signature as one of cISGResource's / cIGZPersistResource's is ONE final overrider for both in C++. cIStandardLight
    slot 49 was first declared `GetName()`, which silently replaced cISGResource::GetName (slot 17, the resource's own
    name): the Persist test showed it as the original calling the pool's GetText where ours wrote the light's name.
    Slots 40 / 49 are `SetLightName` / `GetLightName` now; check every new light interface's names against
    cSGResource's (QueryInterface / AddRef / Release, Read / GetTypeInfo / Write / GetOwnerInfo are meant to be shared).
  - **The cSGResource part is read and written twice** by every standard light: cStandardLightBase's Read 0xa49070
    reads the cSGResource record and name, then cLightT's Read 0x3a5c30 reads them again (Write the same, 0xa4b250 then
    0xa4ad50). A reader script needs both records (leaf, base, cSGResource + text, cLightT, cSGResource + text,
    referent Impl, object-graph Impl, then the light's own fields).
  - **Release order inside Write** is visible only through the frees: the type-info name each Write releases after
    WriteTypeInfo. tests/sg_referent_node_impl.cpp notes the frees so far at the writer's slots 10 / 23 to see it.
  - **The clone context's hash is the identity** (CloneInto's std::unordered_map hashes a node pointer to itself, not
    std::hash's FNV): bucket placement, rehash and so the destructor's release order follow it.
  - **A light's Clone ignores its context** and answers through the clone's QueryInterface: an iid the clone does not
    answer leaves `*out` as the QI left it and the clone at count 0 (a leak on both sides; tests note it, never free it).
  - **mutate.py and a template header**: a header no status entry names as `src` (src/sg/SGLightTemplates.h) is refused
    unless `--force-filter`; the light tests reach it because every light derives from it (say so in the report).

- **What bit lane OT** (point, spot, fog, draw-state lights):
  - **A test that builds a light whose OnLightChanged reads a setting needs the game's allocator service.** The
    point / spot light looks up "lightRadianceRangeCutoff" through the framework with a GZServiceString key; with no
    allocator service the ORIGINAL side corrupted the heap (the first Slots run died inside the original). Put
    `svcfx::AllocatorScope allocator;` (tests/ts_services_fixture.h; namespace svcfx, not difftest) first in every test
    that makes such lights; it tears the allocator down itself.
  - **Check eax returns of slots declared void.** `GetColor` (slot 51) returns its out pointer and callers use it;
    setters and GetParams may return something too. Only GetColor is checked against callers; the rest are marked
    unverified in the status notes.
  - **A free is the only trace of a released type-info name.** Dropping the `Release` after WriteTypeInfo in
    Write survived until the Persist test wrapped the first Write in a `difftest::FreeRecorder` and noted the count.
  - **A status-less helper file** (SGLightShapes.cpp) needs `mutate.py --force-filter`, like the template headers.

## cLightRefNode / cLightRefNodeT / cLightRefAttributeNameIterator

### Result (lane TE, N2r)

**N2r, lane TE (2026-11-01).** Done: cLightRefNodeT / cLightRefNode whole (src/sg/cLightRefNode.{h,cpp}, Impl in
src/sg/cLightRefNodeImpl.h): `cRenderableNodeT<cILightRefNode, cLightRefNodeImpl, cLightRefNodeBehaviorTraits>`,
0x90 bytes, Impl at +0xc (light +0x70, held copy +0x74, -1 +0x78, flag +0x7c). Hooked: factory 0xa61a80, complete
constructor 0xa60c00, destructor 0xa60ea0, deleting destructor 0xa61150; every other class slot (52 entries, 4 hooked)
and the 23 level copies (constructors 0xa60a20 / 0xa60ae0 / 0xa60930 / 0xa60b40 / 0xa60990 / 0xa60a80, BT 0xa60920,
the seven level destructors and deleting destructors, the level-only slots 0xa63690 / 0xa61540 / 0xa61640 / 0xa61b30
and the +8 Release thunk 0xa63505) in effect through callers, all verified (db/status/SGNodeCopies.jsonl,
tests/sg_node_copies.cpp `LightRef*`); 74 verified, ~7.5 KB. The display list (vf30 / vf26) stays virtual (a fake
display list in the tests); N3 0xa66150 an original call. Slot 51 0xa611d0 is verified since lane TN (below). No entries: the 5-byte jumps 0xa63500 / 0xa63510 and the 6-byte leaf
0xa61ae0. Finding: setting partition flag 6 on a node that is not a partition makes the tree walk call slot 77
(0xa54910, AddLayer) where it means Clear, on both sides (undefined; the test leaves bits 1, 6 and 12 alone). Left:
Task 3 of the brief (the cLightT copies 0x3c7cb0 / 0xa45a40, folding the nine SGLights spot hooks into cSpotLight),
0xa61d90 (done by TN).

**N2r, lane TN (2026-11-02).** The slot-51 builder 0xa61d90 (the Impl's MakeIterator51: the group "lightsGroup" or the standard light's
name, the attribute id to name switch, unknown ids to the empty range) is ours and hooked, with the iterator it hands out
(cLightRefAttributeNameIterator, src/sg/cLightRefAttributeNameIterator.*, vtable 0xe704e4, pool 0x10f6340): constructors 0xa60bd0 /
0xa60ba0, Clone 0xa61810, deleting destructor 0xa61110 and the pool allocation 0xa60f20 in effect through callers. Next 0xa632b0,
Previous 0xa63350, Get 0xa618e0 and Advance 0xa611c0 are shared with cViewerRefAttributeNameIterator (vtable 0xe71d80, used by
original code at 0xa64470): ours reproduce them, never hooked. Test SG_LightRefNode_Names (64 seeds), 10 mutants killed.

## cRenderableNodeImpl / cRenderableNodeT (the renderable level)

#### N3 part 1: the renderable level (lane PX, 2026-10-29)

- **cRenderableNodeImpl** (`src/sg/cRenderableNodeImpl.{h,cpp}`, group cRenderableNodeImpl, tests/sg_renderable_node_impl.cpp,
  fixture tests/sg_renderable_fx.h): 0x70 bytes (the bounded Impl, then +0x60 the render-group mask (1 at construction),
  +0x64 a word slot 81 sets and the node persists, +0x68 the detail limit the constructor leaves, +0x6c zero). Thirteen
  members hooked: the constructor 0xadfff0, AddLayer / RemoveLayer by name 0xae00a0 / 0xae02a0, by bits 0xae00d0 / 0xae02d0
  (the detail limit refreshed only when the mask changes), CountLayers 0xae00f0, the names' range builder 0xae02f0,
  SetWorldTransform 0xae04b0 (the viewer's and light reference's slot 60, ret 0xc: three words, the pointer first), RefreshDetailLimit 0xae06b0, Read 0xae0140,
  IsKindOf 0xae03d0 (iid 0x1c585e30), GetTypeInfo 0xae03f0 ("cRenderableNode", version 5), Write 0xae04f0. Not hooked:
  0xadfe30 (a 5-byte thunk shared with the partition) and CloneInto 0xae0630 (73 B: it calls slots 80 / 78 / 81 of the
  clone, so it needs real nodes: do it with the viewer pilot).
- **cRenderGroupNameIterator** (`src/sg/cRenderGroupNameIterator.{h,cpp}`): the 16-byte iterator over the mask's named
  bits (vtable 0xe7c8dc). Its vtable is stored only by the constructors 0xadffc0 / 0xadff90, which only the builder
  0xae02f0 (hooked) and Clone reach, so its slots (Clone 0xae0050, Get 0xae0080, Next 0xae0680, deleting destructor
  0xae0030) are in effect through callers (trap on the builder's hook); the shared slots stay unclaimed.
- Original calls left: the render-group registry getter 0xaeb370 (slot 3 BitOfName, 4 Count, 5 NameOfBit) and the detail
  object getter 0xaead80 (slot 43 = the limit). Both are services (stand-ins in the test over their getters).
- tests/sgfx.h: the writer's SetUint8 argument kind is now "b" (a byte): the original passes the result of `sete` with
  garbage in the upper bytes.
- cIRenderableNode slots (SGNodeInterfaces.h): 77 AddLayer, 78 AddLayerBits, 79 RemoveLayer, 80 RemoveLayerBits, 81 the
  word, 82 Draw, 83 per class (viewer 0xa661a0 via 0xa64c30, two arguments; light reference 0xa61bb0, three; shape
  reference 0xa55430), 84 CountLayers (shared 0xa57ff0), 85 MakeLayerNames (shared 0xa58740), 86 the layer-state pair
  (shared 0xa58720).

**N3, plan for the rest (lane PX).** Not started: the viewer base. Order:
1. cRenderableNodeT (the template, slots 77-86 over the Impl above; the shared_vf bodies 0xa57ff0 / 0xa58740 / 0xa58720
   are referenced by the shape, light and viewer references, so hook them only once all three are ours) together with
   the first user, cViewerRefNodeT, so CloneInto 0xae0630 gets a node-level test.
2. cViewerRefNodeImpl (0x104 bytes; the Impl bodies are 0xae06d0-0xae1ed0, ~8 KB): constructor 0xae06d0 (453 B: it takes
   the director framework object and registers event 0xbcf4e33, then sets the layer mask to all ones), destructor 0xae08a0
   (releases the refs at +0x70, +0xa4, +0xa8 and the vector at +0x84..), the cull-and-draw walk 0xae09e0 (426 B: the
   viewer's frustum against the child's bound via Frustum::ClassifyBoxAt, then slot 27 of the node), the event handler
   0xae0c20, then ~40 small accessors 0xae0b90-0xae1ed0 (Get / Set pairs on the fields at +0x78..+0xe4, mostly under 30
   bytes: inline only; the bigger are 0xae1000 (233), 0xae10f0 (271), 0xae1200 (288), 0xae1340 (295), 0xae1550 (170),
   0xae1600 (220), Read 0xae0e20 (470), Write 0xae1ad0, CloneInto 0xae1cb0). Several call the service helpers 0xae82b0 /
   0xae8730 / 0xae8710 (not read yet). The fixture is the node world with fakes for the held refs (drawfx).
3. cViewerRefNodeT's own functions (0xa64400-0xa68a00: 0xa661a0 at 666 B, 0xa66eb0 at 1555 B, 0xa68060 at 1512 B,
   0xa656f0 at 1211 B, 0xa68a00 at 916 B), with the frustum (src/compgeom/Frustum.h).
4. cViewerRefNodeRecursiveT and its composition-tree copy (0xa69f70-0xa6c9xx, whose Impl has a vtable), then cViewer_LEGACY.
