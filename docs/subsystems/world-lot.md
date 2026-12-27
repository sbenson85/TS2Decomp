# World-lot campaign: subsystem map and lane plan

Lane VN, 2026-11-03: the campaign's dependency-map lane (`docs/roadmap.md`, Campaign order, *Inside a campaign*). It
was a planning lane, with no `src/` work.

**Resized by lane XN, 2026-11-06**, after XJ filed the unassigned code. Sections 1 and 2 are VN's figures from run-1023
and still name the groups well; sizes and the lane list here are current. By `tools/subsystems.py --summary --no-write`:
3,589 functions and 991,813 B filed, 66,719 verified, 499,635 on evidence, 492,178 inferred, and 133,086 B more guessed in
`other`. **The campaign is 1,124,899 B in 4,045 functions (filed plus guess), 1,056,966 B to do, 578,212 B of it ran in the
reference set** (`docs/coverage.md`), 342,987 B of the filed code in run-1023.

XN moved 181 KB of tool and dialog code out to ui-game: 110,342 B filed to filed, 11,192 filed to guessed, 59,139 guessed to ui-game. How right the
inferred band was, by hand: of XJ's 562,408 B, 87.5% stayed; 10.5% was wrong, nearly all of it these tools; the rest went
to guessed bands. After the move a random sample of 40 was 40/40 right, by digest (callers, callees, strings), so about
right for planning and not independent of the rule. In the guess band 25 sampled were mostly right; doubtful: 0xd15f60 (road
textures, likely neighbourhood), 0x7e4ce0, 0x257cf0 (60 callers), 0x4c7fc0. A lane takes a guessed row after looking at it.

**Measure.** The figures come from run-1023 (`local/coverage/run-1023.json`, 2026-10-23,
`tools/scenarios/coverage-phases.txt`), joined with the current `db/status`. Bytes are executed and not done, counted
by whole groups (class, else ~owner), as in `tools/py -I tools/coverage.py queue|deps local/coverage/run-1023.json
--by group`. Edges are function-level and weighted by callee bytes.

The run's rounds:

| round | label | what runs |
|---|---|---|
| 0 | start | start-up |
| 1 | menu-idle | the main menu, steady |
| 2 | hood-load | the neighbourhood load |
| 3 | hood-idle | the neighbourhood view, steady |
| 4 | lot-load | `loadlot 6`, 300 sim frames |
| 5 | lot-live | 300 more sim frames |

**There is no lot-resave coverage run**, so the lot save and write paths, build mode and the other roof shapes were not
recorded. Lot 6 exercises:
- only two SG roof shapes (diagonal half-hipped and diagonal half-gable);
- no pool geometry (cPoolGeometryNode never ran);
- almost no routing (cTSRoute: 14 B).

Static class sizes (from `db/classes.jsonl` slot bodies) are given where the run says little. Before the roof, pool and
route lanes, run a coverage pass over a lot with pools, other roofs and a save (see section 6).

## 1. Scope

The world-lot queue is **401,018 B in 1,252 functions, 113 groups**: 12.5% of the 2,560,164 B executed and not done.
The campaign has no hard test boundaries: no not-done world-lot function calls Win32, file or Direct3D imports
directly.

**Groups** (KB executed not done; "inf" is the part filed to the group by caller ownership, so check the owner first;
"rounds" are the coverage rounds that ran it):

| group | KB | fns | inf KB | done | rounds |
|---|---:|---:|---:|---:|---|
| nTSSG::cTerrain | 28.7 | 92 | 19.4 | 0% | 0-5 |
| nTSSG::cNHoodTerrain | 27.2 | 67 | 20.8 | 0% | 2,3,4 |
| nTSSG::cFenceGeometryNode | 23.2 | 47 | 21.3 | 6% | 4 |
| nTSSG::cFloor | 22.7 | 42 | 16.6 | 0% | 2,4,5 |
| cTSRouteManager | 20.6 | 50 | 12.2 | 0% | 0,2,4 |
| nTSSG::cFenceManager | 19.6 | 39 | 12.7 | 0% | 0,2-5 |
| nTSSG::cWallManager | 14.2 | 62 | 8.1 | 0% | 0,2-5 |
| cWallGeometryNode::cWallSide | 13.9 | 15 | 12.3 | 0% | 4 |
| nTSSG::cWallGeometryNode | 13.5 | 56 | 11.0 | 5% | 4,5 |
| nPathPlanner::cPathPlanner | 12.7 | 51 | 9.1 | 0% | 0,2,3,4 |
| nTSSG::cWallCutawayManager | 11.4 | 19 | 9.7 | 0% | 0,4,5 |
| nTSSG::cFloorManager | 10.9 | 33 | 5.1 | 0% | 0,2-5 |
| nTSWorld::cWorldRoof | 10.5 | 34 | 5.1 | 0% | 0,2,4,5 |
| nTSSG::cFloorGeometryNode | 9.8 | 27 | 6.1 | 4% | 2,4,5 |
| nTSWorld::cPartitionManager | 9.5 | 60 | 3.9 | 0% | 0-5 |
| cTSNHoodTerrain | 9.0 | 11 | 1.6 | 57% | 2,4 |
| nTSWorld::cWorldDB | 8.3 | 13 | 3.7 | 73% | 0,4 |
| nTSWorld::cWorldTerrain | 8.1 | 25 | 3.4 | 0% | 0,4 |
| nTSSG::cBaseSGRoof | 7.6 | 10 | 1.5 | 0% | 4 |
| cTSWinProcLotIntro | 6.8 | 13 | 5.9 | 0% | 2,4 |
| cRZIniFile | 6.7 | 22 | 6.5 | 96% | 0,2,4 |
| nTSSG::cRoofManager | 5.8 | 20 | 2.2 | 0% | 0,2,4 |
| nTSWorld::cRoomManager | 5.3 | 20 | 3.2 | 0% | 0,2,4 |
| nTSWorld::cWallGraph | 4.9 | 23 | 2.2 | 1% | 4 |
| nTSSG::cFloorThicknessGeometryNode | 4.7 | 20 | 3.8 | 0% | 4,5 |
| nTSWorld::cWorldOutsideSupport | 4.7 | 19 | 3.3 | 2% | 0,2,4,5 |
| ~nTSSG::cDiagonalHalfHippedRoof | 4.5 | 2 | 4.5 | 0% | 4 |
| nTSSG::cAwningManager | 4.5 | 19 | 2.7 | 0% | 0,2-5 |
| nTSSG::cTerrainGeometryNode | 4.4 | 8 | 3.4 | 15% | 4 |
| nTSSG::cAwningGeometryNode | 4.2 | 11 | 1.2 | 5% | 2,4 |
| nTSSG::cBaseGeometryNode | 3.9 | 10 | 0.7 | 0% | 2,4 |
| nTSSG::cCurvedPoolManager | 3.3 | 9 | 0.4 | 0% | 0,2-5 |
| nTSWorld::cProxyManager | 2.9 | 14 | 1.9 | 4% | 4 |
| nTSWorld::cBaseRoofType | 2.8 | 10 | 0.3 | 0% | 4 |
| cTSWinProcLotInfoDialog | 2.6 | 10 | 0.3 | 0% | 2,4 |
| nTSSG::cTerrainOverlayGeometryBase | 2.5 | 12 | 0 | 0% | 2-5 |
| nTSSG::cTerrainSnowManager | 2.1 | 11 | 0.7 | 0% | 0-5 |
| ~nTSSG::cCurvedPoolGeometryNode | 2.0 | 6 | 2.0 | 0% | 2,4 |
| nTSSG::cTerrainOverlayGeometry | 1.8 | 2 | 0 | 0% | 4,5 |
| nTSSG::cTerrainGeometryData | 1.7 | 7 | 0.5 | 0% | 0,4,5 |
| nTSWorld::cWorldCurvedPool | 1.5 | 7 | 0.4 | 3% | 0,4 |
| cWallGeometryNode::cWallTop | 1.5 | 3 | 0.6 | 0% | 4 |
| nTSWorld::cStringMap\<G\> | 1.4 | 9 | 0.4 | 0% | 0,4 |
| cTSWinProcLotCatalog | 1.3 | 10 | 0 | 0% | 2,3,4 |
| nTSSG::cPoolManager | 1.2 | 6 | 0 | 0% | 0,2-5 |

**The tail is under 1.2 KB a group, about 22 KB in all:**
- Templates:
  - two cSerializableMap copies (proxy manager: 1.2 + 0.4);
  - c3DArray\<T\> for cRoomIDTile, cFloorPatternStorageTile, cFloorPatternRotationTile, cDeckFoundationMarkerTile,
    cFloorVisibilityTile, float, cAwningTile and byte (0.3-0.7 each);
  - c2DArray\<tVertPaintInfo\> 0.8 and c2DArray\<E\> 0.2.
- Small classes and pieces:
  - cRugManager 1.1, cTSLot 1.1, cTerrainCutoutObjectManager 1.0, cRugGeometryNode 0.8, cTerrainCutoutObjectGeometryNode
    0.4;
  - the path planner's pieces: cQuadTreeCell 0x206160 and cPathPlanner (the nodes, cells, the whole search, and all of
    cQuadTree, the planner and its path builder included, are done: WL-P1a to WL-P1f2b);
  - the wall graph's pieces: cWallLayer 0.6, cVertexLayer 0.5, cWallEdge 0.4, cFencePostLayer 0.4, cWallVertex 0.3,
    cWallSection 0.2;
  - the paint alpha texture strategies (1.6);
  - the cWallGeometryNode, cFenceGeometryNode and cFloorThicknessGeometryNode pieces;
  - cFloorColorGrid 0.3, cTerrainShadeLight 0.2, cWallDiffusionManager 0.3, cTSUserToolElevator 0.2, cTSLotThumbnail
    0.6, cTSTerrainPaintEntry 0.6, cBasePolygon 0.05;
  - the roof destructor groups (~cDiagonalHalfGableRoof 1.1, ~cBaseDiagonalRoof 1.0, ~cDiagonalPagodaGableRoof 0.3);
  - cGableRoofType 0.5.
- STL residue under done owners (~std::_Tree_val, ~cTSLotInfo, ...) is 100% done and is counted here only by
  inference.

**Filed here but belonging elsewhere:**
- The tools and UI procs: **moved to ui-game by XN.** The rule now files cTSUserTool* and the lot dialogs and panels there.
- cRZIniFile (6.5 KB) is in framework-gz now.
- cTSNHoodTerrain's rest (9.0 KB, 57% done) is neighbourhood's class, but it sits on cNHoodTerrain; take it with lane
  WL-NT below.

**Filed elsewhere but world-lot by structure** (take them with their family):
- cMergedGeometryNode (scenegraph, a cBaseGeometryNode subclass);
- cLightSnowGeometryNode (scenegraph, a cGeometryNode subclass beside cTerrainSnowGeometryNode);
- cPoolWaterGeometryNode (unassigned);
- the gable polygon classes cEven/OddTriangle{First,Second}{Gable,HalfGable,Hipped,HalfHipped,Mansard} (scenegraph or
  unassigned) and their unnamespaced copies (world-lot);
- cGableRoof (labelled scenegraph by its callers; it is the roof family's base shape).

cNHoodFloraGeometryNode (neighbourhood) is also a cBaseGeometryNode subclass, but stays in neighbourhood.

**Already done:**

| class or group | functions verified | test |
|---|---:|---|
| nTSWorld::cWorldDB (standalone shape, lane JC) | 105 | tests/world_db.cpp |
| TSWorld group (QI, GetGZCLSID and small slots of cWorldTerrain, cWorldRoof, cWallGraph, cPartitionManager; cProxyManager's moved to the class; the wall-graph slots moved to the classes) | 10 | tests/world_ts_world.cpp |
| cTSNHoodTerrain | 56 | tests/ts_nhood_terrain.cpp |

Status files also exist for cTSLotInfo, cTSNHoodOccupantManager, nTSSGNHoodOccupantManager, WorldMessageData and
PathAttributes. In nGZSceneGraph, cGeometryNode (D3) is done: it is the base of 17 world-lot nodes, ctor 0xa3dd80.

## 2. Dependencies

In the campaign graph, world-lot owns 401,018 B, calls out 37,774 B, is called in for 53,420 B and has 1,488 internal
edges. Bottom-up it sits at position 6, after other-ts and before the scenegraph. Calls into later campaigns total
28,659 B: scenegraph 15,238, unassigned 3,522, ui-game 3,462, neighbourhood 3,079.

The campaign is inside the big cycle {animation, neighbourhood, objects, scenegraph, ui-game, ui-windowing, unassigned,
world-lot}. Its lightest edges are animation -> world-lot (4,615) and neighbourhood -> world-lot (5,200).

### After the resize (XN, 2026-11-06)

The tables below are VN's, from run-1023 at its filing, and they name the groups well; these are the totals now. Static
direct calls of filed code:

| out to | calls | callees | B | not done |
|---|---:|---:|---:|---:|
| framework-gz | 1,828 | 108 | 8,105 | 2,406 |
| other | 1,128 | 252 | 38,941 | 37,730 |
| scenegraph | 716 | 138 | 19,510 | 4,165 |
| rendering-gfx | 163 | 35 | 4,921 | 13 |
| ui-game | 42 | 3 | 284 | 10 |
| objects | 35 | 9 | 3,447 | 3,240 |
| simantics-vm | 31 | 11 | 1,392 | 367 |
| persist-dbpf | 30 | 8 | 3,970 | 3,506 |

Called in by: scenegraph 211 calls from 107 callers, other 138 from 120, ui-game 36 from 31, audio-video 19, neighbourhood 17,
cas 17, animation 14, objects 13.

**The 381 upward calls to ui-game weren't a dependency.** XJ filed part of the build and lot tools here and part in
ui-game: cTSUserToolFireplace, Object, Roof, Wall, FloorPattern, TerrainPaint and TerrainSculpt and the lot dialogs here,
their bases (cTSUserToolObject, the ground cursor, buy-build and ground-based tools, cTSWinProcGrid, cRZWinProc4,
cTSWinProcPopup) and Awning, Stairs, Water and CurvedPool there. Those calls were the tools calling their bases. With
the tools moved, filed code makes 42 calls to 3 callees (284 B), 10 B not done. Counting guesses too, 106 calls to 27
callees, 5,122 B, which are misfiled small helpers: FreeStringBuffer 0x152b80 (39 calls, 127 B, a foundation helper filed
through group-majority:AppDebugger), GetCachedSingleton_10cc45c 0x212e61 (22), and the module of unnamed helpers at
0x7dd000-0x7f3000. XO filed all three: FreeStringBuffer is framework-gz, the other two are the next section's. There is
no real call up.

What the lanes need from unfinished campaigns is small and mostly one lane at a time (distinct callee bytes, not done, by
lane cluster): scenegraph at most 2,641 (roof nodes), usually under 1 KB; that module and shared helpers 1-5 KB each;
persist-dbpf 4,063 (WL-L only).

### The helper module 0x7dcb60-0x7f45c0 (XO, 2026-11-06)

Once "the module of unnamed helpers". It isn't generic strings and containers: it is **nTSWorld's helper module**, 88 KB
of free functions and small value classes over `cIWorldDB`, plus object placement. The evidence: the cached global
0x10cc45c that 95 of its 363 functions use is service 0x4a037ee3 / iid 0x49ff7d6f, our cWorldDB; nTSWorld::cDllCOMDirector
sits inside it (0x7e5b50) and nTSWorld::cBaseDiagonal, the first roof class, starts at 0x7f45c0, the byte after it ends. It
starts after cTSKissingPointsPersonalStringDialog (0x7dcb5b), and it is aligned at 16 bytes where the ui-game classes before
it are packed. No vtables; two strings. So nothing in the map could place it: the call graph filed it by whoever called
most, ui-game for a third of it. The map now files it by address, `band:` (`db/subsystem-bands.jsonl`; docs/subsystems.md).

| cluster | range | fn | KB to do | what it is | not-done callees outside |
|---|---|---:|---:|---|---|
| tile maths | 0x7dcb60-0x7ddea0 | 54 | 3.7 | position to tile and back (0x7dd9d0, 70+ callers), quadrants, angles, 16.16 fixed; some verified, group SimAnticsGeometry (stays simantics-vm) | framework thunk |
| tile predicates | 0x7ddea0-0x7e4000 | 94 | 24.0 | walls, floors, fences, objects and terrain on a tile, through cIWorldDB | 1 KB: 0x256950, 0x257cf0, 0x2c9bd0, 0x350e40 |
| heights | 0x7e4000-0x7e5b50 | 16 | 6.0 | GroundHeightAt 0x7e4680 (1.4 KB, levels, slopes), roof height, the rest | framework thunk |
| placement validator | 0x7e5fd0-0x7eec00 | 37 | 32.0 | **objects**: Validate 0x7e8c60 (SimAntics, Lua, tools), position blocked 0x7e7e00, snap search; object slots, QI 0x5a6216f6 | 0.7 KB |
| tile rects | 0x7eec00-0x7ef640 | 17 | 2.2 | tiles of a box, tile-edge records | framework thunk |
| catalog accessors | 0x7ef640-0x7efa00 | 30 | 0.8 | catalog entry (cITSGlobals slot 16, slot 19) kind and flags, thin wrappers | none |
| SnapState | 0x7efa00-0x7f0e00 | 31 | 4.6 | **objects**: the placement result, four maps, position record 0x7eff40, add 0x7f0720; 0x7f0c00, 0x7f0ca0 done (SimAntics) | 0.3 KB |
| iterators | 0x7f0e00-0x7f1df0 | 49 | 3.5 | tile box iterator 0x7f12a0 / 0x7f1840 and small value classes | framework thunk |
| wall accessors | 0x7f1df0-0x7f29a0 | 16 | 2.8 | through slot 39 GetPartitions | 0.1 KB |
| tile edges | 0x7f29a0-0x7f45c0 | 14 | 6.7 | 1/16 inset geometry of tile edges, the tail (read lightly) | 0.3 KB |

**It's a shared layer, and it's a leaf now.** Every cluster's callees are cWorldDB (verified), the framework, the world's
sublayers through their interfaces, and each other. What each campaign calls of it, distinct not-done callees from filed
not-done callers: ui-game 20.8 KB (111 functions), world-lot 19.9 (131), scenegraph 6.7 (50), objects 5.5 (29), animation
4.5 (28), simantics-vm 3.7 (10), lua-scripting 2.0, rendering-gfx 1.6, audio-video 1.3, sim-person 0.6, sim-core 0.4. So
what lanes have been faking, one at a time, is one 50 KB world layer. The lanes, before WL's tool lanes and, for WU-1, worth
having before scenegraph's world-facing lanes:

| lane | clusters | KB | needs | risk | model |
|---|---|---:|---|---|---|
| WU-1 | tile maths, tile rects, catalog accessors, iterators, heights | 16.2 | fake cIWorldDB in the global 0x10cc45c, or our cWorldDB; a fake catalog in cITSGlobals | low: mostly pure; 0x7e4680 is the one with thought in it | Sonnet medium | **Done: part 1 (lane RY) tile maths and catalog accessors, fixture tests/worldfx.h; part 2 (lane YA, ran as RZ) tile rect leftovers, wall catalogue helpers, GroundHeightAt and the ground predicates, the iterators, the heights queries (src/world/WorldHeights.cpp, WorldHeightQueries.cpp, WorldIterators.cpp, WorldTileRects.cpp, WorldCatalog.cpp; the grid world fixture tests/worldgrid.h); then the effects' world colliders and the plane collider (below). Left mapped: 0x7f1a30. 0x7dd770 and 0x7ddcf0 call the partitions service: WU-2.**
| WU-2 | tile predicates | 24.0 | WU-1 | medium: unnamed slots of the world's sublayers (partitions, roofs), the fence and wall bit meanings | Opus for the first third, then Sonnet |
| WU-3 | wall accessors, tile edges, the last of the director (0.7) | 10.2 | WU-1 | medium: edge geometry | Sonnet medium |
| SP-1 | SnapState, footprint rects 0x7e95b0, 0x7e9050 | 7.2 | WU-1; the node allocators are already understood (simantics.md) | low | Sonnet medium |
| SP-2 | the validator | 29.4 | WU-1 to 3, SP-1; a fake object with slots to 0x4d4 | high: 4 KB bodies, 0x7e9e40, 0x7ebff0, 0x7eced0, and the error codes | Opus |

Total 87 KB. SP lanes are filed under objects: they call objects through slots, and Snap and the tools call them.

Filing check: 25 functions read by hand, seeded random across the five bands (0x7f12f0, 0x7ef260, 0x7e6ba0...): 25 belong
to the module, no generic helper from elsewhere. The world-lot and objects split inside it is my judgement of what the
code does, not something the module's layout shows; 0x7e72b0 and small ones like it could go either way. Those samples
are reads of the code, but they were picked inside bands drawn from the same reading, and most of the other functions
I saw only as one-line digests, which show their neighbours, so they aren't an independent check of the address rule.

### The effects' world colliders (lane YA, ran as RZ, 2026-11-08)

The particle effects collide with the world through six objects of ?A0x65722b7a that the registrar 0x3a3c30 (called by
cTSSGSystemInit) names in the effects manager: the constraints pinToFloor / pinToTops / pinToPools (slot 3 Apply) and the
colliders wallsAndFloors / walls / floors (cITSEffectsCollider: slot 5 Collide 0x3a30f0 takes both points to the world,
the distance `context[+0x4c] * 0.5 * radius`, then slot 7 CollideWorld). Floors: CollideFloors 0x3a35e0 (falling against
the floor over the ground under `from`, rising against the ceiling under the level above, level against the floor under
`to`; each misses over to the other surface). Walls: CollideWalls 0x3a39e0, the placement service's wall object slots 21
(sphere) and 19 (segment). All in src/world/WorldColliders.cpp, hooked, test tests/world_colliders.cpp.

- GetStateSize 0x3a3c20 and CopyState 0x3a35b0 are folded across six classes: common_system's (lane LF), inherited.
- The floors' rising crossing measured from min(ceiling ground, from.z) only differs from one measured from from.z at the
  top level (below it, the level scan 0x7e28d0 only stops at a level whose next level's ground is at least from.z + 0.01),
  where the level above is outside the world and HasFloorOrGroundAt is false: unobservable.
- cTSSGSystemInit (src/sg/cTSSGSystemInit.cpp) still calls 0x3a3c30 as an original: the coordinator switches it.

The plane collider cTSPlaneCollider (the effects manager's "plane", src/world/WorldPlaneCollider.cpp): a parallelogram,
its state 0x78 bytes (unit normal, d, the four corners, the placement for Draw). Collide tests the move against the plane
raised by the radius, the crossing inside by an even-odd edge count on the normal's dominant projection. Its four slot
bodies are hooked at their RVAs (one reference each, vtable 0xe8ce50); cTSEffectsManager::Init still builds the object.
Test lessons (tests/world_plane_collider.cpp): the operand order of the fx helpers only shows with NaNs of both signs in
both operands, and `-1.0f * NaN` keeps the NaN's sign, so build signed NaNs from bits; the edge-count thresholds (dv
over 1e-6, u >= 0) need an edge leaning by a hair off the projection axis with straight-down moves that keep their bits.

### Out of world-lot

| into | B | what (callee groups, B) | state there |
|---|---:|---|---|
| scenegraph | 15,238 | ~cGeometryNode+1 2,760; cLightMapManager 1,509; cOverlayNode 1,324 (11 callees); ~cIndexedMeshBuilder 756; gable polygons (cOddTriangleFirstGable 613, cEvenTriangleFirstGable 610, the Second ones ~190 each: from ~cDiagonalHalfGableRoof); ~cGeometryDataContainer 601 (from cPathPlanner); cGableRoof 583 (from cRoofManager); cSceneManager 569; cWaterGeometryBuilder 540 + 403 (from cTerrain); ~cShadowManager 458; ~cGeometryNode 408; small: cIndexedMeshBuilder+4, cShapeRefNodeImpl, cShape, cTSWinSceneGraph, cLightingManager, cGeometryBuilder, cCompositedTextureUpdateStrategy, cCompactorBuilder, cExplicitBoundNodeT, cLightT, cExplicitShearBoundNode, cViewerRefNodeImpl, cRayQueryNearerStrategy, cLotImposter, cDiffusionManager | nGZSceneGraph implementation-complete (cGeometryNode, builders, data container ours). Open: nTSSG later clusters (lighting 202 KB incl. cLightMapManager / cShadowManager, lot geometry cluster: cOverlayNode, cLotSkirt; TSSG system; camera) |
| shared-utility | 4,495 | cTSUserToolObject ~1.3K, ~cTSEffectCheat+5 441, cTSUserToolRoof helpers, cRZStringVector, cGZDrawContext, cTSDecalDescription, property-set serializer, cBaseParser, cProcessDeformationsBuilder | foundations campaign; mostly mis-filed tool/effect helpers |
| unassigned | 3,522 | cGZPersistResourceManager 415, cApplyShaderProgramConstants 322, std helpers, cTSUserToolFlattenLot, cTSPatternCatalog, cTSPerson, the hipped polygon helpers | triage |
| ui-game | 3,462 | cTSWinProcGrid 1,602, cRZWinProc4 727, cTSWinProcFamilyDetails 445, cTSMainToolbar getters | all from the UI procs, now filed in ui-game (XN); see *After the resize* |
| other-ts | 3,303 | cTSPatternBase 1,480 (from cTSTerrainPaintEntry), cTSDecalEffect 776, cTSDataTables, the cTSProduct* catalogue products (wall, fence, roof pattern, deck foundation, terrain paint) | other-ts is not a campaign; the products are catalogue data |
| neighbourhood | 3,079 | cNHoodFloraGeometryNode 2.0K, cTSWinProcNeighborhoodUCP 646, cNHoodOccupantManager 369 | neighbourhood follows world-lot |

### Into world-lot

| from | B | what |
|---|---:|---|
| scenegraph | 23,745 | cBaseSGRoof 6,160 (from cGableRoof, really intra-family); ~cDiagonalHalfHippedRoof+9 2,567 (from ~cGableRoof); ~cWorldRoof+13 1,403 (lighting, lightmap, shadow); ~cBaseSGRoof+8 1,342; cTerrain 922; ~cFenceManager+9 661; cWorldRoof 589; ~cCurvedPoolGeometryNode+2 584 (from cMergedGeometryNode); cNHoodTerrain ~1.1K; cFloorManager 538 (cTSWinSceneGraph, cTSSGSystem); ~cPathPlanner+15 521; cGableRoofType 453; then decals, awning, rug, floor colour grid, wall diffusion, partition, route, room, outside support |
| unassigned | 19,097 | mostly "(none found)" callers: virtual or COM entry points (cNHoodTerrain 1,650, cFenceGeometryNode 1,334, cWorldTerrain 784, cFloorManager 784, cTSRouteManager 723, ...); PrimRObject, PrimTObject, cPinToFloorConstraint, cChoreoQueue, cTSPerson |
| neighbourhood | 5,200 | cNHoodFloraGeometryNode -> cBaseGeometryNode 2,462, awning and curved-pool helpers; cTSWinProcNeighborhoodUCP -> LotInfoDialog / LotCatalog |
| animation | 4,615 | nTSSG::cObject / cAnimatable -> ~cWorldRoof+13, cFenceManager, cWallManager, cPartitionManager, cWorldOutsideSupport, cRoomManager, cCurvedPoolManager; nGZSceneDBAnim -> ~cPathPlanner+15 |
| ui-game | 3,797 | cRZWinProc4 / cTSUIDialogManager -> the lot UI procs; cTSMainToolbar, cTSUIModeBuild -> cFloorManager, cWorldRoof, cFloor, cWallCutawayManager |

### Cut edges

These follow the roadmap (scenegraph first; its calls into world-lot's geometry are the cut).
1. **world-lot -> nTSSG later clusters** (cLightMapManager, cShadowManager, cLightingManager, cOverlayNode,
   cSceneManager, cLotImposter, cDiffusionManager, cTSWinSceneGraph): about 6 KB. They stay original calls in
   world-lot's tests, behind recording fakes of the managers' interfaces. These clusters are open in the scenegraph,
   and world-lot doesn't wait for them.
2. **world-lot -> other-ts products and patterns** (3.3 KB): fakes. The catalogue lookups return product records the
   test plants (section 6).
3. **world-lot -> neighbourhood** (cNHoodFloraGeometryNode, UCP): original calls. Neighbourhood follows.
4. **Callers into world-lot** (animation, unassigned prims, ui-game): not world-lot's concern. They reach our code
   through hooks.
5. **Inside the campaign**, the one real cycle is roofs: cGableRoof (scenegraph-labelled) <-> cBaseSGRoof <->
   cWorldRoof. Take the roof family as one track (lane WL-R0 first).

**Internal edges** (`deps --pair world-lot,world-lot`): the heaviest callee groups are:
- cNHoodTerrain helpers 20.2 KB (from cNHoodTerrain, cFloor, cTerrain);
- cTerrain 19.4 (from cTerrain, cNHoodTerrain);
- cFenceGeometryNode 15.1 + 6.1 (from fence node and manager);
- cFloor+1 12.9 (from cFloor, the floor and thickness nodes);
- cWallSide+1 11.7, cFenceManager 11.1, cTSRouteManager 10.9, cWallCutawayManager 9.5, cWallGeometryNode 9.5,
  cPathPlanner 8.5, cWallManager 7.6.

cPartitionManager (4.3 KB) is called from route, fence, wall and partition code, so it is a leaf for them.

Inferred owners to recheck:
- ~cWorldRoof+13 (1.4 KB) is called from floor, wall, outside support and lighting: probably a shared tile helper, not
  roof code.
- ~cCurvedPoolGeometryNode (1.1 KB) and +2 (1.0 KB) are called from wall and fence code.

## 3. Template families and shared layouts

Sizes are the to-do slot bodies of the class's vtables (static, `db/classes.jsonl`). "Unique" means not shared with
another family member.

**F-a. nTSWorld storage templates.**
- c3DArray\<T\>: 8 copies, 7 slots, 0.7 KB each.
- c2DArray\<T\>: 2 copies.
- cSerializableMap: 2 copies.
- cStringMap\<G\>: 1.4 KB.

That is about 5.4 KB executed, 7.5 KB static. Ordinary practice does one template, one lane, one test per body with a
case per copy (as scenegraph F1). These are not a trial family: there is nothing to reuse beyond the template itself.

**F-b. cBaseGeometryNode family.** All members derive from cBaseGeometryNode (0xdb7d80+0:56) on nGZSceneGraph's
cGeometryNode (D3, done).
- cBaseGeometryNode itself: 61 to-do slots, 3.9 KB.
- 3.45 KB of its slots are inherited unchanged by every member.
- Two sub-shapes:
  - **At +0:** cFenceGeometryNode (74 to-do / 5.0 KB static, 41 unique, 1.4 KB) and cPoolGeometryNode (57 / 4.8 KB, 24
    unique, 1.2 KB); also cMergedGeometryNode (scenegraph-filed) and cNHoodFloraGeometryNode (neighbourhood).
  - **At +4**, behind an interface vtable at +0 and with a nested `c*GeomPart : cRZUnknown`, 6 vtables, 110 slots,
    38 done each:

    | member | to-do slots / static | unique slots / B | executed KB |
    |---|---|---|---:|
    | cRugGeometryNode | 72 / 9.5 KB | 14 / 4.8 KB | 0.8 |
    | cTerrainCutoutObjectGeometryNode | 72 / 8.6 KB | 14 / 4.0 KB | 0.4 |
    | cCurvedPoolGeometryNode | 74 / 7.8 KB | 38 / 3.8 KB | 2.0 |
    | cAwningGeometryNode | 56 / 6.7 KB | 21 / 3.1 KB | 4.2; plus cAwningPiece and c3DArray\<cAwningTile\> |

    Rug and terrain-cutout share 58 slot bodies, so they are near copies. Curved pool and awning share 35-36 with the
    rest.
- Differences between members: the GeomPart's geometry builder (rug quad, cutout mask, curved pool shell, awning tiles)
  and the manager that owns the node.
- Each node has a manager of its own: cRugManager, cTerrainCutoutObjectManager, cCurvedPoolManager, cAwningManager.
  The managers share no base (below).
- **Lane 261206z (WL-1) done:**
  - cTerrainCutoutObjectGeometryNode and its part as real classes (`src/sg/cTerrainCutoutObjectGeometryNode.{h,cpp}`).
    All 11 hooks `verified` by `TerrainCutout_GeometryNodeConstruct` and `TerrainCutout_GeometryNodeOps`
    (`tests/world_terrain_cutout.cpp`, mutants 19/19); the part is nested in the node, as its RTTI names it.
  - cTerrainCutoutObjectManager (`src/sg/cTerrainCutoutObjectManager.{h,cpp}`): 13 functions `verified` by
    `tests/world_terrain_cutout.cpp`.
  - cBaseGeometryNode's deleting destructor 0x315a10: `verified`.
  - The node's Rebuild 0x316870 and RemoveSource 0x317970 are bodies shared with the rug node, so they are not hooked
    here.
- **Lane 261215j (standalone lot-geometry unblockers) done:**
  - `cMergedGeometryNode` + `cMergedGeometryNode::cPiece` (`0xdb9e18`, `src/sg/cMergedGeometryNode.{h,cpp}`): converted
    `cPiece` to a real C++ `cRZUnknown` subclass (vtable registered in `tests/vt_pairs.cpp`; folded deleting destructor
    `0x34b6f0` shared with `cNHoodFloraGeometryNode::cFloraOccPiece` recorded unhooked `verified` via
    `SG_MergedGeometryPiece_Slots`), replaced all 3 `GameAddress` string literals (`0x1004880` `"%s_sub[%s]"`, `0x1004884`
    `"%s_%x_%d"`, `0x1004888` `"_sub["`), replaced raw `VirtualCall` slot 55 with typed `GroupBounds(...)`, and switched
    map keys to `const void *` -> **0 `shape.py` findings**, **0 `slotaudit` unaccounted slots**.
  - `cTerrainCutoutObjectGeometryNode::BuildPart` (`0x32da50`, 1,219 B): implemented natively in
    `src/sg/cTerrainCutoutObjectGeometryNode.cpp` (`AddSource` `original_calls: []`, `in_effect: "callers"`, trapped in
    `src/hook/trap_table.cpp`), eliminated `AddSource`'s `ptrword` cast -> **0 `shape.py` findings**; `verified` by
    `TerrainCutout_BuildPart` (300 seeds) + `TerrainCutout_BuildPartNoGeometry` (empty-buffers `ORIGINAL-BUG` guard),
    20/20 fresh mutants killed across 4 sequential batches (`r1`–`r4`).

**F-c. Roof family.** The largest repetition in the campaign, and mostly not executed.
- **SG roofs.** nTSSG::cBaseSGRoof : cRZUnknown has 11 to-do slots, 8.6 KB static (7.6 KB executed); cBaseSGRoofSnow
  derives from it.
- **The shapes.** 21 shapes plus a *Snow variant of each: Gable, GlassGable, TallGable, PagodaGable, HalfGable,
  PagodaHalfGable, Hipped, PagodaHipped, HalfHipped, Mansard, Conical, Dome, Octogonal, DiagonalGable,
  DiagonalTallGable, DiagonalHipped, DiagonalPagodaHipped, DiagonalHalfHipped, DiagonalHalfGable,
  DiagonalPagodaGable, DiagonalPagodaHalfGable.
- **Shape layout.** Each shape has vtables at +0 (24-25 slots), +20 (the nTSWorld roof type, 21-23 slots) and +28
  (tRoofObject, 2).
- **Unique to-do per shape** is 1.4-10 KB: Conical 1.4, Gable 4.0, Mansard 5.0, Hipped 5.8, DiagonalHalfHipped 6.1,
  HalfHipped 10.0.
- **Roof types.** nTSWorld::cBaseRoofType (2.5 KB static) has 15 types, 1.5-10 KB each (HalfHippedRoofType 10.2,
  HippedRoofType 6.1, DiagonalHalfGableRoofType 5.6, ...). The diagonal ones sit under cBaseDiagonalRoof.
- **Polygons.** nTSSG::cBasePolygon -> cBase{Even,Odd}Triangle{First,Second} -> {Gable, HalfGable, Hipped, HalfHipped,
  Mansard}. That is 20 classes of 0.9-2.1 KB, plus about 10 unnamespaced copies of about 0.9 KB.
- **Size** (XN, summed): lanes WL-R0, R1, RF1, RF2 and RS are 236 KB, filed plus guess, replacing VN's 200-250 KB estimate.
  46.5 KB of that ran in the reference set, about 17 KB in run-1023.
- This is the campaign's candidate for intervention B (a generator), and it should wait for:
  - cBaseSGRoof and one shape done by hand (lane WL-R1);
  - a coverage run over a lot with several roof shapes, because executed bytes don't justify the rest yet.

**F-d. Terrain overlay family.**
- Members: cTerrainOverlayGeometryBase (2.1 KB, nothing unique), cTerrainOverlayGeometry (1.8 unique),
  cFloorOverlayGeometry (1.4), cLotSkirtOverlayGeometry (1.5), cNHoodTerrainOverlayGeometry (0.7).
- 9 slots (1.75 KB) are shared by all five. That is about 5 KB executed, 15 KB static.
- Small enough for one ordinary lane, so the trial would add nothing.

**F-e. Managers (a pattern, not a family).** cWallManager, cFloorManager, cFenceManager, cRoofManager, cPoolManager,
cRugManager, cAwningManager, cCurvedPoolManager, cTerrainSnowManager and cTerrainCutoutObjectManager share a shape, not
a base:
- each is `nTSSG::cI<X>Manager` at +0 plus cIGZMessageTarget2 at +4 (4 slots);
- a few slot bodies are folded across them (0x145260, 0x308f40);
- what they share is the fixture: message dispatch, a cWorldDB-backed lot and the node factory. That makes them the
  main consumers of section 6's fixture.

**F-f. Direct cGeometryNode subclasses** (not a family: they share only D3's base, which is done):
- cFloorGeometryNode (3.9 KB own, 7 vtables), cWallGeometryNode (2.5 plus cWallSide / cWallTop / cWallPiece),
  cTerrainGeometryNode (0.7), cTerrainSnowGeometryNode (5.2), cFloorThicknessGeometryNode (0.9);
- also cLightSnowGeometryNode (scenegraph) and cPoolWaterGeometryNode (unassigned).

*Parked (`notes/decisions.md`, 2026-11-03: the trial runs on the first family of 3+ members of the foundations and
rendering closure audit, not here). The members are now in lanes WL-1, WL-B1 and WL-B2. This nomination and its cost
table are history.*

**Nomination for the family-reuse trial: F-b's four +4 nodes** (rug, terrain cutout, curved pool, awning):
- They meet the rules: they are not yet implemented, they share the cBaseGeometryNode layout and the GeomPart
  arrangement, and one fixture serves all four (geometry node at +4, devfx device, a planted lot).
- The first lane, WL-1, is the "first member": cBaseGeometryNode plus the frozen fixture. The four nodes are the
  consumers.
- Managers stay out of the member lanes, so the measured unit is the node class.

Per-member costs as an ordinary lane would see them (from the cConvexT curve: first about 2x the median of the later
members; lanecost medians Sonnet medium $6.3, Opus $13.1):

| member | model | ordinary estimate | why |
|---|---|---:|---|
| WL-1 cBaseGeometryNode + fixture (first member) | Opus | $13 | new fixture, the +0/+4 layouts, 3.45 KB of inherited slots |
| cAwningGeometryNode (+ cAwningPiece) | Sonnet medium | $7 | most executed, tile array |
| cCurvedPoolGeometryNode | Sonnet medium | $6.5 | 38 unique slots |
| cRugGeometryNode | Sonnet medium | $5.5 | 14 unique, 4.8 KB |
| cTerrainCutoutObjectGeometryNode | Sonnet medium | $4.5 | 58 slots shared with rug |

- Ordinary family estimate: $36.5 (consumers $23.5).
- Pilot cap: $36.5 + $13 = **about $50**.
- The trial is "promising" if the four consumers total at most about $18.8 (20% under $23.5).
- Alternates if the coordinator prefers executed bytes: cFenceGeometryNode and cPoolGeometryNode (the +0 sub-shape). Fence
  is 23 KB executed, but 21 KB of that is inferred, so it is an owner-check risk rather than a clean member.

## 4. Class order and lane list

Order rule: `notes/decisions.md` 2026-11-01. Families and shared layouts come first, then classes from the leaves up,
each class whole. Lanes are clusters of 20-60 KB (XN, 2026-11-06), because a lane's merge, mutants and validation are a
fixed cost; a split needs a real dependency or risk. KB is to do, static, whole classes, filed plus guess. "Ran" is the
reference set, counting a class's done rows too (`docs/coverage.md`). Figures come from the filing after XN's moves,
with unnamed functions given to the class of their callers; they don't count code still filed in other campaigns, which
the row names with a +.

XN checked the order against run-time calls between these clusters over the reference set, and VN's layers hold:
storage and partition first (cPartitionManager <-> storage 1,221 + 605 B; walls -> partition 5,324), terrain leaves
below the structure nodes (fence -> leaves 2,462, floors -> leaves 2,310), roof shapes -> types 2,239, routes -> path
planner 5,850. The 1,425 B edges from fence and from the awning, pool and rug nodes to neighbourhood terrain are one
shared helper, not a dependency on WL-NT.

Tracks after WL-0 and WL-1:
- **world data:** WL-2, WL-3, WL-4, WL-4S;
- **nodes:** WL-B1, WL-B2;
- **roofs:** WL-R0, WL-R1, then WL-RF1, WL-RF2, WL-RS;
- **structure:** WL-F, WL-W, WL-FL;
- **terrain:** WL-T, WL-NT;
- **path:** WL-P1, WL-P2, WL-P3;
- **catalogue:** WL-L.

Lanes on different classes can run two at a time when they share no files.

| lane | classes | KB | ran | needs | test world | risk | model |
|---|---|---:|---:|---|---|---|---|
| WL-0 | **Storage templates and wall-graph pieces.** c3DArray\<T\> (8 copies), c2DArray\<T\> (2), cSerializableMap (2), cStringMap\<G\>; cWallLayer, cVertexLayer, cFencePostLayer, cWallEdge, cWallVertex, cWallSection; cWorldDB's remaining 7 slots and its inferred residue (~cWorldDB+2, owner check). **Lane VO done:** c3DArray (ten copies, 37 functions) and cVertexLayer + cFencePostLayer (22 functions), sections below. **Lane VP done (WL-0b part):** cWorldDB calls our cVertexLayer, StoreVTable returns its target, c2DArray\<tVertPaintInfo\> + 0x4af570 (6), cSerializableMap GUID copy + shared bodies (6). **Lane VQ done (WL-0c):** cSerializableMap string copy, cStringMap\<G\> (8; cWorldDB's pattern table is ours), cWallLayer (13), sections below. **Lane VR done (WL-0d):** cWallEdge (27), cWallSection (4), cWallVertex (8), section "Wall graph". **Lane 261206y done:** cWorldDB Load 0xd0fb30, Create 0xd0ef80 and their 13 helpers, VisibilityFromBytes, SetUpStatics, ShiftLevels (with c3DArray::ShiftLevels), RebuildDerived (12.6 KB); the five helper hooks are gone. **Left, mostly guessed:** cWorldDB thunks / residue. cWallLayer's setter 0x820080 and cStringMap AddUse 0x814b40 / RemoveUse 0x8176e0 verified by lane 261207j (WL-2b); the cStringMap helpers 0x8135e0 / 0x8138a0 / 0x814130 / 0x814080 are std::map bodies (library, not ours) | 24.1 | 15.3 | - | plain + our cWorldDB (tests/world_db.cpp) | low: hook per copy, check `shared_vf_*` | Sonnet medium |
| WL-1 | **Done (lane 261206z): lotfx and lotfx_node built, the cutout manager and node verified.** **lotfx fixture, cBaseGeometryNode and terrain cutout** (section 6). cBaseGeometryNode 5.5, both sub-shapes' layouts (+0, +4 with GeomPart) written down here; cTerrainCutoutObjectGeometryNode 6.9, its manager 2.4 as the first consumer | 14.7 + fixture | 6.7 | WL-0 (planted grids) | lotfx: sgfx node world + devfx + planted cWorldDB lot | medium: every later lane uses the fixture | Opus |
| WL-2 | **Partition, wall graph, rooms.** cPartitionManager 26.3, cWallGraph 18.1, cRoomManager 10.1. **Lane 261207e done (WL-2a):** cWallGraph (52 rows, 17.2 KB) and cRoomManager (27 rows, 7.3 KB) verified, section "Wall graph and rooms". **Lane 261207j done (WL-2b):** cPartitionManager, section "Partition manager" | 53.3 | 25.5 | WL-0 | lotfx world half (no device) | medium: big static class, graph invariants | Opus |
| WL-3 | **cWorldTerrain (lane 261207d) and cWorldPool / cWorldCurvedPool / cWorldOutsideSupport (WL-3a, lane 261207f) done; cProxyManager done (lanes 261208o, 261208r; see "cProxyManager").** **World components.** cWorldTerrain 17.8, cProxyManager 8.4, cWorldOutsideSupport 6.6, cWorldPool 6.3, cWorldCurvedPool 3.3, cSupportChanged 0.5 | 42.6 | 18.6 | WL-0 | lotfx world half | low-medium | Sonnet medium |
| WL-4 | **Terrain geometry leaves.** The overlay family F-d, cTerrainGeometryNode 6.1, cTerrainGeometryData 3.5, cFloorColorGrid 1.5, the paint alpha strategies, cTerrainShadeLight, the elevation change specs, cTSTerrainPaintEntry 1.3. WL-4a (terrain geometry data and node) done | 24.3 | 15.8 | WL-1 | lotfx | medium: float, texture strategies | Sonnet medium |
| WL-4S | **100% Complete — Terrain snow.** **cTerrainSnowGeometryNode 100% Complete** (WL-4Sa lane 261211v: full real 6-vtable virtual-inheritance class `nTSSG::cTerrainSnowGeometryNode` + `cITerrainSnowGeometryNode`, `0x184` bytes, interface face at `+0x178`, 18 rows verified, 5.6 KB; WL-4Sb lane 261212b: `Generate` slot 7 `0x321f3c` -> `0x321f50` -> `0x320890` and all 22 snow-mesh builder helpers in `src/sg/cTerrainSnowGeometryBuild.cpp`, all 23 rows verified and callers-trapped behind ctor/dtor hooks, 19.8 KB; `mUnidentified15c` named `mPinnedVertices`, 0 `original_calls` on ctor and 0 strict `shape.py` findings across `.h`/`.cpp`/`Build.cpp`; 41 rows verified total, 25.5 KB). **cTerrainSnowManager 100% Complete** (WL-4Sc lane 261212c: full real 2-vtable class `nTSSG::cTerrainSnowManager` + `cITerrainSnowManager`, `0x44` bytes, `0xdb8224` at `+0` + `0xdb8258` at `+4`; factory `0x31b280`, ctor `0x31a9c0`, class id `0x31b2e0` hooked, all remaining 22 slots/dtors/helpers `verified` and callers-trapped, 25 rows verified, 5.3 KB, 0 `original_calls`, 0 strict `shape.py` findings; `SGLightingReceivers.h` and `cTerrainOverlayGeometry.cpp` unified onto `cITerrainSnowManager`; folded `0x18e960`/`0x31ab90` unhooked per `docs/verification.md`; `+ cLightSnowGeometryNode` done in scenegraph) | 36.0 | 2.7 | WL-4 | lotfx | medium: barely run, needs a snow scenario for the in-game check | Sonnet medium |
| WL-B1 | **Done: rug (WL-B1a, lane 261207a), awning data extension and node life / rebuild (WL-B1b, WL-B1c, lane 261207c), node tile bodies and manager (WL-B1d, lane 261207g).** **Awning and rug.** cAwningGeometryNode 14.7, cRugGeometryNode 10.1, cAwningManager 7.9, cRugManager 7.6, parts | 41.9 | 22.4 | WL-1 | lotfx + message fake | low-medium | Sonnet medium |
| WL-B2 | **Curved pool node and manager verified (WL-B2a, lane 261207b); straight pool node and manager verified (WL-B2b, lane 261207h).** **Pools.** cCurvedPoolGeometryNode 18.1, cPoolGeometryNode 13.2, cCurvedPoolManager 9.1, cPoolManager 5.4, parts (+ cPoolWaterGeometryNode from scenegraph) | 47.3 | 21.3 | WL-1, WL-3 | lotfx + message fake | medium | Sonnet medium |
| WL-R0 | **Roof data.** cWorldRoof 15.1 (with the ~cWorldRoof+13 owner check), 15 roof types (cHalfHippedRoofType 8.1, cDiagonalHalfGableRoofType 6.5, cMansard 5.4, cHipped 4.0, ...), cBaseRoofType 3.4, cBaseDiagonalRoof 5.2 | 58.9 | 15.1 | WL-0, WL-2 | lotfx world half | medium | Opus |
| WL-R1 | **SG roof base.** Polymorphic base and manager conversion landed in 261212d; see WL-RF1. cBaseSGRoof 23.0, cRoofManager 11.1, cGableRoof 1.6, the polygons (+ the 7.9 KB filed in scenegraph), cAppendWallLocator 11.9 and cAppendValidWallLocator 1.6 (0x7a3e9a-0x7a752c, reached from the gable polygons, never run) | 58.4 | 20.0 | WL-R0, WL-1 | lotfx | high: float geometry, the family's first member | Opus |
| WL-RF1, WL-RF2 | **Roof shapes.** WL-RF1 (261212d): five plain gables, fourteen diagonals and twelve square snow classes use native constructors and three compiler tables. WL-RF2a (261212p): cHippedRoof, cHalfHippedRoof, cMansardRoof and cPagodaHippedRoof are native (constructors, destructors, slot 14, Rebuild, BuildMesh, MansardNormalSlopeIndex; MakeRoof uses new). WL-RF2b (261212r): cConicalRoof, cDomeRoof and cOctogonalRoof are native (constructors, destructors, BuildMesh, Rebuild, and nTSWorld::PagodaCurve 0x7ff860; src/sg/cRoundRoof.cpp; MakeRoof uses new for types 7, 8, 9 and 22). WL-RF2c (261212w): **all non-snow SG roof shapes native!** nTSSG::cGlassGableRoof is now native (ctor 0x3d1cb0, BuildGlassMesh 0x3d4890, BeginGlassBatch 0x3f0290, AddGlassPiece 0x3d59d0, FinishGlassBatch 0x3d9ce0, BuildCollisionMesh 0x3ebfb0; MakeRoof case 15 uses new; 0 original_calls remain in cRoofManager.cpp and cGableRoof.cpp; 4 hooks retired behind Hooks.nTSSG_cRoofManager_Construct=1). Original estimate: cGlassGableRoof 9.3, cOctogonalRoof 7.9, cPagodaGable 5.0, HalfGable 4.7 and the rest; generator candidate | 72.3 | 9.1 | WL-R1 + coverage | lotfx | medium (repetition) | Sonnet medium, after a generator decision |
| WL-RS | **Roof snow.** Native roof lifetimes covered by WL-RF1; recheck remaining geometry separately. cBaseSGRoofSnow 16.4, cDiagonalPagodaHippedRoofSnow 6.2 and the other shapes' snow; generator candidate | 45.5 | 2.3 | WL-R1, WL-4S + coverage | lotfx | medium (repetition) | Sonnet medium, after a generator decision |
| WL-F1 | **cFenceGeometryNode** 42.1 + its pieces. **WL-F1a done** (lane 261211e: the class with real virtual inheritance, face at +0x1e4; factory, constructor and destructors, persistence, the segment queues, post values, detail level, the changed flags and Rebuild verified; 19 rows, 4.3 KB). **WL-F1b done** (lane 261211h: the three fence piece classes real C++ with vt-pairs; the rebuild steps (queues, group refreshes, element pass, device buffers, index and vertex fills, segment unbuild) verified; 16 rows, 4.0 KB). **WL-F1c done** (lane 261211i: the last ten slots (partial vertex/index update, in-place apply, post build/unbuild, segment and post show/hide, subset names, fence shape) and their group refills verified and retired behind the constructor hook; FindShapeByName 0x347710 hooked, as the original builders call it; 16 rows). **WL-F1d done** (lane 261211l: AnyWallAtPostIs 0x7f1ee0; the post side: style and pair lookups 0x347420 / 0x347300 with FindArchShape 0x347670, the piece name 0x347060 (cFencePieceName: seven setters and Compose 0x347010), BuildPostPiece 0x3461f0 and FilePost 0x342e00 verified; BuildPost's original_calls cleared; 15 rows). **WL-F1e done** (lane 261211n: the segment side: BuildSegment 0x343b90, BuildSecondSegment 0x341f40 (its inline pair lookup is FindPairGeometry's) and UnbuildSecondSegment 0x348380; the subset listers 0x345b20 / 0x3446f0; BuildSegmentPiece 0x3440b0, the pair posts 0x3424a0 / 0x342680, UnbuildPairPost 0x3488b0 and FileSegment 0x342860 verified (10 rows); every internal fence hook retired behind the constructor hook (in_effect callers); the filing invariant holds under every remover. 0x340b60 is the STL multimap emplace, not ours). **WL-F1 Complete**: only the Construct 0x340c80 and Create 0x347930 hooks remain; WL-F2 (cFenceManager) is unblocked | 42.5 | 26.7 | WL-1, WL-2 | lotfx | medium-high: largely inferred, owner check first | Opus |
| WL-F2 | **Complete** (WL-F2a lane 261211r: full real 2-vtable class `nTSSG::cFenceManager` + `cIFenceManager`, 0x78 bytes, 13-bucket `Level` 0xd8 bytes; factory `0x307bb0`, class id `0x307c10`, constructor `0x3049f0`, destructors `0x304d40`/`0x304e30`, QI/Release on both faces, all 23 `cIFenceManager` slots, `DoMessage` `0x306820`, and container-owning helpers verified; 38 rows. WL-F2b lane 261211t: `nTSSG::cFenceDataExtension` real 4-vtable virtual-inheritance class (`0x40` bytes, `0xdb793c`/`0xdb7944`/`0xdb7964`/`0xdb7980`, `IsPersistent` virtual override over folded `0x147480`) + all 12 remaining `cFenceManager` private helpers and 9 sub-helpers verified; 27 new rows, 0 `original_calls`; `BucketForSegment` `0x308c00` and `HasNonFenceWallAtPost` `0x3088c0` retired behind the constructor hook; only `cFenceManager`, `Create`, and `FenceManagerClassId` hooks remain). **cFenceManager + cFenceDataExtension** | 29.9 | 20.5 | WL-F1, WL-2 | lotfx + message fake | medium | Sonnet medium |
| WL-W1 | **cWallGeometryNode** 18.2 + cWallSide 13.3 + cWallTop 1.5 + cWallPiece. **Complete** (WL-W1a 261211j, WL-W1b 261211m, WL-W1c 261211o, WL-W1d 261212a: the piece and geometry builders; no original calls left; see "cWallGeometryNode (WL-W1)" below) | 33.2 | 30.1 | WL-1, WL-2 | lotfx | high: most of cWallSide is inferred | Opus |
| WL-W2 | **cWallManager** 27.5, cWallCutawayManager 20.1, cWallDiffusionManager 0.3. **WL-W2a done** (lane 261212h: real class `nTSSG::cWallCutawayManager` (`cIGZMessageTarget2`, vtable `0xdbfbc4`, 0xc0 bytes); constructor `0x3cc460` and CollectLevelWalls `0x3ccb90` hooked, the destructors, DoMessage, Init / Shutdown, Update, Reset, Clear, the requested-point slots, AnyChange and ResetChangeFlags verified and callers-trapped; 16 rows, 3.1 KB; the folded QI / AddRef / Release / setter bodies are overridden, not hooked. **WL-W2b done: cWallCutawayManager 100% complete** (lane 261212m: RestoreCutWalls `0x3cca20`, TrackSelectedSim `0x3cec70`, TrackCamera `0x3cea50`, CutAroundPosition `0x3cd470`, CutAroundPoints `0x3ccfe0`, ApplyCuts `0x3cef50`, PlaceChanged `0x3ccd70`, CutRoom `0x3ce1c0`, CutAroundOutdoorPoint `0x3cdd20`, CutVisibleWalls `0x3ce690`, ClampTileBoxToWorld `0x7de900`, MatricesNearlyEqual `0x1a59b0` verified and callers-trapped, 11.7 KB; CollectLevelWalls hook retired, only the constructor hook remains; 28 rows, 14.9 KB; `0x3cc020` is STL set_difference, not ours. **WL-W2c1 done** (lane 261212o: real class `nTSSG::cWallManager` (`cIWallManager` vtable `0xdb7564` at +0, `cIGZMessageTarget2` `0xdb75f4` at +4); factory `0x300c70` and constructor `0x2fdfe0` hooked, QI / Release, the destructor, Init / Shutdown, every slot 5..34 and DoMessage verified and callers-trapped; 37 rows, 12.1 KB; **WL-W2c2 done: cWallManager 100% complete** (lane 261212y: the 12 private builders (5.0 KB) and their 17 private helpers (`WallPiece` setters, piece filing, AddWallGeometry's now path `0x2ff1c0`) verified and callers-trapped, 29 rows, 6.9 KB, plus 9 rows WL-W2c1 left out (KindAt, Flush, ApplyCutouts, ApplyPatternChanges, ResetRooms, RebuildChanged, RemoveLevelsFromScene, RemoveWallGeometry, the complete destructor; 1.1 KB); no `original_calls` left; only the factory and constructor hooks remain; 76 rows, 20.5 KB (with the segment comparator `0x2feb70` added after review); cTSSGSystemMessages now calls SetLevelRange through `nTSSG::cIWallManager`) | 48.1 | 28.9 | WL-W1 | lotfx + message fake | medium: 13.4 KB guessed | Sonnet medium |
| WL-FL1 | **Complete** (WL-FL1a lane 261208q: cFloorGeometryNode, 36 functions; WL-FL1b lane 261208u: cFloorThicknessGeometryNode and cFloorTilePiece, 31 functions; no original calls). Both floor nodes override `Read` over the one body `0x2ef8a0` (its status row is cFloorGeometryNode's). The thickness node's SetLevel `0x2f4740` is folded across unrelated classes and is not hooked (our override is in the source). **Floor nodes.** cFloorGeometryNode 24.2, cFloorThicknessGeometryNode 11.0 + piece | 35.9 | 31.3 | WL-1, WL-4 | lotfx | medium | Opus |
| WL-FL2 | **cFloor done** (WL-FL2a, lane 261208w: 27 functions; ShowReflection still calls the original 0x3adb80 / 0x3ade70). **cFloorManager verified, not finished** (WL-FL2b, lane 261209b: 45 functions, hooked at Construct 0x30db70, Create 0x30ef90 and ClassId 0x30eff0; the rest reached through our vtables). One local placeholder face remains in `src/sg/cFloorManager.cpp`: system slot 39 (`cITSSGSystemTerrain`, `Pad<39>`); the terrain's tile slots now go through `nTSSG::cITerrain` (WL-Tb), the terrain still held as `cIGZUnknown`. cFloor +0x84 (`mUnidentified84`) still has no writer: neither cFloor nor cFloorManager sets it, and the manager reaches cFloor's reflection only through ShowReflection (slot 18, on the `reflectionWithExtraViewer` setting). Left: the query filters; **cFloor** 12.1 | 29.2 | 21.4 | WL-FL1 | lotfx | medium-high | Opus |
| WL-T | **cTerrain done** (WL-Ta, lane 261211p; WL-Tb, lane 261211s: the whole class and its paint strategy verified, no `original_calls`; see "cTerrain (WL-T)") | 38.7 | 28.9 | WL-3, WL-4, WL-FL2 | lotfx | high: rounds 0-5 | Opus |
| WL-NT | **100% Complete** (`WL-NTa`–`WL-NTd`). **WL-NTa done** (`nTSSG::cNHoodTerrainGeometryBuilder` **100% Complete**, lane 261212l: real class on cGeometryBuilder, 3 vt-pairs, 10 rows, only its constructor hooked; cTSNHoodTerrain's 6 folded slots as inline overrides, `cTerrainTypeChangeCheat` real cCheatCommand subclass, ImportHeights typed on `cITSLotInfo` / `cITSBaseLotInfo`, face QI thunks unhooked; handoff `notes/feedback/261212l.md`). **WL-NTb done** (`cTSNHoodTerrain` **100% Complete**, lane 261212q: all 7 remaining helpers + 4 owned sub-helpers verified (11 functions, 11,385 B, all `in_effect: "callers"` & trapped); all 14 terrain-type/tunable globals moved to `TS2_OWNED_STATIC` in `standalone/owned_statics.cpp`; strict `shape.py` 0/0/0/0/0; handoff `notes/feedback/261212q.md`). **WL-NTc done** (`nTSSG::cNHoodTerrain` **Part 1**, lane 261212s: real 5-vtable strict-core class `0x20c` B, 47 verified functions / 16,454 B; handoff `notes/feedback/261212s.md`). **WL-NTd done** (`nTSSG::cNHoodTerrain` **100% Complete**, lane 261212u: all 15 private helpers + 9 owned sub-helpers + `cSubset` ctor/dtor/deleting dtor (`0x29acf0`, `0x29b7f0`, `0x29bbe0`, vtable `0xdb2f8c`) + `cNHoodTerrainPaintAlphaTextureUpdateStrategy` (`0x29ac70`, `0x2a2ba0`, `0x2a3620`, `0x29bb60`, vtable `0xdb306c`) verified in `src/sg/cNHoodTerrainBuild.cpp` and `tests/sg_nhood_terrain_build.cpp` (31 functions, 15,686 B / 15.32 KB; total `cNHoodTerrain.jsonl`: 78 verified functions, 32,140 B / 31.39 KB); 0 `original_calls`; temporary `0x2a29f0` / `0x29fc50` hooks retired behind `Create` `0x2a00c0`; all 7 vt-pairs registered; strict `shape.py` 0/0/0/0/0; 42/42 mutants killed, 0 survived, 0 invalid; handoff `notes/feedback/261212u.md`) | 56.9 | 48.8 | WL-T | lotfx + neighbourhood terrain planting | high | Opus |
| WL-P1 | **Path planner: Complete in C++ (0 `OriginalFunction` left in `nPathPlanner`; lane 261213zh).** **WL-P1a done** (lane 261211q: cPath, cPathObstacleInfo, cPortal, cDistancePathHeuristic, cNoisyDistancePathHeuristic, cTSPathFilter, cTSPortalPointFilter; 29 rows in `db/status/PathPlanner.jsonl`, `src/world/PathPlannerPath.cpp`, `PathHeuristics.cpp`, `cTSPathFilter.cpp`). **WL-P1b done** (lane 261211u: cAStarGraphNode, cAStarStartNode, cAStarGoalNode, cAStarPortalNode, cQuadTreeCell, cAStarSearch less its loop, and cPortal's IsBlocked, SideOf and SetClosed; `src/world/PathPlannerAStar.cpp`, `PathPlannerSearch.cpp`, `PathPlannerQuadTree.cpp`, `tests/path_planner_astar.cpp`). **WL-P1c done** (lane 261212j: the search loop 0x20b3e0 and BuildPath 0x20b220; cIQuadTree and cQuadTree (`src/world/PathPlannerTree.{h,cpp}`: constructor, destructor, QI/Release, summaries, factory 0x207d80, recycling, Lock, portal invalidation); cQuadTreeCell Square, MarkCostDirty and CrossesPortal 0x206b80; `tests/path_planner_quadtree.cpp`; details and narrowings in `notes/feedback/261212j.md`). **WL-P1d done** (lane 261212v: cQuadTree's edge maintenance, 19 functions / 5710 bytes in `src/world/PathPlannerTreeEdges.cpp` plus Init 0x208830 and InvalidateCallbackEdges 0x2092a0: AddEdge, AddEdgeNow, RemoveEdgesNow, RemoveEdge, ApplyQueuedEdges 0x209910 (Lock now calls ours), EdgeCount, InsertEdge, RemoveEdgeFromCells, Split 0x209e30, Merge, UpdateSummary, QuadrantOverlaps and five cQuadTreeCell edge helpers; two ORIGINAL-BUGs and one narrowing in `notes/feedback/261212v.md`). **WL-P1e done** (lane 261213b: cQuadTree's queries and links, `src/world/PathPlannerTreeQueries.cpp`: CellAt 0x2085f0, LinkNode 0x207fc0, PathCost 0x208440, SegmentBlocked 0x208cc0, SegmentUniformCost 0x208ec0, PushOut 0x209560, LinkAllCells 0x20a400, LinkCells 0x20a420, LinkAlongSide 0x2091d0, and cQuadTreeCell ClipSegment 0x206820, UnlinkSubtree 0x205fe0 and MarkLinksDirty 0x206c80; the script's query ops 31-39; `notes/feedback/261213b.md`). cQuadTree is complete in C++ (`cQuadTree::Unlock` 0x207e90 is 4 B inline, not yet recorded as a separate status row). **WL-P1f1 done** (lane 261213k: `nPathPlanner::cPathPlanner` is a real class in `src/world/PathPlanner.{h,cpp}`, vtable 0xda7464 with all 27 slots, only the factory 0x1fed50 hooked and the rest trapped behind it; 42 rows / 11,043 B verified in `tests/path_planner.cpp` (84 mutants, 10 equivalent survivors), with cQuadTreeCell::ReportObstacles 0x206160, cPortal::DetachNodes and cAStarPortalNode::Detach; `cTSRouteManager` uses the same planner type; `notes/feedback/261213k.md`). **WL-P1f2a done** (lane 261213s: the link and portal helpers, 13 rows / 4,002 B verified: BuildObstacles 0x1fde50, ConnectLink 0x200700, DisconnectLink 0x1ff900, PrepareSearch 0x1fec70, RefreshPortalNodes 0x200b00, RelinkPortals 0x1ffb70, LinkPortalCells 0x203ea0, StepAlongPortal 0x203970, cPortal ClosedSides 0x204e20, MoveNodesToPoints 0x204ff0 (one ORIGINAL-BUG), MarkStale 0x204f30 and IsOneWay 0x204f20 (callers-only), cAStarPortalNode::SideWords 0x20cfd0 (hooked then; callers-only since WL-P1f2b); tests PathPlanner_Helpers, PathPlanner_PortalHelpers and PathPlanner_Doorways; `notes/feedback/261213s.md`). **WL-P1f2b done** (lane 261213zh: the path builder, 11 newly verified rows / 14,769 B callers-only: BuildPath 0x1fe2a0 and its passes in `src/world/PathPlannerSmooth.cpp` (SubdivideBlocked 0x1feff0, DropCheapDetours 0x1fd9e0, CutCorners 0x202a80, Relax 0x1ffcc0, RelaxByFacing 0x2001c0, BendToFacings 0x200c70), cAStarPortalNode::PortalAngle 0x20cc70, cPath AddPoint 0x2048e0 and Clear 0x204950, the cPathPoint constructor 0x1fc9e0 (cPathPoint has its real fields); folded start-node angle getter 0x20c680 is implemented inline and stays `mapped` until external folded vtables are ours; test PathPlanner_BuildPath; `notes/feedback/261213zh.md`). 0x1fc530, 0x1fc820, 0x1fc8d0, 0x204140, 0x1d2180, 0x20c700, 0x207180, 0x207290, 0x207370, 0x207430, 0x204250, 0x2040a0 and 0x1fd000 are library (STL tree, map, deque and vector), never reimplemented | 65.1 | 57.2 | WL-2 | plain (planted obstacle grid) | medium: search order, 103 of cPathPlanner's 143 functions inferred | Opus |
| WL-P2 | **Routes.** cTSRoute 32.1, cTSRouteManager 24.2, cTSLot 3.2 (**WL-P2a done**, lane 261212z: `cTSLot` and `cTSLotStats` **100% Complete** — real strict-core polymorphic classes in `src/ts/cTSLot.{h,cpp}`, `0x3c` / `0x28` B, 3 vt-pairs `0xdcb6bc`/`0xdcb6f4`/`0xdcb708`, only COM factory `0x499e60` hooked, all 17 functions / 2,173 B verified in `tests/ts_lot.cpp` with 31/31 mutants killed and callers-trapped; `cTSLoadLotController` unified onto `::cITSLot::SetName`; `cTSLotStats`'s `mUnidentified08`/`10`/`14` are honest `// UNKNOWN:` placeholders; 3 WU-2 world helpers `0x7ddeb0`/`0x7df930`/`0x7e2c80` remain in `original_calls`). **WL-P2b1 + WL-P2b2 done (`cTSRouteManager` 100% Complete!)** — Part 1 (lane 261212za): real strict-core polymorphic `cITSRouteManager` + `cTSRouteManager` (`0x78` B, single vtable `0xdc86bc`, all 55 slots, `src/ts/cTSRouteManager.{h,cpp}`, `tests/ts_route_manager.cpp`, 49 rows, 10,803 B, 48/48 mutants killed). Part 2 (lane 261213d): all 12 deferred private obstacle-builder helpers + their 3 `cTSRouteManager`-owned private sub-helpers (`0x454010` `AddTileQuadrantObstacles`, `0x456050` `UpdateWallCornerObstacle`, `0x4563e0` `QuantizeRectToFixed16`) — 15 functions, 12,718 B (12.42 KB) in `src/ts/cTSRouteManagerBuild.cpp` and `tests/ts_route_manager_build.cpp`; total **64 verified rows / 23,521 B (22.97 KB)**; only COM factory `0x457680` hooked, all 60 non-folded members callers-trapped behind `Hooks.cTSRouteManager_Create=1`, 52/53 mutants killed (1 binary-proven equivalent: `remove-post-active-guard` redundant with `HasAwningObstacle` `0x4577c0`, 0 invalid; covers both `cTSRouteManager.cpp` and `cTSRouteManagerBuild.cpp`), strict `shape.py` 0/0/0/0/0, `auditlint.py` 0 findings; 6 unreplaced external helpers remain in `original_calls` (`0x4519b0`, `0x7de700`, `0x7df240`, `0x7df300`, `0x7f1fa0`, `0x7f29a0`); `mUnidentified20` (`+0x20`) is untouched by all 15 helpers. **WL-P2c1 done**, lane 261213a: `cITSRoute` + `cTSRoute` **Part 1** — real strict-core polymorphic class in `src/ts/cTSRoute.{h,cpp}`, `0x13c` B, single vtable `0xdcd95c` at `+0` with all 126 slots and `REGISTER_VT_PAIRS`, only COM factory `0x4e4010` hooked in `src/hook/tables/cTSRoute.cpp`, 101 functions / 8,407 B verified in `tests/ts_route.cpp` with 41/41 mutants killed (0 survived, 0 invalid), 84 callers-trapped, 16 unowned folded `shared_vf_*` overrides recorded unhooked, strict `shape.py` 0/0/0/0/0; slot 4 `BuildGoals` `0x4e0f10` and private pathfinding helpers `0x4e20d0`/`0x4e32e0`/`0x4e3450` cleanly deferred to **WL-P2c2**, handoff in `notes/feedback/261213a.md`. **WL-P2c2 done (`cTSRoute` & `WL-P2` 100% Complete!)**, lane 261213j: all 21 remaining goal-building, radial-search, validation, and path-planning functions (`20,530 B / 20.05 KB`, including radial search callbacks `0x4e7410` `OnSeatSearchSample` and `0x4e7ad0` `OnRadialSearchSample`; skipping STL `std::vector<Blob<28>>::push_back` `0x4e8380`) verified in `src/ts/cTSRoutePlan.cpp` and `tests/ts_route_plan.cpp`, clearing all internal `original_calls` in `cTSRoute.cpp` (only external unreplaced callees `0x20dee0`, `0x7e7e00`, `0x7f02f0`, `0x7f04e0` remain); total `cTSRoute.jsonl`: **122 verified rows / 28,937 B (28.26 KB)**; only `cTSRoute::Create` (`0x4e4010`) and externally-called `RotateFixedPointByOctant` (`0x4e5e80`, called by `0x51a020 cTSPerson::vf752_26`) hooked in `src/hook/tables/cTSRoute.cpp`, with all 104 other non-folded members callers-trapped; 29/29 mutants killed (0 survived, 0 invalid) in `build/m261213j_final.log`; strict `shape.py` 0/0/0/0/0, `auditlint.py` 0 findings, `testweaken.py` 0 candidates; handoff in `notes/feedback/261213j.md`. | 59.5 | 47.1 | WL-P1, WL-2 | lotfx + person/object fakes | high | Opus |
| WL-P3 | **cTSRoutingObjectAggregate: complete** (was: 0x4627f0 10,329 B, vf34 0x467430 4,179 B, vf18 0x45c630 3,882 B; 12.7 KB guessed). **WL-P3a done** (lane 261213zg: real strict-core polymorphic class in `src/ts/cTSRoutingObjectAggregate.{h,cpp}`, faces `cITSRoutingObjectAggregate` +0 (0xdc8b0c) and `cIEdithObjectAggregate` +128 (0xdc8ba0), vbtable 0xdc8bf0, 3 vt-pairs; 31 functions / 4,629 B verified in `db/status/cTSRoutingObjectAggregate.jsonl`, only the factory 0x4602a0 hooked, the rest trapped callers; test `tests/ts_routing_object_aggregate.cpp`). **WL-P3b done** (lane 261214c, 15 more functions / 8,547 B). **WL-P3c done in part** (lane 261214r, 7 more / 4,449 B: slot 29 PlanStep and its helpers 0x4625e0 / 0x468940 / 0x468ae0, slot 33 and its helpers 0x4e8140 / 0x465110; 53 rows). **WL-P3d done** (lane 261214zg, 6 more / 9,765 B: slot 18 0x45c630, slot 32 0x466ff0, slot 34 0x467430, the tree helpers 0x4666b0 / 0x4665c0 (hooked until WL-P3f) and slot 4 0x461ce0 (folded, not hooked); 0x465110's hook dropped; 59 rows; 0x20dee0 stayed `OriginalFunction` until WL-P3f). **WL-P3e Part 1 done** (lane 261214zl, 13 helpers of 0x4627f0 / 8,440 B plus 0x465710 / 227 B, in `src/ts/cTSRoutingAggregateHelpers.{h,cpp}`: the queued route trees, the look-ahead marker, the two waits, HandleRecompute, HandleBlockedByObject, DoWalking; 73 rows). **WL-P3e Part 2 done** (lane 261215g, the last 7 helpers / 4,553 B in the same files: WalkNextSegment 0x45e3c0 (trapped callers), BeginWalking 0x45f3b0, FinishRoute 0x45f430, DescribeRouteFailure 0x462200, QueueRouteBlockedAnimation 0x465b20, QueueRouteFailureFeedback 0x465ca0, ~cTSRouteStep 0x45c2f0 (hooked until WL-P3f); DoWalking calls no original code now; 80 rows). **WL-P3f done** (lane 261215i: the slot primitive's state machine 0x4627f0 RunRoutingStep, 10,329 B, in `src/ts/cTSRoutingPrimitive.cpp`, and the cached route manager 0x20dee0, 27 B, in `src/rz/Singleton_20ddfb.size.cpp`): **the class is complete**, 81 rows, all verified, no original calls; only the factory 0x4602a0 is hooked, the helpers' 22 hooks are now trapped callers (slot 4's folded 0x461ce0 is neither). Reached virtually, almost no direct external callers. Not in VN's plan: run-1023 showed 12 B of it | 51.3 | 34.7 | WL-P2 | lotfx + person/object fakes | high: new structure | Opus |
| WL-L | **Lot catalogue — 100% Complete.** cTSLotCatalog 27.1 (100% done), cTSBaseLotInfo 4.5 (done), cTSLoadLotController 10.7 (100% done). Calls persist-dbpf 4.1 KB. **Lane 261207k done:** cTSBaseLotInfo (38) and cTSLotCatalogEntry (4); **Lane 261208n:** the catalogue's list operations; **Lane 261208p:** AddEntry, AddLotPackage, DeleteLotData; **Lane 261208v:** slots 6, 7, 13, 14, 16, WriteLotPackage; **Lane 261209a:** ScanLotPackages, ImportLotFamily; **Lane 261212i:** cTSLotCatalog complete + cTSLoadLotController lifecycle/slots/DoMessage/StartLoadLot/Step; **Lane 261212k:** cTSLoadLotController::StepStateMachine (`0xc42d84`, 7,280 B, 38 states `0..0x25`), ResetLotObjects (`0xc4262a`, 872 B), InitSimulatorGlobals (`0xc449f4`, 236 B) — completes 100% of `cTSLoadLotController` and `WL-L` (6 shared external helpers `0xc49278..0xc4969c` + `0x20de7c` remain cleanly in `original_calls`), section "Lot catalogue" | 34.0 | 6.8 | persist-dbpf's lot lanes, or original calls | plain + catalogue fakes | medium | Sonnet medium |

About 1,057 KB in 25 lanes (the table's KB columns; the figures for each class include its unnamed rows, by owner: a
lane checks the owner first). The cTSUserTool* and the lot dialogs and panels are ui-game's lanes now: `tools/subsystems.py` files them there, with
50 KB unnamed. cRZIniFile is framework-gz's.

**First 8 lanes, in order:**
1. WL-0's rest (Sonnet)
2. WL-1 (Opus, fixture)
3. WL-2 (Opus)
4. WL-3 (Sonnet)
5. WL-4 (Sonnet)
6. WL-B1 (Sonnet)
7. WL-B2 (Sonnet)
8. WL-R0 (Opus)

WL-0 and the WL-2 / WL-3 pair can run in parallel with WL-B1 and WL-B2 once WL-1 is merged.

(Sections 5, Milestone O's blockers, and 7, Milestone L, were absorbed on 2026-11-03: L's definition and acceptance are in `docs/roadmap.md` (L), O's open rows in the owning campaigns' docs, the old text in `docs/archive/world-lot-milestones-O-L.md`. The numbering is kept because other sections cite 6.)

## 6. Shared test boundaries

What exists:
- `tests/sgfx.h`: the node world and device world.
- `tests/sg_geometry_node_device_fx.h`: devfx, the recording Direct3D-side fakes for a renderable.
- `tests/sg_geometry_node.cpp`: cGeometryNode's harness.
- `tests/world_db.cpp`: our standalone cWorldDB, driven slot by slot.
- `tests/ts_services_fixture.h`: cached service cells holding recording fakes (used by `tests/sg_tssg_system_lot.cpp`,
  whose 12 lot managers are fakes).
- `tests/world_ts_world.cpp`: the TSWorld small-slot tests.

- `tests/lotfx.h` (lane 261206z, WL-1): the lot fixture, svcfx with a fixed cast. Its header comment is the manual.
  It provides:
  - the framework's class and service tables (Provide, ProvideService);
  - the message server (send and post logged by content; notifications);
  - TSGlobals' lot holder, catalogue entry and object table, with up to kObjects game objects (attributes, ids);
  - the scene graph system and scene manager cells (SetScene, SetFirstFrame);
  - **World**: our cWorldDB, built through the fakes and then changed only through its own setters (bounds, levels,
    floor patterns, elevations). It is planted in the world DB cell, so both sides read the same world.

  First user: `tests/world_terrain_cutout.cpp` (the manager, and LotFx_PlantedWorld, the fixture's own check).

- `tests/lotfx_node.h` (lane 261206z): the node half, `lotfx::node`, for the "+4" geometry nodes (interface at +0,
  cBaseGeometryNode at +4). Built on mgfx; a `Kind` names what differs per class (factory, our Create, class names,
  the FindSceneNode and BuildPart stand-ins). Kinds: the terrain cutout, the rug (WL-B1a) and the curved pool (WL-B2a);
  `tests/lotfx_node_tests.h` holds the construct, ops and rebuild tests both run.

WL-B1b notes (awning; layouts read from the decompiler and disassembly). `sg/cAwningDataExtension`,
`sg/cAwningGeometryNode` and `sg/cAwningManager` are ours and verified.

- A tile is `AwningCell` {x, y, level}; the awning maps order by level, then x, then y (not `WorldCellLess`). The
  node's per-tile source is the world's `AwningTile` {id, value}; `0x7f2b50(value, &kind, &rotation)`, kinds 5, 8, 9
  also add edge pieces (`0x7f29a0`).
- Node: +0x138 merged-piece block size; +0x13c map name (case-insensitive) -> part; +0x144 multimap tile -> part name;
  +0x14c map tile -> source; +0x154 counted ref. Part (0x38): box +8, vertex format +0x20, multimap tile -> piece
  +0x24, counts +0x2c / +0x30, dirty +0x34. Piece (0x9c): LotGeometryVectors +8, uint16 indices +0x6c, box +0x78, tile
  +0x90. Own bodies: AddTile 0x3303e0, edge pieces 0x330d90, add pieces 0x330ee0, insert piece 0x330850, UpdateTiles
  0x332f90 (slot 3), CollectPieceNames 0x332770 (slot 4), model lookup 0x331770 (slot 5) / 0x3315f0, RemoveTile
  0x3322f0, rebuild 0x331920, PassParts 0x3317c0 (as `lotparts::PassParts`), device buffers 0x331ab0 / 0x332050 /
  0x332120, UpdatePart 0x331d10, names 0x331e00 / 0x331e40, container 0x331fa0. Type "cAwningGeometryNode" 0x904d1b6a,
  version 1, interface 0x904d1b67.
- Manager (0x4c): factory 0x334310 (`rz/COMDirectorData.cpp` names it by RVA; our hook there is the wiring), ctor
  0x3335a0, dtor 0x3337e0. +8 deque of 20-byte levels (shape ref, geometry face, node, shape, dirty), +0x1c
  game-allocator vector of tiles, +0x28 loaded, +0x2c message ids, +0x34 first level, +0x38 registered, +0x3c count,
  +0x40 map tile -> data extension. Slots: Init 0x3343c0, Shutdown 0x335050, Clear 0x3350a0, Update 0x334980,
  SetLevels 0x334c40, Load 0x334140, tile update 0x333e00, full rebuild 0x334620. Bodies: CreateLevel 0x333fc0, drop
  levels 0x333ef0, materials 0x3343f0, place a tile's node 0x333920, remove it 0x334ad0, DoMessage 0x3341f0 (calls
  0x3350e0, just past the range), 0x335010.
- 0x2f2610, 0x32f9b0, 0x3332d0, 0x333410, 0x333520, 0x333570, 0x333710, 0x335430 are map / vector bodies: write STL.

WL-B1d facts (awning node tiles and manager, lane 261207g):
- the manager reads a tile's awning through world slot 59 (GetAwning), and RebuildAll calls the node's UpdateTiles
  0x332f90 and rebuild 0x331920 directly, not through its interface;
- PlaceTile gives up on a tile whose model has no bound shape;
- original bugs (`// ORIGINAL-BUG:`): UpdateLevel lets the index one past the last level through (fixed in ours); an awning
  index of 40 or more leaves the kind and turns unwritten;
- still original callees: 0x7f2880 (world awning index), 0x7f2b50 (index to kind and turns), 0x7f29a0 (tile edge
  query), the last two shared with `cAwningImposter` (`sg/AwningTileQueries.h`).

WL-B1a facts (the rug, lane 261207a):
- the rug and cutout nodes share a layout; their common bodies are templates in `src/sg/LotPartGeometry.h`: Rebuild
  0x316870, PassParts 0x316700, MakeDeviceBuffers 0x316a00, FillVertices 0x317720, FillIndices 0x3176c0 and
  RemoveSource 0x317970 (a folded shared_vf body: `verified` with no hook);
- Rebuild is also cCurvedPoolGeometryNode's; with all three classes ours the shared rows are `verified`, no hook;
- BuildTriangles 0x316e30 (the rug's triangles carried onto the floor, by texture page) and its quadrant UVs 0x316d60
  are ours (lane 261214ze), trapped: only our AddSource calls them.

WL-B2a facts (the curved pool, lane 261207b):
- the node is the third user of `LotPartGeometry.h`; its sources are pool ids, and it also answers a wall segment's
  part name. The world's curved pool calls are in `src/sg/cWorldCurvedPoolQueries.h`;
- the part builders 0x328010 and 0x327b50 and the placers 0x329480 and 0x329050 are ours (lane 261214ze), trapped;
  SnapToHalf 0x329f70 is hooked (the cutout builder 0x32da50 is now ours as of lane 261215j); the manager's CreateWall 0x32ae20
  is still original;
- the manager's Init 0x32b940 and Shutdown 0x32c8c0 are one body with the terrain cutout manager's;
- a wall record (partition manager slot 51) is one word, the pattern id.

WL-B2b facts (the straight pool, lane 261207h):
- `cPoolGeometryNode` is a +0 `cBaseGeometryNode` with virtual bases (`cIPoolGeometryNode` at +0x168); it builds one
  water surface, three layers and a floor layer per lot, and keeps a pair of height fields for the ripples;
- it reads pool rooms from the partition manager (slots 76, 77, 82), not `cIWorldPool`, so it says nothing about
  `PoolRecord::mSortRank/1c/20`;
- `cPoolManager` owns the pool nodes and the visibility query filters (reflection and viewer passes);
- original bug kept: `SetLayerTexCoords` looks layer vertices up by quadrant centres, which are never layer vertices;
- original bug not kept: `Rebuild` (0x3523d0) keeps the height fields of the pool it replaces; ours drops them;
- follow-up: `cHeightField`'s slot 0 (0x350f80, 260 bytes, probably its deleting destructor) has no row;
- still original: the pool foundation predicate 0x7e0380.

**Still missing from the plan below** (later lanes add these to lotfx):
- the catalogue's product records;
- cTSPatternBase;
- the lighting, light map and shadow fakes;
- the wall graph and partition wiring (kWallGraph and kLighting are reserved indices).

The plan as written before WL-1, kept for the parts still to build:

- **World half.** Our cWorldDB, built and sized from the seed: SetBounds, SetLevels, floor patterns and rotations,
  elevations, visibility, awning and deck grids.
  - It is planted in the cell the managers read (the world database service).
  - Optionally: our cWallGraph and cPartitionManager once WL-2 is done; recording fakes until then.
  - The same planted lot serves both sides, so a test compares the grid state and the resulting geometry.
- **Node half.** sgfx's node world, plus devfx for the render slots.
  - A geometry node is built through its factory or ctor on both sides (hook shape) and driven through its vtables.
  - The two sub-shapes (+0, +4 with GeomPart) get helper accessors.
- **Fakes**, each a recording drawfx::Fake (strict argument kinds), with ids from the seed:
  - message server (cIGZMessageServer2) for the managers' cIGZMessageTarget2 face;
  - scene manager / cTSSGSystem cells (from ts_services_fixture);
  - cLightingManager, cLightMapManager, cShadowManager, cOverlayNode / cLotSkirt (nTSSG clusters not done);
  - the cTSProduct catalogue: wall, fence, roof pattern, deck foundation and terrain paint lookups return planted
    product records;
  - cTSPatternBase;
  - the resource manager (texture and material keys).
- **Coverage gap** (rewritten by XN). The reference set has closed part of it: a Sim walks in it, so routes ran 47 of 59 KB,
  cTSRoutingObjectAggregate 35 of 51, the path planner 57 of 65, pools 21 of 47, awning and rug 22 of 42. Still thin or
  missing, for the in-game check only:
  - a lot save, the missing lot-resave run, and build mode (nothing in the set);
  - other roof shapes (roof shapes 9.1 of 72 KB, roof snow 2.3 of 45.5);
  - snow (terrain snow 2.7 of 36: lot 50s didn't reach it);
  - the lot catalogue (cTSLotCatalog ran 305 B of 27 KB);
  - cAppendWallLocator, 13.5 KB, 0 ran.
  This is coordinator work: it runs the game.

Also needed, smaller:
- a planted obstacle and portal grid for the path planner's planner and quad tree container (WL-P1c), which needs no
  device. WL-P1b built its graph by hand instead (`tests/path_planner_astar.cpp`: a cell tree with edges, portals and
  marker nodes in a VirtualAlloc arena, built twice, once per side, from the same draws, with the search loop stood in
  by the test); its World/Build helpers are the starting point for the grid;
- a neighbourhood terrain planting for cNHoodTerrain (WL-NT): terrain heightfield, paint alpha and the cTSNHoodTerrain
  ini.

## c3DArray

`nTSWorld::c3DArray<T> : cIGZSerializable` (lane VO): src/world/c3DArray.{h,cpp}, tests/world_c3darray.cpp, status group
c3DArray (37 entries), hooks src/hook/tables/c3DArray.cpp.

- **Layout, all ten copies:** vtable +0, refcount +4, sizes x/y/z at +8/+0xc/+0x10, `std::vector<T>` +0x14 (0x20
  bytes). Class id 0x2a51171b and version 1 for every copy; record name "c3DArray". Elements are stored level by
  level (index `(sizeX * z + x) * sizeY + y`, `At()`).
- **Ten copies, not eight:** besides cWorldDB's eight grids, cWallGraph owns c3DArray\<cWallTile\> and cRoomManager
  c3DArray\<cRoomIDTile\>; cWorldOutsideSupport embeds c3DArray\<E\> (bytes) at +0xc and destroys it through
  0x81d2f0.

  | copy (element) | vtable | Write / Read / slot 6 / Resize | element on the stream |
  |---|---|---|---|
  | cFloorPatternStorageTile | 0xebb740 | 0xd14160 / 0xd11a70 / 0xd0bf50 / 0xd12260 | 4 x uint16 |
  | cFloorPatternRotationTile | 0xebb760 | 0xd14040 / 0xd11930 / 0xd0bee0 / - | uint16 |
  | float | 0xebb780 | 0xd13b30 / 0xd113e0 / 0xd0bd60 / - | float32 |
  | cFloorVisibilityTile | 0xebb7a0 | 0xd142a0 / 0xd11ba0 / 0xd0bfc0 / 0xd122e0 | 4 x uint8, read as `!= 0` |
  | E (byte) | 0xe05250 | 0x81e6e0 / 0x81df60 / 0x81d3d0 / 0x81e070 | uint8 |
  | std::vector\<long\> | 0xebb7c0 | 0xd13c60 / 0xd11520 / 0xd0bdd0 / - | sint32 count, then the ids |
  | cDeckFoundationMarkerTile | 0xebb7e0 | 0xd13f00 / 0xd117d0 / 0xd0be70 / - | 4 x uint32 |
  | cAwningTile | 0xebb800 | 0xd13dc0 / 0xd116a0 / 0xd0be00 / 0xd121e0 | 2 x uint32 |
  | cWallGraph::cWallTile | 0xe048b0 | 0x8099b0 / 0x806cd0 / 0x805910 / 0x8072b0 | uint8 (ORed in) |
  | cRoomManager::cRoomIDTile | 0xe0495c | 0x80c490 / 0x80bc90 / 0x80a700 / - | 4 x sint16 |

  "-": that copy's Resize is inlined into its callers (no body of its own).
- **Shared slots:** QueryInterface 0x178b20, AddRef 0x148fb0 and Release 0x4b1d00 are folded across unrelated classes
  (overrides only, no entries). GetGZCLSID shared_vf_806aa0 is referenced only by the ten copies' slot 5, so it is
  family-only and hooked (CRC by hookcrc).
- **Per-copy quirks** (reproduced, see the comments in c3DArray.cpp):
  - Read's locals the original never initialises: the class id (the byte copy reads it into the stream argument's
    slot), the visibility flag byte (persists across tiles; starts as the stream address >> 24) and the objects'
    id count (persists; starts as the stream address). A failed read leaves them, so the tests run every script with
    reads failing at each position.
  - The wall copy ORs each byte read into its tile (`// ORIGINAL-BUG:`): reading into a grid that wasn't freshly
    resized keeps old bits.
- **Fixture for WL-1 and later lanes:** tests/world_grid_fx.h (`gridfx`): slot-tagged cIGZIStream / cIGZOStream fakes
  (fail injection, keep-on-fail mode), per-copy traits `Copy<T>` (RVAs, values), `NewGrid<T>(vtable)` (game or our
  vtable), `Plant(grid, seed, x, y, z, ...)` to fill a grid deterministically, `Record<T>` for a stream script and
  `Capture` to compare grids word by word. tests/world_db.cpp compares our cWorldDB's grids (ours) with the original's
  (the game's) element by element, the vtable word normalised. The objects copy's first id count (the stream address)
  is tested with the input stub placed at 0x40000000 or above (nothing lower is free in the harness): the resize then
  throws length_error on every side, where a count starting at 0 would not.

## cVertexLayer and cFencePostLayer

`nTSWorld::cVertexLayer` and `nTSWorld::cFencePostLayer`, both `cVertexMapLayer<Value> : cIGZSerializable` in our source
(lane VO): src/world/cVertexLayer.{h,cpp}, tests/world_vertex_layer.cpp, status group cVertexLayer (22 entries), hooks
src/hook/tables/cVertexLayer.cpp.

- **Key:** a lot vertex `{float x, float y, int32 level}`, ordered by level (signed), then x, then y (`x == x'` picks
  the y compare, else `x < x'`; a NaN coordinate makes keys equivalent, tested alike on both sides).
- **Shared layout:** vtable +0, refcount +4, `std::map<LayerVertex, 32-bit value>` +8. MSVC's tree as in our
  toolchain (head pointer and size; 0x20-byte nodes, the pair at +0x10, colour +0xc, isnil +0xd).
- **cVertexLayer** (vtable 0xebb834, 0x18 bytes, class id 0xcb4387a1): cWorldDB's object index (+0xc4). +8 vertex -> id,
  +0x10 id -> vertex. Add 0xd147a0 removes the id's old vertex first and keeps a vertex's first id (the new id is then
  left without a vertex). Remove 0xd14b70 erases only a matching pair. Read empties only the vertex map
  (`// ORIGINAL-BUG:` stale id entries survive a reload).
- **cFencePostLayer** (vtable 0xe053ac, 0x10 bytes, class id 0xab4ba572): cPartitionManager's fence posts. Set
  0x8205b0 inserts only (true when new), Remove 0x8209f0, slot 7 Clear 0x820710.
- **Shared bodies** on the +8 map of either layer: Contains 0x8207a0, ValueOf 0x820810 (a missing vertex answers the
  head node's never-written value field: `// ORIGINAL-BUG:`), Vertices 0x820730. Vertices' list is
  `std::vector<LayerVertex, GZServiceAllocator>` (the allocator service, not the CRT heap), so the test runs under
  `svcfx::AllocatorScope`.
- **Record:** u32 class id (own slot 5), u32 version 1, GZStr name ("cVertexLayer" / "cFencePostLayer"), s32 count,
  then per entry s32 level, f32 x, f32 y and the value (s32 id / u32). Read's entry locals persist across entries
  (keep-on-fail mode tests them once the header and first entry are whole).
- **Test pattern** (reusable for the other map-backed pieces): plant the maps with `std::map`'s own inserts in the same
  order on each side (identical trees), plant the head node's value word, and dump each map as a tree (size, head flags,
  preorder colour/links/payload, extreme links) after every call of a random member sequence.
- **cWorldDB's use (lane VP):** Init builds `new cVertexLayer`; slots 26 / 27 (`SetObjectVertex` /
  `RemoveObjectVertex`, void) and 68 (`ObjectAtVertex`) call Add / Remove / Contains / ValueOf directly.
  tests/world_db.cpp has no recorders at those RVAs any more: case 16 passes real vertices and dumps both index maps as
  trees, the index's vtable word normalised.

## cWorldDB (WL-0b notes)

- **StoreVTable 0xd0db20** (slot 42): stores 0xebb730 through its argument and returns the argument (the original's
  `mov eax,[esp+4]` leaves it in eax; the guard's arity warning). Declared `void *StoreVTable(void *)`, tested.
- **Load 0xd0fb30 / Create 0xd0ef80 (lane 261206y):** ours, with VisibilityFromBytes 0xd137b0, SetUpStatics 0xd15080,
  ShiftLevels 0xd0d040, RebuildDerived 0xd17090 (tests/world_db_rebuild.cpp) and Create's helpers: LotHeights
  (0xd155b0 / 0xd165f0 / 0xd16d20), Smoothing (0xd15190 / 0xd16850 / 0xd16da0 / 0xd16e70 / 0xd16cd0 / 0xd15750) and
  MarkLotRoadSides 0xd13a60 with LotEdges (0xd15240 / 0xd15860 / 0xd15660; the original's 0xdc-byte layout, since
  0xd16a90 still reads it). Still game code by RVA: the lot helper 0x81e800 / 0x81ea20 / 0x81ee30 / 0x801530, the road
  side marker 0xd16a90 and TerrainTypeIsRoad 0x7e04a0. Narrowed in WorldDB_Run case 26 (`// ORIGINAL-BUG:`): a null lot
  in Create, and Load of a saved lot into an empty database (a 0 row or column count: the original's visibility walk
  writes through the null grid). The STL resizers 0xd0ae70 / 0xd0b1b0 / 0xd145e0 are library code, left alone.
- **Left:** thunks and the residue not looked at. The pattern table is our cStringMap since lane VQ (WL-0c).

## c2DArray\<tVertPaintInfo\>

cWorldTerrain's vertex paint (lane VP): the generic c2DArray (src/ts/c2DArray.{h,cpp}, status group c2DArray) with
`tVertPaintInfo {u8 paint[3] = ff ff ff; u8 flag = 1}`; vtable 0xe0464c, class id as the other copies.

- **Write 0x804d40:** header as the other copies (clsid via own slot 5, u32 version, GZStr "c2DArray"), but width and
  height go out **signed**; per element the count of paint bytes before the first 0xff (of 3), u8, then those bytes.
- **Read 0x803340:** clsid / version checked, name ignored, Resize to the record's sizes, then per element a u8 count and
  that many bytes; the rest 0xff, the flag 1. If the terrain record version being read (the global 0x10df504, stored by
  cWorldTerrain::Read 0x8034d0) is < 4, each byte is read as a u16 (low byte kept). The count and the u16 locals live
  across elements. `// ORIGINAL-BUG:` a count over 3 is not clamped: the bytes run into the next elements (and past the
  array after the last).
- **Resize 0x8040b0** fills with the default {ff ff ff, 1}; **vf6 0x801730** / body **0x801440** as the other copies.
- **Slot 5 0x4af570** (`shared_vf`, all three c2DArray copies only) hooked under the family rule.
- Test: tests/world_c2darray_paint.cpp (terrain versions 3 / 4 / 0 / 7, overflowing counts, modes A and B, throws at
  every call). tests/ts_c2darray.cpp's fail sweeps used to stop at fail 0 (the total was overwritten); fixed.

## cWorldTerrain

`nTSWorld::cWorldTerrain` (lane 261207d): src/world/cWorldTerrain.{h,cpp}, tests world_terrain*.cpp, status group
cWorldTerrain. Only the factory 0x801f90 is hooked; every other body is in effect through it.

- **Model:** a height per tile corner (c2DArray<float>), water where a corner is far enough below the world's ground
  elevation (levelled per connected body by UpdateWater), and four paint vertices to the tile, each naming at most three
  layers with one weight array per layer.
- **Water settings** are class-wide, read once from WaterRepresentationParameters.
- **Left original:** the lot-from-segment fitter used by CreateFromSegment (0x81e800, 0x81f670, destructor 0x801530).
  QueryInterface 0x8032e0 (a member, hooked through QueryInterfaceEntry) and 0x801ff0 keep their TSWorld hook rows.

## WL-3a notes (lane 261207f)

Real classes, hooked at their factories: `nTSWorld::cWorldPool` (src/world/cWorldPool.{h,cpp}, 19 functions),
`nTSWorld::cWorldCurvedPool` (cWorldCurvedPool.{h,cpp}, 17) and `nTSWorld::cWorldOutsideSupport`
(cWorldOutsideSupport.{h,cpp}, 23). Narrowings and mutant counts are on the status rows.

- Folded bodies with no row: 0x810d80, 0x811290, 0x8117f0, 0x80ff70, 0x80f1b0 (pools), 0x1e5370, 0x6b7da0, 0x81d9e0
  (outside support).
- Callers typed: WorldHeightQueries.cpp (pools slot 17) and cObjectPlacement.cpp (outside support slot 9) now use typed calls.

### cProxyManager: complete

`nTSWorld::cProxyManager` (lanes 261208o, 261208r): src/world/cProxyManager.{h,cpp}, tests
tests/world_proxy_manager.cpp and tests/world_proxy_manager_passes.cpp, status group cProxyManager. 0x1c bytes:
cIWorldProxies +0, cRZUnknown +4, two name maps +0xc, two GUID maps +0x14. cWorldDB makes one per save (Init,
CollectFrom, Write, Shutdown) and per load (Init, Read, ApplyTo, Shutdown). No original calls remain.

- The maps are: floor and wall pattern name -> stand-in name; wall part id and roof pattern -> stand-in id. CollectFrom
  records the stand-in of each used product that has one of its own; ApplyTo swaps out what the catalog now lacks.
- Catalogue products are typed in src/ts/cITSCatalogProduct.h. A face declaring a method with the same name as one of a
  virtual base gets no slot of its own, so placeholder names must differ per face.
- The three wall edits the passes use are src/world/WorldWallEdits.{h,cpp} (0x7f2200, 0x7f2010, 0x7f1df0).
- 0x81aba0 is `std::map<uint32_t, uint32_t>::operator[]` (STL; not hooked).

## cSerializableMap

`nTSWorld::cSerializableMap<K, V, Less, cProxyManager>` (lane VP): src/world/cSerializableMap.{h,cpp}, tests
tests/world_serializable_map.cpp, status group cSerializableMap, hooks src/hook/tables/cSerializableMap.cpp. Both
copies are cProxyManager's, made by its Init 0x81adc0. Since lane 261208o it is a real class
(`cRZUnknown, cIGZSerializable`, a `std::map` member), reached from the hooks through cSerializableMapAdapters.

- **Layout (0x18):** cRZUnknown +0 (vtable, count), cIGZSerializable face +8, `std::map` +0xc, a u32 at +0x14 (primary
  slots 6 / 7, the shared 0x20daf0 / 0x149d00, set / get it; the record carries it). The original's destructor stores both
  tables, runs ~cRZUnknown 0x1b9096, then frees the tree.
- **Record:** u32 class id 0xace46235 (through the face's slot 5), u32 version 1, u32 the +0x14 word, s32 count, then
  key / value per entry in key order. Read checks id and version (false otherwise), reads the word straight into the
  object, then inserts each pair whose key is new (lower bound, then the node): **the map is not cleared** and an
  existing key keeps its value. The key / value locals live across entries.
- **GUID copy** (vtables 0xe051a8 / 0xe051cc; u32 keys and values, unsigned order, 0x18-byte nodes): dtor 0x81ac60,
  Write 0x81d0f0, Read 0x81bc20, all **verified**.
- **Shared** (both copies only): QueryInterface 0x81bb90 (null out fails; 0xe4fda3d4 answers this + 8, or 0 for a null
  this, and AddRefs through slot 1; else 0x1b945c), the face thunk 0x81bbcf, the face's GetGZCLSID 0x81adb0: verified,
  hooked under the family rule.
- **String copy** (lane VQ; vtables 0xe05168 / 0xe0518c; cRZString keys and values at node +0x10 / +0x30, 0x50-byte
  nodes, order `_stricmp` of the two strings' ToChar (slot 5) < 0): dtor 0x81aca0 (tree erase 0x2567d0), Write 0x81d190
  (two GZStr per entry), Read 0x81bd90 (two fresh local cRZStrings per entry), all **verified**
  (tests/world_serializable_map.cpp, templated over both copies). The original's out-of-line std::map insert 0x81a8a0
  (called only by that Read) is library code: not hooked, in effect through its caller. The original reads Read's count
  into the stream argument's own stack slot, so a failed count read that leaves it untouched loops by the stream's
  address; ours reads none (a narrowing, stated in the test and the status notes).

## cStringMap\<G\>

`nTSWorld::cStringMap<unsigned short>`, the floor pattern table (lane VQ): src/world/cStringMap.{h,cpp}, tests
tests/world_string_map.cpp, status group cStringMap, hooks src/hook/tables/cStringMap.cpp. cWorldDB's `PatternTable` is
now an alias of it (Init builds ours with `new`; UsePatternName / PatternName / PatternId call slots 9 / 8 / 7 by name).

- **Users:** the ctor 0x813b30 is called by cPartitionManager vf3 0x815ae0, cWorldDB Init 0xd0e6b0 (ours) and cWorldDB
  Load 0xd0fb30; the vtable 0xe050a8 is stored only by the ctor and dtor, so the ctor hook makes every table ours.
- **Layout (0x20):** vtable, refcount +4, table word +8 (the key the pattern catalog files names under; the ctor leaves
  it, cWorldDB::Init sets 1), byte +0xc (ctor 1, cWorldDB::Init 0: whether id 0 can be handed out), map A
  name -> {u16 id, u32 use count} +0x10 (0x1c nodes), map B id -> name +0x18 (0x18 nodes). Names are the catalog's
  strings (pointers, never copied), ordered null first then `_stricmp`; map A never holds a null name (the original's
  find helper builds std::strings from the keys and crashes on one).
- **Slots:** 0-2 folded (QI shared_vf_178b20 riid 1 only, AddRef 0x148fb0, Release 0x4b1d00; ours only in our vtable),
  5 GetGZCLSID 0x815980 (0xcac4fc40), 6 deleting dtor 0x8141f0 (map B, then A), 7 IdOf 0x819d20 (null or absent:
  0xffff), 8 NameOf 0x816050 (id by address; null for none), 9 NextId 0x816680: starts at `byte == 0 ? 1 : 0` and walks
  map B in order while id <= candidate, one up per id (`// ORIGINAL-BUG:` ids below the start count too, so with the
  byte clear the set {0, 1} gives 3).
- **Record:** u32 class id (own slot 5), u32 version 1, GZStr "cStringMap", s32 map A size, then per entry GZStr name,
  u16 id, u32 use count. Read checks id and version, ignores the name, clears A then B, takes the catalog (cached app
  singleton slot 16), then per entry: catalog slot 42 (table word, text, 0); a hit's slot 7 is the key; a miss makes a
  catalog entry through the director framework's GetClassObject(0x2ac90e94, 0xe9da450e) (virtual base 2: slot 6(1),
  slot 1(0); slot 0(word ? 1 : 2); slot 1(text); catalog slot 10(word, entry); key = slot 7; release through virtual
  base 1, vbtable at entry +4). Then `A[key] = {id, count}`, `B[id] = key`. The u16 / u32 locals live across entries.
- **All 8 hooked functions verified** (difftests with svcfx fakes for the singleton, catalog and framework and a test
  entry object with a vbtable). AddUse 0x814b40 and RemoveUse 0x8176e0 (the use counts
  cPartitionManager keeps) verified by lane 261207j in World_PartitionManager. The helpers 0x8135e0 / 0x8138a0 /
  0x814130 / 0x814080 are std::map bodies (lower_bound / find / insert / erase): library code, never ours.

## cWallLayer

`nTSWorld::cWallLayer` (lane VQ): src/world/cWallLayer.{h,cpp}, tests tests/world_wall_layer.cpp, status group
cWallLayer, hooks src/hook/tables/cWallLayer.cpp.

- **Users:** cPartitionManager holds three (its vf3 0x815ae0 constructs them; ctor 0x81ff50 is its only caller). The
  vtable 0xe0536c is stored only by the ctor and the destructor body 0x81ffa0, so the ctor hook makes every layer ours.
  The members are called from cPartitionManager only: Clear 0x8200b0 (vf10, vf13), Erase 0x820240 (vf15, vf17, vf21,
  vf87), SetHalf 0x820290 (vf20, vf36, vf37, 0x814d60), Has 0x820300 (vf41), Half 0x820340 (vf51, vf52), First 0x8203a0
  (vf17, vf50, vf74, 0x816460), the setter 0x820080 (vf16, vf20, 0x814d60).
- **Layout (0x10):** vtable, refcount +4, `std::map<int32_t, {u32 first; u32 second}>` +8 (node 0x1c: key +0x10, first
  +0x14, second +0x18). The second word is used as two u16 halves: index 0 the high one (node +0x1a), index 1 the low one.
- **Slots:** 0 QI 0x8200d0 (riid 1 or the class id, non-null out; AddRef through slot 1), 1-2 folded (0x148fb0,
  0x4b1d00), 3 Write 0x8203f0, 4 Read 0x820100, 5 GetGZCLSID 0x8200c0 (0x8a84d7b0), 6 deleting dtor 0x820060 (0x10).
- **Members:** Has / First / Half answer 0 for a missing key (Half also for an index other than 0 / 1); SetHalf
  changes an existing entry only; Erase removes the key's entry if any.
- **Record:** u32 class id (own slot 5), u32 version 1 (read as u32), GZStr "cWallLayer", s32 count, per entry in key
  order s32 key, u32 first, u16 high half, u16 low half. Read checks id then version, reads the name (ignored) and the
  count, clears the map, then `map[key] = {first, high << 16 | low}` per entry; the four entry locals live across
  entries, and the high half is read into the stream argument's own stack slot (before any read it holds the stream
  pointer's low half).
- **13 functions verified** (difftests on the members, both destructors, QI with a test table whose AddRef differs, and
  Write / Read with gridfx streams). The setter 0x820080 (39 bytes) does `map[key] = {value[0], <an
  uninitialised stack word>}`; ours stores 0 (`// ORIGINAL-BUG`): every cPartitionManager caller sets both halves after
  it or never reads them, so verified by lane 261207j in World_PartitionManager, which compares every half read. The map's
  operator[] 0x81ffb0 is library code (std::map), called by Read and the setter in the original only.

## Wall graph: cWallVertex, cWallSection, cWallEdge (WL-0d, lane VR: done)

Three real classes on interfaces (standalone shape), in src/world/cWallEdge.{h,cpp}, cWallSection.{h,cpp} and
cWallVertex.{h,cpp}, hook tables beside them, tests world_wall_edge.cpp, world_wall_section.cpp, world_wall_vertex.cpp.
cWallGraph (WL-2) builds them. The loose helpers that used to sit in the TSWorld group (the edge slots, WallSectionEntry,
WallVertexCopyFrom) are folded into the classes.

- **cWallEdge** (vtable 0xe053f4, 38 slots, 0x18 bytes; 27 functions verified) is a quad-edge record entry
  (Guibas-Stolfi): +4 a flag byte, +8 its index 0-3 in its section, +0xc Onext, +0x10 the vertex, +0x14 the owner. Slots
  6/7 Rot, 8/9 InvRot, 10/11 Sym, 12/13 Onext, 14-27 the compositions (15 = Rot.Onext.Rot = Oprev); 30 and 32 the edge's
  angle (through the vertex's slot 5); 37 0x820c20 deleting destructor (0x18), body 0x820c10. Tests plant 16 edges over
  fake vertices by hand.
- **cWallSection** (vtable 0xe05300, 5 slots, 0x68 bytes; 4 verified): id +4, four cWallEdge at +8; the constructor
  0x81fc70 gives each its owner and index and links Onext 0->0, 1->3, 2->2, 3->1; EdgeAt (slots 1 and 2) is this + 8 +
  24 * index.
- **cWallVertex** (vtable 0xe0532c, 10 slots, 0x1c bytes; 8 verified): id +4, position +8 (-1, -1, 0 by default), first
  edge +0x14, edge count +0x18. AddEdge 0x81fe40 keeps the first unless its angle is greater than the new edge's (the
  original's x87 compare makes a NaN keep the first; the NaN rigs caught the SSE-style `<=`); RemoveEdge
  0x81fef0; EdgeForAngle 0x81fe90 (the original dereferences the first edge, so an empty vertex is never asked);
  SetPosition 0x81ff30 reads src+8 after writing this+8, so an overlapping source sees the write.
- **Shared one-word slots stay unhooked** (bodies shared with unrelated classes, under 12 bytes), ours only in our
  vtables: cWallEdge 0x20daf0, 0x14a260, 0x1eeb80, 0x149c60, 0x145770, 0x149d00, 0x46390, 0x1458b0, 0x149cf0;
  cWallSection 0x1489e0, 0x147a30; cWallVertex 0x1489e0, 0x147a30, 0x142840, 0x148ba0, 0x149d00.
- **Open:** two cWallEdge bodies 0x820be0 and 0x820c10 are still named FUN_ (a rename needs an annotate --apply facts
  file). No ORIGINAL-BUG found in the three classes.

## Wall graph and rooms: cWallGraph, cRoomManager (WL-2a, lane 261207e: done)

Both are real classes (src/world/cWallGraph.{h,cpp}, src/world/cRoomManager.{h,cpp}), tested together on the lotfx
world half (tests/world_wall_graph.cpp drives the graph with our room manager attached; tests/world_room_manager.cpp).

- **cWallGraph** (0x6c bytes; class 0x0a284d0b, iid 0x2a284d16): primary vtable 0xe047e8 (25 slots, slot 24 the
  deleting destructor 0x805980), serializable face +4 at 0xe04850 (iid 0xe4fda3d4). Members: the vertices (a vector
  sorted by position), sections and faces, a `c3DArray<cWallTile>` grid (4 quarter bits per tile) and its origin, the
  room manager, the name ("TSWorldWallGraph", SetDefaultName 0x806ab0). The graph is a quad-edge structure over the
  WL-0d cWallSection / cWallEdge / cWallVertex: AddWall links a section at both ends (LinkSection, Splice) and splits a
  face when it closes a ring (SplitFaces); RemoveWall unlinks and merges (MergeFaces); each side's face queues its
  quarters with the room manager (QueueFaceSegment, AssignFaceSides). Queries: FindWall, FindVertex, WallInRect,
  AnyWallCrosses (45-degree walls through WallFrame rotation, others through the general test), AnyWallNear,
  VisibleWalls (a grid walk from each light to the target).
- **cRoomManager** (class 0x2a68e1ef, iid 0x4a68e1ff): vtable 0xe04904 (21 slots); the grid as
  `c3DArray<cRoomIDTile>` (four sint16 room ids per tile), the change queue as std::map, the room tile lists as
  std::unordered_map.
- **Hooks:** cWallGraph constructor 0x805650 and factory 0x806a30; cRoomManager constructor 0x80a2d0 and factory
  0x80b820. Everything else is reached only through them: `in_effect: "callers"`.
- **Original calls:** 0x7f2340 (AssignFaceSides, MergeFaces) and 0x7e2db0 (MergeFaces), through `OriginalFunction`.
- **STL internals, written as idiomatic STL, not hooked:** 0x8050a0, 0x805460, 0x805550 (the graph's vectors and
  sorted insert); the room manager's map / unordered_map internals 0x809f90, 0x80a0a0, 0x80a110, 0x80a160, 0x80a1c0,
  0x80a480, 0x80a5d0, 0x80c7a0, 0x80c950, 0x80cbb0; external 0x256950, 0x3d0b80, 0x510470, 0x2e57d0, 0x2c9bd0,
  0x4051c0.
- **Shared, not hooked:** 0x80bed0, 0x806aa0; the folded slots 0x808d30, 0x808190, 0x5773e0, 0x806c60, 0x807330,
  0x806c50 and AddRef 0x145260 (ours only in our vtables). The serializable's adjustors 0x806cbd (QI) and 0x807255
  (Release) are not hook points. 0x80b880 stays mapped.
- **ORIGINAL-BUGs reproduced** (marked in src): SetRoomManager appends the kind's name; Validate walks faces by the
  vertex count from a first edge no face has; VisibleWalls indexes visited tiles without the grid origin; Read
  overwrites existing vertices and sections without freeing them; an unused quarter leaves direction and mask
  uninitialised; cRoomManager's quadrant 0/15 lookup and SetRoom's empty-mask move. Each is a written narrowing in the
  test headers and on the status rows.
- **Mutants** (after the pre-merge review fixes; reasons per status row): cWallGraph 155 (139 killed, 16
  equivalent); cRoomManager 74, counting its c3DArray::ShiftLevels and the folded Release 0x80bed0 (73 killed,
  1 equivalent).
- **0x806a90 GetGZCLSID** is in effect through callers. Its trap names two hooks: the graph's constructor, since
  only a graph the original built carries vtable 0xe04850, and the TSWorld COM director's constructor 0x7e5b50,
  which calls it directly.
- **Release 0x80bed0** is folded across unrelated classes (the vtables of cRoomManager,
  cCompositionTreeReadOnlyTraversalT and cPrintCompositionTree). It is not hooked; its status row is in
  cRoomManager's group, as `docs/verification.md` asks for a folded shared_vf_* body.

## Terrain geometry data and node (WL-4a, lane 261207i: done)

`sg/cTerrainGeometryData.{h,cpp}` (with `cSubset`) and `sg/cTerrainGeometryNode.{h,cpp}`; the layouts and the grid's
indexing are in the headers.

- The data is the vertex grid cTerrain, the terrain nodes and the water builder share: W x H tiles, each a centre
  vertex and four triangles. A triangle has at most one base subset and any number of layer subsets; the node draws one
  subset kind, one element per non-empty subset.
- `UpdateCliffs` paints steep, dry triangles; "dry" is cTerrain's 0x295d30 (still original, WL-T), which forwards to
  cWaterGeometryBuilder::IsTriangleDry.
- Float behaviour that matters: a NaN normal counts as steep (`CliffPlane`), and a NaN height never moves a cell
  bound (`GetCellsBound`).
- 0x3b3fe0 (`GetWidth`) is a shared folded body: not hooked; its status row says so. `GetScale` 0x3b58e0 has no row.
- Both classes' other functions are all hooked, not only their vtable slots: cTerrain, still original, calls many of them
  directly.
- The compiler's adjustor and vtordisp thunks have `verified`, no-hook rows; the tests call through each face.
- The `kMarked` triangle flag (0x3b35e0 / 0x3b5580) is unidentified until cTerrain is written.

## Partition manager: cPartitionManager (WL-2b, lane 261207j)

`nTSWorld::cPartitionManager`: src/world/cPartitionManager.{h,cpp} (layout, graph roles and the interface
`nTSWorld::cIPartitionManager`, 88 slots, in the header), test tests/world_partition_manager.cpp (World_PartitionManager,
600 seeds), status group cPartitionManager, hooks src/hook/tables/cPartitionManager.cpp.

- **In effect:** the class factory 0x815910 and the constructor 0x813be0 are hooked, so every manager is ours and the
  original's slots and helpers are reached only through callers (`in_effect: "callers"`). QueryInterface 0x816c40 and
  slots 5 / 6 (0x818900, 0x8188e0) are hooked too, for the pointers the game keeps to them. The compiler thunks 0x816c75
  (QueryInterface) and 0x8141dc (deleting destructor) are 8 bytes and left unhooked (verified rows, `"hooked": false`);
  FindNamedWall 0x815340 (8 bytes, a tail jump through graph 7's FindWall) is reached only by callers that are all ours,
  so it is trapped (`in_effect: "callers"`).
- **Test:** two sides built per seed (a quarter through the constructor adapter on memory of our own), 40 random ops
  over every slot (walls of each kind, fences, posts, patterns, rooms, regions, shift / level count, Restart / Reset /
  Rebuild, Write / Read through the persist fakes), the manager's members dumped after each op, the messages it posts
  compared by data, the final Release under the free recorder. Stand-ins: the CRT rand 0x83c90a, WallIsRaised
  0x7e2050 (still original: `original_calls`; salted per call in op 31 so RemoveRaisedWalls finds raised walls),
  the room behind a wall 0x7f2340 and the wall at a point 0x7e2db0. The manager is also dumped once before Init, for
  the constructor's values.
- **Calling conventions:** RoomKindIndex 0x818680, RoomResourceType 0x8186b0 and GraphResourceType 0x819fd0 are
  `__stdcall` statics (`ret 4`); calling them as `__cdecl` drifts the stack. PrunePosts dereferences its out list
  (no null check in the original, none in ours).
- **Callers:** WorldCatalog, WorldHeightQueries, WorldStructureQueries and cFloorColorGrid call the manager through
  the typed `nTSWorld::cIPartitionManager`.
- **Mutants:** 195 killed and 14 equivalent (graph checks subsumed by the bound check after them, mReady set again
  before Reset / Read return, rooms re-inited by the Rebuild that follows every Reset, the name map ordering a null name
  first, a freed node's id read after the swapped erase). The review dropped the null-graph guards the original lacks. Every row has at least one kill. Hand mutants aim at each
  query's graph index and result. The dump carries the id layers' entry counts, and half the seeds call Shutdown before
  the last Release.
- **Narrowings** (test header): walls as the wall graph's test (inner corners, no overlaps); Restart / Reset followed by
  Rebuild; room kinds 0..2; the segment getters 29 / 46 / 73 and GetPostId run after their Has (the original reads the
  missing wall or the map head).
- **ORIGINAL-BUG:** BestPostFor's starting value (pointer bits as a float), the room slots' unchecked kind index;
  cWallLayer::Set 0x820080 stores an uninitialised second word (ours 0: every caller sets both halves or never reads
  them). GetWallRecord / GetFenceRecord start their record at 0 (not uninitialised: record 0 names the first pattern).
- **STL, not ours:** 0x8135e0 and 0x8138a0 (named in the brief) are std::map lower_bound / find; ours use std::map.
- **Left:** WallIsRaised 0x7e2050 (WorldUtils) is still original. WorldCatalog's helpers are named by what they answer
  (typed `cIWallPartEntry` / `cIFenceFace` in WorldCatalog.h). Slots 79 / 80 return the room manager's int16 room
  id; Ghidra's older method fact says u32 (factgen finding, left as is).
  Typed calls still to convert: raw slot calls in cLightMapManager (slot 50 x2), cLightSnowGeometryBuild (slot 79) and
  cWallDiffusionManager (slots 40 x2, 50), and about 30 `ifaces::cIPartitionManager` uses in 15 sg files (awnings,
  camera, lighting, object bones / footprint / module, shadows, sun height map, terrain overlay, wall diffusion).

## Roof layer: cWorldRoof (WL-R0, lane 261208s)

`nTSWorld::cWorldRoof`: src/world/cWorldRoof.{h,cpp} (layout, the interface `nTSWorld::cIWorldRoof` with 45 slots,
and every slot's meaning, in the header), test tests/world_roof.cpp (WorldRoof_Run, 1500 seeds), status group
cWorldRoof, hooks src/hook/tables/cWorldRoof.cpp. It is a concrete class with three vtables, all registered as
vt pairs: 0xe04a4c (+0, cRZUnknown, 6 slots), 0xe04a68 (+8, cIWorldRoof, 45 slots) and 0xe04b20 (+0xc,
cIGZSerializable). sizeof 0x50. The members are 16 per-level `unordered_map<int, cRZAutoRefCount<cBaseRoofType>>`
(+0x10), the id-to-level map (+0x1c), the world (+0x3c), the last id given out (+0x40), the pattern key (+0x44), the
visible byte (+0x48) and the layer's pitch (+0x4c).

- **In effect:** only the factory 0x80e5e0 is hooked (it returns the +8 face). Every other row is
  `in_effect: "callers"`, trapped by `Hooks.cWorldRoof_Create`. QueryInterface 0x80f370 and GetGZCLSID 0x80e640 moved
  here from TSWorld: they were hooked there and are now ours through our vtables. The folded bodies are overrides only
  and are never hooked: 0x20c6f0 SetRoofPattern, 0x1674b0 GetRoofPattern, 0x147d00 GetRoofCount, 0x44c530 IsVisible,
  0x1547a0 GetPitch, 0x18a7a0 slot 14, and Write(writer) / Load(segment) 0x80ff70 / 0x80f1b0, which are shared with
  the pools.
- **Roof types:** StoreRoof 0x80d6e0 makes the roof by type; the jump table at 0x80dd30 confirms the mapping. The
  diagonal types (10 to 14, 19 to 21) are ours. The orthogonal ones still go through the original constructors in
  `original_calls`: 0x7f50c0, 0x7f5240, 0x7f57c0, 0x7f4ed0, 0x7f52a0, 0x7f5420, 0x7f4770, 0x7f4d30, 0x7f5460 and
  0x7f5050. After construction: SetPitch (skipped for type 6), ResizeHeights, then BuildHeights.
- **Behaviour worth knowing:**
  - SetVisible stores the byte, then posts 0xac6c30cb carrying it.
  - Shutdown empties only the level maps; the id map keeps its entries until Reset.
  - IsOnGableEnd and SurfaceNormalAt dereference GetRoof(id) unchecked.
  - Read does not Reset first (Load does), and its reads are unchecked (ORIGINAL-BUG; ours start at 0).
  - ListRoofsInRect's high bounds are always x1 / y1 (ORIGINAL-BUG, kept; every caller passes the corners in order).
- **Callers:** cLightMapManager and cLightingManager call the typed `nTSWorld::cIWorldRoof` (IsOnAnyGableEnd,
  CeilingHeightAt) instead of raw slots 37 and 22.
- **Test:** two sides per seed (the original factory and ours), 10 to 59 random ops over every slot, Read / Write
  through stream fakes, and QueryInterface on all three faces. The whole layer is dumped raw after each op: the level
  maps, every roof's fields and heights, the id map and the members. Posted messages are compared by data. The world,
  framework and persist services are fakes; GroundHeightAt is ours.
- **Narrowings** (test header and status notes):
  - The layer is Init'ed first, and levels stay within its 16 slots.
  - Roof corners are on whole tiles, the first below the second, as the roof tool places them. Off-grid, half-tile or
    reversed corners make the original's orthogonal height builders (e.g. type 17 at 1.5 tiles wide) leave heights
    unwritten or computed from stale stack.
  - SurfaceNormalAt and IsOnGableEnd are asked only for ids GetRoof finds.
  - Explicit ids (AddRoof's and a stream's) are never ones the level maps hold, and are distinct within a stream.
    Re-adding a held id orphans the old roof in its level map, and RoofNormalAt's own SurfaceNormalAt then dereferences
    null. The game names explicit ids only on a load or an undo.
  - The visible byte's padding is not compared.
- **Mutants:** 84 run, 80 killed (73 of 77 on status rows, all 7 on folded header overrides), plus QueryInterface's
  null-out check (killed: every face is also asked with no out). All four survivors are equivalent for reachable states.
  RoofHeightAbove's NearCorners flip: an exact -1 height already passed InterpolatedHeight's inside test, which lies
  within NearCorners' region. IsOnGableEnd's floor: whole-tile corners. OnDiagonalEdge's square-roof tie: it moves
  edges 0 and 3 only on a square anti-diagonal roof, whose ridge flags send types 13/21 to both edges together and 14
  to edges 1/2 (probed, op 26 case 2). RoofNormalAt's comparator: it reorders only z-tied normals, which the probe found
  only within one slope family ((+-s, 0, c), (0, +-s, c)), where every partial sum is exact.
  Directed cases (op 25, 26) build stacked roofs, four roofs meeting at a corner (like, unlike at one pitch, unlike),
  room roofs with tiles at their edges, square anti-diagonal single-edge roofs, and points on the diagonal gable lines
  and box sides.
- **Folded rows:** GetPitch (`shared_vf_1547a0`, +0x4c) and IsVisible (`shared_vf_44c530`, +0x48) are verified through
  our vtable, unhooked (one body in several unrelated classes' vtables).

## Left (from the backlog, 2026-11-03)

- cWorldDB (JC): done by lane 261206y (Load, Create, their helpers; the five helper hooks dropped). Remaining original_calls: pattern table ctor 0x813b30, 0x7dd9d0, the lot helper 0x81e800/0x81ea20/0x81ee30/0x801530, 0xd16a90, 0x7e04a0.

## Lot catalogue (lanes 261207k, 261208n, 261208p, 261208v, 261209a)

Done: `cTSBaseLotInfo` (`src/ts/cTSBaseLotInfo.*`) and `cTSLotCatalogEntry` (`src/ts/cTSLotCatalog.*`; 0x2c bytes, game
vtables 0xdcc80c / 0xdcc828, interface id 0xecd73aa3). Compiler thunks and bodies shared with other classes have `verified` rows without hooks; leaves under 5 bytes, jump
stubs and folded adjustor thunks have none (`docs/verification.md`). The entry's constructor is inline in 0x4c46b0 (AddEntry,
now ours), so every entry is now built with our vtables. +0x14 / +0x18 are
named below. `src/ts/cTSLotInfo.cpp` still carries older placeholder shape debt.

`cTSLotCatalog` (lane 261208n, partly): 0x24 bytes, vtables +0 0xdcc7a4 / +8 0xdcc7c4, two vectors of counted entry
references at +0x0c and +0x18. Ours: QueryInterface, destructor, class id, slots 3, 4 and 8-12, HasLot, SortLists,
RemoveLot, FindFreePackageName and PostCatalogMessage (the last two are static `__cdecl`: a plain `ret`). The class is
abstract and the game still builds it, so it has no vtable pair yet. Its entries do: `tests/vt_pairs.cpp` pairs `cTSLotCatalogEntry` (0xdcc80c, its
entry face 0xdcc828) since 261208p, when our AddEntry (0x4c46b0) began building them.

- Order (0x4c7e80): by the entry's half-word, 0 first, 0xffff last, the others high to low; ties by index, high to low.
- RemoveLot renumbers the later entries, deletes the lot's data when asked (DeleteLotData), releases the persist
  segments of `cx_%08d` and erases the entry; it searches the first list only. A null entry after the match would crash both.

Lane 261208p (WL-L2b, partly): AddEntry (0x4c46b0), AddLotPackage (0x4c4cd0) and DeleteLotData (0x4c73b0) are ours and
verified (`tests/world_lot_catalog_ops.cpp`, svcfx fakes for the persist system, COM and everything they hand out).
- AddEntry(lotId, package, secondList, sort): no entry when the lot is listed or there is no persist system. A file
  ref (0x0b54e37d) bound to the package, the lot record (type 0x6c589723) opened as a stream (0x051b11bd) and read into
  a fresh cTSBaseLotInfo; the package's STR# 0xa46 strings 1 / 2 replace name and description when not empty; the sort
  rank is the group's packed-file group (persist slot 14). Appended to the chosen list with its index, then: the first
  FAMI key's family (when its texts load) and the lot picture (0x856ddbac / 0x6cd85218, buffer 0x06f1568e, image
  0x20732180); the value a simulator (0x53494d49) gives after reading the package (`GetLotValue(false)`); the thumbnail
  from the UI service manager's service 3 (`GetUIServiceManager`; asked twice). Any failure before the entry is
  listed returns false; after it, the rest is optional.
- AddLotPackage: `cx_%08d`; when the persist system has no segment for its group, opens one in the lots folder
  (0x3b2271bb, flags 1, 1, 1); then AddEntry into the first list.
- DeleteLotData: the package's first FAMI family; deletes its resources, then for every member id and every source key
  the family segment's neighbour import/export context (0x2db5c0f4 via cTSDataImporterExporter 0x4db5c310) maps, opens
  the character file `GetCharacterName` names in the lots folder and releases its segments when the system holds one.
  The family manager is asked for and not used.
- Entry words named: +0x14 is the lot value (`int32_t`, AddEntry), +0x18 the sort rank (packed-file group), the
  "image" was the family.

Lane 261208v (WL-L2c): slots 6, 7, 13, 14, 16 and 0x4c20e0 are ours and verified (`tests/world_lot_catalog_slots.cpp`,
`_export.cpp`, `_import.cpp`).
- AddNeighborhoodLot (slot 6): picks a free package number starting at the lot's, WriteLotPackage, AddLotPackage, then
  message 0xec06fdd1.
- WriteLotPackage (0x4c20e0): lot (slot 13) and save information into the package; a family living there goes along
  (slot 14, one package per character) and then leaves the neighbourhood.
- PlaceLot (slot 7): a new neighbourhood lot from a listed one: a cTSLotInfo with the next free number and file name,
  its file filled by CopyPackageToLot (slot 16). Unless temporary, save information; and for a first-list entry not
  kept, the import 0x4c4ed0, RemoveLot and the message. A second-list entry's lot id is its package group.
- CopyLotToPackage / CopyPackageToLot (slots 13, 16) move a lot's resources between groups, with its inventory.

Lane 261209a (WL-L2d1): slot 5 and the family import are ours and verified.
- ScanLotPackages (slot 5, 0x4c6750): lists the lot folder's `cx_%08d` packages into the first list and the permanent
  folders' `*_Permanent.package` into the second, sorting both when anything was added.
- ImportLotFamily (0x4c4ed0, `tests/world_lot_catalog_family.cpp`): the family a placed lot's file carries joins the
  neighbourhood. Each character is loaded in place of one with the same GUID (shared ones keep their neighbour), the
  GUID translation table (`GUIDTranslation::ReadFrom` / `WriteTo`) and both import records are updated, the package's family
  resources leave the lot's file (key filter 0x4c4660), and pets are dropped unless option 6 is set.

Lane 261212i (WL-L2d2 + `cTSLoadLotController` lifecycle/slots):
- `cTSLotCatalog` is now **100% complete** and concrete (`tests/world_lot_catalog_import_dir.cpp`, vtable pairs `0xdcc7a4` +0 / `0xdcc7c4` +8 registered via `REGISTER_VT_PAIRS`):
  - `Create` (`0x4c3680`, 149 B): allocates `0x24` bytes, constructs `cTSLotCatalog`, returns the `+8` `cITSLotCatalog` face (or null).
  - `ImportLotPackages` (slot 15, `0x4c2c30`, 15 B) -> `ImportLotPackagesFromDirectory` (`0x4c1330`, 3,500 B, `in_effect: callers`): scans `sourceDir` for numbered `*.package` files, finds their matching character packages via `FindLotCharacterPackages` (`0x4c3730`, 1,317 B, `in_effect: callers`), allocates a free package name in the user's lots folder, copies the lot package, clears attributes (`0x1c3505` with `3, 1`), flushes the segment via `cITSPersistDBSegmentInfo`, and copies each character package.
- `cTSLoadLotController` (`src/ts/cTSLoadLotController.{h,cpp}`, `0x90` bytes, vtable `0xe99f1c` at `+0`, inheriting `cIGZMessageTarget2`, vtable pair registered in `tests/world_load_lot_controller.cpp`):
  - Verified: constructor (`0xc423c9`), destructor (`0xc42483`, `in_effect: callers`), deleting destructor (`0xc42608`), folded `QueryInterface` (`0xc3e271`) and `Init` (`0xc3de9a`), `Shutdown` (`0xc44ae0`), `DoMessage` (`0xc42b90`), `Step` (`0xc42992`, `in_effect: callers`), and `StartLoadLot` (`0xc44b8c`, `in_effect: callers`).
  - Lane 261212k (WL-L3): **100% complete** (`tests/world_load_lot_state_machine.cpp`):
    - Verified `StepStateMachine` (`0xc42d84`, 7,280 B, all 38 states `0..0x25` + default), `ResetLotObjects` (`0xc4262a`, 872 B), and `InitSimulatorGlobals` (`0xc449f4`, 236 B), all `in_effect: callers` behind `Hooks.cTSLoadLotController_Construct=1` and wired directly into `Step()`.
    - Named all remaining used fields (`mHasLotEditorRecords`, `mHasLotEditorRecordInst2`, `mLotWidth`, `mLotDepth`, `mLotRotation`, `mFamilyNeedsMoveIn`, `mIsSubLotVisit`, `mPersonAgeMap` typed as `std::map<uint16_t, uint32_t>`, `mFamily`, `mLotFileRef`).
    - Shared external helpers outside `cTSLoadLotController` (`0x20de7c` material manager cache, `0xc49278..0xc4969c` shared with `cTSSaveLotController` / `0xc2f421`) stay cleanly in `original_calls`.

## Roof manager: cRoofManager (WL-R1 part, lane 261208x)

`src/sg/cRoofManager.{h,cpp}`, `tests/sg_roof_manager.cpp`. `nTSSG::cRoofManager` is done; cBaseSGRoof's remainder and
cAppendWallLocator of the WL-R1 row are not part of it.

- Interface `cIRoofManager` (iid 0x0b940c0e, 16 slots) at +0, cIGZMessageTarget2 at +4; size 0x6c; class id 0x2b940c24.
  Entry points: the factory 0x313030 and the constructor 0x3115a0 (hooked); the rest is in effect through callers.
- Per lot level: a composition node in the level's scene frame with a shape ref node under it. Roofs are `cISGRoof`
  objects (slots 19 rebuild, 21 detach, 22 geometry node) keyed by world roof id; snow roofs by id + 100000.
- Roof types 1..22. Eight constructors remain in the image (`original_calls` of 0x3118c0): hipped, half-hipped,
  mansard, pagoda hipped, conical, dome, octogonal and glass gable. All five plain gables, diagonal and snow
  classes use `new` (261212d). Type 15 has no snow roof; 20 and 21 get the plain pagoda snow classes; 22 is the octagonal
  class with type 22 and its snow roof with type 9. Any other type makes AddRoof (0x3118c0) call through null.
- Snow roofs exist only while the weather's precipitation kind is 1 with intensity 2 and the toolbar's panel mode is 2.
- Original bugs: frame nodes are dropped without being taken out of their scene frames by SetLevels (0x313720) with
  disjoint ranges, PopLevel (0x313350, a shrinking SetLevels) and Shutdown (0x313c10).
- Not done: the roof classes' callers still reach the manager through their own declarations.

## Level-of-ground and deck-foundation leaves (261209c)
`worldheights::LevelOfGround` (0x7e28d0), `NearestGroundLevel` (0x7e2cc0), `VertexTouchesDeckFoundation` (0x7e2630,
any of the four tiles round a vertex has a quadrant with deck foundation 4) and `SegmentOnDeckFoundation` (0x7e2050,
both ends; formerly "WallIsRaised") in `src/world/WorldHeights.cpp`.

## cWallGeometryNode (WL-W1): complete
WL-W1a (lane 261211j), WL-W1b (lane 261211m), WL-W1c (lane 261211o) and WL-W1d (lane 261212a) are done: the node, its
persistence and draw steps, every batch builder, the interface slots 12-22 with their helpers, the piece classes and
their geometry builders are ours (`src/sg/cWallGeometryNode.cpp`; tests `tests/sg_wall_geometry_node.cpp`,
`tests/sg_wall_piece_builders.cpp`). No original calls are left in the class.
- The piece builders (WL-W1d): `cWallPiece::BuildFrame` 0x33a850 (ends on the ground, mitred corners toward the walls
  beside each end, the light map's u), `BuildOutline` 0x33bbc0 (twelve vertices over six columns, three uv sets),
  `TopHeight` 0x33fcd0, `cWallSegmentPiece::Build` 0x339d90, `cWallVertexPiece::Build` 0x339e80 (a fan over the head
  corners where three or more walls meet) and the slot-3 `BuildGeometry` of cWallSide 0x33d660 / cWallTop 0x33db50.
  0x337c80 / 0x337ed0 are STL (vector insert) and stay library code.
- A side's records take the anchor and height of the column each vertex stands over (`kColumn`), the cap's too.
- Build's `flag` is the add slot's raw int: 0x339d90 keeps its low byte (`mov [ebx+0x34],al` 0x339dcb) as `mFlag`.
- The builders' tests run only graph walls (0x33a894 does not check FindWall's answer) and TopHeight kind 2 only with a
  roof layer (0x33fd58 does not check it).

## cWallManager (WL-W2c)
Done (lanes 261212o WL-W2c1, 261212y WL-W2c2): the whole class is ours (`src/sg/cWallManager.h/.cpp`, tests
`tests/sg_wall_manager.cpp` for the slots and `tests/sg_wall_manager_builders.cpp` for the private builders). Only the
factory `0x300c70` and the constructor `0x2fdfe0` are hooked; everything else is callers-trapped
(`Hooks.nTSSG_cWallManager_cWallManager=1`) and no row has `original_calls`.
- The levels are a deque of `LevelWalls` (raised state + 6 `WallKindSet`s, one per wall kind); each set holds the
  kind's shape ref, geometry node, wall geometry node, shape, rebuild flags and the piece maps the builders fill.
- Model nodes of objects are released through their virtual base (`ObjectNodeRef`); test fakes need a vbptr at +4.
- ORIGINAL-BUG 0x2ff4d9 / 0x2ff4f8: CanAddWalls lets the half-high kind's answer overwrite the half kind's.
- Two first-version mistakes the test caught: PassWallChanges must pass each level only its own changes, and
  RemoveWall fetches the partition manager for fences too.
- The builders (WL-W2c2): AddWallGeometry `0x2fee00` (its `now` path `0x2ff1c0` folded in), BuildLevel `0x300350`,
  FinishFlush `0x300fc0`, RefreshKind `0x301e10`, RemoveSegmentPieces `0x302250` / Records `0x3022e0` / Lighting
  `0x301b80`, AddSegmentPieces `0x2ff200`, UpdateWallSide `0x2ffbd0`, ApplyCutout `0x302560`, RefreshWallHeights
  `0x303820`, RefreshRoom `0x3034c0`, plus the `WallPiece` setters and the piece helpers (FilePiece, MakePiece(s),
  AddPiece, RemovePiece, ForgetSegment, AddVertexMaterial).
- `ShapeMaterialHandle` lifetimes are observable through the material manager's release (slot 21): FinishFlush binds
  through a temporary (released right after BindMaterial), AddVertexMaterial holds its handle to the function's end.
- The builders use the kinds' nodes, graphs and pieces unchecked (each marked `ORIGINAL-BUG` with its RVA); the test's
  narrowings (header of `tests/sg_wall_manager_builders.cpp`) keep to the states the game makes.
- `mUnidentified68` (gates ResetRooms' refreshes) is still unnamed: nothing in the class sets it.
- cDiffusionManager, cObjectFootprint and cTerrainSnowManager still call the stand-in `ifaces::cIWallManager`;
  switch them to `nTSSG::cIWallManager` (as cWallCutawayManager and cTSSGSystemMessages now do) when their lanes next
  touch them. cWallDiffusionManager (0.3 KB) is untouched.

## cTerrain (WL-T)
WL-Ta (lane 261211p) is done: the real two-face class (`src/sg/cTerrain.h`: `cITerrain` at +0, vtable 0xdb2cc0;
`cIGZMessageTarget2` at +4, 0xdb2d30; 0x114 bytes, every member typed), the factory 0x295800 (hooked; everything else
reached through our vtables, trap `Hooks.nTSSG_cTerrain_Create=1`), constructor, destructors, QueryInterface on both
faces, Init / Shutdown, the height passes, the vertex height setters, ClearTileTriangles, collision, GetVertexNormal,
GetWaterHeight, ShowLayer / ShowOverlay and DoMessage (`tests/sg_terrain.cpp`, Terrain_Lifecycle). The earlier
helpers (tunables, water subsets, IsTriangleDry) already were ours.

### WL-Tb
WL-Tb (lane 261211s) is done: the remaining slots are ours, so the whole class runs from our source with no
`original_calls`. Load 0x295eb0 (slot 5), Unload 0x2980d0 (6), Update 0x295d60 (7), RebuildTriangleMarks 0x296330
(11), AssignLotSubsets 0x296520 (12), RedrawRegion 0x298390 (13), InvalidateRegion 0x2982c0 (14) and
UpdateTileTriangles 0x297cf0 (16), with their helpers: BuildScene, TearDownScene, BuildPaintMaterials,
BuildCanvasMaterials, ApplyRenderGroups, ApplyOverlayGroups, AssignTileBaseSubsets / AssignTileBaseSubset,
UpdateTilePaintSubsets / AssignTilePaintSubsets, GetPaintLayerName, RedrawPaintLayer, BuildPaintTexture and
TileHasCutout. The paint layers' `nTSSG::cTerrainPaintAlphaTextureUpdateStrategy`
(`src/sg/cTerrainPaintAlphaTextureUpdateStrategy.cpp`; constructor 0x2948a0, Update 0x2984b0, deleting destructor
0x294c30, GrowDirty 0x297a30) is ours too. All of them are `in_effect: "callers"` behind `Hooks.nTSSG_cTerrain_Create=1`.

- Tests: `tests/sg_terrain_builders.cpp` (Terrain_Builders, 500 seeds: both factories, random slot sequences, every
  planted field, subset gene and fake call compared); `tests/sg_terrain_paint_strategy.cpp` (Terrain_PaintStrategy);
  Terrain_Lifecycle (`tests/sg_terrain.cpp`) now stands in the WL-Tb bodies on both sides, so it keeps testing WL-Ta
  alone. The narrowings are listed in each test's header: the slots run initialised and loaded; Init runs again only
  while unloaded; Update's cliff and base passes run with both overlay nodes; the scene manager, the catalogue's paints,
  the procedural texture and the world's partitions and curved pools are there; a forwarding object's tracker has a
  first host and no host chain loops. Each of those missing checks is an `// ORIGINAL-BUG:` in `src/sg/cTerrain.cpp`, except AssignLotSubset's partitions (0x297ad0), whose marker is in `src/sg/cTerrainWaterSubsets.cpp`.
- Canvas prefixes: the original reads "ter_canvas_" and "ter_canvas_cutout" from global std::strings its static
  initialisers build (0xffa3e0, static init 0x138950; 0x10d8ddc, static init 0x1388f0; see
  `src/app/StaticInitRZStrings.cpp`). Our source uses the literals. The mapped test image never runs those
  initialisers, so Terrain_Builders seeds both globals.
- The original builds its terrain geometry node with the 3-argument constructor 0x3b97f0 (kind, data, 1);
  `cTerrainGeometryNode::Create(kind, data)` covers the same construction.
- TileHasCutout fetches the tile's object again for each flag test (0x2959b7, 0x2959d0); ours does the same.
- The STL vector resizes the paint containers use (0x2943d0, 0x2945c0, 0x1eaba0, 0x1eaca0) are library code and are
  not reimplemented.
- cFloorManager's local `cITerrainTiles` view is gone: `Tiles()` now casts its terrain (still held as `cIGZUnknown`)
  to `nTSSG::cITerrain` for slots 15 and 16.

## World lot, tile, wall & awning query helpers (lane 261213g)
- **Group `WorldLotQueries`** (`src/world/WorldLotQueries.{h,cpp}`, `src/hook/tables/WorldLotQueries.cpp`,
  `db/status/WorldLotQueries.jsonl`, `tests/world_lot_queries.cpp`): 15 verified EA functions (3,782 B):
  - `0x256950` identified as MSVC STL `std::_Tree::_Find_lower_bound<WallSegment>` (neighbor of `0x256860` in
    `db/library-matches.jsonl`) and excluded from hooking/verification for `stlprobe.py` retirement.
  - `cTSLot` callees: `0x7ddeb0` `ComputeArchitectureValue` (1,118 B), `0x7df930` `HasLotArchitecture` (313 B),
    `0x7e2c80` `ComputeLandValue` (63 B), plus `0x7e1750` `IsDeckFoundationKind1` (15 B) and `0x7e1d30`
    `IsDeckFoundationKind2` (15 B).
  - `cTSRouteManager` / awning callees: `0x7de700` `IsTileCeilingTooLow` (435 B), `0x7df240` `GetTileRouteCost`
    (179 B, typed `cIPatternProduct::RouteCost` slot 10), `0x7df300` `IsTileSupported` (229 B, 6 args),
    `0x7e2340` `AnyQuadrantIsDeckFoundation` (187 B), `0x7f1fa0` `HasRoomDividingWall` (112 B), `0x7f29a0`
    `TileEdgeQuery` (385 B; remaining `original_calls`: open awning edge builders `0x7f2f50`, `0x7f3340`, `0x7f3950`),
    `0x7f2b50` `AwningKindAndTurns` (36 B), and callers-trapped (`Hooks.WorldLot_TileEdgeQuery=1`) inset corner
    builders `0x7f3830` (279 B), `0x7f4120` (194 B), `0x7f4200` (222 B).
- **Switched callers** (zero remaining `original_calls` on `cTSLot`; `cTSRouteManager`'s last, `0x4519b0`, went in lane
  261215v):
  `src/ts/cTSLot.cpp`, `src/ts/cTSNeighborhoodLotValue.cpp`, `src/ts/cTSRouteManager.cpp`,
  `src/ts/cTSRouteManagerBuild.cpp`, `src/sg/cLotImposterManagerSetup.cpp`, `src/sg/cAwningGeometryNode.cpp`,
  `src/sg/cAwningImposter.cpp`, `src/sg/cAwningManager.cpp`.
- **Verification**: 62/62 difftests passing across `tests/world_lot_queries.cpp` and all 9 switched caller test files;
  54/54 targeted mutants killed (`build/m261213g_final.log`: 46 in `WorldLotQueries.cpp` + 8 across switched callers).

## Milestone L: lot geometry acceptance (lane 261213i)
- **Stage 1 (world database), `tests/lot_geometry_acceptance.cpp`:** lot 6's saved package (read only) loaded into
  `cWorldDB` on both sides; answers, fake calls and the whole loaded world through the cIWorldDB face match (`lot 6
  world 40x20 levels 3 floors 1008 hash 84fb2d82`). Our side enters 4 original functions, all fixture reach listed
  with reasons in the frozen, shrink-only `kFixtureReach`: the planted allocator service's Allocate 0x1be4c7
  (shared_vf, never hooked; the gauge's "still original 1 / 13 bytes") and, hooked in game but not in the harness,
  RZMalloc 0x1be3b0, RZFree 0x1be3a1 and the service's Free 0x1be654. `kAllowedOriginal` (code under test) is empty and
  frozen; any reached RVA in neither list, or a listed one no longer reached, fails the test. Fixture facts: records start after a 64-byte name header; base lot flags through `cITSLotInfo` slot 24
  (lot 6: 0x81); pattern names through the catalogue's slot 42 (FindPattern) and the entry's slot 7.
- **Stage 2 (floors), `LotGeometry_FloorScene` in the same file:** one `cFloorGeometryNode` per level and layer (floor,
  ceiling) over the world each side loaded, filled through its faces, rebuilt and drawn. Subsets, vertices, indices,
  interior height-grid points (skipping the last row/column cell centres), elements, bounds, collision mesh and the
  device and array calls match (6 nodes, 48 subsets, 6,048 vertices, 2,016 collision triangles, 48 draws; `mIndexBase`
  and `mLevel` are preset identically on both sides). Path 164 functions (30,217 bytes); ours enters the same 4 fixture
  functions as in stage 1. The fill is the test's, not `cFloorManager`'s, and the graphic system, device and light maps
  are stand-ins.
- **Standalone floors vs. the original node under stand-in fill:** both programs give `triangles 1008 hash e63149b0` for
  lot 6, the exe in the middle of its surface line (`lot geometry floors: nodes 4 subsets 65 vertices 12336 drawn 4112
  hash e7c4194d; triangles 1008 hash e63149b0; box ...`, `PrintScene`). So the exe's `cFloorManager` triangles equal the
  original node's under the test's `FillFromWorld`. Stage 3 compares the original `cFloorManager` itself.
- **Stage 3 (the real managers), `LotGeometry_Managers`, `_ManagersComplex` and `_ManagersPixels` in
  `tests/lot_geometry_managers_acceptance.cpp` (lanes 261215m, 261215o and 261215s):** lots 6, 16 and 19; see "The managers
  against the original" below.
- **Not compared with the original:** the other 20 lots, and the layers both sides share (below).
- **`standalone/lot_geometry.cpp`** (`lot_geometry`, EXCLUDE_FROM_ALL): `tools/noimage_gates.py` discovers it like every
  ts2core_noimage program and holds it to 0 image references. Its world summary line and the test share one walk and
  hash, `standalone/lot_geometry_summary.h`.

### The managers against the original (lanes 261215m, 261215o, 261215s)
`tests/lot_geometry_managers_acceptance.cpp` runs `lot_geometry.cpp`'s own start-up over a saved lot of G001 twice: with
the original's scene graph, `cTSSGSystem`, `cWorldDB`, managers, geometry nodes, strings, outside support, animation
event handler and speculative loader, then with ours. Each side loads the lot, draws six views and shuts down.
- **The tests:** `LotGeometry_Managers` is lot 6 and `LotGeometry_ManagersComplex` lots 16 and 19, over a recording
  device. `LotGeometry_ManagersPixels` is all three over the machine's own Direct3D.
- **The lots:**
  - 6: a house on flat ground;
  - 16: sloped ground, a curved pool with an island, a deck foundation and a greenhouse whose only roof is merged glass;
  - 19: a conservatory (three merged glass roofs and four ordinary roof nodes), a curved pool and stage walls.
- **Compared, all equal:**
  - the logged calls with their arguments, 36,808 a side for lot 6, 89,810 for lot 16 and 88,462 for lot 19 (D3D9
    device, buffers, textures, effects, class requests and refusals, stand-in services), in order except for releases and the
    shutdown (below). What was written to a buffer or texture is compared by an FNV-1a hash taken at its unlock
    (`tests/d3d9_world_fx.h`); the bytes are not logged;
  - the world summary;
  - for each view, where every scene node stands, and the fence segments' bounds;
  - for each view and surface, the node, subset, vertex and drawn-index counts, a hash of the drawn elements, a hash of
    the triangles (position, normal, first uv set) and the bounding box. "Other" (the lot's water, floor edges, rugs)
    has no triangle hash.
- **The pictures:** 18 back buffers of 512x512 (three lots, six views), 0 pixels different. The window is never shown.
  The test also hashes each picture (FNV-1a) and fails if any two of a lot's first four views (walls up, cutaway from
  two sides, walls down) are alike, which would mean the buttons or the camera did nothing.
  This is the original's managers against ours over our own graphics layer and stand-ins, not a frame of the game. The
  device's calls are not logged in this test, and its reach is not checked, because D3DX takes other paths for a real
  device. Without a Direct3D device it says so and compares nothing.
- **Walls up** (the mesh hash is the triangle hash):

  | Lot | Nodes, shapes, geometry nodes | Placement |
  |---|---|---|
  | 6 | 174, 108, 71 | 29d48ba3 |
  | 16 | 327, 130, 81 | 6bf0c1c1 |
  | 19 | 449, 133, 85 | 9a815f33 |

  | Lot | Surface | Nodes | Subsets | Vertices | Drawn triangles | Draw hash | Triangles | Mesh hash |
  |---|---|---|---|---|---|---|---|---|
  | 6 | terrain | 2 | 34 | 2,659 | 4,352 | 143e132d | 4,352 | 6bdef500 |
  | 6 | floors | 4 | 65 | 12,336 | 4,112 | e7c4194d | 1,008 | e63149b0 |
  | 6 | walls | 24 | 19 | 1,754 | 1,152 | 6997d90f | 1,152 | f11d8550 |
  | 6 | fences | 16 | 58 | 32,326 | 25,010 | f7a8e0da | 25,010 | cbc822b6 |
  | 6 | roofs | 4 | 16 | 2,272 | 1,136 | 2136bf84 | 1,136 | c9bbe3b0 |
  | 6 | other | 21 | 25 | 1,946 | 952 | 19b5d613 | | |
  | 16 | terrain | 2 | 221 | 14,480 | 23,300 | 88be2c95 | 23,300 | dd56a92a |
  | 16 | floors | 5 | 259 | 57,084 | 19,028 | c906cd43 | 4,240 | 77d5ecd0 |
  | 16 | walls | 30 | 23 | 4,850 | 3,224 | 2422d0da | 3,224 | a530e368 |
  | 16 | fences | 17 | 320 | 367,066 | 129,430 | fe15b30e | 129,430 | b1ee174c |
  | 16 | roof glass | 1 | 2 | 24,688 | 9,036 | 19e6fd14 | 9,036 | 1eab458c |
  | 16 | pools | 1 | 5 | 1,756 | 3,170 | 64d368bb | 2,304 | 26157500 |
  | 16 | curved pools | 1 | 16 | 1,408 | 784 | 3c9bf177 | 784 | 7efe0b55 |
  | 16 | other | 24 | 38 | 7,325 | 3,608 | 2a52cb50 | | |
  | 19 | terrain | 2 | 76 | 5,357 | 8,492 | 0254591d | 8,492 | 47e4d15c |
  | 19 | floors | 5 | 166 | 35,244 | 11,748 | ee11f2f4 | 3,394 | 3325b38a |
  | 19 | walls | 30 | 51 | 4,522 | 2,992 | 15323951 | 2,992 | 71ecccc0 |
  | 19 | fences | 18 | 397 | 192,232 | 41,308 | 9e3989fa | 41,308 | 1117f995 |
  | 19 | roofs | 4 | 16 | 1,968 | 912 | 8bc13af8 | 912 | 3bb1e500 |
  | 19 | roof glass | 3 | 6 | 146,688 | 53,268 | e3ae1755 | 53,268 | 14d012c5 |
  | 19 | pools | 1 | 5 | 657 | 1,146 | 95fa79ce | 832 | 0f686a40 |
  | 19 | curved pools | 1 | 4 | 352 | 196 | 8880af93 | 196 | 687a4b9a |
  | 19 | other | 21 | 11 | 456 | 228 | bc5165fc | | |

- **Walls per view** (draw hash / mesh hash; the other surfaces don't change, and the roofs view is as walls up):

  | Lot | Cutaway, yaw 45 | Cutaway, yaw 225 | Walls down | Around a point |
  |---|---|---|---|---|
  | 6 | 608b36f7 / 6434b522 | c86d1879 / ae8888b4 | 7e013561 / 4d78514d | 7f6bd9a9 / 82b12256 (23,12) |
  | 16 | bf342934 / f83744c0 | 2a745bba / 47f55bcb | 56fe564e / 946c14a2 | b8e29e54 / e42dad76 (30,20) |
  | 19 | 1da70507 / 6e7fda22 | 5019e907 / 3bc92207 | b89e17ef / 43f8e750 | 2e491341 / 3c23ce3a (10,10) |

- **`lot_geometry.exe` prints the same lines** (`standalone/lot_geometry_summary.h` is shared): checked with walls up for
  the three lots, and for lot 6 also in cutaway from both sides, walls down and roofs. **Not for the point view:** its
  cuts depend on the views before it, and the program goes there straight away (`--level 1 --yaw 45 --walls cutaway
  --cutaway-point 23,12`: 608b36f7 / 4ecf44fa). With the point view as the test's only view, the original gives those
  numbers too.
- **Reach:**

  | Lot | The original side's path | Our side enters of the image |
  |---|---|---|
  | 6 | 4,705 functions, 987,117 bytes | 46 |
  | 16 | 5,003 functions, 1,065,251 bytes | 49 |
  | 19 | 4,932 functions, 1,050,716 bytes | 49 |

  The 46 are all in `kFixtureReach`: 4 of the memory layer, 10 commands and 19 expression built-ins of the shared
  parsers, and 13 small bodies D3DX and its C runtime call. 25 of them are hooked in game, but the test installs no
  hooks; the other 21 (220 bytes, none over 35) have no hook in game either, nor have the larger lots' 3
  (`kLargeLotReach`, 21 bytes, D3DX's). None is a manager or geometry function, and `kAllowedOriginal` (code under test)
  is empty.
- **The same code on both sides, so not compared here:**
  - *our classes:* the graphics and buffer classes over the device, the persist layer and package reader, lot info,
    triangle sets, the script parsers' classes, and the event, message and settings services;
  - *`lot_geometry`'s stand-ins, which the original's managers get too.* By class: only `LotImposterDisplay`
    (`cLotImposterDisplay` 0x8c360cf7 still calls the original's box test 0x19d340 from its Update, and reads the
    image's strings and floats). As services or globals' objects: the catalogue, `AppCommon`,
    `LotGlobals` with its `ConfigurationChangeManager`, `GameStateController`, `Neighborhood`, `ObjectTable` and
    `Simulator`, `CommonSystem` with `CameraControllers` and `EffectsManager`, `MainToolbar`, `PaintingService`,
    `CheatSystem` and the font system;
  - *the image's code, on our side too:* D3DX, the memory layer under the test's allocators, and the parsers' command
    and expression built-ins.

  The light maps are not shared: each side runs its own `cLightMapManager`.
- **Narrowed, with the reason in the test:**
  - an unbroken run of `Release` calls, and everything after the shutdown begins, is compared object by object; the
    order across objects is lost (pointer-ordered containers). Log entries that are no interface call count as one
    object's;
  - nodes, shape references, shaders and textures get rising addresses on both sides: containers ordered by address
    decide the order of draws, of a merged roof's pieces and of the walk over the textures;
  - the speculative loader's thread runs on the test's own thread, when the shutdown waits for it: the census and the
    image's thread-local data serve one thread. In `lot_geometry.exe` it is a real thread, which the persist system's
    `PreAppShutdown` ends on every return from `main`;
  - clocks are scripted, and some start-up slots are skipped.
- **Room for about 13 lots a process.** Each lot leaves some 100 MB in the game's heaps, and results went wrong once
  the process had about 2 GB (seen, cause not traced). `-Repeat 2` passes; check stability with separate processes
  rather than a higher count.
- **Mutants: 30, of which 29 killed** (`--force-filter`; the static check can't follow class factories and virtual
  calls from the test to the managers).
  - Lot 6 kills 15. Lots 16 and 19 kill those too, and 14 more: the curved pool 5, merged glass 4, the pool 2, a stage
    wall built as a plain wall, the cutaway's room only behind the wall, and the fences' deck foundation offset.
  - Two of the curved pool's change no pixel, so only the recording test kills them: the light map's straights swapped
    and the corner path turned back.
  - **One survives on all three lots:** `kFullWallRise` 1.025 to 1.0 (`src/sg/cWallGeometryNode.cpp`). These tests don't
    cover that line. Probably no visible wall there takes its top from wall kind 0; that was not traced.
  - **Lane 261215s's classes:** 11 more, all killed, 6 of them by these tests. The font renderer's three are killed by its
    own tests (`BufferFont*`). So are a string pool entry with the wrong text and `cWorldOutsideSupport`'s open-quadrant
    test inverted (`TSStringPool_*`, `WorldOutsideSupport_Run`): these lots create both classes but use neither answer,
    so the tests here don't notice.

### The standalone run (lane 261215c)
- **Result:** from a directory holding only the exe, `lot_geometry <game>\EP9 <G001> 6 out.bmp` exits 0 and prints
  `lot 6 world 40x20 levels 3 floors 1008 hash 84fb2d82` (the test's line) and `lot geometry scene: nodes 174 depth 4
  shapes 108 geometry nodes 71`. The 512x512 24-bit BMP shows the grass, road, pavement, house (walls, roofs, railings)
  and garden fence. Objects, people, the neighbourhood's terrain around the lot, and effects are not loaded.
- **Views (lane 261215k):** `--yaw`, `--pitch`, `--angles` and `--diag` (45, 135, 225 and 315, one file each) turn
  the camera. `--walls up|cutaway|down|roof` and `--level <n>` press the toolbar buttons, and `--cutaway-point <x>,<y>`
  opens one room through `cWallCutawayManager`. A house on a foundation has its ground floor on level 1. With none of
  these the whole lot is drawn from the front, as before.
- **No reference picture from the game.** `LotGeometry_ManagersPixels` compares our frames with the original managers'
  over the same stand-ins (above); nothing compares them with a running game's.
- **Magenta means a material script failed to parse** (the error shader draws 1,0,1). Lot 39's patches were the gate's
  ground shadow: its script calls `tsIsLightMaterial`, which only the common system registers
  (`RegisterExpressionFunctions` 0xcbb420). The program now registers it too.
- **Lights:** the lighting manager's outdoor and room lights are the whole rig. The overexposed wood came from two
  stand-in lights the program used to add on top of them.
- **Bounce light is approximate.** The light maps take each floor's and wall's colour from `cTSUIPaintingService`'s
  thumbnails (`GetLotColor`); the stand-in answers 0.5 grey, the original's answer for a name without one.
- **Hidden window:** the canvas creates its window visible (style 0x90000000) and shows it again in Init, so
  `lot_geometry` and `render_object` replace both imports before they create it; a watch on each process's window events
  saw windows created and none shown.
- **Stand-ins:** services that are missing or still call the original are named, with the reason, at the head of
  `lot_geometry_standins.h`, `lot_geometry_surroundings.h` and `lot_geometry_catalog.h` (the catalogue reads the game's
  own catalogue scripts at run time). An unexpected call stops the program and names its slot.
- **All 23 G001 lots render (lanes 261215m, 261215o and 261215s):** `--yaw 45`, 23/23 exit 0 with 0 magenta pixels.
  Between builds a few pixels can change where the draw order is an address tie-break: 261215o saw 3 pixels on lot 19,
  25 on lot 32 and 2 on lot 57 (see "One picture per lot and view" below). Every lot asks for the same four classes the
  program doesn't register and goes on without them: 0xaba91de9, 0xcc3113e4, 0xac870753 and 0xac870757. The per-lot
  table is in `notes/feedback/261215m.md`.
- **`FindFont` answers null for "Lucida Console"**, looking only at the family name, not the group, size or style. The
  game's (0x91025c, `src/gz/cGZFontSys.size.cpp:355`) scores its loaded fonts and falls back on the nearest, so it is
  null only with no font loaded; here the name's text is lost. Its only caller on these lots (16, 19, 23, 41, 53) is
  `DrawMissingTextureName`, which writes a missing texture's name into the replacement texture. Two textures are
  missing, `POOLREFLECTION` and `POOLRENDERTARGET`; only code that is off in the default configuration registers them.
  Text signs (`cTextureTextUpdateStrategy`) never ask. Any other font call still stops the program.
- **One picture per lot and view, through the program's own heap.** Lot 6 used to come out in two versions, 683 pixels
  apart where two coplanar roofs overlap. This is consistent with the original's own InsertDrawItem 0xaa1290 and sort
  0xa9cf70 (both break equal keys by the material's, then the geometry's address, as `DrawItemOrder` in
  `src/sg/cDisplayList.h` does, while the process heap hands out small blocks in a random order; no reference image has
  been compared). `lot_geometry` takes `new` from a private heap without that randomness, so repeated runs of the same
  exe produce the same picture (70/70 runs alike on each of lots 6, 16, 19 and 32, on a loaded machine).
  - *Another build can differ*, because any extra allocation moves the later addresses: up to 97 scattered pixels on
    lot 32 and 19 on lot 19 from 1 to 1,000 unused blocks at the start (lane 261215s). Compare pictures of one build.
  - *The speculative loader's thread* frees its start block at a moment that varies. While the main thread could take
    that block again, the picture of one build varied in 2 of 299 runs, so the heap leaves it unused.
- **ASan:** a separate build directory with `/fsanitize=address /D_DISABLE_VECTOR_ANNOTATION
  /D_DISABLE_STRING_ANNOTATION`, run with `ASAN_OPTIONS=halt_on_error=1:new_delete_type_mismatch=0`, has no finding on
  any of the 23 G001 lots (lane 261215s's final source, `--yaw 45`, with the loader's real thread). That build leaves
  out the private heap described above, whose blocks ASan can't check, and uses the library's `new`. Both departures
  from the defaults hide something:
  - *Container annotations off* (found by lane 261215c, not repeated since). With them on, the run stops at an `unknown-crash` read in
    `cGZDBSegmentPackedFile::ReadCompressionDirectory`. The only change that clears it is turning the annotations off, so
    we read it as a false positive: the STL marks a vector's unused tail, and the game's own heap reuses the memory with
    the marks left on. Container overflows are therefore not checked.
  - *`new_delete_type_mismatch=0`.* `cWallPiece::Release` frees every piece as the 60-byte (0x3c) base: the sides and
    tops are 92 bytes (0x5c) and the vertex pieces 72 (0x48) (`ORIGINAL-BUG: 0x33ea70`, harmless).
  - ASan sees the game heap's pages, not its blocks, so an overflow from one block into the next is not caught.
- **Catalogue facts:** deck foundation kinds are deck 1, foundation 2, pool 3, stage 4. The script command `stageWall`
  (0xc1a004) gives a wall kind 5 and graph role 5; `invisibleLightBlocking` (0xc19f7c) gives kind 4. Wall 301 is the stage
  wall and is filed only in partition graph 10: read as an ordinary wall it crashes `BuildFrame` (lots 19 and 41). So
  `worldcatalog::IsFenceId` and `kFenceWallId` are really about the stage wall.

## Placement findings: SnapErrorReport and SnapState (lane 261213zn)
- **Types** (`src/world/SnapState.{h,cpp}`, group WorldSnapState): `ObjectPlacement::SnapErrorReport` (0x18: code,
  position, counted cTSObject, kind) and `SnapState` (0x20: a set of reports by ReportLess and three maps from code
  (descending), position (PositionLess: z, x under NearlyEqual, then exact y) and object (id from slot 47, compared as
  int16) to the last report). Kind 1 reads as code 5 and kind 2 as code 9 when ordering (EffectiveCode 0x7f0c70);
  FindPosition 0x7f0b60 matches the raw code. The game's STL is MSVC's own, so `std::set`/`std::map` with the
  service allocator reproduce the trees node for node (tests compare shapes and colours).
- **Verified:** the six report constructors, operator=, EffectiveCode, the three comparators, Add, Reset, FindPosition
  and the 0x28/0x2c/0x34 node allocators (17 functions, 2,737 B). STL bodies (0x7efa10, 0x7efa90, 0x7efb30, 0x7efbb0,
  0x7efc30, 0x7edf60, 0x7e73f0, 0x5e20, ~_Tree 0x7f03f0/0x7f0440/0x7f0490) stay library. The ctor/dtor 0x7f02f0 /
  0x7f04e0 and simantics' layout views (SnapErrorReport/SnapStateReports in src/simantics/SnapReport.h, the local views
  in LocomotableSegments.cpp, PrimT71.cpp, PrimX2E.cpp) are still to fold into these types.
- **Part 2 (lane 261214h):** see the next section.

## Placement wall checks: ObjectPlacementValidate (lane 261214h)
- **Verified** (`src/world/ObjectPlacementValidate.{h,cpp}`, `tests/world_object_placement_validate.cpp`, 8
  functions, 3,964 B): IsHalfTileFromEdge 0x7e2b00, ReportWallHungObject 0x7e5ce0, ObjectClearOfRoofs 0x7e69e0,
  FootprintCrossesWall 0x7e6fa0, FootprintTouchesWallVertex 0x7e6ba0, PartOffsetFromLead 0x7e72b0, ValidateWallMounts
  0x7ee7a0 and ValidateWalls 0x7eeb20. One shared fixture (`Config` drives every fake: object, selector/definition,
  roofs, partitions, both wall graphs, vertex rings, catalog answers per wall id) and an event log compared call for
  call; the catalog leaves 0x7ef6c0/0x7ef920/0x7ef760/0x7ef470/0x7ef430/0x7ef8e0, the ground height 0x7dddc0 and
  SnapState Add/Reset/FindPosition are stand-ins on both sides.
- **Facts:** ValidateWallMounts walks six tile-edge quadrants (0x01/0x02/0x04/0x08 straight, 0x10/0x40 diagonal); the
  placement flag of each quadrant asks for a wall, and the flag beside it (0x100..0x800, then 0x20/0x80) means "keep
  clear" on straight edges and "may touch" on diagonals. Flag 0x1000 hangs the object on fences (wall kinds 1/3) taller
  than 0.35. Error codes: 1 wall-hung object, 7 no wall, 8 wall in the way, 0x2f roof, 0x3b wall on a diagonal, 0x89 no
  fence. ValidateWalls collapses the state to the 0x3b report when one is present. Attribute 0x2a bits 10 and 13 make
  FootprintCrossesWall pass. Partition graph 5 holds walls, graph 6 the wall vertices.
- **Left (Part 3):** the rest of Group C (0x7e9050, 0x7de550, 0x7de8c0, 0x7e0400, 0x7e11c0, 0x7e1330, 0x7e1da0,
  0x7e8ef0, 0x7e8f50), then 0x7ebff0, 0x7ebde0, ValidateSingle 0x7e8d10 and ValidateMultiTile 0x7e84b0
  (`notes/feedback/261214h.md`). Part 3 done: see the next section.

## Placement tile and ceiling checks: ObjectPlacementChecks (lane 261214n)
- **Verified** (`src/world/ObjectPlacementChecks.{h,cpp}`, second fixture section of
  `tests/world_object_placement_validate.cpp`, 9 functions, 3,136 B, no `original_calls`):
  - IsCeilingAboveWallHeight 0x7de550, IsWholeTileCeilingTooLow 0x7de8c0 and IsWholeTileDeckFoundation 0x7e0400
  - IsBesideRaisedTile 0x7e11c0 and AllCornersAboveGround 0x7e1330
  - IsDeckFoundationInsideCurvedPool 0x7e1da0. `cWorldOutsideSupport::ScatterBasementPoints` now calls ours.
  - IsCeilingTooHighAt 0x7e8ef0, IsCeilingTooLowAt 0x7e8f50 and FootprintTouchesAwning 0x7e9050
- **Facts:**
  - Every check takes the cached world DB unchecked.
  - IsCeilingAboveWallHeight compares the corner heights of the floor above against the wall height (slot 95) plus
    0.001.
  - IsDeckFoundationInsideCurvedPool allows a reach of 1.85 from the curve's centre. The centre is the pool tile corner
    that the pool's direction turns to (curved-pool face slots 14 FindPoolAt and 10 GetPool).
  - IsCeilingTooLowAt asks the object definition table (TS globals slot 24) slots 43, 49, 51 and 50, in that order.
  - FootprintTouchesAwning scans the footprint's extent plus one tile on each side. It skips tiles whose awning
    (slot 59) is 0xffffffff, and it tests edge points to within 0.02 of the extent and of a footprint rectangle.
  - `RectBuffer`, the owner of BuildFootprint's rectangles, moved into `src/ts/cTSObjectFootprint.h` so that both
    files share it.
- **Narrowing** (per `docs/verification.md`): world tiles are compared by x, y and level only. The original passes
  an uninitialised segment byte that no query reads. 0x7e1da0 is tested at level -1 with in-lot points, as its one
  caller passes.
- **Left (Part 4):** 0x7ebff0 (it needs the ui-game leaf 0x67c160 first), 0x7ebde0, ValidateSingle 0x7e8d10,
  ValidateMultiTile 0x7e84b0 and the `ObjectPlacement.cpp:26,33` switch (`notes/feedback/261214n.md`). Part 4 done:
  see the next section.

## Placement site and neighbour rules: ObjectPlacementRules (lane 261214s)
- **Verified** (`src/world/ObjectPlacementRules.{h,cpp}`, `src/world/SnapState.cpp`,
  `tests/world_object_placement_rules.cpp`, 9 functions, 8,820 B):
  - IsPlacementType76 0x67c160 (attribute 0x3b is 0x76) and IsKind9DefinitionType93 0x7e7180
  - the report constructor 0x7f0220: about an object (may be null), at `cTSObject::GetPlacedPosition` (slot 40)
  - ObjectConflictCode 0x7eb8a0: whether two objects may share a spot (stacking attribute 0x3f, surface 0x52, the
    definition key, standing height and data id, then FootprintsOverlap 0x7e78a0 and slot 191 IsKind8Or9B)
  - CollectTileEdgeSegments 0x7e5e20: the footprint tiles (slots 161/169) turned, moved and made canonical, into a
    `std::set<WallSegment, WallSegmentLess>`. Its `insert` replaces the inlined lower-bound 0x256950 (our STL's layout
    matches the game's).
  - FootprintsOverlapWithin 0x7e6630 and FootprintTouchesCircle 0x7e5fd0 (formerly named FootprintOverlap):
    layers 0 then 2 of CollectFootprintRects 0x7e95b0, extent first, open-interval margins.
  - ReportSharedSegmentEnds 0x7e73f0: a segment end seen twice is reported when an object stands at the vertex (0xc for
    a segment's start, 0x86 for its end) or it is a post of catalog kind 2 (0x86).
  - ValidateGroundAndSite 0x7ebff0: world, footprint tiles, level range, support, raised ground, decks and pools,
    level, floors/ground/roads, rooms (attribute 0x1e), posts, roofs, ceilings, awnings, kind-4 decks, snow and raised
    tiles; site flags in attribute 0x2a, surface flags in 0x52. With no state it returns false at the first failure.
- **original_calls:** CollectFootprintRects 0x7e95b0 and FootprintsOverlap 0x7e78a0.
- **Facts:** the too-high ceiling report is one level up; the reports about the object carry kind 2.
- **Narrowing:** quarter-tile positions, levels -1..3; tiles handed to stood-in queries compared by x, y, level (and a
  quadrant's quadrant byte).
- **Left (Part 5):** 0x7eced0, 0x7edf60, 0x7ebde0, ValidateSingle 0x7e8d10 and ValidateMultiTile 0x7e84b0
  (`notes/feedback/261214s.md`). Part 5 done: see the next section.

## Placement neighbours and validators: Part 5 (lane 261214za)
- **Verified** (`tests/world_object_placement_final.cpp`, 7 functions, 10,501 B, no `original_calls`):
  - CollectFootprintRects 0x7e95b0 and FootprintsOverlap 0x7e78a0 (`src/world/ObjectPlacementFootprints.cpp`)
  - ValidateAgainstNeighbour 0x7eced0 and ValidateNeighbours 0x7edf60 (`src/world/ObjectPlacementNeighbours.cpp`)
  - ValidateSteps 0x7ebde0, ValidateSingle 0x7e8d10 and ValidateMultiTile 0x7e84b0 (`src/world/ObjectPlacement.cpp`)
  - The rectangle types they share are in `src/world/ObjectPlacementRects.h`.
  - The Part 4 rules, and Validate 0x7e8c60 (WorldHeights), now call ours.
  - `ObjectPlacement::Validate`/`ValidatePosition` take a `SnapState *`. The two callers (LocomotableSegments, cTSRoutePlan) were retyped.
- **Facts:**
  - CollectFootprintRects snaps each rectangle inwards to the 1/8 grid with a margin of 0.01. A snapped interval narrower than 1/16 is widened to 0.105 at its low edge.
  - FootprintsOverlap compares footprint tiles (slots 161/169) when attribute 0x62 bit 0 is set or the placement type is 0x76. Otherwise it compares placement corners (slots 159/164).
  - Slots 164 and 169 return their out pointer, and the caller reads through it.
  - ValidateAgainstNeighbour handles these cases:
    - Two people are too close within 0.283.
    - A person's circle has radius 0.3.
    - A pet's head reaches 0.5 (body 2) or 0.25 (bodies 4/8) along its facing notch.
    - Attribute 0x28 bit 14 lets people overlap.
    - Event 5 asks either object whether they may overlap.
  - ValidateAgainstNeighbour reports error 0xc about the other object. It asks slot 144 of the other even when the subject is already special.
  - ValidateMultiTile asks each part for its object (slot 11) at every use.
- **Narrowing:** positions are quarter-tile values, levels -1..3, and facings mostly 0..7. Tiles handed to stood-in queries are compared by x, y and level. QueryInterface answers are 0 or 1.
- **lot_geometry:** 0 image references (trap not linked).
  - The original's ValidateAgainstNeighbour calls `GetCachedSingletonC` (0x7eced0.c:185) and discards the answer. Ours omits that dead call.
  - The unnamed slot gates (100, 107, 144, 145) are wrapped in `ObjectPlacementNeighbours.cpp` with their contracts.
  - Follow-ups: `notes/feedback/261214za.md`.

## World helper module: the rest of the tile and wall bands (lane 261214zj)
- **Verified:** 32 functions, 9,182 B. The EA code of `band:world-utils-tiles` (26 functions, 8,259 B) and
  `band:world-utils-walls` (5 functions, 802 B) that was still open, plus the report constructor 0x7f0070 (121 B).
  - `src/world/WorldObjectQueries`: the objects on a tile. First / last (0x7deff0, 0x7e2790), after / before (0x7e33d0,
    0x7e3e50), five tile tests (0x7dee60, 0x7dfad0, 0x7dfc60, 0x7dfdf0, 0x7dff80) and CollectFootprintSegments 0x7de9f0.
  - `src/world/WorldLotQueries`: rooms (0x7dd770, 0x7ddcf0, 0x7decd0), GetTileFloorScore 0x7df140, deck foundation kinds
    1, 2 and 4 of a quadrant (0x7df630, 0x7df740, 0x7df850), MinGradeOrDefault 0x7e0f70, RandomDeckPoint 0x7e3f70.
  - `src/world/WorldStructureQueries`: IsDeckTileClear 0x7de320, FirstWallSideObject 0x7defe0, support of a position,
    segment and kind (0x7e0800, 0x7e09d0, 0x7e17a0), AnyTileAtCornerHasDeckFoundation 0x7e2530.
  - `src/world/WorldTileMath`: HeightAtPosition 0x7e0fd0, Cross2D 0x7f1ec0, SegmentCrossesPath 0x7f2510.
  - `src/world/WorldWallEdits`: RemovePostAt 0x7f2070, RemoveBareSegment 0x7f2140, RemoveFence 0x7f21a0.
- **No status row:** 0x7f26a0, 0x3cba60, 0x256950 and 0x350e40 are STL (ours use the standard containers); 0x7f1a30 (3 B) is
  inline; the 5-byte thunk 0x7ddc40 keeps one open caller, 0x6804dd.
- **Facts:**
  - Two GetWorldDB functions keep separate caches: 0x212e61 in 0x10cc45c (this module) and 0x20e0b2 in 0x10cc298 (Set To
    Next 0x5a12c0). A fixture has to plant the one its function reads.
  - `cITSCatalogProduct` slots 21 and 22 are ScoreScale and ScoreBase, read by 0x7df140.
  - Most of these functions use the world DB without a null check (`ORIGINAL-BUG` in the sources).
- **Narrowing:** slots 66 / 67's footprint flag is compared by its low byte; Cross2D does not compare which of two NaN
  operands survives.

## Walls put up and taken down (lane 261224w)
`src/world/WallPlacement*.h` (`wallplacement`): what it does is in `ui-game/campaign-map.md`, under the object tool. Facts
about the world it showed:
- Slot 73 (`IsInterior`) decides how near the lot's edge things may stand: a wall needs it on both of its sides, a fence arch
  on one. Slot 56, named `IsAboveGround`, is true where the terrain's water stands above the ground.
- A wall part's `RequiresFlatBottom` has the ground under it levelled, `RequiresFlatTop` the corners a wall's height above too.
- Part `0x12d` is every fence the partition manager keeps on its own. UNKNOWN: which part `0x12c` is; it may stand wherever
  nothing is in the way.
- A diagonal line has its walls listed three times by `OutlineDiamond` (`0x79cb7e`), the extra ones turned the wrong way when
  it goes to smaller y (`ORIGINAL-BUG`, `0x79cc83`).

## Flights of modular stairs (lane 261224zj)
`src/world/StairsPlacement.h` (`stairsplacement`; rows in `StairsPlacement`): `PlaceFlight` (`0x795875`) puts a flight up from a top
tile towards an end, through the undo records for stairs and heights. Without records it only asks. In its order:
- **Direction:** the angle from the top tile's middle to the end, to a quarter turn. The top tile's quadrant has to be on that side.
  Facings are 0 to +y, 2 to -x, 4 to -y, 6 to +x.
- **Steps:** four to a tile, each lower by world slot 94 (`GetLevelHeight`, 0.1875: a sixteenth of a storey). The first is at the edge
  of the top tile; `wholeTiles` rounds the count up to whole tiles.
- **Ground:** the top tile is made level (`LevelTile`, `0x795539`: to the higher front corner, else the lower), ground that sticks out of
  the flight by more than half a step goes to the slope, the tile after the last step to its height.
- **Pieces:** a landing at both ends, the first step on the top's level, the others on the end's, and a placeholder in the middle of each
  tile on every level the flight passes. The product has a GUID for each piece; without one for the bottom step it is a plain step.
- **Refusals** have the fault codes `0x6d` to `0x79` (not `0x76`), with a place for each. A wall (not a fence) across the flight
  is one, looked for a step beyond both ends (`IsWallInTheWay`, `0x79765f`).
- A deck of kind 4 is 0.75 above its floor's height: added at the top, taken off at the bottom.
- UNKNOWN: who levels a tile with purpose 2 (`LowerBack`); `0x796a7c` uses 0, 1 and 3.
- `0x795066` (`std::vector<Pt8>::_Resize`, 8-byte float pairs) and `0x5a9720` (`std::vector::_Tidy`, 16-byte elements) are library code,
  byte for byte: not ours to replace.

## Roof-module triangles and wall locators (lane 261215h)
- **Verified:** 80 functions, 9,221 B, no `original_calls`, plus the two moved here from `src/misc/ClassesRound4`
  (0x7a2c06, 0x7a2cb8). Hooks `src/hook/tables/RoofModuleTriangles.cpp`.
  - `src/world/RoofModuleTriangles`: the 25 triangle classes (vtables 0xdfe830..0xdfec34), their hip-line helpers
    (0x7a7b92, 0x7a7c44, 0x7a7ca1, 0x7a7cf5) and Emit 0x7a2bd5 (`tests/world_roof_module_triangles.cpp`).
  - `src/world/WallLocators`: `cAppendWallLocator` 0xdfe818, `cAppendValidWallLocator` 0xdfe824, tRoofReachesWall
    0x7a2ab5, FindReachedArea 0x7a0baa and tArea::Contains 0x19d2b0 (`tests/world_wall_locators.cpp`).
- **Facts:**
  - The classes are at global scope in the original. Ours are in `nTSRoofModule`, apart from the scene graph's
    `nTSSG` triangles (`src/sg/RoofTriangles.h`), which share their names and three bodies (0x413360, 0x413540,
    0x4136a0; hooked there only).
  - A cell is split along (0,0)-(1,1) when row + column is even, along (1,0)-(0,1) when it is odd. The builders
    (0x7a5968, 0x7a5d29, 0x7a6422) make each triangle on the stack, call ChooseTile and Emit, and drop it.
  - The texture index names a tile corner in the atlas: 0x3c on even cells and 0x50 on odd ones until ChooseTile finds a
    ridge or a hip. The normal's direction picks one of the four AddTileFacing slots.
  - A mansard's hips stop after six steps. The last corner is always held to the full six (`ORIGINAL-BUG`, 0x7a7cf5).
  - cAppendWallLocator takes partitions whose wall is the roof's own kind. cAppendValidWallLocator takes segments with
    an end in one of its areas where the roof's surface meets the ceiling.
- **Narrowing:** levels stay below 2^24 (the locators carry them through a float); the triangles' flags are bools, the
  owner is there, the cell lies inside the grid where heights are read, and NaN payloads of a face normal are unified.
- **No status row:**
  - The base constructors 0x7a21d0, 0x7a2273, 0x7a2329, 0x7a23e1 and 0x7a2490 (757 B) are ours and tested, but their
    classes are abstract, so they can't be hooked; they need trap-table entries (`notes/feedback/261215h.md`).
  - 0x220c69 and 0x7a9f5a are `std::bitset`; 0x7a2059, 0x69b7d1 and 0x232e30 are other STL code.
- **Left:** the rest of the module; the builders are in the next section.

## Roof previews and the auto roof tool (lane 261226r)
Group `RoofGeometryHelpers`, `src/world/RoofGeometryHelpers.{h,size.cpp,cpp}` (`roofgeometry`), 36 rows, no `original_calls`: what
`cTSUserToolRoof` and `cTSUserToolAutoRoof` (still the original's) build on. The roof walls, the removal and the preview heights are in
`ui-game/main-toolbar-and-tools.md` ("The roof tool's helpers").
- **A preview** is a grid of vertices half a tile apart (`AddStraightVertices` `0x7a2ee1`, `AddDiagonalVertices` `0x7a2d6a`), its heights
  times the pitch, then two triangles for each cell (`AddGableFaces` `0x7a5968` and four more, on `RoofModuleTriangles.h`). A slope has one
  normal; a first normal other than 0 means the underside, with its faces turned round. A pagoda's tiles are laid by the normals of the
  plain shape. Which of two plain tiles a cell gets, and which way round, is by chance (`RandomBit` `0x7a9f4b`).
- **Round previews** (`BuildCone` `0x7a3e9a`, `BuildDome` `0x7a445f`, `BuildOctagon` `0x7a4a70`) are rings 0.2 apart, three to a tile of the
  texture, with a group `subset%d` for every fifteen bands.
- **Rules:** the box of a roof is under 1840 tiles (`0x7a7e09`); a diagonal roof's other two corners are on whole tiles (`0x7e20a0`).
  `RoofOutline` (`0x7ffe30`) gives the ground under a roof that is up, a straight one's 0.1 inside its box.
- **The auto roof tool** (`PlaceAutoRoof` `0x7a6c69`) marks the quadrants of the rooms on the level below with no room, floor or roof
  on top (`MarkRoom` `0x7a3bfc`) on a plan (`cAutoRoofPlan`, 0x3c bytes, no vtable). `FindRects` (`0x7a58d2`) goes along the rows and
  covers the marked tiles with rectangles, which may overlap; `DropLongRects` (`0x7a86e1`) takes out those longer than twice their width
  that others cover. Each rectangle gets a roof, and at the end the gables get their walls. Kinds: 1 hipped, 2 gable, 3 hipped or gable by the
  shape, 4 gables with a tall one where it is wider than deep, 5 a floor instead (`LayFloors` `0x7a3dc6`, in the pattern of catalog roof 5).
- **`ORIGINAL-BUG`, kept:** a pagoda gable lays the tiles of its odd cells by an even cell's normals (`0x7a5c03`); the octagon's last ring is
  0 / 0, so its topmost band is not there (`0x7a4f2f`); `DropLongRects` takes a long rectangle off its counts even when it stays
  (`0x7a88dc`).
- **Not functions of ours:** `0x7ffe91` is the rest of `0x7ffe30`; `0x79fa49`, `0x7a0ab5`, `0x679884` and the `std::sort`, deque and set code
  between `0x79f8f1` and `0x7a2b45` are STL.
- **Tests:** `tests/roof_geometry_helpers_fx.h` adds a mesh builder that writes down all it is given, and a storey of rooms, to the lot of
  `tests/roof_helpers_fx.h`.

## Pattern catalogue entries and routing leftovers (lane 261215v)
- **Classes:** `cTSPatternBase` (0x78 B, vtable 0xeb4e10, `src/world/cTSPatternBase`) and `cTSTerrainPaintEntry` (0xb0 B,
  vtables 0xeb511c and 0xeb5190 at +0x78), on the interfaces `cITSPatternEntryBase` (0xac8ce8f0, 28 slots) and
  `cITSTerrainPaintEntry` (0x4dcadb79, 7 slots). No `original_calls`. Test `tests/ts_pattern_entries.cpp`.
- **Property sets:** an entry's "type" is the kind by name (floor, wall, roof, fence, canh, terrainPaint). A resource key is
  three numbers, `<prefix>restypeid`, `<prefix>groupid` and `<prefix>id` (`src/world/PropertySetKeyIO`, 0xb42460 and
  0xb42750). On reading, "this file" groups (0xffffffff, 0x7f......) become the segment's group; on writing, a 0x6f...... group
  becomes the group of the file that holds the resource.
- **Support changes:** `nTSWorld::PostObjectSupportChange` 0x5416a0 (`src/world/WorldSupportChange`) posts a
  `cSupportChanged` for an object that supports a floor; the create and delete primitives call it.
- **Small ones:** `cPortal::IsClosed` 0x204e70, `cWallPatternChange`'s constructor 0x813da0, `ClearGlobalMenuSim` 0x4519b0,
  `GetCurvePoints` 0xc0a727 (`src/world/CurvePoints`). `cSearchParams::mObjectId` (+0x00, was `mContext`) is the searching
  object's id, an `int16_t` pointer.
- **Shared with the product, roof, fence and canh entries** (all `cTSPatternBase` subclasses): GetSoundSuffix 0xca1430,
  hooked for the whole family; Release 0xca4600, a jump to the hooked 0xca4610. Bodies folded with unrelated classes aren't
  hooked.
- **Left:** those four derived pattern entries; `src/cas/cTSPatternCatalog.cpp` still has local stand-ins for the two
  interfaces.

## The lot's routing without the game's image (lane 261216d)
- **`standalone/lot_route.cpp`** (`lot_route`, EXCLUDE_FROM_ALL, 0 image references, the trap not linked) loads a saved
  lot with the real world managers, starts `cTSRouteManager` on it, asks it and its planner a fixed list of questions
  and prints a hash of the answers per kind. Run: `lot_route <game>\EP9 <lot-folder> <lot> [--answers]`;
  `<lot-folder>` is the folder that holds `Lots`, and `--answers` prints every question with its answer.
  `standalone/lot_world_load.h` brings the lot up (with the surroundings and stand-ins of `lot_geometry`),
  `lot_route_person.h` is the walker, `lot_route_summary.h` the questions.
- **`tests/lot_route_acceptance.cpp`** asks the original's classes and ours the same in one process: `LotRoute_House`
  (lot 6) and `LotRoute_Complex` (16 and 19). Every answer is equal, word for word, floats by their bits: waypoints,
  path costs, doorway callbacks, obstacles. `lot_route.exe` prints the same lines. The test also fails when the
  original finds no path in one of the suite's path sections, so a lot that came up empty can't pass.

| Lot | Answers | Paths asked | Paths found | Hash of all answers (original = ours = `lot_route.exe`) |
| --- | ---: | ---: | ---: | --- |
| 6 | 4,046 | 495 | 378 | `2047fb7e9e3a7c83` |
| 16 | 13,695 | 576 | 307 | `9dcfcd9775154f6e` |
| 19 | 7,344 | 710 | 421 | `c9ca48bd8c20b9fb` |

- **Asked:** the world as routing reads it (bounds, walls, fences); every tile's tier, cost, rooms and standing
  obstacles; object and slot obstacles placed and removed; a walker's footprint standing, turned, moved, grown and gone
  (`cTSRoutingObjectAggregate`); short and long paths on each level; paths through doorways, open, blocked and closed;
  stairs between levels as links; goals that can't be reached, and what is in the way.
- **Reach:** the original side runs 880 to 893 of the image's functions (172 to 176 KB) and must enter its route
  manager, planner, search, tree, aggregate and world. Ours enters four, all the image's memory functions
  (`kFixtureReach`).
- **The seed.** The planner jitters step costs with `cRZRandom`, seeded from the clock and the time (`((clock << 16) |
  clock) ^ time`, 0x1b8ecb). The test fixes both so the two sides start alike. A path therefore differs from run to run
  in the game; only equal seeds make it comparable.
- **The doorways and stairs are the suite's own**, placed at the lot's real walls and levels. In the game they are
  simulation objects, which a lot's world alone doesn't bring.
- **Not asked, because the original reads past its data:** a path to a level that doesn't exist (`CellAt` 0x2085f0 on a
  null tree crashes; ours finds no path), and `GetDefaultTileCost` for index 1 (0x457754). Both are marked
  ORIGINAL-BUG in `lot_route_summary.h`.
- **Placeholder names:** the walker in `lot_route_person.h` overrides 310 slots whose names say nothing: 305 `vfN_` (294
  through the `LOT_UNASKED(n)` macro, which `tools/shape.py` doesn't see, and 11 spelled out) and 5 `Unidentified*`,
  each with an `UNKNOWN:` note. All come from the generated `cTSObject` and `cITSPerson` interfaces, and each stops the
  program if routing ever calls it. They go away as those interfaces get their names.
- **AddressSanitizer** (the recipe under `lot_geometry` above, target `lot_route`): no finding on the three lots, the
  same hashes. The same limits apply: container overflows and blocks of the game's own heap aren't checked.
- The table's hashes cover the routing questions only (sections W to B). The summary line now also has the three
  sections below, so its `all` hash is a different one.

### The sim's route on the same lots: cTSRoute, cTSRoutePlan and the placing rules (lane 261216x)
`lot_route` and the same two tests now also plan routes with `cTSRoute`, walk them, and ask
`ObjectPlacement::PositionBlocked` and `Validate` (with its `SnapState`) where a sim may stand. Every answer equals the
original's, and the exe still has 0 image references. `standalone/lot_route_plans.h` holds the questions and
`standalone/lot_route_plan.h` the stand-ins.

| Lot | Answers | Plans that found a way | Segments walked (at a portal) | Points free | Placings allowed | `all` hash (original = ours = `lot_route.exe`) |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| 6 | 5,180 | 288 of 402 | 34 (2) | 20,704 of 26,048 | 136 of 304 | `5daa2bfbf54915e9` |
| 16 | 14,829 | 77 of 402 | 29 (3) | 29,196 of 33,824 | 72 of 304 | `0ca21577b7effd7f` |
| 19 | 8,785 | 277 of 472 | 56 (2) | 31,178 of 37,632 | 196 of 360 | `fd5e063e72f2a876` |

"Found a way" adds the `R` and `S` counts of the `paths` line the exe prints: on lot 6, 240 of 354 and 48 of 48.

- **R, plans:** the goals `BuildGoals` finds around a piece of furniture for each kind of routing slot, then the path
  `PlanPath` takes to them: named places, rings with a radius and a facing, seats, containers, leaving a chair or a
  sofa, to where another sim stands, into a boxed-in place, outdoors, through doorways and up stairs.
  Plans that fail report why: no path (status 2), not available (6), a person or thing in the way (7), no seat (8), a
  wall (9), and on lot 16 uneven ground (10).
- **S, steps:** a planned route walked segment by segment with its portals, remaining length and headings; when it wants
  a new plan; its goals as a list; its save, loaded into another route, saved again and planned with.
- **V, placing:** points around places and across walls, with and without something on both sides of the wall, and the
  rules' findings by code, position and object.
- The test fails if the original never ends a plan with statuses 0, 2, 6, 7, 8 and 9, or never does one of the other
  things its summary line counts: walks a segment, meets a portal, names the sim in the way, reloads a save, finds a
  point or placing both allowed and refused, and so on.
- **A sofa's exit is compared by place, not by index.** `CollectSlotGoals` lists a sofa's places twice, and the planner
  keeps its starts in a set ordered by the address of their nodes, as the original does. Which of a place's two entries
  a path leaves from therefore depends on the heap, in the game too.
- **Outdoors** the lot's outside grid is empty until `Rebuild`, which the game calls once a lot has loaded; the suite
  calls it first. There is no weather, so the rules for snow aren't asked.
- **The sims, furniture, slots and simulation system are the suite's own,** placed at the lot's real tiles, walls and
  rooms. The lot's placed objects aren't loaded, so their slots and footprints aren't compared. A call the suite has no
  script for stops the program. The fields at the end of `ObjectScript` (tile margins, owner, groups, pets and so on)
  are asked for on every lot, but no question sets them yet.
- **`ComputeGoalHeading` (0x4e24f0) answers 16 bits.** It passes on what `ComputeGoalFacing` (0x4e32e0) returns, and at
  0x4e3348 that sets only `ax`, so the upper half is left over from an earlier call. The suite compares the low half.
  `cITSRoute` declares the slot as `int32_t`. A goal's two bytes at +0xa, which nothing sets, aren't compared either.
- **Not asked, because the original reads outside its data** (ORIGINAL-BUG notes in `lot_route_plans.h`): the target of a
  segment that ends past the path (0x4e2420), and the last point of an empty path (0x4e437a).
- **Placeholder names:** the new stand-ins override more nameless slots of the generated `ObjectModule`, `cITSSlot` and
  `AttributeTable` interfaces. `shape.py` counts 34; 70 more come from the `LOT_UNASKED(n)` macro.
- **AddressSanitizer:** no finding on the three lots, the same answers as the Release build, under the limits above.
