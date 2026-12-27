# ui-game: campaign map (lane 261219as, 2026-12-19)

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).

`ui-game` is the largest remaining campaign: **8,485 functions, 1,570,107 B (13.8 % of EA code)** filed by
`tools/subsystems.py`, plus **244,377 B** of call-graph-guessed helpers that sit under `other` with `guess: ui-game`
(together about 1.81 MB / 9,900 functions; the numbers below use that union unless they say "filed"). Only about
**61 KB is verified** (3.4 %); another 1.3 KB is `mapped`; everything else is untouched. This page is a map for
coordinators: what is in the subsystem, which classes are callee-ready, which fixtures to build once, and the lane queue
`U1..U18`. It is analysis only; no source, test or status file changed. Figures come from `db/` (classes, methods,
call edges, `tail-calls.jsonl`) through `tools/classdeps.py`-style loading; they are measures, not targets.

Method notes: "open" means not verified / trace-verified / replaced / library. A class's **layer** is its depth in the
class-level call graph over open work (layer 0 = no open intra-ui-game dependency; strongly connected components,
mostly base/derived pairs reached through virtual dispatch, count as one node). "Ext" = open callees outside ui-game.
Sizes are bytes summed by direct attribution (vtable/ctor/name), helpers excluded unless noted, so a class can read
smaller here than in a transitive total.

## 1. Inventory

### What ui-game is made of (attributed bytes)

| Family | Classes | ≈ Bytes |
|---|---|---|
| `cTSWinProc*` dialogs, panels, grids, catalog screens | 262 | 874 KB (48 %) |
| `cTSUserTool*` (tool controllers) | 73 | 227 KB |
| `cTSUI*` services, factories, managers | many | 174 KB |
| `cTSWin*` widgets (list box, callout, pie menu, person head...) | many | 97 KB |
| `cTSMainToolbar` | 1 | 32 KB |
| `cTSGameStateController` | 1 | 31 KB |
| `nTSUI::*` (album, screen grabber, ...) | few | 10 KB |
| **Orphan `FUN_` helpers, no named owner** | n/a | **283 KB** |

By filing basis of the 1.57 MB: vtable 858 KB, inferred (called-only-from) 548 KB, ctor 127 KB, data-ref 16 KB.
The 283 KB of orphans is the planning risk: many have zero callers (reached through vtables, pointer tables or tail
flanks), so each lane must trace its own helpers (`tools/whereis.py`, `tools/dossier.py`) rather than trusting a
class total.

### Verified today (about 61.5 KB)

`cTSUIServiceManager` 7,367, `cTSUIPaintingService` 7,179, `cTSMainToolbar` 6,806 (of ~28.8 KB), `cTSUICOMDirector`
6,404 (of 10.2 KB), `cTSWinCheatConsole` 4,763, `cTSWinBtn` 3,954 (of 6.2 KB), `cTSScreenEffect` 3,216,
`cTSUICommandTargetWindow` 3,059, `cTSUICommand` 1,858, `cTSUICommandTarget` 1,520, `cTSUIBitmapManager` 1,427,
`cTSStartupController` 1,339, `cTSUIScriptDelayedBufferLoader` 1,230, `cTSScreenDescription` 924, `cTSWinAnimatedBMP`
510, `cTSWinPersonHead` 363. Existing sources: `src/ui/` (`cTSMainToolbar`, `cTSUIServiceManager`,
`cTSUIPaintingService`, `cTSWinSceneGraph`, `cTSWinListBox`, `cTSWinPersonHead`, `cTSWinTextLabel`, the `cGZWin*`
family from ui-windowing), `src/ts/cTSScreenEffect`, `cTSStartupController`, `cTSUserToolUndoable`.

### Filing audit: the brief's expected misfiles are not here

The campaign brief expected three misfiling classes. Checked against `db/subsystems.jsonl`, `db/classes.jsonl` and
`db/families.jsonl`:

- **`cHitResource<*>`, `cLightRefNodeT<*>`, `cViewerRefNodeT<*>`**: no ui-game rows. Nothing to re-file.
- **`std::basic_streambuf` / `std::vector` template clusters**: no ui-game rows. STL is effectively already retired
  from this subsystem. An optional follow-up for `tools/libmatch.py` / `stlprobe` is a final sweep of the ~10 unnamed
  mid-size helpers under `0xb65df0..0xb69720` (listbox helpers) to rule out STL bodies, but nothing worth a lane.
- **`cTSProduct*`, `cTSCatalog`, `cTSUIStringService`, `cTSUISoundService`**: not ui-game. `cTSProduct*` (for example
  `cTSProductWall`) belongs to **objects** and appears here only as an external callee (tiny 11-byte vfs 0xc209af and
  0xc20c74 used by the thumbnail service). `cTSCatalog`-style data is reached from `cTSWinProcCatalog`, which is
  correctly ui-game.

What the audit did find, all small and correctly filed:

- Template instances of `cAbstractBehaviorTypeT<..cITSScreenGrab / cITSMainToolbar..>` (about 919+919+88+74+74 B,
  mostly verified) and `cTSCompDescriptionBaseT<cTSScreenDesc>` (290 B, verified): framework glue, already done.
- **Anonymous-namespace token filters** (`cTS*TokenFilter`, `*Filter ?A0x...`): FoodJudging 649, CollarFragment 318,
  FragsOfType 187, ClothingToken 165, CollarToken 149, Leftover 120, Juicer 116, Fridge 81, CollectionBin 74, Anchor
  52, GameTip 37, UIToolHotKey 463 (**done, lane 261221w**: `src/ui/cTSUIToolHotKeyFilter.*`), HoverProxy 537. Genuine and tiny, good filler for U2.
- **Cross-subsystem coupling is small.** Open external callees from ui-game open functions: `other` 85 KB (these are
  mostly guessed-ui-game helpers, so inside the campaign), objects 28 KB, cas 12.7 KB, neighbourhood 8.4 KB
  (`cTSNHoodUserToolBase`, 0x799xxx), sim-person 5.9 KB, scenegraph 2.9 KB, world-lot 2.4 KB, framework-gz 1.9 KB,
  lua 1.3 KB, ui-windowing 0.7 KB. Layering is therefore **intra-subsystem**. Astra Review #3's "~41 ui-game->sim-person
  and ~46 cas->ui callers" counts call sites, not open bytes: only about 6 KB (sim-person) and 13 KB (cas) of
  open callee code. `cTSUIBridge` (L5) is the single class that holds most of the sim-person/objects coupling.
- **Shared external helpers** worth one small "shared helper" lane before the consumers (callee-first): 0x57ca80 (84 B,
  shared utility, used by 25 ui-game classes), 0x6225c9 (45 B, `nRZSTD::cNotificationHelp` ctor, 25 classes), 0x22589e
  (14 classes), 0x1c981d (14), 0x5a9480 (simantics-vm, 9), 0x935100 (ui-windowing, 9), 0x549fb0 (9), 0x7900f0 (665 B
  world-lot, 9), `cTSNHoodUserToolBase` ctor/vf 0x799a18 / 0x7999ad / 0x799ebb / 0x79ac49 (neighbourhood; one lane
  with the tool family), 0x26b820 (animation), 0x3ad940 and 0xb94aa0 (cas `cTSSimOutfitData`).

## 2. Layers

### Layer 0: callee-ready (no open intra-ui-game dependency)

All of these have **zero or one** open external callee; sizes are direct attribution.

Hub bases (most dependents; do first):

| Class | RVA start | B | Dependents | Ext |
|---|---|---|---|---|
| `cTSUIPropertyTable` | 0x744927 | 243 | **49** | 1 fn / 8 B |
| `cTSWinProcGrid` | 0x74644d | 888 | **40** | 0 |
| `cTSWinProcPopup` | 0x748d50 | 339 | 24 | 0 |
| `cTSWinProcBaseObjectDialog` | 0x7c37dc | 211 (61 verified) | 18 | 0 |
| `cTSWinProcUCPSubPanel` | 0x671ce6 | 246 (61 verified) | 18 | 0 |
| `cTSUCPState` | 0x671b29 | 448 | 10 | 0 |
| `cTSWinProcBaseUIDialog` | 0x7baa07 | 85 | 7 | 0 |
| `cTSWinProcCustomerPopup` | n/a | 721 | 16 | 0 |
| `cTSWinProcFileThumbnailGrid`, `cTSWinProcBadgeGrid`, `cTSKissingPointsCodesGrid` | n/a | 0.8 / 2.0 / 3.0 KB | 26 / 27 / 34 | 0 (these are in the L2 catalog SCC; note) |

Leaf services and value types (all ext 0):

`cTSUIPauseIndicator` 2,732 B (0x774b40), `cTSUIAcceleratorManager` 805 (0x72428d), `cTSUIKeyboardAndMouseRouter` 264
(0x741818), `cTSCtrlCreator` 584 (0x678fca), `cTSCursorDynamicW32` 475 (0x682cd4), `cTSWinNotification` 749
(0x6edfad), `cTSUIModeCinematic` 1,458 plus the tiny `cTSUIMode*` set (Live, None, CAS, Buy, Build ... 270-720 B each),
`cTSUICOMDirector` 3.9 KB open (verified base already), `cTSUIThumbnailFactory` (done, lanes 261222zz and 261223f), `cTSWinZoomConePyramid` 2.6 KB,
`cTSUICollegeMajorInfo` 867, `cTSUIPhoneBookEntryNeighbor` 748, `cTSScriptedProgressDialog` 555, and the token filters
above.

Lane 261219ax finished four of these as standalone-shape classes (`src/ui/`, one status group each):
`cTSUIPauseIndicator` (with the handler it builds, `cTSUIPauseButtonHandler`), `cTSUIAcceleratorManager`,
`cTSUIKeyboardAndMouseRouter` and `cTSCursorDynamicW32`. Each hooks only its constructor or factory; every slot and
destructor is trapped. `cTSCtrlCreator` and `cTSWinNotification` remain.

Lane 261220t (Wave 2 U10c) finished four more as standalone-shape classes (`src/ui/`, one status group each,
`tests/ui_u10c.cpp`, 37 RVAs verified, 29/29 mutants killed): `cTSUICollegeMajorInfo` (9 RVAs),
`cTSUIPhoneBookEntryNeighbor` (15 RVAs), `cTSScriptedProgressDialog` (8 RVAs; `cTSUIDialogManager::vf8_24` `0x6c9722`
excluded), and `cTSWinZoomConePyramid` (5 RVAs; `Draw` calls `0x92f060` via `OriginalFunction`).

Larger L0 widgets (one lane each):

- `cTSWinListBox` (0xb66da0, 66 fns, 8.5 KB direct; 17.6 KB with its 8 guessed helpers 0xb65df0..0xb69720; ext 1 fn / 175 B)
  plus `cTSUIWinListBox` 980 B (L1). Header and partial source already exist (`src/ui/cTSWinListBox.*`).
- `cTSWinCalloutBox` 3.1 KB (0xb6b1c0) + `cTSWinMultiIconCalloutBox` 1.5 KB (0xb6d250); the pair is 9.4 KB with
  helpers and has one external function. It unlocks `cTSToolTipManager` (4,961 B, ext 0).
- `cTSWinPersonHead` (12.7 KB incl. helpers, ext 13 fns / 2 KB: this is the only L0 class with real external reach)
  and `cTSUICollectionsSupport` 5.3 KB (ext 1 fn / 87 B). `cTSWinBtn` open remainder 2.3 KB (ext 1 / 402 B).
- Leaf `cTSWinProc*` dialogs with ext 0 (batch by theme in Wave 2): BulldozeDialog 2.0 KB, TutorialDialog 2.4,
  TutorialProgressDialog 3.1, GroupNameDialog 1.8, VacationCollection 3.2, SimlessLotValueUI 3.4, PlaceLotDialog 4.2,
  ProductCustomizationLiteDialog 3.5, TrackItem 2.6, OptionGroup 2.8, GraphicsOptionsDialog 2.5,
  Album{Upload,Shots,BlogBin}Thumbnail and more.
- Tools at L0: `cTSUserToolPlopNeighborhoodObject` 5.8 KB (ext 5 / 599 B), `cTSUserToolBulldozeLot` (**done, lane 261221v**,
  real compiler-generated vtable `0xde8fcc`, `original_calls: []`, incl. `ConfirmAndBulldozeLot` `0x6860b8` and
  `GetLotHighlightStyle` `0x6865fb`; folded slots 5/10/14 overridden without hooking shared bodies),
  `cTSUserToolEvictFamily` (**done, lane 261221ae**, real compiler-generated vtable `0xde9154`, `0x8c` B, all 11 own
  methods incl. `ConfirmAndEvictFamily` `0x68a0ad` and `GetLotHighlightStyle` `0x68a83e`, `original_calls: []`;
  folded 4 B slot 14 `0x6865bc` overridden without hooking shared body), `cTSUserToolNHoodEyedropper` (**done, lane
  261221ae**, real compiler-generated vtable `0xdec65c`, `0x84` B, all 16 own methods incl. all 7 private helpers,
  `original_calls: []`), `cTSUserToolMoveLotToCatalog` (**done, lane 261221ab**, real compiler-generated vtable
  `0xde920c`, `0x84` B, `original_calls: []`, incl. `GetLotHighlightStyle` `0x68ace2` and `ConfirmAndMoveLotToCatalog`
  `0x68af29`; folded slots 5/10/14 overridden without hooking shared bodies);
  `cTSUserToolPlopNeighborhoodObject` leans on the neighbourhood tool base.

### Layer 1: shared services, popups, tool bases

- `cTSWinPieMenu` 6.2 KB direct (9.5 KB with helpers; 0x5c7668), depends on `cTSUIPropertyTable` + `cTSWinPersonHead`.
- `cTSToolTipManager` 4,961 B (0x7cce38), depends on the callout box.
- `cTSUINotificationQueue` 3.7 KB (0x6c5b20; 4.7 KB with helpers), depends on `cTSWinNotification`,
  property table and the notification-presentation strategy.
- `cTSUICommandManager` 3.6 KB (its Lua glue is done, lane 261224m: `docs/subsystems/lua-scripting.md`), `cTSWinSimView` 3.9 KB (ext 9 / 2 KB),
  `cTSWinAnimatedBMP` 3.7 KB, `cTSTutorialParser` 2.1 KB, `cTSAlbumLoader` 1.7 KB, `nTSUI::cScreenGrabber` 2.2 KB.
- Tool base chain: `cTSUserToolUndoable` (1.3 KB; 20 fns at 0x55e183; 27 dependents), `cTSUserToolUndoManager` 792 B
  (14 dependents), `cTSUserToolBuyBuild` 816 B (24 dependents; **done, lane 261221d**), `cTSUserToolGroundBased`
  (**done, lane 261221d**, real EH-prolog ctor at `0x78eabd`), and `cTSUserToolPlaceLotBase` (**done, lane 261221d**,
  with `PlaceLotPreview`, `LoadLotPlopTunables`, `PostNeighborhoodMessage`, `ComputeEdgeRect`, `ClearPreviewScene`;
  non-virtual helpers + small leaves + `cTSNHoodUserToolBase::SetLotToolDisabled` (`0x799c83`) **done, lane 261221s**
  in `UserToolsPlaceLotHelpers.cpp` with `original_calls: []` and 0 `shape.py` findings; 4 pure STL instantiations
  `0x22589e`/`0x5ef0cd`/`0x7accb5`/`0x7aa01f` skipped) -> `cTSUserToolMoveLot` (**done, lane 261221v**, real
  compiler-generated vtable `0xdeb1d4`, `0x12c` B, all 18 own methods + helpers, `original_calls: []`, plus
  `PlaceLotBase` helpers `FlattenBeachEdge` `0x7abce5`, `RemoveRemovableOccupants` `0x7ac426`,
  `UpdateLotTerrainType` `0x7ac78f`, and `SnapRoadsInRect` `0x7ac8f2`) / `cTSUserToolPlaceLotFromInventory`
  (**done, lane 261221aj**, real compiler-generated vtables `0xdeb0d4` +0 and `0xdeb188` +0xe8, `0x12c` B, all 23
  own/ctor/dtor/factory/helper functions `verified`, `original_calls: []`, finishing the `cTSUserToolPlaceLotBase`
  derived tool family; folded QI `0x6ac530`, Release stub `0x6ac743`, and secondary `+0xe8` adjustor thunks
  `0x6ac55d`/`0x6abf81`/`0x6ac748`/`0x6ace3e`/`0x6ad58e`/`0x6ad51f` unhooked) /
  `cTSUserToolPlaceNewLot` (**done, lane 261221ab**, real compiler-generated vtables `0xdeafa0` +0 and `0xdeb054` +0xe8,
  `0x130` B, `original_calls: []`, plus `cTSUserToolPlaceLotBase::AlignSurroundingEdgeOccupants` `0x7aaf1b`; folded QI
  `0x6ac530`, Release stub `0x6ac743`, secondary thunks, and folded `GetPlacementRect` `0x6abfc7` unhooked).
- Object tool, `cTSUserToolObject` (vtable `0xde83fc`, 96 slots, `0x144` B, on `cTSUserToolGroundBased`; the base of
  the inventory, fireplace and other object-placing tools). **Slice 1 done, lane 261223zzd**: the whole layout and slot
  list (`src/ts/cTSUserToolObject.h`), 27 non-virtual members (`cTSUserToolObjectHelpers.size.cpp`), the questions it
  asks about objects and the lot (`ObjectToolQueries`, namespace `objecttool`), what the player may do with an object
  (`ObjectPlacementPermissions`, namespace `placementrules`) and the buy and build tools' shared helpers
  (`UserToolBuyBuildHelpers`); 88 functions, 15,152 B, `original_calls: []`. The tests' world is
  `tests/user_tool_object_fx.h`, meant for the next slice too.
  - It keeps two undo records (`cTSUserToolUndoableObject`, `0x80` B): the object's and its linked one's (an inside and
    an outside variant, definition fields `0xce` and `0xcf`); `mLinkedObjectActive` says which is shown. Further records keep what
    a placement did to walls, floors, heights, foundations and modular stairs.
  - Placement checks take a `SnapState`: with one every reason is filed and the checks go on, without one the first
    reason ends them. The simulation system's flag 41 (a cheat) lifts them all.
  - Held over a container, an object goes into the first of its slots that fits and is free, `mSlotCycle` slots on
    (`objecttool::FindSlotOnTile`); a container's "Slot Redirection" tree may send it to another object's slots.
  - Its undo records (**lane 261224h**, rows in `db/status/cTSUserToolUndoableRecords.jsonl`):
    `cTSUserToolUndoableObject` is a complete class (both vtables compiler-made). Undo and Redo are one function: each
    puts back what was done, so a placed object is taken off the lot and a deleted one stands again; the object itself
    is only destroyed when a record that ended as a deletion is committed or shut down. Placing, moving and deleting
    also tell the rug manager, the elevators above and below, the lights (support changed) and, from the reward panel,
    the career token or the aspiration points; in a business's buy mode a new object is marked for sale.
  - Of the floor pattern, floor elevation and wall records (`cTSUserToolUndoableFloorPattern`, `FloorElevation`, `Wall`)
    the members the object tool calls and all their steps are ours (`0x6b7bc9`, `0x6b7d2c`, `0x6b8419`, `0x6b8480`,
    `0x6b84dc`, `0x6bb444`). The floor pattern and wall records are complete since lane 261226l
    (`main-toolbar-and-tools.md`); the floor elevation's constructor, destructor and own slots are still the original's.
  - Whether a floor corner may be raised or lowered: `floorelevation::CanSetElevation` (`0x7900f0`,
    `src/world/FloorElevationRules.h`), fourteen checks by bit, each its own function; a corner above or below that would
    be pushed along is asked in turn. With a `SnapState` every fault is filed, without one the first ends it.
  - Walls put up and taken down between two points (**lane 261224w**, `src/world/WallPlacement*.h`, namespace
    `wallplacement`, rows in `db/status/WallPlacementHelpers.jsonl`; the tests' world is `tests/wall_placement_fx.h`):
    `PlaceWalls` (`0x793962`) builds a run, a room, a diagonal room or an octagon, `RemoveWalls` (`0x794d6c`) takes a run
    down. The ground under the shape goes to the height of its first corner (`WallPlacementGround.h`); posts go to the
    ends, to every meeting with another wall and to the fence's spacing; awnings a wall cuts through get their pieces chosen
    again and must all find one. The wall and awning undo records' members for this are ours too
    (`cTSUserToolUndoableWall`, `cTSUserToolUndoableAwning`), the rest of both since lane 261226l.
  - Whether a wall may stand, `wallplacement::CanPlaceWall` (`0x79479e`), is only `reimplemented`: it asks the original's
    `0x79484c`, `0x79438f` (stairs and foundations) and `0x794cf4` (with `0x7920cf`, `0x791537` and `0x79207a`, 1.2 KB open).
  - `cTSUserToolUndoableModularStairs` (vtables `0xdec23c` +0 and `0xdec2b4` +4, 29 slots, `0x70` B; **done, lane 261224v**, both tables
    compiler-made, rows with the other records): a flight of stairs is one object record per step, each a child of this one, and one group
    of the object table. Done, it tells every step its neighbours' ids (as elevators are told), groups the objects and has routes go
    round them; undone and redone it only turns between "standing" and "taken", since the children put the objects back. Taking a group
    off the lot asks each piece's own tree for its railings (event `0x30`: 1 none, 4 two) and pays them back at the price of the
    catalogue's railing tool `0x2c7bf690`.
  - Whether a floor may be laid on a tile or taken from it: `floorrules::CanLayFloor` (`0x798a22`) and `CanTakeFloor` (`0x798f5f`),
    `src/world/FloorLayingRules.h`, with the fault codes. Attribute `0x2a` of an object says whether it lets a floor be laid under it
    (bit 0) and whether it can do without one on the ground floor's level (bit 1) or above (bit 9).
  - **Slice 2a done, lane 261224v** (`cTSUserToolObjectSurroundings.size.cpp`, rows in `cTSUserToolObjectHelpers`): what placing an object
    does round it. `FitSurroundings` (`0x682390`) goes over its parts: takes away or lays the floor the part does not want or needs, raises
    a ceiling lower than a wall above wall-tall ones, flattens the ground, digs under a deck; `PlaceEndPosts`, `PickUpStairsAndLandings`
    and `DeleteObjectOf` (the object of a scene model) are the other steps. No code reference to `0x682390` was found, so who calls it is
    still open. `0x679884` is `std::set` code and has no row.
  - **Slice 2b done, lane 261224zj** (`cTSUserToolObjectPlacement.size.cpp`, rows in `cTSUserToolObjectHelpers`): the structures placed
    along with an object. `PlaceFootprintRun` (`0x681de2`) and `PlaceFootprintRoom` (`0x6822de`) put plain walls (id 1) round its
    footprint, as a run into the foundation record or a room into the wall record; `RemoveFootprintWalls` (`0x6801ae`) takes the four sides
    away again at full price. `BuildStairsAndLandings` (`0x6804c1`) is for one object, the pirate ship (placement type `0xb6`): seven decks
    and three flights between parts it knows by GUID (`src/ts/PirateShipParts.h`, shared with `PickUpStairsAndLandings`). The ship's
    direction is its attribute 1 (0, 2, 4, 6; no stairs for others).
  - `objecttool::CreateOwnedObject` (`0x7979df`, `src/ts/OwnedObjects.h`): makes an object at a place and runs its tree
    `CT - Owner Object` with the owner's id. The placement effect `0x4c859106` and the deletion effect `0xacc53dff` are made so.
  - **The class itself done, lane 261225zm** (`cTSUserToolObject.size.cpp`, `...Moving.size.cpp`, `...Records.size.cpp`, rows in
    `cTSUserToolObjectHelpers`; tests `tests/ts_user_tool_object.cpp`): constructor, destructor, factory `0x67b97c` and every slot of its
    own, table compiler-made. The virtual slots stay hooked because the inventory, fireplace and elevator tools' tables are still the
    game's. How a placement goes:
    - Clicked, an object on the lot is taken by `PickUpObjectAt` (slot 68) into one of the two records, as the shown or the linked one, and makes the
      other of the pair for nothing. From the catalogue `CreateUndoables` and `CreateObjectToPlace` do it.
    - `OnCursorMoved` (64) snaps the spot and calls `PlaceAt` (71) only when it changed. `PlaceAt` changes the walls and the ground
      round the spot, then tries in turn a post (`SnapToPost`, 72: posts of walls and fences), a roof (`PlaceOnRoof`, 73), a container's
      slot and the ground.
    - A drag of more than 16 pixels with the button down turns the object by quarters instead of moving it; exactly downwards counts as
      the quarter after, by the original's rounding. The `allow45DegreeAngleOfRotation` setting lets some objects turn by eighths.
    - Released, `CommitPlacement` (76) asks whether the object may stay and be paid for; `RecordPlacement` (78) hangs the walls, floors,
      heights and stairs changed along with it under the object's record and pushes that one. A series goes on with a new object when
      `CanPlaceAnother` (81) says so: never for rewards.
    - Fireplaces and elevators have tools of their own: pointing at one hands over to them (slots 92 and 93).
  - The flights themselves are `stairsplacement` (`src/world/StairsPlacement.h`), see `world-lot.md`, "Flights of modular stairs". It was
    listed as foundation placement; nothing in it is about foundations but the height of a deck.
  - `0x67eaf0` is a folded body (also a slot of `cViewerRefNode`), not hooked.
- Most single-dependency `cTSWinProc*` dialogs (depend only on the property table or a Popup/Grid base).
- `cTSWinProcThumbnail` (**done, lane 261221ar**, real compiler-generated vtables `0xdf8814` +0, `0xdf887c` +8,
  `0xdf88b4` +12, `0x4c` B, 18 own/ctor/dtor/helper/thunk functions `verified`, `original_calls: []`; moved
  `cITSWinProcThumbnail` into `src/ui/cTSWinProcThumbnail.h`, switched `cTSWinTextNotification::LoadLayout` off
  `0x75e6d8` to `new cTSWinProcThumbnail()`; folded slots `0x5bde30` `AsWinProc`, `0x149cf0` `GetWindow`, and
  `0x44cfc0` `SetUseSmallIcon` overridden without hooking).

### Layer 2: mode and screen controllers (SCCs)

These are mutually recursive through virtual dispatch and must be taken as whole clusters, one fixture each:

| Cluster | Open B | Members | Ext |
|---|---|---|---|
| **Thumbnail / game-state SCC** | ~82 KB | `cTSGameStateController` (21.8 KB direct, 31 KB with helpers; 0xc2e7c6), `cTSUIThumbnailService` (23.2 KB direct, 27 KB with helpers; 0x7255c4), `cTSUIThumbnailFactory{Awning,SimHead,Family,Object,SimHeadShadow,SceneBased}`, `cTSSaveLotController` | gamestate 20 fns / 5.3 KB, thumbnail 3 fns / 234 B |
| **Tool SCC** | ~65.6 KB | `cTSUserTool{Elevator,Fireplace,InventoryObject,Awning,FloorPattern,Wall,AutoRoof,Wallpaper}` | via neighbourhood tool base |
| **Catalog SCC** | ~46.7 KB | `cTSWinProcCatalog`, `ProductDescriptionPopup`, `AlbumBlogBin`, `AspirationDescription`, `PanelRelationships`, `MaterialCatalog`, `KissingPointsCodesGrid`, `BadgeGrid`, `WantsCatalog`, `FileThumbnailGrid` | objects (`cTSProduct*` vfs) |
| Live panel pair | ~30 KB | `cTSWinProcLivePanel` + `LivePanelBase` | sim-person |
| Rewards/Inventory/Cart | ~22.7 KB | `PanelRewards`, `Inventory`, `InventoryNew`, `ShoppingCart` | objects |
| Album manager | ~14 KB | `nTSUI::cAlbumManager` + `ViewStoryNeighborhoodWe...` | neighbourhood |
| Dialog wrappers | ~11 KB | `cTSWinObjectDialogWrapper` + `cTSWinPictureDialog` | none |
| Callout pair | ~9.4 KB | (see L0; the pair is its own SCC) | 1 fn |

Also L2: `cTSWinProcMain` 6.3 KB, `cTSTutorialManager` 5.3 KB.

### Layer 3 and up: top-level and debug screens

The class graph runs to about layer 14 (open bytes per layer 0:209 K, 1:251 K, 2:220 K ... 14:279 K, broadly flat).
Chains: `cTSWinActionQueueIcon` (L3) -> `cTSUIActionQueue` (L4) -> `cTSUIBridge` (L5; 6.2 KB direct, 6.7 KB with helpers, 19
dependents, ext 2.6 KB sim-person/objects, the single gate for cross-subsystem calls) -> tool SCC (L6) ->
`cTSUserToolRoof` (32 KB, L7) -> `cTSUserToolHandler` (L8) -> `cTSWinProcBuildPanel` (22 KB, L9), Live panel and
Inventory (L10), up to the Options, Credits, Loading, Movie and debug screens at L11-L14. Top-level screens are
mostly built from already-finished widgets; their cost is size, not novelty. `cTSMainToolbar` and
`cTSUserToolHandler` are done (the section "Main toolbar" in `ui-game/main-toolbar-and-tools.md`).

## 3. Shared fixtures (build once)

Existing: `tests/ui_win_scene_graph_fx.h` (2.2 KLOC, fakes for `cIGZFrameWork`, `cIGZCOM`, `cIGZCmdLine`,
`cIGZWinMgr`, `cIGZMessageServer2`, `cIGZPropertyManagerString`, `cITSMainToolbar`, `cITSUserToolHandler`,
`cITSUIServiceManager`, `cITSUIAcceleratorManager`, `cITSTutorialManager`, `cITSCommonSystem`, `cITSGlobals`,
`cITSGameStateController`, `cITSWinCalloutBox`, scene-graph `cIViewerRefNode` etc.), `tests/ts_win_cheat_console_fakes.h`
(recording `Fake`/`Obj`, `IatGuard`, `COMDirectorOverride`), `tests/gz_win_fixture.h` / `winfx.h` /
`host_wintree.cpp` (window trees), `tests/ts_ui_service_manager*.cpp`, `tests/ts_ui_command.cpp`.

Proposed (consolidate, do not fork):

- **F1 `ui_world` (build in U1, extend later).** Extract the service-fake half of `ui_win_scene_graph_fx.h` plus the
  recording `Fake` from the cheat-console fakes into `tests/ui_world_fx.h`: `cIGZWinMgr`, message server,
  `cITSGlobals`, `cITSUIServiceManager`, a **real** `cTSUIPropertyTable` once U1 lands, accelerator manager, tutorial
  manager, callout box. Every WinProc dialog and widget lane reuses it.
- **F2 `winproc_dialog`.** Window tree from a UI script (using `gz_win_fixture.h`) wrapped with the base chain
  `cTSWinProcBaseUIDialog` / `BaseObjectDialog` / `Popup` / `Grid`; helpers to fire `Msg` and click child controls
  and to compare recorded property-table writes. Covers about 262 dialogs; one build pays for all of Wave 2.
- **F3 `thumb_gamestate`.** Fake `cITSGameStateController`/save-lot/product/sim-head providers for the 82 KB SCC and
  the `cTSUIThumbnailFactory*` family. Only build when Wave 3 starts (U12+).
- **F4 `user_tool`.** Fake `cITSUserToolHandler`, `UndoManager`, ground cursor, `cTSNHoodUserToolBase`, built on
  `ts_user_tool_undoable.cpp` / `ts_user_tools.cpp`; serves U10-U13. Fake the neighbourhood base through its
  existing hook-table slots instead of porting it.

## 4. Lane queue

Model hint: **S** = Sonnet low (mechanical, small, no fixture design), **N** = Neon-class (mid, fixture or mixed ext),
**O** = Opus medium (big SCC, many externals, quirky). Sizes are direct bytes; a lane's `tools/dossier.py` run will
refine them. Each lane is file-disjoint from the others in its wave.

### Wave 1: launchable now (U1..U4)

| Lane | Classes | ≈ KB | Open ext | Model | Unlocks |
|---|---|---|---|---|---|
| **U1 hub bases + F1** | `cTSUIPropertyTable`, `cTSWinProcGrid`, `cTSWinProcPopup`, `cTSWinProcBaseUIDialog`, `cTSWinProcBaseObjectDialog` (open 150), `cTSWinProcUCPSubPanel` (open 185), `cTSUCPState`, `cTSWinProcCustomerPopup` | 3.1 | 1 fn / 8 B | N | ~50 dependents (property table 49, grid 40, popup 24); also builds F1/F2 base |
| **U2 leaf services + filters** | `cTSUIPauseIndicator`, `cTSUIAcceleratorManager`, `cTSUIKeyboardAndMouseRouter`, `cTSCtrlCreator`, `cTSCursorDynamicW32`, `cTSWinNotification`, `cTSUIMode*`, all `cTS*TokenFilter` / `cTSHoverProxyFilter` / `cTSUIToolHotKeyFilter` (**done, lane 261221w**) | ~9 | 0 | S | notification queue (L1); mode switching; a clean batch of finished classes |
| **U3 list box** | `cTSWinListBox` (+8 helpers at 0xb65df0..0xb69720), `cTSUIWinListBox`, `cTSWinSimListBox`, `cTSWinLearnedBehaviorsListBox` | ~19 | 1 fn / 175 B | N | list-heavy dialogs; extends existing `src/ui/cTSWinListBox.*` |
| **U4 callout boxes** | `cTSWinCalloutBox`, `cTSWinMultiIconCalloutBox` (+ helpers; pair is 9.4 KB) | ~9.4 | 1 fn | N | `cTSToolTipManager`; fake `cITSWinCalloutBox` already exists |

`tools/dossier.py` seeds (class names): U1 `cTSUIPropertyTable cTSWinProcGrid cTSWinProcPopup cTSWinProcBaseUIDialog
cTSWinProcBaseObjectDialog cTSWinProcUCPSubPanel cTSUCPState cTSWinProcCustomerPopup`; U2 `cTSUIPauseIndicator
cTSUIAcceleratorManager cTSUIKeyboardAndMouseRouter cTSCtrlCreator cTSCursorDynamicW32 cTSWinNotification` +
filters; U3 `cTSWinListBox cTSUIWinListBox`; U4 `cTSWinCalloutBox cTSWinMultiIconCalloutBox`. Run
`tools/whereis.py` on each: several (`cTSWinListBox`, `cTSWinPersonHead`) already have partial sources in `src/ui/`.

### Wave 2 (depends on Wave 1; U5-U10 launch as their prerequisites merge)

| Lane | Classes | ≈ KB | Ext | Model | Needs |
|---|---|---|---|---|---|
| U5 tooltip + pie menu | `cTSToolTipManager`, `cTSWinPieMenu`, finish `cTSWinPersonHead` | ~25 | person-head 13 fns / 2 KB | O | U1, U4 |
| U6 notifications | `cTSUINotificationQueue`, `cTSUINotificationService`, `cTSUINotificationPresentationStrategy` | ~9 | 0 | N | U2 |
| U7 collections + small services | `cTSUICollectionsSupport`, `cTSUICommandManager`, `cTSTutorialParser`, `cTSAlbumLoader`, `nTSUI::cScreenGrabber`, `cTSWinAnimatedBMP` | ~17 | the Lua glue is done (261224m) | N | shared helper lane (0x57ca80, 0x6225c9); **U7a done (lane 261220e): `cTSUICollectionsSupport` + `nTSUI::cScreenGrabber`** |
| U8 shared-helper mini lane | 0x57ca80, 0x6225c9, 0x22589e, 0x1c981d, 0x549fb0 | <0.5 | 0 | S | none; run before U5-U7 |
| U9 leaf dialogs A (options/tutorial) | Options, OptionGroup, GraphicsOptions, Tutorial, TutorialProgress, Bulldoze, GroupName dialogs | ~15 | 0 | S | U1, F2 |
| U10 leaf dialogs B (vacation/college/lot) | VacationCollection, SimlessLotValueUI, PlaceLotDialog, ProductCustomizationLite, TrackItem, College/PhoneBook value types | ~18 | 0 | S | U1, F2 |
| U11 tool bases | `cTSUserToolUndoable` remainder, `UndoManager`, `BuyBuild`, `PlaceLotBase` + `MoveLot` / `PlaceLotFromInventory` / `PlaceNewLot` | ~10 | nhood tool base ~4 fns | N | F4, nhood base lane; **261221d/s/v/ab/aj done: `BuyBuild`, `GroundBased`, `PlaceLotBase` + helpers (incl. `0x7aaf1b`), `MoveLot`, `PlaceNewLot`, `PlaceLotFromInventory` (finishes `PlaceLotBase` derived family)** |
| U12 NH tools | `cTSUserToolPlopNeighborhoodObject`, `BulldozeLot` | ~10 | 8 fns / ~940 B | N | U11; **261221v/ab done: `BulldozeLot` (incl. `0x6860b8`), `MoveLotToCatalog` (incl. `0x68af29`)** |

### Wave 3: SCC campaigns (U13..U18)

| Lane | Classes | ≈ KB | Model |
|---|---|---|---|
| U13 thumbnail factories | `cTSUIThumbnailFactory*` family (+ thumbnail service when F3 lands); **261222zz done: the two base classes; 261223f done: Object, DeckFoundation, CANHObjects, PhotoBooth and the context** | ~35 | O |
| U14 game state + save lot | `cTSGameStateController`, `cTSSaveLotController` (ext 20 fns / 5.3 KB) | ~31 | O |
| U15 tool SCC | Elevator, Fireplace, InventoryObject, Awning, FloorPattern, Wall, AutoRoof, Wallpaper | ~65 | O (split in two halves) |
| U16 catalog SCC | Catalog, MaterialCatalog, PanelRelationships, WantsCatalog, grids | ~47 | O |
| U17 `cTSUIBridge` + main toolbar rest | bridge (6.2 KB) + toolbar remainder (13.8 KB open) | ~20 | O |
| U18 Live / Build / Buy panels | LivePanel(+Base), BuildPanel, Inventory(New), ShoppingCart, Rewards | ~100 | O (multi-lane) |

Beyond U18: the remaining ~660 KB of `cTSWinProc*` leaf dialogs (batch about 10 per lane, themes Family,
Clothing/Jewelry, Lot/Neighbourhood, Album, Options) and L11-L14 screens (Credits, Loading, Movie, Debug). They are
mechanical once F2 exists. The 283 KB orphan pool is absorbed lane by lane; the coordinator should check
`tools/subsystems.py --summary` after each merge for how much of it remains.

### Ordering rules

1. U1-U4 and U8 in parallel (file-disjoint). U2 is the safest first fill of the finished-class count.
2. U1 before any dialog lane; U4 before U5; U2 before U6.
3. Treat each SCC as one lane per fixture; do not split base/derived across lanes (virtual-dispatch recursion).
4. Anything needing `cTSNHoodUserToolBase` waits on the neighbourhood lane or fakes the four vfs listed above.

## 5. Standalone gate outlook

Current end-of-subsystem check: `ui_tree` standalone gate (window tree). A future ui-game proof would add:

- **`ui_catalog`**: boot standalone, open Buy/Build catalog screens (Catalog SCC U16) and check thumbnails
  and product counts against recorded values. Needs U1, U13, U16.
- **`ui_hud`**: Live panel + main toolbar + notification queue on a loaded lot: toolbar slot set, pause
  indicator, mode switching (`cTSUIMode*` from U2), notification show/hide. Needs U2, U6, U17, U18.
- **`ui_options`** (cheap): Options/Graphics screens round-trip of settings, using only leaf dialogs (U9).
  This is the best first extension because it needs almost no sim-person/objects coupling.

All three should be end-of-subsystem checks, not lane pickers; the ordering above is by dependency.

## 6. Pitfalls and open items

- Shared helpers with zero callers (the 283 KB orphan pool) need call-graph tracing per lane: do not assume
  "no callers" means dead (`docs/lane/understand.md`; recorded-dead column in `docs/verification.md`).
- ui-windowing is almost done (0.7 KB open): `cGZWin*` bases are not a blocker, but `cTSWinProc*` property table
  writes through `cIGZWin` slots must use named slots, not offsets.
- The anonymous-namespace filters and token classes are internal tokens; their names are fine as C++ identifiers
  but any player-facing text stays out of source (`docs/lane/write.md`).
- Numbers drift as lanes merge; regenerate class layers with the method in the header (class-level call graph over
  open work) rather than trusting this page after Wave 1.
