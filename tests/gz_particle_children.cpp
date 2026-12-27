// Differential tests of the commands of the `particles` block (src/gz/ParticleCommands.cpp) against the originals, on lines of
// script (tests/particle_script.h). The blocks themselves are in tests/gz_particle_commands.cpp.
#include "particle_script.h"
#include "gz_particle_commands.h" // EnumTableFill

using namespace pscript;

namespace {

template <class C> void ParticleCases(difftest::Context &ctx, uint32_t rva, const Grammar &grammar, uint32_t seeds = 400)
{
    const ptest::EnumTableFill align(ctx, 0x10fd18c, 0), draw(ctx, 0x10fd180, 0x20), speeds(ctx, 0x10fd198, 0x40);
    CommandCases<C, cParticlesState>(ctx, rva, grammar, {.seeds = seeds});
}

const std::vector<Switch> kCollider = {{"bounce", "ff?"},      {"slide", "f"},       {"absorb", "f"}, {"radius", "f"},   {"death", "f"},
                                       {"collideEffect", "x"}, {"deathEffect", "x"}, {"debug"},       {"basis", "vvv"}, {"rect", "vfff*"}};
const std::vector<Switch> kScrew = {{"screw", "f"},       {"screwRadius", "ff*"}, {"screwRadiusToSpeed", "e"}, {"screwRadiusVary", "u"},
                                    {"screwRadiusMax", "f"}, {"screwAngle", "ff*"}, {"screwAngleToSpeed", "e"}, {"screwAngleVary", "u"}};

std::vector<Switch> With(std::vector<Switch> all, std::initializer_list<Switch> more)
{
    all.insert(all.end(), more);
    return all;
}

} // namespace

DIFF_TEST(ParticleCommand_Color, 0xbe2ed0)
{
    for (const char *const name : {"color", "colour255"}) ParticleCases<cParticleColorCommand>(ctx, 0xbe2ed0, {name, "cc*", {{"vary", "c"}}});
}
DIFF_TEST(ParticleCommand_Alpha, 0xbe2c70)
{
    for (const char *const name : {"alpha", "alpha255"})
        ParticleCases<cParticleAlphaCommand>(ctx, 0xbe2c70, {name, "f*", {{"sin", "fff?f?"}, {"vary", "u"}}});
}
DIFF_TEST(ParticleCommand_Size, 0xbe43c0) { ParticleCases<cParticleSizeCommand>(ctx, 0xbe43c0, {"size", "f*", {{"sin", "fff?f?"}, {"vary", "u"}}}); }
DIFF_TEST(ParticleCommand_Aspect, 0xbe2c90) { ParticleCases<cParticleAspectCommand>(ctx, 0xbe2c90, {"aspect", "f*", {{"sin", "fff?f?"}, {"vary", "u"}}}); }
DIFF_TEST(ParticleCommand_Life, 0xbe3ab0) { ParticleCases<cParticleLifeCommand>(ctx, 0xbe3ab0, {"life", "ff?", {{"preroll", "f"}}}); }
DIFF_TEST(ParticleCommand_TerrainRepel, 0xbe4d30)
{
    ParticleCases<cParticleTerrainRepelCommand>(ctx, 0xbe4d30, {"terrainRepel", "ff", {{"scout", "f"}, {"vertical", "f"}, {"killHeight", "f"}}});
}
DIFF_TEST(ParticleCommand_Emit, 0xbe30c0)
{
    ParticleCases<cParticleEmitCommand>(
        ctx, 0xbe30c0, {"emit", "", {{"speed", "ff?"}, {"dir", "vd?"}, {"base"}, {"radial"}, {"scaleExisting"}}}, 800);
}
DIFF_TEST(ParticleCommand_Rates, 0xbe3fc0)
{
    const std::vector<Switch> often = {{"loop", "fn?"},  {"single", "f?"},   {"sustain", "fn?"}, {"sizeScale"},      {"areaScale"},
                                       {"volumeScale"}, {"speedScale", "f"}, {"delay", "ff?"},   {"trigger", "ff?"}, {"cycleKill"}};
    ParticleCases<cParticleRateCommand>(ctx, 0xbe3fc0, {"rate", "f*", With(often, {{"sin", "fff?f?"}})}, 800);
    ParticleCases<cParticleInjectCommand>(ctx, 0xbe3a60, {"inject", "f?", often});
    ParticleCases<cParticleMaintainCommand>(ctx, 0xbe3ad0, {"maintain", "f?", often});
}
DIFF_TEST(ParticleCommand_Stretch, 0xbe4b40) { ParticleCases<cParticleStretchCommand>(ctx, 0xbe4b40, {"stretch", "f"}, 40); }
DIFF_TEST(ParticleCommand_DeathEffect, 0xbe2ef0) { ParticleCases<cParticleDeathEffectCommand>(ctx, 0xbe2ef0, {"deathEffect", "x"}, 40); }
DIFF_TEST(ParticleCommand_Alignment, 0xbe2c40) { ParticleCases<cParticleAlignmentCommand>(ctx, 0xbe2c40, {"align", "e"}, 100); }
DIFF_TEST(ParticleCommand_Frames, 0xbe39c0)
{
    ParticleCases<cParticleFramesCommand>(ctx, 0xbe39c0, {"frames", "", {{"speed", "f"}, {"count", "n"}, {"start", "n"}}});
}
DIFF_TEST(ParticleCommand_Material, 0xbe3b20)
{
    for (const char *const name : {"material", "billboardMaterial"})
        ParticleCases<cParticleMaterialCommand>(ctx, 0xbe3b20, {name, "x", {{"light"}}}, 200);
}
DIFF_TEST(ParticleCommand_Shape, 0xbe4300) { ParticleCases<cParticleShapeCommand>(ctx, 0xbe4300, {"shape", "x", {{"light"}}}, 200); }
DIFF_TEST(ParticleCommand_Texture, 0xbe4d70)
{
    ParticleCases<cParticleTextureCommand>(
        ctx, 0xbe4d70,
        {"texture", "x?", {{"tile", "nn?"}, {"draw", "e"}, {"layer", "n"}, {"directLayer", "n"}, {"light"}, {"acceptOverride"}, {"acceptComposite"}}},
        1200);
}
DIFF_TEST(ParticleCommand_RandomWalk, 0xbe3dd0)
{
    ParticleCases<cParticleRandomWalkCommand>(ctx, 0xbe3dd0, {"randomWalk", "", {{"delay", "ff?"}, {"strength", "ff?"}, {"turn", "uu?"}}});
}
DIFF_TEST(ParticleCommand_Attractor, 0xbe2cc0)
{
    ParticleCases<cParticleAttractorCommand>(
        ctx, 0xbe2cc0,
        {"attractor", "fff*", {{"local", "v"}, {"point", "v"}, {"line", "vv"}, {"plane", "vvv"}, {"sphere", "vf"}, {"death", "f?"}}}, 800);
}
DIFF_TEST(ParticleCommand_Collide, 0xbe2da0)
{
    ParticleCases<cParticleCollideCommand>(ctx, 0xbe2da0, {"collide", "x", With(kCollider, {{"reset"}})}, 800);
}
DIFF_TEST(ParticleCommand_PlaneCollision, 0xbe3ca0)
{
    ParticleCases<cParticlePlaneCollisionCommand>(ctx, 0xbe3ca0, {"collider-plane", "vvv", kCollider});
}
DIFF_TEST(ParticleCommand_TerrainCollide, 0xbe4b80)
{
    ParticleCases<cParticleTerrainCollideCommand>(ctx, 0xbe4b80,
                                                  {"terrainCollide",
                                                   "",
                                                   {{"bounce", "f"},
                                                    {"pinToTerrain"},
                                                    {"sticky"},
                                                    {"killOutsideTerrain"},
                                                    {"death", "u"},
                                                    {"deathByWater", "u"},
                                                    {"limitHeight", "f"}}},
                                                  600);
}
DIFF_TEST(ParticleCommand_Rotate, 0xbe4000)
{
    ParticleCases<cParticleRotateCommand>(ctx, 0xbe4000,
                                          {"rotate",
                                           "f*",
                                           {{"sin", "fff?f?"},
                                            {"vary", "u"},
                                            {"multVaryRange", "ff"},
                                            {"offset", "f"},
                                            {"axis", "v"},
                                            {"pivot", "vv*"},
                                            {"pivotVary", "v"}}},
                                          1200);
}
// A block's second turn, or its third, which is refused once `-axis` is read. A third turn's curve is written before that, over
// the pivots (0xbe4024): there are none here, and the curve is taken out again.
struct LastTurn : cParticlesState {
    bool isThird = false;
    std::optional<cTSEffectCurve> curve;

    void TakeCurve()
    {
        cTSEffectCurve &written = reinterpret_cast<cTSEffectCurve &>(mDescription.mPivots);
        curve.emplace(std::move(written));
        written.~cTSEffectCurve();
        new (&mDescription.mPivots) std::vector<fxdesc::Color>;
        mDescription.mPivotVary = {0.0f, 0.0f, 0.0f};
    }
};
void Prepare(LastTurn &state, std::mt19937 &gen)
{
    state.mDescription.mFlags |= ParticleFlags::kShape;
    state.isThird = gen() % 2 != 0;
    state.mDescription.mRotateCount = state.isThird ? 2 : 1;
    std::vector<fxdesc::Color>().swap(state.mDescription.mPivots);
}
void List(Dump &dump, LastTurn &state)
{
    if (state.isThird) {
        state.TakeCurve();
        dump("the third curve", *state.curve);
    }
    pscript::List(dump, state.mDescription);
}
DIFF_TEST(ParticleCommand_RotateLimit, 0xbe4000)
{
    CommandCases<cParticleRotateCommand, LastTurn>(ctx, 0xbe4000, {"rotate", "", {{"axis", "v"}}}, {.seeds = 40});
}
DIFF_TEST(ParticleCommand_Source, 0xbe43e0)
{
    ParticleCases<cParticleSourceCommand>(
        ctx, 0xbe43e0,
        {"source", "", {{"point"},          {"square", "f"},   {"quad", "w"},     {"cube", "f"},         {"box", "v"},
                        {"circle", "f"},    {"sphere", "f"},   {"ellipse", "v"},  {"ellipsoid", "v"},    {"ring", "fu"},
                        {"torus", "vu"},    {"offset", "v"},   {"constrain", "x"}, {"constrainOffset", "v"}, {"scaleParticles"},
                        {"belowHeight", "f"}, {"aboveHeight", "f"}, {"heightRange", "ff"}, {"resetIncoming"}}},
        2500);
}
DIFF_TEST(ParticleCommand_Force, 0xbe31a0)
{
    ParticleCases<cParticleForceCommand>(ctx, 0xbe31a0,
                                         {"force", "",
                                          With(kScrew, {{"reset"},
                                                        {"gravity", "f"},
                                                        {"wind", "vf?"},
                                                        {"globalWind", "f"},
                                                        {"bomb", "fv?"},
                                                        {"drag", "f"},
                                                        {"attractor", "vfff*"},
                                                        {"presetAttractor", "fff*"},
                                                        {"terrainRepel", "fff?f?f?"}})},
                                         2500);
}
DIFF_TEST(ParticleCommand_Warp, 0xbe5050)
{
    ParticleCases<cParticleWarpCommand>(ctx, 0xbe5050,
                                        {"warp", "",
                                         With(kScrew, {{"wiggle", "fffu"},
                                                       {"wiggleDir", "fvv?"},
                                                       {"screenBloom", "ff"},
                                                       {"bloomAlpha", "ff"},
                                                       {"bloomSize", "ff"}})},
                                        2500);
}
