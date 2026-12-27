#include "rz/StaticGetters.h"

#include "game/owned.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/Singleton_20ddfb.h"
#include "gz/cIGZFrameWork.h"
#include "world/cWorldDB.h" // nTSWorld::cIWorldDB

#include <intrin.h>

#include <cstdlib>
#include <new>
#include "ifaces/cIGZCOMDirector.h"

// The caches (owned statics).
TS2_OWNED_STATIC(void *, 10cc298);
TS2_OWNED_STATIC(void *, 10cc2b0);

// Library functions of the thread-safe statics protocol (our toolchain's copies, as the original
// code uses its own). The guard is a plain int.
extern "C" void __cdecl _Init_thread_header(int *target);
extern "C" void __cdecl _Init_thread_footer(int *target);

int (*gRegisterExitHandler)(void (*)()) = &atexit;

namespace {
constexpr size_t kListNodeSize = 0x14;
}

HashNodeList *HashNodeList::Construct(uint32_t /*unused*/)
{
    // 0x1aa5b3: clear, allocate the 0x14-byte sentinel and link it to itself.
    mHead = nullptr;
    mSize = 0;
    auto **node = static_cast<void **>(::operator new(0x14));
    node[0] = node;
    node[1] = node;
    mHead = node;
    return this;
}

cIGZCOM *GZCOM()
{
    // 0x1ae18d: the original calls 0x14491b, then tail-jumps to slot 12 with the object in ecx.
    return GetCOMDirector()->GZCOM();
}

void FreeListNodes(void * /*list*/, void *head)
{
    // 0x1adf40. The sentinel's predecessor link is cleared first (its next pointer, so the walk
    // below stops at the sentinel); the nodes after the sentinel are then freed in order.
    auto **node = static_cast<void **>(head);
    auto **prev = static_cast<void **>(node[1]);
    prev[0] = nullptr;
    void *next = node[0];
    while (next) {
        void *after = *static_cast<void **>(next);
        ::operator delete(next, kListNodeSize);
        next = after;
    }
}

void HashNodeList::Destruct()
{
    // 0x1ae301: the chain, then the sentinel itself (the head pointer is left as it was).
    FreeListNodes(this, mHead);
    ::operator delete(mHead, kListNodeSize);
}

// GetCOMDirector (0x14491b) and DestroyCOMDirector are in RZCOMDllDirector.size.cpp (lane EO: the root director is
// rz::cGZCOMDirector, built in place).

namespace {
// The framework's GetSystemService ids for the world database (the last push is the first argument).
constexpr uint32_t kWorldIdFirst = 0x4a037ee3;
constexpr uint32_t kWorldIdSecond = 0x49ff7d6f;
} // namespace

ScopedRef *__fastcall AcquireWorldDBRef(ScopedRef *holder)
{
    holder->mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kWorldIdFirst, kWorldIdSecond, &holder->mObject);
    return holder;
}

void *GetWorldDB()
{
    void **const cache = &ts2_rva_10cc298;
    if (*cache == nullptr) {
        ScopedRef ref;
        *cache = AcquireWorldDBRef(&ref)->mObject;
        ref.ReleaseObject();
    }
    return *cache;
}

void *GetWallPartitions()
{
    void **const cache = &ts2_rva_10cc2b0;
    if (*cache == nullptr) {
        // slot 39, no arguments (the call pops nothing, 0x20dea9)
        *cache = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB())->GetPartitions();
    }
    return *cache;
}
