// Differential tests for the life of an object in cEdithObjectModule and for loading a lot's objects (lane 261222zi,
// src/simantics/cEdithObjectModuleSlice6.cpp): slots 7, 10, 14, 15, 16, 17, 18 and 110 and the helpers 0x422910, 0x422f40,
// 0x428dc0, 0x42a570 and 0x42b5a0.
//
// Both sides run the same call on the same seeded world: the original by RVA, ours through the installed hook row. The
// module's members are real std containers in the layouts the module declares; the module's own slots and everything it
// reaches are fakes. Slots that change or announce something are logged with their arguments and the reference count of
// their object at that moment (so a reference dropped too early shows), the announcing ones with a digest of the module's
// lists as well; slots that only answer are not logged, but carry junk above the width read. Flags, holders, part chains
// and attributes are live: what a call sets, a later one sees. The helpers run for real inside the slots on both sides.
// Compared: the result, the log, every reference count, flag and attribute, and the module's containers.
//
// Stood in for on both sides: cEdithObjectModule::RemoveObject 0x42ab40 (verified with slice 4), the constructors of
// cTSPerson 0x510c50, cTSObject 0x52c4b0 and cEdithMTObject 0x546be0 (slot 15 allocates and passes on; their own tests build
// real ones), the allocator's 0x1be3b0 / 0x1be3a1, and the service getters 0x9c5a89, 0x9c5b7e and 0x1ae18d.
//
// Narrowing (docs/verification.md). Reads whose result the original drops, which ours leaves out (the fakes' answering slots
// are not logged, so either way passes):
// - slot 17: attribute 0x3b of the object and of its lead part (0x428880, 0x428893..0x4288e8);
// - 0x428dc0: the definition (0x428e93); a message made before the branch and unused for a multi-tile object (0x428ebd);
//   one message for both announcements where ours sends two (0x42904c, 0x42922f);
// - slot 16: the source file reference's slot 16 (0x429342..0x429353);
// - 0x422910: the object id, twice (0x422a37, 0x422a46), and the globals (0x422933).
// Valid states only, each something the original dereferences or indexes without a test:
// - 0x422910: the state words are as many as the object slots (0x422a8f); fewer than 0x7fff objects (0x422969); the
//   vector under a listed definition is non-null (0x422bc3); slot 14 and 0x422910 set only the low 16 bits of the id;
// - slot 15: a definition behind the selector (0x425972); for single-tile definitions, ours omits the unused QueryInterface
//   for the multi-tile face on leadPart (0x425958..0x425970, net refcount 0, fake query unlogged);
// - slot 16: a new object has no number yet; the multi-tile face has its lead and main object (0x429583, 0x4293c6);
// - slots 17 and 18, 0x42b5a0: an object that forwards primitives has the multi-tile face where it is not tested
//   (0x428972, 0x42b5ea); holders end (the loop at 0x4232a6 has no other end); objects have a definition (0x428b42);
// - 0x428dc0: a slot in range is non-null (0x429172), as is an object listed when another goes (0x429210);
// - slot 7: the index record is there from step 1 to step 5 (0x42c1b6; a missing one ends the load at 0x42be35: the persist
//   system's slot 69 gives a status whenever it gives no record); a listed object has a definition selector (0x42bfc4);
//   the step-1 version read always writes its output (0x42bdf6..0x42be1a reuses the fileRef arg slot on failed read, ours leaves mLoadVersion unchanged);
// - slot 110: the two words of an entry are read (their storage at 0x42ea98 and 0x42ea9f keeps the last entry's after a
//   failed read; ours are 0 for each);
// - the message server and GZCOM are non-null (0x428e38, 0x429067, 0x42b694).
#include "code_patch.h"
#include "difftest.h"
#include "hooked_table.h"

#include "gz/cIGZCOM.h"
#include "ifaces/cTSObject.h"
#include "rz/GameAllocator.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cEdithObjectModule.h"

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
#include <vector>

#include <windows.h>

// Our constructors, to stand in for them.
#pragma comment(linker, "/alternatename:_ts2_slice6_cTSObject_ctor=??0cTSObject@@QAE@PAVcITSObjectSelector@@PAVcEdithObjectModule@@@Z")
#pragma comment(linker, "/alternatename:_ts2_slice6_cTSPerson_ctor=??0cTSPerson@@QAE@PAVcITSObjectSelector@@PAVcEdithObjectModule@@@Z")
#pragma comment(linker, "/alternatename:_ts2_slice6_cEdithMTObject_ctor=??0cEdithMTObject@@QAE@PAVcITSObjectSelector@@PAVcEdithObjectModule@@PAVcIEdithMTObject@@@Z")
extern "C" void ts2_slice6_cTSObject_ctor();
extern "C" void ts2_slice6_cTSPerson_ctor();
extern "C" void ts2_slice6_cEdithMTObject_ctor();

namespace {

constexpr uint32_t kFakeSlots = 290;
constexpr uint32_t kObjectIid = 0x9b25d761, kPersonIid = 0x5a69d3d5, kPartIid = 0x5a6216f6;
constexpr uint32_t kGroups = 57;

struct Fake {
    void **vt = nullptr;                // +0
    const int32_t *vbtable = nullptr;   // +4: of the model and its effects extension
    struct Base {                       // their virtual base
        void **vt = nullptr;
        Fake *owner = nullptr;
    } base;
    uint32_t id = 0;
    int32_t refs = 1;
    std::map<uint32_t, uint32_t> answers; // by slot
    std::map<uint32_t, uint32_t> fields;  // GetField, GetAttribute, GetPersonData, by index
    std::set<uint32_t> provides;          // an interaction's (lifeStage * 16 + function)

    // An object.
    uint32_t number = 0, flags = 0, secondary = 0;
    Fake *person = nullptr, *part = nullptr, *holder = nullptr;
    std::vector<Fake *> slots, held; // the slots, and what GetSlotObject answers for each
    // A person or a multi-tile part's face.
    Fake *object = nullptr, *host = nullptr, *next = nullptr;
    // A table: selectors, entries, functions by index.
    std::map<int32_t, Fake *> byIndex;
};
static_assert(offsetof(Fake, vbtable) == 4);
constexpr int32_t kVbtable[] = {-4, static_cast<int32_t>(offsetof(Fake, base)) - 4};

struct Vt {
    void *slot[kFakeSlots]{};
};

using Module = cEdithObjectModule;
using ListedObjects = std::list<ifaces::cTSObject *, GZServiceAllocator<ifaces::cTSObject *>>;
using ObjectIdList = std::vector<int16_t>;
using CountedVector = std::vector<cRZAutoRefCount<cIGZUnknown>, GZServiceAllocator<cRZAutoRefCount<cIGZUnknown>>>;
using InstancesByGuid = std::map<int, ServiceRefVector *>;
static_assert(sizeof(CountedVector) == sizeof(ServiceRefVector), "counted service vector layout");

template <class T, class Layout> T &At(Layout &layout)
{
    static_assert(sizeof(T) == sizeof(Layout), "layout");
    return reinterpret_cast<T &>(layout);
}
uint32_t Word(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
template <class T = void> T *Pointer(uint32_t word) { return reinterpret_cast<T *>(static_cast<uintptr_t>(word)); }

// What the constructor stand-ins leave in the memory slot 15 allocated.
struct Made {
    void **vt;
    int32_t refs;
    uint32_t id;
    uint32_t refuses; // whether QueryInterface says no
};

struct World;
World *gW = nullptr;

struct World {
    alignas(Module) uint8_t storage[sizeof(Module)]{};
    Module *module = nullptr;
    std::vector<Fake> fakes; // never grows past its reserve: addresses, and so set orders, go by index
    std::deque<Vt> tables;
    std::vector<uint32_t> log;
    std::vector<Module::ObjectGroup> groups;
    std::map<const void *, uint32_t> made;
    bool built = false;

    Fake *server = nullptr, *globals = nullptr, *definitions = nullptr, *simulator = nullptr, *persist = nullptr;
    Fake *com = nullptr, *event = nullptr, *probe = nullptr, *debugger = nullptr, *graph = nullptr, *fileRef = nullptr;
    Fake *stream = nullptr, *record = nullptr, *plain = nullptr;
    Fake *placeholder = nullptr, *transient = nullptr;
    Fake *selected = nullptr;
    std::vector<Fake *> objects, selectors, spare;
    std::map<int32_t, Fake *> byNumber;

    // Scripts.
    std::deque<Fake *> creations;     // what slots 15 and 95 make next (null: nothing)
    std::deque<uint32_t> numbers;     // what slot 14 answers next
    std::deque<int32_t> words;        // what the stream reads next
    std::deque<std::pair<Fake *, uint32_t>> records; // what the persist system's slot 69 opens next, and its status
    bool madeRefuses = false;

    uint32_t IdOf(const void *p) const
    {
        if (!p) return 0;
        const auto *at = static_cast<const uint8_t *>(p);
        if (at >= storage && at < storage + sizeof(storage)) return 0x80000000u + static_cast<uint32_t>(at - storage);
        if (!fakes.empty() && p >= fakes.data() && p < fakes.data() + fakes.size())
            return fakes[static_cast<size_t>(at - reinterpret_cast<const uint8_t *>(fakes.data())) / sizeof(Fake)].id;
        if (const auto found = made.find(p); found != made.end()) return found->second;
        const auto *tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
        if (p >= tib->StackLimit && p < tib->StackBase) return 0x57ac57ac;
        return Word(p);
    }
    uint32_t Arg(uint32_t value) const { return IdOf(Pointer(value)); }
    template <class T> uint32_t ArgOf(T value) const
    {
        if constexpr (std::is_pointer_v<T>) return IdOf(value);
        else return static_cast<uint32_t>(value); // as it is: a random word can look like an address
    }
    void Log(std::initializer_list<uint32_t> entries) { log.insert(log.end(), entries); }

    void DumpLists(std::vector<uint32_t> &s) const;
    void Dump(std::vector<uint32_t> &s) const;
    void Digest()
    {
        std::vector<uint32_t> s;
        DumpLists(s);
        uint32_t hash = 0x811c9dc5;
        for (const uint32_t word : s) hash = (hash ^ word) * 0x1000193;
        log.push_back(hash);
    }
    ~World();
};

void World::DumpLists(std::vector<uint32_t> &s) const
{
    Module &m = *module;
    const auto counted = [&](const auto &vector) {
        s.push_back(static_cast<uint32_t>(vector.size()));
        for (const auto &element : vector) s.push_back(IdOf(element.Get()));
    };
    const auto listed = [&](const ListedObjects &list) {
        s.push_back(static_cast<uint32_t>(list.size()));
        for (const auto *object : list) s.push_back(IdOf(object));
    };
    s.push_back(static_cast<uint32_t>(m.mObjectsEnd - m.mObjectsBegin));
    for (void **at = m.mObjectsBegin; at != m.mObjectsEnd; ++at) s.push_back(IdOf(*at));
    const auto &states = At<std::vector<uint32_t>>(m.mObjectStates);
    s.push_back(static_cast<uint32_t>(states.size()));
    s.insert(s.end(), states.begin(), states.end());
    listed(At<ListedObjects>(m.mObjectList));
    listed(At<ListedObjects>(m.mUnreadObjects));
    for (ObjectIdList *ids : {&At<ObjectIdList>(m.mPendingDeletes), &At<ObjectIdList>(m.mFlaggedForDelete)}) {
        s.push_back(static_cast<uint32_t>(ids->size()));
        for (const int16_t number : *ids) s.push_back(static_cast<uint16_t>(number));
    }
    counted(At<CountedVector>(m.mPersons));
    counted(At<CountedVector>(m.mObjectsOfKinds0d12));
    s.push_back(IdOf(m.mObjectIndexRecord));
    s.push_back(static_cast<uint32_t>(m.mLoadVersion));
    s.push_back(m.mLoadStep);
    const auto &instances = At<InstancesByGuid>(m.mInstancesByGuid);
    s.push_back(static_cast<uint32_t>(instances.size()));
    for (const auto &[guid, vector] : instances) {
        s.push_back(static_cast<uint32_t>(guid));
        counted(reinterpret_cast<const CountedVector &>(*vector));
    }
    // The groups are hashed by address, which differs between the sides.
    for (const Module::ObjectGroup &group : groups) {
        std::set<uint32_t> ids;
        for (const auto &member : group) ids.insert(IdOf(member.Get()));
        s.push_back(static_cast<uint32_t>(group.size()));
        s.insert(s.end(), ids.begin(), ids.end());
    }
}

void World::Dump(std::vector<uint32_t> &s) const
{
    DumpLists(s);
    for (auto &row : module->mInteractionGroups) {
        for (auto &map : row) {
            std::map<uint32_t, const Module::InteractionList *> sorted;
            for (const auto &[object, list] : At<Module::InteractionGroup>(map)) sorted[IdOf(object.Get())] = &list;
            s.push_back(static_cast<uint32_t>(sorted.size()));
            for (const auto &[id, list] : sorted) {
                s.push_back(id);
                s.push_back(static_cast<uint32_t>(list->size()));
                s.insert(s.end(), list->begin(), list->end());
            }
        }
    }
    for (const Fake &f : fakes) {
        s.insert(s.end(), {static_cast<uint32_t>(f.refs), f.number, f.flags, f.secondary, IdOf(f.holder), IdOf(f.host),
                           IdOf(f.next)});
        for (const auto &[index, value] : f.fields) s.insert(s.end(), {index, value});
    }
    s.insert(s.end(), {static_cast<uint32_t>(creations.size()), static_cast<uint32_t>(numbers.size()),
                       static_cast<uint32_t>(words.size()), static_cast<uint32_t>(records.size())});
    for (const auto &[block, id] : made) s.push_back(static_cast<uint32_t>(static_cast<const Made *>(block)->refs));
}

// Runs under the stand-ins and with gW null: the fakes only count.
World::~World()
{
    if (!built) return;
    Module &m = *module;
    for (auto &[guid, vector] : At<InstancesByGuid>(m.mInstancesByGuid)) {
        vector->ReleaseAndFree();
        delete vector;
    }
    reinterpret_cast<ServiceRefVector &>(m.mObjectsBegin).ReleaseAndFree();
    std::destroy_at(&At<std::vector<uint32_t>>(m.mObjectStates));
    std::destroy_at(&At<ListedObjects>(m.mObjectList));
    std::destroy_at(&At<ListedObjects>(m.mUnreadObjects));
    std::destroy_at(&At<ObjectIdList>(m.mPendingDeletes));
    std::destroy_at(&At<ObjectIdList>(m.mFlaggedForDelete));
    std::destroy_at(&At<InstancesByGuid>(m.mInstancesByGuid));
    std::destroy_at(&At<CountedVector>(m.mPersons));
    std::destroy_at(&At<CountedVector>(m.mObjectsOfKinds0d12));
    for (auto &row : m.mInteractionGroups)
        for (auto &map : row) std::destroy_at(&At<Module::InteractionGroup>(map));
    groups.clear();
    for (const auto &[block, id] : made) ::operator delete(const_cast<void *>(block));
}

uint32_t Answer(const Fake *self, uint32_t slot)
{
    const auto found = self->answers.find(slot);
    return found == self->answers.end() ? 0 : found->second;
}

// References to an object through any of its faces (one object in the game, one count).
uint32_t CountOf(const Fake *self)
{
    return static_cast<uint32_t>(self->refs + (self->person ? self->person->refs : 0) + (self->part ? self->part->refs : 0));
}

// ---- generic slots ----
// A slot that only answers.
template <uint32_t S> uint32_t __fastcall Get(Fake *self, void *) { return Answer(self, S); }
template <uint32_t S> uint32_t __fastcall Get1(Fake *self, void *, uint32_t) { return Answer(self, S); }
// A slot that does something: logged, with the object's count and the arguments as wide as the slot reads them.
template <uint32_t S, class... A> uint32_t __fastcall Do(Fake *self, void *, A... arguments)
{
    gW->Log({self->id, S, CountOf(self), gW->ArgOf(arguments)...});
    return Answer(self, S);
}
uint32_t __fastcall GetFieldSlot(Fake *self, void *, uint32_t index)
{
    const auto found = self->fields.find(index);
    return found == self->fields.end() ? 0xdead0000u + index : found->second;
}
uint32_t __fastcall GetDataSlot(Fake *self, void *, uint32_t index, uint32_t) { return GetFieldSlot(self, nullptr, index); }
Fake *AtIndex(const Fake *self, int32_t index)
{
    const auto found = self->byIndex.find(index);
    return found == self->byIndex.end() ? nullptr : found->second;
}
Fake *__fastcall ByIndexSlot(Fake *self, void *, int32_t index) { return AtIndex(self, index); }

// The counting slots also run while the fixture is torn down (gW null).
uint32_t __fastcall AddRefSlot(Fake *self, void *) { return ++self->refs; }
uint32_t __fastcall ReleaseSlot(Fake *self, void *) { return --self->refs; }
uint32_t __fastcall BaseReleaseSlot(Fake::Base *self, void *)
{
    if (gW) gW->Log({self->owner->id, 0xba5e});
    return --self->owner->refs;
}
uint32_t __fastcall QuerySlot(Fake *self, void *, uint32_t iid, void **out)
{
    Fake *face = nullptr;
    if (iid == kObjectIid) face = self;
    else if (iid == kPersonIid) face = self->person;
    else if (iid == kPartIid) face = self->part;
    if (!face) return 0x5a00;
    *out = face;
    ++face->refs;
    return 0x5a01;
}

// ---- objects ----
uint32_t __fastcall ModelSlot(Fake *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    Fake *const model = Pointer<Fake>(Answer(self, 9));
    if (!model || classId != 0xfa1c39f7 || iid != 0xfa1c39ed) return 0;
    *out = model;
    ++model->refs;
    return 1;
}
void __fastcall SetAttributeSlot(Fake *self, void *, uint32_t index, uint32_t value)
{
    gW->Log({self->id, 14, CountOf(self), index, value});
    self->fields[index] = value;
}
uint32_t __fastcall TestFlagsSlot(Fake *self, void *, uint32_t mask) { return (self->flags & mask) ? 0x7701 : 0x7700; }
void __fastcall SetFlagsSlot(Fake *self, void *, uint32_t mask, uint8_t on)
{
    gW->Log({self->id, 26, CountOf(self), mask, on});
    gW->Digest();
    self->flags = on ? self->flags | mask : self->flags & ~mask;
}
uint32_t __fastcall TestSecondarySlot(Fake *self, void *, uint32_t mask) { return (self->secondary & mask) ? 0x7701 : 0x7700; }
void __fastcall SetSecondarySlot(Fake *self, void *, uint32_t mask, uint8_t on)
{
    gW->Log({self->id, 30, CountOf(self), mask, on});
    gW->Digest();
    self->secondary = on ? self->secondary | mask : self->secondary & ~mask;
}
uint32_t __fastcall GetIdSlot(Fake *self, void *) { return 0xabcd0000u | self->number; }
void __fastcall SetIdSlot(Fake *self, void *, uint16_t number)
{
    gW->Log({self->id, 48, CountOf(self), number});
    gW->Digest();
    self->number = number;
}
uint32_t __fastcall SlotCountSlot(Fake *self, void *) { return static_cast<uint32_t>(self->slots.size()); }
Fake *__fastcall SlotAtSlot(Fake *self, void *, int32_t index) { return self->slots.at(static_cast<size_t>(index)); }
Fake *__fastcall SlotObjectSlot(Fake *self, void *, int32_t index) { return self->held.at(static_cast<size_t>(index)); }
Fake *__fastcall HolderSlot(Fake *self, void *) { return self->holder; }
uint32_t __fastcall HasHolderSlot(Fake *self, void *) { return self->holder ? 0x7701 : 0x7700; }
void __fastcall RemoveFromContainerSlot(Fake *self, void *, uint8_t unplace, uint8_t partOnly)
{
    gW->Log({self->id, 175, CountOf(self), unplace, partOnly});
    gW->Digest();
    self->holder = nullptr;
}

// ---- multi-tile parts ----
Fake *__fastcall HostSlot(Fake *self, void *) { return self->host; }
Fake *__fastcall NextSlot(Fake *self, void *) { return self->next; }
Fake *__fastcall MainObjectSlot(Fake *self, void *) { return self->object; }
void __fastcall JoinGroupSlot(Fake *self, void *, Fake *lead, uint8_t append)
{
    gW->Log({self->id, 18, CountOf(self), gW->IdOf(lead), append});
    self->host = lead ? lead : self;
    if (!lead) return;
    self->next = lead->next;
    lead->next = self;
}

// ---- the module's own slots ----
Fake *Create(void **out)
{
    if (gW->creations.empty()) return nullptr;
    Fake *const made = gW->creations.front();
    gW->creations.pop_front();
    if (made) {
        *out = made;
        ++made->refs;
    }
    return made;
}
template <uint32_t S>
uint32_t __fastcall ModuleCreate(void *, void *, uint32_t iid, void **out, Fake *selector, Fake *leadPart)
{
    gW->Log({S, iid, gW->IdOf(selector), gW->IdOf(leadPart), *out ? 1u : 0u});
    return Create(out) ? 0x3301 : 0x3300;
}
uint32_t __fastcall ModuleAddObject(void *, void *, Fake *object, uint16_t number)
{
    gW->Log({14, gW->IdOf(object), number});
    const uint32_t given = gW->numbers.empty() ? 0 : gW->numbers.front();
    if (!gW->numbers.empty()) gW->numbers.pop_front();
    if (given) {
        object->number = given;
        gW->byNumber[static_cast<int16_t>(given)] = object;
    }
    return 0xfeed0000u | given;
}
Fake *__fastcall ModuleFind(void *, void *, int32_t number)
{
    const auto found = gW->byNumber.find(number);
    return found == gW->byNumber.end() ? nullptr : found->second;
}
Fake *__fastcall ModuleGetSelected(void *, void *) { return gW->selected; }
void __fastcall ModuleSetSelected(void *, void *, Fake *person)
{
    gW->Log({40, gW->IdOf(person)});
    gW->selected = person;
}
void __fastcall ModuleSetState(void *, void *, int32_t id, uint32_t flags, uint8_t on)
{
    gW->Log({74, static_cast<uint32_t>(id), flags, on});
}
template <uint32_t S, class... A> uint32_t __fastcall ModuleDo(void *, void *, A... arguments)
{
    gW->Log({S, gW->ArgOf(arguments)...});
    gW->Digest();
    return 1;
}

// ---- services ----
uint32_t __fastcall SendSlot(Fake *self, void *, const uint32_t *message)
{
    gW->Log({self->id, 3});
    for (int i = 1; i < 11; ++i) gW->Log({gW->Arg(message[i])});
    gW->Digest();
    return 0;
}
uint32_t __fastcall ClassObjectSlot(Fake *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    gW->Log({self->id, 3, classId, iid});
    if (!gW->event) return 0x100;
    *out = gW->event;
    ++gW->event->refs;
    return 0x101;
}
uint32_t __fastcall OpenRecordSlot(Fake *self, void *, Fake *fileRef, uint32_t type, uint32_t instance, uint32_t iid,
                                   void **out, uint32_t *status)
{
    gW->Log({self->id, 69, gW->IdOf(fileRef), type, instance, iid, gW->IdOf(out), gW->IdOf(status), gW->IdOf(*out),
             gW->IdOf(gW->module->mObjectIndexRecord)});
    if (gW->records.empty()) return 0;
    const auto [record, result] = gW->records.front();
    gW->records.pop_front();
    if (record) {
        *out = record;
        ++record->refs;
    }
    if (status) *status = result;
    return record ? 1 : 0;
}
uint32_t __fastcall ReadWordSlot(Fake *self, void *, int32_t *out)
{
    gW->Log({self->id, 8});
    if (gW->words.empty()) {
        *out = 0;
        return 0;
    }
    *out = gW->words.front();
    gW->words.pop_front();
    return 1;
}
uint32_t __fastcall ProvidesSlot(Fake *self, void *, uint32_t function, uint32_t lifeStage)
{
    return self->provides.count(lifeStage * 16 + function) ? 0x5a01u : 0x5a00u;
}
// The definitions by save index, the saved definitions and the records by guid.
template <uint32_t S, uint32_t Base> Fake *__fastcall DefinitionSlot(Fake *self, void *, int32_t key)
{
    gW->Log({self->id, S, static_cast<uint32_t>(key)});
    return AtIndex(self, static_cast<int32_t>(Base) + key);
}
constexpr uint32_t kSelectorsAt = 0, kSelectors19 = 0x100, kBySaveIndex = 0x200, kSaved = 0x300, kRecords = 0x400,
                   kParts = 0x500;
template <uint32_t Base> Fake *__fastcall DefinitionAtSlot(Fake *self, void *, int32_t index)
{
    return AtIndex(self, static_cast<int32_t>(Base) + index);
}
Fake *__fastcall FirstPartSlot(Fake *self, void *, Fake *lead)
{
    gW->Log({self->id, 21, gW->IdOf(lead)});
    return AtIndex(self, kParts);
}
Fake *__fastcall NextPartSlot(Fake *self, void *, Fake *lead, int32_t index)
{
    gW->Log({self->id, 23, gW->IdOf(lead), static_cast<uint32_t>(index)});
    return AtIndex(self, static_cast<int32_t>(kParts) + 1 + index);
}
uint32_t __fastcall ExtensionSlot(Fake *self, void *, uint32_t iid, void **out, uint32_t flag)
{
    gW->Log({self->id, 24, iid, flag});
    Fake *const extension = Pointer<Fake>(Answer(self, 24));
    *out = extension;
    if (extension) ++extension->refs;
    return extension ? 1 : 0;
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
void *__cdecl StandServer() { return gW->server; }
void *__cdecl StandProbe() { return gW->probe; }
void *__cdecl StandCom() { return gW->com; }
void __fastcall StandRemoveObject(Module *module, void *, Fake *object)
{
    gW->Log({0x42ab40, gW->IdOf(module), gW->IdOf(object), CountOf(object)});
    gW->Digest();
    At<ListedObjects>(module->mObjectList).remove(reinterpret_cast<ifaces::cTSObject *>(object));
}

uint32_t __fastcall MadeQuery(Made *self, void *, uint32_t iid, void **out)
{
    gW->Log({self->id, 0, iid, static_cast<uint32_t>(self->refs)});
    if (self->refuses) return 0x100;
    *out = self;
    ++self->refs;
    return 0x101;
}
uint32_t __fastcall MadeAddRef(Made *self, void *) { return ++self->refs; }
uint32_t __fastcall MadeRelease(Made *self, void *)
{
    if (--self->refs == 0) gW->Log({self->id, 0xdead});
    return static_cast<uint32_t>(self->refs);
}
void *const kMadeTable[] = {&MadeQuery, &MadeAddRef, &MadeRelease};
void *StandConstruct(void *memory, uint32_t kind, Fake *selector, void *module, Fake *lead)
{
    gW->Log({kind, gW->IdOf(selector), gW->IdOf(module), gW->IdOf(lead), lead ? static_cast<uint32_t>(lead->refs) : 0});
    auto *const made = static_cast<Made *>(memory);
    *made = {const_cast<void **>(kMadeTable), 0, kind, gW->madeRefuses ? 1u : 0u};
    gW->made[memory] = kind;
    return made;
}
void *__fastcall StandObject(void *memory, void *, Fake *selector, void *module)
{
    return StandConstruct(memory, 0x52c4b0, selector, module, nullptr);
}
void *__fastcall StandPerson(void *memory, void *, Fake *selector, void *module)
{
    return StandConstruct(memory, 0x510c50, selector, module, nullptr);
}
void *__fastcall StandPart(void *memory, void *, Fake *selector, void *module, Fake *lead)
{
    return StandConstruct(memory, 0x546be0, selector, module, lead);
}

// The image's cached-service cells, restored when the test ends.
struct Cells {
    static constexpr uint32_t kRva[] = {0x10cc288, 0x10cc294, 0x10faf6c, 0x10c95d4, 0x10c95d8};
    uint32_t saved[std::size(kRva)];
    uint32_t allocator[4]{}; // the service: its table, no state
    Cells()
    {
        for (size_t i = 0; i < std::size(kRva); ++i) saved[i] = *GameAddress<uint32_t>(kRva[i]);
        // The allocator service with the game's own table (slots 3 and 4 forward to RZMemory).
        const uint32_t table = Word(GameAddress<void>(0xda3cd4));
        allocator[0] = table;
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
    shape::StandIn probe{0x9c5b7e, &GetCachedSoundProbe, &StandProbe};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCom};
    shape::StandIn remove{0x42ab40, &cEdithObjectModule::RemoveObject, &StandRemoveObject};
    shape::StandIn object{0x52c4b0, reinterpret_cast<void *>(&ts2_slice6_cTSObject_ctor), &StandObject};
    shape::StandIn person{0x510c50, reinterpret_cast<void *>(&ts2_slice6_cTSPerson_ctor), &StandPerson};
    shape::StandIn part{0x546be0, reinterpret_cast<void *>(&ts2_slice6_cEdithMTObject_ctor), &StandPart};
};

// ---- the fixture ----
struct Builder {
    World &w;
    std::mt19937 &rng;

    uint32_t Junk(uint32_t low, uint32_t mask = 0xff) { return (static_cast<uint32_t>(rng()) & ~mask) | (low & mask); }
    bool Chance(uint32_t oneIn) { return rng() % oneIn == 0; }
    uint32_t Below(uint32_t n) { return rng() % n; }
    template <class T> T Of(std::initializer_list<T> values) { return values.begin()[Below(static_cast<uint32_t>(values.size()))]; }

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
    Vt *object, *person, *part, *slot, *selector, *definition, *functions, *function, *interactions, *entry, *counters,
        *model, *extension, *behavior, *saved, *server, *globals, *definitions, *simulator, *persist, *com, *event, *probe,
        *graph, *record, *stream, *plain, *base;
};

Tables MakeTables(Builder &b)
{
    Tables t{};
    for (Vt **at = &t.object; at <= &t.base; ++at) *at = b.Table();
    SLOT(t.object, 9, ModelSlot);
    SLOT(t.object, 13, GetFieldSlot);
    SLOT(t.object, 14, SetAttributeSlot);
    SLOT(t.object, 25, TestFlagsSlot);
    SLOT(t.object, 26, SetFlagsSlot);
    SLOT(t.object, 29, TestSecondarySlot);
    SLOT(t.object, 30, SetSecondarySlot);
    SLOT(t.object, 47, GetIdSlot);
    SLOT(t.object, 48, SetIdSlot);
    SLOT(t.object, 61, Get<61>);
    SLOT(t.object, 64, Get<64>);
    SLOT(t.object, 66, SlotCountSlot);
    SLOT(t.object, 68, SlotAtSlot);
    SLOT(t.object, 69, SlotObjectSlot);
    SLOT(t.object, 71, HolderSlot);
    SLOT(t.object, 72, HasHolderSlot);
    SLOT(t.object, 87, Do<87, uint8_t>);
    SLOT(t.object, 91, Get<91>);
    SLOT(t.object, 93, Do<93, uint32_t>);
    SLOT(t.object, 98, Get<98>);
    SLOT(t.object, 104, Get<104>);
    SLOT(t.object, 109, Get<109>);
    SLOT(t.object, 114, Get<114>);
    SLOT(t.object, 175, RemoveFromContainerSlot);
    SLOT(t.object, 188, Get<188>);
    SLOT(t.object, 198, Do<198, uint32_t>);
    SLOT(t.object, 199, Do<199>);
    SLOT(t.object, 201, Do<201, uint32_t, uint32_t, uint32_t, uint32_t>);
    SLOT(t.object, 202, Do<202, int32_t, void *>);
    SLOT(t.object, 204, Do<204, void *, uint32_t>);
    SLOT(t.object, 206, Do<206>);
    SLOT(t.object, 238, Do<238, uint32_t, uint32_t, void *, uint32_t, uint8_t>);
    SLOT(t.object, 257, Do<257>);
    SLOT(t.object, 263, Do<263, void *, int32_t>);
    SLOT(t.object, 282, Do<282>);
    SLOT(t.person, 8, MainObjectSlot);
    SLOT(t.person, 10, GetDataSlot);
    SLOT(t.person, 31, Get<31>);
    SLOT(t.part, 6, HostSlot);
    SLOT(t.part, 7, NextSlot);
    SLOT(t.part, 11, MainObjectSlot);
    SLOT(t.part, 15, Get<15>);
    SLOT(t.part, 18, JoinGroupSlot);
    SLOT(t.slot, 4, Get<4>);
    SLOT(t.selector, 4, Get<4>);
    SLOT(t.selector, 18, Get<18>);
    SLOT(t.selector, 28, Get<28>);
    SLOT(t.selector, 67, Get<67>);
    SLOT(t.definition, 3, GetFieldSlot);
    SLOT(t.definition, 8, Get<8>);
    SLOT(t.definition, 9, Get<9>);
    SLOT(t.functions, 11, ByIndexSlot);
    SLOT(t.function, 6, Get<6>);
    SLOT(t.function, 8, Get<8>);
    SLOT(t.interactions, 8, Get<8>);
    SLOT(t.interactions, 9, Get<9>);
    SLOT(t.interactions, 12, ByIndexSlot);
    SLOT(t.entry, 56, ProvidesSlot);
    SLOT(t.counters, 7, Do<7, uint32_t>);
    SLOT(t.model, 24, ExtensionSlot);
    SLOT(t.extension, 8, Do<8, uint32_t>);
    SLOT(t.behavior, 5, Do<5>);
    SLOT(t.saved, 6, Get<6>);
    SLOT(t.saved, 8, Get<8>);
    SLOT(t.saved, 9, Get<9>);
    SLOT(t.server, 3, SendSlot);
    SLOT(t.globals, 3, Get<3>);
    SLOT(t.globals, 24, Get<24>);
    SLOT(t.definitions, 11, Get<11>);
    SLOT(t.definitions, 13, DefinitionAtSlot<kSelectorsAt>);
    SLOT(t.definitions, 14, DefinitionSlot<14, kRecords>);
    SLOT(t.definitions, 17, DefinitionSlot<17, kBySaveIndex>);
    SLOT(t.definitions, 18, Get<18>);
    SLOT(t.definitions, 19, DefinitionAtSlot<kSelectors19>);
    SLOT(t.definitions, 21, FirstPartSlot);
    SLOT(t.definitions, 23, NextPartSlot);
    SLOT(t.definitions, 32, Do<32, void *>);
    SLOT(t.definitions, 34, Do<34>);
    SLOT(t.definitions, 36, DefinitionSlot<36, kSaved>);
    SLOT(t.definitions, 37, Get<37>);
    SLOT(t.definitions, 38, Get<38>);
    SLOT(t.simulator, 15, GetFieldSlot);
    SLOT(t.persist, 40, Do<40>);
    SLOT(t.persist, 69, OpenRecordSlot);
    SLOT(t.com, 3, ClassObjectSlot);
    SLOT(t.event, 5, Do<5, uint32_t>);
    SLOT(t.event, 12, Do<12, uint32_t, uint32_t>);
    SLOT(t.probe, 12, Do<12, void *>);
    SLOT(t.graph, 2, Do<2>);
    SLOT(t.record, 4, Get<4>);
    SLOT(t.stream, 8, ReadWordSlot);
    SLOT(t.stream, 18, Get<18>);
    SLOT(t.plain, 16, Get<16>); // a file reference's IsOpen, asked for nothing
    SLOT(t.base, 2, BaseReleaseSlot);
    return t;
}

void MakeModuleTable(Builder &b)
{
    Vt *const t = b.Table();
    SLOT(t, 8, ModuleDo<8, uint8_t>);
    SLOT(t, 14, ModuleAddObject);
    SLOT(t, 15, ModuleCreate<15>);
    SLOT(t, 17, ModuleDo<17, uint32_t>);
    SLOT(t, 18, ModuleDo<18, uint32_t, uint8_t>);
    SLOT(t, 24, ModuleDo<24>);
    SLOT(t, 29, ModuleFind);
    SLOT(t, 39, ModuleGetSelected);
    SLOT(t, 40, ModuleSetSelected);
    SLOT(t, 50, ModuleDo<50, void *>);
    SLOT(t, 74, ModuleSetState);
    SLOT(t, 95, ModuleCreate<95>);
    SLOT(t, 96, ModuleDo<96, void *>);
    SLOT(t, 97, ModuleDo<97, void *>);
    SLOT(t, 98, ModuleDo<98, void *>);
    SLOT(t, 101, ModuleDo<101, void *>);
    SLOT(t, 102, ModuleDo<102, void *>);
    SLOT(t, 106, ModuleDo<106, void *>);
    SLOT(t, 110, ModuleDo<110, void *, int32_t>);
    SLOT(t, 113, ModuleDo<113, void *, int32_t>);
    SLOT(t, 115, ModuleDo<115, void *>);
    SLOT(t, 118, ModuleDo<118, void *>);
    void **const table = t->slot;
    std::memcpy(b.w.storage, &table, 4);
}

const int32_t kGuids[] = {-3, 0, 5, 7, 100, INT32_MIN};
const uint32_t kObjectTypes[] = {2, 0x10, 0x11, 0, 1, 7, 8, 9, 10, 0xb, 0xc, 0xd, 0xf, 0x12, 0x13, 0x14, 0xffffffff};

Fake *MakeSelector(Builder &b, Tables &t)
{
    Fake *const definition = b.Make(t.definition);
    definition->fields[8] = b.Of({0u, 0u, 1u, 0xffffffffu});
    definition->fields[9] = b.Chance(3) ? kObjectTypes[b.Below(std::size(kObjectTypes))] : b.Of({1u, 2u});
    definition->fields[0x12] = b.rng();
    definition->answers[8] = b.Junk(b.Below(3) ? 1 : 0);
    definition->answers[9] = b.Junk(b.Below(4) ? 1 : 0);
    Fake *const selector = b.Make(t.selector);
    selector->answers[4] = Word(definition);
    selector->answers[28] = static_cast<uint32_t>(kGuids[b.Below(std::size(kGuids))]);
    selector->answers[67] = Word(b.w.fileRef);
    return selector;
}

Fake *MakeObject(Builder &b, Tables &t, uint32_t number)
{
    World &w = b.w;
    Fake *const o = b.Make(t.object);
    o->number = number;
    if (b.Chance(6)) o->flags |= 0x10000;
    if (b.Chance(8)) o->flags |= 0x20000;
    o->flags |= b.rng() & 0x10c1;
    o->secondary = b.rng() & 0x3;
    Fake *const selector = b.Chance(8)   ? w.placeholder
                           : b.Chance(8) ? w.transient
                                         : w.selectors[b.Below(static_cast<uint32_t>(w.selectors.size()))];
    o->answers[61] = Word(selector);
    o->answers[64] = Answer(selector, 4);
    o->answers[98] = b.Of({0x12u, 0xdu, 0x13u, 0x13u, 2u, 0xcu});
    o->answers[104] = b.Junk(0);
    o->answers[114] = b.Junk(b.Below(4) ? 1 : 0);
    o->answers[188] = b.Junk(b.Below(2));
    o->answers[93] = b.Junk(b.Chance(2) ? 0 : b.Of({1u, 0x8000u, 0x100u}), 0xffff);
    o->fields[0x3b] = b.Junk(b.Chance(2) ? 0x9c : b.Of({0u, 0x19cu, 0x9du}), 0xffff);
    Fake *const counters = b.Make(t.counters);
    o->answers[109] = Word(counters);

    Fake *const functions = b.Make(t.functions);
    for (uint32_t index = 0; index < 0x36; ++index) {
        if (b.Below(4)) continue;
        Fake *const function = b.Make(t.function);
        function->answers[6] = b.Junk(b.Chance(2) ? 0 : b.Of({1u, 0x100u, 0x8000u}), 0xffff);
        function->answers[8] = b.Junk(b.Chance(2) ? 0 : b.Of({1u, 0x100u, 0x8000u}), 0xffff);
        functions->byIndex[static_cast<int32_t>(index)] = function;
    }
    o->answers[91] = Word(functions);

    if (!b.Chance(5)) {
        Fake *const table = b.Make(t.interactions);
        table->answers[8] = b.Of({1u, 5u, 5u, 5u, 0u, 0xffffffffu});
        const uint32_t count = b.Below(4);
        table->answers[9] = b.Chance(10) ? 0xffffffffu : count;
        for (uint32_t i = 0; i < count; ++i) {
            Fake *const entry = b.Make(t.entry);
            for (uint32_t n = b.Below(5); n > 0; --n)
                entry->provides.insert(b.Below(Module::kLifeStageCount) * 16 + b.Below(Module::kObjectFunctionCount));
            if (b.Chance(3)) entry->provides.insert(b.Of({0u, 12u * 16 + 15}));
            // A fourteenth life stage, which the module has no groups for.
            if (b.Chance(4)) entry->provides.insert(Module::kLifeStageCount * 16 + b.Below(Module::kObjectFunctionCount));
            table->byIndex[static_cast<int32_t>(i)] = entry;
        }
        o->answers[87] = Word(table);
    }
    if (b.Chance(3)) {
        o->person = b.Make(t.person);
        o->person->object = o;
        o->person->fields[0x20] = b.Junk(b.Below(3) ? 3 : 2, 0xffff);
        o->person->answers[31] = b.Junk(b.Below(3) ? 1 : 0);
    }
    if (b.Chance(2)) {
        Fake *const model = b.Make(t.model);
        model->vbtable = kVbtable;
        model->base = {t.base->slot, model};
        if (b.Below(3)) {
            Fake *const extension = b.Make(t.extension);
            extension->vbtable = kVbtable;
            extension->base = {t.base->slot, extension};
            model->answers[24] = Word(extension);
        }
        o->answers[9] = Word(model);
    }
    return o;
}

// A part's face; `lead` null for the first part.
void MakePart(Builder &b, Tables &t, Fake *object, Fake *lead)
{
    Fake *const part = b.Make(t.part);
    object->part = part;
    object->answers[104] = b.Junk(1);
    part->object = object;
    part->answers[15] = b.Junk(b.Below(2));
    part->host = lead ? lead->part : part;
    if (lead) {
        part->next = lead->part->next;
        lead->part->next = part;
    }
}

std::unique_ptr<World> Build(uint32_t seed)
{
    auto world = std::make_unique<World>();
    World &w = *world;
    std::mt19937 rng(seed * 2654435761u + 11);
    Builder b{w, rng};
    w.fakes.reserve(1200);
    w.module = reinterpret_cast<Module *>(w.storage);
    Module &m = *w.module;
    Tables t = MakeTables(b);
    MakeModuleTable(b);

    w.server = b.Make(t.server);
    w.globals = b.Make(t.globals);
    w.definitions = b.Make(t.definitions);
    w.simulator = b.Make(t.simulator);
    w.persist = b.Make(t.persist);
    w.com = b.Make(t.com);
    w.plain = b.Make(t.plain);
    w.fileRef = b.Make(t.plain);
    w.graph = b.Make(t.graph);
    if (!b.Chance(4)) w.event = b.Make(t.event);
    if (!b.Chance(3)) w.probe = b.Make(t.probe);
    if (!b.Chance(3)) w.debugger = b.Make(t.plain);
    w.stream = b.Make(t.stream);
    w.stream->answers[18] = b.Junk(b.Below(3) ? 0 : 1);
    w.record = b.Make(t.record);
    w.record->answers[4] = Word(w.stream);
    w.globals->answers[3] = Word(w.simulator);
    w.globals->answers[24] = Word(w.definitions);
    m.mRoomConnectivityGraph = b.Chance(4) ? nullptr : reinterpret_cast<cEdithObjectRoomConnectivityGraph *>(w.graph);

    // The definitions.
    for (uint32_t i = 0; i < 5; ++i) w.selectors.push_back(MakeSelector(b, t));
    w.placeholder = MakeSelector(b, t);
    w.transient = MakeSelector(b, t);
    w.definitions->answers[37] = Word(w.placeholder);
    w.definitions->answers[38] = Word(w.transient);
    const auto anySelector = [&]() { return w.selectors[b.Below(static_cast<uint32_t>(w.selectors.size()))]; };
    std::vector<Fake *> behaviors;
    for (uint32_t i = 0; i < 4; ++i) behaviors.push_back(b.Make(t.behavior));
    for (Fake *selector : w.selectors) selector->answers[18] = b.Chance(4) ? 0 : Word(behaviors[b.Below(4)]);
    w.definitions->answers[18] = b.Chance(3) ? 0 : Word(anySelector());
    for (uint32_t i = 0, n = b.Below(3); i < n; ++i) w.definitions->byIndex[static_cast<int32_t>(kSelectors19 + i)] = anySelector();
    w.definitions->answers[11] = b.Below(4);
    for (uint32_t i = 0; i < 4; ++i)
        if (b.Below(3)) w.definitions->byIndex[static_cast<int32_t>(kSelectorsAt + i)] = anySelector();
    for (int32_t i = 0; i < 6; ++i) {
        if (b.Chance(2)) w.definitions->byIndex[static_cast<int32_t>(kBySaveIndex) + i] = anySelector();
        if (b.Below(3)) {
            Fake *const saved = b.Make(t.saved);
            saved->answers[6] = b.Of({2u, 2u, 1u, 0x10u});
            saved->answers[8] = b.Below(3);
            saved->answers[9] = b.rng();
            w.definitions->byIndex[static_cast<int32_t>(kSaved) + i] = saved;
        }
    }
    for (int32_t i = 0; i < 2; ++i) w.definitions->byIndex[static_cast<int32_t>(kRecords) + i] = anySelector();

    // The objects, some of them the parts of multi-tile ones.
    const uint32_t count = 1 + b.Below(8);
    Fake *lead = nullptr;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t number = b.Chance(12) ? 0x8001 + i : 1 + i;
        Fake *const object = MakeObject(b, t, number);
        if (lead && b.Below(3)) MakePart(b, t, object, lead);
        else if (b.Chance(3)) MakePart(b, t, lead = object, nullptr);
        else lead = nullptr;
        w.objects.push_back(object);
        w.byNumber[static_cast<int16_t>(number)] = object;
    }
    const auto anyObject = [&]() { return w.objects[b.Below(count)]; };
    for (uint32_t i = 0; i < count; ++i) {
        Fake *const object = w.objects[i];
        if (i + 1 < count && b.Below(3)) object->holder = w.objects[i + 1 + b.Below(count - i - 1)];
        for (uint32_t n = b.Below(4); n > 0; --n) {
            Fake *const slot = b.Make(t.slot);
            slot->answers[4] = b.Junk(b.Chance(3) ? b.Of({0u, 0x7000u}) : anyObject()->number, 0xffff);
            object->slots.push_back(slot);
            object->held.push_back(b.Chance(4) ? nullptr : anyObject());
        }
    }
    // Objects not in the module yet.
    for (uint32_t i = 0; i < 4; ++i) {
        Fake *const object = MakeObject(b, t, 0);
        if (b.Below(4)) MakePart(b, t, object, nullptr);
        w.spare.push_back(object);
    }
    if (Fake *const object = anyObject(); object->person && b.Below(4)) w.selected = object->person;
    w.simulator->fields[3] = b.Junk(b.Chance(5) ? 0 : anyObject()->number, 0xffff);

    // The module's containers.
    const auto asObject = [](Fake *f) { return reinterpret_cast<ifaces::cTSObject *>(f); };
    const auto counted = [](Fake *f) { return cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(f)); };
    auto &slots = reinterpret_cast<ServiceRefVector &>(m.mObjectsBegin);
    auto &states = *::new (&m.mObjectStates) std::vector<uint32_t>;
    for (uint32_t i = 0; i < count; ++i) {
        slots.PushBack(b.Chance(5) ? nullptr : w.objects[i]);
        states.push_back(rng());
    }
    auto &listed = *::new (&m.mObjectList) ListedObjects;
    std::vector<Fake *> order = w.objects;
    std::shuffle(order.begin(), order.end(), rng);
    for (Fake *f : order) listed.push_back(asObject(f));
    auto &unread = *::new (&m.mUnreadObjects) ListedObjects;
    for (uint32_t i = 0, n = b.Below(5); i < n; ++i) unread.push_back(b.Chance(4) ? nullptr : asObject(anyObject()));
    for (auto *layout : {&m.mPendingDeletes, &m.mFlaggedForDelete}) {
        auto &ids = *::new (layout) ObjectIdList;
        for (uint32_t i = 0, n = b.Below(7); i < n; ++i) ids.push_back(static_cast<int16_t>(anyObject()->number));
    }
    auto &persons = *::new (&m.mPersons) CountedVector;
    for (Fake *object : w.objects)
        if (object->person) persons.push_back(counted(object->person));
    auto &kinds = *::new (&m.mObjectsOfKinds0d12) CountedVector;
    for (uint32_t i = 0, n = b.Below(3); i < n; ++i) kinds.push_back(counted(anyObject()));
    auto &instances = *::new (&m.mInstancesByGuid) InstancesByGuid;
    for (const int32_t guid : kGuids) {
        if (b.Chance(2)) continue;
        auto *const vector = new ServiceRefVector{};
        for (uint32_t i = 0, n = b.Below(4); i < n; ++i) vector->PushBack(anyObject());
        instances[guid] = vector;
    }
    w.groups.resize(kGroups);
    for (Module::ObjectGroup &group : w.groups)
        for (uint32_t i = 0, n = b.Below(3); i < n; ++i) group.insert(cRZAutoRefCount<ifaces::cTSObject>(asObject(anyObject())));
    m.mObjectGroupsBegin = w.groups.data();
    m.mObjectGroupsEnd = m.mObjectGroupsEndCapacity = w.groups.data() + w.groups.size();
    for (auto &row : m.mInteractionGroups) {
        for (auto &map : row) {
            auto &group = *::new (&map) Module::InteractionGroup;
            if (b.Below(8)) continue;
            Fake *const object = b.Chance(2) ? w.spare[b.Below(4)] : anyObject();
            group[cRZAutoRefCount<ifaces::cTSObject>(asObject(object))].push_back(b.Below(9));
        }
    }
    m.mLoadVersion = static_cast<int32_t>(b.Of({0xffffffffu, 0x20u, 0x15u}));
    m.mLoadStep = 0;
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
        const auto run = [&](void *function) {
            auto world = Build(seed);
            std::mt19937 rng(seed ^ rva);
            Builder b{*world, rng};
            Outcome outcome;
            *GameAddress<uint32_t>(0x10cc288) = Word(world->globals);
            *GameAddress<uint32_t>(0x10cc294) = Word(world->debugger);
            *GameAddress<uint32_t>(0x10faf6c) = Word(world->persist);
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
        if (!(original == ours)) {
            size_t at = 0;
            while (at < original.log.size() && at < ours.log.size() && original.log[at] == ours.log[at]) ++at;
            size_t state = 0;
            while (state < original.state.size() && state < ours.state.size() && original.state[state] == ours.state[state])
                ++state;
            const auto word = [](const std::vector<uint32_t> &v, size_t i) { return i < v.size() ? v[i] : 0u; };
            ctx.Fail("0x%x seed %u: result %x/%x, log %zu/%zu words (first difference %zu after %x %x %x %x: %x/%x), "
                     "state %zu/%zu at %zu: %x/%x",
                     rva, seed, word(original.result, 0), word(ours.result, 0), original.log.size(), ours.log.size(), at,
                     at > 3 ? original.log[at - 4] : 0u, at > 2 ? original.log[at - 3] : 0u,
                     at > 1 ? original.log[at - 2] : 0u, at > 0 ? original.log[at - 1] : 0u, word(original.log, at),
                     word(ours.log, at), original.state.size(), ours.state.size(), state, word(original.state, state),
                     word(ours.state, state));
            return;
        }
    }
}

template <class Fn> Fn Cast(void *function) { return reinterpret_cast<Fn>(function); }

Fake *AnyObject(World &w, Builder &b) { return w.objects[b.Below(static_cast<uint32_t>(w.objects.size()))]; }
Fake *AnySelector(World &w, Builder &b) { return w.selectors[b.Below(static_cast<uint32_t>(w.selectors.size()))]; }

// The number of an object, now and then of none, under junk the low half is read past.
uint32_t AnyNumber(World &w, Builder &b) { return b.Junk(b.Chance(12) ? 0x7000 : AnyObject(w, b)->number, 0xffff); }

// Now and then an object forwards primitives without having the multi-tile face.
void LoseFaces(World &w, Builder &b)
{
    for (Fake *object : w.objects)
        if (!object->part && b.Chance(8)) object->answers[104] = b.Junk(1);
}

// What slot 15 makes in turn, and the numbers slot 14 gives them.
void ScriptCreations(World &w, Builder &b, bool numbers)
{
    for (Fake *spare : w.spare) {
        w.creations.push_back(b.Chance(8) ? nullptr : spare);
        if (numbers) w.numbers.push_back(b.Chance(8) ? 0 : b.Of({0x40u, 0x8040u}) + static_cast<uint32_t>(w.numbers.size()));
    }
}

} // namespace

DIFF_TEST(EdithObjModule6_InsertObject, 0x422910)
{
    Compare(ctx, 0x422910, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        for (uint32_t n = 1 + b.Below(4), i = 0; i < n; ++i) {
            const uint32_t number = b.Chance(2)   ? 0
                                    : b.Chance(5) ? b.Of({0x8000u, 0xffffu})
                                                  : 1 + b.Below(static_cast<uint32_t>(w.objects.size()) + 4);
            r.push_back(static_cast<uint16_t>(Cast<uint32_t(__thiscall *)(void *, void *, uint32_t, uint32_t)>(f)(
                w.module, w.spare[i], b.Junk(number, 0xffff), b.Junk(b.Below(2)))));
        }
    }, 600);
}

DIFF_TEST(EdithObjModule6_AddObject, 0x422d70)
{
    Compare(ctx, 0x422d70, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        for (Fake *spare : w.spare)
            r.push_back(static_cast<uint16_t>(Cast<uint32_t(__thiscall *)(void *, void *, uint32_t)>(f)(
                w.module, spare, b.Junk(b.Chance(2) ? 0 : 1 + b.Below(12), 0xffff))));
    }, 300);
}

DIFF_TEST(EdithObjModule6_AddToInteractionGroups, 0x422f40)
{
    Compare(ctx, 0x422f40, [](void *f, World &w, Builder &, std::vector<uint32_t> &) {
        for (Fake *object : w.spare) Cast<void(__thiscall *)(void *, void *)>(f)(w.module, object);
        for (Fake *object : w.objects) Cast<void(__thiscall *)(void *, void *)>(f)(w.module, object);
    }, 300);
}

DIFF_TEST(EdithObjModule6_CreateObjectInterface, 0x4258e0)
{
    Compare(ctx, 0x4258e0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        Fake *const selector = b.Chance(12) ? nullptr : AnySelector(w, b);
        if (selector) {
            Fake *const definition = Pointer<Fake>(Answer(selector, 4));
            definition->fields[9] = kObjectTypes[b.Below(std::size(kObjectTypes))];
        }
        if (b.Chance(3)) w.creations.push_back(w.spare[0]);
        w.madeRefuses = b.Chance(4);
        Fake *const lead = b.Chance(3) ? nullptr : AnyObject(w, b);
        void *out = nullptr;
        r.push_back(static_cast<uint8_t>(Cast<uint32_t(__thiscall *)(void *, uint32_t, void **, void *, void *)>(f)(
            w.module, b.Of({kObjectIid, kPersonIid, kPartIid}), &out, selector, lead)));
        r.push_back(w.IdOf(out));
    }, 800);
}

DIFF_TEST(EdithObjModule6_CreateObject, 0x429310)
{
    Compare(ctx, 0x429310, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        Fake *const selector = b.Chance(16) ? nullptr : AnySelector(w, b);
        if (selector && b.Chance(16)) selector->answers[4] = 0;
        ScriptCreations(w, b, true);
        // The parts: the lead's own definition comes up among them.
        const uint32_t parts = b.Below(5);
        for (uint32_t i = 0; i < parts; ++i)
            w.definitions->byIndex[static_cast<int32_t>(kParts + i)] = Pointer<Fake>(Answer(w.spare[b.Below(4)], 61));
        if (b.Chance(3)) // everything works
            for (uint32_t i = 0; i < 4; ++i) {
                w.creations[i] = w.spare[i];
                w.numbers[i] = 0x40 + i;
                w.spare[i]->flags = 0;
            }
        r.push_back(static_cast<uint16_t>(Cast<uint32_t(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t)>(f)(
            w.module, selector, b.rng(), b.rng(), b.Junk(b.Below(2)))));
    }, 1200);
}

DIFF_TEST(EdithObjModule6_AnnounceCutout, 0x42b5a0)
{
    Compare(ctx, 0x42b5a0, [](void *f, World &w, Builder &, std::vector<uint32_t> &) {
        for (Fake *object : w.objects) Cast<void(__cdecl *)(void *)>(f)(object);
    }, 300);
}

DIFF_TEST(EdithObjModule6_FlagForDeletion, 0x42a570)
{
    Compare(ctx, 0x42a570, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        LoseFaces(w, b);
        Cast<void(__thiscall *)(void *, void *, uint32_t)>(f)(w.module, b.Chance(12) ? nullptr : AnyObject(w, b),
                                                              b.Junk(b.Below(2)));
    }, 800);
}

DIFF_TEST(EdithObjModule6_DeleteDeferred, 0x423150)
{
    Compare(ctx, 0x423150, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        LoseFaces(w, b);
        const auto call = Cast<void(__thiscall *)(void *, uint32_t, uint32_t)>(f);
        for (uint32_t n = 1 + b.Below(3); n > 0; --n) call(w.module, AnyNumber(w, b), b.Junk(b.Below(2)));
    }, 1200);
}

DIFF_TEST(EdithObjModule6_DestroyObject, 0x428dc0)
{
    Compare(ctx, 0x428dc0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        Cast<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(f)(w.module, AnyNumber(w, b), b.Junk(b.Below(2)),
                                                                          b.Junk(b.Below(2)));
    }, 1200);
}

DIFF_TEST(EdithObjModule6_DeleteObject, 0x428810)
{
    Compare(ctx, 0x428810, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        Cast<void(__thiscall *)(void *, uint32_t)>(f)(w.module, AnyNumber(w, b));
    }, 1200);
}

DIFF_TEST(EdithObjModule6_LoadObjectIndex, 0x42ea30)
{
    Compare(ctx, 0x42ea30, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        ScriptCreations(w, b, false);
        const int32_t count = b.Chance(12) ? -1 : static_cast<int32_t>(b.Below(5));
        w.words.push_back(count);
        for (int32_t i = 0; i < count; ++i) {
            w.words.push_back(static_cast<int32_t>(b.Chance(8) ? 0 : b.Below(12)));
            w.words.push_back(static_cast<int32_t>(b.Below(6)));
        }
        r.push_back(static_cast<uint8_t>(Cast<uint32_t(__thiscall *)(void *, void *, uint32_t)>(f)(w.module, w.stream,
                                                                                                   b.rng())));
    }, 800);
}

// Each step on its own, from any state of the load.
DIFF_TEST(EdithObjModule6_LoadStep, 0x42bd00)
{
    Compare(ctx, 0x42bd00, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        Module &m = *w.module;
        m.mLoadStep = b.Chance(4) ? 4 : b.Below(11);
        if (m.mLoadStep == 10) m.mLoadStep = 0xffffffff;
        if (m.mLoadStep == 5 || b.Chance(2)) {
            ++w.record->refs;
            m.mObjectIndexRecord = reinterpret_cast<cIGZUnknown *>(w.record);
        }
        if (b.Chance(6)) At<ListedObjects>(m.mUnreadObjects).clear();
        auto &listed = At<ListedObjects>(m.mObjectList);
        if (b.Chance(3)) listed.push_front(nullptr);
        if (b.Chance(3))
            for (uint32_t i = 0, n = b.Below(12); i < n; ++i) listed.push_back(listed.back());
        if (b.Chance(4)) listed.clear();
        for (Fake *selector : w.selectors)
            if (b.Chance(6)) selector->answers[4] = 0;
        if (b.Chance(4)) w.placeholder->answers[4] = 0;
        w.records.push_back({b.Chance(3) ? nullptr : w.record, b.Chance(2) ? 0 : 0xffffff9e});
        for (uint32_t i = 0; i < 3; ++i) w.words.push_back(static_cast<int32_t>(b.rng()));
        uint8_t done = static_cast<uint8_t>(b.rng());
        r.push_back(static_cast<uint8_t>(Cast<uint32_t(__thiscall *)(void *, void *, uint8_t *)>(f)(w.module, w.fileRef,
                                                                                                    &done)));
        r.push_back(done);
    }, 2000);
}

// A whole load, as slot 6 steps it.
DIFF_TEST(EdithObjModule6_LoadAll, 0x42bd00)
{
    Compare(ctx, 0x42bd00, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        if (b.Chance(8)) w.records.push_back({nullptr, 0xffffff9e});
        else w.records.push_back({w.record, 0});
        w.records.push_back({b.Chance(3) ? nullptr : w.record, 0});
        for (int32_t word : {7, 0x20, 9}) w.words.push_back(word);
        uint8_t done = 0;
        for (uint32_t steps = 0; !done && steps < 40; ++steps) {
            r.push_back(static_cast<uint8_t>(Cast<uint32_t(__thiscall *)(void *, void *, uint8_t *)>(f)(
                w.module, w.fileRef, &done)));
            r.push_back(done);
        }
    }, 300);
}

DIFF_TEST(EdithObjModule6_PostLoadPass, 0x429a70)
{
    Compare(ctx, 0x429a70, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        auto &listed = At<ListedObjects>(w.module->mObjectList);
        // Holders in a ring, or not listed, and an empty entry.
        if (b.Chance(3)) AnyObject(w, b)->holder = AnyObject(w, b);
        if (b.Chance(4)) w.objects.back()->holder = w.objects.front();
        if (b.Chance(4)) AnyObject(w, b)->holder = w.spare[0];
        if (b.Chance(4)) listed.push_back(nullptr);
        if (b.Chance(8)) listed.clear();
        Cast<void(__thiscall *)(void *, uint32_t)>(f)(w.module, b.rng());
    }, 1000);
}
