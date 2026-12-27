# Objects subsystem

## Catalogue products and their parsers: the base classes (lane 261223k)

What the buy, build and pattern catalogues show is a list of products. A product's class says what kind of thing it is
(`cTSProductWall`, `cTSProductFence`, `cTSProductRoofPattern`, ...) and its script, read by a parser of the same kind
(`cTSProductModularStairsParser`, ...), says what it is called, what it costs and what it looks like.

| Class | Source | Size | Tables (own object) |
|---|---|---|---|
| `cITSProduct`, `cITSProduct32BitGUID` | `src/ts/cITSProduct.h` | interfaces, 35 and 5 slots | |
| `cTSProduct` | `src/ts/cTSProduct.{h,cpp}` | 0x110 | `0xe95fdc`, +0x100 `0xe95ff4`, +0x108 `0xe96004` |
| `cTSProduct32BitGUID` | the same | 0x128 | `0xe961ac`, +0x10c `0xe961c8`, +0x114 `0xe961d8`, +0x120 `0xe96268` |
| `cTSProductParser` | `src/ts/cTSProductParser.{h,cpp}` | 0x1e0 | `0xe93754`, +0x1d0 `0xe9379c`, +0x1d8 `0xe937ac` |
| `cTSProduct32BitGUIDParser` | the same | 0x1e0 | `0xe968b4`, +0x1d0 `0xe968fc`, +0x1d8 `0xe9690c` |

Status in `db/status/cTSProductBases.jsonl`, hooks in `src/hook/tables/cTSProductBases.cpp`, tests
`tests/ts_product_bases.cpp` and `tests/ts_product_bases_parser.cpp`. No `original_calls`.

- **The interfaces are virtual bases.** In a derived class they sit further out, and its tables reach the bodies here
  through vtordisp thunks that hand over the face as it sits in a whole `cTSProduct` (or `cTSProduct32BitGUID`). Plain
  C++ virtual inheritance gives the same layout, tables and thunks, so a derived product or parser needs only
  `class cTSProductWall : public cTSProduct32BitGUID, ...`.
- **Constructors and destructors are hooked at the compiler's own symbols** (`/alternatename`): the derived classes that
  are still the game's call them on their base part with the most-derived flag 0.
- **Variants:** a product keeps thumbnails, catalogue texts and build tips by variant number (an object's colours, a
  pattern's wall heights). `CopyTo` copies all of them but not the sort value.
- **A script** is read by `cBaseParser` with ten commands added (`src/ts/cTSProductParser.h` lists them). A derived
  parser's own command makes the product and calls `AddProduct`; the ten then describe the product added last. With none
  added they read before the vector, as the original does.
- **Texts:** `catalogTextResource` picks a string set; entry `n` of it is the three strings `3n+1` (price, in decimal),
  `3n+2` (name) and `3n+3` (description). Build tips come from string table 0x91 and are put at the end of the
  description after a blank line.
- **The same product twice** (`HasProduct`, `HasDuplicateProducts`): never for a plain product, by id for
  `cTSProduct32BitGUIDParser`. `0xc1e47d` and `0xc189ae` are two derived parsers' overrides, not callees.
- **`Reset` keeps the build tips and the default product's index**; it drops the products and the string set.
- **Not hooked:** bodies under 5 bytes, and six setters the linker folded with unrelated classes' (`0x9e5290`,
  `0xa0c3f0`, `0xa0c330`, `0x9d8f10`, `0x2b6da0`, `0x62a1ef`). They are in our tables. The ten commands' bodies are
  trapped: our `Initialise` registers ours.

**Left:** the other derived products and parsers (partitions, build structures and those known by a name are done, below); `src/ts/cITSCatalogProduct.h` still declares
the two interfaces under tentative names (`cIProductMaterial` is `cITSProduct`, `cIProductIdentity<uint32_t>` is
`cITSProduct32BitGUID`).

## Partitions: walls, half walls, fences and fence arches (lane 261223v)

Everything the build tools draw along the edges between tiles. `cTSCatalog` makes the products from three kinds of script
(`LoadWalls`, `LoadFences`, `LoadFenceArches`), and one half wall for each fence (`AddHalfWall`).

| Class | Source | Size | Primary table, own interface's face |
|---|---|---|---|
| `cITSProductPartition`, `-Wall`, `-Fence`, `-HalfWall`, `-FenceArch` | `src/ts/cITSProductPartition.h` | interfaces, 44, 4, 12, 1 and 8 slots | |
| `cTSProductPartition` | `src/ts/cTSProductPartition.{h,cpp}` | 0x164 | `0xe962a8`, +0x15c `0xe96388` |
| `cTSProductWall` | the same | 0x194 | `0xe96478`, +0x18c `0xe96610` |
| `cTSProductHalfWall` | the same | 0x1b0 | `0xe934cc`, +0x1a8 `0xe936ac` |
| `cTSProductFence` | the same | 0x1d8 | `0xe928e4`, +0x1d0 `0xe92a78` |
| `cTSProductFenceArch` | the same | 0x1f0 | `0xe971a8`, +0x1e8 `0xe9733c` |
| `cTSProductPartitionParser` | `src/ts/cTSProductPartitionParser.{h,cpp}` | 0x1f8 | `0xe96ad8` |
| `cTSProductWallParser` | the same | 0x204 | `0xe942d4` |
| `cTSProductFenceParser`, `cTSProductFenceArchParser` | the same | 0x1f8 | `0xe9458c`, `0xe947fc` |

Status in `db/status/cTSProductPartition.jsonl`, hooks in `src/hook/tables/cTSProductPartition.cpp`, tests
`tests/ts_product_partition.cpp` and `tests/ts_product_partition_parser.cpp`. No `original_calls`.

- **Hooked: the nine constructors, and the three destructors derived classes run on their base part.** Every object then has
  our tables, so nothing reaches the game's other bodies or its vtordisp thunks: those are trapped. Bodies the linker folded with classes that are still the game's are neither hooked nor
  trapped ("(folded)" rows; 7 of the 22 are shared with `cTSProductDeckFoundation`).
- **A half wall is a wall that holds a fence.** All it answers as a fence, and its partition id, is the fence's. It copies
  only the catalogue entry from the fence (`cTSProduct::CopyTo`), so it stays the kind of partition it was made as.
- **The script** is listed in `src/ts/cTSProductPartitionParser.h`. The same id twice is an error that names the id.
- **UNKNOWN:** partition slots 10/33 (a set of bits) and 11/34 (a number): only their values per kind are known, no reader.
- **Names to correct when `src/world/WorldCatalog.h` is next touched:** its fence face calls slots 3 and 9
  something else; they are `SetPostSpacing` and `GetPostSpacing`.

## cTSCatalogResource: an object's catalog texts (lane 261223za)

`cTSCatalogResource` (0x14 bytes, `Create` `0x1efd10`, class 0xfb7e1e6c; table `0xda6a18`; `src/ts/cTSCatalogResource.*`) holds
the name, family name and description of an object or a character file, each a counted string.

- **`Init`** reads the old 'CATS' record when the file has one (the description, a NUL, then perhaps the name), else strings 1 (name),
  2 (description) and 3 (family name) of the 'CTSS' set in the current language. -1 when the file has neither.
- **`Save`** writes the 'CTSS' set (made when missing) in the current language, and in language 0 too unless the current one is US
  English; then it deletes an old 'CATS' record.
- **Names elsewhere:** the generated `ifaces::cITSCatalogResource` calls slot 7 `CopyDescription` and slot 8 `GetValue`; they are
  the family name's `CopyFamilyName` and `GetFamilyName`. The description is slots 9 and 10.

## Build structures: awnings, decks, fireplaces, modular stairs and roofs (lane 261223zi)

The products the other build tools place. `cTSCatalog` makes them from one script each (`LoadAwnings`,
`LoadDeckFoundations`, `LoadFireplaces`, `LoadModularStairs`, `LoadRoofs`).

| Class | Source | Size | Primary table, own interface's face |
|---|---|---|---|
| `cITSProductAwning`, `-DeckFoundation`, `-Fireplace`, `-ModularStairs`, `-Roof` | `src/ts/cITSProductBuildStructures.h` | interfaces, 27, 23, 12, 2 and 8 slots | |
| `cTSProductAwning` | `src/ts/cTSProductBuildStructures.{h,cpp}` | 0x2b8 | `0xe97b88`, +0x2b0 `0xe97c5c` |
| `cTSProductDeckFoundation` | the same | 0x1b4 | `0xe974d4`, +0x1ac `0xe975ac` |
| `cTSProductFireplace` | the same | 0x1d4 | `0xe9791c`, +0x1cc `0xe979f0` |
| `cTSProductModularStairs` | the same | 0x148 | `0xe97714`, +0x140 `0xe977e8` |
| `cTSProductRoof` | the same | 0x178 | `0xe97df0`, +0x170 `0xe97ec4` |
| `cTSProductAwningParser`, `-DeckFoundationParser`, `-FireplaceParser`, `-RoofParser` | `src/ts/cTSProductBuildStructuresParser.{h,cpp}` | 0x1e0 | `0xe9545c`, `0xe94ac4`, `0xe95164`, `0xe958bc` |
| `cTSProductModularStairsParser` | the same | 0x1ec | `0xe94f44` |

Status in `db/status/cTSProductBuildStructures.jsonl`, hooks in `src/hook/tables/cTSProductBuildStructures.cpp`, tests
`tests/ts_product_build_structures.cpp` and `tests/ts_product_build_parsers.cpp`. No `original_calls`.

- **Hooked: the ten constructors.** Nothing derives from these classes, so no destructor is. What only they reach is trapped.
  Bodies and thunks shared with classes that are still the game's are not: the "(folded)" rows, and thunks without a row (most
  of the fireplace's `cITSProduct` face is `cTSProductPattern`'s too).
- **One class for decks, foundations, pools and stages:** `DeckKind` says which. The catalogue makes a second look of some
  with `CreateCopy` and `SetVariant`.
- **The key text of an id is decimal**, where `cTSProduct32BitGUID::SetGuid` writes hexadecimal. A deck foundation's own
  `SetGuid` writes the deck foundation's id in hexadecimal, not the guid it was given.
- **A deck's support objects** are named in scripts of version 1 (or without a version) and given by guid in version 2. The guid
  getters look a name up in the object definitions each time.
- **The scripts** are listed in `src/ts/cTSProductBuildStructuresParser.h`. The same id twice is an error that names the id.
- **Other views of these interfaces, to merge when their files are next touched:** `cIDeckFoundationEntry`
  (`src/world/WorldCatalog.h`), `nTSSG::cITSProductAwning` (`src/sg/AwningTileQueries.h`), those of
  `src/ui/cTSUIThumbnailServiceProducts.h`, `src/ui/cTSUIThumbnailFactoryBuildProducts.h` and `src/ts/cITSCatalogProduct.h`.
  The method facts `cITSProductAwning:13` (`Key`) and `cITSCatalogFireplace:7` (`DefinitionId`) are `GetAwningId` and
  `GetMantleObjectName`.

## Products known by a name: patterns, terrain paints and sculpt brushes (lane 261223zr)

Products whose id is a text, not a guid. `cTSCatalog` makes them from one script each (`LoadPatterns`, `LoadTerrainPaints`,
`LoadTerrainBrushes`).

| Class | Source | Size | Primary table, own interface's face |
|---|---|---|---|
| `cITSProductStringID`, `-Pattern`, `-TerrainPaint`, `-TerrainSculptBrush` | `src/ts/cITSProductPatternTerrain.h` | interfaces, 5, 12, 8 and 12 slots | |
| `cTSProductStringID` | `src/ts/cTSProductPatternTerrain.{h,cpp}` | 0x160 | `0xe960b0`, +0x158 `0xe9616c` |
| `cTSProductPattern` | the same | 0x1d4 | `0xe92244`, +0x1cc `0xe92318` |
| `cTSProductTerrainPaint` | the same | 0x194 | `0xe92bdc`, +0x18c `0xe92cb0` |
| `cTSProductTerrainSculptBrush` | the same | 0x1b8 | `0xe96764`, +0x1b0 `0xe96838` |
| `cTSProductStringIDParser`, `-PatternParser`, `-TerrainPaintParser`, `-TerrainSculptBrushParser` | `src/ts/cTSProductPatternTerrainParser.{h,cpp}` | 0x1e0 | `0xe93b4c`, `0xe93c9c`, `0xe91e84`, `0xe91d48` |

Status in `db/status/cTSProductPatternTerrain.jsonl`, hooks in `src/hook/tables/cTSProductPatternTerrain.cpp`, tests
`tests/ts_product_pattern_terrain.cpp` and `tests/ts_product_pattern_terrain_parsers.cpp`. No `original_calls`.

- **Hooked: the eight constructors and `cTSProductPattern::Create`** (0xc14f1b), which the game's class factory calls for class
  0x2ac90e94. The reader of packaged patterns (0xc130db, `src/ts/cTSCatalogPatternKey.*`) makes patterns and terrain paints through the
  constructors and works on them through our tables.
- **The id, a pattern's material, surface type and file name are kept in lower case;** the key text keeps the case it was given.
  A pattern's material name becomes its key text too, so the key text is the material's once a script names one.
- **The parsers compare ids without case** (`HasProduct`, `HasDuplicateProducts`). The same name twice is an error that names it.
- **A terrain paint's sound suffix is null** until its flag (`TerrainPaintFlag::kHasSoundSuffix`) is set; `SetFlags` only adds.
- **There is no `CreateCopy`** in these interfaces; a copy is `CopyTo`, which takes the id and the default id, not what the
  derived classes add.
- **Other views of these interfaces, to merge when their files are next touched:** `src/ts/cITSCatalogProduct.h` (a global
  `cITSProductTerrainPaint`, the reason ours is in `nTSCatalogProducts`), `cIPatternProduct`, `cIPatternEntry`
  (`src/world/cStringMap.cpp`), and the method facts of `cITSCatalogTerrainBrush` and `cITSCatalogTerrainPaint`.

## The pattern catalogue's entries and their factory (lane 261223zs)

Walls, floors, roofs, fences and neighborhood objects are stored as string property sets. `cTSProductPatternFactory` makes
the entry a record's type asks for; `cTSCatalog` and `cTSPatternCatalog` each register one.

| Class | Source | Size | Primary table, own interface's face | Resource type |
|---|---|---|---|---|
| `cTSProductPatternEntry` (wall and floor coverings) | `src/world/cTSProductPatternEntry.{h,cpp}` | 0xe4 | `0xeb4e84`, +0x78 `0xeb4ef8` | 0xcca8e925 |
| `cTSRoofPatternEntry` | `src/world/cTSRoofPatternEntry.{h,cpp}` | 0xf8 | `0xeb4f24`, +0x78 `0xeb4f98` | 0xaca8ea06 |
| `cTSFenceEntry` (and half walls) | `src/world/cTSFenceEntry.{h,cpp}` | 0xe0 | `0xeb4fc4`, +0x78 `0xeb5038` | 0x2cb230b8 |
| `cTSCANHEntry` (neighborhood objects) | `src/world/cTSCANHEntry.{h,cpp}` | 0xc4 | `0xeb5074`, +0x78 `0xeb50e8` | 0x6d619378 |
| `cTSProductPatternFactory` | `src/cas/cTSProductPatternFactory.{h,cpp}` | 0xc | `0xe91d0c`, +4 `0xe91d2c` | |

Each entry class derives from `cTSPatternBase` and from its own interface, declared in the same header. The fifth type,
0x4dcadb7e, is `cTSTerrainPaintEntry` (`src/world/cTSTerrainPaintEntry.h`). Status in
`db/status/cTSProductPatternEntries.jsonl`, tests `tests/ts_product_pattern_entries.cpp` and
`tests/ts_product_pattern_factory.cpp`. No `original_calls`.

- **Hooked: the five constructors.** Everything else is reached through our vtables or trapped.
- **Folded setters** (`0x3af6b0`, `0x22e6a0`, `0xa695c0` and the like) are one body with other classes' and are never hooked.
- **Texts:** a null empties a text of a covering, fence or neighborhood object. The roof's setters take no null.
- **`CreateInstance` reads the record; `CreateInstanceByType` only makes the entry** and gives it its type.
- **`Write` saves XML**, `Read` takes what the property-set serializer accepts.
- **`cTSCANHEntry`'s constructor leaves three numbers unset** (placement surface, thumbnail group and instance); ours zeroes them.

## Roof patterns, user tool proxies, objects and neighbourhood decorations (lane 261223zu)

The catalogue's remaining kinds of product. Roof patterns and user tool proxies come from a script each
(`cTSCatalog::LoadRoofPatterns`, `LoadUserToolProxies`), objects from their definitions (`AddObject`), decorations and downloaded
roof patterns from packages (0xc130db, `src/ts/cTSCatalogPatternKey.*`: one product for each entry of the pattern catalogue).

| Class | Source | Size | Primary table, own interface's face |
|---|---|---|---|
| `cITSProductRoofPattern`, `-UserToolProxy`, `-Object`, `-NeighborhoodObject` | `src/ts/cITSProductCatalogObjects.h` | interfaces, 14, 2, 2 and 14 slots | |
| `cTSProductRoofPattern` | `src/ts/cTSProductCatalogObjects.{h,cpp}` | 0x1d8 | `0xe92e04`, +0x1d0 `0xe92ed8` |
| `cTSProductUserToolProxy` | the same | 0x120 | `0xe97fd0`, +0x118 `0xe98088` |
| `cTSProductObject` | the same | 0x120 | `0xe92434`, +0x118 `0xe924ec` |
| `cTSProductNeighborhoodObject` | the same | 0x164 | `0xe93044`, +0x15c `0xe93118` |
| `cTSProductRoofPatternParser`, `cTSProductUserToolProxyParser` | `src/ts/cTSProductCatalogObjectsParser.{h,cpp}` | 0x1e0 | `0xe95b34`, `0xe95e04` |

Status in `db/status/cTSProductCatalogObjects.jsonl`, hooks in `src/hook/tables/cTSProductCatalogObjects.cpp`, tests
`tests/ts_product_catalog_objects.cpp` and `tests/ts_product_catalog_objects_parsers.cpp`. No `original_calls`.

- **Hooked: the six constructors**, so the products 0xc130db makes are ours too. Nothing derives from these classes, so no
  destructor is hooked. The "(folded)" rows, and two thunks without a row (0xa202fd, 0x9f6a18), are shared with classes that are
  still the game's.
- **An object's texts are its definition's:** `SetSelector` takes name, description, price, score scale and build tip from it,
  and the interface's `SetCatalogText` and `SetSubsort` do nothing. A roof pattern's id leaves the key text hexadecimal, as
  `SetGuid` writes it, unlike a roof's; a proxy's key text is its class id in hexadecimal.
- **A decoration's `sort`** in its package is its kind (flora, stone, landmark, effects, misc). `allowedinlot`, `removeonlotplop`,
  `allowedonroad` and `placementsurface` are the flags and the surface (0xc13814-0xc13bfb).
- **Two views of the decoration's interface:** `nTSCatalogProducts::cITSProductNeighborhoodObject` is the whole one; the partial
  one of the same name in `ts/cTSNHoodOccupant.h` keeps it in a namespace until the neighbourhood's files use it.
- **Other views of these interfaces, to merge when their files are next touched:** `cIRoofPatternProduct`
  (`src/ts/cITSCatalogProduct.h`), `cIObjectProduct` and `cIExtraProduct` (`src/ts/cTSCustomContentSupportProducts.h`), those of
  `src/ui/cTSUIThumbnailServiceProducts.h`, `cIProductNHoodPlacementView` (`cTSUserToolPlopNeighborhoodObject.cpp`),
  `DecorationProduct` (`cTSUIThumbnailFactoryObject.cpp`) and `cICatalogObjectEntry` (`cTSWantSimulatorIV.cpp`).

## The object type list (lane 261225a)

`cTSObjectTypeList` (`src/ts/cTSObjectTypeList.*`, 68 bytes, class id 0x9b7ef292): the object folder's selectors that pass a
set of filters and a name pattern, sorted by one of three names. Only `Create` 0x4cc960 is hooked.

- **Filters only mark the list.** `GetFilteredCount` (slot 10) walks the folder again when something changed; `GetCount`,
  `GetAt` and the searches read the list as it stands. `Add` and `Remove` take a multi-tile object's lead and every member.
- **The sort order also picks the name the pattern is matched against** (display name, record name, catalog name). Equal names
  go by the record's name, then the id.
- **Two bugs kept:** a `*` pattern can miss a name whose first try at the rest overlaps the match (`*aab` and `aaab`), and ids
  more than 0x7fffffff apart compare the wrong way round.
- **Library code, never hooked:** 0x4cc010, 0x4cbd80, 0x4cbbe0 and 0x4cbf50 are `std::sort` over the selectors with a function
  pointer (exact matches of a 14.40 `/O2` probe).

## cTSObjectAssetCollector: an object packed with all it uses (lanes 261225k, 261225x and 261225zc)
`src/ts/cTSObjectAssetCollector.h` (0x140 bytes, class id 0xeda217dc, every member named with its offset). It lists what an
object is made of (packages, models, shapes, lights, materials, textures, animations, scenes, effects, sounds) and writes all
of it into one package. Three faces: the count's (+0, vtable 0xdbc1dc), the collector's (+8, 0xdbc1f8, 9 slots, iid 0xeda217d1)
and the message target's (+0xc, 0xdbc220).

**Complete: a real C++ class with the compiler's three vtables, no original calls.** Hooked: the creator 0x384950, the
non-virtual members and the helpers. The constructor, destructors and virtual slots are used only by objects of our creator, so
the originals are trapped (`Hooks.cTSObjectAssetCollector_Create=1`). `...Collector.cpp` lists the assets and copies packages,
`...CollectorPack.cpp` holds the jobs (Collect, Update, the configuration, the package and its description), `...CollectorSave.cpp`
saves files, effects, lights, shapes and textures, `...CollectorHelpers.cpp` holds the free functions of `object_assets`.

| What | Functions |
|---|---|
| Object | Create 0x384950, constructor 0x37f430, destructors 0x37fcc0 and 0x3802c0, QueryInterface 0x389020 (thunks 0x38903b, 0x389043), Init 0x385770, Shutdown 0x389770 |
| Jobs | Collect 0x381ea0, WatchDirectory 0x3895f0, DoMessage 0x384500, Update 0x386b30, PackConfiguration 0x387680, WritePackage 0x389b80, WriteDescription 0x383b10, Report 0x387260 |
| String tables | AddStrings 0x385190, AddStringLists 0x384d30, ListModels 0x382c80 (0x85), ListEffects 0x382660 (0x8f), ListScenes 0x3823f0 (0x97), ListSounds 0x382ef0 (0x4132), ListAnimations 0x3817a0 (21 tables), AppendWalkAnimationNames 0x284a10 |
| State | Clear 0x381410, SetObject 0x384530 |
| By name | ReadStrings 0x3853c0, FindModel 0x386020, AddDistantModels 0x380700, CollectAttachedModels 0x3861d0, CollectScenes 0x385c90, CollectAnimations 0x385910, ReadEffectsConfiguration 0x389050 |
| Walks | CollectLights 0x380930, CollectShapes 0x380ae0, AddSceneAnimations 0x381960, CollectEffects 0x382410, CollectSounds 0x382ca0, CollectObjectMaterials 0x382680, CollectMaterials 0x3829b0, CollectTextures 0x382f90, ReportNames 0x3872e0, CollectModels 0x385e90, CollectAllTextures 0x382f10 |
| Packages | SaveObjects 0x38a5c0, CopyTranslatedPackages 0x3834b0, CopyObjectPackages 0x380d90, FindLeadDefinition 0x384770, SaveMaterials 0x38b120, WritePicture 0x384b50 |
| Saving | SaveAudioFiles 0x386680, SaveAudioDirectories 0x38a0f0, SaveLightingFiles 0x38aa40, WriteEffectsScript 0x383670, SaveEffects 0x3802f0, SaveLights 0x38ae60, SaveShape 0x38b730, SaveGeometry 0x38a7a0, SaveTextures 0x38ba40, SaveResource 0x38b490; over a whole list: SaveModels 0x38b2e0, SaveAttachedModels 0x38bc00, SaveShapes 0x38b9d0, SaveMaterialDefinitions 0x38b220, SaveAnimations 0x389b20, SaveScenes 0x38a560 |
| Helpers | AppendInteractionAnimationNames 0x3849c0, AddNames 0x386520, RemoveNames 0x389450, AddListedKey 0x380cc0, JigAnimationName 0x270850, RemoveText 0x389350, GuidDigits 0x3831f0, SoundTypeOf 0x384df0, MakeTempPath 0x385570, CutAtParenthesis 0x3895c0, InternIdentifier 0x389810, GroupOf 0x389830, ResolvePath 0x389850, WriteField 0x38b3d0, FormatContentKey 0xb5a360 and 0xb5a340, AddNameLists 0x387310, the configuration's callbacks AddListedValue 0x380d70, AddIdentifier 0x380ce0 and CopyListedValue 0x385160, IsExistingDirectory 0x1c858d, IsExistingPath 0x1c85f3 |

**Two ways in.** `Collect(guid, name)` packs one object. `WatchDirectory` watches a directory: message 0x6ae76406 sets
mUpdateRequested, and the next `Update` waits for `Semaphore.txt` there, reads `Control.txt` and packs each file listed under
`SourceFiles` into its own directory below the output's (`PackConfiguration`: the lead object of every package the file lists).
A package written gets a picture and an XML description beside it.

**How a file is saved.** The PackObject directory (option 0x4df92c03) holds the configuration's effect and sound files and the
temporary ones (`_temp_1` to `_temp_1999`). Records written:
- sounds, keyed by the file's name (CRC24 | 0xff000000 and CRC32): type 0x2026960b in group 0x0b8ab3cd; `.xml` and `.bin`
  0x0b9eb87e, `.hls` 0x7b1acfcd, both in group 0xeb8ab356;
- a model's `.nlo` lighting file: type 0xadee8d84 in the private group, instances from 1;
- effects: a script that includes the listed files is run by an effects parser whose output is a temporary package, and that
  package's records are copied to the target; a mistake in the script (`nGZCommandParser::cError`) copies nothing;
- lights, shapes and geometry: a private copy, renamed into the target's group (a geometry's with a clone of its container);
  a texture is renamed itself for the save and gets its name and package back.

SaveObjects then rewrites the lead object's definition, which puts it at the end of the package.

**The original's bugs**, kept (`ORIGINAL-BUG`): in CopyObjectPackages an unreadable reference list returns with the source package
still open (0x3812dc, 0x3812f4); GuidDigits turns a GUID of under 32 digits into the address of its text instead of padding it
(0x38338e); the configuration's `AudioFiles` are listed as audio directories (0x387a01), so they are never found; an object without
a catalogue name is described by the number of the language (0x3840b4).

**Library code, not ours** (no row, no hook): 0x37ebc0 and 0x37fb20 (`_Emplace_reallocate`, `_Tidy` of the vector of cell pairs over
the allocator service), 0x37f110 (its `_Uninitialized_copy`), 0x37f090, 0x37f190 and 0x38bdc0 (`_Uninitialized_copy`,
`_Uninitialized_value_construct_n` and `clear` of `vector<CollectedObject>`), 0x37eeb0 and 0x37f2d0 (`_Find_lower_bound`, `_Emplace`
of `set<cRZString>`), 0x37f1f0 (`_Emplace` of a set of counted references) and 0x380190 (`map<OwnedCell, OwnedCell>::operator[]`).
0x37f090 and 0x38bdc0 match a compiled probe of our `CollectedObject` byte for byte; the others were judged from their code.
Likewise 0x37e9f0, 0x37ef10, 0x37ee60, 0x37f3f0, 0x380260 and 0x38bcf0.

The fixture `tests/ts_object_asset_collector_fx.h` builds each side's collector with its own constructor and fakes the scene
graph, packages, records and services; `..._save_fx.h` adds resources and their copies, the effects parser and the files (text,
configuration and package files and directory scans are stood in for; nothing is read or written); `..._pack_fx.h` adds the services,
the watcher, the registry, the languages and the XML writer for whole jobs.

## What object kinds, categories and attributes mean (lane 261226zr)

- **Object kinds** (`cTSObject::ObjectKind`, the definition's type): 5 architectural support, 8 door, 9 window, 0xa stairs, 0xb modular
  stairs, 0xc modular stairs' portal, 0x13 floor tiles and rugs. 0x11 was not met.
- **Attribute 0x3b** is the category: 0x68 driveway, 0x6d rug or dance floor, 0x70 / 0x71 robot and its base, 0x7b display or
  serving tray, 0x7d sauna.
- **Attribute 0xd** is the wall placement flags, 0x2a the placement flags (0x200 allowed in the air, 0x800 in a pool, 0x8000 may
  intersect a roof), 0x2b the movement flags (0x20 not by the hand tool), 0x22 hidden, 0x50 / 0x51 links to other objects.
- **Definition fields:** 0x4c the food's subcategory (the kind of fish, 0 for produce), 0x6a / 0x6b the default placement flags, 0xd0
  the proxy's GUID, 0xd2 the packs the object is for.
- **cTSObject** +0x284 is the id of the object's group; the state flags 0x10000 and 0x20000 are being deleted and about to be.
