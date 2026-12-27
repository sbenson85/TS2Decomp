// Giving an object another model with undo (src/ts/cTSUserToolUndoableObjectModelSwap.h). Built for size, as the original
// is.
#include "ts/cTSUserToolUndoableObjectModelSwap.h"

#include "game/vtable.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cTSObject.h"

#include <algorithm>

using ifaces::cTSObject;

namespace {

constexpr uint32_t kObjectDeletedMessage = 0x82; // data 1: the object's id

// Events an object's own trees handle: the model is the event's first argument, or the first argument afterwards.
constexpr uint32_t kSetModelEvent = 0x2f;
constexpr uint32_t kGetModelEvent = 0x30;

} // namespace

// 0x6bf9df
cTSUserToolUndoableObjectModelSwap::cTSUserToolUndoableObjectModelSwap() { ListenFor(kObjectDeletedMessage); }

// 0x6bfa7d
cTSUserToolUndoableObjectModelSwap::~cTSUserToolUndoableObjectModelSwap() = default;

// 0x6bfbd6
cIGZUnknown *__cdecl cTSUserToolUndoableObjectModelSwap::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableObjectModelSwap);
}

// 0x6bfc4a
uint32_t cTSUserToolUndoableObjectModelSwap::UndoSelf()
{
    ReverseAll();
    return 0;
}

uint32_t cTSUserToolUndoableObjectModelSwap::RedoSelf()
{
    ReverseAll();
    return 0;
}

// 0x6bfc52
uint32_t cTSUserToolUndoableObjectModelSwap::CommitSelf()
{
    ReverseAll();
    mSwaps.clear();
    return 0;
}

// 0x6bfb2c
bool cTSUserToolUndoableObjectModelSwap::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!As<cIGZUnknown>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    if (standard->GetType() != kObjectDeletedMessage) return true;

    const auto deletedId = static_cast<int32_t>(standard->GetData1());
    // Only the first of the object's swaps is forgotten.
    const auto swap = std::find_if(mSwaps.begin(), mSwaps.end(), [deletedId](const Swap &entry) {
        return static_cast<int16_t>(entry.mObject->GetObjectId()) == deletedId;
    });
    if (swap != mSwaps.end()) mSwaps.erase(swap);
    return true;
}

// 0x6bfcf1
bool cTSUserToolUndoableObjectModelSwap::SwapModel(cTSObject *object, int16_t oldModel, int16_t newModel, int32_t cost)
{
    if (!object || oldModel < 0 || newModel < 0) return false;
    SetModel(object, newModel);
    mSwaps.push_back({cRZAutoRefCount<cTSObject>(object), oldModel});
    SetCost(UnidentifiedFlooredValue() + cost);
    return true;
}

// 0x6bfcaa
void cTSUserToolUndoableObjectModelSwap::ReverseAll()
{
    for (Swap &swap : mSwaps) {
        const int16_t shown = GetModel(swap.mObject.Get());
        SetModel(swap.mObject.Get(), static_cast<int16_t>(swap.mModel));
        swap.mModel = shown;
    }
}

// 0x6bfc18
int16_t __stdcall cTSUserToolUndoableObjectModelSwap::GetModel(cTSObject *object)
{
    object->NotifyObjectEvent(kGetModelEvent, object->GetObjectId(), nullptr, 0, 0);
    return object->GetArgument(0);
}

// 0x6bfc66
void __stdcall cTSUserToolUndoableObjectModelSwap::SetModel(cTSObject *object, int16_t model)
{
    int16_t arguments[4] = {model, 0, 0, 0};
    object->NotifyObjectEvent(kSetModelEvent, object->GetObjectId(), arguments, 0, 0);
}
