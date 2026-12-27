// Differential tests for nTSSG::cTerrain's cliff tunables (lane 261112o, src/sg/cTerrainCliff.h), row LT1d.
//
// The world is the terrain ini one of tests/sg_terrain_ini_fakes.h (shared with tests/sg_terrain_water.cpp): the app
// option's path list (0x1d0c60), each path's existence (0x1c1242) and each key's answer (0x9c679f GetString) are
// stand-ins on both sides, logging their arguments; the ini reader's constructor (0x9c5df3, each side its own), SetPath, ParseDouble, the
// destructors and the CRT's cosine run for real (the original side runs the image's _libm_sse2_cos_precise 0x8309c0,
// ours the toolchain's). After each side the cells 0x10da16c..0x10da180 (the flag 0x10da170, the two cosines, the
// scale, and the words either side of them) are dumped, each set to a seeded sentinel before.
//
// TerrainCliff_Read (0x3b4380): 0..5 paths, existence bits random / all / none, GetString answers 0, 1 and 0x100 (whose
// al is 0) in random mixes, every key found, none found; texts: angles, NaN- and infinity-making spellings (0e999,
// 1e999, -1e999), huge, tiny, junk, empty; x87 precision alternating 24 / 53 bits.
// TerrainCliff_Angles (0x3b4380): one existing path, both keys found: every quarter degree from -720 to 720 as the
// minimum (each against a random other quarter degree as the maximum, and against itself), the defaults (keys absent),
// the defaults' texts, then 40000 random float bit patterns (printed exactly) as either angle, at both precisions.
// TerrainCliff_LoadUnload (0x3b55b0 / 0x3b55d0): the flag 0x10da170 0, 1, 2 or 0xff before; Read stood in on both sides.
// TerrainCliff_LoadUnloadBoth (0x298050 / 0x298070): the flag 0x10d8dcc 0, 1, 2 or 0xff before; the cliff and water
// Load / Unload (0x3b55b0, 0x3b55d0, 0x3b9360, 0x3b9380) stood in on both sides, logging both flags.
#include "code_patch.h"
#include "difftest.h"
#include "sg_terrain_ini_fakes.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "sg/cTerrainCliff.h"
#include "sg/cTerrainWater.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace terraincliff_test {

using namespace svcfx;
using namespace terrainini_test;
using nTSSG::cTerrain;

enum : uint32_t { evDump = 0x5510, evStand };

// The destinations and their neighbours (0x10da16c and 0x10da180 are not the reader's: they show a stray store).
const uint32_t kCells[] = {0x10da16c, 0x10da170, 0x10da174, 0x10da178, 0x10da17c, 0x10da180};
void Dump()
{
    Ev(evDump);
    for (uint32_t cell : kCells) Ev(*GameAddress<uint32_t>(cell));
}

const char *const kValues[] = {"35", "55", "35.0", "55.0", "0", "-0", "90", "-90", "180", "45", "60", "30", "1.5",
                               "inf", "nan", "abc", "", "  7", "1e-40", "1e-50", "1e39", "3.4028235e38", "1e38",
                               "-1e38", "1e30", "12345678.9", "8388608", "16777217", "1e10", "-1e10", "0e999",
                               "-0e400", "1e999", "-1e999", "1e-999", "57.29578", "114.6", "-720", "720", "359.75",
                               "1.#INF", "0x10", "4.9e", "+5", " -0.2x", "36", "54", "55", "35"};

struct Patches {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::StandIn paths{0x1d0c60, &appinit::GetAppOptionList, &StandPaths};
    shape::StandIn exists{0x1c1242, &cRZFile::PathExists, &StandExists};
    shape::StandIn get{0x9c679f, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &StandGet};
};

// Both sides on the current world gW from the same sentinels; false (and the failure reported) when they differ.
bool RunBoth(difftest::Context &ctx, const uint32_t (&sentinels)[std::size(kCells)], difftest::X87Pc pc,
             const char *what, uint32_t seed)
{
    auto readO = ctx.Original<void(__cdecl *)()>(0x3b4380);
    Blob outcome[2];
    for (int side = 0; side < 2; ++side) {
        gEv.clear();
        gExistsCall = 0, gGetCall = 0;
        for (size_t i = 0; i < std::size(kCells); ++i) *GameAddress<uint32_t>(kCells[i]) = sentinels[i];
        ctx.Mark(side ? "ours" : "original");
        {
            difftest::X87Precision precision(pc);
            if (side == 0) readO();
            else cTerrain::ReadCliffTunables();
        }
        Dump();
        outcome[side] = gEv;
        gEv.clear();
    }
    return Same(ctx, outcome[0], outcome[1], what, seed);
}

} // namespace terraincliff_test

using namespace terraincliff_test;

DIFF_TEST(TerrainCliff_Read, 0x3b4380)
{
    AllocatorScope allocator;
    Globals globals;
    for (uint32_t cell : kCells) globals.SetWord(cell, *GameAddress<uint32_t>(cell)); // restored after the test
    Patches patches;

    for (uint32_t seed = 0; seed < 2400; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x3b4380u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        gW = World{};
        gW.count = seed < 8 ? seed % 3 : draw(6); // the first seeds: no paths, one, two
        for (auto &p : gW.paths) p = kPaths[draw(5)];
        const uint32_t world = seed % 4;
        static const uint32_t kFound[] = {0, 1, 0x100, 1};
        for (unsigned i = 0; i < kCalls; ++i) {
            gW.values[i] = kValues[draw(std::size(kValues))];
            gW.found[i] = world == 1 ? 1u : world == 2 ? (draw(2) ? 0u : 0x100u) : kFound[draw(4)];
        }
        gW.exists = seed < 4 ? 0u : draw(4) ? uint32_t(gen()) : draw(2) ? 0xffffffffu : 0u;
        uint32_t sentinels[std::size(kCells)];
        for (auto &s : sentinels) s = gen();
        const difftest::X87Pc pc = seed & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53;
        if (!RunBoth(ctx, sentinels, pc, "read", seed)) return;
    }
}

DIFF_TEST(TerrainCliff_Angles, 0x3b4380)
{
    AllocatorScope allocator;
    Globals globals;
    for (uint32_t cell : kCells) globals.SetWord(cell, *GameAddress<uint32_t>(cell));
    Patches patches;

    std::vector<std::string> quarters; // every quarter degree from -720 to 720
    for (int q = -2880; q <= 2880; ++q) {
        char text[32];
        std::snprintf(text, sizeof text, "%.2f", q / 4.0);
        quarters.push_back(text);
    }
    std::mt19937 gen(0x3b4380u);
    uint32_t seed = 0;
    // One existing path, both keys found with (min, max); or absent (null text).
    auto run = [&](const char *minText, const char *maxText) {
        gW = World{};
        gW.count = 1;
        gW.paths[0] = kPaths[0];
        gW.exists = 1;
        gW.found[0] = minText ? 1u : 0u;
        gW.values[0] = minText ? minText : "";
        gW.found[1] = maxText ? 1u : 0u;
        gW.values[1] = maxText ? maxText : "";
        uint32_t sentinels[std::size(kCells)];
        for (auto &s : sentinels) s = gen();
        const difftest::X87Pc pc = seed & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53;
        ++ctx.cases;
        return RunBoth(ctx, sentinels, pc, "angles", seed++);
    };
    // The defaults (35, 55) absent and spelled out, each alone.
    if (!run(nullptr, nullptr) || !run("35", "55") || !run(nullptr, "55") || !run("35", nullptr)) return;
    for (int pass = 0; pass < 2; ++pass) // pass 1 at the other precision (seed parity shifts)
        for (size_t i = 0; i < quarters.size(); ++i) {
            if (!run(quarters[i].c_str(), quarters[gen() % quarters.size()].c_str())) return;
            if (!run(quarters[i].c_str(), quarters[i].c_str())) return;
        }
    // Random float bit patterns, printed exactly (9 significant digits), as either angle; NaN and infinite patterns print
    // as texts ParseDouble does not read as numbers.
    for (int k = 0; k < 40000; ++k) {
        char a[48], b[48];
        float fa, fb;
        const uint32_t ba = gen(), bb = k & 1 ? gen() : gen() & 0x83ffffffu; // half of the maxima at moderate sizes
        std::memcpy(&fa, &ba, 4);
        std::memcpy(&fb, &bb, 4);
        std::snprintf(a, sizeof a, "%.9g", fa);
        std::snprintf(b, sizeof b, "%.9g", fb);
        if (!run(k % 3 ? a : quarters[gen() % quarters.size()].c_str(), b)) return;
    }
}

namespace terraincliff_test {
void __cdecl StandRead() { Ev(evStand), Ev(0x3b4380), Ev(*GameAddress<uint8_t>(0x10da170)); }
uint8_t __cdecl StandLoadCliff()
{
    return Ev(evStand), Ev(0x3b55b0), Ev(*GameAddress<uint8_t>(0x10d8dcc)), Ev(*GameAddress<uint8_t>(0x10da1b4)),
           uint8_t(1);
}
uint8_t __cdecl StandUnloadCliff()
{
    return Ev(evStand), Ev(0x3b55d0), Ev(*GameAddress<uint8_t>(0x10d8dcc)), Ev(*GameAddress<uint8_t>(0x10da1b4)),
           uint8_t(1);
}
uint8_t __cdecl StandLoadWater()
{
    return Ev(evStand), Ev(0x3b9360), Ev(*GameAddress<uint8_t>(0x10d8dcc)), Ev(*GameAddress<uint8_t>(0x10da170)),
           uint8_t(1);
}
uint8_t __cdecl StandUnloadWater()
{
    return Ev(evStand), Ev(0x3b9380), Ev(*GameAddress<uint8_t>(0x10d8dcc)), Ev(*GameAddress<uint8_t>(0x10da170)),
           uint8_t(1);
}

// Six random Load / Unload calls of a pair from a flag cell's state (the flag 0, 1, 2 or 0xff, random upper bytes; the
// flag set again mid-run), al and the cell's word after each.
template <class LoadO, class UnloadO, class LoadM, class UnloadM>
void Pair(difftest::Context &ctx, uint32_t cell, uint32_t base, LoadO loadO, UnloadO unloadO, LoadM loadM,
          UnloadM unloadM, const char *what)
{
    static const uint8_t kFlags[] = {0, 1, 2, 0xff};
    for (uint32_t seed = 0; seed < 64; ++seed) {
        std::mt19937 gen(seed * 7919u + base);
        const uint8_t flag = kFlags[seed & 3];
        const uint32_t around = gen() & 0xffffff00u; // the bytes after the flag: untouched
        const uint32_t ops = gen();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            gEv.clear();
            *GameAddress<uint32_t>(cell) = around | flag;
            ctx.Mark(side ? "ours" : "original");
            for (unsigned k = 0; k < 6; ++k) {
                const bool load = (ops >> k & 1) != 0;
                const bool result = side == 0 ? (load ? loadO() : unloadO()) : (load ? loadM() : unloadM());
                Ev(load), Ev(result), Ev(*GameAddress<uint32_t>(cell));
                if (k == 2) *GameAddress<uint8_t>(cell) = flag; // the flag as given again, mid-run
            }
            outcome[side] = gEv;
            gEv.clear();
        }
        if (!Same(ctx, outcome[0], outcome[1], what, seed)) return;
    }
}
} // namespace terraincliff_test

DIFF_TEST(TerrainCliff_LoadUnload, 0x3b55b0)
{
    Globals globals;
    globals.SetWord(0x10da170, *GameAddress<uint32_t>(0x10da170));
    shape::StandIn read(0x3b4380, &cTerrain::ReadCliffTunables, &StandRead);
    // 0x3b55d0 is covered here too.
    Pair(ctx, 0x10da170, 0x3b55b0u, ctx.Original<bool(__cdecl *)()>(0x3b55b0),
         ctx.Original<bool(__cdecl *)()>(0x3b55d0), &cTerrain::LoadCliffTunables, &cTerrain::UnloadCliffTunables,
         "cliff load / unload");
}

DIFF_TEST(TerrainCliff_LoadUnloadBoth, 0x298050)
{
    Globals globals;
    for (uint32_t cell : {0x10d8dccu, 0x10da170u, 0x10da1b4u}) globals.SetWord(cell, *GameAddress<uint32_t>(cell));
    shape::StandIn loadCliff(0x3b55b0, &cTerrain::LoadCliffTunables, &StandLoadCliff);
    shape::StandIn unloadCliff(0x3b55d0, &cTerrain::UnloadCliffTunables, &StandUnloadCliff);
    shape::StandIn loadWater(0x3b9360, &cTerrain::LoadWaterRenderParameters, &StandLoadWater);
    shape::StandIn unloadWater(0x3b9380, &cTerrain::UnloadWaterRenderParameters, &StandUnloadWater);
    // 0x298070 is covered here too.
    Pair(ctx, 0x10d8dcc, 0x298050u, ctx.Original<bool(__cdecl *)()>(0x298050),
         ctx.Original<bool(__cdecl *)()>(0x298070), &cTerrain::LoadTunables, &cTerrain::UnloadTunables,
         "tunables load / unload");
}
