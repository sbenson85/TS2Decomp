# ui-game: Create-a-Sim's editor and UI component

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on `cTSUISimEditor*`, `cTSUIWinHandler` or `nTSUICAS::cTSUICASComponent`.

## `cTSUIWinHandler` and `nTSUICAS::cTSUICASComponent` (lane 261222zzc, 2026-12-22)
The two bases of the sim editors' panels; every open slot, constructor, destructor and direct callee that is not library code,
`original_calls: []`. Tests `tests/ui_ts_uicas_component*.cpp`, hooks and status under `cTSUICASComponent`.
- **`cTSUIWinHandler`** (`src/ui/cTSUIWinHandler.{h,cpp}`, 0x168 bytes, vtables `0xdf77d0`, +0xf8 `0xdf7a88`): a `cGZWin` that
  runs a member function for each button and slider, by the control's id, and keeps its script's settings in a
  `cTSUIPropertyTable`. A subclass fills `mButtonHandlers` / `mSliderHandlers` with `static_cast<cTSUIButtonHandler>(&Sub::Fn)`.
  `cTSUITabGroup` (0x78 bytes) is a row of tab buttons with ids `base | i`, enter/leave handlers, and windows to show and hide.
- **`cTSUICASComponent`** (`src/ui/cTSUICASComponent.{h,cpp}`, 0x290 bytes, vtables `0xdf7b30`, +0xf8 `0xdf7e10`, +0x168
  `0xdf7e28`, +0x16c `0xdf7e84`): a panel with panels inside (counted), a page of named items, thumbnails whose pictures are
  drawn a few per `Update`, and optionally a collections catalog with its two tabs. A subclass says what is selected
  (`GetSelectedKey`, +0x168 slot 13) and makes its items in `RefreshItems` (slot 175).
- **Interfaces:** `cITSUISimEditor` (`src/ui/cITSUISimEditor.h`) and `cITSUIThumbnailFactoryCASContext`
  (`src/ui/cITSUIThumbnailFactoryCASContext.h`).
- **For a subclass's `Init`:** `SetUpGrid` (`0x758817`: no backgrounds, and the panel hears the grid's messages) and
  `SetUpCatalog` (`0x75855e`: the collections catalog with its tabs and two buttons, false without its window).
- **For testers:** with testing cheats and hidden content on, a tooltip or a shift click describes the outfit
  (`DescribeOutfitParts`, `0x74cb2f`, with nine helpers only it reaches). The `detailed` flag of `0x74f190` / `0x74f44c` is
  only ever passed 0, so `0x74f3d3` and `0x74ee06` behind it are dead and not written.
- **`0x54d600`** is not a general custom-content test: it is true for the key of an outfit saved with the lot being played.
  `src/cas/cTSCASSystem.cpp` now calls `nTSUICAS::IsLotOutfitKey`.
- **Not hooked, compiler thunks** (status rows, tested through the tables): `0x755d74`, `0x7590cd`, `0x7590b7`, `0x7590c2`
  (`QueryInterface`), `0x756a64` (`AddRef`), `0x7590d8` (`Release`).
- **Not hooked, folded with other classes** (overridden in ours, so our tables have them): `AddRef` / `Release` `0x15e520`,
  `0x932619`, thunks `0x5c51e5`, `0x5c6ab7`, `0x5c51c2`, `0x5c6a9c`, `0x5de7a1`, `0x5e5634`; `GetWindow` `0x5b8509`,
  `0x756a83`, `0x5ec828`; slot 175 `0x756fca`; +0x168 slots 9 `0x758889`, 13 and 14 `0x18a7a0`, 18 `0x707832`, 19 `0x1cdbb8`.
- **Not hooked, library code:** `std::list`, `std::map` and `std::unordered_map` bodies `0x2184e3`, `0x21455d`, `0x218c52`,
  `0x5dd5a8`, `0x7454fc`, `0x756284`, `0x756363`, `0x7596b6`, `0x75668f`, `0x5f24d5`, `0x74541b`, `0x7458a9`, `0x7455da`,
  `0x745809`, `0x74586e`, `0x745960`, `0x1d082d`, `0x755e39`, `0x755f38`, `0x755f8f`, `0x7561f8`, `0x756401`, `0x756861`,
  `0x7560de`, `0x75979e`, `0x75970c`, `0x759732`, `0x759764`, `0x756399`, `0x21876e`, `0x5eaf47`.
- **Constructors and destructors of the subclasses** (not this lane's): `0x5ebdb0`, `0x5ef2a2`, `0x5f22b2`, `0x5f42ef`,
  `0x5ebea5`, `0x5ef32e`, `0x5f23d5`, `0x5f448e`.
- **ORIGINAL-BUG:** the picture map's hash (`0x75688d`) is only 0 or 1, so every lookup is a search of one list.
- **Mods:** TS2-Extender's UnknownUITabChange patches `0x745ada`, inside `cTSUITabGroup::Select` (`0x745a28`); with our hook
  that patch has no effect.
- **Containers** (all with the CRT's `new`; the destructor frees what is left):

  | Member | Type | Filled | Emptied |
  | --- | --- | --- | --- |
  | `mItemNames` +0x170, `mPageNames` +0x178 | `std::list<cRZString>` | subclass; `UpdatePager` | `Shutdown` |
  | `mPendingThumbnails` +0x188 | `std::list` of five counted pointers | `AddThumbnail` | `Update`, `UpdatePager`, `Close`, `Shutdown` |
  | `mImages` +0x190 | `std::unordered_map` key to counted picture | `Update` | control click, `Shutdown`, the baby maker's `Close` |
  | `mPanels` +0x1d8 | `std::list` of counted panels | subclass | `Shutdown` |
  | `mContexts` +0x1e0 | `std::unordered_map` button id to counted context | `SetContext` | `Close`, `Shutdown` |
  | `mTexts` +0x200 | `std::map` id to text | `SetText` | destructor |
  | `mThumbnailWindows` +0x208 | `std::map` script id to list of windows | `TakeThumbnailWindows` | `Teardown` |
- **Fixture:** `tests/ui_ts_uicas_component_fx.h` and `_panel_fx.h` run a scenario on the original's object, ours and the
  hooked image tables; a subclass adds its `PanelClass` facts there and reuses the fakes.

## Create-a-Sim editor: `cTSUISimEditorBase` & `cTSUISimEditorLite` (lane 261223p, 2026-12-23)

The model behind every screen that changes how a Sim looks: dialogs such as the mirror's (`cTSWinProcVanityDialog`) hold a
`cTSUISimEditorLite`, Create-a-Sim itself the full `cTSUISimEditor` (next section). Each is a `cITSUISimEditor` (iid `0x4bb92320`, 95 slots, `src/ui/cITSUISimEditor.h`). 125 functions hooked.

- **`SimEditorData`** (`0x2d8` B, `src/ui/SimEditorData.h`) is the Sim being edited: neighbour, person on the lot, its model in the
  scene, genes, outfit, age and gender codes, the names typed for it (`+0x250`, `+0x270`), and hair and overlays by gender
  and clothing category. `SetNeighbor` (`0x754ba9`) fills it, `StoreOutfit` (`0x754196`) has the CAS system store the look,
  then loads the stored outfit and dresses the Sim in it.
- **`cTSUISimEditorBase`** (table `0xdf7634`, abstract) changes that Sim and notes what changed (`SimEditorChange` bits);
  `Refresh` (`0x755627`) then puts it on the body part system. Which Sim is shown and which is edited is the derived class's.
- **`cTSUISimEditorLite`** (`0x320` B; tables `0xddc0ac`, `0xddc0c8` at +8; class `0xaceca13c`) edits the one Sim it holds and tells a window
  about it (commands `0x4ea5bac5` refreshed, `0xaea5b721` component changed). `cTSWinProcSimEditorDialog` derives
  from it (`appearance-dialogs.md`).
- **Codes:** the editor numbers ages, genders and species itself (`kEditor*`); `SimEditorCodes.h` converts from and to a
  neighbour's attributes. `0x74f713` and `0x74f744` (codes to CAS bits) are 5-byte jumps to functions of ours.
- **The person model** (`cISimEditorPersonModel`, iid `0x1a34f3f4`) has several virtual bases: it is counted through the first
  and is a scene node through the second, as the views of it in `sg/cObjectMessages.cpp` have it.
- **A pet's star sign and traits** (person data `0x46`, `0xc7`) follow each other; the sign nearest to a set of traits is
  `StarSignOfPetTraits` (`0xc0c30c`).
- **Original bug kept:** `RemoveSim` (`0x5eb346`) compares a person data id with a neighbour id, so the editor keeps the Sim it has
  just removed. `LoadOverlayKeys` (`0x754f26`) has no effect: it makes and drops an empty map for each category with accessories.

**Shared fixture:** `tests/ui_sim_editor_fixture.h` (CAS and body part systems, neighbours, outfits that keep what is set on them,
the person model); use it for `cTSUISimEditor` and `cTSWinProcSimEditorDialog`.

**Folded bodies, never hooked, ours only in our tables:** base slots 4 and 30 (`0x140fe0`), 7 and 13 (`0x300a0`), 8
(`0x1b9a50`), 9 (`0x149cf0`), 14 (`0x1477b0`), 15 (`0x148260`), 16 (`0x1474a0`), 17 (`0x147480`), 28 (`0x145770`); Lite slots 79 and 80 (`0x1c6e40`).

**Library code, never hooked:** vector compares and copies `0x752b92`, `0x752ad9`, `0x752ba4`, `0x752b53`, `0x752bb6`, `0x752cd8`,
`0x752d0b`, `0x752c42`; maps `0x5dcdc4`, `0x5dcf4d`, `0x5dd420`; vector destructors `0x26b820`, `0x197100`; `0x1b2ccf` (a fill).

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| data +0x20c to +0x23c, hair and overlays | `std::map` by category | constructor (heads), setters | destructor (`Clear` zeroes the keys) | CRT `new` |
| `SaveSim`'s three name lists | `std::vector<cRZString>` | the body part system | `SaveSim` | allocator service |

## Create-a-Sim: `cTSUISimEditor` (lanes 261223zz and 261226zb, 2026-12-26)

The window that makes a family (`0x7b0` B; `src/ui/cTSUISimEditor.h` has the whole layout). It is
a `cTSUIWinHandler` (+0, its handler face at +0xf8), a `cTSUISimEditorBase` (+0x168), and a UI service, message filter and
message target (+0x198, +0x19c, +0x1a0). A real class, all ours: the factory (`0x5e0021`) is the only way to one, so its hook
puts every function in effect. Still hooked besides are what other classes use: `cTSUITabGroup::SetHandlers`, `WindowCollector`
and seven functions of `SimEditorData`.

| Source | What it has |
|---|---|
| `src/ui/cTSUISimEditorSetUp.size.cpp` | constructor to destructor, the script, which button and tab does what |
| `src/ui/cTSUISimEditorHandlers.size.cpp` | what the buttons and tabs do, `ValidateSim`, `SavedLook::Restore` |
| `src/ui/cTSUISimEditorMessages.size.cpp` | the window's messages, mouse and keys, the ticks, how a saved family is left |
| `src/ui/cTSUISimEditorLook.size.cpp` | the edited Sim's tones, hair and clothes, and how they get onto its model |
| `src/ui/cTSUISimEditorContent.size.cpp` | `OnContentDeleted`: a player's content is deleted while Sims wear it |
| `src/ui/cTSUISimEditorHelpers.size.cpp` | undo steps, the edited Sim, the family, the lot's events |
| `src/ui/cTSUISimEditorWindow.size.cpp` | the two views, panels and tabs, the family's buttons, `CheckFamily` |
| `src/ui/cTSUISimEditorParts.h` | ids and small helpers these files share |
| `src/cas/PetLooks.size.cpp` | a dog's look for the other size of dog; a breed at random |
| `src/ui/SimEditorPanels.h` | the slots it calls of the windows' procedures that are not ours yet |
| `src/ui/WindowCollector.h` | the fields the Tab key goes through (shared with the product customization dialog) |

- **Two views.** `ShowFamilyView` (`0x5dfdc3`) shows the family with the row of its Sims; `EnterSimView` (`0x5dfdaa`) one Sim, with
  the panels of a human (six tabs) or a pet (seven, of which tab 2 has no panel). `mPanels` is by tab id (`0x8c6b0000` + n).
- **Modes.** `kYoungAdultMode` (the University's) makes young adults with a last name of their own; otherwise the family's name
  is everyone's. The texts, the main tab, the funds and the lot's object differ with it.
- **Undo steps** are whole `SimEditorData` copies with outfits and genes of their own, newest first, by CAS id; the front one is
  the Sim as it is. There are at most 101. What the body part system holds is kept there as a snapshot under the
  step's number (`NextEditNumber`: `0x10000` and 16 bits), which the step keeps in its person data id.
- **The lot acts it out.** `QueueEvent` (slot 14) puts an `Event` in a queue; `RunNextEvent` (`0x5e3e1e`) takes one and has the
  object `CASRunObjGUID` (or `YACASRunObjGUID`) run the tree `CASTreeId_Main` with the constant `CASParamConstant_<event>`. All are
  properties of the window's script.
- **Leaving** (`LeaveFamily`, `0x5e4ef6`) saves the family or drops it with its Sims, then sets the simulation's global 9 and
  sends the message `0xcbea26d7`.
- **`SimEditorData`** has a copy constructor (`0x5ddad8`) and a move assignment (`0x5de4db`) that moves the maps but copies texts and
  references. `CopyStateFrom` (`0x7534a5`) is the copy with outfits and genes of its own.

- **The window** is the script `0xcb980e50`; each panel has a script of its own, which `AddComponent` (`0x5e2bb5`) loads and hands to
  the panel's component. When the display mode changes the script is loaded again (`SetUp`), and the family stays.
- **Saving a family** takes several ticks (`SaveState`): its thumbnail is made anew, the windows go away and the camera flashes, the
  screen is dark for a moment, then the editor leaves.
- **A dog's size:** small and large dogs have versions of their own of 34 modifiers, 31 collars and 8 pieces of fur
  (`0xe8622c`, `0xe863c4`, `0xe8653c`: large, small, what it is). `SavedLook::Restore` (`0x5de7cd`) changes them when the pet becomes the
  other kind of dog. One modifier row holds a collar (original bug, kept).
- **Slot 8** (`0x5dfbe0`) is called when the panel that makes a child is done with: accepted or cancelled.
- **`ValidateSim`** (`0x5e9ef7`) tells the personality panel which field is missing with the message `0x0fd68111`
  (`cTSUICASComponentPersonality.h`, `kShowPage`).

**Tests:** `tests/ui_sim_editor_{helpers,window,sims,look,content}.cpp` on `tests/ui_sim_editor_full_fixture.h`: a test's own editor
class on both sides, script windows made when they are asked for and named by the ids that lead to them.
`tests/ui_sim_editor_{handlers,messages,setup}.cpp` add the user interface around it (`tests/ui_sim_editor_ui_fixture.h`), and
`tests/ui_sim_editor_class.cpp` runs the class as the factory makes it. `tests/cas_pet_looks.cpp`: the pets' looks.

**Folded bodies, never hooked, ours only in our tables:** editor slots 6, 20, 21 and 77 (`0x300a0`), 88 (`0x140fe0`); the family tab's
handler (`0x300a0`).

**Compiler-made or library code, never hooked:** history move assignment `0x5de679`; `CoatShapeMod` assignment `0x5dce58`; counted
reference copy `0x5dd982`; map nodes and moves `0x5dcc46`, `0x5de40b`, `0x5de3df`; containers `0x5dce08`, `0x5dd27a`, `0x5dd4a2`, `0x5dd5a8`,
`0x5dd67a`, `0x5dd9e8`, `0x5ea784`, `0x5ea79b`, `0x5ea84a`, `0x5ea916`, `0x5ea932`, `0x5ea94e`, `0x2184e3`, `0x4a13c0`, `0x22589e`, `0x1d082d`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| +0x2a4 panels, +0x2c4 Sims, +0x2e4 histories | `std::unordered_map` | `SetUpSimPanels`; `CreateSim`; `PushUndoStep` | `SetUpSimPanels`; `RemoveSim`; `ForgetHistory` (lists only) | CRT `new` |
| +0x338 events | `std::list` | `QueueEvent` | `RunNextEvent` | CRT `new` |
| saved look +0x1ac: layers and three name lists | `std::vector` | `Capture` | destructor | allocator service |


## Create-a-Sim's row of Sims and the required text field (lane 261224j, 2026-12-24)

Three window procedures `cTSUISimEditor` finds in its script's windows; all real classes, all ours (tables, constructors,
factories, no original calls).

| Class | What it is |
|---|---|
| `cTSWinProcCASSimChooser` (`0x30` B, class `0x6d00efcd`) | the column of the family's Sims, between a top and a bottom piece |
| `cTSWinProcCASSimChooserHead` (`0x34` B, class `0x6d00efdf`) | one Sim: a picture on a button, and a menu |
| `cTSWinProcRequiredText` (`0x78` B, class `0xecc9de13`) | a text field that has to be filled in: a hint and a blinking mark |

- **The column** (`Update`, `0x606e44`) asks the UI bridge for the family and shows it in the opposite order, with a plus at the top
  while there are fewer than 8. A head comes from the class factory, its window from the script `0xcb980e56`. The windows are only
  placed again when the number of heads has changed. `SetAnchor` names the window whose top the column stands on (`Layout`).
- **Commands go up:** a head sends its command to its window's parent, whose procedure (the column) hands the same one to its own
  parent, the editor: `kCommandEditSim`, `kCommandDeleteSim`, `kCommandNewSim`, `kCommandNewDog`, `kCommandNewCat`, `kCommandMakeBaby`
  (`cTSWinProcCASSimChooserHead.h`), with the Sim's GUID.
- **One menu at a time:** a head that opens its menu sends the message `0x93`; the others turn off when they hear it. At
  university (`GetKind()` 2) the plus has no menu and is a new young adult.
- **What the plus offers:** 8 humans, 6 pets, and a baby when the family has a grown man and a grown woman (no young adults).
- **The required field** shows the caption its script gives (a text's key in the window property `0x0b31771a`) as a hint until a
  click or a key; the script's limits on the text don't hold for the hint. The mark blinks (`kBlinkOnTime`, `kBlinkOffTime`)
  while the hint shows, or while the field is empty and without the focus. `HasText` is false for the hint. Its target hears
  `kCommandTextChanged` and `kCommandFocusLost`.

**Tests:** `tests/ui_cas_sim_chooser.cpp`, `tests/ui_cas_sim_chooser_head.cpp`, `tests/ui_required_text.cpp` on
`tests/ui_required_controls_fx.h`.

**Folded bodies, never hooked, ours only in our tables:** head slot 13 (`0x5d6cc9`) and face slots 4 (`0x147d00`) and 5 (`0x15e550`);
column face slots 3 and 10 (`0x147480`), 8 (`0x607543`), 9 (`0x18a7a0`), 11 (`0x149d00`); field face slots 9 (`0x435260`) and 11
(`0x5bde30`).

**Library code, never hooked:** the list of heads: `0x607a50`, `0x607a69`, `0x607aa3`, `0x6067aa`, `0x234122`, `0x606828`, `0x60697d`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| column +0xc | `std::list` of pairs of references | constructor (head node), `Update` | `OnGenMessage6`, destructor | CRT `new` |
| head +0x10 | `std::set` of message ids | constructor | destructor | CRT `new` |
| field +0x4c | `std::unordered_map` (the script's properties) | constructor, `OnGenMessage5` | `OnGenMessage6`, destructor | CRT `new` |

## Create-a-Sim's bins of ready-made Sims (lane 261225zh, 2026-12-25)
`src/ui/cTSUICASComponentBin.{h,cpp}`, `cTSUICASComponentSimBin.{h,cpp}`, `src/hook/tables/cTSUICASComponentBin.cpp`,
`tests/ui_ts_uicas_bin.cpp`; every function `original_calls: []`.

| Class | What it is |
| --- | --- |
| `cTSUICASComponentBin` (0x2c8 bytes; vtables `0xddea70`, +0xf8 `0xdded60`, +0x168 `0xdded78`, +0x16c `0xddedd4`, +0x290 `0xddede8`) | a grid of ready-made Sims, whole or only their heads |
| `cTSUICASComponentSimBin` (0x3b8 bytes; vtables `0xddd34c`, `0xddd63c`, `0xddd654`, `0xddd6b0`, `0xddd6c4`) | the same with tabs for the gender and five ages, which change the edited Sim |

- **The factories** `0x5fc8ce` and `0x5f1d5b` return the +0x168 face. The Sim bin is hooked there and at `QueryInterface`
  only. The bin's constructor (`0x5fc01a`), destructor (`0x5fc0c6`) and own slots are hooked too, from the time when
  `cTSUICASComponentPetBin` (below) was still the game's; lane 261225zv has replaced it.
- **What is listed** (`Open` `0x5fc1af`): the CAS system filters the fragments by age, gender and species, and for heads by
  skin tone, from `mBin` or from the collection chosen in the catalog. An item's id is `0x20000000` and its place; a head
  that cannot be made keeps its place in the names and has no item. The panel calls `Open` again to show a page.
- **Picking one** (`SelectOutfit` `0x5fccde`) puts it on the edited Sim at once; Accept records the undo step, Cancel takes
  a whole Sim back with `Undo`.
- **Heads:** `CopyHeadOfOutfit` (`0x74c6ed`) copies the outfit without clothes and accessories and wears it as everyday clothes.
- **Pictures:** `CreateOutfitThumbnailContext` (`0x74ddd5`) fills in the description (`thumbnails-and-album.md`). An outfit
  kept with the lot has its picture under its own key; any other under a hash of its key and whether it has clothes.
- **For testers:** with hidden content on, a tooltip tells the fragment's and the bin's keys (`DescribeFragment` `0xb60ed0`,
  `BinTypeName` `0xb60c40`, `AppendKey` `0x9ccc5b`).
- **Tab groups hold references** on the panel's window and their buttons until `cTSUITabGroup::Shutdown` (`0x745f39`) or their
  destructor: the panel's own `Shutdown` lets go of neither.
- **Not hooked, folded:** slot 175 (`0x5ec867`, opens the panel again) with the other panels of `nTSUICAS`; `ChooseBin`
  (`0x147480`), `GetComponent` (`0x5f2c13`), `SetBin` (`0x210999`); `AddRef` thunks `0x5ec802`, `0x5c51b2`, `0x5f1d11`.
- **Library code, no rows:** `0x22589e` and `0x26b820` (`_Tidy` of the vector of found items), `0x5dd5a8`, `0x5ebc0a`,
  `0x5f3f93`, `0x141c15`, `0x5ed303` (`std::unordered_map`), `0x1c45b8`, `0x4b72c0` (`std::list`).
- **Slot 8 of the editor** (`OnCoveringPanelClosed`) hears that a panel over the human panels closed, with 1 from Accept and 0 from
  Cancel; the editors of the game do nothing in it.

| Member | Type | Filled | Emptied | Allocator |
| --- | --- | --- | --- | --- |
| bin +0x298 `mItems` | `std::unordered_map` id to `CASItem` | `Open` | `Open`, `Shutdown`, destructor | CRT `new` |
| Sim bin +0x2c8, +0x340 | `cTSUITabGroup`: `std::map`s of tabs and handlers | `Init` | destructor | CRT `new` |

## Create-a-Sim's panels of faces, sliders and overlays (lane 261225zu, 2026-12-25)
`src/ui/cTSUICASComponentArchetypes.{h,cpp}`, `cTSUICASComponentModifiers.{h,cpp}`, `cTSUICASComponentOverlays.{h,cpp}`, what they
share in `src/ui/CASPanelParts.{h,cpp}`; `src/hook/tables/cTSUICASComponentPanelsA.cpp`, `tests/ui_ts_uicas_panels_a_*.cpp`; every
function `original_calls: []`.

| Class | What it is |
| --- | --- |
| `cTSUICASComponentArchetypes` (0x370 bytes; vtables `0xdddb84`, +0xf8 `0xddde64`, +0x168 `0xddde7c`, +0x16c `0xddded8`, +0x290 `0xdddeec`) | ready-made faces and parts of faces: a slider mixes one in, a button gives the Sim all of it |
| `cTSUICASComponentModifiers` (0x32c bytes; vtables `0xdde020`, `0xdde300`, `0xdde318`, `0xdde374`, `0xdde388`) | sliders that each change one thing about the face or the body, with a button for a step each way |
| `cTSUICASComponentOverlays` (0x338 bytes; vtables `0xdde564`, `0xdde844`, `0xdde85c`, `0xdde8b8`, `0xdde8cc`) | what is laid over the skin: make-up, facial hair, eye colours, glasses, jewelry |

- **In effect through the factories** `0x5f561b`, `0x5f857f` and `0x5fa752`, which return the +0x168 face; `QueryInterface` is
  hooked too (`src/hook/tables/TSUICAS.cpp`). Hooked for panels that are still the game's: `LoadImageByKey` (`0x75888d`) and
  `KeysDiffer` (`0x5f97a7`).
- **Items are families:** each panel lists one item per family of skin entries, by the family's key as text (`KeyText`), which
  is also what the body part system knows it by. An item's window id is the panel's first id with the item's index
  (`0x77000000`, `0x88000000`, `0x20000000`); its slider and buttons add a bit to it.
- **A change of face** (`Step` `0x5f57a8`, once an `Update`) goes through the stages of `Archetypes::Stage`. A slider: `kMixing`.
  A button: `kReplacing` takes the face's points before and after, then for 0.75 s the points swing past the new shape and back
  (`OffsetSpringShape` `0x5f63e1`, `ExtendPoints` `0x5f5027`), shown by an archetype the body part system keeps as
  `bounceArchetype`; `kSettling` restores the snapshot. The editor's window takes no input meanwhile.
- **A modifier has one family for both sides of zero**, or one entry a side (`ValidRange`); weights go from -1.5 to 1.5 unless
  the entry says otherwise, and `ScaleAboutZero` (`0x74c358`) puts each side on its half of the slider. Near the middle the
  slider goes to zero (`Update` `0x5f8be3`). A change is an undo step only when no slider is being dragged.
- **Overlays do a click in the next `Update`** (`ClickItem` `0x5fa9e4`), because that can make the button again. With a target
  (`SetTarget`) the panel changes no Sim: it sends the target's window `kFamilyChosen` or `kStrengthChanged`.
- **Jewelry** (subtype 8) belongs to an outfit category and a layer, `0x32` to `0x40`: `mJewelryChosen` keeps the families, `SetCategory`
  (`0x5fb81e`) changes them with the clothes, and the editor keeps the keys that go into the Sim's outfits.
- **Settings** are captions in the panel's script (`kCAFArchetype...`, `kCAFModifier...`, `kOverlay...`; the names are at the top of each `.cpp`).
- **Not hooked, folded:** slot 175 (`0x5ec867`), `GetComponent` (`0x5f2c13`), `GetChosenFamily` (`0x474200`), and the overlays' item handler
  (`0x5fa99a`, also `cTSUICASComponentBodyOptions`'). `SetTarget` (`0x5fb74f`) is folded with a slot of `cTSWinProcSimChooser`, which is ours.
- **Library code, no rows:** `0x26b820`, `0x5dd5a8`, `0x50c660`, `0x5f40e4`, `0x5f937e`, `0x5f8fed`, `0x5f9450`, `0x5f3e02`, `0x5f41c8`,
  `0x5f41ef`, `0x5f6cd2`, `0x1c451e`, `0x1ba0fb`, `0x756a6f`, `0x5eafdb`, `0x1d082d`.
- **A household** (`SetHousehold` `0x5fb7f9`, a `cITSFamily`) limits the overlays to what it has bought (`HasObjectInGroup1`): the vanity
  dialog sets it. `cITSUICASComponentOverlays.h` is what that dialog and other panels ask of the overlays.
- **Unused:** the overlays' words +0x29c and +0x324 to +0x337.

| Member | Type | Filled | Emptied | Allocator |
| --- | --- | --- | --- | --- |
| `mItemWindows` (+0x2d0, +0x2b4, +0x2a0) | `std::unordered_map` id to `ItemWindow` | `Open` | `Open`, `Shutdown`, destructor | CRT `new` |
| archetypes +0x340 `mFound`, +0x34c `mItems` | `std::vector` and `std::unordered_map` of `CASItem` | `Open` (`mFound` only once) | `Shutdown`, destructor; `Open` the items | CRT `new` |
| modifiers +0x2dc `mGroups`; +0x2e8, +0x308 the items of each side | `std::set`; `std::unordered_map` id to `CASItemVector` | `SetGroups`; `Open` | the same, `Shutdown`, destructor | CRT `new` |
| overlays +0x2c0, +0x2c8; +0x2f0 `mItems`; +0x310 `mJewelryChosen` | `std::set`; `std::unordered_map`; `std::map` | setters; `Open`; `ClickItem` | the same, `Shutdown`, destructor | CRT `new` |

## Create-a-Sim's panels of pets and of babies (lane 261225zv, 2026-12-25)
`src/ui/cTSUICASComponentPetGenetics`, `...PetCoatColors`, `...PetCoatLayers`, `...PetBin`, `...BabyMaker` (`.h`, `.cpp`), with
`PetBinOutfits`, `cTSWinProcNameArchiveDialog` and `CASPetPanelParts`; `src/hook/tables/cTSUICASComponentPanelsB.cpp`;
`tests/ui_ts_uicas_panels_b_*.cpp`. Every function `original_calls: []`.

| Class | Factory | What it is |
| --- | --- | --- |
| `cTSUICASComponentPetGenetics` (0x3e0 bytes; vtables `0xddf7bc`, `0xddfa9c`, `0xddfab4`, `0xddfb10`) | `0x5ffc27` | a pet's shape: a row of tabs for dogs and one for cats, each tab with its panels of overlays, and the ears' shapes |
| `cTSUICASComponentPetCoatColors` (0x2b8; `0xddfcac`, `0xddff8c`, `0xddffa4`, `0xde0000`, `0xde0014`) | `0x60219e` | a pet's coat: the list of its layers, a panel of textures and one of masks |
| `cTSUICASComponentPetCoatLayerEntry` (0x94; `0xde0028`), `...LayerThumbnail` (0x20; `0xde0154`), `...LayersGrid` (0x164) | | a layer, its row in the list, the list |
| `cTSUICASComponentPetBin` (0x2fc; `0xde025c`, `0xde0554`, `0xde056c`, `0xde05c8`, `0xde05dc`) | `0x604718` | the bin of ready-made breeds, or of coats, and the player's own |
| `cTSUICASComponentBabyMaker` (0x3e8; `0xddd744`, `0xddda24`, `0xddda3c`, `0xddda98`, `0xdddaac`) | `0x5f2c59` | makes a child of two of the family's Sims |

- **Hooked:** the four factories, the six `QueryInterface`s (`tables/TSUICAS.cpp`), and three functions that code of the game
  still calls: `AddPanel` (`0x7569dd`), `SetSliderHandler` (`0x755d7f`) and `SavePetBreed` (`0xb5fb10`, for the dialog that
  registers a pet, `0x6fcf81`). Folded and never hooked: slot 175 of the coats `0x5ec867`, `Close` of the genetics `0x5ef3e1`,
  `GetComponent` `0x5f2c13`.
- **Coat layers:** the panel edits its own list; `Update` (`0x602ed3`) gives the pet the layers once they have changed
  (`ApplyLayers` `0x6037a3`). A layer names its texture and its mask by the GUID of a family of overlays; what players call the
  family is looked up through the bins' fragments and remembered (`GetFamilyName` `0x603904`).
- **Eyes and ears:** the eyes' panel tells the colour, three buttons whether it is for both eyes, the main or the other one
  (`ChooseEye` `0x600f8c`). A shape's amount runs from -0.5 to 1, for one shape from -1 (`0x5ffc70`).
- **Saving a breed or a coat** (`SavePetOutfit` `0xb5f160`): a package of its own in the folder an option names, with the
  outfit, its fragment and, when it has one, the breed's name; the bin is made when it is not there. The parts kept are `0x3800`
  for a breed, `0x1000` for a coat. A reward's fragment goes into the bin the rewards service maps the breeds' bin to.
- **Names of breeds** are typed under the thumbnail (`DoMessage` `0x60457d`) and kept in a string set by the group of the breed's
  package. Exporting asks for a name and a description (`cTSWinProcNameArchiveDialog`) and runs the archiver.
- **The child** (`MakeChild` `0x5f2d89`): the gender is drawn once, from the clock, each time the panel opens; then the genetics
  manager breeds the two parents, and the blended face is a morph named by the child's CAS id. Parents are the family's
  humans aged 19 to 50, men in one grid and women in the other. `PutFaceOn` replaces the skins with the word 9 on the shown model.
- **The two tab groups** of the genetics and of the baby maker hold references until their destructor, like the base's.
- **Library code, no rows:** `std::map`, `unordered_map`, `vector` and `list` members `0x5f2154`, `0x755918`, `0x5ff671`,
  `0x603b26`, `0x603c41`, `0x603c61`, `0x603c92`, `0x603d1e`, `0x60553b`, `0x605559`, `0x5f3d13`, `0x6017bb`, `0x601656` and others.
- **By the scripts' captions:** the second kind of the name dialog packages a pet for TheSims2.com, and so does the pet bin's
  button `kUploadBreedButton`, which does nothing now. The genetics' tab 7 is the fur accessories. Slot 7 of the editor gets the
  child's DNA; the editors of the game do nothing with it.

| Member | Type | Filled | Emptied | Allocator |
| --- | --- | --- | --- | --- |
| baby maker +0x2ac `mSimOfButton` | `std::unordered_map` button to CAS id | `Open` | `Open`, `Shutdown` | CRT `new` |
| baby maker +0x2cc `mParentFaces` | `std::map` key to counted face | `MakeChild` | `Close`, `Shutdown` | CRT `new` |

## Create-a-Sim's panels of the skin tone, the head and the personality (lane 261225zzc, 2026-12-26)
Sources in `src/ui/`, one pair a class; `src/hook/tables/cTSUICASComponentPanelsC6b.cpp`; tests
`tests/ui_ts_uicas_component_{skintone,genetics,personality,traits}.cpp` and `tests/ui_aspiration_description.cpp`, with the
fixture `tests/ui_ts_uicas_panels_c6b_fx.h`. Only the four factories and three `QueryInterface`s are hooked.

| Class | What it is |
| --- | --- |
| `cTSUICASComponentSkinTone` (0x2bc bytes; vtables `0xddf2e0`, +0xf8 `0xddf5c0`, +0x168 `0xddf5d8`, +0x16c `0xddf634`, +0x290 `0xddf648`; factory `0x5ff0d7`) | a grid of skin tones |
| `cTSUICASComponentGenetics` (0x328 bytes; `0xddcbdc`, `0xddcebc`, `0xddced4`, `0xddcf30`; `0x5ef45e`) | tabs for the hair and six parts of the face, in which other panels do the work |
| `cTSUICASComponentPersonality` (0x2bc bytes; `0xddc764`, `0xddca44`, `0xddca5c`, `0xddcab8`; `0x5eda66`) | a Sim's aspiration, five traits, star sign, two turn-ons and turn-off |
| `cTSUICASComponentTraits` (0x298 bytes; `0xde0a44`, `0xde0d24`, `0xde0d3c`, `0xde0d98`; `0x60647b`) | Create-a-Pet's five traits and star sign |
| `cTSWinProcAspirationDescription` (0xb0 bytes; `0xdf7fa0`, +8 `0xdf801c`, +0x90 `0xdf8074`) | the callout about an aspiration, with its wants |
| `cTSWinProcRadioGroup` (0x18 bytes), `cTSWinProcZodiacCtrl` (0x1c), `cTSWinProcTraitsCtrl` (0x20) | window procedures: buttons of which one is on; the same for the signs, with a picture and a name; five groups for the traits |

- **Traits and sign make each other.** The Sim's traits give the sign; choosing a sign gives the Sim the traits it goes with.
  In the personality panel the traits are bars that the player fills from a total, taken over in `Update` (`0x5ee444`), so a
  drag is one undo step. In the pets' panel a trait has three choices, kept as two bits in the pet's data word 199.
- **The signs that match** (`GetAttractedSigns` `0xc0c3b2`, `GetRepelledSigns` `0xc0c3f0`, `src/ui/ZodiacMatches.h`): two of
  each a sign, from the game's tables at `0x10804f0` and `0x1080550`. They are shown, not used, by the panel.
- **Attractions** keep the place they were chosen for in the panel only (`mAttractions`); the Sim's data has two masks
  without an order. `ShowAttractions` (`0x5eec20`) fills the empty places from the masks; `Open` empties all of them when
  the Sim has changed.
- **Skin tones listed** (`Open` `0x5feb6c`): those for the edited Sim's age and gender that name their creator, and the
  hidden ones for testers. Picking one puts it on the Sim at once; Accept records the undo step, Cancel undoes it.
- **The face tabs' panels** are held uncounted in `mFacePanels`; the base's `mPanels` counts them.
- **A secondary aspiration's description** (`ORIGINAL-BUG` in `cTSWinProcAspirationDescription.size.cpp`): the callout takes a
  Sim's secondary aspiration out of the one it was told to describe too.
- **Not hooked, folded with other panels of `nTSUICAS`:** `0x5ec867` (`RefreshItems`), `0x5efa3e` (`Update`), `0x5ef431`
  (`DoMessage`), `0x5ef3e1` (`Close`); each is a real override here.
- **Still the game's:** `0x75888d` (`LoadImageByKey`) and `0x7569dd` (`AddPanel`), which lanes 261225zu and 261225zv have.
- **Library code, no rows:** `std::unordered_map`'s `0x5ef168`, `0x5ef119`, `0x5ef0b6`, `0x5ef0cd`, `0x5ef23a`, `0x5ef31a`,
  `0x5efabb`, `0x5efad7`, `0x5efc23`, `0x5ed19e`, `0x5ebccf`, `0x5ff5fa` and `std::vector`'s `0x5ed369`, `0x5ed3a8`, `0x5ed424`.
- **Messages:** nothing in the program sends the personality panel's `kShowPage` (`0x0fd68111`). The head's panel gets a key as a
  wrapped message (`0x1a`).

| Member | Type | Filled | Emptied | Allocator |
| --- | --- | --- | --- | --- |
| skin tone +0x298 `mItems` | `std::unordered_map` id to `CASItem` | `Open` | `Open`, `Shutdown`, destructor | CRT `new` |
| head +0x290 `mFacePanels` | `std::unordered_map` tab to three panels | `Init` | `Shutdown`, destructor | CRT `new` |
| head +0x2b0 `mPartTabs` | `cTSUITabGroup` | `Init` | destructor | CRT `new` |
| radio group +0xc `mButtons` | `std::vector` of counted buttons | `Attach` | detach, destructor | CRT `new` |

## Create-a-Sim's panels of hair, clothes, accessories and pets' ears and tails (lane 261226a, 2026-12-26)
`src/ui/cTSUICASComponent{Hair,Clothing,Accessories,BodyOptions}.{h,cpp}`, what they share in `CASClothesPanelParts.{h,cpp}`
and the filters of what they list in `CASPartFilters.{h,cpp}`; hooks `src/hook/tables/cTSUICASComponentPanelsC6a.cpp`; tests
`tests/ui_ts_uicas_component_{hair,clothing,accessories,body_options}.cpp` on `tests/ui_ts_uicas_panels_c6a_fx.h`.

| Class | Factory, class id | What it is |
| --- | --- | --- |
| `cTSUICASComponentHair` (0x33c bytes; vtables `0xddee9c`, `0xddf180`, `0xddf198`, `0xddf1f4`, `0xddf208`) | `0x5fd75b`, `0x0ced66f4` | hair styles, by a tab for each hair tone and one for a player's own |
| `cTSUICASComponentClothing` (0x3b4 bytes; `0xddc264`, `0xddc544`, `0xddc55c`, `0xddc5b8`) | `0x5ec872`, `0x8c6bd3f5` | clothes, by tabs of the outfit category and of the part of the body |
| `cTSUICASComponentAccessories` (0x398 bytes; `0xddcf5c`, `0xddd23c`, `0xddd254`, `0xddd2b0`) | `0x5f0566`, `0x4c6c0899` | tabs of overlays and jewelry; it lists nothing itself |
| `cTSUICASComponentBodyOptions` (0x2d8 bytes; `0xde0634`, `0xde0914`, `0xde092c`, `0xde0988`, `0xde099c`) | `0x605d63`, `0x719a9d09` | a pet's ears or tail, one button for each family |

- **Only the factories are hooked**, and `QueryInterface` through adapters (`src/hook/tables/TSUICAS.cpp`). Still the game's:
  `0x7569dd` (adds an inner panel) and `0x75888d` (an icon by its key), which other lanes have.
- **The filters** (`cTSFragmentFilterBase`, IID `0x50b4ee7f` at +8) sit in the base panel's member that slots 17 and 18 hand
  out. `QueryFragments` (`0x757705`) asks the CAS system for everything and keeps what an enabled filter accepts. Clothes: no
  bare bodies. Hair: on for the tab of a player's own colours alone; a style whose tone the game knows is not custom.
- **An item's button:** the thumbnail's window has the item's id and its button the same one. Hair and clothes look for the
  window and then in it (`0x5fe69f`, `0x5ecfef`); pets' options ask the grid's window for the button at once (`0x6061ce`).
- **Clothes:** separates (tops and bottoms) can be chosen only where the category has tops, bottoms and whole bodies.
- **Accessories** tells the panels of overlays inside it (`cITSUICASComponentOverlays`, IID `0x6ca51def`) which subtypes and
  bins to list. Jewelry is subtype 8: earrings and bracelets and rings have a panel for each side, the rest one. A tab can be
  used when the edited Sim can wear something of it (`0x5f0d97`).
- **For testers:** `0x5f0d97` writes "BinIndices are NOT empty!" for every worn overlay it looks at by bin.
- **Not hooked, folded:** `0x5ef431` (slot 3 of Hair), `0x5ec867` (slot 175), `0x5efa3e` (Hair's Update), `0x5f2c13`
  (`GetComponent`), `0x158f90` (`GetChosen`), `0x5fa99a` (BodyOptions' item button, with the panel of overlays).
- **The panels of Accessories** `0x6ca52067`, `0x6ca52068`, `0x6ca52069` and `0xad474c78` are lipstick, blush, eye shadow and
  eyeliner. Its three references at +0x38c are never set.

| Member | Type | Filled | Emptied | Allocator |
| --- | --- | --- | --- | --- |
| Clothing, BodyOptions `mItems` | `std::unordered_map` id to `CASItem` | `Open` | `Open`, `Shutdown`, destructor | CRT `new` |
| Hair `mItems` (`Open` overwrites it and leaves what a longer list had) | `std::unordered_map` id to `CASItem` | `Open` | `Shutdown`, destructor | CRT `new` |
| the `cTSUITabGroup`s | `std::unordered_map`s of tabs and handlers | `Init` | destructor | CRT `new` |
