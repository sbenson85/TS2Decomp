// cRZNameLookup's requests: Lookup, the cache of answers and the lookup threads (tests/rz_name_lookup.cpp has the object and
// the cancelling), with cRZThread::SuspendCurrent. No thread starts: RunThread is called here, and what another thread
// would do while it sleeps is done by the fake SuspendThread. Winsock and the clock: rz_name_lookup_fakes.h.
#include "rz_name_lookup_fakes.h"

#include "fuzz_helpers.h"
#include "ts_services_fixture.h"

#include "rz/cRZMessage2Standard.h"

#include <functional>
#include <string>
#include <vector>

namespace {

using namespace wwwfx;

// A lookup thread that is suspended somewhere: what Resume does is cRZThread's own business.
class LoggedThread : public cRZThread {
public:
    uint32_t Resume() override
    {
        gSide->Log("thread.Resume, suspended %d%d%d, %u waiting", ts2_rva_10f4fdc[0], ts2_rva_10f4fdc[1], ts2_rva_10f4fdc[2],
                   static_cast<uint32_t>(ts2_rva_10f4ff0.size()));
        return 1;
    }
};
static_assert(sizeof(LoggedThread) == sizeof(cRZThread));

// Who asks: by then the lookup is held as well.
class AskingTarget : public FakeTarget {
public:
    explicit AskingTarget(const cRZNameLookup &lookup) : mLookup(lookup) {}
    uint32_t AddRef() override
    {
        gSide->Log("lookup refs %u, %u waiting", mLookup.mRefCount, static_cast<uint32_t>(ts2_rva_10f4ff0.size()));
        return FakeTarget::AddRef();
    }
    const cRZNameLookup &mLookup;
};

// The answers a lookup thread sends.
class AnswerTarget : public FakeTarget {
public:
    using FakeTarget::FakeTarget;
    void Received(cIGZMessage2Standard *message) override
    {
        gSide->Log("answer %08x, void 1 as given to the thread %d", message->GetData2(), message->GetVoid1() == mThreadData);
        gSide->Text("name", *static_cast<const cRZString *>(message->GetVoid3()));
        gSide->Log("lookup refs %u", mLookup->mRefCount);
        ++answers;
    }
    uint32_t Release() override
    {
        gSide->Log("lookup refs %u", mLookup->mRefCount);
        return FakeTarget::Release();
    }
    const void *mThreadData = nullptr;
    const cRZNameLookup *mLookup = nullptr;
    static inline uint32_t answers = 0;
};

// The data handed to the threads that were started; the threads would free it.
void FreeThreadData(Side &side)
{
    for (const auto &[routine, data] : gStarted) {
        if (routine != 0x999678) continue;
        side.Log("thread number %u", *static_cast<uint32_t *>(data));
        delete static_cast<uint32_t *>(data);
    }
    gStarted.clear();
}

struct SideLookup {
    Side &side;
    cRZNameLookup lookup;
    explicit SideLookup(Side &on) : side(on) { lookup.mRefCount = 1000; }
    uint32_t Lookup(const cRZString *name, uint32_t *id, cIGZMessageTarget2 *target, uint32_t *address)
    {
        return side.Code<uint32_t(__thiscall *)(cRZNameLookup *, const cRZString *, uint32_t *, cIGZMessageTarget2 *, uint32_t *)>(
            0x999103)(&lookup, name, id, target, address);
    }
};

const char *const kNames[] = {"www.sims.example", "WWW.Sims.example", "other.example", "unknown.example", "zero.example",
                              "10.0.0.7", "0.0.0.0", "7", "", "255.255.255.255"};

} // namespace

DIFF_TEST(NameLookup_Lookup, 0x999103)
{
    const NoThreads threads;
    const LoggedLocks locks;
    const LookupImports imports;
    const StillClock clock;
    LookupState state;
    uint32_t pending = 0, cached = 0, unknown = 0;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        const std::string log = Compare(ctx, "lookups, seed " + std::to_string(seed), [&](Side &side) {
            Rng rng(seed);
            StillClock::now = StillClock::kStart;
            gStarted.clear();
            ts2_rva_10f4fe4 = 100;
            {
                SideLookup made(side);
                AskingTarget target(made.lookup);
                for (int step = 0; step < 12; ++step) {
                    const cRZString name(Pick(rng, kNames));
                    uint32_t id = 0xdddddddd, address = 0xcccccccc;
                    const bool withId = Below(rng, 4) != 0, withTarget = Below(rng, 3) == 0, withAddress = Below(rng, 5) != 0;
                    side.Text("look up", name);
                    const uint32_t answer = made.Lookup(&name, withId ? &id : nullptr, withTarget ? &target : nullptr,
                                                        withAddress ? &address : nullptr);
                    side.Log("answer %u id %u address %08x refs %u", answer, id, address, made.lookup.mRefCount);
                    // After half an hour an answer is asked for again.
                    if (Below(rng, 3) == 0) StillClock::now += Pick(rng, {1u, 1799u, 1800u, 1801u});
                    // A thread went to sleep.
                    const uint32_t i = Below(rng, cRZNameLookup::kMaxThreads);
                    if (ts2_rva_10f4fd0[i] != nullptr && Below(rng, 2) == 0) {
                        delete ts2_rva_10f4fd0[i];
                        ts2_rva_10f4fd0[i] = new LoggedThread;
                        ts2_rva_10f4fdc[i] = true;
                    }
                    state.Dump(side);
                }
                FreeThreadData(side);
                state.Reset();
            }
        });
        pending += log.find("answer 2 ") != std::string::npos;
        cached += log.find("answer 1 ") != std::string::npos;
        unknown += log.find("answer 0 ") != std::string::npos;
    }
    fuzz::RequireOccurred(ctx, "a request left to a thread", pending, 50);
    fuzz::RequireOccurred(ctx, "a host found", cached, 50);
    fuzz::RequireOccurred(ctx, "a host nobody knows", unknown, 50);
}

DIFF_TEST(NameLookup_Cache, 0x999049)
{
    const LoggedLocks locks;
    const StillClock clock;
    LookupState state;
    uint32_t found = 0, missed = 0;
    for (const uint32_t seed : fuzz::Seeds(300)) {
        const std::string log = Compare(ctx, "cache, seed " + std::to_string(seed), [&](Side &side) {
            Rng rng(seed);
            StillClock::now = StillClock::kStart;
            for (int step = 0; step < 20; ++step) {
                cRZString name(Pick(rng, {"a.example", "A.Example", "b.example", "c.a name that does not fit inside.example", ""}));
                if (Below(rng, 2) == 0) {
                    const uint32_t lifetime = Pick(rng, {0u, 1u, 50u, 1800u});
                    side.Log("kept %d", side.Code<bool(__cdecl *)(cRZString *, uint32_t, uint32_t)>(0x999049)(&name, rng(), lifetime));
                } else {
                    RZCachedAddress out{1, 2, 3};
                    side.Log("found %d", side.Code<bool(__cdecl *)(const cRZString *, RZCachedAddress *)>(0x999449)(&name, &out));
                    side.Log("%08x %u %u", out.mAddress, out.mLifetime, out.mStored);
                }
                side.Text("name", name); // made lower case, or left alone
                StillClock::now += Pick(rng, {0u, 0u, 1u, 49u, 50u, 1799u});
            }
            state.Dump(side);
            state.Reset();
        });
        found += log.find("found 1") != std::string::npos;
        missed += log.find("found 0") != std::string::npos;
    }
    fuzz::RequireOccurred(ctx, "an answer that was kept", found, 50);
    fuzz::RequireOccurred(ctx, "an answer that is not there", missed, 50);
}

// Every combination of no thread, a thread at work and one that sleeps.
DIFF_TEST(NameLookup_WakeThread, 0x9995cc)
{
    const NoThreads threads;
    LookupState state;
    for (int combination = 0; combination < 64; ++combination) {
        Compare(ctx, "wake, combination " + std::to_string(combination), [&](Side &side) {
            gStarted.clear();
            for (uint32_t i = 0; i < cRZNameLookup::kMaxThreads; ++i) {
                const int what = combination >> (2 * i) & 3; // 3: the flag alone, of a thread that ended
                if (what == 1 || what == 2) ts2_rva_10f4fd0[i] = new LoggedThread;
                ts2_rva_10f4fdc[i] = what >= 2;
            }
            side.Code<void(__cdecl *)()>(0x9995cc)();
            state.Dump(side);
            FreeThreadData(side);
            state.Reset();
        });
    }
}

namespace {

// What happens to the thread under test while it is suspended.
std::function<void()> gWhileSuspended;

HANDLE WINAPI StandCurrentThread() { return reinterpret_cast<HANDLE>(0x1234); }
DWORD WINAPI StandSuspend(HANDLE thread)
{
    const difftest::NotCounted bookkeeping;
    gSide->Log("SuspendThread(%p), locked %d", thread, LoggedLocks::Held());
    if (gWhileSuspended) gWhileSuspended();
    return 7;
}

struct ThreadImports {
    ImportFake current{0xd9a190, Code(&StandCurrentThread)};
    ImportFake suspend{0xd9a1a4, Code(&StandSuspend)};
};

} // namespace

DIFF_TEST(Thread_SuspendCurrent, 0x1b9fc4)
{
    const ThreadImports imports;
    gWhileSuspended = nullptr;
    Compare(ctx, "suspend this thread",
            [&](Side &side) { side.Log("%u", side.Code<uint32_t(__cdecl *)()>(0x1b9fc4)()); });
}

DIFF_TEST(NameLookup_RunThread, 0x999678)
{
    const LookupImports lookupImports;
    const ThreadImports threadImports;
    const LoggedLocks locks;
    const StillClock clock;
    const svcfx::AllocatorScope allocator; // the messages
    LookupState state;
    uint32_t slept = 0, ended = 0;
    AnswerTarget::answers = 0;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        const std::string log = Compare(ctx, "lookup thread, seed " + std::to_string(seed), [&](Side &side) {
            Rng rng(seed);
            StillClock::now = StillClock::kStart;
            {
                SideLookup made(side);
                AnswerTarget target;
                const uint32_t index = Below(rng, cRZNameLookup::kMaxThreads);
                const uint32_t others = Below(rng, 4); // bits: which other threads there are
                for (uint32_t i = 0, bit = 1; i < cRZNameLookup::kMaxThreads; ++i) {
                    if (i == index || (others & bit) != 0) ts2_rva_10f4fd0[i] = new cRZThread;
                    if (i != index) bit *= 2;
                }
                const auto request = [&] {
                    RZNameLookupEntry entry;
                    entry.mOwner = &made.lookup;
                    entry.mRequestId = ++ts2_rva_10f4fe4; // each its own, as Lookup gives them
                    entry.mName.FromChar(Pick(rng, kNames));
                    if (Below(rng, 6) != 0) entry.mCallback = &target;
                    ts2_rva_10f4ff0.push_back(entry);
                };
                for (uint32_t i = Below(rng, 4); i != 0; --i) request();
                ts2_rva_10f4fe0[index] = Below(rng, 12) == 0;
                int sleeps = 0;
                gWhileSuspended = [&] {
                    state.Dump(side);
                    StillClock::now += 1000;
                    if (++sleeps == 3 || Below(rng, 4) == 0) ts2_rva_10f4fe0[index] = true;
                    else for (uint32_t i = Below(rng, 3); i != 0; --i) request(); // or it was woken for nothing
                };
                auto *number = new uint32_t(index);
                target.mThreadData = number;
                target.mLookup = &made.lookup;
                side.Log("ended %u", side.Code<uint32_t(__stdcall *)(void *)>(0x999678)(number));
                side.Log("refs %u target %u", made.lookup.mRefCount, target.mReferences);
                state.Dump(side);
                gWhileSuspended = nullptr;
                state.Reset();
            }
        });
        slept += log.find("SuspendThread") != std::string::npos;
        ended += log.find("SuspendThread") == std::string::npos;
    }
    fuzz::RequireOccurred(ctx, "a thread that waited for more", slept, 50);
    fuzz::RequireOccurred(ctx, "a thread that ended with the queue", ended, 50);
    fuzz::RequireOccurred(ctx, "an answer", AnswerTarget::answers, 100);
}
