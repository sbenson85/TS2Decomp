# Animation: layouts and families (section 3)

Part of the animation notes (`docs/subsystems/animation.md`: scope, dependencies, classes and layers, test boundaries, coverage, **Left** and the **Lane plan**).
Per class or family: layout, vtables, lifetime, quirks, files. Find the class by grep or `tools/whereis.py <class>`; read its bullet, not the page. "Section N" means the core page's section N, except that section 3 is `layouts.md` and section 7 is `next-lanes.md`.

**The node chain.** `cAbstractBehaviorTypeT<cIObjectV> > cObjectGraphNodeT > cCompositionTreeNodeT > cTransformNodeT >
cBoundedNodeT<cIObjectV, cBoundedNodeImpl> > nTSSG::cObject` (184 slots) `> cAnimatable` (248) `> cLocomotable` (294)
`> nTSSG::cPerson` (317).
- It is the `cIObjectV` instance of the scenegraph's node templates. `src/sg/SGNodeTemplates.h`, `SGRenderableTemplates.h`,
  `cViewerRefNodeBaseT.h` and `cShapeRefNode.cpp` are the templates to instantiate rather than rewrite.
- The tables share bodies down the chain, so a slot can be reached from cPerson's table. Check the `shared_vf_*` rule
  (`docs/verification.md`): a body only this family references may be hooked; cPerson is in the family, and hook-through
  needs its table counted among the references.
- cAnimatable has secondary subobjects at +424, +432 and +444, reached through thunks with vtordisp (`src/sg/cAnimatable.h`,
  `tests/sg_animatable.cpp`). cObject's ctor is at about 0x256f10. Regions: cObject 0x255f70-0x26b000, cAnimatable
  0x26b190-0x27dbf1, cLocomotable 0x27dc00-0x288759. Then cObjectModule 0x288ca0 (scenegraph) and cPerson 0x28a660.

**The packed keys, and the resource file as a memory image.** 0xa16630 (2,636 B, it runs in game, named `ReadImage`,
tentative) reads a cAnimResourceConst. It reads the file's blob as one block and patches it in place: it places vtables
into the blob, sets back-pointers and turns running offsets into pointers. So the on-disk struct **is** the
in-memory proxy, at fixed sizes. The file's version picks the key proxy:

| version | proxy | element | ctor | size | ran |
|---|---|---:|---|---:|---:|
| 3 | cSharedChannelCubicKeysConstProxy | 0x3c | 0xa29950 | 1,214 | 0 |
| 4 | Proxy2 | 0x3c | 0xa2a1a0 | 5,305 | 0 |
| 5 | Proxy3 | 0x3c | 0xa2b910 | 8,297 | 0 |
| 6 and up | Proxy4 | 0x18 | 0xa2db10 | 21,767 | 13,518 |

Below version 7 (not "under 7": the test is `version < 7`) it also rewrites the 12-bit field at bits 12-23 of the word at
+8 of the image: bits 16-23 move down to 12-19, then values from 0xb up get 0x59 added, from 0x1e up 0xaa. Each 0x3c
element has an id at +0x24, translated through framework slot 3 with 0x5b016a10; a 0x18 element has none.

- **Shipped versions (counted by AN-1, read-only, 39 packages under local/game): v6 13,207 resources, v7 19,187; no v3,
  v4 or v5.** So Proxy to Proxy3 are old file versions that only custom content or old downloads can reach. They are not
  dead (a resource file reaches them) but never run in our in-game runs; they are tested with synthetic images only.
- The layout is `src/sg/AnimKeyImage.h` (structs with asserted sizes). In image order: the 0x40-byte header (+2 channel
  record count, +4 event-key count, +6 and +0xb string lengths, +7 version, +8 flags, +0xc an embedded
  cEventChannelConstProxy, ctor 0xa29320, with owner +0x10 and the two header strings at +0x14 = header + 0x40 and
  +0x18); the two strings; 4-alignment; the channel records (cAnimTargetConstProxy 0xa326e0, 0x1c each: +4 owner,
  +0xa key-channel count, +0xe name length, +0x10 first key-channel element, +0x18 name); their names; the key-channel
  elements (0x3c below v6, 0x18 from v6); their strings; 4-alignment; the component arrays (8 bytes: descriptor, key
  pointer); the key data; then IK chains (0xa33020), IK targets (0xa32dd0) and the event keys (cEventKeyConst, 0xe each).
- What the build (0xa12640, lane 261120f) writes, read from its body: the header from source slots: +0 slot 36
  truncated, +0x1c..+0x3c slots 37, 39-42, 44-47 (floats), flags bits 12-23 slot 38, 8-11 slot 48, 3-7 cleared, bit 0
  slot 53, bit 1 slot 54, and the build's flag byte ORed in whole from bit 2 (ORIGINAL-BUG: a byte above 1 sets bits
  3-9). The event keys are a new[] array with a count cookie, each +4 the truncated time, +6 a word, +8 the text length,
  +0xa its copy (unaligned). A channel record also gets +8 (u16, target slot 28) and +0xd = 1; a v6 key-channel element
  gets +8 (channel slot 21), +0xc its name, +0x10 bits 0-14 the frame count, 15-16 two flags, 17-21 and 22-24 codes
  from 0xa2db40 / 0xa2dba0, 25-28 a count (0xf when negative). Built blocks are separate allocations, not one blob.
- Key sizes. v3: 16-byte keys {time, value, tangent in, tangent out}, count = the descriptor. v4/v5: count = bits 0-15,
  bytes per key {4, 6, 8} by bits 16-17. v6+: count = bits 0-15, type = bits 16-20, bytes per key 2 (types 0, 4, 0xc),
  6 (1, 5, 0xd), 8 (2, 6, 0xe, 0x11), 4 (0x10), 10 (0x12), else 0; bit 21 is Proxy4's slot 53 flag.
- v4 keys (Proxy2, AN-1b; `src/sg/cSharedChannelCubicKeysConstProxy2.h`). Descriptor: count bits 0-15, size index bits
  16-17 (0, 1, 2: 4, 6, 8 bytes; 3: stride 0, nothing decoded), scale index bits 18-20 (0: 2^-7, 1: 2^-11, 2: 2^-8, 3:
  2^-13, 4: 2^-4; 5-7: no scale, nothing decoded). Every key's first dword: time = bits 0-14, value = bits 15-31 signed
  times the scale. Tangents are int16 times 2^-5: 6-byte keys one at +4 (in and out); 8-byte keys in at +4, out at +6;
  4-byte keys derive them, (V(i) - V(i - 1)) * 0x3cf5c290 (0xe681f4, 0.03 plus one ulp), in = key i's, out = key i+1's,
  0 at the ends or with one key. Undecoded types return the index argument's bits (Evaluate: the index pointer's bits),
  ORIGINAL-BUG. Evaluate (slot 56) reads the descriptor before its slot 50 (FindKey) call and the key pointer after; the
  4-byte case reads the descriptor again for its end tests; Hermite with a = 2v0 - 2v1 + m0 + m1, b = 3v1 - 3v0 - 2m0 -
  m1. Slots 46, 47, 50, 52 (and 18) are one body with Proxy3 (v5).
- v5 keys (Proxy3, AN-1c; `src/sg/cSharedChannelCubicKeysConstProxy3.h`). As v4 (same descriptor, times, values,
  4-byte value differences), but the 6/8-byte tangent words are Proxy4's scale words (proxy4math::TangentScale; helpers
  0xa2c3e0 at key+4, 0xa2d9c0 at key+6, ecx = the key) times the span of key times: in = scale(i) * (t(i) - t(i-1)),
  out = scale(i) * (t(i+1) - t(i)) (6-byte keys +4 both ways, 8-byte keys out at +6). The x87 rounds that product once by
  its rounding control (the test runs every RC). In: 0 at i == 0 or the descriptor's low word 1; out: 0 at i == count-1
  or count 1 (edge tests re-read the descriptor). Evaluate (0xa2b920): before the first key the first value (*index 0),
  from the last key (signed compare) the last value (*index last), both false; between, u = (time-t0)/(t1-t0) (0 when
  t1 <= t0), result v0 when u == 0 else Hermite. ORIGINAL-BUG: undecoded scales (5-7) use the time / u as the values,
  undecoded types use u as both tangents; GetKey / KeyTangentIn / Out return the index's bits for undecoded types.
  Slot 18 (0xa2a1b0, shared with Proxy2): other's slot 5 object must be this's slot 15 target (+0x24), agree on slot 0
  or else slot 4, then slot 6 of the target's slot 4 object gets (time, arg2, other, this); receivers unidentified.
- The 0x18 element's flags word (+0x10): bits 0-14 the duration (slot 26), 15 slot 27, 16 slot 28, 17-21 slot 16's
  table index, 22-24 slot 15's, 25-28 slot 24 (0xf = -1), 29-31 the component count. In game (argclass run5, slot 15)
  the elements are contiguous at 0x18 and each +4 is the cAnimResourceConst.
- Proxy4 slot 48 (0xa31ed0) is key `index` minus key `index - 1` by type (0xa2dd20, fastcall: type in cl, the
  component in edx): int16 keys times 2^-7 (type 0), 2^-10 (4), 2^-12 (0xc); float keys (0x10); packed keys (1, 5, 0xd:
  a 15-bit value in a 6-byte key; 2, 6, 0xe: 15 bits in 8; 0x11: 16 bits in 8; 0x12: 16 bits in 10) as the raw
  difference times the current key's scale word (2^(bits 10-14) * 2^-21 * bits 0-9 * 2^-10, negative if bit 15). 0 for
  index 0 or a count word of 1; the types without data return the index's bits as a float (ORIGINAL-BUG).
- Proxy4 key layouts (AN-1d). Times: types 0, 4, 0xc, 0x10 store none, key i is at trunc(float(i) * 33.333332 + 1/6)
  (the original chops with fistp under a saved control word); 1, 5, 0xd, 2, 6, 0xe: bits 0-14 of the key's first dword;
  0x11, 0x12: the word at +0. Values: int16 keys as above; packed 1/2: the first dword's bits 15-31 (signed) times 2^-7,
  5/6 times 2^-11, 0xd/0xe times 2^-13; 0x10: the float; 0x11, 0x12: the float at +2. The tangent-in scale word is at +4
  (1, 5, 0xd, 2, 6, 0xe) or +6 (0x11, 0x12); the tangent-out one at +4 (6-byte keys), +6 (2, 6, 0xe, 0x11), +8 (0x12).
  Note that the deltas are of the times, not the values, for the packed types (as 0xa2dd20). The decoder 0xa11620
  (fastcall-compatible: type in cl, component in edx, then index, value*, tangentIn*, tangentOut*; ret 0x10) stores in
  that order and returns the time. Slot 50 searches backward when `!(time >= t(start))` (so NaN: none, -1); slot 51
  does the same for time1, then forward from there for time2, *first before *last. All maths is SSE single: our code
  pins the inexact operations to SSE so results don't follow the caller's x87 rounding.
- Proxy4 slot 56 (0xa2e060, AN-1f) samples one time from the caller's index: FindKey (slot 50) from `*index` (only for
  types with keys); none found (or no keys) gives the first key's value through 0xa2dc00 with the type word
  `(clamped start & ~0xff) | type` (types without keys return those bits), `*index = 0`, false; at or past the last key
  that key's value (type word `type | (desc >> 26) << 8`), `*index = last`, false; else v0, or the Hermite cubic when
  the time is off the key (slot 54's arithmetic, polynomial first; 0x10 reads v1 at the right stride here), `*index`
  the key, true. The `t1 > t0` test after it can't fail (FindKey's key is the last at or before the time).
- The target item walk (slots 25 and 23, AN-1f): the element's item number (flags bits 25-28, 0xf none) counts over
  every item of every group of the owner's +0x2c (cAnimResourceConstSubobject: slot 51 the group count 0xa16530, slot
  21 group g 0xa10da0); a group is a cAnimTargetConstProxy (vtable 0xe68444: slot 36 the item count, slot 20 item i =
  +0x14 + 0x46*i, records with a vtable, class unidentified). The original re-reads the owner per group and the flags
  per item. Slot 23 tail-jumps to the item's slot 26 (its name). Slot 22 (0xa32460) is NameCrc 0xae6870 of a local
  cRZString filled by the element's slot 20 (0xa32520, the side-swapped name).
- cAnimTarget (AN-3d, `src/sg/cAnimTarget.h`): 0x54 bytes, vtable 0xe65c38, vbptr +4 (0xe65cd4, word 1 = the face at
  +0x50), refs +8, owner +0xc (an animation resource), name cRZString +0x10, kind +0x30 (1..6 valid), channel vector +0x34
  and IK chain vector +0x40 (std::vector of counted cIGZUnknown pointers; channels iid 0xfb01a840, chains 0x1d55b138),
  vtordisp +0x4c, face cIAnimTarget (iid 0xa9de45ae, 37 slots, vtable 0xe65c40). Every face body runs with this = the
  face and reaches its siblings through the vbtable, so the pseudo-code names none of those calls. A channel answers
  slots 8 SetTarget, 16 and 21 two ids, 19 its name; a chain 7 SetTarget, 26 its name, 35 an id, 48-50 tests (al).
- cAnimTargetConstProxy (AN-3d, `src/sg/cAnimTargetConstProxy.h`): 0x1c bytes, vtable 0xe68444, no virtual bases;
  +4 owner (the resource image; its vbptr at +0x1c, word 1 the face whose slot 6 the proxy's slot 6 forwards to), +8 kind
  (u16), +0xa channel count (u16), +0xc chain count (u8), +0xd nonzero: channel records are 0x18 bytes (else 0x3c),
  +0x10 the channel records, +0x14 the chain records (0x46 each: cIKChainConstProxy, ctor 0xa33020),
  +0x18 the name. The finders refetch item i through the proxy's own slot 12/13 or 20/21 for each test and for the answer;
  slot 31 is the channel count, 36 the chain count (shared bodies).
- cBlendInterval (AN-3e, `src/sg/cBlendInterval.h`): 0x30 bytes from its own pool (0xa1fa90; globals 0x1068260
  element size 0x30, 0x1068264 block size 0x1800, 0x1068268 block list, 0x106826c free list; blocks from
  RZMemory::Malloc), vtable 0xe66e14 (1 slot), vbptr +4 (0xe66e60: word 1 the cIGZUnknown +0x20, word 2
  the face +0x28), refs +8, mode +0xc (1 at construction), A +0x10, B +0x14, D +0x18 (floats), vtordisps +0x1c / +0x24,
  cIGZUnknown vtable 0xe66e1c at +0x20, face cIBlendInterval (iid 0x4b96aa0d, 13 slots, vtable 0xe66e2c) at +0x28 with
  its own vbptr +0x2c (0xe66e6c). The face: 0-3 / 4-7 set / get mode, A, B, D (shared bodies but slot 1), 8 IsConstant,
  9 AnyNegative, 10 Evaluate (linear ramp A to B over [0, D]), 11 Integral, 12 Solve (the time at which the integral
  from a start reaches an amount; calls its own slot 11 through the vbtable). All SSE but Solve's fld/fsub of the
  rest; the factory 0xa1fb70 answers class 0x4b96aa16. A plain `float(double)` in our code can compile to an x87 fstp
  (rounding by the x87 control word, not MXCSR): the tests run the two units' rounding apart at 53 bits.
- cBlendFunction2 (AN-3e, `src/sg/cBlendFunction2.h`, the full layout there): 0x34 bytes, vtable 0xe66d20, vbptr +4
  (0xe66db4: word 1 the cIGZUnknown +0x24, word 2 the face +0x2c), refs +8, std::vector of counted cIBlendInterval* at
  +0xc, a word +0x18, the start +0x1c, vtordisps +0x20 / +0x28, cIGZUnknown vtable 0xe66d28, face cIBlendFunction2 (iid
  0x8b969d59, 31 slots, vtable 0xe66d38) with its own vbptr +0x30 (0xe66dc0). A curve of pieces, modes 0 fade in, 1
  hold, 2 fade out, 3 overlap (half on each side), 4 / 5 explicit fade out / in. Every body reaches its pieces through
  its own slots 30 (count) and 27 (piece i) via the vbtable, re-read per call; slot 2 builds the five pieces from 13
  parameters; 15/16 fade lengths, 12/13 fade edges, 14 length, 19 Evaluate, 24 Integral, 25 Solve. Hazards of the
  original (reproduced): Erase and Insert don't check the index; Clear with a count of exactly 0x80000000 erases at
  0x7fffffff. Solve hands the piece's Solve its own argument word for t as the time slot, not `at`.
- cSharedChannelCubicKeys (non-const, AN-1h; `src/sg/cSharedChannelCubicKeys.h`, layout in row AN-1h). Every face 2 body
  calls its siblings through the face reached from the vbtable (`face - 0x98 + vbtable[2]`), so Ghidra's typed `this`
  names none of those calls. The target is face 2 slot 15 (cSharedChannel's target), its component count its slot 3,
  its handler its slot 4 (slots 14, 17, 18 forward to the handler's slots 7, 5, 6). Slot 50 (FindKey) clamps the hint
  to the last key, goes forward while the next key's time is not past (unordered = past), else backward to the first
  key at or before; NaN time: -1. So the `t1 > t0` tests of slots 56 and 55 can't fail with the class's own slot 50
  (tested with a slot 50 answering steps). Slot 41 (0x9e3690, Optimize(dropFlat, resample, source)): with a source,
  each source key's in and out are re-evaluated at its in/out times through slot 56 and written back (source slots 36,
  38), then the primary slot 3 (MergeSteps, 0x9e4710) merges the source; resample (more than 2 keys) works in 30 fps
  frames: frame = int(t * 30 / 1000), frame time = int(f * 33.333332 + 1/6); only when frames > 3 and keys >= frames
  * 0.33; one key per frame (tangents the differences), the vector reserved at capacity / 0.33, slot 43 refits every
  third, two of every three dropped; then flag +0x89 cleared and the source merged again. dropFlat removes keys equal to
  the previous with zero tangents. All maths is SSE single except the int64 conversions of the 0.33 products.

**Interface chains.** Each is a vtable family with few bodies:
- cIChannelType > F1..F4, XYZ, Q (about 900 B each); cIChannelStrategy > Q, XYZ. The six types (lane 261117m,
  `src/sg/cChannelType.h`): heap singletons (`Instance` builds on first use, keeps the interface part in a global cell
  0x10f5b60..0x10f5b88); F1-F4 0x28 B, XYZ (on F3) and Q (on F4) 0x2c B. +0 primary vtable (deleting dtor, SetStrategy
  0x9dc390), +4 vbptr (words: 1 persist face, 2 type face, 3 the cIChannelTypeF<n> part, 4 the XYZ/Q part), +8 refcount,
  +0xc strategy (from the framework's GetClassObject(clsid, iid 0xdb0170e7)), +0x10/+0x18 vtordisps, +0x14 persist face,
  +0x1c type face (slot 0 component count, 1 Count = slot 0, 2 ByteSize = slot 1 times 4). The +0x20/+0x24/+0x28 words
  are the interface parts' vbptrs; the parts' vbtables resolve their faces to +0x14 and +0x1c, so the parts' face vtables
  the constructor writes there are overwritten by the class's own before anything reads them (dead stores the original
  makes too; mutants of them survive as equivalent).
- cChannelData (lane 261117o, `src/sg/cChannelData.h`, 0x2c B from its own pool 0x9e0bb0/0x9e0c30): +0xc the type's
  type face (counted through its unknown), +0x10 the values (new[]), +0x14 the flag byte, +0x1c persist face, +0x24
  data face (slots 0 SetType, 1/7 the values to write/read, 2 SetValue, 3 SetValues, 4 SetFlag, 5 the type, 6 GetValue,
  8 the flag). Slots 1, 5, 7, 8, AddRef, Release and SetFlag stay the image's (bodies shared with other classes).
- The strategies (lane 261117o, `src/sg/cChannelStrategy.h`): stateless heap singletons (cells 0x10f5b98 base, 0x10f5b9c
  XYZ), base 0x20 B, XYZ 0x28 B; strategy face slots 0 Blend, 1 BlendNormalized, 2 Blend2, 3 Negate, 4 Clear, 5
  shared_vf_18a5a0, 6 ApplyKeys (keys slots 56/27), 7 a forward to the free evaluator ZeroKeyRange 0x9de9b0 (lane 261118c, `src/sg/cChannelStrategy.h`: a cubic keys curve cut to zero between two times, per component; a set low byte of its fifth argument refuses an empty range). They
  never read `this`. The blends' NaN results follow SSE operand order, which in Blend2 differs between the compiler's
  passes (16 apart from dst: b*wb + wa*a; blocks of 4: first wb*b + wa*a, the rest wa*a + wb*b; single values wb*b +
  wa*a): ours spells each pass out.
- cChannelStrategyQ (lane 261117r, `src/sg/cChannelStrategyQ.h`): singleton in cell 0x10f5ba0, 0x28 B: +0 vtable
  0xe62c48, +4 vbptr 0xe62c80 {-4, 0x10, 0x18, 0x20} (unknown face +0x14, strategy face +0x1c, the cIChannelStrategyQ
  part +0x24), +8 refcount, +0xc mode byte (read by key slots 5 and 6 at face - 0x10: non-zero takes one key set from
  keys slot 56 at the frame time, zero the two keys around the time from slot 54 and a slerp at the clamped fraction),
  +0x20/+0x24 the parts' vbptrs 0xe62c90 / 0xe62c98. Its constructor writes everything itself (no base constructor);
  the parts' face stores of the most-derived call are overwritten by the class's own vtables (dead, kept). Unlike the
  base strategies it reads `this` (the mode byte). Slot 5 keeps a 0x68-byte cache per channel (`QKeyCache`: each key's
  radian angles, half-angle sines and cosines, quaternion; only changed angles get a new fsincos). Both key slots run
  toward zero (control word | 0xc00) with the x87's fsincos (`SinCos87`); Blend uses the image's libm acos/sin/cos on
  doubles; BlendNormalized ignores its normalize flag; Blend2 reads its values through slot 6 (Value, st0).
- cChannelUber > Attribute, Q, XYZ; cChannelUberOutlet (with cExtension) > Attribute, Q, XYZ.
  Layout in `src/sg/AnimChannels.h` (lane 261117s): the base has ref28_ (+0x28, a cChannelData typed F1: the weight
  curve), a rigid transform at +0x6c (the placement's own part), the scale terms f9c_/fa0_/fa4_ (1, -1, 1) and i94_/i98_
  (component indices, 3 = none, i98_ 4 = all); Q adds refC4_ (typed Q) and ref150_, XYZ refC4_ (typed XYZ) and
  position_ +0xc8, Attribute no data. Each subclass has its own pool (operator new) over RZMemory blocks: cells 0x1064be8
  (Q), 0x1064ed8 (XYZ), 0x10651c8 (Attribute), dead-object free lists 0x1064bf4 / 0x1064ee4 / 0x10651d4. The position
  sampler 0x9effc0 is mixed SSE / x87: three x87 operations (the angle sum, the scale's fdiv by a float and fsub 1.0),
  the rest SSE in the source's operand order; it reads the context's key for ref4c_ without a null check (the original
  crashes on a null context there). The rotation sampler 0x9ef110 (lane 261118c, `src/sg/cChannelUberSamplerQ.cpp`) shares the held-reference and x87 helpers in `src/sg/cChannelUberSampling.h`; its mode 2 rebuilds quatFC_ from SinCos87 half angles of the angles that changed, modes 4/6 blend quat140_ toward the bone with QuatSlerp4.
- cChannelUberOutlet (lane 261117q) has a 0xe0-byte nonvirtual part. The extension's vbptr at +4
  resolves its extension, unknown and outlet faces through entries 1, 2 and 3. Base outlet bodies
  take the adjusted +0xec face. The vectors at +0x50 and +0xd0 contain 0x38-byte records for
  weighted and additive samples. Each has the Uber pointer at +0, unsigned layer at +4, weight at
  +8, quaternion at +0xc, translation at +0x1c and attribute payload at +0x28. Insertion leaves
  the attribute payload for the sampler. The layer totals and scales are nine floats each at
  +0x5c and +0x80. The owner query for cITransformNode writes the borrowed target at +0x44.
- cChannelUberOutletQ extends the nonvirtual part with a raw flag byte at +0xe0 and a four-float
  rotation at +0xe4. Its complete object is 0x11c bytes. The outlet interface moves to +0x100 and
  the quaternion interface is at +0x10c (main vbtable entry 4). Q slot 1 takes time followed by a
  16-byte quaternion output, and the update slot forwards the successful output to the target's
  SetRotation (slot 65). Layer arithmetic is scalar SSE with sampled weights returned in x87.
- cChannelUberOutletXYZ (lane 261118d, `src/sg/cChannelUberOutletXYZ.cpp`) adds a three-float position at +0xe0; the
  complete object is 0x114 bytes (vbtable entries 1-4 at +0x110, +0xf0, +0xf8, +0x104). Its sampler 0x9ed2d0 is Q's
  without the special-first branch: weights over 0.00075 summed, the position words blended, scaled by 1/total, then
  the additive records on top. Apply 0x9ed200 hands a successful sample to the target's SetTranslation (slot 64).
- cChannelUberOutletAttribute (lane 261118d, `src/sg/cChannelUberOutletAttribute.h` has the layout) adds an attribute
  id, two names (attribute and scope, "*" any), a component count (1-4), the last value, a receiver (the owner's
  0x4512dd13 interface) and a vector of the receiver's matching entry indices; complete object 0x160. Its sampler
  0x9edf90 blends the records' attribute words over componentCount floats (a count above 4 reads on into the next
  record, as the image does). Apply 0x9edd00 samples into value and sends it to every target through receiver slot 7
  (attribute id, entry, event) as the image's cScalarEvent<float> / cVectorEvent<cVector<n>> for the count; the event
  vtables are the image's (0xdb07f4, 0xdb2bc8, 0xdb5e70, 0xdb07d4). Bind 0x9ee500 (fills receiver and targets from
  the owner on event 0xe9dd42cf) and SetOwner 0x9ee9a0 are still the image's: they need the 0x4512dd13 interface
  (slot 51 entry iterator) and the owner event-registration service 0x14323f mapped first.
- cChannelFunction > cChannelFunctionHair, nTSSG::cChannelFunction.
- cChannelFunctionHair (lane 261118a, `src/sg/cChannelFunctionHair.h` has the layout). Lifetime, pool, factory, QI,
  Init, Detach and primary slots 1-4 are verified (slots 3 SpringAxis and 4 Integrate by lane 261118e, tests in
  `tests/anim_channels_hair_spring.cpp`; their operation lists are the comments in `src/sg/cChannelFunctionHair.cpp`).
  The update 0x9f1170 (4,306 B, cIChannelFunction face slot 2, `this` = object + 0xa0, argument the time in ms, `ret 4`)
  is lane 261118g's: `src/sg/cChannelFunctionHairUpdate.cpp` (its operations, in the image's order and operand order),
  tests `tests/anim_channels_function_hair_update.cpp` (shared environment helpers `tests/anim_channels_hair_fixture.h`).
  Checked against the disassembly; in short, by object offset:
  | step | what |
  | --- | --- |
  | 1 | dt = time - +0xc (int). A plain `ret 4` (no tail) when 1.0f > float(dt) and (int)+0xc > (int)0x80000100 (the "not started" marker). |
  | 2 | Only the tail unless +0x20, +0x18 and +0x1c are all set. |
  | 3 | active = !settings slot 19 (al); with +0x74 (read after slot 19), its slot 10 (st0, stored as a float) > 1.25 clears it. |
  | 4 | First update (+0xc, read again, is the marker) and active: +0x28..+0x43 = +0x24's slot 54 answer (it fills a buffer argument and answers a pointer). If +0x18's slot 5 answers non-null: +0x20's slot 53 position (12 B), slot 5 again, its +0xc8..+0xd0; else if slot 4 does: +0x20's slot 53 answer's +0xc (16 B), slot 4 again, its +0xc8..+0xd4. Then the tail. The second answers are not checked for null. |
  | 5 | Otherwise: the old transform and velocities kept; dts = float(dt) * 0.001, 1 / dts; the new +0x28 from slot 54; Invert(old), new Compose it: +0x44 = translation / dts; +0x50 = 0 when w <= -1 or w >= 1 (NaN goes on), else axis * (2 acos(w) / dts) / |axis| (libm acos and sqrt in double). |
  | 6 | Accelerations (new - old) / dts. Settings slot 12 (placement: translation, quaternion) and 15 (anchor): pivot = placement with translation + QuatRotate(anchor, placement q); its Invert. pivot x angular acceleration, plus w x (w x pivot) * 1.5 with +0x50 read again, rotated into the pivot frame, negated. |
  | 7 | Settings slot 10: the mode. The angular acceleration's x / y / z negated when (pivot - placement) . placement over the other two axes > -0.0001; rotated. Slot 16, then the spring -[0x1065524] * +0x5c; slot 17, then the damping -[0x1065528] * +0x68; mode 1 scales them by [0x106552c] / [0x1065524] and [0x1065530] / [0x1065528]. Slot 11 (st0, the mass): force = (damping + spring) * float(x87 1 / mass). |
  | 8 | With +0x78 (read after slot 11), per axis: +0x88[k] += float(dt) / [0x1065534 + 4k]; while >= 1: -1, +0x7c[k] + 1 (never ends for an infinite phase or one of 2^24 or more: ORIGINAL-BUG). Slot 8 (+0x7c[k], the phase, [0x1065540 + 4k], [0x1065558], the word [0x106555c]) answers st0, stored as a float. Then the current +0x28's Invert's quaternion PreMultiplyNormalised by the pivot's inverse, and QuatRotate of [0x106554c..0x1065554] + the samples. |
  | 9 | Mode 1: acceleration = (inertia + noise) + force; primary slot 4 (Integrate, point 1); zero when inactive; +0x18's slot 5 answer's +0xc8..+0xd0 = placement + it. Modes 0 and 2: 8 * (anchor x inertia) + the rotated angular term + 8 * (anchor x noise) + force; slot 4 (point = the mode); zero when inactive; x87 fsincos of each half angle to a quaternion, QuatMultiply(placement q, it) into +0x18's slot 4 answer's +0xc8..+0xd4. Other modes: the tail. |
  | tail | 0x2b6b80 (10 B, the image's: `original_calls`) on object + 0x28 with the time: +0xc = time. |
  The pointer members' classes are unknown (argclass: no recorded case of any hair function in run5-all, the hair never
  ran there; typeflow derives none): +0x18 is cChannelFunction's link, +0x20 / +0x24 the owner's slot 52 objects,
  +0x74 / +0x78 held through their vbptrs; the update calls their slots raw (`// receiver:` comments).
- cISharedChannel > cSharedChannel > FunctionHair, UniformFrames, nTSSG::cSharedChannelFunction.
- cActiveAnim > Attribute, Camera; cActiveAnimEvent, Loco, Skeletal; cActiveAnimIK > LookAt > LookAtDog.
- cIKStrategy > 7DOF, LookAt, LookAtDog. 0xa021a3 (LookAt, 10,313 B) and 0xa063b3 (LookAtDog, 10,142 B) are near-copies,
  as are their classes. Lane 261124h shares the two Advance bodies as `cActiveAnimLookAt::AdvanceAlong<Axes>`
  (`src/sg/cActiveAnimLookAtAdvance.cpp`), SimAxes for the sim and PetAxes for the dog. The dog's differences, each a
  trait:
  - a repeat call at the last look's tick returns at once unless the skeleton's tick (the list's slot 10, then its
    slot 84) is that tick too;
  - forward is +y and up is +z;
  - the body yaw comes from the look point turned (not moved) into the owner's frame, `atan2(-x, y)`;
  - the body turn stays 10 degrees inside the yaw and never goes past straight ahead;
  - no turn share comes off the target's angles;
  - the angles go through LookAngles and the limits' frame helpers 0xa08bd0 / 0xa08c00, which map (x, y, z) to
    (-x, z, y);
  - the two parent words (slot 32) are asked target first;
  - the wanted rotation's last products take z's sine or cosine first, which only a NaN's sign shows.

  `tests/anim_active_lookat_advance.cpp` runs both through one fixture (the dog: 60000 seeds).
- cChoreoRequest > Anim (> LookAt, FromCamera), Loco; cChoreoHandler > Anim, Event, IK, Loco.
  cChoreoRequestAnim (lane 261124s, `src/sg/cChoreoRequestAnim.h`, 0x10c bytes): the base's members to +0xc8, then the
  targets (+0xc8, a vector of counted cIGZUnknown pointers), their transforms (+0xd4, a vector of 7-float rigid
  transforms; identity for a null one), +0xe0 a word, +0xe4 the hold flag, +0xe8 the phase; vtordisp +0xec, virtual
  cIGZUnknown +0xf0, cIChoreoRequest +0xf8 (vbptr +0xfc), cIChoreoRequestAnim +0x104 (vbptr +0x108, iid 0xc9de69ad,
  11 slots); vbtable words {-4, 0xec, 0xf4, 0x100}. Stream version 2 adds the phase. nTSSG::cChoreoRequestAnimFromCamera
  (`src/sg/cChoreoRequestAnimFromCamera.h`, 0x110 bytes) adds only the marker interface's vbptr at +0x10c (iid
  0xa9d81ba1, no slots; vbtable word 4 = 0x108); its Update places the clip time from the progress (the source's when
  there is one) times the clip length, or progress 1 and time 0 when the length is 0 or less (a NaN length takes the
  clip path), then runs the base cChoreoRequest::Update (not cChoreoRequestAnim's).
- cPathStrategy > Cubic (> InPlace, Linear); cPathData Cubic, Linear.
  cPathStrategy (lane 261119d, `src/sg/cPathStrategy.h`): +0 primary vtable 0xe67dc0 (slot 0 deleting dtor, 1/2
  Start/EndDirection), +4 vbptr (words 1 and 2: the cIGZUnknown at +0x10, vtordisp at +0xc = word - 0xc; the face
  cIPathStrategy at +0x18, vtordisp at +0x14 = word - 0x14), +8 refcount. The face's bodies reach the face again
  through the vbptr at face - 0x14 (word 2). QI 0xa28530: iid 1 word 1, 0xbc1e2fea word 2, a null out pointer or any
  other iid false; null when the unknown is at 0x10; AddRef through word 1. Position (face 1): the path's waypoint
  before t (cIPath 14), -1 the first position, at or past the last the last's, else the waypoint's item before t
  (cIWayPoint 14 and 12, every negative index 0), its start (cIPathData 5, x87) and fraction at t - start (8, x87),
  then the kind's face slot 5. Direction (face 2) at or below the margin 0xda74e0 (0.0001f) StartDirection, at or past
  the last time (cIPath 22) less the margin EndDirection, else the kind's slot 6 (only -1 clamped). Heading (3):
  atan2(-x, y) of Direction (the CRT's 0x831270 on the x87). Curvature (4): 0 at the ends, else the kind's slot 8,
  negated when second.y * dir.x - dir.y * second.x < 0. Start/EndDirection: the first non-zero step from the first
  (last) position, squares summed y, x, z.
  The 0x24-byte kinds Linear (iid/global 0x10f5d04) and InPlace (0x10f5d0c): singletons made by GetInstance (new 0x24,
  Construct(1)), Create answers its word 1; +4 vbptr, +0x1c the face interface's vbptr, +0x20 the kind interface's;
  the kind's QI answers its own iid with word 3, any other through 0xa28530. Their slots 7 and 8 (0x9f3420,
  0x9f36e0, one body each for both kinds) zero the output when the item's path (cIPathData 4, asked twice, then
  cIWayPoint 7) has two waypoints or more. Linear Position: the waypoint's position (cIWayPoint 8) lerped towards the
  next by `along`; Direction: the unit step from waypoint i (clamped to count - 2) to i + 1, false for a zero step.
  InPlace: the first position; the unit step from 0 to 1. Prepare (slot 0, both kinds): unless prepared (cIPath 24),
  per waypoint: the first item queried for cIPathData (iid 0x1c38b79b) or every item removed, else one made through the
  framework (clsid 0x1c38b7a0) and added; Linear sets the waypoint's time to the running length, InPlace does not; the
  data's start, cleared, the point (0, 0), and (length, 1) for the segment to the next waypoint (sqrtsd narrowed by
  cvtsd2ss: MXCSR's rounding, squares summed y, x, z).
  Cubic (lane 261119f, `src/sg/cPathStrategyCubic.h`): 0x30 bytes, global 0x10f5d08, class id 0xbc27c513, kind iid
  0x7c27c50d. +0 vtable 0xe646ac, +4 vbptr (vbtable 0xe646f0: word 1 the cIGZUnknown at +0x1c, vtable 0xe646bc,
  vtordisp at +0x18 = word - 0x18; word 2 the face at +0x24, vtable 0xe646cc, vtordisp at +0x20 = word - 0x20), +8
  refcount, +0xc `vector<ref cIWayPoint face>` (Prepare's scratch list; Destruct clears it, zeroes the global, then
  frees it), +0x28 the face interface's vbptr 0xe64700, +0x2c the kind interface's 0xe64708. Its own QI 0x9f4390 (behind
  the thunk 0x9f437d) answers the kind iid with word 3 (null when the unknown is at 0x1c), AddRef through word 1, any
  other iid through the base's 0xa28530. Slots 5-8 do not share Linear's bodies: each queries the item (its cIGZUnknown
  through the item's vbtable word 1) for cIPathDataCubic (0xbc38d2c6; the ref released at the end, also on a throw),
  false for no item or no answer, then reads each axis's record c0..c3 through the data's slot 1 GetControl(out, axis):
  axis 0's from the caller's buffer (its return ignored), axes 1 and 2 through the returned pointer; out[k] is stored
  before the next call. Position the cubic (c3 t^3 + c2 t^2) + c1 t + c0, Direction (3 c3 t^2 + 2 c2 t) + c1, slot 7 6
  c3 t + 2 c2 (single precision, SSE), slot 8 the planar curvature |y'' x' - y' x''| / (y'^2 + x'^2)^1.5 in double
  (pow), 0 unless the speed is > 0 (NaN or zero: 0), capped at FLT_MAX (the double 0xe64718), narrowed by cvtsd2ss.
  Prepare (slot 0, 0x9f4400 behind the thunk 0x9f43ea, 2,907 B; ported by lane 261119i, `src/sg/cPathStrategyCubicPrepare.cpp`),
  read from the disassembly:
  nothing for a null path, a prepared one (cIPath 24) or no waypoints (cIPath 16 zero; a negative count goes on: no
  inner waypoints, no items removed, n - 1 wraps for INT32_MIN, and the segments are the 6 end waypoints' 3). Clears the scratch vector, then
  fills it with n + 6 new waypoints (framework slot 3, clsid 0xdc1d30cb; each given a position by cIWayPoint 1 and
  pushed, AddRef'd, through 0x245830 when full): three at waypoint 0's position (cIPath 9 into a buffer), one per
  waypoint i at cIPath 9(i), three at waypoint n-1's. Removes every item of each path waypoint (while cIWayPoint 15 is
  non-zero, cIWayPoint 6(0); the waypoint asked again through cIPath 8 each time), reads waypoint 0's position (cIWayPoint
  8) as `prev`, zeroes the chord sum C and the arc sum A. Then for each of the n + 3 segments s (scratch s..s+3, P0..P3):
  a cPathDataCubic from the framework (clsid 0x5c38d2d4, iid 0xbc38d2c6); per axis, row j of the uniform cubic B-spline
  basis (rows at 0xe64660 (1, 4, 1, 0), 0xe64650 (-3, 0, 3, 0), 0xe64640 (3, -6, 3, 0), 0xe64630 (-1, 3, -3, 1)) dotted
  with the four positions (each re-read through cIWayPoint 8, summed m1 p1 + m0 p0, + m2 p2, + m3 p3), the four times
  1/6 (mulps 0xe64720), SetControl(axis, c); the data face's set start (A) and clear. Chord length L = |P1-P0| + |P2-P1|
  + |P3-P2| (each sqrtsd of y^2 + x^2 + z^2, narrowed), steps = trunc(L / 0.03f). Own Position(data, 0) as `last`, the
  point (0, 0). With steps > 0: dt = 1 / steps, t = 0, arc = 0, next mark 0.01f; loop (at least once, then while 1 > t; minss keeps
  a NaN t + dt, which ends it): tn = min(1, t + dt),
  Position(data, tn) as cur, d = |cur - last|; if d >= 0.005f halve dt and retry; else for every mark m <= arc + d,
  along = (m - arc) / d * dt + t, the point (m, along) when 1 > along, m += 0.01f; then last = cur, t = tn, arc += d, dt
  back to 1 / steps. With no steps arc = |P2 - P1|. The point (arc, 1); A += arc. The path's waypoint max(0, s - 3)
  (s < 4: 0) gets the data (cIWayPoint 5), its position read, C += |pos - prevPos|, its time set to C (cIWayPoint 3),
  prevPos = pos. Afterwards the scratch vector cleared, waypoint 0's time 0, waypoint n-1's A, and each inner waypoint
  i's time (cIWayPoint 10, x87) * A / C on the x87 (fmul, fdiv, fstp float), set again.
- cEventHandler > the custom handlers (cCustomEventHandler, 2, Cinematics, Reach).
- cIEventKey > cEventKey; cIEventKeyList > cEventKeyList (lane 261118k, `src/sg/cEventKey.h`, `src/sg/cEventKeyList.h`).
  Both are virtual-base COM objects: +0 primary vtable, +4 vbptr (word 1: the face), +8 refcount, the face at the end
  after its vtordisp. cEventKey 0x3c B: +0xc float time, +0x10 int32 value, +0x14 cRZString name (0x20 B), +0x34
  vtordisp, +0x38 face (vtable 0xe62db4, 15 slots); type id from the class, version 5. Objects come from a fixed-size
  pool (0x9e13f0 / 0x9e1470; element size, block size, block list and free list at 0x10632b8..0x10632c4; blocks of
  block size + 8 from RZMemory::Malloc, never freed). cEventKeyList 0x20 B: +0xc a vector of counted cIGZUnknown
  pointers (the keys' faces), +0x18 vtordisp, +0x1c face (vtable 0xe62e54, 14 slots; GetAt 6/7 and Count 13 shared with
  other classes); type id 0x9b427bf9, version 1; heap (sized delete 0x20). Keys' text properties (`key=value` segments,
  separator 10 for keys; 0 reads NUL-separated segments to a double NUL) are 0xaf46e0 / 0xaf4900
  (`src/sg/EventKeyText.h`). cEventKeyConst (0xe B, in the key image) clones to a pooled cEventKey (slot 6).
- cIEventChannel > cEventChannel (lane 261118l, `src/sg/cEventChannel.h`): a cEventKeyList (+0 to +0x18) with three
  faces, 0x34 B, heap (sized delete 0x34; factory 0x9e2520 answers the channel face). +0 primary vtable 0xe62f18 (slots
  0 deleting dtor, 1 PushBack, 2 Insert), +4 vbptr to 0xe62fe0 {-4, 0x2c list face, 0x1c persist face, 0x24 channel
  face}, +0xc the key list's vector, +0x18 owner (GetOwner slot 17, SetOwner 16), +0x1c/+0x24/+0x2c vtordisps, +0x20
  persist face 0xe62f28 (QI, Read, GetTypeInfo, Write, slot 6 the owner chain's root), +0x28 channel face 0xe62f48 (8
  AddKey by time, 14/15 the persist face, 18 FirstAfter, 19 FirstAtOrAfter, 20-22 FindValue / by a property's text
  (_stricmp) / number (atoi)), +0x30 list face 0xe62fa8 (its slot 8: `sub ecx,[ecx-4]; sub ecx,8` into AddKey). Type
  id 0xbb426c5d, version 1, record name "cEventChannel". The channel slot 0 and slots 1/2 thunks also `sub ecx,8`.
  cEventChannelConstProxy (8 B, `src/sg/cEventChannelConstProxy.h`, a real class on cIEventChannel since lane 261215x,
  embedded in the key image header at +0xc): vtable 0xe67f50 (24 slots), +4 owner; Count = the u16 at +4 of
  [owner+0x44], GetAt = the 14-byte cEventKeyConst records from [owner+0x4c] (index not checked); the same
  searches as the channel's (shared templates in `event_channel`).
- cIKChain (lane 261118n, `src/sg/cIKChain.h`; fields in `src/sg/IKFields.h`): 0x170 B, heap (factory 0x9e7de0 answers
  the face; sized delete 0x170). +0 primary vtable 0xe63764 (slot 0 deleting dtor), +4 vbptr (vbtable 0xe63838, word 1
  0x168), +8 count, +0xc weak owner (slot 7 sets it; slot 6 passes to its slot 6), +0x10 counted R (its face at R + 4 +
  its vbtable word 1), +0x14 nine cRZString names of 0x20 (1/2, 3/4 and 5/6 a name and its side-swapped form, 7, 8, 9),
  +0x134 a vector of counted cIKTarget faces (never null when added through slot 21), +0x140 W0..W9 (CRCs: W0/W1 names
  1/2, W2/W4 3/4, W3/W5 5/6, W6 name 7 (FindTagged's tag 0xfb5b3383), W7/W8 name 8 and its swapped form (W7 also a
  flag for slots 49 and 50), W9 name 9 (tag 0xe9c7f1ad)), +0x168 vtordisp, +0x16c face
  (vtable 0xe6376c, 51 slots; 35..44 `shared_vf`, 25 a fold). Type id from the class, version 8 (below 8: names 8 and 9
  and W7/W8 not in the stream). The destructor loops RemoveAt(0) while Count() is not 0; RemoveAt calls the first
  target's slot 7 without a null check and reads the end once, after it (ORIGINAL-BUG noted in the source). cIKTarget
  and the two const proxies: their headers.
- cLocoCycle's update (lane 261119h; layout in `src/sg/cLocoCycle.h`, the update in `src/sg/cLocoCycleUpdate.cpp`): the
  members it reads as floats are +0x1c fade length, +0x20 begin and +0x24 end time, +0x28 / +0x2c PlayAnimation's a6 /
  a7, +0x3c a weight scale, +0x40 / +0x44 the speeds before and after a speed change at +0x48 (its phases +0x4c / +0x50,
  its period +0x58), +0x5c / +0x60 the rates of that change and +0x64 its length, +0x68 a14; +0x30 a word (a12), +0x54
  the flags byte (a11), +0x55 the byte face slot 58 answers. +0x8c / +0x90 are its in- and out-weights (written each
  update), +0x88 a deadline (0x7fffff00 none; filled from the first instance's face slot 36 in timed mode). The four
  instances are animation instances: the main pair (+0x6c ref0c's, +0x70 ref10's) and the side pair (+0x74 ref14's from
  the first, +0x78 ref18's from the second). Slots the update calls: the set (primary 8, 9, 11, 12 told; 22 mode, 24 /
  27 rates, 29 a word, 38 (1, turn) the turn allowed; its face 35 / 37 times, 43 a9, 44 weight, 49 speed factor, 60
  stay, 62 time), the target's slot 67, each animation's 36 (period), 38 (kind), 39 (position), 45 (turn), +0x7c's and
  an inner cycle's 49 / 50 (weights), its own face's 35 (Innermost) and 58, each instance's primary 3, 4, 9 and face 2,
  6, 8, 11, 15, 19, 26, 28, 35, 36, 38, 40, 46, 47.
- cAnimResource (lane 261120b; `src/sg/cAnimResource.h`, `cAnimResourceLife.cpp`, `cAnimResourceSlots.cpp`,
  `cAnimResourcePersist.cpp`): 0xd4 B. +0 primary vtable 0xe65e8c, +4 cGZPersistResource's part, +0x1c vbptr, +0x20
  cSGResource's part, +0x2c flags (bits 0 and 1 the face's flag slots), +0x30 a held object (released through its
  virtual base), +0x34 a word, +0x38 a counted object (Write writes its slot-15 answer, 0 without one), +0x3c name and +0x5c event text
  (cRZString; the event text holds `key=value` pairs the face edits), floats +0x7c..+0xa4 (+0xa0 1.0, +0xa4 -1.0 at
  construction) with words at +0x84 (a mode) and +0xa8, bytes +0xac / +0xad (booleans), +0xb0 the target vector
  (begin/end/capacity), +0xbc a byte (1). Then the vtordisp +0xc0, the secondary (persist) +0xc4 (vtable 0xe65ec4: 3
  Read, 4 GetTypeInfo, 5 Write), the face's vtordisp +0xc8 and the face +0xcc (vtable 0xe65f2c, 62 slots, its own
  vbptr +0xd0). The factory returns the secondary. Type id 0xfb00791d, version 0x1d. Read remaps +0x84 below version
  0x1d (11-29 up 0x59, 30 and up 0xaa; below 0x1a, 2 becomes 100) and reads +0x90 from 0x1b, +0x94 from 0x1c; Write
  writes the fields through the face's getters (slot order, not field order: 45 before 44) and the targets with writer
  slot 27, not 26. RemoveTarget 0xa0fb40 tells the target it has no owner (its slot 7) before erasing (index unchecked); the destructor
  removes target 0 until the vector is empty.
- cAnimScene (lane 261120c, `src/sg/cAnimScene.h`): 0x6c B, the A2 layout. +0x2c a vector of 0xa4-byte events (+0 time
  f32, then five cRZStrings of 0x20: anim +4, object +0x24, parent +0x44, bone +0x64, other +0x84; Ghidra struct
  cAnimSceneEvent), kept sorted by time (AddEvent inserts before the trailing later times), +0x38 the name (cRZString,
  stream version 4), +0x5c the persist base (vtable 0xe668e8), +0x64 the face (0xe66950, 12 slots, vtordisp thunks).
  Type id 0x499743e5, versions 1-4. The getters ask the string's own slot 5 (ToChar), not its buffer; Count is
  (end - begin) / 0xa4 as a signed division. The event's special members and the vector helpers are the image's.
- cCinematicScene (lane 261120d, `src/sg/cCinematicScene.h`): 0x74 B, the A2 layout with a vtordisp for each virtual
  base: vbptr +0x1c (vbtable {-0x1c, 0x48, 0x50}), +0x2c a word (1 when built, stream version 2 up), +0x30 the name
  (cRZString), +0x50 `std::vector<cCinematicActor>`, +0x5c a word (0 when built), +0x60/+0x64 vtordisp and persist
  base (vtable 0xe66b00: slots 3 Read, 4 GetTypeInfo, 5 Write), +0x68/+0x6c vtordisp and face (0xe66b68, 18 slots,
  vtordisp thunks `sub ecx,[ecx-4]; jmp body`), +0x70 the face's vbptr (0xe66bbc). Type id 0x4d51f042, versions 1-4.
  The actor (0x88 B, Ghidra struct nGZSceneDBAnim::cCinematicActor): +0 SG object name, +0x20 actor name, +0x40
  render groups, +0x44/45/46 required / auto-create / auto-origin, +0x47 never written, +0x48 auto model, +0x68 auto
  anim list (the texts cRZStrings). Face slot 8 is the SG object name (key "ActorSGObjectName"), slot 9 the actor name
  ("ActorName"); Read takes the actor name first, then the required flag, then from version 3 the SG object name.
  Helpers, settled as library (MSVC STL instantiations, ours is the same `std::vector<CinematicActor>`, never hooked):
  0xa1c9e0 `vector::_Emplace_reallocate` (growth by half, max 0x1e1e1e1), 0xa1d090 `_Tidy` (destroy the range, free,
  null the three words), and the element's special members 0xa1ccb0 (copy constructor) and 0xa1d120 (destructor), which
  our CinematicActor reproduces as its implicit-shape copy and destructor.
- cTSAnimTable (lane 261120c, `src/ts/cTSAnimTable.h`): 0x14 B. +0 vtable 0xda6990 (17 slots), +4 cIGZPersistResource
  face 0xda69d8, +8 count, +0xc byte "lowercased" (LowerCaseAll sets, LoadFromFile clears), +0x10 a counted
  cITSStringSet (class 0xdb4cb0f9) made in the constructor. Table index i is the set's string (i16)i + 1; slot 16 always
  answers false (language 0; comments use -1). Slots 1, 2, 13, 14 and the face's QI/2 are shared bodies, the image's.
- cActiveAnimLoco (lane 261121g, row AN-6e; `src/sg/cActiveAnimLoco.h`): 0x114 B on cActiveAnim (+0..+0x33). +0
  primary vtable 0xe64da8 (20 slots: 0 deleting destructor 0x9f9b10, 9 ClearCycles 0x9fd970, 10 ClearSlots 0x9fd9c0,
  11-19 the cycle and slot setters), +4 vbptr (vbtable 0xe64e64: words 0xf4, 0xfc, 0x108). +0x34 the cycles,
  cActiveAnim::HeldVector of counted cILocoCycle faces (cLocoCycle clsid 0xaac27e64, iid 0xaac27e5d; each counted
  through its own virtual base; library _Tidy 0x246de0, range destroy 0x245790, insert 0x245830); +0x40 the time face
  slot 0 last saw (0x80000100 none); +0x44 the counted table FindCyclePair (slot 11) asks (its slots 5, 6, 9; face
  slot 11 nulls it before releasing); +0x48 / +0x4c -1 at construction; +0x50 20 slot values (not set by the constructor, ClearSlots zeroes them);
  +0xa0 20 counted slot objects (an EH vector-ctor array: element constructor 0x14c5b0 stores null, destructor 0x1fcd10
  is RZAutoRef::ReleaseVirtualBase; ClearSlots nulls and releases each); +0xf0 a float, 0.2f (slot 17 hands it to
  each new cycle's slot 7). Then +0xf4 vtordisp / +0xf8 cIGZUnknown (vtable 0xe64dfc), +0xfc vtordisp / +0x100 the
  cIActiveAnim face (0xe64e0c, 19 slots), +0x104 its vbptr (0xe64e74), +0x108 vtordisp / +0x10c the cIActiveAnimLoco
  part (0xe64e5c), +0x110 its vbptr (0xe64e7c: word 1 the unknown, 2 the face). The factory 0x9faad0 hands out the
  part's unknown. The destructor's unwind map has one state, to terminate: the releases are noexcept and a throw from
  its ClearChannels call (0x9fda40, called directly) is not caught. Slot 17 (0x9fd460) makes a cycle through the
  framework (GetClassObject), sets its slots 3-21 and 23-27 from 21 words and the blend, and pushes it; slot 18
  (0x9fd6b0) does the same for each slot with a value above 0 and an object, linking each to the last (cycle slot 31).
  Face slot 0 (0x9f9b80) asks every cycle's slot 0 (the target is the face's slot 13 answer's slot 10, told once if any
  byte answer is set), then clears each cycle whose weight is below 0 (comiss: a NaN is not) or that the set flags,
  unless its slot 34 keeps it; with none found by slots 36 / 37, the set's slots 13 (2) and 60 are called.
