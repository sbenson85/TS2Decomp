// The script interpreter as C++ sees it (cIGZLua5, cIGZLua5Thread): tables, closures, references, protected calls and
// coroutines made through its stack, and the classes and libraries that nTSLua gives to scripts.
#include "fixtures.h"

#include "lua_run_scenario.h"

#include "gz/cGZLua5.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "ts/cTSLuaBinding.h"

#include <cstring>

namespace golden {
namespace {

using namespace persist;

// An interpreter with the libraries and the functions `say` and `half` of lua_run_scenario.h.
class Interpreter {
public:
    explicit Interpreter(Test &t) : mTest(t)
    {
        void *made = nullptr;
        cGZLua5::Create(cIGZLua5::kIid, &made);
        mLua = static_cast<cIGZLua5 *>(made);
        mLua->SetErrorHandler(&luarun::ReportError, false);
        mLua->Open(cIGZLua5::kOpenString | cIGZLua5::kOpenMath | cIGZLua5::kOpenTable | cIGZLua5::kOpenLua4Compatibility);
        Main().Register(&luarun::Say, "say");
        Main().Register(&luarun::Half, "half");
        luarun::gLines.clear();
    }
    ~Interpreter()
    {
        mLua->Close();
        mTest.Equal("the last reference on the interpreter", mLua->Release(), 0);
    }
    Interpreter(const Interpreter &) = delete;
    Interpreter &operator=(const Interpreter &) = delete;

    cIGZLua5 &Lua() const { return *mLua; }
    cIGZLua5Thread &Main() const { return *mLua->GetMainThread(); }
    std::string Stack() const { return luarun::StackOf(Main()); }

    // What the script wrote, a line each; its status in front when it is not 0.
    std::string Run(const char *script) const
    {
        const int32_t status = Main().DoString(script);
        const std::string lines = Lines();
        return status == LUA_OK ? lines : std::to_string(status) + "|" + lines;
    }
    static std::string Lines()
    {
        std::string all;
        for (const std::string &line : luarun::gLines) all += line + "\n";
        luarun::gLines.clear();
        return all;
    }

private:
    const Services mServices;
    Test &mTest;
    cIGZLua5 *mLua = nullptr;
};

void StackOperations(Test &t)
{
    const Interpreter lua(t);
    cIGZLua5Thread &thread = lua.Main();
    thread.PushNumber(1.5);
    thread.PushString("two");
    thread.PushBoolean(true);
    thread.PushNil();
    t.Equal("four values", lua.Stack(), "1.5, two, true, nil");
    thread.Insert(1);
    t.Equal("the last goes first", lua.Stack(), "nil, 1.5, two, true");
    thread.Remove(2);
    thread.PushValue(2);
    t.Equal("one removed, one copied", lua.Stack(), "nil, two, true, two");
    thread.Replace(1);
    t.Equal("the first replaced", lua.Stack(), "two, two, true");
    t.Equal("an index from the top", thread.AbsoluteIndex(-1), 3);
    t.True("equal texts", thread.Equal(1, 2));
    t.True("a text and a boolean", !thread.RawEqual(1, 3));
    thread.SetTop(1);
    thread.PushNumber(7);
    thread.PushString("!");
    thread.Concat(3);
    t.Equal("joined", lua.Stack(), "two7!");
    t.Equal("the text's length", thread.StrLen(-1), 5);
    thread.Pop(1);
    t.Equal("nothing is left", thread.GetTop(), 0);
    t.True("no value there", thread.IsNone(1) && !thread.IsNil(1));

    // Texts may hold a zero; numbers and texts turn into each other.
    thread.PushLString("a\0b", 3);
    t.Equal("a text with a zero", thread.StrLen(1), 3);
    thread.PushString("0042");
    t.True("a text that is a number", thread.IsNumber(2));
    t.Equal("the number", thread.ToNumber(2), 42.0);
    thread.PushString("4x");
    t.True("one that isn't", !thread.IsNumber(3));
    t.Equal("is 0", thread.ToInteger(3), 0);
    thread.PushNumber(-3);
    thread.PushNumber(2);
    t.True("the order of two numbers", thread.LessThan(4, 5) && !thread.LessThan(5, 4));
    t.True("0 is true", (thread.PushNumber(0), thread.ToBoolean(-1)));
    thread.SetTop(0);
}

void Tables(Test &t)
{
    const Interpreter lua(t);
    cIGZLua5Thread &thread = lua.Main();
    thread.NewTable();
    for (int32_t i = 1; i <= 100; ++i) {
        thread.PushNumber(i * i);
        thread.RawSetI(1, i);
    }
    for (int32_t i = 1; i <= 100; i += 2) {
        thread.PushNil();
        thread.RawSetI(1, i);
    }
    thread.PushString("name");
    thread.PushString("squares");
    thread.RawSet(1);
    // Every pair once, whatever the order; only the 50 even numbers are left, and the name.
    int32_t pairs = 0, names = 0;
    double sum = 0;
    for (thread.PushNil(); thread.Next(1) != 0; thread.Pop(1)) {
        ++pairs;
        if (thread.Type(-2) == LUA_TNUMBER)
            sum += thread.ToNumber(-1);
        else
            names += std::strcmp(thread.ToString(-1), "squares") == 0;
    }
    t.Equal("pairs", pairs, 51);
    t.Equal("the squares' sum", sum, 171700.0);
    t.Equal("the name", names, 1);

    // A metatable's __index is asked by GetTable, not by RawGet.
    thread.NewTable();
    thread.PushString("__index");
    thread.NewTable();
    thread.PushString("inherited");
    thread.PushNumber(5);
    thread.RawSet(4);
    thread.RawSet(2);
    thread.SetMetatable(1);
    thread.PushString("inherited");
    thread.GetTable(1);
    t.Equal("a value from the metatable", thread.ToNumber(-1), 5.0);
    thread.PushString("inherited");
    thread.RawGet(1);
    t.True("which the table doesn't have", thread.IsNil(-1));
    t.Equal("a table has a metatable", thread.GetMetatable(1), 1);
    thread.SetTop(1);
    thread.SetGlobal("squares");
    t.Equal("a script has the table", lua.Run("say(squares[10], squares[9], squares.name, squares.inherited)"),
            "0: 100, nil, squares, 5\n");
}

int __cdecl Accumulate(lua_State *L)
{
    // Upvalues: the sum, and the number of calls.
    cIGZLua5Thread &thread = *nGZLua5::ThreadOf(L);
    for (const int32_t upvalue : {1, 2}) {
        thread.PushNumber(thread.ToNumber(thread.UpvalueIndex(upvalue)) + (upvalue == 1 ? thread.ToNumber(1) : 1));
        thread.PushValue(-1);
        thread.Replace(thread.UpvalueIndex(upvalue));
    }
    return 2;
}

void Closures(Test &t)
{
    const Interpreter lua(t);
    cIGZLua5Thread &thread = lua.Main();
    for (const char *const name : {"first", "second"}) {
        thread.PushNumber(100);
        thread.PushNumber(0);
        thread.PushCClosure(&Accumulate, 2);
        thread.SetGlobal(name);
    }
    t.Equal("each closure has its own values", lua.Run("first(5); first(6); say(first(7)); say(second(1))"),
            "0: 118, 3\n0: 101, 1\n");
    thread.GetGlobal("first");
    t.True("a C function", thread.IsCFunction(1) && thread.ToCFunction(1) == &Accumulate);
    thread.PushNumber(2);
    thread.Call(1, 2);
    t.Equal("called from C++", lua.Stack(), "120, 4");
    thread.SetTop(0);
    t.Equal("closures of a script share a variable", lua.Run("local n = 0\n"
                                                            "up = function() n = n + 1; return n end\n"
                                                            "down = function() n = n - 1; return n end\n"
                                                            "up(); up(); up(); down()"),
            "");
    thread.GetGlobal("up");
    thread.Call(0, 1);
    t.Equal("the variable", thread.ToNumber(1), 3.0);
    thread.SetTop(0);
}

void References(Test &t)
{
    const Interpreter lua(t);
    cIGZLua5Thread &thread = lua.Main();
    int32_t references[3];
    for (int32_t i = 0; i < 3; ++i) {
        thread.NewTable();
        thread.PushNumber(10 * i);
        thread.RawSetI(-2, 1);
        references[i] = thread.Ref();
    }
    t.Equal("the values are off the stack", thread.GetTop(), 0);
    lua.Run("for i = 1, 5000 do local garbage = {i} end");
    thread.GetRef(references[2]);
    thread.RawGetI(1, 1);
    t.Equal("a value that is only referred to stays", thread.ToNumber(-1), 20.0);
    thread.SetTop(0);
    thread.Unref(references[1]);
    thread.PushString("new");
    t.Equal("a freed reference is used again", thread.Ref(), references[1]);
    thread.GetRef(references[1]);
    t.Equal("for the new value", lua.Stack(), "new");
    thread.SetTop(0);
    thread.PushNil();
    const int32_t nil = thread.Ref();
    thread.GetRef(nil);
    t.True("nil has a reference too", thread.IsNil(1));
    thread.SetTop(0);
}

int __cdecl Describe(lua_State *L)
{
    cIGZLua5Thread &thread = *nGZLua5::ThreadOf(L);
    thread.PushString("handled: ");
    thread.Insert(1);
    thread.Concat(2);
    return 1;
}

void ProtectedCalls(Test &t)
{
    const Interpreter lua(t);
    cIGZLua5Thread &thread = lua.Main();
    lua.Run("function fail(what) error(what, 0) end\nfunction add(a, b) return a + b, 'sum' end");
    thread.GetGlobal("add");
    thread.PushNumber(1);
    thread.PushNumber(2);
    t.Equal("a call that works", thread.PCall(2, 2, 0, false), LUA_OK);
    t.Equal("its results", lua.Stack(), "3, sum");
    thread.SetTop(0);

    thread.PushCClosure(&Describe, 0);
    thread.GetGlobal("fail");
    thread.PushString("a reason");
    t.Equal("a call that fails", thread.PCall(1, 0, 1, false), LUA_ERRRUN);
    t.Equal("the function for errors saw it", thread.ToString(-1), "handled: a reason");
    thread.SetTop(0);
    luarun::gLines.clear();

    // A C function that raises an error, through a script and back.
    t.Equal("an error from C++", lua.Run("say(pcall(half, 'x'))\nsay(half(3))"), "0: false, half of what?\n0: 1.5\n");
    t.Equal("a text that is no script", thread.LoadString("x ="), LUA_ERRSYNTAX);
    t.True("is reported", Interpreter::Lines().find("unexpected symbol") != std::string::npos);
    thread.SetTop(0);
    const char script[] = "return 6 * 7";
    t.Equal("a script in a buffer", thread.LoadBuffer(script, sizeof script - 1, "answer"), LUA_OK);
    t.True("becomes a function", thread.IsFunction(-1));
    thread.Call(0, 1);
    t.Equal("that gives its result", thread.ToNumber(-1), 42.0);
    thread.SetTop(0);
    t.Equal("the interpreter goes on", lua.Run("say(add(20, 22))"), "0: 42, sum\n");
}

int __cdecl YieldDouble(lua_State *L)
{
    cIGZLua5Thread &thread = *nGZLua5::ThreadOf(L);
    thread.PushNumber(thread.ToNumber(1) * 2);
    thread.YieldThread(1);
    return -1;
}

void Threads(Test &t)
{
    const Interpreter lua(t);
    cIGZLua5Thread &main = lua.Main();
    main.Register(&YieldDouble, "twice");
    lua.Run("function steps(a)\n  local b = coroutine.yield(a + 1)\n  local c = coroutine.yield(a + b)\n"
            "  return a + b + c, 'done'\nend");
    // The new thread takes its function from the main thread's stack; arguments and results go that way too.
    main.GetGlobal("steps");
    cRZAutoRefCount<cIGZLua5Thread> worker;
    const int32_t id = lua.Lua().CreateThread(worker.AsOut(), cIGZLua5::kKeepWhenFinished, cGZLua5Thread::kClsid);
    if (!t.True("a thread is made", worker && id > 0)) return;
    t.Equal("it took its function", main.GetTop(), 0);
    t.True("it is known by its number", lua.Lua().GetThread(id) == worker.Get() && worker->GetThreadId() == id);
    t.Equal("the main thread's number", main.GetThreadId(), 0);
    t.Equal("it waits to start", worker->GetStatus(), cIGZLua5Thread::kSuspended);
    main.PushString("below");
    int32_t results = -1;
    const auto resume = [&](double argument) {
        main.SetTop(1);
        main.PushNumber(argument);
        return lua.Lua().ResumeThread(id, 1, &results);
    };
    t.True("it starts", resume(10));
    t.Equal("what it yields", lua.Stack(), "below, 11");
    t.Equal("one value", results, 1);
    t.Equal("it waits", worker->GetStatus(), cIGZLua5Thread::kSuspended);
    t.True("it goes on", resume(5));
    t.Equal("the next value", lua.Stack(), "below, 15");
    t.True("it ends", resume(100));
    t.Equal("what it returns", lua.Stack(), "below, 115, done");
    t.Equal("two values", results, 2);
    t.Equal("it has ended", worker->GetStatus(), cIGZLua5Thread::kDead);
    main.SetTop(0);
    worker->PushString("carried over");
    worker->XMove(main.GetLuaState(), 1);
    t.Equal("a value goes to another thread", lua.Stack(), "carried over");
    main.SetTop(0);
    t.True("the thread is destroyed", lua.Lua().DestroyThread(id));
    t.True("its number is free", lua.Lua().GetThread(id) == nullptr);
    t.True("it can't go on", !resume(1));
    t.True("which is reported", Interpreter::Lines().find("invalid ID") != std::string::npos);
    main.SetTop(0);
    t.Equal("a C function that yields", lua.Run("local w = coroutine.wrap(function() twice(21) end)\nsay(w())"),
            "0: 42\n");
}

int gCollected = 0;
int __cdecl CountCollected(lua_State *)
{
    ++gCollected;
    return 0;
}

void Garbage(Test &t)
{
    gCollected = 0;
    {
        const Interpreter lua(t);
        cIGZLua5Thread &thread = lua.Main();
        // 100 blocks with a __gc of ours, of which the script keeps ten.
        thread.NewTable();
        thread.PushString("__gc");
        thread.PushCClosure(&CountCollected, 0);
        thread.RawSet(1);
        thread.NewTable();
        for (int32_t i = 1; i <= 100; ++i) {
            thread.NewUserData(16);
            thread.PushValue(1);
            thread.SetMetatable(-2);
            thread.RawSetI(2, i);
        }
        thread.SetGlobal("blocks");
        thread.SetTop(0);
        lua.Lua().SetGCThreshold(0);
        t.Equal("nothing is lost while it is used", gCollected, 0);
        lua.Run("for i = 11, 100 do blocks[i] = nil end");
        lua.Lua().SetGCThreshold(0);
        t.Equal("what nobody has is collected", gCollected, 90);

        const int32_t before = lua.Lua().GetGCCount();
        lua.Run("local all = {}\nfor i = 1, 20000 do all[i] = {i} end");
        const int32_t grown = lua.Lua().GetGCCount();
        lua.Lua().SetGCThreshold(0);
        const int32_t after = lua.Lua().GetGCCount();
        t.True("memory in use grows", grown > before + 100);
        t.True("and is given back", after <= before + 10);
        t.True("the next collection comes later", lua.Lua().GetGCThreshold() >= after);
    }
    t.Equal("the end collects the rest", gCollected, 100);
}

void Environments(Test &t)
{
    const Interpreter lua(t);
    cIGZLua5Thread &thread = lua.Main();
    lua.Run("x = 'global'\nfunction read() return x end\nfunction write(v) x = v end");
    thread.GetGlobal("read");
    thread.NewTable();
    thread.PushString("x");
    thread.PushString("private");
    thread.RawSet(2);
    thread.SetFEnv(1);
    t.Equal("a function with globals of its own", lua.Run("say(read(), x)"), "0: private, global\n");
    thread.GetFEnv(1);
    thread.PushString("x");
    thread.RawGet(-2);
    t.Equal("its globals", thread.ToString(-1), "private");
    thread.SetTop(0);
    thread.PushGlobals();
    thread.PushString("x");
    thread.GetTable(1);
    t.Equal("everybody's", thread.ToString(-1), "global");
    thread.SetTop(0);

    // The names a function uses.
    thread.LoadString("local a = first\nsecond = a\nreturn function() end");
    GZLua5SymbolList symbols;
    t.True("a function's symbols", thread.GetFunctionSymbols(1, symbols));
    std::string all;
    for (const GZLua5Symbol &symbol : symbols)
        all += std::to_string(symbol.kind) + ":" + symbol.name->ToChar() + "@" + std::to_string(symbol.line) + " ";
    t.Equal("what it reads, writes and holds", all, "1:first@1 2:second@2 3:@3 ");
    thread.SetTop(0);
}

void Tags(Test &t)
{
    // Lua 4's tags, which the engine keeps alive over metatables.
    const Interpreter lua(t);
    cIGZLua5Thread &thread = lua.Main();
    int value = 5;
    const int32_t tag = thread.NewTag();
    t.True("a new tag", tag > 0);
    thread.PushCClosure(&luarun::Half, 0);
    thread.SetTagMethod(tag, "function");
    thread.GetTagMethod(tag, "function");
    t.True("its method", thread.IsCFunction(-1));
    thread.SetTop(0);
    thread.PushUserTag(&value, tag);
    t.Equal("a pointer's tag", thread.GetTag(1), tag);
    t.True("the pointer", thread.UnboxUserTag(1) == &value);
    thread.SetGlobal("pointer");
    t.Equal("a script calls the pointer", lua.Run("say(pcall(pointer))"), "0: false, half of what?\n");
    // The new tag is read from the bottom of the stack, so nothing may be on it.
    const int32_t clone = thread.CloneTag(tag);
    t.True("a clone is another tag", clone != tag && clone > 0);
    thread.GetTagMethod(clone, "function");
    t.True("with the same method", thread.IsCFunction(-1));
    thread.SetTop(0);
}

// A counter that scripts make with Counter.new(start).
class Counter final : public nTSLua::cTSLuaObject {
public:
    static inline int sAlive = 0;
    static inline int sShutDown = 0;

    Counter() { ++sAlive; }
    ~Counter() override { --sAlive; }
    bool Init(lua_State *state) override
    {
        cIGZLua5Thread &thread = *nGZLua5::ThreadOf(state);
        if (thread.IsNumber(1)) mCount = thread.ToInteger(1);
        return true;
    }
    bool Shutdown(lua_State *) override
    {
        ++sShutDown;
        return true;
    }
    int Add(lua_State *state)
    {
        cIGZLua5Thread &thread = *nGZLua5::ThreadOf(state);
        mCount += thread.ToInteger(1);
        thread.PushNumber(mCount);
        return 1;
    }

    static int __cdecl New(lua_State *state) { return nTSLua::PushNewObject(new Counter, "Counter", state); }
    static int __cdecl Version(lua_State *state)
    {
        nGZLua5::ThreadOf(state)->PushString("version 1");
        return 1;
    }

private:
    int32_t mCount = 0;
};

void BoundClasses(Test &t)
{
    Counter::sAlive = Counter::sShutDown = 0;
    // The interpreter keeps the members' addresses.
    static const nTSLua::ClassMember members[] = {{"add", &Counter::Add},       {"version", &Counter::Version},
                                                  {"kLimit", uint32_t(3000000000u)}, {"kLowest", int32_t(-5)},
                                                  {"kRatio", 0.25f},            {"kReady", true}};
    {
        const Interpreter lua(t);
        cIGZLua5Thread &thread = lua.Main();
        nTSLua::RegisterLuaClass(thread.GetLuaState(), &Counter::New, "Counter", members);
        t.Equal("nothing stays on the stack", thread.GetTop(), 0);
        t.Equal("constants", lua.Run("say(Counter.kLimit, Counter.kLowest, Counter.kRatio, Counter.kReady)"),
                "0: 3000000000, -5, 0.25, true\n");
        t.Equal("two objects", lua.Run("a = Counter.new(10)\nb = Counter.new()\na:add(5)\nsay(a:add(1), b:add(1))"),
                "0: 16, 1\n");
        t.Equal("objects alive", Counter::sAlive, 2);
        t.Equal("a function of the class", lua.Run("say(Counter.version(), type(a), tostring(a))"),
                "0: version 1, userdata, \n");
        t.Equal("a method without an object", lua.Run("say(pcall(Counter.add, 5))"),
                "0: false, A method of a C++ class was called without an instance of it.\n");
        lua.Run("a = nil");
        lua.Lua().SetGCThreshold(0);
        t.Equal("a lost object is destroyed", Counter::sAlive, 1);
        t.Equal("after it was shut down", Counter::sShutDown, 1);
        t.Equal("the other one is as it was", lua.Run("say(b:add(1))"), "0: 2\n");

        const nTSLua::LibraryFunction functions[] = {{"halve", &luarun::Half}, {"version", &Counter::Version}};
        nTSLua::RegisterLibrary(thread.GetLuaState(), "Tools", functions);
        t.Equal("a library", lua.Run("say(Tools.halve(9), Tools.version())"), "0: 4.5, version 1\n");
        thread.PushGlobals();
        nTSLua::LuaUnregister(&thread, "Tools", 1);
        thread.SetTop(0);
        t.Equal("taken away again", lua.Run("say(Tools)"), "0: nil\n");
    }
    t.Equal("objects after the end", Counter::sAlive, 0);
    t.Equal("each was shut down", Counter::sShutDown, 2);
}

void ScriptsInRecords(Test &t)
{
    const TemporaryFolder folder;
    const Package package(folder.Path("scripts.package"), Package::Access::kWrite);
    // Longer than the 512 bytes that are read at a time.
    std::string script = "local sum = 0\n";
    for (int i = 1; i <= 100; ++i) script += "sum = sum + " + std::to_string(i) + "\n";
    script += "say(sum, ...)";
    script = "function run(...)\n" + script.substr(0, script.size() - 5) + "arg.n)\nend\nrun(1, 2, 3)\n";
    const auto write = [&](uint32_t instance, const char *name, const std::string &text) {
        cRZAutoRefCount<cIGZPersistDBRecord> record;
        package.Segment().CreateNewRecord(Key(instance), record.AsOut());
        cRZAutoRefCount<cIGZPersistDBSerialRecord> serial;
        record->QueryInterface(0xc56b8f08u, serial.AsPPVoid());
        cIGZOStream &stream = *serial->GetOStream(0);
        stream.SetUint32(1);
        stream.SetGZStr(cRZString(name).AsInterface());
        stream.SetVoid(text.data(), static_cast<uint32_t>(text.size()));
        record->Close();
    };
    write(1, "a script", script);
    write(2, "a broken script", "say(");
    const Interpreter lua(t);
    cIGZLua5Thread &thread = lua.Main();
    cRZString name;
    t.True("a script is loaded", nTSLua::LoadScriptResource(Key(1), &package.Segment(), &thread, name.AsInterface()));
    t.Equal("its name", name.ToChar(), "a script");
    t.True("it is a function", thread.IsFunction(-1));
    thread.Call(0, 0);
    t.Equal("it runs", Interpreter::Lines(), "0: 5050, 3\n");
    thread.SetTop(0);
    t.True("a broken script is not", !nTSLua::LoadScriptResource(Key(2), &package.Segment(), &thread, nullptr));
    thread.SetTop(0);
    t.True("nor one that isn't there", !nTSLua::LoadScriptResource(Key(3), &package.Segment(), &thread, nullptr));
    t.True("the record is closed again", package.Segment().DeleteRecord(Key(1)));
}

} // namespace

Area ScriptInterfaceTests()
{
    return {"the script interpreter's C interface",
            {{"the stack", StackOperations},
             {"tables and metatables", Tables},
             {"closures and upvalues", Closures},
             {"references", References},
             {"protected calls and loading", ProtectedCalls},
             {"threads", Threads},
             {"garbage collection", Garbage},
             {"environments and symbols", Environments},
             {"tags", Tags},
             {"classes and libraries for scripts", BoundClasses},
             {"scripts in a package's records", ScriptsInRecords}}};
}

} // namespace golden
