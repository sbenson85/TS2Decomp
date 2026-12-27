// The script interpreter (cGZLua5 over Lua 5.0): each test runs a script in an interpreter of its own and compares the
// lines it writes. `say` writes its arguments after the number of the thread that says it; coroutines are the engine's
// own (numbers name them), not the library's.
#include "harness.h"

#include "lua_run_scenario.h"

#include "gz/cGZLua5.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "rz/RZFrameworkHelpers.h"

#include <cstdio>
#include <cstdlib>

namespace golden {
namespace {

[[noreturn]] void Unexpected(const char *what)
{
    std::fprintf(stderr, "golden_core: an unexpected call: %s\n", what);
    std::abort();
}

// The COM registry: the interpreter asks it for the objects of the threads scripts create.
class ScriptRegistry final : public cIGZCOM {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        return classId == cGZLua5Thread::kClsid && cGZLua5Thread::Create(iid, out);
    }
    cIGZFrameWork *FrameWork() override { Unexpected("FrameWork"); }
    bool AddLibrary(const cIGZString &) override { Unexpected("AddLibrary"); }
    void FreeUnusedLibraries() override { Unexpected("FreeUnusedLibraries"); }
    bool CreateGuid(uint32_t *) override { Unexpected("CreateGuid"); }
    bool CreateGuids(uint32_t *, uint32_t) override { Unexpected("CreateGuids"); }
    bool RealInit() override { Unexpected("RealInit"); }
    void RealShutdown() override { Unexpected("RealShutdown"); }
    void SetServiceRunning(bool) override { Unexpected("SetServiceRunning"); }
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { Unexpected("EnumerateLibraries"); }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { Unexpected("EnumerateLibrariesToArray"); }
};

// The framework: the root COM director takes the registry from it.
class ScriptFramework final : public cIGZFrameWork {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool AddSystemService(cIGZSystemService *) override { Unexpected("AddSystemService"); }
    bool RemoveSystemService(cIGZSystemService *) override { Unexpected("RemoveSystemService"); }
    bool GetSystemService(uint32_t, uint32_t, void **) override { Unexpected("GetSystemService"); }
    bool EnumSystemServices(cIGZUnknownEnumerator *, uint32_t, uint32_t) override { Unexpected("EnumSystemServices"); }
    bool AddHook(cIGZFrameWorkHooks *) override { Unexpected("AddHook"); }
    bool RemoveHook(cIGZFrameWorkHooks *) override { Unexpected("RemoveHook"); }
    bool AddToTick(cIGZSystemService *) override { Unexpected("AddToTick"); }
    bool RemoveFromTick(cIGZSystemService *) override { Unexpected("RemoveFromTick"); }
    bool AddToOnIdle(cIGZSystemService *) override { Unexpected("AddToOnIdle"); }
    bool RemoveFromOnIdle(cIGZSystemService *) override { Unexpected("RemoveFromOnIdle"); }
    uint32_t GetOnIdleInterval() override { Unexpected("GetOnIdleInterval"); }
    void SetOnIdleInterval(int32_t) override { Unexpected("SetOnIdleInterval"); }
    void OnTick(uint32_t) override { Unexpected("OnTick"); }
    void OnIdle() override { Unexpected("OnIdle"); }
    uint8_t IsTickEnabled() override { Unexpected("IsTickEnabled"); }
    void ToggleTick(uint32_t) override { Unexpected("ToggleTick"); }
    void Quit(int32_t) override { Unexpected("Quit"); }
    void AbortiveQuit(int32_t) override { Unexpected("AbortiveQuit"); }
    cIGZCmdLine *CommandLine() override { Unexpected("CommandLine"); }
    uint8_t IsInstall() override { Unexpected("IsInstall"); }
    cIGZCOM *GetCOMObject() override { return &mCom; }
    uint32_t GetState() override { Unexpected("GetState"); }
    void *GetDebugStream() override { Unexpected("GetDebugStream"); }
    void *DefaultDebugStream() override { Unexpected("DefaultDebugStream"); }
    void *DebugStream() override { Unexpected("DebugStream"); }
    void SetDebugStream(void *) override { Unexpected("SetDebugStream"); }
    bool SetDebugLevel(int32_t) override { Unexpected("SetDebugLevel"); }
    int32_t GetDebugLevel() override { Unexpected("GetDebugLevel"); }
    void *StdOut() override { Unexpected("StdOut"); }
    void *StdErr() override { Unexpected("StdErr"); }
    void *StdIn() override { Unexpected("StdIn"); }
    bool GetStream(uint32_t, uint32_t, void **) override { Unexpected("GetStream"); }
    bool SetStream(uint32_t, void *) override { Unexpected("SetStream"); }
    void SetApplication(cIGZApp *) override { Unexpected("SetApplication"); }
    cIGZApp *Application() override { Unexpected("Application"); }
    void ReportException(const char *) override { Unexpected("ReportException"); }
    void *ExceptionNotificationObj() override { Unexpected("ExceptionNotificationObj"); }

private:
    ScriptRegistry mCom;
};

// An interpreter with the libraries and the C functions of lua_run_scenario.h: say, half, each and count (a closure
// that counts its calls).
class Interpreter {
public:
    explicit Interpreter(Test &t) : mTest(t)
    {
        // Lives on: the COM director keeps the registry it got first.
        static ScriptFramework framework;
        GlobalFrameworkFace() = UnidentifiedFrameworkReference() = static_cast<cIGZFrameWork *>(&framework);

        void *made = nullptr;
        if (!cGZLua5::Create(cIGZLua5::kIid, &made)) return;
        mLua = static_cast<cIGZLua5 *>(made);
        mLua->SetErrorHandler(&luarun::ReportError, false);
        mLua->Open(cIGZLua5::kOpenIo | cIGZLua5::kOpenString | cIGZLua5::kOpenMath | cIGZLua5::kOpenDebug |
                   cIGZLua5::kOpenTable | cIGZLua5::kOpenLua4Compatibility);
        cIGZLua5Thread &main = Main();
        main.Register(&luarun::Say, "say");
        main.Register(&luarun::Half, "half");
        main.Register(&luarun::Each, "each");
        main.PushNumber(0);
        main.PushCClosure(&luarun::Count, 1);
        main.SetGlobal("count");
    }
    ~Interpreter()
    {
        if (!mLua) return;
        mLua->Close();
        mTest.Equal("the last reference on the interpreter", mLua->Release(), 0);
        GlobalFrameworkFace() = UnidentifiedFrameworkReference() = nullptr;
    }
    Interpreter(const Interpreter &) = delete;
    Interpreter &operator=(const Interpreter &) = delete;

    cIGZLua5Thread &Main() { return *mLua->GetMainThread(); }

    // Runs a script, which must end with `status` and write `lines`.
    void Run(const char *script, int32_t status, const std::string &lines)
    {
        if (!mTest.True("there is an interpreter", mLua != nullptr)) return;
        luarun::gLines.clear();
        mTest.Equal("the script's status", Main().DoString(script), status);
        std::string written;
        for (const std::string &line : luarun::gLines) written += line + "\n";
        mTest.Equal("what the script wrote", written, lines);
        Main().SetTop(0);
    }

private:
    Test &mTest;
    cIGZLua5 *mLua = nullptr;
};

void LuaArithmetic(Test &t)
{
    Interpreter(t).Run(R"lua(
say(1 + 2 * 3 ^ 2 - 4 / 8, -2 ^ 2, (7 - 2) * 3)
say(10 / 4, 1e15, 2 ^ 53, 0.1 + 0.2, 1 / 3)
say(1 < 2, 1 == 1.0, "a" < "b", not nil, nil and 1, false or "x")
say("10" + 5, 10 .. 20, "a" .. 1.5)
local sum = 0
for i = 10, 1, -3 do sum = sum + i end
local n, steps = 27, 0
while n ~= 1 do
  if math.mod(n, 2) == 0 then n = n / 2 else n = 3 * n + 1 end
  steps = steps + 1
end
repeat sum = sum + 100 until sum > 300
say(sum, steps)
)lua",
                       LUA_OK,
                       "0: 18.5, -4, 15\n"
                       "0: 2.5, 1e+15, 9.007199254741e+15, 0.3, 0.33333333333333\n"
                       "0: true, true, true, true, nil, x\n"
                       "0: 15, 1020, a1.5\n"
                       "0: 322, 111\n");
}

void LuaTables(Test &t)
{
    Interpreter(t).Run(R"lua(
local needs = {"hunger", "comfort", "bladder", "energy"; fun = 7, [10] = "far"}
say(table.getn(needs), needs[2], needs.fun, needs[10], needs.none)
table.insert(needs, "social")
table.insert(needs, 1, "room")
say(table.remove(needs, 2), table.getn(needs), table.concat(needs, "+"))
table.sort(needs)
say(table.concat(needs, " ", 1, 3))
table.sort(needs, function(a, b) return string.len(a) > string.len(b) or (string.len(a) == string.len(b) and a < b) end)
say(needs[1], needs[2], needs[5])
local sum, keys = 0, 0
for k, v in pairs({5, 6, 7, x = 8, y = 9}) do sum = sum + v; keys = keys + 1 end
say(sum, keys)
for i, v in ipairs({"a", "b", nil, "d"}) do say(i, v) end
local point = setmetatable({x = 1, y = 2}, {
  __add = function(a, b) return a.x + b.x end,
  __index = function(t, k) return "no " .. k end,
  __call = function(self, by) return self.x * by, self.y * by end,
  __tostring = function(p) return "(" .. p.x .. "; " .. p.y .. ")" end })
say(point + point, point.z, tostring(point))
say(point(10))
each({1, 2, 3}, function(v) sum = sum + v end)
say(sum)
)lua",
                       LUA_OK,
                       "0: 4, comfort, 7, far, nil\n"
                       "0: hunger, 5, room+comfort+bladder+energy+social\n"
                       "0: bladder comfort energy\n"
                       "0: bladder, comfort, room\n"
                       "0: 35, 5\n"
                       "0: 1, a\n"
                       "0: 2, b\n"
                       "0: 2, no z, (1; 2)\n"
                       "0: 10, 20\n"
                       "0: 41\n");
}

void LuaFunctions(Test &t)
{
    Interpreter(t).Run(R"lua(
local function counter(start)
  return function(step) start = start + (step or 1); return start end
end
local a, b = counter(0), counter(100)
a(); a(5); b()
say(a(), b(-1))
local shared = {}
for i = 1, 3 do local j = i * i; shared[i] = function() j = j + 1; return j end end
shared[2]()
say(shared[1](), shared[2](), shared[3]())
local function many(...) return arg.n, unpack(arg) end
say(many(1, nil, "three"))
say((many(1, 2)))
local function fib(n) if n < 2 then return n end return fib(n - 1) + fib(n - 2) end
local function loop(n) if n == 0 then return "deep" end return loop(n - 1) end
say(fib(20), loop(100000))
count(); count()
say(count(), half(9))
)lua",
                       LUA_OK,
                       "0: 7, 100\n"
                       "0: 2, 6, 10\n"
                       "0: 3, 1, nil, three\n"
                       "0: 2\n"
                       "0: 6765, deep\n"
                       "0: 3, 4.5\n");
}

void LuaLibraries(Test &t)
{
    // EA's own function reads numbers: it knows no "0x".
    Interpreter(t).Run(R"lua(
say(string.len("Simlish"), string.upper("dag"), string.sub("Pleasantview", -4), string.rep("ab", 3))
say(string.find("one two three", "(%w+) (%w+)"))
say(string.gsub("x=1, y=22", "(%w)=(%d+)", "%2:%1"))
say(string.format("%5.2f|%-4d|%04x|%q", 3.14159, 42, 255, 'a "b"'))
say(string.byte("A"), string.char(83, 105, 109))
local words = {}
for w in string.gfind("sul sul goopy", "%a+") do table.insert(words, w) end
say(table.concat(words, "/"))
say(math.floor(-2.5), math.ceil(-2.5), math.abs(-3), math.max(1, 9, 4), math.min(2, -7))
say(math.sqrt(144), math.mod(17, 5), string.format("%.6f", math.sin(math.pi / 6)))
say(tonumber("0x10"), tonumber("ff", 16), tonumber("12a"), type(say), tostring(nil))
)lua",
                       LUA_OK,
                       "0: 7, DAG, view, ababab\n"
                       "0: 1, 7, one, two\n"
                       "0: 1:x, 22:y, 2\n"
                       "0:  3.14|42  |00ff|\"a \\\"b\\\"\"\n"
                       "0: 65, Sim\n"
                       "0: sul/sul/goopy\n"
                       "0: -3, -2, 3, 9, -7\n"
                       "0: 12, 2, 0.500000\n"
                       "0: nil, 255, nil, function, nil\n");
}

void LuaCoroutines(Test &t)
{
    Interpreter(t).Run(R"lua(
local worker = coroutine.create(function(a, b)
  say("starts", a, b)
  local c = coroutine.yield(a + b)
  say("goes on", c)
  local d, e = coroutine.yield(c * 2)
  return d .. e
end)
say(worker, coroutine.status(worker))
say(coroutine.resume(worker, 3, 4))
say(coroutine.status(worker))
say(coroutine.resume(worker, 21))
say(coroutine.resume(worker, "sul", "sul"))
local squares = coroutine.wrap(function() for i = 1, 3 do coroutine.yield(i * i) end end)
say(squares(), squares(), squares())
)lua",
                       LUA_OK,
                       "0: 1, suspended\n"
                       "1: starts, 3, 4\n"
                       "0: true, 7\n"
                       "0: suspended\n"
                       "1: goes on, 21\n"
                       "0: true, 42\n"
                       "0: true, sulsul\n"
                       "0: 1, 4, 9\n");
}

void LuaErrors(Test &t)
{
    // Errors a script catches itself.
    Interpreter lua(t);
    lua.Run(R"lua(
say(pcall(error, "plain"))
say(pcall(function() error("with a place") end))
say(pcall(function() error("no place", 0) end))
say(pcall(function() local nothing; return nothing.field end))
say(pcall(function() return 1 + {} end))
say(pcall(function() return {} < {} end))
local caught, value = pcall(function() error({code = 7}) end)
say(caught, type(value), value.code)
say(xpcall(function() half("x") end, function(m) return "handled: " .. m end))
say(pcall(function() return "fine", 2 end))
)lua",
            LUA_OK,
            "0: false, plain\n"
            "0: false, [string \"...\"]:3: with a place\n"
            "0: false, no place\n"
            "0: false, [string \"...\"]:5: attempt to index local `nothing' (a nil value)\n"
            "0: false, [string \"...\"]:6: attempt to perform arithmetic on a table value\n"
            "0: false, [string \"...\"]:7: attempt to compare two table values\n"
            "0: false, table, 7\n"
            "0: false, handled: [string \"...\"]:10: half of what?\n"
            "0: true, fine, 2\n");
    // Errors nobody catches: the interpreter's handler reports them, and it can run scripts afterwards.
    lua.Run("say('before')\nlocal t = nil\nt.x = 1\nsay('after')", LUA_ERRRUN,
            "0: before\n"
            "error 1 on 0: [string \"say('before')...\"]:3: attempt to index local `t' (a nil value)\n");
    lua.Run("say('unfinished'", LUA_ERRSYNTAX,
            "error 1 on 0: [string \"say('unfinished'\"]:1: `)' expected near `<eof>'\n");
    lua.Run("say('still here')", LUA_OK, "0: still here\n");
}

} // namespace

Area LuaTests()
{
    return {"Lua scripts",
            {{"arithmetic and control flow", &LuaArithmetic},
             {"tables and metatables", &LuaTables},
             {"closures and functions", &LuaFunctions},
             {"the string and math libraries", &LuaLibraries},
             {"coroutines", &LuaCoroutines},
             {"errors", &LuaErrors}}};
}

} // namespace golden
