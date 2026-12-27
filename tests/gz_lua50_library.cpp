// The Lua 5.0 we link (ts2lua50, CMakeLists.txt "Lua 5.0") against the copy in the image: the same scripts and the same calls of the C
// API on a state of each library, each writing a log; the logs must be equal. Library code, so no status row rests on the first
// four tests: they say that swapping the library changes nothing, and that every entry of the hook table that sends the image's
// copy to ours (src/hook/tables/Lua50Redirect.cpp) names the right pair. The image's functions are found through that table and
// called as they are here (no hook, no patch), so each library runs whole on its own side.
//
// The other tests are ordinary ones, for the three functions EA gave its Lua library:
//   0xc93250 GZLua5_StringToNumber, 0xc87e80 Reallocate, 0xc87ea0 Free.
//
// Narrowings:
// - 0xc93250 (StringToNumber): no exponent beyond int: the digits are added up in 32 bits (0xc93385 to 0xc9338b) and wrap, where
//   ours would overflow. No script has such a number;
// - 0xc87e80 (Reallocate): not asked for 0 bytes: luaM_realloc frees then (0xc8b8c0).
// Not run: os.clock and os.time with a table, which need the clock frequency and the time zone the image's CRT reads when the game
// starts (the harness leaves both unset). Not in this build of Lua: io.popen, loadlib.
#include "difftest.h"
#include "free_recorder.h"
#include "gz_lua5_fixture.h"

#include "game/game.h"
#include "gz/cGZLua5.h"
#include "gz/cGZLua5Internals.h"
#include "gz/cGZLua5Numbers.h"
#include "hook/hooks.h"

#include <algorithm>
#include <bit>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

// ---- the two libraries ----

bool gImage = false; // whose library runs
std::vector<std::string> gLog;
std::set<std::string> gUsed; // the hook entries the scenarios went through

const HookSpec *HookOf(const void *ours)
{
    for (const HookSpec *hook : RegisteredHooks())
        if (hook->replacement == ours) return hook;
    return nullptr;
}

// The running library's function: ours, or the one the hook table replaces with it.
template <class Fn> Fn *On(Fn *ours)
{
    const HookSpec *const hook = HookOf(reinterpret_cast<const void *>(ours));
    if (!hook) std::abort(); // use only what the table holds
    gUsed.insert(hook->name);
    return gImage ? reinterpret_cast<Fn *>(GameAddress<void>(hook->rva)) : ours;
}

void Log(const char *format, ...)
{
    char text[4096];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gLog.emplace_back(text);
}

std::string Escaped(const char *text, size_t length)
{
    std::string out;
    char code[8];
    for (size_t i = 0; i < length; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= ' ' && c < 0x7f && c != '\\') {
            out += char(c);
        } else {
            std::snprintf(code, sizeof code, "\\%02x", c);
            out += code;
        }
    }
    return out;
}

std::string ValueAt(lua_State *L, int index)
{
    char text[64];
    switch (const int type = On(&lua_type)(L, index)) {
    case LUA_TNONE: return "none";
    case LUA_TNIL: return "nil";
    case LUA_TBOOLEAN: return On(&lua_toboolean)(L, index) ? "true" : "false";
    case LUA_TNUMBER: std::snprintf(text, sizeof text, "%016llx", std::bit_cast<unsigned long long>(On(&lua_tonumber)(L, index))); return text;
    case LUA_TSTRING: {
        const char *const value = On(&lua_tostring)(L, index);
        return "'" + Escaped(value, On(&lua_strlen)(L, index)) + "'";
    }
    default: return On(&lua_typename)(L, type);
    }
}

std::string StackOf(lua_State *L)
{
    std::string out = "[";
    const int top = On(&lua_gettop)(L);
    for (int i = 1; i <= top; ++i) out += (i > 1 ? ", " : "") + ValueAt(L, i);
    return out + "]";
}

// The scripts' log(...): numbers by their bits.
int __cdecl LogArguments(lua_State *L)
{
    Log("%s", StackOf(L).c_str());
    return 0;
}

struct State {
    State()
    {
        L = On(&lua_open)();
        for (int (*const open)(lua_State *) : {&luaopen_base, &luaopen_table, &luaopen_io, &luaopen_string, &luaopen_math, &luaopen_debug})
            On(open)(L);
        On(&lua_settop)(L, 0);
        Define("log", &LogArguments);
        Define("_ALERT", &LogArguments); // where lua_dostring and its kin send their messages
    }
    ~State() { On(&lua_close)(L); }
    State(const State &) = delete;
    State &operator=(const State &) = delete;

    void Define(const char *name, lua_CFunction function)
    {
        On(&lua_pushstring)(L, name);
        On(&lua_pushcclosure)(L, function, 0);
        On(&lua_settable)(L, LUA_GLOBALSINDEX);
    }
    void Set(const char *name, const std::string &text)
    {
        On(&lua_pushstring)(L, name);
        On(&lua_pushlstring)(L, text.data(), text.size());
        On(&lua_settable)(L, LUA_GLOBALSINDEX);
    }
    void Run(const char *script, const char *name = "=script")
    {
        int status = On(&luaL_loadbuffer)(L, script, std::strlen(script), name);
        if (status == LUA_OK) status = On(&lua_pcall)(L, 0, LUA_MULTRET, 0);
        Log("status %d %s", status, StackOf(L).c_str());
        On(&lua_settop)(L, 0);
    }

    lua_State *L;
};

template <class Scenario> void Compare(difftest::Context &ctx, const char *label, Scenario &&scenario)
{
    std::vector<std::string> logs[2];
    for (const bool image : {true, false}) {
        ctx.Mark(label);
        gImage = image;
        gLog.clear();
        scenario();
        logs[image] = gLog;
        ++ctx.cases;
    }
    gImage = false;
    size_t i = 0;
    while (i < logs[0].size() && i < logs[1].size() && logs[0][i] == logs[1][i]) ++i;
    if (i < logs[0].size() || i < logs[1].size())
        ctx.Fail("%s: line %zu of %zu / %zu: the image's '%.180s', ours '%.180s'", label, i, logs[1].size(), logs[0].size(),
                 i < logs[1].size() ? logs[1][i].c_str() : "(end)", i < logs[0].size() ? logs[0][i].c_str() : "(end)");
    if (logs[0].empty()) ctx.Fail("%s: nothing was logged", label);
}

// ---- scripts ----

struct Script {
    const char *name;
    const char *text;
};
const Script kScripts[] = {
    {"numbers", R"lua(
        log(0.1, 0.2, 0.3, 0.7, 3.14159265358979, 1.05, 123456.789, 2.675, .5, 5., 1e10, 1E-10, 2.5e+3, 1e308, 1e-320, 1e400)
        log('0.35' + 0, ' 12.75 ' * 1, tonumber('0x10'), tonumber('1e'), tonumber('1e5x'), tonumber('inf'), tonumber('nan'), tonumber(''))
        log(tonumber('ff', 16), tonumber('777', 8), tonumber('zz', 36), tonumber('9', 8), tonumber('.'), tonumber('-.5'), tonumber('+7'))
        log(tostring(0.1), tostring(1e15), tostring(1e16), tostring(-0.0), tostring(1/3), tostring(2^53), 1/0 .. '', -1/0 .. '')
        log(7 / 2, -7 / 2, 2 ^ 0.5, 1 < 2, 'a' < 'b', 'a' < 'B', 'Z' < 'a', 10 == '10', 0 == -0)
    )lua"},
    {"strings", R"lua(
        log(string.format('%5.2f|%-8s|%08d|%x|%X|%q|%c|%e|%g|%i|%o|%u|%%', 3.14159, 'ab', 42, 255, 255, 'a "q"\n\0z', 65, 12345.678, 0.0001, 7, 8, 9))
        log(string.find('hello world', 'o w'), string.find('hello', 'l+'), string.find('a.b', '.', 1, true), string.find('key = value', '^(%w+)%s*=%s*(%w+)$'))
        log(string.gsub('hello world', '(%w+)', '<%1>'), string.gsub('abc', '%w', { a = 1 }.a), string.gsub('abc', '', '-'))
        log(string.gsub('$name is $age', '%$(%w+)', function(k) return ({ name = 'x', age = 3 })[k] end))
        for a, b in string.gfind('k1=v1, k2=v2', '(%w+)=(%w+)') do log(a, b) end
        log(string.gsub('THE (quick) fox', '%((%a+)%)', '%%%1'), string.find('f(a(b)c)d', '%b()'), string.find('  x', '%S'))
        log(string.rep('ab', 3), string.len('a\0b'), string.byte('A'), string.byte('abc', -1), string.char(72, 105), string.lower('ABC'), string.upper('abc'))
        log(string.sub('hello', 2, -2), string.sub('hello', -100, 100), string.sub('hello', 4, 2), 'a' .. 1 .. 2.5)
        log([[long
string]], 'esc\t\65\066\\', "it's")
    )lua"},
    {"tables", R"lua(
        local t = { 5, 2, 8, 1, 9, n = 5 }
        table.sort(t) log(table.concat(t, ','), table.getn(t))
        table.sort(t, function(a, b) return a > b end) log(table.concat(t, ',', 2, 4))
        table.insert(t, 7) table.insert(t, 1, 0) log(table.concat(t, ' '), table.remove(t), table.remove(t, 1), table.getn(t))
        table.setn(t, 2) log(table.getn(t))
        table.foreach({ 10, 20 }, function(k, v) log(k, v) end)
        table.foreachi({ 'a', 'b', 'c' }, function(i, v) log(i, v) if i == 2 then return 'stopped' end end)
        local big = {} for i = 1, 300 do big[i * 7] = i big['k' .. i] = i end
        for i = 1, 300, 2 do big[i * 7] = nil end
        local sum, count = 0, 0 for k, v in pairs(big) do sum = sum + v count = count + 1 end log(sum, count, next({}))
        local order = {} for k in pairs({ a = 1, b = 2, c = 3, 1, 2, 3, [1.5] = 1, [true] = 2 }) do table.insert(order, tostring(k)) end
        log(table.concat(order, ' '), unpack({ 1, 2, nil, 4 }))
        log(rawget(t, 1), rawset(t, 'x', 1) == t, rawequal(t, t), type(t))
    )lua"},
    {"functions", R"lua(
        local function va(...) return arg.n, arg[1], unpack(arg) end
        log(va(), va(nil), va(1, 2, 3))
        local function counter() local n = 0 return function() n = n + 1 return n end end
        local a, b = counter(), counter() log(a(), a(), b())
        local fs = {} for i = 1, 3 do fs[i] = function() return i end end log(fs[1](), fs[2](), fs[3]())
        local function fact(n) if n <= 1 then return 1 end return n * fact(n - 1) end log(fact(20))
        local function tail(n) if n == 0 then return 'end' end return tail(n - 1) end log(tail(100000))
        local env = { log = log } local f = loadstring('x = 5 log(x)') setfenv(f, env) f() log(x, env.x, getfenv(f) == env)
        do local i = 0 repeat i = i + 1 if i == 5 then break end until i > 10 log(i) end
        for i = 10, 1, -3 do log(i) end for i = 0.1, 0.5, 0.1 do log(i) end
    )lua"},
    {"metatables", R"lua(
        local mt = {} mt.__index = function(t, k) return k .. '!' end
        for _, op in { 'add', 'sub', 'mul', 'div', 'pow', 'unm', 'concat', 'eq', 'lt', 'le', 'call' } do
            mt['__' .. op] = function(a, b) log(op, type(a), type(b)) return op end
        end
        mt.__tostring = function() return 'an object' end
        local x, y = setmetatable({}, mt), setmetatable({}, mt)
        log(x + 1, 1 - x, x * y, x / 2, x ^ 2, -x, x .. 'a', 'a' .. x, x == y, x < y, x <= y, x > y, x('arg'), x.field, tostring(x))
        mt.__newindex = function(t, k, v) rawset(t, k, v * 2) end x.n = 4 log(x.n)
        mt.__metatable = 'locked' log(getmetatable(x), pcall(setmetatable, x, {}))
        log(getmetatable('text'), pcall(function() return {} < {} end))
    )lua"},
    {"errors", R"lua(
        log(pcall(error, 'plain')) log(pcall(error, { 1 })) log(pcall(error)) log(pcall(error, 'at 2', 2)) log(pcall(error, 'none', 0))
        log(pcall(function() local t t.x = 1 end)) log(pcall(function() undefined() end)) log(pcall(function() return 'a' + 1 end))
        log(pcall(function() return {} .. 'x' end)) log(pcall(function() local a = {} a.b.c() end)) log(pcall(string.rep))
        log(pcall(string.find, 'a', '(')) log(pcall(string.find, 'a', '%')) log(pcall(string.find, 'a', '[a')) log(pcall(string.format, '%d', 'x'))
        log(pcall(setmetatable, 1, {})) log(pcall(string.char, 256)) log(pcall(table.concat, { {} }))
        log(xpcall(function() error('deep') end, function(m) return debug.traceback('handled: ' .. m) end))
        log(xpcall(function() error('first') end, function(m) error('second') end))
        local function forever() return 1 + forever() end local ok, message = pcall(forever) log(ok, message)
        local nested = string.rep('string.gsub("a", "a", function() ', 220) .. string.rep(' end)', 220) log(loadstring(nested))
        local deep deep = function() return string.gsub('a', 'a', deep) end log(pcall(deep))
        log(assert(1, 'unused')) log(pcall(assert, false)) log(pcall(assert, nil, 'message'))
        for _, bad in { 'x =', 'for', 'if x then', 'x = = 1', '"open', '[[open', 'x = 1e+', "x = 'a\nb'", 'break', 'local a <const>', 'f() = 1', 'return return', 'x = }', '\1', 'x = "\\300"' } do log(loadstring(bad, '=bad')) end
        log(loadstring('x =', '@file.lua')) log(loadstring('x =')) log(loadstring('\n\n\nx = = 1\nlong text of a chunk that is cut where it is shown, since it is very long'))
    )lua"},
    {"coroutines", R"lua(
        local co = coroutine.create(function(a, b)
            log('in', a, b, coroutine.status(co or {} and coroutine.create(function() end)))
            local c = coroutine.yield(a + b) log('again', c)
            local d, e = coroutine.yield() log(d, e) error('inside')
        end)
        log(coroutine.status(co), coroutine.resume(co, 1, 2)) log(coroutine.resume(co, 'c')) log(coroutine.resume(co, nil, false))
        log(coroutine.status(co), coroutine.resume(co))
        local gen = coroutine.wrap(function() for i = 1, 3 do coroutine.yield(i) end return 'done' end)
        log(gen(), gen(), gen(), gen()) log(pcall(gen))
        log(pcall(coroutine.yield, 1)) log(pcall(coroutine.wrap(function() string.gsub('a', 'a', function() coroutine.yield() end) end)))
        log(coroutine.resume(coroutine.create(function() return pcall(coroutine.yield, 1) end)))
    )lua"},
    {"lines of a coroutine with a hook", R"lua(
        -- (bug 5.0-5: the line information read an instruction pointer a yield had left behind)
        local lines = {}
        local function g(x) coroutine.yield(x) end
        local function f(i)
            debug.sethook(function(event, line) table.insert(lines, event .. tostring(line)) end, 'crl')
            for j = 1, 6 do g(i + j) end
        end
        local co = coroutine.wrap(f)
        co(10) pcall(co) pcall(co) log(table.concat(lines, ' '))
        local where = coroutine.wrap(function() coroutine.yield() local t = nil
            t.x = 1 end)
        where() log(pcall(where))
    )lua"},
    {"debug", R"lua(
        local function f(a, b) local c = 3 local i = debug.getinfo(1, 'nSlu')
            log(i.name, i.namewhat, i.what, i.short_src, i.source, i.currentline, i.linedefined, i.nups)
            log(debug.getlocal(1, 1)) log(debug.getlocal(1, 3)) log(debug.setlocal(1, 1, 'new'), a) log(debug.getlocal(1, 50)) log(debug.traceback('trace')) end
        f('first') log(debug.getinfo(print).what, debug.getinfo(99))
        local up = 5 local function g() return up end log(debug.getupvalue(g, 1)) log(debug.setupvalue(g, 1, 6), g())
        log(debug.gethook())
    )lua"},
    {"collector", R"lua(
        local weak = setmetatable({}, { __mode = 'v' }) weak[1] = {} weak[2] = 'text' weak.k = {} local kept = {} weak[3] = kept
        local keys = setmetatable({}, { __mode = 'k' }) keys[{}] = 1 keys[kept] = 2
        collectgarbage() log(weak[1], weak[2], weak.k, weak[3] == kept) local n = 0 for _ in pairs(keys) do n = n + 1 end log(n)
        for i = 1, 3 do local proxy = newproxy(true) getmetatable(proxy).__gc = function() log('collected', i) end end
        collectgarbage() log(gcinfo()) collectgarbage(500) local count, threshold = gcinfo() log(threshold)
        for i = 1, 20000 do local t = { i, tostring(i) } end log((gcinfo()) < 1000)
    )lua"},
    {"math", R"lua(
        for _, f in { 'sin', 'cos', 'tan', 'asin', 'acos', 'atan', 'exp', 'log', 'log10', 'sqrt', 'floor', 'ceil', 'abs', 'deg', 'rad', 'frexp' } do
            log(f, math[f](0.3), math[f](1), pcall(math[f], -0.7))
        end
        log(math.atan2(1, -2), math.mod(-7, 3), math.mod(7.5, 2), math.pow(2, 10), math.ldexp(0.5, 4), math.max(1, 5, 3), math.min(4, 2, 8), math.pi)
        math.randomseed(42) log(math.random(), math.random(10), math.random(5, 7), pcall(math.random, 0))
    )lua"},
    {"os", R"lua(
        log(os.date('!%Y-%m-%d %H:%M:%S', 0), os.date('!*t', 86400).day, os.difftime(5, 3), os.setlocale('C'), os.setlocale(nil), os.setlocale('nowhere'))
        log(_VERSION, os.getenv('TS2_NO_SUCH_VARIABLE'))
        log(type(require), loadlib, type(print))
    )lua"},
};

DIFF_TEST(Lua50_Scripts, 0xc7e3a0)
{
    luafx::PrepareImageStdio(ctx);
    for (const Script &script : kScripts) {
        Compare(ctx, script.name, [&] {
            State state;
            state.Run(script.text);
            // The compiled form, byte for byte.
            state.Set("text", script.text);
            state.Run("local code = string.dump(loadstring(text, '=script')) log(code) log(loadstring(code) ~= nil)");
        });
    }
    Compare(ctx, "compat.lua", [&] {
        State state;
        state.Run(lua_compat_text, "=compat");
        state.Run("local t = {} tinsert(t, 'b') tinsert(t, 1, 'a') log(getn(t), t[1], strsub('hello', 2, 3), format('%d', 5), type(dofile), rawgettable({ 7 }, 1))");
    });
}

DIFF_TEST(Lua50_Files, 0xc868c0)
{
    luafx::PrepareImageStdio(ctx);
    const std::string folder = std::filesystem::path(difftest::SandboxDir()).string();
    Compare(ctx, "files", [&] {
        State state;
        state.Set("folder", folder);
        // What names the folder is left out of the log: the answers and the messages behind it.
        state.Run(R"lua(
            local path = folder .. 'lua50.txt'
            local function tell(...) for i = 1, arg.n do if type(arg[i]) == 'string' then
                local at, stop = string.find(arg[i], folder, 1, true) if at then arg[i] = string.sub(arg[i], stop + 1) end end end log(unpack(arg)) end
            local f = io.open(path, 'w') log(io.type(f), f:write('one\n', 2, ' 3.5 -4e2 x\nlast line')) f:close() log(io.type(f), pcall(f.write, f, 'x'))
            f = io.open(path) log(f:read(), f:read('*n', '*n', '*n', '*n')) log(f:read('*l')) log(f:read(4), f:read(0), f:read('*a'), f:read('*a'), f:read(0), f:read())
            log(f:seek('set', 2), f:read(3), f:seek(), f:seek('end')) f:close()
            for line in io.lines(path) do log(line) end
            tell(pcall(io.lines, folder .. 'missing')) tell(io.open(folder .. 'missing'))
            io.output(path) io.write('return ', 1, ', "two"') io.close() log(io.input(path) ~= nil, io.read('*a')) io.close(io.input()) log(pcall(io.read))
            log(dofile(path)) log(dofile(path, 'extra'))   -- (bug 5.0-10: a value too many)
            f = io.open(path) log(pcall(f.close)) f:close() -- (bug 5.0-3: close without the file)
            f = io.open(path, 'w') f:write('#!shell line\nx = = 1') f:close() tell(loadfile(path)) tell(pcall(dofile, path)) tell(loadfile(folder .. 'missing'))
            f = io.open(path, 'wb') f:write(string.dump(function() return 'compiled' end)) f:close() log(dofile(path))
            log(os.rename(path, path .. '2'), os.remove(path .. '2')) tell(os.remove(path))
        )lua");
        lua_State *const L = state.L;
        const std::string path = folder + "lua50.lua";
        state.Set("path", path);
        state.Run("local f = io.open(path, 'w') f:write('return 5, ...') f:close()");
        Log("lua_dofile %d", On(&lua_dofile)(L, path.c_str()));
        On(&lua_settop)(L, 0);
        state.Run("local f = io.open(path, 'w') f:write('return 5, nil, {}') f:close()");
        Log("lua_dofile %d", On(&lua_dofile)(L, path.c_str()));
        Log("%s", StackOf(L).c_str());
        On(&lua_settop)(L, 0);
        Log("luaL_loadfile %d", On(&luaL_loadfile)(L, path.c_str()));
        On(&lua_call)(L, 0, 2);
        Log("%s", StackOf(L).c_str());
        On(&lua_settop)(L, 0);
        state.Run("log(os.remove(path))");
    });
}

// ---- the C API ----

int __cdecl AddUpvalue(lua_State *L)
{
    On(&lua_pushnumber)(L, On(&lua_tonumber)(L, 1) + On(&lua_tonumber)(L, lua_upvalueindex(1)));
    return 1;
}
int __cdecl RaiseTypeError(lua_State *L) { return On(&luaL_typerror)(L, 2, "a number of things"); }
int __cdecl RaiseFormatted(lua_State *L) { return On(&luaL_error)(L, "%s, %d, %f, %c, %%", "text", 42, 2.5, 'x'); }
int __cdecl CheckTable(lua_State *L) { On(&luaL_checktype)(L, 1, LUA_TTABLE); return 0; }
int __cdecl YieldTop(lua_State *L) { return On(&lua_yield)(L, On(&lua_gettop)(L)); }

// Reserves room on its stack, has the garbage collected, and only then fills it (bug 5.0-4: the collector took the room back).
int __cdecl FillAfterCollecting(lua_State *L)
{
    constexpr int kRoom = 2000; // (a C function may have LUA_MAXCSTACK, 2048)
    if (!On(&lua_checkstack)(L, kRoom)) return 0;
    for (int i = 0; i < 4; ++i) On(&lua_setgcthreshold)(L, 0); // each collection may halve the stack
    for (int i = 0; i < kRoom; ++i) On(&lua_pushnumber)(L, i);
    double sum = 0;
    for (int i = 1; i <= On(&lua_gettop)(L); ++i) sum += On(&lua_tonumber)(L, i);
    On(&lua_settop)(L, 0);
    On(&lua_pushnumber)(L, sum);
    return 1;
}

const char *__cdecl ReadInPieces(lua_State *, void *data, size_t *size)
{
    const char *&rest = *static_cast<const char **>(data);
    const char *const piece = rest;
    *size = std::min<size_t>(std::strlen(rest), 5);
    rest += *size;
    return *size ? piece : nullptr;
}

DIFF_TEST(Lua50_Api, 0xc7da60)
{
    luafx::PrepareImageStdio(ctx);
    Compare(ctx, "stack and values", [&] {
        State state;
        lua_State *const L = state.L;
        On(&lua_pushnumber)(L, 1.5);
        On(&lua_pushstring)(L, "12");
        On(&lua_pushstring)(L, nullptr);
        On(&lua_pushlstring)(L, "a\0b", 3);
        On(&lua_pushboolean)(L, 7);
        On(&lua_pushlightuserdata)(L, reinterpret_cast<void *>(uintptr_t(0x1234)));
        On(&lua_newtable)(L);
        On(&lua_pushcclosure)(L, &AddUpvalue, 0);
        On(&lua_newuserdata)(L, 24);
        lua_State *const thread = On(&lua_newthread)(L);
        On(&lua_pushnil)(L);
        for (int i = 1; i <= 12; ++i) {
            const void *const user = On(&lua_touserdata)(L, i);
            Log("%d: %s number %d string %d C function %d (it %d) userdata %d (%s) thread %d (it %d) length %u pointer %d", i,
                On(&lua_typename)(L, On(&lua_type)(L, i)), On(&lua_isnumber)(L, i), On(&lua_isstring)(L, i), On(&lua_iscfunction)(L, i),
                On(&lua_tocfunction)(L, i) == &AddUpvalue, On(&lua_isuserdata)(L, i),
                !user ? "null" : reinterpret_cast<uintptr_t>(user) == 0x1234 ? "ours" : "its own", On(&lua_tothread)(L, i) != nullptr,
                On(&lua_tothread)(L, i) == thread, unsigned(On(&lua_strlen)(L, i)), On(&lua_topointer)(L, i) != nullptr);
        }
        On(&lua_pushvalue)(L, 2);
        On(&lua_insert)(L, 1);
        On(&lua_remove)(L, 3);
        On(&lua_pushnumber)(L, 9);
        On(&lua_replace)(L, 2);
        Log("%s", StackOf(L).c_str());
        On(&lua_xmove)(L, thread, 3);
        Log("%s and %s", StackOf(L).c_str(), StackOf(thread).c_str());
        On(&lua_settop)(L, 2);
        Log("equal %d %d %d, raw %d %d, less %d %d", On(&lua_equal)(L, 1, 2), On(&lua_equal)(L, 1, 1), On(&lua_equal)(L, 1, 9),
            On(&lua_rawequal)(L, 1, 1), On(&lua_rawequal)(L, 1, 2), On(&lua_lessthan)(L, 1, 1), On(&lua_lessthan)(L, 1, 9));
        On(&lua_settop)(L, 0);
        On(&lua_pushnumber)(L, 3);
        On(&lua_pushnumber)(L, 4);
        Log("less %d %d", On(&lua_lessthan)(L, 1, 2), On(&lua_lessthan)(L, 2, 1));
        On(&lua_pushstring)(L, " and ");
        On(&lua_insert)(L, 2);
        On(&lua_concat)(L, 3);
        On(&lua_concat)(L, 0);
        On(&lua_pushfstring)(L, "%s %d %f %c %%", "text", -5, 0.25, 'c');
        Log("%s", StackOf(L).c_str());
    });
    Compare(ctx, "tables", [&] {
        State state;
        lua_State *const L = state.L;
        On(&lua_newtable)(L);
        On(&lua_pushstring)(L, "key");
        On(&lua_pushnumber)(L, 5);
        On(&lua_settable)(L, 1);
        On(&lua_pushnumber)(L, 2);
        On(&lua_pushstring)(L, "two");
        On(&lua_rawset)(L, 1);
        On(&lua_pushstring)(L, "one");
        On(&lua_rawseti)(L, 1, 1);
        On(&lua_pushstring)(L, "key");
        On(&lua_gettable)(L, 1);
        On(&lua_pushnumber)(L, 2);
        On(&lua_rawget)(L, 1);
        On(&lua_rawgeti)(L, 1, 1);
        Log("%s", StackOf(L).c_str());
        On(&lua_settop)(L, 1);
        On(&lua_pushnil)(L);
        while (On(&lua_next)(L, 1)) {
            Log("%s", StackOf(L).c_str());
            On(&lua_settop)(L, -2);
        }
        Log("metatable %d", On(&lua_getmetatable)(L, 1));
        On(&lua_newtable)(L);
        Log("set %d", On(&lua_setmetatable)(L, 1));
        Log("metatable %d %s", On(&lua_getmetatable)(L, 1), StackOf(L).c_str());
        On(&lua_settop)(L, 1);
        On(&lua_getfenv)(L, 1);
        Log("environment %s", StackOf(L).c_str());
        On(&lua_settop)(L, 1);
        Log("set %d", On(&lua_setfenv)(L, 1));
        On(&lua_settop)(L, 0);
        for (const char *const value : {"first", "second", "third"}) {
            On(&lua_pushstring)(L, value);
            Log("reference %d", On(&luaL_ref)(L, LUA_REGISTRYINDEX));
        }
        On(&luaL_unref)(L, LUA_REGISTRYINDEX, 2);
        On(&lua_pushnil)(L);
        Log("reference to nil %d", On(&luaL_ref)(L, LUA_REGISTRYINDEX));
        On(&lua_pushstring)(L, "fourth");
        Log("reference %d", On(&luaL_ref)(L, LUA_REGISTRYINDEX));
    });
    Compare(ctx, "calls", [&] {
        State state;
        lua_State *const L = state.L;
        On(&lua_pushnumber)(L, 10);
        On(&lua_pushcclosure)(L, &AddUpvalue, 1);
        On(&lua_pushnumber)(L, 5);
        On(&lua_call)(L, 1, 1);
        Log("%s", StackOf(L).c_str());
        for (const lua_CFunction raise : {&RaiseTypeError, &RaiseFormatted, &CheckTable}) {
            On(&lua_settop)(L, 0);
            On(&lua_pushcclosure)(L, raise, 0);
            Log("%d", On(&lua_pcall)(L, 0, 0, 0));
            Log("%s", StackOf(L).c_str());
        }
        On(&lua_settop)(L, 0);
        On(&lua_pushcclosure)(L, &FillAfterCollecting, 0);
        Log("%d", On(&lua_pcall)(L, 0, 1, 0));
        Log("%s", StackOf(L).c_str());
        On(&lua_settop)(L, 0);
        const char *text = "log('loaded in pieces') return 1, 2";
        Log("lua_load %d", On(&lua_load)(L, &ReadInPieces, &text, "=pieces"));
        On(&lua_call)(L, 0, 1);
        Log("%s", StackOf(L).c_str());
        On(&lua_settop)(L, 0);
        Log("lua_dostring %d", On(&lua_dostring)(L, "log('a string') return 1"));
        Log("lua_dobuffer %d %s", On(&lua_dobuffer)(L, "return 'cut' here", 12, "=buffer"), StackOf(L).c_str());
        On(&lua_settop)(L, 0);
        Log("collector %d, %d", On(&lua_getgccount)(L), On(&lua_getgcthreshold)(L));
        On(&lua_setgcthreshold)(L, 1234);
        Log("collector %d, %d", On(&lua_getgccount)(L), On(&lua_getgcthreshold)(L));
        lua_Debug record;
        Log("lua_getstack %d", On(&lua_getstack)(L, 0, &record));
    });
    Compare(ctx, "threads", [&] {
        State state;
        lua_State *const L = state.L;
        state.Define("yield", &YieldTop);
        lua_State *const thread = On(&lua_newthread)(L);
        // The host's word: apart for each thread, and the library leaves it alone.
        nGZLua5::UserStateOf(L).thread = reinterpret_cast<cIGZLua5Thread *>(uintptr_t(0x1111));
        nGZLua5::UserStateOf(thread).thread = reinterpret_cast<cIGZLua5Thread *>(uintptr_t(0x2222));
        Log("main state %d", thread->global->mainThread == L);
        const char *const text = "log('in the thread') local a, b = yield(1, 2) log(a, b) return 'over'";
        On(&luaL_loadbuffer)(thread, text, std::strlen(text), "=thread");
        Log("lua_resume %d %s", On(&lua_resume)(thread, 0), StackOf(thread).c_str());
        lua_Debug record;
        Log("lua_getstack %d", On(&lua_getstack)(thread, 0, &record));
        On(&lua_settop)(thread, 0);
        On(&lua_pushstring)(thread, "resumed");
        Log("lua_resume %d %s", On(&lua_resume)(thread, 1), StackOf(thread).c_str());
        On(&lua_setgcthreshold)(L, 0);
        Log("user words %x %x", unsigned(reinterpret_cast<uintptr_t>(nGZLua5::ThreadOf(L))), unsigned(reinterpret_cast<uintptr_t>(nGZLua5::ThreadOf(thread))));
    });
    for (const HookSpec *hook : RegisteredHooks())
        if (std::strncmp(hook->name, "Lua50_", 6) == 0 && !gUsed.contains(hook->name) && std::strcmp(hook->name, "Lua50_lua_dofile") &&
            std::strcmp(hook->name, "Lua50_luaL_loadfile"))
            ctx.Fail("no scenario calls %s", hook->name);
}

DIFF_TEST(Lua50_CompatibilityText, 0xc878f0)
{
    const char *const image = *ctx.image.At<const char *>(0x1085d0c);
    ++ctx.cases;
    if (std::strcmp(image, lua_compat_text) != 0) ctx.Fail("etc/compat.lua is not the image's text (%zu / %zu characters)", std::strlen(image), std::strlen(lua_compat_text));
}

// ---- EA's functions ----

DIFF_TEST(GZLua5_StringToNumber, 0xc93250)
{
    const auto original = ctx.Original<double(__cdecl *)(const char *, char **)>(0xc93250);
    const auto check = [&](const std::string &text) {
        char *ends[2] = {nullptr, nullptr};
        const double values[2] = {original(text.c_str(), &ends[0]), GZLua5_StringToNumber(text.c_str(), &ends[1])};
        ++ctx.cases;
        if (std::bit_cast<uint64_t>(values[0]) != std::bit_cast<uint64_t>(values[1]) || ends[0] != ends[1])
            ctx.Fail("'%s': %.17g after %d by the original, %.17g after %d by ours", text.c_str(), values[0], int(ends[0] - text.c_str()), values[1],
                     int(ends[1] - text.c_str()));
    };
    for (const char *text : {"", " ", "0", "-0", "+0", "5", "-5", "+5", "--5", "+-5", "- 5", ".", "-.", ".5", "-.5", "5.", "5..", "5.5.5", "0.1", "0.35", "1.05",
                             "e5", ".e5", "1e", "1e+", "1e-", "1ee5", "1e5", "1E5", "1e+5", "1e-5", "1e--5", "1e5.5", "1e0", "1e308", "1e309", "1e-308", "1e-320", "1e-400",
                             "0e400", "0e-400", "0x10", "inf", "nan", "INF", " \t\n\v\f\r12", "1 2", "12abc", "1f", "1/", "1:", "123456789012345678901234567890",
                             "0.000000000000000000000000000001", "-1.7976931348623157e308", "3.14159265358979323846", "1,5", "/5", ":5", "1./", "1.:", "1e5/", "1e5:", "1e/", "1e:"})
        check(text);
    for (int c = 1; c < 256; ++c) // every byte before, inside and after a number
        for (const char *shape : {"?12", "1?2", "12?", "1.?5", "1e?5"}) {
            std::string text(shape);
            text[text.find('?')] = char(c);
            check(text);
        }
    std::mt19937 random(0xc93250);
    const auto below = [&](unsigned n) { return unsigned(random() % n); };
    const auto digits = [&](unsigned most) {
        std::string out;
        for (unsigned n = below(most + 1); n; --n) out += char('0' + below(10));
        return out;
    };
    for (int i = 0; i < 40000; ++i) {
        std::string text(below(3), ' ');
        text += std::string(1, "+-  0"[below(5)]);
        text += digits(12);
        if (below(3)) text += "." + digits(18);
        if (!below(3)) text += std::string(1, "eE"[below(2)]) + (below(3) ? std::string(1, "+-"[below(2)]) : "") + digits(3);
        if (!below(4)) text += 'x';
        check(text);
    }
}

DIFF_TEST(GZLua5_Allocation, 0xc87e80)
{
    const auto reallocate = ctx.Original<void *(__cdecl *)(void *, size_t, size_t)>(0xc87e80);
    const auto release = ctx.Original<void(__cdecl *)(void *, size_t)>(0xc87ea0);
    for (const size_t from : {size_t(0), size_t(1), size_t(16), size_t(5000)}) {
        for (const size_t to : {size_t(1), size_t(24), size_t(9000)}) {
            for (const bool image : {true, false}) {
                const char *const side = image ? "the original" : "ours";
                difftest::AllocationCounter counter;
                const auto grow = image ? reallocate : &nGZLua5::Reallocate;
                char *block = nullptr;
                if (from) {
                    block = static_cast<char *>(grow(nullptr, 0, from));
                    for (size_t i = 0; i < from; ++i) block[i] = char(i * 7 + 1);
                }
                block = static_cast<char *>(grow(block, from, to));
                bool kept = block != nullptr;
                for (size_t i = 0; kept && i < (std::min)(from, to); ++i) kept = block[i] == char(i * 7 + 1);
                const long long blocks = counter.Blocks(), bytes = counter.Bytes();
                (image ? release : &nGZLua5::Free)(block, to);
                (image ? release : &nGZLua5::Free)(nullptr, 0);
                const long long after = counter.Blocks();
                counter.Stop();
                ++ctx.cases;
                if (!kept) ctx.Fail("%s: %zu to %zu bytes: the contents are not kept", side, from, to);
                if (blocks != 1 || bytes != static_cast<long long>(to)) ctx.Fail("%s: %zu to %zu bytes: %lld blocks, %lld bytes", side, from, to, blocks, bytes);
                if (after != 0) ctx.Fail("%s: %zu to %zu bytes: %lld blocks left", side, from, to, after);
            }
        }
    }
}

} // namespace
