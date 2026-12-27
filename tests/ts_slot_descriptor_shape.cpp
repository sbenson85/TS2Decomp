// Shape tests for cTSSlotDescriptor (src/ts/cTSSlotDescriptor.h): the creator 0x4db230, every accessor slot, and the
// reference-counting slots (QueryInterface 0x4dbf00, AddRef 0x148fb0, Release 0x4dc540, deleting destructor 0x4daeb0).
// Objects are the same random bytes on both sides; word 0 is the game's table on the original side and ours on ours
// (vtpair); the original's accessor bodies run on the original side by their RVAs.
#include "difftest.h"
#include "free_scope.h"
#include "ts/cTSSlotDescriptor.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>

namespace {
struct Guarded {
    uint8_t before[16];
    alignas(cTSSlotDescriptor) uint8_t object[sizeof(cTSSlotDescriptor)];
    uint8_t after[16];
};
cTSSlotDescriptor *Object(Guarded &g) { return reinterpret_cast<cTSSlotDescriptor *>(g.object); }

const void *OwnVTable()
{
    static cTSSlotDescriptor sample;
    const void *vt = nullptr;
    std::memcpy(&vt, &sample, sizeof(vt)); // object-representation read of vptr
    return vt;
}
const vtpair::Entry kPairs[] = {{"cTSSlotDescriptor", cTSSlotDescriptor::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

Guarded Seeded(uint32_t seed, bool gameSide)
{
    Guarded g;
    std::mt19937 rng(seed);
    for (auto &b : g.before) b = uint8_t(rng());
    for (auto &b : g.object) b = uint8_t(rng());
    for (auto &b : g.after) b = uint8_t(rng());
    const void *vt = OwnVTable();
    std::memcpy(g.object, &vt, sizeof(vt));
    if (gameSide) {
        const uint32_t game = vtpair::ToGame(vtpair::WordAt(g.object));
        std::memcpy(g.object, &game, sizeof(game));
    }
    return g;
}

enum class Kind { GetU32, GetF32, GetU16, GetIndexed, SetU32, SetF32, SetU16, SetIndexed };
struct Slot {
    Kind kind;
    uint32_t rva;
    unsigned slot;
};
constexpr Slot kSlots[] = {
    {Kind::GetU16, 0x432e30, 6},   {Kind::GetF32, 0x164260, 7},   {Kind::GetF32, 0x2a3870, 8},
    {Kind::GetF32, 0x410160, 9},   {Kind::GetU32, 0x15e970, 10},  {Kind::GetU32, 0x148ba0, 11},
    {Kind::GetU32, 0x147d00, 12},  {Kind::SetU16, 0x4351b0, 13},  {Kind::SetF32, 0x4dca10, 14},
    {Kind::SetF32, 0x4098a0, 15},  {Kind::SetF32, 0x4099f0, 16},  {Kind::SetU32, 0x2109b0, 17},
    {Kind::SetU32, 0x47fc80, 18},  {Kind::SetU32, 0x229f50, 19},  {Kind::GetU32, 0x15e550, 20},
    {Kind::GetU32, 0x15f390, 21},  {Kind::SetU32, 0x458280, 22},  {Kind::SetU32, 0x1f9ac0, 23},
    {Kind::GetIndexed, 0x4db530, 24}, {Kind::GetU32, 0x1694c0, 25}, {Kind::GetU32, 0x1674b0, 26},
    {Kind::SetIndexed, 0x4dc980, 27}, {Kind::SetU32, 0x220010, 28}, {Kind::SetU32, 0x20c6f0, 29},
    {Kind::GetF32, 0x20c680, 30},  {Kind::GetF32, 0x1547a0, 31},  {Kind::GetF32, 0x4db570, 32},
    {Kind::SetF32, 0x20c6d0, 33},  {Kind::SetF32, 0x20c6e0, 34},  {Kind::SetF32, 0x4dc9a0, 35},
    {Kind::GetF32, 0x3ec360, 36},  {Kind::GetU32, 0x1e0950, 37},  {Kind::GetF32, 0x4db660, 38},
    {Kind::SetF32, 0x4dc800, 39},  {Kind::SetU32, 0x1e5370, 40},  {Kind::SetF32, 0x4dc9d0, 41},
};

constexpr uint32_t kFloatEdges[] = {0, 0x80000000, 1, 0x7f800000, 0xff800000, 0x7fc12345, 0x3f800000, 0xbf800000,
                                    0x3e400000, 0xfffffffe, 0xffffffff, 0x12345678};
float FloatOf(uint32_t bits) { float f; std::memcpy(&f, &bits, 4); return f; }
uint32_t BitsOf(float f) { uint32_t b; std::memcpy(&b, &f, 4); return b; }

// What one slot call returned (the eax / st0 / ax value as bits).
uint32_t CallOurs(cTSSlotDescriptor *o, const Slot &s, uint32_t a, uint32_t b)
{
    switch (s.slot) {
    case 6: return o->GetType();
    case 7: return BitsOf(o->GetX());
    case 8: return BitsOf(o->GetY());
    case 9: return BitsOf(o->GetZ());
    case 10: return o->GetUnidentified24();
    case 11: return o->GetUnidentified18();
    case 12: return uint32_t(o->GetSegmentId());
    case 13: o->SetType(uint16_t(a)); return 0;
    case 14: o->SetX(FloatOf(a)); return 0;
    case 15: o->SetY(FloatOf(a)); return 0;
    case 16: o->SetZ(FloatOf(a)); return 0;
    case 17: o->SetUnidentified24(a); return 0;
    case 18: o->SetUnidentified18(a); return 0;
    case 19: o->SetSegmentId(int32_t(a)); return 0;
    case 20: return o->GetUnidentified20();
    case 21: return o->GetUnidentified28();
    case 22: o->SetUnidentified20(a); return 0;
    case 23: o->SetUnidentified28(a); return 0;
    case 24: return o->GetApproach(a);
    case 25: return o->GetFlags();
    case 26: return o->GetUnidentified3C();
    case 27: o->SetApproach(a, b); return 0;
    case 28: o->SetFlags(a); return 0;
    case 29: o->SetUnidentified3C(a); return 0;
    case 30: return BitsOf(o->GetUnidentified40());
    case 31: return BitsOf(o->GetUnidentified44());
    case 32: return BitsOf(o->GetUnidentified48());
    case 33: o->SetUnidentified40(FloatOf(a)); return 0;
    case 34: o->SetUnidentified44(FloatOf(a)); return 0;
    case 35: o->SetUnidentified48(FloatOf(a)); return 0;
    case 36: return BitsOf(o->GetUnidentified4C());
    case 37: return uint32_t(o->GetUnidentified50());
    case 38: return BitsOf(o->GetUnidentified54());
    case 39: o->SetUnidentified4C(FloatOf(a)); return 0;
    case 40: o->SetUnidentified50(int32_t(a)); return 0;
    case 41: o->SetUnidentified54(FloatOf(a)); return 0;
    }
    return 0;
}
uint32_t CallOriginal(difftest::Context &ctx, cTSSlotDescriptor *o, const Slot &s, uint32_t a, uint32_t b)
{
    switch (s.kind) {
    case Kind::GetU32: return ctx.Original<uint32_t(__thiscall *)(void *)>(s.rva)(o);
    case Kind::GetU16: return ctx.Original<uint16_t(__thiscall *)(void *)>(s.rva)(o);
    case Kind::GetF32: return BitsOf(ctx.Original<float(__thiscall *)(void *)>(s.rva)(o));
    case Kind::GetIndexed: return ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(s.rva)(o, a);
    case Kind::SetU32: ctx.Original<void(__thiscall *)(void *, uint32_t)>(s.rva)(o, a); return 0;
    case Kind::SetU16: ctx.Original<void(__thiscall *)(void *, uint16_t)>(s.rva)(o, uint16_t(a)); return 0;
    case Kind::SetF32: ctx.Original<void(__thiscall *)(void *, float)>(s.rva)(o, FloatOf(a)); return 0;
    case Kind::SetIndexed: ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t)>(s.rva)(o, a, b); return 0;
    }
    return 0;
}
}

// The creator: the vtable, a zero count and every field the original writes; the three bytes ranges it leaves
// unwritten (+0xa, +0x18, +0x1c) are ours to default and are not compared.
DIFF_TEST(SlotDescriptor_Create, 0x4db230)
{
    for (unsigned i = 0; i < 4; ++i) {
        auto *original = ctx.Original<uint8_t *(__cdecl *)()>(0x4db230)();
        auto *ours = reinterpret_cast<uint8_t *>(cTSSlotDescriptor::Create());
        if (!original || !ours) ctx.Fail("creator returned null");
        for (unsigned off = 4; off < sizeof(cTSSlotDescriptor); ++off) {
            if (off == 0x0a || off == 0x0b || (off >= 0x18 && off < 0x20)) continue;
            if (original[off] != ours[off]) ctx.Fail("creator byte +0x%x: original %02x ours %02x", off, original[off], ours[off]);
        }
        uint32_t w0, w1;
        std::memcpy(&w0, original, 4);
        std::memcpy(&w1, ours, 4);
        if (!vtpair::IsTableOf(reinterpret_cast<const void *>(uintptr_t(w0)), vtpair::Side::Original, cTSSlotDescriptor::kVTable) ||
            !vtpair::IsTableOf(reinterpret_cast<const void *>(uintptr_t(w1)), vtpair::Side::Ours, cTSSlotDescriptor::kVTable))
            ctx.Fail("creator vtable word differs");
        ::operator delete(original);
        ::operator delete(ours);
        ++ctx.cases;
    }
}

// Every accessor slot with random objects and edge-value arguments: the return and the object bytes.
DIFF_TEST(SlotDescriptor_Slots, 0x4dc9a0)
{
    unsigned seed = 0x5d00;
    for (const Slot &s : kSlots) {
        for (unsigned i = 0; i < 24; ++i) {
            const uint32_t a = i < std::size(kFloatEdges) ? kFloatEdges[i] : (seed * 2654435761u);
            const uint32_t b = i * 0x01010101u + 7;
            Guarded og = Seeded(++seed, true), ug = Seeded(seed, false);
            if (s.kind == Kind::GetIndexed || s.kind == Kind::SetIndexed) {
                // both the getter and the setter refuse an index above 2 (the getter answers 0), so reach 3, 4 and a huge index
            }
            const uint32_t kIndices[] = {0, 1, 2, 3, 4, 0x80000000, 0xffffffff, 7};
            const uint32_t idx = (s.kind == Kind::GetIndexed || s.kind == Kind::SetIndexed) ? kIndices[i % 8] : a;
            const uint32_t ro = CallOriginal(ctx, Object(og), s, idx, b);
            const uint32_t ru = CallOurs(Object(ug), s, idx, b);
            const bool floatReturn = s.kind == Kind::GetF32;
            const bool sameReturn = floatReturn ? (ro == ru || (FloatOf(ro) != FloatOf(ro) && FloatOf(ru) != FloatOf(ru)))
                : s.kind == Kind::GetU16 ? uint16_t(ro) == uint16_t(ru) : ro == ru;
            if (!sameReturn) ctx.Fail("slot %u (0x%x) arg %08x: returned %08x, ours %08x", s.slot, s.rva, idx, ro, ru);
            if (!vtpair::SameBytes(&og, &ug, sizeof(og)))
                ctx.Fail("slot %u (0x%x) arg %08x: object bytes differ", s.slot, s.rva, idx);
            ++ctx.cases;
        }
    }
}

// QueryInterface (ids 1, 0xe4fda3d4, 0xfba4da50 answer; others do not), AddRef, Release (above 1 decrements, 1 or 0
// frees through the deleting destructor and answers 0) and the deleting destructor with flags 0 and 1.
DIFF_TEST(SlotDescriptor_Life, 0x4dc540)
{
    const uint32_t ids[] = {1, 0xe4fda3d4, 0xfba4da50, 0, 2, 0xfba4da4f, 0xfba4da51, 0xe4fda3d5, 0xffffffff};
    for (uint32_t id : ids) {
        for (uint32_t refs : {0u, 1u, 2u, 5u}) {
            uint32_t summary[2][5];
            for (int side = 0; side < 2; ++side) {
                auto *obj = side ? cTSSlotDescriptor::Create() : ctx.Original<cTSSlotDescriptor *(__cdecl *)()>(0x4db230)();
                obj->mRefCount = refs;
                void *out = reinterpret_cast<void *>(uintptr_t(0x99887766));
                const bool qi = side ? obj->QueryInterface(id, &out)
                    : ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x4dbf00)(obj, id, &out);
                summary[side][0] = qi;
                summary[side][1] = uintptr_t(out) == 0x99887766 ? 0xdeadbeef : uint32_t(uintptr_t(out) - uintptr_t(obj));
                summary[side][2] = obj->mRefCount;
                const uint32_t added = side ? obj->AddRef()
                    : ctx.Original<uint32_t(__thiscall *)(void *)>(0x148fb0)(obj);
                summary[side][3] = added;
                difftest::FreeRecorder frees;
                uint32_t left = obj->mRefCount, steps = 0, result;
                do {
                    result = side ? obj->Release() : ctx.Original<uint32_t(__thiscall *)(void *)>(0x4dc540)(obj);
                } while (result != 0 && ++steps < 16);
                frees.Stop();
                summary[side][4] = left * 100 + frees.Count() * 10 + steps;
            }
            for (int k = 0; k < 5; ++k)
                if (summary[0][k] != summary[1][k])
                    ctx.Fail("Life id %08x refs %u field %d: original %08x ours %08x", id, refs, k, summary[0][k], summary[1][k]);
            ++ctx.cases;
        }
    }
    for (uint32_t flags : {0u, 1u}) {
        uint32_t freed[2];
        for (int side = 0; side < 2; ++side) {
            Guarded g = Seeded(0x77 + flags, side == 0);
            auto *obj = Object(g);
            difftest::FreeRecorder frees;
            if (flags) {
                // flags 1 frees: use a heap object
                auto *heap = side ? cTSSlotDescriptor::Create() : ctx.Original<cTSSlotDescriptor *(__cdecl *)()>(0x4db230)();
                side ? static_cast<void>(heap->~cTSSlotDescriptor()), ::operator delete(heap)
                     : static_cast<void>(ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x4daeb0)(heap, 1));
            } else if (!side) {
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x4daeb0)(obj, 0);
            }
            frees.Stop();
            freed[side] = frees.Count();
        }
        if (freed[0] != freed[1]) ctx.Fail("deleting destructor flags %u: frees original %u ours %u", flags, freed[0], freed[1]);
        ++ctx.cases;
    }
}
