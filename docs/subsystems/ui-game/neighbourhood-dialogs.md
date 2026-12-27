# ui-game: the neighbourhood screens

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on the neighbourhood chooser, its previews, the tutorial and import dialogs, the lot info dialog, or the
catalogs and the name bar of the neighbourhood view.

## Neighbourhood preview, tutorial and import dialogs (lane 261223zk, 2026-12-23)

Three modal dialogs the neighbourhood chooser opens, and one that the import dialog opens itself. Each is a `cRZWinProc4` with one
interface at +8, made on the heap, given its window by `Init` and shown by `Run`, which answers what the player chose. Only the
constructors `0x7cf1ac`, `0x7d0560` and `0x7d14be` are hooked, and two free functions (`0x935140`, `0x935174`); everything else
runs from our tables. `src/ui/NeighborhoodPreviewParts.h` has what they share.

| Class | Size | Tables | Constructor | Window script |
| --- | --- | --- | --- | --- |
| `cTSWinProcNeighborhoodPreview` | `0x54` | `0xe024a4`, +8 `0xe02510` | `0x7cf1ac` | its own |
| `cTSWinProcNeighborhoodLearn` | `0xa4` | `0xe0258c`, +8 `0xe025fc` | `0x7d0560` | its own |
| `cTSWinProcNeighborhoodImport` | `0x150` | `0xe0268c`, +8 `0xe026fc` | `0x7d14be` | by kind and category (`Script_%d_%d`), else a default |
| `cTSWinProcNeighborhoodImportNameAndDescr` | `0x84` | `0xe0275c`, +8 `0xe027c8`, +12 `0xe027f4` | `0x7d1598`, called by `0x7d3007` | its own |

- **Preview** shows a neighbourhood's name, picture and story, and saves the story when it closes. A main neighbourhood also has a button
  for each category of sub-neighbourhood (`PreviewBtn_%d` and `PreviewBtn_Type_%d` in the index script `0xcc870a1b`, 1 to 31),
  enabled when the product is there and has something to choose; category 10 counts three kinds in a row. A lot being open, or
  a neighbourhood's last university, hides the delete button.
- **Learn** lists the tutorials (`cITSTutorialEpisodes`, service 10 of the UI's) in two lists by group. Only one list has a selection.
- **Import** lists the `.sc4` files of the folder in option `0x6d9b87bc` and creates that folder when it is missing. A terrain's
  picture is a `png` beside it, named for the file and its terrain type (`_desert`, `_lush`, `_dirt`, `_concrete`); the folder is
  a resource segment only while the picture loads (`0x7d2679`). In product 10 the three holiday kinds (5, 6, 7) share a script.
- **NameAndDescr** asks for name, story and terrain type. It hooks both text edits: a click on one clears the prompt it still
  holds. A name that is taken, or not valid as a lot's, is refused with a message.
- **Original bugs kept:** the lists are given no scroll bar arrows although they are loaded (`0x7d08b8`, `0x7d1e97`); the terrain
  type of one file is not found in NameAndDescr for a slip in its name (`0x7d239b`), without effect, as its type is the default.
- **DEVIATION(init):** the lists' row height starts at 0; a title without a font gives `ElideText` 0 (`0x7cf97f`).
- **Still the original's:** `0x7db721`, `cTSWinProcSubNeighborhoodPreview`'s constructor (lane 261223zb), called by `0x7d02c0`.

**Folded bodies, never hooked, ours only in our tables:** `0x7cf578` (`QueryInterface` of Preview and SubNeighborhoodPreview),
`0x7d2496` (of Import and NameAndDescr), `0x5d6cc9` (`OnCommand` of Preview, NameAndDescr and the phone book).

**Fixture:** `tests/ui_winproc_nhood_preview_learn_import_fx.h`, on top of `tests/ui_sim_dialog_fx.h`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Preview +0xc, buttons | `std::unordered_map` by window id | constructor, `AddButton` | `OnGenMessage6`, destructor | CRT `new` |
| Learn +0x78, +0x84, rows | `std::vector` of counted episodes | `FillLists` | `OnGenMessage6`, `FillLists`, destructor | CRT `new` |
| Import +0x3c, name dialog | counted `cTSWinProcNeighborhoodImportNameAndDescr` | first `AskForNameAndDescription` | `OnGenMessage6` | CRT `new` |

## Neighbourhood chooser (lane 261223zh, 2026-12-23)
`cTSWinProcNeighborhoodMainMenu` (0x268 bytes, vtables `0xdf9358`, +8 `0xdf9414`, +0xc `0xdf9428`, +0x160 `0xdf943c`,
+0x164 `0xdf9458`), the cell of its grid `cTSWinProcNeighborhoodThumbnail` (0x64 bytes, `0xdf949c`, +8 `0xdf9504`) and
`cTSWinProcNeighborhoodCreateNeighborhood` (0xc0 bytes, `0xe00434`, +8 `0xe004a4`): every slot, constructor, destructor and
helper. Sources in `src/ui/` under those names; `NeighborhoodDialogParts` has the interfaces and what they share.
- **Kinds and screens:** the chooser lists neighbourhoods of one kind and category: the main ones (the game's first screen)
  or what belongs to the current main one. The last cell of the grid stands for a new neighbourhood (`kNewNeighborhood`).
- **Clicks:** a click starts `mSinceClick`, a double click sets `mGoPending`; `OnTick` acts on them. The dialogs report what the
  player decided to the chooser, which acts on it in `DoAction` (`0x767c5c`); a modal chooser ends with it first.
- **A new neighbourhood** is made from specifications (`cITSNewNeighborhoodSpecification`), which the dialog that lists the
  templates or the import dialog fills in and the chooser hands to the neighbourhood manager.
- **Pictures in the corners** (`0x766a92`): the last of each list in the window's properties one time in five, else one of the
  others by the mean of four draws (`0x1b8ceb`). That function is a `cRZRandom` member by rights; it is in
  `NeighborhoodDialogParts` until someone moves it.
- **Movies:** a cell whose neighbourhood's folder has a `.reia` file plays it in a `cTSWinReiaPlayer` in place of the picture.
- **Still called at the original's address:** the constructors of the preview (`0x7cf1ac`), tutorial (`0x7d0560`) and import
  (`0x7d14be`) dialogs, which lane 261223zk wrote at the same time; `original_calls` on `0x769055`, `0x7691a7`, `0x768dd0` and
  `0x7bc271`.
- **Shared with other dialogs:** `0x744d24` (lane 261223zb) and `0x935140` (lane 261223zk) have their rows and hooks there;
  `NeighborhoodDialogParts` holds a copy of each until the callers here use theirs.
- **STL, not reimplemented:** `0x766430` (`std::sort` with `ComesBefore`) and its parts `0x76619f` to `0x76638a`, `0x7bdbd1`
  (`std::map`), `0x653df6`, `0x1d0879`, `0x22589e`. Not these classes': `0x769d5b`, `0x769dd7`, `0x7bc056`.
- **ORIGINAL-BUG** (kept): the cell's default picture never shows (`0x76966c`); each refresh of a cell without a movie registers
  its folder once more (`0x767451`); the list's scroll bar has no arrows (`0x7bc58b`); the row for every template shows no
  picture (`0x7bd8e7`); specifications leak (`0x7bc94f`, `0x7bc42c`); a second import makes the first one again
  (`0x768f11`); the last neighbourhood can be deleted, since the cell for a new one counts too (`0x76801e`).
- **DEVIATION(ub-fix):** `0x767677` calls a source of resources that may be null, `0x7bda74` writes to an empty list's first
  element. Ours leaves both out.
- **Fixture:** `tests/ui_winproc_neighborhood_fx.h` plays the neighbourhood manager, the controller, the windows and the modal
  loop; `TS2_HOOD_LOG=1` prints the original's log of each scenario.

## Picking a neighbourhood and a lot (lane 261224zm, 2026-12-24)
`cTSWinProcPickNeighborhoodLocationDialog` (0x178 bytes, vtables `0xdee9b0`, +8 `0xdeea2c`, +0xc `0xdeea40`; COM class
`0x0f663a67`, factory `0x6e4b15`) is a `cITSObjectDialog`: a behaviour script opens it for a Sim, `Bind` (`0x6e52e6`) reads the
dialog primitive's parameters and `Show` (`0x6e563d`) runs it modally. Every slot, constructor, destructor, factory and helper is
done, `original_calls: []`.
- **Purpose** (+0x18, the parameters' byte 9): go somewhere (`0x1d`, `0x1e`, `0x44`, `0x47`) or buy or pick a lot (`0x25` to
  `0x27`, `0x43`). It decides which of the two window scripts is loaded (`0xcafe0090`, or `0xabba4500` with size and price),
  which neighbourhoods and lots are listed, and what is refused. What `0x1d` is for, and how `0x26` and `0x27` differ for the
  script, is not known.
- **Arguments of the target:** in, 0 is the kind of neighbourhood asked for and 1 the Sim who goes (only for `0x1e`, `0x44` and
  `0x47`). Out, 0 is the neighbourhood's number and 1 the lot's, 0 for none.
- **Neighbourhoods** (`0x6e4550`): the current main one first, then what the purpose allows. The secret ones need a membership
  (a behaviour of the target answers) or a witch (`IsWitch`), and of those a lot must be chosen.
- **Lots** (`0x6e3b7c`) are found once for each neighbourhood and kept in the map at +0x28 for as long as the dialog lives.
  The running lot is never listed. Lots that are not to be had (sold, or let to others) are listed with a disabled row.
- **Hobby lots:** a membership token (`0x53f9df4e`) has properties `0xcc` to `0xd5`; each is a bit of the base lot's extra flags
  (`0x6e4d19`).
- **`src/ts/PersonOnLot.h`:** `FindPersonOnLot` (`0x54a160`) and `IsWitch` (`0x54b420`, bit 10 of person data `0x54`), free
  functions; the bug collection and the spellbook call the first as well.
- **ORIGINAL-BUG** (kept): the hobby lots after the last row's lots are walked from where the last walk of that neighbourhood
  ended, not from its first lot, so that none are found after a complete walk (`0x6e3b7c`).
- **DEVIATION(init):** `0x6e2e52` leaves +0x90 and +0x174 unset, `0x6e3b7c` the second argument of a behaviour with one parameter.
- **Never loaded:** the icon at +0x160, for the witches' lots of a vacation place by the test it has.
- **Folded slots (overridden, never hooked):** `0x1474b0`, `0x1f9910`, `0x5b1920`, `0x5b1910`. **STL, not reimplemented:**
  `0x6e57f0` (`std::vector::insert` of counted references) and `0x1e6a40` (that vector's destructor).
- **Fixture:** `tests/ui_winproc_pick_neighborhood_location_dialog_fx.h`, on top of `tests/ui_sim_dialog_fx.h`: neighbourhoods
  and lots that answer from a few facts, and lists that keep their rows.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| +0x28, lots by neighbourhood | `std::unordered_map` of vectors of counted lots | constructor, `FillLots` | destructor | CRT `new` |

## Families in the neighbourhood: details, moving in, naming (lane 261225o, 2026-12-25)
Four dialogs and part of a tool. Every slot, constructor, destructor, factory and helper of the dialogs is done,
`original_calls: []`.

| Class | Size | Tables | Constructor | Made by |
| --- | --- | --- | --- | --- |
| `cTSWinProcFamilyDetails` | `0x60` | `0xdffa48`, +8 `0xdffab4` | `0x7b2816` | the lot info dialog and others |
| `cTSWinProcModalProgressDialog` | `0x34` | `0xdfe41c`, +8 `0xdfe484`, +0xc `0xdfe49c` | `0x79ae17` | `cTSUIDialogManager`'s slots 19 and 20 (`0x6c9a3c`, `0x6ca291`) |
| `cTSWinProcMergeMoveInChoiceDialog` | `0x2c` | `0xdfe4d4`, +8 `0xdfe540`, +0xc `0xdfe560` | `0x79b239` | the move-in tool (`0x689812`) |
| `cTSWinProcNameObjectDialog` | `0x9c` | `0xdedfb0`, +8 `0xdee02c`, +0xc `0xdee040` | `0x6dab42` | COM class `0x2d910709`, factory `0x6dae44` |

- **Family details** shows up to eight members of a family as buttons with a thumbnail, and of the one picked the name, the
  aspiration's icon and bar, and a text for age, aspiration and level. A member who should have an aspiration and has none is
  **given one** when shown (`0x7b6f9a`). The window's children are numbered from the window's own id, so that one script can
  hold several; the buttons of one with id `0xd0100` or higher do nothing. `SecondaryAspirationOfNeighbor` (`0x54ad00`,
  `src/ts/NeighborQueries.h`) reads the second aspiration from a token in the Sim's inventory.
- **Modal progress** steps its bar on its own while a request runs, and closes when the message that the request is done
  arrives. The two functions of the dialog manager only choose the window script; they do not use the manager.
- **Merge or move in** asks what a family put on an apartment building does: rent (2), join a household (1) or neither (0).
- **Naming** is a `cITSObjectDialog`: a behaviour script opens it for one Sim or up to four born together, whose neighbour ids
  are the target's arguments (`Bind`, `0x6db392`). The window has a panel for each kind of Sim and size of litter (`0x6db797`);
  one is shown. Accepting writes the names to the characters' files (`0x6db162`) and sends message `0x93`. A familiar that
  belongs to no played family gets a suggested name. `IsFamiliarNeighbor` (`0x54b330`) is in `src/ui/MotiveSimKinds.h`.
- **`cTSUserToolNeighborhoodMoveIn`**: the part that follows a click on a lot was written here; the class is complete since lane
  261226d (last section).
- **ORIGINAL-BUG** (kept): the familiar's panel is not hidden with the others when the naming window opens (`0x6db797`); a
  young adult gets an elder's texts in the family details, the age's number being above an elder's (`0x7b77da`).
- **Folded bodies, never hooked, compared through the tables:** `0x79b622`, `0x79b7e0`, `0x79b822`, `0x79b360`, `0x79b373`, which
  `cTSWinProcPackageChoiceDialog` shares; rows in `cTSWinProcMergeMoveInChoiceDialog.jsonl`. Its lane can take them as done.
- **STL and CRT, not reimplemented:** `0x141455`, `0x14205a`, `0x141136`, `0x141caf`, `0x1603f0`, `0x1af51d` (`std::string`);
  `0x2226e7`, `0x225aac`, `0x243a5b`, `0x22586c`, `0x222c08`, `0x5db370`, `0x60d98f`, `0x1ba8d2` (`std::vector`).
- **Fixture:** `tests/ui_nhood_dialogs_fx.h`, on top of `tests/ui_sim_dialog_fx.h`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Family details, thumbnails and members | `std::vector` of counted references | `OnGenMessage5`, `SetFamily` | both, `OnGenMessage6`, destructor | CRT `new` |
| Merge or move in +0x28 | counted control set | `LoadDialog` | destructor | UI script |

## The family catalog (lane 261225p, 2026-12-25)
The neighbourhood view's grid of the families without a home. Every own slot, constructor, destructor and helper of its three
classes that is not library code, `original_calls: []`; hooks and status under `cTSWinProcFamilyCatalog`.
- **`cTSWinProcFamilyCatalog`** (0x1a8 bytes, vtables `0xddae7c`, +8 `0xddaf38`, +0xc `0xddaf4c`, +0x160 `0xddaf60`, +0x164
  `0xddaf7c`, +0x168 `0xddafa0`): a `cTSWinProcGrid` and a page of the neighbourhood's control panel
  (`cITSWinProcNeighborhoodSubPanel`, whose name is ours). It lists the homeless families of the neighbourhood's kind: students
  in a university, others elsewhere. The selected family goes to the tool that moves families into lots.
- **`cTSWinProcFamilyThumbnail`** (0x30 bytes, vtables `0xddafd8`, +8 `0xddb040`): one family's cell, its picture on a button.
  A click goes to the catalog as command `0xac8fc235`, and to everyone as a message of that type.
- **`cTSWinProcFamilyDescription`** (0xb0 bytes, vtables `0xddb07c`, +8 `0xddb0fc`, +0x90 `0xddb154`): the popup (on
  `cTSWinProcPopup`) with name, funds, related Sims, picture and the story, which the player can edit. While the story has the
  focus the popup stays wherever the mouse goes.
- **Messages** (`0x5d735b`): `0xa5` a family was made (it is selected), `0xa7` families changed, `0x8dc1ba3e` describe a family.
  A description asked for by message is *pinned*: it stays for the time in the window's properties (`OnTick`, `0x5d9067`).
- **Made by** the panel's Families page (`cTSWinProcNeighborhoodUCPSubPanelFamilies`, factory `0x5d7751`), not a class of this
  lane: its slot 6 `0x5d8788` makes the catalog with an inlined `new`. None of the three is a COM class.
- **ORIGINAL-BUG** (kept): removing a family with a member who is no neighbour never ends (`0x5d8a24`).
- **DEVIATION(init):** the catalog's selection (`0x5d6d22`), the thumbnail's family and selection (`0x5d6e70`) and the
  description's kept rectangle (`0x5d6e1c`) are unset in the original until first written.
- **Same in both:** attaching without a message server crashes; the game always has one.
- **Folded slots (overridden, never hooked):** catalog 25 `0x5d7794`, 42 `0x5d77aa`, 43 `0x5d77b0`, `0x458280`; description 6
  `0x5d8650`, 13 `0x5d8cf7`; thumbnail 0 `0x5d7ba4`. **Thunks:** `0x5d813a`, `0x5d800d`, `0x7495d2`.
- **Library code, not reimplemented:** `0x5a9480` (`std::vector<int16_t>` tidy), `0x47b780` (its growth).
- **Tests:** `tests/ui_winproc_family_catalog.cpp`, `tests/ui_winproc_family_description.cpp` (popup and thumbnail); fixture
  `tests/ui_winproc_family_catalog_fx.h`, on the neighbourhood dialogs' world.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| +0x16c, the listed families | `std::vector<int16_t>` | `Refresh` | `Refresh`, destructor | `GZServiceAllocator` |
| +0x178, the messages listened to | `MessageIdSet` | constructor | destructor | CRT `new` |

## The tutorial dialog and its episode catalog (lane 261225ze, 2026-12-25)
The dialog that Learn opens for a group of tutorial episodes. Every own slot, constructor, destructor and helper of its three
classes that is not library code, `original_calls: []`; hooks in `src/hook/tables/cTSWinProcTutorialDialog.cpp`.
- **`cTSWinProcTutorialDialog`** (0x20 bytes, vtables `0xe02198`, +8 `0xe02204`): shows the chosen episode (`0x7ca2b3`): title
  `0xa004`, text `0xa005`, picture `0xa006`, the object it gives (picture `0xa002` cut to the image of `0xa001`, name as the
  tooltip of `0xa003`). The start button `0xa007` is enabled for an episode that can be played.
- **`cTSWinProcTutorialEpisodeCatalog`** (0x17c bytes, vtables `0xe03388`, +8 `0xe03444`, +0xc `0xe03458`, +0x160 `0xe0346c`):
  a `cTSWinProcGrid` of one group's episodes. It tells its window's user data, the dialog's window, when another is chosen
  (command `0xccdaf715`; `GetChosenEpisode` answers which).
- **`cTSWinProcTutorialEpisodeThumbnail`** (0x28 bytes, vtables `0xe034c4`, +8 `0xe0352c`): one cell. The constructor `0x7dad06`
  is this class's, not a helper of the catalog. A click goes to the catalog as command `0xccd9a149` with the cell's index.
- **Episode state** (slot 13 of `cITSTutorialEpisodeInfo`, still `GetUnidentified90` there): 2 complete, 4 locked, any other
  can be played.
- **ORIGINAL-BUG** (kept): the first choice is the episode's index among all groups' episodes, used as one among those listed
  (`0x7daff0`); past the end, nothing is chosen.
- **DEVIATION(init):** the catalog's choice (`0x7dacab`) and the thumbnail's index and selection (`0x7dad06`) are unset in the
  original until first written.
- **Same in both:** a dialog without UI services, and `IsShown` without a window, crash; the game always has them.
- **Folded slots (overridden, never hooked):** catalog 7 `0x6e158e`, 25 `0x6e0088`; +0x160 4 `0x5db0a4`, 5 `0x5da161`, 6
  `0x5da1f2` (its row is in `cTSWinProcTutorialEpisodeCatalog.jsonl`), 7 `0x5da154`, 8 `0x6e067c`; thumbnail 0 `0x5d7ba4`.
- **Tests:** `tests/ui_winproc_tutorial_episodes.cpp`, fixture `ui_winproc_tutorial_episodes_fx.h` (on the family catalog's); the
  dialog's other functions in `tests/ui_win_proc_leaf_dialogs_a.cpp`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Catalog +0x170, the listed episodes | `std::vector` of counted references | `ShowEpisodes` | both, `OnGenMessage6`, destructor | CRT `new` |

## The neighbourhood's name over the options panel (lane 261225zk, 2026-12-25)
`cTSUIPanelOptionsNeighborhoodName` (0x60 bytes, class id `0x3428a5f6`, vtables `0xde49b8`, +4 `0xde49e8`, +0xc `0xde4a50`) is a
button that opens a strip with the neighbourhood's name and a button for each kind of neighbourhood to go to. Every slot,
constructor, destructor, factory and helper is done, `original_calls: []`.
- **It shows** while two switches are on (slots 5 and 6, +0x29 and +0x28; who sets them is not known), and is enabled when the game
  state can leave the neighbourhood and the lot is no secret society's (`0x62e52d`).
- **The name** (`0x62e66f`) is tried in three sizes; the first that fits between its place and the main window's right edge
  (`0x62e380`) is shown, the smallest in any case, and the frame gets its width.
- **Buttons** (`0x62f0cc`): 2, 4, 6 and 8 open a chooser (`cTSWinProcNeighborhoodMainMenu`) of main neighbourhoods, universities,
  downtowns or vacation places, `0x10000000 | category` one of templates, 5 goes back to the main neighbourhood (message
  `0xcbea26d7`). University, downtown and vacation need their products. `0x62ea69` keeps the choosers by kind and category.
- **Messages:** `0xede66b7f` (the options panel's exit button) opens the chooser of main neighbourhoods, `0x0dab45a0` (display
  mode) measures the name again, `0x742b6eaf` (options page) closes the strip and enables its button on the page it belongs to.
- **`0x62e326`**, the assignment of a chooser with its window, is the body for any pair of counted references: `cGZMessageServer2` and
  `cTSWinProcNeighborhoodName` use it too. Ours is tested but never hooked, `mapped`.
- **DEVIATIONs:** `0x62e171` leaves the place unset; `0x62f00b` and `0x62f1f8` go through a missing button panel.
- **Folded, never hooked:** `0x148ba0`, `0x142080`, `0x1477b0`.

## The lot info dialog, the lot catalog and the name bar (lane 261225zl, 2026-12-25)
Every own slot, constructor, destructor and helper of these classes that is not library code, in real C++ classes,
`original_calls: []` (`0x78ce89` assigns `Chooser` directly in C++ rather than calling folded `0x62e326`).

**The lot info dialog** (hooks and status under `cTSWinProcLotInfoDialog`)
- **`cTSWinProcLotInfoDialog`** (0x128 bytes, vtables `0xdff968`, +0xc `0xdff9e0`, +0x10 `0xdffa04`, +0x14 `0xdffa18`): on
  `cTSWinProcBaseDialog`. One script holds a page for each kind of lot; `Show` (`0x7b7b27`) picks the page, puts the window
  beside the lot and draws the cone from the lot to it.
- **Modes** (`Show`'s third argument): browse; modal picks of a family (one marks the apartments the player's family cannot move
  into); or the mode it had. A modal pick answers the lot of the family picked, 0 without one.
- **Pages**: community `0x7b2bec`, apartments `0x7b3297`, family with options `0x7b3bb8`, with story `0x7b4096`, short `0x7b457b`,
  empty `0x7b498e`, hotel `0x7b4f87`, vacation home `0x7b5194`.
- **Captions** in the script are formats: each is read once, by control, and kept (`mFormats`, +0xf8).
- **Entering a lot** (`0x7b585f`) refuses some lots with a message, asks when the family is at a lot elsewhere, and then posts
  the message that loads the lot.
- **`cTSWinProcPackageChoiceDialog`** (0x2c bytes, vtables `0xe02cc0`, +8 `0xe02d2c`, +0xc `0xe02d4c`): what to do with the
  packaged lot. Only saving to a file still works; the other button is always disabled. Five bodies are one with
  `cTSWinProcMergeMoveInChoiceDialog`'s.
- **Made by** `cTSUIDialogManager` slot 13 (`0x6c9cbc`, here `GetFrom`), not a COM factory.

**The lot catalog** (under `cTSWinProcLotCatalog`)
- **`cTSWinProcLotCatalog`** (0x18c bytes, vtables `0xddb290`, +8 `0xddb34c`, +0xc `0xddb360`, +0x160 `0xddb374`, +0x164
  `0xddb39c`): the family catalog's twin for `cTSLotCatalog`'s lots. A new selection goes to the tool that places lots at the
  next tick (`0x5dbead`).
- **`cTSWinProcLotThumbnail`** (0x30 bytes, vtables `0xddb3dc`, +8 `0xddb444`): one lot's cell, with the badge of its pack.
- **`cTSWinProcLotDescription`** (0xa0 bytes, vtables `0xddb488`, +8 `0xddb508`, +0x90 `0xddb560`): the popup, with a page each
  for a lot with a family, a community lot, a secret society's and a home.
- **Folded slots (overridden, never hooked):** catalog 25 `0x5da144`, 42 `0x5d77aa`, 43 `0x5d77b0` and most of the +0x160 face;
  thumbnail 0 `0x5d7ba4`; description 13 `0x5d8cf7`, 27 `0x5da4c4`.

**The name bar** (under `cTSWinProcNeighborhoodName`)
- **`cTSWinProcNeighborhoodName`** (0x48 bytes, vtables `0xdfdd94`, +8 `0xdfde04`, +0xc `0xdfde14`): the neighbourhood's name and
  the buttons to the choosers, the main neighbourhood and the seasons. The name goes in the largest of its texts it fits in.
  A chooser is made once for each kind and category, and takes the place of the neighbourhood's controls.
- **`cTSWinProcSeasonSequenceUIDialog`** (0x6c bytes, vtables `0xe02bd4`, +0x14 `0xe02c54`, +0x18 `0xe02c64`): the order of the
  neighbourhood's four seasons. It has a chooser's interface, so the bar opens it as one.

**The panel's pages** (under `cTSWinProcNeighborhoodSubPanel`)
- **`cTSWinProcNeighborhoodSubPanel`** (0x10 bytes; +8 `0xddad70`): the base of the panel's Families, Tools and CAN-H objects
  pages. Its constructor is always inlined into them; its destructor `0x5d70d9` is called. The pages: next section.

**Notes for all**
- **ORIGINAL-BUG** (kept): the lot info dialog reads the vacation home's prompt into the empty lot's (`0x7b87e1`).
- **DEVIATION(init):** unset in the original until first written: the lot info dialog's `mShowsPrompt` (`0x7b288a`), the lot
  catalog's selection, its flag and its list (`0x5d90ca`), the thumbnail's selection and index (`0x5d91b1`).
- **Left out:** `Show` also looks up the player's family and drops the answer; the getter changes nothing.
- **Rent:** `cITSLotInfo` slot 49 (`0x4c9650`) is `GetBaseRentHigh`; it goes on to the base info's slot.
- **Same in both:** no neighbourhood, message server or toolbar crashes; the game always has them. The tests' headers list where.
- **Tests:** `tests/ui_winproc_lot_info_dialog*.cpp`, `ui_winproc_lot_catalog*.cpp`, `ui_winproc_neighborhood_name.cpp`,
  `ui_winproc_season_sequence_dialog.cpp`, `ui_winproc_neighborhood_sub_panel.cpp`; fixtures `ui_nhood_lot_fx.h`,
  `ui_winproc_lot_info_dialog_fx.h`, `ui_winproc_lot_catalog_fx.h`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Lot info +0xf8, captions by control | `std::unordered_map<uint32_t, cRZString>` | constructor, the pages | destructor | CRT `new` |
| Lot info +0x118, the cone | counted window | `Show` | `Show`, `Close`, destructor | game `new` |
| Lot catalog +0x16c, the lots | `std::vector` of counted references | `ListLots` | `ListLots`, destructor | CRT `new` |
| Lot catalog +0x184, name bar +0x14, the messages listened to | `MessageIdSet` | constructor | destructor | CRT `new` |
| Name bar +0x28, the choosers | `std::unordered_map<uint64_t, Chooser>` | constructor, `OpenChooser` | `OnGenMessage6`, destructor | CRT `new` |

## Renaming a lot, sending Sims to college, and the design tool's dialog (lane 261225zz, 2026-12-26)
Three modal dialogs that `cTSUIDialogManager` makes; the manager is still the original's and calls their constructors. Every
slot, constructor, destructor and helper is done, `original_calls: []`. Status group `cTSWinProcDialogManagerDialogsA`.

| Class | Size | Tables | Constructor | Made by the manager's slot |
| --- | --- | --- | --- | --- |
| `cTSWinProcNameLotDialog` | `0x44` | `0xdff87c`, +8 `0xdff8e8` | `0x7b1833` | +8 slot 12 (`0x6c9d3c`) |
| `cTSWinProcObjectDesignDialog` | `0x34` | `0xdffddc`, +8 `0xdffe44` | `0x7b8d27` | +8 slot 14 (`0x6c9db9`) |
| `cTSWinProcSendSimsToCollege` | `0xa4` | `0xe004e8`, +8 `0xe00554`, +0xc `0xe00568` | `0x7bdd34` | +8 slot 22 (`0x6ca366`) |
| `cTSUIStudentInfo`, a row of the last one | `0x7c` | `0xe005c8`, +8 `0xe005e4` | `0x7bdc5d` | the dialog (`0x7be39a`) |

- **Renaming a lot:** a name of characters a file's name can have, less `\ [ ] ;` (`0x7b1be0`), and not another lot's. The dialog
  sends `0x2dfbac2b` when it opens and when it is cancelled, which stops the lot catalog from removing lots meanwhile. It
  registers itself for UI scripts (`cTSUICommandTargetWindow`). `lot_name` in its header has the three free functions.
- **The design tool:** an object has one or two parts to design, each with a `cTSWinProcMaterialCatalog`; the window has a page for
  either case. What is picked shows on the object at once. Cancelling puts back the materials it came with, and a custom one of
  those that the player removed from the game meanwhile can't be put back: OK then answers as Cancel does. The window is dragged by
  a handle, whose mouse moves a `cTSUIKeyboardAndMouseRouter` reports.
- **Sending Sims to college** (`0x7be39a`): teenagers at home, in no university's family, alive, and either townies or with the
  grades that tuning value 2 asks and without a lot of their own. Up to eight may go. Each brings tuning value 1 and what the
  scholarship tokens (`0x4ecdb7a1`) in the inventory say; the sum is the new family's money. `0x7be9ce` makes the family (kind 2, a
  university's), moves the Sims, drops the old families' thumbnails, sends `0xec1aac03` for each lot left empty and removes the
  empty families. `0x7bede6` then announces the family with message `0xa5`.
- **Unknown:** neighbour attributes `0x38` (compared with the grades asked, `0x7be529`) and `0xa5` (anything but 0 keeps a Sim at home,
  `0x7be589`).
- **ORIGINAL-BUG** (kept): in the lot's dialog, typing is looked at as a key too (`0x7b1925`), the script commands bear the texts of
  the dialog that places a lot (`0x7b1eb3`), an accepted name leaves the lot catalog thinking that the dialog is up
  (`0x7b217d`), and a second call while it runs makes it look closed (`0x7b1e9f`), as in the design tool's (`0x7b9677`). The
  wait cursor stays when the new family can't be made (`0x7becda`).
- **DEVIATION(init):** `0x7b1833` leaves +0x11, `0x7b8d27` +0x0e, +0x10 and +0x14, `0x7bdd34` +0x4c, +0x9c and +0xa0 as the memory was.
- **Folded bodies, never hooked, ours only in our tables:** `0x5d6cc9`, `0x7b1c75`, `0x6ebed0`, and all slots but `QueryInterface` of the
  row's face; `0x474200`, `0x209e20`, `0x6f741a`, `0x7bedde`, `0x7bedd6`, `0x435260` and `0x7be33f` have their rows here (the phone
  book's rows share them).
- **STL, not reimplemented:** `0x144c35`, `0x213c20`, `0x213d61`, `0x217ec1` (the map of students), `0x5dd2ed`, `0x5dd3e0` (a set of
  lots), `0x2226e7`, `0x22586c`, `0x225aac`, `0x243a5b`, `0x603b26` (the vector of materials).
- **Fixtures:** `tests/ui_winproc_send_sims_to_college_fx.h` (families, neighbours, tokens and two lists that keep their rows); all
  three are on top of `tests/ui_sim_dialog_fx.h`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Design +0x28, materials | `std::vector` of counted materials | `Show`, `DoWinProcMessage` erases | `Show`, destructor | CRT `new` |
| College +0x74, students | `std::map` of counted rows by person data | `ListStudents` | `ListStudents`, `OnGenMessage6`, destructor | CRT `new` |

## The neighbourhood view, its control panel and the panel's pages (lane 261225zy, 2026-12-26)
Every own slot, constructor, destructor, class factory and helper of the five classes, `original_calls: []`.

**The view** (hooks and status under `cTSWinProcNeighborhood`)
- **`cTSWinProcNeighborhood`** (0x28 bytes, class `0x17f5752a`, factory `0x67505e`; vtables `0xde7bdc`, +4 `0xde7bf4`, +8
  `0xde7c08`): the window that holds the scene. When it arrives (`0x675096`) it makes the scene's window (`0x854450ff`), puts
  it behind its other children and gives it the keyboard, then makes the panel and the name bar. The factory gives the object
  itself, uncounted.
- **What is behind the scene** is the setting `neighborhoodWindowFillColor`, an expression such as `(0.5, 0.5, 0.5)`. A change
  is kept but only used when the scene's window is made. Text that is no colour throws inside and changes nothing.
- **The debug display** (`0x674cac`): with the service there, the first view puts its window on the main one, hidden.
  That window, `cGZWinDebugDisplay`, is described in `window-classes.md`.

**The panel** (same group)
- **`cTSWinProcNeighborhoodUCP`** (0x34 bytes, vtables `0xdf6e3c`, +8 `0xdf6eb0`, +0xc `0xdf6ed0`): made by the view, no
  factory. It loads four pages with `0x749ea0` (script, class): families (`0x49001004`, `0x8c8d4566`; not in a vacation place),
  lots (`0x49001003`, `0x0c8ffd4a`), options (`0x49001028`, `0x57d98e37`), decorations (`0x4d517180`, `0xad51adc0`).
- **`SetMode`** (`0x74b2bf`) shows one page and puts the others away. The camera buttons work while held (`0x74beb7`).
- **A neighbourhood came up** (`0x74a7f9`): the settings keep sets of names (`src/ui/cTSWinProcNeighborhoodUCPEntered.size.cpp`):
  which packages were visited, and in which main neighbourhoods a pack's neighbourhood was already offered. A new one gets the
  welcome. For packs 1, 2, 3 and 10 that have no neighbourhood here, it asks whether to add one (`0x749c2f`); which script asks
  and which kind it adds are properties of the layout script `0xcc870a1b`, window `0x50885654`.
- **The dialogs' procedure** is `nTSUI::cTSGenericDialogWinProc` (8 bytes, `0xdf63c4`): a button's click ends the modal run
  with the button's id.

**The pages** (under `cTSWinProcNeighborhoodUCPSubPanels`), on `cTSWinProcNeighborhoodSubPanel`. Their factories give the
+0x10 face, uncounted.
- **`cTSWinProcNeighborhoodUCPSubPanelFamilies`** (0x1c bytes, factory `0x5d7751`): the family catalog, and the buttons that
  make a family, evict one and send Sims to college.
- **`cTSWinProcNeighborhoodUCPSubPanelTools`** (0x2c bytes, factory `0x5da101`): the lots' tools, and one of four parts: the lot
  catalog, the sizes of new lots, those of new beach lots, the catalogue's permanent lots.
- **`cTSWinProcNeighborhoodUCPSubPanelCANHObjects`** (0x40 bytes, factory `0x5dc23e`): decorations of five kinds, picked from
  `cTSWinProcCatalog`'s grid, with undo, redo and the eyedropper.

**Notes for all**
- **Folded, overridden and never hooked:** `0x67546f` (the view's and the dialog procedure's QueryInterface) is also
  `cGZDummyWinProc`'s.
- **ORIGINAL-BUG** (kept): a neighbourhood an older version noted by its prefix counts as visited once and as new the next time,
  since `0x74a7f9` takes the prefix out and does not put the package in.
- **DEVIATION(init):** unset in the original until the page has a window: the lots page's part and list (`0x5d9201`), the
  decorations page's undo manager and kind (`0x5dbfeb`). `0x749c2f` leaves a count unset that its dialog always writes.
- **A class factory's answer is a bool in `al`:** test `static_cast<uint8_t>(GetClassObject(...))`, as `0x749ef4` does.
- **The panel's button `0x2bf08bed`,** always disabled, is the custom content browser's; the view's window `0x4be6ed80` in the middle
  of the top edge asks where to go.
- **Tests:** `tests/ui_winproc_neighborhood_view.cpp`, `_panel.cpp`, `_families.cpp`, `_tools.cpp`, `_decorations.cpp`; fixture
  `ui_winproc_neighborhood_panel_fx.h`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| View +0x20, panel +0x14, decorations +0x20, the messages listened to | `MessageIdSet` | constructor | destructor | CRT `new` |
| View +0x18, +0x1c, the panel and the name bar | counted | `OnAttached` | `OnDetached`, destructor | game `new` |
| Pages' grids (families +0x18, lots +0x24 and +0x28, decorations +0x18) | counted | `OnGenMessage5` | `OnGenMessage6`, destructor | game `new` |

## The move-in tool and the story's welcome window (lane 261226d, 2026-12-26)
Both classes are complete, in real C++ (`REGISTER_VT_PAIRS`), `original_calls: []`.

**`cTSUserToolNeighborhoodMoveIn`** (0xd8 bytes, vtable `0xde9084`, class `0x89628273`, factory `0x6874e6`), on
`cTSNHoodUserToolBase`: the neighbourhood's default tool.
- **Modes** (`SetMode`, `0x6895ce`): 1 a family in hand moves in, or without one the player looks around; 2 the family being
  played goes to a community lot; 3 that family, on vacation, looks for lodging. Message `0xba` (a lot is played, or no longer)
  picks the mode again. Each mode has its cursors and outlines (`0x52001524`).
- **The mouse** (`0x687a3b`): a move (`0x688bd1`) outlines the lot, shows the callout and moves the family's picture; a click
  (`0x68858d`) without a family waits 250 ms for a second one. The second enters the lot (`0x2bea2063`); without it the tick
  (slot 13, `0x68956e`) opens the lot's dialog. With a family in hand a click moves it in at once.
- **Which empty lots are of interest** depends on the control panel's mode (1 and 2 all, else with the family's picture shown or
  flag `0x40` of the base lot); a click on another one tells what the lot is for (`0x687aad`, on vacation `0x689c21`).
- **Refusals** (`0x687e65`): `cITSFamilyManager::CanMoveFamilyIntoLot`'s number picks a text and a picture; a university has its own
  for two of them.
- **Merging** (`0xce920bdd`): the tool posts the message to itself for each of the steps 0 to 5, so that the progress window is
  drawn in between: the window, the people and their money, the family in hand, its thumbnail, the closing messages.
- **The callout** (`0x688bd1`): who lives there, or that nobody does and the price; an apartment building's tenants, rents and a
  season for each apartment; with the setting `ShowLotPackageFilename` the lot's file.
- **ORIGINAL-BUG** (kept): `CanChooseLot` asks for family 0 where it means who lives on the lot (`0x688376`), so without a
  family in hand no lot is refused.
- **DEVIATION(ub-fix):** the game loops for ever over a member who is nobody's neighbour (`0x6871a7`); ours stops.
- **DEVIATION(init):** the lot, cursors, click point and played family are not set by the game's constructor.
- **Settled:** mouse event 10 is `cTSUserToolHandler::kPointerRefresh`; the panel's modes 1 and 2 are the families' and the lots'; the
  base lot's flag `0x40` marks an apartment; `nTSSG::cLotImposterDisplay` hears `0x6ce2f90b`.
- **Folded, never hooked:** slot 2 `0x60e708` (the base's `Release`).
- **In the base:** `cTSNHoodUserToolBase::HandleLotDragFlag` (`0x79ab67`), for message `0xdf`.

**`nTSUI::cTSWinProcViewStoryNeighborhoodWelcome`** (0xac bytes, vtables `0xde1564`, +8 `0xde15cc`, +0xc `0xde15fc`; class
`0x0d0cf3f7`, factory `0x611f7e`): the window that welcomes the player with the neighbourhood's story.
- One entry of the current album at a time, its picture and its text, with buttons for the one before and after, for the album
  itself and to close. The labels' captions in the script are formats, read once (`mPageFormat`, `mTitleFormat`).
- A key's character closes it. It runs modally (`Show`, `0x6129a2`) and not while the game changes modes.
- **Made by** the album manager through its interface (`src/ui/cITSWinProcViewStoryNeighborhoodWelcome.h`).
- **Folded or shared, overridden, never hooked:** `0x5bdfc2`, `0x146a55`, `0x5bdfc7`, `0x1f9904`, `0x5bdfcf`, `0x145520`,
  `0x60f295`.
- **Still open beside it:** `nTSUI::cAlbum` (its slot 6 is `0x60a599`) has no class of ours yet, only its interface.

**Tests:** `tests/ui_user_tool_neighborhood_move_in*.cpp` (fixture `..._fx.h`), `tests/ui_winproc_view_story_nhood_welcome.cpp`; what
is compared and what not is in their headers.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Move-in tool +0xb4, welcome window +0xa4: the messages listened to | `MessageIdSet` | constructor | destructor | CRT `new` |
| Move-in tool +0xc8, +0xcc: the callout and the family's picture | counted windows | `Init` | `Shutdown`, destructor | COM classes |
| Move-in tool +0xd4: the choice between renting and joining | counted window | first use (`0x689812`) | `Shutdown`, destructor | game `new` |
| Welcome window +0x58: the script's controls | counted control set | `Init` | `Shutdown`, destructor | UI script |
