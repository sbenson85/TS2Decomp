#include "ts/cTSUserToolUndoManager.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSUserToolUndoable.h"

#include <new>

namespace {

constexpr uint32_t kMsgUndoEvent = 0x98u;
constexpr uint32_t kEventFailed = 0u;
constexpr uint32_t kEventDo = 1u;
constexpr uint32_t kEventUndo = 2u;
constexpr uint32_t kEventRedo = 3u;
constexpr size_t kMaxUndoEntries = 0x3fffffffu;

class cISoundPlayUiView : public vtable_detail::Pad<11> {
public:
    virtual void PlayUiSound(uint32_t channel, uint32_t soundKey, uint32_t a, uint32_t b,
                             uint32_t c) = 0; // slot 11 (0x2c)
};

void PlaySoundKey(uint32_t key)
{
    if (GetCachedSoundProbe() != nullptr) {
        As<cISoundPlayUiView>(GetCachedSoundProbe())->PlayUiSound(1u, key, 0, 0, 0);
    }
}

void ClearStack(std::vector<cITSUserToolUndoable *> &stack)
{
    for (cITSUserToolUndoable *&entry : stack) {
        if (entry != nullptr) {
            entry->Shutdown();
            entry->Release();
            entry = nullptr;
        }
    }
    stack.erase(stack.begin(), stack.end());
}

} // namespace

// 0x7746ed
cTSUserToolUndoManager::cTSUserToolUndoManager() : mRefCount(0), mUndoStack(), mRedoStack() {}

// 0x774712
cTSUserToolUndoManager::~cTSUserToolUndoManager()
{
    cTSUserToolUndoManager::ClearAll();
}

// 0x774861
bool cTSUserToolUndoManager::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) return false;
    if (iid == 1u || iid == cITSUserToolUndoManager::kIid) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

// shared 0x148fb0
uint32_t cTSUserToolUndoManager::AddRef()
{
    return ++mRefCount;
}

// shared 0x1aafb0
uint32_t cTSUserToolUndoManager::Release()
{
    const uint32_t remaining = --mRefCount;
    if (remaining == 0) {
        delete this;
        return 0;
    }
    return remaining;
}

// 0x77478d
void cTSUserToolUndoManager::CreateUndoable(uint32_t clsid, cITSUserToolUndoable **out)
{
    void *raw = nullptr;
    GZCOM()->GetClassObject(clsid, cITSUserToolUndoable::kIid, &raw);
    *out = static_cast<cITSUserToolUndoable *>(raw);
    (*out)->Init();
}

// 0x774994
void cTSUserToolUndoManager::PushAndDo(cITSUserToolUndoable *undoable)
{
    if (undoable->GetState() != cTSUserToolUndoable::kStateDone) {
        if (!undoable->UnidentifiedFlag()) {
            if (undoable->GetTotalCost() > 0) {
                PlaySoundKey(ts2_rva_10de5d4);
            } else if (undoable->GetTotalCost() < 0) {
                PlaySoundKey(ts2_rva_10de5d8);
            }
        }
        if (undoable->Do() != 0) {
            ClearAll();
            return;
        }
    }
    if (mUndoStack.size() == kMaxUndoEntries) {
        cITSUserToolUndoable *&oldest = mUndoStack.front();
        if (oldest != nullptr) {
            oldest->Shutdown();
            oldest->Release();
            oldest = nullptr;
        }
        mUndoStack.erase(mUndoStack.begin());
    }
    if (undoable->GetState() == cTSUserToolUndoable::kStateDone) {
        undoable->AddRef();
        mUndoStack.push_back(undoable);
        ClearRedoStack();
    }
    const uint32_t actionType = undoable->GetActionType();
    const uint32_t subType = undoable->GetSubType();
    PostUndoMessage(kEventDo, actionType, subType);
}

// 0x774aa7
void cTSUserToolUndoManager::Undo()
{
    uint32_t eventKind = kEventUndo;
    cITSUserToolUndoable *const item = mUndoStack.back();
    const uint32_t actionType = item->GetActionType();
    const uint32_t subType = item->GetSubType();
    if (item->Undo() == 0) {
        mRedoStack.push_back(item);
        mUndoStack.pop_back();
        PlaySoundKey(ts2_rva_10de544);
    } else {
        ClearUndoStack();
        eventKind = kEventFailed;
    }
    PostUndoMessage(eventKind, actionType, subType);
}

// 0x774893
void cTSUserToolUndoManager::Redo()
{
    uint32_t eventKind = kEventRedo;
    cITSUserToolUndoable *const item = mRedoStack.back();
    const uint32_t actionType = item->GetActionType();
    const uint32_t subType = item->GetSubType();
    if (item->Redo() == 0) {
        mUndoStack.push_back(item);
        mRedoStack.pop_back();
        PlaySoundKey(ts2_rva_10de548);
    } else {
        ClearRedoStack();
        eventKind = kEventFailed;
    }
    PostUndoMessage(eventKind, actionType, subType);
}

// 0x7747b3
void cTSUserToolUndoManager::ClearAll()
{
    ClearUndoStack();
    ClearRedoStack();
}

// 0x774783
bool cTSUserToolUndoManager::CanUndo()
{
    return !mUndoStack.empty();
}

// 0x774779
bool cTSUserToolUndoManager::CanRedo()
{
    return !mRedoStack.empty();
}

// 0x7747c3
void cTSUserToolUndoManager::PostUndoMessage(uint32_t eventKind, uint32_t actionType, uint32_t subType)
{
    auto *const server = As<cIGZMessageServer2>(GetCachedMessageServer());
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (auto *const raw = new cRZMessage2Standard()) {
        msg.Assign(As<cIGZMessage2Standard>(raw));
    }
    msg->SetType(kMsgUndoEvent);
    msg->SetData1(eventKind);
    msg->SetData2(actionType);
    msg->SetData3(subType);
    server->MessageSend(msg.Get());
}

// 0x774914
void cTSUserToolUndoManager::ClearRedoStack()
{
    ClearStack(mRedoStack);
}

// 0x774954
void cTSUserToolUndoManager::ClearUndoStack()
{
    ClearStack(mUndoStack);
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

cTSUserToolUndoManager *__fastcall cTSUserToolUndoManagerAdapters::Construct(cTSUserToolUndoManager *self, void *)
{
    return new (self) cTSUserToolUndoManager();
}

void __fastcall cTSUserToolUndoManagerAdapters::Destruct(cTSUserToolUndoManager *self, void *)
{
    self->cTSUserToolUndoManager::~cTSUserToolUndoManager();
}

cTSUserToolUndoManager *__fastcall cTSUserToolUndoManagerAdapters::DeletingDestructor(cTSUserToolUndoManager *self,
                                                                                        void *, uint32_t flags)
{
    self->cTSUserToolUndoManager::~cTSUserToolUndoManager();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolUndoManager));
    return self;
}

bool __fastcall cTSUserToolUndoManagerAdapters::QueryInterface(cTSUserToolUndoManager *self, void *, uint32_t iid,
                                                               void **out)
{
    return self->cTSUserToolUndoManager::QueryInterface(iid, out);
}

void __fastcall cTSUserToolUndoManagerAdapters::CreateUndoable(cTSUserToolUndoManager *self, void *, uint32_t clsid,
                                                               cITSUserToolUndoable **out)
{
    self->cTSUserToolUndoManager::CreateUndoable(clsid, out);
}

void __fastcall cTSUserToolUndoManagerAdapters::PushAndDo(cTSUserToolUndoManager *self, void *,
                                                          cITSUserToolUndoable *undoable)
{
    self->cTSUserToolUndoManager::PushAndDo(undoable);
}

void __fastcall cTSUserToolUndoManagerAdapters::Undo(cTSUserToolUndoManager *self, void *)
{
    self->cTSUserToolUndoManager::Undo();
}

void __fastcall cTSUserToolUndoManagerAdapters::Redo(cTSUserToolUndoManager *self, void *)
{
    self->cTSUserToolUndoManager::Redo();
}

void __fastcall cTSUserToolUndoManagerAdapters::ClearAll(cTSUserToolUndoManager *self, void *)
{
    self->cTSUserToolUndoManager::ClearAll();
}

bool __fastcall cTSUserToolUndoManagerAdapters::CanUndo(cTSUserToolUndoManager *self, void *)
{
    return self->cTSUserToolUndoManager::CanUndo();
}

bool __fastcall cTSUserToolUndoManagerAdapters::CanRedo(cTSUserToolUndoManager *self, void *)
{
    return self->cTSUserToolUndoManager::CanRedo();
}
