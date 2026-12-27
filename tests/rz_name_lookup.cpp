// Differential tests for src/rz/cRZNameLookup.{h,cpp} (lane 261215b).
#include "difftest.h"
#include "game/game.h"
#include "rz/cRZNameLookup.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <list>
#include <new>
#include <random>
#include <set>

namespace {

constexpr size_t kMargin = 8;

uint32_t WordAt(const uint8_t *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, p + off, sizeof(v));
    return v;
}

class FakeCallback final : public cIGZMessageTarget2 {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    bool DoMessage(void *) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override
    {
        ++mReleaseCalls;
        return mRefs > 0 ? --mRefs : 0;
    }

    uint32_t mRefs = 1;
    uint32_t mReleaseCalls = 0;
};

// Scoped initializer for the global pending-lookup queue (0x10f4ff0) and lock (0x10f4ff8) in the image.
class LookupGlobalScope {
public:
    explicit LookupGlobalScope(difftest::Context &ctx)
        : mQueue(ctx.image.At<std::list<RZNameLookupEntry>>(cRZNameLookup::kQueueRva)),
          mLock(ctx.image.At<cRZCriticalSection>(cRZNameLookup::kLockRva))
    {
        std::memcpy(mSavedQueue, mQueue, sizeof(mSavedQueue));
        std::memcpy(mSavedLock, mLock, sizeof(mSavedLock));
        ::new (mQueue) std::list<RZNameLookupEntry>();
        ::new (mLock) cRZCriticalSection();
    }

    ~LookupGlobalScope()
    {
        mQueue->~list();
        mLock->~cRZCriticalSection();
        std::memcpy(mQueue, mSavedQueue, sizeof(mSavedQueue));
        std::memcpy(mLock, mSavedLock, sizeof(mSavedLock));
    }

    std::list<RZNameLookupEntry> *mQueue;
    cRZCriticalSection *mLock;
    uint8_t mSavedQueue[sizeof(std::list<RZNameLookupEntry>)];
    uint8_t mSavedLock[sizeof(cRZCriticalSection)];
};

void PushEntry(std::list<RZNameLookupEntry> &queue, cRZNameLookup *owner, uint32_t id, const char *name,
               cIGZMessageTarget2 *cb)
{
    queue.emplace_back();
    auto &e = queue.back();
    e.mOwner = owner;
    e.mRequestId = id;
    e.mName.FromChar(name);
    e.mUnused28 = 0;
    e.mCallback = cb;
    e.mUnused30[0] = 0;
    e.mUnused30[1] = 0;
}

} // namespace

DIFF_TEST(cRZNameLookup_ConstructAndSlots, 0x998f2c)
{
    LookupGlobalScope globals(ctx);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x998f2c);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x998fc0);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x99902a);
    auto origInit = ctx.Original<bool(__thiscall *)(void *)>(0x98f811);
    auto origShutdown = ctx.Original<bool(__thiscall *)(void *)>(0x9995a8);
    auto origAddRef = ctx.Original<uint32_t(__thiscall *)(void *)>(0x145260);
    auto origRelease = ctx.Original<uint32_t(__thiscall *)(void *)>(0x97c532);

    std::mt19937 rng(0x998f2c);
    for (int i = 0; i < 12; ++i) {
        ++ctx.cases;
        alignas(8) uint8_t buf[2][sizeof(cRZNameLookup) + 2 * kMargin];
        for (auto &b : buf[0]) b = static_cast<uint8_t>(rng());
        std::memcpy(buf[1], buf[0], sizeof(buf[0]));

        void *ra = origCtor(buf[0] + kMargin);
        void *rb = cRZNameLookupAdapters::Construct(buf[1] + kMargin, nullptr);
        if (ra != buf[0] + kMargin || rb != buf[1] + kMargin) ctx.Fail("case %d: ctor return", i);

        auto *a = reinterpret_cast<cRZNameLookup *>(buf[0] + kMargin);
        auto *b = reinterpret_cast<cRZNameLookup *>(buf[1] + kMargin);

        if (!vtpair::IsTableOf(WordAt(buf[0], kMargin), vtpair::Side::Original, cRZNameLookup::kVTable) ||
            !vtpair::IsTableOf(WordAt(buf[1], kMargin), vtpair::Side::Ours, cRZNameLookup::kVTable)) {
            ctx.Fail("case %d: vtable mismatch", i);
        }
        if (a->mInitialized != b->mInitialized || a->mInitialized || a->mRefCount != b->mRefCount ||
            a->mRefCount != 0 || a->mUnused0C != b->mUnused0C || a->mUnused0C != 0 ||
            a->mUnused10 != b->mUnused10 || a->mUnused10 != 10 ||
            a->mUnused14 != b->mUnused14 || a->mUnused14 != 1800 ||
            a->mPendingRequests.size() != b->mPendingRequests.size() || !b->mPendingRequests.empty()) {
            ctx.Fail("case %d: initial fields differ", i);
        }

        // Test Shutdown while uninitialized (no-op, returns true).
        if (origShutdown(a) != b->Shutdown() || a->mInitialized != b->mInitialized) {
            ctx.Fail("case %d: uninit shutdown differs", i);
        }

        // Test Init (uninitialized -> initialized, and already initialized -> stays true).
        if (origInit(a) != b->Init() || !a->mInitialized || !b->mInitialized) {
            ctx.Fail("case %d: first Init differs", i);
        }
        if (origInit(a) != b->Init() || !a->mInitialized || !b->mInitialized) {
            ctx.Fail("case %d: second Init differs", i);
        }

        // Test AddRef / Release (> 1).
        if (origAddRef(a) != b->AddRef() || origAddRef(a) != b->AddRef() || a->mRefCount != 2 || b->mRefCount != 2) {
            ctx.Fail("case %d: AddRef differs", i);
        }
        if (origRelease(a) != b->Release() || a->mRefCount != 1 || b->mRefCount != 1) {
            ctx.Fail("case %d: Release > 1 differs", i);
        }

        if ((i & 1) == 0) {
            origDtor(a);
            cRZNameLookupAdapters::Destruct(b, nullptr);
        } else {
            void *da = origDelDtor(a, 0);
            void *db = cRZNameLookupAdapters::DeletingDestructor(b, nullptr, 0);
            if (da != a || db != b) ctx.Fail("case %d: deldtor(0) return", i);
        }
        if (a->mInitialized || b->mInitialized) ctx.Fail("case %d: dtor did not clear mInitialized", i);
        if (std::memcmp(buf[0], buf[1], kMargin) != 0 ||
            std::memcmp(buf[0] + kMargin + sizeof(cRZNameLookup), buf[1] + kMargin + sizeof(cRZNameLookup), kMargin) !=
                0) {
            ctx.Fail("case %d: margins clobbered", i);
        }
    }

    // Deleting dtor (flags = 1) and Release hitting 1 -> deletes heap object.
    {
        ++ctx.cases;
        auto *ha = static_cast<cRZNameLookup *>(::operator new(sizeof(cRZNameLookup)));
        origCtor(ha);
        if (origDelDtor(ha, 1) != ha) ctx.Fail("orig deldtor(1) return");

        auto *hb = new cRZNameLookup();
        if (cRZNameLookupAdapters::DeletingDestructor(hb, nullptr, 1) != hb) ctx.Fail("ours deldtor(1) return");

        auto *hc = new cRZNameLookup();
        hc->AddRef();
        if (hc->Release() != 0) ctx.Fail("ours Release(1->0) should return 0");
    }
}

DIFF_TEST(cRZNameLookup_CancelAndShutdown, 0x9994e7)
{
    LookupGlobalScope globals(ctx);
    auto origCancelOne = ctx.Original<bool(__cdecl *)(uint32_t)>(0x9994e7);
    auto origCancelMany = ctx.Original<uint32_t(__cdecl *)(std::set<uint32_t> *)>(0x999556);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x998f2c);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x998fc0);
    auto origShutdown = ctx.Original<bool(__thiscall *)(void *)>(0x9995a8);

    // 1. CancelRequest on empty queue -> false.
    {
        ++ctx.cases;
        bool ra = origCancelOne(100u);
        bool rb = cRZNameLookup::CancelRequest(100u);
        if (ra != rb || ra) ctx.Fail("empty CancelRequest should return false");
    }

    // 2. CancelRequest: matching with cb + owner, matching with null cb + owner, matching with cb + null owner,
    //    and non-matching id.
    for (int variant = 0; variant < 4; ++variant) {
        ++ctx.cases;
        bool results[2] = {};
        uint32_t cbCalls[2] = {};
        uint32_t ownerRefs[2] = {};
        size_t remSize[2] = {};

        for (int side = 0; side < 2; ++side) {
            globals.mQueue->clear();
            FakeCallback cb;
            cb.mRefs = 3;
            cRZNameLookup owner;
            owner.mRefCount = 5;

            PushEntry(*globals.mQueue, &owner, 10u, "first.example.com", &cb);
            cRZNameLookup *targetOwner = (variant == 2) ? nullptr : &owner;
            cIGZMessageTarget2 *targetCb = (variant == 1) ? nullptr : &cb;
            PushEntry(*globals.mQueue, targetOwner, 20u, "target.example.com", targetCb);
            PushEntry(*globals.mQueue, &owner, 30u, "third.example.com", &cb);

            const uint32_t queryId = (variant == 3) ? 999u : 20u;
            results[side] = side == 0 ? origCancelOne(queryId) : cRZNameLookup::CancelRequest(queryId);
            cbCalls[side] = cb.mReleaseCalls;
            ownerRefs[side] = owner.mRefCount;
            remSize[side] = globals.mQueue->size();
            globals.mQueue->clear();
        }
        if (results[0] != results[1] || cbCalls[0] != cbCalls[1] || ownerRefs[0] != ownerRefs[1] ||
            remSize[0] != remSize[1]) {
            ctx.Fail("CancelRequest variant %d: ret %d/%d cb %u/%u owner %u/%u rem %u/%u", variant, results[0],
                     results[1], cbCalls[0], cbCalls[1], ownerRefs[0], ownerRefs[1], remSize[0], remSize[1]);
        }
    }

    // 3. CancelRequests + Shutdown with multiple pending IDs (some present with cb, some null cb, some missing).
    {
        ++ctx.cases;
        uint32_t cancelRet[2] = {};
        uint32_t cbCalls[2] = {};
        uint32_t ownerRefs[2] = {};
        size_t remQueue[2] = {};
        size_t remPending[2] = {};
        bool initAfter[2] = {};
        bool shutRet[2] = {};

        for (int side = 0; side < 2; ++side) {
            globals.mQueue->clear();
            FakeCallback cb1, cb2;
            cb1.mRefs = 4;
            cb2.mRefs = 4;

            alignas(8) uint8_t mem[sizeof(cRZNameLookup)];
            cRZNameLookup *obj = nullptr;
            if (side == 0) {
                origCtor(mem);
                obj = reinterpret_cast<cRZNameLookup *>(mem);
            } else {
                obj = cRZNameLookupAdapters::Construct(mem, nullptr);
            }
            obj->mInitialized = true;
            obj->mRefCount = 10;
            obj->mPendingRequests.insert(1u);
            obj->mPendingRequests.insert(2u);
            obj->mPendingRequests.insert(3u);
            obj->mPendingRequests.insert(4u);

            PushEntry(*globals.mQueue, obj, 1u, "a.example", &cb1);
            PushEntry(*globals.mQueue, obj, 2u, "b.example", nullptr);
            PushEntry(*globals.mQueue, obj, 3u, "c.example", &cb2);
            PushEntry(*globals.mQueue, obj, 99u, "keep.example", &cb1);

            std::set<uint32_t> subset = {1u, 999u};
            cancelRet[side] = side == 0 ? origCancelMany(&subset) : cRZNameLookup::CancelRequests(&subset);

            shutRet[side] = side == 0 ? origShutdown(obj) : obj->Shutdown();
            cbCalls[side] = cb1.mReleaseCalls * 10 + cb2.mReleaseCalls;
            ownerRefs[side] = obj->mRefCount;
            remQueue[side] = globals.mQueue->size();
            remPending[side] = obj->mPendingRequests.size();
            initAfter[side] = obj->mInitialized;

            if (side == 0) {
                origDtor(obj);
            } else {
                cRZNameLookupAdapters::Destruct(obj, nullptr);
            }
            globals.mQueue->clear();
        }
        if (cancelRet[0] != cancelRet[1] || cancelRet[0] != 1 || shutRet[0] != shutRet[1] || !shutRet[0] ||
            cbCalls[0] != cbCalls[1] || ownerRefs[0] != ownerRefs[1] || remQueue[0] != remQueue[1] ||
            remQueue[0] != 1 || remPending[0] != remPending[1] || remPending[0] != 0 ||
            initAfter[0] != initAfter[1] || initAfter[0]) {
            ctx.Fail("CancelRequests/Shutdown mismatch");
        }
    }
}
