// The inventory's object tool (src/ts/cTSUserToolInventoryObject.h). Built for size, as the original is.
#include "ts/cTSUserToolInventoryObject.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/DesignMode.h"

using Object = ifaces::cTSObject;

namespace {

constexpr uint32_t kPutAwayCommand = 0x918c559d;
constexpr uint32_t kPutAwayMessage = 0xb18c57ae; // the rewards panel hears it; data 1: the object's id
constexpr uint32_t kMoved = 1;                   // the record's action type

} // namespace

// 0x67b938
cIGZUnknown *__cdecl cTSUserToolInventoryObject::Create() { return new cTSUserToolInventoryObject; }

// 0x67beaf
bool cTSUserToolInventoryObject::Init(uint32_t object)
{
    if (!cTSUserToolObject::Init(0)) return false;
    auto *const id = reinterpret_cast<ifaces::cIGZVariant *>(object);
    if (!id) return true;
    auto *const item = static_cast<Object *>(DesignMode::ObjectById(static_cast<int16_t>(*id->AsUint32Ref())));
    if (!item) return true;

    if (item->IsAvailable()) mLeftInPlace = true;
    ActiveUndoable()->PickUpObject(item);
    OnObjectCreated(ActiveUndoable());
    return true;
}

// 0x67c261
uint32_t cTSUserToolInventoryObject::UnidentifiedSlot10(uint32_t message, uint32_t handled)
{
    if (static_cast<uint8_t>(handled)) return 1;
    auto *const command = reinterpret_cast<cIGZMessage2Standard *>(message);
    if (!command) return 0;

    if (command->GetType() == kPutAwayCommand && ActiveObject()) {
        const cRZAutoRefCount<cRZMessage2Standard> putAway(new cRZMessage2Standard);
        putAway->SetType(kPutAwayMessage);
        putAway->SetData1(static_cast<int16_t>(ActiveObject()->GetObjectId()));
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(putAway.Get(), false);
    }
    return cTSUserToolObject::UnidentifiedSlot10(message, 0);
}

// 0x67b9b1
uint32_t cTSUserToolInventoryObject::UnidentifiedSlot15() { return kClassId; }

// 0x67ef36
void cTSUserToolInventoryObject::OnObjectCreated(cTSUserToolUndoableObject *undoable)
{
    if (!undoable || !undoable->mObject) return;
    undoable->SetActionType(kMoved);
    undoable->SetSubType(static_cast<int16_t>(undoable->mObject->GetObjectId()));
}
