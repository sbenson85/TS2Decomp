# Scenegraph classes: viewer refs, string pool, extensions, GMDC, geometry builders, bones, LOD, cGeometryNode

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
One `##` section per class or class family; read the section of the class you work on.

## cViewerRefNodeT / cViewerRefNodeRecursiveT / cViewerRefNodeBaseImpl / cViewer_LEGACY

### N3 part 2: the viewer Impl, part 1 (lane PY, 2026-10-29)

- **cViewerRefNodeBaseImpl** (`src/sg/cViewerRefNodeBaseImpl.{h,cpp}`, group cViewerRefNodeBaseImpl,
  tests/sg_viewer_ref_node_base_impl.cpp, fixture tests/sg_viewer_ref_fx.h): 0xe8 bytes (the 0x70 renderable Impl, then
  +0x70 ref, +0x74 the framework's event answer, +0x7c mode, +0x80 scale, +0x84 four textures, +0x94 ref, +0x98 a texture
  manager handle, +0x9c / +0xa0 colour and depth surfaces, +0xa4 / +0xa8 refs, +0xac the held bound node (weak), +0xb0
  plane, +0xc0 flags (bit 2 = plane clips), +0xc4..+0xe4 persisted words and floats). 25 members hooked: constructor
  0xae06d0, destructor 0xae08a0, surfaces 0xae0b90 / 0xae0bd0 / 0xae0c10, bound forwarders 0xae0ce0..0xae0d40, boxes
  0xae0d60 / 0xae0db0, Read 0xae0e20, GetTextureCount 0xae0e00, 0xae1320, setters 0xae1470..0xae17a0, SetBound 0xae1870 and
  SetBoundAndPlane 0xae19b0 (event-service listeners), IsKindOf 0xae19e0 (iid 0xc0c0c0b), GetTypeInfo 0xae1a00
  ("cViewerRefNodeBase", 5), Write 0xae1ad0. Texture manager and handle operations (0xae8750, 0xae8260, 0xae8280, 0xae82e0,
  0xae82b0, 0xae8710, 0xae8730) stay original calls.
- Deviation: the original SetBound calls through the event service's answer without a null test (it crashes when the
  framework global is null); ours tests it. Reachable only without a framework.
- Part 2 (lane QC, 2026-10-29; tests/sg_viewer_ref_node_base_impl_part2.cpp, same fixture): six more members hooked and
  verified (31 in the group): the texture getters 0xae1000 (GetTargetSize), 0xae10f0 (GetTextureRef94), 0xae1200
  (GetTextureN) and 0xae1340 (GetHandleTexture), the cull walk 0xae09e0 (CullAndDraw, through our
  Frustum::ClassifyBoxAt) and the event handler 0xae0c20 (OnEvent). The texture protocol: the manager's handle names an
  object; a query for iid 0xb96cc22 gives the target (slot 6 a test, 16 the scale as a float in st0, 17(index) a level
  surface, 18 the ref; the surface's slots 20 / 21 width and height). 0xae1340 tests slot 6 on the queried target, but
  0xae10f0 / 0xae1200 test it on the handle object. The device side: 0x18aea0 (the render-target size, shared, stays
  original) and the device's slots 35 (ready), 39 (back buffer) and 40 (target provider surface). The cull walk's plane
  goes through the transform's plane carrier 0x19ca50 (stays original, shared with 0xa6aec0); the mask is the stack
  argument's low byte for the 0x3f test and the classify, the high bytes are kept when slot 27 is called. The original
  dereferences null for a mode 0 view with an invalid handle (0xae10f0 / 0xae1200) and for mode >= 2 with no first
  texture (0xae1000); the tests keep out of both and ours does the same.
- 0xae1ed0 (113 B, about 30 animation callers) and 0xae1f50 (812 B, director framework, event 0xc9de69b6) sit in the
  same address run but are not this class's (already named AnimatedFaceOf / AttachAnimation by lane JD).
- Left: CloneInto 0xae1cb0 with cRenderableNodeImpl's 0xae0630. They build and copy real nodes through slots of the node
  hierarchy (clone slots 80 / 78 / 81), which the fakes' world (an Impl block with a few counted stand-ins) does not
  provide; they wait for a world with real nodes (the first user, cViewerRefNodeT).

### N3r result, part 1: cViewerRefNodeT whole (lane TZ, 2026-11-02)

cViewerRefNode (the standalone shape cRenderableNodeT<cIViewerRefNode, cViewerRefNodeImpl, ...>) is ours from the
factory 0xa65fb0 down: 50 verified, 2 reimplemented (db/status/cViewerRefNode.jsonl). Files: src/sg/cViewerRefNode.{h,cpp}
(the node, slots 14, 15, 51, 91, 103, 104, QueryInterface, Accept), src/sg/cViewerRefNodeImpl.{h,cpp} (the entries,
the draw, the attributes, the clone), src/sg/cViewerRefNodeView.cpp (projection, viewport, the four transforms),
src/sg/cViewerRefAttributeNameIterator.{h,cpp} (slot 51's iterators and their pool), hooks in
src/hook/tables/cViewerRefNode.cpp (also the base Impl's CloneInto 0xae1cb0).
- cIViewerRefNode.h: slots 88-120's placeholders typed, slots 123-146 added (nothing renamed or reordered).
- Facts:
  - The Impl's entries (cViewerRefEntry, 0xcc bytes) are a std::vector at Impl+0xe8: type (+0, 0 perspective,
    1 ortho, 2 explicit), viewport, subrect, near/far, pixel aspect, depth range, fov (default 60 degrees), offsets,
    ortho box, the eye's placement, the 4x4 projection (+0x74), a vector of material handles, the display list's slot
    block (-1 none), the aspect it was made for and a dirty byte. Setters mark it dirty (SetDepthRange and
    SetProjection don't); GetEntry (slot 139) rebuilds a dirty entry, after RefreshAspect when the target's size or
    scale changed. Indexes are never range-checked.
  - Vector growth (0xa63c00) moves entries, materials vector taken over, nothing counted; shrinking and destroying
    (0x2a3d40) release each material handle (0xae8870). ResizeEntries frees each dropped entry's display-list slots
    first. The move constructor of cViewerRefEntry reproduces that (a copy would count the handles).
  - UpdateProjection 0xa656f0 (TS2-Extender's RTAspectRatioCheck patches 0xa6589d inside it): the configuration
    service 0x0ac1887e's "usePixelAspectRatio" (on when missing) selects vw / (vh * pixelAspect); a fixed-aspect entry
    always uses it; the rows' middle columns are swapped, then the subrect matrix is applied (Matrix4Multiply).
  - NaN order: each projection row is y*m1 + x*m0, then + z*m2, then + m3 (SSE, first operand's NaN kept); the
    viewport rows likewise c1*v1 + c0*v0 + c2*v2 + c3*v3, each output times 1/w. WorldToScreen differed by payload only
    until ours followed that order (ConvexMath.h MulS / AddS).
  - Render (slot 123) and Cull (83): an entry is drawn when its clipped viewport covers at least a pixel each way;
    the display list's DrawViewer, the parent's word's slot 93 on the pass (unchecked: ORIGINAL-BUG, a parentless
    node crashes) and DrawPass with the entry's materials. Cull skips when the list's frame equals the Impl's +0x78.
  - The base Impl's +0xc0 is the plane flags; it was called mFlags and shadowed the node Impl's mFlags (+0x18), so
    the renderable templates' GetFlags / TestFlag / SetFlag read the wrong word: renamed mPlaneFlags.
- Tests: tests/sg_viewer_ref_node.cpp (Factory, Slots 64 seeds x 40 operations, View 96, Clone, Names): every fake
  call with its arguments, the nodes' words and entries, every float by its bits. The original crashes in mode >= 2
  with no first texture (GetTargetSize 0xae1000) and in mode 0 with an invalid handle (0xae10f0, 0xae1200, 0xae0e00):
  the slot driver skips those (TargetSafe / HandleSafe). tests/sg_viewer_ref_fx.h: framework slot 3's out pointer is
  kind 'a' (a heap block made during the side).
- Left of N3r: the Impl's Read 0xa66eb0 and Write 0xa68060 (1.5 KB each; the persist slots 0xa689d0 / 0xa69a70 call
  them through OriginalFunction), the registry 0xa68db0 (game code on both sides), cViewerRefNodeRecursiveT (4.4 KB),
  cViewer_LEGACY (0.6), the cViewerRefNodeBaseT and composition copies (0.8).

### N3r result, part 2: persistence and the registry (lane VA, 2026-11-02)

cViewerRefNodeT has nothing of the game's left: Read 0xa66eb0 and Write 0xa68060 (src/sg/cViewerRefNodeImpl.cpp) and
the registry 0xa68db0 with its holder 0xa63750 (src/sg/cViewerRefNode.cpp) are ours, and the persistence slots
0xa689d0 / 0xa69a70 now verified: 6 more verified (db/status/cViewerRefNode.jsonl), 0xa65270's last original call gone.
- Facts:
  - The record (type "cViewerRefNode", version 15) is the base Impl's record, then a count of entries. From version 12
    an entry is its type, a fixed-aspect byte (from 14), viewport, subrect, near, far, pixel aspect, depth range, fov,
    offsets, ortho box, the rotation (an array of 4) and the translation, the 4x4 projection (an explicit entry's;
    every entry's at version 12), then materials: per material a present byte and a name. Read marks the entry dirty
    unless it is explicit.
  - Before 12 an entry is an object reference to a legacy viewer (cViewer_LEGACY, iid read through GetObjectRef) whose
    view is copied (ORIGINAL-BUG kept: no null check), then from 10 its placement: a 3x3 matrix turned into a quaternion
    (version 10) or the quaternion (11), and the translation; the entry is marked dirty and the viewer released.
  - Material names: read in the stream's group (reader slot 28; 0x1c0532fa counts as none) through
    ResolveResourceName, or as given when there is none; written with what follows the "!" of a "*group!name"
    reference.
  - The registry: built on first use as a copy of the transform family's map, plus ViewerFOV (0x4d40c00f) and
    ViewerNearFarClip (0x4d40c014) from 0x106c0e8 / 0x106c100; the same shape as the shape reference's (H2f).
    Hooked: the game's behaviour copies 0xa64f20 and 0xa687d0 still call it.
- Tests: tests/sg_viewer_ref_node.cpp Read (128 seeds, versions 9-15 over nodes holding entries, half through the +8
  interface), Write (128) and Persist (96, a round trip), on a typed tape (tests/sg_viewer_ref_tape.h: one queue per
  item kind, the position of each noted after the read); tests/sg_viewer_ref_registry.cpp (600 seeds, the shape
  reference's registry test's method). sgfx::RegistryScope stands the viewer registry in on both sides. Mutants: 16
  on Read / Write (one survived until the stream's group took a real group: 0x1c0532fa is ResolveResourceName's
  "none"), 7 on the registry, all killed.
- Left of N3r: cViewerRefNodeRecursiveT (4.4 KB), cViewer_LEGACY (0.6), the cViewerRefNodeBaseT and composition
  copies (0.8).

### N3r result, part 3a: cViewer_LEGACY and the template copies (lane VD, 2026-11-02)

cViewer_LEGACY is ours and verified, and so are the cViewerRefNodeBaseT / composition / behaviour copies in
cViewerRefNode's vtables: 26 entries (2.4 KB) in db/status/cViewer_LEGACY.jsonl and 63 (2.0 KB) added to
db/status/cViewerRefNode.jsonl.
- cViewer_LEGACY (src/sg/cViewer_LEGACY.{h,cpp}, hooks src/hook/tables/cViewer_LEGACY.cpp): a cSGResource plus a
  cObjectGraphNodeT<cIObjectGraphNode> node at +0x2c (persist face +0x34, Impl +0x38), the view (a cViewerRefEntry,
  0xcc bytes) at +0x40, the vtordisp at +0x10c and the virtual base cISGResource at +0x110; 0x114 bytes. MSVC
  reproduces the layout from the declaration. Hooked: the factory 0xa66010, the constructor 0xa64520, the destructor
  0xa64860 and the deleting destructor 0xa64c00. Everything else is in effect through callers (trap
  `Hooks.FUN_a0a64520=1&Hooks.FUN_a0a64860=1`). VA's ReadLegacyEntry now copies the typed view.
  - Read 0xa68a00 (record type "cViewer", version 0x11): the resource's record, the node's, then (before 0x11 only)
    a word, five floats and a word nobody uses any more, the material names (as the viewer-reference node reads them),
    viewport, subrect, near, far, fov, pixel aspect, depth range, offsets, an orthographic flag (the view's type) and
    the ortho box.
  - GetRecord18 / GetRecord19 (0xa68710 / 0xa68720) are 3-byte bodies (in db/missed-functions.jsonl), never hooked:
    in effect through callers.
- The template copies: QueryInterface's adjustor through the persist face (0xa68912), Release's (0xa68f55), OnEvent 3
  (0xa66150), NotifyListeners / AskListeners 5 / 6 (0xa69240 / 0xa65f70), the attribute slots 7 / 10, the behaviour's
  12 / 13 (0xa687d0 / 0xa64f20: cAbstractBehaviorTypeMT, lane SV's cBehaviorCopy hooks cover the viewer behaviour's
  slots 2-11 only), slot 25, the bound slots 70-75, the persist slot 0xa69720, and the template-level constructor
  chain 0xa64250 .. 0xa63fd0 and destructor chain 0xa64730 .. 0xa64600 with their template deleting destructors.
  All in effect through callers (trap `Hooks.FUN_a0a644a0=1&Hooks.FUN_a0a64820=1`, TZ's). Each template-level
  destructor's other references are its level's deleting destructor and one unwind funclet (0xd732e3 .. 0xd73393),
  whose handler stub only the matching template constructor references: no other path.
  - Open references (callers_handled): 0xa687d0 / 0xa64f20 and 0xa69240 / 0xa65f70 also sit in the template levels'
    own vtables (cAbstractBehaviorTypeT<cIViewerRefNode> 0xe707b0, cObjectGraphNodeT 0xe70a00, cCompositionTreeNodeT
    0xe70c70, cTransformNodeT 0xe70ee0, cBoundedNodeT 0xe71150, cRenderableNodeT 0xe713c0), which only those
    constructors and destructors store: unreachable once the hooked constructor and destructor are ours.
- Tests: tests/sg_viewer_legacy.cpp (Factory, Slots, Read, Events: the four faces, words, frees, the fakes' calls) and
  tests/sg_viewer_ref_node.cpp Slots ops 24-26 (OnEvent from the held bound or not, the listeners told or asked, the
  bound slots with and without a held bound). TZ's Slots test had a latent null dereference in the original (the
  attribute read of the fov / near-far brings the entry up to date, so 0xae1000, on a node left in mode >= 2 with no
  first texture); the read now uses another id unless TargetSafe, on both sides. Mutants: 20 on cViewer_LEGACY (one,
  GetRefCount unmasked, survived until the Events test noted the count with the active bit set) and 12 on the copies
  (two survived first: NotifyListeners' sender, until op 25 planted the node as its parent's held bound with random
  flags 0xb / 0xd, and AskListeners' parent, until an answering listener sat on a random tree node); all killed.
- Left of N3r: cViewerRefNodeRecursiveT (4.4 KB; done in part 3b below), which also closes the open references above. callers.py reports the
  hooks of cViewerRefNode's deleting destructor 0xa64bd0 and cViewer_LEGACY's vtordisp thunks as no longer needed
  (every caller ours): left in place for the coordinator to decide.

### N3r result, part 3b: cViewerRefNodeRecursiveT whole (lane VF, 2026-11-03)

cViewerRefNodeRecursive is ours: 119 entries (5.1 KB) in db/status/cViewerRefNodeRecursive.jsonl: 118 verified (5,040 bytes; 30 mutants, 29 killed, the survivor equivalent: slot 51's argument, which the empty attribute range ignores), slot 83 0xa6a370 reimplemented.
- Classes: src/sg/cViewerRefNodeRecursive.{h,cpp} (the node, 0x10c bytes, vtables 0xe72eac / 0xe730a8) on
  cViewerRefNodeBaseT<cIViewerRefNodeRecursive, cViewerRefNodeRecursiveImpl, ...> (src/sg/cViewerRefNodeBaseT.h, lifted
  out of cViewerRefNode's header: the viewer base level shared by both nodes) and src/sg/cViewerRefNodeRecursiveImpl.{h,cpp}
  (the Impl at node+0xc, with a vtable of its own: slot 0 FillViewport 0xa6a650; the base Impl at node+0x10, so every
  template slot reaches the composition part there). The Impl adds the materials (a vector of material handles, a
  display-list slot range sized to them: SetMaterialCount 0xa6b980 / SetMaterial 0xa6b9c0), Read / Write 0xa6b750 /
  0xa6bb80 (type record "cViewerRefNodeRecursive" version 1, the base record, then the materials as cViewerRefNode
  writes them: VA's ReadViewMaterials / WriteViewMaterials), CloneInto 0xa6bde0.
- Hooked: the factory 0xa6ac70, the constructor 0xa69f50, the destructor 0xa6a130, and slot 97 0xa6ca60 (13 bytes,
  SetWordC4: cTSFenceEntry's slots 24 / 26, 0xca3690 / 0xca0e40, call it directly). Everything else is in effect through
  callers, trap `Hooks.FUN_a0a69f50=1` (traps.py --sync: the destructor hook isn't needed by any check). The template
  constructor chain 0xa69f30 .. 0xa69db0 and destructor chain 0xa6a110 .. 0xa6a070 are claimed (our base classes' own
  constructors and destructors do each level's work); the destructors' deleting-destructor calls (0xa6a1e0 / 0xa6a210 /
  0xa6a240 / 0xa6a270 / 0xa6a2a0) and unwind funclets (0xd735b3 / 0xd735f3 / 0xd73613 / 0xd73633) are in
  callers_handled.
- Kept original (done since by lane VG, part 3c): slot 83 0xa6a370 is ours but calls the Impl's Cull 0xa6aec0 through OriginalFunction (with Reflect
  0xa6c430, ObliqueClip 0xa6bf10 and PlaneToFrame 0x19c980 under it): reimplemented, untested (the original Cull makes a
  null call on the test's viewer world). That is the rest of N3r's recursive viewer (about 1.9 KB).
- Not claimed: the shared bodies 0x3aecf0, 0x25f160, 0x259390, 0xa696e0 (Accept 30 / 50), 0xa6aea0, 0x1fc0e0, 0x24bdc0,
  0x24a310, 0x239850, 0x4da8c0, 0x4e5d90, 0xa6cc50, 0x316685; 0xa69ca0 / 0xa69bf0 look like STL vector instantiations.
- Tests: tests/sg_viewer_ref_recursive.cpp (Pilot_Slots / Pilot_Events through the transform pilot at level 4,
  Factory, Slots: 40 ops of 23 kinds, Clone, Read, Write, Persist). Shared helpers moved: TapeBase, BoolWord and
  StreamGroup into sg_viewer_ref_tape.h, the TargetSafe / HandleSafe guards into sg_viewer_ref_fx.h (keyed on the node
  and its base Impl, so both viewer nodes use them); sgfx.h's traversal fake settles slot 10 (the recursive node's
  Accept).
- Hooks that can go (callers.py --vtable-only after this part, not removed: other groups' entries): cViewerRefNode's
  deleting destructor 0xa64bd0 (trap `Hooks.FUN_a0a644a0=1&Hooks.FUN_a0a64820=1`) and the 15 viewer vtordisp thunks in
  VtordispThunks (0xa6618d, 0xa69052, 0xa64c99, 0xa686b4, 0xa686e8, 0xa686f6, 0xa68d95, 0xa69028, 0xa69044, 0xa692ef,
  0xa693c1, 0xa693f8, 0xa69439, 0xa69447, 0xa695cd), each with the trap callers.py names; the cGeometryNode-family
  thunks in that group can go too. This lane's own four hooks stay (each is referenced from outside the vtables).

### N3r result, part 3c: the recursive viewer's Cull, and AdjustTextureSize (lane VG, 2026-11-03)

cViewerRefNodeRecursive is now ours whole: 126 entries, all verified. This lane added 8 (4,005 bytes; 24 mutants, 23
killed, the survivor equivalent).
- Cull 0xa6aec0 (src/sg/cViewerRefNodeRecursiveImpl.cpp), with slot 83 0xa6a370 (now verified with it) and the
  geometry under it in `recursive_view`:
  - Reflect 0xa6c430 and ObliqueClip 0xa6bf10;
  - PlaneToFrame 0x19c980 (a cAffineTransform3 member; its only callers are these two);
  - the 3x3 / 4x4 helpers Subtract3 0x1a6760, Transpose4 0x1a65e0 and MultiplyBy4 0x1a6690.
- In effect through callers. Every reference is inside the cluster, under slot 83 of the vtable the constructor hook
  0xa69f50 keeps; the trap is `Hooks.FUN_a0a69f50=1`.
- Kept original (shared): CarryPlane 0x19ca50 (thiscall: world transform, plane) and the box-to-screen 0xaf22d0 (cdecl:
  low3, high3, box, mvp).
- ORIGINAL-BUGs kept:
  - The settings service is called unchecked: GetPropertyValue on a null object.
  - The parent's stage word is called through slot 93 unchecked.
- Layout facts:
  - The projection is at view+0x144, past sizeof(cViewerView). The rectangle is at +0x84 and the depth range at +0x94.
  - Reflect's mirror carries flags 0x1f, but Compose only ORs them in and Reflect sets the result's flags to 3. Its x row
    is negated (the mirrored eye keeps its handedness).
  - ObliqueClip skips when |w| <= 1.192093e-10 (0x2f03126f), and flips the plane when w > 0.
- Tests (tests/sg_viewer_ref_recursive.cpp):
  - The world gained stage, parent and settings fakes, and the projection behind the view (gBig).
  - `SG_ViewerRefRecursive_Cull`: 128 seeds x 24 steps mixing OperateSlots and Cull, with random frames, projections,
    bounds and plane flags. Each of the five draw branches must be reached 20 times.
  - `SG_ViewerRefRecursive_Geometry`: 4000 cases of the six helpers called directly, including NaNs, in-place and
    overlapping arguments. It needs at least 200 ObliqueClip cases kept and 200 clipped.
  - Test fix: OperateSlots' box frame is a whole cTransform34. The slot reads 13 words, so the old 12-float array left
    the 13th to the stack on both sides.
- AdjustTextureSize 0x18c990 (679 bytes, verified, group TextureDescription):
  - src/sg/TextureDescription.cpp, hooked: the game's cRenderTargetTexture::Restore (last argument 1), cPatternBrush
    vf3 and 0x37b3d0 call it.
  - ChooseTextureDescription and cDraw2D::PlaceRecord call ours now. tests/sg_texture_description.cpp and
    tests/gz_draw2d.cpp stand it in on both sides (StandIn instead of a CodePatch of the image only).
  - `SG_AdjustTextureSize` tests it: the last argument is 0, 1 or high bits only; each of the four branches must be
    reached 100 times.
- VE's "possibly live, not chased" list: all six are shared outside their class (each has an original caller in
  another class), so they were left:
  - 0xaad320: 0xaceb60, plus a jmp at 0xd76ed1.
  - 0xa7b0f0: 0xaee2c0 / 0xaee570.
  - 0xa5af90: 0xbab1e0.
  - 0xa845c0: 0xa916b0.
  - 0xa84a60: 0xa8dd90.
  - 0x42ffc0: cTSTreeTableEntry::Read and a std::vector instantiation at 0x6675cf, so likely STL.

## cStringPool / cDataListItem

### Result (lane OX, D1a part 1)

- D1a part 1 (lane OX, 2026-10-28): **cStringPool and cDataListItem**, whole classes in the standalone shape.
  - **cStringPool** (`src/sg/cStringPool.{h,cpp}`, group cStringPool): the interned-string table (cIStringPool
    0x4caa9810, 14 slots) and its handle iterator; our std::unordered_map / vector / free list stand for the game's MSVC
    hash table. Hooked: the getter 0xadf8b0 (a function-local static) and JenkinsHash 0x98bff0 (lookup2, also called by
    other code); cSceneGraphSystem's StringPool() calls ours. Tests: tests/sg_string_pool.cpp.
  - **cDataListItem** (`src/sg/cDataListItem.{h,cpp}`, group cDataListItem): one named, typed value of a data list
    (cIDataListItem 0x6a7b33bb, 37 slots; class 0x6a7b33c3), persisted three ways: persist writer / reader (6 / 7),
    binary stream (8 / 9), one text line per item (Describe 10 / Parse 11, types "Undefined" .. "ByteArray" from
    0xe78318). Hooked: the COM director's factory 0xac6d50; everything else through callers. Ours keeps the game's
    layout (name +4, type +0xc, count +0x10, value words +0x14): getters of another type read the old words, and the
    name's bug (below) reads into the type word. Its list holds counted references (Clear releases them: the
    `list<unsigned int>::_Tidy` name on 0x46f7f0 is a folded smart-pointer list's; its walk 0x46f6d0 calls Release).
    Tests: tests/sg_data_list_item.cpp (Slots, Read, ReadStream, Parse), the COM getter 0x1ae18d stood in on both
    sides so children come from the side's own factory.
  - **Not done, plan for D1a part 2 (cExtension, cDataListExtension):**
    - **cExtension** (0x18 bytes before its virtual base; vtables 0xe694f4 +0, 0xe694fc +12 (the persist referent
      face, 7 slots), 0xe6951c at the virtual base (cIExtension, 27 slots, all vtordisp thunks `sub ecx, [ecx-4]`)).
      It is the base of ~17 game classes (cTagExtension, cSkinExtension, cBoneDataExtension, the anim channel outlets,
      nTSSG extensions), so it cannot go "through callers": do it as cSGResource was done, bodies with `this` = the
      subobject, each hooked at its RVA, thunks left original, on the game's layout. Constructor 0xa3b750 (ret 8; the
      behaviour-type base 0xa3b710 sets +8 = 0; +0x10 / +0x14 zeroed: owner and next?), destructor 0xa3b880 (releases
      +0x14), QI 0xa3be60 (iids 0x5b0aaa74, 0xbb11a53e, 0xfb06dba0, then the referent's 0xa3bde0: 1, 0x3b253dc7,
      0xfb859324), Release 0xa3bee0 (count at +4 of the face, high bit masked; at one: a registry 0xa3bac0 told, then
      the deleting destructor), type info 0xa3c160 ("cExtension", version 3), Write 0xa3c210 (type info through the
      writer's slot 28). The cIExtension bodies 0xa3bd10 .. 0xa3c130 are small; slots 17-20 are the shared
      0x9e8850 / 0x9e7e90 (owner / next getters of a family: check who else references them before hooking).
    - **cDataListExtension** (leaf; 0x30 bytes; factory 0xa990b0 (new 0x30, constructor 0xa98950 with the
      virtual-base flag 1)). The constructor makes a cDataListItem through the COM (0x6a7b33c3 / 0x6a7b33bb) into +0x18
      and calls its MakeList (slot 28). Its own face (vtable 0xe7520c, cIDataListExtension, 27 slots) is a named-value
      store over that list: a setter looks the name up (item slot 32 FindByName), sets the found item (slot 29 GetItem,
      then the setter slot), or makes a new item through the COM, names it (4), sets it and AddItem's it (33), then
      releases its own reference (0xa99430 Bool .. 0xa99910). Persist: type info "cDataListExtension" 0x6a836d56
      version 1 (0xa99dd0); Write 0xa99fa0 = cExtension's Write then the list item's Write (6); Read 0xa99330 = the
      type info, cExtension's Read 0x9dc310 (shared), then the item's Read (7). Clone 0xa98c10 (new 0x30, copy
      constructor 0xa98840). As a leaf it can be our C++ class whole (factory hooked, its own bodies through callers)
      once cExtension's bodies are ours; tests: the sgfx kExtension table (15 Clone, 17-22 owner / next, 24
      IsPersistent, 26 Accept) and Read / Write round trips (sgfx item 3) on both sides, with the item's factory
      0xac6d50 ours on both sides (cDataListItem::Create).
  - **Not done, D1b:** cGeometryDataContainer (derives from our cSGResource; its part at vtable offset 128; Write calls
    cSGResource::WriteResource, not 0xa3ced0) and the reader-owned helpers.

### What bit lane OX

- **cDataListItem's name bug** (lane OX): 0xac6ae0 copies a long name (8 bytes or more with its terminator) to the
  heap without zeroing the marker byte, so over a short name it reads back as that name's first four bytes, the heap
  pointer's bytes and on into the type word (and the copy leaks). Reproduced (`ORIGINAL-BUG`); tests note the state and
  empty the name before comparing more (the pointer differs per side).
- **cDataListItem's text byte arrays don't round-trip** (lane OX): Parse splits each byte off up to the space after it,
  but the line was trimmed, so the last byte of a line as Describe writes it has none and the parse fails. Only an
  empty array or a line with more text after the bytes parses (`ORIGINAL-BUG`; tests use such "x" lines for the
  byte checks).
- **A library name can hide behaviour** (lane OX): 0x46f7f0 is named `std::list<unsigned int>::_Tidy` (library), but
  its node walk 0x46f6d0 releases each element: the list holds smart pointers. Read the callee before believing a
  "frees the nodes only" reading.
- **sscanf and the image's CRT** (lane OX): the original's Parse runs the image's own sscanf in the harness without
  trouble; ours uses `sscanf_s` (the same conversions for %d / %f).

## cExtension / cDataListExtension

### Result (lane OY, D1a part 2)

- D1a part 2 (lane OY, 2026-10-28): **cExtension and cDataListExtension**, whole classes.
  - **cExtension** (`src/sg/cExtension.{h,cpp}`, group cExtension): the event template
    cAbstractBehaviorTypeST<cExtensionV> (traits: event-manager cell 0x10f6010, missing record 0x106a48c, the plain
    behaviour registry 0x1485f0) plus the persist referent at +0xc, owner +0x10, next +0x14 (counted), vtordisp +0x18,
    the virtual base cIExtension at +0x1c; 0x20 bytes. A base of ~17 game classes, so its bodies are hooked at their
    RVAs on the game's layout (the cSGResource way); the constructor hook is our compiler's own constructor through a
    linker /alternatename. Interface facts fixed in `SGNodeInterfaces.h`: slot 16 / 21 / 22 / 23 / 26 signatures,
    slot 25 `GetTypeName` (a kind name, "data_list"), slot 26 `GetDescription(cIGZString *)`. Tests:
    tests/sg_extension.cpp (BasePart, Slots, GameDerived: cTagExtension's constructor and destructor on both sides).
  - **cDataListExtension** (`src/sg/cDataListExtension.{h,cpp}`, group cDataListExtension): a leaf, our C++ class
    (`cExtension, public virtual cIDataListExtension`; cIDataListExtension is `public virtual cIExtension`, the
    game's layout falls out of the same base order). The factory 0xa990b0 is hooked; the rest is in effect through
    callers (the seven bodies the thunk records swallowed are in db/missed-functions.jsonl). Tests:
    tests/sg_data_list_extension.cpp (Slots: every face of a game-made and an our-made extension, real
    cDataListItems on both sides through a fake COM director; ReadWrite: tapes written by each side read into a fresh
    extension). Original calls left: none in the two classes' own code. Mutants: notes/feedback/OY.md.
  - **Not done:** 0xa99130 (6 bytes, returns the class id 0x6a836d56; called by 0xa33bf0, outside this class's
    vtables) stays original.

### What bit lane OY

- **cIExtension slots 25 / 26** (lane OY): 25 is `GetTypeName` (a kind name: "data_list"), 26 is
  `GetDescription(cIGZString *)` (cExtension's: the empty string; cDataListExtension's: "(%s n%d)"). Older notes and
  sgfx's kExtension comments that call 26 "Accept" predate this.
- **cExtension's eax-returning "setters"** (lane OY): SetNext (22) returns the last Release / AddRef answer, SetOwner
  (21) the owner; GetTypeInfo's adapter returns its out (a mutant returning null survived until the test compared eax
  through 0xa3c160 directly). Check eax at ret for each slot, as write.md says.
- **The behaviour template's destructor leaves dead stores** (lane OY): 0xa3b850 writes three vtable / vtordisp words
  into the dying object last; a destroyed object's words are compared without them (tests/sg_extension.cpp cites it).
- **Cloning an unnamed data list faults** (lane OY, `ORIGINAL-BUG`): cDataListExtension's list copy 0xa98c90 calls
  SetName(GetName()) on each copy, and cDataListItem's SetName (0xac6ae0) dereferences a null name. Tests clone only
  named lists.

## cGeometryDataContainer (GMDC)

### Result (lane PA, D1b)

- D1b (lane PA, 2026-10-28): **cGeometryDataContainer** (GMDC), a whole class, with its iterators and reader helpers.
  - `src/sg/cGeometryDataContainerClass.{h,cpp}` (group cGeometryDataContainer): `cSGResource, public
    cIGeometryDataContainer` (face +0x2c, vtable 0xe73224, 59 slots named from what the bodies do; virtual base
    +0x80); the members are MSVC std::vector / std::string with the game's layout (static_asserts). The factory
    0xa70aa0 and the class-id static 0xa70b10 are hooked (cSceneGraphSystem::Init now calls ours); everything else is
    in effect through callers. The byte-matched hook-shaped bodies of the earlier D1 work
    (`src/sg/cGeometryDataContainer.h`, the face as `this`) are what our slots call and keep their hooks; the
    non-matching ones lost their hooks. Write calls cSGResource::WriteResource.
  - Iterators (`src/sg/cGeometryIterators.{h,cpp}`): only the container stores the vtables of cRZMemPtrIterator<
    cVector<4>> (0xe734f0), cRZNullRandomAccessIterator<unsigned short> (0xe73580) and the anonymous cUnitIterator
    (0xe73384), so those bodies are ours; the other MemPtr instantiations are stored elsewhere too and stay game code
    (ours are separate classes of the same shape).
  - Reader helpers 0xa71fc0 / 0xa72320 / 0xa720e0 / 0xa72200 (cdecl, only Read's). Triangle sets
    (nGZCompGeom::cTriangleSetShape, the director's class 0xfcfe5320) stay the geometry library's: Read fills them
    through the originals 0x195af0 (reserve), 0x196d00 (vertex), 0x196cc0 (triangle) and 0x196300 (build), G0b's.
  - Tests (tests/sg_geometry_data_class.cpp): factory, class_id, slots (random calls through the face and the
    virtual base, every getter and range walked), persist (write, read into fresh or populated containers, write
    again), read (synthetic buffers of versions 0-5), through our cGZPersistBinaryReader / Writer on both sides.
  - **Not done:** the four Original calls above (G0b); GetOwnerInfo 0xa72c90, the GetSegment thunk 0xa72ca3 and the
    primary vtable's folded slots stay shared_vf (no entries).

### What bit lane PA

- **The game's allocator service static in a harness test** (lane PA): game code that allocates through 0x197100 on a
  first use registers an atexit handler for the static at 0x10c95d4 (guard 0x10c95d8) with the uninitialised game
  CRT and corrupts the heap (0xc0000374 in _recalloc). Tests that run such code fill the static and its guard with a
  fake service first and restore them after (tests/sg_geometry_data_class.cpp, ServiceFake).
- **Triangle sets need a triangle** (lane PA): the geometry library's build 0x196300 -> 0x195c80 -> 0x195d90 sizes its
  node vector to 2 * triangles - 1 (0x196650): a set with vertices and no triangles throws the vector's length error
  0x1443b0 on both sides. Generate 1 or more.
- **sgfx Pool::Reset keeps string capacity** (lane PA): the pool's texts are cleared, not freed, so the second side
  starts with buffers the first side grew and the heap-block counts differ by side. Tests comparing
  AllocationCounter swap each text with an empty string after Reset.
- **cGeometryDataContainer::Write leaves eax** (lane PA): the original's Write 0xa73920 returns with eax = the subset
  mesh count; the interface declares Write void and no caller is known to read it (all reach it through the vtable),
  so ours returns nothing (gap).

## Geometry builders: cGeometryBuilder, cCompactorBuilder, cBoundingVolumeBuilder, cTangentSpaceBuilder, cIndexedMeshBuilder

The four builders derive from `nGZSceneGraph::cGeometryBuilder` (0x18 bytes before its virtual base
cIGeometryBuilder), as do five more (cAlphaSortBuilder, cOptimizedGeometryBuilder, cProcessDeformationsBuilder, nTSSG's
cNHoodTerrainGeometryBuilder and cWaterGeometryBuilder) (lane QE). cOptimizedGeometryBuilder is ours (lane 261127k,
below).

### D2 part 1: the compactor and bounding volume builders (lane QE, 2026-10-29)

- **cGeometryBuilder** (`src/sg/cGeometryBuilder.{h,cpp}`, no group: its game bodies stay original for the other seven
  builders): our C++ base, 0x18 bytes then the cIGeometryBuilder virtual base (vtordisp before it); the behaviour is
  `cAbstractBehaviorTypeST` with the builder registry 0xa453a0 (original call, a function-local static map), plus an
  extra listener at +0x10 (SetListener 0xa456c0) told first by NotifyListeners 0xa45660. Persist record
  {"cGeometryBuilder", 0, 3}; Read 0x9dc310 only reads the record.
- **cCompactorBuilder** (group cCompactorBuilder, 11 verified; factory 0xa83930 the only hook, 0x2c bytes: +0x14
  per-group reset, +0x15 enabled, both set by the constructor and neither persisted). Build (0xa839cc's vtordisp thunk
  jumps to an un-db'd body at 0xa839e0, which tests +0x15 and tail-jumps to 0xa83a60) renumbers each linkage's
  vertices in first-use order, rebuilds the three alias lists through the new-to-old table and sets the referenced size.
  ORIGINAL-BUG: the per-group reset forgets [lowest, last) of the group's vertices, not [lowest, highest]. A group with no
  indices reads past its range (kept out of the tests).
- **cBoundingVolumeBuilder** (group cBoundingVolumeBuilder, 28 verified, 13 of them vtordisp or adjustor thunks in our
  vtables; factory 0xa85090 the only hook, 0x34 bytes: +0x14 a std::set<std::string> of group names, +0x1c named-only).
  Build 0xa85d50: SelectBones 0xa84dc0 (weight elements 0x5c4afc5c with block and set format 0: the strictly greatest
  weight's repetition per vertex, NaN never wins), then two passes of Fill 0xa85120 (sizes, then triangles) into a
  bounding mesh (no weights) or one subset mesh per transform (each corner in its bone's frame through compgeom
  RigidTransform3), the meshes our compgeom TriangleSet from the COM director's GetClassObject (0xfcfe5320). Position
  element: 0x5b830781, repetition 0, block format 2, the first in the linkage's list (0xaeda40, shared, ours is a local
  copy); its set format picks the alias list. Record version 2 adds the flag and names (Read from version 2).
- Tests: tests/sg_geometry_builders.cpp (4 tests: both slots tests through all three faces, both builds over synthetic
  containers made with our cGeometryDataContainer on both sides). Mutants: 29, 28 killed; the survivor is equivalent
  (Fill's used[2] test). One test fix from a mutant: the position decoys never had block format 2.
- cTangentSpaceBuilder was ~7 KB (Build 0xa86c80 ~5.5 KB of SSE), not the 0.5 KB the run's owner lines showed; done in
  part 2 below.

### D2 part 2: cTangentSpaceBuilder (lane QG, 2026-10-29)

- Done: the whole class on QE's cGeometryBuilder base (src/sg/cTangentSpaceBuilder.{h,cpp}), 0x30 bytes. Only the factory
  0xa86bf0 is hooked; constructor, destructors, QueryInterface, Read, GetTypeInfo, Write, Build, GetName and AddName are
  "in effect through callers". Layout: behaviour face +0, vbptr +4, persist face +0xc, listener +0x10, the name set
  (std::set of std::string, case-insensitive) +0x14, cIGeometryBuilder base +0x20, cITangentSpaceBuilder base +0x28.
- Build: for each triangle-list group of the container whose name is in the set (or all, when the set is empty), it reads
  the position, normal and texcoord elements, builds a per-triangle frame (0xa88560: tangent, bitangent from the uv
  deltas, skipped when |det| <= eps 0x2f03126f), accumulates it area-weighted into each vertex slot once per linked
  vertex (9 floats, 0x1a66d0), then writes the tangent element (identity 0x89d92ba0) by Gram-Schmidt against the normal
  with a fallback axis when degenerate. Floats are SSE single with `(float)sqrt((double))` and no FMA.
- ORIGINAL-BUG: the Gram-Schmidt step scales its projection by the normal's length instead of normalising it.
- Tests: tests/sg_tangent_builder.cpp (slots through all three faces; Build over 160 seeded synthetic containers with
  special floats, empty/linked/degenerate groups, and a texcoord "few values" mode that reaches the |det| == eps case).
  Mutants: 17.

### D2 part 3: cIndexedMeshBuilder (lane QH, 2026-10-29)

- Done: the whole class (src/sg/cIndexedMeshBuilder.{h,cpp}), 0x1e0 bytes, on QE's cGeometryBuilder base. Only the
  factory 0xa7ffa0 is hooked; every other body (constructor, destructors, the 48 slots of the cIIndexedMeshBuilder face
  at +0x1d8, Build 0xa80200, Read, Write, GetTypeInfo, QueryInterface) is "in effect through callers"; the compiler's
  thunks on both faces (+0x1d0 cIGeometryBuilder, +0x1d8) are verified through the face. 89 status entries.
- Layout (offsets in the object): positions 0x14, normals 0x20, texcoords 0x2c.., colours 0x5c.., word 0x74, extra word
  lists 0x78 / 0x84, groups 0x90 (0x80 bytes each, flags first), runs 0x9c, names 0xa8, bones 0xb4, influences 0xc0,
  morphs 0xcc, name index 0xd8, collecting flag 0x138. Group flag bits: 0 normals, 1-4 texcoord sets, 5-6 colour sets,
  7 influences, 8 / 9 morph positions / normals, 10 / 11 the two extra word lists (set only by the finalize helpers).
- Still the game's, called through OriginalFunction: the five Finish helpers (also 0xa820a0 from Read for versions
  below 10) and the matrix-to-quaternion 0x1a7570 (bones of version below 9). That is part 4.
- Tests: tests/sg_indexed_mesh_builder.cpp (collect, build, persist, faces), synthetic meshes through the face, whole
  object, Build container and the tape compared. Findings the harness had to respect: the original's Build crashes on
  unclosed runs or runs naming missing groups / names; its helper 0xa820a0 (Finish, and Read below version 10) crashes
  or corrupts the heap on unfinished or inconsistent data (so those paths run only on finished meshes); the game takes
  a lazy one-off block on the first builder, compensated by warming it on both sides.
- Mutants: 50, 49 killed; the survivor is equivalent (the clamp compare 0xff to 0xfe in ChannelByte: x = 255 gives 255
  either way).

### D2 part 4: the finalize helpers and the matrix-to-quaternion (lane QL, 2026-10-30)

- Done: cIndexedMeshBuilder's WeldVertices 0xa7e380, MergeDuplicateVertices 0xa7f4a0, ClassifyGroups 0xa820a0, MergeGroups
  0xa7ed00 and RebuildRuns 0xa7f0b0 (src/sg/cIndexedMeshBuilder.cpp), and QuaternionFromMatrix 0x1a7570 (hooked, ten
  callers, bit exact; tests/sg_matrix_to_quaternion.cpp). Finish and Read no longer call the game; the five helpers are
  "in effect through callers" (only our Finish and Read reach them), `original_calls` of Finish and Read are empty.
  Four helpers `verified`; MergeGroups is `reimplemented` (below).
- Findings: the raw object dumps compare allocation state, so copy-assign against move-assign matters. MergeGroups ends
  with a copy-assign of the group vector (lists of old groups that end up empty keep their buffers); RebuildRuns
  copy-assigns the triangle lists and the run list. The game's group vector is a vector of 128-byte blobs: growth moves
  positions, normals, source and triangles but copy-constructs texcoords and colours (a copy of an empty list has a null
  begin). Classify constants: weight limit 1e-4f (0x38d1b717), squared move 0x322bcc76.
- Gap: the equal-flag merge branch of MergeGroups cannot be reached with legal data (CommitGroup already joins equal masks;
  Finish over kept groups makes the original throw), so its mutants (triangle offset, run shift, count, normals append)
  survive and the entry stays `reimplemented`.
- Leftover: 0xa836c0 (the plain vector::resize QH used for new groups) now has no original caller left and is unattributed.

### D2 part 5: the cGeometryBuilder base bodies hooked (lane QM, 2026-10-30)

- Done: twelve bodies of nGZSceneGraph::cGeometryBuilder are ours at their RVAs for all nine derived classes
  (src/sg/cGeometryBuilder.cpp, `cGeometryBuilderAdapters`, src/hook/tables/cGeometryBuilder.cpp): Write 0xa45790,
  QueryInterface 0xa45310, Release 0xa45530 (the family check passed), OnEvent 0xa45240, AskListeners 0xa450f0, Connect
  0xa44fd0, Disconnect 0xa450a0, NotifyListeners 0xa45660, SetListener 0xa456c0, and the registry slots GetEventCount
  0xa452c0, GetEventIds 0xa44c60, GetEventAttribute 0xa44ee0 (these three call the game's registry 0xa453a0, an
  `original_calls` entry). All `verified`. AddRef 0x2582b0 stays original (folded `shared_vf_*`); Read 0x9dc310 is folded across families too, verified without a hook in cExtension's group (lane 261204n).
- Faces: persist +0xc (QI, Release, Write), behaviour +0x10 (OnEvent, AskListeners, Connect, Disconnect, registry slots),
  listener +0x18 (NotifyListeners, SetListener). The adapters recover the object from the face by those offsets.
- Tests: tests/sg_geometry_builder_base.cpp drives Write through compactor, bounding, tangent and indexed builders (game
  factory objects, one side patched to the adapters); sg_indexed_mesh_builder_faces calls QI, Release, OnQuery, AskListeners,
  slot 7 and the registry slots through the faces. cIndexedMeshBuilder slots 4, 6, 7, 12, 13 and 14 are `verified` on that.
- Test gap closed: the persist test now clears the classifier bits (0xf80) on tapes of version below 10, so
  `mVersion < 10` -> `< 9` and `< 11` die. ClassifyGroups' morph loops now run over the vertex lists as the original does;
  mutating them back to the delta lists survives because Read and every Add give both lists one count (equivalent).
  The persist test skips builders whose indices ClassifyGroups would read out of range (the original crashes there).
- MergeGroups' equal-flag branch is still unreachable with legal data; the entry stays `reimplemented`.

### cOptimizedGeometryBuilder and the vertex-cache optimisers (lane 261127k, 2026-11-27)

- **The class** (`src/sg/cOptimizedGeometryBuilder.{h,cpp}`, group cOptimizedGeometryBuilder, class id 0x4d87df09,
  interface cIOptimizedGeometryBuilder 0x4d87defa): `cGeometryBuilder` plus `public virtual cIOptimizedGeometryBuilder`
  (cCompactorBuilder's shape; 0x2c bytes, mMode at +0x14, 2 at first, persisted as a signed 16-bit value, record
  {"cOptimizedGeometryBuilder", class id, 1}). Its factory 0xa93ee0 is the only hook (the class-id static 0xa93f60 is
  hooked in the director's table); every other body is reached through our vtables. SetMode / GetMode are the folded
  bodies 0x9d8f10 / 0x7d8120 (not hooked, ours in effect through our vtable). Its only shared base is cGeometryBuilder.
- **Build 0xa941c0**: packs each triangle or line group's vertices into one run per group, rebases the indices,
  optimises triangle lists whose word 0x10 is 0xffffffff at mMode (capped at 1 when the elements' first-stream byte
  spans overlap: ElementsDisjoint 0xa93f70, signed compares, wrapping words), then writes indices and new elements back.
  Two ORIGINAL-BUG markers: the element type carried across groups; no zero check on the first stream's size.
- **The optimisers** (`src/sg/VertexCacheOptimize.{h,cpp}`, cdecl): OptimizeTriangleOrder 0xc62a60,
  OptimizeTriangleList 0xc62a80 (false unless 4..50000 triangles and an index span of at most 50000) and
  OptimizeTriangleListRange 0xc62b10. They fetch the graphic service (0x85522803 / iid 0xc55289ba, framework slot 5)
  and call its OptimizeFaces (slot 32) and OptimizeVertices (slot 33), the D3DX wrappers; reimplemented, not original
  calls, since they are not pure. ORIGINAL-BUG: the service is used unchecked; the range indices are not rebased.
- **cGeometryNode helpers** reached only from here and cGeometryNode's own code: the element vector's
  _Emplace_reallocate 0xa3d110, the element copy 0xa3db00, the ref-record vector's _Tidy 0xa3e200. Its destructor 0xa93e40
  (11 B, reached only from Build's unwind funclet) has no status entry: callers.py treats funclet code as outside any
  function, so no trap fits it (the jump into 0xa3e200 is handled in 0xa3e200's entry). The funclets 0xd71869/0xd71872 (FuncInfo 0xfc064c, the
  cGeometryNode constructor 0xa3dd80) and 0xd74e00-0xd74e1c (FuncInfo 0xfc4e1c, Build) are handled in the status
  entries' callers_handled. Our element vector grows by copying where the original moves (the same values).
- Tests: tests/sg_optimized_geometry_builder.cpp (_slots, _disjoint, _optimize, _build, _vertex_cache; the game's
  optimisers against ours on a graphic-system fake). The new-to-old table's storage address the original does not
  determine is compared by kind (remap "W1"), not by value.

### cAlphaSortBuilder (lane 261127p, 2026-11-27)

- **The class** (`src/sg/cAlphaSortBuilder.{h,cpp}`, group cAlphaSortBuilder, class id 0xac689a41, interface
  cIAlphaSortBuilder 0xac689a34 with one slot, SetValue): `cGeometryBuilder` plus `public virtual cIAlphaSortBuilder`,
  0x30 bytes, mValues at +0x14: a std::map from group name to a word, ordered by `_stricmp`, persisted after the base
  (count, then name and signed word per entry; Read does not empty the table first). Record {"cAlphaSortBuilder", class
  id, 1}. The factory 0xa92550 is the only hook; every other body is reached through our vtables or from Build. The
  std::map/_Tree helpers in the range (0xa91090, 0xa91220, 0xa91360, 0xa913b0, 0xa91430, 0xa916b0) and 0xa845c0 are
  library code, with no entries (0xa845c0: probably `std::set<cRZString>`'s `_Find_lower_bound`, unmatched by probe: the
  game inlines the std::string copy into its cRZString temporaries, lane 261204c).
- **What it does**: for each table entry, the container's triangle-list groups with that name (case blind). For each
  group whose linkage has a position element (0xaedfa0, block format 2), Dependencies 0xa91900 builds the group's
  triangles (corner index -> alias list -> position) and classifies every pair both ways: Classify 0xa93980 puts a
  triangle's unshared corners (IsSharedVertex 0xa925e0) against the other's plane, and Combine 0xa93b40 turns two
  answers into a drawing constraint. Each constraint goes into two pair tables (legacygrid::GridMatrix<int32_t>, the
  sparse matrix of `gz/cGZLegacyGridMatrix.h`). SortGroup 0xa92b20 then takes triangles greedily, fewest remaining
  constraints first (ties: the fewest naming other tied ones), removing each from both tables (EraseColumns 0xa92a30
  for its column). It writes the indices back with the entry's word as the group's word 0x10 (slot 22). The result is a
  static back-to-front order for transparent meshes.
- **ORIGINAL-BUGs**: Dependencies' pair loop bound is the triangle count minus 1, unsigned, so an empty group wraps.
  Build asks for positions (slot 35) with the element's place in the linkage's list, where slot 35 takes a container
  element number; the two agree only for a container whose linkage lists its elements from 0 in order.
- **Quirks kept**: Dependencies reads each corner's position three times and takes the components from different reads
  (corners 0 and 2 xyz from reads 3, 2, 1; corner 1 from 1, 2, 3). EraseColumns' end wraps as a 32-bit word with a
  signed compare.
- Tests: tests/sg_alpha_sort_builder.cpp (_slots, _classify, _combine, _erase, _depend, _sort, _build). The shared
  builder fakes (tape, world, containers) moved to tests/sg_geometry_builder_fixture.h, which
  sg_optimized_geometry_builder.cpp now includes too. Left out: group sizes that are not a multiple of 3, empty
  positioned groups, a misplaced position element (the ORIGINAL-BUGs above) and erase ends that wrap from INT_MIN (some
  2^32 lookups per line on both sides).

### cProcessDeformationsBuilder (lane 261127u, 2026-11-27; BoneWeights lane 261127w, 2026-11-28)

The builder that prepares a mesh for skinning and morphing: it splits the geometry by bone set, turns per-vertex bone
weights into the packed index/weight elements, and turns morph-target deltas into per-slot delta streams.

- **Layout** (0x30 bytes, vtable 0xe74628, class id 0x5ce7e026, record {"cProcessDeformationsBuilder", class id, 1}):
  +0 vtable, +4 vbptr (0xe74694), +8 count, +0xc persist vtable 0xe74630, +0x10 the extra listener (all cGeometryBuilder),
  then +0x14..+0x20 its own field, a `std::vector<bool>` (word vector begin/end/capacity at +0x14/+0x18/+0x1c, bit count at
  +0x20): one bit per linkage, "this linkage has bone-weight elements (0x5c4afc5c)". 0xa8cbc0 refills it, 0xa8fdb0 reads
  it; nothing persists it. +0x24 the vtordisp, +0x28 the cIGeometryBuilder face (vtable 0xe7464c), +0x2c the
  cIProcessDeformationsBuilder subobject. The constructor 0xa8b600 leaves the vector empty; the destructor 0xa8bce0 frees
  its words, then runs cGeometryBuilder's (0xa44bd0); the deleting destructor is 0xa8bea0.
- **The interface** cIProcessDeformationsBuilder (iid 0x7ce7e022, `src/sg/cProcessDeformationsBuilder.h`): no slots of
  its own, only `public virtual cIGeometryBuilder`, so its subobject at +0x2c is a bare vbptr (vbtable 0xe746a0) with no
  vfptr; QueryInterface 0xa8fbd0 hands out that address for the iid (counting through cIGeometryBuilder) and passes every
  other iid to cGeometryBuilder's (0xa45310). Factory 0xa8f280, GetName 0xa8f250 ("ProcessDeformationsBuilder", thunk
  0xa8f23b), GetTypeInfo 0xa90b00, Write 0xa90c00 (type info, then the base), Read the folded 0x3b7bd0 (type info, the
  base; the record's version is not checked).
- **Build 0xa8f480** (the container is its argument):
  1. Only when the container has transforms (slot 48): a clone of the container through slot 56 (iid 0x5bafb147), each
     linkage's element list copied out (slots 39/41, AppendIndexRange), linkages and groups cleared (slots 28, 30), then
     **BoneWeights 0xa8cbc0**(clone) and **SplitByBones 0xa8fdb0**(clone, the element lists, container); the clone released.
  2. **ProcessMorphDeltas 0xa8dd90**(container), stdcall (no `this`).
  3. The raw inputs removed (slot 10): 0x5c4afc5c (block 0), 0x1c4afc56 and 0x7c4dee82 (block 2), set format 0; then
     slot 55, CheckDataIntegrity (empty in this build; cGeometryNode calls it after each builder only when
     "geomCheckGeomDataIntegrity" is on).
- **ProcessMorphDeltas 0xa8dd90** (5,290 B): the morph targets are the container's name pairs (slot 50 counts them).
  Settings (0x0ac1887e / 0x4bb0d269): "geomMaxMorphTargetDeltasPerVertex" (AnySint32, default 4, capped at 4 unsigned)
  and "geomMorphTargetDeltaThreshold" (AnyFloat32 0.001). Per linkage that has position (0x1c4afc56) or normal
  (0x7c4dee82) deltas for some target t (repetition t, block 2) and no 0xdcf2cfdc block-4 element yet: every vertex
  collects one slot per target that moves it (delta indices and values from ReadLinkedVectors3), the slots are ranked by
  magnitude (|pos| + 0.001 |normal| when normals exist), those under the threshold dropped and the rest capped at the
  maximum; the linkage then gets one 0x5cf2cfe1 position-delta stream per slot (repetition = slot), one 0xcb6f3a6a
  normal-delta stream per slot when normals exist, and one 0xdcf2cfdc word element whose bytes are each slot's target
  index (all set format 3).
- **Call tree** (game code in bold, the rest library code with no entries):
  - Build -> **0xa8cbc0**, **0xa8fdb0**, **0xa8dd90**, nTSSG::AppendIndexRange (ours), vector<vector<u16>> helpers
    0xa8fc60 / 0xa8fc30 / 0xa8f440 / 0xa890d0 / 0xa88ce0 (library).
  - 0xa8dd90 -> FindLinkedElementPosition, ReadLinkedVectors3 (ours, SGUtilities), the settings service, std::sort of the
    32-byte entries by magnitude descending (0xa8a7e0 with 0xa89890 / 0xa89bb0; library), vector/vector<bool> helpers
    0xa84a60, 0xa8adf0, 0xa8a190, 0xa8ae80, 0xa8b050, 0xa8b350, 0xa88ea0, 0xa8b2d0 (library), and the STL bodies
    0x3b1e30, 0x3b1f00, 0xa89c90, 0xa89fb0, 0x299980, 0x29a240, 0x29b310, 0xa89ea0, 0x74b948, 0xa90d90, 0x298a80.
  - 0xa8cbc0 -> the same settings, ReadLinkedFloats, FindLinkedElementPosition, the sort 0xa8a570 (std::sort of 8-byte
    {bone, weight} pairs by weight descending, pieces 0xa89660 / 0xa89330 / 0xa89b00; library), vector helpers
    0xa786b0 (resize with a fill) and 0xa7ac10 (resize).
  - 0xa8fdb0 -> **0xa8bed0** (2,802 B, only caller), **0xa8b6e0** (711 B), the bone partitioner (below: 0xa8b690,
    0xa8fc60, 0xa8fc30, 0xa8f440, 0xa8bb80 and what they call), library set/map/vector helpers.
- **BoneWeights 0xa8cbc0** (4,556 B; ours since lane 261127w): settings "geomMaxBoneInfluencesPerVertex" (AnyUint32,
  default 4) and "geomBoneInfluenceThreshold" (AnyFloat32 0.01). The member bits are cleared and resized to the linkage
  count. A linkage gets its bit when, for some transform t (slot 48 count), it links a 0x5c4afc5c element of repetition
  t, block 0. Then, for the i-th of the container's 0x5c4afc5c elements (block 0, set format 0, any repetition), the
  linkage's element of repetition i is read with ReadLinkedFloats and each vertex it names gets one more influence
  layer: bone = that i-th element's repetition, its weight (the vertex number is not checked against the linkage's
  size: `// ORIGINAL-BUG:`). Vertices with no influence get the first element's repetition at weight 1. Per vertex the
  influences are sorted (std::sort, so ties are unordered), trailing ones dropped while more than the maximum (capped
  at 4) or the last is under the threshold (a NaN weight is kept: the compare is false), and the rest divided by their
  sum unless |sum| <= 1.19209295e-10 (then all its bones and weights are cleared to 0). Written per linkage: one
  0xfbd70111 element (repetition 0, block 4: the kept bones as bytes of a word, 0xff for unused) and one 0x3bd70105
  element (repetition 0, block w - 1 where w = min(most influences of any vertex, 3): the first w weights), both set
  format 3 and linked to the linkage. The difftest (`sg_process_deformations_builder_bones`, 200 cases, three
  containers a side, second passes) covers 0-4 transforms, 1-4 linkages, shared and unlinked elements, 33-40 elements,
  threshold and sum boundaries, ties and NaN weights.
- **SplitByBones 0xa8fdb0** (3,403 B; ours since lane 261127z, with 0xa8bed0, 0xa8b6e0 and the partitioner: the
  result is after this item). Lane 261127w's plan, as found true:
  1. Settings: "geomBoneInfluenceThreshold" (AnyFloat32 0.01; the same key BoneWeights reads). Nothing happens without
     linkages (slot 39) and transforms (slot 48).
  2. Selections on the clone (GeometrySelection::ConstructElements(identity, block, set, repetition)): 0xfbd70111
     (block 4, set 3, repetition 0) and 0x3bd70105 (any block, set 3, repetition 0). A vector of one 0x34-byte record
     per linkage, each built by **0xa8b6e0** (13 words: a word range (the slot 37 result: three iterator words), the
     weight count 1/2/3 (initially 2), then float, vec2 and vec3 ranges; empty cRZMemPtrIterator objects). For each
     linkage with its bit set (the k-th such): the k-th packed
     element's words (slot 37) and, by FindLinkedElementPosition of 0x3bd70105 at block 0 then 1, the weight count and
     the k-th weight element's floats (slot 33), vec2 (34) or vec3 (35).
  3. A set<u16> of linkages already copied (head node 0x14 bytes). For each group g (slots 44/45, group info {linkage,
     ...}): a partitioner is built (0xa8b690, most bones 0x3c = 60).
     - Linkage without its bit: copied once to the output container (`a3`: slot 0x9c index, 0x34 begin, 57
       CopyLinkageTo, 58 CopyGroupTo), the new index remembered in the set; later groups of that linkage only get
       CopyGroupTo.
     - Linkage with its bit: per entry v of the linkage's alias list 3 (slot 42; iterator slots 3 clone, 4 at-end,
       5 value, 6 next), the packed word at v (record iterator slot 9) and its weights (count c = 1/2/3 from the
       record). A remainder starts at 1.0. For slot u < c with bone byte != 0xff: u < c-1 and threshold <= w[u] adds
       (v, bone, w[u]) (0xa8fc60: the vertex's map bone -> weight, grown to v+1) and subtracts w[u]; u == c-1 and
       threshold <= remainder adds (bone, remainder), except that when more bone bytes than c are set it adds
       (bone, w[u]), subtracts it, and gives the remainder to the next byte's bone. Then each triangle of the group (slot 46 index lists, read 3 at a time) is
       added (0xa8fc30), the partitioner run (0xa8f440), and for each resulting partition **0xa8bed0**(partitioner,
       the linkage's element list from Build, partition index, group index, clone, output) writes one new linkage and
       group.
  4. **The partitioner** (0x28 bytes, a class of its own; all its methods are thiscall): +0 most bones, +4 vector of
     triangles (0x18 bytes: vector<u16> of 3 vertices, a set<u16> of bones (+0xc head, +0x10 size), +0x14 placed flag),
     +0x10 vector of partitions (0x30 bytes: +0 vector<u16> triangle vertices, +0xc map bone -> local index (+0x10 size
     = bone count), +0x1c map vertex -> local index (+0x20 size = vertex count), +0x28 vector<u16> local -> vertex),
     +0x1c vector of per-vertex map<u16 bone, float weight> (8 bytes each). 0xa8f440: each triangle's bone set is the
     union of its vertices' bones (0xa8c9d0, 387 B); then 0xa8cb70: one empty partition, the first triangle placed
     (0xa8f7a0, 997 B: adds the triangle's new bones and vertices to the last partition and marks it placed), then
     repeatedly: every unplaced triangle that adds no new bone is placed (0xa8fb90), and the unplaced triangle adding
     the fewest new bones (0xa8fd20 counts; first minimum, stops at 1) is placed (0xa8f710), opening a new partition
     first when the bone count would reach the most (`most <= count + new`); ends when every triangle is placed. The
     accessors 0xa8f300 (bone count), 0xa8f320 (partition), 0xa8f330 (vertex count), 0xa8f350 (bone -> local index),
     0xa8f3a0 / 0xa90bf0 (local -> vertex), 0xa8f3c0 (the vertex's influence map).
  5. **0xa8bed0** (2,802 B), per partition: weight count from FindLinkedElementPosition (block 0 -> 1, block 1 -> 2,
     else 3); a new linkage on the output (slots 0x9c, 0x34, 0x40 with the vertex count), the Build element list
     appended (0x38 per element); per local vertex the three alias indices (the clone's alias lists 0/1/2, slot 42,
     element 0x24) and the influences sorted by weight (0xa8a570), the first `count` weights stored, every bone's local
     index packed into the word (bytes, 0xff fill via 0xa8b2d0), local bone -> transform table filled; the alias lists
     written where the source linkage has them (slot 43 LinkageHas, 0x44); then 0xfbd70111 (block 4, set 3) and
     0x3bd70105 (block count-1, set 3) added (0x7c count, 0x24 AddElement, 0x30 data) and linked (0x38), and a group
     (0xb0, 0x50 with the source group's two fields) given the partition's triangle indices and the bone table (0x5c).
  Receivers: the output container `a3`/`a6` is cIGeometryDataContainer (slots by offset above, /4 for the slot);
  the 0x34-byte record's iterators are cGZ iterators (slots 3 clone, 4 at-end, 5 value, 6 next, 9 indexed).
  Fixture: the bones fixture (MakeBoneGeometry) plus groups with index lists over vertices whose bones exceed 60
  in total (the partitioner only splits past 60 bones), alias lists 0/1/2 on the linkages, and an output container
  dumped on both sides. Throws (vector length errors 0x1443b0 / 0x144162) cannot run in the harness; the original's
  operator new does.
- **Result (lane 261127z, 2026-11-28)**: every body of the class is ours, and Build calls our SplitByBones.
  - `nGZSceneGraph::cBonePartitioner` (`src/sg/cBonePartitioner.h`, the original's 0x28-byte layout, no vtable, no RTTI
    or strings naming it) is a class of its own, with all 18 bodies verified by `SG_BonePartitioner`
    (`tests/sg_bone_partitioner.cpp`): random influences and triangles, limits from 2 up to past 60, ties, partitioning
    twice, and every accessor compared.
  - 0xa8b6e0 is `BoneLinkageRanges`, a file-local record in `src/sg/cProcessDeformationsBuilder.cpp`.
  - 0xa8bed0 is the member `WriteBonePartition` (`this` is unused).
  - 0xa8fdb0 is the member `SplitByBones`.
  - 0xa8a570 (the sort) and 0xa8b2d0 (the fill) are library code, so our std::sort and std::fill do that work. A vertex has
    at most four influences, and both sorts use insertion sort at that size, so ties come out in the same order. The
    test includes ties.
  - All three bodies are reached only from our Build, so they are in effect through callers, with the originals
    trapped.
  - Facts the plan did not have:
    - The alias lists are read through the header's `mIndex` (CopyLinkageTo copies it, so it can differ from the
      group's linkage).
    - Alias list 3, or any list that is absent, gives the unit range 0..size.
    - FindLinkedElementPosition ignores the set format.
    - The piece group keeps the source group's word at +0x10.
  - The difftest is `sg_process_deformations_builder_split`: 200 cases, three containers a side, run on our own Deform
    object with its bits set directly. Each case has:
    - 0, 1-4 or 1-70 transforms and 0-5 linkages, one of them sometimes a copy;
    - alias lists that are absent or 0x100+ long;
    - weighted linkage sizes 1-12 or 30-49, and weight counts 1/2/3;
    - in a third, a "wide" linkage whose vertices carry one bone each, 58-63 or 90-200 distinct bones over its group,
      so the 60-bone piece boundary is met (the test fails if no clone splits a group; about 135 of 600 do);
    - bone bytes of 0xff, decoy packed elements of another set, repetition or block format, and packed weights first
      in some linkages' element lists;
    - groups 0-5, several on one linkage;
    - thresholds at weight boundaries, and NaN or 2.0 when nothing is weighted;
    - an output container that already holds 0-2 linkages.

    The test dumps the clone before and the output after, plus group names and bone tables. The build test now runs
    the whole Build with no stand-in.
  - Narrowings (written in the test's header): the original reads out of bounds or through null when any of these
    fail, and the game's meshes never reach those cases.
    - Every weighted group has at least one triangle, an index count that is a multiple of three, and vertices below its
      size.
    - The linkage's last vertex has an influence, so the threshold is at most 1 and not NaN when weighted groups split.
    - Alias lists and packed elements are at least the linkage's length.
    - The kth packed elements belong to the kth weighted linkage.
    - Build containers are regenerated until every flagged linkage packs.
    - The throwing paths (vector growth past its maximum, bad_alloc) cannot run in the harness.

### Test gap noted by the coordinator (lane QL)

   Same lane, test gap (coordinator mutant, QL): `info.mVersion < 10` -> `< 9` before ClassifyGroups survives, because
   the persist test's version-9 tapes come from finished builders whose group flags are already classified. A real
   version-9 file carries unclassified flags: clear the classification bits (0x80/0x100/0x400/0x800) in the tape's
   group flags when it makes a version below 10, so the rerun shows. Also MergeGroups 0xa7ed00's equal-flag branch.

## cBoneDataExtension / cSkinExtension

### D3 part 1: cBoneDataExtension and cSkinExtension (lane QP, 2026-10-30)

- Done: both extensions as whole classes in the cDataListExtension shape (`final : public cExtension, public virtual
  cIX`, C4250 off), each switched over by hooking its COM factory only (0xa98470, 0xa97720); every other body is in
  effect through callers (the clones are reached only through the class's vtables). src/sg/cBoneDataExtension.*,
  src/sg/cSkinExtension.*, tables src/hook/tables/cBoneDataExtension.cpp / cSkinExtension.cpp. 20 + 52 entries
  `verified` (db/status/cBoneDataExtension.jsonl, cSkinExtension.jsonl; mutants 21 and 42, all killed).
- cBoneDataExtension (0x4c, type name "bone_data"): three axis codes, a scale and a quaternion; Read takes the
  quaternion only from version 4 on; GetDescription formats "(H%c M%c S%c[%c%3.2f])" (the scale compared with ucomiss:
  NaN takes the long form).
- cSkinExtension (0x74, type name "skin"): a name cRZString, a word, a vector of counted pointer pairs, a vector of
  lowercased {name, key} cRZString pairs (slot 9 MapName: a null key resets the map) and a vector of counted pointers.
  Ours keeps the name as a cRZString (Read fills it through cIGZString::FromChar) and the map as std::string pairs
  (only the class's own slots read it). The pointer lists are std::vector over a one-word counted pointer (cSkinRef):
  MSVC 14.40's push_back / erase / clear reproduce the game's AddRef / Release order (temporary, copy, release;
  assign-down then release the last; forward destruction, a pair's second before its first). ORIGINAL-BUG kept: the
  copy constructor (Clone) copies the name and word but not the lists. Read / Write carry only the name and word.
- Tests: tests/sg_bone_data_extension.cpp and tests/sg_skin_extension.cpp (Slots: random calls through all three faces
  over counted fakes; ReadWrite: tapes). Pitfall: the cIX face's own slots 0-2 are not QI/AddRef/Release (cIExtension
  is a virtual base), so a QI result for the class's own iid is released through the cIExtension face.
- The cISkinExtension face's slots 1, 10, 14, 19 and cIBoneDataExtension's getters are folded accessors
  (`shared_vf_*`): no entries, not hooked; ours are our class's own.

## cFindBonesTraversal / cDynamicGeometryRect

### D3 part 2: cFindBonesTraversal and cDynamicGeometryRect (lane QR, 2026-10-30)

- Done: both classes as whole classes with our vtables. src/sg/cFindBonesTraversal.*, src/sg/cDynamicGeometryRect.*,
  src/sg/cIGeometryRender.h (the render interface, slots 3-9, and cGeometryRenderContext: width +0xc0, height +0xc4,
  device +0x2a8, state +0x2ac, dynamic arrays +0x2b0..+0x2bc; reusable by part 3's cTSParticlesGeometry), tables
  src/hook/tables/cFindBonesTraversal.cpp / cDynamicGeometryRect.cpp. db/status/cFindBonesTraversal.jsonl (9 entries;
  42 mutants, 33 killed, 9 equivalent) and cDynamicGeometryRect.jsonl (6 entries; 115 mutants, 114 killed, 1 equivalent:
  moving the vertex 1 y advance after its texture writes changes nothing).
- cFindBonesTraversal: a visitor over the node tree; hooked at its factory only (0xa95d30), the other bodies in effect
  through callers. The two template bodies shared with cFindAttributeNodesTraversal (QueryInterface 0xa95d60, Traverse
  0xa95eb0) are `verified` without a hook (row 29). SGNodeInterfaces.h: slot 3 is `Traverse`, slots 6-11
  `TraversalSlotN`. cNodeRef (counted node pointer) duplicates cSkinRef.
- cDynamicGeometryRect (0xb0): five hooks, the three slots (deleting destructor 0xa44150, Begin 0xa44180, Render
  0xa441b0) plus the constructor 0xa43ec0 and destructor 0xa440f0 (the constructor is the switch for the three inline
  construction sites 0x377920, 0xaa0eb0, 0xaa8810). Slot 5 (0xa441a0) is a 6-byte folded accessor shared with
  cTSParticlesGeometry: `verified`, not hooked. The constructor builds a vertex format (position + texcoord, stream 0)
  and asks stride and offsets; Render fetches a declaration if missing, reserves and locks the dynamic arrays (flag
  picks the A or B pair), writes nx*ny quads (UV flag shifts by half a cell), the 16-bit indices, and draws
  `DrawIndexedPrimitive(3, trunc(2*nx*ny), ...)`; it returns the first vertex.
- ORIGINAL-BUG reproduced: the quad's index base is i*nx+j while the vertices are written in i*ny+j order, so the
  indices point at the wrong vertices when nx and ny differ.
- Tests: tests/sg_find_bones_traversal.cpp, tests/sg_dynamic_geometry_rect.cpp (fakes for format, managers,
  declarations, state, device and four dynamic arrays; Render compares logs, object words and 256-byte-chunk hashes of the
  64 KB buffers over 600 seeds). Pitfall: draw each random number into a local; a short-circuit or rng() as a call
  argument desyncs the two sides.
- Not tested or not observable: the constructor's dead branch (old +0x6c non-null) is not implemented; the `flags & 1`
  sized delete is the CRT's on the original side (Rect_ReleaseLast covers ours); Begin's return value; +0x3c and +0x6a.
  The callers 0x18ae40 / 0x18dcf0 / 0x18dd70 are already ours.

## cPrintCompositionTree

### The composition tree printer (lane 261226k, 2026-12-26)

- src/sg/cPrintCompositionTree.*, a traversal over `cCompositionTreeReadOnlyTraversalT` that writes a node tree as text
  to a stream (the default is the debug stream): a debug tool, never reached in the traces. Standalone-shaped: only the
  factory 0xa74890 is hooked, the other bodies are in effect through callers. db/status/cPrintCompositionTree.jsonl.
- Interface `cIPrintCompositionTree` (iid 0xdbf9676a), its own slots: 16 SetStream, 17 SetDetails (the `Detail` bits,
  default 0x7da80), 18 SetFilter, 19 GetDetails. A node the filter refuses is not printed, but its children are asked.
  UNKNOWN: the filter interface's real name; only its slot 3 (one node, a yes or no) is called.
- What it calls: the visits 4 to 15 are the traversal's slots, one per node kind. It counts nodes by the flags 0-9 and
  prints the totals after the tree.
- Names it gives (in the original's text): the 15 low node flags (kTransformNodeMaskBit .. kInvisibleButPickableMaskBit),
  the array attributes of shapes, lights and viewers with their ids. A cue for later: the renderable's slot 88
  (`GetDetailLimit` in our headers) is printed as "LastModifiedFrame".
- Differences from the original, all without an effect a caller can see: the visits answer 0 (the original leaves eax);
  the kind counts start at 0 instead of unset; `GetRenderInfo` is asked for only when it is printed; an unfilled float
  attribute prints 0; "Unknown App Bit" is left out (no flag number reaches it).
- Tests: tests/sg_print_composition_tree.cpp with the fake scene in tests/sg_print_composition_tree_fx.h; the log
  holds the stream calls, the counts taken and dropped and each range's release order, but not the plain reads of a node.

## cLODLevelsTable / cLODLevelsStore

### D3 part 3: cLODLevelsTable and cLODLevelsStore (lane QS, 2026-10-30)

- Done: src/sg/cLODLevels.{h,cpp}, table src/hook/tables/cLODLevels.cpp, db/status/cLODLevels.jsonl (all `verified`),
  tests tests/sg_lod_levels_table.cpp (10) and tests/sg_lod_levels_store.cpp (5); 22 mutants, all killed.
- cLODLevelsTable (0x1cc) is hook-shaped like its base cBaseParser (src/gz/cBaseParser.h, used as is): the cBaseParser
  part at +0, `std::vector<LODLevel>` {size, level} at +0x1ac (nothing else touches it), then the cIGZUnknown face
  (+0x1bc) and the cIBaseParser face (+0x1c4, own vbptr +0x1c8), each with a vtordisp before it. The faces' 11-byte
  thunks (`sub ecx,[ecx-4]; sub ecx,0xc; jmp`) land on cBaseParser's bodies with `this` where cBaseParser's own faces
  sit, so each is hooked to a forwarder (TableShiftedThunk) into cBaseParserAdapters; the table's own bodies are
  Initialise (registers the LOD command), Shutdown and Reset (both empty the levels after the base call).
- The LOD command ("LOD <level> <size>", a cCommandT with vtable 0xe76914) evaluates the size, then the level, through
  face slot 32 (EvalInt) and caps the level at 30.
- cLODLevelsStore (0x1c) is standalone-shaped: only the COM factory 0xab6f40 is hooked; every other body is in effect
  through callers (trap `Hooks.nGZSceneGraph_cLODLevelsStore_Create=1`). It watches "useLODs" (0xcc6887ab, bool) and
  "lodOverride" (0x8c7df62a, uint32) as a cIGZMessageTarget2. DoMessage stores the useLODs byte as it came (not as a
  bool: IsEnabled tests the byte); lodOverride 0 means override -1 and LODs off. Refresh walks every scene node's shape
  children (iid 0xa516cd10, child lists via slot 93) and extension children (0x7d14eb66, extensions via 0xaea060, still
  the original's) and calls slot 44 on each. GetLevel: the larger of width and height truncated, a lower bound over the
  sorted sizes, past the end the last row (ORIGINAL-BUG: an empty table reads before the storage).
- Test pitfalls: the settings key is a GZServiceString with the MSVC std::string layout (not a cIGZString); the
  table's RunText fixture needs the RZMemory Malloc/Free stand-ins (0x1be3b0 / 0x1be3a1); vtordisps given to a face must
  keep its vtable word clear of the base part (a vtordisp of 0xc or more); the store's padding bytes are uninitialised
  on both sides (not compared); the store sorts with std::sort, compared on more than 32 rows with duplicate sizes
  (MSVC 14.40's sort matches the game's order there).

## cGeometryNode

### D3 part 4: cGeometryNode (lane QU, 2026-10-30)

- Done: src/sg/cGeometryNode.h, src/sg/cGeometryNodeClass.cpp, table src/hook/tables/cGeometryNode.cpp (31 hooks:
  the base constructor 0xa3dd80, the destructor 0xa3e320, the factory 0xa42590 and the slot bodies),
  db/status/cGeometryNode.jsonl, tests tests/sg_geometry_node.cpp (6 tests: Factory, Construct, Helpers, Slots,
  Persist (Read versions 1-12, then Write), Subsets).
- Shape: `cObjectGraphNodeT<cIGeometryNode, cObjectGraphNodeImpl, Traits>, cSGResource, cIGeometryRender`, 0x134
  bytes: the node +0 (vtable 0xe6987c), the persist face +8, the Impl +0xc, the cSGResource part +0x14 (vbptr +0x30),
  the render face cIGeometryRender +0x40 (QR's src/sg/cIGeometryRender.h), the members +0x44 .. +0x129, the vtordisp
  +0x12c, the virtual base cISGResource +0x130. Not final: the derived world-lot nodes (nTSSG's cBaseGeometryNode,
  cTerrainGeometryNode, cPoolWaterGeometryNode, ...) inherit Read / GetTypeInfo / Write and most slots, so our bodies
  call the node's own virtuals through the vtable as the original does (Read's Rebuild / ClearParts / AddPart).
- **Read / Write (shared by 4 classes):** the 4 are cGeometryNode and three classes derived from it (inheritance, not
  folding: callers.py shows only those vtables and their thunks), so hooking the cGeometryNode body is the class's own
  hook; a derived object runs our body on its cGeometryNode part.
- **For part 5 (the build 0xa3f180, called `(this, container)` thiscall from Rebuild 0xa3ebe0, still
  OriginalFunction):** it fills mSubsets (+0x44, a `std::multimap<cGeometryNodeCell, uint32_t>`: the key is a counted
  string-pool cell, closed when the node goes (0x2eb770), ordered by handle), mElements (+0x78, 0x7c-byte
  cGeometryNodeElement: name cell +0x38, index vector +0x40, six counted refs +0x54 .. +0x68, [2] .. [5] the device
  objects), mRecords (+0x84, 16 bytes), mRecords24 (+0xa0), mRecordsF4 / mRecords100 (+0xf4 / +0x100, 0x28 bytes),
  mNamesA / mNamesB (+0x10c / +0x118, cells) and the render words mRenderInfo (+0x4c). The tests stand it in
  (StandBuild: elements, subsets and device objects from a counter); part 5 replaces the stand-in with the real body
  and needs D1's container and D2's builders (ours).
  - DONE (lane QY, 2026-10-30): `src/sg/cGeometryNodeBuild.cpp`, test `SG_GeometryNode_Build` (fakes for the vertex
    formats manager, the formats and the device buffers; random containers; node members, buffer bytes and the call
    stream compared). Stand-in left for part 6: the device reset 0xa419e0. Untestable: the "Failed initialization"
    throws (the harness cannot throw). The original adds a vertex-format element only for known identities
    (0x18da20), reads bone data unchecked when the container has no transforms, and carries the element type
    uninitialised across groups (ORIGINAL-BUG in the port). The viz tail word [1] is never written.
- **For part 6 (render 0xa41ee0 / 0xa429b0 / 0xa435d0, device reset 0xa419e0):** the render slots take the +0x40
  face (cIGeometryRender), so `this - 0x40` is the node. Part 4 names only what its own slots touch (the element
  words slot 7 forwards, the device objects, mDeviceReady +0x128, mResourcesReady +0x129); what the draw reads beyond
  that is part 6's to name. The device event (OnEvent) calls 0xa419e0 `(this, 0, 0)` through OriginalFunction.
- Vectors that the original grows by copying (its growth paths 0x18c0c0 for the parts, 0x2b5710 for the bounds: they
  construct the new element first, then copy the old ones and release them) hold cGeometryNodeCopiedRef, a reference
  with a throwing copy and no move, so MSVC 14.40's vector copies too and the AddRef / Release order matches.
- Pitfalls:
  - The settings key passed to the property set is a GZServiceString (std::string layout), not a cIGZString:
    drawfx kind "S" calls through it and crashes; declare it "W0W0" and note `c_str()` (as QS).
  - The old part (iid 0x7ce7e022) is a cGeometryBuilderV pointer whose vbptr is at +0: the original reaches the
    builder through vbtable[1]. Fakes need a vbptr face (the test's VFace) or the original crashes at 0xa3e7b7.
  - SetBounds asks each object through its **slot 3** (0xc) for 0x5ce57549, not QueryInterface.
  - The constructor with flag 0 (base part) needs the vbptr at +0x30 preset, as a derived constructor does.
  - drawfx ranges persist across sides: a heap address reused by the second side keeps the first side's tag, so
    give each side its own buffers.
  - The subset iterators (slots 42 / 44) come from two cRZFastFixedAllocator2 pools (0x10f6024 for the 16-byte name
    iterators, 0x10f6030 for the 12-byte part iterators); the test points both at 0x800-aligned test pages.
  - Reader slots: 23 (0x5c) a raw skip (2 bytes for version 11, 0xc below 10), 24 (0x60) the parts (kIidPart), 25
    (0x64) GetObjectRef for the container.

### D3 part 6: cGeometryNode's render face, device reset, registry, subset iterators (lane QZ, 2026-10-30)

- **Family check:** the render slots 0xa41ee0 (IsSupported, 13 vtable slots), 0xa429b0 (Prepare, 17) and 0xa435d0
  (Render, 12) are cGeometryNode's own bodies, inherited: every vtable holding them belongs to a class RTTI derives from
  cGeometryNode (nTSSG's world-lot nodes). Derived overrides call the base body directly (0x2eeed0, 0x33d3a0, and
  shared_vf_320720, only cTerrainSnow / cLightSnow). Not folded across unrelated classes, so hookable as the class's own
  (as QU found for Read / Write). 0xa419e0 (ResetDeviceState) is a base helper the nTSSG derived nodes call directly.
  The registry 0xa42f30's map 0x10f6074 is touched only by it and its atexit 0xd95ce0; its holder 0x10f6088 only by
  0xa3cf50. The iterator pools 0x10f6024 / 0x10f6030 are used only by the allocators 0xa3e540 / 0xa3e570, and the two
  iterator classes are built only by GetSubsetNames / GetSubsetParts and their own Clones (0xa3f080 / 0xa3f0b0).
- **Layout the render face reads** (the face is node + 0x40): the element's +0x0 vertex count, +0x4 primitive count, +0xc
  the vertex format, +0x34 (byte) "hardware declaration built", +0x4c primitive type, +0x50 start index, +0x54 / +0x58
  software declarations (format, stream-0 only), +0x5c / +0x60 hardware declarations, +0x64 / +0x68 state blocks
  (both streams / stream 0), +0x6c base vertex, +0x70 the base the state blocks were built for, +0x74 / +0x78 the
  strides of streams 0 / 1. The node: +0xb8 indices, +0xbc stream 0, +0xc0 stream 1's source, +0xc4 the converted
  stream 1 (IsSupported fills it through 0xc627e0), +0x128 "failed", +0x129 "ready".
- **Device helpers not ours (OriginalFunction):** 0x18daa0 (a declaration from a format), 0x18d990 (its stream-0
  declaration), 0xc627e0 (the vertex convert), the node registry 0x264010 and the node family's base events 0x2570a0.
- DONE (lane QZ, 2026-10-30): `src/sg/cGeometryNodeRender.cpp` (IsSupported, Prepare, Render, ResetDeviceState, hooked),
  `src/sg/cGeometryNodeIterators.{h,cpp}` (the two iterator classes with pool operator new / delete; in effect through
  GetSubsetNames / GetSubsetParts, trapped), the registry in `cGeometryNodeClass.cpp` (hooked: its first-use holder
  0xa3cf50 calls back into 0xa42f30, so callers.py leaves the pair open; the holder is trapped behind the hook). Every
  cGeometryNode entry's `original_calls` is now game code outside the class (0x18daa0, 0x18d990, 0xc627e0, 0x264010 and
  part 5's fillers). Tests: `SG_GeometryNode_Render` (real build then 2-6 random device events and render calls over
  `tests/sg_geometry_node_device_fx.h`, the device call stream compared: milestone O acceptance (a); O-b can reuse the
  devfx World), `SG_GeometryNode_Registry` (tests/sg_geometry_node_registry.cpp), the iterators in `SG_GeometryNode_Subsets`.
  ORIGINAL-BUGs kept: the state blocks read the declarations unchecked (stateBlocks without declarations before any
  declaration faults; the test only asks for that once they exist), the first-stream size divides unchecked, the
  director, the new array and the second array's lock unchecked. Pitfalls: the iterator interface needs a virtual
  destructor in slot 7 (Release's delete otherwise frees pool blocks with the global delete: heap corruption); the
  original registry's first-use build calls the CRT's thread-safe init (a trap in the harness), so the test plants the
  state it leaves. The reset and registry stand-ins stay in the other cGeometryNode tests to note the callers' flags.
