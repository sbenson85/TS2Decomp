// Differential tests for src/gz/cGZMessageQueueManager2.{h,cpp} (lane 261215b).
#include "difftest.h"
#include "impfx.h"
#include "gz/cGZMessageQueue.h"
#include "gz/cGZMessageQueueManager2.h"
#include "vt_pairs.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

constexpr size_t kMargin = 8;

uint32_t WordAt(const uint8_t *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, p + off, sizeof(v));
    return v;
}

class FakeQueue final : public cIGZMessageQueue2 {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return mRefs > 0 ? --mRefs : 0; }

    void PushBack(cIGZMessage2 *) override {}
    void PushFront(cIGZMessage2 *) override {}
    bool RemoveFirstWithType(uint32_t) override { return false; }
    bool RemoveFirst(cIGZMessage2 *) override { return false; }
    bool RemoveLastWithType(uint32_t) override { return false; }
    bool RemoveLast(cIGZMessage2 *) override { return false; }
    uint32_t RemoveAllWithType(uint32_t) override { return 0; }
    uint32_t RemoveAll(cIGZMessage2 *) override { return 0; }
    uint32_t Clear() override { return 0; }
    uint32_t FrontType() override { return 0; }
    uint32_t BackType() override { return 0; }
    bool ContainsType(uint32_t) override { return false; }
    bool Front(cIGZMessage2 **) override { return false; }
    bool Back(cIGZMessage2 **) override { return false; }
    bool Find(cIGZMessage2 *, cIGZMessage2 **) override { return false; }
    bool PopFront(cIGZMessage2 **) override { return false; }
    bool PopBack(cIGZMessage2 **) override { return false; }
    bool WaitPopFront(cIGZMessage2 **) override { return false; }
    bool WaitPopBack(cIGZMessage2 **) override { return false; }
    uint32_t Size() override { return 0; }

    uint32_t mRefs = 1;
};

class FakeCritSect final : public cIGZCriticalSection {
public:
    int32_t Release() override { return 0; }
    int32_t Lock() override
    {
        ++mLocks;
        return ++mDepth;
    }
    int32_t Unlock() override
    {
        ++mUnlocks;
        return --mDepth;
    }
    int32_t TryLock() override { return 0; }
    int32_t IsValid() override { return 1; }
    int32_t IsLocked() override { return mDepth; }

    int32_t mLocks = 0;
    int32_t mUnlocks = 0;
    int32_t mDepth = 0;
};

struct FakeThreadSafeHolder {
    rz::cRZThreadSafeObject mBase;
    FakeCritSect mSection;
};

} // namespace

DIFF_TEST(cGZMessageQueueManager2_ConstructAndDestruct, 0xc66b38)
{
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0xc66b38);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0xc66cb3);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xc66e78);

    std::mt19937 rng(0xc66b38);
    for (int i = 0; i < 12; ++i) {
        ++ctx.cases;
        alignas(8) uint8_t buf[2][sizeof(cGZMessageQueueManager2) + 2 * kMargin];
        for (auto &b : buf[0]) b = static_cast<uint8_t>(rng());
        std::memcpy(buf[1], buf[0], sizeof(buf[0]));

        void *ra = origCtor(buf[0] + kMargin);
        void *rb = cGZMessageQueueManager2Adapters::Construct(buf[1] + kMargin, nullptr);
        if (ra != buf[0] + kMargin || rb != buf[1] + kMargin) ctx.Fail("case %d: ctor return", i);

        auto *a = reinterpret_cast<cGZMessageQueueManager2 *>(buf[0] + kMargin);
        auto *b = reinterpret_cast<cGZMessageQueueManager2 *>(buf[1] + kMargin);

        if (!vtpair::IsTableOf(WordAt(buf[0], kMargin + 0), vtpair::Side::Original, cGZMessageQueueManager2::kVTable) ||
            !vtpair::IsTableOf(WordAt(buf[1], kMargin + 0), vtpair::Side::Ours, cGZMessageQueueManager2::kVTable) ||
            !vtpair::IsTableOf(WordAt(buf[0], kMargin + 4), vtpair::Side::Original,
                               cGZMessageQueueManager2::kSystemVTable) ||
            !vtpair::IsTableOf(WordAt(buf[1], kMargin + 4), vtpair::Side::Ours,
                               cGZMessageQueueManager2::kSystemVTable) ||
            !vtpair::IsTableOf(WordAt(buf[0], kMargin + 8), vtpair::Side::Original,
                               cGZMessageQueueManager2::kUnknownVTable) ||
            !vtpair::IsTableOf(WordAt(buf[1], kMargin + 8), vtpair::Side::Ours,
                               cGZMessageQueueManager2::kUnknownVTable)) {
            ctx.Fail("case %d: vtable mismatch", i);
        }

        if (a->mRefCount != b->mRefCount || a->mServiceId != b->mServiceId || a->mPriority != b->mPriority ||
            a->mTickPriority != b->mTickPriority || a->mRunning != b->mRunning ||
            a->mServiceId != cGZMessageQueueManager2::kServiceId ||
            a->mPriority != cGZMessageQueueManager2::kPriority || a->mQueues.size() != b->mQueues.size() ||
            a->mLock != &a->mCriticalSection || b->mLock != &b->mCriticalSection) {
            ctx.Fail("case %d: initial fields differ", i);
        }
        if (b->GetMessageQueueCount() != 0) ctx.Fail("case %d: initial count != 0", i);

        // Add a fake queue before destroying to verify destructor releases map entries on both sides.
        FakeQueue q[2];
        a->mQueues.emplace(7u, FwRef(&q[0]));
        b->mQueues.emplace(7u, FwRef(&q[1]));

        if ((i & 1) == 0) {
            origDtor(a);
            cGZMessageQueueManager2Adapters::Destruct(b, nullptr);
        } else {
            void *da = origDelDtor(a, 0);
            void *db = cGZMessageQueueManager2Adapters::DeletingDestructor(b, nullptr, 0);
            if (da != a || db != b) ctx.Fail("case %d: deldtor(0) return", i);
        }
        if (q[0].mRefs != 1 || q[1].mRefs != 1) ctx.Fail("case %d: dtor ref leak %u/%u", i, q[0].mRefs, q[1].mRefs);
        if (std::memcmp(buf[0], buf[1], kMargin) != 0 ||
            std::memcmp(buf[0] + kMargin + sizeof(cGZMessageQueueManager2),
                        buf[1] + kMargin + sizeof(cGZMessageQueueManager2), kMargin) != 0) {
            ctx.Fail("case %d: margins clobbered", i);
        }
    }

    // Deleting destructor with flags = 1 frees the heap object (and via Release hitting 0).
    {
        ++ctx.cases;
        auto *ha = static_cast<cGZMessageQueueManager2 *>(::operator new(sizeof(cGZMessageQueueManager2)));
        origCtor(ha);
        void *da = origDelDtor(ha, 1);
        if (da != ha) ctx.Fail("orig deldtor(1) return");

        auto *hb = new cGZMessageQueueManager2();
        void *db = cGZMessageQueueManager2Adapters::DeletingDestructor(hb, nullptr, 1);
        if (db != hb) ctx.Fail("ours deldtor(1) return");

        auto *hc = new cGZMessageQueueManager2();
        hc->AddRef();
        if (hc->Release() != 0) ctx.Fail("Release to 0 should return 0");
    }
}

DIFF_TEST(cGZMessageQueueManager2_ConstructLock, 0xc66c16)
{
    auto orig = ctx.Original<cRZLock *(__thiscall *)(void *, rz::cRZThreadSafeObject *)>(0xc66c16);
    for (int i = 0; i < 8; ++i) {
        ++ctx.cases;
        FakeThreadSafeHolder h[2];
        h[0].mBase.mLock = &h[0].mSection;
        h[1].mBase.mLock = &h[1].mSection;

        alignas(4) uint8_t mem[2][sizeof(cRZLock)];
        std::memset(mem, 0xaa, sizeof(mem));

        cRZLock *la = orig(mem[0], &h[0].mBase);
        cRZLock *lb = cGZMessageQueueManager2Adapters::ConstructLock(mem[1], nullptr, &h[1].mBase);
        if (la != reinterpret_cast<cRZLock *>(mem[0]) || lb != reinterpret_cast<cRZLock *>(mem[1]))
            ctx.Fail("case %d: lock return ptr", i);
        if (!vtpair::IsTableOf(WordAt(mem[0], 0), vtpair::Side::Original, cRZLock::kVTable) ||
            !vtpair::IsTableOf(WordAt(mem[1], 0), vtpair::Side::Ours, cRZLock::kVTable)) {
            ctx.Fail("case %d: lock vtable", i);
        }
        if (la->mLock != &h[0].mSection || lb->mLock != &h[1].mSection) ctx.Fail("case %d: lock section", i);
        if (h[0].mSection.mLocks != 1 || h[1].mSection.mLocks != 1 || h[0].mSection.mDepth != 1 ||
            h[1].mSection.mDepth != 1)
            ctx.Fail("case %d: lock count", i);

        la->mLock->Unlock();
        lb->~cRZLock();
        if (h[0].mSection.mUnlocks != 1 || h[1].mSection.mUnlocks != 1 || h[0].mSection.mDepth != 0 ||
            h[1].mSection.mDepth != 0)
            ctx.Fail("case %d: unlock count", i);
    }
}

DIFF_TEST(cGZMessageQueueManager2_QueryInterface, 0xc67ad0)
{
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0xc66b38);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0xc66cb3);
    auto origQI = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0xc67ad0);
    auto origQI4 = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0xc67af2);
    auto origQI8 = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0xc67afa);

    alignas(8) uint8_t memA[sizeof(cGZMessageQueueManager2)];
    origCtor(memA);
    auto *a = reinterpret_cast<cGZMessageQueueManager2 *>(memA);
    cGZMessageQueueManager2 b;

    const uint32_t iids[] = {
        cIGZMessageQueueManager2::kIid,
        cIGZSystemService::kIID,
        1u,
        0u,
        0x12345678u,
        0xffffffffu,
    };

    for (uint32_t iid : iids) {
        for (int face = 0; face < 3; ++face) {
            ++ctx.cases;
            void *outA = reinterpret_cast<void *>(0xdeadbeef);
            void *outB = reinterpret_cast<void *>(0xdeadbeef);
            bool ra = false;
            bool rb = false;
            if (face == 0) {
                ra = origQI(a, iid, &outA);
                rb = b.QueryInterface(iid, &outB);
            } else if (face == 1) {
                ra = origQI4(reinterpret_cast<uint8_t *>(a) + 4, iid, &outA);
                rb = static_cast<cIGZSystemService *>(&b)->QueryInterface(iid, &outB);
            } else {
                ra = origQI8(reinterpret_cast<uint8_t *>(a) + 8, iid, &outA);
                rb = static_cast<rz::cRZUnknownMT *>(&b)->QueryInterface(iid, &outB);
            }

            if (ra != rb || a->mRefCount != b.mRefCount) {
                ctx.Fail("iid %08x face %d: ret %d/%d refs %u/%u", iid, face, ra, rb, a->mRefCount, b.mRefCount);
            }
            if (ra) {
                const auto offA = reinterpret_cast<uintptr_t>(outA) - reinterpret_cast<uintptr_t>(a);
                const auto offB = reinterpret_cast<uintptr_t>(outB) - reinterpret_cast<uintptr_t>(&b);
                if (offA != offB) ctx.Fail("iid %08x face %d: offset %u/%u", iid, face, offA, offB);
            } else if (outA != outB) {
                ctx.Fail("iid %08x face %d: failed out %p/%p", iid, face, outA, outB);
            }
        }
    }
    origDtor(a);
}

DIFF_TEST(cGZMessageQueueManager2_QueueOperations, 0xc67604)
{
    impfx::Imports imp(ctx);
    imp.Sync();
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0xc66b38);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0xc66cb3);
    auto origGet = ctx.Original<bool(__thiscall *)(void *, uint32_t, cIGZMessageQueue2 **)>(0xc67604);
    auto origAdd = ctx.Original<bool(__thiscall *)(void *, uint32_t, cIGZMessageQueue2 *)>(0xc6709f);
    auto origCreate = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0xc66ff9);
    auto origRemPtr = ctx.Original<bool(__thiscall *)(void *, cIGZMessageQueue2 *)>(0xc67efe);
    auto origRemId = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0xc67eb1);
    auto origRemAll = ctx.Original<bool(__thiscall *)(void *)>(0xc67c32);
    auto origCount = ctx.Original<uint32_t(__thiscall *)(void *)>(0x1457d0);

    alignas(8) uint8_t memA[sizeof(cGZMessageQueueManager2)];
    origCtor(memA);
    auto *a = reinterpret_cast<cGZMessageQueueManager2 *>(memA);
    cGZMessageQueueManager2 b;

    FakeQueue fakesA[6], fakesB[6];
    const uint32_t ids[] = {0u, 1u, 42u, 0x7fffffffu, 0x80000000u, 0xffffffffu};

    auto checkCounts = [&](const char *step) {
        if (origCount(a) != b.GetMessageQueueCount() || a->mQueues.size() != b.mQueues.size()) {
            ctx.Fail("%s: count %u/%u", step, origCount(a), b.GetMessageQueueCount());
        }
        for (int k = 0; k < 6; ++k) {
            if (fakesA[k].mRefs != fakesB[k].mRefs) {
                ctx.Fail("%s: fake[%d] refs %u/%u", step, k, fakesA[k].mRefs, fakesB[k].mRefs);
            }
        }
    };

    // 1. Get on empty map (pre-filled out with junk).
    {
        ++ctx.cases;
        auto *outA = reinterpret_cast<cIGZMessageQueue2 *>(0x12345678);
        auto *outB = reinterpret_cast<cIGZMessageQueue2 *>(0x12345678);
        bool ra = origGet(a, 1u, &outA);
        bool rb = b.GetMessageQueue(1u, &outB);
        if (ra != rb || ra || outA != nullptr || outB != nullptr) ctx.Fail("empty Get mismatch");
    }

    // 2. AddMessageQueue: new IDs (including high-bit unsigned IDs) + duplicate ID.
    for (int k = 0; k < 4; ++k) {
        ++ctx.cases;
        bool ra = origAdd(a, ids[k], &fakesA[k]);
        bool rb = b.AddMessageQueue(ids[k], &fakesB[k]);
        if (ra != rb || !ra) ctx.Fail("Add %d failed", k);
        checkCounts("after Add");
    }
    {
        ++ctx.cases;
        bool ra = origAdd(a, ids[1], &fakesA[5]);
        bool rb = b.AddMessageQueue(ids[1], &fakesB[5]);
        if (ra != rb || ra) ctx.Fail("duplicate Add should return false");
        checkCounts("after dup Add");
    }

    // 3. GetMessageQueue on present entries (checks AddRef and returned pointer).
    for (int k = 0; k < 4; ++k) {
        ++ctx.cases;
        cIGZMessageQueue2 *outA = nullptr;
        cIGZMessageQueue2 *outB = nullptr;
        bool ra = origGet(a, ids[k], &outA);
        bool rb = b.GetMessageQueue(ids[k], &outB);
        if (ra != rb || !ra || outA != &fakesA[k] || outB != &fakesB[k]) ctx.Fail("Get %d mismatch", k);
        outA->Release();
        outB->Release();
        checkCounts("after Get");
    }

    // 4. CreateMessageQueue: new ID + duplicate ID + GetMessageQueue on created queue.
    {
        ++ctx.cases;
        bool ra = origCreate(a, ids[4]);
        bool rb = b.CreateMessageQueue(ids[4]);
        if (ra != rb || !ra) ctx.Fail("Create new failed");
        if (origCreate(a, ids[4]) != b.CreateMessageQueue(ids[4]) || b.CreateMessageQueue(ids[4]))
            ctx.Fail("Create dup should return false");

        cIGZMessageQueue2 *outA = nullptr;
        cIGZMessageQueue2 *outB = nullptr;
        bool ga = origGet(a, ids[4], &outA);
        bool gb = b.GetMessageQueue(ids[4], &outB);
        if (!ga || !gb || !outA || !outB) ctx.Fail("Get created failed");
        if (outA->Size() != outB->Size() || outB->Size() != 0) ctx.Fail("created queue Size != 0");
        outA->Release();
        outB->Release();
        checkCounts("after Create");
    }

    // 5. RemoveMessageQueue by pointer (missing, then matching non-first entry).
    {
        ++ctx.cases;
        bool ra = origRemPtr(a, &fakesA[5]);
        bool rb = b.RemoveMessageQueue(&fakesB[5]);
        if (ra != rb || ra) ctx.Fail("RemPtr missing should return false");

        ra = origRemPtr(a, &fakesA[2]);
        rb = b.RemoveMessageQueue(&fakesB[2]);
        if (ra != rb || !ra) ctx.Fail("RemPtr present failed");
        checkCounts("after RemPtr");
    }

    // 6. RemoveMessageQueueById (missing, then present).
    {
        ++ctx.cases;
        bool ra = origRemId(a, 9999u);
        bool rb = b.RemoveMessageQueueById(9999u);
        if (ra != rb || ra) ctx.Fail("RemId missing should return false");

        ra = origRemId(a, ids[3]);
        rb = b.RemoveMessageQueueById(ids[3]);
        if (ra != rb || !ra) ctx.Fail("RemId present failed");
        checkCounts("after RemId");
    }

    // 7. AddMessageQueue with nullptr + RemoveAllMessageQueues.
    {
        ++ctx.cases;
        bool ra = origAdd(a, ids[5], nullptr);
        bool rb = b.AddMessageQueue(ids[5], nullptr);
        if (ra != rb || !ra) ctx.Fail("Add nullptr failed");
        checkCounts("after Add nullptr");

        // ORIGINAL-BUG (0xc6763a): calling origGet on a stored nullptr dereferences null; test our guard directly.
        auto *outB = reinterpret_cast<cIGZMessageQueue2 *>(0x12345678);
        if (b.GetMessageQueue(ids[5], &outB) || outB != nullptr) ctx.Fail("Get on stored nullptr should return false");

        bool ca = origRemAll(a);
        bool cb = b.RemoveAllMessageQueues();
        if (ca != cb || !ca) ctx.Fail("RemoveAll failed");
        checkCounts("after RemoveAll");

        // RemoveAll on already-empty map still returns true.
        if (!origRemAll(a) || !b.RemoveAllMessageQueues()) ctx.Fail("RemoveAll empty failed");
        checkCounts("after RemoveAll empty");
    }

    origDtor(a);
}
