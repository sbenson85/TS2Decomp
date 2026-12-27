# Shape cases: the TS persistence and neighbourhood classes (lanes DZ to GA)

Part of the standalone shape (`docs/standalone-shape.md`: the rules, the recipe and the checklist; read that first).

Worked conversions, one section per class, named by the situation each one shows. Read the section whose situation
matches yours (headings: `tools/py -I tools/docsize.py docs/standalone-shape/cases-ts.md`).

## Creation sites of cTSRelationshipTable and cTSRelationshipEntry (lane DZ)

- cTSRelationshipTable (DZ): the constructor 0x55ab10, called by cTSNeighbor::Create 0x4b73c0 (ours: now `new`) and by the
  game's constructor 0x52c4b0 (an unnamed class's constructor, not ours: reaches ours through the constructor hook).
  Vtables referenced only by the constructor and the deleting destructor 0x55abf0.
- cTSRelationshipEntry (DZ): no constructor function; built inline by the table's SetEntry 0x55ac60 and Read 0x55b420 (both
  ours). Vtables referenced only there.

## More cases (lane DZ: cTSRelationshipTable and cTSRelationshipEntry)

- **Deleting destructor in the middle of a vtable** (the table's slot 14 of 18): declare the virtual destructor in the
  *interface* at that position (`virtual ~cITSRelationshipTable() = default;` between slots 13 and 15) and override it in the
  class (`~cTSRelationshipTable() override;`). A destructor the class itself declares would be appended after slot 17. The
  compiled destructor stores only the class's vtables, as the original's (the interface's empty destructor adds no store), and
  `delete this` in Release compiles to the original's `push 1; call [eax+0x38]` (Release kept its MATCH).
- **No destructor slot at all** (the entry: Release destroys inline, no slot for it): keep the destructor non-virtual (private,
  so only Release can destroy); `delete this` then calls it inline with the sized delete, as the original (Release kept its MATCH).
- **A class built only by another class's code** (the entry: inline in the table's SetEntry 0x55ac60 and Read 0x55b420, no
  constructor function, no factory): when the builders are ours, `new X(...)` in them is the whole switch, and there is nothing
  to hook. The tests' original side is built by the original builder (`MakeOriginal` in tests/ts_relationship_entry.cpp: the
  original table constructor on a scratch buffer, the original SetEntry, the original table destructor with flags 0, then the
  test's field values); our side by our constructor.
- **Creation sites in another group's code**: cTSNeighbor::Create (ours) built the table with `operator new` +
  `Construct()`. It must change to `new cTSRelationshipTable` (outside the lane's files: say so in the report), and that
  group's test compares the new object's bytes: its vtable words are normalised there too (`Neighbor_Create`).
- **Non-virtual members** that were hooked (LoadEntry, SetEntry) get adapters like the slots: `MemberAddress` does not compile
  for a class with several bases.
- **Calls on `this` through a secondary face**: `return Write(stream);` (the class's own override, dispatched through the +4
  vtable) adjusts `this` without a null test, as the original (`add ecx, 4`); `static_cast<cIGZSerializable *>(this)->Write()`
  adds the `neg/sbb/and` null test. WriteForPerson / ReadForPerson gained their MATCH from this.
- **A byte field handed out by a folded getter** (`mov al, [ecx + 0x18]`, IsModified): declare the field `bool`. A `uint8_t`
  field returned as `bool` is normalised (`setne`), which a raw-byte test (0x80) catches. Tests reach the raw byte by offset.
- **Trap vtables need the slot's arity**: where the *original* legitimately calls a trapped slot (WriteForPerson calls the +4
  face's Write), a trap declared `__fastcall Trap(void *, void *)` returns with `ret` instead of `ret 4` and corrupts the
  stack (an access violation in our code, far from the cause). One trap per stack-argument count (`Trap0`..`Trap3`).
- **Fakes that patch vtables, per side**: copy the side's own vtables into the fake arrays first (`InstallCopies`), patch, and
  compare vtable words as codes (the side's own / the patched copy / anything else raw): the patched copy is then the same
  array on both sides and the slot under test is still the side's own.
- **Lost match**: cTSRelationshipEntry::GetValue (30 B) no longer matches through its adapter, inlined or not: the adapter loads
  the vector's end before its begin; the same body as a `__thiscall` member (the hook shape) matched. Verified by difftest.

## A cRZUnknown base, five faces, hook-shaped members (cTSNeighborhoodInfo, lane EA)

The third retrofit, and the first with a cRZUnknown base (src/ts/cTSNeighborhoodInfo.*, tests/ts_neighborhood_info.cpp). What
was new against DK / DW:

- **cRZUnknown as a real base.** The layout allows it (vtable + count, 8 bytes, at +0x10 after four interfaces): the class is
  `class X : public cITSNeighborhoodInfo, public cIGZSerializable, public cIGZPersistResource, public cIGZSelfDescribing,
  public rz::cRZUnknown`. The global name `cRZUnknown` is held by the hook-shaped struct in rz/cRZRefCount.h (16 files and the
  cRZRefCount hooks use it), so the real class is `rz::cRZUnknown` in `src/rz/RZUnknownBase.h` (RTTI name differs; nothing reads
  it) until cRZRefCount's group is taken to the shape and the two merge. Its six slots are the game's shared bodies, out of line
  (0x1b945c QI, 0x148fb0 AddRef, 0x1b94e9 Release, the virtual destructor, 0x1b9538 RemoveRef, 0x147a30 the count); not hooked, no
  status entries (they belong to cRZRefCount / RZFrameworkHelpers).
- **Overrides forwarding to the base.** The original's AddRef/Release (folded 0x233070 / 0x233700: `add ecx, 0x10; jmp`
  cRZUnknown's) are `uint32_t AddRef() override { return rz::cRZUnknown::AddRef(); }`; with the base body out of line that is the
  original's code. One override fills all five faces' slot 1 (the compiler's adjustor thunks are the folded 0x233078 etc.).
  QueryInterface's default case is `return rz::cRZUnknown::QueryInterface(riid, out);` (the original's `lea ecx, [edx + 0x10];
  jmp 0x1b945c`), and the describe face is counted with `rz::cRZUnknown::AddRef()` (direct, as the original; the other faces
  through the vtable).
- **Same-named slots in two bases.** An override fills every base's slot of that name and signature. The persist face's
  GetRefCount (slot 11, 0x47c6e0 `add ecx, 8; jmp 0x147a30`) must not override cRZUnknown's slot 5 (the game's +0x10 vtable has
  0x147a30 itself there), so the base's slot 5 has another name (`RefCount`) and GetRefCount forwards to it. Check each secondary
  vtable for slots the class did *not* override before naming base slots.
- **A destructor slot only in a secondary base.** cRZUnknown's slot 3 is the only destructor slot (the primary interface has
  none): `~X() override;` in the class. The compiler's deleting destructor then sits in the +0x10 vtable (the original's thunk
  0x4a66ac + body 0x4a66c0); `delete this` in cRZUnknown's Release reaches it through the +0x10 vtable, as the original.
- **Members that are hook-shaped classes.** Written when cRZString was non-polymorphic with `Construct()` / `Destruct()`: each
  text became an anonymous union member (`union { cRZString mName; };`), built in the constructor's body and destroyed in the
  destructor's, so its std::string was not built or destroyed twice. cRZString is a real class now (lane 261201o): such
  unions can become plain members with member initialisers and no hand-written destructor.
- **Creation sites**: Create 0x4a6720 (constructor inline) and 0x767bc7 inside an unnamed function at 0x76794d (game
  `operator new(0xd4)`, then the constructor 0x4a6350): the constructor hook's adapter covers the second. xrefs on the vtables:
  only the constructor, Create and the destructor 0x4a6500.
- **Adapters of secondary-face slots and byte matches.** `static_cast<Self *>(face)->Self::f()` (and even
  `static_cast<Self &>(*face)`) left a null test in the face-to-object-to-face round trip of the inlined call (`test ecx, ecx;
  cmove`), which cost the matches of GetKey / SetKey / SetInstance (17-19 B). `__assume(face != nullptr);` before the reference
  cast removes it: all three MATCH again. (A slot's `this` is never null.)
- **One table-driven adapters test.** A `__fastcall (face, edx, args)` adapter is ABI-identical to the `__thiscall` slot, so the
  test calls the original RVA and the adapter through the same thiscall pointer type: one table of {rva, adapter, face, trap slot,
  argument shape} covers all 31 adapters (NeighborhoodInfo_Adapters). Trap only the slot each adapter forwards to, not all of
  them: an adapter's body may legitimately call other slots of `this` (IsCategory13WithFlag4 calls slot 14, whose adapter is
  tested with its own trap).
- **Vtable-word normalisation with a base vtable.** After destruction the +0x10 word holds cRZUnknown's vtable (the game's
  0xda2fd0 / ours): the tests map each vtable word to one of {the world's copy of face f, the side's own vtable of face f, the
  side's cRZUnknown vtable}; anything else stays raw (and then differs between the sides). Our cRZUnknown vtable comes from the
  word our destructor leaves at +0x10.
- **Fakes that patch slots of the object's vtable** (recording AddRef, slot 4, slot 14, the persist key getters): the world copies
  the side's own vtables for all five faces and patches the copies; our side's test calls go through our pristine vtable
  (`gOurs[face][slot]`), so a patched slot is still tested as ours.
- **Byte matches**: kept all 9 (SetNumber, IsNumber, SetFlags, HasFlags, GetSlotValue, GetKey, SetKey, SetInstance,
  GetGZCLSID; the three persist-face ones only after the `__assume`), gained MatchesName (57 B). QueryInterface 0x4a6d00 scores
  1.000 but fails on its call to our `rz::cRZUnknown::AddRef` against 0x148fb0 (a folded body, not hookable): a "vtable tie" or a
  shared-body tie in matchcheck would settle it.

## One face, a factory only, self-calls patched by the tests (nTSGenetics::cTSSimDNA, lane EE)

The simplest retrofit so far (src/ts/cTSSimDNA.*, tests/ts_sim_dna.cpp): one interface (`nTSGenetics::cITSSimDNA`, 18 slots), 12
bytes, no constructor function. What was new against the earlier classes:

- **Interface from the ifaces facts, with real types.** `ifaces::SimDNA` has the slot order and arities right but `void *` for
  every vector, pair and DNA argument; the implementable interface declares them typed (`const DNAWeightedVector *`,
  `cITSSimDNA *source`), so the bodies lose their casts. The namespace is part of the RTTI name: declare the interface in it.
- **Calls on `this` through the vtable are the body's own fakes in the tests.** CopyFrom, the vector getters and setters and the
  appearance functions call HasGene / GetGene / SetGene / the vector slots on `this`; the old tests replaced those slots with a
  fake vtable (`selfVT`, `dnaVT`) on both sides. In the shape the fake array is a copy of the side's own vtable with the fake
  slots patched over it (rebuilt for each side; in a world fixture keep the patches in a separate array, `dnaPatch`, and overlay
  them on the copy when the side is set), the object carries the copy, and the slot under test is called through the side's
  pristine vtable (`CallOwn`), since the patched copy may fake the very slot under test (PropertyAccessors fakes GetGene).
- **Helpers that took `void *dna`** (FetchPair, ReadStrings, WriteStrings) now take `cITSSimDNA *`: the same virtual call, no view.
- **Adapters test: give the forwarded slot's body something to read.** With a null store the vector getters return after
  HasGene, so a mutant passing the wrong `second` flag survived; patching slots 5 / 6 of the trap copy with fakes that answer
  "present" and a pair of empty strings makes the channel visible (the count's Strlen call names the string) without growing
  the output vector (which would reach the allocator service).
- **A trap at the slot's arity and a fake for the slot the body calls legitimately**: Release's adapter calls slot 17 (`delete
  this`) on a game-vtable object, so the trap copy gets the recording delete fake there, not the game's destructor (which would
  free the test buffer).
- **Byte matches**: Release kept its MATCH (the adapter itself, v6 and v7). QueryInterface (41 B) gained one: `if (!out) return
  false; switch (id) { case 1: case kInterfaceId: ... }` compiles to the original's `sub eax, 1; je; sub eax, 0xc7aad38` chain,
  where `id != 1 && id != kInterfaceId` gave `cmp` / `cmp`. The deleting destructor's adapter (0.931) stores our vtable after
  loading the store, the original before (scheduling); being hand-written it gets no vtable tie. No v7-only matches.
- **Creation**: Create 0x4f9020 only (its address stored by the cTSSimCOMDirector constructor 0x415ae0); the vtable is referenced
  only by Create and the deleting destructor 0x4f5e40. The Create hook is the class's switch.
- **cTSNeighborhood (not converted, for the next lane)**: Create 0x473b80 (address stored by the cTSSimCOMDirector constructor)
  calls Construct 0x471d90, the only creation path; the four vtables (0xdc9be0 77 slots, 0xdc9d18 12, 0xdc9d4c 6, 0xdc9d68 4) are
  referenced only by Construct and Destruct 0x472490; type descriptor 0x10a5738 only by RTTI data. 26 of its 99 vtable functions
  are still game code, three of them large bodies with no reimplementation yet (slot 17 0x479cd0 268 B, slot 66 0x479de0 1515 B,
  the data-container face's slot 5 0x477d70 2402 B), and its tests span eight files (ts_neighborhood*.cpp): a lane of its own.

## cRZUnknown as the primary base, a creator hook, two routes per test (cTSLotInfo, lane ED)

src/ts/cTSLotInfo.*, tests/ts_lot_info.cpp, tests/ts_lot_info_services.cpp, tests/ts_lot_info_shape.h. What was new:

- **cRZUnknown first.** RTTI puts cRZUnknown at +0 (vtable + count at +4) and the four interfaces after it (cITSLotInfo +8,
  serializable +0xc, persist +0x10, describe +0x14): `class cTSLotInfo : public rz::cRZUnknown, public cITSLotInfo, ...`. The
  object pointer the game hands around is the +8 face, so every `cITSLotInfo *` adapter adjusts by -8. The +0 face's AddRef /
  Release are folded bodies (0x146a50 / 0x1f9aa0, jumps to cRZUnknown's); the overrides forward to the base as EA's do, and the
  base's slots 4 / 5 stay its own (the game's +0 vtable has 0x1b9538 / 0x147a30 there).
- **Creator hook.** The default constructor 0x4c8a40 is called only by the creator 0x4c9180 (`operator new(0xac)`, the
  constructor, the +8 face with a null test), registered by address: hooked as `static cITSLotInfo *Create() { return new
  (std::nothrow) cTSLotInfo; }` (the conversion's null test is the original's). The copy constructor's only caller is Clone (ours).
  Bisect switch: cTSLotInfo_Construct, cTSLotInfo_CopyConstruct and cTSLotInfo_Create together.
- **A slot nobody had** (56, 0x4cb630, `SetMappedValue`): the conversion fills every slot, so the last unreplaced one was written
  (map store + a standard message posted to the cached server, the server getter 0x9c5a89 still original).
- **Written-out adapters for v7 ties.** matchcheck v7 reads each adapter's definition from the source text: an adapter produced
  by a macro, or with `__assume(face != nullptr);` before the call, is not the one-statement form and gets no tie. With 50
  adapters a generator script wrote them out once. Numbers for this class (53 entries with a hook): **v7 18 MATCH (17 through the
  vtable tie)**, v6 1 (GetGZCLSID): `static_cast<Self *>(face)->Self::f()` keeps the face-to-object null test (`test ecx, ecx;
  cmove`), which the original's slot code doesn't have. EA's `__assume` + reference-cast form matches by the adapter itself
  under both v6 and v7 (18 / 18 here too), but isn't the one-statement form. Pick one per class: the one-statement form if v7 is
  agreed, otherwise the `__assume` form.
- **One test body, two routes.** tests/ts_lot_info_shape.h `lotshape::Call<Fn>(ctx, orig, object, face, rva, adapter, args...)`
  runs the original RVA on one side and, on ours, either our vtable's slot (looked up by the RVA's position in the game's vtable
  of that face) or the adapter on an object whose vtable copy has an arity-matched trap wherever the game's vtable holds that
  RVA. Each Pair runs both routes (seeds of the adapter route carry the top bit) and fails on any trap hit, so every existing
  test became a Slots and an Adapters test without a second table. Folded slots (no RVA of their own) are a separate table
  (LotInfo_Slots) through our vtable only.
- **Register garbage in a forwarded argument.** CreateNewLotInfo passes the rotation byte to the new lot's slot 21, and the
  original pushes the whole `eax` (upper bytes left from an earlier call). Our side now zero-extends (`uint32_t rotation =
  GetRotation();`), and the test masks the logged argument to its low byte, citing the push at 0x4cad7d. Mask in the test at the
  point the fixture logs the raw argument, not after Norm (a garbage word in the stack range was normalised to a pointer).

## cTSNeighborhood, first half: every slot body ours (lane EG; the conversion is still to do)

Lane EG implemented and verified the four slot bodies that were still game code, hooked as plain RVA hooks in the hook shape
(src/ts/cTSNeighborhoodDebug.cpp, src/ts/cTSNeighborhoodImport.cpp, tests/ts_neighborhood_debug.cpp, ts_neighborhood_import.cpp):
slot 17 RunLotResetCommands 0x479cd0, slot 66 DebugDrawFamilyArches 0x479de0, the +8 face's slot 5 ImportFromContainer 0x477d70,
and slot 31 GetSyncTableCount 0x475330 (a 5-byte `jmp 0x4b8fd0`: hookspec refuses it as a thunk, so it has a member and a difftest
but no hook or status entry; in game the jmp already lands in our hooked 0x4b8fd0). What the conversion lane needs:

- **Slot bodies left as game code: none.** What remains in the class's 99 functions is folded getters and setters (`shared_vf_*`:
  slots 1, 11, 13, 15, 53, 64, 72; persist face 5-9; container face 3; listed by `classinfo.py cTSNeighborhood --todo` with their
  one-line bodies) and the adjustor thunks of QI / AddRef / Release on the three secondary faces: in the shape these become
  overrides and compiler thunks.
- **Hooks**: 80 entries in src/hook/tables/cTSNeighborhood.cpp, all `MemberAddress` on the hook-shaped struct or face structs; each
  becomes an adapter (`MemberAddress` does not compile for a class with several bases). Non-slot members hooked: Construct 0x471d90,
  Destruct 0x472490, EnsureStateHelper 0x473a70, Create 0x473b80, the sync-table free functions (0x4b8ff0 / 0x4b8fd0 / 0x4b8f80) and
  FlagLotTokens 0x476e80 (cdecl, no adapter needed).
- **Calls on `this` through the vtable** are written `VirtualCall<..., N>(this)` throughout the bodies (and `VirtualCall<..., 6>(
  PersistFace())` for the group): in the shape they become plain calls on `this` (GetLot, UnregisterRenderIds, GetLotInventory, ...).
- **Tests** build the object with `Construct()` on a raw buffer (ts_neighborhood.cpp, _lots, _lots_b, _lots_c, the _lots_d family
  through ts_neighborhood_lots_d.h, _services, _debug, _import), and several patch slots of
  a copy of the game's vtable (37, 55, 57, 67, 76; the DK/EE "copy the side's own vtable, patch, call through the pristine one"
  rule applies).
- **Original callees left**: 0x472e10 (HighlightLot, thiscall (lot, name), ret 8: erases and re-registers the lot's render id in
  +0xa8 through the SG render id registry; 664 B, not a slot) from DebugDrawFamilyArches; the class's other original calls are listed
  in its status file.

## An interface chain at +0, a fake-vtable world, both routes in one Pair (cTSNeighbor, lane EJ)

src/ts/cTSNeighbor.*, tests/ts_neighbor.cpp, tests/ts_neighbor_services.cpp. What was new:

- **A "base vtable" that is only the interface's.** The hook-shaped Create stored 0xda66e4 at +4 before the class vtable, noted as
  a base constructor's. xrefs show 0xda66e4 stored by ~30 constructors of unrelated classes (cTSFamily, cTSLotInfo, the FAMT
  array, ...): it is cIGZPersistResource's own vtable, the interface constructor's store. No extra base class; check a "base
  vtable" this way before inventing one.
- **Interfaces chained in one face.** RTTI lists cITSNeighbor, cIGZSerializable and cIGZUnknown all at +0: cITSNeighbor derives
  from cIGZSerializable (slots 3-5), so `class cTSNeighbor : public cITSNeighbor, public cIGZPersistResource`, with
  `virtual ~cITSNeighbor() = default;` last in cITSNeighbor for the deleting destructor slot 53. The primary face is the object,
  so its adapters need no cast (`self->Self::f()`); they keep (or gain) their v6 matches by themselves.
- **A world whose `this` vtable is a table of fakes.** The old tests gave the neighbour a vtable of recording fakes (slots 1, 2,
  8, 10, 12, 15, 16, 53) and nulls elsewhere. In the shape each side's object carries a *copy* of its own vtables (ours on the
  vtable route, the game's on the original side and on the adapter route) with the fakes patched over it; the slot under test is
  called through our pristine vtable (the copy may fake that very slot, e.g. GetPersonData slot 10). One `Pair` runs both routes
  (adapter-route seeds carry the top bit), so every existing test became a Slots and an Adapters test (ED's pattern, without a
  shared header: the fixture is the test file's own).
- **A fake `this` that is not our class** (NeighborServices_BuildDisplayName: `this` is a services-fixture object): our side calls
  the function our vtable holds in slot 40 (taken from a neighbour built once on a scratch buffer) or the adapter, on the fake;
  the fake records a call on its own slot 40, so an adapter that dispatched virtually shows in the log.
- **Hidden-result and reference adapters can't be tied.** GetKey (`*out = ...; return out;`) and SetKey (`SetKey(*key)`) are not the
  one-statement form; in that form they lost their matches (null test). With EA's `__assume(face != nullptr)` + reference cast they
  MATCH by themselves under v6 and v7. The six other persist adapters keep the one-statement form: v7 MATCH through the tie, v6 not.
- **Numbers** (49 hooked entries): v7 29 MATCH (28 kept, IsPersonDataFlagged 0x4b84c0 gained), v6 23 (the six persist one-statement
  adapters lose the v6 match to the face null test).
- **Creation**: the creator 0x4b73c0 only (constructor inline, address stored by the cTSSimCOMDirector constructor 0x415ae0); the
  vtables are referenced only there and in the deleting destructor 0x4b72e0. Bisect switch: the Create hook (`FUN_a04b73c0`).

## cTSNeighborhood, second half: four faces, 80 adapters, nine test files on two routes (lane EM)

The conversion EG's section prepared (src/ts/cTSNeighborhood.h, the cTSNeighborhood*.cpp bodies, tests/ts_neighborhood_shape.h).

- **Bases, in RTTI order**: `cITSNeighborhood` (cIGZUnknown 0-2, cIGZSerializable 3-5, slots 6-75, and the virtual destructor as
  slot 76: `Release`'s `delete this` is the original's slot-76 call with flags 1), `cIGZPersistResource` (+4, 12 slots),
  `cITSDataContainer` (+8, 6 slots; hoisted from cTSFamilyRelationshipArray.h into src/ts/cITSDataContainer.h, which now includes
  it) and `cIGZMessageTarget2` (+0xc, 4 slots). The folded `shared_vf_*` getters and setters are inline overrides; the QI and
  Release thunks of the three secondary faces (0x47721e / 0x477226 / 0x47722e, 0x4786fa / 0x478702 / 0x47870a) are the compiler's.
  xrefs: the four vtables are referenced only by Construct 0x471d90 and Destruct 0x472490; Construct is called only by Create
  0x473b80, which cTSSimCOMDirector's constructor registers. So `Create` (`new (std::nothrow) cTSNeighborhood`) is the one
  creation path, and the bisect switch is Create and Construct together.
- **Members with non-trivial types** (the name string, the lot and text vectors, the three member maps, the service ids) sit in
  anonymous unions, so the constructor and destructor bodies build and destroy them in the original's order with the releases
  interleaved; the destructor is the old Destruct body without the vtable stores.
- **Adapters**: one statement each, placed in the file of the body they inline (a status entry's `src` must hold the adapter, or
  matchcheck reports NOSYM). Secondary-face slots take the face pointer (`static_cast<Self *>(face)->Self::f(...)`); getting this
  wrong (a `reinterpret_cast`) is a mutant the tests kill. A struct return (persist GetKey) takes the hidden pointer as an explicit
  stack argument after the `void *` edx slot, with `__assume(face != nullptr)` so the face-to-object cast has no null test.
- **A non-slot member that slot bodies call** (EnsureStateHelper 0x473a70) stays a `static __fastcall` member taking `self`, and the
  hook points at it: an adapter would be a second function, and the callers' byte matches (Initialize) tie their call to the hook.
- **Tests**: tests/ts_neighborhood_shape.h gives every file the two routes. Vtable route: our object from our constructor, the
  call through the pristine slot of our vtable. Adapter route: the object from the original constructor, the adapter called with
  trap copies of the object's vtables (any trap hit fails, so an adapter that dispatches virtually instead of inlining is caught).
  Fakes copy each side's own vtable before patching (`CopyOwn`), and only vtable words are normalised. Neighborhood_Slots covers
  the slots no body test calls (folded getters, setters, thunks) through each side's own vtable.
- **Byte matches**: 27 of 80 functions under matchcheck v7 (25 under v6: the persist face's SetKey and SetInstance match only
  through v7's vtable tie).

## A shared fake-vtable world on two routes, self-recursive slots (cTSFamily, lane FA)

src/ts/cTSFamily.h and the four cTSFamily*.cpp bodies; tests/ts_family.h (routes, `Call`, `CallSlot`), tests/ts_family_world.cpp
(build, copies, traps), the eleven ts_family*.cpp test files. What was new:

- **Faces**: as cTSNeighbor: `cITSFamily` (a cIGZSerializable, slots 6..79, the virtual destructor declared at slot 77 between 76
  and 78) and `cIGZPersistResource` (+4). 26 slots were folded `shared_vf_*` bodies (AddRef, the persist-face getter, the text and
  lot / field accessors 37..58, the persist face's key accessors 3..11): inline overrides now, never hooked. The persist face's QI /
  Release thunks (0x49f5e2 / 0x49fe9a) were hooked in the hook shape (as `FamilyPersistFace` members); they are compiler thunks now,
  unhooked, with status entries kept as EJ did.
- **Creation**: the constructor 0x49b340 is called only by the creator 0x49e180 (`new 0xc8`, constructor, null test; its address
  stored by the cTSSimCOMDirector constructor); the vtables are referenced only by the constructor and the destructor 0x49b690.
  cTSFamilyManager creates families through the framework, i.e. through 0x49e180: no change outside the lane. Bisect switch: the
  Create hook (FUN_a049e180) and cTSFamily_Construct together.
- **One fixture change converts every test.** All eleven test files go through the world's `Build` and either `Pair` / `Pair2` or
  their own `for (side)` loop. Making `Build` build the side's and route's object (game constructor or ours), copying the side's own
  vtables before patching the world's fakes, normalising the two vtable words in `Capture`, and running `Pair` once per route turned
  each existing case into a vtable-route and an adapter-route case. The calls themselves were rewritten mechanically from
  `original ? ctx.Original<Fn>(rva)(F(), a) : F()->M(a)` to `Call<Fn>(ctx, original, rva, FAM_ADAPTER(M), a)` (a regex; check the
  result for a dropped or extra parenthesis where the old member call had a cast in its arguments).
- **Bodies that call their own slot.** InsertKeyIntoGroup1 (slot 10) re-enters slot 10 through the vtable for the keys of a lot
  part, and InsertObjectIntoGroup2 (slot 18) re-enters slot 18. A trap that only counts makes the adapter route fail although the
  adapter is right. The traps here count and then forward to what the copy held in that slot (the side's own function or the
  world's fake), and they are installed on every side, original included: a legitimate re-entry counts alike on both sides, an
  adapter that dispatches virtually counts once more (and the count is part of the compared blob). Mutants of both kinds (an
  unqualified forward in InsertKeyIntoGroup1's and LoadSecondGroup's adapters) are killed.
- **A non-slot member with a hook** (QueryMemberContainer 0x49dfd0, ImportLotObjectsIntoGroup1/2, the destructor): `Call` finds no
  slot for the RVA and calls the adapter on both routes (on our object on the vtable route).
- **A hand-written deleting-destructor adapter that keeps its match**: the original 0x49ba50 calls the destructor 0x49b690 out of
  line. Inlining our destructor into the adapter lost the match (0.105); calling the Destruct adapter through a `__thiscall` cast of
  its address (EL's trick: a call that resolves to 0x49b690's hook, without loading the dummy edx) matches under v6 and v7.
- **Byte matches** (66 entries with a hook): v7 24 MATCH, v6 21. Kept: the flag-bit accessors, member id accessors, SetFamilyId,
  SetName / SetDescription, ClearIdSet, IsFamilyLot, SetFlag79, GetGZCLSID, the deleting destructor. Gained: GetUniqueId, SetFunds,
  FlushChanges (v6 and v7), GetFunds (v7 only). Lost under v6 only: GetMemberId, FindMemberId (v7 ties them).
- **Left: cTSFamilyHistory** (not converted): its slot 8 0x49d9c0 (1500 B) is still game code, a CSV dump of the entries to a file
  (`_wfopen` 0x83aa0f, `fprintf` 0x46f6a0 per field, `_close`): a difftest needs the three CRT functions faked. Its creator is inline
  at 0x49e1e0 (vtables stored at 0x49e1fb / 0x49e202, not a known function start: the hook needs a hand-computed CRC).

## A factory-built manager with a fake-slot world, three routes per Pair (cTSFamilyManager, lane FF)

src/ts/cTSFamilyManager.{h,cpp}, tests/ts_family_manager.cpp.

- **Faces**: `cITSFamilyManager` (declared in the class header: slots 3..25, the virtual destructor last as slot 26, the deleting
  destructor 0x4b4550), `cITSDataContainer` (+4, the shared header) and `cIGZMessageTarget2` (+8). Folded slots made overrides:
  AddRef (0x15e520, a byte-identical CRT match), the family count (slot 16, 0x3a5a20) and the container's CollectReferenced (slot
  3, 0x18a7a0 `xor al, al`). The secondary faces' QI / Release thunks (0x4b5f99 / 0x4b5fa1, 0x4b6897 / 0x4b689f) are the
  compiler's; they get status entries (FA / DK rule), their AddRef thunks are folded (no entry).
- **Creation**: no constructor function; Create 0x4b5440 (constructor inline, address registered by the cTSSimCOMDirector
  constructor 0x415ae0) is the only site, and the vtables are referenced only there and by 0x4b4550. `new (std::nothrow)
  cTSFamilyManager` in Create is the whole switch (bisect: FUN_a04b5440). Families are made through the framework (cTSFamily's
  Create, already ours).
- **Members with destructors in anonymous unions** (the id set and the log, as EM): the original destroys log, set, removed
  families, families; the vectors are trivially destructible structs, so plain members would run their `Destroy()` in the body
  before the set and log.
- **Calls on `this`** (`Call(this, 11, id)` etc.) became plain virtual calls (`GetFamily(id)`); in DoMessage (the +8 face's
  body) `RemoveEmptyFamilies()` adjusts `this` by -8 and dispatches through slot 15, as the original. Mutants that devirtualise a
  self-call (`cTSFamilyManager::FindFamilyByLot(lot)`) are killed: the fixture fakes those slots in each side's copy.
- **Tests: a world whose primary vtable was a sparse fake table** (eight slots set, nulls elsewhere). Now each side's object carries
  copies of its own three vtables (the game's on the original side and the adapter route, ours on the vtable route) with the eight
  fakes patched over the primary copy; the slot under test is the original RVA, our pristine vtable's slot (`gOurs`) or the
  adapter with an arity-matched trap in the slot it forwards to (`Call<Fn>(ctx, original, rva, face, ADAPTER(f), args)`; the slot is
  found from the RVA's position in the game's vtable of that face). `Pair` runs the original once and compares it with both routes,
  so every existing case (14 tests) runs on both; vtable words are coded as copy / the route's class vtable / raw. FamilyManager_Slots
  covers the folded slots and the four thunks (checking each thunk RVA is the game's slot) through each side's own vtable. The
  trap / VtCode / SlotOf / Call helpers are again a private copy (no shared test header exists yet).
- **Byte matches**: none were recorded in the hook shape. Gained (v6, v7 and v8 alike, by the adapter itself): QueryInterface
  0x4b5f50 (73 B: one `*out = face; AddRef(); return true;` tail per case, as the original duplicates it; one merged tail gave
  0.792), Release 0x4b6880 (23 B: `if (mRefCount <= 1) { delete this; return 0; } return --mRefCount;` gives the original's block
  order) and UnregisterMessages 0x4b6e40 (25 B). No v7 vtable tie turned into a MATCH (the tied members differ in frame and register
  allocation, as they did as hook-shaped members).

## A slot that writes a file, CRT calls through a seam, a creator hook (cTSFamilyHistory, lane FI)

src/ts/cTSFamilyHistory.{h,cpp}, tests/ts_family_history.cpp.

- **Faces**: as cTSFamily: `cITSFamilyHistory` (a cIGZSerializable; slots 6-9, `virtual ~cITSFamilyHistory() = default;` as slot
  10) and `cIGZPersistResource` (+4, the key at +0x18). Folded slots made overrides: AddRef 0x192140, GetPersistFace 0x1c04e0
  and the persist face's key accessors / GetRefCount; the persist QI / Release thunks 0x49f642 / 0x49fec7 are the compiler's
  (status entries, no hook), the AddRef thunk 0x4805dd is folded.
- **A destructor that must store the vtables**: `~X() override = default;` (the only member a std::vector) compiled to no
  vtable stores at all; the original's 0x49ba80 stores both before destroying the vector (visible with flags 0). Declaring
  `~X() override;` and defining `X::~X() {}` out of line gives the stores. Check a defaulted destructor against the original's.
- **CRT calls in a slot (slot 8, 0x49d9c0, the text dump)**: our body calls our CRT's `fopen` / `fprintf` / `fclose` through
  static function pointers (`sOpen`, `sPrint`, `sClose`, defaults `&fopen` etc.: ER's sExit pattern); the test swaps them for
  recording fakes and redirects the original's calls (0x83aa0f, 0x46f6a0, 0x838ff4) to the same fakes with a 5-byte jump. The
  fake fprintf formats with vsnprintf into a per-route buffer; the comparison is the call log (path, mode, each format and
  length, the FILE pointer, the close) plus the buffer. No file is ever opened. Folded library bodies hide which function
  was called: 0x83aa0f is `_wfopen` and `fopen` alike, 0x838ff4 `_close` and `fclose` alike; the narrow "w" at 0xdc9808 and
  the FILE * argument decide (fopen / fclose).
- **The creator** 0x49e1e0 (not in db/functions.jsonl; int3 padding before it, its address registered by the
  cTSSimCOMDirector constructor) is hooked as `static cITSFamilyHistory *Create()` with the CRC from tools/hookcrc.py: the
  class's switch (bisect: cTSFamilyHistory_Create). FamilyHistory_Create compares the original's object with ours (vtable words
  coded, the rest raw) and frees both with the sized delete.
- **Tests: three routes per case, one helper** (`Routes(ctx, what, seed, run)`): the run lambda builds the route's object
  (game shape with copies of the game's vtables, or ours from our constructor with copies of ours) and calls `Call<Fn>(ctx, h,
  rva, face, ADAPTER(f), args)`; route 0 is compared with routes 1 and 2. The old fake-vtable patches (recording AddRef,
  deleting destructor) are patched over the route's own copy. FamilyHistory_Slots covers the folded slots and the two thunks.
- **Byte matches** (11 hooked entries with a matchcheck verdict): v8 and v7 alike 3 MATCH: GetGZCLSID (kept), QueryInterface
  0x49f5f0 (82 B, gained: a switch with one `*out = face; AddRef(); return true;` tail per case) and Release 0x49feb0 (23 B,
  gained: FF's `if (mRefCount <= 1) { delete this; return 0; }` form). The deleting destructor (0.867) calls the vector's
  destructor where the original calls its out-of-line copy 0x49b600 (unknown to matchcheck). No v7 tie gives a MATCH.

## Three faces on tests/shape.h, a file-system slot with a stood-in scan (cTSNeighborhoodManager, lane FN)

src/ts/cTSNeighborhoodManager.{h,cpp}, src/ts/cTSNeighborhoodManagerLoad.cpp, tests/ts_neighborhood_manager_shape.h,
tests/ts_neighborhood_manager.cpp, tests/ts_neighborhood_manager_load.cpp.

- **Faces**: `cITSNeighborhoodManager` (slots 3-19, `virtual ~cITSNeighborhoodManager() = default;` as slot 20, the deleting
  destructor 0x4a1fb0), `cIGZPersistResource` (+4; the key at +0x34, all its accessors folded bodies made inline overrides) and
  `cIGZSerializable` (+8). The QI / Release thunks of the two secondary faces (0x4a54d7 / 0x4a54df, 0x4a5557 / 0x4a555f) are the
  compiler's (status entries, no hook). Self-calls (First -> Next, Open -> SetKey and Load, Save -> the persist face's GetGroup)
  are plain virtual calls; mutants that devirtualise them are killed.
- **Creation**: Create 0x4a3f20 is the only site; `new (std::nothrow) cTSNeighborhoodManager` is the class's switch (bisect:
  FUN_a04a3f20). The destructor is out of line (`~X() override;`, FI's rule) and destroys the list member.
- **Tests on tests/shape.h** (lane FJ): the class's helper header (`hoodmgrshape`: face offsets and slot counts, an arity table,
  per-route vtable copies with fakes patched over them, `Call<Fn>(ctx, object, rva, face, ADAPTER(f), args)`) is about 90 lines;
  the rest comes from shape.h. Every case runs three routes and route 0 is compared with routes 1 and 2.
  NeighborhoodManager_Slots covers the folded slots.
- **A 4 KB slot that walks the file system (Load, 0x4a4160)**: written in full (with its helper HasPackage 0x4a6000). Its
  callees that reach the disk or another class are originals stood in on both sides with a 5-byte jump: the directory scan
  object (0x1c48da build, 0x1c63d4 find, 0x1c5047 entry, 0x1c509f entry path, 0x1c49eb destroy; ours calls them through
  `OriginalFunction`, so patching the image covers both sides), PathExists (the image's and ours), the tutorial 0x4a27a0. The
  stand-ins make up entries from the scan's directory and the hoods' names. **One generator feeds every fake and stand-in in
  call order**, so a different call on our side parts the two worlds at once. The test passed on the first run; the 18 mutants
  (17 killed, one equivalent) are what showed that it reaches each branch.
- **Byte matches** (24 entries, 22 with a verdict): v8 and v7 alike 4 MATCH, the same under v6: QueryInterface 0x4a5480 (87 B,
  gained: FF's one-tail-per-case switch) and Release 0x4a5540 (23 B, gained: FF's form), GetGZCLSID 0x4a4050 and First 0x4a3f10
  (kept). Read, GetById and Add get v7 vtable ties, which change only their scores. Load and HasPackage report NOSYM: their
  adapters live in the class's main file while the members are in the Load file.

## Two conversions on tests/shape.h (cTSNeighborhoodGroupData, cTSObjectTypeAttributeManager, lane FP)

src/ts/cTSNeighborhoodGroupData.*, src/ts/cTSObjectTypeAttributeManager.*, tests/ts_neighborhood_group_data.cpp,
tests/ts_object_type_attribute_manager.cpp. Both were finished hook-shaped classes whose factory (constructor inline) is the
only creation site, registered by the cTSSimCOMDirector constructor; vtables referenced only by the factory and the deleting
destructor. The factory hook (`new (std::nothrow) X`) is each class's switch.

- **cRZUnknown as a secondary base, again** (the group: `cITSNeighborhoodGroupData` at +0, `rz::cRZUnknown` at +4 / count +8, as
  cTSNeighborhoodInfo's +0x10): AddRef / Release overrides forward to the base (the folded `add ecx, 4; jmp` 0x1dab20 / 0x1e3970),
  QueryInterface's default case is `rz::cRZUnknown::QueryInterface` (1.000 but no MATCH: the tail jump's target is our base,
  0x1b945c is unhooked), the destructor is the base's slot 3 (the +4 face's thunk 0x4728af). The folded getters of slots 7 / 8
  (+0x4c / +0x50) became inline overrides.
- **Destructor order with members between two released pointers**: the original destroys the ordered map (+0x54), releases +0x50
  and +0x4c, then the tables (+0x2c, +0xc). With the map in an anonymous union (destroyed first in the body) and the two raw
  pointers released after it, the implicit member destruction does the tables in the original's order. A mutant swapping the
  two releases is killed (the fakes log releases).
- **Names that hide**: a helper `AddRef(void *)` in the .cpp's anonymous namespace would be hidden inside members by the class's
  own `AddRef()` once the class has one; renamed `AddRefObject` / `ReleaseObject`.
- **A non-slot member called directly by slots** (LoadNeighborhoods 0x476a40, `__declspec(noinline)`): kept a member, its hook an
  adapter (compiles to a `jmp`). `MemberAddress` no longer compiles (8-byte member pointer), so the Add / Refresh tests read the
  code address as the member pointer's first word to patch their stand-in over it.
- **Fixtures**: both tests keep their worlds and gained `gRoute` (0 original, 1 our object from our constructor / Create with
  copies of our vtables, 2 the game's shape with copies of the game's), a `Call<Fn>(ctx, original, rva, face, ADAPTER(f), ...)`
  on shape.h's `SlotOf` / `TrapFor` / `Ours`, a `VtCode` (copy / class vtable of either side / cRZUnknown's after destruction /
  raw) and a three-route `Pair`. Every existing case runs on both routes; a Slots test calls the folded slots and thunks through
  each side's own vtable (`routes = 2`). The group's original side keeps building the game's shape by hand (no constructor
  function); the manager's comes from the original Create.
- **Self-calls need a logging forwarder, not just the side's own slot**: the group's BeginIteration (slot 19 calls 20) and the
  manager's AddAllFrom (slot 8) and Save (the persist face's GetKey) survived a devirtualising mutant while the copy held the
  route's own function there; a fake that logs and forwards to the route's own slot (`gRoute == 1 ? ours : game`) kills them.
- **Byte matches**: the group, matchcheck v8: 8 MATCH (kept Reset, BeginIteration, Next by the adapter; GetById / QueryByKey only
  through the vtable tie now; gained Remove, MarkDirtyByKey, GetByKey through the tie); v6 rules 3. The manager: v8 3 (GetGZCLSID,
  Clear, and the hand-written deleting-destructor adapter 0x4d8a30, whose vtable stores v8 resolves), v6 rules 2; QueryInterface
  0.625 (block order of the switch, either case order in the source).

## Two source files of slots, adapter parameter types for the v7 tie, a union member for destruction order (cTSNHoodTerrain, lane FO)

src/ts/cTSNHoodTerrain.{h,cpp,size.cpp}, src/ts/cTSNHoodTerrainQueries.cpp, tests/ts_nhood_terrain.cpp.

- **Every slot first.** 22 slots were still game code (DD's lanes 2 and 4 never ran): they were written in the hook shape and
  committed as a checkpoint (difftests, 51 mutants), then the class was converted. Converting a class with game-code slots
  would have given our vtable the game's slot functions anyway; the brief's "implement any slot that is still game code" cost
  more than the conversion here.
- **Faces**: `rz::cRZUnknown` at +0 (its slots 4 / 5 stay the base's; primary slot 6 `InvalidateRect` is a new virtual of the
  class, appended after the base's), `cITSNHoodTerrain` (a cIGZSerializable, 44 slots, declared in the class header) at +8,
  `cIGZPersistResource` +0xc, `cIGZMessageTarget2` +0x10. Folded slots made overrides: AddRef / Release (forward to the base,
  as ED), the water level setter / getter (slots 15 / 16, the face's +0x2c = the object's +0x34), AsPersistResource (slot 40),
  the persist key accessors (5-7, 9, 10) and GetRefCount (11, the thunk 0x4af9d0 in the original: a status entry, no hook).
- **Two .cpp files with slot bodies**: an adapter only inlines a body from its own translation unit, so the adapters sit at
  the end of each file, next to their bodies (generated once, written out, the one-statement form).
- **Adapter parameter type and the v7 tie.** Adapters first took `Adapters::Terrain *face` (a `using` in the adapter struct):
  matchcheck v7 made no vtable tie for any of them (only DoMessage, whose parameter was spelled `cIGZMessageTarget2 *`), and 8
  matches were lost. Spelling the interface (`cITSNHoodTerrain *face`) ties them all. Write the receiver's real type.
- **Non-virtual members of a multiply-inherited class** (SetSize, ResetHeights, ResetVertexFlags, RegisterCheatAndMessages)
  can't be hooked by `MemberAddress` (hooks.h asserts single inheritance): they get adapters too.
- **Destruction order**: the original destroys the message-id set first, then releases the two arrays, then the vectors in
  reverse order. A plain set member would be destroyed after the body's releases; in an anonymous union (as EM / FF) the body
  destroys it first, and the vectors follow as members. The destructor is out of line (FI).
- **Creation**: one site, Create 0x4af120 (constructor inline; registered by the cTSSimCOMDirector constructor 0x415ae0);
  vtables referenced only there and by 0x4ad290. `return new (std::nothrow) cTSNHoodTerrain;` is the switch (bisect:
  cTSNHoodTerrain_Create).
- **Tests**: the fixture builds every terrain from raw seeded bytes (as before) and installs the route's vtables: copies of
  the game's (original and adapter routes) or of ours (vtable route), with the fixture's two recording fakes (face slots 10
  and 21) patched over each copy. `TCall<Fn>(ctx, t, face, rva, ADAPTER(f), args)` calls the original, our pristine vtable's
  slot, or the adapter with `shape::TrapFor` in every copied slot that holds the RVA; Run adds the trap count to the compared
  blob. Each / Sweep compare the original with both routes, so every existing case (45 tests) runs on both. 42 call sites
  were rewritten by a script from the `ours ? t->mTerrain.f(..) : c.Original<Fn>(rva)(&t->mTerrain, ..)` pattern.
  NHoodTerrain_Slots covers the folded slots and the faces' AddRef / Release thunks through each side's own vtable and checks
  the base offsets.
- **Byte matches** (55 entries): hook shape v7 12 MATCH (502 B), v6 12. Shape: v7 14 MATCH (509 B: 11 through the vtable tie),
  v6 2 (GetGZCLSID, GetMaxTypeId). Gained: the three QI thunks 0x4b0602 / 0x4b0612 / 0x4b060a (tied to the compiler's thunks).
  Lost: GetKey 0x4af5d0 (17 B; its adapter is hand-written for the hidden return pointer, so no tie; the difftest covers it).
  Under v6 the one-statement adapters keep the face-to-object null test (`test ecx, ecx; cmove`), so the other 9 v6 matches go.

## Four faces, 45 entries on three test files, a recursive non-virtual member (cTSNeighborManager, lane FR)

src/ts/cTSNeighborManager.{h,cpp}, tests/ts_neighbor_manager_shape.h, tests/ts_neighbor_manager.cpp,
tests/ts_neighbor_manager_services.cpp, tests/ts_neighbor_manager_container.cpp, tests/ts_neighbor_manager_slots.cpp.

- **Faces**: `cITSNeighborManager` (a cIGZSerializable; slots 6-35, declared in the class header, with
  `virtual ~cITSNeighborManager() = default;` as slot 34 between GetPersistFace (33) and CountFlaggedNeighbors (35); the deleting
  destructor 0x4bb7d0), `cIGZPersistResource` (+4, the key at +0x44), `cITSDataContainer` (+8) and `cIGZMessageTarget2` (+0xc).
  Folded slots became overrides: AddRef 0x146a40, IsDirty 0x410230 (slot 11, it returns the raw byte, and other classes call it
  directly, so it gets no status entry), the nops 0x300a0 (slot 13, `ret 4`) and 0x140fe0 (slot 31), GetPersistFace 0x1c04e0,
  and the persist face's key accessors and GetRefCount. The three secondary faces' QI / Release thunks (0x4bd4de / 0x4bd4e6 /
  0x4bd4ee, 0x4be14a / 0x4be152 / 0x4be15a) are the compiler's (status entries, no hook). Their AddRef thunks are folded.
- **Creation**: Create 0x4bc570 (constructor inline, registered by the cTSSimCOMDirector constructor) is the only site. The four
  vtables are referenced only there and by 0x4bb7d0. `new (std::nothrow) cTSNeighborManager` is the switch (bisect: FUN_a04bc570).
  The destructor is out of line (FI's rule).
- **Self-calls** (the old `Manager()` / `Owner()` casts and slot calls) became plain virtual calls. That covers GetNeighbor
  from Import, RemoveNeighbor, CollectRelatedIds, DeleteNeighborResources, CreateNeighbor and the persist face's
  GetGroup / GetKey. Mutants that devirtualise three of them are killed.
- **Shared-interface return types**: `cITSDataContainer` slots return `bool`. In CollectReferenced the original ORs the raw
  low byte of AddSourceKey into its result, while ours ORs a normalised bool. Tests can't see the difference (every fake returns
  0/1), but a real context that returned another non-zero byte would differ in the result's low byte.
- **Tests**: a class helper header (`nbrmgrshape`, about 110 lines on tests/shape.h) holds the face offsets, slot counts,
  arity tables, per-route vtable copies with fakes patched over them, and `Call<Fn>(ctx, object, rva, face, NBRMGR_ADAPTER(f),
  args)`. `kNoFace` marks the non-virtual members, which run the adapter on routes 1 and 2. All 29 existing tests run three
  routes, and route 0 is compared with each. The objects on every route come from our constructor. Routes 0 and 2 then get the
  game's vtables, and vtable words are coded (copy / route's class vtable). NeighborManager_Slots covers the folded slots and the
  six thunks: route 0 calls the game's vtable slot (checked to hold the RVA) and route 1 calls our vtable's slot. 18 mutants
  (slot order, face order, QI face, adapter dispatch and adjustment, devirtualised self-calls, IsDirty normalisation, key
  accessor, Release bound, constructor and destructor, adapter delete flag, registration face) were all killed.
- **Byte matches** (45 entries with a verdict), v8: 8 MATCH. Release 0x4be130 (gained, FF's form), Write 0x4bf6c0,
  RegisterMessages 0x4bd270 and UnregisterMessages 0x4be650 are gained. GetGZCLSID, SetDirty, CountRelatedNeighborsOf and SetKey
  are kept. SetKey matches only under v8 (a vtable tie); v6 gives 0.571, so v6 has 7. QueryInterface 0x4bd480 is 0.676 (94 B;
  its five cases did not take FF's one-tail-per-case form). **Lost**: CountRelatedNeighbors 0x4bfd00 (153 B). It is recursive
  and `__declspec(noinline)`, so its adapter is a 5-byte tail jmp. Hooking the member directly would keep the match, but
  hooks.h's `MemberAddress` rejects the class's multiple-inheritance member pointers. A helper that takes the pointer's code
  word, or a static recursive helper, would win it back. UpdateKeyMap and RemoveNeighborEffects (never matched) are jmp adapters
  too.

- **Callees made ours afterwards (lane FU)**: the tutorial step AddTutorial 0x4a27a0 and DeleteFiles 0x4a2950 (4.7 KB, what
  Remove does to a neighbourhood's files; thiscall with `this` unused, kept a member as HasPackage) are non-virtual members in
  src/ts/cTSNeighborhoodManagerLoad.cpp next to Load (they share its directory scan wrapper and the inlined name part 0x1c8674;
  origcalls.py wants each original call in the file of the entry that declares it, so the wrapper stays in that one file),
  hooked through adapters. The list assign 0x41d6e0 is ServiceRefVector::AssignCounted
  (src/simantics/ServiceRefVectorAssign.cpp, SimAnticsGather's table). Load's and Remove's tests keep their isolation by
  standing the same stand-in in over our member too: a member pointer of a class with three bases is two words, so the tests'
  `MemberCode` takes its first word (the code address of a non-virtual member) rather than hooks.h's `MemberAddress`.

## Six faces, a hook-shaped base twin, two stages: forwarding overrides, then bodies in the class (cTSPersistSystem, lanes FX, GD)

src/ts/cTSPersistSystem.h (the class at the end of the file), src/ts/cTSPersistSystemShape.cpp, the shared
src/gz/cIGZPersistResourceManager.h and src/gz/cGZPersistResourceManagerShape.*, tests/ts_persist_system_fx.cpp. The class
has 165 slots on six faces (+0 the resource manager's 58, +4 the system service's 13, +8 cRZUnknownMT's 6, +0xa8
cITSPersistSystem's 75, +0xac cIGZFrameWorkHooks' 11, +0xb0 the scene graph's group-name translation provider's 2), ~150
verified bodies written hook-shaped over eleven test files, and a base (cGZPersistResourceManager, 0xa8 bytes) that is
another group's hook-shaped struct. That does not fit one lane, so it is converted in two stages.

- **Stage A (done)**: the real class, `cTSPersistSystem : gz::cGZPersistResourceManager, cITSPersistSystem,
  cIGZFrameWorkHooks, nRZSceneGraph::cGroupNameTranslationProvider` (the base: `cIGZPersistResourceManager, rz::cRZSystemService`),
  compiler vtables and thunks, our constructor and destructor at both levels; every slot an override that forwards to the
  existing hook-shaped member (`PrimaryBody()`, `ServiceBody()`, `ITSBody()`, `HooksBody()`: `reinterpret_cast` of `this` or
  the face, as the member expects). The old RVA hooks are unchanged and still serve direct calls; the constructor hook
  0x1d8b90 is the switch (without it the game builds its own object and nothing new runs).
- **Stage B (done, lane GD; below)**: the bodies are members of the class (Self() gone), the hooks one-statement adapters,
  the existing tests on two routes, and an Adapters test.
- **A twin for a base someone else owns** (EL's pattern): `gz::cGZPersistResourceManager` has the struct's layout
  (static_asserts per field against `::cGZPersistResourceManager`) and its slots run the struct's members on `this`
  (`Hooked()`). The calls those bodies make through `this`'s vtable reach ours. The base is only ever built inside
  0x1d8b90 (one caller of 0x9b3f30; the vtables 0xe60274 / 0xe60350 / 0xe60388 referenced only by its constructor and
  destructors), so hooking its constructor and destructors is safe. Its Shutdown slot (0x9b57e0, 337 B, never reached on
  cTSPersistSystem, which overrides it) calls the original.
- **Hook-shaped bodies return bytes; the interfaces say bool**: shared interfaces (cIGZSystemService, cIGZFrameWorkHooks,
  cIGZUnknown) declare `bool`, the bodies `uint8_t`; the overrides write `!= 0`. Game callers test `al` only, so this is
  only visible in a Slots test that compares whole `eax` (compare by kind: word, byte, bool, void).
- **Folded slots become inline overrides**: ITS 15 (`ret 8`), 19 / 65 (setters of +0xf0 / +0x1e0), 60 / 66 (getters of
  +0xb4 / +0x1e0); primary 29 is the base's vf27 body (0x1e36e0, the same RVA as base slot 27).
- **Library map destructors**: the id-range map's destructor 0x15d6a0 is a library match; ours is
  `std::unordered_map<uint32_t, uint32_t>`'s destructor run over the bytes (gz::DestroyPersistU32Map), not an original call.
- **Tests (tests/ts_persist_system_fx.cpp)**: Construct compares every dword of the two objects, vtable words coded and the
  heap structures by shape and allocation size. Destruct runs four routes (adapter, our +8 slot 3 with flags 0 / 1, the
  adapters on a game-built object with trap copies of its six vtables, arity-matched up to seven words) and compares the
  release log, freed blocks and the bytes left. Slots walks all 165 slots: a forwarding slot's body is patched with an
  arity-matched recorder (it must be reached once with the right face pointer and the arguments unchanged) and the game's
  vtable must hold that body's RVA in the same slot (so slot order and face order are checked against the game); the other
  slots run on both sides' objects. The +8 slot 3 is the Destruct test's; any slot in neither table fails.
- **Pitfall: a vector growing after a destructor can take a block just freed**: HeapValidate on the freed blocks gave random
  failures until the result vector was sized before the destructor ran (its growth reused a 0x18-byte map sentinel).

## A class with 28 slots still game code, forwarded; counted members for destruction order (cTSWantSimulator, lane GA)

src/ts/cTSWantSimulator.{h,cpp}, tests/ts_want_simulator_shape.h, tests/ts_want_simulator.cpp, tests/ts_want_simulator_slots.cpp.

- **Faces**: `cITSWantSimulator` (64 slots, declared in the class header; `virtual ~cITSWantSimulator() = default;` at slot 62
  between slots 61 and 63, the deleting destructor 0x4862e0), `cIGZMessageTarget2` (+4), `cITSDataContainer` (+8). Folded slots
  became overrides: AddRef 0x15e520, GetTick (slot 26, 0x22fa70), the container's CollectReferenced / Export (0x18a7a0,
  `xor al, al`). The four QI / Release thunks of the secondary faces (0x4927f9 / 0x49481a, 0x492801 / 0x494822) are the
  compiler's (status entries, no hook); the AddRef thunks are folded.
- **Slots still game code (28, about 29 KB) are forwarders** (handoff D2): `return OriginalFunction<Fn, rva>()(this, ...)`, every
  argument and the result a whole dword (an `int16_t` parameter would drop the high half the original may pass on), the +4 / +8
  faces' slots (DoMessage 0x487dd0, Import 0x492fd0) with `this` cast to the face. Their RVAs are the constructor entry's
  `original_calls`. WantSimulator_GameSlots checks each: a recording stub patched over the original's entry must be reached
  once from our vtable's slot, with the face as `this`, the arguments in order and the result returned. A slot-order mistake
  among forwarders would otherwise only show in game.
- **Counted raw pointers as members with a releasing destructor** (`WantRef`): the original releases +0xc4 / +0xc0 between the
  vectors and the maps, +0x94 / +0x90 after the 0x98 map, +0x24 / +0x20 / +0x1c before the id set, which is exactly the
  reverse declaration order once those fields are members with destructors. The destructor body is empty (out of line).
- **A narrow parameter the callers pass whole**: Counts (slot 17) passes its type dword to slot 7; with slot 7 declared
  `int16_t`, our call sign-extended it and the fake that logs slot 7's argument showed it. Slot 7 takes `uint32_t` now.
  Before narrowing a slot's parameter, check what its callers push.
- **Creation**: one site, 0x48d210, which calls the constructor 0x4855d0; the vtables are referenced only by the constructor
  and Destruct 0x485ba0. The constructor hook (placement new) is the switch (bisect: cTSWantSimulator_Construct).
- **Tests**: tests/ts_want_simulator_shape.h (about 90 lines on shape.h, FR's layout); every simulator, on every route, comes from
  our constructor and carries copies of its route's vtables with the fixtures' fakes patched over them. The 46 cases run three
  routes (the WantMemoryStore / WantSimContext ones two). Slot 30 got a logging forwarder (IsWantAllowed's self-call).
  WantSimulator_Destruct had an order dependency of its own: the log vector's reallocations were recorded as frees of
  whichever side grew it first (it failed when run alone); the log is reserved now.
- **Byte matches** (hook shape: 7 MATCH): v8 8 MATCH, v6 8. Kept: Release, PositiveAttributeA1, TogglePaused, IsPaused,
  FlushUpdates (adapters) and WantMemoryStore::SyncTick. Gained: GetWantDefinition 0x48dfc0 and DefinitionsSlot7 0x48dfd0
  (8 B tail jumps). Lost: the deleting destructor 0x4862e0 (0.917): its hand-written adapter calls our destructor, and the callee
  proof against 0x485ba0 (hooked by the Destruct adapter, a jmp) fails on the inlined WantRefList destructor. Value48, Value40,
  List30 and List38 score 1.000 through the vtable tie (a std::map call target only).

## Last slots and the shape in one lane, five faces, tests kept in one file (cTSNHoodOccupantManager, lane FY)

src/ts/cTSNHoodOccupantManager.{h,cpp,size.cpp}, src/hook/tables/cTSNHoodOccupantManager.cpp, tests/ts_nhood_occupants.cpp.

- **Order**: the eight slots still game code (removal, rect query, road snaps, road groups: 3.9 KB) were written, hooked and
  difftested in the hook shape first, committed as a checkpoint, then the class was converted. Writing them as face members
  and moving them into the class afterwards cost little: the bodies only lost their `Owner()` / `manager->` prefixes.
- **Faces**: `rz::cRZUnknown` (+0), `cITSNHoodOccupantManager` (+8, 26 slots, declared in the class header), cIGZSerializable
  (+0xc), cIGZPersistResource (+0x10, the key at +0x98) and cIGZMessageTarget2 (+0x14). The folded slots became overrides or
  stayed the base's: AddRef / Release forward to rz::cRZUnknown, RemoveRef / RefCount are inherited, AsPersistResource
  (0x4735d0) is an inline static_cast, and the persist face's key accessors and GetRefCount are inline on `mKey`. No status
  entries for them (shared bodies); NHoodOcc_Slots tests them through our vtables.
- **Creation**: Create 0x4a91f0 calls Construct 0x4a7ff0, its only caller, and the vtables are referenced only by Construct and
  the deleting destructor 0x4a84a0. The switch is two hooks: Create (`new (std::nothrow)`, hooked directly, cdecl) and the
  Construct adapter (placement new). Turn off both to bisect.
- **Destruction order**: the grid, the pending vertices, the id set and the road groups each sit in their own anonymous union.
  The out-of-line destructor destroys them in the original's order (groups, ids, vertices, cells) before the four lists.
- **Road groups** are `std::vector<cTSNHoodRoadGroup>` whose element is a tile vector over GZServiceAllocator. The group
  declares its copy operations, so it has no move constructor and reallocation copies (the original's 0x4a7630 uses its copy
  constructor 0x4a7ea0). A static_assert pins that. The group vector's destructor replaced the call to 0x4a8250, and the
  difftest compares capacities.
- **Self-calls** that the original makes through the vtable stay virtual: the four Create functions in Read, AsPersistResource
  and GetKey in Save, RemoveOccupant in FindLinkedOccupants, and FindOccupantsInRect (twice) in SnapRoadsInRect. The tests'
  fakes sit in those slots, and mutants that devirtualise two of them are killed.
- **Tests** stay in one file. A route block (about 90 lines) on tests/shape.h follows FR's helper: `OccCall<Fn>(ctx, m, rva,
  face, OCC_ADAPTER(f), args)`, `kNoFace` for the five non-virtual members, per-route vtable copies with the fixture's fakes in
  `gPatch`, and a trap-hit count added to every blob. Unlike FR, the objects still come from the fixture's seeded bytes
  (MakeManager), and Install puts the route's vtable copies on them. Sweep runs route 0 once and compares it with routes 1
  and 2. The call sites were rewritten mechanically (`ours ? m->F.f(a) : c.Original<T>(rva)(&m->F, a)` became one OccCall);
  only QI, the deleting destructor, Construct / Create, the Create* images, GetList and GetGZCLSID needed hand edits.
  shape::Ours builds our object once per run, and its generator would read the clock, so OCC_TEST fixes the clock seed and
  reads our vtables before any heap-poisoned comparison. NHoodOcc_Slots covers 22 inherited, folded and thunk slots, route 0
  against route 1.
- **Freeing is observable**: a deleting-destructor adapter that tests the wrong flag bit only leaks, and the first shape-mutant
  run let it survive. The destructor test now wraps KERNEL32!HeapFree in the original image's import table and in the test
  executable's, and counts frees of the object's block on every route. Both flag mutants are now killed. Other classes'
  destructor tests can reuse this (FreeWatch, tests/ts_nhood_occupants.cpp).
- **Mutants**: 31 on the eight slots (two killed only after the tests forced the cases: flagged roads in the second pass of
  SnapRoadsInRect, a 19-tile trace). 15 on the shape: adapter dispatch, QI default and face, destructor and constructor,
  AddRef, deleting flag (two), devirtualised Read / SnapRoadsInRect self-calls, SetKey, GetGroup, GetRefCount,
  AsPersistResource and a thunk adapter's adjustment. All 46 are killed.
- **Byte matches**, v8 (`--brief`): before, 4 MATCH (GetGZCLSID, GetOccupantLayerMask, UpdateOccupantPosition, Initialize; v6
  the same 4). After, 6 MATCH: GetGZCLSID and GetOccupantLayerMask are kept, and the four QI thunks 0x4aa0e7 / 0x4aa0ff /
  0x4aa0ef / 0x4aa0f7 are gained by the vtable tie (v6 0.286 each, so v6 has 2). **Lost**: Initialize (0.850, because the
  adapter's static_cast from the face tests for null, which the hook shape's Owner() did not) and UpdateOccupantPosition (1.000
  by the tie, but the original calls 0x4aa550 / 0x4a9c10 where ours calls our members, whose hooks are adapters). Both come
  back if `MemberAddress` accepts the class's member pointers, so the non-virtual members can be hooked directly.

Stage B (lane GD): src/ts/cTSPersistSystem.cpp, tests/ts_persist_system_shape.h (routes), tests/ts_persist_system_routes.cpp
(Adapters), the eleven converted test files.

- **Bodies in the class, moved by script**: the four face structs, their Self() and thunk templates are gone; each body is the
  override of its slot (or one of four non-virtual members: NotifyListeners, ReleaseSegments, SetUpSegment,
  OpenContentFolder), with its notes above it. The signatures are the interfaces': the key slots take the dword key
  (`Ptr<const uint32_t>(key)` inside), `bool` returns. Self-calls still go through the face's vtable as before (ifaces views,
  `VirtualCall<..., N>(ITSFace(), ...)`): virtual calls, not yet the plain `X(...)` form (that changes which face the
  compiler dispatches through for a member two bases declare, e.g. GetGroupIdForPathChars: ITS 10 and translation 0).
- **Raw bool**: OnIdle and Shutdown return the base's byte unchanged through the interface's `bool` (the original passes `al`
  on; a test comparing `eax` saw 2 become 1). `RawBool(uint8_t)` memcpys the byte into the bool; no normalisation.
- **Adapters inline their bodies**: `[[msvc::forceinline_calls]] return static_cast<cTSPersistSystem *>(face)->
  cTSPersistSystem::X(args);` compiles to a copy of the body (with the static_cast's null test for a secondary face), not a
  jump. No static check can tie an adapter to our vtable's function; the check is behavioural (below).
- **Non-virtual members hooked at the member**: `MemberAddress<&cTSPersistSystem::X>()` (this-adjustment 0, checked at compile
  time). Through an adapter, vf49 / vf52 lost their byte match: their call to NotifyListeners reached our adapter, not a
  function at 0x1de870. Hooking the member gave both back.
- **Secondary-face AddRef / Release / QI thunks**: the compiler's, in our vtables only; their 13 hooks are gone (as FA's).
  TSPersistSystem2_Thunks calls them through our vtables and checks the game's slots hold their RVAs.
- **Two routes (tests/ts_persist_system_shape.h)**: `psshape::Call(PS(Name), face, args...)`; route 1 calls our vtable's
  function in the slot where the game's vtable holds the RVA (found by FindSlot over the six game vtables); route 2 the
  adapter, with an arity-matched trap in that slot of the vtable the object carries: in place in a fixture's table whose slot
  holds code or nothing (some fakes know their object by its vtable word, so a copy would change what they log), otherwise in
  a copy the object carries for the call. Never written in place otherwise: a seeded world's random vtable word can point
  into live heap, and writing a trap there broke a later test (order-dependent). A face with no vtable or an unreadable one
  is guarded anyway (a dispatch faults). PS_TEST runs each body on both routes and labels failures by route.
- **TSPersistSystemGD_Adapters**: every hooked adapter must have run on route 2 guarded. Tests that ran before it count; for
  the rest it runs the tests registered at that RVA, route 2 only (alone it reruns 88). Not covered: the adapters of the two
  byte-match-only slots (SetKeyedObject 0x1e5200, vf168_56 0x1e3b10: no difftest exists for them).
- **Matches (v8)**: 12 / 102, FX's twelve; 7 of them only through the vtable tie (v6: 5 — GetServicePriority, vf56, vf49,
  vf52, ClearSpeculativeLoader; the seven tie-only ones are the adapter's face cast plus the body). GetResource 0x1e08cf
  is size-built (a `.size.cpp` file would bring it closer).
