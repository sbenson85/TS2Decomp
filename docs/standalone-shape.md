# The standalone shape

Standard C++ shape for every class ready for the standalone build (`docs/roadmap.md`, Stage 3): **write new classes in
this shape from the start** (real C++ inheritance, compiler-emitted vtables, adapters only at old RVAs).

Read this page whole before writing or retrofitting a class. Topic pages below hold detailed patterns and worked cases—
read them only when their situation arises (`tools/py -I tools/docsize.py <page>`):

| Page (`docs/standalone-shape/`) | Read when |
|---|---|
| `virtual-bases.md` | Class has virtual bases or vtordisps (MSVC `/vd1` layout, `/alternatename` ctor hook) |
| `dropping-adapters.md` | Dropping unreferenced slot adapters and replacing them with `Hooks.*` traps |
| `owned-statics.md` | Code references an image static/global or legacy hook-shaped vtable |
| `pilot.md` | RTTI/vtable identity rules and status-entry conventions |
| `open-items.md` | Unsettled shared standalone-shape infrastructure |
| `cases-ts.md`, `cases-gz.md`, `conversions-*.md` | Historical worked examples (TS/GZ/animation conversions) |

Test helpers (`tests/shape.h`, trap vtables): `docs/lane/test/shape-classes.md`.

## Writing a class in the standalone shape

1. **Inspect faces & slots:** run `tools/classinfo.py <Class>` (and `facedigest.py <Class>`). List every vtable
   (subobject offset, slot count, each slot's body, folded `shared_vf_*` slots) and check all creation sites via
   `tools/xrefs.py <ctor RVA> <Create RVA> <each vtable RVA>`.
2. **Declare interfaces:** one abstract class per face deriving from `cIGZUnknown` (`src/gz/cIGZUnknown.h`), slots in
   exact slot order with exact `ret N` and return width (`al` vs `eax`; struct-by-value returns hidden out-ptr in `eax`).
   Reuse shared headers in `src/gz/cIGZ*.h` / `src/ts/cITS*.h`; single-implementer interfaces may live in the class
   header until a second implementer promotes them. Never inherit from generated `ifaces::` caller views in game code
   (the one exception is a test/standalone stand-in deriving from its `ifaces::<Iface>Stub`, below).
   *(MSVC lays out overload groups in reverse declaration order.)*
3. **Declare the class:** `class X : public IFaceA, public IFaceB, ...` in exact RTTI face order (subobject offsets
   follow base order). Add `static_assert`s on `sizeof` and member offsets. Override every slot (including folded
   `shared_vf_*` and multi-face `QueryInterface`/`AddRef`/`Release` so the compiler emits adjustor thunks). **Do not
   mark the class or slots `final`** (prevents devirtualisation of self-calls and preserves vtable-patching test fakes).
   - **Virtual bases:** use plain C++ `public virtual` inheritance where the image has a vbptr (MSVC 14.40 `/vd1`
     reproduces vbptrs, vtordisps, and thunks automatically; see `virtual-bases.md`).
   - **Deleting destructor slot:** where the primary vtable has a deleting destructor (`ret 4`, `flags & 1` frees),
     declare `virtual ~X();` at that slot's position in the primary interface/class so `delete this` compiles to the
     original's `push 1; call [vtable + slot*4]`.
4. **Write clean bodies:**
   - Call own virtuals directly on `this`; cast faces with `static_cast<IFace *>(this)`; destroy via `delete this`.
   - Call other objects through named `ifaces::` views (`As<ifaces::T>(p)->Method()`).
   - **Destructors & exceptions:** write idiomatic C++ destructors. Use `Manual<T>` unions *only* when a real reachable
     path throws and relies on skipping member unwinds; for impossible throwing-destructor paths, keep normal C++
     members and narrow the destructor test (`docs/verification.md`).
5. **Constructors, factories & creation paths:**
   - Plain C++ constructor (the compiler installs vtables). Route every creation site: hook the factory (`return new X;`),
     or hook the constructor RVA with a placement-new adapter (`return ::new (memory) X;`).
   - **Virtual-base constructors** (take a `mostDerived` flag, `ret 4`): never hook a base-part constructor with
     placement-new (it overwrites the subclass's vbptr). Alias the compiler's constructor symbol directly with
     `/alternatename`:
     ```cpp
     // .cpp
     #pragma comment(linker, "/alternatename:_X_Constructor=??0X@ns@@QAE@XZ")
     // .h
     extern "C" const uint8_t X_Constructor;
     ```
     and point the hook table row at `const_cast<uint8_t *>(&X_Constructor)` (constant initializer so `matchcheck` sees
     the table).
   - If the game still constructs instances inline (storing the game's vtable directly in an unreplaced function), report
     those sites—those objects keep hitting slot adapters until their creator is replaced. For unnamed creators outside
     known functions (`in .text (data)`), add them via `missedfuncs.py --add` and hook with `hookcrc.py`.
6. **Adapters & hooks:**
   - Non-virtual zero-offset members hook directly with `MemberAddress<&C::f>()`; static `Create` hooks directly.
   - Virtual slots needing RVA hooks use static `__fastcall` adapters in `struct XAdapters` (`this` in `ecx` = face,
     dummy `edx`, stack args) with qualified calls (`[[msvc::forceinline_calls]] return static_cast<X *>(face)->X::f(args);`
     — for virtual-base faces, subtract the static byte distance `face - kOffset` instead of `static_cast`).
   - Deleting destructor adapter: `self->X::~X(); if (flags & 1) ::operator delete(self, sizeof(X)); return self;`.
   - Drop unreferenced slot adapters (not byte matches) using `stagea.py` / `callers.py --vtable-only` + `traps.py
     --sync --write-traps` (`dropping-adapters.md`).
7. **Audit & test:**
   - Run `tools/py -I tools/slotaudit.py <Class>` before writing the slots test and before handing back (0 unaccounted
     own slots; `guard.py` enforces this on `src/sg/`).
   - **Original side:** built by original constructor/factory, called at RVA.
   - **Our side:** built by our constructor/factory, every slot called through our object's vtable (`CallSlot`, never
     `obj->f()` directly). Normalise **only** vtable words (`tests/shape.h`).
   - Add one table-driven **slots test** calling every non-pure slot `slotaudit.py` lists through both vtables, and one
     **adapters test** calling each kept adapter on an original-built object with trap vtables (proving adapters never
     dispatch virtually).

## Converting a hand-built class to real inheritance
Older hook-shaped classes stored game vtables by hand (`GameAddress(kVTable)` in `ConstructInPlace()`) with face member
structs and `Owner()`/`this - 4` pointer math. Converting one follows steps 1–7 above: replace face structs with real
interface bases, remove `Owner()` arithmetic and hand-written vtable stores, switch tests to build via our constructor
and map our vtable words to the game's (`VtWord` / `tests/shape.h`), and note any byte matches lost by the conversion.
Wait to convert a base class until its hand-built subclasses convert with it (or keep them as byte holders per
`virtual-bases.md`). The reason: once the base's methods are virtual, a hand-built subclass that embeds it under its own
table turns every unqualified call to a slot it overrides into a call through that table, which the suite cannot see
(in the test image the game's table leads to the unhooked original body) and the game can hang on:
```cpp
return mBase.QueryInterface(riid, out);          // now slot 0 of the subclass's own table: this function again
return mBase.cBase::QueryInterface(riid, out);   // what the original did: the base's body
```
If the base converts first anyway, list its hand-built subclasses and qualify each such call.

Start a conversion with `tools/py -I tools/sites.py <Class>`: one call lists, by kind, every place the class is built
or destroyed by hand, has its vtable word stored or named, is stood in for by raw storage, cast to, reached through a
generated view, derived from or declared (`--kind construct,vtable --lines` for every site of those kinds with its
text). It replaces the run of greps, and its `derives` list is the subclass list the paragraph above asks for.

## Checklist
- [ ] `classinfo.py` + `xrefs.py`: all faces, slots, folded bodies, RTTI refs, and creation sites accounted for.
- [ ] Interfaces: exact slot order, `ret N`, return width, reverse overload order.
- [ ] Class: bases in RTTI order, `static_assert` size & offsets, no `GameAddress` vtables, not `final`.
- [ ] `tools/slotaudit.py <Class>`: 0 unaccounted own slots; slots test exercises every listed slot through both tables.
- [ ] Adapters: qualified calls (`self->X::f`), correct face adjustment, `[[msvc::forceinline_calls]]`; unreferenced
      adapters dropped and trapped (`traps.py --sync --write-traps`).
- [ ] Tests: our side via our constructor & vtable (`tests/shape.h`), adapters test with trap vtables, targeted runtime
      mutants (face casts, adapter adjustments/dispatch, unchecked slot swaps).
- [ ] `tools/archive/matchcheck.py` rechecked on previously matched RVAs; remaining inline creation sites reported.

## Must not
- Never hook a virtual member with `MemberAddress(&X::virtualFn)` or call virtually from an adapter (endless hook loop).
- Never mark the class or its virtuals `final`.
- Never store vtable addresses by hand or derive from generated `ifaces::` views.
- Never hook cross-family folded `shared_vf_*` bodies.
- Never compare an original-constructed object on our side or normalise fields beyond vtable words.

## The bar is natural C++, not the counters
`tools/shape.py` and `tools/imagefree.py` are screening heuristics; **`docs/style.md`** is the canonical definition of
finished, natural C++ (covering real classes, naming, typed parameters, `ts2_rva_*` aliases, and the `mUnidentified*`
+ `// UNKNOWN:` marker). Read `docs/style.md` before finishing a class or conversion—clearing a counter without meeting
that bar does not count and will be bounced at pre-merge review. If a class cannot be made a real class in your lane,
leave it honestly hook-shaped and say what it needs; never call it a real class.

## Stand-ins for generated interfaces (`ifaces/<Iface>Stub.h`)
A fake of a game object that only some slots matter to (a test or standalone stand-in) used to override every slot of
the generated `ifaces::<Iface>` by hand, and broke whenever a lane named another slot in `db/methods/`: a new pure
virtual appeared, or a gap filled with `vfN_<Iface>`. `tools/ifacegen.py` therefore also writes `ifaces/<Iface>Stub.h`
(not included by `ifaces/ifaces.h`; callers pay nothing). It holds a CRTP base that implements every slot, inherited
and placeholder ones included, by calling a hook on the derived class:

```cpp
#include "ifaces/cTSObjectStub.h"

class Walker : public ifaces::cTSObjectStub<Walker> {
public:
    [[noreturn]] void Unasked(const char *iface, const char *slot) const; // must not return; names the call and aborts
    uint16_t GetObjectId() override { return mId; }                        // a slot this fake answers (illustrative)
};
```

- The stub only overrides; it adds no virtual member, so the vtable keeps the game's slot layout (a virtual hook would
  append a slot). `Unasked` is a plain member, public or made accessible with `friend class ifaces::cTSObjectStub<Walker>;`.
- An interface that extends another (`cTSPerson` over `cTSObject`) has a stub that implements the base's slots too; derive
  from one stub, never from two stubs (that would duplicate the base subobject).
- A slot that takes or returns a project struct by value needs that struct complete before the stub header is included.
- An alias (`NbrFramework`) gets `NbrFrameworkStub<D>` as an alias template of its target's stub.
- Your own overrides win; a slot you answer is no longer reported by `Unasked`. A stub replaces hand-written
  `LOT_UNASKED(n)` lists (`standalone/lot_*.h`, `docs/subsystems/world-lot.md`) for the same slots.
