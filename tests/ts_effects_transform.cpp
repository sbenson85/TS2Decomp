// fx::EffectsTransform (src/ts/EffectsTransform.h): ToLocal 0x3a34b0 (lane WO), Apply 0xbc1010 and Reset 0xbbc9b0 (lane WR):
// original vs ours, on the same random transforms and points (NaNs included), compared bit for bit.
#include "ts_effects_collection.h"

using namespace fxtest;

DIFF_TEST(EffectsTransform_ToLocal, 0x3a34b0)
{
    using Fn = void(__thiscall *)(const fx::EffectsTransform *, fx::Vector3 *);
    const Fn original = ctx.Original<Fn>(0x3a34b0);
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 r(seed + 11);
        fx::EffectsTransform t;
        RandomTransform(t, r);
        t.flags |= uint8_t(r() & ~uint32_t(fx::EffectsTransform::kRotated));
        const fx::Vector3 start = {testhelp::FewOrUniform(r, -8.0f, 8.0f), testhelp::FewOrUniform(r, -8.0f, 8.0f),
                                   testhelp::FewOrUniform(r, -8.0f, 8.0f)};
        fx::Vector3 a = start, b = start;
        original(&t, &a);
        t.ToLocal(&b);
        const Blob sa = {Bits(a.x), Bits(a.y), Bits(a.z)}, sb = {Bits(b.x), Bits(b.y), Bits(b.z)};
        Same(ctx, sa, sb, "EffectsTransform_ToLocal", seed);
    }
}

DIFF_TEST(EffectsTransform_Apply, 0xbc1010)
{
    using Fn = void(__thiscall *)(const fx::EffectsTransform *, fx::Vector3 *);
    const Fn original = ctx.Original<Fn>(0xbc1010);
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 r(seed + 17);
        fx::EffectsTransform t;
        RandomTransform(t, r);
        t.flags |= uint8_t(r() & ~uint32_t(fx::EffectsTransform::kRotated));
        const fx::Vector3 start = {testhelp::FewOrUniform(r, -8.0f, 8.0f), testhelp::FewOrUniform(r, -8.0f, 8.0f),
                                   testhelp::FewOrUniform(r, -8.0f, 8.0f)};
        fx::Vector3 a = start, b = start;
        original(&t, &a);
        t.Apply(&b);
        const Blob sa = {Bits(a.x), Bits(a.y), Bits(a.z)}, sb = {Bits(b.x), Bits(b.y), Bits(b.z)};
        Same(ctx, sa, sb, "EffectsTransform_Apply", seed);
    }
}

DIFF_TEST(EffectsTransform_Reset, 0xbbc9b0)
{
    using Fn = void(__thiscall *)(fx::EffectsTransform *);
    const Fn original = ctx.Original<Fn>(0xbbc9b0);
    for (uint32_t seed = 0; seed < 64; ++seed) {
        std::mt19937 r(seed + 19);
        // A word either side of the transform: nothing past it is written.
        uint32_t a[sizeof(fx::EffectsTransform) / 4 + 2], b[sizeof(a) / 4];
        for (uint32_t &w : a) w = r();
        std::memcpy(b, a, sizeof(a));
        original(reinterpret_cast<fx::EffectsTransform *>(a + 1));
        reinterpret_cast<fx::EffectsTransform *>(b + 1)->Reset();
        Same(ctx, Blob(std::begin(a), std::end(a)), Blob(std::begin(b), std::end(b)), "EffectsTransform_Reset", seed);
    }
}

// RotateX 0xbd1760 and RotateY 0xbd1870 (lane 261219ak): the turn about one axis by an angle in radians, the sine and cosine
// taken inside. Original vs ours on random transforms (NaNs among the entries), bit for bit, the version and flags too.
namespace {
template <void (fx::EffectsTransform::*Turn)(float)>
void TurnAboutAxis(difftest::Context &ctx, uint32_t rva, const char *name)
{
    using Fn = void(__thiscall *)(fx::EffectsTransform *, float);
    const Fn original = ctx.Original<Fn>(rva);
    static const float kAngles[] = {0.0f, -0.0f, 1.0f, -1.0f, 3.14159265f, 6.2831855f, 1e-8f, 1e8f, -1e30f, 1.5707964f,
                                    std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
                                    std::numeric_limits<float>::quiet_NaN()};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 r(seed + 23);
        fx::EffectsTransform a;
        RandomTransform(a, r);
        a.flags |= uint8_t(r() & 0xff);
        fx::EffectsTransform b = a;
        const float angle = seed % 3 == 0 ? kAngles[(seed / 3) % std::size(kAngles)] : testhelp::FewOrUniform(r, -7.0f, 7.0f);
        original(&a, angle);
        (b.*Turn)(angle);
        Blob sa(sizeof a), sb(sizeof b);
        std::memcpy(sa.data(), &a, sizeof a);
        std::memcpy(sb.data(), &b, sizeof b);
        Same(ctx, sa, sb, name, seed);
    }
}
} // namespace

DIFF_TEST(EffectsTransform_RotateX, 0xbd1760)
{
    TurnAboutAxis<&fx::EffectsTransform::RotateX>(ctx, 0xbd1760, "EffectsTransform_RotateX");
}

DIFF_TEST(EffectsTransform_RotateY, 0xbd1870)
{
    TurnAboutAxis<&fx::EffectsTransform::RotateY>(ctx, 0xbd1870, "EffectsTransform_RotateY");
}
