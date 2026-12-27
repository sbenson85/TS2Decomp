#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>

// The reference-counting base classes: a vtable and a count at +4. cRZUnknown implements cIGZUnknown (243 game classes
// derive from it); cRZRefCount is a lighter base without QueryInterface. The MT variants update the count atomically
// (RZAtomicAdd). Released objects delete themselves through their own deleting destructor (`delete this`, a virtual call:
// the most derived class's). RVAs are 1.18.0.187.
//
// The bodies are the game's shared ones, out of line as the game's (an override that forwards to one compiles to the
// original's `add ecx, N; jmp`): cRZUnknown's and cRZRefCount's in cRZRefCount.size.cpp, the MT classes' in
// cRZUnknownMT.size.cpp (the game built both with /O1; RZAtomicAdd stays a call, as in the original, because it is in
// another object). Several slot bodies are folded with other classes' and never hooked here: 0x148fb0 (AddRef),
// 0x1b9538 (RemoveRef), 0x147a30 (RefCount), 0x1b945c (QueryInterface), 0x1b914d (the MT AddRef).
//
// Hand-built (hook-shaped) classes that embed one of these under their own game vtable use the layouts in
// rz/RZRefCountedLayout.h, which reach these bodies by qualified calls only.

// Atomically adds delta to *value and returns the new value. 0x1bdbad (__cdecl).
int32_t __cdecl RZAtomicAdd(volatile int32_t *value, int32_t delta);

// cRZUnknown (game vtable 0xda2fd0, 6 slots).
class cRZUnknown : public cIGZUnknown {
public:
    static constexpr uint32_t kVTable = 0xda2fd0;
    static const void *OwnVTable(); // our vtable (vt_pairs, owned_statics)

    cRZUnknown() : mRefCount(0) {} // 0x1b9052 (the vtable, a zero count)

    // slot 0, 0x1b945c (ret 8): this for interface id 1 (counted through slot 1), false for anything else (out untouched).
    bool QueryInterface(uint32_t riid, void **out) override;
    // slot 1, 0x148fb0: ++count, the new count.
    uint32_t AddRef() override;
    // slot 2, 0x1b94e9: at a count of 1 or below, delete this (slot 3 with 1) and 0; else --count.
    uint32_t Release() override;
    // slot 3: the scalar deleting destructor 0x1b90f0; the destructor 0x1b9096 only stores the vtable.
    virtual ~cRZUnknown();
    // slot 4, 0x1b9538: --count unless already 0; the count.
    virtual uint32_t RemoveRef();
    // slot 5, 0x147a30: the count. (Not named GetRefCount: a class that declares GetRefCount for another interface, as
    // cTSNeighborhoodInfo for cIGZPersistResource, leaves this slot alone in the original.)
    virtual uint32_t RefCount();

    cRZUnknown(const cRZUnknown &) = delete;
    cRZUnknown &operator=(const cRZUnknown &) = delete;

    uint32_t mRefCount; // +4
};
static_assert(sizeof(cRZUnknown) == 8, "cRZUnknown: vtable, count");

// cRZRefCount (game vtable 0xda2fa8, 5 slots): no QueryInterface; the destructor is slot 0.
class cRZRefCount {
public:
    static constexpr uint32_t kVTable = 0xda2fa8;
    static const void *OwnVTable();

    // 0x1b9035 (13 bytes, plain ret): the out-of-line constructor, the vtable and a count of 0. 0x1c8c84, 0xb2a7f6 and
    // 0xb2ed40 are byte-identical copies, not hooked (db/families.jsonl 4a63c661db19b8b5-13).
    cRZRefCount() : mRefCount(0) {}

    // slot 0: the scalar deleting destructor 0x1b90b2; the destructor 0x1b9088 only stores the vtable.
    virtual ~cRZRefCount();
    // slot 1, 0x1b94af: at a count of 1 or below, delete this (slot 0 with 1) and 0; else --count.
    virtual uint32_t Release();
    // slot 2, 0x148fb0: ++count, the new count.
    virtual uint32_t AddRef();
    // slot 3, 0x1b9538: --count unless already 0; the count.
    virtual uint32_t RemoveRef();
    // slot 4, 0x147a30: the count.
    virtual uint32_t RefCount();

    cRZRefCount(const cRZRefCount &) = delete;
    cRZRefCount &operator=(const cRZRefCount &) = delete;

    uint32_t mRefCount; // +4
};
static_assert(sizeof(cRZRefCount) == 8, "cRZRefCount: vtable, count");

// cRZUnknownMT: cRZUnknown with an interlocked count (game vtable 0xda2fec; 6 slots, the same order as cRZUnknown).
class cRZUnknownMT : public cIGZUnknown {
public:
    static constexpr uint32_t kVTable = 0xda2fec;
    static const void *OwnVTable();

    cRZUnknownMT() : mRefCount(0) {} // 0x1b9078 (the vtable, a zero count)

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0x1b945c (id 1 -> this)
    uint32_t AddRef() override;                              // slot 1, 0x1b914d (interlocked +1, 0x1bdbad)
    uint32_t Release() override;                             // slot 2, 0x1b9517: delete at a count of 1 or below
    virtual ~cRZUnknownMT();                                 // slot 3, deleting destructor 0x1b912e; 0x1b90ab
    virtual uint32_t RemoveRef();                            // slot 4, 0x1b9544
    virtual uint32_t RefCount();                             // slot 5, folded 0x147a30 (+4)

    cRZUnknownMT(const cRZUnknownMT &) = delete;
    cRZUnknownMT &operator=(const cRZUnknownMT &) = delete;

    volatile uint32_t mRefCount; // +4
};
static_assert(sizeof(cRZUnknownMT) == 8, "cRZUnknownMT: vtable, count");

// cRZRefCountMT: cRZRefCount's interlocked counterpart (game vtable 0xda2fc0, 3 slots).
class cRZRefCountMT {
public:
    static constexpr uint32_t kVTable = 0xda2fc0;
    static const void *OwnVTable();

    cRZRefCountMT() : mRefCount(0) {} // 0x1b9042

    virtual ~cRZRefCountMT();     // slot 0, deleting destructor 0x1b90d1; the destructor 0x1b908f
    virtual uint32_t AddRef();    // slot 1, 0x1b914d (shared with cRZUnknownMT)
    virtual uint32_t Release();   // slot 2, 0x1b94c5: the interlocked decrement; delete at 0

    cRZRefCountMT(const cRZRefCountMT &) = delete;
    cRZRefCountMT &operator=(const cRZRefCountMT &) = delete;

    volatile uint32_t mRefCount; // +4
};
static_assert(sizeof(cRZRefCountMT) == 8, "cRZRefCountMT: vtable, count");

// The RVA hooks' entry points (docs/standalone-shape.md, step 6): `this` in ecx, then (deleting destructors only) the
// dummy edx and the stack argument; the others take `this` alone, the __thiscall ABI, so callers load no edx.
// Reached by the game's direct calls (derived constructors and destructors) and by the game's vtables of other classes
// that hold these slot bodies; each makes a qualified (non-virtual) call.
struct cRZUnknownAdapters {
    static cRZUnknown *__fastcall Construct(void *memory);                                               // 0x1b9052
    static void __fastcall Destruct(cRZUnknown *self);                                                   // 0x1b9096
    static cRZUnknown *__fastcall DeletingDestructor(cRZUnknown *self, void *edx, uint32_t flags);       // 0x1b90f0
    static uint32_t __fastcall Release(cRZUnknown *self);                                                // 0x1b94e9
};

struct cRZRefCountAdapters {
    static cRZRefCount *__fastcall Construct(void *memory);                                              // 0x1b9035
    static void __fastcall Destruct(cRZRefCount *self);                                                  // 0x1b9088
    static cRZRefCount *__fastcall DeletingDestructor(cRZRefCount *self, void *edx, uint32_t flags);     // 0x1b90b2
    static uint32_t __fastcall Release(cRZRefCount *self);                                               // 0x1b94af
};

struct cRZUnknownMTAdapters {
    static cRZUnknownMT *__fastcall Construct(void *memory);                                             // 0x1b9078
    static void __fastcall Destruct(cRZUnknownMT *self);                                                 // 0x1b90ab
    static cRZUnknownMT *__fastcall DeletingDestructor(cRZUnknownMT *self, void *edx, uint32_t flags);   // 0x1b912e
    static uint32_t __fastcall Release(cRZUnknownMT *self);                                              // 0x1b9517
    static uint32_t __fastcall RemoveRef(cRZUnknownMT *self);                                            // 0x1b9544
};

struct cRZRefCountMTAdapters {
    static cRZRefCountMT *__fastcall Construct(void *memory);                                            // 0x1b9042
    static void __fastcall Destruct(cRZRefCountMT *self);                                                // 0x1b908f
    static cRZRefCountMT *__fastcall DeletingDestructor(cRZRefCountMT *self, void *edx, uint32_t flags); // 0x1b90d1
    static uint32_t __fastcall Release(cRZRefCountMT *self);                                             // 0x1b94c5
};

// Our vtables under C names (the compiler's tables; the alternatenames are in the bodies' objects and in
// standalone/owned_statics.cpp).
extern "C" const OwnedVTable ts2_cRZUnknown_vftable;
extern "C" const OwnedVTable ts2_cRZRefCount_vftable;
extern "C" const OwnedVTable ts2_cRZUnknownMT_vftable;
extern "C" const OwnedVTable ts2_cRZRefCountMT_vftable;
inline const void *cRZUnknown::OwnVTable() { return &ts2_cRZUnknown_vftable; }
inline const void *cRZRefCount::OwnVTable() { return &ts2_cRZRefCount_vftable; }
inline const void *cRZUnknownMT::OwnVTable() { return &ts2_cRZUnknownMT_vftable; }
inline const void *cRZRefCountMT::OwnVTable() { return &ts2_cRZRefCountMT_vftable; }

// The names the standalone-shape code used while the hook-shaped structs held the global ones.
namespace rz {
using ::cRZRefCount;
using ::cRZRefCountMT;
using ::cRZUnknown;
using ::cRZUnknownMT;
using ::cRZUnknownMTAdapters;
} // namespace rz
