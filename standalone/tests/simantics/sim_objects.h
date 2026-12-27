#pragma once
// The stand-ins of a small lot: objects and people with ids, definitions, positions and arrays, and the tables the
// SimAntics primitives look them up in. Each answers what the tests set; a slot no test expects throws.
#include "tests/sim/model_world.h"
#include "tests/sim/tree_builder.h"

#include "app/AppServices2.h"
#include "bhav_run_env.h"
#include "ifaces/GscObjectDefTableStub.h"
#include "ifaces/cITSNeighborManagerStub.h"
#include "ifaces/cITSNeighborStub.h"
#include "ifaces/cITSObjectDefinitionStub.h"
#include "ifaces/cITSPersonStub.h"
#include "ts/cTSObjectGroup.h"
#include "ts/cTSRelationshipTable.h"

#include <algorithm>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace golden {

// A stand-in of the interface that `Stub` is for: it refuses the slots `Derived` does not override.
template <template <class> class Stub, class Derived> class Refusing : public Stub<Derived> {
public:
    [[noreturn]] void Unasked(const char *iface, const char *slot) const
    {
        Unexpected((std::string(iface) + "::" + slot).c_str());
    }
};

// ---- definitions ----

class SimDefinition final : public Refusing<ifaces::cITSObjectDefinitionStub, SimDefinition> {
public:
    int32_t GetField(uint32_t field) override { return mFields[field]; }
    std::map<uint32_t, int32_t> mFields;
};

// What an object is an instance of.
class SimSelector final : public Refusing<ifaces::cITSObjectSelectorStub, SimSelector> {
public:
    explicit SimSelector(uint32_t guid, std::string name = "") : mGuid(guid), mName(std::move(name)) {}

    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetGUID() override { return mGuid; }
    uint32_t GetNameText() override { return reinterpret_cast<uint32_t>(mName.c_str()); }
    ifaces::cITSObjectDefinition *GetDefinition() override { return &mDefinition; }
    void *GetMaster() override { return mMaster ? mMaster : this; }
    void *FindDefinitionRecord() override { return mRecord ? mRecord : this; }
    void *GetBehavior() override { return mBehavior; }
    void *GetFileRef() override { return mSharedFile; }

    uint32_t mGuid;
    std::string mName;
    SimDefinition mDefinition;
    SimSelector *mMaster = nullptr; // the lead part of a multi-tile object
    SimSelector *mRecord = nullptr; // the definition it was copied from
    cTSBehavior *mBehavior = nullptr;
    cITSObjectFileRef *mSharedFile = nullptr; // the one it has in common with others of its kind
};

// ---- objects ----

class SimObject;
class SimObjectTable;

// An array of an object, as opcode 0x76 sees it: 16-bit words of the engine's allocator, which the engine grows.
struct SimArray {
    int16_t *first = nullptr, *last = nullptr, *end = nullptr;

    SimArray() = default;
    ~SimArray() { Free(); }
    SimArray(const SimArray &) = delete;
    SimArray &operator=(const SimArray &) = delete;

    void Set(const std::vector<int16_t> &values)
    {
        Free();
        if (values.empty()) return;
        const auto size = static_cast<uint32_t>(values.size() * sizeof(int16_t));
        first = static_cast<int16_t *>(as2::AllocateViaAllocatorService(size, 0));
        last = end = std::copy(values.begin(), values.end(), first);
    }
    std::string Text() const
    {
        std::string text;
        for (const int16_t *word = first; word != last; ++word) text += (word == first ? "" : " ") + std::to_string(*word);
        return text;
    }

private:
    void Free()
    {
        if (first) as2::FreeViaAllocatorService(first, 0);
        first = last = end = nullptr;
    }
};

class SimPerson final : public Refusing<ifaces::cITSPersonStub, SimPerson> {
public:
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    ifaces::cTSObject *GetSimObject() override { return mObject; }
    uint16_t GetPersonData(uint32_t index, uint32_t) override { return mData.at(index); }
    uint16_t *GetPersonDataTable() override { return mData.data(); }
    float GetMotive(uint32_t index) override { return mMotives.at(index); }
    void *GetAutonomyScoreTable(uint32_t index) override { return &mMotives.at(index); } // where that motive is kept

    ifaces::cTSObject *mObject = nullptr;
    std::array<uint16_t, 0xe7> mData{};
    std::array<float, 16> mMotives{};
};

// The interpreter of an object, with the engine's primitives and operand reader. It lies four bytes into its object.
class SimTreeSim final : public cTSTreeSim {
public:
    static constexpr uint32_t kIidObject = 0x9b25d761; // for the temps that a recorded tree changed

    void *Object() { return reinterpret_cast<uint8_t *>(this) - 4; }
    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != kIidObject) return cTSTreeSim::QueryInterface(iid, out);
        *out = Object();
        return true;
    }
    int32_t RunNode(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) override
    {
        int32_t exit = -1;
        if (!DispatchPrimitive(Object(), frame, node, &exit, bhavrun::CleanPrimHandlers()))
            Unexpected(("primitive " + std::to_string(node->GetOpcode())).c_str());
        return exit;
    }
    uint16_t ReadOperand(uint32_t owner, uint32_t id, void *to, void *toFloat, void *zeroed, uint32_t clear,
                         uint32_t unused) override
    {
        return static_cast<uint16_t>(reinterpret_cast<SimOperandSource *>(this)->Read(
            static_cast<int32_t>(owner), id, static_cast<SimDataRef *>(to), static_cast<uint32_t *>(toFloat),
            static_cast<uint32_t *>(zeroed), clear, unused));
    }
    uint32_t HandleError(uint32_t) override { return 0; } // GetErrorCode answers it afterwards
};

// An object of the lot. The part up to mNotifyId lies as the engine's operand reader expects it (OperandReader.cpp), which
// reaches into the stack object without asking it.
class SimObject final : public Refusing<ifaces::cTSObjectStub, SimObject> {
public:
    static constexpr uint32_t kIidPerson = 0x5a69d3d5, kIidTreeRunner = 0x99c7f5a;

    SimObject(uint16_t id, SimObjectTable &table, SimSelector &selector, bool person);

    uint8_t QueryInterface(uint32_t iid, void **out) override
    {
        if (iid == kIidPerson && mIsPerson)
            *out = &mPerson;
        else if (iid == 1 || iid == kIidTreeRunner)
            *out = static_cast<ifaces::cTSObject *>(this);
        else
            return 0;
        return 1;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    uint16_t GetObjectId() override { return mId; }
    int32_t ObjectKind() override { return mIsPerson ? 2 : 4; }
    uint16_t GetOwnerId() override { return static_cast<uint16_t>(mOwnerId); }
    int32_t GetGroupIndex() override { return mGroupIndex; }
    uint8_t TestFlags(uint32_t mask) override { return (mFlags & mask) != 0; }
    uint32_t GetStateFlags() override { return mFlags; }
    uint16_t GetAttribute(uint32_t index) override { return static_cast<uint16_t>(mAttributes[index]); }
    int16_t GetArgument(uint32_t index) override { return mTemps[index]; }
    void SetArgument(uint32_t index, uint32_t value) override { mTemps[index] = static_cast<int16_t>(value); }
    void NotifyStateChanged() override { ++mStateChanges; }
    bool IsIdle() override { return mIdleTogether; }
    uint8_t CancelAction(uint32_t) override { return 1; }
    ifaces::cTSObject *GetResolvedObject() override { return this; }
    ifaces::TokenObjectInfo *GetObjectInfo() override { return reinterpret_cast<ifaces::TokenObjectInfo *>(&mSelector); }
    ifaces::ObjectModule *GetObjectModule() override;
    ifaces::AttributeTable *GetAttributeTable() override { return nullptr; }

    // The distance the engine measures; the scale it is asked with is the tuning's default.
    float GetDistanceScale(ifaces::cTSObject *other, float) override { return mDistances.at(other->GetObjectId()); }
    void *GetFixedPosition() override { return mPosition; } // 16.16 x and y
    void MoveTo(float x, float y)
    {
        mPosition[0] = static_cast<int32_t>(x * 65536.0f);
        mPosition[1] = static_cast<int32_t>(y * 65536.0f);
    }

    ifaces::SimRowTable *GetUseCounters() override
    {
        return reinterpret_cast<ifaces::SimRowTable *>(static_cast<cITSRelationshipTable *>(mUseCounters.get()));
    }
    void *GetCinematicTarget(int32_t index) override { return &mArrays[index]; } // slot 265: the array
    int32_t GetCinematicTargetCount() override { return static_cast<int32_t>(mArrays.size()); }

    uint32_t GetEntryTreeId(uint32_t entry) override { return mEntryTrees[entry].first; }
    uint32_t GetEntryFalseTreeId(uint32_t entry) override { return mEntryTrees[entry].second; }
    bool QueueTreeCall(ifaces::cTSObject *on, void *params, uint32_t tree, uint32_t flag, uint32_t) override
    {
        const auto *const words = static_cast<const int16_t *>(params);
        mQueued += "tree " + std::to_string(tree) + " with object " + std::to_string(on->GetObjectId()) +
                   (words ? " and " + std::to_string(words[0]) : "") + ((flag & 1) ? " flagged" : "") + "; ";
        return mCanQueue;
    }

    uint8_t *GetInventoryEntry() override { return mInventoryEntry; }
    uint32_t GetInventoryGuid() override { return mInventoryGuid; }
    void SetInventoryGuid(uint32_t guid) override { mInventoryGuid = guid; }

    // Laid out as the engine's objects are.
    SimTreeSim mTreeSim; // +0x04
    uint8_t mUnused1[0x88 - 4 - sizeof(SimTreeSim)]{};
    int16_t *mOwnData = nullptr; // +0x88 owner 0: my data
    int16_t mOwnDataCount = 0;
    int16_t mUnused2 = 0;
    int16_t *mOwnWords = nullptr; // +0x90 owner 2
    int16_t mOwnWordCount = 0;
    int16_t mTemps[8]{};          // +0x96
    int16_t mAttributes[0x72]{};  // +0xa6
    uint8_t mUnused3[0x1c4 - 0x18a]{};
    SimObjectTable *mTable = nullptr; // +0x1c4
    uint32_t mUnused4 = 0;
    int16_t mNotifyId = 0; // +0x1cc

    uint16_t mId;
    bool mIsPerson;
    SimSelector &mSelector;
    SimPerson mPerson;
    int16_t mOwnerId = 0;
    int32_t mGroupIndex = -1;
    uint32_t mFlags = 0; // 0x10000 deleted, 0x20000 hidden
    int32_t mStateChanges = 0;
    bool mIdleTogether = false; // the object module counts its idling down
    int32_t mPosition[2]{};
    std::map<uint16_t, float> mDistances;
    std::deque<SimArray> mArrays;
    Counted<cTSRelationshipTable> mUseCounters;
    std::map<uint32_t, std::pair<uint32_t, uint32_t>> mEntryTrees; // function table entry: action and check tree
    bool mCanQueue = true;
    std::string mQueued; // what QueueTreeCall was asked
    uint8_t mInventoryEntry[16]{};
    uint32_t mInventoryGuid = 0;

private:
    std::array<int16_t, 16> mOwnDataWords{}, mOwnWordWords{};
};
static_assert(offsetof(SimObject, mTreeSim) == 0x04);
static_assert(offsetof(SimObject, mOwnData) == 0x88);
static_assert(offsetof(SimObject, mOwnWords) == 0x90);
static_assert(offsetof(SimObject, mTemps) == 0x96);
static_assert(offsetof(SimObject, mAttributes) == 0xa6);
static_assert(offsetof(SimObject, mTable) == 0x1c4);
static_assert(offsetof(SimObject, mNotifyId) == 0x1cc);

// ---- the lot's objects ----

class SimObjectTable final : public Refusing<ifaces::GscObjectTableStub, SimObjectTable> {
public:
    SimObjectTable()
    {
        mEnd.next = mEnd.previous = &mEnd;
        mList = &mEnd;
    }
    ~SimObjectTable() { Clear(); }

    void Add(SimObject &object)
    {
        mById.resize(std::max<size_t>(mById.size(), object.mId), nullptr);
        mById[object.mId - 1] = &object;
        mFirst = mById.data();
        mLast = mFirst + mById.size();
        auto *const entry = new Entry{&mEnd, mEnd.previous, &object};
        mEnd.previous->next = entry;
        mEnd.previous = entry;
        if (object.mIsPerson) mPeople.push_back(&object.mPerson);
    }
    void Clear()
    {
        while (mEnd.next != &mEnd) delete std::exchange(mEnd.next, mEnd.next->next);
        mEnd.previous = &mEnd;
        mById.clear();
        mFirst = mLast = nullptr;
        mPeople.clear();
    }

    void vf1_GscObjectTable() override {} // AddRef and Release: the globals hold the table
    void vf2_GscObjectTable() override {}
    void *FindObject(int32_t id) override
    {
        return id > 0 && static_cast<size_t>(id) <= mById.size() ? mById[id - 1] : nullptr;
    }
    void *GetObjectList() override { return &mList; }
    void *GetPersonsVector() override { return Range(mPeople); }
    void *GetObjectsOfDefinition(ifaces::NbrPersonData *definition) override
    {
        mFound.clear();
        for (SimObject *const object : mById)
            if (object && static_cast<void *>(&object->mSelector) == definition) mFound.push_back(object);
        return Range(mFound);
    }
    ifaces::cTSObject *FindObjectWithGuid(uint32_t guid) override
    {
        for (SimObject *const object : mById)
            if (object && object->mSelector.mGuid == guid) return object;
        return nullptr;
    }
    ifaces::cITSObjectGroup *GetObjectGroup(uint32_t index) override
    {
        return index < mGroups.size() ? reinterpret_cast<ifaces::cITSObjectGroup *>(static_cast<cITSObjectGroup *>(
                                            mGroups[index].get()))
                                      : nullptr;
    }
    void NotifyObjectReset(int32_t id, int32_t ticks) override
    {
        mResets += "object " + std::to_string(id) + " to " + std::to_string(ticks) + "; ";
    }
    int32_t UnidentifiedSlot73(int32_t) override { return mIdleState; }

private:
    struct Entry {
        Entry *next = nullptr, *previous = nullptr;
        ifaces::cTSObject *value = nullptr;
    };
    template <class T> void *Range(std::vector<T *> &items)
    {
        mRange[0] = items.data();
        mRange[1] = items.data() + items.size();
        return mRange;
    }

    uint8_t mUnused[0x1a24 - sizeof(void *)]{};

public:
    SimObject *const *mFirst = nullptr; // +0x1a24, +0x1a28: the objects by id, read by the operand reader
    SimObject *const *mLast = nullptr;

    std::vector<Counted<cTSObjectGroup>> mGroups;
    std::string mResets;    // what NotifyObjectReset was told
    int32_t mIdleState = 1; // 0: the object's idling is over

private:
    Entry mEnd;
    Entry *mList = nullptr;
    std::vector<SimObject *> mById;
    std::vector<ifaces::cTSObject *> mFound;
    std::vector<ifaces::cITSPerson *> mPeople;
    void *mRange[2]{};
};
static_assert(offsetof(SimObjectTable, mFirst) == 0x1a24);
static_assert(offsetof(SimObjectTable, mLast) == 0x1a28);

inline SimObject::SimObject(uint16_t id, SimObjectTable &table, SimSelector &selector, bool person)
    : mTable(&table), mNotifyId(static_cast<int16_t>(id)), mId(id), mIsPerson(person), mSelector(selector),
      mUseCounters(Hold(new cTSRelationshipTable))
{
    mOwnData = mOwnDataWords.data();
    mOwnDataCount = static_cast<int16_t>(mOwnDataWords.size());
    mOwnWords = mOwnWordWords.data();
    mOwnWordCount = static_cast<int16_t>(mOwnWordWords.size());
    mPerson.mObject = this;
}
inline ifaces::ObjectModule *SimObject::GetObjectModule() { return reinterpret_cast<ifaces::ObjectModule *>(mTable); }

// The definitions of the world, by GUID and in order.
class SimDefinitionTable final : public Refusing<ifaces::GscObjectDefTableStub, SimDefinitionTable> {
public:
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void *FindRecord(uint32_t guid) override
    {
        for (const auto &selector : mSelectors)
            if (selector->mGuid == guid) return selector.get();
        return nullptr;
    }
    uint32_t GetSelectorCount() override { return static_cast<uint32_t>(mSelectors.size()); }
    ifaces::cITSObjectSelector *GetSelectorAt(uint32_t index) override { return mSelectors.at(index).get(); }
    uint32_t GetMessageCount() override { return mMessages; }

    std::vector<std::unique_ptr<SimSelector>> mSelectors;
    uint32_t mMessages = 0;
};

// ---- the neighbourhood's Sims ----

class SimNeighbor final : public Refusing<ifaces::cITSNeighborStub, SimNeighbor> {
public:
    SimNeighbor(uint16_t id, SimSelector &selector)
        : mId(id), mSelector(selector), mRelationships(Hold(new cTSRelationshipTable))
    {
    }
    uint16_t GetId() override { return mId; }
    uint32_t GetPersonDataId() override { return mSelector.mGuid; }
    ifaces::NbrPersonData *GetPersonData() override { return reinterpret_cast<ifaces::NbrPersonData *>(&mSelector); }
    ifaces::NbrRelTable *GetRelationshipTable() override
    {
        return mHasRelationships ? reinterpret_cast<ifaces::NbrRelTable *>(
                                       static_cast<cITSRelationshipTable *>(mRelationships.get()))
                                 : nullptr;
    }
    uint16_t GetAttribute(int32_t index) override { return mData[index]; }

    uint16_t mId;
    SimSelector &mSelector;
    std::map<int32_t, uint16_t> mData;
    Counted<cTSRelationshipTable> mRelationships;
    bool mHasRelationships = true;
    bool mRetired = false; // found only when everybody is asked for
};

class SimNeighborManager final : public Refusing<ifaces::cITSNeighborManagerStub, SimNeighborManager> {
public:
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    int16_t NextNeighborId(int16_t after, uint8_t) override
    {
        const auto next = mNeighbors.upper_bound(after);
        return next == mNeighbors.end() ? int16_t{0} : next->first;
    }
    ifaces::cITSNeighbor *GetNeighbor(int32_t id, uint8_t everybody) override
    {
        const auto found = mNeighbors.find(static_cast<int16_t>(id));
        return found == mNeighbors.end() || (found->second->mRetired && !everybody) ? nullptr : found->second.get();
    }
    ifaces::cITSNeighbor *FindNeighborByKey(uint32_t guid) override
    {
        for (const auto &[id, neighbor] : mNeighbors)
            if (neighbor->mSelector.mGuid == guid) return neighbor.get();
        return nullptr;
    }
    uint32_t MarkFamilyChanged(ifaces::cITSNeighbor *neighbor) override
    {
        mChanged += std::to_string(neighbor->GetId()) + " ";
        return 0;
    }

    std::map<int16_t, std::unique_ptr<SimNeighbor>> mNeighbors;
    std::string mChanged; // whom MarkFamilyChanged was told of
};

} // namespace golden
