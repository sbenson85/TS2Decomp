// Differential tests of the path a `path` block builds (src/ts/cTSParticlePathBuilder.cpp) against the originals.
#include "particle_script.h"

#include <memory>

using namespace pscript;
using Builder = cTSParticlePathBuilder;

namespace {

using VoidFn = void(__thiscall *)(void *);
using VectorFn = void(__thiscall *)(void *, const float *);
using FloatFn = void(__thiscall *)(void *, float);
using PointsFn = void(__thiscall *)(void *, void *);

struct PathCase {
    Builder path;
    std::vector<cTSParticlePathPoint> points;
};
void Prepare(PathCase &state, std::mt19937 &gen)
{
    pdesc::Filler fill{gen};
    PathWords &words = WordsOf(state.path);
    // Most paths fit together: 2 to 5 positions, and none, one or as many of the others.
    words.positions.resize(gen() % 12 ? 2 + gen() % 4 : gen() % 2);
    for (auto &p : words.positions) fill("", p);
    if (words.positions.size() > 1 && gen() % 4 == 0) { // two at the same place, or just too near for a direction
        words.positions[0] = {0.0f, 0.0f, 0.0f};
        words.positions[1] = {gen() % 2 ? 1e-6f : 0.0f, 0.0f, 0.0f};
    }
    const auto size = [&]() -> size_t {
        const uint32_t kind = gen() % 16;
        return kind < 5 ? 0 : kind < 9 ? 1 : kind < 15 ? words.positions.size() : 2 + gen() % 3;
    };
    words.speeds.resize(size());
    if (gen() % 12 == 0 || words.speeds.empty()) words.velocities.resize(size());
    words.times.resize(size());
    for (float &f : words.speeds) fill("", f);
    for (auto &v : words.velocities) fill("", v);
    float time = 0.0f;
    for (float &f : words.times) f = time += static_cast<float>(gen() % 4) * 0.5f;
    words.ended = gen() % 12 == 0;
    fill("", state.points);
}
void List(Dump &dump, const PathCase &state)
{
    pscript::List(dump, state.path);
    dump("points", state.points);
}

// `operate(ours, state, vector, number)` on paths with the same values; it must work in some of them, and fail in some.
template <class Operate> void PathCases(difftest::Context &ctx, uint32_t seeds, Operate operate, bool fails = true)
{
    uint32_t worked = 0, threw = 0;
    for (const uint32_t seed : fuzz::Seeds(seeds)) {
        std::mt19937 gen(seed);
        const uint32_t contents = gen();
        fxdesc::Vector3 vector;
        float number;
        pdesc::Filler{gen}("", vector);
        pdesc::Filler{gen}("", number);
        Dump sides[2];
        for (int ours = 0; ours < 2; ++ours) {
            const auto state = std::make_unique<PathCase>();
            std::mt19937 drawn(contents);
            Prepare(*state, drawn);
            const bool finished = Guarded(sides[ours], [&] { operate(ours != 0, *state, vector, number); });
            ++(finished ? worked : threw);
            List(sides[ours], *state);
        }
        ++ctx.cases;
        if (const std::string difference = sides[0].Difference(sides[1]); !difference.empty()) ctx.Fail("seed %u: %s", seed, difference.c_str());
    }
    fuzz::RequireOccurred(ctx, "it worked", worked);
    if (fails) fuzz::RequireOccurred(ctx, "it threw", threw);
}

void VoidCases(difftest::Context &ctx, uint32_t rva, uint32_t seeds, void (Builder::*member)(), bool fails)
{
    const auto original = ctx.Original<VoidFn>(rva);
    PathCases(
        ctx, seeds,
        [=](bool ours, PathCase &state, const fxdesc::Vector3 &, float) {
            if (ours) (state.path.*member)();
            else original(&state.path);
        },
        fails);
}
void VectorCases(difftest::Context &ctx, uint32_t rva, void (Builder::*member)(const fxdesc::Vector3 &))
{
    const auto original = ctx.Original<VectorFn>(rva);
    PathCases(ctx, 400, [=](bool ours, PathCase &state, const fxdesc::Vector3 &vector, float) {
        if (ours) (state.path.*member)(vector);
        else original(&state.path, &vector.x);
    });
}
void FloatCases(difftest::Context &ctx, uint32_t rva, void (Builder::*member)(float))
{
    const auto original = ctx.Original<FloatFn>(rva);
    PathCases(ctx, 400, [=](bool ours, PathCase &state, const fxdesc::Vector3 &, float number) {
        if (ours) (state.path.*member)(number);
        else original(&state.path, number);
    });
}

} // namespace

DIFF_TEST(ParticlePathBuilder_Construct, 0xbfa4a0)
{
    Dump sides[2];
    alignas(Builder) uint8_t memory[sizeof(Builder)];
    std::memset(memory, 0x9a, sizeof memory);
    ctx.Original<VoidFn>(0xbfa4a0)(memory);
    pscript::List(sides[0], *reinterpret_cast<Builder *>(memory));
    std::destroy_at(reinterpret_cast<Builder *>(memory));
    pscript::List(sides[1], Builder());
    ++ctx.cases;
    if (const std::string difference = sides[0].Difference(sides[1]); !difference.empty()) ctx.Fail("%s", difference.c_str());
}
DIFF_TEST(ParticlePathBuilder_Destroy, 0xbe19f0)
{
    const auto original = ctx.Original<VoidFn>(0xbe19f0);
    for (const uint32_t seed : fuzz::Seeds(100)) {
        long long left[2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 gen(seed);
            alignas(Builder) uint8_t memory[sizeof(Builder)];
            const difftest::AllocationCounter counter;
            auto *const path = new (memory) Builder;
            pscript::Prepare(*path, gen);
            if (ours) std::destroy_at(path);
            else original(path);
            left[ours] = counter.Blocks();
        }
        ++ctx.cases;
        if (left[0] || left[1]) ctx.Fail("seed %u: %lld blocks left, ours %lld", seed, left[0], left[1]);
    }
}
DIFF_TEST(ParticlePathBuilder_Clear, 0xbfac00) { VoidCases(ctx, 0xbfac00, 60, &Builder::Clear, false); }
DIFF_TEST(ParticlePathBuilder_BeginPath, 0xbfaaa0) { VoidCases(ctx, 0xbfaaa0, 60, &Builder::BeginPath, false); }
DIFF_TEST(ParticlePathBuilder_EndPath, 0xbfac30) { VoidCases(ctx, 0xbfac30, 4000, &Builder::EndPath, true); }
DIFF_TEST(ParticlePathBuilder_Check, 0xbfaab0)
{
    const auto original = ctx.Original<VoidFn>(0xbfaab0);
    PathCases(ctx, 3000, [=](bool ours, PathCase &state, const fxdesc::Vector3 &, float) {
        if (ours) state.path.Check();
        else original(&state.path);
    });
}
DIFF_TEST(ParticlePathBuilder_AddPosition, 0xbfa890) { VectorCases(ctx, 0xbfa890, &Builder::AddPosition); }
DIFF_TEST(ParticlePathBuilder_AddDeltaPosition, 0xbfa6b0) { VectorCases(ctx, 0xbfa6b0, &Builder::AddDeltaPosition); }
DIFF_TEST(ParticlePathBuilder_AddVelocity, 0xbfaa10) { VectorCases(ctx, 0xbfaa10, &Builder::AddVelocity); }
DIFF_TEST(ParticlePathBuilder_AddSpeed, 0xbfa8f0) { FloatCases(ctx, 0xbfa8f0, &Builder::AddSpeed); }
DIFF_TEST(ParticlePathBuilder_AddTime, 0xbfa980) { FloatCases(ctx, 0xbfa980, &Builder::AddTime); }
DIFF_TEST(ParticlePathBuilder_AddDeltaTime, 0xbfa790) { FloatCases(ctx, 0xbfa790, &Builder::AddDeltaTime); }

// The points of a path that has ended (the original's EndPath on both sides), or the error for one that never can.
// 0xbfb1f0 narrowed: a path whose numbers of values fit has ended, which gives it a time per position: 0xbfb291 reads one for
// each unchecked, and the blocks end it first (0xbe5a97, 0xbefca7).
DIFF_TEST(ParticlePathBuilder_GetPoints, 0xbfb1f0)
{
    const auto original = ctx.Original<PointsFn>(0xbfb1f0);
    const auto end = ctx.Original<VoidFn>(0xbfac30), check = ctx.Original<VoidFn>(0xbfaab0);
    PathCases(
        ctx, 4000,
        [=](bool ours, PathCase &state, const fxdesc::Vector3 &, float) {
            Dump refused;
            if (Guarded(refused, [&] { check(&state.path); })) end(&state.path);
            if (ours) state.path.GetPoints(&state.points);
            else original(&state.path, &state.points);
        },
        true);
}
