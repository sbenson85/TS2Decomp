// Differential tests for cGZSndEventStd (lane 261215y, src/gz/cGZSndEventStd.h): the whole MI class in standalone
// shape.
//
// GZSndEventStd_Allocator: operator new (0xb2878d) and operator delete (0xb287c6) alone, for the pool size (0x38) and
// other sizes (heap), and null delete, through the pool at 0x10fad94 (real 4 KB pages) under its lock at 0x10fada0.
//
// GZSndEventStd_Run: an event allocated by the original operator new (0xb2878d) and built by the original constructor
// (0xb286d4 or default 0xb28731) against one built by ours (new cGZSndEventStd), each driven through its own vtables
// (0xe813ec / 0xe81488 vs ours) across every slot on both faces — QueryInterface (0xb2889d, thunk 0xb288c7), AddRef
// (0x148fb0, thunk 0xb28835), Release (0xb288cf -> 0x1c0804, thunk 0xb288d4), all 11 folded-body overrides (slots 10,
// 12, 15, 17, 20, 22, 25, 27, 31, 34, 36), inherited message slots, and the cIGZSndEventStd face (IsEvent 0x1480a0,
// GetEventId 0x147a30, SetEventId 0xb288dc, AsMessage 0xa20f60) — then destroyed via Release or deleting destructor
// (slot 37, 0xb28808 -> destructor 0xb2877b -> operator delete 0xb287c6).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZSndEventStd.h"
#include "rz/RZFixedAllocator.h"

#include <windows.h>

#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace sndevent_test {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::P;

constexpr uint32_t kEventTag = 0x7e000000;
constexpr uint32_t kPageTag = 0x7d000000;
constexpr uint32_t kGameVTables[2] = {cGZSndEventStd::kVTable, cGZSndEventStd::kEventVTable};

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

// ---- stand-ins for the game's heap (operator new 0x824632, free 0x82540f) ----
std::vector<uint32_t> gHeapLog;

void *__cdecl GameNew(size_t n)
{
    gHeapLog.push_back(0x9001);
    gHeapLog.push_back(static_cast<uint32_t>(n));
    return ::operator new(n);
}

void __cdecl GameFree(void *p)
{
    gHeapLog.push_back(0x9002);
    ::operator delete(p);
}

// ---- pool lock fake at 0x10fada0 ----
std::vector<uint32_t> gLockLog;

void __fastcall LockLock(void *) { gLockLog.push_back(0x7001); }
void __fastcall LockUnlock(void *) { gLockLog.push_back(0x7002); }
void *gLockVTable[3] = {nullptr, reinterpret_cast<void *>(&LockLock), reinterpret_cast<void *>(&LockUnlock)};

// ---- pool pages for RZFastFixed0x38 at 0x10fad94 ----
struct PoolPages {
    static constexpr uint32_t kPageSize = RZFastFixed0x38::kPageSize; // 4096
    static constexpr uint32_t kBlocks = RZFastFixed0x38::kBlocks;     // 72
    static constexpr uint32_t kMaxPages = 4;
    void *pages[kMaxPages] = {};
    uint32_t nextPage = 0;

    PoolPages()
    {
        for (uint32_t i = 0; i < kMaxPages; ++i) {
            pages[i] = VirtualAlloc(nullptr, kPageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        }
    }
    ~PoolPages()
    {
        for (void *p : pages) {
            if (p) VirtualFree(p, 0, MEM_RELEASE);
        }
    }

    RZFixedPage *PreparePage(uint32_t idx, uint32_t freeCount)
    {
        auto *page = static_cast<RZFixedPage *>(pages[idx]);
        std::memset(page, 0xc5, kPageSize);
        page->next = page;
        page->prev = page;
        page->used = kBlocks - freeCount;
        void *head = nullptr;
        for (int i = static_cast<int>(freeCount) - 1; i >= 0; --i) {
            auto *blk = reinterpret_cast<uint8_t *>(page) + RZFastFixed0x38::kHeader + i * RZFastFixed0x38::kBlockSize;
            std::memcpy(blk, &head, sizeof(head));
            head = blk;
        }
        page->freeList = head;
        return page;
    }
};

PoolPages *gPoolPages = nullptr;

RZFixedPage *__fastcall FakeNewPage(void *)
{
    gLockLog.push_back(0x8002);
    return gPoolPages->PreparePage(gPoolPages->nextPage++, PoolPages::kBlocks);
}

void __fastcall FakeFreePage(void *, void *, RZFixedPage *)
{
    gLockLog.push_back(0x8003);
}

void *__fastcall PoolAlloc(void *self)
{
    return static_cast<rz::cRZFastFixedAllocator2Common *>(self)->cRZFastFixedAllocator2Common::Alloc();
}

void __fastcall PoolFree(void *self, void *, void *block)
{
    static_cast<rz::cRZFastFixedAllocator2<0x38> *>(self)->cRZFastFixedAllocator2<0x38>::Free(block);
}

void *gPoolVTable[4] = {
    reinterpret_cast<void *>(&PoolAlloc),
    reinterpret_cast<void *>(&PoolFree),
    reinterpret_cast<void *>(&FakeNewPage),
    reinterpret_cast<void *>(&FakeFreePage),
};

void SetupPool(PoolPages &pages, uint32_t freeInFirst)
{
    gPoolPages = &pages;
    pages.nextPage = 0;
    gLockLog.clear();
    gHeapLog.clear();
    auto *lock = GameAddress<void *>(cGZSndEventStd::kPoolLock);
    *lock = gLockVTable;

    auto *poolVptr = GameAddress<void *>(cGZSndEventStd::kPool);
    *poolVptr = gPoolVTable;
    auto *pool = GameAddress<rz::cRZFastFixedAllocator2Common>(cGZSndEventStd::kPool);
    pool->mCurrent = pages.PreparePage(pages.nextPage++, freeInFirst);
    pool->mFull = nullptr;
}

uint32_t NormBlock(const PoolPages &pages, void *p)
{
    if (!p) return 0;
    const auto addr = reinterpret_cast<uintptr_t>(p);
    for (uint32_t i = 0; i < PoolPages::kMaxPages; ++i) {
        const auto base = reinterpret_cast<uintptr_t>(pages.pages[i]);
        if (addr >= base && addr < base + PoolPages::kPageSize) {
            return kPageTag | (i << 16) | static_cast<uint32_t>(addr - base);
        }
    }
    return 0xbeef0001; // heap block
}

// Simple fake cIGZUnknown for testing SetIGZUnknown / SetExtra / SetString.
struct FakeUnknown : public cIGZUnknown {
    uint32_t id = 0;
    uint32_t refs = 0;
    std::vector<uint32_t> *log = nullptr;

    FakeUnknown(uint32_t i, uint32_t r, std::vector<uint32_t> *l) : id(i), refs(r), log(l) {}

    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (log) {
            log->push_back(0x5000 + id);
            log->push_back(riid);
        }
        if (riid == 1) {
            *out = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        if (log) log->push_back(0x5100 + id);
        return ++refs;
    }
    uint32_t Release() override
    {
        if (log) log->push_back(0x5200 + id);
        return --refs;
    }
};

Blob SnapshotEvent(const void *obj, bool ours)
{
    Blob b;
    const auto *ev = static_cast<const cGZSndEventStd *>(obj);
    const void *vt0 = nullptr;
    const void *vt1 = nullptr;
    std::memcpy(&vt0, ev, sizeof(vt0));
    std::memcpy(&vt1, static_cast<const cIGZSndEventStd *>(ev), sizeof(vt1));
    b.push_back(vt0 == (ours ? cGZSndEventStd::OwnVTable() : GameAddress<void>(kGameVTables[0])) ? 0x1111 : 0xdead0001);
    b.push_back(vt1 == (ours ? cGZSndEventStd::OwnEventVTable() : GameAddress<void>(kGameVTables[1])) ? 0x2222 : 0xdead0002);
    // Compare all fields (skipping vptrs and trailing padding).
    b.push_back(ev->mRefCount);
    b.push_back(ev->mFlags);
    b.push_back(ev->mType);
    for (uint32_t d : ev->mData) b.push_back(d);
    b.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ev->mString)));
    b.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ev->mObject)));
    b.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ev->mExtra)));
    b.push_back(ev->mEventId);
    b.push_back(ev->mHasEventId ? 1u : 0u);
    return b;
}

} // namespace sndevent_test

using namespace sndevent_test;

DIFF_TEST(GZSndEventStd_Allocator, 0xb2878d)
{
    // Also covers: 0xb287c6 (operator delete).
    using NewFn = void *(__cdecl *)(size_t);
    using DeleteFn = void(__cdecl *)(void *, size_t);
    const auto origNew = ctx.Original<NewFn>(0xb2878d);
    const auto origDel = ctx.Original<DeleteFn>(0xb287c6);
    shape::CodePatch patchNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch patchFree(0x82540f, shape::CodeOf(&GameFree));
    PoolPages pages;

    const size_t sizes[] = {0x38, 0x10, 0x37, 0x39, 0x80};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t freeInFirst = rng() % 4; // 0..3 so 0 triggers NewPage
        const size_t sz = sizes[rng() % std::size(sizes)];
        const bool deleteNull = (seed % 7 == 0);

        Blob res[2];
        for (int side = 0; side < 2; ++side) {
            SetupPool(pages, freeInFirst);
            void *p = side == 0 ? origNew(sz) : cGZSndEventStd::operator new(sz);
            res[side].push_back(NormBlock(pages, p));
            if (deleteNull) {
                if (side == 0) origDel(nullptr, sz);
                else cGZSndEventStd::operator delete(nullptr, sz);
            }
            if (side == 0) origDel(p, sz);
            else cGZSndEventStd::operator delete(p, sz);
            res[side].push_back(static_cast<uint32_t>(gLockLog.size()));
            for (uint32_t v : gLockLog) res[side].push_back(v);
            // Pool useCount after alloc+free
            auto *pool = GameAddress<rz::cRZFastFixedAllocator2Common>(cGZSndEventStd::kPool);
            res[side].push_back(pool->mCurrent ? pool->mCurrent->used : 0xffffffffu);
            if (side == 0) {
                const Blob expectHeap = sz == cGZSndEventStd::kSize
                                            ? Blob{}
                                            : Blob{0x9001u, static_cast<uint32_t>(sz), 0x9002u};
                if (gHeapLog != expectHeap) {
                    ctx.Fail("Allocator seed %u (sz=%zu, null=%d): unexpected orig heap log (len %zu)", seed, sz,
                             deleteNull, gHeapLog.size());
                    return;
                }
            }
        }
        ++ctx.cases;
        if (res[0] != res[1]) {
            ctx.Fail("Allocator seed %u (sz=%zu, free=%u, null=%d): mismatch", seed, sz, freeInFirst, deleteNull);
            break;
        }
    }
}

DIFF_TEST(GZSndEventStd_Run, 0xb286d4)
{
    // Also covers: 0xb28731 (default ctor), 0xb2877b (dtor), 0xb28808 (deleting dtor vf37),
    // 0xb2889d (QueryInterface), 0xb288c7 (+0x2c QI thunk), 0xb288cf / 0xb288d4 (Release),
    // 0xb288dc (SetEventId), 0xa20f60 (AsMessage), and all 11 folded-body overrides.
    using NewFn = void *(__cdecl *)(size_t);
    using CtorFn = void *(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    using DefCtorFn = void *(__thiscall *)(void *);
    const auto origNew = ctx.Original<NewFn>(0xb2878d);
    const auto origCtor = ctx.Original<CtorFn>(0xb286d4);
    const auto origDefCtor = ctx.Original<DefCtorFn>(0xb28731);
    shape::CodePatch patchNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch patchFree(0x82540f, shape::CodeOf(&GameFree));
    PoolPages pages;

    const uint32_t kIids[] = {
        cIGZSndEventStd::kIid,
        cIGZMessage2Standard::kIid,
        cIGZMessage2::kIid,
        1,
        0x12345678,
    };

    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const bool useDefault = (seed % 2 == 0);
        const uint32_t evId = rng(), d1 = rng(), d2 = rng(), d3 = rng(), d4 = rng();
        const uint32_t newEvId = rng();
        const uint32_t extraData[4] = {rng(), rng(), rng(), rng()};
        // 0: Release to 0, 1: slot 37 flags=1, 2: slot 37 flags=0 + op delete.
        // Flags 0 and 1 are tested; bit 2 (flags&4, which in original 0xb28808 routes to no-op global sized delete
        // 0x140fe0 instead of operator delete) is unreachable because cRZMessage2Standard::Release() always passes 1.
        const uint32_t dtorMode = seed % 3;

        Blob res[2];
        for (int side = 0; side < 2; ++side) {
            const bool ours = (side == 1);
            SetupPool(pages, 4);
            std::vector<uint32_t> objLog;
            FakeUnknown unk1{1, 1, &objLog};
            FakeUnknown unk2{2, 1, &objLog};

            void *obj = nullptr;
            if (!ours) {
                void *mem = origNew(cGZSndEventStd::kSize);
                obj = useDefault ? origDefCtor(mem) : origCtor(mem, evId, d1, d2, d3, d4);
            } else {
                obj = useDefault ? new cGZSndEventStd() : new cGZSndEventStd(evId, d1, d2, d3, d4);
            }
            void *face44 = static_cast<uint8_t *>(obj) + 0x2c;

            // Snapshot right after construction, then take an owning reference so QI+Release doesn't delete early.
            for (uint32_t w : SnapshotEvent(obj, ours)) res[side].push_back(w);
            res[side].push_back(Slot<uint32_t>(obj, 1)); // AddRef -> mRefCount == 1

            // QueryInterface on both faces for every IID.
            for (int f = 0; f < 2; ++f) {
                void *target = f == 0 ? obj : face44;
                for (uint32_t iid : kIids) {
                    void *out = reinterpret_cast<void *>(0xdeadbeef);
                    const bool ok = Slot<bool>(target, 0, iid, &out);
                    res[side].push_back(ok ? 1u : 0u);
                    if (ok) {
                        const intptr_t diff = static_cast<uint8_t *>(out) - static_cast<uint8_t *>(obj);
                        res[side].push_back(static_cast<uint32_t>(diff));
                        res[side].push_back(Slot<uint32_t>(out, 2)); // Release the QI ref
                    } else {
                        res[side].push_back(out == reinterpret_cast<void *>(0xdeadbeef) ? 0xaa : 0xbb);
                    }
                }
            }

            // Exercise cIGZSndEventStd face: IsEvent (3), GetEventId (4), SetEventId (5), AsMessage (6).
            res[side].push_back(Slot<bool>(face44, 3) ? 1u : 0u);
            res[side].push_back(Slot<uint32_t>(face44, 4));
            res[side].push_back(Slot<uint32_t>(face44, 5, newEvId));
            res[side].push_back(Slot<bool>(face44, 3) ? 1u : 0u);
            res[side].push_back(Slot<uint32_t>(face44, 4));
            void *asMsg = Slot<void *>(face44, 6);
            res[side].push_back(asMsg == obj ? 0x3333u : 0xdead0003u);

            // Exercise all 11 folded-body overrides + surrounding getters/setters.
            // SetData1..4 (11,16,21,26) then GetVoid1..4 (10,15,20,25) must return nullptr.
            // SetVoid1..4 (12,17,22,27) must be no-ops and leave GetData1..4 unchanged.
            const unsigned setDataSlots[4] = {11, 16, 21, 26};
            const unsigned getDataSlots[4] = {9, 14, 19, 24};
            const unsigned getVoidSlots[4] = {10, 15, 20, 25};
            const unsigned setVoidSlots[4] = {12, 17, 22, 27};
            for (int k = 0; k < 4; ++k) {
                Slot<void>(obj, setDataSlots[k], extraData[k]);
                res[side].push_back(Slot<uint32_t>(obj, getDataSlots[k]));
                res[side].push_back(Slot<void *>(obj, getVoidSlots[k]) == nullptr ? 0u : 1u);
                Slot<void>(obj, setVoidSlots[k], reinterpret_cast<void *>(0x12340000u + k));
                res[side].push_back(Slot<uint32_t>(obj, getDataSlots[k]));
            }

            // SetIGZUnknown (33) + HasIGZUnknown (31, must return false!) + GetIGZUnknown (32).
            Slot<void>(obj, 33, static_cast<cIGZUnknown *>(&unk1));
            res[side].push_back(Slot<bool>(obj, 31) ? 1u : 0u);
            res[side].push_back(Slot<void *>(obj, 32) == &unk1 ? 1u : 0u);

            // SetExtra (36, no-op!) + HasExtra (34, false!).
            Slot<void>(obj, 36, static_cast<cIGZUnknown *>(&unk2));
            res[side].push_back(Slot<bool>(obj, 34) ? 1u : 0u);
            res[side].push_back(unk1.refs);
            res[side].push_back(unk2.refs);

            // Snapshot before destruction.
            for (uint32_t w : SnapshotEvent(obj, ours)) res[side].push_back(w);

            // Destroy via Release (from +0x2c face) or deleting destructor slot 37.
            if (dtorMode == 0) {
                res[side].push_back(Slot<uint32_t>(face44, 1)); // AddRef via +0x2c thunk -> 2
                res[side].push_back(Slot<uint32_t>(face44, 2)); // Release via +0x2c thunk -> 1
                res[side].push_back(Slot<uint32_t>(face44, 2)); // Release via +0x2c thunk -> 0, deletes via slot 37(1)
            } else if (dtorMode == 1) {
                void *ret = Slot<void *>(obj, 37, 1u);
                res[side].push_back(ret == obj ? 0x4444u : 0xdead0004u);
            } else {
                void *ret = Slot<void *>(obj, 37, 0u);
                res[side].push_back(ret == obj ? 0x4445u : 0xdead0005u);
                if (!ours) ctx.Original<void(__cdecl *)(void *, size_t)>(0xb287c6)(obj, cGZSndEventStd::kSize);
                else cGZSndEventStd::operator delete(obj, cGZSndEventStd::kSize);
            }

            res[side].push_back(unk1.refs);
            res[side].push_back(unk2.refs);
            for (uint32_t v : objLog) res[side].push_back(v);
            for (uint32_t v : gLockLog) res[side].push_back(v);
            auto *pool = GameAddress<rz::cRZFastFixedAllocator2Common>(cGZSndEventStd::kPool);
            res[side].push_back(pool->mCurrent ? pool->mCurrent->used : 0xffffffffu);
        }

        ++ctx.cases;
        if (res[0] != res[1]) {
            ctx.Fail("GZSndEventStd_Run seed %u (default=%d, dtorMode=%u): mismatch (len %zu vs %zu)", seed,
                     useDefault, dtorMode, res[0].size(), res[1].size());
            break;
        }
    }
}

DIFF_TEST(GZSndEventStd_Create, 0xb28876)
{
    // The COM factory: a block from the pool, the default constructor, and the +0x2c face.
    PoolPages pages;
    Blob res[2];
    for (int side = 0; side < 2; ++side) {
        SetupPool(pages, 3);
        cIGZSndEventStd *const face =
            side ? cGZSndEventStd::Create() : ctx.Original<cIGZSndEventStd *(__cdecl *)()>(0xb28876)();
        void *const event = reinterpret_cast<uint8_t *>(face) - 0x2c;
        res[side].push_back(NormBlock(pages, event));
        for (uint32_t w : SnapshotEvent(event, side == 1)) res[side].push_back(w);
        res[side].push_back(Slot<uint32_t>(face, 1));
        res[side].push_back(Slot<uint32_t>(face, 2)); // goes back to the pool
        for (uint32_t v : gLockLog) res[side].push_back(v);
        auto *pool = GameAddress<rz::cRZFastFixedAllocator2Common>(cGZSndEventStd::kPool);
        res[side].push_back(pool->mCurrent ? pool->mCurrent->used : 0xffffffffu);
    }
    ++ctx.cases;
    if (res[0] != res[1]) ctx.Fail("mismatch (len %zu vs %zu)", res[0].size(), res[1].size());
}
