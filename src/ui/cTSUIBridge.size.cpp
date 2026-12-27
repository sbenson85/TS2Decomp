// cTSUIBridge (src/ui/cTSUIBridge.h).
#include "ui/cTSUIBridge.h"

#include "app/AppServices2.h"
#include "audio/cTSAudioSoundInstanceServices.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/PadSlots.h"
#include "gz/cGZAny.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZString.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZUnknownList.h"
#include "simantics/EdithObjectTestSim.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cTSInteraction.h"
#include "ts/ZodiacNames.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSWeatherInfo.h"
#include "ui/cTSUIBridgeRelationshipInfo.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include <initializer_list>
#include <iterator>

#pragma comment(linker, "/alternatename:_cTSUIBridge_Constructor=??0cTSUIBridge@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIBridge_Destructor=??1cTSUIBridge@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUIBridge_vftable=??_7cTSUIBridge@@6BcITSUIBridge@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIBridge_target_vftable=??_7cTSUIBridge@@6BcIGZMessageTarget2@@@")

namespace {

// The game's messages the bridge is told of.
enum GameMessage : uint32_t {
    kMsgSelectedPersonThumbnail = 0x97,     // data 1: a Sim's person data
    kMsgGameSpeed = 0x86,
    kMsgPersonSelected = 0x88,
    // cEdithObjectModule::SetSelectedPerson; data 2: whether it changed, data 3: the neighbour id
    kMsgSelectedPerson = 0x93,
    kMsgSelectablePersons = 0x95,           // cEdithObjectModule::UpdateSelectablePersons (0x42cf90)
    kMsgSelectedPersonRefresh = 0xe2,
    kMsgPersonThumbnail = 0xe4,             // data 1: a Sim's person data
    kMsgWantSlotCount = 0x0ea990bf,         // about a person (the message's object), as the wants' other messages
    kMsgValue48 = 0x0ea990d1,
    kMsgMood = 0x0ea990d2,                  // data 1: the Sim's person data
    kMsgWants = 0x2d2fa4e6,                 // data 1: the want's slot, or data 2: the fear's, or neither
    kMsgAspirationScore = 0x2d2fa4e7,
    kMsgInfluence = 0x2d2fa4e8,
    kMsgRewardPoints = 0x2d2fa4e9,
    kMsgCareerRewards = 0x2d2fa4ea,         // a career reward's token moved (0x7782e6)
    kMsgInventoryLayout = 0x2d2fa4eb,       // no sender in the image or the game's packages
    kMsgAge = 0x726ef7d5,                   // no sender in the image or the game's packages
    kMsgLifetimeScore = 0x9415ffb1,         // no sender in the image or the game's packages
    kMsgDisplayModeProperty = 0x8dab58fd,   // the property manager's, for kDisplayModeProperty
};
constexpr GameMessage kGameMessages[] = {
    kMsgPersonSelected, kMsgGameSpeed, kMsgSelectablePersons, kMsgSelectedPerson, kMsgSelectedPersonThumbnail,
    kMsgWants,          kMsgWantSlotCount, kMsgValue48,    kMsgAspirationScore, kMsgInfluence,
    kMsgRewardPoints,   kMsgCareerRewards,    kMsgInventoryLayout,     kMsgMood,         kMsgAge,
    kMsgLifetimeScore,       kMsgSelectedPersonRefresh, kMsgPersonThumbnail,
};

constexpr char kDisplayModeProperty[] = "activeDeviceDisplayMode";
constexpr uint32_t kMsgDisplayModeChanged = 0x0dab45a0; // sent on when kDisplayModeProperty changes

// The message each command goes out as.
struct CommandMessage {
    uint32_t mCommand, mMessage;
};
constexpr CommandMessage kCommandMessages[] = {
    {cITSUIBridge::kRefreshMood, 0x7ab56431},
    {cITSUIBridge::kRefreshSkills, 0x3abd2aba},
    {cITSUIBridge::kGameSpeedChanged, 0x7ab7ea7c},
    {cITSUIBridge::kWantChanged, 0x8fce6d68},
    {cITSUIBridge::kFearChanged, 0x8fce6d6e},
    {cITSUIBridge::kCareerRewardsChanged, 0xcdb87338},
    {cITSUIBridge::kMoodChanged, 0xeddeaf8d},
    {cITSUIBridge::kLifetimeScoreChanged, 0xd41607e6},
    {cITSUIBridge::kRefreshReputation, 0xd566030a},
    {cITSUIBridge::kRefreshInterests, 0xec448991},
    {cITSUIBridge::kWantsAndFearsChanged, 0x8fce6d62},
    {cITSUIBridge::kInventoryLayoutChanged, 0x2f5d1d55},
    {cITSUIBridge::kAgeChanged, 0x326eea86},
    {cITSUIBridge::kPersonSelected, 0x2d1bd953},
    {cITSUIBridge::kRefreshCareer, 0x3abe58e6},
    {cITSUIBridge::kPersonInfoChanged, 0x4c4f2887},
    {cITSUIBridge::kRefreshBodyShape, 0x4e1797d2},
    {cITSUIBridge::kRefreshSatisfaction, 0xf533fdd3},
    {cITSUIBridge::kRewardPointsChanged, 0x8dac8cfc},
    {cITSUIBridge::kRefreshTraits, 0xbabfaa73},
    {cITSUIBridge::kRefreshRelationships, 0x3abe8f7f},
    {cITSUIBridge::kInfluenceChanged, 0x0e938f4a},
    {cITSUIBridge::kWantSlotCountChanged, 0x8fce6d74},
    {cITSUIBridge::kValue48Changed, 0x8fce6d7b},
    {cITSUIBridge::kRefreshEnthusiasm, 0x33de9a8d},
    {cITSUIBridge::kSelectedPersonChanged, 0xfabce39a},
    {cITSUIBridge::kSelectableSimsChanged, 0xed7f9ece},
    {cITSUIBridge::kAspirationScoreChanged, 0xcda61347},
};

// What goes out about a Sim just selected, and for kMsgSelectedPersonRefresh.
constexpr cITSUIBridge::Command kSelectionCommands[] = {
    cITSUIBridge::kRefreshMood,  cITSUIBridge::kRefreshSkills,  cITSUIBridge::kRefreshCareer,
    cITSUIBridge::kRefreshTraits, cITSUIBridge::kRefreshReputation, cITSUIBridge::kRefreshRelationships,
    cITSUIBridge::kRefreshInterests, cITSUIBridge::kRefreshEnthusiasm, cITSUIBridge::kRefreshBodyShape,
    cITSUIBridge::kRefreshSatisfaction,
};
constexpr cITSUIBridge::Command kRefreshCommands[] = {
    cITSUIBridge::kRefreshMood,  cITSUIBridge::kRefreshSkills,  cITSUIBridge::kRefreshCareer,
    cITSUIBridge::kRefreshTraits, cITSUIBridge::kRefreshRelationships, cITSUIBridge::kRefreshReputation,
    cITSUIBridge::kRefreshInterests, cITSUIBridge::kRefreshEnthusiasm, cITSUIBridge::kRefreshBodyShape,
    cITSUIBridge::kRefreshSatisfaction,
};

// Neighbour attributes.
constexpr int32_t kFamilyAttribute = 0x3d;           // a neighbour without a family knows nobody (0x618329)
constexpr int32_t kZodiacSignAttribute = 0x46;

constexpr float kAcquaintedRatio = 0.001f; // of GetValueRatioB: less is a Sim never talked to

constexpr uint32_t kLivingMembers = 3; // for cITSFamily::CountMembers

// A field of an object's definition, with the bit that keeps the object unused in deep snow.
constexpr uint32_t kUseConditionsField = 0x5b;
constexpr uint32_t kNotInDeepSnow = 4;
constexpr uint32_t kSnow = 1;      // of cITSWeatherInfo::GetAccumulationType
constexpr uint32_t kDeepLevel = 2; // of GetAccumulationLevel

// The cheats that add interactions (cIEdithObjectTestSim::AppendDebugInteractions).
constexpr struct {
    const char *mProperty;
    uint32_t mInteractions;
} kInteractionCheats[] = {{"bAgeSimsCheat", 0x1}, {"bAddNeighborToFamilyCheat", 0x10}};

// The queue of the Sim's interactions on the screen (the UI service manager's service 9, cTSUIActionQueue).
class cITSUIActionQueue : public cIGZUnknown {
public:
    virtual void Add(cITSInteraction *interaction) = 0; // slot 3
};

// The Esper statistics as the bridge tells it of interactions; no class in the image answers it.
class cIEsperInteractionStatistics : public padslots::PadAfter<cIGZUnknown, 21> {
public:
    virtual void InteractionStarted(cITSInteraction *interaction) = 0; // slot 24
};

ifaces::GscObjectTable *ObjectTable() { return TSGlobals()->GetObjectTable(); }

// The Sim's person data; null for a Sim without one.
cITSObjectSelector *PersonInfo(cITSPerson *person) { return person->GetSimObject()->GetObjectInfo(); }

int32_t NeighborIdOf(cITSPerson *person) { return static_cast<int16_t>(person->GetSimRow()); }

// The Sim a message is about; empty for a message without one.
cRZAutoRefCount<cITSPerson> PersonOf(cIGZMessage2Standard &message)
{
    cRZAutoRefCount<cITSPerson> person;
    if (message.HasIGZUnknown()) message.GetIGZUnknown()->QueryInterface(cITSPerson::kIid, person.AsPPVoid());
    return person;
}

void ForgetPersonThumbnail(uint32_t personDataId)
{
    auto *const thumbnails = static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3());
    if (thumbnails) thumbnails->RemoveSimThumbnail(personDataId);
}

// What a Sim can do with an object.
class InteractionGather {
public:
    InteractionGather(cITSSimSystem *simSystem, cITSPerson *person, cITSObject *stackObject)
    {
        GZCOM()->GetClassObject(cEdithObjectTestSim::kClassId, cIEdithObjectTestSim::kIid, mTestSim.AsPPVoid());
        mTestSim->Begin(person, stackObject, 0, simSystem->GetFlag45());
    }
    ~InteractionGather() { mInteractions.ReleaseAndFree(); }
    InteractionGather(const InteractionGather &) = delete;
    InteractionGather &operator=(const InteractionGather &) = delete;

    void AppendAll() { mTestSim->AppendInteractions(&mInteractions, 0, 0); }
    void AppendFirst() { mTestSim->AppendInteractions(&mInteractions, 0, 1); }
    // The interactions of the cheats that are on.
    void AppendCheats()
    {
        ScopedRef settings;
        AcquireSettingsService(&settings);
        auto *const properties = static_cast<cIGZPropertySetString *>(settings.mObject);
        for (const auto &cheat : kInteractionCheats) {
            gz::AnyBoolean isOn(false);
            const GZServiceString key(cheat.mProperty);
            if (properties->GetPropertyValue(&key, &isOn) && isOn.mValue)
                mTestSim->AppendDebugInteractions(cheat.mInteractions, &mInteractions);
        }
        settings.ReleaseObject();
    }

    bool IsEmpty() const { return mInteractions.Size() == 0; }
    void CopyTo(cITSInteractionContainer *container) const
    {
        for (void **item = mInteractions.mFirst; item != mInteractions.mLast; ++item) {
            auto *const interaction = static_cast<cITSInteraction *>(*item);
            if (interaction && interaction->GetStackObject()) container->Add(interaction);
        }
    }

private:
    cRZAutoRefCount<cIEdithObjectTestSim> mTestSim;
    ServiceRefVector mInteractions{};
};

cITSSimSystem *SimSystem() { return static_cast<cITSSimSystem *>(GetCachedSingletonC()); }

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSUIBridge::cTSUIBridge() { mMessageIds.insert(std::begin(kGameMessages), std::end(kGameMessages)); }

cTSUIBridge::~cTSUIBridge() noexcept {}

cITSUIBridge *__cdecl cTSUIBridge::Create() { return new cTSUIBridge; }

bool cTSUIBridge::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSUIBridge::kIid) *ppv = static_cast<cITSUIBridge *>(this);
    else if (riid == 1 || riid == kMessageTargetIid) *ppv = static_cast<cIGZMessageTarget2 *>(this);
    else return false;
    AddRef();
    return true;
}

uint32_t cTSUIBridge::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

bool cTSUIBridge::Init()
{
    mMessageIds.AddNotifications(this, nullptr);
    mWindows = GetMessageServer();
    ScopedRef properties;
    as2::AcquireTestingService(properties);
    if (properties.mObject) {
        const GZServiceString key(kDisplayModeProperty);
        static_cast<cIGZPropertyManagerString *>(properties.mObject)
            ->AddNotification(this, kMsgDisplayModeProperty, &key, nullptr);
    }
    properties.ReleaseObject();
    return true;
}

void cTSUIBridge::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    mWindows = nullptr;
    ScopedRef properties;
    as2::AcquireTestingService(properties);
    if (properties.mObject) static_cast<cIGZPropertyManagerString *>(properties.mObject)->RemoveAllNotifications(this);
    properties.ReleaseObject();
}

// ---- the windows -----------------------------------------------------------------------------------------------------

void cTSUIBridge::SendCommand(uint32_t command, uint32_t argument1, uint32_t argument2, bool post)
{
    if (!mWindows) return;
    for (const CommandMessage &entry : kCommandMessages) {
        if (entry.mCommand != command) continue;
        cGZMessage message{};
        message.mId = entry.mMessage;
        message.mData1 = argument1;
        message.mNumber = argument2;
        if (post) mWindows->MessagePost(&message, false);
        else mWindows->MessageSend(&message);
        return;
    }
}

void cTSUIBridge::DoInteraction(cITSInteraction *interaction)
{
    if (!interaction) return;
    const cRZAutoRefCount<cITSPerson> person(interaction->GetSourceKind() == 1
                                                 ? static_cast<cITSPerson *>(interaction->GetActor())
                                                 : GetSelectedPerson());
    if (!person || !person->PushInteraction(interaction)) return;

    ScopedRef statistics;
    AcquireEsperStatistics(&statistics);
    if (statistics.mObject) static_cast<cIEsperInteractionStatistics *>(statistics.mObject)->InteractionStarted(interaction);
    statistics.ReleaseObject();

    cITSUIServiceManager *const services = GetUIServiceManager();
    if (services && services->GetService9())
        static_cast<cITSUIActionQueue *>(services->GetService9())->Add(interaction);
}

// ---- the lot ---------------------------------------------------------------------------------------------------------

int32_t cTSUIBridge::GetSimSpeed()
{
    auto *const simulator = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator());
    if (!simulator || simulator->IsPaused()) return kPaused;
    const int32_t speed = simulator->GetGameSpeed();
    if (speed <= 2) return kNormalSpeed;
    if (speed == 3) return kFastSpeed;
    return speed == 4 ? kFastestSpeed : kPaused;
}

bool cTSUIBridge::SelectPerson(uint32_t objectId)
{
    ifaces::GscObjectTable *const objects = ObjectTable();
    if (!objects) return false;
    auto *const person = static_cast<cITSPerson *>(objects->FindObjectByHandle(objectId));
    if (!person || !person->IsAutonomyEnabled()) return false;
    objects->SetSelectedPerson(person);
    return true;
}

cITSPerson *cTSUIBridge::GetSelectedPerson()
{
    ifaces::GscObjectTable *const objects = ObjectTable();
    return objects ? As<cITSPerson>(objects->GetSelectedPerson()) : nullptr;
}

bool cTSUIBridge::ListPersonsOnLot(cIGZUnknownList *out)
{
    if (!out) return false;
    out->Clear();
    if (ifaces::GscObjectTable *const objects = ObjectTable()) {
        for (cITSPerson *const person : *static_cast<std::vector<cITSPerson *> *>(objects->GetPersonVector())) {
            if (person) out->PushBack(person);
        }
    }
    return out->Size() != 0;
}

cITSPerson *cTSUIBridge::FindPerson(uint32_t objectId)
{
    ifaces::GscObjectTable *const objects = ObjectTable();
    return objects ? static_cast<cITSPerson *>(objects->FindObjectByHandle(objectId)) : nullptr;
}

int32_t cTSUIBridge::ListFamilyOnLot(cIGZUnknownList *out)
{
    if (!out || !TSGlobals()->GetLot()) return 0;
    ifaces::GscObjectTable *const objects = ObjectTable();
    if (!objects) return 0;
    ifaces::cITSFamily *const family = TSGlobals()->GetGameStateController()->GetActiveFamily();
    if (!family) return 0;

    int32_t added = 0;
    const uint32_t count = family->CountMembers(kLivingMembers);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t *const id = family->GetMemberIdSlot(i);
        if (!id) continue;
        auto *const person = static_cast<cITSPerson *>(objects->FindObjectByHandle(*id));
        if (person && PersonInfo(person) && out->PushBack(person)) ++added;
    }
    return added;
}

bool cTSUIBridge::IsSelectedPerson(cITSPerson *person)
{
    cITSPerson *const selected = GetSelectedPerson();
    if (!selected || !PersonInfo(selected) || !person || !PersonInfo(person)) return false;
    return PersonInfo(selected)->GetGUID() == PersonInfo(person)->GetGUID();
}

// ---- relationships ---------------------------------------------------------------------------------------------------

bool cTSUIBridge::FindKnownNeighbors(cITSNeighbor *neighbor, std::vector<cITSNeighbor *> *out)
{
    if (!neighbor) return false;
    ifaces::cITSNeighborManager *const neighbors = TSGlobals()->GetNeighborManager();
    out->clear();
    for (int16_t id = neighbors->NextNeighborId(0, 1); id != 0; id = neighbors->NextNeighborId(id, 1)) {
        auto *const other = As<cITSNeighbor>(neighbors->GetNeighbor(id, 1));
        if (!other || other == neighbor || !other->IsPersonDataFlagged()) continue;
        if (neighbor->GetAttribute(kFamilyAttribute) == 0) continue;
        auto *const table = static_cast<cITSRelationshipTable *>(neighbor->GetRelationshipTable());
        if (table && table->GetValueCount(static_cast<int16_t>(other->GetId())) != 0) out->push_back(other);
    }
    return true;
}

bool cTSUIBridge::ListRelationships(cITSPerson *person, cIGZUnknownList *out)
{
    if (!out) return false;
    auto *const neighbor = As<cITSNeighbor>(TSGlobals()->GetNeighborManager()->GetNeighbor(NeighborIdOf(person), 1));
    if (!neighbor) return false;
    std::vector<cITSNeighbor *> known;
    FindKnownNeighbors(neighbor, &known);
    for (cITSNeighbor *const other : known) {
        cRZAutoRefCount<cITSUIBridgeRelationshipInfo> info;
        GetRelationshipInfo(neighbor, other, cITSUIBridgeRelationshipInfo::kIid, info.AsPPVoid());
        if (info) out->PushBack(info.Get());
    }
    return true;
}

bool cTSUIBridge::GetRelationshipInfo(cITSNeighbor *neighbor, cITSNeighbor *other, uint32_t iid, void **out)
{
    const cRZAutoRefCount<cTSUIBridgeRelationshipInfo> info(new cTSUIBridgeRelationshipInfo);
    info->Load(neighbor, other);
    return info->QueryInterface(iid, out);
}

int32_t cTSUIBridge::CountAcquaintances(cITSPerson *person)
{
    if (!person) return 0;
    const cRZAutoRefCount<cIGZUnknownList> relationships(new cRZUnknownList);
    if (!ListRelationships(person, relationships.Get())) return 0;
    int32_t count = 0;
    for (uint32_t i = 0; i < relationships->Size(); ++i) {
        cRZAutoRefCount<cITSUIBridgeRelationshipInfo> info;
        if (relationships->GetItem(i, cITSUIBridgeRelationshipInfo::kIid, info.AsPPVoid()) && !info->IsFriend() &&
            !info->IsBestFriend() && info->GetValueRatioB() > kAcquaintedRatio)
            ++count;
    }
    return count;
}

bool cTSUIBridge::GetZodiacSignName(cITSNeighbor *neighbor, cIGZString *out)
{
    const char *const name = ::GetZodiacSignName(static_cast<int16_t>(neighbor->GetAttribute(kZodiacSignAttribute)));
    if (!name) return false;
    out->FromChar(name);
    return true;
}

// ---- interactions ----------------------------------------------------------------------------------------------------

bool cTSUIBridge::CreateInteractions(cITSPerson *person, cITSObject *stackObject, uint32_t iid, void **out)
{
    if (!person || !SimSystem()) return false;
    InteractionGather gather(SimSystem(), person, stackObject);
    gather.AppendAll();
    gather.AppendCheats();
    cRZAutoRefCount<cITSInteractionContainer> container;
    GZCOM()->GetClassObject(cITSInteractionContainer::kClassId, cITSInteractionContainer::kIid, container.AsPPVoid());
    gather.CopyTo(container.Get());
    return container->QueryInterface(iid, out);
}

bool cTSUIBridge::ListInteractions(cITSPerson *person, cITSObject *stackObject, cITSInteractionContainer *out)
{
    if (!person || !out || !SimSystem()) return false;
    InteractionGather gather(SimSystem(), person, stackObject);
    gather.AppendAll();
    gather.CopyTo(out);
    return true;
}

bool cTSUIBridge::HasInteractions(cITSPerson *person, cITSObject *stackObject)
{
    if (!person || !SimSystem()) return false;
    ifaces::cITSObjectDefinition *const definition = stackObject->GetAttributeTable();
    if (definition && (definition->GetField(kUseConditionsField) & kNotInDeepSnow) != 0) {
        auto *const weather = static_cast<cITSWeatherInfo *>(TSGlobals()->GetWeatherInfo());
        if (weather && weather->GetAccumulationType() == kSnow && weather->GetAccumulationLevel() == kDeepLevel)
            return false;
    }
    InteractionGather gather(SimSystem(), person, stackObject);
    gather.AppendFirst();
    if (gather.IsEmpty()) gather.AppendCheats();
    return !gather.IsEmpty();
}

// ---- the game's messages ---------------------------------------------------------------------------------------------

bool cTSUIBridge::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    return HandleMessage(*standard.Get());
}

bool cTSUIBridge::HandleMessage(cIGZMessage2Standard &message)
{
    const auto send = [this](Command command, uint32_t argument = 0) { SendCommand(command, argument, 0, false); };
    // For a message about the selected Sim only.
    const auto sendIfSelected = [&](std::initializer_list<Command> commands) {
        const cRZAutoRefCount<cITSPerson> person = PersonOf(message);
        if (!person || !IsSelectedPerson(person.Get())) return;
        for (const Command command : commands) send(command);
    };
    const auto hasSelection = [this] {
        cITSPerson *const selected = GetSelectedPerson();
        return selected && PersonInfo(selected);
    };

    switch (message.GetType()) {
    case kMsgGameSpeed: SendCommand(kGameSpeedChanged, 0, 0, true); return true;
    case kMsgPersonSelected:
        send(kPersonSelected);
        if (hasSelection()) {
            for (const Command command : kSelectionCommands) send(command);
        }
        return true;
    case kMsgSelectedPersonRefresh:
        if (hasSelection()) {
            for (const Command command : kRefreshCommands) send(command);
        }
        return true;
    case kMsgSelectedPerson:
        if (message.GetData2() != 0) send(kSelectedPersonChanged, message.GetData3());
        return true;
    case kMsgSelectablePersons: send(kSelectableSimsChanged); return true;
    case kMsgPersonThumbnail: ForgetPersonThumbnail(message.GetData1()); return false;
    case kMsgSelectedPersonThumbnail: {
        ForgetPersonThumbnail(message.GetData1());
        // The game asks the object table itself here, not GetSelectedPerson.
        ifaces::GscObjectTable *const objects = ObjectTable();
        auto *const selected = objects ? As<cITSPerson>(objects->GetSelectedPerson()) : nullptr;
        if (!selected || !PersonInfo(selected)) return false;
        if (PersonInfo(selected)->GetGUID() != static_cast<int32_t>(message.GetData1())) return false;
        send(kPersonInfoChanged);
        return true;
    }
    case kMsgMood: {
        cITSPerson *const selected = GetSelectedPerson();
        if (selected && PersonInfo(selected) &&
            PersonInfo(selected)->GetGUID() == static_cast<int32_t>(message.GetData1()))
            send(kMoodChanged);
        return true;
    }
    case kMsgWantSlotCount:
        if (const auto person = PersonOf(message)) send(kWantSlotCountChanged, NeighborIdOf(person.Get()));
        return true;
    case kMsgValue48:
        if (const auto person = PersonOf(message)) send(kValue48Changed, NeighborIdOf(person.Get()));
        return true;
    case kMsgWants: SendWantsCommand(message); return true;
    case kMsgAspirationScore:
        sendIfSelected({kAspirationScoreChanged, kRewardPointsChanged, kInfluenceChanged});
        return true;
    case kMsgInfluence: sendIfSelected({kInfluenceChanged}); return true;
    case kMsgRewardPoints: sendIfSelected({kRewardPointsChanged}); return true;
    case kMsgCareerRewards: sendIfSelected({kCareerRewardsChanged}); return true;
    case kMsgInventoryLayout: sendIfSelected({kInventoryLayoutChanged}); return true;
    case kMsgAge: send(kAgeChanged); return false;
    case kMsgLifetimeScore: send(kLifetimeScoreChanged); return false;
    case kMsgDisplayModeProperty: {
        const cRZAutoRefCount<cRZMessage2Standard> changed(new cRZMessage2Standard);
        changed->SetType(kMsgDisplayModeChanged);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(changed.Get(), false);
        UpdateScriptScreenSize();
        return true;
    }
    default: return false;
    }
}

void cTSUIBridge::SendWantsCommand(cIGZMessage2Standard &message)
{
    const cRZAutoRefCount<cITSPerson> person = PersonOf(message);
    if (!person) return;
    if (message.HasData1()) SendCommand(kWantChanged, NeighborIdOf(person.Get()), message.GetData1(), false);
    else if (message.HasData2()) SendCommand(kFearChanged, NeighborIdOf(person.Get()), message.GetData2(), false);
    else SendCommand(kWantsAndFearsChanged, NeighborIdOf(person.Get()), 0, false);
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSUIBridgeAdapters;
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
uint32_t __fastcall Adapters::Release(Self *self) { return self->Self::Release(); }
cTSUIBridge *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSUIBridge::~cTSUIBridge();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::Init(Self *self) { return self->Self::Init(); }
void __fastcall Adapters::Shutdown(Self *self) { self->Self::Shutdown(); }
void __fastcall Adapters::SendCommand(Self *self, void *, uint32_t command, uint32_t argument1, uint32_t argument2,
                                      bool post)
{
    self->Self::SendCommand(command, argument1, argument2, post);
}
void __fastcall Adapters::DoInteraction(Self *self, void *, cITSInteraction *interaction)
{
    self->Self::DoInteraction(interaction);
}
int32_t __fastcall Adapters::GetSimSpeed(Self *self) { return self->Self::GetSimSpeed(); }
bool __fastcall Adapters::SelectPerson(Self *self, void *, uint32_t objectId)
{
    return self->Self::SelectPerson(objectId);
}
cITSPerson *__fastcall Adapters::GetSelectedPerson(Self *self) { return self->Self::GetSelectedPerson(); }
bool __fastcall Adapters::ListPersonsOnLot(Self *self, void *, cIGZUnknownList *out)
{
    return self->Self::ListPersonsOnLot(out);
}
cITSPerson *__fastcall Adapters::FindPerson(Self *self, void *, uint32_t objectId)
{
    return self->Self::FindPerson(objectId);
}
bool __fastcall Adapters::ListRelationships(Self *self, void *, cITSPerson *person, cIGZUnknownList *out)
{
    return self->Self::ListRelationships(person, out);
}
bool __fastcall Adapters::GetRelationshipInfo(Self *self, void *, cITSNeighbor *neighbor, cITSNeighbor *other,
                                              uint32_t iid, void **out)
{
    return self->Self::GetRelationshipInfo(neighbor, other, iid, out);
}
int32_t __fastcall Adapters::CountAcquaintances(Self *self, void *, cITSPerson *person)
{
    return self->Self::CountAcquaintances(person);
}
int32_t __fastcall Adapters::ListFamilyOnLot(Self *self, void *, cIGZUnknownList *out)
{
    return self->Self::ListFamilyOnLot(out);
}
bool __fastcall Adapters::CreateInteractions(Self *self, void *, cITSPerson *person, cITSObject *stackObject,
                                             uint32_t iid, void **out)
{
    return self->Self::CreateInteractions(person, stackObject, iid, out);
}
bool __fastcall Adapters::ListInteractions(Self *self, void *, cITSPerson *person, cITSObject *stackObject,
                                           cITSInteractionContainer *out)
{
    return self->Self::ListInteractions(person, stackObject, out);
}
bool __fastcall Adapters::HasInteractions(Self *self, void *, cITSPerson *person, cITSObject *stackObject)
{
    return self->Self::HasInteractions(person, stackObject);
}
bool __fastcall Adapters::GetZodiacSignName(Self *self, void *, cITSNeighbor *neighbor, cIGZString *out)
{
    return self->Self::GetZodiacSignName(neighbor, out);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
