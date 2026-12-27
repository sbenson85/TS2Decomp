#pragma once
// cRZNameLookup: looks up the Internet address of a host's name, at once or on a thread of its own that sends the answer
// to a message target. The answers are kept for half an hour. The requests, the threads and the cache are one set for all
// objects of the class, under one lock (0x10f4ff8). Real polymorphic class (vtable 0xe5d8dc, 5 slots, 0x20 bytes).
// RVAs are 1.18.0.187.
#include "game/owned.h" // TS2_OWNED_STATIC
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <set>

class cRZNameLookup;
class cRZThread;

// A request waiting for a lookup thread, in the list at 0x10f4ff0 (0x38 bytes; list node is 0x40 bytes, torn down by
// 0x999001).
struct RZNameLookupEntry {
    cRZNameLookup *mOwner = nullptr; // +0x00 counted
    uint32_t mRequestId = 0;         // +0x04
    cRZString mName;       // +0x08..+0x27
    // +0x28, unused: set by Lookup (0x999103) and read by nobody.
    uint32_t mUnused28 = 0;
    cIGZMessageTarget2 *mCallback = nullptr; // +0x2c counted: gets the answer
    // +0x30 and +0x34, unused: set by Lookup (0x999103) and read by nobody.
    uint32_t mUnused30[2] = {0, 0xffffffff};
};
static_assert(sizeof(RZNameLookupEntry) == 0x38, "RZNameLookupEntry size");
static_assert(offsetof(RZNameLookupEntry, mOwner) == 0x00 && offsetof(RZNameLookupEntry, mRequestId) == 0x04 &&
                  offsetof(RZNameLookupEntry, mName) == 0x08 && offsetof(RZNameLookupEntry, mCallback) == 0x2c,
              "RZNameLookupEntry layout");

// An answer that is kept.
struct RZCachedAddress {
    uint32_t mAddress;  // network order
    uint32_t mLifetime; // seconds
    uint32_t mStored;   // seconds since 1970
};
struct RZHostNameLess {
    bool operator()(const cRZString &a, const cRZString &b) const { return a.mString < b.mString; }
};
using RZAddressCache = std::map<cRZString, RZCachedAddress, RZHostNameLess>; // by lower-case name
static_assert(sizeof(RZCachedAddress) == 12 && sizeof(RZAddressCache) == 8, "RZAddressCache layout");

class cRZNameLookup {
public:
    static constexpr uint32_t kVTable = 0xe5d8dc;
    static constexpr uint32_t kQueueRva = 0x10f4ff0;
    static constexpr uint32_t kLockRva = 0x10f4ff8;

    cRZNameLookup();          // 0x998f2c
    virtual ~cRZNameLookup(); // 0x998fc0; deleting dtor slot 0 is 0x99902a

    cRZNameLookup(const cRZNameLookup &) = delete;
    cRZNameLookup &operator=(const cRZNameLookup &) = delete;

    virtual bool Init();        // slot 1: folded shared_vf_98f811 (not hooked)
    virtual bool Shutdown();    // slot 2: 0x9995a8
    virtual uint32_t AddRef();  // slot 3: folded 0x145260 (verified, not hooked)
    virtual uint32_t Release(); // slot 4: folded shared_vf_97c532 (not hooked)

    enum Answer : uint32_t { kNotFound = 0, kFound = 1, kPending = 2 };

    // 0x999103: the address (network order) of a host given by its name or in numbers. When it takes asking the system and
    // there is a target, that is left to a lookup thread: the answer is kPending, and the target gets a message. The
    // request's number goes to *requestId, for CancelRequest. `requestId` and `address` may be null.
    uint32_t Lookup(const cRZString *name, uint32_t *requestId, cIGZMessageTarget2 *target, uint32_t *address);
    uint32_t Lookup(const char *name, uint32_t *requestId, cIGZMessageTarget2 *target, uint32_t *address); // 0x99930f
    // Void 1: nothing of use, data 2: the address, 0 when there is none, void 3: the name (cRZString).
    static constexpr uint32_t kMessageAnswer = 0x43544312;

    // 0x999049 (__cdecl): keeps an answer for `lifetime` seconds, half an hour when that is 0. `name` is made lower case.
    // Always true.
    static bool __cdecl CacheAddress(cRZString *name, uint32_t address, uint32_t lifetime);
    // 0x999449 (__cdecl, under the lock): the answer kept for that name, unless its time is over (it is dropped then).
    static bool __cdecl FindCachedAddress(const cRZString *name, RZCachedAddress *out);

    // 0x9995cc (__cdecl, under the lock): has a thread look at the queue: a suspended one, or else a new one while there are
    // fewer than kMaxThreads.
    static void __cdecl WakeThread();
    // 0x999678: a lookup thread. `index`: its number, a uint32_t from the heap, which it deletes.
    static uint32_t __stdcall RunThread(void *index);
    static constexpr uint32_t kMaxThreads = 3;

    // Global lookup-queue cancellation helpers (cdecl).
    static bool __cdecl CancelRequest(uint32_t requestId);                    // 0x9994e7
    static uint32_t __cdecl CancelRequests(std::set<uint32_t> *requestIds);   // 0x999556

    bool mInitialized; // +0x04
    uint32_t mRefCount; // +0x08
    // +0x0c, unused: zeroed by the constructor (0x998f2c), never read.
    uint32_t mUnused0C;
    // +0x10, unused: 10 from the constructor (0x998f2c), never read.
    uint32_t mUnused10;
    // +0x14, unused: 1800 from the constructor (0x998f2c), never read.
    uint32_t mUnused14;
    std::set<uint32_t> mPendingRequests; // +0x18
};
static_assert(sizeof(cRZNameLookup) == 0x20, "cRZNameLookup size");
static_assert(offsetof(cRZNameLookup, mInitialized) == 0x04 && offsetof(cRZNameLookup, mRefCount) == 0x08 &&
                  offsetof(cRZNameLookup, mUnused0C) == 0x0c &&
                  offsetof(cRZNameLookup, mUnused10) == 0x10 &&
                  offsetof(cRZNameLookup, mUnused14) == 0x14 &&
                  offsetof(cRZNameLookup, mPendingRequests) == 0x18,
              "cRZNameLookup layout");

TS2_OWNED_STATIC(std::list<RZNameLookupEntry>, 10f4ff0);
TS2_OWNED_STATIC(cRZCriticalSection, 10f4ff8);
TS2_OWNED_STATIC(cRZThread *, 10f4fd0)[cRZNameLookup::kMaxThreads]; // the lookup threads
TS2_OWNED_STATIC(bool, 10f4fdc)[cRZNameLookup::kMaxThreads];        // which of them are suspended
TS2_OWNED_STATIC(bool, 10f4fe0)[cRZNameLookup::kMaxThreads];        // which of them are to end
TS2_OWNED_STATIC(uint32_t, 10f4fe4);                                // the last request's number
TS2_OWNED_STATIC(RZAddressCache, 10f4fe8);

struct cRZNameLookupAdapters {
    static cRZNameLookup *__fastcall Construct(void *memory, void *edx);                         // 0x998f2c
    static void __fastcall Destruct(cRZNameLookup *self, void *edx);                             // 0x998fc0
    static cRZNameLookup *__fastcall DeletingDestructor(cRZNameLookup *self, void *edx,
                                                        uint32_t flags);                         // 0x99902a
    static bool __fastcall Shutdown(cRZNameLookup *self, void *edx);                             // 0x9995a8
};
