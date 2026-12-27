// Shape tests for the slot classes cTSSlot / cTSObjectSlot / cTSRoutingSlot / cTSTargetSlot (src/ts/cTSSlot.h): the three
// creators (0x4db030, 0x4db160, 0x4db380), every slot body of both faces, the reference-counting slots and the destructors.
// Objects start as the same random bytes on both sides (guarded); word 0 and the second face's word are the game's tables
// on the original side and ours on ours (vtpair); the original's slot bodies run on the original side by their RVAs, with
// the second face's `this` at +0x20 exactly as the game's callers hold it.
#include "difftest.h"
#include "free_scope.h"
#include "fuzz_helpers.h"
#include "ts/cTSSlot.h"
#include "ts/cTSSlotDescriptor.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <type_traits>

namespace {
template <class T>
struct Guarded {
    uint8_t before[16];
    alignas(T) uint8_t object[sizeof(T)];
    uint8_t after[16];
};

template <class T, size_t Off>
const void *TableAt()
{
    static T sample;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&sample) + Off, sizeof(vt));
    return vt;
}
// cTSSlot's own table (0xdcd478) is the original's base class table; nothing constructs one in the game.
const void *SlotTable() { return TableAt<cTSSlot, 0>(); }
const vtpair::Entry kPairs[] = {
    {"cTSSlot", cTSSlot::kVTable, &SlotTable},
    {"cTSObjectSlot", cTSObjectSlot::kVTable, &TableAt<cTSObjectSlot, 0>},
    {"cTSObjectSlot face", cTSObjectSlot::kFaceVTable, &TableAt<cTSObjectSlot, 0x20>},
    {"cTSRoutingSlot", cTSRoutingSlot::kVTable, &TableAt<cTSRoutingSlot, 0>},
    {"cTSRoutingSlot face", cTSRoutingSlot::kFaceVTable, &TableAt<cTSRoutingSlot, 0x20>},
    {"cTSTargetSlot", cTSTargetSlot::kVTable, &TableAt<cTSTargetSlot, 0>},
    {"cTSTargetSlot face", cTSTargetSlot::kFaceVTable, &TableAt<cTSTargetSlot, 0x20>},
};
REGISTER_VT_PAIRS(kPairs);

template <class T>
Guarded<T> Seeded(uint32_t seed, bool gameSide, bool twoFaces)
{
    Guarded<T> g;
    std::mt19937 rng(seed);
    for (auto &b : g.before) b = uint8_t(rng());
    for (auto &b : g.object) b = uint8_t(rng());
    for (auto &b : g.after) b = uint8_t(rng());
    const void *words[2] = {TableAt<T, 0>(), twoFaces ? TableAt<T, 0x20>() : nullptr};
    for (int face = 0; face < (twoFaces ? 2 : 1); ++face) {
        uint32_t w = uint32_t(uintptr_t(words[face]));
        if (gameSide) w = vtpair::ToGame(w);
        std::memcpy(g.object + face * 0x20, &w, 4);
    }
    return g;
}

float FloatOf(uint32_t bits) { float f; std::memcpy(&f, &bits, 4); return f; }
uint32_t BitsOf(float f) { uint32_t b; std::memcpy(&b, &f, 4); return b; }
uint32_t ToBits(float f) { return BitsOf(f); }
uint32_t ToBits(bool b) { return b ? 1u : 0u; }
uint32_t ToBits(uint8_t v) { return v; }
uint32_t ToBits(int16_t v) { return uint16_t(v); }
uint32_t ToBits(uint32_t v) { return v; }
uint32_t ToBits(int32_t v) { return uint32_t(v); }
uint32_t ToBits(const void *p) { return uint32_t(uintptr_t(p)); }

// What a slot returns and takes (the arguments reach both sides as the raw words a, b, c).
enum class Ret { V, U, B, H, F, P };   // void, 32-bit integer, bool (al), 16-bit integer (ax), float (st0), pointer
enum class Arg { None, U, F, UU, FFF, Bool, Dir, Idx3, IdxU, Kind };

struct Op {
    const char *name;
    uint32_t rva;
    Ret ret;
    Arg arg;
    uint32_t (*ours)(void *face, uint32_t a, uint32_t b, uint32_t c);
};

template <class R>
uint32_t CallOrig(difftest::Context &ctx, uint32_t rva, void *p, Arg arg, uint32_t a, uint32_t b, uint32_t c)
{
    auto finish = [](auto &&call) -> uint32_t {
        if constexpr (std::is_void_v<R>) {
            call();
            return 0;
        } else {
            return ToBits(call());
        }
    };
    switch (arg) {
    case Arg::None: {
        auto f = ctx.Original<R(__thiscall *)(void *)>(rva);
        return finish([&] { return f(p); });
    }
    case Arg::U: case Arg::Dir: case Arg::Kind: case Arg::Bool: {
        auto f = ctx.Original<R(__thiscall *)(void *, uint32_t)>(rva);
        return finish([&] { return f(p, a); });
    }
    case Arg::F: {
        auto f = ctx.Original<R(__thiscall *)(void *, float)>(rva);
        return finish([&] { return f(p, FloatOf(a)); });
    }
    case Arg::UU: case Arg::IdxU: case Arg::Idx3: {
        auto f = ctx.Original<R(__thiscall *)(void *, uint32_t, uint32_t)>(rva);
        return finish([&] { return f(p, a, b); });
    }
    case Arg::FFF: {
        auto f = ctx.Original<R(__thiscall *)(void *, float, float, float)>(rva);
        return finish([&] { return f(p, FloatOf(a), FloatOf(b), FloatOf(c)); });
    }
    }
    return 0;
}

uint32_t CallOriginal(difftest::Context &ctx, const Op &op, void *p, uint32_t a, uint32_t b, uint32_t c)
{
    switch (op.ret) {
    case Ret::V: return CallOrig<void>(ctx, op.rva, p, op.arg, a, b, c);
    case Ret::U: return CallOrig<uint32_t>(ctx, op.rva, p, op.arg, a, b, c);
    case Ret::B: return CallOrig<uint8_t>(ctx, op.rva, p, op.arg, a, b, c);
    case Ret::H: return CallOrig<int16_t>(ctx, op.rva, p, op.arg, a, b, c);
    case Ret::F: return CallOrig<float>(ctx, op.rva, p, op.arg, a, b, c);
    case Ret::P: return CallOrig<const void *>(ctx, op.rva, p, op.arg, a, b, c);
    }
    return 0;
}

constexpr uint32_t kFloatEdges[] = {0, 0x80000000, 1, 0x7f800000, 0xff800000, 0x7fc12345, 0x3f800000, 0xbf800000,
                                    0x3e400000, 0xfffffffe, 0xffffffff, 0x12345678};

// The argument words of the i-th case for an op.
void Args(Arg kind, unsigned i, uint32_t seed, uint32_t &a, uint32_t &b, uint32_t &c)
{
    std::mt19937 rng(seed * 7919u + i);
    const uint32_t r1 = rng(), r2 = rng(), r3 = rng();
    const uint32_t e = kFloatEdges[i % std::size(kFloatEdges)];
    a = r1; b = r2; c = r3;
    switch (kind) {
    case Arg::F: a = i < std::size(kFloatEdges) ? e : r1; break;
    case Arg::FFF: a = i < std::size(kFloatEdges) ? e : r1; b = kFloatEdges[(i + 5) % std::size(kFloatEdges)]; break;
    case Arg::Bool: a = i & 1; break;
    case Arg::Dir: a = i % 12; break;                       // 0..7 are directions; 8..11 must be refused or ignored
    case Arg::Idx3: a = i % 3; break;
    case Arg::IdxU: a = i % 3; b = r2; break;
    case Arg::Kind: a = i % 16; break;
    default: break;
    }
}

template <class T>
void RunOps(difftest::Context &ctx, const char *group, const Op *ops, size_t count, size_t faceOffset, bool twoFaces,
            uint32_t seedBase)
{
    for (size_t k = 0; k < count; ++k) {
        const Op &op = ops[k];
        for (unsigned i = 0; i < 24; ++i) {
            uint32_t a, b, c;
            const uint32_t seed = seedBase + uint32_t(k) * 131u + i;
            Args(op.arg, i, seed, a, b, c);
            Guarded<T> og = Seeded<T>(seed, true, twoFaces), ug = Seeded<T>(seed, false, twoFaces);
            if constexpr (std::is_same_v<T, cTSRoutingSlot>) {
                // Random flags alone leave single-bit cases to chance: every fourth case has none, only bit 7, only bit 8 or all.
                const uint32_t flagCases[4] = {0, 0x80, 0x100, 0xffffffff};
                // The second twelve shift the pairing, so bit 8 also meets direction 8 and bit 7 direction 7 (Dir is i % 12).
                const unsigned f = i < 12 ? i % 4 : (i % 4 + 2) % 4;
                if (i % 4 != 3 || (i / 4) % 2) {
                    std::memcpy(og.object + 0x30, &flagCases[f], 4);
                    std::memcpy(ug.object + 0x30, &flagCases[f], 4);
                }
            }
            void *po = og.object + faceOffset, *pu = ug.object + faceOffset;
            uint32_t ro = CallOriginal(ctx, op, po, a, b, c);
            uint32_t ru = op.ours(pu, a, b, c);
            if (op.ret == Ret::P) {
                ro -= uint32_t(uintptr_t(po));
                ru -= uint32_t(uintptr_t(pu));
            }
            bool same = ro == ru;
            if (op.ret == Ret::F && !same) same = FloatOf(ro) != FloatOf(ro) && FloatOf(ru) != FloatOf(ru);
            if (op.ret == Ret::V) same = true;
            if (!same) ctx.Fail("%s %s (0x%x) args %08x %08x %08x: returned %08x, ours %08x", group, op.name, op.rva, a, b, c, ro, ru);
            if (!vtpair::SameBytes(&og, &ug, sizeof(og)))
                ctx.Fail("%s %s (0x%x) args %08x %08x %08x: object bytes differ", group, op.name, op.rva, a, b, c);
            ++ctx.cases;
        }
    }
}

#define RET(T, expr) [](void *p, uint32_t a, uint32_t b, uint32_t c) -> uint32_t { \
    auto *o = static_cast<T *>(p); (void)o; (void)a; (void)b; (void)c; return ToBits(expr); }
#define VOID(T, expr) [](void *p, uint32_t a, uint32_t b, uint32_t c) -> uint32_t { \
    auto *o = static_cast<T *>(p); (void)o; (void)a; (void)b; (void)c; expr; return 0; }
#define RET_FACE(T, expr) [](void *p, uint32_t a, uint32_t b, uint32_t c) -> uint32_t { \
    auto *o = reinterpret_cast<T *>(p); (void)o; (void)a; (void)b; (void)c; return ToBits(expr); }

// Slots 4..15 of the cITSSlot face of every slot class (the same bodies in all four tables).
#define SLOT_OPS(OPS) \
    {"GetX", 0x4db680, Ret::F, Arg::None, RET(cITSSlot, o->GetX())}, \
    {"GetY", 0x164260, Ret::F, Arg::None, RET(cITSSlot, o->GetY())}, \
    {"GetZ", 0x2a3870, Ret::F, Arg::None, RET(cITSSlot, o->GetZ())}, \
    {"GetSegmentId", 0x149d00, Ret::U, Arg::None, RET(cITSSlot, o->GetSegmentId())}, \
    {"GetFlags", 0x148ba0, Ret::U, Arg::None, RET(cITSSlot, o->GetFlags())}, \
    {"GetUnidentified1C", 0x147d00, Ret::U, Arg::None, RET(cITSSlot, o->GetUnidentified1C())}, \
    {"SetX", 0x4dca00, Ret::V, Arg::F, VOID(cITSSlot, o->SetX(FloatOf(a)))}, \
    {"SetY", 0x4dca10, Ret::V, Arg::F, VOID(cITSSlot, o->SetY(FloatOf(a)))}, \
    {"SetZ", 0x4098a0, Ret::V, Arg::F, VOID(cITSSlot, o->SetZ(FloatOf(a)))}, \
    {"SetSegmentId", 0x20daf0, Ret::V, Arg::U, VOID(cITSSlot, o->SetSegmentId(int32_t(a)))}, \
    {"SetFlags", 0x47fc80, Ret::V, Arg::U, VOID(cITSSlot, o->SetFlags(a))}, \
    {"SetUnidentified1C", 0x229f50, Ret::V, Arg::U, VOID(cITSSlot, o->SetUnidentified1C(a))},

const Op kSlotFace[] = {SLOT_OPS(0)};

const Op kObjectFace[] = {
    {"AsSlot", 0x1f0880, Ret::P, Arg::None, RET_FACE(cITSObjectSlot, o->AsSlot())},
    {"GetOccupantId", 0x4db550, Ret::H, Arg::None, RET_FACE(cITSObjectSlot, o->GetOccupantId())},
    {"GetPlacementKind", 0x46390, Ret::U, Arg::None, RET_FACE(cITSObjectSlot, o->GetPlacementKind())},
    {"GetUnidentified2C", 0x145770, Ret::U, Arg::None, RET_FACE(cITSObjectSlot, o->GetUnidentified2C())},
    {"TestsFlagBit0", 0x4db970, Ret::B, Arg::None, RET_FACE(cITSObjectSlot, o->TestsFlagBit0())},
    {"SetOccupantId", 0x2b7070, Ret::V, Arg::U, VOID(cITSObjectSlot, o->SetOccupantId(int16_t(a)))},
    {"SetPlacementKind", 0x4dc850, Ret::V, Arg::Kind, VOID(cITSObjectSlot, o->SetPlacementKind(a))},
    {"SetUnidentified2C", 0x149c60, Ret::V, Arg::U, VOID(cITSObjectSlot, o->SetUnidentified2C(a))},
    {"GetMaskForKind", 0x4db4c0, Ret::U, Arg::Kind, RET_FACE(cITSObjectSlot, o->GetMaskForKind(a))},
};
const Op kObjectSlot0[] = {
    SLOT_OPS(0)
    {"GetPlacementKindDirect", 0x15f390, Ret::U, Arg::None, RET(cTSObjectSlot, o->GetPlacementKindDirect())},
};

#define RS(name, rva, ret, arg, expr) {name, rva, Ret::ret, Arg::arg, RET_FACE(cITSRoutingSlot, expr)}
#define RV(name, rva, arg, expr) {name, rva, Ret::V, Arg::arg, VOID(cITSRoutingSlot, expr)}
const Op kRoutingFace[] = {
    RS("AsSlot", 0x1f0880, P, None, o->AsSlot()),
    RS("GetRoutingFlags", 0x149cf0, U, None, o->GetRoutingFlags()),
    RS("AllowsAnyApproach", 0x4db940, B, None, o->AllowsAnyApproach()),
    RV("ClearApproachDirections", 0x4dc940, None, o->ClearApproachDirections()),
    RS("HasApproachDirection", 0x4db900, B, Dir, o->HasApproachDirection(int32_t(a))),
    RV("AddApproachDirection", 0x4dafc0, Dir, o->AddApproachDirection(a)),
    RS("IsFacingAny", 0x4db8d0, B, None, o->IsFacingAny()),
    RV("SetFacingAny", 0x4dafb0, None, o->SetFacingAny()),
    RS("IsFacingAway", 0x4db930, B, None, o->IsFacingAway()),
    RV("SetFacingAway", 0x4db020, None, o->SetFacingAway()),
    RS("IsFacingToward", 0x4db920, B, None, o->IsFacingToward()),
    RV("SetFacingToward", 0x4db010, None, o->SetFacingToward()),
    RS("GetFacing", 0x15f390, U, None, o->GetFacing()),
    RV("SetFacing", 0x4dc7f0, Dir, o->SetFacing(a)),
    RS("IgnoresRoom", 0x4db4e0, B, None, o->IgnoresRoom()),
    RV("SetIgnoresRoom", 0x4dc8e0, Bool, o->SetIgnoresRoom(a != 0)),
    RS("IgnoresWall", 0x4db500, B, None, o->IgnoresWall()),
    RV("SetIgnoresWall", 0x4dc920, Bool, o->SetIgnoresWall(a != 0)),
    RS("IgnoresFence", 0x4db4f0, B, None, o->IgnoresFence()),
    RV("SetIgnoresFence", 0x4dc900, Bool, o->SetIgnoresFence(a != 0)),
    RS("NegatesActorRadius", 0x4db630, B, None, o->NegatesActorRadius()),
    RV("SetNegatesActorRadius", 0x4dc9b0, Bool, o->SetNegatesActorRadius(a != 0)),
    RS("IgnoresActorRadius", 0x4db4a0, B, None, o->IgnoresActorRadius()),
    RV("SetIgnoresActorRadius", 0x4dc690, Bool, o->SetIgnoresActorRadius(a != 0)),
    RS("HasFallbackApproachDirection", 0x4db480, B, None, o->HasFallbackApproachDirection()),
    RV("SetFallbackApproachDirection", 0x4dc650, Bool, o->SetFallbackApproachDirection(a != 0)),
    RV("SetRandomizesScore", 0x4dc810, Bool, o->SetRandomizesScore(a != 0)),
    RS("RandomizesScore", 0x4db690, B, None, o->RandomizesScore()),
    RV("SetPrefersCurrentPosition", 0x4dc830, Bool, o->SetPrefersCurrentPosition(a != 0)),
    RS("PrefersCurrentPosition", 0x4db6a0, B, None, o->PrefersCurrentPosition()),
    RV("SetReportsFailure", 0x4dc630, Bool, o->SetReportsFailure(a != 0)),
    RS("GetReportsFailure", 0x4db470, B, None, o->GetReportsFailure()),
    RV("SetAllowsUnevenGround", 0x4dc610, Bool, o->SetAllowsUnevenGround(a != 0)),
    RS("GetAllowsUnevenGround", 0x4db460, B, None, o->GetAllowsUnevenGround()),
    RV("SetAllowsLowerLevel", 0x4dc670, Bool, o->SetAllowsLowerLevel(a != 0)),
    RS("AllowsLowerLevel", 0x4db490, B, None, o->AllowsLowerLevel()),
    RV("SetUsesFixedPosition", 0x4dc9e0, Bool, o->SetUsesFixedPosition(a != 0)),
    RS("UsesFixedPosition", 0x4db670, B, None, o->UsesFixedPosition()),
    RV("SetIsSeatSlot", 0x4dc950, Bool, o->SetIsSeatSlot(a != 0)),
    RS("IsSeatSlot", 0x4db960, B, None, o->IsSeatSlot()),
    RS("TestsFlagBit22", 0x4db000, B, None, o->TestsFlagBit22()),
    RS("TestsFlagBit23", 0x4daff0, B, None, o->TestsFlagBit23()),
    RS("IsContainerSlot", 0x4db8e0, B, None, o->IsContainerSlot()),
    RS("GetMinDistance", 0x17b050, F, None, o->GetMinDistance()),
    RS("GetDesiredDistance", 0x4db510, F, None, o->GetDesiredDistance()),
    RS("GetPreferredDistance", 0x4db560, F, None, o->GetPreferredDistance()),
    RS("GetStepDistance", 0x432e40, F, None, o->GetStepDistance()),
    RS("GetDistanceWeight", 0x153f90, F, None, o->GetDistanceWeight()),
    RV("SetDistanceWeight", 0x375650, F, o->SetDistanceWeight(FloatOf(a))),
    RV("SetDistances", 0x4dc6b0, FFF, o->SetDistances(FloatOf(a), FloatOf(b), FloatOf(c))),
    RV("SetStepDistance", 0x4b21f0, F, o->SetStepDistance(FloatOf(a))),
    RS("GetSlotParam", 0x4db520, U, Idx3, o->GetSlotParam(int32_t(a))),
    RV("SetSlotParam", 0x4dc970, IdxU, o->SetSlotParam(int32_t(a), int32_t(b))),
    RS("GetUnidentified34", 0x149d00, U, None, o->GetUnidentified34()),
    RS("TestsFlagBit12", 0x4dca20, B, None, o->TestsFlagBit12()),
    RS("GetFirstApproachDirection", 0x4db640, U, None, o->GetFirstApproachDirection()),
    RS("UsesWorldOrientation", 0x4daf90, B, None, o->UsesWorldOrientation()),
};

const Op kTargetFace[] = {
    {"AsSlot", 0x1f0880, Ret::P, Arg::None, RET_FACE(cITSTargetSlot, o->AsSlot())},
};

// Objects whose two sides are the same random bytes with vtable words of the same table, then a slot of each side.
DIFF_TEST(TSSlots_SlotFace, 0x4db680)
{
    RunOps<cTSObjectSlot>(ctx, "object slot face0", kObjectSlot0, std::size(kObjectSlot0), 0, true, 0x1000);
    RunOps<cTSRoutingSlot>(ctx, "routing slot face0", kSlotFace, std::size(kSlotFace), 0, true, 0x2000);
    RunOps<cTSTargetSlot>(ctx, "target slot face0", kSlotFace, std::size(kSlotFace), 0, true, 0x3000);
}

DIFF_TEST(TSSlots_ObjectFace, 0x4dc850)
{
    RunOps<cTSObjectSlot>(ctx, "object slot face", kObjectFace, std::size(kObjectFace), 0x20, true, 0x4000);
}

DIFF_TEST(TSSlots_RoutingFace, 0x4dc7f0)
{
    RunOps<cTSRoutingSlot>(ctx, "routing slot face", kRoutingFace, std::size(kRoutingFace), 0x20, true, 0x5000);
}

DIFF_TEST(TSSlots_TargetFace, 0x1f0880)
{
    RunOps<cTSTargetSlot>(ctx, "target slot face", kTargetFace, std::size(kTargetFace), 0x20, true, 0x6000);
}

// InitFromDescriptor: random descriptor and slot bytes, the descriptor's own accessors on each side.
template <class T>
void InitOps(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t seedBase)
{
    for (unsigned i = 0; i < 64; ++i) {
        const uint32_t seed = seedBase + i;
        Guarded<T> og = Seeded<T>(seed, true, true), ug = Seeded<T>(seed, false, true);
        auto *dOrig = ctx.Original<cTSSlotDescriptor *(__cdecl *)()>(0x4db230)();
        auto *dOurs = cTSSlotDescriptor::Create();
        std::mt19937 rng(seed ^ 0x5a5a);
        for (unsigned off = 8; off < sizeof(cTSSlotDescriptor); ++off) {
            const uint8_t v = uint8_t(rng());
            reinterpret_cast<uint8_t *>(dOrig)[off] = v;
            reinterpret_cast<uint8_t *>(dOurs)[off] = v;
        }
        const bool ro = ctx.Original<bool(__thiscall *)(void *, void *)>(rva)(og.object, dOrig);
        const bool ru = static_cast<cITSSlot *>(reinterpret_cast<T *>(ug.object))->InitFromDescriptor(dOurs);
        if (ro != ru) ctx.Fail("%s InitFromDescriptor: returned %d, ours %d", name, ro, ru);
        if (!vtpair::SameBytes(&og, &ug, sizeof(og))) ctx.Fail("%s InitFromDescriptor case %u: object bytes differ", name, i);
        ++ctx.cases;
        // a descriptor is read, not written
        if (std::memcmp(reinterpret_cast<uint8_t *>(dOrig) + 8, reinterpret_cast<uint8_t *>(dOurs) + 8, sizeof(cTSSlotDescriptor) - 8))
            ctx.Fail("%s InitFromDescriptor case %u: descriptor changed", name, i);
        ctx.Original<uint32_t(__thiscall *)(void *)>(0x4dc540)(dOrig);
        dOurs->Release();
    }
}

DIFF_TEST(TSSlots_Init, 0x4db820)
{
    InitOps<cTSObjectSlot>(ctx, "object slot", 0x4db6b0, 0x7000);
    InitOps<cTSRoutingSlot>(ctx, "routing slot", 0x4db730, 0x7100);
    InitOps<cTSTargetSlot>(ctx, "target slot", 0x4db820, 0x7200);
}

// The creators: every byte but the table words (the padding of cTSObjectSlot is written by neither), the face returned,
// and the tables.
template <class T, class Face>
void CreateOps(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t release0, uint32_t release1)
{
    for (unsigned i = 0; i < 3; ++i) {
        auto *fo = ctx.Original<Face *(__cdecl *)()>(rva)();
        auto *fu = T::Create();
        if (!fo || !fu) ctx.Fail("%s creator returned null", name);
        auto *bo = reinterpret_cast<uint8_t *>(fo) - 0x20, *bu = reinterpret_cast<uint8_t *>(fu) - 0x20;
        for (unsigned off = 0; off < sizeof(T); ++off) {
            if (off < 4 || (off >= 0x20 && off < 0x24)) continue;
            if (std::is_same_v<T, cTSObjectSlot> && off >= 0x26 && off < 0x28) continue; // padding after the 16-bit occupant id
            if (bo[off] != bu[off]) ctx.Fail("%s creator byte +0x%x: original %02x ours %02x", name, off, bo[off], bu[off]);
        }
        uint32_t o0, o1, u0, u1;
        std::memcpy(&o0, bo, 4); std::memcpy(&o1, bo + 0x20, 4);
        std::memcpy(&u0, bu, 4); std::memcpy(&u1, bu + 0x20, 4);
        if (!vtpair::IsTableOf(o0, vtpair::Side::Original, T::kVTable) || !vtpair::IsTableOf(u0, vtpair::Side::Ours, T::kVTable) ||
            !vtpair::IsTableOf(o1, vtpair::Side::Original, T::kFaceVTable) || !vtpair::IsTableOf(u1, vtpair::Side::Ours, T::kFaceVTable))
            ctx.Fail("%s creator vtable words differ", name);
        ctx.Original<uint32_t(__thiscall *)(void *)>(release1)(fo);
        fu->Release();
        ++ctx.cases;
    }
    (void)release0;
}

DIFF_TEST(TSSlots_Create, 0x4db030)
{
    CreateOps<cTSObjectSlot, cITSObjectSlot>(ctx, "object slot", 0x4db030, 0x4dc520, 0x4dc537);
    CreateOps<cTSRoutingSlot, cITSRoutingSlot>(ctx, "routing slot", 0x4db160, 0x4dc520, 0x4dc537);
    CreateOps<cTSTargetSlot, cITSTargetSlot>(ctx, "target slot", 0x4db380, 0x4dc520, 0x4dc537);
}

// QueryInterface of both faces (the id answered, the pointer given relative to the object, the count), AddRef and Release
// of both faces (above one decrements, below frees through the deleting destructor and answers 0). The deleting
// destructors are slot 16 of each class: 0x4dae80 (cTSSlot), 0x4dadb0, 0x4dae50 and 0x4daf60; Release runs them.
template <class T, class Face>
void LifeOps(difftest::Context &ctx, const char *name, uint32_t createRva, uint32_t qi0, uint32_t qi1)
{
    const uint32_t ids[] = {1, 0xe4fda3d4, 0xfba4da4c, 0xfba4da4d, 0xfba4da4f, 0xfba4da57, 0xfba4da50, 0xfba4da51, 0, 2, 0xffffffff};
    for (uint32_t id : ids) {
        for (unsigned face = 0; face < 2; ++face) {
            for (uint32_t refs : {0u, 1u, 2u, 5u}) {
                uint32_t summary[2][6];
                for (int side = 0; side < 2; ++side) {
                    Face *f = side ? static_cast<Face *>(T::Create()) : ctx.Original<Face *(__cdecl *)()>(createRva)();
                    uint8_t *base = reinterpret_cast<uint8_t *>(f) - 0x20;
                    std::memcpy(base + 4, &refs, 4);
                    void *self = base + face * 0x20;
                    void *out = reinterpret_cast<void *>(uintptr_t(0x99887766));
                    bool qi;
                    if (side) {
                        qi = face ? f->QueryInterface(id, &out) : reinterpret_cast<cITSSlot *>(base)->QueryInterface(id, &out);
                    } else {
                        qi = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(face ? qi1 : qi0)(self, id, &out);
                    }
                    summary[side][0] = qi;
                    summary[side][1] = uintptr_t(out) == 0x99887766 ? 0xdeadbeef : uint32_t(uintptr_t(out) - uintptr_t(base));
                    std::memcpy(&summary[side][2], base + 4, 4);
                    uint32_t added = side ? (face ? f->AddRef() : reinterpret_cast<cITSSlot *>(base)->AddRef())
                                          : ctx.Original<uint32_t(__thiscall *)(void *)>(face ? 0x4daf99 : 0x148fb0)(self);
                    summary[side][3] = added;
                    uint32_t left;
                    std::memcpy(&left, base + 4, 4);
                    difftest::FreeRecorder frees;
                    uint32_t steps = 0, result;
                    do {
                        const unsigned relFace = (steps & 1) ? 1 - face : face; // both faces release the same count
                        void *rself = base + relFace * 0x20;
                        result = side ? (relFace ? f->Release() : reinterpret_cast<cITSSlot *>(base)->Release())
                                      : ctx.Original<uint32_t(__thiscall *)(void *)>(relFace ? 0x4dc537 : 0x4dc520)(rself);
                    } while (result != 0 && ++steps < 16);
                    frees.Stop();
                    summary[side][4] = left * 100 + frees.Count() * 10 + steps;
                    summary[side][5] = result;
                }
                for (int k = 0; k < 6; ++k)
                    if (summary[0][k] != summary[1][k])
                        ctx.Fail("%s life id %08x face %u refs %u field %d: original %08x ours %08x", name, id, face, refs, k,
                                 summary[0][k], summary[1][k]);
                ++ctx.cases;
            }
        }
    }
}

DIFF_TEST(TSSlots_Life, 0x4dc520)
{
    LifeOps<cTSObjectSlot, cITSObjectSlot>(ctx, "object slot", 0x4db030, 0x4dbde0, 0x4dbe29);
    LifeOps<cTSRoutingSlot, cITSRoutingSlot>(ctx, "routing slot", 0x4db160, 0x4dbe70, 0x4dbeb9);
    LifeOps<cTSTargetSlot, cITSTargetSlot>(ctx, "target slot", 0x4db380, 0x4dbf70, 0x4dbf9c);
}

// The base class's QueryInterface, slot 0 of its table 0xdcd478 (the derived classes have their own). A cTSSlot of the side,
// its table a copy with a counting AddRef in slot 1, so that a count raised past the table shows.
uint32_t gSlotAddRefs = 0;
uint32_t __fastcall CountedAddRef(cTSSlot *slot, void *)
{
    ++gSlotAddRefs;
    return ++slot->mRefCount;
}

DIFF_TEST(TSSlots_BaseQueryInterface, 0x4dbed0)
{
    constexpr unsigned kSlots = 17;
    using Fn = bool(__thiscall *)(void *, uint32_t, void **);
    int answered = 0, refused = 0;
    for (const uint32_t seed : fuzz::Seeds(200)) {
        uint32_t summary[2][5];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            Guarded<cTSSlot> slot = Seeded<cTSSlot>(seed, side == 0, false);
            void *const *own;
            std::memcpy(&own, slot.object, sizeof(own));
            void *table[kSlots];
            std::memcpy(table, own, sizeof(table));
            if (side == 0 && table[0] != ctx.image.At(0x4dbed0)) ctx.Fail("slot 0 of the game's table is another function");
            table[1] = reinterpret_cast<void *>(&CountedAddRef);
            void *const *const copy = table;
            std::memcpy(slot.object, &copy, sizeof(copy));
            const Guarded<cTSSlot> before = slot;

            const uint32_t ids[] = {0, 1, 2, cITSSlot::kIid, cITSSlot::kIid - 1, cITSSlot::kIid + 1, cITSObjectSlot::kIid, rng()};
            const uint32_t id = ids[rng() % std::size(ids)];
            void *out = nullptr;
            gSlotAddRefs = 0;
            summary[side][0] = reinterpret_cast<Fn>(table[0])(slot.object, id, &out);
            summary[side][1] = out ? static_cast<uint32_t>(static_cast<uint8_t *>(out) - slot.object) : 0xffffffff;
            summary[side][2] = gSlotAddRefs;
            const auto *const now = reinterpret_cast<const cTSSlot *>(slot.object);
            const auto *const then = reinterpret_cast<const cTSSlot *>(before.object);
            summary[side][3] = now->mRefCount - then->mRefCount;
            std::memcpy(slot.object + 4, before.object + 4, 4); // the count has been compared; the rest stays as it was
            summary[side][4] = std::memcmp(&slot, &before, sizeof(slot)) == 0;
        }
        ++ctx.cases;
        ++(summary[0][0] ? answered : refused);
        for (int k = 0; k < 5; ++k) {
            if (summary[0][k] != summary[1][k])
                ctx.Fail("base QueryInterface seed %u field %d: original %08x ours %08x", seed, k, summary[0][k], summary[1][k]);
        }
    }
    fuzz::RequireOccurred(ctx, "an interface answered", answered, 20);
    fuzz::RequireOccurred(ctx, "an interface refused", refused, 20);
}
}
