// Differential tests for cGZLua5Thread (src/gz/cGZLua5Thread.cpp), the thread object: its 100 slots, called through the vtables
// of an interpreter's main thread (cGZLua5's own tables, the image's 0xea0878 against ours) and of a created thread
// (0xea0678 against ours). How the two sides run: gz_lua5_fixture.h.
//
// Narrowings (each also in its row, db/status/cGZLua5.jsonl):
// - 0xc78e60 (NewUserData), 0xc79ae0 (ToPointer), 0xc79c00 (ToThread), 0xc79c50 (ToUserData): the address answered is compared with
//   the library's own answer for the same value, not between the sides, as each has its own heap blocks. The original returns what
//   lua_newuserdata (called at 0xc78e7d and 0xc78e9b), lua_topointer (0xc79afd, 0xc79b1b), lua_tothread (0xc79c1d, 0xc79c3b) and
//   lua_touserdata (0xc79c6d, 0xc79c8b) give it;
// - Error (0xc77a80) is raised only inside a protected call: outside one Lua's error (luaL_error, called at 0xc77a9d) ends the
//   process;
// - GetFunctionSymbols (0xc77b20) is not asked of a C function: the original takes the closure's word at +0xc for a Proto without
//   asking whether it is one (0xc77b67).
//
// Functions under test:
//   0xc76f20 std::vector, 0xc77140 std::vector, 0xc77190 std::vector, 0xc77440 AbsoluteIndex, 0xc774e0 Call, 0xc77530 PCall,
//   0xc77720 Concat, 0xc77920 DoBuffer, 0xc77980 DoFile, 0xc779d0 DoString, 0xc77a20 Equal, 0xc77a80 Error,
//   0xc77ad0 GetFEnv, 0xc77b20 GetFunctionSymbols, 0xc77c20 GetGlobal, 0xc77c70 PushGlobals, 0xc77cc0 GetMetatable,
//   0xc77d10 GetRef, 0xc77d60 PushRegistry, 0xc77db0 GetTable, 0xc77ee0 GetTop, 0xc77f20 UpvalueIndex, 0xc77f50 CheckStack,
//   0xc781a0 Insert, 0xc781f0 IsBoolean, 0xc78250 IsCFunction, 0xc782b0 IsFunction, 0xc78310 IsLightUserData,
//   0xc78370 IsNil, 0xc783d0 IsNone, 0xc78430 IsNoneOrNil, 0xc78490 IsNumber, 0xc784f0 IsString, 0xc78550 IsTable,
//   0xc785b0 IsUserData, 0xc78660 LessThan, 0xc786c0 Load, 0xc78720 LoadBuffer, 0xc787b0 LoadFile, 0xc78840 LoadString,
//   0xc788e0 XMove, 0xc789c0 Next, 0xc78a10 Init, 0xc78ab0 Shutdown, 0xc78c90 Pop, 0xc78ce0 PushBoolean,
//   0xc78d30 PushCClosure, 0xc78d80 PushLString, 0xc78dd0 PushLightUserData, 0xc78e20 NewTable, 0xc78e60 NewUserData,
//   0xc78eb0 PushNil, 0xc78ef0 PushNumber, 0xc78f50 PushString, 0xc78ff0 PushValue, 0xc79110 RawEqual, 0xc79170 RawGet,
//   0xc791c0 RawGetI, 0xc79210 RawSet, 0xc79260 RawSetI, 0xc792b0 Ref, 0xc79300 Register, 0xc79390 Remove, 0xc793e0 Replace,
//   0xc79540 SetFEnv, 0xc795e0 SetGlobal, 0xc79640 SetMetatable, 0xc79690 SetTable, 0xc797c0 SetTop, 0xc798c0 StrLen,
//   0xc799c0 ToBoolean, 0xc79a20 ToCFunction, 0xc79a70 ToNumber, 0xc79ae0 ToPointer, 0xc79b30 ToInteger, 0xc79bb0 ToString,
//   0xc79c00 ToThread, 0xc79c50 ToUserData, 0xc79cf0 Type, 0xc79d40 TypeName, 0xc79d90 Unref, 0xc79db0 Alert,
//   0xc7a400 std::vector, 0xc7a440 CollectFunctionSymbols.
#include "gz_lua5_fixture.h"

#include "vt_pairs.h"

#include <cstring>
#include <random>
#include <utility>

namespace {

using namespace luafx;

const vtpair::Entry kThreadPairs[] = {
    {"cGZLua5Thread+0", cGZLua5Thread::kOriginalVTable, &cGZLua5Thread::OwnVTable},
    {"cGZLua5Thread+8", cGZLua5Thread::kOriginalThreadVTable, &cGZLua5Thread::OwnThreadVTable},
};
REGISTER_VT_PAIRS(kThreadPairs);

int __cdecl ReturnSum(lua_State *L)
{
    lua_pushnumber(L, lua_tonumber(L, 1) + lua_tonumber(L, 2) + lua_tonumber(L, lua_upvalueindex(1)));
    return 1;
}

// Runs `body(lua, thread)` with the main thread, then with a created one.
template <class Body> void OnBothTables(difftest::Context &ctx, const char *label, Body body, uint32_t flags = 0x3e)
{
    World world(ctx);
    Compare(world, label, [&](World &) {
        Interpreter lua(flags);
        body(lua, lua.main);
        lua.main->SetTop(0);
        lua.main->LoadString("return 1");
        cIGZLua5Thread *thread = nullptr;
        lua.lua5->CreateThread(&thread, 0, cGZLua5Thread::kClsid);
        thread->SetTop(0);
        body(lua, thread);
        thread->Release();
    });
}

void PushSample(cIGZLua5Thread *t, unsigned kind, unsigned r)
{
    static const char *const kTexts[] = {"", "text", "12", " 0x10 ", "1e3", "-7.5", "nan?"};
    static const double kNumbers[] = {0, 1, -1, 0.5, -2.75, 4294967295.0, 4294967296.0, 2147483648.0, -2147483649.0, 1e15, 12345678901.0};
    switch (kind) {
    case 0: t->PushNil(); break;
    case 1: t->PushNumber(kNumbers[r % 11]); break;
    case 2: t->PushString(kTexts[r % 7]); break;
    case 3: t->PushLString("a\0b\0c", r % 6); break;
    case 4: t->PushBoolean(r % 2 != 0); break;
    case 5: t->PushLightUserData(reinterpret_cast<void *>(uintptr_t(r % 5) * 16)); break;
    case 6: t->NewTable(); break;
    case 7: t->PushNumber(100 + r % 3); t->PushCClosure(&ReturnSum, 1); break;
    case 8: {
        const void *const block = t->NewUserData(r % 9);
        Log("userdata %d", block && block == lua_touserdata(t->GetLuaState(), -1));
        break;
    }
    case 9: t->LoadString("return ..."); break;
    default: break;
    }
}
constexpr unsigned kSampleKinds = 10;

// Everything the queries say about the value at `index`.
void DescribeAt(cIGZLua5Thread *t, int32_t index)
{
    const int32_t type = t->Type(index);
    Log("%d: absolute %d, type %d %s, is %d%d%d%d%d%d%d%d%d%d%d", index, t->AbsoluteIndex(index), type, t->TypeName(type),
        t->IsNumber(index), t->IsString(index), t->IsCFunction(index), t->IsFunction(index), t->IsTable(index), t->IsUserData(index),
        t->IsLightUserData(index), t->IsBoolean(index), t->IsNil(index), t->IsNone(index), t->IsNoneOrNil(index));
    Log("integer %d, unsigned %u, number %.17g, boolean %d, function %s", t->ToInteger(index), t->ToUnsigned(index), t->ToNumber(index),
        t->ToBoolean(index), FunctionName(reinterpret_cast<const void *>(t->ToCFunction(index))).c_str());
    // Addresses against the library's own answer.
    lua_State *const L = t->GetLuaState();
    const auto pointer = [](const void *got, const void *expected) { return !got ? "null" : got == expected ? "the library's" : "another"; };
    Log("userdata %s, thread %s, pointer %s", pointer(t->ToUserData(index), lua_touserdata(L, index)), pointer(t->ToThread(index), lua_tothread(L, index)),
        pointer(t->ToPointer(index), lua_topointer(L, index)));
}

DIFF_TEST(GZLua5Thread_StackFuzz, 0xc77ee0)
{
    for (unsigned seed = 0; seed < 12; ++seed) {
        OnBothTables(ctx, "stack fuzz", [seed](Interpreter &lua, cIGZLua5Thread *t) {
            std::mt19937 r(seed);
            lua_State *const L = t->GetLuaState();
            for (int step = 0; step < 150; ++step) {
                const int32_t top = t->GetTop();
                const auto index = [&] { const int32_t i = 1 + int32_t(r() % unsigned(top)); return r() % 2 ? i : i - top - 1; };
                const unsigned op = r() % 16;
                Log("op %u, top %d", op, top);
                if (op < 7 || top == 0) {
                    const unsigned kind = r() % kSampleKinds;
                    PushSample(t, kind, r());
                } else if (op == 7) {
                    t->SetTop(int32_t(r() % 12));
                } else if (op == 8) {
                    t->SetTop(-1 - int32_t(r() % unsigned(top + 1)));
                } else if (op == 9) {
                    t->PushValue(index());
                } else if (op == 10) {
                    t->Remove(index());
                } else if (op == 11) {
                    t->Insert(index());
                } else if (op == 12) {
                    t->Pop(int32_t(r() % unsigned(top + 1)));
                } else if (op == 13) {
                    t->Replace(index());
                } else if (op == 14) {
                    const int32_t i = index(), j = index();
                    Log("equal %d, raw %d", t->Equal(i, j), t->RawEqual(i, j));
                    if (t->Type(i) == t->Type(j) && (t->Type(i) == LUA_TNUMBER || t->Type(i) == LUA_TSTRING)) Log("less %d", t->LessThan(i, j));
                } else {
                    Log("CheckStack %d %d", t->CheckStack(20), t->CheckStack(5000000));
                }
                if (t->GetTop() > 14) t->SetTop(3);
                Log("%s", StackOf(L).c_str());
                if (step % 10 == 0) {
                    const int32_t now = t->GetTop();
                    for (int32_t i = -now; i <= now + 2; ++i) {
                        if (i != 0) DescribeAt(t, i);
                    }
                    DescribeAt(t, LUA_GLOBALSINDEX);
                    DescribeAt(t, LUA_REGISTRYINDEX);
                    for (int32_t i = 1; i <= now; ++i)
                        if (t->IsString(i)) Log("StrLen %u of '%s'", t->StrLen(i), t->ToString(i)); // (turns a number into its text)
                    Log("ToString of nothing %d, of a table %d", t->ToString(now + 1) == nullptr, (t->NewTable(), t->ToString(-1)) == nullptr);
                    t->Pop(1);
                }
            }
            t->SetTop(0);
            lua.Stack("main");
        });
    }
}

DIFF_TEST(GZLua5Thread_Indices, 0xc77440)
{
    OnBothTables(ctx, "indices", [](Interpreter &, cIGZLua5Thread *t) {
        for (int i = 0; i < 5; ++i) t->PushNumber(i);
        for (const int32_t index : {0, 1, 4, 5, 6, 100, -1, -2, -5, -6, -9998, -9999, -10000, -10001, -10002, -20000, INT32_MIN, INT32_MAX})
            Log("AbsoluteIndex(%d) %d, UpvalueIndex %d", index, t->AbsoluteIndex(index), t->UpvalueIndex(index));
        t->SetTop(0);
        lua_newthread(t->GetLuaState());
        DescribeAt(t, 1);
        t->SetTop(0);
    });
}

DIFF_TEST(GZLua5Thread_Tables, 0xc77db0)
{
    OnBothTables(ctx, "tables", [](Interpreter &lua, cIGZLua5Thread *t) {
        lua_State *const L = t->GetLuaState();
        const auto stack = [&](const char *what) { Log("%s: %s", what, StackOf(L).c_str()); };
        lua.main->DoString(R"(
            made = setmetatable({5, 6, [3] = 7, key = 'raw'}, {
                __index = function(t, k) return 'index ' .. tostring(k) end,
                __newindex = function(t, k, v) rawset(t, k, 'new ' .. tostring(v)) end,
                __eq = function() return true end, __lt = function(a, b) return rawlen_ == nil end,
                __concat = function(a, b) return 'joined' end })
            twin = setmetatable({}, getmetatable(made)))");
        lua.main->SetTop(0);
        t->GetGlobal("made");
        t->GetGlobal("twin");
        t->GetGlobal("nothing");
        stack("GetGlobal");
        t->Pop(1);
        Log("Equal %d, RawEqual %d, LessThan %d", t->Equal(1, 2), t->RawEqual(1, 2), t->LessThan(1, 2));

        t->PushString("absent"); t->GetTable(1); stack("GetTable, __index");
        t->PushString("absent"); t->RawGet(1); stack("RawGet");
        t->PushString("key"); t->GetTable(-5); stack("GetTable, there");
        t->PushString("key"); t->RawGet(1); stack("RawGet, there");
        t->RawGetI(1, 2); stack("RawGetI 2");
        t->RawGetI(1, 9); stack("RawGetI 9");
        t->SetTop(2);
        t->PushString("a"); t->PushString("b"); t->SetTable(1); stack("SetTable, __newindex");
        t->PushString("a"); t->RawGet(1); stack("then");
        t->PushString("c"); t->PushString("d"); t->RawSet(1);
        t->PushString("c"); t->RawGet(1); stack("RawSet");
        t->PushNumber(8.5); t->RawSetI(1, 12);
        t->RawGetI(1, 12); stack("RawSetI");
        t->SetTop(2);

        Log("GetMetatable %d", t->GetMetatable(1)); stack("the metatable");
        t->NewTable();
        Log("GetMetatable %d", t->GetMetatable(-1)); stack("none");
        t->GetMetatable(1); t->SetMetatable(-2);
        Log("GetMetatable %d", t->GetMetatable(-1)); stack("SetMetatable");
        t->SetTop(1);
        t->PushString("x"); t->PushValue(1); t->PushString("y"); t->Concat(3); stack("Concat, __concat");
        t->SetTop(0);
        t->PushString("one "); t->PushNumber(2); t->PushString(" three"); t->PushString("!"); t->Concat(3); stack("Concat 3");
        t->Concat(1); stack("Concat 1");
        t->Concat(0); stack("Concat 0");
        t->SetTop(0);

        // The environment of a function.
        t->LoadString("found = 'in it' return found");
        t->GetFEnv(1); t->PushGlobals(); Log("the globals %d", t->RawEqual(-1, -2)); t->SetTop(1);
        t->NewTable(); t->SetFEnv(1); stack("SetFEnv");
        t->GetFEnv(1); t->PushValue(1); t->Call(0, 1); stack("Call");
        t->PushString("found"); t->RawGet(2); stack("in the environment");
        t->GetGlobal("found"); stack("not in the globals");
        t->SetTop(0);

        // Registry, globals, references.
        t->PushRegistry(); t->PushGlobals(); t->PushValue(LUA_REGISTRYINDEX); t->PushValue(LUA_GLOBALSINDEX);
        Log("registry %d, globals %d, the same %d", t->RawEqual(1, 3), t->RawEqual(2, 4), t->RawEqual(1, 2));
        t->SetTop(0);
        t->PushString("global value"); t->SetGlobal("mine"); stack("SetGlobal");
        t->GetGlobal("mine"); stack("back");
        t->PushString("kept"); const int32_t a = t->Ref();
        t->PushString("also"); const int32_t b = t->Ref();
        t->PushNil(); const int32_t none = t->Ref();
        t->GetRef(a); t->GetRef(b); t->GetRef(none);
        Log("references %d %d %d", a, b, none); stack("GetRef");
        t->Unref(a); t->Unref(b);
        t->PushString("again"); const int32_t c = t->Ref();
        Log("reused %d", c); t->GetRef(c); stack("again");
        t->Unref(c); t->Unref(none);
        t->SetTop(0);

        // Next over a table of one key at a time.
        t->NewTable();
        t->PushString("only"); t->PushBoolean(true); t->RawSet(1);
        t->PushNil();
        while (t->Next(1)) { stack("Next"); t->Pop(1); }
        stack("after Next");
        t->SetTop(0);
    });
}

int __cdecl RaisesError(lua_State *L)
{
    nGZLua5::ThreadOf(L)->Error("raised by C");
    return 0;
}

// Reads a chunk in pieces of three bytes.
struct Pieces {
    const char *rest;
};
const char *__cdecl ReadPiece(lua_State *, void *data, size_t *size)
{
    Pieces &pieces = *static_cast<Pieces *>(data);
    const size_t left = std::strlen(pieces.rest);
    *size = left < 3 ? left : 3;
    const char *const piece = pieces.rest;
    pieces.rest += *size;
    return *size ? piece : nullptr;
}

DIFF_TEST(GZLua5Thread_Calls, 0xc77530)
{
    const std::wstring wide = difftest::SandboxPath(L"script.lua");
    std::string path;
    for (const wchar_t c : wide) path += static_cast<char>(c);
    static const char kFile[] = "log('from the file') return 1, 2";
    void *const file = difftest::SandboxCreateFile(L"script.lua", GENERIC_WRITE, CREATE_ALWAYS);
    DWORD written = 0;
    WriteFile(file, kFile, sizeof kFile - 1, &written, nullptr);
    difftest::SandboxCloseFile(file);
    {
        // The image's UCRT keeps the first stream it makes and strerror's text for the next caller: made here, before either
        // side's blocks are counted.
        const World warm(ctx);
        lua_State *const L = lua_open();
        luaL_loadfile(L, path.c_str());
        luaL_loadfile(L, (path + ".missing").c_str());
        lua_close(L);
    }

    // With the debug library there is a _TRACEBACK, without it (0x26) an error has a null error function to call.
    for (const uint32_t flags : {0x3eu, 0x26u}) {
        OnBothTables(ctx, flags == 0x3e ? "calls" : "calls, no traceback", [&](Interpreter &lua, cIGZLua5Thread *t) {
            lua_State *const L = t->GetLuaState();
            const auto stack = [&](const char *what) { Log("%s: %s", what, StackOf(L).c_str()); };
            t->Register(&LogArguments, "logged");
            t->Register(&RaisesError, "raise");
            t->PushNumber(1000); t->PushCClosure(&ReturnSum, 1); t->PushNumber(1); t->PushNumber(2); t->Call(2, 1); stack("Call");
            t->GetGlobal("logged"); t->PushString("argument"); t->Call(1, 0); stack("Call, no result");
            t->GetGlobal("logged"); t->Call(0, 2); stack("Call, two results");
            t->SetTop(0);

            for (const bool handled : {true, false}) {
                lua.lua5->SetErrorHandler(handled ? &RecordError : nullptr, false);
                for (const bool popError : {true, false}) {
                    for (const char *script : {"return 1, 2, unpack(arg)", "error('failed', 0)", "raise()", "error({})", "local x = 1 x = x.y.z"}) {
                        Log("handled %d, popError %d: %s", handled, popError, script);
                        t->PushString("below");
                        t->LoadString(script);
                        t->PushNumber(7); t->PushNumber(8);
                        Log("PCall %d", t->PCall(2, -1, 0, popError)); stack("after");
                        t->SetTop(0);
                        // An error function of the caller's.
                        t->LoadString("return 'handled: ' .. tostring(type(arg[1]))");
                        t->LoadString(script);
                        Log("PCall %d", t->PCall(0, 1, 1, popError)); stack("after, with a function");
                        t->SetTop(0);
                    }
                }
            }
            lua.lua5->SetErrorHandler(&RecordError, false);

            Log("DoString %d", t->DoString("return 'a', 1")); stack("DoString");
            Log("DoString %d", t->DoString("syntax error")); stack("DoString");
            Log("DoString %d", t->DoString("error('thrown')")); stack("DoString");
            Log("DoBuffer %d", t->DoBuffer("return 5 garbage", 8, "=named")); stack("DoBuffer");
            Log("DoBuffer %d", t->DoBuffer("return 5 garbage", 16, "=named")); stack("DoBuffer");
            Log("DoFile %d", t->DoFile(path.c_str())); stack("DoFile");
            t->SetTop(0);
            Pieces good{"return 'from', 'pieces'"}, bad{"return ="};
            Log("Load %d", t->Load(&ReadPiece, &good, "=pieces")); t->Call(0, 2); stack("Load");
            Log("Load %d", t->Load(&ReadPiece, &bad, "=pieces")); stack("Load");
            t->SetTop(0);
            for (const bool handled : {true, false}) {
                lua.lua5->SetErrorHandler(handled ? &RecordError : nullptr, false);
                Log("LoadFile %d", t->LoadFile(path.c_str())); stack("LoadFile");
                Log("LoadString %d", t->LoadString("return 1")); stack("LoadString");
                Log("LoadString %d", t->LoadString("not lua")); stack("LoadString");
                Log("LoadBuffer %d", t->LoadBuffer("return 1 garbage", 8, "=buffer")); stack("LoadBuffer");
                Log("LoadBuffer %d", t->LoadBuffer("return 1 garbage", 16, "=buffer")); stack("LoadBuffer");
                t->SetTop(0);
            }
            lua.lua5->SetErrorHandler(&RecordError, false);

            // _ALERT, Lua's error output.
            t->DoString("_ALERT('alert') _ALERT(5) _ALERT({}) _ALERT('first', 'last')");
            lua.lua5->SetErrorHandler(nullptr, false);
            t->DoString("_ALERT('nobody listens')");
            lua.lua5->SetErrorHandler(&RecordError, false);
            stack("alerts");
            t->SetTop(0);
        }, flags);
    }
    World world(ctx);
    Compare(world, "missing file", [&](World &) {
        Interpreter lua;
        const std::string missing = path + ".missing";
        Log("LoadFile %d, top %d", lua.main->LoadFile(missing.c_str()), lua.main->GetTop());
        Log("DoFile %d, top %d", lua.main->DoFile(missing.c_str()), lua.main->GetTop());
    });
}

DIFF_TEST(GZLua5Thread_XMove, 0xc788e0)
{
    World world(ctx);
    Compare(world, "xmove", [&](World &) {
        Interpreter lua;
        lua.main->LoadString("return 1");
        cIGZLua5Thread *thread = nullptr;
        lua.lua5->CreateThread(&thread, 0, cGZLua5Thread::kClsid);
        for (int i = 0; i < 4; ++i) lua.main->PushNumber(i);
        lua.main->XMove(thread->GetLuaState(), 3);
        lua.Stack("main");
        Log("thread %s", StackOf(thread->GetLuaState()).c_str());
        thread->XMove(lua.L, 2);
        lua.Stack("main");
        Log("thread %s", StackOf(thread->GetLuaState()).c_str());
        thread->Release();
    });
}

DIFF_TEST(GZLua5Thread_UserDataAndIds, 0xc78a10)
{
    World world(ctx);
    Compare(world, "accessors", [&](World &) {
        Interpreter lua;
        for (cIGZLua5Thread *t : {lua.main}) {
            Log("user data %d", t->GetUserData() != nullptr);
            t->SetUserData(&gKeep);
            Log("user data %d", t->GetUserData() == &gKeep);
        }
        // A thread object of its own, on the interpreter's state.
        void *out = nullptr;
        OfSide<Factory>(0xc76de0, &cGZLua5Thread::Create)(cIGZLua5Thread::kIid, &out);
        auto *const t = static_cast<cIGZLua5Thread *>(out);
        Log("fresh: id %d, state %d, interpreter %d, valid %d, status %d, Destroy %d, user data %d", t->GetThreadId(), t->GetLuaState() != nullptr,
            t->GetLua5() != nullptr, t->IsValid(), t->GetStatus(), t->Destroy(), t->GetUserData() != nullptr);
        Log("Init %d", t->Init(lua.lua5, lua.L, 42));
        Log("id %d, state %d, interpreter %d, valid %d, status %d, Destroy %d", t->GetThreadId(), t->GetLuaState() == lua.L, t->GetLua5() == lua.lua5,
            t->IsValid(), t->GetStatus(), t->Destroy());
        lua.Stack("Init");
        lua.main->GetGlobal("_ALERT");
        lua.Stack("_ALERT");
        Log("interpreter count %u", (lua.lua5->AddRef(), lua.lua5->Release()));
        Log("Init again %d", t->Init(lua.lua5, lua.L, 0));
        Log("status %d", t->GetStatus());
        Log("Shutdown %d", t->Shutdown());
        Log("interpreter count %u", (lua.lua5->AddRef(), lua.lua5->Release()));
        Log("id %d, state %d, interpreter %d, valid %d, status %d, Destroy %d", t->GetThreadId(), t->GetLuaState() != nullptr, t->GetLua5() != nullptr,
            t->IsValid(), t->GetStatus(), t->Destroy());
        Log("Shutdown again %d", t->Shutdown());
        // Without an interpreter errors have nobody to go to; without a thread object alerts neither.
        t->Init(nullptr, lua.L, 42);
        Log("LoadString %d", t->LoadString("not Lua"));
        Log("DoString %d", t->DoString("error('unheard', 0)"));
        nGZLua5::UserStateOf(lua.L).thread = t;
        Log("DoString %d", t->DoString("_ALERT('unheard')"));
        nGZLua5::UserStateOf(lua.L).thread = nullptr;
        Log("DoString %d", t->DoString("_ALERT('unheard')"));
        nGZLua5::UserStateOf(lua.L).thread = lua.main;
        lua.Stack("unheard");
        lua.main->SetTop(0);
        // The id alone, or the state alone, makes no valid thread.
        t->Init(lua.lua5, lua.L, -1);
        Log("no id: valid %d, status %d", t->IsValid(), t->GetStatus());
        t->Init(lua.lua5, lua.L, 0);
        Log("not the state's own: valid %d; the state's own: %d", t->IsValid(), lua.main->IsValid());
        Log("counts %u %u %u", t->AddRef(), t->AddRef(), t->Release());
        Log("count %u", t->Release());
        Log("last %u", t->Release()); // releases the interpreter it was given
        Log("interpreter count %u", (lua.lua5->AddRef(), lua.lua5->Release()));
    });
}

// ---- GetFunctionSymbols ----

void LogSymbols(const GZLua5SymbolList &symbols)
{
    for (const GZLua5Symbol &symbol : symbols) Log("symbol %d, line %d, '%s'", symbol.kind, symbol.line, symbol.name ? symbol.name->ToChar() : "(null)");
}

DIFF_TEST(GZLua5Thread_FunctionSymbols, 0xc77b20)
{
    OnBothTables(ctx, "symbols", [](Interpreter &, cIGZLua5Thread *t) {
        GZLua5SymbolList symbols;
        t->LoadString("local a = b\nc = a\nfunction d() e = f; return function() g() end end\n\nlocal function h() i(b, a) end\nj(function() k = 1 end)");
        Log("GetFunctionSymbols %d", t->GetFunctionSymbols(1, symbols));
        LogSymbols(symbols);
        t->LoadString("return a, b, 'c'");
        Log("GetFunctionSymbols, more %d", t->GetFunctionSymbols(-1, symbols));
        LogSymbols(symbols);
        t->LoadString("return a"); // a closure without code
        auto *const closure = static_cast<nGZLua5::LuaClosure *>(const_cast<void *>(lua_topointer(t->GetLuaState(), -1)));
        const auto proto = std::exchange(closure->proto, nullptr);
        Log("no code %d", t->GetFunctionSymbols(-1, symbols));
        closure->proto = proto;
        t->LoadString("return 1");
        symbols.clear();
        Log("GetFunctionSymbols, none %d, %zu", t->GetFunctionSymbols(-1, symbols), symbols.size());
        t->PushNumber(1);
        t->NewTable();
        lua_pushnumber(t->GetLuaState(), 7); // an array part, where a closure has its Proto
        lua_rawseti(t->GetLuaState(), -2, 1);
        Log("not a function %d %d %d, %zu", t->GetFunctionSymbols(-1, symbols), t->GetFunctionSymbols(-2, symbols), t->GetFunctionSymbols(30, symbols), symbols.size());
        t->SetTop(0);
    });

    // A function without line information (as a stripped chunk's).
    World world(ctx);
    Compare(world, "stripped", [&](World &) {
        struct Text {
            nGZLua5::TString string;
            char characters[16];
        } names[2] = {};
        std::memcpy(names[0].characters, "first", 6);
        std::memcpy(names[1].characters, "another, longer", 16);
        nGZLua5::TObject constants[3] = {};
        constants[0].value.string = &names[0].string;
        constants[2].value.string = &names[1].string;
        const nGZLua5::Instruction code[] = {5u | 0u << 6 | 3u << 24, 7u | 2u << 6 | 1u << 24, 6u | 2u << 6, 4u, 0x45u, 5u | 2u << 6 | 255u << 24};
        nGZLua5::Proto inner = {}, outer = {};
        inner.constants = outer.constants = constants;
        outer.code = code;
        outer.instructionCount = 4;
        nGZLua5::Proto *nested[] = {&inner, &inner};
        outer.nested = nested;
        outer.nestedCount = 2;
        const nGZLua5::Instruction innerCode[] = {code[5]};
        const int lines[] = {77};
        inner.code = innerCode;
        inner.instructionCount = 1;
        inner.lines = lines;
        inner.lineDefined = 70;
        GZLua5SymbolList symbols;
        OfSide<void(__cdecl *)(const nGZLua5::Proto *, GZLua5SymbolList &)>(0xc7a440, &nGZLua5::CollectFunctionSymbols)(&outer, symbols);
        LogSymbols(symbols);
    });
}

} // namespace
