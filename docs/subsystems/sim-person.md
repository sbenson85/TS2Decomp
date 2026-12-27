# Sims as persons: genetics

## nTSGenetics::cTSGeneticsManager (lane 261222zn)

`src/ts/cTSGeneticsManager.*` (lifetime, DNA access, personality, star signs, Breed) and `src/ts/cTSGeneticsInheritance.cpp`
(what a child gets). The whole class: 12 slots, the steps of Breed and the small functions they call, 24 rows in
`db/status/cTSGeneticsManager.jsonl`. It hands out the DNA of the neighbourhood's sims and pets, makes DNA for those that have
none, and breeds a child's DNA and personality from two parents. The globals hold it (`cITSGlobals` slot 27); the factory is
registered in `src/rz/COMDirectorData.cpp`.

**Where the data lives.** DNA is a property set per neighbour id in the neighbourhood's genetic data table; `cTSSimDNA` is a
view of one set. The personality (star sign, aspiration, traits) is in the neighbour's Person Data, and in the person's while
the sim is on the lot.

### Genes

Each gene is a pair of texts, the dominant allele first.

| Gene | Holds |
| --- | --- |
| 1 | hair tone family keys (catalogue type 3) |
| 2 | the two skin tones a sim's own lies between |
| 3 | eye colour family keys (overlay subtype 3) |
| 5 | facial features passed on more readily: a list of region names |
| 6 | skin tone family keys (catalogue type 2) |
| 10 | pets: number of coat markings |
| 11, 15 | pets: lengths of the two string lists |
| 0x400 / 0x800 / 0xc00 + index | a marking's name / value / weight |
| 0x1000 / 0x1400 + index | the two string lists |

A neighbour without DNA gets its colours from the outfit in its character file: slot 28 skin tone, 29 hair tone, 30 eye
colour (`cITSSimOutfitData`; the generated interface still calls slot 30 `vf30`). Its facial features are random.

**Names that mislead.** `ValidateOrPickSkinKey` (`0xb5e590`, in `cTSSimDNA`) works on a *hair* tone key:
`GetExpressedHairTone` passes it gene 1 and it asks the catalogue for hair tones.

### Behaviour kept from the original
- `ORIGINAL-BUG` `0x4f8640`: a pet child's traits reach its neighbour's Person Data but not its person.
- `ORIGINAL-BUG` `0x4fa6f0`: a marking allele that parent A lacks is not replaced by B's; the other way round it is.
- Changed: `0x4f9f60` crashes on a neighbour without person data; ours answers false. The game makes none.

### Library code met on the way, not hooked
- `0x4f4e60`: `std::vector::_Emplace_reallocate`; `0x4f55b0`: `std::map<cRZString, std::vector<...>>` insertion (`0x4f5510`, `0x4f5560`: its helpers); `0x14be80`: string destructor.
- `0x4f59e0`: the default constructor of a `basic_string` on the allocator service.
- `0x38f1d0`: the destructor of a `std::vector<cRZString>` on the allocator service.
- `0x2cbb50`: a destructor for two counted pointers, folded across unrelated structures (`db/library-exclusions.jsonl`). Ours is
  `GenePair`'s.
- `0x148fb0`: the folded `AddRef` (slot 1); ours is an override with no hook.

### Left for other lanes
- `cITSGlobals::GetGeneticsManager` (`src/ts/cITSGlobals.h`) and `src/ts/cTSGlobals.h` still say `void *`. Once they say
  `cITSGeneticsManager *`, `src/ts/cTSNeighborManager.cpp` and `src/cas/cTSCASSystem.cpp` can drop their raw slot calls (slots 3,
  4, 6, 7, 8 and 10).
- `gscmisc::GuidEquals` (`src/simantics/PrimGenericSimCallMisc.h`) is a second copy of `SameKey` (`0x4f5de0`).

## Memories as the game shows them (lane 261225a)

`cTSMemorySimulator` (class id 0x2ce4569d, 20 bytes) turns the records a Sim keeps (`cITSPerson::CopyMoodEntries`; `MoodEntry` is
the memory record) into `cTSMemoryInstance` objects with written-out texts. Only `Create` 0x4993d0 is hooked.

- **`GetMemories`** clears the caller's list and pushes a memory a record, the last record first; a record whose object is gone or
  is no memory (definition type 0xf) is left out.
- **`cTSMemoryDefinition`**, one per memory object id, loaded on first use and kept until `Shutdown`: the catalog texts, the name
  and description for a male and for a female subject (string set `field 0x29`, and that plus 1; an empty one takes the
  other's), and the picture's key (0x856ddbac, the file's group, 1).
- **Texts:** `$Subject` becomes the subject's catalog name, `$Constant:table:index` a number of the memory object's constants; a
  constant that does not exist stays. A catalog name with `$Subject` past its first character would never end.
- **Aspirations:** person data 0x2e is the Sim's aspiration, and a memory record names the one it matters to
  (`GetAspiration`). Definition field 0x20 is the aspirations a memory matters to; field 0x21 is 0 for a good
  memory and 1 for a bad one.
- **Still unnamed** (`UNKNOWN` in the headers): the record's kinds 0 to 6 and its sixth word.

## Person data and fields named late (lane 261226zr)

- **Person data:** 0x44 ghost flags (what a ghost's routes ignore), 0x4a render display flags, 0x9e selection flags (bit 1: the
  player cannot select the Sim), 0xb0 / 0xb2 influence level and influence.
- **cTSPersonITS:** +0x2ec the current interaction is to be cut short (the animation primitives fade out), +0x5b6 the object the
  last animation was aimed at, +0x5e8 the chosen action's parameters, +0x5f4 its tree's eight arguments, +0x606 the influence the
  wants were last told about.
- **cTSRoute:** +0x40 / +0x44 the facing and speed a path starts with, +0xb4 / +0xb8 the most goals and samples of a search, +0x117 a
  person in the way does not rule a goal out, +0x126 / +0x128 the tag and seat of the place the chosen path starts at, +0x130 walls and
  fences are ignored.
