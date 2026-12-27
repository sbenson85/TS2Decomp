#pragma once
// The world of cRZNameLookup's requests, for its own tests (rz_name_lookup_requests.cpp) and those of the HTTP worker, which
// asks it (rz_http_worker.cpp): the state all objects of the class share (one set in the image, which both sides use),
// Winsock's lookups and the clock.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>

#include "gz_www_system_fakes.h"

#include "rz/cRZCriticalSection.h"
#include "rz/cRZNameLookup.h"

#include <ctime>
#include <cstring>
#include <functional>
#include <iterator>
#include <new>
#include <string>
#include <utility>

namespace wwwfx {

// A function in one of the image's import slots, which both sides call through.
class ImportFake {
public:
    ImportFake(uint32_t slot, const void *function) : mSlot(GameAddress<const void *>(slot)), mBefore(*mSlot) { *mSlot = function; }
    ~ImportFake() { *mSlot = mBefore; }
    ImportFake(const ImportFake &) = delete;
    ImportFake &operator=(const ImportFake &) = delete;

private:
    const void **mSlot;
    const void *mBefore;
};
template <class Fn> const void *Code(Fn *function) { return reinterpret_cast<const void *>(function); }

// cRZCriticalSection's Lock and Unlock (0x1af6ce, 0x1af715) on both sides. They count as the real ones. When the lock that
// is watched is given up, and what it guards has changed, that is written down: it is what other threads find then. A
// thread that has it already and takes it again does nothing to them (the call at 0x99971d does, ours not).
struct LoggedLocks {
    static inline const cRZCriticalSection *watched = nullptr;
    static inline std::function<std::string()> guarded;
    static inline std::string known;            // to the other threads
    static inline std::function<void()> others; // what they do then

    static void Watch(const cRZCriticalSection *lock, std::function<std::string()> state)
    {
        const difftest::NotCounted bookkeeping;
        watched = lock;
        guarded = std::move(state);
        known = guarded();
    }
    static int Held() { return watched != nullptr ? watched->mBlock->lockCount : 0; }

    static int32_t __fastcall Lock(cRZCriticalSection *lock) { return ++lock->mBlock->lockCount; }
    static int32_t __fastcall Unlock(cRZCriticalSection *lock)
    {
        if (lock == watched && Held() == 1 && gSide != nullptr) {
            const difftest::NotCounted bookkeeping;
            if (const std::string now = guarded(); now != known) {
                gSide->Log("unlocked: %s", (known = now).c_str());
                if (others) others();
            }
        }
        return --lock->mBlock->lockCount;
    }
    shape::StandIn lock{0x1af6ce, shape::OurVirtualBody<cRZCriticalSection>(&cRZCriticalSection::Lock), &Lock};
    shape::StandIn unlock{0x1af715, shape::OurVirtualBody<cRZCriticalSection>(&cRZCriticalSection::Unlock), &Unlock};
    LoggedLocks() = default;
    ~LoggedLocks() { watched = nullptr; }
    LoggedLocks(const LoggedLocks &) = delete;
    LoggedLocks &operator=(const LoggedLocks &) = delete;
};

// The clock stands still but for what the tests' fakes add to it.
struct StillClock {
    static constexpr uint32_t kStart = 1700000000;
    static inline uint32_t now = kStart;
    static __time64_t __cdecl Time(__time64_t *out)
    {
        if (out != nullptr) *out = now;
        return now;
    }
    shape::StandIn time{0x82fbf6, &::_time64, &Time};
    StillClock() { now = kStart; }
};

// The names the system knows.
struct KnownHost {
    const char *name;
    uint32_t address; // network order
};
inline constexpr KnownHost kKnownHosts[] = {
    {"www.sims.example", 0x0100000a}, {"WWW.Sims.example", 0x0100000a}, {"other.example", 0x0200000a}, {"zero.example", 0},
};
inline hostent *WSAAPI StandHostByName(const char *name)
{
    const difftest::NotCounted bookkeeping;
    gSide->Log("gethostbyname '%s', locked %d", name, LoggedLocks::Held());
    static uint32_t address;
    static char *addresses[] = {reinterpret_cast<char *>(&address), nullptr};
    static hostent found{};
    for (const KnownHost &host : kKnownHosts) {
        if (std::strcmp(host.name, name) != 0) continue;
        address = host.address;
        found.h_addrtype = AF_INET;
        found.h_length = sizeof address;
        found.h_addr_list = addresses;
        return &found;
    }
    return nullptr;
}
inline int WSAAPI StandLastSocketError() { return WSAHOST_NOT_FOUND; }

// Winsock's reading of a dotted address needs no start-up and no network: the real one.
struct LookupImports {
    ImportFake toAddress{0xd9a6b4, Code(&::inet_addr)};
    ImportFake byName{0xd9a6a8, Code(&StandHostByName)};
    ImportFake lastError{0xd9a6a0, Code(&StandLastSocketError)};
};

// The threads, flags, last number, cache, queue and lock (0x10f4fd0 ... 0x10f4fff), empty.
class LookupState {
public:
    LookupState()
    {
        std::memcpy(mBefore, Bytes(), sizeof mBefore);
        std::memset(Bytes(), 0, sizeof mBefore);
        ::new (&ts2_rva_10f4fe8) RZAddressCache;
        ::new (&ts2_rva_10f4ff0) std::list<RZNameLookupEntry>;
        ::new (&ts2_rva_10f4ff8) cRZCriticalSection;
        LoggedLocks::Watch(&ts2_rva_10f4ff8, [] {
            std::string text = std::to_string(ts2_rva_10f4ff0.size()) + " waiting, " + std::to_string(ts2_rva_10f4fe8.size()) + " cached";
            for (uint32_t i = 0; i < cRZNameLookup::kMaxThreads; ++i) {
                text += ts2_rva_10f4fd0[i] == nullptr ? ", none" : ts2_rva_10f4fdc[i] ? ", suspended" : ", at work";
            }
            return text;
        });
    }
    ~LookupState()
    {
        Reset();
        if (LoggedLocks::watched == &ts2_rva_10f4ff8) LoggedLocks::watched = nullptr;
        ts2_rva_10f4fe8.~map();
        ts2_rva_10f4ff0.~list();
        ts2_rva_10f4ff8.~cRZCriticalSection();
        std::memcpy(Bytes(), mBefore, sizeof mBefore);
    }
    LookupState(const LookupState &) = delete;
    LookupState &operator=(const LookupState &) = delete;

    void Reset()
    {
        for (uint32_t i = 0; i < cRZNameLookup::kMaxThreads; ++i) {
            delete std::exchange(ts2_rva_10f4fd0[i], nullptr);
            ts2_rva_10f4fdc[i] = ts2_rva_10f4fe0[i] = false;
        }
        ts2_rva_10f4fe4 = 0;
        ts2_rva_10f4fe8.clear();
        ts2_rva_10f4ff0.clear();
        if (LoggedLocks::watched == &ts2_rva_10f4ff8) LoggedLocks::known = LoggedLocks::guarded();
    }
    void Dump(Side &side) const
    {
        for (uint32_t i = 0; i < cRZNameLookup::kMaxThreads; ++i) {
            side.Log("lookup thread %u: %d suspended %d stop %d", i, ts2_rva_10f4fd0[i] != nullptr, ts2_rva_10f4fdc[i], ts2_rva_10f4fe0[i]);
        }
        side.Log("last request %u, %u cached, %u waiting, locked %d", ts2_rva_10f4fe4, static_cast<uint32_t>(ts2_rva_10f4fe8.size()),
                 static_cast<uint32_t>(ts2_rva_10f4ff0.size()), ts2_rva_10f4ff8.mBlock->lockCount);
        for (const auto &[name, cached] : ts2_rva_10f4fe8) {
            side.Text("cached", name);
            side.Log("  %08x for %u since %u", cached.mAddress, cached.mLifetime, cached.mStored);
        }
        for (const RZNameLookupEntry &request : ts2_rva_10f4ff0) {
            side.Text("waiting", request.mName);
            side.Log("  %u owner %d target %d, %u %u %u", request.mRequestId, request.mOwner != nullptr, request.mCallback != nullptr,
                     request.mUnused28, request.mUnused30[0], request.mUnused30[1]);
        }
    }

private:
    static uint8_t *Bytes() { return GameAddress<uint8_t>(0x10f4fd0); }
    uint8_t mBefore[0x30];
};

} // namespace wwwfx
