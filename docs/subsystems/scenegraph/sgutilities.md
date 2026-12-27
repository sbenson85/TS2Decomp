# nGZSceneGraph free helpers (SGUtilities)

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
Row group SU.

## nGZSceneGraph free helpers (row group SU: SGUtilities)

The cdecl helpers our lighting, shadow, cinematic, CAS and effects code reached through `OriginalFunction`. Source
src/sg/SGUtilities.h / .cpp, hooks src/hook/tables/SGUtilities.cpp, status db/status/SGUtilities.jsonl, tests
tests/sg_utilities.cpp (readers, transforms) and tests/sg_utilities_tree.cpp (tree and extension helpers, on a random
tree of node fakes with extension chains and a framework stand-in).

### Result (lane 261111b, 2026-11-11)

| RVA | Size | Name | Notes |
|---|---|---|---|
| 0xaf7190 | 116 | ReadFloatProperty | parser slot 27 (variable text), then slot 23 (function table); our ExpressionEvaluator; changed = !(new == old) |
| 0xaf7210 | 119 | ReadIntProperty | rounds by adding 1.5 * 2^23 (0xd9ff00) and taking the bits less 0x4b400000 |
| 0xaf7110 | 114 | ReadBoolProperty | one byte, 1 unless the value == 0.0 (NaN gives 1) |
| 0xaf7290 | 387 | ReadVector3Property | 3 or 4 elements; changed when an element is more than 31 ULPs off (sign-folded bits, -0 == +0) |
| 0xae78f0 | 14 | SetNodeTag | slot 19 |
| 0xae7900 | 9 | GetNodeTag | slot 26 (hookable: 9 bytes) |
| 0xae7490 | 298 | FindNodeByName | QI transform 0xe51c10f5, tag _stricmp; children 42 / 38, skip flag (>= 0) on children only |
| 0xae7820 | 197 | FindNodeOfKindByName | IsKindOf (25) then tag; the hit's QI answer is the result |
| 0xaead10 | 107 | SubtreeHasFlag | const walk 41 / 37, no skip |
| 0xaeb0e0 | 167 | SetLayersByFlag | AddLayer 77 then RemoveLayer 79 when flagged; skip flag on children |
| 0xaed420 | 211 | ForEachShapeBind | QI shape-ref 0xa516cd10; every shape's slot 34 (a, b) first to end; all children; release last |
| 0xae1ed0 | 113 | AnimatedFaceOf | FindExtension 0x1aff3bd4; released through the face's virtual base |
| 0xaeb5b0 | 238 | FindDataList | FindExtension 0x6a836d51 from `after`'s GetNext; a miss releases what it wrote |
| 0xaeb3f0 | 294 | GetOrAddDataList | reuse: FindDataList; else framework CreateInstance(0x6a836d56), AddExtension, SetListName (ORIGINAL-BUG: unchecked) |
| 0xaeb2c0 | 166 | RelativeTransform | node's world transform first, Invert 0x19cd80, bone's Compose 0x19c080 |
| 0xaeee30 | 102 | AimNode | Quaternion::SetRotationBetween(-Z (the negated 0x1073698), dir), slot 65 |
| 0xaf22d0 | 106 | ProjectBox | orthographic byte = m[14] == 0 && m[13] == 0; projector 0xaf25a0 (thiscall, still original) |
| 0xae7d00 | 345 | GrowByShapeBounds | (box, skip, frameNode, node), recursive: TestFlag(4) && !slot 70 && slot 97 -> frameNode's world transform inverted, as a frame (flags word 1, offset, SetRotation), slot 71 box in it, Grow; children 42 / 38 with the skip flag |
| 0xae42c0 | 218 | ChannelOwnerOf | animated face slot 59 FindExtension 0x48ece762; on success the extension's second virtual base slot 12 (0x6a6fd04d); the answer released (returned uncounted) when found, the extension always released when written |

19 functions, 3,321 bytes. Mutants: in the status notes.

Call graph facts for the tests: the original's _stricmp on a null list name is a CRT invalid-parameter fast fail (the
tree test keeps list names non-null). The readers' texts must avoid evaluator throws: more than four elements, quotients
by near-zero values and malformed numbers all throw cError through the reader.

### Result (lane 261111c, 2026-11-11)

All cdecl, hooked in `src/hook/tables/SGUtilities.cpp`, verified by difftest (tests named in the status entries) with
mutants (notes in `db/status/SGUtilities.jsonl`).

| RVA | Size | Name | Notes |
|---|---|---|---|
| 0xae2dc0 | 176 | CreateChoreoQueue | framework CreateInstance of the choreography queue for a node (src/sg/SGUtilitiesChoreo.cpp) |
| 0xae39c0 | 567 | AttachChoreoQueue | QI 0x5ca76db6 -> SetNodeTag "cinecam"; AnimatedFaceOf or CreateChoreoQueue; the 0xa9de6c97 / 0xc8ebf854 extensions found or created and added |
| 0xae3c00 | 207 | DetachChoreoQueue | face slot 0 (1); vbase slot 18 then 23; the owner (slot 54) slot 15 >= 0 then slot 7 |
| 0xae4ef0 | 483 | MakeAnimationBlend | cdecl, all 12 words on the stack (the decompiler's "register arguments" were wrong); 1e-6 / 0.9999 frame-time arithmetic; result's slot 2 with 13 arguments |
| 0xae1f50 | 812 | AttachAnimation | 22 stack words; CreateInstance(0xc9de69b6, 0xc9de69ad); controller vbase slots 9-20, 24-26; the kind checks gate slot 21; param_2 slot 10 attach |
| 0xaef950 | 1,183 | MakeConeMesh | (out, radius, length, cap byte, segments): the spot light's bound mesh |
| 0xaf05b0 | 1,071 | MakeSphereMesh | (out, radius, segments, name, tangents byte): the point light's bound mesh |
| 0xaeeea0 | 1,125 | RebuildLightBounds | was t_SetSceneFlags: (scene, flags); cBranchNodesIIDFilter walk of the lights, each light's bound mesh rebuilt by type (sphere for point lights, cone from tan(half angle) for spots); callers cLightingManager's Rebuild/Update now call ours |
| 0xaf16f0 | 992 | MakeQuadMesh | (out, centre, size, uvLow, uvHigh), returns out; half size as float(double(v) * 0.5); one "layer" group of four corners; node and mesh creation unchecked (ORIGINAL-BUG); cShadow's MakeQuadGeometry now calls ours |

9 functions, 6,616 bytes. Callers switched to ours: cLightingManager (0xaeeea0), cTSModelEffect 0xc05cf0 (cone and
sphere), cShadow (0xaf16f0); their tests stand these in on both sides (`shape::StandIn`).

Test facts: NaN operand order (`AddS`/`SubS` operand order) is only seen when both operands are NaNs with different
payloads, so the mesh and light tests draw a NaN with a random payload and sign for a quarter of the input words.

### Left: call tables (still original)

- **0xaf25a0 (3,187 B, ProjectBox's projector)**: thiscall, `ret 8` (two stack words); called by ProjectBox 0xaf22d0
  with the orthographic byte at *this. Writes float bounds into this+4..0x2b, seeded with -1e6 / 1e6 (0xc9742400 /
  0x49742400); picks the matrix row offset 0x20 or 0x30 by the byte *this. Callees: 0x19d390 BoundBox::Corner (ours,
  verified) and 0x1a6840 (69 B, cdecl, unnamed: a four-float dot product returned on x87; also called by 0x1a6890,
  0x98bca0, 0xb4dad0, 0xb4ee40, 0xb501a0). Has x87 float10 parts: test it at both x87 precisions with NaN payloads.

### Scout of 0xae2280-0xaf4000 (lane 261111d, 2026-11-11)

What was left in the region with no status entry, 100 B and up (72 functions, about 48.5 KB), from the call edges,
the decompiles and the callers' names. Everything below is cdecl unless marked thiscall. "Ours" means a status entry
exists; the unowned callees outside the region are listed per batch. Names are tentative unless a test settled them.

**Library / STL instances (never reimplemented):** 0xaea660 vector<Blob<4>>::_Emplace_reallocate, 0xaf3700
vector<StrBlob<36>>::_Tidy (both already marked), and by their bodies 0xaf3220 (108 B: destroy range of 36-byte
{word, cRZString} elements, the string's free inlined) and 0xaf3290 (560 B: the same vector's reallocation, max_size
0x71c71c7, called from 0xaf4650, itself vector<StrBlob<36>>). Run `tools/libmatch.py` on 0xaf3220 / 0xaf3290 before
anyone touches them.

**Small members met on the way (under 100 B, owned by this lane's part 3 or to be named):** 0xaea7a0 is
cBranchNodesIIDFilter's constructor (thiscall (iid): +4 = iid, vptr; was mislabelled std::codecvt_base::codecvt_base),
0xaea7c0 cBranchNodesMaskBitAndIIDFilter's (thiscall (mask, iid)); 0xae8800 / 0xae8820 / 0xae8840 / 0xae8870 /
0xae88a0 / 0xae8a00 are the material-index handle (ShapeMaterialHandle in src/sg/cShape.h): copy, from an index, from a
name (manager slot 19 then 20), destructor (EH-framed wrapper of 0xae8a00), Assign, release body. 0xae6870 NameCrc
(Crc32 of a non-empty string, else 0), 0xae4470 (slot 77 != 0x2fa18737), 0xae50e0 (slot 10, slot 26(0), its slot 7 vs
1e-6), 0xaeb6a0 RemoveDataLists (every FindDataList hit removed through slot 23), 0xaebd00 / 0xaebd30, 0xaf4250 /
0xaf42a0.

| RVA | Size | What it is | Callers | Unowned callees |
|---|---|---|---|---|
| **Anim / IK / locomotion helpers (cAnimatable, cLocomotable, nGZSceneDBAnim)** | | | | |
| 0xae2280 | 2241 | locomotion set-up (cLocomotable vf52): "subset0" box parts (0xaef5b0), shape refs, _itoa names | 0x281aa0 | 0xae6990, 0xaef5b0, 0xc63510, 0x1ad812 |
| 0xae6990 | 1231 | its helper: a ring of parts from sin/cos (CRT libm), framework-made geometry 0x5ba38381 | 0xae2280 | 0x1ad812 |
| 0xae2b50 | 623 | cAnimatable vf33: framework object 0x2a6f2e97 set up | 0x279630 | |
| 0xae2e70 | 473 | AnimatedFaceOf-like (0x1aff3bd4, 0xc9de69ad) on a tagged node | 0x9d2a00 | 0xaf4250, 0xaf42a0 |
| 0xae3050 | 1890 | debug dump of the animation channels ("*** %d [%d] "), cAnimatable vf29 / vf31 | 0x26faf0, 0x276090, 0x276ed0 | 0x1ad812, 0x1ad827 |
| 0xae37c0 | 505 | IK: face (AnimatedFaceOf) slot lookups 0x6e80a11a / 0xe9075bbe, returns bool | 0x9f7eb0, 0xa002c0 (cActiveAnimIK) | 0xae76f0 |
| 0xae3cd0 | 727 | (node, float, flag): framework 0x5ca10ca7 instance on every tree node; 8 callers (CAS thumbnails, sim view) | 0x271dc0 ... | |
| 0xae3fb0 | 776 | (node, a, b, flag, out): named-node lookup through AnimatedFaceOf and 0xae75c0 | 0x26bfc0 | 0x1ad827 |
| 0xae43c0 | 161 | clamp a 3-vector to the limits at 0x1070f1c..f28; returns whether clamped | 0xa021a3, 0xa063b3, 0xae4490 | |
| 0xae4780 | 379 | look-at angles from a direction (flag picks y or z), x87 0x831270 | 0xa063b3, 0xae4490 | 0x831270 |
| 0xae4490 | 752 | look-at: RigidInvert / Compose (ours), 0xae43c0 / 0xae4780 | 0x279630 | 0xc63690 |
| 0xae4900 | 1025 | blend controller 0x8b969d59 made and set (sqrt) | 0x281aa0, cActiveAnimLoco | |
| 0xae4d10 | 458 | same family, no sqrt | 0x281aa0, cActiveAnimLoco | |
| 0xae5140 | 812 | same family (cAnimatable vf24 / 34 / 36) | 0x26be70, 0x26e100, 0x27aae0 | |
| 0xae5470 | 971 | per-channel time update (0xae50e0) | 0x272680 | |
| 0xae5840 | 2611 | dynamics behaviour set-up ("DynamicsBehavior*", "tsDynamicsBehavior.s"), branch-filter walk | 0x28e060, 0x28f890, 0x627e26 | 0xc63380 |
| 0xae6290 | 1493 | IK targets from node names ("_grip", "_hair", "_ikctr", "_ikpole", "control0") | cLocomotable vf49 / vf50 | 0xc63600, 0xc63690, 0xc63af0 |
| 0xae6900 | 141 | name with a two-letter side prefix swapped (left / right strings at 0x10714f0 / f4) into a string builder | cIKChain, cIKTarget, ... (10) | |
| 0xae75c0 | 298 | recursive find by tag (_stricmp) under transform nodes | 0x259350, 0xae3fb0 | |
| 0xae76f0 | 304 | recursive find through 0xaeb820 | 0x270fb0, 0xae37c0 | 0xaeb820 (114) |
| **Tree walks and lookups (free, on the sg_utilities_tree fixture)** | | | | |
| 0xae7e60 | 146 | recursive: flagged nodes' slot 93 list, each slot 45(0); children 42 / 38 | nTSSG managers (7) | |
| 0xaeb070 | 105 | recursive: TestFlag(5) -> slot 81(node) | 4 | |
| 0xaeb190 | 123 | recursive: TestFlag(5) -> slots 78, 80 | 4 | |
| 0xaeb210 | 162 | recursive mask filter (slot 49 flags against four masks), slot 66 | cSceneManager (6), ... | |
| 0xaeb520 | 134 | FindDataList in the subtree (children 41 / 37, skip flag) | 0x25b950, 0xb3c070 | |
| 0xaeb8a0 | 246 | the node's shape ref, or its first child's (QI 0xa516cd10) | 6 | |
| 0xaeb9a0 | 198 | first child that is a transform node (QI 0xe51c10f5) | 4 | |
| 0xaeba70 | 136 | t_ModelOfMesh: QI shape ref, else 0xaebb00 | 20 | |
| 0xaebb00 | 360 | its recursive search | 0xaeba70 | |
| 0xaebc70 | 141 | (node, x): slot 50's object slot 39(x); bool | 12 | |
| 0xaed340 | 214 | (a, node, target): the node's iterator (slot 42 as an iterator: 4 / 5 / 6), target slot 34(a, each) | 25 | |
| 0xae8090 | 431 | the texture-name walker of cTSCommonSystem::CollectTextureKeys | 0xcb9ee0 | 0xa53cf0 |
| 0xaea980 | 109 | recursive collector into a vector<Blob<4>> | cTSSimOutfitData vf108 | |
| 0xaea9f0 | 232 | recursive collector of shape refs (0x18b860 emplace) | 4 | |
| 0xaea840 | 315 | named search (_stricmp) | 0x292e60, 0xaeab90 | |
| 0xaeab90 | 189 | framework 0x9d054f52 object for 0xaea840's hit | 0x3ad940, cTSSimOutfitData vf91 | |
| **Skin / CAS model helpers (cISkinExtension 0x3ca0e8ab, "_cres" models)** | | | | |
| 0xae9f70 | 227 | FindSkinExtension(node, id, after) | 0x25dd70, 0x290380 | |
| 0xaea100 | 238 | same by name (_stricmp) | 3 | |
| 0xae9da0 | 457 | skin extension created (0xfca0e8b3) and added | 4 | |
| 0xaea1f0 | 355 | rebind a skin's shapes' materials, cloning shapes counted twice or more (slot 15 0x3c6eb1f0) | 5 | |
| 0xaea360 | 321 | undo a skin's bindings (slots 15 / 3 / 5 / 7 / 19 / 18) | 5 | |
| 0xaea4b0 | 265 | every skin extension of a node undone (0xaea360) | 10 (CAS UI) | |
| 0xaea5c0 | 149 | same, first one | 4 | |
| 0xae8fd0 | 1993 | skinning / IK morph set-up ("DynamicsBehavior*", "IKTargetMorph*"), branch filters | 0xae8a20, 0xae97a0 | |
| 0xae8a20 | 1441 | object model load ("_cres", ParseKey, ToLower) then 0xae8fd0 | cObject vf3, 0xba7d90, 0xba9910 | 0x38c800, 0x1ad812 |
| 0xae97a0 | 1523 | the same for a person part | 0x3a98d0, 0x3a9bd0 | 0x38c800, 0x1411c0 |
| **Geometry data container helpers (builders)** | | | | |
| 0xaed500 / 0xaedbb0 | 108 / 273 | thiscall: 16-byte result zeroed, then a GMDC element search (vector<Blob<4>> 0x1461c0) | builders (3) | |
| 0xaed570 / 0xaedcd0 | 105 / 252 | the same by name (_stricmp) | 6 | |
| 0xaeda40 | 130 | element header lookup (LinkedElementHeader, ours) by (node, kind, index) | 14 | |
| 0xaedfa0 | 142 | its index form, -1 when absent | 11 | |
| 0xaee2c0 | 680 | element read into vector<short> (cIndexedIterator ours) | 0xa8cbc0 | 0xa7b0f0, 0x483a60 (lib) |
| 0xaee570 | 683 | same into vector<Blob<12>> | 0xa8dd90 | 0xa7b0f0 |
| **Texture commands (cTextureCommand vf4 0xad6f30, ours; all done by lane 261111g, src/sg/SGUtilitiesTexture.cpp)** | | | | |
| 0xaebd70 | 1068 | MakeFalloffCubeTexture, done | 0xad6f30 | 0x18e0b0 (CubeDirection), 0xaebd00 (Pow), both done |
| 0xaec1a0 / 0xaec310 | 358 / 387 | MakeDensityTexture / MakeMipTestTexture, done | 0xad6f30 | 0xc631e0 (HueColour), done |
| 0xaec4a0 / 0xaec6b0 / 0xaec8e0 / 0xaecba0 | 520 / 554 / 697 / 685 | MakeNormalCubeTexture / MakeNoiseTexture / MakeRampHTexture / MakeRampVTexture, done | 0xad6f30 | |
| 0xaece50 | 477 | MakeTextureFromBuffer (cIGZBuffer copied into a one-level image, TextureManager Add), done | 0x5827e0 (ours), 0xc251a0 | |
| 0xaf2450 | 323 | CaptureViewerTextures, done (lane 261111l) | 0x36b3e0, cScreenGrabber, 0xc08050 | |
| **Meshes (the sg_utilities_mesh fixture applies as is)** | | | | |
| 0xaef5b0 | 924 | MakeBoxMesh (part 3 of this lane) | cTSModelEffect, look-at, 0xae2280, ... | |
| 0xaf09e0 | 2610 | the pool water's rect mesh ("rectMesh", "bump_%d", sqrt); done (lane 261111n) | cTSCommonPoolWater vf8 | |
| 0xaf1420 | 718 | MakeBillboardQuadMesh, done (lane 261111e) | 0xaf3860 | |
| 0xaf1ad0 | 992 | MakeQuadMeshXZ, done (lane 261111e) | 0x7357b9 | |
| 0xaf1eb0 | 838 | MakePlainQuadMesh, done (lane 261111e) | 0x73199b, cTSScreenEffect | |
| 0xaf25a0 | 3187 | ProjectBox's projector (part 3 of this lane) | 0xaf22d0 | |
| **Text billboard (cTextureTextUpdateStrategy)** | | | | |
| 0xaf3860 | 2124 | MakeBillboardTextOutput, done (lane 261111m) | 0x9d4c50 | |
| 0xaf3560 | 383 | cTextureTextUpdateStrategy's constructor, done (lane 261111m) | 0xaf3860 | |
| 0xaf37f0 | 112 | cTextureTextUpdateStrategy::Push, done (lane 261111m) | 0xaf4250 | |

SU4 result (lane 261111e): the three small makers are ours and byte-checked by difftest (480 cases each, NaN words, both
x87 precisions). Facts: all three create the node 0x7ba3838c and mesh builder 0x9bffc10d, call AddPart (slot 32), Reset(0),
then AddPosition / AddTexCoord / AddNormal and the group "layer" (0xdba3c8) through SetGroupName, MarkUnknown, AddIndex(5,k)
(0xaf1420, 0xaf1ad0) or AddPositionIndex(k) (0xaf1eb0), CommitGroup, Finish, Release; neither result is checked. Half sizes
are `float(double(v) * 0.5)` (the double at 0xda1870 is 0.5); the "+ 0" on one centre coordinate (0xaf1ad0 y, 0xaf1eb0 z)
is a real AddS and quietens a NaN. 0xaf1eb0's normal is the never-written global at 0x1073e98 {0,0,1}. All callers are
original code, so no switch was possible.

0xaf09e0 (the pool water's rect mesh) left as a call table: it is a class-sized function, not a recipe fit. Parameters are
a record at ebx (+0x8 result cell returned, +0xc width, +0x10 height, +0x14 columns, +0x18 flag byte, +0x1c / +0x20 offset
flags, +0x24 mode 0..3). Calls: framework GetClassObject for the node and the mesh builder (0x7ba3838c, 0x9bffc10d) and two
more objects held through virtual bases (released at [ebp-0x20/0x24/0x28] with slot 2 via the vbase offset), AddPart x4,
Reset(0), SetMorphTargetCount(count) with count from a 1.5*2^23 rounded sqrt, per vertex AddPosition (0x9), AddNormal (0x10),
AddTexCoord, per morph target a cRZString Sprintf "bump_%d" (0x1ad6f7, format at 0xe7d2b0) feeding the builder's slot 0x48
SetMorphNames (name string at 0xe7d2b8), AddMorphPosition (slot 0x5c) and AddMorphNormal (slot 0x60, only when the flag
byte is set, normalised with sqrt through _libm_sse2_sqrt_precise at 0x82fc60); then SetGroupName 0x6c (string 0xdb30fc), and
a face loop over (height-1) x (width-1) cells that emits triangles with slots 0x70 (begin), 0x9c (AddIndex kinds,value x2..3),
0x90 (arg 0, when the flag is clear), 0x74 (end), in a pattern chosen by mode (0, 1, else; mode 3 alternates per cell by
(row ^ col) & 1 + 1), then Finish (slot 1) and Release of the four objects. Unowned or unverified: slots 0x5c, 0x60, 0x70,
0x74, 0x90, 0x9c, 0x48 of the mesh builder (arity not checked), the two vbase-held objects, and cRZString::Sprintf
(0x1ad6f7); the float chain per morph (about 60 instructions) needs a fake builder with morph slots. Estimated a lane of its
own (Opus): fakes for the morph slots, a Sprintf name fake and the sqrt at both precisions.

Proposed lanes, bottom-up (each 5-8 KB; the region's callees are mostly ours or in an earlier batch):

1. **SU4 meshes** (5.2 KB, Sonnet): 0xaf1420, 0xaf1ad0, 0xaf1eb0, 0xaf09e0. Recipe: tests/sg_utilities_mesh.cpp as is
   (the geometry-node fakes, NaN words, both precisions); callers switch: cTSScreenEffect, cTSCommonPoolWater if ours.
2. **SU5 tree walks** (4.5 KB, Sonnet): the "Tree walks and lookups" block plus 0xaeb6a0, 0xae6870, 0xae4470,
   0xae6900. Recipe: tests/sg_utilities_tree.cpp's random tree and extension chains; 0xae8090 needs 0xa53cf0 (347 B,
   unowned: take it along) and a cTSCommonSystem caller check; 0xaea980 / 0xaea9f0 grow vectors (reserve before the
   allocation counter).
3. **SU6 geometry-container and texture-command helpers** (7 KB, Opus for the commands): the two blocks above. The
   container helpers use cGeometryDataContainer fakes (tests/sg_geometry_* fixtures); the commands need the image
   fakes of tests/sg_light_map_manager.cpp (0x1c4a276c / 0xfc49f6ee) and 0x18e0b0, 0xc631e0 (unowned, 258 / 412 B)
   first; split the commands off if 0xc631e0 turns out to be a class member.
4. **SU7 skin / CAS model** (7.5 KB, Opus): the skin block. Needs 0x38c800 (411 B) and 0xaea7a0 / 0xaea7c0 (the
   branch filters' constructors: 0xae8fd0 builds them on the stack and runs the filter walk); fakes: a skin extension
   (20 slots, src/sg/cSkinExtension.h) and a resource manager answering "_cres" keys.
5. **SU8 / SU9 anim and IK** (17 KB, Opus, split in two or three): look-at / IK first (0xae43c0, 0xae4780, 0xae4490,
   0xae37c0, 0xae76f0, 0xae75c0, 0xae3fb0, 0xae6290, 0xae2e70: about 5 KB; needs 0xc63600 / 0xc63690 / 0xc63af0,
   0xaeb820), then the controllers (0xae4900, 0xae4d10, 0xae5140, 0xae5470 + 0xae50e0, 0xae2b50, 0xae3cd0: 4.7 KB,
   reuses tests/sg_utilities_anim.cpp's blend fakes), then 0xae5840, 0xae3050, 0xae2280 + 0xae6990 (8 KB; after SU4,
   needs 0xc63380 / 0xc63510). Text billboard (0xaf3860, 0xaf3560, 0xaf37f0: 2.6 KB) goes with the
   cTextureTextUpdateStrategy class lane, not here.

SU8a result (lane 261111i, src/sg/SGUtilitiesIK.cpp, tests/sg_utilities_ik.cpp): verified and hooked QuatInverse 0xc63600,
QuatMultiply 0xc63690, ClampLookAngles 0xae43c0, LookAngles 0xae4780, CanLookAt 0xae4490, FindNodeByNameConst 0xae75c0,
FindNodeByTagCrc 0xae76f0, FindIKTargetNode 0xae37c0, CanFindIKTargets 0xae3fb0, ShowPlayingAnimations 0xae2e70 (4028 B).
0xae6900 was already done by lane 261111f; 0xaeb820 is ours (GetCachedObjectB); 0x831270 is the CRT atan2 (library).
Facts: the look-at maths keeps SSE operand order (a NaN's payload is the first operand's); LookAngles' atan2 goes through
the CRT. FindIKTargetNode reads the rig's *second* virtual base (vbtable entry 2) and asks the target's name id twice (the
face lookup gets the first answer). CanFindIKTargets (subject, other, chains, alt, bool *otherMissing): subject's first vbase
slot 18 gives an object QI'd for the model (0x4512dd13, result ignored, pointer released); chains 51/20, links 36/20 (node id
42 / alt 43, checked through subject slot 49), targets 47/23 (kind 15: 1 the subject, only with a model; 2 `other`'s animated
face, or by name 16 / alt 17 with 0xae75c0 when it has none); id 22 / alt 23, 0 skipped, 0x6e80a11a returns true; all loops
unsigned. A null name is copied into a std::string anyway (ORIGINAL-BUG, a fault). ShowPlayingAnimations (node, display):
the animated face (0x1aff3bd4) as the queue; 0xaf42a0 clears and 0xaf4250 adds labels (colour 0xffffff00; the node's tag
first, then each active, not-done entry's animation (QI 0xc9de69ad on the entry's first vbase) resource name from the
animation's second vbase slot 34 -> resource's first vbase slot 17, empty names skipped); the count loop is signed.
0xaf4250 / 0xaf42a0 stay original (OriginalFunction): they belong with the text billboard class lane.
Receivers typed (lane 261203s): the subject / animatable is a cIChoreoQueue (slot 49 IKTargetNodeConst, 51
IKTargetPair, 66 SkipFlag, 73 HasSkeleton, 74 Skeleton, 76 HeadLocalTransform, 45 / 46 FirstIKTarget / NextIKTarget; its
cIExtension base's slot 18 GetOwner); the rig a cIChoreoRequestAnim (7 TargetCount, 5 Target, 34 Animation) whose
cIChoreoRequest base's slot 46 is IsMirrored (0x9d6890, the byte at +0x44; was Flag44) and slot 28 Node; IK chains and
targets are cIIKChain / cIIKTarget; the chains come from the cAnimTarget face (slot 20 ChainsAt, now void*), the new
channels are cISharedChannelCubicKeys added with the face's slot 10 AddChannel. The animation in 0xae6290 is made with
cAnimResource's own face iid 0x7b007916 (the interface class inherits cISGResource's 0x9b4bbca3, not the one wanted).

Left for SU8b: **0xae6290** (1493 B, IK targets from node names), `mapped`: it needs 0xc63af0 (1001 B, quaternion to
Euler angles by its use, tentative name QuatToEuler) owned and verified first; QuatInverse / QuatMultiply, which it also
calls, are now ours. Then the SU8b controller rows above (0xae4900, 0xae4d10, 0xae5140, 0xae5470 + 0xae50e0, 0xae2b50,
0xae3cd0).

SU8b result (lane 261111j): verified and hooked 11 functions, 7535 B.
- IK (src/sg/SGUtilitiesIK.cpp, tests/sg_utilities_ik.cpp): QuatToMatrix3 0xc63b20 (q, stride), Matrix3ToEuler 0xc63c50
  (its gimbal epsilon is .data 0x10859e8 entry 8, 0x387f0000, never written), QuatToEuler 0xc63af0 (the wrapper),
  MakeIKTargetsFromNames 0xae6290 (2831 B with the three).
- Controllers (src/sg/SGUtilitiesBlend.cpp, tests/sg_utilities_blend.cpp, 4704 B): BlendOverlapMode 0xae50e0,
  MakeBlendForSource 0xae4d10, MakeTransitionBlend 0xae4900, StartControllerBlend 0xae5140, RetimeControllerBlends
  0xae5470 (calls our 0xae50e0), MakeControllerInstance 0xae2b50, ScaleSkeleton 0xae3cd0.
Facts: the blend (class 0x8b969d64, iid 0x8b969d59) is set up through its slot 2 (13 words: kind, overlap mode, three
params, fade in, fade out, length, five more); its getters are 10 time, 11 elapsed, 14 length, 15 / 16 fades, 20-22
params, 24 span(from, to), 26(0) a curve whose slot 7 is the lead. "No length" is 2147483392 (0x4efffffe). The fits
thresholds are length + 1e-6 (squeeze) and length + 1e-5 (report not fitting); mode 0 squeezes the fades by
length / total * 0.9999, mode 1 turns into mode 2 when half the fades overlap. MakeTransitionBlend scales its phase
terms by sqrt(length / total) (three of them also by 0.98). Retime mixes x87 (memory-operand NaN rules) with SSE; the
controller's getters (state 30, ticks 35 / 39 (0x80000100 none), blend 45, index 47, rate scale 49) are on an unsettled
controller class. ScaleSkeleton: the owner (skeleton's first vbase slot 18) is QI'd for the model (0x4512dd13); a
traversal (0x5ca10ca7) lists the nodes; bone-scale extensions (0xe9075bbe, slot 7 axis, 8 weight) pick the axis (0-2,
4 all, 3 none). ORIGINAL-BUGs kept: a failed CreateInstance is called through null; ScaleSkeleton's axis outside 0-4
writes the original's own stack frame (not reproduced; axis 5 would rescale the ratio for later nodes).

SU9 plan (done by lane 261111k, below) (0xae5840 2611 B, 0xae3050 1890 B, 0xae2280 2241 B + 0xae6990 1231 B):
0xae5840 needs 0xc63380 (branch-filter walk) and the dynamics behaviour strings; 0xae2280 needs 0xc63510 and 0xae6990
(sin/cos through the CRT) and calls our MakeBoxMesh 0xaef5b0; 0xae3050 is a debug dump (cAnimatable vf29 / vf31, the
"*** %d [%d] " format through 0x1ad812 / 0x1ad827). The blend fakes of tests/sg_utilities_blend.cpp (VObj with
vbptr, the framework stand-in, the NaN-dense AnyFloat) are the fixture to reuse.

SU9 result (lane 261111k): verified and hooked 6 functions, 8.6 KB; the SU rows with a known caller are done.
- QuatRotate 0xc63380 and QuatFromAxisAngle 0xc63510 (src/sg/SGUtilitiesIK.cpp, tests/sg_utilities_ik.cpp).
- MakePathRibbonMesh 0xae6990 and MakeLocomotionRequest 0xae2280 (cLocomotable vf52; src/sg/SGUtilitiesLoco.cpp,
  tests/sg_utilities_loco.cpp): the request (class 0x9c1d008c, not ours) is set up from 31 arguments, its path shown
  as a ribbon (0.1 apart, 0.04 wide) under the node owner's parent.
- DumpAnimationChannels 0xae3050 (src/sg/SGUtilitiesAnimDump.cpp, tests/sg_utilities_animdump.cpp): the output sink is
  compiled out; the getters and the cRZString::Sprintf texts are all that is observable.
- MakeDynamicsBehaviors 0xae5840 (src/sg/SGUtilitiesDynamics.cpp, tests/sg_utilities_dynamics.cpp; callers 0x28e060,
  0x28f890, 0x627e26): dynamics (class 0xfb00791d) with a behaviour set (0xa9de45ba); the kind is the first name of
  the static table 0x1071460 (four {cRZString, float scale}, 0x24 each, built by 0x13f3a0: auskel 1, tuskel 1, cuskel
  0.6, puskel 0.4) the skeleton answers slot 52 for (by NameCrc); scale = skeleton slot 67 x the table's (x87: NaN
  pairs pick as Mul87). The owner (skeleton vbase 1 slot 18) is QI'd for the tree (0x4512dd13); slot 44 fills a
  {cursor, begin, end} range over a cBranchNodesMaskBitAndIIDFilter (mask from skeleton slot 66, iid 0xe51c10f5).
  Each tagged node with a "tsDynamicsBehavior.s" list of skin type 10 gets a behaviour (0x8c1eb8dc): value (-1 none,
  0 loose 50 deg, 1 slider 0.03, 2 hinge narrowed toward the rest offset), rest pose, limits overridable by
  DynamicsBehaviorLimit0..5 (degrees except value 1), stiffness 35, damping 10, and a spring (0x1b115b24, values 0/2,
  pull y = scale x 0.3 / 0.2) or damper (0x5b0aff38, value 1) attached under key 0x9b5b3506. ORIGINAL-BUGs kept: the
  dynamics, set and behaviour CreateInstance results are used unchecked.

Result (lane 261111d, part 3): verified and hooked Dot4 0x1a6840, the projector 0xaf25a0 (ProjectBox now runs ours
end to end), MakeBoxMesh 0xaef5b0 and the six shape material handle members 0xae8800 / 0xae8820 / 0xae8840 / 0xae8870
/ 0xae88a0 / 0xae8a00 (4401 B; tests/sg_utilities_project.cpp, tests/sg_utilities_mesh.cpp). cTSModelEffect::Attach
calls ours for all of them. Mutants 25 of 30 killed; the 5 survivors are equivalent (NaN-only or exact-negation
differences that Fold's minss/maxss discard). Left: nothing with a call table (the handles are hooked, so their
other image callers get ours too).

Result (lane 261111f, SU5 part 1): verified and hooked eight tree walks and small helpers (src/sg/SGUtilitiesTree.cpp,
tests/sg_utilities_tree.cpp): NameCrc 0xae6870, LookAtClassIsNotDefault 0xae4470, RemoveDataLists 0xaeb6a0,
FindDataListInTree 0xaeb520, SetLayerTagInTree 0xaeb070, SetLayerBitsInTree 0xaeb190, SetBoundFlagInTree 0xaeb210
(returns before touching children when (maskB & flags) && !(maskD & flags)), ResetShapesInTree 0xae7e60 (shape slot 45
with 0 on flag-4 nodes). 32 mutants, 32 killed. Callers in src/ts still go through OriginalFunction (their stand-in
tests patch 0xae7e60 / 0xaeb070 by RVA); the hooks make them reach ours anyway.
Continued (same lane, part 2): verified and hooked seventeen more in the same files: ShapeRefOfNodeOrChild 0xaeb8a0,
TransformOfChild 0xaeb9a0, ShapeRefOfNodeOrSubtree 0xaeba70, ShapeRefInSubtree 0xaebb00 (the four QI walks, tested with
a dirty-QI fake: slot 0 writes a counted pointer and answers false; QI true with pointer, false with pointer, false with
null), PassToSlot50Object 0xaebc70, BindNamedBuilderItems 0xaed340, AppendSideSwappedName 0xae6900, IndexOfNamedPair
0xaea840, ApplyNamedPairs 0xaeab90, CollectNodes 0xaea980 and CollectShapes 0xaea9f0. The two collectors need no game
allocator scope: the originals grow vector<Blob<4>> through std::allocator instances over the process heap
(operator new 0x824632), so our std::vector<void *> crosses freely. In TransformOfChild and ShapeRefInSubtree a
non-null held pointer ends the loop, so the held cell is null at the top of every iteration: the per-iteration
release and the final Release are unreachable (those mutants are equivalent survivors).
Callers switched to ours: nTSSGNHoodOccupantManager BuildScene (0xae7e60) and RebuildMergedLayers / AddRoadOccupant
(0xaeb070); tests/ts_nhood_sg_manager.cpp stands them in with shape::StandIn on both sides (logs unchanged).
Other callers of the new functions (cTSCASSystem 0xaeba70, Occupants 0xaeba70 / 0xaeb9a0 / 0xaeb8a0 / 0xaed340) still
use OriginalFunction; the hooks route them to ours.
Left with a call table (done since, lane 261111l): 0xae8090 (431 B, collects the names under an object for cTSCommonSystem::CollectTextureKeys;
callees: STL instance 0xa53cf0, 0xaeb730, 0xaeb6f0, 0xaeb760, and 0xae8900 = GetCachedQueriedObject, ours). Not
implemented: the three 0xaeb7xx / 0xaeb6f0 callees are unowned.

Result (lane 261111g, SU6): verified and hooked 19 functions, 13.5 KB. Geometry containers (src/sg/SGUtilitiesGeometry.cpp,
tests/sg_utilities_geometry.cpp): 0xaed500, 0xaedbb0, 0xaed570, 0xaedcd0, 0xaeda40, 0xaedfa0, 0xaee2c0, 0xaee570.
Textures (src/sg/SGUtilitiesTexture.cpp, tests/sg_utilities_texture.cpp): the callees CubeDirection 0x18e0b0, Pow
0xaebd00 and HueColour 0xc631e0, the seven generators, and MakeTextureFromBuffer 0xaece50. The texture tests log every
image, texture and COM call in order, run both x87 precisions and NaNs of both signs, and read their constants from the
image. Facts:
- The generators build an image through the framework (0x1c4a276c), Init it, fill every level, then make a texture
  (0xfc49f6ee, or the cube class) and Load it. *out is overwritten without releasing the old value; that is
  reproduced (ORIGINAL-BUG in MaterialCommands.cpp).
- 0xaece50 takes a cIGZBuffer and calls Lock(0x40) / Unlock(0x40). It copies GetBytesPerPixel*width bytes per row,
  from GetColorSurfaceBits / Stride into the image's level 0, and adds the texture to the TextureManager (slot 20,
  flags 1) only when the flag byte is set.

Callers switched: cTextureCommand vf4 0xad6f30 (its seven generators), the SimAntics primitive 0x5827e0
(src/simantics/PrimAA6D.cpp, for 0xaece50) and cTSCASBodyPartSystem::RefreshGeometry 0xce7ee0 (for 0xaeda40). Their
tests (gz_material_commands_texture, simantics_prims_aa6d, cas_body_part_system_geometry) now stand both sides in with
shape::StandIn.
Mutants: 16 of 16 killed on the geometry helpers. On the texture code, 25 of 31 were killed and 6 survivors are
equivalent:
- "hue d >= 0": at d = +-0 both branches give the same value.
- The from/to operand order in the ramp lerp: u is NaN only when t is, and the first addend is then already NaN.
- The channel clamp at 0xfe: at x = 255 both give the byte 0xff.
- RampV's denominator through int32: it differs only for heights above 2^31, which no image reaches.
- Falloff's operand order in (range1 - range0) * magnitude and in inverse * dir: any NaN level clamps to byte 0
  whatever its payload, and dir and inverse are never NaN.

Left with a call table (done since, lane 261111l: CaptureViewerTextures): 0xaf2450 (323 B). It is cdecl (out, source), not thiscall, and it fills a texture handle state.
- It sets out[0] = 0 and out[1] = 1.0f, then out[0x20] = source slot 0x1c4/4 (a bool). If that is set it returns.
- Otherwise a cTextureHandle is built from slot 0x1b0's id (InitFromId 0xae8260), assigned to out+0x1c (0xae82e0) and
  destroyed (0xae82b0). If out+0x1c is invalid (0x18c080) it returns.
- Then out[0] = slot 0x1a4 (count), out[1] = field +8 of the record returned by slot 0x1b8(&local), and the counted
  pointer at out+0x18 is replaced by slot 0x1ac's object (AddRef slot 1 on the new, Release slot 2 on the old).
- For i < count, out+8+4i is replaced by slot 0x1a8(i)'s object the same way.
  The array has room for four (it ends at +0x18), so a count above 4 would overwrite the out+0x18 cell.
- Not implemented: the source class (slots 0x1a4-0x1c4) is not identified and the handle members' arity is unchecked.
  It needs a source fake with those six slots plus the cTextureHandle fixtures; about one small lane.

Result (lane 261111h, SU7): verified and hooked the whole skin block, 12 functions, 7012 B (src/sg/SGUtilitiesSkin.cpp,
tests/sg_utilities_skin.cpp): FindSkinExtension 0xae9f70, FindSkinExtensionByName 0xaea100, AddSkinExtension 0xae9da0,
RebindSkin 0xaea1f0, UndoSkin 0xaea360, UndoSkinsWithWord 0xaea4b0, UndoAllSkins 0xaea5c0, SetUpSkinning 0xae8fd0,
LoadObjectModel 0xae8a20, LoadPersonPart 0xae97a0 and the branch filters' constructors 0xaea7a0 / 0xaea7c0.
- 0xaea7a0 is cBranchNodesIIDFilter's constructor (the iid, then vtable 0xe7cf54; thiscall, ret 4), not
  std::codecvt_base as the library match said: db/library-exclusions.jsonl has the line, and library-matches / names
  need regenerating (coordinator). 0x38c800 is vector<T*>::_Emplace_reallocate (library): the skin vectors are
  SkinVector, std::vector over GZServiceAllocator (the allocator service, cell 0x10c95d4), so ours grows the same way.
- Interface facts the code relies on: cIObjectGraphNode slot 24 FindExtension(iid, out, start) searches from `start`
  inclusive (first extension when null); slot 44 MakeIterator44(out, a, filter) fills three counted
  cISceneNodeIterator (cursor, begin, end); cISkinExtension's 20-slot face (src/sg/cSkinExtension.h); cIExtension slot
  15 Clone returns an uncounted base, 18 GetOwner, 20 GetNext.
- LoadObjectModel loads "<name>_cres" (ParseKey with type 0xe519c933) through the framework service (cell 0x10c9378,
  slot 5 (0x56b906e, 0x656b8efc)) and the manager's slot 3 Load(key, 0xe519c92c, out, 0, 0); the word then comes from
  the resource's slot 64. Items' tags are lower-cased before the (case-sensitive) bone tag compare; LoadPersonPart does
  the same and falls back to the pair node's parent's tag.
- SetUpSkinning: "bone_adjust" lists move the bone whose tag strcmp-matches; a filter < 0 walks with the IID filter,
  else the mask filter (mask = filter); dynamics lists ("tsDynamicsBehavior.s") are cloned onto bones by skin word;
  IK lists by word, where skin word 3 also takes types 7 and 8.
- ORIGINAL-BUGs reproduced (in the source): unchecked creations, holders, owners and clones; the IK base list is
  forgotten after the first bone it is cloned onto (a second matching bone faults); strcmp on a null bone tag.
Tests: hand-rolled worlds (nodes, skin / data-list extensions over a virtual base, shapes, iterators, the bone
traversal, the director, the service, the resource manager, the allocator, ParseKey) logging every call by object id
and every object's state at the end; QI and FindExtension misses in all three forms (null, out untouched, counted
pointer with false); false answers as 0 and 0x100. Repeat 50 clean. Mutants: 55, 54 killed, 1 equivalent survivor: dropping SetUpSkinning's `base = nullptr`. The
original keeps the base list in edi (0xae961a) and overwrites it with the delta search at 0xae965b, so a second matching
bone faults on null; worlds where that cannot happen (one bone per tag case blind, one skin per type) never read it.
No callers switched: no src caller reached these through OriginalFunction (the IID filter was already built inline).
Nothing left with a call table.

Result (lane 261111l, the helper block's leftovers): verified and hooked 15 functions.
- Maths in src/sg/SGUtilitiesIK.cpp (tests/sg_utilities_ik.cpp): QuatSlerp 0xc63790, Matrix3RotationX / Y 0xc64040 /
  0xc640c0, Matrix3Multiply 0xc64140 and ToleranceForBits 0xc643a0.
  - Slerp blends linearly (then normalises) when |dot| >= 0.95f (0x3f733333).
  - The sign is the dot's sign bit, so -0 counts as negative.
  - The multiply's sums start from a real +0 add, and `out` may alias either input.
  - The tolerance table 0x10859e8 is never written: (2^i - 1) * 2^-22.
- Free helpers: ChannelSourceOf 0xae43a0 (src/sg/SGUtilities.cpp), and in src/sg/SGUtilitiesTree.cpp SwapSidePrefix
  0xae68a0, IsAncestorOf 0xaeaae0, NodeKindName 0xaeab10, SetFlagInTree 0xaeac50 and CollectTextureNames 0xae8090.
  - SwapSidePrefix reads "l_" / "r_" through the never-written pointers 0x10714f0 / 0x10714f4.
  - CollectTextureNames fills a std::vector of counted ServiceCells: 0xa53cf0 is MSVC's _Emplace_reallocate.
    - A null material from GetInfo is read through (ORIGINAL-BUG).
- The viewer texture state, 0x24 bytes (src/sg/SGUtilitiesViewer.cpp, tests/sg_utilities_viewer.cpp): CaptureViewerTextures
  0xaf2450 (the old FillTextureHandleState) and ApplyViewerTextures 0xaf23f0.
  - A texture count of 5 writes over mRef94 (ORIGINAL-BUG, reproduced).
- GeometrySelection::ElementHeader 0xaeda10 / GroupInfo 0xaedb10 (thiscall, ret 8; src/sg/GeometrySelection.cpp).
  - Both hand the caller's out buffer straight to the container (no local copy); the fakes check it.
- Callers switched: cTSCommonSystem::CollectTextureKeys (0xae8090) and the nTSSGNHoodOccupantManager scene / occupant
  code (0xaeac50); their tests stand ours in on both sides.
- No entry, library: 0xc643b4, the STL `_Tree_temp_node` constructor.
- Left `mapped`:
  - 0xaeb7c0 is ServiceCell::Dispatch9, a member of ServiceCell (StaticGetters2): the slot-9 sibling of 0xaeb800.
  - 0xaf09e0, the pool water rect mesh: it still needs the morph-slot builder fake described above.
- Mutants: 28 run (2 of them reruns after a test fix), 25 killed, 3 survived: 2 equivalent, 1 killed on its rerun.
  - QuatSlerp's slerp-branch sum with its products swapped: a finite dot leaves NaN only from t (in both products) or
    one product alone, so the add's bits are the same.
  - The counted-cell setter's early return also skipped when both are null: nothing changes either way.
  - A GroupInfo mutant through a local copy first survived; the fakes now check they get the caller's buffer, and it
    (and the same mutant on ElementHeader) is killed.

Result (lane 261111m, the text billboards): verified 14 functions, 4867 B.
- cTextureTextUpdateStrategy (src/sg/cTextureTextUpdateStrategy.h/.cpp, tests/sg_texture_text_strategy.cpp), 9 entries,
  1872 B, all in effect through callers.
  - Members: ctor 0xaf3560, QI 0xaf4100, Update 0xaf44b0, deleting dtor 0xaf3780, Push 0xaf37f0, Clear 0xaf40b0.
  - The STL vector instances 0xaf3290, 0xaf34f0 and 0xaf3220 are replaced by our `std::vector<Line>` member. 0xaf3220
    needs `callers_handled` for its EH funclet / unwind-action calls (FuncInfo 0xfc9d78 and 0xfc9c70).
  - Layout: 0x1c bytes (iid 0xcb86c1bd), font +8, push count +0xc, the line vector +0x10. A line is 0x24 bytes: colour,
    then a cRZString.
  - The ctor finds "DebugFont" through the font system (quality 1). Its line count is height / line spacing, at least 1.
    ORIGINAL-BUG: a spacing of 0 divides by zero, and the font is unchecked.
  - Push ORs in 0xff000000 and writes the ring at count % size.
  - Update clears every locked row, then draws the last `size` lines, oldest first, at x 4 one spacing apart. Each line
    is drawn in its PackColor colour, with 0x8000000 as the font's second colour. The ARGB face is released before use
    (ORIGINAL-BUG).
  - QI answers any iid and fails only on a null out. The dtor frees the lines before it releases the font.
- The free functions are in src/sg/SGUtilitiesText.cpp (tests/sg_utilities_text.cpp), all hooked:
  MakeBillboardTextOutput 0xaf3860, RemoveBillboardTextOutput 0xaf4120, AddNodeTextLabel 0xaf4250, ClearNodeTextLabels
  0xaf42a0 and FindNodeTextOutput 0xaf42e0.
  - Node tag "@@TextOutput_<name>"; texture and material name "@@TextOutput_<node word>_<name>".
  - Blending stays on unless alpha == 1.0f, so a NaN alpha blends. The background is "(%g,%g,%g,%g)" as r, g, b, a.
  - The difftest caught a most-vexing-parse bug in our first MakeBillboardTextOutput.
- Callers switched: ShowPlayingAnimations 0xae2e70 calls ours; tests/sg_utilities_ik.cpp stands both in with
  shape::StandIn.
- Mutants: 16 run, 16 killed (10 on the class, 6 on the free functions), none survived.
- Left `mapped`: 0xaf09e0, the pool water rect mesh. It still needs the morph-slot builder fake described above, and it
  is a lane of its own.

Result (lane 261111n, the pool water rect mesh and the lighting leftovers): verified 4 functions, 5527 B, all hooked.
- MakePoolWaterRectMesh 0xaf09e0 (2610 B; src/sg/SGUtilitiesMesh2.cpp, test SG_Utilities_MakePoolWaterRectMesh in
  tests/sg_utilities_mesh.cpp). The lattice side is ceil(sqrt(morphs)); every builder call is logged with its float
  bits. Node and mesh creation are unchecked (ORIGINAL-BUG). Mutants: 11 run, 11 killed.
- BuildLightSetNodes 0xb3f770 (117 B) and AppendLightSetNodes 0xb3f7f0 (2287 B), src/sg/cLightingManagerSetNodes.cpp,
  tests/sg_lighting_set_nodes.cpp. The light set's enabled bits as light-reference nodes with their kinds (bit 7 the
  outdoor ambient, 0..6 the directional lights, 8 the fog, 9 the environment, 10 the particles texture light). Caller
  BuildSunHeightMapLights 0x2cfd60 switched from OriginalFunction (tests/sg_lighting_rebuild.cpp stands ours in).
  Mutants: 13 run, 13 killed.
- LoadAmbientMapImage 0xb409f0 (513 B), src/sg/cLightingManagerAmbientMap.cpp, tests/sg_lighting_ambient_map.cpp. The
  image resource (type 0x856ddbac) copied pixel by pixel into the slot's cImageData; on failure the slot is emptied,
  then its image released. The image is used unchecked after GetClassObject (ORIGINAL-BUG). Caller DoMessage 0x2d44b0
  switched (tests/sg_lighting_messages.cpp now stands ours in for its former code patch). Mutants: 11 run, 11 killed (the failure path's release-before-empty survived until the test logged the slot at
  every AddRef / Release).
- Left `mapped`, annotated tentative in Ghidra (lane n): the lot imposters' image writer, 0xb401c0 constructor (213 B; a
  12-byte object: counted cRZFile, the framework's class 0xca316c55 / iid 0x2a316c43, a both-present byte), 0xb402a0
  Write (644 B; a 0x2a70-byte codec settings block, file and codec vtable calls; callees 0x825300 and 0x8281e0 unread),
  0xb40540 (22 B, forwards with 0) and 0xb40970 (93 B, the settings for formats 1 / 4 / 5). Callers 0x366980 and
  0x36b3e0 are original lot imposter code; it is a codec writer class of its own, for a lane with the codec's
  interface (0x2a316c43) mapped.
- Not scenegraph: 0xb40c00 belongs to the UI (callers 0xc24f90 and 0xc251a0, ui-game); left alone.
