#pragma once
// Shared by tests/ts_simulator_lua_{people,neighborhood,data,utilities,business,inventory}.cpp: a small neighbourhood for scripts to work on.
//
// Every object of the game a script function reaches is a fake with a table of the slots the functions use (any other slot ends the
// run). Both sides walk the same kind of town: the original's functions registered by the original's 0x56e280 and ours by ours, each
// called from the same Lua scripts. What a fake answers depends on what it was asked for, so a wrong argument shows in the script's
// result; only the calls that change something are logged. Objects handed out as counted are counted, and the counts are compared
// when the interpreter has closed.
#include "ts_lua_fixture.h"
#include "ts_lua_scripts.h"
#include "ts_string_fake.h"

#include "game/game.h"
#include "gz/cIGZString.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/SimulatorLuaBusiness.h"
#include "ts/SimulatorLuaData.h"
#include "ts/SimulatorLuaInventory.h"
#include "ts/SimulatorLuaNeighborhood.h"
#include "ts/SimulatorLuaPeople.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSPersistContext.h"
#include "ts/cTSInventory.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimulatorLuaCommands.h"
#include "ts/cTSSimulatorLuaScriptParser.h"
#include "world/WorldTileMath.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace luatown {

using namespace luasim;

// The code of a slot written as a captureless lambda whose first parameter is the object: the slot's __thiscall as a __fastcall
// function with an unused edx.
template <class Lambda, class R, class Self, class... Args> struct SlotThunk {
    static R __fastcall Call(Self *self, void *, Args... args)
    {
        return Lambda{}(self, args...);
    }
};
template <class Lambda, class R, class Self, class... Args> void *CodeOfLambda(R (Lambda::*)(Self *, Args...) const)
{
    return shape::CodeOf(&SlotThunk<Lambda, R, Self, Args...>::Call);
}
template <class Lambda> std::pair<unsigned, void *> On(unsigned slot, Lambda) { return {slot, CodeOfLambda(&Lambda::operator())}; }
inline std::pair<unsigned, void *> CountedRef(unsigned slot)
{
    return {slot, slot == 1 ? shape::CodeOf(&FakeAddRef) : shape::CodeOf(&FakeRelease)};
}

inline const char *Text(const void *string) { return static_cast<const cIGZString *>(string)->ToChar(); }
inline void Fill(void *string, const std::string &text) { static_cast<cIGZString *>(string)->FromChar(text.c_str()); }
// A narrow answer comes in a register whose upper half is anything.
inline uint32_t Junk16(int16_t value) { return 0x5a5a0000u | static_cast<uint16_t>(value); }
inline uint32_t Junk8(bool value) { return 0x5a5a5a00u | uint32_t(value); }

struct Definition : FakeObject {
    Definition();
    std::map<uint32_t, int32_t> fields;
};
inline Definition::Definition() : FakeObject(nullptr)
{
    static const SlotTable<8> slots{CountedRef(1), CountedRef(2),
                                    On(3, [](Definition *self, uint32_t field) -> int32_t { return self->fields.count(field) ? self->fields[field] : 0; }),
                                    On(4, [](Definition *self, uint32_t field, int32_t *out) -> uint32_t {
                                        if (!self->fields.count(field)) return Junk8(false);
                                        *out = self->fields[field];
                                        return Junk8(true);
                                    })};
    table = slots.slots;
}

// The texts of a character.
struct Catalog : FakeObject {
    Catalog();
    cRZString texts[3]; // name, family name, description
    bool has[3] = {true, true, true};
    bool takes[3] = {true, true, true};
    bool Get(int which, cIGZString **out)
    {
        if (!has[which]) return false;
        texts[which].AddRef();
        *out = &texts[which];
        return true;
    }
    bool Set(int which, const cIGZString *text)
    {
        Log("catalog text %d = '%s'", which, text->ToChar());
        return takes[which];
    }
};
inline Catalog::Catalog() : FakeObject(nullptr)
{
    for (cRZString &text : texts) text.AddRef(); // its own: a text is deleted by its last Release
    static const SlotTable<20> slots{
        On(4, [](Catalog *, void *file, uint32_t id) -> int32_t { return Log("catalog.Save(%x, %x)", uint32_t(uintptr_t(file)), id), 0; }),
        On(6, [](Catalog *self, cIGZString **out) { return Junk8(self->Get(0, out)); }),
        On(8, [](Catalog *self, cIGZString **out) { return Junk8(self->Get(1, out)); }),
        On(10, [](Catalog *self, cIGZString **out) { return Junk8(self->Get(2, out)); }),
        On(11, [](Catalog *self, const cIGZString *text) { return Junk8(self->Set(0, text)); }),
        On(12, [](Catalog *self, const cIGZString *text) { return Junk8(self->Set(1, text)); }),
        On(13, [](Catalog *self, const cIGZString *text) { return Junk8(self->Set(2, text)); })};
    table = slots.slots;
}

// A table of constants, and the behaviour part of an object's definition that has it.
struct Constants : FakeObject {
    Constants();
    std::vector<int16_t> values;
};
inline Constants::Constants() : FakeObject(nullptr)
{
    static const SlotTable<20> slots{CountedRef(1), CountedRef(2), On(9, [](Constants *self) { return int32_t(self->values.size()); }),
                                     On(11, [](Constants *self, uint32_t index) { return Junk16(self->values.at(index)); })};
    table = slots.slots;
}
struct Behavior : FakeObject {
    Behavior();
    Constants constants;
    uint32_t resource = 0; // the one it has
};
inline Behavior::Behavior() : FakeObject(nullptr)
{
    static const SlotTable<40> slots{On(29, [](Behavior *self, uint32_t resource, uint32_t iid, void **out) {
        if (resource != self->resource || iid != 0x5b267c89) return Junk8(false);
        ++self->constants.count;
        *out = &self->constants;
        return Junk8(true);
    })};
    table = slots.slots;
}

struct Selector : FakeObject {
    Selector();
    std::string name = "resource name";
    uint32_t guid = 0;
    uint32_t group = 0; // of its resources
    bool isUsers = true;
    bool hasDefinition = true;
    Definition definition;
    Catalog catalog;
    Behavior behavior;
};
inline Selector::Selector() : FakeObject(nullptr)
{
    static const SlotTable<80> slots{
        CountedRef(1), CountedRef(2), On(4, [](Selector *self) { return self->hasDefinition ? &self->definition : nullptr; }),
        On(8, [](Selector *self) { return self->name.c_str(); }),
        On(9, [](Selector *, const char *text) { Log("selector name = '%s'", text); }),
        On(18, [](Selector *self) { return &self->behavior; }),
        On(24, [](Selector *self, void *out) { Fill(out, "file of " + self->name); }),
        On(27, [](Selector *self) { return self; }), On(28, [](Selector *self) { return self->guid; }),
        On(54, [](Selector *self) { return &self->catalog; }),
        On(65, [](Selector *self) { return Junk8(self->isUsers); }), On(66, [](Selector *self) { return self->group; }),
        On(67, [](Selector *) { return uint32_t(0xf11e); })};
    table = slots.slots;
}

struct Person;

struct Object : FakeObject {
    Object();
    int16_t id = 0;
    uint32_t flags = 0;
    int16_t room = 0;
    std::map<uint32_t, int16_t> attributes;
    std::vector<int16_t> ownerWords;
    Selector selector;
    Person *person = nullptr; // the person it is
    std::string name = "an object";
    cITSDataTables *tables = nullptr;
};

struct TreeTableEntry : FakeObject {
    TreeTableEntry();
    uint32_t motive = 0, stage = 0; // what it advertises to whom
};
inline TreeTableEntry::TreeTableEntry() : FakeObject(nullptr)
{
    static const SlotTable<60> slots{
        On(56, [](TreeTableEntry *self, uint32_t motive, uint32_t stage) { return Junk8(motive == self->motive && stage == self->stage); })};
    table = slots.slots;
}

struct Interaction : FakeObject {
    Interaction();
    int32_t index = 0;
    uint32_t serial = 0;
    Object *object = nullptr;
    TreeTableEntry entry;
};
inline Interaction::Interaction() : FakeObject(nullptr)
{
    static const SlotTable<40> slots{On(16, [](Interaction *self) { return self->object; }), On(18, [](Interaction *self) { return self->index; }),
                                     On(24, [](Interaction *self) { return &self->entry; }), On(30, [](Interaction *self) { return self->serial; })};
    table = slots.slots;
}

struct Person : FakeObject {
    Person();
    Object *object = nullptr;
    std::map<uint32_t, int16_t> data;
    std::map<uint32_t, float> motives;
    int16_t row = 0;
    int16_t friends = 0;
    std::vector<Interaction *> pending, actions;
    uint32_t cancellable = 0; // the serial of the interaction it lets go of
    std::vector<int32_t> rooms;
    bool walks = true;
    static Interaction *At(const std::vector<Interaction *> &queue, uint32_t index) { return index < queue.size() ? queue[index] : nullptr; }
};
inline Person::Person() : FakeObject(nullptr)
{
    static const SlotTable<172> slots{
        CountedRef(1), CountedRef(2), On(8, [](Person *self) { return self->object; }),
        On(10, [](Person *self, uint32_t index, uint32_t flag) { return Junk16(int16_t(flag == 1 && self->data.count(index) ? self->data[index] : -77)); }),
        On(11, [](Person *, uint32_t index, uint16_t value, uint32_t flag) { Log("person data %x = %x (%u)", index, value, flag); }),
        On(13, [](Person *self, uint32_t motive) { return self->motives.count(motive) ? self->motives[motive] : 0.25f; }),
        On(14, [](Person *, uint32_t motive, float value) { Log("motive %u = %g", motive, value); }), On(19, [](Person *) { return 0x13u; }),
        On(57, [](Person *self) { return Junk16(self->row); }), On(63, [](Person *self) { return Junk16(self->friends); }),
        On(123, [](Person *self, uint32_t serial) { return Log("cancel %x", serial), Junk8(serial == self->cancellable); }),
        On(126, [](Person *self) { return Junk16(int16_t(self->pending.size())); }), On(127, [](Person *self) { return Junk16(int16_t(self->actions.size())); }),
        On(129, [](Person *self, uint32_t index) { return Log("pending %u", index), At(self->pending, index); }),
        On(130, [](Person *self, uint32_t index) { return Log("action %u", index), At(self->actions, index); }),
        On(150, [](Person *self, ReachableRoomSet *rooms, int32_t start) {
            Log("rooms from %d, %u there", start, unsigned(rooms->size()));
            rooms->insert(self->rooms.begin(), self->rooms.end());
            return Junk8(self->walks);
        }),
        On(167, [](Person *, uint32_t bit) { Log("extra bit %d", int(bit)); })};
    table = slots.slots;
}

inline Object::Object() : FakeObject(nullptr)
{
    static const SlotTable<310> slots{
        On(0, [](Object *self, uint32_t iid, void **out) {
            if (iid != cITSPerson::kIid || !self->person) return Junk8(false);
            ++self->person->count;
            *out = self->person;
            return Junk8(true);
        }),
        CountedRef(1), CountedRef(2), On(13, [](Object *self, uint32_t index) { return Junk16(self->attributes[index]); }),
        On(15, [](Object *self, uint32_t index) { return Junk16(int16_t(index < self->ownerWords.size() ? self->ownerWords[index] : -1)); }),
        On(21, [](Object *self) { return Junk16(int16_t(self->ownerWords.size())); }),
        On(25, [](Object *self, uint32_t mask) { return Junk8((self->flags & mask) != 0); }), On(47, [](Object *self) { return Junk16(self->id); }),
        On(61, [](Object *self) { return &self->selector; }), On(92, [](Object *self) { return self->name.c_str(); }),
        On(131, [](Object *self) { return Junk16(self->room); }),
        On(188, [](Object *) { return Junk8(true); }), // (nothing is left to do when an inventory lets go of it)
        On(307, [](Object *self) { return self->tables; })};
    table = slots.slots;
}

struct Neighbor : FakeObject {
    Neighbor();
    int16_t id = 0;
    uint32_t guid = 0;
    bool isUnborn = false; // slot 34 (HasKindInfo11), as far as a family's list of members cares
    std::map<uint32_t, int16_t> attributes;
    Selector character;
    cITSDataTables *tables = nullptr; // made when they are asked for
};
inline Neighbor::Neighbor() : FakeObject(nullptr)
{
    static const SlotTable<60> slots{
        CountedRef(1), CountedRef(2), On(8, [](Neighbor *self) { return Junk16(self->id); }), On(10, [](Neighbor *self) { return &self->character; }),
        On(14, [](Neighbor *self, uint8_t create) { return create == 1 ? self->tables : nullptr; }),
        On(15, [](Neighbor *self) { return self->guid; }),
        On(16, [](Neighbor *self, int32_t index) { return Junk16(int16_t(self->attributes.count(index) ? self->attributes[index] : -78)); }),
        On(17, [](Neighbor *, int32_t index, uint16_t value) { Log("neighbor data %x = %x", index, value); }),
        On(34, [](Neighbor *self) { return Junk8(self->isUnborn); }),
        On(40, [](Neighbor *self, void *out) { return Fill(out, "full " + self->character.name), Junk8(true); }),
        On(44, [](Neighbor *, uint16_t outfit, uint16_t property) { return Junk16(int16_t(outfit * 3 - property)); })};
    table = slots.slots;
}

struct Family : FakeObject {
    Family();
    uint32_t id = 0, home = 0, current = 0, vacation = 0, saved = 0;
    int32_t funds = 0;
    cRZString name;
    std::vector<uint32_t> members; // guids
};
inline Family::Family() : FakeObject(nullptr)
{
    static const SlotTable<60> slots{
        CountedRef(1), CountedRef(2), On(9, [](Family *, uint32_t id) { Log("clothing of %x", id); }),
        On(24, [](Family *self, uint32_t flags) { return flags == 3 ? uint32_t(self->members.size()) : 1000 + flags; }),
        On(27, [](Family *self, int32_t index) { return self->members.at(index); }),
        On(29, [](Family *self, uint32_t id) { return Junk8(std::find(self->members.begin(), self->members.end(), id) != self->members.end()); }),
        On(37, [](Family *self) { return &self->name; }), On(41, [](Family *self) { return self->id; }), On(42, [](Family *self) { return self->home; }),
        On(44, [](Family *self) { return self->current; }),
        On(45, [](Family *self, uint32_t lot) { Log("current lot = %x", lot), self->current = lot; }), On(46, [](Family *self) { return self->vacation; }),
        On(47, [](Family *self, uint32_t lot) { Log("vacation lot = %x", lot), self->vacation = lot; }), On(53, [](Family *self) { return self->funds; }),
        On(55, [](Family *self) { return self->saved; })};
    table = slots.slots;
}

struct BaseLot : FakeObject {
    BaseLot();
    uint32_t type = 0, extraFlags = 0, lotClass = 0;
    cRZString name;
    int lot = 0; // whose it is
};
inline BaseLot::BaseLot() : FakeObject(nullptr)
{
    static const SlotTable<42> slots{
        On(8, [](BaseLot *self) { return self->type; }), On(19, [](BaseLot *self) { return &self->name; }),
        On(22, [](BaseLot *self, uint32_t bits) { Log("lot %d: set %x", self->lot, bits); }),
        On(23, [](BaseLot *self, uint32_t bits) { Log("lot %d: clear %x", self->lot, bits); }), On(29, [](BaseLot *self) { return self->extraFlags; }),
        On(39, [](BaseLot *self) { return self->lotClass; }),
        On(40, [](BaseLot *self, uint32_t value, uint8_t lock) { Log("lot %d: class %x, %u", self->lot, value, lock); })};
    table = slots.slots;
}

struct PersistFace : FakeObject {
    PersistFace();
    uint32_t group = 0;
};
inline PersistFace::PersistFace() : FakeObject(nullptr)
{
    static const SlotTable<20> slots{On(6, [](PersistFace *self) { return self->group; })};
    table = slots.slots;
}

struct Lot : FakeObject {
    Lot();
    int32_t number = 0, x = 0, y = 0, owner = 0;
    uint32_t type = 0;
    BaseLot base;
    PersistFace persist;
    std::vector<std::array<int32_t, 4>> connections;
};
inline Lot::Lot() : FakeObject(nullptr)
{
    static const SlotTable<60> slots{
        On(4, [](Lot *self) { return &self->base; }), On(10, [](Lot *self, int32_t *x, int32_t *y) { *x = self->x, *y = self->y; }),
        On(18, [](Lot *self) { return self->number; }), On(19, [](Lot *self) { return &self->base.name; }),
        On(25, [](Lot *self) { return &self->persist; }), On(32, [](Lot *self) { return self->type; }),
        On(33, [](Lot *self) { return self->owner; }), On(34, [](Lot *self, int32_t owner) { Log("lot %d: owner %d", self->number, owner); }),
        On(36, [](Lot *self) { return self->number + 5000; }), On(42, [](Lot *self) { return int32_t(self->connections.size()); }),
        On(43, [](Lot *self, int32_t index) { return self->connections.at(index)[0]; }), On(44, [](Lot *self, int32_t index) { return self->connections.at(index)[1]; }),
        On(45, [](Lot *self, int32_t index) { return self->connections.at(index)[2]; }), On(46, [](Lot *self, int32_t index) { return self->connections.at(index)[3]; }),
        On(48, [](Lot *self, uint8_t count) { Log("lot %d: %u apartments", self->number, count); }),
        On(50, [](Lot *self, uint32_t rent) { Log("lot %d: rent up to %u", self->number, rent); }),
        On(52, [](Lot *self, uint32_t rent) { Log("lot %d: rent from %u", self->number, rent); }),
        On(53, [](Lot *self, int16_t key, int16_t value) { return Log("lot %d: control room of %d = %d", self->number, key, value), Junk8(key == 1); }),
        On(54, [](Lot *self, int16_t key, int16_t value) { return Log("lot %d: roommate of %d = %d", self->number, key, value), Junk8(key == 1); })};
    table = slots.slots;
}

struct Info : FakeObject {
    Info();
    int32_t number = 0;
    uint32_t kind = 0;
    cRZString prefix;
    PersistFace persist;
};
inline Info::Info() : FakeObject(nullptr)
{
    static const SlotTable<40> slots{
        CountedRef(1), CountedRef(2), On(8, [](Info *self) { return &self->prefix; }), On(12, [](Info *self) { return self->number; }),
        On(18, [](Info *self) { return self->kind; }), On(24, [](Info *self) { return &self->persist; }),
        On(29, [](Info *self, uint32_t index) { return int32_t(self->number * 10 - int32_t(index)); })};
    table = slots.slots;
}

struct Group;

struct Hood : FakeObject {
    Hood();
    Group *group = nullptr;
    Info *info = nullptr;
    std::vector<Lot *> lots;
    std::map<std::pair<unsigned, uint32_t>, cITSInventory *> inventories; // by kind and owner
    cITSInventory *InventoryOf(unsigned kind, uint32_t owner)
    {
        const auto found = inventories.find({kind, owner});
        return found != inventories.end() ? found->second : nullptr;
    }
    size_t cursor = 0;
    Lot *Next() { return cursor < lots.size() ? lots[cursor++] : nullptr; }
};
inline Hood::Hood() : FakeObject(nullptr)
{
    static const SlotTable<80> slots{
        CountedRef(1), CountedRef(2), On(13, [](Hood *self) { return self->group; }), On(15, [](Hood *self) { return self->info; }),
        On(23, [](Hood *self, int32_t lot, int32_t *value, uint8_t *flagA, uint8_t *flagB, uint8_t scale) {
            *flagA = *flagB = 0x5a;
            *value = lot * 1000 + scale;
            for (const Lot *own : self->lots)
                if (own->number == lot) return Junk8(own->owner != -1); // (a lot nobody can value)
            return Junk8(false);
        }),
        On(36, [](Hood *self) { return self->InventoryOf(0, 0); }), On(37, [](Hood *self, uint32_t lot) { return self->InventoryOf(1, lot); }),
        On(38, [](Hood *self, uint32_t family) { return self->InventoryOf(2, family); }),
        On(39, [](Hood *self, uint32_t neighbor) { return self->InventoryOf(3, neighbor); }),
        On(54, [](Hood *self) { return self->cursor = 0, self->Next(); }), On(55, [](Hood *self) { return self->Next(); }),
        On(57, [](Hood *self, int32_t number) -> Lot * {
            for (Lot *own : self->lots)
                if (own->number == number) return own;
            return nullptr;
        })};
    table = slots.slots;
}

struct Group : FakeObject {
    Group();
    std::vector<Hood *> hoods;
    size_t cursor = 0;
    Lot *Find(int32_t number, Hood **in = nullptr)
    {
        for (Hood *hood : hoods)
            for (Lot *lot : hood->lots)
                if (lot->number == number) return in ? (*in = hood, lot) : lot;
        return nullptr;
    }
    Lot *Next()
    {
        size_t at = cursor++;
        for (Hood *hood : hoods) {
            if (at < hood->lots.size()) return hood->lots[at];
            at -= hood->lots.size();
        }
        return nullptr;
    }
};
inline Group::Group() : FakeObject(nullptr)
{
    static const SlotTable<22> slots{
        CountedRef(1), CountedRef(2), On(14, [](Group *, int32_t lot) { Log("group: lot %d changed", lot); }),
        On(15, [](Group *self, int32_t lot) {
            Hood *hood = nullptr;
            self->Find(lot, &hood);
            return hood;
        }),
        On(16, [](Group *self, uint32_t group) -> Hood * {
            for (Hood *hood : self->hoods)
                if (hood->info && hood->info->persist.group == group) return hood;
            return nullptr;
        }),
        On(18, [](Group *self, int32_t lot) { return self->Find(lot); }), On(19, [](Group *self) { return self->cursor = 0, self->Next(); }),
        On(20, [](Group *self) { return self->Next(); })};
    table = slots.slots;
}

// What the globals of the simulator lead to. The managers are each a view of the town.
class Town {
public:
    explicit Town(difftest::Context &ctx);
    ~Town();
    Town(const Town &) = delete;
    Town &operator=(const Town &) = delete;

    Object &AddObject(int16_t id, int16_t type = 0);
    // A person, and the object it is.
    Person &AddPerson(int16_t objectId, uint32_t guid);
    Neighbor &AddNeighbor(int16_t id, uint32_t guid);
    Family &AddFamily(uint32_t id);
    Info &AddInfo(int32_t number, uint32_t kind, uint32_t group, const char *prefix = "N001");
    Hood &AddHood(Info *info);
    Lot &AddLot(Hood &hood, int32_t number, uint32_t type = 0);
    Selector &AddDefinition(uint32_t guid);

    // The counts of everything counted that is not back at 0.
    void LogHeld() const;

    Lot *currentLot = nullptr;
    Info *currentInfo = nullptr;
    Hood *hood = nullptr;
    cITSInventory *globalInventory = nullptr;
    cITSPersistContext *businesses = nullptr; // the persist context they are in
    std::map<uint32_t, uint32_t> records;     // the objects put away, by the id of their records
    bool hasRecordIds = true;                 // whether the object table can read the ids in them
    uint32_t nextRecord = 0x71;               // the id of the next ones, 0 for no room
    int16_t newObject = 0;                    // the id of an object made from its definition
    bool hasController = true, hasFamilies = true;
    int16_t simulatedLot = 0;        // the simulator's global 10
    std::vector<uint32_t> neighborhoodLots; // what the controller's listener lists
    // What the controller answers: the mode of the game, two flags, the transition between lots, and the persist contexts by id.
    uint32_t mode = 0;
    bool savesTransition = false, canReset = false;
    LotTransitionInfo trip{};
    std::map<uint32_t, FakeObject *> persistContexts;
    FakeObject *weather = nullptr;
    Group group;

private:
    struct View : FakeObject {
        explicit View(Town &town) : FakeObject(nullptr), town(town) {}
        Town &town;
    };
    template <class T> static T *Find(const std::map<uint32_t, std::unique_ptr<T>> &in, uint32_t id)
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

    View mGlobals{*this}, mSimulator{*this}, mNeighborhoods{*this}, mFamilies{*this}, mNeighbors{*this}, mController{*this}, mDefinitions{*this},
        mObjects{*this}, mSceneGraph{*this}, mLighting{*this}, mWorldDB{*this}, mPartitions{*this}, mSimSystem{*this};
    std::map<uint32_t, std::unique_ptr<Object>> mObjectById;
    std::vector<Object *> mAllObjects;
    Object **mObjectRange[2]{};
    std::map<uint32_t, std::unique_ptr<Person>> mPersonByGuid;
    std::map<uint32_t, std::unique_ptr<Neighbor>> mNeighborById;
    std::map<uint32_t, std::unique_ptr<Family>> mFamilyById;
    std::map<uint32_t, std::unique_ptr<Selector>> mDefinitionByGuid;
    std::vector<std::unique_ptr<Info>> mInfos;
    std::vector<std::unique_ptr<Hood>> mHoods;
    std::vector<std::unique_ptr<Lot>> mLots;
    std::vector<std::unique_ptr<Cell>> mCells;
};

inline Town::Town(difftest::Context &ctx)
{
    static const SlotTable<40> globals{
        On(3, [](View *self) { return &self->town.mSimulator; }), On(6, [](View *self) { return self->town.hood; }),
        On(7, [](View *self) { return &self->town.group; }), On(8, [](View *self) { return &self->town.mNeighborhoods; }),
        On(9, [](View *self) { return self->town.hasFamilies ? &self->town.mFamilies : nullptr; }), On(10, [](View *self) { return &self->town.mNeighbors; }),
        On(17, [](View *self) { return self->town.globalInventory; }),
        On(23, [](View *self) { return self->town.hasController ? &self->town.mController : nullptr; }), On(24, [](View *self) { return &self->town.mDefinitions; }),
        On(26, [](View *self) { return &self->town.mObjects; }), On(33, [](View *self) { return self->town.weather; })};
    static const SlotTable<60> simulator{
        CountedRef(1), CountedRef(2), On(15, [](View *self, int32_t index) { return Junk16(int16_t(index == 10 ? self->town.simulatedLot : -5)); }),
        On(16, [](View *, int16_t index, int16_t value) { Log("global %x = %x", index, value); }),
        On(40, [](View *self, uint8_t scale) { return int32_t(self->town.simulatedLot * 100 + scale); })};
    static const SlotTable<30> neighborhoods{
        CountedRef(1), CountedRef(2), On(9, [](View *self, uint32_t number) -> Info * {
            for (const auto &info : self->town.mInfos)
                if (uint32_t(info->number) == number) return info.get();
            return nullptr;
        }),
        On(10, [](View *self, const char *prefix) -> Info * {
            for (const auto &info : self->town.mInfos)
                if (info->prefix.mString == prefix) return info.get();
            return nullptr;
        }),
        On(12, [](View *self, const char *prefix, ServiceRefVector *out) {
            const Info *first = nullptr;
            for (const auto &info : self->town.mInfos) {
                if (info->prefix.mString != prefix) continue;
                if (first) out->PushBack(info.get());
                first = first ? first : info.get();
            }
            return Junk8(true);
        }),
        On(13, [](View *, const char *prefix, int32_t kind, int32_t number) { return Log("count %s %d %d", prefix, kind, number), kind * 100 + number; })};
    static const SlotTable<30> families{
        On(11, [](View *self, int32_t id) { return Find(self->town.mFamilyById, id); }), On(12, [](View *self, int32_t lot) -> Family * {
            for (const auto &[id, family] : self->town.mFamilyById)
                if (family->current == uint32_t(lot)) return family.get();
            return nullptr;
        })};
    static const SlotTable<30> neighbors{
        On(16, [](View *self, int32_t id, uint8_t includeAll) { return includeAll == 1 ? Find(self->town.mNeighborById, id) : nullptr; }),
        On(17, [](View *self, uint32_t guid) -> Neighbor * {
            for (const auto &[id, neighbor] : self->town.mNeighborById)
                if (neighbor->guid == guid) return neighbor.get();
            return nullptr;
        })};
    static const SlotTable<40> controller{
        On(5, [](View *self) { return self->town.mode; }),
        On(6, [](View *self) { return self->town.currentInfo; }), On(9, [](View *self) { return self->town.currentLot; }),
        On(10, [](View *self) { return self->town.currentLot; }),
        On(24, [](View *self) { return Junk8(self->town.savesTransition); }), On(25, [](View *self) { return Junk8(self->town.canReset); }),
        On(28, [](View *self, LotTransitionInfo *out) { *out = self->town.trip; }),
        On(34, [](View *self, uint32_t id) -> void * {
            const auto found = self->town.persistContexts.find(id);
            if (found != self->town.persistContexts.end()) return found->second;
            Log("persist context %x", id);
            return id == 0xd0590041 ? self->town.businesses : nullptr;
        }),
        On(35, [](View *self, uint32_t vector) {
            auto &out = *reinterpret_cast<std::vector<uint32_t, GZServiceAllocator<uint32_t>> *>(vector);
            Log("list of lots, %u there", unsigned(out.size()));
            for (const uint32_t lot : self->town.neighborhoodLots) out.push_back(lot);
        })};
    static const SlotTable<30> definitions{On(14, [](View *self, uint32_t guid) { return Find(self->town.mDefinitionByGuid, guid); })};
    static const SlotTable<95> objects{
        On(29, [](View *self, int32_t id) { return Find(self->town.mObjectById, id); }), On(30, [](View *self, int32_t id) { return Find(self->town.mObjectById, id); }),
        On(33, [](View *self) {
            std::vector<Object *> &all = self->town.mAllObjects;
            self->town.mObjectRange[0] = all.data();
            self->town.mObjectRange[1] = all.data() + all.size();
            return &self->town.mObjectRange[0];
        }),
        On(43, [](View *self, uint32_t guid) { return Find(self->town.mPersonByGuid, guid); }),
        On(58, [](View *, Object *object, uint32_t message, const cIGZString *tree) { Log("object %d: on message %x '%s'", object->id, message, tree->ToChar()); }),
        On(16, [](View *self, Selector *definition, uint32_t, uint32_t, uint32_t) {
            Log("new object of %x", definition->guid);
            return Junk16(self->town.newObject);
        }),
        On(87, [](View *self, uint32_t id, uint32_t group, void *segment, uint32_t isNew) -> uint32_t {
            Log("put away %x in %x, %d %u", id, group, segment != nullptr, isNew & 0xff);
            if (self->town.nextRecord == 0) return 0;
            self->town.records[self->town.nextRecord] = id;
            return self->town.nextRecord++;
        }),
        On(88, [](View *self, uint32_t record, uint32_t group, void *segment, const uint16_t *placement) {
            Log("load %x of %x, %d, to %x %x %x %x", record, group, segment != nullptr, placement[0], placement[1], placement[2], placement[3]);
            const auto found = self->town.records.find(record);
            return Junk16(found != self->town.records.end() ? int16_t(found->second) : int16_t(0));
        }),
        On(89, [](View *self, uint32_t record, void *out, uint32_t group, void *segment) {
            auto &ids = *static_cast<std::vector<uint32_t, GZServiceAllocator<uint32_t>> *>(out);
            Log("ids of %x of %x, %d, %u there", record, group, segment != nullptr, unsigned(ids.size()));
            for (uint32_t i = 0; self->town.hasRecordIds && i < 3; ++i) ids.push_back(record * 0x10000000 + i);
            return Junk8(self->town.hasRecordIds);
        }),
        On(90, [](View *, uint32_t record, uint32_t group, void *segment) {
            Log("delete the records of %x of %x, %d", record, group, segment != nullptr);
            return Junk8(true);
        })};
    static const SlotTable<30> simSystem{On(20, [](View *) { Log("deletes begin"); }), On(21, [](View *) { Log("deletes end"); })};
    static const SlotTable<60> sceneGraph{On(49, [](View *self) { return &self->town.mLighting; })};
    static const SlotTable<40> lighting{CountedRef(1), CountedRef(2),
                                        On(37, [](View *, uint32_t room, uint32_t value) { return Log("room %x: light %x", room, value), 0u; })};
    static const SlotTable<40> worldDB{On(39, [](View *self) { return &self->town.mPartitions; })};
    static const SlotTable<80> partitions{
        On(78, [](View *, worldmath::TileQuadrant *out, int16_t room, int32_t kind) { return *out = {room, room + 1, kind, 3}, out; }),
        On(79, [](View *, const worldmath::TileQuadrant *tile, int32_t kind, uint8_t exact) {
            Log("room at %d %d %d %u, kind %d, exact %u", tile->x, tile->y, tile->level, tile->quadrant, kind, exact);
            return Junk16(int16_t(tile->x - 40));
        })};
    mGlobals.table = globals.slots;
    mSimulator.table = simulator.slots;
    mNeighborhoods.table = neighborhoods.slots;
    mFamilies.table = families.slots;
    mNeighbors.table = neighbors.slots;
    mController.table = controller.slots;
    mDefinitions.table = definitions.slots;
    mObjects.table = objects.slots;
    mSceneGraph.table = sceneGraph.slots;
    mLighting.table = lighting.slots;
    mWorldDB.table = worldDB.slots;
    mPartitions.table = partitions.slots;
    mSimSystem.table = simSystem.slots;
    mCells.push_back(std::make_unique<Cell>(ctx, 0x10cc288, &mGlobals));    // TSGlobals
    mCells.push_back(std::make_unique<Cell>(ctx, 0x10cc290, &mSimSystem));  // GetCachedSingletonC
    mCells.push_back(std::make_unique<Cell>(ctx, 0x10cc2a8, nullptr));      // GetGameStateController: asks the globals
    mCells.push_back(std::make_unique<Cell>(ctx, 0x10cc458, &mSceneGraph)); // the scene graph system
    mCells.push_back(std::make_unique<Cell>(ctx, 0x10cc45c, &mWorldDB));    // worldsvc::CachedWorldDB
}
inline Town::~Town() = default;

inline Object &Town::AddObject(int16_t id, int16_t type)
{
    auto &object = mObjectById[id] = std::make_unique<Object>();
    object->id = id;
    object->attributes[0x3b] = type;
    mAllObjects.push_back(nullptr); // the table has gaps
    mAllObjects.push_back(object.get());
    return *object;
}
inline Person &Town::AddPerson(int16_t objectId, uint32_t guid)
{
    Object &object = AddObject(objectId, 2);
    auto &person = mPersonByGuid[guid] = std::make_unique<Person>();
    person->object = &object;
    object.person = person.get();
    object.selector.guid = guid;
    return *person;
}
inline Neighbor &Town::AddNeighbor(int16_t id, uint32_t guid)
{
    auto &neighbor = mNeighborById[id] = std::make_unique<Neighbor>();
    neighbor->id = id;
    neighbor->guid = guid;
    return *neighbor;
}
inline Family &Town::AddFamily(uint32_t id)
{
    auto &family = mFamilyById[id] = std::make_unique<Family>();
    family->id = id;
    return *family;
}
inline Info &Town::AddInfo(int32_t number, uint32_t kind, uint32_t group, const char *prefix)
{
    Info &info = *mInfos.emplace_back(std::make_unique<Info>());
    info.number = number;
    info.kind = kind;
    info.prefix.mString = prefix;
    info.persist.group = group;
    return info;
}
inline Hood &Town::AddHood(Info *info)
{
    Hood &added = *mHoods.emplace_back(std::make_unique<Hood>());
    added.info = info;
    added.group = &group;
    group.hoods.push_back(&added);
    if (!hood) hood = &added;
    return added;
}
inline Lot &Town::AddLot(Hood &in, int32_t number, uint32_t type)
{
    Lot &lot = *mLots.emplace_back(std::make_unique<Lot>());
    lot.number = lot.base.lot = number;
    lot.type = lot.base.type = type;
    in.lots.push_back(&lot);
    return lot;
}
inline Selector &Town::AddDefinition(uint32_t guid)
{
    auto &selector = mDefinitionByGuid[guid] = std::make_unique<Selector>();
    selector->guid = guid;
    return *selector;
}
inline void Town::LogHeld() const
{
    const difftest::NotCounted quiet;
    const auto check = [](const char *what, int64_t id, int count) {
        if (count != 0) Log("%s %d is held %d times", what, int(id), count);
    };
    for (const auto &[id, object] : mObjectById) check("object", id, object->count);
    for (const auto &[guid, person] : mPersonByGuid) check("person", guid, person->count);
    for (const auto &[id, neighbor] : mNeighborById) {
        check("neighbor", id, neighbor->count);
        for (const cRZString &text : neighbor->character.catalog.texts) check("text of neighbor", id, int(text.mRefCount) - 1);
    }
    for (const auto &[id, family] : mFamilyById) check("family", id, family->count);
    for (const auto &[guid, selector] : mDefinitionByGuid) {
        check("selector", guid, selector->count);
        check("definition", guid, selector->definition.count);
        check("constants", guid, selector->behavior.constants.count);
    }
    for (const auto &info : mInfos) check("info", info->number, info->count);
    for (const auto &hood : mHoods) check("hood", hood->lots.size(), hood->count);
    check("group", 0, group.count);
    check("neighborhoods", 0, mNeighborhoods.count);
    check("lighting", 0, mLighting.count);
    check("simulator", 0, mSimulator.count);
}

inline const void *TableOf(const void *object) { return *static_cast<const void *const *>(object); }
template <class T> const void *OwnTable()
{
    const difftest::NotCounted quiet;
    static const T object;
    return TableOf(&object);
}
inline const vtpair::Entry kPairs[] = {
    {"cTSLuaWrapper", 0xe88584, &OwnTable<nTSLua::cTSLuaWrapper>},
    {"cTSLuaFamily", nTSSimulatorLua::cTSLuaFamily::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaFamily>},
    {"cTSLuaPerson", nTSSimulatorLua::cTSLuaPerson::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaPerson>},
    {"cTSLuaNeighbor", nTSSimulatorLua::cTSLuaNeighbor::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaNeighbor>},
    {"cTSLuaObjectDefinition", nTSSimulatorLua::cTSLuaObjectDefinition::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaObjectDefinition>},
    {"cTSLuaLightingManager", nTSSimulatorLua::cTSLuaLightingManager::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaLightingManager>},
    {"cTSLuaNeighborhoodManager", nTSSimulatorLua::cTSLuaNeighborhoodManager::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaNeighborhoodManager>},
    {"cTSLuaNeighborhood", nTSSimulatorLua::cTSLuaNeighborhood::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaNeighborhood>},
    {"cTSLuaWeatherInfo", nTSSimulatorLua::cTSLuaWeatherInfo::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaWeatherInfo>},
    {"cTSLuaObjectDataTables", nTSSimulatorLua::cTSLuaObjectDataTables::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaObjectDataTables>},
    {"cTSLuaNeighborDataTables", nTSSimulatorLua::cTSLuaNeighborDataTables::kOriginalVTable, &OwnTable<nTSSimulatorLua::cTSLuaNeighborDataTables>},
};
inline const vtpair::Registrar kRegistrar{kPairs, std::size(kPairs)};

inline nTSLua::cTSLuaObject *InstanceArgument(lua_State *state) { return *static_cast<nTSLua::cTSLuaObject **>(lua_touserdata(state, 1)); }

// describe(instance, size = 12): the results of slot 11 of its object, after its words and what the slots 8 to 10 do are logged.
inline int __cdecl DescribeInstance(lua_State *state)
{
    nTSLua::cTSLuaObject *const object = InstanceArgument(state);
    const unsigned size = lua_gettop(state) > 1 ? unsigned(lua_tonumber(state, 2)) : 0xc;
    lua_settop(state, 1);
    {
        const difftest::NotCounted quiet;
        LogWords(object, size, {0xdd52e0, 0xdd55a0, 0xdd53f0, 0xdd5768, 0xdd6040, 0xdd60a4, 0xdd6274, 0xdd6c4c, 0xdd6f28, 0xdd7074, 0xdd65e8, 0xdd6580, 0xdd65b4, 0xdd654c, 0xdd5800, 0xdd57cc});
        object->UnidentifiedSlot8(nullptr);
        Log("texts '%s' '%s'", object->UnidentifiedText(), object->UnidentifiedSlot10());
    }
    const int results = object->PushDescription(state);
    Log("%d results", results);
    return results;
}

// shutdown(instance): slot 7 of its object, which its collection calls again.
inline Town *gTown = nullptr;
inline int __cdecl ShutDownInstance(lua_State *state)
{
    Log("Shutdown %d", InstanceArgument(state)->Shutdown(state));
    gTown->LogHeld();
    return 0;
}

// init(argument, instance): slot 6 of its object once more. Its answer shows in no script: `new` (0xb658b0) doesn't look at it.
inline int __cdecl InitInstanceAgain(lua_State *state)
{
    auto *const object = *static_cast<nTSLua::cTSLuaObject **>(lua_touserdata(state, 2));
    Log("Init %d", object->Init(state));
    return 0;
}

// An interpreter with the simulator's library, whose main thread has the context of a script.
class ScriptRunner {
public:
    explicit ScriptRunner(Town &town) : mTown(town)
    {
        using RegisterFn = bool(__cdecl *)(cIGZLua5Thread *);
        mLua.emplace();
        const size_t before = gLog.size();
        OfSide<RegisterFn>(0x56e280, &nTSSimulatorLua::RegisterSimulatorLibrary)(mLua->main);
        {
            // Narrowed for 0xb659c0 and 0xb65c70 (0xb65c83, 0xb65ccc, 0xb65d15; ts_simulator_lua_registration.cpp): how often making a
            // library sets the interpreter's precision. Everything the scripts do is compared with it.
            const difftest::NotCounted quiet;
            gLog.erase(std::remove_if(gLog.begin() + before, gLog.end(), [](const std::string &line) { return line.rfind("precision ", 0) == 0; }), gLog.end());
        }
        mLua->main->Register(&DescribeInstance, "describe");
        mLua->main->Register(&ShutDownInstance, "shutdown");
        mLua->main->Register(&InitInstanceAgain, "init");
        gTown = &town;
        mLua->main->SetUserData(&mContext);
        Run("function show(t) for k = 0, 128 do if t[k] ~= nil then log(k, t[k]) end end log(t[-1], t.Name, t.Id, t.GUID, t.FullName) end");
    }
    ~ScriptRunner()
    {
        mLua.reset(); // collects the instances
        mTown.LogHeld();
    }
    // Runs a script; what it raised is logged, with its code.
    void Run(const char *script)
    {
        Log("> %s", script);
        mLua->Run(script);
        if (mContext.errorCode != 0) Log("code %x", mContext.errorCode);
        mContext.errorCode = 0;
    }

private:
    Town &mTown;
    nTSSimulatorLua::ScriptContext mContext;
    std::optional<Interpreter> mLua;
};

} // namespace luatown
