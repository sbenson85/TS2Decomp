# Scenegraph classes: materials, shaders, apply strategies, textures and images

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
One `##` section per class or class family; read the section of the class you work on.

## cMaterialManager and the material iterators (cMaterialHandleIterator, cRenderShaderContextIterator), GetDetailObject

### M1a result (lane RD, 2026-10-30)

nGZSceneGraph::cMaterialManager (`src/sg/cMaterialManager.h`, 0x110 bytes, vtable 0xe78514, 39 slots: cIMaterialManager
15-37 on our cAbstractBehaviorTypeST template) is our class; the group is `db/status/cMaterialManager.jsonl` (23 entries,
all `verified`), the tests `tests/sg_material_manager.cpp`. cSceneGraphSystem Init, Shutdown and OnTick call our getter.
- **Hooked:** the getter 0xacc040 (a function-local static), MixHash3 0x98bf70 (lookup2's mix; used outside the
  manager too), the behaviour registry 0xacc550 (the game's cAbstractBehaviorTypeT instantiation 0xaca910 / 0xacab80 /
  0xacc4c0 still names it; its first-use holder 0xac8940 is in effect through it) and ResetEntry 0xacb170 (part 2's
  0xacbaf0 calls it).
- **In effect through callers** (trap `Hooks.nGZSceneGraph_cSceneGraphSystem_Create=1`, what callers.py rests on): the
  constructor 0xac9810, destructor 0xac9ee0, deleting destructor 0xaca420, QI 0xacc510, OnEvent 0xacba20, OnDeviceEvent
  0xacb780, CreateDeviceObjects 0xacbe90, Start 0xacbae0, Shutdown 0xacd8b0, OnTick 0xacda40, FlushPending 0xacb630,
  AddRefIndex 0xacb400, ReleaseIndex 0xaccb20, Reset 0xacb260, MarkAllStale 0xacac60, IsLoaded 0xacba60, GetInfo
  0xacc410, DestroyEntry 0xacb560.
- **Findings.** OnDeviceEvent's vtable call is slot 24 (+0x60, 0xaccfb0, args (0, 1)), the reload, not Reset (slot 25,
  +0x64); Shutdown and MarkAllStale call Reset. 0xacadd0 (the variant builder) is `__stdcall(Entry *, const VariantKey *,
  uint32_t flag)`, `ret 0xc`, no `this` (OnTick passes 0, 0xacce00 passes 1). The entry's set at +0x3c holds refcounted
  object pointers (released by the tree erase 0x16f520 and the entry destructor 0xac9df0): `std::set<Held>`, ordered by
  address (ours; only part 2 fills it). Entry +0x44 is a plain vector of words.
- **Tests.** SG_MaterialManager_Life (400 seeds: each side's object built by its own constructor in a static block or on
  the heap, state planted through the typed view, 4-27 random slot calls with the whole state noted after each, then the
  destructor or the last Release), SG_MaterialManager_Registry (600 seeds), SG_MixHash3 (20000 triples),
  SG_MaterialManager_Get (two-sided as lane RB's getter test: the original getter with its guard set hands out the image's static; ours one object each call with our vtable and the calls and contents of a manager the original constructor builds; 3 getter mutants killed). 25 mutants (build/rd_mm_mutants.json), all killed; before them the generators were checked to reach every value the original branches on (device codes, ready and Create failures at each index, jobs across the 25 ms budget, waiting entries with and without flag 2, references -1 to 2, stale flag, Reset by name / unknown / null with flags 0-3, QI ids).
- **render_object gate.** 134 -> 151 image references: 0xacc040 is gone; added are part 2's 15 forwarded bodies (the 13 slots, 0xacadd0, 0xae8750; about 7.4 KB, now linked because our manager is) and the registry's missing-attribute record 0x106fad0 / 0x106fae0 (as the other behaviour registries' records). M1a part 2 takes the 13 slots and 0xacadd0 out.

### M1a part 2 result (lane RE, 2026-10-31)

- **The in-game crash of RD's merge, and the thiscall correction.** 0xacadd0 (the variant builder) is `__thiscall` with
  `this` = the manager (`ret 0xc`: entry, key, flag). RD's OnTick called it `__stdcall(Entry*, key, flag)` and its test
  stand-in had the same wrong signature, so the test never saw it. In the game ecx was garbage, the original read a
  garbage "manager" for `mBuffersReady` and the 34 buffer pointers, and a string ("bnai", 0x69616E62) reached
  cDeviceStateDX::SetStreamSource / SetIndices. Fixed: `BuildVariant` is a member called with `this`, hooked at 0xacadd0;
  the new test has no stand-in for it (the original side runs the image's real one through the original object).
  Lesson for stand-ins: a stand-in's signature must be checked against the callee's `ret N` and the caller's ecx setup,
  not copied from the caller. The STL member layout was not the problem (same MSVC 14.40).
- **Done (verified, SG_MaterialManager_Life):** slots 19, 23 (0xacc630 is a 5-byte `jmp` to 0xacbaf0: not hooked
  itself, our slot 23 is `BuildEntry`'s body), 24, 26, 27, 29, 30, 32, 37, and the helpers 0xacadd0, 0xacce00, 0xacbaf0,
  0xacc640 (hooked). Slot 30's return value is junk (eax left by a vector `_Tidy`), noted as 0, not compared. Slot 27
  hashes the object itself in both branches (ORIGINAL-BUG marker); LoadStale (0xacb470) takes the text of the map
  *key* (node +0x10), not of `entry.name` (+0x18): found by planting entries whose name differs from their key.
- **Tests / mutants.** Life gained ops 16-27 (FindOrLoad, AddMaterial, ReloadAll, Register, Unregister, LoadStale,
  Slot30, IsAvailable, GetInfoByName), fakes with colliding hashes and hash-equal comparison, planted unnamed entries.
  41 mutants (build/re_mm_mutants.json, re_mm_mutants2.json): 40 killed, 1 equivalent (ReloadAll with a name ignores
  its flags, so passing 1 from Slot30 cannot differ).
- **Leftovers (M1a part 3):** slots 22 (0xacd2d0, 1282 bytes, five arguments), 34 (0xaca850), 35 (0xaccc00), 36 (0xacd7e0)
  still forward to the image (`OriginalFunction`); also called: 0xae8750 (shared getter; stays), 0xae8980 (the material
  parser's cached getter, M1b) and 0xae7340 (the "#" name strip, in FindOrLoad).
- **render_object gate.** 151 -> 143 image references.

### M1a part 3 result (lane RF, 2026-10-31)

- **Done (verified, SG_MaterialManager_Life):** slots 22 (0xacd2d0, thiscall `ret 0x14`: index, key*, queue, refA,
  refB), 34 (0xaca850, `ret 4`), 35 (0xaccc00, `ret 8`), 36 (0xacd7e0, `ret 4`). 34-36 return a 12-byte
  `{clone of begin, begin, end}` through a hidden pointer (callee pops); all four read ecx as the manager. No
  `OriginalFunction` left in cMaterialManager except 0xae8750, 0xae8980 and 0xae7340 (the brief's).
- **Slot 22.** Find; on a miss BuildVariant, and when the queue *byte* (`cmp byte`, not the dword) is set the keys the
  variant implies: for the key's own bits-11..14 field and then for each of the entry's words, the blob keys
  (running sums of blob words 1-12 packed as nibbles, each sum or-ed in whole), the flag keys (byte5c set: the key with
  mask `0xf0007ff9` cleared, then with related formats refA, refB and both put in) and the blob keys of those; the keys
  not already variants go into a `std::set` ordered as memory (memcmp), and one job each is pushed with the entry's name
  (a fresh cell assigned the name) and the vertex format `slot[key.w2>>4&0x7f]` of the formats manager. ORIGINAL-BUG: a
  key the parser fails on returns the variant table's head node's value word (never set); ours returns null.
- **Slots 34-36.** The iterator objects are the game's (vtables 0xe785b4 handle iterator, 0xe785d8 render shader
  context iterator = variants, 0xe785fc shader iterator = listeners B; 0x10/0xc/0xc bytes from the fast allocators
  0x10f6818/24/30). Ours allocate them from those pools in the original's order (end, then begin), set the vtable, the
  position (handle iterators skip holes) and hand out `Clone` of begin, then count cursor, begin, end. Their other
  slots (Clone, IsEqual, Get, Next, dtor; shared bodies) stay the image's and are called through the object, as the
  rule for originals that receive our objects asks.
- **Test.** Life gained ops 28-31 (EntryRange, VariantRange, ListenerRange, GetVariant) and a richer Plant (blobs with
  random words, words, byte5c, derived keys that coincide with planted variants, duplicate keys): the pools are test
  pages, each iterator's words are noted, a clone is walked with the iterators' own Clone/IsEqual/Get/Next and released.
  A listener without the face leaves an uninitialised stack word in the original's Get: not compared.
- **Mutants:** 24 (mask constants, flag-bit values, nibble shift and sum, blob position range, byte-vs-dword queue,
  memcmp order, byte5c, a/b tests, loop bound of the flagged keys, skip-existing, words loop, format index, empty
  guard, allocation order, hole skip, base key, bits shift, refA/refB swap): 23 killed, 1 survived (AddRef order of the
  clone/begin/end: different objects, unobservable, equivalent).
- **Lesson.** A temporary `fprintf` probe in a test whose sides compare heaps allocates a stdio buffer (0x1000) on the
  side that runs first: it looked like a leak in the original and cost an hour. Use the log, not stdio, in such tests.
- **Leftovers:** (the three iterator classes are ours since lane TI, see "H2r result") the three iterator classes (vtables, Clone/IsEqual/Get/Next/dtor, shared bodies: the pools and vtables
  are now referenced from our code); 0xae8750, 0xae8980 (M1b), 0xae7340.
- **render_object gate.** 143 -> 147 image references: the four forwarded slot bodies are gone (-4), but our code now
  holds the three iterator vtables, two data addresses beside them (0xe785e4, 0xe78608) and the three pool statics
  (+8). The next step for these is the iterator classes themselves.

### H2r result (lane TI, 2026-11-01)

- **GetDetailObject 0xaead80 hooked** (verified; src/sg/DetailObject.cpp, tests/sg_detail_object.cpp: SG_DetailObject_Get over cache x slot-9 answer, SG_DetailObject_Throws for the unwind). Callers in our code call ours; tests/sg_renderable_fx.h and tests/ts_nhood_sg_manager.cpp use `shape::StandIn`. No `original_calls` names it any more.
- **The M1a iterator classes are ours** (src/sg/cMaterialIterators.*; tests/sg_material_iterators.cpp, one test per class: the same seeded script on the game's objects and ours, every slot called through the vtable, noting the answer, the object's words and all three pool headers). 24 RVAs verified and in effect through callers (the only creators are cMaterialManager's range slots 34-36, which now build ours): constructors 0xac9610 / 0xac95e0 / 0xac9b20 / 0xac9b00 / 0xac9b60 / 0xac9b40, vtable-store bodies 0xac9de0 / 0xaca0c0 / 0xaca0d0, operator new 0xaca0e0 / 0xaca110 / 0xaca140, delete 0xaca170 / 0xaca1f0 / 0xaca270, Clone 0xacaca0 / 0xacacd0 / 0xacad00, deleting destructors 0xaca3e0 / 0xaca450 / 0xaca490, Get 0xacb130 / 0xacb150, Next 0xacc4b0.
- **Not hooked, shared with other classes:** QueryInterface 0x178b20, AddRef 0x148fb0, Release 0x1a84c0, IsEqual 0x17b680, handle Get 0x46390, handle Next 0xacc480 (also cTextureHandleIterator and cStringHandleIterator: it goes with them). Our slots behave identically and the vtables are ours.
- **Quirk:** the shader iterator's Get returns an uninitialised stack word when the listener's QI fails; ours returns null (the test's listeners always answer).
- **Equivalent mutant:** freeing a block through another pool's object changes nothing (Free works from the block's page).
- **Left in H2r:** cShapeRefNode rest, the material-block helper 0xa53cf0. TE's task 3 (cLightT copies 0x3c7cb0 / 0xa45a40, the SGLights spot hooks) not started.

## cMaterialParser / cMaterialAttributes

### M1b result (lane RH, 2026-10-31)

- **Class.** cMaterialParser is ours (`src/sg/cMaterialParser.{h,cpp}`, 0x304 bytes, virtual bases): the cBaseParser part at
  +0, vbptr at +8, faces at +0x2e8 (cIGZUnknown), +0x2f0 (cIBaseParser, 51 slots) and +0x2fc (cIMaterialParser, 9
  slots), vtordisps at 0x2e4, 0x2ec, 0x2f8. `cSceneGraphSystem::Init` now constructs it through our `Construct(1)`.
- **Done (verified, tests/sg_material_parser.cpp, 11 tests):** the constructor 0xacec90, destructor 0xacf040, deleting
  destructor 0xacfd90, Initialise 0xad8ba0 (9 commands + 14 functions by table), ResetBlocks 0xada9d0, ResetState
  0xad13c0, EraseCell 0xadc8a0 (calls the image's 0xae87d0 for real on both sides), QueryInterface (thunk 0xadc7e9)
  and IsStateOne (thunk 0xad8b6c). The other 47 shifted-face thunks (14 bytes, forward to cBaseParser adapters) and the
  8-byte own thunks are hooked rows in `src/hook/tables/cMaterialParser.cpp`, checked by shape and forwarded arguments
  (MaterialParser_FaceThunks, no mutants: forwarders).
- **Unhookable bodies.** 0xad8b80 (IsStateOne) and 0xadc800 (QueryInterface) are not function starts for hookspec: only
  their thunks are hooked, the bodies stay the image's and are reached only from those hooked thunks.
- **Mutants:** 16 tried, 16 killed. Weak spot: a block command made plain is caught only by MaterialParser_Whole (which
  registers into the real cBaseParser), not by MaterialParser_Initialise.
- **Test traps worth knowing.** A vtordisp of d moves the face by d: the object's save/restore window must not cover the
  face's vtable pointer or vbptr (vtordisps 0x20..0x3c, allocation kSize+0x80). The head word +0xc of each map has
  uninitialised upper half in both sides (compare 16 bits). The destructor's real cBaseParser::Destruct needs a
  CodePatch when the object holds junk.
- **render_object gate.** 147 -> 157 image references. Our constructor now holds the vtables of cMaterialParser (4
  addresses) and cIMaterialParser (3) and a few data addresses, the price of installing the original's vtables;
  the old constructor call is gone (-1). The next step is the vtables (the 64 slots below).
- **Leftovers:** the cached getter 0xae8980 (still original in cMaterialManager, cTSSGSystemLifecycle and
  cTSCommonSystem; not switched here).

### M1b part 2

| item | note |
|---|---|
| 0xacfe00 (ret 8), 0xad03e0 (ret 0x10), 0xad0d90 (ret 0x14) | slots 4, 6 and 7 of the material face (1.3-2.5 KB each), not started; disassembly via `classinfo.py --disasm`, the Ghidra server was down |
| 0xad8b80, 0xadc800 | bodies behind hooked thunks: need `missedfuncs` entries before they can be hooked |
| cMaterialAttributes | 0x28 bytes, vtable 0xe76188, 16 slots, factory 0xaaa3c0 -> constructor 0xaa9e40 (named by lane RH) |
| the 64 slots as our own vtables | removes the vtable address references from the constructor |

#### M1b part 2 result (lane RI, 2026-10-31)

- **Done (verified, 3 more tests, 14 in the file):** cIMaterialParser slots 0 SetPair 0xadcb90, 1 RemovePair 0xadc930, 2
  SetAlias 0xadca70 and their thunks (0xadcb84, 0xadc919, 0xadca5c). They work on the string-pool cells (`OwnedCell`,
  now with the original's copy/assign semantics: addref on copy, Assign = slot 6 on the source, slot 7 on the old value)
  in the sorted `vector<CellPair>` lists (group 0 = `mCells2d0`, groups 1.. = `mMap2c8[group]`, made when missing) and the
  alias map `mMap2dc`. They call nothing in the image (the cells go through our service access).
- **Tests:** MaterialParser_SetPair / RemovePair (600 rounds) and SetAlias (400), over prepared lists (duplicates, the
  empty cell's key, spare and exact capacity, front/middle/end insert, found/not-found, name 0, group 0, absent group);
  they compare the service log, frees, list sizes/capacities/cells, the second map and the rest of the object.
- **Mutants:** 6 tried, 6 killed (erase the last of equal keys, alias target opened with flag 1, assign the name instead
  of the value, RemovePair name-0 test, insert position, group-0 test).
- **render_object gate:** 157, unchanged (the constructor still installs the image's vtables).
- **Left:** the three large slots above (the cell-list machinery and 0xacf3f0/0xacebc0 helpers they need is now in
  `cMaterialParser.cpp`, reuse it), the vtables as ours, cMaterialAttributes.

#### M1b part 3 result (lane RL, 2026-10-31)

- **Done (verified, 3 builder tests and 2 body passes, 17 tests in the file):** material face slot 4 ParseDefinition
  0xacfe00 (thunk 0xacfdee), slot 6 BuildShader 0xad03e0 (thunk 0xad03d5), slot 7 BuildErrorShader 0xad0d90 (thunk
  0xad0d79), and the bodies 0xad8b80 IsStateOne and 0xadc800 QueryInterface (missed-functions entries added; their
  Ghidra names wait for the coordinator's reload, `annotate` refuses an address with no function). Every builder test
  round runs either the thunk with a random vtordisp or, every third round, the body directly (`RunSlot`).
- **Facts (confirmed by the tests):** the three builders' EH try maps catch only `nGZCommandParser::cError` by
  reference (0xad024b and 0xad110a continue, 0xad0b8f sets status 3); any other exception propagates with the locals
  unwound, so the fakes throw both a real cError (game vtable 0xda5060) and a foreign type the test catches.
  ParseDefinition reads definition slot 22's *answer* (value pair fetched first, then the name pair, sets (name[0],
  value[1])); BuildShader's pair loop reads slot 22's *out buffer* instead, which the original leaves uninitialised when
  the definition doesn't write it (our fakes always write it). BuildShader statuses: 2 no script, 1 state 6, 3 nothing
  built or cError, 0 built (+0x200 handed out with AddRef); no usable device (0x18ae40, slot 35) gives the framework's
  stand-in. BuildErrorShader reasons 1..4 pick a Visualize* script (jump table 0xad12b0); it AddRefs +0x200 with no
  null test (ORIGINAL-BUG, kept). All three still call 0xae87d0 through `OriginalFunction` (`original_calls`).
- **Mutants:** 20 tried, 20 killed (18 on the builders and the cell-variable helper, incl. `catch (...)` for cError;
  one each on IsStateOne and QueryInterface's AddRef).
- **Smoke failure and fix:** the first merge crashed in game (15 of 18 runs, null read in CreateLine under BuildShader).
  The definition's slot 8 object is a cSGResource and its slot 22 is CopyKeyTo, which writes a whole 16-byte
  `cGZPersistResourceKey` (the +0x1d4 word is its group). Our buffer was 8 bytes; the fake wrote only 8, so the tests
  never overran it, while the game's key overwrote the script text pointer next to it. The original's frame leaves 16+
  bytes. Fixed (buffer is the key), the fake writes the whole key, mutants key-8-bytes and key-word-type killed.
  Lesson: a fake's out-parameter writes must be the real callee's full size, not what the caller reads.
- **render_object gate:** 145, unchanged (the constructor still installs the image's vtables, so the slots stay
  referenced; the vtables as ours is what moves it).
- **Left:** the 64 slots as our own vtables, then cMaterialAttributes (not started: budget), 0xae87d0.

### M1b part 4 result (lane RM, 2026-10-31)

- **Done:** cMaterialParser's vtables are ours: the primary (5 slots), the cIGZUnknown face (3), the cIBaseParser face (51) and
  the cIMaterialParser face (9), plus the three vbtables, hand-built in `src/sg/cMaterialParser.cpp` (`kOwn*`). Each face
  slot is a `VtordispThunk<Adapter>` (this class's bodies) or a `ParserShiftedThunk<Adapter>` (cBaseParser's and
  cLODLevelsTable's bodies, face less vtordisp less 0x138); the cIBaseParser face's slots 32 and 33 share EvalInt as in the
  game. The primary's slots 2 and 3 are the folded field-0x158 setter and getter (`SetField158`/`GetField158`). The
  constructor and destructor store our tables; the virtual bases' own constructors are not called (their stores are all
  overwritten before anything reads). Primary slot 1 and 4 are cBaseParser's `SetVariable` and `DropDefinitionsOfLevel`.
  Every slot body is ours; no slot is an `OriginalFunction` forwarder. The Ghidra names IsStateOne (0xad8b80) and
  QueryInterface (0xadc800) are recorded.
- **Tests:** `MaterialParser_VTables` (tests/sg_material_parser.cpp): an object built by our constructor, every slot of every
  face called through the table with random vtordisps, compared with the thunk and body rows (hook, target, forwarded
  arguments); slots 2 and 3 by behavioural set/get dispatch; the vbtable words and the vtable words of the whole object
  checked. Construct/Destruct tests normalise our table addresses to the image's.
- **Mutants:** 5 tried (slots 30/31 swapped, SetPair/RemovePair swapped in the material face, vbtable offset wrong, setter
  adds 1, AddRef/Release swapped); the first four killed, the last (5) was not re-run after the cleanup (see feedback).
- **render_object gate: 145 -> 172 (worse).** Owning the vtables roots every slot, so /OPT:REF keeps the whole cBaseParser
  and command-parser code that nothing used to reach, and those bodies reference 38 more original-image addresses
  (cparser*.obj, directoryscan, expressionevaluator data; cCommand and cError vtables). 11 references went away (the
  cMaterialParser/cIMaterialParser vtables and four data words). Original functions 45 -> 46 (0xae87d0, called by the
  BuildErrorShader body). The gate rises until those classes are ours too: cBaseParser's data tables and the command
  classes are the next group.
- **Left:** cMaterialAttributes (item 2): done in part 5.

### M1b part 5 result (lane RO, 2026-10-31)

- **Done:** cMaterialAttributes (0x28 bytes, vtable 0xe76188, 16 slots) is our class (`src/sg/cMaterialAttributes.*`,
  hook table `src/hook/tables/cMaterialAttributes.cpp`, status `db/status/cMaterialAttributes.jsonl`). The factory
  0xaaa3c0 is hooked (`CreateMaterialAttributes`); the constructor 0xaa9e40 and destructor 0xaa9fe0 are folded into the
  class; slots 3-14 and 15 (deleting destructor) are our methods. 0xae87d0 is ours (`OpenNameCell`, hooked) and
  cMaterialParser's two call sites call it; its `original_calls` fields are gone.
- **Layout decision: our own containers, not the original's node layout.** Nothing outside the class reads the members:
  the vtable is referenced only by the constructor and the destructor, the constructor is called only from the factory,
  the destructor only from slot 15, and the factory's address is stored only in the cDllCOMDirector table. So the members
  are `std::string`, `std::map<uint32_t, std::vector<Attribute>>`. The MSVC release layouts of those happen to coincide
  with the original's (map head at +0x20, size at +0x24, node key at +0x10, vector at +0x14/+0x18, a 0x28-byte Attribute
  with the width at +0x18 and the data vector at +0x1c), and the test uses that to walk the game's object raw and compare
  it with ours; static_asserts pin the sizes and offsets.
- **Slots:** 4 AddAttribute calls the source's key, width, size, fill in that order and sorts the group by name ignoring
  case with `std::sort` (the image's introsort and ours order ties the same; `stable-sort` was killed, so ties are
  tested). 14 ReadAttribute hands the stored data to the source's slot 2 and returns its result. 9 GetAttributeCount
  returns count + 1 for a present group (0 for none). AddRef, Release and the count are the folded shared bodies
  (`shared_vf_148fb0`, `16e890`, `15e970`): ours implement them for our objects, the game's bodies are unclaimed and not
  hooked.
- **Documented differences (original undefined):** absent keys in ReadAttribute, GetGroupKey past the count and
  GetAttribute past the group's end dereference bad memory in the original; ours return 0 or zeroed output. The tests stay
  inside the defined range for those.
- **Tests:** `SG_MaterialAttributes_Slots` (tests/sg_material_attributes.cpp): random op sequences through the outer
  slots on the game's object (original's vtable, built by the original constructor) and ours, comparing every result and a
  raw dump of the state after each step; the sources are fakes that log every call and write the whole out-buffer.
  `SG_MaterialAttributes_Create`: fresh state and the allocation blocks/bytes against the original, final release frees.
  `SG_OpenNameCell`: the original against ours for a nonzero and a zero name, with a fake service cell.
- **Mutants:** 25 tried (QueryInterface iid and addref, Release result and delete, GetName empty, SetName result, IsEmpty,
  sort case/stable/none, width order, GetGroupKey, GetAttributeCount, GetValueCount, ValuesBefore, FindAttribute
  position/name check/zeroing/case, GetAttribute position/index, ReadAttribute index/result, OpenNameCell flag/invalid);
  25 killed, 0 survived, 0 invalid.
- **Left:** cBaseParser's data tables and the command classes (the gate rises until those are ours; see part 4).

## cMaterialDefinition

### M2a result (lane RP, 2026-10-31): cMaterialDefinition, the structure and the object's bodies

- **Done:** nGZSceneGraph::cMaterialDefinition (the TXMT resource, class 0x49596978, 0x58 bytes from RZFastFixed0x58
  0x10f6704) is our class: `src/sg/cMaterialDefinition.*`, hooks `src/hook/tables/cMaterialDefinition.cpp`, status
  `db/status/cMaterialDefinition.jsonl`. Shape `cMaterialDefinition : cSGResource, cIMaterialDefinition` (face +0x2c,
  vtable 0xe76278, iid 0x49596972; the primary vtable 0xe76240; the virtual base cISGResource at +0x54 with its vtordisp
  at +0x50, vtable 0xe762e8). Members: name cell +0x30 (case-insensitive, 0xae87d0), type cell +0x34 (case-sensitive,
  0xae88d0), `std::vector<MaterialProperty>` +0x38 ({name, value} cells sorted by strcmp of the name), and
  `std::vector<MaterialTexture>` +0x44 ({name cell, texture handle} sorted by strcmp). QueryInterface: 0x4db89b60 gives
  the +0 part uncounted, the face iid gives the face counted. Records 18 / 19 answer "_txmt" / "5tm".
- **Switch:** the director's factory 0xaadf20 is hooked to `Create`; the constructor 0xaad1c0 is called only by the
  factory and the game's Clone (slot 7, held only by the class's own vtable), so no game object carries the class's
  vtables and every slot, the constructor, the destructors and the pool new / free are ours through the factory
  (`in_effect: callers`, trap `Hooks.nGZSceneGraph_cMaterialDefinition_Create=1`). Also hooked: 0xae88d0
  (`OpenNameCellCaseSensitive`, the flag-1 twin of RO's OpenNameCell) and 0xaaef20 GetTypeInfo (`GetTypeInfoAt`, a
  thiscall with a hidden out, ret 4, `this` unused), because the game's Write 0xaaefc0 calls it directly.
  0xaad4b0 (pool free) has one more reference, code:0xd75b04: the EH unwind funclet of the pool new inside the factory /
  Clone, both of which are ours, so it is unreachable.
- **Not ours (the entry points, the next part):** Read 0xaae280 (slot 3, 2574 bytes; adjustor 0xaae270), Write 0xaaefc0
  (slot 5, 425 bytes; adjustor 0xaaefae) and slot 14 0xaad850 (1677 bytes, `MergeVectorProperties` in our header: it
  rebuilds the properties, calling the sort 0xaac4e0 and OpenNameCellCaseSensitive). Ours forward to them through
  `OriginalFunction` with `this` = the face; the layout is the game's, so they work on our object. The texture handle's
  operations (0xae8240 copy, 0xae82e0 assign, 0xae82b0 destroy, 0xae8710 reset, 0xae8260 from id) and the manager getter
  0xae8750 stay the game's (shared with every class holding a texture; `original_calls`).
- **The STL:** insert 0xaaab80 / 0xaaf270 and equal_range 0xaacea0 are the toolchain's instantiations (library code, no
  entries; 0xaacea0 byte-matched by `tools/stlprobe/probe_cleancore.cpp` FAM 5, lane 261204c); ours use
  `std::vector::insert`, `std::lower_bound` and `std::equal_range`.
- **Tests** (`tests/sg_material_definition.cpp`): `SG_MaterialDefinition_Life`, 200 seeds of random slot sequences on
  the game's object (factory 0xaadf20) and ours (`Create`), comparing every result and raw state dumps, then the final
  Release, the pool's free list, the string pool's and the texture manager's per-handle counts, and that ours leaves no
  heap blocks; fakes for the string pool 0x10f9070 (interns by flag, so a wrong-case open shows), the texture manager
  0x10f8f94 and the 0x58 pool. Vector moves copy and destroy elements in a different order between the two STLs, so the
  order of the count calls is not compared, only the final counts and that none went negative.
  `SG_OpenNameCellCaseSensitive` (400 cases) and `SG_MaterialDefinition_GetTypeInfoAt` (the adapter against 0xaaef20).
- **Mutants:** 55 (QueryInterface face / self / null out, records 18 / 19, type info name / version / adapter result,
  Clone's name / type / textures, ClearProperties, name and type case, SetProperty's open order / replace / append /
  case, AddTextureById's found entry / handle / case, AddTextureByName's reset / case, IsEqual and IsEqualProperties
  field by field, the getters' null text, GetProperty, Find / FindNoCase, the counts, the sort order, 0xae88d0's flag and
  null case, the delete, AddRef, owner info, GetResourceConst, the constructor, the destructor, the pool new): all killed.
  Three (the count checks of IsEqual / IsEqualProperties and IsEqual's texture-name check) survived the first run:
  random objects almost never agree on everything else. A scripted case on every fifth seed now builds those near-equal
  pairs (a cleared object against one holding a null-name, null-value property, whose cells equal the reset cells past
  the other's end; two objects differing in one texture's name; textures against none), and the second run killed them.
- **Gate** (render_object, `-DTS2_NOIMAGE_FORCE=ON`, same tree): before 165 references (88 data, 36 vtables, 2 original
  data, 39 original functions, 7191 bytes), after the same. The class is not linked into render_object yet:
  `standalone/render_object.cpp` line 116 still maps class 0x49596978 to `NotOursYet<0xaadf20>` (87 bytes, the only
  reference this lane touches). Switching it to `Create` drops that, but links the class's own original calls (Read,
  Write, 0xaad850, the texture-handle helpers 0xae8240 / 0xae82e0 / 0xae82b0 / 0xae8710 / 0xae8260 and the manager getter
  0xae8750), so the gate goes down only once the next part and the texture handle are ours.
- **Next part (a Sonnet lane can take it):**
  1. Read 0xaae280: version-dependent (the type-info version is 0xb; below 10 the textures come through 0xaac880, a
     recursive 924-byte body next to the sort 0xaac4e0: check `tools/libmatch.py` first, both look like std::sort
     instantiations, i.e. library code). It reads the cSGResource part, the name, the type, the property pairs and the
     texture names, and calls 0xae7340 (a shared 286-byte string helper used by about 40 functions: not this class's,
     leave it the game's or take it as its own lane). Test: feed recorded TXMT streams (and fuzzed ones) through a fake
     cIGZPersistReader on both sides, compare the dumps the Life test already has (`Dump` in the test file).
  2. Write 0xaaefc0: the type info (ours, 0xaaef20), then the members; test with a recording fake writer, both sides,
     and a round trip Read(Write(x)).
  3. Slot 14 0xaad850: random property sets through the Life test's ops, then the slot, compare the dumps.
  4. Then drop the forwarding slots' `original_calls`, and the GetTypeInfo hook can stay (it is the adapter at its RVA).
  5. `standalone/render_object.cpp` line 116 (`{0x49596978, &NotOursYet<0xaadf20>}`, not this lane's file) can switch to
     `&nGZSceneGraph::cMaterialDefinition::Create`.
  Note (RP follow-up, SG_MaterialDefinition_ReadWrite): slot 14 0xaad850 loops to `count - 2` unsigned: under 2 properties it
  wraps (~4 billion empty passes). Keep it as `// ORIGINAL-BUG:`; the test calls slot 14 only with 2 or more. That test
  (originals on our object, 300 seeds) is the ready-made test for steps 1-3.

### M2a part 2 result (lane RR, 2026-10-31): cMaterialDefinition's Read, Write and slot 14 are ours

- **Done:** Read 0xaae280, Write 0xaaefc0 and MergeVectorProperties 0xaad850 are ours (`src/sg/cMaterialDefinition.cpp`);
  Create's forwarding `original_calls` are gone. The class's remaining original calls: the texture manager and handle
  operations (0xae8750, 0xae8240, 0xae82e0, 0xae82b0, 0xae8710, 0xae8260) and 0xae7340 (cdecl `(cRZString *out,
  const char *text, uint32 group, uint32 0)`: resolves a group-prefixed text; Read uses it for "textureName" values
  when the reader's group is nonzero, Write for every value with group 0).
- **Reader/writer slots used:** reader 0x28 GetUint32, 0x58 GetGZStr, 0x68 ReadTypeInfo, 0x70 GetGroup (no arguments;
  the header stops at slot 26, so slot 28 is called by raw index); writer 0x28 SetUint32, 0x5c WriteRZCharStr, 0x70
  WriteTypeInfo.
- **Read:** version < 8 reads and drops a string; value cell opened before the name cell; version < 11 rewrites an old
  vector text ("(1 2 3)" or "[1 2 3]" without a comma, length >= 5: brackets removed, the first space after each word
  that another word follows becomes ','); version < 10 sorts properties and textures after reading; version > 8 has
  the texture list. **Slot 14:** suffix "XYZ", a run of up to three names differing only by the last letter merges into
  one "base" property "v1,v2,v3" unless "base" exists (then only the answer is false when its value differs); skipped at
  exactly 2 properties. The unsigned `count - 2` bound is kept (ORIGINAL-BUG); under 2 properties it wraps.
- **Sorting:** the original's 0xaac4e0 / 0xaac880 are std::sort instantiations; ours use std::sort with the same key
  (strcmp of the name text). The test now generates up to 62 properties with duplicate names and different values
  (past the 32-element insertion-sort cut), and the order of equal keys matches in all 300 seeds.
- **Test:** SG_MaterialDefinition_ReadWrite now runs the game's Read/Write/slot 14 on the game's object against ours
  on ours; slot 14 runs in both read rounds. Mutants killed: see notes/feedback/RR.md.

## cShader / cShaderInit

### M2b: cShader part 1 (lane RT, 2026-10-31): 8 body hooks verified; cShaderInit not started
Done as the body-hook split (game vtable, constructor and factory stay; src/sg/cShader.*, tests/sg_shader.cpp,
db/status/cShader.jsonl): slots 0 (0xaa6950), 3 (0xaa6b30), 7 (0xaa6470), 11 (0xaa69e0), the pass helpers Reset
(0xaa6b60), Equals (0xaa6510), EndState (0xaa6e50) and the vector comparison 0xaa3d20. All verified by differential
tests (8 run, 0 failed; 41 mutants, 41 killed). Pass Reset still calls the original 0xae8730 for valid texture handles
(original_calls); its test plants a fake texture manager at the image cache 0x10f8f94.
Quirks reproduced: slot 7's QueryInterface out slot is its own argument slot, so an unwritten answer still holds `other`;
slot 11's flag dword is the ctx pointer's stack slot with the low byte replaced; ORIGINAL-BUG: a 0-pass shader loops 2^32
times in slot 11 (reproduced, not tested). Not hooked on purpose: base QI 0xaa6920 and Release 0xaa69a0 (shared template,
M3), slot 2 (5-byte jmp), slot 9 (7 bytes), slots 1/4/5/6 (shared bodies).
Left after part 1: see part 2 below.

### M2b: cShader part 2 (lane RV, 2026-10-31): 11 more body hooks verified; slot 8 Build and cShaderInit left
Hooked and verified (src/sg/cShader.*, tests/sg_shader.cpp): slot 10 (0xaa6c80), ShaderPass::Validate (0xaa6e80), slot 12
Dump (0xaa65e0), deleting dtor slot 13 (0xaa4e60), dtor body (0xaa4d70, writes the base vptr 0xe758a0), pass-vector
destroy (0xaa4ce0), Pass dtor (0xaa4ea0, original_calls 0xae82b0 texture handle destroy), class operator new/delete
(0xaa4d90, 0xaa4dc0, pool 0x10f6654), ctor (0xaa4a40) and factory (0xaa4fa0). Mutants: destroy path 9/10, ctor and
factory 6/6, slot 10 and Validate 8/8, Dump 5/6. Survivors are unobservable: the sized-delete size argument, and the
local cRZString Destruct in Dump (the cRZString allocator is outside the harness's counting).
Quirks: Validate's EH catch funclet (0xaa70e0, line 0x23a) is not reproduced (nothing in our code throws there); Dump's eax
at return is undefined and is treated as void; the pool's empty-list page refill is game code, not reached by tests.
The ctor and factory are ours, so render_object's class 0xebfb3834 can switch from NotOursYet<0xaa4fa0> (the game vtable
and slot 8 stay original until Build is done).
Left: slot 8 Build (0xaa5030, 939 B, ret 0x14; callees 0xaa53e0, 0xaa45e0, 0xaa47f0 and the Pass copy ctor 0xaa4ae0 may
stay OriginalFunction), the Pass copy ctor 0xaa4ae0, then cShaderInit (27 slots).
Original analysis (written before the code; its "cannot split" reasoning applies only to a full-class takeover):
Facts gathered (from the binary; re-derive offsets with tools/classinfo.py --disasm):
- cShader (size 0x98, pool 0x10f6654, page-mask free): +4 refcount, +8 enabled byte, +0xc..0x14 vector of 0xa4-byte
  Pass, +0x18 range table (13 pairs of uint, all 0xffffffff after the ctor, hashed by 0x98bff0 into +0x94), +0x80 first
  pass pointer, +0x84 dword, +0x88 pass count, +0x8c..0x8f flag bytes, +0x90 byte. The closure is self-contained: only
  the factory 0xaa4fa0 (referenced by the cDllCOMDirector ctor) creates it; vtable 0xe758dc is referenced only by the ctor
  0xaa4a40 and the dtor body 0xaa4d70. Base template cShaderComponentT<cIShader> (vtable 0xe758a0: QI 0xaa6920, Release
  0xaa69a0, deleting dtor 0xaa4e40) belongs to M3: inline its behaviour. Slots 1, 4, 5, 6 are shared bodies (implement, never hook).
- Pass (no vtable, 0xa4 bytes): +0 apply function pointer, 8 counted pointers, 4 counted vectors, 16 handles at +0x64
  (MaterialTextureHandle). Copy ctor 0xaa4ae0, dtor 0xaa4ea0, Reset 0xaa6b60, equality 0xaa6510 / 0xaa3d20; vector
  growth matches MSVC _Resize_reallocate with a copy-only element.
- Slot 8 builds passes from the cShaderInit descriptor vector (0xc8-byte elements at init+0x30) via 0xaa53e0 (4.2 KB
  jump table, only caller is slot 8) and validates through 0xaa6e80 (608 B, also called by slot 10); keep both as
  OriginalFunction until their own lane.
- cShaderInit (0xa4, plain game operator new): vtable 0xe760a4, 27 slots, ctor 0xaa7b90 -> sub-ctor 0xaa7bc0, dtor body
  0xaa7d70, deleting dtor slot 26 0xaa7f60, factory 0xaa82a0, index-grow helper 0xaa8460. Slots not yet read in full.
Plan: lane 1 = Pass struct + cShader class + factory with pool new/delete + ctor/dtor + slots 0-7 and 9-13, with
0xaa6e50 ported and slot 8's 0xaa53e0/0xaa6e80 left original; lane 2 = cShaderInit. Then switch the OriginalFunction
call sites in cMaterialParser (BuildShader) and cMaterialManager.

### M2b: cShader part 3 (lane RX, 2026-11-01): the class is ours end to end except cShaderInit
Hooked (src/sg/cShader.*, tests/sg_shader.cpp): slot 8 Build (0xaa5030), Pass copy ctor (0xaa4ae0), part-vector copy
(0xaa4980) and the two hash helpers (0x98bf40 mix, 0x98c220 combine). Build's callees 0xaa53e0 (descriptor to pass
translation, 4.2 KB jump table), 0xaa45e0 and 0xaa47f0 stay OriginalFunction. The harness cannot reach 0xaa53e0's success
path (it needs live device state), so tests force the failure path and the structural tail (SG_ShaderBuildTail runs the
hash, flag and m84 logic from prepared passes). Build is therefore `reimplemented` with that gap stated.
Shape (lane 261208b): `cShader : cShaderComponentT<cIShader>` with compiler vtables (the base's 0xe758a0, the class's
0xe758dc); the hooks are `__fastcall` adapters. Nothing compares either vtable pointer: 0xe758dc is referenced only at
0xaa4a4f (ctor) and 0xaa4d78 (dtor body); 0xe758a0 only at 0xaa4962 and 0xaa4cd2 (0xaa4960, inlined into both). Both are
stores. SG_ShaderTables checks both image tables entry by entry and cShader's slot order; our base table is only
checked at slots 1 and 3-5 (narrowed, see the test's comment).
render_object's class 0xebfb3834 can switch from `NotOursYet<0xaa4fa0>` to `cShader::Create`.
Left: cShaderInit (27 slots, vtable 0xe760a4), and 0xaa53e0 / 0xaa45e0 / 0xaa47f0.

### M2b part 4: cShaderInit (lane RZ, 2026-11-01)
The whole class is ours (src/sg/cShaderInit.*, src/hook/tables/cShaderInit.cpp, tests/sg_shader_init.cpp): 0xa4 bytes from
plain game operator new, ctor 0xaa7b90 and sub-ctor 0xaa7bc0, destructor body 0xaa7d70, descriptor-vector destroy 0xaa7cf0,
deleting destructor (slot 26) 0xaa7f60, factory 0xaa82a0, element helper 0xaa8460 and slots 0, 3, 5..20, 22..25. Layout: +0 vptr,
+4 count, +8 ShaderInitData (0x9c: attribute, object vector, name pool, descriptor vector, 26 range dwords). A descriptor is
0xc8 bytes. Slot 21 returns this+8, which is what cShader::Build reads (ShaderInitView).
Own vtable `cShaderInit::kOwnVTable[27]`; the shared-body slots 1 (0x148fb0), 2 (0x292890), 4 (0x14a260) and 21 (0x142840) are
members of ours tested against the image bodies, not hooked.
Quirks reproduced: the part/object adders count the object before looking the pass up (the lookup may reallocate) and count it
once more in the vector; PartIs/ObjectIs dereference every element (a null element crashes the original, so tests never append
nulls); an empty descriptor's texture value is uninitialised memory in the original (tests mask it when the handle is -1).
The name pool (0xc62f50 family) holds polymorphic objects in a char buffer and stays original (0xc62f90, 0xc63030, 0xc63120), as do
the object-vector assign/grow (0x20c700, 0x255dd0), descriptor copy/destroy/realloc/fill (0xaa7130, 0xaa7500, 0xaa75e0, 0xaa7a90)
and the texture-handle functions (0xae8280, 0xae82e0, 0xae82b0, 0xae8730).
render_object's class 0x7c17ff25 can switch from `NotOursYet<0xaa82a0>` to `cShaderInit::Create`.
standalone/owned_statics.cpp needs an alias for the game vtable 0xe760a4 (outside this lane's file list).
Left: the pool and vector helpers above; 0xaa53e0 (Build's translator) can now be tested on its success path with a real
cShaderInit built by our factory, but it still needs live device state.

### HS result, part 2: the pass apply functions and cShaderInit's helpers (lane VB, 2026-11-02)

- cShader (src/sg/cShaderPassApply.cpp, src/sg/cShader.cpp): the 8 pass apply functions 0xaa44d0, 0xaa3d70, 0xaa3e90,
  0xaa3f70, 0xaa40a0, 0xaa4180, 0xaa42b0, 0xaa43a0 (one template over preprocess / hardware / mapped; the pass stores ours,
  ShaderPass::ApplyFor), PassVec::FillDefault 0xaa47f0 and PassVec::Reallocate 0xaa45e0. Tests: tests/sg_shader_pass_apply.cpp,
  tests/sg_shader_pass_vec.cpp. The draw call's third argument (Render) is a byte: every image implementer reads only the
  low byte, so the apply tests compare that byte only (a correction of the test, both sides).
- cShaderInit's name pool (src/sg/cShaderNamePool.cpp, tests/sg_shader_name_pool.cpp): Construct 0xc62f50,
  CopyConstruct 0xc62ee0, Clear 0xc630e0, Destroy 0xc62f90, Assign 0xc63030, Add 0xc63120, on std::vector<char> plus
  std::vector<uint32_t> (MSVC 14.40 layout). Entries are cIShaderName (slot 0 destroy, slot 1 copy to, size word at +6).
  0x751740 (Count) stays unhooked (shared_vf).
- cShaderInit's descriptors (src/sg/cShaderInit.cpp, tests/sg_shader_descriptors.cpp): DestroyRange 0xaa7500,
  FillDefault 0xaa7a90, ShaderTextureSlot::CopyConstruct 0xaa7c80, CopyRange 0xaa77c0, CopyCount 0xaa7930, AssignCount
  0xaa72f0, ShaderDescriptor::Assign 0xaa7db0, Reallocate 0xaa75e0, the vector Assign 0xaa7130. The descriptor's copy
  constructor is inlined in 0xaa77c0 / 0xaa7930 (ShaderDescriptor::CopyConstruct, no RVA). FillDefault leaves the texture
  slots' values as they were: after a Reallocate those are uninitialised heap, so the test does not compare them.
- Left: 0x20c700 (object-vector assign) and 0x255dd0 (object-vector grow), shared template instantiations, still called
  through OriginalFunction by Clone, the descriptor Assign functions and Append.

## Shader controllers and attributes: cShaderComponentT, cShaderControllerT, cAttributeFFTextureMatrix and the other cAttribute* classes

### M3b: shader controllers and attributes (lane TG, 2026-11-01), partial

- **Templates:** cShaderComponentT / cShaderControllerT, one template per family over the 18 copies
  (src/sg/SGShaderControllers.*): 188 entries, 152 hooked (QI, IsEquivalent, Init, the deleting destructors, the
  template ctor/dtor, the folded Release bodies), component ctor/dtor in effect through callers. 7 difftests, 16/16
  mutants.
- **Attributes, whole** (src/sg/SGShaderAttributes.*): cFFDepthOffset, cFFApplyTransforms, cAnimColorScalarAlpha,
  cAttributeFFScaleModelToViewTransform, cAttributeFFMaterial, cAnimatedTiledTexture. Each factory (the COM director's
  class entry) is hooked and makes ours; every body is in effect through callers (trap `Hooks.nGZSceneGraph_<cls>_Create`).
  AnimationWave 0xac6820 is hooked (cAnimatedTextureMatrix 0xac23a0 still calls it). 59 entries, about 11.6 KB with the
  templates. Folded or shared bodies get no entry: 0xac6300 (shared_vf, SetTarget), 0xac6180 / 0xac6160 (shared with
  cAttributeColorScalar), 0x4daa20, 0x15e510, 0x300a0, 0x1b9a50.
- **Facts:** cFFMaterial's colour words are alpha first, then r, g, b (RenderStates.h names them r,g,b,a). The material
  is dynamic (slot 9 skips, slot 10 returns 1) when the colour event or any parameter index is >= 0; Apply scales
  diffuse and ambient by the item's event source (+0x2c, slot 10 GetEvent for 0x8c798726). cAnimatedTiledTexture:
  tile = floor(time * rate) mod (columns * rows), unsigned; target 0 sets cFFTextureTransformTypeState (count 2) and a
  texture matrix {w,0,u,0},{0,h,v,0},0,{0,0,0,1}; targets 1 / 2 write the two rows to vertex / pixel constants
  (device slots 19 / 22, start = the index, count 2); slot 12 runs the frame at time 10.0. The image leaves
  cFFTextureTransformTypeState's +0xe..+0xf unwritten (the test masks them).
- **Tests:** tests/sg_shader_attributes.cpp, one behaviour world for all classes (120 seeds: parts from each side's
  factories, every slot through the object's own vtable, a device state fake, drawn item and clock, twins for
  HashParams / EqualParams), plus the placement ctor/dtor test and sg_animation_wave. Run with `mutate.py
  --force-filter`: the folded-slot overrides are reached through our vtable, so the filter can't infer the tests.
  Mutants: 111 over four runs, 109 killed; the alpha EqualParams-short survivor was killed after the twins went in
  (run 4), and "wave: sine in float" survives, near-equivalent.
- **Lane TJ (2026-11-02):** cAttributeColorScalar (factory 0xac3240) and cAnimatedTextureMatrix (factory 0xac30e0, 12
  entries, 22 mutants killed; the 2*pi mutant needed 6.283186f since 6.2831853f == 6.2831855f as floats) are whole.
- **Lane TK (2026-11-02): cAttributeFFTextureMatrix whole** (src/sg/cAttributeFFTextureMatrix.*, status group
  cAttributeFFTextureMatrix, 23 entries; only the factory 0xac32a0 is hooked, every body and the four helpers
  0xac4bd0 / 0xac2bc0 / 0xab79e0 / 0xac6090 in effect through it). Two image calls are left, both pure: 0x19c0e0 (the
  frame to a 4x4, Apply source 1) and 0x1a5660 (Euler to 3x3, slot 12; calls libm sin / cos), in original_calls.
  Facts the decode below lacked or got wrong: slot 10 returns 1 and drops the cache when any parameter is indexed,
  else 0 for source 0, else caches M and returns 1; slot 9 sends anything only for source 0 with no index, and only
  when M is not near the identity or the swizzle is not 0x123; Apply sends the type command first, then the matrix
  (slots 9 and 12 too, except slot 9 sends the matrix first); after a swizzle, M multiplies rows 0..1 with rows 0, 1, 3
  (2D) or rows 0..2 (axis turn); source 3's basis is (n x up, n, (n x up) x n) for the item's offset direction n and
  up (0, 0, 1) at 0x106f428; the 2D M is the product chain toCenter * scale * turn(about up) * translation *
  fromCenter (MatrixProduct, in that order), the axis M the quaternion turn by angle * 2pi / 2 about the normalised
  axis, times the scale. 1 / |v| is computed as 1.0f / (float)sqrt((double)len2). The context's +0xdc..+0x10f is a
  13-word frame (cShaderApplyContext::mFrame; tentatively the view's). Slot 12 case 4's fixed rows are
  {1,0,0,0},{0,0,1,0},{0,1,0,-0.1},{0,1,0,0} (the Ghidra decompile mislabels the case; trust the disassembly).
  Swizzle nibbles above 3 make the image read past its stack copy; ours writes a zero row there (the tests keep
  nibbles 0..3). Tests: tests/sg_ff_texture_matrix.cpp (behaviour, a 1500-seed apply script, 3000-seed BuildMatrix and
  IsDynamic direct, the two helpers alone, ctor/dtor); the world and script moved to tests/sg_shader_attr_fx.h, with a
  `gWorldExtra` hook for a file's own world parts and a `tailMask` for trailing padding.
- **The decode lane TJ left for it** (kept for the facts; superseded by the bullet above where they differ):
  factory 0xac32a0, ctor 0xabdc00, 0x88 bytes, dtor 0xabe2f0, deleting 0xabea10; vtable 0xe77578. Layout (+0x10 start; HashParams 0xac35e0 hashes 0x50 bytes from +0x10,
  EqualParams 0xac5470 compares the same): +0x10 stage (slot 14 0x1eeb80, folded, no entry); +0x14 u16 source 0..5
  (slot 15 0xac6600; default 0), +0x16 u16 swizzle (slot 16 0xac65f0; default 0x123); +0x18 bool has-transform, +0x19
  bool rotation-is-quaternion-axis (slot 18 sets both = 1), +0x1a bool invert (slot 23 0xac62c0, also sets +0x18);
  parameter slots hold an event index (-1 = none) then the constant: +0x1c/+0x20 rotation angle (slot 17 0xac64d0;
  slot 18 0xac64a0 also sets +0x24 index and +0x28..+0x30 an axis, 0xac64a0 writes +0x18 = 0x101), +0x34/+0x38 scale
  (slot 19 0xac65b0), +0x3c/+0x40..+0x44 scale2 (20 0xac65d0), +0x48/+0x4c.. translation (21 0xac6700), +0x54/+0x58..
  (22 0xac6400); cached 3x3 at +0x60 (identity), +0x84 bool cache valid. Defaults after the ctor: +0x1c -1, +0x20 0,
  +0x24 -1, +0x28 1.0, +0x2c 0, +0x30 0, +0x34 -1, +0x38 1.0, +0x3c -1, +0x40 1.0, +0x44 1.0, +0x48 -1, +0x4c -1,
  +0x50 0, +0x54 -1, +0x58 -1, +0x5c 0. Helpers: 0xac4bd0 (42 bytes: true if any of the six event indices at
  +0x1c/+0x24/+0x34/+0x3c/+0x48/+0x54 is >= 0), 0xac2bc0 (1279: build the 3x3 from the parameters, a quaternion
  rotation, scale and translation products, optionally inverted), 0xab79e0 (737: is a 3x3 within 32 ulp-steps of
  another, sign-folded integer compare), 0xac6090 (196: reorder the rows of a 4x4 by the swizzle nibbles), 0x1a5660
  (369: Euler angles to 3x3; slot 12 uses (pi/2, pi, pi/4)), 0x19c0e0 (216: the context's 13-word frame to a 4x4).
  Slots 9 0xac20b0, 10 0xac2b70, 12 0xac1a50, Apply 0xabfd60 (5950 bytes; six sources: 0 own matrix, 1 world frame,
  2 context 3x3 at +0xe0, 3 item direction cross products, 4 context projection at +0x144, 5 inverse of the item
  frame; the optional parameter products have fixed float orders, which the tests compare bit for bit). Needs
  QuaternionToMatrix, MatrixProduct, InverseMatrix3 and FramePlacement::Invert from compgeom (check which are ours).

## Apply and validate strategies: cApplyShaderProgramConstants, cApplyFFLightStates, cValidateRenderShaderContext, cApplyRenderTarget; the program constants' sources

### M3a result: the apply and validate strategies (lane TM, 2026-11-02)

All four classes are whole, one commit each. Each factory is hooked and makes ours, and every body is in effect through
it (trap `Hooks.nGZSceneGraph_<cls>_Create=1`; a body two classes share names both hooks, joined with `&`). Tests:
tests/sg_apply_render_target.cpp, sg_validate_render_shader_context.cpp, sg_apply_ff_light_states.cpp,
sg_apply_shader_program_constants.cpp, all on the tests/sg_shader_attr_fx.h world.
- **cApplyRenderTarget** (17 entries, 26 mutants): factory 0xac31a0. The Apply chain is also reached from cResourceNode
  code, so its trap names both hooks. Its context fields are in SGShaderAttributes.h.
- **cValidateRenderShaderContext** (12 entries, 34 mutants): factory 0xac3370; LightTypeName 0xaeed90 hooked (three
  other image callers). The Release stub 0xac6060 is shared with cApplyRenderTarget only, so it has an entry with both
  hooks in its trap. Type 0's light count would read word 0x1fffffff of the key (ORIGINAL-BUG comment); nothing sets an
  ambient requirement.
- **cApplyFFLightStates** (7 entries, 23 mutants): factory 0xac3140, vtable 0xe76ea0. Init checks the caps' slot 20
  (hardware vertex processing) and slot 21 (0x19: most enabled lights) against the key's span (report lines 0x943 and
  0x94b). Apply sends the enabled-lights command (the light count, and the 12 bytes before the item's light table:
  the ambient colour, tentative), then one cFFLight command per light, in the order directional, point, spot. The item's
  table (+0x3c, cShaderApplyItem::mModulators) holds *holders*: the first word is the cIStandardLight (slot 50,
  GetParams(out, item)); the direction is minus words 9/12/15 and the position is words 16-18. The colour products
  are `mulss colour, intensity`, and MSVC commutes a plain `*`, so ours uses compgeom's MulS/AddS (which NaN a NaN pair
  gives). Slot12 sends the defaults: a white ambient and white lights with parameters (0.2, pi/10, pi/3, 10).
  RenderStates.h's tentative cFFLight field names (+8..+0x34) don't fit this; the cpp's local LightState view names
  them by what is stored. Release stub 0xac6050 is shared with cApplyStencilStateForOverlappingReflections (no entry).
  The factory and constructor next door (0xac3160, 0xabd7b0) are cApplyForceDepthTestFailCondition's.
- **cApplyShaderProgramConstants** (11 entries, 36 mutants): factory 0xac3200, vtable 0xe76afc, 0x4c bytes: six
  Range{begin 0x7fffffff, end 0} at +0x10, std::vector<Binding> at +0x40 (Binding: source, file, channel, dimension,
  register, count, offset, value, 3 more words; 0x20 bytes). Init picks the vertex limits by the third argument's low
  byte (0x10/0x12/0x14, else 0x11/0x13/0x15) and asks the pixel ones (0x16..0x18) only as the checks reach them, then
  checks each binding's count by its source (lines 0x1b5..0x260). Apply returns at once when the context's +0x298
  byte (cShaderApplyContext::mSamePass) is set. Otherwise it locks the used files on the device state (slots 19-24, in
  the order vertex float, pixel float, vertex int, pixel int, vertex bool, pixel bool) and fills each binding. A
  boolean is `value != 0` (NaN gives 1). The float and integer files go through the image's 0xaba8f0 and 0xab7cd0
  (10-11 KB each, cdecl (dst, binding, ctx, item), Apply their only caller). Those two **are left**, called through
  OriginalFunction and listed in original_calls: the next lane's work (the source enum and its ~45 cases). Slot12
  locks and zeroes each used range. AddConstant 0xabeae0 is push_back (0x2f23c0 is the STL realloc) and widens the
  range. Hash is 0 when empty, else JenkinsHash. Release stub 0xac6040 is in seven classes (no entry).

### M3a result: the program constants' sources (lane TP, 2026-11-02)

FillFloatConstants 0xaba8f0 and FillIntConstants 0xab7cd0 are ours (src/sg/ShaderConstantSources.{h,cpp}, one
template `Fill<T>` for both). Apply calls ours, and both are in effect through it (Apply is their only caller). Test:
tests/sg_shader_constant_sources.cpp, its own world (6000 drawn worlds per function, every source 0..0x2a plus some
above it; every fake call and the whole 1024-word destination are compared). The Apply test now stands in for both on
both sides with shape::StandIn.
- **One template made twice.** The integer file gets the same float values truncated (cvttss2si / cvttps2dq: out of
  range or NaN gives 0x80000000). Ours uses `_mm_cvtt_ss2si`, because MSVC folds `int(float(double(unsigned)))` back
  to the unsigned word. Some words are copied raw, not converted: the matrix sources' bytes (6..0xe, 0x12, 0x13), a
  frame row's three rotation words (0..5, 0xf) and the bone rows (0x10). Sources 0x28/0x29 hold counts: floats in the
  float file, the raw integers in the int one. Source 0x14's frame number (ctx+4) goes uint -> double -> float, also
  in the int file.
- **Binding +0x10** is four floats (`mValues[4]`): source 0x18's vector (and 0x19's when the item has no values), 0xe's
  offset in [0], and a boolean binding's value in [0].
- **Context** (beyond cShaderApplyContext): +4 the frame number (tentative), +0x110 a second frame (tentative: the
  frame's inverse), +0x184 the view (also read through mOuter for source 0xa), +0x1c4 another matrix. **Item**: +0xc a
  bone source (slot 5: GetBoneSet(uint16 at +0x14); +0x14 of the answer is an int32 index array into the transforms),
  +0x24 the scalars, +0x28 an array of 13-word frames, +0x2c an event source that also answers slot 54 (a placement),
  +0x30 the run nibbles (n0..n3: directional, point, spot lights; n3..n4: modulators; n4 alone: a depth range whose
  slot 42 takes **no** arguments), +0x38 counts (bits 15..21 bones, 22..27 scalars).
- **Light layouts 0x1d..0x2a**: see the case comments in the cpp. The spot cosines are `(float)cos((double)(x*0.5f))`
  of q7 and q7+q6. 0x1d's spot row has 1/(outer - inner); the others have 1/(inner - outer).
- Callees: FramePlacement::Invert/Compose, QuaternionToMatrix and GetDetailObject are ours, and since lane TR so are
  the 4x4 helpers (src/compgeom/Matrix4.*: frame and rigid to 4x4, multiply, inverse, rotation-scale-translation
  matrix, rigid rotate vector; see "Lane TR" below).
- ORIGINAL-BUG: frame sources 0..5 with count 0 loop on (a do-while on --count).

## cTextureManager / cTextureImage

### M4a: cTextureManager (lane SA)

**The texture handles, ours and verified (9):** the manager getter 0xae8750 (`nGZSceneGraph::TextureManager`, cache
0x10f8f94 owned through `TS2_OWNED_STATIC`), the handle ops 0xae8240 CopyFrom, 0xae8260 InitFromId, 0xae8280
InitFromName, 0xae82e0 Assign, 0xae82b0 Destroy, 0xae8710 Reset, 0xae8730 Get, and 0xae7340 ResolveResourceName
(src/sg/cTextureHandle.cpp, tests/sg_texture_handle.cpp, 21 mutants). Every src/sg caller now calls ours
(cMaterialDefinition, cMaterialManager, cShader, cShaderInit, cTSSGSystem capture / lifecycle, cViewerRefNodeBaseImpl);
the nine RVAs are gone from their `original_calls`. The SG tests that stood the handle ops in over the image now let
the real ones run on both sides, with a fake manager in 0x10f8f94 (slots 17-19 / 23 / 25 logged). cSceneGraphSystem.cpp
still has its own local call to 0xade2e0 (the manager's static getter, not ours yet).

**The manager, half-state (10 slots ours and verified, hooked on the original's object):** src/sg/cTextureManager.h
declares the object (0x38 bytes): +0 vptr, +4 refs, +8 TextureFilterParams {a, mode, bias} (3, 3, -0.2 at start),
+0x14 `std::map<Cell, Record>` (0x28-byte nodes: key cell +0x10, Record +0x14 = {name cell, texture (counted), count,
id, flags}), +0x1c `vector<Record *>` by id, +0x28 `vector<uint32_t>` free ids, +0x34 started. Flags: 1 = drop the
record at its last release (else the texture's slot 4), 4 = slot 21 reloads it (texture slot 3). Ours: slots 15 Start
(0xade290, 5 bytes), 16 Shutdown (0xade970), 18 AddRefId (0xaddc00), 19 ReleaseId (0xade7e0), 21 ReloadStale
(0xade2a0), 22 SetFilterParams (0xade930), 23 GetTexture (0xadeb10), 24 GetInfo (0xadeb20), 25 Has (0xade230), 26
GetFilterParams (0xadeb70); tests/sg_texture_manager.cpp (SG_TextureManagerSlots: drawn call sequences on two managers
built alike in our STL, the image's 0x824632 / 0x824624 stood in; 21 mutants). The map erase / clear (0xadebb0,
0xadcf80) and the vector push (0x1bdb73) are library instantiations: ours uses our STL.

Facts: the static is 0x10f8c08 (vtable 0xe7c778, 30 slots), made by the thread-safe getter 0xade2e0; ctor 0xadd170
makes the default white A1 texture through class 0x6b81dfe9 and registers for device event 0xca7ccbbc (slot 3,
0xade1f0, calls 0xaddd40 on it); dtor 0xadd480, deleting 0xadd6e0. Slot 0 QI (0xade3c0): null out false; iid
0x4b05e995 this + AddRef; else the behaviour's 0x148310 (tail call). Slot 17 FindOrLoad (0xaddd60, 1091 bytes) makes
classes 0x2a956dad / 0x4a956dd2 by resource type, falling back to 0x6b81dfe9 at 128x128; slot 20 Add (0xade4e0), 27
SamplerStates (0xade9e0), 28 Range (0xadd700). Slot 23 has no checks (a -1 id reads before the vector); the last
release of a record without flag 1 and without a texture crashes the original (texture slot 4 on null), as ours.

**render_object's texture classes:** 0x2a956dad (0xab4e50), 0x4a956dd2 (0xab4d30) and 0x6b81dfe9 (0xab4d90) are made
by the manager (slot 17; 0x6b81dfe9 also by the ctor) and by other callers: 0x2a956dad by cLightingManager slot 3,
cTSUIPaintingService::CreateTexture (ours) and eight unnamed functions (0x2c5340, 0x2c5a60, 0xaec1a0-0xaece50,
0xb40560); 0x4a956dd2 by 0xaebd70, 0xaec4a0, 0xb40560; 0x6b81dfe9 by 0x294c90, 0x29dc70, 0x3bcfa0, 0xaf3860, 0xbab290,
0xbad8f0. 0x2b96cc2b (0xab4df0, cRenderTargetTexture) is not the manager's: cShadowManager slots 8 / 10, cPoolManager
slot 3, cBlurredRenderTarget slot 6, cRenderTargetCommand slot 4, 0x2e7d10, 0x373250, 0xcbeec0 (tools/immsearch.py).
So render_object reaches the first three as soon as it constructs the manager or loads a texture by name; 0x2b96cc2b
only through the render-target users.

Left for M4a: slots 0 (QI), 3 (event), 17 FindOrLoad, 20 Add, 27 SamplerStates, 28 Range; the getter 0xade2e0, ctor
0xadd170 and dtors (then our own vtable and the whole class); cTextureImage (0xab4400 family) not started. M4b
(cImageData, cLevelInfo) waits on it.

#### M4a part 3 result: the whole cTextureManager (lane SE, 2026-11-01)

**The class is ours, on our own vtable.** `nGZSceneGraph::cTextureManager` (src/sg/cTextureManager.h / .cpp) is now
built the material manager's way: a cAbstractBehaviorTypeST behaviour with its own vtable (QI, AddRef / Release,
OnEvent, slots 15-28), the getter 0xade2e0 as a function-local static, and the behaviour registry 0xade400
(`cTextureManagerBehaviorTraits::RegistryFor`, with its first-use build 0xadce80 folded in; the device event's record
ends in 4, as the code stores it over the image record's 8). Hooked: the getter 0xade2e0 and the registry 0xade400.
The ten slot hooks SA put on the original's object are removed. `tools/callers.py` (assuming those two) finds no
reference left to the ctor 0xadd170, dtors 0xadd480 / 0xadd6e0, QI 0xade3c0, OnEvent 0xade1f0, its device handler
0xaddd40, slots 15-28 or 0xadce80, so they are in effect through callers (trap: the getter hook). The static 0x10f8c08
and the image's vtable 0xe7c778 are no longer reached. cSceneGraphSystem slot 6 and its Init / Shutdown now call ours.

New ours: QI 0xade3c0 (null out false; 0x4b05e995, 1 and the behaviour's second id this + AddRef; the type id this
without one), OnEvent 0xade1f0 (the behaviour's handler, then the device event: data word 1 == 1 reloads the stale
records, slot 21), Add 0xade4e0 (a new record per name, an id from the end of the free list or a new one; the texture
counted-assigned; flags set, not or'd), FindOrLoad 0xaddd60 (found: its id; else the name's "_txtr" resource in its
group, then group 0x1c0532fa; loaded: class 0x4a956dd2 for kind 6, else 0x2a956dad, slot 9 loads it, Add flags 1;
missing: class 0x6b81dfe9 at 128x128 drawn by a cMissingTextureUpdateStrategy, Add flags 1), SamplerStates 0xade9e0
(texture not ready: fixed states; else per filter mode, the bias, and the kind's applier 0x18cc40 for 4 / 7 or 0x18e320
for 6), Range 0xadd700 (end then begin from the image's cTextureHandleIterator pool 0x10f8bd4 / vtable 0xe7c7f4, moved
to the first live id; cursor = begin's Clone). The ctor (AddRef, reserves 100 / 50, filter 3 / 3 / -0.2, the white
1x1 texture with its cTextureUpdateStrategy when a device is up, Add flags 2, the graphics system's device event
connected) and the dtor (members in reverse).

Still the game's (original_calls): the update strategies' constructors 0xaebd30 and 0xadd030 (their objects are freed
by their own deleting destructors with the game's delete, so ours makes them in operator new memory), the samplers'
appliers 0x18cc40 / 0x18e320, and the iterator class (its pool and its vtable's slots). The texture classes are made
through the director's COM.

Tests (tests/sg_texture_manager.cpp): SG_TextureManagerSlots now runs the whole object life on each side (the
original's ctor 0xadd170 against ours, 500 seeds, random calls through every slot, the state and the heap noted after
each, then the dtor or the last Release reaching 0xadd6e0); SG_TextureManager_Registry (0xade400, as the material
manager's); SG_TextureManager_Get (one-sided: the original's function-local static cannot be built in the harness).
Fixture fix in tests/sgfx.h: Pool::Handle's text storage is now `difftest::NotCounted` (Reset keeps each text's
buffer, so a text past the small-string buffer, "DefaultWhiteA1Texture", counted only on the side that interned it
first).

Left for M4a: cTextureImage (0xab4400 family) and the update strategies (0xaebd30, 0xadd030); then M4b (done by lane
SJ, below).

#### M4a part 4 result: cTextureImage whole and the update strategies (lane SJ, 2026-11-01)

- **render_object NOIMAGE gate: 138 distinct references.** That is 67 address data, 21 address vtables, 1 original
  data and 49 original functions. It was measured in this worktree: `-DTS2_NOIMAGE_FORCE=ON`, the map without
  noimage_trap.obj lines, then FORCE off again. There was no same-tree before run; main's last figure was 132. The
  lane's new original is the drawing 0xae8310 (1022 bytes); the rest of the rise is the slots our own vtables root.

**cTextureImage is ours, on our own vtable** (src/sg/cTextureImage.h / .cpp; group cTextureImage, 13 entries).
- **Shape:** `cITexture` (slots 3-8) and `cITextureImage` (9-12) are the interfaces, and `cTextureImage final` is 0x28
  bytes: refs +4, kind +8, levels +0xc, image +0x10, key[4] +0x14, device texture +0x24.
- **Hooks:** the director's two factories, 0xab4e50 (kind 4) and 0xab4d30 (kind 6, a cube), are hooked and make ours.
  The ctor 0xab4400, the dtor 0xab45d0 and the deleting dtor 0xab4680 are then in effect through callers, and so are
  QI 0xab5aa0, Restore 0xab5610, ReleaseResource 0xab5e00, Load 0xab5d20, SetImage 0xab6430, GetImage 0xab5e30 and
  Upload 0xab4780. The game's vtable 0xe766c4 is stored only by the ctor and dtor. The trap is the two factory hooks.
- **Shared slots:** 2 (shared_vf_244060 Release), 6 (shared_vf_ab46a0 IsCreated) and 8 (shared_vf_ab4b50
  GetDeviceTexture) are reproduced as members and never hooked.
- **CreateDeviceTexture:** 0xab57d0 (cdecl texture, desc, quality, kind) is hooked (both Restores that call it
  are ours since lane TH).

**Facts:**
- **The constructor** asks the director's COM for class 0xbb892198 (kind 4) or 0xe944343d (kind 6) with the
  cITextureBase iid.
- **QueryInterface** answers 1, 0x2a956da8 and 0x4a95f211.
- **Restore** runs only when the device is up and ready. It chooses the description with 0xab5f50 (ours and hooked since
  lane TH, src/sg/TextureDescription.cpp), creates the device texture and
  uploads. When the image is a resource with a key and its flag is clear, it keeps only the key (type, group,
  instance, resource): the resource service forgets the image (slot 10) and the image is released.
- **GetImage** loads the image back through the resource service's slot 3 (iid 0xfc49f6ee), from the key's group,
  then from the game's group 0x1c0532fa when the first try failed and the group was not already that one. It tests
  only the low byte of the result.
- **Upload**, for a 2D texture: a cMemBlockAsTexture of the image's levels, then the manipulator's copy (slot 8), or
  its normal map (slot 13) for image kinds 6 / 7. For a cube, each face comes from the image's entry min(face, last).
- **The four helpers the task named:**
  - 0x18ae40 is GetCurrentDeviceCached (ours).
  - 0x1466e0 is RZAutoRef::ReleaseObject (ours).
  - 0x20db69 is the 37-byte resource-manager getter (the framework's service 0x056b906e / 0x656b8efc), written out
    in place as the other lanes do.
  - 0x14323f is GetFrameworkThunk.
- **ORIGINAL-BUG:** the device-texture calls are unchecked. They run through a null device texture when the device
  is down.

**The update strategies are ours** (src/sg/cTextureUpdateStrategy.h / .cpp; group cTextureUpdateStrategy, 4 entries).
- **The plain strategy:** nRZSceneGraph::cTextureUpdateStrategy, vtable 0xe7d084, 8 bytes {vtable, refs}.
- **The missing-texture strategy:** nGZSceneGraph::cMissingTextureUpdateStrategy, vtable 0xe7c818, 0x28 bytes, with a
  cRZString name at +8.
- **The texture manager** now makes ours. Its entries 0xadd170 and 0xaddd60 no longer call 0xaebd30 / 0xadd030.
- **The slots** as cProceduralTexture calls them:
  - 3 is GetDescription(&w, &h, &levels, &quality); the shared 0x147110 answers false in al only.
  - 4 is Update(surface, face, first).
  - 5 is Finish; the shared 0x140fe0 is an empty ret.
  - 6 is the deleting dtor.
  - 0, 1 and 2 are the shared QI 0x178b20, AddRef 0x148fb0 and Release 0x4b1d00.
- **The plain Update 0xaed030** locks the surface (slot 26), sets every row's rowBytes to 0xff at bits + pitch * row,
  then ends the lock record: Unlock, and the surface released when the unlock left it set. It is **hooked**, because
  the video strategy's Update 0x405130 calls it directly.
- **The missing strategy's constructor 0xadd030** stores "(empty)" for an empty name and upper-cases any other name
  (0x1ad17a is `_strupr` of the buffer). Its Update 0xadeb90 calls the game's text drawing 0xae8310 (cdecl surface,
  &name; 1 KB, an original_call). Its deleting dtor is 0xadd620. All three are in effect through callers.
- **Still the game's:** the base ctor 0xaebd30, the base dtor 0xaebd40 and the plain deleting dtor 0xaebd50. The
  game's derived strategies (terrain paint 0x2948a0, neighbourhood terrain paint 0x29ac70, video 0x404f50, text
  0xaf3560, 0xbaa4e0) still run the base ctor, and that ctor stores the vtable holding 0xaebd50. Ours reproduces all
  three for its own objects.

**Tests:**
- **tests/sg_texture_image.cpp:**
  - SG_TextureImageSlots: 1500 seeds, the whole life of the object on each side.
  - SG_TextureImage_CreateDeviceTexture: 400 seeds.
  - Mutants: 22, 21 killed. The survivor is equivalent: `<` against `<=` inside a min.
- **tests/sg_texture_update_strategy.cpp:**
  - SG_TextureUpdateStrategies: 1500 seeds.
  - SG_TextureUpdateStrategy_FillWhite: 600 seeds.
  - The fake surface's lock sometimes fails, holds the surface or not, and its unlock sometimes lets the surface go
    itself.
  - Mutants: 15, all killed after one strengthening (the AddRef / Release step now takes 1-4 references).

Left for M4: cProceduralTexture (0xab4230, 15 slots) and cRenderTargetTexture (0xab42b0, 20 slots), which share
0xab5f50 with cTextureImage; then M4b.

## cImageData / cLevelInfo / cProceduralTexture / cRenderTargetTexture

- **cLevelInfo** (lane SX, 2026-11-01): whole, in the standalone shape (19 verified, 4 hooked: Create 0xab15f0, both
  constructors, Assign 0xab0120; tests/sg_level_info.cpp). Its vf80 body is 0xab2cf0.
- **cImageData's read helpers** 0xab23d0 (the read body), 0xab2da0 and 0xab0250 were inferred to
  cGZPersistBinaryReader; they are cImageData's vf108 (annotated, lane SS).
- 0xadebb0 (the RecordMap tree) is `std::map<uint32, V>::erase(const key &)` (equal-range walk, then the
  library-matched iterator++ 0x15dc50 and _Extract 0x15feb0): STL, left alone (lane SX).
- **cRenderTargetTexture** (lane TN, 2026-11-02): ours except Restore 0xab5240, slot 12 0xab5b10 and the clear helper
  0xab4b80; cImageData slots 14, 16-21, 38-40 done by the same lane.

### M4b part 2: cImageData whole (lane SZ, 2026-11-01)

- **Shape.** src/sg/cImageData.{h,cpp}: cIImageData +0 (41 slots), cSGResource +4 (13), vbptr +0x20; mFormat +0x30,
  mScale +0x34, `std::vector<ImageEntry>` +0x38 (40 bytes: `std::deque<cLevelInfo *>`, colour[4] +0x14, scale +0x24),
  mCurrent +0x44, the name cRZString +0x48, vtordisp +0x68, the cISGResource virtual base +0x6c; 0x70 bytes. The factory
  0xab1590 returns +0 uncounted; the constructor 0xaafd60 is thiscall(flag) (hooked as SZ_cImageData_Constructor, so
  cTSTextureRecipeImageData's base part is ours too).
- **Verified and hooked (13 new, 6.3 KB):** Create, the constructor, the destructor 0xab0070, QI 0xab2330, Clone 0xab1390,
  Init 0xab1890, BuildLevels 0xab1960, MipChainBytes 0xab0250 (cdecl), GetTypeInfo 0xab3980, Read 0xab23d0 (with the
  imageDataSizeReductionOnLoad / ignoreImageDataSizeReductionOnLoad config reads), ReadLevels 0xab2da0, Write 0xab3b20,
  PixelFormat 0xab2070. The 22 earlier entries (lane hook-shape slots) now hook adapters over the same members.
- **ORIGINAL-BUG kept:** ReadLevels' v<9 block is sized by the *current* entry's pixel bytes (on Read's one-level path with
  levels skipped that is the reduced image, so the copy reads past the block); Write writes the current entry's level
  count for every entry; DropTopLevels (vf15) with n >= count.
- **Not ours yet:** slots 14, 16-21 and 38-40 (vf14 0xab1680, vf16 0xab03c0, vf17 0xab0e50, vf18 0xab08b0, vf19-21
  0xab36d0 / 0xab3390 / 0xab3530, vf38-40 0xab2150 / 0xab1ca0 / 0xab1ec0; vf16-18 are 1.2-1.4 KB each): our vtable calls the original bodies
  (`original_calls` of the constructor's entry). DrawMissingTextureName 0xae8310 (from Read's failure path) is original.
  STL bodies in the range left as library: 0xaaf7c0, 0xaaf800, 0xaaf8a0, 0xaafab0, 0xaafb30, 0xaafbe0, 0xaaf3b0, 0xaaf590,
  0xab3fc0, 0xab4030, 0xab4130, 0xab0100.
- **Tests (tests/sg_image_data_rw.cpp):** Construct (three destroy routes), MipChainBytes (11520 direct cases), Init (120
  seeds, BuildLevels direct), ReadWrite (240 seeds of generated typed item streams through raw-vtable reader and writer
  fakes; the test fails unless every Read path and every fake was reached). Fakes set and restore the cells: string pool,
  framework 0x10c9378, allocator 0x10c95d4 / 0x10c95d8, pixel formats 0x10ca830, image manip 0x10ca990, the keys cell
  0x10f8f2c (nulled), VirtualAlloc / VirtualFree over one arena. Pitfalls: cLevelInfo's pixel blocks under 0x1000 bytes come
  from `new[]` uncleared (fill heap blocks through `difftest::WatchHeap`); compare the name's length, not the std::string's
  heap pointer; out pointers relative to the object; 0xae8310 is a `shape::CodePatch` that catches both sides.
- **Mutants:** 23, all killed (the first run's 2 survivors led to two test additions: a DXT case whose skipped-to level is one
  block at every smaller size, the only sound way into the one-level path's resize with levels skipped for v<9; and
  SetCurrentEntry / DropTopLevels before Write, since Read's Init always leaves entry 0 current with equal level counts).

### M4b part 3: ChooseTextureDescription and cProceduralTexture (lane TH, 2026-11-01)

- **ChooseTextureDescription 0xab5f50** (src/sg/TextureDescription.{h,cpp}, hooked, 972 B): `{width, height, levels,
  format}` for a texture. It takes the format as given (X8R8G8B8 for a normal map) when the device enum (slot 11)
  supports it for the kind and the texture manager's filter flags allow it (DXT needs the DXT flag; more than 16 bits
  needs the true-colour flag). Otherwise: a DXT image's own format when allowed and supported (alpha 1 for DXT1, else
  8; colour 24 or 12), else FindClosestColorFormat over the enum's colour formats (slot 9) with the ARGB bits (clamped
  to 16), then half the bits. Then 0x18c990 fits a 2D size, or 0x18e1d0 fits a cube's mean edge (both still the
  game's, its `original_calls`). The range copy 0x167180 is inlined as a local CopyRange (as in src/gz/cDeviceDX.cpp).
  tests/sg_texture_image.cpp now stands 0xab5f50 in on both sides (`shape::StandIn`).
- **cProceduralTexture** (src/sg/cProceduralTexture.{h,cpp}, 0x28 bytes, vtable 0xe76750, 15 slots): the standalone
  shape. Its layout is +8 strategy (counted), +0xc kind (0xe until set up), +0x10 / +0x14 / +0x18 width, height and
  levels, +0x1c quality (1.0), +0x20 format and +0x24 the device texture. The factory 0xab4d90 is hooked. The ctor,
  dtor, deleting dtor, QI, Restore, ReleaseResource (8 B) and slots 9-12 are in effect through it (callers.py clean;
  trap `Hooks.nGZSceneGraph_cProceduralTexture_New=1`). The folded slots 1, 2 (shared_vf_151920), 5, 6, 7, 8 and 13
  are reproduced and never hooked. Facts:
  - Restore needs the device ready and no device texture created. The strategy's GetDescription writes the members
    (its result is unused). If the chooser succeeds, it calls CreateDeviceTexture and, when that created the texture,
    DrawLevels(first). The strategy's Finish runs always.
  - DrawLevels: kind 4 calls the 2D face's GetTargetLockableSurface(0) into Update(surface, 0, first); kind 6 does
    faces 0-5, level 0. When the device texture has more than one level, the image manipulator's slot 12 generates
    the mipmaps.
  - Create (9) uses class 0xbb892198; CreateCube (11) uses 0xe944343d. CreateClosest (10) and CreateCube choose the
    format with the formats manager's slot 3 (iid 0x9ac38991) into FindClosestColorFormat. The COM is asked for before
    the old device texture is released.
  - ORIGINAL-BUG kept: Restore, ReleaseResource, IsCreated and Redraw use the device texture with no null check.
- **Tests:** SG_ChooseTextureDescription (tests/sg_texture_description.cpp, 3000 seeds) and SG_ProceduralTextureSlots
  (tests/sg_procedural_texture.cpp, 2000 seeds of random slot calls). Mutants: 18, all killed (two chooser
  survivors of the first run led to 12 and 15 bits per pixel in the generated formats, between its thresholds).
- **cRenderTargetTexture (lane TN, 2026-11-02): ours except three bodies** (15 verified, factory 0xab4df0 hooked, the rest in effect through callers; GetKind 0xab4b40 and GetAspect 0xab5a30 are folded or under 5 bytes, reproduced and not claimed; tests/sg_render_target_texture.cpp, 14 mutants killed). Left, still the game's and called from our slots: Restore 0xab5240 (975 B), slot 12 0xab5b10 (517 B), clear helper 0xab4b80 (420 B). Slot 7 is the folded 0x147770, which returns the count (+0x2c), used as a bool. From the decompiles:
  - The ctor zeroes +4..+0x2c, sets +0x30 = 1.0f, copies the 4 words at 0x10f675c to +0x34..+0x40, and holds 4
    RZAutoRefs at +0x44..+0x50. With a device, each gets COM class 0xbb892198 with iid 0x5b891e1e, and +0x54 gets class
    0x7b75b73a with iid 0xfb75b72b. The dtor 0xab4560 releases +0x54, then the 4 refs.
  - Restore 0xab5240 (975 B) uses the device's slot 35 and its enum (slot 16). The colour format comes from enum slot 9
    with three FindClosestColorFormat tries, or, when flag +0x28 & 4, from formats-manager slot 8 and 0x18ad50. The
    depth format comes from enum slot 13 and FindDepthFormat. When +0x28 < 0, the size is GetDeviceTargetSize scaled by
    the floats +0x20 / +0x24. Then AdjustTextureSize(..., 1), an aspect fix for flag 2, CreateRenderTarget (texture slot
    23) for each of the +0x2c targets, and +0x54's slot 25 when flag 1.
  - Several of these helpers are still the game's.
- **Also left:** cImageData slots 14, 16-21, 38-40 (part 2's list).
- **Also left:** nothing from part 2 (cImageData slots done by lane TN).
- **Lane 261203n (strict-core blockers batch 8):** cMaterialParser takes a typed `cIMaterialDefinition *` (name, type, properties and resource key by interface calls, `deformations` at +0x14, device through `cIDeviceDX::IsDeviceReady`). Still raw: the framework stand-in shader's slot 21 `(context, data, 0)` and the shader's slot 8 `(device, context)` (two sites each, classes 0x7c17ff25 / 0xebfb3834 are the game's; cShaderInit.h declares different signatures, to settle with a lane that reimplements them).
