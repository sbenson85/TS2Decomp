# ui-game: the game state controller and the save controllers

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on `cTSGameStateController` or a save controller.

## `cTSGameStateController` slice 1 (lane 261222s, 2026-12-22)
`src/ts/cTSGameStateController.{h,cpp}`: 25 functions verified: `QueryInterface` and `Release` on both faces (4),
`Shutdown`, slots 11, 12, 14, 16, 18..21, 24, 25 and 28..35, the deleting destructor (slot 36) and the destructor body.
- **Folded, never hooked** (tested in slice 4, `GameStateController_FoldedSlots`): the getters and setters `GetModeId` (slot 5),
  `GetNeighborhoodInfo`, `GetSeasonController`, `GetUnidentifiedNeighborhoodInfo`, `CurrentLot`, `GetCurrentLotInfo`
  (6..10), `GetUnidentifiedLotInfo` (13), `GetUnidentified5c` (15), `GetSecondaryNeighborhoodInfo` (17),
  `ShouldDeferLoadStep`, `SetDeferLoadStep` (22, 23), `IsLotFlagsLocked`, `GetTransitionFamilyLotId` (26, 27), and `AddRef` (slot 1).
- **Interface:** `src/ts/cITSGameStateController.h` matches image vtable `0xe9996c` slot for slot (37 slots) and is what
  new code should use instead of the generated `ifaces::cITSGameStateController`, which existing callers still include.
  The generated one has placeholders where this has names, and three of its tentative names differ: slot 9
  `GetNeighborhoodSubInfo` is the current lot (folded with slot 10), slot 19 `IsBuildModeOnly` is `IsCasLot`, slot 21
  `IsNeedDecayPaused` is `IsHotelLot`. `Init` and `Shutdown` answer `bool` (generated: `void`).
- **Layout (0xb4 bytes, vtables `0xe9996c` at +0, `0xe99a04` at +4):** asserted in the header. +0x18 current lot,
  +0x20/+0x24/+0x28 neighbourhood info (current, previous, third), +0x30..+0x40 the five sub-controllers (startup,
  load lot, save lot, save neighbourhood, load neighbourhood), +0x44 event reflector, +0x54/+0x58 the default
  neighbourhood and lot infos, +0x64 `LotTransitionInfo` (20 bytes).
- **Containers:**

  | Member | Type | Allocated | Emptied / freed | Allocator |
  | --- | --- | --- | --- | --- |
  | +0x0c `mMessageIds` | `std::set<uint32_t>` | constructor | destructor | CRT `new` |
  | +0x88 `mImportPackages` | counted pointer vector | on insert | `Shutdown` clears; destructor | allocator service |
  | +0x94 `mNewCharacterGuids` | `std::map<int32_t, uint32_t>` | constructor (head) | `Shutdown` clears; destructor | CRT `new` |
  | +0x9c `mLinkedObjects` | counted pointer vector | slot 31 | destructor only | allocator service |
  | +0xa8 `mItems` | counted pointer vector | slot 31 | destructor only | allocator service |
- **Container internals are not hooked:** `0x1d0879` (allocator-service allocate), `0x653df6` (vector reallocation)
  and `0x22589e` (vector tidy) are `ServiceRefVector`'s own work.
- **Save controllers:** ours since lane 261222z (below); `Init` and `Shutdown` use the real classes.

## `cTSGameStateController` slice 2 (lane 261222zj, 2026-12-22)
`Init` (`src/ts/cTSGameStateController.cpp`) and the 37 private steps that `DoMessage` runs
(`src/ts/cTSGameStateControllerHelpers.cpp`), all with `original_calls: []`.
- **How a change of place runs:** `GoToNeighborhood`, `GoToNeighborhoodChooser` and `Quit` look at the mode, ask the player
  where needed (`AskBeforeLeaving`) and post a message for the first step. That message carries the one to post when the
  step is done, in its fourth word (`SetCompletion`) or as its object. `LeaveLot` -> `FinishLeavingLot`,
  `PostSaveNeighborhood` -> `FinishNeighborhoodSave` -> `UnloadNeighborhood`, `LoadLotByName` -> `LoadLot` and
  `EnterNeighborhood` are such steps. `ShutDownGame` shuts the globals' services down in order and quits the framework.
- **`+0x50` (`mRequestMode`)** is the mode at the time of the request; `RestoreMode` goes back to it.
- **Packages:** `CollectSegments` (`0xc48ea0`) gathers the open packages of the neighbourhood, its sub-neighbourhoods, the
  lot and the neighbourhood's own objects or the family's, and keeps those in the user's folder. `CommitSegmentsWithBackup`
  (`0xc49151`), `CommitSegments` (`0xc491e4`) and `FlushSegments` (`0xc49278`) hand that list to the persist system.
- **Original bugs kept:** `0xc39c87` (`RestoreTutorialLot`: the game's folder is written over the user's, so the copy's
  source is the bare file name), `0xc36286` and `0xc370bf` (`LoadLot`, `FinishLeavingLot`: the lot package's reference is
  never released).
- **Library and template code, not hooked:** `0xc4930b` (`std::vector` of
  counted pointers, `erase`), `0x21450d` (counted pointer's deleting destructor), `0x1e6a40` (destructor of a vector of
  counted pointers).
- **Not written then:** the steps only `DoMessage` calls (slice 3, below), `DoMessage`, the constructor and the factory.

## `cTSGameStateController` slice 3 (lane 261222zzb, 2026-12-22)
The rest of what `DoMessage` calls (`src/ts/cTSGameStateControllerHelpers2.cpp`), all with `original_calls: []`
(`0x57ca80` switched to `cRZAutoRefCount::operator=(T *)` on merge).
- **`GoToLot` (`0xc3adc3`):** the text is "neighbourhood;lot", a lot's name, or `*` and a lot's number. It finds the
  lot, makes one for the apartment asked for (`+0x5c`) in an apartment house, notes the home of the family that comes
  along in `mLotTransition`, then posts the message for the present mode: start, chooser, neighbourhood or lot.
- **Lots of a family:** `TakeLotsFromFamily` (`0xc39ae9`) runs `TakeLotFromFamily` (`0xc399fb`) on every lot; the Sim
  who owns a lot is `cITSLotInfo` slot `GetUnidentified4C`. `RefundLotOwner` (`0xc398e4`) pays the lot's value to that
  Sim's family.
- **Import (`ImportNeighborhoodStep`, `0xc375ae`)** adds a college, downtown or vacation neighbourhood to one of the
  player's, one step for each message:
  0. a new import context (`+0x84`) gets the source's package and the objects that hold data to import;
  1. families: the player's get new ids, the game's own keep theirs (which come along depends on the kind);
  2. characters: each package in the source's `Characters` folder becomes a new character with a new GUID (`+0x94`
     maps the old to the new); a "closed portal" is shared by all neighbourhoods and not copied;
  3. lots, only with `withLots`: new numbers, copies of the packages and texts, and the GUIDs added to each lot's
     translation;
  4. the importer runs, a college gives the player its inventory token, and the packages in `+0x88` are committed.
- **Null dereferences guarded (`DEVIATION(ub-fix)`):** a family without a home (`0xc3b324`, `0xc3b3b5`); a source
  without neighbours (`0xc38bf4`), a character package without a definition (`0xc3850c`), and a character the source
  has no neighbour for (`0xc3869b`). `0xc3766f` uses the source's package unchecked, and so does ours.
- **Calls dropped (`DEVIATION(dead)`):** a second `GetKind` (`0xc38f04`) and a second `GetNeighbor` and
  `GetPersonDataId` (`0xc38bcd`, `0xc38bd8`), whose answers the original does not use.
- **Small helpers:** `0xc2ee3f` (adds a pair to a `GUIDTranslation`; `verified` in slice 4). Hooked and `reimplemented`:
  `0x1d8960`, `0x57cf70` and `0xc2ee65` (`cRZAutoRefCount`'s constructor from a pointer and `AsPPVoid`, twice). `0x213f5c` (the audio resource
  service) is lane 261222zq's `AcquireAudioResourceManager`.
- **Library code, not hooked:** `0x5ef0cd` (71 B, destructor of a `std::vector` of plain values in the game's
  allocator), `0x679884` (71 B, `std::_Tree` erase-head), `0xc2e615` (28 B, `std::map`'s head node), `0xc2e67a`
  (`std::vector` of counted pointers, `emplace_back`), `0xc2e6c2` (`std::map<int, int>`, `operator[]`'s insertion).

## `cTSGameStateController` slice 4: the whole class (lane 261223i, 2026-12-23)
`DoMessage` (`0xc31a9e`), the constructor (`0xc2e7c6`), the factory (`0xc373d7`) and five members that only `DoMessage`
calls. Every function has `original_calls: []`, and every object has our vtables: only the constructor and the factory are
hooked for them, the slots' originals are trapped.
- **`DoMessage`** (`src/ts/cTSGameStateControllerDoMessage.cpp`) is a switch over 65 message ids; each has a private handler
  named after what happened (`OnLotLeftForLot`, `OnSavedForChooser`). A journey is a chain of such messages. For example, a
  lot is left for one in another neighbourhood: `OnRequestLot` -> `GoToLot` -> `OnLotLeftForLotElsewhere` -> `OnSavedForLot`
  -> `OnLoadNeighborhoodForLot` -> `OnNeighborhoodLoadedForLot`. The first word holds the request's flags, the second is 1
  when the step before succeeded, and the fourth may be a message to post at the end. The ids are named in
  `src/ts/cTSGameStateControllerParts.h`, as are the views and small helpers that all parts of the class share.
- **The two counts** (`+0x7c`, `+0x80`): messages `0xcd91ece9` and `0xed9217de` add or take one. While the first is not
  positive, requests to go anywhere are ignored; a request with `kFlagResetCounts` sets both back to 1.
- **Neighbourhoods as files** (`src/ts/cTSGameStateControllerNeighborhoods.cpp`):
  - `CreateNeighborhood` (`0xc3026a`): folders, a package with a fixed name (main) or the first free number (others), the
    info, the thumbnail, terrain, occupants and people, or the template's packages copied. A main neighbourhood gets new
    managers of its own, any other loads those of its main one. Then `0xeeb870e1` imports the contents step by step.
  - `ImportSharedNeighborhood` (`0xc2f601`): a new main neighbourhood gets the townies and other shared people of the
    game's own `N001`; families of a player in there are dropped.
  - `RestoreTutorialNeighborhood` (`0xc39dc0`): the user's tutorial folder is replaced by the game's. `RemoveLot`
    (`0xc39b1a`) drops a lot from the loaded neighbourhood.
- **`cTSNewNeighborhoodSpecification`** (vtable `0xdc9d98` at +8) is only called through its interface: slot 20 is
  `0x473b00`, slot 0 leads to `0x477310`. Neither is called directly.
- **Original bugs kept:** `0xc3005a` (only the first member of a shared family forgets the others, as many times as there are
  members), `0xc3001a` (endless loop when a player's family has a member that is not among the neighbours), `0xc3213a` (null
  dereference when a main neighbourhood is removed outside the chooser).
- **Dropped (`DEVIATION(dead)`):** `0xc2f6d8`, a folder path nothing uses.
- **Small helper:** `0xc2ee05`, a second copy of `cRZAutoRefCount<T>::operator=`; hooked to ours, `reimplemented`.

## Save controllers (lane 261222z, 2026-12-22)
`src/ts/cTSSaveLotController.{h,cpp}` (0x58 bytes, vtable `0xe99fd4`) and `src/ts/cTSSaveNeighborhoodController.{h,cpp}`
(0x34 bytes, vtable `0xe9a094`): both constructors, destructors, slots and private helpers, `original_calls: []`. Both
save one state per step message so the game keeps drawing.
- **Lot save:** request `0xacfd5984`, step `0x2cfd59ef`, done `0x2d0d20ad`; `Step` (`0xc45a3d`) runs states 0..0x16.
  State 0 asks the player through the dialog service; state 0xf computes the lot's value and class.
- **Neighbourhood save:** request `0x8d0d021c`, step `0xad0d0943`; states 1..6, the last commits the database segments.
- **Shared with the lot load:** `lotsave::` (`LotGridDistance` `0xc49409`, `IsUnoccupiedUnownedLot` `0xc494b9`,
  `AdjustLotClassValue` `0xc4950e`, `UpdateLotClassFlags` `0xc4969c`). `cTSLoadLotController` calls them now.
  `0xc4933f` is a second copy of `LookupObjectBconValue` (`0x54a290`), hooked to ours; `cTSGameStateController::Init`
  calls it too.
- **Folded slots (never hooked):** `0xc3e271`, `0x148fb0`, `0x2c1150`, `0xc3de9a`, `0xc3fcfc`.
- **Views still local to the lot source:** the dialog service, the script parser and Lua state, and four single-slot
  views are `PadAfter` caller views with tentative names.
- **Containers:**

  | Member | Type | Allocated | Emptied / freed | Allocator |
  | --- | --- | --- | --- | --- |
  | +0x08 `mMessageIds` (both) | `std::set<uint32_t>` | constructor | destructor | CRT `new` |
  | +0x28 `mSegments` (neighbourhood) | counted pointer vector | step 1 | step 1 clears; destructor | allocator service |

## The loading screen and the Reia player (lane 261224zv, 2026-12-25)
What the player sees while the game starts: `src/ui/cTSWinProcGameLoad.{h,size.cpp}` (COM class `0x0cb52ea2`, 0xc8 bytes,
vtables `0xdd90a8`, +4 `0xdd90c0`, +8 `0xdd90d8`), a window procedure, and the window that plays its animation,
`src/ui/cTSWinReiaPlayer.{h,size.cpp}` (COM class `0x8da279cb`, 0x168 bytes, vtables `0xdf6074`, +0xf8 `0xdf632c`). Both are
real classes with only their factories hooked. `src/ui/WinGenHelpers.{h,cpp}` has two free helpers for generic windows
(`0xb6e560`, `0xb6e440`) that the main menu and others call as well.

- **States** (`0x5c0d83`, one step per tick; `State` in the header): two notices (5 s each, only for language `0x11`), the
  logo movie, a pause of 0.5 s, the intro movie (a click or a key skips it), the loading screen, and a fade-out of 1.5 s, at
  whose end the screen destroys its own window. A movie that is missing is passed over. States 4 and 5 (a UI script) are
  never entered.
- **With the startup controller:** building the loading screen posts `0xeded3807`, then `0x4ce93d2d`, which
  `cTSStartupController` waits for. While the screen is up the game state controller defers load steps: each comes as
  `0x6da2a629` with the message that lets it go ahead (`0x5c041c`). The screen posts that at once, or, when the tip has been
  read long enough (1 s; the first 4 s), after the next tip has scrolled in and the animation has come to the tip's frame.
- **Movies** (`0x5c089b`) are looked for in the folders of the option `0xeceb24ed` and played by COM class `0x8c466cf9`, a
  decoder that is also a window (verified in `src/gz/cGZMadCowPlayer.*`, lane `261226zw`). If absent, ours
  goes on without the movie (`DEVIATION(ub-fix)`), where the original crashes at `0x5c08e4`.
- **Reia movies:** a RIFF file of type `Reia`: a `head` chunk (version 1, size, rate, scale, frame count), then `frme` chunks.
  A frame has a byte for each 32 by 32 tile, and for a changed one the differences of its 1024 pixels in runs (`0x741309`: a
  signed count, then one pixel to repeat or that many single ones), which are added byte by byte to what is there. Frames can
  only be played forward; a tick decodes at most four that are late.
- **Original bug kept:** `0x5c1173` makes the right edge of the script's window from its height (in state 4).
- **Unidentified:** the class's `+0x10` and `+0x38` are never used after the constructor; `+0x14` is set by slot 4 of
  `cITSWinProcTransitionScreen`, which no known code calls.
- **Folded:** `0x5bead8` (`QueryInterface`) is `cTSWinProcLotIntro`'s too, so it has a row here (checked through our vtable) but no hook.
- **Tests:** `tests/ui_winproc_game_load.cpp` (life cycle, messages, layout, movies, load steps),
  `ui_winproc_game_load_states.cpp` (the whole start up to the window's end, random walks), `ui_win_reia_player.cpp` (made-up
  movies), `ui_win_gen_helpers.cpp`; the world is `ui_winproc_game_load_fx.h`.

## The transition screens (lane 261225zw, 2026-12-25)
`src/ui/cTSWinProcLotIntro.{h,size.cpp}` (COM class `0x2ca3dcdb`, 0x74 bytes, vtables `0xdd9044`, +4 `0xdd905c`, +8 `0xdd9074`):
what the player sees on the way from one part of the game to another. A real class with only its factory (`0x5be7e4`) hooked.

- **A screen** (`0x5bef0d`, by the `Transition` that `cTSWinProcMain` gave it) is a Reia movie in the middle, a title, a line
  above and below it, and over the movie the family's picture or one of how it travels. Transitions 2 and 4 show nothing here.
- **How a family travels** (`0x5be81c`): the tokens of the neighbourhood's inventory are looked through for a vehicle, which is
  made into an object for as long as its picture is taken. Four objects are special: `0x9327ce01` (an invisible car) is a walk,
  `0x13203c11` the airport shuttle, `0x153df2a2` a witch's flight, `0x5424fd22` a car to restore.
- **Load steps** (`0x5be5b5`): as with the loading screen, the state controller defers them to the screen. Each waits, or not, for
  nine more frames of the movie; three tables say after how many steps each part of it is due (lots and create-a-Sim
  `0xdd8f90`, neighbourhoods `0xdd8f48`, a new one `0xdd8fd8`). `0x9a` or `0xecac2837` ends it: once the movie stands,
  `0xcca3d89f` tells the user interface.
- **Original bugs kept:** after a car to restore, any later token's object will do for a vehicle (`0x5be95b`); an object whose
  picture fails stays on the lot (`0x5bea3d`).
- **Unidentified:** `+0x10` is never used after the constructor, `+0x18` is slot 4's 0x19, and nobody is known to post `0xecac2837`.
- **Tests:** `tests/ui_winproc_lot_intro.cpp`, in the loading screen's world.

## The main window procedure (lane 261225r, 2026-12-25)
`src/ui/cTSWinProcMain.{h,size.cpp}` (COM class `0x57aa295e`, 0x28 bytes, vtables `0xde1774`, +4 `0xde17a8`, +8 `0xde17b8`): the
procedure of the game's main window, a real class with only its factory (`0x6144be`, answers `+4`) hooked. It puts up what the
player sees in each state of the game and answers the commands that belong to no screen.

- **Screens** (`0x61396b`): the state controller's messages choose one of the chooser (`0x614187`), the neighbourhood
  (`0x613f76`), a lot (`0x613e64`), create-a-Sim (`0x613d82`), a black screen while the game quits (`0x614096`) or a transition
  screen (`0x614373`). Each first takes away what is up (`0x61453c`), except before the loading screen; the loading screen
  itself is never taken away but raised, and fades out over the chooser.
- **Transition screens** are `cITSWinProcTransitionScreen`s (the loading screen, `cTSWinProcLotIntro`). Slot 3 gets where the
  game is going (`Transition` in the source: 0 a lot, 1 create-a-Sim, 2 the start, 3 a neighbourhood, 5 one that is made, 6 out
  of create-a-Sim, 7 the chooser); slot 4 always gets 0x19, which nothing known reads.
- **The cover** (`kMsgCoverScreen`): an empty window with the wait cursor in front of everything. While it is up, or during a
  transition, keys are not translated.
- **Commands** (`0x6145fe`) come from the two accelerator tables, loaded when the window is attached (`0x614db9`; the cheats'
  table only with testing cheats), and as messages.
- **Notices** (`0x6149d7`), once per run and only over the chooser: the custom content dialog, if the player's setting wants
  it, then a question for each pack that a neighbourhood needs and the game lacks (`0x614be8`; "quit" ends the questions).
- **Original bugs kept:** `0x614f15` takes the key table away only if the cheats' table is there. In
  `src/gz/GraphicHelpers.*`, `0x18b080` (caption on and off) puts the old device's settings on the new one if a change fails
  after the window moved to another monitor.
- **Helpers:** `src/ui/WinGenHelpers.*` has the gutters, attachments and layout of generic windows (`0xb6e4c0`, `0xb6e330`,
  `0xb6e3b0`) and the two that make a procedure's window (`0xb6dac0`, `0xb6db40`).
- **Leftovers of the development build:** the service `0x6778039a` (a second console) has no class; nothing hears the messages
  `0x0b466aa7` (activate Edith) and `0xc2` (toggle the quadtree display); nothing makes the window `0x6cb5069e`. The dialog of script
  `0x8baff56f` is the UI browser, `cTSWinProcUITool`.
- **Tests:** `tests/ui_winproc_main.cpp` (each message, whole games, the notices, missing services) in the world of
  `ui_winproc_main_fx.h`, which adds to the loading screen's; `ui_winproc_main_helpers.cpp`; `ui_win_gen_helpers.cpp`.
