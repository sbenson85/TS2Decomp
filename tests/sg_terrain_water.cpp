// Differential tests for nTSSG::cTerrain's water render parameters (lane 261112n, src/sg/cTerrainWater.h), row LT1c.
//
// TerrainWater_Read (0x3b7c40): the app option's directory list (0..5 paths, stood in: 0x1d0c60 fills the list through
// the game's allocator service), each path's existence (0x1c1242, a scripted bit per call) and every key's answer
// (0x9c679f GetString, a scripted (found, text) per call: answers 0, 1 and 0x100, whose al is 0) are stand-ins on both
// sides; the ini reader's constructor (0x9c5df3, each side its own), SetPath, ParseDouble and the destructors run for real. The curve's text
// parse 0xc0a86a and point setter 0xc0a77a (ours, verified) are stood in on both sides with logging fakes: the
// parse logs the text and its size and answers a scripted word (0, 1, 0x100, 0x201); the setter logs the points between
// the vector's first two words (all it reads). The log: the list's state when handed over, every path asked, every
// GetString (the ini's path and loaded byte, the section, the key and the value text so far, in call order), every
// curve call; then every destination word (the 13 statics 0x10da1b8..0x10da1e8, the three 0x100d138..0x100d140 and the
// flag 0x10da1b4), each set to a seeded sentinel before each side. Worlds: the full value list (numbers, NaN and infinity
// spellings, denormals, overflow, hex, leading spaces, trailing junk, empty), a small list that makes ranges zero and
// widths 0, -0, negative, NaN and integral (the rounding's one-less branch), every key found, none found; x87 precision
// alternating 24 / 53 bits.
//
// TerrainWater_LoadUnload (0x3b9360 / 0x3b9380): the flag 0, 1, 2 or 0xff before; Read stood in on both sides (logs the
// flag when called); the flag after and al compared.
#include "code_patch.h"
#include "difftest.h"
#include "sg_terrain_ini_fakes.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "game/game.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "sg/cTerrainWater.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace terrainwater_test {

using namespace svcfx;
using namespace terrainini_test; // the path list, PathExists and GetString stand-ins (tests/sg_terrain_ini_fakes.h)
using nTSSG::cTerrain;

enum : uint32_t { evParse = 0x5503, evSet, evRead, evDump };

// GetString answers, by call number (5 files of 10 + 1 keys fit in terrainini_test::kCalls).
uint32_t gParse[8]; // the curve parse's answers, by call
uint32_t gParseCall;

// 0xc0a86a (thiscall: curve, &text): reads the text's data, size and capacity; answers by call.
uint32_t __fastcall StandParse(void *curve, void *, cRZString *text)
{
    const uint32_t answer = gParse[gParseCall++ & 7];
    Ev(evParse), Ev(curve == &DepthCurve()), Ev(Hash(text->ToChar())),
        Ev(uint32_t(text->mString.size())), Ev(answer);
    return answer;
}
// 0xc0a77a (thiscall: curve, &points): reads the vector's first and last words (begin, end) and the points between.
uint32_t __fastcall StandSet(void *curve, void *, const uint32_t *points)
{
    Ev(evSet), Ev(curve == &DepthCurve());
    const auto *begin = reinterpret_cast<const uint32_t *>(uintptr_t(points[0]));
    const auto *end = reinterpret_cast<const uint32_t *>(uintptr_t(points[1]));
    Ev(uint32_t(end - begin));
    for (const uint32_t *p = begin; p < end; ++p) Ev(*p);
    return 0x5a5a5a01u; // ignored by the caller
}

// The destinations: the builder's statics and the flag.
const uint32_t kCells[] = {0x10da1b8, 0x10da1bc, 0x10da1c0, 0x10da1c4, 0x10da1c8, 0x10da1cc, 0x10da1d0,
                           0x10da1d4, 0x10da1d8, 0x10da1dc, 0x10da1e0, 0x10da1e4, 0x10da1e8, 0x100d138,
                           0x100d13c, 0x100d140, 0x10da1b4};
void Dump()
{
    Ev(evDump);
    for (uint32_t cell : kCells) Ev(*GameAddress<uint32_t>(cell));
}

const char *const kValues[] = {"1.5", "-0", "inf", "1e-40", "1e39", "abc", "", "0.1", "-2.5e-3", "3.4028235e38", "  7",
                               "1e-50", "nan", "12345678.9", "-1e-45", "0x10", "-inf", "0", "1", "2", "3", "0.5", "2.5",
                               "-1", "0.6", "-0.1", "8388608", "16777217", "1e10", "-nan", "4.9e", "1.2.3", "+5",
                               " -0.2x", "1.#INF", "0,(4,255)", "-0.02", "1.2", "0.4", "0.8", "0.49999997",
                               "0e999", "-0e400", "1e999", "-1e999", "1e-999"};
// ParseDouble has no NaN or infinity spelling: 0e999 is 0 times an infinite power (NaN), 1e999 is infinite.
const char *const kSmall[] = {"0", "-0", "1", "2", "nan", "-1", "0.5", "1.5", "inf", "-inf", "3", "0e999", "1e999",
                              "-1e999"};
const uint32_t kFound[] = {0, 1, 0x100, 1, 1};
const uint32_t kParse[] = {0, 1, 0x100, 0x201};

} // namespace terrainwater_test

using namespace terrainwater_test;

DIFF_TEST(TerrainWater_Read, 0x3b7c40)
{
    AllocatorScope allocator;
    Globals globals;
    for (uint32_t cell : kCells) globals.SetWord(cell, *GameAddress<uint32_t>(cell)); // restored after the test
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn paths(0x1d0c60, &appinit::GetAppOptionList, &StandPaths);
    shape::StandIn exists(0x1c1242, &cRZFile::PathExists, &StandExists);
    shape::StandIn get(0x9c679f, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &StandGet);
    shape::StandIn parse(0xc0a86a, &startupobj::ZeroedVector20::ParseFromString, &StandParse);
    shape::StandIn set(0xc0a77a, &startupobj::ZeroedVector20::SetPoints, &StandSet);

    auto readO = ctx.Original<void(__cdecl *)()>(0x3b7c40);

    for (uint32_t seed = 0; seed < 1600; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x3b7c40u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        gW = World{};
        gW.count = seed < 8 ? seed % 3 : draw(6); // the first seeds: no paths, one, two
        for (auto &p : gW.paths) p = kPaths[draw(5)];
        const uint32_t world = seed % 5;
        for (unsigned i = 0; i < kCalls; ++i) {
            gW.values[i] = world == 1 ? kSmall[draw(std::size(kSmall))] : kValues[draw(std::size(kValues))];
            gW.found[i] = world == 2 ? 1u : world == 3 ? (draw(2) ? 0u : 0x100u) : kFound[draw(5)];
        }
        for (auto &a : gParse) a = kParse[draw(4)];
        gW.exists = seed < 4 ? 0u : draw(4) ? uint32_t(gen()) : draw(2) ? 0xffffffffu : 0u;
        uint32_t sentinels[std::size(kCells)];
        for (auto &s : sentinels) s = gen();
        const difftest::X87Pc pc = seed & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53;

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            gEv.clear();
            gExistsCall = 0, gGetCall = 0, gParseCall = 0;
            for (size_t i = 0; i < std::size(kCells); ++i) *GameAddress<uint32_t>(kCells[i]) = sentinels[i];
            ctx.Mark(side ? "ours" : "original");
            {
                difftest::X87Precision precision(pc);
                if (side == 0) readO();
                else cTerrain::ReadWaterRenderParameters();
            }
            Dump();
            outcome[side] = gEv;
            gEv.clear();
        }
        if (!Same(ctx, outcome[0], outcome[1], "read", seed)) return;
    }
}

namespace terrainwater_test {
void __cdecl StandRead() { Ev(evRead), Ev(*GameAddress<uint8_t>(0x10da1b4)); }
} // namespace terrainwater_test

DIFF_TEST(TerrainWater_LoadUnload, 0x3b9360)
{
    Globals globals;
    globals.SetWord(0x10da1b4, *GameAddress<uint32_t>(0x10da1b4));
    shape::StandIn read(0x3b7c40, &cTerrain::ReadWaterRenderParameters, &StandRead);

    auto loadO = ctx.Original<bool(__cdecl *)()>(0x3b9360);
    auto unloadO = ctx.Original<bool(__cdecl *)()>(0x3b9380);

    static const uint8_t kFlags[] = {0, 1, 2, 0xff};
    for (uint32_t seed = 0; seed < 64; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x3b9360u);
        const uint8_t flag = kFlags[seed & 3];
        const uint32_t around = gen() & 0xffffff00u; // the bytes after the flag: untouched
        const uint32_t ops = gen();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            gEv.clear();
            *GameAddress<uint32_t>(0x10da1b4) = around | flag;
            ctx.Mark(side ? "ours" : "original");
            for (unsigned k = 0; k < 6; ++k) {
                const bool load = (ops >> k & 1) != 0;
                const bool result = side == 0 ? (load ? loadO() : unloadO())
                                              : (load ? cTerrain::LoadWaterRenderParameters()
                                                      : cTerrain::UnloadWaterRenderParameters());
                Ev(load), Ev(result), Ev(*GameAddress<uint32_t>(0x10da1b4));
                if (k == 2) *GameAddress<uint8_t>(0x10da1b4) = flag; // the flag as given again, mid-run
            }
            outcome[side] = gEv;
            gEv.clear();
        }
        if (!Same(ctx, outcome[0], outcome[1], "load / unload", seed)) return;
    }
}
