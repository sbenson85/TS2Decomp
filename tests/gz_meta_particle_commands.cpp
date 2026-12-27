// Differential tests of the commands of the `metaParticles` block (src/gz/MetaParticleCommands.cpp) against the originals, on
// lines of script (tests/particle_script.h). The blocks themselves are in tests/gz_particle_commands.cpp.
#include "particle_script.h"
#include "gz_particle_commands.h" // EnumTableFill

using namespace pscript;

namespace {

template <class C> void MetaCases(difftest::Context &ctx, uint32_t rva, const Grammar &grammar, uint32_t seeds = 400, void (*amend)(Line &) = nullptr)
{
    const ptest::EnumTableFill align(ctx, 0x10fd204, 0x10);
    CommandCases<C, cMetaParticlesState>(ctx, rva, grammar, {.seeds = seeds, .amend = amend});
}

const std::vector<Switch> kCurve = {{"sin", "fff?f?"}, {"vary", "u"}};

} // namespace

// Four commands' bodies are the particles block's (0xbe2ed0, 0xbe2c70, 0xbe43c0, 0xbe3ab0).
DIFF_TEST(MetaParticleCommand_Shared, 0xbe2ed0)
{
    MetaCases<cMetaParticleColorCommand>(ctx, 0xbe2ed0, {"color", "cc*", {{"vary", "c"}}}, 100);
    MetaCases<cMetaParticleAlphaCommand>(ctx, 0xbe2c70, {"alpha", "f*", kCurve}, 100);
    MetaCases<cMetaParticleSizeCommand>(ctx, 0xbe43c0, {"size", "f*", kCurve}, 100);
    MetaCases<cMetaParticleLifeCommand>(ctx, 0xbe3ab0, {"life", "ff?", {{"preroll", "f"}}}, 100);
}
DIFF_TEST(MetaParticleCommand_Aspect, 0xbed5c0) { MetaCases<cMetaParticleAspectCommand>(ctx, 0xbed5c0, {"aspect", "f*", kCurve}, 100); }
DIFF_TEST(MetaParticleCommand_TerrainRepel, 0xbef7a0)
{
    MetaCases<cMetaParticleTerrainRepelCommand>(ctx, 0xbef7a0,
                                                {"terrainRepel", "ff", {{"scout", "f"}, {"vertical", "f"}, {"killHeight", "f"}}}, 100);
}
DIFF_TEST(MetaParticleCommand_Emit, 0xbedd30)
{
    MetaCases<cMetaParticleEmitCommand>(ctx, 0xbedd30, {"emit", "", {{"speed", "ff?"}, {"dir", "vd?"}, {"base"}}});
}
DIFF_TEST(MetaParticleCommand_Effect, 0xbed9a0) { MetaCases<cMetaParticleEffectBaseCommand>(ctx, 0xbed9a0, {"effect", "x"}, 40); }
DIFF_TEST(MetaParticleCommand_Rates, 0xbeebe0)
{
    std::vector<Switch> often = {{"loop", "fn?"}, {"single", "f?"}, {"sustain"},      {"sizeScale"},
                                 {"areaScale"},   {"volumeScale"},  {"delay", "ff?"}, {"trigger", "ff?"}};
    MetaCases<cMetaParticleInjectCommand>(ctx, 0xbee7a0, {"inject", "f", often}, 600);
    often.push_back({"sin", "fff?f?"});
    MetaCases<cMetaParticleRateCommand>(ctx, 0xbeebe0, {"rate", "f*", often}, 800);
    MetaCases<cMetaParticleMaintainCommand>(ctx, 0xbee800, {"maintain", "f", {{"delay", "ff?"}}}, 100);
}
DIFF_TEST(MetaParticleCommand_Rotate, 0xbeec20)
{
    MetaCases<cMetaParticleRotateCommand>(ctx, 0xbeec20, {"rotate", "f*", {{"sin", "fff?f?"}, {"vary", "u"}, {"offset", "f"}}});
}
DIFF_TEST(MetaParticleCommand_Alignment, 0xbed480)
{
    MetaCases<cMetaParticleAlignmentCommand>(ctx, 0xbed480, {"align", "e", {{"damp", "f"}, {"bank", "ff"}, {"windBank", "ff"}}});
}
DIFF_TEST(MetaParticleCommand_Attractor, 0xbed5e0)
{
    MetaCases<cMetaParticleAttractorCommand>(
        ctx, 0xbed5e0,
        {"attractor", "fff*", {{"local", "v"}, {"point", "v"}, {"line", "vv"}, {"plane", "vvv"}, {"sphere", "vf"}, {"death", "f?"}}}, 600);
}
// With a name a collider, without one the terrain: the two take different switches.
DIFF_TEST(MetaParticleCommand_Collision, 0xbed6c0)
{
    MetaCases<cMetaParticleCollisionCommand>(ctx, 0xbed6c0,
                                             {"collide",
                                              "x",
                                              {{"bounce", "ff?"},
                                               {"slide", "f"},
                                               {"absorb", "f"},
                                               {"radius", "f"},
                                               {"death", "f"},
                                               {"collideEffect", "x"},
                                               {"deathEffect", "x"},
                                               {"debug"},
                                               {"basis", "vvv"},
                                               {"rect", "vfff*"},
                                               {"reset"}}},
                                             600);
    MetaCases<cMetaParticleCollisionCommand>(ctx, 0xbed6c0,
                                             {"collide",
                                              "",
                                              {{"bounce", "f"},
                                               {"pinToTerrain"},
                                               {"sticky"},
                                               {"killOutsideTerrain"},
                                               {"death", "u"},
                                               {"deathByWater", "u"},
                                               {"limitHeight", "f"}}},
                                             300);
}
DIFF_TEST(MetaParticleCommand_TerrainCollide, 0xbef5f0)
{
    MetaCases<cMetaParticleTerrainCollideCommand>(ctx, 0xbef5f0,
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
DIFF_TEST(MetaParticleCommand_RandomWalk, 0xbee8e0)
{
    // 0xbee8e0 narrowed: -preferDir comes with a -mix, whose word it reads (0xbeeba0): without one, both sides would read through
    // a null pointer.
    const auto amend = [](Line &line) {
        if (line.Has("preferDir") && !line.Has("mix")) line.text += " -mix 0.5";
    };
    MetaCases<cMetaParticleRandomWalkCommand>(
        ctx, 0xbee8e0,
        {"randomWalk", "", {{"sync"}, {"random"}, {"delay", "ff?"}, {"strength", "ff?"}, {"turn", "uu?"}, {"mix", "u"}, {"wait"}, {"preferDir"}}},
        1000, amend);
}
DIFF_TEST(MetaParticleCommand_Warp, 0xbef7d0)
{
    MetaCases<cMetaParticleWarpCommand>(
        ctx, 0xbef7d0,
        {"warp", "", {{"screw", "f"}, {"wiggle", "fffu"}, {"wiggleDir", "fvv?"}, {"bloomAlpha", "ff"}, {"bloomSize", "ff"}}}, 800);
}
DIFF_TEST(MetaParticleCommand_Source, 0xbeecc0)
{
    MetaCases<cMetaParticleSourceCommand>(ctx, 0xbeecc0,
                                          {"source",
                                           "",
                                           {{"point"},
                                            {"square", "f"},
                                            {"quad", "w"},
                                            {"cube", "f"},
                                            {"box", "v"},
                                            {"circle", "f"},
                                            {"sphere", "f"},
                                            {"ellipse", "v"},
                                            {"ellipsoid", "v"},
                                            {"ring", "fu"},
                                            {"torus", "vu"},
                                            {"terrain", "f?f?"},
                                            {"terrainWindySide", "f?f?"},
                                            {"offset", "v"},
                                            {"scaleParticles"},
                                            {"pinToTerrain"},
                                            {"pinToWater"},
                                            {"terrainOnly"},
                                            {"waterOnly"},
                                            {"belowHeight", "f"},
                                            {"aboveHeight", "f"},
                                            {"heightRange", "ff"},
                                            {"killOutsideTerrain"},
                                            {"resetIncoming"}}},
                                          3000);
}
DIFF_TEST(MetaParticleCommand_Force, 0xbedd80)
{
    MetaCases<cMetaParticleForceCommand>(ctx, 0xbedd80,
                                         {"force",
                                          "",
                                          {{"reset"},
                                           {"gravity", "f"},
                                           {"wind", "vf?"},
                                           {"globalWind", "f"},
                                           {"bomb", "fv?"},
                                           {"drag", "f"},
                                           {"attractor", "vfff*"},
                                           {"tractorRel", "vdf?"},
                                           {"tractor", "vdf?"},
                                           {"tractorResetSpeed", "f"},
                                           {"tractorTimeScale", "f"},
                                           {"path"},
                                           {"terrainRepel", "fff?f?f?"}}},
                                         3000);
}
