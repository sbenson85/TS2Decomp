// Differential tests of nTSSG::cObject's ChangeLight 0x267990 (primary slot 7, opcode 0x6f) and ChangeOutfit 0x267c50
// (primary slot 6, opcode 0x79); lane 261126j, src/sg/cObjectPrimitives.cpp. Both sides run on a world built afresh
// from the same seed; each receiver is a fake of its own with a table of the slots the bodies call, every slot at its
// image arity:
//   the globals ifaces::cITSGlobals 26 (no arguments), the object table ifaces::GscObjectTable 29 (1);
//   the owner and the targets ifaces::cTSObject 0 QueryInterface (2), 6 the resolver (0), 9 the model query (3),
//     19 GetArgument (1), 61 GetObjectInfo (0), 89 GetTreeOwner (0); the resolver 7 (7);
//   the stack element ifaces::cTSTreeStackElem 12 GetStackObjectId (0); the object info TokenObjectInfo 28 GetDataId (0);
//   the tree owner 11 its group (0); the person ifaces::cITSPerson 1 / 2 (0), 11 SetPersonData (3);
//   the models (scene node / outfit component, released through their virtual base's slot 2) 4 (0), 8 (5);
//   the state service nTSSG::cTSSGSystem 49 the lighting manager (0); the lighting manager ifaces::cILightingManager 14
//     SetObjectStrength (4: node, name, strength float, value);
//   the object's cIObject face (+0x144) 120 GetOwner (0).
// Any other slot traps. cTSString's loading constructor 0x1d0df0 is one stand-in on both sides (logs its arguments,
// gives a text from the case; texts stay within the string's 15-character buffer so the image's string code never
// allocates). Answers narrower than a dword carry garbage above them, so a side that reads more than the image's width
// shows.
//
// Compared per case: the answer, or the thrown short; the event log (every fake call with its arguments, pointers as
// fake ids, the light's name by content, the strength's float bits); every counted fake's final reference count.
// Narrowings: ChangeOutfit's component slot 8 "have a value" and last arguments are logged on their low byte (the
// original pushes them as dwords built from byte registers whose upper bytes are whatever the registers held; the
// component reads bytes); cTSString's stand-in logs its table / entry words and flags byte at their declared widths.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"

#include "sg/cObjectPrimitives.h"
#include "ts/cTSString.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

struct TrapHit {};

std::vector<uint32_t> gLog;
void L(uint32_t tag, std::initializer_list<uint32_t> words)
{
    gLog.push_back(0xe0000000u | tag << 8 | uint32_t(words.size()));
    for (uint32_t w : words) gLog.push_back(w);
}
uint32_t TextHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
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

constexpr unsigned kTargets = 3, kModels = 3;
const int32_t kBasedVbtable[2] = {-4, 4}; // the base right after the vbptr

struct World {
    // the object under test: +4 vbptr, +0x88 the owner, +0x144 the cIObject face
    alignas(8) uint8_t object[0x150];
    int32_t vbtable[3];
    Fake elem, globals, objectTable, owner, resolver, targets[kTargets], persons[kTargets], infos[kTargets],
        treeOwners[kTargets], stateService, lighting;
    Based models[kModels];
    uint8_t param[0x14];
    uint32_t stackId;             // elem slot 12's eax (the id in ax)
    uint32_t resolved[2];         // resolver slot 7's eax per call (ax)
    unsigned resolveCall;
    Fake *findAnswers[2];         // FindObject's answers, in call order
    unsigned findCall;
    uint32_t arguments[2];        // the owner's GetArgument eax per index (ax)
    bool hasPerson[kTargets];
    Based *modelOut[kTargets];    // what the target's slot 9 hands out
    uint32_t modelAnswer[kTargets];
    uint32_t dataId[kTargets], group[kTargets];
    const char *text;             // the light name's text
};
World gW;

uint32_t Id(const void *p)
{
    if (!p) return 0;
    if (p == gW.object) return 1;
    if (p == gW.object + 0x144) return 2;
    if (p == gW.param) return 4;
    for (const Fake *f : {&gW.elem, &gW.globals, &gW.objectTable, &gW.owner, &gW.resolver, &gW.stateService,
                          &gW.lighting})
        if (p == f) return f->id;
    for (unsigned k = 0; k < kTargets; ++k)
        for (const Fake *f : {&gW.targets[k], &gW.persons[k], &gW.infos[k], &gW.treeOwners[k]})
            if (p == f) return f->id;
    for (const Based &b : gW.models)
        if (p == &b) return b.base.id + 0x100;
    return 0xdead;
}

void __fastcall Trap(void *self, void *)
{
    L(0xbad, {Id(self)});
    throw TrapHit{};
}

unsigned TargetIndex(const Fake *f) { return unsigned(f - gW.targets); }

// ---- counted bases (cIGZUnknown: AddRef 1, Release 2) ----
uint32_t __fastcall AddRef(Fake *self, void *) { L(1, {self->id}); return uint32_t(++self->refs); }
uint32_t __fastcall Release(Fake *self, void *) { L(2, {self->id}); return uint32_t(--self->refs); }

// ---- the stack element: 12 the stack object's id ----
uint32_t __fastcall StackObjectId(Fake *self, void *) { L(0x20 + 12, {self->id}); return gW.stackId; }

// ---- the globals: 26 the object table; the table's 29 FindObject ----
void *__fastcall GlobalsObjects(Fake *self, void *) { L(0x40 + 26, {self->id}); return &gW.objectTable; }
void *__fastcall FindObject(Fake *self, void *, int32_t id)
{
    L(0x60 + 29, {self->id, uint32_t(id)});
    return gW.findCall < 2 ? gW.findAnswers[gW.findCall++] : nullptr;
}

// ---- cTSObject (owner and targets) ----
uint32_t __fastcall ObjectQuery(Fake *self, void *, uint32_t iid, void **out)
{
    L(0x80 + 0, {self->id, iid, uint32_t(out != nullptr), uint32_t(*out != nullptr)});
    const unsigned k = TargetIndex(self);
    if (k >= kTargets || !gW.hasPerson[k]) return 0x3c3c3c00u;
    ++gW.persons[k].refs;
    *out = &gW.persons[k];
    return 0x3c3c3c01u;
}
void *__fastcall OwnerResolver(Fake *self, void *) { L(0x80 + 6, {self->id}); return &gW.resolver; }
uint32_t __fastcall QueryModel(Fake *self, void *, uint32_t cls, uint32_t iid, void **ref)
{
    L(0x80 + 9, {self->id, cls, iid, uint32_t(ref != nullptr), Id(*ref)});
    const unsigned k = TargetIndex(self);
    if (Based *const out = gW.modelOut[k]) {
        ++out->base.refs;
        *ref = out;
    }
    return gW.modelAnswer[k];
}
uint32_t __fastcall GetArgument(Fake *self, void *, uint32_t index)
{
    L(0x80 + 19, {self->id, index});
    return gW.arguments[index & 1] ^ (index > 1 ? 0x5555u : 0u);
}
void *__fastcall GetObjectInfo(Fake *self, void *)
{
    L(0x80 + 61, {self->id});
    return &gW.infos[TargetIndex(self)];
}
void *__fastcall GetTreeOwner(Fake *self, void *)
{
    L(0x80 + 89, {self->id});
    return &gW.treeOwners[TargetIndex(self)];
}
uint32_t __fastcall Resolve(Fake *self, void *, uint32_t kind, uint32_t id, uint32_t a, uint32_t b, uint32_t c,
                            uint32_t d, uint32_t e)
{
    L(0xa0 + 7, {self->id, kind, id, a, b, c, d, e});
    return gW.resolveCall < 2 ? gW.resolved[gW.resolveCall++] : 0x77770000u;
}

// ---- the object info's 28, the tree owner's 11 ----
uint32_t __fastcall DataId(Fake *self, void *)
{
    L(0xb0 + 28, {self->id});
    return gW.dataId[unsigned(self - gW.infos)];
}
uint32_t __fastcall TreeGroup(Fake *self, void *)
{
    L(0xb0 + 11, {self->id});
    return gW.group[unsigned(self - gW.treeOwners)];
}

// ---- the person face: 11 SetPersonData(field, value, flag) ----
void __fastcall SetPersonData(Fake *self, void *, uint32_t field, uint32_t value, uint32_t flag)
{
    L(0xc0 + 11, {self->id, field, value, flag});
}

// ---- the models: 4 (apply), 8 (index, have, value, 0, last) ----
uint32_t __fastcall ModelSlot4(Based *self, void *) { L(0xd0 + 4, {Id(self)}); return 0x5a5a5a5a; }
uint32_t __fastcall ModelSlot8(Based *self, void *, uint32_t index, uint32_t have, uint32_t value, uint32_t zero,
                               uint32_t last)
{
    L(0xd0 + 8, {Id(self), index, have & 0xff, value, zero, last & 0xff});
    return 0xa5a5a5a5;
}

// ---- the state service's 49, the lighting manager's 14 ----
void *__fastcall LightingManager(Fake *self, void *) { L(0xe0 + 49, {self->id}); return &gW.lighting; }
void __fastcall SetStrength(Fake *self, void *, void *node, const cRZString *name, float strength, uint32_t value)
{
    uint32_t bits;
    std::memcpy(&bits, &strength, 4);
    L(0xe0 + 14, {self->id, Id(node), name ? TextHash(name->mString.c_str()) : 0u, bits, value});
}

// ---- the face: 120 GetOwner ----
void *__fastcall GetOwner(void *self, void *)
{
    L(0x100 + 120, {Id(self)});
    return &gW.owner;
}

// ---- cTSString's loading constructor (both sides) ----
cTSString *__fastcall StandLoadText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                    uint32_t flags, uint32_t type)
{
    L(0x300, {table & 0xffff, entry & 0xffff, group, flags & 0xff, type});
    self->ConstructEmpty();
    self->mString.FromChar(gW.text);
    return self;
}

// ---- tables ----
Table<3> gCountedVT;
Table<13> gElemVT;
Table<27> gGlobalsVT;
Table<30> gObjectTableVT;
Table<90> gObjectVT;
Table<8> gResolverVT;
Table<12> gPersonVT;
Table<29> gInfoVT;
Table<12> gTreeOwnerVT;
Table<9> gModelVT;
Table<50> gStateVT;
Table<15> gLightingVT;
Table<121> gFaceVT;

template <class F> void *V(F f) { return reinterpret_cast<void *>(f); }

void BuildTables()
{
    FillTraps(gCountedVT); FillTraps(gElemVT); FillTraps(gGlobalsVT); FillTraps(gObjectTableVT); FillTraps(gObjectVT);
    FillTraps(gResolverVT); FillTraps(gPersonVT); FillTraps(gInfoVT); FillTraps(gTreeOwnerVT); FillTraps(gModelVT);
    FillTraps(gStateVT); FillTraps(gLightingVT); FillTraps(gFaceVT);
    gCountedVT.slots[1] = V(&AddRef);
    gCountedVT.slots[2] = V(&Release);
    gElemVT.slots[12] = V(&StackObjectId);
    gGlobalsVT.slots[26] = V(&GlobalsObjects);
    gObjectTableVT.slots[29] = V(&FindObject);
    gObjectVT.slots[0] = V(&ObjectQuery);
    gObjectVT.slots[6] = V(&OwnerResolver);
    gObjectVT.slots[9] = V(&QueryModel);
    gObjectVT.slots[19] = V(&GetArgument);
    gObjectVT.slots[61] = V(&GetObjectInfo);
    gObjectVT.slots[89] = V(&GetTreeOwner);
    gResolverVT.slots[7] = V(&Resolve);
    gPersonVT.slots[1] = V(&AddRef);
    gPersonVT.slots[2] = V(&Release);
    gPersonVT.slots[11] = V(&SetPersonData);
    gInfoVT.slots[28] = V(&DataId);
    gTreeOwnerVT.slots[11] = V(&TreeGroup);
    gModelVT.slots[4] = V(&ModelSlot4);
    gModelVT.slots[8] = V(&ModelSlot8);
    gStateVT.slots[49] = V(&LightingManager);
    gLightingVT.slots[14] = V(&SetStrength);
    gFaceVT.slots[120] = V(&GetOwner);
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
void PutWord(unsigned at, uint16_t v) { std::memcpy(gW.param + at, &v, 2); }
void PutPointer(uint32_t offset, const void *p) { std::memcpy(gW.object + offset, &p, 4); }

enum class Body { Light, Outfit };

// The world for one case: every draw from the case's own generator, the same on both sides.
void Build(uint32_t seed, Body body)
{
    std::mt19937 rng(seed * 2 + (body == Body::Outfit));
    World &w = gW;
    std::memset(w.object, 0xcd, sizeof(w.object));
    w.vbtable[0] = -4;
    w.vbtable[1] = 0x138;
    w.vbtable[2] = 0x140; // the cIObject face at +0x144
    PutPointer(0, nullptr);
    PutPointer(4, w.vbtable);
    PutPointer(0x88, &w.owner);
    PutPointer(0x144, gFaceVT.slots);

    Init(w.elem, gElemVT.slots, 11);
    Init(w.globals, gGlobalsVT.slots, 12);
    Init(w.objectTable, gObjectTableVT.slots, 13);
    Init(w.owner, gObjectVT.slots, 14);
    Init(w.resolver, gResolverVT.slots, 15);
    Init(w.stateService, gStateVT.slots, 16);
    Init(w.lighting, gLightingVT.slots, 17);
    for (unsigned k = 0; k < kTargets; ++k) {
        Init(w.targets[k], gObjectVT.slots, 20 + k);
        Init(w.persons[k], gPersonVT.slots, 30 + k);
        Init(w.infos[k], gInfoVT.slots, 40 + k);
        Init(w.treeOwners[k], gTreeOwnerVT.slots, 50 + k);
    }
    for (unsigned k = 0; k < kModels; ++k) Init(w.models[k], gModelVT.slots, 60 + k);

    for (auto &b : w.param) b = uint8_t(rng());
    static const uint16_t kIds[] = {0, 1, 5, 0x7fff, 0x8000, 0xffff, 0xfffe, 0x1234, 0x8001};
    w.stackId = Word(rng, Chance(rng, 50) ? Pick(rng, kIds) : uint16_t(rng()));
    for (auto &r : w.resolved) r = Word(rng, Chance(rng, 50) ? Pick(rng, kIds) : uint16_t(rng()));
    w.resolveCall = 0;
    w.findCall = 0;
    for (unsigned k = 0; k < kTargets; ++k) {
        w.dataId[k] = rng();
        w.group[k] = rng();
        w.modelAnswer[k] = rng();
    }

    if (body == Body::Light) {
        // flags (+5), the value word (+9), the percent byte (+0xb), the name byte (+0xc); the owner's arguments
        static const uint8_t kFlags[] = {0, 1, 2, 3, 0xfc, 0xfd, 0xfe, 0xff};
        w.param[5] = Chance(rng, 80) ? Pick(rng, kFlags) : uint8_t(rng());
        static const uint16_t kValues[] = {0, 1, 10, 299, 300, 301, 0xffff, 0x8000, 0x7fff, 0x12c, 0x100};
        PutWord(9, Chance(rng, 85) ? Pick(rng, kValues) : uint16_t(rng()));
        static const uint8_t kPercents[] = {0, 1, 50, 99, 100, 101, 0xff, 0x80, 0x7f, 33};
        w.param[0xb] = Chance(rng, 85) ? Pick(rng, kPercents) : uint8_t(rng());
        static const uint8_t kNames[] = {0xff, 0xff, 0xff, 0x7f, 0x80, 0xfe, 0, 1, 0x81};
        w.param[0xc] = Chance(rng, 85) ? Pick(rng, kNames) : uint8_t(rng());
        static const uint16_t kArguments[] = {0xffff, 0, 1, 99, 100, 101, 299, 300, 301, 0x8000, 0x7fff, 10, 50};
        for (auto &a : w.arguments) a = Word(rng, Chance(rng, 85) ? Pick(rng, kArguments) : uint16_t(rng()));
        static const char *const kTexts[] = {"", "Lamp", "a", "Ceiling light 2", "x y"};
        w.text = Pick(rng, kTexts);
        // the target, then the stack object
        w.findAnswers[0] = Chance(rng, 88) ? &w.targets[rng() % kTargets] : nullptr;
        w.findAnswers[1] = Chance(rng, 85) ? &w.targets[rng() % kTargets] : nullptr;
        for (unsigned k = 0; k < kTargets; ++k) {
            w.hasPerson[k] = false;
            w.modelOut[k] = Chance(rng, 85) ? &w.models[rng() % kModels] : nullptr;
        }
    } else {
        // flags (+4): single bits, their pairs and the source order's combinations
        static const uint8_t kFlags[] = {0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 3, 0x41, 0x42, 0x43, 0x44, 0x2c,
                                         0x7f, 0xff, 0x18, 0x45, 0x60, 0x0c};
        w.param[4] = Chance(rng, 75) ? Pick(rng, kFlags) : uint8_t(rng());
        static const uint8_t kIndices[] = {0, 1, 0x7f, 0x80, 0xff};
        if (Chance(rng, 50)) w.param[0xc] = Pick(rng, kIndices);
        static const uint16_t kArguments[] = {0xffff, 0, 1, 0x8000, 0x7fff, 0x1234};
        for (auto &a : w.arguments) a = Word(rng, Chance(rng, 85) ? Pick(rng, kArguments) : uint16_t(rng()));
        w.text = "";
        // the target, then the stack object
        w.findAnswers[0] = Chance(rng, 90) ? &w.targets[rng() % kTargets] : nullptr;
        w.findAnswers[1] = Chance(rng, 80) ? &w.targets[rng() % kTargets] : nullptr;
        for (unsigned k = 0; k < kTargets; ++k) {
            w.hasPerson[k] = Chance(rng, 85);
            // a person always has a component (without one both sides call through null: the original's bug)
            w.modelOut[k] = w.hasPerson[k] || Chance(rng, 50) ? &w.models[rng() % kModels] : nullptr;
        }
    }
}

struct Outcome {
    int32_t ret = 0x100;
    int32_t thrown = -1;
    bool trapped = false;
    std::vector<uint32_t> log;
    std::vector<int32_t> refs;
};

using Fn = int32_t(__thiscall *)(void *, void *, const uint8_t *);

Outcome Run(uint32_t seed, Body body, Fn original)
{
    Build(seed, body);
    gLog.clear();
    Outcome o;
    try {
        if (original) o.ret = original(gW.object, &gW.elem, gW.param);
        else if (body == Body::Light)
            o.ret = nTSSG::cObjectPrimitivesBodies::ChangeLight(gW.object, nullptr, &gW.elem, gW.param);
        else o.ret = nTSSG::cObjectPrimitivesBodies::ChangeOutfit(gW.object, nullptr, &gW.elem, gW.param);
    } catch (short code) {
        o.thrown = code;
    } catch (TrapHit &) {
        o.trapped = true;
    }
    o.log = gLog;
    for (unsigned k = 0; k < kTargets; ++k) o.refs.push_back(gW.persons[k].refs);
    for (const Based &b : gW.models) o.refs.push_back(b.base.refs);
    return o;
}

bool Has(const Outcome &o, uint32_t tag)
{
    for (uint32_t word : o.log)
        if ((word & 0xf0000000u) == 0xe0000000u && (word >> 8 & 0xfffff) == tag) return true;
    return false;
}

void Compare(difftest::Context &ctx, uint32_t seed, const Outcome &a, const Outcome &b, unsigned &failures)
{
    ++ctx.cases;
    if (a.trapped || b.trapped) {
        ctx.Fail("seed %u: an unexpected slot was called (original %d, ours %d)", seed, int(a.trapped), int(b.trapped));
        ++failures;
    } else if (a.ret != b.ret || a.thrown != b.thrown) {
        ctx.Fail("seed %u: answer %d / thrown %d, ours %d / %d", seed, a.ret, a.thrown, b.ret, b.thrown);
        ++failures;
    } else if (a.log != b.log) {
        size_t at = 0;
        while (at < a.log.size() && at < b.log.size() && a.log[at] == b.log[at]) ++at;
        ctx.Fail("seed %u: event log differs at word %u (%08x, ours %08x)", seed, unsigned(at),
                 at < a.log.size() ? a.log[at] : 0u, at < b.log.size() ? b.log[at] : 0u);
        ++failures;
    } else if (a.refs != b.refs) {
        ctx.Fail("seed %u: reference counts differ", seed);
        ++failures;
    }
}

struct Fixture {
    drawfx::Cells cells;
    shape::StandIn loadText{0x1d0df0,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(
                                &cTSString::Construct),
                            &StandLoadText};
    Fixture()
    {
        BuildTables();
        cells.Set(0x10cc288, &gW.globals);      // TSGlobals: the simulator's globals
        cells.Set(0x10cc458, &gW.stateService); // GetCachedStateService
        gLog.reserve(1024);
    }
};

} // namespace

// Verifies (lane 261126j): nTSSG::cObject's ChangeLight 0x267990.
DIFF_TEST(SG_ObjectChangeLight, 0x267990)
{
    Fixture fixture;
    const Fn original = ctx.Original<Fn>(0x267990);
    // every path, reached by ours: done, each throw (0x17, 0xa, 0x4d, 0x4c), a name loaded, an argument read, a
    // value / percent default taken
    unsigned reached[8] = {};
    unsigned failures = 0;
    for (uint32_t seed = 0; seed < 6000 && failures < 5; ++seed) {
        const Outcome a = Run(seed, Body::Light, original);
        const Outcome b = Run(seed, Body::Light, nullptr);
        if (b.ret == 1) ++reached[0];
        if (b.thrown == 0x17) ++reached[1];
        if (b.thrown == 0x0a) ++reached[2];
        if (b.thrown == 0x4d) ++reached[3];
        if (b.thrown == 0x4c) ++reached[4];
        if (b.ret == 1 && Has(b, 0x300)) ++reached[5];
        if (b.ret == 1 && Has(b, 0x80 + 19)) ++reached[6];
        if (b.ret == 1 && !Has(b, 0x80 + 19)) ++reached[7];
        Compare(ctx, seed, a, b, failures);
    }
    for (unsigned i = 0; i < 8; ++i)
        if (!reached[i]) ctx.Fail("path %u never reached", i);
}

// Verifies (lane 261126j): nTSSG::cObject's ChangeOutfit 0x267c50.
DIFF_TEST(SG_ObjectChangeOutfit, 0x267c50)
{
    Fixture fixture;
    const Fn original = ctx.Original<Fn>(0x267c50);
    // every path, reached by ours: done, each throw (0x32, 0x1c), the data id, the arguments, person data cleared,
    // the component applied, an index resolved
    unsigned reached[8] = {};
    unsigned failures = 0;
    for (uint32_t seed = 0; seed < 6000 && failures < 5; ++seed) {
        const Outcome a = Run(seed, Body::Outfit, original);
        const Outcome b = Run(seed, Body::Outfit, nullptr);
        if (b.ret == 1) ++reached[0];
        if (b.thrown == 0x32) ++reached[1];
        if (b.thrown == 0x1c) ++reached[2];
        if (Has(b, 0xb0 + 28)) ++reached[3];
        if (b.ret == 1 && Has(b, 0x80 + 19)) ++reached[4];
        if (Has(b, 0xc0 + 11)) ++reached[5];
        if (Has(b, 0xd0 + 4)) ++reached[6];
        if (b.ret == 1 && (gW.param[4] & 4)) ++reached[7];
        Compare(ctx, seed, a, b, failures);
    }
    for (unsigned i = 0; i < 8; ++i)
        if (!reached[i]) ctx.Fail("path %u never reached", i);
}
