#include "ui/cTSUICommandManager.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesC.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ui/cTSLuaWindow.h"
#include "ui/cTSUICommandTargetWindow.h"

#include <list>

#pragma comment(linker, "/alternatename:_ts2_cTSUICommandManager_vftable=??_7cTSUICommandManager@@6BcTSUIService@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICommandManager_mgr_vftable=??_7cTSUICommandManager@@6BcITSUICommandManager@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICommandManager_msg_vftable=??_7cTSUICommandManager@@6BcIGZMessageTarget2@@@")

// The window the running script is for.
TS2_OWNED_STATIC(cRZAutoRefCount<cIGZWin>, 10de464);

namespace {

constexpr uint32_t kLuaOpenFlags = 0x2c;
constexpr uint32_t kGZStringIid = 0x089b7dc8u;

struct ScopedWinMgrQuery {
    ServiceQueryHolder holder{};

    ScopedWinMgrQuery() { holder.QueryWithIdsA(); }
    ~ScopedWinMgrQuery() { holder.ReleaseObject(); }

    ScopedWinMgrQuery(const ScopedWinMgrQuery &) = delete;
    ScopedWinMgrQuery &operator=(const ScopedWinMgrQuery &) = delete;

    ifaces::cIGZWinMgr *Get() const { return As<ifaces::cIGZWinMgr>(holder.mObject); }
};

} // namespace

void cTSUICommandManager::AssignWindowTarget(cIGZWin *window, const cIGZString &name,
                                             cRZAutoRefCount<cITSUICommandTargetWindow> &outTarget)
{
    if (!QueryWindowTarget(window, cITSUICommandTargetWindow::kIID, outTarget.AsPPVoid())) {
        cIGZCOM *com = GZCOM();
        if (com->GetClassObject(cTSUICommandTargetWindow::kClassId, cITSUICommandTargetWindow::kIID,
                                outTarget.AsPPVoid())) {
            if (outTarget->SetWindow(window, true)) {
                outTarget->AsCommandTarget()->SetName(name);
                outTarget->AsCommandTarget()->SetTargetId(window->GetID());
                RegisterWindowTarget(outTarget->AsCommandTarget());
            }
        }
    }
}

// 0x743745.
bool __cdecl IsWindowVisibleInHierarchy(cIGZWin *window)
{
    while (window != nullptr) {
        if (!window->IsVisible()) return false;
        window = As<cIGZWin>(window->GetParent());
    }
    return true;
}

// 0x73ddc2.
void __cdecl cTSUICommandManager::CommandLuaErrorHandler(cIGZLua5Thread *thread, int32_t errorCode,
                                                         const char *message)
{
    // Verified against 0x73ddc2 disassembly: calls thread slot 5 (0x14, result ignored), formats errorCode 1..5 into a
    // local cRZString via Sprintf, then immediately destroys it (retail stripped the debug trace/output sink).
    (void)thread->GetUserData();
    cRZString formatted;
    switch (errorCode) {
    case 1: formatted.Sprintf("Run-time:\n%s", message); break;
    case 2: formatted.Sprintf("File-related:\n%s", message); break;
    case 3: formatted.Sprintf("Syntax:\n%s", message); break;
    case 4: formatted.Sprintf("Allocation:\n%s", message); break;
    case 5: formatted.Sprintf("Unknown:\n%s", message); break;
    default: break;
    }
}

// 0x73c9a0.
cTSUICommandManager::cTSUICommandManager()
{
    mMessageIds.insert(kScriptMessageId);
}

// 0x73caac (deleting 0x73cb2f).
cTSUICommandManager::~cTSUICommandManager() noexcept = default;

// 0x73cb2f.
cTSUICommandManager *__fastcall cTSUICommandManager::DeletingDestructor(cTSUICommandManager *self, void *,
                                                                        uint32_t flags)
{
    self->cTSUICommandManager::~cTSUICommandManager();
    if ((flags & 1u) != 0) {
        ::operator delete(self, sizeof(cTSUICommandManager));
    }
    return self;
}

// 0x73d03b.
cITSUICommandManager *__cdecl cTSUICommandManager::Create()
{
    return new cTSUICommandManager();
}

// 0x73dafd (+8 thunk 0x73db3a, +12 thunk 0x73db42).
bool cTSUICommandManager::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid == cITSUICommandManager::kIID) {
        *out = static_cast<cITSUICommandManager *>(this);
        AddRef();
        return true;
    }
    return cTSUIService::QueryInterface(riid, out);
}

// 0x73dcde.
void cTSUICommandManager::RegisterLuaBindings()
{
    if (!mLua5) return;
    cIGZLua5Thread *thread = mLua5->GetMainThread();
    void *luaState = thread->GetLuaState();
    nTSUICommand::RegisterWindowClass(static_cast<lua_State *>(luaState));

    // cRZMessage2Standard::operator new is noexcept (RZMemory::Malloc); AddRef/Release guards match 0x73dd2f/0x73dd6e.
    cRZMessage2Standard *msg = new cRZMessage2Standard();
    if (msg != nullptr) msg->AddRef();
    msg->SetType(kLuaReadyMessageId);
    msg->SetIGZUnknown(mLua5.Get());
    auto *server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    server->MessageSend(msg);
    if (msg != nullptr) msg->Release();
}

// 0x73d845.
bool cTSUICommandManager::Init()
{
    cIGZCOM *com = GZCOM();
    com->GetClassObject(cIGZLua5Base::kClsid, cIGZLua5Base::kIid, mLua5.AsPPVoid());
    if (mLua5) {
        // DEVIATION(init): the original's is a static of this function (guard 0x10de468) that is released at exit
        // (0xd94c4d); DoMessage leaves it null, so there is nothing to release.
        mActiveTargetWindow = &ts2_rva_10de464;
        cIGZLua5Thread *thread = mLua5->GetMainThread();
        mLua5->SetErrorHandler(&CommandLuaErrorHandler, true);
        thread->SetUserData(mActiveTargetWindow);
        mLua5->Open(kLuaOpenFlags);
        RegisterLuaBindings();
    }
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

// 0x73dfa2.
bool cTSUICommandManager::Shutdown()
{
    if (mLua5) {
        mLua5->Close();
        mLua5 = nullptr;
    }
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

// 0x73d92e.
bool cTSUICommandManager::OnTick(uint32_t)
{
    for (auto &entry : mTargets) {
        if (entry.second) {
            entry.second->UpdatePendingCommands();
        }
    }
    if (!mWindowTargets.empty()) {
        ScopedWinMgrQuery winMgrQuery;
        ifaces::cIGZWinMgr *winMgr = winMgrQuery.Get();
        if (winMgr != nullptr) {
            std::list<cITSUICommandTarget *> pending;
            cRZAutoRefCount<cITSUICommandTargetWindow> winTarget;
            for (auto it = mWindowTargets.begin(); it != mWindowTargets.end();) {
                cITSUICommandTarget *target = it->second.Get();
                if (target == nullptr) {
                    it = mWindowTargets.erase(it);
                    continue;
                }
                if (target->GetPendingCommandCount() != 0) {
                    pending.push_back(target);
                    ++it;
                    continue;
                }
                winTarget = nullptr;
                if (target->QueryInterface(cITSUICommandTargetWindow::kIID, winTarget.AsPPVoid())) {
                    if (winTarget->GetWindow() != nullptr && winMgr->IsWindowRegistered(winTarget->GetWindow())) {
                        cIGZWin *mainWin = As<cIGZWin>(winMgr->GetMainWindow());
                        if (mainWin->IsAncestorOf(As<ifaces::cIGZWin>(winTarget->GetWindow())) &&
                            IsWindowVisibleInHierarchy(winTarget->GetWindow())) {
                            ++it;
                            continue;
                        }
                    }
                }
                it = mWindowTargets.erase(it);
            }
            if (!pending.empty()) {
                cITSUICommandTarget *first = pending.front();
                pending.pop_front();
                first->UpdatePendingCommands();
            }
        }
    }
    return true;
}

// 0x73d216.
cITSUICommandTarget *cTSUICommandManager::FindOrCreateWindowTarget(const cIGZString &name)
{
    ScopedWinMgrQuery winMgrQuery;
    ifaces::cIGZWinMgr *winMgr = winMgrQuery.Get();
    if (winMgr == nullptr) return nullptr;

    cRZString query(name);
    cIGZWin *root = As<cIGZWin>(winMgr->GetMainWindow());
    cRZAutoRefCount<cIGZWin> window;

    if (query.StartsWith("0x", 2, true)) {
        if (root != nullptr) {
            cRZString remaining(query, 0, 0xffffffffu);
            std::list<uint32_t> idPath;
            while (!remaining.mString.empty()) {
                cRZString token;
                rzini::SplitOff(remaining, ";", token);
                if (token.mString.empty()) {
                    token.mString.assign(remaining.mString);
                    remaining.Erase(0, 0xffffffffu);
                }
                idPath.push_back(hexparse::ParseHex32(token.ToChar()));
            }
            cRZAutoRefCount<cIGZWin> candidate;
            if (FindWindowByIdPath(&idPath, root, cIGZWin::kIid, candidate.AsPPVoid(), true)) {
                window = candidate;
            }
            if (window) {
                cRZAutoRefCount<cITSUICommandTargetWindow> winTarget;
                AssignWindowTarget(window.Get(), *window->GetCaption(), winTarget);
                if (winTarget) return winTarget->AsCommandTarget();
            }
        }
    } else {
        if (root != nullptr) {
            FindWindowByCaption(&query, root, window.AsOut());
        }
        if (window && IsWindowVisibleInHierarchy(window.Get())) {
            cRZAutoRefCount<cITSUICommandTargetWindow> winTarget;
            AssignWindowTarget(window.Get(), name, winTarget);
            if (winTarget) return winTarget->AsCommandTarget();
        }
    }
    return nullptr;
}

// 0x73cf2e.
bool cTSUICommandManager::QueryWindowTarget(cIGZWin *window, uint32_t riid, void **out)
{
    if (window == nullptr) return false;
    for (auto &entry : mWindowTargets) {
        cITSUICommandTarget *target = entry.second.Get();
        cRZAutoRefCount<cITSUICommandTargetWindow> winTarget;
        if (target != nullptr && target->QueryInterface(cITSUICommandTargetWindow::kIID, winTarget.AsPPVoid()) &&
            winTarget->GetWindow() == window) {
            return winTarget->QueryInterface(riid, out);
        }
    }
    return false;
}

// 0x73dc41.
bool cTSUICommandManager::InsertTarget(TargetMap &map, cITSUICommandTarget *target)
{
    if (target == nullptr) return false;
    uint32_t targetType = target->GetTargetType();
    if (targetType == 0) {
        targetType = mNextTargetType++;
        target->SetTargetType(targetType);
    } else if (map.find(target->GetTargetType()) != map.end()) {
        return true;
    }
    map[target->GetTargetType()] = target;
    return true;
}

// 0x73dd87.
bool cTSUICommandManager::RegisterWindowTarget(cITSUICommandTarget *target)
{
    return InsertTarget(mWindowTargets, target);
}

// 0x73d632.
bool cTSUICommandManager::HasPendingCommands()
{
    for (auto &entry : mTargets) {
        if (entry.second && entry.second->GetPendingCommandCount() != 0) return true;
    }
    if (!mWindowTargets.empty()) {
        ScopedWinMgrQuery winMgrQuery;
        if (winMgrQuery.Get() != nullptr) {
            for (auto &entry : mWindowTargets) {
                if (entry.second && entry.second->GetPendingCommandCount() != 0) return true;
            }
        }
    }
    return false;
}

// 0x73dccb.
bool cTSUICommandManager::RegisterTarget(cITSUICommandTarget *target)
{
    return InsertTarget(mTargets, target);
}

// 0x73dfd7.
bool cTSUICommandManager::UnregisterTarget(cITSUICommandTarget *target)
{
    if (target == nullptr || target->GetTargetType() == 0) return false;
    auto it = mTargets.find(target->GetTargetType());
    if (it == mTargets.end()) return false;
    mTargets.erase(it);
    return true;
}

// 0x73d199.
cITSUICommandTarget *cTSUICommandManager::GetFirstTarget()
{
    mIter = mTargets.begin();
    if (mIter == mTargets.end()) return nullptr;
    cITSUICommandTarget *target = mIter->second.Get();
    ++mIter;
    return target;
}

// 0x73d1fc.
cITSUICommandTarget *cTSUICommandManager::GetNextTarget()
{
    if (mIter == mTargets.end()) return nullptr;
    cITSUICommandTarget *target = mIter->second.Get();
    ++mIter;
    return target;
}

// 0x73d07e.
cITSUICommandTarget *cTSUICommandManager::FindTargetById(uint32_t targetId)
{
    for (auto &entry : mTargets) {
        if (entry.second && entry.second->GetTargetId() == targetId) return entry.second.Get();
    }
    for (auto &entry : mWindowTargets) {
        if (entry.second && entry.second->GetTargetId() == targetId) return entry.second.Get();
    }
    return nullptr;
}

// 0x73d0fc.
cITSUICommandTarget *cTSUICommandManager::FindTargetByName(const cIGZString &name)
{
    for (auto &entry : mTargets) {
        if (entry.second && entry.second->GetName()->IsEqual(name, false)) return entry.second.Get();
    }
    for (auto &entry : mWindowTargets) {
        if (entry.second && entry.second->GetName()->IsEqual(name, false)) return entry.second.Get();
    }
    return FindOrCreateWindowTarget(name);
}

// 0x73cba6.
bool cTSUICommandManager::DoMessage(void *message)
{
    auto *msg = static_cast<cIGZMessage2 *>(message);
    uint32_t msgType = msg->GetType();
    cRZAutoRefCount<cIGZMessage2Standard> stdMsg;
    if (msg->QueryInterface(cIGZMessage2Standard::kIid, stdMsg.AsPPVoid()) && msgType == kScriptMessageId) {
        if (mLua5) {
            cRZAutoRefCount<cIGZString> script;
            if (stdMsg->GetString(kGZStringIid, script.AsPPVoid()) && stdMsg->HasIGZUnknown()) {
                cIGZUnknown *unk = stdMsg->GetIGZUnknown();
                cRZAutoRefCount<cIGZWin> window;
                if (unk->QueryInterface(cIGZWin::kIid, window.AsPPVoid())) {
                    // Original 0x73cba6 checks &window != mActiveTargetWindow (always true: local vs global 0x10de464).
                    *mActiveTargetWindow = window;
                    // Original 0x73cba6 calls GetMainThread() twice (before SetTop and before DoString); preserve order.
                    cIGZLua5Thread *thread = mLua5->GetMainThread();
                    thread->SetTop(0);
                    cIGZLua5Thread *thread2 = mLua5->GetMainThread();
                    thread2->DoString(script->ToChar());
                    *mActiveTargetWindow = nullptr;
                }
            }
        }
    }
    return false;
}
