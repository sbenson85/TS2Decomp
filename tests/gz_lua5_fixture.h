#pragma once
// Shared by the Lua interpreter's tests (tests/gz_lua5_*.cpp): one scenario, run against the original's classes and against
// ours, each writing a log; the logs must be equal.
//
// How the two sides run
// - Both use our build of the Lua library (ts2lua50: third-party code, on neither side under test here) with real states: the
//   original's calls into the image's copy are sent to ours by the game's own hook table (src/hook/tables/Lua50Redirect.cpp), so
//   the original classes run as they would beside ours in the hooked game, and a state never meets two libraries. That ours
//   behaves as the image's copy does is tests/gz_lua50_library.cpp's subject. What differs is who
//   made the interpreter: the original factories 0xc76d30 / 0xc76de0 or cGZLua5::Create / cGZLua5Thread::Create. Everything
//   after that goes through the object's own vtables, so every slot of the original's tables meets the same slot of ours.
// - Stood in for on both sides: GZCOM() (0x1ae18d: Com below, whose class objects are the running side's), the x87 precision
//   functions (0x9cfec4 / 0x9cfeee: a pretended control word that starts at single precision; every change is logged, so
//   each scope of every function shows in the log; the real ones have their own test, gz_lua5_fpu.cpp), the image's operator
//   new / delete (the process heap) and the allocator service (0x10c95d4).
// - The tag counter (0x11032cc) is one cell for both sides: put back before each run.
//
// What the log does not compare: addresses. Objects are written by thread id, functions of the classes by their RVA (each
// side's own address of it, kFunctions), anything else as its kind.
#include "cas_logged_allocator.h"
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"

#include "game/game.h"
#include "gz/FpuPrecision.h"
#include "gz/cGZLua5.h"
#include "gz/cGZLua5Coroutines.h"
#include "gz/cGZLua5Internals.h"
#include "gz/cGZLua5TagMethods.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZLua5DebugServer.h"
#include "hook/hooks.h"
#include "rz/StaticGetters.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <optional>
#include <string>
#include <vector>

namespace luafx {

enum class Side { Original, Ours };

inline Side gSide = Side::Original;
inline std::vector<std::string> gLog;
inline int gPrecision = 0;
inline int gKeep = 0; // the address of a value scripts and callbacks may hold as a pointer

inline void Log(const char *format, ...)
{
    const difftest::NotCounted quiet;
    char text[2048];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gLog.emplace_back(text);
}

struct Function {
    uint32_t rva;
    const void *ours;
};
inline const Function kFunctions[] = {
    {0xc79db0, reinterpret_cast<const void *>(&nGZLua5::Alert)},
    {0xc79e10, reinterpret_cast<const void *>(&nGZLua5::DefaultErrorHandler)},
    {0xc7be80, reinterpret_cast<const void *>(&nGZLua5::CoroutineCreate)},
    {0xc7d350, reinterpret_cast<const void *>(&nGZLua5::CoroutineWrap)},
    {0xc7cf50, reinterpret_cast<const void *>(&nGZLua5::CoroutineResume)},
    {0xc7c390, reinterpret_cast<const void *>(&nGZLua5::CoroutineDestroy)},
    {0xc7d2b0, reinterpret_cast<const void *>(&nGZLua5::CoroutineValid)},
    {0xc7c830, reinterpret_cast<const void *>(&nGZLua5::CoroutineId)},
    {0xc7d1f0, reinterpret_cast<const void *>(&nGZLua5::CoroutineStatus)},
    {0xc7bd90, reinterpret_cast<const void *>(&nGZLua5::CoroutineClass)},
    {0xc7cdb0, reinterpret_cast<const void *>(&nGZLua5::CoroutineParent)},
    {0xc7d660, reinterpret_cast<const void *>(&nGZLua5::ResumeWrapped)},
    {0xc87cc0, reinterpret_cast<const void *>(&nGZLua5::Tag)},
    {0xc87b70, reinterpret_cast<const void *>(&nGZLua5::SetTag)},
    {0xc87be0, reinterpret_cast<const void *>(&nGZLua5::SetTagMethod)},
    {0xc87440, reinterpret_cast<const void *>(&nGZLua5::GetTagMethod)},
    {0xc87890, reinterpret_cast<const void *>(&nGZLua5::NewTag)},
    {0xc87320, reinterpret_cast<const void *>(&nGZLua5::CopyTagMethods)},
    {0xc87510, reinterpret_cast<const void *>(&nGZLua5::Globals)},
    {0xc87e80, reinterpret_cast<const void *>(&nGZLua5::Reallocate)},
    {0xc87ea0, reinterpret_cast<const void *>(&nGZLua5::Free)},
};

// A code address: the RVA of the class function it is on the running side, else its place in this program (a function of the
// test's or of our Lua library: the same address on both sides) or in the image.
inline std::string FunctionName(const void *code)
{
    if (!code) return "null";
    for (const Function &f : kFunctions) {
        const void *const mine = gSide == Side::Original ? GameAddress<void>(f.rva) : f.ours;
        if (code != mine) continue;
        char text[16];
        std::snprintf(text, sizeof text, "0x%x", f.rva);
        return text;
    }
    const auto word = reinterpret_cast<uintptr_t>(code);
    const auto image = reinterpret_cast<uintptr_t>(GameAddress<void>(0));
    char text[24];
    const auto program = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    if (word - image >= 0x1400000)
        std::snprintf(text, sizeof text, "program+%x", unsigned(word - program));
    else
        std::snprintf(text, sizeof text, "image+%x", unsigned(word - image));
    return text;
}

// The function of the running side: the image's at `rva` or ours.
template <class Fn> Fn OfSide(uint32_t rva, Fn ours)
{
    return gSide == Side::Original ? reinterpret_cast<Fn>(GameAddress<void>(rva)) : ours;
}

inline std::string ThreadName(cIGZLua5Thread *thread)
{
    return thread ? "thread " + std::to_string(thread->GetThreadId()) : "no thread";
}

inline void LogCountsOf(cIGZUnknown *object)
{
    const uint32_t up = object->AddRef();
    const uint32_t down = object->Release();
    Log("counts %u, %u", up, down);
}

// ---- a state's stack, read with the library itself ----

inline std::string ValueAt(lua_State *L, int index)
{
    char text[64];
    switch (lua_type(L, index)) {
    case LUA_TNONE: return "none";
    case LUA_TNIL: return "nil";
    case LUA_TBOOLEAN: return lua_toboolean(L, index) ? "true" : "false";
    case LUA_TLIGHTUSERDATA: {
        const auto word = reinterpret_cast<uintptr_t>(lua_touserdata(L, index));
        std::snprintf(text, sizeof text, word < 0x10000 ? "light %x" : "light", unsigned(word));
        return text;
    }
    case LUA_TNUMBER: std::snprintf(text, sizeof text, "%.17g", lua_tonumber(L, index)); return text;
    case LUA_TSTRING: {
        // By length: strings may hold zeros. (lua_tostring on a string changes nothing.)
        const std::string value(lua_tostring(L, index), lua_strlen(L, index));
        std::string out = "'";
        for (const char c : value) out += c ? std::string(1, c) : "\\0";
        return out + "'";
    }
    case LUA_TTABLE: return "table";
    case LUA_TFUNCTION: return lua_iscfunction(L, index) ? "C " + FunctionName(reinterpret_cast<const void *>(lua_tocfunction(L, index)))
                                                         : std::string("function");
    default: return lua_typename(L, lua_type(L, index));
    }
}

inline std::string StackOf(lua_State *L)
{
    std::string out = "[";
    const int top = lua_gettop(L);
    for (int i = 1; i <= top; ++i) out += (i > 1 ? ", " : "") + ValueAt(L, i);
    return out + "]";
}

// ---- the script function log(...) ----

inline int __cdecl LogArguments(lua_State *L)
{
    const difftest::NotCounted quiet;
    Log("log %s", StackOf(L).c_str());
    return 0;
}

inline void __cdecl RecordError(cIGZLua5Thread *thread, int32_t error, const char *message)
{
    const difftest::NotCounted quiet;
    Log("error %d on %s: %s", error, ThreadName(thread).c_str(), message ? message : "(null)");
}

// ---- fakes: cIGZLua5DebugServer, cIGZCOM ----

struct Server : cIGZLua5DebugServer {
    int count = 0;
    bool initResult = true;
    cIGZLua5 *lua5 = nullptr;
    cIGZLua5 *claimed = nullptr; // what GetLua5 answers instead of `lua5`, when set

    bool QueryInterface(uint32_t, void **) override { Log("server.QueryInterface"); return false; }
    uint32_t AddRef() override { Log("server.AddRef"); return uint32_t(++count); }
    uint32_t Release() override { Log("server.Release"); return uint32_t(--count); }
    bool Init(cIGZLua5 *interpreter, const LuaAllocator *allocator) override
    {
        Log("server.Init(allocator %s, %s)", FunctionName(reinterpret_cast<const void *>(allocator->reallocate)).c_str(),
            FunctionName(reinterpret_cast<const void *>(allocator->release)).c_str());
        lua5 = interpreter;
        return initResult;
    }
    void Shutdown() override { Log("server.Shutdown"); }
    cIGZLua5 *GetLua5() override { Log("server.GetLua5"); return claimed ? claimed : lua5; }
    void OnThreadCreated(cIGZLua5Thread *thread, cIGZLua5Thread *parent) override
    {
        Log("server.OnThreadCreated(%s, %s)", ThreadName(thread).c_str(), ThreadName(parent).c_str());
    }
    void OnDebuggingStarted(cIGZLua5Thread *mainThread, uint32_t options) override
    {
        Log("server.OnDebuggingStarted(%s, %x)", ThreadName(mainThread).c_str(), options);
    }
    void UnidentifiedSlot8() override { Log("server slot 8"); }
    void UnidentifiedSlot9() override { Log("server slot 9"); }
    void UnidentifiedSlot10() override { Log("server slot 10"); }
    void UnidentifiedSlot11() override { Log("server slot 11"); }
    void UnidentifiedSlot12() override { Log("server slot 12"); }
    void Break() override { Log("server.Break"); }
};

// Class ids scripts and tests ask threads of, besides cGZLua5Thread's.
constexpr uint32_t kOtherThreadClass = 0x1234;    // a cGZLua5Thread too
constexpr uint32_t kHighThreadClass = 0xf0001234; // the same, an id with the top bit set
constexpr uint32_t kRefusingClass = 0x5678;       // one whose Init (slot 7) answers false
constexpr uint32_t kStubbornClass = 0x9abc;       // one whose Shutdown (slot 8) answers false

using Factory = bool(__cdecl *)(uint32_t iid, void **out);

inline bool __fastcall RefuseInit(void *, void *, cIGZLua5 *, lua_State *, int32_t id)
{
    Log("refused Init(%d)", id);
    return false;
}
inline bool __fastcall RefuseShutdown(void *, void *)
{
    Log("refused Shutdown");
    return false;
}

struct Com : cIGZCOM {
    Server *server = nullptr; // the debug server's class object
    bool hasLibrary = true;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        Log("com.GetClassObject(%x, %x)", classId, iid);
        if (classId == cIGZLua5DebugServer::kClsid) {
            if (!server) return 0xabcdef00;
            server->AddRef();
            *out = static_cast<cIGZLua5DebugServer *>(server);
            return 1;
        }
        const bool known = classId == cGZLua5Thread::kClsid || classId == kOtherThreadClass || classId == kHighThreadClass ||
                           classId == kRefusingClass || classId == kStubbornClass;
        if (!known) return 0xabcdef00; // the answer is al
        const uint32_t answer = 0xabcdef00u | uint32_t(OfSide<Factory>(0xc76de0, &cGZLua5Thread::Create)(iid, out));
        if (classId == kRefusingClass) Patch(*out, 7, shape::CodeOf(&RefuseInit));
        if (classId == kStubbornClass) Patch(*out, 8, shape::CodeOf(&RefuseShutdown));
        return answer;
    }
    cIGZFrameWork *FrameWork() override { return nullptr; }
    bool AddLibrary(const cIGZString &path) override { Log("com.AddLibrary(%s)", path.ToChar()); return hasLibrary; }
    void FreeUnusedLibraries() override {}
    bool CreateGuid(uint32_t *) override { return false; }
    bool CreateGuids(uint32_t *, uint32_t) override { return false; }
    bool RealInit() override { return false; }
    void RealShutdown() override {}
    void SetServiceRunning(bool) override {}
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { return 0; }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { return 0; }

    // Gives the thread face a copy of its own vtable with one slot replaced.
    static void Patch(void *face, unsigned slot, void *code)
    {
        static void *tables[2][100];
        void **const table = tables[slot == 8];
        std::memcpy(table, *static_cast<void **>(face), sizeof tables[0]);
        table[slot] = code;
        *static_cast<void ***>(face) = table;
    }
};
inline Com *gCom = nullptr;

inline cIGZCOM *__cdecl StandGZCOM() { return gCom; }

inline int32_t __cdecl StandGetPrecision() { return gPrecision; }
inline void __cdecl StandSetPrecision(int32_t precision)
{
    Log("precision %d", precision);
    gPrecision = precision;
}

inline void *__cdecl ImageNew(size_t size) { return ::operator new(size); }
inline void __cdecl ImageDelete(void *block, size_t) { ::operator delete(block); }

// The image's Lua library sent to ours for the fixture's lifetime, by the entries of the hook table.
struct LuaRedirect {
    LuaRedirect()
    {
        for (const HookSpec *hook : RegisteredHooks())
            if (std::strncmp(hook->name, "Lua50_", 6) == 0) patches.emplace_back(hook->rva, hook->replacement);
    }
    std::deque<shape::CodePatch> patches; // (a patch does not move)
};

// The image's UCRT streams, which its Lua library's io functions use and the harness leaves unmade: __acrt_initialize_stdio
// (0x838d0d, a .CRT$XIC initialiser; its __piob cell 0x10dfcb4 is null until then), once per process.
inline void PrepareImageStdio(difftest::Context &ctx)
{
    if (*ctx.image.At<void *>(0x10dfcb4) == nullptr) ctx.Original<int(__cdecl *)()>(0x838d0d)();
}

// Everything stood in for; one per test.
struct World {
    // Which Lua library the original's classes run on: ours, or the image's own copy. With their own, a scenario may not touch
    // a state itself.
    enum class Library { Ours, Own };

    explicit World(difftest::Context &ctx, Library library = Library::Ours)
        : ctx(ctx), allocator(ctx), tagCounter(ctx.image.At<int32_t>(0x11032cc)), savedTag(*tagCounter)
    {
        gCom = &com;
        if (library == Library::Own) {
            PrepareImageStdio(ctx);
        } else {
            lua.emplace();
            if (lua->patches.size() < 75)
                ctx.Fail("the hook table sends only %zu functions of the Lua library to ours", lua->patches.size());
        }
    }
    ~World()
    {
        *tagCounter = savedTag;
        gCom = nullptr;
        gLog.clear();
    }
    World(const World &) = delete;
    World &operator=(const World &) = delete;

    // Starts a side's run: its log, its class objects, single precision, no tag handed out.
    void Begin(Side side)
    {
        gSide = side;
        gLog.clear();
        gLog.reserve(1024); // no growth inside a DeleteRecorder window
        gPrecision = 0;
        com.server = nullptr;
        com.hasLibrary = true;
        *tagCounter = 0;
    }

    difftest::Context &ctx;
    Com com;
    castest::LoggedAllocator allocator;
    int32_t *tagCounter;
    int32_t savedTag;
    std::optional<LuaRedirect> lua;
    shape::CodePatch imageNew{0x824632u, shape::CodeOf(&ImageNew)};
    shape::CodePatch imageDelete{0x824624u, shape::CodeOf(&ImageDelete)};
    shape::StandIn gzcom{0x1ae18du, static_cast<cIGZCOM *(*)()>(&::GZCOM), &StandGZCOM};
    shape::StandIn getPrecision{0x9cfec4u, &::GetFpuPrecision, &StandGetPrecision};
    shape::StandIn setPrecision{0x9cfeeeu, &::SetFpuPrecision, &StandSetPrecision};
};

// Runs `scenario(world)` on both sides and compares the logs, the blocks left over and the precision at the end.
template <class Scenario> void Compare(World &world, const char *label, Scenario &&scenario)
{
    std::vector<std::string> logs[2];
    long long left[2];
    for (const Side side : {Side::Original, Side::Ours}) {
        world.ctx.Mark(label);
        world.Begin(side);
        difftest::AllocationCounter counter;
        scenario(world);
        counter.Stop();
        const difftest::NotCounted quiet;
        const int i = side == Side::Ours;
        left[i] = counter.Blocks();
        if (gPrecision != 0) Log("left at precision %d", gPrecision);
        logs[i] = gLog;
        ++world.ctx.cases;
    }
    size_t i = 0;
    while (i < logs[0].size() && i < logs[1].size() && logs[0][i] == logs[1][i]) ++i;
    if (i < logs[0].size() || i < logs[1].size())
        world.ctx.Fail("%s: line %zu of %zu / %zu: original '%s', ours '%s'", label, i, logs[0].size(), logs[1].size(),
                       i < logs[0].size() ? logs[0][i].c_str() : "(end)", i < logs[1].size() ? logs[1][i].c_str() : "(end)");
    if (left[0] != left[1]) world.ctx.Fail("%s: %lld blocks left by the original, %lld by ours", label, left[0], left[1]);
    char wanted[2];
    if (GetEnvironmentVariableA("TS2_LUA5_LOG", wanted, sizeof wanted)) // the original's log, for reading
        for (const std::string &line : logs[0]) std::fprintf(stderr, "%s: %s\n", label, line.c_str());
}

// An interpreter of the running side, closed and released at the end of its scope. Errors are recorded unless told otherwise.
struct Interpreter {
    static constexpr uint32_t kEverything = 0x7e;

    explicit Interpreter(uint32_t flags = 0x3e, bool recordErrors = true)
    {
        void *out = nullptr;
        OfSide<Factory>(0xc76d30, &cGZLua5::Create)(cIGZLua5::kIid, &out);
        lua5 = static_cast<cIGZLua5 *>(out);
        if (recordErrors) lua5->SetErrorHandler(&RecordError, false);
        Log("Open %d", lua5->Open(flags));
        main = lua5->GetMainThread();
        main->Register(&LogArguments, "log");
        L = main->GetLuaState();
        lua5->SetGCThreshold(100000); // no collection in the middle of a scenario unless it asks for one
    }
    ~Interpreter()
    {
        Log("Close %d", lua5->Close());
        Log("count %u", lua5->Release());
    }
    Interpreter(const Interpreter &) = delete;
    Interpreter &operator=(const Interpreter &) = delete;

    void Run(const char *script)
    {
        const int32_t error = main->DoString(script);
        Log("DoString %d %s", error, StackOf(L).c_str());
        main->SetTop(0);
    }
    // The same through the library alone, so at single precision: each script function changes it itself. Not for a script
    // that raises an error (narrowed: gz_lua5_coroutines.cpp).
    void RunAtSinglePrecision(const char *script)
    {
        const int error = lua_dostring(L, script);
        Log("lua_dostring %d %s", error, StackOf(L).c_str());
        lua_settop(L, 0);
    }
    void Stack(const char *what) const { Log("%s: %s", what, StackOf(L).c_str()); }

    cIGZLua5 *lua5;
    cIGZLua5Thread *main;
    lua_State *L;
};

} // namespace luafx
