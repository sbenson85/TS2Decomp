// Differential tests for cEdithObjectModule's leaf slots (lane 261222e, src/simantics/cEdithObjectModuleSlice1.cpp):
// slots 0, 1, 6, 9, 26-28, 30, 31, 33, 36, 37, 39, 41, 43, 44, 46, 47, 49, 51, 52, 60-64, 69, 79, 95-104, 109, 111,
// 112 and the two thunks of the +4 face.
//
// Both sides run the same calls on the same seeded module: the original by RVA, ours through the installed hook row
// (hookedtable::HookAt), so the rows and the face adapters are tested too. The module's list and map are chains of
// nodes in the fixture, in the layouts the original walks. Every object, person, stream and attached module is a fake whose
// slots log the call (who, slot, arguments) and answer with junk above the width the original reads. Compared: the
// result, the ordered log, out parameters and the reference count.
//
// Narrowing (docs/verification.md): the persons, Sim objects, listed objects, attached modules and object definitions
// the original dereferences without a test are non-null; the stream's read writes its value (on a failed read the
// original keeps the low word of the stream pointer, DEVIATION(init)); the life stage is below 13.
#include "difftest.h"
#include "hooked_table.h"

#include "simantics/cEdithObjectModule.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <random>
#include <vector>

namespace {

constexpr uint32_t kModuleSlots = 119;
constexpr uint32_t kFakeSlots = 270;
constexpr int kPeople = 5;
constexpr int kObjects = 6;
constexpr int kAttached = 4;
constexpr int kEntries = 4;
constexpr int kNumbers = 8;

struct World;
World *gW = nullptr;

struct Fake {
    void **vt = nullptr;
    uint32_t id = 0;
    uint32_t junk = 0;
    int32_t refs = 1;
    // a person
    Fake *sim = nullptr;
    bool autonomy = false, bit1 = false, motive = false, flag2 = false;
    uint16_t data9f = 0;
    // an object
    Fake *info = nullptr, *owner = nullptr, *treeSim = nullptr, *face = nullptr;
    uint32_t flags = 0, lowState = 0;
    uint16_t attribute = 0, objectId = 0;
    bool available = false;
    // a selector, tree owner, tree sim, queued entry, attached module
    uint32_t guid = 0, state = 0, treeId = 0, answers = 0;
    uint16_t saveIndex = 0;
};

struct World {
    alignas(cEdithObjectModule) uint8_t storage[sizeof(cEdithObjectModule)];
    cEdithObjectModule *module = nullptr;
    void *moduleVt[kModuleSlots]{};
    void *personVt[kFakeSlots]{}, *objectVt[kFakeSlots]{}, *selectorVt[64]{}, *ownerVt[40]{}, *treeSimVt[20]{},
        *entryVt[10]{}, *attachedVt[16]{}, *inVt[10]{}, *outVt[24]{};
    Fake people[2 * kPeople], objects[kObjects], selectors[kObjects], owners[kObjects], treeSims[kObjects],
        attached[kAttached], entries[kEntries], faces[kObjects], inStream, outStream;
    ifaces::cITSPerson *persons[kPeople]{}, *selectable[kPeople]{};
    void *numbers[kNumbers]{};
    void *routing[2]{};
    cIQueuedObjectDialog *queued[kEntries]{};
    std::vector<uint32_t> log;
    int loadSteps = 1, loadFailAt = 0, loadCalls = 0;
    int streamFailAt = INT_MAX, streamChecks = 0;
    bool streamErrorStays = true;
    int16_t streamNumber = 0;

    cEdithObjectModule::ListNode<ifaces::cTSObject *> listed[kObjects + 1]{};
    cEdithObjectModule::ListNode<cEdithObjectModule::EdithModule> modules[kAttached + 1]{};

    World() = default;
    World(const World &) = delete;

    uint32_t IdOf(const void *p) const
    {
        if (!p) return 0;
        const auto *bytes = static_cast<const uint8_t *>(p);
        if (bytes >= storage && bytes < storage + sizeof(storage)) return 0x10000u + static_cast<uint32_t>(bytes - storage);
        for (const Fake *group : {static_cast<const Fake *>(people), static_cast<const Fake *>(objects),
                                  static_cast<const Fake *>(faces)}) {
            const int count = group == people ? 2 * kPeople : kObjects;
            for (int i = 0; i < count; ++i)
                if (p == &group[i]) return group[i].id;
        }
        for (const Fake &owner : owners)
            if (p == &owner) return owner.id;
        return 0xbad;
    }
    void Log(std::initializer_list<uint32_t> words) { log.insert(log.end(), words); }
};

uint32_t Junk(const Fake *f, uint32_t low, uint32_t mask) { return (f->junk & ~mask) | (low & mask); }

// ---- persons ----
void __fastcall PersonRelease(Fake *self, void *) { --self->refs; gW->Log({self->id, 2}); }
Fake *__fastcall PersonSim(Fake *self, void *) { gW->Log({self->id, 8}); return self->sim; }
uint32_t __fastcall PersonData(Fake *self, void *, uint32_t field, uint32_t flag)
{
    gW->Log({self->id, 10, field, flag & 0xff});
    return Junk(self, self->data9f, 0xffff);
}
uint32_t __fastcall PersonAutonomy(Fake *self, void *) { gW->Log({self->id, 31}); return Junk(self, self->autonomy, 0xff); }
uint32_t __fastcall PersonBit1(Fake *self, void *) { gW->Log({self->id, 32}); return Junk(self, self->bit1, 0xff); }
uint32_t __fastcall PersonMotive(Fake *self, void *) { gW->Log({self->id, 51}); return Junk(self, self->motive, 0xff); }
uint32_t __fastcall PersonFlag2(Fake *self, void *) { gW->Log({self->id, 54}); return Junk(self, self->flag2, 0xff); }
void __fastcall PersonCooldown(Fake *self, void *) { gW->Log({self->id, 159}); }
void __fastcall PersonDecay(Fake *self, void *) { gW->Log({self->id, 160}); }

// ---- objects ----
uint32_t __fastcall ObjectQuery(Fake *self, void *, uint32_t iid, void **out)
{
    gW->Log({self->id, 0, iid});
    *out = self->face;
    ++self->face->refs;
    return Junk(self, 1, 0xff);
}
uint32_t __fastcall ObjectAddRef(Fake *self, void *) { gW->Log({self->id, 1}); return ++self->refs; }
uint32_t __fastcall ObjectRelease(Fake *self, void *) { gW->Log({self->id, 2}); return --self->refs; }
Fake *__fastcall ObjectTreeSim(Fake *self, void *) { gW->Log({self->id, 6}); return self->treeSim; }
uint32_t __fastcall ObjectAttribute(Fake *self, void *, uint32_t index)
{
    gW->Log({self->id, 13, index});
    return Junk(self, self->attribute, 0xffff);
}
uint32_t __fastcall ObjectTestFlags(Fake *self, void *, uint32_t mask)
{
    gW->Log({self->id, 25, mask});
    return Junk(self, (self->flags & mask) != 0, 0xff);
}
uint32_t __fastcall ObjectLowState(Fake *self, void *) { gW->Log({self->id, 32}); return self->lowState; }
uint32_t __fastcall ObjectObjectId(Fake *self, void *) { gW->Log({self->id, 47}); return Junk(self, self->objectId, 0xffff); }
Fake *__fastcall ObjectInfo(Fake *self, void *) { gW->Log({self->id, 61}); return self->info; }
Fake *__fastcall ObjectTreeOwner(Fake *self, void *) { gW->Log({self->id, 89}); return self->owner; }
uint32_t __fastcall ObjectAvailable(Fake *self, void *) { gW->Log({self->id, 188}); return Junk(self, self->available, 0xff); }
uint32_t __fastcall ObjectEvent(Fake *self, void *, uint32_t kind, uint32_t subject, void *args, uint32_t a3, uint32_t a4)
{
    gW->Log({self->id, 238, kind, subject, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(args)), a3, a4});
    return self->junk;
}
void __fastcall ObjectDecay(Fake *self, void *) { gW->Log({self->id, 259}); }
uint32_t __fastcall ObjectSave(Fake *self, void *, void *fileRef)
{
    gW->Log({self->id, 264, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fileRef))});
    return self->junk;
}

// ---- selectors, tree owners, tree sims, queued entries ----
uint32_t __fastcall SelectorGuid(Fake *self, void *) { gW->Log({self->id, 28}); return self->guid; }
uint32_t __fastcall SelectorSaveIndex(Fake *self, void *) { gW->Log({self->id, 57}); return Junk(self, self->saveIndex, 0xffff); }
uint32_t __fastcall OwnerTreeId(Fake *self, void *, uint32_t event, uint32_t a2, uint32_t a3)
{
    gW->Log({self->id, 31, event, a2, a3});
    return Junk(self, self->treeId, 0xffff);
}
uint32_t __fastcall TreeSimCall(Fake *self, void *, Fake *owner, uint32_t stackObject, uint32_t treeId, uint32_t runObject,
                                uint32_t mode, const uint16_t *args, uint32_t result, uint32_t flag)
{
    gW->Log({self->id, 15, gW->IdOf(owner), stackObject, treeId, runObject & 0xffff, mode, args[0], args[1], args[2],
             args[3], result, flag});
    return self->junk;
}
uint32_t __fastcall EntryState(Fake *self, void *) { gW->Log({self->id, 7}); return self->state; }

// ---- attached modules: the answer of slot n is bit n of `answers` ----
uint32_t Answer(const Fake *self, uint32_t slot) { return Junk(self, (self->answers >> slot) & 1, 0xff); }
uint32_t __fastcall Attached3(Fake *self, void *, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
    gW->Log({self->id, 3, a1, a2, a3, a4});
    return Answer(self, 3);
}
template <uint32_t N> void __fastcall AttachedSend(Fake *self, void *, uint32_t a1) { gW->Log({self->id, N, a1}); }
uint32_t __fastcall Attached8(Fake *self, void *) { gW->Log({self->id, 8}); return Answer(self, 8); }
template <uint32_t N> uint32_t __fastcall AttachedAsk(Fake *self, void *, uint32_t a1)
{
    gW->Log({self->id, N, a1});
    return Answer(self, N);
}

// ---- streams ----
uint32_t __fastcall InGetSint16(Fake *self, void *, int16_t *out)
{
    gW->Log({self->id, 6});
    *out = gW->streamNumber;
    return self->junk;
}
uint32_t __fastcall OutSetSint16(Fake *self, void *, uint32_t value)
{
    gW->Log({self->id, 6, value & 0xffff});
    return self->junk;
}
uint32_t __fastcall OutSetSint32(Fake *self, void *, uint32_t value)
{
    gW->Log({self->id, 8, value});
    return self->junk;
}
uint32_t __fastcall OutGetError(Fake *self, void *)
{
    // A failure that does not stay shows that the count is compared as well as the last answer.
    const int check = ++gW->streamChecks;
    const bool failed = gW->streamErrorStays ? check > gW->streamFailAt : check == gW->streamFailAt + 1;
    gW->Log({self->id, 18});
    return Junk(self, failed, 0xff);
}

// ---- the module's own slots that are not in this slice ----
uint32_t __fastcall ModuleStepLoad(void *, void *, void *fileRef, uint8_t *done)
{
    const int step = ++gW->loadCalls;
    gW->Log({0xf00, 7, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fileRef)), *done});
    if (step >= gW->loadSteps) *done = 1;
    return (0x5a5a5a00u) | static_cast<uint32_t>(step != gW->loadFailAt);
}
void __fastcall ModuleRemoveAll(void *, void *) { gW->Log({0xf00, 24}); }
void __fastcall ModuleSelect(void *, void *, void *person) { gW->Log({0xf00, 40, gW->IdOf(person)}); }
void __fastcall ModuleReload(void *, void *) { gW->Log({0xf00, 93}); }

template <class Fn> void Slot(void **table, uint32_t slot, Fn fn) { table[slot] = reinterpret_cast<void *>(fn); }

bool Chance(std::mt19937 &rng, uint32_t oneIn) { return rng() % oneIn == 0; }

// Chains nodes[0] (the head) through nodes[1..count].
template <class Node> void Chain(Node *nodes, uint32_t count)
{
    for (uint32_t i = 0; i <= count; ++i) {
        nodes[i].mNext = &nodes[(i + 1) % (count + 1)];
        nodes[i].mPrev = &nodes[(i + count) % (count + 1)];
    }
}

std::unique_ptr<World> Build(difftest::Context &ctx, uint32_t seed)
{
    std::mt19937 rng(seed * 2654435761u + 17);
    auto world = std::make_unique<World>();
    World &w = *world;
    for (uint8_t &byte : w.storage) byte = static_cast<uint8_t>(rng());
    w.module = reinterpret_cast<cEdithObjectModule *>(w.storage);
    cEdithObjectModule &m = *w.module;

    Slot(w.moduleVt, 1, ctx.Original<void *>(0x423130));
    Slot(w.moduleVt, 7, &ModuleStepLoad);
    Slot(w.moduleVt, 24, &ModuleRemoveAll);
    Slot(w.moduleVt, 29, ctx.Original<void *>(0x4281f0));
    Slot(w.moduleVt, 40, &ModuleSelect);
    Slot(w.moduleVt, 61, ctx.Original<void *>(0x42a740));
    Slot(w.moduleVt, 62, ctx.Original<void *>(0x42d500));
    Slot(w.moduleVt, 93, &ModuleReload);
    Slot(w.personVt, 2, &PersonRelease);
    Slot(w.personVt, 8, &PersonSim);
    Slot(w.personVt, 10, &PersonData);
    Slot(w.personVt, 31, &PersonAutonomy);
    Slot(w.personVt, 32, &PersonBit1);
    Slot(w.personVt, 51, &PersonMotive);
    Slot(w.personVt, 54, &PersonFlag2);
    Slot(w.personVt, 159, &PersonCooldown);
    Slot(w.personVt, 160, &PersonDecay);
    Slot(w.objectVt, 0, &ObjectQuery);
    Slot(w.objectVt, 1, &ObjectAddRef);
    Slot(w.objectVt, 2, &ObjectRelease);
    Slot(w.objectVt, 6, &ObjectTreeSim);
    Slot(w.objectVt, 13, &ObjectAttribute);
    Slot(w.objectVt, 25, &ObjectTestFlags);
    Slot(w.objectVt, 32, &ObjectLowState);
    Slot(w.objectVt, 47, &ObjectObjectId);
    Slot(w.objectVt, 61, &ObjectInfo);
    Slot(w.objectVt, 89, &ObjectTreeOwner);
    Slot(w.objectVt, 188, &ObjectAvailable);
    Slot(w.objectVt, 238, &ObjectEvent);
    Slot(w.objectVt, 259, &ObjectDecay);
    Slot(w.objectVt, 264, &ObjectSave);
    Slot(w.selectorVt, 28, &SelectorGuid);
    Slot(w.selectorVt, 57, &SelectorSaveIndex);
    Slot(w.ownerVt, 31, &OwnerTreeId);
    Slot(w.treeSimVt, 15, &TreeSimCall);
    Slot(w.entryVt, 7, &EntryState);
    Slot(w.attachedVt, 3, &Attached3);
    Slot(w.attachedVt, 4, &AttachedSend<4>);
    Slot(w.attachedVt, 5, &AttachedSend<5>);
    Slot(w.attachedVt, 6, &AttachedSend<6>);
    Slot(w.attachedVt, 7, &AttachedSend<7>);
    Slot(w.attachedVt, 8, &Attached8);
    Slot(w.attachedVt, 9, &AttachedAsk<9>);
    Slot(w.attachedVt, 10, &AttachedAsk<10>);
    Slot(w.attachedVt, 11, &AttachedAsk<11>);
    Slot(w.attachedVt, 12, &AttachedAsk<12>);
    Slot(w.inVt, 6, &InGetSint16);
    Slot(w.outVt, 6, &OutSetSint16);
    Slot(w.outVt, 8, &OutSetSint32);
    Slot(w.outVt, 18, &OutGetError);

    uint32_t nextId = 1;
    auto make = [&](Fake &fake, void **vt) {
        fake.vt = vt;
        fake.id = nextId++;
        fake.junk = rng();
    };
    for (int i = 0; i < kObjects; ++i) {
        make(w.objects[i], w.objectVt);
        make(w.selectors[i], w.selectorVt);
        make(w.owners[i], w.ownerVt);
        make(w.treeSims[i], w.treeSimVt);
        make(w.faces[i], w.personVt);
        Fake &o = w.objects[i];
        o.info = Chance(rng, 3) ? nullptr : &w.selectors[i];
        o.owner = &w.owners[i];
        o.treeSim = &w.treeSims[i];
        o.face = &w.faces[i];
        o.flags = (Chance(rng, 4) ? 0x10000u : 0u) | (Chance(rng, 4) ? 0x20000u : 0u) | (rng() & 0xfff);
        o.lowState = Chance(rng, 3) ? 2u | (rng() & 0x1d) : rng() & 0x1d;
        o.attribute = Chance(rng, 3) ? static_cast<uint16_t>(1 + rng() % 0xfffe) : 0;
        o.objectId = static_cast<uint16_t>(Chance(rng, 3) ? 0x8000 + rng() % 100 : rng() % 100);
        o.available = !Chance(rng, 3);
        w.selectors[i].guid = 100 + rng() % 4;
        w.selectors[i].saveIndex = static_cast<uint16_t>(Chance(rng, 3) ? 0xff00 + rng() % 100 : rng() % 100);
        w.owners[i].treeId = Chance(rng, 3) ? 0 : 1 + rng() % 0xffff;
    }
    const uint32_t autonomyOneIn = 1 + seed % 3, bit1OneIn = 1 + seed % 5;
    for (int i = 0; i < 2 * kPeople; ++i) {
        make(w.people[i], w.personVt);
        Fake &p = w.people[i];
        // The selection test needs a definition; the guid search dereferences it without a test.
        p.sim = &w.objects[rng() % kObjects];
        p.autonomy = !Chance(rng, autonomyOneIn + 1);
        p.bit1 = Chance(rng, bit1OneIn) && bit1OneIn > 1 ? true : Chance(rng, 3);
        p.motive = Chance(rng, 3);
        p.flag2 = Chance(rng, 3);
        p.data9f = static_cast<uint16_t>(rng() % 4);
    }
    for (int i = 0; i < kAttached; ++i) {
        make(w.attached[i], w.attachedVt);
        w.attached[i].answers = Chance(rng, 2) ? rng() : (rng() & rng() & rng());
    }
    for (int i = 0; i < kEntries; ++i) {
        make(w.entries[i], w.entryVt);
        w.entries[i].state = Chance(rng, 3) ? 0 : 1 + rng() % 5;
    }
    make(w.inStream, w.inVt);
    make(w.outStream, w.outVt);

    const uint32_t peopleCount = rng() % (kPeople + 1), selectableCount = rng() % (kPeople + 1);
    for (uint32_t i = 0; i < kPeople; ++i) {
        w.persons[i] = reinterpret_cast<ifaces::cITSPerson *>(&w.people[i]);
        w.selectable[i] = reinterpret_cast<ifaces::cITSPerson *>(&w.people[kPeople + i]);
    }
    m.mPersons = {w.persons, w.persons + peopleCount, w.persons + kPeople};
    m.mSelectablePersons = {w.selectable, w.selectable + selectableCount, w.selectable + kPeople};

    const uint32_t numberCount = rng() % (kNumbers + 1);
    for (void *&number : w.numbers) number = Chance(rng, 4) ? nullptr : &w.objects[rng() % kObjects];
    m.mObjectsBegin = w.numbers;
    m.mObjectsEnd = w.numbers + numberCount;
    m.mObjectsEndCapacity = w.numbers + kNumbers;

    const uint32_t listed = rng() % (kObjects + 1);
    for (uint32_t i = 0; i < listed; ++i)
        w.listed[i + 1].mValue = reinterpret_cast<ifaces::cTSObject *>(&w.objects[(i + seed) % kObjects]);
    Chain(w.listed, listed);
    m.mObjectList = {w.listed, listed};

    const uint32_t attachedCount = rng() % (kAttached + 1);
    for (uint32_t i = 0; i < attachedCount; ++i)
        w.modules[i + 1].mValue = {rng(), reinterpret_cast<nTSSG::cIEdithObjectModuleAggregate *>(&w.attached[i])};
    Chain(w.modules, attachedCount);
    m.mEdithModules.mEntries = {w.modules, attachedCount};

    for (int i = 0; i < kEntries; ++i) w.queued[i] = reinterpret_cast<cIQueuedObjectDialog *>(&w.entries[i]);
    const uint32_t queuedCount = rng() % (kEntries + 1);
    m.mObjectDialogs = {w.queued, w.queued + queuedCount, w.queued + kEntries};
    m.mDialogChecksEnabled = Chance(rng, 4) ? 0 : static_cast<uint8_t>(1 + rng() % 0xff);
    m.mLotChangeBlockers = {w.routing, w.routing + (Chance(rng, 2) ? 0 : 1 + rng() % 2), w.routing + 2};

    void **const vtable = w.moduleVt;
    std::memcpy(static_cast<void *>(&m), &vtable, sizeof(vtable));
    m.mRefCount = Chance(rng, 8) ? 0xffffffffu : rng() % 100;
    for (auto &stage : m.mInteractionGroups)
        for (auto &map : stage) map.mGroupCount = rng();

    w.loadSteps = 1 + static_cast<int>(rng() % 4);
    w.loadFailAt = Chance(rng, 3) ? 1 + static_cast<int>(rng() % 4) : 0;
    w.streamFailAt = Chance(rng, 3) ? static_cast<int>(rng() % 5) : INT_MAX;
    w.streamErrorStays = Chance(rng, 2);
    w.streamNumber = static_cast<int16_t>(Chance(rng, 4) ? rng() : rng() % (kNumbers + 2));
    w.log.reserve(512);
    return world;
}

// What one side did: the result (and any out parameter, appended by the call), the calls, the reference counts.
struct Outcome {
    std::vector<uint32_t> result;
    std::vector<uint32_t> log;
    std::vector<int32_t> refs;
    uint32_t moduleRefs = 0;
    bool operator==(const Outcome &) const = default;
};

using Call = void (*)(void *function, World &w, std::mt19937 &rng, std::vector<uint32_t> &result);

void Compare(difftest::Context &ctx, uint32_t rva, Call call, uint32_t seeds = 1500)
{
    const HookSpec *const hook = hookedtable::HookAt(rva);
    if (!hook) {
        ctx.Fail("no hook row for 0x%x", rva);
        return;
    }
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        auto run = [&](void *function) {
            auto world = Build(ctx, seed);
            std::mt19937 rng(seed ^ rva);
            Outcome outcome;
            gW = world.get();
            call(function, *world, rng, outcome.result);
            gW = nullptr;
            outcome.log = world->log;
            for (const Fake &f : world->objects) outcome.refs.push_back(f.refs);
            for (const Fake &f : world->faces) outcome.refs.push_back(f.refs);
            outcome.moduleRefs = world->module->mRefCount;
            return outcome;
        };
        const Outcome original = run(ctx.Original<void *>(rva));
        const Outcome ours = run(hook->replacement);
        ++ctx.cases;
        if (!(original == ours)) {
            ctx.Fail("0x%x seed %u: result %x/%x, log %zu/%zu words, refs %u/%u", rva, seed,
                     original.result.empty() ? 0u : original.result[0], ours.result.empty() ? 0u : ours.result[0],
                     original.log.size(), ours.log.size(), original.moduleRefs, ours.moduleRefs);
            return;
        }
    }
}

template <class Fn> Fn As(void *function) { return reinterpret_cast<Fn>(function); }

// Calls without arguments; `Mask` is the width of the result the original's callers read (0 for void).
template <uint32_t Mask> void NoArguments(void *function, World &w, std::mt19937 &, std::vector<uint32_t> &result)
{
    const uint32_t eax = As<uint32_t(__thiscall *)(void *)>(function)(w.module);
    if constexpr (Mask != 0) result.push_back(eax & Mask);
}
void ReturnsPointer(void *function, World &w, std::mt19937 &, std::vector<uint32_t> &result)
{
    result.push_back(w.IdOf(As<void *(__thiscall *)(void *)>(function)(w.module)));
}
template <uint32_t Mask> void OneWord(void *function, World &w, std::mt19937 &rng, std::vector<uint32_t> &result)
{
    const uint32_t eax = As<uint32_t(__thiscall *)(void *, uint32_t)>(function)(w.module, rng());
    if constexpr (Mask != 0) result.push_back(eax & Mask);
}

void CallQueryInterface(cEdithObjectModule *module, void *self, void *function, World &w, std::mt19937 &rng,
                        std::vector<uint32_t> &result)
{
    static constexpr uint32_t kIids[] = {1, 0x452294aa, 0x9b3648f8, 0, 2, 0x452294ab, 0x9b3648f9, 0x5a69d3d5};
    const uint32_t iid = Chance(rng, 6) ? rng() : kIids[rng() % std::size(kIids)];
    void *out = reinterpret_cast<void *>(0x1234);
    const uint32_t eax = As<uint32_t(__thiscall *)(void *, uint32_t, void **)>(function)(self, iid, &out);
    result.push_back(eax & 0xff);
    result.push_back(out == reinterpret_cast<void *>(0x1234) ? 0x1234 : w.IdOf(out));
    result.push_back(w.module == module);
}

} // namespace

DIFF_TEST(EdithObjModule1_Identity, 0x42a6e0)
{
    Compare(ctx, 0x42a6e0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        CallQueryInterface(w.module, w.module, f, w, rng, r);
    });
    Compare(ctx, 0x42a729, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        CallQueryInterface(w.module, static_cast<cIGZMessageTarget2 *>(w.module), f, w, rng, r);
    });
    Compare(ctx, 0x423130, &NoArguments<0xffffffff>);
    Compare(ctx, 0x42313e, [](void *f, World &w, std::mt19937 &, std::vector<uint32_t> &r) {
        r.push_back(As<uint32_t(__thiscall *)(void *)>(f)(static_cast<cIGZMessageTarget2 *>(w.module)));
    });
}

DIFF_TEST(EdithObjModule1_LoadAndReset, 0x4292d0)
{
    Compare(ctx, 0x4292d0, &OneWord<0xff>);
    Compare(ctx, 0x428730, &NoArguments<0xff>);
}

DIFF_TEST(EdithObjModule1_TimeSteps, 0x429840)
{
    Compare(ctx, 0x429840, &NoArguments<0>);
    Compare(ctx, 0x428600, &NoArguments<0>);
    Compare(ctx, 0x4267a0, &NoArguments<0>);
    Compare(ctx, 0x4292a0, &NoArguments<0>);
}

DIFF_TEST(EdithObjModule1_PersonQueries, 0x4287a0)
{
    Compare(ctx, 0x4287a0, &NoArguments<0xff>, 4000);
    Compare(ctx, 0x42bad0, &NoArguments<0xff>, 4000);
    Compare(ctx, 0x428350, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        // A person entry may be null here: this walk tests it.
        if (w.module->mPersons.mBegin != w.module->mPersons.mEnd && Chance(rng, 3)) w.persons[0] = nullptr;
        ReturnsPointer(f, w, rng, r);
    }, 4000);
    Compare(ctx, 0x423560, &ReturnsPointer, 4000);
    Compare(ctx, 0x4282e0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        for (int i = 0; i < kObjects; ++i) w.objects[i].info = &w.selectors[i];
        const uint32_t guid = 100 + rng() % 5;
        r.push_back(w.IdOf(As<void *(__thiscall *)(void *, uint32_t)>(f)(w.module, guid)));
    });
}

DIFF_TEST(EdithObjModule1_Accessors, 0x428220)
{
    Compare(ctx, 0x428220, &ReturnsPointer, 8);
    Compare(ctx, 0x428230, &ReturnsPointer, 8);
    Compare(ctx, 0x428340, &ReturnsPointer, 8);
    Compare(ctx, 0x4284b0, &ReturnsPointer, 8);
    Compare(ctx, 0x4280d0, &ReturnsPointer, 8);
    Compare(ctx, 0x4281e0, &NoArguments<0xffffffff>, 200);
    Compare(ctx, 0x428750, &NoArguments<0xff>, 200);
    Compare(ctx, 0x427960, &NoArguments<0xffffffff>, 8);
    Compare(ctx, 0x428760, &NoArguments<0xff>);
    Compare(ctx, 0x427550, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        uint32_t counts[18];
        for (uint32_t &count : counts) count = 0xcccccccc;
        As<void(__thiscall *)(void *, uint32_t *, uint32_t)>(f)(w.module, counts + 1,
                                                                rng() % cEdithObjectModule::kLifeStageCount);
        r.insert(r.end(), std::begin(counts), std::end(counts));
    }, 500);
}

DIFF_TEST(EdithObjModule1_ObjectsByNumber, 0x4283f0)
{
    Compare(ctx, 0x4283f0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        const int32_t number = Chance(rng, 6) ? static_cast<int32_t>(rng())
                                              : static_cast<int32_t>(rng() % (kNumbers + 3)) - 1;
        r.push_back(w.IdOf(As<void *(__thiscall *)(void *, int32_t)>(f)(w.module, number)));
    }, 4000);
    Compare(ctx, 0x42b500, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        Fake *const object = &w.objects[rng() % kObjects];
        const uint32_t event = rng(), a0 = rng(), a1 = rng(), a2 = rng(), a3 = rng();
        const uint32_t eax = As<uint32_t(__thiscall *)(void *, Fake *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)>(f)(
            w.module, object, event, a0, a1, a2, a3);
        r.push_back(eax & 0xff);
    });
}

DIFF_TEST(EdithObjModule1_References, 0x42a740)
{
    Compare(ctx, 0x42a740, [](void *f, World &w, std::mt19937 &, std::vector<uint32_t> &r) {
        void *out = reinterpret_cast<void *>(0x1234);
        As<void(__thiscall *)(void *, Fake *, void **)>(f)(w.module, &w.inStream, &out);
        r.push_back(w.IdOf(out));
    });
    Compare(ctx, 0x42d500, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        Fake *const object = Chance(rng, 3) ? nullptr : &w.objects[rng() % kObjects];
        r.push_back(As<uint32_t(__thiscall *)(void *, Fake *, Fake *)>(f)(w.module, &w.outStream, object) & 0xff);
    });
    Compare(ctx, 0x42a970, [](void *f, World &w, std::mt19937 &, std::vector<uint32_t> &r) {
        void *out = reinterpret_cast<void *>(0x1234);
        As<void(__thiscall *)(void *, Fake *, void **)>(f)(w.module, &w.inStream, &out);
        r.push_back(out == reinterpret_cast<void *>(0x1234) ? 0x1234 : w.IdOf(out));
    });
    Compare(ctx, 0x42d5b0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        Fake *const person = Chance(rng, 3) ? nullptr : &w.people[rng() % (2 * kPeople)];
        r.push_back(As<uint32_t(__thiscall *)(void *, Fake *, Fake *)>(f)(w.module, &w.outStream, person) & 0xff);
    });
}

DIFF_TEST(EdithObjModule1_AttachedModules, 0x4237d0)
{
    Compare(ctx, 0x4237d0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        const uint32_t a1 = rng(), a2 = rng(), a3 = rng(), a4 = rng();
        r.push_back(As<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t)>(f)(w.module, a1, a2, a3, a4)
                    & 0xff);
    });
    Compare(ctx, 0x423820, &OneWord<0>);
    Compare(ctx, 0x423850, &OneWord<0>);
    Compare(ctx, 0x4237a0, &OneWord<0>);
    Compare(ctx, 0x4239b0, &OneWord<0>);
    Compare(ctx, 0x423900, &NoArguments<0xff>);
    Compare(ctx, 0x423930, &OneWord<0xff>);
    Compare(ctx, 0x423880, &OneWord<0xff>);
    Compare(ctx, 0x423970, &OneWord<0xff>);
    Compare(ctx, 0x4238c0, &OneWord<0xff>);
}

DIFF_TEST(EdithObjModule1_Save, 0x42ee60)
{
    Compare(ctx, 0x42ee60, [](void *f, World &w, std::mt19937 &, std::vector<uint32_t> &r) {
        r.push_back(As<uint32_t(__thiscall *)(void *, Fake *)>(f)(w.module, &w.outStream) & 0xff);
    }, 4000);
    Compare(ctx, 0x42ebf0, [](void *f, World &w, std::mt19937 &rng, std::vector<uint32_t> &r) {
        // A listed object may be null here: this walk tests it.
        if (w.module->mObjectList.mSize != 0 && Chance(rng, 3)) w.listed[1].mValue = nullptr;
        OneWord<0xff>(f, w, rng, r);
    });
}
