#pragma once
// cRZLock (lane FD; a real class since lane 261201r): the framework's scope lock. Eight bytes, the vtable word (the
// game's 0xd9b644, one slot: the deleting destructor 0x142248) and the lock it holds; built on the stack around a
// critical section. The constructor (0x1d8af0, 27 bytes, ret 4) stores the lock and locks it; the destructor unlocks
// it. The persist system's (cTSPersistSystem.cpp) and the speculative loader's (cTSPersistSpeculativeLoader.cpp) scope
// locks are this class.
//
// Our objects carry our compiler's table (OwnVTable(); a vtable pair with 0xd9b644, tests/vt_pairs.cpp). The
// constructor and the deleting destructor are hooked through cRZLockAdapters (src/hook/tables/cRZLock.cpp).
#include "gz/cIGZCriticalSection.h"
#include "game/owned.h"

#include <cstddef>
#include <cstdint>

class cRZLock {
public:
    static constexpr uint32_t kVTable = 0xd9b644;
    static const void *OwnVTable();

    explicit cRZLock(cIGZCriticalSection *lock) : mLock(lock) { mLock->Lock(); }
    // Slot 0 (the deleting destructor, 0x142248). noexcept(false): the image's destructor has no terminate frame around
    // the Unlock call (docs/standalone-shape/conversions-activeanim-resources.md).
    virtual ~cRZLock() noexcept(false) { mLock->Unlock(); }
    cRZLock(const cRZLock &) = delete;
    cRZLock &operator=(const cRZLock &) = delete;

    cIGZCriticalSection *mLock; // +4
};
static_assert(sizeof(cRZLock) == 8, "layout: the size 0x142248 frees");
static_assert(offsetof(cRZLock, mLock) == 4, "layout: the lock");

// The game's two RVAs (src/hook/tables/cRZLock.cpp): the constructor on caller memory and the deleting destructor.
struct cRZLockAdapters {
    static cRZLock *__fastcall Construct(cRZLock *self, void *, cIGZCriticalSection *lock);  // 0x1d8af0 (ret 4)
    static cRZLock *__fastcall DeletingDestructor(cRZLock *self, void *, uint32_t flags);    // 0x142248 (ret 4)
};

extern "C" const OwnedVTable ts2_cRZLock_vftable;
inline const void *cRZLock::OwnVTable() { return &ts2_cRZLock_vftable; }
