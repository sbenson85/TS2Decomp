#pragma once
// Stand-ins for what the classes under test ask for, on top of golden_sim's ModelWorld: a Sim on the lot, the message
// server, the sim service, the object table and definitions, the neighbourhood's Sims and a Sim's person data. Each
// answers only what the code under test asks; every other slot throws.
#include "tests/sim/model_world.h"
#include "tests/sim/stream_bytes.h"

#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectDefTableStub.h"
#include "ifaces/GscObjectTableStub.h"
#include "ifaces/NbrPersonDataStub.h"
#include "ifaces/NbrSimDefinitionStub.h"
#include "ifaces/NbrTuningStub.h"
#include "ifaces/PersistResourceManagerStub.h"
#include "ifaces/SimServiceCStub.h"
#include "ifaces/cIGZMessageServer2Stub.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManagerStub.h"
#include "ifaces/cITSPersonStub.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSWantSimulator.h"

#include <array>
#include <map>
#include <memory>
#include <utility>
#include <vector>

// The engine's caches of the services (standalone/owned_statics.cpp).
TS2_OWNED_STATIC(void *, 10cc290); // the sim service
TS2_OWNED_STATIC(void *, 10f519c); // the message server
TS2_OWNED_STATIC(void *, 10cc2d8); // the persist resource manager

namespace golden {

// A stand-in of the interface that `Stub` is for.
template <template <class> class Stub, class Derived> class Refusing : public Stub<Derived> {
public:
    [[noreturn]] void Unasked(const char *iface, const char *slot) const
    {
        Unexpected((std::string(iface) + "::" + slot).c_str());
    }
};

// A Sim on the lot: its person data words and its age stage. The reference counts stay with the test.
class Person final : public Refusing<ifaces::cITSPersonStub, Person> {
public:
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint16_t GetPersonData(uint32_t index, uint32_t) override { return mData.at(index); }
    void SetPersonData(uint32_t index, uint32_t value, uint32_t) override
    {
        mData.at(index) = static_cast<uint16_t>(value);
    }
    uint32_t GetMappedAgeStage() override { return mStage; }
    void SetMirroredDataB0(uint32_t value) override { Set(0xb0, static_cast<int>(value)); }
    void SetMirroredDataB2(uint32_t value) override { Set(0xb2, static_cast<int>(value)); }

    void Set(uint32_t index, int value) { mData.at(index) = static_cast<uint16_t>(value); }
    int Get(uint32_t index) const { return static_cast<int16_t>(mData.at(index)); }

    std::array<uint16_t, 0x100> mData{};
    uint32_t mStage = 0;
};

// Keeps the types of the messages posted.
class Messages final : public Refusing<ifaces::cIGZMessageServer2Stub, Messages> {
public:
    bool MessagePost(void *message, bool) override
    {
        mTypes.push_back(static_cast<cIGZMessage2 *>(message)->GetType());
        return true;
    }
    std::vector<uint32_t> mTypes;
};

// The sim service: the age stage of an age code, by the game's age bands.
class SimService final : public Refusing<ifaces::SimServiceCStub, SimService> {
public:
    uint32_t MapAgeStage(int32_t age) override
    {
        if (age <= 1) return 0xd;
        if (age <= 2) return 2;
        if (age <= 0xf) return 1;
        if (age <= 0x12) return 3;
        return age <= 0x32 ? 0 : 4;
    }
};

// A persist manager with no record at all.
class NoRecords final : public Refusing<ifaces::PersistResourceManagerStub, NoRecords> {
public:
    bool OpenRecord(void *, void **, uint8_t) override { return false; }
};

// Object definitions (and people's person data objects) by id; none it was not given.
class DefTable final : public Refusing<ifaces::GscObjectDefTableStub, DefTable> {
public:
    void *FindRecord(uint32_t id) override
    {
        const auto found = mRecords.find(id);
        return found == mRecords.end() ? nullptr : found->second;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    std::map<uint32_t, void *> mRecords;
};

// The object table: the list of objects, those with a GUID, and the live Sims by handle.
class ObjectTable final : public Refusing<ifaces::GscObjectTableStub, ObjectTable> {
public:
    struct Node {
        Node *next, *prev;
        void *object;
    };
    void Add(void *object)
    {
        mNodes.push_back(std::make_unique<Node>(Node{&mHead, mHead.prev, object}));
        mHead.prev->next = mNodes.back().get();
        mHead.prev = mNodes.back().get();
    }
    void vf1_GscObjectTable() override {} // cIGZUnknown::AddRef
    void vf2_GscObjectTable() override {} // cIGZUnknown::Release
    void *GetObjectList() override { return &mList; }
    ifaces::cTSObject *FindObjectWithGuid(uint32_t guid) override
    {
        return static_cast<ifaces::cTSObject *>(mByGuid[guid]);
    }
    void *FindObjectByHandle(uint32_t handle) override
    {
        const auto found = mLive.find(handle);
        return found == mLive.end() ? nullptr : found->second;
    }
    std::map<uint32_t, void *> mByGuid, mLive;

private:
    Node mHead{&mHead, &mHead, nullptr};
    Node *mList = &mHead;
    std::vector<std::unique_ptr<Node>> mNodes;
};

// The neighbourhood's Sims by id.
class Neighbors final : public Refusing<ifaces::cITSNeighborManagerStub, Neighbors> {
public:
    ifaces::cITSNeighbor *GetNeighbor(int32_t id, uint8_t) override
    {
        const auto found = mPeople.find(id);
        return found == mPeople.end() ? nullptr : As<ifaces::cITSNeighbor>(found->second);
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    std::map<int32_t, cITSNeighbor *> mPeople;
};

// A Sim's tuning table of relationship thresholds.
class Tuning final : public Refusing<ifaces::NbrTuningStub, Tuning> {
public:
    uint32_t Release() override { return 1; }
    int16_t GetValue(uint32_t index) override { return mValues[index]; }
    std::map<uint32_t, int16_t> mValues;
};

class SimDefinition final : public Refusing<ifaces::NbrSimDefinitionStub, SimDefinition> {
public:
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void GetTuningTable(uint32_t id, uint32_t group, void **out) override
    {
        mAsked = {id, group};
        *out = mTuning;
    }
    Tuning *mTuning = nullptr;
    std::pair<uint32_t, uint32_t> mAsked{};
};

// The person data object a neighbour holds: its data id and its definition.
class PersonData final : public Refusing<ifaces::NbrPersonDataStub, PersonData> {
public:
    void vf1_NbrPersonData() override {} // cIGZUnknown::AddRef
    void vf2_NbrPersonData() override {} // cIGZUnknown::Release
    ifaces::NbrSimDefinition *GetSimDefinition() override { return mDefinition; }
    uint32_t GetDataId() override { return mId; }
    uint32_t mId = 0;
    SimDefinition *mDefinition = nullptr;
};

// The services for the length of a test.
struct World {
    World()
    {
        ts2_rva_10cc290 = static_cast<ifaces::SimServiceC *>(&simService);
        ts2_rva_10f519c = static_cast<ifaces::cIGZMessageServer2 *>(&messages);
        ts2_rva_10cc2d8 = static_cast<ifaces::PersistResourceManager *>(&records);
        model.Globals().SetObjectDefTable(&definitions);
        model.Globals().SetObjectTable(&objects);
        model.Globals().SetNeighborManager(&neighbors);
    }
    ~World() { ts2_rva_10cc290 = ts2_rva_10f519c = ts2_rva_10cc2d8 = nullptr; }
    World(const World &) = delete;
    World &operator=(const World &) = delete;

    SimService simService;
    Messages messages;
    NoRecords records;
    DefTable definitions;
    ObjectTable objects;
    Neighbors neighbors;
    ModelWorld model;
};

// A new neighbour record with an id and a person data object.
inline Counted<cTSNeighbor> NewNeighbor(int16_t id, PersonData &data)
{
    Counted<cTSNeighbor> neighbor = Hold(cTSNeighbor::Create());
    neighbor->Attach(id, &data);
    return neighbor;
}

} // namespace golden
