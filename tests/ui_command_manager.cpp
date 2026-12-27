// Differential tests for cTSUICommandManager (lane 261220n; src/ui/cTSUICommandManager.h, 0x38 bytes):
//   +0  0xdf59d8 (cTSUIService, 10 slots)
//   +8  0xdf5a04 (cITSUICommandManager, 10 slots)
//   +12 0xdf5a30 (cIGZMessageTarget2, 4 slots)
//
// Helpers:
//   0x73d03b cTSUICommandManager::Create
//   0x73c9a0 cTSUICommandManager::cTSUICommandManager
//   0x73caac cTSUICommandManager::~cTSUICommandManager
//   0x73cb2f cTSUICommandManager deleting destructor
//   0x73dafd cTSUICommandManager::QueryInterface (+8 thunk 0x73db3a, +12 thunk 0x73db42)
//   0x73d845 cTSUICommandManager::Init
//   0x73dfa2 cTSUICommandManager::Shutdown
//   0x73d92e cTSUICommandManager::OnTick
//   0x73d216 cTSUICommandManager::FindOrCreateWindowTarget
//   0x73cf2e cTSUICommandManager::QueryWindowTarget
//   0x73dd87 cTSUICommandManager::RegisterWindowTarget
//   0x73d632 cTSUICommandManager::HasPendingCommands
//   0x73dccb cTSUICommandManager::RegisterTarget
//   0x73dfd7 cTSUICommandManager::UnregisterTarget
//   0x73d199 cTSUICommandManager::GetFirstTarget
//   0x73d1fc cTSUICommandManager::GetNextTarget
//   0x73d07e cTSUICommandManager::FindTargetById
//   0x73d0fc cTSUICommandManager::FindTargetByName
//   0x73cba6 cTSUICommandManager::DoMessage
//   0x73dcde cTSUICommandManager::RegisterLuaBindings
//   0x73dc41 cTSUICommandManager::InsertTarget
//   0x743745 IsWindowVisibleInHierarchy
//   0x73ddc2 cTSUICommandManager::CommandLuaErrorHandler
//
// Narrowings documented:
//   - DEVIATION(init): original ctor 0x73c9a0 leaves mIter (+0x1c) and mActiveTargetWindow (+0x34) uninitialized
//     until GetFirstTarget / Init respectively. Our ctor zero-initializes both to avoid UB; tests memset buffers to 0
//     before calling original ctor 0x73c9a0 and verify fields +0x00..+0x37.
//   - Init (0x73d845) stores the address of the game static cell 0x10de464 in mActiveTargetWindow (+0x34).

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWin.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "ui/cTSLuaWindow.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSUICommandTarget.h"
#include "ui/cTSUICommandTargetWindow.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace cmdmgr_test {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using difftest::AllocationCounter;

void Log(const std::string &s)
{
    difftest::NotCounted nc;
    cc_test::cfx::Log(s);
}

inline void WriteOutPtr(uint32_t addr, void *ptr)
{
    std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(addr)), &ptr, sizeof(ptr));
}

template <class R, class... A> R CallThis(difftest::Context &ctx, uint32_t rva, void *self, A... args)
{
    return ctx.Original<R(__thiscall *)(void *, A...)>(rva)(self, args...);
}
template <class R, class... A> R CallCdecl(difftest::Context &ctx, uint32_t rva, A... args)
{
    return ctx.Original<R(__cdecl *)(A...)>(rva)(args...);
}

const vtpair::Entry kVtPairs[] = {
    {"cTSUICommandManager+0", cTSUICommandManager::kOriginalVTable, &cTSUICommandManager::OwnVTable},
    {"cTSUICommandManager+8", cTSUICommandManager::kOriginalManagerVTable, &cTSUICommandManager::OwnManagerVTable},
    {"cTSUICommandManager+12", cTSUICommandManager::kOriginalMessageTargetVTable,
     &cTSUICommandManager::OwnMessageTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kCellCom = 0x10c9378;      // actually framework; GetDirectorFrameworkObject uses COM director
constexpr uint32_t kCellActiveWin = 0x10de464;
constexpr uint32_t kCellMsgServer = 0x10f519c;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// Patches 0x824632 (operator new) and 0x824624 (operator delete) for cross-side STL/object parity.
struct HeapPatches {
    shape::CodePatch newPatch;
    shape::CodePatch delPatch;
    explicit HeapPatches(difftest::Context &)
        : newPatch(0x824632u, reinterpret_cast<const void *>(&GameNew)),
          delPatch(0x824624u, reinterpret_cast<const void *>(&GameDelete))
    {}
};

template <class R, class... A> R CallSlot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

uint32_t ReadU32(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, 4);
    return v;
}

bool SameLog(difftest::Context &ctx, const char *label, const std::vector<std::string> &a,
             const std::vector<std::string> &b)
{
    if (a == b) return true;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s: logs differ at %zu (orig %zu, ours %zu): orig='%s' ours='%s'", label, i, a.size(), b.size(),
             i < a.size() ? a[i].c_str() : "<end>", i < b.size() ? b[i].c_str() : "<end>");
    return false;
}

void ResetLog() { gLog.clear(); }

// A recording fake command target (and optional cITSUICommandTargetWindow face).
struct FakeTarget {
    Fake main;
    Fake winFace;
    std::string label;
    uint32_t id = 0;
    uint32_t type = 0;
    uint32_t pending = 0;
    cRZString name;
    void *boundWindow = nullptr;
    bool supportsWinFace = false;
    bool setWindowResult = true;

    explicit FakeTarget(const std::string &lbl) : main(lbl.c_str()), winFace((lbl + ".win").c_str()), label(lbl)
    {
        main.On(0, 2, [this](void *, const uint32_t *a) {
            Log(label + ".QI(" + Hex(a[0]) + ")");
            if (supportsWinFace && a[0] == cITSUICommandTargetWindow::kIID) {
                WriteOutPtr(a[1], winFace.get());
                Log(label + ".win.AddRef");
                return 1u;
            }
            if (a[0] == cITSUICommandTarget::kIID || a[0] == 1) {
                WriteOutPtr(a[1], main.get());
                Log(label + ".AddRef");
                return 1u;
            }
            return 0u;
        });
        main.On(1, 0, [this](void *, const uint32_t *) { Log(label + ".AddRef"); return 2u; });
        main.On(2, 0, [this](void *, const uint32_t *) { Log(label + ".Release"); return 1u; });
        main.On(3, 0, [this](void *, const uint32_t *) { Log(label + ".GetTargetId"); return id; });
        main.On(4, 1, [this](void *, const uint32_t *a) {
            Log(label + ".SetTargetId(" + Hex(a[0]) + ")");
            id = a[0];
            return 0u;
        });
        main.On(5, 0, [this](void *, const uint32_t *) { return type; });
        main.On(6, 1, [this](void *, const uint32_t *a) {
            Log(label + ".SetTargetType(" + Hex(a[0]) + ")");
            type = a[0];
            return 0u;
        });
        main.On(7, 0, [this](void *, const uint32_t *) {
            Log(label + ".GetName");
            return reinterpret_cast<uint32_t>(&name);
        });
        main.On(8, 1, [this](void *, const uint32_t *a) {
            const auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            Log(label + ".SetName(" + std::string(s->ToChar()) + ")");
            name = *s;
            return 0u;
        });
        main.On(23, 0, [this](void *, const uint32_t *) {
            Log(label + ".GetPendingCommandCount");
            return pending;
        });
        main.On(24, 0, [this](void *, const uint32_t *) {
            Log(label + ".UpdatePendingCommands");
            return 0u;
        });

        winFace.On(0, 2, [this](void *, const uint32_t *a) {
            Log(label + ".win.QI(" + Hex(a[0]) + ")");
            if (a[0] == cITSUICommandTargetWindow::kIID || a[0] == 1) {
                WriteOutPtr(a[1], winFace.get());
                Log(label + ".win.AddRef");
                return 1u;
            }
            return 0u;
        });
        winFace.On(1, 0, [this](void *, const uint32_t *) { Log(label + ".win.AddRef"); return 2u; });
        winFace.On(2, 0, [this](void *, const uint32_t *) { Log(label + ".win.Release"); return 1u; });
        winFace.On(3, 0, [this](void *, const uint32_t *) { return reinterpret_cast<uint32_t>(main.get()); });
        winFace.On(4, 2, [this](void *, const uint32_t *a) {
            Log(label + ".win.SetWindow(" + Hex(a[1]) + ")");
            if (setWindowResult) boundWindow = reinterpret_cast<void *>(a[0]);
            return setWindowResult ? 1u : 0u;
        });
        winFace.On(5, 0, [this](void *, const uint32_t *) {
            Log(label + ".win.GetWindow");
            return reinterpret_cast<uint32_t>(boundWindow);
        });
    }

    cITSUICommandTarget *get() { return static_cast<cITSUICommandTarget *>(main.get()); }
};

struct FakeWin {
    Fake f;
    std::string label;
    uint32_t id = 0;
    bool visible = true;
    void *parent = nullptr;
    cRZString caption;
    bool isAncestorAnswer = true;
    std::vector<FakeWin *> children;

    explicit FakeWin(const std::string &lbl) : f(lbl.c_str()), label(lbl)
    {
        f.On(0, 2, [this](void *, const uint32_t *a) {
            Log(label + ".QI(" + Hex(a[0]) + ")");
            if (a[0] == cIGZWin::kIid || a[0] == 1) {
                WriteOutPtr(a[1], f.get());
                Log(label + ".AddRef");
                return 1u;
            }
            return 0u;
        });
        f.On(1, 0, [this](void *, const uint32_t *) { Log(label + ".AddRef"); return 2u; });
        f.On(2, 0, [this](void *, const uint32_t *) { Log(label + ".Release"); return 1u; });
        f.On(11, 0, [this](void *, const uint32_t *) { return reinterpret_cast<uint32_t>(parent); });
        f.On(27, 1, [this](void *, const uint32_t *) {
            Log(label + ".IsAncestorOf");
            return isAncestorAnswer ? 1u : 0u;
        });
        f.On(37, 3, [this](void *, const uint32_t *a) {
            auto visitor = reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, void *)>(a[1]);
            auto *ctx = reinterpret_cast<void *>(a[2]);
            for (FakeWin *ch : children) {
                if (!visitor(f.get(), a[0], ch->f.get(), ctx)) return 0u;
            }
            return 1u;
        });
        f.On(78, 0, [this](void *, const uint32_t *) { return id; });
        f.On(86, 0, [this](void *, const uint32_t *) { return visible ? 1u : 0u; });
        f.On(89, 0, [this](void *, const uint32_t *) { return reinterpret_cast<uint32_t>(&caption); });
    }

    cIGZWin *get() { return static_cast<cIGZWin *>(f.get()); }
};

struct FakeLua {
    Fake lua{"lua"}, thread{"thread"};
    FakeLua()
    {
        lua.On(1, 0, [](void *, const uint32_t *) { Log("lua.AddRef"); return 2u; });
        lua.On(2, 0, [](void *, const uint32_t *) { Log("lua.Release"); return 1u; });
        lua.On(3, 0, [this](void *, const uint32_t *) {
            Log("lua.GetMainThread");
            return reinterpret_cast<uint32_t>(thread.get());
        });
        lua.On(4, 1, [](void *, const uint32_t *a) {
            Log("lua.Open(" + Hex(a[0]) + ")");
            return 1u;
        });
        lua.On(5, 0, [](void *, const uint32_t *) {
            Log("lua.Close");
            return 1u;
        });
        lua.On(13, 2, [](void *, const uint32_t *a) {
            Log("lua.SetErrorHandler(" + Hex(a[1]) + ")");
            return 0u;
        });

        thread.On(4, 0, [](void *, const uint32_t *) {
            Log("thread.GetLuaState");
            return 0x12345u;
        });
        thread.On(5, 0, [](void *, const uint32_t *) {
            Log("thread.slot5");
            return 0u;
        });
        thread.On(6, 1, [](void *, const uint32_t *a) {
            Log("thread.SetUserData(" + Hex(a[0] == 0 ? 0u : 1u) + ")");
            return 0u;
        });
        thread.On(15, 1, [](void *, const uint32_t *a) {
            Log("thread.SetTop(" + Hex(a[0]) + ")");
            return 0u;
        });
        thread.On(74, 1, [](void *, const uint32_t *a) {
            Log("thread.DoString(" + std::string(reinterpret_cast<const char *>(a[0])) + ")");
            return 0u;
        });
    }
};

struct StandinCom {
    Fake com{"com"};
    void *luaObj = nullptr;
    void *winTargetObj = nullptr;
    StandinCom()
    {
        com.On(3, 3, [this](void *, const uint32_t *a) {
            Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (a[0] == cIGZLua5Base::kClsid && a[1] == cIGZLua5Base::kIid && luaObj != nullptr) {
                WriteOutPtr(a[2], luaObj);
                Log("lua.AddRef");
                return 1u;
            }
            if (a[0] == cTSUICommandTargetWindow::kClassId && a[1] == cITSUICommandTargetWindow::kIID &&
                winTargetObj != nullptr) {
                WriteOutPtr(a[2], winTargetObj);
                Log("wt.win.AddRef");
                return 1u;
            }
            return 0u;
        });
    }
};

static StandinCom *gCom = nullptr;
void *__cdecl FakeGzCom() { return gCom ? gCom->com.get() : nullptr; }
void __cdecl FakeRegBindings(lua_State *) { Log("regBindings"); }

struct FakeMsgServer {
    Fake srv{"msgSrv"};
    FakeMsgServer()
    {
        srv.On(1, 0, [](void *, const uint32_t *) { Log("msgSrv.AddRef"); return 2u; });
        srv.On(2, 0, [](void *, const uint32_t *) { Log("msgSrv.Release"); return 1u; });
        srv.On(3, 1, [](void *, const uint32_t *a) {
            auto *m = reinterpret_cast<cIGZMessage2 *>(a[0]);
            Log("msgSrv.MessageSend(" + Hex(m->GetType()) + ")");
            return 1u;
        });
        srv.On(5, 2, [](void *, const uint32_t *a) {
            Log("msgSrv.AddNotification(" + Hex(a[1]) + ")");
            return 1u;
        });
        srv.On(6, 2, [](void *, const uint32_t *a) {
            Log("msgSrv.RemoveNotification(" + Hex(a[1]) + ")");
            return 1u;
        });
    }
};

struct StandinWinMgr {
    Fake fw{"fw"}, wm{"wm"};
    FakeWin *mainWin = nullptr;
    bool haveWm = true;
    bool registered = true;
    StandinWinMgr()
    {
        fw.On(5, 3, [this](void *, const uint32_t *a) {
            Log("fw.GetSystemService(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (haveWm && a[0] == uiworld::kWinMgrService && a[1] == uiworld::kWinMgrIid) {
                WriteOutPtr(a[2], wm.get());
                Log("wm.AddRef");
                return 1u;
            }
            if (a[0] == 0x04fa845bu && a[1] == 0x652294c7u) {
                return 0u;
            }
            WriteOutPtr(a[2], nullptr);
            return 0u;
        });
        wm.On(1, 0, [](void *, const uint32_t *) { Log("wm.AddRef"); return 2u; });
        wm.On(2, 0, [](void *, const uint32_t *) { Log("wm.Release"); return 1u; });
        wm.On(3, 0, [this](void *, const uint32_t *) {
            Log("wm.GetMainWindow");
            return mainWin ? reinterpret_cast<uint32_t>(mainWin->get()) : 0u;
        });
        wm.On(22, 1, [this](void *, const uint32_t *) {
            Log("wm.IsWindowRegistered");
            return registered ? 1u : 0u;
        });
    }
};

void PopulateManager(difftest::Context &ctx, void *mgr, FakeTarget &t1, FakeTarget &t2, FakeTarget &wt, FakeLua &lua,
                     bool orig)
{
    if (orig) {
        CallThis<bool>(ctx, 0x73dccb, static_cast<uint8_t *>(mgr) + 8, t1.get());
        CallThis<bool>(ctx, 0x73dccb, static_cast<uint8_t *>(mgr) + 8, t2.get());
        CallThis<bool>(ctx, 0x73dd87, mgr, wt.get());
    } else {
        auto *m = static_cast<cTSUICommandManager *>(mgr);
        m->RegisterTarget(t1.get());
        m->RegisterTarget(t2.get());
        m->RegisterWindowTarget(wt.get());
    }
    auto *m = static_cast<cTSUICommandManager *>(mgr);
    m->mLua5 = static_cast<cIGZLua5 *>(lua.lua.get());
}

} // namespace cmdmgr_test

// ---- 4-way cross-side populated ctor/dtor + AllocationCounter leak check ----
DIFF_TEST(UI_CommandManager_Lifecycle4Way, 0x73c9a0)
{
    using namespace cmdmgr_test;
    HeapPatches heap(ctx);
    std::vector<std::string> baselineLog;

    for (int ctorOrig = 0; ctorOrig <= 1; ++ctorOrig) {
        for (int dtorOrig = 0; dtorOrig <= 1; ++dtorOrig) {
            FakeTarget t1("t1"), t2("t2"), wt("wt");
            FakeLua lua;
            ResetLog();
            gLog.reserve(128);
            AllocationCounter ac;
            void *buf = ::operator new(cTSUICommandManager::kSize);
            std::memset(buf, 0, cTSUICommandManager::kSize); // DEVIATION(init): mIter & mActiveTargetWindow uninit in 0x73c9a0

            if (ctorOrig) {
                CallThis<void *>(ctx, 0x73c9a0, buf);
            } else {
                ::new (buf) cTSUICommandManager();
            }

            if (ctorOrig) {
                if (!vtpair::IsTableOf(ReadU32(buf, 0), vtpair::Side::Original, cTSUICommandManager::kOriginalVTable))
                    ctx.Fail("orig ctor +0 vtable mismatch");
                if (!vtpair::IsTableOf(ReadU32(buf, 8), vtpair::Side::Original, cTSUICommandManager::kOriginalManagerVTable))
                    ctx.Fail("orig ctor +8 vtable mismatch");
                if (!vtpair::IsTableOf(ReadU32(buf, 12), vtpair::Side::Original,
                                       cTSUICommandManager::kOriginalMessageTargetVTable))
                    ctx.Fail("orig ctor +12 vtable mismatch");
            } else {
                if (!vtpair::IsTableOf(ReadU32(buf, 0), vtpair::Side::Ours, cTSUICommandManager::kOriginalVTable))
                    ctx.Fail("our ctor +0 vtable mismatch");
                if (!vtpair::IsTableOf(ReadU32(buf, 8), vtpair::Side::Ours, cTSUICommandManager::kOriginalManagerVTable))
                    ctx.Fail("our ctor +8 vtable mismatch");
                if (!vtpair::IsTableOf(ReadU32(buf, 12), vtpair::Side::Ours,
                                       cTSUICommandManager::kOriginalMessageTargetVTable))
                    ctx.Fail("our ctor +12 vtable mismatch");
            }

            if (ReadU32(buf, 0x10) != 1) ctx.Fail("mNextTargetType != 1");
            auto *m = static_cast<cTSUICommandManager *>(buf);
            if (m->mMessageIds.size() != 1 || m->mMessageIds.count(cTSUICommandManager::kScriptMessageId) != 1)
                ctx.Fail("mMessageIds did not insert kScriptMessageId");

            PopulateManager(ctx, buf, t1, t2, wt, lua, ctorOrig != 0);
            if (dtorOrig) {
                CallThis<void *>(ctx, 0x73cb2f, buf, 1u);
            } else {
                cTSUICommandManager::DeletingDestructor(static_cast<cTSUICommandManager *>(buf), nullptr, 1u);
            }

            if (ac.Blocks() != 0 || ac.Bytes() != 0) {
                ctx.Fail("ctorOrig=%d dtorOrig=%d leaked blocks=%lld bytes=%lld", ctorOrig, dtorOrig, ac.Blocks(),
                         ac.Bytes());
            }
            if (ctorOrig == 0 && dtorOrig == 0) {
                baselineLog = gLog;
            } else {
                SameLog(ctx, "Lifecycle4Way", baselineLog, gLog);
            }
        }
    }

    // Directly verify DeletingDestructor (0x73cb2f) with flags=0 (no free) and flags=1 (frees).
    for (int orig = 0; orig <= 1; ++orig) {
        ResetLog();
        gLog.reserve(64);
        AllocationCounter ac;
        void *buf = ::operator new(cTSUICommandManager::kSize);
        std::memset(buf, 0, cTSUICommandManager::kSize);
        auto *m = ::new (buf) cTSUICommandManager();
        void *ret0 = orig ? CallThis<void *>(ctx, 0x73cb2f, buf, 0u)
                          : cTSUICommandManager::DeletingDestructor(m, nullptr, 0u);
        if (ret0 != buf) ctx.Fail("DeletingDestructor(flags=0) returned %p != %p (orig=%d)", ret0, buf, orig);
        if (ac.Blocks() != 1 || ac.Bytes() != static_cast<long long>(cTSUICommandManager::kSize)) {
            ctx.Fail("DeletingDestructor(flags=0) should not free buffer (orig=%d blocks=%lld bytes=%lld)", orig,
                     ac.Blocks(), ac.Bytes());
        }
        ::operator delete(buf, cTSUICommandManager::kSize);
        if (ac.Blocks() != 0 || ac.Bytes() != 0) {
            ctx.Fail("DeletingDestructor(flags=0) manual free leaked (orig=%d)", orig);
        }
    }
}

DIFF_TEST(UI_CommandManager_Create, 0x73d03b)
{
    using namespace cmdmgr_test;
    HeapPatches heap(ctx);

    gLog.reserve(128);
    AllocationCounter ac;
    void *origFace = CallCdecl<void *>(ctx, 0x73d03b);
    if (!origFace) {
        ctx.Fail("orig Create returned null");
        return;
    }
    auto *origObj = static_cast<uint8_t *>(origFace) - 8;
    const uint32_t origVt0 = ReadU32(origObj, 0);
    if (ReadU32(origObj, 0x10) != 1) ctx.Fail("orig Create mNextTargetType");
    CallThis<void *>(ctx, 0x73cb2f, origObj, 1u);

    cITSUICommandManager *ourFace = cTSUICommandManager::Create();
    if (!ourFace) {
        ctx.Fail("our Create returned null");
        return;
    }
    auto *ourObj = static_cast<cTSUICommandManager *>(ourFace);
    if (!vtpair::Same(origVt0, ReadU32(ourObj, 0))) ctx.Fail("Create +0 vtable");
    if (ourObj->mNextTargetType != 1) ctx.Fail("our Create mNextTargetType");
    delete ourObj;
    if (ac.Blocks() != 0 || ac.Bytes() != 0) ctx.Fail("Create leaked");
}

DIFF_TEST(UI_CommandManager_QueryInterface, 0x73dafd)
{
    using namespace cmdmgr_test;
    HeapPatches heap(ctx);
    const uint32_t iids[] = {0u, 1u, cITSUIService::kIid, cITSUICommandManager::kIID, 0xdeadbeefu};

    for (uint32_t iid : iids) {
        for (int nullOut = 0; nullOut <= 1; ++nullOut) {
            cTSUICommandManager orig, ours;
            void *origOut = reinterpret_cast<void *>(0x11111111u);
            void *ourOut = reinterpret_cast<void *>(0x11111111u);
            bool ro = CallThis<bool>(ctx, 0x73dafd, &orig, iid, nullOut ? nullptr : &origOut);
            bool ru = ours.QueryInterface(iid, nullOut ? nullptr : &ourOut);
            if (ro != ru) ctx.Fail("QI iid=%x nullOut=%d: %d vs %d", iid, nullOut, ro, ru);
            if (orig.mRefCount != ours.mRefCount) ctx.Fail("QI refcount mismatch");
            if (!nullOut && ro) {
                ptrdiff_t offO = static_cast<uint8_t *>(origOut) - reinterpret_cast<uint8_t *>(&orig);
                ptrdiff_t offU = static_cast<uint8_t *>(ourOut) - reinterpret_cast<uint8_t *>(&ours);
                if (offO != offU) ctx.Fail("QI offset iid=%x: %d vs %d", iid, int(offO), int(offU));
            }
        }
    }
    // Check +8 and +12 adjustor thunks in original vs our faces
    cTSUICommandManager o2, u2;
    void *po = nullptr, *pu = nullptr;
    CallThis<bool>(ctx, 0x73db3a, static_cast<cITSUICommandManager *>(&o2), cITSUICommandManager::kIID, &po);
    static_cast<cITSUICommandManager *>(&u2)->QueryInterface(cITSUICommandManager::kIID, &pu);
    if (static_cast<uint8_t *>(po) - reinterpret_cast<uint8_t *>(&o2) !=
        static_cast<uint8_t *>(pu) - reinterpret_cast<uint8_t *>(&u2))
        ctx.Fail("+8 thunk mismatch");
    po = pu = nullptr;
    CallThis<bool>(ctx, 0x73db42, static_cast<cIGZMessageTarget2 *>(&o2), cITSUICommandManager::kIID, &po);
    static_cast<cIGZMessageTarget2 *>(&u2)->QueryInterface(cITSUICommandManager::kIID, &pu);
    if (static_cast<uint8_t *>(po) - reinterpret_cast<uint8_t *>(&o2) !=
        static_cast<uint8_t *>(pu) - reinterpret_cast<uint8_t *>(&u2))
        ctx.Fail("+12 thunk mismatch");
}

DIFF_TEST(UI_CommandManager_InitShutdown, 0x73d845)
{
    using namespace cmdmgr_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    svcfx::AllocatorScope alloc;
    FakeMsgServer msgSrv;
    Fake msgFw("msgFw");
    msgFw.On(5, 3, [&](void *, const uint32_t *a) {
        if (a[0] == 0x04fa845bu && a[1] == 0x652294c7u) {
            WriteOutPtr(a[2], msgSrv.srv.get());
            Log("msgSrv.AddRef");
            return 1u;
        }
        WriteOutPtr(a[2], nullptr);
        return 0u;
    });
    StandinCom com;
    gCom = &com;
    shape::StandIn comPatch(0x1ae18du, &GZCOM, &FakeGzCom);
    shape::StandIn regPatch(0x73db4au, &nTSUICommand::RegisterWindowClass, &FakeRegBindings);
    cells.Set(uiworld::kCellFramework, msgFw.get());
    cells.Set(kCellMsgServer, msgSrv.srv.get());
    cells.Set(kCellActiveWin, 0u);
    cells.Set(0x10de468u, 1u); // Skip original CRT _Init_thread_header/atexit for static local 0x10de464.

    for (int haveLua = 0; haveLua <= 1; ++haveLua) {
        FakeLua lua;
        com.luaObj = haveLua ? lua.lua.get() : nullptr;

        cTSUICommandManager o, u;
        ResetLog();
        bool ro = CallThis<bool>(ctx, 0x73d845, &o);
        auto initO = gLog;
        uint32_t ptrO = reinterpret_cast<uint32_t>(o.mActiveTargetWindow);
        ResetLog();
        bool so = CallThis<bool>(ctx, 0x73dfa2, &o);
        auto shutO = gLog;

        ResetLog();
        bool ru = u.Init();
        auto initU = gLog;
        uint32_t ptrU = reinterpret_cast<uint32_t>(u.mActiveTargetWindow);
        ResetLog();
        bool su = u.Shutdown();
        auto shutU = gLog;

        if (ro != ru || so != su) ctx.Fail("Init/Shutdown return mismatch");
        if (ptrO != ptrU) ctx.Fail("mActiveTargetWindow %x vs %x", ptrO, ptrU);
        SameLog(ctx, "Init", initO, initU);
        SameLog(ctx, "Shutdown", shutO, shutU);

        // Exercise non-inlined RegisterLuaBindings directly (populated on u2/o2, null on o after Shutdown).
        cTSUICommandManager o2, u2;
        if (haveLua) {
            o2.mLua5 = static_cast<cIGZLua5 *>(lua.lua.get());
            u2.mLua5 = static_cast<cIGZLua5 *>(lua.lua.get());
        }
        ResetLog();
        CallThis<void>(ctx, 0x73dcde, &o2);
        auto regO = gLog;
        ResetLog();
        u2.RegisterLuaBindings();
        SameLog(ctx, "RegisterLuaBindings", regO, gLog);
        ResetLog();
        CallThis<void>(ctx, 0x73dcde, &o);
        auto regNullO = gLog;
        ResetLog();
        o.RegisterLuaBindings();
        SameLog(ctx, "RegisterLuaBindings.null", regNullO, gLog);
    }
    gCom = nullptr;
}

DIFF_TEST(UI_CommandManager_RegisterAndLookup, 0x73dc41)
{
    using namespace cmdmgr_test;
    HeapPatches heap(ctx);

    auto run = [&](bool orig) {
        FakeTarget t1("t1"), t2("t2"), t3("t3"), wt1("wt1"), tZero("t0");
        cTSUICommandManager m;
        t1.id = 0x10;
        t1.name.mString = "alpha";
        t2.id = 0x20;
        t2.type = 99;
        t2.name.mString = "beta";
        t3.id = 0x30;
        t3.type = 99; // duplicate type
        t3.name.mString = "gamma";
        wt1.id = 0x40;
        wt1.name.mString = "winTarget";
        ResetLog();

        auto regG = [&](cITSUICommandTarget *t) {
            return orig ? CallThis<bool>(ctx, 0x73dccb, static_cast<cITSUICommandManager *>(&m), t)
                        : m.RegisterTarget(t);
        };
        auto regW = [&](cITSUICommandTarget *t) {
            return orig ? CallThis<bool>(ctx, 0x73dd87, &m, t) : m.RegisterWindowTarget(t);
        };
        auto unreg = [&](cITSUICommandTarget *t) {
            return orig ? CallThis<bool>(ctx, 0x73dfd7, static_cast<cITSUICommandManager *>(&m), t)
                        : m.UnregisterTarget(t);
        };
        auto first = [&]() {
            return orig ? CallThis<cITSUICommandTarget *>(ctx, 0x73d199, static_cast<cITSUICommandManager *>(&m))
                        : m.GetFirstTarget();
        };
        auto next = [&]() {
            return orig ? CallThis<cITSUICommandTarget *>(ctx, 0x73d1fc, static_cast<cITSUICommandManager *>(&m))
                        : m.GetNextTarget();
        };
        auto byId = [&](uint32_t id) {
            return orig ? CallThis<cITSUICommandTarget *>(ctx, 0x73d07e, static_cast<cITSUICommandManager *>(&m), id)
                        : m.FindTargetById(id);
        };
        auto byName = [&](const cIGZString &n) {
            return orig ? CallThis<cITSUICommandTarget *>(ctx, 0x73d0fc, static_cast<cITSUICommandManager *>(&m), &n)
                        : m.FindTargetByName(n);
        };

        Log("regNull=" + std::to_string(regG(nullptr)));
        Log("reg1=" + std::to_string(regG(t1.get())) + ",type=" + Hex(t1.type));
        Log("reg2=" + std::to_string(regG(t2.get())) + ",type=" + Hex(t2.type));
        Log("regDup=" + std::to_string(regG(t3.get())));
        Log("regW=" + std::to_string(regW(wt1.get())) + ",type=" + Hex(wt1.type));
        Log("nextType=" + Hex(m.mNextTargetType));

        int count = 0;
        for (auto *p = first(); p != nullptr; p = next()) ++count;
        Log("iterCount=" + std::to_string(count));
        Log("nextAfterEnd=" + std::to_string(next() != nullptr));

        Log("byId10=" + std::to_string(byId(0x10) == t1.get()));
        Log("byId40=" + std::to_string(byId(0x40) == wt1.get()));
        Log("byId99=" + std::to_string(byId(0x99) == nullptr));
        Log("byNameAlpha=" + std::to_string(byName(cRZString("ALPHA")) == t1.get()));
        Log("byNameWin=" + std::to_string(byName(cRZString("WINTARGET")) == wt1.get()));

        Log("unregNull=" + std::to_string(unreg(nullptr)));
        Log("unreg0=" + std::to_string(unreg(tZero.get())));
        Log("unregMiss=" + std::to_string(unreg(wt1.get())));
        Log("unreg1=" + std::to_string(unreg(t1.get())));
        Log("unreg1again=" + std::to_string(unreg(t1.get())));
        return gLog;
    };

    auto logO = run(true);
    auto logU = run(false);
    SameLog(ctx, "RegisterAndLookup", logO, logU);
}

DIFF_TEST(UI_CommandManager_HasPendingAndOnTick, 0x73d92e)
{
    using namespace cmdmgr_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    StandinWinMgr wm;
    FakeWin mainWin("main"), childWin("child");
    childWin.id = 0x55;
    childWin.parent = mainWin.get();
    wm.mainWin = &mainWin;
    cells.Set(uiworld::kCellFramework, wm.fw.get());

    for (int scenario = 0; scenario < 6; ++scenario) {
        auto run = [&](bool orig) {
            FakeTarget g1("g1"), w1("w1"), w2("w2");
            cTSUICommandManager m;
            g1.pending = (scenario == 0) ? 1u : 0u;
            w1.supportsWinFace = (scenario != 4);
            w1.boundWindow = (scenario == 5) ? nullptr : childWin.get();
            w1.pending = (scenario == 1) ? 2u : 0u;
            w2.supportsWinFace = true;
            w2.boundWindow = childWin.get();
            w2.pending = (scenario == 1) ? 3u : 0u;
            wm.haveWm = (scenario != 2);
            wm.registered = (scenario != 3);
            mainWin.isAncestorAnswer = (scenario != 3);
            childWin.visible = (scenario != 3);

            m.RegisterTarget(g1.get());
            m.RegisterWindowTarget(w1.get());
            if (scenario == 1) m.RegisterWindowTarget(w2.get());
            if (scenario == 5) m.mWindowTargets[99] = nullptr;

            ResetLog();
            bool hp = orig ? CallThis<bool>(ctx, 0x73d632, static_cast<cITSUICommandManager *>(&m))
                           : m.HasPendingCommands();
            bool tk = orig ? CallThis<bool>(ctx, 0x73d92e, &m, 1u) : m.OnTick(1u);
            Log("hp=" + std::to_string(hp) + ",tk=" + std::to_string(tk) +
                ",wsize=" + std::to_string(m.mWindowTargets.size()));
            return gLog;
        };
        SameLog(ctx, "HasPendingAndOnTick", run(true), run(false));
    }
}

DIFF_TEST(UI_CommandManager_FindOrCreateAndQueryWindowTarget, 0x73d216)
{
    using namespace cmdmgr_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    StandinWinMgr wm;
    StandinCom com;
    gCom = &com;
    shape::StandIn comPatch(0x1ae18du, &GZCOM, &FakeGzCom);
    cells.Set(uiworld::kCellFramework, wm.fw.get());

    FakeWin mainWin("main"), child("child");
    mainWin.id = 0x10;
    child.id = 0x20;
    child.parent = mainWin.get();
    child.caption.mString = "PlayBtn";
    mainWin.children.push_back(&child);
    wm.mainWin = &mainWin;

    for (int mode = 0; mode < 4; ++mode) {
        auto run = [&](bool orig) {
            FakeTarget wt("wt");
            cTSUICommandManager m;
            wt.supportsWinFace = true;
            wt.setWindowResult = (mode != 3);
            com.winTargetObj = wt.winFace.get();
            wm.haveWm = (mode != 2);
            cRZString query(mode == 0 ? "0x10;0x20" : "PlayBtn");
            ResetLog();
            cITSUICommandTarget *res =
                orig ? CallThis<cITSUICommandTarget *>(ctx, 0x73d216, &m, &query)
                     : m.FindOrCreateWindowTarget(query);
            Log("res=" + std::to_string(res != nullptr) + ",wsize=" + std::to_string(m.mWindowTargets.size()));
            void *qout = nullptr;
            bool qr = orig ? CallThis<bool>(ctx, 0x73cf2e, &m, child.get(), cITSUICommandTargetWindow::kIID, &qout)
                           : m.QueryWindowTarget(child.get(), cITSUICommandTargetWindow::kIID, &qout);
            bool qn = orig ? CallThis<bool>(ctx, 0x73cf2e, &m, nullptr, cITSUICommandTargetWindow::kIID, &qout)
                           : m.QueryWindowTarget(nullptr, cITSUICommandTargetWindow::kIID, &qout);
            Log("qr=" + std::to_string(qr) + ",qn=" + std::to_string(qn));
            // Calling FindOrCreate again should hit QueryWindowTarget reuse path.
            cITSUICommandTarget *res2 =
                orig ? CallThis<cITSUICommandTarget *>(ctx, 0x73d216, &m, &query)
                     : m.FindOrCreateWindowTarget(query);
            Log("res2=" + std::to_string(res2 == res));
            // Miss in FindTargetByName delegates to FindOrCreateWindowTarget (covers 0x73d0fc tail).
            cRZString byNameQuery("PlayBtn");
            cITSUICommandTarget *res3 =
                orig ? CallThis<cITSUICommandTarget *>(ctx, 0x73d0fc, static_cast<cITSUICommandManager *>(&m),
                                                        &byNameQuery)
                     : m.FindTargetByName(byNameQuery);
            Log("res3=" + std::to_string(res3 != nullptr));
            return gLog;
        };
        SameLog(ctx, "FindOrCreateAndQueryWindowTarget", run(true), run(false));
    }
    gCom = nullptr;
}

DIFF_TEST(UI_CommandManager_DoMessage, 0x73cba6)
{
    using namespace cmdmgr_test;
    HeapPatches heap(ctx);
    uiworld::Cells cells(ctx);
    cells.Set(kCellActiveWin, 0u);
    cells.Set(0x10de468u, 1u); // Skip original CRT _Init_thread_header/atexit for static local 0x10de464.

    for (int scenario = 0; scenario < 7; ++scenario) {
        auto run = [&](bool orig) {
            FakeLua lua;
            FakeWin win("targetWin");
            cTSUICommandManager m;
            cRZString script("print(1)");
            script.AddRef(); // Keep stack fixture alive when DoMessage's cRZAutoRefCount releases its ref.
            Fake msg("msg");
            msg.On(0, 2, [&](void *, const uint32_t *a) {
                if (a[0] == cIGZMessage2Standard::kIid && scenario != 0) {
                    WriteOutPtr(a[1], msg.get());
                    Log("msg.AddRef");
                    return 1u;
                }
                return 0u;
            });
            msg.On(2, 0, [](void *, const uint32_t *) { Log("msg.Release"); return 1u; });
            msg.On(4, 0, [&](void *, const uint32_t *) {
                return (scenario == 1) ? 0x1234u : cTSUICommandManager::kScriptMessageId;
            });
            msg.On(29, 2, [&](void *, const uint32_t *a) {
                if (scenario == 3) return 0u;
                WriteOutPtr(a[1], &script);
                script.AddRef();
                return 1u;
            });
            msg.On(31, 0, [&](void *, const uint32_t *) { return scenario == 4 ? 0u : 1u; });
            msg.On(32, 0, [&](void *, const uint32_t *) { return reinterpret_cast<uint32_t>(win.get()); });

            m.mLua5 = (scenario == 2) ? nullptr : static_cast<cIGZLua5 *>(lua.lua.get());
            m.mActiveTargetWindow = reinterpret_cast<cRZAutoRefCount<cIGZWin> *>(ctx.image.At<uint32_t>(kCellActiveWin));
            *ctx.image.At<uint32_t>(kCellActiveWin) = 0u;
            if (scenario == 6) win.f.On(0, 2, [](void *, const uint32_t *) { return 0u; });

            ResetLog();
            bool r = orig ? CallThis<bool>(ctx, 0x73cba6, static_cast<cIGZMessageTarget2 *>(&m), msg.get())
                          : m.DoMessage(msg.get());
            Log("ret=" + std::to_string(r) + ",cell=" + Hex(*ctx.image.At<uint32_t>(kCellActiveWin)));
            return gLog;
        };
        SameLog(ctx, "DoMessage", run(true), run(false));
    }
}

DIFF_TEST(UI_CommandManager_Helpers, 0x743745)
{
    using namespace cmdmgr_test;
    HeapPatches heap(ctx);

    FakeWin root("root"), mid("mid"), leaf("leaf");
    mid.parent = root.get();
    leaf.parent = mid.get();

    for (int mask = 0; mask < 8; ++mask) {
        root.visible = (mask & 1) != 0;
        mid.visible = (mask & 2) != 0;
        leaf.visible = (mask & 4) != 0;
        bool ro = CallCdecl<bool>(ctx, 0x743745, leaf.get());
        bool ru = IsWindowVisibleInHierarchy(leaf.get());
        if (ro != ru) ctx.Fail("IsWindowVisibleInHierarchy mask=%d: %d vs %d", mask, ro, ru);
    }
    if (!IsWindowVisibleInHierarchy(nullptr) || !CallCdecl<bool>(ctx, 0x743745, static_cast<void *>(nullptr)))
        ctx.Fail("IsWindowVisibleInHierarchy(null)");

    FakeLua lua;
    for (int code = 0; code <= 6; ++code) {
        ResetLog();
        CallCdecl<void>(ctx, 0x73ddc2, lua.thread.get(), code, "err");
        auto logO = gLog;
        ResetLog();
        cTSUICommandManager::CommandLuaErrorHandler(static_cast<cIGZLua5Thread *>(lua.thread.get()), code, "err");
        SameLog(ctx, "CommandLuaErrorHandler", logO, gLog);
    }
}
