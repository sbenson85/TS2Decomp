#pragma once
// What lot_tick adds to a loaded lot (standalone/lot_world_load.h) so that objects and a sim can live on it: the classes
// the simulation creates by id, the simulation's service, the table of objects, and the parts of the neighbourhood a
// sim asks for.
//
// Real, from the project's own sources: the objects' definitions, trees, constants, interaction tables, function tables
// and slots (cTSObjectFolder reads them from the shipped objects.package), the clock (cTSSimulator), the objects and the
// sim themselves, the sim's neighbour record, inventory and the managers of neighbours, families and family trees.
// Standing in, because the game's own need a running neighbourhood or a scene, or are not reimplemented yet:
//
//  - Simulation        cTSSimSystem without its start-up, which registers cheats and reads the neighbourhood's constants
//  - NoScripts         the script parser of the simulation system: there are no scripts
//  - NoSounds          the audio lookup (class 0x1c03c383): there are no sounds
//  - Language          cEdithLanguage (class 0xdb241995), of which the interpreter asks the two constant decoders
//  - ObjectModule      cEdithObjectModule: the table of objects by number, their groups, the sims and what helps which need
//  - ModelPart         nTSSG::cObject, an object's model: it takes the primitives that only change the picture
//  - SimNeighbourhood  cTSNeighborhood: knows the lot and the sim's inventory
//  - TickGameState     the lot's game state, in a plain neighbourhood where needs decay
//
// Any call one of them has no answer for stops the program and names itself.
#include "bhav_run_env.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/InteractionTable.h"
#include "ifaces/InteractionTableEntry.h"
#include "ifaces/cITSNeighborhoodInfoStub.h"
#include "ifaces/cITSNeighborhoodStub.h"
#include "lot_route_plan.h"
#include "lot_route_summary.h"
#include "lot_world_load.h"
#include "simantics/EdithObjectTestSim.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"
#include "simantics/cTSBehaviorTree.h"
#include "simantics/cTSInteraction.h"
#include "simantics/cTSPersistResourceFactoryTreeTable.h"
#include "simantics/cTSTreeTable.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cEdithObjectFunctionTable.h"
#include "ts/cEdithObjectRoomConnectivityGraph.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "ts/cTSDataTables.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSFamilyRelationshipArray.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSSlot.h"
#include "ts/cTSSlotDescriptor.h"
#include "ts/cTSSlotLoader.h"
#include "world/PersistService.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <list>
#include <map>
#include <new>
#include <utility>
#include <vector>

namespace lottick {

using lotcatalog::Unasked;

// ---- the simulation's classes ----

constexpr uint32_t kDefinitionClass = 0x4f424a44; // 'OBJD'
constexpr uint32_t kLanguageClass = 0xdb241995;
constexpr uint32_t kFamilyManagerClass = 0x2c1e46ae;

// An object's definition record (OBJD). cEdithObjectDefinition holds the fields; its record reader (0x41b790) is not
// reimplemented in src/ yet, so the class made for the type is completed here.
class ShippedDefinition final : public cTSPersistObjectDefinition {
public:
    static void *__cdecl Create() { return static_cast<cITSObjectDefinition *>(new (std::nothrow) ShippedDefinition); }

    ShippedDefinition()
    {
        // The word pairs behind the 32-bit fields 0xc9 to 0xd2.
        static constexpr uint32_t kPairs[kWideFieldCount] = {0, 0xe, 0x46, 0x48, 0x5c, 0x15, 0x17, 0x1d, 0x34, 0x40};
        std::memset(mWordFields, 0, sizeof mWordFields);
        for (uint32_t i = 0; i < kWideFieldCount; ++i)
            mWideFields[i] = reinterpret_cast<int32_t *>(&mWordFields[kPairs[i]]);
        mRefCount = 0;
        std::memset(mPersistFields, 0, sizeof mPersistFields);
    }

    bool QueryInterface(uint32_t iid, void **out) override { return cTSPersistObjectDefinition::QueryInterface(iid, out); }
    uint32_t AddRef() override { return cEdithObjectDefinition::AddRef(); }
    uint32_t Release() override { return cEdithObjectDefinition::Release(); }
    uint32_t GetRefCount() override { return mRefCount; }

    bool Write(ifaces::cIGZOStream *) override { return Unasked("object definition", "Write"); }
    bool Read(ifaces::cIGZIStream *stream) override
    {
        constexpr uint32_t kNameSize = 0x40, kFirstRecordWord = 2;
        char name[kNameSize];
        stream->GetVoid(name, kNameSize);
        name[kNameSize - 1] = '\0';
        mName.FromChar(name);

        int32_t version = 0;
        stream->GetSint32(&version);
        *mWideFields[0] = version;
        constexpr uint32_t kRecordWords = kWordFieldCount - kFirstRecordWord;
        constexpr uint32_t kOldestRecordWords = 0x9c / sizeof(int16_t);
        std::memset(&mWordFields[kFirstRecordWord], 0, kRecordWords * sizeof(int16_t));
        stream->GetVoid(&mWordFields[kFirstRecordWord],
                        (version == 0x88 ? kOldestRecordWords : kRecordWords) * sizeof(int16_t));
        if (version < 0x8c) SetField(0xd2, 1);
        if (version < 0x8d) {
            SetField(0x6a, 0);
            SetField(0x6b, 0);
        }
        return true;
    }
    uint32_t GetGZCLSID() override { return kDefinitionClass; }

    cGZPersistResourceKey GetKey() override { return Key(); }
    bool SetKey(const cGZPersistResourceKey &key) override
    {
        Key() = key;
        return true;
    }
    uint32_t GetType() override { return Key().type; }
    uint32_t GetGroup() override { return Key().group; }
    uint32_t GetInstance() override { return Key().instance; }
    bool SetType(uint32_t type) override
    {
        Key().type = type;
        return true;
    }
    bool SetGroup(uint32_t group) override
    {
        Key().group = group;
        return true;
    }
    bool SetInstance(uint32_t instance) override
    {
        Key().instance = instance;
        return true;
    }

private:
    cGZPersistResourceKey &Key() { return *reinterpret_cast<cGZPersistResourceKey *>(mPersistFields); }
};

// The language of the behaviour trees, as an object's selector and behaviour hold it: one for the whole run.
class Language final : public cIGZUnknown {
public:
    static void *__cdecl Create()
    {
        static Language language;
        return static_cast<cIGZUnknown *>(&language);
    }

    bool QueryInterface(uint32_t, void **out) override
    {
        *out = this;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    // The slots in the class's order (cITSObjectLanguage, cITSBehaviorPrimitives).
    virtual void SetObject(cITSObjectSelector *) {} // slot 3
    virtual void Slot4() { Unasked("language", "slot 4"); }
    virtual void DescribeNode(cIGZUnknown *, uint32_t, cIGZUnknown *, cIGZString *) { Unasked("language", "DescribeNode"); }
    virtual void DescribePrimitive(cIGZUnknown *, uint32_t, uint32_t, cIGZString *)
    {
        Unasked("language", "DescribePrimitive");
    }
    virtual void GetPrimitiveName(uint32_t, cIGZString *) { Unasked("language", "GetPrimitiveName"); }
    virtual uint8_t CheckNode(cITSBehaviorNode *) { return 1; } // slot 8
    virtual void Slot9() { Unasked("language", "slot 9"); }
    virtual void Slot10() { Unasked("language", "slot 10"); }
    virtual uint8_t DecodeBconConst(uint32_t id, uint32_t *tableId, int32_t *index)
    {
        return mDecoder.DecodeBconConst(id, tableId, index);
    }
    virtual void Slot12() { Unasked("language", "slot 12"); }
    virtual uint8_t DecodeBconTemp(uint32_t id, uint32_t *tableId, uint32_t *tempIndex)
    {
        return mDecoder.DecodeBconTemp(id, tableId, tempIndex);
    }

private:
    bhavrun::BhavPrimitives mDecoder;
};

// The sounds an object's trees ask for by number: there are none, so a tree goes on at once.
class NoSounds final : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0x1c03c383;
    static void *__cdecl Create()
    {
        static NoSounds sounds;
        return static_cast<cIGZUnknown *>(&sounds);
    }

    bool QueryInterface(uint32_t, void **out) override
    {
        *out = this;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    virtual bool HasSound(void *, int32_t) { return false; } // slot 3 (ifaces::cTSAudioLookup)
};

// The class 0x1b5a2044 has no factory of its own in src/ yet (0x432880).
inline void *__cdecl NewTreeTableEntry() { return static_cast<cITSTreeTableEntry *>(new (std::nothrow) cTSTreeTableEntry); }

// The classes a lot's objects and sims are made of.
inline const std::vector<lotworld::ClassEntry> &SimulationClasses()
{
    using lotworld::Factory;
    static const std::vector<lotworld::ClassEntry> classes = {
        {kDefinitionClass, &ShippedDefinition::Create},
        {cTSObjectFolder::kClassId, reinterpret_cast<Factory>(&cTSObjectFolder::Create)},
        {cTSObjectSelector::kClassId, reinterpret_cast<Factory>(&cTSObjectSelector::Create)},
        {cTSObjectSelector::kFunctionTableType, reinterpret_cast<Factory>(&cEdithObjectFunctionTable::Create)},
        {lotworld::kObjectRecordFactories[0],
         reinterpret_cast<Factory>(&cTSPersistResourceFactoryTreeTable::Create)},
        {cTSTreeTable::kClassId, reinterpret_cast<Factory>(&cTSTreeTable::Create)},
        {cTSTreeTableEntry::kClassId, &NewTreeTableEntry},
        {cTSBehavior::kClassId, reinterpret_cast<Factory>(&cTSBehavior::Create)},
        {cTSBehaviorTree::kClassId, reinterpret_cast<Factory>(&cTSBehaviorTree::Create)},
        {bhavrun::kTypeBcon, reinterpret_cast<Factory>(&cTSBehaviorConstants::Create)},
        {cTSInteraction::kClassId, reinterpret_cast<Factory>(&cTSInteraction::Create)},
        {cEdithObjectTestSim::kClassId, reinterpret_cast<Factory>(&cEdithObjectTestSim::Create)},
        {cTSSlotLoader::kClassId, reinterpret_cast<Factory>(&cTSSlotLoader::Create)},
        {cTSObjectSlot::kClassId, reinterpret_cast<Factory>(&cTSObjectSlot::Create)},
        {cTSRoutingSlot::kClassId, reinterpret_cast<Factory>(&cTSRoutingSlot::Create)},
        {cTSTargetSlot::kClassId, reinterpret_cast<Factory>(&cTSTargetSlot::Create)},
        {cTSSlotDescriptor::kClassId, reinterpret_cast<Factory>(&cTSSlotDescriptor::Create)},
        {cTSInventory::kClassId, reinterpret_cast<Factory>(&cTSInventory::Create)},
        {cTSInventoryToken::kClassId, reinterpret_cast<Factory>(&cTSInventoryToken::Create)},
        {cTSStringSet::kClassId, reinterpret_cast<Factory>(&cTSStringSet::Create)},
        {cTSDataTables::kClassId, reinterpret_cast<Factory>(&cTSDataTables::Create)},
        {cTSNeighborManager::kClassId, reinterpret_cast<Factory>(&cTSNeighborManager::Create)},
        {neighbor_ids::kNeighborClass, reinterpret_cast<Factory>(&cTSNeighbor::Create)},
        {kFamilyManagerClass, reinterpret_cast<Factory>(&cTSFamilyManager::Create)},
        {cTSFamilyRelationshipArray::kClassId, reinterpret_cast<Factory>(&cTSFamilyRelationshipArray::Create)},
        {cTSSimulator::kClsid, reinterpret_cast<Factory>(&cTSSimulator::Create)},
    };
    return classes;
}

// ... and the ones stood in for.
inline const std::vector<lotworld::ClassEntry> &StandInClasses()
{
    static const std::vector<lotworld::ClassEntry> classes = {{kLanguageClass, &Language::Create},
                                                              {NoSounds::kClassId, &NoSounds::Create}};
    return classes;
}

// ---- the simulation's service ----

// The script parser, without the scripts: a tree's script node (primitive 0x7e) answers false. A search tells it that
// check trees are being tried.
class NoScripts final : public cITSSimulatorScriptParser {
public:
    bool QueryInterface(uint32_t, void **) override { return Unasked("script parser", "QueryInterface"); }
    uint32_t AddRef() override { return 1; } // a part of the run: nothing is counted
    uint32_t Release() override { return 1; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    bool OnTick(uint32_t) override { return true; }
    bool OnIdle(uint32_t) override { return true; }

    // The slots in the class's order (ifaces::PrimitiveOverride, ifaces::cITSSimulatorScriptParser).
    virtual uint32_t RunPrimitive(void *, void *, void *) { return 0; } // slot 7
    virtual void SetTestMode(uint32_t on) { mTestMode = static_cast<uint8_t>(on); }
    virtual uint8_t IsTestMode() { return mTestMode; }
    virtual void ClearCache() {}

private:
    uint8_t mTestMode = 0;
};

// The service with what its start-up gives the objects: the entry a check is recorded in, the autonomy constants and a
// generator that starts from one seed.
class Simulation final : public cTSSimSystem {
public:
    explicit Simulation(lotworld::ClassMaker makeClass) : mMakeClass(std::move(makeClass)) {}

    void Seed() { mRandom.Seed(0x2468ace1); } // every run starts from the same number

    bool Init() override
    {
        void *entry = nullptr;
        if (!mMakeClass(cTSTreeTableEntry::kClassId, cTSTreeTableEntry::kInterfaceId, &entry)) return false;
        mTreeTableEntry.Assign(static_cast<cIGZUnknown *>(entry));
        static_cast<cIGZUnknown *>(entry)->Release();
        mAutonomyConstants = new cTSAutonomyConstantsClient;
        mNeighborhoodConstants = nullptr;
        mResources.Assign(static_cast<cIGZUnknown *>(nTSWorld::PersistSystem()->GetResourceManager()));
        mScriptParser.Assign(&mNoScripts);
        Seed();
        return true;
    }
    bool Shutdown() override
    {
        mResourceCache.clear();
        mScriptParser.Assign(nullptr);
        mTreeTableEntry.Assign(nullptr);
        mResources.Assign(nullptr);
        delete mAutonomyConstants;
        mAutonomyConstants = nullptr;
        return true;
    }

private:
    lotworld::ClassMaker mMakeClass;
    NoScripts mNoScripts;
};

// ---- the table of objects ----

// The entries of a stack object's interaction table that offer a wanted function, as a node of the module's list.
struct InteractionGroup {
    InteractionGroup *mNext;
    InteractionGroup *mPrevious;
    ifaces::cTSObject *mObject;
    std::vector<uint32_t> mEntryIndexes;
};
static_assert(sizeof(InteractionGroup) == 0x18);

#define TICK_UNASKED(slot)                                                                                             \
    virtual void Slot##slot() { Unasked("object module", "slot " #slot); }

// The slots are declared here in the module's order, because no generated interface has them all with their arguments
// (ifaces::GscObjectTable and ifaces::ObjectModule each name a part). The data after them lies where cEdithObjectModule
// has it, for the code that reads it without a call.
class ObjectModule {
public:
    static constexpr uint32_t kNeedCount = 16;
    static constexpr uint32_t kGroupCount = 57, kPortalGroup = 0xf;

    ObjectModule() : mGroups(kGroupCount)
    {
        std::memset(mPad, 0, sizeof mPad);
        mFields.mObjectGroupsBegin = mGroups.data();
        mFields.mObjectGroupsEnd = mFields.mObjectGroupsEndCapacity = mGroups.data() + mGroups.size();
        PublishObjects();
    }
    ObjectModule(const ObjectModule &) = delete;
    ObjectModule &operator=(const ObjectModule &) = delete;

    ObjectRegistry *Registry() { return reinterpret_cast<ObjectRegistry *>(this); }
    ifaces::ObjectModule *Interface() { return reinterpret_cast<ifaces::ObjectModule *>(this); }

    // Numbers count from 1, and an object keeps its number for its whole life.
    uint16_t NextNumber() const { return static_cast<uint16_t>(mObjects.size() + 1); }
    void Add(ifaces::cTSObject *object)
    {
        mObjects.push_back(object);
        mObjectList.push_back(object);
        mStates.push_back(kRuns);
        mIdleTicks.push_back(0);
        PublishObjects();
    }
    void AddPerson(ifaces::cITSPerson *person)
    {
        mPersons.push_back(person);
        mFields.mPersons = {mPersons.data(), mPersons.data() + mPersons.size(), mPersons.data() + mPersons.size()};
    }
    void AddPortal(ifaces::cTSObject *object) { mGroups[kPortalGroup].emplace(object); }
    void SetRoomGraph(cEdithObjectRoomConnectivityGraph *graph) { mFields.mRoomConnectivityGraph = graph; }
    cEdithObjectRoomConnectivityGraph *RoomGraph() { return mFields.mRoomConnectivityGraph; }
    const std::vector<void *> &Objects() const { return mObjects; }

    // Forgets every object, before they are released, and starts to count again.
    void Clear()
    {
        mInteractionGroups.clear();
        mObjects.clear();
        mObjectList.clear();
        mStates.clear();
        mIdleTicks.clear();
        mPersons.clear();
        mSelectedPerson = nullptr;
        for (auto &group : mGroups) group.clear();
        mFields.mPersons = {};
        mFields.mRoomConnectivityGraph = nullptr;
        mTicks = mMinutes = mErrors = 0;
        PublishObjects();
    }

    int32_t Ticks() const { return mTicks; }
    int32_t Minutes() const { return mMinutes; }
    int32_t Errors() const { return mErrors; } // how often a tree stopped with an error

    TICK_UNASKED(0)
    virtual uint32_t AddRef() { return 1; } // a part of the run: nothing is counted
    virtual uint32_t Release() { return 1; }
    TICK_UNASKED(3) TICK_UNASKED(4) TICK_UNASKED(5) TICK_UNASKED(6) TICK_UNASKED(7) TICK_UNASKED(8) TICK_UNASKED(9)
    TICK_UNASKED(10) TICK_UNASKED(11) TICK_UNASKED(12) TICK_UNASKED(13) TICK_UNASKED(14) TICK_UNASKED(15)
    virtual int16_t CreateObject(void *, uint32_t, uint32_t, uint32_t) { return Unasked("object module", "CreateObject"); }
    virtual void DeleteObject(uint32_t) { Unasked("object module", "DeleteObject"); }
    virtual void DeleteObjectDeferred(uint32_t, uint8_t) { Unasked("object module", "DeleteObjectDeferred"); }
    virtual void RequestObjectDelete(uint32_t) { Unasked("object module", "RequestObjectDelete"); }
    TICK_UNASKED(20) TICK_UNASKED(21) TICK_UNASKED(22) TICK_UNASKED(23) TICK_UNASKED(24)
    virtual bool TickEnded(bool) // slot 25: whether the frame's ticks end here
    {
        ++mTicks;
        return false;
    }
    virtual void NewMinute() { ++mMinutes; }
    virtual void NewHour() {}
    virtual void NewDay() {}
    virtual void *FindObject(int32_t number) { return Registry()->Find(number); } // slot 29
    virtual void *GetObjectById(int32_t number) { return Registry()->Find(number); }
    virtual void *GetObjectList() { return &mObjectList; } // slot 31, for a walk over every object
    virtual cEdithObjectModule::ObjectGroup *GetObjectGroup(uint32_t group) { return &mGroups[group]; } // slot 32
    virtual void *GetAllObjectsVector() { return Unasked("object module", "GetAllObjectsVector"); }
    virtual void *GetObjectsOfDefinition(void *selector) // slot 34: a vector
    {
        mOfDefinition.clear();
        for (void *const object : mObjects)
            if (static_cast<ifaces::cTSObject *>(object)->GetObjectInfo() == selector) mOfDefinition.push_back(object);
        mFound = {mOfDefinition.data(), mOfDefinition.data() + mOfDefinition.size(), mOfDefinition.data() + mOfDefinition.size()};
        return &mFound;
    }
    TICK_UNASKED(35)
    virtual bool AnyoneAwake() { return Unasked("object module", "AnyoneAwake"); }
    TICK_UNASKED(37) TICK_UNASKED(38)
    // Slots 39 and 40: the sim the player controls. The first one that places itself becomes it.
    virtual ifaces::cITSPerson *GetSelectedPerson() { return mSelectedPerson; }
    virtual void SetSelectedPerson(ifaces::cITSPerson *person) { mSelectedPerson = person; }
    TICK_UNASKED(41)
    virtual void *FindObjectWithGuid(uint32_t guid) // slot 42, as cEdithObjectModule's
    {
        void *const selector = reinterpret_cast<cITSObjectFolder *>(TSGlobals()->GetObjectDefTable())->FindObject(guid);
        if (!selector) return nullptr;
        GetObjectsOfDefinition(selector);
        return mOfDefinition.empty() ? nullptr : mOfDefinition.front();
    }
    virtual void *FindObjectByHandle(uint32_t) { return Unasked("object module", "FindObjectByHandle"); }
    virtual int32_t GetObjectCount() { return static_cast<int32_t>(mObjects.size()); } // slot 44
    virtual void *GetPersons() { return &mFields.mPersons; }
    virtual void *GetPersonVector() { return &mFields.mPersons; }
    TICK_UNASKED(47)
    // Slot 48: the interactions that help with any of the needs of a mask, for a sim of `lifeStage`: for each need the
    // objects that have some. The caller frees the block the ranges are in.
    virtual int32_t GetInteractionGroups(uint32_t needs, int32_t lifeStage, void *ranges)
    {
        struct Range {
            InteractionGroup *mFirst, *mLast;
        };
        Range *const block = GZServiceAllocator<Range>().allocate(kNeedCount);
        Range *end = block;
        int32_t objects = 0;
        for (uint32_t need = 0; need < kNeedCount; ++need) {
            if ((needs & 1u << need) == 0) continue;
            const std::deque<InteractionGroup> &groups = InteractionGroups(need, lifeStage);
            *end++ = {groups.empty() ? nullptr : const_cast<InteractionGroup *>(&groups.front()), nullptr};
            objects += static_cast<int32_t>(groups.size());
        }
        *static_cast<ServiceBlockVector *>(ranges) = {block, end, block + kNeedCount};
        return objects;
    }
    // Slot 49: for each need, how many objects help with it.
    virtual void GetFunctionTable(uint32_t *counts, int32_t lifeStage)
    {
        for (uint32_t need = 0; need < kNeedCount; ++need)
            counts[need] = static_cast<uint32_t>(InteractionGroups(need, lifeStage).size());
    }
    virtual void TryQueuedActionsWith(void *) {} // no object waits for another
    TICK_UNASKED(51)
    virtual void *GetRoutingSlots() { return &mSharedSlots; } // slot 52
    virtual cEdithObjectRoomConnectivityGraph *GetRoomConnectivityGraph() { return mFields.mRoomConnectivityGraph; }
    virtual void BroadcastTreeEvent(void *, uint32_t, uint32_t, uint32_t, uint32_t)
    {
        Unasked("object module", "BroadcastTreeEvent");
    }
    TICK_UNASKED(55) TICK_UNASKED(56) TICK_UNASKED(57) TICK_UNASKED(58) TICK_UNASKED(59) TICK_UNASKED(60)
    TICK_UNASKED(61) TICK_UNASKED(62) TICK_UNASKED(63) TICK_UNASKED(64) TICK_UNASKED(65) TICK_UNASKED(66)
    TICK_UNASKED(67) TICK_UNASKED(68) TICK_UNASKED(69) TICK_UNASKED(70)
    // Slots 71 to 73: how many ticks an object still idles; the clock runs only the ones that do not.
    virtual void SetIdleTicks(int32_t number, int32_t ticks) { mIdleTicks[uint32_t(number - 1)] = ticks; }
    virtual void WakeObject(int32_t number) { mIdleTicks[uint32_t(number - 1)] = 0; }
    virtual int32_t GetIdleTicks(int32_t number) { return mIdleTicks[uint32_t(number - 1)]; }
    // Slots 74 and 75: the states of an object the clock asks about before it runs one.
    virtual uint32_t NotifyObjectError(int32_t number, uint32_t state, uint32_t on)
    {
        uint32_t &states = mStates[uint32_t(number - 1)];
        states = static_cast<uint8_t>(on) != 0 ? states | state : states & ~state;
        if (state == kInError && static_cast<uint8_t>(on) != 0) ++mErrors;
        return states;
    }
    virtual bool TestObjectFlag(int32_t number, uint32_t state) { return (mStates[uint32_t(number - 1)] & state) != 0; }
    virtual void *GetRunEntry(void *) { return Unasked("object module", "GetRunEntry"); }
    TICK_UNASKED(77)
    virtual void RunOperation(void *, void *, void *, uint32_t) { Unasked("object module", "RunOperation"); }
    TICK_UNASKED(79) TICK_UNASKED(80) TICK_UNASKED(81)
    virtual uint32_t GetTileDirectionMask(uint8_t *, int32_t) { return Unasked("object module", "GetTileDirectionMask"); }
    virtual void *GetWantedGroup(uint32_t) { return Unasked("object module", "slot 83"); }
    TICK_UNASKED(84) TICK_UNASKED(85) TICK_UNASKED(86) TICK_UNASKED(87) TICK_UNASKED(88) TICK_UNASKED(89)
    TICK_UNASKED(90)

private:
    static constexpr uint32_t kRuns = 1, kInError = 4; // states; an object starts with the first
    void PublishObjects()
    {
        mFields.mObjectsBegin = mObjects.data();
        mFields.mObjectsEnd = mObjects.data() + mObjects.size();
    }
    // Asked for the first time, once every object is there.
    const std::deque<InteractionGroup> &InteractionGroups(uint32_t need, int32_t lifeStage)
    {
        const auto [found, isNew] = mInteractionGroups.try_emplace({lifeStage, need});
        std::deque<InteractionGroup> &groups = found->second;
        if (!isNew) return groups;
        for (void *const entry : mObjects) {
            auto *const object = static_cast<ifaces::cTSObject *>(entry);
            ifaces::InteractionTable *const table = object->GetInteractionTable(1);
            if (!table) continue;
            std::vector<uint32_t> indexes;
            for (int32_t i = 0; i < table->GetEntryCount(); ++i)
                if (table->GetEntryAt(i)->ProvidesFunction(need, lifeStage)) indexes.push_back(static_cast<uint32_t>(i));
            if (indexes.empty()) continue;
            InteractionGroup *const previous = groups.empty() ? nullptr : &groups.back();
            groups.push_back({nullptr, previous, object, std::move(indexes)});
            if (previous) previous->mNext = &groups.back();
        }
        return groups;
    }

    // The module's fields from its vtable pointer on, of which cEdithObjectModule names the ones read directly.
    struct Fields {
        void **mObjectsBegin, **mObjectsEnd;
        uint8_t mPadAfterObjects[0x44];
        cEdithObjectModule::PersonFaceList mPersons;
        uint8_t mPadAfterPersons[0x68];
        cEdithObjectModule::ObjectGroup *mObjectGroupsBegin, *mObjectGroupsEnd, *mObjectGroupsEndCapacity;
        uint8_t mPadAfterObjectGroups[0x40];
        cEdithObjectRoomConnectivityGraph *mRoomConnectivityGraph;
    };
    static_assert(offsetof(Fields, mPersons) == offsetof(cEdithObjectModule, mPersons) - 0x1a24);
    static_assert(offsetof(Fields, mObjectGroupsBegin) == offsetof(cEdithObjectModule, mObjectGroupsBegin) - 0x1a24);
    static_assert(offsetof(Fields, mRoomConnectivityGraph) == offsetof(cEdithObjectModule, mRoomConnectivityGraph) - 0x1a24);

    uint8_t mPad[offsetof(cEdithObjectModule, mObjectsBegin) - sizeof(void *)];
    Fields mFields = {};

    std::vector<void *> mObjects;
    std::list<void *> mObjectList; // the same objects
    std::vector<void *> mOfDefinition; // what GetObjectsOfDefinition found last ...
    ServiceBlockVector mFound = {};    // ... as its caller reads it
    std::vector<uint32_t> mStates;   // by object
    std::vector<int32_t> mIdleTicks; // by object
    std::vector<ifaces::cITSPerson *> mPersons;
    ifaces::cITSPerson *mSelectedPerson = nullptr;
    std::vector<cEdithObjectModule::ObjectGroup> mGroups;
    std::map<std::pair<int32_t, uint32_t>, std::deque<InteractionGroup>> mInteractionGroups; // by life stage and need
    std::vector<cIGZUnknown *> mSharedSlots;
    int32_t mTicks = 0, mMinutes = 0, mErrors = 0;
};
#undef TICK_UNASKED

// ---- an object's model ----

// The part of an object that is its model in the game (nTSSG::cObject), as far as the objects' trees notice it without a
// picture: it takes the primitives that only change the picture, and it knows where a door's two sides are. The game
// asks the door's model for its nodes "route_door_0_n" and "route_door_0_s"; here a door stands on the edge of its tile,
// its south side in the tile and its north side in the next one.
class ModelPart final : public cIEdithObjectAggregate {
public:
    static constexpr uint32_t kComponentId = 0xfa1c39f7; // the scene object's

    explicit ModelPart(bool isDoor) : mIsDoor(isDoor) {}

    bool QueryInterface(uint32_t iid, void **out) override
    {
        constexpr uint32_t kSceneObject = 0xfa1c39ed, kSpatialDataSource = 0xaae90adb;
        if (iid == kSceneObject)
            *out = &mScene;
        else if (iid == kSpatialDataSource && mIsDoor)
            *out = &mNodes;
        else
            return false;
        return true;
    }
    uint32_t AddRef() override { return 1; } // one for every object of the run
    uint32_t Release() override { return 1; }

    void SetEdithObject(cIGZUnknown *) override {}
    uint8_t QueryEdithObject(uint32_t, void **) override { return Unasked("model", "QueryEdithObject"); }
    void SetOwnerFlags() override {}
    void Detach() override {}
    uint8_t ObjectRemoved(uint32_t) override { return 0; }
    uint8_t PlaceAndApply(uint32_t) override { return 0; }
    void EnsureLoaded() override {}
    void UnidentifiedAggregateSlot10() override {}
    void LoadOrQueueModel() override {}
    void Activate(uint32_t) override {}
    void UnidentifiedAggregateSlot13() override {}
    void UpdateRequests(uint32_t) override {}
    uint8_t RunPrimitive(void *, void *node, int32_t *result) override
    {
        // Animations, looks, lights and walk styles: done at once.
        switch (static_cast<cITSBehaviorNode *>(node)->GetOpcode()) {
        case 0x69: // AnimateObject
        case 0x6a: // AnimateSim
        case 0x6b: // AnimateOverlay
        case 0x6c: // AnimateStop
        case 0x6e: // LookAt
        case 0x6f: // ChangeLight
        case 0x72: // ChangeWalkStyle
            *result = 1;
            return 1;
        default: return 0;
        }
    }
    void AfterPrimitive(void *, void *) override {}
    void UnidentifiedAggregateSlot17() override {}
    uint8_t LoadFromFileRef(cITSObjectFileRef *) override { return Unasked("model", "LoadFromFileRef"); }
    uint8_t SaveToFileRef(cITSObjectFileRef *) override { return Unasked("model", "SaveToFileRef"); }

private:
    class Nodes final : public nTSSG::cISpatialDataSource {
    public:
        bool QueryInterface(uint32_t, void **) override { return Unasked("model's nodes", "QueryInterface"); }
        uint32_t AddRef() override { return 1; }
        uint32_t Release() override { return 1; }
        bool GetFacing(int32_t *) override { return Unasked("model's nodes", "GetFacing"); }
        cPosition GetNodePosition(const char *name, float) override
        {
            return {0.0f, _stricmp(name, "route_door_0_n") == 0 ? 1.0f : 0.0f, 0.0f};
        }
        int32_t GetNodeFacing(const char *) override { return 0; }
        bool GetFootprint(int32_t, int32_t, int32_t, FootprintCache *, bool, bool) override { return false; } // an open arch
        bool HasPostTransform() override { return false; }
        uint8_t GetHeadGrip(float *) override { return 0; }
    };
    // The scene object's own face. Primitive 0x6d (ChangeMaterial) asks for it before it finds that there is no scene
    // graph and is done.
    class Scene final : public virtual cIGZUnknown {
    public:
        bool QueryInterface(uint32_t, void **) override { return Unasked("scene object", "QueryInterface"); }
        uint32_t AddRef() override { return 1; }
        uint32_t Release() override { return 1; }
        virtual void Slot0() { Unasked("scene object", "slot 0"); }
    };
    Nodes mNodes;
    Scene mScene;
    const bool mIsDoor;
};

// ---- the neighbourhood, as far as a sim asks ----

// The loaded lot's neighbourhood, which knows the lot, with what a sim asks of it.
class SimNeighbourhood final : public ifaces::cITSNeighborhoodStub<SimNeighbourhood> {
public:
    [[noreturn]] void Unasked(const char *object, const char *slot) const { lotcatalog::Unasked(object, slot); }
    void SetLoaded(ifaces::cITSNeighborhood *loaded) { mLoaded = loaded; }

    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    float GetTerrainCellSize() override { return mLoaded->GetTerrainCellSize(); }
    ifaces::cITSLotInfo *GetLot(int32_t number) override { return mLoaded->GetLot(number); }
    void CopyNeighborToPerson(ifaces::cITSPerson *) override {} // not a resident: the sim keeps the data it has
    ifaces::cITSInventory *GetSimInventory(uint32_t) override { return reinterpret_cast<ifaces::cITSInventory *>(mSimInventory); }
    void SetSimInventory(cITSInventory *inventory) { mSimInventory = inventory; }

private:
    cITSInventory *mSimInventory = nullptr; // the only sim's
    ifaces::cITSNeighborhood *mLoaded = nullptr;
};

class PlainNeighbourhoodInfo final : public ifaces::cITSNeighborhoodInfoStub<PlainNeighbourhoodInfo> {
public:
    [[noreturn]] void Unasked(const char *object, const char *slot) const { lotcatalog::Unasked(object, slot); }
    uint32_t GetKind() override { return 1; }
    bool IsKind567() override { return false; }
};

class TickGameState final : public lotstandins::GameStateController {
public:
    ifaces::cITSNeighborhoodInfo *GetNeighborhoodInfo() override { return &mInfo; }
    uint8_t IsNeedDecayPaused() override { return 0; }

private:
    PlainNeighbourhoodInfo mInfo;
};

} // namespace lottick
