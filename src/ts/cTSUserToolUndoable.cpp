#include "ts/cTSUserToolUndoable.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cITSGlobals.h"
#include "world/WorldService.h"

#include <cmath>
#include <new>

extern "C" int __cdecl _purecall(void);

namespace {

constexpr uint32_t kMsgWorldChanged = 0xeb425393u;
constexpr uint32_t kAdjustFundsKind = 6u;

class cIGameStateActiveFamilyView : public vtable_detail::Pad<14> {
public:
    virtual void *GetActiveFamily() = 0; // slot 14 (0x38)
};

class cIUIBridgeUndoFlagView : public vtable_detail::Pad<9> {
public:
    virtual uint32_t IsSandboxBuildAllowed() = 0; // slot 9 (0x24)
};

class cISimulatorFundsView : public vtable_detail::Pad<44> {
public:
    virtual void AdjustFamilyFunds(uint32_t kind, int32_t delta) = 0; // slot 44 (0xb0)
};

using ChildVector = std::vector<cRZAutoRefCount<cITSUserToolUndoable>>;

// 0x78f3ac, 0x78f3c9, 0x78f3e6
void ShutdownList(ChildVector &list)
{
    for (auto &entry : list) {
        entry->Shutdown();
    }
}

// 0x78efb2, 0x78ef12, 0x78ef8c
uint32_t DoList(ChildVector &list)
{
    for (auto &entry : list) {
        if (entry->Do() != 0) return 1;
    }
    return 0;
}

// 0x78f4fc, 0x78f466, 0x78f52a
uint32_t UndoListReverse(ChildVector &list)
{
    for (auto it = list.rbegin(); it != list.rend(); ++it) {
        if ((*it)->Undo() != 0) return 1;
    }
    return 0;
}

// 0x78f1f2, 0x78f152, 0x78f1cc
uint32_t RedoList(ChildVector &list)
{
    for (auto &entry : list) {
        if (entry->Redo() != 0) return 1;
    }
    return 0;
}

// 0x78f304, 0x78f2d6, 0x78f332
uint32_t CommitListReverse(ChildVector &list)
{
    for (auto it = list.rbegin(); it != list.rend(); ++it) {
        if ((*it)->Commit() != 0) return 1;
    }
    return 0;
}

} // namespace

// 0x78ecab
cTSUserToolUndoable::cTSUserToolUndoable()
    : mRefCount(0),
      mMessageIds(),
      mListenForMessages(false),
      mState(kStateUninit),
      mWorldDB(nullptr),
      mFlag(false),
      mPreChildren(),
      mPostChildren(),
      mMidChildren(),
      mValueToFloor(0.0f),
      mActionType(0),
      mSubType(0)
{
}

// 0x78ed0b
cTSUserToolUndoable::~cTSUserToolUndoable() = default;

// 0x78f110
bool cTSUserToolUndoable::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) return false;
    if (iid == 1u || iid == cITSUserToolUndoable::kIid) {
        *out = static_cast<cITSUserToolUndoable *>(this);
    } else if (iid == cITSUserToolUndoable::kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

// shared 0x145260
uint32_t cTSUserToolUndoable::AddRef()
{
    return ++mRefCount;
}

// 0x78f218
uint32_t cTSUserToolUndoable::Release()
{
    if (mState != kStateUninit && mListenForMessages && mRefCount == 2 && mState != kStateDisposed) {
        Shutdown();
    }
    const uint32_t remaining = --mRefCount;
    if (remaining == 0) {
        delete this;
        return 0;
    }
    return remaining;
}

// 0x78f080
bool cTSUserToolUndoable::Init()
{
    if (mListenForMessages) {
        mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    }
    mWorldDB = worldsvc::GetWorldDB();
    mState = kStateInit;
    auto *const stateCtrl = As<cIGameStateActiveFamilyView>(GetGameStateController());
    mFlag = (stateCtrl == nullptr || stateCtrl->GetActiveFamily() == nullptr);
    if (UnidentifiedFlag()) {
        auto *const uiBridge = As<cIUIBridgeUndoFlagView>(TSGlobals()->GetUIBridge());
        if (uiBridge != nullptr && uiBridge->IsSandboxBuildAllowed() != 0) {
            mFlag = false;
        }
    }
    return true;
}

// 0x78f377
void cTSUserToolUndoable::Shutdown()
{
    const bool listen = mListenForMessages;
    mState = kStateDisposed;
    if (listen) {
        mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    }
    ClearChildren();
    mWorldDB = nullptr;
}

// 0x78ef38
uint32_t cTSUserToolUndoable::Do()
{
    uint32_t err = DoList(mPreChildren);
    if (err == 0) {
        err = DoSelf();
        if (err == 0) {
            err = DoList(mMidChildren);
            if (err == 0) {
                err = DoList(mPostChildren);
            }
        }
    }
    AdjustFunds(UnidentifiedFlooredValue());
    mState = (err == 0) ? kStateDone : kStateFailed;
    return err;
}

// 0x78f494
uint32_t cTSUserToolUndoable::Undo()
{
    if (mState == kStateInit) {
        const uint32_t err = DoSelf();
        mState = (err == 0) ? kStateDone : kStateFailed;
        if (mState != kStateDone) {
            return err;
        }
    }
    uint32_t err = UndoListReverse(mPostChildren);
    if (err == 0) {
        err = UndoSelf();
        if (err == 0) {
            err = UndoListReverse(mMidChildren);
            if (err == 0) {
                err = UndoListReverse(mPreChildren);
            }
        }
    }
    AdjustFunds(-UnidentifiedFlooredValue());
    mState = (err != 0) ? kStateFailed : kStateUndone;
    return err;
}

// 0x78f178
uint32_t cTSUserToolUndoable::Redo()
{
    uint32_t err = RedoList(mPreChildren);
    if (err == 0) {
        err = RedoSelf();
        if (err == 0) {
            err = RedoList(mMidChildren);
            if (err == 0) {
                err = RedoList(mPostChildren);
            }
        }
    }
    AdjustFunds(UnidentifiedFlooredValue());
    mState = (err == 0) ? kStateDone : kStateFailed;
    return err;
}

// 0x78f27f
uint32_t cTSUserToolUndoable::Commit()
{
    mState = kStateDone;
    uint32_t err = CommitListReverse(mPostChildren);
    if (err == 0) {
        err = CommitSelf();
        if (err == 0) {
            err = CommitListReverse(mMidChildren);
            if (err == 0) {
                err = CommitListReverse(mPreChildren);
            }
        }
    }
    ClearChildren();
    mValueToFloor = 0.0f;
    mState = (err == 0) ? kStateInit : kStateFailed;
    return err;
}

// 0x78f360
void cTSUserToolUndoable::SetCost(int32_t cost)
{
    mValueToFloor = static_cast<float>(cost);
}

// 0x78efdb
int32_t cTSUserToolUndoable::UnidentifiedFlooredValue()
{
    if (UnidentifiedFlag()) return 0;
    return static_cast<int32_t>(std::floor(mValueToFloor));
}

// 0x78f403
int32_t cTSUserToolUndoable::GetTotalCost()
{
    if (UnidentifiedFlag()) return 0;
    int32_t total = UnidentifiedFlooredValue();
    for (auto &entry : mPostChildren) total += entry->GetTotalCost();
    for (auto &entry : mMidChildren) total += entry->GetTotalCost();
    for (auto &entry : mPreChildren) total += entry->GetTotalCost();
    return total;
}

// 0x78f558
void cTSUserToolUndoable::PostWorldChangedMessage(uint32_t data1)
{
    auto *const server = As<cIGZMessageServer2>(GetCachedMessageServer());
    if (server == nullptr) return;
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (auto *const raw = new cRZMessage2Standard()) {
        msg.Assign(As<cIGZMessage2Standard>(raw));
    }
    msg->SetType(kMsgWorldChanged);
    msg->SetData1(data1);
    server->MessageSend(msg.Get());
}

// 0x8261ba
uint32_t cTSUserToolUndoable::UndoSelf()
{
    return static_cast<uint32_t>(_purecall());
}

// 0x8261ba
uint32_t cTSUserToolUndoable::RedoSelf()
{
    return static_cast<uint32_t>(_purecall());
}

// 0x55e183
uint32_t cTSUserToolUndoable::CommitSelf()
{
    return UndoSelf();
}

// 0x78ee8a
void cTSUserToolUndoable::AdjustFunds(int32_t delta)
{
    cITSGlobals *const globals = TSGlobals();
    if (globals != nullptr) {
        auto *const sim = As<cISimulatorFundsView>(globals->GetSimulator());
        if (sim != nullptr) {
            sim->AdjustFamilyFunds(kAdjustFundsKind, delta);
        }
    }
}

// 0x78f02c
bool cTSUserToolUndoable::DoMessage(void *message)
{
    if (message == nullptr) return false;
    cRZAutoRefCount<cIGZUnknown> standard;
    return As<cIGZUnknown>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid());
}

// 0x78f0f9
void cTSUserToolUndoable::ListenFor(uint32_t messageId)
{
    mMessageIds.insert(messageId);
    mListenForMessages = true;
}

// 0x78f250
void cTSUserToolUndoable::ClearChildren()
{
    ShutdownList(mPreChildren);
    mPreChildren.clear();
    ShutdownList(mPostChildren);
    mPostChildren.clear();
    ShutdownList(mMidChildren);
    mMidChildren.clear();
}

// 0x78eeb1
void cTSUserToolUndoable::MakeChildrenFree()
{
    for (const auto &child : mPostChildren) child->SetCost(0);
    for (const auto &child : mMidChildren) child->SetCost(0);
    for (const auto &child : mPreChildren) child->SetCost(0);
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

cTSUserToolUndoable *__fastcall cTSUserToolUndoableAdapters::Construct(cTSUserToolUndoable *self, void *)
{
    return new (self) cTSUserToolUndoable();
}

void __fastcall cTSUserToolUndoableAdapters::Destruct(cTSUserToolUndoable *self, void *)
{
    self->cTSUserToolUndoable::~cTSUserToolUndoable();
}

cTSUserToolUndoable *__fastcall cTSUserToolUndoableAdapters::DeletingDestructor(cTSUserToolUndoable *self, void *,
                                                                                  uint32_t flags)
{
    self->cTSUserToolUndoable::~cTSUserToolUndoable();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolUndoable));
    return self;
}

bool __fastcall cTSUserToolUndoableAdapters::QueryInterface(cTSUserToolUndoable *self, void *, uint32_t iid,
                                                            void **out)
{
    return self->cTSUserToolUndoable::QueryInterface(iid, out);
}

uint32_t __fastcall cTSUserToolUndoableAdapters::Release(cTSUserToolUndoable *self, void *)
{
    return self->cTSUserToolUndoable::Release();
}

bool __fastcall cTSUserToolUndoableAdapters::Init(cTSUserToolUndoable *self, void *)
{
    return self->cTSUserToolUndoable::Init();
}

void __fastcall cTSUserToolUndoableAdapters::Shutdown(cTSUserToolUndoable *self, void *)
{
    self->cTSUserToolUndoable::Shutdown();
}

uint32_t __fastcall cTSUserToolUndoableAdapters::Do(cTSUserToolUndoable *self, void *)
{
    return self->cTSUserToolUndoable::Do();
}

uint32_t __fastcall cTSUserToolUndoableAdapters::Undo(cTSUserToolUndoable *self, void *)
{
    return self->cTSUserToolUndoable::Undo();
}

uint32_t __fastcall cTSUserToolUndoableAdapters::Redo(cTSUserToolUndoable *self, void *)
{
    return self->cTSUserToolUndoable::Redo();
}

uint32_t __fastcall cTSUserToolUndoableAdapters::Commit(cTSUserToolUndoable *self, void *)
{
    return self->cTSUserToolUndoable::Commit();
}

void __fastcall cTSUserToolUndoableAdapters::SetCost(cTSUserToolUndoable *self, void *, int32_t cost)
{
    self->cTSUserToolUndoable::SetCost(cost);
}

int32_t __fastcall cTSUserToolUndoableAdapters::FlooredValue(cTSUserToolUndoable *self, void *)
{
    return self->cTSUserToolUndoable::UnidentifiedFlooredValue();
}

int32_t __fastcall cTSUserToolUndoableAdapters::GetTotalCost(cTSUserToolUndoable *self, void *)
{
    return self->cTSUserToolUndoable::GetTotalCost();
}

void __fastcall cTSUserToolUndoableAdapters::PostWorldChangedMessage(cTSUserToolUndoable *self, void *, uint32_t data1)
{
    self->cTSUserToolUndoable::PostWorldChangedMessage(data1);
}

uint32_t __fastcall cTSUserToolUndoableAdapters::CommitSelf(cTSUserToolUndoable *self, void *)
{
    return self->cTSUserToolUndoable::CommitSelf();
}

void __fastcall cTSUserToolUndoableAdapters::AdjustFunds(cTSUserToolUndoable *self, void *, int32_t delta)
{
    self->cTSUserToolUndoable::AdjustFunds(delta);
}

bool __fastcall cTSUserToolUndoableAdapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<cTSUserToolUndoable *>(face)->cTSUserToolUndoable::DoMessage(message);
}

void __fastcall cTSUserToolUndoableAdapters::ListenFor(cTSUserToolUndoable *self, void *, uint32_t messageId)
{
    self->cTSUserToolUndoable::ListenFor(messageId);
}

void __fastcall cTSUserToolUndoableAdapters::ClearChildren(cTSUserToolUndoable *self, void *)
{
    self->cTSUserToolUndoable::ClearChildren();
}
