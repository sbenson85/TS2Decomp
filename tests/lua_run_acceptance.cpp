// The scripts of standalone/lua_run_scenario.h, which lua_run.exe runs without the game's image, given to the original's
// classes on the image's own copy of the Lua library, and to ours on the library we link (ts2lua50). Each side must write the lines
// the scenario lists; so lua_run's answer is the original's.
//
// Stood in for on both sides: what gz_lua5_fixture.h says, but not the Lua library: no function of the image's copy is sent to
// ours here. The scenario meets the library only through the classes, so each state stays with the library that made it.
#include "gz_lua5_fixture.h"

#include "../standalone/lua_run_scenario.h"

#include "gz/cGZLua5CommandGenerator.h"

namespace {

using namespace luafx;

DIFF_TEST(LuaRun_Scenario, 0xc76d30)
{
    World world(ctx, World::Library::Own);
    std::vector<std::string> lines[2];
    for (const Side side : {Side::Original, Side::Ours}) {
        const bool original = side == Side::Original;
        ctx.Mark(original ? "original" : "ours");
        world.Begin(side);
        const luarun::Result result = luarun::Run({OfSide<luarun::Factory>(0xc76d30, &cGZLua5::Create),
                                                   OfSide<luarun::Factory>(0xc76d90, &cGZLua5CommandGenerator::Create)});
        ctx.cases += luarun::Steps().size();
        if (result.failures) ctx.Fail("%s: %d failures", original ? "original" : "ours", result.failures);
        lines[!original] = result.lines;
        if (result.failures)
            for (const std::string &line : result.lines) std::printf("lua-run %s: %s\n", original ? "original" : "ours", line.c_str());
    }
    if (lines[0] != lines[1]) ctx.Fail("the two sides wrote different lines");
}

} // namespace
