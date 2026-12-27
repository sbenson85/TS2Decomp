// cTSLoadLotController differential tests (WL-L):
//   - Lifecycle: constructor (0xc423c9), destructor (0xc42483), deleting destructor (0xc42608), and folded slots
//     QueryInterface (0xc3e271), AddRef (0x148fb0), Release (0x2c1150).
//   - Init (folded 0xc3de9a) and Shutdown (0xc44ae0).
//   - DoMessage (0xc42b90), StartLoadLot (0xc44b8c), and Step (0xc42992).
//
// Also registers cTSLoadLotController's vtable pair (0xe99f1c at +0).
//
// Narrowings:
//   - 0xc423c9 (constructor) leaves +0x10..+0x1b and +0x20..+0x3f uninitialized; our C++ class zero-initializes them.
//     LoadLotController_Lifecycle zero-fills the 0x90-byte storage before constructing on both sides.
//   - 0xc42b90 (DoMessage) dereferences the reply object returned by GetVoid4() (0xc42cde) and the object returned by
//     GetIGZUnknown() (0xc42d0a) without null checks when all 5 Has* flags are set, so the fake message always supplies
//     non-null objects in that branch.
//   - 0xc42992 (Step) dereferences mGameStateController (0xc429f6) when StepStateMachine returns true, and
//     GetCachedMessageServer() without null checks; fakes supply them.
//   - 0xc42d84 (StepStateMachine) is a logging stand-in in LoadLotController_Step and tested directly in
//     LoadLotController_StepStateMachine (plus helpers 0xc4262a ResetLotObjects and 0xc449f4 InitSimulatorGlobals).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cGZMessageServer2.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSLoadLotController.h"
#include "world/WorldService.h"

#include <cstring>
#include <new>
#include <random>
#include <vector>

extern "C" const uint8_t ts2_cTSLoadLotController_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSLoadLotController_vftable=??_7cTSLoadLotController@@6B@")

namespace {

const vtpair::Entry kLoadLotVtPairs[] = {
    {"cTSLoadLotController", cTSLoadLotController::kOriginalVTable,
     [] { return static_cast<const void *>(&ts2_cTSLoadLotController_vftable); }},
};
REGISTER_VT_PAIRS(kLoadLotVtPairs);

} // namespace

namespace loadlot_test {

using Ctrl = cTSLoadLotController;
using A = cTSLoadLotControllerAdapters;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

enum : unsigned {
    kMsgSrv = 0,
    kGlobals,
    kFamilyMgr,
    kHood,
    kNeighborMgr,
    kSim,
    kObjTable,
    kObjDefTable,
    kLot,
    kGameState,
    kPersist,
    kWorldDB,
    kSingletonB,
    kFamily,
    kLotFileRef,
    kUnk8c,
    kLotInfo,
    kReplyMsg,
    kInMsg,
    kInUnk,
    kDefRef0,
    kDefRef1,
    kServiceHolder,
};

std::mt19937 gDraw;
uint32_t Draw(uint32_t n) { return uint32_t(gDraw() % n); }

bool gStepReturn = false;
bool gDeferStep = false;
bool gInMsgQiOk = true;
uint32_t gInMsgType = 0;
uint32_t gInMsgFlags = 0; // bit 0..4: HasIGZUnknown, HasData1..4
uint32_t gInMsgData[3] = {};
bool gInUnkQiOk = true;
uint32_t gReplyData1 = 0;
int gDeleteCalls = 0;
void *gLastDeleted = nullptr;

void WritePtrOut(uint32_t outAddr, void *ptr)
{
    auto *dst = reinterpret_cast<unsigned char *>(uintptr_t(outAddr));
    std::memcpy(dst, &ptr, sizeof(ptr));
}

void FlushEvents(Blob &b)
{
    b.push_back(uint32_t(svcfx::gEv.size()));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
}

void LogMessage(cIGZMessage2 *msg)
{
    if (!msg) {
        Ev(0);
        return;
    }
    auto *stdMsg = static_cast<cIGZMessage2Standard *>(msg);
    Ev(0x4d534700);
    Ev(stdMsg->GetType());
    Ev(stdMsg->HasData1() ? 1u : 0u);
    Ev(stdMsg->HasData1() ? stdMsg->GetData1() : 0u);
    Ev(stdMsg->HasData2() ? 1u : 0u);
    Ev(stdMsg->HasData2() ? stdMsg->GetData2() : 0u);
    Ev(stdMsg->HasData3() ? 1u : 0u);
    Ev(stdMsg->HasData3() ? stdMsg->GetData3() : 0u);
    Ev(stdMsg->HasIGZUnknown() ? 1u : 0u);
    if (stdMsg->HasIGZUnknown()) {
        cIGZUnknown *inner = stdMsg->GetIGZUnknown();
        if (inner) {
            auto *innerMsg = static_cast<cIGZMessage2Standard *>(inner);
            Ev(innerMsg->GetType());
        } else {
            Ev(0);
        }
    }
}

uint32_t MsgSrvSend(Obj *, uint32_t *a)
{
    Ev(0x53454e44);
    LogMessage(reinterpret_cast<cIGZMessage2 *>(uintptr_t(a[0])));
    return 1;
}

uint32_t MsgSrvPost(Obj *, uint32_t *a)
{
    Ev(0x504f5354);
    // For fake reply message (which is an svcfx::Obj, not a real cRZMessage2Standard), log identity instead of reading
    // cIGZMessage2Standard slots unless it is a real message.
    if (a[0] == P(&F(kReplyMsg))) {
        Ev(0x5245504c);
    } else {
        LogMessage(reinterpret_cast<cIGZMessage2 *>(uintptr_t(a[0])));
    }
    Ev(a[1] & 0xff);
    return 1;
}

uint32_t MsgSrvAddNotif(Obj *, uint32_t *a)
{
    Ev(0x4144444e);
    Ev(a[0] != 0 ? 1u : 0u);
    Ev(a[1]);
    return 1;
}

uint32_t MsgSrvRemNotif(Obj *, uint32_t *a)
{
    Ev(0x52454d4e);
    Ev(a[0] != 0 ? 1u : 0u);
    Ev(a[1]);
    return 1;
}

uint32_t ServiceQuery(Obj *, uint32_t *a) // QueryInterface for cIGZMessageServer2
{
    Ev(0x53564351);
    Ev(a[0]);
    Obj &srv = F(kMsgSrv);
    ++srv.refs;
    WritePtrOut(a[1], &srv);
    return 1;
}

uint32_t GlobalsRetSim(Obj *, uint32_t *) { return P(&F(kSim)); }
uint32_t GlobalsRetHood(Obj *, uint32_t *) { return P(&F(kHood)); }
uint32_t GlobalsRetFamilyMgr(Obj *, uint32_t *) { return P(&F(kFamilyMgr)); }
uint32_t GlobalsRetNeighborMgr(Obj *, uint32_t *) { return P(&F(kNeighborMgr)); }
uint32_t GlobalsRetLot(Obj *, uint32_t *) { return P(&F(kLot)); }
uint32_t GlobalsRetObjDefTable(Obj *, uint32_t *) { return P(&F(kObjDefTable)); }
uint32_t GlobalsRetObjTable(Obj *, uint32_t *) { return P(&F(kObjTable)); }
uint32_t GameStateDefer(Obj *, uint32_t *) { return gDeferStep ? 1u : 0u; }

uint32_t ReplyGetData1(Obj *, uint32_t *) { return gReplyData1; }
uint32_t ReplySetData1(Obj *, uint32_t *a)
{
    Ev(0x52443100);
    Ev(a[0]);
    gReplyData1 = a[0];
    return 0;
}
uint32_t ReplySetData2(Obj *, uint32_t *a)
{
    Ev(0x52443200);
    Ev(a[0]);
    return 0;
}
uint32_t ReplySetData3(Obj *, uint32_t *a)
{
    Ev(0x52443300);
    Ev(a[0]);
    return 0;
}

uint32_t InMsgQI(Obj *, uint32_t *a)
{
    Ev(0x494d5149);
    Ev(a[0]);
    if (!gInMsgQiOk || a[0] != 0x65297976) return 0;
    Obj &m = F(kInMsg);
    ++m.refs;
    WritePtrOut(a[1], &m);
    return 1;
}
uint32_t InMsgGetType(Obj *, uint32_t *) { return gInMsgType; }
uint32_t InMsgHasData1(Obj *, uint32_t *) { return (gInMsgFlags & 2u) ? 1u : 0u; }
uint32_t InMsgGetData1(Obj *, uint32_t *) { return gInMsgData[0]; }
uint32_t InMsgHasData2(Obj *, uint32_t *) { return (gInMsgFlags & 4u) ? 1u : 0u; }
uint32_t InMsgGetData2(Obj *, uint32_t *) { return gInMsgData[1]; }
uint32_t InMsgHasData3(Obj *, uint32_t *) { return (gInMsgFlags & 8u) ? 1u : 0u; }
uint32_t InMsgGetData3(Obj *, uint32_t *) { return gInMsgData[2]; }
uint32_t InMsgHasData4(Obj *, uint32_t *) { return (gInMsgFlags & 16u) ? 1u : 0u; }
uint32_t InMsgGetVoid4(Obj *, uint32_t *) { return P(&F(kReplyMsg)); }
uint32_t InMsgHasUnk(Obj *, uint32_t *) { return (gInMsgFlags & 1u) ? 1u : 0u; }
uint32_t InMsgGetUnk(Obj *, uint32_t *) { return P(&F(kInUnk)); }

uint32_t InUnkQI(Obj *, uint32_t *a)
{
    Ev(0x49555149);
    Ev(a[0]);
    if (!gInUnkQiOk || a[0] != 0x6bf97e03) return 0;
    Obj &info = F(kLotInfo);
    ++info.refs;
    WritePtrOut(a[1], &info);
    return 1;
}

void ConfigureFakes()
{
    svcfx::ResetAll();
    Obj &srv = F(kMsgSrv);
    srv.Set(3, "x", 0, &MsgSrvSend);
    srv.Set(4, "xd", 0, &MsgSrvPost);
    srv.Set(5, "xd", 0, &MsgSrvAddNotif);
    srv.Set(6, "xd", 0, &MsgSrvRemNotif);

    F(kServiceHolder).Set(0, "dx", 0, &ServiceQuery);

    Obj &g = F(kGlobals);
    g.Set(3, 0, 0, &GlobalsRetSim);
    g.Set(6, 0, 0, &GlobalsRetHood);
    g.Set(9, 0, 0, &GlobalsRetFamilyMgr);
    g.Set(10, 0, 0, &GlobalsRetNeighborMgr);
    g.Set(13, 0, 0, &GlobalsRetLot);
    g.Set(24, 0, 0, &GlobalsRetObjDefTable);
    g.Set(26, 0, 0, &GlobalsRetObjTable);

    F(kGameState).Set(22, 0, 0, &GameStateDefer);

    Obj &rep = F(kReplyMsg);
    rep.Set(9, 0, 0, &ReplyGetData1);
    rep.Set(11, "d", 0, &ReplySetData1);
    rep.Set(16, "d", 0, &ReplySetData2);
    rep.Set(21, "d", 0, &ReplySetData3);

    Obj &in = F(kInMsg);
    in.Set(0, "dx", 0, &InMsgQI);
    in.Set(4, 0, 0, &InMsgGetType);
    in.Set(8, 0, 0, &InMsgHasData1);
    in.Set(9, 0, 0, &InMsgGetData1);
    in.Set(13, 0, 0, &InMsgHasData2);
    in.Set(14, 0, 0, &InMsgGetData2);
    in.Set(18, 0, 0, &InMsgHasData3);
    in.Set(19, 0, 0, &InMsgGetData3);
    in.Set(23, 0, 0, &InMsgHasData4);
    in.Set(25, 0, 0, &InMsgGetVoid4);
    in.Set(31, 0, 0, &InMsgHasUnk);
    in.Set(32, 0, 0, &InMsgGetUnk);

    F(kInUnk).Set(0, "dx", 0, &InUnkQI);
}

// Stand-in callbacks
void *__cdecl StandMsgServer() { return &F(kMsgSrv); }
void *__cdecl StandGameState() { return &F(kGameState); }
nTSWorld::cIWorldDB *__cdecl StandWorldDB() { return reinterpret_cast<nTSWorld::cIWorldDB *>(&F(kWorldDB)); }
void *__cdecl StandSingletonB() { return &F(kSingletonB); }

bool __fastcall StandStepStateMachine(Ctrl *self, void *)
{
    Ev(0x5354534d);
    Ev(self != nullptr ? 1u : 0u);
    return gStepReturn;
}

void __fastcall StandStep(Ctrl *self, void *)
{
    Ev(0x53544550);
    Ev(self != nullptr ? 1u : 0u);
}

void __fastcall StandStartLoadLot(Ctrl *self, void *, uint32_t loadFlags, cIGZUnknown *lotInfo, int32_t familyId,
                                  uint32_t loadMode, cIGZUnknown *replyMessage)
{
    Ev(0x53544c4c);
    Ev(self != nullptr ? 1u : 0u);
    Ev(loadFlags);
    Ev(lotInfo == reinterpret_cast<cIGZUnknown *>(&F(kLotInfo)) ? 1u : (lotInfo == nullptr ? 0u : 2u));
    Ev(uint32_t(familyId));
    Ev(loadMode);
    Ev(replyMessage == reinterpret_cast<cIGZUnknown *>(&F(kReplyMsg)) ? 1u : (replyMessage == nullptr ? 0u : 2u));
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t)
{
    ++gDeleteCalls;
    gLastDeleted = p;
    ::operator delete(p);
}

void PopulateRefs(Ctrl &c, std::mt19937 &r, bool includeAll)
{
    auto maybe = [&](cRZAutoRefCount<cIGZUnknown> &slot, unsigned idx) {
        if (includeAll || (r() % 2 != 0)) slot = reinterpret_cast<cIGZUnknown *>(&F(idx));
    };
    maybe(c.mLotInfo, kLotInfo);
    maybe(c.mFamilyManager, kFamilyMgr);
    maybe(c.mNeighborhood, kHood);
    maybe(c.mSimulator, kSim);
    maybe(c.mObjectTable, kObjTable);
    maybe(c.mObjectDefTable, kObjDefTable);
    maybe(c.mLot, kLot);
    maybe(c.mGameStateController, kGameState);
    maybe(c.mPersistSystem, kPersist);
    maybe(c.mWorldDB, kWorldDB);
    maybe(c.mSingletonB, kSingletonB);
    maybe(c.mFamily, kFamily);
    maybe(c.mLotFileRef, kLotFileRef);
    maybe(c.mNeighborManager, kNeighborMgr);
    maybe(c.mReplyMessage, kReplyMsg);
    maybe(c.mUnidentified8c, kUnk8c);

    const uint32_t nRefs = r() % 3;
    for (uint32_t i = 0; i < nRefs; ++i)
        c.mDeferredRefs.push_back(
            cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&F(i == 0 ? kDefRef0 : kDefRef1))));
    const uint32_t nMap = r() % 4;
    for (uint32_t i = 0; i < nMap; ++i) c.mPersonAgeMap[uint16_t(i * 3 + 1)] = 0x100u + i;
}

void CaptureCtrlState(Blob &b, const Ctrl &c)
{
    b.push_back(c.mRefCount);
    b.push_back(uint32_t(c.mMessageIds.size()));
    for (uint32_t id : c.mMessageIds) b.push_back(id);
    b.push_back(c.mLoadFailed ? 1u : 0u);
    b.push_back(uint32_t(c.mState));
    b.push_back(c.mLoadFlags);
    b.push_back(c.mLotInfo ? 1u : 0u);
    b.push_back(uint32_t(c.mFamilyId));
    b.push_back(c.mHasFamily ? 1u : 0u);
    b.push_back(c.mFamilyAlreadyOnLot ? 1u : 0u);
    b.push_back(c.mLoadMode);
    b.push_back(c.mHasLotEditorRecords ? 1u : 0u);
    b.push_back(c.mHasLotEditorRecordInst2 ? 1u : 0u);
    b.push_back(uint32_t(c.mLotWidth));
    b.push_back(uint32_t(c.mLotDepth));
    b.push_back(uint32_t(c.mLotRotation));
    b.push_back(c.mFamilyNeedsMoveIn ? 1u : 0u);
    b.push_back(c.mIsSubLotVisit ? 1u : 0u);
    b.push_back(uint32_t(c.mDeferredRefs.size()));
    b.push_back(uint32_t(c.mPersonAgeMap.size()));
    for (const auto &kv : c.mPersonAgeMap) {
        b.push_back(kv.first);
        b.push_back(kv.second);
    }
    b.push_back(c.mFamilyManager ? 1u : 0u);
    b.push_back(c.mNeighborhood ? 1u : 0u);
    b.push_back(c.mSimulator ? 1u : 0u);
    b.push_back(c.mObjectTable ? 1u : 0u);
    b.push_back(c.mObjectDefTable ? 1u : 0u);
    b.push_back(c.mLot ? 1u : 0u);
    b.push_back(c.mGameStateController ? 1u : 0u);
    b.push_back(c.mPersistSystem ? 1u : 0u);
    b.push_back(c.mWorldDB ? 1u : 0u);
    b.push_back(c.mSingletonB ? 1u : 0u);
    b.push_back(c.mFamily ? 1u : 0u);
    b.push_back(c.mLotFileRef ? 1u : 0u);
    b.push_back(c.mNeighborManager ? 1u : 0u);
    b.push_back(c.mReplyMessage ? 1u : 0u);
    b.push_back(c.mUnidentified8c ? 1u : 0u);
}

// Helper: construct a Ctrl in raw zeroed memory using either original 0xc423c9 or our placement new / adapter.
Ctrl *ConstructAt(difftest::Context &ctx, void *mem, int side)
{
    std::memset(mem, 0, sizeof(Ctrl));
    if (side == 0) return ctx.Original<Ctrl *(__thiscall *)(void *)>(0xc423c9)(mem);
    if (side == 1) return ::new (mem) Ctrl();
    return A::Construct(static_cast<Ctrl *>(mem), nullptr);
}

void DestructAt(difftest::Context &ctx, Ctrl *c, int side)
{
    if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0xc42483)(c);
    else if (side == 1) c->~Ctrl();
    else A::Destruct(c, nullptr);
}

} // namespace loadlot_test

DIFF_TEST(LoadLotController_Lifecycle, 0xc423c9)
{
    using namespace loadlot_test;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));

    // 1. Constructor + vtable pair + QueryInterface + AddRef + Release (both non-deleting and deleting).
    for (uint32_t seed = 0; seed < 40; ++seed) {
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            ConfigureFakes();
            std::mt19937 r(seed * 29 + 3);
            svcfx::gEv.clear();
            gDeleteCalls = 0;
            Blob &b = blobs[side];
            b.reserve(256);
            difftest::AllocationCounter alloc;
            void *raw = ::operator new(sizeof(Ctrl));
            Ctrl *c = ConstructAt(ctx, raw, side);
            if (!vtpair::IsTableOf(vtpair::WordAt(c, 0), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours,
                                   Ctrl::kOriginalVTable)) {
                ctx.Fail("LoadLotController_Lifecycle: vtable pair mismatch");
            }

            CaptureCtrlState(b, *c);

            // QueryInterface for IIDs: 1, 0x452294aa, 0, 0xdeadbeef
            static const uint32_t kIids[] = {1u, 0x452294aa, 0u, 0xdeadbeef};
            for (uint32_t iid : kIids) {
                void *out = reinterpret_cast<void *>(uintptr_t(0x11111111));
                const bool ok = (side == 0)
                                    ? ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0xc3e271)(c, iid, &out)
                                    : c->QueryInterface(iid, &out);
                b.push_back(ok ? 1u : 0u);
                b.push_back(out == c ? 1u : (out == reinterpret_cast<void *>(uintptr_t(0x11111111)) ? 2u : 3u));
                b.push_back(c->mRefCount);
            }

            // Populate refs, vector, map to exercise destructor order on Release -> 0 or DeletingDestructor.
            PopulateRefs(*c, r, seed == 0);
            const uint32_t mode = seed % 3;
            if (mode == 0) {
                // Release down to 0 -> deletes via slot 4; stop on rem == 0 without re-reading freed memory.
                uint32_t rem = c->mRefCount;
                while (rem > 0) {
                    rem = (side == 0) ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x2c1150)(c) : c->Release();
                    b.push_back(rem);
                }
            } else if (mode == 1) {
                // DeletingDestructor(flags = 1)
                if (side == 0) ctx.Original<Ctrl *(__thiscall *)(void *, uint32_t)>(0xc42608)(c, 1);
                else if (side == 1) delete c;
                else A::DeletingDestructor(c, nullptr, 1);
            } else {
                // DeletingDestructor(flags = 0) + manual free
                if (side == 0) ctx.Original<Ctrl *(__thiscall *)(void *, uint32_t)>(0xc42608)(c, 0);
                else if (side == 1) c->~Ctrl();
                else A::DeletingDestructor(c, nullptr, 0);
                ::operator delete(raw);
            }
            alloc.Stop();
            b.push_back(uint32_t(alloc.Blocks()));
            FlushEvents(b);
            svcfx::CaptureFakes(b);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "Lifecycle(class)", seed);
        svcfx::Same(ctx, blobs[0], blobs[2], "Lifecycle(adapter)", seed);
    }
}

DIFF_TEST(LoadLotController_InitShutdown, 0xc44ae0)
{
    using namespace loadlot_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    // MessageIdSet::AddNotifications (0x1c0458) and RemoveNotifications (0x1c081e) are already verified; standing in
    // for them directly logs the exact set contents and arguments without wiring the framework service table.
    struct NotifStandIn {
        static void __fastcall Add(MessageIdSet *set, void *, cIGZMessageTarget2 *target, cIGZMessageServer2 *srv)
        {
            Ev(0x1c0458);
            Ev(uint32_t(set->size()));
            for (uint32_t id : *set) Ev(id);
            Ev(target != nullptr ? 1u : 0u);
            Ev(srv != nullptr ? 1u : 0u);
        }
        static void __fastcall Remove(MessageIdSet *set, void *, cIGZMessageTarget2 *target, cIGZMessageServer2 *srv)
        {
            Ev(0x1c081e);
            Ev(uint32_t(set->size()));
            for (uint32_t id : *set) Ev(id);
            Ev(target != nullptr ? 1u : 0u);
            Ev(srv != nullptr ? 1u : 0u);
        }
    };
    shape::StandIn addNotif(0x1c0458, &MessageIdSet::AddNotifications, &NotifStandIn::Add);
    shape::StandIn remNotif(0x1c081e, &MessageIdSet::RemoveNotifications, &NotifStandIn::Remove);

    for (uint32_t seed = 0; seed < 40; ++seed) {
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            ConfigureFakes();
            std::mt19937 r(seed * 37 + 5);
            svcfx::gEv.clear();
            alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
            Ctrl *c = ConstructAt(ctx, storage, side);
            PopulateRefs(*c, r, seed == 0);

            const bool initRes = (side == 0) ? ctx.Original<bool(__thiscall *)(void *)>(0xc3de9a)(c) : c->Init();
            const bool shutRes = (side == 0) ? ctx.Original<bool(__thiscall *)(void *)>(0xc44ae0)(c)
                                 : (side == 1) ? c->Shutdown()
                                               : A::Shutdown(c, nullptr);
            Blob &b = blobs[side];
            b.push_back(initRes ? 1u : 0u);
            b.push_back(shutRes ? 1u : 0u);
            CaptureCtrlState(b, *c);
            FlushEvents(b);
            svcfx::CaptureFakes(b);

            DestructAt(ctx, c, side);
            FlushEvents(b);
            svcfx::CaptureFakes(b);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "InitShutdown(class)", seed);
        svcfx::Same(ctx, blobs[0], blobs[2], "InitShutdown(adapter)", seed);
    }
}

DIFF_TEST(LoadLotController_DoMessage, 0xc42b90)
{
    using namespace loadlot_test;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::StandIn msgSrv(0x9c5a89, &GetCachedMessageServer, &StandMsgServer);
    shape::StandIn stepStand(0xc42992, &Ctrl::Step, &StandStep);
    shape::StandIn startStand(0xc44b8c, &Ctrl::StartLoadLot, &StandStartLoadLot);

    for (uint32_t seed = 0; seed < 120; ++seed) {
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            ConfigureFakes();
            std::mt19937 r(seed * 41 + 11);
            svcfx::gEv.clear();
            alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
            Ctrl *c = ConstructAt(ctx, storage, side);

            const uint32_t kind = seed % 6;
            void *arg = &F(kInMsg);
            gInMsgQiOk = true;
            gInUnkQiOk = (r() % 2 != 0);
            gInMsgData[0] = r();
            gInMsgData[1] = r();
            gInMsgData[2] = r();
            if (kind == 0) {
                arg = nullptr;
            } else if (kind == 1) {
                gInMsgQiOk = false;
            } else if (kind == 2) {
                gInMsgType = 0x12345678;
            } else if (kind == 3) {
                gInMsgType = Ctrl::kMsgLoadLotStep;
            } else if (kind == 4) {
                gInMsgType = Ctrl::kMsgLoadLot;
                gInMsgFlags = r() % 31; // at least one flag missing
            } else {
                gInMsgType = Ctrl::kMsgLoadLot;
                gInMsgFlags = 31; // all 5 flags present
                // Sender transferred an owned reference on kReplyMsg; bump refs so Release inside DoMessage balances it.
                F(kReplyMsg).refs += 1;
            }

            const bool res = (side == 0) ? ctx.Original<bool(__thiscall *)(void *, void *)>(0xc42b90)(c, arg)
                             : (side == 1) ? c->DoMessage(arg)
                                           : A::DoMessage(c, nullptr, arg);
            Blob &b = blobs[side];
            b.push_back(res ? 1u : 0u);
            FlushEvents(b);
            svcfx::CaptureFakes(b);

            DestructAt(ctx, c, side);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "DoMessage(class)", seed);
        svcfx::Same(ctx, blobs[0], blobs[2], "DoMessage(adapter)", seed);
    }
}

DIFF_TEST(LoadLotController_StartLoadLot, 0xc44b8c)
{
    using namespace loadlot_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::StandIn msgSrv(0x9c5a89, &GetCachedMessageServer, &StandMsgServer);
    shape::StandIn gsc(0x20dde0, &GetGameStateController, &StandGameState);
    shape::StandIn wdb(0x212e61, &worldsvc::GetWorldDB, &StandWorldDB);
    shape::StandIn sgb(0x20de51, &GetCachedSingletonB, &StandSingletonB);

    globals.Set(svcfx::kPersistCell, &F(kPersist));
    globals.Set(0x10cc288, &F(kGlobals));

    static const int32_t kFamilies[] = {-3, -2, -1, 0, 1, 42};
    for (uint32_t seed = 0; seed < 80; ++seed) {
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            ConfigureFakes();
            std::mt19937 r(seed * 53 + 17);
            svcfx::gEv.clear();
            alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
            Ctrl *c = ConstructAt(ctx, storage, side);
            c->mLoadFailed = true;
            c->mState = 0x17;
            c->mFamilyAlreadyOnLot = true;
            c->mHasLotEditorRecords = true;
            c->mHasLotEditorRecordInst2 = true;
            c->mIsSubLotVisit = true;
            if (r() % 2 != 0) PopulateRefs(*c, r, false);

            const uint32_t loadFlags = r();
            cIGZUnknown *lotInfo = (r() % 2 != 0) ? reinterpret_cast<cIGZUnknown *>(&F(kLotInfo)) : nullptr;
            const int32_t familyId = kFamilies[seed % 6];
            const uint32_t loadMode = r();
            cIGZUnknown *replyMsg = (r() % 2 != 0) ? reinterpret_cast<cIGZUnknown *>(&F(kReplyMsg)) : nullptr;

            if (side == 0) {
                ctx.Original<void(__thiscall *)(void *, uint32_t, cIGZUnknown *, int32_t, uint32_t, cIGZUnknown *)>(
                    0xc44b8c)(c, loadFlags, lotInfo, familyId, loadMode, replyMsg);
            } else if (side == 1) {
                c->StartLoadLot(loadFlags, lotInfo, familyId, loadMode, replyMsg);
            } else {
                A::StartLoadLot(c, nullptr, loadFlags, lotInfo, familyId, loadMode, replyMsg);
            }

            Blob &b = blobs[side];
            CaptureCtrlState(b, *c);
            FlushEvents(b);
            svcfx::CaptureFakes(b);

            DestructAt(ctx, c, side);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "StartLoadLot(class)", seed);
        svcfx::Same(ctx, blobs[0], blobs[2], "StartLoadLot(adapter)", seed);
    }
}

DIFF_TEST(LoadLotController_Step, 0xc42992)
{
    using namespace loadlot_test;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::StandIn msgSrv(0x9c5a89, &GetCachedMessageServer, &StandMsgServer);
    shape::StandIn smStand(0xc42d84, &Ctrl::StepStateMachine, &StandStepStateMachine);

    static const int32_t kStates[] = {0, 0x22, 0x23, 0x24};
    for (uint32_t seed = 0; seed < 80; ++seed) {
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            ConfigureFakes();
            std::mt19937 r(seed * 67 + 19);
            svcfx::gEv.clear();
            alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
            Ctrl *c = ConstructAt(ctx, storage, side);
            PopulateRefs(*c, r, seed < 8);
            c->mGameStateController = reinterpret_cast<cIGZUnknown *>(&F(kGameState));

            gStepReturn = (seed % 2 == 0);
            gDeferStep = ((seed / 2) % 2 == 0);
            c->mState = kStates[(seed / 4) % 4];
            c->mLoadFailed = ((seed / 16) % 2 != 0);
            gReplyData1 = 0x123u | (r() & 0xffff0000u);
            if ((seed / 32) % 2 != 0) c->mReplyMessage = nullptr;
            else c->mReplyMessage = reinterpret_cast<cIGZUnknown *>(&F(kReplyMsg));

            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0xc42992)(c);
            else if (side == 1) c->Step();
            else A::Step(c, nullptr);

            Blob &b = blobs[side];
            CaptureCtrlState(b, *c);
            FlushEvents(b);
            svcfx::CaptureFakes(b);

            DestructAt(ctx, c, side);
            FlushEvents(b);
            svcfx::CaptureFakes(b);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "Step(class)", seed);
        svcfx::Same(ctx, blobs[0], blobs[2], "Step(adapter)", seed);
    }
}
