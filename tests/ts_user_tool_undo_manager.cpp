// Differential tests for cTSUserToolUndoManager (src/ts/cTSUserToolUndoManager.h/.cpp, vtable 0xdfb7d4, 0x20 bytes).
// Covers ctor/dtor, 4-way populated deleting dtor (flags 0/1) with AllocationCounter leak checks, QueryInterface
// (null out, 1, kIid, miss), AddRef/Release, CreateUndoable, PushAndDo (already-done, flag=0 positive/negative/zero
// cost, sound null/non-null, Do fail/succeed, clearing redo stack), Undo/Redo (succeed/fail, sound keys, stack move),
// ClearAll, CanUndo/CanRedo; and, called by themselves on random stacks (null entries among them) and words, ClearUndoStack,
// ClearRedoStack and PostUndoMessage (the message's words, its count while it is sent, and that nothing of it is left).
#include "difftest.h"
#include "fuzz_helpers.h"
#include "game/game.h"
#include "gz/cIGZMessage2Standard.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ts/cTSUserToolUndoable.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <vector>

namespace {

using difftest::AllocationCounter;

const void *UndoManagerOwnVTable()
{
    static const cTSUserToolUndoManager probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const vtpair::Entry kUndoManagerVtPairs[] = {
    {"cTSUserToolUndoManager", cTSUserToolUndoManager::kVTable, &UndoManagerOwnVTable},
};
REGISTER_VT_PAIRS(kUndoManagerVtPairs);

using Event = std::array<uint32_t, 5>;
enum : uint32_t {
    kEvAddRef = 1,
    kEvRelease,
    kEvInit,
    kEvShutdown,
    kEvDo,
    kEvUndo,
    kEvRedo,
    kEvFlag,
    kEvState,
    kEvTotalCost,
    kEvActionType,
    kEvSubType,
    kEvPlaySound,
    kEvMsgSend,
    kEvGetCls,
    kEvMsgRefs,
};

std::vector<Event> gEvents;
uint32_t gFakeState = cTSUserToolUndoable::kStateDone;
uint32_t gFakeDoRet = 0;
uint32_t gFakeUndoRet = 0;
uint32_t gFakeRedoRet = 0;
uint32_t gFakeFlag = 0;
int32_t gFakeTotalCost = 0;
uint32_t gFakeActionType = 0x11;
uint32_t gFakeSubType = 0x22;
uint32_t gFakeUndoObj[16];
uint32_t gStackEntries[4]; // more fake undoables, told apart in the log
uint32_t gFakeMsgSrv[8];
uint32_t gFakeSound[16];
uint32_t gFakeCom[8];
uint32_t gFakeDir[16];

uint32_t __fastcall UAddRef(void *self, void *) { gEvents.push_back({kEvAddRef, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self) == reinterpret_cast<uintptr_t>(gFakeUndoObj))}); return 2; }
// 0 for gFakeUndoObj, from 1 for the stack entries.
uint32_t IdOf(const void *self)
{
    const auto *const at = static_cast<const uint32_t *>(self);
    return at == gFakeUndoObj ? 0 : static_cast<uint32_t>(at - gStackEntries) + 1;
}

uint32_t __fastcall URelease(void *self, void *) { gEvents.push_back({kEvRelease, IdOf(self)}); return 1; }
bool __fastcall UInit(void *, void *) { gEvents.push_back({kEvInit}); return true; }
void __fastcall UShutdown(void *self, void *) { gEvents.push_back({kEvShutdown, IdOf(self)}); }
uint32_t __fastcall UDo(void *, void *) { gEvents.push_back({kEvDo}); return gFakeDoRet; }
uint32_t __fastcall UUndo(void *, void *) { gEvents.push_back({kEvUndo}); return gFakeUndoRet; }
uint32_t __fastcall URedo(void *, void *) { gEvents.push_back({kEvRedo}); return gFakeRedoRet; }
bool __fastcall UFlag(void *, void *) { gEvents.push_back({kEvFlag}); return gFakeFlag != 0; }
uint32_t __fastcall UState(void *, void *) { gEvents.push_back({kEvState}); return gFakeState; }
int32_t __fastcall UTotalCost(void *, void *) { gEvents.push_back({kEvTotalCost}); return gFakeTotalCost; }
uint32_t __fastcall UActionType(void *, void *) { gEvents.push_back({kEvActionType}); return gFakeActionType; }
uint32_t __fastcall USubType(void *, void *) { gEvents.push_back({kEvSubType}); return gFakeSubType; }

void __fastcall SoundPlay(void *, void *, uint32_t ch, uint32_t key, uint32_t a, uint32_t b, uint32_t c)
{
    gEvents.push_back({kEvPlaySound, ch, key, a, b});
    (void)c;
}

bool __fastcall MsgSend(void *, void *, cIGZMessage2Standard *msg)
{
    gEvents.push_back({kEvMsgSend, msg->GetType(), msg->GetData1(), msg->GetData2(), msg->GetData3()});
    const uint32_t counted = msg->AddRef();
    gEvents.push_back({kEvMsgRefs, counted, msg->Release()});
    return true;
}

bool __fastcall ComGetCls(void *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    gEvents.push_back({kEvGetCls, clsid, iid});
    *out = gFakeUndoObj;
    return true;
}

void *__fastcall DirGetCom(void *, void *) { return gFakeCom; }

void *gUndoVT[20];
void *gMsgSrvVT[8];
void *gSoundVT[16];
void *gComVT[8];
void *gDirVT[16];
bool gInit = false;

void SetUpFakes()
{
    if (gInit) return;
    std::memset(gUndoVT, 0, sizeof(gUndoVT));
    gUndoVT[1] = reinterpret_cast<void *>(&UAddRef);
    gUndoVT[2] = reinterpret_cast<void *>(&URelease);
    gUndoVT[3] = reinterpret_cast<void *>(&UInit);
    gUndoVT[4] = reinterpret_cast<void *>(&UShutdown);
    gUndoVT[5] = reinterpret_cast<void *>(&UDo);
    gUndoVT[6] = reinterpret_cast<void *>(&UUndo);
    gUndoVT[7] = reinterpret_cast<void *>(&URedo);
    gUndoVT[10] = reinterpret_cast<void *>(&UFlag);
    gUndoVT[11] = reinterpret_cast<void *>(&UState);
    gUndoVT[13] = reinterpret_cast<void *>(&UTotalCost);
    gUndoVT[14] = reinterpret_cast<void *>(&UActionType);
    gUndoVT[15] = reinterpret_cast<void *>(&USubType);
    gFakeUndoObj[0] = reinterpret_cast<uint32_t>(gUndoVT);
    for (uint32_t &entry : gStackEntries) entry = gFakeUndoObj[0];

    std::memset(gMsgSrvVT, 0, sizeof(gMsgSrvVT));
    gMsgSrvVT[3] = reinterpret_cast<void *>(&MsgSend);
    gFakeMsgSrv[0] = reinterpret_cast<uint32_t>(gMsgSrvVT);

    std::memset(gSoundVT, 0, sizeof(gSoundVT));
    gSoundVT[11] = reinterpret_cast<void *>(&SoundPlay);
    gFakeSound[0] = reinterpret_cast<uint32_t>(gSoundVT);

    std::memset(gComVT, 0, sizeof(gComVT));
    gComVT[3] = reinterpret_cast<void *>(&ComGetCls);
    gFakeCom[0] = reinterpret_cast<uint32_t>(gComVT);

    std::memset(gDirVT, 0, sizeof(gDirVT));
    gDirVT[12] = reinterpret_cast<void *>(&DirGetCom);
    gFakeDir[0] = reinterpret_cast<uint32_t>(gDirVT);
    gInit = true;
}

struct UndoEnvScope {
    svcfx::AllocatorScope allocator;
    void *savedMsg;
    void *savedSound;
    uint8_t savedDir[0x64];
    int savedGuard;
    uint32_t savedBuy, savedSell, savedUndo, savedRedo;

    explicit UndoEnvScope(bool withSound)
    {
        savedMsg = *GameAddress<void *>(0x10f519c);
        savedSound = *GameAddress<void *>(0x10f51b4);
        std::memcpy(savedDir, GameAddress<void>(0x10c9390), sizeof(savedDir));
        savedGuard = *GameAddress<int>(0x10c93f4);
        savedUndo = *GameAddress<uint32_t>(0x10de544);
        savedRedo = *GameAddress<uint32_t>(0x10de548);
        savedBuy = *GameAddress<uint32_t>(0x10de5d4);
        savedSell = *GameAddress<uint32_t>(0x10de5d8);

        *GameAddress<void *>(0x10f519c) = gFakeMsgSrv;
        *GameAddress<void *>(0x10f51b4) = withSound ? gFakeSound : nullptr;
        *GameAddress<int>(0x10c93f4) = 1;
        std::memcpy(GameAddress<void>(0x10c9390), gFakeDir, sizeof(void *));
        *GameAddress<uint32_t>(0x10de544) = 0xff000393u;
        *GameAddress<uint32_t>(0x10de548) = 0xff000394u;
        *GameAddress<uint32_t>(0x10de5d4) = 0xff000429u;
        *GameAddress<uint32_t>(0x10de5d8) = 0xff000430u;
    }
    ~UndoEnvScope()
    {
        *GameAddress<void *>(0x10f519c) = savedMsg;
        *GameAddress<void *>(0x10f51b4) = savedSound;
        std::memcpy(GameAddress<void>(0x10c9390), savedDir, sizeof(savedDir));
        *GameAddress<int>(0x10c93f4) = savedGuard;
        *GameAddress<uint32_t>(0x10de544) = savedUndo;
        *GameAddress<uint32_t>(0x10de548) = savedRedo;
        *GameAddress<uint32_t>(0x10de5d4) = savedBuy;
        *GameAddress<uint32_t>(0x10de5d8) = savedSell;
    }
};

} // namespace

DIFF_TEST(ts_user_tool_undo_manager_4way_and_ctor, 0x7746ed)
{
    SetUpFakes();
    UndoEnvScope env(true);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x7746ed);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x774712);
    auto origDel = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x77475a);

    {
        uint8_t a[sizeof(cTSUserToolUndoManager)], b[sizeof(cTSUserToolUndoManager)];
        std::memset(a, 0xcd, sizeof(a));
        std::memset(b, 0xcd, sizeof(b));
        origCtor(a);
        cTSUserToolUndoManagerAdapters::Construct(reinterpret_cast<cTSUserToolUndoManager *>(b), nullptr);
        ++ctx.cases;
        if (!vtpair::SameBytes(a, b, sizeof(cTSUserToolUndoManager)))
            ctx.Fail("UndoManager ctor bytes differ");
        origDtor(a);
        cTSUserToolUndoManagerAdapters::Destruct(reinterpret_cast<cTSUserToolUndoManager *>(b), nullptr);
    }

    gEvents.reserve(64);
    for (int ctorMine = 0; ctorMine < 2; ++ctorMine) {
        for (int dtorMine = 0; dtorMine < 2; ++dtorMine) {
            for (uint32_t flags : {0u, 1u}) {
                gEvents.clear();
                uint64_t blocks = 0;
                void *afterWord = nullptr;
                {
                    AllocationCounter alloc;
                    void *mem = ::operator new(sizeof(cTSUserToolUndoManager));
                    if (ctorMine) {
                        cTSUserToolUndoManagerAdapters::Construct(static_cast<cTSUserToolUndoManager *>(mem), nullptr);
                    } else {
                        origCtor(mem);
                    }
                    auto *mgr = static_cast<cTSUserToolUndoManager *>(mem);
                    mgr->mUndoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
                    mgr->mUndoStack.push_back(nullptr);
                    mgr->mRedoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
                    if (dtorMine) {
                        cTSUserToolUndoManagerAdapters::DeletingDestructor(mgr, nullptr, flags);
                    } else {
                        origDel(mgr, flags);
                    }
                    if (!(flags & 1)) {
                        std::memcpy(&afterWord, mem, sizeof(afterWord));
                        ::operator delete(mem, sizeof(cTSUserToolUndoManager));
                    }
                    blocks = alloc.Blocks();
                }
                ++ctx.cases;
                if (blocks != 0)
                    ctx.Fail("UndoManager 4-way (ctor=%d dtor=%d flags=%u): leaked %llu blocks", ctorMine, dtorMine,
                             flags, static_cast<unsigned long long>(blocks));
                // 2 non-null entries -> Shutdown, Release, Shutdown, Release.
                const std::vector<Event> expected = {{kEvShutdown}, {kEvRelease}, {kEvShutdown}, {kEvRelease}};
                if (gEvents != expected)
                    ctx.Fail("UndoManager 4-way: unexpected Shutdown/Release order (%zu events)", gEvents.size());
                if (!(flags & 1)) {
                    const uint32_t w = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(afterWord));
                    if (!vtpair::IsTable(w, cTSUserToolUndoManager::kVTable))
                        ctx.Fail("UndoManager 4-way flags=0: unexpected vtable %08x", w);
                }
            }
        }
    }
}

DIFF_TEST(ts_user_tool_undo_manager_ops, 0x774994)
{
    SetUpFakes();
    auto origQI = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, void **)>(0x774861);
    auto origCreate = ctx.Original<void(__thiscall *)(void *, uint32_t, void **)>(0x77478d);
    auto origPush = ctx.Original<void(__thiscall *)(void *, void *)>(0x774994);
    auto origUndo = ctx.Original<void(__thiscall *)(void *)>(0x774aa7);
    auto origRedo = ctx.Original<void(__thiscall *)(void *)>(0x774893);
    auto origClear = ctx.Original<void(__thiscall *)(void *)>(0x7747b3);
    auto origCanUndo = ctx.Original<uint8_t(__thiscall *)(void *)>(0x774783);
    auto origCanRedo = ctx.Original<uint8_t(__thiscall *)(void *)>(0x774779);

    for (bool withSound : {false, true}) {
        UndoEnvScope env(withSound);

        // QI (null out, 1, kIid, miss).
        for (int nullOut = 0; nullOut < 2; ++nullOut) {
            for (uint32_t iid : {0u, 1u, cITSUserToolUndoManager::kIid, 0x9999u}) {
                cTSUserToolUndoManager a, b;
                void *oa = nullptr, *ob = nullptr;
                const uint8_t ra = origQI(&a, iid, nullOut ? nullptr : &oa);
                const uint8_t rb = b.QueryInterface(iid, nullOut ? nullptr : &ob) ? 1 : 0;
                ++ctx.cases;
                if (ra != rb || a.mRefCount != b.mRefCount || ((oa == &a) != (ob == &b)))
                    ctx.Fail("UndoManager QI mismatch");
            }
        }

        // CreateUndoable.
        {
            cTSUserToolUndoManager a, b;
            void *oa = nullptr, *ob = nullptr;
            gEvents.clear();
            origCreate(&a, 0x12345678u, &oa);
            const auto ea = gEvents;
            gEvents.clear();
            b.CreateUndoable(0x12345678u, reinterpret_cast<cITSUserToolUndoable **>(&ob));
            const auto eb = gEvents;
            ++ctx.cases;
            if (ea != eb || oa != ob) ctx.Fail("UndoManager CreateUndoable mismatch");
        }

        // PushAndDo across states, flag, costs, Do return codes.
        for (uint32_t state : {1u, 2u}) {
            for (uint32_t flag : {0u, 1u}) {
                for (int32_t cost : {-10, 0, 25}) {
                    for (uint32_t doRet : {0u, 1u}) {
                        gFakeState = state;
                        gFakeFlag = flag;
                        gFakeTotalCost = cost;
                        gFakeDoRet = doRet;
                        cTSUserToolUndoManager a, b;
                        a.mRedoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
                        b.mRedoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
                        gEvents.clear();
                        origPush(&a, gFakeUndoObj);
                        const auto ea = gEvents;
                        gEvents.clear();
                        b.PushAndDo(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
                        const auto eb = gEvents;
                        ++ctx.cases;
                        if (ea != eb || a.mUndoStack != b.mUndoStack || a.mRedoStack != b.mRedoStack)
                            ctx.Fail("UndoManager PushAndDo mismatch (st=%u fl=%u cost=%d do=%u)", state, flag, cost,
                                     doRet);
                        // Avoid ClearAll calling fakes twice during scope exit.
                        a.mUndoStack.clear();
                        a.mRedoStack.clear();
                        b.mUndoStack.clear();
                        b.mRedoStack.clear();
                    }
                }
            }
        }

        // Undo & Redo (success and failure).
        for (uint32_t fail : {0u, 1u}) {
            gFakeUndoRet = fail;
            gFakeRedoRet = fail;
            cTSUserToolUndoManager a, b;
            a.mUndoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
            b.mUndoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
            gEvents.clear();
            origUndo(&a);
            const auto ea = gEvents;
            gEvents.clear();
            b.Undo();
            const auto eb = gEvents;
            ++ctx.cases;
            if (ea != eb || a.mUndoStack != b.mUndoStack || a.mRedoStack != b.mRedoStack)
                ctx.Fail("UndoManager Undo mismatch (fail=%u)", fail);
            if (origCanUndo(&a) != (b.CanUndo() ? 1 : 0) || origCanRedo(&a) != (b.CanRedo() ? 1 : 0))
                ctx.Fail("UndoManager CanUndo/CanRedo mismatch");
            a.mUndoStack.clear();
            a.mRedoStack.clear();
            b.mUndoStack.clear();
            b.mRedoStack.clear();

            a.mRedoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
            b.mRedoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
            gEvents.clear();
            origRedo(&a);
            const auto ea2 = gEvents;
            gEvents.clear();
            b.Redo();
            const auto eb2 = gEvents;
            ++ctx.cases;
            if (ea2 != eb2 || a.mUndoStack != b.mUndoStack || a.mRedoStack != b.mRedoStack)
                ctx.Fail("UndoManager Redo mismatch (fail=%u)", fail);
            a.mUndoStack.clear();
            a.mRedoStack.clear();
            b.mUndoStack.clear();
            b.mRedoStack.clear();
        }

        // ClearAll with both stacks populated.
        {
            cTSUserToolUndoManager a, b;
            a.mUndoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
            a.mRedoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
            b.mUndoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
            b.mRedoStack.push_back(reinterpret_cast<cITSUserToolUndoable *>(gFakeUndoObj));
            gEvents.clear();
            origClear(&a);
            const auto ea = gEvents;
            gEvents.clear();
            b.ClearAll();
            const auto eb = gEvents;
            ++ctx.cases;
            if (ea != eb || !a.mUndoStack.empty() || !b.mUndoStack.empty() || !a.mRedoStack.empty() ||
                !b.mRedoStack.empty())
                ctx.Fail("UndoManager ClearAll mismatch");
        }
    }
}

namespace {

using Stack = std::vector<cITSUserToolUndoable *>;

// Up to five entries, some of them null.
Stack DrawStack(std::mt19937 &rng)
{
    Stack stack(rng() % 6);
    for (cITSUserToolUndoable *&entry : stack) {
        if (rng() % 3) entry = reinterpret_cast<cITSUserToolUndoable *>(&gStackEntries[rng() % std::size(gStackEntries)]);
    }
    return stack;
}

// One of the two private clearing functions on random stacks: what is called on the entries, in order, and both stacks after.
void RunClearStack(difftest::Context &ctx, const char *what, uint32_t rva, void (cTSUserToolUndoManager::*ours)(),
                   Stack cTSUserToolUndoManager::*cleared, Stack cTSUserToolUndoManager::*kept)
{
    SetUpFakes();
    UndoEnvScope env(true);
    const auto original = ctx.Original<void(__thiscall *)(void *)>(rva);
    int several = 0, withNull = 0, empty = 0, others = 0;
    for (const uint32_t seed : fuzz::Seeds(200)) {
        std::mt19937 rng(seed);
        cTSUserToolUndoManager a, b;
        a.mRefCount = b.mRefCount = rng();
        a.*cleared = b.*cleared = DrawStack(rng);
        a.*kept = b.*kept = DrawStack(rng);
        const Stack before = a.*kept;
        const Stack &entries = a.*cleared;
        const auto nulls = std::count(entries.begin(), entries.end(), nullptr);
        several += entries.size() - nulls > 1;
        withNull += nulls > 0;
        empty += entries.empty();
        others += !before.empty();

        gEvents.clear();
        original(&a);
        const auto expected = gEvents;
        gEvents.clear();
        (b.*ours)();
        const auto actual = gEvents;
        ++ctx.cases;
        if (expected != actual) ctx.Fail("%s seed %u: %zu calls, ours %zu, or others", what, seed, expected.size(), actual.size());
        if (!(a.*cleared).empty() || !(b.*cleared).empty()) ctx.Fail("%s seed %u: entries are left", what, seed);
        if (a.*kept != before || b.*kept != before) ctx.Fail("%s seed %u: the other stack changed", what, seed);
        if (a.mRefCount != b.mRefCount) ctx.Fail("%s seed %u: the count changed", what, seed);
        // The managers' destructors must not call the fakes.
        (a.*kept).clear();
        (b.*kept).clear();
    }
    fuzz::RequireOccurred(ctx, "several entries", several, 20);
    fuzz::RequireOccurred(ctx, "a null entry", withNull, 20);
    fuzz::RequireOccurred(ctx, "an empty stack", empty, 5);
    fuzz::RequireOccurred(ctx, "entries in the other stack", others, 20);
}

} // namespace

DIFF_TEST(UndoManager_ClearRedoStack, 0x774914)
{
    RunClearStack(ctx, "ClearRedoStack", 0x774914, &cTSUserToolUndoManager::ClearRedoStack, &cTSUserToolUndoManager::mRedoStack,
                  &cTSUserToolUndoManager::mUndoStack);
}

DIFF_TEST(UndoManager_ClearUndoStack, 0x774954)
{
    RunClearStack(ctx, "ClearUndoStack", 0x774954, &cTSUserToolUndoManager::ClearUndoStack, &cTSUserToolUndoManager::mUndoStack,
                  &cTSUserToolUndoManager::mRedoStack);
}

DIFF_TEST(UndoManager_PostUndoMessage, 0x7747c3)
{
    SetUpFakes();
    UndoEnvScope env(true);
    const auto original = ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(0x7747c3);
    cTSUserToolUndoManager manager;
    std::vector<Event> sent[2];
    gEvents.reserve(64);
    for (const uint32_t seed : fuzz::Seeds(100)) {
        std::mt19937 rng(seed);
        const uint32_t eventKind = rng() % 2 ? rng() % 4 : rng();
        const uint32_t actionType = rng();
        const uint32_t subType = rng();
        long long blocks[2];
        for (int side = 0; side < 2; ++side) {
            gEvents.clear();
            AllocationCounter heap;
            if (side == 0) original(&manager, eventKind, actionType, subType);
            else manager.PostUndoMessage(eventKind, actionType, subType);
            heap.Stop();
            blocks[side] = heap.Blocks();
            sent[side] = gEvents;
        }
        ++ctx.cases;
        if (sent[0] != sent[1] || sent[0].size() != 2) ctx.Fail("PostUndoMessage seed %u: the messages differ", seed);
        if (blocks[0] != 0 || blocks[1] != 0) {
            ctx.Fail("PostUndoMessage seed %u: blocks left %lld, ours %lld", seed, blocks[0], blocks[1]);
        }
    }
}
