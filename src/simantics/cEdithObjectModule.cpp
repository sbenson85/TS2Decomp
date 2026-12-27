#include "simantics/cEdithObjectModule.h"

#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"

void *cEdithObjectModule::Find(int32_t number) const
{
    if (number <= 0) return nullptr;
    const auto count = static_cast<uint32_t>(mObjectsEnd - mObjectsBegin);
    if (static_cast<uint32_t>(number) > count) return nullptr;
    return mObjectsBegin[number - 1];
}

ifaces::cTSObject *cEdithObjectModule::FindObject(int32_t number) { return static_cast<ifaces::cTSObject *>(Find(number)); }

static_assert(sizeof(cEdithObjectModule::ObjectGroup) == 0x20, "ObjectGroup layout");

cEdithObjectModule::ObjectGroup *cEdithObjectModule::GetObjectGroup(uint32_t group) { return &mObjectGroupsBegin[group]; }

ifaces::cTSObject *cEdithObjectModule::FindObjectWithGuid(uint32_t guid)
{
    auto *const def = static_cast<ifaces::NbrPersonData *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
    if (!def) return nullptr;
    const auto *const range =
        reinterpret_cast<const ObjectPtrRange *>(GetObjectsOfDefinition(As<ifaces::cITSObjectSelector>(def)));
    if (range->mBegin == range->mEnd) return nullptr;
    return *range->mBegin;
}

cEdithObjectModule::PersonFaceList *cEdithObjectModule::GetPersons() { return &mPersons; }

void cEdithObjectModule::TryQueuedActionsWith(ifaces::cTSObject *object)
{
    ifaces::cITSPerson **const end = mPersons.mEnd;
    for (ifaces::cITSPerson **person = mPersons.mBegin; person != end; ++person) {
        if ((*person)->GetSimObject() != object) (*person)->GetSimObject()->TryStartQueuedAction(object, 0);
    }
}

cEdithObjectRoomConnectivityGraph *cEdithObjectModule::GetRoomConnectivityGraph() { return mRoomConnectivityGraph; }
