# Startup: stage 3, the static initialisers

Part of the startup notes (`docs/subsystems/startup.md`: what the subsystem is, the list of pages, open questions).
Read when working on an XC entry, a static object the image builds before WinMain, or its atexit thunk.

## Stage 3: the static initialisers

Structure pass by lane GL (2026-10-18). Facts: `db/initializers.jsonl` (one line per XC entry, written by
`tools/initializers.py`, which also still writes `db/static-initializers.jsonl`; `--kind K` lists one kind, `--rva`
one entry). Each line: slot, rva, kind, the globals it writes (direct stores and constructed objects), the globals it
reads, its constructors / other calls, its atexit registrations (thunk, the globals the thunk touches, its calls),
the class (from a vtable it stores, or a constructor's / destructor's name) with `class_slots` (done/total), the
subsystem (by the functions that reference what it writes), the status of what it calls, `ours`, and `after` /
`before` (order dependencies, below).

### The facts

The XC table 0xd9a724..0xd9b3a8 has 801 slots, 800 initialisers; between them they make 610 atexit registrations
(the destructors of the statics, run LIFO by the image CRT's `exit`). The entries are grouped by translation unit
(0x136e60..0x140ee0, then the CRT's own). By kind (`ours`: every game function it reaches has a status entry above
`mapped`; for inlined classes see `class_slots`):

| kind | n | atexit | ours | what it is | example |
|---|---|---|---|---|---|
| crt | 7 | 5 | - | the CRT's / STL's own state: `_set_new_mode`, `std::_Init_locks` (2), `_Fac_tidy_reg_t`, `_Init_atexit`, `__tzset`, ATL's module | slot 1 0x824715 |
| key-hash | 111 | 0 | 111 | a key from a string constant: `g = Crc24(name, 1) \| 0xff000000` (81, UI sound names, slots 384-464) or the pair `{Crc24(name, 0) \| 0xff000000, Crc32(name, 1)}` (30, audio and the four game modes) | 0x13d9ab, 0x13852c |
| std-string | 85 | 85 | 0 | a `std::string` constant: the library constructor, or inlined (the characters copied in; size and capacity are constant-initialised in .data; `operator new` first when longer than 15) | 0x1384bb |
| class-inline | 262 | 262 | 72 | an object whose constructor is inlined (it stores a known vtable): cRZString 135 (`class_slots` 31/33), cIGZAny 36, the pixel formats 56 (7/7: ours), cRZFastFixedAllocator2 21 (2/4), a few allocators | 0x138479 |
| container | 24 | 24 | 0 | an empty container: `std::map`/`set` head node (`_Buyheadnode`), hash buckets, pooled list heads (`RZBlockPoolAlloc`) | 0x13e293 |
| object | 147 | 107 | 20 | a class static by its constructor (ecx = the global): 55 by 0xaf6560 (a list of 28-byte strings from a literal), 27 by 0x57c3c0 (a 16-byte math value, then a constant stored), cRZCriticalSection 10, cRZRandom 5, ... | 0x138342 |
| atexit-only | 122 | 122 | 21 | a constant- or zero-initialised object: only its destructor is registered (73 free one buffer: empty vectors / strings; RZMemory 21) | 0x13e046 |
| value | 26 | 1 | 0 | a value from other constants, no calls (copies, float products) | 0x13cd08 |
| computed | 5 | 0 | 0 | a global set from a call's result | 0x1395b0 |
| registration | 9 | 4 | 0 | a call that registers something elsewhere (no global written here) | 0x13c790 |
| other | 2 | 0 | 0 | 0x138440, 0x138450 | |

By subsystem (top): framework-gz 143, rendering-gfx 89, ui-game 70, objects 57, command-parser 56, scenegraph 47,
cas 37, world-lot 27, animation 23; 152 have no subsystem (what they write is referenced only from functions without
one, mostly string constants and the 73 buffer destructors), 32 `unassigned`. Key-hash is ui-game 46, cas 36,
world-lot and audio the rest; std-string is objects 50 and unknown 34; class-inline framework-gz 86 (cRZString,
allocators) and rendering-gfx 83 (pixel formats); object command-parser 54 (the 0xaf6560 lists).

### Owning them, by kind

What "owned" means while the image is hosted: game code reads these statics at the image's addresses, so ours write
the image's storage (`GameAddress`), in the entry's own slot, with the same values; destructors go through the
bound image `atexit` (as WinMainBody's do), registered in the same slot so the LIFO order is unchanged. In the
standalone build the same objects become ordinary C++ statics of the code that reads them, and the compiler does the
registration.

* **Plain C++ statics (constants) in the standalone build:** key-hash (`const uint32_t`; constexpr once a constexpr
  CRC exists), std-string (`const std::string`), value (constexpr), and the constant parts of class-inline cRZString
  and cIGZAny. Hosted: our initialiser writes the value; strings are constructed in place by our STL (the same
  library code and layout: the STL is byte-matched) and destroyed by our thunk through the bound atexit. Strings
  allocate from the process heap on both sides (E1 facts), so a game-side assignment that frees ours is fine.
* **Statics of our classes:** class-inline and object, when the class is ours in the shape (`class_slots` full;
  ctor and dtor verified): our constructor at the image's storage, so the object carries **our** vtable. That is
  the one behavioural change owning brings (game code then calls our slots for that object), so only classes whose
  slots are all ours go first: the pixel formats (56 entries, 7/7), cRZCriticalSection (10, ctor 0x1af64e / dtor
  0x1af68a verified), cRZRandom (5), StringKeyParser::CrcTables (1), cRZString (135, lane GY: still hook-shaped, so
  its statics carry the game's vtable, every slot of which is ours or a verified folded body).
* **Containers and atexit-only:** our container type, empty, in place (layout = the library's); atexit-only becomes a
  `constinit` static whose destructor is ours (hosted: register our destructor thunk in the slot; the object's
  bytes are the image's file contents and stay). The pooled ones wait for the RZ pool allocator.
* **crt:** never owned. Hosted they initialise the image CRT's state, which image code uses; standalone our
  toolchain has its own. The host runs them as now.
* **computed / registration / other (16):** one at a time, when what they call is ours.

### The skip list (done: pilot below)

`winmainstart::RunInitialisersOwned(first, last, imageBase, owned, count)` (src/app/WinMainStart.cpp) is
`_initterm`'s loop with one change: a slot named in the owned list runs `run(arg)` instead of the image's pointer,
**only if** the slot holds `imageBase + imageRva` (another image build runs its own entry and counts as
mismatched). Every other slot runs as before, in order. The host's XC step under `[Startup] OwnStart=1/2` calls it
with `staticinit::OwnedInitialisers()` (src/app/StaticInit.cpp); `[Startup] OwnStatics=0` passes an empty list (to
bisect). Mode 0 is untouched (the image's own `_initterm`). The host logs `own start: 800 XC initialisers (N owned
by us)` and `own start: XC initialisers done (I image, O ours, M mismatched, U unused)`; expected now (after lane
GY) `800 XC initialisers (428 owned by us)` and `done (372 image, 428 ours, 0 mismatched, 0 unused)`.

How a test proves a skipped entry's effect is reproduced (the pattern for every kind):
1. The slot check: the image's XC slot holds the initialiser our table names (a wrong slot or RVA fails).
2. Per entry, on the mapped image: fill the entry's `writes` (and a margin around them) and every state its callees
   touch with junk, run the image's initialiser, capture; restore, run ours, capture; compare. The callees' state
   comes from their own difftests (for the keys: the CRC table block). Junk rather than zero, so a skipped store shows.
   With destructors: also run the image's atexit thunk and ours on the constructed object and compare (the image's
   `atexit` call itself needs a redirected callee in the original, as WinMainStart_Entry does for the CRT's).
3. The runner on a copy of the real XC table with only the owned slots kept: counts O = owned, 0 mismatched / unused,
   and the same globals as the image's entries run in slot order.
4. The runner against the image's `_initterm` 0x843514 on recorder tables (null holes; owned entries matching,
   mismatched, out of range, listed twice).

### Order constraints

* Slot order is kept by construction: an owned entry runs in its own slot, so everything before and after sees the
  same state as with the image's entry, and its atexit registration lands at the same point of the LIFO list.
* Direct data dependencies are rare: 2 entries load a global another entry stores (slots 364 and 799, each a value
  copy from the slot before it); none loads one a later entry writes (`after` / `before` in the facts). The walk sees
  only the entry's own loads.
* Indirect ones go through callees: the CRC tables (built lazily by the first Crc24 / Crc32, idempotent; slot 533
  `CrcTables::Initialize` builds them too), the allocators (RZMemory, the cRZFastFixedAllocator2 statics feed the
  pooled containers: own the allocator entries before their users, or with them), cRZCriticalSection objects used by
  later constructors. Check an entry's constructor for reads of other statics before owning it.
* Destructors: LIFO over XC plus WinMain's two statics (registered last, destroyed first). Owning keeps the order as
  long as each registration stays in its slot.
* Standalone: across our translation units C++ orders dynamic initialisation by link order only. Keep dependent
  statics in one translation unit (definition order) or behind a function-local static, and make constants
  `constexpr` / `constinit` so they have no runtime order at all.

### Done in this lane (pilot: the key-hash kind, 111 entries)

* `src/app/StaticInit.{h,cpp}`: the 81 name keys and 30 key pairs (slot, the image's initialiser, the storage, the
  name; each entry's code was checked against the single instruction pattern of its form), `InitNameKey` /
  `InitNameKeyPair` (our verified `StringKeyParser::Crc24` / `Crc32`, which build the tables on first use as the
  original's do), and `OwnedInitialisers()`, the skip list (both tables merged by slot at compile time; a
  static_assert keeps it one entry per slot, in order).
* `src/app/WinMainStart.{h,cpp}`: `OwnedInitialiser`, `XcRunCounts`, `RunInitialisersOwned`. `host/main.cpp`: the XC
  step uses it (`OwnStatics`, default 1). Not run in game (lanes don't); mode 0 unchanged.
* Tests (`tests/static_init.cpp`): `StaticInit_NameKeys` and `StaticInit_NameKeyPairs` (each entry against the
  image's initialiser in its slot, 9 start states each: tables unbuilt / built / junk with the flag set, junk around
  the storage; compares the storage window and the table block), `StaticInit_SkipListOnImageTable` (the runner on
  the real table's owned slots), `StaticInit_Runner` (against the image's `_initterm`, 400 rounds).
* Status: the 111 initialisers are `mapped` in `db/status/StaticInit.jsonl` (difftested, owned only under
  OwnStart=1/2): like entry / WinMain they move to `verified` with `"in_effect": "callers"` after a passing mode-1/2
  run and the rule for host-run start code; the only reference to each is its XC slot.

### Done in lane GQ: pixel formats, locks, randoms, values, std-strings (182 more entries)

* Owned (all `mapped` in `db/status/StaticInit.jsonl`, promoted with GL's after the mode-1/2 run): the 57 pixel
  format entries (slots 19-75: 51 constructed by our constructors, the five constant-initialised DXT objects whose
  entry only move-assigns the name "DXT"+n, the unknown format whose entry copies only the seven characters
  "UNKNOWN"), cRZCriticalSection x10, cRZRandom x5 (`src/app/StaticInitObjects.cpp`); 25 of the 26 `value` entries
  (`StaticInitValues.cpp`: a small op table, sources read from the image's .data, .rdata constants as literals;
  slot 104 0x1383b4 is misclassified: it calls five imports (a named kernel object from a process-specific name, then
  mapped) and registers a destructor; left to the image); all 85 `std-string` entries (`StaticInitStrings.cpp`).
* The std-string kind is three forms, not one: 31 library constructions of " \t\n\r" (`basic_string(const char *)`
  0x141136; thunk `_Tidy_deallocate` 0x141455), 32 constant-initialised short strings whose entry copies only the
  characters (size and capacity 15 are in .data, the terminator is .data's zero), 22 long strings (17-31
  characters) whose entry allocates capacity + 1 = 32 bytes (0x141344), copies the characters and terminator and
  stores only pointer, size and capacity 31. The forms and texts came from running each image entry on junk with
  two patterns (which bytes it writes), then are checked per entry by the difftest. Allocator: both sides use the
  process heap (E1), so the game freeing or reassigning one of our strings is fine.
* Destructors: our own thunk per entry (a template per table index), registered through
  `staticinit::BindAtExit` / `BoundAtExit()`: default our CRT's `std::atexit` (standalone); the host binds the
  image CRT's atexit (`ImageAtExit`) under OwnStart=1/2, so the image's `exit` runs them in the original slots' LIFO
  order. Pixel formats: the class's deleting destructor with flags 0 (BaseT vtable, name emptied); locks:
  `cRZCriticalSection::Destruct`; strings: `std::string`'s destructor.
* Behaviour change by design: owned pixel formats carry our vtables from the start (as with mode 0, where the
  image's entries call our hooked constructors); the DXT and unknown objects keep the image's vtable until
  ImageStore adopts them, as before. The cRZRandom entries call `ConstructAt(-1, site)` with the image's call site
  (entry + 12), so the host's seed control (TS2HOST_SEED) covers them.
* Tests: `tests/static_init_objects.cpp` (PixelFormats, Locks, Randoms, Values, Strings: each entry against the
  image's in its slot, junk start states, construction + registration + the thunk run + frees; OwnedList: one per
  slot, 293 in all; ObjectsOnImageTable: the runner over the real table's GQ slots, 152 registrations, values equal,
  the LIFO exit frees the same blocks). GL's `StaticInit_SkipListOnImageTable` now covers the key kind only.
* Left: `class-inline` cRZString (135, needs its last two slots: done by lane GY below), cIGZAny 36, the
  cRZFastFixedAllocator2 / pooled containers (wait for the RZ pool allocator), `object` 0xaf6560 lists (55) and
  0x57c3c0 values (27), `atexit-only` (122), container (24), computed / registration / other, value slot 104.

### Done in lane GY: cRZString's last two slots and its 135 statics

* **The slots.** cRZString is now 33/33: slot 11 (0x1ad030, `mov eax, [ecx]; jmp [eax + 0x30]`, the reference form of
  IsEqual forwarding to slot 12 through the string's own vtable; folded with five other classes' slot 11, so not hooked,
  like the class's folded slots 1, 5/6, 7) as `cRZString::IsEqualForward`, and slot 33 (0x1cbea8, the vector deleting
  destructor: bit 1 = a `new[]` block, elements destroyed last first, bit 0 frees) as `cRZString::DeletingDestruct`,
  hooked. Tests `tests/rz_string_slots.cpp` (slot 12 recorded through a copied vtable; single strings and blocks of 0-5
  with every flag combination, frees in order). Byte match of 0x1cbea8: 0.375 (the EH frame around the CRT's vector
  iterator call), so difftest.
* **Real class (lane 261201o).** `class cRZString : public cIGZString`: the members are the slots' overrides, the
  compiler's constructors store `ts2_cRZString_vftable` (paired with 0xd9b470 in `tests/vt_pairs.cpp`), slot 33 is the
  virtual destructor; the four `Construct` forms are the hook targets of the constructor RVAs (0x144f5b, 0x14116d,
  0x144f2a, 0x141eb3), `Destruct()` the thin wrapper. The substring constructor 0x141eb3 lost its byte match: the
  image stores the vtable after the string and the count, our compiler first (no source shape reproduces the older
  order), so it rests on its difftest (`tests/rz_string_mutate.cpp`). The paragraph below is the state before.
  Callers: inline builders (string, table, count stores) become `::new (p) cRZString(args)` or a member initialiser
  (the inline-only forms `(text, length)` and `(std::string)`); a holder with a plain cRZString member drops its
  hand-written destructor. About 40 sites in gz, sg, cas, ts and ui were converted (game-table builders included: their
  strings now carry our table, which `tests/vt_pairs.h` pairs). What is left (`grep -rn "mVTable = .*cRZString" src`)
  is not mechanical: raw byte builders and memcpy'd table words (the sg anim classes, IKFields.h, cSharedChannel*),
  try/catch around the string with the table stored after (cSharedChannelCubicKeys*, nTSSGChannelFunction),
  hand-built heap forms (StaticInitRZStrings, cGZDBSegmentPackedFile), temporaries whose destructor rewrites the table
  (cTSSimDNA, cTSTreeProperties), lookalike structs with their own vtable field, table-word compares by constant, and
  holders keeping the word in a field (cAnimatable, cObjectClass, cGZPersistDBSegmentMultiPackedFiles). The
  transitional `cRZString::mVTable` property serves only these and goes with the last of them.
* **Not the standalone shape.** The class is still hook-shaped (non-virtual members on the game's vtable). Taking it to
  the shape is a project of its own: cRZString is used as a raw struct in ~180 source files (`Construct()` on embedded
  members, unions), and the image inlines its constructor at a few thousand sites (`tools/xrefs.py 0xd9b470`), so most
  game-built strings keep the game's vtable whatever our constructor stores; many groups' tests compare objects with
  embedded strings byte for byte, vtable word included. Owning the statics needs no shape: our constructor stores the
  game's vtable exactly as the image's entries do, so owning them changes nothing the game can see.
* **The statics** (`src/app/StaticInitRZStrings.cpp`, `staticinit::InitRZString`): 135 entries, 219 strings: 128
  single strings, 5 arrays of cRZString (13, 30, 23, 8, 4) and 2 arrays of 36-byte {cRZString, dword} pairs (9, 4; the
  pair's destructor 0x1d99b0 is cRZString's inlined, the dword is a constant: 0/1/2 or a float). Four element forms
  (`staticinit::RZStringForm`), found by running each image entry on junk with two patterns: **Construct** 139 (the
  library constructor's result: union zeroed, characters, terminator, a long text in a block of `size | 15` + 1;
  vtable; refcount 0: ours is `cRZString::Construct(text)`), **Heap** 52 (a long text inlined without zeroing the
  union: block of capacity + 1, pointer / size / capacity, vtable, refcount 0; union bytes 4-15 left), **Characters**
  17 (constant-initialised in .data but for the characters: only those are copied), **None** 11 (constant-initialised
  whole, an empty string: nothing written; 9 entries only register the destructor). Slots 643 and 644 also store the object's
  address in a pointer global (0x10fae58, 0x10fae5c), and register their thunk before constructing. Our thunk per
  entry runs our `cRZString::Destruct` on each element, last first, registered through `BoundAtExit()` in the slot.
* **Tests**: `StaticInit_RZStrings` (each entry against the image's in its slot: the file's bytes and three junk
  states with only the None / Characters capacity kept; built bytes, long texts by content, the alias, one
  registration, the thunk's result and its frees in order by element), `StaticInit_OwnedList` (428 in all),
  `StaticInit_ObjectsOnImageTable` (now with the cRZString slots: 287 registrations, the same frees). 13 mutants
  killed (forms, sizes, refcount, alias, the pair's dword, thunk order and index, the merged list).
* **Status**: the 135 are `verified`, `"in_effect": "callers"`, trap `Startup.OwnStart=1,2&Startup.OwnStatics=1`
  (803 traps). **For the coordinator**: a mode-1/2 run should log `800 XC initialisers (428 owned by us)` and
  `done (372 image, 428 ours, 0 mismatched, 0 unused)`; mode 0 is unchanged except the new hook on 0x1cbea8.
* **Left** in class-inline: cIGZAny (36), cRZFastFixedAllocator2 (21) and the few allocators.

### Done in lane GZ: the cIGZAny statics (36 entries)

* The form (each image entry run on two junk patterns, `StaticInitAny_Form`): all 36 are `push thunk; call atexit;
  pop ecx; ret`. The objects are constant-initialised in .data (vtable and value in the file); the entry writes
  nothing, the thunk (`mov [object], 0xd9c654; ret`, 11 bytes) is the inlined destructor storing cIGZAny's vtable.
  initializers.py calls them `class-inline` (cIGZAny, `class_slots` 1/1) because the thunk stores that vtable; by
  their effect they are `atexit-only`. The classes come from the vtable word in .data: AnyBoolean 20 (slots 171,
  174-184, 190, 337-338, 694, 696-697, 780-781), AnyUint32 11 (326-328, 339-342, 690, 692-693, 770), AnyFloat32 5
  (687-689, 691, 695). Most sit in 12-byte rows {pointer, value} (174-184, 687-697), read by the light-map manager,
  the effects manager, the pattern code and cTSCommonSystem::OnTick.
* The three classes in the standalone shape first (`src/gz/cGZAny.h`, namespace gz; `src/gz/cIGZAny.h` the interface,
  global as its RTTI): real classes deriving from cIGZAny, every slot an override, slot 0 the compiler's deleting
  destructor (the folded 0x14c5f0 / 0x1bedcb in the image), AnyFloat32's Assign the folded 0x1bf068. Hooks point at
  `gz::AnyAdapters<V>`. The global structs AnyUint32 / AnyBoolean / AnyFloat32 stay as the layout of objects the
  game builds inline with its vtables (about 700 code sites store these vtables; none compares them: every
  reference is a store or a register load for one), used by cTSSaveGameInfo and the property-set serializers. Our
  Clone returns our class, so clones of game-built values carry our vtables too.
  Pitfalls: the classes are `struct`s, as the original's RTTI (`.?AUAnyBoolean@@`): matchcheck v8 ties our vtable
  to the original's only by the full name (AU vs AV). `virtual ~cIGZAny() {}`, not `= default`: with a defaulted
  destructor MSVC drops the store of cIGZAny's vtable that the originals leave in a destroyed object (the slots test
  and the statics' thunk test catch it). Clone is `new X(*this)` (the compiler's null test after operator new).
  Byte matches: 11 of the 14 hooked slots MATCH through their adapters (v8); AnyFloat32::Clone 0x1bef35 lost its
  match (/O1 joins the null path through edx), Compare 0x177b70 / 0x14e5b0 never matched: difftested. The folded
  0x14c5f0 / 0x1bedcb / 0x1bf068 are `verified` unhooked (our vtables' slots, as other folded slots in the shape);
  AnySint32 and AnyAny, which share 0x1bedcb / 0x1bf068, are still hook-shaped.
* Owned (`src/app/StaticInitAny.{h,cpp}`): a table {slot, entry, object, thunk, kind, value}; `InitAny` constructs
  our class in place (our vtable, the same value; an AnyBoolean's three bytes after the value untouched) and
  registers its thunk (our destructor, qualified: our cIGZAny vtable stored) through `BoundAtExit()` in the slot.
  Behaviour change by design: the 36 objects carry our vtables (all six slots ours). Standalone, each becomes a
  `constinit` static of its class.
* Tests: `tests/static_init_any.cpp` (Form; Entries: each against the image's in its slot, the file's object with
  junk margins and junk padding, built and destroyed windows with vtable words as codes, no frees; OnImageTable: the
  runner over the 36 slots, LIFO exit); `StaticInit_OwnedList` counts them (36); `tests/gz_any_shape.cpp` (the
  classes through our vtables, the adapters on trap vtables).
* Host log expected after GZ alone: `800 XC initialisers (329 owned by us)`, `done (471 image, 329 ours, 0
  mismatched, 0 unused)` (lane GY's cRZString entries add to both).

### Done in lane HC: the atexit-only entries (109 of 122)

* **The form** (each image entry run on two junk patterns, `StaticInitAtExit_Form`): all 122 are `push thunk; call
  atexit; pop ecx; ret` and write nothing; the object is the image's file contents, and the thunk is its destructor,
  inlined or a tail jump to a function. Grouped by what the thunk destroys (the file's state checked too):
  * **std::string** 72: `_Tidy_deallocate` inlined (free when the capacity is above 15, then size 0, capacity 15, the
    first character zeroed). In the file: capacity 15, 70 hold `" \t\n\r"` (the same per-unit whitespace constant
    lane GQ found constructed by 31 other entries) and 2 `"\/"`. initializers.py's "73 free one buffer" counted slot
    225 with them: that one is a vector.
  * **std::vector** 3, trivially destructible elements: 4 bytes (slot 225, the neighbourhood code's), 8 bytes (730,
    731, the scenegraph's): zero in the file. Our `std::vector<uint32_t / uint64_t>` destructor: the same `_Tidy`.
  * **A fixed-size pool's chunk list** 21 (initializers.py's "RZMemory"): the word at the object heads a list of
    RZMalloc'd chunks linked through their first word; the pool also keeps its element size and chunk bytes at -8 / -4
    and its free list at +4 (the allocation, e.g. 0x9e0bb0: a chunk of `chunk bytes + 8` when the free list is empty).
    The thunk unlinks each chunk and frees it with RZFree (verified; ours `RZMemory::Free`). Zero in the file.
  * **References** 12: Release (slot 2) of a held cIGZUnknown when not null, 5 (366, 367, 383, the terrain paint
    tool's; 635, 636, cGZSndEa's); 6 (537-542, the animation code's) whose class has cIGZUnknown as a virtual base
    (the pointer adjusted by its vbtable's second word first); 1 owning pointer (762, the crash reporter's annotations
    object from StartCrashReporter, replaced): its deleting destructor (slot 0, flags 1). Null in the file.
  * **comutil's `vtMissing`** (764, 0x1083278): a VARIANT {VT_ERROR, DISP_E_PARAMNOTFOUND} in the file; the thunk is
    `_variant_t`'s destructor, VariantClear (oleaut32, the IAT entry 0xd9a474).
* **Owned** (`src/app/StaticInitAtExit.{h,cpp}`): a table {slot, entry, object, thunk, kind}; `InitAtExit` writes
  nothing and registers our thunk (one per row, by index) through `BoundAtExit()` in the slot; the thunk runs our
  destructor of the kind on the image's object (`std::destroy_at` of our STL's string / vector, the chunk loop with
  `RZMemory::Free`, `cIGZUnknown::Release` through the object's vtable (a `virtual cIGZUnknown` view class for the
  vbtable adjustment), slot 0 through `VirtualCall`, `VariantClear`). Standalone: constinit statics of those types.
* **Tests** (`tests/static_init_atexit.cpp`): Form (above, plus the file's object per kind and the string texts);
  Thunks (the entry and its registered thunk against ours, per kind 5-8 start states with junk margins: short strings,
  heap strings and vectors of both block schemes (below and above 4096 bytes, the aligned big-block form), chunk lists
  of 0-6 chunks, fake objects logging every vtable call (thiscall, and stdcall COM objects in VT_UNKNOWN /
  VT_DISPATCH variants), vtMissing, VT_I4 / VT_R8; compared: the window, each side's frees (exactly its own block),
  the calls; the pools: the image's RZFree redirected to a logging HeapFree, ours into a real allocator whose next
  allocations give back exactly the chunks); OnImageTable (the runner over the 109 slots: 109 ours, 109 registrations
  each, the same objects after the LIFO exit). `StaticInit_OwnedList`: 573 in all.
* **Status**: the 109 are `verified`, `"in_effect": "callers"`, trap `Startup.OwnStart=1,2&Startup.OwnStatics=1`
  (948 traps). callers.py saw one unconfirmed byte match, a "call" to slot 133's entry 0x138870 at 0xcf035c: the e8 is
  the displacement byte of `cmp edi, [ebp - 0x18]` at 0xcf035a; recorded in its `callers_handled`.
  Mutants (filter StaticInit): 9 killed (a string row as a vector, a virtual-base reference as a plain one, a string's
  storage off by 4, only the first pool chunk freed, the deleting destructor's flags 0, VariantInit for VariantClear,
  AddRef for Release, every entry registering thunk 0, the kind missing from the merged skip list); an 8-byte vector
  row as a 4-byte one survived, equivalent (both free the same block with the same byte count whenever the span is a
  multiple of 8, as a valid vector's always is).
  **For the coordinator**: a mode-1/2 run should log `800 XC initialisers (573 owned by us)` and `done (227 image, 573
  ours, 0 mismatched, 0 unused)`; mode 0 is unchanged.
* **Left: 13 atexit-only entries whose destructor isn't ours yet** (none has a status entry):
  * slot 11 (0x13e046): 0x1b5324 on 0x10df6cc: `[this+4]`'s slot 2, then the result's deleting destructor (an
    owning holder of some kind; class unknown).
  * slot 12 (0x14094a): 0xc6c66a on 0x1103054: a {first, last, end} buffer freed through 0x1be435 (an allocator's
    free(pointer, count), the 0xc6c... module).
  * slots 99, 100 (0x138317, 0x13830b): 0x1bd611 / 0x1baaa6 on 0x10cb000 / 0x10caffe: library-module holders
    (FreeLibrary through the IAT entry 0xd9a120 on a cached module handle, which is then zeroed), framework-gz.
  * slots 136, 137 (0x1388b0, 0x1388c0): `vector<cRZString>::_Tidy` 0x1441eb (our cRZString destructor is verified;
    the vector instantiation isn't in db/library-matches.jsonl).
  * slots 166, 220, 224: vectors with destructible elements (12-byte elements through 0x2b3600; 0x468fd0; 0x4ac010:
    the `_Destroy_range` of their element types).
  * slots 502, 523, 525, 529: 0x87d6e2, 0x98742c, 0x992516 (FreeLibrary again), 0x99936e (with a flag byte set first):
    framework-gz / third-party module code.

### Done in lane HD: the object entries (97 of 132)

* **The forms** (each entry's code and its thunk read; the values and arguments from the pushes, stores and movaps
  sources; every row then checked against the image's entry by the difftest). initializers.py's 147 `object` entries were
  132 not ours (lane GQ owned the 15 locks and randoms); grouped by constructor:
  * **Name tables** 55 (the "0xaf6560 lists"): `push array; mov ecx, object; call 0xaf6560` (NameValueTable::Construct,
    verified): a `vector<pair<std::string, uint32_t>>` from a null-name-terminated {name, value} array (1-43 names; 50
    arrays in .rdata, e.g. the light type names at 0xdbd4c0, 5 in .data: 699, 706, 712, 717, 719), sorted; thunk the
    vector's destructor, `jmp 0x3c6bf0` (Tidy, verified) in 46, inlined in 9. Mostly the command parser's (582-620).
  * **Floats** 27 (the "0x57c3c0 values", slots 289-316 but 297): `call 0x57c3c0` (StaticObjectStub, touches nothing),
    then three dword stores (19) or a 16-byte movaps copy from .rdata (7) or xorps zero (298): axes and colours (0, 0.5,
    1, -1). Constants: the table holds them as float literals.
  * **cRZDate** 2 (96: the epoch, read by cRZTime; 97: day 0xc22d): `ConstructDays(days, 0)` (the class's three slots
    verified; it keeps the game's vtable, as the image's entries' hooked constructor stores). No destructor.
  * **cRZFileName** 2 (197, 680): the default constructor 0x1c7f30 is five `cRZString()` (0x144f5b, verified); thunk
    `jmp 0x1c0eb2` (Destruct, verified). 0x1c7f30 itself has no status entry: ours constructs the five strings in place.
  * **A flag byte** 2 (507, 508; initializers.py's "cBlockCommand", from the shared empty destructor): 0x90a915 is
    `mov byte [ecx], 1`; thunk `jmp 0x140fe0` (`ret`). **cRZStopwatch** 1 (132): `Construct(4)`, thunk 0x140fe0 too.
  * **CrcTables** 1 (533): `jmp 0x9cbb60` (Initialize, verified). No destructor.
  * **Slot 212**: 0xc0a664 zeroes four dwords: a vector of 20-byte trivially destructible elements (thunk 0xd92580, its
    destructor inlined) and a word after it.
  * **Fixed-size pools** 5 (509-511, 637, 638, the windowing code's): 0x945bd6 (ret 4) stores max(size, 4) at +0 and
    that times 128 / 32 / 16 (below 0x200 / 0x800 / above) at +4; the chunk list at +8 is the file's zero. Thunk `jmp
    0x940e4e`: each chunk unlinked and RZFree'd (as lane HC's PoolChunks, at +8).
  * **std::list + cRZCriticalSection** 1 (110, network-web): 0x1ce3f3 = the library `list<uint32_t>` constructor and
    cRZCriticalSection at +8; thunk `jmp 0x1ce437`: the lock's destructor, then the list's `_Tidy` (library).
* **Owned** (`src/app/StaticInitConstructed.{h,cpp}`): a table {slot, entry, object, thunk, kind, argument, floats};
  `InitConstructed` builds the object with our code (the verified constructors, our STL, the few stores of 0x90a915 /
  0x945bd6 / 0xc0a664 written out) and registers our thunk (one per row) through `BoundAtExit()` in the slot when the
  image's entry registers one (67 of 97). Behaviour: the same objects; cRZDate and the cRZStrings carry the game's
  vtables, as with the image's entries. The name tables read the image's {name, value} arrays (GameAddress): standalone
  they become our own arrays.
* **Tests** (`tests/static_init_constructed.cpp`): Entries (each against the image's in its slot, 3-7 start states:
  the file's and junk with 8-byte margins; the CRC block with the built flag clear and set; pools with 0-6 chunks;
  slot 212 also destroyed live in both block schemes; compared: the registration (none / exactly the named thunk), the
  object as built (name tables by count, capacity and element texts and values; the list-and-lock by its ring and the
  lock block's fields), after the thunk, the blocks freed; pools as lane HC's), OnImageTable (the runner over the 97
  slots, per object after the run and after the LIFO exit). `StaticInit_OwnedList`: 670 in all.
* **Status**: the 97 are `verified`, `"in_effect": "callers"`, trap `Startup.OwnStart=1,2&Startup.OwnStatics=1`.
  Mutants (filter StaticInit): 17 killed: a name table's array off by one entry, the last float not stored, one float
  value, the date's year, a file name's fifth string not constructed, the flag's value, the stopwatch's mode, slot
  212's extra word left, a pool's chunk bytes above 0x800, the pool thunk freeing only the first chunk, the list-lock
  thunk leaving the lock, the lock not constructed, every row registering, every row registering thunk 0, a name table
  not destroyed, the CRC tables not built, the kind missing from the merged skip list. **For the coordinator**: a mode-1/2 run should log `800 XC initialisers (670 owned
  by us)` and `done (130 image, 670 ours, 0 mismatched, 0 unused)` (with the other lanes merged since, more); mode 0
  is unchanged.
* **Left: 35 object entries whose constructor or destructor isn't ours yet**:
  * slot 3 GeneralAllocator (constructor 0x1c655d verified, destructor 0x1c66c9 not); slot 536 cRZCallbackThread
    (destructor 0x9cfac2 not); slot 8 cRZStd (constructor verified, its three slots unmapped).
  * pooled containers 15 (RZBlockPoolAlloc: 0x177350 x6 565/570/571/578/621/622, 0x17acf0 x5 566/568/572/579/580,
    0x15b7e0 573/574, 0x54e250 569, 0x16de90 576) and 6 on cRZFastFixedAllocator2 pages (0xa368d0 560-563, 0x2051d0
    112, 0xaa4930 575): wait for the pool allocators.
  * imports 5: 93 / 94 (0x1af60a / 0x1afb32: kernel32 entry points looked up, thunk FreeLibrary), 102 / 103 (0x1c0d9b
    / 0x1c4830: more lookups), 105 (0x1c8d8e: the stopwatch calibration, QueryPerformance*, thread priority).
  * one each: 134 (0x26bbb0: memset and slot 33 over a vector at 0x10d8ca0), 675 (0xb094b0: a vector of 27 pairs
    through 0xb08f50 / 0xb09010), 754 / 755 (0xc696d9 / 0xc696ce: a class with vtable 0xe9e7ac), 769 (0xc94c78), 773
    (0xcac2b0: objects with virtual bases).

### Done in lane HF: containers, registrations, computed, other, value slot 104 (36 of 41)

* **The forms** (each entry and thunk read, then checked per entry by the difftest from junk). initializers.py's kinds
  are rough here: 5 of the 9 "registration" entries are an `eh vector constructor iterator` over an array (3 std::pair
  of strings, 401 / 14 game objects, 12 cRZString), 5 parse a GUID text (0x4f8eb0); 2 "container" entries write
  nothing (atexit-only vectors); 2 "other" are empty functions.
  * **Trees** 17 (std::map / std::set): the entry stores only the head node (`_Buyheadnode`, or inlined), the count is
    the file's zero; the thunk is `_Erase_head` / `~_Tree`. Element types by the node size and the node free: int,
    pair<int,int>, pair<float, 12 / 4 bytes>; slot 526's 44-byte and 645's 36-byte elements hold a **cRZString** (at +0 /
    +4) whose teardown the node free runs (0x9626b2 / 0x1baba2: vtable stored, string tidied): the library matches name
    these `Blob4<N>` instantiations, but the reloc targets (the element destructor) differ, so a library name does not
    say the element is trivial. Read the node free before choosing a type.
  * **Hashes** 2 (std::unordered_*: {max load 1.0f, list, buckets x16, mask 7, max index 8}): slot 512 calls the
    `_Hash` constructor (every word written), elements {cRZString, dword} torn down by 0x1d8450; slot 729's constructor
    is inlined and leaves the list's count to the file, elements {std::string, cIGZUnknown *} (0xb0d300: Release, then
    the string).
  * The NameValueTable (478, 0xaf6560: ours) whose thunk 0x731ee4 (the library match says vector<Blob4<28>>) does
    destroy the strings (`_Destroy_range` 0x72e80d). Arrays: 109 (3 pair<const string, string>), 733 (12 cRZString,
    `Construct()` / `Destruct()`), destroyed last first.
  * Computed: 363 / 798 `(float)tan(c)`, 524 `1.0f / (float)log(2.0)` (0x83a4d0 is the CRT's SSE2 log: bit-exact for
    this input by the test; not yet in crt-equivalents.jsonl), 765 the CPU feature flags (0xee0d1: GetVersionExA,
    CPUID; only called from its entry). Value slot 104: the cRZTimer section {mapping, view} at 0x10cb638 (a named
    8-byte mapping "cRZTimer<pid>"; read by cRZStopwatch::MeasureFrequency; ORIGINAL-BUG: a failed MapViewOfFile is
    not checked before the view is zeroed). The GUID entries 317-319, 323, 324.
* **Owned** (`src/app/StaticInitContainers.{h,cpp}`, `staticinit::InitHF`, one table): containers are our STL's types
  built in a local and stored word by word (only the words the image's entry writes; the nodes and buckets point at
  the head node, never at the container, so the words can move); thunks by table index through `BoundAtExit()`. The
  elements with a cRZString use our verified `appctor::DestroyElement` as their destructor. New: `src/misc/HexParse`
  (0x1b0e2c ParseHex32, 0x4f8eb0 ParseGuidText, both hooked, verified by difftest; 60 callers reach them).
* **Tests**: `tests/static_init_containers.cpp` (Entries: junk and file states, pointers compared by what they point
  at, the thunk on live objects with elements, long strings and fake referenced objects: frees in order, calls;
  Empty; CpuFeatures with GetVersionExA faked; TimerSection with the imports bound to the real kernel32: fresh,
  existing and name-taken cases; OnImageTable), `tests/misc_hex_parse.cpp`. `StaticInit_OwnedList`: 609. Mutants: 18 +
  1 + 7 killed (lists in the status notes).
* **For the coordinator**: a mode-1/2 run should log `800 XC initialisers (609 owned by us)` and `done (191 image, 609
  ours, 0 mismatched, 0 unused)` with HF alone on top of HC (lanes HD / HE add to both); mode 0 gains the two
  hexparse hooks.
* **Left (5)**, each waiting on a destructor or constructor that isn't ours:
  * slot 135 (0x138880): 401 objects of 0x7c, ctor 0x26bc20, dtor 0x257860 (`mapped`: two std::strings and a cRZString
    vtable at +0x20; owner unknown).
  * slot 218 (0x13a970): 14 objects of 0x14 of a class with vtable 0xdc3adc (base 0xdca568: ctor 0x47e000 reserves
    0x10 through 0x47eb80; dtor 0x416c60 -> 0x47e260).
  * slot 223 (0x13aa30): an unordered map of 0x80-byte values whose destructor 0x4ad0f0 holds two cRZStrings and two
    nested containers (0x218cf4 at +0x48, 0x4acfe0 at +0x60).
  * slot 527 (0x13e405): a std::list (node 0x40) of 0x38-byte objects destroyed by 0x999001 (a class's scalar deleting
    destructor, flags 0: a cRZString at +8).
  * slot 193 (0x1395b0, computed): two axis-angle quaternions (sqrt, sin, cos) multiplied and normalised by 0x1a7020
    (not ours; a 383-byte float routine whose operation order the result depends on).

### Done in lane HE: the RZ pool allocators and their statics (50 entries)

* **The classes in the standalone shape first** (`src/rz/RZFixedAllocator.h`, `src/rz/RZFastFixedAllocators.h`):
  * the interface `rz::cIGZFastFixedAllocator2`: 4 slots (Alloc, Free, NewPage, FreePage) and no destructor slot;
  * `rz::cRZFastFixedAllocator2Common`: Alloc, shared by every instance (0x14a2d0), and the page-ring members
    0x1be2bc / 0x1be31b / 0x1be02b plus FreeRings (0x1be23b on both rings);
  * `template <N> rz::cRZFastFixedAllocator2`: Free, NewPage, FreePage, the constructor and the destructor. The page
    size is the smallest 2^L (L ≥ 11) holding 64 blocks after the 16-byte header, and FullMark is 0x40000000 + 3/4 of
    the blocks;
  * `template <T> rz::cRZFastAllocator`: derives from it, with the block size from a trait.

  The game's 18 sizes and 8 pooled classes (AudioEvent, AudioSoundInstance, BehaviorNode, WantInstance,
  TreeStackElem, cGZSndEventStd, cGenericDataTableContainer, XPrimParam) are instances of these two templates.
* **Hooks.** They point at adapters: the hook-shaped views' members, which stay for other groups' direct calls and
  make qualified, forced-inline calls into the classes. New in this lane:
  * Alloc 0x14a2d0;
  * the five folded FreePage copies, one per page size: 0x15aa70 (2^11), 0x14a380 and 0x20fef0 (2^12), 0x163170
    (2^13), 0xa35050 (2^14);
  * 15 out-of-line constructors and 13 destructors (`rz::FastAllocatorAdapters<X>`).

  The tools name 0x14a2d0 and the FreePage copies `shared_vf_*`, but tools/xrefs.py shows only the allocator family's
  vtables, its jump stubs and the pooled classes' operator new referencing them. They are one template body per page
  size, not folded with unrelated classes. hookspec refuses `shared_vf`, so their CRCs come from hookcrc.py by hand.
  **The coordinator should agree to hooking them.**

  Byte matches (matchcheck v8): Alloc, the four 2^11 / 2^12 / 2^13 / 2^14 FreePage copies, every Free, and
  0x1be31b / 0x1be02b. 0x20fef0 (pop ecx; pop ecx for add esp, 8), the NewPages, 0x1be2bc and the constructors and
  destructors are difftested.
* **Tests.** `RZFastFixedAllocators_Shape*`: one per class (26), each running the class's whole life on real block
  pools, every slot through the object's own vtable.
  * Route A compares the image's object, from its constructor and with the game's vtable, against ours, built by our
    constructor or the hooked constructor's adapter.
  * Route B runs the image-built object on a copy of the game's vtable whose slots are the hooks' adapters.
  * Each run calls slots 2 and 3 by number, then four phases of Alloc / Free. The third run instead fills another page,
    so the destructor gives back a full ring.
  * Compared: each step's block and both rings, the page bytes, the destructor's vtable word by class, and the pool's
    next 12 pages.
  * The block-pool fixture moved to `tests/rz_block_pool_sides.h`.
* **Owned** (`src/app/StaticInitAllocators.{h,cpp}`): a table `{slot, entry, storage, thunk, block size, game
  vtable}` with 50 rows:
  * 21 FFA2 class-inline entries;
  * 8 cRZFastAllocator<T> (113, 125, 219, 285, 288, 641, 681, 732);
  * 21 that initializers.py calls `object` with no class (each calls an allocator's out-of-line constructor, e.g.
    0x17acf0).

  `InitAllocator` constructs our class in the image's storage (our vtable and the first page from the block pool) and
  registers its thunk through `BoundAtExit()` in the slot. The thunk runs our destructor on the storage: both rings
  are given back, and the base's vtable is left, as the image's thunk leaves cRZFastFixedAllocator2<N>'s.
  Standalone, each becomes a static of its class.
* **Tests** (`tests/static_init_allocators.cpp`):
  * Form: each image entry on junk patterns. The class-inline entries rely on the vtable being constant-initialised
    in .data; 219 / 285 / 288 store the derived vtable last.
  * Entries: each against the image's in its slot from junk states, including the thunk and the pools after it.
  * OnImageTable: the runner over the 50 slots, with the LIFO exit.
  * `StaticInit_OwnedList`: 623 in all.
* **Behaviour change, by design.**
  * The owned pools carry our vtables (every slot ours).
  * With the constructor and destructor hooks, pools built by the image's out-of-line constructors carry our
    vtables in mode 0 as well.
  * Pools built by inlined constructors elsewhere keep the game's vtables, whose slots are hooked.
* **For the coordinator:**
  * A mode-1/2 run should log `800 XC initialisers (623 owned by us)` and `done (177 image, 623 ours, 0
    mismatched, 0 unused)`.
  * Mode 0 needs a smoke run for the new hooks: Alloc, the folded FreePage copies, and the constructors and
    destructors.
* **Left: cGZDefaultAllocator** (slot 101, class-inline). It has 7 slots; QueryInterface 0x1be4fa, 0x1be540 and slot
  6 0x1be557 are unmapped.
