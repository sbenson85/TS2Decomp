// The object tool's record of modular stairs (src/ts/cTSUserToolUndoableModularStairs.h). Built for size, as the original
// is.
#include "ts/cTSUserToolUndoableModularStairs.h"

#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSObjectGroup.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/ObjectParts.h"
#include "ts/ObjectPlacementPermissions.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProduct.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/cTSMainToolbar.h"

#include <new>

using Object = ifaces::cTSObject;
using ObjectRef = cRZAutoRefCount<Object>;
using RecordRef = cRZAutoRefCount<cTSUserToolUndoableObject>;
using objectparts::PartRef;

namespace {

// Attributes of an object.
constexpr uint32_t kWallPlacementFlagsAttribute = 0xd; // 0x6bd51d's callers know the value
constexpr uint32_t kCostAttribute = 0x29;

constexpr int32_t kNoNeighbour = -1;

constexpr uint32_t kRailingsEvent = 0x30;
constexpr uint32_t kRailingProduct = 0x2c7bf690; // the catalogue's build tool whose price one railing costs
constexpr int16_t kNoRailings = 1;               // RailingsOf's answers
constexpr int16_t kTwoRailings = 4;

cITSUserToolUndoManager *UndoManager()
{
    return static_cast<cITSMainToolbar *>(GetCachedSingletonB())->GetUndoManager();
}

int32_t RailingPrice()
{
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    auto *const product = catalog ? static_cast<cITSProduct32BitGUID *>(catalog->FindUserTool(kRailingProduct)) : nullptr;
    return product ? static_cast<int32_t>(product->GetPrice()) : 0;
}

int32_t IdOf(const RecordRef &record) { return record->mObject->GetObjectId(); }

} // namespace

// 0x6bd4a0
cTSUserToolUndoableModularStairs::cTSUserToolUndoableModularStairs() : mMode(kModeNone) {}

// 0x6bd4d6
cTSUserToolUndoableModularStairs::~cTSUserToolUndoableModularStairs() noexcept {}

// 0x6bd7b4
cTSUserToolUndoableModularStairs *__cdecl cTSUserToolUndoableModularStairs::Create()
{
    return new cTSUserToolUndoableModularStairs;
}

// 0x6bd7e6
uint32_t __cdecl cTSUserToolUndoableModularStairs::ClassId() { return kClassId; }

// ---- the steps of Do, Undo and Redo ----

// 0x6bd6a4
uint32_t cTSUserToolUndoableModularStairs::DoSelf()
{
    if (mMode == kModeStanding) {
        LinkNeighbours();
        GroupObjects();
        UpdateRoutingObstacles();
    }
    return 0;
}

// 0x6bd9da
uint32_t cTSUserToolUndoableModularStairs::UndoSelf()
{
    Reverse();
    return 0;
}

uint32_t cTSUserToolUndoableModularStairs::RedoSelf()
{
    Reverse();
    return 0;
}

// 0x6bdbb4
uint32_t cTSUserToolUndoableModularStairs::CommitSelf()
{
    mStepRecords.clear();
    mOtherRecords.clear();
    mMode = kModeNone;
    return 0;
}

// 0x6bdbcf
void cTSUserToolUndoableModularStairs::Reverse()
{
    if (mMode == kModeStanding) {
        mMode = kModeTaken;
    } else if (mMode == kModeTaken) {
        mMode = kModeStanding;
        UpdateRoutingObstacles();
    }
}

// 0x6bd7ec
void cTSUserToolUndoableModularStairs::LinkNeighbours()
{
    const size_t count = mStepRecords.size();
    for (size_t index = 0; index < count; ++index) {
        const ObjectRef step = mStepRecords[index]->mObject;
        const int32_t before = index > 0 ? IdOf(mStepRecords[index - 1]) : kNoNeighbour;
        const int32_t after = index + 1 < count ? IdOf(mStepRecords[index + 1]) : kNoNeighbour;

        PartRef tracker;
        if (!step->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) {
            objectundo::SetElevatorLinks(step.Get(), before, after);
            continue;
        }
        for (PartRef part(tracker->GetLeadHost()); part; part = part->GetNextHost()) {
            objectundo::SetElevatorLinks(part->GetMainObject(), before, after);
        }
    }
}

// 0x6bd6c4
void cTSUserToolUndoableModularStairs::GroupObjects()
{
    // The globals hand the object module out as its generated interface, which has no name for slot 84 yet.
    auto *const objects = reinterpret_cast<cIEdithObjectModule *>(TSGlobals()->GetObjectTable());
    const int32_t index = objects->CreateObjectGroup();
    ifaces::cITSObjectGroup *const group = objects->FindObjectGroupById(index);
    for (const ObjectRecords *records : {&mStepRecords, &mOtherRecords}) {
        for (const RecordRef &record : *records) {
            Object *const object = record->mObject.Get();
            if (!object) continue;
            object->SetUnidentified284(index); // its group's index: GetGroupIndex reads it
            group->AddMember(object->GetObjectId());
        }
    }
}

// 0x6bdbf8
void cTSUserToolUndoableModularStairs::UpdateRoutingObstacles()
{
    for (const RecordRef &record : mStepRecords) {
        const ObjectRef step = record->mObject;
        step->UpdateRoutingObstacles();
    }
}

// ---- for the tools ----

// 0x6bd51d
bool cTSUserToolUndoableModularStairs::AddObject(uint32_t guid, const GroundCursorPos *position, int32_t *facing,
                                                 float height, int32_t cost, bool isStep, bool hasAttributeD,
                                                 uint32_t attributeD)
{
    RecordRef record;
    undorecords::Renew(record, UndoManager());
    record->CreateObject(guid);
    const ObjectRef object = record->mObject;
    if (object) {
        if (hasAttributeD) object->SetAttribute(kWallPlacementFlagsAttribute, attributeD);
        object->SetAttribute(kCostAttribute, cost);
        if (placementrules::CanPlaceObject(object.Get(), &position->x, facing, height, nullptr)) {
            record->SetCost(cost);
            record->TurnObject(facing);
            record->PlaceAt(position, height);
            (isStep ? mStepRecords : mOtherRecords).push_back(record);
            UserToolBuyBuildHelpers::AddPreChild(this, record.Get());
            mMode = kModeStanding;
            return true;
        }
    }
    record->Commit();
    record->Shutdown();
    return false;
}

// 0x6bd9e2
void cTSUserToolUndoableModularStairs::TakeGroup(uint32_t groupIndex)
{
    if (groupIndex == kNoGroup) return;
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    const int32_t railingPrice = RailingPrice();
    ifaces::cITSObjectGroup *const group = objects->GetObjectGroup(groupIndex);
    if (!group) return;

    ClearChildren();
    mStepRecords.clear();
    mOtherRecords.clear();
    const int32_t count = group->GetMemberCount();
    for (int32_t index = 0; index < count; ++index) {
        auto *const object = static_cast<Object *>(objects->FindObject(static_cast<int16_t>(group->GetMemberId(index))));
        if (!object) continue;
        RecordRef record;
        undorecords::Renew(record, UndoManager());
        const int16_t railings = stairsundo::RailingsOf(object);
        record->PickUpObject(object);
        record->DeleteObject();
        if (railings > kNoRailings) {
            // The railings were bought with the stairs, and are paid back with them.
            const int32_t paid = railings == kTwoRailings ? 2 * railingPrice : railingPrice;
            record->SetCost(record->UnidentifiedFlooredValue() - paid);
        }
        mStepRecords.push_back(record);
        UserToolBuyBuildHelpers::AddPreChild(this, record.Get());
    }
    mMode = kModeTaken;
}

// 0x6bd971
Object *cTSUserToolUndoableModularStairs::GetObjectAt(uint32_t index)
{
    return index < mStepRecords.size() ? mStepRecords[index]->mObject.Get() : nullptr;
}

namespace stairsundo {

// 0x6bd99d
int16_t __cdecl RailingsOf(Object *piece)
{
    if (!piece || !piece->NotifyObjectEvent(kRailingsEvent, piece->GetObjectId(), nullptr, 0, 0)) return kNoRailings;
    return piece->GetArgument(0);
}

} // namespace stairsundo

// ---- hook entry points ----

using Adapters = cTSUserToolUndoableModularStairsAdapters;

Adapters::Self *__fastcall Adapters::Construct(Self *self, void *) { return new (self) Self; }

void __fastcall Adapters::Destruct(Self *self, void *) { self->Self::~Self(); }

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

uint32_t __fastcall Adapters::DoSelf(Self *self, void *) { return self->Self::DoSelf(); }

uint32_t __fastcall Adapters::UndoSelf(Self *self, void *) { return self->Self::UndoSelf(); }

uint32_t __fastcall Adapters::CommitSelf(Self *self, void *) { return self->Self::CommitSelf(); }

bool __fastcall Adapters::AddObject(Self *self, void *, uint32_t guid, const GroundCursorPos *position, int32_t *facing,
                                    float height, int32_t cost, bool isStep, bool hasAttributeD, uint32_t attributeD)
{
    return self->Self::AddObject(guid, position, facing, height, cost, isStep, hasAttributeD, attributeD);
}

void __fastcall Adapters::TakeGroup(Self *self, void *, uint32_t groupIndex) { self->Self::TakeGroup(groupIndex); }

Object *__fastcall Adapters::GetObjectAt(Self *self, void *, uint32_t index) { return self->Self::GetObjectAt(index); }
