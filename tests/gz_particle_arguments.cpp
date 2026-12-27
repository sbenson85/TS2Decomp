// Differential tests of what the particle commands share, called directly: the values in a command's words
// (src/gz/CommandValues.cpp), a curve's (src/ts/cTSEffectsParser.cpp), the switches of rate
// (src/gz/ParticleSwitches.cpp), and the descriptions' own parsing (src/ts/cTSParticlesArguments.cpp).
#include "particle_script.h"

#include "gz/ParticleSwitches.h"
#include "ts/cTSEffectsParser.h"

using namespace pscript;

namespace {

using MemberFn = void(__thiscall *)(void *, void *, void *);
using CurveFn = void(__cdecl *)(void *, void *, void *, float);

template <class State, class Base>
void MemberCases(difftest::Context &ctx, uint32_t rva, void (Base::*ours)(cp::cIBaseParser *, cp::cIArguments *), const Grammar &grammar)
{
    const auto original = ctx.Original<MemberFn>(rva);
    Cases<State>(ctx, grammar, [=](bool isOurs, State &state, cp::cIBaseParser *parser, cp::cIArguments *args) {
        if (isOurs) (state.*ours)(parser, args);
        else original(&state, parser, args);
    });
}
void BaseCases(difftest::Context &ctx, uint32_t rva, void (cTSBaseParticlesDescription::*ours)(cp::cIBaseParser *, cp::cIArguments *),
               const Grammar &grammar)
{
    MemberCases<cTSParticlesDescription>(ctx, rva, ours, grammar);
    MemberCases<cTSMetaParticlesDescription>(ctx, rva, ours, grammar);
}

const std::vector<Switch> kCurve = {{"sin", "fff?f?"}, {"vary", "u"}};

struct Floats {
    float values[4] = {-9.0f, -9.0f, -9.0f, -9.0f};
};
void Prepare(Floats &, std::mt19937 &) {}
void List(Dump &dump, const Floats &floats)
{
    for (const float f : floats.values) dump("value", f);
}

} // namespace

// ---- the values in a word --------------------------------------------------------------------------------------------------

DIFF_TEST(CommandValues_Count, 0xaf6a80)
{
    const auto original = ctx.Original<int32_t(__cdecl *)(const char *)>(0xaf6a80);
    static const char kAlphabet[] = "ab1  \t\n\r\"\"(())";
    uint32_t threw = 0, several = 0, unclosed = 0;
    for (const uint32_t seed : fuzz::Seeds(20000)) {
        std::mt19937 gen(seed);
        char text[32] = {}; // the NULs after the text end the count that steps past the first one (the ORIGINAL-BUG)
        for (uint32_t i = 0, count = gen() % 12; i < count; ++i) text[i] = kAlphabet[gen() % (sizeof kAlphabet - 1)];
        Dump sides[2];
        int32_t values = 0;
        for (int ours = 0; ours < 2; ++ours)
            if (Guarded(sides[ours], [&] { values = ours ? cp::CountValues(text) : original(text); })) sides[ours]("count", values);
            else ++threw;
        ++ctx.cases;
        several += values > 1;
        unclosed += std::strchr(text, '(') && !std::strchr(text, ')');
        if (const std::string difference = sides[0].Difference(sides[1]); !difference.empty())
            ctx.Fail("seed %u: '%s': %s", seed, text, difference.c_str());
    }
    fuzz::RequireOccurred(ctx, "an error", threw);
    fuzz::RequireOccurred(ctx, "several values", several);
    fuzz::RequireOccurred(ctx, "a group left open", unclosed);
}
DIFF_TEST(CommandValues_FloatPair, 0xaf6f20)
{
    const auto original = ctx.Original<float *(__cdecl *)(float *, void *, const char *const *const *, int32_t)>(0xaf6f20);
    Cases<Floats>(ctx, {"pair", "ff?"}, [=](bool ours, Floats &out, cp::cIBaseParser *parser, cp::cIArguments *args) {
        uint32_t count;
        const char *const *const words = args->Positional(&count, 1, 2);
        const float *const result = ours ? cp::EvalFloatPair(out.values, parser, words, static_cast<int32_t>(count))
                                         : original(out.values, parser, &words, static_cast<int32_t>(count));
        return result == out.values;
    });
}
DIFF_TEST(CommandValues_Vector3InRange, 0xaf7050)
{
    const auto original = ctx.Original<float *(__cdecl *)(float *, void *, const char *, float, float)>(0xaf7050);
    for (const char *const kind : {"c", "v"})
        Cases<Floats>(ctx, {"vector", kind}, [=](bool ours, Floats &out, cp::cIBaseParser *parser, cp::cIArguments *args) {
            const char *const text = args->PositionalExactly(1)[0];
            if (ours) cp::EvalVector3InRange(out.values, parser, text, 0.0f, 1.0f);
            else original(out.values, parser, text, 0.0f, 1.0f);
        });
}

// ---- a curve's -------------------------------------------------------------------------------------------------------------

DIFF_TEST(EffectCurve_ParseOr, 0xbd1b70)
{
    const auto original = ctx.Original<CurveFn>(0xbd1b70);
    Cases<cTSEffectCurve>(ctx, {"curve", "f*", {{"sin", "f?f?f?f?"}}},
                          [=](bool ours, cTSEffectCurve &curve, cp::cIBaseParser *parser, cp::cIArguments *args) {
                              if (ours) ParseEffectCurveOr(&curve, args, parser, 30.0f);
                              else original(&curve, args, parser, 30.0f);
                          });
}
DIFF_TEST(EffectCurve_Set, 0xbd1be0)
{
    const auto original = ctx.Original<void(__cdecl *)(void *, const char *const *, uint32_t, void *, float)>(0xbd1be0);
    Cases<cTSEffectCurve>(ctx, {"curve", "f*"}, [=](bool ours, cTSEffectCurve &curve, cp::cIBaseParser *parser, cp::cIArguments *args) {
        uint32_t count;
        const char *const *const words = args->Positional(&count, 0, 10);
        if (ours) SetEffectCurve(&curve, words, count, parser, 2.5f);
        else original(&curve, words, count, parser, 2.5f);
    });
}
DIFF_TEST(EffectCurve_ConstantOr, 0xbd1ce0)
{
    const auto original = ctx.Original<CurveFn>(0xbd1ce0);
    Cases<cTSEffectCurve>(ctx, {"curve", "f*"}, [=](bool ours, cTSEffectCurve &curve, cp::cIBaseParser *parser, cp::cIArguments *args) {
        if (ours) ParseEffectConstantOr(&curve, args, parser, 30.0f);
        else original(&curve, args, parser, 30.0f);
    });
}

// ---- the commands both blocks have -----------------------------------------------------------------------------------------

DIFF_TEST(ParticleDescription_ParseColor, 0xbfbc50)
{
    for (const char *const name : {"color", "color255"})
        BaseCases(ctx, 0xbfbc50, &cTSBaseParticlesDescription::ParseColor, {name, "cc*", {{"vary", "c"}}});
}
DIFF_TEST(ParticleDescription_ParseAlpha, 0xbfbb60)
{
    for (const char *const name : {"alpha", "alpha255"}) BaseCases(ctx, 0xbfbb60, &cTSBaseParticlesDescription::ParseAlpha, {name, "f*", kCurve});
}
DIFF_TEST(ParticleDescription_ParseSize, 0xbfc150) { BaseCases(ctx, 0xbfc150, &cTSBaseParticlesDescription::ParseSize, {"size", "f*", kCurve}); }
DIFF_TEST(ParticleDescription_ParseAspect, 0xbfbbf0) { BaseCases(ctx, 0xbfbbf0, &cTSBaseParticlesDescription::ParseAspect, {"aspect", "f*", kCurve}); }
DIFF_TEST(ParticleDescription_ParseEmit, 0xbfbdd0)
{
    BaseCases(ctx, 0xbfbdd0, &cTSBaseParticlesDescription::ParseEmit, {"emit", "", {{"speed", "ff?"}, {"dir", "vd?"}}});
}
DIFF_TEST(ParticleDescription_ParseLife, 0xbfc0a0)
{
    BaseCases(ctx, 0xbfc0a0, &cTSBaseParticlesDescription::ParseLife, {"life", "ff?", {{"preroll", "f"}}});
}
DIFF_TEST(ParticleDescription_ParseTerrainRepel, 0xbfc1b0)
{
    BaseCases(ctx, 0xbfc1b0, &cTSBaseParticlesDescription::ParseTerrainRepel,
              {"terrainRepel", "ff", {{"scout", "f"}, {"vertical", "f"}, {"killHeight", "f"}}});
}

// ---- rate, inject and maintain; the end of a block -------------------------------------------------------------------------

DIFF_TEST(ParticleSwitches_Rate, 0xbe7020)
{
    const auto original = ctx.Original<void(__cdecl *)(void *, void *, void *)>(0xbe7020);
    const Grammar grammar{"rate",
                          "",
                          {{"loop", "fn?"},
                           {"single", "f?"},
                           {"sustain", "fn?"},
                           {"sizeScale"},
                           {"areaScale"},
                           {"volumeScale"},
                           {"speedScale", "f"},
                           {"delay", "ff?"},
                           {"trigger", "ff?"},
                           {"cycleKill"}}};
    Cases<cParticlesState>(
        ctx, grammar,
        [=](bool ours, cParticlesState &state, cp::cIBaseParser *parser, cp::cIArguments *args) {
            if (ours) TakeRateSwitches(args, parser, state);
            else original(args, parser, &state);
        },
        {.seeds = 800});
}
DIFF_TEST(ParticleSwitches_MetaRate, 0xbf0ef0)
{
    const auto original = ctx.Original<void(__cdecl *)(void *, void *, void *)>(0xbf0ef0);
    const Grammar grammar{"rate",
                          "",
                          {{"loop", "fn?"},
                           {"single", "f?"},
                           {"sustain"},
                           {"sizeScale"},
                           {"areaScale"},
                           {"volumeScale"},
                           {"delay", "ff?"},
                           {"trigger", "ff?"}}};
    Cases<cTSMetaParticlesDescription>(
        ctx, grammar,
        [=](bool ours, cTSMetaParticlesDescription &d, cp::cIBaseParser *parser, cp::cIArguments *args) {
            if (ours) TakeMetaRateSwitches(args, d, parser);
            else original(args, &d, parser);
        },
        {.seeds = 800});
}

namespace {
// The description is drawn; the line says nothing.
template <class D> void FinishCases(difftest::Context &ctx, uint32_t rva)
{
    const auto original = ctx.Original<void(__thiscall *)(void *)>(rva);
    Cases<D>(
        ctx, {"end"},
        [=](bool ours, D &d, cp::cIBaseParser *, cp::cIArguments *) {
            if (ours) d.FinishParsing();
            else original(&d);
        },
        {.seeds = 200});
}
} // namespace

DIFF_TEST(ParticleDescription_FinishParsing, 0xbe58d0)
{
    FinishCases<cTSParticlesDescription>(ctx, 0xbe58d0);
    // Each flag beside a tractor path's, alone, with the drags, paths and lives that matter.
    const auto original = ctx.Original<void(__thiscall *)(void *)>(0xbe58d0);
    constexpr float kNoPath = -100.0f;
    uint32_t freed = 0, kept = 0;
    for (int bit = -1; bit < 64; ++bit)
        for (const float drag : {0.0f, 0.5f})
            for (const float last : {-1.0f, 0.0f, 3.0f, kNoPath}) {
                Dump sides[2];
                for (int ours = 0; ours < 2; ++ours) {
                    cTSParticlesDescription d;
                    d.mFlags = ParticleFlags::kTractorPath | (bit < 0 ? 0 : 1ull << bit);
                    d.mDrag = drag;
                    if (last != kNoPath) d.mPath.mPoints.push_back({{1.0f, 2.0f, 3.0f}, {0.0f, 0.0f, 0.0f}, last});
                    if (ours) d.FinishParsing();
                    else original(&d);
                    List(sides[ours], d);
                    if (ours) ++(d.mFlags & ParticleFlags::kTractorPath ? kept : freed);
                }
                ++ctx.cases;
                if (const std::string difference = sides[0].Difference(sides[1]); !difference.empty())
                    ctx.Fail("flag %d, drag %g, last %g: %s", bit, drag, last, difference.c_str());
            }
    fuzz::RequireOccurred(ctx, "a tractor path made free", freed);
    fuzz::RequireOccurred(ctx, "a tractor path kept", kept);
}
DIFF_TEST(MetaParticleDescription_FinishParsing, 0xbefb90) { FinishCases<cTSMetaParticlesDescription>(ctx, 0xbefb90); }

// ---- attractors and colliders ----------------------------------------------------------------------------------------------

DIFF_TEST(ParticleAttractor_Reset, 0xbdded0)
{
    const auto original = ctx.Original<void(__thiscall *)(void *)>(0xbdded0);
    Cases<cTSParticleAttractor>(
        ctx, {"reset"},
        [=](bool ours, cTSParticleAttractor &attractor, cp::cIBaseParser *, cp::cIArguments *) {
            if (ours) attractor.Reset();
            else original(&attractor);
        },
        {.seeds = 60});
}
DIFF_TEST(ParticleAttractor_Parse, 0xbde020)
{
    const auto original = ctx.Original<bool(__thiscall *)(void *, void *, void *, const char *)>(0xbde020);
    const Grammar own{"attractor", "fff*", {{"local", "v"}, {"point", "v"}, {"line", "vv"}, {"plane", "vvv"}, {"sphere", "vf"}, {"death", "f?"}}};
    const Grammar named{"force", "", {{"attractor", "vfff*"}}};
    for (const char *const name : {static_cast<const char *>(nullptr), "attractor"})
        Cases<cTSParticleAttractor>(
            ctx, name ? named : own,
            [=](bool ours, cTSParticleAttractor &attractor, cp::cIBaseParser *parser, cp::cIArguments *args) {
                return ours ? attractor.Parse(parser, args, name) : original(&attractor, parser, args, name);
            },
            {.seeds = 800});
}
DIFF_TEST(ParticleCollider_Parse, 0xbdf9c0)
{
    const auto original = ctx.Original<void(__cdecl *)(void *, void *, void *)>(0xbdf9c0);
    const Grammar grammar{"collider",
                          "",
                          {{"bounce", "ff?"},
                           {"slide", "f"},
                           {"absorb", "f"},
                           {"radius", "f"},
                           {"death", "f"},
                           {"collideEffect", "x"},
                           {"deathEffect", "x"},
                           {"debug"},
                           {"basis", "vvv"},
                           {"rect", "vfff*"}}};
    Cases<cTSParticleCollider>(
        ctx, grammar,
        [=](bool ours, cTSParticleCollider &collider, cp::cIBaseParser *parser, cp::cIArguments *args) {
            if (ours) collider.Parse(parser, args);
            else original(parser, args, &collider);
        },
        {.seeds = 1200});
}
