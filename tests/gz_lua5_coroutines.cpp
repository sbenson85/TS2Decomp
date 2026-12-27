// Differential tests for the interpreter's threads (src/gz/cGZLua5ThreadTable.cpp) and its script library `coroutine`
// (src/gz/cGZLua5Coroutines.cpp). How the two sides run: gz_lua5_fixture.h.
//
// Narrowed (each also in its row, db/status/cGZLua5.jsonl):
// - coroutine.create's class id is a string or a number: for anything else lua_tostring answers null and ParseNumber (called at
//   0xc7bf4f) reads through it, on both sides;
// - YieldThread (0xc78c40) is called only from a function of a thread being resumed: elsewhere lua_yield (0xc78c5d) raises Lua's
//   error out of it on both sides;
// - at single precision (GZLua5_ScriptAtSinglePrecision) no script function raises an error: Lua's longjmp out of the original
//   skips the SetFpuPrecision at its end and leaves double precision, where our scope restores single. Only a thread at double
//   precision runs scripts (each cGZLua5Thread entry sets it), so nobody sees it. The calls that raise: 0xc7bef5 and 0xc7bfc3
//   (CoroutineCreate), 0xc7d369 and 0xc7d38b (CoroutineWrap, through it), 0xc7d61d (ThreadIdArgument) under 0xc7c3f9
//   (CoroutineDestroy), 0xc7d20f (CoroutineStatus), 0xc7d2ce (CoroutineValid), 0xc7bde0 (CoroutineClass) and 0xc7ce00
//   (CoroutineParent).
//
// Functions under test:
//   0xc77800 CreateThread, 0xc77870 Destroy, 0xc778d0 DestroyThread, 0xc77e90 GetThread, 0xc78610 IsValid,
//   0xc78c40 YieldThread, 0xc79430 ResumeThread, 0xc79860 GetStatus, 0xc7b9f0 std::unordered_map,
//   0xc7bbb0 std::unordered_map, 0xc7bc10 cGZLua5ThreadTable, 0xc7bd70 ~cGZLua5ThreadTable, 0xc7bd90 CoroutineClass,
//   0xc7be80 CoroutineCreate, 0xc7c040 CreateThread, 0xc7c390 CoroutineDestroy, 0xc7c4b0 DestroyThread, 0xc7c6e0 FindState,
//   0xc7c760 GetStatus, 0xc7c830 CoroutineId, 0xc7c890 Initialise, 0xc7caa0 IsThread, 0xc7cbb0 InstallCoroutineLibrary,
//   0xc7cdb0 CoroutineParent, 0xc7cee0 PrepareClose, 0xc7cf50 CoroutineResume, 0xc7d030 Resume, 0xc7d190 FinishClose,
//   0xc7d1f0 CoroutineStatus, 0xc7d2b0 CoroutineValid, 0xc7d350 CoroutineWrap, 0xc7d3b0 std::unordered_map,
//   0xc7d5b0 FromState, 0xc7d5f0 ThreadIdArgument, 0xc7d660 ResumeWrapped.
#include "gz_lua5_fixture.h"

namespace {

using namespace luafx;

void RunScript(difftest::Context &ctx, const char *label, const char *script, uint32_t flags = 0x3e)
{
    World world(ctx);
    Compare(world, label, [&](World &) {
        Interpreter lua(flags);
        lua.Run(script);
    });
}

DIFF_TEST(GZLua5_ScriptThreadLife, 0xc7cbb0)
{
    RunScript(ctx, "life", R"(
        log(coroutine.id(), coroutine.status(), coroutine.class(), coroutine.parent(), coroutine.valid())
        local t = coroutine.create(function(a, b)
            log('first', a, b, coroutine.id(), coroutine.status(), coroutine.parent(), coroutine.class())
            local c, d = coroutine.yield(a + b, 'yielded')
            log('second', c, d)
            return 'done', c
        end)
        log(t, coroutine.status(t), coroutine.class(t), coroutine.parent(t), coroutine.valid(t))
        log(coroutine.resume(t, 1, 2))
        log(coroutine.status(t), coroutine.valid(t))
        log(coroutine.resume(t, 'x', nil))
        log(coroutine.status(t), coroutine.valid(t), coroutine.class(t), coroutine.parent(t))
        log(coroutine.resume(t))
        for i = 1, 3 do log(coroutine.create(function() end)) end
    )");
}


DIFF_TEST(GZLua5_ScriptAtSinglePrecision, 0xc7c830)
{
    World world(ctx);
    Compare(world, "single precision", [&](World &) {
        Interpreter lua;
        lua.RunAtSinglePrecision(R"(
            local f = function(a, b) log(a, b, coroutine.id()) return coroutine.yield(b, a) end
            local t = coroutine.create(f)
            log(t, coroutine.id(), coroutine.status(t), coroutine.class(t), coroutine.parent(t), coroutine.valid(t))
            log(coroutine.resume(t, 1, 2))
            log(coroutine.destroy(t))
            log(coroutine.destroy(t))
            local w = coroutine.wrap(f)
            log(w(3, 4))
            log(w('last'))
            log(coroutine.resume(99))
        )");
    });
}

DIFF_TEST(GZLua5_InstallCoroutineLibrary, 0xc7cbb0)
{
    World world(ctx);
    Compare(world, "install", [&](World &) {
        Interpreter lua;
        const auto install = OfSide<bool(__cdecl *)(cIGZLua5 *)>(0xc7cbb0, &nGZLua5::InstallCoroutineLibrary);
        const char *const kShow = "log(coroutine.resume, coroutine.create, coroutine.wrap, coroutine.destroy, coroutine.valid, coroutine.id, "
                                  "coroutine.status, coroutine.class, coroutine.parent, coroutine.yield, coroutine.mine)";
        lua.Run(kShow);
        lua.main->DoString("coroutine = { mine = 5, resume = 6 }"); // the functions join what is there
        lua.main->PushString("below");
        Log("installed %d", install(lua.lua5));
        lua.Stack("after");
        lua.main->SetTop(0);
        lua.Run(kShow);
        for (const char *none : {"coroutine = nil", "coroutine = 'text'"}) { // no table to install it in
            lua.main->DoString(none);
            Log("installed %d", install(lua.lua5));
            lua.Stack("after");
        }
        lua.Run("log(coroutine)");
    });
}

DIFF_TEST(GZLua5_ScriptCreateArguments, 0xc7be80)
{
    RunScript(ctx, "flags", R"(
        local f = function(...) return coroutine.id() end
        for _, letters in { 'L', 'l', 'P', 'p', 'R', 'r', 'LPR', 'xLz', '', 'Q' } do
            local t = coroutine.create(f, letters)
            log(letters, t, coroutine.parent(t), coroutine.status(t))
            log(coroutine.resume(t))
            log(coroutine.status(t), coroutine.valid(t), coroutine.parent(t))
            if coroutine.valid(t) then log(coroutine.destroy(t)) end
        end
        log(coroutine.create(f, nil), coroutine.create(f, nil, '0x1234'), coroutine.create(f, 'P', 4660))
        log(coroutine.class(11), coroutine.class(12), coroutine.class(13), coroutine.parent(13))
        log(coroutine.create(f, nil, 4660, 'ignored'))
        log(coroutine.create(f, nil, '0xf0001234'), coroutine.class(15)) -- a class id with the top bit set
        log(coroutine.create(f, nil, 77), coroutine.create(f, 'P', 77), coroutine.create(f, 'P', 22136))
        log(coroutine.create(f, nil, 22136), coroutine.create(f, 'P', 22136)) -- Init refuses
        log(coroutine.create(f)) -- the refused ones took no id
        log(pcall(coroutine.create))
        log(pcall(coroutine.create, 5))
        log(pcall(coroutine.create, log))
        log(pcall(coroutine.create, f, 5))
        log(pcall(coroutine.create, f, {}))
        log(pcall(coroutine.create, f, true))
    )");
}

DIFF_TEST(GZLua5_ScriptWrap, 0xc7d350)
{
    RunScript(ctx, "wrap", R"(
        local w = coroutine.wrap(function(a, b)
            log('in', a, b, coroutine.id())
            while a do a, b = coroutine.yield(b, a) end
            return 'end'
        end)
        log(type(w))
        log(w(1, 2)); log(w(3)); log(w(4, 5, 6)); log(w(nil)); log(w(1)); log(w())
        local e = coroutine.wrap(function() error('inside', 0) end, 'L')
        log(e())
        log(coroutine.status(2), coroutine.valid(2))
        log(e(1, 2))
        local n = coroutine.wrap(function() end, 'P', 77) -- no such class: a wrapper of no thread
        log(n('x'))
        log(pcall(coroutine.wrap, 1))
    )");
}

DIFF_TEST(GZLua5_ScriptResumeErrors, 0xc7cf50)
{
    RunScript(ctx, "resume errors", R"(
        log(coroutine.resume(99, 1, 2))
        log(coroutine.resume(-1))
        log(coroutine.resume(0)) -- the main thread runs
        log(coroutine.resume('0'))
        log(coroutine.resume({}))
        log(coroutine.resume()) -- the function itself comes back
        local r
        r = coroutine.create(function() return coroutine.resume(r, 'again') end)
        log(coroutine.resume(r))
        local owned = coroutine.create(function() coroutine.yield('ran') return 'end' end, 'R')
        log(coroutine.resume(owned)) -- "R" without "P": nobody is its creator
        local both = coroutine.create(function(...) coroutine.yield('ran', arg.n) return 'end' end, 'RP')
        local other = coroutine.create(function() return coroutine.resume(both, 'other') end)
        log(coroutine.resume(other))
        log(coroutine.resume(both, 1, 2, 3))
        log(coroutine.resume(both))
        log(coroutine.valid(both))
        local bad = coroutine.create(function() local x = nil; return x.y end)
        log(coroutine.resume(bad))
        log(coroutine.valid(bad), coroutine.status(bad))
        log(coroutine.resume(coroutine.create(function() error({}) end)))
        log(coroutine.resume(coroutine.create(function() error() end)))
        local keep = coroutine.create(function() error('kept', 0) end, 'L')
        log(coroutine.resume(keep))
        log(coroutine.valid(keep), coroutine.status(keep))
        log(coroutine.resume(keep))
        log(pcall(coroutine.status, 'x'))
        log(pcall(coroutine.valid, {}))
        log(pcall(coroutine.parent, nil))
        log(pcall(coroutine.class, true))
        log(pcall(coroutine.destroy, 'x'))
        log(coroutine.status(1.9), coroutine.status(-1.5), coroutine.valid(1, 0), coroutine.valid(-1))
    )");
}

DIFF_TEST(GZLua5_ScriptOwnership, 0xc7c390)
{
    RunScript(ctx, "ownership", R"(
        local function idle() while true do coroutine.yield() end end
        local parent = coroutine.create(function()
            local a = coroutine.create(idle, 'P')
            local b = coroutine.create(idle, 'P')
            local c = coroutine.create(function()
                log('deep', coroutine.create(idle, 'P'), coroutine.create(idle, 'P'), coroutine.create(idle))
                coroutine.yield()
            end, 'P')
            log(a, b, c, coroutine.parent(a), coroutine.parent(b), coroutine.parent(c))
            log(coroutine.resume(c))
            coroutine.yield(a, b, c)
            log(coroutine.destroy(b)) -- an owned one, from the middle
            log(coroutine.destroy(b))
            coroutine.yield()
            log(coroutine.create(idle, 'P'))
            coroutine.yield()
        end)
        local _, a, b, c = coroutine.resume(parent)
        for i = 1, 8 do log(i, coroutine.valid(i), coroutine.parent(i), coroutine.status(i)) end
        log(coroutine.destroy(b)) -- not ours to destroy
        log(coroutine.destroy(c))
        log(coroutine.resume(parent))
        log(coroutine.resume(parent))
        for i = 1, 9 do log(i, coroutine.valid(i), coroutine.parent(i), coroutine.status(i)) end
        log(coroutine.destroy(parent)) -- and all it owns, and what those own
        for i = 1, 9 do log(i, coroutine.valid(i), coroutine.parent(i), coroutine.status(i)) end
        log(coroutine.destroy(0))
        log(coroutine.destroy(-3))
        log(coroutine.destroy(50))
        log(coroutine.destroy()) -- itself: the main thread
        local mine = coroutine.create(idle, 'P')
        log(coroutine.parent(mine), coroutine.destroy(mine), coroutine.valid(mine))
    )");
    RunScript(ctx, "self-destruction", R"(
        local t = coroutine.create(function()
            log('before', coroutine.id())
            coroutine.destroy()
            log('never')
        end)
        log(coroutine.resume(t, 1))
        log(coroutine.valid(t), coroutine.status(t))
        local u = coroutine.create(function(...) coroutine.destroy(coroutine.id()) log('never') end, 'LPR')
        log(coroutine.resume(u, 1, 2))
        log(coroutine.valid(u))
        -- From under a C call it can't yield: it runs on, a thread nobody knows.
        local v = coroutine.create(function()
            log(pcall(coroutine.destroy))
            log(coroutine.id(), coroutine.status(), coroutine.valid(), coroutine.parent(), coroutine.class())
            log(coroutine.create(function() end, 'P')) -- nobody to own it
            return 'ran on'
        end)
        log(coroutine.resume(v))
        log(coroutine.valid(v))
        -- A thread that destroys the one that resumed it.
        local outer, inner
        inner = coroutine.create(function() log(coroutine.destroy(outer)) return 'inner' end)
        outer = coroutine.create(function() log(coroutine.resume(inner)) return 'outer' end)
        log(coroutine.resume(outer))
        log(coroutine.valid(outer), coroutine.valid(inner))
    )");
    RunScript(ctx, "refused destruction", R"(
        local t = coroutine.create(function() end, nil, 39612)
        log(t, coroutine.destroy(t)) -- its object refuses to shut down
        log(coroutine.valid(t))
        log(coroutine.resume(t))
        log(coroutine.valid(t), coroutine.status(t))
    )");
}

DIFF_TEST(GZLua5_ScriptManyThreads, 0xc7c040)
{
    RunScript(ctx, "many", R"(
        local n, last = 0, nil
        for i = 1, 1500 do -- past the table's first bucket count
            last = coroutine.create(function(x) return x * 2 end, math.mod(i, 3) == 0 and 'P' or nil)
        end
        log(last)
        for i = 1, 1500 do
            if math.mod(i, 7) ~= 0 then
                local ok, v = coroutine.resume(i, i)
                n = n + v
            end
        end
        log(n, coroutine.status(7), coroutine.status(8), coroutine.status(21))
    )");
}

// ---- the same from C++ ----

int __cdecl YieldTwo(lua_State *L)
{
    lua_settop(L, 0);
    cIGZLua5Thread *const thread = nGZLua5::ThreadOf(L);
    thread->PushNumber(11);
    thread->PushString("yielded from C");
    thread->YieldThread(2);
    return -1; // what lua_yield answers
}

DIFF_TEST(GZLua5_Threads, 0xc79430)
{
    World world(ctx);
    Compare(world, "threads", [&](World &) {
        Interpreter lua;
        cIGZLua5Thread *thread = reinterpret_cast<cIGZLua5Thread *>(&gKeep);
        const auto create = [&](const char *script, uint32_t flags, uint32_t classId) {
            Log("LoadString %d", lua.main->LoadString(script));
            thread = reinterpret_cast<cIGZLua5Thread *>(&gKeep);
            const int32_t id = lua.lua5->CreateThread(&thread, flags, classId);
            Log("CreateThread %d: %s, stack %s", id, ThreadName(thread).c_str(), StackOf(lua.L).c_str());
            if (!thread) return id;
            Log("valid %d, status %d, same as GetThread %d, of this interpreter %d, stack %s", thread->IsValid(), thread->GetStatus(),
                lua.lua5->GetThread(id) == thread, thread->GetLua5() == lua.lua5, StackOf(thread->GetLuaState()).c_str());
            // The registry holds the thread's Lua value, under the state's address.
            lua_pushlightuserdata(lua.L, thread->GetLuaState());
            lua_rawget(lua.L, LUA_REGISTRYINDEX);
            Log("kept %d", lua_type(lua.L, -1) != LUA_TNIL && lua_tothread(lua.L, -1) == thread->GetLuaState());
            lua_settop(lua.L, -2);
            return id;
        };
        lua.main->Register(&YieldTwo, "yieldTwo");

        // The registry leads from the main state to the table of threads.
        lua_pushlightuserdata(lua.L, lua.L);
        lua_rawget(lua.L, LUA_REGISTRYINDEX);
        Log("the table is at +%d", int(static_cast<char *>(lua_touserdata(lua.L, -1)) - reinterpret_cast<char *>(lua.lua5)));
        lua.main->SetTop(0);

        // A creator whose thread object is not the table's: it can own nothing.
        void *made = nullptr;
        OfSide<Factory>(0xc76de0, &cGZLua5Thread::Create)(cIGZLua5Thread::kIid, &made);
        auto *const stranger = static_cast<cIGZLua5Thread *>(made);
        stranger->Init(lua.lua5, lua.L, 99);
        nGZLua5::UserStateOf(lua.L).thread = stranger;
        create("return 1", cIGZLua5::kOwnedByCreator, cGZLua5Thread::kClsid);
        nGZLua5::UserStateOf(lua.L).thread = lua.main;
        stranger->Release();
        lua.main->SetTop(0);

        const int32_t first = create("log('args', unpack(arg or {})) local a = coroutine.yield(1, 2, 3) log(a) return a, 'r'", 0, cGZLua5Thread::kClsid);
        lua.main->PushString("below");
        lua.main->PushNumber(5);
        int32_t results = -7;
        Log("Resume %d", lua.lua5->ResumeThread(first, 1, &results));
        Log("results %d, %s", results, StackOf(lua.L).c_str());
        lua.main->PushString("arg");
        Log("Resume %d", lua.lua5->ResumeThread(first, 1, nullptr)); // the results dropped
        lua.Stack("dropped");
        Log("finished: valid %d, status %d, id %d, GetThread %d", thread->IsValid(), thread->GetStatus(), thread->GetThreadId(),
            lua.lua5->GetThread(first) != nullptr);
        Log("last count %u", thread->Release());
        Log("Destroy %d", lua.lua5->DestroyThread(first));

        // Errors: to the handler (the default text for one that is not a string), or to nobody.
        for (const char *script : {"error('text', 0)", "error({})", "local x = 1 + {}", "error()"}) {
            const int32_t id = create(script, cIGZLua5::kKeepWhenFinished, kOtherThreadClass);
            Log("Resume %d", lua.lua5->ResumeThread(id, 0, nullptr));
            lua.Stack("after the error");
            const int32_t before = thread->GetStatus();
            const bool destroyed = thread->Destroy();
            Log("status %d, Destroy %d, then %d", before, destroyed, thread->GetStatus());
            Log("last count %u", thread->Release());
        }
        create("error('gone', 0)", 0, cGZLua5Thread::kClsid);
        Log("Resume %d", lua.lua5->ResumeThread(5 + 1, 0, &results));
        Log("results %d, %s", results, StackOf(lua.L).c_str());
        thread->Release();
        lua.main->SetTop(0);
        Log("Resume of nobody %d", lua.lua5->ResumeThread(1000, 0, &results));
        Log("results %d, %s", results, StackOf(lua.L).c_str());
        lua.lua5->SetErrorHandler(nullptr, false);
        Log("Resume without a handler %d", lua.lua5->ResumeThread(1000, 0, nullptr));
        lua.Stack("still");
        lua.lua5->SetErrorHandler(&RecordError, true);
        lua.main->SetTop(0);

        // A C function of the thread's that yields.
        const int32_t yields = create("return 'then', yieldTwo()", cIGZLua5::kOwnedByCreator, cGZLua5Thread::kClsid);
        Log("Resume %d", lua.lua5->ResumeThread(yields, 0, &results));
        lua.Stack("yielded");
        lua.main->PushBoolean(true);
        Log("Resume %d", lua.lua5->ResumeThread(yields, 1, &results));
        lua.Stack("returned");
        thread->Release();
        lua.main->SetTop(0);

        // No thread: an unknown class, one whose object refuses.
        create("return 1", 0, 0x77);
        create("return 1", cIGZLua5::kOwnedByCreator, kRefusingClass);
        lua.main->SetTop(0);

        // Destroyed by the interpreter, by itself, and left alive for Close.
        create("return 1", cIGZLua5::kOwnedByCreator, cGZLua5Thread::kClsid);
        lua_State *const state = thread->GetLuaState();
        Log("Destroy %d", lua.lua5->DestroyThread(thread->GetThreadId()));
        Log("the state's thread %d", nGZLua5::ThreadOf(state) != nullptr);
        lua_pushlightuserdata(lua.L, state);
        lua_rawget(lua.L, LUA_REGISTRYINDEX);
        lua.Stack("no longer kept");
        lua.main->SetTop(0);
        for (const int32_t nobody : {-1, 50, INT32_MAX}) Log("Destroy of nobody %d", lua.lua5->DestroyThread(nobody));
        Log("valid %d, status %d, id %d, Destroy %d, state %d, interpreter %d", thread->IsValid(), thread->GetStatus(), thread->GetThreadId(),
            thread->Destroy(), thread->GetLuaState() != nullptr, thread->GetLua5() != nullptr);
        Log("last count %u", thread->Release());
        create("return 1", 0, cGZLua5Thread::kClsid);
        Log("last count %u", thread->Release());
        const int32_t last = create("coroutine.yield()", cIGZLua5::kOwnedByCreator | cIGZLua5::kResumableByCreatorOnly, cGZLua5Thread::kClsid);
        Log("Resume %d", lua.lua5->ResumeThread(last, 0, nullptr));
        cIGZLua5Thread *const survivor = thread;
        Log("Close %d", lua.lua5->Close());
        Log("survivor: valid %d, status %d, id %d, state %d", survivor->IsValid(), survivor->GetStatus(), survivor->GetThreadId(), survivor->GetLuaState() != nullptr);
        Log("last count %u", survivor->Release());
        Log("Open again %d", lua.lua5->Open(0));
        Log("next id %d, main %d", (lua.main->LoadString("return 1"), lua.lua5->CreateThread(&thread, 0, cGZLua5Thread::kClsid)), lua.main->GetThreadId());
        thread->Release();
    });
}

} // namespace
