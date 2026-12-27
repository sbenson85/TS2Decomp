// Differential test of nTSSG::cObject's RunPrimitive 0x2616c0 (the aggregate's slot 15, the simulator's primitive
// dispatcher for the object; lane 261126f; src/sg/cObjectPrimitives.cpp). Both sides run on a world built afresh from
// the same seed; each receiver is a fake of its own with a table of the slots the body calls, every slot at its image
// arity (the behaviour node ifaces::cTSBehaviorNode 3 / 16, the stack element ifaces::cTSTreeStackElem 12, the globals
// ifaces::cITSGlobals 26, the object table 29, the owner and target objects ifaces::cTSObject 0 / 6 / 9 / 13, the owner's
// resolver 7, the person face ifaces::cITSPerson 10 / 2, the object's own primary slots 6 / 7 / 8, its cIObject face 86 /
// 120 and its aggregate face 0, the held scene objects' 86 and the component face's 10, both released through their
// virtual base's slot 2). Any other slot traps. MakeNewCharacter (0x267ee0, ours, verified on its own) is one stand-in on
// both sides. Answers that return a 16-bit or byte value carry garbage in the rest of eax, so a side that reads more than
// the image's width shows.
//
// Compared per case: the answer byte, or the thrown short; the result word (pre-filled); the object's +0x90 / +0x94 /
// +0x98; the event log (every fake call with its arguments, pointers as fake ids, the event text by content); every
// counted fake's final reference count.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"

#include "sg/cObjectPrimitives.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

struct TrapHit {};

std::vector<uint32_t> gLog;
void L(uint32_t tag, std::initializer_list<uint32_t> words)
{
    gLog.push_back(0xe0000000u | tag << 8 | uint32_t(words.size()));
    for (uint32_t w : words) gLog.push_back(w);
}

struct Fake {
    void **vt;
    uint32_t id;
    int32_t refs;
};
// A face with a vbptr at +4 whose table's second entry leads to its counted base (released through it).
struct Based {
    void **vt;
    const int32_t *vbptr;
    Fake base;
};

template <unsigned N> struct Table {
    void *slots[N];
};

void __fastcall Trap(void *self, void *);
template <unsigned N> void FillTraps(Table<N> &t)
{
    for (auto &s : t.slots) s = reinterpret_cast<void *>(&Trap);
}

constexpr unsigned kTargets = 3, kHeld = 2;
const int32_t kBasedVbtable[2] = {-4, 4}; // the base right after the vbptr

struct World {
    // the object under test: +0 primary vfptr, +4 vbptr, +0x88 the owner, +0x90 the held scene object, +0x94 / +0x98
    // the copies, +0x13c the aggregate face, +0x144 the cIObject face
    alignas(8) uint8_t object[0x150];
    int32_t vbtable[3];
    Fake node, elem, globals, objectTable, owner, resolver, targets[kTargets], persons[kTargets + 1];
    Based held[kHeld], component;
    uint8_t param[0x14];
    uint32_t opcode;            // node slot 3's eax (the opcode in ax)
    uint32_t stackId;           // elem slot 12's eax
    uint32_t resolved;          // resolver slot 7's eax
    bool ownerMissing;
    Fake *findAnswers[2];       unsigned findCall;
    uint32_t attribute[kTargets + 1];   // slot 13's eax per object (the owner last)
    bool hasPerson[kTargets + 1];
    uint32_t personData[kTargets + 1];  // person slot 10's eax
    uint32_t modelAnswer[kTargets];     // target slot 9's eax (the answer in al)
    Based *modelOut[kTargets];
    uint32_t componentAnswer;   // the aggregate's QueryInterface eax (al)
    int32_t primaryAnswers[3], faceEvent, heldEvent[kHeld], makeNew;
    int32_t result;
};
World gW;

uint32_t Id(const void *p)
{
    if (!p) return 0;
    if (p == gW.object) return 1;
    if (p == gW.object + 0x144) return 2;
    if (p == gW.object + 0x13c) return 3;
    if (p == gW.param) return 4;
    for (const Fake *f : {&gW.node, &gW.elem, &gW.globals, &gW.objectTable, &gW.owner, &gW.resolver, &gW.targets[0],
                          &gW.targets[1], &gW.targets[2], &gW.persons[0], &gW.persons[1], &gW.persons[2],
                          &gW.persons[3]})
        if (p == f) return f->id;
    for (const Based *b : {&gW.held[0], &gW.held[1], &gW.component})
        if (p == b) return b->base.id + 0x100;
    return 0xdead;
}

void __fastcall Trap(void *self, void *)
{
    L(0xbad, {Id(self)});
    throw TrapHit{};
}

// the object's index among the cTSObjects (targets, then the owner)
unsigned ObjectIndex(const Fake *f) { return f == &gW.owner ? kTargets : unsigned(f - gW.targets); }

// ---- counted bases (cIGZUnknown: AddRef 1, Release 2) ----
uint32_t __fastcall AddRef(Fake *self, void *) { L(1, {self->id}); return uint32_t(++self->refs); }
uint32_t __fastcall Release(Fake *self, void *) { L(2, {self->id}); return uint32_t(--self->refs); }

// ---- the behaviour node: 3 GetOpcode, 16 GetParam ----
uint32_t __fastcall GetOpcode(Fake *self, void *) { L(0x10 + 3, {self->id}); return gW.opcode; }
const uint8_t *__fastcall GetParam(Fake *self, void *) { L(0x10 + 16, {self->id}); return gW.param; }

// ---- the stack element: 12 the stack object's id ----
uint32_t __fastcall StackObjectId(Fake *self, void *) { L(0x20 + 12, {self->id}); return gW.stackId; }

// ---- the globals: 26 the object table; the table's 29 FindObject ----
void *__fastcall GlobalsObjects(Fake *self, void *) { L(0x40 + 26, {self->id}); return &gW.objectTable; }
void *__fastcall FindObject(Fake *self, void *, int32_t id)
{
    L(0x60 + 29, {self->id, uint32_t(id)});
    return gW.findCall < 2 ? gW.findAnswers[gW.findCall++] : nullptr;
}

// ---- cTSObject: 0 QueryInterface, 6 the resolver, 9 the scene object query, 13 GetAttribute; resolver 7 ----
uint8_t __fastcall ObjectQuery(Fake *self, void *, uint32_t iid, void **out)
{
    L(0x80 + 0, {self->id, iid, uint32_t(out != nullptr), uint32_t(*out != nullptr)});
    const unsigned k = ObjectIndex(self);
    if (!gW.hasPerson[k]) return 0;
    ++gW.persons[k].refs;
    *out = &gW.persons[k];
    return 1;
}
void *__fastcall OwnerResolver(Fake *self, void *) { L(0x80 + 6, {self->id}); return &gW.resolver; }
uint32_t __fastcall QueryModel(Fake *self, void *, uint32_t cls, uint32_t iid, void **ref)
{
    const unsigned k = ObjectIndex(self);
    L(0x80 + 9, {self->id, cls, iid, uint32_t(ref == reinterpret_cast<void **>(gW.object + 0x90)), Id(*ref)});
    if (Based *const out = gW.modelOut[k]) {
        ++out->base.refs;
        *ref = out;
    }
    return gW.modelAnswer[k];
}
uint32_t __fastcall GetAttribute(Fake *self, void *, uint32_t index)
{
    L(0x80 + 13, {self->id, index});
    return gW.attribute[ObjectIndex(self)];
}
uint32_t __fastcall ResolveParent(Fake *self, void *, uint32_t kind, uint32_t id, uint32_t a, uint32_t b, uint32_t c,
                                  uint32_t d, uint32_t e)
{
    L(0xa0 + 7, {self->id, kind, id, a, b, c, d, e});
    return gW.resolved;
}

// ---- the person face: 10 GetPersonData(field, flag) ----
uint32_t __fastcall PersonData(Fake *self, void *, uint32_t field, uint32_t flag)
{
    L(0xc0 + 10, {self->id, field, flag});
    return gW.personData[unsigned(self - gW.persons)];
}

// ---- the object's own primary slots 6 / 7 / 8 (elem, operand) ----
template <int Slot> int32_t __fastcall PrimarySlot(void *self, void *, void *elem, const uint8_t *operand)
{
    L(0xe0 + Slot, {Id(self), Id(elem), Id(operand)});
    return gW.primaryAnswers[Slot - 6];
}

// ---- cIObject 86 (kind, event text), 120 GetOwner: the object's face, and the held scene objects' 86 ----
int32_t __fastcall FaceEvent(void *self, void *, uint32_t kind, const char *text)
{
    L(0x100 + 86, {Id(self), kind, uint32_t(text && std::strcmp(text, "OnTryElement") == 0)});
    if (self == gW.object + 0x144) return gW.faceEvent;
    return gW.heldEvent[static_cast<Based *>(self) - gW.held];
}
void *__fastcall GetOwner(void *self, void *)
{
    L(0x100 + 120, {Id(self)});
    return gW.ownerMissing ? nullptr : &gW.owner;
}

// ---- the aggregate face's 0 QueryInterface; the component's 10 ----
uint32_t __fastcall AggregateQuery(void *self, void *, uint32_t iid, void **out)
{
    L(0x200, {Id(self), iid, uint32_t(out != nullptr), uint32_t(*out != nullptr)});
    if (gW.componentAnswer & 0xff) {
        ++gW.component.base.refs;
        *out = &gW.component;
    }
    return gW.componentAnswer;
}
uint32_t __fastcall ComponentSlot10(void *self, void *) { L(0x210, {Id(self)}); return 0x5a5a5a5a; }

// ---- MakeNewCharacter's stand-in (both sides) ----
int32_t __fastcall StandMakeNew(void *object, void *, void *elem, const uint8_t *param)
{
    L(0x300, {Id(object), Id(elem), Id(param)});
    return gW.makeNew;
}

// ---- tables ----
Table<3> gCountedVT;
Table<17> gNodeVT;
Table<13> gElemVT;
Table<27> gGlobalsVT;
Table<30> gObjectTableVT;
Table<14> gObjectVT;
Table<8> gResolverVT;
Table<11> gPersonVT;
Table<9> gPrimaryVT;
Table<121> gFaceVT;
Table<87> gSceneVT;
Table<1> gAggregateVT;
Table<11> gComponentVT;

template <class F> void *V(F f) { return reinterpret_cast<void *>(f); }

void BuildTables()
{
    FillTraps(gCountedVT); FillTraps(gNodeVT); FillTraps(gElemVT); FillTraps(gGlobalsVT); FillTraps(gObjectTableVT);
    FillTraps(gObjectVT); FillTraps(gResolverVT); FillTraps(gPersonVT); FillTraps(gPrimaryVT); FillTraps(gFaceVT);
    FillTraps(gSceneVT); FillTraps(gAggregateVT); FillTraps(gComponentVT);
    gCountedVT.slots[1] = V(&AddRef);
    gCountedVT.slots[2] = V(&Release);
    gNodeVT.slots[3] = V(&GetOpcode);
    gNodeVT.slots[16] = V(&GetParam);
    gElemVT.slots[12] = V(&StackObjectId);
    gGlobalsVT.slots[26] = V(&GlobalsObjects);
    gObjectTableVT.slots[29] = V(&FindObject);
    gObjectVT.slots[0] = V(&ObjectQuery);
    gObjectVT.slots[6] = V(&OwnerResolver);
    gObjectVT.slots[9] = V(&QueryModel);
    gObjectVT.slots[13] = V(&GetAttribute);
    gResolverVT.slots[7] = V(&ResolveParent);
    gPersonVT.slots[1] = V(&AddRef);
    gPersonVT.slots[2] = V(&Release);
    gPersonVT.slots[10] = V(&PersonData);
    gPrimaryVT.slots[6] = V(&PrimarySlot<6>);
    gPrimaryVT.slots[7] = V(&PrimarySlot<7>);
    gPrimaryVT.slots[8] = V(&PrimarySlot<8>);
    gFaceVT.slots[86] = V(&FaceEvent);
    gFaceVT.slots[120] = V(&GetOwner);
    gSceneVT.slots[86] = V(&FaceEvent);
    gAggregateVT.slots[0] = V(&AggregateQuery);
    gComponentVT.slots[10] = V(&ComponentSlot10);
}

void Init(Fake &f, void *vt, uint32_t id)
{
    f.vt = static_cast<void **>(vt);
    f.id = id;
    f.refs = 1;
}
void Init(Based &b, void *vt, uint32_t id)
{
    b.vt = static_cast<void **>(vt);
    b.vbptr = kBasedVbtable;
    Init(b.base, gCountedVT.slots, id);
}

template <class T, size_t N> const T &Pick(std::mt19937 &rng, const T (&from)[N]) { return from[rng() % N]; }
bool Chance(std::mt19937 &rng, unsigned percent) { return rng() % 100 < percent; }
// a 16-bit answer with garbage above it
uint32_t Word(std::mt19937 &rng, uint16_t value) { return (rng() & 0xffff0000u) | value; }

void PutPointer(uint32_t offset, const void *p) { std::memcpy(gW.object + offset, &p, 4); }

// The world for one case: every draw from the case's own generator, the same on both sides.
void Build(uint32_t seed)
{
    std::mt19937 rng(seed);
    World &w = gW;
    std::memset(w.object, 0xcd, sizeof(w.object));
    w.vbtable[0] = -4;
    w.vbtable[1] = 0x138; // the aggregate face at +0x13c
    w.vbtable[2] = 0x140; // the cIObject face at +0x144
    PutPointer(0, gPrimaryVT.slots);
    PutPointer(4, w.vbtable);
    PutPointer(0x88, &w.owner);
    PutPointer(0x13c, gAggregateVT.slots);
    PutPointer(0x144, gFaceVT.slots);

    Init(w.node, gNodeVT.slots, 10);
    Init(w.elem, gElemVT.slots, 11);
    Init(w.globals, gGlobalsVT.slots, 12);
    Init(w.objectTable, gObjectTableVT.slots, 13);
    Init(w.owner, gObjectVT.slots, 14);
    Init(w.resolver, gResolverVT.slots, 15);
    for (unsigned k = 0; k < kTargets; ++k) Init(w.targets[k], gObjectVT.slots, 16 + k);
    for (unsigned k = 0; k <= kTargets; ++k) Init(w.persons[k], gPersonVT.slots, 20 + k);
    for (unsigned k = 0; k < kHeld; ++k) Init(w.held[k], gSceneVT.slots, 30 + k);
    Init(w.component, gComponentVT.slots, 40);

    // the opcode: mostly the ones the body acts on, else their neighbours and the table's edges
    static const uint16_t kActed[] = {2, 2, 2, 0x13, 0x2e, 0x6f, 0x71, 0x71, 0x71, 0x78, 0x79};
    static const uint16_t kOthers[] = {0, 1, 3, 0x12, 0x14, 0x2d, 0x2f, 0x6e, 0x70, 0x72, 0x77, 0x7a, 0x7b,
                                       0xffff, 0x8002, 0x7fff, 0x102, 0x113};
    w.opcode = Word(rng, Chance(rng, 80) ? Pick(rng, kActed) : Pick(rng, kOthers));

    // the operand: the data owner byte (+0xa) and the field word (+4), the SnapInto kind (+4) and id (+5)
    for (auto &b : w.param) b = uint8_t(rng());
    static const uint8_t kOwners[] = {3, 4, 0x12, 0x13, 3, 4, 0x12, 0x13, 0, 2, 5, 0x11, 0x14, 0x83, 0x93};
    w.param[0xa] = Pick(rng, kOwners);
    static const uint16_t kFields[] = {0, 0, 0, 0x51, 0x51, 0x51, 0x100, 0x5100, 0x151, 0x8000, 1, 0x50, 0x52, 0xff51};
    if (Chance(rng, 80)) {
        const uint16_t field = Pick(rng, kFields);
        std::memcpy(w.param + 4, &field, 2);
    }

    static const uint16_t kWords[] = {0, 1, 5, 0x7fff, 0x8000, 0xffff, 0xfffe, 0x51, 0x1234, 0x8001};
    w.stackId = Word(rng, Chance(rng, 50) ? Pick(rng, kWords) : uint16_t(rng()));
    w.resolved = Word(rng, Chance(rng, 50) ? Pick(rng, kWords) : uint16_t(rng()));
    w.ownerMissing = Chance(rng, 8);
    for (auto &a : w.findAnswers) a = Chance(rng, 90) ? &w.targets[rng() % kTargets] : nullptr;
    w.findCall = 0;
    for (unsigned k = 0; k <= kTargets; ++k) {
        w.attribute[k] = Word(rng, Pick(rng, kWords));
        w.hasPerson[k] = Chance(rng, 75);
        w.personData[k] = Word(rng, Pick(rng, kWords));
    }
    static const uint8_t kAnswers[] = {0, 1, 1, 1, 2, 0x80};
    for (unsigned k = 0; k < kTargets; ++k) {
        w.modelAnswer[k] = (rng() & 0xffffff00u) | Pick(rng, kAnswers);
        // a true answer always comes with an object (the image calls through it); a false one sometimes leaves one
        w.modelOut[k] = (w.modelAnswer[k] & 0xff) || Chance(rng, 30) ? &w.held[rng() % kHeld] : nullptr;
    }
    w.componentAnswer = (rng() & 0xffffff00u) | (Chance(rng, 60) ? Pick(rng, kAnswers) | 1u : 0u);
    for (auto &a : w.primaryAnswers) a = int32_t(rng());
    w.faceEvent = int32_t(rng());
    for (auto &e : w.heldEvent) e = int32_t(rng());
    w.makeNew = Chance(rng, 50) ? int32_t(rng() % 3) : int32_t(rng());
    w.result = 0x5eed1234;

    // the object's held scene object (+0x90, counted) and the copies (+0x94 / +0x98)
    Based *const held = Chance(rng, 50) ? &w.held[rng() % kHeld] : nullptr;
    if (held) ++held->base.refs;
    PutPointer(0x90, held);
    const uint32_t copies[2] = {rng(), rng()};
    std::memcpy(w.object + 0x94, copies, 8);
}

struct Outcome {
    uint32_t ret = 0x100;
    int32_t thrown = -1;
    bool trapped = false;
    int32_t result = 0;
    uint32_t held = 0, copies[2] = {};
    std::vector<uint32_t> log;
    std::vector<int32_t> refs;
};

using Fn = uint8_t(__thiscall *)(void *, void *, void *, int32_t *);

Outcome Run(uint32_t seed, Fn original)
{
    Build(seed);
    gLog.clear();
    Outcome o;
    void *const aggregate = gW.object + 0x13c;
    try {
        if (original) o.ret = original(aggregate, &gW.elem, &gW.node, &gW.result);
        else o.ret = nTSSG::cObjectPrimitivesBodies::RunPrimitive(aggregate, nullptr, &gW.elem, &gW.node, &gW.result);
    } catch (short code) {
        o.thrown = code;
    } catch (TrapHit &) {
        o.trapped = true;
    }
    o.result = gW.result;
    void *held;
    std::memcpy(&held, gW.object + 0x90, 4);
    o.held = Id(held);
    std::memcpy(o.copies, gW.object + 0x94, 8);
    o.log = gLog;
    for (const Fake *f : {&gW.persons[0], &gW.persons[1], &gW.persons[2], &gW.persons[3], &gW.held[0].base,
                          &gW.held[1].base, &gW.component.base})
        o.refs.push_back(f->refs);
    return o;
}

} // namespace

// Verifies (lane 261126f): nTSSG::cObject's RunPrimitive 0x2616c0.
DIFF_TEST(SG_ObjectRunPrimitive, 0x2616c0)
{
    BuildTables();
    drawfx::Cells cells;
    cells.Set(0x10cc288, &gW.globals); // TSGlobals: the simulator's globals
    shape::StandIn makeNew(0x267ee0, &nTSSG::cObjectPrimitivesBodies::MakeNewCharacter, &StandMakeNew);
    gLog.reserve(1024);

    const Fn original = ctx.Original<Fn>(0x2616c0);
    // every path, reached by ours at least once: each acted-on opcode, an Expression copy of each kind, the 0x17 throw,
    // a SnapInto event and component call
    unsigned reached[8] = {};
    unsigned failures = 0;
    for (uint32_t seed = 0; seed < 4000 && failures < 5; ++seed) {
        const Outcome a = Run(seed, original);
        const Outcome b = Run(seed, nullptr);
        ++ctx.cases;
        if (b.ret == 1) ++reached[0];
        if (b.ret == 0) ++reached[1];
        if (b.thrown == 0x17) ++reached[2];
        for (size_t i = 0; i < b.log.size(); ++i) {
            const uint32_t tag = b.log[i] >> 8 & 0xfffff;
            if ((b.log[i] & 0xf0000000u) != 0xe0000000u) continue;
            if (tag == 0x80 + 13) ++reached[3];
            if (tag == 0xc0 + 10) ++reached[4];
            if (tag == 0x100 + 86 && b.log[i + 1] != 2) ++reached[5];
            if (tag == 0x210) ++reached[6];
            if (tag == 0x300) ++reached[7];
        }
        if (a.trapped || b.trapped) {
            ctx.Fail("seed %u: an unexpected slot was called (original %d, ours %d)", seed, int(a.trapped), int(b.trapped));
            ++failures;
            continue;
        }
        if (a.ret != b.ret || a.thrown != b.thrown) {
            ctx.Fail("seed %u: answer %u / thrown %d, ours %u / %d", seed, a.ret, a.thrown, b.ret, b.thrown);
            ++failures;
        } else if (a.log != b.log) {
            size_t at = 0;
            while (at < a.log.size() && at < b.log.size() && a.log[at] == b.log[at]) ++at;
            ctx.Fail("seed %u: event log differs at word %u (%08x, ours %08x)", seed, unsigned(at),
                     at < a.log.size() ? a.log[at] : 0u, at < b.log.size() ? b.log[at] : 0u);
            ++failures;
        } else if (a.result != b.result) {
            ctx.Fail("seed %u: result %08x, ours %08x", seed, uint32_t(a.result), uint32_t(b.result));
            ++failures;
        } else if (a.held != b.held || a.copies[0] != b.copies[0] || a.copies[1] != b.copies[1]) {
            ctx.Fail("seed %u: members +0x90 %x / %08x / %08x, ours %x / %08x / %08x", seed, a.held, a.copies[0],
                     a.copies[1], b.held, b.copies[0], b.copies[1]);
            ++failures;
        } else if (a.refs != b.refs) {
            ctx.Fail("seed %u: reference counts differ", seed);
            ++failures;
        }
    }
    for (unsigned i = 0; i < 8; ++i)
        if (!reached[i]) ctx.Fail("path %u never reached", i);
}
