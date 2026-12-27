# ui-game: vanity, clothing, sewing, jewelry and aspiration dialogs, with their grids

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on one of these dialogs, the grids they open, or the album viewer.

## `cTSWinProcVanityDialog` (lane 261222zy, 2026-12-22)

The dialog a vanity or mirror opens to change a sim's hair, makeup, facial hair and jewelry. A real class of `0xcc` B on
`cRZWinProc4` (+0, `0xdeddbc`) and `cITSObjectDialog` (+8, `0xdede58`): 41 functions hooked, `original_calls: []`; the COM factory is
`0x6d63bb` (class `0xacecc7b8`). `src/ui/cTSWinProcVanityDialog.size.cpp` is the frame (window, messages, tabs), `...Look.size.cpp` what the sim looks like.

- **Course:** `Bind` (`0x6d936b`) takes the sim and its outfit and copies the formal parts to the try-on category;
  `Show` (`0x6d9502`) calls `LoadWindows` (`0x6d783e`), centres the window, pauses through the toolbar and runs modally;
  `AcceptChanges` (`0x6d8cc1`) or `CancelChanges` (`0x6d8c66`) closes it.
- **Two forms:** script `0x8c159280` with eight tabs, or `0x8c159286` with six plain panels when the object's first argument
  is 1 (`mCompact`).
- **Tabs with nothing to offer are disabled.** Hair needs a sim without monster flag `0x100` (person data `0x54`,
  `HasFixedHair` `0x54b0d0`); makeup and overlays need a catalog entry of their subtype and bin (`HasCosmetics`
  `0x6d724d`); jewelry needs a family that owns some (`HasFamilyJewelry` `0x6d7557`).
- **Jewelry** goes to one outfit category or, by default, to all. Its five buttons show one list (`0x6d9669`) or a left and
  a right one (`0x6d9806`) of the mesh overlays of subtype 8 in their bins (`0x32`..`0x40`).
- **Head view:** each tick turns and zooms it while a button is held, and `RefreshHead` (`0x6d9a89`) rebuilds it when the
  editor reports a change.
- **Create-a-Sim interfaces** (named slots in `vanity::`, `ui/cTSWinProcVanityDialog.h`): the sim editor (iid `0x4bb92320`,
  class `0xaceca13c`), a panel (`0x4bb92321`) and an overlay panel (`0x6ca51def`).
- **Original bug kept (`ORIGINAL-BUG:`):** a jewelry button's click also switches ids `0x921bfd00`..`05`, which no button has;
  the category buttons start at `0x921bfda1`.
- **Mods:** TS2-Extender (`UnknownMirrorUITabChange`) patches `0x6d6933`, inside `HideTab` (`0x6d666c`); with our hook that patch
  has no effect.
- **Never hooked:** library code `0x26b820` (destructor of a `std::vector` of catalog items), `0x6d5c85` (`std::for_each` over the
  tab buttons), `0x6d5be5` (`std::find`), `0x22589e` (vector tidy, service allocator). Folded bodies, ours only in our tables:
  `GetState` `0x155e40`, `GetTarget` `0x254fd0`; `0x147110` (answers false) is shared by unrelated classes.
- **Containers:**

  | Member | Type | Allocated | Emptied / freed | Allocator |
  | --- | --- | --- | --- | --- |
  | +0x0c, +0x18 components | counted pointer vectors | constructor reserves 4 and 5 | destructor | CRT `new` |
  | +0x30 `mTabButtons` | counted pointer vector | constructor reserves 8 | destructor | CRT `new` |
  | +0x80 `mProperties` | `cTSUIPropertyTable` | `OnGenMessage5` | `OnGenMessage6` clears; destructor | CRT `new` |

## Clothing dialogs (lane 261222zzi, 2026-12-23)

The dresser's dialog and the clothing shop's, the grid and the thumbnails they show clothes with, and the pictures of
Create-a-Sim skins. Real classes with the compiler's vtables; everything they call of the game is ours
(`original_calls: []`).

| Class | Size | Vtables | On |
| --- | --- | --- | --- |
| `cTSWinProcClothingDialog` | `0x200` | `0xded398`, `0xded468` (+8), `0xded47c` (+0xc), `0xded490` (+0x160), `0xded4a4` (+0x164) | `cTSWinProcGrid` |
| `cTSWinProcClothingPurchaseDialog` | `0x114` | `0xded608`, `0xded6a8` (+8), `0xded6d4` (+0xc) | `cRZWinProc4` |
| `cTSWinProcClothingGrid` | `0x19c` | `0xded7ac`, `0xded86c` (+8), `0xded880` (+0xc), `0xded894` (+0x160) | `cTSWinProcGrid` |
| `cTSWinProcClothingThumbnail` | `0x30` | `0xded70c`, `0xded774` (+8) | `cRZWinProc4` |

- **Course (both dialogs, `cITSObjectDialog`):** `SetTarget`, then `Bind` with the sim's object and the primitive's operand
  (`clothing::DialogOperand`), then `Show`, which loads the script, centres the window, pauses through the toolbar and runs
  modally; `GetState` then says how it was closed.
- **Two uses each, told by the operand's dialog character:** the closet (`Bind` `0x6ce6d4`) changes the outfit a sim wears for
  a category, or, as a *plan* (`'1'`), picks the uniform of a business. The shop (`Bind` `0x6d1d4f`) sells to a family, or, as
  a plan (`'.'`), stocks a rack. A plan's category, prices and stock come from the locals of the calling tree (five and seven
  of them; prices in two halves, units and ten thousands); otherwise they are the target object's arguments.
- **Trying on:** both dress the sim in the outfit category `kCategoryTryOn` and leave the worn category alone until
  `AcceptChanges`. `clothing::ShowTryOnParts` rebuilds only the skins of the part that changed.
- **The uniform** (`StorePlan` `0x6ce216`) is an inventory token of the lot, GUID `0x1085f757`: owner, costs, kind 2, category,
  prices, then each garment's resource key as eight half words from property 13 on. Fewer garments than before leave the
  last of the old ones in the token, as the original does. The change in their number goes to the target's first argument.
- **Checking out** (`Buy` `0x6d1907`) asks first when the tops and bottoms in the cart make no new outfit with what the family
  has, for an age and gender they are for (string table `0xca`, text 7).
- **Skin pictures** (`src/ui/SkinThumbnail.h`): `CreateSkinThumbnailContext` (`0x74e4bf`) describes a skin to the thumbnail
  service; the thumbnail's id is the CRC of a name built of age, gender, species and key (`0x74c53e`, `0x74c609`).
- **Original bug kept (`ORIGINAL-BUG:`):** the closet's `CreateCell` (`0x6cda49`) shows bottoms with the tops' thumbnail script
  and whole-body outfits with the bottoms'; the script read for the latter is never used.
- **Mods:** TS2-Extender patches `0x6cf346`, `0x6cdd5a`, `0x6cf20a` (inside `Show` `0x6cf1c4`) and `0x6d292c` (inside
  `UpdateControls` `0x6d27cf`); with our hooks those patches have no effect.
- **Folded bodies, ours only in our vtables, never hooked:** slot 30 `0x1b9a50` and `AsObjectDialog` `0x5d722c` of the closet;
  slot 13 `0x62d007`, `EnableAccept` `0x6d0869` and `AsObjectDialog` `0x1f9910` of the shop; most of the grid's and the
  thumbnail's slots, which the try-on dialog's and the jewelry shop's share (`shared_vf_6d....` rows in
  `db/status/cTSWinProcClothingDialogs.jsonl`); the getters `0x148ba0`, `0x254bb0`, `0x255140`, `0x24ad80`.
- **Library code, never hooked:** `0x5a9560` (destructor of a `std::vector` of uncounted pointers, service allocator),
  `0x26b820` (destructor of a `std::vector` of catalog items), `0x5dd4a2` (`std::find` over resource keys), `0x6cf9d5`,
  `0x6cfa67`, `0x6cfa87`, `0x6cd4aa`, `0x6cd4da`, `0x47efc0`, `0x4801c0`, `0x5eaff9`, `0x5dcf4d`, `0x5dd420`, `0x6069a8`,
  `0x225b38`, `0x7450a8`, `0x6cf329`, `0x49a6a0`, `0x22ea36` (vector, list, set and map members and their helpers).
- **Containers** (made and freed by the member's own type): key vectors use the service allocator (`GZServiceAllocator`): the
  closet's `mClothes`, the grid's `mShown` and `mKeys`. CRT `new`: the shop's selected keys (three `std::list`) and `mOwned`
  (`std::set`), the grid's `mThumbnails` (`std::map`) and `mSelected` (`std::set`).
  The sets and the map order keys by type, group, resource, then instance (`clothing::KeyLess`; the original's compare
  `0x5f24ad`, lower bound `0x1d5d10`), as `nTSCASCore::SkinKeyLess` does.

## Sewing machine dialogs (lane 261224zl, 2026-12-24)

The two dialogs of the sewing machine, siblings of the clothing shop's: they share its helpers
(`src/ui/ClothingDialogShared.h`), and between them `src/ui/SewingDialogShared.h`. Real classes with the compiler's vtables,
`original_calls: []`; group `cTSWinProcSewingDialogs`.

| Class | Size | Vtables | On |
| --- | --- | --- | --- |
| `cTSWinProcSewClothingDialog` | `0xdc` | `0xdf234c`, `0xdf23e4` (+8), `0xdf240c` (+0xc) | `cRZWinProc4` |
| `cTSWinProcSewClothingGrid` | `0x19c` | `0xdf24e4`, `0xdf25a4` (+8), `0xdf25b8` (+0xc), `0xdf25cc` (+0x160) | `cTSWinProcGrid` |
| `cTSWinProcSewClothingThumbnail` | `0x30` | `0xdf2444`, `0xdf24ac` (+8) | `cRZWinProc4` |
| `cTSWinProcCustomClothingDialog` | `0x164` | `0xdf266c`, `0xdf26ec` (+8), `0xdf270c` (+0xc) | `cRZWinProc4` |

- **Made by** the COM factories `0x7106c1` (class `0xf3ea4f52`) and `0x712a1d` (class `0xf3ea4f54`); used as the clothing dialogs
  are: `SetTarget`, `Bind`, `Show`, `GetState`.
- **Protocol with the object's tree:** the target's arguments go in as category (0) and price (2) for the catalog, age (4) and
  gender (5) for the design table. The skin to make comes back in arguments 2 to 7: the high and low halves of its key's
  instance, group and type (`sewing::StoreSkinKey`).
- **The catalog** (`cTSWinProcSewClothingDialog`) offers whole-body outfits only (`mHasSeparates` is always false, which hides the
  tops and bottoms buttons): the machine's own collection, then the clothes everyone can have. Trying on is the shop's. A
  Servo has no hair of its own, so one is picked at random for it (`FindServoHair` `0x710707`).
- **The design table** (`cTSWinProcCustomClothingDialog`): three pieces (cut), each in one of six fabrics on two pages of
  three. `SewOutfit` (`0x71383e`) copies the pattern skin for the age and gender, gives each piece the material of its fabric
  (`MaterialName` `0x712bc1`), and adds the three choices as decimal digits to the instance of the key, so each design is one
  skin. It is saved in the package `SewnOutfits` of the folder option `0x2c900c4c`, which then becomes a source of the skin
  catalog; a design sewn before is found there and used again.
- **Never set by anything:** `mIsPlan` of both (the shop's rack code, tested by setting it) and the design table's view of the
  sim; its lists of selected clothes, property table and total are leftovers of the shop's dialog.
- **Original bugs kept (`ORIGINAL-BUG:`):** the first swatch of a piece's second page also lights the first button of its first
  page (`0x71448e`); nothing checks that the package of sewn outfits could be opened (`0x71383e`).
- **`SetRadioButton`** (`0x5dc81a`, `src/ui/SetRadioButton.h`) makes a child button a radio button, sets it and redraws it. 69 calls
  from original code still use it.
- **Folded bodies, ours only in our vtables:** slot 13 `0x62d007` of both dialogs, `EnableAccept` `0x6d0869` and `AsObjectDialog`
  `0x1f9910`; the grid's and the thumbnail's slots shared with the shop's (`tests/ui_winproc_sew_clothing_grid.cpp` runs them
  through the vtables).
- **Library code, never hooked:** beside those of the clothing dialogs, `0x1d082d` (`std::vector` of pointers, service
  allocator), `0x2226e7`, `0x22586c`, `0x225aac`, `0x218706` (vectors of counted references), `0x22ea1d`, `0x22eaa0`, `0x22ac3a`,
  `0x22b13a`, `0x6d5c05`, `0x5f6f4d`, `0x1d1370` (lists, sets and maps), `0x14416d`, `0x22207d` (an unordered map the original makes
  in `SewOutfit` and never uses; ours has none).

## The try-on dialog and the dialogs that edit a neighbour (lane 261226z, 2026-12-26)

Real classes with the compiler's vtables, `original_calls: []`; group `cTSWinProcAppearanceSimEditorDialogs`.

| Class | Size | Vtables | On |
| --- | --- | --- | --- |
| `cTSWinProcClothingTryOnDialog` | `0x7c` | `0xdeda80`, `0xdedb08` (+8), `0xdedb2c` (+0xc) | `cRZWinProc4` |
| `cTSWinProcClothingTryOnGrid` | `0x19c` | `0xdedc04`, `0xdedcc4` (+8), `0xdedcd8` (+0xc), `0xdedcec` (+0x160) | `cTSWinProcGrid` |
| `cTSWinProcClothingTryOnThumbnail` | `0x30` | `0xdedb64`, `0xdedbcc` (+8) | `cRZWinProc4` |
| `cTSWinProcSimEditorDialog` (abstract) | `0x360` | `0xe0161c`, `0xe0164c` (+8), `0xe017cc` (+0x320), `0xe0184c` (+0x32c) | `cTSUISimEditorLite`, `cTSWinProcBaseObjectDialog` |

**The try-on dialog** picks what a sim wears of one category from the whole skin catalog, owned or not, without a price. Its COM
factory (`0x6d3fab`, class `0x0cec2517`) is hooked; it makes its grid and that its thumbnails, so the rest is in effect through callers.
- **Course:** as the other clothing dialogs'. `Bind` (`0x6d4e51`) takes the category's index from the target's argument 0. Only
  everyday clothes and the indices 9 and 10 come as tops and bottoms too; index 6 counts as everyday clothes but has whole-body
  outfits only.
- **`SelectionChanged`** (`0x6d4632`) dresses the sim in `kCategoryTryOn`. A part with nothing selected gets the grid's first.
- **Original bug kept (`ORIGINAL-BUG:`):** that first piece goes on as a top also when it is a whole-body outfit (`0x6d4819`), so
  until the player picks one the sim has no whole-body outfit on and the accept button stays off.
- **A testing option:** with the testing cheats on, the property `debugTryOnClothing` makes the catalog show the skins of flag 1 too, and each
  thumbnail's tool tip tell the skin's name (`DebugTryOnClothing`, asked in `0x6d5656` and `0x6d4a30`).

**`cTSWinProcSimEditorDialog`** is a sim editor and a modal dialog in one: the base of the three pet editor dialogs
(next section), which say what the script and the ids of the panels are. Its constructor (`0x7c70b5`), its destructor (`0x6fbb98`)
and every slot body of its own are hooked, from when those three were not ours.
- **Course:** `Bind` (`0x7c7548`) takes the neighbour's id from the target's argument 0. When its window comes, `OnGenMessage5`
  (`0x7c75cf`) starts the editor, loads that neighbour's outfit, attaches the view of the Sim and collects the Create-a-Sim
  panels of the script (`CASComponentList`). Each tick (`0x7c72b1`) turns the view, updates the panels and shows what changed.
- **`SaveEditedSim`** (`0x7c7471`) copies the whole outfit to the neighbour's and stores it, with the body when the editor has
  body parts.
- **Its size** is a multiple of 8 although the last member ends at `+0x35c`: the derived classes go on at `+0x360` (`0x6fc4d3`).
- **Its panels** go by the ids of their windows: `OpenPanel` (`0x7c7166`) shows and opens one and hides and closes the others
  (`CASComponentList::SelectWindow`, `0x7c3c99`), `GetOpenPanelId` (`0x7c732c`) and `GetPanel` (`0x7c734f`) find them.

## The pet editor dialogs (lane 261226zi, 2026-12-26)

Real classes on `cTSWinProcSimEditorDialog`, `original_calls: []`; group `cTSWinProcPetEditorDialogs`. Only the three COM factories
are hooked; they make every dialog, so the rest is in effect through callers. The vtables are at +0, +8, +0x320, +0x32c and +0x360.

| Class (COM class) | Size | Factory | Vtables | Script | Panels |
| --- | --- | --- | --- | --- | --- |
| `cTSWinProcMakePetDialog` (`0xb1911ba9`) | `0x368` | `0x6fbc1f` | `0xdf057c`, `0xdf05ac`, `0xdf072c`, `0xdf07ac`, `0xdf07e4` | `0xfeedbaa5` | `0xfeedca02` to `07` |
| `cTSWinProcPetVanityDialog` (`0xd19d2e73`) | `0x368` | `0x6fc4a8` | `0xdf0814`, `0xdf0844`, `0xdf09c4`, `0xdf0a44`, `0xdf0a7c` | `0xfeedbaa7` | `0xfeedca03` to `05` |
| `cTSWinProcChooseBreedDialog` (`0xd19ebcfc`) | `0x370` | `0x6fc863` | `0xdf0aac`, `0xdf0adc`, `0xdf0c5c`, `0xdf0cdc`, `0xdf0d14` | `0xfeeda015` | `0xfeedca02` |

The panels' windows and buttons (`0x8c6b0001` on, in the panels' order) are in `src/ui/PetEditorPanels.h`.
- **Making a pet:** `LoadOutfit` (`0x6fbc7a`) makes a copy of the neighbour in the target's argument 0, or a new adult male large
  dog without one. Another species (`0x6fbe8c`) throws the pet away and makes one of the same age and gender; another age or
  gender changes the pet. The name's window gets a `cTSWinProcRequiredText` procedure.
- **Accepting it** (`0x6fbf3e`) needs a name that is not empty and could be a file's (`CheckName`, `0x6fc1d5`; else a message, and
  the dialog stays). Argument 0 becomes the new pet's id. Cancelling (`0x6fbd70`) removes the pet.
- **Dressing a pet:** the overlay panel is told the pet's family (person data `0x3d`), so that it offers only what that family has
  bought (`0x6fc608`). Accepting saves the looks (`0x6fc555`).
- **Choosing a breed:** `Bind` (`0x6fca81`) gets the frame of the calling tree and reads four of its locals: the ids of a large
  dog, a small dog and a cat (0 or less for one still to be made) and which of them is shown. It throws the tree errors `0x7c` (no such
  local) and `0x14` (no such pet). A pet that is missing is made when the player turns to its species (`0x6fc92d`). The accept
  button is on while the breed panel has something selected (`0x6fcb3d`); accepting saves the pet that is shown and puts its id in
  argument 0 (`0x6fc9dc`). The pets of the other species are kept.
- **Original bug kept (`ORIGINAL-BUG:`):** `Bind` adds the first local's number to the count of locals (`0x6fcab5`) where it should
  compare the two, so a frame that ends too early passes.

## `cTSWinProcJewelryPurchaseDialog` & `cTSWinProcSetAspirationDialog` (lane 261222zzj, 2026-12-23)

Two dialogs of the dialog primitive (SimAntics opcode `0x24`), each a real class on `cRZWinProc4` (+0), its own face (+8) and
`cITSObjectDialog` (+0xc). 79 functions hooked, with their private helpers. Both run the same course: `Bind` reads the
primitive's parameters, `Show` loads the script, centres the window, pauses through the toolbar and runs modally, and
`OnGenMessage5` / `OnGenMessage6` fill the window and let go of it. Shared fixture: `tests/ui_sim_dialog_fx.h` (windows, buttons,
services, host and counted fakes for a dialog of a Sim); use it for the next such dialog.

**`cTSWinProcJewelryPurchaseDialog`** (`0x104` B; tables `0xdf1674`, `0xdf1710`, `0xdf1748`): buying jewelry, for a family or for the
player's shop.
- **Two forms:** the parameter byte +9 is `0x2c` for a shop, whose numbers are in the locals from byte +0xf on
  (`ReadShopParameters`, inside `Bind` `0x703749`): the value for the cart's slot 6, price, production level, stock, limit, and
  the ten thousands of price and level. A shop orders into class `0x31d1ad09` (`LoadShopCart` `0x702701`, stock meter
  `0x7048d7`), a family buys into `0xf1ccc548`.
- **What is for sale:** the mesh overlays of subtype 8 in the bin `kJewelryBinFilePrimary` names, and in one more on a
  vacation (`LoadBins` `0x703551`: neighbourhood kinds 5, 6, 7). A tab shows some of the bins `0x32`..`0x40` (`0x702348`).
- **The mannequin** (`RefreshMannequin` `0x7014cf`, `AttachFace` `0x7045c8`) wears the buyer's own clothes while it has the
  buyer's age and gender, else the first match of the catalog, else any; always one fixed skin tone.
- **Original bugs kept:** `CheckOut` runs once per piece though the first buys all (`0x7033b8`); changing the mannequin's age or
  gender puts it back in everyday clothes (`0x702a18`); a child's swimwear becomes everyday wear (`0x702168`); an age button
  is there or not by the first mesh overlay alone, and a vacation bin counts for every age (`0x7024f4`).
- `jewelry::SetUserWindowOfTree` (`0x744802`) and `SetUserWindow` (`0x7447d3`) give a window and all below it a window as user data.
  Fourteen original callers in CAS components and the clothing dialogs still use the first, so it stays hooked.

**`cTSWinProcSetAspirationDialog`** (`0xa4` B; tables `0xdee0a8`, `0xdee130`, `0xdee144`): choosing an aspiration, two turn-ons and a turn-off.
- **Two forms:** script `0xcc16a49e`, or `0xcafe0045` with the attractions alone when the parameter byte +9 is `0x22`.
- **The attraction boxes** are `cTSWinProcTurnOnOffThumbnail` (`0x28` B, `0xdee17c`), with a picture of their own to draw into.
- **The panel** with the aspiration's text and wants slides in and out on ticks (`0x6ddda9`). The same tick closes the dialog in
  unattended runs (`autoTimeoutDialogs`), with the aspiration of the Sim's zodiac sign.
- **Accepting** (`0x6dc735`) with the secondary aspiration as the primary one drops the secondary (`RemoveSecondaryAspiration`
  `0x549eb0`, which also has original callers at `0x7864ee` and `0x787650`).

Their grids and the picker `cTSWinProcSelectTurnOnOffDialog` are in the next section; `original_calls: []` for both dialogs.

**Folded bodies, never hooked, ours only in our tables:** jewelry `0x62d007` (slot 13, also in other dialogs), `0x1474b0`, `0x6d0869`,
`0x15e550`, `0x22e983`, `0x1f9910`, `0x418b80`, `0x300a0`; aspiration `0x1f9910`, `0x231570`, `0x22fa70`; box `0x1eeb80`, `0x149cf0`,
`0x149d00`, `0x148ba0`, and its `QueryInterface` `0x6dca26`, shared with `cTSWinProcChemistryThumbnail`.

**Library code, never hooked:** vectors `0x26b820`, `0x49a6a0`, `0x5f3dd7`, `0x5ef0cd`, `0x22ea36`, `0x22589e`,
`0x704a20` (`at`); lists `0x141d1c`, `0x1b2cb6`, `0x5dd37f`, `0x5a99b0` (clear), `0x5ed3a8`, `0x5ed424`, `0x5a93f0`, `0x579dd0` (the last four with the service allocator); trees `0x225b38`, `0x6cf9d5`,
`0x6cfa67`, `0x6cfa87`, `0x4801c0`, `0x1c029c`, `0x1c01a2`; `0x744992` (`unordered_map` clear).

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| jewelry +0xb4 `mFamilyJewelry` | `std::set` of keys, `0x20` B nodes | constructor (head), `Bind` | `OnGenMessage6` clears; destructor | CRT `new` |
| jewelry +0xec `mBins` | `std::list<uint32_t>` | constructor (head), `0x702348` | `0x702348` clears; destructor | CRT `new` |
| jewelry +0x78 `mProperties` | `cTSUIPropertyTable` | `OnGenMessage5` | `OnGenMessage6` clears; destructor | CRT `new` |

## The grids those dialogs open, and the album viewer (lane 261223zp, 2026-12-23)
Every own slot, constructor, destructor and helper that is not library code, `original_calls: []`. Hooks and status:
`cTSWinProcDeferredWidgets`; the two older album thumbnails keep their own groups. Tests: `tests/ui_overlay_thumbnails.cpp`,
`ui_winproc_jewelry_grid.cpp`, `ui_winproc_wants_catalog.cpp`, `ui_winproc_select_turn_on_off_dialog.cpp`,
`ui_album_thumbnails.cpp`, `ui_album_bins.cpp`, `ui_winproc_view_story_album.cpp`.

**`cTSWinProcJewelryGrid`** (ctor `0x700fc1`), **`cTSWinProcWantsCatalog`** (`0x7c0358`) and **`cTSWinProcSelectTurnOnOffDialog`**
(`0x75d3c7`): grids (`cTSWinProcGrid`) of a jewelry tab's pieces, of the wants an aspiration brings, and of the attractions to choose
from. Their thumbnails: `cTSWinProcJewelryThumbnail`, `cTSWinProcWantsCatalogThumbnail`, `cTSWinProcTurnOnOffDialogThumbnail`. The
picker runs its own modal window (`Run` `0x75d931`); an attraction already taken is shown and cannot be picked.

**`nTSUI::cTSWinProcViewStoryAlbum`** (`0x74` B; tables `0xde145c`, own face `0xde14c4` at +8, `cIGZMessageTarget2` `0xde14f4` at +0xc):
the storytelling album's window, made by the album manager and run modally (`Show` `0x6101cc`).
- **Three modes:** album (one entry, large), blog (the entries below each other), and adding snapshots. The first two are the
  album's own style; the third shows a bin of snapshots by page: all, the family's, the neighbourhood's, the others'.
- **Its four bins** are window procedures of controls in its script (`0xc7fe4bf`): two `cTSWinProcSnapshotBin` (`0x1a4` B, vtable `0xdf8f90`,
  the second with rows, ctor `0x762dd9`), `cTSWinProcAlbumShotsBin` (`0x1a4` B, `0xdf8d20`) and `cTSWinProcAlbumBlogBin` (`0x17c` B,
  `0xdf9124`). Bins, viewer and manager talk by messages: `0x0977cae0` a snapshot was picked, `0xcded0e1a` the album changed,
  `0x4cd707dd` the viewer closed.
- **Pictures are files:** `<kind letter>snapshot_<album id>_<number>.jpg` and `...thumbnail_...` in the album's directory
  (`src/ui/AlbumPictures.*`, `cAlbumManagerImages.*`). Adding another album's snapshot copies both files under this album's id
  (`AddToAlbum` `0x60e9fe`). Removing a shot deletes them when an older file elsewhere has the same number and kind, that is when they
  are such a copy (`RemoveShot` `0x60fb76`).
- **`nTSUI::cAlbumEntry`** (`0xfc` B, `0xde110c`): title, family name, time, date, the two file names and the text.
- **Original bugs kept:** deleting a snapshot deletes its thumbnail only, the snapshot is looked for with the directory twice
  (`0x60f21c`); on a later page of the bin the picked number is the cell's, so another picture is deleted (`0x764a61`); a bin asked to
  select a picture by name compares addresses and turns to its last page (`0x763ccd`).
- **Ours differs:** a snapshot thumbnail without its bitmap window answers false (the original faults, `0x763d74`); a bin without cells stays
  on its page (the original divides by zero, `0x763d18`, `0x761f6e`).

**Folded bodies, never hooked, ours only in our tables:** entry `0x148fb0`, `0x44cc60`, `0x142840`, `0x225280`, `0x4e4420`, `0x609960`,
`0x418be0`, `0x418bd0`, `0x60d700`, `0x255130`; bins `0x65ef9e`, `0x5da144`, `0x5db0a4`, `0x5da161`, `0x661f79`, `0x5da154`, `0x761da2`,
`0x149c60`, `0x145770`, `0x148ba0`, `0x46390`; viewer `0x47fc80`, `0x148ba0`, `0x6101c0`, `0x46390`, `0x60f295`; the others `0x704a40`, `0x660a04`,
`0x6d070f`, `0x5275b0`, `0x669e54`.

**Library code, never hooked:** `0x5a9480`, `0x1c03b7`, `0x1e6a40`, `0x144162`, `0x762bb7`, `0x762c31`, `0x762cb9`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| snapshot bin `mNames` | `std::vector` of counted strings | `Fill` `0x7633fd` | `Fill`, `Clear`, `OnGenMessage6`; destructor | CRT `new` |
| viewer +0x5c `mHeardMessages` | set of message ids | constructor | destructor | CRT `new` |
