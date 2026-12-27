#pragma once
#include <cstdint>

#include "rz/cRZRefCount.h"

// The words of a reference-counting base (rz/cRZRefCount.h) inside a hand-built (hook-shaped) class that stores its own
// game vtable over them: the vtable word and the count at +4. Construct, Destruct and Release call the base's hooked
// constructor, destructor and Release (the adapters at the original's RVAs, as the original's callers do), which run the
// real class's bodies by qualified calls, since the vtable word is the derived class's game table and a virtual call
// would go through it (Release's own `delete this` does go through it, as the original's: the derived class's deleting
// destructor).
// Construct stores the base's vtable and a zero count (the derived constructor then stores its own vtable), Destruct
// the base's vtable.
//
// This is scaffolding for derived classes that are not real yet, kept apart from rz/RZFrameworkHelpers.h so that only
// those classes include it: a derived class that becomes real derives from the base itself and drops its include.
template <typename Base, typename Adapters> struct RZRefCountedLayout {
    const void *mVTable;
    uint32_t mRefCount;

    RZRefCountedLayout *Construct()
    {
        Adapters::Construct(this);
        return this;
    }
    void Destruct() { Adapters::Destruct(Object()); }
    uint32_t Release() { return Adapters::Release(Object()); }
    Base *Object() { return reinterpret_cast<Base *>(this); }
};
using RZUnknownLayout = RZRefCountedLayout<cRZUnknown, cRZUnknownAdapters>;          // 0xda2fd0; constructor 0x1b9052
using RZRefCountLayout = RZRefCountedLayout<cRZRefCount, cRZRefCountAdapters>;       // 0xda2fa8; constructor 0x1b9035
using RZUnknownMTLayout = RZRefCountedLayout<cRZUnknownMT, cRZUnknownMTAdapters>;    // 0xda2fec; constructor 0x1b9078
using RZRefCountMTLayout = RZRefCountedLayout<cRZRefCountMT, cRZRefCountMTAdapters>; // 0xda2fc0; constructor 0x1b9042
static_assert(sizeof(RZUnknownLayout) == sizeof(cRZUnknown), "the words of cRZUnknown");
