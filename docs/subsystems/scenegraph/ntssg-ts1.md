# nTSSG TS1 rows: lane notes

Part of the scenegraph notes (`docs/subsystems/scenegraph.md`: front matter, the map, **Open**, the lane plan).
Finished lanes' notes, verbatim, in the doc's original order; each note now under its own heading.

## TS1b notes (lane 261108g)

TS1b notes (lane 261108g, 2026-11-08). Owner check: the class is 75% done by db size; the 14.5 KB executed and
still the original's (47 functions, mostly owner-inferred) is the draw path behind Render, Clear and primary slot 6 and is
row TS1c. Seven small bodies in the queue (0x36ee00 map constructor, 0x376c10, 0x376b90, 0x36f130, 0x36e2c0, 0x18b860,
0x146090) look like STL or RZ container code and have no entry.
- The class (src/sg/cDisplayListDynamicRenderStrategy.{h,cpp}, tests/sg_display_list_dynamic.cpp, DIFF_TEST
  SG_DynamicStrategyLife): 0x194 bytes, vtables 0xdbbadc (primary: QI, deleting destructor, slot 6) and 0xdbbafc (+8, the
  cITSDisplayListRenderStrategy face). The constructor 0x36e400 and the COM factory 0x372190 (class 0x0bf07804) are hooked;
  everything else is in effect through callers. The face's slots 4 (Render 0x374930) and 5 (Clear 0x373920) and primary slot
  6 (0x374dd0) are the original's, called through OriginalFunction from our vtables until TS1c. The test runs a life per
  seed (create, slot 8 under random settings and device answers, register/unregister, passes, release through the
  destructor) on both sides with the 261108c fakes, poisoned heaps and CheckSides; the multisample switch fake
  re-enters slot 8. 6000 cases; 48 mutants, 43 killed, 5 equivalent (the status notes say which).
- Slot 8 0x375b00 builds the surfaces on first use (back buffer, two dirty-rect targets and textures, the pool and ocean
  reflections, the censor texture, the +0x130 texture) and resizes them to the device; UpdateSurfaces 0x372a50 reads the
  antialiasing, debugRenderRes and water options to pick the current surfaces. It hands the censor texture's pointer to the
  censor strategy's +0x28 word (mUnused28 in the censor header, which nothing reads).
- ORIGINAL-BUG: UpdateSurfaces checks the current surface's validity on the second dirty-rect texture (+0x110), whichever
  surface is current.
- The scissor and viewport states the constructor builds hold 1.0f's bits (0x3f800000) in integer fields (scissor right,
  viewport height); kept as bits.
- Invalidate (slot 6) sets +0x2c and forwards to the censor's Invalidate, which is the folded `ret 0`; the forward is not
  observable.
- ReleaseSurfaceResources 0x373d70 has one caller, the destructor; it leaves the targets without a device target, so slot 8
  after it would dereference a null target (+0x6c in the target surface). The test reaches it only through the destructor.
- The censor group's QueryInterface entry (0x373cd0, folded with the dynamic strategy's) was updated at the merge: since
  0x36e400 is ours, the dynamic strategy's objects use our vtable's QI too.

## TS1c notes (lane 261108k)

TS1c notes (lane 261108k, 2026-11-08). Owner check: after TS1c the class's queue is 11.3 KB executed in 40 functions,
10.9 KB owner-inferred (row TS1d); 0x3743e0, 0x376840 and 0x3752d0 did not run in the reference set.
- The draw entry points (src/sg/cDisplayListDynamicRenderStrategy.{h,cpp}, tests/sg_display_list_dynamic_draw.cpp,
  DIFF_TESTs SG_DynamicStrategyDraw and SG_DynamicMatricesDiffer): Render 0x374930 takes the viewer's frame state (slot
  116; made through COM class 0x6d548978 when there is none), runs Prepare 0x371b10 and Draw 0x373e20 (which ends in
  Finish 0x376460); Clear 0x373920 and SetUpTarget 0x374dd0 are the other two vtable slots. Our vtables carry no
  OriginalFunction slot any more. DisableScissor 0x3714b0 is hooked because the original drawing paths call it; the rest
  is in effect through callers (callers.py clean).
- Still the original's, called through OriginalFunction (row TS1d): the drawing paths 0x3743e0 / 0x374670 from Draw,
  the overlay 0x376840 and the outlines 0x371670 from Finish; MarkOpaqueUI hands the original callback 0x3752d0 to the
  main window's slot 37 as data.
- The test stands in for those four on both sides (each side's paths call its own SetUpTarget through the object's
  vtable and add rectangles), so replacing one in TS1d means dropping its stand-in. Before the checked seeds it makes one
  original run and drops its log: the original's first run keeps one 0x20-byte block for good (a one-time
  initialisation that no later run repeats).
- The final surface classes (cTSRenderBackbufferSurface, cTSRenderTextureSurface) are called through
  cITSRenderSurface* locals so the compiler keeps the virtual calls (the test's surface fakes replace the vtables).
- MatricesDiffer 0x36d3c0 maps each float's bits to a signed order and reports a difference at 32 or more
  representable floats apart; NaN and infinities follow the bits.

## TS1d notes (lane 261108m)

TS1d notes (lane 261108m, 2026-11-08). Owner check: of the row's list, the outlines, the overlay, the callback and the
frame state's functions are the class's own (callers in the strategy or the state only); 0x36fc40 and 0x36dde0 (hood
load only) and the drawing paths moved to TS1e, which is the class's whole queue now (11.8 KB in 43 functions, 11.1 KB
owner-inferred; the class is 90% done by db size).
- New DIFF_TESTs in tests/sg_display_list_dynamic_draw.cpp: SG_DynamicOutlines (DrawOutlines 0x371670 alone),
  SG_DynamicShowBuffer (DrawDebugOverlay 0x376840), SG_DynamicOpaqueUICallback (0x3752d0 with the property read 0x372670
  and write 0x375660, on ten window fakes in a random tree) and SG_DynamicStateLife (the frame state's Create and
  destructor). SG_DynamicStrategyDraw no longer stands in for the outlines and the overlay: Finish runs ours on a Draw2D
  fake (stand-in for 0x18c000 on both sides) with the outline brush at +0x14.
- How the untested paths are reached: 0x3743e0 from Draw for type 3 passes (the type 3 reflection; not in the reference
  set); 0x376840 from Finish when debugRenderBuffer is 1, 2 or 4 and its surface is made; 0x3752d0 is held as data by
  MarkOpaqueUI 0x375240 (from Clear, handed to the main window's slot 37, cGZWin 0x930cff) and by itself (each window's
  children walk).
- The outline drawer is a stack object in the original (constructors 0x375620 / 0x375550, inlined in ours); its sweep
  for kind 0x40000000 ("every record") is two kind 2 record walks of opposite passes; Record's own 0x40000000 case is
  unreachable. dirtyRectsDebug 2 draws with the two flag cells 0x10d9d1c / 0x10d9d20, which it sets only while the
  byte cell 0x10091c8 is set (otherwise whatever they held).
- The original's first DrawOutlines run keeps one 0x18-byte block for good (SG_DynamicOutlines warms it up once). The
  table's records array (36000 bytes) is aligned to 32 bytes inside a larger block by both allocators, so the tests note
  the records vector by size and capacity rather than its pointer words.
- 69 mutants over the row (build/ts1d_mutants.json and three follow-up files), all killed. By function:
  - DrawOutlines 10: frame count, clip depth, mode 1 kinds, the cells' enable, sweep flags and passes, PopClip.
  - The drawer's set-up 3: scale, frame, pixels.
  - Colour 5, Record 5, Records 2, MapValue 2, Map 1, the pass inversion 1, Kind 1, Draw 2, Rect 1.
  - DrawDebugOverlay 11: setting default, size, multisampling and resolution checks, colour, targets, textures,
    functions, fill.
  - RestoreOverlayStates 3.
  - The callback 8.
  - The property read and its variant hold 2, the property write 3.
  - The state's Create, constructor and destructor 5.
  - The table's constructor and the records' 3, the table's destructor 1.

  The first run hit the 30-minute background limit after 49; `mutate.py --restore`, then the rest ran as a second
  file. The walk-stop mutant survived at first: a tree of callbacks alone never answers false, because a leaf answers
  true. The walk fake now refuses by itself now and then, and the mutant is killed.
- Follow-ups for other groups (not edited here): src/misc/ClassesRound3.cpp:260, the state's deleting destructor
  0x36fbb0, still calls the destructor through OriginalFunction<.., 0x36f5c0> (status.py flags it: call ours,
  nTSSG::DynamicStrategyState::~DynamicStrategyState, and drop the original_calls entry; ClassesRound3.h:219's comment
  is stale too). src/rz/COMDirectorData.cpp:160 names the factory by its RVA 0x3721f0 (hooked, so ours runs) and could
  point at nTSSG::cDisplayListDynamicRenderStrategyAdapters::CreateState.

## TS1e notes (lane 261108o)

TS1e notes (lane 261108o, 2026-11-08). Owner check: the 0x401xxx functions are one class of their own,
nTSSG::cIntervalTree (a cRZUnknown, vtable 0xdc20e0, only the trees member makes them), so they became row IT1; the
vector code the trees' Build calls (0x36dde0 resize, 0x36e250, and the hood-load 0x36dc70 / 0x36e230) is
std::vector<Node> library code by shape (not in db/library-matches.jsonl yet; an stlprobe would confirm, as for
0xaa34c0). The rectangle intersection 0x373520 belongs to no single class (gz's cGZDrawContext and
cGZDrawContextRenderToHardware, 0x92c6b0, 0x97d406 and the strategy call it): MarkRecords calls it through
OriginalFunction, as gz does; it wants a row of its own (cGZRect intersection, 132 bytes). The rest of the row was
too big for one lane and is split at two cluster boundaries: TS1f (the frame table's update, 0x3706a0's tree, with the
hood-load 0x36fc40) and TS1g (the paths themselves and their drawing callees).
- How the paths are reached: Draw 0x373e20 calls 0x3743e0 for type 3 passes (the screen pass that owns its target, the
  type 3 reflection; it did not run in the reference set) and 0x374670 for every other type; 0x374670 calls 0x374bb0
  (the general path) once per turbo-rect side. 0x3743e0 calls 0x374ad0, which calls MarkRecords on a local list.
- cIntervalTree: a red-black tree keyed on each interval's low end (equal ends go right), every node keeping its
  subtree's highest end; Query is the textbook overlap search over closed intervals, collecting into a std::set<Node *>
  ordered by the node's data (the rectangle's number), so the trees' Overlaps answers by a sorted merge
  (HitsShareRectangle 0x3735b0) of the x and y hits. The trees member's trees don't own their nodes (the member's node
  vector does). The x and y trees hold each rectangle's [min, max] spans; the hits are closed intervals, so a record
  touching a rectangle's edge counts, while the plain walk (dirtyRectsDisableIntervalTrees) uses strict edges.
- MarkRecords reads its count from the +0x30 vector and the record pointers from the +0x3c vector (TS1d's mWords30 /
  mWords3c; the table's records are what +0x3c points at). Its second argument (the pass) is not read. SetUpScissor
  stores the bounds as float fractions of the pass's size in the scissor state's rectangle words.
- New DIFF_TESTs: SG_IntervalTree, SG_DynamicTrees (tests/sg_interval_tree.cpp), SG_DynamicMarkRecords,
  SG_DynamicComputeBounds, SG_DynamicSetUpScissor (tests/sg_display_list_dynamic_paths.cpp, strategy-shaped blocks from
  the seed; ours through the hook adapters). The TS1c draw test's stand-ins for 0x3743e0 / 0x374670 stay (the paths
  are TS1g's).
- Mutants: 30 of 31 killed. The survivor is equivalent: Insert's left-right case without its first rotation (the fix-up
  loop then meets the right-left case one level up, and its two rotations give the same tree). No original bugs
  found in the row.

## TS1f notes (lane 261108p)

TS1f notes (lane 261108p, 2026-11-08). Owner check: 0x377f50 / 0x378140 (and 0x378200, which 0x378370 also calls)
work on the censor's boxes and the viewer's frame state, so they became row TS1h (0x3706a0 calls 0x377f50 through
OriginalFunction meanwhile). Library code, no entries: 0x36dc70 / 0x36e230 / 0x36db60 / 0x36e1e0 / 0x36dfc0 /
0x36d910 / 0x15ac20 / 0x377470 (std::vector by shape), and 0x376d40 / 0x3770d0 with 0x36fb20 / 0x376f80 / 0x377070
(std::vector<bool>: the matched vector<bool>::erase, pop_back, _Insert_x and _Trim call the last three). The
rectangle intersection 0x373520 is still called through OriginalFunction (its own row, TS1e notes).
- How it is reached: the drawing paths (0x374670, and 0x3743e0) call UpdateDirtyRects 0x3706a0, which with two or
  more dirty-rect frames calls the table's Update 0x372430 → Collect 0x36fc40, the helper's Collect 0x372480 and the
  censor's 0x377f50, and merges what they give into mRects / mTurboRects by side with AddRect 0x370470. 0x36fc40 is
  not strictly hood-load-only: in the reference runs it ran at hood load in all seven and at lot load / live in run 3.
  The helper's functions (0x372480 and below) never ran in the reference set. The tests call each entry directly.
- The table: one 0x24-byte record per display-list slot (resized to the owner's slot 41 count each frame; the
  constructor makes 1000), a visible bitset per frame (this and last), and the dirty rectangles with a side bit each
  (side 0 rectangles are pushed on both sides); Collect projects each item's box by its placement and the pass's
  matrix 3 (DrawItemPixelRect, the projection 0xaf22d0 through OriginalFunction), picks its side by clear mode (0: sort
  key above zero, or zero and changed; 1: odd key or changed; 2: side 0, and only mDebug's pushes), pushes changed or moved items' old and new rectangles, then
  PushVanished pushes last frame's records not seen this frame. The helper keeps two std::maps (this frame's and
  last frame's) of window id → rectangle, frame, dirty and opacity, filled by walking the main window's tree.
- ORIGINAL-BUGs reproduced: Collect's clear mode outside 0..2 keeps the previous item's side (the first item's an
  uninitialised stack byte; Prepare only sets 0..2, so the tests keep to those) and its item record index is not
  checked; PushVanished reads last frame's bitset past this frame's record count; CollectWindows does not check for a
  missing window manager; AddRect with a threshold of 0x80000000 and no element scoring above INT32_MIN reads and
  writes the list sentinel's value storage (the tests note the sentinel's storage).
- Record 0x375a20's map value has two pad bytes the game fills from the stack; ours writes zero and the tests mask them.
- New DIFF_TESTs (tests/sg_display_list_dynamic_update.cpp): SG_DynamicTableUpdate, SG_DynamicAddRect,
  SG_DynamicHelperCollect, SG_DynamicUpdateDirtyRects (through the hook adapter, with a real helper and frame state
  and a censor-shaped block). The world is three fakes: the scene (owner, geometries, subsets, node records,
  placements, pass), the window world (framework cell 0x10c9378, manager, windows) and the censor (viewer, frame state).
- Mutants: 42 of 42 killed. AddRect's "last best kept on ties" first survived the random rectangles (equal scores
  almost never happen with wide coordinates); the AddRect test's small-grid mode with repeated start elements kills it.

## TS1h and TS1g notes (lane 261108r)

TS1h and TS1g notes (lane 261108r, 2026-11-08). Owner check: 0x378370 and its callees 0x3782c0 / 0x378350 / 0x378400
and the list fill 0x378020 are all the censor's (they read its boxes and +0x28 texture), so TS1h took them (8
functions, 1.4 KB). TS1g was too big for the rest of the lane and is split at its leaves: the six item drawers and
clears done here, the three paths with 0x373a70 / 0x372150 / 0x371150 / 0x371240 / 0x373f00 left as TS1i. The
rectangle intersection 0x373520 stays an OriginalFunction call in UpdateDirtyRects and MarkRecords (no single owner;
TS1e notes).
- How they are reached: the paths call DrawCensor 0x374ad0 (0x3743e0, 0x374670), ClearRects 0x373b70 (0x3743e0,
  0x374bb0), DrawReflectionItems 0x374270 (0x3743e0), DrawItemRun 0x374350 (0x374670) and DrawItemsBy 0x374100
  (0x374bb0, 0x373f00); each is hooked, and DrawOneItem 0x3743a0 (called only by the three drawers) is hooked too.
  The censor's ListBoxRects 0x378020 and RenderTexture 0x378370 are hooked (DrawCensor's, and the original 0x374670
  calls 0x377f50 directly), the rest of TS1h in effect through them.
- Sort keys: from 11000 on an item is late (DrawItemRun's byte, DrawItemsBy's mode 7); -9998 is the screen
  reflection's (DrawReflectionItems; the censor's DrawItems skips -1 and, on pass type 3, +-9998). The marked-only
  rule (records' +0x1d, set by MarkRecords) applies from the frame state's second dirty-rect frame: in mode 2 for
  DrawReflectionItems without its byte, in modes 1 and 2 for DrawItemsBy's early picks.
- DrawOneItem applies the kept scissor state only when the byte at 0x10d9d24 is set, and nothing in the image refers
  to that byte but the read (xrefs.py; .data's zero-filled tail): in the game it never applies. ClearRects scales by
  the target's scale times its aspect, rounded once to float (NaN takes the scaled path), each coordinate the
  truncation of coordinate * scale + 0.5.
- ORIGINAL-BUG reproduced: the viewer frame state getter 0x378200 AddRefs the state the director made without a null
  check.
- New DIFF_TESTs (tests/sg_censor_dirty_rects.cpp): SG_CensorDirtyRects (censor-shaped block, viewer, COM director,
  frame states, texture, device state, variants) and SG_DynamicItemDraw (the same world with a strategy-shaped block,
  its item and record vectors, the trees and two target surfaces; DrawCensor runs each side's MarkRecords, ListBoxRects
  and RenderTexture). TS1i can reuse the strategy world.
- Mutants: 29 of 29 killed (TS1h), 44 of 44 killed (TS1g, three of them the byte adapters with random upper bytes).

## TS1i notes (lane 261108s)

TS1i notes (lane 261108s, 2026-11-08). The row's callee closure held: every callee of the eight was already ours, so
the lane was the eight and the rectangle intersection 0x373520 (cGZRect, src/gz/cGZRect.{h,cpp}, hooked; our
cGZDrawContext, cGZDrawContextRenderToHardware, MarkRecords and UpdateDirtyRects now call GZRectIntersect instead of
the original).
- How they are reached: Draw 0x373e20 calls DrawOwnPath 0x3743e0 for pass type 3 and DrawPath 0x374670 otherwise; the
  rest only from the paths. All eight are in effect through Draw (trap under the constructor's hook).
- Frames: each path first sets a dirty-rect frame count of 2 or more back to 1 when its .data byte is set (0x10d9d18
  DrawPath's, 0x10d9d19 DrawOwnPath's; zero-filled, nothing in the image writes them). Frame 0 is drawn whole (DrawPath
  only when zeroFrameRectUpdate is off and the censor's CollectDirtyRects answers 0), frame 1 clears mRedraw, from
  frame 2 the dirty-rect drawing (the counts compared unsigned).
- Two intersections: 0x373520 is strict (touching rectangles miss, the output zeroed); DrawOwnPath clips its bounds
  with cDraw2D's inclusive 0x150e20 instead.
- DrawSide's side byte indexes the pair of rectangle lists (+0x48 + 8 * side); its callers pass only 0 and 1, and the
  test draws only those.
- ORIGINAL-BUG reproduced: DrawOwnPath leaves the whole viewport's depth range words as the stack held them (the
  test skips those two words).
- Test: SG_DynamicDrawPaths (tests/sg_display_list_dynamic_draw.cpp, 2000 seeds on the TS1c draw world, each function
  alone on both sides; the TS1e-TS1g callees stood in on both sides, so our members the test stands in are
  `__declspec(noinline)`: an inlined one escapes the stand). SG_GZRectIntersect (400000 cases, outputs aliasing the
  inputs, canaries).
- Mutants: 41 of 42 killed; the survivor (DrawSide's second-side early return without its turbo test) is equivalent.
- Class check: every function of the class's range is verified (79 entries), library (std::vector / vector<bool> /
  list / tree code by shape, TS1e notes), or not the class's: the two 6-byte class-id getters 0x372250 / 0x372260
  (only the COM directors' 0x244e30 called them, and ours registers the ids from data), and the container bodies
  0x36ee00 (map constructor), 0x36ef60, 0x36efa0, 0x36f010, 0x36f070, 0x36f130, 0x36f780, 0x376b90, 0x376c10, 0x376f90,
  0x377130 (STL by shape; an stlprobe would confirm, as for 0xaa34c0).
