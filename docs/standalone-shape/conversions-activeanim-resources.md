# Conversions to real inheritance: cActiveAnim's subclasses, scenes, shared channels, proxies, resources, path data

Part of the standalone shape (`docs/standalone-shape.md`: the rules, the recipe and the checklist; read that first).

Worked conversions on the recipe in `docs/standalone-shape.md` (lanes 261122g-261123a), one section per class or
family, named by its situation. Read the section that matches yours, never the page whole.

## The subclasses (lane 261122g: cActiveAnimEvent)

`class cActiveAnimEvent : public virtual cIActiveAnimEvent, public cActiveAnim` (RTTI order; `cIActiveAnimEvent :
public virtual cIActiveAnim`, no slots of its own). MSVC 14.40 lays it as the image's 0x78 bytes (primary vtable +0,
cActiveAnim's vbptr +4 extended with the cIActiveAnimEvent row, members +0x34..+0x5c, vtordisps +0x60 / +0x68, unknown
+0x64, face +0x6c, the interface's vbptr +0x74). What the base recipe needs on top, for a subclass:
1. **Tools first.** `tools/arity.py` now numbers a class whose bases are all virtual from slot 0 (its own primary
   vtable) and checks a class's virtual bases' slots as known; before, every new virtual of such a class was a false
   ERROR. `tools/archive/matchcheck.py` resolves a hook target named by `/alternatename` (the alias constructor) to the symbol it
   aliases, so a byte-matched constructor keeps its check (was NOSYM).
2. **Slots the class adds go in as new virtuals in the image's order** after the base's (primary slots 9, 10 here).
   A slot whose body is not ours yet is still a virtual member whose body forwards through `OriginalFunction<>` (slot 9
   -> 0xa09540); list that RVA in the constructor entry's `original_calls`, since our vtable now reaches it.
3. **Base calls are qualified** (`cActiveAnim::QueryInterface`, `cActiveAnim::AddTime`), calls of the class's own slots
   are plain virtual calls. Keep an explicit vtable read only where the image reads the slot before evaluating the
   arguments and the order is observable.
4. **Tests:** `tests/vtable_faces.h` (shared): `VTFACES_TABLES(LIST)` names our `??_7` / `??_8` tables for the linker
   and `VTFACES_MAP` maps a dumped word to the image's table of the same face; `vtfaces::CallSlot` / `SlotCase` for the
   slots test (tests/anim_active_event_slots.cpp is the model: per face, every slot not excluded, the side's own
   vtable). The table symbol names come from the object's symbol table (matchcheck's `Obj`, or `dumpbin /symbols`):
   for a subclass, the vbtables are `??_8X@ns@@7B<base>@1@@` per base that has one, the face vtables
   `??_7X@ns@@6B<base>@1@@`. The image's tables of the same faces: the classinfo's vtables plus the vbtables at the
   constructor's stores (`decompile` the constructor). The base class's fixture `VtWord` stays the fallback.
5. Equivalent mutant: swapping a virtual and a non-virtual base in the base list changes nothing (MSVC lays the
   non-virtual bases first and the virtual ones in the same order either way); the RTTI order is still the one to write.

**New obstacle: a destructor body that can throw.** MSVC 14.40 gives a C++ destructor an unwind action that destroys
the base subobjects when the body throws (`noexcept(false)` or not); the image's destructor frames have none (the base
is left as it was). The Event's destructor only throws if a member's Release throws, and its members hold only our
cEventChannel / cEventKey, whose Release can't; the Destruct tests no longer draw a throwing Release (noted in the status
entries, a testweaken item to justify at merge). A class whose destructor can reach a throwing callee needs the
`Manual<T>` / hand-written destructor approach of recipe step 3, or stays hand-built.

Mutants (Event, 11): primary slots 9/10 swapped, `virtual` dropped on slot 10, mFlag5c widened, AddTime's body, a
constructor key value, the destructor's release order, QI's face, an adapter distance, Update's value, a member
initialiser: killed; the base order swap: equivalent (above). mutgen's standard set (38): the dropped forward of
slot 9 survived until the slots test called slot 9 too (on 0xa09540's first branch, an owner without a clip): a
forwarded slot still needs a case in the slots test. Not converted in this lane, for budget, in this order:
cActiveAnimWithData<Attribute / Camera> (src/sg/cActiveAnimAttributeBase.h: `cActiveAnim, virtual cIActiveAnimX`, the
face at +0x5c, shared body 0x9f6f40 both vtables reach), Skeletal, Loco.

## Attribute, Camera and Skeletal (lane 261122i)

`cActiveAnimAttribute : cActiveAnim, virtual cIActiveAnimAttribute` and `cActiveAnimCamera : cActiveAnim, virtual
cIActiveAnimCamera` (0x68 bytes: vector +0x34, four data faces +0x40, vtordisps +0x50 / +0x58, unknown +0x54, face
+0x5c with its vbptr +0x60, the interface's vbptr +0x64); `cActiveAnimSkeletal : cActiveAnim, virtual
cIActiveAnimSkeletal` (0x54: data +0x34 / +0x38, vtordisps +0x3c / +0x44, unknown +0x40, face +0x48 with its vbptr
+0x4c, the interface's vbptr +0x50). MSVC 14.40 lays all three as the image does. On top of the recipe above:
1. **A template the RTTI doesn't have stays out of the class tree.** The old `cActiveAnimWithData<Traits>` became two
   real classes and one `template <class C> struct cActiveAnimOutletBodies` holding the shared slot bodies (FindOutlet,
   MakeChannel, Update, QueryInterface), instantiated for both in one .cpp; each class's overrides forward to it. A
   body the image shares between the two vtables (face slot 0, 0x9f6f40) is hooked to one class's adapter (same layout);
   the other class's override is reached only through our vtable, and the slots test covers it.
2. **Base stand-ins must patch what the derived class calls.** A test that stands in the base's destructor or
   QueryInterface by patching `cActiveAnimAdapters::Destruct` / `QueryInterface` misses our side once the subclass is
   real: the compiler's destructor calls `??1cActiveAnim@nGZSceneDBAnim@@UAE@XZ` and a qualified base call calls
   `?QueryInterface@cActiveAnim@nGZSceneDBAnim@@UAE_NIPAPAX@Z` directly (the adapters are inlined forwards). Name those
   symbols in the fixture with `/alternatename` and patch them (tests/anim_active_skel_fx.h). Words a stand-in logs from
   the object pass through `VtWord` like the dumps.
3. **A slot whose image body serves other classes** (Skeletal's Step, primary slot 9, also in the image's IK, LookAt and
   LookAtDog vtables): a virtual member, hooked through an adapter that takes any object of the family (their base
   part is at +0, so `this` needs no adjustment). The image's subclasses also call the constructor with flag 0 and the
   destructor directly; the alias constructor and the destructor adapter serve them unchanged. The slot's own tests
   alternate the routes: even seeds the hook's entry, odd seeds slot 9 of each side's primary vtable (the image's
   0xe64c7c, ours `??_7cActiveAnimSkeletal@nGZSceneDBAnim@@6B@`), so a slot-order mutant fails them without a separate
   case (Step needs its whole fixture).
4. **A destructor the image marks noexcept** (Skeletal's frame terminates on a throw): `~X() noexcept override` is
   allowed over the base's `noexcept(false)` and gives the same terminate.
5. **Pointers through raw slots:** `RawSlot<N, void *>` returns the answer as a pointer, so the pointer/word round trips
   of the hand-built code (`P(RawSlot<N>(...))`, `uint32_t(uintptr_t(p))` for pointer arguments) go away (shape.py's
   ptrword 6 -> 1 over the eight files; the one left is Attribute's FindOutlet result word).
6. **Slots tests of a subclass**: the primary slots after the destructor are cActiveAnim's event-key slots, which read
   the key list unchecked; lay the list for those cases (a null one crashes the original side).

Loco was left hand-built in this lane (its destructor's throw is not a member's Release); lane 261122k converted it
(below).

Mutants: Attribute / Camera 15 own (slot order, `virtual` dropped on FindOutlet and MakeChannel, members swapped,
a member widened, Advance's and QI's bodies, the destructor's clear, the Camera's constructor and destructor) 14 killed,
the interface base made non-virtual fails the layout static_assert; mutgen 40/40. Skeletal 13 own 11 killed (a virtual
before Step and `virtual` dropped on Step by the Step tests' table route and Update; Update's Step call made qualified;
members swapped or widened; QI's AddRef and part cast; the release order; the constructor's unwind; the Step adapter
unqualified), the non-virtual interface base and the dropped Advance override don't build; mutgen 14/15, the survivor
equivalent (the F1 face's address computed after the channel's slot 15 call: a pure read of the singleton's vbtable).
shape.py over the eight Attribute / Camera / Skeletal files: vtstore 29 -> 0, ptrword 6 -> 1, offset 3 -> 0, slot calls
115 -> 112, headers with no virtual 4 -> 0.

## Loco (lane 261122k): a destructor whose throw the tests stop drawing, four forwarded slots

`cActiveAnimLoco : cActiveAnim, virtual cIActiveAnimLoco` (`cIActiveAnimLoco : virtual cIActiveAnim` with two slots of
its own, PlanFromRequest then Clear; 0x114 bytes: cycles +0x34, time +0x40, set +0x44, marks +0x48, slot values +0x50,
slot objects +0xa0, blend +0xf0, vtordisps +0xf4 / +0xfc / +0x108, unknown +0xf8, face +0x100 with its vbptr +0x104,
part +0x10c with its vbptr +0x110). MSVC 14.40 lays it as the image does. On top of the recipe above:
1. **The destructor's throw (the user's rule of 2026-11-22, notes/decisions.md).** The destructor (0x9f9a30) calls the
   face's ClearChannels (0x9fda40) directly, and that can throw (the base's ClearChannels, the cycles' slots, the set's
   Release); the image's frame then leaves without destroying anything, MSVC's destroys the base. The game never throws
   there, so the destructor tests keep drawing the throw (every other value of a seed unchanged) but no longer make it,
   say so in a comment and in the status notes, and set the two throw paths as covered elsewhere: ActiveAnimLoco_ClearChannels
   still makes every one of them. That is the only narrowing; any other difference is reported, not narrowed.
2. **The interface with slots of its own has its own primary vtable:** cIActiveAnimLoco's vtables are
   `??_7cIActiveAnimLoco@nGZSceneDBAnim@@6B@` (its two slots), `6BcIGZUnknown@@@` and `6BcIActiveAnim@1@@`; the class's
   primary is `??_7cActiveAnimLoco@nGZSceneDBAnim@@6BcActiveAnim@1@@` (not `6B@`: the virtual base has a vfptr of its
   own). Check the names in the object's symbol table before writing the fixture's list.
3. **Slots still the image's: forwarding overrides, reached through our vtables.** Primary 15 TurnToward 0x9fa6d0 and 16
   BlendFromSource 0x9fa0e0 (`this` the object), face 10 Update 0x9fab70 (`this` the face's static place, as after the
   image's thunk 0x9fab64) and part 0 PlanFromRequest 0x9fdaa0 (the part's, after 0x9fda98) are virtual members whose
   bodies call `OriginalFunction<>` with that `this`; the constructor's status entry lists the four in `original_calls`.
   The slots test patches the four image bodies with logging stand-ins (`shape::CodePatch` on each RVA), so both sides
   run into the same stand-in and a wrong `this`, argument order or slot shows; the bodies themselves need no fixture.
4. **A hand-built body's raw reads become virtual calls where the image makes them:** Advance's two reads of the face
   (the owner, then the owner list, each through the vbptr) are `Owner()` and `OwnerList()`; the compiler re-reads the
   vbtable for each, as the Update test's row change mid-call checks.
5. **The slots test of a class with many fixtures lives beside them** (tests/anim_active_loco_add.cpp, ActiveAnimLoco_Slots:
   the adders' shells and the framework stand-in are there). Face slot 0 runs with the time it already has (its early
   return); primary 11 (FindCyclePair, the pair tables' fixture) is left out, which still shows a body moved into or out
   of it, since every other primary slot is called.

Mutants: 16 own (primary and face slot order, `virtual` dropped on ClearCycles, the face and part distances, QI's
`!ppv` test, members swapped or widened, the destructor's ClearChannels, a forward's `this`, the constructor's
members), all killed (three by a runner crash); mutgen 56: 21 killed, 24 don't build, 11 survived, all equivalent:
nine swap the order of the adapters' static declarations, one drops the call of cActiveAnim's empty AddTime, one swaps
a pure read of the owner with a fresh holder's reset. shape.py over the Loco files: vtstore 13 -> 0, original
calls 0 -> 4 (the forwards), headers with no virtual 1 -> 0; lines .h 169 -> 205, .cpp 527 -> 562, hook table 38 -> 36.

## Anim scenes on cSGResource (lane 261122k): cAnimScene and cCinematicScene

`cAnimScene : nGZSceneGraph::cSGResource, virtual cIAnimScene` (`cIAnimScene : virtual cISGResource`, 12 slots; 0x6c
bytes, the virtual base at +0x5c, the face at +0x64) and `cCinematicScene` the same shape (18 face slots; 0x74 bytes,
+0x64 / +0x6c). MSVC 14.40 lays both as the image does. On top of the recipes above:
1. **Vtable names when the virtual base has a vfptr of its own:** the primary is named after the first non-virtual base
   with a vfptr, `??_7cAnimScene@nGZSceneDBAnim@@6BcGZPersistResource@@@` (not `6BcSGResource`), the face's
   `6BcIAnimScene@1@@`, the virtual base's `6BcISGResource@nGZSceneGraph@@@`; the vbtables `??_8...7BcSGResource@...` and
   `7BcIAnimScene@1@@`. Read them from `dumpbin /symbols` of the object, not by analogy.
2. **A face slot whose name a base already uses must be renamed:** the face's slot 11 (scene) / 7 (cinematic) gives the
   name; called `GetName` it overrides cISGResource's slot 17 instead of making a new slot. It is `GetSceneName`; the
   mutant that renames it back does not build, so the rename cannot drift silently.
3. **Folded and adjustor slots become own bodies reached only through our vtables:** the cinematic face's slots 0, 5, 6, 7
   and 17 (the image's shared_vf_* bodies) and 1 (an adjustor), the scene's face slot 3 (SetName, adjustor), and both
   classes' records 18 / 19 (own literals "_ansc" / "5as", "_cine" / "5cs"); none has a hook row, so the slots tests are
   their only route, and the constructor's status entry says so.
4. **Write is declared void (as cSGResource's slot) but the image's returns a value** its adapter row passes on: the body
   is `WriteScene`, returning it, and the override and the adapter both call it.
5. **Probes that log `Rec`'d raw words:** a dump of a table word must map our compiler's table to the image's after the
   `Rec`, i.e. compare against `Rec(P(&VTF_x))` and replace with `Rec(VtWord(...))` (CNFX_REC_ in
   tests/anim_res_cinematic_fx.h); mapping before the `Rec` leaves our words unmapped.
6. **Slots tests:** AnimScene_Slots (2100 seeds, 21 cases) and CinematicScene_Slots (2700 seeds, 27 cases) call each own
   slot through the table the object carries at +0, the virtual base and the face, on both sides' constructed objects.
   The scene's Rebase test was strengthened (both sides): after the decoy's second call the list's begin moves by one
   event, which killed mutgen's swap of the begin read before GetTime.

Mutants: scene own 16, 14 killed and 2 don't build (the GetName rename, the non-virtual face base); mutgen 30, all
killed after the Rebase strengthening. Cinematic own 15: 12 killed, 1 doesn't build (the non-virtual face base), 2 survived, both equivalent (GetSceneName
reading the name's text directly instead of through the string's ToChar slot: the name is always a real cRZString, whose
slot gives that same pointer; the destructor without its `clear()` before the vector's destructor, which destroys the
same actors in the same order); mutgen 25, all killed. shape.py: vtstore 8 -> 0 for
each class; lines scene .h 172 -> 193, .cpp 272 -> 325; cinematic .h 192 -> 222, .cpp 296 -> 359; hook table
AnimResources.cpp 83 -> 82.

## Shared channels (lane 261122l): cSharedChannel, cSharedChannelCubicKeys, cSharedChannelUniformFrames

`cSharedChannel : virtual cISharedChannel` (0x8c bytes: the virtual base at +0x88 behind its vtordisp at +0x84),
`cSharedChannelCubicKeys : virtual cISharedChannelCubicKeys, cSharedChannel` (0xa8: the keys face +0x9c, the
cISharedChannel face +0xa4) and `cSharedChannelUniformFrames : cSharedChannel, virtual cISharedChannelUniformFrames`
(0xa4: the face +0x94, the list face +0x9c, the list interface's own vbptr +0xa0). MSVC 14.40 lays all three as the
image does, vtordisps included. On top of the recipes above:
1. **A base whose subclasses are converted one at a time:** the base's constructor hook goes through
   `/alternatename:_AN_cSharedChannel_Constructor` (a code address, `extern "C" const uint8_t`), and the subclasses not
   yet converted (cSharedChannelFunctionHair here) call that and `cSharedChannelAdapters::Destruct` with their own object,
   so the base's fields are built by our compiler's code whatever the most-derived class. The base's constructor does not
   read the most-derived flag (the class is abstract), so flag 0 is what a hand-built subclass passes.
2. **A class no lane owns that shares the base (nTSSG::cSharedChannelFunction)** reaches our bodies through the hooks
   only: its constructor and destructor call the hooked 0x9d8fc0 and 0x9d90c0, and its face's vtordisp thunks jump to
   the hooked body RVAs, where the adapters take `this` as the face's static place in cSharedChannel (object + 0x88; the
   thunk has already applied the vtordisp). Nothing in our vtables is on its route, so the adapters' distance is the
   only fact it depends on; the base's per-slot tests (the image's tables, one slot ours) still check it.
3. **Two copies of an interface:** cISharedChannelCubicKeys derives non-virtually from cISharedChannel (its 57 slots are
   cISharedChannel's 29 and 28 more), so the class has two cISharedChannel faces; the image's second (0xe631e8) holds
   thunks into the keys face's bodies. Overriding once in the class fills both with the compiler's thunks; the slots
   test calls each face's every slot, which is what shows a slot routed to the wrong face.
4. **Vtable names:** the primary of a class whose first base is virtual and whose second has a vfptr is named after that
   base (`??_7cSharedChannelCubicKeys@nGZSceneDBAnim@@6BcSharedChannel@1@@`, likewise UniformFrames'); the interface
   with its own vbptr has a vbtable of its own (`??_8...7BcISharedChannelUniformFrames@1@@`). The fixtures'
   VTFACES_TABLES lists (tests/anim_keys_*_tables.h) name every table and vbtable the constructor stores, and their
   MapTables reads the face places from the vbtable before mapping the vbptr itself.
5. **Slots tests and their fakes** (SharedChannel_Slots, AnimKeys_CubicKeys_VTables, AnimKeys_UniformFrames_Slots): every
   slot of every table the object carries, on both sides' objects built by the image's constructor, the tables then set
   to the image's or ours. Calls the per-slot tests answered from fakes now reach real bodies, so the fakes the bodies
   call through must answer as the per-slot tests' do: the owner's slot 6 (GetOwnerInfo), a target whenever a body uses
   it unchecked (Read, Write, IsConstant and Collapse with frames), Apply's evaluator never null and the compare words of
   its target's slot 4 only when the slot 0 words differ. These are the per-slot tests' own conditions, not narrowings.
   A diagnostic `fprintf(stderr, ...)` inside a side's run allocates the stream buffer on the first side only and shows
   as a heap-count difference; print after both sides.
6. **Destructors:** no narrowing was needed (no derived destructor body here calls anything that throws). One
   difference stays, reported in cSharedChannel.cpp: when the target holder's Release throws, the image's frame
   destroys the two names and ours does not; the game's Releases do not throw.

Mutants (own, all killed): base 8, CubicKeys 8, UniformFrames 8 (list slots 6/7 and 2/3 swapped, the adapters' face
distances, the deleting destructor's flag bit, the Destruct adapter without the destructor, Create returning the object
instead of the face, the constructor reserving a frame). cSharedChannelFunctionHair and the four ConstProxy classes are
still hand-built.

## FunctionHair and the ConstProxies (lane 261122r)

`cSharedChannelFunctionHair : cSharedChannel, virtual cISharedChannelFunctionHair` (0x108 bytes), where
`cISharedChannelFunctionHair : virtual cISharedChannelFunction` and `cISharedChannelFunction : virtual cISharedChannel`.
Three virtual bases, each behind its own vtordisp: the cISharedChannel face +0xec (vtordisp +0xe8), the function face
+0xf4 (+0xf0) with its own vbptr +0xf8, the hair face +0x100 (+0xfc) with its vbptr +0x104; the primary vbtable
{-4, 0xe8, 0xf0, 0xfc}. MSVC 14.40 lays it as the image does with the interfaces declared in that chain (each interface
virtual on the one below, as the RTTI's base class array lists them); the settings' offsets are static_asserted, the
faces' places are checked by the Construct test against the image's constructor. On top of the shared-channel recipe:
1. **Table names with nothing to tell them apart:** the hair face's vtable and the primary vbtable come out unqualified
   (`??_7cSharedChannelFunctionHair@nGZSceneDBAnim@@6B@`, `??_8...7B@`); the primary vtable is named after
   cSharedChannel, the other face tables and the function and hair vbtables after their interface. Check with dumpbin
   before writing the VTFACES list (tests/anim_channels_function_hair_tables.h): a wrong name is a link error only.
2. **Stream slots by name:** the interface names hide the slot numbers the hand-built code spelt out. The word +0x84 is
   the reader's and writer's slot 9 (GetSint32 / SetSint32, not the Uint32 pair at 10), the flag bytes the writer's
   slot 4 (SetUint8, not SetByte at 6) and the reader's GetBool, whose whole eax Read passes on (so that call stays a
   VirtualCall). The per-slot Read and Write tests caught both through their stream fakes' slot logs.
3. **A slots test across four faces** (AnimChannels_FunctionHair_Slots): the 3 primary slots (slot 0 the scalar deleting
   destructor with flags 0, the object rebuilt by the image's constructor after its record), the 29 cISharedChannel
   slots, the function face's one and the hair face's 20, each through the object's own table at that face. The hair
   setters and getters the image shares or keeps under 5 bytes have no hook and no other test: this is their check.
4. **Destructors:** no narrowing (the class's own destructor body is empty; cSharedChannel's difference stays as that
   section reports).

Mutants (FunctionHair): own 14, 13 killed; the survivor gives slot 14 (ForEachBetween) another answer, which the image's
face thunk 0x9e7146 drops (it jumps to the nop 0x300a0, eax undefined), so it is equivalent. mutgen 40, 35 killed; the
5 survivors reorder the constructor's independent field stores (lines 48-52), which nothing can observe. shape.py:
slot 19 to 2 (the two left are the persist reader's), vtstore 17 to 1 (the cRZString it builds for GetTypeName).

The key-channel elements (`cSharedChannelCubicKeysConstProxy` v3, `...2` v4, `...3` v5; `...4` v6 is still hand-built,
see the end of this section) are single
inheritance from `cISharedChannelCubicKeys` (every base at +0, 57 interface slots plus the class's 57 and 58), each
class its own (the RTTI lists no common base), so each carries its own 59 overrides, the trivial ones repeated. On top of
the recipe above:
1. **Image memory, no destructor:** ReadImage constructs each element in place in the image's bytes (PlaceVTable =
   `return new (this) Class;`) and nothing ever destroys one; the class declares no destructor, so there is no slot for
   one, as in the image. The fields mirror `image::ElementV3` (static_asserts on each offset and the size).
2. **The constructor must be out of line:** the hook row names it through `/alternatename` (`AN_..._Constructor`); an
   inline `{}` constructor is never emitted, so the alias is unresolved at link time.
3. **The proxy family's bodies** (slots 0, 17, 20, 24-27, 55, 57, hooked at their own RVAs in
   cSharedChannelCubicKeysProxyFamily) take the element as an `image::ElementV3`; the overrides call them on `this`
   through one `reinterpret_cast` (they reach every slot through the element's own vtable, so ours runs ours).
4. **Mixed-type slot:** slot 6 (the referent) is declared a word because other classes answer a number there; the
   element answers its owner's cISGResource face as one, with a comment (shape.py counts the one ptrword).
5. **Folded with another class of the family:** Proxy2's slots 18, 46, 47, 50 and 52 are single bodies shared with
   Proxy3 (cSharedChannelCubicKeysProxyShared.cpp). They are Proxy2's overrides; Proxy2's adapters are the hook rows'
   entries. Proxy3's overrides of those slots forward to Proxy2's adapters through one `reinterpret_cast` (the same
   layout; every slot those bodies use is called virtually, so a Proxy3 runs Proxy3's).
6. **Slots test:** AnimKeys_V3_Slots / V4_Slots / V5_Slots run every slot not otherwise tested through both tables on one
   element (switching the vtable word), with fakes for the slot 15 object, its handler, the owner's record list and a
   sink, comparing answers, call logs and the element's bytes; Hermite (55) and Duration (26) as floats. The trials
   randomise the header bytes the plain getters read (+0x12 flag, +0x14/+0x18 CRCs, +0x20 target word): with them
   constant, swapped-field mutants survived. One narrowing (v4, v5): between two keys of an undecoded component (size
   index 3, scale index 5-7) slot 45 returns the index bits and stores none of its outputs, so Hermite's value and slope
   are its uninitialised locals, stack garbage on both sides (the original's changed from call to call in the same
   trial). There the test compares Hermite's return and index only, and counts the decoded interpolations it does
   compare (at least 200).
7. **Test the hook rows' entries too:** once the per-slot tests run through our class's own vtable, the adapters the
   hook rows name are no longer on any test's path. GetTypeName's adapter (the one with a body of its own) runs in the
   GetTypeName test's odd trials; mutgen found the gap (four survivors in the adapter's field copies).

Mutants and shape (v3): own 17, 16 killed; the survivor (SetName answering 1) is equivalent, slot 9 being a nop that
leaves eax undefined. mutgen 14, 12 killed; the two survivors drop the null-owner return before a `static_cast` that
keeps null as null, and swap the key-block read with the FindKey call (no side effect between them). shape.py: slot 3 to
2, vtstore 2 to 1 (the cRZString), ptrword 0 to 1 (point 4). (v4, Proxy2 and the shared bodies): own 20, all killed;
mutgen 13, 12 killed, the same null-owner survivor. shape.py: slot 14 to 8 (the shared Apply's calls to `other`, the
target and its handler, classes not identified), vtstore 2 to 1. (v5, Proxy3): own 26, all killed; mutgen 9, 8 killed,
the same null-owner survivor. shape.py: slot 2 to 0, vtstore 2 to 1, ptrword 0 to 1 (point 4); placeholder names 1 to
15, the shared interface's numbered slots (Slot11, Slot17, Slot27, Slot58...) that every override now names.

Not converted: `cSharedChannelCubicKeysConstProxy4` (v6/v7, the versions that ship), left for a lane of its own for lack
of time in this one. What it needs beyond the recipe, from the scouting: a 0x18-byte `image::ElementV6` (keep the field
names `owner`, `unknown8`, `name`, `flags`, `components`: cAnimResourceConstBuildTargets.cpp reads them after
PlaceVTable, and cAnimResourceConstLoad.cpp calls PlaceVTable), 58 slots (0-57; its own slot 57 is a two-argument nop,
0x1b9a50, where Proxy3 has Record), and slots whose bodies differ from the 0x3c-byte proxies': 15 (0xa2db60: the
channel-type singleton for flags bits 22-24, from the table 0xa32560 fills lazily with cChannelTypeF1/F3/F4/Q/XYZ/F2's
instances through their virtual base), 16 (0xa2db20: a word from the const table at 0x1069a90 by the key type, flags bits
17-21), 19 (+0xc, the name), 20 (AppendSideSwappedName of the name), 21 (+8), 27 (flags bit 15), 28 (+0x12 bit 0). About
20 hook rows need `__fastcall` adapters, and the four v6 test files build fake vtables from the image's (slot 15 swapped),
which must become copies of ours.

## A non-virtual face on cSGResource (lane 261122m): cAnimResourceConst

`cAnimResourceConst : nGZSceneGraph::cSGResource, cIAnimResourceConst` with `cIAnimResourceConst : cIAnimResource` and
`cIAnimResource : virtual cISGResource`: the face is a **non-virtual** base (unlike the scenes' `virtual cIAnimScene`),
so it sits at +0x2c with its own vbptr at +0x30, the fields +0x34..+0x53, one vtordisp at +0x54, the virtual base at
+0x58, 0x5c bytes; MSVC 14.40 lays it as the image does (static_asserts on every offset). On top of the recipes above:
1. **Slot order is the interface's declaration order:** cIAnimResource declares slots 0-61 and cIAnimResourceConst adds
   62-65; the overrides in the class can be in any order. Getters and setters that the image folds with other classes
   (56 SizeKB, 60 Held, 61 PreviousLink, 58 FlagBit0) become own bodies, reached through our face table only.
2. **The const/non-const pairs are separate slots** (16/17 EventChannel, 20/21 GetTarget, 22/23, 24/25): two
   overrides with distinct names (`...Const`), not a `const` overload (MSVC lays overloaded virtuals out by its own
   grouping rule, not the declaration order). The grouping is by each name's first declaration in the class, and any
   member counts, not only functions: in cIChoreoRequest (lane 261124s) a member `enum State` declared ahead of the
   virtual `State()` moved that slot to the front of the table (every later slot one on; the Slots test crashed). Give such
   enums no name, or a name no virtual has.
3. **One adapter struct for all rows** (`cAnimResourceConstAdapters`, static `__fastcall (self, edx, ...)`): the old
   per-face helper classes (the forwarding file) are gone; tests call adapters with the subobject they took before
   (`RA::X(sub, nullptr, ...)`), so the hook rows and the tests did not change meaning.
4. **Table words in dumps:** the fixture's `ResVtWord` maps our three tables and two vbtables to the image's; any dump
   of a word that may be a table (the shifted virtual-base word in the Construct test) needs it inside the `Rec`.
5. **Slots test:** AnimResourceConst_Slots (tests/anim_res_const_slots.cpp, 2400 seeds, 48 cases) constructs with each
   side's constructor, reads an image through the virtual base's own slot 3 and calls one slot through the primary,
   virtual-base or face table. Inputs it needs that are easy to miss: the life director (every chain slot 0 or a
   counted object, else Unload releases image bytes as objects), the flags and +0x3c words drawn (cleared words hide a
   getter reading the wrong bit or a swapped slot), and for ImageSize the header's version byte left 0 (a drawn byte
   past the layout makes it size a layout the image doesn't have; the stats tests lay images by version).
6. **Byte matches through face adapters:** the face-to-object cast (`static_cast<Self *>(static_cast<cIAnimResourceConst
   *>(face))`) put a null test (`test ecx, ecx; cmove`) in all 20 face-slot adapters recorded `"verify": "match"`;
   `__assume(face != nullptr)` in the adapter macro restored all of them (25/25 match, 231 B, as before).
7. **Through-callers entries move to the constructor:** a function reached only from a body the image's tables reach
   (WriteNamedBytes, called only by the secondary Write) now rests on the constructor and destructor hooks, the only
   storers of the image's tables: its trap became `Hooks.FUN_a0a10b10=1&Hooks.FUN_a0a10bf0=1` (status --check says so;
   then `callers.py --write-traps`).
8. **Image bodies the table held:** the hand-built face table held 0x9dc390 (SetHeld, folded with cChannelType) as the
   image's address; the override now calls it through `OriginalFunction` beside the constructor, whose entry lists it.

Numbers: 18 files, 3598 lines before (with the hook table) to 17 files, 3679 lines (the new slots test is apart);
shape.py: vtstore 11 to 0, offset 16 to 12, ptrword 2 to 1, slot 96 to 94 (nameable 37 to 36), placeholder 2/3 to 5/7
(`Word3C` now names its override and accessor), original 2 to 3 (SetHeld). Mutants of the slots test: 3 of 3 killed (a
flag getter's bit, slots 58/59 swapped, Unload keeping the block).

## A virtual face with 62 slots (lane 261122q): cAnimResource

`cAnimResource : nGZSceneGraph::cSGResource, virtual cIAnimResource` (the face from sg/cAnimResourceConst.h, itself
`virtual cISGResource`): unlike cAnimResourceConst the face is a **virtual** base, so the vbptr is the class's own at
+0x1c (vbtable {-0x1c, 0xa8, 0xb0}), the fields run to +0xbd, then the compiler's vtordisp +0xc0, cISGResource +0xc4,
vtordisp +0xc8, the face +0xcc with its own vbptr +0xd0; 0xd4 bytes, as the image lays it (static_asserts on every
offset). On top of the recipes above:
1. **Forwarded face slots go to the image's vtordisp thunks, not its bodies.** 50 of the 62 face slots are bodies the
   image shares with other classes (cAnimResourceConst's among them); the override forwards through `OriginalFunction`
   with `this` = the face at its static place, to the thunk the image's own face table holds (48 distinct RVAs, listed
   in the constructor's `original_calls`): the thunk applies the vtordisp, so the body sees the object as the image's
   table would hand it over. A forward to the wrong thunk shows in the own-tables slots test (a mutant swapping slots
   53/54's thunks was killed there).
2. **Map recorded words after `Rec`, in the events too.** The fixture's probes log `Rec(raw word)` when an object's
   table word is read (the destructor's and deleting destructor's events); mapping our tables to the image's has to
   happen on the recorded value (`EdRecWord`/`EdEvents` in tests/anim_res_edit_fx.h), as in item 4 above and the
   scenes' item 5. The Construct test's tail (the words past the object's size) needed `RecVt` too.
3. **Own-tables tests for the virtual base's stream slots:** AnimResource_ReadThenWriteOwnTables builds each side
   with its own constructor and calls Read and Write as the virtual base's slots 3 and 5 of the object's own table;
   their eax is not compared (the interface declares them void; the adapters behind the hook rows keep returning
   what the image does, and the adapter tests compare it).
4. **Slots test (AnimResource_Slots, tests/anim_res_edit_own_slots.cpp, 2400 seeds, 75 slots):** the inputs the
   image's forwarded bodies need from the fakes: each target's slot 28 (its kind, FindTargetByKind), a start index
   within the vector for slots 20-25 (at() throws past the end), and slot 55 only with no targets (it asks each
   target's slot 34, past the fakes' 32; the walk has its own test, AnimResourceConst_AnyTargetChainMatches). An
   unset fake slot dies on the original side with a fast fail or a call to 0: decompile the body and set the slot.
5. **No destructor narrowing was needed:** the members the compiler now destroys (the two strings, the vector, the
   holders) run in the image's order, and the destructor tests passed unchanged once item 2 mapped their events.

Numbers: 6 files (with the hook table), 775 lines before to 1074 (the 50 forwarding overrides); shape.py: slot 19 to 3,
placeholder 21/27 to 16/23, vtstore 8 to 0, offset and ptrword 0, original 0 to 50 (the forwards). Mutants: 5 of 5
hand-made killed (FromFace off by 4, slot 54 forwarding to 53's thunk, SetKind's value, the Write member emptied,
record 19 answering 18's); mutgen (34 sampled) 32 killed, 2 equivalent swaps of member initialisations. Two forwards
first survived it (SetResourceName and SetHeld, left out of the slots test): every forwarded slot belongs in the
own-tables test, since nothing else reaches the forward.

## The v6 ConstProxy, the path data and the path strategies (lane 261123a)

Three conversions on the recipes above: cSharedChannelCubicKeysConstProxy4 (the shipping v6/v7 element), the cPathData
family (cPathData, cPathDataLinear, cPathDataCubic) and the path strategies (cPathStrategy, cPathStrategyLinear,
cPathStrategyInPlace, cPathStrategyCubic). New on top of the recipes:
1. **A kind interface with no slots of its own is still a class.** cIPathDataLinear, cIPathStrategyLinear, InPlace
   and Cubic are a bare vbptr on the virtual base interface in the image: `class cIX : public virtual cIBase {};` gives
   that vbptr (the vbtable's word 3), and the base order is the RTTI's, which differs by kind: Linear and InPlace
   list the virtual kind interface first (`public virtual cIPathStrategyLinear, public cPathStrategy`), Cubic last
   (`public cPathStrategy, public virtual cIPathStrategyCubic`). Get the order from the RTTI's base array, not by
   analogy with a sibling: the compiler lays the vbtable's words in declaration order, and the static_asserts on the
   virtual bases' offsets (kUnknownOffset, kFaceOffset) catch a wrong order only when the sizes differ.
2. **One adapter struct per class, `this` from the image's static place.** The image's bodies take `this` as the
   face (or the cIGZUnknown) at its static place in the class that defines the body; the base's face bodies are
   reached from Cubic's face through thunks that subtract 0xc more, so the base adapter's `FromPlace(face,
   cPathStrategy::kFaceOffset)` is right for every kind. The adapters call the member qualified
   (`self->cPathStrategy::Position(...)`), so a hook row never dispatches through our tables.
3. **Probes record our tables as the image's: one hook in the shared events fixture.** The strategies' destructor
   tests record the object's table word through tests/anim_events_fixture.h's probe; lane 261123a added
   `gProbeMap` there (null by default, every other user unchanged), which the cubic lifetime tests set to
   `StrategyVtWord` (tests/anim_paths_fixture.h, the PTFX_STRATEGY_TABLES list) and reset after.
4. **A slots test may meet an output the original does not determine.** In the strategies' slots test
   (tests/anim_paths_strategy_slots.cpp), Linear and InPlace with fewer than two waypoints, or a zero step, return
   false from their slots 6-8 without writing the out vector, and the base's Direction, Heading and Curvature then
   use their own uninitialised local. Rerunning the original's table alone with the stack filled by four patterns
   gave Heading -0, -0.785398 or 2.356194 and Curvature 0 or -0, so the inputs were narrowed (the brief's narrowing
   (b)): those two kinds draw two waypoints or more and steps never zero; the short paths and zero steps stay covered by
   the strategy tests with scripted slots 5-8. Cubic draws every count.
5. **The ConstProxy's leftover eax is reported, not narrowed.** Slot 20 (0xa32520) leaves in eax whatever the
   builder's last slot answered (its callee, AppendSideSwappedName, returns nothing); ours returns 0. Its only caller
   in the image (slot 22) ignores it, and tests/anim_keys_v6_slots.cpp compares the slot as void ('v') and says so.
   GetOwnerInfo keeps a pointer-as-word (the interface declares a word for a slot other classes answer with a
   number).

Numbers (shape.py before to after; lines including the hook rows and the tests' changes excluded):
- ConstProxy4: vtstore 2 to 1 (cRZString's own store in GetTypeInfo), slot 6 to 5, ptrword 0 to 1 (above), original
  0 to 1; 808 lines to 1117. Mutants: 10 own and 16 mutgen; all own killed (once the slots test landed); mutgen 8
  killed, 3 not building, 5 survivors all equivalent: four swaps of `override` declarations (the slot order is the
  base's) and dropping the null check before `static_cast` to the virtual base (the cast yields null for null).
- cPathData family: slot 2 to 0, placeholder 4 to 0, ptrword 3 to 1, vtstore 30 to 0; 477 lines to 461. Mutants 44:
  26 killed, 10 not building, 8 equivalent (declaration swaps, a base swap that keeps the layout).
- Path strategies (9 files): slot 104 to 80 (the rest are calls on the cIPath, cIWayPoint and cIPathData faces the
  strategies are handed, still slot calls by design), offset 1 to 0, vtstore 26 to 0, placeholder and ptrword 0;
  1489 lines to 1572 (the adapter structs). Mutants 38: 14 own, 12 killed; mutgen 24, 15 killed, 5 not building; 6
  equivalent survivors: four swaps of `override` declarations, Cubic's bases in the other order (the same layout:
  cPathStrategy stays primary and the virtual bases come out cIGZUnknown, cIPathStrategy, cIPathStrategyCubic
  either way; only our RTTI's base array differs), and Linear's face adapter off by 8 (Linear's Prepare and slots
  5-6 never read `this`).

Then family 7's cBlendInterval (src/sg/cBlendInterval.h/.cpp), on the same recipes:
6. **The interface gets named slots, the self call stays virtual.** cIBlendInterval (13 slots on the virtual
   cIGZUnknown) declares each slot with its type; Solve (slot 12) returns `double` because one path leaves st0
   unrounded and the callers' float return reads the same register. Solve calls `Integral(from, duration)` as a plain
   virtual call: our compiler goes through the vbtable to the face and its slot 11, as the image does, so a subclass
   or a hook on slot 11 is still met (the math test's decoy table checks it; a qualified call was a killed mutant).
7. **The flag 4 lives only in the adapter.** The image's deleting destructor (0xa1fb30) skips the free when flag 4 is
   set (its global sized delete is a bare ret); our compiler's deleting destructor would free through ours. No caller
   passes 4, so the hook row's adapter (`cBlendIntervalAdapters::DeletingDestructor`) keeps the image's answer and
   tests/anim_blend_interval.cpp tests it there; the slots test (tests/anim_blend_interval_slots.cpp) calls primary
   slot 0 with flags 1 and 0 only and says why.
8. **Pooled objects need the dump to map our tables too.** Create's interval comes from a free list in the fixture's
   area, so the area's dump records table words: `blfx::DumpAreaTables` (tests/anim_blend_fixture.h) passes each word
   through `VtWord` (the BLFX_TABLES list: primary, cIGZUnknown and face vtables and both vbtables).
9. **cBlendFunction2 is not converted.** 31 face slots and about 2,300 lines (with its tests) did not fit the lane's
   budget after the first three families; it stays hand-built, untouched.

Numbers: cBlendInterval vtstore 12 to 0, slot 1 to 0; 386 lines to 402 (the adapter struct); tests 865 lines to 891
plus the 164-line slots test. Mutants 39: 15 own, 14 killed, 1 not building (the destructor's `virtual` dropped: no
primary vfptr, the layout static_asserts fail); mutgen 24, 11 killed, 7 not building, 6 equivalent survivors (three
swaps of `override` declarations, two of the adapter struct's static declarations, and two independent statements
in Solve swapped).
