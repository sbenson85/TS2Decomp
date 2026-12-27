#pragma once
// Fixture of the difftests of cLocoCycle's update (face slot 0, 0xa0aba0) and the counted pointer assignment
// (0x26bdc0): tests/anim_loco_update.cpp (lane 261119h, row AN-4d). Built on tests/anim_loco_fixture.h, read only.
//   - nodes: COM-style fakes (gNodes) with a primary vtable at +0, a vbptr at +4 (word 1 their cIGZUnknown at +0x10,
//     word 2 their face at +0x14; either word may lead to another node's), and per-role vtables of 70 slots carrying the
//     signatures the update calls (the cycle set's primary, the others' primary, every face, the cIGZUnknown);
//   - every call logged: the node, its subobject and the slot, a probe of the cycle (its vbptr, instances, counter and
//     weights: pointers as records, the rest raw), the arguments (floats as bits, the one pointer argument as a record);
//     then gMutate. Answers scripted per node, subobject and slot by call count (the last repeats): ints in eax (the
//     byte answers with drawn upper bytes), floats in st0 loaded from a double or, flagged, from a float (a signalling
//     NaN stays one up to the load). The cIGZUnknown's AddRef and Release count the node's refs and answer them;
//   - the cycle's PlayAnimation (its primary slot 1) stood in on both sides: every argument logged (a11's low byte only
//     for the side pair: the original's upper bytes are uninitialised stack), an instance from gPlayOut handed out.
#include "anim_loco_fixture.h"

#include <bit>
#include <cstdio>
#include <cstdlib>

namespace lufx {

using namespace lcfx;
using nGZSceneDBAnim::cLocoCycle;
using nGZSceneDBAnim::cLocoCycleAdapters;

constexpr unsigned kNodes = 20, kSlots = 70, kAnswers = 4;
enum : unsigned { kPrim, kUnk, kFace };

struct Node {
    void **prim;           // +0x00
    const int32_t *vbptr;  // +0x04
    int32_t refs;          // +0x08
    uint32_t id;           // +0x0c
    void **unk;            // +0x10
    void **face;           // +0x14
    int32_t vbt[4];        // its vbtable
    int32_t alt[4];        // a second one (a case may lead the vbptr there)
};
inline Node gNodes[kNodes];
inline uint64_t gAns[kNodes][3][kSlots][kAnswers];
inline bool gAnsFloat[kNodes][3][kSlots];
inline uint16_t gSeen[kNodes][3][kSlots];
inline const uint8_t *gUpdObj = nullptr; // the cycle under test (the probe)

inline void *Prim(unsigned n) { return &gNodes[n].prim; }
inline void *Unk(unsigned n) { return &gNodes[n].unk; }
inline void *Face(unsigned n) { return &gNodes[n].face; }

inline unsigned NodeOf(const void *t, unsigned &sub)
{
    for (unsigned i = 0; i < kNodes; ++i) {
        if (t == Prim(i)) return sub = kPrim, i;
        if (t == Unk(i)) return sub = kUnk, i;
        if (t == Face(i)) return sub = kFace, i;
    }
    std::fprintf(stderr, "lufx: a call on %p, no node\n", t);
    std::abort();
}

inline void Probe()
{
    if (!gUpdObj) return;
    for (uint32_t off : {0x04u, 0x6cu, 0x70u, 0x74u, 0x78u}) Ev(Rec(Word(gUpdObj + off)));
    for (uint32_t off : {0x88u, 0x8cu, 0x90u}) Ev(Word(gUpdObj + off));
}

inline bool gLastFloat = false;
// The call gMutate runs after: its subobject, slot and first argument (StandPlay's: none, kNone).
inline unsigned gLastSub = ~0u, gLastSlot = ~0u;
inline uint32_t gLastArg0 = 1;
inline uint64_t Call(const void *t, unsigned slot, const uint32_t *a, unsigned n)
{
    unsigned sub;
    const unsigned i = NodeOf(t, sub);
    gLastSub = sub, gLastSlot = slot, gLastArg0 = n ? a[0] : 1;
    Ev(evCall), Ev(0x500 + i), Ev(sub << 8 | slot);
    Probe();
    for (unsigned k = 0; k < n; ++k) Ev(sub == kFace && slot == 8 ? Rec(a[k]) : a[k]);
    uint16_t &seen = gSeen[i][sub][slot];
    uint64_t r = gAns[i][sub][slot][seen < kAnswers ? seen : kAnswers - 1];
    ++seen;
    gLastFloat = gAnsFloat[i][sub][slot];
    if (sub == kUnk && slot == 1) r = uint32_t(++gNodes[i].refs);
    if (sub == kUnk && slot == 2) r = uint32_t(--gNodes[i].refs);
    if (gMutate) gMutate();
    return r;
}

namespace detail {
template <unsigned S> struct Th {
    static uint32_t __fastcall I0(void *t, void *) { return uint32_t(Call(t, S, nullptr, 0)); }
    static uint32_t __fastcall I1(void *t, void *, uint32_t a)
    {
        const uint32_t v[] = {a};
        return uint32_t(Call(t, S, v, 1));
    }
    static double __fastcall D0(void *t, void *)
    {
        const uint64_t r = Call(t, S, nullptr, 0);
        if (gLastFloat) {
            volatile float f = std::bit_cast<float>(uint32_t(r)); // fld dword
            return f;
        }
        volatile double d = std::bit_cast<double>(r); // fld qword
        return d;
    }
    static double __fastcall D2(void *t, void *, uint32_t a, uint32_t b)
    {
        const uint32_t v[] = {a, b};
        const uint64_t r = Call(t, S, v, 2);
        if (gLastFloat) {
            volatile float f = std::bit_cast<float>(uint32_t(r));
            return f;
        }
        volatile double d = std::bit_cast<double>(r);
        return d;
    }
    static void __fastcall Bad(void *t, void *)
    {
        std::fprintf(stderr, "lufx: unexpected call of slot %u on %p\n", S, t);
        std::abort();
    }
};
enum : unsigned { kI0, kI1, kD0, kD2, kBad };
inline void *gTh[kSlots][5];
template <size_t... S> void FillTh(std::index_sequence<S...>)
{
    ((gTh[S][kI0] = reinterpret_cast<void *>(&Th<S>::I0), gTh[S][kI1] = reinterpret_cast<void *>(&Th<S>::I1),
      gTh[S][kD0] = reinterpret_cast<void *>(&Th<S>::D0), gTh[S][kD2] = reinterpret_cast<void *>(&Th<S>::D2),
      gTh[S][kBad] = reinterpret_cast<void *>(&Th<S>::Bad)),
     ...);
}
} // namespace detail

// The roles' vtables: the cycle set's primary, every other primary (the target, the animations, +0x7c, the
// instances), every face (the set's, the cycles', the instances'), the cIGZUnknown.
inline void *gSetVt[kSlots], *gOtherVt[kSlots], *gFaceVt[kSlots], *gUnkVt[kSlots];
// A second face table (a churned instance face): the void slots 2, 8, 11, 15, 19, 26 log as the next slot's number.
inline void *gFaceVt2[kSlots];
struct Sig {
    unsigned slot, kind;
};
inline void FillVt(void **vt, std::initializer_list<Sig> sigs)
{
    for (unsigned s = 0; s < kSlots; ++s) vt[s] = detail::gTh[s][detail::kBad];
    for (const Sig &g : sigs) vt[g.slot] = detail::gTh[g.slot][g.kind];
}
inline void InitTables()
{
    using namespace detail;
    if (gTh[0][0]) return;
    FillTh(std::make_index_sequence<kSlots>());
    // the set: 8, 9, 11 (a float), 12 (an int), 22, 29 (ints), 24, 27 (floats), 38 (an int and a float: a float)
    FillVt(gSetVt, {{8, kI1}, {9, kI1}, {11, kI1}, {12, kI1}, {22, kI0}, {24, kD0}, {27, kD0}, {29, kI0}, {38, kD2}});
    // instances 3 (an int), 4 (a float), 9 (al); animations 36, 39, 45 (floats), 38 (an int); +0x7c 49; the target 67
    FillVt(gOtherVt, {{3, kI1}, {4, kI1}, {9, kI0}, {36, kD0}, {38, kI0}, {39, kD0}, {45, kD0}, {49, kD0}, {67, kD0}});
    FillVt(gFaceVt, {{2, kI1},  {6, kI0},  {8, kI1},  {11, kI1}, {15, kI1}, {19, kI1}, {26, kI1}, {28, kI0},
                     {35, kI0}, {36, kI1}, {37, kI1}, {38, kI1}, {40, kD0}, {43, kI0}, {44, kD0}, {46, kI0},
                     {47, kI0}, {49, kD0}, {50, kD0}, {58, kI0}, {60, kI0}, {62, kD0}});
    FillVt(gUnkVt, {{1, kI0}, {2, kI0}});
    std::memcpy(gFaceVt2, gFaceVt, sizeof(gFaceVt2));
    for (unsigned s : {2u, 8u, 11u, 15u, 19u, 26u}) gFaceVt2[s] = gTh[s + 1][kI1];
}

// Node `n`'s vbtable word `w` (1: its cIGZUnknown, 2: its face) leading to node `to`'s; `alt` the second table.
inline void Lead(unsigned n, unsigned w, unsigned to, bool alt = false)
{
    int32_t *const t = alt ? gNodes[n].alt : gNodes[n].vbt;
    t[w] = int32_t(P(w == 1 ? Unk(to) : Face(to)) - P(&gNodes[n].vbptr));
}
inline void ResetNodes(unsigned setNode)
{
    InitTables();
    std::memset(gAns, 0, sizeof(gAns));
    std::memset(gAnsFloat, 0, sizeof(gAnsFloat));
    std::memset(gSeen, 0, sizeof(gSeen));
    for (unsigned i = 0; i < kNodes; ++i) {
        Node &n = gNodes[i];
        n.prim = i == setNode ? gSetVt : gOtherVt;
        n.vbptr = n.vbt;
        n.refs = 1000;
        n.id = 0x500 + i;
        n.unk = gUnkVt;
        n.face = gFaceVt;
        n.vbt[0] = -4, n.vbt[3] = 0;
        Lead(i, 1, i), Lead(i, 2, i);
        std::memcpy(n.alt, n.vbt, sizeof(n.alt));
    }
}
inline void AnsI(unsigned n, unsigned sub, unsigned slot, unsigned k, uint32_t v) { gAns[n][sub][slot][k] = v; }
inline void AnsAllI(unsigned n, unsigned sub, unsigned slot, uint32_t v)
{
    for (unsigned k = 0; k < kAnswers; ++k) gAns[n][sub][slot][k] = v;
}
inline void AnsD(unsigned n, unsigned sub, unsigned slot, unsigned k, double v)
{
    gAns[n][sub][slot][k] = std::bit_cast<uint64_t>(v);
}

// ---- the cycle's PlayAnimation (primary slot 1, ret 0x38) ----
inline uint32_t gPlayOut[8];
inline unsigned gPlayCalls = 0;
inline const void *gPlayAnim[8]; // each call's animation (the cases' path counts)
inline const void *gSideAnims[2] = {nullptr, nullptr}; // the side pair's animations: a11's low byte only
inline void *__fastcall StandPlay(void *self, void *, void *target, void *set, void *animation, int32_t now,
                                  int32_t start, uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10,
                                  uint32_t a11, uint32_t a12, uint32_t a13, uint32_t a14)
{
    Ev(evCall), Ev(0x9a), Ev(Rec(P(self)));
    Probe();
    Ev(Rec(P(target))), Ev(Rec(P(set))), Ev(Rec(P(animation))), Ev(uint32_t(now)), Ev(uint32_t(start));
    // the side pair's (a null animation only theirs: a callee nulled +0x14 or +0x18)
    const bool side = !animation || animation == gSideAnims[0] || animation == gSideAnims[1];
    Ev(a6), Ev(a7), Ev(a8), Ev(a9), Ev(a10), Ev(side ? a11 & 0xffu : a11), Ev(a12), Ev(a13), Ev(a14);
    uint32_t out = gPlayOut[gPlayCalls < std::size(gPlayOut) ? gPlayCalls : std::size(gPlayOut) - 1];
    if (side && !out) out = P(Prim(kNodes - 1)); // the side pair's is used unchecked (as in the original)
    if (gPlayCalls < std::size(gPlayAnim)) gPlayAnim[gPlayCalls] = animation;
    ++gPlayCalls;
    gLastSub = ~0u, gLastSlot = ~0u, gLastArg0 = 1;
    if (gMutate) gMutate();
    return Ptr(out);
}
// The second primary vtable's PlayAnimation: tagged, then the same.
inline void *__fastcall StandPlay2(void *self, void *, void *target, void *set, void *animation, int32_t now,
                                   int32_t start, uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10,
                                   uint32_t a11, uint32_t a12, uint32_t a13, uint32_t a14)
{
    Ev(0x9b);
    return StandPlay(self, nullptr, target, set, animation, now, start, a6, a7, a8, a9, a10, a11, a12, a13, a14);
}

// A churning word (gMutate = &ChurnMutate, armed with ArmChurn): from the `at`-th fake call on, after every call the
// word set to the next of four values (the call count mod 4), so where each read of it sits against the calls shows.
inline uint8_t *gChurnWord = nullptr;
inline uint32_t gChurnValues[4];
inline void ChurnMutate()
{
    if (++gMutateCount < gMutateAt) return;
    Put(gChurnWord, gChurnValues[gMutateCount % 4]), Ev(evMutate);
}
inline void ArmChurn(unsigned at, uint8_t *word, const uint32_t (&values)[4])
{
    ArmMutate(at, nullptr, 0);
    gChurnWord = word;
    for (unsigned k = 0; k < 4; ++k) gChurnValues[k] = values[k];
    gMutate = &ChurnMutate;
}

// A word changed once, inside the first call of a slot on a subobject whose first argument is 0 (ArmOnNullArg): the
// face's slot 8 with a null link is MainUpdates' unlink of the first instance.
inline unsigned gOnSub = 0, gOnSlot = 0;
inline bool gOnArmed = false;
inline uint8_t *gOnWord = nullptr;
inline uint32_t gOnValue = 0;
inline void OnNullArgMutate()
{
    if (!gOnArmed || gLastSub != gOnSub || gLastSlot != gOnSlot || gLastArg0 != 0) return;
    gOnArmed = false;
    Put(gOnWord, gOnValue), Ev(evMutate);
}
inline void ArmOnNullArg(unsigned sub, unsigned slot, uint8_t *word, uint32_t value)
{
    ArmMutate(0, nullptr, 0);
    gOnSub = sub, gOnSlot = slot, gOnArmed = true, gOnWord = word, gOnValue = value;
    gMutate = &OnNullArgMutate;
}

// ---- the cycle's own tables ----
constexpr uint32_t kCycleVbt = 0xe65a94, kCycleFaceVbt = 0xe65aa0, kCycleUnknownVt = 0xe6598c,
                   kCycleFaceVt = 0xe6599c;
constexpr unsigned kCycleFaceSlots = 62;
inline void *gCycPrimVts[2][4], *gCycUnkVt[4], *gCycFaceVt[64];
inline void **const gCycPrimVt = gCycPrimVts[0]; // the cycles' primary vtable; gCycPrimVts[1] a second (a churned +0)
inline int32_t gCycVbt[2][4]; // the real words, and an alternate (a case leads its word 2 elsewhere)

inline void *FaceBody(void *face)
{
    uint8_t *const b = static_cast<uint8_t *>(face);
    return b - int32_t(Word(b - 4));
}
inline uint32_t __fastcall OurUpdate(void *face, void *, int32_t now, void *target, void *set)
{
    return cLocoCycleAdapters::Update(FaceBody(face), nullptr, now, target, set);
}
inline void *__fastcall OurInnermost(void *face, void *) { return cLocoCycleAdapters::Innermost(FaceBody(face), nullptr); }
inline cLocoCycle *CycleObj(void *face)
{
    return reinterpret_cast<cLocoCycle *>(static_cast<uint8_t *>(FaceBody(face)) - cLocoCycle::kFaceOffset);
}
inline void *__fastcall OurLinked(void *face, void *) { return CycleObj(face)->cLocoCycle::Linked(); }
inline void *__fastcall OurInner(void *face, void *) { return CycleObj(face)->cLocoCycle::Inner(); }
inline void *__fastcall OurResource(void *face, void *) { return CycleObj(face)->cLocoCycle::Resource(); }
inline void *__fastcall OurSecondaryResource(void *face, void *)
{
    return cLocoCycleAdapters::SecondaryResource(FaceBody(face), nullptr);
}
inline void *__fastcall OurSideResource0(void *face, void *) { return CycleObj(face)->cLocoCycle::SideResource0(); }
inline void *__fastcall OurSideResource1(void *face, void *) { return CycleObj(face)->cLocoCycle::SideResource1(); }
inline float __fastcall OurFade(void *face, void *) { return CycleObj(face)->cLocoCycle::Fade(); }
inline float __fastcall OurBegin(void *face, void *) { return CycleObj(face)->cLocoCycle::Begin(); }
inline float __fastcall OurScale(void *face, void *) { return CycleObj(face)->cLocoCycle::Scale(); }
inline float __fastcall OurWeightIn(void *face, void *) { return CycleObj(face)->cLocoCycle::WeightIn(); }
inline float __fastcall OurWeightOut(void *face, void *) { return CycleObj(face)->cLocoCycle::WeightOut(); }
inline uint8_t __fastcall OurMark(void *face, void *) { return CycleObj(face)->cLocoCycle::Mark(); }

// gCycPrimVt: 0 logs, 1 the PlayAnimation stand-in; gCycUnkVt the image's; gCycFaceVt the image's 62 (ours: 0, 33-41, 48-50, 58).
inline void CycleTables(int side)
{
    for (unsigned t = 0; t < 2; ++t) {
        gCycPrimVts[t][0] = reinterpret_cast<void *>(&LoggedDelete);
        gCycPrimVts[t][1] = t ? reinterpret_cast<void *>(&StandPlay2) : reinterpret_cast<void *>(&StandPlay);
        gCycPrimVts[t][2] = gCycPrimVts[t][3] = nullptr;
    }
    for (unsigned i = 0; i < 3; ++i) gCycUnkVt[i] = ImageSlot(kCycleUnknownVt, i);
    gCycUnkVt[3] = nullptr;
    for (unsigned i = 0; i < 64; ++i) gCycFaceVt[i] = i < kCycleFaceSlots ? ImageSlot(kCycleFaceVt, i) : nullptr;
    if (side) {
        gCycFaceVt[0] = reinterpret_cast<void *>(&OurUpdate);
        gCycFaceVt[33] = reinterpret_cast<void *>(&OurLinked);
        gCycFaceVt[34] = reinterpret_cast<void *>(&OurInner);
        gCycFaceVt[35] = reinterpret_cast<void *>(&OurInnermost);
        gCycFaceVt[36] = reinterpret_cast<void *>(&OurResource);
        gCycFaceVt[37] = reinterpret_cast<void *>(&OurSecondaryResource);
        gCycFaceVt[38] = reinterpret_cast<void *>(&OurSideResource0);
        gCycFaceVt[39] = reinterpret_cast<void *>(&OurSideResource1);
        gCycFaceVt[40] = reinterpret_cast<void *>(&OurFade);
        gCycFaceVt[41] = reinterpret_cast<void *>(&OurBegin);
        gCycFaceVt[48] = reinterpret_cast<void *>(&OurScale);
        gCycFaceVt[49] = reinterpret_cast<void *>(&OurWeightIn);
        gCycFaceVt[50] = reinterpret_cast<void *>(&OurWeightOut);
        gCycFaceVt[58] = reinterpret_cast<void *>(&OurMark);
    }
    const int32_t *const real = GameAddress<int32_t>(kCycleVbt);
    for (unsigned t = 0; t < 2; ++t)
        for (unsigned w = 0; w < 4; ++w) gCycVbt[t][w] = w < 3 ? real[w] : 0;
}

inline void StartUpdate(int side, unsigned setNode)
{
    StartLoco();
    ResetNodes(setNode);
    CycleTables(side);
    gPlayCalls = 0;
    for (const void *&a : gPlayAnim) a = nullptr;
    gSideAnims[0] = gSideAnims[1] = nullptr;
    gUpdObj = nullptr;
    svcfx::AddRange(gNodes, sizeof(gNodes), 0x17000000);
    svcfx::AddRange(gCycVbt, sizeof(gCycVbt), 0x18000000);
    svcfx::AddRange(gCycPrimVts, sizeof(gCycPrimVts), 0x19000000);
    svcfx::AddRange(gCycUnkVt, sizeof(gCycUnkVt), 0x1a000000);
    svcfx::AddRange(gCycFaceVt, sizeof(gCycFaceVt), 0x1b000000);
}

// A cycle at `self` (its words already drawn): the tables, vtordisps 0, the interface's vbptr; the members are the
// case's.
inline void LayCycleTables(uint8_t *self, const int32_t *vbt)
{
    LayP(self, gCycPrimVt);
    LayP(self + 4, vbt);
    Lay(self + 0x94, 0), LayP(self + 0x98, gCycUnkVt);
    Lay(self + 0x9c, 0), LayP(self + 0xa0, gCycFaceVt);
    LayP(self + 0xa4, GameAddress<void>(kCycleFaceVbt));
}

// The cycle's words: pointers (the tables, the members) as records, the others (floats, flags, the counter) raw.
inline bool PointerWord(uint32_t off)
{
    return off == 0 || off == 4 || (off >= 0x0c && off <= 0x18) || (off >= 0x6c && off <= 0x84) || off == 0x98 ||
           off >= 0xa0;
}
inline void DumpCycle(Blob &b, const uint8_t *self, uint32_t bytes)
{
    for (uint32_t off = 0; off < bytes; off += 4) b.push_back(PointerWord(off) ? Rec(Word(self + off)) : Word(self + off));
}
// The nodes' refs and vbptrs (records).
inline void DumpNodes(Blob &b)
{
    for (const Node &n : gNodes) b.push_back(uint32_t(n.refs)), b.push_back(Rec(P(n.vbptr)));
}

} // namespace lufx
