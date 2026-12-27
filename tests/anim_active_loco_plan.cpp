// Differential test for nGZSceneDBAnim::cActiveAnimLoco's plan from the owner's locomotion request: the face's slot 10
// Update 0x9fab70 (lane 261123l, row AN-LOCO-UPD), called through a copy of the face's table (the image's thunk on the
// original side; our body behind the same adjustment on ours).
//
// The objects Update reaches are U objects (8 bytes: a vtable, then a vbptr to a row {-4, unknown, face, 0}, the words
// from the vbptr as the class's virtual-base lookups read them), each with its own vtable copy of logged stubs for the
// slots its interface's real implementations have (a slot nobody should call aborts). The fakes and who they stand for:
//   - the face's slots 12 and 13 (cActiveAnim's owner and owner list, 0xa28... bodies not under test): the owner O and
//     the owner list LL;
//   - O's unknown OU and LL's unknown LLU: QueryInterface as cIGZUnknown implementations do (the out written and counted
//     only on success; here always: R and S);
//   - R, the cIChoreoRequestLoco (its slots 4 SetState, 7 SetBlend, 13 SetEndPhase, 18 Path, 19-21 headings, 22 State,
//     24 Speed, 25 SpeedBlend, 26/27 start key and phase, 30/31 end key and phase, 32 SlotWeight): State answers what
//     SetState stored, as the request's member does; RF its cIChoreoRequest face (40/41 the path fractions, 47 the
//     spans, 49 the rate, 51 the block, 16 SetBlend);
//   - PA, the path (18 the point at a distance: three floats written, 20 the heading, 22 the length);
//   - N, the node (O's slot 28; 67 the scale, 77 the kind), NU its unknown (18 the check object A), A (QueryInterface
//     kCheckIid: CK, counted, or refused), CK (only released);
//   - S, the locomotion source (3 the set), Q and Q2 the cILocoSet (5 At, 7 FindNext, 10 Bracket: both indexes written
//     or neither, 14 Count, 15/16 the longest cycles), C0-C5 the cIAnimResourceConst entries (39-45), SB the speed
//     blend (cIBlendFunction2 20-22), Cy0-Cy7 the cycles AddCycle hands back (cILocoCycle 5/6 SetRef14/18);
//   - the class's own primary slots 11-19 (each tested on its own: ActiveAnimLoco_Pairs, _Add, _Slots): recorders in
//     the object's vtable copy on both sides, writing their outs as the bodies do (FindCyclePair: both cycle outs, the
//     rest only when found, the found byte always; BlendPlace: the out only on true; BlendRates: both on true, 0/0 for no
//     first cycle, the first length otherwise; LengthWeight: always);
//   - nGZSceneGraph::MakeTransitionBlend 0xae4900 and MakeBlendForSource 0xae4d10 (ours, verified): stood in on both
//     sides, logging their arguments and handing out a counted blend (B0, B1).
// HeadingOf, QuatFromAxisAngle and QuatRotate run as they are on each side.
//
// Input range, not narrowings (lane 261123r read the original 0x9fab70): a null node, a refused QueryInterface on the
// owner or the list, and a null AddCycle answer all fault in the original (the node's word 1 read at 0x9fac66 with no
// test; the QueryInterface answers dereferenced at 0x9fac05 and 0x9faedf with no test; the real AddCycle 0x9fd460 calls
// slot 3 on the new cycle before answering it), so none is a case to compare.
// Narrowings (stricter than what the game ensures, written down for the report): the found byte is always written;
// Bracket writes both indexes or neither; the spans word is 0..3 (never SGUtilitiesBlend's -1); every float answer is finite and
// bounded (rates on a 1/8 grid, the scale a power of two: an unbounded answer can make the plan's phase loops run
// forever on both sides); the slots' weights are not negative; the default floating-point environment only; the
// settings' word 15 (the found byte widened by the caller) and MarkCycles' argument compared by their low byte.
#include "anim_active_loco_fx.h"
#include "sg/SGUtilities.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <utility>

namespace {

using namespace locofx;

enum : uint32_t { evU = 0x6e20, evURef = 0x6e21, evPrim = 0x6e22, evMake = 0x6e23, evFaceAsk = 0x6e24 };

// ---- the U objects ----
enum : unsigned {
    kO, kOU, kR, kRU, kRF, kPA, kN, kNU, kA, kCK, kLL, kLLU, kS, kSU, kQ, kQU, kQ2, kQ2U,
    kC0, kCU0 = kC0 + 6, kSB = kCU0 + 6, kSBU, kB0, kB0U, kB1, kB1U, kCy0,
    // PlanFromRequest's (lane 261123r): the cycles in the object's vector, their unknowns, the cycles' instances
    kV0 = kCy0 + 8, kVU0 = kV0 + 6, kI0 = kVU0 + 6, kU = kI0 + 2
};
constexpr unsigned kUSlots = 80, kResources = 6, kCyclesOut = 8;
alignas(16) uint32_t gUArea[kU][2];
void *gUVt[kU][kUSlots];
int32_t gURow[kU][4];
int32_t gURef[kU];
alignas(16) float gBlock[8]; // the request's block (its slot 51)
void *gPlanFaceVt[kFaceSlotsLoco];

uint8_t *U(unsigned id) { return reinterpret_cast<uint8_t *>(gUArea[id]); }
unsigned IdOf(const void *p)
{
    const ptrdiff_t at = static_cast<const uint8_t *>(p) - U(0);
    if (at < 0 || at >= ptrdiff_t(sizeof(gUArea)) || at % 8) {
        std::fprintf(stderr, "plan: a call on %p, not a U object\n", p);
        std::abort();
    }
    return unsigned(at / 8);
}

// ---- the case's draws (read by the stubs; the same on both sides) ----
struct Pair {
    int first, second; // resource indexes or -1
    uint32_t value, r1, r2, found;
    uint32_t turn; // the answer, when gPairTurns (slots 15 and 16 read it; Update does not)
};
struct Draw {
    uint32_t ans[kU][kUSlots]; // a slot's answer when it has no handler
    bool pathNull, checkOk;
    uint32_t checkWord;
    unsigned setPick; // the source's set: 0 Q, 1 Q2, 2 none
    int32_t find[64];
    int32_t bracket[20][2];
    uint32_t weights[20];
    float points[2][3];
    bool speedBlend, exact, rise;
    Pair pairs[6];
    uint32_t place[8][2], rates[8][3], weigh[8][2], take16[4], madeByte[2];
};
Draw gD;
// The per-side counters and state.
unsigned gPointK, gPairK, gPlaceK, gRatesK, gWeighK, gTakeK, gCyK, gMadeK;
uint32_t gRState;
// What the first side saw (for the paths).
bool gSawState5, gSawRef14, gTook16, gRefused16, gMark1, gTurned, gKeyedEnd;
unsigned gKey7, gAdds;
// Slots 15 and 16's tests (lane 261123r): the pair's answer drawn apart from its value; the cycles added and the set's
// At calls counted.
bool gPairTurns = false;
unsigned gSeventeens, gAtCalls;
// PlanFromRequest's (lane 261123r): the source's node null; each vector cycle's Innermost answer (0 itself, 1 the cycle
// last marked, 2 null, 3 another cycle); what the first side saw.
bool gNodeNull = false;
unsigned gInnerMode[6], gInnerOther[6];
unsigned gMarkedV, gMarks19, gF44Calls, gLastKind;
uint32_t gLastF48;
bool gStopped, gEndPhaseSet, gFraction, gInstanceSet, gRef10Seen, gWindow, gLaps2;
unsigned gClears;

uint32_t B32(float f) { return B(f); }
float Grid(std::mt19937 &rng) { return 0.125f * float(1 + rng() % 16); }

uint32_t Answer(unsigned id, unsigned slot, uint32_t *a)
{
    switch (id) {
    case kOU:
    case kLLU: // QueryInterface (the request; the source): written and counted
        if (slot == 0) {
            const unsigned to = id == kOU ? kR : kS;
            Put(Ptr(a[1]), P(U(to)));
            ++gURef[to + 1];
            return 1;
        }
        break;
    case kA: // QueryInterface kCheckIid: CK counted, or refused (nothing written)
        if (slot == 0) {
            if (!gD.checkOk) return gD.checkWord & ~0xffu;
            Put(Ptr(a[1]), P(U(kCK)));
            ++gURef[kCK];
            return (gD.checkWord & ~0xffu) | 1;
        }
        break;
    case kO:
        if (slot == 28) return P(U(kN));
        break;
    case kNU:
        if (slot == 18) return P(U(kA));
        break;
    case kS:
        if (slot == 3) return gD.setPick == 0 ? P(U(kQ)) : gD.setPick == 1 ? P(U(kQ2)) : 0;
        if (slot == 10) return gNodeNull ? 0 : P(U(kN)); // its face's node (PlanFromRequest)
        break;
    case kV0: case kV0 + 1: case kV0 + 2: case kV0 + 3: case kV0 + 4: case kV0 + 5: {
        const unsigned v = id - kV0;
        if (slot == 22) gMarkedV = v + 1; // SetMark
        if (slot == 35) {                 // Innermost
            switch (gInnerMode[v]) {
            case 0: return P(U(id));
            case 1: return gMarkedV ? P(U(kV0 + gMarkedV - 1)) : 0;
            case 2: return 0;
            default: return P(U(kV0 + gInnerOther[v]));
            }
        }
        if (slot == 2) ++gClears;
        if (slot == 12 && a[0] == 2) gLaps2 = true;
        if (slot == 18) gWindow = true;
        if (slot == 37 && gD.ans[id][37]) gRef10Seen = true;
        if (slot == 52) ++gF44Calls;
        break;
    }
    case kI0: case kI0 + 1:
        if (slot == 12) gInstanceSet = true;
        break;
    case kC0: case kC0 + 1: case kC0 + 2: case kC0 + 3: case kC0 + 4: case kC0 + 5:
        if (slot == 38) gLastKind = gD.ans[id][38];
        break;
    case kQ:
    case kQ2:
        if (slot == 5) return ++gAtCalls, P(U(kC0 + a[0] % kResources)); // At
        if (slot == 7) return uint32_t(gD.find[(a[0] * 7 + a[1] + 1) % 64]); // FindNext (kind, after)
        if (slot == 10) { // Bracket (kind, speed, low out, high out)
            const int32_t *br = gD.bracket[(a[0] - 100) % 20];
            if (br[0] != -1) Put(Ptr(a[2]), uint32_t(br[0])), Put(Ptr(a[3]), uint32_t(br[1]));
            break;
        }
        break;
    case kR:
        if (slot == 13) gEndPhaseSet = true;
        if (slot == 4) {
            gRState = a[0];
            if (a[0] == 5) gSawState5 = true;
            return a[0];
        }
        if (slot == 22) return gRState;
        if (slot == 18) return gD.pathNull ? 0 : P(U(kPA));
        if (slot == 25) return gD.speedBlend ? P(U(kSB)) : 0;
        if (slot == 32) return gD.weights[a[0] % 20];
        break;
    case kRF:
        if (slot == 51) return P(gBlock);
        if (slot == 13 && a[0] == 2) gStopped = true;
        if (slot == 12) gFraction = true;
        break;
    case kPA:
        if (slot == 18) { // the point at a distance
            const float *p = gD.points[gPointK++ % 2];
            for (unsigned i = 0; i < 3; ++i) Put(static_cast<uint8_t *>(Ptr(a[0])) + 4 * i, B(p[i]));
            return a[0];
        }
        break;
    case kCy0: case kCy0 + 1: case kCy0 + 2: case kCy0 + 3: case kCy0 + 4: case kCy0 + 5: case kCy0 + 6: case kCy0 + 7:
        gSawRef14 = true;
        break;
    default: break;
    }
    return gD.ans[id][slot];
}

// A stub's call: logged (stack outs as whether they are given, pointers as records, the rest as they are), counted,
// answered, then the probes.
uint32_t UCall(const void *self, unsigned slot, uint32_t *a, unsigned n, unsigned outs, unsigned ptrs)
{
    const unsigned id = IdOf(self);
    Ev(evU), Ev(id << 8 | slot);
    for (unsigned i = 0; i < n; ++i)
        Ev(outs >> i & 1 ? uint32_t(a[i] != 0) : ptrs >> i & 1 ? Rec(a[i]) : a[i]);
    Counted();
    const uint32_t r = Answer(id, slot, a);
    if (gMutate) gMutate();
    return r;
}
template <unsigned S, unsigned O = 0, unsigned Pm = 0, unsigned Byte = 0> struct US {
    static uint32_t __fastcall I0(void *s, void *)
    {
        uint32_t a[1] = {};
        return UCall(s, S, a, 0, O, Pm);
    }
    static uint32_t __fastcall I1(void *s, void *, uint32_t x)
    {
        uint32_t a[] = {Byte ? x & 0xff : x};
        return UCall(s, S, a, 1, O, Pm);
    }
    static uint32_t __fastcall I2(void *s, void *, uint32_t x, uint32_t y)
    {
        uint32_t a[] = {x, y};
        return UCall(s, S, a, 2, O, Pm);
    }
    static float __fastcall F0(void *s, void *)
    {
        uint32_t a[1] = {};
        return F(UCall(s, S, a, 0, O, Pm));
    }
    static float __fastcall F1(void *s, void *, uint32_t x)
    {
        uint32_t a[] = {Byte ? x & 0xff : x};
        return F(UCall(s, S, a, 1, O, Pm));
    }
    static float __fastcall F2(void *s, void *, uint32_t x, uint32_t y)
    {
        uint32_t a[] = {x, y};
        return F(UCall(s, S, a, 2, O, Pm));
    }
    static float __fastcall F4(void *s, void *, uint32_t x, uint32_t y, uint32_t z, uint32_t w)
    {
        uint32_t a[] = {x, y, z, w};
        return F(UCall(s, S, a, 4, O, Pm));
    }
};
// AddRef and Release: counted and logged (not counted against the throw: the counted locals' own calls).
template <unsigned S> uint32_t __fastcall URef(void *s, void *)
{
    const unsigned id = IdOf(s);
    Ev(evURef), Ev(id << 8 | S);
    return uint32_t(S == 1 ? ++gURef[id] : --gURef[id]);
}
template <unsigned S> uint32_t __fastcall Missing(void *s, void *)
{
    std::fprintf(stderr, "plan: U object %u slot %u called (no fake)\n", IdOf(s), S);
    std::abort();
}
template <size_t... I> void FillMissing(void **t, std::index_sequence<I...>)
{
    ((t[I] = reinterpret_cast<void *>(&Missing<unsigned(I)>)), ...);
}
template <class Fn> void *V(Fn f) { return reinterpret_cast<void *>(f); }

struct SlotFn {
    unsigned slot;
    void *fn;
};
// U object `id`: its vtable (the given slots, the rest Missing), its row (the unknown and the face as U objects; itself
// when none), laid.
void LayU(unsigned id, std::initializer_list<SlotFn> slots, int unknown = -1, int face = -1)
{
    FillMissing(gUVt[id], std::make_index_sequence<kUSlots>{});
    for (const SlotFn &s : slots) gUVt[id][s.slot] = s.fn;
    const int32_t base = int32_t(P(U(id))) + 4;
    gURow[id][0] = -4;
    gURow[id][1] = unknown < 0 ? -4 : int32_t(P(U(unsigned(unknown)))) - base;
    gURow[id][2] = face < 0 ? -4 : int32_t(P(U(unsigned(face)))) - base;
    gURow[id][3] = 0;
    PutP(U(id), gUVt[id]);
    PutP(U(id) + 4, gURow[id]);
}
const std::initializer_list<SlotFn> kRefs{{1, V(&URef<1>)}, {2, V(&URef<2>)}};
std::initializer_list<SlotFn> Refs() { return kRefs; }
void LayUnknown(unsigned id, std::initializer_list<SlotFn> more = {})
{
    LayU(id, {});
    gUVt[id][1] = V(&URef<1>), gUVt[id][2] = V(&URef<2>);
    for (const SlotFn &s : more) gUVt[id][s.slot] = s.fn;
}

void LayObjects()
{
    std::memset(gURef, 0, sizeof(gURef));
    LayU(kO, {{28, V(&US<28>::I0)}}, kOU);
    LayUnknown(kOU, {{0, V(&US<0, 2>::I2)}});
    LayU(kR, {{4, V(&US<4>::I1)},   {5, V(&US<5>::I1)},       {7, V(&US<7, 0, 1>::I1)}, {13, V(&US<13>::I1)},
              {18, V(&US<18>::I0)},
              {19, V(&US<19>::F0)}, {20, V(&US<20>::F0)},     {21, V(&US<21>::F0)}, {22, V(&US<22>::I0)},
              {23, V(&US<23>::F0)}, {24, V(&US<24>::F0)}, {25, V(&US<25>::I0)},     {26, V(&US<26>::F0)}, {27, V(&US<27>::F0)},
              {30, V(&US<30>::F0)}, {31, V(&US<31>::F0)},     {32, V(&US<32>::F1)}},
         kRU, kRF);
    LayUnknown(kRU);
    LayU(kRF, {{12, V(&US<12>::I1)}, {13, V(&US<13>::I1)}, {15, V(&US<15>::I1)}, {16, V(&US<16, 0, 1>::I1)},
               {35, V(&US<35>::I0)}, {39, V(&US<39>::I0)}, {40, V(&US<40>::F0)}, {41, V(&US<41>::F0)},
               {47, V(&US<47>::I0)}, {49, V(&US<49>::F0)}, {51, V(&US<51>::I0)}, {56, V(&US<56>::I0)},
               {60, V(&US<60>::I0)}, {62, V(&US<62>::F0)}});
    LayU(kPA, {{18, V(&US<18, 1>::I2)}, {20, V(&US<20>::F1)}, {22, V(&US<22>::F0)}});
    LayU(kN, {{67, V(&US<67>::F0)}, {77, V(&US<77>::I0)}}, kNU);
    LayUnknown(kNU, {{18, V(&US<18>::I0)}});
    LayU(kA, {{0, V(&US<0, 2>::I2)}});
    LayU(kCK, {{2, V(&URef<2>)}});
    LayU(kLL, {}, kLLU);
    LayUnknown(kLLU, {{0, V(&US<0, 2>::I2)}});
    LayU(kS, {{3, V(&US<3>::I0)}, {10, V(&US<10>::I0)}}, kSU);
    LayUnknown(kSU);
    for (unsigned q : {kQ, kQ2}) {
        LayU(q, {{5, V(&US<5>::I1)}, {7, V(&US<7>::I2)}, {10, V(&US<10, 12>::F4)}, {14, V(&US<14>::I0)},
                 {15, V(&US<15>::F0)}, {16, V(&US<16>::F0)}},
             q + 1);
        LayUnknown(q + 1);
    }
    for (unsigned c = 0; c < kResources; ++c) {
        LayU(kC0 + c, {{38, V(&US<38>::I0)}, {39, V(&US<39>::F0)}, {40, V(&US<40>::F0)}, {41, V(&US<41>::F0)},
                       {43, V(&US<43, 0, 0, 1>::F1)}, {44, V(&US<44>::F0)}, {45, V(&US<45>::F0)}},
             kCU0 + c);
        LayUnknown(kCU0 + c);
    }
    LayU(kSB, {{20, V(&US<20>::F0)}, {21, V(&US<21>::F0)}, {22, V(&US<22>::F0)}}, kSBU);
    LayUnknown(kSBU);
    // the made blend (cIBlendFunction2 14 Length, 24 Integral: PlanFromRequest asks the transition blend)
    LayU(kB0, {{14, V(&US<14>::F0)}, {24, V(&US<24>::F2)}}, kB0U), LayUnknown(kB0U);
    LayU(kB1, {}, kB1U), LayUnknown(kB1U);
    for (unsigned c = 0; c < kCyclesOut; ++c) LayU(kCy0 + c, {{5, V(&US<5, 0, 1>::I1)}, {6, V(&US<6, 0, 1>::I1)}});
    // PlanFromRequest's: the vector's cycles (cILocoCycle, cLocoCycle's bodies: 2 Clear, 9 SetLength, 11/12 the phase
    // and laps, 16-20 the floats 40-50, 22 SetMark, 34 Inner, 35 Innermost, 36 Resource, 37 Ref10, 41 Rate, 42 Length,
    // 46/51/52/53 the floats 34-48, 56 Flag54, 60 Instance6c), each with its own unknown; the instances (their faces'
    // slots 12 and 18 set, 38 asked)
    for (unsigned v = 0; v < 6; ++v) {
        LayU(kV0 + v,
             {{2, V(&US<2>::I0)},          {9, V(&US<9>::I1)},   {11, V(&US<11>::I1)}, {12, V(&US<12>::I1)},
              {16, V(&US<16>::I1)},        {17, V(&US<17>::I1)}, {18, V(&US<18>::I1)}, {19, V(&US<19>::I1)},
              {20, V(&US<20>::I1)},        {22, V(&US<22, 0, 0, 1>::I1)}, {34, V(&US<34>::I0)},
              {35, V(&US<35>::I0)},        {36, V(&US<36>::I0)}, {37, V(&US<37>::I0)}, {41, V(&US<41>::F0)},
              {42, V(&US<42>::F0)},        {46, V(&US<46>::F0)}, {51, V(&US<51>::F0)}, {52, V(&US<52>::F0)},
              {53, V(&US<53>::F0)},        {56, V(&US<56>::I0)}, {60, V(&US<60>::I0)}},
             kVU0 + v);
        LayUnknown(kVU0 + v);
    }
    for (unsigned i = 0; i < 2; ++i)
        LayU(kI0 + i, {{12, V(&US<12>::I1)}, {18, V(&US<18>::I1)}, {38, V(&US<38>::I1)}});
}

// ---- the face's owner and owner list (cActiveAnim's, not under test) ----
uint32_t __fastcall FaceOwner(void *f, void *)
{
    Ev(evFaceAsk), Ev(Rec(P(f)));
    Counted();
    return P(U(kO));
}
uint32_t __fastcall FaceList(void *f, void *)
{
    Ev(evFaceAsk + 0x100), Ev(Rec(P(f)));
    Counted();
    return P(U(kLL));
}
void __fastcall OursPlan(void *f, void *) { LocoA::Update(LocoAdjusted(f), nullptr); }
void PlanFaceTable(int side)
{
    for (unsigned i = 0; i < kFaceSlotsLoco; ++i) gPlanFaceVt[i] = ImageSlot(locofx::kVTableFace, i);
    gPlanFaceVt[12] = V(&FaceOwner);
    gPlanFaceVt[13] = V(&FaceList);
    if (side) gPlanFaceVt[10] = V(&OursPlan);
}

// ---- the primary slots' recorders (both sides) ----
void PrimLog(void *self, unsigned slot)
{
    Ev(evPrim), Ev(slot), Ev(Rec(P(self)));
}
void PrimEnd()
{
    if (gMutate) gMutate();
}
uint8_t *Res(int i) { return i < 0 ? nullptr : U(kC0 + unsigned(i)); }
float __fastcall Rec11(void *self, void *, uint32_t scale, uint32_t key, uint32_t from, uint32_t to, void **first,
                       void **second, uint32_t *value, uint32_t *r1, uint32_t *r2, uint8_t *found)
{
    PrimLog(self, 11), Ev(scale), Ev(key), Ev(from), Ev(to);
    if (key == 7) ++gKey7;
    Counted();
    const Pair &p = gD.pairs[gPairK++ % 6];
    *found = uint8_t(p.found);
    *first = nullptr, *second = nullptr;
    if (p.first >= 0) {
        *first = Res(p.first), *value = p.value, *r1 = *r2 = p.r1;
        if (p.second >= 0) *second = Res(p.second), *r2 = p.r2;
    }
    PrimEnd();
    return F(gPairTurns ? p.turn : p.value);
}
uint32_t __fastcall Rec12(void *self, void *, void *a, void *b, uint32_t at, uint32_t low, uint32_t high, uint32_t *out)
{
    PrimLog(self, 12), Ev(Rec(P(a))), Ev(Rec(P(b))), Ev(at), Ev(low), Ev(high);
    Counted();
    const uint32_t *d = gD.place[gPlaceK++ % 8];
    const bool ok = a && b && (d[0] & 1);
    if (ok) *out = d[1];
    PrimEnd();
    return (d[0] & ~0xffu) | uint32_t(ok);
}
uint32_t __fastcall Rec13(void *self, void *, void *a, void *b, uint32_t atLow, uint32_t atHigh, uint32_t *low,
                          uint32_t *high)
{
    PrimLog(self, 13), Ev(Rec(P(a))), Ev(Rec(P(b))), Ev(atLow), Ev(atHigh);
    Counted();
    const uint32_t *d = gD.rates[gRatesK++ % 8];
    bool ok = false;
    if (!a) *low = 0, *high = 0;
    else if (!b || d[0] % 3 == 0) *low = *high = d[1]; // no second cycle, or no positive first length
    else if (d[0] % 3 == 1) *low = d[1];               // the second not longer
    else *low = d[1], *high = d[2], ok = true;
    PrimEnd();
    return (d[0] & ~0xffu) | uint32_t(ok);
}
uint32_t __fastcall Rec14(void *self, void *, void *a, void *b, uint32_t at, uint32_t *out)
{
    PrimLog(self, 14), Ev(Rec(P(a))), Ev(Rec(P(b))), Ev(at);
    Counted();
    const uint32_t *d = gD.weigh[gWeighK++ % 8];
    const bool ok = a && b && (d[0] & 1);
    *out = ok ? d[1] : B(1.0f);
    PrimEnd();
    return (d[0] & ~0xffu) | uint32_t(ok);
}
uint32_t __fastcall Rec15(void *self, void *, void *req, uint32_t scale, uint32_t start, uint32_t phase)
{
    PrimLog(self, 15), Ev(Rec(P(req))), Ev(scale), Ev(start), Ev(phase);
    gTurned = true;
    Counted();
    PrimEnd();
    return gD.take16[3];
}
uint32_t __fastcall Rec16(void *self, void *, void *req, uint32_t scale, uint32_t start, uint32_t distance,
                          const uint32_t *offset)
{
    PrimLog(self, 16), Ev(Rec(P(req))), Ev(scale), Ev(start), Ev(distance);
    for (unsigned i = 0; i < 3; ++i) Ev(offset[i]);
    Counted();
    const uint32_t r = gD.take16[gTakeK++ % 3];
    (r & 0xff ? gTook16 : gRefused16) = true;
    PrimEnd();
    return r;
}
struct Words21 {
    uint32_t w[21];
};
void *__fastcall Rec17(void *self, void *, Words21 s)
{
    PrimLog(self, 17);
    for (unsigned i = 0; i < 21; ++i) Ev(i < 2 ? Rec(s.w[i]) : i == 15 ? s.w[i] & 0xff : s.w[i]);
    ++gAdds, ++gSeventeens;
    Counted();
    void *const cycle = U(kCy0 + gCyK++ % kCyclesOut);
    PrimEnd();
    return cycle;
}
void *__fastcall Rec18(void *self, void *, void *cycle, uint32_t from, uint32_t to)
{
    PrimLog(self, 18), Ev(Rec(P(cycle))), Ev(from), Ev(to);
    --gAdds; // the start and end pairs' cycles (the moving cycles have no slot cycles)
    Counted();
    PrimEnd();
    return cycle;
}
void __fastcall Rec19(void *self, void *, uint32_t moving)
{
    PrimLog(self, 19), Ev(moving & 0xff);
    if (moving & 0xff) gMark1 = true;
    ++gMarks19;
    Counted();
    PrimEnd();
}
void PrimaryRecorders()
{
    gLocoBodyVt[11] = V(&Rec11), gLocoBodyVt[12] = V(&Rec12), gLocoBodyVt[13] = V(&Rec13);
    gLocoBodyVt[14] = V(&Rec14), gLocoBodyVt[15] = V(&Rec15), gLocoBodyVt[16] = V(&Rec16);
    gLocoBodyVt[17] = V(&Rec17), gLocoBodyVt[18] = V(&Rec18), gLocoBodyVt[19] = V(&Rec19);
}

// ---- the blend makers (stood in on both sides) ----
uint32_t Made(void **out, unsigned which)
{
    Ev(Rec(P(*out)));
    Counted();
    *out = U(which);
    ++gURef[which + 1];
    const uint32_t r = gD.madeByte[gMadeK++ % 2];
    if (gMutate) gMutate();
    return r;
}
bool StandTransition(void **out, float rate, int32_t loops, float start, float end, float a6, float a7, float a8,
                     float a9, float a10, float a11, uint32_t a12, float a13, float a14, float a15, float a16)
{
    Ev(evMake), Ev(0);
    for (float f : {rate, start, end, a6, a7, a8, a9, a10, a11, a13, a14, a15, a16}) Ev(B(f));
    Ev(uint32_t(loops)), Ev(a12);
    return (Made(out, kB0) & 0xff) != 0;
}
bool StandForSource(void **out, float rate, void *source, float a4, float a5, int32_t loops, float start, float end,
                    int32_t mode, float blendIn, float blendOut, float a12, float a13, float a14)
{
    Ev(evMake), Ev(1), Ev(Rec(P(source)));
    for (float f : {rate, a4, a5, start, end, blendIn, blendOut, a12, a13, a14}) Ev(B(f));
    Ev(uint32_t(loops)), Ev(uint32_t(mode));
    return (Made(out, kB1) & 0xff) != 0;
}

// ---- the draws ----
float Phase(std::mt19937 &rng) { return rng() % 4 == 0 ? 0.0f : rng() % 4 == 0 ? 0.5f : Ord(rng, 0, 1); }
float Key(std::mt19937 &rng) { return rng() % 2 ? -Ord(rng, 0.1f, 2) : rng() % 5 == 0 ? 0.0f : Ord(rng, 0, 2); }
void DrawCase(std::mt19937 &rng, Draw &d, float block[7])
{
    for (auto &row : d.ans)
        for (uint32_t &w : row) w = B(Ord(rng, -2, 2));
    d.pathNull = rng() % 14 == 0;
    d.checkOk = rng() % 14 != 0;
    d.checkWord = rng();
    const unsigned set = rng() % 14;
    d.setPick = set == 0 ? 2 : set == 1 ? 1 : 0;
    for (int32_t &f : d.find) f = rng() % 3 == 0 ? -1 : int32_t(rng() % kResources);
    for (auto &b : d.bracket) {
        b[0] = rng() % 4 == 0 ? -1 : int32_t(rng() % kResources);
        b[1] = b[0] == -1 || rng() % 3 == 0 ? -1 : int32_t(rng() % kResources);
    }
    const bool noWeights = rng() % 5 == 0;
    for (uint32_t &w : d.weights) w = noWeights || rng() % 3 ? 0 : B(Ord(rng, 0, 1));
    d.speedBlend = rng() % 3 == 0;
    for (Pair &p : d.pairs) {
        p.first = rng() % 5 == 0 ? -1 : int(rng() % kResources);
        p.second = p.first < 0 || rng() % 3 == 0 ? -1 : int(rng() % kResources);
        p.value = B(Ord(rng, 0.2f, 2)), p.r1 = B(Grid(rng)), p.r2 = B(Grid(rng));
        p.found = rng() % 2 ? 0 : rng() & 0xff;
    }
    for (auto &p : d.place) p[0] = rng(), p[1] = B(Ord(rng, 0, 1));
    for (auto &r : d.rates) r[0] = rng(), r[1] = B(Grid(rng)), r[2] = B(Grid(rng));
    for (auto &w : d.weigh) w[0] = rng(), w[1] = B(Ord(rng, 0, 1));
    for (uint32_t &t : d.take16) t = ByteAnswer(rng);
    for (uint32_t &m : d.madeByte) m = ByteAnswer(rng);

    // The node and the request's face.
    static const float kScales[] = {0.5f, 1.0f, 2.0f};
    const float scale = kScales[rng() % 3];
    d.ans[kN][67] = B(scale);
    d.ans[kN][77] = rng() % 4 == 0 ? 0x2fa18737u : rng();
    float length = rng() % 10 == 0 ? (rng() % 2 ? 0.0f : -Ord(rng, 0, 1)) : rng() % 3 ? Ord(rng, 0.2f, 1.2f)
                                                                                    : Ord(rng, 0.2f, 5);
    float from = rng() % 2 ? 0.0f : Ord(rng, 0, 1), to = rng() % 2 ? 1.0f : Ord(rng, 0, 1);
    uint32_t spans = rng() % 2 ? 1 : rng() % 4;
    // A walk exactly as long as the start and end pairs' first rates (on the grid: the sum exact), the edge of the
    // moving cycles' test (distance >= the pairs' sum).
    d.exact = rng() % 8 == 0;
    if (d.exact) {
        d.pairs[0].first = 0, d.pairs[1].first = 1;
        length = F(d.pairs[0].r1) + F(d.pairs[1].r1), from = 0.0f, to = 1.0f, spans = 1;
    }
    d.ans[kPA][22] = B(length), d.ans[kPA][20] = B(Ord(rng, -4, 4));
    d.ans[kRF][40] = B(from), d.ans[kRF][41] = B(to), d.ans[kRF][47] = spans, d.ans[kRF][49] = B(Ord(rng, 0.5f, 2));
    for (unsigned i = 0; i < 7; ++i) block[i] = Ord(rng, -2, 2);
    // The path's points: apart by the walk's distance (a straight walk) or not.
    const double distance = (std::max)(0.0,(double(to) - from + double(spans) - 1) * length);
    const float angle = Ord(rng, -3, 3), off = rng() % 3 == 0 ? Ord(rng, -0.5f, 0.5f) : 0.0f;
    for (unsigned i = 0; i < 3; ++i) d.points[0][i] = Ord(rng, -3, 3);
    // Sometimes a rise (the chord's length still the distance): the chord's z read too.
    const double chord = distance + off, rise = rng() % 3 == 0 ? Ord(rng, -0.4f, 0.4f) * chord : 0.0;
    const double flat = std::sqrt((std::max)(0.0, chord * chord - rise * rise));
    d.points[1][0] = d.points[0][0] + float(flat * std::cos(angle));
    d.points[1][1] = d.points[0][1] + float(flat * std::sin(angle));
    d.points[1][2] = d.points[0][2] + float(rise);
    d.rise = rise != 0.0;
    // The request.
    const float startHeading = Ord(rng, -4, 4);
    d.ans[kR][19] = B(startHeading);
    d.ans[kR][20] = B(rng() % 2 ? startHeading + (rng() % 3 == 0 ? 6.2831853f : 0.0f) : Ord(rng, -4, 4));
    d.ans[kR][21] = B(Ord(rng, -3, 3));
    d.ans[kR][24] = B(rng() % 5 == 0 ? 0.0f : Ord(rng, 0, 3));
    d.ans[kR][26] = B(Key(rng)), d.ans[kR][27] = B(Phase(rng));
    d.ans[kR][30] = B(Key(rng)), d.ans[kR][31] = B(rng() % 4 == 0 ? (rng() % 2 ? 0.5f : 1.0f) : Ord(rng, 0, 1.4f)); // the half-cycle wrap's edges too
    // The sets, the resources, the speed blend.
    for (unsigned q : {kQ, kQ2}) {
        d.ans[q][14] = rng() % 14 == 0 ? 0 : 1 + rng() % 5;
        d.ans[q][15] = B(Ord(rng, 0.5f, 3)), d.ans[q][16] = B(Ord(rng, 0.1f, 2));
    }
    for (unsigned c = 0; c < kResources; ++c) {
        uint32_t *r = d.ans[kC0 + c];
        r[39] = B(Grid(rng)), r[40] = B(Ord(rng, 0, 1)), r[41] = B(Ord(rng, 0.25f, 3)), r[43] = B(Ord(rng, 0, 1));
        r[44] = B(Ord(rng, 0.1f, 2)), r[45] = B(Ord(rng, -4, 4));
    }
    for (unsigned s : {20u, 21u, 22u}) d.ans[kSB][s] = B(Ord(rng, 0, 3));
}

DIFF_TEST(ActiveAnimLoco_Plan, 0x9fab70)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    shape::StandIn transition{0xae4900, &nGZSceneGraph::MakeTransitionBlend, &StandTransition};
    shape::StandIn forSource{0xae4d10, &nGZSceneGraph::MakeBlendForSource, &StandForSource};
    static const char *const names[] = {"no path",        "check refused",     "no set",          "an empty set",
                                        "turn in place",  "straight taken",    "straight refused", "short split",
                                        "pair retried",   "keyed start",       "keyed end",       "unblended",
                                        "speed blend",    "kind-300 handed",   "moving cycles",   "a call throws",
                                        "the walk planned", "the face row shifted", "an exact walk moving", "a rising straight walk taken"};
    Paths<std::size(names)> paths{names};
    static Draw draw;
    for (uint32_t seed = 0; seed < 4500; ++seed) {
        std::mt19937 rng(seed + 26000);
        const Layout l = DrawLayout(rng);
        float block[7];
        DrawCase(rng, draw, block);
        const unsigned oldSet = rng() % 3;
        int slotObjects[20];
        for (int &o : slotObjects) o = rng() % 3 ? -1 : int(rng() % kResources);
        const uint32_t throwAt = rng() % 8 == 0 ? 1 + rng() % 80 : 0;
        const uint32_t state0 = rng();
        Blob out[2];
        int how = 0;
        bool sawState5 = false, ref14 = false, took16 = false, refused16 = false, mark1 = false, turned = false;
        unsigned key7 = 0, adds = 0, calls = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 31);
            Begin(side, fill);
            svcfx::AddRange(gUArea, sizeof(gUArea), 0x30000000);
            svcfx::AddRange(gUVt, sizeof(gUVt), 0x31000000);
            svcfx::AddRange(gURow, sizeof(gURow), 0x32000000);
            svcfx::AddRange(gBlock, sizeof(gBlock), 0x33000000);
            svcfx::AddRange(gPlanFaceVt, sizeof(gPlanFaceVt), 0x34000000);
            PrimaryRecorders();
            LayObjects();
            gD = draw;
            for (unsigned i = 0; i < 7; ++i) gBlock[i] = block[i];
            gBlock[7] = 0;
            gPointK = gPairK = gPlaceK = gRatesK = gWeighK = gTakeK = gCyK = gMadeK = 0;
            gRState = state0;
            gSawState5 = gSawRef14 = gTook16 = gRefused16 = gMark1 = gTurned = false;
            gKey7 = gAdds = 0;
            PlanFaceTable(side);
            LayObjectRow(l);
            uint8_t *const face = gSelf + l.face;
            PutP(face, gPlanFaceVt);
            Put(face - 4, uint32_t(l.face - 0x100));
            PutP(gSelf + 0x44, oldSet == 0 ? nullptr : U(oldSet == 1 ? kQ : kQ2));
            for (unsigned i = 0; i < 20; ++i)
                PutP(gSelf + 0xa0 + 4 * i, slotObjects[i] < 0 ? nullptr : U(kC0 + unsigned(slotObjects[i])));
            Probe(gSelf + 0x34, 0xc0);
            Arm();
            Blob &b = out[side];
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                Slot(face, 10);
            });
            if (!side) {
                how = ended, calls = gLocoCalls;
                sawState5 = gSawState5, ref14 = gSawRef14, took16 = gTook16, refused16 = gRefused16;
                mark1 = gMark1, turned = gTurned, key7 = gKey7, adds = gAdds;
            }
            for (unsigned i = 0; i < kU; ++i) b.push_back(uint32_t(gURef[i]));
            b.push_back(gRState);
            End(b);
        }
        const Draw &d = draw;
        if (d.pathNull) paths.Hit(0);
        else if (!d.checkOk) paths.Hit(1);
        if (d.setPick == 2 && oldSet == 0 && calls > 8) paths.Hit(2);
        if (d.setPick != 2 && d.ans[d.setPick ? kQ2 : kQ][14] == 0 && calls > 8) paths.Hit(3);
        if (turned) paths.Hit(4);
        if (took16) paths.Hit(5);
        if (refused16) paths.Hit(6);
        if (sawState5) paths.Hit(7);
        if (key7 > 1) paths.Hit(8);
        if (adds) {
            paths.Hit(16);
            if (F(d.ans[kR][26]) >= 0) paths.Hit(9);
            if (F(d.ans[kR][30]) >= 0) paths.Hit(10);
            if (d.ans[kN][77] == 0x2fa18737u) paths.Hit(11);
            if (d.speedBlend) paths.Hit(12);
            if (Shifted(l)) paths.Hit(17);
        }
        if (ref14) paths.Hit(13);
        if (d.exact && adds) paths.Hit(18);
        if (d.rise && took16) paths.Hit(19);
        if (mark1) paths.Hit(14);
        if (how) paths.Hit(15);
        if (!svcfx::Same(ctx, out[0], out[1], "plan", seed)) return;
    }
    paths.Check(ctx, "plan");
}

// ---- slots 15 TurnToward (0x9fa6d0) and 16 BlendFromSource (0x9fa0e0), lane 261123r ----
// Called through the object's primary table copy (the image's slot on the original side, the hook's adapter on ours),
// with the same U objects as the plan above: R and its face RF (here also R's slot 5 SetDurationMs and RF's slot 15
// SetFadeTime), the set Q at +0x44 (5 At), the resources (43 Phase, 44 Time), the recorders of slots 11, 17 and 18 (the
// pair's answer drawn apart from its value), and nGZSceneGraph::MakeAnimationBlend 0xae4ef0 (ours, verified) stood in
// on both sides as MakeBlendForSource is: it logs its arguments and hands out a counted blend (B0), as both makers do
// whatever they answer (the blend is made before the answer is decided).
// Narrowings (written down for the report): the headings and the pairs' answers are finite or NaN (an infinite turn
// never leaves the wrap loops, on both sides); the set at +0x44 is never null (the still cycle is asked of it when a
// mark is set, and MarkCycles sets one only from a set); the makers always hand a blend; the settings' word 15 (the
// found byte, pushed as its whole stack word) compared by its low byte; the default floating-point environment only.

struct PairTurns {
    PairTurns() { gPairTurns = true; }
    ~PairTurns() { gPairTurns = false; }
    PairTurns(const PairTurns &) = delete;
    PairTurns &operator=(const PairTurns &) = delete;
};

bool StandAnimation(void **out, void *animation, float speed, int32_t loops, float start, float end, int32_t mode,
                    float blendIn, float blendOut, float a9, float a10, float a11)
{
    Ev(evMake), Ev(2), Ev(Rec(P(animation)));
    for (float f : {speed, start, end, blendIn, blendOut, a9, a10, a11}) Ev(B(f));
    Ev(uint32_t(loops)), Ev(uint32_t(mode));
    return (Made(out, kB0) & 0xff) != 0;
}

// The arguments of one call, as bits (passed as words: a float argument copied through the x87 would quiet a
// signalling NaN).
struct Call {
    uint32_t scale, start, phase, distance;
    float offset[3];
    int32_t mark0, mark1;
    unsigned kind; // the draw's class (the paths)
};
uint32_t AnyFloat(std::mt19937 &rng, float lo, float hi) { return Maybe(rng, Ord(rng, lo, hi), 5); }
uint32_t AnyNaN(std::mt19937 &rng) { return rng() % 2 ? QuietNaN(rng) : SignallingNaN(rng); }

// A side's start for slots 15 and 16: the plan's objects, the slot under test in the primary table copy.
void BeginSlot(int side, uint32_t seed, unsigned slot, const Draw &draw, uint32_t state0, int32_t mark0, int32_t mark1)
{
    std::mt19937 fill(seed * 5 + 37);
    Begin(side, fill);
    svcfx::AddRange(gUArea, sizeof(gUArea), 0x30000000);
    svcfx::AddRange(gUVt, sizeof(gUVt), 0x31000000);
    svcfx::AddRange(gURow, sizeof(gURow), 0x32000000);
    svcfx::AddRange(gBlock, sizeof(gBlock), 0x33000000);
    PrimaryRecorders();
    gLocoBodyVt[slot] = side ? (slot == 15 ? V(&LocoA::TurnToward) : V(&LocoA::BlendFromSource))
                             : ImageSlot(locofx::kVTable, slot);
    LayObjects();
    gD = draw;
    gPointK = gPairK = gPlaceK = gRatesK = gWeighK = gTakeK = gCyK = gMadeK = 0;
    gRState = state0;
    gAdds = gSeventeens = gAtCalls = 0;
    PutP(gSelf + 0x44, U(kQ));
    Put(gSelf + 0x48, uint32_t(mark0)), Put(gSelf + 0x4c, uint32_t(mark1));
    Probe(gSelf + 0x34, 0xc0);
    Arm();
}

void DrawTurn(std::mt19937 &rng, Draw &d, Call &c)
{
    float block[7];
    DrawCase(rng, d, block);
    constexpr float kPiF = 3.14159265f, kWrap = 2.984513f;
    uint32_t from = B(Ord(rng, -4, 4)), to = 0;
    c.kind = rng() % 9;
    switch (c.kind) {
    case 0: to = B(F(from) + Ord(rng, -25, 25)); break; // several wraps
    case 1: from = 0, to = B(-kPiF); break;             // the wraps' edges, and just past them
    case 2: from = 0, to = B(kWrap); break;
    case 3: from = 0, to = B(std::nextafter(kWrap, 4.0f)); break;
    case 4: from = 0, to = B(std::nextafter(-kPiF, -4.0f)); break;
    case 5: // a NaN heading (or two)
        to = AnyNaN(rng);
        if (rng() % 2) std::swap(from, to);
        if (rng() % 3 == 0) from = AnyNaN(rng), to = AnyNaN(rng);
        break;
    default: to = B(Ord(rng, -4, 4)); break;
    }
    d.ans[kR][19] = from, d.ans[kR][20] = to;
    Pair &p = d.pairs[0];
    p.value = Maybe(rng, Ord(rng, 0.2f, 2), 4), p.turn = rng();
    p.found = rng() % 2 ? 0 : rng() % 2 ? 1 : rng();
    d.ans[kRF][49] = AnyFloat(rng, 0.5f, 2);
    for (unsigned r = 0; r < kResources; ++r) d.ans[kC0 + r][43] = AnyFloat(rng, 0, 1);
    c.scale = AnyFloat(rng, 0.5f, 2), c.start = AnyFloat(rng, 0, 3), c.phase = AnyFloat(rng, 0, 1);
    c.mark0 = c.mark1 = -1;
}

DIFF_TEST(ActiveAnimLoco_TurnToward, 0x9fa6d0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    PairTurns turns;
    shape::StandIn animation{0xae4ef0, &nGZSceneGraph::MakeAnimationBlend, &StandAnimation};
    static const char *const names[] = {"no pair",     "turned",         "wrapped up",    "wrapped down",
                                        "a NaN heading", "a wrap's edge", "a call throws", "the blend refused",
                                        "flipped"};
    Paths<std::size(names)> paths{names};
    static Draw draw;
    using Fn = bool(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t);
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 rng(seed + 27000);
        Call c{};
        DrawTurn(rng, draw, c);
        const uint32_t throwAt = rng() % 8 == 0 ? 1 + rng() % 14 : 0;
        const uint32_t state0 = rng();
        Blob out[2];
        int how = 0;
        bool turned = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            BeginSlot(side, seed, 15, draw, state0, c.mark0, c.mark1);
            Blob &b = out[side];
            bool r = false;
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                r = reinterpret_cast<Fn>(gLocoBodyVt[15])(gSelf, U(kR), c.scale, c.start, c.phase);
            });
            if (!side) how = ended, turned = r;
            b.push_back(uint32_t(r));
            for (unsigned i = 0; i < kU; ++i) b.push_back(uint32_t(gURef[i]));
            b.push_back(gRState);
            End(b);
        }
        const Draw &d = draw;
        const double turn = double(F(d.ans[kR][20])) - F(d.ans[kR][19]);
        if (d.pairs[0].first < 0 && !how) paths.Hit(0);
        if (turned) paths.Hit(1);
        if (turn < -3.2) paths.Hit(2);
        if (turn > 3.0) paths.Hit(3);
        if (c.kind == 5) paths.Hit(4);
        if (c.kind >= 1 && c.kind <= 4) paths.Hit(5);
        if (how) paths.Hit(6);
        if (turned && !(d.madeByte[0] & 0xff)) paths.Hit(7);
        if (turned && (d.pairs[0].found & 0xff)) paths.Hit(8);
        if (!svcfx::Same(ctx, out[0], out[1], "turn", seed)) return;
    }
    paths.Check(ctx, "turn");
}

void DrawStraight(std::mt19937 &rng, Draw &d, Call &c)
{
    float block[7];
    DrawCase(rng, d, block);
    static const float kAxes[][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
    const unsigned shape = rng() % 6;
    if (shape == 0) {
        const float *a = kAxes[rng() % 4];
        c.offset[0] = a[0], c.offset[1] = a[1];
    } else if (shape == 1) {
        c.offset[0] = F(AnyNaN(rng)), c.offset[1] = rng() % 2 ? F(AnyNaN(rng)) : Ord(rng, -3, 3);
        if (rng() % 2) std::swap(c.offset[0], c.offset[1]);
    } else {
        c.offset[0] = Ord(rng, -3, 3), c.offset[1] = Ord(rng, -3, 3);
    }
    c.offset[2] = Ord(rng, -3, 3);
    const float heading = std::atan2(-c.offset[0], c.offset[1]);
    c.distance = rng() % 8 == 0 ? EdgeBits(rng) : B(Grid(rng));
    // The first pair's turn off the heading: none (the second pair never asked), within or at 0.01, anywhere within a
    // half turn, past it (the wrap loops), or NaN.
    c.kind = rng() % 7;
    static const float kNear[] = {0.005f, -0.005f, 0.01f, -0.01f, 0.0100001f, -0.0100001f};
    float delta = 0.0f;
    switch (c.kind) {
    case 0: break;
    case 1: delta = kNear[rng() % 6]; break;
    case 2: case 3: delta = Ord(rng, -3, 3); break;
    case 4: delta = (rng() % 2 ? 1 : -1) * Ord(rng, 3.2f, 12); break;
    case 5: break;
    default: delta = Ord(rng, -1, 1); break;
    }
    for (unsigned i = 0; i < 2; ++i) {
        Pair &p = d.pairs[i];
        p.first = rng() % 6 == 0 ? -1 : int(rng() % kResources);
        p.second = p.first < 0 || rng() % 3 == 0 ? -1 : int(rng() % kResources);
        // The rates about the distance: below, at or above it, or the same for both cycles.
        const uint32_t pick[] = {B(Grid(rng)), c.distance, B(Grid(rng))};
        p.r1 = pick[rng() % 3], p.r2 = rng() % 5 == 0 ? p.r1 : pick[rng() % 3];
        if (rng() % 10 == 0) p.r1 = EdgeBits(rng);
        p.value = rng() % 6 == 0 ? 0 : Maybe(rng, Ord(rng, 0.2f, 2), 6);
        p.found = rng() % 2 ? 0 : rng() % 2 ? 1 : rng();
        p.turn = i ? (rng() % 8 == 0 ? AnyNaN(rng) : B(Ord(rng, -4, 4)))
                   : c.kind == 5 ? AnyNaN(rng) : B(heading - delta);
    }
    for (unsigned r = 0; r < kResources; ++r)
        d.ans[kC0 + r][43] = AnyFloat(rng, 0, 1), d.ans[kC0 + r][44] = AnyFloat(rng, 0.1f, 2);
    d.ans[kRF][47] = rng() % 2 ? 1 + rng() % 3 : rng();
    d.ans[kRF][49] = AnyFloat(rng, 0.5f, 2);
    c.scale = AnyFloat(rng, 0.5f, 2), c.start = AnyFloat(rng, 0, 3);
    c.mark0 = rng() % 2 ? -1 : int32_t(rng() % 8);
    c.mark1 = rng() % 2 ? -1 : int32_t(rng() % 8);
}

DIFF_TEST(ActiveAnimLoco_BlendFromSource, 0x9fa0e0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    PairTurns turns;
    shape::StandIn forSource{0xae4d10, &nGZSceneGraph::MakeBlendForSource, &StandForSource};
    static const char *const names[] = {"none taken",        "one pair asked",     "two cycles",
                                        "one cycle of two",  "a still cycle",      "no still cycle",
                                        "a call throws",     "the blend refused",  "a NaN offset",
                                        "the turn wrapped",  "flipped",            "the same rates"};
    Paths<std::size(names)> paths{names};
    static Draw draw;
    using Fn = bool(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t, const float *);
    for (uint32_t seed = 0; seed < 5000; ++seed) {
        std::mt19937 rng(seed + 28000);
        Call c{};
        DrawStraight(rng, draw, c);
        const uint32_t throwAt = rng() % 8 == 0 ? 1 + rng() % 24 : 0;
        const uint32_t state0 = rng();
        Blob out[2];
        int how = 0;
        bool taken = false;
        unsigned pairsAsked = 0, cycles = 0, atCalls = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            BeginSlot(side, seed, 16, draw, state0, c.mark0, c.mark1);
            float *const offset = reinterpret_cast<float *>(gOut + 0x80);
            std::memcpy(offset, c.offset, sizeof(c.offset)); // as bits (a signalling NaN kept)
            Blob &b = out[side];
            bool r = false;
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                r = reinterpret_cast<Fn>(gLocoBodyVt[16])(gSelf, U(kR), c.scale, c.start, c.distance, offset);
            });
            if (!side) how = ended, taken = r, pairsAsked = gPairK, cycles = gSeventeens, atCalls = gAtCalls;
            b.push_back(uint32_t(r));
            for (unsigned i = 0; i < kU; ++i) b.push_back(uint32_t(gURef[i]));
            b.push_back(gRState);
            End(b);
        }
        const Draw &d = draw;
        if (!how && !taken) paths.Hit(0);
        if (taken && pairsAsked == 1) paths.Hit(1);
        if (cycles == 2) paths.Hit(2);
        if (taken && pairsAsked == 2 && cycles == 1) paths.Hit(3);
        if (atCalls) paths.Hit(4);
        const Pair &p0 = d.pairs[0];
        const uint32_t r2 = p0.second >= 0 ? p0.r2 : p0.r1;
        if (taken && p0.first >= 0 && !(F(c.distance) > F(r2)) && F(p0.r1) > F(c.distance) && c.mark0 == -1 &&
            c.mark1 == -1)
            paths.Hit(5);
        if (how) paths.Hit(6);
        if (taken && !(d.madeByte[0] & 0xff)) paths.Hit(7);
        if (c.offset[0] != c.offset[0] || c.offset[1] != c.offset[1]) paths.Hit(8);
        if (c.kind == 4 && pairsAsked == 2) paths.Hit(9);
        if (cycles && ((p0.first >= 0 && (p0.found & 0xff)) || (d.pairs[1].first >= 0 && (d.pairs[1].found & 0xff))))
            paths.Hit(10);
        if (cycles && p0.second >= 0 && p0.r1 == p0.r2) paths.Hit(11);
        if (!svcfx::Same(ctx, out[0], out[1], "straight", seed)) return;
    }
    paths.Check(ctx, "straight");
}

// ---- part slot 0 PlanFromRequest (0x9fdaa0), lane 261123r ----
// Called through a copy of the part's table (the image's thunk on the original side; our body behind the same
// adjustment on ours), with the plan's U objects: the owner's request R (22 State, 24 Speed, 23 the duration without a
// speed blend, 25 SpeedBlend, 27 StartPhase, 13 SetEndPhase, 7 SetBlend, 18 Path) and its face RF (56 CanFade, 62 the
// time, 13 SetMode, 60 IsBusy, 15 SetFadeTime, 16 SetBlend, 35/39 the start and now ticks, 49 Rate, 12 SetFloat30), the
// list's source S (10 the node), the node N (67 the scale), the set Q at +0x44 or null (5 At, 15/16 the longest
// cycles), the object's cycles vector at +0x34 of V cycles (each its cILocoCycle slots, see LayObjects) and their
// instances I, the resources (38 Kind, 40/41/43/44), the recorders of slots 11, 14, 17, 18 and 19, and the blend makers
// stood in as for the plan (the transition blend B0 asked 14 Length and 24 Integral).
// Input range: QueryInterface on the owner and the list always answers (the original dereferences both answers with no
// test, at 0x9fdbaa and 0x9fdb7a, as Update does). Narrowings (written down for the report): the makers always hand a blend; the vector's cycles
// are distinct; the settings' word 15 compared by its low byte; the part kept at least 8 bytes after the face; the
// default floating-point environment only.

void __fastcall OursPlanFrom(void *p, void *, uint32_t toEndPose, uint32_t addStill)
{
    LocoA::PlanFromRequest(LocoAdjusted(p), nullptr, toEndPose, addStill);
}

struct FromDraw {
    bool nodeNull, setNull;
    unsigned count, room, order[6], inner[6], other[6];
    int32_t mark0;
    uint32_t toEnd, addStill, state0, throwAt, tickDelta;
};

uint32_t ByteWord(std::mt19937 &rng)
{
    const uint32_t low = rng() % 3 == 0 ? 0 : rng() % 2 ? 1 : 1 + rng() % 255;
    return rng() % 2 ? (rng() & 0xffffff00u) | low : low;
}

void DrawFrom(std::mt19937 &rng, Draw &d, FromDraw &f)
{
    float block[7];
    DrawCase(rng, d, block);
    f.nodeNull = rng() % 10 == 0;
    f.setNull = rng() % 6 == 0;
    const unsigned st = rng() % 10;
    f.state0 = st < 5 ? 5 : st < 7 ? 6 : st == 7 ? 4 : rng();
    uint32_t *rf = d.ans[kRF];
    rf[56] = rng() % 5 ? (rng() | 1) : rng() & ~0xffu; // CanFade, mostly
    rf[60] = ByteAnswer(rng);
    const float time = Ord(rng, 0, 3);
    rf[62] = Maybe(rng, time, 10);
    rf[35] = rng();
    static const int32_t kTicks[] = {0, 1, 24, 25, 26, 100, -5};
    f.tickDelta = rng() % 3 ? uint32_t(kTicks[rng() % 7]) : rng() % 400;
    rf[39] = rf[35] + f.tickDelta;
    rf[49] = AnyFloat(rng, 0.5f, 2);
    uint32_t *r = d.ans[kR];
    r[24] = rng() % 3 == 0 ? 0 : rng() % 4 == 0 ? B(-Ord(rng, 0.1f, 2)) : Maybe(rng, Ord(rng, 0.1f, 3), 10);
    r[23] = Maybe(rng, Ord(rng, 0, 2000), 10);
    static const float kPhases[] = {0.0f, 0.166666672f, 0.666666687f, 0.5f, 1.0f, 0.25f};
    const unsigned ph = rng() % 10;
    if (ph < 6) {
        float p = kPhases[ph];
        if (rng() % 3 == 0) p = std::nextafter(p, rng() % 2 ? 2.0f : -1.0f);
        r[27] = B(p);
    } else if (ph == 6) {
        r[27] = AnyNaN(rng);
    } else {
        r[27] = Maybe(rng, Ord(rng, 0, 1), 10);
    }
    d.ans[kSB][21] = Maybe(rng, Ord(rng, 0, 3), 10);
    d.ans[kB0][14] = Maybe(rng, Ord(rng, 0, 4), 10);
    d.ans[kB0][24] = Maybe(rng, Ord(rng, 0, 4), 10);
    d.ans[kPA][22] = rng() % 5 == 0 ? 0 : rng() % 5 == 0 ? B(-Ord(rng, 0, 2)) : Maybe(rng, Ord(rng, 0.1f, 4), 10);
    for (unsigned q : {kQ, kQ2}) d.ans[q][15] = AnyFloat(rng, 0.5f, 3), d.ans[q][16] = AnyFloat(rng, 0.1f, 2);
    static const uint32_t kKinds[] = {6, 7, 100, 150, 199, 99, 200, 3, 0};
    for (unsigned c = 0; c < kResources; ++c) {
        uint32_t *res = d.ans[kC0 + c];
        res[38] = kKinds[rng() % std::size(kKinds)];
        res[40] = AnyFloat(rng, 0, 1), res[41] = AnyFloat(rng, 0.25f, 3);
        res[43] = AnyFloat(rng, 0, 1), res[44] = AnyFloat(rng, 0.1f, 2);
    }
    // The vector: distinct cycles in a drawn order.
    f.count = rng() % 7, f.room = rng() % 3;
    for (unsigned i = 0; i < 6; ++i) f.order[i] = i;
    std::shuffle(std::begin(f.order), std::end(f.order), rng);
    for (unsigned v = 0; v < 6; ++v) {
        uint32_t *c = d.ans[kV0 + v];
        const unsigned m = rng() % 8;
        f.inner[v] = m < 3 ? 0 : m < 6 ? 1 : m == 6 ? 2 : 3;
        f.other[v] = rng() % 6;
        c[34] = rng() % 6 == 0 ? P(U(kCy0 + rng() % kCyclesOut)) : 0; // Inner
        c[36] = rng() % 6 == 0 ? 0 : P(U(kC0 + rng() % kResources));  // Resource
        c[37] = rng() % 3 == 0 ? P(U(kC0 + rng() % kResources)) : 0;  // Ref10
        c[41] = rng() % 8 == 0 ? (rng() % 2 ? B(-1.0f) : AnyNaN(rng)) : Maybe(rng, Ord(rng, 0, 3), 10); // Rate
        c[42] = rng() % 8 == 0 ? (rng() % 2 ? B(-1.0f) : AnyNaN(rng)) : Maybe(rng, Ord(rng, 0, 3), 10); // Length
        c[46] = AnyFloat(rng, 0, 1);
        c[51] = rng() % 6 == 0 ? 0 : AnyFloat(rng, 0.1f, 2);
        c[52] = AnyFloat(rng, 0.1f, 2);
        c[53] = rng() % 4 == 0 ? B(FLT_MAX) : AnyFloat(rng, 0, 3);
        c[56] = ByteAnswer(rng);
        c[60] = rng() % 3 == 0 ? P(U(kI0 + rng() % 2)) : 0; // Instance6c
    }
    // Two edges the ordered draws miss: a moving cycle whose time left over its Float40 is exactly a half (the
    // 0.5 >= test), and a zero time with a zero duration (the left after the first 25 ticks exactly 0, the >= 0 test).
    for (unsigned v = 0; v < 6; ++v) {
        uint32_t *c = d.ans[kV0 + v];
        if (rng() % 5 != 0) continue;
        volatile float left = F(c[42]) - F(rf[62]);
        c[51] = B(left * 2.0f), c[53] = B(FLT_MAX);
    }
    if (rng() % 8 == 0) rf[62] = B(0.0f), r[23] = B(0.0f), d.ans[kSB][21] = B(0.0f);
    static const int32_t kAnswers38[] = {-1, 0, 1, 2};
    for (unsigned i = 0; i < 2; ++i) d.ans[kI0 + i][38] = uint32_t(kAnswers38[rng() % 4]);
    f.mark0 = rng() % 4 == 0 ? -1 : int32_t(rng() % 8);
    f.toEnd = ByteWord(rng), f.addStill = ByteWord(rng);
    f.throwAt = rng() % 8 == 0 ? 1 + rng() % 70 : 0;
}

DIFF_TEST(ActiveAnimLoco_PlanFromRequest, 0x9fdaa0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    shape::StandIn transition{0xae4900, &nGZSceneGraph::MakeTransitionBlend, &StandTransition};
    shape::StandIn forSource{0xae4d10, &nGZSceneGraph::MakeBlendForSource, &StandForSource};
    static const char *const names[] = {
        "state bail",       "stopped",            "kind 7 bail",       "moving bail",       "cycles removed",
        "next window",      "window wrapped",     "eased",             "end pose kind 6",   "end pose pair",
        "end pose no pair", "Ref10 blended",      "LengthWeight asked", "still added",      "ticks taken",
        "speed blend",      "path fraction",      "instance set",      "a call throws",     "no set",
        "nothing chosen",   "the part row shifted"};
    Paths<std::size(names)> paths{names};
    static Draw draw;
    using Fn = void(__thiscall *)(void *, uint32_t, uint32_t);
    for (uint32_t seed = 0; seed < 8000; ++seed) {
        std::mt19937 rng(seed + 29000);
        Layout l = DrawLayout(rng);
        if (l.part < l.face + 8) l.part = l.face + 8; // the part after the moved face (both written here)
        FromDraw f{};
        DrawFrom(rng, draw, f);
        Blob out[2];
        int how = 0;
        bool stopped = false, endPhase = false, fraction = false, instance = false, ref10 = false, window = false;
        bool laps2 = false;
        unsigned marked = 0, marks19 = 0, f44 = 0, kind = 0, clears = 0, adds = 0, weighs = 0, pairs = 0, made = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 41);
            Begin(side, fill);
            svcfx::AddRange(gUArea, sizeof(gUArea), 0x30000000);
            svcfx::AddRange(gUVt, sizeof(gUVt), 0x31000000);
            svcfx::AddRange(gURow, sizeof(gURow), 0x32000000);
            svcfx::AddRange(gBlock, sizeof(gBlock), 0x33000000);
            svcfx::AddRange(gPlanFaceVt, sizeof(gPlanFaceVt), 0x34000000);
            PrimaryRecorders();
            if (side) gLocoPartVt[0] = V(&OursPlanFrom);
            LayObjects();
            gD = draw;
            std::memset(gBlock, 0, sizeof(gBlock));
            gPointK = gPairK = gPlaceK = gRatesK = gWeighK = gTakeK = gCyK = gMadeK = 0;
            gRState = f.state0;
            gNodeNull = f.nodeNull;
            for (unsigned v = 0; v < 6; ++v) gInnerMode[v] = f.inner[v], gInnerOther[v] = f.other[v];
            gMarkedV = gMarks19 = gF44Calls = gLastKind = gClears = gSeventeens = gAdds = 0;
            gStopped = gEndPhaseSet = gFraction = gInstanceSet = gRef10Seen = gWindow = gLaps2 = false;
            PlanFaceTable(side);
            LayObjectRow(l);
            uint8_t *const face = gSelf + l.face;
            PutP(face, gPlanFaceVt);
            Put(face - 4, uint32_t(l.face - 0x100));
            uint8_t *const part = gSelf + l.part;
            PutP(part, gLocoPartVt);
            Put(part - 4, uint32_t(l.part - 0x10c));
            LayVector(gSelf + 0x34, fill, f.count, f.room, [&](unsigned i) { return P(U(kV0 + f.order[i])); });
            PutP(gSelf + 0x44, f.setNull ? nullptr : U(kQ));
            Put(gSelf + 0x48, uint32_t(f.mark0));
            Probe(gSelf + 0x34, 0xc0);
            Arm();
            Blob &b = out[side];
            const int ended = Ended(b, [&] {
                gThrowAt = f.throwAt;
                reinterpret_cast<Fn>(gLocoPartVt[0])(part, f.toEnd, f.addStill);
            });
            if (!side) {
                how = ended, stopped = gStopped, endPhase = gEndPhaseSet, fraction = gFraction;
                instance = gInstanceSet, ref10 = gRef10Seen, window = gWindow, laps2 = gLaps2;
                marked = gMarkedV, marks19 = gMarks19, f44 = gF44Calls, kind = gLastKind, clears = gClears;
                adds = gSeventeens, weighs = gWeighK, pairs = gPairK, made = gMadeK;
            }
            // the vector's entries as they are left
            const uint32_t begin = Word(gSelf + 0x34), end = Word(gSelf + 0x38);
            if (begin && end >= begin && end - begin <= 4 * 8)
                for (uint32_t at = begin; at < end; at += 4) b.push_back(Rec(Word(Ptr(at))));
            for (unsigned i = 0; i < kU; ++i) b.push_back(uint32_t(gURef[i]));
            b.push_back(gRState);
            End(b);
        }
        const Draw &d = draw;
        const bool fades = (d.ans[kRF][56] & 0xff) != 0;
        if (!how && !marks19) {
            if (f.state0 != 5 && f.state0 != 6 && fades) paths.Hit(0);
            else if (kind == 7) paths.Hit(2);
            else if (kind - 100 <= 99) paths.Hit(3);
        }
        if (stopped) paths.Hit(1);
        if (clears) paths.Hit(4);
        if (window) paths.Hit(5);
        if (window && laps2) paths.Hit(6);
        if (window && f44 >= 2) paths.Hit(7);
        if (made && kind == 6) paths.Hit(8);
        if (made && adds && (f.toEnd & 0xff)) paths.Hit(9);
        if (made && !adds && (f.toEnd & 0xff) && pairs) paths.Hit(10);
        if (made && ref10 && pairs) paths.Hit(11);
        if (weighs) paths.Hit(12);
        if (made && !(f.toEnd & 0xff) && (f.addStill & 0xff) && adds) paths.Hit(13);
        if (made && int32_t(f.tickDelta) >= 25) paths.Hit(14);
        if (made && d.speedBlend) paths.Hit(15);
        if (fraction) paths.Hit(16);
        if (instance) paths.Hit(17);
        if (how) paths.Hit(18);
        if (marked && f.setNull && !how) paths.Hit(19);
        if (!marked && !how && marks19) paths.Hit(20);
        if (made && Shifted(l)) paths.Hit(21);
        (void)endPhase;
        if (!svcfx::Same(ctx, out[0], out[1], "plan-from", seed)) return;
    }
    paths.Check(ctx, "plan-from");
}

} // namespace
