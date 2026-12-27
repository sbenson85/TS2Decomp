#include "ts/cTSLearnedBehavior.h"

#include "game/vtable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/NbrKindInfo.h"
#include "ifaces/TokenObjectInfo.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/DataTableValue.h"
#include "ts/NeighborQueries.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ts/cTSString.h"

#include <map>
#include <new>

// The command objects' GUIDs by command number, filled on first use (built empty by XC entry 0x13c4b0, src/app/
// StaticInitContainers.cpp).
using CommandGuids = std::map<int32_t, uint32_t>;
static_assert(sizeof(CommandGuids) == 8, "CommandGuids layout");
TS2_OWNED_STATIC(CommandGuids, 10db07c);

namespace {
constexpr uint32_t kPersonInterface = 0x5a69d3d5;   // cITSPerson
constexpr uint32_t kNeighborInterface = 0x3b43bf8a; // cITSNeighbor

constexpr int32_t kBehaviorScoreTable = 3; // which of a neighbour's data tables holds its learned-behaviour scores

constexpr uint32_t kFunctionNumber = 0x4b; // the definition field that tells the behaviours apart
constexpr uint32_t kCommandNumber = 0x4c;  // the definition field that numbers the commands
constexpr uint32_t kCommandFunction = 0x95; // the function number of a command (kind 1)
constexpr uint32_t kCommandKinds = 1u << 1; // that kind as Collect's mask
constexpr int32_t kAnyScore = -1000;        // the lowest score there is

// The linked object's commands: pairs of a command number and the level that needs it.
constexpr uint32_t kRequiredCommands = 0x1004;

// TickTargetCooldown's table and its keys (cTSPersonSlice6.cpp).
constexpr int32_t kCooldownTable = 7;
constexpr int32_t kCooldownEnabledKey = 1;
constexpr int32_t kCooldownCounterKey = 2;

CommandGuids &FilledCommandGuids()
{
    CommandGuids &guids = ts2_rva_10db07c;
    if (!guids.empty()) return guids;
    ifaces::GscObjectDefTable *const objects = TSGlobals()->GetObjectDefTable();
    const uint32_t count = objects->GetSelectorCount();
    for (uint32_t i = 0; i < count; ++i) {
        ifaces::cITSObjectSelector *const object = objects->GetSelectorAt(i);
        if (!object) continue;
        auto *const definition = As<ifaces::NbrKindInfo>(object->GetDefinition());
        if (!definition || definition->GetKind(kFunctionNumber) != kCommandFunction) continue;
        const auto number = static_cast<int32_t>(definition->GetKind(kCommandNumber));
        guids[number] = object->GetGUID();
    }
    return guids;
}

// Whether `known` holds the behaviour `guid`, learned to the full (its first entry decides).
bool IsLearnedCommand(const ServiceRefVector &known, uint32_t guid)
{
    for (void **at = known.mFirst; at != known.mLast; ++at) {
        auto *const behavior = static_cast<cITSLearnedBehavior *>(*at);
        if (behavior && behavior->GetBehaviorId() == guid) return behavior->GetScore() >= cTSLearnedBehavior::kLearnedScore;
    }
    return false;
}

// The behaviour's string table (in the object's private group) and the entries of its texts.
constexpr uint16_t kTextTable = 0x12d;
constexpr uint16_t kNameEntry = 1;
constexpr uint16_t kDescriptionEntry = 2;

void CopyTableText(cIGZString *out, ifaces::cITSObjectSelector *object, uint16_t entry)
{
    const uint32_t group = As<ifaces::cTSBehavior>(object->GetBehavior())->GetPrivateGroup();
    // cTSString is filled in by Construct and leaves freeing the text to its owner.
    struct TableText : cTSString {
        ~TableText() { Destruct(); }
    } text;
    text.Construct(kTextTable, entry, group, cTSString::kStringTableType);
    *out = *text.AsInterface();
}
} // namespace

// ---- cTSLearnedBehavior ----

bool cTSLearnedBehavior::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != cITSLearnedBehavior::kIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSLearnedBehavior *>(this);
    AddRef();
    return true;
}

uint32_t cTSLearnedBehavior::GetKind()
{
    ifaces::cITSObjectSelector *object = GetObjectData();
    if (!object) return 0;
    auto *definition = As<ifaces::NbrKindInfo>(object->GetDefinition());
    if (!definition) return 0;
    switch (definition->GetKind(kFunctionNumber)) {
    case 0x95: return 1;
    case 0x96: return 2;
    case 0x97: return 3;
    case 0x98: return 4;
    case 0x9a: return 5;
    default: return 0; // 0x99, and every other number
    }
}

bool cTSLearnedBehavior::GetName(cIGZString *out, bool fromTable)
{
    ifaces::cITSObjectSelector *object = GetObjectData();
    if (!fromTable) return object->CopyCatalogName(out);
    CopyTableText(out, object, kNameEntry);
    return true;
}

bool cTSLearnedBehavior::GetDescription(cIGZString *out, bool fromTable)
{
    ifaces::cITSObjectSelector *object = GetObjectData();
    if (!fromTable) return object->CopyCatalogText(out);
    CopyTableText(out, object, kDescriptionEntry);
    return true;
}

ifaces::cITSObjectSelector *cTSLearnedBehavior::GetObjectData() { return PersonDataOf(mBehavior); }

// ---- cTSLearnedBehaviors ----

cTSLearnedBehaviors::cTSLearnedBehaviors() = default;
cTSLearnedBehaviors::~cTSLearnedBehaviors() = default;

bool cTSLearnedBehaviors::QueryInterface(uint32_t riid, void **out)
{
    return out && cRZUnknown::QueryInterface(riid, out);
}

void cTSLearnedBehaviors::Collect(ServiceRefVector *out, uint32_t kinds, int32_t minimumScore)
{
    out->Clear();
    if (!mTarget.Get()) return;

    fx::CountedRef<ifaces::cITSPerson> person;
    fx::CountedRef<cITSNeighbor> neighbor;
    void *found = nullptr;
    cITSDataTables *tables = nullptr;
    if (mTarget->QueryInterface(kPersonInterface, &found)) {
        person.Adopt(static_cast<ifaces::cITSPerson *>(found));
        neighbor.Assign(NeighborOfPerson(person.Get()));
        // ORIGINAL-BUG (0x55cce0): a person without a neighbour is not checked for; a null call.
        tables = neighbor->GetRecord(1);
    } else if (mTarget->QueryInterface(kNeighborInterface, &found)) {
        neighbor.Adopt(static_cast<cITSNeighbor *>(found));
        tables = neighbor->GetRecord(1);
    }

    // ORIGINAL-BUG (0x55cce0): a target that is neither a person nor a neighbour, or has no data tables, is a null call.
    const cITSDataTables::Entries *scores = tables->GetEntries(kBehaviorScoreTable);
    if (!scores) return;
    for (const cITSDataTables::EntryNode *node = scores->mHead->mNext; node != scores->mHead; node = node->mNext) {
        if (node->mScore < minimumScore) continue;
        const fx::CountedRef<cITSLearnedBehavior> behavior(new cTSLearnedBehavior(node->mBehavior, node->mScore));
        if (kinds & (1u << behavior->GetKind())) out->PushBack(behavior.Get());
    }
}

bool cTSLearnedBehaviors::HasKind(uint32_t kinds)
{
    if (!mTarget.Get()) return false;

    fx::CountedRef<ifaces::cITSPerson> person;
    fx::CountedRef<cITSNeighbor> neighbor;
    void *found = nullptr;
    cITSDataTables *tables = nullptr;
    if (mTarget->QueryInterface(kPersonInterface, &found)) {
        person.Adopt(static_cast<ifaces::cITSPerson *>(found));
        // ORIGINAL-BUG (0x55cfe0): as in Collect, a person without a neighbour is not checked for; a null call.
        tables = NeighborOfPerson(person.Get())->GetRecord(1);
    } else if (mTarget->QueryInterface(kNeighborInterface, &found)) {
        neighbor.Adopt(static_cast<cITSNeighbor *>(found));
        tables = neighbor->GetRecord(1);
    }

    // ORIGINAL-BUG (0x55cfe0): as in Collect, a target that is neither, or has no data tables, is a null call.
    if (!tables->HasTable(kBehaviorScoreTable)) return false;
    const cITSDataTables::Entries *scores = tables->GetEntries(kBehaviorScoreTable);
    if (!scores) return false;
    for (const cITSDataTables::EntryNode *node = scores->mHead->mNext; node != scores->mHead; node = node->mNext) {
        cTSLearnedBehavior behavior(node->mBehavior, node->mScore);
        if (kinds & (1u << behavior.GetKind())) return true;
    }
    return false;
}

void cTSLearnedBehaviors::CollectRequiredCommands(ServiceRefVector *out)
{
    out->Clear();
    if (!mTarget.Get()) return;

    fx::CountedRef<ifaces::cITSPerson> person;
    void *found = nullptr;
    if (!mTarget->QueryInterface(kPersonInterface, &found)) return;
    person.Adopt(static_cast<ifaces::cITSPerson *>(found));

    ifaces::TokenObjectInfo *const linked = person->GetLinkedObjectInfo();
    if (!linked) return;
    auto *const behavior = As<ifaces::cTSBehavior>(As<ifaces::cITSObjectSelector>(linked)->GetBehavior());
    cRZAutoRefCount<cITSBehaviorConstants> required;
    if (!static_cast<uint8_t>(behavior->GetConstants(kRequiredCommands, cITSBehaviorConstants::kIid, required.AsPPVoid())))
        return;

    CommandGuids &guids = FilledCommandGuids();

    struct KnownCommands : ServiceRefVector {
        KnownCommands() : ServiceRefVector{} {}
        ~KnownCommands() { ReleaseAndFree(); }
    } known;
    Collect(&known, kCommandKinds, kAnyScore);

    const int32_t count = static_cast<int32_t>(required->GetCount());
    const int32_t nextLevel = static_cast<int16_t>(person->GetPersonLinkFlag()) + 1;
    for (int32_t i = 0; i < count; i += 2) {
        if (required->GetConstant(i + 1) > nextLevel) continue;
        // A number no object has gets GUID 0, and keeps it.
        const uint32_t guid = guids[required->GetConstant(i)];
        if (IsLearnedCommand(known, guid)) continue;
        const fx::CountedRef<cITSLearnedBehavior> command(new cTSLearnedBehavior(guid, cTSLearnedBehavior::kLearnedScore));
        out->PushBack(command.Get());
    }
}

bool cTSLearnedBehaviors::IsTargetCoolingDown()
{
    if (!mTarget.Get()) return false;

    void *found = nullptr;
    if (!mTarget->QueryInterface(cTSObject::kIidITSObject, &found)) return false;
    fx::CountedRef<ifaces::cTSObject> object;
    object.Adopt(static_cast<ifaces::cTSObject *>(found));

    auto *const tables = static_cast<cITSDataTables *>(object->GetDataTables());
    // ORIGINAL-BUG (0x55d1d0): as in Collect and HasKind, a null GetDataTables() pointer is not checked for; a null call.
    if (!tables->HasTable(kCooldownTable)) return false;

    DataTableValue key(kCooldownEnabledKey);
    DataTableValue value;
    if (!tables->GetValue(kCooldownTable, key, &value) || value.AsInt() == 0) return false;
    key.SetInt(kCooldownCounterKey);
    return tables->GetValue(kCooldownTable, key, &value) && value.AsInt() > 0;
}

// ---- adapters (the RVA hooks) ----

cTSLearnedBehavior *__fastcall cTSLearnedBehaviorAdapters::DeletingDestructor(cTSLearnedBehavior *self, void *, uint32_t flags)
{
    self->cTSLearnedBehavior::~cTSLearnedBehavior();
    if (flags & 1) ::operator delete(self, sizeof(cTSLearnedBehavior));
    return self;
}
bool __fastcall cTSLearnedBehaviorAdapters::QueryInterface(cTSLearnedBehavior *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSLearnedBehavior::QueryInterface(riid, out);
}
uint32_t __fastcall cTSLearnedBehaviorAdapters::GetKind(cITSLearnedBehavior *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSLearnedBehavior *>(face)->cTSLearnedBehavior::GetKind();
}
bool __fastcall cTSLearnedBehaviorAdapters::IsLearned(cITSLearnedBehavior *face, void *)
{
    return static_cast<cTSLearnedBehavior *>(face)->cTSLearnedBehavior::IsLearned();
}
bool __fastcall cTSLearnedBehaviorAdapters::GetName(cITSLearnedBehavior *face, void *, cIGZString *out, bool fromTable)
{
    [[msvc::forceinline_calls]] return static_cast<cTSLearnedBehavior *>(face)->cTSLearnedBehavior::GetName(out, fromTable);
}
bool __fastcall cTSLearnedBehaviorAdapters::GetDescription(cITSLearnedBehavior *face, void *, cIGZString *out, bool fromTable)
{
    [[msvc::forceinline_calls]] return static_cast<cTSLearnedBehavior *>(face)->cTSLearnedBehavior::GetDescription(out, fromTable);
}
ifaces::cITSObjectSelector *__fastcall cTSLearnedBehaviorAdapters::GetObjectData(cITSLearnedBehavior *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSLearnedBehavior *>(face)->cTSLearnedBehavior::GetObjectData();
}

cTSLearnedBehaviors *__fastcall cTSLearnedBehaviorsAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSLearnedBehaviors;
}
void __fastcall cTSLearnedBehaviorsAdapters::Destruct(cTSLearnedBehaviors *self, void *)
{
    self->cTSLearnedBehaviors::~cTSLearnedBehaviors();
}
bool __fastcall cTSLearnedBehaviorsAdapters::QueryInterface(cTSLearnedBehaviors *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSLearnedBehaviors::QueryInterface(riid, out);
}
void __fastcall cTSLearnedBehaviorsAdapters::Collect(cTSLearnedBehaviors *self, void *, ServiceRefVector *out, uint32_t kinds,
                                                     int32_t minimumScore)
{
    [[msvc::forceinline_calls]] return self->cTSLearnedBehaviors::Collect(out, kinds, minimumScore);
}
bool __fastcall cTSLearnedBehaviorsAdapters::HasKind(cTSLearnedBehaviors *self, void *, uint32_t kinds)
{
    return self->HasKind(kinds);
}
void __fastcall cTSLearnedBehaviorsAdapters::CollectRequiredCommands(cTSLearnedBehaviors *self, void *, ServiceRefVector *out)
{
    self->CollectRequiredCommands(out);
}
bool __fastcall cTSLearnedBehaviorsAdapters::IsTargetCoolingDown(cTSLearnedBehaviors *self, void *)
{
    return self->IsTargetCoolingDown();
}
