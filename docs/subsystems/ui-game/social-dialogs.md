# ui-game: vacation, phone book and family tree dialogs

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on one of these dialogs.

## Vacation dialogs (lane 261222zr, 2026-12-22)
`cTSWinProcGoOnVacationDialog` (0x154 bytes, vtables `0xdf1b10`, +8 `0xdf1bcc`, +0xc `0xdf1be0`),
`cTSWinProcVacationBenefitsDialog` (0xa4 bytes, `0xdf1f60`, +8 `0xdf200c`, +0xc `0xdf2044`, +0x10 `0xdf2058`), its popup
`cTSWinProcVacationBenefitsPopup` (0xd8 bytes, `0xdf206c`, +8 `0xdf20ec`) and its list row `VacationBenefitRow` (0x74
bytes): every slot, constructor, destructor and creator, `original_calls: []`. Sources in `src/ui/` under those names;
`VacationDialogParts.{h,cpp}` has what the game has inlined into both.
- **Booking:** the stack object's first id list has the Sims who could come; accepting leaves those chosen there, and the
  day, the days away and the price (`% 10000`, `/ 10000`) in the target's arguments 0 to 3. The price per traveler falls
  evenly from the highest (today) to the lowest (the last day of the list).
- **Phone-book entry flags** (`cITSUIPhoneBookEntryNeighbor`), by the icons shown for them: `8C` friend, `8D` enemy, `8E`
  love, `8F` crush.
- **Benefits:** the winner's inventory has a token (guid `0x334f2151`; properties: kind 9, level, number of travelers,
  their neighbour ids). Object `0x534cb40b` has the points (constants `0x1011`, index level + 1), the texts (tables `0x93`,
  `0x94`), the pictures and the scripts. `FindControllerObject` (`0x6f274e`) finds the object that runs them.
- **Helpers for other UI classes:** `src/ui/UINameText.h` (`0x743aef`, `0x7431f3`). The image copies `0x74206a` and
  `0x7422fc` are in `src/ui/cTSUIThumbnailService.h` (lane 261222zm).
- **Folded slots (overridden, never hooked: other classes' tables have them too):** `0x6f6b44`, `0x6de199`, `0x707839`,
  `0x7076a7`, `0x6dae25`, `0x6f6feb`, `0x707832`, `0x1cc670`, `0x707810`, `0x1f9910`, `0x70e9fe`, `0x70eb5f`, `0x70d571`,
  `0x255730`, `0x1d3db0`. The class-id getters `0x7076a1` and `0x70d32a` (6 bytes) are not hooked either.
- **STL, not reimplemented:** the `std::vector<int16_t, GZServiceAllocator>` family `0x47b780` (`_Emplace_reallocate`),
  `0x5799b0`, `0x5798a0` (`_Emplace_back`), `0x5a9480` (`_Tidy`), placement `operator new` `0x141357`, the
  `std::vector<VacationBenefitRow>` tidy `0x70e6f1`, and the sort instantiations with their comparators (`0x706bbe`,
  `0x706f35`).
- **ORIGINAL-BUG:** `0x70824d` never ends without a simulator; `0x70d733` gives the benefits through a null controller;
  `0x70e40a` reads row 0 of an empty list. Ours stops in each case.
- **Fixture:** `tests/ui_vacation_dialogs_fx.h` runs a scenario on the original's object, ours and the hooked image table
  in worlds of stateful fakes (`Obj` takes any slot and arity); a dialog test needs only its children and data.

## Phone book dialogs (lane 261222zze, 2026-12-22)
`cTSWinProcPhoneBookDialog` (0x124 bytes, vtables `0xe00bd0`, +8 `0xe00c6c`, +0xc `0xe00c80`) is the base of the dialogs
the telephone opens: `cTSWinProcPhoneBookNeighbors` (0x138, `0xdee458`; whom to call), `cTSWinProcPhoneBookParty` (0x14c,
`0xdee748`; whom to invite), `cTSWinProcPhoneBookServices` (0x13c, `0xdee328`; a service that is an object on the lot) and
its derived `cTSWinProcPhoneServices` (0x140, `0xdee870`; a service by its definition). Each has a face of its own at
+0x124 (the last another at +0x13c). The neighbours' dialog shows its Sims in a list or in
`cTSWinProcNeighborsPhoneBookGrid` (0x17c, `0xdee570`, on `cTSWinProcGrid`), whose cells are
`cTSWinProcNeighborsPhoneBookGridThumbnail` (0x24, `0xdee690`). Every slot, constructor, destructor, creator and helper is
done, `original_calls: []`; the sources are in `src/ui/` under those names (both service dialogs in `...Services`).
- **What goes in and out:** the stack object's first id list has the choices, and what was chosen replaces it on accept:
  neighbour ids (neighbours, party), object ids (services), or definition ids as two words each, the low one first (phone
  services). The party reads the most guests from the target's argument 5 (0: no limit).
- **Texts:** `Bind` (`0x7c1824`) takes four from string table `0x12d` by the parameters of the dialog primitive; an empty
  one means the dialog's own (table `0xab`, group `0x7fa7dc7c`).
- **Entries:** `GatherEntries` (`0x7c1173`) makes a `cTSUIPhoneBookEntryNeighbor` for each neighbour, with the lot of the
  family and what the UI bridge's slot 12 says the caller knows of the Sim (iid `0x37f2931f`). Pets have no sort value:
  `SetMode` (`0x6e068d`) greys that button when there are only pets.
- **Helpers for other UI classes:** `src/ui/ElideText.h` (`0x74190e`), `src/ui/NeighborLookup.h` (`0x549f80` by person data
  id, `0x549fb0` by neighbour id), `src/ui/SimPortrait.h` (no RVA: the game has it inlined).
- **Folded slots (overridden, never hooked: other classes' tables have them too):** `0x5d6cc9` (slot 13 of the base),
  `0x6f6b44` (slot 3), `0x6f6feb`, `0x707839`, `0x6dae25`, `0x7076a7`, `0x70f928`, `0x1f9910`, `0x418aa0`, `0x418b60` and
  `0x144910` of the dialogs; `0x6df598` (slot 3 of the four own faces); `0x6e10d0`, `0x6e158e`, `0x6e0088` and `0x6e067c` of
  the grid. `0x6df90a`, slot 25 of the service dialogs, is a five-byte jump to `0x70f928`: too short for a hook, in effect
  through our vtables.
- **STL, not reimplemented:** `0x47b780`, `0x5799b0`, `0x5798a0`, `0x5a9480` (the `std::vector<int16_t, GZServiceAllocator>`
  family of the vacation dialogs), `0x6df2de`, placement `operator new` `0x141357` and the sorts `0x706bbe`, `0x706bde`,
  `0x706b9e`.
- **ORIGINAL-BUG:** `0x74190e` asks a control manager it has just found missing for the font. **Unchecked, ours checks:**
  `0x6df6a7` sorts the service list before it asks whether there is one.
- **Fixture:** `tests/ui_phonebook_dialogs_fx.h` adds to the vacation dialogs' world list boxes that keep their cells, sort
  with the comparators they are given and tell the dialog of a selection.

## `cTSWinProcFamilyTree` and its relationship dialog (lane 261223e, 2026-12-23)
Every own slot, constructor, destructor, creator and direct helper of both classes that is not library code,
`original_calls: []`. Tests `tests/ui_winproc_family_tree*.cpp`, hooks and status under `cTSWinProcFamilyTree`.
- **`cTSWinProcFamilyTree`** (`src/ui/cTSWinProcFamilyTree.h`, 0xa4 bytes, vtables `0xddaad8`, +8 `0xddab48`): shows a family
  as portraits joined by lines. Dragging one portrait onto another asks what the first Sim is to the second. It works on
  copies of the ties and hands them to the neighbourhood on accept. Files: `cTSWinProcFamilyTree.cpp` (life, messages,
  buttons, drag and drop), `...Ties.cpp` (questions about ties, the edits), `...Layout.cpp` (portraits and their places),
  `...Connectors.cpp` (lines), `...Adapters.cpp` (the hooks' entry points), `FamilyTreeParts.{h,cpp}` (free functions).
- **`cTSWinProcFamilyTreeRelDialog`** (`src/ui/cTSWinProcFamilyTreeRelDialog.{h,cpp}`, 0xd8 bytes, vtable `0xddab78`): the
  modal dialog with a button for each relationship that suits the two ages and species; its result is the relationship
  (`family_tree::Relation`), 0 when cancelled.
- **Layout** (`Rebuild`, `0x5d2023`): Sims without parents first, with spouse and children in rows by generation, family
  after family to the right; then each Sim, and each family, moves left over free space until nobody can. Lines follow in
  the order siblings, couples, parents. A line's height is kept in `mBands`, and later lines keep clear of it.
- **The caller's part:** whoever a shown Sim is tied to is shown and has the Sim in their ties, and nobody is their own
  ancestor, also not through a child's spouse. The original follows ties without asking.
- **ORIGINAL-BUG** (kept): a spouse with only a father counts as one without parents, as the mother is asked for twice
  (`0x5ce01b`, `0x5ce219`).
- **DEVIATION** (ours goes on where the original does not):
  - `0x5cef77`: a line over two siblings that crosses an earlier one is moved for ever. Ours lets them cross.
  - `0x5ce7c9`: a Sim placed as a spouse, with a child by someone else and family of their own (or a spouse with parents)
    in the tree, makes the original read the child's null window. Ours skips the child until it has a place.
  - `0x5ceccb`: without a corner's picture the original answers what is on its stack; ours an empty area.
  - `0x5ce136`: the original writes the out-parameter when it answers false too; its one caller does not read it.
- **Same in both:** `0x5cf2b0` with two areas beside each other calls itself without end; no caller has such areas.
- **Not hooked:** `0x5d134f` and `0x5d1f8f` (compiler thunks to `QueryInterface` and `Select`), `0x5d0f6e` (4 bytes,
  `IsEditing`), and bodies folded with other classes, which ours has through its own tables and handlers: `0x5d100e`
  (`OnCancel`, shared with `cTSWinProcPOVFamilyTree`; it has a status row), `0x5bde30` (`AsWinProc`), `0x147110`, `0x1474b0`.
- **Not hooked, library code:** the bodies of `std::unordered_map`, `std::list` and `std::vector` from `0x5cd43b` to
  `0x5cdb8a`, `0x5cdd13`, `0x5cdd6a` and `0x5d263c` to `0x5d2a5a` (Sims `0x5cd915`, button handlers `0x5cd9da`, the id
  vector's growth `0x5cd813`); shared ones `0x5a9480`, `0x5c9402`, `0x1418ec`, `0x141bf3`, `0x377030`; the drag filter's
  compiler-made constructor `0x74523c`.
- **Containers:**

  | Member | Type | Allocator | Filled | Emptied |
  | --- | --- | --- | --- | --- |
  | `mButtonHandlers` +0x48 | `std::unordered_map` button id to member function | CRT | `RegisterButton` | detach, destructor |
  | `mPeople` +0x70 | `std::unordered_map` Sim to `Person` (0x5c bytes) | CRT | `Init`, `EditRelationship` | `Clear`, detach, destructor |
  | `mBands` +0x90 | `std::list<cGZRect>` | CRT | the lines | `Rebuild`, detach, destructor |
  | lists of ties (locals) | `SimIdVector` | `GZServiceAllocator` | `cITSFamilyRelationship` | end of scope |
- **Fixture:** `tests/ui_winproc_family_tree_fx.h`, on top of `ui_vacation_dialogs_fx.h`: windows that keep place, children
  and properties, Sims with real `cTSFamilyRelationship` ties, and a relationship window the test answers.
- **Split:** `cTSWinProcMultiObjectSelectDialog` was not taken here; it is for a later lane.

## The family tree as one Sim sees it: `cTSWinProcPOVFamilyTree` (lane 261225p, 2026-12-25)
`cTSWinProcPOVFamilyTree` (0xdc bytes, vtables `0xddac20`, +8 `0xddac8c`; COM class `0xecd9b4e6`, factory `0x5d4ab3`) shows the
family of one Sim: two generations up and two down, siblings to the left, the spouse to the right. A click on a relative makes
the tree theirs. Every own slot, constructor, destructor, factory and helper that is not library code, `original_calls: []`.
- **Files** (`src/ui/cTSWinProcPOVFamilyTree*`): `.size.cpp` (life, messages, who is in the tree, portraits), `Layout.size.cpp`
  (places), `Connectors.size.cpp` (lines), `Adapters.size.cpp` (the hooks' entry points). Shared with `cTSWinProcFamilyTree`:
  `FamilyTreeParts.h` only. That dialog edits ties and packs whole families; this one only shows, around one Sim.
- **Ids:** the tree knows Sims by person data id; the ties hold neighbour ids and are turned into those on reading.
- **Drawing** (`Build`, `0x5d5e8a`): portraits and lines are laid out around (0, 0) in a canvas window of their own, which then
  grows to hold its children, moves them inside itself and is centred or given scroll bars. A scroll bar tells its value in the
  message's third parameter, its id in the second (`0x5d4949`).
- **Who is in the tree** is found while laying out: `FindPerson` (`0x5d4f80`) puts in whoever is asked for. A mark on a portrait
  says that the Sim has relatives who are not shown.
- **Half siblings** get a line's end instead of a joint: the children each parent has without the other are placed separately
  (`CollectChildren`, `0x5d4cac`, with `notShared`).
- **ORIGINAL-BUG** (kept): `0x5d69bf` reads the numbers of generations from the window's properties, and `0x5d5059` always
  shows two each way.
- **DEVIATION** (ours goes on where the original does not):
  - `0x5d4e0c`: children shared with a Sim without ties crash the original; ours finds none.
  - `0x5d4490`: without a line the original answers the area that is on its stack; ours an empty one.
  - `0x5d5412`: without the pictures for a half sibling's line the original crashes; ours leaves the line out.
- **Same in both:** joining nobody crashes (`0x5d3e34`); no caller does.
- **Not hooked:** folded slots 13 `0x5d6cc9` (`OnCommand`; its row is `cTSWinProcPhoneBookDialog`'s) and `0x5bde30`
  (`AsWinProc`); `0x5d100e` (`OnCancel`, `cTSWinProcFamilyTree`'s row); the thunk `0x5d5e82`; `0x5d4af3`, a getter of the class
  id that nothing refers to.
- **Not hooked, library code:** `0x5a9480` (`std::vector<int16_t>` tidy), `0x47b780` and `0x5798a0` (vector growth), `0x5799b0`
  (`push_back`), `0x5cd9da` (`std::unordered_map::try_emplace`), `0x141357` (placement `new`), and the containers' own
  `0x5d334f`, `0x5d33ae`, `0x5d3401`, `0x5d34df`, `0x5d362b`.
- **Containers:**

  | Member | Type | Allocator | Filled | Emptied |
  | --- | --- | --- | --- | --- |
  | `mButtonHandlers` +0x44 | `std::unordered_map` button id to member function | CRT | `RegisterButton` | detach, destructor |
  | `mSiblings` +0x68, `mSpouses` +0x74 | `std::vector` of person data ids | CRT | `CollectPeople` | `CollectPeople`, destructor |
  | `mPeople` +0x84 | `std::unordered_map` id to `Person` (0x20 bytes) | CRT | `AddPerson` | `CollectPeople`, detach, destructor |
- **Tests:** `tests/ui_winproc_pov_family_tree.cpp`, `..._layout.cpp`. The fixture `..._fx.h` draws small neighbourhoods with
  real ties, shows one Sim after another in both trees and compares windows, pictures and references.

## The dating score meter and the enthusiasm callout (lane 261224zn, 2026-12-24)
Real classes with every slot, the constructor, destructors and helpers ours, `original_calls: []`.

**`cTSWinProcDatingScoreMeter`** (0xf0, vtables `0xde47a4`, +8 `0xde4810`, +0xc `0xde4840`; COM class `0xaf85e209`, factory `0x62b2a4`):
the meter of the selected Sim's date (script `0xcafe0065`) or group outing (`0xcafe0070`) in the lot view.
- **What it reads:** the selected Sim's person data `0xbd` (minutes left), `0xbe` (score) and `0xc2` (the partner's neighbour
  id, 0 on an outing), whenever the bridge says that the Sim or its data changed. The constants come from the tuning object of
  the kind (`0x4f7ab31a`, `0x8f277757`): `0x100d` where the seven levels end, `0x1001` the minutes below which the time blinks.
- **Shown** only when somebody asked for it (slot 10), it is allowed (slot 9) and a mode has been entered (messages `0x8b`, `0x8c`).
- **A new level** plays the rise or the fall and a sound, and the top level's picture loops as long as it is held.
- **The partner's wants** open by a click on the aspiration mark (the secondary aspiration's for a Sim that has two); with Ctrl
  and the testing cheats the click rolls the wants anew. The picture behind them has two sizes: up to four wants, and more.
- **DEVIATION(leak-fix):** `0x62aef8` frees the score curve without its destructor. **DEVIATION(init):** `+0x10`, `+0x14`, `+0xc4`.

**`cTSWinProcEnthusiasmPopup`** (0xe0, vtables `0xdfda04`, +8 `0xdfda80`, +0x90 `0xdfdad8`; on `cTSWinProcPopup`, no COM class):
the callout beside a hobby. Its face takes the person data index of the hobby (`0xcc` is the first).
- **Texts** (group `0x7f96c284`): table `0xf3` has per hobby `name|description|[meeting place|]image|unused image`, `0xf5` + hobby
  the ten rewards and `0x100` + hobby the five descriptions, each `text|lowest level`. A reward not yet reached is grey.
- **The meeting place** is named once the hobby is among the properties of the Sim's inventory token `0x53f9df4e`
  (`FindHobbyToken` `0x54a7c0`, `TokenHasProperty` `0x54b450`).
- **DEVIATION(init):** `+0x94` to `+0xb0`. The gaps measured there on attaching are read by nothing.

**Folded or library, never hooked:** meter slots 8 `0x1477b0` and 13 `0x62d007`, and `0x5bde30`, `0x149cf0`, `0x62bb67`, `0x62b2ea`;
popup `0x1489e0`, `0x5d723b`; `0xb6def0` (`std::set` insertion), `0x1acd24` (`std::count`).
**Tests:** `tests/ui_winproc_dating_score_meter.cpp`, `tests/ui_winproc_enthusiasm_popup.cpp`.
