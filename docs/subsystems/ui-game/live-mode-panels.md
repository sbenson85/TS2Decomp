# ui-game: the UI bridge and the live mode panels

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on `cTSUIBridge`, the live panel, one of its tabs or a callout over its bars.

## UI bridge and live mode panels (lane 261223m, 2026-12-23)
`cTSUIBridge` (0x18 bytes, vtables `0xde1954`, +4 `0xde19ac`) is the one object the user interface asks about the running
game (`cITSUIBridge`, iid `0x1ab66099`, `TSGlobals()` slot 15), `cTSUIBridgeRelationshipInfo` (0x98, `0xde19d8`) is what it
tells of one Sim's view of another, and `cTSWinProcLivePanelBase` (0xb8, `0xdfc040`, +8 `0xdfc0c4`, +0x14 `0xdfc108`, +0x18
`0xdfc11c`) is what the live mode panels for Sims and for pets share. With them: `cTSWinProcSeasonProgressionCtrl` (0x64,
`0xe029b0`; the season wheel), its buttons `cTSUIMultiButton` (0x10, `0xe0361c`) and `cTSUISeasonMultiButton` (0x10,
`0xe029a8`), and the zodiac signs' names (`src/ts/ZodiacNames.h`). Every slot, constructor, destructor and helper is done,
`original_calls: []`; the sources are in `src/ui/` under those names.
- **Messages in, commands out:** the game's messages reach `DoMessage` (`0x616cb4`) through the framework's server
  (`0x04fa845b`); `SendCommand` (`0x617bfa`) gives each command a message id of its own and sends it, or posts it, through the
  application's server to the windows. The table is `kCommandMessages`. Only a game speed change is posted.
- **Selecting a Sim** sends ten more commands; `0xe2` sends the same ten in another order. What each refreshes is UNKNOWN.
- **Interactions** (`0x616a2d`, `0x616930`, `0x617e12`) come from a `cEdithObjectTestSim`. Two cheats of the settings add to
  them (`bAgeSimsCheat` 1, `bAddNeighborToFamilyCheat` 0x10); `ListInteractions` leaves the cheats out. An object with bit 2
  of definition field 0x5b has none in deep snow.
- **Relationships:** `ListRelationships` (`0x617772`) makes an info for each neighbour met. The flags are relationship value 1;
  an acquaintance is no friend and has a ratio above 0.001.
- **The panel base is abstract:** `SelectPanel` (slot 25) and `TogglePanel` (+0x14 slot 3) are the derived panels'. The Sims'
  and the pets' are sections of their own below. They call the constructor `0x778514`, the destructor `0x63e7dc` and the
  members, `AddPanel` (`0x778697`) among them: a sub-panel's window and procedure, both counted.
- **Ticks:** the pause button blinks every 500 ms while the game is paused, another button while global 0x33 has bit 1.
- **Folded slots (overridden, never hooked: other classes' tables have them too):** the getters of the relationship info that
  return a whole member, and the reference counting. `0x7d4587` is a five-byte jump to `0x7dc59a`.
- **STL, not reimplemented:** `0x1c02fb`, `0x1c04a4`, `0x1c0366` (the message id sets), `0x6069a8`, `0x746211`, `0x7784cd`
  (the vector of panels), `0x23a735`, `0x1441c5`.
- **DEVIATION(init):** `0x61675b` leaves four words of a new relationship info unset; ours clears them, as `Load` does.
- **Fixture:** `tests/ui_live_panel_fx.h` adds to the vacation dialogs' world the weather, the seasons, the wheel's window, a
  Sim with its object and person data, and the checks of constructors, deleting destructors and `Release`.
- **Not converted yet:** four files have local views of these interfaces from before (`cTSWinProcPhoneBookDialog.cpp`,
  `cTSWinProcGoOnVacationDialog.cpp`, `ts/cTSUserToolUndoable.cpp`, `ts/UserTools.size.cpp`), and `ifaces::cITSUIBridge` in
  `ts/cTSGlobals.size.cpp`.

## Personality and relationship panels (lane 261223zl, 2026-12-23)
Two sub-panels of the live mode control panel (`cITSWinProcUCPSubPanel`, iid `0xcbb39432`), with the popups and cells that only
they make. All in `src/ui/` under their names; `original_calls: []`.

| Class | Size | Tables | What it is |
| --- | --- | --- | --- |
| `cTSWinProcPanelPersonality` (class `0x37e17d03`) | 0x23c | `0xde60ac`, +8 `0xde6114`, +0x14 `0xde6158`, +0x18 `0xde6168` | the selected Sim's traits, star sign and fitness |
| `ZodiacSigns` | 0x1d4 | none | picture and name of each sign, a member of it |
| `cTSWinProcSimBioPopup` | 0xa0 | `0xdfcc44`, +8 `0xdfccc0`, +0x90 `0xdfcd18` | the biography, which the player can edit |
| `cTSWinProcReputationDialog` | 0xb0 | `0xdfcd64`, +8 `0xdfcde0`, +0x90 `0xdfce38` | the reputation (person data `0xe4`) as words and bars |
| `cTSWinProcPanelRelationships` (class `0x47e17d0e`) | 0x198 | `0xde61ec`, +8 `0xde62a8`, +0xc `0xde62bc`, +0x160 `0xde62d0`, +0x164 `0xde6314` | a grid of the selected Sim's relationships |
| `cTSWinProcRelationshipThumbnail` | 0x94 | `0xde6348`, +8 `0xde63b0` | one cell of it |
| `cTSWinProcRelationshipDescription` | 0xa0 | `0xde63e8`, +8 `0xde6464`, +0x90 `0xde64bc` | the popup that describes one |

- **What refreshes them:** messages of `cTSUIBridge`: `0xbabfaa73` traits, `0x4e1797d2` body shape, `0x3abe8f7f` relationships,
  `0xd566030a` reputation. A panel that is hidden, or inside something hidden, ignores them. `UpdateBodyShape`, `UpdateTraits`
  and `SetFilter` read the bridge's selected Sim or the one kept by slot 4 of the sub-panel face.
- **Testing cheats** (`cITSGlobals` slot 31) make the trait bars and the relationship bars editable. A trait the player drags
  goes into the person data, and the star sign becomes the nearest one to the new traits (`0xc0c31a`); a score goes into the
  relationship table (values 0 and 2, `0x66147f`).
- **The game message `0x82`** (an object is gone, its id in data 1) makes the personality panel forget its Sim.
- **The order of the list** (`0x65e82a`): whom the Sim interacts with now, then whom it is about to; those on the lot; the higher
  lifetime score; the catalog text; the first name. The filter for levels sorts by the level of kind 0 instead (`0x65e7fc`), and
  is off for pets, toddlers and children.
- **`ORIGINAL-BUG`:** `0x65e82a` looks at the low byte of `_stricmp` only, so names with letters outside ASCII can sort the wrong
  way round.
- **Texts:** group `0x7f96c284`, tables `0x84` (two humans) and `0xe9` (with a pet). `cTSWinProcRelationshipDescription::Describe`
  picks the entries by species and by the strongest tie; `ShowRelationshipIcon` (`0x65fe1f`) has the icons' names.
- **Hover proxies** (`src/ui/HoverProxies.h`, `0x744829`): a script's window with property `0x030092ac` shows its tooltip for
  everything inside it too.
- **Fill bars:** `cITSWinProcFillBar` and `cITSWinProcStepFillBar` (`cITSWinProcFillBar.h`), made through the COM; both classes are ours
  (the two sections on bars below). The class behind `cITSWinProcPOVFamilyTree` is still the game's.
- **Slot 10** (`SetWantsShown`) swaps the parts drawn while the wants and fears are shown beside the panel.
- **Slots that are thunks:** slot 4 of the personality panel's +8 face (`0x65cbc7`) goes to `0x65d2be`, which takes the object
  itself; slot 3 of the relationship panel's +0x164 face (`0x65fd15`) goes to `0x65fc62`, which takes the +0x160 face.
- **Folded slots (in our tables, never hooked):** `0x5d723b`, `0x5da4c4`, `0x65ef9e`, `0x660a04`, `0x780674`,
  and `0x660f2d` (its row is `cTSWinProcInventory`'s). The biography's slot 6 (`0x5d8650`) only calls the popup's: inherited.
  Slot 26 of the reputation (`0x780b4a`) is a jump to `0x780bda`, slot 7 of the biography (`0x5d8ecb`) one to the popup's.
- **STL, not reimplemented:** `0x65e34f`, `0x65e36f`, `0x65e38f` (the list's sort), `0x2226e7`, `0x225aac`.
- **`DEVIATION(init)`:** `+0x184` and `+0x188` of the relationship panel, `+0x94` of the biography, `+0x98` of the description, and the
  value `0x780bda` scans from a level's text.
- **Fixture:** `tests/ui_winproc_panel_fx.h` adds to the live panels' world a Sim with its person data, fill bars made through the
  COM, and stand-ins on both sides for the popup's and the grid's members (`PopupStands`, `GridStands`), so that a class derived from
  one of them is tested alone. The stand-ins are put on the image's code, on our table's entry and on the hook row's function.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| relationship panel +0x178 | `std::vector` of counted infos | `SetFilter` | `SetFilter`, slot 7, destructor | CRT `new` |
| personality panel +0x20, +0x28; relationship panel +0x16c; reputation +0x98 | `std::set<uint32_t>` | constructor | destructor | CRT `new` |

## Motives, wants and rewards panels (lane 261223zj, 2026-12-23)
The three sub-panels of the live mode's control panel, all on `cTSWinProcUCPSubPanel` (window at +0x10), and what they own:
`cTSWinProcPanelMotives` (0x30 bytes; `0xde21f4`, +8 `0xde225c`, +0x14 `0xde22a0`), `cTSWinProcPanelWantsAndFears` (0x118;
`0xde6714`, `0xde677c`, `0xde67c0`) with its `cTSWinProcWantThumbnail` (0x38; `0xde6810`, +8 `0xde6878`), and
`cTSWinProcPanelRewards` (0x50; `0xde6a1c`, `0xde6a88`, `0xde6acc`, +0x18 `0xde6aec`) with its `cTSWinProcAddToInventoryPanel`
(0x34; `0xde71cc`). Every class is whole; sources in `src/ui/` under those names, hooks and status in one group,
`cTSWinProcPanelsRewardsWantsMotives`.
- **Sub-panel slots:** slot 4 (+8) fills the panel for the selected Sim when it is shown; slot 7 shows it; slot 9 follows that;
  slot 10 chooses between two sets of controls (for when the wants are shown beside it, and for when not).
- **Motives:** ten children, one view for each kind of Sim (`0xa003` to `0xa00a`), and in each a bar for each motive. The bars are
  made through GZCOM (class `0xcb983199`, not written yet). A PlantSim, a Servo and a familiar have views of their own;
  `MotiveSimKinds.h` tells the last two.
- **Wants:** seven layouts (children `0x2e9e02ba`, `0xce9c9e38`, ...) that differ in the number of slots, `LayoutFor`
  (`0x663569`) picks one. A slot's number is the want's index, or 100 and the fear's. Another number of slots runs through the
  states of `State`, one `Animate` (`0x665de6`) a tick, from the panel that holds this one. Locked slots are kept oldest first and
  the oldest goes when the limit is passed.
- **Thumbnail:** tells its window's parent `0x2dd55ce1` (selected), `0x4dc314af` (lock) and `0x2ea8b9be` (unlock). With the
  testing cheats and the control key a click fulfils the want instead (`RecordWant`).
- **Rewards:** four grids behind one interface (`cITSWinProcRewardsCatalog`): career rewards, aspiration rewards, the Sim's
  inventory, the shopping cart. The shown one is `mMode`, remembered in the control panel's state (`0x8db06363`). Disabled, the
  panel only shows the inventory or the cart. Undo and redo are the cart's own in the cart and the tools' elsewhere.
  Detaching lets go of every grid but the cart, which stays until the destructor.
- **Object in hand:** the message `0xac76f61e` says that the player picked up an object; the add-to-inventory panel then takes
  the inventory's place. Its button's command `0x2f726bad` and the message `0xb18c57ae` put the object away. `PutObject` (`0x6688b7`)
  has the inventory manager (`0x5b3b10`, `0x5b3f50`) make or show the token and puts it in the cell of its kind
  (`InventoryGroups`, `0xc25880`).
- **Now all ours:** all four grids (`cTSWinProcCareerRewardsCatalog`, `cTSWinProcAspirationRewardsCatalog`,
  `cTSWinProcInventoryNew`, `cTSWinProcShoppingCart`), `cTSWinProcWantInfoPopup`, `cTSInventoryManager`, and
  `InventoryGroups` switched to our full classes in `261223zw` and `261223zv` (`original_calls: []` across
  `cTSWinProcPanelRewards`).
- **Not reached by the game:** the aspiration rewards are asked for without a check for a simulation bridge (`0x669c0d`); a
  locked slot without a thumbnail (`0x662f06`) and an object with a token but not in the object table (`0x66899b`) crash the original.
- **Library code, never hooked:** `0xc255a0`, `0xc257b0`, `0xb6def0`, `0x472800`, `0x662deb`, `0x66767d`; compiler-generated:
  `0xc25420`, `0x6676a6`, `0x667cb6` (an `InventoryGroup`'s constructor, copy and destructor).
- **Fixtures:** `tests/ui_winproc_panels_fx.h` (a panel in its window with a selected Sim, on the vacation dialogs' world),
  `ui_winproc_panel_wants_fx.h` (wants, animations), `ui_winproc_panel_rewards_fx.h` (objects, tokens, an inventory).

## Job panel (lane 261223zm, 2026-12-23)

`src/ui/cTSWinProcPanelJob.*` with its pages in `cTSWinProcPanelJobPages.size.cpp` and `cTSWinProcPanelJobStudies.size.cpp`, what they do
alike in `PanelJobParts.*` (written out in each page in the game), the popup in `cTSWinProcMajorDescriptionPopup.*`; also new:
`src/ts/cTSBadge.*` and `src/gz/TiledBlit.*`.

**`cTSWinProcPanelJob`** (`0xb0` B; class id `0x77e17d08`, factory `0x655682`): the live mode panel with the selected Sim's career, on
`cTSWinProcUCPSubPanel` with two faces more: `cITSWinProcPanelJob` at +0x14 (`0xde5e5c`) and `cIGZMessageTarget2` at +0x18 (`0xde5e7c`).
- **A page for each age** (`ShowSim` `0x65a64f`): toddler `0xa1` (empty), child `0xa2` (school), teen `0xa3` (tabs school / job), job `0xa4`
  (adults, and elders without a pension), pensioner `0xa9` (tabs pension / job; person data `0x7b` > 0), student `0xaa`, graduate `0xab`.
  A teen or pensioner without a job has one page and no tabs. Babies have none.
- **News** comes three ways: window messages of the UI bridge (`0x3abe58e6` career, `0x3abd2aba` skills), game messages (`0x82` the Sim is
  deleted, `0x90896788` another badge), and the panel's own windows (`0xad9ddd08`, `0xee963b5e`: the level animation has played). All
  but the last do nothing while the panel is hidden.
- **Skills** (`UpdateSkills` `0x65a98d`): seven step bars of 1000 points in steps of 10. A cheat makes them editable; a value the player
  has set is stored first. The mark is at the last step the next job level needs (career constants `0x1004` to `0x100b`), or the major
  until the degree.
- **Friends** (`0x6581ca`): those of the household (family slot 61 `FlushChanges`, which answers how many there are) and those the bridge
  counts, against constant `0x1003`; a Sim of an unplayed family (id >= `0x7d00`) counts its own. Bigfoot (monster flag `0x200`) needs none.
- **The studies** (`ShowStudies` `0x655e2b`): the column `0x2ea70181` has the semesters from the bottom up, the class bar is as high as
  the semester and shows the class performance, red or green by the points it takes to pass. A new semester plays an animation and
  only then fades from the old bar and level windows to the new ones (`FinishLevelAnimation`, in `0x655488`); the two bars change
  places for it. The grade scale is a text, `lowest,highest,middle` (table 200, entry `0x22`), so a language can have its own.
- **A text of its own** (+0x14 face slots 5 and 6) takes the place of what there is to do this semester, and hides the exam hours.
- **Deviations:** three crashes of the original are guarded (`DEVIATION(ub-fix)`): a major without semesters (`0x657119`), a level window
  without its successor (`0x657295`, `0x657301`), and the end of the animation after the Sim has gone (`0x655544`).

**`cTSWinProcMajorDescriptionPopup`** (`0x98` B; tables `0xde5ea4`, `0xde5f20`, own face `0xde5f78` at +0x90): made when the mouse first enters
the major's name, on `cTSWinProcPopup`. It grows and shrinks with the description and the number of skills (`0x6556ed`).

**`cTSBadge`** (`0x18` B; `0xdd83b0`, `cITSBadge` `0xdd83cc` at +8): a talent badge, made of an inventory entry whose first property is the
progress: bronze from 333, silver from 666, gold from 999. The token of the talent makes each one a level better (`CollectBadges` `0x54c610`).

**`TileBlit`** `0x92c990` and **`BlitNinePieces`** `0x92c370`: tiled drawing between buffers, also of the callout boxes and the HTML window.

**Now all ours:** `cTSWinProcBadgeGrid` (`0x77e2fa`) and `cTSWinProcBusinessRewards` (`0x77c6b4`) switched to our classes in `261223zx`; `0x744829`, `0x741eff` (`261223zg`), and `0x935195` are all switched to ours too (`original_calls: []` across the whole panel).

**Folded bodies, never hooked:** the fill bars' `0x624f5b`, `0x625390`, `0x24bdc0`, `0x512840`, `0x5bde30` (the bar in steps has them in our tables); popup
`0x5d723b` (own face's slot 3), `0x5d8650` (slot 6); badge `0x147a30`, `0x46390`, `0x57cc90`, `0x145770`, `0x146a50`, `0x1f9aa0`, `0x1b9538`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| panel +0x1c, +0x28 | sets of message ids | constructor | destructor | CRT `new` |
| panel +0x34 bars, +0x50, +0x60, +0x6c | references | attach; class bars with the first student | detach | COM |
| panel +0x54, +0x58, +0x5c, +0x64, +0x68 | images, references | with the first student | detach | COM |
| panel +0x70 popup, +0x74 badge grid | references | first shown; attach | detach (the popup's window is destroyed) | game `new` |

## The bar in steps (lane 261224zg, 2026-12-24)
`cTSWinProcStepFillBar` (0x98 bytes; tables `0xde23f4` and, at +8, `0xde245c`; COM class `0xcc30c4fb`): the window procedure of the
bars of skills, traits, relationships and days. A real class with the compiler's vtables, `original_calls: []`; tests in
`tests/ui_winproc_step_fill_bar.cpp`, hooks and status in the group of its name.

- **Windows of its script:** the bar (3), a bitmap of which only the filled rectangle is drawn; buttons for less (1) and more (2); a
  button that marks the value and can be dragged (6); two patterns (7 rising, 8 falling). The captions of the children of window 9
  are its properties. They are read when the bar is first attached.
- **Steps.** `SetStep` takes how many steps the bar has. A click or a drag gives the nearest step, held between the lower and the
  upper limit, and only while the bar is editable.
- **Gliding.** `SetValue(value, notify, animate)` with `animate` starts a stopwatch; each tick shows a part between the old and the
  new value, with the pattern drawn on a copy of the image, until the animation time is over.
- **Who is told:** the host window, about each change and about the mouse coming and going, with the bar's address in the message.
- **Hooked:** the constructor, the factory `0x6245b8`, and `ScaleBetweenRanges` (`0x624359`), which sliders and preview dialogs use too.
- **Folded, never hooked:** the small getters and setters named in the header. Verified through our tables.
- **`DEVIATION(init)`:** the filled rectangle (+0x48), the pattern's pace (+0x84) and the glide's start (+0x8c) are unset in the
  original's constructor (`0x623f89`) and first used after they are set.
- **The window flag `0x2000`** set on attaching (`0x62539d`) is `cGZWin::kFlagTimerWindow`.
- **Containers:** none; the images, the bar's bitmap and the button are counted, and dropped on detaching or by the destructor.

## The gradient bar, the motive bar and the queue icon (lane 261225l, 2026-12-25)
Three real classes with the compiler's vtables on every face, `original_calls: []`. Tests: `tests/ui_winproc_gradient_fill_bar.cpp`,
`tests/ui_winproc_motive_bar.cpp`, `tests/ui_win_action_queue_icon.cpp` over `tests/ui_hud_widgets_fx.h` (a clock the stopwatches
read, buttons, picture buffers); hooks and status in the groups of their names.

**`cTSWinProcGradientFillBar`** (0xc0 bytes; tables `0xde2570`, +8 `0xde25d8`, +12 `0xde2644`; COM class `0x4bdf049e`, factory `0x625aeb`)
- **Drawing.** The whole bar takes one line of the gradient picture (window 4), the one at the value's place, and the alpha of the bar's
  own picture (window 3): the colour shows the value, not a length. While it glides a pattern (5) runs over a copy instead.
- **Buttons** (1 less, 2 more) move the value by a pixel. The bar hangs its third face on both as a message filter to learn when one is
  held; after 150 ms the tick repeats the step.
- **`ORIGINAL-BUG`:** `0x626d74` repeats only on ticks an even number of milliseconds after the press, so the pace depends on the frame rate.
- **`DEVIATION(ub-fix)`:** a step on a bar without a picture (`0x626568`) divides by a length of 0. Both sides end at the limit and tell the host.

**`cTSWinProcMotiveBar`** (0xd0 bytes; tables `0xde22cc`, +8 `0xde2334`, +12 `0xde2350`; COM class `0xcb983199`, factory `0x622bae`)
- It shows a motive (`SetMotive`) or a word of person data (`SetPersonData`: servo power `0x68`, sunlight `0x6f`) of the selected Sim, in a
  fill bar it makes through the COM. Name and description depend on the species and on PlantSims.
- **Arrows.** Every 500 ms it records the level; the last ten and their running averages give a trend of -3 to 3, one arrow each.
- With the testing cheats on the player can drag the bar, which writes the level back. A deleted person (message `0x82`) is dropped.
- **The UI bridge** sends `0x7ab56431` (`kRefreshMood`), on which the bar reads the level anew.
- **Containers:** the message ids (a set) and the two vectors: CRT `new`, freed by the destructor.

**`cTSWinActionQueueIcon`** (0x184 bytes; tables `0xdff1ac`, +0xf8 `0xdff464`): a `cGZWin` with one of two frames (`0x100` main queue, `0x200` sub
queue), the picture of the interaction's object, and marks for cancelled (4), current (5) and under the mouse (6).
- **No COM class.** Only `cTSUIActionQueue` (next section) makes the icons; it places them, too.
- **Places.** The first `SlideTo` after `SetInteraction` moves at once, later ones glide by the script's `kAnimationSteps` and `kAnimationDelta`.
- **`ORIGINAL-BUG`:** `0x7ade06` asks for the picture only when it is of something else, but shows it anew also when only whether the
  interaction can be cancelled has changed: the icon loses its picture until the next interaction.
- `ts2_rva_10de53c` (the sound `ui_queue_delete`) is owned in `standalone/owned_statics/cTSWinActionQueueIcon.cpp`.

**Library code, no row and no hook:** `0x1441c5`, `0x1c024b`, `0x5d33ae`, `0x6237ad`, `0x141455`,
`0x14205a`, `0x141136`, `0x217dab`, `0x744992` (note: `0xb6def0` is a `cNotificationHelp1` game helper with ~25 callers, left open for `src/rz/cNotificationHelp1`, matched equivalently here by `mWindowMessages.mIds.insert`). **Folded, never hooked:** the getters and setters the headers mark "folded"; thunk `0x625b31`.

## The action queue (lane 261225w, 2026-12-25)
`cTSUIActionQueue` (0x30 bytes, class id `0x6d3c721e`, own face `cITSUIActionQueue` iid `0x6d3c7223`; vtables `0xdecd6c`, +8
`0xdecd8c`) keeps the icons of what the selected Sim is doing and is about to do. A `cTSUIService`; every slot, constructor,
destructor and helper is in `src/ui/cTSUIActionQueue.size.cpp`. Only its factory (`0x6c892f`) is hooked.
- **Each tick** (`0x6c8c6a`), on a lot and outside build mode, it lists the Sim's current interaction, the selected one, the pending
  ones and the action queue, keeps the icons it has for them, makes those it lacks and puts the rest back in the pool. Elsewhere, or
  with nobody selected, all go back. Interactions without a group have no icon.
- **Places:** the main queue is a row from the left, the sub queue a column down from its first place, starting `GetSubQueueGap` below.
  The row's first icon and all but the last of the column are drawn as linked.
- **`Add`** (`0x6c87c1`), for an interaction the player has just chosen, starts its icon at the cursor, with the sound `ui_queue`
  (`ts2_rva_10de538`); the next tick slides it to its place.
- **`KeepRightOf`** (slot 6) is told the right edge of a panel by that panel's layout (`0x631389`): the queue starts 8 pixels beside
  it, never left of the script's place. The modes (`0x6195a1`, `0x619a89`, `0x61a67f`) show and hide the queue with slot 4.
- **Script** `0xccd02691`: `kLocationX`, `kLocationY`, `kIconMarginX` (60, 10 and 5 without it). Twelve icons are made ahead.
- **DEVIATION(init):** `0x6c8723` leaves the four numbers unset until the first tick on a lot; ours start as 0.
- **Folded, never hooked:** `0x149cd0` (`IsVisible`).

## The callouts over the live panel's bars (lane 261224e, 2026-12-24)
The four callouts `cTSWinProcLivePanel` shows over its mood, aspiration, influence and lifetime bars. Real classes on
`cTSWinProcPopup` with a face of their own at +0x90, by which the live panel asks for them. Sources in `src/ui/`, tests in
`tests/ui_live_panel_callouts.cpp` and `tests/ui_localized_format.cpp`, hooks and status in the group `LivePanelCallouts`.

| Class | Size | Vtables | Own face | Default script |
|---|---|---|---|---|
| `cTSWinProcAspirationScorePopup` | 0xc0 | 0xdf80a4, 0xdf8120, 0xdf8178 | 0x6dd54721 | 0x4906502a |
| `cTSWinProcInfluenceScorePopup` | 0xb8 | 0xdf81a0, 0xdf821c, 0xdf8274 | 0xee9b1f24 | 0x49065030 |
| `cTSWinProcLTAScorePopup` | 0xc0 | 0xdf8398 (31 slots), 0xdf8418, 0xdf8470 | 0x34161833 | 0x0bb4001d |
| `cTSWinProcMoodPopup` | 0xa8 | 0xdf829c, 0xdf8318, 0xdf8370 | 0x8dfd25f9 | 0x49064908 |

- **Who makes them.** Only the live panel (0x63f678, 0x63f84f, 0x63fa26, 0x63fbfd), and 0x6456ec, which makes a mood callout
  with the script 0xfeedcac2. So the four constructors are hooked, and every other body is reached through our tables.
- **How they are laid out.** When its window is attached (slot 6) a callout measures how far apart its script's windows are.
  Each time it is shown (slot 26) it gives the texts their captions for the selected Sim and moves each to that distance below
  the one before; the frames follow their texts and the window follows the last. `src/ui/CalloutParts.h` holds what the four do
  alike (`callout::TextColumn`); the game has it inlined in each.
- **Aspiration.** The text about the score is chosen by age (tables 0x9a to 0x9d), primary aspiration (13 entries for each),
  level and gender. A score of 50 or 75 adds a word of praise. Below it stands the lifetime want with its picture, or nothing.
- **Influence.** The level (table 0x9e), the points, and what the next level still takes: `cITSPerson` slot 64 less
  `cITSUIBridge` slot 14, at least 0. The highest level is 4 (person data 0xb0; the points are 0xb2).
- **Lifetime.** The score (person data 0xd8) picks a level from the list of scores in text 0x2c1/1 (group 0x7fa7dc7c); the
  benefits are those earned (0xd9) less those used (0xda). Below it the secondary aspiration. FreeTime (option bit 0x2000)
  chooses between two sets of texts in the script.
- **Numbers.** `ui_text::AppendLocalizedFormat` (0x7439b0) is a Sprintf that knows `%d` and `%s` and has the language service
  write the numbers. Only the influence callout's points use it.
- **ORIGINAL-BUG** (kept): romance as the secondary aspiration gets the description of growing up (0x75c85c); a lifetime score
  below the first level is taken for the level itself (0x75c507); the levels are compared without signs (0x75c531);
  0x7439b0 drops the character after a % that stands for nothing (0x743ab5).
- **Fixture:** `Parts` in `tests/ui_live_panel_callouts.cpp`: a selected Sim, the want and a script's windows on the inventory
  panel's world (`tests/ui_inventory_fx.h`).

## The lifetime aspiration benefits and the secondary aspiration (lane 261224k, 2026-12-24)
The dialog where the player spends the points of a Sim's lifetime aspiration, its popup, and the dialog it opens to ask for a
secondary aspiration. Real classes with the compiler's vtables; sources in `src/ui/`, tests in
`tests/ui_winproc_lta_rewards.cpp` and `tests/ui_winproc_secondary_aspiration_chooser.cpp` (world:
`tests/ui_winproc_lta_rewards_fx.h`), hooks and status in the group `cTSWinProcLTARewards`.

| Class | Size | Vtables | What it is |
|---|---|---|---|
| `cTSWinProcLTARewards` | 0x108 | 0xdfd29c (28 slots), 0xdfd310 | the benefits, a sister of `cTSWinProcBusinessRewards` |
| `cTSWinProcLTARewardPopup` | 0xd8 | 0xdfd324 (31 slots), 0xdfd3a4 | what one benefit is; twin of `cTSWinProcBusinessRewardPopup` |
| `cTSWinProcSecondaryAspirationChooser` | 0x90 | 0xe02b18 (31 slots), 0xe02b98, 0xe02bac | the choice of an aspiration, a sister of `cTSWinProcSetAspirationDialog` |

- **Who makes them.** The aspiration rewards' catalog (0x66f9e5) the benefits' dialog, 0x787650 the chooser, both the popup.
- **The benefits' object** (0x13e4861c, `lifetime_benefits` in `src/ui/cTSWinProcLTARewards.h`) has the texts (table 0x95,
  `title|description`), the pictures, the numbers of the tracks (constants 0x1019: the two general tracks, then each
  aspiration's) and the costs (0x101a). Benefit n of track t is t * 4 + n, counted from 1; 0x25 is "a secondary
  aspiration" before one is chosen, 0x26 + the number of its track after that.
- **What a Sim has** is a token of its inventory (0x33e355c0): property t + 2 is how many benefits of track t. Points earned
  and spent are person data 0xd9 and 0xda. The secondary aspiration is a token too (0x53d08989, property 0), and one more bit
  of person data 0x2e.
- **Accepting** runs `CT - GiveBenefits` for each new benefit up to 0x25 on the lot's controller, writes the token and the
  points and marks the lot as changed. Cancelling takes away a secondary aspiration that was chosen in the dialog.
- **Tracks 3 and 4** (the aspirations') are locked for toddlers, children and Sims still growing up (0x40).
- **ORIGINAL-BUG:** 0x7864fa takes the last track for the secondary aspiration's; 0x786d6b compares the mask's height where the
  picture's is meant; 0x7d6cef has the comparison of the heights the wrong way round. None shows with the game's own data.
- **DEVIATION(ub-fix):** 0x78642e (no controller on the lot) and 0x7d6cc6 (a benefit without a picture) crash the game; ours
  skip the script and keep the last picture. **DEVIATION(init):** 0x78607f and 0x7d659e leave fields unset.
- **Not hooked:** folded bodies, run through our tables: 0x7d744f (status row here), 0x5d6cc9, 0x77e0df, 0x70eb5f, 0x70d571,
  0x77d9d1. 0x77c58c and 0x1d8050 are `std::unordered_map<int, int>` (`operator[]`), library code.
- **`cTSWinProcBaseUIDialog`** has its two bodies for derived dialogs now: `LoadWindow` (0x7baac4) and `RunModal` (0x7baa5c).

## Live mode panel for a Sim (lane 261224d, 2026-12-24)
`cTSWinProcLivePanel` (0x2f0 bytes, class id `0x77d98e46`, vtables `0xde506c`, +8 `0xde50f0`, +0x14 `0xde5134`, +0x18 `0xde5148`,
+0xb8 `0xde515c`) on `cTSWinProcLivePanelBase` ("UI bridge and live mode panels"): every slot, constructor, destructor and
helper. Only its factory (`0x63f0fb`) is hooked. Sources in `src/ui/`: `cTSWinProcLivePanel.size.cpp` (window, messages,
commands), `...Layout.size.cpp` (what is shown where), `...Person.size.cpp` (what it says of the Sim), `...Callouts.size.cpp`.
- **Parts:** one script has them all. With the wants folded away other copies of the mood bar, the buttons and the marks are
  shown than with them; `mShowsWants` picks between the two of each pair, `Layout` (`0x640294`) puts them side by side.
- **Sub-panels:** motives, relationships, job, simology, rewards, satisfaction, in that order in the base's row, and the wants
  apart from it. Each is a class of the COM and a script. Rewards and satisfaction share a place: a Sim of the kind
  `IsAutonomyForced` has the second, others the first.
- **The left end has two looks,** chosen by the control panel (`SetSecondLeftEnd`). The second is for a Sim chooser with a second skewer.
- **The wants' frame** is wide for more than four slots; a picture plays while it changes (`AnimateWantsFrame`, a step each
  tick). The influence bar does the same between its five levels (`AnimateInfluenceLevel`).
- **What is left of an age** is shown in one of eleven parts: by age, for PlantSims, for those who went to college, and for
  servos, whose part has no bar. A student has a part for the year with two bars for each semester (before and after the exam)
  or the graduate's; on vacation the days of the stay count, which `BookedVacationDays` (`0x54af60`) reads from the token of
  the booking in the lot's inventory (category 2, property 1 is 1, property 2 the days).
- **Callouts:** four classes on `cTSWinProcPopup` (constructors `0x759871`, `0x7598b1`, `0x7598f1`, `0x759962`; "The
  callouts over the live panel's bars"). The mood's is the pet panel's too.
- **Shared with the pet panel** (`0x645a00` and others) and therefore hooked in the base: `MakeAgeBar` (`0x63edcb`, on
  `MakeStepBar`, `0x63ec59`) and `GetOpenPanelWindow` (`0x778a18`).
- **ORIGINAL-BUG** (kept): `0x644646` sets the level's influence bar once for every bar there is, and no other.
- **DEVIATION:** with nobody selected
  nobody's lifetime score is asked, a year of college other than 1 to 4 has no bars, a missing last picture is not hidden
  (ub-fix); seven fields the constructor leaves unset start as 0 (init). Detaching matches `0x6427ca` (releases the seven
  non-plant age parts, keeping the three plant ones until destruction; lane 261224r).
- **Folded, never hooked:** `0x5da174` (`HideLifetimeCallout`, also of `cTSWinProcLotCatalog`).
- **Fixture:** `tests/ui_winproc_live_panel_fx.h`, on the job panel's and the vacation dialogs' worlds: the panel's whole window,
  a Sim with a life, a school and wants, and the sub-panels.

## Live mode panel for a pet (lane 261224o, 2026-12-24)
`cTSWinProcLivePetPanel` (0x118 bytes, class id `0x715335af`, vtables `0xde519c`, +8 `0xde5220`, +0x14 `0xde5264`, +0x18 `0xde5278`,
+0xb8 `0xde528c`) on `cTSWinProcLivePanelBase`: every slot, constructor, destructor and helper, in
`src/ui/cTSWinProcLivePetPanel.size.cpp`. Only its factory (`0x645383`) is hooked. Much smaller than the Sims' panel: no wants, no
influence, no lifetime aspiration and one mood bar, which is shown while no sub-panel or the motives' is open.
- **Sub-panels:** motives, relationships, career, petology, in that order in the base's row; button, class, script and window of
  each are one table in ours, four functions in the original (`0x6453cc`, `0x645405`, `0x645477`, `0x64543e`). One that can't be
  made is left out of the row, and those after it move up. The career's window has another id than its script.
- **What is left of an age** is shown in one of six parts, kitten, cat, elder cat, puppy, dog, elder dog, by
  `cITSPerson::GetAgeCategory`; a familiar has a part of its own (`0x0ad8a9f0`) without a bar. Two pictures in the part play while
  the bar glides. An elder's text has the days so far, the person data `0x5c` added (UNKNOWN: since when those count).
- **Clock:** the button that blinks for the base has the day of the week and the time as its caption.
- **Kept over a closing** in the control panel's state: whether the panel was closed by the toggle, the open and the last panel.
- **Messages:** `0x2d1bd953` (another person selected) animates, `0x4c4f2887` (its information changed) shows at once,
  `0x7ab56431` refreshes the mood unless its bar is gliding.
- **DEVIATION:** a missing sub-panel is not used, `0x645615` takes it for granted (ub-fix); +0x10c, +0x110 and +0x114, which the
  constructor leaves unset, start as 0 (init).
- **Tests:** `tests/ui_winproc_live_pet_panel.cpp`, on the Sims' panel's world with the pets' windows and texts.

## The column of Sims (lane 261225zk, 2026-12-25)
`cTSWinProcSimChooser` (0x7c bytes, class id `0x0b93f5c6`, vtables `0xde4a7c`, +8 `0xde4ae4`) stacks the household's Sims on
skewers at the left of the live panel; each is a `cTSWinProcSimChooserThumbnail` (0x80 bytes, class id `0x6b943be0`, vtables
`0xde4b18`, +8 `0xde4b88`, +0xc `0xde4ba8`). Every slot, constructor, destructor, factory and helper is done,
`original_calls: []`.
- **Two skewers** (`ListSims`, `0x62fb0f`, the bridge's list from the last on): humans the player directs, and the others: pets,
  and humans who act on their own (`GetPersonFlags9EBit3`, `IsAutonomyForced`). The second skewer shows only with somebody on it.
- **`Update`** (`0x62fd11`, also on window message `0xed7f9ece`) makes or drops cells to the number of Sims, then gives each its
  Sim. Cell scripts `0x49060053` (family) and `0xfeed2002` (others); a cell that can't be made is left out.
- **Layout** (`0x631389`): a skewer is as high as its cells need or have room for; what doesn't fit goes to further columns
  (`0x6316fe`, `0x6315a0`), as far apart as the two skewers. Then the action queue is told where the column ends (`KeepRightOf`).
- **Numbers from the script** (ten `k...` keys, `0x6318e0`) are read by `0x744a9d`, a member of `cTSUIPropertyTable`: it belongs
  with `ui/UIPropertyReaders.h` once a second class needs it.
- **A thumbnail's background** is the pixel of a colour column for the mood (-100 to 100, best at the top, `0x63145b`), or the
  platinum picture from an aspiration score on (`0x630114`, message `0x2d2fa4e7`).
- **Buttons:** the first left click selects the Sim, the next takes the camera there; a right click makes the camera follow the
  Sim or stops it. A second button takes the first one's place while the Sim is away.
- **Where the Sim is** (`0x6302c5`, each tick): person data `0x34` has a bit for each reason (1 at work, 2 at school or class,
  4 ran away, 8 snuck out, 0x20 tour, 0x40 hike, 0x80 jog, 0x100 banished, 0x200 errands). A pet that ran away has bit 0x80
  of person data `0x54` instead, and one more reason, 0x10, after learning something (`IsTargetCoolingDown`). The 4 in person
  data `0x9f` asks for the icon and the tooltip to be made again, and is cleared.
- **The tooltip** adds the name, the last of the reasons, and what ends after some hours: vacation benefits (token `0x334f2151`,
  texts of object `0x534cb40b`) and a niceness potion (token `0xb4c9b749`, texts of object `0xb4b33ab5`).
- **DEVIATIONs:** `0x62f518` leaves the GUID and the reasons unset; `0x630140` (a pet's window without the platinum picture),
  `0x630e9a` (no object with the vacation texts) and `0x631832` (more Sims than cells) go through null or the list's end.
- **Folded, never hooked:** `0x142080`, `0x1e0950`, `0x16e970`.

## The menu of wall views (lane 261225zk, 2026-12-25)
`cTSWinProcWallChooser` (0x10 bytes, vtables `0xde7afc`, +8 `0xde7b68`) has a button for each wall view. The control panel makes it
(`0x6731a0`, no class factory) and runs it with `ChooseView` (`0x672d65`), a modal loop that says whether one was picked.
- A click on a button sets the main toolbar's view and ends the loop; a press outside, or the mouse leaving the frame, ends it with
  the view as it was. While open, the menu is hit wherever the mouse is (`0x67255c`).
- **Folded, never hooked:** `0x674378` (slot 7), `0x5d6cc9` (slot 13). Slots 17 and 18 share `0x6747a9`.

## The sell, interests and satisfaction panels (lane 261226u, 2026-12-26)
Three panels of the control panel with a class factory each, their parts, and the row of week days of the career panels. Every
slot, constructor, destructor and helper is done, `original_calls: []`.

| Class | Bytes | Class id | Vtables |
|---|---|---|---|
| `cTSWinProcSellPanel` | 0x18 | `0x8c75943d` | `0xde4f78`, +8 `0xde4fe4`, +0x14 `0xde5028` |
| `cTSWinProcPanelInterests` | 0x188 | `0x0c4484b2` | `0xde64f0`, +8 `0xde65ac`, +0xc `0xde65c0`, +0x160 `0xde65d4`, +0x164 `0xde6618` |
| `cTSWinProcInterestThumbnail` | 0x20 | - | `0xde6648`, +8 `0xde66b0` |
| `cTSWinProcPanelSatisfaction` | 0x38 | `0xb534225f` | `0xde776c`, +8 `0xde77d4`, +0x14 `0xde7818`, +0x18 `0xde7828` |
| `cTSWinProcSatisfactionPopUp` | 0x98 | - | `0xde7850`, +8 `0xde78cc`, +0x90 `0xde7924` |
| `cTSUIDaysOfWeekCtrl` | 0x2c | - | `0xdfc9f4` |

- **Sell panel:** `ShowObject` (`0x63da3e`) shows the held object's picture, name and price in the buy or the build mode's view, or
  why it can't be sold, with the button off. A reward has the price 0. The button posts
  `kMsgUseSelectedItem`, the inventory's message.
- **Interests** are a grid of thumbnails: 18 of a human, 9 of a pet (the constructor's argument; the factory makes the humans'),
  person data from `0x7c` on, 0 to 1000 in ten steps. With testing cheats on the bar can be dragged, and `Refresh` stores it.
- **Satisfaction** is owner word `0x25`, -100 to 100, shown by one of eleven windows (`0x67189a`): the levels change at -80, -60,
  -40, -20, -5, and after 5, 20, 40, 60, 80. A popup explains it half a second after the mouse enters the panel.
- **Days of the week:** bits from Monday on. In US and UK English and in Thai the row starts on Sunday. **ORIGINAL-BUG:** then
  `0x77f57a` asks for another button than the one it puts today's mark over; it shows only when a button is missing.
- **Hooked** are the factories only.
- **DEVIATION:** `0x77f327` leaves +0x28 unset, ours clears it (init).
- **Folded, never hooked:** `0x5d6cc9`; interests `0x661fd3`, `0x661eff`, `0x66235f`, `0x661f12`, `0x6627f0`, `0x660a04`,
  `0x662417`, `0x661f79`, `0x662264`; thumbnail `0x661f8e`. The popup's slots 3 (`0x671498`) and 6 (`0x5d8650`) only forward.
- **Tests:** `tests/ui_winproc_live_panels_finish*.cpp`.

## The control panel of a lot (lane 261226zf, 2026-12-26)
`cTSWinProcUCP` (0x74 bytes, class id `0x37d5d3d7`, vtables `0xde7a48`, +8 `0xde7ab4`, +0xc `0xde7ad4`) is the bar at the bottom of a
lot. Every slot and helper is done, `original_calls: []`; only the factory `0x672620` is hooked. The main toolbar holds the
state: a button changes the toolbar, and the panel reads it anew when the toolbar's note comes (`0x673e7e`).
- **Panels:** `0x6731a0` makes six (the live panels of a human and of a pet, buy, build, sell, options; ids, scripts and classes in
  `kPanels`), the Sim chooser and the menu of wall views; with Nightlife the meters of a date and an outing, with Open for Business
  the business window; then the neighbourhood's name and the value of a lot without Sims. `0x674483` shows the mode's panel.
- **Selling:** in buy and build mode the sell panel takes the place of the mode's panel while an object is held (`0x674a4f`).
- **Hidden** for a set of reasons (`0x672b91`, +0x6e): the message `0x6cc07514` gives and drops them, `0x6cb3eaef` toggles 0x10.
- **Mode buttons:** which were enabled is kept in the toolbar's state under `0x4ded4f84` when the panel goes (`0x673fde`) and comes
  back with the next. Buying in a dormitory is off while nobody is selected and `dormSpecificToolsDisabled` is set, but not with
  Bon Voyage (`0x671fbe`).
- **DEVIATION:** the constructor leaves +0x70 (whether the ceilings show) unset, ours clears it (init).
- **Messages:** `cTSWinProcMain::ShowLot` sends `0xcc`, Ctrl+Shift+L `0x8d8c02ee`, nothing `0x6cb3eaef`. Slot 37 of the object module
  says whether no person on the lot can be played.
- **UNKNOWN:** the toolbar's note `0x0d938d92` (by its effect: whether the lot can be changed).
- **Folded, never hooked:** `0x5bde30`, `0x16e970` (+8 slots 3 and 4), `0x6729e0`; their rows are with other classes.
- **Tests:** `tests/ui_winproc_ucp.cpp`, the lot in `ui_winproc_ucp_fx.h`.

## The simology, petology and pet career panels (lane 261226zd, 2026-12-26)
Three panels of the control panel with a class factory each, and the pages in the tabs of the first two. Every slot, constructor,
destructor and helper is done, `original_calls: []`; hooked are the three factories only.

| Class | Bytes | Class id | Vtables |
|---|---|---|---|
| `cTSWinProcPanelSimology` | 0x38 | `0x0da73b79` | `0xde75a4`, +8 `0xde760c`, +0x14 `0xde7650` |
| `cTSWinProcPanelPetology` | 0x2c | `0xd14a8232` | `0xde7684`, +8 `0xde76ec`, +0x14 `0xde7730` |
| `cTSWinProcPanelPetCareer` | 0xa4 | `0xf155d4c0` | `0xde5fb4`, +8 `0xde601c`, +0x14 `0xde6060`, +0x18 `0xde6070` |
| `cTSWinProcPanelMemories` | 0x18c | - | `0xdfd448`, +8 `0xdfd504`, +0xc `0xdfd518`, +0x160 `0xdfd52c`, +0x164 `0xdfd570` |
| `cTSWinProcMemoryThumbnail` | 0x20 | - | `0xdfd5a4`, +8 `0xdfd60c` |
| `cTSWinProcMemoryDescription` | 0xa8 | - | `0xdfd648`, +8 `0xdfd6c4`, +0x90 `0xdfd71c` |
| `cTSWinProcPanelChemistry` | 0x38 | - | `0xdfd750`, +8 `0xdfd7b8`, +0x14 `0xdfd7fc` |
| `cTSWinProcChemistryThumbnail` | 0x1c | - | `0xdfd80c` |
| `cTSWinProcPanelHobbyEnthusiasm` | 0x18c | - | `0xdfd8b4`, +8 `0xdfd970`, +0xc `0xdfd984`, +0x160 `0xdfd998`, +0x164 `0xdfd9dc` |
| `cTSWinProcEnthusiasmThumbnail` | 0x2c | - | `0xdfdb10`, +8 `0xdfdb78` |
| `cTSWinProcPanelTraits` | 0x224 | - | `0xdfdbc4`, +8 `0xdfdc2c`, +0x14 `0xdfdc70`, +0x18 `0xdfdc80` |
| `cTSWinProcPanelLearnedBehaviors` | 0x34 | - | `0xdfdcac`, +8 `0xdfdd14`, +0x14 `0xdfdd58` |

- **Tabs.** Simology has personality, interests, memories, chemistry and hobbies; Petology traits, interests, learned behaviours and
  memories. Slot 12 of the sub-panel face opens a tab by its page number, 1 for the first; the open one is remembered in the main
  toolbar's `cITSUCPState`. Slot 13 tells Simology who is selected (`0x670877`): toddlers, children and Bigfoot have no chemistry.
  The interests and the hobbies are told by their constructor whether they are for humans or for pets.
- **A pet's job** (`0x65b103`, by age category): grown pets, and elders without a pension (person data `0x7b`), have the job page;
  elders with one the pension page; puppies and kittens are told that they are too young. Without a job the panel says why, by age,
  or that the pet is a familiar.
- **The next promotion** (`0x65aeed`): the behaviours it takes come from the person's slot 163 (`CollectRequiredCommands`). The
  function answers a sentence, which the title's tooltip has, and the bare list, which the label `0xabcd0001` has.
- **Titles** of pets' jobs are formats of the species ("cat" or "dog", text table `0x97` in group `0x7f549c7f`).
- **Memories** come from the memory simulator (`TSGlobals()` slot 5); a click shows one in a callout, `cTSWinProcMemoryDescription`.
- **Chemistry** shows two turn-ons and a turn-off; **hobbies** a bar for each of ten, with the callout `cTSWinProcEnthusiasmPopup`.
- **What refreshes them:** messages of `cTSUIBridge`, for the pet's panels `0x3abe58e6` job, `0x114a895b` traits, `0xf1abf6c4`
  behaviours, and the game's message `0x82` when the pet is gone (`pet_panel::ForgetDeletedPerson`, inlined in the game).
- **DEVIATION(init):** the thumbnails' indexes (`0x7880df`, `0x7895b3`) and three of the description's measures (`0x788087`).
- **Left out:** `0x65b103` calls `IsFamiliar` and drops the answer, and takes a bool it never reads.
- **Folded, never hooked:** `0x661f8e`, `0x661fd3`, `0x661eff`, `0x66235f`, `0x661f12`, `0x6627f0`, `0x77f9e3`, `0x660a04`, `0x662417`,
  `0x661f79`, `0x662264`, `0x780674`, `0x5d723b`, `0x662308`, `0x75dcbd`, `0x77a218`. `0x6707f0` is in both tabbed panels.
- **Tests:** `tests/ui_winproc_live_panels_b*.cpp`; the pet career's are on the Sims' job panel's world
  (`tests/ui_winproc_panel_job_fx.h`).

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| memories, hobbies and chemistry lists | `std::vector` | when listed | when listed again, detached or destroyed | CRT `new` |
| sets of message ids | `std::set<uint32_t>` | constructor | destructor | CRT `new` |
