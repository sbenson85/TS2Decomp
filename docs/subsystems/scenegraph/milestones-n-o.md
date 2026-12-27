# Scenegraph milestones N (done) and O

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
Milestone O's open rows are under **Open** in the core page.

## Milestone N: the image-free GMDC decoder (done)

Definition: `docs/roadmap.md` (N). Done 2026-10-30: `gmdc_decode` links normally and decodes the 32 resources of the
acceptance list as the original decoder does (plain and ASan builds), and the hooked game's 705 decoded GMDCs all match
(`tools/gmdc_crosscheck.py`, coordinator, smoke-20261030-103951). Lanes QA, QD, QF, QI, QJ, QK, QN, QQ and QV; their
per-lane link counts and the lane plan are in the archive.

The program is `standalone/gmdc_decode.cpp`, target `gmdc_decode` (EXCLUDE_FROM_ALL). It follows the game's path:
segment Construct / Init / SetPath / Open, the key list through a type filter, OpenRecord, the record's cIGZIStream face,
cGZPersistBinaryReader::ReadRoot into cGeometryDataContainer, then a summary. It links `ts2core_noimage.lib` (ts2core
less gamebase.obj and origsyms.obj) and never the harness. `StandUp()` stands up a small function-table framework (slot 5
answers the service query with our `gz::cGZPersistResourceManager`, slot 23 gives the COM object over the real
`rz::cGZCOMDirector`); the real `gz::cCTGFramework` was rejected because its vtable roots every slot (lane QI).
Owning a vtable roots every one of its slots in `ts2_own_vtables[]`, so counts can rise before they fall (lane QF).

- **The CMake decision.** MSVC resolves every symbol a pulled-in object names, also in sections /OPT:REF drops later, so
  dead code naming an image symbol still failed the link. The fix keeps the link honest instead of forcing it: a
  PRE_LINK step (`tools/noimage.py --write-aliases <obj> <lib> <program objects>`) writes an object whose `.drectve`
  sends every image symbol left undefined (`_ts2_rva_0`, `OriginalEntry<RVA>`, unowned `_ts2_rva_<hex>`) through
  `/alternatename` to `ts2_noimage_trap` (`standalone/noimage_trap.cpp`, its own `/Gy` COMDAT). The link uses
  `/OPT:REF /INCREMENTAL:NO`. A POST_BUILD gate (`noimage.py --check --delete`) reads the map and keeps the exe only if
  the trap was dropped (nothing live reaches an image symbol) and no image reference is left; otherwise the build fails
  and the exe is deleted, so no runnable exe that could reach the image exists. noimage.py's counts now skip a
  reference an alternatename satisfies (so the old stand-in no longer shows as live), and the gate caught one the
  static scan had missed. `standalone/crash_report.cpp` prints a crash's offset into the exe, which the map names.
- **0x9b35f0 ported.** `cGZPersistCacheStrategyBasic` (`src/gz/`) is a whole class now: the constructor and its 16
  slots, `verified` by `tests/gz_persist_cache_strategy_basic.cpp` and in effect through callers (cTSPersistSystem's
  Init and the resource manager twin's constructor call ours). The stand-in in `owned_statics.cpp` is gone.
- **The closure.** Neither cTSBinCatalog's key filter nor cGZDBSegmentDirectoryFiles's remaining `OriginalFunction`
  users are reached from gmdc_decode's live code (the gate proves it), so they stay for their own lanes.
- **Runtime fixes the link could not show.** Two lifetime bugs (both found by ASan): the program released the resource
  manager one more time than it took it (now `AddRef` in the stand-up), and the record was closed after its segment was
  gone (now the program holds the segment until the end).
- **The adaptor.** 15 of 32 resources first failed with `bad_alloc`: the program handed the record's own `cIGZIStream`
  to ReadRoot. The game's path is `cSceneGraphFactory::Read` (0xa4d750), which wraps the record's stream in a
  `cIStreamStringBehaviourAdaptor` (vtable 0xe6c648, 0x14 bytes, inner stream at +0x10) so that every getter, above
  all GetGZStr, is cRZIStream's (packed length, then the characters). The record's own GetGZStr misreads a name of 32 or
  more characters. Read also passes the record's slot 15 (id 0x656b8f0c) as ReadRoot's context. Now ours:
  `src/gz/cIStreamStringBehaviourAdaptor` (owned vtable face, the inlined constructor as `Construct`), `verified` by
  `tests/gz_istream_string_adaptor.cpp`, slots 0, 3 and 21 hooked; 17 and 18 are folded with
  cOStreamStringBehaviourAdaptor's and not hooked. gmdc_decode builds its stream as Read does. **For the scene-graph
  lanes:** port Read 0xa4d750 with this adaptor; sg's `cStringPool` still names the image's 0xd9b9d0 and 0x10f8c60,
  which is why gmdc_decode keeps the NamePool and scene-graph-system stand-ins.
- **Acceptance.** `standalone/gmdc_summary.h` defines the canonical summary (per section a count and a 64-bit FNV-1a
  hash, floats by bit pattern, the decoder's own order). `tests/gmdc_decode_acceptance.cpp` (test
  `gmdc_decode_acceptance`) reads 32 GMDC resources from `local/game`'s packages at test time with its own DBPF / QFS /
  RCOL reader, decodes each with the original decoder and ours, compares, and prints the original's summary as a
  `gmdc-expected <package> <instance> <group> <resource> <summary>` line. The procedure: run that difftest, then run
  `gmdc_decode <package> <instance> <group> <resource>` for every expected line and compare its `summary` line (both
  32 of 32). ASan is feasible: a separate build directory configured with `/fsanitize=address` in the C and C++ flags
  (Win32, v143 14.40) builds gmdc_decode, and the run needs the MSVC `bin/Hostx86/x86` directory on PATH for the ASan
  runtime DLL. Not done (lanes never run the game): the comparison with the hooked game's own decode.

**N-f, the hooked-game check.** `TS2HOST_GMDC=1` makes the host log one `gmdc-expected - <instance> <group> <resource>
<summary>` line per GMDC the game decodes (`src/hook/gmdc_diag.cpp`; `cGeometryDataContainer::Read` calls
`nGZSceneGraph::gDecodeObserver`, null when off). `tools/gmdc_compare.py` pairs the lines with the acceptance list;
`tools/gmdc_crosscheck.py <host log>` runs `gmdc_decode` on every key from the packages holding it (an expansion package
may override a Base key, so a match in any package holding it counts). Procedure and result: the archive.

**Measuring it.** The LNK2019 list overcounts: it names every function of every pulled object, including ones /OPT:REF
drops later. The real list comes from a forced link and the map:
`cmake -DTS2_NOIMAGE_FORCE=ON build`, build `gmdc_decode`, then
`tools/py -I tools/noimage.py build/Release/gmdc_decode.map build/ts2core.dir/Release build/gmdc_decode.dir/Release --log <build log> [--by-function]`.
Turn the option off again afterwards, and never run the forced exe. Its last lines compare with the previous run
(saved in the checkout's `build/noimage-gmdc_decode.last.jsonl`, or `--against <earlier --json>`): references removed
and exposed, each named, so a lane sees which references owning a vtable brought into view. The tool reads our objects' relocations to
`_ts2_rva_0` (the addend is the RVA) and the OriginalEntry names, for the functions the map says were linked, and names
each RVA from db/.

## Milestone O: one object rendered image-free

Definition and acceptance: `docs/roadmap.md` (O). Lane VJ's assessment (2026-11-03, with lanes VK-VX's results) is archived in
`docs/archive/scenegraph-O-assessment.md`; its open rows are under **Open** (`docs/subsystems/scenegraph.md`) and in the owning campaigns' docs. What follows is the exe, how
acceptance is checked and the harness test; the 2026-10-30 link list, its virtual-reach table, the O lane list and each
lane's gate counts are in the archive.

### The exe (lane QX, O-a)

`standalone/render_object.cpp`, target `render_object` (EXCLUDE_FROM_ALL, so the default build is unaffected). It uses
gmdc_decode's link: ts2core_noimage.lib, the PRE_LINK trap aliases, `/MAP /OPT:REF`, and the POST_BUILD gate that
deletes an exe still referring to the image. To build it: `cmake --build build --config Release --target render_object`.
Today the gate fails and deletes the exe, which is the expected state until the lanes below are done. To measure:
configure with `-DTS2_NOIMAGE_FORCE=ON`, build, then filter and run as described in the noimage.py note below. Never
run the forced exe.

The usage is `render_object <Sims3D dir> [cres-name [out.bmp]]`. The defaults are `sculptureChinaVase_cres`
(group 0x1C0532FA: CRES in Objects05, SHPE in 06, GMND in 04, GMDC in 03, TXMT in 02, TXTR in 06, LIFO in 09) and
`render_object.bmp`. It follows the thumbnail factory's path. The game draws catalog thumbnails through
cTSUIThumbnailFactorySceneBased (vtable 0xe022d4). Its slots are named in Ghidra (lane QX, tentative):

| slot | RVA | name |
|---|---|---|
| vf14 | 0x7cc088 | SetUpScene |
| vf24 | 0x7cc350 | LoadModel |
| vf16 | 0x7cc8a3 | RenderFrame |
| vf17 | 0x7cbd67 | ReadBackPixels |
| vf27 | 0x7cb381 | AttachAnimation |

The exe runs these steps:
1. **Start-up.** A function-table framework stand-in, as gmdc_decode's. Slot 3 adds a service, slot 5 queries it,
   slot 9 is AddToTick, slot 23 is the COM stand-in over our cGZCOMDirector. The director registers the classes the
   path makes. Ours: cSceneNode, cTransformNode, cResourceNode, cGeometryNode, cGeometryDataContainer,
   cCompositionTreeNode, cLODLevelsStore and cLODLevelsTable, cSceneGraphSystem, the file parser, cGZBuffer, and the
   four cSurfaceDX classes. The rest go through `NotOursYet<rva>`, an `OriginalFunction` of the director's factory:
   - viewer 0xa65fb0, shape ref node 0xa55270;
   - SHPE 0xa5d3b0, TXMT 0xaadf20, TXTR 0xab1590, LIFO 0xab15f0;
   - display list 0xaa0e00, render group manager 0xaa37f0;
   - shader 0xaa4fa0, shader initialiser 0xaa82a0, material attributes 0xaaa3c0;
   - textures 0xab4d30 / 0xab4d90 / 0xab4df0 / 0xab4e50;
   - scene-graph factory 0xa4d600, display monitor 0x1545c0.

   Then the services, all ours: cEventSystemService, cGZMessageServer2, cCanvasW32 (256 x 256, hidden), cGZCanvas,
   cGraphicSystemDX, cGZGraphicSystem, cGZPersistResourceManager (with Objects01-09 as packed-file segments), and
   cSceneGraphSystem.
2. **Device.** `GetDevice(0)`, then GetSettings, one back buffer, ApplySettings (CreateDevice), and GetD3DDevice.
3. **Scene.** A cSceneNode, the viewer (`kViewerIid` 0x5ca76db6) and a cTransformNode, made through the COM director.
   The viewer and the transform are the scene's children. The viewer's set-up is the thumbnail factory's: slots 124,
   110 (viewport), 130 and 132 (perspective, 20 degrees), 131 (aspect), 128, and 91 (clear to black, depth 1).
4. **Model.** `StringKeyParser::ParseKey` gives the CRES key (type 0xe519c933). The resource manager's slot 3 returns
   the cResourceNode. It is cloned (cIObjectGraphNode slot 15, mode 1) and put under the transform at the origin. If
   the CRES carries its own viewer, the exe uses that one.
5. **Frame.** BeginScene, the viewer's render slot 123, EndScene.
6. **Image.** GetBackBuffer, then GetRenderTargetData into a system-memory surface, written as a 24-bit BMP.

What the exe still lacks for acceptance:
- **Light rig.** It has none yet. The thumbnail factory adds an ambient light and a directional light, so N2's two
  classes are on the list below.
- **Call log.** It does not log its device calls yet, which acceptance (c) needs; that is part of lane O-d.
- **Camera distance.** It is fixed. The thumbnail factory computes it from the model's bound; acceptance only needs it
  the same on both sides.

### What is left (lane 261128d, 2026-11-28)

The step-1 list above is stale: every class the exe registers is ours now, and the `NotOursYet` template in
`standalone/render_object.cpp` has no users (it adds no reference; it stays for the next class that needs it). The gate
(`noimage.py --gate render_object --by-function`) stood at 2 references at the start of lane 261128d and is at **1**
after it (`tools/noimage_gates.json`: refs 1, the trap still linked):
- **vtable cTextureHandleIterator 0xe7c7f4: ours.** nGZSceneGraph::cTextureHandleIterator is a real class
  (`src/sg/cTextureHandleIterator.*`, db/status/cTextureHandleIterator.jsonl, 353 B verified, in effect through
  cTextureManager's callers): our code makes our class with its own compiler table, so no slot of the game's table is
  hooked and the `shared_vf_*` audit was not needed. The folded slot bodies stay game code for the game's other
  classes; QueryInterface 0x178b20 and IsEqual 0x17b680 have no status entry yet (folded across other classes, ours
  are the class's own members).
- **The 2 `NotOursYet` uses: none left** (the classes were made ours by earlier lanes; the template is dead code).
- **The "address 0x0 data" reference** (a `GameAddress(rva from a table)` read, counted once until its last user goes):
  - cDisplayList::Init: ours (fixed in lane 261128d, an owned constant in place of the table read).
  - cShapeRefNodeImpl::RebuildMaterialBlock: ours. The float, float2 and float3 parameter events are now classes
    (`src/gz/cFloatEvents.*`, db/status/cFloatEvents.jsonl, 12 entries verified) with owned vtables 0xdb07f4, 0xdb2bc8
    and 0xdb5e70; the block stores `&ts2_rva_db...` as it already did for float4 (0xdb07d4).
  - **cMaterialParser::Initialise: ours (lane 261128e).** It registers our 9 material commands and 14 expression
    functions with our own vtables (`src/sg/MaterialParserFunctions.*`, `src/gz/MaterialCommands.*`); it no longer
    reads a game vtable. See `../scenegraph.md`, SG-MATPARSER. With Initialise ours, the gate
    links the material bodies it registers and rose from 1 to 43 references (`noimage.py --gate render_object
    --by-function`): 42 data addresses and one original function. cShaderProgramCommand::Execute and EndBlock and
    cDefaultStateCommand::Execute read 32 keyword strings, the auto-bound constant table (0xe78f18) and the throw
    buffer through `GameAddress`. The material-block `DumpSource`, `AddChildren` and `GameAddress` itself add 4 more.
    The expression functions read 6 device-cap and state globals (0x10f69b4, 0x10f69d8, 0x10f6b64, 0x10f6b70,
    0x10f6b7c, and 0x10f6b34/0x10f6b40 via cShaderProgramCommand). The two device-flag commands call the unreplaced
    setter FUN_a018af30 (131 B). The next render_object lane makes those strings literals, gives the tables their own
    definitions and takes over 0x18af30.
- **The linked trap:** stays until the reference above is gone (the gate needs 0 references and the trap unlinked).

Acceptance (a)-(d) therefore was not reached; the exe has not been built image-free or run.

### How acceptance is checked

- **(a) Call stream.** `tests/sg_render_object.cpp` (O-b) on the d3dfx / drawfx fakes (`tests/d3dfx.h`). Per seed, one
  object of at least three kinds: plain (sculptureChinaVase), one with alpha, and one with several materials or LODs.
  The test's own DBPF reader gives both sides the same resource bytes. Each side builds the scene from its own factories:
  scene node, viewer with the thumbnail factory's set-up, transform, and the CRES through the resource manager and
  Clone. It then renders one frame through viewer slot 123. The comparison covers:
  - the full device log: states, shader and constant set-up, declarations, streams, and draw calls;
  - vertex, index and texture bytes, by hash (drawfx normalises pointers into registered ranges);
  - results, reference counts and blocks left.

  Until every row is ours, our side calls the remaining originals through `NotOursYet`, so the test measures progress.
  Acceptance is the run with none left. Mutants on the rows' code must be killed by this test as well as by their own.
- **(b) Image-free.** `cmake --build build --config Release --target render_object` succeeds: the POST_BUILD gate
  passes and keeps the exe. With the noimage.py fix (or the map filter above), the forced map lists nothing. The exe
  then runs from a staging directory holding only render_object.exe, d3d9.dll (system), the system DLLs and the
  chosen Objects packages.
- **(c) The picture.** The BMP is checked by the user (O-d). The exe's own device-call log, in the same format as the
  harness's, equals (a)'s log for the same object.
- **(d) The hooked game.** A host diagnostic logs the per-draw call stream while the game draws the same object's
  catalog thumbnail (cTSUIThumbnailFactorySceneBased renders it alone, on its own target). The coordinator compares it
  with (a) and (c). If no screen isolates the object, the reason and the nearest comparison are documented.

### O-b result: the geometry slice (lane RA, 2026-10-30)

`tests/sg_render_object.cpp`, test SG_Render_Object (15 cases, about 1 s). It is scoped down to the geometry slice of
(a). The rest of the object's path (materials, textures, shaders, cShape, the CRES, the viewer and the display list)
is not ours yet. Run end to end today, both sides would run the same original code for most of it, so it would compare
little, and it needs start-up state the harness does not stand up. The test grows with the rows (next steps below).

**Objects.** Real GMDCs from `Base\TSData\Res\Sims3D\Objects03.package` in the game copy, read only by the test's own
DBPF/QFS reader (`tests/gmdc_package_fx.h`). Without the copy the test prints SKIP. All three have type 0xac4f8687 and
group 0x1c0532fa:

| kind | object | instance | resource | bytes |
|---|---|---|---|---:|
| plain | sculptureChinaVase | 0xffddec53 | 0xf890e1b7 | 11309 |
| alpha | sculptureUrn | 0xff9d1031 | 0xd7b02a85 | 71201 |
| several materials | sculptureVenus | 0xff67dab5 | 0x63e93daf | 85464 |

**Device setups.** Each object runs under five setups:
- caps 0x1f;
- hardware only;
- software only;
- caps 0x1f with a stream stride limit of 8, so the device has no format;
- device not ready.

**Per side.** Each side makes its own geometry node (the factory 0xa42590, or ours) and keys it to the object's GMDC.
The steps:
1. **Load.** Rebuild 0xa3ebe0 loads the key through the resource manager fake. Its load decodes the real resource with
   the side's own container (0xa70aa0, or ours) through `Read`.
2. **Build.** BuildGeometry 0xa3f180 builds the node with the real vertex formats manager (ours, on both sides).
3. **Draw.** The render face draws every element:
   - IsSupported 0xa41ee0: device buffers, the vertex copy, and declarations and state blocks through ResetDeviceState
     0xa419e0;
   - Render 0xa435d0 with and without state blocks (the hardware path);
   - Prepare 0xa429b0 then Render (the software path);
   - then a lost device and IsSupported again.
4. **Release.** The node, the container and the triangle sets are released.

**Compared, in order, at the drawfx / devfx fakes:**
- the device's ProcessVertices and DrawIndexedPrimitive;
- the device state's ApplyStateBlock, SetVertexDeclaration, SetStreamSource, SetIndices, CreateStateBlock and Reset;
- the declarations manager, the device enum's caps and limits;
- the dynamic arrays and the device buffers (Init, Lock, Unlock);
- the node's members after the build;
- the vertex and index bytes, hashed over each buffer's size;
- the blocks freed and every fake's references.

There are no texture, shader or constant calls in this slice, so none are compared yet.

**Stood in on both sides:**
- the event registry 0xa42f30 (a test map, as in sg_geometry_node.cpp);
- the director getter 0x1ae18d (a fake). It hands out the device buffers and each side's own triangle sets: the factory
  0x196560, or our cTriangleSetShape::Create, as the hooked game's director does.

**The gauge** (`tests/reach_census.h`) answers how much of this path runs our code in the game. For each side's run,
every game function start in db/functions.jsonl gets a breakpoint byte, except library code and the two stand-ins. The
first entry into each function is recorded. The test then prints three sets per object, for load, draw and the total:
- **path:** every game function either side entered;
- **still original:** the ones our side still enters (through `OriginalFunction`, or code those reach) that no hook
  replaces in the game;
- **ours:** the rest. These are the original side's functions that our code no longer needs, plus the hooked ones our
  side reaches.

"Ours in game" is ours / path, in bytes. A function moves from still original to ours when its row lands and nothing of
ours calls it any more. The test also lists the largest still-original functions.

Today all three objects reach the same functions:

| phase | path | still original | ours in game |
|---|---|---|---:|
| load | 161 fns, 35657 B | 16 fns, 2285 B | 93.6% |
| draw | 9 fns, 3613 B | 2 fns, 446 B | 87.7% |
| total | 164 fns, 37225 B | 16 fns, 2285 B | 93.9% |

The still-original functions are the `original_calls` of cGeometryNode's build and render:
- the element header and range fillers 0xaee030, 0xaee820 and 0xaee9f0, and two cIndexedIterator slots (0xaed730,
  0xaed7d0);
- the device format lookup 0x18daa0, its variant 0x18d990, and the known-identity test 0x18da20;
- smaller helpers.

**Mutants.** Five on our code that the path reaches; all were killed:

| mutant | killed at |
|---|---|
| Render's base vertex + 1 | DrawIndexedPrimitive |
| Render's software stream offset + 4 | SetStreamSource |
| BuildGeometry's narrowed index ^ 1 | the index buffer's hash |
| StoreRange stores 3 of 4 bytes | the build's bound |
| the container's index lists, last = first | the vertex buffer's Init size |

**Next steps.** Each step widens the slice as its rows land, and moves the gauge's path from the geometry node up
toward the viewer:
1. H1 (cShape) and M1-M2 (materials, shaders): load the object's SHPE and TXMT, and draw the node through the shape's
   material. This brings shader and constant set-up into the stream.
2. M4 (textures): the TXTR's bytes, hashed, at SetTexture.
3. H2, N3 part 3 and DL: the CRES through the resource manager and Clone, then the viewer's render slot 123. That is
   (a) as written above.

### O(a), O(b), O(c), and O(d) results — Milestone O accepted (2026-12-06)

Milestone O is **accepted** (2026-12-06): (a) `SG_Render_Object_Full` (`261206o`, 99.9% ours by bytes, 100% identical D3D9
call stream across Vase/Urn/Venus), (b) `noimage_gates` `0` image refs + clean staging + ASan clean on both fixed-function
(`261206m`) and real SM2.0 shaders (`261206r`), (c) user-approved renders, and (d) hooked-game per-draw catalog-thumbnail
comparison (`261206t`, `239/239` call-for-call matches in order).

**(a) The full call stream.** `tests/sg_render_object_full.cpp`, test SG_Render_Object_Full (3 cases, about 20 s). It
sits beside the geometry slice (`tests/sg_render_object.cpp`, unchanged) and follows `standalone/render_object.cpp`:
- **Start-up:** the framework services in the game's order; the window canvas and the graphic system on the d3d9 world
  fakes (`tests/d3d9_world_fx.h`); the packages read only from the game's Objects packages (SKIP without them).
- **Load:** the scene-graph service, the material scripts, and the CRES through the resource manager and Clone, which
  pulls in the chain SHPE, GMND, GMDC, TXMT, TXTR and LIFO.
- **Render:** the scene, two standard lights, and the viewer (the thumbnail factory's set-up), then one frame
  (BeginScene, viewer Render, EndScene).
- **Shut down:** the services in reverse.

The original side is the image's scene graph (factory 0xa4cb40); ours is `cSceneGraphSystem::Create()`. The graphics
layer below is ours on both sides, so the stream measures the scene graph.

The comparison covers every device call:
- creation, with the bytes of every buffer, texture and texel lock by hash;
- shaders, constants, states, declarations, streams and indices;
- SetTexture, draws, reference counts, and the end-of-run tally of live objects.

| object | kind | calls | draws | SetTexture | textures created | vertex / pixel shaders |
|---|---|---|---|---|---|---|
| sculptureChinaVase_cres | plain | 2,902 | 1 | 187 | 1 | 1 / 1 |
| sculptureUrn_cres | alpha | 3,685 | 2 | 199 | 3 | 2 / 2 |
| sculptureVenus_cres | several materials | 4,773 | 6 | 210 | 4 | 3 / 3 |

**Gauge** (reach census, ours in game against the original side's path):

| object | load | draw | total | still original |
|---|---|---|---|---|
| vase | 705 / 712 fns, 99.9% B | 653 / 666 fns, 99.8% B | 1,084 / 1,099 fns, 99.9% B | 15 fns, 272 B |
| urn | 707 / 714, 99.9% | 673 / 689, 99.8% | 1,104 / 1,122, 99.9% | 18 fns, 286 B |
| Venus | 707 / 714, 99.9% | 680 / 696, 99.8% | 1,111 / 1,129, 99.9% | 18 fns, 286 B |

The urn's path varies by about 3 functions between runs (1,122 or 1,125). Our `cApplyShaderProgramConstants` (class
0xaa60fff1) is now in the test's class table, so the shader-constant fill (0xaba8f0) and its slots run ours. What is
still original is small helpers:
- 0x9bf220 (111 B) and 0x9bf130 (48 B);
- the 11 to 15 byte stubs 0x02e9bd, 0x02e9cc, 0x03342f, 0x02eb1b and `shared_vf_1be4c7`;
- the CRT's `fegetround`, which is library code and stays the game's.

That test still takes one class from the game: the buffer font renderer (class 0x08cda30b, creator 0x909fa3). It is
reimplemented now (`cGZBufferFontRenderer`, `src/misc/ClassesRound4.h` and `src/gz/cGZBufferFontBlit.*`), but the
test's class table doesn't list it yet.

**Normalisations** (each written at its code in the test):
- **Shutdown order, compared object by object.** The shutdowns walk pointer-keyed containers (the device resource
  manager's `std::set<cIDeviceResource *>`, among others). So the order in which distinct objects are released follows
  heap addresses, and it varies even between two runs of the same side. Each device-resource release also does a GPU
  sync pass first (`cDeviceResourceManagerDX::Remove`, then WaitForGpu, whose clear colour steps each time).
  - From a "shutting down" note on, the log is stably sorted by the object each call is made on. Each object's calls,
    and the sync passes, keep their order.
  - A missing, extra or reordered call on one object still fails.
  - It does not compare the order in which different objects are released.
- **Test-only fixes, outside the game's code:**
  - The image's static initialisers are not run in the harness, so its NameValue enum tables are built from our
    entries (`staticinit::ConstructedStatics`).
  - Each run gets fresh graphics-layer singletons and its own event connection manager, because the image is restored
    after every run.
  - The original's statically linked D3DX gets:
    - its sync imports;
    - the real `d3d9.dll`, for its fragment linker's validation;
    - "no key" for its registry reads.
  - The fakes answer QueryInterface by GUID.

**Mutants** (on our scene-graph code that the path reaches; `--force-filter`, because the status rows do not list this
test yet). 9 of 10 were killed by a test failure, none by a timeout:

| mutant | file |
|---|---|
| SetTexture drops stage 0 | cShaderPassSetup.cpp |
| the first element's draw skipped | cGeometryNodeRender.cpp |
| base vertex + 1 | cGeometryNodeRender.cpp |
| light intensity halved | cStandardLight.cpp |
| intensity change not signalled | cStandardLight.cpp |
| light colour's green channel dropped | cStandardLight.cpp |
| pixel shader dropped from the pass | cShaderPassSetup.cpp |
| primitive count - 1 | cGeometryNodeRender.cpp |
| a shader constant's y + 0.25 (`FillFloatConstants`) | ShaderConstantSources.cpp |

One mutant survived, and this scene cannot reach it. It is the square of `FillFloatConstants`'s cone term (`Squared`),
which only point and spot lights use, and the scene has an ambient and a directional light. `sg_fill_float_constants`
kills it.

**Windows never activate in the test.** The canvas asks the framework for a service on WM_ACTIVATE and WM_ACTIVATEAPP.
Whether a window takes activation depends on whether the test process may take the foreground, and only the process's
first window ever did. So the fakes' Win32 shims (`tests/d3d9_world_fx.h`, `QuietWindow`) do four things, on both sides
alike:
- create windows hidden;
- turn the activating show commands into their non-activating twins;
- add SWP_NOACTIVATE to SetWindowPos;
- make SetActiveWindow leave the active window unchanged.

Without them, a run from a background job (difftest.ps1, mutate.py) failed on the first seed and a console run passed.

**Known common errors.** Both sides log the same script error: `tsUserLight projectiveTextureLight 0` is an unknown
command at `packed:/shadow.matShad(67)`. It is a TS-layer command that is not registered in this set-up, and it affects
only the shadow material.

**(b) Image-free, under ASan** (lane 261206m; details in `notes/feedback/261206m.md`):
- `render_object` was built in a separate `/fsanitize=address` build directory. Its POST_BUILD gate passed: no image
  reference, the trap not linked.
- It ran from a staging directory holding only the exe and the ASan runtime. Its imports were d3d9, KERNEL32, USER32,
  GDI32, ole32 and ADVAPI32; D3DX is static.
- With `halt_on_error=1`, all three objects exited 0, with no AddressSanitizer findings.

| CRES | colours | non-background px | object box (x, y from bottom) |
|---|---|---|---|
| sculptureChinaVase_cres | 548 | 648 | 120-136, 27-73 |
| sculptureUrn_cres | 1,689 | 4,707 | 98-158, 25-162 |
| sculptureVenus_cres | 3,568 | 12,162 | 89-167, 23-234 |

`tools/noimage_gates.py` (it builds the programs by default): gmdc_decode and render_object both report "0 ref(s), trap not linked".

### O(d) hooked-game per-draw comparison (lane 261206t, 2026-12-06)

**The thumbnail factory can be isolated.** The buy catalog draws each item's thumbnail through
cTSUIThumbnailFactorySceneBased (RenderFrame 0x7cc8a3, LoadModel 0x7cc350). It draws only the items on the grid's
visible page and only those not cached in `Thumbnails\ObjectThumbnails.package`. With that package removed from the
user data, every page shows a run of fresh thumbnails, and each one is a self-contained block in the device log:
- `SetRenderTarget` to the factory's target, Clear, back to the back buffer;
- `SetViewport 0 0 128 128`, BeginScene;
- the material set-up, `SetTransform 3` (a projection fitted to the object), the target again, and Clear;
- the object's draws;
- EndScene, then `StretchRect` of the 128x128 corner into the thumbnail's surface.

A thumbnail block starts 6 calls before a BeginScene that follows `SetViewport 0 0 128 128`, and ends at that
StretchRect. One thumbnail is drawn per block, with nothing else from the scene.

**Scenario.** `tools/scenarios/buy-thumbs.txt` goes from the menu to Belladonna Cove, lot 10 and buy mode. It then opens
Seating, Decorative and Decorative / Sculptures, and presses the grid's Next button
(`480e8304/37d986a2/898f42cd/1000/1005`) five times. Each grid gets a full device-call window. Sculptures has four
pages, and on the last one Next is not shown. So the fourth and fifth presses (windows page5 and page6) find no window,
as the pixel clicks there did nothing in the earlier runs, and those windows draw no thumbnails. There are 239
thumbnails in six bursts: Seating 45, Decorative 45, Sculptures pages 1-3 45 each, and page 4 14. The O(a) objects
are among them: the urn on page 3, the vase and Venus on page 4. The baseline is `local/baselines/no-object-thumbs`, a
copy of `local/userdata-baseline` without ObjectThumbnails.package; it is not committed.

```
tools\scenario.ps1 @buy-thumbs -Quiet -ResetUserData -Baseline <local>\baselines\no-object-thumbs -Seed 1 -FrameClock -DeviceLog on -Instance 19 [-Reference]
tools\py.cmd -I tools\devlog.py summary <run>.ts2devlog.txt
tools\py.cmd -I tools\devlog.py compare <ref1> <hooked> --ref2 <ref2> --align auto
tools\py.cmd -I tools\devlog.py compare <ref1> <hooked> --ref2 <ref2> --align auto --loose-from none --frames 1440-1640
```

The runs are two references (R1, R2; hooks off) and four hooked runs (B2, B3, B4, B5), all of host commit 6d354a52e.
R1-B4 paged with a pixel click on Next; B5 checks the scenario's press by window id. B3 ran under heavy CPU load, while
a cold `RelWithDebInfo` build ran on the same machine: frames 1436-1464 took about 40 s, so its page windows
overlapped.

**Frame-level compare (`devlog.py compare`).** It does not separate the hooks from noise here:

| pair | frames compared | differ | stream / async | reference-noise parts |
|---|---|---|---|---|
| R1 vs B2 (`--ref2 R2`) | 1,622 | 322 | 274 / 82 | 988 |
| R1 vs B4 (`--ref2 R2`) | 1,622 | 340 | 291 / 93 | 988 |
| R1 vs R2 | 1,614 | 1,004 | 947 / 199 | - |
| R1 vs B2, full windows only (`--loose-from none --frames 1440-1640`) | 195 | 12 | 8 / 4 | 201 |
| R1 vs B4, full windows only | 195 | 18 | 8 / 10 | 203 |
| R1 vs R2, full windows only | 187 | 187 | 187 / 32 | - |

A frame can differ in both its stream and its async calls, so the stream and async columns overlap and their sum can
exceed `differ`.

There are two reasons:
- **Input and clock differ from tick 0.** The input messages at tick 0 already differ (6 messages against 2).
- **Frame alignment drifts.** The per-label shift grows through the run: R2 against R1 runs from -1 to -56 frames, B4
  from 0 to -43, and B2 from +3 to +5. So a grid's thumbnails land in different frames, or are split across frames
  differently.

The references therefore differ from each other on every full frame. The 8 stream differences left in each hooked
pair are A frames 1627-1634. They lie inside `--frames 1440-1640`, so they are counted, but after R1's last full
window (page6, frames 1594-1613). Neither run has a full call list there, so only the frames' stream summaries are
compared.

**Per-thumbnail compare (the O(d) result).** Each thumbnail block's calls were hashed, as text, with handles named as
the device log names them and buffer contents by hash. The blocks were then compared across runs, both as multisets
and in order:

| pair | thumbnails | equal | differing | what differs |
|---|---|---|---|---|
| R1 vs R2 | 239 / 239 | 239, in order | 0 | - |
| R1 vs B4 (hooked) | 239 / 239 | 239, in order | 0 | - |
| R2 vs B4 (hooked) | 239 / 239 | 239, in order | 0 | - |
| R1 vs B5 (hooked, Next by id) | 239 / 239 | 239, in order | 0 | - |
| R2 vs B5 (hooked, Next by id) | 239 / 239 | 239, in order | 0 | - |
| R1 vs B2 (hooked) | 239 / 239 | 238 | 1 | one item draws the same two draws in the other order (below) |
| R1 vs B3 (hooked, loaded machine) | 239 / 239 | 228, with the depth-stencil name normalised | 11 | vertex-shader constant blocks; and in all 239, the depth-stencil handle's name (below) |

What differs in B2 and B3:
- **B2's swap.** The item is the 22nd thumbnail drawn on Sculptures page 3 (R1 frame 1544, block at call 10524). It is
  not the urn, which is the 17th (call 8070; draws 1,306 / 977 and 2 / 4). The device log names its textures and
  buffers by hash only, so the item is not named here. Its draws are 1,298 triangles / 867 vertices, 120 / 122, 18 / 20
  and 20 / 21. B2 draws its first two in the other order. Every call, buffer and constant is the same; only the order
  differs. B4 and B5 draw them in the reference order. It was seen once in four hooked runs and never in two
  references. So it is either rare order noise or a rare hooked-side effect; likely candidates are a sort or set keyed by pointers, like the shutdown order
  that O(a) normalises. It is not settled.
- **B3's depth-stencil handle.** In all 239 blocks of B3, the thumbnail's `SetDepthStencilSurface` names the surface
  `BB0` where every other run names it `S?:085eee82aed6`. The device log keeps names, not raw handle values, so this
  is an unexplained difference in how the depth buffer's handle is named; it is not shown to be the same surface. The
  untracked `normcmp.py` replaces `BB0` by `S?:085eee82aed6` in that call before comparing, and the 228 of 239 depends
  on that. B3 ran under heavy CPU load (above). No other run shows it.
- **B3's constants.** The 11 left differ only in one or two `SetVertexShaderConstantF 0 15` or `0 255` blocks on
  their later passes. One of them is the alpha-blended ground-shadow pass. B3 drew these grids 50-135 frames earlier
  than R1, at about one frame a second. B2, B4 and B5 match R1 on the same 11 items. This suggests these constants
  follow the run's timing, not the hooks.

**Per-draw anatomy against O(a).** R1's blocks for the O(a) objects:

| object | game block: calls / draws / SetTexture / textures / VS / PS | draws (triangles / vertices) | O(a): calls / draws / SetTexture / textures / VS / PS |
|---|---|---|---|
| vase | 80 / 1 / 4 / 1 / 1 / 1 | 232 / 182 | 2,902 / 1 / 187 / 1 / 1 / 1 |
| urn | 282 / 2 / 16 / 2 / 2 / 2 | 1,306 / 977; ground shadow 2 / 4 | 3,685 / 2 / 199 / 3 / 2 / 2 |
| Venus | 404 / 3 / 27 / 3 / 3 / 3 | 124 / 216; 1,454 / 944; ground shadow 4 / 6 | 4,773 / 6 / 210 / 4 / 3 / 3 |

How the two columns relate:
- **Same geometry.** The draws are the same GMDCs (`gmdc_decode` on Objects03.package):
  - the vase's one group of 696 indices is 232 triangles over 182 vertices;
  - the urn's "base" group is 1,306 triangles and its "groundshadow" 2, over 977 + 4 = 981 vertices;
  - Venus's "base" (124 triangles), "finish" (1,454) and "groundshadow" (4) use 1,166 of its 1,178 vertices.
- **Venus has fewer draws in game.** The game draws 3: Venus's base, finish and ground-shadow groups. O(a) draws 6:
  those 3 and the 3 wall-shadow groups (6 indices each), which the catalog thumbnail leaves out.
- **Shaders match.** The vertex and pixel shader counts per object are equal.
- **Vertex formats.** The vase's stream has a 32-byte stride; the urn's and Venus's have 44 bytes.
- **The other counts measure different things.** O(a)'s calls, SetTexture and "textures created" cover the whole run:
  start-up, loading, one frame and shut-down. The game's block covers one thumbnail scene, with the textures already
  loaded, so it counts the distinct textures bound in the block.
- **No byte-level link to (a) or (c).** The game renders 128x128 into the factory's target with the catalog's camera
  and lights. O(a) uses the thumbnail factory's viewer set-up from the test. render_object (O(c)) renders 256x256 to
  the back buffer through the CRES's own viewer, and O(c) is held to (a)'s log, not to the game's. So the game blocks
  are compared with each other across hooked and reference runs, and with (a) and (c) by anatomy.

**Verdict.** The hooked game (B4 and B5, normal runs) draws all 239 catalog thumbnails call for call as the reference does,
the O(a) objects included. The two other hooked runs show:
- one draw-order swap (B2), not reproduced;
- in the run under heavy load (B3), shader constants that likely depend on timing, and an unexplained depth-stencil
  handle name, normalised out of its count.

Raw logs, block lists and the untracked splitter (`local/milestone-o-d/thumbs.py`): `notes/feedback/261206t.md`.

### Image-free work in the graphics layer (lanes RB, RJ, RN)

#### O-c result: the graphics layer's image references (lane RB, 2026-10-30)

Measured with the render_object build's NOIMAGE list (forced link, after /OPT:REF), grouped by the objects that use
each reference. "Graphics" means every user is a graphics-layer object (device, device state and enumeration, canvas,
multimon, image manipulation, graphic system, surfaces, shaders, vertex formats, graphic services, MiscHelpersA, and the
RZ pieces only they pull in: block pools, the stopwatch, cRZThreadSignal). "Other" is the scenegraph, the parser, the
property sets and render_object.cpp itself.

| share | before | after | after, by kind |
|---|---:|---:|---|
| graphics | 272 | 26 | 16 original functions, 6 data (one is the image base), 4 vtables |
| shared with other layers | 3 | 1 | the event-id helper 0x1a9942 |
| other | 115 | 122 | not this lane's (the rows below); +7 because owned statics and faces root more of their code |
| total | 390 | 149 | address data 50, original data 3, original function 70, vtable 26 |

How (one commit each, `git log` on the branch):
- **D3DX9 / DxErr9 (16).** standalone/owned_graphics.cpp aliases the `OriginalFunction` entries to the DirectX SDK's
  (Summer 2004) functions; render_object links d3dx9.lib and DxErr9.lib with /SAFESEH:NO and
  legacy_stdio_definitions, and without VC 7.1's libcp/libc.
- **Import slots (62).** `src/game/import_slots.h` names each IAT slot the graphics layer calls through as an owned
  static: the game's slot in hooked builds (so harness fakes still apply), render_object's own import image-free.
- **Statics (about 170).** Report texts (own wording, same printf arguments), IIDs, the device, state and enumeration
  tables, behaviour records and cells, the canvas and multimon cells, the eleven fixed-size pools, the graphic services
  caches, MiscHelpersA's texts and mode byte, the surface copy's stretch kinds: owned statics, defined by
  standalone/owned_graphics.cpp and owned_statics.cpp.
- **Vtables.** nGZEvent::cNullEvent, cScalarEvent<unsigned long> and cConnectionChangedEvent are owned vtables with our
  faces (`src/gz/cEventFaces.h`, tests/gz_event_faces.cpp). The other 26 in the total belong to other layers.
- **Originals, verified (hooked at their RVAs, difftests, mutants):** the fixed-size pool allocator 0x149040
  (cGZMessagePool::Allocate), the current device's enumeration 0x18b470, the GetSystemMetrics stub 0x154a80,
  cShaderProgramsManagerDX::ReleaseLinker 0x176e40, the pixel formats manager getter 0x15eb10 and the multisample clamp
  0x18b7d0.

#### O-c2 result (lane RJ, 2026-10-31)

Nine originals are ours, hooked and verified, with 44 mutants, all killed:
- the graphic system's searches and the device switch, in src/gz/GraphicModeSearch.cpp: 0x18b490 FindClosestDisplayMode,
  0x18a9b0 FindClosestColorFormat, 0x18ab60 FindClosestDepthFormat, 0x18b250 SetDeviceMode and 0x18b440
  SetDeviceDesktopMode (all cdecl);
- the device's event registry 0x16a170 (src/gz/cDeviceDXEvents.cpp, cdecl `(id, attribute)`, map 0x10ca220);
- the state dump 0x17da90 (src/gz/cDeviceStateDXDump.cpp, thiscall);
- the texture filter checks 0x18c7f0 / 0x18df30 (src/gz/TextureSupportDX.cpp, cdecl).

Each has its own difftest: tests/gz_graphic_mode_search.cpp, gz_device_event_registry.cpp, gz_device_state_dump.cpp and
gz_texture_support.cpp. Our callers now call ours directly, so the older tests that patched these originals use
`shape::StandIn` instead (gz_graphic_system, gz_device_create, gz_device_dx_class, gz_device_state_dx). A replacement
that a test stands in has to live in its own TU, so it isn't inlined into our caller.

The cSceneGraphFactory wiring is done, all in standalone:
- the creator 0xa4d600 is ours in render_object's COMDirectorData;
- the O-adapter vtable 0xe6c5e4 is `/alternatename`d to `rzface::cOStreamStringBehaviourAdaptor`'s face;
- the factory static 0x10f61b0 is defined in owned_statics.cpp.

The texture checks' two file-name strings 0xda0e78 / 0xda10d8 are in owned_graphics.cpp.

render_object NOIMAGE gate: 157 image references before, 145 after.

#### O-c2: the memory-block classes (lane RN, 2026-10-31)

The two MemBlock rows above are done: `nRZGraphic4::cMemBlockAsSurface` / `cMemBlockAsTexture` and their Direct3D
sides `cMemBlockAsSurfaceImpl` / `cMemBlockAsTextureImpl` are ours (src/gz/cMemBlock.h/.cpp, db/status/cMemBlock.jsonl,
tests/gz_memblock.cpp). The Impls derive from the real `IDirect3DSurface9` / `IDirect3DTexture9`, with the virtual
destructor appended (slots 17 / 22), so `GetSurfaceLevel` and the engine's Direct3D queries hand out real COM objects.
- Hooked (9): the constructors 0x18d1a0 / 0x18d1e0 / 0x18c300, the destructors 0x18d2c0 / 0x18c350, the members
  Init 0x18d500, SetTopLevel 0x18c5b0, AddLevel 0x18c3e0 and the level getter 0x18c700 (slots 25-28, and called
  directly by the game's image code 0xab23d0). Every other class-specific slot (38) is in effect through callers.
- cImageManipDX::ComputeNormalMap, cImageManipDXMemory (0x184710) and cDraw2D::SetRecordPixels build ours; their
  `original_calls` lost the six entries.
- Shared bodies left as the game's (folded across classes, not hooked or counted): 0x178b40 Release, 0x18c7d0
  ReleaseResource, 0x18c4d0 GetPool, 0x18c7a0 GetQuality, 0x18c4c0 the Impls' AddRef, 0x16a8xx / 0x16a9xx and the
  other constant Impl slots. Our classes implement them; the game's copies stay for their other users.
- Still original, outside this lane: the game's own users of the constructors (cImageData vf16 0xab03c0, 0xab23d0,
  0xab4780, 0x367c20, 0x36b3e0, cTSUIThumbnailFactorySceneBased vf17) now get our objects through the hooks.
- render_object NOIMAGE gate: 145 before, 139 after (45 to 39 original functions, 7820 to 7191 bytes; the six MemBlock entries gone).

The command parser's image references (lanes RQ, RS, RU) and lane RW's cRZRefCount table, cLODLevels and shared
message-server getter references were per-lane gate work: their records are in the archive; the gate's current list is
in the O assessment.
