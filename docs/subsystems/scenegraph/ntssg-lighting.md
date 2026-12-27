# nTSSG lighting: lane notes (LG rows: lighting manager, lot and portal sampling, lerp light set, lights, light settings and rigs, shadows, light map and shadow managers)

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
Finished lanes' notes, verbatim, in the doc's original order; each note now under its own heading.

## LG0 notes (lane 261108a)

LG0 notes (lane 261108a; KB in `ntssg-rows.md` are db sizes, not executed bytes; the coverage tool needs the namespace,
`--group nTSSG::cLightingManager`: 101.8 KB executed in 126 functions, cDiffusionManager 55.1 KB in 154):
- cLightingManager is 0x548 bytes: vtables 0xdb5e90 (46 slots) and 0xdb5f4c (4, the message-target face). Layout in
  `src/sg/cLightingManager.h`; the constructor adds a message-id set at +0xc (9 ids), floats at +0x50..+0x7c, a list at
  +0xd4, three 0xb3d240 subobjects, a list at +0x214, the 0x3be100 subobject, a stopwatch at +0x4e8 (mode 4) and a
  cRZString at +0x524, and pushes one default cLightSet (0x214 bytes) before setting the current index +0xd0 to 0.
- cLightingParserState (vtables 0xdb5f60/0xdb5f7c/0xdb5f8c) is the 14-byte thunks scattered through the file (0.9 KB,
  LG7b). cVectorEvent<cVector3f> slots (0x2cbc10, 0x2d1090, 0x2d2a50, 0x2e3680) are template code in the same file.
- 0x3bd1a0-0x3be0f0 is not lighting (it calls 0x2a9fc0..0x2adbe0); the second file starts at 0x3be100.
- The light-evaluation floors use the inlined 1.5 * 2^23 bias floor (round (x - 0.5), one up when that equals x), as
  elsewhere (`cTSEffectsManager.cpp` FloorToInt); keep it rather than floorf (they differ for large values).
- LG1 (lane 261108a): the slot-62 terrain height (0x2e3640) and the sun height map's HeightAbove (0x2e2aa0) are x87
  values; TerrainNormal subtracts two of them straight from the register (fsubr dword), so those two differences are
  x87 subtractions at the thread's precision, not float ones (the test's fake heights are true doubles, so a float model
  fails). Every SSE operation keeps the original's operand order (the convex helpers MulS/AddS/SubS/DivS) and the tests
  plant up to two NaNs per case; the x87 NaN pick (register beats a signalling memory NaN, else the larger significand)
  is local to cLightingManager.cpp. The ambient maps (+0xa4 vector, one per light set) and the terrain (+0x1c) are
  receivers of unknown class: slots 26/27/38 and 62 are called raw. Mutant note for whoever takes on LG2's hemisphere
  code: MSVC 14.40 compiles both `0 > d ? 0 : d` and `0 >= d ? 0 : d` to the same maxss (a -0 d stays -0 in both; a
  mutant build printed -0 weights), so a clamp's `>`/`>=` mutant survives there and is equivalent after compilation.
- LG2 (lane 261108b, 12 of 26 functions verified, 18.9 KB): the tile lighters AddFlatQuad 0x2d6500, AddFlatTriangle
  0x2d6230, LightQuad 0x2dcc40, LightTriangle 0x2db070, the four shadowed lighters (0x2dd1b0, 0x2db640, 0x2ddb80,
  0x2dc0e0: one LightTileShadowed body with quad/triangle and mask/sun-shaded flags), EvaluateAmbientShaded 0x2d74b0,
  AddSkyLight 0x2d7ad0, slot 45 SendSkyLight 0x2d2420 and slot 41 LightTiles 0x2cc370. Tests:
  `tests/sg_lighting_vertex.cpp` (flat, smooth, shaded, shadowed, tiles), `tests/sg_lighting_sky.cpp`. Facts:
  - Lightmap texels are BGRA words in rows bottom-up: the callers pass the last row and a negative stride (slot 41:
    texels + (height - 1) * pitch / 4, stride -pitch / 4; the texture is fetched again only when the index changes, -1
    meaning none yet, so a found tile with index -1 first would light through a null pointer).
  - The lit object at +0x18 (mLitObject) lists the tiles (slot 16: 16-byte records {x, y, level, kind byte}) and takes
    the sky-lit colours (slot 22); +0x5c (mShadeTiles) picks the sun-shaded lighters. The terrain's slot 61 takes the
    kind as a char: slot 41's triangle path pushes it from a register with stale upper bytes, so fakes must mask it.
  - ORIGINAL-BUG 0x2d7ad0: both sample loops skip sample 0 by testing only the index's low 16 bits, so sample 65536 is
    skipped too (the 32-bit mutants are killed by the 65536-65538-sample cases); SendSkyLight 0x2d2420 makes the same
    test and passes the 16-bit index on.
  - AddSkyLight's "nothing to add" test is a 32-ulp ordered-integer compare of the sky colour against the zero vector
    0x10d9424 (NearlyEqual in the source); SendSkyLight's percentage from slot 36 is an int16 in a noisy word.
- LG2 rest (lane 261108e, 7 functions verified, 8.8 KB): SegmentLess 0x257cf0, LightWallShaded 0x2de610, slot 39
  LightOutdoorTiles 0x2cbd90, 40 LightWalls 0x2cc660, 42 LightListedWalls 0x2ccb80, 43 LightRoomsBySky 0x2d1720, 44
  LightListedBySky 0x2d1ec0. Test file: `tests/sg_lighting_walls.cpp`. The tiles fixture (lit object, lightmaps, textures,
  service at 0x10cc29c, normals, sun grids) is now `tests/sg_lighting_tiles.h`, shared with `sg_lighting_vertex.cpp`
  (an anonymous namespace: one copy of the fakes per test file). Facts:
  - None of these light vertex buffers (261108b's guess). They all light lightmap textures: room tiles from the world
    (+0x20 mWorld, class not identified: slot 76 (room, &list, flag) appends a room's tiles to a ServiceBlockVector of
    16-byte records, 79 gives a tile's room, 55/56/50 count, fetch and classify walls) and wall sides into rectangles
    from mRef24's slot 21. 0x195720 only frees the tile list.
  - A wall is {x0, y0, level, x1, y1, level} (levels as int32). Slots 40 and 43 light each segment once: a
    `std::set` in SegmentLess order of the segment with its ends ordered, find then insert. The far side is the
    segment with its ends swapped. Slots 42 and 44 light only the near side of each listed wall, with no set.
  - A side's room comes from 0x7f2340 (world code, kept original): 16 room bits in the low half of a noisy word.
    Slot 40 skips sides with a room unless the kind is 3. For kind 3 it lights only the rectangle's rows past 3 * its width (none if it is no taller).
    Slot 43 adds the sky colour only to sides with a non-zero room of positive weight. Slot 44 does the same, but its
    tiles are not checked for being shown or for room 0.
  - LightWallShaded reads its quad corners from 0x2d8120 (LG4's, kept original). Rectangles of 4 x 8 texels use fixed
    half-texel steps (u from -0.25, v from -1/12); others step 1 / (w - 1). Each texel's colour is written back to the
    running colour, so the next texel starts from it.
  - Unchecked reads, the original's preconditions: mSunHeights' cells (from corner x/y and mScale) and the room weights
    (an int16 index). The generator keeps NaN out of corner x/y and mScale, and keeps rooms below the weight count.
  - Stand-ins: `shape::CodePatch` replaces 0x7f2340 and 0x2d8120 in the image, which covers both sides, since both
    call it through OriginalFunction. The tests log the calls they receive. The world fake's slot 76 appends without
    clearing, as the original expects of it (slot 43 resets the list per room).
  - Mutants: 53, all killed. Random grid values never killed `x / 3` replaced by `x * (1 / 3.0f)` in slot 39's debug
    view: the two differ in the last bit, and that bit reaches a byte only at a rounding tie of the ramp. The generator
    now plants values up to 3 ulps from 3 * (2k + 1) / 128 (`NearTie`), and about 1 in 30 of them tells the two apart.
    Plan such values for any float-to-byte path whose operand order or constant a mutant changes.
  - Left: nothing in LG2. 0x2d8120 and 0x7f2340 stay original calls until LG4 and the world lanes take them.
- LG3 (lane 261108h, 14 functions verified, 1.7 KB; the rest split out as LG3b). Tests: `tests/sg_lighting_life.cpp`
  (the manager's slots on a random 0x548-byte image), `tests/sg_lighting_commands.cpp` (the commands, on the material
  commands' World from `tests/gz_material_commands.h` with a 0x430-byte state of their own). Facts:
  - Objects are lit through an "ObjectLighting" extension that 0xaeb5b0 finds by name (class not identified; kept
    original, the tests jump it to a fake). Its slot 3 (name, float) sets a value and slot 15 (name, &float) reads one;
    slot 12 also reaches its virtual base through the vbptr at +4 (vbtable entry 1) and calls that base's slot 18
    result's slot 23.
  - Slots 14 and 15 keep the given strength only when byte +0x4d is set and the current set's word +0x20 has bit 12
    (the lighting script's "edith" control switch, `gz/LightingCommands.h`); otherwise the strength becomes 1. Slot 14
    skips the update when "Strength" already reads within 0.001: a double compare of a float difference, so the `>` /
    `>=` and float-compare mutants are equivalent (no float lies in [0.001, 0.001f), 0.001f being the float just
    above 0.001). Both raise +0x500 to at least +0x508 * 1000. The tests plant +0 and -0 on both sides of that max,
    and the original agrees with ours, but the `>` / `>=` mutants of it still survive: MSVC compiles both to the same
    maxss, as LG1's note says of the hemisphere clamps.
  - Slot 33 clamps the floored texel coordinates as unsigned against the terrain size (+0x20c/+0x210), so sizes 0 and
    above 0x7fffffff pass huge columns to the image's slot 38. CurrentSet 0x2d37c0 compares the index unsigned too.
  - Slot 19 compares the name with strcmp (case matters) against the game's default name; the light-set pickers
    0x2e4480 and 0x2e10a0 and 0x2d0730 stay original (LG3b) and only al of 0x2e10a0's answer counts.
  - The commands live in an anonymous namespace (RTTI `?A0xa5581f72`), named nTSSG here. The attribute child's GetName
    is folded with the material script's attribute command (shared_vf_2df270, not hooked). The attributes object at
    the state's +0x404 (class not identified) takes slot 7 (parser face, settings name, attribute, value) and slot 8
    (base, settings name); the std::string at +0x40c holds the open block's settings name.
  - Mutants: 53 runs, 45 killed. The slot-19 _stricmp survivor led to a case-flipped default name in the test (killed
    on the rerun); the other survivors are equivalent: the two 0.001 compares, the max (three runs), a signed width the
    usual conversions make unsigned again, and the attributes command's case-insensitive compare against ":".
  - LG3b, the standalone shape: Create 0x2d83a0 (new 0x548 + constructor) has one caller, cDllCOMDirector's constructor
    0x244e30 (ours), and the destructor's only caller is the deleting destructor 0x2cbc40 (ours, which still calls the
    original destructor). So once the constructor and destructor are ours the class can go standalone, but they build
    and destroy members whose classes are not ours: three 0xb3d240 subobjects (+0xdc, +0x12c, +0x17c), the 0x3be100
    sun height map (+0x248, LG5), cLightSet 0xb3cfb0 (+0x2d0 and the temporary default set pushed by
    LightSets_EmplaceReallocate 0x2c9590 / CopyLightSet 0x2cb200, both library-shaped vector code), a list head from
    0x2e57d0, the stopwatch and two cRZStrings; the destructor calls 13 helpers (0x140fe0, 0x14c060, 0x15d790,
    0x177770, 0x197100, 0x1c0366, 0x2c9bd0, 0x2cb550, 0x2cb5d0, 0x2cb650, 0x2cb6c0, 0x2cbbb0, and
    cTextureHandle::Destroy 0xae82b0, ours). Slots 6-9 call LG4's builders and slot 11 cDiffusionLightExtension (LG7),
    which is why LG3b now follows LG4 and LG5 rather than LG1.

## LG3b split (lane 261110o)

LG3b split (lane 261110o, 2026-11-10). LG3b became LG3b-LG3h. Every function below is thiscall on the manager (0x548
bytes) unless it says otherwise. Offsets are from the manager's start; DoMessage's `this` is the message-target
subobject at +4.
- LG3b, part 1 (done). Tests: `tests/sg_lighting_lifecycle.cpp` (5 tests, 12000 cases each); fakes in
  `lightfx::life` (tests/sg_lighting_fakes.h: `StandServer` message server, `RzHeap`, `Ambients`, `PathServices`).
  - Slot 22's separator 0xda52b4 is "/", not "\": a test with only backslash paths never reaches PathExists (lane
    261110o's first mutants all survived for that reason).
  - 0x1c03b7 tail-calls Malloc; the option list's strings are GZStrings (the allocator service's), the list nodes are
    `AllocateListNodes` 0x1e7190 (0x20 bytes each) freed by DestroyStringListNodes 0x1d5ea0.
  - FillShared does not set `gLerps[].vt`: a test that releases sky samples or +0x228 sets it itself.
  - ApplyLightSet's two messages are not null-checked (ORIGINAL-BUG in src); the null case is not tested.
  - Mutants: 21 run, 19 killed; the 2 survivors equivalent: falloff `>=` (0x2d07f1-0x2d0808: the float is widened by
    cvtps2pd and compared by comisd with the double 1e-6 at 0xdaaa28, which no float equals) and a plain multiply for
    `MulFirst` (0x2d07a5 / 0x2d07b0 movss then mulss: the first factor's NaN wins, which our build of the plain product
    also does; MulFirst keeps it independent of operand order).
- Library instances in the range (never ours): 0x2c9bd0 _Erase_tree, 0x2e57d0 list-node allocate, 0x2cbbb0 the
  0xb3d240 block's string tidy (Blob4<0x50>), 0x2cb650 vector<Blob<108>>::_Tidy, 0x2c9c50 vector<char> resize,
  0x2941e0 (DoMessage's ambient-map resize), 0x2e59d0 (an inlined strcmp returning bool, 55 bytes: a library string
  compare), 0x2c90d0 (destroy a range of cSkySample; library-shaped, called by Shutdown), 0x2cb550 / 0x2cb5d0 /
  0x2cb6c0 (the destructor's tree / list tidies). Not library and not ours: 0xb3cfb0 cLightSet ctor (466),
  0xb3d240 (130, the settings block ctor: words 4, 1.0, 3.0, 0.2, 3.0, 0.2, 0.5, 0, 0, 1.0, 1.0, 0, a cRZString at
  +0x30), 0xb3ce50 (30), 0xb3ce70 (310), 0x2e29f0 (118, below), 0x2dfe10 (178, below), 0x2ca590 (165), 0x1d4ab0 (84),
  0x3aab80 (831), 0x3ab990 (687), 0xaeb5b0 (238, find a named extension), 0x20e0b2 (43).
- LG3c recipe.
  - Checked against the disassembly by lane 261110q. Notation: "offset 0x4c" is the vtable byte offset, "slot 19" the
    index (offset / 4). The image's operator new / delete are 0x824632 / 0x824624 (sized delete; the test patches them
    as tests/sg_lighting_select.cpp does).
  - Slot 5 0x2df8a0 LoadLightingFiles (thiscall, ret 0). The receivers, in order:
    1. A std::list of strings (node 0x20 bytes, the string at node+8) made by AllocateListNodes 0x1e7190 (this = &head,
       stdcall (1, 0); the allocator service's).
    2. CommonImplSlot5 0x1d0c60 (cdecl: 0x6c9f7a1f, &list, 1, 0, ~0xb39360()), where 0xb39360 is a 6-byte game helper
       answering 0x20000 (so the mask is 0xfffdffff). The list is walked from the last node to the first (the reverse
       iterator: start at head->prev, stop when the node reached is head->next). For each string: a cRZString on the
       stack (game vtable 0xd9b470, std::string built from the text) goes to cRZFile::PathExists 0x1c1242 (cdecl,
       &rzstring; al); when true, the parser (+0x30) offset 0x18 (slot 6) (const char *path, 5). The string's heap
       buffer is freed with the sized delete.
    3. The same call again with the mask 0x20000, onto the same list without clearing it first (what the list holds the
       second time is the forwarder's doing: `StandPaths` appends, so the second walk sees both batches), walked the
       same way.
    4. The parser offset 0x1c (slot 7) (no arguments).
    5. The resource service: getter 0xb390c0 (CachedServiceGetter<0x10faf6c, 0x056b906e, 0x9af5e924>), its offset 0xc
       (slot 3) gives the resource manager; manager offset 0x4c (slot 19) (&vector, 0xadee8d84) fills a 12-byte
       {begin, end, capacity} vector of 16-byte keys.
    6. 0x2d0ae0 (this, &vector).
    7. The vector's storage (when begin is non-null) freed through the allocator service (GetAllocatorService 0x1be693,
       cached in the static 0x10c95d4 behind the thread-safe init guard 0x10c95d8) offset 0x10 (slot 4) (begin), then
       the vector zeroed; DestroyStringListNodes 0x1d5ea0 (cdecl: &head, head) and FreeThroughAllocatorService 0x197100
       (this = &head; head, 1).
    Fakes: `PathServices` (0x1d0c60, 0x1c1242) exists, and `StandPaths` pushes GZStrings (the allocator service's): a
    std::list can't be reserved, so either keep the list's nodes out of the AllocationCounter count on both sides
    alike or have the fake allocator hand out preallocated nodes. New: the resource service and manager (slot 3 of the
    service; offset 0x4c filling the vector from the fake allocator service, so that the slot-4 free matches), the
    parser's offsets 0x18 / 0x1c (log path text and the 5; slot 7 logs). The allocator service the list and the vector
    use must be one fake, given to both sides through 0x10c95d4 and the AllocateListNodes / FreeThroughAllocatorService
    path. 0x2d0ae0 is ours once the lane does it: stand it in (log the vector's begin / end) for slot 5's test.
  - 0x2d0ae0 ReadLightingResources (thiscall, ret 4: the key vector). The receivers, in order:
    1. The resource manager as above (0xb390c0, offset 0xc), held in a local.
    2. The parser: (+0x30) offset 0x24 (slot 9) gives an object reached through a virtual base: AddRef is the virtual
       base's offset 4 (slot 1): ecx = p + 4 + vbtable[1] (the vbtable pointer at p+4, its second entry); the final
       Release the same way, offset 8 (slot 2). A null parser skips the loop.
    3. The key count is (end - begin) >> 4, read once; the keys are re-read from begin + 16 i each pass. Keys whose
       first word is not 0xadee8d84 are skipped.
    4. Manager offset 0x9c (slot 39) (key, &obj, 0) answers al (the out word is zeroed first); false skips to the
       release of obj (step 9).
    5. obj offset 0x28 (slot 10) answers the size n. The local std::vector<char> (operator new memory) is resized to
       n + 1, new bytes 0: grows through _Resize_reallocate 0x2c9c50 (library) or, within capacity, memset 0x17bd90;
       shrinks by moving end.
    6. obj offset 0x20 (slot 8) (begin, n) answers al; false skips to step 8.
    7. Manager offset 0x88 (slot 34) (key, &nameObj) (the out word zeroed first; its answer is ignored); a null nameObj
       skips to step 8. Else nameObj offset 0x2c (slot 11) (&rzstring) fills an empty cRZString (game vtable 0xd9b470,
       in place); the parser's own offset 0x38 (slot 14) (begin, n, name text) (on the parser pointer, not the
       virtual base); the name's heap buffer freed; nameObj offset 8 (slot 2).
    8. obj offset 0x18 (slot 6) closes (whenever the open succeeded, read or not), then the vector is cleared (end =
       begin, the capacity kept for the next key).
    9. obj (when non-null) offset 8 (slot 2).
    After the loop: the parser's virtual-base Release, the vector's storage freed with the sized delete.
    Buffer sizes: the read buffer holds n + 1 bytes (the fake's slot 10 answer plus the 0 terminator; slot 8 must
    write at most n). Reserve nothing in the fake: the vector is the function's own (operator new, patched), so the
    heap compare covers it; make the fake's sizes include values past the previous capacity (growth), within it, and
    0. The name is a cRZString the fake assigns (in place and heap-sized names). New fakes: the resource manager
    (offsets 0xc on the service, 0x4c, 0x88, 0x9c), the resource object (offsets 8, 0x18, 0x20, 0x28), the name
    object (offsets 8, 0x2c), the parser with a virtual base (offset 0x24 on +0x30 answering it; offsets 4 / 8 at the
    vbtable-adjusted address, offset 0x38 on the primary). The answers the original reads before and after a call
    (the open and read results, the size) change per call.
  - Done by lane 261110q (0x2e10a0, 0x2e4480, 0x2e29f0, 0x2dfe10; the notes below are kept for reference). Found
    there: 0x2e59d0 is a 55-byte game helper (strings equal: strcmp == 0), not library, and not ours yet (ours uses
    strcmp; a candidate for a later lane); 0x2e10a0's second lookup destroys its temporary before storing mCurrentSet
    and assigns mName from the argument; 0x2dfe10's object from the definition's slot 7 is not null-checked before
    slot 13.
  - 0x2e10a0 SelectHoodLightSet (const char *name; ret 4, bool in al): inlined strcmps against "day" (0xdb60cc),
    "neighbourhoodImposter", "neighbourhood", "overcast"; then 0x2e59d0 (game helper, strings equal) against spring / autumn
    (0xdb60fc) / winter -> 0x2e29f0(1); night / demoNight / neighborhoodnight / vacationNight -> 0x2e29f0(3); morning
    -> 0; evening -> 2. 0x2e29f0 (118 bytes, not ours: take it here) stores its argument at +0x48 and sets two
    options through 0xb39000's slot 0x7c (index, value): 0 -> (0,0),(1,1); 1 -> (0,1),(1,0); 2 -> (0,1),(1,1);
    3 -> (0,0),(1,0). Then the "lotSkirtReflectionSkybox" environment cube through 0x2dfe10 (178, not ours: the
    cached queried object's slot 0x7c test, slot 0x84 get, the material's slot 0x34 "skyboxCubeTexture", slot 0x5c
    set) for the day / night skymaps, or g_SgSystemCell slot 0x7c. If the switch byte 0xffde40 is clear, name +
    "NoPortals" through FindLightSet first, else the name; when found, mCurrentSet (+0xd0) = the index and mName
    (+0xb4) assigned. Trap: Ghidra garbles the `assign` target (read the disassembly).
  - 0x2e4480 SelectTimeOfDayLightSet (ret 0): only when +0x14 (initialised) and +0x4c are set. 0x20df9a's slot 0x3c(4)
    gives the hour kind (a short), switched 0-3 into day / evening / night / morning (morning and evening only with
    the flag +0x6c); vacationNight through the 0x20ddfb singleton's slot 0x18 -> slot 0x3c -> slot 0x7c; the season
    through BitMask(7) with HasOptionBits 0xb39490 and the season slots 0x48 / 0x44 / 0x8c (spring / autumn / winter /
    overcast); FindLightSet, falling back to "day". Then a cRZString copy of +0xb0, SelectHoodLightSet, and if the
    name changed: ApplyLightSet (ours), +0x80 = 1, +0x83 = 1. Trap: many inlined small-string reallocations; compare
    the strings by content and capacity class (in place or heap), not by pointer.
  - Slot 6 0x2d10b0 SetupLot (sceneManager; thiscall, ret 4). Checked by lane 261110q; the receivers, in order:
    1. Terrain (+0x1c) offset 0x15c (slot 87): an x87 float r, then fld1 / fdivrp: +0x200 = (float)(1 / r) (test r
       0, negative, NaN, huge).
    2. Terrain offset 0x14c (slot 83) and 0x150 (slot 84): integers in eax, stored as they are at +0x20c / +0x210;
       +0x204 = +0x20c + 1, +0x208 = +0x210 + 1. No int64 truncation here (the older note's "as slot 8" was wrong for
       these two): no x87-to-integer inputs in this function.
    3. Terrain offset 0x9c (slot 39) -> +0x20, the ref-pointer assignment: skipped when equal; the new one's offset 4
       (AddRef), stored, then the old one's offset 8 (Release).
    4. The system 0x20defb offset 0xc0 (slot 48) -> +0x24, the same assignment.
    5. When the byte 0xffde34 (g_NoFlatLights) is non-zero: the lit object (+0x18) offset 0x14 (slot 5), no arguments.
    6. +0x40 = 1 (dword); the word at +0x69 = 0x100; the argument -> +0x28 (the same assignment, offsets 4 / 8).
    7. operator new(0x1c) 0x824632, cLerpLightSet::cLerpLightSet 0x3c0ec0 on it (null skips it), assigned into +0x228.
       Trap: cLerpLightSet is a cRZRefCount (slot 0 the destructor, slot 1 Release 0x1b94af, slot 2 AddRef), so this
       assignment calls the new one's offset 8 and the old one's offset 4, the other way round from steps 3-6.
    8. SkySampleKey 0x3a97d0 (cdecl, 0) and cLerpLightSet::SetKeys 0x3c2e30 (this = +0x228; key, 0).
    9. BuildSunHeightMapLights 0x2cfd60; the word at +0x80 = 1, the byte +0x83 = 1; SelectTimeOfDayLightSet 0x2e4480
       (ours now: stand it in).
    10. Terrain offset 0x18c (slot 99) (&rzstring: an empty in-place cRZString, game vtable 0xd9b470) answers al; when
       true, this's own offset 0x58 (slot 22, FindLightingFile, ours) (its text). The string's heap buffer freed.
    Fakes: `LerpConstruct` / `LerpSetKeys` (tests/sg_lighting_fakes.h) and `BuildSunHeightMapLightsStand` exist; the
    terrain view and the system 0x20defb (`lightfx::StandSystem`) are in sg_lighting_lifecycle.cpp's world (move it
    into a header to reuse it). New: terrain offsets 0x14c / 0x150 / 0x15c / 0x18c (the last filling the string in
    place and heap-sized), ref objects for +0x20 / +0x24 / +0x28 with counted AddRef / Release that log, the old
    cLerpLightSet at +0x228 (null and set) with its Release logged, and stand-ins for 0x2e4480 and slot 22 that log
    the members steps 6-9 set. 0x3a97d0 can be the game's on both sides (as sg_lighting_portals.cpp does).
- LG3d recipe. 0x2e3710 ReadRoomSettings (parser; ret 4): named reads through 0xaf7190 (float), 0xaf7210 (int), 0xaf7110
  (bool), each (parser, name, &member, &found), the found flags or'd; sections through parser slot 0x50 (enter) and
  0x54 (leave): 0xda4e10, "object", 0xda8b58. Members written: +0x1d4, +0x1cc, +0x1d0, +0x12c-+0x158 and +0xdc-+0x108
  and +0x17c-+0x1a8 (the three 0xb3d240 blocks), +0x1d8-+0x1e8 (portalCorner defaults to +0x1e0 when not found),
  +0x240, +0x244, +0x2ac, +0x60, +0x64, +0x1ec, +0x1f0, +0x6b, +0x6c, +0x70, +0x74, +0x78, +0x7c, +0x2bc, +0x2c0, +0x87,
  +0x508, +0x54, +0x58. Then "lightRangeCutoff" (default 0x3e800000, 0.25) set as the AnyFloat32 option
  "lightRadianceRangeCutoff" through the framework object 0xac1887e / 0x4bb0d269, slot 3. Test: stand-ins for the
  three readers answering from a drawn table (found or not, per name); log each name hashed. Sonnet.
- LG3e recipe.
  - DoMessage 0x2d44b0 (on the +4 subobject: every member offset in the decompile is 4 less than the manager's).
    Switch on the message id: 0x2bf18d56, 0xfe3cf23, 0xfb96150, 0x8d, 0xfb96149, 0x4b3bc675 (room settings: swaps the
    light-set vector, resizes the ambient maps through 0x2941e0 (library) and 0xb409f0 (513, ours since lane 261111n)), 0xd23b7d7c,
    0xb23b7d66, 0xeb425393, and the others in the decompile. Opus.
    Corrections (lane 261110s, from the disassembly): 0x2941e0 is a counted-vector growth (the ambient maps'), written
    as our own; the ids are also 0x2df90c05 (the message's object's lighting resources, QI 0x656b8f0c, slot 19 with a
    key filter of type 0xadee8d84) and the option range 0x2bf18d58 + 0..9 (rows 0xffde40 + 0xc * i, value byte 4 of
    the message's data 2) plus 0x2bf18d56 (the byte 0xffde34). The image's ServiceBlockVector::FreeBlock 0x195720
    frees through the allocator service (cell 0x10c95d4, slot 4) while ours calls RZMemory::Free: a test needs a fake
    service whose slots 3 / 4 go to the same RZMemory stand-ins (tests/sg_lighting_messages.cpp, `msgfx`).
  - Slot 10 0x2df430 Update: Ghidra types `this` as cRZMessage2Standard (wrong). If parser (+0x30) slot 10 (0x28): parser
    slot 7; if +0x524's path is set and exists, parser slot 9's result slot 12 (path, 0). Then message 0x4b3bc675 with
    SetObject (slot 33) posted through the server's slot 3 (`StandServer` exists); the resource reload through 0x2d0ae0;
    scene manager (+0x28) slot 17 -> own slot 25's result slot 9; +0x80 = 1. The +0x80 / +0x81 / +0x84 / +0x88 state
    machine over RebuildAll(1) / RebuildStep; the stopwatch +0x4e8 (0x1c95cf IsRunning, ElapsedAsFloat, Stop; the
    `Watch*` fakes exist); Lerp 0x2dfc80 at (t - +0x504) / (+0x500 - +0x504); then the lit object's slots 0x54 / 0x50
    under 0xffde88 and g_NoFlatLights, SetSceneFlags 0xaeeea0 (scene, 0xc) with +0x86, and 0x20ddfb's slot 0x58 ->
    slot 0x50 -> slot 6.
    Corrections (lane 261110s): "path set" is the +0x524 string's slot 7 and the path its slot 5; the try/catch covers
    only the file run and skips the message; +0x500 is cleared; SetSceneFlags is gated by +0x85.
- LG3f recipe. Constructor 0x2ca6f0 (thiscall, ret 0; Ghidra shows edx passed on to 0x1c02fb: check the disassembly
  for whether it is live): vtables at +0 and +4 (cIGZMessageTarget2 first, then the manager's two), +8 = 0,
  +0xc std::set<unsigned> (0x1c02fb), +0x14 = 0, +0x18-+0x30 = 0, +0x34 invalid index (0x18bf80), +0x38-+0x40 = 0,
  +0x44 = 0x100, +0x48 = 3, the word at +0x4c = 0x101, +0x50 = 1.0, +0x54 / +0x58 = 0, the word at +0x5c = 0x100,
  +0x5e = 1, +0x60 = 0.12, +0x64 = 0.9, +0x68 = 0x10000, +0x6c = 1, +0x70 / +0x74 = 0, +0x78 = 0.3, +0x7c = 1.0,
  +0x80 = 0x1000000, +0x84-+0xac = 0, a cRZString at +0xb0, +0xd0 = -1, a list head at +0xd4 (new 0x14 bytes, the
  node pointing at itself, word +0xc = 0x101), three 0xb3d240 blocks (+0xdc, +0x12c, +0x17c), +0x1cc-+0x210 constants
  (0.25, 1.0, 1.0, 0, 1.0, 0, 0, 1, 1.0, 1.0, 0, 0, 0, 1.0, 0x41, 0x41, 0x40, 0x40), +0x214 another list head (0x2e57d0,
  library), +0x21c-+0x23c = 0, +0x240 / +0x244 = 1.0, cSunHeightMap at +0x248 (ours), +0x2ac = 1.0 ... +0x2cc = 1.0,
  cLightSet at +0x2d0 (0xb3cfb0), cRZStopwatch(4) at +0x4e8, +0x500 = 0, +0x508 = 0.5, a cRZString at +0x524 (its std::string +0x528, size +0x538,
  capacity +0x53c), and the
  default light set pushed through LightSets_EmplaceReallocate / CopyLightSet. The destructor undoes it through the
  13 helpers listed above. Create 0x2d83a0: operator new(0x548) + constructor. Test: both sides construct into the
  same drawn bytes and are compared word by word (vtables and heap blocks as ids), then destroyed. Opus.
  Corrections (lane 261110t): edx into 0x1c02fb is not live; +0xd4 and +0x214 are std::set trees, not lists;
  0x2cb200 is LightingState's member-wise copy (the name built from its characters and length), a game struct's, not
  library-shaped (0x2c9590, the vector growth, is); +0x504 is cleared too and +0x518 is left unwritten; the default
  set is pushed while +0xd0 is -1, and 0 is stored after the push (0x2cac4c). The destructor's release order and the
  +0x2c member's release through its vbptr (+8, offset in entry 1) are in src/sg/cLightingManagerCreate.cpp. The
  test's heap identity (aligned big strings, end pointers, reused blocks) is in tests/sg_lighting_construct.cpp.
- LG3g recipe.
  - Init slot 3 0x2d98c0 (ret 0): only when +0x14 is clear (sets it). The message ids registered on the +4 target
    through the KeyMapSlot5Walker at +0xc; +0x18 (the lit object) and +0x1c made and slot 3 called; +0x2c the
    cDiffusionManager (0x3c4140, held through its virtual base); +0x30 the parser from the framework
    (0x5cf9459a / 0x1cf94583), its slot 5 (diffusion, 0); the texture manager's slot 0x50 (key, "nhoodLightMap", 1)
    into a cTextureHandle; +0x238 (0x253d2018 / 0x53d200a) and +0x23c (0xac06a66f / 0xc069ed0) from the COM maker,
    +0x238 slot 0x174(+0x23c); eleven commands 0x2bf18d56, 0x2bf18d58-0x2bf18d61 registered on the framework object
    0xac1887e / 0x6bb22f38 slot 4 (target +4, id, a temporary string, the command vtables 0xffde30-0xffdea8, 12
    bytes apart); the render-group masks +0x50c-+0x520 from RenderGroupRegistry slot 3 (names 0xda63d4, "Props",
    "Portals", 0xdb6074, "LotSkirt", "Shade", "Walls", "Floors", "Ground"; +0x520 also or's the four before it); two
    new cLerpLightSets into +0x22c and +0x230 (SetKeys).
  - CORRECTIONS (lane 261110u, from the disassembly): the "eleven commands" are property-manager notifications, not
    commands. The registry is cIGZPropertyManagerString (framework slot 5 GetSystemService 0x0ac1887e / 0x6bb22f38);
    Init calls its slot 4 (AddNotification: target +4, message id, a temporary string, a default word) and Shutdown
    its slot 5 (RemoveNotification: target, id, string). The strings come from the name-pointer cells at .data
    0xffde38 + 12*i (read as `const char *`; the "vtables 0xffde30-0xffdea8" are AnyBoolean rows, the default word
    passed is the row address 0xffde30 + 12*i); ids 0x2bf18d56 for i = 0, 0x2bf18d57 + i after.
  - Shutdown slot 4 0x2e2b60: VERIFIED (lane 261110u, src/sg/cLightingManagerInit.cpp, tests/sg_lighting_init.cpp).
    Real order: guard (+0x14 clear: return true, nothing else; every other value runs it); clear +0x14 and +0x69;
    framework GetSystemService into a ScopedRef; eleven RemoveNotification (cell read fresh each iteration); texture
    Reset; parser +0x30 slot 4 (NOT null-checked) then release; +0x2c release through its virtual base; +0x1c, +0x20,
    +0x24; +0x18 slot 4 then release (the member is re-read after the call); CallSlot6ForEachKey over +0xc; the +0x28
    block (RemoveSampleLights, RemoveBuiltLights, release, re-read); +0x238, +0x23c; sky samples cleared (0x2c90d0,
    never hooked); path cleared; +0x22c / +0x230 slot 1; the settings ref released; always returns true.
  - Init slot 3 0x2d98c0: VERIFIED (lane 261110v, src/sg/cLightingManagerInit.cpp; tests/sg_lighting_init.cpp
    sg_lighting_init_init). The recipe above is wrong where this list says; the real order, from the disassembly:
    - guard: +0x14 set returns true (not 0) and does nothing else; else set it. Init always returns true.
    - CallSlot5ForEachKey (0x1c0458) over the set at +0xc with the target this ? this + 4 : 0.
    - Only when byte 0xffde34 is set: new 0x94, cDiffusionManager's constructor 0x3c4140 (its return used), assigned
      to +0x18 (AddRef 1 new, store, Release 2 old; nothing when equal), then +0x18 re-read for its slot 3 Init (inside
      the branch; nothing is made at +0x1c here).
    - +0x1c: the world DB from 0x20e0b2 (GetCachedWorldDB: cell 0x10cc298, filled once through 0x20dd6f
      AcquireWorldDBRef, framework slot 5 0x4a037ee3 / 0x49ff7d6f), assigned the same way. Still the game's.
    - +0x2c: a nTSSG::cLightingParserState (0x43c bytes, built inline: vbptrs and virtual-base tables, then
      cTSLightingParserState's constructor 0xb3ce70 with flag 0, its own vtables 0xdb5f60 / 0xdb5f7c / 0xdb5f8c, zero
      vtordisps, +0x404 0, an empty cRZString at +0x408). Not the cDiffusionManager. Assigned through its virtual
      base cIGZUnknown (+8 + vbtable[1]; AddRef 1, Release 2).
    - +0x30, the cFileParser (0x5cf9459a / 0x1cf94583): old one nulled and released, the COM maker into it, then its
      slot 3 Init, then slot 5 SetParser(+0x2c's cIBaseParser face (+8 + vbtable[2], null for null), 0). Neither
      checked for null (a maker that writes nothing crashes the original, 0x2d9af0).
    - The shade texture: a COM local made from 0x2a956dad / 0x2a956da8 (missing from the recipe), the texture
      manager's slot 20 Add(image, "nhoodLightMap" at 0xdb60ac, 1), its id through a temporary cTextureHandle
      (0xae8260 InitFromId, 0xae82e0 Assign into +0x34, 0xae82b0 Destroy); the local is released at the very end
      (after the settings ref), not nulled.
    - +0x238 (cILightRefNode: kLightRefNodeClass / 0x53d200a) then +0x23c (cILinearFogLight, 0xac06a66f / 0xc069ed0),
      each remade as +0x30; then +0x238's slot 93 SetLight(+0x23c), unchecked (0x2d9c0b).
    - Settings: as the CORRECTIONS above (eleven AddNotification; nothing when the framework or the service is null).
    - Groups: +0x50c-+0x520 zeroed, then each or'd with its bit (1 << (slot 3 answer & 31)) read after the call:
      +0x50c/+0x510/+0x514 (0xda63d4, 0xdb076c, 0xdb0764), +0x518 twice (0xdb6074 and 0xdb607c), +0x51c Shade
      (0xdb34ec), and between Shade's call and its store +0x520 |= the four words +0x514, +0x518, +0x510, +0x50c as
      they are in memory; then +0x520 |= the bits of 0xdb606c, 0xdb2b1c, 0xdb2b24.
    - +0x22c and +0x230: new 0x1c cLerpLightSet (0x3c0ec0), assigned with slot 2 as AddRef and slot 1 as Release
      (cRZRefCount), each followed by SetKeys(SkySampleKey(0), 0) and (…, 1) on the member re-read.
    - Not testable: the +0x30 / +0x238 makers writing nothing, a null texture manager, operator new failing.
- LG7f notes (lane 261110y; cTSLightingParserState 0x418 bytes and nTSSG::cLightingParserState 0x43c bytes, layouts
  in src/sg/cLightingParserState.h).
  - The image's cBaseParser bodies take the cIBaseParser face (part + 0x1b8; QueryInterface takes + 0x1b0). Until lane
    261202a ours took the part, so a test standing in for one patched each side separately (BaseStandIn in the test);
    since the classes are real, our overrides take the face as the image's do, and the stand-ins use one fake for both.
  - Lane 261202a (real classes): both are `class ... : public cBaseParser` / `: public cTSLightingParserState` with the
    compiler's constructors, destructors and tables; the adapters and the face-thunk hooks are gone, the image's
    bodies trapped (callers.py). One narrowing in LightingParserState_DerivedDeletingDestructor: the vtable words at
    0, 0x42c and 0x434 on entry to the base destructor are not compared (the game's derived destructor leaves them,
    ours holds our derived tables; the base destructor overwrites all three before anything reads them). The
    vtordisps are still compared.
  - cBaseParser::Initialise 0xb02880 returns at once when its once flag (part + 0x10) is set, and calls face slots 8
    and 24; the base Initialise 0xb3eea0 ignores its result, the derived 0x2da270 returns false on false.
  - Call tables (callee: ours or the game's):
    - 0xb3d510 LightingState::operator= (814): 0x144402 string assign (library); the values copied inline.
    - 0x2da270 derived Initialise (320): 0xb3eea0 (ours), 0x824632 new (library), 0x3c6a30 cLightSettings'
      constructor (ours), 0xaf7820 cCommand::Construct (ours), 0xaf7750 cBlockCommandBase::Construct (ours).
    - 0xb3ea80 cTimeOfDayCommand::Execute (307): 0x173790 / 0x144402 string (library), 0xb3c7f0 the times vector's
      push_back growth (library-shaped), 0x824624 delete; face slot 31 EvalFloat (ours).
    - 0xb3d3e0 Destruct (301): 0x2cb5d0 (LightingState vector tidy), 0xb3d300 / 0xb3d380 vector _Tidy (library),
      0xafe1b0 cBaseParser's destructor (ours).
    - 0xb3d8a0 Reset (270): 0xaff120 cBaseParser::Reset (ours), 0x2c9160 / 0xb3c780 / 0xb3c9d0 / 0xb3cd00 vector
      clear and insert (library), 0xb3d240 / 0x2cbbb0 the settings block (ours, lane 261110t).
    - 0xb3eda0 FindState (243): 0xb3d510 (ours).
    - 0xb3eea0 base Initialise (233): 0xb02880 (ours), 0x824632 new, 0xaf7750 (ours); face slots 2 and 4.
  - Not this class in 0xb3cd00-0xb40a00: 0xb3d840 (shared_vf); library STL 0xb3cd00, 0xb3d300, 0xb3d380, 0xb40120,
    0xb3c7f0, 0xb3c9d0, 0xb3c780; cLightingManager's 0xb3f770 / 0xb3f7f0 (caller 0x2cfd60); the imposter-side
    0xb401c0, 0xb40540, 0xb402a0, 0xb40970; 0xb409f0 (the ambient map load, called by DoMessage 0x2d44b0);
    0xb3ce70 (the constructor, lane 261110v).
  - Found: cp::cBlockCommandBase::Construct (ours, src/gz/CommandParser.cpp, 0xaf7750) is not exception-safe: the
    original frees the list head node and the bucket vector when FillBuckets 0x15fdc0 or NamePool::Construct 0xaf66b0
    throws; ours leaks one or two blocks. The lane's test stands in for the command constructors, so it does not
    cover this.
- LG3h recipe.
  - Slot 13 0x2e4c40 ApplyObjectLighting (node, kind; ret 8). Ghidra reads `this` as a stack local (local_18): read
    the disassembly for every member use. 0xaeb5b0 (node, "ObjectLighting", 0) finds the extension; its slot 0x3c
    ("Strength", &value) with value 1.0 first; the strength times cRZRandom::RandomDoubleRangeUniform(1 - +0x70,
    1 + +0x70); zero without g_NoFlatLights; SkySampleKey(0); a branch-node filter 0xaea7c0 (0xf, 0x53d200a) over
    the node's slot 0xb0 iterator (slots 0x10 next, 0x14 current); each node's name (t_ObjectDisplayName), lowered,
    tested for the suffix "_designmodelight" (kind 0 only), cut with Left; 0x3aab80 / 0x3ab990 (not ours) per light;
    events 0xe9d24d51, 0x49e37821, 0x8a561e23 (cIEventHeader, 0x2ca590 / 0xb3ce50); the filter destroyed (0xaea7f0,
    ours). Opus.
  - Slot 11 0x2d14b0 (334): kinds 8 / 9 run the 0xaea7c0 filter over the node's slot 44 iterator and send event
    0xe9d24d51; others 0xaead10 / 0xaeb3f0 "ObjectLighting".

## LG3h notes (lane 261110w)

LG3h notes (lane 261110w, 2026-11-10). Done: 0x2e59d0 StringsEqual (55), 0x2ca590 cExtensionSearch::Construct (165),
slot 11 0x2d14b0 PrepareObjectLighting (334), slot 13 0x2e4c40 ApplyObjectLighting (2632), in
src/sg/cLightingManagerObjects.cpp, tested in tests/sg_lighting_objects.cpp (hand-written vtable fakes in namespace
sgobjfx: slot 120 is past ts_services_fixture's 96 slots, so the fixture was not raised). The cLightingManager row is
complete with LG3h.
- Recipe corrections (from the disassembly, then the tests):
  - Slot 13's second argument is a light name (const char*, or null), not a kind. With a name, a light is picked when
    `_stricmp(tag, name) == 0` (the tag is not null-checked on that path; the test draws no null tags with a name).
    Without one: a null tag is picked; else the tag lowered is tested for "_designmodelight" (0xdb08c0, 16, case flag
    1); no suffix is picked; with it the stem (Left, strlen - 16) is compared (`_stricmp`) with the design mode's
    slot 53 answer for the object's first and third design-mode names (0x3aab80 fills four strings).
  - 0x3aab80 and 0x3ab990 take the object, not the light: cdecl 0x3aab80(object, four cRZString*), cdecl
    0x3ab990(object, cRZString *name) -> a design mode or null (slot 53: name -> const char* light stem). Called once
    per suffixed light per name, an empty name skipped.
  - "Strength" is read through the "ObjectLighting" extension's slot 15 (name, &float), not slot 0x3c (that's its byte
    offset). The draw is RandomDoubleRangeUniform(1 - +0x70, +0x70 + 1) (subss / addss in float, then the double
    product with mulsd: a NaN strength wins), zeroed while 0xffde34 is clear.
  - 0x2ca590 is not an event: it is a search holder {mObject, mNode} constructed on the stack, the first extension
    (slot 21, slot 20 next) answering QI(iid 0x8a561e23) on the node, else on its parents (slot 34); an extension that
    writes its out and answers no is released before the next is asked. Slot 13 then releases the holder's reference
    through the virtual base and AddRefs its own (the net count is unchanged).
  - The modifiers are the current set's [5] when the light's slot 86 layer word ([ret + 4]) equals SkySampleKey(0),
    else [4]: intensity * strength * m.c * +0x50 (set through slots 0, 23, 3), falloff (slot 26) * m.d (slot 6),
    then DropLightCopy (92); when GetLight (95) answers, attribute 0xe9d24d51 = m.a * strength * +0x50 * its value and
    0x49e37821 = value * m.b, each read with GetAttribute (10) into a ScalarEvent whose value the original leaves unset.
    A light not picked: when GetLight answers, 0xe9d24d51 set to 0 and the diffusion extension's intensity to 0.
  - 0x2e59d0 is not called by slots 11 / 13 (other callers use it: DoMessage's season names). It is game code (an
    inline strcmp loop ending `sete al`; the equal path returns eax = 1, the other junk upper bytes: compare al).
  - 0xffde34 is the diffusion-lighting option byte (message 0x2bf18d56), now annotated g_DiffusionLighting (was
    g_NoFlatLights): set, Init makes the cDiffusionManager and slot 10 adds no flat outdoor light; clear, slot 13
    lights objects at 0.
- Not ours, called through OriginalFunction (src/sg/cLightingManagerObjects.cpp): 0xaeb5b0 (find a named extension),
  0xaead10 (the object wants lighting), 0xaeb3f0 (find or make a named extension), 0x3aab80
  (GetObjectDesignModeNames, 831) and 0x3ab990 (FindObjectDesignMode, 687, recursive over the object's children). The
  last two belong to the design-mode module 0x3aa260-0x3ac250, not to lighting: a row of their own there (with the
  design-mode class slot 53 answers from); the first three to the scene-graph extension helpers (0xae7900-0xaeb5b0).
- Call tables (receivers as in the source's hints):
  - Slot 11: object 120 -> owner 98 (movzx ax; 8 / 9). Kinds 8 / 9: filter ctor, object 44 (range, 0, filter), per
    node IsEqual 4 / Get 5 / SetAttribute 7 (0xe9d24d51, 0, event 0) / Next 6; the range released end, begin,
    cursor; the filter dtor. Else 0xaead10(object, 2) and, when it answers, 0xaeb3f0(object, "ObjectLighting", 1).
  - Slot 13: 0xaeb5b0(object, "ObjectLighting", 0) (null: return); ext 15 ("Strength"); the random draw; 0xffde34;
    SkySampleKey(0); filter ctor; object 44; per node: Get 5, QI 0 (0x53d200a, no null check of the answer), GetTag
    26, the pick (above); picked: 86, 0x2ca590 walk (21, 0, 20, 34), base Release / AddRef, diff 0, 23, 3, 26, 6,
    light 92, 95, 10 / 7 for each attribute, base Release; not picked: 95, 7, 0x2ca590 walk, base Release / AddRef,
    diff 3 (0), base Release; then light Release 2, Next 6, IsEqual 4; the range released end, begin, cursor; the
    filter dtor.

## LG4 split (lane 261109j)

LG4 split (lane 261109j, 2026-11-09). LG4 (47 KB) became LG4a-d, bottom-up. LG3b's builders are in LG4a (0x2dff00,
0x2dffd0) and LG4d (0x2cfd60, 0x2d2a70). About 3 KB of LG4's old range is library code (the vector / set instances
listed in the rows) and stays the toolchain's.

## LG4a notes (lane 261109j)

LG4a notes (lane 261109j, 2026-11-09). The sky samples are cSkySample (0x8c bytes: six vectors and weights, the
counts +0x60..+0x68, a std::vector of light refs +0x6c, lerp sets +0x78 / +0x88, a std::vector of 0xcc-byte
cPortalRecord +0x7c; src/sg/cLightingManager.h); the manager keeps them as raw pointers (mSkySamplesBegin / End) until
the sampler's resize (0x2e5a10, library) is ours. The record and light vectors are std::vector: clear() matches the
original's destroy range 0x2c9060 (each record's mOther, then mObject, released). cSkySample::Clear also zeroes the
three counts (the first test run caught it). Lane 261126w verified the special members against the original
(tests/sg_lighting_samples.cpp): cSkySample's default constructor 0x2cb050 (the six vectors from the zero vector
0x10d9424) and copy 0x2cae70 (both vectors at exact capacity, light refs AddRef'd through slot 1, lerps through
slot 2), and cPortalRecord's copy 0x2cacb0 (field by field, padding not copied, so the test masks it; its cPortalLight
by 0x2ca640, still the game's for cDiffusionManager). The portal objects' interface 0x8a561e23 and the scene objects' flag
0xfa1c39ed belong to classes not identified yet. The manager fields found: mSceneManager +0x28 (nTSSG::cSceneManager:
slot 9 removes a node, slot 17 the scene), mSunMapDirty +0x6a, mPortalScale +0x1d0, mBuiltLights +0x21c, the lerp
sets +0x228 / +0x22c / +0x230, mSunBlendScale.

## LG4b notes (lane 261109k)

LG4b notes (lane 261109k, 2026-11-09). Split: the three functions the portal sampler and LightWallShaded reached
(3.3 KB) are done; the four edge builders are LG4e. SampleRoomTiles and SampleWallPortals grow the sky samples with
std::vector::resize (library 0x2e5a10 is the toolchain's); the room set is std::set<short> and the wall set
SegmentSet, both on the service allocator. mTileToCeiling (+0x1cc) scales the light into vector 5, mSampleSaturation (+0x1d4) moves
the floor / wall colour towards the game's grey (0xffd994, data, 1.0 per component in the image). ORIGINAL-BUG: the room
pass adds 0.25 to the sample's tile count (+0x60) and truncates, so it never grows. WallCorners rounds the wall's
height span half up with the 1.5 * 2^23 trick, one less where that equals the span exactly; roofs come from the world
DB's slot 36 (0x20e0b2's object, still original) and sit 0.25 below the roof height. Room ids above the current sample
count reallocate the samples (not tested: the fixture's samples have capacity 4) and room -1 as the largest room
resizes them to none.

## LG4e notes (lane 261109n)

LG4e notes (lane 261109n, 2026-11-09). Split: the lot-edge blend and ShadePortals (4.4 KB) are done; 0x2e0480,
0x2d6c10 and 0x2e1c30 (7.7 KB, cLerpLightSet, Sprintf and random work) are LG4f. cPortalRecord +0xc is the portal's 2D
normal (AddPortalRecords weighs the sides by its x and y), +0x14 the shade ShadePortals leaves, +0x18 its segment
{x0, y0, level, x1, y1, level}; the manager's +0x1dc is mPortalReach, +0x1e0 / +0x1e4 the shades for aligned and
crossed normals. The curved pool's edge object (world DB slot 38, its slot 11 the ids and slot 10 an edge) has its
tile at +4 and direction at +0x10; the class is not identified. ORIGINAL-BUG (BlendLotEdges): an edge whose a or b
rectangle is missing or empty ends the whole pass, and rows of c or d past the columns read past them (the test keeps
them within). The blend rounds with the 49152.0 trick and clamps to [0, 255]; the texture is fetched only when the
index changes, carried from edge to edge.

## LG4f notes (lane 261109o)

LG4f notes (lane 261109o, 2026-11-09). The whole row is done (no split). 0x2d6c10 is PortalColors: one record's
direct and sky factors (the set's modifiers +0xf8, four floats each of six types: types 1 / 3 for records of sample 0,
else 0 / 2), colours and weights; mPortalSky (+0x45) adds the sky, mShadePortalColors (+0x1e8) scales by the shade,
the record's +0x3c byte scales the direct weight by +0x54. The set's +0x1b4 below 1 draws the colours towards the
ambient (EvaluateAmbientScaled). The lit object (+0x18, slot 24) answers a colour for the segment in its buffer or
elsewhere: the sample-0 branch reads the buffer, the other the returned pointer. 0x2e0480 (BuildPortalLights) makes each
sample's missing lerp set, adds an AddExisting (with a light) and an AddPoint per record named "LM_PortalDirect" to the
record's sample's set, with a jitter 1 -/+ +0x74 drawn per record before the sample bound check, and appends two
cPortalLight copies (+0x60 of the record, 0x6c bytes) unless within 32 ulps of the zero vector 0x10d9424. 0x2e1c30
(ApplyPortalLights) recomputes the colours inline (same maths, some operand orders differ; debug colours by sample
with +0x47 or the set's bit 11) and sets them on the nodes directly: attributes one / colour / value
(0xe9d24d51 / 0x29de3049 / 0x49e37821) through cScalarEvent / cVectorEvent, the diffusion extension's source, and the
other node's standard light. The original leaves 0x2e0480's two weights and 0x2e1c30's scalar events unset before
their first write (ours zero them; the tests don't log those inputs). For LG4d: 0x2e0480 and 0x2e1c30 are ours now,
call them (BuildPortalLights takes the std::vector<cPortalLight> by pointer).

## LG4d notes (lane 261109p)

LG4d notes (lane 261109p, 2026-11-09). Split: the three builders (4.2 KB) are done; 0x2d2a70, 0x2d50f0, 0x2d5430 and the
two Rebuilds (10.3 KB) are LG4g, which calls our three builders. What each builder does is in src/sg/cLightingManager.h
(new fields: mSunMode +0x40, mFlatSunFraction +0x58, mSunHMLight +0x5e, mSunLightValue +0x60, mUnidentified64 +0x64, the
render groups mOtherGroup / mShadeGroup / mEnvironmentGroup +0x518-0x520; cLightSet's flat scales +0x1a8-0x1b0).
0xb3f770 (tentatively BuildLightSetNodes, 117 B over 0xb3f7f0) rebuilds mBuiltLights from the set and gives each light's
kind; 0x2cfd60 calls it with the original. The byte 0xffde34 (g_NoFlatLights, tentative) turns 0x2e1560's lights off.
BuildRenderGroupLights 0x3c2120 gets mUnidentified64 as a fifth argument it never reads. The builders' tests stand in the
lerp-set calls, the light constructors, Sprintf, CreateConfigLight, 0xb3f770 and 0xae78f0 on both sides.

## LG4g notes (lane 261109r)

LG4g notes (lane 261109r, 2026-11-09). Split: the rooms' portals (4 functions, 4.8 KB, plus the 17-byte sample key) are done; 0x2d2a70 and the two
Rebuilds (5.9 KB) are LG4h. BuildRoomPortals 0x2d50f0 walks the walls whose rooms both have room value 100 (manager
slot 36, compared as 16 bits), takes the wall side's object (0x7e37b0) and asks its slot 9 for the portal
(0xfa1c39ed / 0xfa1c39f7), then calls AddRoomPortal for each side order. AddRoomPortal 0x2d5430 walks the portal's
light-reference nodes (class 0x253d2018), places each on the portal's edge, finds its level from the ground heights
(climbing and descending levels), picks the facing room (0x7f2340) and its sky sample by the 2D dot product (0x19d250),
and makes a 0xcc-byte cPortalRecord (0x2cada0, with its 0x6c-byte cPortalLight at +0x60, 0x3c37b0) in that sample;
a node that makes no record gets layer tag 0x3ffffffe. Two ORIGINAL-BUGs kept (in the source): the light is named
without a null test when allocation fails, and a *sample* room of 0x8000 and up becomes a negative sample index. The
facing picks two different rooms: the sample room (the index) and the tag room (the record's mSample, the node's layer
tag, the spill's tag through the key). Only the sample room hits the bug; the tag room can be anything, and the test
draws tag rooms 0x7fff, 0x8000, 0x8001, 0xa5c3 and 0xffff (on the side the facing makes the tag, sample side 0..9).
The sample key 0x3a97d0 (now ours, nTSSG::SkySampleKey, verified over all 65536 low words) maps a non-negative int16 to
itself and a negative one to 0x8000; the lighting manager's other replaced callers (0x2cfd60, 0x2d0250, 0x2e0480)
still call the original and list it in original_calls. 0xaea7c0 (the filter constructor, 25 B) is built inline as an aggregate.

## LG4h notes (lane 261110a)

LG4h notes (lane 261110a, 2026-11-10). All three verified and hooked; Refresh 0x2d8370 calls our RebuildAll. What
each does is in src/sg/cLightingManager.h. The rest of the lighting manager's builders are done with this row; what
still calls these as originals is outside the manager (slot 9 0x2df430, 0x2d1300, LG3b's slot 7).
- BuildSunShadowTexture 0x2d2a70: one ORIGINAL-BUG kept (a sample rectangle's exclusive ends are clamped to the last
  cell, so the grid's last column and row are never raised). The rounding is the x87 bias trick (subtract 0.5, add
  1.5 * 2^23, take the low word) at both precisions; a sqrt taken through double and rounded to float equals the float
  sqrt (no mutant possible). The test draws texture pitches that are not whole words (kJunk 1, 2, 6).
- RebuildStep 0x2d3a50: the budget watch's Elapsed is compared unsigned, `>= 10` ends the round loop (readings
  0x80000000 and 0xffffffff kill a signed compare, 9 / 10 kill `>`); under 10 the phase runs. After a budget exit with
  rounds left the watch is read once more; when the 100th round has run mRebuildStep becomes 0. Phase 20 reads
  Switch88 && !mLightingChanged again after RebuildSunHeights (a hoisted read fails when a builder flips the switch).
- RebuildAll 0x2d4010: `lerp`'s low byte picks the refresh path and goes to BuildFlatOutdoorLights; the whole word goes
  to mRef24's slot 9. Stopwatches are mode 5 (total) and mode 4 (phases).
- 0xaeeea0 (1.1 KB) is cdecl (scene, flags); the Rebuilds pass the scene manager's slot 17 and 0xc or 0. Ours since
  lane 261111c: nGZSceneGraph::RebuildLightBounds (verified).

## LG5 notes (lane 261108i)

LG5 notes (lane 261108i, 2026-11-08). cSunHeightMap (src/sg/cSunHeightMap.{h,cpp}, tests/sg_sun_height_map.cpp, the
struct moved out of cLightingManager.h): 0x64 bytes, no vtable; three float vectors (mValues +0x00, mGround +0x0c,
mHeights +0x18), width/height +0x24/+0x28, cell +0x2c, scale 1/cell +0x30, fill +0x34, the flat flag +0x38, the changed
box mChanged[4] +0x3c, blend scale +0x4c (1), +0x50 (0.7), +0x54 (50), the sweep's per-row run vector +0x58. The grid
builders are __cdecl (map, db, n cells per tile[, sun dir]); the sweeps are thiscall with ret 4.
- Callees: the tile box and diamond iterators, CornerTile/CornerPosition, the catalog kinds, FenceRegionHeight,
  FenceHasNoSunHeight and the ground height (0x7e4680) are ours (world lanes). Four stay original (`original_calls`): 0x7e1d90
  (roof kind == 15, skipped), 0x7e17e0 (the diagonal roof kinds), 0x7df5a0 (orders a roof's corners by whether
  |dy| > |dx|; pure), 0x7e2050 (a wall is raised: both its ends have a corner tile with DB slot 71 set and a quadrant
  whose deck foundation, slot 58, is 4; through 0x7dddf0 / 0x7e2630). They are the order check: a small world-roof lane
  should take them before LG3b goes standalone.
- AddAwnings keeps its awning tiles in an allocator-service vector (ours uses `GZServiceAllocator`); its test needs
  `svcfx::AllocatorScope`, or the original's static service cache reaches atexit and corrupts the heap.
- AddWalls adds the elevation, the partition height and the 0.75 raise of a raised fence in that order at the thread's
  precision (it shows at 24 bits); every float it adds from memory came back in st0 from a call, so never a signalling NaN.
- ORIGINAL-BUG: SweepX with no rows (SweepY with no columns) and a positive shear runs its unsigned count away; ours skips.
- The ground height 0x7e4680 (lane RZ, WorldHeights.cpp) keeps a different NaN than the original's when two corners are
  NaN (a probe found 2 in 3000 points; backlog). BuildGround's test therefore has no NaN elevations.
- Fakes (worldfx): DB slots 49 floor visible, 52 floor or ground, 58 deck foundation, 59 awning, 62 elevation, 85/86 lot
  width/height, 87 tile size, 36 roofs, 39 partitions; roofs 28 ids (allocator-service vector), 25 record, 30 height,
  37 over a point, 22 underside (x87); partitions 55 count, 56 copy (24-byte wall), 50 catalog id, 84 height.
- 33 mutants killed; two equivalent in AddAwnings (CornerTile corners 3 and 2 take the same branch; floor and round
  agree on its whole-number corners).

## LG5b notes (lane 261108l)

LG5b notes (lane 261108l, 2026-11-08). cLerpLightSet (src/sg/cLerpLightSet.{h,cpp}, tests/sg_lerp_light_set.cpp): a
cRZRefCount of 0x1c bytes (layer tag +0x08 = 0, light flag +0x0c = 2, std::vector<Entry> +0x10); our constructor stores
our compiled vtable (5 slots, rz::cRZRefCount's 1-4), the game's 0xdbea94 has cRZRefCount's (0xda2fa8) 1-4. Entry is
0x38 bytes (kind, render-group bits, node / standard light / texture light counted, three fade flags, target colour,
direction, value, active, reusable). The lighting manager's builders call ClearActive, the creators, then FadeOutUnused;
Evaluate (from 0x2dfc80) steps each active entry and drops the dark ones.
- Names: db had 0x3c1030 as the constructor (it is the destructor) and 0x3c2120 under cLightingManager (it is a
  __cdecl over a light set and a cLerpLightSet; its status entry moved to db/status/cLerpLightSet.jsonl). Both renamed.
- cLightSet: BuildRenderGroupLights reads seven directional records from mLights (+0x24, 0x2c each; the header's array
  names four) and the environment colour mEnvironment; ours reaches them by offset. Its "objects" mask starts with bit 0
  set; indoor sets (any of bits 4-6) light the Sims with lights 4-6 and the objects with 0-3. The render-group bits go
  through `bts`, so a bit of 32 or more wraps (mod 32). The bitset check 0x232e30 is library code and unreachable.
- Entry's default constructor leaves the group and the value; AddLight / AddDirectional never set the value, so a new
  entry's value is what the stack held (the test compares it only where the creator sets it). The vector grows by copying
  (Entry has no move), and Evaluate moves entries down by the inlined assignment (per reference: the new one counted
  before the old one is let go): ours has the same counting order.
- Entry::Evaluate tests `t > 0.95` in double (0.95f is below it, so t = 0.95f still steps; no float lies between 0.95f
  and 0.95, so `t > 0.95f` is the same test, an equivalent mutant); its direction step and
  length are SSE (sqrtsd), so nothing depends on the x87 precision; the falloff comes back in st0 and is stored as is.
- ORIGINAL-BUG (both reproduced): every creator uses the node the director made without a null test (the test after
  AddLight's and AddDirectional's switch only catches a kind they don't make), and FindPoint and a kExisting entry's step
  use the entry's node untested; LerpLightEvents doesn't clear the value's event, so a node without attribute 49e37821
  steps from stack garbage. The test's nodes always answer that attribute, entries always have nodes, and only the
  standard lights' class objects fail.
- Still original (`original_calls`): the service getter 0x20defb (slots 48 / 49: the shade lights' source), the
  light-node registry getter 0x20df51 (slot 7 adds, slot 9 removes), the node's name and direction setters 0xae78f0 /
  0xaeee30, and the nTSSG light constructors 0x3c7d30 (cAmbientFromLightMapLight), 0x3c80b0 (cShadeLight), 0x3c8120
  (cTerrainShadeLight), 0x3c7fd0 and 0x3c7e80 (the directional shadow lights), 0x3c7de0 (cHalfspacePointLight): those
  are the next file's (LG7a, lane 261108n, made them ours: the creators now call our constructors). Library code (no entries): the
  vector instances 0x3c08b0, 0x3c08e0, 0x3c0ab0, 0x3c0c80, 0x3c0cf0, 0x3c0f30, 0x3c3700, operator new / delete, 0x232e30.
- Mutants: 38, 37 killed, 1 equivalent (the 0.95 threshold as a float compare). The 1e-6 length cut in Entry::Evaluate
  survived the first run: the drawn directions never lerped near zero, so the test now takes a third of its single-entry
  cases there (the node unturned, the entry's direction where the step lands 1e-7 to 3e-4 from the origin).

## LG7a notes (lane 261108n)

LG7a notes (lane 261108n, 2026-11-08). The nTSSG lights (src/sg/nTSSGLights.{h,cpp}, tests/sg_nTSSG_lights.cpp,
db/status/nTSSGLights.jsonl, hooks in src/hook/tables/nTSSGLights.cpp): four on lane VW's standard lights (ambient,
directional x2, point) and two on the shade level cLightT<cILight, 4000> (lane TL's cShadeLightLevel). Each keeps its
base's faces and puts its fields after the base's, then the vtordisp and the virtual base; MSVC gives that layout from
the declarations (static_asserts in the .cpp).
- The switch: the six constructors are hooked to our compiler's own (C names by /alternatename, as cStandardLight.cpp),
  and cLerpLightSet's creators call ours directly. The 139 other bodies (destructors, deleting destructors, own slots,
  the class-specific vtordisp thunks, the shade level's destructor 0x3c81c0 and its four level-only bodies) are in
  effect through callers (callers.py clean; 0x3c81c0 handles the destructor <-> deleting destructor cycle and the unwind
  funclet 0xd36de0 of the terrain constructor 0x3c8120, named only by its unwind map at 0xf6a0f0).
- The level cLightT<cILight, 4000> (vtables 0xdbf530 / 0xdbf568 / 0xdbf610 / 0xdbf630) is abstract (Clone and
  GetLightType are _purecall); its own bodies (deleting 0x3c8240 / 0x3c8202, the thunks 0x3c9af6 / 0x3c9d73) run only
  while its constructor or destructor runs on a shade light. The test reaches them by AsLevel: the four vtable words
  and the vtordisp set as they are then (the level's thunks subtract 0x1c after the vtordisp: its virtual base sits at
  +0x50; the shade's subtract 0x2c, vbase +0x60; the terrain's 0x20, vbase +0x54). Setting only the vtordisp is not
  enough: the body's own virtual calls then go through the derived thunks with the changed word.
- GetParams' second argument (cIStandardLight slot 50, `unused` in our header) is the cShaderApplyItem being lit: the
  light-map ambient and the height-map shadow read its draw record (+0x2c: object +0, render groups +4, box +0x44) and
  its bones (+0xc source, +0x14 set). Unknown receivers (called raw, named in the source): the record object's slots 54
  (placement) and 48 (a one-word query, 0x17), the bone source's slot 5.
- TileUnder 0x3c9bd0 is a cdecl helper (the tile under a point, its level from the world's elevations), here because
  only the ambient light calls it; it uses the inlined 1.5 * 2^23 floor.
- ORIGINAL-BUG (reproduced): both shade lights' Clone ignore iid and out, so the clone leaks at count 0 and *out keeps
  what it held. cHeightMapShadowLight's second constructor argument (+0x6c) is read by no body.
- Lane VW's cStandardLightBase copy 0xa47eb0 now rests on three of these constructor hooks too (traps.py --sync rewrote
  its trap). Stale for follow-up: cPointLight.h's switch note (cHalfspacePointLight now derives from our cPointLight, so
  the game's point-light constructor 0xa46060 and slot bodies may be in effect through callers now), and VW's kept
  standard-light bodies (0xa48ce0, 0xa4a610, 0xa4ad50, 0x3a59c0, 0xa47440, 0xa4a170) for the same reason.
- Mutants: 21 on src/sg/nTSSGLights.cpp, 20 killed, 1 equivalent (the shade clone's mode passed to CopyTo: 0x3a57a0 ignores it). The shade lights' Clones leak their clone, so the test stands in for operator new on both sides during those calls (CloneCatch) and compares the caught clone's words.

## LG7b notes (lane 261108v)

LG7b notes (lane 261108v, 2026-11-08). cLightSettings (src/sg/cLightSettings.{h,cpp}, tests/sg_light_settings.cpp,
db/status/cLightSettings.jsonl, hook in src/hook/tables/cLightSettings.cpp) holds the lighting script's settings:
per settings key ("name:tag" or the tag alone, compared with _stricmp) a vector of 0x28-byte attribute records, one map
for the standard-light attributes and one for the diffusion ones; Apply walks a node tree and sets them on each light
node whose tag has settings (the standard light's setters 41-48, the diffusion extension's defaults 11-20).
- The switch: the constructor is hooked (its only caller is cLightingParserState's 0x2da270, LG7f); the other 14
  bodies are in effect through callers (callers.py clean). SetName 0x3c7ca0 is a folded shared_vf (with
  cTSTreeConstant's): verified without a hook. Init / Shutdown are the shared return-true 0x144910 (no entries).
- The diffusion face is src/sg/cIDiffusionLightExtension.h (iid 0x8a561e23, class 0xaa561e2e, 31 slots, virtual
  cIExtension): Apply finds it with FindExtension (slot 24) or makes it through the COM director (GetClassObject) and
  adds it (slot 22), releasing a face a missed FindExtension still wrote. LG7e implements it.
- ORIGINAL-BUG (reproduced): no null check on a director-made face before the diffusion setters (0x3c73d0).
- The original's lookups keep a thread-safe static empty vector (0x10da42c) whose first build calls the image's
  atexit: the test stands 0x824cbe in with a no-op (the harness has no CRT exit table).
- Mutants: 31 on src/sg/cLightSettings.cpp, all killed (build/lg7b_mutants.json in the lane).

## LG7c notes (lane 261109b)

LG7c notes (lane 261109b, 2026-11-09). cLightRigManager (src/sg/cLightRigManager.{h,cpp}, tests/sg_light_rig_manager.cpp,
db/status/cLightRigManager.jsonl, hooks in src/hook/tables/cLightRigManager.cpp): the named light rigs (LightRig, 0x80
bytes: root node, named nodes, resource name, root tag, auto-rig name, animations by key, three flags) that the rig file's
commands fill through the manager's parser state, and Load 0x2c3340, which makes a rig's root (class 0x65246462), hangs
the resource's tagged node under it (shape refs stripped), looks the "_anim" resources up, and gives a rig whose node is
missing a default light (unless it is an auto rig).
- The switch: the factory 0x2c2af0 (the constructor 0x2c1ab0's only caller) and the record constructor
  0x2c19b0 are hooked; the other 22 are in effect through callers (trap Hooks.nTSSG_cLightRigManager_Create=1). The
  record constructor is hooked because the unreplaced rig file parser 0x2c21a0 (cLightRigCommand slot 9) inserts records
  into our map itself, with the image's operator new; ours is reached by its /alternatename name.
- No entries: slot 8 0x2c23b0 (a 5-byte jump to Load), the parser state's destructor 0x2c1cb0 (its own class, vtable
  0xdb5880), and the row's 0x2c1590 / 0x2c14f0 / 0x2c1540 (library map instances). AddRef 0x148fb0 and Release
  shared_vf_2c4080 (with cRenderTargetTexture) are shared bodies: overridden in ours, not hooked.
- Still original, called through OriginalFunction: the parser state's constructor 0x2c1800 (until LG7g, below), the scene extension finder 0xae1ed0, the resource and animation finders 0x20defb /
  0x20deb5, the tag finder 0xae7820 and the named-node finder 0xae7490.
- ORIGINAL-BUGs reproduced (each checked in the disassembly): Init and Shutdown call the parser without a null check; the
  scene extension and a tagged node's shape-ref face are used unchecked; a name with no rig reads the map head node's
  value (FindOrHead); mAutoRig is read uninitialised for a rig Load made (the record constructor sets only mLoaded). The
  test keeps clear of the crashing ones and never compares the uninitialised flag.
- The test stands in the COM director, operator new / delete / free, atexit 0x824cbe and the original finders on both
  sides, and runs ParserRun as the rig file's commands would (0-3 records per run, names with case variants, an empty
  one and one past the small-string buffer).
- Mutants: 82 on src/sg/cLightRigManager.cpp and .h, all killed (build/lrm_mutants.json in the lane).
- Since LG7g (lane 261109d) the parser state's constructor, destructor and AddRig are ours: Init 0x2c2d30 calls our
  Construct (its original_calls are empty), and the records AddRig makes come from our map's own insert. The record
  constructor 0x2c19b0 stays hooked (nothing original reaches it now, so the hook is harmless).

## LG7g notes (lane 261109d)

LG7g notes (lane 261109d, 2026-11-09). nTSSG::cLightRigAndCameraParserState (src/sg/cLightRigAndCameraParserState.{h,cpp},
tests/sg_light_rig_parser.cpp, db/status/cLightRigAndCameraParserState.jsonl, hooks in
src/hook/tables/cLightRigAndCameraParserState.cpp): the cBaseParser subclass (0x248 bytes) that the manager's Init
makes for the rig file, holding the open rig's name, resource, root tag, auto-rig flag and name and its animations, and
the five commands that fill them.
- Shape: the cTSEffectsParser pattern. Our own vtable, unknown and parser face vtables and vbtables; the face thunks'
  bodies are hooked to cBaseParser's adapters (LightRigShiftedThunk for the 14-byte `sub ecx,[ecx-4]; sub ecx,0x88`
  thunks, cp::VtordispThunk for the two 8-byte own thunks, Initialise 0x2c2b56 and ResetBlocks 0x2c3b8e). Two face
  slots land on folded bodies (11: the no-op 0x140fe0, 45: the getter 0x9d6630): their thunks are hooked, the bodies not.
- The commands are anonymous-namespace classes in the image (`.?AUcLightRigCommand@?A0x5a038c03@@` and so on); ours keep
  the game's vtables (registered by Initialise with GameAddress) and hook the Execute / EndBlock / GetName bodies.
- The state's (and LightRig's) animation map is case-insensitive: its less compares with `_stricmp`
  (nTSSG::AnimationKeyLess in cLightRigManager.h), so `anim Key x` then `anim key y` overwrites. LG7c's map had
  std::less; the tests did not notice because their keys never differed only by case. 0x2c15f0 is that map's
  try_emplace (the key moved into the new node), 0x2c1310 its structural copy (AddRig's assignment): STL instances with
  the custom comparator, not matched by tools/libmatch.py's probes, so they have no status entries (library code).
- AddRig 0x2c21a0 is not a slot: cLightRigCommand::EndBlock 0x2c3b20 calls it when a name is open, and AddRig always
  returns true, so EndBlock's "failed to add" throw only fires when no name is open.
- Initialise ignores the base Initialise's result and registers the commands unchecked (`operator new` result tested,
  never null in practice).
- Mutants: 41 on the state's source and the key compare, all killed (local/lane/mutants.json in the lane).

## LG7e notes (lane 261109c)

LG7e notes (lane 261109c, 2026-11-09). nTSSG::cDiffusionLightExtension (src/sg/cDiffusionLightExtension.{h,cpp},
.size.cpp for the 31 face slots; tests/sg_diffusion_light_extension.cpp; db/status/cDiffusionLightExtension.jsonl) is
a cExtension with a virtual cIDiffusionLightExtension base (0xbc bytes, face at +0xb4): ten overrides with their flags,
ten defaults, the getters answering the override while its flag is set. The old flat hook-shaped functions are gone.
- The switch: the factory 0x2ea3b0 is hooked (registered by the cDllCOMDirector constructor 0x244e30; it is the
  constructor 0x2ea080's only caller); the other bodies are in effect through callers (trap
  Hooks.nTSSG_cDiffusionLightExtension_Create=1). The 15 slot bodies an earlier lane verified through hooks keep
  their status through the class now.
- Every face slot is a vtordisp thunk (`sub ecx, [ecx-4]`) into its body; the entries start at the thunks. Slots 16,
  17 (and its body 0x2ea790), 19, 20 and GetTypeName 0x2ea380 (with an anonymous cLightCommand's slot 5) are folded
  shared_vf bodies only this class defines: verified, no hook. No entries: slot 13 0x2b6a8a and slot 18 0x2748ea
  (shared_vf bodies other classes define), the vtordisp adjustor thunks 0x2ea58a and 0x2ea386 (VtordispThunks group).
- The 0xaea7c0-0xaeb3f0 range the LG7e and LG3b rows cited holds nRZSceneGraph::cBranchNodesIIDFilter /
  cBranchNodesMaskBitAndIIDFilter vf0/vf1 (0xaea800, 0xaea820, 0xaeacb0, 0xaeacd0) and std::codecvt_base 0xaea7a0:
  unrelated to this class.
- Read and Write are declared void as cExtension's are; arity.py calls their eax "weak" (a call's result left there).
- Mutants: 23 on the three sources, all killed (build/dle_mutants.json in the lane). Constant branches left out: the
  `info.mName` null checks in Read and Write (the type info always has a name).

## LG7d notes (lane 261109e)

LG7d notes (lane 261109e, 2026-11-09). cShadow (src/sg/cShadow.{h,cpp}, tests/sg_shadow.cpp, db/status/cShadow.jsonl,
hooks in src/hook/tables/cShadow.cpp): one object's shadow (0x150 bytes, cIShadow), made by the COM director's factory
0x355700 for an object, which the shadow manager (LG6, ours) hands a shadow index and texture in mode 2. Update 0x355d20
is the frame update: the mode chosen from the option bits and the object's owner kind, resources made, mode 2's shadow
placed from the manager's matrix (the root bone's relative transform matched over 32 float steps, the footprint of the
projection, the object's bounds), the camera followed in modes 1 / 4, the floor projector on only at the ground level.
- The switch: the factory is hooked; the constructor, destructors, slots and private helpers are in effect through it
  (trap Hooks.cShadow_Create=1). ClipPlanesMeet 0x3ad380 is reached only from ShadowFootprint (trap
  Hooks.ShadowFootprint=1). Hooked for original callers: ShadowFootprint 0x3aced0 and FindSubsetMaterial 0x3acd30
  (other original code calls them), ObjectVisible 0x355bd0 and UpdateLevel 0x357750 (row LG7d2's originals called them; both hooks since dropped, by
  LG7d2 and LG7d3).
- No entries: AddRef 0x148fb0, Release shared_vf_356910 and slot 14 0x140fe0 (shared bodies), and the getters at slots
  18-21 (0x355bc0, 0x1b7090, 0x148ba0, 0x147d00: shared or under 5 bytes); ours override them. Slot 17 0x355ce0 is a
  5-byte jump to slot 15: an entry, in effect through callers, not hooked.
- The getters return the raw byte (uint8_t), not a bool: SetEnabled stores its argument's low byte unnormalised, so
  slot 19 answers 2 after SetEnabled(2). The test found it.
- Singleton B's slot 28 (cell 0x10cc28c, as cTSSGSystemCinematicPlay's Call<28>) takes no argument. In ApplyMaterials
  the visible byte pushed just before the call is BindSubset's third argument, not slot 28's: a first draft passed it
  to slot 28, and only the original side's stack coming apart (eip 0xc) showed it, because ours matched the fake.
- Still original, through OriginalFunction: row LG7d2's CreateResources 0x354790, PlaceProjectors 0x357810,
  UpdateSettings 0x356e40 and ShadowFloorTest 0x3554b0; the getters 0x20defb / 0x20e0b2 / 0x211ce1, the subset binder
  0x3ad4a0 (BindSubsetMaterial, ours), the relative transform 0xaeb2c0, the terrain query 0x7e2cc0 and the quadrant test 0x7e0920 (a byte, widened
  by movzx). FitShadowCamera 0x3ad080 and FindRootBone 0x3ace40 are LG6d's (ours, called directly).
- Preconditions the test keeps (the original doesn't check): an object whenever ApplyMaterials reads its visibility; a
  null owner only where nothing after SelectMode reads it (materials not bound).
- The test stands in, on both sides, the getters, the binder, the transform, the terrain and quadrant queries, the
  animated-face and named-node finders FitShadowCamera reaches, LG7d2's four functions (CreateResources fills the
  resources, sometimes not) and operator new / delete / free; the life test runs 6000 cases of random table calls with
  world changes between them.
- Mutants: 72 on src/sg/cShadow.cpp and .h, all killed after one test fix (no one-letter material name was generated,
  so "HasMaterial > 1" survived until the names gained "s"); one more dropped as equivalent (QuadrantTest's byte masked).

## LG7d2 notes (lane 261109g)

LG7d2 notes (lane 261109g, 2026-11-09). UpdateSettings 0x356e40, PlaceProjectors 0x357810, FloorTest 0x3554b0 and its
helpers TileSpan 0x355770, SubsetWorldBounds 0x355990, SubsetBounds 0xae7f00, and PointInView 0x3ad430: all ours, in
effect through LG7d's members (trap Hooks.cShadow_Create=1); sg_shadow_life now runs them on both sides (only
CreateResources is still a stand-in), sg_shadow_floor calls the FloorTest group directly.
- ObjectVisible 0x355bd0's hook is gone (CreateResources doesn't call it; callers.py clean). UpdateLevel 0x357750 stays
  hooked for LG7d3's CreateResources. FitShadowCamera 0x3ad080 (cShadowManager's table) has no original caller left
  (UpdateSettings was the last), so its hook can go; ShadowBounds 0x3ad230's trap then needs `traps.py --sync --group
  cShadowManager` (already stale: its check now rests on cShadowManager_Create and cShadow_Create). FindRootBone
  0x3ace40 stays hooked (0x25f740 calls it).
- Still original: CreateResources 0x354790 (LG7d3), QuaternionAngles 0x1a77c0 (a quaternion's Euler angles through its
  matrix; PlaceProjectors takes [2], the yaw) and the quadrant test 0x7e0920.
- The viewer's slots PlaceProjectors reaches: 139 GetEntry(index) (the projection at +0x74), 140 GetView(out, index)
  (the rigid transform it returns may not be the out). The projector's slot 10 takes the rectangle, the view-projection
  and 0 (3 arguments, unlike slot 9's 5).
- NaN operand order bit ShadowFootprint and ClipPlanesMeet (LG7d's, verified with single NaNs): once PlaceProjectors ran,
  a NaN pair in the projection's offsets came out with the other payload. The original adds row 3 first in the x sum
  only, and ClipPlanesMeet's two outputs both keep -a[3]'s NaN (ours had let the compiler commute and fold the
  negations). Both now use convex::MulS / AddS / SubS / Negated; sg_shadow_footprint plants NaN pairs of different
  payloads, and the object boxes the fakes return sometimes carry a pair on one axis. The settings' NaNs carry their own
  payloads (often in W0 or H0, the only ones SettingsExtent passes on), so mode 1's centre + extent sums meet a box's
  NaN; at first that never happened (mode 1 is about 200 of 6000 cases).

## LG7d3 notes (lane 261109h)

LG7d3 notes (lane 261109h, 2026-11-09). CreateResources 0x354790, SwapLayerBitsDeep 0x354630, AddShadowMaterial
0x3546b0 and cObjectShadowFilter (Accept 0x356a70, the deleting destructor 0x354580 and its +4 thunk 0x3545a3, the last
only in our vtable): all ours, in effect through LG7d's members (trap Hooks.cShadow_Create=1). UpdateLevel 0x357750's
hook is gone (CreateResources was its last original caller; callers.py clean). cShadow is now wholly ours but for the
service getters and the original helpers listed in src/sg/cShadow.cpp's header comment (0x20defb, 0x20e0b2, 0x211ce1,
0xaeb2c0, 0x7e2cc0, 0x7e0920, 0x1a77c0), and the render target's constructor 0x3c9ed0 (the quad maker 0xaf16f0 is ours since lane 261111c).
- The filter: cIVisibilityQueryFilter at +0 (Accept slot 3), cRZUnknown at +4 (its QueryInterface / AddRef / Release
  shared bodies, no entries), mOwnerId (a uint16 at +0xc: the object's owner's slot 47, low half) and the group's bit
  at +0x10. Accept tests flag 5 and the layer state on the node it was given at every step of the parent walk, not on the
  parent reached (as the original; the same answer every time, so in effect a test of the node alone).
- SwapLayerBitsDeep's recursion passes (add, remove): the masks swap at every level (`// ORIGINAL-BUG:`, reproduced). The
  viewer gets the group's bit alone; its children lose the bit and gain every other.
- The test runs the real body on both sides now: the render target's constructor and the quad maker stand in (the
  target's texture index set by its slot 6, -1 one time in six); the director's creates, the render group registry
  (bits 0-37 and -1), the material manager and the viewer's filter slot 103 (Accept tried, the filter held and
  released) are fakes. The filter's Embed in the target stand-in is wrapped in difftest::NotCounted (the fakes' own
  vector growing counted as a heap difference). sg_shadow_helpers calls the swap, the material and the filter directly.
- Mutants: 24 on src/sg/cShadow.cpp and .h; 23 killed, and "Accept compares the whole word" survived the first run: the
  owner's slot 47 had a handler written but never registered, so every id was 0. Registered (0-2 under junk high halves)
  and the five Accept mutants rerun: all killed.

## LG6 notes (lane 261108q)

LG6 notes (lane 261108q, 2026-11-08). cLightMapManager (src/sg/cLightMapManager.{h,cpp}, tests/sg_light_map_manager.cpp,
db/status/cLightMapManager.jsonl): a COM director class (class id 0x896d0177, interface 0x696d015c) of 0x1a0 bytes,
faces cILightMapManager +0 (24 slots, vtable 0xdb5ba0), cIGZMessageTarget2 +4 (0xdb5c04), cRZUnknown +8 (0xdb5c18).
- Layout: the message ids std::set +0x14 ({0x4b3bc675}, the world-loaded message), started +0x38, the settings +0x39 to
  +0x74 (lightMapDebug, floor / wall texture and tile sizes, border tile size, inset, scales, incidence map scale and
  clamp), two image groups (+0x78 and +0xa8, four vectors of cIImageData each: [0] wall atlases, [1] floor images), the
  sets +0xd8 / +0xe0, the texture handles, the floor map (FloorKey {x, y, level} -> FloorTile {x, y, image, flags}), the
  free tiles, the wall map (WallKey of six words: two floats pairs and words 2 / 5 -> WallRegion {node, atlas, border,
  count}), the atlases (cGZRect packers, 0x28-byte nodes), the counted +0x18c LG6b keeps, the transition settings +0x194.
  The constructor leaves +0x1c, +0x184, +0x188, +0x19c and some padding unset (the test sets them alike after the
  factory).
- The wall map's equality takes each coordinate as equal within 32 units in the last place (the bits mapped to a
  monotonic integer), and its hash rounds each coordinate to a byte: keys that are equal hash alike only while the
  rounding agrees, so near-equal keys across a .5 boundary land in different buckets (the original's, reproduced).
- Floors: level 0 is the tile itself in floor image 0 (made on first use); upper levels take a tile from the free list
  (TakeFreeTile makes a new floor image when it is empty, and a second one when the list is still empty and only one
  floor image exists: the first image's tiles are level 0's), keyed by the users' flag bits;
  the tile goes back when the last user's bit is dropped. Walls: AcquireWall counts a held face, else sizes a region by
  the face's partition type (catalog kinds 2 / 3 or the tall kind: the face height 0x2c6f20 rounded up, 1 to 4 wall
  tiles; else the default), the border tiles for a 1-tile border face, first atlas with room or a new atlas.
- QueryInterface 0x2c7db0 is folded with cDiffusionManager's: verified through our vtables only, never hooked.
- The two maps' std code is library (no status entries; ours is std::unordered_map in our build). Library rows from
  tools/stlprobe/probe_lmm.cpp (three units, stlprobe.ps1): _Find_last 0x2c43b0 (floor) and 0x2c4430 (wall),
  _Forced_rehash 0x2c8b70 (floor, /O2 without /EH) and 0x2c8cd0 (wall: the functors defined in the unit but not inlined),
  and the wall map's clear 0x2c8ea0. No probe matches the emplaces called from insert: the floor map's 0x2c44c0 (452 B)
  and the wall map's 0x2c4690 (476 B). The closest units (/EHsc /O2 /GS-, the hashes, `_Find_last` and `_Forced_rehash`
  kept out of line; one member or all per unit) are the same size for the floor (452 B) and 451 B for the wall, but
  register allocation differs: the game keeps the key in ebx and stores the hash in the key's dead argument slot, ours
  keeps the key in esi with an extra local. No flag set, noexcept choice or out-of-line knob tried changed that (about 750
  units). 0x2c43b0 also has an older verified entry in db/status/StdHash.jsonl (StdHashTable::Find96, not this lane's).
- ORIGINAL-BUG (all reproduced, none reached by the test): ReleaseWall on an unknown face reads through null;
  FreeRegion's atlas bound is `<=`; DoMessage reads a world-loaded message's object without a null test; ReadSettings
  uses a failed message allocation; AcquireWall on a held face with no atlas leaves the new region allocated.
- In effect: the factory 0x2c73f0 is hooked; everything else through callers (callers.py clean, traps on
  Hooks.cLightMapManager_Create). Slots 7-11 and the builders are ours since LG6b (lane 261108t).
- The test stands in (CodePatch, both sides) for LG6b's routines, the face height, the border test 0x7f2340, the three
  settings readers and the two services; LG6b's lane replaces those stand-ins with real image / texture fakes that keep
  pixels. The texture manager cell 0x10f8f94 needs a fake: cTextureHandle's copy calls AddRefId even for id -1.
- Mutants: 72, all killed. The first run's four survivors were gaps in the stand-ins: the tall kind 0x17, the light scales only the constructor writes, and image groups 2 and 3. Each was fixed on both sides, and all 63 first-run mutants were rerun against the final test. Details are in db/status/cLightMapManager.jsonl's notes.

## LG6b notes (lane 261108t)

LG6b notes (lane 261108t, 2026-11-08). The rest of cLightMapManager, in the same files.
- What they do: Update (slot 7) steps a transition under the transition clock (cTSGameStateController vf5), blending
  the shown group (+0xa8) toward the lit one (+0x78) and uploading, or uploads the images the drawers dirtied (the sets
  +0xd8 floors, +0xe0 walls). SetColor (8) fills every image opaque at its scale, or with the debug colours (index + 1's
  three low bits) under lightMapDebug. SetTransition (9) starts a transition (a quarter of the steps at detail level 3,
  none at 4 and up) or uploads now. UpdateIncidence (10) remakes the incidence maps (the half-size groups [2] / [3])
  through the MMX kernel 0x2c6890 and its table 0x2c6950. Advance (11) blends by a step and uploads. The builders make
  an image pair, its incidence pair and textures (MakeFloorImage also the free tiles, MakeWallAtlas a cGZRect atlas);
  the drawers fill a floor tile (rows bottom up from the image's height) or a wall region (top down).
- Class complete: every function in 0x2c43b0-0x2c8ea0 is verified, library, compiler-made or folded. Library matched
  (db/library-matches.jsonl): 0x2c43b0, 0x2c4430, 0x2c4d90, 0x2c4e20, 0x2c8b70, 0x2c8cd0, 0x2c8e30, 0x2c8ea0. Library, no probe
  match, noted (no status): the two maps' emplaces 0x2c44c0 / 0x2c4690 (261108q), std::set<int>'s insert 0x2c4870 (the
  dirty sets; called across subsystems), and outside the range vector<cTextureHandle>::_Emplace_reallocate 0x245cf0 and
  vector<cTextureAtlas>::_Emplace_reallocate 0x14ad00 (named tentatively in Ghidra). 0x2c50c0 (53 B) is the
  compiler's EH vector destructor wrapper over 0x14c060 (`eh vector destructor iterator`, 12-byte elements, 4 of them:
  the four image vectors of a group): compiler-made, and tools/xrefs.py finds no reference to it (an unwind
  table's at most; the constructor it would unwind is ours), so no entry. 0x14c410 (a folded destructor, ~cImposterSliceEntry's shape) is
  cTextureAtlas / cLotImposterManager's, not this class's. The shared_vf thunks 0x2c7ded, 0x2c7df5, 0x2c7e80,
  0x2c7e88, 0x2c7e90 have no entries (folded).
- ORIGINAL-BUG (reproduced): Shutdown clears the images but keeps the atlases and floor tiles (only Stop clears them), so
  a face met before and drawn again after a Shutdown reads past the image vectors (the drawers don't check); the test
  leaves the acquires out after a Shutdown until the next Stop. UpdateIncidence ends the wall pass at the first pair of
  the wrong size and leaks the table (the floors' pass goes on). DrawFloorTile fills at the walls' scale. A failed image
  creation in Blend is pushed as null. Not reproduced: the kernel loops about 2^30 times for a width or height of 0
  (ours writes nothing). The kernel reads mm7 without setting it (the x87 register 7's mantissa); ours takes 0 and the
  test clears it first.
- A floor image shorter than its tiles makes DrawFloorTile write before the image (the rows count down from the
  height); the game's images are always the texture's size, and the test makes images only a row taller.
- Big vectors: storage of 4096 bytes or more is carved 32-aligned from a larger block on both sides at a heap-dependent
  offset, so the test notes those vectors block-relative.
- In effect through callers (traps Hooks.cLightMapManager_Create; ClassId's only caller is the nTSSG COM director
  0x244e30, ours: Hooks.COMDirectors_TSSG_Construct).
- Mutants: 71 (build/lg6b_mutants.json, lg6b_mutants2.json). First run 68: 61 killed, 2 equivalent (MakeFloorImage's
  reserve row `y <= height` to `<`: the next test skips that tile whatever `free` holds; MakeIncidenceTable's `+ 0xb`
  to `+ 0xf`: the same address for any 8-aligned block), 5 test gaps fixed on both sides: the walls' debug colours and a
  scale of 0 in slot 10 (lightMapDebug and the incidence scale now set alike), the floor incidence height test (images
  sometimes a row taller), Blend's growth loop (never runs in the manager, whose two groups grow together: the new
  SG_LightMapManagerBlendGroups) and the kernel's saturation of its second sum (wide weights). Those 5 and 3 new ones
  (ClassId, the growth loop dropped, the blend count) killed; all 68 rerun against the final test.

## LG6c notes (lane 261108u)

LG6c notes (lane 261108u, 2026-11-08). cShadowManager (src/sg/cShadowManager.{h,cpp}, tests/sg_shadow_manager.cpp
(lane IR's small slots) and tests/sg_shadow_manager_life.cpp (the life test), db/status/cShadowManager.jsonl): a COM
director class (class 0x0bf9c04f, interface 0xcbf9c006) of 0xd4 bytes, faces cIShadowManager +0 (18 slots, vtable
0xdb68ac) and cIGZMessageTarget2 +4 (0xdb68f8); cTSSGSystem keeps it at +0xa8. The layout is in the header.
- The row's labels were off: 0x2e7ba0 is the factory (hooked, the only constructor call), 0x2e63a0 the constructor,
  0x2e6c70 the destructor, 0x2e6e10 the deleting destructor. Everything but the factory is in effect through it
  (traps on Hooks.cShadowManager_Create). The +4 face's QueryInterface / Release adjustor thunks (0x2e89ed, 0x2e8a25,
  8 bytes) are verified through our vtable and never hooked; +4 slot 1 is shared_vf_1f4daf, slot 12 shared_vf_1758b0.
- 0x2e8a00 (ResetResources, 16 bytes: ReleaseResources then CreateResources) has a family_likely ConcRT match in the
  library list; it is the class's, not library code.
- Library (no entries; ours is std::vector / deque / set / unordered_map): 0x2e5aa0, 0x2e5ad0, 0x2e5bd0, 0x2e5d90,
  0x2e5f20, 0x2e5f90, 0x2e60d0, 0x2e6140, 0x2e6aa0, 0x2e6ac0, 0x2e6af0, 0x2e6b30, 0x2e6be0, 0x2e9c30, 0x2e9d10,
  0x2e9eb0, and the shared tree / list bodies 0x1d5c20, 0x1d8450, 0x1d91e0, 0x1d99b0. AddRef is the library-matched
  0x15e520. The EH funclets' owners (tools/ehinfo.py): 0xd2b1de AcquireShadow, 0xd2af07 the constructor, 0xd2ae43 /
  0xd2ae63 / 0xd2ae83 the library bodies 0x2e5d90 / 0x2e60d0 (and 0x2e5f20) / 0x2e5f90. cShadowEntry's destructor
  0x2e6db0 is reached from those and from library 0x2e6ac0 / 0x2e6be0 (callers_handled).
- Queueing: Queue pushes a used entry once (the flag +0x28); QueueAll (the camera moved more than 1e-6 squared, a
  requeue message) pushes every used entry without reading or setting the flag; Unqueue (ReleaseShadow) clears it.
  DrainQueue pops up to four per Update and hands each to 0x2e9920, which never writes +0x28 either (confirmed by
  LG6d), so a drawn entry stays flagged and Queue ignores it until QueueAll or its release.
- AcquireShadow sizes the texture by the node's bounds (0x3ad230): refused when any axis is inverted or the largest
  extent is under 0.15; under 0.5 a quarter, under 1.5 a half, over 3 double, capped at baseShadowResolution. A NaN
  extent passes every test and keeps the resolution (the comparisons are written in the original's direction). In the
  render-target mode (+0xd0) the renderer (+0x50) makes the target and a negative first key refuses it.
- DoMessage: two requeue messages, a wall's or a fence's segment (segment words +3 or +5), a level's lot rectangles
  (16-byte rectangles in a block vector freed through 0x195720), a changed segment (kept in the set +0x10 for Update's
  SegmentChanged / Invalidate: the segment's two tile quadrants, normal and reversed, each object told through its
  shadow user's slot 15).
- ORIGINAL-BUG (reproduced, not reached by the test): Update uses the settings service without a null test; DoMessage
  uses the message's standard face, its object and the object's segment face unchecked.
- Test pitfalls: the class is final, so `this->QueryInterface` / `Release` inside it devirtualise to direct calls; the
  original goes through the vtable (slots 1 and 17), so ours calls through explicit vtable indexing where the original
  does. The shadow vector's (0x98-byte elements) blocks normalise differently on the two sides (large-block alignment),
  so its three pointers are left out of the word comparison; the elements are compared by content.
  The original's statics 0x10d9448 (pass-1 fill) and 0xffdfcc (shadow fill) are our own constants.
- Test: sg_shadow_manager_life (random lives on each side, the factory or the constructor, then calls through both
  vtables; the services stood in on both sides, the drawing on real fakes since LG6d; details in the test's header). Lane IR's
  sg_shadow_manager.cpp keeps the small slots; its deleting-destructor test (destructor stood in) gave way to the life
  test's real deletes.
- Mutants: 48, 47 killed. The survivor (Queue without its queued-flag test) is equivalent: Queue's only caller,
  AcquireShadow, has just stored a fresh entry. The deleting destructor and the thunks are the compiler's (no
  mutants); the heap counts and the call trace cover them.

## LG6d notes (lane 261109a)

LG6d notes (lane 261109a, 2026-11-09). cShadowManager's drawing, same files and status group as LG6c.
- MakeStaticShadow (slot 10): the node is taken from its parent (kept counted) and put under the +0xc4 transform node,
  unturned (lifted by the snow setting), the viewer +0xbc turned by ShadowDirection; when FitShadowCamera fits, a light
  (0xe4 bytes, constructed by 0x3a40d0: vbptr +0x1c, cILight face +0x2c) goes into a new light holder (class
  0x253d2018), an image is made at the resolution and added to the texture service as `shadowLight_%x` (the light's
  address), RenderStatic draws into it and the light gets the texture (slot 14) and the matrix (slot 13); the holder is
  the handle out. Then the node goes back to its old parent.
- DrawShadow 0x2e9920: the entry's node found by name through 0x20defb's object (slot 23), PrepareNode, put under
  +0xc4 turned to the owner's facing (FacingPointerToNotch, NotchQuaternion), the viewer turned to the light direction;
  when the camera fits, RenderTarget (first key >= 0) or RenderStatic into the entry's matrix, the entry's box the root
  bone's transform relative to the node (0xaeb2c0) or the identity, the matrix stamp bumped. It never clears +0x28.
- PrepareNode 0x2e7020 binds material GUOBOff to five shadow subsets (0x3ad4a0), then walks every shape node below
  (filter mask 0xf, cIShapeRefNode), each shape's part lods, each part's extensions: a cIDataListExtension named
  tsNoShadow (case-insensitive) lists int items; each non-zero one binds GUOBOff to the item's name on the shape, on a
  clone swapped in first when the shape has more than one referrer (signed count).
- FitShadowCamera 0x3ad080: ShadowBounds 0x3ad230 (each flagged, not-everywhere shape node's box, its floor clamped at
  0, taken into the viewer's frame; children recursed unless the mask says skip) then an orthographic box with 0.5 to
  spare, y the depth, and the pixel aspect; refused for an inverted box or a squared extent under 1e-4.
  FindRootBone 0x3ace40: the animated face's bones 0x6c918d88 / 0xe6e97a71, else nodes root_rot / root_trans, then
  chairdining_rot / chairdining_trans.
- ORIGINAL-BUG (reproduced): with no ready texture MakeStaticShadow hands the light an unwritten matrix (the test notes
  the matrix only when the brush drew); MakeStaticShadow's failed-image path skips the restore (the node stays under
  +0xc4); a parent gone between two asks, an item a data list does not hand out and a failed clone are used unchecked.
- Still original: 0x3ca190 / 0x3ca030 (the blur brush's draws), 0xae1ed0, 0xae7490, 0xaeb2c0, 0x3a40d0,
  0x20dfb5, 0x20defb. Next to them: cShadow (0x355d20) and ShadowUpdateSettings 0x356e40 also call the two hooked
  helpers.
- Test: sg_shadow_manager_life (slot 10 and Update's draws on real fakes) and sg_shadow_draw_helpers (the five helpers
  called directly; 400 seeds). The box generator holds sizes either side of the 1e-4 threshold.
- Mutants: 34, 33 killed (each function at least one), the survivor equivalent (DrawShadow without its mRefC0 test:
  mRefBC and mRefC0 are set and dropped together). "Key 0 drawn static" first survived: the life test drew no key-0
  entry, so it now runs 2400 seeds, render-target mode in half the lives and key 0 weighted.

## Part 1 status (lane 261209f)
The five `OriginalFunction` leaves the cLightingManager files called are replaced and every call site switched:
`cRZStopwatch::IsRunning` (0x1c95cf), `GetCachedSimulator` (0x20df9a), `GetCachedPaintingService` (0x20e006, with
`AcquirePaintingServiceRef` 0x20dd25), `worldstructure::RoomBehindWall` (0x7f2340) and `worldstructure::WallSideObject`
(0x7e37b0). `WallSideObject` still calls the open `0x7e3b30` (800 B: the object of a wall segment by kind) through
`OriginalFunction`; it is the next dependency. The `original` column is 0 on all lighting files.
The class itself is still hook-shaped: `shape.py --no-cache` on the nine lighting files shows slot 178, placeholder
80/123, vtstore 11, gameaddr 34, offset 2, ptrword 2, freefn 2. Converting it (real polymorphic cLightingManager with the
0xdb5e90 46-slot and 0xdb5f4c 4-slot faces, named members, `REGISTER_VT_PAIRS` in the 8 tests that build it by hand,
~88 referencing files) is a lane of its own; do it with `sites.py`, `twophase.py`, `slotaudit.py` (currently 0
unaccounted) and the nested helpers first.

## Phase 1 class (lane 261209i)
`nTSSG::cLightingManager` is a real polymorphic class: table 0xdb5e90 (46 slots) at +0 and the cIGZMessageTarget2 face
0xdb5f4c at +4, both ours on our side (`tests/vt_pairs.cpp`). The constructor and destructor are hooked as
`PlacementNew` / `Destroy`; the 44 slot adapters are gone (`"in_effect": "callers"`, trapped on the constructor hook).
`cLightingManager.h`, `cLightingManagerDetail.h` and the Create, Messages, Build and Life files are 0 in every strict
`shape.py` column. The other lighting files used the hook-shaped helpers of `cLightingManagerRaw.h` (raw slot calls and offsets); lane
261209j cleaned them and deleted that header (below).
`cBuiltRef`'s assignment was never used and is deleted.
The eleven switches (0xffde30..0xffdebc, `LightingOption` rows {AnyBoolean, settings key}) are one owned static,
`ts2_rva_ffde30`, read and written only through `LightingSwitch` / `LightingSwitchOn` (cLightingManager.h); the
static initialisers 174-184 (src/app/StaticInitAny.cpp) build their values in it, and the image-free definition
(standalone/owned_statics.cpp) holds the image's keys and start values. A set's ambient map key is the image's instance
word (`cLightSet::mAmbientInstance`, `LoadAmbientMapImage`'s second argument), not a pointer.
Narrowings: the destructor test compares the set of releases and frees, not their order; the messages test compares the
neighbourhood set names 0xdae884 / 0xdae894 by text (each side passes its own image's literal; their readers compare
text).

## Phase 1 cleanup (lane 261209j)
Every `src/sg/cLightingManager*` file and `cDiffusionManagerPortals.cpp` is 0 in every strict `shape.py` column;
`cLightingManagerRaw.h` is deleted. Receivers are typed interfaces (`SGLightingReceivers.h` holds the padded ones for
slots not yet in `db/methods`: cTSSGSystem slot 39 `GetTerrain` is now recorded, the terrain's slot 22 vertex normal and
the game state controller's slots 9/10 lot info still live there). Tables the code only reads are C++ literals (the
vector/direction tables at 0xffd900.., 0x10d93a8's negated triples as a computed table); 0x10d9424, 0xffd918, 0xffd994
and the jitter `cRZRandom` 0x10d93f0 are owned statics behind named accessors.
**Open, not finished:** 0 strict shape dirt, but `AsStates` (`cLightingManagerDetail.h`: the light sets viewed as
`LightingState`, a vector-punning view; the fix is one type for both) remains, and `new cLerpLightSet` waits for the
tests to stop standing the constructor in; both carry `TODO(261209j)`. The three layout-identical portal-light records
are converted by copy (`LightsAs` in `cDiffusionManager.cpp`) and positions handed to the partitions are built with
`WorldPointOf` (`SGLightingReceivers.h`) rather than reinterpreted.
Behaviour kept from the original that a reader would not guess: the shadow texture's image is released whenever the
query wrote one, even if it answered false; the portal lights ask the node for its light a second time and the light for
its standard face before `AddExisting` (which ignores the face; we pass 0); `Update` reads the scene manager before
asking for the light settings. Test narrowings are in `notes/feedback/261209j.md`.

## The lighting script's commands (lane 261209o)

The commands of the lighting parser (lightingState and its sixteen children, timeOfDay, lightAttribOverride, lightAttributes and its attribute child) are real classes on gzcmd::cCommandT / cBlockCommandT (vtables 0xe8492c, 0xe849c8, 0xdb6768, 0xdb67d4). `cTSLightingParserState::Initialise` and `nTSSG::cLightingParserState::Initialise` build them with `new` and `RegisterCommand`; the hook rows of the four classes are gone (their status rows are `in_effect: callers`). The children's slots-4/5/6 adapters (cLightingStateCommand's sixteen children) are still hooked pending their own conversion.
