// Differential tests for cTSUIToolHotKeyFilter (src/ui/cTSUIToolHotKeyFilter.*, standalone shape):
//   - 0x5b7a9c RegisterUIToolHotKeyFilter (sole creator, hooked)
//   - 0x5b794a QueryInterface (+0 slot 0)
//   - 0x5b639f FilterMessage (+0 slot 3)
//   - 0x5b61c3 deleting destructor (+0)
//   - 0x5b61e5 deleting destructor adjustor thunk (+4 slot 0)
//   - 0x5b7988 Release adjustor thunk (+4 slot 1)
//
// Also exercises the remaining inherited/folded slots (+0 AddRef/Release, +4 AddRef/RemoveRef/RefCount) and both
// vtable pairs (0xdd87d8 / 0xdd87ec, registered in tests/vt_pairs.cpp).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWin.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "ts_services_fixture.h"
#include "ui/cTSUIToolHotKeyFilter.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

namespace {

using RegisterFn = void(__cdecl *)();
using QueryInterfaceFn = uint32_t(__thiscall *)(void *, uint32_t, void **);
using FilterMessageFn = uint32_t(__thiscall *)(void *, void *, WindowMessage *);
using DeletingDtorFn = void *(__thiscall *)(void *, uint32_t);
using RefFn = uint32_t(__thiscall *)(void *);

template <class T> struct ScopedRestore {
    T *ptr;
    T saved;
    explicit ScopedRestore(T *p, T value) : ptr(p), saved(*p) { *ptr = value; }
    ~ScopedRestore() { *ptr = saved; }
    ScopedRestore(const ScopedRestore &) = delete;
    ScopedRestore &operator=(const ScopedRestore &) = delete;
};

struct RawSlotEvent {
    uint32_t tag;
    uint32_t arg;
};

// Minimal fake cIGZWinMgr supporting only QueryInterface, AddRef, Release, and AddMessageHook (slot 40).
struct FakeWinMgr {
    static constexpr size_t kSlotCount = 41;
    void **vt;
    uint32_t refCount = 0;
    cIGZUnknown *hooked = nullptr;
    bool throwOnAddHook = false;
    bool releaseHookOnAdd = false;
    std::vector<RawSlotEvent> *log = nullptr;

    static void *sVtable[kSlotCount];

    static void Record(FakeWinMgr *self, uint32_t tag, uint32_t arg = 0)
    {
        if (self->log) self->log->push_back({tag, arg});
    }

    static bool __fastcall QueryInterface(FakeWinMgr *self, void *, uint32_t, void **out)
    {
        *out = self;
        AddRef(self);
        return true;
    }
    static uint32_t __fastcall AddRef(FakeWinMgr *self)
    {
        Record(self, 0x101);
        return ++self->refCount;
    }
    static uint32_t __fastcall Release(FakeWinMgr *self)
    {
        Record(self, 0x102);
        return self->refCount > 0 ? --self->refCount : 0;
    }
    static void __fastcall AddMessageHook(FakeWinMgr *self, void *, cIGZUnknown *hook)
    {
        Record(self, 0x128, hook != nullptr ? 1u : 0u);
        if (self->throwOnAddHook) throw 77;
        if (hook && !self->releaseHookOnAdd) {
            hook->AddRef();
            self->hooked = hook;
        }
    }

    FakeWinMgr()
    {
        for (size_t i = 0; i < kSlotCount; ++i) sVtable[i] = nullptr;
        sVtable[0] = reinterpret_cast<void *>(&QueryInterface);
        sVtable[1] = reinterpret_cast<void *>(&AddRef);
        sVtable[2] = reinterpret_cast<void *>(&Release);
        sVtable[40] = reinterpret_cast<void *>(&AddMessageHook);
        vt = sVtable;
    }
};
void *FakeWinMgr::sVtable[FakeWinMgr::kSlotCount] = {};

// Minimal fake framework (global 0x10c9378) answering slot 5 (GetSystemService) for cIGZWinMgr.
struct FakeFramework {
    static constexpr size_t kSlotCount = 6;
    void **vt;
    FakeWinMgr *winMgr = nullptr;
    std::vector<RawSlotEvent> *log = nullptr;

    static void *sVtable[kSlotCount];

    static bool __fastcall GetSystemService(FakeFramework *self, void *, uint32_t sid, uint32_t iid, void **out)
    {
        if (self->log) {
            self->log->push_back({0x205, sid});
            self->log->push_back({0x206, iid});
        }
        if (sid == cGZWinMgrBase::kServiceId && iid == cIGZWinMgr::kIid && self->winMgr) {
            FakeWinMgr::AddRef(self->winMgr);
            *out = self->winMgr;
            return true;
        }
        *out = nullptr;
        return false;
    }

    FakeFramework()
    {
        for (size_t i = 0; i < kSlotCount; ++i) sVtable[i] = nullptr;
        sVtable[5] = reinterpret_cast<void *>(&GetSystemService);
        vt = sVtable;
    }
};
void *FakeFramework::sVtable[FakeFramework::kSlotCount] = {};

// Minimal fake cIGZMessageServer2 answering slot 3 (MessageSend).
struct FakeMessageServer {
    static constexpr size_t kSlotCount = 4;
    void **vt;
    bool throwOnSend = false;
    std::vector<uint32_t> sentTypes;
    std::vector<uint32_t> sentRefCounts;

    static void *sVtable[kSlotCount];

    static bool __fastcall MessageSend(FakeMessageServer *self, void *, cRZMessage2Standard *msg)
    {
        self->sentTypes.push_back(msg ? msg->GetType() : 0xbad00000u);
        self->sentRefCounts.push_back(msg ? msg->mRefCount : 0u);
        if (self->throwOnSend) throw 91;
        return true;
    }

    FakeMessageServer()
    {
        for (size_t i = 0; i < kSlotCount; ++i) sVtable[i] = nullptr;
        sVtable[3] = reinterpret_cast<void *>(&MessageSend);
        vt = sVtable;
    }
};
void *FakeMessageServer::sVtable[FakeMessageServer::kSlotCount] = {};

void *SlotOf(const void *obj, unsigned slot)
{
    void **vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return vt[slot];
}

// Constructs a filter via the game's original RegisterUIToolHotKeyFilter (0x5b7a9c) or ours, capturing the hooked
// object with its vtables intact (refCount == 1 held by winMgr).
cTSUIToolHotKeyFilter *CreateFilter(difftest::Context &ctx, bool ours, FakeWinMgr &winMgr, FakeFramework &fw,
                                    std::vector<RawSlotEvent> *log = nullptr)
{
    winMgr = FakeWinMgr{};
    winMgr.log = log;
    fw = FakeFramework{};
    fw.winMgr = &winMgr;
    fw.log = log;
    ScopedRestore<void *> restoreFw(ctx.image.At<void *>(0x10c9378), &fw);
    if (ours) RegisterUIToolHotKeyFilter();
    else ctx.Original<RegisterFn>(0x5b7a9c)();
    return static_cast<cTSUIToolHotKeyFilter *>(winMgr.hooked);
}

void CheckDeleteCall(difftest::Context &ctx, const char *label, const shape::DeleteRecorder &rec, void *expectedPtr)
{
    if (rec.Count() != 1) {
        ctx.Fail("%s: expected 1 delete, got %d", label, rec.Count());
        return;
    }
    if (!rec.Is(0, expectedPtr, cTSUIToolHotKeyFilter::kSize)) {
        ctx.Fail("%s: delete mismatch block=%p (expected %p) size=0x%x (expected 0x%x)", label, rec.At(0).block,
                 expectedPtr, rec.At(0).size, cTSUIToolHotKeyFilter::kSize);
    }
}

void CheckNoDeleteCall(difftest::Context &ctx, const char *label, const shape::DeleteRecorder &rec)
{
    if (rec.Count() != 0) ctx.Fail("%s: expected 0 deletes, got %d", label, rec.Count());
}

} // namespace

DIFF_TEST(UIToolHotKeyFilter_RegisterAndLifetime, 0x5b7a9c)
{
    for (int mode = 0; mode < 2; ++mode) {
        ++ctx.cases;
        const bool throwMode = (mode == 1);
        struct Result {
            std::vector<RawSlotEvent> log;
            uint32_t winMgrRefAfter = 0;
            uint32_t filterRefAfter = 0;
            uint32_t filterVt0 = 0;
            uint32_t filterVt4 = 0;
            bool threw = false;
            int thrownValue = 0;
            int deleteCount = 0;
            uint32_t deleteSize = 0;
            long long allocDelta = 0;
            bool hookOwnedByWinMgr = false;
        };

        auto runSide = [&](bool ours) -> Result {
            Result r;
            r.log.reserve(16);
            FakeWinMgr winMgr;
            winMgr.log = &r.log;
            winMgr.throwOnAddHook = throwMode;
            FakeFramework fw;
            fw.winMgr = &winMgr;
            fw.log = &r.log;
            ScopedRestore<void *> restoreFw(ctx.image.At<void *>(0x10c9378), &fw);

            difftest::AllocationCounter allocs;
            shape::DeleteRecorder deletes;
            const long long beforeBlocks = allocs.Blocks();
            deletes.Begin();
            try {
                if (ours) RegisterUIToolHotKeyFilter();
                else ctx.Original<RegisterFn>(0x5b7a9c)();
            } catch (int v) {
                r.threw = true;
                r.thrownValue = v;
            }
            deletes.End();

            r.winMgrRefAfter = winMgr.refCount;
            r.hookOwnedByWinMgr = (winMgr.hooked != nullptr);
            if (winMgr.hooked) {
                r.filterVt0 = vtpair::WordAt(winMgr.hooked, 0);
                r.filterVt4 = vtpair::WordAt(winMgr.hooked, 4);
                r.filterRefAfter = reinterpret_cast<RefFn>(SlotOf(reinterpret_cast<uint8_t *>(winMgr.hooked) + 4, 4))(
                    reinterpret_cast<uint8_t *>(winMgr.hooked) + 4);
                deletes.Begin();
                winMgr.hooked->Release();
                deletes.End();
                winMgr.hooked = nullptr;
            }
            r.deleteCount = deletes.Count();
            if (deletes.Count() > 0) r.deleteSize = deletes.At(0).size;
            deletes.Release();
            r.allocDelta = allocs.Blocks() - beforeBlocks;
            return r;
        };

        const Result orig = runSide(false);
        const Result ours = runSide(true);

        if (orig.threw != ours.threw || orig.thrownValue != ours.thrownValue)
            ctx.Fail("mode %d: throw mismatch orig=(%d,%d) ours=(%d,%d)", mode, orig.threw, orig.thrownValue, ours.threw,
                     ours.thrownValue);
        if (orig.log.size() != ours.log.size()) {
            ctx.Fail("mode %d: log size mismatch orig=%zu ours=%zu", mode, orig.log.size(), ours.log.size());
            return;
        }
        for (size_t i = 0; i < orig.log.size(); ++i) {
            if (orig.log[i].tag != ours.log[i].tag || orig.log[i].arg != ours.log[i].arg)
                ctx.Fail("mode %d: log[%zu] orig=(0x%x,0x%x) ours=(0x%x,0x%x)", mode, i, orig.log[i].tag,
                         orig.log[i].arg, ours.log[i].tag, ours.log[i].arg);
        }
        if (orig.winMgrRefAfter != ours.winMgrRefAfter || orig.winMgrRefAfter != 0)
            ctx.Fail("mode %d: winMgr refAfter orig=%u ours=%u", mode, orig.winMgrRefAfter, ours.winMgrRefAfter);
        if (orig.filterRefAfter != ours.filterRefAfter)
            ctx.Fail("mode %d: filter refAfter orig=%u ours=%u", mode, orig.filterRefAfter, ours.filterRefAfter);
        if (orig.hookOwnedByWinMgr != ours.hookOwnedByWinMgr)
            ctx.Fail("mode %d: hookOwned mismatch", mode);
        if (!throwMode) {
            if (!vtpair::IsTableOf(orig.filterVt0, vtpair::Side::Original, cTSUIToolHotKeyFilter::kFilterVTable) ||
                !vtpair::IsTableOf(ours.filterVt0, vtpair::Side::Ours, cTSUIToolHotKeyFilter::kFilterVTable))
                ctx.Fail("mode %d: +0 vtable mismatch orig=0x%x ours=0x%x", mode, orig.filterVt0, ours.filterVt0);
            if (!vtpair::IsTableOf(orig.filterVt4, vtpair::Side::Original, cTSUIToolHotKeyFilter::kRefCountVTable) ||
                !vtpair::IsTableOf(ours.filterVt4, vtpair::Side::Ours, cTSUIToolHotKeyFilter::kRefCountVTable))
                ctx.Fail("mode %d: +4 vtable mismatch orig=0x%x ours=0x%x", mode, orig.filterVt4, ours.filterVt4);
        }
        if (orig.deleteCount != 1 || ours.deleteCount != 1 || orig.deleteSize != cTSUIToolHotKeyFilter::kSize ||
            ours.deleteSize != cTSUIToolHotKeyFilter::kSize)
            ctx.Fail("mode %d: delete mismatch orig=(%d,0x%x) ours=(%d,0x%x)", mode, orig.deleteCount, orig.deleteSize,
                     ours.deleteCount, ours.deleteSize);
        if (orig.allocDelta != 0 || ours.allocDelta != 0)
            ctx.Fail("mode %d: leak orig=%lld ours=%lld", mode, orig.allocDelta, ours.allocDelta);
    }
}

DIFF_TEST(UIToolHotKeyFilter_QueryInterfaceAndRefs, 0x5b794a)
{
    ++ctx.cases;
    FakeWinMgr winMgrOrig, winMgrOurs;
    FakeFramework fwOrig, fwOurs;
    cTSUIToolHotKeyFilter *const orig = CreateFilter(ctx, false, winMgrOrig, fwOrig);
    cTSUIToolHotKeyFilter *const ours = CreateFilter(ctx, true, winMgrOurs, fwOurs);
    if (!orig || !ours) {
        ctx.Fail("failed to construct filters");
        return;
    }

    auto *const origPlus4 = reinterpret_cast<uint8_t *>(orig) + 4;
    auto *const oursPlus4 = reinterpret_cast<uint8_t *>(ours) + 4;

    const uint32_t iids[] = {1u, cIGZWinMessageFilter::kIid, 0u, 2u, 0xc6ae7084u, 0xc6ae7086u, 0xffffffffu};
    for (uint32_t iid : iids) {
        void *origOut = reinterpret_cast<void *>(uintptr_t(0xdeadbeefu));
        void *oursOut = reinterpret_cast<void *>(uintptr_t(0xdeadbeefu));
        const uint32_t origRet = reinterpret_cast<QueryInterfaceFn>(SlotOf(orig, 0))(orig, iid, &origOut);
        const uint32_t oursRet = reinterpret_cast<QueryInterfaceFn>(SlotOf(ours, 0))(ours, iid, &oursOut);
        if ((origRet & 0xffu) != (oursRet & 0xffu))
            ctx.Fail("QI(0x%x) al mismatch orig=0x%x ours=0x%x", iid, origRet, oursRet);
        const bool expectHit = (iid == 1u || iid == cIGZWinMessageFilter::kIid);
        if (expectHit) {
            if (origOut != orig || oursOut != ours)
                ctx.Fail("QI(0x%x) out mismatch orig=%p(%p) ours=%p(%p)", iid, origOut, orig, oursOut, ours);
            const uint32_t origRel = reinterpret_cast<RefFn>(SlotOf(orig, 2))(orig);
            const uint32_t oursRel = reinterpret_cast<RefFn>(SlotOf(ours, 2))(ours);
            if (origRel != oursRel) ctx.Fail("QI(0x%x) post-release mismatch orig=%u ours=%u", iid, origRel, oursRel);
        } else if (origOut != nullptr || oursOut != nullptr) {
            ctx.Fail("QI(0x%x) miss did not clear out orig=%p ours=%p", iid, origOut, oursOut);
        }
    }

    // Exercise +0 AddRef/Release and +4 AddRef/Release/RemoveRef/RefCount.
    const auto checkRef = [&](const char *label, uint32_t o, uint32_t u) {
        if (o != u) ctx.Fail("%s mismatch orig=%u ours=%u", label, o, u);
    };
    checkRef("p0.AddRef", reinterpret_cast<RefFn>(SlotOf(orig, 1))(orig),
             reinterpret_cast<RefFn>(SlotOf(ours, 1))(ours));
    checkRef("p4.AddRef", reinterpret_cast<RefFn>(SlotOf(origPlus4, 2))(origPlus4),
             reinterpret_cast<RefFn>(SlotOf(oursPlus4, 2))(oursPlus4));
    checkRef("p4.RefCount", reinterpret_cast<RefFn>(SlotOf(origPlus4, 4))(origPlus4),
             reinterpret_cast<RefFn>(SlotOf(oursPlus4, 4))(oursPlus4));
    checkRef("p4.Release", reinterpret_cast<RefFn>(SlotOf(origPlus4, 1))(origPlus4),
             reinterpret_cast<RefFn>(SlotOf(oursPlus4, 1))(oursPlus4));
    checkRef("p4.RemoveRef", reinterpret_cast<RefFn>(SlotOf(origPlus4, 3))(origPlus4),
             reinterpret_cast<RefFn>(SlotOf(oursPlus4, 3))(oursPlus4));
    checkRef("p4.RefCount2", reinterpret_cast<RefFn>(SlotOf(origPlus4, 4))(origPlus4),
             reinterpret_cast<RefFn>(SlotOf(oursPlus4, 4))(oursPlus4));

    // Final release via +4 slot 1 (0x5b7988 thunk) with refCount == 1 frees the +0 block (0xc bytes).
    shape::DeleteRecorder deletes;
    deletes.Begin();
    const uint32_t origLast = reinterpret_cast<RefFn>(SlotOf(origPlus4, 1))(origPlus4);
    deletes.End();
    CheckDeleteCall(ctx, "orig p4.Release(final)", deletes, orig);
    deletes.Release();

    deletes.Begin();
    const uint32_t oursLast = reinterpret_cast<RefFn>(SlotOf(oursPlus4, 1))(oursPlus4);
    deletes.End();
    CheckDeleteCall(ctx, "ours p4.Release(final)", deletes, ours);
    deletes.Release();
    checkRef("p4.Release(final)", origLast, oursLast);
}

DIFF_TEST(UIToolHotKeyFilter_DeletingDestructors, 0x5b61c3)
{
    auto testFlags = [&](bool usePlus4Thunk, uint32_t flags) {
        ++ctx.cases;
        FakeWinMgr winMgrOrig, winMgrOurs;
        FakeFramework fwOrig, fwOurs;
        cTSUIToolHotKeyFilter *const orig = CreateFilter(ctx, false, winMgrOrig, fwOrig);
        cTSUIToolHotKeyFilter *const ours = CreateFilter(ctx, true, winMgrOurs, fwOurs);
        if (!orig || !ours) {
            ctx.Fail("failed to construct filters");
            return;
        }

        auto *const origPlus4 = reinterpret_cast<uint8_t *>(orig) + 4;
        auto *const oursPlus4 = reinterpret_cast<uint8_t *>(ours) + 4;

        shape::DeleteRecorder deletes;
        deletes.Begin();
        void *origRet = nullptr;
        if (usePlus4Thunk) origRet = reinterpret_cast<DeletingDtorFn>(SlotOf(origPlus4, 0))(origPlus4, flags);
        else origRet = ctx.Original<DeletingDtorFn>(0x5b61c3)(orig, flags);
        deletes.End();
        const char *const label = usePlus4Thunk ? "p4.DeletingDtor" : "p0.DeletingDtor";
        if (origRet != orig) ctx.Fail("%s(flags=%u): orig return %p != %p", label, flags, origRet, orig);
        if (flags & 1u) CheckDeleteCall(ctx, label, deletes, orig);
        else CheckNoDeleteCall(ctx, label, deletes);
        if (!(flags & 1u)) {
            const uint32_t vt = vtpair::WordAt(orig, 4);
            if (!vtpair::IsTableOf(vt, vtpair::Side::Original, cRZRefCount::kVTable))
                ctx.Fail("%s(flags=%u): orig +4 vtable 0x%x != cRZRefCount", label, flags, vt);
        }
        deletes.Release();

        deletes.Begin();
        if (usePlus4Thunk) {
            void *const oursRet = reinterpret_cast<DeletingDtorFn>(SlotOf(oursPlus4, 0))(oursPlus4, flags);
            if (oursRet != ours) ctx.Fail("%s(flags=%u): ours return %p != %p", label, flags, oursRet, ours);
        } else if (flags & 1u) {
            delete ours;
        } else {
            ours->~cTSUIToolHotKeyFilter();
        }
        deletes.End();
        if (flags & 1u) {
            CheckDeleteCall(ctx, label, deletes, ours);
        } else {
            // Direct ~cTSUIToolHotKeyFilter() never frees; the deleting dtor runs via the +4 thunk.
            CheckNoDeleteCall(ctx, label, deletes);
            const uint32_t vt = vtpair::WordAt(ours, 4);
            if (!vtpair::IsTableOf(vt, vtpair::Side::Ours, cRZRefCount::kVTable))
                ctx.Fail("%s(flags=%u): ours +4 vtable 0x%x != cRZRefCount", label, flags, vt);
        }
        deletes.Release();

        if (!(flags & 1u)) {
            ::operator delete(orig, cTSUIToolHotKeyFilter::kSize);
            ::operator delete(ours, cTSUIToolHotKeyFilter::kSize);
        }
    };

    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        testFlags(false, flags);
        testFlags(true, flags);
    }
}

DIFF_TEST(UIToolHotKeyFilter_ReleaseThunkAtZero, 0x5b7988)
{
    ++ctx.cases;
    FakeWinMgr winMgrOrig, winMgrOurs;
    FakeFramework fwOrig, fwOurs;
    cTSUIToolHotKeyFilter *const orig = CreateFilter(ctx, false, winMgrOrig, fwOrig);
    cTSUIToolHotKeyFilter *const ours = CreateFilter(ctx, true, winMgrOurs, fwOurs);
    if (!orig || !ours) {
        ctx.Fail("failed to construct filters");
        return;
    }
    // Drop count from 1 to 0 via RemoveRef (does not delete), then call +4 Release thunk at count == 0.
    auto *const origPlus4 = reinterpret_cast<uint8_t *>(orig) + 4;
    auto *const oursPlus4 = reinterpret_cast<uint8_t *>(ours) + 4;
    reinterpret_cast<RefFn>(SlotOf(origPlus4, 3))(origPlus4);
    reinterpret_cast<RefFn>(SlotOf(oursPlus4, 3))(oursPlus4);

    shape::DeleteRecorder deletes;
    deletes.Begin();
    const uint32_t origRet = reinterpret_cast<RefFn>(SlotOf(origPlus4, 1))(origPlus4);
    deletes.End();
    CheckDeleteCall(ctx, "orig p4.Release(0)", deletes, orig);
    deletes.Release();

    deletes.Begin();
    const uint32_t oursRet = reinterpret_cast<RefFn>(SlotOf(oursPlus4, 1))(oursPlus4);
    deletes.End();
    CheckDeleteCall(ctx, "ours p4.Release(0)", deletes, ours);
    deletes.Release();

    if (origRet != oursRet || origRet != 0)
        ctx.Fail("p4.Release(0) mismatch orig=%u ours=%u", origRet, oursRet);
}

DIFF_TEST(UIToolHotKeyFilter_FilterMessage, 0x5b639f)
{
    ++ctx.cases;
    svcfx::AllocatorScope allocator;
    FakeWinMgr winMgrOrig, winMgrOurs;
    FakeFramework fwOrig, fwOurs;
    cTSUIToolHotKeyFilter *const orig = CreateFilter(ctx, false, winMgrOrig, fwOrig);
    cTSUIToolHotKeyFilter *const ours = CreateFilter(ctx, true, winMgrOurs, fwOurs);
    if (!orig || !ours) {
        ctx.Fail("failed to construct filters");
        return;
    }

    struct Step {
        bool initialFlag;
        uint32_t msgId;
        int32_t eventType;
        uint32_t key;
        uint32_t mod;
        bool throwOnSend;
    };

    const Step cases[] = {
        // Non-key messages (both flag states)
        {false, 0u, 5, 0xd, 4u, false},
        {true, 0u, 5, 0xd, 4u, false},
        {false, 5u, 5, 0xd, 4u, false},
        {false, 6u, 6, 0xd, 0u, false},
        {false, 0x19u, 5, 0xd, 4u, false},
        {true, 0x1bu, 6, 0xd, 0u, false},
        {false, 0x1cu, 5, 0xd, 4u, false},
        {false, 0xffffffffu, 5, 0xd, 4u, false},
        // kMsgKey with other event types
        {false, 0x1au, 0, 0xd, 4u, false},
        {true, 0x1au, 4, 0xd, 4u, false},
        {true, 0x1au, 7, 0xd, 4u, false},
        {false, 0x1au, -1, 0xd, 4u, false},
        // KeyDown mismatches (wrong key, wrong modifier including bitmask traps)
        {false, 0x1au, 5, 0u, 4u, false},
        {false, 0x1au, 5, 0xc, 4u, false},
        {false, 0x1au, 5, 0xe, 4u, false},
        {false, 0x1au, 5, 0x20, 4u, false},
        {false, 0x1au, 5, 0xffffffffu, 4u, false},
        {false, 0x1au, 5, 0xd, 0u, false},
        {false, 0x1au, 5, 0xd, 1u, false},
        {false, 0x1au, 5, 0xd, 2u, false},
        {false, 0x1au, 5, 0xd, 3u, false},
        {false, 0x1au, 5, 0xd, 5u, false},
        {false, 0x1au, 5, 0xd, 8u, false},
        {false, 0x1au, 5, 0xd, 0xcu, false},
        {false, 0x1au, 5, 0xd, 0xffffffffu, false},
        // KeyDown Alt+Enter: first press sends & consumes; repeat consumes without sending
        {false, 0x1au, 5, 0xd, 4u, false},
        {true, 0x1au, 5, 0xd, 4u, false},
        // KeyDown Alt+Enter: exception during MessageSend releases message and leaves flag false
        {false, 0x1au, 5, 0xd, 4u, true},
        // KeyUp: non-Enter leaves flag untouched; Enter clears flag regardless of modifier
        {true, 0x1au, 6, 0u, 0u, false},
        {true, 0x1au, 6, 0xc, 4u, false},
        {true, 0x1au, 6, 0xe, 0u, false},
        {true, 0x1au, 6, 0xd, 0u, false},
        {true, 0x1au, 6, 0xd, 4u, false},
        {true, 0x1au, 6, 0xd, 1u, false},
        {true, 0x1au, 6, 0xd, 0xffffffffu, false},
        {false, 0x1au, 6, 0xd, 0u, false},
    };

    uint8_t *const flagByte = ctx.image.At<uint8_t>(0x10dbfd8);
    void **const msgServerCell = ctx.image.At<void *>(0x10f519c);

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const Step &s = cases[i];
        struct SideResult {
            uint32_t ret = 0;
            uint8_t flagAfter = 0;
            bool threw = false;
            int thrownValue = 0;
            std::vector<uint32_t> sentTypes;
            std::vector<uint32_t> sentRefCounts;
            long long allocDelta = 0;
            bool msgUnchanged = true;
            bool evUnchanged = true;
        };

        auto runSide = [&](bool useOurs) -> SideResult {
            SideResult r;
            FakeMessageServer server;
            server.sentTypes.reserve(8);
            server.sentRefCounts.reserve(8);
            server.throwOnSend = s.throwOnSend;
            ScopedRestore<void *> restoreServer(msgServerCell, &server);
            ScopedRestore<uint8_t> restoreFlag(flagByte, s.initialFlag ? 1u : 0u);

            cIGZWinMgr::KeyEvent ev{static_cast<uint32_t>(s.eventType), s.key, s.mod, 0x55aa1234u};
            const cIGZWinMgr::KeyEvent evBefore = ev;
            WindowMessage msg{};
            msg.id = s.msgId;
            msg.param1 = 0x11223344;
            msg.param2 = s.eventType;
            msg.param3 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&ev));
            const WindowMessage msgBefore = msg;

            difftest::AllocationCounter allocs;
            const long long beforeBlocks = allocs.Blocks();
            try {
                if (useOurs) r.ret = reinterpret_cast<FilterMessageFn>(SlotOf(ours, 3))(ours, nullptr, &msg);
                else r.ret = reinterpret_cast<FilterMessageFn>(SlotOf(orig, 3))(orig, nullptr, &msg);
            } catch (int v) {
                r.threw = true;
                r.thrownValue = v;
            }
            r.allocDelta = allocs.Blocks() - beforeBlocks;
            r.flagAfter = *flagByte;
            r.sentTypes = server.sentTypes;
            r.sentRefCounts = server.sentRefCounts;
            r.msgUnchanged = (std::memcmp(&msg, &msgBefore, sizeof(msg)) == 0);
            r.evUnchanged = (std::memcmp(&ev, &evBefore, sizeof(ev)) == 0);
            return r;
        };

        const SideResult o = runSide(false);
        const SideResult u = runSide(true);
        if ((o.ret & 0xffu) != (u.ret & 0xffu))
            ctx.Fail("case %zu: al mismatch orig=0x%x ours=0x%x", i, o.ret, u.ret);
        if (o.flagAfter != u.flagAfter)
            ctx.Fail("case %zu: flag mismatch orig=%u ours=%u", i, o.flagAfter, u.flagAfter);
        if (o.threw != u.threw || o.thrownValue != u.thrownValue)
            ctx.Fail("case %zu: throw mismatch orig=(%d,%d) ours=(%d,%d)", i, o.threw, o.thrownValue, u.threw,
                     u.thrownValue);
        if (o.sentTypes != u.sentTypes || o.sentRefCounts != u.sentRefCounts)
            ctx.Fail("case %zu: sent messages mismatch orig=%zu ours=%zu", i, o.sentTypes.size(), u.sentTypes.size());
        if (o.allocDelta != 0 || u.allocDelta != 0)
            ctx.Fail("case %zu: alloc leak orig=%lld ours=%lld", i, o.allocDelta, u.allocDelta);
        if (!o.msgUnchanged || !u.msgUnchanged || !o.evUnchanged || !u.evUnchanged)
            ctx.Fail("case %zu: input mutated", i);
    }

    // Multi-step stateful press -> repeat -> release -> re-press sequence.
    auto runSequence = [&](bool useOurs) -> std::pair<std::vector<uint32_t>, std::vector<uint32_t>> {
        FakeMessageServer server;
        ScopedRestore<void *> restoreServer(msgServerCell, &server);
        ScopedRestore<uint8_t> restoreFlag(flagByte, 0u);
        std::vector<uint32_t> rets;
        const Step seq[] = {
            {false, 0x1au, 5, 0xd, 4u, false}, // press -> send (1), true
            {false, 0x1au, 5, 0xd, 4u, false}, // repeat -> no send, true
            {false, 0x1au, 6, 0xd, 0u, false}, // release Enter (no Alt) -> clear, false
            {false, 0x1au, 5, 0xd, 4u, false}, // press again -> send (2), true
            {false, 0x1au, 6, 0xd, 4u, false}, // release Enter (with Alt) -> clear, false
        };
        for (const Step &s : seq) {
            cIGZWinMgr::KeyEvent ev{static_cast<uint32_t>(s.eventType), s.key, s.mod, 0u};
            WindowMessage msg{};
            msg.id = s.msgId;
            msg.param2 = s.eventType;
            msg.param3 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&ev));
            const uint32_t r = useOurs ? reinterpret_cast<FilterMessageFn>(SlotOf(ours, 3))(ours, nullptr, &msg)
                                       : reinterpret_cast<FilterMessageFn>(SlotOf(orig, 3))(orig, nullptr, &msg);
            rets.push_back(r & 0xffu);
            rets.push_back(*flagByte);
        }
        return {rets, server.sentTypes};
    };

    const auto seqO = runSequence(false);
    const auto seqU = runSequence(true);
    if (seqO != seqU) ctx.Fail("stateful sequence mismatch");

    orig->Release();
    ours->Release();
}
