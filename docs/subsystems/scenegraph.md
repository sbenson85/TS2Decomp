# The scenegraph: nGZSceneGraph and nTSSG (subsystem notes)

Campaign doc for the scenegraph: the nGZSceneGraph library (nodes, shapes, geometry, materials, the display list) and
the game's nTSSG layer over it (lighting, shadows, lot geometry, render strategies, the system and the camera). Planned by
lane NX (2026-10-26) from run-1023. It takes over lanes S1-S10, T0-T13 and C1-C2 of `rendering.md`'s plan; the device
layer, 2D, fonts and effects stay in `rendering.md`. Facts are RVAs and names; decompiler output stays in `local/`.

How this doc is laid out (lane VL, 2026-11-03; split into pages 2026-11-24, lane 261124u): this page holds the front
matter, the subsystem map, the node templates, **Open**, **Left** and the **Lane plan** (at the end). Read it by
section (`tools/py -I tools/docsize.py docs/subsystems/scenegraph.md`). The rest is in `docs/subsystems/scenegraph/`,
read when the situation arises: one `## ` section per class or class family (layout, vtables, quirks and
`ORIGINAL-BUG` sites, what stays the image's, files, test pitfalls; each lane's result kept under its own `###` heading
with the lane's tag). `tools/whereis.py <class>` lands on the class's section, on whichever page.

| page | holds | read when |
|---|---|---|
| `scenegraph/testing.md` | conventions and test patterns, the sgfx fixture, the lighting fixtures, pitfalls and risks | before writing any scenegraph test |
| `scenegraph/gz-nodes.md` | cSGResource, cResourceNode, partitions, cSceneNode, cSceneGraphSystem, the factory, tree code, template copies (F1), lights, light refs, the renderable level | working on one of those classes |
| `scenegraph/gz-viewer-geometry.md` | viewer refs, cStringPool, cExtension, GMDC, geometry builders, bone and skin extensions, bone traversal, LOD tables, cGeometryNode | same |
| `scenegraph/gz-materials-textures.md` | cMaterialManager and its iterators, cMaterialParser, cMaterialDefinition, cShader, shader controllers, apply / validate strategies, cTextureManager, cImageData and its kin | same |
| `scenegraph/gz-shapes-display.md` | cShape, behaviour event registries, shape refs, cDisplayList | same |
| `scenegraph/milestones-n-o.md` | Milestone N (done) and Milestone O | the image-free gate |
| `scenegraph/sgutilities.md` | nGZSceneGraph free helpers (row group SU) | an SU row |
| `scenegraph/ntssg-rows.md` | lane NX's nTSSG row table (superseded for planning by the Lane plan), owner checks, stages | a note or source comment names an LG / LD / LT / TS row |
| `scenegraph/ntssg-lighting.md` | LG rows' lane notes: lighting manager, lot and portal sampling, lerp light set, nTSSG lights, light settings and rigs, shadows, light map and shadow managers | working on those classes |
| `scenegraph/ntssg-diffusion.md` | LD rows' lane notes: cDiffusionManager, cFloorColorGrid, cWallDiffusionManager, the receivers the lighting calls by slot | same |
| `scenegraph/ntssg-lot-terrain.md` | LT1, LTO, LT3a lane notes: blur brush, overlay node, lot skirt, water geometry, terrain, the overlay geometries, merged geometry | same |
| `scenegraph/ntssg-lot-imposter.md` | LT2 lane notes: lot imposters, their manager and display, the design-mode module | same |
| `scenegraph/ntssg-3d-ui-manager.md` | nTSSG::c3DUIManager: layout, cI3DUIManager slots, the tube and overlay geometry, fixtures | working on that class |
| `scenegraph/ntssg-ts1.md` | TS1 rows' lane notes: the display-list render strategies (dynamic, censor) | same |
| `scenegraph/pool-water.md` | cTSCommonPoolWater (the pool's wave simulation), cHeightField, cPoolWaterGeometryNode | working on those classes or cTSWaterEffect |

Older references (source comments, feedback, other docs) cite "scenegraph.md" with a section name that moved on
2026-11-24: a class section is on the page the table above gives for that class; "Conventions and test patterns",
"Shared fixture: sgfx", "Lighting test fixtures" and "Pitfalls and risks" are `scenegraph/testing.md`; "Milestone N"
and "Milestone O" are `scenegraph/milestones-n-o.md`; "Later clusters" is `scenegraph/ntssg-rows.md`; "<row> notes"
(LG0, LD2k, LT2c1 done, TS1d...) is a heading on the ntssg page for that row's prefix.

Elsewhere:
- nGZCompGeom and nGZNumerics (the G0 / G0b work, lanes NY, PC-PV, TR, TS): `docs/subsystems/compgeom.md`.
- The lane-by-lane history this doc used to carry (plans, superseded lane maps, gate counts per lane):
  `docs/archive/scenegraph-lane-history.md`, verbatim.
- Milestone O's assessment (lanes VJ-VX): `docs/archive/scenegraph-O-assessment.md`; its open rows are under **Open**.

## Why this subsystem

- Size: 842,042 B executed and not done by function subsystem (844,892 B by whole groups: 3,823 functions in 420
  groups) of the 3,031,707 B not done in run-1023. It is the largest open subsystem: about 28% of what is left.
- Every lot frame runs it: the scene tree, the display list, materials, lighting and the camera. The standalone exe
  cannot draw a lot without it.
- It is the base for four other campaigns: world-lot (the cIGeometryNode subclasses), animation (nTSSG::cObject,
  cAnimatable, cPerson are scene nodes), effects (cTSParticlesRenderable, cScreenShapeRef) and UI (cTSWinSceneGraph).
  Its node templates and resource base are fixed once here and reused there.

## Scope

Families of the 845 KB (whole groups, run-1023, `coverage.py queue --subsystem scenegraph`; family = class prefix):

| family | KB | main groups (KB not done) |
|---|---:|---|
| nTSSG lighting | 202 | cLightingManager 94.4 (76.8 owner-inferred), cDiffusionManager 49.3 (45.5 inferred), cLightMapManager 16.3, cShadow 15.6, cShadowManager 13.2, cLightSettings 3.9, cLightRigManager 3.6, cDiffusionLightExtension 1.4, cAmbientFromLightMapLight 1.3, cLightingParserState 1.0, cHeightMapShadowLight 0.9 |
| lot geometry | 103 | cLotSkirt 25.6, cLotImposterDisplay 21.0, cSeasonManager 9.6, cDiffuseCompositedTextureUpdateStrategy 9.6, cMergedGeometryNode 8.6, cLotImposter 7.1, cGableRoof 3.5, the other gables ~5, cOverlayNode 2.9, cCompositedTextureUpdateStrategy 2.1, cWaterGeometryBuilder 1.9, cLotImposterManager 1.9, cBlurBrush 1.5 |
| materials | 102 | cMaterialManager 16.6, cApplyShaderProgramConstants 12.5, cMaterialDefinition 10.1, cAttributeFFTextureMatrix 9.5, cMaterialParser 9.1, cShaderInit 5.9, cShader 5.8, cImageData 5.0, cMaterialAttributes 4.3, cTextureManager 3.5, cProceduralTexture 3.2, cRenderTargetTexture 3.0, cTextureImage 2.3, cAnimatedTextureMatrix 1.5, cShaderComponentT (21 copies) and cShaderControllerT (19 copies), ~0.2 KB each |
| TSSG system | 93 | cDisplayListDynamicRenderStrategy 21.8, cTSSGSystem 17.1, cVideoBroadcastManager 15.3, cTSWinSceneGraph 10.8, cSceneManager 7.4, cDisplayListCensorRenderStrategy 5.0, cObjectModule 2.6, render surfaces ~2.4, cQueryStrategyManager 1.7, cAnimRequest 1.5, c3DUIManager 1.5, cConfigParserState 1.3, cCustomChoreoQueue 1.0, cTSUIThumbnailFactoryObject 0.9 |
| camera | 71 | cTSCameraSmoothSims1Controller 21.5, cTSCameraControllerManager 9.2, cTSCameraSmoothFirstPersonController 6.5, cCameraLive 5.4, cTSCameraEffect 5.3, cCameraEffectsSupport 4.2, cCameraNeighborhood 4.0, cCameraCreateASimController 3.1, cCameraCameraManController 2.9, cTSConfigTargets 1.9, cTSCameraParserState 1.7, cCameraFirstPersonController 1.6, cTSCameraGenericController 1.2 |
| geometry | 67 | cGeometryNode 24.5 (18.3 inferred), cIndexedMeshBuilder 21.2 (18.5 inferred), cBoundingVolumeBuilder 5.3, cSkinExtension 3.5, cCompactorBuilder 2.9, cLODLevelsStore 2.3, cDynamicGeometryRect 1.9, cBoneDataExtension 1.4, cTangentSpaceBuilder 0.5, cLODLevelsTable 0.5, cFindBonesTraversal 0.4 |
| geometry data | 43 | cGeometryDataContainer 24.9 (5% done), reader-owned helpers 7.8 (~cGZPersistBinaryReader: 0xab23d0, 0xab2da0, 0xa16630, ...), cDataListExtension 4.0, cStringPool 3.2, cDataListItem 2.6, cExtension 0.8 |
| viewers and SG lights | 43 | cViewerRefNodeT 6.3, cViewerRefNodeRecursiveT 4.4, cViewerRefNodeBaseT 3.6, cLightRefNodeT 3.5, cCompositionTreeNodeT<cIViewerRefNodeRecursive> 2.8, cSpotLight 2.5, cPointLight 2.2, cStandardLightBase 1.2, cEnvironmentCubeLight 0.7, cViewer_LEGACY 0.6 |
| shape | 42 | cShape 22.0, cShapeRefNodeT 15.3 (14.5 inferred) |
| nodes | 42 | cLooseOctreePartitionNode 7.7, cSceneNode 4.4, pre- and postorder iterators 4.5, cSceneGraphSystem 2.5, cResourceNode 2.2, cSceneGraphFactory 1.3, cIObjectV template copies ~4, cAbstractBehaviorTypeT instantiations 0.2-0.9 each, cSGResource 0.5 |
| display list | 34 | cDisplayList 28.8 (19.9 inferred), cApplyFFLightStates 1.9, cRenderGroupManager 1.6, cValidateRenderShaderContext 1.6, cFrameCache 0.3 |

Out of scope: effects (cTSParticles*, cTSVisualEffect, cTSEffectsManager: `rendering.md` E1-E3), the world-lot
geometry nodes (floor, wall, terrain, pool, fence, roof, rug, snow, awning, flora: the world-lot campaign), the
animation nodes (nTSSG::cObject 41 KB group, cAnimatable, cPerson: animation). Since lane XN (2026-11-06) the filing agrees:
nTSSG::cObject, cAnimRequest, cCustomChoreoQueue, cCustomAnimTimer2 and cSharedChannelFunction are animation's, so drop them from the TSSG
system row and the later clusters; their plan and the order against this campaign are in `docs/subsystems/animation.md`.

## Campaign status (2026-11-03)

- **nGZSceneGraph: implementation-complete.** Every class of the scene-graph cluster is ours in the standalone shape
  (our vtables, factories hooked as the switch, bodies hooked or in effect through callers). What is left there is
  listed under **Open**: bodies shared with classes outside the cluster, template copies of classes that are not ours
  yet, and a few named bodies.
- **Milestone N** (the image-free GMDC decoder) is done (2026-10-30).
- **Milestone O** (one object rendered image-free) is not: (a) partial, (b) fails, (c) blocked, (d) not run. After
  lanes VJ-VX the image-free gate has 7 references, each with an owner (**Open**; assessment archived in
  `docs/archive/scenegraph-O-assessment.md`).
- **nTSSG** (lighting, lot geometry, the TSSG system, render strategies, the camera) is the next set of clusters
  ("Later clusters", `scenegraph/ntssg-rows.md`, now planned by "Lane plan (2026-11-22 scout)" below); only the parts listed under Scope's done items are ours.

## What the manual traces show (2026-11-22)

Lane 261122j read the DynamoRIO traces of two manual sessions of our build (neighbourhood and Create-a-Sim; a lived-in
lot with live, build and buy modes and the camera) and two scripted runs (`tools/drfacts.py`, docs/coverage.md
"Indirect calls of the original's own code"). Rerun: `tools/py -I tools/drfacts.py local/drtrace/20261122-164242-manual1-hood-cas.txt
local/drtrace/20261122-175148-manual2-lot.txt local/drtrace/20261122-120649-ours.txt local/drtrace/20261122-122441-ours.txt
--subsystem scenegraph --kind receivers` (or `callees`, `unreached`, `summary`). Facts only, over functions nobody owns:

- 1,645 indirect call sites in unowned scene-graph functions (db/subsystems.jsonl), 1,419 of them vtable-slot calls:
  581 with a certain receiver, **668 that reach only our own classes** (vtables in ts2host.exe: the unowned nTSSG code
  mostly calls nGZSceneGraph objects we build), 97 through a body folded across unrelated classes, 65 with no single
  common base, 8 with a target no vftable holds there. 265 functions with 1,681 indirect call edges.
- Receivers by calls (class, sites, slots seen): nTSSG::cIObject 24 sites, 614k calls (slots 0, 2, 3, 14, 38, 42, 44,
  45, 77, 81, 83, 89, 90, 92, 120); cGZPersistDBSegment 5, 232k (2, 11 GetPath, 12 SetPath, 17 SetSegmentCache);
  nGZSceneGraph::cShapeRefNode 1, 82k (2); cICompositionTreeTraversal 1, 54k (3); cGZWin 39, 34k (19-124);
  cTSCameraSmoothSims1Controller 17, 30k (3-13); cTSCameraControllerManager 32, 29k (2, 20-41); cGenericControllerV 63,
  16k (1-17); nTSSG::cTSSGSystem 19, 15k (17 Update, 30, 38, 46, 53, 56, 57, 66, 78); cTSWinSceneGraph 8, 11k (0, 1, 2,
  64, 120, 173); cTSCameraGenericController 56, 10k (0-2); nTSSG::cQueryStrategyManager 4 (12, 14, 16);
  cTSCameraSmoothFirstPersonController 14 (18-31); nTSSG::cSceneManager 15 (5-33); nTSSG::cFloorManager 3 (5, 16, 17).
- Hottest unowned sites (site, caller, slot, receiver, calls): 0x2c0dcc in nTSSG::cRayQueryNearerStrategy::vf3 (0x2c0dc0),
  slot 49, no single common base (nGZSceneGraph::cICompositionTreeNode or cIObjectGraphNode; targets in our host and
  0x15e970), 894k; 0x289a88 in 0x289a70, slot 89, nTSSG::cIObject, 312k; 0x2b5d42 in shared_vf_2b5d40, slot 4, no
  single common base, 250k; 0x2aa252 in 0x2aa120, slot 11, cGZPersistDBSegment::GetPath, 231k; 0x28a14c / 0x28a165 in
  0x28a0d0, slots 1 / 2, AddRef / cIObject::Release, 124k each; 0x2adc1e / 0x2adc43 in
  nTSSG::cVideoBroadcastManager::vf8_7, AddRef / Release, 99k each; 0x3591b9 and 0x3591e7 in 0x358c60, slot 88, our
  classes only, 89k and 44k; 0x2676ac in nTSSG::cIgnoreRenderGroupsVisibilityQueryFilter::vf8_3, slot 86, 82k; 0xa9610d,
  0xa9616a, 0xa9619e in cFindAttributeNodesTraversal::vf4 (0xa960e0), slots 14, 42, 38 on nTSSG::cIObject, 55k each.
- Hottest unowned callers by indirect calls: 0x2c0dc0 (13 callees, 981k calls), 0x2aa120 (27, 698k), 0x358c60 (10,
  458k), 0x289a70 (3, 312k), 0xa960e0 (19, 273k), 0x2b5d40 (3, 250k), 0x28a0d0 (6, 249k), 0x267660 (16, 246k),
  0x2adbe0 (2, 197k), 0xb4c1b0 Sims1CameraUpdate (29, 54k).
- Slots seen on a certain receiver with no name yet (scout queue; 132 class/slot pairs): nTSSG::cIObject 3, 42, 77, 81,
  83, 89, 90, 92, 120 (322k calls); cICompositionTreeTraversal 3; cTSCameraControllerManager 20-41 (14 slots);
  cGZWin 21, 56, 59, 74, 98, 117, 124; cTSCameraSmoothSims1Controller 4, 5, 7, 9, 13; nTSSG::cTSSGSystem 30, 38, 46, 53,
  56, 57, 66, 78; cGenericControllerV 4-17 (10 slots); cITSUserToolHandler 11; cIGZWinBMP 4, 8, 11;
  nTSSG::cQueryStrategyManager 12, 14, 16.
- Classes of the subsystem (by their vftable entries' subsystem): 354, 295 with some entry reached (shared bodies
  count), 59 with none (27 cAbstractBehaviorTypeT copies, the geometry builders, cLODLevelsTable, cMaterialParser, the
  nTSSG terrain triangle classes, cImageReadback, cTSDelauneyMesh, cTSSliceImposterCreator, the lighting parser states
  and others: `--kind unreached`). Calls from our code are not traced and objects we build dispatch to our vtables, so
  the sharper count is by a class's own entries (bodies no other vftable holds) none of which is ours: 100 such
  classes, 24 reached (the cameras: cCameraLive 47 of 72 own entries, cCameraNeighborhood 49/73, cCameraCreateASim
  Controller 28/48, cCameraCameraManController 17/42, cCameraFirstPersonController 14/38, cTSCameraControllerManager
  16/26, cTSCameraSmoothSims1Controller 4/5, cCameraEffectsSupport 4/10, cCameraBuild 2/4, cTSCameraAnimatedController
  2/5, cTSCameraEffect 1/9; cObjectModule 11/21, cVideoBroadcastManager 2/13, c3DUIManager 1/12, cConfigParserState 2/56,
  cUserLight 1/9, cBlurredRenderTarget 1/5, cShadowViewerFilter 1/3, cExplicitShearBoundNode 1/7,
  cCustomStatisticsTraversal 1/7, cFindAttributeNodesTraversal 3/4, cGroundOrHiddenFloorObjectQueryStrategy 1/2,
  cCameraParserState 1/2, cTSSceneGraphFileNameToResKeyConverter 1/4) and 76 not: among them the camera controllers
  cTSCameraGenericController, cTSCameraMayaController, cTSCameraMouseController, cTSCameraSmoothFirstPersonController,
  cTSCameraParserState; the pool water (cPoolWaterGeometryNode, cTSCommonPoolWater); cPointLight; the video broadcast
  channel, receiver and sound emitter proxy; cTextureUpdateStrategyVideo; cTSRenderTargetTextureManager (and its
  DebugCheat); the apply strategies cApplyColorScalarRadiance, cApplyForceDepthTestFailCondition,
  cApplyNonStandardLightState, cApplyStencilStateForOverlappingReflections, cApplyUserLightState; the query strategies
  cQueryAnyStrategy, cRayQueryNearerStrategy, cRayQueryWallOrRoofOrVisibleFloorStrategy, cObjectShadowQueryFilter;
  cOptimizedGeometryBuilder, cProcessDeformationsBuilder, cShaderDynamicRectPreRenderStrategy, cShaderControllerNotify,
  cMaterialBindingsUpdated, cTextureHandleIterator, cPrintCompositionTree, the Edith shape colour command and attribute,
  the bump-map and spec-mask composited texture strategies, and template copies of the node templates for
  cIExplicitBoundNode, cIRenderableNode, cIViewerRefNode(Recursive), cIGeometryNode, cILight, cIShape. 222 classes have
  own entries that are ours; 6 of them still had one reached (a call from the image into a hooked entry). "Not
  reached" is not "never runs": cRayQueryNearerStrategy::vf3 (0x2c0dc0, its own slot 3) is the hottest caller above,
  so it is called, from our code (not traced) or directly.
- Recorded: nothing in Ghidra. The receivers have no db/ home (method facts need a name and signature; the slot trace's
  receivers live in local/ too), and the 91 call-site signatures drfacts can write for these sites (`--callsites`) leave
  the pseudo-code unchanged in `annotate --dry-run` (checked at 0x26a585, 0x24caa4, 0x28a396), so they stay in the
  tool's output.

## Subsystem map (lane NX, 2026-10-26)

**Layers**, bottom up:
1. Node templates (nGZSceneGraph). cAbstractBehaviorTypeT<I, nGZEvent::cRefSingleThreaded> (13 instantiations) ->
   cObjectGraphNodeT<I, Impl> (20) -> cCompositionTreeNodeT (12) -> cTransformNodeT (10) -> cBoundedNodeT (9) ->
   {cPartitionNodeT (2: cSceneNode, cLooseOctreePartitionNode); cRenderableNodeT (5) -> cShapeRefNodeT,
   cLightRefNodeT, cViewerRefNodeBaseT -> cViewerRefNodeT / cViewerRefNodeRecursiveT; cExplicitBoundNodeT}, and
   cReferentNodeT (6: cShape and the lights). The second parameter is a data class: cObjectGraphNodeImpl,
   cCompositionTreeNodeImpl, cTransformNodeImpl, cBoundedNodeImpl, cPartitionNodeImpl, cRenderableNodeImpl,
   cShapeRefNodeImpl, cLightRefNodeImpl, cViewerRefNodeImpl, cViewerRefNodeRecursiveImpl, cExplicitBoundNodeImpl,
   cReferentNodeImpl. The Impl member functions are unnamed in db. Template slots are folded and forward to the Impl
   at +0xc with the outer object (shared_vf_3a6340: `this+0xc`, call 0xa34900).
2. Resources. cSGResource (virtual bases: cISGResource, cIGZPersistResource2; layout in `src/gz/cSGResource.h`:
   vtable 0xe695a4 at +0, vbptr +0x1c, helper +0x20, resource +0x24, flags +0x28/+0x29, vtordisp +0x2c, secondary
   vtable 0xe695dc (25 slots) at +0x30). Every resource class derives from it (`scenegraph/gz-nodes.md`), with its cSGResource part at
   the last vtable offset.
3. Data and geometry: cGeometryDataContainer, the builders, cGeometryNode, extensions.
4. Materials and textures: cMaterialManager, cMaterialParser, cMaterialDefinition, cShader, cTextureManager.
5. Shape and display list: cShape, cShapeRefNodeT, cDisplayList and its helpers. The display list calls the device
   layer (ours: cDeviceDX, cDeviceStateDX, the resource managers) through nGZGraphic4 interfaces.
6. nTSSG: render strategies, lighting, shadows, lot geometry, cTSSGSystem, cSceneManager, the camera.

**Classes deriving from cSGResource** (`db/classes.jsonl`, vtable offsets): cShape [0,44,52,152], cGeometryDataContainer
[0,44,128], cMaterialDefinition [0,44,84], cImageData [0,4,108], cLevelInfo [0,80], cResourceNode [0,8,40,96],
cSceneNode [0,8,108,232], cGeometryNode [0,8,20,64,304], cViewer_LEGACY [0,44,52,272], the lights (cStandardLightBase,
cAmbientLight, cDirectionalLight, cPointLight, cSpotLight, cEnvironmentCubeLight, cLinearFogLight, cDrawStateLight, six
cLightT instantiations, the nTSSG lights), and outside the campaign the 17 world-lot geometry nodes,
cTSTextureRecipeImageData and three nGZSceneDBAnim resources.

**Creators and switch points.** Almost every class is created by a COM director factory, `X *Create()` doing
`operator new(size)` (0x824632, or a class pool) and the constructor. The factories are stored by address in the
directors' AddCls steps (`src/rz/COMDirectorData.cpp`): nGZSceneGraph::cDllCOMDirector 0xa33bf0 (steps 635-708, 73
classes), nTSSG::cDllCOMDirector 0x244e30 (steps 64-145, ~76 classes). Hooking the factory with `return new X` is the
switch (`docs/standalone-shape.md`, "Factories registered by address").

nGZSceneGraph (vtables as rva+offset:slots; size; factory -> constructor):

| class | vtables | size | factory -> ctor |
|---|---|---|---|
| cCompositionTreeNode | 0xe68b2c:62 | 0x28 | 0xa37910 -> 0xa36900 |
| cTransformNode | 0xe692ac:67 | 0x48 | 0xa3a6c0 -> 0xa3a000 |
| cExplicitBoundNode | 0xe6c2a4:80 | 0x70 | 0xa4bc30 -> 0xa4b500 |
| cSceneGraphSystem | 0xe6c474+0:15, 0xe6c4b4+4:13, 0xe6c4ec+8:6 | 0x40 | 0xa4cb40 -> 0xa4c6f0 |
| cSceneNode | 0xe6d0b4+0:98, 0xe6d240+8:7, 0xe6d260+108:13, 0xe6d298+232:25 | 0xec | 0xa4e9b0 -> 0xa4ddf0 |
| cResourceNode | 0xe6d698+0:66, 0xe6d7a4+8:7, 0xe6d7c4+40:13, 0xe6d7fc+96:25 | 0x64 | 0xa503a0 -> 0xa4fd10 |
| cLooseOctreePartitionNode | 0xe6e1b4+0:90, 0xe6e320+8:7 | 0xec | 0xa51ab0 -> 0xa50ef0 |
| cShapeRefNode | 0xe6ef70+0:101, 0xe6f108+8:7 | 0xd0 | 0xa55270 -> 0xa541e0 (base cShapeRefNodeT ctor 0xa54070, vtables 0xe6edb8:101, 0xe6ef50) |
| cShape | 0xe6f514+0:13, 0xe6f54c+44:62, 0xe6f648+52:7, 0xe6f668+152:25 | 0x9c | 0xa5d3b0 -> 0xa5bd40 |
| cLightRefNode | 0xe70334:99 | 0x90 | 0xa61a80 -> 0xa60c00 |
| cViewerRefNode | 0xe71b10:147 | 0x110 | 0xa65fb0 -> 0xa644a0 |
| cViewer_LEGACY | | 0x114 | 0xa66010 -> 0xa64520 |
| cViewerRefNodeRecursive | 0xe72eac:126 | 0x10c | 0xa6ac70 -> 0xa69f50 |
| cGeometryDataContainer | 0xe731ec+0:13, 0xe73224+44:59, 0xe73314+128:25 | 0x84 | 0xa70aa0 -> 0xa6ed50 |
| cGeometryNode | 0xe6987c+0:51, 0xe6994c+8:7, 0xe6996c+20:13, 0xe699a4+64:9, 0xe699cc+304:25 | 0x134 | 0xa42590 -> 0xa3dd80 (also the base ctor of ~17 world-lot nodes) |
| cIndexedMeshBuilder | 0xe73f4c+0:1, 0xe73f54+12:6, 0xe73f70+464:18, 0xe73fbc+472:48 | 0x1e0 | 0xa7ffa0 -> 0xa7b1d0 |
| cCompactorBuilder, cBoundingVolumeBuilder, cTangentSpaceBuilder | | 0x2c, 0x34, 0x30 | 0xa83930, 0xa85090, 0xa86bf0 |
| cSkinExtension, cBoneDataExtension | | 0x74, 0x4c | 0xa97720 -> 0xa97240; 0xa98470 |
| cDataListExtension, cDataListItem | | 0x30, 0x24 | 0xa990b0 -> 0xa98950; 0xac6d50 |
| cDisplayList | 0xe75404+0:49, 0xe754cc+8:4 | 0x160 | 0xaa0e00 -> 0xa9d460 |
| cFrameCache, cRenderGroupManager | | 0x50, 0x1c | 0xaa0e60, 0xaa37f0 |
| cShader | 0xe758dc:14 | 0x98 | 0xaa4fa0 (class operator new 0xaa4d90, ctor 0xaa4a40) |
| cShaderInit | 0xe760a4:27 | 0xa4 | 0xaa82a0 -> 0xaa7b90 |
| cMaterialAttributes | 0xe76188:16 | 0x28 | 0xaaa3c0 -> 0xaa9e40 |
| cMaterialDefinition | 0xe76240+0:13, 0xe76278+44:27, 0xe762e8+84:25 | | 0xaadf20 -> 0xaad480 (vtable storer 0xaad1c0) |
| cImageData | 0xe764fc+0:41, +4:13, +108:25 | 0x70 | 0xab1590 -> 0xaafd60 |
| cLevelInfo | | 0x54 | 0xab15f0 |
| cProceduralTexture, cRenderTargetTexture, cTextureImage | 0xe76750:15, 0xe766fc:20, - | 0x28, 0x58, 0x28 | 0xab4d90 -> 0xab4230; 0xab4df0 -> 0xab42b0; 0xab4e50 / 0xab4d30 -> 0xab4400 |
| cLODLevelsStore, cLODLevelsTable | | 0x1c, 0x1cc | 0xab6f40, 0xab6fa0 |
| cApplyShaderProgramConstants | 0xe76afc:18 | 0x4c | 0xac3200 -> 0xabd8c0 |
| cAttributeFFTextureMatrix | 0xe77578:27 | 0x88 | 0xac32a0 -> 0xabdc00 |
| cValidateRenderShaderContext | | 0x6c | 0xac3370 |
| lights | | 0x70, 0x70, 0x98, 0x68, 0x58 | cAmbientLight 0xa47ab0, cDirectionalLight 0xa47b10, cEnvironmentCubeLight 0xa47bd0, cLinearFogLight 0xa47c30, cDrawStateLight 0xa47b70 |

Not from a factory: cMaterialManager (vtable 0xe78514:39; getter 0xacc040 -> ctor 0xac9810), cTextureManager
(0xe7c778:30; 0xade2e0 -> 0xadd170) and cStringPool (0xe7c844:14; 0xadf8b0 -> 0xadf120) are cSceneGraphSystem's
singletons: its slots 5, 6 and 8 return them, Init 0xa4cbb0 (face +4 slot 8, 1151 B) builds them and Shutdown 0xa4d190
(slot 9) frees them; OnTick 0xa4d040 is slot 10. cMaterialParser (0x304 bytes; vtables 0xe79e30+0:5, +744:3, +752:51,
+764:9) is built by Init through ctor 0xacec90. 0xa4d600 returns a static built by 0xa4d660 (also called by 0xa4c6f0
and Init).

nTSSG (same columns):

| class | vtables | size | factory -> ctor |
|---|---|---|---|
| cTSSGSystem | 0xdae264:100 | 0x3b8 | ctor 0x246110 (verified), built in cDllCOMDirector::OnStart 0x2454c0 |
| cVideoBroadcastManager | | 0x54 | 0x2ab880 -> 0x2a9ca0 |
| cLotImposterDisplay | 0xdb38e0 | 0x60 | 0x2b0f50 -> 0x2adfa0 |
| cSceneManager | 0xdb5344:34 | 0x528 | 0x2be660 -> 0x2bd480 |
| cQueryStrategyManager, cLightRigManager | | 0x50, 0x34 | 0x2c1010, 0x2c2af0 |
| cLightMapManager | 0xdb5ba0+0:24, +4, +8 | 0x1a0 | 0x2c73f0 -> 0x2c4950 |
| cLightingManager | 0xdb5e90+0:46, 0xdb5f4c+4:4 | 0x548 | 0x2d83a0 -> 0x2ca6f0 |
| cShadowManager | 0xdb68ac:18 | 0xd4 | 0x2e7ba0 -> 0x2e63a0 |
| cDiffusionLightExtension | | 0xbc | 0x2ea3b0 |
| cLotSkirt | 0xdb7384+0:6, +8:17, +12:4 | 0x13c | 0x2fadd0 -> 0x2f6ab0 |
| cSeasonManager | | 0x2c | 0x3362c0 |
| cMergedGeometryNode | | 0x154 | 0x34fc20 |
| cShadow | 0xdba2f4:24 | 0x150 | 0x355700 -> 0x354320 |
| cCameraEffectsSupport | | 0x38 | 0x360dc0 |
| cLotImposterManager, cLotImposter | | 0x1c4, 0x14 | 0x367790, 0x36d0a0 |
| cDisplayListDynamicRenderStrategy | 0xdbbadc+0:7, +8:11 | 0x194 | 0x372190 -> 0x36e400 |
| cDisplayListCensorRenderStrategy | | 0x38 | 0x377ee0 -> 0x3775c0 (also built inline by 0x36e400) |
| c3DUIManager, cObjectModule | | 0x3c, 0x44 | 0x37ab30, 0x289680 |

Not from a factory: cDiffusionManager (0x94; vtables 0xdbeb7c+0:25, +4:4, +8:6; ctor 0x3c4140 called by cLightingManager
vf3 0x2d98c0); cLightSettings (0x48; ctor 0x3c6a30 from 0x2da270); cOverlayNode (0x19c; ctor 0x3ae470, called by
cFloor::vf3, cLotSkirt vf8_5 and others); cGableRoof (0x64; 0x3d1ad0, from cRoofManager vf13); 0x2bcb10 builds a 0x50-byte
object through a vbtable adjustment.

Camera: cTSCommonCOMDirector 0xcb4ec0 registers cTSCameraControllerManager (0xeb88a0:42, 0x34; 0xcc3040 -> 0xcc2710)
and cTSCameraSmoothSims1Controller (0xb48000; ctor 0xb45b70, 0x47c bytes, seven vtables). The nTSSG camera factories
build classes that embed it or cTSCameraSmoothFirstPersonController (ctor 0xb4df80) as a base: cCameraLive 0x358b00
(0x4d0), cCameraBuild 0x35a510 (0x47c), cCameraNeighborhood 0x35b350 (0x498), cCameraFirstPersonController 0x35c0c0
(0x2f8), cCameraCameraManController 0x35cf10 (0x35c), cCameraCreateASimController 0x35ebc0 (0x394). cTSCameraEffect
(0xa0) is built by ctor 0xc074f0 from cTSCameraComponentDescription::Prepare 0xc08b90. cTSWinSceneGraph (0xdd89fc:174,
0x1b8) is registered by cTSUICOMDirector 0x5b4a34: 0x5b9972 -> 0x5b7fff.

Camera configuration (lane 261125j): the manager's parser runs the camera files through cTSCameraParserState (class
0xcb12bac8; the director lists it twice and nTSSG::cCameraParserState's factory 0x357fd0 wins, adding The Sims 2's six
camera types to the plain Mouse/Maya/Animated). The language (`camera <name> [<type>]` blocks with type, zoom, clip, fov,
pitch, orientation, smoothing, slope, wheel, constrain, setparam) and the definition record are documented in the header
comment of src/sg/cTSCameraParserState.h. Its commands are made with the game's vtables, so their slots are hooked; the
original camera command leaves six words of each new definition uninitialised (ORIGINAL-BUG, CameraParser_DefUninitialised).
fov and orientation convert degrees to radians in float (verified at the default float mode only).

**Calls out** (callee bytes, run-1023, `coverage.py deps --by group`): 123 KB out, 126 KB in, 5,002 internal edges.
- world-lot 32.7 KB (cBaseSGRoof 6.2 from cGableRoof, cBaseGeometryNode 2.3, terrain and overlay strategies,
  cFloorGeometryNode, cWallGeometryNode); world-lot calls back 29.2 KB.
- unassigned 27.2 KB (cChoreoQueue ~9.8 from cCustomChoreoQueue, cShadow and cTSSGSystem; 6.7 KB with no owner).
- rendering-gfx 22.7 KB: cTSParticlesGeometry 9.9 (virtual calls from cDisplayList), cDeviceStateDX leftovers 3.7,
  cTSParticlesRenderable ~2.2, cDraw2D 1.0 (from cBlurBrush), and the nGZCompGeom helpers (below).
- shared-utility 9.4; animation 6.4 (nTSSG::cObject 0.5, cAnimatable 0.5, cSceneDBAnimSystem, cAnimManager);
  framework-gz 6.2 (cRZString 3.5, cNodeCloneContext 0.6, cIndexedIterator, the connection manager). persist-dbpf
  calls in 7.2 KB.

## Node templates: structure and the composition level (cObjectGraphNodeT, cCompositionTreeNodeT, the Impls)

From RTTI (`db/classes.jsonl`), the constructors and the vtables; scratch scripts, not committed. 125 node classes carry a
cObjectGraphNodeT vtable of 30 or more slots (the template instantiations, the concrete nodes, the lights, the nTSSG
geometry nodes, cTSParticlesRenderable, cScreenShapeRef, cPoolWaterGeometryNode).

**Object layout** (every instantiation): +0 the node vtable; +4 the cRefSingleThreaded count (cAbstractBehaviorTypeT's
constructor 0xa353a0 stores 0; slot 11 0x147cf0 returns its sign bit); +8 the cIGZPersistSerializableReferent face (7
slots); +0xc the Impl (a data class, non-virtual, no vtable except cViewerRefNodeRecursiveImpl, which has RTTI). The nTSSG
cIObjectV family (cObject, cAnimatable, cLocomotable, cPerson) puts the Impl at +0x10 (ctor 0x256f10) and is the animation
campaign's.

**Constructor chain** (cCompositionTreeNode 0xa36900 -> cCompositionTreeNodeT 0xa353b0 -> cObjectGraphNodeT 0xa36870 ->
cAbstractBehaviorTypeT 0xa353a0): each level calls the one below, then stores its own two vtables (+0, +8); cObjectGraphNodeT
first stores 0xdaf4a4 at +8 (the persist interface's), then its vtables, then constructs the Impl at +0xc. cTransformNodeT
(0xa39fa0) also calls slot 29's body on the Impl (0xa38f50 -> 0xa38320 with (0, 1)) after storing its vtables.

**Impl classes** (RTTI of cViewerRefNodeRecursiveImpl gives the chain cObjectGraphNodeImpl <- cCompositionTreeNodeImpl <-
cTransformNodeImpl <- cBoundedNodeImpl <- cRenderableNodeImpl <- cViewerRefNodeBaseImpl <- cViewerRefNodeRecursiveImpl).
Constructor / destructor as the cObjectGraphNodeT instantiation calls them (`lea ecx, [esi+0xc]; call`), size = the
concrete node's size less 0xc where one exists:

| Impl | ctor / dtor | size | used by (cObjectGraphNodeT<I, Impl>) |
|---|---|---:|---|
| cObjectGraphNodeImpl | inline / 0xa342a0 | 8 | cIGeometryNode (cGeometryNode, the nTSSG geometry nodes), cIObjectGraphNode (cViewer_LEGACY) |
| cCompositionTreeNodeImpl | 0xa36920 / 0xa36bd0 | 0x1c | cICompositionTreeNode, cIResourceNode |
| cTransformNodeImpl | 0xa3a020 / 0xa3a140 | 0x3c | cITransformNode |
| cExplicitBoundNodeImpl | inline / 0xa4b630 | 0x64 | cIExplicitBoundNode |
| cPartitionNodeImpl | 0xadfe10 / 0xadfe30 (a jump to cBoundedNodeImpl's) | 0x60 (lane OI: the bounded Impl's; both classes' own words start at +0x6c) | cISceneNode, cILooseOctreePartitionNode |
| cRenderableNodeImpl | 0xadfff0 / 0xadfe30 (folded with the partition's) | | cIRenderableNode (cTSParticlesRenderable) |
| cShapeRefNodeImpl | 0xa54200 / 0xa544f0 | 0xc4 | cIShapeRefNode |
| cLightRefNodeImpl | 0xa60c20 / 0xa60ec0 | 0x84 | cILightRefNode |
| cViewerRefNodeImpl | 0xa644c0 / 0xa64840 | 0x104 | cIViewerRefNode |
| cViewerRefNodeRecursiveImpl | 0xa69f70 / 0xa6a150 | 0x100 | cIViewerRefNodeRecursive |
| cReferentNodeImpl | 0xa446b0 / 0xa44710 | | cILight, cIStandardLight, cITextureLight, cILinearFogLight, cIDrawStateLight, cIShape |
| cBoundedNodeImpl | 0xa3b290 (at +0x10) | | cIObjectV (nTSSG, animation) |

cCompositionTreeNodeImpl (0xa36920): +0 0, +4 -1 (0x18bf80), +8..+0x18 0. Its member functions 0xa37d00-0xa38430 and
cObjectGraphNodeImpl's 0xa34530-0xa34bb0 are what the folded template slots call (below); named and ours since lane NZ.

**Folded slot map** of the node vtable (slots 0-29, cIAbstractBehaviorType and cIObjectGraphNode, common to all 125; from
slot 30 the interfaces differ by family, so a slot index means different things):
- One body for 114 classes, a second for the 8 viewer instantiations, a third for cAnimatable's three (nTSSG), and no
  reference from any non-node class: slots 18, 19, 22, 23, 24, 26, 27, 28 (`push arg; push ecx; add ecx, 0xc; call Impl` or
  `add ecx, 0xc; jmp Impl`: 0x3a6340 -> 0xa34900, 0x3a6350 -> 0xa349d0, 0x3a4680 -> 0xa34530, 0x3a5f20 -> 0xa34870,
  0x3a5a30 -> 0xa345a0, 0x3a64b0 -> 0xa34bb0, 0x3a64a0 -> 0xa34af0, 0x3a5740 -> 0xa34570). Family-only `shared_vf_*`: hookable
  once every vtable that holds them is ours (`docs/verification.md`), i.e. after N0-N3, D3, H1 and the nTSSG geometry nodes;
  until then ours live in our vtables only.
- Folded with unrelated classes, never hooked: 1 (AddRef 0x360650 and five variants, 0x360650 also in 5 non-node classes),
  7 and 10 (0x377e0, an empty `ret 0xc`, 86 other classes), 11 (0x147cf0, 62), 16 / 17 (0x3a4f40, 10), 20 / 21 (0x145770 /
  0x149cf0, `mov eax, [ecx+0xc]` and its twin, 300+), 12 / 13 (0x25f160 / 0x259390 and variants, shared with a few non-node
  behaviour types).
- Per instantiation (20-41 bodies): 0, 2, 3, 5, 6, 14, 15, 25, 29; 8 and 9 (cAbstractBehaviorTypeT, each body also in the
  instantiation's own cAbstractBehaviorTypeT vtable); 4 is one body (0x3a5700) for 111 classes.
- Slots 30-61 for the composition-tree family (cICompositionTreeNode): forwarders to cCompositionTreeNodeImpl (43 0xa37fd0,
  44 0xa37e40, 45 0xa37d00, 46 0xa38240, 51 0xa37d80, 60 0xa38320, 25 0xa38340, 29 0xa38320) and field getters on the Impl
  (33 / 34 +0x14, 35 / 36 +0x18, 37 / 38 +0x1c, 39 / 40 +0x20, 49 +0x24; most folded with 50-700 other classes).

### Before this campaign (prerequisites, lane NX)

- **The single-threaded behaviour template**: `src/gz/cAbstractBehaviorTypeMT.h` is the cRefMultiThreaded one (slots
  0-14, Traits: event manager cell, missing attribute, Registry). Lane N0 writes the cRefSingleThreaded sibling.
- **Ours already**: cConnectionManager, cGZPersistBinaryReader / Writer (lane NN), cGZPersistResource (EL), the
  resource manager, cGZCOM, the device layer (cDeviceDX, cDeviceStateDX, cGraphicSystemDX, cGZGraphicSystem, the
  resource managers, textures, arrays, formats, shader programs). cDeviceStateDX's leftovers (25 KB, 46% done) and
  cDeviceResourceManagerDX (rendering R1c) are better finished before DL.
- **Original calls that stay**: world-lot, animation, unassigned (cChoreoQueue) and effects callees stay
  `OriginalFunction` calls; lanes list them in `original_calls`. Note the order: `coverage.py deps --by group` lists
  world-lot (5) before scenegraph (7), while `docs/roadmap.md` puts the scenegraph first and cuts world-lot calls. The
  scenegraph defines the bases world-lot derives from (cGeometryNode, cSGResource, the templates), so it goes first; the
  33 KB of world-lot callees are leaf calls.
- **The virtual-base shape**: decided (lane NY, N0 part 1): plain C++ `virtual` inheritance reproduces cSGResource's
  layout, vtordisp and thunks (`docs/standalone-shape.md`, "Virtual bases and vtordisp"; tests/sg_virtual_base_layout.cpp).
  The base-constructor question (game subclasses call it with the most-derived flag 0) is decided too (lane OE, N1): the
  hook is our compiler's own constructor (Pitfalls).

### Composition level and the pilot cCompositionTreeNode (lane NZ, N0 part 2)

- N0 part 1 (lane NY): the virtual-base decision (tests/sg_virtual_base_layout.cpp) and the template structure above.
- N0 part 2, steps 1-4 for the composition level (lane NZ): 33 verified.
  - **cObjectGraphNodeImpl** (`src/sg/cObjectGraphNodeImpl.{h,cpp}`, group cObjectGraphNodeImpl): the 14 members
    0xa342a0-0xa34f20, the four subordinate notifications (stdcall 0xa34310 / 0xa34370 / 0xa34430 / 0xa344d0) and
    cSubordinateListChanged's own slots (0xa342f0, 0xa34fc0, 0xa34410), all hooked at their RVAs. cGraphConnChanged
    (vtable 0xdb1f98) is ours as a class but its slots are not claimed (0x28caf0 builds that vtable too).
  - **cCompositionTreeNodeImpl** (`src/sg/cCompositionTreeNodeImpl.{h,cpp}`): its 11 members 0xa36920-0xa38430, hooked.
  - **Templates** (`src/sg/SGNodeTemplates.h`): cObjectGraphNodeT and cCompositionTreeNodeT over
    `src/gz/cAbstractBehaviorTypeST.h` (cRefSingleThreaded: the MT template with plain count arithmetic). Interfaces and
    the event bodies: `src/sg/SGNodeInterfaces.h` (method facts `db/methods/SGNodes.jsonl`).
  - **Pilot cCompositionTreeNode** (`src/sg/cCompositionTreeNode.{h,cpp}`): factory 0xa37910 hooked to Create (the
    switch). The game's slot bodies stay unhooked (the status entry lists them): 0xa36900 still builds game nodes for
    0x25a050, 0xa6a750 and the game's Clone 0xa373c0, and most bodies are folded across the node family.
  - Tests: tests/sg_object_graph_node_impl.cpp (20), tests/sg_composition_tree_node_impl.cpp (11),
    tests/sg_composition_tree_node.cpp (5: factory, slots, persist, clone, events; each side builds its trees with its
    own factory). Fixture `tests/sgfx.h` (`scenegraph/testing.md`).
  - Original calls left: 0xaeb710 (the string pool's cell constructor), 0x263f30 (the node event registry), 0xa384f0
    (the Impl's CloneInto; ours since lane OR), 0xa37fd0 / 0xa37e40 (the pre/postorder iterator builders; slots 43 / 44 untested). The tree
    propagation and the slot-51 builder 0xa37d80 are ours since lane OM (the tree-code section, `scenegraph/gz-nodes.md`).

## Open

Built 2026-11-03 (lane VL) from `tools/classinfo.py` over every nGZSceneGraph class with a vtable (106 classes; 99
have at least one function not `verified`). classinfo counts every function its vtables and members reach, including
bodies folded with or shared by classes outside the cluster (the nTSSG lights and nodes, `shared_vf_*`, template copies
of classes that are not ours yet), so the counts are an upper bound on the cluster's own work, not a lane list. Rerun
`tools/classinfo.py <class> --todo` before taking any of them.

- **Largest to-do counts (shared or template-copy bodies, mostly):** cPointLight 85, cDirectionalLight 80, cAmbientLight
  80, cStandardLightBase 77, cShape 66 (8 reimplemented), cExplicitBoundNode 63, cSceneNode 59, cViewerRefNode 56,
  cShapeRefNode 53, cLightRefNode 53, cSpotLight 52, cDrawStateLight 52, cTransformNode 48, cLinearFogLight 48,
  cLooseOctreePartitionNode 44, cCompositionTreeNode 41, cGeometryNode 40, cResourceNode 39, cMaterialDefinition 36,
  cImageData 35, cTagExtension 33, cEnvironmentCubeLight 30, cLevelInfo 27, cBoneDataExtension 26.
- **Builders not taken:** (cOptimizedGeometryBuilder done, lane 261127k; cAlphaSortBuilder done, lane 261127p;
  cProcessDeformationsBuilder whole with SplitByBones, 0xa8bed0, 0xa8b6e0 and the cBonePartitioner class, lanes
  261127u/w/z, `scenegraph/gz-viewer-geometry.md`)
  cGeometryBuilder 19, cCompactorBuilder 17, cTangentSpaceBuilder 15, cBoundingVolumeBuilder 6.
- **Medium:** cViewer_LEGACY 23, cPrintCompositionTree 17 (done, lane 261226k), cDisplayList 14 (5 reimplemented), cViewerRefNodeRecursive 13,
  cGeometryDataContainer 13, cSGResource 9, cFindAttributeNodesTraversal 9, cExtension 9, the attribute-name iterators
  (viewer-ref and light-ref 8, shape-ref 3), cApplyNonStandardLightState 8.
- **Small (7 or fewer):** cShaderDynamicRectPreRenderStrategy, cShaderControllerNotify, cQueryAnyStrategy,
  cApplyForceDepthTestFailCondition, cApplyColorScalarRadiance (7); cTextureHandleIterator, cSkinExtension,
  cMaterialManager, cFindBonesTraversal (6); cTextureManager, cSubsetBindingIterator, cSceneNodeIterator,
  cRenderTargetTexture (1 mapped), cDataListExtension (5); and about 45 classes with 1-4 each (iterators, event
  messages, attributes, apply strategies, cShaderInit, cShader (1 reimplemented), cMaterialParser, cLODLevelsTable /
  Store, cRenderGroupManager).

**Milestone O's open rows (lane VJ's assessment and lanes VK-VX after it, absorbed by lane VY, 2026-11-03).** The
assessment itself is in `docs/archive/scenegraph-O-assessment.md` (verbatim, with each lane's result). The image-free
gate stood at 7 references after lane VX. The rows that belong to foundations (the stopwatch timebase, cRZStd 0xda3e6c,
cRZOFStream 0xda2c14, cVectorEvent<cVector4f> 0xdb07d4) and rendering (cGraphicSystemDX's strings and cError 0xd9cd70,
the cGZBufferStub pieces) are in those docs' Next lanes. Scene graph's own:
- **2026-11-28 (lane 261128d): the gate is at 1 reference**, the last `GameAddress(rva from a table)` user,
  cMaterialParser::Initialise (the 9 commands' and 14 expression functions' vtables; 23 classes, 46 unmapped bodies,
  about 3.0 KB, a material-parser lane). cTextureHandleIterator 0xe7c7f4, cDisplayList::Init and
  cShapeRefNodeImpl::RebuildMaterialBlock (through the new float events, `src/gz/cFloatEvents.*`) are ours. Details:
  `scenegraph/milestones-n-o.md`, "What is left".
- **2026-11-28 (lane 261128e): Initialise is ours, so the gate now reaches the material bodies: 43 references.**
  That is 42 data addresses (keyword strings, the auto-bound constant table and the throw buffer in the
  cShaderProgramCommand and cDefaultStateCommand code from earlier lanes, plus the device-cap and state globals the
  expression functions read) and FUN_a018af30, the device-flag setter, still original. The list is in
  `scenegraph/milestones-n-o.md`.
- **N2 light rig** (assessment 2.5): cAmbientLight (factory 0xa47ab0), cDirectionalLight (0xa47b10),
  cStandardLightBase, cLightRefNode; 124 slot bodies, about 5.1 KB, many of them shared or template copies. It is the
  Lights cluster (`scenegraph/gz-nodes.md`); render_object links none of it yet.
- **Acceptance infrastructure for O(a), (c), (d)** (assessment section 4; coordinator or a host lane, not a scene
  graph code lane): the light rig in render_object; a device-call log in the exe in the host's devlog format; the
  camera distance from the model bound; the end-to-end harness world for (a) (a real scene-graph Init on both sides,
  a director fake registering both sides' factories, the resource fake extended to SHPE / CRES / TXMT / TXTR / LIFO,
  the drawfx fakes extended to textures, shaders and render states; assessment 2.6); a `TS2HOST_DEVLOG` window around
  one thumbnail render (cTSUIThumbnailFactorySceneBased vf16 0x7cc8a3 to vf17 0x7cbd67, or viewer slot 123 0xa68f90);
  the ASan build (gmdc_decode's recipe) once (b) passes; a per-campaign grouping in `noimage.py --json`.
- **`GameAddress(cRZString::kVTable)` outside the render_object path**: 16 uses in 10 files under src/ (app, gz, ts;
  `grep -rn "GameAddress(cRZString::kVTable)" src`). Image-free they need `cRZString::VTable()`, as lane VJ did for the
  scene graph (assessment section 3). Each owning campaign changes its own when its program goes image-free; no
  behaviour or byte change in hooked builds.

Known open items carried from the lane notes:
- cShaderInit's object vector 0x20c700 / 0x255dd0 (shared template instantiations: take with their other users);
  0xaad320, 0xa7b0f0, 0xa5af90, 0xa845c0, 0xa84a60 and 0x42ffc0 are shared outside their classes (lane VG checked: take
  with their other users) (lanes UA, VB, VE, VG).
- compgeom: the G0b leftover 0x19be70 was done by lane TR (FramePlacement::ComposeRigid); what compgeom still has open
  is in `docs/subsystems/compgeom.md`.

**Already unreachable.** A further 37.8 KB of done classes' inferred helpers have no original caller left
(`callers.py`: all references ours): cGeometryDataContainer 7.1, cIndexedMeshBuilder 6.5, cShape 6.4, cMaterialManager
4.7, cMaterialDefinition 4.1, cMaterialAttributes 2.6, cGeometryNode 2.2, cSkinExtension 1.4, cShader 0.9,
cLODLevelsStore 0.6. They need no code, only a check that our callers' tests cover their work and a status record; how
they count is the coordinator's call. To recheck: `callers.py` over the group's executed not-done RVAs.

**Tests that patch an original RVA on the game's side only** (`shape::CodePatch`), for an RVA in this plan. Today both
sides reach it, because our code calls the image's function through `OriginalFunction`; the lane that replaces the RVA
switches the test to `shape::StandIn`:
- 0xaeb370 GetRenderGroupRegistry (DLb): tests/sg_renderable_fx.h, tests/ts_nhood_sg_manager.cpp;
- 0xaead80 GetDetailObject (H2r): done (lane TI), tests/sg_renderable_fx.h and tests/ts_nhood_sg_manager.cpp stand ours in on both sides;
- 0xae8980 (HS): tests/sg_material_manager.cpp, tests/ts_common_system.cpp, tests/ts_common_system_objects.cpp;
- 0x18daa0, 0x18d990, 0xc627e0 (HS): done (lane UA), tests/sg_geometry_node.cpp stands ours in on both sides.

(0xab5f50 ChooseTextureDescription, M4b: switched to `shape::StandIn` by lane TH.)

## Left (from the backlog, 2026-11-03)

- P08 rest (IR): cVideoBroadcastManager (15 KB; game std::map trees: needs the tree node layout), cTSSGSystem vf17/vf20/vf27/vf28 (large), vf84/vf85, vf99 0x248100, template slots 12-14, NhoodEntered, constructor/destructor; the managers' constructors and non-deleting destructors; Lighting vf36/vf37.
- cTSSGSystem standalone shape (JD): ctor 0x246110, dtor 0x246f00 (deleting 0x247aa0 verified); our vtables would carry the shared_vf getters/thunks (0xdae264 slots 1, 4, 7/10, 11, 32-44, 46-54, 58-60, 62-65; Release 0x254470 5-byte jmp; 0xdae3f8 slot 1; 0xdae40c slots 1, 6, 7). Stage A (KE.md): ~100 primary slots need adapters or callers entries; existing SG tests turn vacuous once members are virtual. IR's cTSSG header comments and cTSSGSystemResources.cpp may quote game text: check against the no-game-content rule.
- Six vtordisp thunk forwarders into the cSGResource service slots (cAnimResource vf196_10, vf196_13; cAnimResourceConst vf88_10, 12, 13, 14): add DIFF_TESTs in tests/sg_resource_helpers.cpp (thunk `this` = body this + adjustment + vtordisp at this - 4). SGResource_Slots misses a QueryInterface that skips AddRef (only GameDerived crashes): compare the refcount after QI.
- cSceneNode::Compact boundary untested (coordinator mutant `>` -> `>=` survived, 2026-10-28): free 3 / size 20 (also 6 / 40) is exactly equal in float (3 * 6.6666665f rounds to 20.0f) where the original does not compact: add a SG_SceneNode case removing 3 of 20 (and 6 of 40) nodes and flushing (OM).
- tests/sg_material_manager.cpp FlushPending runs with one entry since RG (destroy order follows heap addresses): compare handle calls as per-handle net counts. Name 0xad8b80 (nGZSceneGraph::cMaterialParser::IsStateOne) and 0xadc800 (::QueryInterface) in Ghidra for the next cMaterialParser lane. cImageData::GetRecord18/19 (src/sg/cImageData.cpp:880) have no test of their own (a mutant returning the other text survived, VK): add to the image-data slot test.
- callers.py `callers_handled` kind for functions reached only through an .rdata pointer table whose reader is ours would adopt NW's 909 span-table functions 0x8c9ce0..0x909e70 (notes/feedback/NW.md).

## Lane plan (2026-11-22 scout)

Scout lane 261122n. It replaces the "Later clusters" table (TS2, TS3, CM1-CM3) for planning. The lane briefs are in
`notes/scout/261122n/`. Counts come from `db/` on 2026-11-22. They are the bytes not yet `verified`, `replaced` or
`trace-verified`, with each function owned by its name prefix, else by its ctor/vtable basis, else by its nearest
named caller (approximate, about 1 KB either way). "Executed" means seen in the coverage reference set (run-1023 and
the six lot refs).

Not done in total: about 456 KB, of which about 160 KB is planned below (wave 1 68 KB, wave 2 91 KB). The rest is three kinds of thing:
- Orphan helpers (about 25 KB). They are not verified, but every static caller is verified or replaced, so the
  originals are in effect through their callers or dead. This is status bookkeeping, not lane work. The larger ones:

  | Class | Orphan bytes |
  |---|---|
  | cMaterialManager | 4.2 K |
  | cGeometryDataContainer | 3.9 K |
  | cIndexedMeshBuilder | 3.5 K |
  | cMaterialDefinition | 3.0 K |
  | cLightingManager | 2.7 K |
  | cDisplayList | 2.5 K |
  | cShape | 2.1 K |
  | cShadowManager | 1.7 K |

  Many small ones make up the rest.
- Code never reached in any trace (about 160 KB, see Later).
- Small executed leftovers under 2 KB a class, spread over about 60 classes. Attach them to a cluster only when a
  lane touches that class anyway.

| Cluster | Classes | KB | Wave | Lanes | Depends on | Runs in play |
|---|---|---|---|---|---|---|
| CAM-SIMS1 | cTSCameraSmoothSims1Controller (ctor 0xb45b70, 7 vtables) | 9-10 | 1 | 1 | none | yes |
| CAM-FP | cTSCameraSmoothFirstPersonController, cCameraFirstPersonController | 11 | 1 | 1 | CAM-SIMS1's camera fixture | partly |
| CAM-FX | cTSCameraEffect, cCameraEffectsSupport, cAbstractBehaviorTypeT<cICameraEffectsSupport> | 12.1 | 1 | 1-2 | none | yes |
| VB | cVideoBroadcastManager, cVideoBroadcastSoundEmitterProxy (lane 261123i: proxy verified, manager's 14 own bodies verified; lane 261124a: KeyFromFileName 0x2ab5e0, GroupOfDirectory 0x2ab9c0 and cVideoBroadcastReceiver (0x404210-0x404880, 7 bodies) verified, the channel's layout and 20 bodies annotated in Ghidra (struct cVideoBroadcastChannelLayout); lane 261124e: cVideoBroadcastChannel 0x3bc000-0x3be1ff a real class (src/sg/cVideoBroadcastChannel.h), 24 bodies verified (tests/sg_video_broadcast_channel.cpp, narrowings (a)-(f) in its header), proxy SetTarget 0x404e30 verified, the manager test's channel CodePatches now both-side StandIns; its folded setters 0x3bdbc0/0x3bdbd0/0x3bdbe0/0x3bdc80 and flags 0x3bd8f0/0x3bd900 are inline in ours and become ours through ReadBroadcastSettings; left, one lane: ReadBroadcastSettings 0x2acc80 (3.6 KB) and Initialize 0x2ac040 (both build channels; the channel fixture in tests/sg_video_broadcast_fx.h serves them), 0x2aa5f0, 0x2aa120) | 17.2 | 1 | 2 | none | yes |
| SG-SCENE | cSceneManager; cObjectModule + cQueryStrategyManager | 17.7 | 1 | 2 | none | yes |
| CAM-MODES-A | cCameraLive, cCameraNeighborhood, cCameraBuild | 23-25 | 2 | 2-3 | CAM-SIMS1, CAM-FX | yes |
| CAM-MODES-B | cCameraCameraManController, cCameraCreateASimController, cTSCameraControllerManager, cTSCameraGenericController, cConfigParserState, cTSCameraParserState | 23 | 2 | 2-3 | CAM-SIMS1, CAM-FP | partly |
| TS-SYS | cTSSGSystem (executed and original_calls bodies), cTSWinSceneGraph, cTSWinSceneGraphPIP (lane 261124p, row TS-1: ReadShaderOptions 0x24ebd0, SetUpLights 0x24c980 and the static stdcall SetInsideObjectOnlyOnSelectedSimLevel 0x254490 verified, src/sg/cTSSGSystemShaders.cpp, tests/sg_tssg_system_shaders.cpp; DoMessage calls ours. Still the game's, called through OriginalFunction: the constructors cUserLight 0x3a42f0, cPackedResourceParserSource 0xb3a7c0, cTSConfigMaterialSettings 0xb39920 / Init 0xb39d50, 0xb3bbd0, cRZFileName's name part 0x1c8674, the graph getter 0x20df26; the light-link callback 0x255780 (217 B) is only passed. cTSSGSystem stays hook-shaped (mVTable at +0, about 100 slots over 3 faces, 18 test files): the retrofit to real inheritance is a lane of its own) | 27-29 | 2 | 3 | SG-SCENE, CAM-MODES-B | yes |
| SG-LIGHT | cPointLight, cProjectiveTextureLight, cApplyUserLightState, cLightingStateCommand; cLotSkirt, cBumpMapCompositedTextureUpdateStrategy, cBlurredRenderTarget, cAnimatedTextureMatrix | 15.9 | 2 | 2 | none (wave 2 for slots only) | yes |

Wave 1 has 7-8 lanes at once. CAM-FP can start with CAM-SIMS1 if it writes its fakes in its own tests and switches to
`tests/sg_camera_fx.h` later. Wave 2 has 9-11 lanes, and SG-LIGHT can move up into wave 1 if there is a free slot.
Total planned: about 160 KB.

### Lane plan (2026-11-26 scout)
Scout 261126u re-measured what is left and re-clustered it: `notes/scout/261126u/README.md` (measure, cluster table,
launch order) and one brief per cluster there. Next: TS-SYS-ORPH, CAM-REST, SG-IMB, SG-SHAPE, SG-GDC, SG-MATDEF,
SG-LIGHTMGR, SG-DISPLAY, SG-VIEWER, SG-LOT in parallel; SG-MATMGR and SG-SHADOW after them; TS-SYS-RETRO alone;
TS-WIN after cGZWin becomes a real class. Re-measure 261126x (`notes/scout/261126x/README.md`): most of the SG-*
clusters is dead in our build (scenegraph undone: 289 KB live, 135 KB dead); its regrouped lanes (SG-SYS-ORPH,
SG-ROOF-VIEW, CAM-MOUSE first) replace the SG-* rows of this order. The 2026-11-22 rows above:
- CAM-SIMS1: done (lanes 261123q, 261123u, 261124c); leftovers in CAM-REST.
- CAM-FP: done (lane 261124i); leftovers in CAM-REST.
- CAM-FX: done (lane 261126i).
- VB: done; only shared_vf 0x3bdbc0 is left (not hookable).
- SG-SCENE: done (lanes 261123j, 261126c).
- CAM-MODES-A: mostly done; superseded by CAM-REST.
- CAM-MODES-B: mostly done; superseded by CAM-REST.
- TS-SYS: partly done; superseded by TS-SYS-ORPH, TS-SYS-RETRO, TS-WIN and TS-SYS-READER.
- SG-LIGHT: done (lanes 261124l, 261124r, 261125d); cLotSkirt moves to SG-LOT, cAnimatedTextureMatrix to SG-VIEWER.

MILESTONE-O lane 261128d (the render_object gate from 2 references to 1; `scenegraph/milestones-n-o.md`, "What is left"):
- **nGZSceneGraph::cTextureHandleIterator** as a real class (353 B verified, 7 entries; db/status/cTextureHandleIterator.jsonl).
- **The float, float2 and float3 parameter events** (`src/gz/cFloatEvents.*`, 12 entries verified, db/status/cFloatEvents.jsonl)
  with owned vtables; cDisplayList::Init and cShapeRefNodeImpl::RebuildMaterialBlock no longer read a table address.
- **SG-MATPARSER (lane 261128e): done.** The material parser's 23 command and function classes are real classes with
  owned tables; cMaterialParser::Initialise registers ours, so it reads no game vtable. Details in the SG-MATPARSER
  section below.

SG-MATPARSER lane 261128e (2,970 B newly verified, 51 bodies; 63 entries in effect through cMaterialParser::Initialise):
- **The 14 expression functions** (`src/sg/MaterialParserFunctions.*`, db/status/MaterialParserQueries.jsonl,
  tests/sg_material_parser_functions.cpp): the three device queries and the eleven cRSC* render-state-context queries
  (Evaluate slot 0, GetHelp slot 2, GetName face slot 5) on a shared function base; cRSCNumPoseTransformsFunction derives
  from cRSCNumTransformsFunction (inherits Evaluate and GetHelp 0xad1370, own GetName 0xad9830).
- **The 9 commands** (`src/gz/MaterialCommands.*` on `src/gz/CommandBase.*`, db/status/MaterialCommands.jsonl,
  tests/gz_material_parser_commands.cpp): flushMaterials, bindMaterials, enableSoftwareVertexPrograms,
  enableShaderProgramDebugging, defaultMaterial and the material block are new; materialDefinition, defaultState and
  shaderProgram moved from hooks to in effect through Initialise.
- **Initialise** registers ours with our own vtables: none of the 23 game vtables is read. Nothing else references them,
  so every body is in effect through callers (trap `Hooks.nGZSceneGraph_cMaterialParser_Initialise=1`).
- **Left the game's:** GetName 0xad97b0 / 0xad97c0 (the cap queries'; folded with the effects' copies at vtables
  0xeb7a38 / 0xeb7a0c, reached from live code at 0xcb9200), so no status entry; and cMaterialCommand's GetName 0xad9710
  (6 B, shared with slot 5 of cMaterialNameCommand's vtable 0xe93ecc, built by live code at 0xc18fd3), left `mapped`.

### SG-MATCMD: the material script's child commands (map by lane 261128g, 2026-11-29)

The children the blocks add in their slot 3 (vtables 0xe7a100-0xe7c700). Every one is a cCommandT<cMaterialParser>
(0x10 bytes) with two own slots, Execute (slot 4) and GetName (slot 5, 6 B) unless marked Block. Base: the gzcmd command
base the top-level commands use. "Not ours" lists direct callees with no status above `mapped` (the parser face, the
argument list, the shader and the framework are virtual calls on ours). Parent: def = defaultState (ours), pass = pass,
smp = sampler, sh = shader, mat = material, mdef = materialDefinition, stg = stage, ma = materialAttributes.

| vtable | class | parent | own bytes | not ours |
|---|---|---|---|---|
| 0xe7aba8 / abe0 / ac18 | cullMode, fillMode, shading | def, pass | 3 x 193 | |
| 0xe7ac4c | colorWriteEnable | def, pass | 530 | |
| 0xe7aca0 / ace8 / ad20 | alphaBlend, alphaTest, alphaTestFunction | def, pass | 368, 232, 193 | |
| 0xe7ad60 / adac | depthTest, depthTestFunction | def, pass | 264, 193 | |
| 0xe7adec / ae88 | forceDepthTestFailCondition, applyStencilStateForOverlappingReflections | pass | 323, 241 | |
| 0xe7aee0 / af18 / af68 | stencil, stencilFunction, stencilOperation | def, pass | 276, 305, 303 | |
| 0xe7afc8 | fog (GetName 0xad96e0 folded with the lighting parser's fog) | def, pass | 433 (+6 shared) | |
| 0xe7b078 / b0f0 | addSpecular, texCoordInterpolation | def, pass | 223, 309 | |
| 0xe7b0b0 | textureAddressing | def, smp | 333 | |
| 0xe7b134 / b1a4 | textureFilterHint, textureFilter (derives from the hint; Execute 0xad7870 shared) | smp | 581 + 12 | |
| 0xe7b1e0 / b224 | textureMipFilterHint, textureMipFilter (likewise; Execute 0xad7fa0) | smp | 581 + 12 | |
| 0xe7a29c / a2f8 | setDefinition, addParam | mdef | 91, 54 | |
| 0xe7a37c | renderTarget | def, pass | 1,603 | 0xaf6ec0 (89) |
| 0xe7a4a0 / a4e0 | renderClipSpaceRect, sendNotifyString | sh | 202, 213 | |
| 0xe7a520 / a650 | ffDepthOffset, nonStandardLight | pass | 232, 250 | |
| 0xe7a690 / a7bc / ab64 | textureTileAnimation, textureMatrixAnimation, textureTransformType | stg | 508, 1,254, 249 | |
| 0xe7a828 / a898 / a8dc / a93c | ffIdentityModelTransform, ffScaleModelTransform, ffLighting, ffPerVertexColor | pass (ffPVC also def) | 186, 263, 434, 415 | ffScale: 0xadc1a0 (178) |
| 0xe7a998 / a9dc / aa5c | ffTextureCoordsSource, ffMaterialCoef, ffTextureMatrix | stg | 216, 854, 1,232 | 0xadc1a0, 0xadc630 (342), 0xadc260 (223), 0xadc340 (202) |
| 0xe7aff8 / b264 | colorScalar, textureBlend | stg | 1,401, 613 | 0xadc1a0, 0xadc630; 0xadc410 (377) |
| 0xe7b2b4 | outputVertexFormat | pass | 196 | 0x2b36f0 (392) |
| 0xe7b334 / b384 | shaderFragment, bindShaderProgramConstants | shaderProgram's | 93, 1,307 | |
| 0xe7b7e8 | validateRenderShaderContext | def, sh | 845 | |
| 0xe7b914 / b954 / b98c / b9c8 / ba18 / ba58 | the six predicates (vertexFormat, flag, numLights, numPoseTransforms, numMorphTargets, viewerRenderType) | sh | 451, 280, 284, 310, 307, 309 | |
| 0xe7ba9c | supportedRenderShaderContexts | sh | 418 | 0x8248d0 (105) |
| 0xe7bb68 | stage (Block: SetContext 650, Execute 174, EndBlock 24; GetName shared r2) | pass | 848 | |
| 0xe7bd90 | materialAttribute (GetName 0x2df270 shared) | ma | 828 | |
| 0xe7be44 / be88 | materialAttributes, preCreate (Blocks) | mat | 274, 592 | preCreate: 0x36da50 (260), 0x36e190 (69), 0xace820 (242) |
| (hook-shaped) | sampler, shader, pass, texture, shaderSource: verified as RVA hooks; still cMaterialBlockCommand / cMaterialHookedCommand | | 0 new | |

Lane plan, leaves first (bytes are new bodies):
- **MATCMD-A (lane 261128g)**: the 18 render-state commands, the two filter bodies and their four classes, the
  device flag setter 0x18af30: about 6.4 KB.
- **MATCMD-B (lane 261129c, done)**: src/gz/MaterialShaderCommands.*, tests/gz_material_shader_commands.cpp; ten classes, 20 functions verified. 0x8248d0 is `_ftol3` (library), not open. The shader block's children: validateRenderShaderContext, the six predicates,
  supportedRenderShaderContexts (open 0x8248d0), sendNotifyString, renderClipSpaceRect: about 4.0 KB.
- **MATCMD-C (lane 261129d)**: the pass's fixed-function commands: ffDepthOffset, nonStandardLight, ffIdentity / ffScale
  model transform, ffLighting, ffPerVertexColor, outputVertexFormat (0x2b36f0 is the vector's growth: our std::vector),
  renderTarget, with ParseIndexedFloat 0xadc1a0 and EnumTable::TryLookup 0xaf6ec0 hooked: about 3.9 KB verified
  (src/gz/MaterialPassCommands.cpp, db/status/MaterialPassCommands.jsonl). MATCMD-D can call ParseIndexedFloat as ours.
  The test world (tests/gz_material_pass_commands.cpp) adds component, render target texture, texture manager, device
  enum and cached parser fakes, and plants all six name tables (0x10f69b4..0x10f6a08).
- **MATCMD-D (lane 261129f)**: the stage block (SetContext, Execute, EndBlock) and colorScalar, ffMatCoef (the
  keyword is "ffMatCoef"), ffTextureMatrix, textureBlend (with ParseTextureArgument 0xadc410), ffTextureCoordsSource,
  textureTransformType, textureTileAnimation, textureMatrixAnimation, and ParseIndexedFloat2 / Float3 / Color
  (0xadc260, 0xadc340, 0xadc630): 23 functions verified, none hooked (in effect through the pass block 0xadb220,
  which builds the stage block and the pass-level commands as ours; src/gz/MaterialStageCommands.cpp,
  db/status/MaterialStageCommands.jsonl). The sampler commands' RVA hooks (MaterialStateCommands) went: the stage
  block was the last game builder of them. The stage block's GetName 0xad9920 is folded with cStageIDCommand's (the
  product deck parser, vtable 0xe94d54), so it stays mapped. Still the game's: the stage block's texture child
  (0xe7a55c, hook-shaped, MATCMD-E). The textureBlend test points the image's RZMemory Malloc/Free and operator
  new/delete at the process heap, since the original builds an image cArguments.
- **MATCMD-E**: the material side: setDefinition, addParam, materialAttribute(s), preCreate (its three open callees),
  shaderFragment, bindShaderProgramConstants; then the five hook-shaped blocks moved onto the gzcmd bases (no new bytes)
  so MakeChild's game-vtable path can go: about 3.3 KB plus 0.6 KB of callees.
  Part 1 done, lane 261129e (src/gz/MaterialDefinitionCommands.*, 7 classes, 14 rows verified; db/status/
  MaterialDefinitionCommands.jsonl): the seven commands and blocks above, with their block-table entries on our classes.
  Not hooked: the attribute GetName (shared body 0x2df270).
  Part 2 done, lane 261129i (no new bytes): sampler, shader and pass now derive from cMaterialParserBlock, texture
  from cMaterialParserCommand, and shaderSource from cMaterialParserMetaCommand (gzcmd::cMetaCommandT, which keeps
  state - 4). Every material block builds its children with NewChild, and cMaterialBlockCommand,
  cMaterialHookedCommand and cMaterialMetaCommand are gone. The 18 hooks no longer reached are dropped; their rows are
  in effect through cMaterialParser::Initialise. Names settled: cTextureBlendState is the device's stage order (+0xc
  result, +0xd colour op, +0xe/f/10 colour arguments 1/2/0, +0x11 alpha op, +0x12/13/14 alpha arguments 1/2/0, from
  cDeviceStateDXValidate's checks of engine stages 0, 4 and 8). cFFMaterial +8 is ambient and +0x18 diffuse (the
  D3DMATERIAL9 copy), so cAttributeFFMaterial slots 14/15 are SetAmbient(Alpha) and 16/17 (0xac6230/0xac6250)
  SetDiffuse(Alpha). The other names: cIApplyColorScalarRadiance slot 14 SetLightRadiance; ParserFace slots 37/38
  EvalColorRGBA/EvalColorARGB; and the cMaterialParser fields mDefaultMaterial (+0x1b8), mDefinitionGroup (+0x1d4),
  mVerboseValidation (+0x268), mInStage (+0x26b) and mShaderProgramDebugging (+0x272). The tests' process-heap
  redirect is one helper, ProcessHeapRedirect in tests/gz_material_commands.h. Still open: the lighting parser's
  blocks still use MakeChild with game vtables, so MakeChild's game-vtable path stays.

SG-OPTGEOM lane 261127k (about 9.5 KB verified; db/status/cOptimizedGeometryBuilder.jsonl):
- **cOptimizedGeometryBuilder** as a class on cGeometryBuilder (factory 0xa93ee0 the only hook), the vertex-cache
  optimisers 0xc62a60 / 0xc62a80 / 0xc62b10 and the cGeometryNode helpers 0xa3d110, 0xa3db00, 0xa3e200 (0xa93e40, 11 B, left
  unrecorded: reached only from Build's unwind funclet, which callers.py cannot tie to Build's hook).
  Notes: scenegraph/gz-viewer-geometry.md, "cOptimizedGeometryBuilder and the vertex-cache optimisers (lane 261127k)".

SG-ALPHA lane 261127p (9,676 B verified; db/status/cAlphaSortBuilder.jsonl):
- **cAlphaSortBuilder** as a class on cGeometryBuilder (factory 0xa92550 the only hook): the name table, persistence,
  Build, and the static back-to-front sort helpers Dependencies, Classify, Combine, SortGroup and EraseColumns. The
  std::map helpers in the range are library code, with no entries. Two ORIGINAL-BUGs (an empty group's pair loop wraps;
  Build asks for positions with the place in the linkage's list as an element number). The builder test fakes are now
  shared in tests/sg_geometry_builder_fixture.h. Notes: scenegraph/gz-viewer-geometry.md, "cAlphaSortBuilder (lane
  261127p)".

SG-ROOF-VIEW lane 261126ad (6,040 B verified; the live rows of SG-LOT and SG-VIEWER):
- **Roof triangles** (3,579 B; src/sg/RoofTriangles.*, tests/sg_roof_triangles.cpp and sg_roof_triangles_hipped.cpp):
  the four mansard constructors and the hipped family's slots 4 (shared_vf_413ef0), 16 (half-hipped 0x414690, mansard
  0x414720), 17 (0x414df0, shared_vf_414e20), 18 and 19 (one per layout). The shared bodies are hooked under the
  single-family rule (docs/verification.md row 29): only roof-triangle vtables hold them.
- **cExplicitShearBoundNode** (1,332 B; src/sg/cExplicitShearBoundNode.*, tests/sg_explicit_shear_bound_node.cpp): an
  explicit-bound node with a shear at +0x70 (vtables 0xdbfc54 / 0xdbfd9c), built by the fence manager 0x305b60. The
  constructor, destructor, deleting destructor and the two frame helpers are hooked; slots 71-75 and 80 are in effect
  through the constructor and destructor. It needed **FrameMath::UnscaledMatrix 0x19ce20** and **FromMatrix4
  0x19bdc0** (323 B, src/compgeom/Frames.cpp, CompGeomFrames_UnscaledAndFromMatrix4).
- **The light-ref registry 0xa633d0** with its holder 0xa606d0 folded in (806 B;
  cLightRefNodeBehaviorTraits::RegistryFor, tests/sg_light_ref_registry.cpp). SGBehaviorCopies' LightRefRegistryFor
  calls ours.
- Dead, no code: cViewerRefNodeImpl 0xa63860-0xa69bf0, cSkinExtension 0xa96930-0xa96f60, cAnimatedTextureMatrix
  0xac23a0, cLotImposterDisplay, cLotSkirt, cMergedGeometryNode, the composition-tree postorder rows.
- Left: 0x297ad0 belongs with cTerrain. 0x299470, 0x256120, 0xa350a0 and 0xa35300 are STL-shaped template code.
  (cTagExtension and cFindAttributeNodesTraversal: done, lane 261226h, below.)
- Mutants: own lists 15/15 (shear and frames), 5/6 (registry; the survivor equivalent), 21/21 (roof); mutgen 40 of 55
  killed, every survivor equivalent (array sizes, independent statement swaps, ties between equal non-NaN spans).
  The pilot's new opt-in Cfg::kTiedHits plants slot 75 ties (hit == t).

CAM-MOUSE lane 261127d (7,088 B verified; cTSCameraMouseController and the live CAM-REST rows that fit a camera lane):
- **cTSCameraMouseController** (5,335 B verified, 21 bodies; src/sg/cTSCameraMouseController.*, tests/sg_camera_mouse.cpp
  and sg_camera_mouse_registry.cpp): the mouse orbit camera as a real class over cTSCameraGenericController (faces +0xe0
  behaviour, +0xe8 generic, +0xf4 message, +0xf8 template; 0x104 bytes), the named interface the Maya camera derives
  from. RegisterEvents 0xcbf730 (489 B) stays `reimplemented`: the harness cannot run the original (operator new and the
  generic holder's function-local static). Slotaudit 0 unaccounted.
- **cTSCameraSmoothQuat::Step 0x98bca0** (412 B; src/sg/cTSCameraSmoothValue.cpp, SG_CameraSmoothValue_Quat): the
  point's step four-wide; the first-person camera's StepSmoothers calls ours.
- **nGZCompGeom::LookMatrix 0x1a50c0** (1,341 B; src/compgeom/LookMatrix.*, CompGeom_LookMatrix): the look-at rotation
  (columns side, forward, up; an up within 0.999 of the direction swaps for a coordinate-plane perpendicular). The
  camera-man controller's Drive and the Sims 1 motion's ComputePose call ours.
- Left for others: cTSCameraAnimatedController (0xcc1fa0, 0xcc2220 and its generic destructor 0xb46130) is a class of
  its own; the generic template base constructor 0xb458e0 goes with CAM-MAYA (only the Maya constructor 0xcc12b0
  reaches it, and the standalone shape builds it with its most-derived class); 0x357e00 belongs with
  cTSCustomContentSupport, 0x1d4b10 with shared-utilities (cTSBehavior::DumpSourceTrees). 0xb465a0, 0xb42b50 and
  0xb43150 are STL instances. Dead: 0xb46210, 0xb4dc20, 0xb42bf0, 0x358130, 0xb4e2b0, 0x3592bc.
- Mutants: mouse 42 of 52 killed (all 12 own), every survivor equivalent; Quat and LookMatrix 31 of 43 killed, every survivor
  equivalent (independent stores and declarations, NaN orders the branch cannot reach, a max of equal magnitudes).

CAM-MAYA lane 261127g (4,365 B verified; cTSCameraMayaController, cTSCameraAnimatedController and the generic parts):
- **cTSCameraMayaController** (3,121 B verified, 11 bodies; src/sg/cTSCameraMayaController.*, tests/sg_camera_maya.cpp
  and sg_camera_maya_registry.cpp): the Maya-style camera over cTSCameraMouseController. RegisterEvents 0xcc1070
  (236 B) stays `reimplemented` for the same reason as the mouse one (operator new and the holder's function-local
  static); sg_camera_maya_registry compares the registry it leaves against the original's RegistryFor fed the same
  records. Slotaudit 0 unaccounted.
- **cTSCameraAnimatedController** (910 B verified, 7 entries; src/sg/cTSCameraAnimatedController.*,
  tests/sg_camera_animated.cpp): 0x84 bytes over cTSCameraGenericController (faces +0x5c behaviour, +0x64 generic, +0x70
  message, +0x74 template; the cITSCameraAnimatedController vbptr +0x80, iid 0xad374e09). Its Update slot 0xcc2372 is a
  vtordisp thunk to a jump to the generic Update: verified unhooked (compiler-made thunks only in our vtables). Slotaudit
  0 unaccounted.
- **Through callers:** the generic part's destructor 0xb46130 (206 B; open references in the dead 0xb46210 and 0xb4e2b0,
  and the unwind funclet 0xd7a965 of the hooked Sims 1 constructor, listed as handled) and the template base constructor
  0xb458e0 (128 B; all 12 references in hooked constructors). Their part mutants (manager release, name destruct, id
  set and parameter map leaked, template count) run with mutate.py --force-filter, since member code has no entry.
  The lifetime test counts the allocator service's (0x10c95d4) allocations and frees (ServiceCalls), which the
  DeleteRecorder does not see: the parameter map's nodes go through it.
- Narrowings: the factories' null-allocation exit (the harness allocator never fails); EnableMessages' unchecked
  settings call (ORIGINAL-BUG) not run with a null settings service (the game always registers it).
- Dead (nothing written): 0xcc1bb0, 0xcc2200, 0xcc2390, 0xb46210, 0xb4dc20, 0xb42bf0, 0x358130, 0xb4e2b0, 0x3592bc.
- Mutants: Maya 55 (17 own + 38 generated), 48 killed, survivors the RegisterEvents pair, the test-only reset helper,
  the null allocation and two equivalent swaps; Animated 28 (13 own + 15 generated, 5 did not build), all killed but the
  null allocation and an equivalent *out/AddRef swap; the 5 part mutants all killed.

SG-SNOW lane 261127m (12,132 B verified, 22 bodies; new status group cLightSnowGeometryNode):
- **nTSSG::cLightSnowGeometryNode** (0x16c bytes; src/sg/cLightSnowGeometryNode.{h,cpp}, cLightSnowGeometryBuild.cpp;
  tests/sg_light_snow_node.cpp, sg_light_snow_build.cpp, fixture sg_light_snow_fixture.h): the snow and light-map ground
  overlay, a cGeometryNode with faces cILightSnowGeometryNode +0x15c (iid 0xb230f329) and cISGResource +0x164. Generate
  (interface slot 6) builds the ground grid, the outdoor snow tiles (or floor tiles) into groups keyed by the light
  map's floor slot, and the ground index lists; BuildElements makes one element per group, MakeDeviceBuffers the
  hardware buffers (catches `char *` and resets). Render/Begin draw the software path; the hardware path delegates to
  cGeometryNode, and nothing in the class clears mSoftware, so it is tested only as far as the delegation.
- Not hooked: Read (shared_vf_2ef8a0) and IsSupported (shared_vf_320720), shared bodies; 7 STL bodies in the range.
  Slotaudit 0 unaccounted. Three slot calls go through RawSlot with `// receiver:` comments arity.py checks (all ok):
  cIWorldOutsideSupport slot 10, cPartitionManager slot 79, cTSSGSystem slot 48 (the light-map manager).
- Narrowings: Generate's levels stay small (a level near INT_MAX never ends in TileBoxIterator 0x7f0fc0, original and
  ours alike); the ground cells BuildGround never writes keep the fill vertex, whose v has three junk bytes in the
  original (ORIGINAL-BUG), so only v's low byte is compared there (lsfx::GroundJunk; the unmasked test, kept under
  `#if 0`, fails on them: seeds 0-2 orig 0x15291300/0x17132700/0x15291500 vs ours 0).
- Mutants: 67 (36 generated + 31 own), 59 killed; the 8 survivors are equivalent (array sizes L101/L266/L296,
  independent stores L162/L159, the *out/AddRef swap, a declaration order) or in IsSupported (L121), which is not
  hooked. Rebuild's ReleaseElementResources call survived at first: the device test now holds +0xc4 and the ready byte
  (seen with no groups, where nothing remakes them).

SG-POOL lane 261127t (4,320 B verified, 20 bodies; new status group cTSCommonPoolWater; class doc
scenegraph/pool-water.md):
- **cTSCommonPoolWater** (0x60 bytes; src/sg/cTSCommonPoolWater.{h,cpp}, tests/sg_pool_water.cpp): the pool's wave
  simulation, a COM object (class 0x4c181525, iid 0x4c18151d) with a message-target face at +4 (iid 0x452294aa) that
  turns the splash message 0x4c8edbe5 into Disturb. Two cHeightField grids (0x24 bytes, refcounted, a float vector)
  run a damped wave equation in fixed 1/30 s steps until the energy falls under the rest threshold; Build makes the
  node, two shapes and the mode's geometry (modes 0..9). cHeightField's three bodies are in the same group.
- Hooks: the factory Create 0xcbd760 and the constructor 0xcbb810; the other 18 bodies are in effect through callers
  (callers.py v1, nothing else reaches them). Not hooked: SetMode, GetNode and AddRef (under 5 bytes or shared),
  the +4 thunks 0xcbd91d/0xcbd945, shared_vf_1f4daf. Slotaudit 0 own slots, 0 unaccounted; every slot call goes
  through a named interface (no RawSlot).
- Tests: PoolWater_Construct (60 seeds), PoolWater_Slots (300 seeds x 48 random calls through both faces, model rules,
  the last Release inside a DeleteRecorder, fake refcounts compared), PoolWater_Step (200 seeds, Step and Advance).
  The makers 0xcbc4d0/0xcbc800/0xcbc120 (cPoolWaterGeometryNode, still game code; Build's original_calls) are patched
  over in the image for both sides; the framework 0x1ae18d, Sprintf, the rect mesh 0xaf09e0 and the subscription
  walks 0x1c0458/0x1c081e are stood in on both.
- Narrowings: DoMessage with a matching type but no standard face is not run (the original calls through the null);
  the framework never fails and nothing throws; Disturb radius stays at most 12 and centres near the field (beyond
  what splashes reach); Build/Disturb/Step are only called in the orders the model allows (fields exist).
- Mutants: 62 (22 aimed + 40 generated), 52 killed. Survivors: 9 equivalent (mEnabled is never cleared and mUnused38
  never read, so Update's enabled test and ResetFields' zeroing change nothing; `<= 1 ? 1` vs `< 1 ? 1` and
  `< maxX` vs `<= maxX` give the same value; five swaps of independent stores or releases L61/L111/L125/L329/L339)
  and the splash radius /101 (L273): the test now sends radii just over a whole number, and the rerun kills it.
- Left: **cPoolWaterGeometryNode** (5,675 B: makers 0xcbc120 942, 0xcbc4d0 810, 0xcbc800 1,496; Render 0xcbda00 420,
  WriteGridHeights 0xcbcde0 644, WriteLatticeHeights 0xcbd070 1,260, dtor 0xcbb9f0 95, thunk 0xcbb96d). A cGeometryNode
  with the virtual base cISGResource at +0x138; it needs a geometry-node fixture (the SG-SNOW one is the nearest).

SG-POOL lane 261127x (5,667 B verified, 7 bodies; new status group cPoolWaterGeometryNode; class doc
scenegraph/pool-water.md):
- **cPoolWaterGeometryNode** (0x13c bytes; src/sg/cPoolWaterGeometryNode.{h,cpp}, tests/sg_pool_water_node.cpp):
  makers MakeGrid 0xcbc4d0 and MakeLattice 0xcbc800 (the constructor inline in both), the free MakePoolWaterLayers
  0xcbc120, Render 0xcbda00 (render face slot 8), WriteGridHeights 0xcbcde0, WriteLatticeHeights 0xcbd070, the deleting
  destructor 0xcbb9f0 (the +0x14 face's thunk 0xcbb96d counted once). All 7 hooked; cTSCommonPoolWater::Build now
  calls ours (its original_calls gone). The original's RTTI is global-namespace `cPoolWaterGeometryNode`; ours is
  nTSSG's (a coordinator choice whether to rename). Slotaudit: 3 own slots, 0 unaccounted.
- Tests: SG_PoolWaterNode_Writers (480 seeds), _Makers (grid and lattice, 200 seeds each, 4 destructor paths, roles of
  every vtable), _Render (480 seeds through the hook entries; tests/sg_render_world_fx.h is the render world fixture,
  also used by sg_light_snow_fixture.h), _Layers (320 seeds). Framework 0x1ae18d and Sprintf 0x1ad6f7 stood in.
- Narrowings: field sizes 0-5 and render counts within the 0x1000 test buffer (the writers' work is per vertex, so
  larger sizes add nothing); the framework never fails.
- Mutants: 30 aimed, 29 killed; the survivor (the clamp's `<` to `<=`) is equivalent.
  Once it lands, Build's original_calls go away.

SG-LIGHTMGR lane 261126w (1,259 B verified):
- **cLightMapManager::BlendPixels 0xb3c6c0** (230 B, the MMX blend; src/sg/cLightMapManager.cpp, test
  SG_LightMapManagerBlendPixels). BlendImage 0x2c7570 calls ours and has no original_calls left.
- **cSkySample** default constructor 0x2cb050 and copy 0x2cae70, **cPortalRecord** copy 0x2cacb0
  (db/status/cLightingManager.jsonl; tests/sg_lighting_samples.cpp). Our vectors run our special members; the record
  padding is not compared (an output the original does not determine).
- Not rows: the vector, uninitialized-copy, destroy-range, _Tidy and unordered_map instances in 0x2c4000-0x2e5000
  (0x2c9060-0x2ca510, 0x2c44c0, 0x2c4690, 0x2e5750) and the parser-state STL rows 0xb3c9d0, 0xb3cb90, 0xb3cc00,
  0xb3cd00 are library-shaped and reached only from dead instances or ours. 0x2ca640 (cPortalLight's copy) is left for
  SG-SHADOW: cDiffusionManager's 0x3c3cf0 still calls it.

TS-SYS-ORPH lane 261126aa (12 bodies, 3,004 B verified, db/status/cTSSGSystem.jsonl):
- **cTSSGSystem** ReparseChangedFiles 0x24ab50, RunSceneFiles 0x24bdd0, ResetScenePartition 0x248cd0,
  RefreshWorldSize 0x254eb0; the free helpers AcquireAnimSystemRef 0x20dc47, GetCachedAnimSystem 0x20dd94 (placed in
  cTSSGSystemLifecycle.cpp; the RETRO lane may move them), RemoveEffectsExtension 0xb3c2b0, ExecuteCheatCommand
  0x24a1e0 (catches cIGZExceptionBase only), SendStandardMessage 0x254bd0, RefreshNhoodShaders 0x24b870, and the
  procedural animation builders BuildClockAnimation 0x3a27f0 / BuildPlatformAnimation 0x3a25e0. Tests:
  tests/sg_tssg_system_{init,anim_getter,remove_effects,load_helpers,refresh_nhood_shaders,anim_builders}.cpp.
- Still the game's: the framework getters 0x1ad812, 0x1ad827, 0x20db69, 0x20deb5, 0xb39640; 0x3a18b0 (559 B, needs
  the cheat class vtables), 0x253f80 (1,117 B), 0x252490 (3,109 B).
- Dead (no rows): the cinematic vector helpers 0x245720, 0x245a60, 0x245f00 (our std::vector replaces them).

SG-FLOOR-MAT lane 261127h (the live rows of the old SG-SHADOW, SG-MATMGR, SG-SHAPE and SG-DISPLAY clusters):
- **cTSConfigMaterialSettings** (3,398 B; db/status/cTSConfigMaterialSettings.jsonl), committed first.
- **The material parser's device queries**: now part of the 14 functions in `src/sg/MaterialParserFunctions.*` (lane
  261128e, below). The two cap queries' GetName 0xad97b0 / 0xad97c0 are folded with anonymous-namespace copies
  (vtables 0xeb7a38, 0xeb7a0c, from live code at 0xcb9200) and stay the game's. The cap tables 0x10f6b70 / 0x10f6b64
  are built at start-up; the test plants them.
- **nGZCommandParser::EnumTable::LookupToken 0xaf6e60** (src/gz/CommandParser.cpp): hooked; 0xacf730 and 0xacfab0 still
  call the original.
- **ThrowIfNullTexture 0xace6b0 / ThrowIfNullReleasing 0xace750** (src/gz/MaterialCommandThrowers.*): ThrowIfNull's
  twins with their own 2 KB buffers; the format-as-message bug reproduced (`ORIGINAL-BUG`), test narrowed to the frame
  words both sides determine (written in tests/sg_material_command_throwers.cpp).
- **cFrameCache::Create 0xaa0e60** hooked, its constructor 0xa9d8b0 in effect through it (tests/sg_frame_cache_create.cpp).
- **The handle iterators' Next 0xacc480** (shared_vf, 37 B) hooked through an adapter under the single-family audit
  (material, texture and string handle iterators, all built by our code; tests/sg_handle_iterator_next.cpp).
- Library, not rows: 0x3c3b90 (_Tree::_Copy), 0xa5af90 (vector _Resize_reallocate), and cDiffusionManager's
  vector<cPortalLight>::resize 0x3c6680 with its 0x3c3cf0 / 0x3c40a0 and the deallocate helpers 0x2e5910 / 0x2e5990
  (library-matches candidates). 0x3c6680 is still called by the original 0x3c5050 (verified, not hooked).
- 0xa5c090 is ShapePart's destructor (src/sg/cShape.h): UNKNOWN, reached only from never-running code and unwind funclets.

cObject class lane 261126ab (7 bodies, 1,456 B verified, db/status/cObject.jsonl):
- **nTSSG::cObject** declared (src/sg/cObjectClass.{h,cpp}) with its vtables ours; constructor, both destructors,
  Create, QueryInterface, GetTypeInfo, ReadState hooked and verified. Details and the remaining conversion (the nine
  Bodies structs into members, cObjectMembers into the class, the template base's 0x256e10 / 0x257690): "cObject
  class (lane 261126ab)" below. slotaudit cObject: 0 unaccounted.

CAM-FX lane 261126i (about 6.1 KB verified):
- **cTSCameraEffect** (db/status/cTSCameraEffect.jsonl, 17 rows, 5.8 KB; src/ts/cTSCameraEffect.h,
  tests/ts_camera_effect.cpp). The factory 0xc08b90 is hooked, and cTSCameraDescription::CreateEffect calls ours.
  Shake, ApplyCamera and ApplyViewerTexture are members. IsConstantZero 0xc082a0 and YawOf 0xc082d0 are free
  functions in the cpp. The owner is a cITSEffectsManager (slots 43 GetCamera and 44 GetDebugValue). Three
  ORIGINAL-BUGs are in the source: no null check on the common system; Start holds a kept controller through a null
  manager; a table other than 0 or 1 shakes by the viewer pointer's bits.
- **EulerAnglesToQuaternion 0x1a72c0** (db/status/CompGeomMatrix4.jsonl) is verified too, and its callers call ours.
- With cCameraEffectsSupport (52 rows verified earlier) this closes the row; the base's deleting
  destructor 0x360610, which no live object carries, is verified through our base vtable (lane 261226zzf).

SG-MATDEF lane 261126v (about 1.0 KB verified; the rest of the cluster was library code):
- **cShaderDynamicRectPreRenderStrategy** (src/sg/cShaderDynamicRectPreRenderStrategy.*, db/status/
  cShaderDynamicRectPreRenderStrategy.jsonl, 14 verified rows plus cShaderInit's id 0xaa8300;
  tests/sg_dynamic_rect_strategy.cpp). It is a real class
  on cShaderComponentT, and its factory 0xaa8b30 is hooked. MapFrame keeps an ORIGINAL-BUG: the identity placement
  points into its own stack frame. The cShaderComponentT stub 0xaa8950 stays `mapped`, because nothing reaches it.
- **The director's class-id statics** (6 B each, in effect through the director's constructor 0xa33bf0):
  - cShaderInit 0xaa8300
  - cMaterialAttributes 0xaaa420
  - cTextureImage 0xab4eb0 (cube) and 0xab4ee0 (texture)
  - cProceduralTexture 0xab4ec0
  - cRenderTargetTexture 0xab4ed0
- **Everything else in 0xaa8000-0xab5000 plus 0x37f110 is STL instantiations.** These are cMaterialAttributes'
  vector of {std::string, u32, std::vector<char>} (sort, equal_range), cMaterialDefinition's two lists of cell pairs
  (sort, equal_range, insert, erase) and cImageData's std::vector<ImageEntry> and std::deque<LevelRef>. None of it
  runs any more: every caller is ours, and ours uses the toolchain's STL. Scratch probes matched 20 of the bodies
  exactly. The names are in Ghidra under lane 261126v, and the probe sources are in notes/feedback/261126v.md for
  tools/stlprobe.
- **0x37f110** (_Uninitialized_copy of the cell pair) is still reached through 0x37ebc0, which is outside this
  cluster and not done.
- **cImageData's deleting destructor 0xab0180** is reached only through the thunk 0xab0170 in the secondary vtable
  0xe765a4, which no live object carries. Ours is the compiler's.

SG-LIGHT lane 261124l (about 7.7 KB verified):
- **cPointLight** (db/status/cPointLight.jsonl, 42 rows, 3.0 KB). The game's bodies are in effect through callers. This closes the "Left" item in the cPointLight section (Lights, `scenegraph/gz-nodes.md`).
- **cApplyUserLightState** (src/sg/cApplyUserLightState.*, 13 rows, 2.6 KB). A real class on cShaderComponentT / cShaderControllerT. The constructor 0x3a4060 is hooked.
- **cBlurredRenderTarget** (src/sg/cBlurredRenderTarget.*, 10 rows, 2.1 KB). A real class. The constructor 0x3c9ed0 is hooked, and the slots rest on the cShadow_Create trap. DrawBlurToTexture 0x3ca190 and DrawBlurToTarget 0x3ca030 are ours. cShadow and cShadowManager call ours directly.
- **cAnimatedTextureMatrix::SetTarget** (shared_vf_ac6300, 17 B). A folded body, verified without a hook in db/status/SGShaderAttributes.jsonl.

Left:
- **cLightingStateCommand's slot 12** (shared_vf_b3d840, 32 B, the 0x4c-byte deleting destructor). It is shared with cTimelineCommand, and our command objects still carry the image's vtable 0xe8492c. It can only be verified once LightingCommands builds its own vtable.
- **The bump strategy** (done since by lane 261124r, below; kept for the record) (anonymous namespace 0x38c7a7fe, vtable 0xe8bb58, 0x58 bytes, image at +0x54). Our factories still build it inline with the image's vtable (CompositedTextureFactories.cpp, kBumpStrategyVTable). The bodies are named in Ghidra:
  - InitImage 0xbac910
  - StartComposite 0xbacd40
  - BlendLayer 0xbaa700, 1,174 B: a mask-weighted blend toward the layer's normals; a height-map layer is first made into a normal map through image manip slot 13.
  - WriteSurface 0xbaaff0
  - helpers 0xbaaf20, 0xbad530 (shared with the spec-mask strategy's 0xbacf30), 0xbad5f0 and 0x14c4b0

  Slot 6 0xbaa650 is folded with the spec-mask strategy (0xe8bb24), and slot 10 0x148260 is a shared return-true. It needs a lane of its own, about 2.3 KB with the helpers, together with the spec-mask strategy: the fakes are an image with levels, A8 and X8R8G8B8 image surfaces with locks, image manip slots 4 and 13, and the pixel formats manager.
- **cProjectiveTextureLight** (done since by lane 261124r, below; kept for the record) (cLightT<cILight,0xbb8> with virtual bases, vtables 0xdbdb7c / 0xdbdbc0). Its constructor 0x3a40d0 (529 B, "ShadowLight_Construct") is still a stand-in in tests/sg_shadow_manager_life.cpp. Slot 13 0x3a6250 calls 0x3aca30 / 0x3acb00 / 0x3acbe0 (681 B together). It is a whole class with virtual bases, so it needs its own lane.

SG-LIGHT lane 261124r:
- **cBumpMapCompositedTextureUpdateStrategy and cSpecMaskCompositedTextureUpdateStrategy** (src/sg/cBumpMapCompositedTextureUpdateStrategy.*, db/status/cBumpMapCompositedTextureUpdateStrategy.jsonl, 11 rows, verified; test tests/sg_bump_spec_composited_strategy.cpp, fakes shared with the diffuse strategy in tests/sg_diffuse_composited_fixture.h). They are real classes on cCompositedTextureUpdateStrategy, and the factories build ours (kBumpStrategyVTable is gone). Their slots are hooked. The folded slot 6 0xbaa650 is hooked under the single-family audit: the two vtables are its only references.
- **cProjectiveTextureLight** (src/sg/cProjectiveTextureLight.*, db/status/cProjectiveTextureLight.jsonl, 19 rows, verified; tests tests/sg_projective_texture_light.cpp). It is a real class on our nGZSceneGraph::cShadeLightLevel (the cLightT<cILight,3000> level) and its virtual base. The constructor 0x3a40d0 is hooked, and cShadowManager::MakeStaticShadow and Clone call ours. Everything else is in effect through callers, resting on the cShadowManager_Create trap: SetTransform, SetTexture, SetRenderTarget, Clone, the destructors, the remaps and the eight vtordisp thunks of the virtual base.
- Left: the 3000-level bodies shared with nTSSG::cUserLight (0x3a3f20, 0x3a4380, 0x3a64f0, 0x3a65e0, 0x3a5f40 / 0x3a5f50) wait for cUserLight's lane. GetLightType 0x3a64c0 is shared_vf (two unrelated classes), so it is exercised by the test but has no row. (Done since by lane 261125d, below.)

SG-LIGHT lane 261125d:
- **nTSSG::cUserLight** (src/sg/cUserLight.*, db/status/cUserLight.jsonl, 22 rows, verified; test tests/sg_user_light.cpp). It is a real class on nGZSceneGraph::cShadeLightLevel, 0x68 bytes: kind +0x4c (default 7), a has-blend flag +0x50 and a cAlphaBlendState +0x54. Its own slots are SetKind 13 (folded shared_vf_3a6450, no row) and SetBlendState 14. The constructor 0x3a42f0 is hooked at its C name, and cTSSGSystemShaders::NewUserLight and Clone call ours. Everything else is in effect through callers. Its own bodies come to 446 B: the constructor, destructor, two deleting destructors, SetBlendState, Clone and five vtordisp thunks. The classinfo count of 80 functions / 68 to do counted the folded slots shared with every light. Its slot 36 (GetLightType) is shared_vf_15e550, not 0x3a64c0.
- The cLightT<cILight, 3000> level is done with it: 0x3a3f20, 0x3a4380, 0x3a4570, 0x3a452f, 0x3a64f0, 0x3a65e0, 0x3a64c6 and 0x3a65bb. The level's own bodies are tested with AsLevel, as for the 4000 level. The strengths 0x3a5f40 / 0x3a5f50 pass the single-family audit: every holder is a cLightT<*, 3000> instantiation or a class on one, all ours. They need no hook. The light copy 0x3a57a0 is done too. The level's bodies come to 528 B, and 0x3a57a0 to 47 B.

CAM-MODES-B / TS-SYS lane 261126n (3,266 B verified):
- **nTSSG::cConfigParserState** (src/sg/cConfigParserState.*, db/status/cConfigParserState.jsonl, 69 rows, 2,677 B, verified;
  test tests/sg_config_parser_state.cpp). Hand-built like cLightRigAndCameraParserState (cBaseParser as a virtual base, our
  own vtables and vbtables), with the four preload commands. The face's vtordisp thunks are hooked to ours: the 11-byte
  shifted ones go through `ShiftedVtordispThunk<0x34, adapter>` (src/gz/cParserThunks.h). The thunks 0x3a1d7a and 0x3a25cc jump into folded bodies,
  which stay unhooked. cTSSGSystem::CreateManagers builds ours.
- **cTSCameraParserState::Def's destructor** 0xb438f0 (589 B, verified, CameraParser_DefDestroy). Its float vectors and
  parameter map free through the allocator service (slot 4 of the cell 0x10c95d4), which a heap recorder doesn't see: the
  test logs that slot. The brief's other camera callees, 0xb42b50, 0x357e00, 0xb42bf0 and 0xb43150, are library code (STL
  range destroy, the map's erase, vector helpers): they are left to the STL and not hooked.
- **cTSWinSceneGraphPIP** (15 functions, 1,494 B, mapped; tentative names in Ghidra, no status rows yet, since a status
  entry needs src and test): its base cGZWin is not ours, so it is not written on a stand-in base and waits for cGZWin's
  lane. Layout and function table: [scenegraph/ts-win-pip.md](scenegraph/ts-win-pip.md).

SG-SCENE lane 261123j (src/sg/cSceneManager.*, db/status/cSceneManager.jsonl, test sg_scene_manager_lifecycle):
cSceneManager is a real class with the game's 34-slot table shape; only the factory 0x2be660 is hooked, every other
body is in effect through callers (no caller of the slots reaches the original once the object is ours). Slot 14's
body 0x2bfcb0 is shared (sets byte +0x28 on several classes), not this class's.

SG-SCENE lane 261126c (test sg_scene_manager_update_stats): UpdateStats 0x2be9e0 (slot 15, 4,129 B) is ours and
verified, so the whole class is done. Once a frame it times the frame (ring +0x4e0, samples while sampling) and writes
the debug display's lines 1-9, joined into line 10. The gates (render statistics service, testing cheats, Esper service)
are thread-safe statics read once per run; our class statics stand in for them, and the test resets both sides'. The
render statistics service (slot 44, a counter by name) and the Esper service (slots 25 / 30 / 31) have no class in the
image that answers them, so those branches are beyond what the game reaches; the test covers them anyway against fakes.
Original callees left: the cached debug display getter 0x9c5afa, cRZProcessMemoryInfo 0x1bbf19 / 0x1bc1d2 / 0x1bc274 /
0x1bc1bd and cRZStopwatch::Restart 0x1c95ec. Two original bugs are kept: the globals singleton and the common system
service are used without a null check. A third is not reproduced: with the render service, the original copies two
never-written stack words into the cache counts; ours zeroes them. Narrowing: with the render service and cheats both
on, line 5's cache hit rate depends on those stack words, so the test does not compare it; the test proves the point by
running the original over a 0x00 stack and a 0x11 stack and failing unless the hit rate differs. The test pitfalls: MSVC
32-byte-aligns vectors of 4 KB and up (the sample vector), so the block delete receives is begin[-1], not begin; and the
test's own event log must be reserved up front, or its reallocations land inside the window where deletes are logged.
`src/gz/cDeviceResourceManagerDX.h` line 19 says nothing in the image calls GetResources (slot 9); UpdateStats does.

CAM-SIMS1 lane A, 261123q (src/sg/cTSCameraSmoothSims1Controller.*, db/status/cTSCameraSmoothSims1Controller.jsonl,
tests sg_camera_sims1_slots / _adapters / _lifetime / _registry): the class whole (0x47c bytes, seven faces: own +0,
target +0x58, behaviour +0x44c, generic +0x454, message 2 +0x460, template +0x464, settings +0x474; the generic and
settings faces are not IUnknown-shaped, their slots 0-2 are their own). 50 bodies verified: object, lifetime, QI, the
messages, the 15-entry event registry, the own small slots and the whole settings face. Still forwarded (lane B): the
per-frame Update 0xb4c1b0, OnQuery 0xb48110, the message-2 handler 0xb46fd0, the bookmarks 0xb4a920 / 0xb4a760, Init /
Reset / CopyParams / EnableMessages / RegisterBindings and the remaining slots (the status entries' original_calls).
The derived nTSSG cameras (cCameraLive, cCameraBuild, cCameraNeighborhood) reference the hooked own slots from their
vtables (same family). The registry holder 0xb455d0 is now reached only through the hooked 0xb49e80 and is ready for
an in-effect-through-callers entry when trap_table.cpp is regenerated. ZoomSegment's clamp keeps a NaN fraction (two
equal levels at the zoom, `// ORIGINAL-BUG:`) and a -0 (an ascending pair): the clamp is "below 0 gives 0, above 1
gives 1", not a max/min that would drop them.

CAM-SIMS1 lane B, 261123u (src/sg/cTSCameraSmoothSims1Motion.cpp, tests/sg_camera_sims1_motion.cpp): the motion
bodies written and difftested: generic slots 0 Init, 7 Reset, 8 (place over a node's box), 10 SaveState, 11
LoadState; CaptureBookmark / RestoreBookmark, CopyStateFrom, ComputePose, StepPointByVelocity, SetPose and the
message-2 handler 0xb46fd0 (the follow motion's key messages; five ids go to OnQuery with a null or scalar event).
The forwarded slots' stand-ins (S1FX_FORWARDED in tests/sg_camera_fx.h) note their arguments; OnQuery's notes the
event's vtable and value. Init does not check the common system service, and SetPose calls SetType on the message
without a null check (`// ORIGINAL-BUG:` both). Left `mapped` (lane C, about 10 KB): Update 0xb4c1b0 (generic slot
9, with OnQuery 0xb48110), CopyParams 0xb4aef0 (generic 4, the ini values), RegisterBindings 0xb475b0 (generic 13, an
input device map), EnableMessages 0xb4ac70 (generic 5), Settings15 0xb495b0 (place from a viewer's transform).

CAM-SIMS1 lane C, 261124c (same files; tests sg_camera_sims1_slots, fixtures s1c in tests/sg_camera_fx.h): verified
CopyParams, EnableMessages, RegisterBindings and settings slot 15, now named PlaceFromViewer (a cIViewerRefNode: its
first view's position and orientation through slot 140, the field of view from slot 139's entry; QuaternionAngles
0x1a77c0 stays an original call). Generic slots 8 / 10 / 11 are named PlaceOnScene / SaveState / LoadState (the
generic controller's interface). PlaceFromViewer searches the levels without checking there are any and reads the
levels and pitch lists one past the level (past the end at the last), the pitch lists and curve B at it unchecked
(`// ORIGINAL-BUG:`); the test lends the five lists test-owned storage with drawn past-end entries for the call
(BorrowedLists). Still forwarded and `mapped`: Update 0xb4c1b0 (generic 9) and OnQuery 0xb48110 (behaviour 4, about
720 instructions), for a later lane; their stand-ins stay in S1FX_FORWARDED.

CAM-FP lane 261124i (src/sg/cTSCameraSmoothFirstPersonController.*, db/status/cTSCameraSmoothFirstPersonController.jsonl,
hook table of the same name, tests sg_camera_first_person_slots / _adapters / _registry): the class whole, hooked and
differentially tested. Five faces: own +0, message
target +0x60, generic +0x2d4, message 2 +0x2e0, template +0x2e4; size 0x2f0. Its four smoothers: rotation (a
cTSCameraSmoothQuat, src/sg/cTSCameraSmoothValue.h, Step 0x98bca0 still an original call), point, velocity (both
cTSCameraSmoothVec3) and field of view. 33 bodies hooked: constructor, lifetime, QI, OnEvent, OnQuery, the event
registry (15 records), own slots 16-31, both message handlers and the generic slots 0, 1, 4, 5, 7, 9, 10, 11. Not
hooked: own slot 33 0xb4ef70 (7 bytes, only our vtable reaches it), RegisterBindings / AdjustPoint (folded 0x300a0) and
generic slot 18 (shared_vf_a2264d). GetEventCount / GetEventAttribute are the template copy's (TSBehaviorCopies.cpp,
already verified; the class's own GetEventAttribute, reached only through our vtable, answers the FP copy's missing
record 0x107a778, an owned static). `// ORIGINAL-BUG:` EnableMessages asks the canvas for its rectangle without a null
check. (An earlier reading that RestoreBookmark takes pitch and heading both from the third Euler angle was wrong: the
pitch is the first angle, read before the cdecl arguments are popped.) The test (fixture `fpfx` after `s1fx` in
tests/sg_camera_fx.h: built through the image's constructor 0xb4df80, memory filled with 0xa5 since the constructor
leaves the bookmarks and most members unwritten) found and fixed in ours: the constructor zeroing members the original
leaves alone; StepTranslation / StepOrientation setting the generic pose even with their motion off (the original
only inside the active branch); SetHeading's clamp order (raise to -limit, then lower to the limit); SetLookOrientation's
sign test against the previous look (not the new one); the missing record. Narrowings (states the game never reaches;
listed in the test's header): the fov index inside the list wherever a body indexes it (a bookmark index in (-1, 0)
truncates to 0 and reads an empty list), EnableMessages(true) only with the canvas service, CopyParams' far list as
long as its near list, the window manager always present, QI's out not null for the FP iid. The FP copy's event-manager
cell 0x10fb424 must be set in the fixture. The OnQuery default mutant (its unknown-id answer) is equivalent: the
generic controller's OnQuery is shared_vf_1474a0, which answers false too. The test plants the smoothers mid-move, the
generic's orientation (+0x40) apart from the rotation's, and the heading / pitch limits (sometimes 0, none): without
these, SetOrientation outside StepOrientation's branch and SetPitch's zero tests went unseen. 32 bodies verified (56
mutants killed); the registry 0xb4f2a0 earlier. Left: cCameraFirstPersonController.

SG-SCENE lane 261123o (src/sg/cQueryStrategyManager.*, db/status/cQueryStrategyManager.jsonl, test
sg_query_strategy_manager): cQueryStrategyManager and its four strategy classes (cRayQueryNearerStrategy,
cRayQueryWallOrRoofOrVisibleFloorStrategy derived from it, cGroundOrHiddenFloorObjectQueryStrategy, cShadowViewerFilter)
are real classes; only the factory 0x2c1010 is hooked, everything else runs through our vtables. Lane IC's hooks on
the manager's QI, Release and deleting destructor went (ClassesRound3); their bodies moved to the class. The strategies'
Release shared_vf_2c1150 is folded with six unrelated classes (cWallCutawayManager, the TS startup and lot /
neighbourhood load and save controllers), so it is verified without a hook. The wall strategy's IsTileSunken 0x7e0470 (via 0x7e0430, the deck-foundation query cluster that WorldHeightQueries also calls)
is still the original's. The original's non-deleting destructors leave the nearer strategy's vtable in a wall
strategy; nothing in the game observes it (they are only reached from the deleting ones).
Left: cObjectModule (0x288ca0-0x28a700, about 5 KB, 0x44 bytes: cIObjectModule face +0x34 with 15 slots,
cIEdithObjectModuleAggregate face +0x3c with 10, virtual cIGZUnknown, a std::set of message ids, two object vectors;
DoMessage 0x289220 refreshes tile objects through the world DB and the scene-graph objects' slot 98). Scouted and
annotated (tentative where marked) but not started: it needs the world DB, the object manager and the COM director as
fakes, so it is a lane of its own (about 5 KB, one class). UpdateStats 0x2be9e0 is done (lane 261126c, above).

SG-SCENE lane 261123t (src/sg/cObjectModule.*, db/status/cObjectModule.jsonl, tests sg_object_module.cpp with fakes
in sg_object_module_fx.h): nTSSG::cObjectModule is a real class (primary table, cIEdithObjectModuleAggregate at +0x34,
cIObjectModule at +0x3c, virtual cIGZUnknown with vtordisps at +0x30 / +0x38). Only the creator 0x289680 and the
constructor 0x288ca0 are hooked; every other body is in effect through callers, and the vtordisp thunks in its tables
have entries without hooks. Not given entries: the shared thunks shared_vf_2891fd (GetModule, a 4-byte body),
shared_vf_28971f, shared_vf_2899ac and the shared AddRef 0x145260. Not this class's code, though it sits in the range:
0x288e10, 0x288e80, 0x288e90 (a library vector _Tidy), 0x28a630 and 0x28a660 (their callers are other classes').
Reproduced original bugs (ORIGINAL-BUG in the source): the floor change, the second floor change and the water change
use the message's data without checking it or its QueryInterface answer; Flush uses a node's object face unchecked;
AddTSObject uses a node the director could not make. The test's narrowings (demands beyond what the game ensures,
since the original would crash): the director always makes the node AddTSObject asks for; a floor or water change's
data always answers its iid; a node always answers its 0x1d517d52 face; the game mode object is present when a mode
message reads it; AddPending is never given null; an object's name is never null. Not compared: the tile arguments'
fourth word (the segments byte and padding), which ours writes as 0 and the original leaves as the stack held; none
of its readers looks at it for these tiles.

CAM-MODES-B / CAM-FP lane 261125b (src/sg/cCameraFirstPersonController.*, cCameraCameraManController.*,
cCameraCreateASimController.*, their status files and hook tables; tests sg_camera_first_person_ctrl,
sg_camera_cameraman_ctrl, sg_camera_createasim_ctrl, fixtures in tests/sg_camera_fx.h): the three nTSSG cameras over
the smooth first-person controller are real classes, verified whole (9, 17 and 22 bodies, about 15.5 KB; slotaudit 0
unaccounted for each). The camera man is cheat-only in the game and verified by test all the same. Not hooked: the
class ids 0x35cf70 and 0x35ec20 (6 bytes each, a coordinator decision), the vtordisp thunks (bodies fused with a thunk
are hooked at the body), Create-a-Sim's own slots 1-3 (5-byte jumps into the first-person controller and the template's
OnEvent 0xb4ec50). Create-a-Sim's narrowings: GetPosition's NaNs compared as one NaN (decision 2026-11-21: the original's
forward * inverse is commuted by MSVC, see docs/lane/test/pitfalls.md), the zoom smoother's first word 0x350 (unset by
the original) and the padding after its started flag, and the lifetime test holding a reference through setup
(EnableMessages takes and drops a reference to the active camera, which at a count of 0 would end this one; the game's
manager holds its cameras); its tests also skip the next-field-of-view message when the index is still the fill and
a list was given without Init (both sides read before the list; Init's Reset sets the index). One mutant there is
equivalent in the machine code: ZoomTo's `>` as `>=` compiles to the same maxss. EnableMessages uses the manager unchecked (ORIGINAL-BUG in src).

cObject G1, lane 261125h (scout `notes/scout/261125g/README.md`; src/sg/cObjectTemplates.*, hook table and status
group cObjectTemplates, test tests/sg_object_templates.cpp): the 55 family-only template bodies of the cIObjectV node
instantiations (behaviour, object graph, composition, transform, bounded) are hooked at their RVAs through face
adapters on our templates. Each body's `this` is the face the game's thunks give it: the cIObject face +0x7c for the
node-level bodies, the behaviour face +0x18 (OnEvent, OnQuery, Notify / Ask, Connect, Disconnect, IsActive), the
behaviour aggregate +0x10 (its QI and Release), the persist face +0xc (every level's QueryInterface, Read and Write),
none for GetEventManager 0x25b090 (the family's event-manager cell is 0x10cca18). The behaviour template on cIObjectV
now has a user-provided constructor, so it carries the game's vtordisps (0x20 alone); no other family's layout moves.
The test builds a bounded instance with the image's constructor 0x256e10 on both sides and drives it through the
transform pilot (44 table slots reach 40 bodies) and directly at the RVAs (the 15 bodies no table slot reaches).
Not done: the bounded level's Clone 0x25a180 (it builds a whole derived object; G5), the slot names 77-134 and the
aggregate's 3-19 (they need the bodies understood: G3-G5), and the shared_vf bodies (unhooked). For G2-G5: hooked
bodies that an unreplaced original calls directly (the Clones, the destructors) run the original in the difftest's
ours side, so tests there do not see ours on those paths.

cObject G3, lane 261125l (src/sg/cObjectSlots.*, the members in src/sg/cObject.h's `cObjectMembers`, hook table and
status group cObjectSlots, test tests/sg_object_slots.cpp): 26 of cObject's own bodies are verified and hooked at their RVAs:
- primary slots 1 and 2: the owner's attributes 0x6c-0x6e as a translation offset in hundredths, 0x6f as a turn about
  z in degrees;
- 24 small cIObject slots among 77-132. Their `this` is the object + 0x144, and they reach the real face through the
  vbptr at +4.

The members they read are typed in `cObjectMembers`: owner +0x88, linked +0x8c, name +0xa0, bitset<9> +0x10c, word
+0x108 handed to the owner's held objects, and others. The bodies are static entry points (written before the class
declaration, which lane 261126ab added; the class's members forward to them). Slot 121 is the world heading: the world rotation turns the y axis, and the heading is
atan2(-x, y) of the result. The test builds a cObject-shaped buffer and calls each body at its RVA against ours, on
both sides. The real face sits at +0x144, or is moved by the vbtable, with a decoy fake left at +0x144.

Not done:
- the larger primary slots 5, 6, 7 and 9-12;
- cIObject slots 85, 89, 91 and 104, and the rest of 77-134;
- slots 126 and 134 (under 5 B, never hooked);
- slot 133 (shared_vf);
- the template-level missed functions (0x2655d0, 0x25cd60, 0x2677a0, 0x269ca0, 0x25cdd0, 0x2677d0, 0x267770, 0x377e0).
cObject G2, lane 261125k (src/sg/cObjectFaces.*, hook table and status group cObjectFaces, test
tests/sg_object_faces.cpp; 842 B): the illumination face +0x78 (slot 3 GetLuminance, 4 GetSampleLuminance, both through
the lighting manager) and the spatial face +0x74 (3 GetFacing, 4 GetNodePosition, 5 GetNodeFacing, 7 HasPostTransform)
are hooked at their RVAs through face adapters; cIObject slot 91 is FindNamedNode. The test builds a fake object
(vbptr to the cIObject face, a node tree, a framework answering the lighting manager) and calls each RVA on both sides.
Narrowings: GetSampleLuminance's int16 index is compared as 16 bits; GetNodePosition's no-node origin is .data
0x10cc8c4, never written, so ours is a constant zero. Not done, and why (spatial 6 0x25b950 and the placeable face were done
later, lanes r and q): the placeable face (slots 3-6, 2.6 K) drives placement through cIObject slots not yet understood (84, about 1.5 K, syncs the placement
from the edith object); the aggregate +0x13c: slot 3 SetEdithObject (QueryInterface 0x9b25d761 into +0x88), 4 forwards
QueryInterface to the held edith object, 8 calls cIObject slot 84(1), 9 and 12 run the load step 0x25f700 (sets +0x7e;
12 then hides or shows the object by the edith object's slot 188) were read but not written; 5, 6, 11, 15, 16, 18, 19
are larger and call into the same unread cIObject slots. These go best with lane 261125l's cIObject slot names.

cObject placement, lane 261125n (src/sg/cObjectPlacement.*, hook table and status group cObjectPlacement (new), test
tests/sg_object_placement.cpp; 19 bodies, 2,991 B): the load, show / hide and room bodies.
- Helpers (`this` = the object): HeldObjectCount 0x25c900 and HeldObjectAt 0x25c850 (owner slots 66 / 69, the holder's
  slot 9); LoadOnce 0x25f700 (once by +0x7e: UpdateRoom, CreateShadow, PassObjectIdToHeld); CreateShadow 0x25b360 and
  ShadowMode 0x25cb50 (+0x10a caches the owner's shadow type; +0x8c is a cShadow from the framework's COM);
  PassObjectIdToHeld 0x25d6a0; the free HasShadowSubset 0x3accf0.
- cIObject slots: 85 ResetRootTransform, 89 Update, 91 FindNamedNode, 104 ForEachSkinExtension, 111 UpdateRoom,
  114 Show, 115 Hide. Update's three steps 0x26a700 / 0x26a350 / 0x26a550 are thiscall on the object (Update's
  `lea ecx,[esi-0x144]`); lane 261125o did the last two.
- Aggregate slots 3 SetEdithObject, 4 QueryEdithObject, 8 PlaceAndApply (slot 84(1), returns 0), 9 EnsureLoaded,
  12 Activate.
- Members renamed from lane l's offset names: +0x7d mCastsShadow, +0x7e mLoaded, +0x7f mShown, +0x85 mOutside
  (IsOutside), +0x87 mDirty, +0x8c mShadow (GetShadow, IsShadowEnabled = the shadow's slot 19).
- Narrowings (in the test's header): the owner is present for the unchecked readers; the framework always hands a
  shadow; the world DB, partitions and outside support are present; HeldObjectAt's index is below the count; the
  null-object FaceOrNull branch is unreachable; the shadow step never drops the shadow (Update reads it unchecked).

Lane 261125o (same files and group; 4 bodies, 2,584 B): SyncPlacement, cIObject slot 84 0x25bed0 (owner slot 187's
tile, level, facing and container slot place the face); Update's steps UpdateTransform 0x26a350 (a person's root-bone
or own world transform cached at +0x118, the shadow refreshed when it moved by more than 0.02f; the aggregate's
0x1a34f3f4 component (slot 19, then 21) can say nothing changed) and UpdateShadowMode 0x26a550 (owner attribute 0x44
as int16 vs +0x10a, then SetEnabled from +0x82, owner attribute 0x2a bit 13, the holder's shadow for a held object and
owner kind 0x13), with their helper PlacedShadowMode 0x25cab0 (the u8 at 0xff81e0 lets a held object outside cast
shadow 4). Update now calls ours; only the bone step 0x26a700 stays original.

Lane 261125q (same files and group; 4 bodies, 2,646 B): the placeable face (cIPlaceable at the object + 0x70, sg/cObject.h)
SetFacing 3 0x25fa20, MoveTo 4 0x261070, PutInContainerSlot 5 0x25fc20, Unplace 6 0x260bc0; test SG_ObjectPlaceable
(a cIPlaceable fake at +0x70, the message server cell 0x10f519c a fake). Facts: the footprint follows unless the owner's
kind (asked twice) is 2 / 0xd / 0x12; primary slots 9 / 10 are PlaceFootprint(pos, facing, c, d) / UnplaceFootprint(pos,
facing, c) (cObjectSlots' caller renamed); MoveTo posts 0x118853d5 (data1 = the int16 object id) when the owner's
attribute 0x3b is 0x9c, and does not check the message's allocation (ORIGINAL-BUG); PutInContainerSlot reads the
container's slot 78 out buffer, not its answer; a positive scale of the identity frame is invisible to 0x1a71a0 (it
normalises). Still original then: 0x1a71a0, 0x7e8a30, 0x7e8c10, 0x262580, 0x263c70, 0x256d10, 0x264330, 0x269ce0 (all
ours since lanes 261126e, b and m).

Lane 261125r (group cObjectFaces, beside lane k's bodies): spatial 6 GetFootprint 0x25b950 (1,386 B; thiscall ret 0x18:
listId, x, y, FootprintCache *out, noFallback, allCells; test SG_ObjectFaces_GetFootprint). The data-list extension
named "footprint" in the tree (FindDataListInTree, flag 0xf); listId != 0 asks GetList("%d") and fails outright when
that is false; otherwise (or when it hands nothing) the type-7 item with the smallest name by strcmp, an item with a
null name never replacing (the first kept). The cells are 32-byte arrays named "(cx,cy)": all of them, offset by
(cx - x, cy - y), when allCells, else the one named for (x, y); AddCellRects 0x257fb0 adds a cell's rects (below).
No cells: false when noFallback, else one rect, the shape bounds less (x, y), clamped to +-0.5 unless allCells, with
the extent written only where it beats FLT_MAX (NaN keeps the empty extent); an empty box leaves the cache empty.
FootprintCache (src/ts/cTSObjectFootprint.h) is {begin, end, capacity, minX, minY, maxX, maxY}: the first three a
std::vector<FootprintRect> over the allocator service (src/sg/FootprintRects.h), whose growing insert 0x255f70
(thiscall ret 8) is the library's _Emplace_reallocate (no status entry, no hook; also reached from cTSObject's
footprint builders and 0x7e95b0, 0x8118e0, 0xcf4130). Test limit: the formatted names stay under 16 characters, so
the image's ~cRZString never frees.

Cell helpers (lane 261125u, src/sg/cObjectFaces.cpp, hooked): AddCellRects 0x257fb0 (cdecl: cells, index, dx, dy,
cache; bool) takes item `index` of the cells list (slots 36 GetCount, 29 GetItem) when it is a byte array (slot 5
type 9) of exactly 32 bytes (slot 27), shrinks it with DownsampleCellBitmap 0x25cdf0 (cdecl: 16 x 16 bits of 2-byte
rows to 8 x 8, each bit the OR of its 2 x 2 block; the original fills a 256-byte fold table 0x10cc8f0 under flag
0x10cc9f0 on first call, ours is constexpr), then merges rows with the same mask into bands and emits one rect per run
of set columns: ((i * 0.125 - 0.5) +- 0.01) + d per edge (low edges +0.01, high -0.01), the extent widened by strict
compares before each push. False (cache untouched) for a null list, a bad index, another type, no bytes or a size
other than 32. Tests SG_ObjectFaces_AddCellRects / _DownsampleCellBitmap.

Lane 261125s (same files and group; 3 bodies, 726 B): aggregate slots 5 SetOwnerFlags 0x25f530 (mFlags |= 2 for the
owner's object info GUID 0xf37e5ae0 / 0x0cbbe10e, 4 for owner slot 99 IsKind8Or9 (body 0x533cc0, answers in al), 8 for a
person; GetOwner asked again per step), 18 LoadFromFileRef 0x25f600 and 19 SaveToFileRef 0x260f50 (the record in the
file ref through cITSPersistSystem slots 69 OpenRecordFromFileRef / 70 CreateRecord / 71 CommitRecordToFileRef, type
kObjectKind, instance the owner's object id as a word, iid 0x3b2271c0; primary slots 3 ReadFromStream 0x25dd70 / 4
WriteToStream 0x264930; Save restores the shadow's own materials (cIShadow 16) around the write and applies them again
(17), re-reading mShadow; CreateRecord's answer is unchecked; both return 1). Test SG_ObjectFileRef (the persist cell
0x10faf6c a fake whose slots 69 / 71 note the instance's low word: the original pushes it with stack junk above).

Lane 261126a (same files and group; 3 bodies, 1,302 B): ModelName 0x25a3d0 (cdecl (cRZString *out, cTSObject *):
string table 0x85, entry GetAttribute(0) or object info slot 34 as 16 bits, plus one; group the tree owner's slot 11;
trimmed), aggregate slots 11 LoadOrQueueModel 0x25ffa0 (owner slot 104 ForwardsPrimitives; tracker cIEdithMTObject
0x5a6216f6 slot 6 GetHost, host slot 11 GetMainObject; kinds 8, 9, 10, 12 queue, else ModelName of the main object and
cTSSGSystem slot 22 HasModel(name, &group from info slot 76); queued: system slot 32's AddPending(face); else face slot
78 LoadModel(null, 0)) and 6 Detach 0x261480 (UndoAllSkins, lighting manager slot 12 ResetObjectLighting, parent's
RemoveChild, +0xbc end = begin, +0xc8 cRZString elements DeletingDestruct(0) then end = begin, the effects extension's
slots 7 (0, 0) and 8 (0) after its release, shadow Shutdown / re-read / Release, owner and +0x90 released). Test
SG_ObjectModel (tsfake resource manager for the text; HasModel's group read as one word: the words after it on the stack
are other locals).

Lane 261126f (group cObjectPrimitives, src/sg/cObjectPrimitives.{h,cpp}; 2 bodies, 4,110 B, plus the callees
IsOptionSet 0xb394b0, CachedServiceGetter 0x259c20, AgeIndexBit 0x267350 and cRZAutoRefCount::operator= 0x257cb0):
aggregate slot 15 RunPrimitive 0x2616c0, the object's primitive dispatcher (node slot 16 GetParam, 3 GetOpcode as a
short; answers 1 for 0x13 MakeNewCharacter and the primary's slots 7 (0x6f ChangeLight), 8 (0x78 RayTrace) and 6 (0x79
ChangeOutfit), each (elem, operand) into *result; 0 otherwise. Expression (2) refreshes the copies +0x94 (attribute 0)
and +0x98 (person data 0x51 through cITSPerson 0x5a69d3d5 slot 10 (0x51, 1)), GetOwner always asked first; Snap (0x2e)
and SnapInto (0x71) send cIObject slot 86 (1, "OnTryElement", the image's spelling) into *result; SnapInto's target
(owner resolver, FindObject) fills +0x90 through its slot 9 (0xfa1c39f7, cIObject iid, &ref), then the aggregate's
face 0x1a34f3f4 gets slot 10; a missing object throws short 0x17). MakeNewCharacter 0x267ee0 (opcode 0x13: CAS
CreateSim, or CreateChild in two passes keyed on the element's resume state, into the stack object's slot-265 id list,
an allocator-service vector). Tests SG_ObjectRunPrimitive (MakeNewCharacter one stand-in on both sides) and
SG_ObjectMakeNewCharacter.

Lane 261126e (the cObject groups' unowned original_calls; 12 bodies, about 1.6 KB, each in its own named home, every
caller switched): Euler angles 0x1a7400 and quaternion conjugate 0x1a71a0 (math; NaN inputs left out of the conjugate
test); the cached getters 0xb38f60, 0xb39000, 0x211ce1 (common system, effects manager, scene manager); world object
lookups 0x7e3730 / 0x7e3690 (src/world/WorldObjectQueries.cpp: object at a vertex, object at a tile with IsInside first);
ObjectPlacement::ValidateFacing 0x7e8a30 and ValidatePosition 0x7e8c10 (src/world/ObjectPlacement.cpp, group
WorldHeights: thin fronts over Validate 0x7e8c60, which stays original; ValidateFacing short-cuts on cTSObject slot 71 to
attribute 0x2a bit 3; results compared on al only); NodeInterfaceRef::AssignNearestOfKind 0x256d10 (SGUtilitiesTree.cpp,
thiscall on a one-word counted holder: walk parents (slot 34, asked before IsKindOf, slot 25), then QueryInterface (slot
0) on the last node visited, so with no node of the kind the root answers, not null); IsPlaced 0x7e3520
(WorldObjectQueries.cpp: slot 161 count of the object, else of the main objects of its tracker's host chain, host slot
7 counted; a self-linked host loops forever). Left then: cObject members 0x258250, 0x264330, 0x263c70, 0x262580 (lane
261126m, below).

Lane 261126m (group cObjectPlacement, src/sg/cObjectPlacement.{h,cpp}; 10 bodies, 2,180 B, every caller switched):
the cutout and post-transform helpers. DataListFirstItemName 0x25b810 (cdecl (node, listName): the node's extension chain,
slot 20 then GetNext 20, each counted, asked for cIDataListExtension 0x6a836d51; the first whose list name (12) strcmp's
equal answers GetItemName(0) (22)); CutoutSubsetName 0x25f210 (stdcall: list "cutoutSubset"); ApplyCutout 0x259dc0
(stdcall (node, cutout): a null or empty subset returns; the nearest cIObject (AssignNearestOfKind) iterated (slot 44)
with a cBranchNodesMaskBitAndIIDFilter (mask 0xf, cIShapeRefNode), each shape ref's GetShapes (93) mFirst..mEnd asked
MaterialNameOf(subset) (53) until one names a material, then ApplySubsetCutout(subset, material, cutout) (106));
IsTreeBoundObject 0x25dd20 (cdecl: owner's object info (61, asked twice) data id 0xf06cfe3c). cObject members:
CutoutName 0x25f230 (first child, GetChildrenConst 41 mCurrent, list "objectCutout"), AttachCutout 0x258250 /
DetachCutout 0x264330 (ApplyCutout(parent, name) / (parent, "0") when named), PlacePostTransform 0x263bb0 (lift -0.15
for attribute 0x3b == 8 as a word; ground at (x, y, level + 1) rounded to float; SetTranslation z = ground - height +
lift, x and y from the local transform), MovePostTransform 0x263c70 (FindNodeByName "post_trans", counted; also
cIObject slot 98 0x263d10), HangUnderSlotNode 0x262580 (calls the thunk 0x14323f, target 0x1427b5 ours; plain AddChild
when the container's owner is in the world and its level is not shown and scene flag 0x40 clear; a person (kind 2) in
state 86 with view mode != 1 marks ancestors TestFlag 1 then 0xb first; else level service 11 (node, face) and, with
+0x82 and the owner set, the bounded-flag pass). Test SG_ObjectCutout (tests/sg_object_cutout.cpp; the face at +0x144
or moved to +0x170 with a decoy). Narrowings (beyond what the game ensures): extension chains have no cycle (the
original loops for ever); the iterator yields only cIShapeRefNode nodes (its filter ensures it; the QI is unchecked);
HangUnderSlotNode's container is null only when +0x82 or the owner is clear (PutInContainerSlot never passes null);
MovePostTransform with a null object gets no node from the FindNodeByName stand-in.

Lane 261126b (new group cObjectBones, src/sg/cObjectBones.{h,cpp}; 10 bodies, 2,283 B): UpdateShownBones' callees.
SendWorldChangedMessage 0x269ce0 (cdecl; Unplace now calls ours), SyncKind13Hidden 0x266700, SyncKind8Footprint
0x265680, OtherObjectScale 0x262880, ApplyShownToFloor 0x265780 and SendRouteMessage 0x266620 (0x266b20 jumps to it),
test SG_ObjectBones; the snow check IsOutdoorsInSnow 0x25dad0 with AnySegmentOutside 0x25d920, IsSnowExempt 0x266bd0
and HasFlag4bKind93 0x25d8d0 (also asked by 0x262580 and vf12 0x264690), test SG_ObjectSnow. Facts: cObject +0xbc is
a vector of 24-byte wall-segment rects (sg/cObject.h mSegmentsBegin / End / Capacity), turned by the owner's facing
and moved to its position; only the first segment the wall partitions know (slot 44) is asked, both sides' quadrants
(outside support slot 10). The weather is cITSGlobals slot 33 (AddRef'd and released on every way out): slot 31 == 1
and slot 29 nonzero mean snow. Kinds 8 / 9 go by segments; others by the outside support's slot 11 at the owner's
position, and when that says no but sets its wall-side byte, outdoors unless GetLevelAt (partitions slot 80, read as a
word) answers a level for (0, 1) or (1, 1) or the kind is 0xc. IsSnowExempt reads attribute 0x3b sign-extended from a
word (2, 3, 0x52, 0x53, 0x67, 0x68, 0x76) and the linked object info's data id 0xc92cdb1. Still unnamed RawSlot calls:
owner 155, weather 29 / 31, outside support 10 / 11, partitions 44 (cObjectBones.cpp, with their bodies' RVAs).

Lane 261126g: ObjectFade 0x25a4b0 (1,778 B) and UpdateShownBones 0x26a700 (2,645 B), both verified (test
SG_ObjectFade / SG_ObjectShownBones in tests/sg_object_shown_bones.cpp); OtherObjectScale and the cObjectPlacement
slot now call ours. ObjectFade: unless flag 2 is set, the sg system's camera (slot 80 position, 81 direction, 82
actor bounds, scene manager slot 17's frame node) is walked against the face's world bound box, the scale = max of a
bounds fade and a distance fade (sqrt, pow as std::). UpdateShownBones: skips when the detail frame equals +0xfc;
the fade (slot 79 asks whether this object fades; cinematic when flags & 5 == 0) feeds mFade (+0xf8) with hysteresis
(>= 1 clears, <= 0.75 sets the faded flag), then the view mode (singleton B 23 / 64 / 26 / 28), snow and level
decide the draw mode (SetDrawMode 94), colour (93), options (96), the composition-tree node flags (iterator slot 44,
SetFlag 29), the bound flag (66) and the effects extension's vf10. ORIGINAL-BUG: the effects extension is released
before its vf10 is called. The seven steps are `__declspec(noinline)` so the tests' stand-ins see them. The members
it touches were renamed by lane 261126ab: mFade (the fade alpha / scale, cIObject slot 126), mSeasonShown (+0x114,
"shown in the outdoor season view", set here), mTreeHidden / mTreePinned (+0x115 / +0x116, SetTreeHidden's two
arguments), mFootprintLifted (+0x81, set while the footprint is unplaced; SyncKind8Footprint); receiver slots are annotated in Ghidra (lane 261126g).

Lane 261126j (groups cObjectPrimitives and the new WorldStructure, src/world/WorldStructureQueries.{h,cpp}; 7 bodies,
about 3.3 KB): primary slots 7 ChangeLight 0x267990 (opcode 0x6f: target through the owner's resolver, value word +9 or
argument 1 clamped to 0..300 (else 10), percent byte +0xb or argument 0 to 0..100 (else 50); name byte +0xc != 0xff
loads string table 0x8e entry int8 + 1 in the tree owner's group; the target's scene node (slot 9, 0xfa1c39f7 /
0xfa1c39ed) to the state service's slot 49 lighting manager with percent / 100; throws 0x17, 0xa, 0x4d, 0x4c) and 6
ChangeOutfit 0x267c50 (opcode 0x79: person 0x5a69d3d5 and outfit component 0x1a34f3f4; value from data id, operand
dword or arguments by flag bits 1 / 2 / 0x40, index by flag 4; 0x20 clears person data 0x77 / 0x78; component slot 8,
slot 4 with flag 8; the component is not null-checked, ORIGINAL-BUG; throws 0x32, 0x1c), test SG_ObjectChangeLight /
_ChangeOutfit (tests/sg_object_light_outfit.cpp). RayTrace's world callees IsTileFlat 0x7e18d0, StructureNear 0x7e1a00,
BlockingPartitionAt 0x7e0c50, StructureOrRoofAt 0x7e0980 and WorldUtils::GetWorldDB 0x212e61 (src/world/WorldService.cpp;
four callers switched), tests WorldStructure_* (tests/world_structure_queries.cpp).

Done by 261126l: primary slot 8 RayTrace 0x268b70 (4,123 B), verified by SG_ObjectRayTrace
(tests/sg_object_ray_trace.cpp; behaviour in src/sg/cObjectPrimitives.h). The state service's slot 33 scene manager,
its slot 17 the scene (slot 92 SceneRayCast, the lot's slot 3 strategy per cast); each end through EndObject (resolver,
slot 104 forwarding to the 0x5a6216f6 tracker's host main object, slot 9 scene node), its slot key from lists 1..3
(slots 253 / 254 / 80, 250 / 251 / 79 with a third argument 0, 66 / 68 / 78; signed index >= count throws 0x1b) and the
key's bone (slot 82 then node slot 91); the hit walk up to the 0xfa1c39ed node, slot 71 links, kind 9 passes (flag
+0x13 bit 0), node flags 0x12 (floor stop: HasFloorOrGround, StructureNear, then IsTileFlat only when WithTileValue's
third word is non-zero; that word shares ebp-0x88 with the dead bounds-centre height, which first read as an
uninitialised use) and 0x13. Mode 1 calls slot 71 on the null target for most hits with an object (ORIGINAL-BUG; the
test keeps to hits the source's checks pass over). Every body in src/sg/cObjectPrimitives.cpp is now verified.

Lane 261126k (group cObjectMessages, src/sg/cObjectMessages.{h,cpp}; 2,536 B): aggregate slot 16 0x2601d0
AfterPrimitive(elem, node), the dispatcher's after-primitive step (slot 15's counterpart; it reads the copies RunPrimitive
kept at +0x90 / +0x94 / +0x98). SnapInto (0x71): the held scene object's OnEvent(0, "OnTryElement") when the operand's
byte +0xf has bit 2, then OnPostEvent("OnPostTryElement") (cIObject slot 87, tentative name), then it is released and
+0x90 cleared; Snap (0x2e): the object's own OnPostEvent. Expression (2), by data owner and field: field 0 reloads the
model (string table 0x85, entry attribute0 + 1 of the tree owner's group) into the scene object, taking the slotted
children out first (child slot 175 (1, 0)) and putting them back after (slot 174 (container, index, 0)), through the
multi-tile tracker's host chain when there is one; with option 7 the state service's slot 66 loader (slot 5) loads it,
else cIObject slot 78 LoadModel(name, 1); a loaded model whose owner's slot 71 answers 0 gets the owner's slot 221; then
message 0x318853dc (data: object id) when attribute 0x3b is 0x9c. Field 0x38 enables or disables the person's
cIChoreoQueue (log line first when the component's log is on); field 0x51 calls the component face's slot 9 when the low
three bits of person data 0x51 changed. 0x255a80 / 0x255b30 (asked for as callees) are STL: _Destroy_range and
_Emplace_reallocate of a 12-byte element (the vector<vector<Elem16>> of the library matches); a library-matches row is
the coordinator's. Receivers still unnamed: the loader (no RTTI), the component face 0x1a34f3f4 (slot 9; its node slot
24, its log slots 2 / 4), the owner's slots 71 / 221 (0x52f840 / 0x543050), child slots 174 / 175 (0x5438e0 /
0x544a00).

Lane 261126s (cObject lane 3 of 5; one hook table and status group cObjectFootprint for two source pairs, 16 bodies,
every one hooked at its RVA): src/sg/cObjectFootprint.{h,cpp}, primary vf9 PlaceFootprint 0x258300 and vf10
UnplaceFootprint 0x264350 (also slots 9 / 10 of cAnimatable 0xdb0d14 and cLocomotable 0xdb17ac, the same family) with
BuildSegments 0x25abc0, SetWallCutout 0x266b50, Remove / RestoreFenceSegment 0x25d4c0 / 0x266ed0, Remove / RestorePost
0x25d530 / 0x266fa0 and ConnectPoints 0x269d90 (test tests/sg_object_footprint.cpp, SG_ObjectFootprint). The segments
(+0xbc, 24-byte rects relative to the owner) and their cutout names (+0xc8, cRZString) are built once (mSegmentsBuilt, +0x80) from the
owner's multi-tile hosts: each main object's footprint tiles, moved by the host's tile position less the first host's,
named by FormatSegmentName 0x26b190 (still original) from string table 0x85, entry flag 0xcc + 1, group the tree
owner's. Placing turns each by the facing, moves it to the position and asks the partitions (44 / 50): a wall (id not
kind 1 or 3, or kind 3) gets the wall manager's cutout under its name; a fence (each canonical segment once, in
SegmentLess order) comes down, and every end point two fence segments share loses its post (partitions 59 / 65, fence
manager 11; unplacing puts them back, 8 / 10). Both store mFootprintLifted (+0x81: 0 placed, 1 not); placing keeps the position and
facing (+0xd4, +0xe0). src/sg/cObjectShadowSetup.{h,cpp}: vf5 SetupShadowAndLayers 0x263100 (shadow and layer flags
from the name, kind, data id and shape references), vf11 HasCeilingAbove 0x266cd0, vf12 GetSkySampleKey 0x264690, with
IsNoCeilingDataId 0x25dcf0, QueryInterfaceRef 0x1d4ab0, SubtreeHasShapes 0x259b00 and FindHostLevel 0x25b560 (test
tests/sg_object_shadow_setup.cpp). ConnectPoints takes a std::set its callers build, so it is tested through them only.

Lane 261126r (group cObjectSkins, src/sg/cObjectSkins.{h,cpp}; 14 bodies, ~7.6 KB): cIObject slots 102 / 103 / 105 /
106 / 118 / 119 / 122 / 125, the bounded-node overrides 15 (Clone, `this` = object + 0x7c, a plain cTransformNode copy
through cTransformNodeImpl::CloneInto; mode 2 skips the copy) / 25 / 30 / 50, and the callees 0x25b150
MakeCutoutMaterial (material, cutout: a clone of the definition named `<material less its -cutout- part>-cutout-<cutout>`,
property stdMatCutoutTextureName, AddMaterial flags 2) and 0x25d260 HasLightRefNamed. Skins: 102 adds the `_txmt` /
`_txtr` keys of every skin extension's `#`-mapped names; 103 rebinds a subset (the cutout variant when mCutouts +0x100
holds one for it), dims / lights the design-mode light refs and rebinds the slave subsets (forced, or when their
material changed); 106 rebinds every extension's subset to the cutout variant and keeps it (lower-cased key) in
mCutouts. 118 makes the Sims 1 camera controller follow the named node or root_trans; 119 sets flag 0xe on the
0xa516cd10 nodes, +0x115 hidden, +0x116 pinned, clears +0xf4; 122 answers the owner, or the multi-tile owner's tracked
part nearest the point; 125 finds `<name>_cres` (kind 0xe519c92c). Slot 13 (0x259390) is a shared_vf and stays
unhooked. Receivers left unnamed: the key sink (slot 0), the state's slot 53, the node slot 29, the visitors' slots 16
and 2.

Lane 261126q (new group cObjectModel, src/sg/cObjectModel.{h,cpp}; 6 bodies, 4,043 B, test SG_ObjectModelLook in
tests/sg_object_model.cpp): cIObject slots 78 LoadModel 0x258e10, 93 SetColor 0x265a30 and 94 SetDrawMode 0x265ff0
(`this` = object + 0x144), and the tree walks FindEffectsExtension 0x267560 (FindExtension 0x0bb263d5, released before
it is returned, so uncounted; the occupant manager's 0x2a63a0 now calls ours), ReplaceLayerBitsInTree 0x267400 (on
every TestFlag(4) node RemoveLayerBits then AddLayerBits; a child with TestFlag(0xf) is not descended) and
SetColourInTree 0x267490 (attribute 0x8c798726 as a cVector4fEvent, same walk). New members in cObjectMembers: mColor
+0xe4 (a, r, g, b high to low), mDrawMode +0xe8 (0-12), mColourEC[4] +0xec (the colour as floats), mWeatherLit +0x134.
The draw mode picks render groups by name from the registry (BitOfName, bit & 31) and a colour: fixed, the object's
own, or the state service's slot 78 by index (mode 11 uses 7 for owner kind 0x13, else 5); "WeatherLight" replaces
the plain groups while +0x134 is set. LoadModel with `reload` takes the old model apart (name, skins, children, mode,
weather flag) and answers 0 when the state service (slot 23) had no resource for the name it was asked; after the
lookup a stored name loses a trailing "_cres"; a model named "nullModel" (any case) casts no shadow. Its callee 0x259b00 is lane 261126s's (called
as an original). Narrowings (tests/sg_object_model.cpp header): the face's owner and its object info are non-null in
LoadModel, and +0x88 non-null in SetDrawMode modes 10-12 (the original calls them unchecked); +0x7c is 0 or 1; the
name's bytes past its terminator are not compared and names stay in the small buffer; primary slot 5's argument
compares its low byte only (the original pushes stale upper bits: not determined). Not done in cIObject's face: slots
79-83, 98 and 99 (0x263d10 / 0x263e20 need WorldUtils::ObjectHeightAt, GroundHeightAt and MovePostTransform).

Lane 261126t (group cObjectModel; src/sg/cObjectModelTree.cpp, src/sg/cObjectStream.{h,cpp}, src/compgeom/VecStream.cpp;
12 bodies, 3,327 B; tests SG_ObjectModelTree, SG_RZStringFromStd, SG_SplitCutoutName, compgeom_*_quaternion /
*_rotation): cIObject slots 79 AttachModelResource 0x258cc0 (the state service's slot 23 resource of the model kind
under the owner's object-info key, attached under the model node by the scene manager's slot 11), 80
DetachModelResource 0x25b3f0 (the name gets "_cres" unless it ends so, any case; the child of that kind and name is
removed), 81 Unload 0x260d70 (the object manager's slot 7 with the owner's id, the lighting manager's reset, every
child removed, then the object from its parent), 82 Refresh 0x25f740 (layer tags, room, lighting, shadow; then the held
objects 0x25cff0 of the owner, or of every host in the tracker's chain when the owner is its host's main object; a
person that animates takes its root bone's world transform into +0x118) and 83 UpdateLayerTags 0x265d20 (each
renderable node gets the primary slot 12 tag, or the sky-sample key of its level; viewer nodes get a fresh
cIgnoreRenderGroupsVisibilityQueryFilter masking "InvisInReflections", reached only through its vtable; held objects
other than the owner recurse). Stream helpers: ReadQuaternion / WriteQuaternion 0x1a8220 / 0x1a82f0 (x, y, z, w),
ReadRotation / WriteRotation 0x1a67f0 / 0x1a6820, ConstructRZStringFromStd 0x2574c0 and SplitCutoutName 0x25d390 (an
attribute "<material>-cutout-<cutout>": head the material, rest the cutout; true when the head is non-empty).
ORIGINAL-BUGs kept: Refresh asks the tracker's host for its main object unchecked, and walks a self-linked host for
ever. Narrowings: tests/sg_object_model_tree.cpp header.

Lane 261126t, part 2: primary slot 3 ReadFromStream 0x25dd70 (4,716 B; src/sg/cObjectStream.cpp, test
SG_ObjectReadFromStream). The record: kind 0xfa1c39f7, version 0xc-0x11 (anything else answers false), an unused
string (read before the check). Before 0xd the model's name and an unused word; from 0xd the object's own skins (kind
0xc) undone; from 0xe the model name (empty: null, and null again when the named one fails). Skins (signed count):
name, kind (from 0x11; else 0xc); version 0xd's first skin is the model itself (loaded, then its first skin found);
otherwise a name equal to the object's own (+0x9c, any case) or another kind is found by name, the rest loaded with
LoadObjectModel (filter 0xf). Each skin's attributes (signed count: name, subset): "<m>-cutout-<c>" sets
mCutouts[subset] = c and the material to m; a '#' name is applied only once "<name>_txmt" (type 0x49596978) exists in
the persist system's resource manager (slot 15), as named, else resolved (ResolveResourceName) in the owner's group
(+0x88 slot 50) or the stream record's (QI 0x3b2271c0, slot 6 â†’ slot 3, word +4), then in no group; nothing happens
without a skin. From 0xf the translation and rotation (cIObject slots 64 / 65). Nodes (unsigned count: name, Vec3,
quaternion, before 0xf an unused float) â†’ FindNodeByName (0xf) slot 63. From 0x10 the morph weights (channel, morph,
float): a framework traversal (class 0x9d054f52, iid 0xfd054f4b; slots 16 (0xf), 17 (0x69c7eb40), 3 (the face), 20,
21) and for each node every attribute of id 0x69c7eb40 whose slot 5 names that channel and morph (any case) gets slot 7
a cScalarEvent<float> (vtable 0xdb07f4) with the attribute's index. Narrowings (tests/sg_object_read_stream.cpp
header): a word read past the stream's end reads 0 (the original's local is undetermined); GetClassObject writes the
traversal, a node's slot 51 writes the cursor and a record QI answering true has written the record (each read
unchecked in the original). Mutants: 31/31 hand, 37/40 generated (3 equivalent). A mutant that misaligns the
tape makes our side loop on a garbage count, so three were killed by the timeout rather than a failed comparison.

cObject class (lane 261126ab; 7 bodies, 1,456 B verified, db/status/cObject.jsonl): src/sg/cObjectClass.{h,cpp}
declare `nTSSG::cObject : object_templates::BoundedNode, cIPlaceable, cISpatialDataSource, cIIlluminationDataSource,
cObjectData` (0x14c bytes; faces +0, +0xc persist, +0x70, +0x74, +0x78, aggregate +0x13c, cIObject +0x144; vbptrs +4
and +0x148, the image's vbtables reproduced), and the class's vtables are ours. Hooked at their RVAs
(src/hook/tables/cObject.cpp): the constructor 0x2571d0 (742 B, most-derived flag; also called by 0x26b9d0), ~cObject
0x257b30 (371 B; also called by 0x26bc80), the deleting destructor vf0 0x257f30, Create
0x25c6b0, QueryInterface 0x2639b0, GetTypeInfo 0x269c30 (persist slot, was vf12_4) and ReadState 0x263020. Tests
(tests/sg_object_class.cpp): SG_ObjectClass (Create, the drawn QI / GetTypeInfo / ReadState against the adapters,
four end modes inside the delete recorder), SG_ObjectClass_Lifetime (the constructor with flag 1 or 0, the members
filled, the destructor) and SG_ObjectClass_Slots (no slot of our tables is in the image, the vbtables equal the
image's, then our object through the image's tables against ours, every slot swept and drawn ops). Narrowings: the
destructor rule (notes/decisions.md: no held link's Release throws); memory after destruction and the upper bits of
byte results are not compared (outputs the original does not determine). The word at +0xf4 is two bytes: the
constructor writes only +0xf4 and leaves +0xf6 as heap contents (shown with 0x5a / 0xcd fills), so cObject.h
declares mPadF6 uninitialised. Members renamed: mFade (+0xf8), mSeasonShown / mTreeHidden / mTreePinned
(+0x114-0x116), mSegmentsBuilt / mFootprintLifted (+0x80 / +0x81); slot 5's argument is wasUnloaded throughout.
Not hook points: the shared bodies 0x300a0, 0x140fe0, 0x18a7a0, 0x6c6a0, 0x2582e0, 0x269bb0 and 0x2648f0 (54
unrelated classes: the single-family audit fails), the 5-byte or smaller 0x26b810, the thunks / adjustors 0x263040,
0x264290 and the folded 0x25b7e0, 0x25f0b0, 0x25dd60. 0x2568e0 is library code (std::_Tree lower bound with
_stricmp): no row. Remaining conversion (depth chosen: the brief's fallback, a bounded class rather than a
half-converted one): the nine Bodies helper structs (cObjectSlotBodies, cObjectFootprintBodies, cObjectSkinBodies,
cObjectBonesBodies, cObjectMessagesBodies, cObjectModelBodies, cObjectPlacementBodies, cObjectPrimitivesBodies,
cObjectShadowSetupBodies) still take the object as a cObjectMembers-shaped `self` and are reached from the class through forwarding members;
folding them into cObject members and cObjectMembers into the class is the next step. The template base's
constructor 0x256e10 (155 B) and destructor 0x257690 (74 B) have no rows: our BoundedNode replaces them inside our
constructor and destructor. Nothing else calls 0x256e10; 0x257690 is still reached from the template's own deleting
destructor 0x257e40. Claiming them needs a row each with the trap / reach evidence of docs/verification.md.

Not done (next lane):
- docs/subsystems/simantics.md's "the shared animate/look-at/light case (0x69-0x6f) forwards to slot 246 of another
  object" (not located there) may be the route into this dispatcher: unchecked.
- The primary slots vf3-vf12 (vf3 by lane 261126t, vf5 and vf9-vf12 by lane 261126s, the rest by the Bodies groups),
  the constructor, destructors, creator and the class declaration: done by lane 261126ab ("cObject class (lane
  261126ab)" below); slotaudit cObject has 0 unaccounted slots.

Later, and why:
- Never reached in the traces (manual1-hood-cas, manual2-lot, the "ours" runs and the coverage refs). A trace with
  pools, snow, imposters and the lot-view builders should come first:

  | Code | Size |
  |---|---|
  | Helpers inferred to cLotImposterManager (0x3f8bd0-0x401590; probably another class) | 34.5 K |
  | cProcessDeformationsBuilder | 26.2 K |
  | cLightSnowGeometryNode | 12.2 K |
  | cAlphaSortBuilder: done, lane 261127p | 10.5 K |
  | cOptimizedGeometryBuilder (0xa941c0 6,092): done, lane 261127k | 8.6 K |
  | cTSCommonPoolWater and cPoolWaterGeometryNode: done, lanes 261127t and 261127x (SG-POOL) | 9.1 K |
  | cTSTextureRecipeImageData and nTSSG::cTSRenderTargetTextureManager: done, lane 261129g (SG-RTT; [topic page](scenegraph/ntssg-render-target-texture-manager.md)) | 6.3 K |
  | cTagExtension: done, lane 261226h | 1.7 K |
  | cTSWinSceneDBShape: UpdateScreenArea, GetViewRect (lane 261205g) and SetArea (lane 261206h; cTSWinPersonHead's SetArea too) hooked; the rest unmapped, its primary slot 10 (0x5cc14e) UNKNOWN | 1.4 K |
- cPrintCompositionTree, 11.5 K: debug only; done, lane 261226k
  ([notes](scenegraph/gz-viewer-geometry.md#cprintcompositiontree)).
- cTSCameraMayaController and cTSCameraMouseController, about 10 K: unreached debug cameras.
- The cTSSGSystem block 0x3a66a0-0x3a96e0, about 10 K: its owner is known only from its callers, and it never ran.
- c3DUIManager, 8.4 K, only 0.2 K executed: wait for a trace that opens the 3D UI.
- The hipped-roof triangle code, about 3 K: it is world-lot, so leave it to that subsystem.
- The remaining shared_vf bodies, 8.7 K: each needs the single-family audit. Do them with the class that owns the
  family.

## Floor reflection camera (261209c)
`src/sg/FloorReflection.cpp`: attach (0x3adb80) tags the floor's reflection camera "@@ReflectionCamera@@" and adds it
to the scene; detach (0x3ade70). Lane 261209e: the setup (0x3adc60) and its
cFloorReflectionVisibilityQueryFilter (vtable 0xdbdfbc) are ours, and cSceneManager reaches its receivers through
named interfaces (`sg/SceneStatisticsInterfaces.h`).

## The common COM director's classes (261226i)
`cTSCommonCOMDirector` makes three classes that had no factory of ours; each hook is the factory alone.
- `nTSCommon::cCustomStatisticsTraversal` (`src/sg/cCustomStatisticsTraversal.h`, factory 0xcc4b30, vtable 0xeb8b7c) counts shapes,
  geometries, parts, lights and vertices under a node. It is not the `nTSSG::` class of the same name and file (vtable 0xdb3c0c),
  which counts objects and people too. Nothing in the image asks for it. Its base, `cCompositionTreeReadOnlyTraversalT`, is the
  read-only sibling of `cCompositionTreeTraversalT` (`src/sg/cFindBonesTraversal.h`); the `nTSSG::` class still spells those slots out.
- `cTSEffectsExtension` (factory 0xcc5db0): its owner and event slots are `cExtension`'s, tested with the event registry stood in
  (`EffectsExtension_EventSlots`).
- `cTSDataImporterExporter` (`src/ts/cTSDataImporterExporter.h`, factory 0xcd7740, vtable 0xeb9ddc) reads and writes the data of a
  lot or a family that moves between packages: `ReadRecord` finds or makes a context (class and package) and gives it its
  package, `Import` runs the context's containers, `Export` has them collect what they refer to until nothing is new, runs them
  and saves the context in the package it holds.

## The COM directors' small classes (261226h)
Each is made only by its factory, which is hooked to `Create`; the other bodies are reached through our objects.
- **Shader parts** (`src/sg/ShaderControllers.*`, on `cShaderControllerT`). cApplyColorScalarRadiance sends the item's
  n-th light of a type as the constant colour; cApplyForceDepthTestFailCondition makes the depth test fail for all but
  the viewer's bound node; cApplyStencilStateForOverlappingReflections marks that node in the stencil;
  cApplyNonStandardLightState applies a linear-fog or draw-state light; cShaderControllerNotify posts the video
  broadcast manager's timer message with a channel's name at each draw. The three with an `Init` (0xac3c40, 0xac3d80,
  0xac45c0) ask the device state to validate every state command `Apply` may send, and refuse the shader otherwise.
- **cFindAttributeNodesTraversal** lists the nodes of a tree with an event attribute (count not 0), under a flag filter.
- **cQueryAnyStrategy** stops a partition query at the first hit; **cObjectShadowQueryFilter** (nTSSG) lets through only
  the nodes owned by one simulator object, for that object's shadow view.
- **cTagExtension** is the old way a node's tag was saved; cObjectGraphNodeImpl takes the tag over when it reads one.
- **cFogState** (`src/gz/RenderStates.h`) names its three floats tentatively; the fog light's code (0xabf340) writes the
  density at +0x18, the start at +0x1c and the end at +0x20.

## Names settled in the `UNKNOWN:` sweep (261226zq)

- **Shape-ref flag 0x80** is the display list's `kCull` (`cDisplayListSubsets.cpp`): a subset outside the frustum is
  skipped. The rug, awning, curved pool, cutout and snow managers and the neighbourhood terrain set it.
- **Tree flags** 0x18 and 0x1c mark roofs and awnings for the ray query strategies' masks (`cQueryStrategyManager.cpp`).
  Nothing found tests 0x10, which every person's models carry.
- **cIndexedMeshBuilder +0x78 / +0x84** are the vertex format's "vertexid" and "seamvertexid" elements.
- **cIResourceNode slots 63 / 64** set and get the node's skin kind (`cas/BodyPartIds.h`'s `kSkinWord` values), which
  `AddSkinExtension` is given.
- **cPortalLight** is the one record behind the diffusion's `FloorLight` and `WallLight`; **cTSOverlayRecord** is an
  overlay node's `OverlayEntry`, and its "generator" is an overlay manager (`cITSOverlayManager`).
- **The render context is the display list's `Pass`**: shader constant source 8 is `mMatrices[2]`, and a viewer's handle
  texture is a `cIRenderTargetTexture`, an item's material variant a `cIShader`.
- **cObject +0x117** is up while the object runs its material tree (function table entry 0x36); the lighting manager
  then refreshes the lit objects.
