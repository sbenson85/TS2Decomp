// Differential tests for cGZWinToolTipMgr (src/ui/cGZWinToolTipMgr.h, src/ui/cGZWinToolTipMgr.size.cpp)
// against the original binary.
// Covers:
//   0x960ce0 (Create factory), 0x960b98 (ctor), 0x960bea (dtor), 0x960c1a (deleting dtor, slot 6),
//   0x961073 (Release, slot 2), 0x960dd3 (DoMessage, slot 3),
//   0x960ed4 (Init, slot 4), 0x96112a (Shutdown, slot 5),
//   0x961306 (FindToolTip), 0x96136c (HideToolTip), 0x9613a8 (HandleTimerTick),
//   0x96141e (HandleSetBgColor), 0x96143e (HandleSetTextColor), 0x96145e (HandleShow),
//   0x96150e (HandleHide), 0x96151d (HandleUpdate), 0x961556 (PostToolTipMessage),
//   0x961598 (ShowToolTip), 0x9615ba (TimerCallback),
//   plus QueryInterface (slot 0, unhooked folded 0x7ce06f) and AddRef (slot 1, folded 0x148fb0).
#include "difftest.h"
#include "drawfx.h"
#include "gz/cGZMessageServer.h"
#include "gz/cIGZMessageTarget.h"
#include "ui/GZWinHelpers.h"
#include "ui/cGZWinToolTip.h"
#include "ui/cGZWinToolTipMgr.h"
#include "vt_pairs.h"

#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr uint32_t kMgrCell = 0x10f51ac;
constexpr uint32_t kMsgServerCell = 0x10f5198;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kBlockTag = 0x7e000000;

template <typename T>
T ReadAt(const void *base, size_t offset)
{
    T out{};
    std::memcpy(&out, static_cast<const uint8_t *>(base) + offset, sizeof(T));
    return out;
}

template <typename T>
void WriteAt(void *base, size_t offset, T value)
{
    std::memcpy(static_cast<uint8_t *>(base) + offset, &value, sizeof(T));
}

template <typename T>
void WritePtr(uintptr_t addr, T *ptr)
{
    void *target = nullptr;
    std::memcpy(&target, &addr, sizeof(target));
    std::memcpy(target, &ptr, sizeof(ptr));
}

template <typename T>
T *ReadPtr(uint32_t addr)
{
    T *out = nullptr;
    std::memcpy(&out, &addr, sizeof(out));
    return out;
}

// Recording fake for cIGZWinToolTip.
constexpr Slot kTipSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {0, Ret::Int, true, "GetWindow", ""},        // 3 (0x0c)
    {3, Ret::Int, true, "SetFont", "pii"},       // 4 (0x10)
    {1, Ret::Int, true, "SetRequest", "p"},      // 5 (0x14)
};
constexpr Iface kTipIface{"ToolTip", 6, kTipSlots};

// Recording fake for cIGZMessageServer.
constexpr Slot kMsgServerSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"},     // 0
    {0, Ret::Int, true, "AddRef", ""},               // 1
    {0, Ret::Int, true, "Release", ""},              // 2
    {1, Ret::Int, true, "MessageSend", "p"},         // 3
    {2, Ret::Int, true, "MessagePost", "pi"},        // 4 (0x10)
    {2, Ret::Int, true, "AddNotification", "ai"},    // 5 (0x14)
    {2, Ret::Int, true, "RemoveNotification", "ai"}, // 6 (0x18)
};
constexpr Iface kMsgServerIface{"MsgServer", 7, kMsgServerSlots};

// Recording fake for cIGZCallbackThread (default callback service at 0x10f59e8).
constexpr Slot kServiceSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {5, Ret::Int, true, "AddCallback", "aaiii"}, // 3
    {1, Ret::Int, true, "RemoveCallback", "i"},  // 4
};
constexpr Iface kServiceIface{"CallbackService", 5, kServiceSlots};

Fake gWinMgr, gMainWin, gTip, gTipWin, gMsgServer, gDefaultService;
std::vector<std::string> gPostedMessages;

alignas(16) uint8_t gBlock[sizeof(cGZWinToolTipMgr)];

void SetupFakes(difftest::Context &ctx)
{
    drawfx::ResetAll();
    gPostedMessages.clear();

    gWinMgr.Reset<fx_slots::cIGZWinMgr>(10);
    gMainWin.Reset<fx_slots::cIGZWin>(11);
    gTip.Reset<kTipIface>(12);
    gTipWin.Reset<fx_slots::cIGZWin>(13);
    gMsgServer.Reset<kMsgServerIface>(14);
    gDefaultService.Reset<kServiceIface>(15);
    gDefaultService.Returns(3, 1u);
    gDefaultService.Returns(4, 1u);
    gDefaultService.Embed(ctx.image.At(cRZCallbackTimer::kDefaultServiceRva));
    drawfx::AddRange(gBlock, sizeof(gBlock), kBlockTag);
    *static_cast<uint32_t *>(ctx.image.At(kMgrCell)) = P(&gWinMgr);
    *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell)) = P(&gMsgServer);

    gWinMgr.Returns(3, P(&gMainWin));
    gWinMgr.Returns(22, 1u);
    gMainWin.Returns(19, 1u);
    gMainWin.Returns(38, P(&gTipWin));
    gMainWin.Settle<21, 1>("a");
    gTip.Returns(3, P(&gTipWin));
    gTip.Returns(4, 1u);
    gTip.Returns(5, 1u);
    gMsgServer.Returns(4, 1u);
    gMsgServer.Returns(5, 1u);
    gMsgServer.Returns(6, 1u);

    gMainWin.On(43, [](Fake &, const uint32_t *args) -> uint32_t {
        if (args[0] == cGZWinToolTipMgr::kToolTipWindowId && args[1] == cIGZWinToolTip::kIID && args[2] != 0) {
            WritePtr(uintptr_t(args[2]), &gTip);
            return 1u;
        }
        return 0u;
    });

    gMsgServer.On(4, [](Fake &, const uint32_t *args) -> uint32_t {
        if (args[0] != 0) {
            const cGZMessage *const msg = ReadPtr<cGZMessage>(args[0]);
            char buf[96];
            std::snprintf(buf, sizeof(buf), "msg=%08x d1=%08x d2=%08x d3=%08x urgent=%u", msg->mId, msg->mData1,
                          msg->mNumber, msg->mData3, args[1]);
            gPostedMessages.emplace_back(buf);
            return 1u;
        }
        return 0u;
    });
}

struct GlobalsGuard {
    difftest::Context &ctx;
    uint32_t savedMgr = 0;
    uint32_t savedServer = 0;
    uint32_t savedFw = 0;
    uint8_t savedTimerGlobals[0x14]{}; // kLiveSetRva (8) + kLiveLockRva (8) + kDefaultServiceRva vptr (4)

    explicit GlobalsGuard(difftest::Context &c) : ctx(c)
    {
        savedMgr = *static_cast<uint32_t *>(ctx.image.At(kMgrCell));
        savedServer = *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell));
        savedFw = *static_cast<uint32_t *>(ctx.image.At(kFrameworkCell));
        std::memcpy(savedTimerGlobals, ctx.image.At(cRZCallbackTimer::kLiveSetRva), sizeof(savedTimerGlobals));
        ::new (ctx.image.At(cRZCallbackTimer::kLiveSetRva)) std::set<const cRZCallbackTimer *>();
        static_cast<cRZCriticalSection *>(ctx.image.At(cRZCallbackTimer::kLiveLockRva))->Construct();
        *static_cast<uint32_t *>(ctx.image.At(kMgrCell)) = P(&gWinMgr);
        *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell)) = P(&gMsgServer);
        *static_cast<uint32_t *>(ctx.image.At(kFrameworkCell)) = 0;
    }

    ~GlobalsGuard()
    {
        static_cast<cRZCriticalSection *>(ctx.image.At(cRZCallbackTimer::kLiveLockRva))->Destruct();
        std::destroy_at(static_cast<std::set<const cRZCallbackTimer *> *>(ctx.image.At(cRZCallbackTimer::kLiveSetRva)));
        std::memcpy(ctx.image.At(cRZCallbackTimer::kLiveSetRva), savedTimerGlobals, sizeof(savedTimerGlobals));
        *static_cast<uint32_t *>(ctx.image.At(kMgrCell)) = savedMgr;
        *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell)) = savedServer;
        *static_cast<uint32_t *>(ctx.image.At(kFrameworkCell)) = savedFw;
    }
};

struct MgrState {
    uint32_t refCount = 0;
    uint8_t initialized = 0;
    uint32_t timerPeriod = 0;
    uint32_t timerUnid10 = 0;
    uint8_t timerActive = 0;
    uint32_t showDelay = 0;
    uint32_t hideDelay = 0;
    uint32_t tickCount = 0;
    uint8_t visible = 0;
    uint32_t nextId = 0;
    uint32_t activeId = 0;

    bool operator==(const MgrState &o) const
    {
        return refCount == o.refCount && initialized == o.initialized && timerPeriod == o.timerPeriod &&
               timerUnid10 == o.timerUnid10 && timerActive == o.timerActive && showDelay == o.showDelay &&
               hideDelay == o.hideDelay && tickCount == o.tickCount && visible == o.visible && nextId == o.nextId &&
               activeId == o.activeId;
    }
};

MgrState Snapshot(const void *mgr)
{
    MgrState s;
    s.refCount = ReadAt<uint32_t>(mgr, 0x04);
    s.initialized = ReadAt<uint8_t>(mgr, 0x08);
    s.timerUnid10 = ReadAt<uint32_t>(mgr, 0x0c + 0x10);
    s.timerPeriod = ReadAt<uint32_t>(mgr, 0x0c + 0x14);
    s.timerActive = ReadAt<uint8_t>(mgr, 0x0c + 0x18);
    s.showDelay = ReadAt<uint32_t>(mgr, 0x34);
    s.hideDelay = ReadAt<uint32_t>(mgr, 0x38);
    s.tickCount = ReadAt<uint32_t>(mgr, 0x3c);
    s.visible = ReadAt<uint8_t>(mgr, 0x40);
    s.nextId = ReadAt<uint32_t>(mgr, 0x44);
    s.activeId = ReadAt<uint32_t>(mgr, 0x48);
    return s;
}

std::string DumpTrace()
{
    std::string out;
    for (const auto &c : drawfx::gLog) {
        char head[64];
        std::snprintf(head, sizeof(head), "%u#%u:%s(", c.object, c.slot, c.note ? c.note : "");
        out += head;
        for (size_t i = 0; i < c.words.size(); ++i) {
            char w[16];
            std::snprintf(w, sizeof(w), "%s%x", i ? "," : "", c.words[i]);
            out += w;
        }
        out += ')';
        if (!c.text.empty()) {
            out += c.text;
        }
        out += ';';
    }
    for (const auto &p : gPostedMessages) {
        out += "POST:";
        out += p;
        out += ';';
    }
    return out;
}

using CreateFn = void *(__cdecl *)();
using CtorFn = void *(__thiscall *)(void *);
using DtorFn = void(__thiscall *)(void *);
using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
using RefFn = uint32_t(__thiscall *)(void *);
using DoMsgFn = bool(__thiscall *)(void *, cGZMessage *);
using InitFn = bool(__thiscall *)(void *, cIGZFont *, int8_t, int8_t);
using ShutdownFn = bool(__thiscall *)(void *);
using FindTipFn = void *(__cdecl *)();
using PostMsgFn = bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
using IdFn = bool(__thiscall *)(void *, uint32_t);
using MsgBoolFn = bool(__thiscall *)(void *, cGZMessage *);
using MsgVoidFn = void(__thiscall *)(void *, cGZMessage *);
using CallbackFn = void(__cdecl *)(void *);

void MakeOrig(difftest::Context &ctx, void *mem)
{
    std::memset(mem, 0xaa, sizeof(cGZWinToolTipMgr));
    ctx.Original<CtorFn>(0x960b98)(mem);
}

void DestroyOrig(difftest::Context &ctx, void *mem)
{
    ctx.Original<DtorFn>(0x960bea)(mem);
}

cGZWinToolTipMgr *MakeOurs(void *mem)
{
    std::memset(mem, 0xaa, sizeof(cGZWinToolTipMgr));
    return ::new (mem) cGZWinToolTipMgr();
}

void DestroyOurs(cGZWinToolTipMgr *mgr)
{
    mgr->~cGZWinToolTipMgr();
}

} // namespace

DIFF_TEST(cGZWinToolTipMgr_CtorDtorAndSlots, 0x960b98)
{
    SetupFakes(ctx);
    GlobalsGuard g(ctx);
    ++ctx.cases;

    alignas(16) uint8_t origBuf[sizeof(cGZWinToolTipMgr)];
    alignas(16) uint8_t ourBuf[sizeof(cGZWinToolTipMgr)];

    MakeOrig(ctx, origBuf);
    cGZWinToolTipMgr *ours = MakeOurs(ourBuf);

    // Check vtable pair.
    const void *origVt = ReadAt<const void *>(origBuf, 0);
    const void *ourVt = ReadAt<const void *>(ourBuf, 0);
    if (origVt != ctx.image.At(cGZWinToolTipMgr::kVTable)) {
        ctx.Fail("orig vtable mismatch");
    }
    if (ourVt != cGZWinToolTipMgr::OwnVTable()) {
        ctx.Fail("our vtable mismatch");
    }
    if (!(Snapshot(origBuf) == Snapshot(ourBuf))) {
        ctx.Fail("ctor state mismatch");
    }

    // Table-driven check across QueryInterface (slot 0), AddRef (slot 1), Release (slot 2).
    const uint32_t iids[] = {1u, cIGZWinToolTipMgr::kIID, 0x12345678u};
    for (uint32_t iid : iids) {
        ++ctx.cases;
        void *origOut = nullptr;
        void *ourOut = nullptr;
        const bool rOrig = ctx.Original<QiFn>(0x7ce06f)(origBuf, iid, &origOut);
        const bool rOur = ours->QueryInterface(iid, &ourOut);
        if (rOrig != rOur || (origOut != nullptr) != (ourOut != nullptr) || !(Snapshot(origBuf) == Snapshot(ourBuf))) {
            ctx.Fail("QI mismatch for iid 0x%x", iid);
        }
    }

    // AddRef / Release decrement path (>1).
    ++ctx.cases;
    if (ctx.Original<RefFn>(0x148fb0)(origBuf) != ours->AddRef()) {
        ctx.Fail("AddRef mismatch");
    }
    if (ctx.Original<RefFn>(0x961073)(origBuf) != ours->Release()) {
        ctx.Fail("Release >1 mismatch");
    }
    if (!(Snapshot(origBuf) == Snapshot(ourBuf))) {
        ctx.Fail("AddRef/Release state mismatch");
    }

    // Deleting destructor with flags=0 (no free).
    ++ctx.cases;
    ctx.Original<DelDtorFn>(0x960c1a)(origBuf, 0);
    ours->~cGZWinToolTipMgr();

    // COM factory 0x960ce0: allocates 0x4c bytes and constructs cGZWinToolTipMgr.
    ++ctx.cases;
    void *const createdOrig = ctx.Original<CreateFn>(0x960ce0)();
    cIGZUnknown *const createdOurUnknown = cGZWinToolTipMgr::Create();
    if (!createdOrig || !createdOurUnknown) {
        ctx.Fail("Create returned null: orig=%p our=%p", createdOrig, createdOurUnknown);
    } else {
        auto *const createdOur = static_cast<cGZWinToolTipMgr *>(createdOurUnknown);
        if (ReadAt<const void *>(createdOrig, 0) != ctx.image.At(cGZWinToolTipMgr::kVTable)) {
            ctx.Fail("Create orig vtable mismatch");
        }
        if (ReadAt<const void *>(createdOur, 0) != cGZWinToolTipMgr::OwnVTable()) {
            ctx.Fail("Create our vtable mismatch");
        }
        if (!(Snapshot(createdOrig) == Snapshot(createdOur))) {
            ctx.Fail("Create state mismatch");
        }
        ctx.Original<DelDtorFn>(0x960c1a)(createdOrig, 1);
        delete createdOur;
    }

    // Release == 1 calls deleting destructor with flags=1 (heap object).
    ++ctx.cases;
    auto *heapOrig = ::operator new(sizeof(cGZWinToolTipMgr));
    MakeOrig(ctx, heapOrig);
    WriteAt<uint32_t>(heapOrig, 0x04, 1);
    const uint32_t relOrig = ctx.Original<RefFn>(0x961073)(heapOrig);

    auto *heapOur = new cGZWinToolTipMgr();
    cRZCallbackTimer *const heapOurTimer = &heapOur->mTimer;
    heapOur->mRefCount = 1;
    const uint32_t relOur = heapOur->Release();
    const auto &liveTimers = *static_cast<const std::set<const cRZCallbackTimer *> *>(
        ctx.image.At(cRZCallbackTimer::kLiveSetRva));
    if (relOrig != relOur || relOur != 0 || liveTimers.count(heapOurTimer) != 0) {
        ctx.Fail("Release == 1 mismatch: orig=%u our=%u stillLive=%zu", relOrig, relOur,
                 liveTimers.count(heapOurTimer));
    }
}

DIFF_TEST(cGZWinToolTipMgr_InitAndShutdown, 0x960ed4)
{
    GlobalsGuard g(ctx);

    auto runInit = [&](const char *label, bool hasMgr, bool hasMainWin, bool hasServer, bool insertOk,
                       bool alreadyInit) {
        ++ctx.cases;
        SetupFakes(ctx);
        *static_cast<uint32_t *>(ctx.image.At(kMgrCell)) = hasMgr ? P(&gWinMgr) : 0;
        *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell)) = hasServer ? P(&gMsgServer) : 0;
        gWinMgr.Returns(3, hasMainWin ? P(&gMainWin) : 0u);
        gMainWin.Returns(19, insertOk ? 1u : 0u);

        MakeOrig(ctx, gBlock);
        if (alreadyInit) WriteAt<uint8_t>(gBlock, 0x08, 1);
        int64_t blocksOrig = 0;
        bool rOrig = false;
        {
            difftest::AllocationCounter counter;
            rOrig = ctx.Original<InitFn>(0x960ed4)(gBlock, nullptr, 4, 2);
            blocksOrig = counter.Blocks();
        }
        const std::string tOrig = DumpTrace();
        const MgrState sOrig = Snapshot(gBlock);
        const bool cbOrig = ReadAt<uint32_t>(gBlock, 0x0c + 0x08) != 0;
        DestroyOrig(ctx, gBlock);

        SetupFakes(ctx);
        *static_cast<uint32_t *>(ctx.image.At(kMgrCell)) = hasMgr ? P(&gWinMgr) : 0;
        *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell)) = hasServer ? P(&gMsgServer) : 0;
        gWinMgr.Returns(3, hasMainWin ? P(&gMainWin) : 0u);
        gMainWin.Returns(19, insertOk ? 1u : 0u);

        cGZWinToolTipMgr *ours = MakeOurs(gBlock);
        if (alreadyInit) ours->mInitialized = true;
        int64_t blocksOur = 0;
        bool rOur = false;
        {
            difftest::AllocationCounter counter;
            rOur = ours->Init(nullptr, 4, 2);
            blocksOur = counter.Blocks();
        }
        const std::string tOur = DumpTrace();
        const MgrState sOur = Snapshot(gBlock);
        const bool cbOur = ReadAt<uint32_t>(gBlock, 0x0c + 0x08) != 0;
        DestroyOurs(ours);

        if (rOrig != rOur || !(sOrig == sOur) || cbOrig != cbOur || blocksOrig != blocksOur) {
            ctx.Fail("Init[%s] state/ret/alloc mismatch: r=%d/%d cb=%d/%d blocks=%lld/%lld", label, rOrig, rOur, cbOrig,
                     cbOur, static_cast<long long>(blocksOrig), static_cast<long long>(blocksOur));
        }
        if (tOrig != tOur) {
            ctx.Fail("Init[%s] trace mismatch:\n  orig: %s\n  our:  %s", label, tOrig.c_str(), tOur.c_str());
        }
    };

    runInit("normal", true, true, true, true, false);
    runInit("no_server", true, true, false, true, false);
    runInit("insert_fail", true, true, true, false, false);
    runInit("no_main", true, false, true, true, false);
    runInit("no_mgr", false, true, true, true, false);
    runInit("already_init", true, true, true, true, true);

    auto runShutdown = [&](const char *label, bool isInit, bool hasServer, bool hasMgr, bool hasTipWin) {
        ++ctx.cases;
        SetupFakes(ctx);
        *static_cast<uint32_t *>(ctx.image.At(kMgrCell)) = hasMgr ? P(&gWinMgr) : 0;
        *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell)) = hasServer ? P(&gMsgServer) : 0;
        gMainWin.Returns(38, hasTipWin ? P(&gTipWin) : 0u);

        MakeOrig(ctx, gBlock);
        if (isInit) {
            WriteAt<uint8_t>(gBlock, 0x08, 1);
            auto &timer = static_cast<cGZWinToolTipMgr *>(static_cast<void *>(gBlock))->mTimer;
            timer.SetPeriod(cGZWinToolTipMgr::kTimerPeriodMs);
            timer.SetCallback(&cGZWinToolTipMgr::TimerCallback, nullptr);
            timer.StartRepeating(0, nullptr);
            drawfx::gLog.clear();
        }
        const bool rOrig = ctx.Original<ShutdownFn>(0x96112a)(gBlock);
        const std::string tOrig = DumpTrace();
        const MgrState sOrig = Snapshot(gBlock);
        DestroyOrig(ctx, gBlock);

        SetupFakes(ctx);
        *static_cast<uint32_t *>(ctx.image.At(kMgrCell)) = hasMgr ? P(&gWinMgr) : 0;
        *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell)) = hasServer ? P(&gMsgServer) : 0;
        gMainWin.Returns(38, hasTipWin ? P(&gTipWin) : 0u);

        cGZWinToolTipMgr *ours = MakeOurs(gBlock);
        if (isInit) {
            ours->mInitialized = true;
            ours->mTimer.SetPeriod(cGZWinToolTipMgr::kTimerPeriodMs);
            ours->mTimer.SetCallback(&cGZWinToolTipMgr::TimerCallback, nullptr);
            ours->mTimer.StartRepeating(0, nullptr);
            drawfx::gLog.clear();
        }
        const bool rOur = ours->Shutdown();
        const std::string tOur = DumpTrace();
        const MgrState sOur = Snapshot(gBlock);
        DestroyOurs(ours);

        if (rOrig != rOur || !(sOrig == sOur) || tOrig != tOur) {
            ctx.Fail("Shutdown[%s] mismatch", label);
        }
    };

    runShutdown("not_init", false, true, true, true);
    runShutdown("normal", true, true, true, true);
    runShutdown("no_server", true, false, true, true);
    runShutdown("no_mgr", true, true, false, true);
    runShutdown("no_tip", true, true, true, false);
}

DIFF_TEST(cGZWinToolTipMgr_FindPostShowHide, 0x961306)
{
    GlobalsGuard g(ctx);

    for (int mode = 0; mode < 4; ++mode) {
        ++ctx.cases;
        SetupFakes(ctx);
        if (mode == 1) gWinMgr.Returns(22, 0u);
        if (mode == 2) *static_cast<uint32_t *>(ctx.image.At(kMgrCell)) = 0;
        if (mode == 3) gWinMgr.Returns(3, 0u);
        void *const rOrig = ctx.Original<FindTipFn>(0x961306)();
        const std::string tOrig = DumpTrace();

        SetupFakes(ctx);
        if (mode == 1) gWinMgr.Returns(22, 0u);
        if (mode == 2) *static_cast<uint32_t *>(ctx.image.At(kMgrCell)) = 0;
        if (mode == 3) gWinMgr.Returns(3, 0u);
        void *const rOur = cGZWinToolTipMgr::FindToolTip();
        const std::string tOur = DumpTrace();

        if (rOrig != rOur || tOrig != tOur) {
            ctx.Fail("FindToolTip[%d] mismatch", mode);
        }
    }

    for (int ok = 0; ok < 2; ++ok) {
        ++ctx.cases;
        SetupFakes(ctx);
        if (!ok) gWinMgr.Returns(22, 0u);
        MakeOrig(ctx, gBlock);
        const bool rOrig = ctx.Original<PostMsgFn>(0x961556)(gBlock, 0xe2c7c838u, 7, 9);
        const std::string tOrig = DumpTrace();
        DestroyOrig(ctx, gBlock);

        SetupFakes(ctx);
        if (!ok) gWinMgr.Returns(22, 0u);
        cGZWinToolTipMgr *ours = MakeOurs(gBlock);
        const bool rOur = ours->PostToolTipMessage(0xe2c7c838u, 7, 9);
        const std::string tOur = DumpTrace();
        DestroyOurs(ours);

        if (rOrig != rOur || tOrig != tOur) {
            ctx.Fail("PostToolTipMessage[%d] mismatch", ok);
        }
    }

    ++ctx.cases;
    SetupFakes(ctx);
    MakeOrig(ctx, gBlock);
    const bool srOrig = ctx.Original<IdFn>(0x961598)(gBlock, 42);
    const std::string stOrig = DumpTrace();
    const MgrState ssOrig = Snapshot(gBlock);
    DestroyOrig(ctx, gBlock);

    SetupFakes(ctx);
    cGZWinToolTipMgr *ours = MakeOurs(gBlock);
    const bool srOur = ours->ShowToolTip(42);
    const std::string stOur = DumpTrace();
    const MgrState ssOur = Snapshot(gBlock);
    DestroyOurs(ours);
    if (srOrig != srOur || stOrig != stOur || !(ssOrig == ssOur)) {
        ctx.Fail("ShowToolTip mismatch");
    }

    const uint32_t hideIds[] = {99u, 42u, cGZWinToolTipMgr::kHideAllId};
    for (uint32_t hid : hideIds) {
        ++ctx.cases;
        SetupFakes(ctx);
        MakeOrig(ctx, gBlock);
        WriteAt<uint8_t>(gBlock, 0x40, 1);
        WriteAt<uint32_t>(gBlock, 0x48, 42);
        const bool rOrig = ctx.Original<IdFn>(0x96136c)(gBlock, hid);
        const std::string tOrig = DumpTrace();
        const MgrState sOrig = Snapshot(gBlock);
        DestroyOrig(ctx, gBlock);

        SetupFakes(ctx);
        ours = MakeOurs(gBlock);
        ours->mVisible = true;
        ours->mActiveId = 42;
        const bool rOur = ours->HideToolTip(hid);
        const std::string tOur = DumpTrace();
        const MgrState sOur = Snapshot(gBlock);
        DestroyOurs(ours);

        if (rOrig != rOur || tOrig != tOur || !(sOrig == sOur)) {
            ctx.Fail("HideToolTip[0x%x] mismatch", hid);
        }
    }
}

DIFF_TEST(cGZWinToolTipMgr_MessagesAndTimer, 0x960dd3)
{
    GlobalsGuard g(ctx);

    auto runShow = [&](const char *label, uint32_t flags, bool initVisible, bool hasReq, bool hasTip) {
        ++ctx.cases;
        GZWinTooltipRequest reqOrig{};
        reqOrig.version = 1;
        reqOrig.flags = flags;
        GZWinTooltipRequest reqOur = reqOrig;

        cGZMessage msgOrig{cGZWinToolTipMgr::kMsgShow, 0, 0, 0};
        cGZMessage msgOur{cGZWinToolTipMgr::kMsgShow, 0, 0, 0};
        msgOrig.mData1Ptr = hasReq ? &reqOrig : nullptr;
        msgOur.mData1Ptr = hasReq ? &reqOur : nullptr;

        SetupFakes(ctx);
        if (!hasTip) gWinMgr.Returns(22, 0u);
        MakeOrig(ctx, gBlock);
        WriteAt<uint8_t>(gBlock, 0x40, initVisible ? 1 : 0);
        WriteAt<uint32_t>(gBlock, 0x48, 5);
        const bool rOrig = ctx.Original<DoMsgFn>(0x960dd3)(gBlock, &msgOrig);
        const std::string tOrig = DumpTrace();
        const MgrState sOrig = Snapshot(gBlock);
        DestroyOrig(ctx, gBlock);

        SetupFakes(ctx);
        if (!hasTip) gWinMgr.Returns(22, 0u);
        cGZWinToolTipMgr *ours = MakeOurs(gBlock);
        ours->mVisible = initVisible;
        ours->mActiveId = 5;
        const bool rOur = ours->DoMessage(&msgOur);
        const std::string tOur = DumpTrace();
        const MgrState sOur = Snapshot(gBlock);
        DestroyOurs(ours);

        if (rOrig != rOur || reqOrig.id != reqOur.id || !(sOrig == sOur) || tOrig != tOur) {
            ctx.Fail("HandleShow[%s] mismatch", label);
        }
    };

    runShow("flags0", 0, false, true, true);
    runShow("flags1", 1, false, true, true);
    runShow("flags2_hidden", 2, false, true, true);
    runShow("flags2_vis", 2, true, true, true);
    runShow("null_req", 0, false, false, true);
    runShow("no_tip", 0, false, true, false);

    for (int mode = 0; mode < 4; ++mode) {
        ++ctx.cases;
        GZWinTooltipRequest req{};
        req.version = 1;
        req.id = 77;
        cGZMessage msgOrig{cGZWinToolTipMgr::kMsgUpdate, 0, 0, 0};
        cGZMessage msgOur{cGZWinToolTipMgr::kMsgUpdate, 0, 0, 0};
        msgOrig.mData1Ptr = (mode == 2) ? nullptr : &req;
        msgOur.mData1Ptr = (mode == 2) ? nullptr : &req;

        SetupFakes(ctx);
        if (mode == 3) gWinMgr.Returns(22, 0u);
        MakeOrig(ctx, gBlock);
        WriteAt<uint8_t>(gBlock, 0x40, mode == 0 ? 0 : 1);
        const bool rOrig = ctx.Original<DoMsgFn>(0x960dd3)(gBlock, &msgOrig);
        const std::string tOrig = DumpTrace();
        const MgrState sOrig = Snapshot(gBlock);
        DestroyOrig(ctx, gBlock);

        SetupFakes(ctx);
        if (mode == 3) gWinMgr.Returns(22, 0u);
        cGZWinToolTipMgr *ours = MakeOurs(gBlock);
        ours->mVisible = (mode != 0);
        const bool rOur = ours->DoMessage(&msgOur);
        const std::string tOur = DumpTrace();
        const MgrState sOur = Snapshot(gBlock);
        DestroyOurs(ours);

        if (rOrig != rOur || tOrig != tOur || !(sOrig == sOur)) {
            ctx.Fail("HandleUpdate[%d] mismatch", mode);
        }
    }

    const uint32_t msgCases[][2] = {
        {cGZWinToolTipMgr::kMsgHide, 42},
        {cGZWinToolTipMgr::kMsgHide, 99},
        {cGZWinToolTipMgr::kMsgHideAll, 12},
        {cGZWinToolTipMgr::kMsgSetTextColor, 42},
        {cGZWinToolTipMgr::kMsgSetTextColor, 99},
        {cGZWinToolTipMgr::kMsgSetBgColor, 42},
        {cGZWinToolTipMgr::kMsgSetBgColor, 99},
        {0x12345678u, 0},
    };
    for (const auto &mc : msgCases) {
        ++ctx.cases;
        cGZMessage msgOrig{mc[0], mc[1], 0, 0};
        cGZMessage msgOur{mc[0], mc[1], 0, 0};

        SetupFakes(ctx);
        MakeOrig(ctx, gBlock);
        WriteAt<uint8_t>(gBlock, 0x40, 1);
        WriteAt<uint32_t>(gBlock, 0x48, 42);
        const bool rOrig = ctx.Original<DoMsgFn>(0x960dd3)(gBlock, &msgOrig);
        const std::string tOrig = DumpTrace();
        const MgrState sOrig = Snapshot(gBlock);
        DestroyOrig(ctx, gBlock);

        SetupFakes(ctx);
        cGZWinToolTipMgr *ours = MakeOurs(gBlock);
        ours->mVisible = true;
        ours->mActiveId = 42;
        const bool rOur = ours->DoMessage(&msgOur);
        const std::string tOur = DumpTrace();
        const MgrState sOur = Snapshot(gBlock);
        DestroyOurs(ours);

        if (rOrig != rOur || msgOrig.mData1 != msgOur.mData1 || tOrig != tOur || !(sOrig == sOur)) {
            ctx.Fail("DoMessage[0x%x, %u] mismatch", mc[0], mc[1]);
        }
    }

    for (int mode = 0; mode < 5; ++mode) {
        ++ctx.cases;
        cGZMessage msg{cGZWinToolTipMgr::kMsgTimerTick, 0, 0, 0};
        const bool hasServer = (mode != 0);
        const bool vis = (mode == 3 || mode == 4);
        const uint32_t ticks = (mode == 4) ? 2 : 0;
        const uint32_t showDelay = (mode == 1) ? 2 : 1;
        const uint32_t hideDelay = 3;

        SetupFakes(ctx);
        *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell)) = hasServer ? P(&gMsgServer) : 0;
        MakeOrig(ctx, gBlock);
        WriteAt<uint8_t>(gBlock, 0x40, vis ? 1 : 0);
        WriteAt<uint32_t>(gBlock, 0x34, showDelay);
        WriteAt<uint32_t>(gBlock, 0x38, hideDelay);
        WriteAt<uint32_t>(gBlock, 0x3c, ticks);
        WriteAt<uint32_t>(gBlock, 0x48, 77);
        const bool rOrig = ctx.Original<MsgBoolFn>(0x9613a8)(gBlock, &msg);
        const std::string tOrig = DumpTrace();
        const MgrState sOrig = Snapshot(gBlock);
        DestroyOrig(ctx, gBlock);

        SetupFakes(ctx);
        *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell)) = hasServer ? P(&gMsgServer) : 0;
        cGZWinToolTipMgr *ours = MakeOurs(gBlock);
        ours->mVisible = vis;
        ours->mShowDelayTicks = showDelay;
        ours->mHideDelayTicks = hideDelay;
        ours->mTickCount = ticks;
        ours->mActiveId = 77;
        const bool rOur = ours->HandleTimerTick(&msg);
        const std::string tOur = DumpTrace();
        const MgrState sOur = Snapshot(gBlock);
        DestroyOurs(ours);

        if (rOrig != rOur || tOrig != tOur || !(sOrig == sOur)) {
            ctx.Fail("HandleTimerTick[%d] mismatch", mode);
        }
    }

    for (int hasServer = 0; hasServer < 2; ++hasServer) {
        ++ctx.cases;
        SetupFakes(ctx);
        *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell)) = hasServer ? P(&gMsgServer) : 0;
        ctx.Original<CallbackFn>(0x9615ba)(nullptr);
        const std::string tOrig = DumpTrace();

        SetupFakes(ctx);
        *static_cast<uint32_t *>(ctx.image.At(kMsgServerCell)) = hasServer ? P(&gMsgServer) : 0;
        cGZWinToolTipMgr::TimerCallback(nullptr);
        const std::string tOur = DumpTrace();

        if (tOrig != tOur) {
            ctx.Fail("TimerCallback[%d] mismatch", hasServer);
        }
    }
}

DIFF_TEST(cGZWinToolTipMgr_DirectHelpersAndShape, 0x96141e)
{
    GlobalsGuard g(ctx);

    for (int which = 0; which < 3; ++which) {
        ++ctx.cases;
        cGZMessage msg{0, 42, 0, 0};
        SetupFakes(ctx);
        MakeOrig(ctx, gBlock);
        WriteAt<uint8_t>(gBlock, 0x40, 1);
        WriteAt<uint32_t>(gBlock, 0x48, 42);
        if (which == 0) ctx.Original<MsgBoolFn>(0x96143e)(gBlock, &msg);
        else if (which == 1) ctx.Original<MsgBoolFn>(0x96141e)(gBlock, &msg);
        else ctx.Original<MsgVoidFn>(0x96150e)(gBlock, &msg);
        const std::string tOrig = DumpTrace();
        DestroyOrig(ctx, gBlock);

        SetupFakes(ctx);
        cGZWinToolTipMgr *ours = MakeOurs(gBlock);
        ours->mVisible = true;
        ours->mActiveId = 42;
        if (which == 0) ours->HandleSetTextColor(&msg);
        else if (which == 1) ours->HandleSetBgColor(&msg);
        else ours->HandleHide(&msg);
        const std::string tOur = DumpTrace();
        DestroyOurs(ours);

        if (tOrig != tOur) {
            ctx.Fail("DirectHelper[%d] mismatch", which);
        }
    }

    // Smoke check that all 7 vtable slots are non-null (slot identity is covered by vt_pairs.cpp).
    ++ctx.cases;
    const void *const *origTable = static_cast<const void *const *>(ctx.image.At(cGZWinToolTipMgr::kVTable));
    const void *const *ourTable = static_cast<const void *const *>(cGZWinToolTipMgr::OwnVTable());
    for (int slot = 0; slot < 7; ++slot) {
        if (origTable[slot] == nullptr || ourTable[slot] == nullptr) {
            ctx.Fail("null vtable slot %d", slot);
        }
    }
}
