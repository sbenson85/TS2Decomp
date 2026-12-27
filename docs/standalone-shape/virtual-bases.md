# Virtual bases and vtordisp: evidence and the cActiveAnim trial

Part of the standalone shape (`docs/standalone-shape.md`: the rules, the recipe and the checklist; read that first).

The rules are in `docs/standalone-shape.md`, "Virtual bases and vtordisp" and "Converting a hand-built class to
real inheritance". This page holds the evidence behind them (lanes NY, OE) and the trial conversion (lane 261122e):
read it when a virtual-base layout, constructor flag or thunk surprises you.

## Virtual bases and vtordisp (cSGResource and its ~40 derived classes, lane NY)

tests/sg_virtual_base_layout.cpp (SGResource_VirtualBaseLayout, a layout probe: no status entries rest on it).

- **Decision: plain C++ virtual inheritance.** `class cSGResource : public cGZPersistResource, public virtual cISGResource`
  with its constructor, destructor, overrides and members, and every derived class written the same way, gets the game's
  layout from MSVC 14.40 (default `/vd1`). No explicit layout (vbtable as data, faces as members, as cBaseParser had).
- **Evidence** (the probe is that declaration with stand-in bodies and slots 18 / 19 pure; compared with the image):
  - Layout: vbptr +0x1c, the members at +0x20 / +0x24 / +0x28 / +0x29, vtordisp +0x2c, the virtual base's vtable at +0x30,
    size 0x34; vbtable {-0x1c, 0x14}.
  - Constructor: the game's 0xa3c270 run on a buffer whose vbptr is preset (to a vbtable with our contents) leaves the same
    words as our constructor at the end of its body (vtable words compared as the face they are), with the virtual base at
    +0x30 and at +0x3c (a derived class with members).
  - vtordisp: cSGResource's constructor writes vbtable[1] - 0x14 (0xa3c2b5), 0 alone and 12 displaced; a derived constructor
    then writes its own, vbtable[1] - its own distance (cGeometryDataContainer 0xa6edb5: - 0x64), 0 in a complete object.
    Ours the same.
  - Thunks: every overridden slot of the virtual base's vtable is `sub ecx, [ecx-4]`, then `sub ecx, n` (absent when 0),
    then `jmp`; n = the virtual base's static offset less the offset of the subobject that introduced the overrider: slots
    0-2 (QueryInterface, AddRef, Release, from the primary at +0) the whole distance; cSGResource's own overrides 0 in
    cSGResource and vbase - 0x30 in a derived class; a derived class's overrides of functions the virtual base introduced
    (18, 19) 0. The game's 0xe695dc (cSGResource) and 0xe73314 (cGeometryDataContainer) and ours at both placements follow it.
  - `this`: a cSGResource override's body takes ecx = object + 0x30 (where cSGResource alone puts the virtual base) wherever
    the virtual base really is, and subtracts 0x30 without reading the vbtable (the game's GetOwner 0xa3c3c0 is `this - 0x30`).
    Our body called that way sees the object.
  - Mutants: the base not virtual, the adapter's distance, a member's width, the constructor's helper value, `#pragma
    vtordisp(0)` on cSGResource: killed. Equivalent: the bases declared in the other order (MSVC puts non-virtual bases first)
    and `vtordisp(0)` on a derived class (the vtordisp is cSGResource's and is inherited).
- **Adapters for the virtual base's slot bodies** (the game's 0xa3c3c0-0xa3cdd0 and the derived classes' bodies reached by
  the 11- and 14-byte vtordisp thunks): `__fastcall (void *face, void *)`, `reinterpret_cast<X *>(static_cast<uint8_t *>(face)
  - 0x30)` (the static distance, never through the vbptr), then `self->X::F(args)`. C++ has no static_cast from a virtual
  base to the class. The thunks themselves (`sub ecx, [ecx-4]; ...; jmp`, 8-14 bytes) stay the compiler's, in our vtables
  only.
- **Constructors take the most-derived flag** (`ret 4`). A complete object's constructor (flag 1) sets the vbptr and
  constructs the virtual base (cGeometryDataContainer 0xa6ed69-0xa6ed7c: vbptr 0xe73378 at +0x1c, the interface's vtable at
  +0x80); a base-part call (flag 0, from a derived class's constructor) does neither. cSGResource is abstract, so 0xa3c270
  never tests the flag (it is only ever a base part).
  - So **a constructor hook is not `new (p) X` when game subclasses call it with flag 0**: that would set X's vbptr and build
    the virtual base at X's own offset, inside the subclass's members. The 20 callers of 0xa3c270 are derived classes'
    constructors (0xa3dd80 cGeometryNode, 0xa4ddf0, 0xa4fd10, 0xa5bd40, 0xa6ed50, ...; flag 0), and cGeometryNode's 0xa3dd80
    is in turn the base constructor of ~17 world-lot nodes. C++ has no expression that runs a base-part constructor on its
    own (no placement form for it), and cSGResource is abstract besides. The factories (`return new X`, flag 1) are
    unaffected.
  - **Decision (lane OE, N1): hook the base constructor to our compiler's own constructor.** MSVC emits a class with
    virtual bases one constructor symbol (`??0X@...@QAE@XZ`), thiscall with the most-derived flag on the stack and `ret 4`:
    the game's ABI exactly, and with flag 0 it is the base-part routine (it leaves the vbptr alone, builds no virtual base,
    stores our vtables through the vbptr the derived constructor set and the vtordisp from the vbtable). C++ can't take a
    constructor's address, so the linker names it: in X's .cpp
    `#pragma comment(linker, "/alternatename:_OE_X_Constructor=??0X@ns@@QAE@XZ")`, in X's header `extern "C" const
    uint8_t OE_X_Constructor;`, and the hook row takes `const_cast<uint8_t *>(&OE_X_Constructor)` (src/sg/cSGResource.h,
    src/sg/cSGResourceClass.cpp). The row must stay a constant initializer: a function call there makes the whole
    `kHooks` array dynamically initialized, and matchcheck then sees none of the table's rows (every recorded match of the
    group drifts to SKIP). A wrong decoration fails the link (the C name stays unresolved), so the symbol can't silently
    drift. Proved by
    tests/sg_resource_class.cpp: SGResource_BasePart (flag 0 at four placements of the virtual base, +0x30 / +0x3c / +0x60
    / +0x80, every word against the game's 0xa3c270) and SGResource_GameDerived (the game's own cResourceNode constructor
    0xa4fd10 and destructor 0xa4fe50 run with 0xa3c270 / 0xa3c2f0 / 0xa3c4d0 patched to ours: the node's words, QI, Read
    and Write as the game's derived classes call them). Rejected: `new (p) X` (wrong, above); a hand-written base-part
    routine (duplicates what the compiler makes and needs the `??_7` addresses); waiting until every derived constructor is
    ours (20 callers, ~17 more behind cGeometryNode: the class would stay unhooked for months). The same technique fits
    cGeometryNode's 0xa3dd80 and any constructor the game calls with flag 0. In game, the derived classes then carry our
    vtables between their base-part call and their own vtable store, and the game's vtables of X (0xe695a4 / 0xe695dc) are
    stored by nothing that runs: their slots, the deleting destructor and the vtordisp thunks are in effect through
    callers (`callers.py` shows it once the constructor and destructor are hooked).
- **Destructors** need no flag: 0xa3c2f0 restores the three words (vtable, the virtual base's vtable, vtordisp) and
  releases the resource, reading the vbtable for the virtual base's place, so it works at any placement. The virtual base is
  an interface with nothing to destroy, so a complete-object and a base-part destruction do the same; a qualified
  `self->X::~X()` adapter fits both (tested, lane OE: SGResource_BasePart at four placements and inside the game's
  cResourceNode destructor in SGResource_GameDerived). The deleting destructor (0xa3c380, `delete 0x34`) is the complete
  object's; an abstract class's is never reached from a complete object, and ours is tested with flag 0 (an explicit virtual
  destructor call, `p->~X()`, is slot 12 with flag 0).
- **Slot results wider than the shared interface** (lane OE): the referent interface (sg/SGNodeInterfaces.h) declares
  Write `void`, but cSGResource's 0xa3ced0 returns the writer's answer, and game code (the derived classes' Write) calls
  it directly. The class keeps the slot `void` and a named member (`WriteResource`) that returns it; the hook's adapter
  calls that, so a game caller still gets the answer. Changing the shared slot's type is a shared fact (full suite).

## The trial conversion (lane 261122e): nGZSceneDBAnim::cActiveAnim

Subject: nGZSceneDBAnim::cActiveAnim (src/sg/cActiveAnim.h/.cpp), verified and hooked as a hand-built class (vtable
words stored by hand, vbptr and vtordisps as members, slot bodies as plain members). Now `class cIActiveAnim : public
virtual cIGZUnknown` (19 pure slots) and `class cActiveAnim : public virtual cIActiveAnim` with the compiler's vtables,
vbptr, vtordisps, constructor and deleting destructor. MSVC 14.40 reproduces the game's layout exactly (vfptr +0, vbptr
+4, members +8..+0x33, vtordisp +0x34, cIGZUnknown +0x38, vtordisp +0x3c, the face +0x40 with its own vbptr +0x44, size
0x48; static_asserts in the header) and, for the abstract class, a constructor without the most-derived test, as the
game's 0xa288f0.

**Obstacles:**
- **Hand-built subclasses can't keep deriving.** Once the base is real virtual inheritance, a subclass that C++-derives
  from it inherits the vbptr semantics, member pointers grow to three words (MemberAddress's static_assert fails) and the
  subclass's own hand-built layout (vtable stores at fixed offsets) fights the compiler's. The five subclasses (Event,
  cActiveAnimWithData<Attribute / Camera>, Skeletal, Loco) now hold the base part as `uint8_t mBase[0x34]` and call its
  entry points: `ConstructActiveAnimBase(this)` (the compiler constructor with flag 0) and the adapters (Destruct,
  ClearChannels, QueryInterface). That is the cost: the subclasses are a step less shaped until they are converted too,
  which must be done top-down from the base in one family lane. (All five converted since: lanes 261122g, 261122i,
  261122k, below; `ConstructActiveAnimBase` is gone.)
- **Null-`this` paths are lost.** The original's `this == face offset` checks (a null object reached through a face, in
  QI and the owner link) disappear in C++ (a static_cast of null stays null). Untested and unreachable here; worth a
  look per class.
- **The compiler's own code differs in shape:** our vtables are live in game only between the base constructor or
  destructor and the subclass's stores, so the slots ClearChannels calls during destruction run through ours.
- **matchcheck** couldn't resolve the alias symbol (NOSYM) for a constructor hooked by `/alternatename`; fixed in lane
  261122g (`conversions-activeanim-resources.md`).

Mutants (all 73 ActiveAnim tests): two primary slots swapped, two face slots swapped, AddRef post-increment, Release
without delete, IsActive's body, ChannelCount's body, HeldAnims' body, QI's face cast, AddTime given a body: killed,
the slot ones by ActiveAnim_Slots alone; mHold as uint16_t: killed by the construct tests. `virtual` dropped on either
base doesn't link (the compiler's vtable names encode the base structure, so the tests' `/alternatename` names fail):
a tripwire, not a test. Equivalent: the destructor's ClearChannels unqualified (in a destructor a virtual call resolves
to the class's own). shape.py hardly moves on such a conversion (its columns count calls into other, unconverted
classes, not hand-stored vtable words).

## A real base under hand-built subclasses (nGZCommandParser::cBaseParser, lane 261201s)

cBaseParser (src/gz/cBaseParser.h) is `cState` plus virtual `cIGZUnknown` and `cIBaseParser` (src/gz/cIBaseParser.h),
every slot a virtual in slot order. Unlike cActiveAnim its subclasses did not all have to follow in the same lane: the
hand-built ones (cLightRigAndCameraParserState, cLightingParserState, cLODLevels, cMaterialParser, cTSEffectsParser) keep
their `uint8_t mBase[0x1ac]` and call the base's constructor, destructor and bodies by entry point, which still works
because the base's layout did not move. Converting one (cConfigParserState, the pattern):
- `class X : public nGZCommandParser::cBaseParser`; overrides call the base body qualified (`cBaseParser::Reset()`) where
  the original called it; the members typed, default-initialised in member order.
- The constructor and destructor are hooked through `/alternatename` C names (`_AN_X_Constructor=??0X@nTSSG@@QAE@XZ`),
  so every live object carries our tables; the hook table keeps the body rows. The image's vtordisp thunks (both the
  8-byte own ones and the shifted ones into cBaseParser's bodies) are not hooked: ours exist only in our vtables
  (status rows "unhooked, ours exists only in our vtable", as db/status/cAnimatable.jsonl).
- Tests: tables through `vtpair::IsTableOf`/`OurSlot` (pairs in tests/vt_pairs.cpp for the primary table, both faces and
  both vbtables); a thunk test runs the image's thunk against our table's slot on random vtordisps with the body stood in
  for on both sides; callers' stand-ins take the AN constructor.
