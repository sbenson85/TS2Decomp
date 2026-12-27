# ui-game: thumbnails and the album manager

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on `cTSUIThumbnailService`, a `cTSUIThumbnailFactory*` class, `nTSUI::cAlbumManager`,
`nTSUI::cAlbum`, the camera's viewfinder, the album upload dialog or the photo album dialogs.

## `cTSUIThumbnailService` (lanes 261222zm and 261222zv, 2026-12-22)
`src/ui/cTSUIThumbnailService*.{h,cpp}` (0x84 bytes; vtables `0xdf3838` at +0, `0xdf3858` at +8, `0xdf395c` at +12, `0xdf3970`
at +16). The service that makes, stores and caches the UI's pictures of sims, families, portals, objects, catalogue products,
lots and neighbourhoods. 93 functions, `original_calls: []`; the class is complete, with compiler vtables on all four faces
(`tests/vt_pairs.cpp`).
- **Files:** `cTSUIThumbnailService.cpp` (construction, cache, slots 3-39), `...Products.cpp` (40-42), `...Keys.cpp` (43-63),
  `...Packages.cpp` (`DoMessage`, `Import`, the packages), `...KeyFilter.h`, `...Internal.h` (shared helpers).
- **A picture's key** is a resource key: type (sim head `0x6c27daef`, shadow, family, object), group (the neighbourhood's for
  sims and families, `0x6c2a22c3` for objects, `0x6c59e3ea` for recoloured ones), instance and resource id. It is looked for
  without the resource id first, then in full.
- **`LoadThumbnail` (`0x72a65b`)** reads the stored picture through the type's factory, else has the factory render it and
  writes it back when the key's file is of kind 1. `loadFlags` 1 with `renderAnew` (slot 17) neither reads nor writes.
- **Cache:** a list of scaled pictures, the last used first, limited to 2,000,000 bytes (`AddCached` `0x72596f`).
- **An object picture's id (`0x727fd8`)** is the CRC32 of the package's group in decimal, the model name and each recolour's
  subset and name. The model name comes from the behaviour's string table `0x85`; `embedded` means there is nothing to render.
- **Factories:** 18, registered by `Init` (`0x72ad5e`) and removed by `Shutdown` (`0x72c718`); they share one context object
  (+0x14) that tells them what to render.
- **Catalogue products (slots 40-42):** the product is asked for one interface after another; the first it has names the
  picture's type and id. The three slots ask in different orders and know different kinds. Ids are 64 bits: the low word is
  the key's instance, the high word its resource (a name gives a CRC32 and a CRC24).
- **Packages:** each neighbourhood has `<prefix>_SimThumbnails` and `<prefix>_FamilyThumbnails`; the game-wide ones come from
  the application options `0xcc2a2628` (objects), `0x0c30cf23` (products), `0x6c59eae5` (recoloured), `0x0c7e9981` (default)
  and `0x4d5340e0` (neighbourhood objects). `AdoptPackage` (`0x72c0fd`) opens one and moves the pictures stored under an old
  group or the group of its name to the group the package has.
- **Messages (`0x725cb2`):** `0xc3` / `0xc4` add and remove a neighbourhood by prefix (removal deletes its directory), `0xc6`
  drops one neighbourhood's picture, `0xcd` adopts the game-wide packages, `0x2bea2063` and `0x2f90ce2e` drop all the
  neighbourhoods' pictures. UNKNOWN: who sends `0x2f90ce2e`.
- **Import (`0x72bb88`)** copies an imported neighbourhood's family pictures under the ids its context maps the families to.
- **Lot pictures** are images `0x856ddbac` in the lot's group. `EncodeLotPicture` (`0x726d2a`) builds instances
  `0x35ca<high><number, flags>`; `GetLotThumbnail` (`0x726c81`) tries that form, then `<high 3..0><low 2..0>`, then `0x6cd888ed`,
  the one `StoreLotThumbnail` writes. Images of empty lots are `0xccc9af<width><depth>` in group `0x499db772`.
- **Neighbourhood pictures (`0x726dc2`)** are image files (bmp, tga, png, jpg) next to the neighbourhood's package and of its
  name, read through a directory segment that is registered only for the load, and kept by neighbourhood number.
- **Key filter:** `cTSPersistResourceKeyFilterByGroups` (vtable `0xdf39b0`) accepts the keys of a set of groups.
- **Never hooked (folded or tiny):** +8 slots 4 `0x72c497` (10 bytes, sets +0x80; shared with other classes) and 5 `0x7263e4`
  (4 bytes, reads it), +16 slots 3 and 4 `0x18a7a0`, and the AddRef and Release bodies and thunks of every face. Our own
  vtables hold our versions.
- **Original bugs kept (`ORIGINAL-BUG:`):** `0x725a29` and `0x72b860` drop pictures without reducing the cached-byte count;
  `0x72a2c4` ignores the portal picture it just fetched; `0x72a388` ignores its cache and shrink flags; `0x729a3e` leaves the
  shadow's offsets out of the cache key, and leaves a buffer locked when its second lock fails;
  `0x728d95` knows no awnings and asks for a stored picture of every deck; `0x726b27` never shows the picture of an empty lot;
  `0x72ac5a` ignores the resource id it is given.
- **Mods:** TS2-Extender's gendered thumbnails patch the `loadFlags` operand at `0x72982a`, inside slot 17 (`0x72979e`); with
  our hook that patch has no effect.
- **Library code (never hooked):** `0x141c15`, `0x7253d0`, `0x725400`, `0x725490` (finds), `0x72cb55`, `0x725360` (erases),
  `0x7251f1` (list emplace), `0x2184e3` (`try_emplace`), `0x20fadb`, `0x72cadc`, `0x72caf5`, `0x72cb39`, `0x72cb1b`,
  `0x217ec1`, `0x7253b0`, `0x218c52`, `0x21455d` (clears, tidies and node destruction). `0x725865` is the neighbourhood map's
  comparator (`NeighborhoodPrefixLess`, case-insensitive), called only from `0x725490`; not hooked.
- **Containers:**

  | Member | Type | Allocated | Emptied / freed | Allocator |
  | --- | --- | --- | --- | --- |
  | +0x18 `mMessageIds` | `std::set<uint32_t>` | constructor | destructor | CRT `new` |
  | +0x20 `mCache` | `std::list` of key and counted picture | `AddCached` | `ClearCache`, `ForgetThumbnail`, `Shutdown` | CRT `new` |
  | +0x30, +0x38 neighbourhood groups | `std::map<cRZString, uint32_t>` | `DoMessage` (`0xc3`) | `DoMessage` (`0xc4`); `Shutdown` clears; destructor | CRT `new` |
  | +0x40 `mNeighborhoodImages` | `std::map` of number and counted picture | `GetNeighborhoodThumbnail` | `DoMessage`; `Shutdown` clears; destructor | CRT `new` |
  | +0x4c `mFactories` | `std::unordered_map` of counted factories | `RegisterFactory` | `UnregisterFactory`; destructor | CRT `new` |

## The thumbnail factories' base classes (lane 261222zz, 2026-12-22)
`src/ui/cTSUIThumbnailFactory.{h,cpp}` (0x18 bytes; vtables `0xe02254` at +0, `0xe02288` at +16),
`src/ui/cTSUIThumbnailFactorySceneBased.{h,cpp}` (0x70 bytes; `0xe022d4`, `0xe02364`) and
`src/ui/ThumbnailRecordIO.{h,cpp}` (how a picture is stored). 38 functions, `original_calls: []`. All concrete
scene-based factories are ours (the ten build catalogue factories, the four object/deck/CANH/photo booth factories,
sim head/shadow, Create-a-Sim, and family pictures, in the next five sections). Both classes are abstract: `Render`
(+16 slot 9) and `AddSubject` (slot 12)
are pure.
- **A factory has two faces:** a persist resource factory that loads and stores finished pictures as image resources
  (`CreateInstance` `0x7cab15`, `WriteRecord` `0x7cacd5`), and `cITSUIThumbnailFactory`, which makes them.
- **`Render` (`0x7cbf2e`)** is `SetUpScene`, `AddSubject` (the subclass's), `RenderFrame`, `RemoveSubject`, `CleanUpScene`.
  A scene lives for one picture only.
- **The picture** is drawn into the post effects' render target, the texture `@@PostEffectsTexture@@`; without it there
  are no thumbnails. A size the context leaves at 0 is 128, and a larger one than the target shrinks to fit
  (`0x7cc088`). `ReadBackPixels` (`0x7cbd67`) copies it into a new 8888 buffer.
- **The camera** has a field of view of 20 degrees. `FrameModel` (`0x7cba67`) and `FrameModelFrom` (`0x7cbbdd`) move it back
  until the model fits; `LoadViewer` (`0x7cc350`) uses one the artists stored: the model node's `thumbnailExtension` list
  names `_cres` scenes that begin with a viewer.
- **Materials:** `ApplyContextMaterials` (`0x7cb6eb`) recolours the model as the context says, and the design-mode subsets
  that follow a recoloured one, except those bound to a "null" material. `RestoreMaterials` (`0x7cc944`) undoes it.
- **A stored picture** (`ReadPicture` `0xb70db0`, `WritePicture` `0xb71120`) is a JPEG of quality 75 whose alpha is run-length
  packed in application segments (`FF E0`) tagged `ALFA`. The album's photos use the same functions.
- **Slots never hooked** (bodies under 5 bytes, or shared with unrelated classes; our vtables have their own overrides,
  tested by `ThumbnailFactory_SharedSlots` and `ThumbnailFactoryScene_SharedSlots`): `0x7cab10` and `0x7cacd0` (5-byte jumps:
  `AddRef`, `Release`), `0x72e489`, `0x72dff0`, `0x72e491`, `0x144910`, `0x1aa15e`, `0x300a0`, `0x1474a0`, `0x1474b0`, `0x1b9a50`,
  `0x1f62f0`, `0x6c5d60`, `0x78db1c`, `0x147490`, `0x140fe0` (empty; slots 13, 32 and 33) and `0x72df74` (4 bytes, `GetRenderType`:
  in all fifteen subclasses, no others). What slots 32 and 33 are for is unknown: nothing overrides them and no caller was
  found.
- **`0x73b2bc` is not a slot of these classes:** it is `cTSUIThumbnailFactoryPhotoBooth`'s destructor (it stores that class's
  vtables, frees three vectors, releases +0x70 and calls `0x7cb0f2`), done with that class (next section).
- **Library code (never hooked):** `0x1ba27e` is `std::vector<char>`'s growing `emplace`, called by the alpha packer.
- **Containers:**

  | Member | Type | Allocated | Emptied / freed | Allocator |
  | --- | --- | --- | --- | --- |
  | +0x5c `mLightNodes` | `std::set` of uncounted nodes | constructor | `CleanUpScene` clears; destructor | CRT `new` |
  | +0x64 `mAppliedMaterials` | `std::vector` of two strings | `ApplyMaterial` | `RestoreMaterials` clears; destructor | CRT `new` |

## The build catalogue's thumbnail factories (lane 261223d, 2026-12-23)
`src/ui/cTSUIThumbnailFactoryBuild.{h,cpp}` (the ten classes' life), `...BuildStructures.cpp` and `...BuildPatterns.cpp` (what
each adds to the scene), `...BuildScene.{h,cpp}` (the nodes and meshes they share) and `...BuildProducts.h` (the catalogue
products' slots they read). 57 functions, `original_calls: []`. Each class is the scene based factory (0x70 bytes, no members
of its own) with its own `AddSubject` (slot 12) and deleting destructor (slot 7); both of its vtables are the compiler's.

| Class (`cTSUIThumbnailFactory...`) | Vtables +0, +16 | `AddSubject` | What the picture shows |
| --- | --- | --- | --- |
| `Awning` | `0xdf49c4`, `0xdf4a54` | `0x7368d0` | the half end with its poles, twice, facing outwards |
| `Dormer` | `0xdf4bac`, `0xdf4c3c` | `0x7374e8` | the roof type's dormer model; types 6 to 11 (mansard to diagonal tall gable) from the side |
| `Fence` | `0xdf43f4`, `0xdf4484` | `0x733354` | a rail between two posts; for a half wall a plain wall plate (`0x732f7b`) behind them |
| `FenceArch` | `0xdf44f4`, `0xdf4584` | `0x7338aa` | centre, west and east pieces and two posts |
| `Fireplace` | `0xdf4d94`, `0xdf4e24` | `0x73834e` | mantle, hearth a tile behind it, chimney top a storey up and its cap |
| `FloorPattern` | `0xdf46a4`, `0xdf4734` | `0x7347a9` | the material on a flat tile |
| `ModularStairs` | `0xdf4ab4`, `0xdf4b44` | `0x73705a` | top, middle and bottom step, a quarter tile apart |
| `RoofPattern` | `0xdf4ca8`, `0xdf4d38` | `0x737a8d` | the top texture and its normal map on a flat tile |
| `TerrainPattern` | `0xdf4784`, `0xdf4814` | `0x734e3f` | the paint's texture on a flat tile, in a material made for it |
| `WallPattern` | `0xdf45c4`, `0xdf4654` | `0x733f53` | the material three tiles wide, under the solid wall mask |

- **`instance` is the catalogue id,** except for floors, walls and terrain paints: those take the product from the context.
- **Names of the models:** fences, arches, awnings and dormers name them in the product. Stairs (`0x736f56`, `0x736fda`) and
  fireplaces (`0x7381b3`, `0x7382da`) name catalogue objects, whose string set `0x85` holds them; for a multi-tile object the
  lead tile's. A flight without its own top or bottom step shows the middle one there.
- **Fallbacks:** a fence id that is neither a fence nor a half wall shows the default fence. Everything else without a product
  or a model has no thumbnail.
- **The roof material:** `MakeRoofMaterial` (`0x7379fe`) replaces the game's `RoofTopThumbnail` material with a copy that has
  the pattern's textures, so there is only ever one.
- **Unchecked in the original** (ours is tested only where these hold; the exact instruction RVAs and reasons are in the
  test's header and status rows): the COM director makes the fireplace's and the stairs' nodes and the roof pattern's
  tangent builder; the terrain factory has a context; the roof material's manager, definition and copy exist; and the
  awning factory's scene system cell (`0x10cc458`) is filled (`0x73693c` calls `GetCachedStateService` before checking the name at `0x736946`).
- **Slots never hooked:** the shared bodies all ten inherit are those listed for the base classes above. No class overrides
  one, which `ThumbnailFactoryBuild_Tables` checks in the game's tables and in ours: only slots 7 and 12 differ from the base.
- **Unknown:** the object definition's field `0xcc`; the stairs' model name is string `field + 3` of the set.
- **Containers:** none of their own.

## Thumbnail factories: objects, decks, decorations, the photo booth (lane 261223f, 2026-12-23)
`src/ui/cTSUIThumbnailFactoryObjPhoto.h` with `cTSUIThumbnailFactoryObject.cpp`, `cTSUIThumbnailFactoryDeckFoundation.cpp` and
`cTSUIThumbnailFactoryPhotoBooth.cpp`; `src/hook/tables/cTSUIThumbnailFactoryObjPhoto.cpp`;
`tests/ui_thumbnail_factory_obj_photo.cpp`. 43 functions hooked, `original_calls: []`, compiler vtables on every face.

| Class | Bytes | Vtables | Draws |
| --- | --- | --- | --- |
| `cTSUIThumbnailFactoryDeckFoundation` | 0x70 | `0xdf48a4`, +16 `0xdf4934` | one tile of a deck, foundation or pool |
| `cTSUIThumbnailFactoryObject` | 0xb4 | `0xdf42fc`, +16 `0xdf438c` | an object of the lot, or a model by name |
| `cTSUIThumbnailFactoryCANHObjects` | 0x70 | `0xdf54ac`, +16 `0xdf553c` | a neighbourhood decoration, by its GUID |
| `cTSUIThumbnailFactoryPhotoBooth` | 0xa4 | `0xdf5664` (39 slots), +16 `0xdf5704` | two sims in a photo booth |
| `cTSUIThumbnailFactoryContext` | 0x50 | `0xdf57dc` (6), +8 `0xdf57f8` (21) | nothing: it says what the others draw |

- **An object of the lot is borrowed, not copied** (`AddSubject` `0x7326f2`): its scene object is taken out of the lot's scene,
  set at the origin with its `root_rot` node straight, and `RemoveSubject` (`0x732588`) puts it back. The object comes from
  the context's slots 15 and 16, called "scene" in the interface: it is a `cITSObject`.
- **An object by name** hides the shadows it would throw (material `GUOBOFF`). Which ones depends on attribute `0x2a`, which
  only an instance has: the factory creates one for the question and deletes it, with the simulation told not to act.
- **The `ShapeColor` light** (`0x732407`) is added when the object, or one in its slots (`0x73252c`), has attribute `0x47` at 4.
- **A model without a stored viewer** is seen tilted by 30 degrees and turned by 160.
- **A deck tile is built here** (`0x7357b9`): floor, four walls and, for a pool, water. `GetDeckInfo` (`0x7355b8`) reads the
  product's materials, shape, kind and the model that goes with it (string list `0x85` of the object).
- **The photo booth draws only with properties** (`RenderWithProperties` `0x73b7d4`: `type`, `simA`, `simB`, `successCase`);
  `Render` answers false. It draws the four poses in a random order, one into each 256-pixel quarter of the picture. The room
  is a private copy of `photoBoothBackdrop_cres`, kept until `Shutdown` (`0x73c127`). Each sim (`AddPoser` `0x73b342`) is a new
  skeleton from its outfit resource, dressed by `CopyOutfitSkins` (`0x3a9bd0`), and stands on the node
  `photoboothbackdrop_slot_<n>`. The animations are `a2a-photoBooth-pose-normal-01-simA_anim` and the like (`0x73bd70`). What
  `successCase` is for is unknown: it is stored (+0x74) and nothing in the class reads it.
- **`CopyOutfitSkins` (`0x3a9bd0`)** is the game's own, not library code: it turns outfit part bits into a set of skin words and
  hands the source's skins with those words to `LoadPersonPart`. Other callers: `0x5c2ba8` (`cTSWinPersonHead`, ours) and
  `0x72cff5` (the sim head factory, ours).
- **`AddMaterial` (`0x73c358`)** leaves in `al` whether there was a material; the interface returns nothing and no caller looks.
- **Slots never hooked** (shared with unrelated classes; ours are overrides or inherited): in the factories the base classes'
  list above, and `0x147110` (the booth's `Render`: false). In the context: `0x5506e0`, `0x142080` and `0x210dc9` (getters and
  setters), `0x225aac` through `0x73c3bf` (`ClearMaterials`) and the thunks to the first face such as `0x73c464`. Tested by
  `ThumbnailFactoryContext_Life` and `ThumbnailFactoryBooth_Render`.
- **Callees under 5 bytes, never hooked:** `0x262570` (`nTSSG::cObject`'s `GetParent`) and `0x25b800` (its slot 39) are 4-byte
  getters. All their direct callers are thunks (`0x262556`, `0x26255e`, `0x273339`, `0x2874e8`; `0x25b7e4`, `0x25b7ec`, `0x270558`,
  `0x2839d3`); the factories reach them through the scene object's slots.
- **Containers:**

  | Member | Type | Allocated | Emptied / freed | Allocator |
  | --- | --- | --- | --- | --- |
  | Booth +0x80 `mPersonIds` | `std::vector<uint32_t>` | `RenderWithProperties` | there, `ClearPosers`, `Shutdown`; destructor (`0x1441c5`) | CRT `new` |
  | Booth +0x8c `mPosers` | `std::vector<cPoser>`, 0x34 bytes each | `AddPoser` (`0x73af1b`) | the same (`0x73c232`); destructor (`0x73c1dc`) | CRT `new` |
  | Booth +0x98 `mPoses` | `std::vector<int32_t>` | `RenderWithProperties` (`0x1a952f`) | there, `Shutdown`; destructor (`0x1441c5`) | CRT `new` |
  | Context +0x0c `mMaterials` | `std::vector` of counted entries | `AddMaterial` (`0x243a5b`, `0x2226e7`) | `ClearMaterials`; destructor (`0x22586c`) | CRT `new` |
  | `CopyOutfitSkins`, local | `std::set<uint32_t>` | there | there | CRT `new` |
  | `CopyOutfitSkins`, local | `SkinVector` | there | there | allocator service |

## Thumbnail factories: a sim's head and its shadow (lane 261225y, 2026-12-25)
`src/ui/cTSUIThumbnailFactorySimHead.h` with `cTSUIThumbnailFactorySimHead.size.cpp` and
`cTSUIThumbnailFactorySimHeadShadow.size.cpp`, and `src/ui/SimHeadAccessories.{h,cpp}`;
`src/hook/tables/cTSUIThumbnailFactorySimHead.cpp`; `tests/ui_thumbnail_factory_sim_head*.cpp`. 27 functions hooked,
`original_calls: []`, compiler vtables on every face.

| Class | Bytes | Vtables | Draws |
| --- | --- | --- | --- |
| `cTSUIThumbnailFactorySimHead` | 0xa0 | `0xdf3a60`, +16 `0xdf3af0`, +112 `0xdf3b1c` (`cIGZMessageTarget2`) | a sim's or pet's head, 256 x 256, posing |
| `cTSUIThumbnailFactorySimHeadShadow` | 0x18 | `0xdf3b7c`, +16 `0xdf3bb0` | that picture's outline, black and blurred |

- **The key** the factories are asked for holds the sim's key among the neighbours. `ResolveKey` (`0x72ddf2`, `0x72e4f5`)
  turns it into the group of the sim's file and its age (one byte higher up for the shadow), so a sim that grows up gets a new
  picture.
- **Three ways to the model** (`AddSubject` `0x72cff5`): with load flags 1 the skins the sim on the lot wears now
  (`CopyOutfitSkins` onto the stored skeleton), with glasses and, where hair counts, hats copied from its grips; else the model
  kept by the outfit handed in as the picture's properties; else the stored outfit in everyday clothes.
- **The pose** is drawn by the factory's own generator: `<age>-UIPose-<F|M><creature><nn>_anim` (3 to 8 of them), for a pet
  `<kind>-UIPose-pose<n>_anim` (1 to 5); with the property `type` at 1 one of two `a-hateLetterPose-<nn>_anim`.
- **The camera** frames a box around the node `head`, by species and, for the pets, age; pets are seen from two thirds of the
  distance's angle.
- **Which properties count:** `CreateInstance` (`0x72cce8`) and `RenderWithProperties` (`0x72cd64`) only keep the flags and
  properties for the drawing that follows; `RenderWithProperties` always answers false. An outfit without a kept model is
  dropped by the second and reads the stored one.
- **Messages** (`0x72cdc9`): `0x9d` (a neighbour deleted) forgets that sim's pictures; `0xb5` with data 0 (a lot unloaded) and
  `0xbe` forget all heads and shadows. What `0xbe` announces is unknown: it is sent by `0xc31a9e` and after a save that
  changed nothing.
- **The shadow** (`0x72e105`) blurs the alpha of the service's picture three times with a box of 2r + 3 pixels, r being the
  width (height) / 32; down the columns it is scaled by `0xf000` instead of `0x10000`, so each pass fades it.
- **`CopyGripObjects` (`0x3a98d0`)** loads each object under a grip once more by its name, gives it the skins of the one worn
  and, by `CopyNodeTransforms` (`0x3aa130`), its nodes' transforms. Other caller: `0x5c2ba8` (`cTSWinPersonHead`, ours).
- **Dropped getters:** `AddSubject` asks for the outfit's stretch (`0x72d2b3`), the head's own transform (`0x72d718`) and the
  person again (`0x72d0e1`), `ResolveKey` for the outfit's species and attribute `0xba` (`0x72debd`), and uses none of them; ours
  doesn't ask.
- **Unknown:** the head's last twelve bytes (+0x94), which nothing touches; other owners of a `cRZRandom` have them too.
- **Slots never hooked:** the base classes' list above; nothing else is folded. `0xba9f90` (4 bytes) is a slot of the outfit
  the head calls.
- **Containers:**

  | Member | Type | Allocated | Emptied / freed | Allocator |
  | --- | --- | --- | --- | --- |
  | Head +0x74 `mMessageIds` | `MessageIdSet` | constructor | destructor | CRT `new` |
  | Shadow `Render`, local | `std::vector<uint32_t>`, the rows and one of column sums | there | there | CRT `new` |
  | `CopyGripObjects`, local | `SkinVector` | there | there | allocator service |

## The Create-a-Sim thumbnail factory (lane 261225zb, 2026-12-25)
`src/ui/cTSUIThumbnailFactoryCAS.{h,cpp}`, `src/hook/tables/cTSUIThumbnailFactoryCAS.cpp`,
`tests/ui_thumbnail_factory_cas.cpp`. `cTSUIThumbnailFactoryCAS` (0x84 bytes; vtables `0xdf4eb0`, +16 `0xdf4f40`; COM class
`0x0c7ea87b`) derives from the scene-based factory. 13 functions, `original_calls: []`. One hook, the COM factory
(`Create` `0x739616`); the rest is in effect through it.

- **It draws only with properties** (`RenderWithProperties` `0x738ef5`); `AddSubject` answers false. The description
  is `cITSUIThumbnailFactoryCASContext` (iid `0x4c7eadaa`, 41 slots, `src/ui/cITSUIThumbnailFactoryCASContext.h`; the
  skin and overlay thumbnails fill it in), a list of properties with a getter and then a setter each: framing,
  subject, age, gender, species, tones, outfit and so on. Slots 19 and 20 are the sim fragment the outfit comes from;
  this factory does not ask for it. The class is the next section.
- **A picture:** the room (a private copy of `casThumbnailCameras2_cres`: viewers and lights, kept until `Shutdown`
  `0x73ab1b`) and the dressed Sim go under a node of their own. `GetViewerName` (`0x73969f`) picks the room's viewer
  from framing, age and species, and the Sim gets a pose (`PlayPose` `0x738c23`) on a queue that lives as long as the picture.
- **Dressing (`DressSim` `0x739b9d`)** goes by the description's subject:

  | Subject | Sims | Pets |
  | --- | --- | --- |
  | 0 overlay | make-up on a bare Sim | a coat, marking or mesh overlay on a pet of one colour |
  | 1 outfit | the outfit's parts on a plain Sim | a copy of the whole outfit |
  | 2 skin | one piece of clothing or hair | the same |
  | 3 morph | a shape of the face, with eyebrows (`cEyeBrowFilter`) | a shape of the body |
  | 4 pet body option | | ears or a tail |

- **The body part system is shared with the Sim the player is making.** The factory changes its age, stacks and tones to draw,
  and puts all of it back only when the description says so (slot 40); the pet's ears and tail are always put back.
- **A mesh overlay of a pet** may need other ears or another tail than the outfit has: `FindPetBodyOptions` (`0xb60780`) finds
  the first ones in the catalogue that fit.
- **`cEyeBrowFilter`** (vtable `0xdf4f6c`; `Accept` `0x738da7`, destructor `0x738ab0`) accepts the game's own eyebrows for the
  Sim's age, gender, species and tones. It lives on `DressSim`'s stack.
- **Library code, no rows:** `0x1d082d` (`std::vector<uint32_t>`'s `_Tidy`) and `0x5ea94e` (the `_Tidy` of a `std::vector` of
  0x44-byte elements with the allocator service).
- **Slots never hooked:** the bodies inherited from the base classes above, and the folded `0x1474b0` (`AddSubject`, false).
- **Unknown:** what the game calls the overlay subtypes, and what the mesh subtypes 0, 1 and 0xb are, which set the body part
  system's byte 0x10c.
- **Containers:** no members; `DressSim`'s catalogue results (`SkinPtrVector`) and coat layers are locals.

## The description of a Create-a-Sim picture (lane 261225zh, 2026-12-25)
`src/ui/cTSUIThumbnailFactoryCASContext.{h,cpp}`, `src/hook/tables/cTSUIThumbnailFactoryCASContext.cpp`,
`tests/ui_thumbnail_factory_cas_context.cpp`. `cTSUIThumbnailFactoryCASContext` (0xb4 bytes, vtable `0xdf53f0`, COM class
`0x4c7eada6`): one hook, the COM factory (`Create` `0x739656`); the rest is in effect through it.

- **A new one** is a whole adult of gender code 1, a human, in everyday clothes, that puts the body part system back.
- **`SetOutfit` (`0x739ac5`)** also takes over the outfit's species, age, gender, tones and category, through the setters.
- **The thumbnail id** (slots 33 and 34) is the last two words of the cache key (slots 35 and 36).
- **Default parts** (slots 37 and 38) keep two bits for each kind of picture: chosen or not, and with or without them.
- **Not hooked, folded:** most getters and setters of one word; `SetSkinTone` (`0x5c2b3e`) with `cTSWinPersonHead`'s slot 15.
- **Containers:** the morph's name at +0x7c (`cRZString`, filled by `SetMorphName`, freed by the destructor, CRT `new`).

## Family pictures: `cTSUIThumbnailFactoryFamily` (lane 261225zf, 2026-12-25)
`src/ui/cTSUIThumbnailFactoryFamily.h`, `...Family.size.cpp` (scene, people, messages) and `...FamilyPoses.size.cpp` (who belongs
together, spots, poses, camera). 0x1b0 bytes; vtables `0xdf4128`, +0x10 `0xdf41b8`, +0x70 `0xdf41e4`, all the compiler's. 46 functions,
`original_calls: []`; only the COM director's factory (`0x730850`, class `0x2c3ce109`) is hooked.
- **The scene (`AddSubject` `0x73199b`)** is the `casNeighborhoodPose` backdrop, kept from picture to picture, with a new model of every
  living member from the sim's outfit resource (`0xac598eac`), in everyday or maternity clothes.
- **Spots:** ten `simMark_<n>` nodes of the backdrop. 1 to 8 are in rows, 9 and 10 at the back, for pets only. `ReserveSpots`
  (`0x730c22`) shares them out in the order couples, other adults, pets, children; when the children run short a pet goes to the back.
- **Units (`BuildUnits` `0x7313c9`)** are groups of relatives by the neighbourhood's `cITSFamilyRelationshipArray`, from the oldest down.
  A couple is two spouses, both here, the one found first between 19 and 50.
- **Poses (`AssignSpots` `0x73046e`, `ChoosePose` `0x7300d0`):** couples touch, babies and toddlers are held by whoever has no spot yet
  (toddlers: adults, elders, teens), the others stand alone. The sim's id picks among alternatives, so a family looks the same each time.
- **Moods come from relationships:** one of a couple who is not in love (`0x72fa59`), and a teen whose daily score with a parent is 0 or
  less (`0x72fb47`), get the `Disgruntled` pose.
- **`PlacePerson` (`0x73116e`)** starts the pose's animation half way in. Somebody without a spot or a pose is taken out of the picture.
- **The shadow** is one picture, projected on a plain quad (material `FamilyThumbnailShadow`, its `lightDirection` read by `ParseVector3`
  `0xb421b0`), and depends on the setting `thumbnailShadows`.
- **Eyes:** `ResetEyes` (`0x73174f`) turns every `eyedirection` and `*_eyestretch` shape attribute to 0 after each animation update.
- **Messages (`DoMessage` `0x72fcff`):** `0xbf` (a lot was saved) makes the active family's picture anew, except on the CAS and community
  lots and for ids from 32000; `0xa4` and `0xa5` (a family deleted, made) forget that family's picture.
- **Unknown:** the string at +0x190, which only the constructor and destructor touch.
- **Slots never hooked:** `0x731e63` (4 bytes, `GetRenderType`: 0xd), the shared `0x1f62f0`, `0x6c5d60` and `0xba9f90`, and the thunks of the
  other two faces.
- **Containers**:

  | Member | Type | Filled | Emptied / freed | Allocator |
  | --- | --- | --- | --- | --- |
  | +0x78 `mMessageIds` | `MessageIdSet` | constructor | destructor | CRT `new` |
  | +0x80 `mPeople` | `std::unordered_map<uint16_t, cPerson>` | `AddPerson` | `Clear` (`0x72f975`); destructor | CRT `new` |
  | +0xa0 `mByAge[14]` | `std::list<cPerson *>` | `AddPerson` | the same | CRT `new` |
  | +0x110 `mCouples` | `std::list` of pairs | `FindCouples` | there; the same | CRT `new` |
  | +0x118 `mUnits` | `std::list<cFamilyUnit>` | `NewUnit` | the same | CRT `new` |
  | +0x120 `mUnitOf` | `std::unordered_map<uint16_t, cFamilyUnit *>` | `AddToUnit` | the same | CRT `new` |
  | +0x140 `mFreeSpots[4]` | `std::deque<uint32_t>` | `ReserveSpots` | there, `TakeSpot`; the same | CRT `new` |

## `nTSUI::cAlbumManager` (lanes 261222zk and 261222zw, 2026-12-22)

The neighbourhood's story albums: selecting, creating, saving and importing them, and the capture window that takes their
snapshots. `src/ui/cAlbumManager.{h,cpp}` with `cAlbumManagerMessages.cpp` (`DoMessage`), `cAlbumManagerCamera.cpp`,
`cAlbumManagerFolders.cpp`, `cAlbumManagerImages.{h,cpp}` and the shared `cAlbumManagerHelpers.h`;
`src/hook/tables/cAlbumManager.cpp`, `db/status/cAlbumManager.jsonl`, `tests/ui_album_manager*.cpp`. A real class of `0x154` B on `cTSUIService` (+0, `0xde11f8`), `nTSUI::cIAlbumManager` (+8,
`0xde1218`), `cIGZMessageTarget2` (+0xc, `0xde1280`) and `cITSDataContainer` (+0x10, `0xde1294`), with our own
vtables on all four faces (`tests/vt_pairs.cpp`). 55 functions are hooked, `original_calls: []`. `ShowAlbum` (`0x60cec3`) makes
the album viewer (`ui-game/appearance-dialogs.md`).

- **Two directories.** An album file is `webentry_<id>.xml`. +0x74 is the user's Storytelling folder (application option
  `0x8ce431ee`), +0x94 the open neighbourhood's. `SaveAlbum` (`0x60c38a`) writes a changed ("dirty") album to the user's and
  any other to the neighbourhood's; `DeleteAlbum` (`0x609967`) deletes one file, the neighbourhood's if it is there.
- **Selecting.** `SelectAlbum` (`0x60cb43`) keeps the current album if it has the id, else loads its file
  (`LoadAlbumById` `0x60aaac`), else creates it. `GetContextAlbumId` (`0x60a85c`) picks the id: the family's on a lot, the
  neighbourhood's number in the neighbourhood, `0xece5bbe0` elsewhere.
- **Importing** (`0x60b205`, for a neighbourhood import): copies `snapshot_*` / `thumbnail_*` images and album files under
  the ids the import context maps them to, and changes those names and the `<ID>` tag inside the album files. The text
  search ignores case; a replacement overwrites as many characters as it has.
- **Image names.** `0x75f7c7` / `0x75fb15` write `snapshot_` / `thumbnail_<id>_<index>.jpg`, with a letter for the
  neighbourhood's kind in front when asked (`0x75fc52`: `f`, `m`, `t` for kinds 5, 6, 7, else `n`); `0x75fcb0` reads them.
- **List at +0x18** holds `cRZString`s: its node helper `0x1ba5d9` calls the element's destructor through slot 33 (the
  `std::pair` in the recorded name of `0x1d9950` is another instantiation folded onto it).

- **Messages** (`DoMessage` `0x609ae3`; ids in `cAlbumManagerMessages.cpp`): `0xb6` a neighbourhood opened (move its albums),
  `0xc5` one is loading (its folder), `0xc6` one is deleted (its album), `0xda` a family was created (its portrait),
  `0x2cbfccef` show the album (not in the tutorial), `0x6dade3b4` / `0xccbf5043` take a picture, `0xad98d9d9` a large one
  (800x600 or 1024x768), `0xecbf5058` one of a given size and quality, `0xcc7ab4bd` the grabber's picture is ready,
  `0x6d1bb700` / `0x8ca297e2` the camera closed / was cancelled, `0xad0cfda4` the welcome window, `0xcd63f35c` the album
  closed, `0x72b20b2c` renumber the albums, `0xcde2cc2d` make the user's folder.
- **Taking a picture.** `SnapPicture` (`0x60d08d`) plays the shutter and the flash, picks size and quality (the player's
  settings `snapshotPictureSize` and `snapshotPictureQuality`, 1 to 3), and posts `0x6d067282` with the picture's path.
  `TakePicture` (`0x60a20a`) grabs the screen into `Screenshot.bmp`, with the capture's effects on (`0x60cc60`: bloom, film
  grain, letterbox, vignette), and writes `Snapshot.bmp`. The sketch effect (`0x76160b`) is drawn into the finished picture:
  a Canny-like edge search (`0x760f5d`) on each colour plane, then grey levels with dark edges. Its edge following
  (`0x760eae`) has an inverted bounds test, so it never leaves the first pixel. `0x60a962` hides one object (GUID
  `0xf37e5ae0`, unidentified) while the picture is taken.
- **Album pictures.** `AddAlbumPicture` (`0x75f5b3`) writes a 128x96 thumbnail and a JPEG snapshot of a bitmap file under the
  current album's id and a new GUID, both or neither.
- **Moving and renaming.** `0x60abb4` moves the opened neighbourhood's albums and pictures from the user's folder to its own,
  once (neighbourhood flag 0). `0x60afac` / `0x60c13b` / `0x60bb0f` give the first `*.album` file of each neighbourhood of
  kind 1 the neighbourhood's number, and rename its pictures in the folder and in the album's text.

**Never hooked:** `0x1d082d` is library code (`_Tidy` of a `std::vector` of 4-byte values with the service allocator, 15
callers), and so are the `std` bodies `0x5a9480`, `0x60837b`, `0x608392`, `0x6084b5` and `0x360530`. `0x60f295` is slot 10 of
two unrelated classes' vtables (`0xde14c4` `cTSWinProcViewStoryAlbum`, `0xde15cc`
`cTSWinProcViewStoryNeighborhoodWelcome`); the manager calls it through the welcome window's interface. The neighbourhood
panel's `0x74b2bf` and the welcome window's `0x611fd6`, `0x6129a2` and `0x612b61` are reached through interfaces too.
Bodies shared with other classes, inline in ours: `0x237d60` (slot 3 of the +8 face, 4 B), `0x4e4420` (4),
`0x254bb0` (6), `0x2309ea` (7), `0x24bdb0` (17), `0x156180` (22), `0x377e0` (3 B), `0x300a0`, `0x148260` and `0x18a7a0`.

## `nTSUI::cAlbum`, the viewfinder and the upload dialog (lane 261226w, 2026-12-26)
Three real classes the COM object makes: `src/ui/cAlbum.{h,size.cpp}`, `cTSWinProcViewfinder.{h,size.cpp}`,
`cTSWinProcAlbumUpload.{h,size.cpp}`; `src/hook/tables/cTSAlbumAndViewfinder.cpp` (the three factories, nothing else),
`db/status/cTSAlbumAndViewfinder.jsonl`, `tests/ui_album_and_viewfinder*.{cpp,h}`. `original_calls: []`.

- **`nTSUI::cAlbum`** (`0x114` B, `0xde1160`, 37 slots, factory `0x60a5b8`, class id `0x4c78b5de`): the entries, the
  keywords and the texts of one `webentry_<id>.xml`. A new one has the id `0x66666666`; `cTSAlbumLoader` or
  `cAlbumManager::CreateAlbum` gives it its own. The entry count (+0x14) is kept beside the vector. The style (+0x24) is not
  set by the original's constructor.
- **Its interface** (`nTSUI::cIAlbum`, `cTSAlbumLoader.h`): `CreateEntry` (slot 8) and `ClearEntries` (slot 10) answer a
  bool. `CollectPictureNames` (slot 12) appends each entry's snapshot and thumbnail names to a `std::vector` (service
  allocator), not to a list like the keywords; nothing we have found calls it.
- **`nTSUI::cTSWinProcViewfinder`** (`0xc` B, `0xde1634` at +0 and `0xde1650` at +4, factory `0x612dc1`, class id
  `0x4c968065`): the window procedure of the capture window (`cAlbumManager::StartCapture`). Escape posts `0x6d1bb700`, the
  camera closed. The factory answers the +4 face.
- **`nTSUI::cTSWinProcAlbumUpload`** (`0x5c` B, `0xde16ac` at +0 and `0xde1714` at +8, factory `0x613260`, class id
  `0xcca8eabe`): a modal dialog (script `0x6ca51461`) of four pages, one with a text field (`0x3001`) and a list of five rows
  of a text and a tick box over a map of names. Its class and interface ids occur nowhere else in 1.18.0.187, and nothing in
  the class fills the rows' window ids (+0x2c, +0x38), so it looks like a leftover; the slots' names are ours.
- **A bug in it:** `ShowChecks` (`0x6135ea`) takes the row after the last name for a name (`0x613660`, `0x6136eb`) and reads
  the map's end. Ours hides the row. A script that does not load is read all the same (`0x613342`); ours answers false.

**Never hooked:** `0x608624` (`std::vector<CountedRef>::insert`, which `AddEntry` and `CreateEntry` call) and `0x38c9a0`
(`_Emplace_reallocate` of the service allocator's, in `CollectPictureNames`) are library code; ours use `std::vector`.

## The photo album dialogs (lane 261226za, 2026-12-26)
`src/ui/cTSWinProcPhotoAlbumDialogs.{h,size.cpp}`; `src/hook/tables/cTSWinProcPhotoAlbumDialogs.cpp` (the two factories,
nothing else), `db/status/cTSWinProcPhotoAlbumDialogs.jsonl`, `tests/ui_winproc_photo_album_dialogs*.{cpp,h}`.
`original_calls: []`.

| Class | Size | Vtables (+0, +8, +0xc, +0x10) | Factory | Class id | UI script |
| --- | --- | --- | --- | --- | --- |
| `cTSWinProcCreatePhotoAlbum` | `0xf8` | `0xdf1cb0`, `0xdf1d18`, `0xdf1d2c`, `0xdf1d64` | `0x709c6a` | `0xb33c4ffc` | `0xacdc4000` |
| `cTSWinProcViewPhotoAlbum` | `0x78` | `0xdf1da8`, `0xdf1e10`, `0xdf1e24`, `0xdf1e5c` | `0x70b3d3` | `0x1353ee9a` | `0xacdc4001` |

- **Both** are dialogs a behaviour script opens (`cITSObjectDialog` at +0xc) and window procedures. What they do alike is the
  template `PhotoAlbumDialog<Face>`; the game has that code twice. Their own interfaces have one slot, which answers the
  `cITSObjectDialog` face (`0x709921`).
- **Making one:** the family's snapshots with a kind letter (`cTSWinProcSnapshotBin`, two rows) on one side, the new album's
  shots (`cTSWinProcAlbumShotsBin`, at most 15) on the other. `Show` (`0x70a5cd`) makes an album under a new id; cancelling
  deletes it. While the album is empty the picked snapshot can become a painting; with a shot in it, the album can be made.
  Each needs the price of the object (`0xb34f535f`, `0xb2ddef6b`) in the family's funds, and has it behind the button's tooltip.
- **What the script reads afterwards**, from the target's arguments: 0 whether it is a painting, 1 and 2 the album's id (low,
  high), 4 and 5 the painting's. The state (`GetState`) is 2 when something was made and 3 when cancelled.
- **The painting** (`SavePainting` `0x7098f9`) is saved as the custom paintings' are (`custom_painting::SaveTexture` and
  `SaveMaterial`) under `painting_<id>`, and put on the object `Bind` was given: its arguments 0 and 1 name the subset, its own
  text table `0x88` the material that is copied.
- **Viewing one:** the album's id is in the target's arguments 0 (low) and 1 (high). The shots' bin has its other layout,
  three rows as wide as the window (constructor `0x76187a`, used only here).
- **ORIGINAL-BUG:** taking a shot out is to delete the copy that was made of another album's snapshot, but the test asks for
  names that begin with `snapshot_` (`0x70a2fe`), and the snapshots offered here have a letter before that. The copies stay.
- **Ours checks** what the original uses unchecked: the window with the focus when Escape is pressed (`0x709bea`), and the
  definitions of the two objects when the buttons are updated (`0x70aa3b`, `0x70aa7b`).
- **Folded slots (overridden, never hooked):** `0x6cb580`, `0x6cb578`, `0x1dff70`, `0x229b60`, `0x230120`, `0x22fca0`.
  `0x1cb9b5` is the library's `operator!=(std::string, const char *)`.
