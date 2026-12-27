// Differential tests for cEdithObjectModule's middle slots (lane 261222j, src/simantics/cEdithObjectModuleSlice2.cpp):
// slots 3, 5, 8, 12, 13, 19, 21-23, 25, 38, 40, 54-57, 66, 67, 71-78, 80, 81, 83, 86 and 93.
//
// Both sides run the same call on the same seeded module: the original by RVA, ours through the installed hook row. The
// module's own slots and every object it reaches (globals, services, objects, persons, tokens, dialogs) are fakes whose
// slots log who was asked, the slot and the arguments, and answer from a per-fake table (junk above the width read).
// The containers are real std containers in the layouts the module declares. The allocator is the process heap on both
// sides; the framework, app-option, path-delete, message-server and message-id functions are stood in. Compared: the
// result, the ordered log (allocations and sent messages included), the reference counts and the module's state after.
//
// Narrowing (docs/verification.md): what the original dereferences without a test is non-null (listed objects except in
// slot 23, their definitions and infos, the globals' objects, the created dialog of slot 77, slot 72's face); object
// state ids of slots 73-75 are in range (the original does not test them).
#include "code_patch.h"
#include "difftest.h"
#include "hooked_table.h"

#include "app/AppInit.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZString.h"
#include "rz/MessageIdSet.h"
#include "rz/PathFileOps.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "sg/cObjectModule.h"
#include "simantics/cEdithObjectModule.h"

#include <cstdint>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

#include <windows.h>

namespace {

constexpr uint32_t kFakeSlots = 300;

struct Fake {
    void **vt = nullptr;
    void **second = nullptr; // the face at +4 (slot 72's tree sim)
    uint32_t id = 0;
    int32_t refs = 1;
    std::map<uint32_t, uint32_t> answers; // by slot
    std::map<uint32_t, uint32_t> fields;  // by field index, record id or iid
};

// A person model: its own table at +0, the virtual base table pointer at +4, the reference-counted base at +12.
struct Model {
    void **vt = nullptr;
    const int32_t *vbtable = nullptr;
    uint32_t id = 0;
    Fake base;
};
const int32_t kVbTable[2] = {-4, 8};

struct World;
World *gW = nullptr;

struct Vt {
    void *slot[kFakeSlots]{};
};

using ModulesById = std::unordered_map<int, cRZAutoRefCount<nTSSG::cIEdithObjectModuleAggregate>>;
using ObjectIds = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;

struct World {
    alignas(cEdithObjectModule) uint8_t storage[sizeof(cEdithObjectModule)];
    cEdithObjectModule *module = nullptr;
    std::deque<Fake> fakes;
    std::deque<Model> models;
    std::deque<Vt> tables;
    std::vector<uint32_t> log;
    cEdithObjectModule::ListNode<ifaces::cTSObject *> listed[8]{};
    ifaces::cITSPerson *persons[6]{};
    std::vector<uint32_t> states;
    void *numbers[8]{};
    std::vector<Fake *> selectors;
    std::map<int, void *> byNumber;
    std::map<uint32_t, Fake *> records;
    std::vector<uint32_t> recordIds;
    Fake *globals = nullptr, *server = nullptr, *framework = nullptr, *dialog = nullptr, *loader = nullptr,
         *persist = nullptr, *ui = nullptr, *weights = nullptr, *counter = nullptr, *name = nullptr;
    Fake *recordSlots[2]{};
    int recordsMade = 0;
    bool noServer = false;

    uint32_t IdOf(const void *p) const
    {
        if (!p) return 0;
        const auto *bytes = static_cast<const uint8_t *>(p);
        if (bytes >= storage && bytes < storage + sizeof(storage))
            return 0x80000000u + static_cast<uint32_t>(bytes - storage);
        for (const Fake &f : fakes)
            if (p == &f) return f.id;
        for (const Model &model : models)
            if (p == &model) return model.id;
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
};

uint32_t Word(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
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
template <uint32_t S> uint32_t __fastcall F2(Fake *self, void *, uint32_t a, uint32_t b)
{
    gW->Log({self->id, S, gW->Arg(a), gW->Arg(b)});
    return Answer(self, S);
}
template <uint32_t S> uint32_t __fastcall F3(Fake *self, void *, uint32_t a, uint32_t b, uint32_t c)
{
    gW->Log({self->id, S, gW->Arg(a), gW->Arg(b), gW->Arg(c)});
    return Answer(self, S);
}
template <uint32_t S> uint32_t __fastcall F4(Fake *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    gW->Log({self->id, S, gW->Arg(a), gW->Arg(b), gW->Arg(c), gW->Arg(d)});
    return Answer(self, S);
}

// The counting slots also run while the fixture is built and torn down (gW null).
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
    Fake *const face = reinterpret_cast<Fake *>(static_cast<uintptr_t>(found->second));
    *out = face;
    ++face->refs;
    return Answer(self, 0) | 1;
}

// ---- slots with out parameters or text ----
uint32_t __fastcall DefinitionField(Fake *self, void *, uint32_t field)
{
    gW->Log({self->id, 3, field});
    return self->fields[field];
}
uint32_t __fastcall SelectorAt(Fake *self, void *, uint32_t index)
{
    gW->Log({self->id, 13, index});
    return index < gW->selectors.size() ? Word(gW->selectors[index]) : 0;
}
uint32_t __fastcall FindRecordSlot(Fake *self, void *, uint32_t id)
{
    gW->Log({self->id, 14, id});
    const auto found = gW->records.find(id);
    return found == gW->records.end() ? 0 : Word(found->second);
}
uint32_t __fastcall FindObjectSlot(Fake *self, void *, uint32_t number)
{
    gW->Log({self->id, 29, number});
    const auto found = gW->byNumber.find(static_cast<int>(number));
    return found == gW->byNumber.end() ? 0 : Word(found->second);
}
uint32_t __fastcall FindModelSlot(Fake *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    gW->Log({self->id, 9, classId, iid});
    const auto found = self->fields.find(9);
    if (found == self->fields.end()) return Answer(self, 9) & ~0xffu;
    Model *const model = reinterpret_cast<Model *>(static_cast<uintptr_t>(found->second));
    ++model->base.refs;
    *out = model;
    return Answer(self, 9) | 1;
}
uint32_t __fastcall ModelSelect(Model *self, void *, uint32_t selected)
{
    gW->Log({self->id, 13, selected});
    return 0;
}
uint32_t __fastcall TreeCall(Fake *self, void *, uint32_t owner, uint32_t stack, uint32_t tree, uint32_t run,
                             uint32_t count, const uint16_t *args, uint32_t result, uint32_t flag)
{
    gW->Log({self->id, 15, gW->Arg(owner), stack, tree & 0xffff, run & 0xffff, count, args[0], args[1], args[2], args[3],
             result, flag});
    return 0;
}
uint32_t __fastcall LastFrame(void *face, void *)
{
    Fake *const self = reinterpret_cast<Fake *>(static_cast<uint8_t *>(face) - 4);
    gW->Log({self->id, 0x1021});
    return Answer(self, 21);
}
uint32_t __fastcall ObjectEventSlot(Fake *self, void *, uint32_t name, uint32_t a, uint32_t b, const uint16_t *args)
{
    gW->Log({self->id, 244, gW->Arg(name), a & 0xff, b & 0xff, args[0], args[1], args[2], args[3]});
    return 0;
}
uint32_t __fastcall CollectSlot(Fake *self, void *, std::vector<int16_t> *ids, uint32_t a, uint32_t name, uint32_t b,
                                uint32_t c, uint32_t d)
{
    gW->Log({self->id, 284, gW->IdOf(ids), a, gW->Arg(name), b, c, d, static_cast<uint32_t>(ids->size())});
    if (self->fields.count(284)) ids->push_back(7);
    return Answer(self, 284);
}
uint32_t __fastcall TokensBeginSlot(Fake *self, void *, uint32_t *out)
{
    gW->Log({self->id, 28});
    *out = self->fields[28];
    return 0;
}
uint32_t __fastcall TokensEndSlot(Fake *self, void *, uint32_t *out)
{
    gW->Log({self->id, 29});
    *out = self->fields[29];
    return 0;
}
uint32_t __fastcall ReadRecordIds(Fake *self, void *, uint32_t record, ObjectIds *out)
{
    gW->Log({self->id, 157, record, static_cast<uint32_t>(out->size())});
    const uint32_t count = self->fields[157];
    for (uint32_t i = 0; i < count && i < gW->recordIds.size(); ++i) out->push_back(gW->recordIds[i]);
    return Answer(self, 157);
}
uint32_t __fastcall CreateRecordSlot(Fake *self, void *, uint32_t iid, void **out)
{
    gW->Log({self->id, 70, iid});
    Fake *const record = gW->recordSlots[gW->recordsMade++ & 1];
    ++record->refs;
    *out = record;
    return 0;
}
uint32_t __fastcall CreateDialogSlot(Fake *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    gW->Log({self->id, 10, classId, iid});
    if (!gW->dialog) return 0;
    ++gW->dialog->refs;
    *out = gW->dialog;
    return 1;
}
uint32_t __fastcall GetClassSlot(Fake *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    gW->Log({self->id, 3, classId, iid});
    Fake *const made = classId == 0xfba4da52 ? gW->loader : gW->dialog;
    ++made->refs;
    *out = made;
    return 1;
}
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
template <uint32_t S>
uint32_t __fastcall NamedBroadcast(Fake *self, void *, const void *name, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    gW->Log({self->id, S, a, b, c, d});
    gW->LogText(name);
    return 0;
}
// The counter's setters keep the totals, so later reads see them.
template <uint32_t Set, uint32_t Get> uint32_t __fastcall SetTotal(Fake *self, void *, uint32_t total)
{
    gW->Log({self->id, Set, total});
    self->answers[Get] = total;
    return 0;
}

// ---- stand-ins ----
void *__cdecl StandMalloc(uint32_t bytes)
{
    void *const block = HeapAlloc(GetProcessHeap(), 0, bytes);
    std::memset(block, 0xcd, bytes);
    if (gW) gW->Log({0xa110c, bytes});
    return block;
}
void __cdecl StandFree(void *block)
{
    if (!block) return;
    if (gW) gW->Log({0xf4ee});
    HeapFree(GetProcessHeap(), 0, block);
}
cIGZCOM *__cdecl StandFramework() { return reinterpret_cast<cIGZCOM *>(gW->framework); }
void *__cdecl StandServer()
{
    gW->Log({0x5e7});
    return gW->noServer ? nullptr : gW->server;
}
bool __cdecl StandOption(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    gW->Log({0x0b7, id, a, b, static_cast<uint32_t>(mask)});
    out->FromChar("logs/");
    return true;
}
bool __cdecl StandPathDelete(const cIGZString *path)
{
    gW->Log({0xde1});
    gW->LogText(path);
    return true;
}
void __fastcall StandAddNotifications(void *set, void *, void *target, void *server)
{
    gW->Log({0xadd, gW->IdOf(set), gW->IdOf(target), gW->IdOf(server)});
}

// The image's cached-service cells, restored when the test ends.
struct Cells {
    static constexpr uint32_t kRva[] = {0x10cc288, 0x10cc290, 0x10cc2a0, 0x10faf6c, 0x10c95d4, 0x10c95d8};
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
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    shape::StandIn server{0x9c5a89, &GetCachedMessageServer, &StandServer};
    shape::StandIn option{0x1d0c00, &appinit::GetAppOptionText, &StandOption};
    shape::StandIn pathDelete{0x1c2e25, &PathDelete, &StandPathDelete};
    shape::StandIn notifications{0x1c0458, &MessageIdSet::AddNotifications, &StandAddNotifications};
};

// ---- the fixture ----
struct Builder {
    World &w;
    std::mt19937 &rng;

    uint32_t Junk(uint32_t low, uint32_t mask = 0xff) { return (static_cast<uint32_t>(rng()) & ~mask) | (low & mask); }
    uint32_t Bool(uint32_t oneIn = 2) { return Junk(rng() % oneIn == 0 ? 1 : 0); }
    bool Chance(uint32_t oneIn) { return rng() % oneIn == 0; }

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

struct Tables {
    Vt *module, *person, *object, *info, *definition, *globals, *defTable, *controller, *simulator, *server, *persist,
        *record, *counter, *weights, *inventory, *token, *owner, *treeSim, *frame, *tree, *node, *multi, *dialog, *ui,
        *manager, *framework, *loader, *entry;
    Model *unused = nullptr;
};

#define SLOT(table, fn, n) (table)->slot[n] = reinterpret_cast<void *>(&fn<n>)

Tables MakeTables(Builder &b)
{
    Tables t{};
    Vt **const all[] = {&t.module,   &t.person,   &t.object,  &t.info,    &t.definition, &t.globals,   &t.defTable,
                        &t.controller, &t.simulator, &t.server, &t.persist, &t.record,   &t.counter,   &t.weights,
                        &t.inventory, &t.token,    &t.owner,   &t.treeSim, &t.frame,      &t.tree,      &t.node,
                        &t.multi,     &t.dialog,   &t.ui,      &t.manager, &t.framework,  &t.loader,    &t.entry};
    for (Vt **table : all) *table = b.Table();

    SLOT(t.module, F4, 16);
    SLOT(t.module, F1, 17);
    SLOT(t.module, F2, 18);
    SLOT(t.module, F0, 21);
    t.module->slot[29] = reinterpret_cast<void *>(&FindObjectSlot);
    SLOT(t.module, F0, 39);
    SLOT(t.module, F0, 41);
    t.module->slot[54] = reinterpret_cast<void *>(&NamedBroadcast<54>);
    t.module->slot[56] = reinterpret_cast<void *>(&NamedBroadcast<56>);
    SLOT(t.module, F0, 69);
    SLOT(t.module, F2, 71);
    SLOT(t.module, F1, 73);
    SLOT(t.module, F0, 93);
    SLOT(t.module, F0, 100);
    SLOT(t.module, F1, 103);
    SLOT(t.module, F1, 104);
    SLOT(t.module, F0, 105);
    SLOT(t.module, F0, 107);
    SLOT(t.module, F1, 111);
    SLOT(t.module, F1, 112);
    SLOT(t.module, F1, 114);
    SLOT(t.module, F1, 116);

    SLOT(t.person, F0, 8);
    SLOT(t.person, F0, 31);
    SLOT(t.person, F0, 32);
    SLOT(t.person, F0, 57);
    SLOT(t.person, F0, 146);
    SLOT(t.person, F1, 154);
    SLOT(t.person, F1, 155);
    t.person->slot[157] = reinterpret_cast<void *>(&ReadRecordIds);
    SLOT(t.person, F1, 158);

    SLOT(t.object, F0, 6);
    t.object->slot[9] = reinterpret_cast<void *>(&FindModelSlot);
    SLOT(t.object, F1, 25);
    SLOT(t.object, F1, 29);
    SLOT(t.object, F2, 30);
    SLOT(t.object, F1, 31);
    SLOT(t.object, F0, 32);
    SLOT(t.object, F0, 47);
    SLOT(t.object, F0, 61);
    SLOT(t.object, F0, 64);
    SLOT(t.object, F0, 89);
    SLOT(t.object, F0, 104);
    SLOT(t.object, F0, 118);
    SLOT(t.object, F0, 121);
    SLOT(t.object, F0, 133);
    SLOT(t.object, F0, 134);
    SLOT(t.object, F0, 203);
    t.object->slot[244] = reinterpret_cast<void *>(&ObjectEventSlot);
    t.object->slot[284] = reinterpret_cast<void *>(&CollectSlot);

    SLOT(t.info, F0, 4);
    SLOT(t.info, F0, 18);
    SLOT(t.info, F0, 27);
    SLOT(t.info, F0, 28);
    t.definition->slot[3] = reinterpret_cast<void *>(&DefinitionField);

    SLOT(t.globals, F0, 3);
    SLOT(t.globals, F0, 23);
    SLOT(t.globals, F0, 24);
    SLOT(t.globals, F0, 31);
    SLOT(t.defTable, F0, 6);
    t.defTable->slot[13] = reinterpret_cast<void *>(&SelectorAt);
    t.defTable->slot[14] = reinterpret_cast<void *>(&FindRecordSlot);
    SLOT(t.defTable, F1, 33);
    SLOT(t.defTable, F0, 34);
    SLOT(t.controller, F0, 19);
    SLOT(t.simulator, F1, 15);
    t.server->slot[3] = reinterpret_cast<void *>(&SendSlot);
    t.server->slot[4] = reinterpret_cast<void *>(&PostSlot);
    t.persist->slot[70] = reinterpret_cast<void *>(&CreateRecordSlot);
    SLOT(t.persist, F4, 71);
    // Slot 71 takes five words.
    t.persist->slot[71] = reinterpret_cast<void *>(static_cast<uint32_t(__fastcall *)(
        Fake *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)>(
        [](Fake *self, void *, uint32_t segment, uint32_t record, uint32_t type, uint32_t instance, uint32_t flags) -> uint32_t {
            gW->Log({self->id, 71, gW->Arg(segment), gW->Arg(record), type, instance, flags});
            return 0;
        }));
    SLOT(t.record, F0, 3);
    SLOT(t.counter, F0, 8);
    SLOT(t.counter, F0, 10);
    t.counter->slot[17] = reinterpret_cast<void *>(&SetTotal<17, 10>);
    t.counter->slot[18] = reinterpret_cast<void *>(&SetTotal<18, 8>);
    SLOT(t.weights, F0, 49);
    SLOT(t.weights, F0, 51);
    t.inventory->slot[28] = reinterpret_cast<void *>(&TokensBeginSlot);
    t.inventory->slot[29] = reinterpret_cast<void *>(&TokensEndSlot);
    SLOT(t.token, F0, 8);
    SLOT(t.token, F0, 27);
    SLOT(t.token, F1, 28);
    SLOT(t.owner, F1, 23);
    SLOT(t.owner, F3, 31);
    t.treeSim->slot[15] = reinterpret_cast<void *>(&TreeCall);
    t.treeSim->slot[21] = reinterpret_cast<void *>(&LastFrame);
    SLOT(t.frame, F0, 9);
    SLOT(t.frame, F0, 14);
    SLOT(t.frame, F0, 20);
    SLOT(t.frame, F2, 32);
    SLOT(t.tree, F1, 22);
    SLOT(t.node, F0, 3);
    SLOT(t.multi, F0, 6);
    SLOT(t.multi, F0, 7);
    SLOT(t.multi, F0, 11);
    SLOT(t.multi, F0, 15);
    SLOT(t.multi, F0, 17);
    SLOT(t.dialog, F1, 4);
    SLOT(t.dialog, F1, 5);
    SLOT(t.dialog, F2, 6);
    SLOT(t.dialog, F0, 12);
    SLOT(t.ui, F0, 5);
    t.manager->slot[10] = reinterpret_cast<void *>(&CreateDialogSlot);
    t.framework->slot[3] = reinterpret_cast<void *>(&GetClassSlot);
    SLOT(t.loader, F2, 6);
    SLOT(t.loader, F4, 8);
    return t;
}
#undef SLOT

constexpr int kObjects = 5;

std::unique_ptr<World> Build(uint32_t seed)
{
    std::mt19937 rng(seed * 2654435761u + 41);
    auto world = std::make_unique<World>();
    World &w = *world;
    Builder b{w, rng};
    for (uint8_t &byte : w.storage) byte = static_cast<uint8_t>(rng());
    w.module = reinterpret_cast<cEdithObjectModule *>(w.storage);
    cEdithObjectModule &m = *w.module;
    w.log.reserve(2048);

    const Tables t = MakeTables(b);
    Fake *const self = b.Make(t.module); // gives the module's slots an id for the log
    void **const moduleTable = t.module->slot;
    std::memcpy(w.storage, &moduleTable, 4);
    // The module's slots run with this = the module, whose first word is the table and whose id they read at +8.
    std::memcpy(w.storage + offsetof(Fake, id), &self->id, 4);

    Fake *const defTable = b.Make(t.defTable);
    Fake *const controller = b.Make(t.controller);
    Fake *const simulator = b.Make(t.simulator);
    w.globals = b.Make(t.globals);
    w.server = b.Make(t.server);
    w.framework = b.Make(t.framework);
    w.loader = b.Make(t.loader);
    w.persist = b.Make(t.persist);
    w.weights = b.Make(t.weights);
    w.counter = b.Make(t.counter);
    w.name = b.Make(t.entry);
    w.ui = b.Make(t.ui);
    Fake *const manager = b.Make(t.manager);
    w.recordSlots[0] = b.Make(t.record);
    w.recordSlots[1] = b.Make(t.record);
    Fake *const stream = b.Make(t.entry);
    Fake *const stream2 = b.Make(t.entry);
    w.recordSlots[0]->answers[3] = Word(stream);
    w.recordSlots[1]->answers[3] = Word(stream2);
    Fake *const segment = b.Make(t.entry);

    w.globals->answers[3] = Word(simulator);
    w.globals->answers[23] = Word(controller);
    w.globals->answers[24] = Word(defTable);
    w.globals->answers[31] = b.Bool();
    defTable->answers[6] = Word(segment);
    controller->answers[19] = b.Bool();
    w.ui->answers[5] = b.Chance(5) ? 0 : Word(manager);
    w.weights->answers[49] = static_cast<uint32_t>(rng() % 100);
    w.weights->answers[51] = static_cast<uint32_t>(1000 + rng() % 100);
    w.counter->answers[8] = static_cast<uint32_t>(rng() % 100);
    w.counter->answers[10] = static_cast<uint32_t>(rng() % 100);
    w.noServer = b.Chance(8);

    // Definitions, selectors (object infos) and the objects.
    std::vector<Fake *> definitions, infos;
    for (int i = 0; i < 4; ++i) {
        Fake *const d = b.Make(t.definition);
        d->fields[9] = b.Chance(4) ? rng() % 10 : 7;
        d->fields[0x2a] = rng() % 8;
        d->fields[0x1a] = b.Chance(2) ? 0 : 1 + rng() % 3;
        definitions.push_back(d);
    }
    for (int i = 0; i < 4; ++i) infos.push_back(b.Make(t.info));
    for (int i = 0; i < 4; ++i) {
        infos[i]->answers[4] = Word(definitions[rng() % definitions.size()]);
        infos[i]->answers[27] = Word(infos[rng() % infos.size()]);
        infos[i]->answers[28] = 100 + rng() % 5;
    }
    const uint32_t selectorCount = rng() % 4;
    for (uint32_t i = 0; i < selectorCount; ++i) w.selectors.push_back(infos[(i + seed) % infos.size()]);

    std::vector<Fake *> objects, owners, treeSims;
    for (int i = 0; i < 4; ++i) {
        Fake *const owner = b.Make(t.owner);
        owner->answers[31] = b.Junk(b.Chance(3) ? 0 : 1 + rng() % 0xffff, 0xffff);
        owners.push_back(owner);
        treeSims.push_back(b.Make(t.treeSim));
    }
    for (int i = 0; i < kObjects; ++i) objects.push_back(b.Make(t.object));
    auto anyObject = [&] { return objects[rng() % objects.size()]; };
    for (Fake *o : objects) {
        o->answers[6] = Word(treeSims[rng() % treeSims.size()]);
        o->answers[25] = b.Bool();
        o->answers[29] = b.Bool(3);
        o->answers[32] = static_cast<uint32_t>(rng() % 16);
        o->answers[47] = b.Junk(b.Chance(3) ? 0x8000 + rng() % 100 : 1 + rng() % 8, 0xffff);
        o->answers[61] = Word(infos[rng() % infos.size()]);
        o->answers[64] = Word(definitions[rng() % definitions.size()]);
        o->answers[89] = Word(owners[rng() % owners.size()]);
        o->answers[104] = b.Bool();
        o->answers[118] = b.Bool();
        o->answers[121] = b.Bool();
        o->answers[133] = b.Bool(3);
        o->answers[134] = b.Bool(3);
        o->answers[284] = b.Bool();
        if (b.Chance(2)) o->fields[284] = 1;
        if (b.Chance(2)) {
            w.models.emplace_back();
            Model *const model = &w.models.back();
            Vt *const table = b.Table();
            table->slot[13] = reinterpret_cast<void *>(&ModelSelect);
            model->vt = table->slot;
            model->vbtable = kVbTable;
            model->id = 0x3000 + static_cast<uint32_t>(w.models.size());
            model->base.vt = b.Table()->slot;
            model->base.id = 0x4000 + static_cast<uint32_t>(w.models.size());
            o->fields[9] = Word(model);
        }
    }
    // Multi-tile faces: a chain of up to three tiles from the lead.
    for (Fake *o : objects) {
        if (!b.Chance(2)) continue;
        Fake *const face = b.Make(t.multi);
        std::vector<Fake *> tiles;
        for (uint32_t i = 0, n = 1 + rng() % 3; i < n; ++i) tiles.push_back(b.Make(t.multi));
        for (size_t i = 0; i < tiles.size(); ++i) {
            tiles[i]->answers[7] = i + 1 < tiles.size() ? Word(tiles[i + 1]) : 0;
            tiles[i]->answers[11] = Word(anyObject());
        }
        face->answers[6] = Word(tiles[0]);
        face->answers[15] = b.Bool();
        o->fields[0x5a6216f6] = Word(face);
    }
    // Every object also has the tree sim owner face (slot 72).
    for (Fake *o : objects) {
        Fake *const face = b.Make(t.entry);
        face->second = t.treeSim->slot;
        o->fields[0x99c7f5a] = Word(face);
        Fake *const node = b.Make(t.node);
        node->answers[3] = b.Chance(2) ? 0 : 1 + rng() % 5;
        Fake *const tree = b.Make(t.tree);
        tree->answers[22] = b.Chance(6) ? 0 : Word(node);
        Fake *const owner = b.Make(t.owner);
        owner->answers[23] = b.Chance(6) ? 0 : Word(tree);
        Fake *const frame = b.Make(t.frame);
        frame->answers[9] = b.Junk(rng(), 0xffff);
        frame->answers[14] = b.Junk(rng(), 0xffff);
        frame->answers[20] = b.Chance(6) ? 0 : Word(owner);
        face->answers[21] = b.Chance(6) ? 0 : Word(frame);
    }
    for (int i = 1; i <= 8; ++i)
        if (!b.Chance(4)) w.byNumber[i] = anyObject();
    for (int i = 0x8000; i < 0x8064; ++i)
        if (b.Chance(2)) w.byNumber[static_cast<int16_t>(i)] = anyObject();
    self->answers.clear();

    // Persons with inventories.
    std::vector<Fake *> people;
    for (int i = 0; i < 4; ++i) people.push_back(b.Make(t.person));
    std::vector<Fake *> recordInfos;
    for (int i = 0; i < 4; ++i) {
        Fake *const found = b.Make(t.info);
        Fake *const master = b.Make(t.info);
        found->answers[27] = b.Chance(5) ? 0 : Word(master);
        master->answers[4] = b.Chance(5) ? 0 : Word(definitions[0]);
        master->answers[18] = Word(owners[rng() % owners.size()]);
        w.recordIds.push_back(500 + i);
        if (!b.Chance(4)) w.records[500 + i] = found;
    }
    for (Fake *p : people) {
        p->answers[8] = Word(anyObject());
        p->answers[31] = b.Junk(b.Chance(4) ? 0 : 1);
        p->answers[32] = b.Bool(4);
        p->answers[57] = b.Junk(rng(), 0xffff);
        p->answers[154] = b.Chance(3) ? 0 : 1 + rng() % 1000;
        p->answers[155] = b.Junk(1 + rng() % 8, 0xffff);
        p->answers[157] = b.Bool(1);
        if (b.Chance(5)) p->answers[157] = b.Junk(0);
        p->fields[157] = rng() % 5;
        if (b.Chance(5)) continue; // no inventory
        Fake *const inventory = b.Make(t.inventory);
        p->answers[146] = Word(inventory);
        const uint32_t count = rng() % 4;
        auto **const tokens = static_cast<Fake **>(::operator new(4 * sizeof(Fake *)));
        for (uint32_t i = 0; i < count; ++i) {
            Fake *const token = b.Make(t.token);
            token->answers[8] = (static_cast<uint32_t>(rng()) & ~4u) | (b.Chance(5) ? 4u : 0u);
            token->answers[27] = b.Chance(5) ? 0 : 1 + rng() % 0xffff;
            tokens[i] = b.Chance(6) ? nullptr : token;
        }
        inventory->fields[28] = Word(tokens);
        inventory->fields[29] = Word(tokens + count);
    }
    w.globals->answers[31] = b.Bool();
    simulator->answers[15] = b.Junk(1 + rng() % 8, 0xffff);
    self->answers.clear();

    // The module's own slots' answers (it logs as `self`; its answers are read from the storage's map slot, see below).
    // Containers.
    const uint32_t listed = rng() % 6;
    for (uint32_t i = 0; i < listed; ++i)
        w.listed[i + 1].mValue = reinterpret_cast<ifaces::cTSObject *>(objects[(i + seed) % objects.size()]);
    for (uint32_t i = 0; i <= listed; ++i) {
        w.listed[i].mNext = &w.listed[(i + 1) % (listed + 1)];
        w.listed[i].mPrev = &w.listed[(i + listed) % (listed + 1)];
    }
    m.mObjectList = {w.listed, listed};

    const uint32_t personCount = rng() % 5;
    for (uint32_t i = 0; i < personCount; ++i)
        w.persons[i] = b.Chance(6) ? nullptr : reinterpret_cast<ifaces::cITSPerson *>(people[rng() % people.size()]);
    m.mPersons = {w.persons, w.persons + personCount, w.persons + std::size(w.persons)};

    w.states.resize(6);
    for (uint32_t &state : w.states)
        state = (static_cast<uint32_t>(rng() % 8) << 16) | (b.Chance(3) ? 0xfff0 + rng() % 16 : rng() % 100);
    m.mObjectStates = {w.states.data(), w.states.data() + rng() % 7, w.states.data() + w.states.size()};

    const uint32_t numberCount = rng() % 5;
    for (uint32_t i = 0; i < numberCount; ++i) w.numbers[i] = b.Chance(4) ? nullptr : anyObject();
    m.mObjectsBegin = w.numbers;
    m.mObjectsEnd = w.numbers + numberCount;
    m.mObjectsEndCapacity = w.numbers + std::size(w.numbers);

    auto *const pending = ::new (&m.mPendingDeletes) std::vector<int16_t>;
    pending->reserve(16);
    for (uint32_t i = 0, n = rng() % 5; i < n; ++i)
        pending->push_back(static_cast<int16_t>(b.Chance(3) ? 0x8000 + rng() % 100 : rng() % 10));
    auto *const flagged = ::new (&m.mFlaggedForDelete) std::vector<int16_t>;
    flagged->reserve(16);
    for (uint32_t i = 0, n = rng() % 3; i < n; ++i) flagged->push_back(static_cast<int16_t>(rng()));

    auto *const keyed = ::new (&m.mInstancesByGuid) std::map<int, std::vector<void *> *>;
    for (uint32_t i = 0, n = rng() % 5; i < n; ++i)
        (*keyed)[static_cast<int>(rng() % 6)] = new std::vector<void *>(rng() % 3);
    auto *const groups = ::new (&m.mObjectGroupsById) std::map<int, void *>;
    for (uint32_t i = 0, n = rng() % 5; i < n; ++i)
        (*groups)[static_cast<int>(rng() % 6)] = b.Make(t.entry);

    auto *const modules = ::new (&m.mEdithModules) ModulesById;
    for (uint32_t i = 0, n = rng() % 4; i < n; ++i) {
        Fake *const attached = b.Make(t.entry);
        attached->answers[0] = static_cast<uint32_t>(rng());
        if (b.Chance(2)) attached->fields[0x1234] = Word(b.Make(t.entry));
        modules->emplace(static_cast<int>(rng() % 5),
                         cRZAutoRefCount<nTSSG::cIEdithObjectModuleAggregate>(
                             reinterpret_cast<nTSSG::cIEdithObjectModuleAggregate *>(attached)));
    }

    // The counted vector at +0x1a44 (allocator-service storage) and the dialogs at +0x1aa0 (operator new).
    const uint32_t capacity = 2, used = rng() % 3;
    auto **const entries = static_cast<void **>(HeapAlloc(GetProcessHeap(), 0, capacity * sizeof(void *)));
    for (uint32_t i = 0; i < used; ++i) entries[i] = b.Make(t.entry);
    m.mLotChangeBlockers = {entries, entries + used, entries + capacity};

    auto **const dialogs = static_cast<cIQueuedObjectDialog **>(::operator new(capacity * sizeof(void *)));
    const uint32_t dialogCount = rng() % 3;
    for (uint32_t i = 0; i < dialogCount; ++i) {
        Fake *const dialog = b.Make(t.dialog);
        dialog->answers[12] = b.Chance(3) ? 0 : Word(anyObject());
        dialogs[i] = reinterpret_cast<cIQueuedObjectDialog *>(dialog);
    }
    m.mObjectDialogs = {dialogs, dialogs + dialogCount, dialogs + capacity};
    w.dialog = b.Make(t.dialog);
    if (b.Chance(6)) w.dialog = nullptr;

    m.mInitialized = b.Chance(2) ? 0 : static_cast<uint8_t>(1 + rng() % 0xff);
    m.mDialogChecksEnabled = static_cast<uint8_t>(rng());

    // What the module's own slots answer.
    self->answers[39] = b.Chance(4) ? 0 : Word(people[rng() % people.size()]);
    self->answers[69] = b.Bool();
    self->answers[73] = b.Junk(b.Chance(3) ? 0x8000 + rng() % 100 : rng() % 100, 0xffff);
    self->answers[100] = b.Bool(3);
    self->answers[107] = static_cast<uint32_t>(rng() % 3 == 0 ? 0 : rng());
    return world;
}

// The module's generic slots are entered with this = the module; answer them from its fake.
void Alias(World &w)
{
    // Fake's members past `id` live in the module storage for the slots F0..F4; put the module fake's answers there.
    Fake &self = w.fakes.front();
    Fake *const alias = reinterpret_cast<Fake *>(w.storage);
    ::new (&alias->answers) std::map<uint32_t, uint32_t>(self.answers);
}

struct Outcome {
    std::vector<uint32_t> result, log, state;
    bool operator==(const Outcome &) const = default;
};

std::vector<uint32_t> State(World &w)
{
    std::vector<uint32_t> s;
    cEdithObjectModule &m = *w.module;
    for (const Fake &f : w.fakes) s.push_back(static_cast<uint32_t>(f.refs));
    for (const Model &model : w.models) s.push_back(static_cast<uint32_t>(model.base.refs));
    s.push_back(m.mInitialized);
    s.push_back(m.mDialogChecksEnabled);
    s.insert(s.end(), w.states.begin(), w.states.end());
    s.push_back(static_cast<uint32_t>(m.mObjectStates.mEnd - m.mObjectStates.mBegin));
    s.push_back(static_cast<uint32_t>(m.mObjectsEnd - m.mObjectsBegin));
    auto vector16 = [&](const void *at) {
        const auto &v = *static_cast<const std::vector<int16_t> *>(at);
        s.push_back(static_cast<uint32_t>(v.size()));
        for (int16_t x : v) s.push_back(static_cast<uint16_t>(x));
    };
    vector16(&m.mPendingDeletes);
    vector16(&m.mFlaggedForDelete);
    const auto &modules = reinterpret_cast<const ModulesById &>(m.mEdithModules);
    s.push_back(static_cast<uint32_t>(modules.size()));
    for (const auto &[id, attached] : modules) {
        s.push_back(static_cast<uint32_t>(id));
        s.push_back(w.IdOf(attached.Get()));
    }
    for (void **e = m.mLotChangeBlockers.mBegin; e != m.mLotChangeBlockers.mEnd; ++e) s.push_back(w.IdOf(*e));
    s.push_back(static_cast<uint32_t>(m.mLotChangeBlockers.mEndCapacity - m.mLotChangeBlockers.mBegin));
    for (auto **e = m.mObjectDialogs.mBegin; e != m.mObjectDialogs.mEnd; ++e) s.push_back(w.IdOf(*e));
    s.push_back(static_cast<uint32_t>(m.mObjectDialogs.mEndCapacity - m.mObjectDialogs.mBegin));
    return s;
}

using Call = void (*)(void *function, World &w, std::mt19937 &rng, std::vector<uint32_t> &result);

void Compare(difftest::Context &ctx, uint32_t rva, Call call, uint32_t seeds = 800)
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
            Alias(*world);
            std::mt19937 rng(seed ^ rva);
            Outcome outcome;
            *GameAddress<uint32_t>(0x10cc288) = Word(world->globals);
            *GameAddress<uint32_t>(0x10cc290) = Word(world->weights);
            *GameAddress<uint32_t>(0x10cc2a0) = (seed % 7 == 3) ? Word(world->name) : Word(world->ui);
            *GameAddress<uint32_t>(0x10faf6c) = Word(world->persist);
            gW = world.get();
            call(function, *world, rng, outcome.result);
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

template <uint32_t Mask> void NoArguments(void *function, World &w, std::mt19937 &, std::vector<uint32_t> &result)
{
    const uint32_t eax = Cast<uint32_t(__thiscall *)(void *)>(function)(w.module);
    if constexpr (Mask != 0) result.push_back(eax & Mask);
}

int32_t ObjectNumber(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return static_cast<int32_t>(rng());
    case 1: return static_cast<int32_t>(0x12340000 + 0x8000 + rng() % 100);
    default: return static_cast<int32_t>(rng() % 10);
    }
}

Fake *AnyFake(World &w, uint32_t slot, std::mt19937 &rng)
{
    std::vector<Fake *> found;
    for (const auto &[number, object] : w.byNumber) found.push_back(static_cast<Fake *>(object));
    (void)slot;
    return found.empty() ? nullptr : found[rng() % found.size()];
}

void StateValue(void *function, World &w, std::mt19937 &rng, std::vector<uint32_t> &result)
{
    const uint32_t id = 1 + rng() % 6;
    result.push_back(static_cast<uint32_t>(Cast<int32_t(__thiscall *)(void *, uint32_t)>(function)(w.module, id)));
}

} // namespace

DIFF_TEST(EdithObjModule2_InitAndSave, 0x428650)
{
    Compare(ctx, 0x428650, &NoArguments<0xff>);
    Compare(ctx, 0x42b370, [](void *f, World &w, std::mt19937 &, std::vector<uint32_t> &r) {
        r.push_back(Cast<uint32_t(__thiscall *)(void *, void *)>(f)(w.module, w.name));
    });
}

DIFF_TEST(EdithObjModule2_Singletons, 0x42d270)
{
    Compare(ctx, 0x42d270, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        Cast<void(__thiscall *)(void *, uint32_t)>(f)(w.module, rng() % 8);
    }, 3000);
}

DIFF_TEST(EdithObjModule2_Modules, 0x423700)
{
    Compare(ctx, 0x423700, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        void *out = reinterpret_cast<void *>(0x1234);
        const uint32_t id = rng() % 6, iid = rng() % 3 == 0 ? 0x999 : 0x1234;
        r.push_back(Cast<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, void **)>(f)(w.module, id, iid, &out) & 0xff);
        r.push_back(w.IdOf(out));
    });
    Compare(ctx, 0x4239e0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        r.push_back(Cast<uint32_t(__thiscall *)(void *, uint32_t)>(f)(w.module, rng() % 6) & 0xff);
    });
}

DIFF_TEST(EdithObjModule2_Deletion, 0x4234d0)
{
    Compare(ctx, 0x4234d0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        Cast<void(__thiscall *)(void *, int32_t)>(f)(w.module, ObjectNumber(rng));
    }, 2000);
    Compare(ctx, 0x427630, &NoArguments<0>, 2000);
    Compare(ctx, 0x422d90, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        // A listed object may be null here: this walk tests it.
        if (w.module->mObjectList.mSize != 0 && rng() % 4 == 0) w.listed[1].mValue = nullptr;
        Cast<void(__thiscall *)(void *, uint32_t)>(f)(w.module, 100 + rng() % 5);
    }, 3000);
}

DIFF_TEST(EdithObjModule2_Selection, 0x42b700)
{
    Compare(ctx, 0x42a4d0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        const uint32_t quiet = (rng() & ~0xffu) | (rng() % 2);
        r.push_back(Cast<uint32_t(__thiscall *)(void *, uint32_t)>(f)(w.module, quiet) & 0xff);
    }, 2000);
    Compare(ctx, 0x428630, &NoArguments<0xff>);
    Compare(ctx, 0x42b700, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        Fake &self = w.fakes.front();
        Fake *const previous = reinterpret_cast<Fake *>(static_cast<uintptr_t>(self.answers[39]));
        Fake *person = nullptr;
        std::vector<Fake *> people;
        for (ifaces::cITSPerson **p = w.module->mPersons.mBegin; p != w.module->mPersons.mEnd; ++p)
            if (*p) people.push_back(reinterpret_cast<Fake *>(*p));
        const uint32_t pick = rng() % 4;
        if (pick == 0) person = previous;
        else if (pick != 1 && !people.empty()) person = people[rng() % people.size()];
        Cast<void(__thiscall *)(void *, Fake *)>(f)(w.module, person);
    }, 4000);
}

DIFF_TEST(EdithObjModule2_Broadcasts, 0x424180)
{
    Compare(ctx, 0x424180, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        const uint32_t a = rng(), b = rng(), c = rng(), d = rng();
        Cast<void(__thiscall *)(void *, Fake *, uint32_t, uint32_t, uint32_t, uint32_t)>(f)(w.module, w.name, a, b, c, d);
    });
    Call byEvent = [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        const int32_t event = static_cast<int32_t>(rng() % 6) - 1;
        const uint32_t a = rng(), b = rng(), c = rng(), d = rng();
        Cast<void(__thiscall *)(void *, int32_t, uint32_t, uint32_t, uint32_t, uint32_t)>(f)(w.module, event, a, b, c, d);
    };
    Compare(ctx, 0x424240, byEvent, 200);
    Compare(ctx, 0x4246e0, byEvent, 200);
    Compare(ctx, 0x4243b0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        const uint32_t a = rng(), b = rng(), c = rng(), d = rng();
        Cast<void(__thiscall *)(void *, Fake *, uint32_t, uint32_t, uint32_t, uint32_t)>(f)(w.module, w.name, a, b, c, d);
    }, 4000);
}

DIFF_TEST(EdithObjModule2_CountsAndEntries, 0x427580)
{
    Compare(ctx, 0x427580, [](void *f, World &w, std::mt19937 &, std::vector<uint32_t> &) {
        Cast<void(__thiscall *)(void *, Fake *)>(f)(w.module, w.counter);
    });
    Compare(ctx, 0x426a90, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        w.noServer = false;
        Cast<void(__thiscall *)(void *, Fake *)>(f)(w.module, rng() % 5 == 0 ? nullptr : w.name);
    });
}

DIFF_TEST(EdithObjModule2_ObjectState, 0x42b6c0)
{
    Compare(ctx, 0x42b6c0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        const int32_t id = rng() % 5 == 0 ? static_cast<int32_t>(rng()) : static_cast<int32_t>(rng() % 9) - 1;
        Cast<void(__thiscall *)(void *, int32_t, uint32_t)>(f)(w.module, id, rng());
    });
    Compare(ctx, 0x4280e0, &StateValue);
    Compare(ctx, 0x42b9b0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        const uint32_t id = 1 + rng() % 6, flags = rng() % 2 ? rng() : rng() % 8, on = (rng() & ~0xffu) | (rng() % 2);
        Cast<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(f)(w.module, id, flags, on);
    });
    Compare(ctx, 0x4283c0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        const uint32_t id = 1 + rng() % 6, flags = rng() % 2 ? rng() : rng() % 8;
        r.push_back(Cast<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(f)(w.module, id, flags) & 0xff);
    });
    Compare(ctx, 0x4253b0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        Cast<void(__thiscall *)(void *, int32_t)>(f)(w.module, static_cast<int32_t>(rng() % 10));
    }, 3000);
}

DIFF_TEST(EdithObjModule2_Dialogs, 0x427dd0)
{
    Compare(ctx, 0x427dd0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        Fake *const object = AnyFake(w, 0, rng);
        r.push_back(w.IdOf(Cast<void *(__thiscall *)(void *, Fake *)>(f)(w.module, rng() % 5 == 0 ? nullptr : object)));
    }, 2000);
    Compare(ctx, 0x427480, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        if (!w.dialog) return; // the original does not test what it created
        const uint32_t subject = rng(), param = rng();
        Cast<void(__thiscall *)(void *, uint32_t, uint32_t)>(f)(w.module, subject, param);
    });
    Compare(ctx, 0x4273a0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        const uint32_t object = rng(), frame = rng(), param = rng(), classId = rng();
        // The UI service: none, one without a dialog manager, or one with.
        if (rng() % 5 == 0) *GameAddress<uint32_t>(0x10cc2a0) = 0;
        else *GameAddress<uint32_t>(0x10cc2a0) = Word(w.ui);
        if (*GameAddress<uint32_t>(0x10cc2a0) == 0) return; // a null cache would ask the framework for the service
        Cast<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t)>(f)(w.module, object, frame, param, classId);
    });
    Compare(ctx, 0x42b9a0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &) {
        Cast<void(__thiscall *)(void *, uint32_t)>(f)(w.module, rng());
    }, 100);
    Compare(ctx, 0x4283b0, &NoArguments<0xff>, 100);
}

DIFF_TEST(EdithObjModule2_Lookups, 0x429870)
{
    Call keyed = [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        const int32_t key = rng() % 8 == 0 ? static_cast<int32_t>(rng()) : static_cast<int32_t>(rng() % 7) - 1;
        r.push_back(w.IdOf(Cast<void *(__thiscall *)(void *, int32_t)>(f)(w.module, key)));
    };
    Compare(ctx, 0x429870, keyed);
    Compare(ctx, 0x4285b0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        const int32_t key = static_cast<int32_t>(rng() % 7) - 1;
        r.push_back(Cast<uint32_t(__thiscall *)(void *, int32_t)>(f)(w.module, key) & 0xff);
    });
    Compare(ctx, 0x4250c0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        const int32_t id = ObjectNumber(rng);
        const uint32_t name = rng(), a = rng(), b = rng();
        r.push_back(Cast<uint32_t(__thiscall *)(void *, int32_t, uint32_t, uint32_t, uint32_t)>(f)(w.module, id, name, a, b)
                    & 0xff);
    });
    Compare(ctx, 0x42b9f0, &NoArguments<0>);
}
