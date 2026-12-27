# Animation: section 7, Next lanes (lane XN's row table and the A1-A7 splits)

Part of the animation notes (`docs/subsystems/animation.md`: scope, dependencies, classes and layers, test boundaries, coverage, **Left** and the **Lane plan**).
The core page's "Lane plan (2026-11-22 scout)" replaces the order of rows AN-6c to AN-15 for planning and keeps their facts, which are here: the row table, each split's scout tables, fixtures and big-body notes, and the receivers scout (261121j). "Section N" means the core page's section N, except that section 3 is `layouts.md` and section 7 is `next-lanes.md`.

From the leaves up, each 20-60 KB. KB is to do (filed plus guess, less done). Lanes in the same layer can run two at a
time; they share only `animfx.h`, so part 1 goes first. Model: Sonnet medium where the recipe is known, Opus where the
structure is new.

| lane | clusters | KB | needs | risk | model |
|---|---|---:|---|---|---|
| AN-1 | A1 keys, split below (AN-1a done; AN-1b to AN-1h) | 53.5 | - | see below | see below |
| AN-2 | A2 + A0 channels, Uber, outlets, Hair, free helpers, split below (scout and AN-2a done by 261117m; AN-2b to AN-2h) | 57.3 | AN-1 | medium: Hair's 0x9f1170 rigid maths, 4,306 B | see below |
| AN-3 | A3 events, targets, IK chain, blends, timers, split below (scout by 261118j; AN-3a to AN-3g) | 33.3 | AN-2 | see below | see below |
| AN-4 | A4 paths, loco cycles and sets, split below (scout by 261119c; AN-4a to AN-4f; AN-4c done by 261119f except Cubic's Prepare, done as AN-4f by 261119i) | 26.0 | AN-2 | see below | see below |
| AN-5 | A5 resources, split below (scout and AN-5a done by 261120a; AN-5b to AN-5i) | 56.0 | AN-1, AN-3 | see below | see below |
| AN-6 | A6 + A7 active animations, split below (scout and AN-6a by 261121a: the base verified, 1,985 B; AN-6b to AN-6h open) | 43.6 | AN-2 to AN-4 | see below | see below |
| AN-7 | A8 IK and look-at; the Dog variant as a near-copy | 53.1 | AN-6 | high: x87 | Opus |
| AN-8 | A9 choreography base | 49.4 | AN-6, AN-7 | medium: re-entry | Sonnet medium |
| AN-9 | A10 custom queue, handlers, requests | 42.1 | AN-8 | medium: 7.5 KB guessed | Sonnet medium |
| AN-10 | A11 cObject, first half: layout, templates, ctor. Fixture part 3 | about 35 | scenegraph node templates | high: new structure | Opus |
| AN-11 | A11 cObject, second half (0x25dd70 vf3 4,716 B, 0x268b70 vf8 4,123 B) | about 34 | AN-10 | medium | Sonnet medium |
| AN-12 | A12 cAnimatable, big slots vf29-34 (vf34 0x27aae0 10,821 B, vf33 5,288 B, vf29-31 about 3.6 KB each) | about 35 | AN-9, AN-11 | high | Opus |
| AN-13 | A12 cAnimatable, the rest | about 36 | AN-12 | medium | Sonnet medium |
| AN-14 | A13 cLocomotable (0x27f720 5,387 B, the walk-style parser) | 52.1 | AN-13 | medium | Sonnet medium |
| AN-15 | A14 recorder. Deferred | 29.4 | fake VfW imports | low, and nothing needs it | Sonnet medium |

Total 646 KB in 15 lanes. AN-10's split point is by class of slot, and can move once the layout is written down.

**A1 split (hand-back of lane 261116l, AN-1a).** AN-1a wrote the layout (`src/sg/AnimKeyImage.h`), `tests/animfx.h`
part 1 (synthetic images for every version, a real-resource check) and the first classes; the rest is cut into rows
that touch disjoint files and can run in parallel (each appends its own section to `animfx.h` if it needs one).
"Ran" is local/argclass/run5-all.txt. Group: AnimKeys. Recipe: `tests/anim_keys*.cpp` (the element is image memory;
the original runs through a copy of the image vtable, ours through a copy with our slots; both x87 precisions).

| row | functions (RVA, bytes) | KB | ran | callees left | risk | model |
|---|---|---:|---|---|---|---|
| AN-1a (done by 261116l) | layout, fixture; cSharedChannel 19 bodies 2,355; v3 proxy 10 bodies 797 (`tests/anim_keys_v3.cpp`); Proxy4 PlaceVTable, vf24, vf26, vf48 + 0xa2dd20, vf52, vf53 910 (`tests/anim_keys_v6.cpp`) | 4.1 | QI 15, slots 15/16/17/18/25; Proxy4 vf24/26/48/52/53 0 cases | - | - | Opus |
| AN-1b Proxy2 (v4) (done by 261116r) | verified: PlaceVTable 0xa2a1a0 9, vf4 0xa2b830 213, vf45 0xa2b4e0 729, vf48 0xa2aec0 581, vf49 0xa2b160 610, vf56 0xa2a260 1,958 (4,100 B, `tests/anim_keys_v4.cpp`). Written and tested, `mapped` until Proxy3 is ours (row 29): the P2/P3 shared 0xa2b410 202, 0xa2acc0 427, 0xa2aae0 479, 0xa2b810 31 (`src/sg/cSharedChannelCubicKeysProxyShared.cpp`). Left: shared 0xa2a1b0 163 (slot 18); the family bodies 0xa2a080, 0xa29850, 0xa299c0, 0xa2a040, 0xa29e30, 0xa29d80, 0xa29a00, 0xa29a30, 0xa29960, 0xa29f70 | 5.3 | 0 (no v4 ships) | none | medium: packed 4/6/8-byte keys, no game data | Sonnet medium |
| AN-1c Proxy3 (v5) (**done**, lane 261117c: 13 verified, 9,608 B: Proxy3 8,306 in `src/sg/cSharedChannelCubicKeysConstProxy3.cpp`, the P2/P3 folded 0xa2b410, 0xa2acc0, 0xa2aae0, 0xa2b810 and slot 18 0xa2a1b0 1,302 in `src/sg/cSharedChannelCubicKeysProxyShared.cpp`; `tests/anim_keys_v5.cpp`; slot 18's receivers unidentified, scripted fakes) | 0xa2caf0 vf45 3,714, 0xa2b920 vf56 2,573, 0xa2c450 vf48 776, 0xa2c790 vf49 811, 0xa2da30 vf4 213, helpers 0xa2c3e0, 0xa2d9c0 | 8.3 | 0 (no v5 ships) | AN-1b's shared bodies (run them first or call the originals) | high: x87, no game data | Opus |
| AN-1d Proxy4 key accessors (**done**, lane 261116n: 7 verified, 7,426 B, `tests/anim_keys_v6_keys.cpp`; layouts in section 3) | 0xa32420 vf45 54 + 0xa11620 3,955 (type 0-0x12 decoder), 0xa32280 vf46 361, 0xa31cd0 vf47 435, 0xa31f00 vf49 835, 0xa31480 vf50 759, 0xa31800 vf51 1,027 (vf48 and 0xa2dd20 done by AN-1a; `tests/anim_keys_v6.cpp` has the vtable copies and the slot 15 stand-in) | 7.4 | 0 cases each (armed) | 0xa2dc00 decode (230, AN-1e) | high: int16/int32 scaled keys, fistp rounding of times | Opus |
| AN-1e Proxy4 bulk evaluator (**done**, lane 261116q: 2 verified, 7,692 B, `tests/anim_keys_v6_eval.cpp`; vf56 0xa2e060 (AN-1f) calls the hooked 0xa2dc00) | 0xa2f3a0 vf54 7,462, 0xa2dc00 230 (value decode, SSE scale constants) | 7.7 | vf54 7 cases | AN-1d's accessors through the vtable | high: biggest body, x87 | Opus |
| AN-1f Proxy4 sampler and names (**done**, lane 261117a: 5 verified, 5,499 B, `tests/anim_keys_v6_sample.cpp`; the target item class is still unidentified) | 0xa2e060 vf56 4,761, 0xa32460 vf22 179, 0xa313d0 vf23 175, 0xa31300 vf25 171, 0xa32600 vf4 213 | 5.5 | vf56 15, vf25 9 | NameCrc 0xae6870, AppendSideSwappedName 0xae6900 (ours?) | high: x87 | Opus |
| AN-1g UniformFrames + cSharedChannel rest (**done**, lane 261117e: the 16 own bodies verified, 3,094 B, `tests/anim_keys_uniform_frames_faces.cpp`; GetFrame 0x9e6290 and Count 0x9e6430 are folded across unrelated classes and stay unhooked; 8 of the bodies were missing from db/functions.jsonl and are now manual entries in db/missed-functions.jsonl. Part 2: the key proxy family's folded bodies 0xa2a080, 0xa299c0, 0xa2a040, 0xa29e30, 0xa29d80, 0xa29a00, 0xa29f70, 0xa29a30 (Hermite), 0xa29960 verified through every v3-v6 table, 1,088 B, `src/sg/cSharedChannelCubicKeysProxyFamily.{h,cpp}`, `tests/anim_keys_proxy_family.cpp`; 0xa29850 (slot 6) is folded with cEventChannelConstProxy, cIKTargetConstProxy and cIKChain: row 30, left for those classes) | **Lifetime verified by lane 261116o (ctor 0x9e5a60, dtor 0x9e5b20, deleting dtor 0x9e5b80, factory 0x9e62c0: src/sg/cSharedChannelUniformFrames.{h,cpp}, tests/anim_keys_uniform_frames.cpp, `std::vector<nTSSG::SGVirtualRef>` at +0x84, hookspec: all four standalone). Left for the next lane: every own body listed below (plain getters/setters/counts, the float slots 0x9e5c70 (787 B, SSE, many face2 slot calls) and 0x9e5f90 (395 B), push_back/erase with EH, Read, Write, GetTypeName); the constructor/destructor tests are the pattern (compact fakes, junk vtables before the destructor, flag-0 start from table copies).** Recon: 0x9d9a70 (120 B) is library: `std::list<K>::_Free_non_head` (cdecl, 2 args; unlinks, releases each node's counted ref at +0x10 through its virtual base slot 2, `operator delete(node,0x14)`; callers 0x9da480, 0x9da310), never ported or hooked. UniformFrames object 0xa4 B: vbptr +4 (vbtable 0xe63444 {-4,0x90,0x98}), cSharedChannel fields +8..0x83, `std::vector<counted ref>` {first,last,end} at +0x84, vtordisp +0x90, face1 (cISharedChannel, vtable 0xe633ac, 29 slots) +0x94, vtordisp +0x98, face2 (8 slots, vtable 0xe63424) +0x9c. Ctor 0x9e5a60 (180 B, flag arg, `ret 4`; calls cSharedChannel::Construct then re-stores vtables and vtordisps, zeroes the vector), dtor body 0x9e5b20 (86 B: vtables, vector `_Tidy` 0x246de0, tail-jump 0x9d90c0), deleting dtor 0x9e5b80, factory 0x9e62c0 (`new 0xa4`). Own bodies (hook at the body, not the fused thunk): face1 slot 0 QI 0x9e64d0, 3 Read 0x9e6540 (375 B EH), 4 GetTypeName 0x9e67f0, 5 Write 0x9e68e0 (308 B EH), 12 0x9e6120, 13 0x9e6450, 14 0x9e5f90, 18 0x9e5c70, 26 0x9e6220, 27 0x9e63b0; face2 slots 0/1 GetFrame 0x9e6290, 2 push_back 0x9e5bb0 (EH), 3 erase-at 0x9e66d0 (EH), 4 IndexOf 0x9e6360, 5 Count 0x9e6430, 6/7 float constants 0x9e62b0/0x9e67e0 (0.03, 33.333); 0x9e6330 returns type id 0x5b1aa574. Face1 slots 1,2,6-10,15,19,20,22-25,28 pass through to cSharedChannel bodies (thunks only); 11,17,21 shared_vf thunks. Frame rate constants 30.0 and 1000.0. Lane 261116l's gap (swapped free order in cSharedChannel dtor) is covered by new test AnimKeys_SharedChannel_DestructFreeOrder (committed on branch worktree-agent-a16a66d1dc5c36ff5; the swap of the two frees is killed). | 3.7 | ctor 1 | the cSharedChannel bodies (ours after AN-1a) | medium: vtordisp thunks (no entry), EH | Sonnet medium |
| AN-1h cSharedChannelCubicKeys (**part 1 done**, lane 261117h: 28 verified, 3,371 B, `src/sg/cSharedChannelCubicKeys.{h,cpp}`, `tests/anim_keys_cubic_keys{,_slots}.cpp`, `tests/cubic_keys_fixture.h`: lifetime (ctor 0x9e2fa0, dtor 0x9e3050, deleting 0x9e31a0, Create 0x9e3da0, which returns face 2 at +0x9c = object + 4 + vbtable word 2), TypeId 0x9e3e10, face 1 QI/Read/GetTypeName/Write/SetTarget (0x9e4ee0, 0x9e4f60, 0x9e54d0, 0x9e56f0, 0x9e46a0), face 2 key slots 29, 30, 32-38, 40, 44-49, 52 and RecomputeMaxTime 0x9e3590. Layout 0xa8 B: vbptr +4 (vbtable 0xe6325c {-4,0xa0,0x98}), cSharedChannel +8..0x83, max time +0x84, flag bytes +0x88/+0x89, `std::vector<CubicKeyList*>` +0x8c (each list a vector of 16-byte keys {time, value, in, out}, 0xc B), vtordisp +0x98, face 2 (keys, vtable 0xe63100, 57 slots) +0x9c, vtordisp +0xa0, face 1 (vtable 0xe631e8, 29 slots) +0xa4. Pitfall: base Read passes a 4-byte local to stream slot 26 while this class's slot 26 fills 12 bytes. **Part 2 done**, lane 261117k: 16 verified, 6,151 B, `src/sg/cSharedChannelCubicKeys.{eval,copy,resample}.cpp`, `tests/anim_keys_cubic_keys_{eval,copy,optimize}.cpp`: handler slots 0x9e3370/0x9e33d0/0x9e3470, AllComponentsConstant 0x9e3600, Optimize 0x9e3690, Hermite 0x9e3e50, Evaluate 0x9e40d0, EvaluateRange 0x9e4200, FindKey/FindKeyRange (slots 50/51, bodies 0x9e4520/0x9e45b0 after the fused thunks 0x9e4518/0x9e459c), MergeSteps vf3 0x9e4710, InsertKey 0x9e49b0, IsComponentConstant 0x9e4b00, TrimConstantComponents 0x9e4e20, ShiftKeyTimes/FitTangents (slots 42/43, bodies 0x9e53d0/0x9e55c0 after 0x9e53c5/0x9e55ad); semantics in section 3) | own bodies 0x9e3050-0x9e56f0 (90 functions, about 10.5 KB; the 29 vf164 and 57 vf156 thunks get no entry), Blob<16>/Blob<100> vectors | 10.5 (two lanes of 5) | not reached directly | cSharedChannel bodies | medium: std::vector of Blob, many thin thunks | Sonnet medium |

Shared bodies: the five `fam` bodies of the four proxies (0xa2a080 QI, 0xa299c0, 0xa29980, 0xa29a30 Hermite, and the
v3/P2/P3 ones) are referenced only by the four proxy vtables (xrefs), so row 29 hooking needs all four classes ours;
until then they are tested through our vtables. 0xa29850 is also in the IK chain/target proxy vtables (row 30).
The cSharedChannel bodies are reached only through vtordisp thunks of its derived classes, except 0x9d97d0 (also
cActiveAnim* and cTSProduct* walls: folded, row 30) and the 4-byte 0x9d9280 / 0x9d9580.

**A2 split (scout of lane 261117m, AN-2).** 21 classes, 55,608 B, 2,811 verified (Uber family). Group: AnimChannels.
Each class has virtual bases: vbptr at +4, vtordisp words before each face, and slot bodies reached through
`sub ecx,[ecx-4]; jmp` thunks. 38 of those bodies were fused with their thunk in one db function; they are now manual
entries in `db/missed-functions.jsonl` (sizes from the db function end). The thunks stay the image's. Order is bottom-up:
types (strategies come from the framework, clsid per type, iid 0xdb0170e7) < cChannelData (uses its type's slots 1/2) <
strategies (use cIChannelData slots 1/4/5/7/8) < functions < Uber (builds data from the F1 singleton, the cChannelData
ctor 0x9e0a80 and pool 0x9e0bb0) < outlets. Scratch detail: `build/an2-table.md` in the lane worktree.

| row | functions (RVA, bytes) | KB | callees left | risk | model |
|---|---|---:|---|---|---|
| AN-2a (**done**, lane 261117m: 56 verified, 6,408 B, `src/sg/cChannelType.{h,cpp}` (one template, a constants table per type; layout in its header and section 3), `tests/anim_channels_types.cpp`; SetStrategy 0x9dc390 stays the image's, called from the XYZ/Q constructors; the 8 fused thunk+body functions need a Ghidra reload before they can be annotated) | the six channel types, one template: F1 0x9dbf30 region (ctor 271, dtor 156, deleting 32, face 20, classid 6, singleton 212, QI body 125, GetTypeInfo 174, Write 87), the same for F2 0x9dc500, F3 0x9dc9b0, F4 0x9dce60, XYZ 0x9dd310 (derives F3, extra iid 0xbb0aff2f), Q 0x9dd780 (derives F4); hookable shared 0x9dc240 14, 0x9dc260 10 (only the six types reference them) | 6.4 | framework GetClassObject; stays image: AddRef 0x9dc120, Release 0x9dc370, Read 0x9dc310, SetStrategy 0x9dc390 (shared with StrategyQ / other walls) | low | Opus |
| AN-2b (**done**, lane 261117o: 38 verified, 5,658 B: cChannelData and the factory 16 / 1,775 B in `src/sg/cChannelData.{h,cpp}`, the strategy base 14 and StrategyXYZ 8 / 3,883 B in `src/sg/cChannelStrategy.{h,cpp}`; tests `tests/anim_channels_data.cpp`, `tests/anim_channels_strategy.cpp`, fixture `tests/anim_channels_fixture.h`; layouts and Blend2's per-pass NaN orders in section 3. The free evaluator 0x9de9b0 1,481: done in AN-2x. Left: the shared AddRef/Release bodies, slot 5 `shared_vf_18a5a0`; thunks 0x9de17c, 0x9df1bb need no entries) | cChannelData 0x9e0a80-0x9e1150 1,637 (ctor, dtor, pool alloc/free 0x9e0bb0/0x9e0c30, SetType 0x9e0d30, Read 210, Write 238, GetTypeInfo); strategy base 0x9ddc10-0x9defd0 4,927 (blend 0x9ddd10 788 SSE+x87, 0x9de9b0 1,481, 0x9de190 964, 0x9de560 659, negate 0x9de800 325); StrategyXYZ 634; A0 free factory 0x9f0ca0 273 | 7.4 | RZMemory::Malloc; keys proxy slots 27/56 (AN-1's, ours) | medium: pooled allocator globals, float blends | Sonnet medium |
| AN-2c (**done**, lane 261117r: 14 verified, 5,942 B in `src/sg/cChannelStrategyQ.{h,cpp}`, test `tests/anim_channels_strategy_q.cpp` (every x87 precision and rounding mode); layout and the key slots' x87 control-word handling in section 3; lane q's QuatSlerp one-ulp difference fixed in SinCos87 (commit 4481f368). Left: the image's vtordisp thunks and the shared AddRef/Release bodies, which need no entries of their own) | cChannelStrategyQ 0x9df280-0x9e0a80 6,033 (0x9df3b0 687, 0x9df670 1,836, 0x9dfda0 2,011, 0x9e0600 322, 0x9e0750 498) | 6.0 | QuatMultiply 0xc63690, QuatSlerp 0xc63790 (verified) | medium: mixed x87/SSE quaternion maths | Opus |
| AN-2d | cChannelFunction 0x9d8cf0 633 + cSharedChannelFunctionHair 0x9e6a20 2,718 (10 fused bodies). Done by 261118a: 25 verified | 3.4 | cSharedChannel ctor/Read/Write (ours) | low; small, can join AN-2e or AN-2h | Sonnet medium |
| AN-2e | cChannelFunctionHair 0x9f0dd0-0x9f2c60 7,735 (0x9f1170 4,306). 261118a: 11 verified (lifetime, pool, factory, QI, Init, Detach, slots 1-2); 261118e: slots 3-4 verified (0x9f26f0 883, 0x9f2a80 475); 261118g: the update 0x9f1170 verified (operation table in section 3). Row done | 7.7 | RigidTransform3 Compose/Invert, math::Quaternion 0x1a7020, QuatRotate, QuatMultiply; 0x2b6b80 10 B not done | high: rigid maths, 4.3 KB body | Opus |
| AN-2f (**part done**, lane 261117s: 11 verified, 4,057 B: the base, Q, XYZ and Attribute constructors, the three pools and factories (10 / 2,227 B, `src/sg/cChannelUber.cpp`, `tests/anim_channels_uber.cpp`) and the position sampler 0x9effc0 1,830 (`src/sg/cChannelUberSamplers.cpp`, `tests/anim_channels_uber_samplers.cpp`). The rotation sampler 0x9ef110 2,729 and the quaternion slerp 0x1a6890 576 (a free nGZCompGeom function beside Dot4 0x1a6840): done in AN-2x) | Uber rest: base 0xa26250 587, UberQ ctor 0x9eed10 624, samplers 0x9ef110 2,729 and 0x9effc0 1,830, the XYZ/Attribute leftovers | 7.2 | 0x1a6890 576 B not done; AN-2a/2b classes | medium | Sonnet medium |
| AN-2g (**done**, lanes 261117q and 261118b: all 42 bodies verified, `src/sg/cChannelUberOutlet{,Q}.cpp`, `tests/anim_channels_outlet{,_q}.cpp`; 261118b re-audited the 18 left `reimplemented` against the image, added NaN-payload pair draws, x87 control word draws against the real QuatSlerp 0xc63790 and QuatMultiply 0xc63690, extension ctor 0xa3b7d0 and adapter IsKindOf 0xa3c130 stand-ins, a negative count, and non-null weights/target before destruct; survivors are commutative operand orders, dead stores in the Q constructor, dead float-constant branches and unreachable Create failure paths) | cChannelUberOutlet base 0xa26bf0-0xa27ed0 4,216 + OutletQ 0x9ec380 2,832 (0x9ec730 959) | 7.0 | cExtension 0xa3b7d0 (verified compiler constructor), GZFillDwords 0x1b2d0a 17 B | medium: quaternion | Sonnet medium |
| AN-2h (**done but two bodies**, lane 261118d: XYZ 13 and Attribute 17 bodies verified, `src/sg/cChannelUberOutlet{XYZ,Attribute}.cpp`, `tests/anim_channels_outlet_{xyz,attribute}.cpp`, shared pool/lifetime/type-info stand-ins in `tests/anim_channels_outlet_fixture.h`; left: Attribute's Bind 0x9ee500 492 B and SetOwner 0x9ee9a0 425 B, waiting on the owner's 0x4512dd13 interface and the event service 0x14323f) | OutletXYZ 0x9ecf10 2,286 + OutletAttribute 0x9ed870 5,095 (0x9edf90 1,294) | 7.3 | AN-2g's base | low-medium | Sonnet medium |
| AN-2x (**done**, lane 261118c: 3 verified, 4,786 B: the free slerp nGZCompGeom::QuatSlerp4 0x1a6890 576 (`src/compgeom/QuatSlerp4.{h,cpp}`, `tests/anim_quat_slerp4.cpp`), cChannelUberQ::Sample 0x9ef110 2,729 (`src/sg/cChannelUberSamplerQ.cpp`, shared helpers with the XYZ sampler in `src/sg/cChannelUberSampling.h`, `tests/anim_channels_uber_sampler_q.cpp`) and the free evaluator nGZSceneDBAnim::ZeroKeyRange 0x9de9b0 1,481 (`src/sg/cChannelEvaluate.cpp`, `tests/anim_channels_key_range.cpp`; Evaluate, slot 7, calls ours). SinCos87 fixed to run the toolchain sine and cosine at SSE nearest; the SinCos87 users' tests (sg_utilities_ik, strategy Q) draw every x87 precision, x87 rounding and SSE rounding and compare the control words after the call. Left: MakeLocomotionRequest 0xae2280 (QuatFromAxisAngle user) has no rounding draws) | the A2 leftovers of AN-2b and AN-2f | 4.8 | QuatSlerp4, SinCos87 | done | Opus |

Fixtures: AN-2a's `tests/anim_channels_types.cpp` fakes the framework's GetClassObject and a strategy object; AN-2b
needs fake types (slots 1/2) and the pool globals saved and restored; AN-2c onward need fake cIChannelData objects.
Bodies outside any db function were not added (0xa27250, 0x9e6cd0, 0x9e6e10, 0x9e6e20, 0x9e70f0): size them in their row.

**A3 split (scout of lane 261118j, AN-3).** 15 classes, 422 functions, 33,279 B (the classes' vtables, ctors, own and
vtable-shared bodies, plus what only they call), 705 verified before (cIKChain group, cEventKeyConst). Groups: AnimEvents
(new), cIKChain (existing, keeps cIKChain and its proxy). The classes with virtual bases use the A2 layout (vbptr at +8
for the timers, +4 elsewhere; vtordisp thunks); 121 slot bodies are fused with their thunk in one db function. AN-3a's 28
are manual entries in `db/missed-functions.jsonl` (sizes decoded to the int3 padding, since db sizes stop short of it);
each later row adds its own the same way. The four ConstProxy classes have no virtual bases (one vtable, a 9-byte
PlaceVTable ctor). Edges: key const -> key (vf6 clones); key list <-> channel (the channel builds its list); anim target
-> channel; blends, IK and timers stand alone. Every `shared_vf_*` in the timers' tables is folded with cActiveAnim* and
cTSProduct* walls (xrefs): image's. 0xa29850 stays row 30. cIKChain's verified 0x9e7cb0 is hooked at a fused thunk start
(body 0x9e7cc0): review. Scratch detail: `build/an3-table.md` in the lane worktree.

| row | functions (RVA, bytes) | KB | callees left | risk | model |
|---|---|---:|---|---|---|
| AN-3a (**done**, lane 261118j: all 43 bodies verified, 3,096 B, `src/sg/cAnimTimer.{h,cpp}`, `src/sg/cCustomAnimTimer2.{h,cpp}`, shared helpers `src/sg/AnimTimerWrap.h` (defined in `cAnimTimer.cpp`); tests `tests/anim_timer_{basic,face,update}.cpp`, fixture `tests/anim_timer_fixture.h`; left: IsRunning's stopwatch call 0x1c95cf, the image's vtordisp thunks and the shared_vf face bodies) | cAnimTimer 0xa24cf0-0xa25370 (0x6c B: stopwatch +0x18, rate +0x30, acc +0x34, frac +0x38, listener vector +0x3c, last tick +0x48, callback vector +0x4c; faces +0x5c, +0x64) and nTSSG::cCustomAnimTimer2 0x2b7080-0x2b7930 (0x90 B: adds max step 42, max delta 200, total, carry, override time, clamp flag; face cICustomAnimTimer2 +0x88 all shared_vf): lifetime, factories, type ids, QI/AddRef/Release, Start/Stop/Reset/SetRate, the vector slots, Update (SSE; wraps at 0x3dcc5000 and calls listeners' slot 3 and cdecl callbacks) | 3.1 | IsRunning 0x1c95cf 14 B (image) | low: SSE Update, re-entrant listener calls | Opus |
| AN-3b | **done (lane 261118k): 34 RVAs, 4,966 B verified** (tests/anim_events_key.cpp, tests/anim_events_list.cpp; layouts in section 3). Left: the vector emplace 0x9e18d0 338 (STL, for stlprobe; ours is the toolchain's), the COM factories 0x9e1550 / 0x9e1b90 (COMDirectorData), the face slots shared with other classes (`shared_vf_*`, not hooked). Was: cEventKey (ctors 0x9e1150, 0x9e1220, 0x9e12f0, clone 0x9e14e0, own slots), cEventKeyConst vf6 0xa29160 / vf14 0xa291e0, cEventKeyList 733 (+ 0x9e18d0 338), the text helpers 0xaf46e0 541 (EH, cRZString) and 0xaf4900 909, 0x9e13f0 122 | 4.2 | basic_string (library) | medium: EH, string parse | Sonnet medium |
| AN-3c | **done (lane 261118l):** cEventChannel 0x9e2290-0x9e2db0 (17 bodies, 3,866 B) and cEventChannelConstProxy 0xa29320-0xa29870 (11 bodies, 1,455 B) verified, 28 functions 5,321 B; tests tests/anim_events_channel.cpp, tests/anim_events_channel_life.cpp; the fused thunks stay the image's | 5.3 | atoi, _stricmp, cRZString::Sprintf; 0x1d6df0 88, 0x9e0f00 25 | medium: AN-3b's key and list first | Sonnet medium |
| AN-3d | **done (lane 261118m):** cAnimTarget 0xa0dc00-0xa0eb50 (31 bodies, 4,318 B: 4,144 own + 174 only it calls; `src/sg/cAnimTarget.{h,cpp}`) and cAnimTargetConstProxy 0xa326e0-0xa32d60 (21 bodies, 1,577 B; `src/sg/cAnimTargetConstProxy.{h,cpp}`) verified; tests tests/anim_events_target{,_stream,_items,_find}.cpp, tests/anim_events_tproxy{,_find}.cpp (fixture evfx::target, evfx::tproxy); layouts in section 3. Left: the vtordisp thunks and the 10 fused thunk starts (image's), the shared_vf face slots (SetOwner 0xa0e780, SetKind 0xa018b0 and the shared gets/counts), the vector's library members | 5.9 | none (no cEventChannel calls) | medium | Sonnet medium |
| AN-3e | **cBlendInterval done (lane 261119a):** 13 bodies 0xa1f9b0-0xa1fed0, 1,158 B verified (`src/sg/cBlendInterval.{h,cpp}`, group AnimBlend; tests tests/anim_blend_interval{,_math}.cpp, fixture tests/anim_blend_fixture.h; layout in section 3); its face's shared get/set slots and the vtordisp thunks stay the image's. **cBlendFunction2 done (lane 261119b):** 31 bodies 0xa1e270-0xa1f8f0, 5,454 B verified (`src/sg/cBlendFunction2.{h,cpp}`, `cBlendFunction2Query.cpp`, `cBlendFunction2Build.cpp`, `cBlendFunction2Detail.h`; tests tests/anim_blend_function{,_query,_build}.cpp, fixture tests/anim_blend_function_fixture.h; layout in section 3); no original calls left. Stay the image's: the 5 shared_vf face slots (4, 9, 10, 27, 30), the cIGZUnknown's AddRef / Release, and the vtordisp thunks (12 bodies follow theirs in one db function; the byte counts are body to next function) | 6.9 | 0x245830 510 (SGVirtualRef), 0x9d16d0 353; sqrt (CRT) | high: x87 in 19 functions | Opus |
| AN-3f | **done (lane 261118n):** cIKTarget (0x9e8d30-0x9e9670), cIKTargetConstProxy (0xa32dd0-0xa33000), the rest of cIKChainConstProxy (0xa33020, 0xa33140, 0xa33210) and the cIKChain face AddRef body 0x9e7cc0 verified, 34 functions 3,086 B; tests tests/sg_ik_target.cpp, tests/sg_ik_target_slots.cpp. Was: cIKTarget 2,352 + 164, cIKTargetConstProxy 440, cIKChainConstProxy rest 271 | 3.2 | - | low-medium | Sonnet medium |
| AN-3g | **done (lane 261118n):** the rest of cIKChain verified: Construct 0x9e7550, Destruct 0x9e77e0, DeletingDtor 0x9e7bd0, Create 0x9e7de0 and the own face-slot bodies, 42 functions 5,362 B (slot 25 folded and slots 35..44 shared_vf stay the image's); tests tests/sg_ik_chain_object.cpp, tests/sg_ik_chain_slots.cpp (new files; sg_ik_chain.cpp left in its older style). Was: cIKChain rest 5,477 + 157 (group cIKChain, extend `tests/sg_ik_chain.cpp`) | 5.6 | NameCrc (ours) | medium: 31 fused bodies | Sonnet medium |

Fixtures: the persisting classes (key, list, channel, targets, chain) use the AN-2b stream reader/writer fakes
(`tests/anim_channels_data.cpp`); the pointer members of AN-3b to AN-3g were not settled by the scout: each row settles them
from its ctor/dtor and factory (argclass on the store sites, `tools/containercheck.py` for vectors). AN-3f and AN-3g can join.

**A4 split (scout of lane 261119c, AN-4).** 11 classes, 25,959 own bytes (bodies only the cluster's vtables reference,
plus ctors, dtors, pools and what only the cluster calls; library and verified excluded), none verified before. Group:
AnimPaths (new). No class persists: there are no stream calls; every object is made at run time through the COM
director (`GetClassObject(clsid, iid, &out)`). All but the loco classes use the A2 layout (vbptr +4, cIGZUnknown and
the face behind vtordisp words, slots reached through `sub ecx,[ecx-4]; jmp` thunks; cPathDataCubic's face thunks add
`sub ecx,0x30` into cPathData's bodies, cPathStrategyCubic's `sub ecx,0xc`). 75 slot bodies are fused with their thunk
in one db function; each row adds its own as manual entries in `db/missed-functions.jsonl` and hooks the body, never the
thunk. Library, never ported: 0x245830 (510, reallocating insert), 0x245790 (95, destroy range) and 0x9d16d0 (353,
insert at) of a vector of virtual refs (ours: `std::vector<nTSSG::SGVirtualRef>`), 0x246de0 `_Tidy`, 0x204370
`std::vector<Blob<8>>::_Emplace_reallocate`, 0x824624 sized delete, 0x831270 (atan2, `_cintrindisp2`), sqrt/pow/cos.
Shared and the image's: the AddRef/Release bodies 0x9f57f0/0x9f61b0 (cPathData, cPath, cBlendFunction2), every
`shared_vf_*` slot (cWayPoint slots 0, 2-4, 7, 9-12, 15; cPath 7, 8, 16, 23, 24; cLocoCycle's 4-byte getters shared with
cAnimResource, cChoreoRequestLoco/LookAt). Order bottom-up: cWayPoint < cPathData < Linear/Cubic data < cPath (makes
waypoints through the director, calls their slots 0, 1, 2, 4, 8, 10, 12 and the data's slot 0) < cPathStrategy (reads a
cIPath through slots 7, 9, 13, 14, 16) < Linear/InPlace/Cubic strategies < cLocoCycle < cLocoSet (holds cycles).
"Ran": local/coverage F lines and argclass H lines. Scratch detail: `build/an4-table.md`, `build/an4-scout.txt` in the
lane worktree.

| class | layout (B), pointer members | lifetime | own B (ran) | float | fused bodies |
|---|---|---|---:|---|---|
| cWayPoint | 0x48, pool (0x10656f0 size, 0x10656f4 block, 0x10656f8 blocks, 0x10656fc free list): +8 refs, +0xc owner (cIPath face), +0x10 vec3 position, +0x20 float time, +0x24 word, +0x28 `vector<ref cIPathData face>`; cIGZUnknown +0x38, face cIWayPoint +0x40 (16 slots), vbptr +4 and +0x44 | factory 0x9f2f60 (clsid 0xdc1d30cb, iid 0x3c1d30c7), pool alloc 0x9f2da0 / free 0x9f2e20, ctor 0x9f2c60, dtor 0x9f2d30, vf0 0x9f2e40 | 999 (641) | SSE moves only | 0x9f3090 QI, 0x9f3200 slot 1, 0x9f3070 slot 8 |
| cPathData | 0x34, new: +8 refs, +0x14 `vector<{float,float}>` (Blob<8>); cIGZUnknown +0x24, face cIPathData +0x2c (9 slots) | ctor 0xa28590, dtor 0xa28640, vf0 0xa286d0 | 804 (518) | SSE interpolation (slots 7, 8), x87 return (slot 6) | none |
| cPathDataLinear | 0x38, new, cPathData base + cIPathDataLinear face +0x34 | factory 0x9f6590, ctor 0x9f6460, dtor 0x9f6510, vf0 0x9f6560 | 337 (0) | - | 0x9f6620 QI |
| cPathDataCubic | 0x70, pool (free list 0x1065edc), cPathData base + cIPathDataCubic +0x68 | factory 0x9f68d0, alloc 0x9f67c0 / free 0x9f6840, ctor 0x9f6690, dtor 0x9f6760, vf0 0x9f6860 | 444 (342) | SSE | 0x9f6970 QI, 0x9f69e0, 0x9f68b0 |
| cPath | 0x34, new: +8 refs, +0xc `vector<ref cIWayPoint face>`, +0x18 ref cIPathData face, +0x1c byte "built"; cIGZUnknown +0x24, face cIPath +0x2c (25 slots) | factory 0x9f59a0 (iid 0xfc1d06a9), ctor 0x9f5630, dtor 0x9f5700 (EH), vf0 0x9f57c0 | 2,981 (1,157) | SSE (slot 17 0x9f5e00 756 B, slot 12 0x9f5a70 258 B) | 11: 0x9f6150, 0x9f6370, 0x9f6440, 0x9f6410, 0x9f63f0, 0x9f5a70, 0x9f5dc0, 0x9f5960, 0x9f5a30, 0x9f5920, 0x9f6100 |
| cPathStrategy | base: +8 refs, faces at +0x10/+0x18 (vtordisps -0xc, -0x14) | ctor 0xa27ed0, dtor 0xa27f20, QI 0xa28530 (iid 0xbc1e2fea) | 1,630 (1,213) | SSE, atan2 0x831270 (slot 3) | none |
| cPathStrategyLinear | strategy base, vbptrs +0x1c/+0x20 | ctor 0x9f3230, dtor 0x9f32e0 | 1,681 (0) | SSE (slot 0 0x9f3790 774 B) | 0x9f3730, 0x9f36e0 (shared with InPlace) |
| cPathStrategyInPlace | as Linear | ctor 0x9f4f60, dtor 0x9f5010 | 1,663 (0) | SSE (slot 0 0x9f5330 757 B) | 0x9f52d0, 0x9f5260 |
| cPathStrategyCubic | vbptrs +0x28/+0x2c, +0xc..+0x14 zeroed | ctor 0x9f3aa0, dtor 0x9f3b60 | 4,932 (1,125) | SSE 223 + x87 3 in slot 0 0x9f4400 2,907 B, pow (slot 8 0x9f4190) | 0x9f4390, 0x9f4400 |
| cLocoCycle | 0xa8, no virtual bases: floats 1.0 at +0x2c/+0x3c, 0x7fffff00 at +0x88 | ctor 0xa0a740 (434), dtor 0xa0a900 (400) | 7,259 (6,593) | 0xa0aba0 4,720 B: x87 37, SSE 348, cos and sqrt | 25 small (0xa0bf90 QI ... 0xa0c350 135 B) |
| cLocoSet (lane 261119e: the scout's "no virtual bases" was wrong for both loco classes; they use the A2 layout) | 0x3c, new (Create 0xa0d1a0, class id 0xcb05b68b, iid 0xcb05b683): vbptr +4 (vbtable 0xe65b80: cIGZUnknown +0x2c, face cILocoSet +0x34, vtordisps +0x28/+0x30), +8 refs, +0xc -1, +0x10 `vector<{ref cycle face, float bits}>` sorted by (kind slot 38, time slot 44 as float), +0x1c longest kind-100 time, +0x20 longest still (kinds 6/7 with slot 45 at 0) time, byte +0x24 changed, byte +0x25 moving (AnyMoving's cache), +0x38 the face's own vbtable 0xe65b8c | ctor 0xa0cd00 (174), dtor 0xa0ce30, vf0 0xa0ced0; vector insert 0xa0cb60 (403, the image's MSVC steps, ours `std::vector`) | 3,720 hooked | x87 and SSE: Bracket 0xa0d2d0, WeightedTime 0xa0d470 (653), FindPose 0xa0d730 (565, 1.5 x 2^23 rounding) | 20 bodies behind vtordisp thunks (manual entries) |

| row | classes (RVA, bytes) | KB | fakes and fixtures | risk | model |
|---|---|---:|---|---|---|
| AN-4a (lane 261119c, done: 65 lines verified in group AnimPaths, `db/status/AnimPaths.jsonl`; left: nothing of the five classes; their vtordisp thunks stay the image's, unhooked; cPath's strategy calls are tested against a fake, the cPathStrategy family being AN-4b) | cWayPoint, cPathData, cPathDataLinear, cPathDataCubic, cPath | 5.6 | `tests/anim_paths_fixture.h`: a COM director fake answering GetClassObject with a waypoint, fake cIPathData / cIWayPoint items (slot logs), pool globals saved and restored | medium: vectors of refs with EH, the director | Opus |
| AN-4b (lane 261119d, done: 32 lines verified, 5,249 B, in `db/status/AnimPaths.jsonl`; tests `tests/anim_paths_strategy.cpp` (the base, one real cPath case) and `tests/anim_paths_strategy_kinds.cpp` (Linear, InPlace, the shared kind slots; scripted fakes only); the vtordisp thunks stay the image's; left: nothing of the three classes) | cPathStrategy base, Linear, InPlace (slots 0 774/757 B, slots 5/6) | 5.0 | a scripted cIPath fake (slots 7, 9, 13, 14, 16) returning fake waypoints and data | medium: SSE, atan2 (CRT intrinsic) | Sonnet medium |
| AN-4c (lane 261119f: 11 bodies verified, 2.0 KB: ctor, Destruct, deleting dtor, Create, ClassId, GetInstance, QI 0x9f4390, slots 5-8; tests `tests/anim_paths_strategy_cubic.cpp` over lane d's fakes plus our cPathDataCubic. Cubic shares neither `PrepareKind` nor slots 7 and 8. **Prepare (slot 0, 0x9f4400, 2,907 B) handed back unported**, AN-4f below) | cPathStrategyCubic | 4.9 | AN-4b's cIPath fake | high: biggest SSE body, pow | Opus |
| AN-4d (lane 261119e, done: 26 lines verified, 2,830 B, `src/sg/cLocoCycle.cpp`, `tests/anim_loco_cycle*.cpp`, fixture `tests/anim_loco_fixture.h`; left: the update body 0xa0aba0 4,720 B, handed back: it drives a3's and a2's faces through some 20 slots, builds instances through a factory (9 args) and needs a scripted animation-instance fake; its semantics notes are in the lane's `build/an4d-update-semantics.md`, worth a row of its own, Opus. The update body is done (lane 261119h: 0xa0aba0 4,720 B and CountedPointer::Assign 0x26bdc0 65 B verified, `src/sg/cLocoCycleUpdate.cpp`, `tests/anim_loco_update.cpp`, fixture `tests/anim_loco_update_fixture.h`; semantics in section 3, "cLocoCycle's update"). In short, the update: reads the set's and the target's state; weighs the inner cycle (or its own two weights) by the fade; blends the speed change by the rates; takes the period ratio and the side share; sets the instances' weights; starts the main instances (and then the side pair, if the share is positive); updates the main instances; tells the target; and reports done against the deadline. Its vtordisp thunk 0xa0ab8e stays the image's) | cLocoCycle (0xa0aba0 4,720 B, AttachAnimation 0xae1f50 already verified) | 7.3 | an animation resource fake | high: x87 and SSE mixed, cos/sqrt | Opus |
| AN-4e (lane 261119e, done: 25 lines verified, 3,720 B, `src/sg/cLocoSet.cpp`, `tests/anim_loco_set*.cpp`; the cycles in the tests are evfx fakes answering slots 38/40/44/45, the face real or a fake answering slots 5/7/14/15; left: nothing of the class, its vtordisp thunks stay the image's) | cLocoSet (0xa0cf00 419 + 0xa0cb60 403, 0xa0d470 653, 0xa0d730 565) | 3.2 | AN-4d's cycles (ours) | low-medium; under 5 KB, join AN-4d or the next row | Sonnet medium |
| AN-4f (lane 261119i, done: Prepare 0x9f4400 verified, 2,907 B, `src/sg/cPathStrategyCubicPrepare.cpp`, `tests/anim_paths_cubic_prepare.cpp`: real cWayPoints and cPathDataCubics from the pools or evfx fakes, our own Position or a scripted slot 5 (capped at 5,000 calls: a scripted jump keeps halving dt for ever); its vtordisp thunk 0x9f43ea stays the image's. Thiscall on the face, arg the cIPath face, EH frame, 0x24-byte vec3 buffers) | cPathStrategyCubic slot 0 | 2.9 | a cIPath fake (slots 8 waypoint i, 9 position i (out, i), 16 count, 24 prepared), cIWayPoint fakes (1 set position, 3 set time, 5 add item, 6 remove item (0), 8 position (out), 10 time (x87), 15 item count), the framework stand-in making waypoints (clsid 0xdc1d30cb, iid 0x3c1d30c7) and cPathDataCubic (0x5c38d2d4, iid 0xbc38d2c6: slot 0 SetControl(axis, c0..c3); face via vbtable word 2: 1 set start, 2 clear, 3 add point (arc, along)); our own slot 5 called through the object's face (this - 0x20's vbtable word 2) | high: SSE throughout, one x87 rescale, sqrtsd narrowed, a refining loop | Opus |

**A5 split (scout of lane 261120a, AN-5).** 5 classes, about 56 KB, none verified before beyond the earlier
cAnimResourceConst accessors. Groups: cAnimResourceConst and cAnimResource keep theirs; cAnimScene, cCinematicScene and
cTSAnimTable go to a new group AnimResources. The four nGZSceneDBAnim classes use the A2 layout (cSGResource base,
vbptr, vtordisp thunks); 30 slot bodies were fused with their thunk in one db function and are now manual entries in
`db/missed-functions.jsonl` (cAnimResource 11, cAnimScene 9, cCinematicScene 10); bodies under 5 B and the possibly
shared 0x9e1740 / 0xa04b40 got none. Persist slots are on the secondary subobject: 3 Read, 4 GetTypeInfo, 5 Write.
Every class is made by a factory the cDllCOMDirector ctor 0x9d0c60 registers. Scratch detail: `build/an5-table.md`.

| class | layout (B), pointer members | lifetime | own B (ran) | float | fused bodies |
|---|---|---|---:|---|---|
| cAnimResourceConst | 0x5c, new: cSGResource base, vbptrs +0x1c/+0x30, +0x34 flags, +0x38 COM ref (released through its vbase slot 2), +0x40 frame count (int), +0x44 image header, +0x48 channel records, +0x4c event keys, +0x50 the image block (new[]), vtordisp +0x54, secondary (persist) +0x58; the slot bodies run on the secondary, so the members are at this-0x18..this-8 | factory 0xa111c0 (new 0x5c, returns +0x2c), ctor 0xa10b10 (222, most-derived flag), dtor 0xa10bf0 (301: releases the IK chains' class objects at chain+0x16), deleting 0xa10d30 | about 35 KB, 27 of it the two big bodies (ReadImage 16+, QI, 5 accessors) | ReadImage: one float-to-int (frame count); BuildFromSource: x87 throughout | none (all own bodies are separate functions) |
| cAnimResource | 0xd4 (section 3): primary vtable 0xe65e8c, secondary +0xc4, face +0xcc (62 slots); +0x30 held object, +0x38 counted object, +0xb0 target vector | factory 0xa0f440 (119), ctor 0xa0ee00 (452), dtor 0xa0efd0 (408; calls 0xa0fb40 191, vector 0x14c060), deleting 0xa0f170 | about 4.5 (QI); lane 261120b: all own bodies and the 11 fused ones reimplemented in `src/sg/cAnimResource*.cpp`, tests `tests/anim_res_edit_*.cpp` | few | 11 |
| cAnimScene | primary 0xe668b0, face +100 (12 slots) | factory 0xa1bc10 (116), ctor 0xa1b460 (191), dtor 0xa1b790 (200), deleting 0xa1b8c0 | 4,131 verified (lane 261120c: 19 lines) | - | 9 |
| cCinematicScene | primary 0xe66ac8, secondary +100 (shared_vf, image's), face +108 (18 slots) | factory 0xa1d4a0 (116), ctor 0xa1cf90 (205), dtor 0xa1d260 (200), deleting 0xa1d330 (32) | 3,902 verified (lane 261120d: 20 lines; face slots 0, 1, 5, 6, 7, 17 and the vbase slots 18, 19 (0xa1d5a0, 0xa1d590) are shared or adjustor bodies, the image's) | - | 10 |
| cTSAnimTable | vtable 0xda6990, cIGZPersistResource +4 (0xda69d8); no virtual bases | ctor 0x1ef6e0 (141), vf15 0x1ef770 dtor (95), vf3 0x1ef7e0 (116) | 1,245 verified (lane 261120c: 19 lines; vf4 Load 0x1efa00 is this class's alone; slots 1, 2, 13, 14 and the face QI adjustor 0x1efc49 are the image's) | - | none |

Scene helpers to check with stlprobe before porting (likely vector-of-string instantiations, library): cAnimScene
0xa1ae30 560, 0xa1b100 517, 0xa1b5f0 405, 0xa1b560 130; cCinematicScene 0xa1c9e0 560, 0xa1ccb0 429, 0xa1d090 130,
0xa1d120 315 (lane 261120d: library, vector `_Emplace_reallocate` and `_Tidy` and the actor's copy and destructor; section 3).

*ReadImage 0xa16630* (2,636 B, secondary slot 3, ran 16+ times from 0x5ed964 with a cGZPersistBinaryReader): reads the
type info and cSGResource's part, a uint32 size, the image into one new[] block, then fixes it up in place (layout in
`src/sg/AnimKeyImage.h`): v<7 remaps the header's flag word, then the event channel proxy, the channel records
(cAnimTargetConstProxy), the per-version key elements (v3-5 get class objects through the director, iid 0x5b016a10; v6+
Proxy4 only), the components and key data, the IK chains (iid 0xc8ee76bf) and IK targets, and the event keys.

*BuildFromSource 0xa12640* (13,872 B, cIAnimResourceConst slot 62, only in vtable 0xe66568, `ret 0xc`, args source,
a flag byte, an error sink): compiles a non-const cIAnimResource into the const image. Phases: P1 header and strings
(0xa12640-0xa127a0, 350 B); P2 events (EH vector ctor, cEventKeyConst, 390 B); P3 header floats and flags
(0xa29320, 430 B); P4 targets and channel heads (0xa12ad0-0xa13100, 1.6 KB: cAnimTargetConstProxy, a
`vector<Blob<4>>` channel pick, Proxy4 PlaceVTable, the too-many-frames Sprintf to the sink's slot 4, return 0); P5
cubic resampling (0xa13100-0xa13680, 1.4 KB: UniformFrames iid 0x5b1aa57c, GetClassObject 0x5d35d710/0x7d35d70a,
QuatToEuler 0xc63af0); P6 key quantisation (0xa13680-0xa140a0, 2.6 KB: ceil, _ftol3, helpers 0xa1ad40/0xa1ada0 96 B);
P7 packing (0xa140a0-0xa14800, 1.9 KB: six 112 B helpers 0xa17120-0xa17350); P8 the other key formats
(0xa14800-0xa15900, 4.3 KB: 156 B helpers 0xa173c0/0xa17460/0xa17500); P9 IK (0xa15900-0xa15c5e, 770 B: chain and
target Construct, NameCrc). Constants 32767, 30 fps, 33.333332, 57.29578, 1/360, 255. x87 throughout.

*Write 0xa178a0* (13,436 B, behind the thunk 0xa17890, persist slot 5, `ret 4`; lane 261120e, `src/sg/cAnimResourceConstWrite.cpp`):
asks the writer for iid 0x3b0ab2b4 (answered, as the text writer does, it also gets labels), stores 7 in the header's
byte +7, writes the type record (slot 28), cSGResource's part (0xa3ced0), the image size (face slot 64), then the image
in ReadImage's section order: header (3 u16, 2 bytes, u32, four 0x11ba05f0 markers, nine floats +0x1c..+0x3c, both
name blocks through 0xa17880 (which ignores its label and calls slot 22), pad `(len0b - 2 + len6) & 3` bytes 0,1,2..);
channel records, then their names and a signed `sum % 4` pad; elements (labelled: the flag word's fields too), then
their names (strlen + 1) and pad; each component's desc low word and packed format byte; the keys; IK chains (the
counted object's type id through its virtual base's slot 4, the record's name released), then the chains' targets;
event keys, then their texts (slot 22, length + 1). Slots used: 4 SetUint8, 6 SetByte, 7 SetSint16, 8 SetUint16, 9
SetSint32, 10 SetUint32, 11 SetFloat32, 22 SetBytes, 23 WriteRZCharStr (labels), 28 WriteTypeInfo. Key writer by desc
bits 16-17 (3 writes nothing; "wide" when bits 18-20 are 4, the float type): 0: u16 (wide: float); 1: u32 + u16 (wide:
u16 + float + u16, stride 8); 2: u32 + 2 u16 (wide: u16 + float + 2 u16, stride 10). Labelled, each key also gets
DecodeKey 0xa11620's ticks, value and tangents; for the types DecodeKey stores nothing for (bits 18-20 at 2, 5, 6, 7) the
original writes its locals' stale values: the last decode in the same writer, else the stack's contents (ORIGINAL-BUG;
ours keeps three per writer from 0 across the call; the tests zero the stack before each original call). Re-reads: every count, record and element pointer is re-read
after each writer call, except the keys pointer (once per component). GetName in the labels is the virtual base's
slot 17, so a vtable copy of the secondary must cover 25 slots.

| row | functions (RVA, bytes) | KB | fakes and fixtures | risk | model |
|---|---|---:|---|---|---|
| AN-5a (lane 261120a, done: 20 lines verified, 4,651 B: ctor 0xa10b10, dtor 0xa10bf0, deleting 0xa10d30, Create 0xa111c0, QI 0xa165b0, GTI 0xa177a0, ReadImage 0xa16630, Unload 0xa17610 and the face slots 22-25, 32, 35, 36, 43, 49, 50, 52, 55; `src/sg/cAnimResourceConst{Life,Load,Slots}.cpp`, `tests/anim_res_{life,load,slots}.cpp`, fixture `tests/anim_res_fixture.h` (image builder, a walker giving each version's reach and written words, reader and director fakes, block-offset dumps). Also fixed: our cSGResource::Read now releases the type name and the manager on unwind. Mutants: 99 chosen and 104 mutgen, every survivor killed after strengthening or argued equivalent in the status notes. Left of the class: AN-5b's list) | cAnimResourceConst lifetime (0xa111c0, 0xa10b10, 0xa10bf0, 0xa10d30), ReadImage 0xa16630, GetTypeInfo 0xa177a0, QI 0xa165b0, the small slot-44 accessors | 5-6 | `tests/anim_res_fixture.h`: an ANIM image builder over animfx, a reader stream fake, the director's GetClassObject | high: in-place fix-ups, versions 3-7 | Opus |
| AN-5b | cAnimResourceConst rest: vf13 0xa15ec0 1,186 (_stricmp), 0xa10e70 661, 0xa11240 877, the secondary forwarders; cAnimResource lifetime, Read 0xa0f880 664, GTI 0xa105f0 172, Write 0xa106c0 1,101, its 11 fused bodies | 6.5 | AN-5a's fixture, a writer stream fake | medium | Sonnet medium |
| AN-5c (lane 261120c: cAnimScene done, 19 lines verified, 4,131 B: lifetime, QI, Read, GTI, Write and the 12 face slots; `src/sg/cAnimScene.cpp`, `tests/anim_res_scene_{life,stream,face}.cpp`, fixture `tests/anim_res_scene_fx.h`. Also fixed: our cSGResource::WriteResource (0xa3ced0) now releases the type name on unwind. Mutants: 77 chosen and 40 mutgen, every survivor killed after strengthening or argued equivalent in the status notes. cTSAnimTable done too, 19 lines verified, 1,245 B: lifetime, QI, slots 3-12, 15, 16 and face slots 3, 5-7; `src/ts/cTSAnimTable.cpp`, `tests/anim_res_table.cpp`; mutants 72 chosen and 40 mutgen, the 7 survivors dead or commuting stores before the first call (0x1ef6e0's notes)) | cAnimScene (Read 0xa1be00 1,636, Write 0xa1c690 721, GTI 0xa1c5e0, lifetime, 9 fused) + cTSAnimTable | 5.5 | stream fakes; stlprobe the helpers first | medium: nothing ran | Sonnet medium |
| AN-5d (lane 261120d: cCinematicScene done, 20 lines verified, 3,902 B: lifetime, QI, Read, GTI, Write and the 12 own face slots 2-4 and 8-16; `src/sg/cCinematicScene.{h,cpp}`, `tests/anim_res_cinematic_{life,stream,face}.cpp` over `tests/anim_res_cinematic_fx.h` (on AN-5c's fixture; `LearnReleaseVTables` learns the vtables cSGResource's release sees from each side's own base destructor). The actor vector and its helpers are library (section 3). Mutants: see 0xa1cf90's status notes. Left: nothing of the class; the shared face/vbase bodies stay the image's) | cCinematicScene (Read 0xa1d650 1,697, Write 0xa1dec0 875, GTI 0xa1de00, lifetime, 10 fused) | 4.6 | as AN-5c | medium | Sonnet medium |
| AN-5e (lane 261120e, done with AN-5f as one lane: 2 lines verified, 13,452 B: Write 0xa178a0 hooked, WriteNamedBytes 0xa17880 in effect through it; `src/sg/cAnimResourceConstWrite.cpp`, `tests/anim_res_write.cpp`, fixture `tests/anim_res_write_fx.h` (ordered recording writer that throws and changes what Write re-reads, laid allocator for the over-reads). One ORIGINAL-BUG (stale decoded-key label locals). Mutants: 138 chosen and 40 mutgen, 5 survivors equivalent (status notes)) | Write W1-W3 and the first key format | 6.4 | an ordered recording cIGZOStream fake (slots 6/8/10/11/22/28), images from AN-5a's builder | medium: long, never ran | Sonnet medium |
| AN-5f (done in lane 261120e with AN-5e) | Write's other two formats and W5 | 7.0 | as AN-5e | medium | Sonnet medium |
| AN-5g (lane 261120f: the nine quantisers 0xa17120-0xa17500 and the range classes 0xa1ad40/0xa1ada0 verified, `src/sg/cAnimResourceConstBuildKeys.cpp`, `tests/anim_res_build_quant.cpp`; BuildFromSource P1-P3 written, not in effect: `src/sg/cAnimResourceConstBuild.cpp`, `tests/anim_res_build.cpp` over `tests/anim_res_build_fx.h` (a scripted 64-slot source, vbptr to its cISGResource base), through a face-vtable copy on counts <= 0; `arfx::gFill` fills new blocks so unwritten fields show. Lane 261120g: P4 (targets, kept channels, channel heads, `src/sg/cAnimResourceConstBuildTargets.cpp`) and P9 (IK chains and targets, `src/sg/cAnimResourceConstBuildIK.cpp`) written, not in effect, over `tests/anim_res_build_tgt_fx.h` (scripted 64-slot targets, channels, chains, IK targets; the object's primary slot 13; a Sprintf stand-in); 17 of 18 chosen mutants killed, 1 equivalent. Lane 261120i: P5 (0xa1311e-0xa1369f: uniform frames resampled into the director's cubic keys, the keys face, the components' array) written in `src/sg/cAnimResourceConstBuildChannelKeys.cpp` over `tests/anim_res_build_keys_fx.h`, 21 mutants killed; 27 of 28 more on P4/P9 killed, 1 equivalent; status entry 0xa12640 `reimplemented`, not in effect (src the Targets file, which holds the original calls). Left: P6-P8 (0xa1369c-0xa158f2), then the hook and the whole-function checks; semantics in `notes/feedback/261120g.md` and `notes/feedback/261120i.md`) | BuildFromSource P1-P5 and the six 112 B helpers | 5.5 | a scripted cIAnimResource source fake, an error sink | high: x87, the director | Opus |
| AN-5h | P6-P8 (0xa1369c-0xa158f2) as one unit: past P6's slot 45/56 calls nothing in a component's step calls out, so P6 and P7 have no fence and show only through P8's writes (lane 261120i; `notes/feedback/261120i.md`). Lane 261120j: the paths listed in `notes/feedback/261120j.md`; mode 0 written in `src/sg/cAnimResourceConstBuildKeyLists.cpp` (keys copied under the flag or a single key, or resampled; every class; the rotation's 8.7 unwrap; the all-alike cut; P8's mode-0 array; the key list is the library's std::list), over key-list cases in `tests/anim_res_build.cpp` (slots 28/45/56 in `tests/anim_res_build_keys_fx.h`). Lane 261120k: mode 1 in `src/sg/cAnimResourceConstBuildMode1.cpp` over `src/sg/cAnimResourceConstBuildKeyList.h` (the 9.7 unwrap with one ORIGINAL-BUG, P7's tangents and the H format, the merge, P8 modes 1/2, the cut's mode 1/2 formats), the 8 mode-0 survivors closed, then the finish: BuildFromSource hooked and `verified` (`notes/feedback/261120k.md`) | 9.3 | as AN-5g, plus `tests/anim_res_build_keys_fx.h` | high: quantisation rounding, angle unwrapping | Opus |
| AN-5i | (P9 done by 261120g, P5 by 261120i; the finish done in AN-5h by 261120k) | - | - | - | - |

BuildFromSource is one function: AN-5g to AN-5i write it in three source files and verify it once, at AN-5i (earlier
rows test their part through the whole body on sources that stop at their phase). The same goes for Write in AN-5e/f.

**A6/A7 split (scout of lane 261121a, AN-6).** Six classes, 170 db functions, 43.6 KB, nothing verified before. Group:
none had a status line; the lane uses a new group `cActiveAnim` for the base (one file per class, as A5 did), the rows
below their class name. Every class but the base is made by a factory the cDllCOMDirector ctor registers (clsids:
Camera 0xcd332895, Skeletal 0x3c154630, Loco 0xbc15313f, Attribute 0x49f5f8ab, Event 0xc8ebff4d), and created only by
A9's handlers: cChoreoHandlerAnim face slot 9 (0xa23550: Camera, Skeletal, Attribute by the resource's kind),
cChoreoHandlerLoco slot 9 (0xa23c30), cChoreoHandlerEvent slot 9 (0xa24b20), each then handing the instance to
0xa33870. The A9 call order on an instance, as far as traced: create, primary slot 9 (set up from the resource:
Skeletal's 0x9f8610 takes 15 arguments, the resource among them), face slots 2-4 (owner, flags, the +0xc list), 7/8
(add channels), then face slot 10 Update per tick, slot 11 ClearChannels and the release. AN-8 should confirm it.
Layout (A2 style): primary vtable at +0, vbptr +4, members, then vtordisp + cIGZUnknown vbase, vtordisp + the
cIActiveAnim face (19 slots, its own vbptr). Ten slot bodies were fused with their vtordisp thunk in one db function and
are now manual entries in `db/missed-functions.jsonl` (the thunks stay the image's): 0x9f6f40 (21, Attribute and Camera
face slot 0), 0x9f7df0 (21, Skeletal face 0), 0x9feb50 (102, Loco face 1), 0xa0a6f0 (46, Event face 1), the four QIs
0x9ff540 / 0x9f74a0 / 0xa0a650 (79) and 0x9fd900 (96) that tail-jump to the base QI, 0x9fd2c0 (26, Loco's +0x10c face
slot 1) and 0x9fab70 (10,043, Loco Update, behind the thunk 0x9fab64). Scratch detail: `build/an6-table.md`.

| class | layout (B), pointer members | lifetime | own B (ran) | float | fused bodies |
|---|---|---|---:|---|---|
| cActiveAnim (base, abstract) | 0x48: +8 refcount, +0xc the owner list (face slot 4 sets it; slot 14 count, slot 5 get, each element's slot 18 a vector of cIActiveAnim faces), +0x10 flag word (slot 2), +0x14 `vector<cChannelUber*>` counted, +0x20 cIEventKeyList face (our cEventKeyList, from the director: clsid 0x9b427bf9, iid 0xbb427bfe), +0x24 a `vector` of counted cIActiveAnim faces of other animations, each counted and released through ITS virtual base ([e+4] vbptr, row word 1, slots 1/2: _Tidy 0x246de0, range destroy 0x245790; face slot 18 returns the vector's address), +0x30 int (slot 3), vtordisp +0x34, cIGZUnknown +0x38, vtordisp +0x3c, cIActiveAnim +0x40 (vbptr +0x44) | ctor 0xa288f0 (244, flag unread), dtor 0xa289f0 (190), deleting 0xa28ac0 (32) | 1,985 (all ran but the deleting dtor, FindChannel, 0xa28cd0 and four forwarders): the lifetime, AddChannel 0xa28b10, InsertChannelFront 0xa28bc0, FindChannel 0xa28c70, IsActive 0xa28cb0, 0xa28cd0 (169, IK's only), QI 0xa28d90, RemoveChannelAt 0xa28e20, ClearChannels 0xa28ef0 (578), cChannelUber::SetActiveAnim 0xa26700, seven 8 B forwarders to the event-key list (primary slots 1-4, 6-8, family-only) | none | none |
| cActiveAnimAttribute | +0x34..+0x4c zeroed, four cChannelData at +0x40..+0x4c (F1-F4 channel types); unknown +0x54, cIActiveAnim +0x5c, a third face +0x64 | factory 0x9ff0b0, ctor 0x9febe0 (818), dtor 0x9fef20 (352), deleting 0x9ff090 | 3,931 (3,854): slot 9 0x9ff870 664, slot 10 0x9ff590 727, face 10 0x9ff130 1,027 | none | 0x9f6f40 (shared with Camera), 0x9ff540 |
| cActiveAnimCamera | as Attribute (vtables 0xe64b48 / 0xe64b78 / 0xe64b88) | factory 0x9f6f70, ctor 0x9f6a30 (818), dtor 0x9f6d70 (352) | 3,800 (0: nothing of it ran) | none | 0x9f74a0 |
| cActiveAnimEvent | +0x34 = 0x80000100, +0x50 word, +0x54 = 0x7fffff00 (window sentinel), +0x58 = 1, +0x5c byte, four director instances; vbases +100, +108 | factory 0xa0a560, ctor 0xa09030 (633), dtor 0xa092b0 (297) | 5,695 (5,542): slot 9 0xa09540 3,071, slot 10 0xa0a150 1,018, face 0 0xa09440 249, face 10 0xa0a5f0 51 | slot 9: 143 xmm, 16 x87 | 0xa0a6f0, 0xa0a650 |
| cActiveAnimSkeletal (IK, LookAt, LookAtDog derive from it) | +0x34 cChannelData (Q), +0x38 (XYZ); vbases +64, +72 | factory 0x9f7e20, ctor 0x9f7ab0 (505), dtor 0x9f7cb0 (219) | 7,415 (7,338) with slot 9 0x9f8610 (4,723, shared with IK, LookAt, LookAtDog: family-only) and face 10 0x9f7eb0 (1,704, FindIKTargetNode, no floats); lane 261121d: all but slot 9 ours, the unknown's QI 0x9f8580 (79) too | slot 9: 61 xmm, 13 x87 (12 of them `fstp` of returns) | 0x9f7df0 (hooked: only this class's face vtable reaches it) |
| cActiveAnimLoco | 0x114 (lane 261121g, settled; section 3 and `src/sg/cActiveAnimLoco.h`): +0x34 the cycles (cActiveAnim::HeldVector of counted cILocoCycle faces), +0x40 time (0x80000100 none), +0x44 a counted cycle face, +0x48 / +0x4c = -1, +0x50 20 slot values (ClearSlots zeroes), +0xa0 20 counted slot objects (EH vector ctor, element ctor 0x14c5b0 null, dtor 0x1fcd10 ReleaseVirtualBase), +0xf0 = 0.2f; unknown +0xf8, cIActiveAnim +0x100 (vbptr +0x104), cIActiveAnimLoco part +0x10c (vbptr +0x110) | factory 0x9faad0, ctor 0x9f98b0 (369), dtor 0x9f9a30 (212) | 21,390 (17,130): primary slots 9-19 (4,936), face 0 0x9f9b80 549, face 11 0x9fda40 88, +0x10c face slot 0 0x9fdaa0 4,260 (not run), Update 0x9fab70 10,043, 0x1a7910 394 (its helper) | Update: 999 xmm, 61 x87; 0x9fdaa0: 236 xmm, 45 x87; slot 16 0x9fa0e0: 132 xmm | 0x9feb50, 0x9fd900, 0x9fd2c0, 0x9fab70 |

Shared and left the image's: cIActiveAnim face slots 1-6, 12, 13, 16-18 and the vbase AddRef/Release (0x9e14d0,
0x9e16b0) are one- or two-instruction bodies shared with unrelated classes (cEventKey, cWayPoint, cCustomAnimTimer2,
cBoneDataExtension...), and primary slot 5 is 0x15e550 (verified elsewhere). Library, never ported: 0x9e18d0 (vector
emplace), 0x18c0c0, 0x245830, 0x245790, 0x246de0, 0x176f00.

Big bodies (phases are address ranges in the original; sizes approximate):
- *Loco Update 0x9fab70* (10,043 B, face slot 10, thiscall on the face, `ret 0`, aligned EH frame): P1 0x9fab70-0x9facb0
  (320 B) owner (face slot 12), its controller (QI 0xdc1d0085; slot 18 the cycle, exit if none), node (owner slot 28),
  the node's extension (QI 0xe51c10f5); P2 -0x9faf59 (680 B) the cycle's speed (slot 22), controller slots 40, 41, 47,
  51 and 0x1a7910 (Dot/RotateByQuaternion/sqrt, 394 B, only this caller), a counted member +0x44 (QI 0xdc152dbf); P3
  -0x9fb0bd (360 B) +0x44 slot 14, slot 7(1,-1) and (10,-1) into +0x48 / +0x4c, 20 weights from controller slot 32 and
  channels 200+i (slots 7, 5) into a counted array, normalised in two groups of ten; P4 -0x9fd235 (8.5 KB, sub-phases at
  0x9fb99d, 0x9fbaa4, 0x9fbb07, 0x9fbcc9, 0x9fc65b) the blends: controller slots 4, 7, 13, 19-22, 24, 26, 27, 30, 31,
  event hash 0x2fa18737, sqrt, QuatFromAxisAngle, QuatRotate, MakeTransitionBlend 0xae4900, MakeBlendForSource 0xae4d10;
  P5 releases. Fences: every controller and cycle call. Inputs: a controller fake answering the slots above, a cycle fake
  (slots 20, 22), channels by id. Write it in two rows and verify once, as BuildFromSource was.
  Lane 261123l verified 0x1a7910 (HeadingOf) and read the body to 0x9fbf83 (asm about 1,320 of 2,440 lines) without
  writing it. What it found: the "controller" is the request's cIChoreoRequestLoco (QI 0xdc1d0085), slots named in
  `db/methods/cChoreoRequestLoco.jsonl` (SetState 4, Path 18, headings 19/20, Turn 21, Speed 24, SpeedBlend 25,
  StartKey/Phase 26/27, EndKey/Phase 30/31, SlotWeight 32); the "cycle" +0x44 is the cILocoSet (Count 14, FindNext 7,
  At 5, Bracket 10). The P3 weights are normalised once over all 20, not in two groups (`sum > C` with C at 0xa0d9e82c),
  then again over the slots Bracket(i+100, speed) found a cycle for. Then the own primary slots: TurnToward 15 when no
  distance is left, BlendFromSource 16 for a short straight path (chord turned by -Turn about z), else FindCyclePair 11
  (kinds 6 and 7), BlendRates 13 twice (skipped for magic 0x2fa18737), BlendPlace 12 (state 5 when the end pair covers
  the distance) or a cycle-count fit with a phase wrap loop and up to 10 refinement steps, then the tail (AddCycle 17,
  AddSlotCycles 18, SetEndPhase, MakeTransitionBlend into SetBlend, MakeBlendForSource into BlendFromSource, MarkCycles
  19). Ghidra annotation at 0x9fab64. Lane 261123l then wrote and verified it (the body 0x9fab70, 10,043 B, hooked
  behind the image's vtordisp thunk; hand CRC). Source: `cActiveAnimLoco::Update` in src/sg/cActiveAnimLoco.cpp, one
  private helper per phase (ReadPath, WeighSlots, StraightBlend, FindPairs, BracketSlots, BlendSlots, SplitShort,
  SplitLong, Timing, AddStartCycles, EndPairTime, Eases, CyclePhases, AddMovingCycles, AddEndCycles) over a LocoPlan
  of the body's locals. Test: tests/anim_active_loco_plan.cpp (ActiveAnimLoco_Plan, 3000 cases, 20 paths) with
  U-object fakes for every interface it reaches (owner, list, request and its cIChoreoRequest face, path, node and
  check object, source, cILocoSet, resources, speed blend, cycles), recorders for the primary slots 11-19 and
  stand-ins for MakeTransitionBlend 0xae4900 and MakeBlendForSource 0xae4d10; the narrowings are in its header.
  Lane 261123r verified the rest: TurnToward 0x9fa6d0, BlendFromSource 0x9fa0e0 (the slots 15/16 Update calls) and the
  part's PlanFromRequest 0x9fdaa0 (ActiveAnimLoco_TurnToward, _BlendFromSource, _PlanFromRequest in the same file), so
  every cActiveAnimLoco body is ours. Update's receivers are named (cIGZUnknown QueryInterface, cIChoreoRequest
  slot 28 Node, cIPath slots 18 StrategyPosition / 20 StrategyHeading / 22 Length, the handler's cIChoreoHandlerLoco
  slot 3 LocoSet, cIChoreoRequestLoco slot 23 DurationMs) except the node's: its virtual base's slot 18 and its slots
  67 and 77 stay numbered (class id 0x2fa18737 compared on slot 77's answer; the one candidate face, cLocomotable's
  +860 table 0xdb19a0, has slot 77 0x285940 fitting but slot 67 0x265a10 taking 8 bytes of arguments where Update
  passes none). A null node, a refused owner or list QueryInterface and a null AddCycle all fault in the original
  (0x9fac66, 0x9fac05, 0x9faedf; AddCycle 0x9fd460 calls slot 3 on its new cycle), so they are outside the input
  range rather than narrowings. cIActiveAnim slot 10 is void with no parameters (annotated tentative: Loco and Skeletal
  0x9f7eb0 end in a bare ret, Camera, Attribute and Event are void Update in verified source).
- *Skeletal slot 9 0x9f8610* (4,723 B, 15 args, the anim resource among them; shared by the Skeletal family): P1
  -0x9f88ad (670 B) name tests (cRZString EndsWith, Left, NameCrc); P2 -0x9f8c19 (870 B) channel types (cChannelTypeQ)
  and director instances; P3 -0x9f8e52 (570 B) counted swaps of arguments a6-a9 into members; P4 -0x9f97d9 (2.4 KB)
  std::string building (inlined MSVC basic_string, library helpers 0x1412ed / 0x14147b) and the rest-pose offset
  (QuatFromAxisAngle, QuatRotate, QuatMultiply, 0xa26750); P5 releases. Inputs: resource and target fakes with names.
  Findings of lane 261121d (AN-6d, handed back as AN-6d2): no `shared_vf_*` name; xrefs: only the slot 9 entries of the
  four family vtables (Skeletal 0xe64c7c, IK, LookAt, LookAtDog: ordinary inheritance, so hookable once verified).
  Arguments (from face slot 10's calls): `this` in ecx, then a1 node, a2 queue, a3 rig, a4 resource, a5 target, a6
  channel, a7 second channel, a8 the item's or chain's channel, a9 the IK channel, a10 the rig's flag (byte, ebx+0x2c),
  a11 IK, a12-a13 two words (rig value / IK node and bone / queue answer and out word), a14 root (byte), a15 event; aligned
  frame (`ebx` = the entry esp). P1 opens with a Q-type test of a6 (cChannelTypeQ::Instance, a6 slot 15, the channel
  type's slot 0 then Q's, slot 4 the same: the type asked first, unlike face 10's first loop), then a local cRZString
  (vtable 0xd9b470) named from a6: a10 set, a6 slot 20 (0x50) fills it and slot 22 gives the id; else slot 19's text
  through 0x1ad827 and slot 21. EndsWith (0x1acd83, case-sensitive) against two suffixes at 0xe64c04 / 0xe64bfc (their
  lengths in 0x1066444 / 0x106632c); the first with a Q channel takes Left(len - 3) (0x1ad13b), AssignText 0x26be10 and
  NameCrc 0xae6870 as the new id. P3/P4: two inlined `std::string` builds (0x9f8e52-0x9f9079: capacity 0xf/0x16 SSO
  tests, 0x1412ed aligned allocate, operator new 0x824632, memcpy, sized delete 0x824624), then NameCrc of the result
  and hash 0xb73235d7 asked of a5. Floats: the 13 x87 ops are 12 `fstp` of float returns from virtual calls plus one
  `fadd` (0x9f8889), so no x87 arithmetic to reproduce beyond a float sum of two returns; the SSE work (61 ops) is in
  0x9f88d0-0x9f8a90, the rest-pose block 0x9f9130-0x9f94c0 (QuatFromAxisAngle, two QuatMultiply, QuatRotate) and
  0x9f96b0-0x9f96e0. Callees: verified and ours: NameCrc, the Quat functions, GetDirectorFrameworkObject 0x1ae18d,
  EndsWith, Left, AssignText, ~cRZString 0x141193, ToChar 0x1acd4f; not ours (original_calls): 0x1ad827 (cRZString from
  text), 0x2574c0 (cRZString from a std::string), 0x14147b, 0xa26750 (cChannelUber's link setter). Library: 0x1ba0fb
  (std::operator+), 0x1411c0, 0x1412ed, `_invalid_parameter_noinfo_noreturn`. Fixture: AN-6d's `tests/anim_active_skel_fx.h`
  (skfx: target, channel, chain and IK fakes, the rig and queue shells, the step recorder) plus channel names (slots 19-22
  answering texts) and a node with bones for P4; the bone builder the AN-6d brief asked for is still to build (face 10
  stands in FindIKTargetNode, so it never needed one).
- *Loco +0x10c face slot 0 0x9fdaa0* (4,260 B, `(this, toEndPose, addStill)`, not run in game): DONE, lane 261123r
  (PlanFromRequest: ActiveAnimLoco_PlanFromRequest, 6000 cases, 22 paths, on the Update rows' U-object fakes).
- *Event slot 9 0xa09540* (3,071 B, `(this, int)`): P1 -0xa09644 (260 B) the owner (vbase face slot 3), its slot 34
  extension, the key list (slot 16, else member +0x3c), owner slot 28; P2 -0xa0972d (230 B) the window against the
  +0x54 sentinel 0x7fffff00; P3 -0xa09f16 (2 KB) the event-key walk (list slot 6 per key, the key's slot 11 handler,
  owner slots 28-63); P4 -0xa0a116 (500 B) wrap and the window update; P5 releases.
  Lane 261121f read P1-P2 (to 0xa09860): the owner is the real face's slot 12 (counted, state 0); its primary slot 34
  (0x88) is the source (null: +0x34 = time, +0x58 = owner slot 47, out); the source's slot 36 is the speed (x87, stored
  as a float), its slot 16 the key list (null: this+0x3c), the previous time read after slot 16; +0x38 = owner slot 62;
  the handler (owner slot 55, counted, state 1) and handler list (owner slot 28, its slot 56 the count) as in slot 10.
  Then owner slot 49 stored as a float gives `backward = 0.0f > r` (comiss); the +0x50 flag against owner slot 56 picks
  list slot 18 or 19 (minus 1 when backward); delta = subss(+0x38 re-read, previous); the wrap flag needs +0x54 ==
  0x7fffff00, owner slot 60 (al) and owner slot 63 != 0x7fffff00; limit = (backward ? 1 - slot 41 : slot 41) fmul speed
  (x87, PC). Owner slot 31 (al) with +0x5c clear sets +0x5c and hands +0x4c's slot 7 the time, then this's slot 1.
  Implement it with UpdateFromRequest's helpers (FmulStore, Subss) and its test's fakes (tests/anim_active_event_request.cpp).
  Hook crc 0x9f08843a.
  DONE, lane 261124j (ActiveAnimEvent_UpdateWithoutRequest, 6000 cases, 38 paths, default FP mode only). Findings: the
  no-mark sentinels are +-2147483392.0f (0x4efffffe at VA 0xa0db1404, 0xcefffffe at 0xa0e65858), not +-2^31: read them
  with `classinfo.py --consts <VA> 1 --as f32`. `1 - fraction` is the x87's `fld1; fsubrp` (OneMinus: no SSE inexact
  flag left in MXCSR); the wrap's `delta + duration` is an `addss` with delta the destination (Addss: of two NaNs
  delta's comes back; a plain `+` lets MSVC swap the operands). The second wrap pass tests `pastLimit && t >= limit`
  where the first tests `||`: reproduced as the image has it (not marked a bug; which was meant is unknown).

| row | functions (RVA, bytes) | KB | fakes and fixtures | risk | model |
|---|---|---:|---|---|---|
| AN-6a (lane 261121a, DONE: 19 functions verified) | cActiveAnim base, all own bodies (above) | 2.0 | `tests/anim_active_fixture.h` (built): the object laid on the image's vtables with a vbtable row per subobject, channel fakes on cChannelUber's layout, owner fakes (primary slots 1, 12, 14, 16-18, 23-26), the list fake at +0xc, the director stand-in for cEventKeyList, animation shells (fastcall vtables with a vbptr) for the held vector. NOT built (left to AN-6b on): the target node with bone extensions, the recording event handler, the timer fake | medium: virtual-base layout, counted vectors | Opus |
| AN-6b (lane 261121e, DONE: 17 functions verified) | Attribute + Camera: lifetimes, slots 9, 10, face 10, fused 0x9f6f40, QIs. One template `cActiveAnimOutletBodies<Camera>` (src/sg/cActiveAnimAttribute.cpp) holds FindOutlet, MakeChannel, Update and QI for both; the Camera differences are mutant-covered: no name flag, slot 10 with 4 arguments, children filtered on slot 28 != 0xa, the outlet named by the range's category, no 0x4485a8db flag block. A release (slot 2) that throws ends the original in std::terminate, so the unwind states reachable only through a release throw are unreachable (equivalent mutants). | 7.7 | `tests/anim_active_attr_fx.h` (XF web of 72 slots), `_life`, `_outlet`, `_chan`, `_update` headers | low-medium: twins, no floats; Camera never ran | Sonnet medium |
| AN-6c (lane 261121f: 9 functions verified, 2,517 B; slot 9 0xa09540 done by lane 261124j, see below) | Event: lifetime, slot 9 0xa09540, slot 10, face 0, 1, 10, QI | 5.7 | AN-6a's fixture, event-key fakes (AN-3), an owner with slots 28-63 | medium: window sentinels, SSE | Opus |
| AN-6d (lane 261121d, DONE: 7 functions, 2.6 KB) | Skeletal: factory 0x9f7e20, ctor 0x9f7ab0, dtor 0x9f7cb0, deleting 0x9f7d90, face 0 0x9f7df0, face 10 0x9f7eb0, unknown-face QI 0x9f8580 | 2.6 | `tests/anim_active_skel_fx.h` (skfx, built): 32-slot fakes with answer lists, vtordisp shells for the request, rig, queue, resource, targets, channels, chains, IK targets, the type parts and data faces; stand-ins for the base lifetime, the pool, cChannelData's ctor, the type singletons, the base QI and FindIKTargetNode; a step recorder at primary slot 9 | done | Opus |
| AN-6d2 | Skeletal slot 9 0x9f8610 (handed back by AN-6d; findings above). Lane 261121h: source written by phase (src/sg/cActiveAnimSkeletalStep*.cpp, builds, not hooked, untested); semantics notes in the lane's build/sem_9f8610.md. Lane 261121i: **done, verified, hooked** at the body; fixture tests/anim_active_skel_step_fx.h, 8 difftests (tests/anim_active_skel_step.cpp), 29 counted paths; own mutants 16 (15 killed, 1 equivalent), generated 98/120 killed (the rest argued equivalent in the status notes); 0xa26750 stays original; the float sum goes through x87::AddStored (src/misc/X87.cpp) | 4.7 | skfx plus channel names and a node with bones | high: inlined std::string, quaternions; AN-7 (IK) builds on it | Opus |
| AN-6e (lane 261121g; part a DONE: factory 0x9faad0, ctor 0x9f98b0, dtor 0x9f9a30, deleting 0x9f9b10, face 11 0x9fda40 verified, layout settled in section 3; part b DONE but 0x9fa6d0 and 0x9fa0e0: slots 9-14, 17-19, face 0 and 1, QI, part 1 verified, 3,477 B) | Loco: lifetime, primary slots 9-19, face 0, 1, 11, QI, 0x9fd2c0 | 6.5 | `tests/anim_active_loco_fx.h` (locofx): the object on gLoco with a drawn vbptr row, cycle shells (slots 2, 34 counted, answer lists), slot-object shells, stand-ins for the base's Construct, Destruct and face ClearChannels, recorders at primary slots 9 and 10, +0x44 changed after the n-th fake call | medium: SSE, x87 in slots 15-16 | Opus |
| AN-6f (lane 261123r: 0x9fdaa0, 0x9fa6d0 and 0x9fa0e0 verified, 6,492 B; 0x1a7910 done by lane 261123l) | Loco 0x9fdaa0 + 0x1a7910 | 4.7 | AN-6g's controller fake | high: never ran | Opus |
| AN-6g, AN-6h | Loco Update 0x9fab70 P1-P3 + P4 to 0x9fbcc9, then the rest, the hook and the whole-function checks | 10.0 | a controller fake (40-odd slots), cycle fake | high: the biggest body, x87 and SSE mixed | Opus |
| AN-6s (lane 261121j: interface scout, no function verified) | Receivers of the slot calls in the A6/A7 sources: cIChoreoRequest, cILocoCycle, cILocoSet, cIAnimResource(Const), cIActiveAnim named in db/methods; cActiveAnimLoco.cpp converted to `As<ifaces::X>` (see "Receivers and interfaces") | 0 | - | low | Opus |

AN-6b, c, d and e can run in parallel after AN-6a (disjoint files; each extends the fixture in its own section). AN-6f to
AN-6h need AN-6e's layout. Too small for a row of its own, AN-6a is the base and the fixture part 2.

### Receivers and interfaces (scout 261121j)

Slot calls in the A6/A7 sources before the scout: 24 files, 796 calls, 83 nameable (`tools/slotcalls.py --summary`).
Facts in `db/methods/<group>.jsonl` (lane 261121j); confirmed = read from a body or a verified source, else tentative.

| Receiver (interface) | Class, face vtable | Ours? | Slots named | Where called |
|---|---|---|---|---|
| cIChoreoRequest | cChoreoRequest, 0xe620dc at +212 (cChoreoRequestAnim 0xe62214 at +248) | ours (src/sg/cIChoreoRequest.h, lane 261124s; base verified) | 64, confirmed | Loco, Event, Skeletal (the "controller", "owner", "source", "request" of our comments), SGUtilitiesBlend/Choreo |
| cILocoCycle | cLocoCycle, 0xe6599c at +160 | ours (part verified) | 62 | cActiveAnimLoco AddCycle, AddSlotCycles, face Update, MarkCycles, AddTime |
| cILocoSet | cLocoSet, 0xe65b38 at +52 | ours, verified | 16, confirmed | cActiveAnimLoco +0x44 table (FindCyclePair) |
| cIAnimResourceConst | cAnimResourceConst, 0xe66470 at +44 | ours (verified bodies) | 34 | the "cycles" of FindCyclePair, BlendPlace, BlendRates, LengthWeight (our comments said cILocoCycle: wrong); cILocoCycle slot 36 |
| cIAnimResource | cAnimResource, 0xe65f2c at +204 | ours | 54 | cAnimResourceConstBuild's source |
| cIActiveAnim | the A6 face (Loco 0xe64e0c at +256) | ours | 9 earlier + 10 | Loco face Update (slot 12 Owner, 13 OwnerList) |
| cIGZUnknown | every face's virtual base | image (framework) | 0 QI, 1 AddRef, 2 Release | everywhere; left raw |

Unknown: the OwnerList at cActiveAnim +0x0c (face slot 13) and the target its slot 10 answers (slot 1, five
arguments); cIAnimTarget's slots (cAnimTarget.cpp 16/70 nameable); the channel and IK receivers in Skeletal,
SGUtilitiesBlend and the AN-7 bodies; cIChoreoQueue. Not done: typing of receivers in the Ghidra bodies (0xa09540,
0x9fa6d0, 0x9fa0e0, 0x9fab70, 0x9fdaa0, 0x1a7910) and field annotations of cChannelUber written by Skeletal.

Map (bottom-up): cLocoSet holds counted cIAnimResourceConst pointers; cLocoCycle holds the resource (+0x0c, counted),
instances (+0x6c, +0x70) and a linked cycle (+0x80, counted; +0x84 uncounted inner); cActiveAnimLoco owns its cycles
and slots (Release in ClearCycles/ClearSlots) and borrows the request (cActiveAnim +0x10, uncounted). Virtual calls
leaving animation: cIChoreoRequest (A9, image) and cIGZUnknown only. Warnings: cIChoreoRequest's getters 36-38 are pure
in cChoreoRequest (cChoreoRequestAnim's bodies); cILocoCycle slot 39 Ref18 is a pointer, not a float; slots 5/6 of
cIActiveAnim share one body.

### A10 custom choreography (lane 261125f)

nTSSG::cCustomChoreoQueue (td 0x109f598, Create 0x2bbaa0, size 0x16c) is ours whole: src/sg/cCustomChoreoQueue.{h,cpp},
a real C++ class deriving from our nGZSceneDBAnim::cChoreoQueue, plus nTSSG::cICustomChoreoQueue (src/sg/cICustomChoreoQueue.h,
iid 0xfb87c2b9: PushKey 0, PushKeys 1, PopKey 2, ClearKeys 3, KeyCount 4). Layout: cChoreoQueue at +0, the key list
`std::vector<fx::CountedRef<cIEventKey>>` at +0x140, faces cIExtension +0x150, cIChoreoQueue +0x158,
cICustomChoreoQueue +0x164; referent at +0xc. Its own code is small: 1,176 B of bodies plus ClassId (6 B), about 2.2 KB
with its 102 vtordisp thunks. The scout's 21.7 K counted every inherited cChoreoQueue body in its tables.

- Hooked: Create, the constructor (through its /alternatename alias, ret 4), destructor, deleting destructor, QI,
  ClassId, PushKey, PushKeys, PopKey, ClearKeys. KeyCount 0x2bbcb0 is a folded body (not hooked; in effect through our
  table). Thunks are not hook points; 0x2bba83 and 0x2bbb58 are VtordispThunks' entries.
- PushKeys reads the list's count once as a signed int (a negative count pushes nothing). PopKey returns the front key
  counted (AddRef) and erases it; the test never pops a null front key (the game never pushes one: a narrowing to what
  the game ensures, written in the test).
- Test: SG_CustomChoreoQueue_Slots (tests/anim_custom_choreo_queue.cpp, 128 seeds) on the shared fixture
  tests/anim_choreo_queue_fx.h (split out of tests/anim_choreo_queue.cpp, which now uses it too). The adapters are
  checked by a direct-body route (image RVA against our adapter) inside it.
- Not done (still `mapped`): cEventHandlerCinematics (~2.5 K), cEventHandlerReach (3.3 K), cCustomEventHandler2 (7.7 K),
  in that order (smallest first); stopped for budget. Their calls into the queue can use cICustomChoreoQueue by name.
