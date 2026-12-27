// Differential tests for cGZLua5CommandGenerator (src/gz/cGZLua5CommandGenerator.cpp): its factory, layout, interfaces and
// deleting destructor; connecting it to an interpreter and a command server; registering and removing commands; and calling
// them from scripts. How the two sides run: gz_lua5_fixture.h; each side's generator works in that side's interpreter.
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/cGZLua5CommandGenerator.jsonl):
// - 0xc7aae0 (the constructor): the addresses in a new object are compared as what they are: its own tables (stored at 0xc7aae9,
//   0xc7aaf2 and 0xc7aaf9) as the pair, a heap block as "a block";
// - 0xc7ad20 (RegisterCommand) and 0xc7b010 (UnregisterCommand): not run before Init: both use the thread (0xc7af29, 0xc7b173)
//   without a test;
// - 0xc7b5f0 (CallCommand): no string argument with a zero in it: the original measures it (0xc7b740) as we do.
//
// Functions under test:
//   0xc76d90 Create, 0xc7aae0 cGZLua5CommandGenerator, 0xc7ac20 ~cGZLua5CommandGenerator, 0xc7ad20 RegisterCommand,
//   0xc7b010 UnregisterCommand, 0xc7b210 Init, 0xc7b3c0 QueryInterface, 0xc7b430 Shutdown, 0xc7b5f0 CallCommand,
//   0xd1817b cGZCommandParameterSet, 0xd181c2 ~cGZCommandParameterSet, the adjustors 0xc7b415 and 0xc7b41d of
//   QueryInterface (ours through the two faces: Factory), and the library code in them: 0xc7a6f0, 0xc7a7c0, 0xc7a970, 0xc7aa50, 0x77c58c.
#include "ts_lua_fixture.h"

#include "gz/cGZLua5CommandGenerator.h"

#include <map>

namespace {

using namespace luasim;

const vtpair::Entry kGeneratorPairs[] = {
    {"cGZLua5CommandGenerator+0", cGZLua5CommandGenerator::kOriginalVTable, &cGZLua5CommandGenerator::OwnVTable},
    {"cGZLua5CommandGenerator+8", cGZLua5CommandGenerator::kOriginalGeneratorVTable, &cGZLua5CommandGenerator::OwnGeneratorVTable},
    {"cGZLua5CommandGenerator+0xc", cGZLua5CommandGenerator::kOriginalLuaVTable, &cGZLua5CommandGenerator::OwnLuaVTable},
};
REGISTER_VT_PAIRS(kGeneratorPairs);

constexpr uint32_t kIidUnknown = 1;

const Factory Create() { return OfSide<Factory>(0xc76d90, &cGZLua5CommandGenerator::Create); }

// A command server that logs, and answers a command as `Answer` says.
struct CommandServer : cIGZCommandServer {
    int count = 1;
    bool adds = true;
    bool removes = true;
    cIGZCommandGenerator *known = nullptr;
    int32_t answer = 0;
    std::map<uint32_t, cRZVariant> results;
    bool losesResults = false; // the result set then finds nothing under the keys it lists

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { Log("server.AddRef"); return uint32_t(++count); }
    uint32_t Release() override { Log("server.Release"); return uint32_t(--count); }
    void UnidentifiedSlot3() override { Log("server slot 3"); }
    void UnidentifiedSlot4() override { Log("server slot 4"); }
    void UnidentifiedSlot5() override { Log("server slot 5"); }
    void UnidentifiedSlot6() override { Log("server slot 6"); }
    void UnidentifiedSlot7() override { Log("server slot 7"); }
    void UnidentifiedSlot8() override { Log("server slot 8"); }
    void UnidentifiedSlot9() override { Log("server slot 9"); }
    void UnidentifiedSlot10() override { Log("server slot 10"); }
    void UnidentifiedSlot11() override { Log("server slot 11"); }
    void UnidentifiedSlot12() override { Log("server slot 12"); }
    void UnidentifiedSlot13() override { Log("server slot 13"); }
    void UnidentifiedSlot14() override { Log("server slot 14"); }
    bool AddCommandGenerator(cIGZCommandGenerator *generator) override
    {
        Log("server.AddCommandGenerator(%s)", generator == known ? "it" : "another");
        return adds;
    }
    bool RemoveCommandGenerator(cIGZCommandGenerator *generator) override
    {
        Log("server.RemoveCommandGenerator(%s)", generator == known ? "it" : "another");
        return removes;
    }
    void UnidentifiedSlot17() override { Log("server slot 17"); }
    void UnidentifiedSlot18() override { Log("server slot 18"); }
    void UnidentifiedSlot19() override { Log("server slot 19"); }
    int32_t ExecuteCommand(uint32_t id, cIGZCommandParameterSet *arguments, cIGZCommandParameterSet *out) override
    {
        const uint32_t given = arguments->GetParameterCount();
        Log("server.ExecuteCommand(%x, %u arguments, %u results)", id, given, out->GetParameterCount());
        for (uint32_t i = 0; i < given; ++i) {
            cRZVariant *const value = arguments->FindParameter(i);
            const uint32_t type = value ? value->GetType() : 0;
            if (type == cRZVariant::kTypeBool)
                Log("  bool %u", value->ValBool());
            else if (type == cRZVariant::kTypeFloat64)
                Log("  number %.17g", value->ValFloat64());
            else if (type == cRZVariant::kTypeRZCharArray)
                Log("  text '%.*s'", int(value->GetCount()), static_cast<const char *>(static_cast<const void *>(value->GetRZCharArray())));
            else
                Log("  type %x", type);
        }
        for (auto &[key, value] : results) out->SetParameter(key, &value);
        if (losesResults) FindNothing(out);
        return answer;
    }

    // Gives the set a copy of its own table that finds no parameter; Restore puts the table back.
    static cRZVariant *__fastcall FindNone(void *, void *, uint32_t key) { Log("results.FindParameter(%x)", key); return nullptr; }
    void FindNothing(cIGZCommandParameterSet *set)
    {
        void *const object = set;
        patched = static_cast<void ***>(object);
        table = *patched;
        std::copy(table, table + 16, copy);
        copy[6] = shape::CodeOf(&FindNone);
        *patched = copy;
    }
    void Restore()
    {
        if (patched) *patched = table;
        patched = nullptr;
    }
    void ***patched = nullptr;
    void **table = nullptr;
    void *copy[16] = {};
};

// A generator of the running side, connected to an interpreter of the running side.
struct Generator {
    Generator()
    {
        void *out = nullptr;
        Create()(cIGZLua5CommandGenerator::kIid, &out);
        lua = static_cast<cIGZLua5CommandGenerator *>(out);
        commands = lua->GetCommandGenerator();
        server.known = commands;
    }
    ~Generator()
    {
        server.Restore();
        if (lua) Log("last %u", lua->Release());
        Log("server's count %d", server.count);
    }
    Generator(const Generator &) = delete;
    Generator &operator=(const Generator &) = delete;

    bool Connect(cIGZLua5 *interpreter, const char *table)
    {
        const bool done = lua->Init(&server, interpreter, cRZString(table));
        Log("Init('%s') %d", table, done);
        return done;
    }
    void Register(uint32_t id, const char *name, const char *description = "")
    {
        Log("RegisterCommand(%x, %s) %d", id, name, commands->RegisterCommand(id, cRZString(name), cRZString(description)));
    }
    void Unregister(uint32_t id) { Log("UnregisterCommand(%x) %d", id, commands->UnregisterCommand(id, 0xdead, 0xbeef)); }

    CommandServer server;
    cIGZLua5CommandGenerator *lua = nullptr;
    cIGZCommandGenerator *commands = nullptr;
};

DIFF_TEST(GZLua5CommandGenerator_Factory, 0xc76d90)
{
    World world(ctx);
    Compare(world, "factory", [&](World &) {
        for (const uint32_t iid : {cIGZCommandGenerator::kIid, cIGZLua5CommandGenerator::kIid, kIidUnknown, 0u, 0x12345678u,
                                   cGZLua5CommandGenerator::kClsid}) {
            void *out = &gKeep;
            const bool found = Create()(iid, &out);
            Log("for %x: %d, %s", iid, found, !out ? "null" : out == &gKeep ? "untouched" : "an object");
            if (!found) continue; // (the object is gone: the blocks left over are compared)
            auto *const face = static_cast<cIGZUnknown *>(out);
            LogInterfaces(face, {cIGZCommandGenerator::kIid, cIGZLua5CommandGenerator::kIid, kIidUnknown, 0u, 0x12345678u});
            LogCountsOf(face);
            Log("last %u", face->Release());
        }
    });
}

DIFF_TEST(GZLua5CommandGenerator_NewObject, 0xc7aae0)
{
    World world(ctx);
    Compare(world, "new object", [&](World &) {
        void *out = nullptr;
        Create()(kIidUnknown, &out);
        LogWords(out, sizeof(cGZLua5CommandGenerator),
                 {cGZLua5CommandGenerator::kOriginalVTable, cGZLua5CommandGenerator::kOriginalGeneratorVTable,
                  cGZLua5CommandGenerator::kOriginalLuaVTable, cRZString::kVTable});
        // The commands: 500 entries with no id and no text.
        const char *range[3];
        std::memcpy(range, static_cast<char *>(out) + 0x14, sizeof range);
        Log("%d commands, room for %d", int(range[1] - range[0]) / 0x44, int(range[2] - range[0]) / 0x44);
        for (const char *command = range[0]; command < range[1]; command += 0x44) {
            uint32_t id;
            std::memcpy(&id, command, 4);
            const auto *const name = reinterpret_cast<const cIGZString *>(command + 4);
            const auto *const description = reinterpret_cast<const cIGZString *>(command + 0x24);
            Log("%x '%s' '%s'", id, name->ToChar(), description->ToChar());
        }
        void *found = nullptr;
        static_cast<cIGZUnknown *>(out)->QueryInterface(cIGZCommandGenerator::kIid, &found);
        auto *const generator = static_cast<cIGZCommandGenerator *>(found);
        Log("its own Init %d", generator->Init());
        generator->Release();
        static_cast<cIGZUnknown *>(out)->Release();
    });
}

DIFF_TEST(GZLua5CommandGenerator_DeletingDestructor, 0xc7ac20)
{
    World world(ctx);
    shape::DeleteRecorder deletes;
    for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
        for (const bool connected : {false, true}) {
            Compare(world, connected ? "connected generator" : "new generator", [&](World &) {
                Interpreter lua(0x3e);
                Generator generator;
                if (connected) {
                    generator.Connect(lua.lua5, "commands");
                    generator.Register(7, "a command with a name longer than a small string", "described by a text longer than that too");
                    generator.Register(8, "short");
                }
                char *const block = reinterpret_cast<char *>(generator.lua) - 0xc;
                generator.lua = nullptr;
                DeleteThrough(block, 3, flags, deletes, block, sizeof(cGZLua5CommandGenerator));
            });
        }
    }
}

DIFF_TEST(GZLua5CommandGenerator_Init, 0xc7b210)
{
    World world(ctx);
    Compare(world, "refused", [&](World &) {
        Interpreter lua;
        Generator generator;
        const cRZString name("commands"), empty;
        Log("no name %d", generator.lua->Init(&generator.server, lua.lua5, empty));
        Log("no interpreter %d", generator.lua->Init(&generator.server, nullptr, name));
        Log("no server %d", generator.lua->Init(nullptr, lua.lua5, name));
        generator.server.adds = false;
        generator.Connect(lua.lua5, "commands");
        lua.Run("log(type(commands))");
        Log("Shutdown %d", generator.commands->Shutdown()); // of one that was never connected
    });
    Compare(world, "tables", [&](World &) {
        Interpreter lua;
        lua.Run("mine = {kept = 5} text = 'text' number = 3 truth = false");
        Generator generator;
        for (const char *table : {"commands", "commands", "mine", "text", "number", "truth", "log"}) {
            generator.Connect(lua.lua5, table);
            lua.Stack(table);
            generator.Register(1, "one");
        }
        lua.Run("log(type(commands), type(mine), mine.kept, type(mine.one), text, number, truth)");
    });
    Compare(world, "connected again", [&](World &) {
        Interpreter first, second;
        Generator generator;
        generator.Connect(first.lua5, "commands");
        generator.Register(1, "one");
        generator.Register(2, "two");
        first.Run("log(commands.two())");
        // Another interpreter: the first one's functions are no longer answered, and the ids are free again.
        generator.Connect(second.lua5, "a table with a name longer than a small string");
        first.Run("log(commands.two())");
        generator.Register(2, "another");
        first.Run("log(commands.one())");
        second.Run("log(_G['a table with a name longer than a small string'].another())");
        for (const bool removes : {false, true}) {
            generator.server.removes = removes;
            Log("Shutdown %d", generator.commands->Shutdown());
            second.Run("log(_G['a table with a name longer than a small string'].another())");
        }
    });
}

DIFF_TEST(GZLua5CommandGenerator_Register, 0xc7ad20)
{
    World world(ctx);
    Compare(world, "registering", [&](World &) {
        Interpreter lua;
        Generator generator;
        generator.Connect(lua.lua5, "commands");
        // More than the entries made at a time (20), then ids that are known.
        for (uint32_t i = 0; i < 45; ++i) generator.Register(0x1000 + i * 7, ("command" + std::to_string(i)).c_str(), "described");
        generator.Register(0x1000, "command0");
        generator.Register(0x1000, "COMMAND0");
        generator.Register(0x1000, "other");
        generator.Register(0, "zero");
        generator.Register(0xffffffff, "minus one");
        lua.Stack("stack");
        lua.Run("log(commands.command0(), commands.command19(), commands.command20(), commands.command44(), commands.zero())");
        lua.Run("log(commands['minus one'](), commands.other, commands.COMMAND0)");
        // One name for two ids: the last wins.
        generator.Register(0x2000, "command1");
        lua.Run("commands.command1()");
    });
    Compare(world, "removing", [&](World &) {
        Interpreter lua;
        Generator generator;
        generator.Connect(lua.lua5, "commands");
        for (uint32_t i = 0; i < 6; ++i) generator.Register(i, ("command" + std::to_string(i)).c_str());
        lua.Run("old2 = commands.command2 old4 = commands.command4");
        generator.Unregister(2);
        generator.Unregister(4);
        generator.Unregister(4);
        generator.Unregister(77);
        lua.Stack("stack");
        lua.Run("log(commands.command2, commands.command4, type(commands.command5))");
        lua.Run("old2() old4()"); // still answered, with the ids they had
        // The entries are used again, the last freed first.
        generator.Register(50, "fifty");
        generator.Register(51, "fifty-one");
        generator.Register(52, "fifty-two");
        lua.Run("old2() old4() commands.fifty() commands['fifty-one']() commands['fifty-two']()");
        generator.Register(2, "command2");
        lua.Run("commands.command2()");
    });
    Compare(world, "without the table", [&](World &) {
        Interpreter lua;
        Generator generator;
        generator.Connect(lua.lua5, "commands");
        generator.Register(1, "one");
        for (const char *spoiled : {"kept = commands commands = nil", "commands = 'text'"}) {
            lua.Run(spoiled);
            generator.Register(2, "two");
            generator.Register(2, "two");
            generator.Unregister(2);
            generator.Unregister(1);
            generator.Register(1, "one");
            lua.Stack("stack");
        }
        lua.Run("commands = kept log(type(commands.one), commands.two)");
    });
}

DIFF_TEST(GZLua5CommandGenerator_Call, 0xc7b5f0)
{
    World world(ctx);
    Compare(world, "arguments", [&](World &) {
        Interpreter lua;
        Generator generator;
        generator.Connect(lua.lua5, "commands");
        generator.Register(0x10, "run");
        lua.Run("log(commands.run())");
        lua.Run("log(commands.run(1, true, false, 'text', nil, {}, log, 2.5, -7e300, 'a text that is longer than a small string', ''))");
        lua.Run("log(commands.run(1))"); // the arguments of the call before are gone
        for (const int32_t answer : {1, -1, 0x7fffffff, int32_t(0x80000000)}) {
            generator.server.answer = answer;
            lua.Run("log(commands.run())");
        }
    });
    Compare(world, "results", [&](World &) {
        Interpreter lua;
        Generator generator;
        generator.Connect(lua.lua5, "commands");
        generator.Register(0x10, "run");
        const cRZString text("a text"), longText("another text, longer than a small string");
        const uint8_t bytes[3] = {1, 2, 3};
        auto &results = generator.server.results;
        cRZVariant values[20];
        values[1].SetValBool(1);
        values[2].SetValUint8(200);
        values[3].SetValSint8(-3);
        values[4].SetValUint16(0xfffe);
        values[5].SetValSint16(-5);
        values[6].SetValUint32(0xfffffffd);
        values[7].SetValSint32(-7);
        values[8].SetValUint64(8);
        values[9].SetValSint64(-9);
        values[10].SetValFloat32(10.5f);
        values[11].SetValFloat64(11.25);
        values[12].SetValChar('c');
        values[13].SetValRZUnicodeChar(0x263a);
        values[14].SetValRZChar('z');
        values[15].SetValVoidPtr(reinterpret_cast<void *>(uintptr_t(0x1234)));
        values[16].SetValString(text);
        values[17].SetValString(longText);
        values[18].SetUint8Array(bytes, 3);
        values[19].SetValBool(0);
        for (uint32_t i = 0; i < 20; ++i) results.emplace(i * 3, values[i]);
        lua.Run("log(commands.run())");
        results.clear();
        results.emplace(uint32_t(cGZLua5CommandGenerator::kUnreturnedResult - 1), values[6]);
        results.emplace(uint32_t(cGZLua5CommandGenerator::kUnreturnedResult), values[7]);
        results.emplace(uint32_t(cGZLua5CommandGenerator::kUnreturnedResult + 1), values[8]);
        lua.Run("log(commands.run())");
        results.clear();
        lua.Run("log(commands.run())"); // the results of the call before are gone
        results.emplace(3u, values[6]);
        results.emplace(4u, values[7]);
        generator.server.losesResults = true;
        lua.Run("log(commands.run())");
        generator.server.Restore();
    });
    Compare(world, "refused calls", [&](World &) {
        Interpreter lua;
        Generator generator;
        generator.Connect(lua.lua5, "commands");
        generator.Register(0x10, "run");
        generator.Register(0x11, "walk");
        void *const whole = reinterpret_cast<char *>(generator.lua) - 0xc;
        const lua_CFunction call = OfSide<lua_CFunction>(0xc7b5f0, &cGZLua5CommandGenerator::CallCommand);
        const auto run = [&](const char *what, double index, void *object, void *thread) {
            lua.main->PushNumber(index);
            lua.main->PushLightUserData(object);
            lua.main->PushLightUserData(thread);
            lua.main->PushCClosure(call, 3);
            Log("%s: %d", what, lua.main->PCall(0, 1, 0, true));
            lua.Stack("answers");
            lua.main->SetTop(0);
        };
        run("the first", 0, whole, lua.main);
        run("the second", 1.9, whole, lua.main);
        run("one not registered", 19, whole, lua.main);
        run("past the end", 20, whole, lua.main);
        run("before the start", -1, whole, lua.main);
        run("no generator", 0, nullptr, lua.main);
        run("no thread", 0, whole, nullptr);
        run("another thread", 0, whole, &gKeep);
        Log("Shutdown %d", generator.commands->Shutdown());
        run("no server", 0, whole, lua.main);
    });
}

DIFF_TEST(GZCommandParameterSet_Construct, 0xd1817b)
{
    World world(ctx);
    Compare(world, "new parameter set", [&](World &) {
        alignas(8) char bytes[sizeof(cGZCommandParameterSet) + 4];
        std::memset(bytes, 0xc5, sizeof bytes);
        void *made = nullptr;
        if (gSide == Side::Original)
            made = reinterpret_cast<void *(__thiscall *)(void *)>(GameAddress<void>(0xd1817b))(bytes);
        else
            made = ::new (static_cast<void *>(bytes)) cGZCommandParameterSet;
        Log("answers it %d", made == bytes);
        LogWords(bytes, sizeof bytes, {cGZCommandParameterSet::kVTable, cRZVariant::kVTable});
        auto *const set = reinterpret_cast<cIGZCommandParameterSet *>(bytes);
        Log("%u parameters, first %d", set->GetParameterCount(), set->GetFirstParameterIndex());
        if (gSide == Side::Original)
            reinterpret_cast<void(__thiscall *)(void *)>(GameAddress<void>(0xd181c2))(bytes);
        else
            static_cast<cGZCommandParameterSet *>(set)->cGZCommandParameterSet::~cGZCommandParameterSet();
    });
}

} // namespace
