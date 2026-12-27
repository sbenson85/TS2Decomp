# ui-game: object, group, price and sub-neighbourhood dialogs

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on one of these dialogs. The dialogs that make and show a photo album are in
`thumbnails-and-album.md`, "The photo album dialogs".

## Object dialogs (lane 261223ze, 2026-12-23)
The two dialogs a behaviour script opens for an object. Both are made by the COM, take their script's request in `Bind`
and give an answer the script asks for afterwards (`cITSObjectDialog`). Real classes with the compiler's vtables; every
slot, constructor, destructor, creator and helper is done, `original_calls: []`.

| Class | Size | Vtables | On |
| --- | --- | --- | --- |
| `cTSObjectDialog` | `0xf8` | `0xde18a4` | `cITSObjectDialog` |
| `cTSWinProcMultiObjectSelectDialog` | `0x14c` | `0xdefe68`, `0xdefefc` (+8), `0xdeff10` (+0xc) | `cRZWinProc4` |
| `cTSUIMultiObjectSelectEntryObject` | `0x3c` | `0xdeff84`, `0xdeffa0` (+8) | `cRZUnknown` |

- **`cTSObjectDialog`** is the plain one: a title, a message with a picture, and one to three buttons or a line of text.
  Course: `SetTarget`, `Bind` (`0x6159ce`), `Show` (`0x616523`, which has a `cTSWinObjectDialogWrapper` made and fills it in,
  `0x6161a5`), then slot 3 with the button pressed. The state is 0 before, 1 while open, the button's id (2 to 4) once
  answered and 5 when closed without an answer or used. Without an answer the last button is pressed after a timeout, a
  base time and more for each character, from the tuning constants (owned statics `0x10dc514` and `0x10dc518`).
- **`cTSWinProcMultiObjectSelectDialog`** has the player move objects between a list of the available and a list of the
  chosen. The request is in the target's arguments: 0 the object that owns the lists, 1 the index of its list of object ids,
  2 whether the next list says which are chosen, 3 whether the one after that has values, 4 the largest value. The ids
  chosen replace the first list on accept. A row's key is the object's guid and its cell's data the dialog, for the
  comparator `0x6f6eb1`.
- **The parameters** of the dialog primitive both read are `src/ui/DialogPrimitiveParameters.h`: string table `0x12d` of the
  script's file, the object's or the globals' (group `0x7fd46cd0`), and entries that come from the target's arguments.
- **ORIGINAL-BUG:** `0x6159ce` copies the object's catalogue name for the title and clears it again (`0x615b72`), and never
  shows the icon a script names: it puts an empty copy over the name just loaded (`0x615d5a`). `0x6f6877` takes the
  values from the owner's list 1 when the script gives no list of the chosen. **Ours checks:** the same function reads
  through its own vector of entries for a list that is not given (`0x6f693b`, `0x6f6978`).
- **Folded slots (overridden, never hooked):** `0x148fb0`, `0x151900`, `0x149c60`, `0x254bc0`, `0x60d707`, `0x46390` and
  `0x142860` of the plain dialog; `0x6f6b44` (slot 3), `0x6f6feb`, `0x6dae25`, `0x1f9910`, `0x300a0`, `0x6f6dd0` and
  `0x6f6de0` of the other; the getters and setters of the entry, `0x6f7410` and `0x1d12a0` among them.
- **STL, not reimplemented:** `0x5799b0`, `0x5798a0`, `0x47b780`, and `0x6df2de` are `push_back`, its emplace into spare
  capacity, and its reallocating emplace of `std::vector<int16_t, GZServiceAllocator>` (elements of two bytes built through
  the placement `operator new` `0x141357`, at most `0x7fffffff` of them, growth by half); `0x243a5b` and `0x2226e7` are the
  counted-reference vector helpers.
- **Fixture:** `tests/ui_object_dialogs_fx.h` adds to the phone's world object selectors with their files, a COM that makes
  what a test gives it, canvases and a draw context, and `Body`, which runs a function that is no slot through its hook row.

## Group, price and sub-neighbourhood dialogs (lane 261223zb, 2026-12-23)

`cTSWinProcManageGroups`, `cTSWinProcSetPriceDialog` and `cTSWinProcSubNeighborhoodPreview`, each a real class on `cRZWinProc4` (+0),
with the two info classes of the first: 113 functions hooked, no original called. Shared fixture: `tests/ui_dialog_previews_fx.h`
(a list box with rows, keys and orders; property-table styles; texts), over `tests/ui_sim_dialog_fx.h`.

**`cTSWinProcManageGroups`** (`0x11c` B; tables `0xdeec20`, own face `0xdeecb0` at +8, `cITSObjectDialog` `0xdeecc4` at +0xc): the groups of
Sims a Sim can call. `cTSWinProcPhoneGroupDialog` derives from it.
- **A group is an inventory token** of the neighbourhood (`LoadGroups` `0x6e7ff0`, `SaveGroups` `0x6e9100`): properties version, id, index of
  the name in the neighbourhood's string table, member count, then two words a member. The names are the keys of three things: the
  tokens loaded (`mSaved`), the groups changed (`mChanged`, all that is saved) and the groups shown.
- **Closing is what saves:** accepting (`0x6e8aa3`) writes only the changed groups: a token for a new one (added to the inventory before
  its properties are set), a purge flag for a deleted one, whose name in the string table is emptied.
- **Who can be listed** (`CanBeListed` `0x6e7e6d`): a child or older without bit 0 of person data `0x44`. With the perk
  `Head For Numbers` everyone in the neighbourhood, else the Sims the caller knows, from the UI bridge (`LoadNeighbors` `0x6e7414`).
- **Leaving a group** (`0x6e8c42`) asks first when the caller is the one to go; a group no other playable Sim is in goes with them.
- **Original bug kept:** Enter is looked for in the message's modifiers, not its key, so it never accepts (`0x6e7976`).
- `cTSUIGroupInfo` (`0x38` B, `0xdeed5c`) and `cTSUIGroupNeighborInfo` (`0x94` B, `0xdeecfc`) are its records, on `cRZUnknown`.
- The name dialog (`cTSWinProcGroupNameDialog`) answers through `OnGroupNamed` (`0x6e87b3`) and `OnNamingCancelled` (`0x6e879a`).

**`cTSWinProcSetPriceDialog`** (`0x64` B; tables `0xdef248`, `cITSObjectDialog` `0xdef2cc` at +8): the price of something in a shop.
- **Two pages:** seven levels alone, or with a typed price (argument of the calling tree). A level's price is the base price times
  1 + a hundredth of the level's constant, rounded to the nearest (`LoadPrice` `0x6ee054`).
- **The answer** (`ApplyPrice` `0x6ee41a`): the price in the object's own table, in the number kind it had there, and in the tree's
  arguments as ten thousands and rest; or the level's constant alone when the tree says not to store it.

**`cTSWinProcSubNeighborhoodPreview`** (`0x7c` B; tables `0xe03588`, own face `0xe035f4` at +8): choosing a neighbourhood attached to another.
- **Its script and title** are named by an index script `0xcc870a1b` under `Script_<kind>_<category>` and `TitleText_<kind>_<category>`,
  the second a text reference `table,entry,group` (`GetTextReference` `0x744d24`). Kinds 5, 6 and 7 share one list.
- The story in the text box goes to the selected neighbourhood whenever another is selected or the dialog closes, also on cancel.
- **The script owns the window** (`Choose` `0x7dbabf` never calls `SetOwnsWindows(false)`, unlike the price dialog's `LoadWindow`): the last
  release of the control set tears the window down and `OnGenMessage6` forgets the selection. So the set is kept through the modal loop
  and released (`0x7dbefd`) after the choice is read (`0x7dbec4`); the index script's set goes earlier, before the dialog's is loaded (`0x7dbbcb`).
- **Original bug kept:** the list's scroll bar is given no arrows though they are loaded and asked for (`0x7dba1e`).

**Folded bodies, never hooked, ours only in our tables:** groups `0x18a7a0` (slot 25), `0x6e70ed` (27), `0x2309ea` (28), `0x6e90f5` (object
dialog's 10), `0x6e7c75` (the find of a map by id, also in the catalog), `0x6e95e7` (name setters), `0x148260`; price `0x6eef25`
(slot 7), `0x140fe0` (29), `0x300a0`, `0x4735b0` (object dialog's 13), `0x6edfad`, `0x3736d0`; preview `0x7cf578` (`QueryInterface`).

**Library code, never hooked:** vectors and maps `0x5a9480`, `0x5ef0cd`, `0x6e6411`, `0x6e647b`, `0x6e6507`, `0x6e68da`, `0x6e6907`, `0x6e6957`,
`0x6e9da1`, `0x6e9dd1`, `0x6e9df7`, `0x6e9e2f`; `0x1e6a40`, `0x744992` (`unordered_map` clear).

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| groups `mNeighbors` | `std::map` by person data id | constructor (head), `AddNeighbor` | `LoadNeighbors`, `OnGenMessage6` clear; destructor | CRT `new` |
| groups `mSaved`, `mChanged` | `std::map` by name | constructor (heads), `LoadGroup`, `MarkChanged` | `ClearGroups` `0x6e7141`; destructor | CRT `new` |
| groups `mGroups`, `mCandidates` | `std::vector` | `LoadGroups`, `LoadNeighbors` | `ClearGroups` / `OnGenMessage6`; destructor | CRT `new` |
| record +0x30 `mMembers` | `std::set<int32_t>` | constructor (head), `AddMember` | `ClearMembers`; destructor | CRT `new` |

## The custom content dialog: `cTSWinProcCustomObjectDialog` (lane 261224zf, 2026-12-24)
The dialog behind the game options' "custom content" button (`0x651388` builds ours directly). A real class on
`cRZWinProc4` (`0x84`, vtable `0xdf95c4`): every slot, the constructor, destructors, helpers and the list's comparator are
ours, `original_calls: []`; `0x76b181` is the package list's `std::vector` destructor (library code).

- **Course:** `LoadDialog` (slot 26) loads UI script `0xfffffff2` and makes the dialog its window's procedure; the
  window's first message (slot 6) reads the list's look from child `0xcccc` and builds the list; `ShowModal` (slot 27) runs
  `ReadCustomObjectSettings` and goes modal when there is custom content or it is forced, and tears the window down either
  way.
- **The list** holds one row per package of `cTSObjectFolder::GetPackageInfos`. A row's cell data is the dialog and its
  key the package's index, for `CompareRows` (`0x76ae88`): marked packages first, then by file name without case.
- **Marked** (the warning icon) are packages that replace neighbourhoods' or shipped resources, or hold behaviour, tables
  or constants with no object of their own.
- **`CustomContentObjects.txt`** is written in the folder of app option `0x4d4896ba` on every read: a header from string
  table `0xfa`, the marked packages' descriptions, then the others'. Entry `0x27` serves both as that header and as the
  behaviour warning, as in the game. Settings: `disableCustomObjects` (written by the two buttons),
  `customObjectsDisabled` (which of the controls show) and `customObjectsDialogVerbose` (kinds, definitions and the names
  behind each warning).
- **DEVIATION(init):** the row height and icon column width start at 0 in ours; the game leaves them unset until the
  window's first message.
- **Test:** `tests/ui_win_proc_custom_object_dialog.cpp`: seeded whole runs over one fake world, comparing every call,
  the object after each step and the written file; our slots are entered through the vtable and the hook adapters in turn.

## The college major dialog: `cTSWinProcSetMajorDialog` (lane 261224zm, 2026-12-24)
0x5c bytes, vtables `0xdee228`, +8 `0xdee2ac`, +0xc `0xdee2c0`; COM class `0x6e9f5bef`, factory `0x6de1b3`. A `cITSObjectDialog` like
those above: `Bind` (`0x6deeb0`) finds the student by the object's neighbour id, `Show` (`0x6def01`) loads window script
`0xcc16a50a`, fills it and runs it modally. Every slot, constructor, destructor and the factory is done, `original_calls: []`.
- **Majors** have the ids 1 to 11; the button of one is `0xc000` plus its id. `cITSUICollegeSupport` (service 10 of the UI's)
  knows them by id and by the guid of their object, which person data `0xaa` (low word) and `0xab` (high word) hold.
- **`ShowMajor`** (`0x6de8fa`) fills the panel with the major's description, courses and skills and slides it out from under the
  buttons; the same major again slides it back. `OnTick` (`0x6df207`) moves it by a `cTSCameraSmoothFloat` and widens the window
  with it, never below the width it had (+0x34).
- **`AcceptMajor`** (`0x6de340`) writes the guid to the neighbour and, when they are on the lot, to the person.
- **DEVIATION(init):** `0x6de055` leaves +0x30 to +0x3c unset; each is written before it is read.
- **Folded slots (overridden, never hooked):** `0x6de199`, `0x5d6cc9`, `0x1f9910`, `0x145520`, `0x169f60`.
- **Fixture:** in `tests/ui_winproc_set_major_dialog.cpp`, on top of `tests/ui_sim_dialog_fx.h`.

## The object selection dialog: `cTSWinProcSelectItemsDialog` (lane 261224zn, 2026-12-24)
The modal grid in which the player picks one or several objects that a behaviour script offers. A real class on `cTSWinProcGrid`
(0x1d0, vtables `0xded024`, +8 `0xded0f8`, +0xc `0xded10c`, +0x160 `0xded120`, +0x164 `0xded13c`; COM class `0x6cb2591d`, factory
`0x6caf7d`), with `cTSWinProcObjectThumbnail` (0x30, vtables `0xded174`, +8 `0xded1dc`) for its cells. `original_calls: []`.

- **From the script:** the target object's arguments say whether the objects cost the family money (0), whether several can be
  picked (1), how many (2) and the bar's maximum (3). The objects are those of list 0 of the bound object; accepting writes -1 over
  each id that was not picked. Dialog types `0x2b` to `0x2d` use script `0xabba9100` and the prices of a business, the others `0x2cb242f6`.
- **Prices** (`GetObjectPrice` `0x6cb047`): in a business the sale price of an object for sale, else its value; otherwise the catalogue's,
  or the value when the catalogue lacks it. With one choice only, what is picked is given back before the next is judged.
- **The callout** (`cTSWinProcProductDescriptionPopup`, script `0x49063005`) describes the object picked last. The dialog passes
  whether the lot is a community lot to its `SetIsForCommunityLot`.
- **State** (the object dialog's slot 7): 1 while open, 2 accepted, 4 cancelled, 5 when the script closes it. `Accept` (slot 9) cancels.
- **Cells:** a toggle button, the object's picture and a background of four columns (disabled, plain, ...). A toggle goes to the
  dialog as command `0x0cb38ba4` with the object's id; one too many is refused and its button goes up again.
- **ORIGINAL-BUG:** the grid's vertical margin is read from `kItemMarginX`, so `kItemMarginY` has no effect.
- **Folded, never hooked:** `0x5d722c`, `0x1f0e90`, `0x6cb66d`, `0x6cb580`, `0x230120`, `0x6cb578`, `0x22fca0`; cell `0x147a30`.
- **Test:** `tests/ui_winproc_select_items_dialog.cpp`: whole runs over the inventory panel's world, with seeded choices.

## The windows of a Sim's own business (lane 261225zn, 2026-12-25)
The Open for Business windows about employees, customers and prices, all real C++ classes with `original_calls: []`. The three
that the game makes by class id come from hooked COM factories; everything else is made by them.

| Class | Size, vtables | Factory |
|---|---|---|
| `cTSWinProcManageBusiness` | 0x180, `0xdef468`, +4 `0xdef488`, +8 `0xdef49c` | `0x6f2701` |
| `cTSWinProcHireEmployeesDialog` | 0x110, `0xdef140`, +8 `0xdef1b0`, +0xc `0xdef1e8` | `0x6ec66a` |
| `cTSWinProcDressEmployeeDialog` | 0x9c, `0xdef338`, +0xc `0xdef3b8`, +0x20 `0xdef3f0` | `0x6ef5e2` |
| `cTSWinProcNeighborGrid`, with `cTSWinProcCustomerGrid` and `cTSWinProcEmployeeGrid` | 0x190 / 0x198 / 0x198, `0xdef504`, `0xdef610`, `0xdef71c` (faces +8, +0xc, +0x160) | none |
| `cTSWinProcSimThumbnail`, with `cTSWinProcCustomerThumbnail` and `cTSWinProcEmployeeThumbnail`: the grids' cells | `0xdefa0c`, `0xdefa7c`, `0xdefaec` | none |
| `cTSWinProcEmployeePanel` / `cTSWinProcBuildBusinessPanel` | 0xc8, `0xdef828` / 0x60, `0xdef890`, +8 `0xdef8fc` | none |

- **The business's window** has a line that shows the rank, the value or the profit (a click goes on to the next) and five pages, of
  which one is open at most: rank, finances (six days of profit bars), employees, customers, prices. It learns of changes by
  messages, and hides itself on a lot without a business. The prices page works in buy and build mode only, so opening it goes to
  buy mode and closing it goes back.
- **The grids** sort with those on the lot first (`0x6f1323`; **ORIGINAL-BUG:** two that are alike come before each other). A click on
  a neighbour moves the camera there (`0x6f1db2`), the other button follows them (`0x6f3c42`); in the employees' grid a click
  selects. The customers' grid shows the loyalty popup after half a second (`cTSWinProcCustomerPopup`).
- **Price levels:** 1 to 7; `0x54d1c0` reads their factors once from the behaviour constants `0x158`. The buttons are down up to the level
  in use, the name and the picture are those of the level alone.
- **The hiring dialog** gets the candidates' ids in the stack object's array 0 and leaves the ids of those hired there. A fair wage is the
  answer of the tree "CT - Business - Get Fair Wage" (`0x54d400` for a person, `0x54d310` for a neighbour, who may be away).
- **The dressing dialog** edits a copy of the employee's work outfit; saving gives it the first free number of the lot's work outfits and
  files the lot's bin in the catalogue.
- **Shared helpers, hooked because other windows call them:** `cTSUISkillsCtrl` (0x2c: ten skill bars), `cTSUISimViewCtrl` (0xc: the
  view of a Sim with its camera buttons), `CASComponentList` (0xc; the sim editor's `0x7c763a` empties the vector ours fills, `0x6fbb98` frees it) and
  four functions of `business_ui`.
- **Verified, not hooked (folded across unrelated classes):** `0x6ecca6` (the same code serves `cTSWinProcFindRoommateDialog`), `0x7c4c87` (`cTSWinProcCameraCtrl::AttachTo`, folded with `0x6f891b`'s unrelated 0x1a0 grid).
- **DEVIATIONs:** init (`cTSWinProcNeighborGrid::mLotNumber`), leak-fix (`0x6f1f97`), domain (the rounding in `0x54d090`).
- **Tests:** `tests/ui_business_manage.cpp`, `ui_business_hire.cpp`, `ui_business_dress.cpp`, `ui_business_helpers.cpp`; the worlds are in
  `ui_business_fx.h` and `ui_business_manage_fx.h`.

## The collection dialogs: making, picking and sorting (lane 261225zza, 2026-12-26)
The four dialogs about the player's collections, which `cTSUIDialogManager` makes. Real classes with the compiler's vtables,
`original_calls: []`; hooks and status in the group `cTSWinProcDialogManagerDialogsB`, the shared fixture in
`tests/ui_winproc_collection_dialogs_fx.h`. Only the four constructors are hooked. The manager that
makes them (0x6c9aad, 0x6ca20b, 0x6ca2e9 and 0x6c9b45) is ours too: "The dialog manager" below.

| Class | Size | Original vtables | What |
|---|---|---|---|
| `cTSWinProcCollectionDialog` | 0x190 | 0xdffea0, 0xdfff5c, 0xdfff70, 0xdfff84 | makes or changes a collection: its name, its picture and, for lots, their kind |
| `cTSWinProcSelectCollectionDialog` | 0x1c | 0xe002f0, 0xe0035c | asks for a collection, in a `cTSWinProcCollectionsCatalog` |
| `cTSWinProcSortDialog` | 0x50 | 0xe02e5c | abstract: moves the selected item of a grid back, on or to an end |
| `cTSWinProcProductSortDialog` | 0x78 | 0xe0010c, 0xe001ac | sorts the products of a collection |
| `cTSWinProcCollectionsSortDialog` | 0x78 | 0xe001f8, 0xe00298 | sorts the collections that a filter accepts |

Their grids are `cTSWinProcProductGrid` and `cTSWinProcCollectionsGrid`, a picture's cell is `cTSWinProcIconThumbnail`;
`src/ui/CollectionDialogParts.h` has what the dialogs share (building the windows, the part shown in Create-a-Sim).

- **Faces.** The manager talks to a dialog through its own interface (`cITSWinProcSelectCollectionDialog.h` has all four), of
  which `Run` shows it and waits. The dialog's scripts name the buttons 0xa1 (cancel) and 0xa2 (accept).
- **Indices.** `cTSWinProcProductSortDialog` leaves out an item whose product is not in the catalogue, so the grid's index and the
  collection's can differ: `mItemIndices` goes from the first to the second.
- **Not called** by the sort dialog or its two derived ones: `ShowTitle` (0x7d9111), which puts the collection's name in the title.

## The dialog manager, its welcome dialog and the rewards' codes (lane 261226f, 2026-12-26)
`cTSUIDialogManager` is the UI service (class id `0x6c1a728b`) that has the game's dialogs: it makes one when it is first asked for,
loads its window and keeps it. Real classes with the compiler's vtables, `original_calls: []`; everything is in the group
`cTSUIDialogManager`. Two hooks only: the COM factory `0x6c99f6`, through which all the rest is ours, and `0x7b255d`.

| Class | Size | Original vtables | What |
|---|---|---|---|
| `cTSUIDialogManager` | 0x80 | 0xdece58, 0xdece78, 0xdecee4 | the service |
| `cTSWinProcSims2IntroDialog` | 0x18 | 0xe00398, 0xe00400 | welcomes the player to a neighbourhood, offers three tutorials |
| `cTSKissingPointsCodesDialog` | 0x1c | 0xdecf0c, 0xdecf8c | the rewards the player has, with their codes |
| `cTSKissingPointsCodesGrid` | 0x170 | 0xe02fe8, 0xe030a8, 0xe030bc | the list in it |
| `cTSKissingPointsCodeThumbnail` | 0x48 | 0xe030d0 | a reward in the list |
| `cTSKissingPointsEnterCodeDialog` | 0x18 | 0xe00644, 0xe006c4 | takes another code |
| `cTSKissingPointsPersonalStringDialog` | 0x1c | 0xe0365c, 0xe036dc | takes the player's text for a reward |

- **The interface** is `src/ui/cITSUIDialogManager.h`, all 26 slots. Some callers still have partial views of their own (listed in
  `notes/feedback/261226f.md`). Slots 13 and 19 to 21 are bodies that are verified and hooked with the dialogs they make.
- **What it keeps:** slots 4, 5 and 11 to 18, the codes' dialog (23) and the scripted progress dialog (24, 25). A new one each time: 10, 19
  to 22, the welcome dialog and the text questions. `Shutdown` lets go of all but the dialogs that rename a lot, sort and show the
  codes, which go with the manager.
- **Object dialogs (slot 10):** a dialog's type, a small number, gives the class id that is asked of the framework; one it does not know gives
  `cTSObjectDialog`.
- **Messages:** the lot info dialog is let go of (`0xc5`), a baby is made (`0xad90f890`), and the scripted progress dialog is shown, hidden or has
  a control shown (`0xb1e593e6`, `0xb1e593ed`, `0xd1e593f4`). While one script's dialog is up, asking for another's gives null.
- **The welcome dialog** comes unless the setting `ShowTutorialWelcome` is off, which its check box does. A tutorial can answer "go back", and then
  the dialog comes again. In a neighbourhood its text has the neighbourhood's name. The check box shrinks to its text and its parent
  with it, keeping the right edge; a text that asks for more than the script gives it changes nothing.
- **The codes:** the service of tradeable rewards (`cTSTradeableRewardsService`) checks and keeps them; a code is made upper case before it is redeemed. The list
  is filled again after every code.
- **`0x7b255d`** (`kissing_points::ShowMessage`) shows a text of the string tables over the toolbar. It is hooked because four of the game's
  functions call it (0x6f8edd, 0x6f98d3, 0x6fce0b, 0x6fd283). In the game it is a method of the dialogs' base that does not use its object.
- `0xc5` is sent when a neighbourhood was made or loaded. Nothing in the class sets the manager's member at +0x18.
- **Tests:** `tests/ui_ts_uidialog_manager.cpp`, `ui_winproc_sims2_intro_dialog.cpp`, `ui_kissing_points_dialogs.cpp`; the worlds are in
  `ui_ts_uidialog_manager_fx.h` and `ui_kissing_points_dialogs_fx.h`.

## Dialogs of the scripts: a business elsewhere, a wage, a job offer, a picture of the player's (lane 261226n, 2026-12-26)
The five dialogs that a tree opens for the object it runs on (`cITSObjectDialog`: `Bind` gives it the object and the tree, `Show`
waits for the answer). Real classes with the compiler's vtables; their five COM factories are hooked and make every instance, so all
their other bodies are trapped. Status in the group `cTSWinProcBusinessPaintingDialogs`.

| Class | Size, vtables | Factory |
|---|---|---|
| `cTSWinProcManageBusinessDialog` | 0x2c, `0xdefb80`, +4 `0xdefb94`, +0x10 `0xdefc14` | `0x6f510f` |
| `cTSWinProcSetWageDialog` | 0x68, `0xdefc70`, +8 `0xdefcf4`, +0x64 `0xdefd30` | `0x6f5350` |
| `cTSWinProcOfferJobDialog` | 0x58, `0xdefd70`, +0xc `0xdefdf0`, +0x20 `0xdefe28` | `0x6f56ce` |
| `cTSWinProcCustomPaintingDialog` | 0xc4, `0xdf001c`, +0xc `0xdf009c`, +0x20 `0xdf00d4` | `0x6f888d` |
| `cTSWinProcCustomDraftDialog` | 0xc4, `0xdf019c`, +0xc `0xdf021c`, +0x20 `0xdf0254` | `0x6f95bc` |
| `cTSWinProcFileThumbnailGrid` | 0x1a0, `0xe010f8`, +8 `0xe011b8`, +0xc `0xe011cc` | none |
| `cTSWinProcFileThumbnail`: its cells | 0x24, `0xe011e0` | none |

- **The business's dialog** has `cTSWinProcManageBusiness` in it, for the lot whose number is in a local of the calling tree.
- **The wage** is the price dialog (`cTSWinProcSetPriceDialog`) with the levels only: the tree counts them from 0, the dialog from 1, and
  the tree also gives the fair wage.
- **Painting and drafting** are one class template in our source (the game has the code twice). The grid lists the pictures in
  the player's paintings directory (application option `0x10ede041`). The one chosen is drawn at the painting's size, which the script's
  properties give (`kPaintingWidth`, `kPaintingHeight`, `kPaintingBg`): stretched, cropped or whole. A draft is then made to look like a sketch.
  Files over the script's limits (`kMaxFileSizeInKB`, `kMaxImageWidth`, `kMaxImageHeight`) are shown as too big and can't be accepted.
- **Accepting** saves the picture as a texture and a copy of the object's own material (its text table `0x88`) in the lot's package, named
  `custom_painting_<guid>` or `custom_draft_<guid>`, and gives that material to the part of the model that the object's text table `0x87` names. The
  tree's arguments pick the text and whether it is the object's own, a semi-global's or a global's.
- **`CustomPaintingHelpers`** draws and saves the pictures. Its `LoadPictureFile`, `SaveTexture` and `SaveMaterial` are hooked, because
  another dialog of the game (`0x709943`, `0x70999e`) calls them too.
- **Original calls:** none (`original_calls: []` on all 140 rows; `0x54d4b0` -> `GetWageFactors` and `0x7b255d` -> `kissing_points::ShowMessage`
  switched at merge).
- **Verified, not hooked:** `0x6f529b` (folded with `cTSWinProcGrabLeftoverDialog` and `cTSWinProcFoodJudgingTableDialog`), `0x7c4696` (the vector's own
  code calls it). **DEVIATIONs:** ub-fix (`0x7c52d8`), init (the grid's +0x198).
- **Tests:** `tests/ui_winproc_business_dialogs.cpp`, `ui_winproc_custom_painting_dialogs.cpp`, `ui_winproc_file_thumbnail_grid.cpp`,
  `ui_custom_painting_helpers.cpp`; the pictures' world is in `ui_business_painting_dialogs_fx.h`.

## The pet dialogs: adopting, giving up, registering, buying (lane 261226o, 2026-12-26)
The five dialogs that the pets' objects open, with everything they show. Real classes with the compiler's vtables; hooks and
status in the group `cTSWinProcPetDialogs`, the shared fixtures in `tests/ui_pet_dialogs_fx.h`, `ui_pet_grids_fx.h`,
`ui_pet_looks_fx.h` and `ui_pet_dialog_scene_fx.h`.

| Class | Size | Factory | Class id | What |
|---|---|---|---|---|
| `cTSWinProcPurchaseCollarDialog` | 0xcc | 0x6f9fe4 | 0xd1673d1f | buys collars for a family, or for a shop's stock |
| `cTSWinProcGiveUpPetForAdoptionDialog` | 0xbc | 0x6fafc3 | 0x916ee5e2 | moves pets from one list to the other |
| `cTSWinProcAdoptPetDialog` | 0xe0 | 0x6fb22a | 0x71701e9d | picks a pet by species, with its traits and tricks, and renames it |
| `cTSWinProcRegisterPetDialog` | 0x54 | 0x6fcdc2 | 0x11a66c04 | saves a pet as a breed in the pet bin, under a name |
| `cTSWinProcPurchaseContainedPetDialog` | 0x2c | 0x6fd23a | 0x31c88c07 | the look and the name of a pet that lives in an object |

Each derives from `cTSWinProcBaseObjectDialog` and has its own interface as a last face, which its factory answers uncounted.

- **`cTSWinProcTwoListsBaseDialog`** (0xb8, abstract: its script, slot 25, is pure) is the base of the give-up dialog: two
  `cTSWinSimListBox`es of which one has the selection, a thumbnail of the selected Sim, and buttons that move it. The ids come
  from the object's array 0, and the chosen ones go back into it.
- **What the tree tells the collar dialog** is in the locals of its stack frame, from the operand's first local on: whether it
  is for a shop, the price, the second price, how many the shop can take now, the limit, and last the ten thousands of the two
  prices. Fewer than two locals, or than five for a shop, throw 0x7c.
- **Parts:** the grids `cTSWinProcSimGrid`, `cTSWinProcCollarGrid`, `cTSWinProcPurchaseContainedPetGrid` and
  `cTSWinProcLearnedBehaviorsGrid` (with `cTSWinProcLearnedBehaviorPopup`), each with its thumbnail; the controls
  `cTSUISimpleThumbnail` (one item's picture, cut to a mask), `cTSUITraitsCtrl` (five traits, each one way, the other
  or neither: two bits each of the neighbour's attribute 199) and `cTSUILearnedBehaviorsListCtrl` (the list, or a sentence that the pet knows nothing).
- **`ItemImages.h`**: `GetItemImage` (0x7d6382) draws whatever kind of thing it is given, asked for in this order: learned
  behaviour, overlay, object definition, object.
- **`NeighborCatalog.h`**: a neighbour's first name is the catalogue name of its definition; `GetPetValue` (0x54a1c0) is the
  answer of a tree of the lot's global object.
- **DEVIATIONs (ub-fix):** a null target (`0x7c6657`, `0x6fa21a`), a mark for a neighbour nobody knows (`0x7da9cf`), and the
  popup's place, for which the original calls past the end of the text label's vtable (`0x77fe5a`).
- **Verified, not hooked:** `0x7c7dc4`, a jump to `cTSWinProcGridThumbnail`'s slot 13.

## Six dialogs of UI scripts: a choice, buying by the unit, a baby's looks, groups on the phone, materials, a roommate (lane 261226v, 2026-12-26)
Six modal dialogs, each a real class with the compiler's vtables, `original_calls: []`; everything is in the group
`cTSWinProcDialogsD4d`. Six hooks only: the COM factories, through which all the rest is ours.

| Class | Size | Factory | Original vtables | What |
|---|---|---|---|---|
| `cTSWinProcModalSelectionDialog` | 0x14 | 0x6320a4 | 0xde4ca0, 0xde4d18 | a panel of buttons that pops up at a point; the answer is the button's id |
| `cTSWinProcFillDialog` | 0x58 | 0x6cc699 | 0xded278, 0xded304, 0xded318 | how much of something to buy, with a slider |
| `cTSWinProcMakeABabyProgressDialog` | 0x24 | 0x6da73d | 0xdedef8, 0xdedf60, 0xdedf78 | up while Create-a-Sim's system makes a baby's looks |
| `cTSWinProcPhoneGroupDialog` | 0x124 | 0x6eaae5 | 0xdeee80, 0xdeef10, 0xdeef24, 0xdeef5c | Manage Groups as the phone opens it, to call one |
| `cTSWinProcProductCustomizationDialog` | 0x48 | 0x6eb1aa | 0xdeefcc, 0xdef038 | an object's name, description and materials |
| `cTSWinProcFindRoommateDialog` | 0xb4 | 0x71ecbe | 0xdf31f8, 0xdf3268, 0xdf32a0 | picks a roommate from the Sims a script offers |

`src/ui/ScriptDialogParts.h` has what they do alike and the game has inlined in each: building the window of a script, and showing it
with the game paused. All but the first and third are object dialogs (`cITSObjectDialog`): the tree's frame comes in `Bind`, and the
answer goes to the target's argument 0.

- **Buying by the unit** (`cTSWinProcFillDialog::Bind` `0x6cc8df`): the operand's byte 9 is the kind (`0x0e`, `0x2a` with a stock, `0x1b` and `0x1f`
  with a Sim), byte 15 the first of the locals that hold the first value, the price, the base cost and the last value, then the stock and
  its capacity (and the price's ten thousands), or the Sim. A frame with too few of them makes it throw `0x7c`. The first two
  kinds sell in fifties: prices are for 50 units, rounded up.
- **The money** (`0x6cd380`): a slider moved past what the family can pay goes back by one, and the message that sends takes off the next.
- **The phone's groups:** the dialog cannot change a group, so `SaveGroups` is empty and nothing can be selected. Accepting (`0x6eac1e`) puts the
  members' neighbour ids in the stack object's first array and the group's id in the argument.
- **Materials** (`0x6eb783`): the first catalogue has the first part's materials, or the second's when the first has none; with both, the
  panel for two is shown. A choice shows on the object at once, and Cancel puts back what it had. A custom material that the player
  deletes meanwhile (`0x6eaf6a`) cannot be put back: the dialog then closes with 0 even when it is accepted. Name and description go into the
  object's data table 1, `Sales Info`, entries 3 and 4.
- **The roommate:** the ids of the Sims are the stack object's first array. The accept button is always enabled (`0x71f724`); accepted with
  no one selected, the argument stays as it was.
- **Original bugs kept:** the choice dialog stays busy for good when there is no window manager (`0x6321ec`); the materials dialog takes the
  window that had the focus for a deleted material when it has no name to edit (`0x6eaf99`), which does nothing.
- Nothing in the class sets the materials dialog's `mDragging` (+0x0d). The baby dialog is shown with the number of babies made.
- **Folded bodies, never hooked:** `0x6322b6` (the choice dialog's slot 7) and `0x6e90f5` (`MarkClosed` of the groups and the roommate) have
  their rows here; `0x5d6cc9`, `0x6ebe9f`, `0x6ebed0` and `0x6ecca6` have theirs with the phone book, the lite materials dialog and the hiring dialog.
- **Library code, never hooked:** `0x6ec10b`, `0x6ec182`, `0x6ec29b`, `0x6edac0`, `0x6df2de` (vectors), `0x15dc50` (a set's iterator).
- **Tests:** `tests/ui_winproc_dialogs_d4d.cpp`, `ui_winproc_dialogs_d4d_product.cpp`, `ui_winproc_dialogs_d4d_sims.cpp`; the world is in
  `ui_winproc_dialogs_d4d_fx.h`, over `ui_business_fx.h`.

## The food dialogs: fridge, juicer, leftovers, judging table (lane 261226ze, 2026-12-26)
The four dialogs that hand food from or to a Sim's inventory. Real classes with the compiler's vtables; the four factories are
the only hooks (group `cTSWinProcFoodDialogs`, which also holds the token filters that were in `ClassesRound3`). Shared fixture:
`tests/ui_winproc_food_dialogs_fx.h`.

| Class | Size | Factory | Class id | What |
|---|---|---|---|---|
| `cTSWinProcFridgeStorageDialog` | 0x38 | 0x6fd7e2 | 0x9201af8b | puts fresh food into the fridge |
| `cTSWinProcJuicerDialog` | 0x44 | 0x70070c | 0x3231169d | fills the juicer up to what it holds, or empties it |
| `cTSWinProcGrabLeftoverDialog` | 0x28 | 0x700cfe | 0x725dde08 | picks one of the leftovers in the lot's inventory |
| `cTSWinProcFoodJudgingTableDialog` | 0x2c | 0x7150fc | 0xb3f29016 | picks one of the dishes a Sim carries |

- **`cTSWinProcTwoGridsDialogBase`** (0x2c, abstract: slots 31 and 32 are pure) is the base of the first two: a
  `cTSWinProcInventoryGrid` of what the Sim carries, a `cTSWinProcObjectGrid` of what was put in, and a button each way. Only
  one grid keeps a selection. Nothing moves in the game before the dialog is accepted.
- **`cTSWinProcObjectGrid`** (0x170) lists objects, or persons, by id.
- **The other two** share one script and tell their target object (argument 0) which token was chosen, from 1.
- **`src/ts/FoodStorage.h`**: accepting the fridge's dialog adds the food to the lot's inventory, or, for food whose definition
  field 0x4c is 0, runs the tree "CT - Get Fresh Food Points" and adds its answer to the fridge's word 3 (at most 30000). The
  juicer's tree 0x2010 takes an item in and 0x2011 gives one out. Both mark the Sim's tokens and purge them.
- **What the script tells the juicer's dialog** is in arguments of the Sim's object: filling or emptying, how much is in it, and
  how much it holds.
- **Token filters** (`src/ui/FoodTokenFilters.h`): the judging table's puts each plate on the lot for a moment to look at the
  dish on it, and keeps the best of each kind.
- **ORIGINAL-BUG:** taking food back in the fridge's dialog leaves the two buttons between the grids as they were (`0x6fdb19`).
- **DEVIATION (init):** the judging table's constructor clears its Sim, which `0x714fbe` leaves unset; `Bind` sets it first.
- **Verified, not hooked:** `0x6f529b` (above); the bodies two of the dialogs share, `0x6fdbfa`, `0x700cdc`, `0x700e89`, `0x700d41`
  and `0x700d47`; everything else is behind the factories.

## What a Sim made: the song's name and the novel (lane 261226zf, 2026-12-26)
Two object dialogs, real classes with the compiler's vtables, `original_calls: []`, in the group `cTSWinProcUCPAndStoryDialogs`
(with the control panel, `live-mode-panels.md`). Only the COM factories are hooked.

| Class | Size | Factory | Original vtables | What |
|---|---|---|---|---|
| `cTSWinProcNameSongDialog` | 0x2c | 0x716210 | 0xdf2a84, 0xdf2b04, 0xdf2b3c | names a song a Sim composed |
| `cTSWinProcWriteNovelDialog` | 0x50 | 0x716faf | 0xdf2b8c, 0xdf2c0c, 0xdf2c44, 0xdf2c54 | five icons and a genre for a novel |

- **The song** (`0x716259`) goes into the neighbour's data table 6, `ModularSynthSong`: entry 0 is the number of songs, then five entries
  a song: the name and the object's owner words 1, 2, 3 and 0xb. There is room for 22; a name past that is dropped without a word.
- **The novel:** 44 icons on three pages of 15 and seven genres in threes ("genre" is our name), pictures from the package of the object
  `0xb462e927`, genres from `0x100` on. Accepting (`0x7170d6`) gives the target the icons as arguments 0 to 4 and the genre as 5.
- **ORIGINAL-BUG:** a click on the first empty place among the chosen icons (`0x717192`) still counts one icon less.
- **DEVIATION:** the novel's constructor `0x716749` leaves the pages and the choice unset, ours starts them as `0x717911` does (init).
- **UNKNOWN:** what the song's four words are.
- **Tests:** `tests/ui_winproc_story_dialogs.cpp`, over `ui_winproc_dialogs_d4d_fx.h`.

## Dialogs of the scripts: a gift, a honeymoon, the bugs, the spellbook (lane 261226y, 2026-12-26)
Four more dialogs that a tree opens for the object it runs on (`cITSObjectDialog`), with the grids and cells that only they use. Real
classes with the compiler's vtables; the four COM factories are hooked and make every instance, so all their other bodies are trapped.
Status in the group `cTSWinProcStandaloneDialogsD4e`, `original_calls: []` on every row.

| Class | Size, vtables | Factory |
|---|---|---|
| `cTSWinProcGiveGift` | 0x48, `0xdf1030`, +8 `0xdf10b0`, +0xc `0xdf10c4` | `0x6fe89a` |
| `cTSWinProcGiveGiftCatalog`: its two grids (a `cTSWinProcGrid`) | 0x18c, `0xdf1144`, +8 `0xdf1220`, +0xc `0xdf1234`, +0x160 `0xdf1248` | none |
| `cTSWinProcGiveGiftThumbnail`: their cells | 0x30, `0xdf12c0`, +8 `0xdf1328` | none |
| `cTSWinProcGoOnHoneymoonDialog` | 0x100, `0xdf21a8`, +8 `0xdf2234`, +0xc `0xdf2248` | `0x70edb4` |
| `cTSWinProcBugCollection` | 0x5c, `0xdf2994`, +8 `0xdf2a14`, +0xc `0xdf2a24` | `0x71544c` |
| `cTSWinProcWitchSpellbook` | 0x168, `0xdf2e6c`, +8 `0xdf2ee8`, +0xc `0xdf2ef8` | `0x71be3e` |
| `cTSWinProcReagentGrid`: its grid (a `cTSWinProcGrid2`) | 0x184, `0xdf2f60`, +8 `0xdf3024`, +0xc `0xdf3038`, +0x160 `0xdf304c` | none |
| `cTSWitchReagentThumbnail`: the grid's cells (a `cTSWinProcGridThumbnail`) | 0x34, `0xdf307c` | none |

- **Giving a gift:** the tree's stack object names the giver and the receiver in its first two own words. The player moves things between the
  giver's grid and the gifts' grid, which take `cITSInventoryToken`s; each shows as an object that exists only while the grid is open. Whether
  a thing can be given is a tree of its own (`kPreventTree`). Accepting asks a tree of the target's, with the gifts' total value, whether they are
  taken; if so, each gift's token goes to the receiver with a copy of its properties. `CancelGift` always answers false.
- **The honeymoon** is the vacation dialog (`cTSWinProcGoOnVacationDialog`) with the durations only, and uses its texts and its helpers
  (`vacation_ui`). Accepting leaves the number of days in the target's argument 0.
- **The bugs:** thirty, on three pages. Which are caught is in words `0xe2` and `0xe3` of the Sim's person data, a bit each (`IsFound`), also for a Sim who
  is not on the lot (`cITSNeighbor::GetAttribute`).
- **The spellbook:** what a witch knows is in the properties of the token `0x74acbaf4`: alignment, progress, then a bit for each known spell and
  reagent, and for each that the book has shown as known before (a new one is marked). Closing the book writes the known bits as the seen ones.
  Which spells and reagents there are comes from trees of a script object (`RunScript`): their number, the GUID of each, its constants. A spell's
  constants hold its place in the list, which the list is sorted by, and how many of each reagent it takes.
- **Shared by them:** `StandaloneDialogParts` (running a dialog modally with the game paused, and
  ending that) and `InventoryItemParts` (an
  inventory item's object, name, description and price).
- **Each is shown once:** a second `Show` of the bugs or the spellbook would load over what the first left. The game makes a new dialog each time.
- **ORIGINAL-BUG:** `0x715717` (binding the bugs' dialog without a Sim clears only the second word of the found bugs). **DEVIATIONs:** init (constructors that leave
  members unset), leak (`0x71e282`, `0x71e889`: list entries that the original never lets go of).
- **UNKNOWN:** what the scripts take `kTreeSubject` (11) for; the members and slots marked in the headers, which nothing uses.
- **Folded bodies without a row:** `0x6f6b44`, `0x6f6feb`, `0x70f928` (rows in other groups), `0x5d6cc9`, `0x151b40`, `0x1474b0`.
- **Tests:** `tests/ui_winproc_give_gift.cpp`, `ui_winproc_give_gift_catalog.cpp`, `ui_winproc_go_on_honeymoon_dialog.cpp`,
  `ui_winproc_bug_collection.cpp`, `ui_winproc_witch_spellbook.cpp`, `ui_winproc_reagent_grid.cpp`; the dialogs' world is in
  `ui_winproc_standalone_dialogs_fx.h`, the gift's and the spellbook's in `ui_winproc_give_gift_fx.h` and `ui_winproc_witch_spellbook_fx.h`.
