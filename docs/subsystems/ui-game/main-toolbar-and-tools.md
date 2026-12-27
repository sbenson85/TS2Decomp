# ui-game: the main toolbar, the UI modes and the tools

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on `cTSMainToolbar`, `cTSUserToolHandler`, `cTSUIMode*` or a `cTSUserTool*` class.

## Main toolbar, its tool handler and the picture-in-picture (lane 261223zg, 2026-12-23)
`cTSMainToolbar` (0x130 bytes, six vtables from `0xde1cd4`) is done: a class of its own with compiler vtables, every slot,
both `DoMessage`s and every helper. With it: `cTSUserToolHandler` (0x6c, `0xdf9790`), `cTSMainToolbarEventSink` (0xc,
`0xde1c8c`), `cTSWinProcPIP` (0x60, `0xdf9828`, +8 `0xdf989c`), and the free functions of `src/ui/UIQueries.h`,
`src/ui/ElidePath.h` and `src/ui/PaintToolStatics.h`. Sources: `src/ui/cTSMainToolbar{,Mode,Messages,Slots,View,PieMenu}.size.cpp`
and files under the other names.
- **In effect:** only the toolbar's creator and constructor are hooked. The toolbar makes the other three itself, so their
  bodies are reached from our code alone.
- **Messages:** the game's messages (`0x61bc58`) are listed with names in `enum Message` of `cTSMainToolbarMessages.size.cpp`.
  `0xd1` starts the user interface (shortcuts, settings, the tool handler, the undo manager, the event sink, the pause
  indicator, the picture-in-picture); `0xd2` ends it; `0xcc` shows a lot, `0xb7` a neighbourhood. The window manager's
  messages (`0x61b99c`) only make sounds: a window that opens or closes.
- **Settings** come twice: read at `0xd1`, then as messages whose data 2 is the new value.
- **Panel modes** (`SetPanelMode`, `0x621006`): the old mode's object is deleted, the new one made, then the camera, the
  shortcuts and the control panel follow. Mode 7 has no object and no name.
- **UI scripts** ask conditions with message `0x8e9dce8e` (`language`, `mode`, `epInstalled`, `currentNeighborhoodType`, or a
  setting's name).
- **Tools:** a tool is registered on a key, which is a mouse button and the modifier keys held. The handler queues mouse
  events and game messages and hands them out once per frame. A tool may take itself off its key while it is being told
  of one, so removed tools are only dropped afterwards.
- **Picture-in-picture:** follows an object that the main view does not show; its go-to button exchanges the two
  views.
- **Original bugs, kept:** a language name with a space loses its third character (`0x61db30`; a space anywhere else hangs),
  the `language` condition answers "unknown" (`0x61db96`), a species above 3 has its age's number as age group (`0x61c077`).
- **Dropped:** the XBreak checks (`notes/decisions.md, 2026-12-21`).
- **The user interface's cheats** (`src/ui/ToolbarCheats.h`, registered by `0x7731f6` on `0xd1`): 27 commands, nine of them
  only with testing cheats on (`RegisterCheatIfTestingEnabled`). Neighbourhoods and leaving
  (`ToolbarCheatsNeighborhoods.size.cpp`), the lot's class and zoning (`ToolbarCheatsLots.size.cpp`), `simDNA` and
  `simOutfit` (`ToolbarCheatsSims.size.cpp`), switches and picture effects (`ToolbarCheats.size.cpp`).
  - `simOutfit` keeps a parsed option spec and a work outfit's key: type `0xac598eac`, the lot's group, resource
    `0xb0858c5f`. A Sim dressed as another definition (person data `0x77`/`0x78`) has every outfit of that definition told
    that suits its age and gender.
  - Original bugs, kept: `createNeighborhood`'s "optional" type is mandatory; `deleteAllCharacters` never ends for a family
    member who is no neighbor. Not kept: `dumpNPCCount` counts NPC types past its array elsewhere in the frame.
  - Tests: `tests/ui_toolbar_cheats*.cpp`, fixture `tests/ui_toolbar_cheats_fx.h` (`Execute<Cheat>` runs command lines on
    both sides).
- **Build mode's cheats** (`src/ui/BuildModeCheats.h`, registered by `0x7744da` on `0xd1`): `moveObjects`, `deleteAll`+`Walls`,
  `Fences`, `Halfwalls`, `Awnings`, `Objects`, and `individualRoofSlopeAngle`, which sets the toolbar's roof pitch (`+0xb0`).
  All of the `deleteAll*` cheats except `deleteAllAwnings` are one step of the undo; `deleteAllAwnings` can't be undone.
- **Folded slots (never hooked):** the toolbar's `0x577030`, `0x251bf0`, `0x24a310`, `0x24bdc0` and those listed in
  `tests/ui_main_toolbar.cpp`.
- **Fixture:** `tests/ui_main_toolbar_fixture.h`: `Wide`, a fake with 320 slots, each given its arguments and its answer by
  number (`On<21>("b")`); an unset slot names itself.

## Lane 261222q: `cTSMainToolbar` view slots (2026-12-22)

Slots 27, 29, 37, 38, 76, 82 and the helpers `0x61838f` / `0x6206fc` are ours
(`src/ui/cTSMainToolbarView.size.cpp`, `tests/ui_main_toolbar_slots2.cpp`); the rest is in the section "Main toolbar"
above. (Lane 261222x renamed and typed the placeholder slots: `ControllerSlot15` ->
`GetSceneGraphWindow`, `ControllerSlot15Unchecked` -> `GetSceneGraphWindowUnchecked`, `Slot37` -> `GoToObject`,
`Slot38` -> `FollowPerson`, `Slot76` -> `PickLotPoint`, and typed `ShowDialog`'s 5th argument as `ifaces::cIGZWin *`.)
Their purposes are:

| Slot / RVA | Name | Purpose |
|---|---|---|
| 13 `0x61e388` | `GetSceneGraphWindow` | controller's slot 15 (`AsIGZWin`), or null |
| 37 `0x61b1d5` | `GoToObject` | move the view to an object by id (its level, then the camera) |
| 38 `0x61b36c` | `FollowPerson` | make the camera follow a person (`ifaces::cITSPerson *`) |
| 76 `0x61fc26` | `PickLotPoint` | window point to lot point, spiralling outwards until a ray hits ground or floor |
| 80 `0x622554` | `GetSceneGraphWindowUnchecked` | controller's slot 15 without null check |
| `0x61838f` | `QueryCameraInterface` | camera controller's interface by iid |
| `0x6206fc` | `SetLevelViewOverride` | level-view override (`+0xa8`): told to the scene nodes' option face `0x1a34f3f4` |

`GoToObject` asks the object with `FindModelInterface` (slot 9), `FollowPerson` with `QueryModelInterface` (slot 12).

## Lane 261222zh: `cTSMainToolbar` / `cTSCtrlCreator` shape cleanup (2026-12-22)

Replaced all 72 raw `RawSlot` calls in `cTSMainToolbar.size.cpp` (9 -> 0) and `cTSMainToolbarSlots.size.cpp` (63 -> 0)
with typed interface calls (`cIGZMessageServer`, `cIGZPropertyManagerString`, `cITSUIModeObject`, `cIGZWinMgr`,
`cIGZSndSys`, `cITSWinSceneGraph`, `cIGZWinGen`, `cITSSimulator`, `cITSCameraSmoothSims1Controller`,
`cITSCameraControllerManager`, `nTSSG::cIFloorManager`, `nTSSG::cITSSGSystem`, `ifaces::GscObjectTable`,
`ifaces::cIGZWin`) and minimal caller-only `padslots::PadAfter` views (with `// UNKNOWN:` markers where the concrete
interface/slot role is not yet named). Cleaned `cTSMainToolbarInternal.h` (`ptrword: 1 -> 0`, `freefn: 3 -> 0`,
`StateHolder()` typed to `cITSCameraSmoothSims1Controller *`), updated `cTSMainToolbarView.size.cpp` to call
`cIGZWinMgr::DoMessageBox` directly (staying at 0 findings), and renamed `cTSCtrlCreator`'s `UnusedSlot7` to
`UnidentifiedSlot7` (`placeholder: 1 -> 0`).

## Remaining `cTSUIMode*` classes (lane 261221am, 2026-12-21)

Moved the 4 remaining hook-shaped UI mode classes out of `src/misc/DeletingDestructors.*` into real standalone-shape
classes in `src/ui/cTSUIMode.{h,size.cpp}` with compiler-generated vtables (`REGISTER_VT_PAIRS` in
`tests/ui_ts_modes.cpp`), retiring their 4 `OriginalFunction` deleting-destructor stubs and removing
`DeletingDestructors_UIModes` from `tests/deleting_destructors.cpp`:

- **`cTSUIModeCAS`** (vtable `0xde1f94`, `0x8` B): ctor `0x6195a1` (471 B), dtor `0x61a2f9` (219 B), vf0 `0x61ab05`.
- **`cTSUIModeCinematic`** (vtable `0xde1fcc`, `0x34` B): ctor `0x619778` (785 B), dtor `0x61a3d9` (673 B), vf0 `0x61ab24`.
- **`cTSUIModeLive`** (vtable `0xde1f8c`, `0x4` B): ctor `0x619a89` (384 B), dtor `0x61a67f` (274 B), vf0 `0x61ab43`.
- **`cTSUIModeNone`** (vtable `0xde1fdc`, `0x10` B): ctor `0x619c9d` (393 B), dtor `0x61a817` (253 B), vf0 `0x61ab81`.

All 8 ctor/dtor bodies and 4 deleting destructors are `verified` with `original_calls: []` in `db/status/cTSUIMode.jsonl`
(0 `shape.py` findings, 0 `auditlint.py` findings). External virtual callees (`cTSUserToolHandler` slots 6/7/8,
`cTSUIActionQueue` slot 4, `cTSUISimEditor` QI, `cITSUIService10ModeView` slot 18, `GscObjectTable` slots 80/81) are
called through typed interfaces / local `padslots::PadAfter` views. `UIModes_ExtCycle` (800 randomized worlds per mode,
`flags` 0 and 1, `AllocationCounter::Blocks()` zero-leak check) and `UIModes_ExtDeletingFlags` (`0, 1, 2, 3, ~1, ~0`,
random flags, exact freed size verification via `DeleteRecorder`) cover all 12 RVAs.

## `cTSUserToolPlopNeighborhoodObject` & `cTSUserToolUndoableNHoodObject` helpers (lane 261221ao, 2026-12-21)

Reimplemented whole-class `cTSUserToolPlopNeighborhoodObject` (`0xdeb5d4`, 38 slots, `0xf0` B; 26 RVAs including COM
factory `0x6b1a95`, ctor `0x6b1887`, dtor `0x6b1920`, deleting dtor `0x6b19ee`, all 7 overridden virtual slots, and all
15 private helpers `0x6b1c05..0x6b2b94`) plus the 5 recording helpers on `cTSUserToolUndoableNHoodObject`
(`0xdec5cc`, `0x84` B; `0x6bff78`, `0x6bffd3`, `0x6c0099`, `0x6c015f`, `0x6c0225`) in
`src/ts/cTSUserToolPlopNeighborhoodObject.{h,cpp}`, hooked in `src/hook/tables/cTSUserToolPlopNeighborhoodObject.cpp`,
with differential tests in `tests/ts_user_tool_plop_nhood_obj.cpp` (`REGISTER_VT_PAIRS` registered). Folded/inherited
base bodies (`0x60e708`, `0x78d9a2`, `0x145260`, `0x140fe0`, `0x147480`, `0x1474a0`, `0x300a0`) and STL helper
`0x22589e` (`std::vector<CountedRef, GZServiceAllocator>::_Tidy`) are not hooked. All 31 entries land with
`original_calls: []`. Owned statics `TS2_OWNED_STATIC(uint32_t, 10de540)` (`ui_error`) and
`TS2_OWNED_STATIC(uint32_t, 10de604)` (`ui_build_garden_plop`) defined in `standalone/owned_statics.cpp`.

## The ground cursor and the floor visibility tool (lane 261225j, 2026-12-25)

The chain is `cTSUserToolBase` > `OneButton` > `BuyBuild` > `GroundBased` (all `src/ts/UserTools.h`), then either
`cTSUserToolGroundCursor` (`0x68` bytes, `0xdfe584`: the tools that show an effect under the cursor) or a tool of its own
such as `cTSUserToolFloorVisibility` (`0x78` bytes, `0xdea274`).

- **Ground tool slots:** 55 the cursor moves, 56 the button goes down, 57 the button goes up, 58 the cursor moves with the
  button down. Slot 11 is a command of the tool window; slot 49 runs when the tool is put away.
- **The cursor effect** (`+0x64`, counted): the helpers replace, show, hide, move, turn and scale it. Hiding suspends it
  as well. `PlaceCursorEffect` (`0x79b957`) puts it on the ground of the position's level; on a basement level it goes to
  a pool's surface (over a deck foundation's tile) or 0.25 below the wall height above, and 0.75 up where the nearest
  grid corner touches a deck's foundation.
- **Original bug, kept:** `SetCursorEffectScale` (`0x79ba13`) raises the placement's version without its "scaled" flag.
- **Preview and undo:** moving over a new tile takes the last preview back (the record's `Commit`) and shows the new one
  (slot 63), so the world itself holds the preview. Letting go of the button pushes the record to the undo manager and
  starts a new record. Putting the tool away takes back what was not pushed.
- **The record** (`cTSUserToolUndoableFloorVisibility`, `0x60` bytes, `0xdec1ac`) keeps one entry per quarter tile that
  really changed. Undo and redo are the same function: each entry's flag is turned round and set in the world.
- **Tool commands:** 1 and 3 show, 2 and 4 hide; why there are two of each is not known.
- **Not hooked:** the folded slots `0x78db1c`, `0x78d9a2`, `0x78e677`, `0x46a260` and `0x685938`. Our vtables hold real
  members for them.
- **`0x79bcb0`** is the destructor of `cTSUserToolTerrainBrush` (`0xdfe7b0`), not of the ground cursor.

## The wall, floor pattern and eyedropper tools (lane 261225zd, 2026-12-25)

`cTSUserToolFloorPattern` (`0xc0` bytes, `0xde8da8`, a ground tool), `cTSUserToolWall` (`0x128`, `0xde9cb8`, a ground
cursor tool) and `cTSUserToolEyedropper` (`0xa8`, `0xdeb2a4`, a buy/build tool), all in `src/ts/`.

- **Floors and ceilings** are one tool: slot 42 picks the side from what is under the mouse. `floorlaying` holds what it
  does to the lot: lay (`0x798825`, `0x79879c`), lay if the rules allow it (`0x799219`, `0x79919c`), fill a room
  (`0x799296`, over quarters, so that walls and fences across a tile bound it) and level the ground (`0x68513c`,
  `0x685249`). Toolbar slots 52 and 57 are the "quarter tiles" switch, slot
  30 keeps the turn.
- **Previews are in the world:** each preview takes the last one back and builds the new one, as with the floor visibility
  tool. The wall tool has three records, walls, ground and awnings; the last two become children of the first when they
  are pushed, so that one undo takes all back.
- **Wall shapes** (`+0x78`, `+0x7c`, `+0x80`): run, demolish, room, diagonal room and octagon. The octagon has a size and a
  facing, changed by messages. Slot 11 is the tool window's command.
- **Cost and size at the mouse** (`toolindicators`, `0x78e149`..`0x78e7fd`): members of `cTSUserToolBuyBuild`, called by
  every build tool that is still the original's, so they are hooked.
- **The eyedropper** asks `PickElement` for one of floor, ceiling, wall pattern, object, wall part and awning, highlights it
  and, when the button is let go, posts `0xac4dffc4` with the tool that makes it and the pattern, id or guid. Slots 57 to
  60 are what `cTSUserToolSledgeHammer` and `cTSUserToolRoofAngle` change, which derive from it. The hooks on its
  constructor, destructor and inherited slots date from when those two were the original's.
- **What may be taken:** listed products only, and objects that can be moved and are sold. A deprecated wall pattern is
  taken by a tool that takes unlisted patterns (slot 57), a deprecated floor never is. An object is asked whether it is
  linkable (one of its behaviours runs) whether or not the answer matters.
- **Original bugs, kept:** the answer whether a tile of a room can be levelled is not used (`0x685249`); a record made while the
  button goes down lays at once (`0x685551`); leaving the octagon or the diagonal room does not bring the run's cursor back
  (`0x692097`).
- **Not hooked:** the folded slot `0x6ae134` (also `cTSUserToolObjectForSale`'s) and slot 59 `0x6aec1f` (4 bytes).

## The terrain tools and their undo records (lane 261225zg, 2026-12-25)

Raising, lowering, smoothing and painting the terrain. Both tools have two bases: `cTSUserToolTerrainBrush` at +0 (`0x64`
bytes, `0xdfe7b0`, 8 slots) and `cTSUserToolGroundCursor` at +0x64, which is the face the game holds.

| Class | Size | Vtables | Made by (class id) |
|---|---|---|---|
| `cTSUserToolTerrainSculpt` | `0x14c` | `0xde9690`, `0xde96b4` | `0x68f1e1` (`0x2b96e8ed`) |
| `cTSUserToolTerrainPaint` | `0x16c` | `0xde9830`, `0xde9854` | `0x6903b0` (`0x4b85c71b`) |
| `cTSUserToolUndoableFloorElevation` | `0x68` | `0xdebd0c` | `0x6b87d1` (`0x6c167887`) |
| `cTSUserToolUndoableTerrainSculpt` (derives from it) | `0xc4` | `0xdebda0` | `0x6b934e` (`0x0c167839`) |
| `cTSUserToolUndoableTerrainPaint` | `0xa0` | `0xdebe3c` | `0x6b9e09` (`0xec6b0dd1`) |

- **The brush** is an 8-bit image, turned by an angle and scaled to a side in tiles. `ApplyAt` (`0x79bd09`) finds the
  vertices under it row by row (`0x79c2ad`), samples the image and calls one vertex action on each: a pointer to one of slots
  1 to 6 (raise, lower, smooth, unknown, add paint, remove paint). It keeps the rectangle of the vertices that changed. A
  stamp may cover 200 rows; the game's largest covers 40.
- **A stroke:** the button going down makes a record (from the COM class) and stamps; moving and the tick (slot 13) stamp
  again when the interval has passed: 100 ms for the sculpting tool, an ini value for the paint tool. Letting go pushes the
  record to the undo manager when it holds changes. A shutdown in the middle of a stroke pushes the sculpting tool's record
  but not the paint tool's.
- **Sculpting:** the tool's argument names the mode and the catalogue's product gives the brush's image and strength.
  Heights go to whole multiples of a level step. The outermost corners of the lot stay as they are (`IsInnerCorner`,
  `0x68f3c9`). Command 3 inverts raise and lower, not smooth.
- **Painting:** one image, strength and interval for all paint tools, loaded once (`LoadStatics`, `0x690e4e`). Paint does not
  go where a floor lies or where the terrain is above the ground's grid. A vertex has at most three layers.
- **The records pay as they go:** a change costs when it is made, and is refused, with an error on the cursor, when the family
  can't pay. Undoing exchanges the world's values with the record's and gives the money back.
- **Original bugs, kept:** the brush cuts a row's crossing with a turned side to a whole tile before it scales it to vertices
  (`0x79c3de`); the water level before a change is read after it, so undoing leaves the water (`0x6b91b6`); a corner that
  could not be lowered for want of money still adds to the height paid for (`0x6b97af`).
- **Still hooked** from when the water tool was the original's: `0x79bc7c`, `0x79bcb0`, `0x79bd09`, `0x79c45b`, `0x79c548`,
  `0x68f3c9`, `0x6b82e6`, `0x6b835b` and `0x6b87c1`. Nothing of the game's calls most of them now.
- **Not hooked, no row:** `0x79c53b` (`ShutdownBrush`, folded with `cRZHTTPPing`'s slot 4) and `0x6b55bd` (`SetCostPerUnit`,
  folded with a setter the roof angle tool uses).
- **Tests:** `tests/ts_user_tool_terrain_{brush,sculpt,paint}.cpp` and `tests/ts_user_tool_undoable_terrain.cpp`, on
  `tests/user_tool_terrain_fx.h` and `tests/user_tool_terrain_tool_fx.h`: random walks through a tool's slots, comparing
  what it told the world and what it holds after every step.

## The awning, garden plot and modular stairs tools (lane 261225zi, 2026-12-25)

Three tools under `cTSUserToolGroundCursor`, whole classes: `cTSUserToolAwning` (`0xdea130`, `0xc4` bytes),
`cTSUserToolGardenPlot` (`0xdeb8dc`, `0xc0`) and `cTSUserToolModularStairs` (`0xdea414`, `0x128`), 63 slots each. Only the
factories (`0x6982e6`, `0x6b431d`, `0x69a37e`) are hooked: they are the only makers, so the rest runs through our objects.

- **Shared by the two area tools** (`src/ts/cTSUserToolAwningParts.h`): the area between two grid corners, the see-through
  box that shows it (green or red) and the commands (1 create, 2 demolish; a mode chosen during a drag waits for its end).
- **The main window's displays** (cost and size): the originals `0x78e149`, `0x78e154`, `0x78e7c8` and `0x78e7ee` belong to
  every build tool and are `toolindicators` (`src/ts/cTSUserToolWallFloorIndicators.h`).
- **Awnings:** the preview is the change itself, on two records (heights and awnings) that are taken back when the cursor
  moves on. An awning spreads to the tiles beside the area that have the same one, up to the next wall; one of another kind
  there, a corner that may not move or something in the way of a pole takes all of it back.
- **Garden plots:** a plot is an object of one tile. The drag only asks; letting go places a plot on each tile, or takes
  away the empty ones that play no animation, each on a child of one record.
- **Stairs:** a rest timer posts a message a quarter of a second after the cursor stops; slot 3 then shows where a flight
  from there would end. Slot 3 answers true for that message only. Slot 13 can show the steps one by one, but nothing in the
  class turns that on (`+0xe0`).
- **Where a flight ends** (`src/ts/cTSUserToolModularStairsFlight.h`, `0x796a7c`): level by level down to the lot's lowest,
  tile by tile from the top, until the ground meets the flight and can be made level there.
- **Original bugs and oddities, kept:** `0x796f18` asks about the deck at the left back corner for the right one too. The
  search asks twice whether a step may stand, for two different faults, so the second shows only if the answer changes.
  Fault `0x70` (ground not level) never reaches the report, because the first tile always leaves another fault.
- **Not hooked:** the folded slots `0x698134` (38) and `0x6968e9` (55), one body each for both area tools.
- **Tests:** `tests/ts_user_tool_awning.cpp` and `ts_user_tool_garden_plot.cpp` on `tests/user_tool_awning_fx.h`;
  `ts_user_tool_modular_stairs.cpp` and `ts_user_tool_stairs_flight.cpp` on `tests/user_tool_stairs_fx.h`. The narrowings
  are in the files' headers and the rows' notes.

## `cTSWinProcUITool`, the developers' UI browser (lane 261225h, 2026-12-25)

`src/ui/cTSWinProcUITool.{h,size.cpp}` is the whole class (`0xde7c9c` 26 slots at +0, `0xde7d08` at +8, `0xb4` B) with its
search filter `cSearchFilter` (`0xde7c94`). It is the window procedure of a window that lists every window on screen as a
tree. The selected one gets a red frame, its details as text (type, procedure, memory, caption, place), a check box per
window flag and edit boxes for its place and size. There is a bookmark list, a search by window id, and "Track Mouse",
which selects the window under the mouse on each tick.

- **In effect:** only the COM factory `0x675df2` is hooked. It is the only maker of the class, so all the other functions
  run as ours through its objects (`"in_effect": "callers"`, the originals trapped) and there are no adapters.
- **Life:** `OnGenMessage5` gets the script's window, takes its controls by id, anchors them and puts the frame (a
  `cIGZWinFlatRect`, window id `0xc9e9580`) in the main window; `Refresh` reads the tree anew. A tree node's data and a
  bookmark's data are plain window pointers; the window manager is asked whether one still exists before it is used.
- **Memory figures** (`AddMemoryUsage` `0x6777f0`): bytes of the buffers windows draw into, the part of them that goes to
  the screen directly (one buffer between the window and the main window), and the images the controls hold. The caption
  adds the draw system's totals: cIGZDrawSystem slot 18 is asked for `(&count, &bytes)` of all buffers, and this build's
  answers false without writing them, so that total is 0.
- **Oddities kept:** the search's option check box (`0xe2`, hidden) is never stored (`0x677f6b`), so with it on every
  search would start again. The three window manager switches (`0xc2`..`0xc4`, slots 56-61) do nothing in this build.
- **Tests:** `tests/ui_winproc_ui_tool.cpp`, on the world of `tests/ui_clothing_dialogs_fx.h`.

## Decks, foundations, pools and stages, and the roof pattern (lane 261225zj, 2026-12-25)

What the deck tool (`cTSUserToolDeckFoundation`, below) and the terrain, wall and floor tools call to change the lot,
with the record that undoes it, and the whole roof pattern tool.

- **`src/world/DeckFoundationHelpers.{h,size.cpp}`** (namespace `deckfoundation`): `BuildDeck` (`0x79f4b8`) and `RemoveDeck`
  (`0x79f674`) take a catalogue id and two corners and do everything in turn: which quarters have the deck, the level
  ground, the floor under a pool hidden, useless walls down, walls round the outline up, the floor on top, and the objects
  that hold it up. Each step puts one record among the children of the deck's record. The two do not take the steps in the
  same order.
- **Levels:** the area is on the level the deck is built *from*. A pool's deck and walls are one level below it, a
  foundation's or deck's floor one above; a stage's floor is on it.
- **Deck ids** (what `GetDeckFoundation` answers) treated apart: 3 is a pool, 4 a stage, `0xffffffff` none; 5 counts as a
  pool when walls are weighed (`DeckKey`, `0x79e4f9`), what it is is not known.
- **Walls:** a wall stands where the decks on its two sides differ. Stages stay out of it: they and the other kinds do not
  take each other's walls. When a wall may not go, `RemoveDeck` takes back what the record holds and answers false; the
  reason is in the report.
- **Supports:** the product says the layout (every so many tiles, along the walls, at the corners), the object and the
  object for the levels above the ground. Along the walls they stand half a tile inside; each stretch is walked once,
  marked by the wall graph's flags.
- **The record** (`cTSUserToolUndoableDeckFoundation`, `0x60` bytes, `0xdec07c`) keeps one entry per quarter that really
  changed. Its price is a quarter of the deck's per quarter, less what the deck there was still worth; `Do` sets the
  children's cost to 0 (`cTSUserToolUndoable::MakeChildrenFree`, `0x78eeb1`), so walls and floors are in the price.
- **The roof tool** (`cTSUserToolRoofPattern`, `0x58` bytes, `0xdeabbc`) does its work in `Init`: it switches the toolbar to
  the roof view, lays the pattern and pushes the record; `Shutdown` gives the old view back. The record
  (`cTSUserToolUndoableRoofPattern`, `0x64` bytes, `0xdec374`) changes the lot's pattern and replaces the five roof
  materials by copies with the pattern's textures.
- **Original bug, kept:** the roof record takes changes back oldest first (`0x6bef68`), wrong for more than one; the tool
  never puts in more than one.
- **`0x6b83c8`** (`AdjustCorner`) is a member of `cTSUserToolUndoableFloorElevation` in the original; it moves there when
  that class's lane has landed.
- **Hooked:** the three COM factories, `BuildDeck`, `RemoveDeck`, `IsDeckWall`, `IsOutsideArea`, `AdjustCorner` and the
  record's `PriceOf` (the deck tools call these); the rest runs through them, the originals trapped.
- **Tests:** `tests/deck_foundation_helpers.cpp` runs every step on a made-up lot with decks, walls and their graph.

## The deck foundation tool (lane 261225zp, 2026-12-25)

`cTSUserToolDeckFoundation` (`0x1fc` bytes, vtable `0xde9f30`, factory `0x693eb7`) builds and removes decks, foundations,
pools and stages by dragging out their area. `Init` takes a catalogue id and copies what it needs of the product.

- **Files:** `src/ts/cTSUserToolDeckFoundation.size.cpp` is the tool (its life, the drag, the cost, the preview),
  `src/ts/cTSUserToolDeckFoundationRules.size.cpp` says what may be built and removed. `DeckElevation` (`0x79d2a0`) and the
  rule for one tile of a stage (`CanRemoveStage`, `0x79d401`) are `deckfoundation`'s; walking over an area's tiles and
  collecting faults is shared with that file's steps.
- **Slots:** 11 the mode (1 to 4: build, remove, and both a level higher; it waits while the button is down), 56 the button
  goes down, 58 the drag, 57 it goes up, 50 the drag is given up, 55 the cursor moves with no button down.
- **The drag:** `UpdateArea` (`0x696e62`) puts the two corners in order, asks the rules, shows the cost or the errors and the
  size, colours the floor and puts a box as high as the deck into the scene. `mMayPlace` is its answer; the button going up
  only acts on it. The rectangle's far corner is not in the area, a diagonal one is made of quarter tiles.
- **Levels:** the area is on the level the deck is built from: one below the floor pointed at, but for upward modes, stages
  and the ground. A pool's is the cursor's, not below the ground.
- **The rules** change nothing but the report. The original stops at the first fault when it has none to fill; ours goes on,
  with the same answer.
- **What a stage minds:** another deck (`0x9c`), objects standing on it (`0x96`) and walls on it (`0x97`) keep it from going.
  On the ground it does not go over a deck or foundation, under one or on a slope.
- **Original bugs, kept:** removing a rectangular pool also asks about the row and the column beyond it (`0x694207`); the
  diagonal box's normals are twice too long (`0x6938a5`); `Init` does not check that the catalogue has the product
  (`0x693f7e`).
- **Not identified:** the attribute bit that lets an object stand where a pool is dug (`0x2a`, bit `0x200`), and the
  object kind that keeps a stage from being built (8).
- **Hooked:** the factory, `RebuildFloor` (`0x697ecc`), `DeckElevation` and `deckfoundation::CanRemoveStage`, which other
  tools of the game call. Slot 55 (`0x6968e9`) is folded with two other tools' and has no hook.
- **Tests:** `tests/ts_user_tool_deck_foundation.cpp` and `..._rules.cpp`, on the made-up lot of `..._fx.h`.

## The sledgehammer, the roof angle tool and the undo records of looks, pools and roofs (lane 261225zt, 2026-12-25)

`cTSUserToolSledgeHammer` (`0xb8` bytes, `0xdeb3d0`) and `cTSUserToolRoofAngle` (`0xc4`, `0xdeba2c`) derive from
`cTSUserToolEyedropper`: they pick a target as it does and act on it when the button is let go. Both also take roofs through
slot 58 (`PickRoofAt`, `RoofPicking.h`, once per tool in the original); target kind 7 is a roof, which `PickElement` never
answers.

- **The sledgehammer** has one step per kind of target. Each makes a record, has the rules take the thing away, and pushes the
  record or shows the reasons. A wall pattern belongs to what the wall is part of: a deck's or foundation's (ids `0x10`,
  `0x17`) or a pool's takes the floor beside or above it instead (`0x6b02bc`).
- **`DemolishFloor`** (`0x6af51d`) also takes decks, foundations, stages and pools. A pool goes when nothing is in the way and
  walls may stand round it (`0x6b0c88`). A curved pool is four tiles at a quarter of the price.
- **`DemolishRoof`** (`0x6afeee`): roofs that meet were built as one, so all that are as high at the point go together, on the
  roof's level and those beside it. Round types (7, 8, 9, 22) go alone.
- **Selling** (`ObjectSale.h`): an object that may not be moved because it holds something has its contents sold first, each
  with a record that is undone before its parent's. The roof record has the same for what hangs from a ceiling, without an
  elevator's walls. Elevators and linked objects (a fireplace's chimney) take their neighbours along.
- **An elevator's walls** (`CornerObjectWalls.h`) are bare segments on the sides its attribute `0x67` names; they stay where
  another elevator needs them.
- **The roof angle tool** gets the slope, rise over run, in `Init`, and refuses types that have no other slope or only one
  within limits.
- **Records:** pools (`cTSUserToolUndoablePool`, `cTSUserToolUndoableCurvedPool`) and roofs (`cTSUserToolUndoableRoof`) are on
  or off the lot, and undo and redo are one function that turns that round; ids change when something comes back. The roof
  record also moves what hangs below to the new ceiling, or sells it (`0x6be7c3`, `0x6bea55`). Designs
  (`cTSUserToolUndoableObjectDesign`) and models (`cTSUserToolUndoableObjectModelSwap`) keep their objects.
- **The roof angle's record** (`cTSUserToolUndoableRoofAngle`, factory `0x6c0ce8`) is in "The last of the undo records".
- **Hooked:** the seven COM factories and what the roof, elevator and object tools still call (`PriceOf`, `ListWallsOf`,
  `HasObjectWithWalls`, `RemoveBareWall`, `GetModel`). Not hooked: slot 59 of both tools (4 bytes) and `SetSlope`
  (`0x6b55bd`), folded with a setter of the terrain sculpting tool.
- **Tests:** `tests/user_tool_roof_target_fx.h` puts roofs under the mouse, `tests/user_tool_sale_fx.h` has the rules run on
  objects that hold each other, `tests/user_tool_sledge_hammer_fx.h` stands in for what takes things away.

## The roof tool's helpers (lane 261226c, 2026-12-26)

Group `RoofHelpers`; what `cTSUserToolRoof` ("The roof tools" below) and the sledgehammer do to the lot beside the roof itself.
Sources: `src/world/RoofHelpers.{h,size.cpp,cpp}` (walls, removal, small rules) and `src/world/RoofPreview.{h,size.cpp}` (the
heights and texture coordinates of the roof under the mouse).

- **Roof walls** (wall id 3) close a roof's open sides. Straight roofs have them on both sides of the gable
  (`PlaceGableWalls` `0x7a844e`), diagonal ones on two sides of the diamond (`0x7a7e6c`); a half roof also at its high end
  (`0x7a8067` for the diagonal ones). None goes up where other roofs are over both of its ends.
- **`RemoveRoofs`** (`0x7a8958`) asks for every roof wall first, and does nothing when one may not go. Then walls and roofs go,
  and the roofs next to them get walls where the removed ones had closed them: along their open sides, in the removed roofs'
  areas, where the roof reaches the ceiling (`WallLocators.h`).
- **`ORIGINAL-BUG`** (`0x7a77bb`): looking for the roofs next to a removed one, the original writes a diagonal roof's box over
  the removed roof's. Every diagonal roof on the list counts as a neighbour, and the ones after it are compared with it.
- **Preview heights** follow the roof types' builders (`cBaseDiagonalRoof.h`) at 0.08 above the ground; the pagoda, not raised,
  reads the same two settings.
- **Hooked:** what the roof tool calls. In effect through its callers: `PlaceDiagonalWalls` (`0x7a7231`) and the steps of
  `RemoveRoofs`. `0x14c5b0` (7 bytes, an index set to 0) is folded across iterators and written inline.
- **Tests:** `tests/roof_helpers_fx.h` is a lot that keeps the walls put up and taken down.

## Elevators, objects for sale and the inventory's object tool (lane 261225zx, 2026-12-25)

Three relatives of the object tool (`cTSUserToolObject`, `ui-game/campaign-map.md`), whole classes in `src/ts/`:

| Class | Vtable | Size | COM factory (class id) | Base |
|---|---|---|---|---|
| `cTSUserToolElevator` | `0xdea6cc` | `0x148` | `0x6a06ef` (`0xf02c1336`) | `cTSUserToolObject` |
| `cTSUserToolInventoryObject` | `0xde8580` | `0x144` | `0x67b938` (`0x4f5e3d96`) | `cTSUserToolObject` |
| `cTSUserToolObjectForSale` | `0xdeb784` | `0x58` | `0x6b34eb` (`0xf07476b1`) | `cTSUserToolBuyBuild` |

- **Elevator:** while the tool is in use, a marker (`elevatorPlacementMarker`, or `...Doors` for one with a footprint)
  floats 3.1 over every elevator on the lot; message `0x90abebd5` makes them anew. All markers hang under one node.
- **Where it may go** (`LinesUpWithOthers`, `0x6a0524`): on the level above and on the one below, other objects that
  bring walls stand on all four of its tiles or on none. None below is refused for a model whose definition word `0x4c`
  is 2: it only goes on top of another.
- **Its walls** (id 300) are built as it is placed and taken down as it is picked up, except where another elevator stands
  on both sides of one. The walls taken down are a child, undone first, of the elevator's record (slot 95); so slot 94,
  which commits them on their own in the object tool, does nothing here.
- **For sale:** the object under the mouse is the target. Its own trees decide: `CT - Is Sellable?`, `CT - Is Display
  Empty`, `CT - Custom Wholesale Price`, and the click runs `Debug - Toggle Sell Bit`. Attribute `0x6a` has the result: bit 0
  for sale, bit 1 out of stock. Attribute `0x69` keeps what the business paid.
- **Money:** putting an object up gives the family back full price minus wholesale price; taking it off costs that again,
  and is refused when the family can't pay. Objects with a wholesale price of their own change hands for nothing.
- **Price levels** (`DescribePriceLevel`, `0x54cda0`): the level 1 to 7 whose factor makes the price of the wholesale price;
  8 is a price of the player's own. The names are entries 1 to 8 of string table `0x12d`.
- **Original bugs, kept** (`ORIGINAL-BUG` in the source): the for-sale tool leaves the highlight on its target when it is
  put away (`0x6b34b0`), and after a click (`0x6b3b99`).
- **Inventory:** `Init` takes a variant with an object's id and has the tool pick that object up. Command `0x918c559d` posts
  `0xb18c57ae` with the id, so the object goes back. Nothing is bought, so slots 51 and 82 to 85 all answer no.
- **Hooked:** the three factories, `DescribePriceLevel` (the standard action tool calls it) and `PostObjectToolChosen`
  (`0x69ec5e`, the fireplace tool's slot 50 calls it); the rest runs through the factories' objects, the originals trapped.
- **Not hooked:** folded slots `0x6ae134` (for sale, slot 50), `0x69bca2` and `0x140fe0` (elevator, 93 and 94), `0x147480`
  and `0x18a7a0` (inventory). They are overrides of ours, tested through the tables.
- **Original calls:** none (`0x6a010d`, `0x6bb7ae`, `0x7ddae0` switched to `cornerwalls::*` from 261225zt; `0x54d1c0` switched to `business_ui::PriceLevelFactor` from 261225zn at merge).
- **Tests:** `tests/ts_user_tool_object_derived_{elevator,sale,inventory}.cpp`, on the object tool's world.

### Next: `cTSUserToolStandardAction` (B4c)

The fourth class planned with these is about 16 KB with its callees, so it has a lane of its own. Vtable `0xde9374`, `0x54`
bytes, factory `0x68be6a` (`0xc6c4c442`), constructor `0x68b641`, destructor `0x68b6ca`.

- **Own slots:** 3 `0x68bdb7`, 4 `0x68c50a`, 5 `0x68e207`, 7 `0x68b753`, 8 `0x68c624` (3,818 B), 15 `0x68be9c`, 16
  `0x68b734`.
- **Helpers:** `0x68b782` (1,265 B), `0x68bf4c` (579 B), `0x68c265` (546 B).
- **Larger callees, none ours yet:** `0x7e9e40` (4,228 B, only called by `0x68c265`), `0x68dce7` (1,312 B, by `0x68b782`),
  `0x68d50e` (1,127 B, only by `0x68c265`), `0xc24eb0` (217 B), `0x68c18f` (214 B), `0x68bea2` (170 B), `0x68db5b` (106 B),
  `0x54b300`, `0x68c56a`, `0x68c601` (35 or 36 B each).
- **Small ones:** `0x68bc73`, `0x68e260`, `0x68daa9`, `0x68dc28`, `0x7e1850`, `0x68c58d`, `0x68d9e1`, `0x68d975`, `0x68dbc5`,
  `0x68da51`, `0x68c4c1`, `0x68c487`, `0x68dcae`, `0x68c554`.

## The fireplace tool (lane 261226p, 2026-12-26)

`cTSUserToolFireplace` (`0x20c` bytes, vtable `0xdea534`, class id `0x2b607fe7`, COM factory `0x69d44c`) is the object tool
(`cTSUserToolObject`) for fireplaces: a fireplace never stands without a chimney, and the tool puts that up and takes it down
with it. Source: `src/ts/cTSUserToolFireplace.{h,size.cpp}`; status group `cTSUserToolFireplace`.

- **The parts are objects of the catalogue.** The product (`cITSProductFireplace`) names four besides the fireplace: the
  segment, one per level; the top, for the pieces over a roof; the lowest top (`...TopFP`, UNKNOWN: what FP is); and the
  segment for a foundation. A part's own link tree says which of four kinds it is (`PartKind`) and what is under and over it.
- **A chain** is all of it, linked from the bottom to the top. A fireplace (kind 1) stands in front of the chimney's
  segment of its level, by the step of its facing, and counts as the part under it. A column (kind 4) stands in the
  chimney's own place, under all of it. The parts hear about their neighbours by event `0x23`.
- **While it is moved** (`PlaceAt`, `0x69f2fc`) the whole chimney is made anew each time: up through every level with a
  building or a roof on it, then down to the first room or roof under the fireplace, or to the ground. The top reaches 2 over the
  roof (`TopRoofHeight`); with no roof it is one part on the next level, for which the lot grows by a level if it may. Everything
  a chimney goes through must let it (bit 0 of attribute `0x2a`), and no wall may run between the fireplace's own tiles.
- **In front of a chimney that is there,** the tool puts up none. When the button goes up (slot 57), the chain's parts are taken
  away and made again with the new fireplace under the chimney's segment; at the top parts, these give way to a new chimney.
- **Picking up** a chain's only fireplace, or a column, takes the chimney along. Out of a longer chain, the rest is made again
  without it (`RebuildRest`, `0x69c66d`), with the same looks, prices and things in the slots. A chimney's segment stands for
  the fireplace under it. What the mouse holds is a new object at the old one's price.
- **One undo step:** the fireplace's record gets the parts taken away and made again as children before it, and the new chimney's
  as children after it (`PushRecords`, `0x69ea0f`). Selling puts them under the first removed part's record instead.
- **Original bugs, kept** (`ORIGINAL-BUG` in the source): when a new chimney for a chain is refused half way, the parts put up
  so far stay on the lot (`0x69ce13`), and the caller goes round to the bottom of the chain and makes it again (`0x69bfed`).
- **Hooked:** the factory; the rest runs through its objects, the originals trapped. Folded slots 81 (`0x147480`) and 93
  (`0x69bca2`) are overrides of ours, tested through the table. The elevator tool's `PostObjectToolChosen` (`0x69ec5e`) was hooked
  for this class's slot 50 only.
- **Tests:** `tests/ts_user_tool_fireplace.cpp`, on a lot of its own (`tests/ts_user_tool_fireplace_fx.h`: a chain of parts of
  one to three tiles, a catalogue of fireplaces, tiles that list what stands on them). No original calls.

## The camera tools and the small Build-mode tools (lane 261225zs, 2026-12-25)

| Class | Bytes | Vtable | What it does |
|---|---|---|---|
| `cTSUserToolCameraRightClick` | `0x434` | `0xde8858` | a click moves the camera to what is under the mouse; holding the button lets it drift |
| `cTSUserToolCameraMiddleClick` | `0x40` | `0xde88f4` | turns the camera with the mouse |
| `cTSUserToolCameraHandDrag` | `0x30` | `0xde8990` | the ground follows the mouse |
| `cTSUserToolFloorLevel` | `0x94` | `0xde94ac` | makes the floor between two tiles level |
| `cTSUserToolFlattenLot` | `0x54` | `0xdeada8` | brings the lot's ground to the street's height |
| `cTSUserToolStairsRailing` | `0x68` | `0xdeb68c` | puts railings on stairs and takes them away |
| `cTSUserToolSelectSim` | `0x1c` | `0xde92bc` | a click on a Sim has the player control them |
| `cTSUserToolDebug` | `0x30` | `0xde8acc` | the developers' tooltip about a tile or a wall |

The camera tools share `cTSUserToolCameraBase` (`0x2c`, `0xde87bc`); `cTSUserToolFloorLevel` alone derives from
`cTSUserToolFloorElevation` (`0x70`, `0xdfe698`). `cTSUserToolWater` waits for the terrain and water records.

- **The camera tools move nothing themselves.** They send events to the active camera controller, and only a
  `cITSCameraSmoothSims1Controller` takes them. `cTSUserToolCameraBase` finds the controllers when it gets its window.
- **Drifting:** faster the further the mouse is from where the button went down; within 8 pixels it is still a click. The
  cursor is an arrow drawn at the angle of the way there, pixel by pixel (`0x684020`), in a `cTSCursorDynamicW32`.
- **Turning** hides the mouse, puts it back after each move and ignores the move that makes; a picture stands where it was.
- **Levelling the floor:** the height comes from the corner of the first tile away from the mouse. While the button is down
  each tile shows whether it can be levelled; the preview is in the scene only, the record is made when it goes up. A corner that
  may not move is left out and not paid for. The price is per corner and level, rounded.
- **Flattening the lot** happens in `Init`, as with the roof pattern tool; the price is the levelling tool's.
- **Railings** are models of the stairs: the object's own tree answers event `0x30` with the number (1 none, 2 left, 3 right, 4
  both), and `0x2f` sets it. The record is `cTSUserToolUndoableObjectModelSwap` (`0x60` bytes, `0xdec53c`, ours from 261225zt).
  Modular stairs change as a group, unless something stands on a step. The two kinds of stairs face opposite ways.
- **Hooked:** the eight COM factories (the record's `GetModel` at `0x6bfc18` is hooked in `cTSUserToolSledgeUndo`).

## The standard action tool (lane 261226b, 2026-12-26)

`cTSUserToolStandardAction` (`0x54` bytes, vtable `0xde9374`, class id `0xc6c4c442`, factory `0x68be6a`) derives from
`cTSUserToolBase` and is the tool in use outside build and buy mode: it lights and names what is under the mouse, and
a click offers an object's interactions, sends the selected sim somewhere or asks about another lot.

- **Files:** `src/ts/cTSUserToolStandardAction.size.cpp` is the tool, `cTSUserToolStandardActionLot.size.cpp` the
  click on another lot (part of `0x68c624` in the original), `StandardActionQueries.*` the free questions about sims,
  objects and the lot, `GoHerePlacement.*` where a sim can stand.
- **The cursor** (`UpdateCursor`, `0x68b782`): use or talk where the selected sim has interactions, go-here on the
  lot's ground and on modular stairs, use in open air when the sim's tree `0x5d4` says it can go there, and use with
  the lot's or family's name over the imposter of another lot. Pets and sims that act on their own get the plain one.
- **Going to a point** (`GoHere`, `0x68c265`): one of four invisible marker objects is made (ground, pool, open air,
  road), put as near to the point as objects (`0x7e9e40`, 0.4 tiles) and walls (`0x68d50e`, 0.45) let a sim stand, and
  clicked for the sim, or named in the click on the stairs it stands on. A click may use the marker up; one that is
  left becomes the sim's temporary object.
- **A click on an object** sends message `0xc0` with the object's id, and the marker's. The shift key is kept in state
  flag `0x2000` of every part of the object, where the interactions' trees read it.
- **The tooltip** (`UpdateObjectTooltip`, `0x68dce7`) names sims, articles for sale (with the price and how it
  compares), sold-out signs, plants (with an icon for their state) and the doors of hotel rooms and flats (with who
  lives there); with a toolbar switch everything, with its id.
- **Another lot** (`VisitLot`): community lots, hotels and the family's own vacation home are visited through the
  travel object's trees (`0xccae6590`, `CT - Goto Community Lot`); for any other the tool asks whether to play the
  family that lives there, and whether to save first. The setting `clickableLotImposters` turns this off, and so does
  the tutorial.
- **Deep snow** hides the go-here cursor: a box with an x-ray material shows the ground through it.
- **Original bugs, kept:** a diagonal wall moves the point along itself and not away (`0x68d50e`); the family being
  played is used unchecked while a lot is (`0x68ccce`).
- **The out-of-stock sign:** `ObjectPlacement`'s `IsTreeBoundObject` (`src/sg/cObjectPlacement`) tests for the same
  object id and is misnamed.
- **Not ours yet:** `0x54cda0`, the text for a price level, called as the original by `DescribePrice` (`0x68bea2`).
- **Hooked:** the factory alone.
- **Tests:** `tests/ts_user_tool_standard_action.cpp` (the slots, some steps each) and `..._queries.cpp`, on the world
  of `..._fx.h`.

## The water and curved pool tools, and where a wall may stand (lane 261225zzb, 2026-12-26)

| Class | Size | Vtables | Made by (class id) |
|---|---|---|---|
| `cTSUserToolWater` | `0x13c` | `0xde99fc`, `0xde9a20` | `0x691286` (`0x8b71a04c`) |
| `cTSUserToolUndoableWater` | `0xcc` | `0xdebecc`, `0xdebf34` | `0x6ba822` (`0xec167805`) |
| `cTSUserToolCurvedPool` | `0x88` | `0xdeaa74` | `0x6a964d` (`0x716b1084`) |

- **The water tool** digs ponds with the terrain brush, a near twin of the sculpting tool: a stamp ten times a second, one
  record a stroke. Every stamp puts the ground under the brush one level step down (`DigVertex`, `0x6918dc`), and the
  record then lets the terrain make the water level round the corners that moved (`UpdateWater`, `0x6ba62c`). A corner
  costs each time it is moved.
- **The curved pool tool** places a quarter circle in a square of 2x2 tiles. Moving with the button down turns it (0, 2, 4 or
  6), the button going up builds it. What is built is an ordinary square of pool, whose record is then given a quarter of its
  price, and a record that puts the curve on top; that one (`cTSUserToolUndoableCurvedPool`, class id `0xd16c8884`, vtable
  `0xdec49c`) is still the original's, and `src/ts/cTSUserToolUndoableCurvedPool.h` declares only the two slots used.
- **Its rules** (`src/ts/cTSUserToolCurvedPoolRules.size.cpp`, namespace `curvedpool`) are the deck tool's for a pool, with
  one more: `FitsBeside0`, `2`, `4` and `6` say which pools may lie beside the round and the straight sides.
- **`wallplacement::CanPlaceWall`** (`0x79479e`, `src/world/WallPlacementRules.size.cpp`) now has all its parts: the site
  (`FitsSite`, `0x79484c`: on the lot, level, supported, dry, off the road, no other wall in conflict), the objects round it
  (`IsClearOfObjects`, `0x794cf4`) and the ground (`SuitsGround`, `0x79438f`). Which kinds of partition exclude each other
  comes from the catalogue (`KindsExcludedOnEdge`, `0x7ef9f0`, and `KindsExcludedAtEnds`, `0x7ef3d0`).
- **Original bugs, kept:** turning a curved pool while removing brings back the building cursor (`0x6a9844`); removing one
  looks one row and column too far (`0x6a94e3`); a fence on a foundation is reported without a look whether there is a report
  (`0x7943d1`); the rule for objects lets the wall graph write over the wall it is asked about (`0x792278`).
- **Hooked:** the three factories, `cTSUserToolUndoableWater::ClassId`, `curvedpool::AngleOf` (`0x7a7b19`, the roof tool uses
  it), the wall rules and the catalogue's and the road's queries; the rest runs through them, the originals trapped.
  The water tool's slot 49 is folded with the sculpting tool's (`0x68f14f`) and has no hook.
- **Tests:** `tests/ts_user_tool_water.cpp`, `tests/ts_user_tool_undoable_water.cpp` (on the terrain tools' fixtures),
  `tests/ts_user_tool_curved_pool.cpp` (on the deck tool's made-up lot) and `tests/wall_placement_can_place.cpp`.

## The last of the undo records, and the tool for the object editor (lane 261226l, 2026-12-26)

| Class | Size | Vtables | Made by |
|---|---|---|---|
| `cTSUserToolUndoableRoofAngle` | `0x64` | `0xdec70c`, `0xdec774` | `0x6c0ce8` |
| `cTSUserToolUndoableNHoodObject` | `0x84` | `0xdec5cc`, `0xdec634` | `0x6bff98` |
| `cTSUserToolUndoableWall` | `0x74` | `0xdebf5c`, `0xdebfc4` | `0x6bb219` |
| `cTSUserToolUndoableAwning` | `0x60` | `0xdec10c`, `0xdec174` | `0x6bcde8` |
| `cTSUserToolUndoableFloorPattern` | `0x64` | `0xdebc7c`, `0xdebce4` | `0x6b7bf4` |
| `cTSUserToolUndoableWallpaper` | `0x60` | `0xdebfec`, `0xdec054` | `0x6bc1fe` |
| `cTSUserToolInvokeEdith` | `0x1c` | `0xde8ebc` | `0x685f50` |

- **Undo and redo are one function** in all of them but the wallpaper's: what is in the world and what is in the record
  change places. Commit does it once more and, but for the roof angle, forgets the changes.
- **Wallpaper:** until `Do` the patterns are only shown in the scene (`mIsInWorld`), and `Do` puts them in the world. Undo
  goes through the sides backwards, redo forwards. A half wall's default pattern comes from its wall face.
- **Walls** taken down go up again by kind (`worldwalls::AddWallOfKind`) and the other way round, and the change is
  announced once: as fences when nothing else changed, else as walls, with the pools marked when a pool's wall was among them.
- **Neighbourhood objects:** a deleted one comes back as a new occupant. A move that was only started stays as it is.
- **`cTSUserToolInvokeEdith`** opens the object under the mouse in Edith, the developers' object editor.
- **Original bugs, kept:** an awning tile changed twice in one record does not get its first awning back
  (`ExchangeAwnings`, `0x6bcf75`); a side papered twice in one record does not get back what the first pattern cost
  (`SetPattern`, `0x6bc024`).
- **Hooked:** the seven factories and the wallpaper's `SetPattern`, which the original's tool calls; the rest runs through
  them, the originals trapped.
- **Tests:** each record's own file (`tests/ts_user_tool_*.cpp`), on `tests/user_tool_undoable_fx.h`.

## The wallpaper and design tools (lane 261226t, 2026-12-26)

| Class | Size | Vtable | Made by (class id) |
|---|---|---|---|
| `cTSUserToolWallpaper` | `0x94` | `0xde9dcc` | `0x693071` (`0x49876dc3`) |
| `cTSUserToolObjectDesign` | `0x60` | `0xdeb4e4` | `0x6b1129` (`0xec606749`) |

- **The wallpaper tool** covers the side of a wall that is under the mouse, or a run of walls, while the button is down.
  Its record (`cTSUserToolUndoableWallpaper`, class id `0xec167813`) only shows the patterns in the scene; the button going
  up hands it to the undo manager, which puts them in the world, and starts a new one. Stripping is covering with the
  pattern the catalogue's wall is built with (`DefaultPattern`, `0x79c5de`; `blank` without one).
- **Its mode** comes from the tool window through slot 11: commands 1 to 4 are cover a wall, strip a wall, cover a run, strip
  a run. The constructor does not set it.
- **A run** (`CoverRun`, `0x79c76b`) goes round the wall graph both ways from the wall under the mouse, up to the first side
  that has another pattern than that wall. The world still has the old patterns meanwhile, so sides done already don't end it.
- **Fences** have a wall of their own, id `0x12d`, in partition graph 10 (walls are in 7), and always take a pattern.
- **Slot 12** tells the tool that something else changed the walls: the record then reads again which patterns it is to give
  back (`0x6bc236`), unless the change is the tool's own push.
- **The design tool** highlights the object under the mouse when it has a part to design. A click (down and up on the same
  object) runs the design dialog; what is picked goes to a `cTSUserToolUndoableObjectDesign` with the price that the
  catalogue has for the tool itself. While the dialog is up the highlight is off, and it doesn't come back until the mouse has
  been over something else.
- **In an apartment** both tools keep to the rooms of the player's own; the design tool also takes the apartment's door.
- **Slot 50** of the design tool puts it away and asks for the tool that places objects.
- **Hooked:** the two factories; the rest runs through them, the originals trapped. `0x2279f0`, `0x3736d0` and `0x458280`
  are folded bodies and have no hook.
- **Tests:** `tests/ts_user_tool_wallpaper.cpp` (a ring of walls, the record a stand-in) and
  `tests/ts_user_tool_object_design.cpp`.

## The roof tools (lane 261226zc, 2026-12-26)

| Class | Size | Vtable | Made by (class id) |
|---|---|---|---|
| `cTSUserToolRoof` | `0xe0` | `0xdea8bc` | `0x6a273b` (`0x8b79eee4`) |
| `cTSUserToolAutoRoof` | `0x54` | `0xdeacac` | `0x6ab701` (`0x8d3de5db`) |

Sources: `src/ts/cTSUserToolRoof.{h,size.cpp}` (the class, the cursor, the drag), `...RoofPreview.size.cpp`,
`...RoofRules.size.cpp` (rules and prices), `...RoofBuild.size.cpp`, `src/ts/cTSUserToolAutoRoof.{h,size.cpp}` and
`src/world/RoofOverlap.{h,cpp}` (two convex quads over each other, `0x7ff6c0`). Status group `cTSUserToolRoof`.

- **Kinds and types:** a tool stands for one roof of the catalogue (`Kind`, 0 to 0x20). What a drag makes of it is a
  `RoofType` (`tRoofObject::mType`, `0x6a8543`). They have other numbers. A mansard is a hipped roof until it is 7 tiles wide
  and deep; three kinds are the same octagon.
- **Straight or diagonal:** the mode that the toolbar gives through slot 11 swaps a kind for its diagonal one
  (`DiagonalKindOf`, `0x6a24af`). The swap waits for the next drag (`mNextKind`).
- **Dormers** (kinds 6 to 11) are not dragged out. A click puts one down a level up, on plain walls of its own, two tiles deeper
  than wide; dragging or the keys turn it by quarters.
- **The preview** is a shape under a node of its own at the height of the ground, built again whenever the corner under the
  cursor changes. It has the heights of a roof that is not on the lot (id -1).
- **The rules** (`CanBuild`, `0x6a2a35`): under 1840 tiles, on free tiles, no glass roof over or under another, not below the
  ground, and walls possible under the open sides. When the drag ends also: no object under it that is higher than the roof,
  where every object counts as high as a wall.
- **The price** (`PriceFor`, `0x6a7a95`) is by the tile, with the walls under the open sides, less what the roof walls that go
  were worth, and a mansard's floor on top.
- **Removing** takes the roof under the cursor and all that meet it at the same height at that point, one level down to one
  up. Round ones (types 7, 8, 9, 22) go alone.
- **The auto roof tool** does its work in `Init`. The catalogue's number is twice the kind of roof (0: remove all), and 1 more
  to leave the old roofs. It roofs every level with `roofgeometry::PlaceAutoRoof` and undoes it all when the family cannot pay.
- **Original bugs, kept:** the preview's node keeps the empty shape of every drag (`0x6a74e4`); diagonal gable ends are checked
  as walls without a length, at two corners only (`0x6a19cf`); an octagon's depth is compared with the lot's width
  (`0x6a6da3`); a shape that cannot be drawn still gets a price (`0x6a4245`); greenhouses show the cursor that builds while
  removing (`0x6a714c`).
- **UNKNOWN:** attribute `0x2a`, whose top bit makes `0x6a25c8` pass an object over.
- **Hooked:** the two factories; the rest runs through them, the originals trapped.
- **Tests:** `tests/ts_user_tool_roof*.cpp` and `tests/ts_user_tool_auto_roof.cpp`, on the lot of
  `tests/ts_user_tool_roof_fx.h`.
