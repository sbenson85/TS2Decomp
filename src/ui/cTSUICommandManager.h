#pragma once
#include "game/owned.h"
#include "gz/PadSlots.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/ClassesRound4.h"
#include "rz/MessageIdSet.h"
#include "ui/cTSUICommandTarget.h"

#include <cstddef>
#include <cstdint>
#include <map>

// Typed COM interface views for cGZLua5 / cIGZLua5Thread (only the slots cTSUICommandManager calls).
// Neither class is implemented here; all calls go through virtual dispatch.
class cIGZLua5Thread;

using GZLua5ErrorHandler = void(__cdecl *)(cIGZLua5Thread *thread, int32_t errorCode, const char *message);

class cIGZLua5ThreadGetState : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    virtual void *GetLuaState() = 0;       // slot 4 (0x10)
    // Slot 5 gives what slot 6 keeps (gz/cIGZLua5Thread.h); CommandLuaErrorHandler (0x73ddc2) asks for it and ignores
    // it.
    virtual void *GetUserData() = 0;       // slot 5 (0x14)
    virtual void SetUserData(void *userData) = 0; // slot 6 (0x18)
};

class cIGZLua5ThreadSetTop : public padslots::PadAfter<cIGZLua5ThreadGetState, 8> {
public:
    virtual void SetTop(int32_t index) = 0; // slot 15 (0x3c)
};

class cIGZLua5Thread : public padslots::PadAfter<cIGZLua5ThreadSetTop, 58> {
public:
    virtual int32_t DoString(const char *code) = 0; // slot 74 (0x128)
};

class cIGZLua5Base : public cIGZUnknown {
public:
    static constexpr uint32_t kClsid = 0x4b2811aa;
    static constexpr uint32_t kIid = 0x6b2811a6;

    virtual cIGZLua5Thread *GetMainThread() = 0; // slot 3 (0x0c)
    virtual bool Open(uint32_t flags) = 0;       // slot 4 (0x10)
    virtual bool Close() = 0;                    // slot 5 (0x14)
};

class cIGZLua5 : public padslots::PadAfter<cIGZLua5Base, 7> {
public:
    virtual void SetErrorHandler(GZLua5ErrorHandler handler, bool enable) = 0; // slot 13 (0x34)
};

// cITSUICommandManager (iid 0x8c33862f, 10 slots): UI automation/scripting command manager interface.
class cITSUICommandManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x8c33862f;

    virtual bool HasPendingCommands() = 0;                              // slot 3 (0x73d632)
    virtual bool RegisterTarget(cITSUICommandTarget *target) = 0;       // slot 4 (0x73dccb)
    virtual bool UnregisterTarget(cITSUICommandTarget *target) = 0;     // slot 5 (0x73dfd7)
    virtual cITSUICommandTarget *GetFirstTarget() = 0;                  // slot 6 (0x73d199)
    virtual cITSUICommandTarget *GetNextTarget() = 0;                   // slot 7 (0x73d1fc)
    virtual cITSUICommandTarget *FindTargetById(uint32_t targetId) = 0; // slot 8 (0x73d07e)
    virtual cITSUICommandTarget *FindTargetByName(const cIGZString &name) = 0; // slot 9 (0x73d0fc)
};

// 0x743745 (__cdecl, 42 B): true when `window` is null or `window` and every ancestor reports IsVisible().
bool __cdecl IsWindowVisibleInHierarchy(cIGZWin *window);

class cITSUICommandTargetWindow;

// cTSUICommandManager (0x38 bytes, /O1): manages registered UI command targets, lazily wraps windows by
// id-path ("0x...") or caption in cTSUICommandTargetWindow, ticks pending commands, and executes Lua script
// messages (type 0xf70f296) against a bound target window stored in sActiveTargetWindow (0x10de464).
//
// Faces (RTTI order):
//   +0x00 cTSUIService (game vtable 0xdf59d8, 10 slots: 0..6 cTSUIService, 7..9 own virtuals)
//   +0x08 cITSUICommandManager (game vtable 0xdf5a04, 10 slots)
//   +0x0c cIGZMessageTarget2 (game vtable 0xdf5a30, 4 slots)
//
// Factory: 0x73d03b (registered by cTSUICOMDirector).
// Container allocators verified from disassembly: both std::map<uint32_t, cRZAutoRefCount<cITSUICommandTarget>>
// use CRT std::allocator (0x213c20 operator new(0x18), 0x213d61 / 0x213e70 operator delete(0x18));
// MessageIdSet (std::set<uint32_t>) uses CRT std::allocator (0x1c02fb / 0x1c0366 / 0x1c04a4).
class cTSUICommandManager : public cTSUIService, public cITSUICommandManager, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x38;
    static constexpr uint32_t kOriginalVTable = 0xdf59d8;
    static constexpr uint32_t kOriginalManagerVTable = 0xdf5a04;
    static constexpr uint32_t kOriginalMessageTargetVTable = 0xdf5a30;
    static constexpr uint32_t kScriptMessageId = 0x0f70f296;
    static constexpr uint32_t kLuaReadyMessageId = 0x2f70f7b2;

    using TargetMap = std::map<uint32_t, cRZAutoRefCount<cITSUICommandTarget>>;

    static const void *OwnVTable();
    static const void *OwnManagerVTable();
    static const void *OwnMessageTargetVTable();

    cTSUICommandManager();                    // 0x73c9a0
    ~cTSUICommandManager() noexcept override; // 0x73caac (deleting 0x73cb2f)
    static cTSUICommandManager *__fastcall DeletingDestructor(cTSUICommandManager *self, void *, uint32_t flags);

    cTSUICommandManager(const cTSUICommandManager &) = delete;
    cTSUICommandManager &operator=(const cTSUICommandManager &) = delete;

    // 0x73d03b (__cdecl): allocates and constructs a cTSUICommandManager, returning its +8 face.
    static cITSUICommandManager *__cdecl Create();

    // cIGZUnknown (shared across all three faces; +8 thunk 0x73db3a, +12 thunk 0x73db42)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x73dafd
    uint32_t AddRef() override { return cTSUIService::AddRef(); }
    uint32_t Release() override { return cTSUIService::Release(); }

    // cTSUIService overrides
    bool Init() override;                 // slot 3, 0x73d845
    bool Shutdown() override;             // slot 4, 0x73dfa2
    bool OnTick(uint32_t counter) override; // slot 5, 0x73d92e

    // New primary-face virtuals (slots 7..9)
    virtual cITSUICommandTarget *FindOrCreateWindowTarget(const cIGZString &name);         // slot 7, 0x73d216
    virtual bool QueryWindowTarget(cIGZWin *window, uint32_t riid, void **out);            // slot 8, 0x73cf2e
    virtual bool RegisterWindowTarget(cITSUICommandTarget *target);                        // slot 9, 0x73dd87

    // cITSUICommandManager (+8)
    bool HasPendingCommands() override;                               // slot 3, 0x73d632
    bool RegisterTarget(cITSUICommandTarget *target) override;        // slot 4, 0x73dccb
    bool UnregisterTarget(cITSUICommandTarget *target) override;      // slot 5, 0x73dfd7
    cITSUICommandTarget *GetFirstTarget() override;                   // slot 6, 0x73d199
    cITSUICommandTarget *GetNextTarget() override;                    // slot 7, 0x73d1fc
    cITSUICommandTarget *FindTargetById(uint32_t targetId) override;  // slot 8, 0x73d07e
    cITSUICommandTarget *FindTargetByName(const cIGZString &name) override; // slot 9, 0x73d0fc

    // cIGZMessageTarget2 (+12)
    bool DoMessage(void *message) override; // slot 3, 0x73cba6

    // 0x73dc41: inserts `target` into `map`, assigning mNextTargetType++ when target->GetTargetType() == 0.
    bool InsertTarget(TargetMap &map, cITSUICommandTarget *target);
    // 0x73dcde: registers Lua bindings on mLua5's main thread and broadcasts kLuaReadyMessageId.
    void RegisterLuaBindings();

    // 0x73ddc2 (__cdecl): Lua error handler registered by Init().
    static void __cdecl CommandLuaErrorHandler(cIGZLua5Thread *thread, int32_t errorCode, const char *message);

    uint32_t mNextTargetType = 1;                       // +0x10
    TargetMap mTargets;                                 // +0x14
    TargetMap::iterator mIter{};                        // +0x1c (DEVIATION(init): zeroed here; original leaves uninitialized until GetFirstTarget)
    TargetMap mWindowTargets;                           // +0x20
    MessageIdSet mMessageIds;                           // +0x28
    cRZAutoRefCount<cIGZLua5> mLua5;                    // +0x30
    cRZAutoRefCount<cIGZWin> *mActiveTargetWindow = nullptr; // +0x34 (DEVIATION(init): zeroed here; original leaves uninitialized until Init)

private:
    void AssignWindowTarget(cIGZWin *window, const cIGZString &name,
                            cRZAutoRefCount<cITSUICommandTargetWindow> &outTarget);
};

static_assert(sizeof(cTSUICommandManager) == cTSUICommandManager::kSize, "cTSUICommandManager size");
static_assert(offsetof(cTSUICommandManager, mNextTargetType) == 0x10, "mNextTargetType offset");
static_assert(offsetof(cTSUICommandManager, mTargets) == 0x14, "mTargets offset");
static_assert(offsetof(cTSUICommandManager, mIter) == 0x1c, "mIter offset");
static_assert(offsetof(cTSUICommandManager, mWindowTargets) == 0x20, "mWindowTargets offset");
static_assert(offsetof(cTSUICommandManager, mMessageIds) == 0x28, "mMessageIds offset");
static_assert(offsetof(cTSUICommandManager, mLua5) == 0x30, "mLua5 offset");
static_assert(offsetof(cTSUICommandManager, mActiveTargetWindow) == 0x34, "mActiveTargetWindow offset");

extern "C" const OwnedVTable ts2_cTSUICommandManager_vftable;
extern "C" const OwnedVTable ts2_cTSUICommandManager_mgr_vftable;
extern "C" const OwnedVTable ts2_cTSUICommandManager_msg_vftable;
inline const void *cTSUICommandManager::OwnVTable() { return &ts2_cTSUICommandManager_vftable; }
inline const void *cTSUICommandManager::OwnManagerVTable() { return &ts2_cTSUICommandManager_mgr_vftable; }
inline const void *cTSUICommandManager::OwnMessageTargetVTable() { return &ts2_cTSUICommandManager_msg_vftable; }
