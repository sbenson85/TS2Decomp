// Differential tests for how cEdithObjectModule is built and what it listens for (lane 261222zu,
// src/simantics/cEdithObjectModuleSlice7.cpp): the constructor 0x421310 and the function 0x427900 that makes a module, slot 35
// (the persons the player can select) with its order 0x422610, DoMessage 0x426bb0 of the message target face, and the three
// helpers it runs: 0x42c850, 0x42c9d0 and 0x42cdb0. Also the class's own vtables, slot by slot, against the game's.
//
// The behaviour tests run the same call on the same seeded world on both sides: the original by RVA, ours through the
// installed hook row. The module's members are real std containers in the layouts the module declares; its own slots and all it
// reaches are fakes. Slots that change or announce something are logged with their arguments and the reference count of
// their object at that moment; slots that only answer are not logged, but carry junk above the width read. Compared: the
// result, the log, every reference count and the module's containers. The constructor tests compare the whole object each
// side built (every member, the untouched padding, the vtables as a registered pair, the blocks allocated), then take it apart
// again: nothing may be left.
//
// Stood in for on both sides: cEdithObjectModule::AddToInteractionGroups 0x422f40 and RemoveFromInteractionGroups 0x42b090
// (verified with slices 6 and 4), the allocator's 0x1be3b0 / 0x1be3a1 and the service getters 0x9c5a89 and 0x1ae18d. The
// helpers of DoMessage and what they call (WorldUtils::IsPlaced 0x7e3520, SegmentToQuadrants 0x7eed90 and its reverse
// 0x7eec00) run for real.
//
// Narrowing (docs/verification.md). Valid states only, each something the original dereferences without a test:
// - DoMessage: messages 0xa3 and the walls' carry an object (0x426cb0, 0x426f6c, 0x4270b9), a wall's the specification its type
//   promises (0x426f71 and 0x4270be read through the answer of a QueryInterface nobody checked); the message server is there
//   for 0x8b and 0x8c (0x426e46, 0x426ed8), and for 0xac the globals, the definition table, GZCOM and its slot loader
//   (0x426fd4, 0x427016, 0x427032, 0x42704f);
// - slot 35 and 0x422610: a listed person has an object (0x42cfed, 0x42d0a9), a compared one's object a definition
//   (0x422769, 0x42278f), and the selectable persons listed before have no empty entry (0x42d0b9);
// - 0x42c850: an object has a function table (0x42c8aa);
// - 0x42c9d0, 0x42cdb0: the world DB is there (0x42cad0, 0x42ce1c), and its partitions (0x42ce46); an object that forwards
//   primitives and has the multi-tile face has its host and main object (0x42cbcd, 0x42cbdb), a scene model its owner
//   (0x42cc0e).
// - 0x42c9d0: the fourth word of the tile it asks the world DB about (a quadrant, which ours leaves out) is not compared: the
//   world DB's slots 65, 67 and 71 look at x, y and level only.
// Not reached: an allocation that fails (what follows 0x421824, 0x42791e, 0x42cc9c, 0x42d152, 0x426df3 and their like), and
// the framework being asked for the world DB (0x42ca06, 0x42cde5: worldsvc::CachedWorldDB has its own test).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "hooked_table.h"
#include "shape.h"
#include "vt_pairs.h"

#include "gz/cIGZCOM.h"
#include "gz/cIGZString.h"
#include "ifaces/cTSObject.h"
#include "rz/GameAllocator.h"
#include "rz/MessageIdSet.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/cEdithObjectModuleContainers.h"
#include "ts/cEdithObjectRoomConnectivityGraph.h"
#include "world/WorldStructureQueries.h"
#include "world/cRoomManager.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

#include <windows.h>

extern "C" const uint8_t ts2_cEdithObjectModule_vftable;
extern "C" const uint8_t ts2_cEdithObjectModule_target_vftable;
#pragma comment(linker, "/alternatename:_ts2_cEdithObjectModule_vftable=??_7cEdithObjectModule@@6BcIEdithObjectModule@@@")
#pragma comment(linker, "/alternatename:_ts2_cEdithObjectModule_target_vftable=??_7cEdithObjectModule@@6BcIGZMessageTarget2@@@")

namespace {

using namespace edithmodule;
using Module = cEdithObjectModule;

constexpr uint32_t kVTable = 0xdc40d8, kTargetVTable = 0xdc42b8;
constexpr unsigned kSlots = 119, kTargetSlots = 4;
const vtpair::Entry kPairs[] = {
    {"cEdithObjectModule", kVTable, [] { return static_cast<const void *>(&ts2_cEdithObjectModule_vftable); }},
    {"cEdithObjectModule@cIGZMessageTarget2", kTargetVTable,
     [] { return static_cast<const void *>(&ts2_cEdithObjectModule_target_vftable); }},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kFakeSlots = 340;
constexpr uint32_t kObjectIid = 0x9b25d761, kPartIid = 0x5a6216f6, kSelectorIid = 0x5b12bf88, kMessageIid = 0x65297976;
constexpr uint32_t kWallAddIid = 0x2ab8190c, kWallRemoveIid = 0x4ab8192e;

struct Fake {
    void **vt = nullptr;              // +0
    const int32_t *vbtable = nullptr; // +4: of the scene model
    uint8_t spec[0x24]{};             // +8: what a wall specification holds after its reference count
    struct Base {                     // the model's virtual base
        void **vt = nullptr;
        Fake *owner = nullptr;
    } base;
    uint32_t id = 0;
    int32_t refs = 1;
    std::map<uint32_t, uint32_t> answers; // by slot
    std::map<uint32_t, uint32_t> fields;  // a person's data, by index
    std::map<uint32_t, Fake *> faces;     // what QueryInterface knows, by interface id
    std::map<int32_t, Fake *> byIndex;    // the functions of a table
    float position[3]{};
    std::string name;
    uint32_t number = 0;
    Fake *object = nullptr, *host = nullptr, *next = nullptr;
};
static_assert(offsetof(Fake, vbtable) == 4 && offsetof(Fake, spec) == 8);
constexpr int32_t kVbtable[] = {-4, static_cast<int32_t>(offsetof(Fake, base)) - 4};

struct Vt {
    void *slot[kFakeSlots]{};
};

template <class T, class Layout> T &At(Layout &layout)
{
    static_assert(sizeof(T) == sizeof(Layout), "layout");
    return reinterpret_cast<T &>(layout);
}
uint32_t Word(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
template <class T = void> T *Pointer(uint32_t word) { return reinterpret_cast<T *>(static_cast<uintptr_t>(word)); }

struct World;
World *gW = nullptr;

struct World {
    alignas(Module) uint8_t storage[sizeof(Module)]{};
    Module *module = nullptr;
    std::vector<Fake> fakes; // never grows past its reserve: addresses, and so set orders, go by index
    std::deque<Vt> tables;
    std::vector<uint32_t> log;
    std::vector<Module::ObjectGroup> groups;
    ServiceRefVector instances{};

    Fake *server = nullptr, *globals = nullptr, *definitions = nullptr, *com = nullptr, *loader = nullptr, *graph = nullptr;
    Fake *world = nullptr, *partitions = nullptr, *scores = nullptr, *message = nullptr;
    Fake *selected = nullptr;
    std::vector<Fake *> objects, persons, routingSlots;
    std::map<int32_t, Fake *> byNumber;
    std::vector<nTSWorld::TileQuadrant> roomTiles;
    uint32_t tileSeed = 0;
    bool compareQuadrants = false;

    uint32_t IdOf(const void *p) const
    {
        if (!p) return 0;
        const auto *at = static_cast<const uint8_t *>(p);
        if (at >= storage && at < storage + sizeof(storage)) return 0x80000000u + static_cast<uint32_t>(at - storage);
        if (!fakes.empty() && p >= fakes.data() && p < fakes.data() + fakes.size())
            return fakes[static_cast<size_t>(at - reinterpret_cast<const uint8_t *>(fakes.data())) / sizeof(Fake)].id;
        const auto *tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
        if (p >= tib->StackLimit && p < tib->StackBase) return 0x57ac57ac;
        return Word(p);
    }
    uint32_t Arg(uint32_t value) const { return IdOf(Pointer(value)); }
    template <class T> uint32_t ArgOf(T value) const
    {
        if constexpr (std::is_pointer_v<T>) return IdOf(value);
        else return static_cast<uint32_t>(value);
    }
    void Log(std::initializer_list<uint32_t> entries) { log.insert(log.end(), entries); }
    void LogFloats(const float *values, size_t count)
    {
        for (size_t i = 0; i < count; ++i) {
            uint32_t bits;
            std::memcpy(&bits, &values[i], 4);
            log.push_back(bits);
        }
    }
    void LogText(const char *text)
    {
        for (; *text; ++text) log.push_back(static_cast<uint8_t>(*text));
        log.push_back(0xe0f);
    }
    void Dump(std::vector<uint32_t> &s) const
    {
        for (const auto *vector : {&module->mPersons, &module->mSelectablePersons}) {
            s.push_back(static_cast<uint32_t>(vector->mEnd - vector->mBegin));
            for (auto **at = vector->mBegin; at != vector->mEnd; ++at) s.push_back(IdOf(*at));
        }
        s.push_back(static_cast<uint32_t>(module->mRoutingSlots.mEnd - module->mRoutingSlots.mBegin));
        for (void **at = module->mRoutingSlots.mBegin; at != module->mRoutingSlots.mEnd; ++at) s.push_back(IdOf(*at));
        // The groups are hashed by address, which differs between the sides.
        for (const Module::ObjectGroup &group : groups) {
            std::set<uint32_t> ids;
            for (const auto &member : group) ids.insert(IdOf(member.Get()));
            s.push_back(static_cast<uint32_t>(group.size()));
            s.insert(s.end(), ids.begin(), ids.end());
        }
        for (const Fake &f : fakes) s.push_back(static_cast<uint32_t>(f.refs));
    }
    // Runs under the stand-ins and with gW null: the fakes only count.
    ~World()
    {
        if (!module) return;
        for (auto *vector : {&module->mPersons, &module->mSelectablePersons}) AsRefVector(*vector).ReleaseAndFree();
        AsRefVector(module->mRoutingSlots).ReleaseAndFree();
        instances.ReleaseAndFree();
        std::destroy_at(&At<ListedObjects>(module->mObjectList));
        std::destroy_at(&At<HandlersByMessage>(module->mMessageHandlers));
        groups.clear();
    }
};

uint32_t Answer(const Fake *self, uint32_t slot)
{
    const auto found = self->answers.find(slot);
    return found == self->answers.end() ? 0 : found->second;
}

// ---- generic slots ----
// A slot that only answers.
template <uint32_t S> uint32_t __fastcall Get(Fake *self, void *) { return Answer(self, S); }
// A slot that does something: logged, with the object's count and the arguments as wide as the slot reads them.
template <uint32_t S, class... A> uint32_t __fastcall Do(Fake *self, void *, A... arguments)
{
    gW->Log({self->id, S, static_cast<uint32_t>(self->refs), gW->ArgOf(arguments)...});
    return Answer(self, S);
}
// The counting slots also run while the fixture is torn down (gW null).
uint32_t __fastcall AddRefSlot(Fake *self, void *) { return ++self->refs; }
uint32_t __fastcall ReleaseSlot(Fake *self, void *) { return --self->refs; }
uint32_t __fastcall BaseReleaseSlot(Fake::Base *self, void *)
{
    gW->Log({self->owner->id, 0xba5e});
    return --self->owner->refs;
}
uint32_t __fastcall QuerySlot(Fake *self, void *, uint32_t iid, void **out)
{
    const auto face = self->faces.find(iid);
    if (face == self->faces.end()) return 0x5a00;
    *out = face->second;
    ++face->second->refs;
    return 0x5a01;
}

// ---- persons, their objects and definitions ----
// Another word of the person's data altogether when the second argument is not 1.
uint32_t __fastcall PersonDataSlot(Fake *self, void *, uint32_t index, uint32_t flag)
{
    const auto found = self->fields.find(index);
    return flag == 1 && found != self->fields.end() ? found->second : 0xdead0000u + index * 7;
}
uint32_t __fastcall CopyNameSlot(Fake *self, void *, cIGZString *out)
{
    out->FromChar(self->name.c_str());
    return 0x7701;
}

// ---- objects ----
uint32_t __fastcall GetIdSlot(Fake *self, void *) { return 0xabcd0000u | (self->number & 0xffff); }
// Answers another place than the buffer it is given, which it spoils.
float *__fastcall PositionSlot(Fake *self, void *, float *out)
{
    out[0] = out[1] = out[2] = -77.0f;
    return self->position;
}
uint32_t __fastcall ModelSlot(Fake *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    Fake *const model = Pointer<Fake>(Answer(self, 9));
    if (!model || classId != 0xfa1c39f7 || iid != 0xfa1c39ed) return 0x4400;
    *out = model;
    ++model->refs;
    return 0x4401;
}
Fake *__fastcall FunctionSlot(Fake *self, void *, int32_t index)
{
    const auto found = self->byIndex.find(index);
    return found == self->byIndex.end() ? nullptr : found->second;
}
void __fastcall PlaceSlot(Fake *self, void *, const float *position, const int32_t *facing)
{
    gW->Log({self->id, 92, static_cast<uint32_t>(self->refs), static_cast<uint32_t>(*facing)});
    gW->LogFloats(position, 3);
}
Fake *__fastcall HostSlot(Fake *self, void *) { return self->host; }
Fake *__fastcall NextSlot(Fake *self, void *) { return self->next; }
Fake *__fastcall MainObjectSlot(Fake *self, void *) { return self->object; }

// ---- the module's own slots ----
Fake *__fastcall ModuleFind(void *, void *, int32_t number)
{
    const auto found = gW->byNumber.find(number);
    return found == gW->byNumber.end() ? nullptr : found->second;
}
const ServiceRefVector *__fastcall ModuleInstances(void *, void *, Fake *definition)
{
    gW->Log({34, gW->IdOf(definition), static_cast<uint32_t>(definition->refs)});
    return &gW->instances;
}
Fake *__fastcall ModuleGetSelected(void *, void *) { return gW->selected; }
template <uint32_t S, class... A> uint32_t __fastcall ModuleDo(void *, void *, A... arguments)
{
    gW->Log({S, gW->ArgOf(arguments)...});
    return Answer(gW->graph, 0x1000 + S);
}
uint32_t __fastcall ModuleRunTree(void *, void *, Fake *object, const cIGZString *name, int16_t a, int16_t b, int16_t c,
                                  int16_t d)
{
    gW->Log({60, gW->IdOf(object), static_cast<uint32_t>(a), static_cast<uint32_t>(b), static_cast<uint32_t>(c),
             static_cast<uint32_t>(d)});
    gW->LogText(name->ToChar());
    return 0;
}

// ---- services ----
uint32_t __fastcall SendSlot(Fake *self, void *, const uint32_t *message)
{
    gW->Log({self->id, 3});
    for (int i = 1; i < 11; ++i) gW->Log({gW->Arg(message[i])});
    return 0;
}
uint32_t __fastcall ClassObjectSlot(Fake *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    gW->Log({self->id, 3, classId, iid, gW->IdOf(*out)});
    *out = gW->loader;
    ++gW->loader->refs;
    return 0x101;
}
uint32_t __fastcall FillSlotsSlot(Fake *self, void *, int32_t objectType, void *a, ServiceRefVector *out, void *b)
{
    gW->Log({self->id, 8, static_cast<uint32_t>(objectType), gW->IdOf(a), gW->IdOf(out), gW->IdOf(b),
             static_cast<uint32_t>(out->mLast - out->mFirst)});
    for (Fake *slot : gW->routingSlots) out->PushBack(slot);
    return 1;
}

// The world DB: which objects stand on a tile is a digest of where it is.
uint32_t TileWord(const nTSWorld::WorldTile *tile, uint32_t salt)
{
    uint32_t hash = 0x811c9dc5 ^ gW->tileSeed ^ salt;
    for (const int32_t part : {tile->x, tile->y, tile->level}) hash = (hash ^ static_cast<uint32_t>(part)) * 0x1000193;
    return hash ^ (hash >> 15);
}
void LogTile(const Fake *self, uint32_t slot, const nTSWorld::WorldTile *tile)
{
    gW->Log({self->id, slot, static_cast<uint32_t>(tile->x), static_cast<uint32_t>(tile->y),
             static_cast<uint32_t>(tile->level), gW->compareQuadrants ? static_cast<uint8_t>(tile->segments) : 0u});
}
uint32_t __fastcall CountObjectsSlot(Fake *self, void *, const nTSWorld::WorldTile *tile)
{
    LogTile(self, 65, tile);
    return TileWord(tile, 65) % 5;
}
int32_t __fastcall ObjectAtSlot(Fake *self, void *, int32_t index, const nTSWorld::WorldTile *tile, uint8_t footprints)
{
    LogTile(self, 67, tile);
    gW->Log({static_cast<uint32_t>(index), footprints});
    const uint32_t pick = TileWord(tile, 67 + static_cast<uint32_t>(index)) % (gW->objects.size() + 1);
    return pick == gW->objects.size() ? 0x7000 : static_cast<int16_t>(gW->objects[pick]->number);
}
uint32_t __fastcall IsInsideSlot(Fake *self, void *, const nTSWorld::WorldTile *tile)
{
    LogTile(self, 71, tile);
    return TileWord(tile, 71) % 4 ? 0x7701 : 0x7700;
}
uint32_t __fastcall GetTilesSlot(Fake *self, void *, int16_t room, nTSWorld::QuadrantList *out, int32_t which)
{
    gW->Log({self->id, 76, static_cast<uint32_t>(room), static_cast<uint32_t>(which), static_cast<uint32_t>(out->size())});
    for (const nTSWorld::TileQuadrant &tile : gW->roomTiles) out->push_back(tile);
    return 0;
}
int32_t __fastcall ScoreRoomSlot(Fake *self, void *, int16_t room, const float *position)
{
    gW->Log({self->id, 9, static_cast<uint32_t>(room)});
    gW->LogFloats(position, 3);
    return static_cast<int32_t>(gW->log.size());
}

// ---- stand-ins ----
void *__cdecl StandMalloc(uint32_t bytes)
{
    void *const block = std::malloc(bytes);
    std::memset(block, 0xcd, bytes);
    return block;
}
void __cdecl StandFree(void *block) { std::free(block); }
void *__cdecl StandServer() { return gW->server; }
void *__cdecl StandCom() { return gW->com; }
void __fastcall StandAddToGroups(void *module, void *, Fake *object)
{
    gW->Log({0x422f40, gW->IdOf(module), gW->IdOf(object), static_cast<uint32_t>(object->refs)});
}
void __fastcall StandRemoveFromGroups(void *module, void *, Fake *object, void *table)
{
    gW->Log({0x42b090, gW->IdOf(module), gW->IdOf(object), static_cast<uint32_t>(object->refs), gW->IdOf(table)});
}

// The image's cached-service cells, restored when the test ends.
struct Cells {
    static constexpr uint32_t kRva[] = {0x10cc288, 0x10cc45c, 0x10c95d4, 0x10c95d8};
    uint32_t saved[std::size(kRva)];
    uint32_t allocator[4]{}; // the service: its table, no state
    Cells()
    {
        for (size_t i = 0; i < std::size(kRva); ++i) saved[i] = *GameAddress<uint32_t>(kRva[i]);
        // The allocator service with the game's own table (slots 3 and 4 forward to RZMemory).
        allocator[0] = Word(GameAddress<void>(0xda3cd4));
        *GameAddress<uint32_t>(0x10c95d4) = Word(allocator);
        *GameAddress<int32_t>(0x10c95d8) = INT32_MIN;
    }
    ~Cells()
    {
        for (size_t i = 0; i < std::size(kRva); ++i) *GameAddress<uint32_t>(kRva[i]) = saved[i];
    }
};

struct Memory {
    Cells cells;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &StandMalloc};
    shape::StandIn free{0x1be3a1, &RZMemory::Free, &StandFree};
};

struct StandIns : Memory {
    shape::StandIn server{0x9c5a89, &GetCachedMessageServer, &StandServer};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCom};
    shape::StandIn add{0x422f40, &Module::AddToInteractionGroups, &StandAddToGroups};
    shape::StandIn remove{0x42b090, &Module::RemoveFromInteractionGroups, &StandRemoveFromGroups};
};

// ---- the fixture ----
struct Builder {
    World &w;
    std::mt19937 &rng;

    uint32_t Junk(uint32_t low, uint32_t mask = 0xff) { return (static_cast<uint32_t>(rng()) & ~mask) | (low & mask); }
    bool Chance(uint32_t oneIn) { return rng() % oneIn == 0; }
    uint32_t Below(uint32_t n) { return rng() % n; }
    template <class T> T Of(std::initializer_list<T> values) { return values.begin()[Below(static_cast<uint32_t>(values.size()))]; }
    template <class T> T &In(std::vector<T> &values) { return values[Below(static_cast<uint32_t>(values.size()))]; }

    Vt *Table()
    {
        w.tables.emplace_back();
        Vt *const t = &w.tables.back();
        t->slot[0] = reinterpret_cast<void *>(&QuerySlot);
        t->slot[1] = reinterpret_cast<void *>(&AddRefSlot);
        t->slot[2] = reinterpret_cast<void *>(&ReleaseSlot);
        return t;
    }
    Fake *Make(Vt *table)
    {
        w.fakes.emplace_back();
        Fake *const f = &w.fakes.back();
        f->id = 0x1000 + static_cast<uint32_t>(w.fakes.size());
        f->vt = table->slot;
        return f;
    }
};

#define SLOT(table, n, ...) (table)->slot[n] = reinterpret_cast<void *>(&__VA_ARGS__)

struct Tables {
    Vt *object, *person, *part, *selector, *functions, *function, *model, *base, *server, *globals, *definitions, *com, *loader,
        *graph, *world, *partitions, *scores, *message, *plain;
};

Tables MakeTables(Builder &b)
{
    Tables t{};
    for (Vt **at = &t.object; at <= &t.plain; ++at) *at = b.Table();
    SLOT(t.object, 9, ModelSlot);
    SLOT(t.object, 38, Do<38, uint32_t, uint32_t, uint8_t>);
    SLOT(t.object, 42, PositionSlot);
    SLOT(t.object, 43, Get<43>);
    SLOT(t.object, 47, GetIdSlot);
    SLOT(t.object, 61, Get<61>);
    SLOT(t.object, 91, Get<91>);
    SLOT(t.object, 98, Get<98>);
    SLOT(t.object, 104, Get<104>);
    SLOT(t.object, 161, Get<161>);
    SLOT(t.object, 193, Do<193, uint8_t>);
    SLOT(t.object, 209, Do<209>);
    SLOT(t.object, 211, Do<211>);
    SLOT(t.object, 212, Do<212>);
    SLOT(t.object, 225, Get<225>);
    SLOT(t.object, 335, Do<335>);
    SLOT(t.person, 8, MainObjectSlot);
    SLOT(t.person, 10, PersonDataSlot);
    SLOT(t.person, 31, Get<31>);
    SLOT(t.person, 38, Get<38>);
    SLOT(t.part, 6, HostSlot);
    SLOT(t.part, 7, NextSlot);
    SLOT(t.part, 11, MainObjectSlot);
    SLOT(t.selector, 28, Get<28>);
    SLOT(t.selector, 49, CopyNameSlot);
    SLOT(t.functions, 11, FunctionSlot);
    SLOT(t.function, 6, Get<6>);
    SLOT(t.function, 8, Get<8>);
    SLOT(t.model, 92, PlaceSlot);
    SLOT(t.model, 120, Get<120>);
    SLOT(t.base, 2, BaseReleaseSlot);
    SLOT(t.server, 3, SendSlot);
    SLOT(t.globals, 20, Get<20>);
    SLOT(t.globals, 24, Get<24>);
    SLOT(t.definitions, 6, Get<6>);
    SLOT(t.com, 3, ClassObjectSlot);
    SLOT(t.loader, 6, Do<6, void *, uint32_t>);
    SLOT(t.loader, 8, FillSlotsSlot);
    SLOT(t.graph, 2, Do<2>);
    SLOT(t.world, 39, Get<39>);
    SLOT(t.world, 65, CountObjectsSlot);
    SLOT(t.world, 67, ObjectAtSlot);
    SLOT(t.world, 71, IsInsideSlot);
    SLOT(t.partitions, 76, GetTilesSlot);
    SLOT(t.scores, 9, ScoreRoomSlot);
    SLOT(t.message, 4, Get<4>);
    SLOT(t.message, 8, Do<8>);
    SLOT(t.message, 9, Do<9>);
    SLOT(t.message, 13, Do<13>);
    SLOT(t.message, 14, Do<14>);
    SLOT(t.message, 15, Do<15>);
    SLOT(t.message, 18, Do<18>);
    SLOT(t.message, 19, Do<19>);
    SLOT(t.message, 23, Do<23>);
    SLOT(t.message, 24, Do<24>);
    SLOT(t.message, 32, Get<32>);
    return t;
}

void MakeModuleTable(Builder &b)
{
    Vt *const t = b.Table();
    SLOT(t, 20, ModuleDo<20>);
    SLOT(t, 29, ModuleFind);
    SLOT(t, 34, ModuleInstances);
    SLOT(t, 37, ModuleDo<37>);
    SLOT(t, 39, ModuleGetSelected);
    SLOT(t, 41, ModuleDo<41>);
    SLOT(t, 50, ModuleDo<50, void *>);
    SLOT(t, 60, ModuleRunTree);
    void **const table = t->slot;
    std::memcpy(b.w.storage, &table, 4);
}

// Names that differ in case only, not at all, and in accented letters (whose byte is 128 or more from a plain one's).
const char *const kNames[] = {"",     "Bella", "bella", "BELLA",  "Bella Goth", "\xe9"
                                                                                "lan",
                              "Elan", "elan",  "zoe",   "zo\xeb", "\xff",       "a"};
const uint32_t kGuids[] = {0, 1, 5, 0x7fffffff, 0x80000000, 0xffffffff};
const int16_t kData[] = {0, 1, -1, 3, 50, 999, 1000, 32767, -32768};

Fake *MakePerson(Builder &b, Tables &t, bool variety)
{
    Fake *const person = b.Make(t.person);
    person->object = b.Make(t.object);
    Fake *const selector = b.Make(t.selector);
    selector->answers[28] = b.Chance(2) ? kGuids[b.Below(std::size(kGuids))] : b.rng();
    selector->name = kNames[b.Below(std::size(kNames))];
    person->object->answers[61] = Word(selector);
    person->answers[31] = b.Junk(b.Chance(5) ? 0 : b.Of({1u, 2u, 0x80u}));
    person->answers[38] = b.Junk(b.Chance(4) ? 0 : 1);
    for (const uint32_t index : {0x3au, 0x5bu, 0x9cu})
        person->fields[index] =
            b.Junk(static_cast<uint32_t>(variety && b.Chance(3) ? kData[b.Below(std::size(kData))] : 0), 0xffff);
    return person;
}

Fake *MakeObject(Builder &b, Tables &t, uint32_t number)
{
    Fake *const o = b.Make(t.object);
    o->number = number;
    o->faces[kObjectIid] = o;
    o->answers[43] = b.Below(8);
    o->answers[98] = b.Of({8u, 9u, 7u, 10u, 2u});
    o->answers[104] = b.Junk(0);
    o->answers[161] = b.Of({0u, 0u, 1u, 4u, 0xffffffffu});
    o->answers[225] = b.Junk(b.Below(2));
    for (float &part : o->position) part = static_cast<float>(b.Below(100)) / 4;
    Fake *const functions = b.Make(t.functions);
    for (int32_t index = 0; index < 57; ++index) {
        if (b.Chance(3)) continue;
        Fake *const function = b.Make(t.function);
        function->answers[6] = b.Junk(b.Chance(2) ? 0 : b.Of({1u, 0x100u, 0x8000u}), 0xffff);
        function->answers[8] = b.Junk(b.Chance(2) ? 0 : b.Of({1u, 0x100u, 0x8000u}), 0xffff);
        functions->byIndex[index] = function;
    }
    o->answers[91] = Word(functions);
    return o;
}

std::unique_ptr<World> Build(uint32_t seed)
{
    auto world = std::make_unique<World>();
    World &w = *world;
    std::mt19937 rng(seed * 2654435761u + 7);
    Builder b{w, rng};
    w.fakes.reserve(1200);
    w.module = reinterpret_cast<Module *>(w.storage);
    Module &m = *w.module;
    Tables t = MakeTables(b);
    MakeModuleTable(b);
    w.tileSeed = rng();

    if (!b.Chance(8)) w.server = b.Make(t.server);
    w.globals = b.Make(t.globals);
    w.definitions = b.Make(t.definitions);
    w.com = b.Make(t.com);
    w.loader = b.Make(t.loader);
    w.graph = b.Make(t.graph);
    w.world = b.Make(t.world);
    w.partitions = b.Make(t.partitions);
    if (!b.Chance(4)) w.scores = b.Make(t.scores);
    w.globals->answers[20] = Word(w.scores);
    w.globals->answers[24] = Word(w.definitions);
    w.definitions->answers[6] = Word(b.Make(t.plain));
    w.world->answers[39] = Word(w.partitions);
    w.graph->answers[0x1000 + 37] = b.Junk(b.Below(2));
    m.mRoomConnectivityGraph = b.Chance(4) ? nullptr : reinterpret_cast<cEdithObjectRoomConnectivityGraph *>(w.graph);

    // The objects, some of them the parts of multi-tile ones, some with a scene model.
    const uint32_t count = 1 + b.Below(8);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t number = b.Chance(6) ? 0x8001 + i : 1 + i;
        w.objects.push_back(MakeObject(b, t, number));
        w.byNumber[static_cast<int16_t>(number)] = w.objects.back();
    }
    Fake *lead = nullptr;
    for (Fake *object : w.objects) {
        if (b.Chance(2)) continue;
        object->answers[104] = b.Junk(b.Chance(5) ? 0 : 1); // or has the face and forwards nothing
        if (b.Chance(8)) continue; // says so, and has no such face
        Fake *const part = b.Make(t.part);
        object->faces[kPartIid] = part;
        part->object = object;
        part->host = part;
        if (lead && b.Below(3)) {
            part->host = lead;
            part->next = lead->next;
            lead->next = part;
        } else {
            lead = part;
        }
    }
    for (Fake *object : w.objects) {
        if (b.Chance(4)) continue;
        Fake *const model = b.Make(t.model);
        model->vbtable = kVbtable;
        model->base = {t.base->slot, model};
        model->answers[120] = Word(b.Chance(2) ? object : b.In(w.objects));
        object->answers[9] = Word(model);
    }

    // The persons, up to more than std::sort takes in one insertion sort.
    const bool variety = !b.Chance(3);
    for (uint32_t i = 0, n = b.Chance(4) ? 30 + b.Below(12) : b.Below(9); i < n; ++i)
        w.persons.push_back(MakePerson(b, t, variety));
    for (Fake *person : w.persons) {
        AsRefVector(m.mPersons).PushBack(person);
        if (b.Chance(8)) AsRefVector(m.mPersons).PushBack(nullptr);
        if (b.Chance(8)) person->object->answers[61] = 0;
        if (b.Chance(3)) AsRefVector(m.mSelectablePersons).PushBack(person);
    }
    if (!w.persons.empty() && b.Chance(2)) w.selected = b.In(w.persons);

    // The module's containers.
    auto &listed = *::new (&m.mObjectList) ListedObjects;
    for (Fake *object : w.objects) listed.push_back(reinterpret_cast<ifaces::cTSObject *>(object));
    for (uint32_t i = 0, n = b.Below(4); i < n; ++i)
        AsRefVector(m.mRoutingSlots).PushBack(b.Chance(3) ? nullptr : b.Make(t.plain));
    for (uint32_t i = 0, n = b.Below(4); i < n; ++i) w.routingSlots.push_back(b.Make(t.plain));
    for (uint32_t i = 0, n = b.Below(4); i < n; ++i) w.instances.PushBack(b.In(w.objects));
    w.groups.resize(Module::kObjectGroupCount);
    for (Module::ObjectGroup &group : w.groups)
        for (uint32_t i = 0, n = b.Below(6); i < n; ++i)
            group.insert(cRZAutoRefCount<ifaces::cTSObject>(reinterpret_cast<ifaces::cTSObject *>(b.In(w.objects))));
    m.mObjectGroupsBegin = w.groups.data();
    m.mObjectGroupsEnd = m.mObjectGroupsEndCapacity = w.groups.data() + w.groups.size();
    auto &handlers = *::new (&m.mMessageHandlers) HandlersByMessage;
    for (const uint32_t type : {0x8du, 0x1234u, 0x2b4cf31au, 0xffffffffu}) {
        if (b.Chance(4)) continue;
        for (uint32_t i = 0, n = b.Below(4); i < n; ++i)
            handlers[type].try_emplace(b.Chance(5) ? 0x7001 : static_cast<int16_t>(b.In(w.objects)->number),
                                       b.Of({"tree", "Another - tree", ""}));
    }
    w.message = b.Make(t.message);
    w.message->faces[kMessageIid] = w.message;
    return world;
}

struct Outcome {
    std::vector<uint32_t> result, log, state;
    bool operator==(const Outcome &) const = default;
};

using Call = void (*)(void *function, World &w, Builder &b, std::vector<uint32_t> &result);

size_t FirstDifference(const std::vector<uint32_t> &a, const std::vector<uint32_t> &b)
{
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    return at;
}
uint32_t At(const std::vector<uint32_t> &words, size_t i) { return i < words.size() ? words[i] : 0u; }

void Compare(difftest::Context &ctx, uint32_t rva, Call call, uint32_t seeds)
{
    const HookSpec *const hook = hookedtable::HookAt(rva);
    if (!hook) return ctx.Fail("no hook row for 0x%x", rva);
    StandIns standIns;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        const auto run = [&](void *function) {
            auto world = Build(seed);
            std::mt19937 rng(seed ^ rva);
            Builder b{*world, rng};
            Outcome outcome;
            *GameAddress<uint32_t>(0x10cc288) = Word(world->globals);
            *GameAddress<uint32_t>(0x10cc45c) = Word(world->world);
            gW = world.get();
            call(function, *world, b, outcome.result);
            outcome.log = world->log;
            world->Dump(outcome.state);
            gW = nullptr;
            return outcome;
        };
        const Outcome original = run(ctx.Original<void *>(rva));
        const Outcome ours = run(hook->replacement);
        ++ctx.cases;
        if (original == ours) continue;
        const size_t at = FirstDifference(original.log, ours.log);
        const size_t state = FirstDifference(original.state, ours.state);
        return ctx.Fail("0x%x seed %u: result %x/%x, log %zu/%zu words (first difference %zu after %x %x %x %x: %x/%x), "
                        "state %zu/%zu at %zu: %x/%x",
                        rva, seed, At(original.result, 0), At(ours.result, 0), original.log.size(), ours.log.size(), at,
                        at > 3 ? original.log[at - 4] : 0u, at > 2 ? original.log[at - 3] : 0u,
                        at > 1 ? original.log[at - 2] : 0u, at > 0 ? original.log[at - 1] : 0u, At(original.log, at),
                        At(ours.log, at), original.state.size(), ours.state.size(), state, At(original.state, state),
                        At(ours.state, state));
    }
}

template <class Fn> Fn Cast(void *function) { return reinterpret_cast<Fn>(function); }

worldstructure::WallSegment AnySegment(Builder &b)
{
    const float x = static_cast<float>(b.Below(20)), y = static_cast<float>(b.Below(20));
    const auto level = static_cast<int32_t>(b.Below(5)) - 1;
    const float dx = static_cast<float>(b.Below(3)) - 1, dy = static_cast<float>(b.Below(3)) - 1;
    return {{x, y, level}, {x + dx, y + dy, level}};
}

void FillRoom(World &w, Builder &b)
{
    w.compareQuadrants = true;
    for (uint32_t i = 0, n = b.Below(5); i < n; ++i)
        w.roomTiles.push_back({static_cast<int32_t>(b.Below(20)), static_cast<int32_t>(b.Below(20)),
                               static_cast<int32_t>(b.Below(4)), static_cast<uint8_t>(b.rng())});
}

// ---- a module as its constructor leaves it ----
struct Built {
    std::vector<uint32_t> words;
    uint32_t tables[2]{};
    long long blocks = 0, bytes = 0;
    size_t allocations = 0;
    long long left = 0; // blocks and bytes after its destructor
};

template <class Table> void DescribeTable(std::vector<uint32_t> &s, const Table &table)
{
    uint32_t load;
    const float factor = table.max_load_factor();
    std::memcpy(&load, &factor, 4);
    s.insert(s.end(), {static_cast<uint32_t>(table.size()), static_cast<uint32_t>(table.bucket_count()), load,
                       table.begin() == table.end() ? 1u : 0u});
}
template <class Container> void DescribeSize(std::vector<uint32_t> &s, const Container &container)
{
    s.insert(s.end(), {static_cast<uint32_t>(container.size()), container.begin() == container.end() ? 1u : 0u});
}

void Describe(Built &built, uint8_t *storage)
{
    Module &m = *reinterpret_cast<Module *>(storage);
    std::vector<uint32_t> &s = built.words;
    for (uint32_t face = 0; face < 2; ++face) built.tables[face] = vtpair::WordAt(storage, face * 4);
    for (auto &lifeStage : m.mInteractionGroups)
        for (auto &group : lifeStage) DescribeTable(s, At<Module::InteractionGroup>(group));
    s.insert(s.end(), {m.mInitialized, m.mDialogChecksEnabled, static_cast<uint32_t>(m.mLoadVersion), m.mLoadStep,
                       Word(m.mObjectIndexRecord), m.mShowingObjectDialog, m.mRefCount});
    // The padding: the pattern the module was built over.
    s.insert(s.end(), std::begin(m.mPadBeforeLoadVersion), std::end(m.mPadBeforeLoadVersion));
    s.insert(s.end(), std::begin(m.mPadBeforeObjects), std::end(m.mPadBeforeObjects));
    s.insert(s.end(), std::begin(m.mPadBeforeModules), std::end(m.mPadBeforeModules));
    const auto range = [&s](const auto *begin, const auto *end, const auto *capacity) {
        s.insert(s.end(), {begin ? 1u : 0u, static_cast<uint32_t>(end - begin), static_cast<uint32_t>(capacity - begin)});
    };
    const auto vector = [&range](const auto &v) { range(v.mBegin, v.mEnd, v.mEndCapacity); };
    DescribeSize(s, At<OpaqueList>(m.mUnreadObjects));
    range(m.mObjectsBegin, m.mObjectsEnd, m.mObjectsEndCapacity);
    vector(m.mObjectStates);
    DescribeSize(s, At<ListedObjects>(m.mObjectList));
    vector(m.mLotChangeBlockers);
    vector(m.mPendingDeletes);
    vector(m.mFlaggedForDelete);
    DescribeSize(s, At<InstancesByGuid>(m.mInstancesByGuid));
    vector(m.mPersons);
    vector(m.mSelectablePersons);
    vector(m.mObjectsOfKinds0d12);
    vector(m.mRoutingSlots);
    vector(m.mObjectDialogs);
    DescribeTable(s, At<ModulesById>(m.mEdithModules));
    for (const uint32_t id : At<MessageIdSet>(m.mMessageIds)) s.push_back(id);
    DescribeSize(s, At<ObjectGroupMap>(m.mObjectGroupsById));
    range(m.mObjectGroupsBegin, m.mObjectGroupsEnd, m.mObjectGroupsEndCapacity);
    for (const Module::ObjectGroup *group = m.mObjectGroupsBegin; group != m.mObjectGroupsEnd; ++group) DescribeTable(s, *group);
    DescribeTable(s, At<MessageIdsByObject>(m.mObjectMessageIds));
    DescribeTable(s, At<HandlersByMessage>(m.mMessageHandlers));
    // The graph: its count, that it is empty, and the module it is told of (as the place in this one).
    const cEdithObjectRoomConnectivityGraph &graph = *m.mRoomConnectivityGraph;
    s.insert(s.end(), {Pointer<uint32_t>(Word(&graph))[2], static_cast<uint32_t>(graph.mNodes.size()),
                       static_cast<uint32_t>(graph.mNodeOfRoom.size()), graph.mWalkStamp, Word(graph.mObjects) - Word(storage)});
}

void CompareBuilt(difftest::Context &ctx, const char *what, const Built &original, const Built &ours)
{
    ++ctx.cases;
    const uint32_t rva[2] = {kVTable, kTargetVTable};
    for (int face = 0; face < 2; ++face) {
        if (!vtpair::IsTableOf(original.tables[face], vtpair::Side::Original, rva[face]) ||
            !vtpair::IsTableOf(ours.tables[face], vtpair::Side::Ours, rva[face]))
            ctx.Fail("%s: vtable of face %d: %x/%x", what, face, original.tables[face], ours.tables[face]);
    }
    if (original.words != ours.words) {
        const size_t at = FirstDifference(original.words, ours.words);
        ctx.Fail("%s: %zu/%zu words, first difference %zu: %x/%x", what, original.words.size(), ours.words.size(), at,
                 At(original.words, at), At(ours.words, at));
    }
    if (original.blocks != ours.blocks || original.bytes != ours.bytes || original.allocations != ours.allocations)
        ctx.Fail("%s: %lld/%lld blocks, %lld/%lld bytes, %zu/%zu allocations", what, original.blocks, ours.blocks,
                 original.bytes, ours.bytes, original.allocations, ours.allocations);
    if (original.left != 0 || ours.left != 0) ctx.Fail("%s: %lld/%lld left behind", what, original.left, ours.left);
}

struct SlotRow {
    unsigned slot;
    uint32_t rva;
    void *thunk;
};
#define ROW(slot, rva, Method) {slot, rva, shape::MemberCodeWord(&cEdithObjectModule::Method)}

} // namespace

DIFF_TEST(EdithObjModule7_ComesBefore, 0x422610)
{
    Compare(ctx, 0x422610, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        Tables t = MakeTables(b);
        for (int pairs = 0; pairs < 6; ++pairs) {
            const bool variety = b.Chance(2);
            Fake *const one = b.Chance(12) ? nullptr : MakePerson(b, t, variety);
            Fake *const other = b.Chance(12) ? nullptr : MakePerson(b, t, variety);
            if (one && other && b.Chance(4)) // the same but for the definition's guid, which may be the same too
                Pointer<Fake>(Answer(other->object, 61))->name = Pointer<Fake>(Answer(one->object, 61))->name;
            r.push_back(static_cast<uint8_t>(Cast<uint32_t(__thiscall *)(void *, void *, void *)>(f)(&w, one, other)));
        }
    }, 1500);
}

DIFF_TEST(EdithObjModule7_UpdateSelectablePersons, 0x42cf90)
{
    Compare(ctx, 0x42cf90, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        const auto call = Cast<void(__thiscall *)(void *)>(f);
        call(w.module);
        call(w.module); // nobody new: nothing is said
        if (w.persons.empty()) return;
        // Another Sim in one's place, one more or fewer who can be selected, one whose definition is gone, or nobody left.
        Fake *const person = b.In(w.persons);
        Fake *const definition = Pointer<Fake>(Answer(person->object, 61));
        switch (b.Below(4)) {
        case 0:
            if (definition) definition->answers[28] ^= 1;
            break;
        case 1: person->answers[31] = b.Junk((person->answers[31] & 0xff) ? 0 : 1); break;
        case 2: person->object->answers[61] = 0; break;
        default:
            for (Fake *each : w.persons) each->answers[31] = b.Junk(0);
        }
        if (b.Chance(2)) w.selected = nullptr;
        call(w.module);
    }, 1500);
}

// As many as before: the same Sims through other persons, or one of them another Sim or without a definition.
DIFF_TEST(EdithObjModule7_SelectableListCompared, 0x42cf90)
{
    Compare(ctx, 0x42cf90, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        Module &m = *w.module;
        Tables t = MakeTables(b);
        for (auto *vector : {&m.mPersons, &m.mSelectablePersons}) AsRefVector(*vector).Clear();
        for (uint32_t i = 0, n = 1 + b.Below(4); i < n; ++i) {
            Fake *const person = MakePerson(b, t, false);
            person->answers[31] = b.Junk(1);
            person->answers[38] = b.Junk(1);
            Fake *const definition = Pointer<Fake>(Answer(person->object, 61));
            definition->name = std::string(1, static_cast<char>('a' + i));
            AsRefVector(m.mPersons).PushBack(person);
            Fake *const former = b.Make(t.person);
            former->object = b.Make(t.object);
            former->object->answers[61] = Word(definition);
            if (b.Chance(6)) {
                Fake *const another = b.Make(t.selector);
                another->answers[28] = definition->answers[28] + b.Below(2); // the same Sim if the guid is
                former->object->answers[61] = b.Chance(3) ? 0 : Word(another);
            }
            AsRefVector(m.mSelectablePersons).PushBack(b.Chance(3) ? person : former);
        }
        Cast<void(__thiscall *)(void *)>(f)(w.module);
    }, 600);
}

DIFF_TEST(EdithObjModule7_UpdateObjectGroups, 0x42c850)
{
    Compare(ctx, 0x42c850, [](void *f, World &w, Builder &, std::vector<uint32_t> &) {
        const auto call = Cast<void(__thiscall *)(void *, void *)>(f);
        call(w.module, nullptr);
        for (Fake *object : w.objects) call(w.module, object);
    }, 300);
}

DIFF_TEST(EdithObjModule7_OnWallChanged, 0x42c9d0)
{
    Compare(ctx, 0x42c9d0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        for (int walls = 0; walls < 4; ++walls) {
            const worldstructure::WallSegment segment = AnySegment(b);
            Cast<void(__thiscall *)(void *, const void *)>(f)(w.module, &segment);
        }
    }, 1500);
}

DIFF_TEST(EdithObjModule7_OnRoomChanged, 0x42cdb0)
{
    Compare(ctx, 0x42cdb0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        FillRoom(w, b);
        if (b.Chance(6)) *GameAddress<uint32_t>(0x10cc288) = 0;
        Cast<void(__thiscall *)(void *, uint32_t)>(f)(w.module, b.Chance(3) ? b.rng() : b.Below(20));
    }, 800);
}

// Every message, through the face at +4 as the message server calls it.
DIFF_TEST(EdithObjModule7_DoMessage, 0x426bb0)
{
    Compare(ctx, 0x426bb0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        const auto call = Cast<uint32_t(__thiscall *)(void *, void *)>(f);
        Tables t = MakeTables(b);
        Fake &message = *w.message;
        const uint32_t type = b.Of({0x2b4d18f6u, 0xb4cf313u, 0x2b4cf319u, 0xacu, 0xa9u, 0x9au, 0xa3u, 0xa3u, 0xa3u, 0x8bu, 0x8cu,
                                    0x8du, 0x1234u, 0x2b4cf31au, 0xffffffffu, 0x8au, 0xaau, 0x2b4d18f7u, 0u});
        message.answers[4] = type;
        for (const uint32_t slot : {8u, 13u, 18u, 23u}) message.answers[slot] = b.Junk(b.Below(3) ? 1 : 0);
        for (const uint32_t slot : {9u, 14u, 19u, 24u}) message.answers[slot] = b.Chance(3) ? 0 : b.rng();
        message.answers[15] = b.Chance(4) ? 0 : Word(b.Make(t.plain));
        Fake *changed = nullptr;
        if (type == 0x2b4d18f6) {
            FillRoom(w, b);
        } else if (type == 0xb4cf313 || type == 0x2b4cf319) {
            const bool added = type == 0xb4cf313;
            changed = b.Make(t.plain);
            Fake *const spec = b.Make(t.plain);
            changed->faces[added ? kWallAddIid : kWallRemoveIid] = spec;
            const worldstructure::WallSegment segment = AnySegment(b);
            for (uint8_t &byte : spec->spec) byte = static_cast<uint8_t>(b.rng());
            std::memcpy(spec->spec + (added ? 0xc : 4), &segment, sizeof(segment));
        } else if (type == 0xa3) {
            changed = b.Below(3) ? b.In(w.objects) : b.Make(t.plain);
            if (b.Chance(3)) changed->faces[kSelectorIid] = b.Make(t.selector);
        } else if ((type == 0x8b || type == 0x8c) && !w.server) {
            w.server = b.Make(t.server);
        }
        message.answers[32] = Word(changed);
        if (b.Chance(16)) message.faces.clear(); // not a standard message
        uint8_t *const target = w.storage + 4;
        r.push_back(static_cast<uint8_t>(call(target, &message)));
        if (b.Chance(16)) r.push_back(static_cast<uint8_t>(call(target, nullptr)));
    }, 4000);
}

DIFF_TEST(EdithObjModule7_Constructor, 0x421310)
{
    const HookSpec *const build = hookedtable::HookAt(0x421310), *const destroy = hookedtable::HookAt(0x4221b0);
    if (!build || !destroy) return ctx.Fail("no hook row");
    Memory memory;
    const auto run = [&](void *construct, void *destruct, uint8_t pattern) {
        Built built;
        alignas(Module) static uint8_t storage[sizeof(Module)];
        std::memset(storage, pattern, sizeof(storage));
        difftest::AllocationCounter heap;
        const void *const result = Cast<void *(__thiscall *)(void *)>(construct)(storage);
        built.blocks = heap.Blocks();
        built.bytes = heap.Bytes();
        built.allocations = heap.Allocations();
        {
            const difftest::NotCounted notCounted;
            built.words.push_back(result == storage);
            Describe(built, storage);
        }
        Cast<void(__thiscall *)(void *)>(destruct)(storage);
        heap.Stop();
        built.left = heap.Blocks() | heap.Bytes();
        return built;
    };
    for (const uint8_t pattern : {uint8_t{0xcd}, uint8_t{0}, uint8_t{0x5a}})
        CompareBuilt(ctx, "constructor", run(ctx.Original<void *>(0x421310), ctx.Original<void *>(0x4221b0), pattern),
                     run(build->replacement, destroy->replacement, pattern));
}

// A module made on the heap, deleted again through slot 108 of the table it carries.
DIFF_TEST(EdithObjModule7_Create, 0x427900)
{
    const HookSpec *const hook = hookedtable::HookAt(0x427900);
    if (!hook) return ctx.Fail("no hook row");
    Memory memory;
    const auto run = [&](void *create) {
        Built built;
        difftest::AllocationCounter heap;
        auto *const module = Cast<Module *(__cdecl *)()>(create)();
        built.blocks = heap.Blocks();
        built.bytes = heap.Bytes();
        built.allocations = heap.Allocations();
        {
            const difftest::NotCounted notCounted;
            // What the block held before is the heap's business.
            std::memset(module->mPadBeforeLoadVersion, 0, sizeof(module->mPadBeforeLoadVersion));
            std::memset(module->mPadBeforeObjects, 0, sizeof(module->mPadBeforeObjects));
            std::memset(module->mPadBeforeModules, 0, sizeof(module->mPadBeforeModules));
            Describe(built, reinterpret_cast<uint8_t *>(module));
        }
        void *const *const table = Pointer<void *>(built.tables[0]);
        Cast<void *(__thiscall *)(void *, uint32_t)>(table[108])(module, 1);
        heap.Stop();
        built.left = heap.Blocks() | heap.Bytes();
        return built;
    };
    CompareBuilt(ctx, "Create", run(ctx.Original<void *>(0x427900)), run(hook->replacement));
}

// Each virtual member is in the slot where the game's table holds the function it replaces.
DIFF_TEST(EdithObjModule7_Slots, 0x421310)
{
    const SlotRow rows[] = {
        ROW(0, 0x42a6e0, QueryInterface),
        ROW(1, 0x423130, AddRef),
        ROW(2, 0x42a9b0, Release),
        ROW(3, 0x428650, Init),
        ROW(4, 0x42bb40, Shutdown),
        ROW(5, 0x42b370, SaveLot),
        ROW(6, 0x4292d0, LoadObjects),
        ROW(7, 0x42bd00, StepLoadObjects),
        ROW(8, 0x42d270, RefreshSingletonObjects),
        ROW(9, 0x428730, Reset),
        ROW(10, 0x429a70, RunPostLoadPass),
        ROW(11, 0x423600, AddModule),
        ROW(12, 0x423700, QueryModule),
        ROW(13, 0x4239e0, RemoveModule),
        ROW(14, 0x422d70, AddObject),
        ROW(15, 0x4258e0, CreateObjectInterface),
        ROW(16, 0x429310, CreateObject),
        ROW(17, 0x428810, DeleteObject),
        ROW(18, 0x423150, DeleteObjectDeferred),
        ROW(19, 0x4234d0, RequestObjectDelete),
        ROW(20, 0x428c10, DeleteObjectsOutsideLot),
        ROW(21, 0x427630, FlushPendingDeletes),
        ROW(22, 0x4285b0, HasUnidentified1A68Entries),
        ROW(23, 0x422d90, DeleteObjectsOfGuid),
        ROW(24, 0x4267d0, RemoveAllObjects),
        ROW(25, 0x42a4d0, TickEnded),
        ROW(26, 0x429840, NewMinute),
        ROW(27, 0x428600, NewHour),
        ROW(28, 0x4267a0, NewDay),
        ROW(29, 0x4281f0, FindObject),
        ROW(30, 0x4283f0, FindUsableObject),
        ROW(31, 0x428220, GetObjectList),
        ROW(32, 0x427e50, GetObjectGroup),
        ROW(33, 0x428230, GetAllObjectsVector),
        ROW(34, 0x428100, GetObjectsOfDefinition),
        ROW(35, 0x42cf90, UpdateSelectablePersons),
        ROW(36, 0x4287a0, AnyoneAwake),
        ROW(37, 0x42bad0, UnidentifiedSlot37),
        ROW(38, 0x428630, IsBuildModeOnly),
        ROW(39, 0x428350, GetSelectedPerson),
        ROW(40, 0x42b700, SetSelectedPerson),
        ROW(41, 0x423560, SelectNextPerson),
        ROW(42, 0x4281a0, FindObjectWithGuid),
        ROW(43, 0x4282e0, FindPersonByGuid),
        ROW(44, 0x4281e0, GetObjectCount),
        ROW(45, 0x4283e0, GetPersons),
        ROW(46, 0x428340, GetSelectablePersons),
        ROW(47, 0x4284b0, GetUnidentified1A88),
        ROW(48, 0x428240, GetInteractionGroups),
        ROW(49, 0x427550, GetInteractionGroupCounts),
        ROW(50, 0x4252f0, TryQueuedActionsWith),
        ROW(51, 0x4292a0, NotifyObjectsOfEvent13),
        ROW(52, 0x4280d0, GetRoutingSlots),
        ROW(53, 0x428330, GetRoomConnectivityGraph),
        ROW(54, 0x424180, BroadcastTreeEvent),
        ROW(55, 0x424240, BroadcastLotEvent),
        ROW(56, 0x4243b0, BroadcastTokenEvent),
        ROW(57, 0x4246e0, BroadcastLotTokenEvent),
        ROW(58, 0x42c310, RegisterMessageHandler),
        ROW(59, 0x42c3e0, UnregisterMessageHandler),
        ROW(60, 0x42b500, RunObjectEventTree),
        ROW(61, 0x42a740, ReadObjectRef),
        ROW(62, 0x42d500, WriteObjectRef),
        ROW(63, 0x42a970, ReadPersonRef),
        ROW(64, 0x42d5b0, WritePersonRef),
        ROW(65, 0x425590, ComputeLotObjectMetrics),
        ROW(66, 0x427580, AccumulateUnidentifiedCounts),
        ROW(67, 0x426a90, AddUnidentified1A44Entry),
        ROW(68, 0x4272b0, RemoveUnidentified1A44Entry),
        ROW(69, 0x428750, HasUnidentified1A44Entries),
        ROW(70, 0x427e20, CopyUnidentified1A44Entries),
        ROW(71, 0x42b6c0, SetObjectStateValue),
        ROW(72, 0x4253b0, RestoreObjectStateValue),
        ROW(73, 0x4280e0, GetObjectStateValue),
        ROW(74, 0x42b9b0, SetObjectStateFlags),
        ROW(75, 0x4283c0, TestObjectStateFlags),
        ROW(76, 0x427dd0, FindObjectDialog),
        ROW(77, 0x427480, CreateObjectDialog),
        ROW(78, 0x4273a0, OpenObjectDialog),
        ROW(79, 0x428760, HasPendingUnidentifiedEntry),
        ROW(80, 0x42b9a0, SetDialogChecksEnabled),
        ROW(81, 0x4283b0, GetDialogChecksEnabled),
        ROW(82, 0x4284c0, GetTileWallMask),
        ROW(83, 0x429870, FindObjectGroupById),
        ROW(84, 0x4266a0, CreateObjectGroup),
        ROW(85, 0x426a40, RemoveObjectGroup),
        ROW(86, 0x4250c0, CollectSubtreeObjectIds),
        ROW(87, 0x423b30, StoreObjectRecords),
        ROW(88, 0x425af0, LoadObjectFromRecords),
        ROW(89, 0x427e60, ReadObjectRecordIds),
        ROW(90, 0x42a9e0, DeleteObjectRecords),
        ROW(91, 0x1413e0, UnidentifiedSlot91),
        ROW(92, 0x1413e0, UnidentifiedSlot92),
        ROW(93, 0x42b9f0, ReloadRoutingSlots),
        ROW(94, 0x4236f0, RemoveAllModules),
        ROW(95, 0x4237d0, CreateObjectInModules),
        ROW(96, 0x423820, AddTSObjectToModules),
        ROW(97, 0x423850, FlushModules),
        ROW(98, 0x4237a0, UnidentifiedModuleSlot6),
        ROW(99, 0x4239b0, RemoveTSObjectFromModules),
        ROW(100, 0x423900, UnidentifiedModuleSlot8),
        ROW(101, 0x423930, UnidentifiedModuleSlot9),
        ROW(102, 0x423880, UnidentifiedModuleSlot10),
        ROW(103, 0x423970, UnidentifiedModuleSlot11),
        ROW(104, 0x4238c0, UnidentifiedModuleSlot12),
        ROW(105, 0x427750, FlushFlaggedDeletes),
        ROW(106, 0x4284e0, NotifyIfNoSelectablePersons),
        ROW(107, 0x4298c0, UpdateObjectDialogs),
        ROW(109, 0x427960, GetSaveChunkTag),
        ROW(110, 0x42ea30, LoadObjectIndex),
        ROW(111, 0x42ee60, WriteObjectIndex),
        ROW(112, 0x42ebf0, SaveObjectsToFileRef),
        ROW(113, 0x42e610, ReadModuleData),
        ROW(114, 0x42ec30, WriteModuleData),
        ROW(115, 0x42a770, LoadObjectGroups),
        ROW(116, 0x42d530, SaveObjectGroups),
        ROW(117, 0x425560, ClearObjectGroups),
        ROW(118, 0x425190, NotifySlottedObjects),
    };
    void *const *const game = shape::GameVTable(kVTable);
    std::set<unsigned> covered;
    for (const SlotRow &row : rows) {
        ++ctx.cases;
        covered.insert(row.slot);
        uint32_t offset = ~0u;
        if (game[row.slot] != GameAddress<void>(row.rva)) ctx.Fail("slot %u of the game's table is not 0x%x", row.slot, row.rva);
        if (!shape::VcallThunkOffset(row.thunk, &offset) || offset != row.slot * 4)
            ctx.Fail("0x%x: ours is at +0x%x, the game's in slot %u", row.rva, offset, row.slot);
    }
    if (covered.size() != kSlots - 1) ctx.Fail("%zu of %u slots checked", covered.size(), kSlots - 1); // 108: the destructor
    if (game[108] != GameAddress<void>(0x422860)) ctx.Fail("slot 108 is not the deleting destructor");

    const uint32_t targets[kTargetSlots] = {0x42a729, 0x42313e, 0x42a9ce, 0x426bb0};
    for (unsigned slot = 0; slot < kTargetSlots; ++slot)
        if (shape::SlotOf(kTargetVTable, kTargetSlots, targets[slot]) != slot) ctx.Fail("target face slot %u", slot);
    uint32_t offset = ~0u;
    if (!shape::VcallThunkOffset(shape::MemberCodeWord(&cIGZMessageTarget2::DoMessage), &offset) || offset != 3 * 4)
        ctx.Fail("DoMessage is at +0x%x of our target face", offset);
}

// Our own tables run our members: the slots 91 and 92 (0x1413e0, folded over many classes) answer the module itself, and each
// face finds the other.
DIFF_TEST(EdithObjModule7_OwnTables, 0x421310)
{
    Memory memory;
    const std::unique_ptr<Module> module(Module::Create());
    cIEdithObjectModule *const face = module.get();
    cIGZMessageTarget2 *const target = module.get();
    ++ctx.cases;
    if (face->UnidentifiedSlot91() != face || face->UnidentifiedSlot92() != face) ctx.Fail("slots 91 and 92");
    void *out = nullptr;
    if (!target->QueryInterface(Module::kIid, &out) || out != face) ctx.Fail("the module's face");
    if (!face->QueryInterface(Module::kMessageTargetIid, &out) || out != target) ctx.Fail("the target's face");
    if (module->mRefCount != 2) ctx.Fail("%u references", module->mRefCount);
    module->mRefCount = 0;
    if (target->DoMessage(nullptr)) ctx.Fail("no message was taken");
}
