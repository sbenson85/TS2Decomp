// Fixture of nGZSceneDBAnim::cActiveAnimLoco's difftests (lane 261121g, row AN-6e; src/sg/cActiveAnimLoco.h). It builds
// on tests/anim_active_fixture.h (aafx: the sides, the allocators, the evfx fakes) and adds:
//   - the object's own buffer (gLoco, 0x140 bytes: the object is 0x114, past aafx's gObj);
//   - its own fakes, gL (ids 0x700 + i), and shells (gLs): an object whose vtable forwards slot S to fake
//     base + S / 32, slot S % 32 (so the cycles' 62 slots can be logged), its +4 a vbptr to its own row (gLsRow) whose
//     word 1 leads to its unknown fake (AddRef, Release);
//   - the cycles (cILocoCycle faces: shells kCyc0 + i) and the slot objects (+0xa0: shells kObj0 + i);
//   - fakes' answers by call (gAns: a slot answers its four words in turn, so a second ask can differ);
//   - the callees stood in on both sides (tests/code_patch.h): cActiveAnim's constructor, destructor and
//     ClearChannels, each logged with what it sees of the object; those that may throw count toward evfx::gThrowAt;
//   - the object's primary vtable copy (gLocoVt): the image's slots, or recorders for slots 9 and 10;
//   - for the small bodies (part b): the +0x44 tables (shells kTab0 + i), the cycles' further slots (CycleSlots),
//     probes logged at every fake call (Probe, Arm), the floating-point environment (FpEnv, FpScope), and the vtable
//     copies the bodies are called through (BodyTables);
//   - for the adders and face slot 0 (tests/anim_active_loco_add.cpp): the framework fake (kFw), the face-slot-0 set's
//     fakes and shells (kXU, kQU, kQF, sX, sQ, sQF), its target (kOF) and the further fakes kY and kZ;
//   - the helpers the part b tests share (out words, Drawn floats and bytes, spare vectors, vector changes).
#pragma once
#include "anim_active_fixture.h"
#include "code_patch.h"
#include "sg/cActiveAnimLoco.h"
#include "vtable_faces.h"

#include <bit>
#include <float.h>
#include <xmmintrin.h>

// The base's destructor, ClearChannels and QueryInterface as our derived class calls them (directly, not through
// cActiveAnimAdapters): the stand-ins patch these bodies on our side (lane 261122k).
#pragma comment(linker, "/alternatename:_LOCOFX_cActiveAnim_Destructor=??1cActiveAnim@nGZSceneDBAnim@@UAE@XZ")
#pragma comment(linker, "/alternatename:_LOCOFX_cActiveAnim_ClearChannels=?ClearChannels@cActiveAnim@nGZSceneDBAnim@@UAEXE@Z")
#pragma comment(linker, "/alternatename:_LOCOFX_cActiveAnim_QueryInterface=?QueryInterface@cActiveAnim@nGZSceneDBAnim@@UAE_NIPAPAX@Z")
extern "C" const uint8_t LOCOFX_cActiveAnim_Destructor, LOCOFX_cActiveAnim_ClearChannels, LOCOFX_cActiveAnim_QueryInterface;

// Our class's tables (the compiler's, src/sg/cActiveAnimLoco.h) and the image's of the same face (tests/vtable_faces.h):
// the class's four vtables and three vbtables, and cIActiveAnimLoco's own three, which the most-derived constructor
// stores while it builds the virtual bases.
#define LOCOFX_TABLES(X)                                                                                                  \
    X(LocoVt, "??_7cActiveAnimLoco@nGZSceneDBAnim@@6BcActiveAnim@1@@", 0xe64da8)                                            \
    X(LocoVtUnknown, "??_7cActiveAnimLoco@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64dfc)                                      \
    X(LocoVtFace, "??_7cActiveAnimLoco@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe64e0c)                                       \
    X(LocoVtPart, "??_7cActiveAnimLoco@nGZSceneDBAnim@@6BcIActiveAnimLoco@1@@", 0xe64e5c)                                   \
    X(LocoVbt, "??_8cActiveAnimLoco@nGZSceneDBAnim@@7BcActiveAnim@1@@", 0xe64e64)                                           \
    X(LocoVbtFace, "??_8cActiveAnimLoco@nGZSceneDBAnim@@7BcIActiveAnim@1@@", 0xe64e74)                                      \
    X(LocoVbtPart, "??_8cActiveAnimLoco@nGZSceneDBAnim@@7BcIActiveAnimLoco@1@@", 0xe64e7c)                                  \
    X(LocoIPart, "??_7cIActiveAnimLoco@nGZSceneDBAnim@@6B@", 0xe64d3c)                                                      \
    X(LocoIUnknown, "??_7cIActiveAnimLoco@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64d48)                                      \
    X(LocoIFace, "??_7cIActiveAnimLoco@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe64d58)
VTFACES_TABLES(LOCOFX_TABLES);

namespace locofx {

using namespace aafx;
using nGZSceneDBAnim::cActiveAnimLoco;
using LocoA = nGZSceneDBAnim::cActiveAnimLocoAdapters;

// A dumped word that is one of our tables is recorded as the image's of the same face (the base's through aafx).
inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(LOCOFX_TABLES, w, aafx::VtWord(w)); }

constexpr uint32_t kVTable = 0xe64da8, kVTableFace = 0xe64e0c, kVTablePart = 0xe64e5c, kVbTable = 0xe64e64;
constexpr uint32_t kVTableUnknown = 0xe64dfc;
constexpr unsigned kLocoSlots = 20, kFaceSlotsLoco = 19;
constexpr uint32_t kNoTime = 0x80000100u;

enum : uint32_t { evStand = 0x6e00, evPrimary = 0x6e01, evAnswer = 0x6e02 };

alignas(16) inline uint8_t gLoco[0x140];

// ---- the fakes ----
constexpr unsigned kCycles = 6, kObjects = 6, kTables = 2;
enum : unsigned {
    kCyc0 = 0,                       // per cycle 3 fakes: its slots 0-31, its slots 32-63, its unknown
    kObjU0 = kCyc0 + 3 * kCycles,    // the slot objects' unknowns
    kTab0 = kObjU0 + kObjects,       // the +0x44 tables (FindCyclePair's)
    // the cycle adders' and the update's (tests/anim_active_loco_add.cpp)
    kFw = kTab0 + kTables, // the framework (GetClassObject, slot 3)
    kXU = kFw + 1,         // X's unknowns (two: its row's word 1 leads to either)
    kQU = kXU + 2,         // the set's unknown
    kQF = kQU + 1,         // the set's faces (two, each a low and a high fake)
    kOF = kQF + 4,         // the object's face's slots 12 and 13
    kY = kOF + 1,          // the face's slot 13 answer (its slot 10: Z)
    kZ = kY + 1,           // the target
    kL = kZ + 1
};
inline Fake gL[kL];
inline uint32_t gAns[kL][kFakeSlots][4]; // a fake's answers by slot, in turn (gAsk counts the asks)
inline uint32_t gAsk[kL][kFakeSlots];
inline uint32_t Answer(Fake *self, unsigned slot, const uint32_t *)
{
    const unsigned f = unsigned(self - gL);
    const uint32_t r = gAns[f][slot][gAsk[f][slot]++ & 3];
    Ev(evAnswer), Ev(r);
    return r;
}
inline unsigned CycLo(unsigned c) { return kCyc0 + 3 * c; }
inline unsigned CycUnk(unsigned c) { return kCyc0 + 3 * c + 2; }

// ---- the shells ----
enum : unsigned {
    sCyc0 = 0,
    sObj0 = sCyc0 + kCycles,
    sTab0 = sObj0 + kObjects,
    sX = sTab0 + kTables, // the face's slot 12 answer
    sQ = sX + 1,          // the set
    sQF = sQ + 1,         // the set's faces (two)
    kLs = sQF + 2
};
constexpr unsigned kLsSlots = 64;
alignas(16) inline uint8_t gLsArea[kLs * 16];
inline void *gLsVt[kLs][kLsSlots];
inline unsigned gLsFake[kLs];
inline int32_t gLsRow[kLs][4];
inline uint8_t *Ls(unsigned s) { return gLsArea + 16 * s; }
inline uint8_t *Cycle(unsigned c) { return Ls(sCyc0 + c); }
inline uint8_t *Object(unsigned o) { return Ls(sObj0 + o); }
inline uint8_t *Table(unsigned t) { return Ls(sTab0 + t); }

inline Fake *LFakeOf(const void *p, unsigned high)
{
    const uintptr_t at = uintptr_t(p) - uintptr_t(gLsArea);
    if (at >= sizeof(gLsArea) || at % 16) {
        std::fprintf(stderr, "locofx: a call on %p, not a shell\n", p);
        std::abort();
    }
    return &gL[gLsFake[at / 16] + high];
}
template <unsigned S> struct LFwd {
    static uint32_t __fastcall F0(void *s, void *) { return Slot(LFakeOf(s, S / 32), S % 32); }
    static uint32_t __fastcall F1(void *s, void *, uint32_t a) { return Slot(LFakeOf(s, S / 32), S % 32, a); }
    static uint32_t __fastcall F2(void *s, void *, uint32_t a, uint32_t b) { return Slot(LFakeOf(s, S / 32), S % 32, a, b); }
    static uint32_t __fastcall F3(void *s, void *, uint32_t a, uint32_t b, uint32_t c)
    {
        return Slot(LFakeOf(s, S / 32), S % 32, a, b, c);
    }
    static float __fastcall FF(void *s, void *) { return Slot<float>(LFakeOf(s, S / 32), S % 32); }
};
#define LOCO_F0(S) ShellSlot{S, reinterpret_cast<void *>(&LFwd<S>::F0)}
#define LOCO_F1(S) ShellSlot{S, reinterpret_cast<void *>(&LFwd<S>::F1)}
#define LOCO_F3(S) ShellSlot{S, reinterpret_cast<void *>(&LFwd<S>::F3)}
#define LOCO_FF(S) ShellSlot{S, reinterpret_cast<void *>(&LFwd<S>::FF)}

// Shell s forwarding to fakes base and base + 1 (the slots given, the rest unset: a call there faults), its vbptr at +4
// with word 1 leading to fake `unknown`.
inline void LShell(unsigned s, unsigned base, unsigned unknown, std::initializer_list<ShellSlot> slots)
{
    gLsFake[s] = base;
    for (unsigned i = 0; i < kLsSlots; ++i) gLsVt[s][i] = nullptr;
    for (const ShellSlot &x : slots) gLsVt[s][x.slot] = x.fn;
    PutP(Ls(s), gLsVt[s]);
    gLsRow[s][0] = -4;
    gLsRow[s][1] = int32_t(P(&gL[unknown]) - P(Ls(s) + 4));
    gLsRow[s][2] = gLsRow[s][3] = 0;
    PutP(Ls(s) + 4, gLsRow[s]);
}

// ---- the stand-ins (both sides) ----
inline void Stand(uint32_t what) { Ev(evStand), Ev(what); }
inline void Counted()
{
    if (++gCalls == gThrowAt) {
        Ev(evThrow);
        throw 7;
    }
}
// (our class's tables recorded as the image's of the same face: VtWord)
inline void DumpWords(const uint8_t *at, uint32_t bytes)
{
    for (uint32_t i = 0; i < bytes; i += 4) Ev(Rec(VtWord(Word(at + i))));
}
// cActiveAnim::Construct (0xa288f0) and Destruct (0xa289f0): logged with the object as they see it; they write marker
// words (the base's vtables and members) so what the class writes after them shows.
inline void BaseMarks(void *self, uint32_t mark)
{
    uint8_t *const obj = static_cast<uint8_t *>(self);
    Put(obj, mark);
    for (uint32_t i = 8; i < 0x34; i += 4) Put(obj + i, mark + i);
    const int32_t *const row = static_cast<const int32_t *>(Ptr(Word(obj + 4)));
    Put(obj + 4 + row[1], mark + 1), Put(obj + 4 + row[2], mark + 2);
}
// gPartRow (word 1, 0: off): the base relays the part's vbptr (+0x110) to gRow[1], a row whose word 1 differs from the
// face's (the factory must take the part through the object's word 3, then the part's own row).
inline int32_t gPartRow = 0;
inline void *__fastcall StandBaseConstruct(void *self, void *, uint32_t flag)
{
    Stand(1), Ev(Rec(P(self))), Ev(flag);
    DumpWords(static_cast<uint8_t *>(self), 0x114); // the vbptrs and interface vtables the class stored before it
    Counted();
    BaseMarks(self, 0xba5e0000);
    if (gPartRow) {
        gRow[1][0] = -4, gRow[1][1] = gPartRow, gRow[1][2] = gRow[1][3] = 0;
        PutP(static_cast<uint8_t *>(self) + 0x110, gRow[1]);
    }
    return self;
}
inline void __fastcall StandBaseDestruct(void *self, void *)
{
    // the deletes so far: the deleting destructor destructs before it deletes
    Stand(2), Ev(Rec(P(self))), Ev(gDeletes ? uint32_t(gDeletes->Count()) : 0xffffffffu);
    DumpWords(static_cast<uint8_t *>(self), 0x114);
    BaseMarks(self, 0xdead0000);
}
// cActiveAnim's ClearChannels (0xa28ef0, this the base's face place, object + 0x40; the argument a byte): logged with
// the object's members; may throw; then runs gClearChange (a change of the object the class re-reads after it).
inline void (*gClearChange)() = nullptr;
inline void __fastcall StandClear(void *face, void *, uint32_t release)
{
    Stand(3), Ev(Rec(P(face))), Ev(release & 0xff);
    DumpWords(static_cast<uint8_t *>(face) - 0x40, 0x114);
    Counted();
    if (gClearChange) gClearChange();
}

// The object's primary vtable copy: the image's slots, slots 9 and 10 recorders (gRecordPrimary) that log the object.
// The slot 10 recorders may store a cycle (or null) into +0x44 (gLateCycle: -2 none, -1 null, else a cycle): what
// ClearChannels and the destructor read after them.
inline int gLateCycle = -2;
inline void LateChange()
{
    if (gLateCycle >= -1) PutP(gSelf + 0x44, gLateCycle >= 0 ? Cycle(unsigned(gLateCycle)) : nullptr);
}
inline void *gLocoVt[kLocoSlots];
inline uint32_t __fastcall PrimaryRecorder9(void *self, void *)
{
    Ev(evPrimary), Ev(9), Ev(Rec(P(self)));
    DumpWords(static_cast<uint8_t *>(self) + 0x34, 0x14);
    Counted();
    return 0x9999;
}
inline uint32_t __fastcall PrimaryRecorder10(void *self, void *)
{
    Ev(evPrimary), Ev(10), Ev(Rec(P(self)));
    DumpWords(static_cast<uint8_t *>(self) + 0x40, 8);
    Counted();
    LateChange();
    return 0x1010;
}
// gLocoVtAlt: the same, but slot 10 logged as 11; with gSwapAt9 the slot 9 recorder puts it at the object's +0 (the
// body must read the vtable again for slot 10).
inline void *gLocoVtAlt[kLocoSlots];
inline bool gSwapAt9 = false;
inline uint32_t __fastcall PrimaryRecorder10Alt(void *self, void *)
{
    Ev(evPrimary), Ev(11), Ev(Rec(P(self)));
    Counted();
    LateChange();
    return 0x1111;
}
inline uint32_t __fastcall PrimaryRecorder9Swap(void *self, void *)
{
    const uint32_t r = PrimaryRecorder9(self, nullptr);
    if (gSwapAt9) PutP(self, gLocoVtAlt);
    return r;
}
inline void LocoTable()
{
    for (unsigned i = 0; i < kLocoSlots; ++i) gLocoVt[i] = ImageSlot(kVTable, i);
    gLocoVt[9] = reinterpret_cast<void *>(&PrimaryRecorder9Swap);
    gLocoVt[10] = reinterpret_cast<void *>(&PrimaryRecorder10);
    for (unsigned i = 0; i < kLocoSlots; ++i) gLocoVtAlt[i] = gLocoVt[i];
    gLocoVtAlt[10] = reinterpret_cast<void *>(&PrimaryRecorder10Alt);
}

// The change a ClearChannels stand-in makes (gClearChange): a cycle (or null) stored into +0x44 (gChangeCycle: -2 none,
// -1 null, else a cycle), and the object's +0 set to the recorders' table (gChangeVt).
inline int gChangeCycle = -2;
inline bool gChangeVt = false;
inline void ChangeMembers()
{
    if (gChangeCycle >= -1) PutP(gSelf + 0x44, gChangeCycle >= 0 ? Cycle(unsigned(gChangeCycle)) : nullptr);
    if (gChangeVt) PutP(gSelf, gLocoVt);
}
// After the n-th fake call (gMutateAt, counted from 1 by gMutateCalls), a cycle (or null) is stored into +0x44
// (gMutateCycle as gLateCycle): what a later re-read of +0x44 (the destructor's release after the slot objects') sees.
inline uint32_t gMutateAt = 0, gMutateCalls = 0;
inline int gMutateCycle = -2;
inline void MutateAtNth()
{
    if (++gMutateCalls == gMutateAt && gMutateCycle >= -1)
        PutP(gSelf + 0x44, gMutateCycle >= 0 ? Cycle(unsigned(gMutateCycle)) : nullptr);
}
struct Change {
    int cycle = -2, late = -2, mutateCycle = -2;
    uint32_t mutateAt = 0;
    bool vt = false, swap = false;
};
inline Change DrawChange(std::mt19937 &rng)
{
    Change c;
    if (rng() % 3 == 0) c.cycle = rng() % 3 == 0 ? -1 : int(rng() % kCycles);
    c.vt = rng() % 2;
    c.swap = c.vt && rng() % 2;
    if (c.vt && rng() % 2) c.late = rng() % 4 == 0 ? -1 : int(rng() % kCycles);
    if (rng() % 2) {
        c.mutateAt = 1 + rng() % 16;
        c.mutateCycle = rng() % 4 == 0 ? -1 : int(rng() % kCycles);
    }
    return c;
}
inline void SetChange(const Change &c)
{
    gChangeCycle = c.cycle, gChangeVt = c.vt, gSwapAt9 = c.swap, gLateCycle = c.late;
    gClearChange = &ChangeMembers;
    gMutateAt = c.mutateAt, gMutateCycle = c.mutateCycle, gMutateCalls = 0;
    gMutate = c.mutateAt ? &MutateAtNth : nullptr;
}

// The stand-ins of one test (constructed before the side runs, removed after).
struct Stands {
    shape::StandIn baseConstruct{0xa288f0, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnim_Constructor), &StandBaseConstruct};
    shape::StandIn baseDestruct{0xa289f0, const_cast<uint8_t *>(&LOCOFX_cActiveAnim_Destructor), &StandBaseDestruct};
    shape::StandIn clear{0xa28ef0, const_cast<uint8_t *>(&LOCOFX_cActiveAnim_ClearChannels), &StandClear};
};

// ---- the bodies under test ----
struct LocoBodies {
    void *construct, *destruct, *deleting, *create, *clear;
};
inline LocoBodies gLo[2];
inline void LoadLoco(difftest::Context &ctx)
{
    LocoBodies &o = gLo[0];
    o.construct = ctx.Original<void *>(0x9f98b0), o.destruct = ctx.Original<void *>(0x9f9a30);
    o.deleting = ctx.Original<void *>(0x9f9b10), o.create = ctx.Original<void *>(0x9faad0);
    o.clear = ctx.Original<void *>(0x9fda40);
    // Ours: the compiler's constructor (the hook's alias), the class's Create, and the hooks' adapters (the face's body
    // takes `this` at the face, as after the image's vtordisp thunk).
    LocoBodies &u = gLo[1];
    u.construct = const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimLoco_Constructor);
    u.destruct = reinterpret_cast<void *>(&LocoA::Destruct);
    u.deleting = reinterpret_cast<void *>(&LocoA::DeletingDestructor);
    u.create = reinterpret_cast<void *>(&cActiveAnimLoco::Create);
    u.clear = reinterpret_cast<void *>(&LocoA::ClearChannels);
}
inline const LocoBodies &Lo() { return gLo[gSide]; }

// The face's vtable copy (gLocoFaceVt): the image's thunks on both sides, our bodies behind the same adjustment on ours.
inline void *gLocoFaceVt[kFaceSlotsLoco];
inline void *LocoAdjusted(void *face)
{
    uint8_t *const f = static_cast<uint8_t *>(face);
    return f - Word(f - 4);
}
inline void __fastcall OursLocoClear(void *f, void *, uint32_t r) { LocoA::ClearChannels(LocoAdjusted(f), nullptr, r); }
inline void __fastcall OursLocoAddTime(void *f, void *, int32_t delta) { LocoA::AddTime(LocoAdjusted(f), nullptr, delta); }
inline void LocoFaceTable(int side)
{
    for (unsigned i = 0; i < kFaceSlotsLoco; ++i) gLocoFaceVt[i] = ImageSlot(kVTableFace, i);
    if (side) {
        gLocoFaceVt[1] = reinterpret_cast<void *>(&OursLocoAddTime);
        gLocoFaceVt[11] = reinterpret_cast<void *>(&OursLocoClear);
    }
}

// ---- the side's start ----
inline void StartLoco(int side)
{
    StartActive(side);
    gSelf = gLoco;
    std::memset(gLoco, 0, sizeof(gLoco));
    for (unsigned i = 0; i < kL; ++i) gL[i].Reset(0x700 + i);
    std::memset(gAns, 0, sizeof(gAns));
    std::memset(gAsk, 0, sizeof(gAsk));
    std::memset(gLsArea, 0, sizeof(gLsArea));
    svcfx::AddRange(gLoco, sizeof(gLoco), 0x18000000);
    svcfx::AddRange(gL, sizeof(gL), 0x19000000);
    svcfx::AddRange(gLsArea, sizeof(gLsArea), 0x1a000000);
    svcfx::AddRange(gLsVt, sizeof(gLsVt), 0x1b000000);
    svcfx::AddRange(gLsRow, sizeof(gLsRow), 0x1c000000);
    svcfx::AddRange(gLocoVt, sizeof(gLocoVt), 0x1d000000);
    svcfx::AddRange(gLocoFaceVt, sizeof(gLocoFaceVt), 0x1e000000);
    svcfx::AddRange(gLocoVtAlt, sizeof(gLocoVtAlt), 0x1f000000);
    gClearChange = nullptr, gChangeCycle = -2, gChangeVt = false, gSwapAt9 = false, gLateCycle = -2;
    gMutate = nullptr, gMutateAt = gMutateCalls = 0, gMutateCycle = -2, gPartRow = 0;
    LocoTable();
    LocoFaceTable(side);
    for (unsigned c = 0; c < kCycles; ++c) {
        // a cycle: slot 2 Clear, slot 34 (as the high fake's 2) whether it stays
        LShell(sCyc0 + c, CycLo(c), CycUnk(c), {LOCO_F0(2), LOCO_F0(34)});
        gL[CycLo(c)].Set(2, ""), gL[CycLo(c)].noThrow[2] = false;
        gL[CycLo(c) + 1].Set(2, "", 0, &Answer), gL[CycLo(c) + 1].noThrow[2] = false;
    }
    for (unsigned o = 0; o < kObjects; ++o) LShell(sObj0 + o, kObjU0 + o, kObjU0 + o, {});
}

// The object's vbptr row (gRow[0], at gSelf + 4): word 1 to the unknown at `unknown`, word 2 to the face at `face`,
// word 3 to the part at `part` (offsets from the object).
struct Layout {
    int32_t unknown = 0xf8, face = 0x100, part = 0x10c;
};
inline Layout DrawLayout(std::mt19937 &rng)
{
    Layout l;
    if (rng() % 3 == 0) l.unknown += 4 * int32_t(rng() % 3);
    if (rng() % 3 == 0) l.face = l.unknown + 8 + 4 * int32_t(rng() % 3);
    if (rng() % 3 == 0) l.part = l.face + 8 + 4 * int32_t(rng() % 4);
    return l;
}
inline bool Shifted(const Layout &l) { return l.unknown != 0xf8 || l.face != 0x100 || l.part != 0x10c; }
inline void LayObjectRow(const Layout &l)
{
    gRow[0][0] = -4;
    gRow[0][1] = l.unknown - 4;
    gRow[0][2] = l.face - 4;
    gRow[0][3] = l.part - 4;
    PutP(gSelf + 4, gRow[0]);
}

// The members a case lays: the cycles' vector (count entries, room more; each a cycle index, kCycles for null), +0x44
// (a cycle or null), the slot objects (each an object index or null).
struct Members {
    unsigned count = 0, room = 0;
    uint8_t cycles[8] = {};
    int cycle = -1;
    int objects[kLocoSlots];
};
inline Members DrawMembers(std::mt19937 &rng)
{
    Members m;
    const unsigned pick = rng() % 6;
    m.count = pick == 0 ? 0 : pick == 1 ? 8 : rng() % 6;
    m.room = rng() % 3 == 0 ? 0 : rng() % 3;
    if (m.count + m.room > 8) m.room = 8 - m.count;
    for (unsigned i = 0; i < m.count; ++i) m.cycles[i] = uint8_t(rng() % kCycles);
    m.cycle = rng() % 3 == 0 ? -1 : int(rng() % kCycles);
    const unsigned fillPick = rng() % 4;
    for (int &o : m.objects)
        o = fillPick == 0 ? -1 : fillPick == 1 ? int(rng() % kObjects) : rng() % 2 ? int(rng() % kObjects) : -1;
    return m;
}
inline void LayMembers(std::mt19937 &fill, const Members &m)
{
    LayVector(gSelf + 0x34, fill, m.count, m.room, [&](unsigned i) { return P(Cycle(m.cycles[i])); });
    PutP(gSelf + 0x44, m.cycle >= 0 ? Cycle(unsigned(m.cycle)) : nullptr);
    for (unsigned i = 0; i < kLocoSlots; ++i)
        PutP(gSelf + 0xa0 + 4 * i, m.objects[i] >= 0 ? Object(unsigned(m.objects[i])) : nullptr);
}
// A cycle's slot 34 answers (4 in turn): 0, 1, or a word with junk above a drawn byte.
inline void DrawKeeps(std::mt19937 &rng)
{
    for (unsigned c = 0; c < kCycles; ++c)
        for (uint32_t &a : gAns[CycLo(c) + 1][2]) {
            const unsigned k = rng() % 4;
            a = k == 0 ? 0 : k == 1 ? 1 : k == 2 ? (rng() & 0xffffff00u) : rng();
        }
}

// ---- the small bodies (part b) ----
// Probes: what every fake call (through gMutate: after the call's log, before the case's change) shows of the out
// words and the members a body stores around its calls. Each range logged as words (as records), or as one byte.
struct ProbeRange {
    const void *at;
    uint32_t bytes;
};
constexpr unsigned kProbes = 10;
inline ProbeRange gLocoProbe[kProbes];
inline unsigned gLocoProbes = 0;
inline void (*gLocoChange)() = nullptr; // the case's change, after the probes (gLocoCalls: the calls so far, from 1)
inline uint32_t gLocoCalls = 0;
// A counted reference's own call (AddRef or Release on a fake whose slots 1 and 2 are RefCall): the vector changes skip
// these, since a container's own element copies (its grow, its push) are not the body's reads.
inline bool gRefCall = false, gLocoRef = false;
inline bool gVecDone = false; // ChangeVector's change made (its kind 1 only with an entry to replace)
inline uint32_t RefCall(Fake *self, unsigned slot, const uint32_t *)
{
    gRefCall = true;
    return uint32_t(slot == 1 ? ++self->refs : --self->refs);
}
inline void Probe(const void *at, uint32_t bytes = 4)
{
    if (gLocoProbes == kProbes) {
        std::fputs("locofx: too many probes\n", stderr);
        std::abort();
    }
    gLocoProbe[gLocoProbes++] = {at, bytes};
}
inline void LocoProbes()
{
    ++gLocoCalls;
    Ev(0x6e03);
    for (unsigned i = 0; i < gLocoProbes; ++i) {
        const ProbeRange &p = gLocoProbe[i];
        if (p.bytes == 1) Ev(*static_cast<const uint8_t *>(p.at));
        else DumpWords(static_cast<const uint8_t *>(p.at), p.bytes);
    }
    gLocoRef = gRefCall, gRefCall = false;
    if (gLocoChange) gLocoChange();
}
// The probes and the change armed (gMutate), or (Disarm) cleared.
inline void Arm(void (*change)() = nullptr)
{
    gLocoChange = change, gLocoCalls = 0;
    gRefCall = gLocoRef = gVecDone = false;
    gMutate = &LocoProbes;
}
inline void Disarm()
{
    gMutate = nullptr, gLocoChange = nullptr, gLocoProbes = 0;
    gProbe[0] = gProbe[1] = nullptr;
}

// The floating-point environment of a call: x87 precision 24 or 53 bits and its rounding; MXCSR's rounding (the same,
// or apart), FTZ and DAZ.
struct FpEnv {
    difftest::X87Pc pc = difftest::X87Pc::Bits53;
    unsigned rc = 0, sseRc = 0; // 0 nearest, 1 down, 2 up, 3 toward zero (MXCSR's order)
    bool ftz = false, daz = false;
};
inline FpEnv DrawFp(std::mt19937 &rng)
{
    FpEnv e;
    e.pc = rng() % 2 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53;
    e.rc = rng() % 4;
    e.sseRc = rng() % 3 == 0 ? (e.rc + 1 + rng() % 3) % 4 : e.rc;
    e.ftz = rng() % 4 == 0, e.daz = rng() % 4 == 0;
    return e;
}
inline bool Apart(const FpEnv &e) { return e.sseRc != e.rc; }
class FpScope {
public:
    explicit FpScope(const FpEnv &e)
    {
        static const unsigned kRc[] = {_RC_NEAR, _RC_DOWN, _RC_UP, _RC_CHOP};
        __control87_2(0, 0, &mX87, nullptr);
        mCsr = _mm_getcsr();
        unsigned set = 0;
        __control87_2(kRc[e.rc] | static_cast<unsigned>(e.pc), _MCW_RC | _MCW_PC, &set, nullptr);
        _mm_setcsr((mCsr & ~(0x6000u | 0x8000u | 0x40u)) | (e.sseRc << 13) | (e.ftz ? 0x8000u : 0) |
                   (e.daz ? 0x40u : 0));
    }
    ~FpScope()
    {
        unsigned set = 0;
        __control87_2(mX87, _MCW_RC | _MCW_PC, &set, nullptr);
        _mm_setcsr(mCsr);
    }
    FpScope(const FpScope &) = delete;
    FpScope &operator=(const FpScope &) = delete;

private:
    unsigned mX87 = 0, mCsr = 0;
};

// The cycles with the slots the small bodies call (part b): 1 AddToCounter, 2 Clear, 22 the mark (a word), 30 the pick
// handed over (a pointer), 34 kept, 36 the kind's object, 38 that object's kind (the shell's own slot: slot 36 answers
// a cycle shell), 39 the rate, 41 the length, 48 the length the marks compare (floats), 58 a byte. Each answers by
// call (gAns: the high fake's slot S - 32, the low fake's S); slots 1, 22 and 30 log their argument.
inline Handler gMarkHandler = &Answer; // slot 22's (a test may count the marks)
inline void CycleSlots()
{
    for (unsigned c = 0; c < kCycles; ++c) {
        LShell(sCyc0 + c, CycLo(c), CycUnk(c),
               {LOCO_F1(1), LOCO_F0(2), LOCO_F1(22), LOCO_F1(30), LOCO_F0(34), LOCO_F0(36), LOCO_F0(38), LOCO_FF(39),
                LOCO_FF(41), LOCO_FF(48), LOCO_F0(58)});
        Fake &lo = gL[CycLo(c)], &hi = gL[CycLo(c) + 1];
        lo.Set(1, "d", 0, &Answer), lo.noThrow[1] = false;
        lo.Set(2, "", 0, &Answer), lo.noThrow[2] = false;
        lo.Set(22, "d", 0, gMarkHandler), lo.Set(30, "p", 0, &Answer);
        for (unsigned s : {2u, 4u, 6u, 26u}) hi.Set(s, "", 0, &Answer), hi.noThrow[s] = false;
        for (unsigned s : {7u, 9u, 16u}) hi.SetFloat(s, 0.0f), hi.handler[s] = &Answer, hi.noThrow[s] = false;
    }
}
inline uint32_t *Answers(unsigned cycle, unsigned slot) { return gAns[CycLo(cycle) + slot / 32][slot % 32]; }

// The vtable copies the small bodies are called through: the primary (gLocoBodyVt: the image's slots, ours on our
// side), the unknown's (gLocoUnkVt) and the part's (gLocoPartVt): the image's thunks, ours behind the same adjustment.
inline void *gLocoBodyVt[kLocoSlots], *gLocoUnkVt[3], *gLocoPartVt[2];
inline bool __fastcall OursLocoQuery(void *u, void *, uint32_t riid, void **ppv)
{
    return LocoA::QueryInterface(LocoAdjusted(u), nullptr, riid, ppv);
}
inline void __fastcall OursLocoPartClear(void *p, void *) { LocoA::Clear(LocoAdjusted(p), nullptr); }
inline void BodyTables(int side)
{
    for (unsigned i = 0; i < kLocoSlots; ++i) gLocoBodyVt[i] = ImageSlot(kVTable, i);
    for (unsigned i = 0; i < 3; ++i) gLocoUnkVt[i] = ImageSlot(kVTableUnknown, i);
    for (unsigned i = 0; i < 2; ++i) gLocoPartVt[i] = ImageSlot(kVTablePart, i);
    svcfx::AddRange(gLocoBodyVt, sizeof(gLocoBodyVt), 0x20000000);
    svcfx::AddRange(gLocoUnkVt, sizeof(gLocoUnkVt), 0x21000000);
    svcfx::AddRange(gLocoPartVt, sizeof(gLocoPartVt), 0x22000000);
    if (!side) return;
    // ours: the hooks' adapters (each the class's member called qualified)
    gLocoBodyVt[9] = reinterpret_cast<void *>(&LocoA::ClearCycles);
    gLocoBodyVt[10] = reinterpret_cast<void *>(&LocoA::ClearSlots);
    gLocoBodyVt[11] = reinterpret_cast<void *>(&LocoA::FindCyclePair);
    gLocoBodyVt[12] = reinterpret_cast<void *>(&LocoA::BlendPlace);
    gLocoBodyVt[13] = reinterpret_cast<void *>(&LocoA::BlendRates);
    gLocoBodyVt[14] = reinterpret_cast<void *>(&LocoA::LengthWeight);
    gLocoBodyVt[17] = reinterpret_cast<void *>(&LocoA::AddCycle);
    gLocoBodyVt[18] = reinterpret_cast<void *>(&LocoA::AddSlotCycles);
    gLocoBodyVt[19] = reinterpret_cast<void *>(&LocoA::MarkCycles);
    gLocoUnkVt[0] = reinterpret_cast<void *>(&OursLocoQuery);
    gLocoPartVt[1] = reinterpret_cast<void *>(&OursLocoPartClear);
}

// Every fake's count and words, the shells' first words, the object's bytes.
inline void DumpLoco(Blob &b, const uint8_t *obj)
{
    for (unsigned i = 0; i < kL; ++i) b.push_back(uint32_t(gL[i].refs));
    for (unsigned s = 0; s < kLs; ++s) b.push_back(Rec(Word(Ls(s)))), b.push_back(Rec(Word(Ls(s) + 4)));
    if (obj)
        for (uint32_t i = 0; i < 0x114; i += 4) b.push_back(Rec(VtWord(Word(obj + i))));
}

// ---- shared by the part b tests ----
// Out words and spare vectors, both sides at the same addresses.
alignas(16) inline uint8_t gOut[0x100];

// The side's start: the fixture's, the cycles' further slots, the vtable copies, the object laid with filler and its
// primary vtable the body copy.
inline void Begin(int side, std::mt19937 &fill)
{
    StartLoco(side);
    svcfx::AddRange(gOut, sizeof(gOut), 0x23000000);
    BodyTables(side);
    CycleSlots();
    for (uint32_t i = 0; i < sizeof(gLoco); i += 4) Put(gLoco + i, Drawn(fill()));
    for (uint32_t i = 0; i < sizeof(gOut); i += 4) Put(gOut + i, Drawn(fill()));
    PutP(gSelf, gLocoBodyVt);
}
inline void End(Blob &b)
{
    gThrowAt = 0;
    Disarm();
    DumpLoco(b, gSelf);
    for (uint32_t i = 0; i < sizeof(gOut); i += 4) b.push_back(Rec(Word(gOut + i)));
    Events(b);
    EndSide(b);
}

// ---- float draws (bit patterns) ----
inline uint32_t Sign(std::mt19937 &rng) { return rng() % 2 ? 0x80000000u : 0; }
inline uint32_t QuietNaN(std::mt19937 &rng) { return Sign(rng) | 0x7fc00000u | (rng() & 0x3fffffu); }
inline uint32_t SignallingNaN(std::mt19937 &rng) { return Sign(rng) | 0x7f800000u | (1 + rng() % 0x3fffffu); }
// An edge value: a zero, a denormal, the extremes, an infinity, a NaN (quiet or signalling, payload drawn), or any bits.
inline uint32_t EdgeBits(std::mt19937 &rng)
{
    const uint32_t s = Sign(rng);
    switch (rng() % 9) {
    case 0: return s;
    case 1: return s | (1 + rng() % 0x7fffffu);
    case 2: return s | 0x7f7fffffu;
    case 3: return s | 0x00800000u;
    case 4: return s | 0x7f800000u;
    case 5: return QuietNaN(rng);
    case 6: return SignallingNaN(rng);
    case 7: return s | (0x00800000u + rng() % 0x07000000u);
    default: return rng();
    }
}
inline float Ord(std::mt19937 &rng, float lo, float hi) { return lo + (hi - lo) * float(rng() % 10001) / 10000.0f; }
inline uint32_t B(float f) { return std::bit_cast<uint32_t>(f); }
inline float F(uint32_t w) { return std::bit_cast<float>(w); }
// A structured value, or (1 in `edge`) an edge one.
inline uint32_t Maybe(std::mt19937 &rng, float v, unsigned edge = 8) { return rng() % edge == 0 ? EdgeBits(rng) : B(v); }
inline bool IsNaN(uint32_t w) { return (w & 0x7fffffffu) > 0x7f800000u; }

// A byte answer: 0 or 1, or any byte, with junk above it (or not).
inline uint32_t ByteAnswer(std::mt19937 &rng)
{
    const uint32_t low = rng() % 3 == 0 ? rng() & 0xff : rng() % 2;
    return rng() % 2 ? (rng() & 0xffffff00u) | low : low;
}

// A second vector laid in gOut + 0xc0 (its three words at gOut + 0xf0): `count` entries, the change moves +0x34 to it.
inline void LaySpare(std::mt19937 &fill, unsigned count, unsigned room)
{
    LayVector(gOut + 0xf0, fill, count, room, [&](unsigned) { return P(Cycle(fill() % kCycles)); });
}

// The vector changes a case may make after the n-th fake call: an entry replaced, or the vector moved to the spare.
struct VecChange {
    uint32_t at = 0;
    int kind = 0; // 0 none, 1 an entry, 2 the vector moved
    unsigned entry = 0, cycle = 0;
};
inline VecChange gVec;
inline void ChangeVector()
{
    if (gLocoCalls != gVec.at || gLocoRef) return;
    if (gVec.kind == 1) {
        const unsigned n = VectorCount(gSelf + 0x34);
        if (n) PutP(static_cast<uint8_t *>(Ptr(Word(gSelf + 0x34))) + 4 * (gVec.entry % n), Cycle(gVec.cycle));
        gVecDone = n != 0;
    } else if (gVec.kind == 2) {
        for (uint32_t i = 0; i < 12; i += 4) Put(gSelf + 0x34 + i, Word(gOut + 0xf0 + i));
        gVecDone = true;
    }
}
inline VecChange DrawVecChange(std::mt19937 &rng, unsigned calls)
{
    VecChange c;
    if (rng() % 3) {
        c.at = 1 + rng() % (calls ? calls : 1);
        c.kind = 1 + rng() % 2;
        c.entry = rng(), c.cycle = rng() % kCycles;
    }
    return c;
}

} // namespace locofx
