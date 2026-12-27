# nTSSG diffusion: lane notes (LD rows: cDiffusionManager, cFloorColorGrid, cWallDiffusionManager)

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
Finished lanes' notes, verbatim, in the doc's original order; each note now under its own heading.

## LD1 notes (lane 261109f)

LD1 notes (lane 261109f, 2026-11-09). nTSSG::cDiffusionManager (src/sg/cDiffusionManager.{h,cpp},
tests/sg_diffusion_manager.cpp, db/status/cDiffusionManager.jsonl, the hook in src/hook/tables/cDiffusionManager.cpp):
the lighting manager's diffusion director. It holds one floor colour grid per level (std::vector of 0x84-byte
cFloorColorGrid, made and copied by LD2's 0x4056d0 / 0x3c42c0), the wall diffusion manager (0x60 bytes, 0x40be50, a
cRZRefCount), the world and its partitions, twelve settings and the message ids it listens to (kLevels 0x2b4d1900,
the world-loaded 0x4b3bc675, kChanged 0xeb425393).
- Shape: three vtables (the director at +0, cRZUnknown at +8, the message target at +0x10). The constructor is hooked
  (its only caller is cLightingManager::Init 0x2d98c0), so every object carries our vtables; QueryInterface is our
  override (0x2c7db0 is folded with cLightMapManager's, not hooked). Slots 8-11 are ours since row LD1b.
- Order: almost every callee is LD2's engine (0x405200-0x412600), so the class is a director over originals today:
  82 OriginalFunction sites. The test stands the whole engine in (CodePatches noting receiver and arguments), so the
  test checks this class's own logic; when LD2 replaces a callee, our call goes to ours and its stand-in must follow.
- ApplySettings calls the folded setter 0x20c6f0 (shared_vf; cGZSndSys's SetServiceID is ours and verified, but a
  different class's override), 0x4099f0, 0x229f60 and 0x239840 as originals: folded trivial setters on LD2's types,
  so status.py's "switch to it" note on 0x20c6f0 is expected until those types are ours.
- Debug switches 0x100eb20-23 and 0x10da3dc-df (TS2_OWNED_STATIC, shared with the image) choose Diffuse's and
  DiffuseUnlit's passes; the test flips them alike on both sides.
- ORIGINAL-BUGs kept: the grids are given the wall propagation steps (+0x60; +0x64 is never read); DoMessage reads a
  world-loaded message's object without a null check; ReadSettings uses its posted message even when RZMemory's
  allocation failed. GetFloorColor reads the level from position[2] as an int, unchecked against the grid count.
- Mutants: 42 by hand, all killed. Constant branches left out: Start's nothrow new failing, ReadSettings's allocation
  failing, DoMessage's null object, DiffusionRef::Assign with the object it already holds.

## LD2a notes (lane 261109i)

LD2a notes (lane 261109i, 2026-11-09). nTSSG::cFloorColorGrid's storage and leaves (src/sg/cFloorColorGrid.{h,cpp},
tests/sg_floor_color_grid.cpp; 14 hooked, 4 STL instantiations in effect through SetSize; 3.6 KB).
- Test model: both grids built from one seed through our constructor plus direct member writes (cells, links, light
  cells with far-out positions, levels set, NaN colours in a quarter of Mark's cases); the dump turns vectors into
  size, capacity and elements and the std::set into its tree walk. MSVC 14.40's std::vector and std::set<short> match
  the image's (node value at +0xe), so the members are real std containers.
- Padding is not data: the collectors' 16-byte DiffusionTile (+0xd..0xf) and FloorColorLink (+2, +5..7) are never
  written by the original (its push writes fields into the free slot, its reallocation 0x30d610 moves records field by
  field, the link constructor 0x4058b0 writes m0, m4 and the cells alone). The tests mask them; any later test that
  compares these records word by word (LD1's NoteList, once real collectors run under it) needs the same mask.
- The folded setters 0x409890, 0x4098a0, 0x4099f0, 0x239840 stay originals, never hooked.
- HX's deleting destructor 0x3c4870 (src/misc/DeletingDestructors.cpp) still calls OriginalFunction 0x4058e0, now ours:
  status.py flags it; it should call the destructor.
- LD1's test now patches LD2a's members over ours as well (shape::StandIn).
- Mutants: 30 by hand plus 2 reruns, all killed but one equivalent: Mark's `half + color` swapped to `color + half`
  (MSVC 14.40 /O2 emits the same `addss xmm(half), [cell]` for both orders, checked on a probe compile).

## LD2b notes (lane 261109l)

LD2b notes (lane 261109l, 2026-11-09). cFloorColorGrid's light cells and light passes, 9 verified, about 9.1 KB, no split:
FloorBlob::Key 0x3c3a50 (added; TakeBlobs is its only caller), NeighbourSample 0x4087e0, FloorLightHalf::ShadeQuad
0x4080c0 / ShadeTriangle 0x4072a0, FloorLightCell::Shade 0x4085e0, PrepareLight 0x4077a0, ShadeLights 0x4060d0,
ShadeChangedLights 0x406300, TakeBlobs 0x4065b0 (src/sg/cFloorColorGrid.cpp, all hooked).
- LD1 calls ours now (both test sides stand them in). DiffusionBlob44 and FloorBlob are the same 0x44-byte record;
  `AsFloorBlobs` reinterprets between them, and a later lane can merge the two types.
- Argument widths: NeighbourSample's `first` and the shaders' `levelZero` / `side` are bytes, while Shade's kind is a
  dword. The tests feed junk upper bytes and call ours through `shape::MemberCode` with the original's signature.
- The light passes call Stopwatch Restart 0x1c95ec through OriginalFunction (it is still original). The test stands it in
  and counts the calls; the fake light map manager answers slots 19 and 22, and the fake images slots 9, 27 and 28.
- ORIGINAL-BUG: TakeBlobs walks a 4x4 window of wall cells whose results are never used. We keep only what the walk leaves.
- LD2a's Fill grew lightable shapes: cells are tiles*4, m18 bits that point outside the grid are cleared, link kinds
  include 0..3 and 0xff, and m40 / m1a are each zero half the time.
- Mutants: 40, 39 killed. The one equivalent is Channel's 0xff bound as 0xfe (v = 0xff gives 0xff either way).

## LD2c notes (lane 261109q)

LD2c notes (lane 261109q, 2026-11-09). cFloorColorGrid's step, GetColor and the rebuild's leaves: 11 functions verified,
7.0 KB, all hooked (src/sg/cFloorColorGrid.cpp; tests/sg_floor_color_grid_step.cpp).
- LD1 calls ours now: Step from both its passes and GetColor from GetFloorColor. LD1's test stands them in at their RVAs.
- The shared test helpers moved to tests/sg_floor_color_grid.h (namespace floorfx), so LD2a/LD2b's tests and these share
  one generator.
- The world DB comes from 0x20e0b2, which is still original. The tests patch it to a worldfx fake whose floor and inside
  answers come from a tile hash, with junk in the upper bytes. LevelAt asks the partitions (slot 39, then slot 80).
- ORIGINAL-BUG (Propagate): the third sweep takes any lit neighbour, without the m1c test the other three make
  (0x4095bc). The copy loop that turns this pass's m1d into the next pass's m1c leaves out the box's last row and
  column (0x4097e7-0x409840).
- PruneCorner reads its direction table at dir - 1 as a whole byte, so direction 0 reads before the table; its callers
  pass 1..7. The original works out both sides of the corner without short-circuiting. Ours stops at the first closed
  side, which is equivalent because the sides only read.
- The tests call LightReaches and ApplyLight through bool function types and compare the results as bools, because only al is defined.
- Mutants: 36, 34 killed. Two are equivalent: Propagate without the stop on a zero count (that pass leaves an empty box, so later passes do nothing) and Toward's constant & 7 dropped.

## LD2g notes (lane 261110b)

LD2g notes (lane 261110b, 2026-11-10). cFloorColorGrid's BuildCells and Rebuild: 7 functions verified, 4.1 KB.
- The world fake moved to tests/sg_floor_color_world.h (namespace floorworld): LD2c's World unchanged (same case counts),
  plus CellWorld for what BuildCells asks: the tile box (slots 81-84) through the cached world DB cell, the partitions'
  43 (a partition on a tile side) and 50 (the side's catalog id), the catalog entries' slot 38 (worldfx::Catalog) and
  the answer table 0x7e37e0 (behind 0x7defd0 and Lookup9) as a stand-in. Answers vary with the question count.
- BuildCells compares the catalog id as a whole dword (0x1d, at 0x409c15) and the level id from the partitions' 80 as
  16 bits; the wall answer from 0x7defd0 is tested as a whole pointer.
- Rebuild leaves the quadrant bytes (+2, +3) of links BuildCells skips as stack garbage; the test compares them for lit
  links only. Ours zeroes the blank cell by value-initialisation and drops the original's redundant memsets
  (0x40addf, 0x40adf4) and mActive store (0x40ae02).
- 0x4051c0 (std::set<short> insert, used for mLevels) stays original: callers.py finds 24 references outside this class.
- Mutants: 39, 37 killed. Two equivalent: BuildCells' prune loop without direction 7, or with only 1 and 7. A diagonal
  link is held at both ends after the link pass, and PruneCorner decides it on orthogonal links alone and clears both
  ends, so one direction of each opposite pair is enough (dropping the 3/7 pair, or every direction, is killed).

## LD2d notes (lane 261110c)

LD2d notes (lane 261110c, 2026-11-10). cWallDiffusionManager's records and storage: 32 functions verified, 1.7 KB.
- Shape (src/sg/cWallDiffusionManager.h): the manager is 0x60 bytes on cRZRefCount (vtable 0xdc24f4; ours carries our
  compiler's, and wallfx::Dump compares the vtable word by class). Runs are 0x1c bytes (a vector of segments, prev /
  next run indices, angle, diagonal and three flag bytes); segments 0x178 bytes. The segment's +0x15c and +0x168 are
  WallSegmentRef {level, run, segment} int triples ({-1, -1, -1} for none, the folded library constructor 0x40be30;
  0x40f960 builds them), not floats. The location's word 2 is the level. Fixed16 rounds by the SSE magic add (to
  nearest even).
- Every original in this row is SSE except WallOctant's fmod (x87 _CIfmod 0x82fd60, exact, so precision control can't
  change it); the both-precision loop is kept anyway.
- SetAngle's bounds are doubles: pi/8 is the double of a float, but 3pi/8, 5pi/8 and 7pi/8 are 3, 5 and 7 times that
  float, with bits below a float's. No float lies on them, so closed and open ends there are equivalent for every input
  (the angle arrives as cvtps2pd of a float, 0x411966); the pi/8 ends and a bound moved by one float ulp are killed.
- The other four setters (0x20c6f0 shared_vf, 0x229f60, 0x4099f0, 0x411b70) are bodies folded with unrelated classes:
  never hooked; LD1's ApplySettings calls ours, and sg_wall_diffusion_settings checks ours against those bodies. Not
  hooked either: the folded getters 0x410160 / 0x410230 / 0x411b90 and the 4-byte 0x410220 / 0x410240.
- Library by shape (not in db/library-matches.jsonl yet; an stlprobe for vector<WallDiffusionRun> (0x1c),
  vector<WallDiffusionSegment> (0x178) and the set would confirm): 0x40aed0, 0x40b100, 0x40b2c0, 0x40b440, 0x40b770,
  0x40b8c0, 0x40b940, 0x40b9d0, 0x40bad0, 0x40bb20, 0x40be30, 0x40bf50, 0x4122a0, 0x412350, 0x4123d0, 0x412450 (the
  segment vector's _Tidy: element 0x178; Ghidra had it as the run vector's), 0x4124c0, 0x412510; 3.5 KB.
- Fixture for LD2e / LD2f: tests/sg_wall_diffusion.h (namespace wallfx). Fill(manager, seed, Shape) builds a whole
  manager (runs with linked or random indices, segments with every field drawn incl. NaNs and padding, the set, both
  change lists, the settings); FillRun / FillSegment / FillChange / Ref for pieces; Dump / DumpRun / DumpSegment /
  FirstDiff / Compare for comparison; Pair builds two managers alike; StandCellQuery stands in for the world's
  0x7f2260; the Fixture patches the game's new / delete / free to ours.
- Mutants: 25, 21 killed (see notes/feedback/261110c.md; two first survived and were killed after the tests gained
  inputs: Length at counts 9, 13, ... where the double sqrt(2) rounds differently, and falloffs found by search where a
  float division crosses a half of 1/65536). Four equivalent: the SetAngle ends at 3pi/8 and 7pi/8 and the 5pi/8 bound
  moved within its float gap (above), and WallOctant's fmod taken on floats: fmod is exact and its result fits the operands' format, and the original
  subtracts in float (subss 0x41017b) before widening.

## LD2h notes (lane 261110d)

LD2h notes (lane 261110d, 2026-11-10). The bottom of cWallDiffusionManager's methods: 17 functions verified, 4.3 KB.
- Packed colours (nTSSG::PackWallColor): per channel v = bits(c + 49152.0f) - 0x47400000 (round to nearest even of
  c * 256), then ((~(v >> 31) & v) | ((255 - v) >> 31)) & 0xff with arithmetic shifts; alpha 0xff. Beyond the plain
  clamp: c < -49152 gives 255 (the sum's sign bit flips the mask), and c in about [-98304.99, -98304] gives 255 (v in
  0x80000000..0x800000ff, 255 - v overflows). MergeMax 0x40d260 builds the same value another way; it and IsValid
  return in al only (the rest of eax is junk). wallfx::Channel draws the rounding points, these edges, zeros,
  infinities and NaNs.
- NaN pairs decide outputs here (a NaN colour packs to 255 or 0 by its sign): PointAlong and AmbientFor spell out the
  original's operand order with _mm_*_ss helpers (MulSs / AddSs / DivSs / NegSs in the .cpp); plain * and + were
  swapped by our compiler, and (-dx) / len folded into -(dx / len).
- FillBlock 0x40da80 never reads its second argument (only [esp + 0x14] at 0x40da84; ret 8): BorderPass's choice of
  mChanges / mChanges2 by the cell query has no effect beyond the query itself.
- Neighbours and the corner fallbacks index runs and segments unchecked (SegmentAt / RunAt): the tests keep references
  in range, or for Neighbours one past a run's last segment or into an empty run (its count - 1 bound is unsigned,
  0x40ff1e / 0x410006; pointers compared as {run, index}, never dereferenced).
- Walk 0x4119f0 has no cycle guard of its own; the references climb (down) a level, so the game's graph has none. The
  walk test draws references to later runs only.
- Test helpers that bit: wallfx::StandCellQuery was `inline` while gLog is one per test file, so the runner logged into
  one file's gLog only (now `static`); SegmentId is ambiguous when two runs' blocks lie a whole number of segments apart
  (wallfx::SeparateRuns before comparing pointers). Equivalent mutants (7, addresses in notes/feedback/261110d.md): the
  packer's sum in double, the gradient step and PointAlong's count and root in double vs float, the length sum's order,
  BorderPass's list.
- For LD2e / LD2f: wallfx's Channel / Channels, ValidRefs, InvalidRef, SegmentId / SeparateRuns, and StandCellQuery's gQueryWords /
  gQueryZeroLow (location words logged instead of offsets, both answers of the callers' ax test); QueryModes and
  Manager in tests/sg_wall_diffusion_colors.cpp are small enough to copy into wallfx if a second file needs them.
  Ours to call: PackWallColor, SetPacked / SetSidePacked / SetRow / MergeMax (LD2f's Step and the blends write packed
  colours), AmbientFor (Reset and the blends), Neighbours / FillBlock, PointAlong (GetColor 0x410320's callers).

## LD2i notes (lane 261110e)

LD2i notes (lane 261110e, 2026-11-10). The propagation under DiffuseMarked 0x40f0f0: 9 functions verified, 3.1 KB.
- mPacked as a 2x6 grid: word [a][h] = mPacked[6a + h], a along the run (two halves), h up the wall (h 0 the top,
  tentative). The spread of one word (SpreadWords 0x411380, MMX; SpreadAcross / SpreadWithin inline the same code):
  per byte, s = pmulhw(b << 4, w) = (16 b w) >> 16 signed, with w the falloff Fixed16's low 16 bits; the byte becomes
  max(s, old) saturated to 0..255; the call "rose" when any s > old (compared before the saturation). Falloff word w =
  4096 / (1 + d) (straight) or 4096 / (1 + 1.4 d) (diagonal, Fixed16::SetFalloff). At d >= 0 w <= 4096, nothing rises
  above its source and the step loop settles; for d in (-1, 0) w > 4096 and a byte at 255 rises every step forever (the
  loop runs to its count); d < -1 gives negative words; a NaN d gives its payload's low 16 bits.
- SpreadWords is thiscall-shaped but never reads ecx (ret 0x10): ours is static __stdcall. It leaves MMX state set (no
  emms; its callers 0x410c10 / 0x410d50 / 0x411160 empty it): a test calling it directly calls _mm_empty().
- SpreadAlong 0x410c10: from prev's second half into this one's first (straight h to h, diagonal h to h + 1 and h + 1 to
  h), from next's first half into this one's second. SpreadAcross 0x410d50: up exchanges this one's h 0 with the other's
  h 5, down h 5 with h 0, per half first theirs into this, then this (new) back. SpreadWithin 0x411160: in place, the
  eight neighbours of 0xdc2508 ({dh, da}: even straight, odd diagonal) in order, h ascending.
- The walks DiffuseWithin 0x410fe0 and DiffuseBetween 0x4108d0 (up byte: mAbove or mBelow; apply byte) first clear
  every referenced run's mFlag1A, then recurse (apply 1) into each referenced run whose flag is 0 and set it after. No
  cycle guard: a cycle recurses until the stack runs out; real references are acyclic (above climbs a level, below
  descends, and each walk follows one kind). A run two paths reach is walked once per path (each walk re-clears its own
  targets). DiffuseBetween with apply and 2+ segments spreads the first, the last, then the middle segments along the
  run, then across every valid reference (apply not tested), then recurses. DiffuseStep 0x411300: Within(up, apply)
  (1, 1), (0, 0), Between (1, 1), (0, 0). Diffuse 0x410890: up to `steps` (unsigned) steps, stops at the first that
  raised nothing; returns whether any did. DiffuseMarked: Diffuse(mPropagationSteps, mThreshold) on each run of the
  set at +0x40 (renamed mMarkedRuns; indexed unchecked), then clears the set.
- Every bool here is al only; the up / apply arguments are tested by their low byte (ours take uint8_t).
- No libm and only one drawn float per operation, so no NaN-order or library question in LD2i.
- For LD2e / LD2f: tests/sg_wall_propagate.cpp's Distance (the falloff's regimes) and Steps (unbounded counts only where
  the loop settles), PackedWord / Packs (uniform words: nothing rises), Refs (climbing or chained references, DAG
  revisits); they are local to the file, move them into wallfx if a second file needs them. Ours to call:
  DiffuseMarked (LD1 calls it now), Fixed16::SetFalloff.
- LD2j, read and left: 0x40c040 calls the image's _libm_sse2_cos_precise 0x8309c0, _libm_sse2_sin_precise 0x830b80,
  _libm_sse2_pow_precise 0x8380c0 and the x87 dot product 0x19d250 (21 bytes, returns st0); 0x40d5a0 calls
  _libm_sse2_sqrt_precise 0x82fc60 only for a negative argument. Whether our CRT's precise sin / cos / pow are
  bit-identical to the image's is LD2j's first question.

## LD2j notes (lane 261110f)

LD2j notes (lane 261110f, 2026-11-10). Step's maths: Light 0x40c040 over Project 0x40d5a0, PaintBack 0x411500 and
PaintAhead 0x411700, 4 functions verified and hooked, 2.4 KB. Step 0x40c2e0 (LD2f) is the only caller.
- libm: the image's _libm_sse2_cos_precise 0x8309c0, _sin_precise 0x830b80, _pow_precise 0x8380c0 and _sqrt_precise
  0x82fc60 are byte-identical library matches of our CRT's (db/library-matches.jsonl). They take xmm0 (and xmm1) and
  return xmm0, with no CPU dispatch (the x87 fallbacks force CW 0x27f; the fast flag 0x10e0384 is 0 in the game and the
  harness). Our compiled Light calls __libm_sse2_cos/sin/pow_precise with the same conversions (cvtps2pd before,
  cvtsd2ss after); Project uses sqrtsd inline with the CRT sqrt only for a negative argument, as the original does.
  tests/sg_wall_step.cpp's sg_wall_step_libm_cos / _sin (every 509th float, both x87 precisions, result bits and errno)
  and _pow (6.6M pairs: edges, Light's own bases and exponents, random patterns, negative bases with integer and half
  exponents) pass. A one-off sweep of all 2^32 floats through cos and sin at both precisions also matched (stride 1,
  8,589,934,592 cases each, results and errno; not committed: 21 minutes wall at --jobs 3). Precedent: tests/crt_equivalents.cpp (CRT_sin, CRT_pow).
- The game runs the x87 at 24 bits; Light's only x87 work is the dot product 0x19d250 (still the game's, called through
  OriginalFunction as cLightingManagerEdges.cpp does), so its result depends on the precision; the tests run both.
- Project: u the first segment's unit direction, d the point less its start; across = u.y d.x - u.x d.y, along =
  (u.y d.y + u.x d.x) / Length(). Before the start (along < 0) or past the end (along >= 1, or NaN): distance = the
  point's distance to the start signed by across, nearest = that end, side 0 / 2n - 1. Inside: distance = across,
  nearest on the line, side = floor(2n along) by the magic sum (round(x - 0.5) to even, one up when that lands on x),
  clamped to 2n - 1. t is written when non-null; distance must be non-null inside (written unchecked).
- The painters: the colour packed as PackWallColor, as 16-bit words (MMX); each side's words 1..4 take the per-word
  maximum (signed compare) of the colour and the stored byte; a side that raised nothing stops the walk; after each
  painted side the colour is scaled by pmulhw(c << 4, w) (w the falloff Fixed16's low word, 0.0625 / (1 + d (x1.4
  diagonal))) and stored saturated in the side's words 0 and 5. PaintBack goes from `side` down to 0 (al: any side
  painted), PaintAhead from side + 1 up, its colour scaled once first (al: any side painted). Both end in emms.
- Light: false when Project's distance is <= 0 (a NaN distance goes on). A directional light (+0x24) farther than 1e-4
  faces the unit vector to the nearest point against (cos, sin)(angle +0x30): factor = (6 - 2f) / (2f + 6), intensity
  times the focus (+0x34, clamped to 0..1) blend of (f + 1) / 2. Then base = 1 / (spread + 1), exponent = max(1, 2 d
  factor), colour = mColor (+0) times pow(base, exponent) times intensity, reach = spread (directional: (2 spread /
  exponent - spread) * max(f, 0) + spread), at least 0; PaintBack then PaintAhead from Project's side.
- NaN operand order: MSVC commuted `_mm_mul_ss(_mm_set_ss(power), _mm_set_ss(intensity))` into mulss intensity, power
  (lane 261110f): with two NaNs the other payload won. The file's MulSs / AddSs now return a NaN first operand (quieted)
  before the operation, as compgeom's AddInOrder does; DivSs and the subtractions don't commute.
- For LD2f (Step 0x40c2e0): ours to call are Light, Project, PaintBack, PaintAhead. tests/sg_wall_step.cpp's StepRun
  (a seeded run of 1 to 6 segments, a tile step in one of 8 directions, packed modes), Point (points on the line at
  side boundaries +/- ulps, off it, wide, NaN), FillLight, Spread and Intensity are local to the file: move them into
  wallfx if Step's test needs them. For LD2e: nothing new beyond the MulSs / AddSs rule above.

## LD2e notes (lane 261110g)

LD2e notes (lane 261110g, 2026-11-10). The entry points cDiffusionManager calls, all hooked and verified (tests/sg_wall_entry.cpp):
CollectWalls2 0x40c620 (appends mChanges) and CollectWalls 0x40c650 (mChanges2) through the library vector range insert
0x40b590 (ours the toolchain's); Reset 0x40eff0 (each segment's 0x80-byte current colours over its previous, then both
change lists cleared, capacity kept); Mark 0x40c800; FindSegment 0x40f960; GetColor 0x410320. cDiffusionManager's
slots 17/19 (collect), Reset, Mark and GetWallColor now call ours.
- Mark (level, rgb): a run counts when the low 16 bits of the world's answer for its first segment's location equal the
  level's (`cmp ax, word`), junk above ignored. Every word of each segment's current block: R into byte 2, G byte 1, B
  byte 0, alpha kept; a channel adds round(c * 256) (magic add 1.5 * 2^15, addss) less itself >> 8, low byte, to the
  stored byte, clamped at 255. Inputs outside 0..1 wrap in the low byte (ORIGINAL-BUG marked in src).
- FindSegment (out, location, copy): the run count read once; a run is searched only if its first segment's word 2
  (the level) equals location[2], so a segment whose own word 2 differs from its run's front is never found. The first
  run and segment whose five words match gives {front word 2, run, segment}, else {-1, -1, -1} (0x40be30); *copy = *out
  when copy isn't null; returns out.
- GetColor (out, wall piece of two float triples): the cell from worldrect::CellOfRect, FindSegment; none gives the
  static zero vector 0x10da730 (zero in .data, never written: out[0..2] = 0). Else packed word 9 of the referenced
  segment, out = (R, G, B) / 255 (divss), and when m38 != 0 and the run's answer's low half is 0 (outside), each less
  mOutsideAmbientColor[k] * mOutsideWallAmbient (mulss in that order; no clamp, so it can go negative). out[3] untouched.
- For LD2k / LD2f / LD1b: tests/sg_wall_entry.cpp's ShareLocations (copies whole locations or only word 2 between
  segments), Target (a segment's location, one word off, a level word only, junk) and the plant-a-cell approach (a wall
  piece's CellOfRect cell copied into a segment, the run's front word 2 set to match) reach FindSegment's matches;
  QueryModes switches StandCellQuery to log words and zero half the answers' low halves. LD2k's 0x40d850 can call ours
  FindSegment. Collect / Reset / Mark / GetColor need nothing new from wallfx.

## LD2k notes (lane 261110h)

LD2k notes (lane 261110h, 2026-11-10). Rebuild's side, all hooked and verified (tests/sg_wall_rebuild.cpp); our
cDiffusionManager's Diffuse / DiffuseUnlit call our Rebuild:
- Rebuild 0x412240: mRuns.clear() (capacity kept), BuildAll, then LinkLevels (a tail call).
- BuildAll 0x4120d0: the partitions service 0x20de97 (cPartitionManager, not ours: raw slot calls). For each layer
  kind of the table 0xdc25a0 {3, 8, 0xa, 0xb}: slot 40 (kind) gives a layer, AddRef'd when not null; layer slot 14
  (result unused, null not checked), slot 15 the section count (signed), BuildRuns(slot 11 (i)) for each, Release.
  Then layer kind 0 the same way, and for i below the service's slot 55 (re-read each time): slot 56 (8-byte record, i),
  and when slot 50 (record) is 0x1d (wall segments), BuildRuns(layer slot 12 (record)) if not null.
- BuildRuns 0x411ca0 (section): for sides 0 and 2 of EdgeAtC, skipped when the edge's Flag is set. Walks back over
  RotOnextInvRotC while WallAnglesNear(the back edge's angle, the side edge's angle), then forward over SymOnextC until
  back at the start: each edge's cell (CellOfRect of origin and destination positions), its level (low half of the cell
  query 0x7f2260 (cell, 0)), a new run when the angle or the level (the first edge against itself) differs, the segment
  appended from the ground-height positions (WithGroundHeight, origin then destination) and the cell, the edge's flag
  set to 1. Runs pushed within a side are chained (prev / next indices), and the side's chain closed into a ring when it
  has two or more runs. No run is ever empty (FindSegment relies on that).
- AddSegment 0x40c680 (run; start, end, location): calls 0x20de97 (answer unused), appends a segment record.
- LinkLevels 0x40d850: the world (0x20e0b2) slots 89 (max level) then 88 (min). For every segment of every run: up =
  its location with word 2 + 1; when up[2] <= max and the world's slot 52 HasFloorOrGround(CellToQuadrants(up)) is false,
  SetAboveAt(i, FindSegment(up)). Down = word 2 - 1; when down[2] >= min and HasFloorOrGround(CellToQuadrants(the
  segment's own location)) is false (not down's: the original's), SetBelowAt(i, FindSegment(down)). One copy buffer
  serves both searches.
- STL: the run vector's growth (0x40b100, an _Emplace_reallocate: cap + cap / 2, else size + 1) copy-constructs the new
  run (0x40bb20) and then moves the old ones (0x40b940: segment vectors' blocks change hands, capacities kept, the
  source's words zeroed). WallDiffusionRun now has a defaulted noexcept move (its user-declared copy had suppressed it),
  so ours keeps the old runs' segment capacities as the image does. Segment growth is 0x40b2c0.
- For LD2f / LD1b: tests/sg_wall_rebuild.cpp builds real nTSWorld wall graphs (Graph, Splice, Attach, AddSection,
  Build: n x n lattices with jittered angles, sides, uprights, a diagonal, preset edge flags) so BuildRuns runs on our
  quad-edge objects; StandLevel (0x7f2260 with junk above the level), a partitions fake (PartsPlan / StandPartitions:
  layers by kind, segment records with catalog ids, every slot logged) and StandWorld (0x20e0b2 over worldgrid's world
  db with slot 52 FloorOrGround logging its arguments). Rig installs all three. Avoid zero-length edges (angle pi both
  ways: the walk-back never ends).

## LD2f notes (lane 261110i)

LD2f notes (lane 261110i, 2026-11-10). Step, the blob pass and CollectBlobs, all hooked and verified
(tests/sg_wall_passes.cpp); our cDiffusionManager calls ours for the three:
- WallLight (0x6c, the light map's wall light records; src/sg/cWallDiffusionManager.h, offsets asserted): level +0x14
  (signed), directional +0x24, angle / focus / spread / intensity / scale / falloff +0x30-+0x44, the box min +0x58 /
  max +0x60, level id +0x68 (int16). WallBlob (0x2c): back / front locations, octant +0x28, one-segment byte +0x29;
  +0x2a/+0x2b are the original's stack junk (not written by its in-place append), masked in the test.
- Step 0x40c2e0: reads the cached world DB 0x10cc45c (worldsvc::CachedWorldDB). For each light and each run: skipped
  when the run's front word 2 > the light's level (signed) or the low 16 bits of FrontCellQuery differ from the level id.
  AmbientFor is called with its colour unused. The light's point is the box's centre. The level loop walks down from
  the light's level while level > word 2: PositionToTileQuadrant, then world slot 52 HasFloorOrGround (tile, quadrant,
  1) stops it; each level multiplies the intensity by 1 - falloff in doubles. Then Light(spread * mThreshold), and when
  lit, Walk(&mRuns, 1, 1) and the run's index into the key set. The image's set compares keys as signed ints; ours
  unsigned: equal for run indices (the test keeps its keys below 2^31).
- BlobPass 0x40edb0: runs with mFlag19 set and a neighbour a quarter apart whose mFlag19 differs get the ambient blended
  into rows 0, 1 at 0.8 and 2, 4 (3 for one segment) at 0.4 from that end. BlendRowAt 0x4104a0 is segment k >> 2,
  row k & 3; BlendRow 0x4104e0 is MMX (pmulhw / psubw / packuswb, the weight's low half signed).
- CollectBlobs 0x40fa40: clears the vector (capacity kept) and every run's 0x1a / 0x1b flags, then one blob per corner
  a quarter apart (not both runs mFlag19), marking 0x1b on the first run and 0x1a on the second. Vector growth: the
  image's 0x40aed0 against our push_back, capacities compared.
- For LD2l / LD2m / LD1b: tests/sg_wall_passes.cpp's CornerShape (runs linked with quarter-apart corners, NaN angles
  every fifth seed), StepRig (worldfx Scope with the cached world DB cell, slot 52 FloorOrGround logging its
  arguments, 0x7f2260 StandLevelId with junk above the level) and StepLight (a light boxed around a run's start);
  FillLight in tests/sg_wall_diffusion.h. tests/sg_diffusion_manager.cpp stands in for our three passes with
  shape::StandIn on both sides.
- Buffers filled by game callees: none in this row. Step's out-records go to ours (AmbientFor 0x40c720,
  PositionToTileQuadrant 0x7dd6c0); cWorldDB slot 52 (ours) and 0x7f2260 (original, through FrontCellQuery) only read
  theirs (0x7f2260 passes the location as the source of CellToQuadrants 0x7eec60 and CellToSegment 0x7ef1d0). LD2l
  (the light map's slot 23, 0x20defb's object) and LD2m (0x148bb0, 0x2e5870, 0x256950, 0x257cf0 and the rest) will
  have such buffers: size each from the callee's stores (checklist), with a fake writing the full size and a
  buffer-shrink mutant.

## LD2l notes (lane 261110j)

LD2l notes (lane 261110j, 2026-11-10). The blends, all hooked and verified (tests/sg_wall_blend.cpp); our
cDiffusionManager's Diffuse / DiffuseUnlit call ours (BlendUnlit gets the manager's `this` as the floors:
cIDiffusionManager is its first base):
- Blend 0x40f6a0 / BlendUnlit 0x40f800: per run, the weight is bright if mFlag19 else dark; an ordered zero test (lahf /
  test ah, 0x44 / jnp) skips 0 and -0 but not NaN; when the per-run blend returns true (al), the run's index goes into
  mMarkedRuns (std::set<int32_t>; the insert 0x1d5d80 / 0x148bb0 and its 0x14-byte node are library).
- BlendLightMap 0x40f390 / BlendFloors 0x40f1c0: the sampler is the scene graph system's (0x20defb, original) slot 48,
  the light map manager, with its slot 16 GetFloorLight (ours, 0x2c76a0), AddRef / Release around it when not null;
  BlendFloors uses the cIDiffusionManager argument's slot 23 GetFloorColor (ours, 0x3c5d60). The row's plan called this
  "the light map's slot 23": it is the floors' slot 23 and the light map's slot 16. Both read the first segment's level
  word before testing the count (ORIGINAL-BUG: an empty run's first segment), and BlendLightMap calls slot 16 on a null
  light map (ORIGINAL-BUG). For each segment whose below reference is not valid, two samples (k = 0, 1) at
  PointAlong(((2i + k) + 0.5) * (double)(1 / (float)(2n)), 0.125) and the level word, each channel times weight * 0.5
  (mulss, the sample first), MergeMax'd into side k; the result is the or of the merges.
- Out-buffers: both slot bodies store out+0, +4, +8 only; the original frames hold 12 bytes (BlendLightMap ebp-0x48 with
  the step's double at -0x3c; BlendFloors frame+0x38 between the step +0x30 and the position +0x44). The test's fakes
  write 12 and log FillOut's size; the colour-shrunk-to-8 mutant is killed.
- For LD2m: tests/sg_wall_blend.cpp's Fakes (a system fake behind a CodePatch on 0x20defb whose slot 48 returns a light
  map fake: slots 1, 2, 16 logging; tests/sg_lighting_fakes.h's gSystemVT is too short for slot 48) and Saturate (packed
  words high, so MergeMax returns false now and then: random words almost always change). 0x148bb0 in LD2m's callee
  list is the std::set insert (library, as here), not a game callee.

## LD2m notes (lane 261110k)

LD2m notes (lane 261110k, 2026-11-10). ApplyLights 0x40dd30, its wrappers ApplyAllLights 0x40ed70 (changedOnly 0) /
ApplyChangedLights 0x40ed90 (1) and PackLightColor 0x4106a0, all hooked and verified (tests/sg_wall_lights.cpp); our
cDiffusionManager calls ours (Diffuse and ReadLightMaps the first, ReadLightMapsAndCollect the second), and
tests/sg_diffusion_manager.cpp stands in for them with shape::StandIns.
- The callee list resolved: 0x148bb0 / 0x144162 the std::set insert / _Xlength, 0x40b440 / 0x412510 vector code,
  0x256950 the set's lower-bound walk (library); 0x2e5870 the node allocation through the allocator service and 0x2c9bd0
  the tree's recursive erase (its 0x197100 FreeThroughAllocatorService); 0x257cf0 is cLightingManager::SegmentLess,
  0x7ef1d0 worldrect::CellToSegment, 0x411460 FrontCellQuery, 0x40bc60 Fixed16::SetFromFloat (all ours). Only the
  partitions getter 0x20de97 stays original.
- The set is a local std::set of CellToSegment's six words (0x28-byte nodes from the allocator service), not
  mMarkedRuns: it skips a segment whose location was already lit this call. 0x10da730 is read (0x40de50 / 0x40de5b) as
  the zero colour of inside runs (m38 clear or level not 0); outside runs use mOutsideAmbientColor times
  mOutsideWallAmbient, multiplied once before the runs.
- Per segment: with changedOnly, mPrevious == mCurrent (0x80 bytes) skips it, else the six words are pushed on mChanges
  (run level not 0) or mChanges2; then the set; GetWallRect (the light map's slot 21; false skips) and the image cached
  by atlas (slot 22, then the image's slots 9 / 28 / 27; rows from data + (h - 1) * pitch, the pitch negated, pitch / 4
  unsigned). Shapes: 4 x 8 (mCurrent's packed words times the Fixed16 word of scale / 16, per channel
  as the original's MMX does; ScaleWord in the source), h = 3w (bilinear fill: u from 0.5 by 2 / (w - 1), v from 6.5 down by 6 / (h - 1)), h a multiple of w
  (slot 50 of the partitions gives the kind; min(h, 3w) bilinear rows, then each row the one above times
  0.0625 / (0.4 t + 1); kind 3 on an inside run masks those rows to 0, and with changedOnly skips the segment), other
  heights nothing. Floor / ceiling of u and v: magic-number rounding of x -/+ 0.5 then a correction at integers
  (0x40e44f-0x40e462, 0x40e481-0x40e496; ucomiss / lahf / test ah, 0x44 / jp or cmovnp).
- ORIGINAL-BUGs reproduced: an atlas of -1 matches the empty cache (rows from address 0); the image is not null-checked;
  a width of 0 with a height other than 0 faults the idiv. The tests avoid all three.
- Out-buffers: GetWallRect's real body (ours, cLightMapManager.cpp) stores all four sides whole (zeros when false) and the
  atlas when true; the original's frame slots are 4 bytes each; the fake writes 4 and logs FillOut capped at 4 (the
  harness can't analyse 0x40dd30's frame, and its scan down then met a stale return address after
  sg_wall_blend_light_map and measured 6); the outs-shrunk-to-2-bytes mutant is killed.
- For LD1b: tests/sg_wall_lights.cpp's image / light-map / partitions fakes (Image, WallRect, GetImage, Catalog,
  StandPartitions) and wallfx::QueryModes / FakeObject (now in tests/sg_wall_diffusion.h) cover any LD1b body that
  reaches the light maps; tests/sg_diffusion_manager.cpp's StandIns for 0x40ed70 / 0x40ed90 show the pattern.

## LD1b notes (lane 261110l and 261110m)

LD1b notes (lanes 261110l and 261110m, 2026-11-10). cDiffusionManager's slots 8-11 and the portal light's helpers
(src/sg/cDiffusionManagerPortals.cpp, src/sg/cLightingManagerPortalLight.cpp, tests/sg_diffusion_slots.cpp), all
verified and in effect through our vtable (the constructor is hooked). Slot 11 0x3c4b30 (ret 0xc, al;
`Slot11(cICompositionTreeNode *node, cILightRefNode *ref, cPortalLight *light)`):
- The light's colour is set to the .data preset 0x10da3d0 (12 bytes, zero at load, only slot 11 reads it), then
  FillFromExtension(ref); when all three axes are within 32 ulps of the preset (re-read; the CompGeom NearlyEqual
  form, colour minus preset) the answer is false.
- Placement: the ref's world transform (slot 54, 0x1c bytes), its translation into WithLevelOfGround 0x7ddd90 (the
  level is read through the returned pointer); +0x0c/+0x10 the x, y; +0x18/+0x1c the truncated x, y (cvttss2si);
  +0x14 and +0x20 the level. The world's IsInside (slot 71) gets light+0x18 as a WorldTile (so the segments byte is
  the +0x24 directional flag); false answers false.
- Facing: (0, 0, 1) at 0x100e7d8 negated by sign flips (xorps, no quieting), turned by RotateVector 0x19c800 with the
  ref's transform. When (double)z < -0.99 or > 0.99 (0xdbed48 / 0xdbed38; a NaN takes neither) the node's own world
  transform (slot 54) turns (0, 1, 0) from 0x100e7cc instead, through the pointer slot 54 answers. +0x28/+0x2c the
  facing's x, y; +0x30 = (float)fmod((double)(float)atan2(y, x), (double)6.28318548f) (CRT 0x831270 / 0x82fd60, x87,
  library code; 0xdbed40 is the float 2 pi widened).
- Reach: s = max(+0x4c, 0) (maxss: NaN and -0 give +0) / (y*y + x*x); the point (x s + px, y s + py, s 0 + pz) into a
  second WithLevelOfGround (its answer unused), whose out buffer goes to the partitions' slot 80 (0, 0); the low word
  into +0x68. Then PlaceCorners 0x3c3a70; true.
- Names: the slots keep their Slot8-11 names; no caller of slots 8 and 9 was found in our source or a named original,
  so descriptive names would rest on the bodies alone.

Receivers the lighting code calls by slot (LD1b, checked in the image; `ret` the callee's pop; a hidden pointer is the
one argument of a by-value return):

| Receiver | Slot | Body RVA | Arguments, ret | Returns / stores |
|---|---|---|---|---|
| nTSSG::cTSSGSystem | 33 | 0x254bb0 (folded) | none, ret | +0x68, the scene manager |
| nTSSG::cTSSGSystem | 49 | 0x155e40 (folded) | none, ret | +0xa4, the lighting manager |
| nTSSG::cSceneManager (vtable 0xdb5344) | 17 | 0x46390 | none, ret | +8, the scene |
| nTSSG::cObject's portal face (iid 0xfa1c39ed, vtable 0xdb0534) | 120 | 0x2675ca (shared_vf_2675ca: `sub ecx,[ecx-4]`, then 0x2675e0) | none, ret | the owner object ([ecx-0xbc] after the adjustment) |
| the same face | 54 | 0x25cce5 (adjustor) -> 0x25cd00 | hidden out, ret 4 | 0x1c bytes (cRigidTransform: translation, quaternion), answers out; refreshed through 0xa39b70 when flag bit 12 is set |
| nGZSceneGraph::cLightRefNode's cILightRefNode face (vtable 0xe70334) | 54 | 0xa4bca0 (shared_vf_a4bca0) | hidden out, ret 4 | 0x1c bytes from +0x50..+0x6b, answers out |
| the same face | 21 | 0x145770 | none, ret | +0xc, the first extension |
| the same face | 34 | 0x149d00 | none, ret | +0x14, the parent |
| nTSSG::cTSObject (the portal node's owner) | 42 | 0x546a80 | hidden out, ret 4 | 12 bytes (the position; the third word the level's bits), answers out |
| nTSSG::cTSObject | 101 | 0x542660 | out, ret 4 | 3 bytes (the tile: +0x1d6, +0x1d2, +0x1d8), answers out |
| nTSWorld::cWorldDB (manager +0x20) | 69 | 0xd0f7f0 IsInWorldPoint | WorldPoint*, ret 4 | bool (al) |
| nTSWorld::cWorldDB | 71 | 0xd0f850 IsInside | WorldTile* (0x10 bytes), ret 4 | bool (al) |
| nTSWorld::cPartitionManager (manager +0x24) | 80 | 0x818640 | position, a, b; ret 0xc | eax: a partition chosen by 0x818680(a), its slot 14 with b at the position's quadrant (0x7dd6c0); slot 11 keeps the low word |

Typed calls: cICompositionTreeNode (GetWorldTransform, MakeIterator44, the extension walk), cIWorldDB (69, 71). The
others stay RawSlot: no typed header declares those slots (cTSSGSystem and cSceneManager carry the game's vtables;
cTSObject's 42 / 101 and the partitions' 80 have no interface header).

## Lane 261209p: real cFloorColorGrid, leaves verified

- `cFloorColorGrid` is a polymorphic class (vtable 0xdbeb74, one slot: the deleting destructor 0x3c4870): no stored
  vtable word, no `TS2_OWNED_STATIC`. The image's constructor, copy constructor, destructor and deleting destructor are
  hooked to the compiler's (alternatename symbols `AN_cFloorColorGrid_*` and `cFloorColorGridAdapters`); the vtable
  pair is in tests/sg_floor_color_grid.cpp (`REGISTER_VT_PAIRS`). The folded trivial setters (0x4098a0, 0x4099f0,
  0x409890, 0x239840) are inline members (`SetInsideAmbient` etc.), never hooked.
- `cDiffusionManager::mGrids` is a `std::vector<cFloorColorGrid>`, the wall manager a typed `DiffusionWallRef`
  (releases on destruction). The `cIWallManager` slot 25 (0x3017d0) is named `PassWallChanges` (tentative).
- The three world leaves 0x7e37e0 `ObjectOfKindAtSide`, 0x7defd0 `FirstWallSideObjectAtSide` and 0x7f2260
  `RoomAtWallSide` (src/world/WorldStructureQueries.cpp, tests/world_structure_queries.cpp) are ours; the grid, the wall
  manager and `worldheights::Lookup9` call them directly. `RoomAtWallSide` returns the room as a zero-extended `uint16_t`
  (the low 16 bits; the upper half is zero).
- sg_diffusion_manager compares each grid's scalar fields directly; `+0x40` (a byte, `mTakesOutside`) is compared as a
  byte (its padding is the allocation's) and the never-set `+0x68` is left out.
