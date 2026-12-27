// Differential tests for cTSUserToolUndoable (src/ts/cTSUserToolUndoable.h/.cpp, vtables 0xdfe1fc +0 and
// 0xdfe264 +4, 0x54 bytes).
//
// Coverage:
//   - REGISTER_VT_PAIRS for both faces (+0 0xdfe1fc, +4 0xdfe264).
//   - Existing TS_UserToolUndoableFlooredValue (60000 cases, |value| < 2^22 narrowing).
//   - Ctor (0x78ecab), dtor (0x78ed0b), and 4-way (orig/ours ctor) x (orig/ours deleting dtor) x (flags 0/1) with
//     populated mMessageIds and all 3 child vectors (mPreChildren, mPostChildren, mMidChildren), verifying exact
//     Release() order and 0 leaks via AllocationCounter.
//   - QueryInterface (null out, 1, kIid, kMessageTargetIid -> +4, miss), Release (refcount 3/2/1, listen/state matrix).
//   - Init (listen 0/1, stateCtrl null/non-null, activeFamily null/non-null, uiBridge null/sandbox 0/1).
//   - Shutdown (listen 0/1, populated children).
//   - Do, Undo (from state 1 fail/pass, from state 2+), Redo, Commit (every child list pre/mid/post + self failing and
//     succeeding, exact forward/reverse call order, AdjustFunds calls, state transitions).
//   - ClearChildren (0x78f250) by itself: random lists of up to three children each, some empty.
//   - SetCost (0x78f360), GetTotalCost (0x78f403, flag 0/1, nested child sums), PostWorldChangedMessage (0x78f558,
//     null/non-null server), CommitSelf (0x55e183), AdjustFunds (0x78ee8a, null/non-null globals/sim),
//     DoMessage (0x78f02c, null msg, QI miss/hit).
#include "difftest.h"
#include "fuzz_helpers.h"
#include "game/game.h"
#include "gz/cIGZMessage2Standard.h"
#include "shape.h"
#include "ts/cTSUserToolUndoable.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <vector>

namespace {

using difftest::AllocationCounter;

template <size_t FaceOffset> const void *UndoableOwnVTable()
{
    static const cTSUserToolUndoable probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

const vtpair::Entry kUndoableVtPairs[] = {
    {"cTSUserToolUndoable", cTSUserToolUndoable::kVTable, &UndoableOwnVTable<0>},
    {"cTSUserToolUndoable+4", cTSUserToolUndoable::kMsgVTable, &UndoableOwnVTable<4>},
};
REGISTER_VT_PAIRS(kUndoableVtPairs);

class FakeTool : public cTSUserToolUndoable {
public:
    int mFlagCalls = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return false; }
    void Shutdown() override {}
    uint32_t Do() override { return 0; }
    uint32_t Undo() override { return 0; }
    uint32_t Redo() override { return 0; }
    uint32_t Commit() override { return 0; }
    void SetCost(int32_t) override {}
    bool UnidentifiedFlag() override
    {
        ++mFlagCalls;
        return mFlag;
    }
    uint32_t GetState() override { return 0; }
    bool DoMessage(void *) override { return false; }
};

using FloorFn = int32_t(__thiscall *)(void *self);

float DrawValue(std::mt19937 &rng)
{
    const uint32_t kind = rng() % 7;
    const float base = static_cast<float>(static_cast<int32_t>(rng() % 200001) - 100000);
    switch (kind) {
    case 0: return base;
    case 1: return base + 0.5f;
    case 2: return std::nextafter(base, 1e9f);
    case 3: return std::nextafter(base, -1e9f);
    case 4: return static_cast<float>(static_cast<int32_t>(rng() % 20001) - 10000) / 64.0f;
    case 5: return static_cast<float>(static_cast<int32_t>(rng()) % 4000000) * 0.37f;
    default: return (rng() & 1) ? 0.0f : -0.0f;
    }
}

using Event = std::array<uint32_t, 4>;
enum : uint32_t {
    kEvAddRef = 1,
    kEvRelease,
    kEvShutdown,
    kEvDo,
    kEvUndo,
    kEvRedo,
    kEvCommit,
    kEvCost,
    kEvSelfDo,
    kEvSelfUndo,
    kEvSelfRedo,
    kEvSelfCommit,
    kEvAdjustFunds,
    kEvGetActiveFam,
    kEvGetUIBridge,
    kEvGetSim,
    kEvSandbox,
    kEvMsgSend,
    kEvAddNotif,
    kEvRemNotif,
    kEvMsgQI,
    kEvMsgRel,
};

std::vector<Event> gEvents;
uint32_t gRetChild = 0;
uint32_t gFailTag = 0;
int32_t gActiveFam = 1;
uint32_t gSandbox = 0;
uint32_t gMsgQI = 1;
bool gHasUIBridge = true;
bool gHasSim = true;
bool gHasStateCtrl = true;

struct FakeChild {
    void **vt;
    uint32_t tag;
};

void *gChildVT[24];
void *gStateCtrlVT[20];
void *gGlobalsVT[32];
void *gUIBridgeVT[12];
void *gSimVT[48];
void *gMsgSrvVT[10];
void *gFrameworkVT[8];
void *gMsgObjVT[6];
void *gStateCtrlObj[4];
void *gGlobalsObj[4];
void *gUIBridgeObj[4];
void *gSimObj[4];
void *gMsgSrvObj[4];
void *gFrameworkObj[4];
void *gMsgObj[4];
void *gUndoVT[25];
void *gMsgFaceVT[4];
FakeChild gChildren[6];
bool gFakesInit = false;

uint32_t __fastcall ChildAddRef(FakeChild *self, void *) { gEvents.push_back({kEvAddRef, self->tag}); return 2; }
uint32_t __fastcall ChildRelease(FakeChild *self, void *) { gEvents.push_back({kEvRelease, self->tag}); return 1; }
void __fastcall ChildShutdown(FakeChild *self, void *) { gEvents.push_back({kEvShutdown, self->tag}); }
uint32_t __fastcall ChildDo(FakeChild *self, void *) { gEvents.push_back({kEvDo, self->tag}); return (self->tag == gFailTag) ? 1u : gRetChild; }
uint32_t __fastcall ChildUndo(FakeChild *self, void *) { gEvents.push_back({kEvUndo, self->tag}); return (self->tag == gFailTag) ? 1u : gRetChild; }
uint32_t __fastcall ChildRedo(FakeChild *self, void *) { gEvents.push_back({kEvRedo, self->tag}); return (self->tag == gFailTag) ? 1u : gRetChild; }
uint32_t __fastcall ChildCommit(FakeChild *self, void *) { gEvents.push_back({kEvCommit, self->tag}); return (self->tag == gFailTag) ? 1u : gRetChild; }
int32_t __fastcall ChildCost(FakeChild *self, void *) { gEvents.push_back({kEvCost, self->tag}); return static_cast<int32_t>(self->tag * 10); }

void __fastcall SelfShutdown(void *, void *) { gEvents.push_back({kEvShutdown, 99}); }
uint32_t __fastcall SelfDo(void *, void *) { gEvents.push_back({kEvSelfDo, 99}); return (gFailTag == 99) ? 1u : 0u; }
uint32_t __fastcall SelfUndo(void *, void *) { gEvents.push_back({kEvSelfUndo, 99}); return (gFailTag == 99) ? 1u : 0u; }
uint32_t __fastcall SelfRedo(void *, void *) { gEvents.push_back({kEvSelfRedo, 99}); return (gFailTag == 99) ? 1u : 0u; }
uint32_t __fastcall SelfCommit(void *, void *) { gEvents.push_back({kEvSelfCommit, 99}); return (gFailTag == 99) ? 1u : 0u; }
void __fastcall SelfAdjustFunds(void *, void *, int32_t delta) { gEvents.push_back({kEvAdjustFunds, static_cast<uint32_t>(delta)}); }

void *__fastcall StateGetActiveFam(void *, void *) { gEvents.push_back({kEvGetActiveFam}); return gActiveFam ? reinterpret_cast<void *>(0x1234) : nullptr; }
void *__fastcall GlobalsGetSim(void *, void *) { gEvents.push_back({kEvGetSim}); return gHasSim ? gSimObj : nullptr; }
void *__fastcall GlobalsGetUIBridge(void *, void *) { gEvents.push_back({kEvGetUIBridge}); return gHasUIBridge ? gUIBridgeObj : nullptr; }
void *__fastcall GlobalsGetStateCtrl(void *, void *) { return gHasStateCtrl ? gStateCtrlObj : nullptr; }
uint32_t __fastcall UIBridgeSandbox(void *, void *) { gEvents.push_back({kEvSandbox}); return gSandbox; }
void __fastcall SimAdjustFunds(void *, void *, uint32_t kind, int32_t delta) { gEvents.push_back({kEvAdjustFunds, kind, static_cast<uint32_t>(delta)}); }

bool __fastcall MsgSrvSend(void *, void *, cIGZMessage2Standard *msg) { gEvents.push_back({kEvMsgSend, msg->GetType(), msg->GetData1()}); return true; }
bool __fastcall MsgSrvAdd(void *, void *, void *, uint32_t id) { gEvents.push_back({kEvAddNotif, id}); return true; }
bool __fastcall MsgSrvRem(void *, void *, void *, uint32_t id) { gEvents.push_back({kEvRemNotif, id}); return true; }
uint32_t __fastcall MsgSrvRel(void *, void *) { return 1; }
bool __fastcall FrameworkGetSysSvc(void *, void *, uint32_t, uint32_t, void **out)
{
    if (out) *out = gMsgSrvObj;
    return true;
}
bool __fastcall MsgObjQI(void *, void *, uint32_t iid, void **out)
{
    gEvents.push_back({kEvMsgQI, iid});
    if (gMsgQI && out) *out = gMsgObj;
    return gMsgQI != 0;
}
uint32_t __fastcall MsgObjRel(void *, void *) { gEvents.push_back({kEvMsgRel}); return 0; }

void SetUpFakes(difftest::Context &ctx)
{
    if (gFakesInit) return;
    std::memset(gChildVT, 0, sizeof(gChildVT));
    gChildVT[1] = reinterpret_cast<void *>(&ChildAddRef);
    gChildVT[2] = reinterpret_cast<void *>(&ChildRelease);
    gChildVT[4] = reinterpret_cast<void *>(&ChildShutdown);
    gChildVT[5] = reinterpret_cast<void *>(&ChildDo);
    gChildVT[6] = reinterpret_cast<void *>(&ChildUndo);
    gChildVT[7] = reinterpret_cast<void *>(&ChildRedo);
    gChildVT[8] = reinterpret_cast<void *>(&ChildCommit);
    gChildVT[13] = reinterpret_cast<void *>(&ChildCost);
    for (uint32_t i = 0; i < 6; ++i) {
        gChildren[i].vt = gChildVT;
        gChildren[i].tag = i + 1;
    }

    std::memset(gStateCtrlVT, 0, sizeof(gStateCtrlVT));
    gStateCtrlVT[14] = reinterpret_cast<void *>(&StateGetActiveFam);
    gStateCtrlObj[0] = gStateCtrlVT;

    std::memset(gGlobalsVT, 0, sizeof(gGlobalsVT));
    gGlobalsVT[3] = reinterpret_cast<void *>(&GlobalsGetSim);
    gGlobalsVT[15] = reinterpret_cast<void *>(&GlobalsGetUIBridge);
    gGlobalsVT[23] = reinterpret_cast<void *>(&GlobalsGetStateCtrl);
    gGlobalsObj[0] = gGlobalsVT;

    std::memset(gUIBridgeVT, 0, sizeof(gUIBridgeVT));
    gUIBridgeVT[9] = reinterpret_cast<void *>(&UIBridgeSandbox);
    gUIBridgeObj[0] = gUIBridgeVT;

    std::memset(gSimVT, 0, sizeof(gSimVT));
    gSimVT[44] = reinterpret_cast<void *>(&SimAdjustFunds);
    gSimObj[0] = gSimVT;

    std::memset(gMsgSrvVT, 0, sizeof(gMsgSrvVT));
    gMsgSrvVT[2] = reinterpret_cast<void *>(&MsgSrvRel);
    gMsgSrvVT[3] = reinterpret_cast<void *>(&MsgSrvSend);
    gMsgSrvVT[5] = reinterpret_cast<void *>(&MsgSrvAdd);
    gMsgSrvVT[6] = reinterpret_cast<void *>(&MsgSrvRem);
    gMsgSrvObj[0] = gMsgSrvVT;

    std::memset(gFrameworkVT, 0, sizeof(gFrameworkVT));
    gFrameworkVT[5] = reinterpret_cast<void *>(&FrameworkGetSysSvc);
    gFrameworkObj[0] = gFrameworkVT;

    std::memset(gMsgObjVT, 0, sizeof(gMsgObjVT));
    gMsgObjVT[0] = reinterpret_cast<void *>(&MsgObjQI);
    gMsgObjVT[2] = reinterpret_cast<void *>(&MsgObjRel);
    gMsgObj[0] = gMsgObjVT;

    std::memcpy(gUndoVT, ctx.image.At(cTSUserToolUndoable::kVTable), sizeof(gUndoVT));
    gUndoVT[4] = reinterpret_cast<void *>(&SelfShutdown);
    gUndoVT[20] = reinterpret_cast<void *>(&SelfDo);
    gUndoVT[21] = reinterpret_cast<void *>(&SelfUndo);
    gUndoVT[22] = reinterpret_cast<void *>(&SelfRedo);
    gUndoVT[23] = reinterpret_cast<void *>(&SelfCommit);
    gUndoVT[24] = reinterpret_cast<void *>(&SelfAdjustFunds);

    std::memcpy(gMsgFaceVT, ctx.image.At(cTSUserToolUndoable::kMsgVTable), sizeof(gMsgFaceVT));
    gFakesInit = true;
}

struct EnvScope {
    svcfx::AllocatorScope allocator;
    void *savedGlobals;
    void *savedState;
    void *savedWorld1;
    void *savedWorld2;
    void *savedMsgSrv;
    void *savedMsgSrv2;
    void *savedFramework;

    EnvScope(bool withGlobals, bool withState, bool withMsg)
    {
        savedGlobals = *GameAddress<void *>(0x10cc288);
        savedState = *GameAddress<void *>(0x10cc2a8);
        savedWorld1 = *GameAddress<void *>(0x10cc45c);
        savedWorld2 = *GameAddress<void *>(0x10cc298);
        savedMsgSrv = *GameAddress<void *>(0x10f519c);
        savedMsgSrv2 = *GameAddress<void *>(0x10f5198);
        savedFramework = *GameAddress<void *>(0x10c9378);

        gHasStateCtrl = withState;
        *GameAddress<void *>(0x10cc288) = withGlobals ? gGlobalsObj : nullptr;
        *GameAddress<void *>(0x10cc2a8) = withState ? gStateCtrlObj : nullptr;
        *GameAddress<void *>(0x10cc45c) = reinterpret_cast<void *>(0xfeed0001u);
        *GameAddress<void *>(0x10cc298) = reinterpret_cast<void *>(0xfeed0001u);
        *GameAddress<void *>(0x10f519c) = withMsg ? gMsgSrvObj : nullptr;
        *GameAddress<void *>(0x10f5198) = withMsg ? gMsgSrvObj : nullptr;
        *GameAddress<void *>(0x10c9378) = withMsg ? gFrameworkObj : nullptr;
    }
    ~EnvScope()
    {
        *GameAddress<void *>(0x10cc288) = savedGlobals;
        *GameAddress<void *>(0x10cc2a8) = savedState;
        *GameAddress<void *>(0x10cc45c) = savedWorld1;
        *GameAddress<void *>(0x10cc298) = savedWorld2;
        *GameAddress<void *>(0x10f519c) = savedMsgSrv;
        *GameAddress<void *>(0x10f5198) = savedMsgSrv2;
        *GameAddress<void *>(0x10c9378) = savedFramework;
    }
};

void PopulateChildren(cTSUserToolUndoable *u)
{
    u->mPreChildren.push_back(cRZAutoRefCount<cITSUserToolUndoable>(reinterpret_cast<cITSUserToolUndoable *>(&gChildren[0])));
    u->mPreChildren.push_back(cRZAutoRefCount<cITSUserToolUndoable>(reinterpret_cast<cITSUserToolUndoable *>(&gChildren[1])));
    u->mPostChildren.push_back(cRZAutoRefCount<cITSUserToolUndoable>(reinterpret_cast<cITSUserToolUndoable *>(&gChildren[2])));
    u->mMidChildren.push_back(cRZAutoRefCount<cITSUserToolUndoable>(reinterpret_cast<cITSUserToolUndoable *>(&gChildren[3])));
    u->mMidChildren.push_back(cRZAutoRefCount<cITSUserToolUndoable>(reinterpret_cast<cITSUserToolUndoable *>(&gChildren[4])));
}

} // namespace

DIFF_TEST(TS_UserToolUndoableFlooredValue, 0x78efdb)
{
    auto original = ctx.Original<FloorFn>(0x78efdb);
    std::mt19937 rng(0x78efdb);
    for (int i = 0; i < 60000; ++i) {
        FakeTool tool;
        tool.mFlag = (rng() % 3) == 0;
        tool.mValueToFloor = DrawValue(rng);

        const int32_t a = original(&tool);
        const int callsA = tool.mFlagCalls;
        const int32_t b = tool.cTSUserToolUndoable::UnidentifiedFlooredValue();
        const int callsB = tool.mFlagCalls - callsA;
        ++ctx.cases;
        if (a != b)
            ctx.Fail("result: original %d, ours %d (flag %d, value %.9g)", a, b, tool.mFlag, tool.mValueToFloor);
        if (callsA != 1 || callsB != 1) ctx.Fail("slot 10 calls: original %d, ours %d", callsA, callsB);
    }
}

// Slot 10 (folded, 4 bytes), through each side's own table.
DIFF_TEST(ts_user_tool_undoable_flag, 0x46a260)
{
    using Fn = bool(__thiscall *)(void *);
    std::mt19937 rng(0x46a260);
    int set = 0;
    for (int i = 0; i < 1000; ++i) {
        alignas(8) uint8_t object[sizeof(cTSUserToolUndoable)];
        for (uint8_t &byte : object) byte = static_cast<uint8_t>(rng() & 1);
        const bool original = reinterpret_cast<Fn>(shape::GameVTable(cTSUserToolUndoable::kVTable)[10])(object);
        const bool ours = reinterpret_cast<Fn>(static_cast<void *const *>(UndoableOwnVTable<0>())[10])(object);
        ++ctx.cases;
        set += original;
        if (original != ours) ctx.Fail("trial %d: original %d ours %d", i, original, ours);
    }
    fuzz::RequireOccurred(ctx, "the flag was set", set, 100);
}

DIFF_TEST(ts_user_tool_undoable_4way_and_ctor, 0x78ecab)
{
    SetUpFakes(ctx);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x78ecab);
    auto origDel = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x78ed3c);

    gEvents.reserve(64);
    for (int ctorMine = 0; ctorMine < 2; ++ctorMine) {
        for (int dtorMine = 0; dtorMine < 2; ++dtorMine) {
            for (uint32_t flags : {0u, 1u}) {
                gEvents.clear();
                uint64_t blocks = 0;
                uint32_t w0 = 0, w4 = 0;
                {
                    AllocationCounter alloc;
                    void *mem = ::operator new(sizeof(cTSUserToolUndoable));
                    if (ctorMine) {
                        cTSUserToolUndoableAdapters::Construct(static_cast<cTSUserToolUndoable *>(mem), nullptr);
                    } else {
                        origCtor(mem);
                    }
                    auto *u = static_cast<cTSUserToolUndoable *>(mem);
                    u->mMessageIds.insert(0x101u);
                    u->mMessageIds.insert(0x202u);
                    PopulateChildren(u);
                    gEvents.clear();
                    if (dtorMine) {
                        cTSUserToolUndoableAdapters::DeletingDestructor(u, nullptr, flags);
                    } else {
                        origDel(u, flags);
                    }
                    if (!(flags & 1)) {
                        std::memcpy(&w0, mem, 4);
                        std::memcpy(&w4, static_cast<uint8_t *>(mem) + 4, 4);
                        ::operator delete(mem, sizeof(cTSUserToolUndoable));
                    }
                    blocks = alloc.Blocks();
                }
                ++ctx.cases;
                if (blocks != 0)
                    ctx.Fail("Undoable 4-way (ctor=%d dtor=%d flags=%u): leaked %llu blocks", ctorMine, dtorMine,
                             flags, static_cast<unsigned long long>(blocks));
                // Destroy order: mMidChildren (4, 5), mPostChildren (3), mPreChildren (1, 2).
                const std::vector<Event> expected = {
                    {kEvRelease, 4}, {kEvRelease, 5}, {kEvRelease, 3}, {kEvRelease, 1}, {kEvRelease, 2}};
                if (gEvents != expected)
                    ctx.Fail("Undoable 4-way: wrong Release order (%zu events)", gEvents.size());
                if (!(flags & 1)) {
                    if (!vtpair::IsTable(w0, cTSUserToolUndoable::kVTable) ||
                        !vtpair::IsTable(w4, cTSUserToolUndoable::kMsgVTable))
                        ctx.Fail("Undoable 4-way flags=0: bad vtables %08x / %08x", w0, w4);
                }
            }
        }
    }
}

DIFF_TEST(ts_user_tool_undoable_ops, 0x78ef38)
{
    SetUpFakes(ctx);
    auto origQI = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, void **)>(0x78f110);
    auto origRel = ctx.Original<uint32_t(__thiscall *)(void *)>(0x78f218);
    auto origInit = ctx.Original<uint8_t(__thiscall *)(void *)>(0x78f080);
    auto origShut = ctx.Original<void(__thiscall *)(void *)>(0x78f377);
    auto origDo = ctx.Original<uint32_t(__thiscall *)(void *)>(0x78ef38);
    auto origUndo = ctx.Original<uint32_t(__thiscall *)(void *)>(0x78f494);
    auto origRedo = ctx.Original<uint32_t(__thiscall *)(void *)>(0x78f178);
    auto origCommit = ctx.Original<uint32_t(__thiscall *)(void *)>(0x78f27f);
    auto origSetCost = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x78f360);
    auto origTotal = ctx.Original<int32_t(__thiscall *)(void *)>(0x78f403);
    auto origPost = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x78f558);
    auto origCommitSelf = ctx.Original<uint32_t(__thiscall *)(void *)>(0x55e183);
    auto origFunds = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x78ee8a);
    auto origDoMsg = ctx.Original<uint8_t(__thiscall *)(void *, void *)>(0x78f02c);

    // QI (null out, 1, kIid, kMessageTargetIid -> +4, miss).
    for (int nullOut = 0; nullOut < 2; ++nullOut) {
        for (uint32_t iid : {0u, 1u, cITSUserToolUndoable::kIid, cITSUserToolUndoable::kMessageTargetIid, 0x777u}) {
            cTSUserToolUndoable a, b;
            void *oa = nullptr, *ob = nullptr;
            const uint8_t ra = origQI(&a, iid, nullOut ? nullptr : &oa);
            const uint8_t rb = b.QueryInterface(iid, nullOut ? nullptr : &ob) ? 1 : 0;
            ++ctx.cases;
            const intptr_t offA = oa ? (static_cast<uint8_t *>(oa) - reinterpret_cast<uint8_t *>(&a)) : -1;
            const intptr_t offB = ob ? (static_cast<uint8_t *>(ob) - reinterpret_cast<uint8_t *>(&b)) : -1;
            if (ra != rb || offA != offB || a.mRefCount != b.mRefCount)
                ctx.Fail("Undoable QI mismatch (iid=%08x nullOut=%d)", iid, nullOut);
        }
    }

    // Release (states 0/1/5, listen 0/1, refcount 2/3/1).
    for (uint32_t st : {0u, 1u, 5u}) {
        for (int listen : {0, 1}) {
            for (uint32_t rc : {2u, 3u}) {
                struct RelProbe : cTSUserToolUndoable {
                    void Shutdown() override { SelfShutdown(this, nullptr); }
                };
                cTSUserToolUndoable a;
                RelProbe b;
                void *vtPtr = gUndoVT;
                std::memcpy(&a, &vtPtr, sizeof(vtPtr));
                a.mState = b.mState = st;
                a.mListenForMessages = b.mListenForMessages = (listen != 0);
                a.mRefCount = b.mRefCount = rc;
                gEvents.clear();
                const uint32_t ra = origRel(&a);
                const auto ea = gEvents;
                gEvents.clear();
                const uint32_t rb = b.cTSUserToolUndoable::Release();
                const auto eb = gEvents;
                ++ctx.cases;
                if (ra != rb || ea != eb || a.mRefCount != b.mRefCount)
                    ctx.Fail("Undoable Release mismatch (st=%u listen=%d rc=%u)", st, listen, rc);
            }
        }
    }

    // Init across stateCtrl, activeFamily, uiBridge, sandbox, listen.
    for (bool withState : {false, true}) {
        for (int fam : {0, 1}) {
            for (bool withUI : {false, true}) {
                for (uint32_t sb : {0u, 1u}) {
                    EnvScope env(true, withState, true);
                    gActiveFam = fam;
                    gHasUIBridge = withUI;
                    gSandbox = sb;
                    cTSUserToolUndoable a, b;
                    a.mListenForMessages = b.mListenForMessages = true;
                    a.mMessageIds.insert(0x42u);
                    b.mMessageIds.insert(0x42u);
                    gEvents.clear();
                    const uint8_t ra = origInit(&a);
                    const auto ea = gEvents;
                    gEvents.clear();
                    const uint8_t rb = b.cTSUserToolUndoable::Init() ? 1 : 0;
                    const auto eb = gEvents;
                    ++ctx.cases;
                    if (ra != rb || ea != eb || a.mFlag != b.mFlag || a.mState != b.mState || a.mWorldDB != b.mWorldDB)
                        ctx.Fail("Undoable Init mismatch");
                }
            }
        }
    }

    // Do, Undo, Redo, Commit, Shutdown, SetCost, GetTotalCost, CommitSelf with populated children & every fail point.
    for (uint32_t failTag : {0u, 1u, 2u, 3u, 4u, 5u, 99u}) {
        gFailTag = failTag;
        for (int op = 0; op < 4; ++op) {
            cTSUserToolUndoable a, b;
            void *vtPtr = gUndoVT;
            std::memcpy(&a, &vtPtr, sizeof(vtPtr));
            a.mState = b.mState = (op == 1 && failTag == 99) ? 1u : 2u;
            a.mValueToFloor = b.mValueToFloor = 123.75f;
            PopulateChildren(&a);
            PopulateChildren(&b);

            uint32_t ra = 0, rb = 0;
            gEvents.clear();
            if (op == 0) ra = origDo(&a);
            else if (op == 1) ra = origUndo(&a);
            else if (op == 2) ra = origRedo(&a);
            else ra = origCommit(&a);
            const auto ea = gEvents;

            // On b, use a SelfProbe subclass overriding virtuals 20/21/22/23/24.
            struct SelfProbe : cTSUserToolUndoable {
                uint32_t DoSelf() override { return SelfDo(this, nullptr); }
                uint32_t UndoSelf() override { return SelfUndo(this, nullptr); }
                uint32_t RedoSelf() override { return SelfRedo(this, nullptr); }
                uint32_t CommitSelf() override { return SelfCommit(this, nullptr); }
                void AdjustFunds(int32_t d) override { SelfAdjustFunds(this, nullptr, d); }
            };
            SelfProbe pb;
            pb.mState = b.mState;
            pb.mValueToFloor = b.mValueToFloor;
            PopulateChildren(&pb);
            gEvents.clear();
            if (op == 0) rb = pb.cTSUserToolUndoable::Do();
            else if (op == 1) rb = pb.cTSUserToolUndoable::Undo();
            else if (op == 2) rb = pb.cTSUserToolUndoable::Redo();
            else rb = pb.cTSUserToolUndoable::Commit();
            const auto eb = gEvents;
            ++ctx.cases;
            if (ra != rb || ea != eb || a.mState != pb.mState || a.mValueToFloor != pb.mValueToFloor)
                ctx.Fail("Undoable op=%d fail=%u mismatch (r %u/%u st %u/%u v %.2f/%.2f ev %zu/%zu)",
                         op, failTag, ra, rb, a.mState, pb.mState, a.mValueToFloor, pb.mValueToFloor,
                         ea.size(), eb.size());
        }
    }

    // SetCost, GetTotalCost (flag 0/1), Shutdown, CommitSelf.
    {
        cTSUserToolUndoable a, b;
        origSetCost(&a, -42);
        b.cTSUserToolUndoable::SetCost(-42);
        ++ctx.cases;
        if (a.mValueToFloor != b.mValueToFloor) ctx.Fail("Undoable SetCost mismatch");

        for (bool fl : {false, true}) {
            PopulateChildren(&a);
            PopulateChildren(&b);
            a.mFlag = b.mFlag = fl;
            gEvents.clear();
            const int32_t ta = origTotal(&a);
            const auto ea = gEvents;
            gEvents.clear();
            const int32_t tb = b.cTSUserToolUndoable::GetTotalCost();
            const auto eb = gEvents;
            ++ctx.cases;
            if (ta != tb || ea != eb) ctx.Fail("Undoable GetTotalCost mismatch");
            a.mPreChildren.clear(); a.mPostChildren.clear(); a.mMidChildren.clear();
            b.mPreChildren.clear(); b.mPostChildren.clear(); b.mMidChildren.clear();
        }

        // Shutdown (listen 0/1).
        for (bool listen : {false, true}) {
            EnvScope env(true, true, true);
            PopulateChildren(&a);
            PopulateChildren(&b);
            a.mListenForMessages = b.mListenForMessages = listen;
            a.mMessageIds.insert(0x55u);
            b.mMessageIds.insert(0x55u);
            gEvents.clear();
            origShut(&a);
            const auto ea = gEvents;
            gEvents.clear();
            b.cTSUserToolUndoable::Shutdown();
            const auto eb = gEvents;
            ++ctx.cases;
            if (ea != eb || a.mState != b.mState || a.mWorldDB != b.mWorldDB) ctx.Fail("Undoable Shutdown mismatch");
        }

        // CommitSelf tail-jumps to UndoSelf.
        gFailTag = 0;
        void *vtPtr = gUndoVT;
        std::memcpy(&a, &vtPtr, sizeof(vtPtr));
        gEvents.clear();
        origCommitSelf(&a);
        const auto ea = gEvents;
        struct CommitProbe : cTSUserToolUndoable {
            uint32_t UndoSelf() override { return SelfUndo(this, nullptr); }
        } cp;
        gEvents.clear();
        cp.cTSUserToolUndoable::CommitSelf();
        const auto eb = gEvents;
        ++ctx.cases;
        if (ea != eb) ctx.Fail("Undoable CommitSelf mismatch");
    }

    // PostWorldChangedMessage (with/without server), AdjustFunds (with/without globals/sim), DoMessage.
    for (bool withMsg : {false, true}) {
        EnvScope env(true, true, withMsg);
        cTSUserToolUndoable a, b;
        gEvents.clear();
        origPost(&a, 7u);
        const auto ea = gEvents;
        gEvents.clear();
        b.cTSUserToolUndoable::PostWorldChangedMessage(7u);
        const auto eb = gEvents;
        ++ctx.cases;
        if (ea != eb) ctx.Fail("Undoable PostWorldChangedMessage mismatch (withMsg=%d)", withMsg ? 1 : 0);
    }

    for (bool withGlob : {false, true}) {
        for (bool withSim : {false, true}) {
            EnvScope env(withGlob, true, false);
            gHasSim = withSim;
            cTSUserToolUndoable a, b;
            gEvents.clear();
            origFunds(&a, -250);
            const auto ea = gEvents;
            gEvents.clear();
            b.cTSUserToolUndoable::AdjustFunds(-250);
            const auto eb = gEvents;
            ++ctx.cases;
            if (ea != eb) ctx.Fail("Undoable AdjustFunds mismatch");
        }
    }

    for (int mode = 0; mode < 3; ++mode) {
        gMsgQI = (mode == 2) ? 1u : 0u;
        void *msg = (mode == 0) ? nullptr : gMsgObj;
        cTSUserToolUndoable a, b;
        gEvents.clear();
        const uint8_t ra = origDoMsg(static_cast<cIGZMessageTarget2 *>(&a), msg);
        const auto ea = gEvents;
        gEvents.clear();
        const uint8_t rb = b.cTSUserToolUndoable::DoMessage(msg) ? 1 : 0;
        const auto eb = gEvents;
        ++ctx.cases;
        if (ra != rb || ea != eb) ctx.Fail("Undoable DoMessage mismatch (mode=%d)", mode);
    }
}

DIFF_TEST(ts_user_tool_undoable_clear_children, 0x78f250)
{
    SetUpFakes(ctx);
    EnvScope env(true, true, true); // the lists' blocks come from the game's allocator
    const auto original = ctx.Original<void(__thiscall *)(void *)>(0x78f250);
    int full = 0, empty = 0;
    for (const uint32_t seed : fuzz::Seeds(200)) {
        std::mt19937 rng(seed);
        cTSUserToolUndoable a, b;
        const auto lists = {&cTSUserToolUndoable::mPreChildren, &cTSUserToolUndoable::mPostChildren,
                            &cTSUserToolUndoable::mMidChildren};
        a.mState = b.mState = rng();
        a.mValueToFloor = b.mValueToFloor = 12.5f;
        int filled = 0;
        for (const auto list : lists) {
            const uint32_t count = rng() % 4;
            filled += count != 0;
            empty += count == 0;
            for (uint32_t i = 0; i < count; ++i) {
                const cRZAutoRefCount<cITSUserToolUndoable> child(
                    reinterpret_cast<cITSUserToolUndoable *>(&gChildren[rng() % std::size(gChildren)]));
                (a.*list).push_back(child);
                (b.*list).push_back(child);
            }
        }
        full += filled == 3;

        gEvents.clear();
        original(&a);
        const auto expected = gEvents;
        gEvents.clear();
        cTSUserToolUndoableAdapters::ClearChildren(&b, nullptr);
        const auto actual = gEvents;
        ++ctx.cases;
        if (expected != actual) ctx.Fail("ClearChildren seed %u: %zu calls, ours %zu, or others", seed, expected.size(), actual.size());
        for (const auto list : lists) {
            if (!(a.*list).empty() || !(b.*list).empty()) ctx.Fail("ClearChildren seed %u: children are left", seed);
        }
        if (a.mState != b.mState || a.mValueToFloor != b.mValueToFloor) ctx.Fail("ClearChildren seed %u: a field changed", seed);
    }
    fuzz::RequireOccurred(ctx, "children in all three lists", full, 20);
    fuzz::RequireOccurred(ctx, "an empty list", empty, 20);
}
