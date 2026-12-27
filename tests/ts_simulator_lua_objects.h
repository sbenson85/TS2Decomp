#pragma once
// Shared by tests/ts_simulator_lua_objmgr.cpp, tests/ts_simulator_lua_dataaccess.cpp and tests/ts_simulator_lua_cmds.cpp: a lot of
// objects and people, for the scripts of a behaviour tree to work on.
//
// As in ts_simulator_lua_town.h (whose pieces it uses) every object of the game a script function reaches is a fake with a table of the
// slots the functions use, and both sides walk the same lot: the original's functions registered by the original's 0x56e280 and
// 0x56f980, ours by ours, called from the same Lua scripts. What a fake answers depends on what it was asked for; the calls that change
// something are logged. The counts of what is handed out as counted are compared when the interpreter has closed.
#include "ts_simulator_lua_town.h"

#include "audio/cTSAudioCustomPlaylistManager.h"
#include "audio/cTSAudioEvent.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/ServiceGetters.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "simantics/SimAnticsParams.h"
#include "ts/SimulatorLuaObjectManager.h"
#include "ts/cEdithMTObject.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSObject.h"
#include "ts/cTSTradeableRewardsService.h"
#include "world/WorldTileMath.h"

#include <cstddef>
#include <functional>

namespace lualot {

using namespace luasim;
using luatown::Behavior;
using luatown::CountedRef;
using luatown::Fill;
using luatown::InstanceArgument;
using luatown::Junk16;
using luatown::Junk8;
using luatown::On;

struct Object;
struct Person;
struct Selector;

// The fields of an object definition; it takes the ones it has.
struct Definition : FakeObject {
    Definition();
    std::map<uint32_t, int32_t> fields;
};
inline Definition::Definition() : FakeObject(nullptr)
{
    static const SlotTable<8> slots{
        On(4, [](Definition *self, uint32_t field, int32_t *out) -> uint32_t {
            if (!self->fields.count(field)) return Junk8(false);
            *out = self->fields[field];
            return Junk8(true);
        }),
        On(6, [](Definition *self, uint32_t field, int32_t value) { return Log("definition field %x = %d", field, value), Junk8(self->fields.count(field) != 0); })};
    table = slots.slots;
}

struct Selector : FakeObject {
    Selector();
    bool GetText(cRZString &text, cIGZString **out)
    {
        if (text.mString.empty()) return false;
        text.AddRef();
        *out = &text;
        return true;
    }
    uint32_t guid = 0;
    Selector *master = this;
    Definition definition;
    Behavior behavior;
    cRZString name, description;
    std::vector<Object *> objects;
};
inline Selector::Selector() : FakeObject(nullptr)
{
    name.AddRef(); // their own: a text is deleted by its last Release
    description.AddRef();
    static const SlotTable<80> slots{
        On(4, [](Selector *self) { return &self->definition; }), On(18, [](Selector *self) { return &self->behavior; }),
        On(27, [](Selector *self) { return self->master; }), On(28, [](Selector *self) { return self->guid; }),
        On(48, [](Selector *self, cIGZString **out) { return Junk8(self->GetText(self->name, out)); }),
        On(52, [](Selector *self, cIGZString **out) { return Junk8(self->GetText(self->description, out)); })};
    table = slots.slots;
}

// A part of a multi-tile object.
struct Part : FakeObject {
    Part();
    Object *object = nullptr;
    Part *lead = this, *next = nullptr;
};
inline Part::Part() : FakeObject(nullptr)
{
    static const SlotTable<14> slots{CountedRef(1), CountedRef(2), On(6, [](Part *self) { return self->lead; }), On(7, [](Part *self) { return self->next; }),
                                     On(11, [](Part *self) { return self->object; })};
    table = slots.slots;
}

struct Slot : FakeObject {
    Slot();
    int16_t occupant = 0;
};
inline Slot::Slot() : FakeObject(nullptr)
{
    static const SlotTable<12> slots{On(4, [](Slot *self) { return Junk16(self->occupant); })};
    table = slots.slots;
}

// A node of a model. Its cIGZUnknown is a virtual base, found through the table at +4.
struct Node {
    Node();
    void *const *table;
    const int32_t *baseOffsets;
    FakeObject unknown{nullptr};
    nGZSceneGraph::cRigidTransform placement{{1.5f, 2.5f, -3.5f, 0.0f, 0.6f, 0.0f, 0.8f}};
};
inline Node::Node()
{
    static const SlotTable<60> slots{On(54, [](Node *self, nGZSceneGraph::cRigidTransform *out) { return *out = self->placement, out; })};
    static const SlotTable<3> base{CountedRef(1), CountedRef(2)};
    static const int32_t offsets[2] = {0, offsetof(Node, unknown) - offsetof(Node, baseOffsets)};
    table = slots.slots;
    unknown.table = base.slots;
    baseOffsets = offsets;
}

struct Object : FakeObject {
    Object();
    int16_t id = 0;
    uint32_t flags = 0;
    int16_t room = 0, level = 1;
    int32_t kind = 0;
    int32_t position[2] = {}; // y, x in 65536ths of a tile
    int32_t notch = 0;
    std::map<uint32_t, int16_t> data;
    std::vector<int16_t> attributes, semiAttributes;
    std::map<uint32_t, int16_t> temps;
    std::map<int32_t, Slot> slots;
    std::vector<std::optional<TSObjectWordArray>> arrays;
    std::string name;
    uint32_t group = 0;
    std::optional<std::array<uint16_t, 2>> rooms; // those it leads to and from
    Selector *selector = nullptr;
    Person *person = nullptr; // the person it is
    Part *part = nullptr;     // the part of a multi-tile object it is
    bool isAnimated = false, isThere = true, treeAnswer = true;
    Node *model = nullptr;
    Behavior behavior;
};

struct Person : FakeObject {
    Person();
    Object *object = nullptr;
    std::map<uint32_t, int16_t> data;
    std::map<uint32_t, float> motives;
    std::vector<int32_t> rooms;
    uint32_t interactsWith = 0;
};
inline Person::Person() : FakeObject(nullptr)
{
    static const SlotTable<172> slots{
        CountedRef(1), CountedRef(2), On(8, [](Person *self) { return self->object; }),
        On(10, [](Person *self, uint32_t index, uint32_t flag) { return Junk16(int16_t(flag == 1 && self->data.count(index) ? self->data[index] : -77)); }),
        On(11, [](Person *, uint32_t index, uint32_t value, uint32_t flag) { Log("person data %x = %x (%u)", index, value, flag); }),
        On(13, [](Person *self, uint32_t motive) { return self->motives.count(motive) ? self->motives[motive] : 0.25f; }),
        On(14, [](Person *, uint32_t motive, float value) { Log("motive %u = %g", motive, value); }),
        On(137, [](Person *self, uint32_t id) { return Junk8(id == self->interactsWith); }),
        On(150, [](Person *self, ReachableRoomSet *rooms, int32_t start) {
            Log("rooms from %d, %u there", start, unsigned(rooms->size()));
            rooms->insert(self->rooms.begin(), self->rooms.end());
            return Junk8(true);
        })};
    table = slots.slots;
}

inline Object::Object() : FakeObject(nullptr)
{
    static const SlotTable<300> slots{
        On(0, [](Object *self, uint32_t iid, void **out) {
            FakeObject *const face = iid == cITSPerson::kIid ? static_cast<FakeObject *>(self->person) : iid == 0x5a6216f6 ? self->part : nullptr;
            if (!face) return Junk8(false);
            ++face->count;
            *out = face;
            return Junk8(true);
        }),
        CountedRef(1), CountedRef(2), On(12, [](Object *self, uint32_t classId, uint32_t iid, void **out) {
            Log("model %x %x", classId, iid);
            if (!self->model) return Junk8(false);
            ++self->model->unknown.count;
            *out = self->model;
            return Junk8(true);
        }),
        On(13, [](Object *self, uint32_t index) { return Junk16(self->data.count(index) ? self->data[index] : int16_t(-79)); }),
        On(14, [](Object *, uint32_t index, uint32_t value) { Log("object data %x = %x", index, value); }),
        On(15, [](Object *self, uint32_t index) { return Junk16(index < self->attributes.size() ? self->attributes[index] : int16_t(index + 1000)); }),
        On(16, [](Object *, uint32_t index, uint32_t value) { Log("attribute %x = %x", index, value); }),
        On(17, [](Object *self, uint32_t index) { return Junk16(index < self->semiAttributes.size() ? self->semiAttributes[index] : int16_t(index + 2000)); }),
        On(18, [](Object *, uint32_t index, uint32_t value) { Log("semi attribute %x = %x", index, value); }),
        On(19, [](Object *self, uint32_t index) { return Log("temp %x", index), Junk16(self->temps[index]); }),
        On(20, [](Object *, uint32_t index, uint32_t value) { Log("temp %x = %x", index, value); }),
        On(21, [](Object *self) { return Junk16(int16_t(self->attributes.size())); }),
        On(23, [](Object *self) { return Junk16(int16_t(self->semiAttributes.size())); }),
        On(25, [](Object *self, uint32_t mask) { return Junk8((self->flags & mask) != 0); }), On(33, [](Object *self) { return &self->position[0]; }),
        On(36, [](Object *self) { return Junk16(self->level); }), On(41, [](Object *self, float *out) {
            out[0] = float(self->position[1]) / 65536.0f, out[1] = float(self->position[0]) / 65536.0f, out[2] = float(self->level) * 0.5f;
            return out;
        }),
        On(42, [](Object *self, float *out) {
            out[0] = float(self->position[1]) / 65536.0f, out[1] = float(self->position[0]) / 65536.0f, out[2] = float(self->level);
            return out;
        }),
        On(43, [](Object *self) { return self->notch; }), On(47, [](Object *self) { return Junk16(self->id); }), On(57, [](Object *self) { return self->group; }),
        On(61, [](Object *self) { return self->selector; }), On(68, [](Object *self, int32_t index) -> Slot * {
            const auto found = self->slots.find(index);
            return found != self->slots.end() ? &found->second : nullptr;
        }),
        On(88, [](Object *self, uint8_t instance, uint8_t source, uint32_t message) {
            return Log("object %d: tree table %x %x %u", self->id, instance, source, message), Junk8(self->treeAnswer);
        }),
        On(89, [](Object *self) { return &self->behavior; }), On(92, [](Object *self) { return self->name.c_str(); }),
        On(98, [](Object *self) { return self->kind; }), On(121, [](Object *self) { return Junk8(self->isAnimated); }),
        On(128, [](Object *self, Object *other, float level) { return Log("distance %d to %d, level %g", self->id, other->id, level), float(self->id) - float(other->id) * 0.375f; }),
        On(131, [](Object *self) { return Junk16(self->room); }), On(188, [](Object *self) { return Junk8(self->isThere); }),
        On(225, [](Object *self) { return Junk8(self->rooms.has_value()); }), On(229, [](Object *self, uint16_t *first, uint16_t *second) {
            *first = (*self->rooms)[0], *second = (*self->rooms)[1];
            return Junk8(true);
        }),
        On(241, [](Object *self, FakeObject *owner, uint32_t stackObject, const char *name, const uint16_t *args, uint32_t result, uint32_t flag, uint8_t keepTemps) {
            Log("object %d: run '%s' with %x (%x %x %x %x %x %x %x %x), %u %u %u, a tree of %s", self->id, name, stackObject, args[0], args[1], args[2], args[3], args[4],
                args[5], args[6], args[7], result, flag, keepTemps, owner == &self->behavior ? "its own" : "another's");
            return Junk8(self->treeAnswer);
        }),
        On(265, [](Object *self, int16_t index) -> TSObjectWordArray * {
            Log("array %d", index);
            auto &array = self->arrays.at(size_t(index));
            return array ? &*array : nullptr;
        }),
        On(266, [](Object *self) { return Junk16(int16_t(self->arrays.size())); })};
    table = slots.slots;
}

// What a neighbour thinks of the others.
struct Relationships : FakeObject {
    Relationships();
    std::map<uint32_t, std::vector<int32_t>> rows;
    uint32_t limit = 1000; // how long it lets a row grow
    uint32_t refused = 1000; // the index it sets no value at
};
inline Relationships::Relationships() : FakeObject(nullptr)
{
    static const SlotTable<20> slots{
        On(5, [](Relationships *self, uint32_t person) { return self->rows.count(person) ? uint32_t(self->rows[person].size()) : 0u; }),
        On(6, [](Relationships *self, uint32_t owner, uint32_t person, uint32_t count) {
            Log("relationship of %x to %x: %u values", owner, person, count);
            self->rows[person].resize((std::min)(count, self->limit), 5);
            return Junk8(true);
        }),
        On(9, [](Relationships *self, uint32_t person, uint32_t index) { return self->rows.at(person).at(index); }),
        On(10, [](Relationships *self, uint32_t person, uint32_t index, uint32_t value) {
            Log("relationship to %x: value %x = %x", person, index, value);
            if (index == self->refused) return Junk8(false);
            std::vector<int32_t> &row = self->rows[person];
            if (index < row.size()) row[index] = int32_t(value);
            return Junk8(true);
        })};
    table = slots.slots;
}

struct Neighbor : FakeObject {
    Neighbor();
    int16_t id = 0;
    uint32_t handle = 0;
    std::map<uint32_t, int16_t> data;
    std::optional<Relationships> relationships{std::in_place};
};
inline Neighbor::Neighbor() : FakeObject(nullptr)
{
    static const SlotTable<60> slots{
        On(12, [](Neighbor *self) { return self->relationships ? &*self->relationships : nullptr; }), On(15, [](Neighbor *self) { return self->handle; }),
        On(16, [](Neighbor *self, int32_t index) { return Junk16(int16_t(self->data.count(index) ? self->data[index] : -78)); }),
        On(17, [](Neighbor *, int32_t index, uint16_t value) { Log("neighbor data %x = %x", index, value); })};
    table = slots.slots;
}

// The frame of the tree that runs the script.
struct Frame : FakeObject {
    Frame();
    int16_t stackObject = -11, running = -12, runningOn = -13;
    Behavior behavior;
    std::vector<int16_t> arguments, locals;
};
inline Frame::Frame() : FakeObject(nullptr)
{
    static const SlotTable<43> slots{
        CountedRef(1), CountedRef(2), On(3, [](Frame *self) { return Junk16(self->running); }), On(5, [](Frame *self) { return Junk16(self->runningOn); }),
        On(12, [](Frame *self) { return Junk16(self->stackObject); }), On(20, [](Frame *self) { return &self->behavior; }),
        On(26, [](Frame *self) { return 0x5a5a5a00u | uint32_t(self->arguments.size()); }),
        On(30, [](Frame *self, int32_t index) { return Junk16(self->arguments.at(size_t(index))); }),
        On(31, [](Frame *self, int32_t index) { return Junk16(self->locals.at(size_t(index))); }),
        On(32, [](Frame *, int32_t index, uint32_t value) { Log("argument %x = %x", index, value); }),
        On(34, [](Frame *, uint32_t index, uint32_t value) { Log("local %x = %x", index, value); })};
    table = slots.slots;
}

// What of a sound event is not compared: the original makes a person's place from words it never set (ts_simulator_lua_dataaccess.cpp).
inline bool gComparesPosition = true, gComparesDirection = true;

// The event a sound is played by, with its two message faces.
struct SoundEvent : FakeObject {
    SoundEvent();
    struct Face : FakeObject {
        Face();
    } message;
};
inline SoundEvent::Face::Face() : FakeObject(nullptr)
{
    static const SlotTable<40> slots{CountedRef(1), CountedRef(2), On(5, [](Face *, uint32_t type) { Log("message type %x", type); }),
                                     On(33, [](Face *, Object *object) { Log("event object %d", object->id); })};
    table = slots.slots;
}
inline SoundEvent::SoundEvent() : FakeObject(nullptr)
{
    static const SlotTable<40> slots{
        On(0, [](SoundEvent *self, uint32_t iid, void **out) {
            Log("event.QueryInterface(%x)", iid);
            if (iid != 0xa52294b4) return Junk8(false);
            ++self->message.count;
            *out = &self->message;
            return Junk8(true);
        }),
        CountedRef(1), CountedRef(2), On(5, [](SoundEvent *, uint32_t id) { return Log("event id %x", id), id; }),
        On(6, [](SoundEvent *self) { return &self->message; }), On(12, [](SoundEvent *, uint32_t key, uint32_t value) { Log("event %x = %x", key, value); }),
        On(15, [](SoundEvent *, uint32_t key, int32_t value) { Log("event %x = %d", key, value); }),
        On(18, [](SoundEvent *, uint32_t key, const float *value) {
            const bool isCompared = key == 0xabcb73f3 ? gComparesPosition : gComparesDirection;
            if (isCompared)
                Log("event %x = %g %g %g", key, value[0], value[1], value[2]);
            else
                Log("event %x is a vector", key);
        }),
        On(21, [](SoundEvent *, uint32_t key, const cIGZString *text) { Log("event %x = '%s'", key, text->ToChar()); })};
    table = slots.slots;
}

// The class objects of the fixture, and the sound event.
struct LotCom : Com {
    SoundEvent *event = nullptr;
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        if (classId != 0xcbc79579) return Com::GetClassObject(classId, iid, out);
        Log("com.GetClassObject(%x, %x)", classId, iid);
        if (!event) return Junk8(false);
        ++event->count;
        *out = event;
        return Junk8(true);
    }
};

class Lot {
public:
    explicit Lot(World &world);
    ~Lot();
    Lot(const Lot &) = delete;
    Lot &operator=(const Lot &) = delete;

    Object &AddObject(int16_t id);
    Person &AddPerson(int16_t objectId);
    Neighbor &AddNeighbor(int16_t id, uint32_t handle = 0);
    Selector &AddSelector(uint32_t guid);
    void AddSelectorGap() { mSelectors.push_back(nullptr); } // in the list of them
    // The counts of everything counted that is not back at 0.
    void LogHeld() const;

    // Who runs the scripts.
    Object *running = nullptr;
    Frame frame;
    bool hasFrame = true;
    XPrimParam param;
    bool hasParam = true;
    int32_t localCount = 0;
    std::array<uint16_t, 3> operands{};

    std::vector<uint32_t> neighborIds;             // what a list of neighbours has
    std::map<int32_t, int16_t> simulatorGlobals;
    bool hasNeighbors = true, hasWalls = true;
    std::function<bool(const float *, const float *)> wallBetween;
    bool isWeighing = true;                        // an interaction is being weighed
    bool hasRewards = true;
    std::vector<uint32_t> rewardMasks;             // of each reward
    bool hasMusic = true, hasStations = true;
    std::vector<std::string> stations;
    bool hasSound = true, hasRootJoint = true;
    LotCom com;
    SoundEvent event;
    Node rootJoint;

private:
    struct View : FakeObject {
        explicit View(Lot &lot) : FakeObject(nullptr), lot(lot) {}
        Lot &lot;
    };
    struct Reward : FakeObject {
        Reward();
    };
    template <class T> static T *Find(const std::map<int64_t, std::unique_ptr<T>> &in, int64_t id)
    {
        const auto found = in.find(id);
        return found != in.end() ? found->second.get() : nullptr;
    }
    struct Cell {
        Cell(difftest::Context &ctx, uint32_t rva, void *value) : at(ctx.image.At<void *>(rva)), saved(*at) { *at = value; }
        ~Cell() { *at = saved; }
        void **at;
        void *saved;
    };
    static nGZSceneGraph::cITransformNode *__cdecl StandFindNode(const char *name, nGZSceneGraph::cICompositionTreeNode *node, int32_t skipFlag);

    Com *mSavedCom;
    View mGlobals{*this}, mSimulator{*this}, mNeighbors{*this}, mDefinitions{*this}, mObjects{*this}, mWorldDB{*this}, mPartitions{*this}, mWalls{*this},
        mSimSystem{*this}, mTreeTableEntry{*this}, mRewards{*this}, mFramework{*this}, mMusic{*this}, mStations{*this}, mServer{*this};
    std::map<int64_t, std::unique_ptr<Object>> mObjectById;
    std::vector<Object *> mAllObjects;
    std::map<int64_t, std::unique_ptr<Person>> mPersonById;
    std::vector<Person *> mPersons;
    std::map<int64_t, std::unique_ptr<Neighbor>> mNeighborById;
    std::map<int64_t, std::unique_ptr<Selector>> mSelectorByGuid;
    std::vector<Selector *> mSelectors;
    Reward mReward;
    std::vector<std::unique_ptr<cRZString>> mStationNames;
    std::vector<std::unique_ptr<CustomPlaylist>> mPlaylists;
    std::vector<CustomPlaylist *> mPlaylistList;
    std::vector<std::unique_ptr<Cell>> mCells;
    static float *__cdecl StandPosition(float *out, const int32_t *fixed, int32_t level);
    shape::StandIn mPosition{0x7dcc00, &worldmath::FixedToPosition, &StandPosition}; // it asks the world for the height of the ground
    shape::StandIn mFindNode{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFindNode};
};
inline Lot *gLot = nullptr;

inline Lot::Reward::Reward() : FakeObject(nullptr)
{
    static const SlotTable<8> slots{CountedRef(1), CountedRef(2)};
    table = slots.slots;
}

inline nGZSceneGraph::cITransformNode *__cdecl Lot::StandFindNode(const char *name, nGZSceneGraph::cICompositionTreeNode *node, int32_t skipFlag)
{
    Log("find node %s of the model %d, flag %d", name, reinterpret_cast<Node *>(node) != &gLot->rootJoint, skipFlag);
    return gLot->hasRootJoint ? reinterpret_cast<nGZSceneGraph::cITransformNode *>(&gLot->rootJoint) : nullptr;
}

inline float *__cdecl Lot::StandPosition(float *out, const int32_t *fixed, int32_t level)
{
    out[0] = float(fixed[1]) / 65536.0f, out[1] = float(fixed[0]) / 65536.0f, out[2] = float(level) * 3.0f + 0.5f;
    return out;
}

inline Lot::Lot(World &world) : mSavedCom(gCom)
{
    static const SlotTable<40> globals{
        On(3, [](View *self) { return &self->lot.mSimulator; }), On(10, [](View *self) { return self->lot.hasNeighbors ? &self->lot.mNeighbors : nullptr; }),
        On(24, [](View *self) { return &self->lot.mDefinitions; }), On(26, [](View *self) { return &self->lot.mObjects; })};
    static const SlotTable<60> simulator{
        On(15, [](View *self, int32_t index) { return Junk16(self->lot.simulatorGlobals.count(index) ? self->lot.simulatorGlobals[index] : int16_t(-76)); }),
        On(16, [](View *, int16_t index, int16_t value) { Log("global %x = %x", index, value); })};
    static const SlotTable<30> neighbors{
        On(14, [](View *, int16_t id, int16_t query, uint32_t *out) { return Log("query %d of neighbor %d, %d", query, id, out == nullptr), Junk16(int16_t(id * 100 - query)); }),
        On(16, [](View *self, int32_t id, uint8_t includeAll) { return Log("neighbor %d (%u)", id, includeAll), Find(self->lot.mNeighborById, id); }),
        On(18, [](View *self, NeighborIdVector *out, uint32_t mask, uint8_t includeAll) {
            Log("neighbors of %x (%u), %u there", mask, includeAll, unsigned(out->size()));
            for (const uint32_t id : self->lot.neighborIds) out->push_back(id);
        }),
        On(19, [](View *, Neighbor *neighbor) { return Log("family of %d changed", neighbor->id), 0u; })};
    static const SlotTable<30> definitions{
        On(10, [](View *self) { return uint32_t(self->lot.mSelectors.size()); }), On(13, [](View *self, uint32_t index) { return self->lot.mSelectors.at(index); }),
        On(14, [](View *self, uint32_t guid) { return Find(self->lot.mSelectorByGuid, guid); })};
    static const SlotTable<60> objects{
        On(16, [](View *, Selector *selector, uint32_t a, uint32_t b, uint32_t c) {
            Log("create %x (%u %u %u)", selector ? selector->guid : 0, a, b, c);
            return Junk16(selector ? int16_t(selector->guid) : int16_t(0));
        }),
        On(17, [](View *, uint32_t id) { Log("delete %x", id); }), On(29, [](View *self, int32_t id) { return Find(self->lot.mObjectById, id); }),
        On(30, [](View *self, int32_t id) {
            Object *const object = Find(self->lot.mObjectById, id);
            return object && !(object->flags & 0x10000) ? object : nullptr;
        }),
        On(33, [](View *self) { return &self->lot.mAllObjects; }), On(34, [](View *, Selector *selector) { return &selector->objects; }),
        On(43, [](View *self, uint32_t handle) { return Find(self->lot.mPersonById, handle); }), On(45, [](View *self) { return &self->lot.mPersons; })};
    static const SlotTable<40> worldDB{On(39, [](View *self) { return &self->lot.mPartitions; })};
    static const SlotTable<100> partitions{
        On(40, [](View *self, int32_t kind) { return Log("walls of kind %d", kind), self->lot.hasWalls ? &self->lot.mWalls : nullptr; }),
        On(80, [](View *, const float *at, int32_t kind, bool exact) {
            Log("room at %g %g %g, kind %d, exact %d", at[0], at[1], at[2], kind, exact);
            return Junk16(int16_t(at[0] * 10));
        })};
    static const SlotTable<30> walls{On(19, [](View *self, const float *a, const float *b, float *segment, float *hit, float *normal) {
        Log("walls from %g %g %g to %g %g %g, %d", a[0], a[1], a[2], b[0], b[1], b[2], !segment && !hit && !normal);
        return Junk8(self->lot.wallBetween && self->lot.wallBetween(a, b));
    })};
    static const SlotTable<90> simSystem{On(29, [](View *, const cIGZString *text) { return Log("error text '%s'", text->ToChar()), static_cast<void *>(nullptr); }),
                                         On(63, [](View *self) { return self->lot.isWeighing ? &self->lot.mTreeTableEntry : nullptr; })};
    static const SlotTable<80> treeTableEntry{
        On(64, [](View *, Person *person, float factor, uint32_t motive) { Log("ads of %d by %g, motive %d", person->object->id, factor, int(motive)); })};
    static const SlotTable<20> rewards{
        CountedRef(1), CountedRef(2), On(3, [](View *self, TradeableRewardList *out, uint32_t mask) {
            Log("rewards %x, %u there", mask, unsigned(out->size()));
            for (const uint32_t bits : self->lot.rewardMasks)
                if (bits & mask) out->emplace_back(self->lot.mReward.As<cITSTradeableRewardInfo>());
            return uint32_t(out->size()) + 100;
        }),
        On(6, [](View *) { return Log("unlock a reward"), 0x80001234; })};
    static const SlotTable<30> framework{On(5, [](View *self, uint32_t service, uint32_t iid, void **out) {
        Log("service %x %x, %d", service, iid, *out == nullptr);
        View *const found = service == 0x4bb90be0 && self->lot.hasMusic ? &self->lot.mMusic : service == 0x51817c0d && self->lot.hasRewards ? &self->lot.mRewards : nullptr;
        if (!found) return Junk8(false);
        ++found->count;
        *out = found;
        return Junk8(true);
    })};
    static const SlotTable<40> music{CountedRef(1), CountedRef(2), On(21, [](View *self) { return self->lot.hasStations ? &self->lot.mStations : nullptr; })};
    static const SlotTable<10> stationManager{On(5, [](View *self) {
        Lot &lot = self->lot;
        const difftest::NotCounted quiet;
        lot.mPlaylistList.clear();
        for (const std::string &station : lot.stations) {
            cRZString &name = *lot.mStationNames.emplace_back(std::make_unique<cRZString>(station));
            name.AddRef(); // its own
            CustomPlaylist &playlist = *lot.mPlaylists.emplace_back(std::make_unique<CustomPlaylist>());
            playlist.name = &name;
            lot.mPlaylistList.push_back(&playlist);
        }
        return &lot.mPlaylistList;
    })};
    static const SlotTable<10> server{On(3, [](View *self, FakeObject *message) { return Log("send the event %d", message == &self->lot.event.message), Junk8(true); })};
    mGlobals.table = globals.slots;
    mSimulator.table = simulator.slots;
    mNeighbors.table = neighbors.slots;
    mDefinitions.table = definitions.slots;
    mObjects.table = objects.slots;
    mWorldDB.table = worldDB.slots;
    mPartitions.table = partitions.slots;
    mWalls.table = walls.slots;
    mSimSystem.table = simSystem.slots;
    mTreeTableEntry.table = treeTableEntry.slots;
    mRewards.table = rewards.slots;
    mFramework.table = framework.slots;
    mMusic.table = music.slots;
    mStations.table = stationManager.slots;
    mServer.table = server.slots;
    const std::pair<uint32_t, void *> cells[] = {
        {0x10cc288, &mGlobals},   // TSGlobals
        {0x10cc290, &mSimSystem}, // GetCachedSingletonC
        {0x10cc45c, &mWorldDB},   // worldsvc::CachedWorldDB
        {0x10c9378, &mFramework}, // RZFramework
        {0x10faf90, nullptr},     // the tradeable rewards service: asks the framework
        {0x10f51b4, &mServer},    // GetCachedSoundProbe: only whether there is one matters
        {0x10f519c, &mServer},    // GetCachedMessageServer
    };
    for (const auto &[rva, value] : cells) mCells.push_back(std::make_unique<Cell>(world.ctx, rva, value));
    com.event = &event;
    gCom = &com;
    gLot = this;
}
inline Lot::~Lot()
{
    gCom = mSavedCom;
    gLot = nullptr;
}

inline Object &Lot::AddObject(int16_t id)
{
    auto &object = mObjectById[id] = std::make_unique<Object>();
    object->id = id;
    object->data[0x38] = 0;
    mAllObjects.push_back(nullptr); // the table has gaps
    mAllObjects.push_back(object.get());
    return *object;
}
inline Person &Lot::AddPerson(int16_t objectId)
{
    Object &object = AddObject(objectId);
    auto &person = mPersonById[objectId] = std::make_unique<Person>();
    person->object = &object;
    object.person = person.get();
    object.kind = 2;
    mPersons.push_back(nullptr);
    mPersons.push_back(person.get());
    return *person;
}
inline Neighbor &Lot::AddNeighbor(int16_t id, uint32_t handle)
{
    auto &neighbor = mNeighborById[id] = std::make_unique<Neighbor>();
    neighbor->id = id;
    neighbor->handle = handle;
    return *neighbor;
}
inline Selector &Lot::AddSelector(uint32_t guid)
{
    auto &selector = mSelectorByGuid[guid] = std::make_unique<Selector>();
    selector->guid = guid;
    mSelectors.push_back(selector.get());
    return *selector;
}
inline void Lot::LogHeld() const
{
    const difftest::NotCounted quiet;
    const auto check = [](const char *what, int64_t id, int count) {
        if (count != 0) Log("%s %d is held %d times", what, int(id), count);
    };
    for (const auto &[id, object] : mObjectById) {
        check("object", id, object->count);
        if (object->part) check("part", id, object->part->count);
        if (object->model) check("model", id, object->model->unknown.count);
    }
    for (const auto &[id, person] : mPersonById) check("person", id, person->count);
    for (const auto &[guid, selector] : mSelectorByGuid) {
        check("name", guid, int(selector->name.mRefCount) - 1);
        check("description", guid, int(selector->description.mRefCount) - 1);
        check("constants", guid, selector->behavior.constants.count);
    }
    check("constants of the frame", 0, frame.behavior.constants.count);
    check("frame", 0, frame.count);
    check("reward", 0, mReward.count);
    check("rewards", 0, mRewards.count);
    check("music", 0, mMusic.count);
    check("event", 0, event.count);
    check("message", 0, event.message.count);
}

inline const vtpair::Entry kPairs[] = {
    {"cTSLuaObjectManager", nTSSimulatorLua::cTSLuaObjectManager::kOriginalVTable, &luatown::OwnTable<nTSSimulatorLua::cTSLuaObjectManager>},
};
inline const vtpair::Registrar kRegistrar{kPairs, std::size(kPairs)};

// describe(instance): its words, and what its slots do that no script calls.
inline int __cdecl DescribeManager(lua_State *state)
{
    nTSLua::cTSLuaObject *const object = InstanceArgument(state);
    LogWords(object, 8, {nTSSimulatorLua::cTSLuaObjectManager::kOriginalVTable});
    object->UnidentifiedSlot8(nullptr);
    Log("texts '%s' '%s'", object->UnidentifiedText(), object->UnidentifiedSlot10());
    Log("Init %d, Shutdown %d, described by %d", object->Init(state), object->Shutdown(state), object->PushDescription(state));
    return 1;
}

// An interpreter with the simulator's library and commands, whose main thread has the context of a script that the lot's frame and
// object run.
class ScriptRunner {
public:
    explicit ScriptRunner(Lot &lot) : mLot(lot)
    {
        using RegisterFn = bool(__cdecl *)(cIGZLua5Thread *);
        mLua.emplace();
        const size_t before = gLog.size();
        OfSide<RegisterFn>(0x56e280, &nTSSimulatorLua::RegisterSimulatorLibrary)(mLua->main);
        OfSide<RegisterFn>(0x56f980, &nTSSimulatorLua::RegisterLuaCommands)(mLua->main);
        // Narrowed as in ts_simulator_lua_town.h: how often making a library sets the interpreter's precision.
        DropPrecision(before);
        mLua->main->Register(&DescribeManager, "describe");
        mLua->main->SetUserData(&mContext);
        if (lot.running) mContext.object = lot.running->As<cITSObject>();
        if (lot.hasFrame) mContext.frame = lot.frame.As<cITSTreeStackElem>();
        mContext.param = lot.hasParam ? &lot.param : nullptr;
        mContext.localCount = uint32_t(lot.localCount);
        mContext.arguments = lot.operands;
        Run("function show(t) for k = 0, 128 do if t[k] ~= nil then log(k, t[k]) end end log(t[-1]) end");
        Run("m = ObjectManager.new()");
    }
    ~ScriptRunner()
    {
        mLua.reset(); // collects the instances
        mContext.object = nullptr;
        mContext.frame = nullptr;
        mLot.LogHeld();
    }
    // Runs a script; what it raised is logged, with its code.
    void Run(const char *script)
    {
        Log("> %s", script);
        mLua->Run(script);
        if (mContext.errorCode != 0) Log("code %x", mContext.errorCode);
        mContext.errorCode = 0;
    }
    // Runs a script without comparing how often it sets the interpreter's precision.
    void RunAnyPrecision(const char *script)
    {
        const size_t before = gLog.size();
        Run(script);
        DropPrecision(before);
    }
    void LogAnswer()
    {
        Log("answer %d, cacheable %d, temps %x", mContext.answer, mContext.cacheable, mContext.cachedTemps);
    }

private:
    static void DropPrecision(size_t from)
    {
        const difftest::NotCounted quiet;
        gLog.erase(std::remove_if(gLog.begin() + from, gLog.end(), [](const std::string &line) { return line.rfind("precision ", 0) == 0; }), gLog.end());
    }

    Lot &mLot;
    nTSSimulatorLua::ScriptContext mContext;
    std::optional<Interpreter> mLua;
};

// Runs `scenario(world)` on ours alone, for what the original does not survive, and looks for the lines, in this order, in its log.
template <class Scenario> void ExpectOfOurs(World &world, const char *label, std::initializer_list<const char *> lines, Scenario &&scenario)
{
    world.ctx.Mark(label);
    world.Begin(Side::Ours);
    scenario(world);
    const difftest::NotCounted quiet;
    ++world.ctx.cases;
    size_t at = 0;
    for (const char *const line : lines) {
        while (at < gLog.size() && gLog[at] != line) ++at;
        if (at++ >= gLog.size()) return world.ctx.Fail("%s: no line '%s' of ours", label, line);
    }
}

} // namespace lualot
