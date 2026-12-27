// Differential tests for the placement validator's entry points (lane 261126e, src/world/ObjectPlacement.cpp):
// 0x7e8a30 ValidateFacing and 0x7e8c10 ValidatePosition. The object is a recording fake (tests/ts_services_fixture.h):
// cTSObject slots 71 (no arguments), 13 GetAttribute (index), 42 (a 12-byte out block it fills with a position) and 43
// GetFacingNotch (no arguments). Validate 0x7e8c60 (ours since lane 261211k; own test in world_placement_validate) is stood in by a recording stub on both sides:
// it logs the object, the position's three words, the facing word, both sizes and both words (and, where the caller's
// own block is passed on, that block's tag), and answers a chosen word. The result is compared on al (callers read al).
#include "difftest.h"
#include "code_patch.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "world/ObjectPlacement.h"

#include <windows.h>

#include <cstdint>

namespace placement_test {

using namespace svcfx;

enum : unsigned { fObject = 0 };

uint32_t gValidate = 1; // the stub's eax
constexpr uint32_t kPosition[3] = {0x40a00000u, 0xc1200000u, 0x3f800000u}; // slot 42's answer (5, -10, 1)

uint32_t FillPosition(Obj *, uint32_t *a) // slot 42 (out)
{
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    Ev(0x42), out[0] = kPosition[0], out[1] = kPosition[1], out[2] = kPosition[2];
    return 0x13572468u;
}

uint32_t __cdecl StubValidate(void *object, const uint32_t *position, const int32_t *facing, uint32_t size,
                              uint32_t size2, uint32_t word, uint32_t flags)
{
    Ev(0x7e8c60), Ev(Norm(P(object)));
    Ev(position[0]), Ev(position[1]), Ev(position[2]), Ev(uint32_t(*facing));
    Ev(Norm(P(position))), Ev(Norm(P(facing))); // the caller's block by its tag, a local of the callee as the stack
    Ev(size), Ev(size2), Ev(word), Ev(flags);
    return gValidate;
}

struct Object {
    uint32_t held = 0;      // slot 71's eax
    uint32_t attribute = 0; // slot 13's eax
    uint32_t facing = 3;    // slot 43's eax
};

void Begin(const Object &o, uint32_t validate)
{
    ResetAll();
    gValidate = validate;
    F(fObject).Set(71, "", o.held);
    F(fObject).Set(13, "d", o.attribute);
    F(fObject).Set(42, "x", 0u, &FillPosition);
    F(fObject).Set(43, "", o.facing);
}

template <class Fn> unsigned long Guarded(Fn fn, uint32_t *out)
{
    __try {
        *out = fn();
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}

void End(Blob &b, unsigned long fault, uint32_t r)
{
    Ev(0xeeee), Ev(fault), Ev(fault ? 0u : r & 0xff);
    b = gEv;
    gEv.clear();
    CaptureFakes(b);
}

constexpr uint32_t kValidate[] = {1u, 0u, 0x5a5a5a00u, 0xffffff01u};
constexpr uint32_t kHeld[] = {0u, 1u, 0x100u, 0x80000000u};
constexpr uint32_t kAttribute[] = {0u, 8u, 0xfff7u, 0xffffu, 0x10008u, 0x7u};
constexpr uint32_t kFacing[] = {0u, 3u, 7u, 0xffffffffu};
constexpr float kSizes[] = {0.0f, 1.5f, -2.25f};
constexpr uint32_t kWords[] = {0u, 1u, 0xdeadbeefu};

} // namespace placement_test

using namespace placement_test;

// ValidateFacing: 4 (slot 71) x 6 (attribute) x 4 (Validate's answer) x 3 (size) x 3 (flags) x 2 (facing word) = 1728.
DIFF_TEST(WorldObjectPlacement_ValidateFacing, 0x7e8a30)
{
    using Fn = uint32_t(__cdecl *)(void *, const int32_t *, float, uint32_t);
    const Fn original = ctx.Original<Fn>(0x7e8a30);
    shape::StandIn validate{0x7e8c60u, &ObjectPlacement::Validate, &StubValidate};
    for (uint32_t seed = 0; seed < 4 * 6 * 4 * 3 * 3 * 2; ++seed) {
        Object o;
        o.held = kHeld[seed % 4];
        o.attribute = kAttribute[seed / 4 % 6];
        const uint32_t answer = kValidate[seed / 24 % 4];
        const float size = kSizes[seed / 96 % 3];
        const uint32_t flags = kWords[seed / 288 % 3];
        const int32_t facingWord = seed / 864 == 0 ? 5 : -1;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Begin(o, answer);
            int32_t facing = facingWord;
            AddRange(&facing, sizeof(facing), 0x7f000000u);
            ctx.Mark(side ? "ours" : "original");
            uint32_t r = 0;
            const unsigned long fault = Guarded(
                [&]() -> uint32_t {
                    // Ours takes the word as a SnapState *; the stood-in Validate only logs it.
                    if (side == 0) return original(&F(fObject), &facing, size, flags);
                    return ObjectPlacement::ValidateFacing(reinterpret_cast<ifaces::cTSObject *>(&F(fObject)), &facing,
                                                           size,
                                                           reinterpret_cast<ObjectPlacement::SnapState *>(uintptr_t(flags)));
                },
                &r);
            End(outcome[side], fault, r);
        }
        if (!Same(ctx, outcome[0], outcome[1], "validate facing", seed)) return;
    }
}

// ValidatePosition: 4 (facing) x 4 (Validate's answer) x 3 x 3 (sizes) x 3 x 3 (words) = 1296.
DIFF_TEST(WorldObjectPlacement_ValidatePosition, 0x7e8c10)
{
    using Fn = uint32_t(__cdecl *)(void *, const float *, float, float, uint32_t, uint32_t);
    const Fn original = ctx.Original<Fn>(0x7e8c10);
    shape::StandIn validate{0x7e8c60u, &ObjectPlacement::Validate, &StubValidate};
    for (uint32_t seed = 0; seed < 4 * 4 * 3 * 3 * 3 * 3; ++seed) {
        Object o;
        o.facing = kFacing[seed % 4];
        const uint32_t answer = kValidate[seed / 4 % 4];
        const float size = kSizes[seed / 16 % 3];
        const float size2 = kSizes[seed / 48 % 3];
        const uint32_t word = kWords[seed / 144 % 3];
        const uint32_t flags = kWords[seed / 432 % 3];
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Begin(o, answer);
            float position[3] = {1.0f, 2.0f, -3.5f};
            AddRange(position, sizeof(position), 0x7e000000u);
            ctx.Mark(side ? "ours" : "original");
            uint32_t r = 0;
            const unsigned long fault = Guarded(
                [&]() -> uint32_t {
                    // Ours takes the word as a SnapState *; the stood-in Validate only logs it.
                    if (side == 0) return original(&F(fObject), position, size, size2, word, flags);
                    return ObjectPlacement::ValidatePosition(reinterpret_cast<ifaces::cTSObject *>(&F(fObject)),
                                                             position, size, size2, word,
                                                             reinterpret_cast<ObjectPlacement::SnapState *>(uintptr_t(flags)));
                },
                &r);
            End(outcome[side], fault, r);
        }
        if (!Same(ctx, outcome[0], outcome[1], "validate position", seed)) return;
    }
}
