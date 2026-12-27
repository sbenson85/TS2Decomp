# ui-game: inventory, shopping cart, rewards catalogs and business rewards

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on an inventory, a cart, a catalog or the talent badges.

## The inventory panel (lane 261223x, 2026-12-23)
What a sim carries, as the rewards panel shows it. Everything here is a real class with the compiler's vtables; sources
in `src/ui/`, tests in `tests/ui_inventory_panel.cpp` and `tests/ui_inventory_popup.cpp`.

| Class | Size | Vtables | What it is |
|---|---|---|---|
| `cTSWinProcGridThumbnail` | 0x14 | 0xddfc1c | a cell's procedure: its window, picture and button; abstract |
| `cTSWinProcGrid2` | 0x160 | 0xddfb34, 0xddfbf4, 0xddfc08 | a `cTSWinProcGrid` whose cells are such thumbnails; abstract |
| `cTSWinProcInventoryPanelBase` | 0x17c | 0xde6b28, 0xde6c14, 0xde6c28, 0xde6c3c | the grid of one person, and a catalogue of the panel; abstract |
| `cTSWinProcInventory` | 0x1b0 | 0xde6fec, 0xde7100, 0xde7114, 0xde7128 | the grid of their inventory |
| `cTSWinProcInventoryThumbnail` | 0x28 | 0xde7150 | a cell of it: shows one object |
| `cTSWinProcInventoryPopup` | 0x100 | 0xdfd098, 0xdfd114, 0xdfd16c | the callout: name, price, maker, description, picture |

- **Who makes them.** The game never makes a `cTSWinProcInventory` itself: it is the base of `cTSWinProcShoppingCart`
  (constructor 0x667c4e), whose constructor and destructor call ours. `cTSWinProcInventoryNew` (0x6702a0) derives from
  `cTSWinProcInventoryPanelBase` and makes the same callout. Both are ours since lane 261223zv ("The stacked inventory and the
  shopping cart"); the hooks of the bodies they inherit are still there. 0x668db0, 0x669dfb and 0x6690f3 are the shopping cart's own overrides (slots 67, 52, 63), and 0x66ea35 is
  `cTSWinProcInventoryNew`'s slot 57; none of them belongs to these classes.
- **Items.** `Open` lists the tokens of the person's inventory that are shown and neither hidden nor taken. An item's
  object is made when a cell first shows it (`LoadItem`): from the records the token names, or else anew from the token's
  kind, but never a sim. `ReleaseItems` deletes those objects again unless they are in the world by then, through the
  object's own tree `CT - Handle Delete For Personal Inventory` when it has one.
- **Out into the world and back.** `SetItemTaken` moves an item to a second pair of lists and marks its token; it comes
  back from there (`ReturnObject`, or `SetItemTaken` again) until the panel closes, when the marked tokens are purged.
  Any other object that is returned gets new records and a new token.
- **Item texts.** Two kinds of token have no name of their own (planned clothes, guid 0x1085f757, and 0x708f26ed): theirs
  is a text of the kind's `CTSS` 2000 with the number of clothes and the price filled in, by the token's properties.
- **Quirk (ORIGINAL-BUG).** `UpdateButtons` looks for the use button 0x100a in the expanded half too, where the ids start
  with 0x2000, so it is never found there.
- `showObjectPath`, a setting of the developers, adds the package an object comes from to the callout.
- **DEVIATION(init):** the constructors 0x667adf (the thumbnail's item, +0x1c) and 0x783d64 (the callout's least height,
  +0x98) leave a field unset; ours starts them with "no item" and 0.
- **Not hooked:** `QueryInterface` 0x75dc5b (verified in `src/rz/QueryInterfaces.cpp`); bodies folded with other classes,
  verified through our tables: 0x75dcbd, 0x66bbbb, 0x66e3d8, 0x66a380, 0x66ddeb, 0x660f2d (with status rows), and leaves of
  a few bytes (0x669e4e, 0x669d99, 0x229f50, 0x66aeb8, 0x6021f7, 0x6021ed). 0xb6def0 is `std::set::insert` of
  `cNotificationHelp1`'s ids, library code.
- **Containers:** all are `std::vector` of counted references with the CRT's allocator. `mTokens` and `mObjects` (one entry
  each per item): filled by `AppendItem` and the ways back, emptied by `ReleaseItems`; `mTakenTokens` and `mTakenObjects`:
  filled by `SetItemTaken`, emptied by `ClearTakenItems`. The destructor empties all four.
- **Fixture:** `tests/ui_inventory_fx.h`, on top of `ui_vacation_dialogs_fx.h`: a sim with an inventory of real tokens, kinds
  of objects, products and pictures; `tests/ui_inventory_routes.h` runs a scenario on the original's object, on ours, and
  on ours through the hook rows.

## The stacked inventory and the shopping cart (lane 261223zv, 2026-12-23)
The other two grids of the rewards panel, on the bases of "The inventory panel", with everything they are made of. Real
classes with the compiler's vtables, `original_calls: []`; group `cTSWinProcInventoryNewShoppingCart`, tests
`tests/ui_inventory_new_shopping_cart_*.cpp`.

| Class | Size | Vtables | What it is |
|---|---|---|---|
| `cTSWinProcInventoryNew` | 0x198 | 0xde73bc, 0xde74ac, 0xde74c0, 0xde74d4 | what a sim carries, things of a kind in one cell |
| `cTSWinProcShoppingCart` | 0x1c0 | 0xde7240, 0xde736c, 0xde7380, 0xde7394 | what a sim has put into the cart; a `cTSWinProcInventory` |
| `cTSWinProcInventoryThumbnailNew` | 0x28 | 0xde74fc | a cell of the first: picture and number |
| `cTSWinProcObjectThumbnail2` | 0x20 | 0xdfce6c | its base: a cell that shows an object or a person |
| `cTSWinProcStackableInventoryPopup` | 0x110 | 0xdfd1a4, 0xdfd22c | the callout of a stack, with a grid to pick one from |
| `cTSWinProcInventoryGrid` | 0x174 | 0xe01acc, 0xe01b8c, 0xe01ba0 | that grid, also of the game's food dialogs |
| `cTSInventoryManager` (`src/ts/`) | 0x18 | 0xdd878c | the objects behind an inventory's tokens |
| `InventoryGroup`, `InventoryGroups` | 0x10 | none | the tokens of a stack, and all the stacks |

- **Who makes them.** `cTSWinProcPanelRewards` alone makes the two grids (0x66799a, 0x667c4e); it also calls `SetOpen`
  (0x66d76a) and `PutObject` (0x6688b7). `cTSWinProcObjectGrid`, the food dialogs and
  `cTSLuaInventory` (0x56a530) still use the thumbnail, the small grid and the manager, so what they call is hooked; the
  rest is in effect through its callers.
- **Stacks.** A token's stack is the first whose own first token has the same guid (0xc25450). The cell shows the object of
  the token on top; the callout of a stack lists them all, and picking one there makes it the selected object.
- **The manager** makes an object when it is first asked for: from the token's records, or else anew from its kind, never a
  sim. `Reset` purges the tokens taken out and deletes the objects that are not in the world, through their own tree
  `CT - Handle Delete For Personal Inventory` when they have one (Param 0 the sim's row, Param 1 the token's place, from 1).
- **The cart's items** are tokens of the lot's inventory (`GetInventory`, 0x669dfb) with flag 8, whose first property is the
  sim's row. The use button takes one out; `Undo` and `Redo` walk through what was taken while the grid is open. What stays
  out is deleted by `ClearTakenItems` (0x668db0); the object's tree `CT - User Removed Item From Shopping Cart` is
  told first, with the token's eight properties.
- **ORIGINAL-BUG:** the cart's `UpdateButtons` looks for the button 0x100a in the expanded half too (0x66ebc1), as its base does;
  `cTSWinProcInventoryNew` knows the right id there, 0x200a.
- **DEVIATION:** the callout's +0x94 and +0x98 start as 0 (init); an index just past the stack's last item, which 0x7852cf
  lets through, selects nothing (ub-fix). Nothing sets the callout's product (+0xb0): ours cannot describe one.
- **Not `cITSShoppingCart`:** that interface (`src/ui/cITSShoppingCart.h`) is the cart of clothes and catalogue products,
  implemented by `cTSShoppingCart` and `cTSOCLShoppingCart`; no class here has it.
- **Library code, never hooked:** 0xc255a0, 0xc257b0, 0x667464, 0x66eca7 and 0xc25850 (the vector of groups), 0x7c8475, 0x784eb9,
  0x784d3b, 0x66767d. The manager's 0x5b3d40 and 0x5b4100 only look like it: they hold an inlined map and string.
- **Folded, never hooked:** 0x7c818e (also `cTSWinProcObjectGrid`'s slot 46), 0x4043a0, 0x66ddeb, 0x16db20.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Manager +0xc | `std::map` of counted objects by token | `LoadObject`, `StoreObject` | `Reset`, destructor | CRT `new` |
| Groups +0x4, group +0x4 | `std::vector` | `Add`, `TryAdd` | `Reset`, `Clear`, `Remove`, destructor | CRT `new` |
| Small grid +0x164 | `std::vector` of tokens | `LoadInventory`, `AddToken` | `OnGenMessage6`, `ResetAndRefresh`, destructor | CRT `new` |
| Cart +0x1b4 | `std::vector` of object ids | `OnGridCommand` | `ClearHistory`, destructor | CRT `new` |

## The rewards catalogs (lane 261223zw, 2026-12-23)
The two grids of the rewards panel from which the player takes a reward, and the callout of the wants and fears panel.
Real classes with the compiler's vtables; sources in `src/ui/`, tests in `tests/ui_winproc_rewards_catalogs.cpp` and
`tests/ui_winproc_want_info_popup.cpp`.

| Class | Size | Vtables | What it is |
|---|---|---|---|
| `cTSWinProcCareerRewardsCatalog` | 0x184 | 0xde6e28, 0xde6ee4, 0xde6ef8, 0xde6f0c | the grid of the career rewards |
| `cTSWinProcAspirationRewardsCatalog` | 0x184 | 0xde6c64, 0xde6d20, 0xde6d34, 0xde6d48 | the grid of the aspiration rewards, with the Sim's points |
| `cTSWinProcCareerRewardThumbnail` | 0x2c | 0xde6f5c, 0xde6fc4 | a cell: picture, name, the career's icon |
| `cTSWinProcAspirationRewardThumbnail` | 0x28 | 0xde6d98, 0xde6e00 | a cell: picture and price |
| `cTSWinProcWantInfoPopup` | 0xc0 | 0xde68c0, 0xde6940, 0xde6998 | the callout that describes one want or fear |

- **Who makes them.** `cTSWinProcPanelRewards` (0x66f27d) makes both catalogs, `cTSWinProcPanelWantsAndFears` (0x6652be) the
  callout, each catalog its own thumbnails (slot 28, `CreateCell`). So only the three constructors are hooked, and the three
  helpers other code calls (0x777f56, 0x777f79, 0x778103); every other body is reached through our tables only.
- **What is listed.** Every object of the build and buy catalogue whose definition carries the catalogue sort 0x400
  (aspiration) or 0x800 (career) in field 0x28 (`src/ui/RewardProducts.h`), read once when the grid is first laid out.
- **What can be had.** An aspiration reward for a price up to the Sim's points (`cITSWantSimulator` slot 15); a career reward
  while the Sim's inventory has an entry of the kind 7 for it. One that can't be had is gray, with a mask of its own.
- **A click** goes from the thumbnail to its catalog with the indices of product and cell; the catalog presses that cell's
  button, shows the product's callout after 500 ms and tells the panel with the inventory's command `kCommandItemSelected`.
- **Lifetime benefits.** Two buttons of the aspiration catalog (0xe0000000 with benefits left to choose, 0xe0000001 without)
  open `cTSWinProcLTARewards`; both are enabled only for a Sim of the family being played, with the option bit 0x2000.
- **The want's callout** keeps the distances its texts have in the script while they grow, adds a line each for the aspiration
  points and the influence, and with `Boundless Influence` the factor of the Sim's own tuning (0x156, constant 15).
- **Original calls:** none left. Both the product's callout ("The product description") and the lifetime benefits dialog
  ("The lifetime aspiration benefits") are now ours.
- **DEVIATION(init):** 0x667815 and 0x66772b (the thumbnails' two indices) and 0x662a86 (the callout's six measures) leave
  fields unset; ours start at 0.
- **Not hooked:** bodies folded with other classes, verified through our tables: 0x66dcac, 0x669e54, 0x46de50 (with status
  rows), and leaves of a few bytes. 0xb6def0 is `std::set::insert` of the notification ids, library code.

## Business rewards and talent badges (lane 261223zx, 2026-12-23)
`cTSWinProcBusinessRewards` (0xf8 bytes, vtables `0xdfc57c`, +8 `0xdfc5f4`) with `cTSWinProcBusinessRewardPopup` (0xd8 bytes,
`0xdfc608`, +8 `0xdfc688`), and `cTSWinProcBadgeGrid` (0x174 bytes, `0xdfc774`, +8 `0xdfc830`, +0xc `0xdfc844`, +0x160
`0xdfc858`) with its cell `cTSWinProcBadgeThumbnail` (0x24 bytes, `0xdfc96c`, +8 `0xdfc9d4`) and `cTSWinProcBadgePopup`
(0xd8 bytes, `0xdfc878`, +8 `0xdfc8f8`): every slot, constructor, destructor and helper. Sources in `src/ui/` under those
names; the thumbnail and the badges' helpers are in `cTSWinProcBadgeGrid`. The job panel makes the rewards dialog and a
badge grid; other dialogs make them too.
- **Rewards** come in tracks. An object (`0x50728f08`) has them: its constants `0x1000` list the id of each track's constants,
  which list the track's reward indices; its texts `0x93` are `title|description`, and it has a picture for each index.
  Lua's `gRewardNames` names each index.
- **What a Sim owns** is in table 1 of their data: a flag under each reward's name, and `Reward Points`. A track is owned up to
  its last reward that is there. A click changes only `mChosen` and `mPoints`; taking a reward back takes back those after it.
  `AcceptRewards` writes the flags and points, and runs `CT - Business Rewards Callback` on the controller object for each.
- **Panels:** one script for each reward, the track's last on top. A panel's window has the id `track << 16 | reward`, its
  button the same with `0x10000000`, which is how the clicks and the pointer's messages say what they are about.
- **Badges:** `cITSBadge` is an object's GUID and a level (0 to 3). `SetBadges` keeps the page if the badges are the same. A cell
  posts command `0x108d4a6f` to the grid with the badge and the window clicked, for which the grid shows its popup.
- **The badge list's block** is the allocator service's (`0x77f11f`, `0x60d915`), so callers must fill a `BadgeList`, not a plain
  `std::vector`.
- **ORIGINAL-BUG** (kept): `0x77d1ca` compares the mask's height with the icon's where it means the picture's.
- **DEVIATION(ub-fix):** `0x77dafa` measures a reward's picture that may be null, `0x77caa4` runs the script on a controller that
  may be null, `0x77eb29` hides an icon that may be null. Ours checks first.
- **Folded bodies, never hooked, ours only in our tables:** `0x77e0df` (also of the lifetime aspiration rewards), `0x70eb5f`,
  `0x70d571` and `0x77e8f5` (other popups), `0x669e54`, `0x5db0a4` and `0x607543` (other grids), `0x5d6cc9`, `0x149cf0`,
  `0x147a30`.
- **STL, not reimplemented:** `0x77c3e6`, `0x77c4b8`, `0x77c58c`, `0x77e095`, `0x77e1fb`, `0x77e293`, `0x77e5a9`, `0x77f11f`.
- **A second copy of `FindControllerObject`** (`0x6f274e`) is at `0x54aaf0`; still the original's.
- **Fixture:** `tests/ui_winproc_business_rewards_fx.h`, on top of `tests/ui_vacation_dialogs_fx.h`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Rewards +0x70, +0x90, +0xb8, +0xd8 | `std::unordered_map` by track or reward index | constructor, `LoadRewards` | destructor (+0xb8 also `OnGenMessage6`) | CRT `new` |
| Grid +0x164, badges | `std::vector` of counted badges | `SetBadges` | `Clear`, destructor | allocator service |

## The material catalog (lane 261224i, 2026-12-24)
The grid from which the player picks one of an object's materials (recolours), in the design dialogs and in the catalogue's
callout. Real classes with the compiler's vtables; tests in `tests/ui_winproc_material_catalog.cpp`.

| Class | Size | Vtables | What it is |
|---|---|---|---|
| `cTSWinProcMaterialCatalog` | 0x188 | 0xe00e20, 0xe00edc, 0xe00ef0, 0xe00f04 | the grid (`cTSWinProcGrid`), 1 row of 5 unless `SetSize` says otherwise |
| `cTSWinProcMaterialThumbnail` | 0x20 | 0xe00f64, 0xe00fcc | a cell: a button with the object's picture in the material, and a mark on custom content |

- **Who makes them.** The catalog: three dialogs (0x6eb783, 0x7b9691, 0x7c77d3) and the product's callout. The thumbnail: only
  the catalog (0x7c233d). Neither has a COM factory. So only the catalog's constructor is hooked.
- **What is listed.** The entries of `cTSMaterialCatalog` for a model's name and a subset, or for the object's guid when the
  model has no name, whose subset is the one asked for (upper and lower case alike). Bit 2 of a material's state flags keeps it
  out. For an object whose definition has bit 1 in field 0x66 the materials with state bit 1 are taken; when there are none, or
  for other objects, those without it.
- **Custom content.** With the setting `allowCustomContent` off, registered custom materials are left out. The selected one can
  be removed with the button 10, unless it came in the object's own package; one that an object in the game wears gets a notice
  instead. A removal clears the undo history and tells the owner (message 0x6ddac4a9).
- **Who is told.** The window that is the user data of the grid's window: command 0xec58ba86 when the selection changes,
  0x0fb2d407 when a stored picture was thrown away (a button's news with Ctrl held).
- **`AcquireCustomContentSupport` (0x74f804)** gets the custom content service for these classes and others; hooked.
- **Folded, never hooked:** 0x6e10d0 (slot 6), 0x77f9e3 (slot 25), 0x661f79, 0x5da154, 0x6e067c (catalog); 0x145770, 0x20daf0,
  0x149d00 (thumbnail). Verified through our tables.
- **DEVIATION(init):** the catalog's selection (+0x16c) and in-use flag (+0x170), and the thumbnail's index (+0x1c), start set.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Catalog +0x174 | `std::vector` of materials | `SetMaterials` | `SetMaterials`, `ForgetRemoved`, `OnGenMessage6`, destructor | CRT `new` |

## The collections catalog (lane 261224zg, 2026-12-24)
The grid of the player's collections in the build and buy panels, the spell book, the Sim editor's panels and the dialog that
picks a collection. Real classes with the compiler's vtables, `original_calls: []`; tests in
`tests/ui_winproc_collections_catalog.cpp`, hooks and status in the group `cTSWinProcCollectionsCatalog`.

| Class | Size | Vtables | What it is |
|---|---|---|---|
| `cTSWinProcCollectionsCatalog` | 0x1a4 | 0xdfbe8c, 0xdfbf4c, 0xdfbf60, 0xdfbf74, 0xdfbfc4 | the grid (`cTSWinProcGrid2`), 2 rows of 3 unless `SetGridSize` says otherwise |
| `cTSWinProcCollectionThumbnail` | 0x24 | 0xe02920 | a cell: one collection, with the button of its kind |

- **Who makes them.** The catalog has no COM factory: 0x636da8, 0x63cbbe, 0x75855e and 0x7bb9f5 make it with `new`, so its
  constructor is hooked. `cTSWinProcCollectionsGrid`, still the game's, makes the thumbnail (0x7d94e5) and fills it (0x7d96bc), so
  the thumbnail's constructor and `SetCollection` (0x7d4392) are hooked too.
- **What is listed.** The bins of the wanted kinds (`SetTypeMask`); hidden ones only after `SetShowsHidden`. While its window can be
  seen, the grid lists them again when the collections support says that one was made or deleted.
- **An item** (`SetItem`): collections that have it already can't be picked, and `SelectFirstWithoutItem` takes the first one
  without it. This is how something is added to a collection.
- **Buttons of the script:** 0xf001 new, 0xf002 delete, 0xf003 sort, 0xf004 edit.
- **Who is told.** The parent of the grid's window: command 0x2cb0dc32 when the selection changes.
- **Names.** `nTSCASCore::GetCollectionName` (0xb60b80, `src/cas/CollectionNames.cpp`), hooked: the text in the current language from
  the collection's own string set.
- **UNKNOWN:** what the bin flags 0x5 (0x777667) say.
- **Folded, never hooked:** the small slots named in the headers. Verified through our tables.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Catalog +0x168 | `BinList` of counted bins | `Refresh` | `Refresh`, `OnGenMessage6`, destructor | see `cas/cTSBinCatalog.h` |
| Catalog +0x19c | `MessageIdSet` | constructor | destructor | CRT `new` |

## The build and buy catalogue (lane 261225d, 2026-12-25)
The grid of products in the panels of the build and buy modes and of the neighbourhood's decorations. Real classes with the
compiler's vtables, `original_calls: []`; tests in `tests/ui_winproc_catalog.cpp` (the grid) and `ui_winproc_catalog_fill.cpp`
(what it lists), their world in `ui_winproc_catalog_fx.h`; hooks and status in the group `cTSWinProcCatalog`.

| Class | Size | Vtables | What it is |
|---|---|---|---|
| `cTSWinProcCatalog` | 0x19c | 0xdf7438, 0xdf74f4, 0xdf7508, 0xdf751c, 0xdf7580 | the grid: a `cTSWinProcGrid` with the face `cITSWinProcCatalog` (0x8bd6135c) |
| `cTSWinProcCatalogThumbnail` | 0x44 | 0xe023d0 | a cell: the product's picture in a frame, its price in the tooltip |

- **Who makes them.** Neither has a COM factory. 0x5dc8dc, 0x636da8 and 0x63cbbe make the grid with `new`, 0x7d8cde a thumbnail
  (and 0x7d8d5b gives it its product), so the constructors and `SetProduct` are hooked.
- **What is listed** (`cTSWinProcCatalogFill.size.cpp`). `ShowKind` takes a `CatalogKind`: a build subsort of the objects, or
  products that aren't objects (walls, patterns by their subsort's name, roofs by type, decks, tools). The other four take bits
  of the object definition's fields, named `catalog_field` in `ui/CatalogProducts.h`: function, build, room and community sort.
  Products that are invisible or deprecated never show; custom content (`SortsFirst`) is left out without the setting
  `allowCustomContent`.
- **An object is offered** (`IsOffered`, 0x7525e6) unless its field 0x69 excludes the lot's type, or field 0x10 wants it in the
  lot's or the neighbourhood's inventory and it isn't there.
- **The `Has...` questions** differ from the lists in places: `HasBuildSort` doesn't ask whether the object is offered, and
  `HasKind` only knows the kinds of wall pattern.
- **A collection** (`ShowCollection`) lists the products of its items; the buttons 0xa and 0x3001 of the script take the
  selected product out and open the sort dialog. The button 0x8003 uninstalls a custom product, but never the last roof pattern.
- **Prices.** `CanAfford` (0x54c470): the family's funds against the price after the lot's modifiers, or in a business
  (`UsesBusinessPrices`, 0x54d7e0) its price for the business. The frames of a cell say unaffordable, normal, selected and under
  the mouse; a business has its own frame, and one for what it can't buy (field 0x3c, bit 0).
- **Who is told.** The window in the user data of the grid's window: 0x0977cae0 a product was selected, 0xed634ed1 the
  collection changed, 0x8c73179e the size did.
- **It hears** 0x5ab4fe71 (funds; old message server), 0xb3 (a lot was loaded), 0x8ca29b6b (turn the page) and 0x0e010cbe (the
  setting for custom content).
- **UNKNOWN:** the thumbnail's +0x40.
- **DEVIATION(init):** the thumbnail's +0x30 starts as false.
- **Folded or library, never hooked:** 0x5da144 (slot 25), 0x5db0a4, 0x661f79, 0x5da154, 0x1489f0; 0x6021ed, 0x6021f7;
  0x74f771, 0x74f78d, 0x38ccf0, 0x6d5be5. The copy of a counted product, 0x5dd982, is hooked to `cRZAutoRefCount`'s, and
  0xb6def0 is `cNotificationHelp1`'s, not this family's.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Catalog +0x16c | `std::vector` of counted products | `AddProduct`, `ShowCollection` | `Clear`, every `Show...`, `OnGenMessage6`, destructor | CRT `new` |
| Catalog +0x184 | `MessageIdSet` | constructor | destructor | CRT `new` |
| Catalog +0x18c | counted popup | first use | `OnGenMessage6`, destructor | CRT `new` |

## The buy mode's panel (lane 261225u, 2026-12-25)
The part of the control panel with the objects for sale. A real class with the compiler's vtables, `original_calls: []`;
tests in `tests/ui_winproc_buy_panel.cpp` (what it is told, the tools) and `ui_winproc_buy_panel_sorts.cpp` (tabs and pages),
their world in `ui_winproc_buy_panel_fx.h`; hooks and status in the group `cTSWinProcBuyPanel`.

| Class | Size | Vtables | What it is |
|---|---|---|---|
| `cTSWinProcBuyPanel` | 0xa0 | 0xde4e5c, 0xde4ec4, 0xde4f08, 0xde4f18 | a `cTSWinProcUCPSubPanel` with the face `cITSWinProcBuyPanel` (0x37d98e44) |

- **Who makes it.** Its COM factory 0x6397ff. When attached it makes the catalogue's grid (on the script's window 0x898f42cd)
  and the collections' (on 0xe00), and lets both go when detached. The sorts and the tab last chosen are kept in the control panel's
  state (`cITSUCPState`, keys 0xcdb065b1 to 0xcdb065bf).
- **Tabs** (`SelectTab`): by function (0xa000), by room (0xc000), collections (0xe000), community sorts (0xf000). A home has the
  second, a community lot or hotel the last; a business has no collections. `dormSpecificToolsDisabled` turns off the eyedropper,
  the sledgehammer and the collections. The game also reads two settings of apartments there and uses neither.
- **Pages.** All but the collections have a page to pick a sort from, then one to narrow it down. The tables at the top of
  `cTSWinProcBuyPanelSorts.size.cpp` say which button stands for which sort. A sort with nothing to show falls back to none.
- **The background** has a start for each tab, a strip that is stretched to where the page ends, and a cap; there is a second
  set for the view as a business. `Layout` ends the panel where the catalogue does.
- **Tools** (`SelectTool`): place 0x492def1c (fireplaces 0x2b607fe7, elevators 0xf02c1336), eyedropper 0x4c4dc78f, sledgehammer
  0x7117f903, design 0xec606749, put up for sale 0xf07476b1. They go to the toolbar with the object's guid or an argument.
- **It hears** the shortcuts of the tools and cameras, 0x98 (what can be undone changed) and 0xac4dffc4 (a tool was chosen
  elsewhere): the object that the eyedropper took is looked up in the catalogue and selected, and its materials are told to the
  product's description (0xcc5b52e5).
- **ORIGINAL-BUG** (kept): 0x63b1fd updates the buttons of the subsort as if it were a sort; 0x63bbc6 puts the business's strip
  after the usual start, and reads that start unchecked; 0x63a7de uses the rooms' starts for the community tab; `Layout`
  (0x639b6a) puts the business's cap at the top of its strip. The tip about paintings (0x63b215) comes with the first subsort of
  any sort.
- **DEVIATION(init):** 0x6381cd leaves +0x9c unset. **DEVIATION(ub-fix):** 0x63b215 runs the tip on a controller object that may
  be null.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| +0x20 `mMessageIds` | `MessageIdSet` | constructor | destructor | CRT `new` |

## The build panel (lane 261225t, 2026-12-25)
The control panel's page for the build mode. `cTSWinProcBuildPanel` (0xb0 bytes; 0xde4d5c, 0xde4dc4 at +8, 0xde4e08 at +0x14,
0xde4e18 at +0x18; COM factory 0x6333a1) is a real class with the compiler's vtables on all four faces, `original_calls: []`.
Sources: `src/ui/cTSWinProcBuildPanel.size.cpp` (life, messages, commands, the roof angle) and
`cTSWinProcBuildPanelModes.size.cpp` (pages, categories, tools); tests in `tests/ui_winproc_build_panel.cpp`, in the world of
the catalogue's tests; hooks and status in the group `cTSWinProcBuildPanel`.

- **What is shown.** Two pages: the tools (a menu of 12 categories, each with buttons for its kinds of product, table
  `kCategories` and `kKindButtons`) and the player's collections. Beside either is a `cTSWinProcCatalog`. The panel remembers the
  last kind of each category; the control panel's state (`cITSUCPState`, keys 0x8db06c61 to 0x8db06c6f) keeps them for the next.
- **What can be picked.** `SelectProduct` (0x634291) gives the main toolbar the user tool for a product: the class id of the tool
  (`cTSWinProcBuildPanel::kObjectTool` and so on) and a `cRZVariant` with a guid, an id or a pattern's name. Some kinds have a tool
  without a product (`kToolsOfKinds`): select, eyedropper, sledgehammer, design, for sale, stairs' railing, roof angle, flatten.
- **What is taken away.** The settings `dormSpecificToolsDisabled`, `aptSubLotSpecificToolsDisabled` and
  `aptBaseLotSpecificToolsDisabled` disable buttons; the business view (`SeasonView` 2) hides the kinds of `IsHiddenInBusinessView`.
- **It hears** 0x98 (undo changed), 0xac4dffc4 (a tool wants to be picked: data 1 its class, data 2 the guid of the object or the id
  of anything else, the unknown the object that was pointed at) and eight keys that stand for its buttons. For an object with
  materials it posts the product description's message 0xcc5b52e5.
- **Flattening the lot** asks first; every answer but 0x53018149 flattens.
- **The user tool 0x8b71a04c** is `cTSUserToolWater`, the water brush (`CatalogKind::Water`).
- **The roof angle's** slider and text (15 to 75 degrees) are made by the panel, not by the script; the text takes digits only.
- **ORIGINAL-BUG:** 0x634fc3 places the business view's middle beside the other view's start; 0x63341c reads the view again and
  never returns to the one from before the roof tool; 0x632d7a skips the character after one it takes out of the angle's text.
- **UNKNOWN:** +0xa4 (0x3e, never read here), flag 4 of the slider's window, which shapes the automatic roofs' numbers are, and why
  the fifth roof is the first choice.
- **DEVIATION(init):** +0x1c and +0x70 have a value from the start; the original sets them before anything reads them.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| Panel +0x20 | `MessageIdSet` | constructor | destructor | CRT `new` |
| Panel +0x3c, +0x40 | the counted grids | `OnGenMessage5` | `OnGenMessage6`, destructor | CRT `new` |

## The product description (lane 261224i, 2026-12-24)
`cTSWinProcProductDescriptionPopup` (0x3a8 bytes; 0xdfcf28, 0xdfcfa8, 0xdfd000), the callout beside the build and buy
catalogues, the rewards catalogs and the item picker, script 0x49064815 for the rewards. A real class with the compiler's
vtables; tests in `tests/ui_winproc_product_description_popup.cpp`.

- **Who makes it.** Our two rewards catalogs, and the original's 0x6cba81 and 0x7522c6, for which the constructor is hooked.
- **Filling** (`OnBeforeShow`, 0x7818d9): name, description, packs, ratings, materials and path stand below each other; the
  window grows with them, but is never lower than its script made it.
- **The price** is the product's, or the one set with `SetPrice`, or in a business the product's times the lot's price factor
  (`PriceForLotBusiness`, 0x54ccb0; at least 1); then the family's lot modifiers. A career reward shows none. Without a
  window for the price it follows the name.
- **The ratings** are the 23 catalogue flags of the object's selector, each with a text of table 0xa0 (6 and 7: table 0x82).
- **The materials.** Which parts can be recoloured only an object in the world knows, so the callout makes one and deletes it
  again. Each part with materials gets one of two material catalogs. A new selection redraws the picture and posts the message
  0xcc5b52e5 with the materials.
- **The collection button** (0x7000) opens the dialog that asks for a collection, while the callout stays open. It stands beside
  the materials, or below the description, where the window grows when there is no room.
- **For developers:** the settings `showCatalogEPFlags` (the packs that have the object, field 0xd2) and `showObjectPath`.
- **A fireplace product** names the object that stands for it (interface 0x4b5f3733, slot 7).
- **DEVIATION(init):** +0x98, +0x9c and +0xa1 start as 0. **DEVIATION(domain):** 0x54ccb0 rounds with a float trick that is off
  from 2^22 on; ours rounds right.
- **Folded, never hooked:** 0x24bde0 (slot 25), 0x5d723b, 0x1520c0. Verified through our tables.
| Rewards +0x3c, Grid +0x170, popups | counted popup | first use | `OnGenMessage6` | CRT `new` |
