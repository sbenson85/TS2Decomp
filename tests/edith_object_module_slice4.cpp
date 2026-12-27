// Differential tests for cEdithObjectModule's removal and table slots (lane 261222t,
// src/simantics/cEdithObjectModuleSlice4.cpp): slots 4, 24, 34, 48, 58, 59, 70, 82, 84, 85 and the helpers 0x42b090,
// 0x42c5a0 and 0x42ab40 (0x428259 is slot 48's second half, reached by its jl at 0x42824f).
//
// Both sides run the same call on the same seeded module: the original by RVA, ours through the installed hook row. The
// module's members are real std containers in the layouts the module declares; the module's own slots and every object it
// reaches are fakes whose slots log who was asked, the slot and the arguments (answers carry junk above the width read,
// and slots the original asks twice answer differently the second time). The slots that change or announce something
// also log a digest of the module's containers, so a changed order of removal shows. Compared: the result, the log, the
// reference counts and every container afterwards.
//
// Narrowing (docs/verification.md), each something the original dereferences or indexes without a test:
// - the removed object is non-null and numbered 1..count of the objects vector (0x42ab74, 0x42ab94), so ids above
//   0x7fff do not occur and slot 24's sign extension of the announced id (cwde at 0x426943) is not exercised;
// - a listed object slot 24 takes from the list is the one its number's slot holds, or the list's node holds null (the
//   loop at 0x4268d0..0x426985 ends only when 0x42ab40 takes the object out of the list);
// - the +0x1aa0 entries are non-null (0x42af80..0x42af84), the +0x1a68 vectors found for a removed object's definition
//   are non-null (0x42af3d), the object's definition info is non-null (0x42af05..0x42af09);
// - the message server and message are non-null (slot 24: 0x426950; slot 58: 0x42c343);
// - slot 58's object is non-null (0x42c367);
// - slot 48's life stage is not negative (0x42824c..0x42824f compare only the upper bound, signed).
#include "code_patch.h"
#include "difftest.h"
#include "hooked_table.h"

#include "gz/cIGZString.h"
#include "rz/MessageIdSet.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZString.h"
#include "simantics/PrimSpatialHelpers.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cTSObjectGroup.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <windows.h>

namespace {

constexpr uint32_t kFakeSlots = 210;
constexpr uint32_t kPersonIid = 0x5a69d3d5;
constexpr uint32_t kObjects = 8, kTables = 3, kGroups = 57;

struct Fake {
    void **vt = nullptr;
    uint32_t id = 0;
    int32_t refs = 1;
    std::map<uint32_t, uint32_t> answers; // by slot
    std::map<uint32_t, uint32_t> second;  // by slot: the answer from the second call on
    std::map<uint32_t, uint32_t> calls;
    std::set<uint32_t> provides; // a table entry's (lifeStage * 16 + function)
};

struct Vt {
    void *slot[kFakeSlots]{};
};

using Module = cEdithObjectModule;
using ListedObjects = std::list<ifaces::cTSObject *, GZServiceAllocator<ifaces::cTSObject *>>;
using OpaqueList = std::list<void *, GZServiceAllocator<void *>>;
using ObjectIdList = std::vector<int16_t>;
using Counted = std::vector<cRZAutoRefCount<cIGZUnknown>>;
using Instances = std::vector<cRZAutoRefCount<cIGZUnknown>, GZServiceAllocator<cRZAutoRefCount<cIGZUnknown>>>;
using InstancesByGuid = std::map<int, ServiceRefVector *>;
using GroupMap = std::map<int, cRZAutoRefCount<cITSObjectGroup>>;
using HandlersByObject = std::unordered_map<int32_t, cRZString>;
using HandlersByMessage = std::unordered_map<uint32_t, HandlersByObject>;
using MessageIdsByObject = std::unordered_map<int32_t, std::unordered_set<uint32_t>>;
static_assert(sizeof(Instances) == sizeof(ServiceRefVector), "counted service vector layout");

template <class T, class Layout> T &At(Layout &layout)
{
    static_assert(sizeof(T) == sizeof(Layout), "layout");
    return reinterpret_cast<T &>(layout);
}

struct World;
World *gW = nullptr;

struct World {
    alignas(Module) uint8_t storage[sizeof(Module)]{};
    Module *module = nullptr;
    std::deque<Fake> fakes;
    std::deque<Vt> tables;
    std::vector<uint32_t> log;
    void *numbers[kObjects]{};
    std::vector<Module::ObjectGroup> groups;
    ServiceRefVector out{};
    Module::InteractionRangeList ranges;
    bool built = false;

    Fake *server = nullptr, *globals = nullptr, *definitions = nullptr;
    std::vector<Fake *> objects;    // by number - 1
    std::vector<Fake *> persons;    // by number - 1, may be null
    std::vector<Fake *> strangers;  // objects in no number slot
    Fake *table[kTables]{};
    // The tree tables: in one array, so their address order (the order 0x42b090 walks them) is the same on both sides.
    Fake trees[kTables];
    std::map<int32_t, Fake *> groupFakes;

    uint32_t IdOf(const void *p) const
    {
        if (!p) return 0;
        const auto *at = static_cast<const uint8_t *>(p);
        if (at >= storage && at < storage + sizeof(storage)) return 0x80000000u + static_cast<uint32_t>(at - storage);
        for (const Fake &f : fakes)
            if (p == &f) return f.id;
        for (const Fake &f : trees)
            if (p == &f) return f.id;
        const auto *tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
        if (p >= tib->StackLimit && p < tib->StackBase) return 0x57ac57ac;
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
    }
    uint32_t Arg(uint32_t value) const { return IdOf(reinterpret_cast<void *>(static_cast<uintptr_t>(value))); }
    void Log(std::initializer_list<uint32_t> words) { log.insert(log.end(), words); }
    void Text(std::vector<uint32_t> &into, const char *text) const
    {
        for (; *text; ++text) into.push_back(static_cast<uint8_t>(*text));
        into.push_back(0xe0f);
    }

    void Dump(std::vector<uint32_t> &s) const;
    void Digest()
    {
        std::vector<uint32_t> s;
        Dump(s);
        uint32_t hash = 0x811c9dc5;
        for (const uint32_t word : s) hash = (hash ^ word) * 0x1000193;
        log.push_back(hash);
    }
    ~World();
};

void World::Dump(std::vector<uint32_t> &s) const
{
    Module &m = *module;
    auto vectorOf = [&](auto &vector) {
        s.push_back(static_cast<uint32_t>(vector.size()));
        for (const auto &element : vector) s.push_back(IdOf(element.Get()));
    };
    for (void *slot : numbers) s.push_back(IdOf(slot));
    s.push_back(static_cast<uint32_t>(m.mObjectsEnd - m.mObjectsBegin));
    s.push_back(static_cast<uint32_t>(At<std::vector<uint32_t>>(m.mObjectStates).size()));
    const auto &listed = At<ListedObjects>(m.mObjectList);
    s.push_back(static_cast<uint32_t>(listed.size()));
    for (const auto *object : listed) s.push_back(IdOf(object));
    for (ObjectIdList *ids : {&At<ObjectIdList>(m.mPendingDeletes), &At<ObjectIdList>(m.mFlaggedForDelete)}) {
        s.push_back(static_cast<uint32_t>(ids->size()));
        for (const int16_t number : *ids) s.push_back(static_cast<uint16_t>(number));
    }
    vectorOf(At<Counted>(m.mPersons));
    vectorOf(At<Counted>(m.mSelectablePersons));
    vectorOf(At<Counted>(m.mObjectsOfKinds0d12));
    const auto &entries = At<std::vector<void *>>(m.mLotChangeBlockers);
    s.push_back(static_cast<uint32_t>(entries.size()));
    for (void *entry : entries) s.push_back(IdOf(entry));
    s.push_back(static_cast<uint32_t>(At<std::vector<void *>>(m.mObjectDialogs).size()));
    s.push_back(m.mInitialized);
    s.push_back(IdOf(m.mObjectIndexRecord));
    s.push_back(static_cast<uint32_t>(At<OpaqueList>(m.mUnreadObjects).size()));
    const auto &instances = At<InstancesByGuid>(m.mInstancesByGuid);
    s.push_back(static_cast<uint32_t>(instances.size()));
    for (const auto &[guid, vector] : instances) {
        s.push_back(static_cast<uint32_t>(guid));
        if (!vector) {
            s.push_back(~0u);
            continue;
        }
        vectorOf(reinterpret_cast<Instances &>(*vector));
    }
    for (const Module::ObjectGroup &group : groups) {
        s.push_back(static_cast<uint32_t>(group.size()));
        for (const auto &member : group) s.push_back(IdOf(member.Get()));
    }
    const auto &byId = At<GroupMap>(m.mObjectGroupsById);
    s.push_back(static_cast<uint32_t>(byId.size()));
    for (const auto &[id, group] : byId) {
        s.push_back(static_cast<uint32_t>(id));
        bool fake = false;
        for (const Fake &f : fakes) fake |= static_cast<const void *>(&f) == group.Get();
        if (fake || !group) {
            s.push_back(IdOf(group.Get()));
        } else {
            const auto *const made = static_cast<const cTSObjectGroup *>(group.Get());
            s.push_back(made->mRefCount);
            s.push_back(static_cast<uint32_t>(made->mMembers.size()));
        }
    }
    for (auto &row : m.mInteractionGroups) {
        for (auto &map : row) {
            const auto &group = At<Module::InteractionGroup>(map);
            s.push_back(static_cast<uint32_t>(group.size()));
            for (const auto &[object, list] : group) {
                s.push_back(IdOf(object.Get()));
                s.push_back(static_cast<uint32_t>(list.size()));
                s.insert(s.end(), list.begin(), list.end());
            }
        }
    }
    const auto &ids = At<std::set<uint32_t>>(m.mMessageIds);
    s.push_back(static_cast<uint32_t>(ids.size()));
    s.insert(s.end(), ids.begin(), ids.end());
    const auto &byMessage = At<HandlersByMessage>(m.mMessageHandlers);
    s.push_back(static_cast<uint32_t>(byMessage.size()));
    for (const auto &[message, handlers] : byMessage) {
        s.push_back(message);
        s.push_back(static_cast<uint32_t>(handlers.size()));
        for (const auto &[object, name] : handlers) {
            s.push_back(static_cast<uint32_t>(object));
            s.push_back(name.mRefCount);
            Text(s, name.ToChar());
        }
    }
    const auto &byObject = At<MessageIdsByObject>(m.mObjectMessageIds);
    s.push_back(static_cast<uint32_t>(byObject.size()));
    for (const auto &[object, messages] : byObject) {
        s.push_back(static_cast<uint32_t>(object));
        s.push_back(static_cast<uint32_t>(messages.size()));
        s.insert(s.end(), messages.begin(), messages.end());
    }
}

// Runs under the stand-ins and with gW null: the fakes only count.
World::~World()
{
    if (!built) return;
    Module &m = *module;
    for (auto &[guid, vector] : At<InstancesByGuid>(m.mInstancesByGuid)) {
        if (!vector) continue;
        vector->ReleaseAndFree();
        delete vector;
    }
    std::destroy_at(&At<OpaqueList>(m.mUnreadObjects));
    std::destroy_at(&At<std::vector<uint32_t>>(m.mObjectStates));
    std::destroy_at(&At<ListedObjects>(m.mObjectList));
    std::destroy_at(&At<std::vector<void *>>(m.mLotChangeBlockers));
    std::destroy_at(&At<ObjectIdList>(m.mPendingDeletes));
    std::destroy_at(&At<ObjectIdList>(m.mFlaggedForDelete));
    std::destroy_at(&At<InstancesByGuid>(m.mInstancesByGuid));
    std::destroy_at(&At<Counted>(m.mPersons));
    std::destroy_at(&At<Counted>(m.mSelectablePersons));
    std::destroy_at(&At<Counted>(m.mObjectsOfKinds0d12));
    std::destroy_at(&At<std::vector<void *>>(m.mObjectDialogs));
    std::destroy_at(&At<std::set<uint32_t>>(m.mMessageIds));
    std::destroy_at(&At<GroupMap>(m.mObjectGroupsById));
    std::destroy_at(&At<MessageIdsByObject>(m.mObjectMessageIds));
    std::destroy_at(&At<HandlersByMessage>(m.mMessageHandlers));
    for (auto &row : m.mInteractionGroups)
        for (auto &map : row) std::destroy_at(&At<Module::InteractionGroup>(map));
    ranges = {};
    out.ReleaseAndFree();
}

uint32_t Word(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
template <class T> T *Pointer(uint32_t word) { return reinterpret_cast<T *>(static_cast<uintptr_t>(word)); }
uint32_t Answer(Fake *self, uint32_t slot)
{
    const uint32_t call = self->calls[slot]++;
    if (call > 0) {
        const auto again = self->second.find(slot);
        if (again != self->second.end()) return again->second;
    }
    const auto found = self->answers.find(slot);
    return found == self->answers.end() ? 0 : found->second;
}

// ---- generic slots ----
template <uint32_t S> uint32_t __fastcall F0(Fake *self, void *)
{
    gW->Log({self->id, S});
    return Answer(self, S);
}
template <uint32_t S> uint32_t __fastcall F1(Fake *self, void *, uint32_t a)
{
    gW->Log({self->id, S, gW->Arg(a)});
    return Answer(self, S);
}
// The counting slots also run while the fixture is torn down (gW null).
uint32_t __fastcall AddRefSlot(Fake *self, void *)
{
    if (gW) gW->Log({self->id, 1});
    return ++self->refs;
}
uint32_t __fastcall ReleaseSlot(Fake *self, void *)
{
    if (gW) gW->Log({self->id, 2});
    return --self->refs;
}
uint32_t __fastcall QuerySlot(Fake *self, void *, uint32_t iid, void **out)
{
    gW->Log({self->id, 0, iid});
    Fake *const face = Pointer<Fake>(self->answers[0]);
    if (iid != kPersonIid || !face) return 0x100;
    *out = face;
    ++face->refs;
    return 1;
}
uint32_t __fastcall SetFlagsSlot(Fake *self, void *, uint32_t mask, uint32_t on)
{
    gW->Log({self->id, 26, mask, on & 0xff});
    gW->Digest();
    return 0;
}
uint32_t __fastcall RemoveFromContainerSlot(Fake *self, void *, uint32_t flag, uint32_t partOnly)
{
    gW->Log({self->id, 175, flag, partOnly});
    gW->Digest();
    return 0;
}
uint32_t __fastcall DetachSlot(Fake *self, void *)
{
    gW->Log({self->id, 200});
    gW->Digest();
    return 0;
}
uint32_t __fastcall ProvidesSlot(Fake *self, void *, uint32_t function, uint32_t lifeStage)
{
    gW->Log({self->id, 56, function, lifeStage});
    // Only the low byte counts.
    return self->provides.count(lifeStage * 16 + function) ? 0x5a01u : 0x5a00u;
}
uint32_t __fastcall DialogRemoveSlot(Fake *self, void *)
{
    gW->Log({self->id, 9});
    gW->Digest();
    return 0;
}

// ---- the module's own slots ----
uint32_t __fastcall UnidentifiedSlot35(void *, void *)
{
    gW->Log({35});
    gW->Digest();
    return 0;
}
// Takes the first of the entry out, as the module's slot does.
uint32_t __fastcall ModuleRemoveEntry(void *, void *, uint32_t entry)
{
    gW->Log({68, gW->Arg(entry)});
    gW->Digest();
    auto &entries = At<std::vector<void *>>(gW->module->mLotChangeBlockers);
    const auto found = std::find(entries.begin(), entries.end(), Pointer<void>(entry));
    if (found != entries.end()) entries.erase(found);
    return 0;
}
uint32_t __fastcall ModuleFindGroup(void *, void *, uint32_t id)
{
    gW->Log({83, id});
    const auto found = gW->groupFakes.find(static_cast<int32_t>(id));
    return found == gW->groupFakes.end() ? 0 : Word(found->second);
}
uint32_t __fastcall ModuleRemoveGroup(void *, void *, uint32_t id)
{
    gW->Log({85, id});
    gW->Digest();
    return 0;
}
uint32_t __fastcall ModuleRemoveModules(void *, void *)
{
    gW->Log({94});
    gW->Digest();
    return 0;
}
uint32_t __fastcall ModuleRemoveFromModules(void *, void *, uint32_t object)
{
    gW->Log({99, gW->Arg(object)});
    gW->Digest();
    return 0;
}
uint32_t __fastcall ModuleClearGroups(void *, void *)
{
    gW->Log({117});
    gW->Digest();
    return 0;
}

// ---- the message server ----
uint32_t __fastcall SendSlot(Fake *self, void *, const uint32_t *message)
{
    gW->Log({self->id, 3});
    for (int i = 1; i < 11; ++i) gW->Log({message[i]});
    gW->Digest();
    return 0;
}
uint32_t __fastcall AddNotificationSlot(Fake *self, void *, uint32_t target, uint32_t message)
{
    gW->Log({self->id, 5, gW->Arg(target), message});
    gW->Digest();
    return 0;
}

// ---- stand-ins ----
void *__cdecl StandMalloc(uint32_t bytes)
{
    void *const block = HeapAlloc(GetProcessHeap(), 0, bytes);
    std::memset(block, 0xcd, bytes);
    return block;
}
void __cdecl StandFree(void *block)
{
    if (block) HeapFree(GetProcessHeap(), 0, block);
}
void *__cdecl StandServer()
{
    gW->Log({0x5e7});
    return gW->server;
}
void __fastcall StandRemoveNotifications(MessageIdSet *ids, void *, void *target, void *server)
{
    gW->Log({0x1c081e, gW->IdOf(ids), gW->IdOf(target), gW->IdOf(server), static_cast<uint32_t>(ids->size())});
    gW->log.insert(gW->log.end(), ids->begin(), ids->end());
    gW->Digest();
}
uint32_t __cdecl StandWallMask(const uint8_t *tile, int32_t direction)
{
    gW->Log({0x546af0, gW->IdOf(tile), static_cast<uint32_t>(direction)});
    return 0x9a000000u ^ static_cast<uint32_t>(direction) ^ (tile ? tile[0] : 0);
}

// The image's cached-service cells, restored when the test ends.
struct Cells {
    static constexpr uint32_t kRva[] = {0x10cc288, 0x10c95d4, 0x10c95d8};
    uint32_t saved[std::size(kRva)];
    alignas(8) uint8_t allocator[16]{};
    Cells()
    {
        for (size_t i = 0; i < std::size(kRva); ++i) saved[i] = *GameAddress<uint32_t>(kRva[i]);
        // The allocator service with the game's own table (slots 3 and 4 forward to RZMemory).
        const uint32_t table = Word(GameAddress<void>(0xda3cd4));
        std::memcpy(allocator, &table, 4);
        *GameAddress<uint32_t>(0x10c95d4) = Word(allocator);
        *GameAddress<int32_t>(0x10c95d8) = INT32_MIN;
    }
    ~Cells()
    {
        for (size_t i = 0; i < std::size(kRva); ++i) *GameAddress<uint32_t>(kRva[i]) = saved[i];
    }
};

struct StandIns {
    Cells cells;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &StandMalloc};
    shape::StandIn free{0x1be3a1, &RZMemory::Free, &StandFree};
    shape::StandIn server{0x9c5a89, &GetCachedMessageServer, &StandServer};
    shape::StandIn notifications{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemoveNotifications};
    shape::StandIn wallMask{0x546af0, &primspatial::SpatialChecks::GetTileWallMask, &StandWallMask};
};

// ---- the fixture ----
struct Builder {
    World &w;
    std::mt19937 &rng;

    uint32_t Junk(uint32_t low, uint32_t mask = 0xff) { return (static_cast<uint32_t>(rng()) & ~mask) | (low & mask); }
    bool Chance(uint32_t oneIn) { return rng() % oneIn == 0; }
    uint32_t Below(uint32_t n) { return rng() % n; }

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

#define SLOT(table, fn, n) (table)->slot[n] = reinterpret_cast<void *>(&fn)

struct Tables {
    Vt *object, *info, *person, *table, *entry, *dialog, *group, *plain, *server, *globals, *definitions, *selector;
};

Tables MakeTables(Builder &b)
{
    Tables t{};
    for (Vt **at = &t.object; at <= &t.selector; ++at) *at = b.Table();
    SLOT(t.object, SetFlagsSlot, 26);
    SLOT(t.object, F0<47>, 47);
    SLOT(t.object, F0<57>, 57);
    SLOT(t.object, F0<61>, 61);
    SLOT(t.object, F1<87>, 87);
    SLOT(t.object, F0<98>, 98);
    SLOT(t.object, RemoveFromContainerSlot, 175);
    SLOT(t.object, DetachSlot, 200);
    SLOT(t.info, F0<28>, 28);
    SLOT(t.info, F1<29>, 29);
    SLOT(t.table, F0<8>, 8);
    SLOT(t.table, F0<9>, 9);
    SLOT(t.table, F1<12>, 12);
    SLOT(t.entry, ProvidesSlot, 56);
    SLOT(t.dialog, DialogRemoveSlot, 9);
    SLOT(t.dialog, F0<12>, 12);
    SLOT(t.group, F1<6>, 6);
    SLOT(t.group, F0<8>, 8);
    SLOT(t.server, SendSlot, 3);
    SLOT(t.server, AddNotificationSlot, 5);
    SLOT(t.globals, F0<24>, 24);
    SLOT(t.definitions, F0<10>, 10);
    SLOT(t.definitions, F1<13>, 13);
    SLOT(t.selector, F1<62>, 62);
    SLOT(t.selector, F0<63>, 63);
    return t;
}

const int32_t kGuids[] = {-3, 0, 5, 7, 100, INT32_MIN};
const uint32_t kMessages[] = {0, 1, 0x82, 0x90000001u, 17, 18, 19, 20, 21, 22, 23, 24};
const char *const kNames[] = {"", "tree", "a much longer behaviour tree name than the small buffer"};

// Object ids as slots 58 and 59 see them: the numbers of the listed objects and some with the top bit set.
uint32_t HandlerId(Builder &b) { return b.Chance(3) ? 0x8000 + b.Below(4) : 1 + b.Below(kObjects + 2); }
int32_t Signed16(uint32_t id) { return static_cast<int16_t>(id); }

Fake *MakeObject(Builder &b, Tables &t, World &w, uint32_t number)
{
    Fake *const o = b.Make(t.object);
    o->answers[47] = b.Junk(number, 0xffff);
    o->answers[57] = b.Chance(3) ? ~0u : b.Below(5);
    Fake *const info = b.Make(t.info);
    info->answers[28] = static_cast<uint32_t>(kGuids[b.Below(std::size(kGuids))]);
    info->answers[29] = b.Chance(3) ? 0 : Word(w.table[b.Below(kTables)]);
    o->answers[61] = Word(info);
    o->answers[87] = b.Chance(3) ? 0 : Word(w.table[b.Below(kTables)]);
    static const uint32_t kKinds[] = {0x12, 0xd, 0xc, 2, 0x13};
    o->answers[98] = kKinds[b.Below(std::size(kKinds))];
    return o;
}

template <class T> void Shuffle(std::vector<T> &v, Builder &b)
{
    for (size_t i = v.size(); i > 1; --i) std::swap(v[i - 1], v[b.Below(static_cast<uint32_t>(i))]);
}

std::unique_ptr<World> Build(uint32_t seed)
{
    auto world = std::make_unique<World>();
    World &w = *world;
    std::mt19937 rng(seed * 2654435761u + 7);
    Builder b{w, rng};
    w.module = reinterpret_cast<Module *>(w.storage);
    Module &m = *w.module;
    Tables t = MakeTables(b);

    Vt *const moduleTable = b.Table();
    SLOT(moduleTable, UnidentifiedSlot35, 35);
    SLOT(moduleTable, ModuleRemoveEntry, 68);
    SLOT(moduleTable, ModuleFindGroup, 83);
    SLOT(moduleTable, ModuleRemoveGroup, 85);
    SLOT(moduleTable, ModuleRemoveModules, 94);
    SLOT(moduleTable, ModuleRemoveFromModules, 99);
    SLOT(moduleTable, ModuleClearGroups, 117);
    void **const table = moduleTable->slot;
    std::memcpy(w.storage, &table, 4);

    w.server = b.Make(t.server);
    w.globals = b.Make(t.globals);
    w.definitions = b.Make(t.definitions);
    w.globals->answers[24] = Word(w.definitions);
    w.definitions->answers[10] = b.Chance(8) ? ~0u : b.Below(4);
    // The selectors, asked in order.
    std::vector<Fake *> selectors;
    for (uint32_t i = 0; i < 3; ++i) {
        Fake *const selector = b.Make(t.selector);
        selector->answers[63] = b.Junk(b.Below(2));
        selectors.push_back(selector);
    }
    w.definitions->answers[13] = Word(selectors[0]);
    w.definitions->second[13] = Word(selectors[1 + b.Below(2)]);

    // Tree tables and their entries (a table answers the same entry for every position but the second time).
    for (uint32_t i = 0; i < kTables; ++i) {
        Fake *const tree = &w.trees[i];
        tree->vt = t.table->slot;
        tree->id = 0x900 + i;
        static const uint32_t kTableAnswers[] = {~0u, 0, 1, 5};
        tree->answers[8] = kTableAnswers[b.Chance(2) ? 2 + b.Below(2) : b.Below(4)];
        tree->answers[9] = b.Chance(8) ? ~0u : b.Below(3);
        for (uint32_t which = 0; which < 2; ++which) {
            Fake *const entry = b.Make(t.entry);
            for (uint32_t n = b.Below(4); n > 0; --n)
                entry->provides.insert(b.Below(Module::kLifeStageCount) * 16 + b.Below(Module::kObjectFunctionCount));
            if (b.Chance(4)) entry->provides.insert(b.Below(2) ? 12 * 16 + 15 : 0);
            (which ? tree->second[12] : tree->answers[12]) = Word(entry);
        }
        w.table[i] = tree;
    }
    std::vector<uint32_t> cells;
    for (Fake &f : w.fakes)
        if (f.vt == t.entry->slot) cells.insert(cells.end(), f.provides.begin(), f.provides.end());
    for (uint32_t i = 0; i < 4; ++i) cells.push_back(b.Below(Module::kLifeStageCount * Module::kObjectFunctionCount));

    const uint32_t count = 1 + b.Below(kObjects);
    for (uint32_t i = 0; i < count; ++i) {
        Fake *const object = MakeObject(b, t, w, i + 1);
        w.objects.push_back(object);
        Fake *person = nullptr;
        if (b.Chance(2)) {
            person = b.Make(t.person);
            object->answers[0] = Word(person);
        }
        w.persons.push_back(person);
        const uint32_t kind = b.Below(10);
        if (kind == 0) w.numbers[i] = nullptr;
        else if (kind == 1) w.numbers[i] = w.strangers.emplace_back(MakeObject(b, t, w, i + 1));
        else w.numbers[i] = object;
    }
    m.mObjectsBegin = w.numbers;
    m.mObjectsEnd = w.numbers + count;
    m.mObjectsEndCapacity = w.numbers + std::size(w.numbers);
    auto anyObject = [&]() -> Fake * {
        if (b.Chance(8)) return b.Make(t.plain);
        return w.objects[b.Below(count)];
    };
    auto asObject = [](Fake *f) { return reinterpret_cast<ifaces::cTSObject *>(f); };
    auto counted = [](Fake *f) { return cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(f)); };

    auto &states = *::new (&m.mObjectStates) std::vector<uint32_t>;
    for (uint32_t i = 0, n = b.Below(5); i < n; ++i) states.push_back(static_cast<uint32_t>(rng()));

    auto &listed = *::new (&m.mObjectList) ListedObjects;
    std::vector<Fake *> order;
    for (uint32_t i = 0; i < count; ++i)
        if (w.numbers[i]) order.push_back(static_cast<Fake *>(w.numbers[i]));
    if (!order.empty() && b.Chance(4)) order.push_back(order[b.Below(static_cast<uint32_t>(order.size()))]);
    if (b.Chance(4)) order.push_back(nullptr);
    Shuffle(order, b);
    for (Fake *f : order) listed.push_back(asObject(f));

    for (auto *layout : {&m.mPendingDeletes, &m.mFlaggedForDelete}) {
        auto &ids = *::new (layout) ObjectIdList;
        for (uint32_t i = 0, n = b.Below(6); i < n; ++i)
            ids.push_back(static_cast<int16_t>(b.Chance(4) ? 0x8000 + b.Below(4) : 1 + b.Below(kObjects)));
    }

    auto &persons = *::new (&m.mPersons) Counted;
    auto &selectable = *::new (&m.mSelectablePersons) Counted;
    auto &kinds = *::new (&m.mObjectsOfKinds0d12) Counted;
    for (Counted *list : {&persons, &selectable}) {
        for (Fake *person : w.persons)
            if (person && !b.Chance(3)) list->push_back(counted(person));
        if (b.Chance(3)) list->push_back(counted(b.Make(t.person)));
        if (b.Chance(6) && !list->empty()) list->push_back((*list)[0]);
        Shuffle(*list, b);
    }
    for (Fake *object : w.objects)
        if (!b.Chance(3)) kinds.push_back(counted(object));
    if (b.Chance(5) && !kinds.empty()) kinds.push_back(kinds[0]);
    Shuffle(kinds, b);

    auto &entries = *::new (&m.mLotChangeBlockers) std::vector<void *>;
    for (uint32_t i = 0, n = b.Below(7); i < n; ++i) entries.push_back(anyObject());
    auto &dialogs = *::new (&m.mObjectDialogs) std::vector<void *>;
    for (uint32_t i = 0, n = b.Below(4); i < n; ++i) {
        Fake *const dialog = b.Make(t.dialog);
        dialog->answers[12] = b.Chance(3) ? 0 : Word(anyObject());
        if (b.Chance(3)) dialog->second[12] = b.Chance(3) ? 0 : Word(anyObject());
        dialogs.push_back(dialog);
    }

    m.mInitialized = static_cast<uint8_t>(b.Chance(3) ? 0 : 1 + b.Below(255));
    m.mObjectIndexRecord = b.Chance(3) ? nullptr : reinterpret_cast<cIGZUnknown *>(b.Make(t.plain));
    auto &opaque = *::new (&m.mUnreadObjects) OpaqueList;
    for (uint32_t i = 0, n = b.Below(4); i < n; ++i) opaque.push_back(Pointer<void>(static_cast<uint32_t>(rng())));

    auto &instances = *::new (&m.mInstancesByGuid) InstancesByGuid;
    for (const int32_t guid : kGuids) {
        if (b.Chance(3)) continue;
        auto *const vector = new ServiceRefVector{};
        auto &held = reinterpret_cast<Instances &>(*vector);
        for (uint32_t i = 0, n = b.Below(5); i < n; ++i) held.push_back(counted(anyObject()));
        instances[guid] = vector;
    }

    w.groups.resize(kGroups);
    for (Module::ObjectGroup &group : w.groups) {
        if (!b.Chance(3)) continue;
        for (uint32_t i = 0, n = b.Below(3); i < n; ++i)
            group.insert(cRZAutoRefCount<ifaces::cTSObject>(asObject(anyObject())));
    }
    m.mObjectGroupsBegin = w.groups.data();
    m.mObjectGroupsEnd = m.mObjectGroupsEndCapacity = w.groups.data() + w.groups.size();

    for (auto &row : m.mInteractionGroups)
        for (auto &map : row) ::new (&map) Module::InteractionGroup;
    for (const uint32_t cell : cells) {
        auto &group = At<Module::InteractionGroup>(m.mInteractionGroups[cell / 16][cell % 16]);
        for (uint32_t n = b.Below(3) + 1; n > 0; --n) {
            auto &list = group[cRZAutoRefCount<ifaces::cTSObject>(asObject(anyObject()))];
            for (uint32_t i = b.Below(3); i > 0; --i) list.push_back(static_cast<uint32_t>(rng()));
        }
    }

    auto &ids = *::new (&m.mMessageIds) std::set<uint32_t>;
    for (uint32_t i = 0, n = b.Below(4); i < n; ++i) ids.insert(kMessages[b.Below(5)]);
    auto &groupMap = *::new (&m.mObjectGroupsById) GroupMap;
    for (uint32_t i = 0, n = b.Below(6); i < n; ++i)
        groupMap[static_cast<int>(b.Below(9)) - 2] =
            cRZAutoRefCount<cITSObjectGroup>(reinterpret_cast<cITSObjectGroup *>(b.Make(t.plain)));
    for (int32_t id = 0; id < 4; ++id) {
        if (b.Chance(3)) continue;
        Fake *const group = b.Make(t.group);
        group->answers[8] = b.Chance(2) ? 0 : 1 + b.Below(3);
        w.groupFakes[id] = group;
    }

    auto &byMessage = *::new (&m.mMessageHandlers) HandlersByMessage;
    auto &byObject = *::new (&m.mObjectMessageIds) MessageIdsByObject;
    const uint32_t messagePool = b.Chance(6) ? std::size(kMessages) : 5;
    for (uint32_t i = 0, n = b.Below(messagePool + 1); i < n; ++i) {
        HandlersByObject &handlers = byMessage[kMessages[b.Below(messagePool)]];
        for (uint32_t j = 0, c = b.Below(4); j < c; ++j)
            handlers[Signed16(HandlerId(b))].FromChar(kNames[b.Below(3)]);
    }
    for (uint32_t i = 0, n = b.Below(7); i < n; ++i) {
        auto &messages = byObject[Signed16(HandlerId(b))];
        for (uint32_t j = 0, c = b.Below(4); j < c; ++j) messages.insert(kMessages[b.Below(messagePool)]);
    }
    // Most registrations are matched by a handler entry.
    for (auto &[object, messages] : byObject)
        for (const uint32_t message : messages)
            if (!b.Chance(4)) byMessage[message][object].FromChar(kNames[b.Below(3)]);
    w.built = true;
    return world;
}

struct Outcome {
    std::vector<uint32_t> result, log, state;
    bool operator==(const Outcome &) const = default;
};

using Call = void (*)(void *function, World &w, Builder &b, std::vector<uint32_t> &result);

void Compare(difftest::Context &ctx, uint32_t rva, Call call, uint32_t seeds)
{
    const HookSpec *const hook = hookedtable::HookAt(rva);
    if (!hook) {
        ctx.Fail("no hook row for 0x%x", rva);
        return;
    }
    StandIns standIns;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        auto run = [&](void *function) {
            auto world = Build(seed);
            std::mt19937 rng(seed ^ rva);
            Builder b{*world, rng};
            Outcome outcome;
            *GameAddress<uint32_t>(0x10cc288) = Word(world->globals);
            gW = world.get();
            call(function, *world, b, outcome.result);
            outcome.log = world->log;
            gW = nullptr;
            world->Dump(outcome.state);
            for (const Fake &f : world->fakes) outcome.state.push_back(static_cast<uint32_t>(f.refs));
            return outcome;
        };
        const Outcome original = run(ctx.Original<void *>(rva));
        const Outcome ours = run(hook->replacement);
        ++ctx.cases;
        if (!(original == ours)) {
            size_t at = 0;
            while (at < original.log.size() && at < ours.log.size() && original.log[at] == ours.log[at]) ++at;
            size_t state = 0;
            while (state < original.state.size() && state < ours.state.size() && original.state[state] == ours.state[state])
                ++state;
            ctx.Fail("0x%x seed %u: result %x/%x, log %zu/%zu words (first difference %zu: %x/%x), state %zu/%zu at %zu",
                     rva, seed, original.result.empty() ? 0u : original.result[0],
                     ours.result.empty() ? 0u : ours.result[0], original.log.size(), ours.log.size(), at,
                     at < original.log.size() ? original.log[at] : 0u, at < ours.log.size() ? ours.log[at] : 0u,
                     original.state.size(), ours.state.size(), state);
            return;
        }
    }
}

template <class Fn> Fn Cast(void *function) { return reinterpret_cast<Fn>(function); }

void NoArguments(void *function, World &w, Builder &, std::vector<uint32_t> &)
{
    Cast<void(__thiscall *)(void *)>(function)(w.module);
}

// A listed object, a stranger holding a listed number, or one whose number's slot is empty.
Fake *AnyNumbered(World &w, Builder &b)
{
    if (!w.strangers.empty() && b.Chance(4)) return w.strangers[b.Below(static_cast<uint32_t>(w.strangers.size()))];
    return w.objects[b.Below(static_cast<uint32_t>(w.objects.size()))];
}

// An object that is only asked its id.
Fake *HandlerObject(World &w, Builder &b)
{
    Fake *const object = w.objects[0];
    object->answers[47] = b.Junk(HandlerId(b), 0xffff);
    object->calls[47] = 0;
    return object;
}

} // namespace

DIFF_TEST(EdithObjModule4_RemoveObject, 0x42ab40)
{
    Compare(ctx, 0x42ab40, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        Cast<void(__thiscall *)(void *, void *)>(f)(w.module, AnyNumbered(w, b));
    }, 1200);
}

DIFF_TEST(EdithObjModule4_RemoveAll, 0x4267d0)
{
    Compare(ctx, 0x4267d0, &NoArguments, 600);
}

DIFF_TEST(EdithObjModule4_Shutdown, 0x42bb40)
{
    Compare(ctx, 0x42bb40, &NoArguments, 600);
}

DIFF_TEST(EdithObjModule4_InteractionGroupRemoval, 0x42b090)
{
    Compare(ctx, 0x42b090, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        Fake *const object = AnyNumbered(w, b);
        Fake *const extra = b.Chance(3) ? nullptr : w.table[b.Below(kTables)];
        Cast<void(__thiscall *)(void *, void *, void *)>(f)(w.module, object, extra);
    }, 1200);
}

DIFF_TEST(EdithObjModule4_InteractionGroups, 0x428240)
{
    Compare(ctx, 0x428240, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        Module &m = *w.module;
        uint32_t mask = static_cast<uint32_t>(b.rng());
        if (b.Chance(4)) mask = 1u << b.Below(18);
        if (b.Chance(8)) mask = 0;
        const int32_t lifeStage = static_cast<int32_t>(b.Chance(5) ? 12 + b.Below(4) : b.Below(13));
        const Module::InteractionGroup &junk = At<Module::InteractionGroup>(m.mInteractionGroups[0][0]);
        w.ranges.reserve(b.Below(20));
        for (uint32_t i = b.Below(4); i > 0; --i) w.ranges.push_back({junk.begin(), junk.end()});
        r.push_back(Cast<uint32_t(__thiscall *)(void *, uint32_t, int32_t, void *)>(f)(w.module, mask, lifeStage,
                                                                                      &w.ranges));
        r.push_back(static_cast<uint32_t>(w.ranges.size()));
        r.push_back(static_cast<uint32_t>(w.ranges.capacity()));
        for (const Module::InteractionRange &range : w.ranges) {
            uint32_t where = ~0u;
            for (uint32_t cell = 0; cell < 13 * 16; ++cell) {
                const auto &group = At<Module::InteractionGroup>(m.mInteractionGroups[cell / 16][cell % 16]);
                if (group.begin() == range.first && group.end() == range.second) where = cell;
            }
            r.push_back(where);
        }
    }, 800);
}

DIFF_TEST(EdithObjModule4_Instances, 0x428100)
{
    Compare(ctx, 0x428100, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        Fake *const info = Pointer<Fake>(w.objects[0]->answers[61]);
        info->answers[28] = static_cast<uint32_t>(b.Chance(4) ? static_cast<int32_t>(b.rng())
                                                              : kGuids[b.Below(std::size(kGuids))]);
        const auto call = Cast<void *(__thiscall *)(void *, void *)>(f);
        const auto &instances = At<InstancesByGuid>(w.module->mInstancesByGuid);
        for (int pass = 0; pass < 2; ++pass) {
            const auto *const vector = static_cast<ServiceRefVector *>(call(w.module, info));
            for (const auto &[guid, held] : instances)
                if (held == vector) r.push_back(static_cast<uint32_t>(guid));
            r.push_back(vector->Size());
            r.push_back(static_cast<uint32_t>(vector->mEnd - vector->mFirst));
        }
    }, 800);
}

DIFF_TEST(EdithObjModule4_Register, 0x42c310)
{
    Compare(ctx, 0x42c310, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        const auto call = Cast<void(__thiscall *)(void *, void *, uint32_t, const void *)>(f);
        for (uint32_t n = 1 + b.Below(12); n > 0; --n) {
            Fake *const object = HandlerObject(w, b);
            const cRZString name(kNames[b.Below(3)]);
            const uint32_t message = b.Chance(3) ? static_cast<uint32_t>(b.rng()) : kMessages[b.Below(12)];
            call(w.module, object, message, static_cast<const cIGZString *>(&name));
        }
    }, 600);
}

DIFF_TEST(EdithObjModule4_Unregister, 0x42c3e0)
{
    Compare(ctx, 0x42c3e0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        const auto call = Cast<void(__thiscall *)(void *, void *, uint32_t)>(f);
        const auto &byObject = At<MessageIdsByObject>(w.module->mObjectMessageIds);
        for (uint32_t n = 1 + b.Below(6); n > 0; --n) {
            Fake *const object = HandlerObject(w, b);
            uint32_t message = kMessages[b.Below(5)];
            if (!byObject.empty() && !b.Chance(4)) {
                auto at = byObject.begin();
                std::advance(at, b.Below(static_cast<uint32_t>(byObject.size())));
                object->answers[47] = b.Junk(static_cast<uint32_t>(at->first), 0xffff);
                if (!at->second.empty() && !b.Chance(4)) message = *at->second.begin();
            }
            call(w.module, object, message);
        }
    }, 1500);
}

DIFF_TEST(EdithObjModule4_RemoveHandlers, 0x42c5a0)
{
    Compare(ctx, 0x42c5a0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        const auto &byObject = At<MessageIdsByObject>(w.module->mObjectMessageIds);
        for (uint32_t n = 1 + b.Below(4); n > 0; --n) {
            Fake *const object = HandlerObject(w, b);
            if (!byObject.empty() && !b.Chance(4)) {
                auto at = byObject.begin();
                std::advance(at, b.Below(static_cast<uint32_t>(byObject.size())));
                object->answers[47] = b.Junk(static_cast<uint32_t>(at->first), 0xffff);
            }
            Cast<void(__thiscall *)(void *, void *)>(f)(w.module, object);
        }
    }, 1500);
}

DIFF_TEST(EdithObjModule4_CopyEntries, 0x427e20)
{
    Compare(ctx, 0x427e20, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        auto &held = reinterpret_cast<Instances &>(w.out);
        for (uint32_t i = b.Below(5); i > 0; --i)
            held.push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(
                w.objects[b.Below(static_cast<uint32_t>(w.objects.size()))])));
        const bool self = b.Chance(5);
        void *const out = self ? static_cast<void *>(&w.module->mLotChangeBlockers) : &w.out;
        Cast<void(__thiscall *)(void *, void *)>(f)(w.module, out);
        r.push_back(static_cast<uint32_t>(held.size()));
        for (const auto &entry : held) r.push_back(w.IdOf(entry.Get()));
    }, 600);
}

DIFF_TEST(EdithObjModule4_WallMask, 0x4284c0)
{
    Compare(ctx, 0x4284c0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        uint8_t tile[4]{static_cast<uint8_t>(b.rng()), 2, 3, 4};
        r.push_back(Cast<uint32_t(__thiscall *)(void *, const uint8_t *, int32_t)>(f)(
            w.module, tile, static_cast<int32_t>(b.rng())));
    }, 100);
}

DIFF_TEST(EdithObjModule4_CreateGroup, 0x4266a0)
{
    Compare(ctx, 0x4266a0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        GroupMap &groups = At<GroupMap>(w.module->mObjectGroupsById);
        if (b.Chance(3)) {
            // A run from 0, so the first free id is past it.
            for (int32_t id = static_cast<int32_t>(b.Below(2)); id < 4; ++id)
                if (!groups.count(id))
                    groups[id] = cRZAutoRefCount<cITSObjectGroup>(reinterpret_cast<cITSObjectGroup *>(w.objects[0]));
        }
        for (int pass = 0; pass < 3; ++pass) {
            const int32_t id = Cast<int32_t(__thiscall *)(void *)>(f)(w.module);
            r.push_back(static_cast<uint32_t>(id));
            const auto *const made = static_cast<const cTSObjectGroup *>(groups.at(id).Get());
            r.push_back(made->mRefCount);
            r.push_back(static_cast<uint32_t>(made->mMembers.size()));
        }
        // The made groups stay; the dump takes them as they are.
    }, 600);
}

DIFF_TEST(EdithObjModule4_RemoveGroup, 0x426a40)
{
    Compare(ctx, 0x426a40, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        Cast<void(__thiscall *)(void *, int32_t)>(f)(w.module, static_cast<int32_t>(b.Below(11)) - 3);
    }, 600);
}
