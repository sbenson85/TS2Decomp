// Differential tests for cGZLua5 (src/gz/cGZLua5.cpp), the interpreter: its factory and cGZLua5Thread's, a new object's
// layout, the reference counting and the deleting destructors on every face, opening and closing, the error handlers and the
// debug server. How the two sides run: gz_lua5_fixture.h.
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/cGZLua5.jsonl):
// - 0xc771c0 (cGZLua5's constructor), 0xc77270 (cGZLua5Thread's): the addresses in a new object are compared as what they are: its own
//   tables (stored at 0xc7720a, 0xc77213 and 0xc77221; 0xc77278 and 0xc77280) as the pair, its own fields by offset, a heap block as
//   "a block", the vbptr (0xc771d0) as the two offsets behind it (the vbtable is the compiler's in both);
// - 0xc79e10 (DefaultErrorHandler): the report it builds and drops is read out of the string blocks it frees. The blocks' number and
//   sizes are not compared (the original appends piece by piece, 0xc79feb to 0xc7a2c5), only the finished text;
// - 0xc79e10 (DefaultErrorHandler): no null message: both take its length (0xc7a200) and crash;
// - 0xc78b10 (Open): not run with a Lua that finds no memory for a state (the null tested at 0xc78b43);
// - 0xc771c0 (cGZLua5's constructor): not run as a base class's (its flag, tested at 0xc771c1: the one caller passes 1);
// - 0xc79810 (StopDebugging): no server without another holder: its count is given up (0xc7983e) before Shutdown is called
//   (0xc79845).
//
// Functions under test:
//   0xc76d30 Create, 0xc76de0 Create, 0xc771c0 cGZLua5, 0xc77270 cGZLua5Thread, 0xc772a5 ~cGZLua5, 0xc772b0 ~cGZLua5,
//   0xc77400 ~cGZLua5Thread, 0xc7748a AddRef, 0xc77495 AddRef, 0xc774a0 AddRef, 0xc774c0 GetMainThread, 0xc77690 Close,
//   0xc77ba0 GetGCCount, 0xc77be0 GetGCThreshold, 0xc77fb0 StartDebugging, 0xc78b00 BreakIntoDebugger, 0xc78b10 Open,
//   0xc79034 QueryInterface, 0xc7903f QueryInterface, 0xc79050 QueryInterface, 0xc790c0 QueryInterface,
//   0xc790fb QueryInterface, 0xc79355 Release, 0xc79360 Release, 0xc79370 Release, 0xc79520 SetErrorHandler,
//   0xc79590 SetGCThreshold, 0xc79810 StopDebugging, 0xc79e10 DefaultErrorHandler, 0xc7cb30 ReportThreads.
#include "gz_lua5_fixture.h"

#include "vt_pairs.h"

#include <cstring>

namespace {

using namespace luafx;

const vtpair::Entry kInterpreterPairs[] = {
    {"cGZLua5+0", cGZLua5::kOriginalVTable, &cGZLua5::OwnVTable},
    {"cGZLua5+0x48", cGZLua5::kOriginalUnknownVTable, &cGZLua5::OwnUnknownVTable},
    {"cGZLua5+0x50", cGZLua5::kOriginalThreadVTable, &cGZLua5::OwnThreadVTable},
};
REGISTER_VT_PAIRS(kInterpreterPairs);

constexpr uint32_t kIidUnknown = 1;

cIGZLua5 *NewInterpreter()
{
    void *out = nullptr;
    OfSide<Factory>(0xc76d30, &cGZLua5::Create)(cIGZLua5::kIid, &out);
    return static_cast<cIGZLua5 *>(out);
}
cIGZLua5Thread *NewThreadObject()
{
    void *out = nullptr;
    OfSide<Factory>(0xc76de0, &cGZLua5Thread::Create)(cIGZLua5Thread::kIid, &out);
    return static_cast<cIGZLua5Thread *>(out);
}

// The words of a new object of `size` bytes.
void LogWords(const void *object, unsigned size)
{
    const auto base = reinterpret_cast<uintptr_t>(object);
    const vtpair::Side side = gSide == Side::Original ? vtpair::Side::Original : vtpair::Side::Ours;
    for (unsigned at = 0; at < size; at += 4) {
        uint32_t word;
        std::memcpy(&word, static_cast<const char *>(object) + at, 4);
        bool table = false;
        for (const uint32_t rva : {cGZLua5::kOriginalVTable, cGZLua5::kOriginalUnknownVTable, cGZLua5::kOriginalThreadVTable,
                                   cGZLua5Thread::kOriginalVTable, cGZLua5Thread::kOriginalThreadVTable}) {
            if (!vtpair::IsTableOf(word, side, rva)) continue;
            Log("+%x: the table %x", at, rva);
            table = true;
        }
        if (table) continue;
        const std::string code = word > 0x10000 ? FunctionName(reinterpret_cast<const void *>(uintptr_t(word))) : "";
        if (size == sizeof(cGZLua5) && at == 4) {
            const int32_t *const vbtable = reinterpret_cast<const int32_t *>(uintptr_t(word));
            Log("+4: the vbtable, %d %d", vbtable[0], vbtable[1]);
        } else if (code.starts_with("0x")) {
            Log("+%x: %s", at, code.c_str());
        } else if (word - base < size) {
            Log("+%x: itself + %x", at, unsigned(word - base));
        } else if (word < 0x10000 || word >= 0xf0000000 || word == 0x3f800000) {
            Log("+%x: %x", at, word);
        } else {
            Log("+%x: a block", at);
        }
    }
}

DIFF_TEST(GZLua5_Factories, 0xc76d30)
{
    World world(ctx);
    Compare(world, "factories", [&](World &) {
        for (const bool interpreter : {true, false}) {
            const Factory create = interpreter ? OfSide<Factory>(0xc76d30, &cGZLua5::Create) : OfSide<Factory>(0xc76de0, &cGZLua5Thread::Create);
            for (const uint32_t iid : {cIGZLua5::kIid, cIGZLua5Thread::kIid, kIidUnknown, 0u, 0x12345678u, cGZLua5::kClsid, cGZLua5Thread::kClsid}) {
                void *out = &gKeep;
                const bool found = create(iid, &out);
                Log("%s for %x: %d, %s", interpreter ? "cGZLua5" : "cGZLua5Thread", iid, found, !out ? "null" : out == &gKeep ? "untouched" : "an object");
                if (!found) continue; // (the object is gone: the blocks left over are compared)
                auto *const face = static_cast<cIGZUnknown *>(out);
                for (const uint32_t other : {cIGZLua5::kIid, cIGZLua5Thread::kIid, kIidUnknown, 0u}) {
                    void *again = &gKeep;
                    const bool answer = face->QueryInterface(other, &again);
                    Log("QueryInterface(%x): %d, %s, at %+d", other, answer, !again ? "null" : "set",
                        answer ? int(static_cast<char *>(again) - static_cast<char *>(out)) : 0);
                    if (!answer) continue;
                    LogCountsOf(static_cast<cIGZUnknown *>(again));
                    Log("Release %u", face->Release());
                }
                LogCountsOf(face);
                Log("last %u", face->Release());
            }
        }
    });
}

DIFF_TEST(GZLua5_NewObjects, 0xc771c0)
{
    World world(ctx);
    Compare(world, "new objects", [&](World &) {
        cIGZLua5 *const lua5 = NewInterpreter();
        LogWords(lua5, sizeof(cGZLua5));
        cIGZLua5Thread *const main = lua5->GetMainThread();
        Log("the main thread is at +%d", int(reinterpret_cast<char *>(main) - reinterpret_cast<char *>(lua5)));
        Log("handler %s, server %d", FunctionName(reinterpret_cast<const void *>(lua5->GetErrorHandler())).c_str(), lua5->GetDebugServer() != nullptr);
        Log("id %d, state %d, interpreter %d, valid %d, status %d", main->GetThreadId(), main->GetLuaState() != nullptr, main->GetLua5() != nullptr,
            main->IsValid(), main->GetStatus());
        lua5->Release();
        cIGZLua5Thread *const thread = NewThreadObject();
        LogWords(reinterpret_cast<char *>(thread) - 8, sizeof(cGZLua5Thread));
        thread->Release();
    });
}

// Calls slot 3 of the cRZUnknown table at `face`, the deleting destructor.
using DeletingDestructor = void *(__thiscall *)(void *object, uint32_t flags);
void Delete(void *face, uint32_t flags, shape::DeleteRecorder &deletes, char *block, uint32_t size)
{
    DeletingDestructor const destroy = (*static_cast<DeletingDestructor **>(face))[3];
    deletes.Begin();
    void *const answer = destroy(face, flags);
    deletes.End();
    int ofBlock = 0;
    for (int i = 0; i < deletes.Count(); ++i) ofBlock += deletes.Is(i, block, size);
    Log("destroyed with %u: answers block + %d, deletes of the block %d, any %d", flags, int(static_cast<char *>(answer) - block), ofBlock,
        deletes.Deleted(block));
    if (!deletes.Deleted(block)) deletes.Begin(), ::operator delete(block), deletes.End();
    deletes.Release();
}

DIFF_TEST(GZLua5_DeletingDestructors, 0xc772b0)
{
    World world(ctx);
    shape::DeleteRecorder deletes;
    for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
        Compare(world, "thread's deleting destructor", [&](World &) {
            cIGZLua5Thread *const thread = NewThreadObject();
            cIGZLua5 *const holder = NewInterpreter();
            Log("holder's count %u", holder->AddRef());
            if (flags & 1) { // one that holds an interpreter
                holder->Open(0);
                thread->Init(holder, holder->GetMainThread()->GetLuaState(), 9);
                holder->Close();
            }
            char *const block = reinterpret_cast<char *>(thread) - 8;
            Delete(block, flags, deletes, block, sizeof(cGZLua5Thread));
            Log("holder's count %u", holder->Release());
            Log("holder's count %u", holder->Release());
        });
        for (const bool open : {false, true}) {
            Compare(world, open ? "open interpreter's deleting destructor" : "interpreter's deleting destructor", [&](World &) {
                cIGZLua5 *const lua5 = NewInterpreter();
                char *const whole = reinterpret_cast<char *>(lua5);
                if (open) {
                    lua5->Open(0x3e);
                    lua5->GetMainThread()->LoadString("return 1");
                    cIGZLua5Thread *made = nullptr;
                    lua5->CreateThread(&made, 0, cGZLua5Thread::kClsid);
                    Log("thread's count %u", made->Release());
                }
                Delete(whole + 0x48, flags, deletes, whole, sizeof(cGZLua5));
            });
        }
    }
    // Destroyed while it is debugged: the server is told. One left behind by a refused start only loses its count.
    for (const bool accepts : {true, false}) {
        Compare(world, "debugged interpreter's deleting destructor", [&](World &) {
            Server server;
            server.initResult = accepts;
            world.com.server = &server;
            cIGZLua5 *const lua5 = NewInterpreter();
            lua5->Open(0);
            Log("StartDebugging %d", lua5->StartDebugging(3, ""));
            Log("server %d", lua5->GetDebugServer() == &server);
            Delete(reinterpret_cast<char *>(lua5) + 0x48, 1, deletes, reinterpret_cast<char *>(lua5), sizeof(cGZLua5));
        });
    }
}

DIFF_TEST(GZLua5_OpenClose, 0xc78b10)
{
    World world(ctx);
    // Each library's flag alone, all, none, and flags that mean nothing: what the globals are then.
    for (const uint32_t flags : {0u, 1u, 2u, 4u, 8u, 0x10u, 0x20u, 0x40u, 0x7eu, 0x80u, 0xffffffffu}) {
        Compare(world, "open", [&](World &) {
            Interpreter lua(flags);
            Log("flags %x, GetTop %d", flags, lua.main->GetTop());
            for (const char *name : {"print", "io", "string", "math", "debug", "table", "coroutine", "tag", "globals", "strlen", "_TRACEBACK", "_ALERT", "_VERSION"}) {
                lua.main->GetGlobal(name);
                Log("%s: %s", name, ValueAt(lua.L, -1).c_str());
                lua.main->SetTop(0);
            }
            Log("Open again %d", lua.lua5->Open(flags));
            Log("the main thread: id %d, valid %d, status %d, user data %d", lua.main->GetThreadId(), lua.main->IsValid(), lua.main->GetStatus(),
                lua.main->GetUserData() != nullptr);
        });
    }
    Compare(world, "close", [&](World &) {
        cIGZLua5 *const lua5 = NewInterpreter();
        Log("Close a new one %d", lua5->Close());
        for (int round = 0; round < 3; ++round) {
            Log("Open %d", lua5->Open(0x3e));
            cIGZLua5Thread *const main = lua5->GetMainThread();
            LogCountsOf(lua5);
            cIGZLua5Thread *made[3];
            for (cIGZLua5Thread *&thread : made) {
                main->LoadString("return 1");
                Log("CreateThread %d", lua5->CreateThread(&thread, 0, cGZLua5Thread::kClsid));
            }
            made[0]->Destroy();
            Log("Close %d", lua5->Close());
            Log("Close again %d", lua5->Close());
            for (cIGZLua5Thread *thread : made) {
                Log("a thread left: id %d, interpreter %d", thread->GetThreadId(), thread->GetLua5() != nullptr);
                Log("last count %u", thread->Release());
            }
            Log("closed: id %d, state %d, interpreter %d, thread 0 %d", main->GetThreadId(), main->GetLuaState() != nullptr, main->GetLua5() != nullptr,
                lua5->GetThread(0) != nullptr);
            LogCountsOf(lua5);
        }
        Log("last %u", lua5->Release());

        // Clients release an open one: it lives on until Close.
        cIGZLua5 *const kept = NewInterpreter();
        kept->Open(0);
        Log("count %u", kept->Release());
        kept->AddRef();
        Log("Close %d", kept->Close());
        Log("last count %u", kept->Release());
    });
}

DIFF_TEST(GZLua5_GarbageCollector, 0xc77ba0)
{
    World world(ctx);
    Compare(world, "gc", [&](World &) {
        Interpreter lua;
        Log("count %d, threshold %d", lua.lua5->GetGCCount(), lua.lua5->GetGCThreshold());
        lua.main->DoString("held = string.rep('0123456789abcdef', 65536)"); // 1 MB
        Log("count %d", lua.lua5->GetGCCount());
        lua.main->DoString("held = nil");
        lua.lua5->SetGCThreshold(5000);
        Log("count %d, threshold %d", lua.lua5->GetGCCount(), lua.lua5->GetGCThreshold());
        lua.lua5->SetGCThreshold(0); // collects now
        Log("count %d, threshold %d", lua.lua5->GetGCCount(), lua.lua5->GetGCThreshold());
    });
}

// ---- error handlers ----

DIFF_TEST(GZLua5_ErrorHandlers, 0xc79520)
{
    World world(ctx);
    Compare(world, "error handlers", [&](World &) {
        Interpreter lua(0x3e, false);
        const auto handler = [&] { return FunctionName(reinterpret_cast<const void *>(lua.lua5->GetErrorHandler())); };
        Log("at first %s", handler().c_str());
        for (const GZLua5ErrorHandler given : {&RecordError, static_cast<GZLua5ErrorHandler>(nullptr)}) {
            for (const bool useDefault : {false, true}) {
                lua.lua5->SetErrorHandler(given, useDefault);
                Log("given %d, default %d: %s", given != nullptr, useDefault, handler().c_str());
                Log("DoString %d", lua.main->DoString("error('through the handler', 0)"));
                lua.Stack("after");
                lua.main->SetTop(0);
            }
        }
    });
}

DIFF_TEST(GZLua5_DefaultErrorHandler, 0xc79e10)
{
    World world(ctx);
    shape::DeleteRecorder deletes;
    Compare(world, "default error handler", [&](World &) {
        Interpreter lua;
        lua.main->LoadString("return 1");
        cIGZLua5Thread *thread = nullptr;
        lua.lua5->CreateThread(&thread, 0, cGZLua5Thread::kClsid);
        const GZLua5ErrorHandler handler = OfSide<GZLua5ErrorHandler>(0xc79e10, &nGZLua5::DefaultErrorHandler);
        const std::string big(2500, 'm');
        const auto report = [&](cIGZLua5Thread *of, int32_t error, const char *message) {
            deletes.Begin();
            handler(of, error, message);
            deletes.End();
            // The longest text it freed that starts as the report does.
            const char *text = "";
            for (int i = 0; i < deletes.Count(); ++i) {
                const char *const block = static_cast<const char *>(deletes.At(i).block);
                if (std::strncmp(block, "GZLua5", 6) == 0 && std::strlen(block) > std::strlen(text)) text = block;
            }
            // In pieces: a line of the log holds 2 KB.
            for (size_t at = 0, length = std::strlen(text); at < length; at += 1000) Log("report: %.1000s", text + at);
            deletes.Release();
        };
        for (int32_t error = -1; error <= 6; ++error) report(lua.main, error, "a message");
        report(thread, 1, "");
        report(nullptr, 3, "short");
        report(nullptr, 2, big.c_str());
        report(thread, INT32_MIN, "two\nlines %d %s");
        thread->Release();
        thread = NewThreadObject(); // its id is -1
        report(thread, 1, "of no thread");
        thread->Release();
    });
}

// ---- the debug server ----

DIFF_TEST(GZLua5_Debugging, 0xc77fb0)
{
    World world(ctx);
    Compare(world, "debugging", [&](World &) {
        Server server, stranger;
        Interpreter lua(0);
        lua.lua5->BreakIntoDebugger(); // nobody hears
        Log("StopDebugging %d", lua.lua5->StopDebugging());

        world.com.hasLibrary = false;
        for (const char *name : {static_cast<const char *>(nullptr), "", "Mine.dll", "A debug server with a longer name than the default's.dll"})
            Log("no library: StartDebugging %d", lua.lua5->StartDebugging(1, name));
        Log("server %d", lua.lua5->GetDebugServer() != nullptr);
        world.com.hasLibrary = true;
        Log("no class: StartDebugging %d", lua.lua5->StartDebugging(1, "Mine.dll"));
        Log("server %d", lua.lua5->GetDebugServer() != nullptr);

        // Threads there when it starts, and one made later.
        cIGZLua5Thread *threads[3];
        for (cIGZLua5Thread *&thread : threads) {
            lua.main->LoadString("return 1");
            lua.lua5->CreateThread(&thread, 0, cGZLua5Thread::kClsid);
        }
        world.com.server = &server;
        server.count = 1;
        Log("StartDebugging %d", lua.lua5->StartDebugging(0xabc, "Mine.dll"));
        Log("server %d", lua.lua5->GetDebugServer() == &server);
        Log("StartDebugging again %d", lua.lua5->StartDebugging(1, nullptr));
        lua.main->LoadString("return 1");
        cIGZLua5Thread *later = nullptr;
        lua.lua5->CreateThread(&later, 0, cGZLua5Thread::kClsid);
        lua.main->DoString("local t = coroutine.create(function() coroutine.create(function() end, 'P') coroutine.yield() end) coroutine.resume(t)");
        lua.lua5->BreakIntoDebugger();

        // It debugs somebody else's scripts meanwhile.
        server.claimed = reinterpret_cast<cIGZLua5 *>(&stranger);
        Log("claimed: StartDebugging %d", lua.lua5->StartDebugging(1, nullptr));
        Log("StopDebugging %d", lua.lua5->StopDebugging());
        Log("server %d", lua.lua5->GetDebugServer() == &server);
        server.claimed = nullptr;
        Log("StopDebugging %d", lua.lua5->StopDebugging());
        Log("server %d", lua.lua5->GetDebugServer() != nullptr);
        Log("StopDebugging again %d", lua.lua5->StopDebugging());

        // A server that refuses this interpreter stays; the next start only asks whom it debugs.
        server.initResult = false;
        Log("refused: StartDebugging %d", lua.lua5->StartDebugging(1, nullptr));
        Log("server %d", lua.lua5->GetDebugServer() == &server);
        Log("StartDebugging again %d", lua.lua5->StartDebugging(1, nullptr));
        server.initResult = true;
        server.claimed = reinterpret_cast<cIGZLua5 *>(&stranger);
        Log("Close %d", lua.lua5->Close());
        Log("server %d", lua.lua5->GetDebugServer() == &server); // not its server to stop
        server.claimed = nullptr;
        Log("Open %d", lua.lua5->Open(0));
        for (cIGZLua5Thread *thread : threads) thread->Release();
        later->Release();
        Log("Close with it %d", lua.lua5->Close());
        Log("server %d", lua.lua5->GetDebugServer() != nullptr);
    });
}

} // namespace
