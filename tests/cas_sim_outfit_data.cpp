// Differential tests for nTSCASCore::cTSSimOutfitData (primary vtable 0xe8b25c, 116 slots).
//
// Each trial builds one random object three times with the same bytes and the same vtable pointer: the original runs
// on the first side, ours on the second. The vtable is a copy of the original's with two recording fakes: slot 16
// (called by IsBaseGameProduct, which returns a random dword) and slot 53 (called by SetSpecies). Results, recorded
// calls, the object bytes and canaries around the object are compared. Pointer results are compared as offsets from
// their side's object.
#include "cas_sim_outfit_data_fixture.h"
#include "vt_pairs.h"

#include <array>
#include <cstring>
#include <random>
#include <vector>

namespace {

using Obj = nTSCASCore::cTSSimOutfitData;
using outfitfx::Body;

constexpr int kSlots = 116;
constexpr int kObjectSize = 0x200; // covers the fields up to +0x188

// ---- Recording fakes -------------------------------------------------------------------------------------------

using Event = std::array<uint32_t, 4>; // kind, object offset, and up to two values
std::vector<Event> gEvents;
enum : uint32_t { kEvSlot16 = 1, kEvSlot53 };

const uint8_t *gCur = nullptr; // the side whose offsets the fakes record

uint32_t Rel(const void *p, const void *base)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(base));
}

uint32_t gRet16 = 0;

uint32_t __fastcall FakeSlot16(void *self, void *)
{
    gEvents.push_back({kEvSlot16, Rel(self, gCur), 0, 0});
    return gRet16;
}

void __fastcall FakeSlot53(void *self, void *)
{
    gEvents.push_back({kEvSlot53, Rel(self, gCur), 0, 0});
}

struct VTable {
    const void *slots[kSlots];
};

VTable MakeVTable(const difftest::Context &ctx)
{
    VTable v;
    std::memcpy(v.slots, ctx.image.At(Obj::kVTable), sizeof(v.slots));
    v.slots[16] = reinterpret_cast<const void *>(&FakeSlot16);
    v.slots[53] = reinterpret_cast<const void *>(&FakeSlot53);
    return v;
}

// ---- Sides -------------------------------------------------------------------------------------------------------

struct Init {
    uint8_t body[kObjectSize];
};

struct Side {
    uint8_t front[32];
    uint8_t body[kObjectSize];
    uint8_t back[32];
};

Init RandomInit(std::mt19937 &rng, const void *vt)
{
    Init init;
    for (auto &b : init.body) b = static_cast<uint8_t>(rng());
    const uintptr_t v = reinterpret_cast<uintptr_t>(vt);
    std::memcpy(init.body, &v, sizeof(v));
    return init;
}

template <typename T> void Put(Init &init, intptr_t offset, T value)
{
    std::memcpy(init.body + offset, &value, sizeof(value));
}

void Fill(Side &s, const Init &init)
{
    std::memset(s.front, 0xA5, sizeof(s.front));
    std::memset(s.back, 0x5A, sizeof(s.back));
    std::memcpy(s.body, init.body, sizeof(s.body));
}

bool CanariesIntact(const Side &s)
{
    for (uint8_t b : s.front)
        if (b != 0xA5) return false;
    for (uint8_t b : s.back)
        if (b != 0x5A) return false;
    return true;
}

// Runs the operation on both sides, then compares the result, the recorded calls, the object and the canaries.
// run(side, true) runs the original, run(side, false) ours.
template <typename Run> void Compare(difftest::Context &ctx, const char *name, const Init &init, Run run)
{
    static Side a, b;
    Fill(a, init);
    Fill(b, init);

    gCur = a.body;
    gEvents.clear();
    const uint64_t ra = run(a, true);
    const std::vector<Event> ea = gEvents;

    gCur = b.body;
    gEvents.clear();
    const uint64_t rb = run(b, false);
    const std::vector<Event> eb = gEvents;

    ++ctx.cases;
    if (ra != rb) {
        ctx.Fail("%s: result original %llu, ours %llu", name, static_cast<unsigned long long>(ra),
                 static_cast<unsigned long long>(rb));
    }
    if (ea != eb) ctx.Fail("%s: calls made differ (original %zu, ours %zu)", name, ea.size(), eb.size());
    if (vtpair::FirstDiffBytes(a.body, b.body, sizeof(a.body)) != sizeof(a.body)) ctx.Fail("%s: object state differs", name);
    if (!CanariesIntact(a) || !CanariesIntact(b)) ctx.Fail("%s: canaries overwritten", name);
}

// ---- Block copies (slots 56, 57, 58) -----------------------------------------------------------------------------

// Source is either a random buffer outside the object, or 16 bytes of the object starting k bytes from the
// destination (overlapping it, which the original's load-then-store copes with).
template <typename Ours>
void CheckBlock(difftest::Context &ctx, const char *name, uint32_t rva, intptr_t offset, Ours ours,
                std::mt19937 &rng, int trials, const void *vt)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, const void *)>(rva);
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        uint8_t external[16];
        for (auto &b : external) b = static_cast<uint8_t>(rng());
        const bool overlap = rng() % 2 == 0;
        const int k = static_cast<int>(rng() % 31) - 15;
        Compare(ctx, name, init, [&](Side &s, bool original) -> uint64_t {
            const uint8_t *src = overlap ? s.body + offset + k : external;
            (original ? orig : reinterpret_cast<decltype(orig)>(ours))(s.body, src);
            return 0;
        });
    }
}

// ---- Single-value stores (slots 15, 109, 54) ---------------------------------------------------------------------

void CheckSetWearOverrides(difftest::Context &ctx, std::mt19937 &rng, int trials, const void *vt)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xba6f60);
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        const uint8_t value = static_cast<uint8_t>(rng());
        Compare(ctx, "SetWearOverrides", init, [&](Side &s, bool original) -> uint64_t {
            (original ? orig : reinterpret_cast<decltype(orig)>(Body(&Obj::SetWearOverrides)))(s.body, value);
            return 0;
        });
    }
}

void CheckContentGroup(difftest::Context &ctx, std::mt19937 &rng, int trials, const void *vt)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xba6f00);
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        const uint32_t value = static_cast<uint32_t>(rng());
        Compare(ctx, "SetContentGroup", init, [&](Side &s, bool original) -> uint64_t {
            (original ? orig : reinterpret_cast<decltype(orig)>(Body(&Obj::SetContentGroup)))(s.body, value);
            return 0;
        });
    }
}

// The argument is passed as its bits (see SetStretch): random bit patterns, NaNs and infinities included.
void CheckStretch(difftest::Context &ctx, std::mt19937 &rng, int trials, const void *vt)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xba6f30);
    static const uint32_t kSpecial[] = {0x00000000u, 0x80000000u, 0x3f800000u, 0x7f800000u, 0xff800000u,
                                        0x7fc00000u, 0x7f800001u, 0xffc12345u};
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        const uint32_t value = rng() % 3 == 0 ? kSpecial[rng() % 8] : static_cast<uint32_t>(rng());
        Compare(ctx, "SetStretch", init, [&](Side &s, bool original) -> uint64_t {
            (original ? orig : reinterpret_cast<decltype(orig)>(Body(&Obj::SetStretch)))(s.body, value);
            return 0;
        });
    }
}

// ---- Address getters (slots 17, 37) ------------------------------------------------------------------------------

template <typename Ours>
void CheckAddress(difftest::Context &ctx, const char *name, uint32_t rva, Ours ours, std::mt19937 &rng, int trials,
                  const void *vt)
{
    auto orig = ctx.Original<void *(__thiscall *)(void *)>(rva);
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        Compare(ctx, name, init, [&](Side &s, bool original) -> uint64_t {
            void *p = (original ? orig : reinterpret_cast<decltype(orig)>(ours))(s.body);
            return Rel(p, s.body);
        });
    }
}

// ---- Dword at +0x50 (slot 24) ------------------------------------------------------------------------------------

void CheckGetSpecies(difftest::Context &ctx, std::mt19937 &rng, int trials, const void *vt)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(0xba9f80);
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        Put<uint32_t>(init, 0x50, rng() % 3 == 0 ? 0 : static_cast<uint32_t>(rng()));
        Compare(ctx, "GetSpecies", init, [&](Side &s, bool original) -> uint64_t {
            return (original ? orig : reinterpret_cast<decltype(orig)>(Body(&Obj::GetSpecies)))(s.body);
        });
    }
}

// ---- Lowest-bit table lookup (slot 46) ---------------------------------------------------------------------------

void CheckGetPartValue(difftest::Context &ctx, std::mt19937 &rng, int trials, const void *vt)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0xb99410);
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        uint32_t mask;
        switch (rng() % 4) {
        case 0: mask = 0; break;
        case 1: mask = 1u << (rng() % 32); break;
        case 2: mask = static_cast<uint32_t>(rng()) & static_cast<uint32_t>(rng()); break;
        default: mask = static_cast<uint32_t>(rng()); break;
        }
        Compare(ctx, "GetPartValue", init, [&](Side &s, bool original) -> uint64_t {
            return (original ? orig : reinterpret_cast<decltype(orig)>(Body(&Obj::GetPartValue)))(s.body, mask);
        });
    }
}

// ---- Flag test (slot 47) -----------------------------------------------------------------------------------------

void CheckHasPartFlags(difftest::Context &ctx, std::mt19937 &rng, int trials, const void *vt)
{
    auto orig = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0xbaa250);
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        Put<uint32_t>(init, 0x150, static_cast<uint32_t>(rng()) & static_cast<uint32_t>(rng()));
        uint32_t mask;
        switch (rng() % 3) {
        case 0: mask = 0; break;
        case 1: mask = static_cast<uint32_t>(rng()) & 0x3f; break;
        default: mask = static_cast<uint32_t>(rng()); break;
        }
        Compare(ctx, "HasPartFlags", init, [&](Side &s, bool original) -> uint64_t {
            // Only al is the result (sete al): compared as a byte.
            return static_cast<uint8_t>((original ? orig : reinterpret_cast<decltype(orig)>(Body(&Obj::HasPartFlags)))(s.body, mask));
        });
    }
}

// ---- Bit set and clear (slot 111) --------------------------------------------------------------------------------

void CheckSetPartFlags(difftest::Context &ctx, std::mt19937 &rng, int trials, const void *vt)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xba6a20);
    static const uint32_t kSets[] = {0, 1, 0x100, 0xff, 0x80, 0x10000, 0x7f, 0xffffff00u};
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        const uint32_t bits = rng() % 4 == 0 ? 0 : static_cast<uint32_t>(rng());
        const uint32_t set = kSets[rng() % 8];
        Compare(ctx, "SetPartFlags", init, [&](Side &s, bool original) -> uint64_t {
            (original ? orig : reinterpret_cast<decltype(orig)>(Body(&Obj::SetPartFlags)))(s.body, bits, set);
            return 0;
        });
    }
}

// ---- Table fill (slot 110) ---------------------------------------------------------------------------------------

void CheckSetPartValues(difftest::Context &ctx, std::mt19937 &rng, int trials, const void *vt)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xba6b50);
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        uint32_t mask;
        switch (rng() % 4) {
        case 0: mask = 0; break;
        case 1: mask = 0x3fff; break;
        case 2: mask = static_cast<uint32_t>(rng()) & 0x3fff; break;
        default: mask = static_cast<uint32_t>(rng()); break;
        }
        uint32_t value;
        switch (rng() % 4) {
        case 0: value = 0xffffffffu; break;
        case 1: value = 0; break;
        default: value = static_cast<uint32_t>(rng()); break;
        }
        Compare(ctx, "SetPartValues", init, [&](Side &s, bool original) -> uint64_t {
            (original ? orig : reinterpret_cast<decltype(orig)>(Body(&Obj::SetPartValues)))(s.body, mask, value);
            return 0;
        });
    }
}

// ---- Notifying store (slot 52) -----------------------------------------------------------------------------------

void CheckSetSpecies(difftest::Context &ctx, std::mt19937 &rng, int trials, const void *vt)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xba6f10);
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        const uint32_t current = rng() % 3 == 0 ? 1 : static_cast<uint32_t>(rng() % 4);
        Put<uint32_t>(init, 0x50, current);
        // Often the same value (no call), otherwise a small value or a random one.
        uint32_t value;
        switch (rng() % 3) {
        case 0: value = current; break;
        case 1: value = static_cast<uint32_t>(rng() % 4); break;
        default: value = static_cast<uint32_t>(rng()); break;
        }
        Compare(ctx, "SetSpecies", init, [&](Side &s, bool original) -> uint64_t {
            (original ? orig : reinterpret_cast<decltype(orig)>(Body(&Obj::SetSpecies)))(s.body, value);
            return 0;
        });
    }
}

// ---- Low word of slot 16 (slot 18) -------------------------------------------------------------------------------

void CheckIsBaseGameProduct(difftest::Context &ctx, std::mt19937 &rng, int trials, const void *vt)
{
    auto orig = ctx.Original<bool(__thiscall *)(void *)>(0xb9aa80);
    static const uint32_t kResults[] = {0, 1, 0x10000, 0x20000, 0xffff0000u, 0x0000ffffu, 0x00010001u, 0x8000u};
    for (int i = 0; i < trials; ++i) {
        Init init = RandomInit(rng, vt);
        gRet16 = rng() % 2 == 0 ? kResults[rng() % 8] : static_cast<uint32_t>(rng());
        Compare(ctx, "IsBaseGameProduct", init, [&](Side &s, bool original) -> uint64_t {
            // Only al is the result (sete al): compared as a byte.
            return static_cast<uint8_t>((original ? orig : reinterpret_cast<decltype(orig)>(Body(&Obj::IsBaseGameProduct)))(s.body));
        });
    }
}

} // namespace

// The three block copies. Offsets are the fields they write (+0x6c, +0x7c, +0x8c).
DIFF_TEST(cTSSimOutfitData_SetHairTone, 0xba6be0)
{
    std::mt19937 rng(0x3a01);
    VTable vt = MakeVTable(ctx);
    CheckBlock(ctx, "SetHairTone", 0xba6be0, 0x6c, Body(&Obj::SetHairTone), rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_SetEyeColor, 0xb81c80)
{
    std::mt19937 rng(0x3a57);
    VTable vt = MakeVTable(ctx);
    CheckBlock(ctx, "SetEyeColor", 0xb81c80, 0x7c, Body(&Obj::SetEyeColor), rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_SetAltEyeColor, 0xb81970)
{
    std::mt19937 rng(0x3a58);
    VTable vt = MakeVTable(ctx);
    CheckBlock(ctx, "SetAltEyeColor", 0xb81970, 0x8c, Body(&Obj::SetAltEyeColor), rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_SetWearOverrides, 0xba6f60)
{
    std::mt19937 rng(0x3a15);
    VTable vt = MakeVTable(ctx);
    CheckSetWearOverrides(ctx, rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_SetContentGroup, 0xba6f00)
{
    std::mt19937 rng(0x3a6d);
    VTable vt = MakeVTable(ctx);
    CheckContentGroup(ctx, rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_SetStretch, 0xba6f30)
{
    std::mt19937 rng(0x3a54);
    VTable vt = MakeVTable(ctx);
    CheckStretch(ctx, rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_GetCreator, 0xb94ce0)
{
    std::mt19937 rng(0x3a17);
    VTable vt = MakeVTable(ctx);
    CheckAddress(ctx, "GetCreator", 0xb94ce0, Body(&Obj::GetCreator), rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_GetPaccNames, 0xb9be90)
{
    std::mt19937 rng(0x3a37);
    VTable vt = MakeVTable(ctx);
    CheckAddress(ctx, "GetPaccNames", 0xb9be90, Body(&Obj::GetPaccNames), rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_GetSpecies, 0xba9f80)
{
    std::mt19937 rng(0x3a24);
    VTable vt = MakeVTable(ctx);
    CheckGetSpecies(ctx, rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_GetPartValue, 0xb99410)
{
    std::mt19937 rng(0x3a46);
    VTable vt = MakeVTable(ctx);
    CheckGetPartValue(ctx, rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_HasPartFlags, 0xbaa250)
{
    std::mt19937 rng(0x3a47);
    VTable vt = MakeVTable(ctx);
    CheckHasPartFlags(ctx, rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_SetPartFlags, 0xba6a20)
{
    std::mt19937 rng(0x3a6f);
    VTable vt = MakeVTable(ctx);
    CheckSetPartFlags(ctx, rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_SetPartValues, 0xba6b50)
{
    std::mt19937 rng(0x3a6e);
    VTable vt = MakeVTable(ctx);
    CheckSetPartValues(ctx, rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_SetSpecies, 0xba6f10)
{
    std::mt19937 rng(0x3a34);
    VTable vt = MakeVTable(ctx);
    CheckSetSpecies(ctx, rng, 4000, vt.slots);
}

DIFF_TEST(cTSSimOutfitData_IsBaseGameProduct, 0xb9aa80)
{
    std::mt19937 rng(0x3a12);
    VTable vt = MakeVTable(ctx);
    CheckIsBaseGameProduct(ctx, rng, 4000, vt.slots);
}
