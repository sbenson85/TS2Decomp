// cTSObject's small accessors and QueryInterface. Field map in src/ts/cTSObject.h.
#include "ts/cTSObject.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSlot.h"
#include "ifaces/cTSObject.h"
#include "simantics/SimGeometry.h"
#include "ts/cTSObjectSelector.h"

#include <iterator>

namespace {

constexpr uint32_t kDefinitionObjectType = 9;

} // namespace

bool cTSObject::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kIidTSObject && iid != kIidITSObject && iid != kIidSerializable) {
        return cEdithObject::QueryInterface(iid, out);
    }
    *out = this;
    As<cIGZUnknown>(this)->AddRef();
    return true;
}

uint16_t cTSObject::GetAttribute(uint32_t index)
{
    if (static_cast<uint16_t>(index) >= std::size(mData)) return 0;
    return mData[static_cast<uint16_t>(index)];
}

int32_t *cTSObject::GetFixedPosition()
{
    return mPosition;
}

int16_t cTSObject::GetCategory()
{
    return static_cast<int16_t>(mLevel);
}

float *cTSObject::GetDefinitionKey(float *out)
{
    // Dispatch slots 33 (GetFixedPosition) and 36 (GetCategory / level) virtually so derived overrides are honoured.
    auto *const self = As<ifaces::cTSObject>(this);
    const int32_t *const position = static_cast<const int32_t *>(self->GetFixedPosition());
    const int32_t copy[2] = {position[0], position[1]};
    return simgeom::PositionToFloats(out, copy, self->GetCategory());
}

uint16_t cTSObject::GetObjectId()
{
    return mObjectId;
}

cITSObjectSelector *cTSObject::GetObjectInfo()
{
    return mSelector;
}

uint32_t cTSObject::GetSlotCount()
{
    return mSlots.Size();
}

ifaces::cTSObject *cTSObject::GetSlotObject(int32_t index)
{
    auto *const slot = static_cast<ifaces::cITSObjectSlot *>(As<ifaces::cTSObject>(this)->GetSlot(index));
    if (!slot) return nullptr;
    const int32_t id = slot->GetOccupantId();
    if (void *const entry = mObjectRegistry->Find(id)) return As<ifaces::cTSObject>(entry)->GetResolvedObject();
    return nullptr;
}

ifaces::cTSObject *cTSObject::GetLinkedObject()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (!self->HasLinkedObject()) return nullptr;
    const int32_t id = self->GetContainerId();
    if (void *const entry = mObjectRegistry->Find(id)) return As<ifaces::cTSObject>(entry)->GetResolvedObject();
    return nullptr;
}

const char *cTSObject::GetName()
{
    return mSelector->GetNameText();
}

int32_t cTSObject::ObjectKind()
{
    if (!mDefinition) return 0;
    return static_cast<int16_t>(mDefinition->GetWordField(kDefinitionObjectType));
}
