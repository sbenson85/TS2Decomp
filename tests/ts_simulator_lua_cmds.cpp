// Differential tests for the commands of the simulator scripts (src/ts/SimulatorLuaCommands.cpp). How the two sides run and what the fakes
// answer: ts_simulator_lua_objects.h.
//
// Narrowings: what is not run (each is also in the rows' notes, db/status/cTSSimulatorLuaCommands.jsonl): a script that no tree, no
// object or no node runs, where the original does not look whether there is one (it reads through null): GetRunningObjectId 0x567732,
// GetRunningOnObjectId 0x567772, RunTree 0x5701b9 and 0x5701c8, RunTreeWithGuid 0x5702c1 and 0x570317, MultiplyAdValues 0x56c911 and
// GetPrimitiveParameter 0x574242. Commands_OursOnly checks what ours does (DEVIATION(ub-fix)).
//
// Functions under test (0x56f980 gives them their names in Lua): SetScriptReturnValue 0x571ba0, GetStackObjectId 0x567d70,
// GetRunningObjectId 0x567720, GetRunningOnObjectId 0x567760, SetCacheable 0x570760, SetCacheableTemps 0x570790, RunTree 0x570140,
// RunTreeWithGuid 0x570240, MultiplyAdValues 0x56c880, KissingPointsUnlock 0x56c010, KissingPointsNumLeft 0x56beb0, SetLocal 0x574950,
// GetLocal 0x574190, SetTemp 0x5749d0, GetTemp 0x5742b0, SetTreeParameter 0x574a40, GetTreeParameter 0x574330, GetPrimitiveParameter
// 0x574220, ObjectError 0x56caa0 and ObjectAssert 0x56c9e0 with their AppendArguments 0xb641b0; and the cached service 0xb39160.
#include "ts_simulator_lua_objects.h"

#include "ts/SimulatorLuaCommands.h"

namespace {

using namespace lualot;

DIFF_TEST(SimulatorLua_Commands_Answer, 0x571ba0)
{
    World world(ctx);
    Compare(world, "answer", [&](World &w) {
        Lot lot(w);
        ScriptRunner scripts(lot);
        for (const char *script : {"log(SetScriptReturnValue(true))", "log(SetCacheable(true))", "SetScriptReturnValue(false)", "SetCacheable(nil)",
                                   "log(SetCacheableTemps(0, 7, 65539))", "SetCacheableTemps(1, 1)", "SetCacheableTemps(2, 8)", "SetCacheableTemps(-1, 2)",
                                   "SetCacheableTemps()"}) {
            scripts.Run(script);
            scripts.LogAnswer();
        }
        scripts.Run("log(GetStackObjectId(), GetRunningObjectId(), GetRunningOnObjectId())");
    });
    Compare(world, "a script no tree runs", [&](World &w) {
        Lot lot(w);
        lot.hasFrame = false;
        ScriptRunner scripts(lot);
        scripts.Run("log(GetStackObjectId())");
    });
}

DIFF_TEST(SimulatorLua_Commands_Trees, 0x570140)
{
    World world(ctx);
    Compare(world, "trees", [&](World &w) {
        Lot lot(w);
        lot.running = &lot.AddObject(20);
        lot.AddSelector(0x101);
        ScriptRunner scripts(lot);
        for (const bool answer : {true, false}) {
            lot.running->treeAnswer = answer;
            scripts.Run("log(RunTree('a tree'), RunTree('a tree', 70000), RunTree('a tree', -5, 1, 70002, -3, 4, 5, 6, 7, 8), RunTree('a tree', 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11))");
            scripts.Run("log(RunTreeWithGuid(257, 'another'), RunTreeWithGuid(257, 'another', 70000), RunTreeWithGuid(257, 'another', -5, 1, 70002, -3, 4, 5, 6, 7, 8))");
            scripts.Run("log(RunTreeWithGuid(257, 'another', 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11))");
        }
        scripts.Run("RunTreeWithGuid(1, 'another')");
        lot.running->treeAnswer = true;
        for (const uint32_t flags : {0x10000u, 0x20000u, 0xfffcffffu}) {
            lot.running->flags = flags;
            scripts.Run("log(RunTree('a tree', 1), RunTreeWithGuid(257, 'another', 1))");
        }
    });
}

DIFF_TEST(SimulatorLua_Commands_Rewards, 0x56c880)
{
    World world(ctx);
    Compare(world, "advertisements", [&](World &w) {
        for (const bool byPerson : {true, false}) {
            Lot lot(w);
            lot.running = byPerson ? lot.AddPerson(20).object : &lot.AddObject(20);
            ScriptRunner scripts(lot);
            scripts.Run("log(MultiplyAdValues(1.5)) log(MultiplyAdValues(0.1, 7), MultiplyAdValues(2, -3.9))");
            scripts.Run("MultiplyAdValues()");
            scripts.Run("MultiplyAdValues(1, 2, 3)");
            lot.isWeighing = false;
            scripts.Run("MultiplyAdValues(1)");
        }
    });
    Compare(world, "rewards", [&](World &w) {
        Lot lot(w);
        lot.rewardMasks = {1, 2, 5, 3};
        ScriptRunner scripts(lot);
        scripts.Run("log(KissingPointsNumLeft())"); // asks the framework for the service
        scripts.Run("log(KissingPointsUnlock(), KissingPointsNumLeft())");
        lot.rewardMasks.clear();
        scripts.Run("log(KissingPointsNumLeft())");
    });
    Compare(world, "no rewards", [&](World &w) {
        Lot lot(w);
        lot.hasRewards = false;
        ScriptRunner scripts(lot);
        scripts.Run("log(KissingPointsUnlock(), KissingPointsNumLeft())");
    });
}

DIFF_TEST(CachedTradeableRewardsService, 0xb39160)
{
    World world(ctx);
    constexpr CachedServiceGetterFn getter = &CachedServiceGetter<ts2_rva_10faf90, cTSTradeableRewardsService::kServiceId, cTSTradeableRewardsService::kIid>;
    Compare(world, "service", [&](World &w) {
        Lot lot(w);
        void **const cell = w.ctx.image.At<void *>(0x10faf90);
        for (const bool has : {false, true, false}) {
            lot.hasRewards = has;
            void *const service = OfSide<CachedServiceGetterFn>(0xb39160, getter)();
            Log("a service %d, kept %d", service != nullptr, *cell == service);
        }
    });
}

DIFF_TEST(SimulatorLua_Commands_Values, 0x574950)
{
    World world(ctx);
    Compare(world, "values", [&](World &w) {
        Lot lot(w);
        lot.running = &lot.AddObject(20);
        lot.running->temps = {{0, 5}, {7, -6}, {65539, 9}};
        lot.localCount = 3;
        lot.frame.locals = {1, -2, 3};
        lot.frame.arguments = {-1000, 2000};
        ScriptRunner scripts(lot);
        scripts.Run("log(GetLocal(0), GetLocal(65537), GetLocal(2)) log(SetLocal(0, 70000)) SetLocal(65538, -1)");
        scripts.Run("log(GetTemp(0), GetTemp(7), GetTemp(65539)) log(SetTemp(0, 70000)) SetTemp(65543, -1)");
        scripts.Run("log(GetTreeParameter(0), GetTreeParameter(65537)) log(SetTreeParameter(0, 70000)) SetTreeParameter(65537, -1)");
        for (const char *script : {"GetLocal(3)", "GetLocal(-1)", "SetLocal(3, 0)", "SetLocal(-1, 0)", "GetTemp(8)", "GetTemp(-1)", "SetTemp(8, 0)", "SetTemp(-1, 0)",
                                   "GetTreeParameter(2)", "GetTreeParameter(-1)", "SetTreeParameter(2, 0)", "SetTreeParameter(-1, 0)"})
            scripts.Run(script);
    });
    Compare(world, "a script nobody runs", [&](World &w) {
        Lot lot(w);
        lot.hasFrame = false;
        lot.localCount = 1;
        ScriptRunner scripts(lot);
        scripts.Run("log(GetLocal(0), GetTemp(0), GetTreeParameter(0), GetTreeParameter(99), GetTreeParameter(-1))");
        scripts.Run("log(SetLocal(0, 1), SetTemp(0, 1), SetTreeParameter(0, 1), SetTreeParameter(-1, 1))");
        for (const char *script : {"GetLocal(1)", "SetLocal(1, 0)", "GetTemp(8)", "SetTemp(8, 1)"}) scripts.Run(script);
    });
    Compare(world, "operands", [&](World &w) {
        Lot lot(w);
        lot.operands = {5, 0xfffa, 7};
        ScriptRunner scripts(lot);
        for (const uint8_t flags : {uint8_t(0xf7), uint8_t(0x08)}) {
            lot.param.mData[4] = flags;
            for (const char *script : {"log(GetPrimitiveParameter(0), GetPrimitiveParameter(1), GetPrimitiveParameter(65538))", "GetPrimitiveParameter(3)",
                                       "GetPrimitiveParameter(-1)"})
                scripts.Run(script);
        }
    });
}

DIFF_TEST(SimulatorLua_Commands_Errors, 0x56caa0)
{
    World world(ctx);
    Compare(world, "errors", [&](World &w) {
        Lot lot(w);
        ScriptRunner scripts(lot);
        for (const char *script : {"ObjectError()", "ObjectError('one')", "ObjectError('one', 2, nil, true, 'a text longer than a small string')",
                                   "log(ObjectAssert(true, 'one'))", "log(ObjectAssert(1))", "ObjectAssert(false, 'one', 2)", "ObjectAssert(nil)", "ObjectAssert()",
                                   "keep = tostring tostring = function(value) if value == 3 then return end return '<' .. keep(value) .. '>' end ObjectError(1, 3, 2)",
                                   "tostring = nil ObjectError(1)"})
            scripts.Run(script);
    });
    Compare(world, "the text", [&](World &) {
        using AppendFn = bool(__cdecl *)(lua_State *, cRZString &, int32_t);
        Interpreter lua;
        for (const int first : {1, 2, 3, 4}) {
            lua.main->PushNumber(1);
            lua.main->PushString("two");
            lua.main->PushBoolean(false);
            cRZString text("before: ");
            const bool answer = OfSide<AppendFn>(0xb641b0, &nTSSimulatorLua::nCommands::AppendArguments)(lua.L, text, first);
            Log("%d '%s' %s", answer, text.ToChar(), StackOf(lua.L).c_str());
            lua.main->SetTop(0);
        }
    });
}

DIFF_TEST(SimulatorLua_Commands_OursOnly, 0x570140)
{
    World world(ctx);
    ExpectOfOurs(world, "a script nobody runs",
                 {"log [0, 0, 0]", "log [false, false]", "code 1c", "code 9b"}, [&](World &w) {
                     Lot lot(w);
                     lot.hasFrame = lot.hasParam = false;
                     lot.AddSelector(0x101);
                     ScriptRunner scripts(lot);
                     scripts.Run("log(GetStackObjectId(), GetRunningObjectId(), GetRunningOnObjectId())");
                     scripts.Run("log(RunTree('a tree'), RunTreeWithGuid(257, 'another'))");
                     scripts.Run("MultiplyAdValues(1)");
                     scripts.Run("GetPrimitiveParameter(0)");
                 });
    ExpectOfOurs(world, "an object without a tree", {"object 20: run 'a tree' with 0 (0 0 0 0 0 0 0 0), 0 0 0, a tree of its own"}, [&](World &w) {
        Lot lot(w);
        lot.hasFrame = false;
        lot.running = &lot.AddObject(20);
        ScriptRunner scripts(lot);
        scripts.Run("RunTree('a tree')");
    });
}

} // namespace
