#pragma once
// What lua_run does, and tests/lua_run_acceptance.cpp does with the original's classes: an interpreter (cGZLua5) with every
// library open runs scripts that call each other, the library, C functions and commands (cGZLua5CommandGenerator). Everything goes
// through the interfaces, so the same code drives either set of classes; a C function finds its thread's object in the word
// the library keeps in front of a state (nGZLua5::UserState). Each step has the lines it must write.
#include "gz/cGZCommandParameterSet.h"
#include "gz/cGZLua5Internals.h"
#include "gz/cIGZCommandGenerator.h"
#include "gz/cIGZLua5.h"
#include "gz/cIGZLua5CommandGenerator.h"
#include "gz/cIGZLua5Thread.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace luarun {

// How the classes under test are made: the COM director's factories.
using Factory = bool(__cdecl *)(uint32_t iid, void **out);
struct Classes {
    Factory interpreter;
    Factory generator;
};

inline std::vector<std::string> gLines;

inline void Line(const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gLines.emplace_back(text);
}

// The values on a thread's stack.
inline std::string StackOf(cIGZLua5Thread &thread)
{
    std::string out;
    const int32_t top = thread.GetTop();
    for (int32_t i = 1; i <= top; ++i) {
        if (i > 1) out += ", ";
        const int32_t type = thread.Type(i);
        if (type == LUA_TBOOLEAN)
            out += thread.ToBoolean(i) ? "true" : "false";
        else if (type == LUA_TNUMBER || type == LUA_TSTRING) {
            thread.PushValue(i); // (ToString turns a number into a string where it stands)
            out += thread.ToString(-1);
            thread.Pop(1);
        } else {
            out += thread.TypeName(type);
        }
    }
    return out;
}

// ---- C functions of the scripts ----

// say(...): writes its arguments, and which thread says it.
inline int __cdecl Say(lua_State *L)
{
    cIGZLua5Thread &thread = *nGZLua5::ThreadOf(L);
    Line("%d: %s", thread.GetThreadId(), StackOf(thread).c_str());
    return 0;
}

// half(number) -> number, or an error.
inline int __cdecl Half(lua_State *L)
{
    cIGZLua5Thread &thread = *nGZLua5::ThreadOf(L);
    if (!thread.IsNumber(1)) thread.Error("half of what?");
    thread.PushNumber(thread.ToNumber(1) / 2);
    return 1;
}

// A closure that counts its calls in its upvalue.
inline int __cdecl Count(lua_State *L)
{
    cIGZLua5Thread &thread = *nGZLua5::ThreadOf(L);
    const int32_t calls = thread.UpvalueIndex(1);
    thread.PushNumber(thread.ToNumber(calls) + 1);
    thread.PushValue(-1);
    thread.Replace(calls);
    return 1;
}

// each(table, function): calls the function with every element.
inline int __cdecl Each(lua_State *L)
{
    cIGZLua5Thread &thread = *nGZLua5::ThreadOf(L);
    for (int32_t i = 1;; ++i) {
        thread.PushValue(2);
        thread.RawGetI(1, i);
        if (thread.IsNil(-1)) return 0;
        thread.Call(1, 0);
    }
}

inline void __cdecl ReportError(cIGZLua5Thread *thread, int32_t error, const char *message)
{
    // The first line: the traceback under it names C functions by their addresses.
    const std::string text(message);
    Line("error %d on %d: %s", error, thread ? thread->GetThreadId() : -1, text.substr(0, text.find('\n')).c_str());
}

// ---- the commands ----

constexpr uint32_t kSumCommand = 0x100, kGreetCommand = 0x101;

// Runs two commands: sum(...) answers how many numbers it was given and their sum; greet(name) 0 and a text.
class CommandServer final : public cIGZCommandServer {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void UnidentifiedSlot3() override {}
    void UnidentifiedSlot4() override {}
    void UnidentifiedSlot5() override {}
    void UnidentifiedSlot6() override {}
    void UnidentifiedSlot7() override {}
    void UnidentifiedSlot8() override {}
    void UnidentifiedSlot9() override {}
    void UnidentifiedSlot10() override {}
    void UnidentifiedSlot11() override {}
    void UnidentifiedSlot12() override {}
    void UnidentifiedSlot13() override {}
    void UnidentifiedSlot14() override {}
    bool AddCommandGenerator(cIGZCommandGenerator *) override { return true; }
    bool RemoveCommandGenerator(cIGZCommandGenerator *) override { return true; }
    void UnidentifiedSlot17() override {}
    void UnidentifiedSlot18() override {}
    void UnidentifiedSlot19() override {}
    int32_t ExecuteCommand(uint32_t id, cIGZCommandParameterSet *arguments, cIGZCommandParameterSet *results) override
    {
        cRZVariant answer;
        int32_t count = 0;
        if (id == kSumCommand) {
            double sum = 0;
            for (uint32_t i = 0; i < arguments->GetParameterCount(); ++i) {
                cRZVariant *const value = arguments->FindParameter(i);
                if (!value || value->GetType() != cRZVariant::kTypeFloat64) continue;
                sum += value->ValFloat64();
                ++count;
            }
            answer.SetValFloat64(sum);
        } else {
            cRZVariant *const name = arguments->FindParameter(0);
            const char *const text = name && name->GetType() == cRZVariant::kTypeRZCharArray
                                         ? static_cast<const char *>(static_cast<const void *>(name->GetRZCharArray()))
                                         : "nobody";
            const std::string greeting = std::string("hello, ").append(text, name ? name->GetCount() : 6);
            answer.SetValString(cRZString(greeting.c_str()));
        }
        results->SetParameter(0, &answer);
        return count;
    }
};

// ---- the steps ----

struct Step {
    const char *name;
    const char *script;
    int32_t error; // what DoString answers: LUA_OK or a LUA_ERR... value
    std::vector<std::string> lines;
};

inline const std::vector<Step> &Steps()
{
    static const std::vector<Step> steps = {
        {"tables",
         R"lua(
            local lot = { rooms = { 'kitchen', 'bath', 'attic' }, price = 20000 }
            table.sort(lot.rooms) table.insert(lot.rooms, 'yard')
            lot.price = lot.price * 1.15
            say(table.getn(lot.rooms), table.concat(lot.rooms, ' '), lot.price, lot.owner)
            local Point = {} Point.__index = Point
            Point.__add = function(a, b) return setmetatable({ x = a.x + b.x }, Point) end
            function Point:Twice() return self.x * 2 end
            local p = setmetatable({ x = 1.5 }, Point) + setmetatable({ x = 2 }, Point)
            say(p.x, p:Twice(), string.format('%05.1f|%q', p.x, 'a "b"'), string.gsub('one two', '(%w+)', '<%1>'))
         )lua",
         LUA_OK,
         {"0: 4, attic bath kitchen yard, 23000, nil", "0: 3.5, 7, 003.5|\"a \\\"b\\\"\", <one> <two>, 2"}},
        {"C functions",
         R"lua(
            say(half(5), count(), count(), count())
            each({ 'a', 'b' }, function(v) say('each', v) end)
            say(pcall(half, 'x'))
            say(pcall(each, { 1 }, function() error('from a callback') end))
         )lua",
         LUA_OK,
         {"0: 2.5, 1, 2, 3", "0: each, a", "0: each, b", "0: false, half of what?", "0: false, [string \"...\"]:5: from a callback"}},
        {"coroutines",
         R"lua(
            local id = coroutine.create(function(a, b)
                say('started', a, b)
                local c = coroutine.yield(a + b)
                say('resumed', c, coroutine.status(), coroutine.id())
                return 'finished'
            end)
            say(coroutine.status(id), coroutine.resume(id, 1, 2))
            say(coroutine.status(id), coroutine.resume(id, 'again'))
            say(coroutine.valid(id), coroutine.status(id))
            local next = coroutine.wrap(function() for i = 1, 3 do coroutine.yield(i * i) end end)
            say(next(), next(), next())
            local broken = coroutine.create(function() local nothing nothing.field = 1 end)
            say(coroutine.resume(broken))
         )lua",
         LUA_OK,
         {"1: started, 1, 2",
          "0: suspended, true, 3",
          "1: resumed, again, running, 1",
          "0: suspended, true, finished",
          "0: false, invalid",
          "0: 1, 4, 9",
          "0: false, [string \"...\"]:13: attempt to index local `nothing' (a nil value)"}},
        {"errors",
         R"lua(
            say(pcall(error, { code = 5 }))
            say(xpcall(function() return nil .. 'text' end, function(message) return 'handled: ' .. message end))
            error('nobody catches this')
         )lua",
         LUA_ERRRUN,
         {"0: false, table",
          "0: false, handled: [string \"...\"]:3: attempt to concatenate a nil value",
          "error 1 on 0: [string \"...\"]:4: nobody catches this"}},
        {"a script that does not compile", "say('never') if then", LUA_ERRSYNTAX, {"error 1 on 0: [string \"say('never') if then\"]:1: unexpected symbol near `then'"}},
        {"commands",
         R"lua(
            say(commands.sum(1, 2.5, 'three', 4))
            say(commands.greet('Bella'))
            local inside = coroutine.create(function() say(commands.sum(20, 22)) end)
            say(coroutine.resume(inside))
         )lua",
         LUA_OK,
         {"0: 3, 7.5",
          "0: 0, hello, Bella",
          "4: 2, 42",
          "0: true"}},
        {"Lua 4 names",
         R"lua(
            local t = { 3, 1, 2 } sort(t) tinsert(t, 4)
            say(getn(t), t[1], t[4], strsub('neighbourhood', 1, 9), format('%d%%', 50), strlen('abc'))
            local tag = newtag() settagmethod(tag, 'index', function(object, key) return 'no ' .. key end)
            say(settag({}, tag).fridge)
         )lua",
         LUA_OK,
         {"0: 4, 1, 4, neighbour, 50%, 3",
          "0: no fridge"}},
        {"collection",
         R"lua(
            local weak = setmetatable({}, { __mode = 'v' }) weak[1] = {} weak[2] = kept
            local gone = newproxy(true) getmetatable(gone).__gc = function() say('collected') end gone = nil
            collectgarbage() say(weak[1], weak[2])
         )lua",
         LUA_OK,
         {"0: collected",
          "0: nil, table"}},
    };
    return steps;
}

struct Result {
    std::vector<std::string> lines;
    int failures = 0; // steps whose lines are not the expected ones, and references left
};

inline Result Run(const Classes &classes)
{
    Result result;
    const auto fail = [&](const std::string &what) {
        result.lines.push_back("FAILED: " + what);
        ++result.failures;
    };

    void *out = nullptr;
    if (!classes.interpreter(cIGZLua5::kIid, &out)) return fail("no interpreter"), result;
    auto *const lua5 = static_cast<cIGZLua5 *>(out);
    if (!classes.generator(cIGZLua5CommandGenerator::kIid, &out)) return fail("no command generator"), result;
    auto *const generator = static_cast<cIGZLua5CommandGenerator *>(out);

    lua5->SetErrorHandler(&ReportError, false);
    if (!lua5->Open(cIGZLua5::kOpenIo | cIGZLua5::kOpenString | cIGZLua5::kOpenMath | cIGZLua5::kOpenDebug | cIGZLua5::kOpenTable |
                    cIGZLua5::kOpenLua4Compatibility))
        fail("Open");
    cIGZLua5Thread &main = *lua5->GetMainThread();
    main.Register(&Say, "say");
    main.Register(&Half, "half");
    main.Register(&Each, "each");
    main.PushNumber(0);
    main.PushCClosure(&Count, 1);
    main.SetGlobal("count");
    main.NewTable();
    main.SetGlobal("kept");

    CommandServer server;
    if (!generator->Init(&server, lua5, cRZString("commands"))) fail("the generator's Init");
    cIGZCommandGenerator &commands = *generator->GetCommandGenerator();
    commands.RegisterCommand(kSumCommand, cRZString("sum"), cRZString("adds numbers"));
    commands.RegisterCommand(kGreetCommand, cRZString("greet"), cRZString("greets"));

    for (const Step &step : Steps()) {
        gLines.clear();
        const int32_t error = main.DoString(step.script);
        main.SetTop(0);
        result.lines.push_back(std::string(step.name) + ": " + std::to_string(error));
        result.lines.insert(result.lines.end(), gLines.begin(), gLines.end());
        if (error != step.error || gLines != step.lines) fail(step.name);
    }

    if (!commands.Shutdown()) fail("the generator's Shutdown");
    if (generator->Release() != 0) fail("the generator is still held");
    if (!lua5->Close()) fail("Close");
    if (lua5->Release() != 0) fail("the interpreter is still held");
    return result;
}

} // namespace luarun
