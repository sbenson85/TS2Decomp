// Differential tests for cTSStringPool (src/ts/cTSStringPool.h, lane 261215p).
// Covers COM factory (0xcd9000), ctor (0xcd8e20), dtor (0xcd8f70), deleting dtor (0xcd8fe0, +4 thunk 0xcd8fcb),
// QueryInterface (0xcd9210, +4 thunk 0xcd923a), HasFlags (0xcd9200), SetFlags (0xcd92c0), PurgeUnused (0xcd9070),
// Intern (0xcd9150), ReleaseString (0xcd9250), Acquire (0xcd9120), and AcquireEntry (0xcd9160).
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "rz/RZMemory.h"
#include "shape.h"
#include "ts/cTSStringPool.h"
#include "vt_pairs.h"

#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

template <class Fn> Fn GameFunction(uint32_t rva) { return reinterpret_cast<Fn>(GameAddress(rva)); }

// Stand-in allocator for RZMemory::Malloc (0x1be3b0) and RZMemory::Free (0x1be3a1) so both sides track exact
// allocations and frees without touching the game's GeneralAllocator.
struct AllocState {
    uint32_t allocCount = 0;
    uint32_t freeCount = 0;
    uint32_t liveBlocks = 0;
    std::vector<uint32_t> allocSizes;
} gAlloc;

void *__cdecl StandMalloc(uint32_t size)
{
    ++gAlloc.allocCount;
    ++gAlloc.liveBlocks;
    gAlloc.allocSizes.push_back(size);
    return std::malloc(size ? size : 1);
}

void __cdecl StandFree(void *mem)
{
    ++gAlloc.freeCount;
    if (mem) --gAlloc.liveBlocks;
    std::free(mem);
}

void *__cdecl GameNew(size_t size) { return ::operator new(size, std::nothrow); }
void __cdecl GameDelete(void *p, size_t size) { ::operator delete(p, size); }

struct PoolEnv {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::StandIn rzMalloc{0x1be3b0, &RZMemory::Malloc, &StandMalloc};
    shape::StandIn rzFree{0x1be3a1, &RZMemory::Free, &StandFree};
};

// Snapshot the pool's observable state: flags, refcount, and sorted map of (string -> refCount).
struct PoolSnapshot {
    uint32_t refCount = 0;
    uint32_t flags = 0;
    std::map<std::string, int32_t> entries;
    uint32_t allocCount = 0;
    uint32_t freeCount = 0;
    uint32_t liveBlocks = 0;
    std::vector<uint32_t> allocSizes;

    bool operator==(const PoolSnapshot &o) const
    {
        return refCount == o.refCount && flags == o.flags && entries == o.entries && allocCount == o.allocCount &&
               freeCount == o.freeCount && liveBlocks == o.liveBlocks && allocSizes == o.allocSizes;
    }
};

PoolSnapshot Snapshot(const cTSStringPool *pool)
{
    PoolSnapshot s;
    s.refCount = pool->mRefCount;
    s.flags = pool->mFlags;
    for (const auto &kv : pool->mEntries) s.entries[kv.second.text] = kv.second.refCount;
    s.allocCount = gAlloc.allocCount;
    s.freeCount = gAlloc.freeCount;
    s.liveBlocks = gAlloc.liveBlocks;
    s.allocSizes = gAlloc.allocSizes;
    return s;
}

cTSStringPool *CreatePool(int side)
{
    cITSStringPool *const face =
        side ? cTSStringPool::Create() : GameFunction<cITSStringPool *(__cdecl *)()>(0xcd9000)();
    return static_cast<cTSStringPool *>(face);
}

// String corpus covering empty string, short/long strings, high-bit chars (signed char hash), and >8 distinct keys.
const char *const kCorpus[] = {
    "",          "a",          "b",          "c",          "alpha",      "beta",
    "gamma",     "delta",      "epsilon",    "zeta",       "eta",        "theta",
    "\x80\xff",  "\xfe\x01x",  "long_string_for_pool_testing_1234567890",
};
constexpr size_t kCorpusSize = sizeof(kCorpus) / sizeof(kCorpus[0]);

} // namespace

// Tests Create (0xcd9000), Construct (0xcd8e20), Destruct (0xcd8f70), DeletingDestructor (0xcd8fe0),
// +4 DeletingDestructor thunk (0xcd8fcb), QueryInterface (0xcd9210), and +4 QueryInterface thunk (0xcd923a).
DIFF_TEST(TSStringPool_Lifecycle, 0xcd9000)
{
    // Also reached: 0xcd8e20, 0xcd8f70, 0xcd8fe0, 0xcd8fcb, 0xcd9210, 0xcd923a.
    PoolEnv env;

    // 1. Factory + QueryInterface from both faces (+0 and +4) + Release-to-zero via +4 deleting dtor thunk (0xcd8fcb).
    const uint32_t kIids[] = {cITSStringPool::kIid, 1u, 0x12345678u, 0u};
    for (uint32_t iid : kIids) {
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            gAlloc = {};
            cTSStringPool *const pool = CreatePool(side);
            auto *const face0 = static_cast<cITSStringPool *>(pool);
            auto *const face4 = static_cast<cRZUnknown *>(pool);

            // Check vtables match paired tables.
            uint32_t vt0 = 0, vt4 = 0;
            std::memcpy(&vt0, pool, 4);
            std::memcpy(&vt4, reinterpret_cast<const uint8_t *>(pool) + 4, 4);
            logs[side].push_back(vtpair::ToGame(vt0));
            logs[side].push_back(vtpair::ToGame(vt4));

            // Keep alive across QI tests.
            logs[side].push_back(face0->AddRef());

            // QI through +0 vtable (0xcd9210) and +4 vtable (0xcd923a thunk).
            void *out0 = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            const bool ok0 = face0->QueryInterface(iid, &out0);
            logs[side].push_back(ok0 ? 1u : 0u);
            logs[side].push_back(ok0 ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(out0) -
                                                             reinterpret_cast<uintptr_t>(pool))
                                     : 0xffffffffu);
            if (ok0) logs[side].push_back(static_cast<cIGZUnknown *>(out0)->Release());

            void *out4 = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            const bool ok4 = face4->QueryInterface(iid, &out4);
            logs[side].push_back(ok4 ? 1u : 0u);
            logs[side].push_back(ok4 ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(out4) -
                                                             reinterpret_cast<uintptr_t>(pool))
                                     : 0xffffffffu);
            if (ok4) logs[side].push_back(static_cast<cIGZUnknown *>(out4)->Release());

            // Intern a string, keep it unused via flag 1, then Release to 0 (invokes +4 deleting dtor thunk 0xcd8fcb).
            face0->SetFlags(cTSStringPool::kFlagKeepUnused);
            const char *const s = face0->Intern("lifecycle");
            face0->ReleaseString(s);
            logs[side].push_back(face0->Release());
            logs[side].push_back(gAlloc.allocCount);
            logs[side].push_back(gAlloc.freeCount);
            logs[side].push_back(gAlloc.liveBlocks);
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) {
            ctx.Fail("iid %#x: lifecycle logs differ", iid);
            return;
        }
    }

    // 2. Direct Construct (0xcd8e20), Destruct (0xcd8f70), and DeletingDestructor (0xcd8fe0, flags=0 and flags=1).
    for (uint32_t flags = 0; flags <= 1; ++flags) {
        PoolSnapshot snaps[2];
        uint32_t liveAfter[2] = {};
        for (int side = 0; side < 2; ++side) {
            gAlloc = {};
            void *const raw = ::operator new(sizeof(cTSStringPool));
            std::memset(raw, 0xa5, sizeof(cTSStringPool));
            cTSStringPool *const pool =
                side ? cTSStringPoolAdapters::Construct(static_cast<cTSStringPool *>(raw), nullptr)
                     : GameFunction<cTSStringPool *(__thiscall *)(void *)>(0xcd8e20)(raw);
            pool->SetFlags(cTSStringPool::kFlagKeepUnused);
            const char *const s0 = pool->Intern("unused_entry");
            const char *const s1 = pool->Intern("live_entry");
            pool->ReleaseString(s0);
            snaps[side] = Snapshot(pool);
            if (flags == 0) {
                if (side)
                    cTSStringPoolAdapters::DeletingDestructor(pool, nullptr, 0);
                else
                    GameFunction<cTSStringPool *(__thiscall *)(void *, uint32_t)>(0xcd8fe0)(pool, 0);
                ::operator delete(raw, sizeof(cTSStringPool));
            } else {
                if (side)
                    cTSStringPoolAdapters::DeletingDestructor(pool, nullptr, 1);
                else
                    GameFunction<cTSStringPool *(__thiscall *)(void *, uint32_t)>(0xcd8fe0)(pool, 1);
            }
            // Free the still-live string buffer (pool destructor only frees refcount-0 entries via PurgeUnused).
            StandFree(const_cast<char *>(s1));
            liveAfter[side] = gAlloc.liveBlocks;
        }
        ++ctx.cases;
        if (!(snaps[0] == snaps[1]) || liveAfter[0] != liveAfter[1] || liveAfter[0] != 0) {
            ctx.Fail("deleting dtor flags=%u mismatch (live %u / %u)", flags, liveAfter[0], liveAfter[1]);
            return;
        }
    }

    // 3. Direct Destruct adapter (0xcd8f70).
    uint32_t destructLive[2] = {};
    for (int side = 0; side < 2; ++side) {
        gAlloc = {};
        alignas(cTSStringPool) uint8_t storage[sizeof(cTSStringPool)];
        cTSStringPool *const pool =
            side ? cTSStringPoolAdapters::Construct(reinterpret_cast<cTSStringPool *>(storage), nullptr)
                 : GameFunction<cTSStringPool *(__thiscall *)(void *)>(0xcd8e20)(storage);
        pool->SetFlags(cTSStringPool::kFlagKeepUnused);
        const char *const s = pool->Intern("destruct_me");
        pool->ReleaseString(s);
        if (side)
            cTSStringPoolAdapters::Destruct(pool, nullptr);
        else
            GameFunction<void(__thiscall *)(void *)>(0xcd8f70)(pool);
        destructLive[side] = gAlloc.liveBlocks;
    }
    ++ctx.cases;
    if (destructLive[0] != destructLive[1] || destructLive[0] != 0)
        ctx.Fail("direct destruct liveBlocks %u / %u", destructLive[0], destructLive[1]);

    // 4. Ours-only check: ReleaseString on an unpooled string is a safe no-op (ORIGINAL-BUG 0xcd9250 guard).
    {
        gAlloc = {};
        cTSStringPool *const pool = CreatePool(1);
        auto *const face = static_cast<cITSStringPool *>(pool);
        face->AddRef();
        face->ReleaseString("not_in_pool");
        ++ctx.cases;
        if (!pool->mEntries.empty() || gAlloc.freeCount != 0)
            ctx.Fail("unpooled ReleaseString altered pool state");
        face->Release();
    }
}

// Randomized differential test of all pool operations through vtables and direct adapters.
// Covers 0xcd9200 (HasFlags), 0xcd92c0 (SetFlags), 0xcd9070 (PurgeUnused), 0xcd9150 (Intern),
// 0xcd9250 (ReleaseString), 0xcd9120 (Acquire), 0xcd9160 (AcquireEntry), 0xcd9210 (QueryInterface).
DIFF_TEST(TSStringPool_Operations, 0xcd9070)
{
    // Also reached: 0xcd9200, 0xcd92c0, 0xcd9150, 0xcd9250, 0xcd9120, 0xcd9160, 0xcd9210.
    PoolEnv env;

    for (uint32_t seed = 1; seed <= 120; ++seed) {
        std::vector<uint32_t> logs[2];
        PoolSnapshot finalSnaps[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            gAlloc = {};
            cTSStringPool *const pool = CreatePool(side);
            auto *const face = static_cast<cITSStringPool *>(pool);
            face->AddRef();

            std::vector<const char *> interned;
            std::vector<cTSPooledString> handles;
            std::map<std::string, const char *> knownPtrs;

            for (int step = 0; step < 35; ++step) {
                const uint32_t op = rng() % 8;
                switch (op) {
                case 0: { // HasFlags
                    static const uint32_t kMasks[] = {0u, 1u, 2u, 3u, 4u, 0x80000000u, 0xffffffffu};
                    const uint32_t mask = kMasks[rng() % (sizeof(kMasks) / sizeof(kMasks[0]))];
                    const bool res = (rng() & 1) ? face->HasFlags(mask)
                                                 : (side ? cTSStringPoolAdapters::HasFlags(pool, nullptr, mask)
                                                         : GameFunction<bool(__thiscall *)(void *, uint32_t)>(0xcd9200)(pool, mask));
                    logs[side].push_back(res ? 1u : 0u);
                    break;
                }
                case 1: { // SetFlags
                    static const uint32_t kBits[] = {0u, 1u, 2u, 4u, 0x10u};
                    const uint32_t bits = kBits[rng() % (sizeof(kBits) / sizeof(kBits[0]))];
                    if (rng() & 1)
                        face->SetFlags(bits);
                    else if (side)
                        cTSStringPoolAdapters::SetFlags(pool, nullptr, bits);
                    else
                        GameFunction<void(__thiscall *)(void *, uint32_t)>(0xcd92c0)(pool, bits);
                    logs[side].push_back(pool->mFlags);
                    break;
                }
                case 2:
                case 3: { // Intern (via vtable, direct Intern adapter, or direct AcquireEntry adapter)
                    const char *const text = kCorpus[rng() % kCorpusSize];
                    const uint32_t route = rng() % 3;
                    const char *p = nullptr;
                    if (route == 0) {
                        p = face->Intern(text);
                    } else if (route == 1) {
                        p = side ? cTSStringPoolAdapters::Intern(pool, nullptr, text)
                                 : GameFunction<const char *(__thiscall *)(void *, const char *)>(0xcd9150)(pool, text);
                    } else {
                        cTSStringPool::Entry *const e =
                            side ? cTSStringPoolAdapters::AcquireEntry(pool, nullptr, text)
                                 : GameFunction<cTSStringPool::Entry *(__thiscall *)(void *, const char *)>(0xcd9160)(pool, text);
                        p = e->text;
                        logs[side].push_back(static_cast<uint32_t>(e->refCount));
                    }
                    // Verify pooled text content and pointer stability for existing entries.
                    logs[side].push_back(std::strcmp(p, text) == 0 ? 1u : 0u);
                    auto it = knownPtrs.find(text);
                    if (it != knownPtrs.end())
                        logs[side].push_back(it->second == p ? 1u : 0u);
                    else
                        knownPtrs[text] = p;
                    interned.push_back(p);
                    break;
                }
                case 4: { // Acquire (returns cTSPooledString handle; exercises 0xcd9120)
                    const char *const text = kCorpus[rng() % kCorpusSize];
                    cTSPooledString h;
                    if (rng() & 1) {
                        h = face->Acquire(text);
                    } else {
                        alignas(cTSPooledString) uint8_t buf[sizeof(cTSPooledString)];
                        cTSPooledString *const out = reinterpret_cast<cTSPooledString *>(buf);
                        cTSPooledString *const ret =
                            side ? cTSStringPoolAdapters::Acquire(pool, nullptr, out, text)
                                 : GameFunction<cTSPooledString *(__thiscall *)(void *, cTSPooledString *, const char *)>(
                                       0xcd9120)(pool, out, text);
                        logs[side].push_back(ret == out ? 1u : 0u);
                        h = *ret;
                        ret->~cTSPooledString();
                    }
                    logs[side].push_back(std::strcmp(h.Text(), text) == 0 ? 1u : 0u);
                    knownPtrs[text] = h.Text();
                    handles.push_back(h);
                    break;
                }
                case 5: { // ReleaseString
                    if (!interned.empty()) {
                        const size_t idx = rng() % interned.size();
                        const char *const p = interned[idx];
                        const std::string key(p);
                        interned.erase(interned.begin() + static_cast<ptrdiff_t>(idx));
                        if (rng() & 1)
                            face->ReleaseString(p);
                        else if (side)
                            cTSStringPoolAdapters::ReleaseString(pool, nullptr, p);
                        else
                            GameFunction<void(__thiscall *)(void *, const char *)>(0xcd9250)(pool, p);
                        if (pool->mEntries.find(key.c_str()) == pool->mEntries.end()) knownPtrs.erase(key);
                    }
                    break;
                }
                case 6: { // Drop a cTSPooledString handle
                    if (!handles.empty()) {
                        const size_t idx = rng() % handles.size();
                        const std::string key(handles[idx].Text());
                        handles.erase(handles.begin() + static_cast<ptrdiff_t>(idx));
                        if (pool->mEntries.find(key.c_str()) == pool->mEntries.end()) knownPtrs.erase(key);
                    }
                    break;
                }
                case 7: { // PurgeUnused
                    if (rng() & 1)
                        face->PurgeUnused();
                    else if (side)
                        cTSStringPoolAdapters::PurgeUnused(pool, nullptr);
                    else
                        GameFunction<void(__thiscall *)(void *)>(0xcd9070)(pool);
                    for (auto it = knownPtrs.begin(); it != knownPtrs.end();) {
                        if (pool->mEntries.find(it->first.c_str()) == pool->mEntries.end())
                            it = knownPtrs.erase(it);
                        else
                            ++it;
                    }
                    break;
                }
                }
                logs[side].push_back(static_cast<uint32_t>(pool->mEntries.size()));
                logs[side].push_back(gAlloc.liveBlocks);
            }

            // Release all remaining handles and interned strings, then purge and release the pool.
            handles.clear();
            for (const char *p : interned) face->ReleaseString(p);
            interned.clear();
            face->PurgeUnused();
            finalSnaps[side] = Snapshot(pool);
            face->Release();
            logs[side].push_back(gAlloc.liveBlocks);
        }
        ++ctx.cases;
        if (logs[0] != logs[1] || !(finalSnaps[0] == finalSnaps[1])) {
            ctx.Fail("seed %u: operations diverged", seed);
            return;
        }
    }
}
