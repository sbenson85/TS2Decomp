# nTSSG lot imposters: lane notes (LT2, LT2a-c, the design-mode module)

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
Finished lanes' notes, verbatim, in the doc's original order; each note now under its own heading.

## LT2 notes (lane 261108f)

LT2 notes (lane 261108f, owner check only). `coverage.py queue --group nTSSG::<class>` (the namespace is needed):
cLotImposterDisplay 21,031 B executed in 43 functions (16,877 B owner-inferred; rounds hood-load and lot-load, vf8_9
and vf8_8 every round), cLotImposter 7,139 B in 24 (5,437 inferred, most of it the file 0x3f5360-0x3f8a10),
cLotImposterManager 1,884 B in 7 of a 44 KB file, cLotImposterDesc 363 B. The constructors and destructors are named
on the Ghidra server (tentative where only the vtable store says so). Too big for the rest of this lane, so split
into LT2a-LT2c, bottom-up (the desc and imposter are the manager's callees; the display uses both).

## LT2a notes (lane 261108j)

LT2a notes (lane 261108j; src/sg/cLotImposter.*, cLotImposterDesignModes.*, cLotImposterResources.cpp;
db/status/cLotImposter.jsonl; tests sg_lot_imposter, sg_lot_imposter_modes, sg_lot_imposter_resources):
- The file 0x3f5360-0x3f8a10 is the design modes: cDesignModes (the "DesignModes" data list of a `_cres` model: material
  subset -> material name) and cDesignModeNode, plus FindLod / StripLod (an "SWX" tag and two digits),
  MakeShapesUnique, BindDesignModeInTree. They are the original's layouts, built inline by their users (the season
  manager 0x335ce0 keeps one), so every member is hooked at its RVA rather than given our vtable. 0xae7af0
  (MakeMaterialsUnique) and 0xb40560 (LoadImposterResources) looked shared but only the imposter reaches them;
  0x401790 is GetLotGroup.
- The desc and imposter are in effect through their factories (the COM director's class table); 0x36d100 (6 bytes,
  returns 0x4d892b0b) is the imposter's class-id getter, referenced only by our cDllCOMDirector constructor.
- RewriteForLod 0x3f5550 keeps an original bug (`// ORIGINAL-BUG:`): with "lod90" in a value whose second '_' is
  fewer than five characters in, the insert position falls before the start and cRZString::Insert throws.
- 59 mutants, 58 killed, one argued equivalent (the desc stored as null rather than released after ReleaseResources
  already left it null). guard.py flagged a statement reorder in the modes test as a weakening; it was the patch
  heuristic (commit c05c409a reorders it back).

## Design-mode module (0x3aa260-0x3ac250, lane 261111o)

Free cdecl helpers over an object's composition tree, its shapes (cIShape, slot 50 the geometry) and three data lists
on each geometry: "tsDesignModeEnabled" (the subsets a player may recolour, item names), "tsMaterialsMeshName" (subset
-> mesh name, GetString) and "tsDesignModeSlaveSubsets" (subset -> subsets that follow it, a delimited list). A
geometry's slot 42 fills a range of three counted iterators {cur, mid, end} over its subset names (slot 4 IsEqual(end),
5 Get text, 6 Next), released end, mid, cur. "Name range" below is that walk; each name is copied into a local
cRZString first. Names are the lane's (tentative in Ghidra).

| RVA | Bytes | Name | Signature, behaviour | Callers |
|---|---|---|---|---|
| 0x3abe70 | 26 | ObjectById | (short id) -> the singleton 0x20ddfb's slot 26 table, its slot 29 (sign-extended id) | user tools (vf92) |
| 0x3aa260 | 444 | CollectChildShapes | (node, list<counted cIShape>*): per child (42/38): skipped if QI 0xfa1c39ed (another object's portal face) answers; else QI shape-ref 0xa516cd10 by answer -> each slot 93 shape push_back; then recurse into the child either way | 0x3aa420, 0x3aab80, itself |
| 0x3abe90 | 222 | IsDesignModeSubset | (shape, cIGZString* subset) -> bool: geometry's "tsDesignModeEnabled" list holds the subset (_stricmp, item before subset text) | 0x3aab80 |
| 0x3ab850 | 312 | MaterialsMeshName | (shape, subset, cRZString* out) -> bool: "tsMaterialsMeshName" GetString(subset, out); found and out not ending "_cres" (case-sens.) -> append "_cres" | 0x3aab80 |
| 0x3aab80 | 831 | GetObjectDesignModeNames | (node, primary, primaryMesh, secondary, secondaryMesh): all four emptied; null node -> done. Each collected shape's name range: enabled and no "shadow" (case-sens. Find) -> first such sets primary (+ its mesh); a later one not equal to primary (slot 11, case-sens.) sets secondary (+ mesh) and ends that shape's walk; once both are set nothing more changes | lighting 0x2e4c40 (ours), 0x3aaec0 |
| 0x3aaec0 | 212 | GetPortalDesignModeNames | (object, four strings): object slot 9 (0xfa1c39f7, 0xfa1c39ed, &cell) answers -> 0x3aab80(cell, ...), else the four emptied; cell released through its virtual base | 0x3abf70, UI dialogs |
| 0x3ab990 | 687 | FindObjectDesignMode | (node, subset) -> shape (uncounted): node's own shapes (QI answer, subset nonempty) by name range (_stricmp item, subset), then each child recursively | lighting 0x2e4c40 (ours), thumbnails 0x7cb6eb, itself |
| 0x3ab2b0 | 697 | FindGeometryWithSubset | as 0x3ab990 but the empty-subset check comes before the QI, null shapes are not skipped, and it returns the geometry | thumbnails 0x7cb6eb, itself |
| 0x3ab570 | 549 | FindListedGeometryWithSubset | (container, subset) -> geometry: container slot 15 count, slot 5 (i) shape; null container / empty subset -> 0 | 0x3ab1d0 |
| 0x3abc40 | 549 | FindListedShapeWithSubset | as 0x3ab570, returning the shape | 0x25c920, 0x261c30, 0x3abf70 |
| 0x3aafa0 | 559 | SlaveSubsets | (geometry, const char* subset, list<cRZString>* out): "tsDesignModeSlaveSubsets" GetString(subset) split by the list delimiter into out | 0x3ab1d0, thumbnails |
| 0x3ab1d0 | 212 | ListedSlaveSubsets | (container, const char* subset, list<cRZString>*): 0x3ab570's geometry (AddRef'd) -> 0x3aafa0 | 0x261c30, 0x3f5b80 |
| 0x3ab7a0 | 163 | FormatMaterialName | (cRZString* out, object, arg, bool cres) -> out: object slot 124 (arg) formatted (0xdbc340), "_cres" appended when cres | 0x3f7a50 |
| 0x3aa420 | 758 | CollectSubsetNames | (node, set<cRZString>*): every collected shape's geometry (AddRef'd) name range inserted | 0x3f7f40 |
| 0x3aa720 | 1111 | FindMaterialOverride | (?, cIGZString*, ?, ?) -> counted object: a framework service (0xac6965bc) query (slot 9 or 8 by whether the 2nd argument is empty) into a vector on the allocator service, searched by name | 0x3abf70 |
| 0x3abf70 | 778 | ApplyDesignModeMaterials | (container, object): 0x3aaec0's names, per nonempty primary/secondary not already set (object slot 292), the listed shape, a material lookup (0x3aa720) given to object slot 290 | nTSSG::cObject vf5 0x263100 |

Library inside: std::list / std::set node code (0x148bb0 tree insert, 0x1d98d0 list destructor, 0x144162 length
error), std::string assign/_Construct, _stricmp, operator new/delete.

Lane 261111o result (src/sg/DesignMode.*, src/hook/tables/DesignMode.cpp, db/status/DesignMode.jsonl, test
sg_design_mode): the first ten rows (0x3abe70 to 0x3abc40, 4.5 KB) are verified and hooked; 43 mutants, all killed
(per-function counts in the entries). The lighting caller 0x2e4c40 now calls ours (its original_calls dropped; the
sg_lighting_objects stand-ins point at ours).
- Corrections to the rows above: CollectChildShapes and the two tree finds walk the shape-ref range from its first
  field ({first, current, end}), not the current one. FindObjectDesignMode AddRefs and Releases a child's result before
  returning it (net uncounted). FindGeometryWithSubset does not skip null shapes and asks a null shape's geometry (the
  test leaves null shapes and geometries out for it).
- The test's world: a random tree of up to 8 nodes (portal / shape-ref QIs answer yes, no, or write a face and say no),
  shapes, geometries with 0-6 subset names, data lists with counts -1, INT32_MIN and 0..6, a shape container, an object
  with slot 9, and the app singleton at 0x10cc288 swapped for a fake; 0xaeb5b0 (FindDataList, ours) stood in by the
  test's list lookup, the game's operator new / delete patched to ours so both sides allocate alike.

Lane 261111p result (same files, tests sg_design_mode_slave_subsets, _listed_slave_subsets, _find_override,
_apply_materials, _format_name, _collect_names): the remaining six rows (3.5 KB) are verified and hooked; 46 mutants
killed, 4 equivalent survivors (named in the entries). No caller used OriginalFunction for them; the callers 0x3f7a50
(of FormatMaterialName) and 0x3f7f40 (of CollectSubsetNames, and of 0x3f7a50) stay unnamed and unreimplemented.
- SlaveSubsets reads the list name through the cell 0x100bd98 (gDesignModeSlaveSubsetsName, pointing at
  "tsDesignModeSlaveSubsets"); ours uses the constant. An empty piece (a leading or doubled ',') takes the whole remaining
  text, commas and all, as one name: kept, marked ORIGINAL-BUG.
- FindMaterialOverride (key, cIGZString* mesh, cRZString* containerName, cRZString* subset): the framework service
  (0xac6965bc) answers candidates by mesh (slot 8) or by key (slot 9) into a vector; the first usable (slot 7) whose name
  (slot 6) equals the subset case-blind is returned uncounted, every candidate's ref released. The candidate name is
  read into a local string whose 16-character boundary the test covers (15/16/17-character names).
- ApplyDesignModeMaterials: the original crashes on a null geometry (FindListedShape) and on a null shape ref
  (GetObjectDesignModeNames); the test leaves both out.
- The test's additions: the game's allocator service at 0x10c95d4 wrapped to count live blocks, the strings' text,
  length and compare slots logged, stack-addressed outputs named by first sight (SeenId).

## LT2b notes (lane 261108j)

LT2b notes (lane 261108j; src/sg/cLotImposterManager.*, db/status/cLotImposterManager.jsonl, test
sg_lot_imposter_manager):
- The manager is 0x1c4 bytes; the factory is the constructor's only caller and the deleting destructor (slot 8) the
  destructor's, so hooking those two makes every manager's construction and destruction ours. The object keeps the
  image's vtables (slots 5-7 and 9 are LT2b2's and run the original on our object, same layout).
- Fields only the generation path writes, typed from the destructor's element destructors: +0x74 a vector of
  material handles (ShapeMaterialHandle, 0xae8870 each), +0x154 a vector of 0x20-byte slice entries (two words, then
  vectors at +8 and +0x14; 0x14c410), +0x140 a vector of 0x50-byte elements (0x362d70), +0x1bc a map<int, 8 bytes>
  (0x2076d0). +0x80 is a cRZString built inline, +0xb0 a cTSSliceImposterCreator (ctor 0xb51100 / dtor 0xb51300, not
  ours yet), +0x1a4 the image extension ("jpg").
- LoadDefinitions reads the app's file list for option 0xcc9a696d, walks it from the last file that exists, and runs
  the command parser (class 0xeaaad987, iid 0x95035f4) with one cObjectImposterCommand (16 bytes, vtable 0xdbb480) per
  file. The command's word at +0xc is left uninitialised by the original (the test doesn't compare it).
- The definitions' map erase 0x362470 is also referenced from 0x363060 (the definitions' destructor), which only the
  original constructor's unwind funclet 0xd30c0b reaches (callers_handled in the entry).
- 24 mutants, all killed (see the entries' notes).

## LT2b2 scout (lane 261111q)

LT2b2 scout (lane 261111q, 2026-11-11; the row is split into LT2b2a-LT2b2f in `ntssg-rows.md`'s table):
- Scope: 0x362950-0x36d8d0 plus the image writer 0xb401c0-0xb40970 (only the generation path calls it). 63 functions,
  38.6 KB, not counting the library code they call: __chkstk 0x825300, memset 0x8281e0, the STL vector `_Tidy` 0x362d70
  (Blob<80>, a library match) and the [L] callees the list tool flags (operator new 0x824632 / delete 0x824624, the EH
  helpers 0x82a797 and friends): those stay the toolchain's.
- Owner: the manager, unless noted. Every function is reached from its slots 5-7 and 9, from Shutdown or from the
  command's vtable 0xdbb480. "manager?" marks the five whose callers lie outside the path or are data only: 0x363010,
  0x365670, 0x363080 (0x60de2d), and 0x3677f0 / 0x36d100 (6 bytes each, from the verified 0x244e30). Check them at the
  start of LT2b2a.
- Reach: none of it ran in the reference set. DoMessage generates only on message 0xdc with +0x173 set, so the path
  needs either a generation scenario or synthetic-only tests (the first batch is synthetic).
- The file's tail: 0x36d3c0 lies after the desc and was not checked here.
- The "stack" column is the `ret` immediate from a linear disassembly. The convention (this in ecx or not) is resolved
  only for the functions done here; the others need `tools/arity.py` and a read when their lane starts.
- "Callees not ours" lists the direct callees outside the range that have no status entry. Of these, the 0xb51440-0xb55570
  ones (near cTSSliceImposterCreator's constructor 0xb51100; owners not checked) and the world/lot ones (0x1c8a65-0x1d4ab0, 0x2574c0, 0x2941e0) are the bulk. About 18.5 KB of
  original callees stay `OriginalFunction`s unless their own classes go first.
- Fakes already in tests: FakeImage (an image-data fake on slots 9/10/20/39, tests/sg_lot_imposter_raster.cpp); the
  writer's raw file / codec / COM fakes and the gFileBlock fake (tests/sg_imposter_image_writer.cpp); the manager on
  pattern bytes with our constructor, and the 0xb518a0 stand-in (tests/sg_lot_imposter_manager.cpp, LotImposterManager_Leaves);
  cTSSliceImposterCreator (src/sg/cTSSliceImposterCreator.h, lane 261129n; it replaced the old
  cSliceImposterCreatorMember wrapper, and the manager's tests run its real constructor and destructor).

| RVA | bytes | name | owner | stack | callees not ours | callers | state |
|---|---|---|---|---|---|---|---|
| 362950 | 182 | fn_362950 | manager | caller pops | - | 364cd0,364f40,365410 | lane a |
| 362d70 | 102 | STL vector _Tidy | lib | caller pops | 824624 | 362de0[v],526930 | lib |
| 363010 | 68 | fn_363010 | manager? | caller pops | - | - (data) | lane a |
| 363080 | 94 | fn_363080 | manager? | caller pops | - | 60de2d | lane a |
| 363120 | 299 | fn_363120 | manager | callee pops 8 | 144162,362580 | 363250 | lane a |
| 363250 | 90 | fn_363250 | manager | callee pops 8 | - | 3661a0 | lane a |
| 3632b0 | 472 | fn_3632b0 | manager | callee pops 4 | 3621a0,3625f0,362840,3628b0,3f6a30 | 365990,365d40 | lane a |
| 363490 | 482 | FadeBorder | manager | caller pops | - | 367c20 | verified (q) |
| 363680 | 335 | PaintFrame | manager | caller pops | - | 367c20 | verified (q) |
| 3637d0 | 379 | PaintColumn | manager | caller pops | - | 363950 | verified (q) |
| 363950 | 181 | PaintRect | manager | caller pops | - | 363680 | verified (q) |
| 363a10 | 379 | PaintRow | manager | caller pops | - | 363950 | verified (q) |
| 363b90 | 1502 | fn_363b90 | manager | caller pops | 144162,14c5b0,2919e0,362580,7ddea0,b544f0,b545f0,b546a0,b54d10,b55530,b55570 | 366180 | lane b |
| 364170 | 1993 | fn_364170 | manager | caller pops | 1411c0,299470,29a350,400fb0,7df930,824624,b51c40 | 367800 | lane c |
| 364940 | 535 | fn_364940 | manager | caller pops | - | 367800 | lane a |
| 364b60 | 356 | fn_364b60 | manager | caller pops | 14323f,20df51,401210 | 367800 | lane b |
| 364cd0 | 616 | fn_364cd0 | manager | caller pops | 20df51 | 367800 | lane c |
| 364f40 | 1218 | mgr vf7 | manager | callee pops 0xc | 20deb5,824624 | - (data) | lane c |
| 365410 | 185 | fn_365410 | manager | callee pops 8 | 3f5b80,3f7c80,3f7f40,3f83d0 | 364cd0 | lane a |
| 3654d0 | 410 | fn_3654d0 | manager | caller pops | 400d60,824624 | 367800 | lane b |
| 365670 | 789 | fn_365670 | manager? | caller pops | 2919e0 | - (data) | lane b |
| 365990 | 928 | fn_365990 | manager | caller pops | 3f6610,3f6730,3f6a80,3f6d00,824624 | 3661a0 | lane b |
| 365d40 | 1082 | fn_365d40 | manager | caller pops | 3f6610,3f6730,3f6a80,3f6d00,824624 | 3661a0 | lane b |
| 366180 | 24 | fn_366180 | manager | jmp/tail | - | 367800 | lane b |
| 3661a0 | 692 | fn_3661a0 | manager | caller pops | 824624 | 367800 | lane b |
| 366460 | 512 | fn_366460 | manager | callee pops 4 | 20deb5,824624 | 369960,369a30 | lane a |
| 366670 | 598 | fn_366670 | manager | caller pops | 20deb5,723ae0,824624 | 367800 | lane c |
| 366980 | 1418 | fn_366980 | manager | caller pops | 1411c0,824624,b52950 | 367800 | lane d |
| 366f10 | 154 | cmd vf4 | command | callee pops 4 | 3f76e0,3f7890 | - (data) | lane a |
| 366fc0 | 24 | HasSliceBorder | manager | caller pops | - | 367c20 | verified (q) |
| 366fe0 | 754 | fn_366fe0 | manager | callee pops 4 | - | 367c20 | lane a |
| 3672e0 | 1192 | fn_3672e0 | manager | caller pops | 1411c0,400fb0,7e1d90,824624,b52b20 | 367800 | lane e |
| 3677f0 | 6 | fn_3677f0 | manager? | caller pops | - | 244e30[v] | lane a |
| 367800 | 1041 | mgr vf5 | manager | caller pops | 20defb,20df51,824624,b51ed0,b52300 | - (data) | lane f |
| 367c20 | 4544 | fn_367c20 | manager | caller pops | 20defb,230120,2941e0,3f69e0,3f6a80,3f6aa0,b517a0,b517c0,b52e30 | 367800 | lane e |
| 368de0 | 49 | fn_368de0 | manager | callee pops 4 | - | 366670,367800,369a30,36b3e0 | lane a |
| 368e20 | 292 | fn_368e20 | manager | callee pops 0x10 | - | 364f40,366460,366670,369ae0,36b3e0 | lane a |
| 368f50 | 24 | SliceCount | manager | caller pops | - | 365990,365d40 | verified (q) |
| 368f70 | 38 | SliceCountF | manager | caller pops | - | 365990,365d40 | verified (q) |
| 368fa0 | 177 | SnapshotName | manager | caller pops | - | 36b3e0 | verified (q) |
| 369070 | 208 | fn_369070 | manager | callee pops 4 | - | 363250 | lane a |
| 3691a0 | 642 | fn_3691a0 | manager | caller pops | 14323f,3f69c0,3f6b10,b51440,b51550,b518d0,b52ce0,b52d00,b52d20 | 367800 | lane c |
| 369430 | 38 | fn_369430 | manager | caller pops | 3621a0 | 365990 | lane a |
| 369460 | 155 | fn_369460 | manager | caller pops | - | 366180 | lane a |
| 369500 | 6 | cmd vf5 | command | caller pops | - | - (data) | lane a |
| 36957d | 8 | mgr QueryInterface | manager | jmp/tail | - | - (data) | lane f |
| 3697f5 | 8 | mgr Release | manager | jmp/tail | - | - (data) | lane f |
| 369800 | 224 | ReleaseGenerationState | manager | caller pops | b518a0 | 367800,36c630[v] | verified (q) |
| 3698f0 | 110 | ReleaseGenerationServices | manager | caller pops | - | 367800,36c630[v] | verified (q) |
| 369960 | 194 | mgr vf6 | manager | callee pops 4 | 824624 | - (data) | lane b |
| 369a30 | 175 | mgr vf9 | manager | caller pops | 824624 | - (data) | lane b |
| 369ae0 | 468 | fn_369ae0 | manager | callee pops 4 | 824624 | 367800 | lane d |
| 369cc0 | 2592 | fn_369cc0 | manager | callee pops 8 | 1411c0,14147b,1d1370,1d4ab0,824624,b52950 | 369ae0 | lane d |
| 36a6f0 | 2999 | fn_36a6f0 | manager | callee pops 8 | 1411c0,14147b,1d1370,1d4ab0,824624,b52950 | 369ae0 | lane d |
| 36b2b0 | 297 | fn_36b2b0 | manager | caller pops | 1d1370 | 36a6f0 | lane a |
| 36b3e0 | 4373 | fn_36b3e0 | manager | callee pops 8 | 14323f,1c8a65,1c8abb,1c8b12,20defb,20df51,2574c0,824624,b38ef0,b52d30 | 367800 | lane f |
| 36c510 | 287 | fn_36c510 | manager | callee pops 4 | - | 367800 | lane a |
| 36c690 | 269 | fn_36c690 | manager | caller pops | 20defb | 367c20 | lane a |
| 36c7a0 | 494 | fn_36c7a0 | manager | caller pops | - | 367800 | lane a |
| 36d100 | 6 | fn_36d100 | manager? | caller pops | - | 244e30[v] | lane a |
| 825300 | 43 | __chkstk | lib | caller pops | - | 14aff[L],14e51[L],15ee9[L],26e29[L],26f5b[L],27251[L],464... | lib |
| 8281e0 | 346 | memset | lib | caller pops | - | 144dd4[L],14b360[L],14b490[L],14f6f0[v],152c50[L],152e90[... | lib |
| b401c0 | 213 | writer Construct | writer | caller pops | - | 366980,36b3e0 | verified (q) |
| b402a0 | 644 | writer Write | writer | callee pops 0x10 | - | b40540 | verified (q) |
| b40540 | 22 | writer WriteTop | writer | callee pops 0xc | - | 366980,36b3e0 | verified (q) |
| b40970 | 93 | writer SetCodecFormat | writer | caller pops | - | b402a0 | verified (q) |

The split, bottom-up. Each lane's callees within the path are in earlier lanes or the first batch.
- LT2b2a (5.5 KB, 23 functions): the leaves and near-leaves, listed in the row. Dependencies: the first batch only.
  - Recipe fit: 366fe0 (754 B, no callees), 36c690 and 369430 are recipe work.
  - Structure work: 36c7a0, 368e20, 36c510, 368de0, 369460 and 369070 read an object the manager reaches through
    +0x18 (slots 9/17/19/23/64/87 on it), which needs a fake and a layout before tests. 363120 / 363250 / 3632b0 /
    362950 walk the manager's containers (+0x140, +0x154, the +0x1bc map).
  - Risks: the five "manager?" owners; the command's Execute 0x366f10 calls the definitions' parse helpers
    0x3f76e0 / 0x3f7890, which LT2a did not verify.
- LT2b2b (6.2 KB): 0x363b90, 0x366180, 0x365670, 0x365990, 0x365d40, 0x3661a0, 0x364b60, 0x3654d0 and slots 6 / 9.
  - Dependencies: LT2b2a (0x363250, 0x3632b0, 0x369430, 0x366460, 0x368de0) and the raster helpers.
  - Fakes: FakeImage, plus slice-entry vectors.
  - Recipe fit: the slots (194 and 175 B).
  - Risks: 0x363b90 calls the 0xb544f0-0xb55570 family; 0x365670 has no code caller.
- LT2b2c (5.1 KB): 0x364170, 0x364cd0, slot 7 0x364f40, 0x366670, 0x3691a0.
  - Dependencies: LT2b2a (0x362950, 0x365410, 0x368e20, 0x368de0).
  - Fakes: a cTSSliceImposterCreator fake (new), sgfx resources, material handles (0xae88xx are verified).
  - Risks: original slice-creator callees.
  - LT2b2c callees (lane 261112c survey; "orig" = original, no status):
    - 0x3691a0 (642 B, slice level setup): ours 0x152b80, 0x177110, 0x1cbd79, 0x3f69c0 MinBottom, 0x3f6b10 MaxTop;
      orig 0x14323f (5 B thunk to GetServiceObject, already OriginalFunction in src); slice creator 0xb52d20 (9 B,
      name assign), 0xb52d00 / 0xb52ce0 (18 B each, two-float setters), 0xb518d0 (19 B, clears level containers),
      0xb51440 (263 B, adds a height), 0xb51550 (160 B, level range). The "customSliceHeights" service query's
      answer is unused and the service ref is used without a null check.
    - 0x366670 (598 B, unload lot resources): ours 0x141193, 0x148fb0, 0x197100, 0x20dde0, 0x368de0, 0x368e20; library
      vector/allocator; orig 0x20deb5 (43 B resource manager getter, OriginalFunction in src), 0x723ae0 (folded
      Release of the key-by-type filter; ours via cGZPersistResourceKeyFilterByType).
    - 0x364cd0 (616 B, apply definitions to the scene's objects): ours 0x1ae18d, 0x335a60, 0x362950, 0x365410; orig
      0x20df51 (30 B level service getter, OriginalFunction in src).
    - slot 7 0x364f40 (1218 B, load lot imposter resources): all ours (0x368e20, 0xb40560, 0xae6e60, 0xae7340,
      0x3f7e90, 0x3f8990, 0xaea7a0/0xaea7e0, 0x335a60, 0x362950) except 0x20deb5.
    - 0x364170 (1993 B, create materials): ours 0x176f00, 0x1ad6f7, 0x1ae18d, 0xae8820/0xae8870/0xae88a0, 0xae8900;
      library vector growth (0x255dd0, 0x299470, 0x29a350); orig 0x400fb0 (37 B greenhouse name, stood in by the
      render test), 0x7df930 (313 B world-lot query, lightMapTint choice), 0xb51c40 (651 B slice creator, appends
      slice materials).
    - All undone callees are slice-creator members, two getters and 0x7df930: stood in on both sides, none small and
      undone enough in the manager to join.
  - LT2b2c done (lane 261112c): 0x3691a0, 0x366670, 0x364cd0 verified in src/sg/cLotImposterManagerSetup.cpp, tests
    LotImposterSetup_SliceHeights / _Images / _Definitions (tests/sg_lot_imposter_setup.cpp). The slice creator members
    were cSliceImposterCreatorMember wrappers (OriginalFunction); since lane 261129n they are cTSSliceImposterCreator's
    own members, stood in by StandIn (lane D's ours too since lane 261130f, called directly). 0x364cd0's test
    fakes (iterators over a cycle of positions, faces with a counted virtual base, ApplyDefinition stood in by StandIn)
    suit slot 7 0x364f40 too. Left as LT2b2c2 (3.2 KB): slot 7 0x364f40 and 0x364170 (orig 0xb51c40, 0x7df930, 0x400fb0).
- LT2b2d (7.5 KB): 0x366980, 0x369ae0, 0x369cc0, 0x36a6f0.
  - Dependencies: the writer (done), LT2b2a (0x368e20, 0x36b2b0).
  - Fakes: the writer test's file / codec fakes; geometry callees 0x1d1370 / 0x1d4ab0 (original).
  - Risks: two bodies of 2.6 and 3 KB; split 0x369cc0 / 0x36a6f0 across two lanes if the first runs long.
- LT2b2d notes (lane 261112a, done). Callees of the four:
  - Original, no status then: 0xb52950 (175 B, thiscall ret 4: the slice creator's image by index; now
    cTSSliceImposterCreator::Image, ours since lane 261129n). Inlined, never called: 0x1d4ab0 (84 B, the shared QI helper:
    out cleared, slot 0 asked; GeometryFace) and 0xb52a00 (10 B, folded count: ImageCount, signed (end - begin) >> 2 at the
    creator's +0x34 / +0x38).
  - Ours: AddImposterDesc 0x36b2b0, OpenLotResource 0x368e20, cImposterImageWriter::Construct 0xb401c0 / WriteTop 0xb40540,
    appinit::CommonImplSlot4 0x1d0c00, cRZString::Sprintf 0x1ad6f7, GetDirectorFrameworkObject 0x1ae18d, GetCachedSlot23
    0x20dde0, cRZString's Construct / Destruct (our cImposterString and LocalString shapes).
  - Library: 0x1ba83a (std::string concatenation), 0x144402 (assign), 0x1603f0 (append), 0x1d1370 (the key vector's
    growth), 0x14135c (construct), 0x1411c0, 0x14147b (a thunk to _Tidy_deallocate); operator new / delete 0x824632 /
    0x824624.
  - Quirks: SaveByInstance asks m03c[4] (the terrain) slot 24 with no null check (ORIGINAL-BUG); every image member is re-read
    before its resource is taken; the roofs' slot 21 is tested on the whole word, the images' slot 24 on the low byte;
    WriteImages passes m080 to %sterrain.png / %sterrainLmap.png as an unused extra argument, and its canvas.png /
    roofs.png temporaries are gone before the write.
- LT2b2e (5.7 KB): 0x367c20 (4.5 KB, 27 callees) and 0x3672e0.
  - Dependencies: the raster helpers, 0x366fc0 / 0x366fe0 / 0x36c690 (LT2b2a).
  - Fakes: sgfx (render to texture, the viewer / camera fakes).
  - Risks: the largest body; structure work.
- LT2b2e callees (lane 261112b):
  - 0x3672e0 (the materials): ours 0x195720 (FreeBlock), 0x1ad6f7 (Sprintf); library 0x1ba83a, 0x1411c0, 0x824624,
    0x82a797. Original, no status, none the manager's: 0x400fb0 (37 B, cdecl, greenhouse kind to its preview name,
    the lot-item drawing family of LT2a2d), 0x7e1d90 (9 B, cdecl, roof kind == 15; cSunHeightMap already calls it),
    0xb52b20 (446 B, the slice creator's materials on the shape). All three stay OriginalFunction, stood in.
  - 0x367c20 (the render to texture): ours 0x148fb0, cMemBlockAsSurface 0x18d1e0 / 0x18d2c0 / 0x18d500,
    0x1a6db0, 0x1a7570, 0x1ae18d, 0x1dae60, 0x2109b0, FadeBorder 0x363490, PaintFrame 0x363680, 0x366fc0, 0x366fe0,
    ScaleImage 0x36c690, the slice record's 0x3f69e0 / 0x3f6a80 / 0x3f6aa0, the texture handle and manager
    0xae8280 / 0xae82b0 / 0xae8730 / 0xae8750. Original, no status: 0x20defb (43 B, the cached scene graph system
    getter; 53+ callers in src use it as OriginalFunction), 0x230120 (4 B shared_vf getter, inlined), library
    0x2941e0 (vector growth), and the slice creator's 0xb517a0 (26 B), 0xb517c0 (210 B, texture i rendered) and
    0xb52e30 (260 B, a named texture copied into an image). The slice creator's stay OriginalFunction, stood in.
  - Test notes: the render test's viewer fake is a 140-slot static vtable (arity per slot; 128 takes 5 arguments,
    136 seven, 130 / 131 two, 1 / 2 / 123 none). The m05c atlas vector is grown by the original's library growth, so
    its block is registered with AddRange. Re-reads are pinned by stood-in callees that change state: the
    FadeBorder stand-in raises m188, the image create changes the requested size.
- LT2b2f (5.4 KB): 0x36b3e0 (4.4 KB, about 50 callees, the writer's other caller) and slot 5 0x367800, which calls
  every lane above. The two 8-byte adjustor thunks 0x36957d / 0x3697f5 go with it.
  - Risks: last; the slot needs every callee ours or stood in.
- LT2b2c2 done (lane 261112d): slot 7 0x364f40 (LoadImposterScene) and 0x364170 (BuildMaterials) verified in
  src/sg/cLotImposterManagerSetup.cpp, tests LotImposterSetup_Scene (tests/sg_lot_imposter_scene.cpp) and
  LotImposterSetup_Materials (tests/sg_lot_imposter_materials.cpp). 0x364170 keeps 0xb51c40, 0x7df930 and 0x400fb0 as
  OriginalFunction, stood in by CodePatch; the greenhouse materials are the material manager's (cached slot-queried
  object, FindOrLoad / GetInfo slot 33 with a hidden result) clones renamed m080 + the greenhouse name, the handles
  AddMaterial(material, 2) after m074 is resized to m068's size.
- LT2b2f callees (lane 261112d, from the disassembly; sizes in bytes):
  - 0x36b3e0 (4373 B, thiscall). Original, no status: 0x20defb (43, the cached scene graph system getter), 0x1c8b12 (77),
    0x14323f (5, GetFrameworkThunk), 0xb52d30 (247, slice creator), 0xb38ef0 (27), 0x2574c0 (215, cRZString), 0x20df51
    (30), 0x1c8abb (87), 0x1c8a65 (86). Library: 0x1603f0 (append), 0x144402 (assign), 0x824e6f / 0x824dfb, 0x82a797.
    Ours (all verified): strings and files 0x141193, 0x1ad6f7, 0x1acd83, 0x1acd4f, 0x14116d, 0x144f5b, 0x144f2a,
    0x141eb3, 0x26be10, 0x1c882a, 0x1c7f30, 0x1c0eb2; scene graph textures 0xae82b0, 0xae8750, 0xae8730, 0xae8280,
    0xaf2450, 0xaf23f0; getters and refs 0x20dde0, 0x20de51, 0x1cbd79, 0x1dae60, 0x1d0c00, 0x148fb0; the image writer
    and world 0xb40540, 0xb401c0, 0x7e4680; the manager's 0x368fa0, 0x368e20, 0x368de0; surfaces and handles 0x18d500,
    0x18d2c0, 0x18d1e0, 0x18bf80.
  - 0x367800 Generate (1041 B, slot 5). Original, no status: 0x36b3e0 (above), 0xb52300 and 0xb51ed0 (slice creator),
    0x20df51, 0x20defb. Library: 0x20a730 (std tree), 0x14135c (std::string), 0x82a797. Ours: 0x20de51, 0x141193 and the
    manager's own 0x36c7a0, 0x36c510, 0x369ae0, 0x3698f0, 0x369800, 0x369590, 0x3691a0, 0x368de0, 0x367c20, 0x3672e0,
    0x366980, 0x366670, 0x3661a0, 0x366180, 0x3654d0, 0x364cd0, 0x364b60, 0x364940, 0x364170 (all verified).
  - The thunks 0x36957d / 0x3697f5 are `sub ecx, 4; jmp` to QueryInterface 0x369530 / Release 0x3697e0 (8 B each).
- LT2b2f done (lane 261112e): Snapshot 0x36b3e0 and Generate 0x367800 verified in src/sg/cLotImposterManager.cpp, tests
  LotImposter_Snapshot (tests/sg_lot_imposter_snapshot.cpp) and LotImposter_Generate
  (tests/sg_lot_imposter_generate.cpp).
  - The originals with no status above stay OriginalFunction, faked on both sides.
  - Generate sets the view to "neighbourhoodImposter" (only when it isn't already, and puts the old name back after).
    It sets partA's scale (slot 18) to 0.01 while generating and to 0.15 after, the walls to 2, the level to the level
    service's count, and shows the roofs. The generation steps run only when CurrentLotName gives a name; they start
    by clearing the heights map. The slice creator gets m138 (0xb52300) and m038's object (0xb51ed0). Then
    SaveImposter / WriteImages / Snapshot(false, empty dir) run by the m170 / m174 / m198 flags. Everything is
    restored, then ReleaseGenerationServices and ReleaseGenerationState.

## LT2b2a notes (lane 261111r)

LT2b2a notes (lane 261111r, 2026-11-11):
- The +0x18 object is the world database (nTSWorld::cIWorldDB, getter 0x20e0b2, src/world/cWorldDB.h), held while
  initialised. Slots used: 62 (a tile's elevation, given {x, y, level}), 64 (ground elevation at x, y), 81-84 (lot
  bounds), 87 (tile size), 88 / 89 (min / max level), 95 (wall height). The scout's "slots 9/17/19/23/64/87" mixed
  objects: 5 / 9 / 6 are the cached slot-23 service's (kind, lot, current lot), 4 / 8 / 19 the lot's (view, name
  string, name), 14 the view's (whether a side is shown), 17 the out string's.
- Owners: 0x3677f0 is the manager's class id (0x0bc4a38d), 0x36d100 cLotImposter's (0x4d892b0b), 0x369500 the
  definitions command's GetName ("objectImposter"). 0x363010 is not the manager's: it destroys a {ref, cDesignModes}
  pair and nothing calls it (dead). 0x363080 is the nTSUI::cScreenGrabber local destructor (caller 0x60de2d).
  0x362950 is cDesignModes' default constructor (both cMapStrings empty, +0x40 / +0x44 zeroed, a 0x50 head node
  from operator new, linked to itself, word 0x101 at +0xc, size 0).
- Conventions: 0x36c690 __cdecl (image, which); 0x368e20 __stdcall ret 0x10 (ecx unused; its second argument, a string
  0x366460 builds, is never read); 0x368de0 __stdcall ret 4; 0x366fe0 / 0x3632b0 / 0x36c510 / 0x366460 / 0x369070
  thiscall ret 4; 0x363120 / 0x363250 / 0x365410 thiscall ret 8.
- 0x369460 (IsFlat) reads tiles (0..w-1, 0..h-1) from the world's corner, not the lot's (ORIGINAL-BUG in src).
  0x366fe0 tests +0x199 where HasSliceBorder 0x366fc0 tests +0x19a. 0x36c690 multiplies channel first (a NaN
  channel's payload wins). 0x366460 re-reads the key list's {begin, end} (slot 7) three times per key.
- Left mapped for LT2b2b/c (no status entries):
  - 0x365410 (thiscall ret 8; called by 0x364cd0): when target->0x3f7f40(a) holds, true; else two cDesignModes
    built (0x362950), the first given `a` (0x3f5b80, result unused), the definitions (+0x18c) 0x3f83d0 maps the first
    into the second, then target->0x3f7c80(second) when that found it; both destroyed (0x335a60). Its four callees are
    design-mode code with no status (OriginalFunction until LT2a's file gets them). Goes with 0x362950 (a Construct in
    src/sg/cLotImposterDesignModes.h).
  - 0x364940, 0x36b2b0 and the command's Execute 0x366f10 (calls 0x3f7890 / 0x3f76e0) were not read: 0x364940 is a
    run of director-framework object calls (GetDirectorFrameworkObject, slots 0x80 / 0xa4 / 0xb4 / 0x178), 0x36b2b0
    the framework plus 0x1d1370 and the persist system's slot 17.
- Tests: tests/sg_lot_imposter_world.cpp (LotImposterManager_World, LotImposterManager_ClassIds),
  tests/sg_lot_imposter_slices.cpp (ImposterSlices_Scale / _Borders / _Place), tests/sg_lot_imposter_loading.cpp
  (LotImposterManager_Resources). The world-DB fake there (its own vtable, floats in st0) serves LT2b2b-f.

## LT2b2a/b notes (lane 261111s)

LT2b2a/b notes (lane 261111s, 2026-11-11):
- Done (7 verified, 1.72 KB):
  - 0x362950 (cDesignModes' constructor; thiscall);
  - 0x365410 ApplyDefinition (thiscall ret 8; its four design-mode callees 0x3f7f40 / 0x3f5b80 / 0x3f83d0 / 0x3f7c80
    stay OriginalFunction);
  - 0x364940 CreateGenerationServices (makes +0x38 and the four +0x3c members through the director framework's slot 3,
    then wires them: geometry AddPart 32, shape AddPart 41 with lod 0, shape-ref AddShape 94, tree AddChild 45);
  - 0x36b2b0 AddImposterDesc (cdecl; returns the low byte of the persist system's slot 16);
  - the definitions command's Execute 0x366f10 (two or six arguments to 0x3f7890 / 0x3f76e0; a cError is caught);
  - the manager's slots 6 LoadNamedLot 0x369960 and 9 LoadCurrentLot 0x369a30 (thiscall; both build a string and call
    0x366460).
- Tests: tests/sg_lot_imposter_services.cpp (LotImposterServices_Construct / _Apply / _Create / _Desc / _Command, a
  director-framework fake with per-class objects) and two more ops in LotImposterManager_Resources (_loading.cpp).
- Lane r's tests strengthened on the coordinator's request (no source change: the original does what ours does):
  - _world.cpp: the tile-size fake swaps the manager's world mid-call, and inputs where a double divide rounds
    differently.
  - _slices.cpp: a pixel fake shrinks +0x140's records and changes +0x150 mid-run.
  - _loading.cpp: slot 34 logs the caller's group word; the resources stand-in logs the live heap blocks.
  - _slices.cpp's Answer wrote four floats into GetPixelRGB's three-float buffer. The fourth landed on a register
    0x36c690 saved, and crashed some builds. It now writes three (a fixture correction).
- LT2b2b's remaining rows call much original code with no lane, so do those callees first (or stand in for them):
  - 0x363b90 (1.5 KB): the 0xb544f0-0xb55570 family (six functions), 0x2919e0, 0x362580, 0x144162, 0x14c5b0,
    0x7ddea0.
  - 0x366180 (24 B): 0x363b90 only.
  - 0x365670 (789 B): 0x2919e0.
  - 0x365990 / 0x365d40 (0.9 / 1.1 KB): the wall-slice record class 0x3f6610 / 0x3f6730 / 0x3f6a80 / 0x3f6d00 (LT2a's
    file; not done).
  - 0x3661a0 (692 B): 0x365990 and 0x365d40.
  - 0x364b60 (356 B): 0x401210 and 0x20df51.
  - 0x3654d0 (410 B): 0x400d60.
  A lane on the 0x3f66xx records, 0x400d60 / 0x401210 and 0x2919e0 would leave LT2b2b only the 0xb54xxx family to stand
  in for.

## LT2a2 scout (lane 261111t)

LT2a2 scout (lane 261111t, 2026-11-11). Every function of 0x3f5360-0x3f8a10 without a verified status, and the two
outside callees LT2b2b needs, by cluster (sizes from db/functions.jsonl; "lib" = std:: instantiation, the toolchain's):

| Cluster | RVAs (bytes) | Callers | Callees not ours | Row |
|---|---|---|---|---|
| Wall-slice record (0x50 bytes; vector<record> resize uses the lib 0x3f6470 / 0x3f65d0) | 0x3f6610 ctor (142), 0x3f66a0 segment init from a wall (144), 0x3f69c0 MinBottom (21), 0x3f6b10 MaxTop (21), 0x3f6a80 Height (27), 0x3f6a30 RowCount (73), 0x3f6e30 SameAngle (39), 0x3f69e0 Normal (75, sin/cos lib), 0x3f6aa0 Length (98, sqrt lib), 0x3f6b30 Begin from a wall (459), 0x3f6800 Extend by a neighbour (439), 0x3f6730 Build along a wall run (203), 0x3f6d00 Split into slices (302) | 0x365990, 0x365d40, 0x367c20, 0x3691a0, 0x3632b0 (ours) | none (GroundHeightAt 0x7e4680 / SegmentEndHeight 0x7e59c0 are ours) | LT2a2a |
| Definitions command's helpers (cImposterDefinition copies and its std::map) | 0x3f76e0 (417), 0x3f7890 (362), 0x3f7110 (404), 0x3f72b0 (188), 0x3f73b0 (116), 0x3f7430 (199), 0x3f7500 (466), 0x3f6e60 (200), 0x3f6f30 (73); probably lib: 0x3f6f80 (226, tree copy), 0x3f7080 (130, lower bound) | 0x366f10 (ours) | 0x37eeb0, 0x257860, 0x2a4cb0 | LT2a2a |
| ApplyDefinition's design-mode callees | 0x3f7a50 (190), 0x3f7b10 (357), 0x3f7c80 (523), 0x3f8300 (193), 0x3f83d0 (894), 0x3f7f40 (953), 0x3f5b80 (1902) | 0x365410 (ours), 0x335e50 (season manager) | 0x2b5d40, 0x37eeb0, 0x3ac300, 0x3ac3e0, 0x3ac840, 0x3f5220, 0x1603f0, 0x2567d0, 0x3354c0, 0x15dc50, 0x37ee60, 0x3a97f0, 0x20defb | LT2a2b (5 KB) |
| 0x401210's family | 0x401210 (893), 0x400fe0 (556), 0x401590 (508) | 0x364b60 | 0x3bc4d0 (448, 7 callers), world-lot 0x7f29a0 TileEdgeQuery (385, its own undone 0x7f26a0-0x7f4200 callees), 0x7f2b50 (36) | LT2a2c, after world-lot's 0x7f29a0 |
| 0x400d60 (draw one lot item by its kind +0x20 into a context) | 0x400d60 (500), 0x400350 (1324), 0x400880 (1237) and 17 callees 0x3f8bd0-0x3ffe20 (0.1-4.7 KB each, ~30 KB), 0x3feac0 (2659, also 0x6a5980's) | 0x3654d0 | 0x7f47b0-0x7f4b40, 0x800280, 0x800440, 0x6c4b50 | LT2a2d, its own campaign (several rows) |

Bottom-up order: LT2a2a (leaves only; unblocks LT2b2b's 0x365990 / 0x365d40 / 0x3661a0), LT2a2b, then LT2a2c and
LT2a2d whenever their outside callees are done; until then LT2b2b calls 0x400d60 and 0x401210 through
OriginalFunction.

## LT2a2a progress (lane 261111t)

LT2a2a progress (lane 261111t, 2026-11-11): the wall-slice record is done. cImposterSliceRecord and cImposterWallEnds
(src/sg/cImposterSliceRecord.*), all 13 functions (2.04 KB) verified and hooked at their RVAs, tests/sg_lot_imposter_records.cpp.
The wall graph's slots it calls: piece 5 SetMarked(bool), 21 Previous, 23 Next, 30 Angle (st0), 34 IsSkipped, 35 / 36
start / end vertex; vertex slot 5 its position (x, y, level). Notes for the callers' lanes:
- MSVC keeps a double result that comes from an st0-returning call on the x87 (Height's fsubr, Split's fdiv / fadd), so
  x87::Rounded on it is a no-op in our build and its "not rounded" mutants are equivalent; it stays for an SSE2 build.
- A ring of walls whose IsSkipped ignores the marks loops forever in Build (the original too): the test forces marks
  to count on rings.
LT2a2a and LT2a2b done (lane 261111u, 2026-11-11), both rows closed:
- The definitions command's helpers (src/sg/cLotImposterManager.cpp, tests/sg_lot_imposter_definitions.cpp):
  cImposterDefinition constructor 0x3f72b0, destructor 0x3f73b0, operator= 0x3f7430, AddEntry 0x3f7500, Find 0x3f8300;
  cImposterDefinitions Define 0x3f7890 (name, model) / 0x3f76e0 (name, a, b, model, c, d) and Map 0x3f83d0. Verified
  and hooked; Execute 0x366f10 and ApplyDefinition 0x365410 have no original_calls left.
- ApplyDefinition's design-mode callees (src/sg/cLotImposterDesignModes.cpp, tests/sg_lot_imposter_design.cpp):
  cDesignModes::LoadFromObject 0x3f5b80, cDesignModeNode::LoadForObject 0x3f7a50 / LoadByName 0x3f7b10 / Take 0x3f7c80 /
  SetFromObject 0x3f7f40. Verified and hooked. Still originals: AcceptObject 0x3a97f0 (SetFromObject), the parts
  builder 0x3ac300 / 0x3ac840 / 0x3ac3e0 (fastcall; LoadFromObject's slave joins), the scene graph system getter
  0x20defb (LoadByName). ORIGINAL-BUG: Take and SetFromObject empty and fill the node's design-mode data list without a
  null check (only the hold and release check it).
- Library by shape (MSVC std::map / std::string instantiations, our toolchain's; no status entry, never hooked):
  0x3f6e60, 0x3f6f30, 0x3f7110 (the definitions' map / string copies), 0x3f6f80 (tree copy), 0x3f7080 (lower bound),
  0x37eeb0, 0x2a4cb0, 0x3354c0, 0x37ee60, 0x2567d0, 0x15dc50, 0x148bb0, 0x3f5220.

## LT2a2d scout (lane 261129j)

LT2a2d scout (lane 261129j, 2026-11-29): the lot imposter's roofs. 0x400d60 (500 B, __cdecl (roof object, mesh,
group name), caller 0x3654d0 DrawRoofs, ours, through OriginalFunction) draws one nTSWorld::tRoofObject as a plain
low-poly shell into the imposter's cIIndexedMeshBuilder: Reset(true), SetTransform (identity, translation z = the
ground height at the roof's first corner + 0.275), SetGroupName(name), then a switch on the roof kind (+0x20) to one
shape writer, then SetTransform back to identity and Finish. Each writer is a free __cdecl `void (const tRoofObject *,
cIIndexedMeshBuilder *)` (0x3feac0 aside), called only from 0x400d60 (0x3feac0 also from 0x6a5980). Every writer
first reads the footprint (GetMinX / GetMaxX / GetMinY / GetMaxY, ours), takes the pitch (+0x28) and RoofEavesDrop
0x800440 (ours), adds positions (z -0.5 at the eaves), normals (components 0 / +-0.70710677 / 0.70710677), then one
group per face (MarkUnknown, position / normal indices, CommitGroup; the last commit a tail jump). No texture
coordinates except 0x3feac0's. The orientation byte +0x25 picks the ridge direction (set: along x, the slopes face -y /
+y); the half roofs' high side is +0x26 / +0x27.

| RVA | Size | What it is (kind) | Callees inside the cluster | Outside callees | Lane |
|---|---|---|---|---|---|
| 0x3fc400 | 1196 | DrawGable (3, 4): six points, two slopes | - | footprint, 0x800440 | L1 |
| 0x3fc930 | 1122 | DrawHalfGable (1): one slope, high side by +0x25 and +0x26 / +0x27 | - | footprint, 0x800440 | L1 |
| 0x3ff530 | 1103 | DrawMansard (6): a 3.5-inset flat top at z 3; nothing if a side is under 1 | - | footprint | L1 |
| 0x3fe400 | 1720 | DrawHipped (5): two ridge points, two triangles and two slopes (one branch adds a magenta colour) | - | footprint, 0x800440 | L1 |
| 0x3fc8b0 | 119 | DrawFlat (0xf): 0x3feac0 on the footprint | 0x3feac0 | footprint | L2 |
| 0x3feac0 | 2659 | DrawFlatBox (mesh, x0, y0, x1, y1): a gable at z 0, ridge along the longer side, mesh slots 9-11, 28, 29, 35-37 (texture coordinates) | - | none (also 0x6a5980's) | L2 |
| 0x3f8bd0 | 888 | DrawConical (7): a 32-sided cone and floor | - | footprint, sqrt / sin / cos (CRT) | L2 |
| 0x3fdfe0 | 1048 | DrawDome (8): nine rings of 32; ORIGINAL-BUG, its floor fans from point 256 (the pole), not 288 | - | footprint, sqrt / sin / cos (CRT) | L2 |
| 0x3ff980 | 1180 | DrawOctogonal (9, 0x16): an eight-sided pyramid sized from the x extent alone | - | footprint, sqrt / floor (CRT) | L2 |
| 0x3fcda0 | 4669 | DrawHalfHipped (2): uses the roof's slots 0 / 1 (vertex counts); long ridge along the cut, or a short one from its middle | - | footprint, 0x800440 | L3 |
| 0x3f94a0 | 1075 | DrawDiagonalHalfGable (0xd): new cDiagonalHalfGableRoofType 0x7f4950 (type 0xd), AddRef, its (unused) vertex counts, one quad, Release; sized delete 0xd8 on a constructor throw | - | 0x7f4950, 0x800440, operator new | L3 |
| 0x3f8f50 | 1347 | DrawDiagonalGable (0xa, 0xb): new cDiagonalGableRoofType 0x7f47b0, AddRef / Release | - | 0x7f47b0, 0x800440, operator new | L4 |
| 0x3faa20 | 1921 | DrawDiagonalHipped (0xc): new 0x7f4b40 | - | 0x7f4b40, 0x800440, operator new | L4 |
| 0x3f98e0 | 4403 | DrawDiagonalHalfHipped (0xe): new 0x7f4af0 | - | 0x7f4af0, 0x800440, operator new | L4 |
| 0x400880 | 1237 | DrawPagodaHipped (0x10) | - | GetServiceObject, GZServiceString, FreeStringBuffer, 0x800280, new[] / delete[] | L5 |
| 0x3ffe20 | 1313 | DrawPagodaGable (0x11) | - | as 0x400880 | L5 |
| 0x400350 | 1324 | DrawPagodaHalfGable (0x12) | - | as 0x400880 | L5 |
| 0x3fbeb0 | 1348 | DrawDiagPagodaHipped (0x13) | - | as 0x400880, new 0x7f4b40, 0x800440 | L5 |
| 0x3fb1b0 | 1593 | DrawDiagPagodaGable (0x14) | - | as 0x400880, new 0x7f47b0, 0x800440 | L5 |
| 0x3fb7f0 | 1723 | DrawDiagPagodaHalfGable (0x15) | - | as 0x400880, new 0x7f4950, 0x800440 | L5 |
| 0x400d60 | 500 | DrawRoof: the switch above | all of the above | 0x3654d0's ground height, mesh slots 0 / 1 / 2 / 27 | L6 |

Plan (leaves first, 5 KB+ each): L1 the four plain shells (5.1 KB, done by lane 261129j: `src/sg/RoofImposterMesh.cpp`,
status group RoofImposterMesh, tests `tests/sg_roof_imposter_{mesh,round,diagonal,pagoda}.cpp` by family over the
shared fixture `tests/sg_roof_imposter_fx.h` (split by lane 261130a); the mesh is called through the named
cIIndexedMeshBuilder methods since 261130a settled the cConnectionChangedEvent clash); L2 flat with 0x3feac0, conical,
dome, octagonal (6.9 KB) and L3 the two half-hipped-like ones (5.7 KB), both done by lane 261129k in the same files
(the diagonal's test stands in for operator new and the 0x7f4950 constructor with CodePatch, so the type's block is a
static the test reads back; L4 can reuse that); L4 the three diagonals (7.7 KB; the world-roof
diagonal types they construct are already ours); L5 the six pagodas (8.5 KB, L4 and L5 both done by lane 261129l; that lane
also split the writers by family: the shared slots, faces, footprint and diagonal type in the internal header
`src/sg/RoofImposterMeshParts.h`, the plain shells in `RoofImposterMesh.cpp`, the round ones in `RoofImposterMeshRound.cpp`,
the diagonals in `RoofImposterMeshDiagonal.cpp` and the pagodas in `RoofImposterMeshPagoda.cpp`). The pagodas read
"pagodaSlopeControlX" / "Y" through GetServiceObject's slot 5 (class 0x0ac1887e, iid 0x4bb0d269) and the property set's
slot 9; the test stands in for 0x14323f with a fake framework and settings, and for new[] (0x8252b1 and its 0x824632
target) with a pool. Two original bugs are kept: a throw from slot 5 after it stored the reference leaks it (a later
throw releases it), and the heights and curve buffers leak on any throw; the diagonal half gable never draws its lowest
band. L6 0x400d60 itself, done by lane 261129m (`src/sg/RoofImposterMeshDraw.cpp`, `nTSSG::ImposterRoof::DrawRoof`,
test `tests/sg_roof_imposter_draw.cpp` with every writer stood in): in effect through its only caller DrawRoofs, whose
original_calls entry is gone, and trapped. The lift is computed in float (ground height + 0.275f); kinds outside 1-0x16
(0 included) draw nothing between the two transforms. LT2a2d is closed.

## LT2a2c done (lane 261129m)

LT2a2c done (lane 261129m, 2026-11-29): the awning parts, `nTSSG::cAwningImposter` (src/sg/cAwningImposter.{h,cpp}; the
object is PlaceObjectImposters' 4-byte local, mNode the scene node). Place 0x401210 (thiscall, ret 0xc, bool), PlacePosts
0x400fe0 (thiscall, ret 0xc) and LoadShapes 0x401590 (cdecl, bool); tests cAwningImposter_LoadShapes / _PlacePosts /
_Place in tests/sg_awning_imposter.cpp. All three in effect through PlaceObjectImposters (ours), whose original_calls
entry is gone; 0x7f2b50 (kind and turns) and world-lot's TileEdgeQuery 0x7f29a0 stay OriginalFunction calls.
- LoadShapes: the catalog's awning by pair->first (globals slot 16, catalog slot 61), its model name for the kind (slot
  25) and pole name (slot 26), each + "LOD90" ("%s%s"), each non-null name through the SG system's FindModel (slot 23:
  iid 0x4512dd13, sixth argument the product's face-2 slot-18 word, asked afresh per lookup), pole first; answers both
  found. A null name leaves its out word as it was.
- Place: the kind slot is the `node` argument's, so 0x7f2b50 not writing (index 40 and up) leaves the node's address as
  the kind, and the turns unset (stack garbage in the original, zero in ours: an output the original does not determine;
  the test's fake writes the turns always). Kind 9 with edge points becomes 10 (no posts); kinds 5 / 8 / 9 get posts.
  The rotation is float(turns / 2) quarter turns about z. ORIGINAL-BUG: neither the new shape-ref node nor mNode is
  checked before use (a null node whose models load crashes both).
- PlacePosts: per edge point a shape-ref node with the pole's first shape, then the point's ground height, the upright
  transform, added to mNode (re-read each point). The edge block is freed through ServiceBlockVector::FreeBlock (the
  original Place frees it inline through the allocator service's slot 4, which forwards to the same RZMemory::Free; the
  test stands in for RZMemory::Free and the service's slot 4 with one logging function).

## LT2 0xb5 cluster scout (lane 261129m)

Scout (lane 261129m, 2026-11-29) of 0xb50a70-0xb55800 (67 functions, 19.4 KB; two library rows, 0xb50c90 and 0xb51280,
and the two verified deleting destructors 0xb51410 / 0xb54680 excluded) plus the texture-atlas vector 0x3621a0 /
0x3625f0 / 0x362840. Two classes, each with its STL instantiations next to it:
- `cTSSliceImposterCreator` (0x88, vtable 0xe85fec, one slot: the deleting destructor; constructor 0xb51100, destructor
  0xb51300; the manager's +0xb0 member): 0xb50a70-0xb52f40. +4 the name (a cRZString
  set through its slot 4), +0x24 the level texture size, +0x28 the per-level images, +0x34 the slice images (vector of
  pointers), +0x40 / +0x48 the origin and extent pairs, +0x50 a vector<float> of slice heights (rebuilt from the set),
  +0x5c a set of {height, tolerance} (constructor 0xb510d0 clamps the tolerance to >= 0; order 0xb513e0: a is below b
  by more than the larger tolerance), +0x60 the level count, +0x6c the half-gap limit (0xb52a10 / 0xb52a90: slice i's
  lower / upper bound, the height -/+ min(half the gap to the neighbour, +0x6c)).
- `cTSDelauneyMesh` (0x7c: the deleting destructor frees 0x7c, and the four uv sets end there; vtable 0xe86084, one slot: the deleting destructor; constructor 0xb544f0, destructor
  0xb545f0; cLotImposterManager.cpp's TerrainMesh): 0xb53220-0xb55800. +4 a vector<Vec3> (the points, 12-byte
  elements; after Triangulate the vertex array), +0x10 a set<Vec3> ordered by x then y (0xb54650, plain float compares:
  equal x falls to y, y equal counts as not less), +0x18 a list of 24-byte triangles (three vertex indices, then the
  circumcircle centre x, y and squared radius: 0xb54e80 is "point strictly inside"; 0xb545d0 the constructor, the
  radius word zeroed), +0x1c its size, +0x20 the triangulated flag (the folded getter 0x46a260), +0x24 a BoundBox
  (Extend 0x19d4a0, ours), +0x3c.. four uv sets (scale pair, then offset) for Emit's channels 0-3. AddPoint 0xb546a0:
  after a triangulation the vertex array goes back into the set first; a new point goes into the set unless already
  there. Triangulate 0xb54d10: the set copied into the vector (0xb53430), the super triangle (0xb55250), each point
  inserted (0xb54870: the triangles whose circumcircle holds it removed, their edge vertices sorted by angle around it,
  0xb54250, and fanned), triangles touching the super triangle's three vertices dropped, those three popped. Emit
  0xb55570: per vertex the position (builder slot 9), uv channels by the flags (slot 11), a +z normal (slot 10), then per
  triangle slots 28 / 34 / 29.

The angular sort: std::sort of vertex indices with a comparator {const vector<Vec3> *points; Vec3 centre} passed by
address (whole-program code; the indices are checked through vector::at, 0x1ef450 being its throw). 0xb54ec0 (ret 8)
subtracts the centre from both points and compares the xy differences through 0xb54f80: the quadrant (0xb55430: 1-4
counter-clockwise from +x, 0 the origin) first, then the cross product's sign, then |x|.

Lane A done (lane 261129m): src/sg/cTSDelauneyMesh.{h,cpp} hold the class's layout (indices are int32_t: the largest
index compares signed, the at() checks unsigned), its parts and the STL pieces above (through MSVC 14.40's templates, as
NameValueTableSort), with the deleting destructor moved in from src/misc/DeletingDestructors.cpp; tests
tests/sg_delauney_mesh_parts.cpp. 0xb51000 is one body for this class's set<int> and the slice creator's set of
SliceHeight records (4-byte copies of the height word: lane C's 0xb50a70 calls it): ours is hooked and serves both.

Lane B done (lane 261129n): cTSDelauneyMesh finished in src/sg/cTSDelauneyMesh.{h,cpp}; TerrainMesh in
cLotImposterManager.cpp builds it directly (no OriginalFunction calls into the 0xb544f0 family left).

Lane C done (lane 261129n): src/sg/cTSSliceImposterCreator.{h,cpp} hold the class (the manager's +0xb0 member is now
the real class, its real constructor and destructor running in the manager's tests), its SliceHeight set and heights
vector, the level-record vector, the getters and setters and the deleting destructor (moved in from
src/misc/DeletingDestructors.cpp); tests tests/sg_slice_imposter_creator.cpp, and the manager's tests stand in for
the members. Neither constructor sets the origin and extent pairs (the manager sets them before use). Lane D's five
members were then still originals (done since: below).
SliceBottom and SliceTop return the x87 height less / plus the margin unrounded (a double that is not a float); MSVC
14.40 compiles a `static_cast<float>` on that return to the same fsub/fadd, so only a stored float rounds it.

Lane D done (lane 261130f): the five rendering members, PagePool::Place, Compose, ConvertImage, LoadTextureImage,
SurfaceToImage and the atlas vector's three helpers are in src/sg/cTSSliceImposterCreator.{h,cpp}, hooked, written
with named interface calls; the manager calls them directly (forwarders, original_calls and CodePatch stand-ins gone).
0x2b5710 is std::vector resize (library, not hooked). Tests: tests/sg_slice_imposter_render.cpp. Facts found:
- Compose rounds with the 1.5 * 2^23 bit trick, then steps back one when it missed a whole value: floor / ceil exactly
  for products under 2^22.
- SetSize reads FindOccupiedTiles' answer, which returns early without clearing when a level image's pitch is not
  size * 4; the prior call's tiles then stand, and Compose reads past the image (original and ours alike). Only padded
  level images reach it (the game's level images are unpadded).
- ConvertImage's Init test is inverted (`if (Init(...)) return false`, an `ORIGINAL-BUG:`): a buffer of another size
  that re-initialises gives false unfilled; one whose Init fails goes on to the lock and copy.
- Nothing writes mSmooth (+0x70) or mAlphaThreshold (+0x74) (constructed false / 0); AddMaterials' properties for
  them are unreachable in game, tested with planted values.

| RVA | size | what it is | callees inside the cluster | lane |
|---|---|---|---|---|
| 0xb54650 | 43 | PointLess (x, then y) | | A |
| 0xb53840 | 83 | set<Vec3>::_Find_lower_bound | 0xb54650 | A |
| 0xb53620 | 543 | set<Vec3>::_Find_hint | 0xb53840, 0xb54650 | A |
| 0xb54480 | 106 | copy set<Vec3> range to Vec3* | | A |
| 0xb53430 | 480 | vector<Vec3>::_Assign_counted_range from the set | 0xb54480 | A |
| 0xb51000 | 102 | copy set range of 4-byte keys to a 4-byte array | | A |
| 0xb53290 | 410 | vector<int>::_Assign_counted_range from a set<int> | 0xb51000 | A |
| 0xb55800 | 135 | list<Triangle>::emplace_back | | A |
| 0xb545d0 | 32 | Triangle constructor | | A |
| 0xb54e80 | 49 | Triangle: point inside the circumcircle | | A |
| 0xb55410 | 32 | Triangle: largest vertex index | | A |
| 0xb55480 | 33 | mesh vertex count (vector size, or the set's when the vector is empty) | | A |
| 0xb55430 | 76 | quadrant of a 2D vector | | A |
| 0xb54f80 | 128 | angular compare of two 2D vectors | 0xb55430 | A |
| 0xb54ec0 | 181 | angular compare about a centre | 0xb54f80 | A |
| 0xb538a0 | 529 | the sort's _Guess_median | 0xb54ec0 | A |
| 0xb53c60 | 1085 | the sort's _Partition_by_median_guess | 0xb538a0, 0xb54ec0 | A |
| 0xb540a0 | 422 | the sort's _Pop_heap_hole_by_index | 0xb54ec0 | A |
| 0xb53ac0 | 412 | the sort's _Make_heap | 0xb54ec0 | A |
| 0xb54250 | 550 | the sort's _Sort_unchecked | 0xb53ac0, 0xb53c60, 0xb540a0, 0xb54ec0 | A |
| 0xb53220 | 111 | the sort's comparator (std::_Ref_fn<AngleLess>: at(b), at(a), then 0xb54ec0 < 0) | 0xb54ec0 | A |
| 0xb544f0 | 217 | cTSDelauneyMesh constructor | | B |
| 0xb545f0 | 82 | cTSDelauneyMesh destructor | | B |
| 0xb546a0 | 455 | AddPoint | 0xb53620, 0xb53840, 0xb54650 | B |
| 0xb55000 | 584 | triangle circumcircle (degenerate: false) | | B |
| 0xb55250 | 439 | super triangle | 0xb545d0, 0xb55000, 0xb55480, 0xb55800 | B |
| 0xb54870 | 1177 | insert one point (Bowyer-Watson step) | 0xb53290, 0xb54250, 0xb545d0, 0xb54e80, 0xb55000 | B |
| 0xb54d10 | 355 | Triangulate | 0xb53430, 0xb54870, 0xb55250, 0xb55410, 0xb55480 | B |
| 0xb554b0 | 113 | (not in the dossier; mesh, by its this type) | | B |
| 0xb55530 | 56 | SetUv | | B |
| 0xb55570 | 652 | Emit | 0xb55480 | B |
| 0xb510d0 | 41 | SliceHeight constructor | | C |
| 0xb513e0 | 40 | SliceHeight order | | C |
| 0xb51440 | 263 | AddSliceHeight (set insert) | 0xb510d0, 0xb513e0 | C |
| 0xb51550 | 160 | AddSliceHeightRange | 0xb51440 | C |
| 0xb50a70 | 410 | vector<float>::_Assign_counted_range from the set | 0xb51000 | C |
| 0xb52b10 | 16 | heights vector matches the level count | | C |
| 0xb518f0 | 127 | heights vector rebuilt from the set when stale | 0xb50a70, 0xb52b10 | C |
| 0xb52a80 | 13 | slice height i | | C |
| 0xb52a10 / 0xb52a90 | 109 / 117 | slice i's lower / upper bound | 0xb52a80 | C |
| 0xb51240 | 51 | 24-byte level record constructor | | C |
| 0xb50c10 / 0xb51070 / 0xb50df0 | 113 / 91 / 520 | vector<level record> destroy range / value-construct n / resize | | C |
| 0xb51100 / 0xb51300 | 308 / 193 | constructor / destructor | | C |
| 0xb517a0 / 0xb518a0 / 0xb518d0 | 26 / 39 / 19 | PrepareLevels / Release / ClearSliceHeights | | C |
| 0xb52ce0 / 0xb52d00 / 0xb52d20 | 18 / 18 / 9 | SetExtent / SetOrigin / SetName | | C |
| 0xb52950 | 175 | slice image getter | | C |
| 0xb52810 | 310 | (vector<8-byte> fill; read with lane C) | | C |
| 0x3621a0 / 0x362840 / 0x3625f0 | 185 / 112 / 538 | vector<cTextureAtlas> destroy range / value-construct n / resize | | D |
| 0xb515f0 | 419 | PagePool::Place (a tile placed in the first page with room) | 0x3621a0, 0x3625f0, 0x362840 | D |
| 0xb52d30 | 247 | ConvertImage (an image level into a buffer) | | D |
| 0xb52f40 / 0xb52e30 | 732 / 260 | SurfaceToImage / LoadTextureImage | 0xb52f40 | D |
| 0xb51970 | 705 | Compose (a source rectangle into a target's, border repeated) | | D |
| 0xb52300 | 1289 | SetSize (levels cut into tiles onto slice pages) | 0xb50df0, 0xb51070, 0xb51240, 0xb515f0, 0xb518f0, 0xb51970, 0xb52810 | D |
| 0xb51ed0 | 1059 | SetTarget (the quads into a mesh builder) | 0xb52a80 | D |
| 0xb517c0 | 210 | RenderLevel | 0xb52a10, 0xb52a90 | D |
| 0xb51c40 | 651 | AddMaterials | | D |
| 0xb52b20 | 446 | AssignMaterials | | D |

Plan (bottom-up; each lane 5 KB+): A, the mesh's containers and angular sort (5.4 KB; leaves, STL instantiations
forwarding to our STL with the game's comparators, as NameValueTableSort; lane 261129m); B, cTSDelauneyMesh itself
(4.5 KB with the class finished; TerrainMesh in cLotImposterManager.cpp switches to it, closing the 0xb544f0 family's
OriginalFunction calls and the terrain test's CodePatches); C + D, cTSSliceImposterCreator (C 3.8 KB of leaves,
containers and the constructor / destructor, D 7 KB of rendering; run C with B if B comes out small, D after the
texture-atlas vector). All four done (D: lane 261130f).

## LT2c scout (lane 261112f)

LT2c scout (lane 261112f, 2026-11-12; the row is split into LT2c1-LT2c4 in `ntssg-rows.md`'s table).
- Owner check: every function in 0x2add00-0x2b35f0 is the display's (57 functions with 0x3bbbc0 and 0x29b940, 23.3 KB;
  the queue's 43 executed ones are 21.0 KB). Confirmed by callers: 0x29b940 is the map entry's destructor (called only
  from the display's erase / insert / AddLot / RemoveLot), 0x3bbbc0 is called only from 0x2af4d0 / 0x2b1b40. Not the
  display's: 0x2b1fb0 (a CountedRef refresh helper, also called from 0xa92b20; leave it with its LT2c3 caller and check
  0xa92b20's owner there). Dead: 0x2ae170 (a map destructor instantiation, no reference in the image; no entry).
- Layout (0x60, factory 0x2b0f50 stored by cDllCOMDirector's constructor 0x244e30 (ours), class id 0x2b0fb0 answers
  0x8c360cf7): cRZUnknown at +0 (vtable 0xdb38e0: QI 0x2b2090, AddRef/Release shared, deleting dtor 0x2ae440), the
  cILotImposterDisplay face at +8 (vtable 0xdb38fc, 13 slots, slots 3-12 below; iid 0x6c360cec), cIGZMessageTarget2 at
  +0xc (vtable 0xdb3934, DoMessage; iid 0x452294aa). +0x10 bool initialised (slot 3 sets, slot 4 clears); +0x14 and
  +0x1c two std::map<int, LotEntry> with GZServiceAllocator (node 0x54: allocate 0x2b3560, _Buynode 0x2add00, insert
  0x2aded0, _Erase 0x2ade50); +0x14 is the lots by id, +0x1c the second map slot 10 hands out (begin pointer and count);
  +0x24 bool (1) whether the +0x50 object is in the state service (slot 7 sets it); +0x28 std::set<uint32_t> message
  ids (0xae, 0xaf, 0xb1, 0xb9, 0x6c363981, 0x4c4cccec, 0x6ce2f90b, 0x52001524, 0xa6, 0xa4, 0xb23b7d66, 0xb23b7d6f,
  0x522ced95); +0x30 / +0x34 the grid's highest x / y (not set by the constructor); +0x38 the current mode 0x2b17c0 /
  0x2b1810 compare; +0x3c byte 0, +0x3d byte 1; +0x40 float and +0x44 int (slots 5 / 6, from the current lot); +0x48
  0x9c4 (the prop fade distance squared, message 0x6fbda451 "neighborhoodPropFadeDistance"); +0x4c-+0x5c five counted
  interface pointers (+0x54 the neighbourhood from the cached singleton's slot 6, +0x58 the terrain-ish object 0x2b1040
  calls slot 23 on, +0x50 the object added to / removed from the state service's slot 33 part). LotEntry (0x40 at node
  +0x14): six counted pointers, int, int, two bytes, int, three bytes, four ints, two bytes; destructor 0x29b940,
  operator= 0x2ae2d0 (member-wise, so padding is never copied).
- Reach: everything ran in the reference set (hood-load and lot-load rounds; slots 8 / 9 every round) except 0x2ae2d0,
  0x2af4b0, 0x2b0f50, 0x2b0fb0, slot 11 0x2b0fc0, 0x2b1140, 0x2b17c0's callee chain, 0x2b1ec0, 0x2b1fb0, 0x2b25a0,
  0x2b26d0, 0x2b2700.
- Callees not ours (direct, no status): 0x211da3 (state service getter, 43), 0x14323f (framework thunk, 5, not hookable),
  0xb39000 (27), 0x2227e2 (210), 0x29a4a0 (289), 0x3bbb30 (132), 0x9c5df3 (ini, 106), 0x19d340 (75), 0x2a4ef0 (277):
  1.2 KB. Everything else direct is ours (SGUtilities, cRZString, IniFile / cRZFile, Singleton_20ddfb) or library (the
  int-tree iterator / find / lower bound, libm sin / cos / sqrt / pow). The weight is in virtual calls: the
  neighbourhood (+0x54: slots 54 / 55 / 57), lots (slots 4, 15-19, 23, 32, 36), scene-graph nodes (slots 46, 77, 0x134),
  the state service's renderer (slots 8 / 10 / 17 / 31), the terrain (+0x58 slot 23); all fakes.

| RVA | bytes | name (working) | does | sub-row |
|---|---|---|---|---|
| 2adfa0 | 456 | constructor | layout above; the 13 message ids | 1 |
| 2ae1d0 | 251 | destructor | Shutdown (slot 4), the five pointers released, the set, both maps erased and their heads freed | 1 |
| 2ae440 | 32 | deleting destructor | | 1 |
| 2b0f50 | 85 | factory | operator new 0x60, constructor, the +8 face | 1 |
| 2b0fb0 | 6 | ClassId | 0x8c360cf7 | 1 |
| 2b2090 | 75 | QueryInterface | +0xc for 0x452294aa, +8 for 0x6c360cec, else cRZUnknown's; thunks 0x2b20db / 0x2b20e3 | 1 |
| 2ade50 | 123 | map _Erase | reached from the destructor and Clear only | 1 (callers) |
| 29b940 | 155 | LotEntry::~LotEntry | releases the six pointers, last first | 1 |
| 2ae2d0 | 361 | LotEntry::operator= | | 1 (callers) |
| 2b0fc0 | 92 | slot 11 GetLot | the lot entry copied out by id | 1 |
| 2b1020 | 24 | slot 10 | the +0x1c map's head and count | 1 |
| 2b2be0 | 64 | slot 12 | lot node filter: kind 7 / 9 / 10 or not flag 0x10 | 1 |
| 2b2790 | 66 | slot 7 SetShown | +0x24, the +0x50 object added to / removed from the state service | 1 |
| 2b2020 | 99 | slot 8 | the scene-graph system's slot 33 part's slot 18 to the face's slot 9 | 1 |
| 2b2c20 | 212 | slot 4 Shutdown | messages unregistered, Clear, three pointers released, the 0xac1887e service told | 1 |
| 2b24c0 | 216 | Clear | +0x50 removed, every lot's node detached (slot 46), both maps emptied | 1 |
| 2b26d0 | 42 | entry DropModel | the entry's +0x14 pointer: slot 4 (1), released | 1 |
| 2b1a70 | 36 | InGrid | 0 <= x <= +0x30 and 0 <= y <= +0x34 | 1 |
| 2b2d00 | 129 | RotateOffset | offset rotated by quadrant 0-3 | 1 |
| 2b34c0 | 95 | entry Lower | the entry's +4 position read (slot 53), z lowered, put on +8 (slot 63) | 1 |
| 2af4b0 | 25 | HasLayer | slot 28 with a name, not -1 | 1 |
| 2b1040 | 253 | MarkTiles | the rectangle's tiles to the terrain (+0x58 slot 23), twice each | 1 |
| 2b1aa0 | 139 | LotFootprint | the lot's size / origin by its rotation | 1 |
| 2b1860 | 524 | slot 3 Init | tunables, the services, messages registered, "neighborhoodPropFadeDistance" | 2 |
| 2b20f0 | 968 | ReadTunables | "ImposterDisplayTunables" ini (ZOffset ...): file I/O, stand-ins needed | 2 |
| 2b1140 | 807 | entry fade | lot node fade (slot 14 with 1.5f) | 2 |
| 2b1480 | 809 | entry fade 2 | as 0x2b1140 with a lot argument | 2 |
| 2b17c0 | 72 | SetMode | +0x38, every lot through 0x2b1140 | 2 |
| 2b1810 | 76 | SetMode2 | +0x38, every lot through 0x2b1480 | 2 |
| 2b0d30 | 535 | ShapeColor | "ShapeColor" on the lot's shape nodes (0xa516cd10 filter) | 2 |
| 2b3040 | 1142 | slot 9 Update | camera distance per lot, fade (pow), 0x2b0d30 | 2 |
| 2af160 | 228 | NameImposter | "%s_imposter", "isImposter" | 2 |
| 2b1c70 | 584 | PlaceOnGrid | footprint corners through 0x2b2d00 | 2 |
| 3bbbc0 | 865 | LoadImposterNode | a resource's scene: Props / Shade layers, 0x2a4ef0 | 3 |
| 2b1b40 | 303 | LoadLotNode | 0x3bbbc0 on the lot's resource | 3 |
| 2af4d0 | 2707 | BuildLot | the lot's imposter scene, "LotData" / "LotId", "WeatherLight", "Practical" | 3 |
| 2aff70 | 2330 | BuildTerrain | the lot's terrain ("terrain", 0x5b830781 / 0x3b83078b) | 3 |
| 2b1fb0 | 68 | ref refresh | (shared with 0xa92b20) | 3 |
| 2b2da0 | 667 | AttachTerrain | 0x2aff70, 0x2af160, 0x2b1c70 | 4 |
| 2b27e0 | 1001 | PlaceLot | position from the lot's rotation (sin / cos / sqrt), 0x2b2da0 | 4 |
| 2aeb80 | 1504 | RefreshLot | the entry's model and bounds (0xae7d00) | 4 |
| 2ae460 | 1819 | AddLot | BuildLot, insert, PlaceLot, RefreshLot | 4 |
| 2add00 / 2aded0 / 2b3560 | 670 | map _Buynode / insert / allocate | reached only from AddLot and the constructor | 4 (callers) |
| 2af250 / 2af430 | 593 | slots 6 / 5 bodies | the current lot / every lot (AddLot) | 4 |
| 2b2000 / 2b2010 | 23 | slots 6 / 5 | forwarders | 4 |
| 2b3520 | 60 | OnLotView | 0x2af250 on the current lot | 4 |
| 2b1ec0 / 2b25a0 / 2b2700 | 670 | lot changed / RemoveLot / lot moved | | 4 |
| 2b0890 | 1178 | DoMessage | | 4 |

- Split: LT2c1 4.1 KB (the table's "1"; no dependency outside), LT2c2 5.7 KB (needs LT2c1; 0x2b20f0 reads an ini file:
  stand in for the IniFile / cRZFile calls on both sides, or leave it reimplemented), LT2c3 6.3 KB (the hood-load
  builders; scene-graph, resource and terrain fakes; the 1.2 KB of original callees mostly here), LT2c4 7.5 KB (needs
  LT2c1-3; DoMessage last). None blocked: no large undone class is the bulk of any sub-row.

## LT2c1 done (lane 261112f)

LT2c1 done (lane 261112f, 2026-11-12). src/sg/cLotImposterDisplay.{h,cpp}, hooks src/hook/tables/cLotImposterDisplay.cpp,
test LotImposterDisplay_Life (tests/sg_lot_imposter_display.cpp; reuse its fakes, Populate and DumpContents for LT2c2-4).
- Shape: the object keeps the image's vtables (TS2_OWNED_STATIC once in the header); our slots are hooked at their RVAs,
  the constructor, destructor and 0x2ae2d0 are in effect through callers. The maps A (+0x14) and B (+0x1c) are
  std::map<int32_t, LotEntry> (0x40-byte value), the id set (+0x28) std::set<uint32_t>; the original's map code
  (0x2add00 / 0x2aded0 / 0x2b3560 insert, 0x2ade50 erase) is LT2c4's, still called by the original AddLot and friends.
- 0x2ade50 left for LT2c4: 0x2ae170 (the map's destructor, referenced only from 0xd28b2e / 0xd28b39, unwind data
  callers.py can't confirm) still calls it; it moves with the map insert helpers.
- Fixture notes: 0x211da3 (scene graph cache 0x10cc458) and the framework 0x10c9378 are globals set to fakes; 0x1c081e
  (KeyMapWalker::CallSlot6ForEachKey) is stood in on both sides; Refresh's slot 9 call needs the face's vtable swapped
  for a copy (gFaceVT) because slot 9 is still the original's (LT2c3: replace the swap with the real slot then).
- MarkTiles' x0 >= maxX mutant is equivalent (x0 == maxX only passes with x1 <= x0: no tiles).

## LT2c2 done (lane 261112g)

LT2c2 done in part (lane 261112g, 2026-11-12). src/sg/cLotImposterDisplayOutline.cpp (hooks in the class's table), test
LotImposterDisplay_Outlines (tests/sg_lot_imposter_display.cpp, after the Life test; reuses BeginSide, Populate,
DumpContents; adds OutlineNames for the three cRZString statics 0xffb1dc / 0xffb1fc / 0xffb21c, which the unpacked image
has unbuilt). Init, ReadTunables and slot 9 are row LT2c2b.
- Callees, all ours or library: GetCachedSingleton 0x20ddfb, GetCachedQueriedObject 0xae8900 (the material manager),
  SString::AssignText 0x26be10, SetNodeColor 0x2a55e0, SetLayersByFlag 0xaeb0e0, cBranchNodesIIDFilter 0xaea7a0 /
  0xaea7e0, ShapeMaterialHandle 0xae8840 / 0xae8870, ServiceBlockVector::FreeBlock 0x195720, LotCorner 0x2b1aa0,
  RotateOffset 0x2b2d00, UpdateOutline(2) from the SetOutlineModes; library: delete 0x824624, the map iterator 0x15dc50,
  _invalid_parameter_noinfo_noreturn 0x82a797. original_calls are empty.
- PlaceOnGrid with a rotation past 3 reads an unwritten tile (RotateOffset leaves it): the test draws rotations 0-3 only.
- ORIGINAL-BUGs: NameImposter uses the material's clone without a null check; UpdateOutline's mode 4 and UpdateOutline2's
  kind 8 use the slot-9 lots object without one (the test draws kind 8 only when it is there).
- What each pointer-handed callee reads is logged: the outliner's rect and name, the colour event's five words, the
  search's three outs before the call, the filter's vtable and iid.
- The Life test also gained (coordinator add-ons): the deleting destructor's flags 2 (no free), HasTree with slot 28
  answering -2 and 0x80000000, and main's MarkTiles fix (the 3-word vertex).

## LT2c2b / LT2c3 done (lane 261112h)

LT2c2b / LT2c3 done (lane 261112h, 2026-11-12). LT2c2b: src/sg/cLotImposterDisplayInit.cpp (ReadTunables 0x2b20f0, Init
0x2b1860, Update 0x2b3040; tests LotImposterDisplay_ReadTunables / _Init / _Update; the gFaceVT swap is gone, Refresh calls
ours). PlaceOnGrid's float path gained its own test (LotImposterDisplay_PlaceOnGrid, 2000 seeds over four worlds).
LT2c3 in part: src/sg/cLotImposterDisplayBuild.cpp (SourcedRef::Sync 0x2b1fb0, GroupChildren 0x2b1b40, MergeShapes
0x3bbbc0; tests LotImposterDisplay_SourcedRef / _GroupChildren / _MergeShapes on one fake world, BuildWorld, at the end of
tests/sg_lot_imposter_display.cpp; events from 0x5600).
- MergeShapes is cNHoodOccupantManager::MergeLayerChildren (0x2a7be0) plus the layers and the found test; it reuses the
  occupant manager's PropsList (the tidy 0x2a4ef0) and ids from ts/nTSSGNHoodOccupantManagerInternal.h, which needs
  std/StdInstances.h included before it.
- LT2c3b (0x2af4d0) fake roles counted: the object and its part (slot 4); the entry's refs[0..3] and +0xc / +0x10; the
  framework and its created 0x4d892b0b object with its slot-5 node; the cached singleton (slot 33 object, slots 29 / 31);
  the two 0xe519c933 group nodes; refs[3]'s children, each child's shape (QI 0xa516cd10) and group (QI 0xe519c92c) faces
  and the group's children (nested walk); the render group registry (0xaeb370, slot 3); the cached service 0xb390c0 and its
  slot-3 object (slot 10 at +0x28); GetCachedStateService's object and its slot 0xa0 result; the out object (slots 0x74 /
  0); the entry +4 object (0x65246462 / 0xe51c10f5) and the 0x65245517 group under [ebp-0x48]. About 28 roles, plus the
  strings: a child's name (slot 26) searched for a text (Find 0xa0db3944), Mid 5 into a cRZString on the stack, else
  HasTree on the name; the merged node from MergeShapes twice (-0x34, -0x30), layer bits 0xa0dae45c / 0xa0db3898, the
  layer tag 0x3e7. Callees ours except 0x211da3 and library (std::string _Construct 0x14135c, delete 0x824624).
- LT2c3c (0x2aff70): framework creates three times (slot 0x80 on two of them), 0x3bbb30, GeometrySelection's
  ConstructGroups / GroupInfo, FindLinkedElementPosition twice, LinkedVectors3 twice, 0x29a4a0 twice, SourcedRef::Sync
  twice (ours now), 0x2227e2 four times, Sprintf and ToChar, an int->int unordered_map destroyed (library 0x15d6a0), 15
  counted locals released, BindNamedBuilderItems, 4 cAttributeIDRange locals on the unwind path. Its twin 0x29de40 has
  the same callees (plus 0x298730, 0x2987e0, 0x29b310, 0xaee820): one lane for both, after 0x3bbb30, 0x29a4a0, 0x2227e2.

## LT2c3c done (lane 261112i)

LT2c3c done (lane 261112i, 2026-11-12): src/sg/cLotImposterDisplayGeometry.cpp holds BuildTerrainShape 0x2aff70 and the
shared subtree helpers FirstShapeOfSubtree 0x3bc4d0 (ContainerOfSubtree's callee, 448 B) and ContainerOfSubtree
0x3bbb30, taken into this group (also called by the rug and flora geometry code: whoever does those uses ours). 0x29a4a0
/ 0x2227e2 are library (unordered_map<int,int>'s constructor and _Try_emplace), 0x15d6a0 its destructor. A third cousin of
0x2aff70 is 0x2f7b70 (3209 B, not looked at).
- Tests in tests/sg_lot_imposter_display_geometry.cpp; the shared helpers (GameNew / GameDelete, Hash, Text, Bits,
  HandOutFake, Take) moved to tests/sg_lot_imposter_display_fakes.h. LotImposterDisplay_FirstShape / _ContainerOfSubtree:
  four walk nodes with own vtable copies (slot 98 past the fixture's 96), kids, two shapes, a face, its slot-50 object and
  the container. LotImposterDisplay_BuildTerrainShape: the 24-fake terrain world (framework creating node / mesh / bounds
  / shape, the builders' vbase through a two-entry vbtable on the fake's id word, the container's slots 42 / 44 / 45 / 46,
  index cursors (At), vector iterators with place and list tag (Clone / IsEqual / Get / Next), the lot's slot 13, the
  shadow's slot 94); stand-ins for 0x3bbb30, FindLinkedElementPosition, LinkedVectors3, BindNamedBuilderItems,
  cRZString::Sprintf; the static material name 0x10d90c8 constructed around the test (MaterialName). All 24 fakes are
  used: LT2c3d's extra roles (LinkedVectors2's vectors, the third alias list, the group node) need a second world or a
  wider kFakes.
- 0x29de40 is not the twin the scout said: __stdcall (namer, entry, out), ret 0xc. Differences from 0x2aff70: the mesh
  named once with the text at 0xdb30fc (slot 27) before the container; the lot rectangle read (slot 13) but never compared
  (no count / corner exit: the shape is always built, as 0x2aff70 does when the container fails); three alias lists (slot 42 which 0 / 1 / 2) and
  three FindLinkedElementPositions (the third 0xbb8307ab, repetition 0, format 1); LinkedVectors3 twice plus
  LinkedVectors2 (0xaee820); each range copied into a std::vector (0x2987e0 for the 12-byte vectors, 0x298730 for the
  8-byte ones) and the vectors walked by index (AddPosition slot 9, AddUV slot 11 (point, 0), AddNormal slot 10); three
  maps; one subset only, no Sprintf; per corner AddPositionIndex / AddNormalIndex / slot 37 (uv index, 0); after Finish:
  the shape, AddPart, BindNamedBuilderItems with the namer's slot 5 text, then a 0x65245517 group node (QI 0xa516cd10)
  given the shape (slot 94), the entry's refs[1] slot 53 (0xd4) into a 12-byte local whose third float gets + 1.5
  (0xdb32cc) and goes to the group's slot 63 (0xfc), the group's slot 29 (0x15, 1), and the result is the group's QI
  0xa516cd10 into the out (arg 3); releases group, shape, container, bounds, mesh, node.

## LT2c3b done (lane 261112j)

LT2c3b done (lane 261112j, 2026-11-12): GetCachedStateService 0x211da3 and SgSystemRef::Acquire 0x20dcdb in
src/sg/SgSystemService.size.cpp, BuildLot 0x2af4d0 in src/sg/cLotImposterDisplayNode.cpp; tests in
tests/sg_lot_imposter_display_node.cpp (LotImposterDisplay_SgSystemAcquire / _GetCachedStateService / _BuildLot).
- 0x211da3 is hooked here; other groups still name `OriginalFunction<..., 0x211da3>` and CodePatch only the image's
  function in their tests: switch them to `nTSSG::GetCachedStateService` (and shape::StandIn) when next touched.
- BuildLot's world (one svcfx world, 24 fakes, some doubling: the part is also the render group registry, the builder
  also the first merged node, the out node also the second): the framework creating by class (creator 0x4d892b0b, the
  groups 0xe519c933, the imposter 0x65246462, the shadow 0x65245517), the app's weather source, the creator's tree with
  three seed-chosen children (a shape always: a tree without one faults in the original), group faces and names, the
  persist manager reading the resource's 16-byte key, the cTSSGSystem builder (slot 40, slot 13 with the lot's 16-byte
  rectangle). Stand-ins on both sides: MergeShapes, GroupChildren, SetLayerTagInTree, SetLayerBitsInTree,
  RenderGroupRegistry. HasTree and cRZString::Find run for real.
- The two model names are the static cRZStrings 0x10d8f88 (lot kind 1) / 0x10d8f68 (already in the static-init table).
- ORIGINAL-BUGs (src comments): the tree's child asked for its faces without a null check, the two group nodes used
  unchecked, a tree with no shape child hands GroupChildren a null node, the 3D shadow node used unchecked. The "SWX"
  branch builds the 5-letter mark into a string and drops it (only the branch choice matters).

## LT2c4 done (lane 261112k)

LT2c4 done (lane 261112k, 2026-11-12): src/sg/cLotImposterDisplayLots.cpp; tests in
tests/sg_lot_imposter_display_lots.cpp (LotImposterDisplay_PlaceLot / _BuildLotTerrain / _MoveLot / _TurnLot /
_RemoveLot / _Load3D / _Load2D / _Reload2D / _FaceLoad3D / _FaceLoad2D) and tests/sg_lot_imposter_display_lots_alloc.cpp
(the node allocator), sharing tests/sg_lot_imposter_display_fakes.h.
- The map helpers 0x2add00 (_Buynode), 0x2aded0 (insert), 0x2ade50 (erase) and 0x2ae170 (the map's destructor) are
  std::map<int32_t, LotEntry, less, GZServiceAllocator> internals: library, no status entries, never hooked; they leave
  with their callers (AddLot, DoMessage). 0x2b3560 is not: it is the allocator's allocate (the GZ allocator service),
  ours as nTSSG::AllocateLotNodes. A library-match probe of the stl tree helpers (MSVC 14.40 std::map with a custom
  allocator) would let the tools record them as library rather than by hand.
- The tests build the display's maps with our std::map and compare them node by node through MSVC's tree layout
  (links as keys, colour, isnil, 16 words of each node), so a rebalancing difference shows.
- Face slot 6's 8-byte adjustor thunk 0x2b2000 is hooked as the QueryInterface thunks are.
- Load2D's ORIGINAL-BUG: without the state service's mapper (slot 37) the original compares against stale stack words.
- Original calls left: AddLot 0x2ae460 (from Load3D / Load2D) and RefreshLot 0x2aeb80 (from MoveLot / TurnLot).

## LT2c4b / LT2c4c left

LT2c4b / LT2c4c left (callees, fake roles):
- RefreshLot 0x2aeb80 (1504 B, __thiscall (display, LotEntry *), ret 4): callees cRZString::ToChar 0x1acd4f,
  GetCachedSingleton 0x20ddfb, GetCachedStateService 0x211da3, DropPart 0x2b26d0, GrowByShapeBounds 0xae7d00 (all
  verified) and 0xb39000 (check it: unnamed). Disassembly first; do it before AddLot.
- AddLot 0x2ae460 (1819 B, __thiscall (display, lot), ret 4, bool): false for a null lot; a local LotEntry (refs null,
  m21 = 1); true at once when the lot's part (slot 4) answers slot 24 (0x10), or when GetCachedSlot23's slot 9 view
  is kind 9 (slot 32) on this lot's id (slot 36 vs the lot's slot 18). Else BuildLot 0x2af4d0 (ours) into the local:
  failing, the entry is inserted into the second map (+0x1c) only, false. Succeeding: in 3D UpdateOutline2 (ours) with
  the display's +0x38; a LotData holder from the director framework (0x6a836d56 / 0x6a836d51) named "LotData" with "LotId", handed to
  refs[1]'s slot 22; mNode created when null (0x65246462 / 0xe51c10f5; shown: the state service's slot 33 then slot 8 with
  it); mNode slot 45 adds refs[1] (in 3D refs[2] too), m28 set; inserted into mLots (+0x14; the result's entry used) and
  into the second map; the entry's m24 (turn) = the lot's slot 22; PlaceLot; in 3D RefreshLot, then the lot's rect (slot 12)
  inside the grid (InGrid) gets BuildLotTerrain. Roles: the lot and its part, the view, the director framework and the
  holder, mNode, the state service; stand BuildLot / PlaceLot / RefreshLot / BuildLotTerrain / UpdateOutline2 in.
- DoMessage 0x2b0890 (1178 B): callees all ours or library once AddLot / RefreshLot are (a std::set iterator and a
  std::map find among them). Test each kMessageIds branch alone and unknown ids. Then the vtables (0xdb38e0 / 0xdb38fc /
  0xdb3934) slot by slot.

## LT2c4b / LT2c4c done (lane 261112l)

LT2c4b / LT2c4c done (lane 261112l, 2026-11-12): src/sg/cLotImposterDisplayAdd.cpp (RefreshLot, AddLot) and
src/sg/cLotImposterDisplayMessages.cpp (DoMessage); tests LotImposterDisplay_RefreshLot / _AddLot in
tests/sg_lot_imposter_display_add.cpp and LotImposterDisplay_DoMessage in tests/sg_lot_imposter_display_messages.cpp.
- RefreshLot keeps one original call, 0xb39000 (the effects manager getter, game code; patched over the image in the
  test, so both sides call the same stand-in).
- AddLot's maps are our std::map: the library tree helpers (0x2add00 / 0x2aded0 / 0x2ade50 / 0x2ae170) are no longer
  called by any code of ours; 0x2ae170 is still reached from the original's unwind data only. The original's local entry
  leaves m2c and padding bytes stale and copies them into both maps; ours zeroes them (see the status entry).
- DoMessage: ORIGINAL-BUG on 0xa6 (neither m54 nor its lot checked). The data's QueryInterface answering yes without
  handing the data out crashes both sides (not drawn).
- The vtables, slot by slot: 0xdb38e0 {0x2b2090 ours, 0x146a50 shared AddRef (verified, another group), 0x1f9aa0
  shared Release (no status), 0x2ae440 ours, 0x1b9538 / 0x147a30 shared (verified, other groups)}; 0xdb38fc {0x2b20db
  ours, 0x146a55 / 0x1f9aa5 shared adjustor thunks (no status), slots 3-12 ours}; 0xdb3934 {0x2b20e3 ours, 0x1f9904 /
  0x1f9aad shared adjustor thunks (no status), 0x2b0890 ours}. Not every slot is ours, so the object keeps the image's
  vtables and each of our slots stays hooked at its RVA; replacing them waits on the shared Release 0x1f9aa0 and its
  thunks (whoever owns that body).

## LT2c3d scout (lane 261112l)

LT2c3d scout (lane 261112l, no code): 0x2987e0 (172 B) and 0x298730 (168 B) are one template at two element sizes
(12 and 8 bytes), __cdecl (range *, std::vector *), plain ret. The range is three counted cursor objects {cur, begin,
end}: unless cur equals begin (cur's slot 4 with begin), cur becomes begin's clone (begin's slot 3; the new one AddRef'd,
the old Released); then while cur's slot 4 with end answers false: cur's slot 5 writes one element into a stack local,
push_back into the vector (the library _Emplace_reallocate 0x2991a0 / 0x2990a0 when full), cur's slot 6 advances. Our
version: a range-to-std::vector copy over that cursor interface (the vectors are std::vector with the default
allocator, so the reallocate helpers stay library); test with a cursor fake over an array, equal / unequal begin, empty
ranges and growth past capacity.

## LT2c3d done (lane 261112m)

LT2c3d done (lane 261112m, 2026-11-12): 0x2987e0 / 0x298730 are one template, `AppendGeometryRange<N>` in
src/sg/GeometryRangeCopy.h (status names nGZSceneGraph::AppendVector3Range / AppendVector2Range; the Ghidra names
CopyCursorRangeToVector12 / 8 were kept), tested by NHoodTerrain_AppendVector3Range / _AppendVector2Range. 0x29de40 is
nTSSG::BuildNHoodTerrainMesh (src/ts/nTSSGNHoodOccupantManagerTerrain.cpp; ecx unused, __stdcall (name, entry, out)),
in the nTSSGNHoodOccupantManager group because its only caller is cNHoodTerrain::vf8_11 0x29bd30. It differs from
0x2aff70 in: LinkedVectors2 texcoords and a third alias list (three int->int maps, vertex loops positions, texcoords,
normals), each triangle corner reading the index list three times, the subset name "subset0", a shape-reference node
(class 0x65245517, iid 0xa516cd10) given the shape, refs[1]'s transform raised by 1.5 on word 2, flag 0x15 set, and the
result its QueryInterface into the caller's out. The helpers both builders use (Call, MakeObject, HeldRange,
HeldSelection, ReleaseIf) are in src/sg/TerrainMeshParts.h. Test tests/ts_nhood_terrain_mesh.cpp (NHoodTerrain_BuildMesh,
its own world; the large callees stood in on both sides). ORIGINAL-BUGs: the shape, the shape-reference node and refs[1]
are used unchecked.
