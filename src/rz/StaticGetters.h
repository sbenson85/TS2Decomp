#pragma once
#include "game/owned.h"
#include "gz/cIGZCOM.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// The director singleton chain behind 0x1ae18d (RVAs are 1.18.0.187).
//
//   0x1ae18d  GZCOM: GetCOMDirector(), then the director's GZCOM (cIGZCOMDirector slot 12)
//   0x14491b  GetCOMDirector: the function-local static at 0x10c9390, constructed once under the
//             thread-safe statics protocol (guard 0x10c93f4, TLS index 0x10df814)
//   0x144897  rz::cGZCOMDirector's constructor (rz/RZCOMDllDirectorShape.h, as the director class itself)
//   0x1adffa  rz::cRZCOMDllDirector's constructor (its string at +0x10, the class map at +0x44)
//   0x1aa5b3  HashNodeList::Construct: the list sentinel of that class map
//
// Not reimplemented: 0x1457d0 (4 bytes, folded into 85 classes, so it cannot be hooked). It is
// the framework-pointer getter, slot 12 of cGZCOMDirector (returns the field at +0x30). The
// constructor reads that field inline, and 0x1ae18d reaches it through the vtable.

// The list part of the id set (object offsets +4 and +8): the sentinel node, self-linked, and the
// element count (0 for a fresh set).
struct HashNodeList {
    void *mHead;
    uint32_t mSize;

    // 0x1aa5b3 (__thiscall, one stack argument that is ignored, ret 4). Returns this.
    HashNodeList *Construct(uint32_t unused);

    // 0x1ae301 (__thiscall, no arguments): frees the chain (FreeListNodes), then the sentinel. The
    // head pointer is left as it was (dangling), as the original leaves it.
    void Destruct();
};

// 0x1adf40 (__cdecl, two arguments; the first is not used): frees the nodes after the sentinel
// `head`. The sentinel's link to its predecessor is cleared first, so a sentinel-only list frees
// nothing.
void FreeListNodes(void *list, void *head);

static_assert(offsetof(HashNodeList, mSize) == 4, "HashNodeList layout");

// The id set (0x20 bytes at object offset 0x44): the layout of an unordered_set<uint32_t> with 8
// buckets, max load factor 1.0.
struct HashIdSet {
    float mMaxLoad;      // +0
    HashNodeList mList;  // +4: sentinel head and size
    void **mFirst;       // +0xc: bucket vector (16 entries, all the sentinel)
    void **mLast;        // +0x10
    void **mEnd;         // +0x14
    uint32_t mMask;      // +0x18: 7
    uint32_t mMaxIndex;  // +0x1c: 8
};

static_assert(sizeof(HashIdSet) == 0x20, "HashIdSet layout");

// The static and its init guard as owned statics (game/owned.h): the image's objects in the hooked game, owned_statics.cpp's
// otherwise (the storage is the 0x64 bytes of rz::cGZCOMDirector, built in place by GetCOMDirector).
struct alignas(4) COMDirectorStorage {
    uint8_t bytes[0x64];
};
TS2_OWNED_STATIC(COMDirectorStorage, 10c9390);
TS2_OWNED_STATIC(int, 10c93f4);

namespace rz {
class cGZCOMDirector;
}

// 0x14491b (__cdecl, no arguments): returns the director at 0x10c9390 (rz::cGZCOMDirector, rz/RZCOMDllDirectorShape.h),
// constructing it on first use under the thread-safe statics protocol.
rz::cGZCOMDirector *GetCOMDirector();

// 0x1ae18d (__cdecl, no arguments): the COM registry (cIGZCOM, the cGZCOM embedded in the framework): GetCOMDirector()'s
// GZCOM (cIGZCOMDirector slot 12, through the vtable as the original's tail jump does; the director's +0x30).
cIGZCOM *GZCOM();

// The exit handler of the static: destroys the director at 0x10c9390 (the original registers
// 0xd8e6e0, which loads the address and jumps to the destructor body 0x1ae048).
void DestroyCOMDirector();

// How GetCOMDirector registers DestroyCOMDirector. atexit by default; the tests replace it to record
// the registration instead of running it at exit.
extern int (*gRegisterExitHandler)(void (*)());

// The world's cached getters (lane 261113b). Plain caches in game globals, filled on first use from the service object
// (RZFramework 0x1427b5, slot 5) the way rz/StaticGetters2.h's are.
struct ScopedRef;

// 0x20dd6f (__thiscall, no arguments, ret 0): the holder cleared, then the service's slot 5 asked for the world database
// (ids 0x4a037ee3, 0x49ff7d6f, out the holder); nothing asked without a service. Returns the holder.
ScopedRef *__fastcall AcquireWorldDBRef(ScopedRef *holder);

// 0x20e0b2 (__cdecl): the world database (nTSWorld::cIWorldDB) cached at 0x10cc298; when the cache is null, acquired
// through 0x20dd6f, stored, and the holder released (ScopedRef::ReleaseObject 0x1cbd79: the cache keeps no count).
void *GetWorldDB();

// 0x20de97 (__cdecl): the wall partitions (cPartitionManager's service) cached at 0x10cc2b0; when null, the world
// database's slot 39 (no arguments), stored (null too). The world database is not checked for null.
void *GetWallPartitions();
