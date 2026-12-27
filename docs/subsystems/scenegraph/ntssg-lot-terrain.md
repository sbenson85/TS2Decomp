# nTSSG lot geometry and terrain: lane notes (LT1, LT1a-d, LTO, LT3a)

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
Finished lanes' notes, verbatim, in the doc's original order; each note now under its own heading.

## LT1 notes (lane 261108d)

LT1 notes (lane 261108d, 2026-11-08). Owner check: cBlurBrush (1,704 B) and cOverlayNode (2,765 B in 20 functions) are
all their own; the bytes around cOverlayNode belong to the overlay geometries (cTerrainOverlayGeometryBase and its
cLotSkirtOverlayGeometry, cFloorOverlayGeometry, cTerrainOverlayGeometry) and to cFloor helpers (0x3ae5d0, 0x3ae6d0,
0x3aea20, 0x3afe20), not LT1. cLotSkirt's ~26 KB and cWaterGeometryBuilder are left (LT1a, LT1b).
- cBlurBrush (src/sg/cBlurBrush.{h,cpp}, tests/sg_blur_brush.cpp): standalone, ctor and dtor hooked, cDraw2D callees
  original. 18/18 mutants.
- cOverlayNode (src/sg/cOverlayNode.{h,cpp}, tests/sg_overlay_node.cpp): 0x19c bytes, a cGeometryNode-style node with
  vtables at +0 (node), +8 (interface) and +0x7c (the cIOverlayNode face: Init, Shutdown, SetGenerator, SetGeometry,
  Update, SetMaterial, GetEntryCount, GetEntry, GetNode, GetMode). Entries are 184 bytes (vector at +0xb0), a list at
  +0xbc, the default entry at +0xc4, eight named material handles, the per-entry material vector at +0x180 (rebuilt when
  the display list's frame changes), item slots at +0x190. Draw (vf82) frustum-tests the geometry's bound (all six planes
  in the mask skip the test) and hands the node to the display list (slot 25); vf83 adds the geometry's subsets (slot 28,
  flags 0x81). Ctor and dtor hooked, the slots in effect through callers; GetMode is the folded shared_vf_1cc660 (verified
  through our vtable only). 40/40 mutants. ORIGINAL-BUG: SetGeometry 0x3afdb0 attaches the geometry unconditionally (null
  is dereferenced). Once the ctor/dtor hooks are in, the template copies 0xbb48e0-0xbb4a20, 0xbb5120-0xbb51f0 and
  0xbb5770-0xbb5810 that only the original ctor/dtor reached are unreachable.

## LTO scout (lane 261113a)

LTO scout (lane 261113a, 2026-11-13). Owners come from the vtable stores. 0x3ae6d0 (310 B) is the constructor of
cTerrainOverlayGeometryBase (it stores vtable 0xdbe258), not a cFloor helper: cFloor 0x291a60 and 0x29ed20 call it
because they build cFloorOverlayGeometry and cNHoodTerrainOverlayGeometry inline. 0x3aea20 is the base's destructor.
0x3ae5d0 is cTerrainOverlayGeometry's constructor (vtable 0xdbe2ac). 0x3afe20 is still unidentified.
- Layout. The base is 0x9c bytes:
  - +0 is the cIOverlayGeometry face (cIGZUnknown, then cIGeometryRender's slots 3-8, then Attach / Detach / Build).
  - +4 is cIGZMessageTarget2, with the QI thunk 0x292879 and the Release thunk shared_vf_2928a5.
  - +8 refcount, +0xc the GetFlags block (+0xc count, +0x20 bound), +0x38 the draw info.
  - +0x70 vertex format, +0x74 vertex declaration.
  - +0x78 index, +0x7c triangles, +0x80 / +0x84 / +0x88 first vertex, vertex count, first index.
  - +0x8c a counted object, +0x90 the node, +0x94 std::set<uint32_t> of message ids.
  - cLotSkirtOverlayGeometry is 0xc8 bytes: +0x9c the skirt (cILotSkirt, counted); +0xa0 heights, +0xa4 width, +0xa8 depth; +0xac / +0xb0 the origin; +0xb4 the mask, a std::vector<uint32_t>; +0xc0 / +0xc4 the mask's bit strides.
- Vtables have 15 slots: 0-2 IUnknown, 3-8 cIGeometryRender, 9 Attach, 10 Detach, 11 Build, 12 the deleting destructor, 13 CreateVertexFormat, 14 SetDrawState.
  - Folded and already verified: QI shared_vf_3af660, AddRef 0x145260, Release 0x313300, Prepare 0x18a5b0, the base's Build 0x300a0, and the +4 face's DoMessage 0x18a7a0.
  - Slot 8 is _purecall in the base.
- Rows LTO1-LTO4 in `ntssg-rows.md`'s table. Every derived class's vf8 Render builds a vertex and index range the way the lot skirt's does, so LTO2-4 can reuse LTO1's draw fakes.

## LT3a structure (lane 261113c)

LT3a structure (lane 261113c, 2026-11-13; `classinfo nTSSG::cMergedGeometryNode --todo` plus the disassembly). LT3a1
done by lane 261113d; corrections from it: +0x134 is a std::map<std::string, group> (node 0x54; the group, 0x2c bytes:
BoundBox, vertex and index counts, a counted vertex format, and a std::map<uint32_t, counted source> whose eraser
0x1fc790 Releases each source), not a set; 0x34f880 catches `char *` only (one .PAD catch, then Reset 0xa3ee00); the +8
slot 4's object is a type name from NewTypeName. The rows below were the plan.
- Layout: 0x154 bytes over nGZSceneGraph::cGeometryNode (ours, 0x134, src/sg/cGeometryNode.h), through
  nTSSG::cBaseGeometryNode (no members of its own seen). Faces as cGeometryNode's: +0 (node, 56 slots, vtable 0xdb9e34),
  +8 (persist, 0xdb9f18), +0x14 (cSGResource, 0xdb9f38), +0x40 (render, 0xdb9f70); the vbptr at +0x30 and the virtual
  bases at +0x148 (0xdb9f98, 6 slots) and +0x150 (0xdb9fb4, 25 slots), each with a vtordisp word before it (the dtor
  stores offset-0x118 and offset-0x120). Members: three std trees, +0x12c a map keyed by std::string (node 0x40,
  erased by 0x314bd0), +0x134 a set of Blob4<68> (node 0x54, 0x34e370), +0x13c a map<int, std::string> (node 0x2c,
  0x314b40); the three erasers are library matches (lanepack).
- Own functions (B): factory 0x34fc20 (104: new 0x154, ctor(1), returns the +0x148 face), ctor 0x34e480 (390: cGeometryNode
  ctor, three tree heads), dtor 0x34e770 (201: vtables, the three trees in the order +0x13c, +0x134, +0x12c, then jumps
  to ~cGeometryNode 0xa3e320), vf50 0x34e850 (35, deleting, size 0x154), QI 0x34ff60 (77: iid 0x8fd79c0b gives the
  +0x148 face, AddRef through it; else cGeometryNode's QI 0xa42b20), vf34 0x34f6f0 (386: the rebuild), +8 slot 4
  0x3507e0 (211: GetTypeInfo-like, a new 0x20-byte cRZString-shaped object, vtable 0xd9b470, text at 0xdba024, 19
  chars, into out {obj, 0xafd79c10, 1}) and slot 5 0x3508d0 (110: writes that through the writer's slot 28, Releases
  it, then cGeometryNode::Write 0xa43950). Behind the virtual-base thunks: 0x34ef50 (383, +0x148 slot 3: adds a source
  node, 0x3bc690 then PassToSlot50Object, the source's slot 54 transform, then 0x34e880) and 0x3500b0 (1821, +0x148
  slot 5: string work, likely the read of the merged names). Total own ~3.7 KB, plus the helpers below.
- Thunks that stay the image's (adjustors, under the hook rule or vtordisp-adjusting): QI 0x34ffad / 0x34ffb5 /
  0x34ffbd, vf20_12 0x34e839 (-> vf50), the +0x148 / +0x150 vtordisp thunks (0x34ff3c, 0x34ef21, 0x34ffe1, 0x34ef3d,
  0x3500a7, 0x34ff4a, 0x34ef2f, 0x34ffef, 0x34ffc5, 0x3507ce, 0x3508b3, 0x34ff31, 0x34ff26). Shared bodies (never
  hook): shared_vf_2ecf50 / 2ef930 and their adjustors, 3a5700, 3a6340, 3a6350, 3a4680, 3a5f20, 3a5a30, 3a64b0,
  3a64a0, 3a5740, 1cc670, 609960, 2ef8a0 (97, the +8 Read into cGeometryNode::Read), 4f3d80, 1eeb70, 1eec40, 47d410,
  57ea10, 16a930, 377e0, 25f51d.
- Slots 51-55 (0x3f48a0 753, 0x3f4550 200, 0x3f4620 416, 0x3f47d0 198, 0x3f4ba0 1648) are nTSSG::cBaseGeometryNode's
  (its own vtable range; other node classes share them): a cBaseGeometryNode group, not this class's.
- Undone callees and their owners: 0x34e770 this class (the dtor); 0x34ef50 this class (+0x148 slot 3); 0x34e880
  (1696) this class (the merge of one source into the buffers: LotGeometryBuffers::Clear 0x3bc7e0, cRZString::Sprintf,
  the Blob vectors' _Assign_counted_range, 0x34f0d0, 0x34fc00); 0x3bc690 (324) nTSSG::LotGeometryBuffers' range
  (next to Clear 0x3bc7e0; a lookup of the source's buffers, out by pointer); 0x315a60 (262) a std::map erase-node
  helper of strings with ServiceCell values (library candidate: run `libmatch` first); 0x34f5b0 (306) this class (vf34's
  pass over the sources, calls 0x2ebbb0); 0x2ebbb0 (280) std::vector<Blob<100>> grow (library candidate);
  0x34f880 (527) this class (device state through ResetDeviceState, the framework, three throws); 0x34fab0 (55) and
  0x34faf0 (214) this class (the bounds: BoundBox::Grow over the sources).
- Order for a lane: the ctor, dtor, vf50 and factory together (the virtual-base layout over our cGeometryNode, the
  test's object built by 0x34fc20 on the image's side), then QI, the +8 slots 4 / 5, then vf34 with 0x34fab0 /
  0x34faf0 / 0x34f5b0 / 0x34f880, then 0x34ef50 with 0x34e880 and 0x3bc690 (needs a LotGeometryBuffers fake),
  then 0x3500b0. About 7 KB with the helpers, so two lanes (LT3a1: life cycle, QI, slots 4 / 5, vf34 and its helpers,
  ~2.7 KB; LT3a2: 0x34ef50, 0x34e880, 0x3500b0, ~3.9 KB).

## LT1b notes (lane 261108f)

LT1b notes (lane 261108f, 2026-11-08). Owner check (`--group nTSSG::cWaterGeometryBuilder`): 1,630 B executed, 2,890 B
in db in 0x3b5970-0x3b9630. Not the class's: Read is shared_vf_3b7bd0 (folded across unrelated classes: the water, compactor, process-deformations and nhood-terrain builders, cAnimManager, the channel types; entered once, in cNHoodTerrainGeometryBuilder's group), 0x3b58c0 is
cTerrainGeometryData's GridHeight, 0x3b58e0 is not ours either, and 0x3b7c40 (4.4 KB, the row's old "Build") is
cTerrain::ReadWaterRenderParameters, with Load 0x3b9360 / Unload 0x3b9380 and the flag 0x10da1b4 (LT1c). Done:
src/sg/cWaterGeometryBuilder.{h,cpp}, tests/sg_water_geometry_builder.cpp, 54 entries (10 hooked, 44 through callers).
- Layout: 0x150 bytes, cGeometryBuilder base with the cIGeometryBuilder virtual base face at +0x14c (vtordisp at
  0x148), persist face at +0xc. Vectors at +0x14.. (positions, normals, texcoords, colours, depths, counted subsets),
  the case-insensitive std::map<string, index> of subset names at +0x5c, a cRZRandom at +0x68 that is never drawn from
  but seeded from the clock (cRZRandom::Construct(-1); the tests stand it in on both sides, ours goes through
  ConstructAt), each triangle's subset at +0x80, the triangle-corner (12 ints, +0x90) and tile-corner (4, +0xc0)
  tables for the stride, the refit set at +0xd0, the rebuild/collision flags at 0xd8/0xd9, the grid size and stride,
  the bounds, the painter's subdivisions and step, the dirty rectangle at +0x10c and its flag, the three layer indices
  at +0x12c, and the shape, placement service, painter, terrain and grid references at +0x130..+0x140. The constructor leaves the tables, the rectangle and the layers uninitialised (Setup sets them), so
  the test dumps those only after Setup.
- A grid of W x H tiles has four triangles per tile around a centre vertex (stride 2H + 2: corners at even indices,
  centres at odd); SetVertexHeight moves the centres to the corners' mean, grows the dirty rectangle and, when
  collision is on and not rebuilding, adds the triangles to the refit set; Build rebuilds (cTriangleSet 0x196300) or
  refits (0x1970f0) the collision tree, adds four vertex elements and one triangle-list group per non-empty subset.
- Update repaints the seabed and beach layers (terrain painter slots 23 and 27) from the depth ramps; the thresholds
  are image statics at 0x10da1b8..0x10da1e8 and the .data constants 0.6 (0x100d138), 0.5 (0x100d13c), 1.2 (0x100d140)
  and the normal {0, 0, 1} (0x100d168): owned statics with no image-free definition yet. The layer names are image
  strings too. The lot's wet triangles go to cTerrain 0x297ad0 (stood in by the test; it calls the side's
  SetTriangleSubset), the depth curve 0xc0a6a1 is stood in.
- ORIGINAL-BUG: Setup with a width or height of 0 never ends (the test leaves it out).
- Most callees are original code no lane has done: cTerrain 0x298710 / 0x297ad0, cTerrainGeometryData 0x3b58c0, the
  depth curve 0xc0a6a1, the placement-service getter 0x20e0b2.

## LT1c notes (lane 261112n)

LT1c notes (lane 261112n, 2026-11-12). New group cTerrain (db/status/cTerrain.jsonl, src/hook/tables/cTerrain.cpp):
src/sg/cTerrainWater.{h,cpp}, tests/sg_terrain_water.cpp (TerrainWater_Read, TerrainWater_LoadUnload). 0x3b7c40
builds a cRZIniFile (ctor 0x9c5df3, still original), fills a std::list<std::string> from app option 0x0c4f28ba
(appinit::CommonImplSlot5 0x1d0c60) and reads, last path to first, every existing file's "WaterRenderParameters"
section: the seabed and beach colours and depths (scaled by 1/254 or 1/255), the width (clamped `<= 0`, so NaN stays),
its reciprocal, a rounded copy into 0x10da1e4, and the depth-alpha curve (parse 0xc0a86a, set 0xc0a77a, both still
original; default points (0,0),(4,255)) into 0x10da238. Values go through ParseDouble then single precision (SSE).
The test's texts include "0e999" (0 x inf = NaN) and "1e999" (inf): ParseDouble has no nan/inf spellings. Load /
Unload byte-match (matchcheck). LT1d facts (scouted, no code): 0x3b4380 is the same framework with section
"CliffTunables", keys CliffAngleMin (default 35.0f, 0xdb44a4) and CliffAngleMax (55.0f, 0xdbe4e8); each angle is
deg * 3.14f (0xdbe4e4) / 180.0f (0xdbe4ec) in single precision, widened, _libm_sse2_cos_precise 0x8309c0, narrowed;
min's cosine to 0x10da178, max's to 0x10da174, then 0x10da17c = 255 / (178 - 174) when 178 > 174 (comiss/jbe: NaN
gives 0), else 0. 0x298050 (if 0x10d8dcc clear: 0x3b55b0, then 0x3b9360, set; al = 1) and 0x298070 (if set: 0x3b9380,
then 0x3b55d0, clear; al = 1). src/sg/cTSSGSystemLifecycle.cpp calls 0x298070 through OriginalFunction and
tests/sg_tssg_system_lifecycle.cpp patches it with fixture.Image(0x298070, ...): once 0x298070 is ours, that becomes
a shape::StandIn on both sides. LT1c's test world (paths, PathExists, GetString stand-ins) carries over unchanged.

## LT1d done (lane 261112o)

LT1d done (lane 261112o, 2026-11-12). 0x3b4380, 0x3b55b0, 0x3b55d0, 0x298050, 0x298070 verified (group cTerrain,
src/sg/cTerrainCliff.{h,cpp}, tests/sg_terrain_cliff.cpp; the four small ones also byte-match). The ini framework now
lives in src/sg/TerrainIniFiles.h (ForEachIniFile, ReadText) shared by both readers; each reader's file calls the ini
constructor 0x9c5df3 itself and hands it in, so the status entries' original_calls stay with their files. The test
world's stand-ins moved to tests/sg_terrain_ini_fakes.h. src/sg/cTerrain.h holds the class (the water and cliff
headers include it). The cosine risk did not materialise: our std::cos(double) compiles to the toolchain's
__libm_sse2_cos_precise, a library match of the image's 0x8309c0, and gives the same bits on every quarter degree in
-720..720, the defaults, NaN/inf-making and huge texts and 40,000 random float patterns, at both x87 precisions.
ReleaseManagers 0x24f4e0 now calls ours (UnloadTunables); its test stands 0x298070 in on both sides.

## LT1a scout (lane 261112m)

LT1a scout (lane 261112m, no code): 0x2f7b70 (3209 B, ret 0x1c, seven stack args; only caller 0x2f9cc0, in cLotSkirt's
helper range) is the third member of the terrain-mesh family but further from both siblings: two LinkedVectors3 0xaee9f0
(no LinkedVectors2, no texcoords), the transform turned into a matrix (RigidTransform3::ToMatrix4 0x19c1c0) then inverted
and transposed (0x1a62e0, 0x1a6590), a name built with strchr and ConcatMove 0x2f5500 (verified, IniFile) into cRZString
(0x141193, 0x1acd4f), and a material handle looked up by name (ShapeMaterialHandle 0xae8840 / 0xae8870,
GetCachedQueriedObject 0xae8900). Ours already: ContainerOfSubtree 0x3bbb30, FirstShapeOfSubtree 0x3bc4d0,
GeometrySelection 0xaed570 / 0xaedb10, FindLinkedElementPosition 0xaedfa0, the matrix helpers. No status yet: 0x14147b
(thunk), 0x2574c0 (cLotImposterManager.cpp calls it through OriginalFunction), 0x2f55f0 (365 B; also world-lot 0x3bbf30's),
0x2fae90 (142 B) and 0x2fb440 (117 B) (both into 0x2fb930, cLotSkirt's own), 0x3bc7e0 (95 B, world-lot). Library: the
unordered_map 0x29a4a0 / 0x2227e2, 0x15d6a0, _Tidy 0x29b310, 0x1461c0, 0x14135c, the eh vector iterators 0x824dfb /
0x824e6f, strchr, 0x82a797. Fake roles: the LT2c3d world (container, selection, group info, alias lists, linked vectors)
plus a material lookup and the string the name lands in; the small skirt helpers (0x2f55f0, 0x2fae90, 0x2fb440,
0x3bc7e0) should be done first, in the cLotSkirt lane, so 0x2f7b70 calls ours.

## LT1a structure (lane 261112o)

LT1a structure (lane 261112o, 2026-11-12; facts from the ctor, dtor, virtuals and the range's disassembly). nTSSG::cLotSkirt
is the skirt of terrain drawn around a lot down to the neighbourhood terrain.
- Object, 0x13c bytes. Factory 0x2fadd0 (88 B: new 0x13c, ctor 0x2f6ab0 458 B, returns the +8 interface); vf3 0x2f7120
  (deleting destructor) into the destructor 0x2f6d60 (840 B), which calls vf8_4 (shutdown) first. Layout (from the base):
  0 vtable 0xdb7384 (6 slots: QueryInterface 0x2fba90 with thunks 0x2fbacf / 0x2fbad7, the shared AddRef / Release,
  vf3), 4 refcount, 8 cILotSkirt vtable 0xdb73a0 (17 slots), 0xc message-target vtable 0xdb73e8 (4 slots, DoMessage
  0x2fad20: message 0xcf74f75d into 0x2f7740), 0x10 initialised byte (vf8_3 sets it), 0x11 enabled byte (vf8_7),
  0x14-0x53 not set by the ctor (0x34: 16 bytes vf8_13 copies out), 0x54 / 0x60 vector<8-byte>, 0x6c vector<44-byte>,
  0x78 / 0x98 / 0xb8 cRZString (0x20 each), 0xd8 / 0xdc the lot's size in tiles, 0xe0 the level height (float), 0xe4
  the lot terrain (slot 0x40 height), 0xe8 the render group object (class 0x65246462, iid 0xe51c10f5), 0xec-0xf4 three
  more interfaces, 0xf8 the neighbourhood terrain (slot 0x100: height at integer coordinates, x87), 0xfc / 0x100 /
  0x104 / 0x108 the skirt's tile rectangle (minX, minZ, maxX, maxZ), 0x10c vector<float> heights over that rectangle
  (row-major, width maxX - minX + 1), 0x118 orientation, 0x11c / 0x120 offset, 0x124 registered byte, 0x128 / 0x12c /
  0x130 objects, 0x134 uint16, 0x138 the overlay's interface (cOverlayNode +0x7c).
- cILotSkirt slots: 3 0x2fb500 (7 B, init), 4 0x2fbf90 (381 B, shutdown: releases 0xe4-0xf8 and 0x128-0x130, clears
  0x10 / 0x134, unregisters through framework service 0x0ac1887e / 0x6bb22f38 slot 0x18 when 0x124 is set), 5 0x2fc5f0
  (1706 B, the build), 6 0x2fc470 (370 B), 7 0x2fbf60 (42 B, SetEnabled), 8 0x2fb2d0 (61 B, min corner * 10 as ints),
  9 0x2faf40 (57 B), 10 0x2fbaf0 (70 B, rectangle within the lot's size), 11 0x2faff0 (723 B), 12 0x2faf80 (103 B,
  min / max of the heights), 13 0x2faf20 (23 B), 14 0x2fc310 (120 B, lot to world integer coordinates by orientation and
  offset), 15 0x2fc3a0 (177 B, the float version, less the lot terrain's height), 16 0x2f7330 (845 B, with 0x2f7680).
- The build vf8_5, in call order: 0x2fbb40 (1039 B), 0x2fb510 (1045 B, the heights; 0x2fc1c0, 0x2f5d10, cRZRandom),
  0x2fab90 (392 B; fills 0x54 / 0x60 / 0x6c through 0x2f7190 and a std::sort), the render group object, a std::set
  from 0x60, then 0x2f9730(+0x60, +0x98) or 0x2f9cc0(+0x98) (which calls 0x2f7b70), 0x2f9730(+0x54, +0x78), 0x2fa4c0,
  0x2f8d60, 0x2f8800, the render groups "Practical", "LotSkirt", "NoHMShadow" (flag 0x1a), 0x2f72c0
  ("VisibleInWaterReflection", recursive over the subtree), the overlay (cOverlayNode 0x3ae470 verified, 0x3ae3d0,
  0x3af6c0).
- Functions of the range 0x2f55f0-0x2fc280 not the skirt's: 0x2f5d10 (533 B, also nine CAS callers: a shared
  allocator helper), the anonymous cRenderGroupsVisibilityQueryFilter (0x2f7150 vf3, 0x2fbadf QI, 0x2fc110 vf8_3 164 B;
  vf8_5's), 0x2fae30 (6 B, a director's), 0x2f70b0 (93 B, no callers). Library: 0x2f5b70, 0x2f6490, 0x2f65a0,
  0x2f6a30, 0x2f6c80, 0x2f6cf0 (named instances) and the sort pieces 0x2f6680 (942 B, recursive), 0x2f6000 (866 B),
  0x2f5f30 (206 B), 0x2f6370 (284 B) (std::sort's loop, heap sort, adjust-heap and insertion sort by shape: confirm with
  libmatch before counting). 0x3bc7e0 (95 B: empties eight vectors at 0-0x54, zeroes the dword at 0x60) is a world-lot
  buffer clear, outside the range, with ten callers (0x2f7b70 and world-lot geometry builders).
- Small helpers (all callers original): 0x2fb310 (302 B, a sample: lot coordinates to world by vf8_14, x10 and
  truncated; on the lot's edge or outside it the neighbourhood terrain's height, else the heights vector, 0 when out of
  range), 0x2fb930 (125 B, any of the 5x5 samples around (x, z) at or below the level), 0x2fae90 / 0x2fb440 (142 /
  117 B, a pair of blend weights from a height's distance below the level), 0x2f55f0 (365 B, transform a position or
  normal range into a vector<V3> by the usage: 0x2f5970 497 B projective 4x4, 0x2f5760 523 B 3x3 then normalised),
  0x2fae40 (67 B), 0x2fb4c0 (53 B), 0x2fb9b0 (198 B), 0x2fc280 (121 B), 0x2fc1c0 (167 B).
- Queue: about 25.9 KB in 44 functions. Proposed lanes, bottom-up, 5-8 KB each:
  1. LT1a1 (this lane, 261112o): 0x2fb310, 0x2fb930, 0x2fae90, 0x2fb440, 0x3bc7e0, 0x2f55f0 / 0x2f5760 / 0x2f5970
     (2.2 KB), then 0x2f7b70 (3.2 KB). Fakes: a skirt object (fake cILotSkirt vtable at +8 for slot 14, a terrain at
     0xf8 for slot 0x100), our MemPtr geometry iterators; for 0x2f7b70 the LT2c3c / LT2c3d world plus a material lookup.
     Done (2166 B verified, src/sg/cLotSkirt.h, cLotSkirtHelpers.cpp, tests/sg_lot_skirt.cpp; group cLotSkirt) except
     0x2f7b70, left for its own lane (LT1a1b): besides the verified SG utilities and these helpers it calls four
     originals (thunk 0x14147b, 0x2227e2, 0x2574c0, 0x29a4a0) and needs the world-lot fakes, 12+ mutants at 3.2 KB.
     The counted range fakes are shared in tests/sg_geometry_range_fakes.h (moved out of tests/ts_nhood_terrain_mesh.cpp).
     Lesson: MSVC commutes float + and * (intrinsics too), so code that must keep the original's NaN payload order
     goes through an explicit "a NaN first operand wins" helper (Add / Mul in cLotSkirtHelpers.cpp); the tests' NaN
     patterns (0xffc00001, random words) are what catch it.
  2. LT1a2, the build's first stages: 0x2fbb40, 0x2fb510 + 0x2fc1c0, 0x2fab90 + 0x2f7190, 0x2fae40, 0x2f9730, 0x2fa4c0
     (~6.3 KB). Fakes: the framework (object creates, ini / string lookups), cRZRandom, the two terrains, a container
     for the geometry 0x2f9730 / 0x2fa4c0 fill (0x2a5900 to check first).
     LT1a1b / LT1a2 (lane 261112p, 2026-11-12): 0x2f7b70 (3209 B), 0x2fae40 (67), 0x2fc1c0 (167), 0x2fb510 (1045),
     0x2f7190 (289), 0x2fab90 (392) verified (src/sg/cLotSkirtMesh.cpp, cLotSkirtBuild.cpp, tests/sg_lot_skirt_build.cpp;
     5169 B). Facts: +0x14 the lot's tile rectangle (max exclusive), +0x54 / +0x60 vector<{x, z}> plain and flagged
     tiles, +0x6c vector<44-byte road tile {x, z, key, uv[8]}>, +0xec the tile source (the cached singleton 0x20ddfb's
     slot 12 object, set by vf8_16 0x2f7330; slot 59 takes a tile rectangle), +0xf4 the neighbourhood occupant manager
     (slot 10 FindOccupantsInRect, type 2 = roads; the road face is iid 0xabd4c3f4, slot 5 a quad of four
     {position[3], uv[2]}, slot 7 a key). The road tiles' sort 0x2f6680 is the toolchain's std::sort reproduced in
     equal-key order (1500 seeds of mostly equal keys and up to 56 tiles; a std::stable_sort mutant is killed).
     0x2fb510's cRZRandom is clock-seeded: tests stand in its constructor 0x1b8bc8 on both sides. Remaining (LT1a2b,
     ~4.2 KB, one Opus lane): 0x2fbb40 (1039 B: GetCachedQueriedObject 0xae8900, the director framework's objects
     0x49596978 / 0x49596972, lot terrain slots 0x70 / 0x1c / 0x18 / 0x6c, std::string, skirt terrain slots 0x70 /
     0x80, world DB slots 0x8c / 0xa0, the string global 0xffef04, cRZString assigns at +0x7c / +0x9c; fakes: the
     framework object factory and both terrains, the world DB), 0x2f9730 (1418 B: three director framework objects by
     class id (0x7ba3838c / 0x5ba38381, 0x9bffc10d / 0x9bffc101, 0x1cfeceb8 / 0x3cfeceb2), the samples 0x2fb310 /
     EdgeWeight / ShallowWeights / DeepWeights per tile into a mesh builder (slots 0x24 / 0x28 / 0x2c / 0x30 / 0x38),
     then the triangles (0x70, 0x8c, 0x90, 0x94, 0x98, 0x74), BindNamedBuilderItems 0xaed340, the framework's
     0x178 / 0xb4; fakes: LT1a1b's mesh builder plus a framework factory fake), 0x2fa4c0 (1738 B: the same shape over
     the road tiles, with a vector<12-byte>, cRZString::Sprintf, vector<cRZString>, operator new and 0x2a5900 (300 B,
     a sqrt-precise helper shared with the occupant scene 0x2a69b0: do it first, ours or OriginalFunction)). The
     corrected split: LT1a2 was ~6.3 KB on paper, but 0x2f9730 / 0x2fa4c0 / 0x2fbb40 each need a director framework
     fake that LT1a1b did not build; they go together in LT1a2b.
  3. LT1a3, the edges and mesh: 0x2fb9b0, 0x2fc280, 0x2f9cc0, 0x2fb4c0, 0x2f7740, 0x2f8d60, 0x2f8800 (~7.3 KB). Needs
     LT1a1's 0x2f7b70. Fakes: lane 2's plus the render group manager and SG utilities (verified, ours).
     LT1a2b / LT1a3 (lane 261112q, 2026-11-12): 0x2a5900 TriangleNormal (300 B), 0x2f9730 BuildTileMesh (1418),
     0x2fbb40 SetUpMaterial (1039), 0x2fa4c0 BuildRoadMesh (1738), 0x2fb9b0 LotGridOrigin (198), 0x2fc280
     RotateLotPoint (121), 0x2fb4c0 DepthWeights (53) verified (src/sg/cLotSkirtStages.cpp, cLotSkirtEdges.cpp; tests
     sg_lot_skirt_stages.cpp, sg_lot_skirt_edges.cpp; 4867 B). Facts: 0x2fb9b0 is cdecl (out[2], lot): the lot's slots
     23 (orientation byte), 4 (size object, its slot 5 (a *, b *)), 10 (x *, z *), the origin corner by orientation
     (orientations above 3 take a fall-through (a + x, z + a)); 0x2fc280 rotates a lot point by the orientation byte
     (above 3: out untouched); 0x2fb4c0 is min(level - z, 15) clamped at 0, times 0x3d23d70b (one ulp above 0.04f),
     into both weights (a NaN depth gives 15: MSVC's own min of a ternary kept the NaN, so the code spells it out).
     Left, ~7 KB, all four called only by the class (vf8_5 0x2fc5f0, DoMessage 0x2fad20), so they go best with LT1a4
     or as one Opus lane with LT1a4's factory fakes:
     - 0x2f9cc0 (2041 B, the edge strips): ours LotGridOrigin, RotateLotPoint, Sample, BuildMesh 0x2f7b70 (stand it in),
       BindNamedBuilderItems 0xaed340 (SGUtilities); original GetDirectorFrameworkObject 0x1ae18d (StaticGetters),
       ServiceBlockVector::FreeBlock 0x195720 (SimAnticsGather); library std::_Tree (set<int> _Extract 0x15feb0 / iterator
       0x15dc50, map<int, Blob<4>> erase 0x1d1480), operator delete. Virtual: the lot (slots 4 / 0x10 / 0x14 ...), the
       framework (0x178 / 0xb4 / 0xa4), a mesh builder (0x6c-0x98). Fakes: the lot, a framework factory, the mesh
       builder (as BuildTileMesh's).
     - 0x2f8d60 (2497 B, the water / depth mesh): ours Sample, DepthWeights, BindNamedBuilderItems; original 0x2f7740
       (LT1a3), GetFrameworkThunk 0x14323f, FreeStringBuffer 0x152b80 (AppDebugger), GZServiceString 0x1773e0
       (StdInstances), ScopedRef::ReleaseObject 0x1cbd79 and Singleton_20ddfb 0x20ddfb, 0x7e1420 (unnamed, also called
       by 0x222d78), GetDirectorFrameworkObject. Fakes: as 0x2f9730's, plus the cached singleton's object.
     - 0x2f7740 (1070 B, a render group / shape set-up, also called by DoMessage): original operator new (library),
       RZUnknownLayout::Construct 0x1b9052, Dot87 0x18fbf0 (CompGeomRigid), RenderGroupRegistry 0xaeb370
       (cRenderGroupManager), GZServiceString, FreeStringBuffer, ScopedRef::ReleaseObject, GetFrameworkThunk,
       GetDirectorFrameworkObject, BindNamedBuilderItems. Virtual slots up to 0x1f0 (a scene graph service).
     - 0x2f8800 (1366 B, a second strip mesh): ours Sample, BindNamedBuilderItems; original GetDirectorFrameworkObject;
       the mesh builder's 0x24 / 0x6c-0x8c and the framework's 0x178 / 0xb4 / 0xa4. Smallest fake set: do it first.
     LT1a3 (lane 261112r, 2026-11-12): 0x2f8800 BuildBoundaryClip (1366 B), 0x2f9cc0 BuildLotsMesh (2041), 0x2f7740
     ConfigureOceanReflection (1070; TS2-Extender's name) verified (src/sg/cLotSkirtStrips.cpp, cLotSkirtGroups.cpp;
     tests sg_lot_skirt_strips.cpp, sg_lot_skirt_groups.cpp; 4477 B). Facts: the skirt's +0x128 sea viewer
     (cViewerRefNodeRecursive 0x0c152b8e, kept across toggles), +0x12c sea shapes (cIShapeRefNode), +0x130 sea
     builder, +0x134 reflecting byte, +0x135 has-sea byte. 0x2f7740's filter is the original's anonymous
     cRenderGroupsVisibilityQueryFilter (0x14 bytes: cRZUnknown, face +8, visible bits +0xc, flagged bits +0x10; QI
     0x263950 shared with three classes, Accept 0x2fc110, deleting dtor 0x2f7150): ours is cSeaFilter in
     cLotSkirtGroups.cpp, so LT1a4's "filter class" is done. Its test harness (tests/sg_lot_skirt_groups.cpp) has hand
     125-slot viewers, hand terrains (x87 slot 16), the settings / scene-graph system / director fakes: reuse it.
     Left of LT1a3: 0x2f8d60 (2497 B, the sea mesh; vf8_5 calls it, it calls 0x2f7740 last). Read so far (build-time
     disassembly, not committed): the cached singleton's (0x20ddfb) slot 6 object (counted when non-null, then used
     unchecked) and its slot 50 (x87, stored as a float); the skirt and lot terrains' slot 16 heights (difference stored
     as a float); then director slot 3 creates: +0x130 released and made (0x7ba3838c / 0x5ba38381, the sea builder;
     null exits false), a 0x9bffc10d / 0x9bffc101 object (null exits false) handed through its virtual-base adjustment
     (+4, then vbptr[1]) to the builder's slot 32, a 0x1cfeceb8 / 0x3cfeceb2 object (null passes null) to slot 32 too;
     then the normal 0xffebc8,
     Sample 0x2fb310 and DepthWeights 0x2fb4c0 per vertex, 0x7e1420 four times (unnamed, world-lot; also called by
     0x222d78: map it first or stand it in), a 0xfc6eb1f7 / 0x3c6eb1f0 create, the shape-reference node 0x65245517 /
     0xa516cd10, BindNamedBuilderItems("lotSkirtSeaNoReflection"), then the settings (0x14323f slot 5, 0x0ac1887e /
     0x6bb22f38) read for "nhoodWaterReflection" and a 0xcf74f75d property, and 0x2f7740 (ours now: run it for real,
     its fakes are in sg_lot_skirt_groups.cpp, or stand it in on both sides). Slots used: 0x94 (6), 0xc (5), 0x38
     (4), 0x90 / 0x8c (3), 0x80 / 0x2c (2), 0xd4, 0xd0, 0xb4, 0xa4, 0x74, 0x70, 0x6c, 0x30, 0x28, 0x24, 0x18, 0x178,
     0x14, 0x10 (1 each). An Opus lane with the mesh builder fakes of sg_lot_skirt_stages.cpp.
  4. LT1a4, the class: factory, ctor, dtor, vf3, QI, the 14 cILotSkirt slots, DoMessage, 0x2f7680, 0x2f72c0, the filter
     class, 0x3ae3d0 / 0x3af6c0 (~7.6 KB, vf8_5 last). Fakes: the framework service registry, the overlay node,
     render groups; vf8_5 with the stages stood in (all ours by then).
     Callee lists (db/functions.jsonl, lane 261112r): ctor 0x2fadd0 (88 B): 0x2f6ab0 (unnamed: a member's constructor,
     read it first), operator new 0x824632. DoMessage 0x2fad20 (174): 0x2f7740 (ours). 0x2f7680 (176): GetCachedSlot23
     0x20dde0 (verified). 0x2f72c0 (105): itself (recursive: a tree walk; check whether it is library _Tree code before
     writing it). 0x3ae3d0 (156): 0x3ae6d0 (unnamed). 0x3af6c0 (240): none. vf8_5 0x2fc5f0 (1706): every stage (0x2f8800,
     0x2f8d60, 0x2f9730, 0x2f9cc0, 0x2fa4c0, 0x2fab90, 0x2fb510, 0x2fbb40: stand them in on both sides), 0x2f72c0,
     0x3ae3d0, 0x3af6c0, cOverlayNode's constructor 0x3ae470 (verified), GetCachedStateService 0x211da3 (verified),
     GetFrameworkThunk 0x14323f, GetDirectorFrameworkObject, ScopedRef::ReleaseObject, RenderGroupRegistry 0xaeb370,
     0xaeac50 / 0xaeb190 (SG utilities: check their status), 0x144162 and 0xa39700 (unnamed), and library code (the
     vector<Blob<8>> reallocation 0x2f65a0, _Tree insert 0x148bb0 and destructor 0x1d1fd0, operator new / delete,
     _invalid_parameter_noinfo_noreturn): the std containers become ours. Fake roles: the director (slot 3 creates:
     the overlay node, the render group, the shapes), the settings and scene-graph system (as sg_lot_skirt_groups.cpp),
     the lot and its terrain (hand vtables as the strips tests), the state service (0x211da3's cell).
     LT1a4 notes (lane 261112s, 2026-11-12). Done: 0x2f8d60 BuildSea (2497 B; tests/sg_lot_skirt_sea.cpp) and 11 small
     members (1010 B; src/sg/cLotSkirtFace.cpp, tests/sg_lot_skirt_face.cpp): cILotSkirt slots 3 MarkReady 0x2fb500
     (+0x10 ready byte), 7 SetShown 0x2fbf60 (+0x11 shown byte; on change calls its own slots 16 then 5 when shown),
     8 GetWorldOrigin 0x2fb2d0, 9 GetHeights 0x2faf40, 10 LeavesLot 0x2fbaf0, 12 GetHeightRange 0x2faf80 (re-reads the
     vector's end each step), 13 GetSkirtRect 0x2faf20, 14 LotToWorldTile 0x2fc310, 15 WorldToLot 0x2fc3a0;
     cIGZMessageTarget2's DoMessage 0x2fad20 (the face at +0xc; runs 0x2f7740 for a setting-changed message with data)
     and UpdateLotOrigin 0x2f7680 (the lot's slots 23 / 4 (its slot 5) / 10; ORIGINAL-BUG: orientations above 3 move
     by (z, z)). The face slots get the face as `this` (object = face - 8); test them through Face().
     Left (~5.7 KB, db sizes): the class shape first, as one Opus lane: 0x2f6ab0 (458, the ctor body; 0x1b9052),
     the factory 0x2fadd0 (88), the dtor 0x2f6d60 (840; calls vf8_4 0x2fbf90 and 0x2f6cf0 (99, unnamed: operator
     delete twice, maybe a member vector's free: check library first), 0x1b9096), vf3 0x2f7120 (35, the deleting
     dtor), QI 0x2fba90 (63; thunks 0x2fbacf / 0x2fbad7 are under 5 B: in effect through it), then the slots vf8_4
     0x2fbf90 (381), vf8_6 0x2fc470 (370), vf8_11 0x2faff0 (723, no callees), vf8_16 0x2f7330 (845), 0x2f72c0 (105,
     recursive: check for library _Tree code), vf8_5 0x2fc5f0 (1706) last, then the vtable audit. 0x3ae3d0 (156,
     calls 0x3ae6d0 310) and 0x3af6c0 (240): their owner is not settled (both are near cOverlayNode 0x3ae470: check
     the callers before taking them).
     Unknown receivers (fakes in the tests, owners not proven): the groups' lot terrain slots 4 / 24 / 16; the sea's
     cached singleton (0x20ddfb) slot 6, both terrains' slot 16, slot 37; the strips' lot terrain slot 16 and lot info
     slots 8 / 16 / 5; WorldToLot's terrain slot 16 (cTerrain's 0x297cf0 pops 4 bytes, so that receiver is not a
     cTerrain); UpdateLotOrigin's lot slots 23 / 4 / 10; the cTSLotInfo face offsets don't match the lot info calls.
     LT1a4 done (lane 261112t, 2026-11-13, ~5.7 KB): the ctor body 0x2f6ab0, the factory 0x2fadd0, the dtor 0x2f6d60,
     vf3 0x2f7120, QI 0x2fba90 (src/sg/cLotSkirtClass.cpp, tests/sg_lot_skirt_class.cpp); vf8_4 Shutdown 0x2fbf90,
     vf8_6 TearDown 0x2fc470, vf8_11 GetRectHeightRange 0x2faff0, vf8_16 Load 0x2f7330 (src/sg/cLotSkirtSlots.cpp, tests/sg_lot_skirt_slots.cpp); the walk 0x2f72c0
     (AddLayerToRenderables: not library code, a composition-tree walk) and vf8_5 Build 0x2fc5f0 last
     (src/sg/cLotSkirtBuildAll.cpp, tests/sg_lot_skirt_buildall.cpp: every stage, the walk and the SG utilities stood
     in on both sides; operator new / delete patched to a pool so the new objects compare). Vtable audit (classinfo):
     27 distinct functions, 20 verified; the 7 left are the shared AddRef / Release / helper bodies and the image's
     QI thunks (0x2fbacf / 0x2fbad7, 8 B adjustors that reach our QI) and the +12 face's shared thunks; Release
     0x1f9aa0 jumps to cRZUnknown::Release 0x1b94e9 (not the class's). Every class-own slot of the three vtables
     (0xdb7384, 0xdb73a0 slots 3-16, 0xdb73e8 DoMessage) is verified. Left: 0x3ae3d0 (the 200 B overlay geometry's
     constructor, calls 0x3ae6d0) and 0x3af6c0 (its skirt setter), vf8_5's two original_calls; the original casts the
     face for 0x3af6c0 with a null check (cmove 0x2fcbae) that can't be null there. The fixed TearDown note: its
     overlay calls had the wrong arity in an earlier version that balanced the stack by chance (9572b5bc). The
     groups test's 0xffebc8 writes (sg_lot_skirt_groups.cpp:392) register the static (0, 0, 1) cells for restore
     before each side sets them: needed, never seen as zero.
