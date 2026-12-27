#include "gz/cGZLua5Coroutines.h"

#include "gz/FpuPrecision.h"
#include "gz/cGZLua5Internals.h"
#include "gz/cGZLua5Thread.h"
#include "gz/cGZLua5ThreadTable.h"
#include "gz/cIGZLua5.h"
#include "rz/StringKeyParser.h"

namespace nGZLua5 {

namespace {

constexpr int32_t kNoThread = -1;

struct LibraryFunction {
    const char *name;
    lua_CFunction function;
};
constexpr LibraryFunction kCoroutineLibrary[] = {
    {"resume", CoroutineResume}, {"create", CoroutineCreate}, {"wrap", CoroutineWrap},
    {"destroy", CoroutineDestroy}, {"valid", CoroutineValid}, {"id", CoroutineId},
    {"status", CoroutineStatus}, {"class", CoroutineClass}, {"parent", CoroutineParent},
};

int32_t OwnThreadId(lua_State *L)
{
    cIGZLua5Thread *thread = ThreadOf(L);
    return thread ? thread->GetThreadId() : kNoThread;
}

int32_t IdAt(lua_State *L, int index) { return static_cast<int32_t>(lua_tonumber(L, index)); }

uint32_t ThreadFlagsFromLetters(const char *letters)
{
    uint32_t flags = 0;
    for (; *letters; ++letters) {
        switch (*letters) {
        case 'L': case 'l': flags |= cIGZLua5::kKeepWhenFinished; break;
        case 'P': case 'p': flags |= cIGZLua5::kOwnedByCreator; break;
        case 'R': case 'r': flags |= cIGZLua5::kResumableByCreatorOnly; break;
        }
    }
    return flags;
}

} // namespace

bool __cdecl InstallCoroutineLibrary(cIGZLua5 *lua5)
{
    const ScopedLuaPrecision precision;
    cIGZLua5Thread *thread = lua5->GetMainThread();
    const int32_t top = thread->GetTop();
    thread->GetGlobal("coroutine");
    const bool hasTable = thread->Type(-1) == LUA_TTABLE;
    if (hasTable) {
        for (const LibraryFunction &entry : kCoroutineLibrary) {
            thread->PushString(entry.name);
            thread->PushCClosure(entry.function, 0);
            thread->RawSet(-3);
        }
    }
    thread->SetTop(top);
    return hasTable;
}

int32_t __cdecl ThreadIdArgument(lua_State *L)
{
    if (lua_gettop(L) <= 0) return OwnThreadId(L);
    if (lua_type(L, -1) != LUA_TNUMBER) luaL_typerror(L, 1, "numeric thread ID");
    return IdAt(L, -1);
}

int __cdecl CoroutineCreate(lua_State *L)
{
    const ScopedLuaPrecision precision;
    const int argumentCount = lua_gettop(L);
    int32_t threadId = kNoThread;
    if (argumentCount < 1 || lua_type(L, 1) != LUA_TFUNCTION || lua_iscfunction(L, 1)) {
        luaL_error(L, "Lua function is expected as the first parameter.");
    } else {
        uint32_t flags = 0;
        if (argumentCount > 1 && lua_type(L, 2) != LUA_TNIL) {
            luaL_checktype(L, 2, LUA_TSTRING);
            flags = ThreadFlagsFromLetters(lua_tostring(L, 2));
        }
        // ORIGINAL-BUG: 0xc7be80 hands ParseNumber a null text when the class id is neither a string nor a number.
        const uint32_t classId =
            argumentCount > 2 ? StringKeyParser::ParseNumber(lua_tostring(L, 3)) : cGZLua5Thread::kClsid;
        cGZLua5ThreadTable *threads = cGZLua5ThreadTable::FromState(L);
        lua_settop(L, -argumentCount); // the function alone
        threadId = threads->CreateThread(L, flags, classId);
    }
    lua_pushnumber(L, threadId);
    return 1;
}

int __cdecl CoroutineWrap(lua_State *L)
{
    const ScopedLuaPrecision precision;
    CoroutineCreate(L);
    lua_pushcclosure(L, ResumeWrapped, 1);
    return 1;
}

int __cdecl ResumeWrapped(lua_State *L)
{
    // As resume, but whatever happens the caller gets what is left on the stack: an error's message like any result.
    lua_pushnumber(L, IdAt(L, lua_upvalueindex(1)));
    lua_insert(L, 1);
    cGZLua5ThreadTable *threads = cGZLua5ThreadTable::FromState(L);
    const int argumentCount = lua_gettop(L) - 1;
    threads->Resume(L, IdAt(L, 1), argumentCount);
    return lua_gettop(L) - 1;
}

int __cdecl CoroutineResume(lua_State *L)
{
    const ScopedLuaPrecision precision;
    const int argumentCount = lua_gettop(L);
    cGZLua5ThreadTable *threads = cGZLua5ThreadTable::FromState(L);
    if (argumentCount > 0 && threads->Resume(L, IdAt(L, 1), argumentCount - 1) == LUA_OK) {
        lua_pushboolean(L, true);
        const int resultCount = lua_gettop(L) - 1; // without the id
        lua_insert(L, -resultCount);
        return resultCount;
    }
    // ORIGINAL-BUG: 0xc7cf50 does this for a call without arguments too, where there is no message: the result is `false` and
    // the value below the function's stack (the function itself).
    lua_pushboolean(L, false);
    lua_insert(L, -2);
    return 2;
}

int __cdecl CoroutineDestroy(lua_State *L)
{
    const ScopedLuaPrecision precision;
    cGZLua5ThreadTable *threads = cGZLua5ThreadTable::FromState(L);
    const int32_t ownId = ThreadOf(L)->GetThreadId();
    const int32_t threadId = ThreadIdArgument(L);
    if (threadId <= 0 || !threads->IsThread(threadId)) {
        lua_pushboolean(L, false);
        if (threadId == 0)
            lua_pushfstring(L, "Destruction of the main Lua thread is disallowed.");
        else
            lua_pushfstring(L, "Bad Lua thread ID: %d", threadId);
        return 2;
    }

    const bool destroyed = threads->DestroyThread(L, threadId);
    lua_pushboolean(L, destroyed);
    if (!destroyed) {
        lua_pushfstring(L, "Lua thread %d can only be killed by itlself or its parent.", threadId);
        return 2;
    }
    // A thread that destroyed itself never runs on: it yields for good, unless a C call is in the way.
    if (ownId == threadId && L->cCallDepth == 0) return lua_yield(L, 1);
    return 1;
}

int __cdecl CoroutineValid(lua_State *L)
{
    const ScopedLuaPrecision precision;
    const int32_t threadId = ThreadIdArgument(L);
    lua_pushboolean(L, threadId != kNoThread && cGZLua5ThreadTable::FromState(L)->IsThread(threadId));
    return 1;
}

int __cdecl CoroutineId(lua_State *L)
{
    const ScopedLuaPrecision precision;
    lua_pushnumber(L, OwnThreadId(L));
    return 1;
}

int __cdecl CoroutineStatus(lua_State *L)
{
    const ScopedLuaPrecision precision;
    const char *status = "invalid";
    switch (cGZLua5ThreadTable::FromState(L)->GetStatus(ThreadIdArgument(L))) {
    case cIGZLua5Thread::kDead: status = "dead"; break;
    case cIGZLua5Thread::kSuspended: status = "suspended"; break;
    case cIGZLua5Thread::kRunning: status = "running"; break;
    }
    lua_pushstring(L, status);
    return 1;
}

int __cdecl CoroutineClass(lua_State *L)
{
    const ScopedLuaPrecision precision;
    // ORIGINAL-BUG: 0xc7bd90 converts the id as a signed number, so an id with the top bit set comes out negative.
    lua_pushnumber(L, static_cast<int32_t>(cGZLua5ThreadTable::FromState(L)->GetClassId(ThreadIdArgument(L))));
    return 1;
}

int __cdecl CoroutineParent(lua_State *L)
{
    const ScopedLuaPrecision precision;
    lua_pushnumber(L, cGZLua5ThreadTable::FromState(L)->GetCreatorId(ThreadIdArgument(L)));
    return 1;
}

} // namespace nGZLua5
