// cEdithObjectModule's leaf slots: identity, per-tick loops over persons and objects, selection, object references in
// streams, and the calls passed on to the attached scene modules.
#include "simantics/cEdithObjectModule.h"

#include "game/vtable.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "sg/cObjectModule.h"

namespace {

// cITSPerson slot 32 (0x51c160): person data 0x9e bit 1. A view, so the generated slot keeps its name.
class PersonFlags9eView : public padslots::PadAfter<cIGZUnknown, 29> {
public:
    virtual uint8_t IsData9eBit1Set() = 0;
};

// A tree owner's slot 31, taking the event name as the string it is.
class EventTreeView : public padslots::PadAfter<cIGZUnknown, 28> {
public:
    virtual uint32_t GetEventTreeId(const cIGZString *eventName, uint32_t unused1, uint32_t unused2) = 0;
};
// cTSObject slot 259 (0x52ec10, cTSPerson 0x513170): one need-decay step.
class ObjectDecayView : public padslots::PadAfter<cIGZUnknown, 256> {
public:
    virtual void DecayNeedStep() = 0;
};

} // namespace

bool cEdithObjectModule::QueryInterface(uint32_t iid, void **out)
{
    if (iid == kUnknownIid || iid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else if (iid == kIid) {
        *out = static_cast<cIEdithObjectModule *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cEdithObjectModule::AddRef() { return ++mRefCount; }

bool cEdithObjectModule::LoadObjects(cITSObjectFileRef *fileRef)
{
    uint8_t done = 0;
    bool ok = true;
    while (ok && !done) ok = StepLoadObjects(fileRef, &done);
    return ok;
}

bool cEdithObjectModule::Reset()
{
    RemoveAllObjects();
    ReloadRoutingSlots();
    return true;
}

void cEdithObjectModule::NewMinute()
{
    ifaces::cITSPerson **const end = mPersons.mEnd;
    for (ifaces::cITSPerson **person = mPersons.mBegin; person != end; ++person) (*person)->DecrementCooldownCounter();
}

void cEdithObjectModule::NewHour()
{
    ifaces::cITSPerson **const end = mSelectablePersons.mEnd;
    for (ifaces::cITSPerson **person = mSelectablePersons.mBegin; person != end; ++person) (*person)->DecayPersonDataAC();
}

void cEdithObjectModule::NewDay()
{
    for (ifaces::cTSObject *object : mObjectList) As<ObjectDecayView>(object)->DecayNeedStep();
}

ifaces::cTSObject *cEdithObjectModule::FindUsableObject(int32_t number)
{
    auto *const found = static_cast<ifaces::cTSObject *>(Find(number));
    const cRZAutoRefCount<ifaces::cTSObject> object(found);
    if (!found || found->TestFlags(0x10000) || found->TestFlags(0x20000)) return nullptr;
    return found;
}

cEdithObjectModule::ObjectList *cEdithObjectModule::GetObjectList() { return &mObjectList; }

void *cEdithObjectModule::GetAllObjectsVector() { return &mObjectsBegin; }

bool cEdithObjectModule::AnyoneAwake()
{
    ifaces::cITSPerson **const end = mPersons.mEnd;
    for (ifaces::cITSPerson **entry = mPersons.mBegin; entry != end; ++entry) {
        ifaces::cITSPerson *const person = *entry;
        if (!person->IsAutonomyEnabled()) continue;
        if (As<PersonFlags9eView>(person)->IsData9eBit1Set()) continue;
        if (person->IsMotive11Negative()) continue;
        if (person->GetSimObject()->IsAvailable()) return true;
    }
    return false;
}

bool cEdithObjectModule::UnidentifiedSlot37()
{
    ifaces::cITSPerson **const end = mPersons.mEnd;
    for (ifaces::cITSPerson **entry = mPersons.mBegin; entry != end; ++entry) {
        ifaces::cITSPerson *const person = *entry;
        if (person->IsAutonomyEnabled()) return false;
        if (person->GetSimObject()->GetAttribute(0x22) != 0) continue;
        if (person->GetSimObject()->IsAvailable() && (person->GetPersonData(0x9f, 1) & 1)) return false;
    }
    return true;
}

ifaces::cITSPerson *cEdithObjectModule::GetSelectedPerson()
{
    ifaces::cITSPerson **const end = mPersons.mEnd;
    for (ifaces::cITSPerson **entry = mPersons.mBegin; entry != end; ++entry) {
        ifaces::cITSPerson *const person = *entry;
        if (person && person->GetSimObject()->GetObjectInfo() && (person->GetSimObject()->GetLowStateFlags() & 2))
            return person;
    }
    return nullptr;
}

ifaces::cITSPerson *cEdithObjectModule::SelectNextPerson()
{
    const PersonFaceList &persons = mSelectablePersons;
    if (persons.mBegin == persons.mEnd) return nullptr;

    ifaces::cITSPerson **entry = persons.mBegin;
    while (entry != persons.mEnd) {
        if ((*entry++)->IsSimObjectFlag2Set()) break;
    }
    if (entry == persons.mEnd) entry = persons.mBegin;

    ifaces::cITSPerson *choice = nullptr;
    ifaces::cITSPerson **const first = entry;
    do {
        if (!As<PersonFlags9eView>(*entry)->IsData9eBit1Set()) {
            choice = *entry;
            break;
        }
        if (++entry == persons.mEnd) entry = persons.mBegin;
    } while (entry != first);
    SetSelectedPerson(choice);
    return choice;
}

ifaces::cITSPerson *cEdithObjectModule::FindPersonByGuid(uint32_t guid)
{
    ifaces::cITSPerson **const end = mPersons.mEnd;
    for (ifaces::cITSPerson **person = mPersons.mBegin; person != end; ++person) {
        auto *const info = As<ifaces::cITSObjectSelector>((*person)->GetSimObject()->GetObjectInfo());
        if (info->GetGUID() == guid) return *person;
    }
    return nullptr;
}

int32_t cEdithObjectModule::GetObjectCount() const { return static_cast<int32_t>(mObjectsEnd - mObjectsBegin); }

cEdithObjectModule::PersonFaceList *cEdithObjectModule::GetSelectablePersons() { return &mSelectablePersons; }

cEdithObjectModule::PointerVector<void *> *cEdithObjectModule::GetUnidentified1A88() { return &mObjectsOfKinds0d12; }

void cEdithObjectModule::GetInteractionGroupCounts(uint32_t *outCounts, uint32_t lifeStage) const
{
    for (uint32_t function = 0; function < kObjectFunctionCount; ++function)
        outCounts[function] = mInteractionGroups[lifeStage][function].mGroupCount;
}

void cEdithObjectModule::NotifyObjectsOfEvent13()
{
    for (ifaces::cTSObject *object : mObjectList) object->NotifyObjectEvent(0xd, 0, nullptr, 0, 0);
}

cEdithObjectModule::PointerVector<void *> *cEdithObjectModule::GetRoutingSlots() { return &mRoutingSlots; }

uint8_t cEdithObjectModule::RunObjectEventTree(ifaces::cTSObject *object, const cIGZString *eventName, int16_t arg0,
                                               int16_t arg1, int16_t arg2, int16_t arg3)
{
    uint16_t args[4] = {static_cast<uint16_t>(arg0), static_cast<uint16_t>(arg1), static_cast<uint16_t>(arg2),
                        static_cast<uint16_t>(arg3)};
    ifaces::TreeOwner *const owner = object->GetTreeOwner();
    const auto treeId = static_cast<uint16_t>(As<EventTreeView>(owner)->GetEventTreeId(eventName, 0, 0));
    if (treeId == 0) return 0;
    ifaces::cTSTreeSim *const treeSim = object->GetTreeSim();
    const uint16_t objectId = object->GetObjectId();
    return treeSim->CallTree(owner, 0, treeId, objectId, 4, args, 0, 0);
}

void cEdithObjectModule::ReadObjectRef(ifaces::cIGZIStream *stream, ifaces::cTSObject **outObject)
{
    int16_t number = 0; // DEVIATION(init): 0x42a740 leaves the low word of the stream pointer on a failed read
    stream->GetSint16(&number);
    *outObject = FindObject(number);
}

uint8_t cEdithObjectModule::WriteObjectRef(ifaces::cIGZOStream *stream, ifaces::cTSObject *object)
{
    return stream->SetSint16(object ? static_cast<int16_t>(object->GetObjectId()) : int16_t{0});
}

void cEdithObjectModule::ReadPersonRef(ifaces::cIGZIStream *stream, ifaces::cITSPerson **outPerson)
{
    ifaces::cTSObject *object = nullptr;
    ReadObjectRef(stream, &object);
    if (!object) return;
    void *face = nullptr;
    object->QueryInterface(kPersonIid, &face);
    *outPerson = static_cast<ifaces::cITSPerson *>(face);
    (*outPerson)->Release();
}

uint8_t cEdithObjectModule::WritePersonRef(ifaces::cIGZOStream *stream, ifaces::cITSPerson *person)
{
    return WriteObjectRef(stream, person ? person->GetSimObject() : nullptr);
}

bool cEdithObjectModule::HasUnidentified1A44Entries() const { return mLotChangeBlockers.mBegin != mLotChangeBlockers.mEnd; }

bool cEdithObjectModule::HasPendingUnidentifiedEntry()
{
    if (!mDialogChecksEnabled) return false;
    cIQueuedObjectDialog **const end = mObjectDialogs.mEnd;
    for (cIQueuedObjectDialog **entry = mObjectDialogs.mBegin; entry != end; ++entry) {
        if ((*entry)->GetState() == 0) return true;
    }
    return false;
}

bool cEdithObjectModule::CreateObjectInModules(uint32_t iid, void **out, cITSObjectSelector *selector,
                                               cIGZUnknown *leadPart)
{
    for (const EdithModule &entry : mEdithModules.mEntries) {
        if (entry.mModule->UnidentifiedEdithSlot3(iid, out, selector, leadPart)) return true;
    }
    return false;
}

void cEdithObjectModule::AddTSObjectToModules(void *object)
{
    for (const EdithModule &entry : mEdithModules.mEntries) entry.mModule->AddTSObject(object);
}

void cEdithObjectModule::FlushModules(cITSObject *object)
{
    for (const EdithModule &entry : mEdithModules.mEntries) entry.mModule->FlushPending(object);
}

void cEdithObjectModule::UnidentifiedModuleSlot6(cITSObject *object)
{
    for (const EdithModule &entry : mEdithModules.mEntries) entry.mModule->UnidentifiedEdithSlot6(object);
}

void cEdithObjectModule::RemoveTSObjectFromModules(void *object)
{
    for (const EdithModule &entry : mEdithModules.mEntries) entry.mModule->RemoveTSObject(object);
}

bool cEdithObjectModule::UnidentifiedModuleSlot8()
{
    bool any = false;
    for (const EdithModule &entry : mEdithModules.mEntries) any = entry.mModule->UnidentifiedEdithSlot8() || any;
    return any;
}

bool cEdithObjectModule::UnidentifiedModuleSlot9(cITSObjectFileRef *fileRef)
{
    bool any = false;
    for (const EdithModule &entry : mEdithModules.mEntries) any = entry.mModule->UnidentifiedEdithSlot9(fileRef) || any;
    return any;
}

bool cEdithObjectModule::UnidentifiedModuleSlot10(cITSObjectFileRef *fileRef)
{
    bool any = false;
    for (const EdithModule &entry : mEdithModules.mEntries) any = entry.mModule->UnidentifiedEdithSlot10(fileRef) || any;
    return any;
}

bool cEdithObjectModule::UnidentifiedModuleSlot11(void *segment)
{
    bool any = false;
    for (const EdithModule &entry : mEdithModules.mEntries) any = entry.mModule->UnidentifiedEdithSlot11(segment) || any;
    return any;
}

bool cEdithObjectModule::UnidentifiedModuleSlot12(void *segment)
{
    bool any = false;
    for (const EdithModule &entry : mEdithModules.mEntries) any = entry.mModule->UnidentifiedEdithSlot12(segment) || any;
    return any;
}

uint32_t cEdithObjectModule::GetSaveChunkTag() const { return kSaveChunkTag; }

bool cEdithObjectModule::WriteObjectIndex(ifaces::cIGZOStream *stream)
{
    stream->SetSint32(0);
    stream->SetSint32(kSaveVersion);
    stream->SetSint32(kSaveChunkTag);
    const uint32_t count = mObjectList.mSize;
    stream->SetSint32(static_cast<int32_t>(count));

    uint32_t written = 0;
    for (ifaces::cTSObject *object : mObjectList) {
        if (stream->GetError()) break;
        stream->SetSint32(static_cast<int16_t>(object->GetObjectId()));
        int32_t saveIndex = 0;
        if (auto *const info = object->GetObjectInfo())
            saveIndex = static_cast<int16_t>(As<ifaces::cITSObjectSelector>(info)->GetSaveIndex());
        stream->SetSint32(saveIndex);
        ++written;
    }
    const bool failed = stream->GetError() != 0;
    return written == count && !failed;
}

bool cEdithObjectModule::SaveObjectsToFileRef(void *fileRef)
{
    for (ifaces::cTSObject *object : mObjectList) {
        if (object) object->SaveToFileRef(fileRef);
    }
    return true;
}
