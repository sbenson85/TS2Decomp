// Differential tests for cEdithObjectModule's end of life and object records (lane 261222zb,
// src/simantics/cEdithObjectModuleSlice5.cpp): Release (both faces), the destructors and slots 87 and 88.
//
// Both sides run the same call on the same seeded world: the original by RVA, ours through the installed hook row. The
// module's own slots and every object it reaches (objects, selectors, segments, records, streams, the persist system,
// the lot, the definition table, models) are fakes whose slots log who was asked, the slot and the arguments. The
// world is rebuilt at one fixed address, so containers hashed by pointer iterate the same on both sides. Compared: the
// result, the ordered log, the reference counts, and the heap (net blocks and bytes; for slot 88 also the allocations
// made; for the destructors the sizes of the blocks freed).
//
// Narrowing (docs/verification.md): what the original dereferences without a test is non-null (the objects a number
// names, so only the first creation may fail, 0x426216; their selector and master; the current lot, 0x425be7; the
// definition table; the segment vector of slots 87 and 88 is not empty, 0x423f27 / 0x425e0a, and in slot 87 its first
// segment when a skin key is copied, 0x423f27). The destructor's stores into the object itself (the two vtable words
// and the emptied containers) are not compared: the module is dead after it.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "hooked_table.h"

#include "game/game.h"
#include "ifaces/cTSObject.h"
#include "rz/MessageIdSet.h"
#include "rz/RZMemory.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "sg/cObjectModule.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cTSInventory.h"
#include "ts/cTSObjectGroup.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <new>
#include <random>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <windows.h>

namespace {

constexpr uint32_t kFakeSlots = 300;
constexpr uint32_t kPackedIid = 0x3b2271bb, kOStreamIid = 0xc51b11cb, kIStreamIid = 0x51b11bd;
constexpr uint32_t kMaterialType = 0x49596978, kTextureType = 0x1c4a276c;

using Module = cEdithObjectModule;

struct Fake {
    void **vt = nullptr;
    uint32_t id = 0;
    int32_t refs = 1;
    std::map<uint32_t, uint32_t> answers; // by slot
    std::map<uint32_t, Fake *> faces;     // by iid
};

// A scene model: released through its virtual base.
struct Model {
    void **vt = nullptr;
    const int32_t *vbtable = nullptr;
    Fake base;
};
const int32_t kVbTable[3] = {-4, 4, 4};

struct Vt {
    void *slot[kFakeSlots]{};
};

struct World {
    alignas(Module) uint8_t storage[sizeof(Module)]{};
    Module *module = nullptr;
    std::array<Fake, 160> fakes;
    uint32_t fakeCount = 0;
    std::array<Model, 8> models;
    uint32_t modelCount = 0;
    std::array<Vt, 24> tables;
    uint32_t tableCount = 0;
    std::vector<uint32_t> log;
    std::mt19937 rng;

    std::map<int, Fake *> byNumber;
    std::vector<uint32_t> script;          // what the record's stream reads, in order
    size_t reads = 0;
    std::vector<int16_t> creations;        // what CreateObject answers, in order
    size_t created = 0;
    std::vector<int16_t> subtree;          // slot 284
    std::vector<cGZPersistResourceKey> skinKeys; // slot 285 hands these out, some per object
    std::vector<Fake *> contentSegments;   // GetSegmentsForGroup
    std::vector<Fake *> definitions;
    Fake *segment = nullptr, *record = nullptr, *stream = nullptr, *persist = nullptr, *controller = nullptr,
         *lot = nullptr, *globals = nullptr, *defTable = nullptr;
    uint32_t lotGroup = 0, reserved = 0, salt = 0, createdRecords = 1;
    bool noSegment = false;
    uint16_t placement[4]{};
    // The fake connectivity graph: a table pointer for the object and one for its counted face.
    void **graph[2]{};

    uint32_t IdOf(const void *p) const
    {
        if (!p) return 0;
        const auto *at = static_cast<const uint8_t *>(p);
        if (at >= storage && at < storage + sizeof(storage)) return 0x80000000u + static_cast<uint32_t>(at - storage);
        for (uint32_t i = 0; i < fakeCount; ++i)
            if (p == &fakes[i]) return fakes[i].id;
        for (uint32_t i = 0; i < modelCount; ++i)
            if (p == &models[i]) return 0x7000 + i;
        const auto *tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
        if (p >= tib->StackLimit && p < tib->StackBase) return 0x57ac57ac;
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
    }
    uint32_t Arg(uint32_t value) const { return IdOf(reinterpret_cast<void *>(static_cast<uintptr_t>(value))); }
    void Log(std::initializer_list<uint32_t> words) { log.insert(log.end(), words); }
    void LogKey(const cGZPersistResourceKey &key) { Log({key.type, key.group, key.instance, key.resource}); }
    uint32_t Read() { return reads < script.size() ? script[reads++] : 0; }

    uint32_t Below(uint32_t n) { return rng() % n; }
    bool Chance(uint32_t oneIn) { return rng() % oneIn == 0; }
    uint32_t Junk(uint32_t low, uint32_t mask = 0xff) { return (static_cast<uint32_t>(rng()) & ~mask) | (low & mask); }
};

World *gW = nullptr;      // the world a slot logs to
alignas(World) uint8_t gWorldStorage[sizeof(World)];

uint32_t Word(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
template <class T> T *Pointer(uint32_t word) { return reinterpret_cast<T *>(static_cast<uintptr_t>(word)); }
uint32_t Answer(Fake *self, uint32_t slot)
{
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
template <uint32_t S> uint32_t __fastcall F2(Fake *self, void *, uint32_t a, uint32_t b)
{
    gW->Log({self->id, S, gW->Arg(a), gW->Arg(b)});
    return Answer(self, S);
}

// The counting slots also run while the fixture is built (gW null).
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
    const auto found = self->faces.find(iid);
    if (found == self->faces.end()) return 0x100;
    *out = found->second;
    ++found->second->refs;
    return 1;
}

// ---- the module's own slots ----
uint32_t __fastcall DeletingSlot(void *self, void *, uint32_t flags)
{
    gW->Log({gW->IdOf(self), 108, flags});
    return 0;
}
uint32_t __fastcall CreateObjectSlot(void *, void *, Fake *definition, uint32_t a, uint32_t b, uint32_t c)
{
    const int16_t number = gW->created < gW->creations.size() ? gW->creations[gW->created++] : 0;
    gW->Log({16, gW->IdOf(definition), a, b, c, static_cast<uint16_t>(number)});
    return gW->Junk(static_cast<uint16_t>(number), 0xffff);
}
uint32_t __fastcall FindObjectSlot(void *, void *, uint32_t number)
{
    gW->Log({29, number});
    const auto found = gW->byNumber.find(static_cast<int>(number));
    return found == gW->byNumber.end() ? 0 : Word(found->second);
}
uint32_t __fastcall ObjectCountSlot(void *, void *)
{
    gW->Log({44});
    return gW->reserved;
}
uint32_t __fastcall DeleteRecordsSlot(void *, void *, uint32_t id, uint32_t group, void *segment)
{
    gW->Log({90, id, group, gW->IdOf(segment)});
    return 1;
}

// ---- objects ----
uint32_t __fastcall SubtreeSlot(Fake *self, void *, std::vector<int16_t> *ids, uint32_t a, uint32_t b, uint32_t c,
                                uint32_t d, uint32_t skipChildren)
{
    gW->Log({self->id, 284, a, b, c, d, skipChildren, static_cast<uint32_t>(ids->size())});
    for (const int16_t number : gW->subtree) ids->push_back(number);
    return 1;
}
struct Sink {
    virtual void AddKey(const cGZPersistResourceKey *key) = 0;
};
uint32_t __fastcall SkinKeysSlot(Fake *self, void *, Sink *sink)
{
    gW->Log({self->id, 285});
    for (uint32_t i = 0, n = Answer(self, 285); i < n && !gW->skinKeys.empty(); ++i)
        sink->AddKey(&gW->skinKeys[(self->id + i) % gW->skinKeys.size()]);
    return 0;
}
uint32_t __fastcall WriteSlot(Fake *self, void *, void *stream, uint32_t includeModel)
{
    gW->Log({self->id, 286, gW->IdOf(stream), includeModel & 0xff});
    return Answer(self, 286);
}
uint32_t __fastcall ReadSlot(Fake *self, void *, void *stream, std::map<int16_t, int16_t> *remap, uint32_t includeModel,
                             uint32_t version)
{
    gW->Log({self->id, 287, gW->IdOf(stream), static_cast<uint32_t>(remap->size()), includeModel & 0xff, version});
    remap->emplace(static_cast<int16_t>(self->id), static_cast<int16_t>(remap->size()));
    return 1;
}
uint32_t __fastcall RemapSlot(Fake *self, void *, std::map<int16_t, int16_t> *remap, uint32_t offset, uint32_t runTree)
{
    gW->Log({self->id, 288, static_cast<uint32_t>(remap->size()), offset & 0xffff, runTree & 0xff});
    return 1;
}
uint32_t __fastcall LightingSlot(Fake *self, void *, uint32_t enabled, uint32_t value)
{
    gW->Log({self->id, 49, enabled & 0xff, value});
    return 0;
}
uint32_t __fastcall FacingSlot(Fake *self, void *, const int32_t *facing, uint32_t flag)
{
    gW->Log({self->id, 170, static_cast<uint32_t>(*facing), flag & 0xff});
    return 0;
}
uint32_t __fastcall AttributeSlot(Fake *self, void *, uint32_t index, uint32_t value)
{
    gW->Log({self->id, 14, index & 0xffff, value & 0xffff});
    return 0;
}
uint32_t __fastcall PlacementSlot(Fake *self, void *, uint32_t metadata, const uint16_t *placement)
{
    gW->Log({self->id, 202, metadata, placement == gW->placement ? 1u : 0u});
    return 0;
}
uint32_t __fastcall ModelSlot(Fake *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    gW->Log({self->id, 9, classId, iid});
    const uint32_t answer = Answer(self, 9);
    const uint32_t model = Answer(self, 10);
    if (model) {
        auto *const found = Pointer<Model>(model);
        *out = found;
        ++found->base.refs;
    }
    return answer;
}
uint32_t __fastcall ModelShowSlot(Model *self, void *, uint32_t on)
{
    gW->Log({gW->IdOf(self), 84, on});
    return 0;
}

// ---- segments, records, streams ----
uint32_t __fastcall TestRecordSlot(Fake *self, void *, const cGZPersistResourceKey *key)
{
    gW->Log({self->id, 20});
    gW->LogKey(*key);
    const uint32_t mix = (key->type >> 3) + key->instance * 5 + key->resource * 3 + key->group + gW->salt + self->id;
    return ((mix % 3) != 0) ? 0x5501u : 0x5500u;
}
uint32_t __fastcall OpenSlot(Fake *self, void *, const cGZPersistResourceKey *key, void **out, uint32_t mode)
{
    gW->Log({self->id, 22, mode});
    gW->LogKey(*key);
    if (!Answer(self, 22)) return 0x100;
    ++gW->record->refs;
    *out = gW->record;
    return 1;
}
uint32_t __fastcall CreateSlot(Fake *self, void *, const cGZPersistResourceKey *key, void **out)
{
    gW->Log({self->id, 23});
    gW->LogKey(*key);
    if (!Answer(self, 23)) return 0x100;
    ++gW->record->refs;
    *out = gW->record;
    return 1;
}
uint32_t __fastcall DeleteKeySlot(Fake *self, void *, const cGZPersistResourceKey *key)
{
    gW->Log({self->id, 26});
    gW->LogKey(*key);
    return 1;
}
template <uint32_t S> uint32_t __fastcall GetSlot(Fake *self, void *, uint32_t *value)
{
    *value = gW->Read();
    gW->Log({self->id, S, *value});
    return 1;
}
// Slot 87 writes: the setters only log.
template <uint32_t S> uint32_t __fastcall SetSlot(Fake *self, void *, uint32_t value)
{
    gW->Log({self->id, S, value});
    return 1;
}
uint32_t __fastcall SetOwnerSlot(Fake *self, void *, cIGZUnknown *owner)
{
    const auto *const variant = static_cast<const cRZVariant *>(static_cast<cIGZVariant *>(owner));
    gW->Log({self->id, 19, variant->mType, variant->mUint32});
    owner->AddRef();
    owner->Release();
    return 0;
}

// ---- the persist system ----
uint32_t __fastcall FindSegmentSlot(Fake *self, void *, const cGZPersistResourceKey *key, uint32_t iid, void **out)
{
    gW->Log({self->id, 34, iid});
    gW->LogKey(*key);
    if (gW->noSegment) return 0;
    ++gW->segment->refs;
    *out = gW->segment;
    return 1;
}
uint32_t __fastcall SegmentsSlot(Fake *self, void *, uint32_t group, ServiceRefVector *out)
{
    gW->Log({self->id, 48, group});
    for (Fake *segment : gW->contentSegments) out->PushBack(segment);
    return 0;
}
uint32_t __fastcall CopySlot(Fake *self, void *, const cGZPersistResourceKey *from, void *fromSegment,
                             const cGZPersistResourceKey *to, void *toSegment)
{
    gW->Log({self->id, 37, gW->IdOf(fromSegment), gW->IdOf(toSegment)});
    gW->LogKey(*from);
    gW->LogKey(*to);
    return ((from->resource + gW->salt) % 3) != 0 ? 0x7701u : 0x7700u;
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
int32_t __cdecl StandReserve(int32_t count, uint32_t group, cIGZPersistDBSegment *segment)
{
    gW->Log({0x4eabf0, static_cast<uint32_t>(count), group, gW->IdOf(segment)});
    return static_cast<int32_t>(gW->createdRecords);
}

// The image's cached-service cells, restored when the test ends.
struct Cells {
    static constexpr uint32_t kRva[] = {0x10cc288, 0x10cc2a8, 0x10faf6c, 0x10c95d4, 0x10c95d8};
    uint32_t saved[std::size(kRva)];
    alignas(8) uint8_t allocator[16]{};
    Cells()
    {
        for (size_t i = 0; i < std::size(kRva); ++i) saved[i] = *GameAddress<uint32_t>(kRva[i]);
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
    shape::StandIn reserve{0x4eabf0, &cTSInventory::ReserveObjectIds, &StandReserve};
};

// ---- the fixture ----
#define SLOT(table, fn, n) (table)->slot[n] = reinterpret_cast<void *>(&fn)

Vt *NewTable(World &w)
{
    Vt *const t = &w.tables.at(w.tableCount++);
    t->slot[0] = reinterpret_cast<void *>(&QuerySlot);
    t->slot[1] = reinterpret_cast<void *>(&AddRefSlot);
    t->slot[2] = reinterpret_cast<void *>(&ReleaseSlot);
    return t;
}
Fake *Make(World &w, Vt *table)
{
    Fake *const f = &w.fakes.at(w.fakeCount);
    f->id = 0x1000 + w.fakeCount++;
    f->vt = table->slot;
    return f;
}

struct Tables {
    Vt *module, *object, *selector, *master, *segment, *packed, *record, *stream, *persist, *controller, *lot, *globals,
        *defTable, *output, *plain;
};

Tables MakeTables(World &w)
{
    Tables t{};
    for (Vt **at = &t.module; at <= &t.plain; ++at) *at = NewTable(w);
    SLOT(t.module, CreateObjectSlot, 16);
    SLOT(t.module, FindObjectSlot, 29);
    SLOT(t.module, ObjectCountSlot, 44);
    SLOT(t.module, DeleteRecordsSlot, 90);
    SLOT(t.module, DeletingSlot, 108);
    SLOT(t.object, ModelSlot, 9);
    SLOT(t.object, AttributeSlot, 14);
    SLOT(t.object, F0<47>, 47);
    SLOT(t.object, LightingSlot, 49);
    SLOT(t.object, F0<61>, 61);
    SLOT(t.object, F0<105>, 105);
    SLOT(t.object, FacingSlot, 170);
    SLOT(t.object, PlacementSlot, 202);
    SLOT(t.object, F0<205>, 205);
    SLOT(t.object, SubtreeSlot, 284);
    SLOT(t.object, SkinKeysSlot, 285);
    SLOT(t.object, WriteSlot, 286);
    SLOT(t.object, ReadSlot, 287);
    SLOT(t.object, RemapSlot, 288);
    SLOT(t.selector, F0<27>, 27);
    SLOT(t.master, F0<28>, 28);
    SLOT(t.segment, F0<8>, 8);
    SLOT(t.segment, F0<10>, 10);
    SLOT(t.segment, TestRecordSlot, 20);
    SLOT(t.segment, OpenSlot, 22);
    SLOT(t.segment, CreateSlot, 23);
    SLOT(t.segment, F1<24>, 24);
    SLOT(t.segment, DeleteKeySlot, 26);
    SLOT(t.packed, F0<6>, 6);
    SLOT(t.stream, GetSlot<8>, 8);
    SLOT(t.stream, GetSlot<9>, 9);
    SLOT(t.stream, SetOwnerSlot, 19);
    SLOT(t.output, SetSlot<8>, 8);
    SLOT(t.output, SetSlot<9>, 9);
    SLOT(t.persist, F1<11>, 11);
    SLOT(t.persist, FindSegmentSlot, 34);
    SLOT(t.persist, CopySlot, 37);
    SLOT(t.persist, SegmentsSlot, 48);
    SLOT(t.persist, F0<52>, 52);
    SLOT(t.persist, F0<53>, 53);
    SLOT(t.controller, F0<10>, 10);
    SLOT(t.lot, F0<8>, 8);
    SLOT(t.lot, F0<18>, 18);
    SLOT(t.globals, F0<24>, 24);
    SLOT(t.defTable, F1<14>, 14);
    SLOT(t.defTable, F0<37>, 37);
    return t;
}

// The world at its fixed address; the module's storage is zeroed and carries the fake table.
World &Fresh(uint32_t seed, Tables &t)
{
    World &w = *::new (gWorldStorage) World;
    w.rng.seed(seed * 2654435761u + 11);
    w.log.reserve(1u << 14);
    w.module = reinterpret_cast<Module *>(w.storage);
    t = MakeTables(w);
    void **const table = t.module->slot;
    std::memcpy(w.storage, &table, 4);
    return w;
}

// ---- the record world (slots 87 and 88) ----
void BuildRecords(World &w, Tables &t)
{
    w.segment = Make(w, t.segment);
    w.record = Make(w, t.record);
    w.stream = Make(w, t.stream);
    w.persist = Make(w, t.persist);
    w.controller = Make(w, t.controller);
    w.lot = Make(w, t.lot);
    w.globals = Make(w, t.globals);
    w.defTable = Make(w, t.defTable);
    w.noSegment = w.Chance(8);
    w.salt = w.Below(1000);
    w.lotGroup = 0x7f000000 + w.Below(3);
    w.persist->answers[11] = w.lotGroup;
    w.controller->answers[10] = Word(w.lot);
    w.lot->answers[8] = Word(Make(w, t.plain));
    w.lot->answers[18] = w.Chance(3) ? ~0u : w.Below(20);
    w.globals->answers[24] = Word(w.defTable);
    w.segment->answers[8] = w.Junk(w.Chance(8) ? 0 : 1);
    w.segment->answers[22] = !w.Chance(8);
    w.segment->answers[23] = !w.Chance(8);
    if (w.Chance(2)) {
        Fake *const packed = Make(w, t.packed);
        packed->answers[6] = w.Chance(4) ? w.Below(3) * 2 : 1;
        w.segment->faces[kPackedIid] = packed;
    }
    if (!w.Chance(6)) w.record->faces[w.Chance(2) ? kOStreamIid : kIStreamIid] = w.stream;
    for (const uint32_t iid : {kOStreamIid, kIStreamIid})
        if (!w.Chance(6)) w.record->faces[iid] = w.stream;

    for (uint32_t i = 0; i < 7; ++i) {
        Fake *const o = Make(w, t.object);
        Fake *const selector = Make(w, t.selector);
        Fake *const master = Make(w, t.master);
        master->answers[28] = static_cast<uint32_t>(w.rng());
        selector->answers[27] = Word(master);
        o->answers[61] = Word(selector);
        o->answers[105] = static_cast<uint32_t>(w.rng());
        o->answers[285] = w.Below(4);
        o->answers[286] = w.Junk(w.Chance(12) ? 0 : 1);
        // True only with a model to give, as the real slot answers.
        o->answers[9] = w.Junk(0);
        if (!w.Chance(3)) {
            Model &model = w.models.at(w.modelCount++);
            Vt *const front = NewTable(w);
            SLOT(front, ModelShowSlot, 84);
            model.vt = front->slot;
            model.vbtable = kVbTable;
            model.base.vt = t.plain->slot;
            model.base.id = 0x6000 + w.modelCount;
            o->answers[10] = Word(&model);
            o->answers[9] = w.Junk(w.Chance(3) ? 0 : 1);
        }
        // Numbers 1-5, and two negative ones (the 16-bit number is sign-extended).
        w.byNumber[i < 5 ? static_cast<int>(i + 1) : static_cast<int16_t>(0x8000 + i)] = o;
    }
}

int16_t SomeNumber(World &w)
{
    return static_cast<int16_t>(w.Chance(6) ? 0x8005 + w.Below(2) : 1 + w.Below(5));
}

uint32_t SkinType(World &w)
{
    static const uint32_t kTypes[] = {kMaterialType, kTextureType, kMaterialType, kTextureType, 0x1c4a2760};
    return kTypes[w.Below(5)];
}

struct Outcome {
    std::vector<uint32_t> result, log, refs, freed;
    long long blocks = 0, bytes = 0;
    size_t allocations = 0; // slot 88: its list of restored keys shows only in the allocations made
    bool operator==(const Outcome &) const = default;
};

void Collect(World &w, Outcome &out)
{
    out.log = w.log;
    for (uint32_t i = 0; i < w.fakeCount; ++i) out.refs.push_back(static_cast<uint32_t>(w.fakes[i].refs));
    for (uint32_t i = 0; i < w.modelCount; ++i) out.refs.push_back(static_cast<uint32_t>(w.models[i].base.refs));
}

void Report(difftest::Context &ctx, uint32_t rva, uint32_t seed, const Outcome &original, const Outcome &ours)
{
    size_t at = 0;
    while (at < original.log.size() && at < ours.log.size() && original.log[at] == ours.log[at]) ++at;
    ctx.Fail("0x%x seed %u: result %x/%x, log %zu/%zu words (first difference %zu: %x/%x), refs %d, freed %d "
             "(%zu/%zu), heap %lld/%lld",
             rva, seed, original.result.empty() ? 0u : original.result[0], ours.result.empty() ? 0u : ours.result[0],
             original.log.size(), ours.log.size(), at, at < original.log.size() ? original.log[at] : 0u,
             at < ours.log.size() ? ours.log[at] : 0u, int(original.refs == ours.refs),
             int(original.freed == ours.freed), original.freed.size(), ours.freed.size(), original.bytes, ours.bytes);
}

// ---- slot 87 ----
void CompareStore(difftest::Context &ctx, uint32_t seeds)
{
    constexpr uint32_t rva = 0x423b30;
    const HookSpec *const hook = hookedtable::HookAt(rva);
    if (!hook) return ctx.Fail("no hook row for 0x%x", rva);
    StandIns standIns;
    uint32_t saved = 0;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        auto run = [&](void *function) {
            Tables t;
            World &w = Fresh(seed, t);
            BuildRecords(w, t);
            w.stream->vt = t.output->slot;
            w.record->faces.erase(kIStreamIid);
            if (!w.Chance(8)) w.record->faces[kOStreamIid] = w.stream;
            const uint32_t group = w.Chance(2) ? w.lotGroup : 0x7f000000 + w.Below(4);
            w.createdRecords = 1 + w.Below(1000);
            for (uint32_t i = 0, n = w.Chance(8) ? 0 : 1 + w.Below(4); i < n; ++i)
                w.subtree.push_back(SomeNumber(w));
            for (uint32_t i = 0, n = w.Below(6); i < n; ++i) {
                const uint32_t skinGroup = w.Chance(4) ? 0x7f000000 + w.Below(4) : w.lotGroup;
                w.skinKeys.push_back({SkinType(w), skinGroup, static_cast<uint32_t>(w.rng()), w.Below(50)});
            }
            for (uint32_t i = 0, n = 1 + w.Below(3); i < n; ++i) w.contentSegments.push_back(Make(w, t.segment));
            const uint32_t number = w.Chance(8) ? 9 : static_cast<uint16_t>(SomeNumber(w));
            const uint32_t objectId = w.Junk(number, 0xffff);
            cIGZPersistDBSegment *const segment =
                w.Chance(3) ? nullptr : reinterpret_cast<cIGZPersistDBSegment *>(w.segment);
            const uint32_t skipChildren = w.Junk(w.Below(2));
            *GameAddress<uint32_t>(0x10cc288) = Word(w.globals);
            *GameAddress<uint32_t>(0x10cc2a8) = Word(w.controller);
            *GameAddress<uint32_t>(0x10faf6c) = Word(w.persist);
            Outcome outcome;
            gW = &w;
            {
                difftest::AllocationCounter heap;
                outcome.result.push_back(static_cast<uint32_t>(
                    reinterpret_cast<int32_t(__thiscall *)(void *, uint32_t, uint32_t, void *, uint32_t)>(function)(
                        w.module, objectId, group, segment, skipChildren)));
                heap.Stop();
                outcome.blocks = heap.Blocks();
                outcome.bytes = heap.Bytes();
            }
            gW = nullptr;
            Collect(w, outcome);
            w.~World();
            return outcome;
        };
        const Outcome original = run(ctx.Original<void *>(rva));
        const Outcome ours = run(hook->replacement);
        ++ctx.cases;
        saved += original.result[0] != 0;
        if (!(original == ours)) return Report(ctx, rva, seed, original, ours);
    }
    if (saved < seeds / 8) ctx.Fail("too few records saved: %u of %u", saved, seeds);
}

// ---- slot 88 ----
void CompareLoad(difftest::Context &ctx, uint32_t seeds)
{
    constexpr uint32_t rva = 0x425af0;
    const HookSpec *const hook = hookedtable::HookAt(rva);
    if (!hook) return ctx.Fail("no hook row for 0x%x", rva);
    StandIns standIns;
    uint32_t loaded = 0;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        auto run = [&](void *function) {
            Tables t;
            World &w = Fresh(seed, t);
            BuildRecords(w, t);
            if (!w.Chance(8)) w.record->faces[kIStreamIid] = w.stream;
            else w.record->faces.erase(kIStreamIid);
            const uint32_t group = 0x7f000000 + w.Below(4);
            const int32_t recordId = w.Chance(12) ? -static_cast<int32_t>(w.Below(3))
                                                  : static_cast<int32_t>(1 + w.Below(1000));
            w.reserved = static_cast<uint32_t>(w.rng());

            // The record: version, metadata, the skin keys, the GUIDs, the objects.
            const int32_t version = static_cast<int32_t>(w.Below(6));
            w.script = {static_cast<uint32_t>(version), static_cast<uint32_t>(w.rng())};
            if (version >= 2) {
                const uint32_t keys = w.Below(5);
                w.script.push_back(w.Chance(10) ? ~0u : keys);
                if (w.script.back() == keys) {
                    for (uint32_t i = 0; i < keys; ++i)
                        w.script.insert(w.script.end(), {SkinType(w), static_cast<uint32_t>(w.rng()),
                                                         static_cast<uint32_t>(w.rng())});
                }
            }
            const uint32_t objects = w.Below(4);
            w.script.push_back(w.Chance(12) ? ~0u : objects);
            const bool none = w.script.back() == ~0u;
            if (!none && version >= 3)
                for (uint32_t i = 0; i < objects; ++i) w.script.push_back(static_cast<uint32_t>(w.rng()));
            for (uint32_t i = 0; !none && i < objects; ++i) {
                w.script.push_back(static_cast<uint32_t>(w.rng())); // GUID
                w.script.push_back(w.Chance(2) ? 0 : (w.Chance(8) ? ~0u : 1 + w.Below(3))); // parts
            }

            for (uint32_t i = 0; i < 3; ++i) w.definitions.push_back(Make(w, t.selector));
            w.defTable->answers[14] = w.Chance(2) ? 0 : Word(w.definitions[0]);
            w.defTable->answers[37] = w.Chance(3) ? 0 : Word(w.definitions[1]);
            const int16_t firstNumber = SomeNumber(w);
            w.creations.push_back(w.Chance(10) ? 0 : firstNumber);
            for (uint32_t i = 0; i < 12; ++i)
                w.creations.push_back(w.Chance(4) ? firstNumber : SomeNumber(w));
            for (auto &[number, object] : w.byNumber)
                object->answers[47] = w.Junk(static_cast<uint16_t>(w.Chance(3) ? firstNumber : number), 0xffff);
            for (uint32_t i = 0, n = 1 + w.Below(3); i < n; ++i)
                w.contentSegments.push_back(w.Chance(6) ? nullptr : Make(w, t.segment));
            cIGZPersistDBSegment *const segment =
                w.Chance(3) ? nullptr : reinterpret_cast<cIGZPersistDBSegment *>(w.segment);
            *GameAddress<uint32_t>(0x10cc288) = Word(w.globals);
            *GameAddress<uint32_t>(0x10cc2a8) = Word(w.controller);
            *GameAddress<uint32_t>(0x10faf6c) = Word(w.persist);
            Outcome outcome;
            gW = &w;
            {
                difftest::AllocationCounter heap;
                outcome.result.push_back(static_cast<uint16_t>(
                    reinterpret_cast<int16_t(__thiscall *)(void *, int32_t, uint32_t, void *, uint16_t *)>(function)(
                        w.module, recordId, group, segment, w.placement)));
                heap.Stop();
                outcome.allocations = heap.Allocations();
                outcome.blocks = heap.Blocks();
                outcome.bytes = heap.Bytes();
            }
            gW = nullptr;
            Collect(w, outcome);
            w.~World();
            return outcome;
        };
        const Outcome original = run(ctx.Original<void *>(rva));
        const Outcome ours = run(hook->replacement);
        ++ctx.cases;
        loaded += original.result[0] != 0;
        if (!(original == ours)) return Report(ctx, rva, seed, original, ours);
    }
    if (loaded < seeds / 8) ctx.Fail("too few records loaded: %u of %u", loaded, seeds);
}

// ---- the destructors ----
using ObjectGroups = std::vector<Module::ObjectGroup>;
using ListedObjects = std::list<ifaces::cTSObject *, GZServiceAllocator<ifaces::cTSObject *>>;
using OpaqueList = std::list<void *, GZServiceAllocator<void *>>;

uint32_t __fastcall GraphSlot(void ***self, void *)
{
    gW->Log({0x9af, static_cast<uint32_t>(self - gW->graph), 2});
    return 0;
}

// Every member the destructor releases or frees, filled with seeded contents (the module's storage is zeroed).
void BuildMembers(World &w, Tables &t)
{
    Module &m = *w.module;
    Fake *pool[24];
    for (Fake *&f : pool) f = Make(w, t.plain);
    auto any = [&] { return pool[w.Below(24)]; };
    auto object = [&] { return cRZAutoRefCount<ifaces::cTSObject>(reinterpret_cast<ifaces::cTSObject *>(any())); };
    auto counted = [&](void *vector, uint32_t n, bool nulls) {
        for (uint32_t i = 0; i < n; ++i)
            static_cast<ServiceRefVector *>(vector)->PushBack(nulls && w.Chance(5) ? nullptr : any());
    };

    for (uint32_t i = 0; i < Module::kLifeStageCount; ++i) {
        for (uint32_t j = 0; j < Module::kObjectFunctionCount; ++j) {
            auto *const group = ::new (&m.mInteractionGroups[i][j]) Module::InteractionGroup;
            if (!w.Chance(20)) continue;
            for (uint32_t k = 0, n = 1 + w.Below(3); k < n; ++k)
                (*group)[object()].assign(w.Below(4), k);
        }
    }
    if (!w.Chance(4)) m.mObjectIndexRecord = reinterpret_cast<cIGZUnknown *>(any());
    auto *const opaque = ::new (&m.mUnreadObjects) OpaqueList;
    for (uint32_t i = 0, n = w.Below(4); i < n; ++i) opaque->push_back(any());
    counted(&m.mObjectsBegin, w.Below(4), true);
    auto *const states = ::new (&m.mObjectStates) std::vector<uint32_t>;
    states->resize(w.Below(5));
    auto *const listed = ::new (&m.mObjectList) ListedObjects;
    for (uint32_t i = 0, n = w.Below(4); i < n; ++i)
        listed->push_back(reinterpret_cast<ifaces::cTSObject *>(any()));
    counted(&m.mLotChangeBlockers, w.Below(4), true);
    (::new (&m.mPendingDeletes) std::vector<int16_t>)->resize(w.Below(5));
    (::new (&m.mFlaggedForDelete) std::vector<int16_t>)->resize(w.Below(5));
    auto *const instances = ::new (&m.mInstancesByGuid) std::map<int, ServiceRefVector *>;
    for (uint32_t i = 0, n = w.Below(4); i < n; ++i) instances->emplace(static_cast<int>(w.Below(9)), nullptr);
    counted(&m.mPersons, w.Below(3), true);
    counted(&m.mSelectablePersons, w.Below(3), true);
    counted(&m.mObjectsOfKinds0d12, w.Below(3), true);
    counted(&m.mRoutingSlots, w.Below(3), true);
    if (!w.Chance(4)) {
        const uint32_t capacity = 4, used = w.Below(5);
        auto **const entries = static_cast<cIQueuedObjectDialog **>(::operator new(capacity * sizeof(void *)));
        for (uint32_t i = 0; i < used; ++i)
            entries[i] = w.Chance(5) ? nullptr : reinterpret_cast<cIQueuedObjectDialog *>(any());
        for (uint32_t i = 0; i < used; ++i)
            if (entries[i]) ++reinterpret_cast<Fake *>(entries[i])->refs;
        m.mObjectDialogs = {entries, entries + used, entries + capacity};
    }
    auto *const modules =
        ::new (&m.mEdithModules) std::unordered_map<int, cRZAutoRefCount<nTSSG::cIEdithObjectModuleAggregate>>;
    for (uint32_t i = 0, n = w.Below(4); i < n; ++i)
        modules->emplace(static_cast<int>(w.Below(9)),
                         cRZAutoRefCount<nTSSG::cIEdithObjectModuleAggregate>(
                             reinterpret_cast<nTSSG::cIEdithObjectModuleAggregate *>(any())));
    auto *const ids = ::new (&m.mMessageIds) MessageIdSet;
    for (uint32_t i = 0, n = w.Below(4); i < n; ++i) ids->insert(static_cast<uint32_t>(w.rng()));
    auto *const groups = ::new (&m.mObjectGroupsById) std::map<int, cRZAutoRefCount<cITSObjectGroup>>;
    for (uint32_t i = 0, n = w.Below(4); i < n; ++i)
        (*groups)[static_cast<int>(w.Below(9))] =
            cRZAutoRefCount<cITSObjectGroup>(reinterpret_cast<cITSObjectGroup *>(any()));
    auto *const sets = ::new (&m.mObjectGroupsBegin) ObjectGroups;
    for (uint32_t i = 0, n = w.Below(4); i < n; ++i) {
        sets->emplace_back();
        for (uint32_t k = 0, members = w.Below(4); k < members; ++k) sets->back().insert(object());
    }
    auto *const messageIds = ::new (&m.mObjectMessageIds) std::unordered_map<int32_t, std::unordered_set<uint32_t>>;
    for (uint32_t i = 0, n = w.Below(4); i < n; ++i)
        (*messageIds)[static_cast<int32_t>(w.Below(9))].insert(static_cast<uint32_t>(w.rng()));
    auto *const handlers =
        ::new (&m.mMessageHandlers) std::unordered_map<uint32_t, std::unordered_map<int32_t, cRZString>>;
    for (uint32_t i = 0, n = w.Below(4); i < n; ++i) {
        auto &byObject = (*handlers)[w.Below(9)];
        for (uint32_t k = 0, members = w.Below(3); k < members; ++k)
            byObject[static_cast<int32_t>(k)].FromChar("a tree name longer than any small buffer would be");
    }
    if (!w.Chance(3)) {
        Vt *const table = NewTable(w);
        SLOT(table, GraphSlot, 2);
        w.graph[0] = w.graph[1] = table->slot;
        m.mRoomConnectivityGraph = reinterpret_cast<cEdithObjectRoomConnectivityGraph *>(w.graph);
    }
}

// `deleting`: the scalar deleting destructor on a heap block, with seeded flags.
void CompareDestroy(difftest::Context &ctx, uint32_t rva, bool deleting, uint32_t seeds)
{
    const HookSpec *const hook = hookedtable::HookAt(rva);
    if (!hook) return ctx.Fail("no hook row for 0x%x", rva);
    StandIns standIns;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        auto run = [&](void *function) {
            Tables t;
            World &w = Fresh(seed, t);
            BuildMembers(w, t);
            const uint32_t flags = w.Junk(w.Below(2), 1);
            uint8_t *block = nullptr;
            if (deleting) {
                block = static_cast<uint8_t *>(::operator new(sizeof(Module)));
                std::memcpy(block, w.storage, sizeof(Module));
            }
            Outcome outcome;
            bool freed = false;
            gW = &w;
            {
                difftest::AllocationCounter heap;
                difftest::FreeRecorder frees;
                if (deleting) {
                    const void *const result =
                        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(function)(block, flags);
                    frees.Stop();
                    outcome.result.push_back(result == block);
                    freed = frees.Freed(block);
                    outcome.result.push_back(freed);
                } else {
                    reinterpret_cast<void(__thiscall *)(void *)>(function)(w.module);
                    frees.Stop();
                }
                heap.Stop();
                outcome.blocks = heap.Blocks();
                outcome.bytes = heap.Bytes();
                static size_t sizes[4096];
                if (frees.Overflowed()) ctx.Fail("0x%x seed %u: the free recorder overflowed", rva, seed);
                const size_t count = frees.SortedSizes(sizes, std::size(sizes));
                gW = nullptr;
                outcome.freed.assign(sizes, sizes + count);
            }
            if (deleting && !freed) ::operator delete(block);
            Collect(w, outcome);
            w.~World();
            return outcome;
        };
        const Outcome original = run(ctx.Original<void *>(rva));
        const Outcome ours = run(hook->replacement);
        ++ctx.cases;
        if (!(original == ours)) return Report(ctx, rva, seed, original, ours);
    }
}

} // namespace

DIFF_TEST(EdithObjModule5_Release, 0x42a9b0)
{
    for (const uint32_t rva : {0x42a9b0u, 0x42a9ceu}) {
        const HookSpec *const hook = hookedtable::HookAt(rva);
        if (!hook) return ctx.Fail("no hook row for 0x%x", rva);
        const uint32_t face = rva == 0x42a9ce ? 4 : 0;
        for (uint32_t seed = 0; seed < 400; ++seed) {
            auto run = [&](void *function) {
                Tables t;
                World &w = Fresh(seed, t);
                const uint32_t count = seed < 4 ? seed : (w.Chance(2) ? w.Below(4) : static_cast<uint32_t>(w.rng()));
                w.module->mRefCount = count;
                Outcome outcome;
                gW = &w;
                outcome.result.push_back(
                    reinterpret_cast<uint32_t(__thiscall *)(void *)>(function)(w.storage + face));
                gW = nullptr;
                outcome.result.push_back(w.module->mRefCount);
                Collect(w, outcome);
                w.~World();
                return outcome;
            };
            const Outcome original = run(ctx.Original<void *>(rva));
            const Outcome ours = run(hook->replacement);
            ++ctx.cases;
            if (!(original == ours)) return Report(ctx, rva, seed, original, ours);
        }
    }
}

DIFF_TEST(EdithObjModule5_Destructor, 0x4221b0) { CompareDestroy(ctx, 0x4221b0, false, 300); }

DIFF_TEST(EdithObjModule5_DeletingDestructor, 0x422860) { CompareDestroy(ctx, 0x422860, true, 100); }

DIFF_TEST(EdithObjModule5_StoreRecords, 0x423b30) { CompareStore(ctx, 3000); }

DIFF_TEST(EdithObjModule5_LoadRecords, 0x425af0) { CompareLoad(ctx, 3000); }
