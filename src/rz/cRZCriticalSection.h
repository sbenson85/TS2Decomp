#pragma once
#include "game/owned.h"
#include "gz/cIGZCriticalSection.h"

#include <cstddef>
#include <cstdint>
#include <new>

struct _RTL_CRITICAL_SECTION;

// Recursive lock wrapping a Win32 critical section, kept in a separate heap block with a lock count.
// Implements cIGZCriticalSection (not a cIGZUnknown). RVAs are 1.18.0.187; the game's vtable is 0xda2708.
//
// A real class (lane 261201r): the compiler lays its vtable (`??_7cRZCriticalSection@@6B@`, ours in every build) and its
// constructor and destructor store it. The game's table and ours are a vtable pair to the differential tests
// (tests/vt_pairs.h); tools/matchcheck.py ties ours to 0xda2708 by the RTTI name. The game's RVAs are hooked to
// the constructor and destructor themselves (C names below) and to cRZCriticalSectionAdapters, which run these members
// on locks built with either table.
class cRZCriticalSection : public cIGZCriticalSection {
public:
    static constexpr uint32_t kVTable = 0xda2708; // the game's
    static const void *OwnVTable();               // ours: the word our constructor stores
    // Set by a static initialiser (0x1af60a) to kernel32's TryEnterCriticalSection, or null on
    // pre-NT4 Windows; TryLock falls back to a blocking lock when it's null. Owned: ts2_rva_10caea0 below.
    static constexpr uint32_t kTryEnterCriticalSection = 0x10caea0;
    using TryEnterFn = int(__stdcall *)(_RTL_CRITICAL_SECTION *);

    struct Block {
        unsigned char criticalSection[24]; // CRITICAL_SECTION
        int32_t lockCount;
    };

    cRZCriticalSection();           // 0x1af64e
    virtual ~cRZCriticalSection();  // 0x1af68a; the deleting destructor (slot 6) is 0x1af6a8
    cRZCriticalSection(const cRZCriticalSection &) = delete;
    cRZCriticalSection &operator=(const cRZCriticalSection &) = delete;

    // Construction on raw storage, for the hook-shaped holders not yet given real members: placement new and an
    // explicit destructor call (no vtable call, as the game's inline builders and destroyers).
    cRZCriticalSection *Construct() { return ::new (this) cRZCriticalSection(); }
    void Destruct() { this->cRZCriticalSection::~cRZCriticalSection(); }

    int32_t Release() override;                    // 0x1af6e2, slot 0: deletes this
    int32_t Lock() override;                       // 0x1af6ce, slot 1: returns the new count
    int32_t Unlock() override;                     // 0x1af715, slot 2: returns the new count
    int32_t TryLock() override;                    // 0x1af6f0, slot 3: 0 if busy, else the new count
    int32_t IsValid() override { return 1; }       // slot 4 (the game's: shared_vf_886f4, folded; not hooked)
    int32_t IsLocked() override;                   // 0x1af6c7, slot 5: the count

    Block *mBlock; // +4
};

static_assert(sizeof(cRZCriticalSection) == 8, "cRZCriticalSection layout");
static_assert(offsetof(cRZCriticalSection, mBlock) == 4, "cRZCriticalSection layout: the block after the vptr");
static_assert(sizeof(cRZCriticalSection::Block) == 0x1c, "cRZCriticalSection block layout");

// The constructor (0x1af64e: __thiscall, returns this) and the destructor (0x1af68a) as C names for their hook rows
// (`??0` / `??1`, cRZCriticalSection.size.cpp, /alternatename).
extern "C" const uint8_t cRZCriticalSection_Constructor;
extern "C" const uint8_t cRZCriticalSection_Destructor;

// The game's other cRZCriticalSection RVAs (src/hook/tables/cRZCriticalSection.cpp): `this` in ecx (a lock built with
// the game's table or ours), each running the member qualified, never through the lock's vtable.
struct cRZCriticalSectionAdapters {
    static cRZCriticalSection *__fastcall DeletingDestructor(cRZCriticalSection *self, void *, uint32_t flags); // 0x1af6a8
    static int32_t __fastcall Release(cRZCriticalSection *self);  // 0x1af6e2
    static int32_t __fastcall Lock(cRZCriticalSection *self);     // 0x1af6ce
    static int32_t __fastcall Unlock(cRZCriticalSection *self);   // 0x1af715
    static int32_t __fastcall TryLock(cRZCriticalSection *self);  // 0x1af6f0
    static int32_t __fastcall IsLocked(cRZCriticalSection *self); // 0x1af6c7
};

// The TryEnterCriticalSection pointer (docs/standalone-shape.md, "Owned statics"): the image's in the hooked game, set
// by the XC loader rz::TryEnterCriticalSectionLoader (src/rz/WinApiTables.h); standalone/owned_statics.cpp's otherwise.
TS2_OWNED_STATIC(cRZCriticalSection::TryEnterFn, 10caea0);

// Our vtable's address as a link-time constant: a name for `??_7cRZCriticalSection@@6B@` (cRZCriticalSection.size.cpp,
// /alternatename).
extern "C" const OwnedVTable ts2_cRZCriticalSection_vftable;
inline const void *cRZCriticalSection::OwnVTable() { return &ts2_cRZCriticalSection_vftable; }
