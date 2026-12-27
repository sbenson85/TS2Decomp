# CAS subsystem

## `nTSCASCore::cTSSkinCatalog`

Status: **75 entries verified with `original_calls: []` in `db/status/cTSSkinCatalog.jsonl`; `tools/shape.py` finds nothing (not finished)**
(`src/cas/cTSSkinCatalog.h`, `src/cas/cTSSkinCatalog.cpp`, `src/cas/cTSSkinCatalogLoad.cpp`, `src/cas/cTSSkinCatalogHelpers.cpp`,
`src/hook/tables/cTSSkinCatalog.cpp`). Entries, sources, the persist system and the filters are called through their
interfaces (lane 261221ac). Left before finishing: the slots that take an entry, a source or a filter still declare
`void *`, because `tests/simantics_gsc_object_flags.cpp` overrides them so.

- Core class & slots: `Create` (`0xb7a0e0`), constructor (`0xb72310`), destructor (`0xb72b40`), and all `cITSSkinCatalog` slots 3–47 (54 entries).
- Loading helpers & `EnsureLoaded` (`cTSSkinCatalogLoad.cpp`, 6 entries, all `original_calls: []`, retiring `0xb74910`/`0xb81820`/`0xb7ae10` from every caller):
  - `0xb7ae10` (65 B) `cTSSkinCatalog::IsSourceOpenAt` — `verified`, `original_calls: []`
  - `0xb81820` (241 B) `cTSSkinCatalog::SelectSourceAt` — `verified`, `original_calls: []`
  - `0xb81d30` (1,102 B) `ConfigureDirectorySegment` — `verified`, `original_calls: []`
  - `0xb741a0` (270 B) `cTSSkinCatalog::LoadDirectorySource` — `verified`, `original_calls: []`
  - `0xb7a160` (1,077 B) `CollectSkinDirectories` — `verified`, `original_calls: []`
  - `0xb74910` (5,281 B) `cTSSkinCatalog::EnsureLoaded` — `verified`, `original_calls: []`
- Filing and reading (`cTSSkinCatalogHelpers.cpp`, lane 261221y): `InsertType1`..`InsertType10`, `LoadSource` (`0xb7b2d0`)
  with its `cSkinBaseFilter`, `IndexOfSourceNamed` (`0xb79f50`) and the free `DeleteUnusedKeyList` (`0xb8feb0`), which
  `cTSBinCatalog` calls too.

### Findings (`261221ac`)
- What the queries filter on: `ages`, `genders`, `species`, `parts`, `flags` and `creator` are the shared part's
  (`cITSSkinEntryBase` slots 19-22, 25, 16); `skinTone`, `hairTone`, `family` and `category` are the entry's own.
- Two filter interfaces: `FindType1Matching` / `PickRandomType1` take one that sees the skin entry (iid `0x4f0491e7`), the
  other queries one that sees the shared part and picks catalog types (iid `0xaf9d7c41`).
- `AddResource` reads the content registry's answer as 16 bits (`FindEntryForResource` writes an `int16_t`).

### Findings (`261221y`)
- `InsertTypeN` replaces the entry under a held key; only a new key raises `mLoadedCount`. `InsertType1` also files the
  entry in `mType1Groups` under each of its 14 part bits, keyed by the bit's value (`1 << part`), not its index.
- `LoadSource` gives a resource whose product is `0xffff` the product the content registry knows the source's path by.
  `GetResource` answers in `al` only: test the low byte.
- `DeleteUnusedKeyList`: once a resource is gone, the key list (`0xac506764`) under its group, instance and resource goes
  too, unless another resource there is binable, a sim fragment or a bin info. A lot group's list (instance `0x486d`) stays.
- `0xb72e50` is `std::map<uint32_t, SkinEntryMap>::operator[]`: library code, not hooked. `cSkinBaseFilter`'s
  `QueryInterface` (`0xb7b970`) is a body folded across 3 vtables: ours is an override, tested, with no hook or status row.

### Findings (`261221u`)
- `0xb7a160` was flagged `[STL-likely: calls _Insert_node]` by the dossier heuristic, but disassembly showed it is a
  real helper that recursively scans via `DirectoryScan::ListFilesBelow`, normalizes separators to `'/'`, filters
  case-sensitively for paths ending in `"Skins/"`, optionally strips that suffix, and inserts into
  `std::set<ContentString, ContentStringLess>`. Reimplemented and hooked in `cTSSkinCatalogLoad.cpp` so
  `EnsureLoaded` has `original_calls: []`.
- `SelectSourceAt` (`0xb81820`) queries the selected source for `cIGZPersistDBSegmentDirectoryFiles::kIid`
  (`0x856c8cf7`, not `cITSPersistDBSegment::kIid` `0x3b2271bb`) and stores the low byte at factory offset `+0xc`.
- `EnsureLoaded` (`0xb74910`) iterates the second `0xcbe2f142` option list (`packDirs`, `b = 0`) in **reverse**
  (`rbegin()` to `rend()`) and each directory's `DirectoryScan` entries in **reverse** (`mCount - 1` down to `0`).

## `nTSCASCore::cTSSkinEntryFactory`

Status: **finished** (`src/cas/cTSSkinFactory.h`, `.cpp`, `src/hook/tables/cTSSkinFactory.cpp`,
`db/status/cTSSkinFactory.jsonl`, `tests/cas_skin_factory.cpp`): the persist factory of the ten skin resources, a
`cIGZPersistResourceFactory` (`0xe8a5f4`) and a `cRZUnknown` (+4, `0xe8a614`), 16 bytes. Only `cTSSkinCatalog::Init` makes one.

- Hooked: `CreateInstanceByType` (`0xb76970`), `Read` (`0xb7e360`), `Write` (`0xb821d0`). Not hooked, folded with other classes:
  `QueryInterface` (`0xb7bd10`, four factories), `CreateInstance` (`0x5522d0`, five), the deleting destructor (`0x3a2aa0`).
- A resource is stored as a string property set; the resource keys it uses are in a key list (`0xac506764`) under the same
  group, instance and resource. `Read` works without the list, `Write` makes a missing one and saves it to the record's segment.
- `mWriteXml` (+0xc) makes `Write` store XML: `SelectSourceAt` sets it when the current source is a directory of files (it
  still does so through its own `SkinEntryFactoryLayout` in `cTSSkinCatalogLoad.cpp`; the public member can replace that).

## `nTSCASCore::cTSCASBodyPartSystem` — normals/weights leaf slice (`261221ap`)

7 zero-open-callee leaf functions reimplemented, hooked, and verified with `original_calls: []`
(`src/cas/cTSCASBodyPartSystemNormals.cpp`, `src/cas/cTSCASBodyPartSystemTypes.h`, `src/cas/cTSCASBodyPartSystem.h`,
`src/hook/tables/cTSCASBodyPartSystem.cpp`, `tests/cas_body_part_system_normals_leaves.cpp`):

- `0xb5fc80` (58 B) `PartKindBit` — maps CAS part kind selector `0..7` to bitmask (`1, 2, 4, 8, 0x10, 0x20, 8, 0x40`; default `8`).
- `0xb5fd20` (12 B) `PartSubKindCode` — returns `1` for input `1`, else `2`.
- `0xb5fd30` (43 B) `PartIdCategoryMask` — maps part id `0..4` to category bitmask (`0/2->2, 1->8, 3->0x280, 4->0x3d40`; default `0`).
- `0xcec420` (126 B) `HasVertexIdElement` — true (`al`) when `cIGeometryDataContainer` is non-null and any linkage contains element `0x114113c3` (rep `0`, format `4`).
- `0xcf2fd0` (504 B) `cTSCASBodyPartSystem::GetOrCreateRegionMaskMap` — looks up or inserts `mRegionMasks[outerKey][partId]` (`RegionMaskTable` / `PartRegionMaskMap` / `RegionMaskMap`); `kind == 7` aliases `3`, `id != 0` masks `key` to `0` (before `id & 0xff`), and `outerKey = (((id & 0xff) << 7) | (kind & 0x7f)) * 2 | (effectiveKey & 1)`.
- `0xce89b0` (989 B) `FillRegionMaskWeightsByUv` — extracts region weights from UV (`0xbb8307ab`, format `1`) and mask alpha (`0xdb830795`, format `4`) matching `PartMeshVertex::mUv` within `1e-4` (`double` comparison).
- `0xce8d90` (1,480 B) `FillRegionMaskWeightsByVertexId` — maps `PartMeshVertex::mVertexId` (`+0x54`) to flat vertex indices, extracts weights from position (`0x5b830781`, format `2`), vertex-id (`0x114113c3`, format `4`), and mask alpha (`0xdb830795`, format `4`), and writes match counts to `RegionMaskEntry` (`+0x34..+0x3c`; `+0x34` accumulates `mIndexCount` whenever position is found, even if mask or vertex-id is missing).

### STL / `GZServiceAllocator` helpers (not hooked)
- `0xcdb660` (171 B): MSVC `std::_Tree<uint32_t, std::vector<uint32_t, CasAlloc<uint32_t>>>::_Erase_tree` — frees each node's vector buffer via `FreeThroughAllocatorService` (`0x197100`) and node via `0x197100`.
- `0xcdbca0` (171 B): same MSVC `std::_Tree::_Erase_tree` instantiation freeing the vector buffer via `GZServiceAllocatorBase::Deallocate` (`0x1d0903`, same body as `0x197100`) and node via `0x197100`.
- `0x3cff20` (158 B): `GZServiceAllocator<Node_0x1c>::allocate(count, hint)` (`__thiscall`, `ret 8`) — lazy-initializes cached allocator service (`0x10c95d4` / guard `0x10c95d8`) via `GetAllocatorService()` (`0x1be693`), calls slot 3 `Allocate(count * 0x1c)`.
- `0xcfcaf0` (155 B): `GZServiceAllocator<Node_0x78>::allocate(count, hint)` (`__thiscall`, `ret 8`) — same for `0x78`-byte nodes (`RegionMaskMap` / `SnapshotMap`).
- Lane 261222r looked at both again for their other users: `0xcdb660` clears `RecomputeNormals`'s map of shared normals (its nodes
  have the same shape: a key and a vector of 4-byte elements) and `0xcfcaf0` allocates `GetRegionMask`'s nodes. Both are library code.

## `nTSCASCore::cTSCASBodyPartSystem`: region masks and normals (`src/cas/cTSCASBodyPartSystemRegionMasks.cpp`, `...Normals.cpp`, lane 261222r)

A `RegionMaskEntry` says how much each vertex of a part's mesh belongs to a named region ("normals", "tail", ...): one weight per
vertex, group after group. `mRegionMasks` keeps them by part, part id (level) and region name, in any case.

- `0xcf29b0` `GetRegionMask`: the mask, made the first time it is asked for and kept whatever came of it.
  - The skin catalog is searched for `cTSPartRegionMaskEntry`s of the region's name, the kind and the key. The table shares kind 3's
    masks with kind 7 and ignores the key for a non-zero id; the search does not, so the first request decides what is kept.
  - The first one that covers the part's categories and has a shape with the level is read. `mLoadFailed` stays set when an
    earlier one had none.
  - None in the catalog: no weights, but for "tail" (in this case only), whose weights are 1 for part id 4 and 0 for the others.
    Some, but none for the part: all 0.
  - The persist system is asked for only when the search found something. Its getter and the catalog's fill their cells.
- `0xce8850` `LoadRegionMaskWeights`: matches the mask's geometry to the mesh, by texture coordinates for age 0 and by vertex id
  for the others.
- `0xce7430` `RecomputeNormals`: after a mesh has been moved. Each face gets its plane and gives its normal to its corners, but
  for those the "normals" mask has a weight above 0 for, which keep theirs. Vertices of a group with the same vertex id (without
  one: loaded with the same normal) then share the direction of the sum of their normals.
- Slot 80 (`0xce16d0` `AverageWeightedOffset`): its fourth argument is a region's name (`const char *`).

| Container | Allocated by | Destroyed by | Allocator |
|---|---|---|---|
| `RegionMaskTable` and the maps in it | `0xcf2fd0`, `0xcf29b0` (`0xcfcaf0`) | the system's teardown (`0xcdb400`) | allocator service |
| a map node's name, `RegionMaskEntry::mRegion` | `0xcf29b0` | with the node | CRT `new` / `delete` |
| `RegionMaskEntry::mWeights` | `0xcf29b0`, `0xce8850` (`0x41dbd0`) | with the node | allocator service |
| the entries the catalog finds | the catalog's slot 30 | `0xcf29b0` (`0x195720`) | allocator service |
| the shared normals' map and its vectors | `0xce7430` (`0x1e7190`, `0x38c800`) | `0xce7430` (`0xcdb660`, `0x197100`) | allocator service |

Library code, not hooked: `0x2eb8c0` (`_Find_lower_bound` by name), `0x148bb0` (`_Insert_node`), `0x1e7190` (0x20-byte nodes), and
the `_Emplace_reallocate`s `0x41dbd0` (floats) and `0x38c800` (pointers).

## The skin filters (`src/cas/cTSSkinFilters.h`, lane 261221at)

The predicates the skin catalog's queries take. A filter keeps a value per criterion and a bit mask of the criteria that
count (`mCriteria`); one never set accepts everything.

| Class | Size | Tables (+0, +0x54) | Filters |
|---|---|---|---|
| `cTSCommonSkinFilterBase` : `cRZUnknown` | 0x54 | `0xe884e8` | species, age, gender, parts, flags, family, name |
| `cTSSkinBaseFilter` | 0x58 | `0xdde904`, `0xdde928` | any entry (`cITSSkinBaseFilter`, `0xaf9d7c41`) |
| `cTSOverlayFilter` : `cTSSkinBaseFilter` | 0x78 | `0xdde940`, `0xdde964` | also the overlays' skin and hair tone |
| `cTSSkinFilter` | 0x7c | `0xe8850c`, `0xe88530` | skins (`cITSSkinFilter`, `0x4f0491e7`): also category and tones |
| `cTSOutfitMatchSkinFilter` : `cTSSkinFilter` | 0x80 | `0xe88548`, `0xe8856c` | skins that fit an outfit |

- `SetSpecies`, `SetAges`, `SetGenders` and `SetFamily` always make a criterion, so a mask of 0 accepts nothing. The other
  setters make one only for a non-zero value. The overlay filter's tones have no bit: the zero key means any.
- `Accept` asks the entry for species, age and gender even when they are not criteria.
- `cTSOutfitMatchSkinFilter` refuses entries with flag 1 or 8 and, when `mRequireFlag4` is on, those without flag 4.
- `cMatchSkinToneFilter` (`0xe8b468`, `0xe8b48c`; one family's entries) is ours, in `cTSSimOutfitDataCopy.cpp`.
  `cSkinWithMaterialFilter` (`0xeba33c`) and `cTextureOverlayFilter` (`0xeba378`), which only the composite materials use, are ours
  since lane 261224s (`cTSCASBodyPartSystemFilters.h`). The bodies, constructors and slots are still hooked, except `0xb64eb0`:
  `cTextureOverlayFilter` shares that deleting destructor. `nTSCASCore::cSkinBaseFilter` (`0xe8a688`, `cTSSkinCatalog.h`) is another class.

## `nTSCASCore::cTSCASBodyPartSystem`: part materials (`src/cas/cTSCASBodyPartSystemLeaves.cpp`, lane 261221at)

- `0xb5fdc0` `ClassifySubset`: the group and layer of the material a mesh subset uses, by the subset's name. Humans know only
  `face`; pets also the body, tail, eyes and the fur-card and tail-brush layers, by the start of the name.
- `0xcef0d0` `GetOrCreatePartMaterial`: `mMaterials` is a map of part key (`PartTableKey`) to a map of layer to `PartMaterial`. A
  material that is there is returned unchanged, whatever group and text are passed.
- Its container code is the library's and not hooked: `0xce0330` (map `operator[]`), `0x1d5d80` (`_Find_lower_bound`), `0x148bb0`
  (`_Insert_node`), and `GZServiceAllocator::allocate` for nodes of 0x1c (`0x3cff20`), 0x68 (`0xcfcff0`) and 0x4c bytes (`0xcfd090`).

## `nTSCASCore::cTSCASBodyPartSystem`: the parts' meshes (`src/cas/cTSCASBodyPartSystemMesh.cpp`, lane 261222h)

What the modifiers change is a `PartMeshEntry`: one level of detail of a part's shape, unpacked into a vertex per face corner.
It is loaded once and kept in the system.

| Member | Type | Holds |
|---|---|---|
| `mShapes` | `PartShapeMap` | part key → `PartShape`: the shape and the materials its subsets had when it was loaded |
| `mMeshes` | `PartMeshTable` | part key → level → `PartMeshEntry` |
| `mMaterials` | `PartMaterialTable` | part key → layer → `PartMaterial`, whose `mUsers` the loader fills |
| `mGeometry` | `PartGeometryCache` | resource key → the system's own clone of a geometry container |

The part key is `((id & 0xff) << 7 | (kind & 0x7f)) << 1 | (key & 1)`; kind 7 shares kind 3's entries and the key counts only for
id 0.

- `0xcf04b0` `GetOrLoadPartMesh`: the entry for a part and level, made and loaded the first time. A level that could not be
  loaded is kept too, empty, and not tried again.
- `0xce4590` `LoadPartMesh`: the shape's level gives the container, the cache the system's clone of it. Each group with a
  position and a normal element becomes vertices (through the linkage's alias lists) and faces; the other groups stay empty.
  Every subset registers the part with its `PartMaterial`. Level 0 also reads the bone adjustments.
- `0xcebca0` `CollectBoneAdjusts`: the `bone_adjust` data lists of a node whose bone is one of `mSurfaceSets[id]`.
- `0xcf1670` `GetPartShape`: the first neutral part the skin catalog finds for the part, the system's age and category mask.
  A part without a shape is searched for again at each request. `0xcf3520` `PartShape::Load` takes a private copy of the
  shape, `0xb5e330` `AppendSubsetMaterials` its materials, and `0xcf1bd0` `PartShape::MaterialOf` finds one by subset (the case counts).
- `0xd0aa50` `PartGeometryCache::Get`: the clone is what slot 31 (`RefreshGeometry`) may write to. Keys are ordered by type,
  group, resource, instance.
- `0xcdf640` `~PartMeshEntry`; `0xce0860` `PartMaterialUserLess` (the part's numbers signed, the subset, the GUID's bytes).
- UNKNOWN: `PartMeshEntry` +0x30 (a map from a text to a dword, only emptied) and +0x38 (a vector of 4-byte elements, only
  freed) and the face words +0x10 and +0x1a. Neither the 20 callers of `0xcf04b0` nor the ten other functions looked at that take
  an entry or a vertex (`0xce7430`, `0xcfbbb0`, `0xce3010`, `0xce9710`, `0xce1600`, `0xcfb180`, `0xcfeba0`, `0xd025f0`, `0xce4590`,
  `0xcdf640`) read them, nor the vertex's `mSeamVertexId` (+0x58, the element the game calls "seamvertexid").

`LoadPartMesh` asks for the persist system and the material manager without using them: the getters cache them.

Differences from the original no caller can see: a face is appended after its corners rather than before, the binding iterators
are released before the groups are read, no empty iterators are made for elements a group does not have, and a vertex of a group
without texture coordinates gets zeros where the original has whatever its stack held before any group had some. A bone list
without a translation or rotation takes the last accepted list's, as in the original; with none before it, ours is zero.

### Library code, not hooked
- `0x37eeb0` is `std::_Tree::_Find_lower_bound` for the maps and sets keyed by a `cRZString`. `0xcd94d0` is `std::_Tree_temp_node`'s
  constructor for a 0x88-byte node, with `PartMeshEntry`'s constructor inlined (`PartMeshEntry()` here; the test compares the two).
  Both are instantiated by our containers.
- `0x1aafb0` is a `Release` body folded across unrelated classes (`shared_vf_1aafb0`): not hookable (`docs/verification.md`).
- `std::vector`: `_Emplace_reallocate` `0xcda0a0` (bones), `0xb5b400` (subset materials), `0xcda6c0` (faces), `0xcdab40` (vertices);
  `reserve` `0xcdc6c0` (faces), `0xcdc740` (vertices); `_Resize_reallocate` `0xcdd020` (names) with `0x38d1c0` / `0x3a00e0`, `0xcdcd90`
  and `0xcdcb10` (groups) with `0xcdd630` / `0xcdd670`; `clear` `0xcfd150`; assignment `0xce0040` with `0xcd9890` (bones); destroy ranges
  `0xcd9ef0`, `0xcd9f90`, `0xcda010`; the names' destructor `0x38f1d0`.
- `std::map` / `std::set`: `insert` `0xcdd7e0` and `_Find_lower_bound` `0xcdc600` (material users), `_Erase_tree` `0xcdc1f0` (+0x30),
  `0xcdc480` (material users), `0xcdb4a0`, `0xcdb5e0`, `0xcdb540`, `0xd0a8e0` (the members above, still run by the system's teardown).
- `GZServiceAllocator<T>::allocate` by node size: `0xcfca50` (0x24), `0xcfcc30` (0x88), `0x3cff20` (0x1c), `0xcfd090` (0x4c);
  by element size: `0x194c80` (0x20), `0xcd97f0` (0x68).
- Compiler-made: `PartShape`'s constructor `0xcdde00`, the range assignment `0xcdffa0` (`ScopedRange::Assign`).

`cRZMemPtrIterator<T>::Clone` for `unsigned long` (`0xa70170`), `cVector<2>` (`0xa701f0`) and `cVector<3>` (`0xa70230`) are hooked
beside `unsigned short`'s (`0xa70130`): `src/sg/cGeometryIterators.h`.

## `nTSCASCore::cTSCASBodyPartSystem`: the part modifiers (`src/cas/cTSCASBodyPartSystemPartModifiers.cpp`, `...ModifierLookup.cpp`, lanes 261222v, 261222y)

A `PartModifier` (0x90 bytes) is what a face slider moves: an offset for each vertex of a part's mesh (`PartMeshEntry`) and a
change for some of its bones, for a weight of 1. `mModifiers` keeps them (`PartModifierTable`): name → part key → level. One made in
both directions (`mTwoSided`) has a shape per side.

- `0xcf07a0` `GetOrLoadPartModifier`: the modifier by name, part and level, never null. The name is the GUID text of the family
  its catalog entries (`cTSPartModifierEntry`) are in. The first request makes the modifier from them, one for both directions
  or one for each; one direction alone serves both from side 0. The entry's skeleton gives the bones' changes, at level 0 only.
  The scales are the first entry's; for a baby (kind 5) they are 0. What was not found, or was asked for with `load` false, stays
  empty: later requests get the same modifier. An entry without its shape or level ends the loading there, with the sides as they are.
- `0xce5bf0` `LoadModifierOffsets`: a side's offsets from a level of its shape, by one of the next two.
- `0xce6ba0` `LoadModifierOffsetsByVertexId` and, for age 0, `0xce5cf0` `LoadModifierOffsetsByUv`: a side's offsets from its shape's
  geometry. The offset is the way from the shape's vertex to the vertex it was made from, for each vertex of the mesh with the same
  vertex id (texture coordinates to 1e-4). Only the first keeps counts of how much matched.
- `0xce1280` `ApplyModifier`: adds a side's offsets times a weight to the mesh, and at level 0 moves the bones. A side without
  offsets does nothing, whatever bones it has.
- `0xce1150` `ChangeModifierWeight`: from one weight to another without starting over. When the two are on different sides the
  old one is taken off first.
- `0xce1550` `ChangeNamedModifierWeight`: the same for the modifier a stack record names, with each weight times the modifier's
  scale for its sign. `AddNamedWeight` and `ApplyModifierStack` call it.

`0xce1600` `RaiseRegion` (`cTSCASBodyPartSystemRegionMasks.cpp`) moves a mesh's vertices up by an amount times their weight in a
region; `CheckRegionPairs` moves a region back within its limits with it.

| Container | Allocated by | Destroyed by | Allocator |
|---|---|---|---|
| `PartModifierTable` and the maps in it | `0xcf07a0` | the system's teardown (`0xcdc300`) | allocator service |
| `PartModifier::mName`, the bones' names | `0xcf07a0` | with the modifier | CRT `new` / `delete` |
| `PartModifier::mOffsets` | `0xce6ba0`, `0xce5cf0` (`0xcdaec0`) | with the modifier | allocator service |
| `PartModifier::mBones` | `0xcf07a0` (`0xcda0a0`, `0xce0040`) | with the modifier | allocator service |
| the catalog entries found; a shape's bones | `0xcf07a0` | `0xcf07a0` (the bones by `0xcdec60`) | allocator service |
| the vertices by id: map and index vectors | `0xce6ba0` (`0x3cff20`, `0x38c800`) | `0xce6ba0` (`0xcdbca0`) | allocator service |
| the shape's positions by id | `0xce6ba0` | `0xce6ba0` | allocator service |
| the positions by u, v; the vertices by u, v | `0xce5cf0` | `0xce5cf0` (`0xcdbd50`; `0xcdbdf0`) | allocator service |

### Library code, not hooked
- `std::vector<BoneAdjust>`: `_Emplace_reallocate` `0xcda0a0` and the assignment of a counted range `0xcd9890`, with `0xcdd440` and
  `0xcdd2c0` (copy into raw storage), `0xcdd6b0` (construct one), `0xcd9ef0` (destroy a range) and `0xcd96b0`
  (`GZServiceAllocator::allocate`, 0x3c-byte elements).
- `std::vector<PartPoint>::_Emplace_reallocate` `0xcdaec0` (12-byte elements); `RefreshGeometry` and `ExportPositionsByUv` use it too.
- `std::map`: `_Erase_tree` `0xcdbca0` (key → vector), `0xcdbd50` (u → v → position; the inner map's is `0x2c9bd0`) and `0xcdbdf0`
  (u → v → vector); `_Find_lower_bound` `0xcdc590` for the coordinates, with the game's comparison inlined (`CoordinateLess`: less by
  1e-4 or more); `0x3cff20` (`GZServiceAllocator::allocate`, 0x1c-byte nodes).
- In `0xcf07a0`: `std::vector<BoneAdjust>`'s default constructor `0xcddac0`, destructor `0xcdec60`, `clear` `0xcfd130` and
  `operator=` `0xce0040`; `std::vector<PartPoint>`'s assignment of a counted range `0x194e60`; `_Find_lower_bound` for names
  `0x37eeb0`; `GZServiceAllocator::allocate` for the nodes of `PartModifierLevelMap` `0xcfccd0` (0xa4 bytes) and `PartModifierTable`
  `0xcfceb0` (0x38). `PartModifier` has no functions of its own: made inline, destroyed in `0xcdc300`.

## `nTSCASCore::cTSCASBodyPartSystem`: its containers and helpers (lane 261224c)

Every container of the system is a real `std::` member now (`cTSCASBodyPartSystemTypes.h`), so the erases, copies and
destructors at 0xcdb400..0xcdc300, 0xcdf040..0xcdf640, 0xcd9ab0, 0xcda310, 0xcdf230 and 0xd0a8e0 are the library's own code and
neither called, hooked nor rewritten. What each is, by offset:

| Member | Type | Notes |
|---|---|---|
| +0x20 `mOffsetLimits` | region → region → part → `{low, high}` | regions in any case; set by the FACE resource |
| +0x24 `mRecords` | vector of `SurfaceRecord` (four texts) | the region pairs slot 63 keeps apart |
| +0x3c `mActiveRegions` | part → level → `RegionMaskEntry` | what the region being edited covers |
| +0x40 `mFloatNameMap` | `cFloatNameMap`: text → vector of floats | nothing known fills or reads it; its order is unknown |
| +0x44 `mSnapshots` | id → `BodyPartSnapshot` | slots 12 and 13 |
| +0x4c `mResources` | part → counted resource | `GetPartResource` |
| +0x54 `mArchetypes[4]` | name → part → level → `Archetype` | one table for each age; filled by `GetOrLoadArchetype` |
| +0x14c `mLockedObjects` | `cTSCASLockedObjectManager` | key → counted `cTSCASLockedObjectData`; nodes from `operator new` |
| +0x158 `mGeometry` | `PartGeometryCache` | its map made at the first use |

- **The seams** (`cTSCASBodyPartSystemSeams.cpp`): a body is several meshes. After the modifiers have moved each one, the
  vertices that share a seam vertex id within one body (level, kind, key) get the mean of their positions and normals
  (0xcfa2d0); the points of the locked objects on them likewise (0xcfa6e0).
- **A modifier as text** (`ModifierText.h`) is `name:kind:weight`, or with `;` in older files. A text without a kind or a
  weight is none, but its name has been assigned by then.
- **The zero key**: the original's `ResetKeys` copies 0x10d9f44 into a static of its own (0x10d9f54, guard 0x10d9f64) at its
  first use. Nothing writes either, so ours passes `GetZeroResourceKey`'s.
- **The cheats** (`cTSCASCheats.h`): `faceBlendLimits [-on|-off]` (slot 67) and `purgeFaceSystemMemory` (slot 3 with 0x1f).
- **Not compared**: `CheckRegionPairs` (0xce1ff0) for kind 7, or a key with an id. It looks the limits up by the raw part
  (0xce2921) and ours by `PartIdentity`; the lists it walks (0xcf8fd0) hold no such part.

### The meshes worn on the parts (lane 261224zp)

`cTSCASBodyPartSystemLockedObjects.cpp`. With it nothing of the class is the image's any more.

- **What is worn** (`UpdateLockedObjects` 0xcf8960, from `ApplyAll`): on every level of every part of (kind, key), one
  `cTSCASLockedObject` for each kind-3 record of the modifier stack with a weight above a half whose family has mesh overlays
  (catalog type 5) for the Sim. An overlay counts when its parts are exactly the part's (`PartIdCategoryMask` within the
  system's categories), those and a pet's ears, or, on part id 1, `kPartAccessory`; at age 0 any does. Those with the ears come
  first; all of the chosen kind make one object, a mesh in several coat colours.
- The object is looked for by its `LockedObjectKey` among the mesh's (`mLinks`), else made ("Working a locked object out"
  below). Objects no longer worn stay in the list without their shape.
- **Materials** (`WearCoatColor` 0xd022d0): those of the pet's coat colour, else of the object's lowest one; once bound for colour
  0 they stay. The coat colour (`GetCoatColor` 0xced350) is that of the fur texture the newest genes' first one names
  (`CoatColorOfGenes` 0xb5cf50); 4 while the system's +0x128 is set.
- An object of subtype 0xb wears the part's composite materials: its subsets of layer 4 and up (the fur) become users of them
  (`UpdateMaterialUsers` 0xcfc1f0), under the family of the object, so that `RebuildPartMaterials` finds it.
- **Following the part** (`MoveLockedObjects` 0xcfb180, from `ApplyPart`): "How it follows" below.

## `nTSCASCore::cTSCASBodyPartSystem`: how its source talks to the rest (lane 261226zh)

The bodies of the `+0x1c` face's slots are members of `BodyPartSystemIface` (`cTSCASBodyPartSystemIface.h`), a view of the
subobject that the hooks point at; the class's own overrides forward to it. A body that the original dispatches through the
vtable calls `Face()->Slot(...)`, one it calls directly goes to `System()`. What the untyped arguments and answers are:

- `GetPart` (slot 52) hands out the part's `cIShape`, uncounted; the "part ids" of slots 24, 25, 31 and 63 are its levels of
  detail (`GetPartLods`, `GetShownLod`), and `ShapeOf` is the typed form.
- `CopyFrom`'s source (slot 29) is a `cITSSimOutfitData`. The colour of its eyes goes in as a part (`ApplyGuidText`), the other
  eye's to block D8 when it differs.
- The point sources and targets of slots 5, 30 and 63 are `cITSBodyPartData`.
- `ApplyToChildren` (slot 81) goes over the shape's extensions, and for each skin (`cISkinExtension`) with an owner asks the
  *system* for `cICompositionTreeNode`, which it does not implement.
- The reports (slots 85 to 88) write to a `cIGZString`.

The view stays hook-shaped: folding its bodies into the class would need an adapter for each hooked slot.

## `nTSCASCore::cTSCASBodyPartSystem`: the modifier stack on a mesh (lane 261224s)

`cTSCASBodyPartSystemModifierStack.cpp` brings a part's mesh up to date with the records of the stack, and
`cTSCASBodyPartSystemArchetypes.cpp` gives it the shapes faces are morphed towards.

- `0xcfbbb0` `ApplyModifierStack` goes on from the record the mesh was built up to (`mStackIndex`; -1: load it again first):
  kind 0 sets the regions the records above it work on, 1 is an archetype, 2 and 7 are modifiers. A group of regions is the
  names with `;` between; their masks add up to 1 at most. The group last set is also the system's `mRegion`, slot 11's text.
- `0xce18c0` `ApplyArchetype` moves every vertex the record's weight of the way to the archetype, times its weight in the active
  regions; vertices of the region `hairneck` stay. An archetype that was not imported is for fitness 0, so the newest
  fitness record's modifier is taken off with it. At level 0 the bones move too.
- `0xcec500` `GetOrLoadArchetype` finds an archetype by its name, the text of a family's GUID, or makes it from the catalog. Without
  an entry it is the mesh as loaded. Its points alternate position and normal, in the order of the mesh's vertices.
- `0xce3f40` / `0xce3580` match the shape's vertices with the mesh's by vertex id, and for age 0 (humans) by texture
  coordinates. Vertices without a match keep the mesh's own position.
- The original asks `cpuid` for SSE (0xcfab30) to choose between two loops with the same result; ours has one.

### The composite materials (`cTSCASBodyPartSystemPartMaterials.cpp`, `SkinTextureLayers.cpp`)

`0xcfb1d0` `BuildPartMaterial` hands `nTSSG::BuildCompositeMaterialTextures` the layers `0xcef2e0` `CollectMaterialLayers` stacks:

1. For humans the `face` material of a skin with these tones, else of one with the default skin tone. For pets the furs of the
   newest kind-5 record's genes (`AppendGeneLayers`), and an elder's grey hairs on top. The pet's left eye, a group of its own, is
   only its eye colour when there is one, else furs like the body's.
2. The overlays whose newest kind-3 record is above 0.5, one of each bin, by layer. Where a human's hair tone has none, the one of
   the tone's proxy, else the black one (grey for elders).

The composite then notes the part, the overlays (`cafOverlay%d`, each name with a comma after it) and the tones as properties.

- `// ORIGINAL-BUG:` marks: the mask's suffix is taken off by the length of the overlay's own material name (0xb5d5b6), so most masks
  with a suffix get the wrong name; a gene without a mask is looked up all the same (0xb5da28).
- Library code here, not hooked: `std::vector<BoneAdjust>` 0xcd9890, `std::vector<float>::operator=` 0xb465a0, `std::string !=`
  0x1cb9b5, the maps' 0x3cff20, 0xcfcd70, 0xce0450, 0xcdc120, 0xcdacb0, 0xcddae0, 0xcdbca0, 0xcdbdf0, 0xcfceb0, 0xcfcb90 and
  0x2eb8c0, the vectors' 0x38c9a0, 0x2040a0, 0x5ea94e, 0xb60960, 0xb60990 and 0xb91250.

## `nTSCASCore::cTSSimOutfitData`: what a Sim wears (`src/cas/cTSSimOutfitData*.cpp`, lanes 261222zp, 261222zx, 261223a and 261223y)

Status: **finished**, 136 functions `verified` in `db/status/cTSSimOutfitData.jsonl`.
Properties and lists are in `cTSSimOutfitData.cpp`, the skeleton and the model in `...Model.cpp`, the skins behind the lists
in `...Resources.cpp`, the stored form in `...Read.cpp` and `...Write.cpp`, putting clothes on the model in `...Dress.cpp`, the stored face in
`...Save.cpp`, slot 113 in `...Variants.cpp`, the skins found, kept and put on in `...Wear.cpp`, slot 12 in `...Copy.cpp`, slot 100
in `...Age.cpp`; free functions in `OutfitHelpers.cpp` and `BodyPartIds.cpp`.

A real class on its three interfaces (vtables `0xe8b25c`, `0xe8b430` at +4, `0xe8b444` at +8; `0x18c` bytes). Every outfit is
made by our constructor: through `Create` (`0xb98ce0`, the class object `0xac598eac`, hooked because its address is in
`COMDirectorData`'s table) or `cTSBinInfoFactory::CreateInstance2` (`0xb89520`). So no slot is hooked and there are no adapters;
the originals are trapped. Beside it only free functions with other callers are hooked, `PartsOfSpecies` (`0xb605c0`, also called
by the image's `0xcf8670`) among them.

- **Two maps of lists** (`+0x114` chosen, `+0x11c` overrides): `(category << 16) | part` → resource keys. The part comes first in
  every slot's arguments. `ResourceKeyVector` allocates through the allocator service.
- **Product** (slot 16): a 16-bit number worked out on first use (`+0x14a`). `ResolveProduct` (`0xba9fa0`) asks the content
  registry which package holds the outfit's key; an outfit with a creator has product 0.
- **Default skeleton** (slot 89): `<a|c|p|b>uskel` for people, `duskel` / `luskel` / `fuskel` for grown dogs, small dogs and cats,
  `wuskel` / `kuskel` for the young ones, plus `_cres`. A teen uses the adult's at a stretch of 0.94. For pets, ages 1, 2, 4 and
  0x20 count as young.
- **Lists in order** (`InsertByPriority` `0xb92f70`): a new key goes behind the skins of its own priority (slot 26 of the skin's entry,
  16 bits, signed) or a lower one; a key without an entry is only taken by an empty list. Setting a whole body's list empties those
  of the separates, and the other way round (`ErasePartKeys` `0xb93520`).
- **Parts by species** (`PartsOfSpecies`): a person has the first six; a pet a face, a body and accessories, with the ears and tail its
  body options name, or else ears up (not for a cat) and a long tail.
- **Reading the stored form** (slot 87, `...Read.cpp`) takes both numberings: `listcntStd` (`lss`/`lks`/`les` and `lso`/`lko`/`leo`) and
  `listcnt` (`ls`/`lk`/`le`, an override's part a byte up). Keys are places in the list saved beside the set, or, in an old set
  (which has `skeltype`), texts `type:group:instance`. An old pet has `allowedparts` instead of body options. `validparts` 0xff,
  from when there were eight, means all.
- **Stored form** (slot 86): a person's two maps share one numbering (`ls`, `lk`, `le`) and an override's part is moved up a byte
  in its map key. A pet's have their own (`lss`/`lks`/`les`, `lso`/`lko`/`leo`), followed by its second eye colour, body options,
  coat layers, names and coat shape. A zero second eye colour or body option removes the property.
- **Replacing skins** (slot 114): a list is kept only when every skin in it is installed, known to the catalog and made for the
  Sim's age and gender, the part and the category. Otherwise the catalog's first match (entry flag 4 needed) or a random one takes
  its place.
- **ORIGINAL-BUG**, slot 108: visits the model's nodes by the skeleton's count, so a smaller model is read past its end
  (`0xba3380`-`0xba33b1`). It does nothing with what it finds.

- **Dressing** (slot 90): a person wears a whole body or separates: the overrides decide first, then the chosen clothes, then the
  age (toddlers and babies: a body). `ApplyPart` (`0xba78d0`) puts top and bottom on together, whichever is asked for. When the
  chosen skins put nothing on, it wears the default clothes.
- **The keys to wear** (`CollectWornKeys` `0xb99440`): the override's list, else the category's own, else that of the category the
  part's value names; a face with clothes tried on takes the casual one's. `CollectDefaultKeys` (`0xb98d50`) asks the catalog, for
  a list that is missing or not installed: the skin with flag 4, else the first for a face, hair or a pet's coat. Hair that is not
  found is asked for again in the age's tone (grey for elders, else black), which the outfit then keeps.
- **Materials of a person's skins** (`WearHumanSkins` `0xba7d90`): each subset of the model gets the materials of the skins on it. One
  of type `SimSkin` is seen over the skin, so its subset gets a composite: the material of the Sim's skin there, those of what is
  painted on it (category 0x800), then the clothes' own. Hair's becomes `SimHair`. The rest are bound as they are. `top` and
  `bottom` are one. A young adult's face is never layered. A pet's skins (`WearPetSkins` `0xba9910`) only have the materials of their
  shapes built: the body part system does the others.
- **Kept skins** (`+0x128`): `TakeOffSkin` (`0xbaa020`) takes such a skin's shapes and extensions off the model but keeps them with
  the time, so that they can be put on again. Any other skin is undone for good. `KeepSkin` (`0xba6630`) makes one such, when
  `+0x14b` is on and a model is set (slots 102, 103): above ten, the one taken off first goes. `ReuseKeptSkin` (`0xba7cb0`) puts it on.
- **Becoming like another** (slot 12): the bits of `OutfitAspect` say what is copied. A person's hair of another tone is changed for
  the same family in its own tone when the catalog has that; a skin tone that is not installed becomes the game's second.
- **Another age** (slot 100): the skins of that age stored in the outfit's package (its face; a pet's body), hair of the same family
  or something like it (`FindMatchingHair` `0xb982a0`), what is painted on the skin, new clothes when asked. A young adult without a
  stored face gets one made: the adult's with the material of the teen's, saved beside that material.
- **Stored face** (slot 99): one set of models and skins for each age the Sim still has before it. A pet has only the baby's, the
  adult's and the elder's. The skins carry flag 1, so no other Sim is given them. Slot 93 makes the models: the skeleton's without
  its skins, with the face (a pet: each body part) and one more for each thing worn on it. Where a face's mouth or eyes have
  moved, a `bone_adjust` extension tells the animations.
- **Storing the models** (slot 94, `SavePartModel` `0xba53d0`): each model, each shape and a copy of each mesh go into the package
  under names that begin alike (`_cres`, `<n>_shpe`, `LOD<n>_gmnd`; no `LOD0`). The materials on them become copies too, with the
  Sim's own skin or hair in them. A shape's or a model's resource is then dropped from the resource manager's cache, so the next
  one to ask gets the stored one.
- **A Sim at random** (slot 98, `cTSSimOutfitDataRandom.cpp`): what the outfit does not have yet, by its valid aspects, is picked
  from the catalog among entries with one of the flags asked for and none of those ruled out. A person: any age but a young adult,
  a tone each for skin and hair, one hair for all clothes, a face with make-up and an archetype, then for each category a whole
  body as often as a top and a bottom. A baby without hair wears its head's skin as hair and gets no face. A pet takes an installed
  breed whole; without one, each part of its body gets an archetype and its coat one layer. The two generators, one for people and
  one for pets, are function-local statics seeded by the clock.
- **ORIGINAL-BUG**, slot 98: with no flags asked for and none ruled out every entry is taken but the tones, which are all refused
  (`0xb9d985`, `0xb9db45`), so the Sim gets the game's usual two.
- **Pet breeds** (`cTSSimOutfitDataBreeds.*`): the breeds installed are outfits in a bin of the collections' catalog (key
  `0x6c4f359d` / `0xff89b128`, id `0x2000`). `GetBreedBin` (`0xb5dea0`) makes the bin when there is none (`CreatePetBin` `0xb5ca30`: a
  package `petbreedbin` or `petcoatbin` in the folder an option names). `FindBreedOutfits` (`0xb5df00`) lists those for the pet's
  age, gender and species through `cBreedFilter`; the game's own `0xb5e100` still builds that filter, so its `Accept` (`0xb5e830`)
  is hooked and not trapped.
- **Looks as numbers** (slot 113): the place of a tone or eye colour in the game's own list (from 2; 1 is a custom one), or
  whether the face has an overlay of some subtype. Answers are remembered in a map (`+0x14`).
- **ORIGINAL-BUG**, slot 113: overlays after the one that answers the question are not looked at, and what they would have
  answered stays remembered as 0.
- **ORIGINAL-BUG**, slot 106: a loaded model that is no resource node ends it as if all was done, and later skins are left out.

### Not hooked
- Under 5 bytes: slot 27 `0xba9f90` (the stretch) and slot 28 `0xba7d40` (the skin tone).
- Folded with other classes' getters and setters: slots 1 `0x18e960`, 3 `0xb81760`, 5-7, 11 `0x147d00`, 21-23, 25, 29-31, 33-36,
  38-41, 45, 50, 51, 60, 66-69. The header gives the RVAs of the named ones.
- Library: `0x4f59e0` (45 B), which slot 86 calls, is `std::string`'s default constructor (length 0, capacity 15, empty).
  `0xb92ba0` (slot 113) is `std::map<uint32_t, uint16_t>::operator[]`, `0xb92240` (slot 79) `std::find` over resource keys.
- Library code met in slice 3, all instantiated by our containers: over resource keys `std::vector`'s range `insert` `0xb92290`,
  `operator=` `0xb92a70`, `_Insert_counted_range` `0x1d14c0` and growing insert `0x1d1370`; `std::vector<uint32_t>::_Resize_reallocate`
  `0xa5af90`; `std::map` of a part's keys: `operator[]` `0xb92c50`, `_Erase_tree` `0xb91850`; `std::map<cRZString, ...>::_Try_emplace`
  `0xb920a0` (the materials by subset); `std::vector` of counted references `_Emplace_reallocate` `0x38c9a0`; `std::sort` `0xb91e40`;
  the maps' `erase` `0xb91900`, `_Erase_tree` `0xb916a0` and `0xb917c0`, `find` `0x4a14b0`; `push_back` `0xbaa420`. `0xb990b0`,
  `0xba6630` and `0xb931c0` look like such code by size and neighbours but are the game's own.
- Library code met in slice 4A, never hooked: `std::vector`'s `_Emplace_reallocate` over pointers `0x18b860` and
  `0x38c800` and over `CoatLayer` `0x4f50e0` (folded with the genetics' weighted genes); the destructor `0x1f1f70` of a vector of
  counted references; `_Erase_tree` `0x37ee60` and `_Insert_node` `0x148bb0` of `std::set<GZServiceString>`; `std::string`'s
  constructors `0x14135c` and `0x15b640`, `append` `0x1603f0`, `assign` `0x144402` and `_Tidy_deallocate` `0x141455`.
  `0xb9f380` and `0xba53d0` look like such code to `dossier.py` but are the game's own.
- Library code met in slice 4B: `std::vector`'s `assign` over texts `0x49a3d0` and over `CoatLayer` `0x5dceb6`, its destructor over
  texts `0x38f1d0`; `std::map` over the part keys: `operator[]` `0x500480`, `erase` `0xbaa280`, `_Erase_tree` `0x4fe600`; the kept skins'
  `_Copy_nodes` `0xb912f0` and `_Erase_tree` `0xb916a0`; `vector::at` `0x704a20`. `0x57c700` (a key from its four words) is folded
  with other classes' and has callers all over the image.
- Only reached from our code: `0xba9f60` (`TakenOffEarlier`, for `std::min_element`), `0xb93420` and `0xb93470` (two filters'
  `Accept`), `0xb92d40` (a filter's deleting destructor).
- `0x4f5de0` (whether two ids are equal) is hooked by the genetics group; here it is the inline `IsSameId`.

## Catalogue bins, body part points and locked objects (`src/cas/cTSBinInfo.*`, `cTSBodyPartData*.*`, `cTSCASLockedObject*.*`, lanes 261222zzh and 261224zb)
Real classes with the compiler's vtables. `cTSCASCOMDirector` registers a factory for three of them, which is what is
hooked (`0xb8b2d0`, `0xcebbc0`, `0xcff0d0`). Everything else is in effect through the callers.

| Class | Size, vtables | Record type | What it is |
|---|---|---|---|
| `cTSBinInfo` | 0x5c, `0xe8ad14` | `0x6c4f359d` | one bin of a CAS or lot collection catalogue; a string-keyed property set |
| `cTSBodyPartData` | 0x2c, `0xeba0e4` | `0xcccef852` | points for the vertices of a Sim's body parts, by part id |
| `cTSBodyPartDataFactory` | 0xc, `0xeba300` / `0xeba320` | | reads and writes the above; built by `cTSCASBodyPartSystem::Init` |
| `cTSCASLockedObjectData` | 0xd8, `0xeba988` / `0xeba9c0` | `0x11db585b` | which vertex of the face each point of a worn mesh follows |

- **Bin properties:** `type` (one of 19 names, `kBinTypeNames`), `iconidx` and `stringsetidx` (places in the record's
  key list; older sets hold `icon...` / `stringset...` `restypeid`, `groupid`, `id`), `creatorid`, `sortindex` (signed, or
  unsigned from some tools), `flags`, `stringindex`. The product is not stored: a bin with a creator has product 0.
- **Part id:** kind (age), key (gender), level, part, a byte each from the lowest.
- **Body part record:** `u32` version, `u32` count and the ids, `'keye'`. Version 1: per id `u32` count and points,
  `'data'`. Versions 2 to 5: `u16` count and the palette of distinct points, `'mstr'`, per id `u16` count and `u16` indices,
  `'data'`; the points are relative to the starting body, and the body part system makes them absolute (`0xce9b30` for
  version 2, `0xce9e20` for later ones). The game writes version 5; a body without points throws (`ORIGINAL-BUG`).
- **Locked object data:** version 3. Version 2 added the links, version 3 the outerwear category (older everyday items get
  it on reading). `LockedObjectKey` (0x44 bytes: age, gender, species, part, level, skin tone, hair tone, family) says what
  it was worked out for; the resource's instance id is a CRC32 of it (`0xd01440`).

### Working a locked object out (lane 261224zb)
`cTSCASLockedObjectManager::CreateLockedObject` (`0xcfeee0`) makes the `cTSCASLockedObject` for the meshes worn on a
part; its points start as the data's.

- **Where the data comes from** (`FindOrBuildData` `0xd01440`): the manager's map; any package that has the key's resource
  (type `0x11db585b`, group `0x11db5861`); else the accessory cache is opened (`0xcfec80`: the path of application option
  `0x71dd9f92`) and asked; else it is worked out and saved there. With nothing worn the map keeps a null.
- **Anchors** (`Build` `0xcff2e0`, `cTSCASLockedObjectBuilder.cpp`): each point of the worn mesh hangs on the vertex of the part it
  lies on (kind 1; kind 5 when an animal's mesh of subtype 0 or 0xb also has its normal within 30 degrees), else on up to 3
  near ones (kind 0). When the overlay has a mask shape, only the points at one of its marked vertices (alpha above a half) do;
  the others hang on up to 5 near points of the mesh that do (kind 2). On an animal's face the teeth, tongue and eyes are left
  out (`0xb5b730`).
- **`ORIGINAL-BUG` marks:** the list of near anchors drops its last one for every nearer one, even while it has room
  (`0xcffcdb`, `0xd002b9`), so a point often has fewer than 3 or 5. The map's order (`0xcfe660`) asks whether *any* field is less,
  which is no strict order: the same key can be loaded twice.
- **How it follows** (`cTSCASLockedObject::FollowPart` `0xd02610`): a point on a vertex goes where the vertex is (kind 5: with its
  normal). One near vertices is moved as far as each of them is from where it was loaded, to the middle of the places that
  gives; then those near other points likewise. The bits of the kind are 1 (on a vertex), 2 (near points) and 4 (takes the
  normal). Afterwards `mPointIds` (vertex << 16 | group) say where in the shape's own geometry each point goes.
- UNKNOWN: which clothes the subtypes 0 and 0xb are.

### What is filed in a bin (`src/cas/cTSSimFragment.*`, lane 261223zq)
`cTSSimFragment` (0x74 bytes, vtable `0xe8ad90`, iid `0x0c560f33`, record type `0x0c560f39`, "BINX") files one object in one
bin. Finished: every slot, the constructor and the destructor are ours. The hook is on the factory `0xb8b2f0` that
`cTSCASCOMDirector` registers; `cTSBinInfoFactory` and `cTSBinCatalog::RenumberLayer` build theirs with `new`.

- **Keys:** the bin's, the object's (an outfit, a skin entry, a lot's object), the icon's, the string set's with an index
  into it, and the creator's (zero for the game's own).
- **Properties:** `iconidx`, `stringsetidx`, `binidx`, `objectidx` (places in the record's key list; older sets hold
  `icon...` / `stringset...` / `bin...` / `object...` `restypeid`, `groupid`, `id`), `creatorid`, `sortindex` (signed, or
  unsigned from some tools), `stringindex`.
- **Product:** not stored. The first `GetProduct` loads the object and asks it (`0xb90d60`, through `cITSBinableResource`,
  iid `0xb1096a8c`); `0xffff` when it has none to tell. Setting another object key makes it unknown again.

### Lists of names (`src/cas/NameVector.h`, lane 261223zq)
`nTSCASCore::NameVector` is the vector of `cRZString` in the game's `GZServiceAllocator` that the body part collectors fill
and that outfits, the Sim DNA and the Sim editors keep. One type for all of them: a list may be handed from one to the
other and grown or freed by either. `tests/cas_name_vector.cpp` passes lists between the original's functions and ours.

### Library code, not hooked
The dossier listed some of these as EA callees; the bodies are MSVC's STL.
- `std::vector::_Emplace_reallocate`: `0x41e030` (8-byte links), `0x2f5d10` and `0xcdaec0` (12-byte points and anchors),
  `0xb5b400` (subset materials), `0xcfd270` (0x30-byte `LockedMaterial`, `operator new`), `0xb5b2e0` (`uint32_t`).
- Other vector members: `0x194e60` (assign), `0xd049e0` (`vector<bool>::_Insert_n`), `0xcdc7f0` (reserve), `0xcfd180` and
  `0x2993a0` (resize), `0x2f6c80` and `0x1baaa1` (destructors), `0xcfd200`, `0xcfda90` and `0xa350a0` (destroy a range).
- `std::map`: `_Erase_tree` `0xcdb060`, `0xcdb120`, `0xcfd7f0`; `operator[]` `0xcfe5a0` and `0xcfe4f0`; `_Find_lower_bound` `0xcfd840`;
  `_Insert_node` `0x987aeb`; nodes from the allocator service `0x2040a0`.
- `std::vector::resize`'s growth `0xcfd8a0` (4-byte values) and `0xcfd970` (anchors), and its value construction `0xcfdb50`.

## `nTSCASCore::cTSBinCatalog` (`src/cas/cTSBinCatalog*.cpp`, lanes JG and 261223zzk)
Service `0x0c4f252f`, 0x98 bytes: which bins there are, in what order, and which fragments each holds. Every function of the
class is ours and nothing below it calls the image: its slots, its loading, index, gathers and pending outfits, and the
filters it builds. Hooked are the creator, the constructor and the type filter's constructor (`0xb644a0`, which the
image's `0x603904` calls too); the rest is reached only through those.

- **Sources** (`cTSBinCatalogLoad.cpp`): packages. `EnsureLoaded` opens "CustomCollections" in the collections folder and the
  base game's "fragments.package", then adds every open package in the folders of nine application options. Downloads count
  with their subfolders; of the shared downloads option only folders whose path ends in `skins\` or `bins\`
  (`cDownloadSegmentFilter`).
- **Bins** are filed by group and instance and shown in the order of their sort index. The eight types of group `0x0ffefefe`
  (instance `0x0ffe0000 | type`) are made and saved in "CustomCollections" when missing.
- **Fragments** (`cTSBinCatalogIndex.cpp`) are ordered by product, "layer" in the code: custom content (0) first, then the
  latest pack down to the base game, unknown (`0xffff`) last. Within a layer the sort index goes up, in layer 0 down.
- **The index** (slot 36) keeps each bin's fragments in memory. Without it every question reads the sources again. The persist
  system keeps a record per fragment (group `0x6d754ff5`: type, group and instance of its bin), so that a second read only
  loads the fragments of the bin asked for. A downloaded fragment that names no bin is deleted from its package.
- **Sort mode** (slot 37): 0 lists bin after bin, 1 layer after layer with the bins in order inside each. Only mode 1 keeps the
  positions, so without an index `FindFragment` finds nothing in mode 0.
- **Pending outfits** (`cTSBinCatalogPending.cpp`): one step per tick. The model; then hair, face, top, bottom and body,
  accessories: load, wait for the textures, put on; the same for a pet's ears and tails; then the variants of one shape per
  tick. A wait gives up after 10 tries (more than the 9 at `0x107c3e0`), or at the second while `TakePending` finishes an
  outfit at once. Putting a part on always waits its tries out, though the textures are there.
- **Original bugs kept:** `IndexFragments` (`0xb88380`) sorts the list it was handed instead of the bin's;
  `RenumberFragmentRange` (`0xb8adc0`) compares with the index a fragment had, not the one it was just given; the source
  `FindSegmentWithKey` hands out is never released; `LoadSources` never ends on a null source.
- `cTSCASBinFilter` (`src/cas/CASFragmentFilters.h`) derives from `cTSBinTypeFilter` in the original; ours still repeats its
  type word.
- **Library code, not hooked:** `std::sort` `0x72041d`, `std::map` and `std::set` members `0xb83c60`, `0xb84680`, `0xb851f0`,
  `0xb86100`, `0xb862d0`, `0xb86650`, `0xb86bb0`, `0xb872e0`, `0xb873d0`, `0xb874c0`, `0xb87590`, and `0x47ee50`, `0x653df6`,
  `0x22589e`.

## Special outfits (`cTSSpecialOutfitFragFilter`, `cTSCASSystem::SpecialOutfitItems`, lane 261224zc)

A special outfit is a bin of type 0x20000 whose fragments are the versions of one costume. `ApplySpecialOutfit` (0x5009b0) puts
on every version `SpecialOutfitItems` (0x503e20) finds for the Sim, from the type cache when it is kept, else from the bin
catalog. The filter (`src/cas/CASFragmentFilters.h`; built nowhere else) takes a fragment of that bin when its age, gender,
species and body parts fit the Sim's outfit, and its hair tone (skin tone too, when asked) is the Sim's or not given.

- The filter base's constructor 0xb64680 and destructor 0xb64720 stay hooked for the filters that are still game code; they
  give the bare base its vtable, and the caller sets its own over it.
- `CASItem`'s copy, destructor, vector growth and range copy (0x50c7b0, 0x500050, 0x4fe430, 0x4ff0c0) and the allocation
  0x31bf60 are hooked for the same reason (`CASItemAdapters`): 0x5f3dd7, 0x75616b and others still call them.
- `cTSCASSystem` keeps one reference into the image: 0x10f5194, which game code that is not ours also uses.

## The CAS system's words (`src/cas/cTSCASSystem.h`, lane 261226zg)

- `ApplyParts`, `ApplyMeshOverlay` and `FixOutfitPart` take an outfit **category** (`OutfitCategory`; as an index 0..12, 13 for
  every one but the skin tone, try-on and naked-overlay ones) and a **part** (`OutfitPart`). The `parts` argument of
  `FindSkinPart` and `FindMeshOverlay` is a category mask too.
- The three job queues build on each other: a new Sim (`NewSimJob`) or a child (`ChildJob`) gets its look and is followed by an
  `OutfitJob`, whose kind (`OutfitJobKind`) says which face skins are saved with the outfit. A job holds the neighbour, its
  character's definition and its outfit.
- `CreateChild` takes the parents' neighbour ids; `SetEditedSim` and `ReloadOutfits` take a family.
- The outfit steps show a face through the body part system: its tones, its stored face data (0xcccef852, instance 2, else
  1), then the material of the shape named "face".
