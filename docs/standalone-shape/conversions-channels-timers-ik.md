# Conversions to real inheritance: channel outlets and functions, blend, loco set, timers, events, IK, behaviours, lights

Part of the standalone shape (`docs/standalone-shape.md`: the rules, the recipe and the checklist; read that first).

Worked conversions on the recipe in `docs/standalone-shape.md` (lanes 261122s-261124r), one section per class or
family, named by its situation. Read the section that matches yours, never the page whole. New conversion cases go
at the end of this page (a new page in this folder once it passes about 40 KB).

## Channel outlets and strategies (lane 261122s): cChannelUberOutlet family, cChannelStrategy, XYZ, Q

`cChannelUberOutlet : virtual cIChannelUberOutlet, cExtension` with three subclasses (`cChannelUberOutletAttribute`,
`Q`, `XYZ`, each `virtual cIChannelUberOutlet<Kind>, cChannelUberOutlet`), then `cChannelStrategy : virtual
cIChannelStrategy`, `cChannelStrategyXYZ : virtual cIChannelStrategyXYZ, cChannelStrategy` and `cChannelStrategyQ :
virtual cIChannelStrategyQ` (not a cChannelStrategy: its constructor writes everything itself). On top of the recipes
above:
1. **Convert a base with subclasses through an interim view, then delete it.** While the subclasses were still
   hand-built, the base's part they constructed in place stayed reachable through an interim `cChannelUberOutletLayout`
   (its fields, Construct/Destruct and face helpers); each subclass's conversion stopped using it, and the last commit
   removed it. The tests read the object's world through the fixture's `outfx::OutletView` (fields at the image's
   offsets, tests/anim_channels_outlet_fixture.h) and build each class through `LifetimeView<Fields, Class, Adapters,
   ctor>`, which wraps the alias constructor and the destructor adapters, so one fixture serves all four outlets.
2. **The throwing-constructor case keeps its strength.** The pool tests make the extension base part's constructor
   (0xa3b7d0) throw on both sides 40 times; with C++ constructors the compiler's own EH frame frees the block, and the
   fixture checks it as before. No destructor narrowing was needed for any of the seven classes.
3. **vbtable names for the test maps:** a class's own vbtable is `??_8X@ns@@7B01@@`; a part's is `??_8X@ns@@7B<Base>@1@@`
   (e.g. `7BcIChannelStrategy@1@@`). Check with dumpbin on the test object before writing VTFACES_TABLES.
4. **Folded AddRef and Release need own-table tests against the image's table slot.** The strategies' AddRef and
   Release are bodies the image folds with other classes' (no hook row); the QueryInterface tests' fakes never reached
   them, so two AddRef mutants first survived. The slots test now calls `ctx.Original<void *const *>(tableRva)[slot]`
   and our `OwnSlot(tableRva, slot)` on the same buffer (vtordisp word set to 0, count seeded), comparing eax and the
   words. Every slot of an own table belongs in the slots test, folded or not.
5. **Type a slot's argument as what it is, not as a word.** The strategy interface's slot 7 (Evaluate) takes the keys
   proxy; typing it `void *` (in the interface, the override and the adapter) avoided a ptrword in both strategies.
6. **QueryInterface's iid for cIGZUnknown is 1** (no `kIid` member on cIGZUnknown): `if (riid == 1) *ppv =
   static_cast<cIGZUnknown *>(this);`.

Numbers (shape.py before / after; lines with the headers, without the hook table): the four outlets' 8 files 1532 to
1779 lines, slot 18 to 7, offset 19 to 0, placeholder 2/3 to 0/0, vtstore 13 to 0, 4 headers with no virtual to 0;
the strategies' 4 files 998 to 1108 lines, slot 24 to 20, vtstore 24 to 0, 2 headers with no virtual to 0; ptrword 0
throughout. Mutants (own, hand-made): outlet base 7, Attribute 8, Q 9, XYZ 8, strategy 9 (+2 reruns after the AddRef
tests), Q strategy 9: all killed. cChannelFunction and cChannelFunctionHair remained hand-built here: Hair builds the
base in place (`Construct(0)` on its own first bytes), so the two had to convert in one step (lane 261123c, below).

## The channel functions in one step (lane 261123c): cChannelFunction, cChannelFunctionHair

`cChannelFunction : public virtual cIChannelFunction` (cIChannelFunction: 10 pure slots on the virtual cIGZUnknown) and
`cChannelFunctionHair : public cChannelFunction, public virtual cIChannelFunctionHair`, converted together with their
tests (src/sg/cChannelFunction.h/.cpp, cChannelFunctionHair.h/.cpp, cChannelFunctionHairUpdate.cpp). On top of the
recipes above:
1. **A subclass that built its base in place converts with the base.** The hand-built Hair called the base's
   `Construct(0)` on its own first bytes and patched the faces after it; with real inheritance the compiler builds the
   base part, so neither could change alone. Both now have `= default` constructors (members default-initialised in the
   class) behind the /alternatename aliases, and the hook rows' adapters take the face at its static place
   (`FromFace(face)` subtracts kFunctionFaceOffset, the QueryInterface adapter kUnknownFaceOffset).
2. **New primary slots become virtual members; the tests' qualified stand-ins must say so.** Hair's primary slots 1-4
   (ZeroBelow, Clamp, SpringAxis, Integrate) are `virtual`, and Integrate calls the first three as plain virtual calls
   (through the primary vfptr, as the image does: the spring test's decoy table checks it, and qualifying any of them
   is a killed mutant). The test's stand-ins that called ZeroBelow / Clamp on the buffer had to become qualified calls
   (`->cChannelFunctionHair::ZeroBelow(...)`), or they would have dispatched through the decoy table.
3. **One tables header for a family's tests.** tests/anim_channels_function_tables.h holds the family's VTFACES list
   (both classes' three vftables and their vbtables), `MapWord` / `MappedWords` (a dumped or logged word that is one of
   ours recorded as the image's: the object dumps and the owner fake's log of the face's table word), `OwnSlot` and
   the `gOwnTables` switch with `Ours(adapter, tableRva, slot)`, so each test file's Slots test reruns its tests through
   our tables. Every own slot is called through both tables: the adapters (hook rows) and our compiler's tables.
4. **The folded slots get generic tests.** The image fills the unknown face's AddRef / Release and the function
   face's slots 3-9 (Advance, Owner, Owner2, SetLink, Time, Argument, Link) with bodies folded across classes, with no
   hook rows; `chfnfx::TestFoldedSlot` and `TestFoldedRefCount` call the image's table slot and ours on the same seeded
   object (the vtordisp word before the face 0 on both sides, Release's delete through a logging slot 0).
5. **The destructor narrowing (notes/decisions.md), and only it.** Hair's destructor tests drew a throw from the owner's
   slot 62 during Detach; the original's destructor does not destroy its base part on that throw, ours (a derived C++
   destructor) does: with the throws made, the destructor and deleting-destructor tests differ at the object's primary
   table word (image Hair 0xe64400 against our base's table 0xe6237c), checked by making the throws again before
   narrowing. tests/anim_channels_hair_channel.cpp's TestDestruct still draws the throw (`drawnThrowAt`, so every later
   draw is unchanged) but does not make it, and its throw path's count is filled with a comment: HairChannel_Detach
   makes the same throws through Detach itself. The base's destructor needs no narrowing (its only base parts are
   interfaces with nothing to destroy). Not exercised either way: a throw from the base's part during Hair's
   destruction (ours propagates it, the original's frame would terminate).
6. **Create returns the interface.** `cIGZUnknown *Create()` is `::new (PoolAlloc(kSize)) cChannelFunctionHair`
   (the class's operator delete returns the block to the pool); the null checks the image makes stay.
7. **No null-object branches.** The image's QueryInterface and Init answer null for an object at 0; a C++ `this` is
   never null, so the branches (equivalent survivors before) are gone.

Numbers: tools/shape.py over the five files, before against after: slot-number calls 53 to 33 (the rest are calls on
other objects: the owner, the settings, the held objects), raw offsets 21 to 0, hand-stored table words 17 to 0, original
calls 2 to 1 (0xa26750, cChannelUber's link setter, not ours yet), headers without a virtual 2 to 0; 992 lines to 1025.
Own mutants 23, all killed; mutgen (`--diff main`, 30) 28 killed, 2 equivalent (Update's `k <= 3` bounds, the same two
the class had before). slotaudit: Hair 5 own slots, all accounted; cChannelFunction 0 own, 0 unaccounted.

## A blend function on two interfaces (lane 261123c): cBlendFunction2

`cBlendFunction2 : public virtual cIBlendFunction2` (cIBlendFunction2: 31 pure slots on the virtual cIGZUnknown; the
cIGZUnknown at +0x24, the face at +0x2c, 0x34 bytes), converted with its tests (src/sg/cBlendFunction2.h/.cpp,
cBlendFunction2Build.cpp, cBlendFunction2Query.cpp, cBlendFunction2Detail.h; hook rows in src/hook/tables/AnimBlend.cpp).
On top of the recipes above:
1. **A member that returns a piece's float can become a tail call.** Written as `return piece->End();`, our
   LastEnd, FirstStart and Evaluate compiled to `jmp [slot]`, passing the piece's st0 on unrounded; the image stores it to
   a float first (an fstp, by the x87's rounding), and the tests saw the low and high words of st0 differ.
   cBlendFunction2Detail.h's `EndKept` / `StartKept` / `EvaluateKept` (the slot's st0 as a double) and `Stored` (the
   fstp, under `uber::X87Rounding`) make the rounding explicit; a mutant restoring each tail call is killed (one replacing
   `Stored` by a plain `float()` survives: at the game's default rounding the two round alike). Check any
   float member returning another object's float this way (dumpbin /disasm on the object shows the `jmp`).
2. **The slots test through our tables** (tests/anim_blend_function_slots.cpp, `BlendFunction_Slots`): each side builds
   the object with its own constructor (the image's 0xa1e270, ours through `AN_cBlendFunction2_Constructor`), then runs
   seeded sequences of AddRef, QueryInterface, Release and the 31 face slots through `vtfaces::SlotOf` on the object's
   own table words, with index guards (no erase or read past the vector) and a scripted stream for Read and a logging
   one for Write; it ends by Release to deletion or slot 0 with flag 1 or 0. The object dumps map our tables' words to
   the image's (`BLFX_FUNCTION_TABLES` in tests/anim_blend_fixture.h, VtWord).
3. **Void slots record no eax.** Slots 3-8 (the setters, PushBack, Insert, Erase, Clear) return nothing, and eax after
   them is whatever the body left (ours varied between runs); the slots test records 0 for them. Not a narrowing: the
   original determines no output there.
4. **No null-object branch.** The image's QueryInterface answers null for an object at 0; a C++ `this` is never null.
5. **The destructor is `noexcept(false)`** and calls `cBlendFunction2::Clear()` qualified (the image calls its own
   Clear directly, not through slot 7); the deleting destructor's adapter frees with the sized delete (0x34).

Numbers: tools/shape.py over the five files, before against after: slot-number calls 11 to 6 (the piece's slots whose
st0 is kept: Start, End, Duration, Evaluate, Integral, Solve), hand-stored table words 12 to 0, headers without a
virtual 2 to 1 (cBlendFunction2Detail.h, helpers only); 942 lines to 1002. slotaudit: 0 own slots (three new faces,
pure interface slots), 0 unaccounted, before and after. Own mutants 19: 16 killed, 3 equivalent (`Stored` as a plain
`float()`, above); mutgen (`--diff main`, 30) all killed.

## A locomotion set (lane 261123c): cLocoSet

`cLocoSet : public virtual cILocoSet` (cILocoSet, iid 0xcb05b683: 18 pure slots on the virtual cIGZUnknown; 0x3c bytes,
the cIGZUnknown at +0x2c, the face at +0x34), converted with its tests (src/sg/cLocoSet.h/.cpp; hook rows in
src/hook/tables/AnimPaths.cpp; tests/anim_loco_set*.cpp and tests/anim_loco_fixture.h). On top of the recipes above:
1. **A table word can be torn by a member store.** The original stores mChanged and mMoving (+0x24, +0x25) as one
   16-bit store after the table words, and the object dump of a constructed set reads words that are partly table,
   partly member where a seed's layout put them together (Construct seed 54). The fixture's whole-word mapping (our
   table's address to the image's) could not map such a word, so `VtWordTorn` maps a word whose high half is one of
   our tables' to the image table's high half, keeping the low half as stored. It corrects the mapping only: both
   sides still have to store the same bytes.
2. **The slots test bounds FindPose's inputs** (tests/anim_loco_set_slots.cpp, `LocoSet_Slots`): the original's
   FindPose (and ours) brings a heading into range one whole turn at a time, so a heading drawn from the whole float
   range ran for minutes. The test draws headings within +/-10 (quarter turns one draw in three) and phases in 0..20,
   the ranges of the per-slot FindPose test (tests/anim_loco_set_add.cpp). This is a choice of inputs, not of what is
   compared. Each side builds the set with its own
   constructor (0xa0cd00, ours through `AN_cLocoSet_Constructor`), fills it with fake cycles, then runs seeded
   sequences of AddRef, QueryInterface, Release and the 18 face slots through `vtfaces::SlotOf`, with index guards
   (Erase, At and ValueAt only inside a non-empty vector; Add stops at 40 entries), recording the result, st0, the out
   words and the set after each call; it ends by Release to deletion or slot 0 with flag 1 or 0.
3. **Void slots record no eax.** Slots 0-3 (SetWord, Add, Erase, Clear) return nothing; the slots test records 0 for
   them. Not a narrowing: the original determines no output there.
4. **No null-object branch** in QueryInterface, as for cBlendFunction2.
5. **The destructor is `noexcept(false)`** and calls `cLocoSet::Clear()` qualified (the image calls its own Clear
   directly); the deleting destructor's adapter frees with the sized delete (0x3c).

Numbers: tools/shape.py over the set's files, before against after: slot-number calls 6 to 4 (three cycle slots whose
st0 is kept, cLocoCycle not converted yet, and the set's own slot 15 for its st0), hand-stored table words 9 to 0, headers without a virtual 1 to 0; 657 lines to 706. slotaudit: 0 own slots
(three new faces), 0 unaccounted, before and after. Own mutants 13: 12 killed (Erase and Clear swapped in
cILocoSet by LocoSet_Slots alone), 1 equivalent (LongestStill calling Longest100 unqualified: still slot 15, and its
st0 holds a float either way); mutgen (`--diff main`, 30): 20 killed, 5 equivalent (override or adapter declarations
reordered in cLocoSet, which leaves the slots where cILocoSet puts them), 5 that do not build.

## An animation timer with an 8-aligned member (lane 261123c): cAnimTimer

`cAnimTimer : public virtual cIAnimTimer` (new header src/sg/cIAnimTimer.h: iid 0x3afef2ed, 19 pure slots on the
virtual cIGZUnknown; the image's object 0x6c bytes, the cIGZUnknown at +0x5c, the face at +0x64), converted with its
tests (src/sg/cAnimTimer.h/.cpp; hook rows in src/hook/tables/AnimEvents.cpp; tests/anim_timer_*.cpp and
tests/anim_timer_fixture.h). nTSSG::cCustomAnimTimer2 shares the fixture and the `anim_timer::` helpers (its
subsection follows). On top of the recipes above:
1. **A member aligns the class to 8: give it its alignment naturally, not with alignas.** The image's stopwatch member
   sits at +0x18 (8-aligned), but our cRZStopwatch is `#pragma pack(4)`, so declaring it plainly put every member 8
   bytes low (sizeof 0x60, alignment 4). `alignas(8) cRZStopwatch mStopwatch;` fixes the offsets, but MSVC 14.40 then
   rounds sizeof up to 0x70 (the image's object is 0x6c: its operator new and sized delete) and, in a class with more
   vtordisps (cCustomAnimTimer2), puts each at an 8-aligned offset. A union with a `uint64_t` gives the member the
   same alignment the natural way, and the compiler lays the class out as the image's: sizeof 0x6c, no operator new
   or delete of its own (a first version had them; removed). The static_assert checks `alignof == 8 && sizeof ==
   kSize`. `/d1reportSingleClassLayoutcAnimTimer` on the file's compile command (`ninja -t commands`) shows the
   layout the compiler chose.
2. **Five face slots are folded bodies in the image** (SetRate 0xa10460, GetRate 0xa106b0, GetTicks 0x262980,
   GetCallback 0x9e6290, CallbackCount 0x9e6430: `shared_vf_*`, not hooked): ours are overrides of their own,
   reached only through our tables, so only AnimTimer_Slots tests them (and kills their mutants).
3. **The fixture maps our tables in RangeRec.** The per-function tests lay the object out with the fixture's fake
   tables, so only the constructor and destructor tests see our compiler's tables; `ATFX_TIMER_TABLES` and
   `atfx::VtWord` (tests/vtable_faces.h's VTFACES_TABLES / VTFACES_MAP) record each as the image's table of the same
   face, first thing in RangeRec.
4. **The slots test** (tests/anim_timer_slots.cpp, `AnimTimer_Slots`): each side builds the timer with its own
   constructor (0xa24cf0, ours through `AN_cAnimTimer_Constructor`) in a block of the fixture's allocator, then runs
   seeded sequences of AddRef, QueryInterface, Release and the 19 face slots through `vtfaces::SlotOf` with the
   fixture's listeners and callbacks, Reset drawn near the wrap count one time in two (Update wraps and tells them),
   recording the result, st0 for GetRate, the out word, the object and the vectors after each call; it ends by Release
   to deletion or slot 0 with flag 1 or 0. The allocator stub gives a side 8 blocks, so the test stops adding at 4
   listeners and 3 callbacks (a choice of inputs). Void slots (0-3, 5-8) record no eax: not a narrowing, the
   original determines none.
5. **No null-object branch** in QueryInterface and Release, as for cBlendFunction2; the destructor is
   `noexcept(false)` and calls ListenerCount, GetListener and Stop qualified (the image calls its own directly).
6. **The constructor runs the stopwatch's Construct in its body**, after the members, where the image runs it first;
   it touches only the stopwatch, so the object and the events are the same (AnimTimer_Construct compares both).
7. **The wrap's calls find the face again each time.** The image's Update re-reads the vbtable before each call
   through the face, and the fixture's fakes change it between calls; the shared `anim_timer::Wrap` is a template on
   the class (`timer->IsRunning()` and so on, virtual calls through `this`), not a function taking a cIAnimTimer*
   once (which failed AnimTimer_Update and CustomAnimTimer2_Update).

Numbers: tools/shape.py over the timer's files, before against after: offset arithmetic 1 to 0, placeholder types 2/2
to 0/0, hand-stored table words 6 to 0, original calls 1 to 1 (IsRunning's stopwatch call 0x1c95cf, not yet ours),
headers without a virtual 1 to 0; 2 files and 352 lines to 3 files (the new cIAnimTimer.h) and 478. slotaudit: 0 own
slots (three new faces), 0 unaccounted, before and after. Own mutants 16, all killed (the five folded slots' and the
sized delete's by AnimTimer_Slots alone); mutgen (`--diff main`, 27): 26 killed, 1 equivalent (Update's clamp `>` to
`>=` against 100: a step of 100 is clamped to 100). Those numbers are for the alignas version; the union and the
template Wrap came with cCustomAnimTimer2 and were rerun with its mutants (below).

## A virtual-base chain of interfaces (lane 261123c): cCustomAnimTimer2

`nTSSG::cCustomAnimTimer2 : public virtual cICustomAnimTimer2`, with the new header src/sg/cICustomAnimTimer2.h:
`cICustomAnimTimer2 : public virtual cIAnimTimer`, iid 0xea67505d, 8 pure slots (SetMaxStep, SetMaxDelta, SetClamp,
SetOverrideTime, GetTotal, GetCarry, GetMaxStep, GetMaxDelta). Their order and fields were read from the image's
bodies, not guessed. The RTTI lists the three interfaces, each virtual, so the image's object has three vtordisps and
three faces: the cIGZUnknown at +0x74, the cIAnimTimer face at +0x7c and the custom face at +0x88. Converted with its
tests (src/sg/cCustomAnimTimer2.h/.cpp; rows in src/hook/tables/AnimEvents.cpp; tests/anim_timer_*.cpp). On top of
cAnimTimer's recipe:
1. **The union, not alignas, is what makes the layout possible at all.** With `alignas(8)` the third vtordisp went to
   +0x88 and the custom face to +0x8c (sizeof 0x98), so the faces' places were not the image's, and the hooks' static
   offsets and the fixture's tables would not fit. With the union (cAnimTimer's item 1) the compiler's layout is the
   image's: 0x90 bytes, vtordisps at +0x70, +0x78 and +0x84.
2. **All eight custom-face slots and six of the cIAnimTimer face's are folded bodies in the image** (`shared_vf_*`,
   not hooked): ours are overrides of their own. The 18 hook rows go through `cCustomAnimTimer2Adapters`. The
   constructor row goes through `AN_cCustomAnimTimer2_Constructor` (/alternatename); its only caller is Create, which
   is hooked.
3. **The slots test is shared with cAnimTimer's**: `TestSlots<kind>` in tests/anim_timer_slots.cpp, with
   `CustomAnimTimer2_Slots` (rva 0x2b7080) as kind 1. Kind 1 adds the custom face's 8 slots, called on object + 0x88.
   The inputs come from what the game uses: the max step 42 or -10..109, the max delta 200 or -10..289, the clamp 0
   or 1, each with a drawn word one time in eight or three, and the override time 0 one time in two. QueryInterface
   asks for the custom iid one time in four. The custom face's void slots (0-3) record no eax: as for the cIAnimTimer
   face's void slots, the original determines none. That is not a narrowing. Kind 0's draws are unchanged.
4. **The fixture maps the three faces' tables and vbtables** (`ATFX_TIMER_TABLES`: CtVt, CtUnknownVt, CtFaceVt,
   CtCustomVt, CtVbt, CtFaceVbt, CtCustomVbt). Our table symbols, as dumpbin shows them: the primary
   `??_7cCustomAnimTimer2@nTSSG@@6B01@@`, the vbtable `??_8cCustomAnimTimer2@nTSSG@@7B@`, and the faces'
   `...6BcIAnimTimer@nGZSceneDBAnim@@@` and `...6BcICustomAnimTimer2@1@@`.
5. **The Update tests were strengthened** (tests/anim_timer_update.cpp, both timers). One seed in six sets the
   ticks so that the step the inputs give lands exactly on the wrap count (path 21, "ticks land on the wrap count").
   Before that, mutgen's `ticks <= kWrapTicks` survived for both timers; now both are killed, by the Update tests
   only.

Numbers: tools/shape.py over cCustomAnimTimer2's files, before against after: offset arithmetic 1 to 0, placeholder
types 3/3 to 0/0, hand-stored table words 10 to 0, original calls 0 to 0, headers without a virtual 1 to 0. Lines: 2
files and 390 lines to 3 files (the new cICustomAnimTimer2.h) and 469. cAnimTimer's files (with AnimTimerWrap.h) went
from 477 lines to 440: the operators and the out-of-line Wrap are gone. Over the six timer files: 0 everywhere but
original 1 (the stopwatch's IsRunning 0x1c95cf) and 1 header without a virtual (AnimTimerWrap.h, helpers only).
slotaudit: 0 own slots (four new faces), 0 unaccounted. Own mutants: 19, all killed. They include the folded custom
slots' (by CustomAnimTimer2_Slots alone), the sized delete's and the template Wrap's, the last two by both timers'
Update and Slots tests. mutgen (`--diff main` over both timers' files and AnimTimerWrap.h, 40): 35 killed and 5
survived. Four are equivalent: a `>` made `>=` at a cap that sets the value to the cap (cAnimTimer's step at 100;
cCustomAnimTimer2's max delta, max step and carry at 1000). The fifth was the wrap bound in item 5, now killed (plus
cAnimTimer's analogue, also killed).

## The events family and the waypoint (lane 261123k): cEventKey, cEventKeyList, cEventChannel, cWayPoint

`cEventKey : public virtual cIEventKey`, `cEventKeyList : public virtual cIEventKeyList` and `cEventChannel : public
virtual cIGZPersistSerializableReferent, public virtual cIEventChannel, public cEventKeyList` (the RTTI's order), in
src/sg/cEventKey.*, cEventKeyList.*, cEventChannel.* (rows in src/hook/tables/AnimEvents.cpp); then
`nGZSceneDBAnim::cWayPoint : public virtual cIWayPoint` (`cIWayPoint : public virtual cIGZUnknown`, 16 pure slots) in
src/sg/cWayPoint.* (rows in src/hook/tables/AnimPaths.cpp). The cPathData recipe (lane 261123a) applies as written. On
top of it:
1. **A non-virtual base that is itself a converted class** (cEventChannel on cEventKeyList): convert the base first,
   with its own slots test, then derive. The derived class's one vbptr (+4, the base's) lists every virtual base, the
   base's own interface first (cEventChannel's vbtable {-4, 0x2c, 0x1c, 0x24}: the key list face sits last in the
   object, after the persist and channel faces), and the compiler's layout matched the image's without help.
2. **Callers that copied an object by words now copy it as C++.** CloneKey (src/sg/AnimChannels.cpp) news a cEventKey
   copy instead of building the words by hand. Look for such callers in other groups before converting (`Grep` the old
   hand-built names); change only the call site.
3. **The fixture's word map chains.** Each family adds a `XVtWord(w)` that maps its tables and falls back to the one
   before (`WayPointVtWord` falls back to `PathDataVtWord`; `StrategyVtWord` now falls back to `WayPointVtWord`), so a
   test that sees objects of several families uses the last one, and `DumpAreaTables` maps every family's words.
4. **Destructor tests probe through the map.** The destructor tests set `gProbeMap` to the family's map for the call
   and reset it after, so the words the fakes log while the object is being torn down compare as the image's.
5. **Slots tests draw from the object's own state, not from the script's.** An index the script drew for one op may
   reach another op when the object's state turns it (RemoveItem with no items becomes AddItem): reduce every drawn
   index where it is used (`s.a % kItems`), not where it is drawn, or the original side reads a fake past the array.
6. **Inputs the original does not check stay inside what it determines.** cWayPoint's RemoveItem, ItemAt and
   ItemBefore read past the vector with an index outside the items or a negative start; the slots test keeps indexes
   below the count and starts of 0 or more (the per-function test covers ItemBefore's negative start with stub items).
   cEventChannel's searches take a negative start only in reverse (forward, the original reads the keys before the
   vector; tests/anim_events_channel.cpp covers it with keys there). Both are input ranges of the new tests, stated in
   their headers; no older test changed.
7. **Narrowing (b), one:** EventKeyList_Slots leaves out Insert's eax with a null key (a leftover register the
   original does not determine; with a key it is the key's Release, compared). Before this lane Insert's eax was not
   compared at all. No destructor narrowing (a) was needed.

Numbers: events (six files): 1160 lines to 1353 (key 382 to 432, list 357 to 424, channel 421 to 497); slot calls 32
to 9, hand-stored table words 13 to 0, pointer/word conversions 3 to 0, headers without a virtual 3 to 0. Own mutants:
key run 37, 33 killed, 4 equivalent survivors; family run with mutgen 55, 54 killed, 1 equivalent survivor.
cWayPoint (two files): 301 lines to 332; slot calls 6 to 0, placeholder types 4/4 to 0/0, hand-stored table words 9 to
0, headers without a virtual 1 to 0. Own mutants 16, all killed (eleven by WayPoint_Slots alone: AddRef, Release,
the face's getters and setters, ItemAt, Count); mutgen (`--diff main`, 16) all killed. slotaudit: 0 unaccounted for all four classes. cPath and cLocoCycle
were not converted (time).

## The IK strategies (lane 261123f): cIKStrategy7DOF, cIKStrategyLookAt

`cIKStrategy7DOF : public virtual cIIKStrategy7DOF` and `cIKStrategyLookAt : public virtual cIIKStrategyLookAt`, each
interface on `virtual cIIKStrategy` (iid 0xc8ee76bf: Solve, AlignEnd, SetupJoints), on `virtual
cIGZPersistSerializable2`, the RTTI's chain. Written new as real classes (src/sg/cIKStrategy.h, cIKStrategyCommon.h,
cIKStrategy7DOF.cpp, cIKStrategyLookAt.cpp; hook rows in src/hook/tables/AnimIKStrategy.cpp; tests
tests/anim_ik_strategy_7dof.cpp, tests/anim_ik_strategy_lookat.cpp and the shared fixture
tests/anim_ik_strategy_fx.h). MSVC 14.40 lays both out as the image does (0x24 bytes: primary table, vbptr, count,
two vtordisps with the persist face at +0x10 and the strategy face at +0x18, the interface part's vbptr at +0x20). On
top of the recipes above:
1. **Three kinds of thunk.** The image's face slots are vtordisp thunks (`sub ecx,[ecx-4]; jmp body`). Where the db
   function starts at the thunk and runs on into the body (Solve, QueryInterface, SetupJoints of both classes) the
   status entry is at the thunk and the hook row at the body (7DOF Solve 0x9e9cb0, LookAt Solve 0x9eade0: read the
   thunk's jmp target, don't infer it from the sibling class). Where the thunk is its own 8-byte function (AlignEnd,
   GetTypeInfo, Write) it gets a `_vtordisp` entry, verified without a hook: ours is the compiler's thunk in our
   vtable (docs/verification.md, row 27).
2. **Folded bodies stay unhooked.** AddRef 0x204940, Release 0x9d1420 and Read 0x9dc310 are shared with other
   classes; LookAt's ClassId 0x9eb4d0 is folded with cActiveAnimLookAt::vf23 (no entry); LookAt's SetupJoints is
   shared_vf_9eb55d with cIKStrategyLookAtDog (verified without a hook, row 30). Ours are reached through our own
   tables, which the hooked constructors and creators put on every object, and the Slots tests call them there.
3. **The shared fixture** (tests/anim_ik_strategy_fx.h, `ikstratfx::`) fakes the IK animation's cIActiveAnimIK face,
   its cIActiveAnim, the owner list, the skeleton and its cIExtension, the owner's QueryInterface, transform nodes and
   the joint channels. Each fake's comment names the producer or consumer its behaviour comes from (cActiveAnimIK's
   slot bodies behind their thunks, cActiveAnim, cExtension::GetOwner, cChannelUberQ::ReturnThis). Joint blocks are
   registered ranges cleared and refilled at each side's start. AN-IK reuses it.
4. **The slots tests** (`IKStrategy7DOF_Slots`, `IKStrategyLookAt_Slots`) run every per-slot test again through our
   compiler's tables (`vtfaces`), the folded AddRef, Release and Read against the image's table slots.
5. **ORIGINAL-BUG in LookAt's AlignEnd**: each joint is turned by its share of a 4-entry table (0xe63a60); a chain of
   more than 4 joints reads on into the next vtable's words. Ours turns those joints by 0, and the test keeps chains
   at most 4 long when the counts match (the game's look-at chains have 2 joints).

Narrowings (each beyond what the game ensures): 7DOF: SolvedJoints in [0, count]; a QueryInterface that answers yes
writes a non-null pointer; only the first end joint may be null in AlignEnd; channels never null; NaN angle bits
normalised (decision 2026-11-21). LookAt: AlignEnd's chain at most 4 when the counts match; the end and root nodes
never null. Both: the destructor narrowing (notes/decisions.md).

Numbers: tools/shape.py over the four files (new): slot-number calls 7 (on classes not converted yet: the owner list's
slot 10, the skeleton's 78, the extension's 18, the owner's QueryInterface and the node's Release, the channel's
slot 4), offset arithmetic 0, placeholder types 5/5 (cIActiveAnimIK's unnamed slots, row AN-IK), hand-stored table
words 0, original calls 0; 999 lines. slotaudit: 0 own slots (three new faces each), 0 unaccounted. Own mutants 49: 47 killed, 2
equivalent (a word stored before construction that the constructor overwrites; replaced by d7_create2 and la_create2,
both killed). la_solve_clamp (the cosine clamp to 1) survived the first Solve test; random geometry never rounds the
cosine past 1, so the test gained a "target at the eyes' height" path (eye height 0.05 * 2^n, target 1 ulp beyond)
and kills it. mutgen (`--diff main`, 40): 32 killed, 8 equivalent: the null check after placement new (new on null is
null); three array sizes grown (`local[5]`, `m[10]`, `angles[5]`); two reassociations whose extra terms are exact zeros
(the shoulder's `dx*0 + dz*0`, the axis length's `ay*ay` with `ay` = 0); two independent statements swapped
(shoulder Euler and the bend); LookAt's `cosine > 0` made `>= 0` (at 0 both give pi/2).

## A behaviour on the event template (lane 261123g): nTSSG::cCameraEffectsSupport

`cCameraEffectsSupport : nGZEvent::cAbstractBehaviorTypeST<cICameraEffectsSupport, ...>, cIGZMessageTarget2`
(src/sg/cCameraEffectsSupport.*; 0x38 bytes, vtables 0xdbb2a4 and 0xdbb2f8 at +8). The named interface
`cICameraEffectsSupport` holds slots 15-18 (Init, Shutdown, SetSuppressDrift, IsLotView; slot 18's body is shared_vf); slots 1, 7, 10
and 18 are shared_vf bodies and stay unhooked. Only the factory 0x360dc0 is hooked; the constructor, destructor and
every slot are in effect through it. The template's bodies for this instantiation (constructor 0x360420, destructor
0x360580, GetEventCount 0x3616a0, GetEventIds 0x360660) are the shared template in src/gz/cAbstractBehaviorTypeST.h;
its registry 0x361720 is ours (CameraEffectsRegistryFor in src/sg/SGBehaviorCopies.cpp, hooked, a function-local
static in place of the holder 0x3602a0). The base level's deleting destructor 0x360610 sits only in the base vtable
0xdbb250, and was verified in lane 261226zzf (SG_CameraEffects_Slots). Calls into foreign interfaces nobody has named yet
(terrain, camera options, the settings service) go through `RawSlot<N>`; naming them belongs to their owners' lanes.
Tests: SG_CameraEffects_Support (600 seeds of random operation sequences), SG_CameraEffects_Slots, and
SG_CameraEffects_Registry (tests/sg_event_registries.cpp; the registry is planted built, because the original's first
use registers a CRT atexit that corrupts the harness heap). Fakes: tests/sg_camera_effects_fx.h (a camera with a real
virtual base, since StartDriftCam releases it through the QI result's vbtable). Mutants: mutgen's 40 on cCameraEffectsSupport.cpp, 33 killed, 7 equivalent (AddRef before *out in QueryInterface; the name and message arrays' sizes with the loop still 3; StartDriftCam's Reset of the drift reference, which its only caller enters with none; OnLotViewChange's lot-view flag set after the options read, which nothing observes; OnNeighborhood's opened-type return, which its only caller passes no other type to; > made >= in the water-height pick, equal values); 12 hand mutants (idle frames, drift tries, idle bound, mouse kind, lot-view and special options, the option 28 test, the terrain's tiles-y slot, SetSuppressDrift, the registry's record word and id-0 test, the done message) all killed. QueryInterface's null-out exit and the registry's id 1 were killed after the tests drew them.

## Anonymous-namespace RTTI and a projective light on a virtual base (lane 261124r)

`cBumpMapCompositedTextureUpdateStrategy` and `cSpecMaskCompositedTextureUpdateStrategy`
(src/sg/cBumpMapCompositedTextureUpdateStrategy.h, vtables 0xe8bb58 / 0xe8bb24) are real classes on
cCompositedTextureUpdateStrategy. The image's RTTI names them in an anonymous namespace
(`.?AVcBumpMapCompositedTextureUpdateStrategy@?A0x38c7a7fe@@`). `slotaudit.short_name` only splits on `::`, so it
keeps the whole mangled string as the short name. It then finds no source file for the class and reports slot 6 (the
folded deleting destructor 0xbaa650) as unaccounted, and guard repeats that as an error. With the short name
demangled (`.?AV<name>@` -> `<name>`; the lane's wrapper did this by patching `short_name`), both classes show 0
unaccounted: slot 6 is named at src/sg/cBumpMapCompositedTextureUpdateStrategy.h:60 and :92. So an error of this form on
an anonymous-namespace class is the tool's gap, not a missing override; the fix is the two lines above in
`short_name`. 0xbaa650 is shared_vf, but only these two vtables reference it, so it is hooked under the single-family
audit (hookspec refuses it; write the HookSpec line by hand).

`cProjectiveTextureLight` (src/sg/cProjectiveTextureLight.*, 0xe4 bytes) is on nGZSceneGraph::cShadeLightLevel (the
cLightT<cILight,3000> level). Its virtual base is at +0xe0 and the vtordisp at +0xdc. Only the constructor 0x3a40d0 is
hooked. The other entries are in effect through callers, and that check rests on the cShadowManager_Create hook
(MakeStaticShadow 0x2e7380 and Clone, both ours, are the only constructors' callers). `callers.py --write-traps` only
writes src/hook/trap_table.cpp: add `callers_check` and `trap` to the status entries yourself, and take the hook name
from `status.py --check`'s message. The 3000-level bodies it shares with cUserLight (0x3a3f20, 0x3a4380, 0x3a64f0,
0x3a65e0, 0x3a5f40 / 0x3a5f50) and GetLightType 0x3a64c0 (shared_vf) stay with the level's lane.
