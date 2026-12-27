// Differential tests for Lua 4's tags on Lua 5 (src/gz/cGZLua5TagMethods.cpp) and the thread's slots for them (91 to 99 of
// cIGZLua5Thread). How the two sides run: gz_lua5_fixture.h.
//
// Narrowed (also in its row, db/status/cGZLua5.jsonl): no UnboxUserTag (0xc79ca0) of a value that is no userdata (the
// original reads through ToUserData's null, 0xc79cca and 0xc79ceb, as ours does), nor of a userdata under four bytes. And at
// single precision SetTagMethod (0xc87be0) is given no unknown event: Lua's longjmp out of lua_rawset (called at 0xc87c74)
// skips its SetFpuPrecision at 0xc87ca4, where our scope restores single; scripts run at double precision only.
//
// Functions under test:
//   0xc77640 CloneTag, 0xc77770 CopyTagMethods, 0xc77e00 GetTagMethod, 0xc78930 NewTag, 0xc78fa0 PushUserTag,
//   0xc796e0 SetTag, 0xc79730 SetTagMethod, 0xc79910 GetTag, 0xc79ca0 UnboxUserTag, 0xc87320 CopyTagMethods,
//   0xc87440 GetTagMethod, 0xc87510 Globals, 0xc87560 MetatableField, 0xc87890 NewTag, 0xc878f0 InstallLua4Compatibility,
//   0xc879f0 PushTagMetatable, 0xc87ad0 PushTagTable, 0xc87b70 SetTag, 0xc87be0 SetTagMethod, 0xc87cc0 Tag,
//   0xc87d60 PushTaggedPointer, 0xc87e10 SetTagOfTop.
#include "gz_lua5_fixture.h"

#include <functional>
#include <initializer_list>

namespace {

using namespace luafx;

constexpr uint32_t kWithTags = Interpreter::kEverything;

DIFF_TEST(GZLua5Tags_Scripts, 0xc878f0)
{
    World world(ctx);
    Compare(world, "tag scripts", [&](World &) {
        Interpreter lua(kWithTags);
        lua.Run(R"(
            local a, b = newtag(), newtag()
            log(a, b, newtag('ignored', 2))
            local t = {}
            log(tag(t), tag(5), tag('text'), tag(nil), tag(), tag(t, 'more'), tag(setmetatable({}, {}))) -- strings carry no metatable
            log(settag(t, a) == t, tag(t))
            log(settag(t, b, 'ignored') == t, tag(t), tag(t, 'more'))
            log(gettagmethod(a, 'index'), gettagmethod(a, 'add'), gettagmethod(77, 'add'), gettagmethod(a, nil), gettagmethod(a))
            log(settagmethod(b, 'index', function(_, k) return 'no ' .. k end))
            log(t.field)
            log(gettagmethod(b, 'index', 'more') == gettagmethod(b, 'index'))
            log(type(gettagmethod(b, 'index')), gettagmethod(b, 'index') == gettagmethod(b, 'gettable'))
            log(type(settagmethod(b, 'gettable', function(_, k) return 'other ' .. k end)))
            log(t.field)
            log(settagmethod(b, 'settable', function(self, k, v) rawset(self, k, v * 2) end))
            t.x = 4
            log(rawget(t, 'x'))
            log(settagmethod(b, 'function', function(self, x) return 'called', x end))
            log(t(1))
            log(settagmethod(b, 'concat', function(x, y) return type(x) .. type(y) end))
            log(t .. 'x')
            log(settagmethod(b, 'index', nil) ~= nil, gettagmethod(b, 'index'))
            log(t.field)
            for _, event in { 'index', 'gettable', 'newindex', 'settable', 'gc', 'add', 'sub', 'mul', 'div', 'pow', 'unm', 'le', 'concat', 'function' } do
                local f = function() end
                log(event, settagmethod(a, event, f), gettagmethod(a, event) == f)
            end
            for _, event in { 'lt', 'getglobal', 'setglobal', '', 'Index', 5 } do
                log(event, pcall(settagmethod, a, event, log))
                log(gettagmethod(a, event))
            end
            log(pcall(settagmethod, a, nil, log))
            log(pcall(settagmethod, a, {}, log))
            log(pcall(settag, t))
            log(tag(t))
            log(pcall(settag, 5, a))
            log(pcall(settag))
            log(pcall(settag, t, 'text'))
            log(tag(t))
            local c = newtag()
            log(copytagmethods(c, a), copytagmethods(c, 1000), copytagmethods(1001, c), copytagmethods('12', c), copytagmethods(c))
            for _, to in { c, 1001, 12 } do
                for _, event in { 'add', 'index', 'concat' } do log(to, event, gettagmethod(to, event) == gettagmethod(a, event)) end
            end
            local u = settag({}, c)
            log(tag(u))
            log(globals() == _G, globals(1) == _G)
            -- a metatable whose tag is no number, and one with a text number
            log(settag({}, -5) and tag(settag({}, -5)), tag(settag({}, 2.9)), tag(settag({}, 0)))
            log(strlen('Lua 4'), strsub('Lua 4', 5), getn({1, 2}))
        )");
        // One counter for all interpreters.
        Interpreter second(kWithTags);
        second.Run("log(newtag())");
        lua.Run("log(newtag())");
    });
    Compare(world, "single precision", [&](World &) {
        Interpreter lua(kWithTags);
        lua.RunAtSinglePrecision(R"(
            local a, b, t = newtag(), newtag(), {}
            log(a, b, tag(t), settag(t, a) == t, tag(t))
            log(settagmethod(a, 'index', function(_, k) return k end), type(gettagmethod(a, 'index')), gettagmethod(a, 'add'), t.field)
            log(copytagmethods(b, a), gettagmethod(b, 'index') == gettagmethod(a, 'index'), globals() == _G)
        )");
    });
}

DIFF_TEST(GZLua5Tags_FailedInstallation, 0xc878f0)
{
    World world(ctx);
    Compare(world, "failed installation", [&](World &) {
        // Without the math library's table the compatibility script fails: no tag functions.
        for (const uint32_t flags : {0x40u, 0x7eu & ~uint32_t(cIGZLua5::kOpenMath), 0x7eu & ~uint32_t(cIGZLua5::kOpenString), 0x7eu & ~uint32_t(cIGZLua5::kOpenIo)}) {
            Interpreter lua(flags);
            Log("%x", flags);
            lua.Run("log(tag, settag, settagmethod, gettagmethod, newtag, copytagmethods, globals)");
        }
        Interpreter lua(0x3e);
        const auto install = OfSide<bool(__cdecl *)(cIGZLua5 *)>(0xc878f0, &nGZLua5::InstallLua4Compatibility);
        Log("installed %d", install(lua.lua5));
        lua.main->Register(&LogArguments, "log"); // (the script names math.log so)
        lua.Run("log(tag, settag, settagmethod, gettagmethod, newtag, copytagmethods, globals)");
        LogCountsOf(lua.lua5);
        lua.main->DoString("string = nil");
        Log("installed %d", install(lua.lua5));
        lua.Stack("after");
        LogCountsOf(lua.lua5);
        lua.main->SetTop(0);
    });
}

DIFF_TEST(GZLua5Tags_Slots, 0xc77cd0)
{
    World world(ctx);
    for (const uint32_t flags : {0x3eu, kWithTags}) {
        Compare(world, "tag slots", [&](World &) {
            Interpreter lua(flags);
            lua.main->LoadString("return 1");
            cIGZLua5Thread *created = nullptr;
            lua.lua5->CreateThread(&created, 0, cGZLua5Thread::kClsid);
            created->SetTop(0);
            for (cIGZLua5Thread *t : {lua.main, created}) {
                lua_State *const L = t->GetLuaState();
                const auto stack = [&](const char *what) { Log("%s: %s", what, StackOf(L).c_str()); };
                const int32_t a = t->NewTag();
                const int32_t b = t->NewTag();
                Log("NewTag %d %d", a, b); stack("NewTag");
                // With something on the stack the answer is what is at the bottom.
                for (const double bottom : {41.0, 0.0, -3.0}) {
                    t->PushNumber(bottom);
                    t->PushString("top");
                    const int32_t tag = t->NewTag();
                    Log("NewTag over %g: %d", bottom, tag); stack("NewTag");
                    t->SetTop(0);
                }
                const int32_t c = t->NewTag();

                t->NewTable();
                Log("GetTag %d", t->GetTag(1)); stack("GetTag");
                t->SetTag(a); stack("SetTag");
                Log("GetTag %d", t->GetTag(1)); stack("GetTag");
                Log("GetTag from the top %d", t->GetTag(-1)); stack("GetTag");
                t->PushNumber(7);
                Log("GetTag of the second %d", t->GetTag(-2)); stack("GetTag");
                // Above the top lua_pushvalue takes what the slot holds, and Lua leaves new slots as the heap gave them: nils first.
                t->SetTop(9); t->SetTop(2);
                Log("GetTag of a number %d, of nothing %d", t->GetTag(2), t->GetTag(9)); stack("GetTag");
                t->SetTag(b); stack("SetTag on a number"); // Lua ignores it
                t->SetTop(0);
                t->NewTable(); t->SetTag(0);
                Log("GetTag, tag 0: %d", t->GetTag(1)); stack("GetTag");
                t->SetTop(0);

                t->PushString("below"); t->PushCClosure(&LogArguments, 0);
                t->SetTagMethod(a, "add"); stack("SetTagMethod");
                t->PushCClosure(&LogArguments, 0);
                t->SetTagMethod(a, "lt"); stack("SetTagMethod, unknown");
                t->PushCClosure(&LogArguments, 0);
                t->SetTagMethod(a, nullptr); stack("SetTagMethod, null");
                t->GetTagMethod(a, "add"); stack("GetTagMethod");
                t->GetTagMethod(a, "sub"); stack("GetTagMethod, none");
                t->GetTagMethod(b, "add"); stack("GetTagMethod, no methods");
                t->GetTagMethod(a, "lt"); stack("GetTagMethod, unknown");
                t->GetTagMethod(a, nullptr); stack("GetTagMethod, null");
                t->SetTop(0);

                Log("CopyTagMethods %d", t->CopyTagMethods(b, a)); stack("CopyTagMethods");
                t->GetTagMethod(b, "add"); stack("copied");
                t->SetTop(0);
                const int32_t d = t->CloneTag(a);
                Log("CloneTag %d", d); stack("CloneTag");
                t->GetTagMethod(d, "add"); stack("cloned");
                t->SetTop(0);
                Log("CloneTag of no methods %d", t->CloneTag(c));

                t->PushString("below");
                t->PushUserTag(&gKeep, a); stack("PushUserTag");
                Log("tag %d, unboxed %d %d", t->GetTag(-1), t->UnboxUserTag(2) == &gKeep, t->UnboxUserTag(-1) == &gKeep);
                t->PushUserTag(nullptr, b);
                Log("tag %d, unboxed null %d", t->GetTag(-1), t->UnboxUserTag(-1) == nullptr);
                Log("light user data %d", (t->PushLightUserData(&t), t->UnboxUserTag(-1) == t));
                t->SetTop(0);
            }
            created->Release();
        });
    }
}

// The script functions called from C, so with their whole stack in sight, and what SetTagMethod leaves in the registry.
DIFF_TEST(GZLua5Tags_StacksOfScriptFunctions, 0xc87cc0)
{
    World world(ctx);
    Compare(world, "stacks", [&](World &) {
        Interpreter lua(0x3e);
        const auto call = [&](const char *name, uint32_t rva, lua_CFunction ours) {
            Log("%s answers %d", name, OfSide<lua_CFunction>(rva, ours)(lua.L));
            lua.Stack(name);
            lua.main->SetTop(0);
        };
        const auto numbers = [&](std::initializer_list<int> values) { for (const int value : values) lua_pushnumber(lua.L, value); };
        numbers({1, 2, 3}); call("NewTag", 0xc87890, &nGZLua5::NewTag);
        numbers({1, 2, 3}); call("Tag", 0xc87cc0, &nGZLua5::Tag);
        numbers({7}); lua_newtable(lua.L); lua_insert(lua.L, 1); numbers({8}); call("SetTag", 0xc87b70, &nGZLua5::SetTag);
        lua_newtable(lua.L); numbers({7}); OfSide<lua_CFunction>(0xc87b70, &nGZLua5::SetTag)(lua.L);
        call("Tag of a tagged table", 0xc87cc0, &nGZLua5::Tag);
        for (int round = 0; round < 3; ++round) {
            numbers({7}); lua_pushstring(lua.L, "add"); numbers({round, 9}); call("SetTagMethod", 0xc87be0, &nGZLua5::SetTagMethod);
            lua_pushstring(lua.L, "kept");
            Log("the next reference %d", luaL_ref(lua.L, LUA_REGISTRYINDEX));
        }
        numbers({7}); lua_pushstring(lua.L, "add"); numbers({9}); call("GetTagMethod", 0xc87440, &nGZLua5::GetTagMethod);
        numbers({8, 7, 9}); call("CopyTagMethods", 0xc87320, &nGZLua5::CopyTagMethods);
        numbers({1}); call("Globals", 0xc87510, &nGZLua5::Globals);
    });
}

// Calls `slot` at every depth of C calls down to where Lua refuses another (LUA_MAXCCALLS, 200): the tag slots' calls fail.
std::function<void(cIGZLua5Thread *)> gDeepSlot;
int __cdecl Deeper(lua_State *L)
{
    const int left = int(lua_tonumber(L, 1));
    if (left == 0) {
        lua_settop(L, 0);
        gDeepSlot(nGZLua5::ThreadOf(L));
        Log("at the end: %s", StackOf(L).c_str());
        return 0;
    }
    lua_pushcclosure(L, &Deeper, 0);
    lua_pushnumber(L, left - 1);
    lua_call(L, 1, 0);
    return 0;
}

DIFF_TEST(GZLua5Tags_CallsRefused, 0xc77e00)
{
    World world(ctx);
    const std::function<void(cIGZLua5Thread *)> slots[] = {
        [](cIGZLua5Thread *t) { t->GetTagMethod(1, "add"); },
        [](cIGZLua5Thread *t) { t->PushNumber(5); Log("GetTag %d", t->GetTag(1)); },
        [](cIGZLua5Thread *t) { Log("NewTag %d", t->NewTag()); },
        [](cIGZLua5Thread *t) { t->PushNumber(5); t->SetTagMethod(1, "add"); },
        [](cIGZLua5Thread *t) { Log("CopyTagMethods %d", t->CopyTagMethods(2, 1)); },
    };
    for (const auto &slot : slots) {
        gDeepSlot = slot;
        Compare(world, "calls refused", [&](World &) {
            Interpreter lua(kWithTags);
            for (int depth = 190; depth < 204; ++depth) {
                lua_pushcclosure(lua.L, &Deeper, 0);
                lua_pushnumber(lua.L, depth);
                Log("depth %d: %d", depth, lua_pcall(lua.L, 1, 0, 0));
                lua.Stack("after");
                lua.main->SetTop(0);
            }
        });
    }
    gDeepSlot = nullptr;
}

DIFF_TEST(GZLua5Tags_MetatableField, 0xc87560)
{
    const auto original = ctx.Original<const char *(__cdecl *)(const char *)>(0xc87560);
    for (const char *event : {static_cast<const char *>(nullptr), "", "index", "gettable", "newindex", "settable", "gc", "add", "sub", "mul", "div",
                              "pow", "unm", "le", "lt", "concat", "function", "call", "__index", "Index", "index ", "getglobal", "setglobal", "eq"}) {
        const char *const a = original(event);
        const char *const b = nGZLua5::MetatableField(event);
        ++ctx.cases;
        if ((a == nullptr) != (b == nullptr) || (a && std::string(a) != b))
            ctx.Fail("'%s': original %s, ours %s", event ? event : "(null)", a ? a : "(null)", b ? b : "(null)");
    }
}

DIFF_TEST(GZLua5Tags_Tables, 0xc879f0)
{
    World world(ctx);
    Compare(world, "tag tables", [&](World &) {
        Interpreter lua(0x3e);
        const auto pushTable = OfSide<void(__cdecl *)(lua_State *)>(0xc87ad0, &nGZLua5::PushTagTable);
        const auto pushMetatable = OfSide<void(__cdecl *)(lua_State *, int32_t)>(0xc879f0, &nGZLua5::PushTagMetatable);
        const auto describe = [&](const char *what) {
            // The keys and values of the table on the top (one at most in these).
            Log("%s", what);
            lua_pushnil(lua.L);
            while (lua_next(lua.L, -2)) {
                Log("  %s = %s", ValueAt(lua.L, -2).c_str(), ValueAt(lua.L, -1).c_str());
                lua_settop(lua.L, -2);
            }
        };
        // Asked for the method of no event, GetTagMethod makes no table.
        lua_pushcclosure(lua.L, OfSide<lua_CFunction>(0xc87440, &nGZLua5::GetTagMethod), 0);
        Log("GetTagMethod %d", lua_pcall(lua.L, 0, 1, 0));
        lua_pushnumber(lua.L, 0x4b3d03d5); // the tag table's key
        lua_rawget(lua.L, LUA_REGISTRYINDEX);
        lua.Stack("no tag table yet");
        lua.main->SetTop(0);
        pushTable(lua.L); describe("the tag table"); lua.Stack("PushTagTable");
        pushTable(lua.L); Log("the same %d", lua_rawequal(lua.L, 1, 2));
        lua.main->SetTop(0);
        for (const int32_t tag : {1, 2, 1, 0, -1, INT32_MIN, INT32_MAX}) {
            lua.main->PushString("below");
            pushMetatable(lua.L, tag); describe("metatable"); lua.Stack("PushTagMetatable");
            pushMetatable(lua.L, tag); Log("the same %d", lua_rawequal(lua.L, -1, -2));
            pushTable(lua.L); lua_rawgeti(lua.L, -1, 1); Log("tag 1's %d", lua_rawequal(lua.L, 2, -1));
            lua.main->SetTop(0);
        }
    });
}

} // namespace
