// Differential tests for cEdithObjectModule's later slots (lane 261222n, src/simantics/cEdithObjectModuleSlice3.cpp):
// slots 11, 20, 65, 68, 89, 90, 94, 105-107 and 113-118.
//
// Both sides run the same call on the same seeded module: the original by RVA, ours through the installed hook row. The
// module's own slots and every object it reaches (globals, services, the world, objects, dialogs, streams, segments)
// are fakes whose slots log who was asked, the slot and the arguments, and answer from a per-fake table (junk above the
// width read). Streams read a seeded script and report an error from a seeded read on. The containers are real std
// containers in the layouts the module declares, and the object groups loaded are real cTSObjectGroups. Compared: the
// result, the out parameters, the ordered log, the reference counts and the module's containers after.
//
// Narrowing (docs/verification.md): what the original dereferences without a test is non-null (listed objects, the
// globals' objects, the world, the persist system, the message server of slot 68, a multi-tile face in slot 20, the catalog only when present); in
// slot 20 a multi-tile lead is in the list and its run is followed by another object, as a lead's parts follow it.
#include "code_patch.h"
#include "difftest.h"
#include "hooked_table.h"

#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZString.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "misc/UtilitiesC.h"
#include "sg/cObjectModule.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cTSObjectGroup.h"

#include <cstdint>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <random>
#include <unordered_map>
#include <vector>

#include <windows.h>

namespace {

constexpr uint32_t kFakeSlots = 300;
constexpr uint32_t kPersonIid = 0x5a69d3d5, kMultiTileIid = 0x5a6216f6, kStreamIid = 0x51b11bd;

struct Fake {
    void **vt = nullptr;
    uint32_t id = 0;
    int32_t refs = 1;
    std::map<uint32_t, uint32_t> answers; // by slot
    std::map<uint32_t, uint32_t> fields;  // by field index, flag mask or iid
    uint8_t bytes[4]{}, otherBytes[4]{};  // the tile it is on
};

// The catalog's product: its value is in a virtual base.
struct Product {
    void **vt = nullptr;
    const int32_t *vbtable = nullptr;
    Fake base;
};
const int32_t kVbTable[3] = {-4, 4, 4};

struct World;
World *gW = nullptr;

struct Vt {
    void *slot[kFakeSlots]{};
};

using Module = cEdithObjectModule;
using ModulesById = std::unordered_map<int, cRZAutoRefCount<nTSSG::cIEdithObjectModuleAggregate>>;
using GroupMap = std::map<int, cRZAutoRefCount<cITSObjectGroup>>;
using Counted = std::vector<cRZAutoRefCount<cIGZUnknown>>;

struct World {
    alignas(Module) uint8_t storage[sizeof(Module)]{};
    Module *module = nullptr;
    std::deque<Fake> fakes;
    std::deque<Product> products;
    std::deque<Vt> tables;
    std::vector<uint32_t> log;
    Module::ListNode<ifaces::cTSObject *> listed[24]{};
    std::map<int, Fake *> byNumber;
    std::deque<uint32_t> script;
    uint32_t reads = 0, errorAt = ~0u;
    std::map<uint32_t, uint32_t> moduleAnswers;
    std::vector<cGZPersistResourceKey> keys;
    std::vector<uint32_t> states;
    void *numbers[8]{};
    ifaces::cITSPerson *selectable[2]{};
    std::deque<Module::ListNode<Module::MessageHandlers>> messageNodes;
    std::deque<Module::ListNode<Module::ObjectMessageHandler>> handlerNodes;
    cRZString serviceText;
    Module::ObjectRecordIdList recordIds;
    Fake *globals = nullptr, *server = nullptr, *winMgr = nullptr, *toolbar = nullptr, *service = nullptr,
         *world = nullptr, *persist = nullptr, *segment = nullptr, *record = nullptr, *stream = nullptr;
    bool noServer = false;

    uint32_t IdOf(const void *p) const
    {
        if (!p) return 0;
        const auto *at = static_cast<const uint8_t *>(p);
        if (at >= storage && at < storage + sizeof(storage)) return 0x80000000u + static_cast<uint32_t>(at - storage);
        for (const Fake &f : fakes)
            if (p == &f) return f.id;
        const auto *tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
        if (p >= tib->StackLimit && p < tib->StackBase) return 0x57ac57ac;
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
    }
    uint32_t Arg(uint32_t value) const { return IdOf(reinterpret_cast<void *>(static_cast<uintptr_t>(value))); }
    void Log(std::initializer_list<uint32_t> words) { log.insert(log.end(), words); }
    void LogText(const void *string)
    {
        const char *const text = static_cast<const cIGZString *>(string)->ToChar();
        for (size_t i = 0, n = std::strlen(text); i < n; ++i) log.push_back(static_cast<uint8_t>(text[i]));
        log.push_back(0xe0f);
    }
    void LogKey(const cGZPersistResourceKey &key) { Log({key.type, key.group, key.instance, key.resource}); }
    uint32_t Read()
    {
        ++reads;
        if (script.empty()) return 0;
        const uint32_t value = script.front();
        script.pop_front();
        return value;
    }
};

uint32_t Word(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
template <class T> T *Pointer(uint32_t word) { return reinterpret_cast<T *>(static_cast<uintptr_t>(word)); }
uint32_t Answer(Fake *self, uint32_t slot)
{
    const auto found = self->answers.find(slot);
    return found == self->answers.end() ? 0 : found->second;
}

// ---- generic slots: n argument words, the answer from the table ----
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
template <uint32_t S> uint32_t __fastcall F5(Fake *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d,
                                             uint32_t e)
{
    gW->Log({self->id, S, gW->Arg(a), gW->Arg(b), gW->Arg(c), gW->Arg(d), gW->Arg(e)});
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
    const auto found = self->fields.find(iid);
    if (found == self->fields.end()) return Answer(self, 0) & ~0xffu;
    Fake *const face = Pointer<Fake>(found->second);
    *out = face;
    ++face->refs;
    return Answer(self, 0) | 1;
}
uint32_t __fastcall TestFlagsSlot(Fake *self, void *, uint32_t mask)
{
    gW->Log({self->id, 25, mask});
    return self->fields[mask];
}
uint32_t __fastcall GetFieldSlot(Fake *self, void *, uint32_t index)
{
    gW->Log({self->id, 3, index});
    return self->fields[index];
}
uint32_t __fastcall TileBytesSlot(Fake *self, void *, uint8_t *out)
{
    gW->Log({self->id, 101});
    std::memcpy(out, self->bytes, 4);
    if (!Answer(self, 101)) return Word(out);
    return Word(self->otherBytes);
}
uint32_t __fastcall SlotAt(Fake *self, void *, uint32_t index)
{
    gW->Log({self->id, 68, index});
    return self->fields[0x510700 + index];
}
uint32_t __fastcall ProductValue(Fake *self, void *)
{
    gW->Log({self->id, 20});
    return Answer(self, 20);
}

uint32_t __fastcall SetSecondarySlot(Fake *self, void *, uint32_t mask, uint32_t on)
{
    const auto &flagged = reinterpret_cast<const std::vector<int16_t> &>(gW->module->mFlaggedForDelete);
    gW->Log({self->id, 30, mask, on & 0xff, static_cast<uint32_t>(flagged.size())});
    return 0;
}
// The world's tile questions: the answer depends on the tile (x, y, level; the mask is not set by the callers).
uint32_t __fastcall ByteTileSlot(Fake *self, void *, const uint32_t *tile)
{
    gW->Log({self->id, 57, tile[0], tile[1], tile[2]});
    return self->fields[tile[0] & 3] ? 1u : 0x100u;
}
uint32_t __fastcall InsideSlot(Fake *self, void *, const uint32_t *tile)
{
    gW->Log({self->id, 71, tile[0], tile[1], tile[2]});
    return self->fields[tile[1] & 3] ? 1u : 0x100u;
}

// ---- the module's own slots ----
template <uint32_t S> uint32_t __fastcall M0(void *self, void *)
{
    gW->Log({gW->IdOf(self), S});
    return gW->moduleAnswers[S];
}
uint32_t __fastcall DeleteObjectSlot(void *, void *, uint32_t number)
{
    gW->Log({17, number & 0xffff});
    return 0;
}
uint32_t __fastcall DeleteDeferredSlot(void *, void *, uint32_t number, uint32_t flag)
{
    gW->Log({18, number & 0xffff, flag & 0xff});
    return 0;
}
uint32_t __fastcall FindObjectSlot(void *, void *, uint32_t number)
{
    gW->Log({29, number});
    const auto found = gW->byNumber.find(static_cast<int>(number));
    return found == gW->byNumber.end() ? 0 : Word(found->second);
}
uint32_t __fastcall RegisterSlot(void *, void *, uint32_t object, uint32_t message, const void *name)
{
    gW->Log({58, gW->Arg(object), message});
    gW->LogText(name);
    return 0;
}

// ---- streams: both directions ----
uint32_t __fastcall GetSint16Slot(Fake *self, void *, int16_t *value)
{
    *value = static_cast<int16_t>(gW->Read());
    gW->Log({self->id, 6, static_cast<uint16_t>(*value)});
    return 1;
}
template <uint32_t S> uint32_t __fastcall Get32Slot(Fake *self, void *, uint32_t *value)
{
    *value = gW->Read();
    gW->Log({self->id, S, *value});
    return 1;
}
uint32_t __fastcall GetTextSlot(Fake *self, void *, cIGZString *text)
{
    const uint32_t pick = gW->Read();
    static const char *const kTexts[] = {"", "tree", "a much longer behaviour tree name than the small buffer"};
    text->FromChar(kTexts[pick % 3]);
    gW->Log({self->id, 15, pick % 3});
    return 1;
}
uint32_t __fastcall GetErrorSlot(Fake *self, void *)
{
    gW->Log({self->id, 18});
    return gW->reads >= gW->errorAt ? 0x5a5a01u : 0x5a5a00u; // only the low byte counts
}
uint32_t __fastcall SetOwnerSlot(Fake *self, void *, cIGZUnknown *owner)
{
    const auto *const variant = static_cast<const cRZVariant *>(static_cast<cIGZVariant *>(owner));
    gW->Log({self->id, 19, variant->mType, variant->mUint32});
    owner->AddRef();
    owner->Release();
    return 0;
}
uint32_t __fastcall SetTextSlot(Fake *self, void *, const void *text)
{
    gW->Log({self->id, 15});
    gW->LogText(text);
    return 0;
}

// ---- the segment, the persist system ----
uint32_t __fastcall FindSegmentSlot(Fake *self, void *, const cGZPersistResourceKey *key, uint32_t iid, void **out)
{
    gW->Log({self->id, 34, iid});
    gW->LogKey(*key);
    if (!gW->segment) return 0;
    ++gW->segment->refs;
    *out = gW->segment;
    return 1;
}
template <uint32_t S> uint32_t __fastcall KeySlot(Fake *self, void *, const cGZPersistResourceKey *key)
{
    gW->Log({self->id, S});
    gW->LogKey(*key);
    return Answer(self, S);
}
uint32_t __fastcall KeyListSlot(Fake *self, void *, cIGZPersistResourceKeyList *list, void *filter)
{
    gW->Log({self->id, 19, Word(filter), static_cast<uint32_t>(list->size())});
    for (const cGZPersistResourceKey &key : gW->keys) list->push_back(key);
    return 0;
}
uint32_t __fastcall OpenRecordSlot(Fake *self, void *, const cGZPersistResourceKey *key, void **out, uint32_t mode)
{
    gW->Log({self->id, 22, mode});
    gW->LogKey(*key);
    if (!Answer(self, 22)) return 0x100;
    ++gW->record->refs;
    *out = gW->record;
    return 1;
}

// ---- messages, dialogs ----
uint32_t __fastcall SendSlot(Fake *self, void *, const uint32_t *message)
{
    gW->Log({self->id, 3});
    for (int i = 1; i < 11; ++i) gW->Log({message[i]});
    return 0;
}
uint32_t __fastcall PostSlot(Fake *self, void *, const uint32_t *message, uint32_t urgent)
{
    gW->Log({self->id, 4, urgent & 0xff});
    for (int i = 1; i < 11; ++i) gW->Log({message[i]});
    return 0;
}
// A dialog run to its end: it moves to its next state (never back to waiting, so the module's update ends).
uint32_t __fastcall ShowSlot(Fake *self, void *)
{
    gW->Log({self->id, 8, gW->module->mShowingObjectDialog});
    self->answers[7] = self->fields[7];
    return Answer(self, 8);
}
// Becomes true after so many questions.
template <uint32_t S> uint32_t __fastcall AfterSlot(Fake *self, void *)
{
    gW->Log({self->id, S});
    return self->fields[S]-- == 0 ? (Answer(self, S) | 1) : (Answer(self, S) & ~0xffu);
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
    return gW->noServer ? nullptr : gW->server;
}
void *__cdecl StandWinMgr()
{
    gW->Log({0x3149});
    return gW->winMgr;
}
void *__cdecl StandToolbar()
{
    gW->Log({0x700b});
    return gW->toolbar;
}
void *__cdecl StandService()
{
    gW->Log({0x5e4});
    return gW->service;
}
void *__cdecl StandWorldDB()
{
    gW->Log({0x3041d});
    return gW->world;
}

// The image's cached-service cells, restored when the test ends.
struct Cells {
    static constexpr uint32_t kRva[] = {0x10cc288, 0x10faf6c, 0x10c95d4, 0x10c95d8};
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
    shape::StandIn winMgr{0x9c5bd6, &GetCachedServiceObjectD, &StandWinMgr};
    shape::StandIn toolbar{0x20de51, &GetCachedSingletonB, &StandToolbar};
    shape::StandIn service{0x20df6f, &GetCachedSingletonC, &StandService};
    shape::StandIn worldDB{0x20e0b2, &GetWorldDB, &StandWorldDB};
};

// ---- the fixture ----
struct Builder {
    World &w;
    std::mt19937 &rng;

    uint32_t Junk(uint32_t low, uint32_t mask = 0xff) { return (static_cast<uint32_t>(rng()) & ~mask) | (low & mask); }
    uint32_t Bool(uint32_t oneIn = 2) { return Junk(rng() % oneIn == 0 ? 1 : 0); }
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
    Vt *object, *face, *tile, *person, *info, *master, *definition, *globals, *defTable, *catalog, *server, *winMgr,
        *toolbar, *service, *world, *persist, *segment, *record, *stream, *dialog, *group, *plain, *occupant;
};

Tables MakeTables(Builder &b)
{
    Tables t{};
    for (Vt **at = &t.object; at <= &t.occupant; ++at) *at = b.Table();

    SLOT(t.object, F1<13>, 13);
    SLOT(t.object, F1<19>, 19);
    SLOT(t.object, TestFlagsSlot, 25);
    SLOT(t.object, F1<29>, 29);
    SLOT(t.object, SetSecondarySlot, 30);
    SLOT(t.object, F0<47>, 47);
    SLOT(t.object, F0<61>, 61);
    SLOT(t.object, F0<66>, 66);
    SLOT(t.object, SlotAt, 68);
    SLOT(t.object, F1<93>, 93);
    SLOT(t.object, F0<98>, 98);
    SLOT(t.object, TileBytesSlot, 101);
    SLOT(t.object, F0<104>, 104);
    SLOT(t.object, F0<110>, 110);
    SLOT(t.object, F0<115>, 115);
    SLOT(t.object, F0<117>, 117);
    SLOT(t.object, F0<118>, 118);
    SLOT(t.object, F0<121>, 121);
    SLOT(t.object, F0<188>, 188);
    SLOT(t.object, F5<238>, 238);
    SLOT(t.face, F0<6>, 6);
    SLOT(t.tile, F0<11>, 11);
    SLOT(t.person, F0<19>, 19);
    SLOT(t.info, F0<27>, 27);
    SLOT(t.master, F0<4>, 4);
    SLOT(t.definition, GetFieldSlot, 3);
    SLOT(t.globals, F0<16>, 16);
    SLOT(t.globals, F0<24>, 24);
    SLOT(t.defTable, F0<37>, 37);
    SLOT(t.defTable, F0<38>, 38);
    SLOT(t.catalog, F1<77>, 77);
    SLOT(t.server, SendSlot, 3);
    SLOT(t.server, PostSlot, 4);
    SLOT(t.winMgr, AfterSlot<43>, 43);
    SLOT(t.toolbar, AfterSlot<91>, 91);
    SLOT(t.service, F0<24>, 24);
    SLOT(t.service, SetTextSlot, 26);
    SLOT(t.world, ByteTileSlot, 57);
    SLOT(t.world, InsideSlot, 71);
    SLOT(t.persist, FindSegmentSlot, 34);
    SLOT(t.segment, F0<10>, 10);
    SLOT(t.segment, KeyListSlot, 19);
    SLOT(t.segment, KeySlot<20>, 20);
    SLOT(t.segment, OpenRecordSlot, 22);
    SLOT(t.segment, F1<24>, 24);
    SLOT(t.segment, KeySlot<26>, 26);
    SLOT(t.stream, GetSint16Slot, 6);
    SLOT(t.stream, Get32Slot<8>, 8);
    SLOT(t.stream, Get32Slot<9>, 9);
    SLOT(t.stream, GetTextSlot, 15);
    SLOT(t.stream, GetErrorSlot, 18);
    SLOT(t.stream, SetOwnerSlot, 19);
    SLOT(t.dialog, F0<7>, 7);
    SLOT(t.dialog, ShowSlot, 8);
    SLOT(t.group, F1<3>, 3);
    SLOT(t.group, F0<47>, 47);
    SLOT(t.occupant, F0<4>, 4);
    return t;
}

// A stream written to: the setters log, and the error state comes after so many writes.
template <uint32_t S> uint32_t __fastcall Set32Slot(Fake *self, void *, uint32_t value)
{
    ++gW->reads;
    gW->Log({self->id, S, value});
    return 1;
}
uint32_t __fastcall SetSint16Slot(Fake *self, void *, uint32_t value)
{
    ++gW->reads;
    gW->Log({self->id, 6, value & 0xffff});
    return 1;
}

Fake *OutStream(Builder &b)
{
    Vt *const t = b.Table();
    SLOT(t, SetSint16Slot, 6);
    SLOT(t, Set32Slot<8>, 8);
    SLOT(t, Set32Slot<9>, 9);
    SLOT(t, SetTextSlot, 15);
    SLOT(t, GetErrorSlot, 18);
    return b.Make(t);
}

struct Scene {
    World &w;
    Builder &b;
    Tables &t;
    Module &m;
};

// An object with random answers; `number` is what the module knows it by.
Fake *MakeObject(Scene &s)
{
    Builder &b = s.b;
    Fake *const o = b.Make(s.t.object);
    o->answers[13] = b.Junk(b.Chance(3) ? 1 : (b.Chance(2) ? 30 : b.Below(40)), 0xffff);
    o->answers[19] = b.Junk(b.Below(6), 0xffff);
    o->fields[0x10000] = b.Bool(8);
    o->fields[0x20000] = b.Bool(8);
    o->answers[29] = b.Bool(2);
    o->answers[47] = b.Junk(b.Chance(4) ? 0x8000 + b.Below(100) : 1 + b.Below(8), 0xffff);
    o->answers[93] = b.Chance(3) ? b.Junk(0, 0xffff) : b.Junk(1 + b.Below(0xffff), 0xffff);
    static const uint32_t kKinds[] = {1, 2, 7, 0xb, 0xc};
    o->answers[98] = kKinds[b.Below(5)];
    for (int i = 0; i < 4; ++i) {
        o->bytes[i] = static_cast<uint8_t>(b.Below(6));
        o->otherBytes[i] = static_cast<uint8_t>(b.Below(6));
    }
    o->answers[101] = b.Below(3) == 0;
    o->answers[110] = b.Below(100000) - 5000;
    o->answers[115] = b.Chance(2) ? 0 : (b.Chance(2) ? 0x100u : b.Below(100));
    o->answers[117] = b.Bool(3);
    o->answers[118] = b.Bool();
    o->answers[121] = b.Bool();
    o->answers[188] = b.Bool(1 + b.Below(4));
    o->answers[238] = b.Bool();
    if (!b.Chance(4)) {
        Fake *const info = b.Make(s.t.info);
        if (!b.Chance(5)) {
            Fake *const master = b.Make(s.t.master);
            if (!b.Chance(5)) {
                Fake *const definition = b.Make(s.t.definition);
                definition->fields[0x28] = b.Chance(4) ? 0x400 | (static_cast<uint32_t>(b.rng()) & 0x3ff)
                                                       : static_cast<uint32_t>(b.rng()) & ~0x400u;
                master->answers[4] = Word(definition);
            }
            info->answers[27] = Word(master);
        }
        o->answers[61] = Word(info);
    }
    if (b.Chance(2)) {
        Fake *const person = b.Make(s.t.person);
        person->answers[19] = b.Chance(2) ? 13 : b.Below(20);
        o->fields[kPersonIid] = Word(person);
    }
    return o;
}

Fake *MakeFace(Scene &s, Fake *leadObject, bool selfLead)
{
    Fake *const face = s.b.Make(s.t.face);
    Fake *const tile = selfLead ? face : s.b.Make(s.t.tile);
    face->answers[6] = Word(tile);
    // A face that is its own lead tile answers slot 11 too.
    tile->vt[11] = reinterpret_cast<void *>(&F0<11>);
    tile->answers[11] = Word(leadObject);
    return face;
}

void SetList(Scene &s, const std::vector<Fake *> &objects)
{
    World &w = s.w;
    const auto listed = static_cast<uint32_t>(objects.size());
    for (uint32_t i = 0; i < listed; ++i) w.listed[i + 1].mValue = reinterpret_cast<ifaces::cTSObject *>(objects[i]);
    for (uint32_t i = 0; i <= listed; ++i) {
        w.listed[i].mNext = &w.listed[(i + 1) % (listed + 1)];
        w.listed[i].mPrev = &w.listed[(i + listed) % (listed + 1)];
    }
    s.m.mObjectList = {w.listed, listed};
}

std::unique_ptr<World> Build(uint32_t seed)
{
    auto world = std::make_unique<World>();
    World &w = *world;
    std::mt19937 rng(seed * 2654435761u + 7);
    Builder b{w, rng};
    w.module = reinterpret_cast<Module *>(w.storage);
    Tables t = MakeTables(b);
    Vt *const moduleTable = b.Table();
    SLOT(moduleTable, DeleteObjectSlot, 17);
    SLOT(moduleTable, DeleteDeferredSlot, 18);
    SLOT(moduleTable, FindObjectSlot, 29);
    SLOT(moduleTable, M0<37>, 37);
    SLOT(moduleTable, RegisterSlot, 58);
    SLOT(moduleTable, M0<69>, 69);
    void **const table = moduleTable->slot;
    std::memcpy(w.storage, &table, 4);
    w.moduleAnswers[37] = b.Bool();
    w.moduleAnswers[69] = b.Bool();

    w.globals = b.Make(t.globals);
    w.server = b.Make(t.server);
    w.winMgr = b.Chance(10) ? nullptr : b.Make(t.winMgr);
    w.toolbar = b.Chance(10) ? nullptr : b.Make(t.toolbar);
    w.service = b.Chance(6) ? nullptr : b.Make(t.service);
    w.world = b.Make(t.world);
    w.persist = b.Make(t.persist);
    w.segment = b.Chance(6) ? nullptr : b.Make(t.segment);
    w.record = b.Make(t.record);
    w.stream = b.Make(t.stream);
    w.noServer = b.Chance(8);
    for (uint32_t i = 0; i < 4; ++i) w.world->fields[i] = b.Chance(2);

    if (w.segment) {
        w.segment->answers[20] = b.Bool(1) ^ (b.Chance(5) ? 1u : 0u);
        w.segment->answers[22] = !b.Chance(5);
    }
    if (!b.Chance(5)) w.record->fields[kStreamIid] = Word(w.stream);
    if (w.winMgr) w.winMgr->fields[43] = b.Below(5);
    if (w.toolbar) w.toolbar->fields[91] = b.Below(5);

    Fake *const defTable = b.Make(t.defTable);
    Fake *const catalog = b.Make(t.catalog);
    w.globals->answers[16] = b.Chance(6) ? 0 : Word(catalog);
    w.globals->answers[24] = Word(defTable);
    if (!b.Chance(5)) {
        w.products.emplace_back();
        Product &product = w.products.back();
        product.vt = b.Table()->slot;
        product.vbtable = kVbTable;
        product.base.vt = b.Table()->slot;
        product.base.vt[20] = reinterpret_cast<void *>(&ProductValue);
        product.base.id = 0x5000;
        product.base.answers[20] = b.Junk(b.Chance(3) ? 0x8000 + b.Below(0x7fff) : b.Below(2000), 0xffff);
        catalog->answers[77] = Word(&product);
    }
    Scene s{w, b, t, *w.module};
    Module &m = *w.module;

    // Objects, in list order: runs of a multi-tile lead and its parts among single objects, ended by a single one.
    std::vector<Fake *> objects;
    for (uint32_t groups = b.Below(5); groups > 0 && objects.size() < 14; --groups) {
        Fake *const lead = MakeObject(s);
        objects.push_back(lead);
        if (!b.Chance(2)) continue;
        lead->answers[104] = b.Bool(1);
        lead->fields[kMultiTileIid] = Word(MakeFace(s, lead, b.Chance(2)));
        for (uint32_t parts = b.Below(3); parts > 0; --parts) {
            Fake *const part = MakeObject(s);
            part->answers[104] = b.Bool(1);
            part->fields[kMultiTileIid] = Word(MakeFace(s, lead, b.Chance(6)));
            objects.push_back(part);
        }
    }
    Fake *const last = MakeObject(s);
    if (b.Chance(3)) last->fields[kMultiTileIid] = Word(MakeFace(s, last, false));
    objects.push_back(last);
    if (b.Chance(8)) objects.clear();
    SetList(s, objects);

    for (Fake *o : objects)
        if (!b.Chance(4)) w.byNumber[1 + static_cast<int>(b.Below(10))] = o;
    for (uint32_t i = 0; i < 3; ++i) w.byNumber[1 + static_cast<int>(b.Below(10))] = MakeObject(s);
    // Numbers above 0x7fff, sign-extended by the 16-bit readers.
    for (uint32_t i = 0; i < 2; ++i) w.byNumber[static_cast<int16_t>(0x8000 + b.Below(100))] = MakeObject(s);

    defTable->answers[37] = Word(b.Make(t.info));
    defTable->answers[38] = Word(b.Make(t.info));
    for (auto &[number, object] : w.byNumber)
        if (b.Chance(3)) object->answers[61] = defTable->answers[b.Chance(2) ? 37 : 38];

    // Containers.
    auto *const states = ::new (&m.mObjectStates) std::vector<uint32_t>;
    for (uint32_t i = 0, n = b.Below(7); i < n; ++i)
        states->push_back(static_cast<uint32_t>(rng()));
    const uint32_t numberCount = b.Below(8);
    m.mObjectsBegin = w.numbers;
    m.mObjectsEnd = w.numbers + numberCount;
    m.mObjectsEndCapacity = w.numbers + std::size(w.numbers);

    const uint32_t selectable = b.Below(2);
    m.mSelectablePersons = {w.selectable, w.selectable + selectable, w.selectable + std::size(w.selectable)};

    auto *const flagged = ::new (&m.mFlaggedForDelete) std::vector<int16_t>;
    for (uint32_t i = 0, n = b.Below(6); i < n; ++i)
        flagged->push_back(static_cast<int16_t>(b.Chance(4) ? 0x8000 + b.Below(100) : b.Below(12)));

    const uint32_t capacity = 4, used = b.Below(5);
    auto **const entries = static_cast<void **>(HeapAlloc(GetProcessHeap(), 0, capacity * sizeof(void *)));
    for (uint32_t i = 0; i < used; ++i) entries[i] = objects.empty() ? b.Make(t.group) : objects[b.Below(static_cast<uint32_t>(objects.size()))];
    if (used && b.Chance(6)) entries[b.Below(used)] = nullptr;
    m.mLotChangeBlockers = {entries, entries + used, entries + capacity};

    auto **const dialogs = static_cast<cIQueuedObjectDialog **>(::operator new(capacity * sizeof(void *)));
    const uint32_t dialogCount = b.Below(5);
    for (uint32_t i = 0; i < dialogCount; ++i) {
        Fake *const dialog = b.Make(t.dialog);
        static const uint32_t kStates[] = {0, 1, 5};
        dialog->answers[7] = kStates[b.Below(3)];
        dialog->fields[7] = b.Chance(2) ? 5 : 1;
        dialog->answers[8] = b.Bool();
        dialogs[i] = b.Chance(6) ? nullptr : reinterpret_cast<cIQueuedObjectDialog *>(dialog);
    }
    m.mObjectDialogs = {dialogs, dialogs + dialogCount, dialogs + capacity};
    m.mDialogChecksEnabled = static_cast<uint8_t>(b.Chance(3) ? 0 : 1 + b.Below(255));
    m.mShowingObjectDialog = static_cast<uint8_t>(b.Chance(6) ? 1 + b.Below(255) : 0);

    auto *const modules = ::new (&m.mEdithModules) ModulesById;
    for (uint32_t i = 0, n = b.Below(5); i < n; ++i)
        modules->emplace(static_cast<int>(b.Below(6)),
                         cRZAutoRefCount<nTSSG::cIEdithObjectModuleAggregate>(
                             reinterpret_cast<nTSSG::cIEdithObjectModuleAggregate *>(b.Make(t.group))));

    auto *const groups = ::new (&m.mObjectGroupsById) GroupMap;
    for (uint32_t i = 0, n = b.Below(5); i < n; ++i)
        (*groups)[static_cast<int>(b.Below(8))] =
            cRZAutoRefCount<cITSObjectGroup>(reinterpret_cast<cITSObjectGroup *>(b.Make(t.group)));

    // The handlers registered by message.
    w.messageNodes.emplace_back();
    Module::ListNode<Module::MessageHandlers> *const head = &w.messageNodes.back();
    head->mNext = head->mPrev = head;
    m.mMessageHandlers.mEntries = {head, 0};
    for (uint32_t i = 0, n = b.Below(4); i < n; ++i) {
        w.messageNodes.emplace_back();
        auto *const message = &w.messageNodes.back();
        message->mValue.mMessageId = static_cast<uint32_t>(rng());
        w.handlerNodes.emplace_back();
        auto *const handlerHead = &w.handlerNodes.back();
        handlerHead->mNext = handlerHead->mPrev = handlerHead;
        message->mValue.mHandlers.mEntries = {handlerHead, 0};
        for (uint32_t j = 0, count = b.Below(3); j < count; ++j) {
            w.handlerNodes.emplace_back();
            auto *const handler = &w.handlerNodes.back();
            handler->mValue.mObjectId = static_cast<int32_t>(rng());
            handler->mValue.mTreeName.FromChar(b.Chance(2) ? "first" : "second");
            handler->mPrev = handlerHead->mPrev;
            handler->mNext = handlerHead;
            handlerHead->mPrev->mNext = handler;
            handlerHead->mPrev = handler;
            ++message->mValue.mHandlers.mEntries.mSize;
        }
        message->mPrev = head->mPrev;
        message->mNext = head;
        head->mPrev->mNext = message;
        head->mPrev = message;
        ++m.mMessageHandlers.mEntries.mSize;
    }

    w.serviceText.FromChar(b.Chance(2) ? "" : "the service's text");
    if (w.service) w.service->answers[24] = Word(static_cast<cIGZString *>(&w.serviceText));
    w.errorAt = b.Chance(3) ? b.Below(20) : ~0u;
    return world;
}

struct Outcome {
    std::vector<uint32_t> result, log, state;
    bool operator==(const Outcome &) const = default;
};

std::vector<uint32_t> State(World &w)
{
    std::vector<uint32_t> s;
    Module &m = *w.module;
    for (const Fake &f : w.fakes) s.push_back(static_cast<uint32_t>(f.refs));
    s.push_back(m.mShowingObjectDialog);
    const auto &states = reinterpret_cast<const std::vector<uint32_t> &>(m.mObjectStates);
    s.push_back(static_cast<uint32_t>(states.size()));
    s.insert(s.end(), states.begin(), states.end());
    const auto &flagged = reinterpret_cast<const std::vector<int16_t> &>(m.mFlaggedForDelete);
    s.push_back(static_cast<uint32_t>(flagged.size()));
    for (const int16_t x : flagged) s.push_back(static_cast<uint16_t>(x));
    const auto &modules = reinterpret_cast<const ModulesById &>(m.mEdithModules);
    s.push_back(static_cast<uint32_t>(modules.size()));
    for (const auto &[id, attached] : modules) {
        s.push_back(static_cast<uint32_t>(id));
        s.push_back(w.IdOf(attached.Get()));
    }
    const auto &groups = reinterpret_cast<const GroupMap &>(m.mObjectGroupsById);
    s.push_back(static_cast<uint32_t>(groups.size()));
    for (const auto &[id, group] : groups) {
        s.push_back(static_cast<uint32_t>(id));
        bool fake = false;
        for (const Fake &f : w.fakes) fake |= static_cast<const void *>(&f) == group.Get();
        if (fake) {
            s.push_back(w.IdOf(group.Get()));
        } else if (group) {
            const auto *const loaded = static_cast<const cTSObjectGroup *>(group.Get());
            s.push_back(loaded->mRefCount);
            s.push_back(static_cast<uint32_t>(loaded->mMembers.size()));
            for (const int16_t member : loaded->mMembers) s.push_back(static_cast<uint16_t>(member));
        } else {
            s.push_back(0);
        }
    }
    s.push_back(static_cast<uint32_t>(m.mLotChangeBlockers.mEnd - m.mLotChangeBlockers.mBegin));
    for (void **e = m.mLotChangeBlockers.mBegin; e != m.mLotChangeBlockers.mEnd; ++e) s.push_back(w.IdOf(*e));
    s.push_back(static_cast<uint32_t>(m.mLotChangeBlockers.mEndCapacity - m.mLotChangeBlockers.mBegin));
    s.push_back(static_cast<uint32_t>(m.mObjectDialogs.mEnd - m.mObjectDialogs.mBegin));
    for (auto **e = m.mObjectDialogs.mBegin; e != m.mObjectDialogs.mEnd; ++e) s.push_back(w.IdOf(*e));
    s.push_back(static_cast<uint32_t>(w.recordIds.size()));
    s.insert(s.end(), w.recordIds.begin(), w.recordIds.end());
    return s;
}

using Call = void (*)(void *function, World &w, Builder &b, std::vector<uint32_t> &result);

void Compare(difftest::Context &ctx, uint32_t rva, Call call, uint32_t seeds = 1500)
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
            *GameAddress<uint32_t>(0x10faf6c) = Word(world->persist);
            gW = world.get();
            call(function, *world, b, outcome.result);
            gW = nullptr;
            outcome.log = world->log;
            outcome.state = State(*world);
            return outcome;
        };
        const Outcome original = run(ctx.Original<void *>(rva));
        const Outcome ours = run(hook->replacement);
        ++ctx.cases;
        if (!(original == ours)) {
            size_t at = 0;
            while (at < original.log.size() && at < ours.log.size() && original.log[at] == ours.log[at]) ++at;
            ctx.Fail("0x%x seed %u: result %x/%x, log %zu/%zu words (first difference %zu: %x/%x), state %d", rva, seed,
                     original.result.empty() ? 0u : original.result[0], ours.result.empty() ? 0u : ours.result[0],
                     original.log.size(), ours.log.size(), at, at < original.log.size() ? original.log[at] : 0u,
                     at < ours.log.size() ? ours.log[at] : 0u, int(original.state == ours.state));
            return;
        }
    }
}

template <class Fn> Fn Cast(void *function) { return reinterpret_cast<Fn>(function); }

// thiscall with the module, the result's low byte.
void NoArguments(void *function, World &w, Builder &, std::vector<uint32_t> &)
{
    Cast<void(__thiscall *)(void *)>(function)(w.module);
}

void WithStream(void *function, World &w, Builder &, std::vector<uint32_t> &result)
{
    result.push_back(Cast<uint32_t(__thiscall *)(void *, void *)>(function)(w.module, w.stream) & 0xff);
}

int32_t RecordId(Builder &b)
{
    return b.Chance(4) ? -static_cast<int32_t>(b.Below(3)) : static_cast<int32_t>(1 + b.Below(1000));
}

} // namespace

DIFF_TEST(EdithObjModule3_Modules, 0x423600)
{
    Compare(ctx, 0x423600, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        Vt *const table = b.Table();
        Fake *const module = b.Make(table);
        const uint32_t id = b.Below(8);
        r.push_back(Cast<uint32_t(__thiscall *)(void *, uint32_t, void *)>(f)(w.module, id,
                                                                              b.Chance(8) ? nullptr : module) &
                    0xff);
        r.push_back(static_cast<uint32_t>(module->refs));
    });
    Compare(ctx, 0x4236f0, &NoArguments);
}

DIFF_TEST(EdithObjModule3_OffLot, 0x428c10)
{
    Compare(ctx, 0x428c10, [](void *f, World &w, Builder &, std::vector<uint32_t> &r) {
        r.push_back(Cast<uint32_t(__thiscall *)(void *)>(f)(w.module));
    }, 4000);
}

DIFF_TEST(EdithObjModule3_LotMetrics, 0x425590)
{
    Compare(ctx, 0x425590, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        int32_t values[2]{static_cast<int32_t>(b.rng()), static_cast<int32_t>(b.rng())};
        uint8_t flags[4]{0x55, 0x66, 0x77, 0x88};
        Cast<void(__thiscall *)(void *, int32_t *, int32_t *, uint8_t *, uint8_t *, uint8_t *, uint8_t *)>(f)(
            w.module, &values[0], &values[1], &flags[0], &flags[1], &flags[2], &flags[3]);
        r.insert(r.end(), {static_cast<uint32_t>(values[0]), static_cast<uint32_t>(values[1]), flags[0], flags[1],
                           flags[2], flags[3]});
    }, 6000);
}

DIFF_TEST(EdithObjModule3_Entries, 0x4272b0)
{
    Compare(ctx, 0x4272b0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        Module &m = *w.module;
        const auto used = static_cast<uint32_t>(m.mLotChangeBlockers.mEnd - m.mLotChangeBlockers.mBegin);
        w.noServer = false;
        void *entry = used && !b.Chance(4) ? m.mLotChangeBlockers.mBegin[b.Below(used)] : static_cast<void *>(w.server);
        Cast<void(__thiscall *)(void *, void *)>(f)(w.module, entry);
    });
    Compare(ctx, 0x4284e0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        Cast<void(__thiscall *)(void *, uint32_t)>(f)(w.module, b.Chance(4) ? 0 : static_cast<uint32_t>(b.rng()));
    });
}

DIFF_TEST(EdithObjModule3_Dialogs, 0x4298c0)
{
    Compare(ctx, 0x4298c0, [](void *f, World &w, Builder &, std::vector<uint32_t> &r) {
        r.push_back(Cast<uint32_t(__thiscall *)(void *)>(f)(w.module) & 0xff);
    }, 4000);
}

DIFF_TEST(EdithObjModule3_Records, 0x427e60)
{
    Compare(ctx, 0x427e60, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        const int32_t version = static_cast<int32_t>(b.Below(5));
        w.script = {static_cast<uint32_t>(version), static_cast<uint32_t>(b.rng())};
        if (version >= 2) {
            const uint32_t triples = b.Below(3);
            w.script.push_back(triples);
            for (uint32_t i = 0; i < triples * 3; ++i) w.script.push_back(static_cast<uint32_t>(b.rng()));
        }
        const uint32_t count = b.Chance(8) ? ~0u : b.Below(4);
        w.script.push_back(count);
        for (uint32_t i = 0; i < 3; ++i) w.script.push_back(static_cast<uint32_t>(b.rng()));
        for (uint32_t i = 0, n = b.Below(3); i < n; ++i) w.recordIds.push_back(i);
        void *const segment = b.Chance(3) ? w.segment : nullptr;
        r.push_back(Cast<uint32_t(__thiscall *)(void *, int32_t, void *, uint32_t, void *)>(f)(
                        w.module, RecordId(b), &w.recordIds, b.Below(5), segment) &
                    0xff);
    });
    Compare(ctx, 0x42a9e0, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        const int32_t id = RecordId(b);
        static const uint32_t kTypes[] = {0xaf74f8cd, 0xaf74f8e0, 0x4f6fd33d, 0x11111111};
        for (uint32_t i = 0, n = b.Below(6); i < n; ++i)
            w.keys.push_back({kTypes[b.Below(4)], b.Below(3), b.Chance(3) ? b.Below(9) : static_cast<uint32_t>(id), i});
        void *const segment = b.Chance(3) ? w.segment : nullptr;
        r.push_back(Cast<uint32_t(__thiscall *)(void *, int32_t, uint32_t, void *)>(f)(w.module, id, b.Below(5),
                                                                                       segment) &
                    0xff);
    });
}

DIFF_TEST(EdithObjModule3_Flagged, 0x427750)
{
    Compare(ctx, 0x427750, &NoArguments, 3000);
}

DIFF_TEST(EdithObjModule3_Slotted, 0x425190)
{
    Compare(ctx, 0x425190, [](void *f, World &w, Builder &b, std::vector<uint32_t> &) {
        Tables t = MakeTables(b);
        Fake *object = nullptr;
        if (!b.Chance(10)) {
            object = b.Make(t.object);
            const uint32_t slots = b.Below(5);
            object->answers[66] = slots;
            for (uint32_t i = 0; i < slots; ++i) {
                Fake *const slot = b.Make(t.occupant);
                slot->answers[4] = b.Chance(4) ? b.Junk(0, 0xffff)
                                               : b.Junk(b.Chance(4) ? 0x8000 + b.Below(100) : 1 + b.Below(11), 0xffff);
                object->fields[0x510700 + i] = Word(slot);
            }
        }
        Cast<void(__thiscall *)(void *, void *)>(f)(w.module, object);
    }, 3000);
}

DIFF_TEST(EdithObjModule3_ReadData, 0x42e610)
{
    Compare(ctx, 0x42e610, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        const int32_t count = b.Chance(10) ? -1 : static_cast<int32_t>(b.Below(10));
        w.script = {static_cast<uint32_t>(count)};
        for (int32_t i = 0; i < count; ++i) w.script.push_back(static_cast<uint32_t>(b.rng()));
        w.script.push_back(static_cast<uint32_t>(b.rng())); // unused
        const uint32_t entries = b.Below(5);
        w.script.push_back(entries);
        for (uint32_t i = 0; i < entries; ++i) w.script.push_back(b.Below(12));
        w.script.push_back(static_cast<uint32_t>(b.rng())); // unused
        w.script.push_back(b.Below(3));                     // the service's text
        const int32_t version = b.Chance(3) ? 0xc3 : 0xc4 + static_cast<int32_t>(b.Below(2));
        if (version >= 0xc4) {
            const uint32_t messages = b.Below(3);
            w.script.push_back(messages);
            for (uint32_t i = 0; i < messages; ++i) {
                const uint32_t handlers = b.Below(3);
                w.script.push_back(static_cast<uint32_t>(b.rng()));
                w.script.push_back(handlers);
                for (uint32_t j = 0; j < handlers; ++j) {
                    w.script.push_back(b.Below(12));
                    w.script.push_back(b.Below(3));
                }
            }
        }
        r.push_back(Cast<uint32_t(__thiscall *)(void *, void *, int32_t)>(f)(w.module, w.stream, version) & 0xff);
    }, 3000);
}

DIFF_TEST(EdithObjModule3_WriteData, 0x42ec30)
{
    Compare(ctx, 0x42ec30, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        Fake *const stream = OutStream(b);
        r.push_back(Cast<uint32_t(__thiscall *)(void *, void *)>(f)(w.module, stream) & 0xff);
    }, 2000);
}

DIFF_TEST(EdithObjModule3_Groups, 0x42a770)
{
    Compare(ctx, 0x42a770, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        const uint32_t format = b.Below(3);
        const int32_t count = b.Chance(10) ? -1 : static_cast<int32_t>(b.Below(5));
        w.script = {format, static_cast<uint32_t>(count)};
        for (int32_t i = 0; i < count; ++i) {
            const uint32_t members = b.Below(4);
            w.script.push_back(b.Below(8));
            w.script.push_back(members);
            for (uint32_t j = 0; j < members; ++j) w.script.push_back(static_cast<uint32_t>(b.rng()));
        }
        if (format == 1) {
            const uint32_t extra = b.Below(3);
            w.script.push_back(extra);
            for (uint32_t i = 0; i < extra; ++i) w.script.push_back(static_cast<uint32_t>(b.rng()));
        }
        WithStream(f, w, b, r);
    });
    Compare(ctx, 0x42d530, [](void *f, World &w, Builder &b, std::vector<uint32_t> &r) {
        w.errorAt = b.Chance(2) ? b.Below(8) : ~0u;
        r.push_back(Cast<uint32_t(__thiscall *)(void *, void *)>(f)(w.module, OutStream(b)) & 0xff);
    });
    Compare(ctx, 0x425560, &NoArguments);
}
