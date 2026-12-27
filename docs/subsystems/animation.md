# Animation campaign: subsystem map and lane plan

Lane XN, 2026-11-06: the campaign's dependency-map lane (`docs/roadmap.md`, Campaign order, *Inside a campaign*). It was
a planning lane, with no `src/` work.

**Measure.** Sizes come from `tools/subsystems.py --summary --no-write` after XN's filing changes. "Filed" is what the
map files here; "guess" is what stays in `other` with animation as its guess. Class and cluster sizes take filed plus
guess, with unnamed functions given to the class of their callers, then to the class before them by address: a size
is a planning figure, and a lane checks the owner of unnamed rows before taking them. "Ran" is the reference set
(`docs/coverage.md`: run-1023 plus six lots, one session), not run-1023 alone. Run-1023 played lot 6, where Sims hardly
walk, so it understates this campaign: 185,885 B against 407,074 B of the clusters below (cActiveAnimLoco 0 against
18,519, cLocomotable 80 against 42,483). Edges are function-level, by distinct callee bytes.

| | funcs | bytes | verified | evidence | inferred | guess |
|---|---:|---:|---:|---:|---:|---:|
| animation (XJ's filing) | 3,406 | 499,497 | 7,273 | 330 KB | 170 KB | 69 KB |
| animation (now) | 4,258 | 583,398 | 7,273 | 355,050 | 228,348 | 69,968 |

**Campaign: 653,366 B in 4,536 functions and 122 classes (filed + guess), 646,045 B to do. 407,074 B of it ran (62%).**
`coverage.py queue --subsystem animation --whole` over the reference set gives 390,466 B in 2,169 functions and 98
groups; it leaves out 182 library instances, 22,681 B, which stay the toolchain's. It has no hard test boundary except
the recorder's video imports (section 5).

## 1. Scope

The campaign is two layers, both running on the scenegraph's node code:
- **nGZSceneDBAnim** (0x9d0000-0xa33000, 389,905 B, 380,549 of it animation): resources, channels, active animations, IK,
  the choreography queue. It does not know about Sims. It is the module the rest of the game calls; the small remainder
  of that range is cRZCursor and other framework code, rightly filed elsewhere.
- **The game's node chain** (0x255f70-0x288c00, then the custom layer at 0x2b6000-0x2bd480): nTSSG::cObject > cAnimatable
  > cLocomotable, the base of nTSSG::cPerson, with the custom queue, event handlers and timers.

### What XN moved

XJ's rules filed the two ends of the chain differently from the middle. Rule change in `tools/subsystems.py` (commit
ab312e88), which moves whole classes and then ripples through the inferred and guessed bands:

| from | to | B | what |
|---|---|---:|---|
| scenegraph | animation | 45,208 | cObject 12,538, cAnimRequest 2,854, cCustomChoreoQueue 1,725, cCustomAnimTimer2 1,346, cSharedChannelFunction 766, the rest of the chain |
| other, guess scenegraph | animation | 23,242 | among them 0x27dc00 (4,085 B, the walk-style parser) and 0x9d3260 |
| other, guess animation | animation | 12,381 | promoted by the class rule |
| other, guess scenegraph | other, guess animation | 7,644 | |
| scenegraph | other, guess animation | 5,166 | |

Moved rows sampled by hand: scenegraph to animation 15/15, other to animation 12/12.

**How right the inferred share is:**
- Inferred band: the 30 largest functions 30/30 right; 40 size-weighted at random (seed 1) 40/40. Both by digest
  (callers, callees, strings, vtables), not by decompile. The digest shows the neighbours, so this isn't independent of
  the rule (`docs/subsystems.md`, the block holdout); the band is good enough to plan on.
- Guess band: 25 sampled, 20-22 right. Unclear: 0x7e78a0, 0x7e6630, 0x3aa720, 0xd95a90, 0x7eb8a0. Those are helpers
  in mixed modules: a lane takes a guessed row only after looking at it.

### Filed elsewhere, but the family's

A lane's status group claims these; no filing change is needed.
- Inside 0x255f70-0x288c00 (203,301 B, 149,212 filed here): `other` guessed scenegraph 11,757, simantics-vm 4,732,
  sim-core 2,332, objects 1,439; filed simantics-vm 3,610, scenegraph 2,715, cas 1,632. The largest: 0x267ee0 (3,204),
  0x26a700 (2,645), 0x2601d0 (2,536), 0x25a4b0 (1,778), 0x2629b0 (1,632), 0x265ff0 (1,521), 0x26cbe0
  (RecordAnimationTrack, 1,389), 0x274c20 (1,366), 0x284a10 (1,090), 0x2616c0, 0x272210, 0x259610, 0x259390. They are
  filed by a data reference or a caller guess, and sit between the class's own slots.
- 0x2b6000-0x2bd480: 11 small stubs guessed scenegraph, about 1.3 KB.
- Helper modules: 0xae2280-0xae8000 (23,675 B: 14,416 guessed animation, 4,225 guessed scenegraph, including 0xae5840
  2,611), 0xaf3860-0xaf46e0 (4,442), 0xc63380-0xc643b4 (IK math), 0x7eced0 (4,235), 0x7764a1 (recorder, 2,269),
  0x401f00-0x404300 (the recorder's GPU state, 7,920; largest 0x403340 2,854).

0x7dd000-0x7f3000 is a mixed module of unnamed helpers, not triaged. Five campaigns guess into it.

**Stays out:** nTSSG::cPerson (77,568 B of its slot bytes are bodies animation owns, see section 3; the class is
sim-person's). cTSObject and cEdithObject are not derived from nTSSG::cObject: bases cITSObject, cIGZSerializable and
cEdithObject > cTSTreeSim. They own a node and are called back by it, so a fake is enough. cTSAnimTable is here.

## 2. Dependencies

### Out of animation

Static direct calls, filed code, after the moves:

| into | calls | callees | B | not done | what |
|---|---:|---:|---:|---:|---|
| framework-gz | 745 | 98 | 11,200 | 2,099 | director, allocators, cRZString |
| other | 442 | 164 | 33,000 | 32,296 | the guessed rows above, mostly this campaign's own |
| **scenegraph** | 418 | 105 | 17,665 | **2,995** | cExtension, cSGResource, node templates, cBranchNodesMask: 83% done |
| rendering-gfx | 134 | 26 | 2,373 | 8 | done |
| simantics-vm | 55 | 11 | 4,318 | 3,514 | from the chain |
| persist-dbpf | 18 | 6 | 272 | 20 | |
| cas | 16 | 2 | 1,636 | 1,636 | one function, 0x2629b0, the family's by address |
| ui-windowing | 14 | 11 | 894 | 526 | recorder |
| ui-game | 12 | 3 | 157 | 30 | |

Observed at run time in run-1023 (`coverage.py deps --by group`, which also sees virtual calls):
- animation -> scenegraph 5,963 B in 41 callees: cLightingManager 3,321, cShadow 557 + 301, ~LightingManager 238,
  cFindAttributeNodesTraversal 224, cVideoBroadcastManager 192, cTSSGSystem 167, cSceneManager 162 + 122. Nearly all from
  the chain; nGZSceneDBAnim's own are a few hundred bytes: camera-manager helpers 95 + 78, cTSSGSystem 21, and a shared 238 B callee.
- animation -> objects 12,629 B: cObject and cAnimatable into ~cEdithObject 4,005 + 3,513 and cTSObject 3,252.
- animation -> world-lot 4,064, persist-dbpf 2,645, ui-game 2,345.

### Into animation

| from | calls | callers | what |
|---|---:|---:|---|
| sim-person | 360 | 191 | cPerson 344: the class above the chain |
| objects | 125 | 65 | cTSProduct* calling tiny folded stubs (static); run time, cEdithObject and cTSObject -> cObject and cAnimatable 21,727 B in 106 callees |
| scenegraph | 57 | 31 | run time 16,887 B in 119 callees, mostly slots (extension and virtual dispatch), from cTSSGSystem and the node walks |
| other | 53 | 48 | |
| cas | 38 | 35 | |
| simantics-vm | 24 | 16 | the animate primitives |
| ui-game | 23 | 15 | |
| world-lot | 14 | 9 | |

### Order against the scenegraph

**Interleave: nGZSceneDBAnim doesn't wait, and the chain comes after the scenegraph's lighting clusters or cuts them.**

| clusters (section 4) | to do | needs from unfinished scenegraph | order |
|---|---:|---|---|
| A0-A10, nGZSceneDBAnim and the custom layer | 424 KB | 2.7 KB summed over the clusters (A8 1,028, A10 1,003, filed or guessed), all small: original calls for a lane or two | any time, alongside the scenegraph's later clusters |
| A11-A13, the chain | 192 KB | the 2,995 B above plus the lighting and shadow calls: 5,963 B at run time; the guessed 9,544 + 2,831 + 4,150 B are mostly the chain's own rows (section 1) | after the LG lighting lanes, or before them with these as `original_calls` |
| A14, recorder | 29 KB | 150 B | last, not on the way to anything |

The scenegraph needs animation only by virtual dispatch: its calls in land on interface slots, so its lanes test against
fakes and don't wait. That makes 16,887 B in and 5,963 B out at run time, and neither blocks the other.

The chain sits below objects and sim-person: cEdithObject and cTSObject call it, and cPerson derives from it. So the chain
goes before the cTSObject and cPerson lanes that remain. Bottom-up, by `coverage.py deps`, animation comes at position 8,
with 25,546 B into later campaigns (objects 12,629, scenegraph 5,963, persist-dbpf 2,645, ui-game 2,345). It is inside the
big cycle {animation, audio-video, neighbourhood, objects, scenegraph, ui-game, ui-windowing, world-lot}.

Cut edges:
1. **Chain -> cTSObject, cEdithObject:** a fake owner (cITSObject) in tests; the game keeps its own until objects' lanes.
2. **Chain -> lighting and shadow:** original calls, recorded fakes in tests.
3. **Chain -> simantics-vm (3,514 B), cas:** mostly rows of the family (section 1); take them, and fake what's left.
4. **cPerson -> chain:** not animation's concern, but see section 3 for hooks.

## 3. Layouts and families

Moved to `docs/subsystems/animation/layouts.md` (2026-11-24): the node chain, the packed keys and the resource file as a memory image, the interface chains, and one bullet per class or family. Read the bullet of the class you work on.

## 4. Classes and layers

Clusters are classes that call each other most; the layers come from the run-time edges between them.

| cluster | classes | bytes | fns | ran | done | guess |
|---|---|---:|---:|---:|---:|---:|
| A0 rest | free nGZSceneDBAnim, director | 8,633 | 104 | 8,068 | 2,429 | 70 |
| A1 keys | cSharedChannelCubicKeys 10,466, ConstProxy 1,214, 2 5,305, 3 8,297, 4 21,767; UniformFrames 3,598; cSharedChannel 1,965 | 53,522 | 282 | 14,875 | 0 | 98 |
| A2 channels | types, strategies (Q 6,868, base 3,354, XYZ 2,083), cChannelData, Uber, outlets, cChannelFunctionHair 7,735, shared functions | 53,585 | 613 | 36,551 | 2,477 | 1,628 |
| A3 events and targets | cEventKey, List, Channel; cAnimTarget, cIKTarget, cIKChain 5,929; cBlendFunction2 5,745, cBlendInterval; cAnimTimer, cCustomAnimTimer2 | 35,758 | 453 | 19,434 | 710 | 1,068 |
| A4 paths, loco data | cPath, cPathData, cPathStrategy*, cWayPoint, cLocoCycle 7,981, cLocoSet 4,845 | 30,048 | 255 | 21,624 | 0 | 31 |
| A5 resources | cAnimResourceConst 36,665, cAnimResource 7,087, cAnimScene 6,690, cCinematicScene 4,934, cTSAnimTable | 56,574 | 283 | 7,544 | 540 | 1,657 |
| A6 active base | cActiveAnim, Attribute, Camera, Event, Skeletal | 24,842 | 125 | 20,461 | 0 | 505 |
| A7 active loco | cActiveAnimLoco | 23,013 | 44 | 18,519 | 4,300 | 1,877 |
| A8 IK, look-at | cActiveAnimLookAt 17,814, LookAtDog 12,284, cActiveAnimIK 8,262, cIKStrategy7DOF 8,513, LookAt, LookAtDog | 53,113 | 200 | 35,039 | 0 | 4,451 |
| A9 choreography | requests, handlers, cChoreoQueue, cAnimManager, cSceneDBAnimSystem 8,775 | 49,808 | 703 | 40,202 | 439 | 1,083 |
| A10 custom | cCustomChoreoQueue 21,662, cCustomEventHandler2 10,784, handlers, cAnimRequest, cAnimEventCB | 42,478 | 322 | 30,708 | 333 | 7,477 |
| A11 cObject | cObject 63,012 and the cIObjectV template stack | 68,689 | 507 | 51,940 | 0 | 10,223 |
| A12 cAnimatable | | 71,636 | 287 | 59,609 | 183 | 15,908 |
| A13 cLocomotable | | 52,302 | 283 | 42,483 | 210 | 13,049 |
| A14 recorder | cAnimationRecorder 22,903, cTSWinAnimationRecorder 5,940, VfW thunks | 29,365 | 75 | 17 | 0 | 10,843 |

**Layers** (run-time edges, distinct not-done callee bytes, of 150 B and up; a heavy back edge is noted):
- **L0, keys and channels.** A2 -> A1 13,326; A1 -> A2 4,266. A cycle by interface. A1 goes first: keys are data with
  few callees (only 18 B not done out of the campaign), and A2's calls into them are through cISharedChannel.
- **L1, data.** A3 -> A2 755, A4 -> A2 542, A4 -> A9 1,978 (a back edge: path code asks the queue), A5 -> A3 289.
- **L2, active animations.** A6 -> A2 5,065, A6 -> A3 1,805, A6 -> A1 822, A6 -> A10 9,783 (event dispatch through virtual
  handlers: a fake). A7 -> A4 6,976, A7 -> A6 1,099. A8 -> A6 2,389, A8 -> A2 1,519, A8 -> A3 1,192, A8 -> A10 1,328.
- **L3, choreography.** A9 -> A8 16,147, A9 -> A7 10,873, A9 -> A10 10,160, A9 -> A6 3,936, A10 -> A9 7,064, A10 -> A2 5,918. A9
  and A10 are a cycle by inheritance: cCustomChoreoQueue is a cChoreoQueue, cEventHandler is the base of the custom
  handlers. Base first.
- **L4, the chain.** A12 -> A11 21,722, A12 -> A10 9,164, A13 -> A12 6,360, A13 -> A9 5,282, A13 -> A4 1,956. Back edges
  A11 -> A13 3,045 and A11 -> A12 2,227 are virtual slots.
- **A14** stands off to one side.

**Channel types and cChannelData as real classes (lane 261211d).** nGZSceneDBAnim::cChannelTypeF1..F4, XYZ and Q
(src/sg/cChannelType.{h,cpp}) and cChannelData (src/sg/cChannelData.{h,cpp}) are virtual-inheritance C++ classes with
their own tables (vt_pairs registered; slotaudit 0 unaccounted; strict shape 0). Facts: the six singleton cells
(0x10f5b60/64/68/6c, 0x10f5b74, 0x10f5b88) hold their type counted (Instance AddRefs what it stores, an atexit thunk
releases it), and the type record's name (a heap cRZString) is released on unwind too, in Write and Read; the
cChannelData pool 0x10632a8 never returns null (its growth may throw), so operator new is not noexcept. SetStrategy
0x9dc390 (folded with cAnimResourceConst's SetHeld) is ours for the channel types; cAnimResourceConst still calls the
image's. The cells and pool are TS2_OWNED_STATIC (standalone/owned_statics.cpp).

### cAnimationRecorder (A14; scouted by lane 261128b, detail in `animation/recorder.md`)

The live-mode toolbar's movie capture. cTSMainToolbar makes the cTSWinAnimationRecorder window; its DoMessage 0x775a3c
starts and stops the recording, StartRecording makes the recorder through the director (class 0x8ccef6a6) and calls its
Start (slot 3, 0x37b8d0: VideoCapture.ini, an AVI file and streams, the VfW codec, a cImageReadback). A frame callback
calls CaptureFrame (slot 5); Stop (slot 4) closes everything. nTSSG::cAnimationRecorder is 0x1b0 bytes on two faces
(cIAnimationRecorder 15 slots, cIGZMessageTarget2); its helper cluster 0x401f00-0x404150 is nTSSG::cImageReadback (the
GPU readback, 8.7 KB, no library code, no imports). Only the recorder's own bodies touch imports (AVIFIL32, MSVFW32);
they are tested with stand-ins planted in the image's import slots. Lanes, callees first: R1 cImageReadback (8.7 KB,
graphics fakes; lane 261128b), R2 the recorder without Start (about 4.7 KB plus the folded getters), R3 Start and the codec
setup (10.7 KB), R4 the window (5.9 KB).

Static cross-cluster call counts are misleading here: a few tiny folded stubs (0x2b6330 7 B, 0x326070 10 B, 0xae6870 43
B) carry most of them.

## 5. Shared test boundaries

**The fixture, `tests/animfx.h`, built once in three parts by the lanes that first need it:**
1. *Blobs* (AN-1). A builder of synthetic key images per version, with an independent image layout, plus a real-resource
   check: ANIM resources read at test time from `local/game`, never committed, SKIP without the copy. The pattern and the
   reader are in `tests/gmdc_decode_acceptance.cpp` and `tests/gmdc_package_fx.h` (`gmdcfx`: an independent DBPF, QFS and
   RCOL reader, also used by `tests/sg_render_object.cpp`).
2. *Targets* (AN-6). A target node fake with bone extensions (`tests/sgfx.h` node and extension fakes, real cExtension), a
   recording event handler, a timer fake. Extend sgfx rather than copy it (its header asks for that).
3. *The chain* (AN-10). Real chain instances, each side built by its own factory, the pilot pattern of
   `tests/sg_transform_pilot.h` and `tests/sg_transform_fx.h`; `tests/sg_tssg_wide.h` widened to 317 slots, with float returns
   and the vbtable at +4; the subobject thunks; a cITSObject owner fake.

Reuse as they are: `tests/ts_services_fixture.h` (director, allocator, framework cell), `free_recorder.h` and the three-sided
objects of `tests/anim_channels.cpp`, `tests/sg_anim_resource.cpp`, `tests/sg_anim_resource_const.cpp`.

**Where the method doesn't fit, flagged now:**
- **x87 against SSE2.** This is the campaign's main risk. The original computes in x87, ours in SSE2, and the game thread
  runs at 24-bit precision (`docs/lane/test/floats.md`, lines on `TS2_X87_PC` and `x87::Rounded`). Rotation and key blending
  accumulate intermediates, so a difference shows in the last bits and then spreads. Run both precisions, as
  `tests/compgeom_rigid.cpp` does, from the first keys lane. A8, A7 and 0xa0aba0 (loco cycle, 4,720 B) have the most.
- **Library maths.** 32 calls of `_libm_sse2_sqrt_precise`, 16 cos, 16 sin, 8 acos, 13 `_ftol3`. Ours must use the same
  forms, in double, or the last bits differ.
- **Virtual re-entry.** The queue calls handlers that call the queue. Test a level at a time with a fake on the far side,
  comparing the order of events as well as results.
- **Sim behaviour is emergent.** What a lane can check is one class's calls and state. The whole (a Sim walks the right
  way) is for the host trace suite; so A9 to A13 should expect a `trace-verified` share, and the status table decides
  which (`docs/verification.md`).
- **Slots shared with cPerson:** section 3.
- **Width.** Generic fakes at 316 slots: sgfx's `kNode` has 62.
- **Resource bytes** can't be committed, so `animfx` builds images itself, with a real-file check beside them.
- **The recorder** needs fake AVIFIL32 and MSVFW32 imports (AVIFileInit, AVIFileOpenA, AVIFileCreateStreamA, AVIStreamSetFormat,
  AVIStreamWrite, ICOpen, ICSendMessage, ICSeqCompressFrame and the rest) and cImageReadback. They are the only imports in
  the campaign. No threads, clock or file calls elsewhere.
- **The two big unrun bodies (settled by lane 261120a; pages in the A5 split, section 7).** 0xa12640 (cAnimResourceConst
  slot 62, 13,872 B) is BuildFromSource: it compiles a non-const cIAnimResource into the const image (header, events,
  targets, channels with quantised keys, IK) and fails with a too-many-frames message to its error sink. 0xa178a0
  (13,436 B, behind the thunk 0xa17890, persist slot 5) is Write: a **binary** writer of the image at version 7 through
  cIGZOStream slots 6/8/10/11/22/28. The field-name strings are labels passed to a helper (0xa17880) that ignores them;
  it is not a text dump. Neither ran: they serve tool paths (compile, save), so they get no in-game check.

**Verified maths ready to call:** RigidTransform3 (0x19cd80, 0x19c900, 0x19c080, 0x19c800), RotateByQuaternion 0x1a6c40,
math::Quaternion 0x1a7020, NotchQuaternion 0x7dccd0, cRay3, cLinear3T, cRZRandom.

## 6. Coverage and scenarios

Coverage only decides what also gets the in-game check; a lane doesn't skip code that never ran. 62% ran. What didn't, and
the scenario to reach it:

| code | B | ran | scenario |
|---|---:|---:|---|
| Pets: cActiveAnimLookAtDog, cIKStrategyLookAtDog | 15,282 | 385 | a pet on the lot |
| Cinematics: cAnimScene, cCinematicScene, cEventHandlerCinematics | 13,150 | 0 | a story or cinematic scene |
| Camera: cActiveAnimCamera, cChoreoRequestAnimFromCamera | 6,877 | about 1,084 | the same, or a camera-driven animation |
| Video capture: A14 | 29,365 | 17 | the capture feature; a recorder start and stop |
| Targets: cAnimTarget, cIKChain | 10,272 | 3,899 | carrying, handing objects |
| Path strategies: Linear, InPlace | 3,363 | 0 | not known; look when the class is taken |
| cSharedChannelCubicKeys (non-const) 10,466, UniformFrames 3,598, cChannelStrategy 3,354 | 17,418 | 551 | a non-const resource path; not known what reaches it |
| Key proxies 1-3 | 14,816 | 0 | an old-version resource, none known |
| 0xa12640, 0xa178a0 | 27,308 | 0 | none known, see section 5 |

A lane with a real reach question asks the coordinator for a coverage run; these are its candidates, with pets and a
cinematic worth most.

### What the manual traces show (2026-11-22)

Lane 261122j read the DynamoRIO traces of two manual sessions of our build (neighbourhood and Create-a-Sim; a lived-in
lot with live, build and buy modes) and two scripted runs with `tools/drfacts.py` (docs/coverage.md, "Indirect calls of
the original's own code"; rerun as in docs/subsystems/scenegraph.md's section of the same name, `--subsystem
animation`). Facts only, over functions nobody owns:

- 3,307 indirect call sites in unowned animation functions (db/subsystems.jsonl), 2,127 vtable-slot calls: 1,704 with a
  certain receiver, 293 reaching only our own classes (vtables in ts2host.exe), 24 through a body folded across
  unrelated classes, 63 with no single common base, 43 with a target no vftable holds at that slot. 300 functions with
  3,050 indirect call edges.
- Receivers by calls (class, sites, calls): cTSObject 93, 386k (slots 0, 2, 9, 12, 13 GetAttribute, 19 GetArgument, 33,
  36 GetCategory, 39, 42 GetDefinitionKey, 43, 47, 61, 63, 66, 69, 71, 78, 92, 98 ObjectKind, 169...);
  nGZSceneDBAnim::cIChoreoQueue 80, 267k; cIActiveAnim 16, 224k (4 SetOwnerList, 10 UpdateFromRequest, 12 Owner, 17);
  cIChoreoHandler 59, 212k; cIChoreoRequest 97, 201k; nTSSG::cIObject 136, 181k; cIActiveAnimIK 72, 144k (3 SetHold, 4,
  5 / 6 ChannelAt...); cSharedChannelCubicKeysConstProxy4 1, 76k (15); cIChannelType 1, 76k (4); cIChoreoRequestLoco 62,
  67k; nTSSG::cIPerson 45, 48k; nGZSceneGraph::cISGResource 31, 44k; cIAnimResourceConst 17, 42k (22, 29-32, 60, 61);
  cIIKChain 38, 32k; cIChoreoRequestAnim 21, 32k; cIChannelFunctionHair 11, 17k; cITSPerson 22, 17k; nTSSG::cIAnimatable
  44, 15k; cIActiveAnimLookAt 24, 12k; cIChoreoRequestLookAt 38, 11k; nTSSG::cIAnimRequest 107, 9k; cIAnimResource 33,
  9k; cRZIStream / cRZOStream 102 / 115 sites (the resource loaders and savers).
- Hottest unowned sites (site, caller, slot, receiver, calls): 0x9ee60f and 0x9ee687 in 0x9ee500, slots 5 and 6, our
  classes only, 400k each (0x9ee500 is the hottest caller: 7 callees, 1.35M calls); 0x9d4640 / 0x9d465c in 0x9d45a0,
  slot 1 AddRef (nGZEvent::cIAbstractBehaviorType) / slot 2 (no single common base), 178k each; 0x9d2bd4 in 0x9d2a00,
  slot 2, no single common base, 150k; 0x261b65 in 0x261af0 slot 12 and 0x26a6e9 in 0x26a550 slot 7, our classes only,
  103k each; 0x26a6bd in 0x26a550, slot 98 cTSObject::ObjectKind, 103k; 0x26a585 and 0x26a5e4 in 0x26a550, slot 13
  cTSObject::GetAttribute, 103k and 92k; 0x9d21d7 in 0x9d2170, slot 24 cIChoreoQueue, 103k; 0x25dac1 in 0x25dab0, slot
  108 nTSSG::cIObject, 91k; 0x9d6861 in 0x9d6850, slot 47 cIChoreoRequest, 82k; 0xa29985 / 0xa2998c in
  shared_vf_a29980, slot 15 cSharedChannelCubicKeysConstProxy4 / slot 4 cIChannelType, 76k each.
- Hottest unowned callers: 0x9ee500 (7 callees, 1.35M calls), 0x26a550 (12, 493k), 0x9d45a0 (13, 372k), 0x26a350 (7,
  326k), cActiveAnimEvent::vf9 0xa09540 (37, 294k), 0xa33650 (22, 280k), 0x9d2a00 (25, 248k), 0x9d2170 (19, 230k),
  shared_vf_a29980 (6, 227k), cIKStrategy7DOF::vf24_0 0x9e9ca2 (18, 205k).
- Slots seen on a certain receiver with no name yet (scout queue; 325 class/slot pairs): cIChoreoQueue 32 slots (3-78,
  201k calls), cIChoreoRequest 25 (3-63, 184k), cIChoreoHandler 10 (3-15, 181k), nTSSG::cIObject 27 (24-120, 168k),
  cSharedChannelCubicKeysConstProxy4 15, cIChannelType 4, cIChoreoRequestLoco 19 (3-38), cTSObject 14 (9-240),
  cIAnimResourceConst 22, 29-32, 60, 61; cIIKChain 18 (7-47), nTSSG::cIPerson 9, cITSPerson 8, 10, 11, 21, 121, 132,
  133; cIAnimResource 12 (17-61), nTSSG::cIAnimRequest 27 (3-58).
- Classes (by their vftable entries' subsystem): 103, 101 with some entry reached. By own entries (bodies no other
  vftable holds) none of which is ours: 32 classes, 16 reached (cActiveAnimIK 23 of 29 own entries, cActiveAnimLookAt
  8/8, cAnimManager 15/42, cChoreoHandlerAnim / Event / IK 3/3, 3/3, 6/6, cChoreoHandlerLoco 17/23, cChoreoRequestAnim
  3/3, cChoreoRequestLoco 46/82, cChoreoRequestLookAt 41/82, cCustomEventHandler 1/3, cCustomEventHandler2 3/3,
  cIKStrategy7DOF 4/7, cIKStrategyLookAt 3/6, nTSSG::cObject 77/153, cSharedChannelFunction 4/24) and 16 not:
  cActiveAnimLookAtDog, cIKStrategyLookAtDog (no pet), cEventHandlerCinematics (no cinematic), cChoreoRequestAnimFromCamera,
  cAnimationRecorder, cAnimEventCB, cEventHandlerReach, the bases cChoreoHandler, cChoreoRequest, cEventHandler,
  cChannelFunction, and the cIObjectV copies of the node templates (cAbstractBehaviorTypeT, cBoundedNodeT,
  cCompositionTreeNodeT, cObjectGraphNodeT, cTransformNodeT). The section 6 table's gaps stand: the sessions had no pet,
  cinematic or camera-driven animation.
- Recorded: nothing in Ghidra (no db/ home for receivers; the 400 call-site signatures drfacts writes for these sites
  leave the pseudo-code unchanged in `annotate --dry-run`, checked at 0x26a585). They stay in the tool's output.

## 7. Next lanes

Moved to `docs/subsystems/animation/next-lanes.md` (2026-11-24): lane XN's row table (AN-1 to AN-15), the A1-A7 splits (scout tables, fixtures, big bodies) and the receivers scout. The "Lane plan" below sets the order now; read a row's split there when you take it.

## Left

Not checked:
- Guessed rows one by one; the 0x7dd000-0x7f3000 module.
- 0xa12640 and 0xa178a0: phase maps only (A5 split); the source slots of 0xa12640 are not named one by one.
- The bit-field rewrite's meaning (which versions ship is answered in section 3).
- Whether `shared_vf_*` bodies in the chain are referenced only by the family: a lane step, per body.
- Dead-code proofs: none claimed. Code that never ran is listed as not reached.

## Lane plan (2026-11-22 scout)

Scout lane 261122n. It replaces the order of rows AN-6c to AN-15 in section 7 for planning, and keeps their facts.
The lane briefs are in `notes/scout/261122n/`. Counts come from `db/` on 2026-11-22. They are the bytes not yet
`verified`, `replaced` or `trace-verified`, with each function owned by its name prefix, else by its ctor/vtable
basis, else by its nearest named caller.

Not done in total: about 347 KB. Wave 1 and wave 2 below plan about 125 KB.

The conversions to real C++ inheritance that are pending or unassigned (`notes/feedback/261122k.md`) overlap
AN-DATA and AN-IK:
- Lane 261122l: the shared channels.
- Lane 261122m: cAnimResource(Const) and the cChannelUberOutlet family.
- Families 4-14: unassigned.

| Cluster | Classes | KB | Wave | Lanes | Depends on | Runs in play |
|---|---|---|---|---|---|---|
| AN-LOCO-UPD | cActiveAnimLoco Update (0x9fab70; body chunk 0x9fab64, 10,055 B). Lane 261123l: 0x1a7910 and Update 0x9fab70 (10,043 B body) verified (`animation/next-lanes.md`, "Big bodies"); TurnToward 0x9fa6d0, BlendFromSource 0x9fa0e0 and PlanFromRequest 0x9fdaa0 still forwarded | 10 | 1 | 1 | none (locofx exists) | yes |
| AN-LOCO-REST | cActiveAnimLoco 0x9fdaa0, vf16 0x9fa0e0, vf15 0x9fa6d0; 0x1a7910; cActiveAnimEvent slot 9 0xa09540 | 9.5-10 | 1 | 1 | none | yes, except the event vtable |
| AN-IK | cActiveAnimIK, cIKChain and cIKTarget leftovers. Lane 261123n did the class; **lane 261123s verified the three primary slots it forwarded:** UpdateWithOwner 0xa00b60 (1,931 B), SetupChain 0xa002c0 (2,199 B), UpdateWithoutOwner 0xa012f0 (1,218 B), 5,348 B, all hooked at their RVAs (tests anim_active_ik_owner/_setup/_update). SetupChain's targets are channel outlets: it builds a cChannelUberOutlet (Q or XYZ) per IK target and wires it to the target's channel found through cIAnimTarget slot 16 (FindChannel). cActiveAnimIK has no OriginalFunction forwards left. The stored targets are called by name as cIChannelUberOutletXYZ (position, pole) and cIChannelUberOutletQ (orientation); still RawSlot: the channel's +8 object (16/17), the owner list (5, 10), the skeleton extension (18, 52), the rig (6, 8), owner slots 34/46, whose classes are not established | 9.5 | 1 | 1 | IK family conversion (decision) | yes |
| AN-IKSTRAT | cIKStrategy7DOF, cIKStrategyLookAt. **Done (lane 261123f):** 27 entries verified, 7,904 B (7DOF 4,786, LookAt 3,118), group AnimIKStrategy; shared fixture tests/anim_ik_strategy_fx.h for AN-IK; LookAt ClassId 0x9eb4d0 folded with cActiveAnimLookAt::vf23 (no entry). **cIKStrategyLookAtDog done (lane 261128a):** 12 entries verified, 2,998 B, same group and fixture; tests/anim_ik_strategy_lookat_dog.cpp; its ClassId 0x9ec1b0 folded with cActiveAnimLookAtDog::vf23, its SetupJoints the shared LookAt body | 7.6 | 1 | 1 | none | yes |
| AN-LOOKAT | cActiveAnimLookAt: A = vf284_0 0xa021a3; B = the rest including the ctor. **Lane 261123v did B:** a class deriving from cActiveAnimIK (src/sg/cActiveAnimLookAt.h, slotaudit 0 unaccounted), group cActiveAnimLookAt, 50 entries verified, about 4.2 KB (22 hooked bodies, the image's 28 vtordisp thunks verified through our tables); fixture tests/anim_active_lookat_fx.h, set-up tests tests/anim_active_lookat_setup.cpp. **Lane 261124b did most of A:** SetState 0xa05e00 (722 B), UpdateWithOwner 0xa05480 (1,489 B) and Advance's non-virtual helpers FindChainIK 0xa04bc0 (245 B), UpdateRequests 0xa04a10 (119 B) and LatestRequest 0xa04cc0 (248 B) verified, 2,823 B (tests in anim_active_lookat.cpp, _owner.cpp, _requests.cpp). Found: the look-at list (+0x8c, "AddIK/IKAt/IKCount/mIKs") holds look-at requests (cIChoreoRequestLookAt), not IK animations; renamed by lane 261124d (AddRequest / RemoveRequestAt / RequestAt / RequestCount, mRequests). **Lane 261124d did the rest of A:** Advance 0xa021b0 (10,305 B, behind its vtordisp thunk 0xa021a3, which is verified through our table) is cActiveAnimLookAt::Advance in src/sg/cActiveAnimLookAtAdvance.cpp, hooked (0xa021b0 added to db/missed-functions.jsonl), verified by tests/anim_active_lookat_advance.cpp: 40,000 seeds, 45 counted paths (the request handling, the head frame, the body turn, all six non-idle state cases and their branches, the weight fade, the limits, the debug channels and boxes), 32 chosen mutants killed (listed in the status note). The idle state case is unreachable (the original loops forever there; ORIGINAL-BUG in the source). The turn compares and the too-close compare keep the original's NaN behaviour. AN-LOOKAT is done; the dog class (cActiveAnimLookAtDog) stays separate | 17.9 | 1 | 2 | none (B writes the fixture) | yes |
| AN-CHOREO-BASE | cChoreoQueue + cChoreoRequest; cChoreoHandlerLoco/IK/Anim. **Lane 261124n did CH-2:** the handler base cChoreoHandler and cChoreoHandlerAnim, cChoreoHandlerLoco, cChoreoHandlerIK as real C++ classes (src/sg/cChoreoHandler*.h; virtual cIGZUnknown/cIChoreoHandler bases, each class's own face; slotaudit 0 unaccounted), 44 entries verified, 6,972 B, groups cChoreoHandler{,Anim,Loco,IK}; fixture tests/anim_choreo_fx.h (namespace chofx), tests anim_choreo_handler{,_anim,_loco,_ik}.cpp with a Slots test per class. Layout facts: a base body's `this` is the base layout's unknown (+0x30) or face (+0x38) for every class (the image's thunks subtract the vtordisp first); Loco's own entries move its virtual bases 0x10 on, so its own QI and Handle take +0x40/+0x48. The framework's skeletal, camera and attribute products are handed out at their vbptr place (+4), the IK, loco and look-at ones vt-first. The shared bodies (SetOwner 0xa232a0, At 0xa23de0, Owner 0x2629a0, Tick 0x2b6360, Count 0x2bbcb0, SetTick 0x1eeb80 and the folded Kind constants) stay unhooked. **Lane 261124s did the request base:** cChoreoRequest as a real class (src/sg/cChoreoRequest.{h,cpp}, bases cIGZUnknown, an unknown face at +0xcc and cIChoreoRequest at +0xd4, size 0xdc; slotaudit 0 unaccounted), 37 bodies verified and hooked at their RVAs, group cChoreoRequest, tests tests/anim_choreo_request.cpp (38 tests with a Slots test through both tables); the 4-byte getters and the shared bodies stay unhooked. The interface cIChoreoRequest is declared (64 slots named) and cActiveAnimEvent and cActiveAnimLookAtAdvance call it by name; cActiveAnimIKUpdate, cActiveAnimLoco, cActiveAnimLookAt and the three handlers still use RawSlot on it. cChoreoQueue and CH-3 (cChoreoRequestAnim, FromCamera, LookAt) are left. **Lane 261124s's second pass:** the six RawSlot users now call src/sg/cIChoreoRequest.h by name (one declaration in use); CH-3 partly: cChoreoRequestAnim (16 bodies, 5,409 B, group cChoreoRequestAnim) and nTSSG::cChoreoRequestAnimFromCamera (5 bodies, 819 B plus the QI body 0x2bc440 hooked with a hand CRC, group cChoreoRequestAnimFromCamera) verified as real subclasses, tests tests/anim_choreo_request_anim.cpp (Slots tests through both tables, slotaudit 0 unaccounted). cChoreoRequestLookAt is left. **Lane 261124v did CH-1:** nGZSceneDBAnim::cChoreoQueue as a real class (src/sg/cChoreoQueue.{h,cpp}: nGZSceneGraph::cExtension plus virtual cIChoreoQueue, the face at +0x14c, size 0x154; the interface src/sg/cIChoreoQueue.h, 85 slots named; slotaudit 0 unaccounted), 72 bodies hooked and verified (10,139 B) plus 84 image thunks (786 B), group cChoreoQueue, test tests/anim_choreo_queue.cpp (SG_ChoreoQueue_Slots through both sides' tables; 23 mutants, 22 killed, 1 equivalent). The IK target map's values are counted {cITransformNode, cIBoneDataExtension (released through its vbptr), word}, freed by 0x9d1440. Left the game's (mapped, our slots forward): SetMorphWeight 0x9d4de0, RebaseRequests 0x9d56c0 and ReadIKTargetMorphAttributes 0x9d3260 (4,850 B, the queue's data side); callers still using RawSlot on the queue: cShadowManager, cActiveAnimLookAtAdvance, cActiveAnimLoco, cActiveAnimEvent, SGUtilitiesIK. **Lane 261125c finished CH-1:** the three written as members, hooked and verified (SetMorphWeight 0x9d4de0, PlaceSkeletonAt 0x9d56c0 (was RebaseRequests), CollectIKTargets 0x9d3260 (was ReadIKTargetMorphAttributes); 4,850 B plus their vtordisp thunks 0x9d4dcd, 0x9d56b4, 0x9d3253), the test driving them through the setters (40 generated mutants, 29 killed, the rest equivalent or out-of-bounds reads); the callers above plus cActiveAnimLookAt and cActiveAnimIKUpdate now call cIChoreoQueue by name (a request's Node() and a handler's Owner() are the queue). Left: SGUtilitiesIK's kRigBaseSettings slot-28 and skip-flag (slot 66) finders, whose receiver may be the queue but is not settled, (cActiveAnimSkeletal::Update now calls cIChoreoRequest, cIChoreoRequestAnim, cIChoreoQueue and cIExtension::GetOwner by name and holds its data members as `fx::CountedRef<cIChannelData>`: lane 261210f, which also made cPath, cAnimTarget and cAnimTargetConstProxy real classes and brought cActiveAnim/cActiveAnimSkeletal to strict shape 0) | 16.2 | 2 | 2 | the wave-1 active anims | yes |
| AN-SCENEDB | cSceneDBAnimSystem; cAnimManager + cAnimRequest. **Lane 261124m did cSceneDBAnimSystem (SDB-1):** 46 entries verified, 8,498 B, group cSceneDBAnimSystem (src/sg/cSceneDBAnimSystem.{h,cpp}, bases cISceneDBAnimSystem, rz::cRZSystemService +4, cRZUnknownMT +8; slotaudit 0 unaccounted). Create 0x9dae50 hooked; 9 slot adapters byte-matched (188 B); the rest in effect through callers (trap Hooks.cSceneDBAnimSystem_Create=1); 4 compiler thunks (slot 25 and three adjustors) through our tables. Tests sg_scenedb_anim_system (behaviour, Slots, Adapters). Left: 0x9daeb0 (6 B, returns the class id 0x5afeed72; called by the cDllCOMDirector constructor), not in the row. **Lane 261124q did SDB-2:** cAnimManager (51 entries, about 3.6 KB, factory 0xa25970 hooked, the rest through callers; SG_AnimManager_Slots), nTSSG::cAnimRequest as a real class (46 entries, about 3.4 KB, Create hooked; cAnimRequest.size.cpp replaced by src/sg/cAnimRequest.cpp) and the rest of cAnimResource (57 more entries, about 3.5 KB: 18 face bodies in src/sg/cAnimResourceSlots.cpp / Life.cpp, 39 vtordisp thunks through our tables, in effect through the hooked constructor and destructor; trap Hooks.FUN_a0a0ee00=1&Hooks.FUN_a0a0efd0=1). cAnimResource left: slot 61 (shared_vf_a04b37), three 4-byte leaf bodies (Rate, RecordFloat34, HeaderFlagBit1: no entry), the face slot 35 thunk 0xa0f4c6 and the virtual base slot 2 thunk 0xa0fb27 (no test through our table yet) | 14.5 | 2 (or 1 if a slot is free) | 2 | 261122m if cAnimResource is touched | yes |
| AN-CHOREO-REQ | cChoreoRequestLoco; cChoreoRequestAnim + FromCamera + LookAt (Anim and FromCamera: lane 261124s, above). **Lane 261125a did CH-3 LookAt and CH-4 Loco:** cChoreoRequestLookAt (on cChoreoRequestAnim plus virtual cIChoreoRequestLookAt, iid 0x0a6f2e8d, 18 slots; 0x154 B) 16 bodies verified and hooked, 2,158 B, group cChoreoRequestLookAt, tests tests/anim_choreo_request_lookat{,_fx}.{cpp,h}; cChoreoRequestLoco (on cChoreoRequest plus virtual cIChoreoRequestLoco, iid 0xdc1d0085, 39 slots; 0x18c B) 29 bodies verified and hooked, 8,759 B, group cChoreoRequestLoco, tests tests/anim_choreo_request_loco{,_fx}.{cpp,h}; both slotaudit 0 unaccounted, every face slot a vtordisp thunk reached through our tables by a Slots test; the folded getters and setters (25 Loco slots, Kind) stay unhooked. Found: SetSpeed keeps -0 (the image negates only below 0; MSVC folds the obvious ternary into a fabs, so the source uses an if). **Lane 261126h did Anim's factory 0x9d83c0** (class 0xc9de69b6, 119 B, hooked, ChoreoRequestAnim_Create); the row is done: the only bodies left in the request tables are the base's folded or under-5-byte getters and setters (shared, unhooked by design) | 21.5 | 2 | 2-3 | AN-CHOREO-BASE lane 1 | yes |
| AN-DATA | cPathStrategyCubic, cLocoSet, cPath, channel and blend functions, cEventChannel (plus whatever l and m leave). **Lane 261124t did the reconciled leftovers (notes/scout/261122n/an-data.md):** nTSSG::cChannelFunction and cSharedChannelFunction as real classes (20 entries); cChannelUberOutletAttribute Bind 0x9ee500 and SetOwner 0x9ee9a0 (22/22 mutants); the unhooked thunk and folded records 0xa0f4c6, 0xa0fb27 (cAnimResource, AnimResource_Slots now calls face slot 35 and the virtual base's Release), 0xa0d2bd (cLocoSet face slot 10), the family AddRef/Release 0x9d8e10/0x9d8ee0. Still open as bookkeeping: SetLink/SetOwner 0x9d8f10 (17 open cTSProduct* references: folded across unrelated classes), cPath's AddRef/Release 0x9f57f0/0x9f61b0 (the image's cPath table 0xe6485c is still referenced), 0x9d97d0 (cTSProduct* thunks), the small cLocoSet/cBlendFunction2/Cubic/UniformFrames stubs (0x2b6b80, 0x9d3e10, 0x9d3fc0, 0xa1f5e0, 0x2f4740, 0xa1f5ca, 0xa0be64; most under 5 B or shared_vf), 0xa0c890 (528 B, callers verified) and cEventChannel (lane 261124j). CH-1 cChoreoQueue was done by lane 261124v (row AN-CHOREO-BASE) | 11-15 | 2 | 2 | 261122l and 261122m merged | partly |

Wave 1 has 6 lanes at once (AN-LOOKAT is two). If AN-SCENEDB moves up, that makes 8. Wave 2 has 6-9 lanes.
Total planned: about 120-125 KB.

### Lane plan (2026-11-26 scout)
Scout 261126u re-measured what is left and re-clustered it: `notes/scout/261126u/README.md` (measure, cluster table,
launch order) and one brief per cluster there. What is left is mostly cAnimatable (about 66 KB) and cLocomotable
(about 41 KB). Next: AN-A33, AN-A30, AN-A34, AN-AFACE, AN-LOCO-3, AN-LOCO-4 in parallel; then AN-A29, AN-AREST-1/2
and AN-LOCO-1 (AREST waits for the cObject class lane); then AN-AREST-3, AN-LOCO-2, AN-LOCO-5 and the two class
lanes. Re-measure 261126x (`notes/scout/261126x/README.md`): the AN clusters are all live as drawn (animation undone:
171 KB live, 40 KB dead), except AN-SDB-LEFT (1.3 KB live of 22 KB). The 2026-11-22 rows above:
- AN-LOCO-UPD: done.
- AN-LOCO-REST: done but cActiveAnimLoco vf268_1 0x9fd2ab and vf248_0 0x9fd8ef (151 B), moved to AN-SDB-LEFT.
- AN-IK: done.
- AN-IKSTRAT: done, cIKStrategyLookAtDog too (lane 261128a; never reached in our runs: it needs a pet).
- AN-LOOKAT: done.
- AN-CHOREO-BASE: done.
- AN-SCENEDB: done.
- AN-CHOREO-REQ: done.
- AN-DATA: partly done; cPathStrategyCubic and the small leftovers superseded by AN-SDB-LEFT (candidate).
- "Later" cAnimatable, cLocomotable, cPerson items: superseded by AN-A*, AN-AFACE, AN-AREST-* and AN-LOCO-*.

**Lane 261126y did AN-AFACE in part** (6 of 9 bodies, 3,795 B, status group `cAnimatableFaces`): ObjectRemoved
0x272210 (aggregate slot 7), BestRequest 0x26d630 and HasPendingRequestForBetty 0x2718e0 (cIAnimatable 20, 21),
ResetOptions 0x270ca0, LoadModel 0x26dca0 and ResetRootTransform 0x274250 (cIObject 77, 78, 85), in
`src/sg/cAnimatableFaces.{h,cpp}`. They are bodies over `cAnimatableMembers` (cObjectMembers, then +0x178 the anim
system) with static adapters `cAnimatableAdapters` (the name slotaudit pairs with the class); each is hooked once at its
body, and the vtordisp thunks of cAnimatable, cLocomotable and cPerson are not hook points (the tests drive every
thunk). The shared fixture is `tests/sg_animatable_fx.h` (a cAnimatable-shaped object with every face, the request list,
requests, choreography requests and queue as recording fakes; reused by AN-A33/A30/A34/A29); tests in
`tests/sg_animatable_faces.cpp`, narrowings in its header.

**Lane 261205d** hooked cPerson's thunks after all, because cPerson's tables are still the game's: the four vtordisp
thunks onto bodies we have (0x28df5c QueryInterface, 0x28d14c Count, 0x28ac7b RequestAt, 0x28cace GetWorldTransform)
are hooked to `cPersonThunkAdapters` forwarders (`src/sg/cPerson.h`). cPerson's own QueryInterface 0x28df70 is
hooked too (the component iid 0x1a34f3f4 and the class id; other iids go to cLocomotable's). Tests are in
`tests/sg_person.cpp`, status group `cPerson`. cAnimatable's own thunks stay unhooked: 0x270bd8 (cIObject 54) and
0x2740b5 (cIObject 0) are verified through our table by SG_AnimatableClass_Slots. So are the choreography requests'
Cancel / IsDone / Animation thunks (0x2bc3dc, 0x2bc392, 0x2bc0e2; LookAt 0xa22dc8, 0xa22c8f), now in those classes'
Slots tests.

**Lane 261126ag did three more** (verified, same status group): MakeRequest 0x26bfc0 (cIAnimatable 0,
`src/sg/AnimatableMakeRequest.cpp`, test `tests/sg_animatable_make_request.cpp`), ClearRequests 0x271c00 (primary 37, in
`cAnimatableFaces.cpp`, same test file) and RestoreRequest 0x273830 (cIAnimatable 10,
`src/sg/AnimatableRestoreRequest.cpp`, test `tests/sg_animatable_restore_request.cpp`). These tests build their fakes from
`tests/sg_tssg_wide.h` and do not use `sg_animatable_fx.h`; slot 0's 26 words are logged by a hand-made fake
(`MakeGen`). RestoreRequest also named cIAnimatable 12 AnimationKeyFor 0x2751f0 (ret 8), 13 PreloadAnimation 0x26ded0
(ret 4) and primary 23 ParseAnimSpec 0x26e2a0 (ret 8); none of them is written yet. **Left: UpdateRequests 0x272680**
(aggregate slot 14, 2,277 B; mapped and annotated). It runs in four phases:
1. The animated queue is advanced by the clock.
2. A speed factor comes from the sim's setting (person slot 13(0x55), a percent `v`; with s = v/100 it is 1+s when
   s > 0, else 1/(1-s)).
3. The requests are walked from the back. Each one is retimed (RetimeControllerBlends), or, for kind 7, gets the
   channel owner's blend times and the controller's timing copied into person data 0x29-0x2c. A request marked
   0x7fffff00 (the mark BestRequest puts first) takes its controller's event timing into object +0x144/+0x148/+0x14c. A finished request is reset and
   removed (cIAnimatable 3).
4. A final call (Nop4) with the argument.

It needs the person faces (slot 13 and the data words) and the controller blend helpers in a fixture, so it fits a lane
that does cPerson's animation side.

**Lane 261126af did AN-A34** (verified, 10,821 B, status group `AnimatableReach`): cAnimatable primary slot 34,
0x27aae0, named Reach (thiscall: the tree stack element, the operand bytes; returns 0 running, 1 ended, 2 failed), in
`src/sg/AnimatableReach.{h,cpp}` with one helper per phase (`ReachStart`: find the target and container slot, choose the
names, the reset pose, the approach entry from own slot 35, build the 4 or 5 stage animations with their fades and hold,
queue the track and report it; `CheckKeptTrack` for a run already going). Hooked once at its body; the cAnimatable,
cLocomotable and cPerson vtables all hold it. The track is a `cIAnimRequest` (src/sg/cIAnimRequest.h) and the report
goes to the track list's slot 1 (30 arguments, ending -1 and the stack element's slots 14, 9 and 5). Test
`tests/sg_animatable_reach.cpp` (wide fakes, not sg_animatable_fx.h); its narrowings are listed in its header. The
counter at 0x10cca48 (low byte into bits 21..28 of the request id) is recorded as g_ReachRequestCounter (tentative).

**Lane 261127b did AN-LOCO-4 in part** (9 of 11 bodies, 4,332 B verified, status group `LocomotableFollow`):
cLocomotable primary slots 45 Advance 0x282730, 46 IsWalking 0x285c20, 47 IsFollowing 0x285c90, 50 EndPose 0x284590,
51 TurnNotches 0x2813a0, 53 StopWalk 0x285a60, 54 SaveWalk 0x2814e0, 68 FollowAnimationTick 0x2811a0 and 69
MakeStepEvents 0x281870, in `src/sg/LocomotableFollow.{h,cpp}` as statics of `cLocomotableFollowBodies` over
`cLocomotableMembers` (the walk record `LocoWalkState`, 0xd4 B, live at +0x1a4, saved at +0x278; the saved kind at
+0x34c). Each is hooked at its body (the cLocomotable and cPerson primary tables only). Fixture
`tests/sg_locomotable_follow_fx.h` (namespace `locofx`: the block with both records drawn, own tables for the request,
queue, handler, entries, steps, events, keys and the state service); tests `tests/sg_locomotable_follow.cpp`,
narrowings in its header. Advance's third argument is a caller tag string ("FollowOneStep"), unused. Left: slot 44
FollowOneStep 0x2839f0 (2,873 B, ret 0xc; the walk's per-step state machine over the kinds 1, 2, 3 and 6, calling slots
45, 48, 52, 54, 55 and the owner person's face at cIObject +0x1e0, with "FollowOneStep"/"- Done"/"- Blocked" tags) and
slot 49 EndStep 0x285d60 (1,981 B, ret 0xc, name tentative: phases are (1) not walking: only the IK targets out; (2)
the node tag as the request name, a kind 6/7 flag; (3) the request's end tick, capped by the state clock; (4) for the
live record with a following request, a facing fix-up through slots 38/39/48 and the person face, with a
"KillLocomotion" lock when slot 48 refuses; (5) the 30-argument "follow path" MakeRequest on the cIAnimatable face; (6)
the IK targets out, the record's references dropped, the request ended or stopped and bound through slot 20, the
record's sentinels reset). Both need the person face's slots (0x90, 0x134, 0x1e0, 0x2a8, 0x35c, 0x360) and the
request's 0x5c/0x68/0x6c/0x90/0xe0/0xf0/0xf8 named first; one lane for the two.

**Lane 261127e finished AN-LOCO-4's large bodies** (7,258 B verified, status group `LocomotableFollow`, same files):
slot 52 MakeWalkRequest 0x281aa0 (2,404 B), slot 49 EndStep 0x285d60 (1,981 B) and slot 44 FollowOneStep 0x2839f0
(2,873 B), each hooked at its body (single-family audit: the cLocomotable and cPerson primary tables only, and for
FollowOneStep also the direct call from the cILocomotable face slot 14 body 0x287300, itself reached only through the
two classes' adjustor thunks). FollowOneStep's phases: the kind step (1 makes the request via slot 52 and follows it,
2 and 6 wait for the request to finish (3, 7), 3 sets up the next segment through slot 58/59/60 or ends (4)); with a
request the queue's loco handler updated and the request's values kept; for the live walk once its request started
the placement checked through slot 48 (refused: Advance command 1, answer 0) and, once synced, the animation window
set on the cIAnimatable face (slots 4/5/6) and the replan from the path's end (slots 48, 54, 55, 58-60, 66; short
leads 25/5 ticks when mValueC4 is at most 0.25, else 70/100); kind 4 or 7 ends the step through Advance with the stop
mode ("- Done", 1, or "- Blocked", 0). Tests in `tests/sg_locomotable_walkreq.cpp` on the fixture namespaces
`walkfx`, `endfx` and `stepfx`; test limits and narrowings in the tests and the status notes. AN-LOCO-4 is done.

**Lane 261127j did cLocomotable's next layer** (18 bodies, 5,142 B verified, status group `LocomotableSegments`;
`src/sg/LocomotableSegments.{h,cpp}`, tests `tests/sg_locomotable_segments.cpp` on fixture namespace `segfx`, widening
`stepfx`). Primary slots 48 CanPlace 0x2869a0 (ValidatePosition at the floor below, mode 4 for a person; not placed:
the snap state's error-report tree is walked for the first blocked-by-object report, whose object id goes to the walk's
+0xd0 half and through TellBlocker 0x287b10 to the animated scene node), 55 FinishWalk 0x286e10, 58/59/60
TakeSegmentFrom08/14/18 (0x280c30, 0x27f600, 0x27f4d0); cILocomotable face slots 1-10 and 19 (forwards to the primary
slots on the walk or saved record, PathPointAt 0x284f80, PositionAt 0x285430/0x2855c0, WalkPhase 0x284ef0) and face
slot 3 CheckCollisions 0x280db0 (looks ahead `kLookSteps` steps for the first person met; unordered distances count as
moving away, as the original's comiss does); cIObject slot 77 ResetOptions 0x285940. The snap state's constructor and
destructor (0x7f02f0, 0x7f04e0, simantics' snap code) are still the original's. The callers in
`src/sg/LocomotableFollow.cpp` now call these by name (`cILocomotable.h`, `cLocomotableOwnVirtuals`). Not done (left out
by the lane's brief): vf56 0x27ec20 and vf57 0x288120 (vf57 throws, which the harness cannot run).

**Lane 261127o: cLocomotable's walk styles and BeginFollow** (status group `LocomotableWalkStyle`,
`src/sg/LocomotableWalkStyle.{h,cpp}`). ParseWalkStyle 0x27dc00 (cdecl, 8 words: system, cILocoSet sink, spec, prefix,
gender, age, suffix, name list) splits a lowercased spec at "," into items `name(fallback)`, each name optionally
`name@scale` (scale read only when the prefix does not start with 'p'), and looks up `<prefix><name>-<angle>_anim` for
the 5 turn angles (0, 45, ... 180) of a turn/step name, `<prefix><gender><name>_anim` for an ordinary one, or
`<prefix><name>_anim` for poses and step-in-place, retrying with the age prefix; a resource of kind 0, or a time-based cycle (kind 100) whose
Time() is not above 0 (NaN included), counts as missing; the fallback in parentheses is tried when the name finds nothing. Primary slot 56
LoadWalkStyles 0x27ec20 (byte argument `allCategories`) fills one loco set per walk/run for the sim's own name parts
(0) or for each of the 12 fixed prefix categories, reading the style specs from string table 0x84 (instance
species*6 + k*3 + j + 1) and pushing the sets on the choreo queue's loco handler.
Verified and hooked (6,034 B): ParseWalkStyle, LoadWalkStyles (slot 56 of cLocomotable and cPerson only, one family),
RoutePointAt and RoutePointPosition; tests `tests/sg_locomotable_walk_style.cpp` (namespace `wsfx`, its own world for
ParseWalkStyle, the locofx world widened for LoadWalkStyles; limits in its header). Unestablished receivers: the
system's slot 26 (FindResource), the person's slot 10 (data 0xba = species), the route lists' slots 3 and 4. Not done:
BeginFollow 0x27f720 (below; Ghidra has its tentative name only, the phases have no home in db/).

Face slot 0 0x27f720 (behind thunk 0x27f711, `ret 0x4c`, 19 words; name BeginFollow from its Advance tag) starts a walk
along a route. Phases, `this` = the face (object+0x374), walk record = face-0x1d0:
1. If the live walk is walking (primary 46), Advance it (primary 45) with tag "BeginFollow".
2. QueryInterface the owner's person (cITSPerson, 0x5a69d3d5); none: return.
3. Point count n = route A's count (slot 3) plus, when p6 is set, p8-p7+1 points of route B.
4. Owner QI cIChoreoQueue, queue slot 59 the loco handler; pick entry `cnt-2` when p1 == 0 and there are two, else
   `cnt-1`, and make it the handler's loco set.
5. Gait weights: 20 floats at object+0x1f8 from person data 0x70-0x75 (percentages clamped to 0..1, the run share
   w = field 0x75 scaling the others by 1-w and added at index field 0x74); +0x1f4 = the set's WeightedTime (slot 12),
   and "standing" = !AnyMoving (slot 17), or 0 and true with no set.
6. Store p1-p4, p9-p19 into the walk record (positions, speeds, flags; heading p9 snapped to the nearest pi/4).
7. Make a new path (class 0x1c1d06ad) at walk+4 and its point object (0xbc27c513), level from owner slot 120 then 36.
8. n < 2: FollowAnimationTick(0), one point (owner position, slot 54, or point 0), path slots 0 and 6, return.
9. n >= 2: sum the leg lengths on one level up to 0.75 (short walk), decide turn-in-place against pi-wrapped angle
   thresholds (2.984513, 0.01, 0.25, 0.5), FollowAnimationTick, TurnNotches (primary 51), offset the start along the
   start rotation (min(len/3, 0.25)), subdivide every leg into 0.2-unit steps at surface height (0x7e4c00) with
   level-change markers (point short 3), offset the end the same way (atan2 heading, TurnNotches again), write the end
   headings when standing, queue the path at walk+8 (turn in place, trimmed) or walk+0x14/0x18, path slot 6, store the
   distance at walk+0xc4, MakeStepEvents (primary 69). Point helpers: RoutePointAt 0x2875c0 (route A below its count,
   else route B at base+index) and RoutePointPosition 0x287520 (fixed-16 x/y, level+1, ground and surface height).
Receivers: route A/B are path point lists (slots 3 count, 4 at); the system service 0x4a037ee3/0x49ff7d6f is used for
heights. Fixture needs: a person with a data table (slot 10), a choreo queue and loco handler with entries (segfx has
them), a path factory through GetDirectorFrameworkObject (classes 0x1c1d06ad, 0xbc27c513) recording slots 0, 2, 5, 6,
16, route lists, and the floor/height system; libm sin, cos, sqrt, atan2, floor.

**Lane 261127r: BeginFollow and ChangeWalkStyle** (verified and hooked, 6,980 B). BeginFollow 0x27f720 (status group
`LocomotableBeginFollow`, `src/sg/LocomotableBeginFollow.{h,cpp}`, test `tests/sg_locomotable_begin_follow.cpp`) is the
face slot 0 above. Primary slot 57 ChangeWalkStyle 0x288120 (group `LocomotableWalkStyleChange`,
`src/sg/LocomotableWalkStyleChange.{h,cpp}`, test `SG_LocomotableWalkStyle_ChangeWalkStyle` in
`tests/sg_locomotable_walk_style.cpp` on the LoadWalkStyles world) is the SimAntics walk-style primitive: operand word +4
is the mode (0 pop back to the walker's own two sets, 1 pop one pair, 2+ push style mode-2 from string table 0x84),
byte +6 the flags (1 mark the sets' words with bit 31, 2 the definition's slot 70 group, 4 the fixed group 0x7fd46cd0).
It throws SimAntics error codes as `short` (ThrowInfo 0xf52a40, as the primitive handlers): 0x17 no owner, 0x41 no
choreo queue, 0x5f no loco handler, 0x60 nothing to pop, 0x61 more than 20 entries. Throws from the original do unwind
in the harness (the test catches `short` on both sides); the earlier note that the harness cannot run vf57 was wrong.
Unestablished receivers: the app singleton's (cell 0x10cc288) slot 24 object and its slots 14, 18, 19; the stack
element's slot 20 and that object's slot 38; the owner's slot 61 and its slot 73; the definition's slots 18 and 70 and
their slot 11.

**The class conversion (lane 261127y; see "Lane 261127y: the cLocomotable class" below).** Before it, nTSSG::cLocomotable is still a members struct
(`cLocomotableMembers`, bodies classes); `tools/slotaudit.py nTSSG::cLocomotable` lists 17 unaccounted slots, which
are the conversion's work list, wider than the constructor/destructor set: primary 0 vf0 0x27dbc0 (deleting
destructor, over cAnimatable's 0x26be40), 3 0x286530 and 4 0x287820 (stream read/write over cAnimatable's
ReadFromStream/WriteToStream), face +12 slot 0 QueryInterface 0x2876e0 (its adjustor entries on faces +112, +116,
+120, +852, +860) and slot 4 0x288000 (GetTypeInfo); face +852 (cIObject-side, cAnimatable's +424) slots 6 0x2873b0
(over Detach), 7 0x287050 (over ObjectRemoved), 14 0x287300, 15 0x287460 (over RunPrimitive); face +860 (cAnimatable's
+432) slots 25 0x287f60 (over IsKindOf), 83 0x287cc0 (over UpdateLayerTags) and 88 0x27f3f0 (over ShiftTimes). Plus the
constructors 0x27d550 and 0x27d9a0 and the destructor 0x27dab0. cAnimatable's own constructor and destructor stay the
original's (through OriginalFunction) until cAnimatable is converted; sg/cObject* is not this lane's to edit.

**Lane 261126ae did AN-A29** (8,088 B verified): cAnimatable primary slots 29 and 31, StartNamedAnimation 0x276090
and StartKeyedAnimation 0x276ed0 (one template in `src/sg/AnimatableStartAnimation.cpp`, status group
`AnimatableStartAnimation`, using the playback lanes' `sg/AnimatablePlaybackCommon.h`), and the dump-name helpers
SetDumpNames 0x273350, DumpNameMatches 0x271ac0 and DumpTrackRecords 0x26fa70 (in `src/sg/AnimTrackRecords.cpp`, group
`AnimTrackRecords`). Tests: `tests/sg_animatable_start_animation.cpp` (wide fakes from `tests/sg_tssg_wide.h`; the
owner sim object's slot 239 lies past the 192-slot table, added with `Extend`) and `tests/sg_anim_dump_names.cpp`;
narrowings in the headers. Argument counts: the `sim` argument is a cTSTreeStackElem whose slots 5, 9 (GetTreeId) and 14
take none, and the track's slot 57 takes their three results (slot-14 word, tree id, slot-5 word); the node pointer
is cAnimatable's +0x1bc subobject (vftable 0xdb10c0), whose slot 29 (0x26fdd0, ret 0x10) takes four: the track's slot
34, the face's slot 40, the blend and 0. DumpSystemTracks 0x26ef60 (2,824 B) stays mapped, called through
`OriginalFunction` (the dump path that reaches it ends in throw 0x4e, so the tests don't run it).

**Lane 261127c did AN-AREST-1/2 in part** (14 bodies verified, status group `AnimatableRequests`):
- The request list, in `src/sg/AnimatableRequestList.cpp`:
  - PushBack 0x26bf00, RequestAt 0x26d530, FindByFlags 0x26d5c0, Find 0x26db00, FindByName 0x26d9a0 and
    TopRequest 0x26d850 (cIAnimatable 2, 14, 15, 16, 17, 19; AnimRequestFor 0x26d550 is 18);
  - IndexOf 0x270c40 and Count 0x2721e0 (cIAnimatable 22, 23);
  - ShiftTimes 0x26dbc0, cIObject slot 88: it shifts the ticks at +0x144 and +0x148 and each request's +0x78 by the argument,
    except 0x7fffff00. cLocomotable has its own, 0x27f3f0.
- The blend choices, in `src/sg/AnimatableBlendChoice.cpp`: BlendMode 0x26db80 (primary 22) and BandCode 0x26e080
  (primary 35; no caller in the image).
- The animation name prefixes, in `src/sg/AnimatableAnimPrefix.cpp`: AnimPrefixFor 0x270660 and AnimPrefixToFor
  0x270750 (cdecl), which slots 25 and 40 use. They read the sim's species (attribute 0xba) and age (0x3a) through the
  sim object's slot 10 and answer "x-" or "x2". The letters by age band: human b/p/c/t/a/e; large dog w/d/i; small dog
  w/l/j; cat k/f/g.
- Tests: `tests/sg_animatable_requests.cpp` (on `sg_animatable_fx.h`) and `tests/sg_animatable_anim_prefix.cpp`.

**Left: the constructor 0x26b9d0 and destructor 0x26bc80.** They write the game's vtables at +0, +0xc, +0x70, +0x74,
+0x78, plus the faces' vtordisps. They need cAnimatable as a real class, which is the class lane's job.

**Lane 261127f did the rest of the mapped bodies but one** (status group `AnimatableSlots`, all hooked at their
bodies; adapters in `cAnimatableAdapters`, the slots named in `sg/cIAnimatable.h`):
- the name builders ParseAnimSpec 0x26e2a0 (23), AnimNameParts 0x26d150 (25), InteractionPrefixes 0x26d320 (26) and
  the fade-in MakeBlend 0x26e100 (24): `src/sg/AnimatableAnimNames.cpp`, `AnimatableMakeBlend.cpp`;
- the event slots QueueEvent 0x26cae0, FindActionEvent 0x26fdd0, DumpChannels 0x26faf0 and SyncPlacement 0x270570
  (`AnimatableEventSlots.cpp`); WorldPosition 0x270b60 (38) and WorldHeading 0x2709e0 (39)
  (`AnimatablePlacement.cpp`); the factory 0x2705e0 and the deleting destructor 0x26be40 (`AnimatableLifetime.cpp`);
- the animation lookups (`AnimatableAnimLookup.cpp`): AnimTableFor 0x26e5d0 (40, `this` unused) empties the prefix
  and moves the asked table by the person's species and age band (GetPersonData 0xba, 0x3a, as int16): the sim table
  0x81 to a human's band table (0x8b elder, 0x81 adult or `alternate`, 0x8a teen, 0x82 child, 0x89 toddler, 0x91
  baby) or a pet's, the dog table 0x8d to a pet's (an int 0x9e thrown for a human or unknown species), the cat table
  0x8c to a cat's; the pet tables by band are 0x8d / 0x9c (elder, `alternate` the grown one) / 0x99 for a dog, 0x9b /
  0x9d / 0x99 for a small dog, 0x8c / 0x9e / 0x9a for a cat. For the pet-to-sim table 0x83 it builds the prefix: the
  person's "to" prefix (AnimPrefixToFor), its letter generic for `alternate` ("a" for a teen or elder human, d / l / f
  for an elder pet), then its interaction target's prefix (AnimPrefixFor; the target the sim face of slot 63 of the
  person's object at +0x2d4, else +0x2cc; an int 0x5a thrown without one), generic for `alternateTarget` ("a" for a
  teen or elder human or a human with a pet person, a pet's species swapped g -> f, j -> l, i -> d, f -> l, else
  l -> d, k -> w, w -> k). Every table is answered as asked, sign-extended from 16 bits, except the moved ones.
  LookUpSimAnimation 0x26fea0 (41) loads entry + 1 of the
  person's table (slot 40, base 0x81, group 0x7fd46cd0) through cTSString's loading constructor, parses it (23) and
  asks the scene graph system (its slot 26: name, out reference, 0), then the alternate table, and puts the first text
  back when neither is found and the second parses empty; LookUpTableAnimation 0x2702f0 (42) loads from a source's
  groups (its slots 18, then 70, each one's slot 11), puts the prefix in front and looks the parsed name up;
  LookUpPersonAnimation 0x26ec50 (43) asks slot 40 for the table (writing the prefix) and slot 42 for the animation,
  the first choice then the alternate, and for the pet table 0x83 walks the species letter at the prefix's index 2
  along k -> l, w -> f, l -> f (or d after f), f -> l (or d after l) until d, with the alternate table each time,
  first on the first choice's prefix, then on the alternate's unless the two start with the same letter.
- Tests: `tests/sg_animatable_names.cpp`, `sg_animatable_slots.cpp`, `sg_animatable_lookup.cpp`, on
  `sg_animatable_fx.h`.

Left mapped: vf19 0x270fb0 (2,248 B: the owner's queries through its virtual bases, the system service
0x9a353ce8, an animation request built and started); plus the constructor and destructor above.

**Lane 261127a did AN-LOCO-3 in part** (6 of 7 bodies, 5,824 B, status group `cLocomotable`): cLocomotable primary
slots 62 PositionAt 0x285740, 63 DirectionAt 0x285080, 64 DistanceAt 0x282430, 65 PointsMeet 0x283830, 66
FirstCollision 0x282c20 and 67 DistanceToObject 0x282a30, in `src/sg/LocomotableMotion.{h,cpp}`, with the class's
cILocomotable face and its own primary slots named in `src/sg/cILocomotable.h` (the walk record is lane 261127b's
LocoWalkState, `sg/LocomotableFollow.h`). Tests: `tests/sg_locomotable_motion.cpp` (wide fakes; FirstCollision's world
is the owner's object module person list (ObjectModule slot 45, {begin, end}), each person's cITSPerson face (slot 21
BodyKind, 38 the posture flag), object and cILocomotable face, and a scripted PointsMeet); narrowings in its header.
Five of the bodies are `shared_vf_*` of cLocomotable and its subclass cPerson only (one family, hooked). All six
verified (51 mutants: 49 killed, 2 equivalent; a float-narrowing mutant needs a `volatile float` temporary, since cl
drops a plain `static_cast<float>` on an st0 return, so that one was rewritten and rerun). Left mapped:
slot 52 MakeWalkRequest 0x281aa0 (2,404 B: the walk's speed by path length, a transition blend, the locomotion
request into walk +0x1c, then its read-back and a debug string); its direct callees are all verified now, so it is a
lane of its own with a request/blend fixture.

**Lane 261127l did cAnimatable's overrides of cObject's slots** (11 bodies, 3,010 B verified, status group
`AnimatableObjectSlots`, hooked at their bodies): Remove 0x271c80 (the request list's), SetFacing 0x272570,
PutInContainerSlot 0x2725c0, MoveTo 0x272fa0, Activate 0x272610, Detach 0x273000, RunPrimitive 0x273150, OnPostEvent
0x273e60, OnEvent 0x273f20, EventFraction 0x273d30 (`src/sg/AnimatableObjectSlots.cpp`, test
`tests/sg_animatable_object_slots.cpp` on `sg_animatable_fx.h`), and ReadFromStream 0x271dc0 (primary 3,
`src/sg/AnimatableStream.cpp`, test `tests/sg_animatable_read_stream.cpp` on wide fakes with a scripted tape). The
stream record is kind 0x7d4f2bb8, versions 8-16: cObject's part, a dropped float, the queue's scale reset to 1 (the
skeleton scaled by the old one), an optional local/world transform pair for the queue, before 15 two old requests
(primary 13 ReadRequest, read and released) and two words, the clip counters 0x10cca44 (and 0x10cca48 from 12), the
ticks +0x144 (9) and +0x148 (11), the float +0x14c (13), a dropped word (14, 15) or the event pair +0x150/+0x154 (16),
the placed transform, then a count of request-list entries, each read by primary 17 ReadListedRequest. Members
`mFloat14c` and `mEventPair` are split out of the tail in `cAnimatableFaces.h`. Left mapped, phases annotated (above
and in Ghidra): UpdateRequests 0x272680 and vf19 0x270fb0; each is a lane of its own (about 100 virtual calls on the
person, controller and queue faces for UpdateRequests).

**Lane 261127n did cAnimatable's request stream and small slots** (16 bodies, 4,627 B verified, status group
`AnimatableRequestStream`, hooked at their bodies; vtordisp and adjustor thunks counted with them): WriteToStream
0x274520 (primary 4) and the request readers and writers, primary 13-18: ReadRequest 0x275640, WriteRequest 0x275df0,
ReadLookAtRequest 0x275890, WriteLookAtRequest 0x275f80, ReadListedRequest 0x2753d0 and WriteListedRequest 0x275a80
(`src/sg/AnimatableRequestStream.cpp`, test `tests/sg_animatable_request_stream.cpp`); and QueryInterface 0x2740d0,
GetTypeInfo 0x2751a0, IsKindOf 0x274bc0, RefreshQueueNodes 0x274200 (primary 27), SendEvent 0x276060 (primary 28),
and cIAnimatable 7 SetLastAnimation 0x274970, 8 SetEventListener 0x274860, 11 PredictAnimation 0x2752d0 and 12
AnimationKeyFor 0x2751f0 (`src/sg/AnimatableSmallSlots.cpp`, test `tests/sg_animatable_small_slots.cpp`). Slots 11 and
12 record a predicted step (last key +0x150 and the cRZString name at +0x158, to the new key and name) with the
animation system's slot 23 RecordPredictive, gated by the scene graph system's slot 71 and both keys' first words; 12
first fills the key from the request (cIAnimRequest 35) and skips animations whose FlagBit1 is set. Left mapped:
cIAnimatable 9 0x274c20 (1,366 B, the queue and requests driven much as UpdateRequests does; a lane of its own) and
PreloadAnimation 0x26ded0. ReadFromStream's test still fakes primary 13 and 17; ReadListedRequest's test runs the real
ReadRequest and ReadLookAtRequest in half its calls.

**Lane 261127q: cIAnimatable 9 CarryOutTransfer 0x274c20** (thiscall, one cIAnimRequest, returns al; reached only
through the thunks vf444_9 0x274c15, cLocomotable vf872_9 0x287fbb and cPerson vf924_9 0x28fb54, so the body is the
hook point). Phases:
1. The object table (globals slot 26); the request's state (cIAnimRequest 52). A negative state, 0x67 (taken) or 0x68
   (put) returns 0 with nothing else done.
2. The object (table slot 29 on the request's object id, cIAnimRequest 53, as a short); none: state -99, return 0.
   The side is the request's flags (28) & 1; "me" is the owner sim (cIObject 120), fetched fresh at each use.
3. State 0x65, take: with no source (cIAnimRequest 48 is 0) the object must be in no container (cTSObject 71); with
   one, the object's container's id (47, a short widened) must equal it and the object's container slot (74) must
   equal cIAnimRequest 50. Then the snap check 0x7e8aa0(object, me, side, 0), the put into me's slot (174, flag 1),
   state 0x67, source 0, source slot -1; return 1.
4. State 0x66, put: the object must be in a container whose id matches me's (16-bit compare) at slot = side. With a
   target (cIAnimRequest 48, low 16 bits nonzero) the target is looked up, snap-checked at slot 50 and the object put
   into it; state 0x68, source 0, slot -1; return 1. With none, a floor drop: me's model face (FindModelInterface
   0xfa1c39f7/0x1a34f3f4, a counted ref released on every exit), its world transform (composition node slot 54), the
   offset (0, 0xdb13e4, 0) rotated by the quaternion and added to the position, the level (cTSObject 36) - 1, the
   tile position 0x7dd690, the facing notch from atan2(-dx, dy) (0x7dcf30, minus 4, bumped by one when the object's
   attribute 0x17 does not divide it), FacingToNotchOffset, then ObjectPlacement::Validate 0x7e8c60; on success
   SetFacing (170), SetPosition (171), state 0x68, return 1.
5. Anything else, and every failed check: state -0x94 then -99, return 0.

**Lane 261127q: aggregate 14 UpdateRequests 0x272680** (thiscall on the aggregate face +0x1a8, one word, `ret 4`;
cObject's slot 14 is the shared empty 0x300a0, called at the end on +0x13c with the word; the vtordisp thunk 0x272674
is not a hook point). The per-frame walk of the request list against the animated queue. Phases:
1. The object table (globals slot 26). The queue: the cIObject's FindExtension(0x1aff3bd4) (counted, released through
   its vbptr word 1 at the end); none: straight to the end.
2. The time: queue GetManager (54), its Timer (14), GetTicks (11). The queue updated (Update(time, 0, 0, 0, 1));
   with no requests left in it (58) the owner's SetWalkPending(0) (cTSObject 234).
3. The speed factor: 0 when the cIObject's flag bit 0 (127) is set, else the owner's attribute 0x55 (a short); as a
   float s: 0 stays 0, else s/100, then 1/(1-s) for s <= 0 and s+1 above (SSE single).
4. Each request from the last to the first (cIAnimatable 23 count once, 14 RequestAt): its end tick (47) and its
   choreography request c (33), then by c->IsDone (60):
   - Not done. (a) Retime, when the factor f > 0 and the request's last factor g (42) is > 0 and != f: a look-at
     request (kind 50 == 7) with a channel owner (ChannelOwnerOf(queue)) whose Target's cIChoreoRequest face (vbptr
     word 2) is c: the target (counted through word 1) has its two times (10/11 to 1/2) scaled by f/g in single
     precision and, when its word120 (15) is > 0, that too (truncated); any other kind: RetimeControllerBlends(c,
     c->Rate()*f/g), the product and quotient in x87 (53-bit) precision, rounded once. Then SetSpeedFactor(f) (13) in
     every retime case, the look-at's missing owner or target included. (b) Look-at words, for kind 7: the owner's
     person face (QueryInterface 0x5a69d3d5); with it, a channel owner whose target is c (target counted): the
     request's object id (48); unless -1 the object looked up (table 29): when absent, or when the request's
     owner-only flag (51) is set and the owners' ids (cTSObject 131, shorts) differ, or when the object is not
     available (188), the look-at is sent back (owner SetState(target, 0x26b0, time, 0, 0)) unless its state (14) is
     already >= 0x26b0. Then (also for id -1) the person's slot 11 (field, value, 1): 0x29 the id, 0x2a the request's
     GetTargetSlot (50), 0x2b the target's state, 0x2c its word120 (0x7fffff00 sent as -1). (c) Sync, when the end tick
     (asked again) is 0x7fffff00, the start (44) is exactly -1.0 and c->IsSynced (57): end tick = c->SyncTick (58),
     start = c->SyncedStartTime (59), and for a flag-kind request (40) the members: +0x144 = c->EndTickEstimate(0)
     (36), +0x148 = SyncTick, +0x14c = 0.5 with no animation (34), else the animation's slot 40 float, wrapped
     to frac(x + 0.5) (truncation) when c->IsMirrored (46).
   - Done. For kind 7, the person face; with it and no channel source (ChannelSourceOf(queue)) or one whose word 2 is
     c: slot 11 (0x29, 0, 1), (0x2a, 0, 1), (0x2b, 0x26ac, 1), (0x2c, 0, 1). With the end tick (from before)
     0x7fffff00: end tick and start from c (SyncTick and SyncedStartTime, or EndTickEstimate(0) and AnimTime (62)
     when SyncTick is 0x7fffff00), and the flag-kind members as above but +0x148 = the request's new end tick.
     The queue updated again (Update(time, 0, 1, 0, 2)) and CancelDone (13); the request removed (cIAnimatable 3)
     unless it is a flag kind still without an end tick.
5. cObject's slot 14 (nothing), the queue released.

**Lane 261127q: primary 19 RebindRequests 0x270fb0** (thiscall on the primary face, no argument, plain `ret`; 2,248 B;
named `shared_vf` but referenced only by slot 19 of the cAnimatable, cLocomotable and cPerson primary vtables
0xdb0d60/0xdb17f8/0xdb23c4, so the single-family audit holds and the body is hooked; reached from Activate 0x272610).
After a load, each request's choreography is tied back to the scene and put back into the queue. Phases:
1. The owner (cIObject 120) asked its slot 92 (the name; dropped). The object table (globals slot 26). The queue
   (cIObject 24 FindExtension(0x1aff3bd4), counted, used unchecked: the game always has it once requests exist). The
   object's root node (cIObject 32). The count (cIAnimatable 23).
2. For each request i from 0 (cIAnimatable 14), with a choreography request (cIAnimRequest 33, asked twice): its
   cIChoreoRequestAnim (QueryInterface 0xc9de69ad through its vbptr word 1, counted); none: next. Then c = that
   view's cIChoreoRequest face (vbptr word 2).
3. The attachment, by the request's pair (55, the id; the tag written to a local): id > 0: the object (table 29); its
   model (cTSObject 12 (0xfa1c39f7, 0xfa1c39ed), counted) and FindNodeByTagCrc(tag, model, 0xf) 0xae76f0: found,
   c->SetAttachment(c->AttachTransform(), node). Without the object, the model or the node: the same with the cIObject's
   slot 34 node. id -1: the root. Other ids: nothing.
4. The look-at view (QI 0x0a6f2e8d on the anim view, counted, may stay null). The transform (cIAnimRequest 49, 28 B
   copied). The target, by GetTargetId (48):
   - -1: the system service (cell 0x10cc458, filled through the framework's slot 5 when empty), its slot 33 then that
     object's slot 18: the camera node.
   - else GetRequestKind (31) 8: the owner (cIObject 120); else nonzero: the object (table 29); else, or no object: step 5.
   With an object o: its model owner (o, or for a multi-tile object (104) its host: QI 0x5a6216f6, slot 6, slot 11);
   the model (owner's slot 9 (0xfa1c39f7, 0xfa1c39ed), counted) is the node. With the look-at view the transform is
   rebuilt from the point word (cIAnimRequest 50: kind = bits 12..15, index = bits 0..11): kind 0 the middle of the
   model's bounds (GrowByShapeBounds(box, 0xf, model, model) on a zero box, z the middle * 1.5); kinds 1/2/3 (o's slots
   253/254, 250/251, 66/68: count, entry) when index < count (signed): the entry's key (slot 3), o's name lookup (82:
   key, 0, &string, 0), the node = the model's slot 91 (the name, or null when the lookup fails) and the position o's
   slot 80 (buf, index) / 79 (buf, index, 0) / 78 (buf, index); any other kind or index leaves the point 0. The
   transform is then (point, rotation (0, 0, 0, 1)). The model is released; the node (which may be the model itself,
   now released: `// ORIGINAL-BUG:` a dangling node when nothing else holds the model) is added: AddTarget(node,
   &transform) (cIChoreoRequestAnim 0). No node (model lookup failed, or kind 1-3 found none): step 5. Every path that
   adds a target skips step 5.
5. With the look-at view and a channel owner (ChannelOwnerOf(queue) 0xae42c0): SetState(look-at, 0x26b0,
   lookAt's cIChoreoRequest CurrentTick (39), 0, 0).
6. c->Node() (28) 0: the queue's AddRequest (cIChoreoQueue 10) with c. Release the look-at and anim views.
7. The queue released.

**Lane 261127q: cIAnimatable 13 PreloadAnimation 0x26ded0** (thiscall on the cIAnimatable face, the key pointer,
`ret 4`; 328 B; thunks 0x26dec0, 0x27f4b9, 0x28afaf; verified, `src/sg/AnimatablePreload.cpp`). With the scene graph
system (cell 0x10cc458, through the framework when empty) answering slot 72 (bool, al) true: the animation system
(member +0x178) answers the key's predictive history (FindPredictive, slot 38; never null: an unknown key gets the
empty history); its eight (instance, resource) keys in order until the first instance of 0: the previous out released,
FindResource (slot 17: &key copy, null name, &out); when that answers false, the persist system (CachedServiceGetter
0x10faf6c, 0x056b906e / 0x9af5e924) QueueResourceLoad (slot 6: &{0xfb00791e, 0x1c0532fa, instance, resource}, 0,
10000, 1, 0). The out released at the end.

**Lane 261127v: the cAnimatable class** (`src/sg/cAnimatable.h/.cpp`; constructor 0x26b9d0, 478 B, `ret 4`, the
most-derived flag; destructor 0x26bc80, 309 B, plain `ret`). Structure, read from the constructor and RTTI:
- Bases in order: cObject at +0 (its five non-virtual faces kept: primary/cIObjectV +0 0xdb0d14, persist +12
  0xdb0dc8, cIPlaceable +112 0xdb0de8, cISpatialDataSource +116 0xdb0e0c, cIIlluminationDataSource +120 0xdb0e34),
  then the virtual bases: cIEdithObjectAggregate +424 (0x1a8) 0xdb0e4c, cIObject +432 (0x1b0) 0xdb0ea0 and the new
  cIAnimatable +444 (0x1bc) 0xdb10c0, whose own vbptr at +0x1c0 (vbtable 0xdb1154) reaches the aggregate and
  cIObject: cIAnimatable is `public virtual cIObject`. Vtordisps at +0x1a4, +0x1ac, +0x1b8 (vb offset minus 0x1a4,
  0x1ac, 0x1b8). vbtables: +4 0xdb113c, +0x1b4 (cIObject's) 0xdb114c, +0x1c0 0xdb1154. cObject's own virtual bases
  move from +0x13c/+0x144 to +0x1a8/+0x1b0. Size 0x1c4.
- Own bodies (26 slots by `tools/slotaudit.py`, 0 unaccounted), plus the small ones it does not list: primary 0
  DeletingDestructor, 3/4 Read/WriteToStream and 13-43 (all new; 20 is 0x2741c0, 27 B, no prior entry); persist QI
  0x2740d0 and GetTypeInfo 0x2751a0 (AddRef 0x26cab0 and Release 0x274180 are 5-B jumps to cObject's, slot 5
  0x275380 a jump to 0x26b810: no entries); cIPlaceable 3 SetFacing, 4 MoveTo, 5 PutInContainerSlot; aggregate 6
  Detach, 7 ObjectRemoved, 8 0x272f80 (8 B: `this` back to the object, then cObject::PlaceAndApply; also tail-called
  from cLocomotable 0x287380, single family), 12 Activate, 14 UpdateRequests, 15 RunPrimitive; cIObject 25 IsKindOf,
  77 ResetOptions, 78 LoadModel, 84 SyncPlacement, 85 ResetRootTransform, 86 OnEvent, 87 OnPostEvent, 88 ShiftTimes;
  cIAnimatable 0-31 all own (4 0x2748e0 / 5 0x2748c0 set +0x144 / +0x148, 6 0x274900 sets the float +0x14c, 24-27
  read +0x144, +0x148, +0x14c, &+0x150 (4-B bodies, 24 folded with cChoreoQueue), 28 0x274090 the last-animation
  string's ToChar (slot 5 of the cRZString at +0x158). Every other slot of the +424 and +432 faces is an inherited
  cObject template body reached through a compiler vtordisp thunk (the 15 cAnimatable.jsonl entries are such thunks).
- cAnimatableMembers: cObject's 0x138 bytes; +0x138 vector<AnimRequestRef> requests; +0x144 / +0x148 ticks (both
  0x7fffff00 at construction); +0x14c float 0.5; +0x150 / +0x154 event pair (0); +0x158 cRZString last animation
  (vtable 0xd9b470, empty SSO string, count +0x174 = 0); +0x178 the animation system (null); +0x17c the placed
  rigid transform (not initialised); +0x198 look-at tick 0x80000100; +0x19c look-at starts 0; +0x1a0 event listener
  (null, released by the destructor); then the vtordisp/virtual-base block from +0x1a4.
- The destructor: vtables back, animation system cleared, the listener released (slot 2), the string's vtable reset
  and its storage freed, the vector tidied, then ~cObject. cLocomotable 0x27d550 / 0x27d9a0 and cPerson call these
  two with flag 0, so the layout and every vb offset must stay the original's (static_asserts plus the life test).
- Done (lane 261127v): the class is ours. Hooked: the constructor and destructor (our compiler's, through the anchors
  `cAnimatable_Constructor` / `cAnimatable_Destructor`), and 0x2748e0, 0x2748c0, 0x274090, 0x2741c0 for cLocomotable's
  and cPerson's tables, which still hold the game's thunks to them. The 15 vtordisp thunks are row 27 of
  `docs/verification.md` (ours exist only in our tables; not hooked). No entry and no hook: 0x274900 (its thunk 0x2748ea
  is shared with cDiffusionLightExtension, so the body is folded across classes) and the adjustor 0x272f80.
  `tests/sg_animatable_class.cpp`: the lifetime test (flag 1 and flag 0 with the image's vbtables planted, as the
  derived classes call it; every word, then destruction with counted requests, a short or heap name and a listener)
  and the slots test (our tables and vbtables against the image's, each own virtual's slot (13-43) read from its vcall
  thunk against the image table's entry, then drawn calls through every face, image tables against ours). Narrowings:
  the destructor rule of `notes/decisions.md` (no Release throws); the old null-constructor mode of
  `tests/sg_animatable_slots.cpp` is gone (the stand-ins call our constructor, which the game now runs). Primary 20's
  receiver (the argument's slots 28 and 6) is not established: `RawSlot` calls in `src/sg/cAnimatable.cpp`.

**Lane 261127y: the cLocomotable class** (`src/sg/cLocomotable.h/.cpp`; constructor 0x27d550, 1101 B, `ret 4`, the
most-derived flag, EH frame; destructor 0x27d9a0, 263 B, plain `ret`, ends in a jump to ~cAnimatable; the walk
record's destructor 0x27dab0, 257 B; deleting destructor 0x27dbc0, 35 B, `operator delete(this, 0x37c)`; factory
0x284990, 104 B, `new(0x37c)`, constructor(1), returns the cIObject face). Structure, read from the constructor:
- Bases in order: cAnimatable at +0 (its five non-virtual faces kept: primary +0 0xdb17ac, 70 slots; persist +12
  0xdb18c8; cIPlaceable +112 0xdb18e8; cISpatialDataSource +116 0xdb190c; cIIlluminationDataSource +120 0xdb1934),
  then the virtual bases: cIEdithObjectAggregate +852 (0x354) 0xdb194c, cIObject +860 (0x35c) 0xdb19a0, cIAnimatable
  +872 (0x368) 0xdb1bc0 and the new cILocomotable +884 (0x374) 0xdb1c40 (20 slots), whose own vbptr at +0x378
  (vbtable 0xdb1cb8 = {-4, -0x24, -0x1c, -0x10}) reaches the aggregate, cIObject and cIAnimatable:
  cILocomotable is `public virtual cIAnimatable`. vbtables: +4 0xdb1c90 = {0, 0x350, 0x358, 0x364, 0x370}, +0x360
  (cIObject's) 0xdb1ca4, +0x36c (cIAnimatable's) 0xdb1cac. Vtordisps at +0x350, +0x358, +0x364, +0x370 (vb offset
  minus 0x350, 0x358, 0x364, 0x370). cAnimatable's virtual bases move from +0x1a8/+0x1b0/+0x1bc to
  +0x354/+0x35c/+0x368. Size 0x37c.
- Members: cAnimatable's 0x1a4 bytes; +0x1a4 mWalk and +0x278 mSaved (two LocoWalkState records, 0xd4 each, built
  and reset by the same inlined code: smart-pointer words +4..+0x20, the step-event list from the framework's class
  object 0xbb426c5d / 0xfb426c63, ticks 0x80000100, -1.0 / 0.5 / -99.0 floats, the 0x4c-byte block cleared); +0x34c
  mSavedKind (0). The walk record's destructor (0x27dab0) releases +0x20 plainly, then +0x1c..+4 through their
  virtual base, nulling nothing.
- Own bodies (17 slots by `tools/slotaudit.py`, before this lane 17 unaccounted): primary 0 the deleting destructor,
  3 ReadFromStream 0x286530 (1132 B), 4 WriteToStream 0x287820 (691 B, calls cAnimatable's); primary 44-69 are new
  own virtuals (bodies verified by earlier lanes; 61 NotAdvancing 0x285c50, 35 B, has no entry: kinds 1, 2, 3, 6
  false, every other kind true); persist 0 QueryInterface 0x2876e0 (adjustor entries on +112, +116, +120, +852,
  +860; iids 0x5d4f2ed2 cILocomotable, 0xfd4f2ec7 the object, else cAnimatable's), 4 GetTypeInfo 0x288000 ("cLocomotable",
  0xfd4f2ec7, version 4); AddRef 0x27f350, Release 0x2877a0 and slot 5 0x288110 are 5-B jumps (no entries), slot 6
  shared_vf_2648f0 (template); aggregate 6 Detach 0x2873b0, 7 ObjectRemoved 0x287050 (544 B), 8 0x287380 (adjustor to
  cAnimatable's 0x272f80, no entry), 14 UpdateRequests 0x287300, 15 RunPrimitive 0x287460 (primitive 0x72 is the
  walk-style change); cIObject 25 IsKindOf 0x287f60, 77 ResetOptions 0x285940 (already ours,
  cLocomotableSegmentsBodies), 83 UpdateLayerTags 0x287cc0 (490 B), 88 ShiftTimes 0x27f3f0 (the four walk ticks
  shifted unless 0x80000100); cILocomotable 0-19 all own: 0-10 and 19 verified earlier (Segments/BeginFollow bodies),
  11 0x284f50 WalkLength (the step path's slot 22 Length, 0.0 without one), 12 Scale (mWalk +0xa4; body 0x284f70 folded
  with cChoreoQueue / cCustomChoreoQueue: no hook), 13 Word28 (mWalk +0x28; body 0x284eb0 folded, thunk shared with
  cTSProductAwning: no hook), 14 0x284ec0 StartKey (+0x30), 15 0x284ea0 Speed (+0x34), 16 0x284ee0 EndPhase (+0xa8),
  17 0x285070 Speed4C (+0x4c), 18 0x284f40 EndFacing (+0x48). Every other slot of the +0, +12, +112..+120, +852, +860
  and +872 faces is cAnimatable's body or a cObject template body, reached through a compiler thunk.
- cPerson (0x28a660) calls the constructor and destructor with flag 0 on its own vbtables, and its thunks reach the
  small bodies above (same family), so the layout and every vb offset must stay the original's (static_asserts and
  the life test with the image's vbtables planted).
- Done (lane 261127y): the class with every slot (`tools/slotaudit.py nTSSG::cLocomotable`: unaccounted []);
  overrides forward to the verified static bodies with the pointer each expects; QI, GetTypeInfo, IsKindOf,
  ShiftTimes, Detach, UpdateRequests, RunPrimitive, NotAdvancing and cILocomotable 11-18 written as members; the
  constructor, destructor, walk record destructor, deleting destructor and factory ours and hooked (19 class rows in
  `src/hook/tables/cLocomotable.cpp`, the adapters in `cLocomotableClassAdapters`). Tests:
  `tests/sg_locomotable_class.cpp` (header lists what is compared, not compared, and the narrowings). The lifetime
  test's flag-0 mode with cPerson's five vbtables planted checks the call cPerson (still the original) makes into our
  constructor and destructor. The walk record's Reset is inlined in the constructor only, after its references are
  nulled, so its release order is unobservable (mutants on it are equivalent).
- Done (lane 261128a): ReadFromStream 0x286530 (1132 B), WriteToStream 0x287820 (691 B), ObjectRemoved 0x287050
  (544 B) and UpdateLayerTags 0x287cc0 (490 B) written as members, hooked through the class adapters and verified
  (`tests/sg_locomotable_persist.cpp`; 13 mutants, 12 killed, 1 equivalent). **The class has no original left**:
  every body is ours, and Scale and Word28 (folded bodies, other classes share them) stay unhooked, reached through
  our vtables. ReadFromStream reproduces an original bug (the handler read unchecked for a version-4 record,
  `// ORIGINAL-BUG:`). Narrowings (the test's header): a record that passes the checks always finds a handler; a word
  read past the tape's end is 0 (the original reads its uninitialised local); FindHandler / FindExtension answering
  true have written their out; the state service and world DB cells are non-null and the framework always makes a
  set; bool answers compared by their low byte.

**Lane 261223zzf: the cPerson class** (`src/sg/cPerson.h`, `cIPerson.h`; bodies in `cPerson.cpp` (construction, streams,
small slots), `cPersonOutfit.cpp`, `cPersonAnimation.cpp`, `cPersonScene.cpp`; class 0xfa34f3eb of the TSSG director). A
sim's or pet's body, 0x3bc bytes: cLocomotable, then its own data at +0x350, then the five virtual bases.
- Tables: primary +0 0xdb2378 (72 slots; 70 PlayIdlePose and 71 PlayNeutralFacePose are new), persist +0xc 0xdb249c,
  cIPlaceable +0x70 0xdb24bc, cISpatialDataSource +0x74 0xdb24e0, cIIlluminationDataSource +0x78 0xdb2508, aggregate
  +0x388 0xdb2520, cIObject +0x390 0xdb2574, cIAnimatable +0x39c 0xdb2794, cILocomotable +0x3a8 0xdb2814, cIPerson +0x3b4
  0xdb2868 (21 slots, iid 0x1a34f3f4, `public virtual cILocomotable`); vbtables 0xdb28bc, 0xdb28d4, 0xdb28dc, 0xdb28e8,
  0xdb28f8. `tools/slotaudit.py nTSSG::cPerson`: 0 unaccounted.
- Every body takes `this` at the face that declares it. The 8-byte `[ecx-4]` functions in front of the bodies of the
  virtual bases are the compiler's vtordisp thunks, and each jumps to the body behind it. Seven of those bodies were
  missing from Ghidra's function list (`db/missed-functions.jsonl`).
- AddRef and Release go through the folded jumps 0x2582b0 and 0x264260 to cObject's own bodies (0x258280, 0x2641e0): not
  overrides. Write 0x290fd0 is a 5-byte jump to the transform node's Write: ours by the vtable, not hooked. cIPerson 16-18
  (GetOutfit, GetOutfitIndex, GetSpecialOutfitId) are folded with unrelated classes' getters: not hooked.
- What a person adds. *Looks*: ChangeOutfit copies the character's stored outfit, puts a special outfit (a character's by
  id, or one of the lot's by a 15-bit number) over it and shows the chosen parts; PrepareForAge makes the next age's outfit
  in the background and Update takes its thumbnail when it is finished; ChangeAge (primitive 0x75) swaps it in. *Animation*:
  the pose of the age, the physics of loose parts (StartDynamics), queue outputs off while nobody sees the body. *Scene*:
  the censor boxes (person data 0x1e, a bit for each part), and for the selected sim the levels, walls and indoor objects shown.
- Person data read or written, by number: `PersonDataField` in `src/sg/cPersonInternals.h`.
- PrepareForAge in the game seeds a random generator from clock() and never asks it (dropped in ours). The byte 0xff97e4 is
  the walk styles' "still to load" flag: the first skeleton loads them (`standalone/owned_statics/cPerson.cpp`).
- +0x380 is a word nothing in the class reads or writes.
- Library code among the callees, not ours to write: vector growth, tidy and element helpers 0x1461c0, 0x148bb0, 0x1d1fd0,
  0x144162, 0x154bb0, 0x28aac0, 0x1ef450, 0x1412ed, 0x1443b0, 0x14487d; CRT and vcruntime 0x824632, 0x824624, 0x82a797,
  0x824cfe, 0x824d4f and clock 0x1ba00b.
- Tests: `tests/sg_person_class.cpp` (tables, lifetime, small slots), `sg_person_outfit.cpp`, `sg_person_animation.cpp`,
  `sg_person_scene.cpp`, the seven thunks in `sg_person.cpp`; the shared world of fakes is `tests/sg_person_fx.h`.

Later, and why:
- A10 custom choreography: cCustomChoreoQueue, cCustomEventHandler2 (7.7 K), cEventHandlerReach (3.3 K) and
  cEventHandlerCinematics (2.5 K). Starts after AN-CHOREO-BASE. **Lane 261125f did cCustomChoreoQueue** (see A10 in
  `animation/next-lanes.md`): the class is about 2.2 KB, not 12.4 K (the scout counted the inherited bodies its
  thunks reach). **Lane 261125i did the bases and cEventHandlerCinematics**: nGZSceneDBAnim::cEventHandler (7
  bodies), cCustomEventHandler2's own bodies but HandleEvents 0x2b83c0 (5,055 B) and PlayKeySound 0x2b97b0 (1,006 B),
  which stay `mapped` and are called on the image, and cEventHandlerCinematics whole (`tests/anim_event_handlers.cpp`,
  narrowings in its header). **Lane 261125m did PlayKeySound, KeyOffset 0x2b7ed0 and cEventHandlerReach whole**
  (factory, ctor, dtor, deleting dtor, ClassId, QueryInterface 0x2bae40 with the same ORIGINAL-BUG as the cinematics
  handler, HandleEvents 0x2ba2a0): the reach world (the object's cIObjectV face, its animation request, the object
  table, the target's tree owners and sim on a wide table for cTSObject slot 241) is in `tests/anim_event_handlers.cpp`
  with the narrowings in its header (owner answers cIObjectV or nothing, globals cell 0x10cc288 set, the target name
  never null, the controller from object slot 18 uncounted, byte arguments by low byte, KeyOffset's reverse 0 or 1).
  **Lane 261125p did CEH2 HandleEvents 0x2b83c0 (5,055 B)**, so cCustomEventHandler2 is whole. Its test world
  (`tests/anim_event_handlers.cpp`, "cCustomEventHandler2's world") is the reach world plus the object definition
  table (globals slot 24, record slot 18 the tree owner), the listener on controller slot 39, the look request face
  (QI 0x0a6f2e8d), the effect owner (QI 0x4512dd13) with the effect manager getter 0xb3c1d0 stood in, and the sim's
  scene node (slot 9). The extra narrowings are in the test header: the owner answers the object; the look QI always
  writes its out; the effect manager getter never returns null; a key whose value changes between reads (to reach
  the inner default) and QI answers that write an out yet say no are drawn beyond what the game does; bool answers
  by their low byte. The look tick goes through a uint16 (`ORIGINAL-BUG`, 0x2b8982). Still called on the image:
  HandleEffectKey 0xb3c350, the effect manager getter 0xb3c1d0 and the sound key follow-up 0x2b9d90.
  **The first merge crashed the game** (ret to 1 in HandleEvents): both handlers' event call had been read as a
  16-argument "controller slot 41" plus a chain of one-argument calls. It is one 30-word call of the object's
  cIAnimatable slot 1 (cAnimatable +444, body 0x26cae0 ret 0x78), whose arguments include the results of the
  controller's no-argument getters; the "controller" is the object's child animation request (cIAnimRequest, from
  cIAnimatable slot 18, 0x26d550). Both handlers now call it through `src/sg/AnimatableEvents.h` and cIAnimRequest's
  named methods, and the test fakes take the bodies' `ret N`. Lesson: settle a slot's arity from the receiver's real
  body (tools/arity.py --rets) before writing the fake; pushes interleave with the calls that compute arguments.
  **Lane 261125t did the effect keys and cCustomEventHandler whole**: EffectManagerOf 0xb3c1d0 and HandleEffectKey
  0xb3c350 (`src/sg/EffectKeys.h`, `tests/anim_effect_keys.cpp`), now called directly by CEH2, the cinematics
  handler and Prim70; cCustomEventHandler (class 0xbb7ef724: factory 0x2b7a70, ctor, dtors, ClassId, QueryInterface
  body 0x2b7ce0 behind its vtordisp thunk, HandleEvents 0x2b7af0; effect keys 8, custom event keys 0x3ed pushed onto
  the request node's cICustomChoreoQueue, the rest ignored or cEventHandler's), tested in
  `SG_CustomEventHandler_HandleEvents` with the narrowing that the request's node is never null. Left: the sound key
  follow-up 0x2b9d90 (831 B, still called on the image by CEH2) needs four undone callees first (0x2b7d50, 0x2b7fb0,
  0x2b8210, 0x2b9ba0, about 1.46 KB: one lane together); cChoreoRequestAnim::Create 0x9d83c0 (119 B, the
  cChoreoRequestLookAt::Create template) was not reached.
  **Lane 261126d did the sound key's footstep effects** (about 2.29 KB, `src/sg/cCustomEventHandler2.cpp`):
  QueryCounted 0x2b7d50 (a counted QueryInterface into a hidden result), FootstepKindOf 0x2b8210 (walk sounds 1,
  "foot_run" 2), FootstepEffectName 0x2b7fb0 ("EP5_" + walk/run or route + Snow/Rain + age + Right/Left for humans;
  the empty string for anything unmatched; built in place over the caller's slot), RightFootAhead 0x2b9ba0 (the
  right-minus-left foot offset turned by the root's conjugate rotation: ahead when its z is positive) and
  SoundKeyFollowUp 0x2b9d90 (no sim, no footstep, no person, sound attribute 0x22 bits 0 and 2, young dogs and cats,
  no weather or intensity under 2, rain for humans only, no world or outside support, rain needing the outside and
  snow ground state 2: each returns; otherwise the effect key, a counted function-local static of ours (FootstepEffectKey;
  the image's 0x10d91b8 is used by nothing else), gets op softStart once and effectName and boneName per call, and goes to HandleEffectKey). CEH2 calls
  ours directly. Tests in `tests/anim_event_handlers.cpp` (SG_QueryCounted, SG_FootstepKindOf,
  SG_FootstepEffectName, SG_RightFootAhead, SG_CustomEventHandler2_SoundKeyFollowUp); the fakes are the weather
  (globals slot 33: 29 intensity, 31 kind), the world DB's slot 100 and the outside support (9 IsOutsideAt, 15
  GetWeatherStateAt, one argument each). The key's magic static compares its guard with the epoch in the image's TLS
  block (tls[1] through the index at 0x10df814) on the image's side; the test sets both sides to "done". Narrowings:
  the director always has the event key class (null faults: `ORIGINAL-BUG`), the static's first-time branch is not
  run, the globals and world cells are set, transforms finite, bool answers by low byte. cChoreoRequestAnim::Create
  0x9d83c0 was done with cChoreoRequestAnim by lane 261126h (row AN-CHOREO-REQ).
- cObject, 34.7 K (old AN-10/11): needs the cObjectGraphNodeT<cIObjectV> node templates (1.5 K) and
  cCompositionTreeNodeT (1.2 K) first. The node templates' own vtable entries never ran. Scouted 2026-11-25 (lane
  261125g, `notes/scout/261125g/README.md`): layout, faces, per-owner bodies (templates 4.5 KB family-only, cObject
  45.7 KB) and a five-lane split G1-G5 (G1 the templates on cIObjectV plus the cIObject slot names and fixture).
- cAnimatable, 52.8 K, 46.8 K executed (old AN-12/13; vf34 0x27aae0, 10,821 B, done by lane 261126af): after cObject and A10.
- cLocomotable, 30.6 K, 25.1 K executed (old AN-14): after cAnimatable. Its own vtable entries were never reached
  indirectly (0 of 210), so it is reached by direct calls only.
- cPerson: done by lane 261223zzf (above).
- The animation recorder (A14): scouted and planned by lane 261128b (section 4, `animation/recorder.md`); R1
  (cImageReadback) taken by that lane; R2 (the recorder without Start) done by lane 261128c, its VfW import fixture in
  tests/sg_recorder_fixture.h (`animation/recorder.md`, Import-touching bodies).
- cActiveAnimLookAtDog (12.3 K) and cIKStrategyLookAtDog (2.9 K, done by lane 261128a): near-copies of the look-at
  code that never ran (they need pets); a pet trace would test them in play.
- Leftovers of cAnimScene (2.9 K) that never ran: it belongs to the 261122k conversion. (cAnimResource's: done by lane
  261124q.)
- The remaining shared_vf bodies, 2.8 K: each needs the single-family audit, done with the class that owns the family.

### Lane 261215t: genuine LIVE tail closure (19 functions verified, 0 `original_calls`)
- **`nTSSG::cAnimEventCB`** (`src/sg/cAnimEventCB.{h,cpp}`, `src/hook/tables/AnimEventCB.cpp`, `tests/anim_event_cb.cpp`, status in `db/status/AnimEvents.jsonl`): real polymorphic class (`0x10` B, vtable `0xdb3edc`, deriving from `cIAnimEventCB`). Verified and hooked `Create` (`0x2b6f40`), constructor (`0x2b6ef0`), deleting destructor (`0x2b6f20`), `QueryInterface` (`0x2b7000`), `Fire` (`0x2b6fc0`, returning `bool` true and calling `TSGlobals()->GetObjectTable()->FindObject(mObjectId)->MarkPlacementDirty()`), `Write` (`0x2b7030`), and `Read` (`0x2b6f70`); destructor body `0x2b6f10` verified via `in_effect: callers` + trap. Folded cross-family slots `0x1f5100` (`Release`) and `0x2b7070` (`SetEventId`) audited via `callers.py` and overridden natively without hooking.
- **6 `nGZSceneDBAnim` factories & helpers + all 5 caller switches**: `cEventKey::Create` (`0x9e1550`), `cEventKeyList::Create` (`0x9e1b90`), `cActiveAnimIK::Create` (`0xa001f0`), `cChannelUber::SetFunction` (`0xa26750`; switched `cActiveAnimAttribute.cpp:238`, `cActiveAnimSkeletalStep.cpp:121`, `cChannelFunction.cpp:75` and cleared `original_calls`), `ChannelWordIndex` (`0xa2db40`), and `ChannelTypeIndex` (`0xa2dba0`; switched `cAnimResourceConstBuildTargets.cpp:95-96` and cleared `original_calls`).
- **`cSharedChannelCubicKeysConstProxy4` tail & `0xa29980` audit**: recorded `0xa2db20` (`ChannelTypeId`), `0xa2db60` (`GetTarget`), `0xa2e050` (`ChannelWordAt`), `0xa32520` (`CopySwappedNameTo`), and single-family `0xa29980` (`Apply`, `shared_vf_a29980` across `Proxy` and `Proxy4`) as `verified`, `in_effect: callers` + trapped in `db/status/AnimKeys.jsonl` (covered by `tests/anim_keys_v6_slots.cpp`).
- **`tests/vt_pairs.cpp`**: registered vtable pairs for `nTSSG::cAnimEventCB`, `nGZSceneDBAnim::cSharedChannelCubicKeys`, `nGZSceneDBAnim::cSharedChannelUniformFrames`, `nGZSceneDBAnim::cSharedChannelFunctionHair`, and `nTSSG::cSharedChannelFunction`.

### Lane 261215x: `standalone/anim_eval`, the end-of-subsystem parity proof
- **The program** (`standalone/anim_eval.cpp`): reads the ANIM resources (type 0xfb00791e) of one package, decodes each
  with `cAnimResourceConst::Read` and evaluates every channel, using our classes only. It links with no image
  reference and without the trap (`tools/noimage_gates.json`, 0 refs) and runs from a folder holding nothing but the
  exe. Per animation it prints one line: a count and a 64-bit hash for the header, targets, channels, keys, IK chains,
  event keys and evaluated values; the last line is the package's total, which does not depend on the reading order.
- **What is compared** (`standalone/anim_eval_summary.h`, the format at its top): integers, texts and the bit patterns
  of floats, with no tolerance. Values are taken at 0, 1/4, 1/2, 3/4 and 1 of the length: each curve through slots 56,
  55 and 54, then the composed vector or quaternion (slot 18).
- **The differential test** (`tests/anim_eval_acceptance.cpp`): the same summary computed over the original's objects
  (its own ReadImage, proxies and strategies) and over ours. `AnimEval_DecodeAndEvaluate` takes 59 animations from all 39
  packages that ship any and prints the lines to expect from the program; `AnimEval_RealPackageSweep` takes every 40th
  (810), or all 32,394 with `TS2_ANIM_SWEEP=all`. Result: every animation the game ships agrees bit for bit (13,207 of
  version 6, 19,187 of version 7), and the program's 39 package totals equal the original's
  (`notes/feedback/261215x.md` lists them).
- **Not covered by the proof:** versions 3 to 5 (none ship; their own difftests cover them), key editing
  (`cChannelEvaluate.cpp` `ZeroKeyRange` works on heap channels, never on the in-place ones), blending of several
  animations and the skeleton's joint transforms, which need a scene.
- **Slot 27 of cISharedChannel** (`ReplacesBase`) answers a byte: the original's shared body sets only `al`, so the
  summary hashes the low byte, as every caller reads it. Our declaration still says `uint32_t`.
- **Shipped IK records carry no names:** the chain and target records hold only the CRCs, so `GetName` points at CRC
  bytes (`IKRecordName`), in the original too.
- **cIKChainConstProxy, cIKTargetConstProxy and cEventChannelConstProxy** are now real classes on their interfaces, with
  the vtables the compiler makes, constructed in place by `Read`; the program could not link with their image vtables.
- **The proxies' plain getters** share most of their image bodies with unrelated classes, so no test by RVA covered
  ours. `tests/anim_const_proxy_getters.cpp` calls every getter slot of the three classes on one record under the
  image's vtable and under ours. `GetOwnerInfo` (slot 6, event channel 23; 0xa29850) answers the owner's virtual base
  (`cISGResource`) and the event channel's `GetOwner` (0xa29330) its animation face at +0x2c, both null without an owner.
- **Mutants:** 92, all killed: 37 by `AnimEval_*`, 36 by the proxies' class tests, 13 by the getter tests, 7 by unit tests
  (one edit counts twice). Two decode cases never occur in shipped data, so only unit tests kill their mutants:
  `lo >= last` in EvaluateRange (differs only for a component without keys) and the v6 id remap's high range (no sampled
  animation has such an id).
