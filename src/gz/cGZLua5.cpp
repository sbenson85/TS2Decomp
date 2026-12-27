#include "gz/cGZLua5.h"

#include "gz/FpuPrecision.h"
#include "gz/cGZLua5Coroutines.h"
#include "gz/cGZLua5Internals.h"
#include "gz/cGZLua5TagMethods.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"

#include <cstdlib>
#include <string>

namespace {

constexpr char kDefaultDebugServer[] = "GZLua5DebugServerD.dll";
constexpr char kNoErrorMessage[] = "<unknown description>";

constexpr cIGZLua5DebugServer::LuaAllocator kLuaAllocator = {nGZLua5::Reallocate, nGZLua5::Free};

const char *ErrorTypeName(int32_t errorCode)
{
    switch (errorCode) {
    case LUA_ERRRUN: return "Run-time";
    case LUA_ERRFILE: return "File-related";
    case LUA_ERRSYNTAX: return "Syntax";
    case LUA_ERRMEM: return "Allocation";
    default: return "Unknown";
    }
}

} // namespace

void *__cdecl nGZLua5::Reallocate(void *block, size_t, size_t newSize)
{
    return std::realloc(block, newSize);
}

void __cdecl nGZLua5::Free(void *block, size_t)
{
    std::free(block);
}

void __cdecl nGZLua5::DefaultErrorHandler(cIGZLua5Thread *thread, int32_t errorCode, const char *message)
{
    const std::string separator = "\n" + std::string(91, '=') + "\n";
    std::string report = "GZLua5 script error !\n\n";
    report += "  Thread ID :\t" + (thread ? std::to_string(thread->GetThreadId()) : std::string("Unknown")) + "\n";
    report += std::string(" Error Type :\t") + ErrorTypeName(errorCode) + "\n";
    report += separator + message + separator + "\n";
}

cGZLua5::cGZLua5() {}

cGZLua5::~cGZLua5() noexcept
{
    const ScopedLuaPrecision precision;
    if (mState) cGZLua5::Close();
}

const void *cGZLua5::OwnVTable()
{
    const cGZLua5 lua5;
    const void *const face = static_cast<const cIGZLua5 *>(&lua5);
    return *static_cast<const void *const *>(face);
}

const void *cGZLua5::OwnUnknownVTable()
{
    const cGZLua5 lua5;
    const void *const face = static_cast<const cRZUnknown *>(&lua5);
    return *static_cast<const void *const *>(face);
}

const void *cGZLua5::OwnThreadVTable()
{
    const cGZLua5 lua5;
    const void *const face = static_cast<const cIGZLua5Thread *>(&lua5);
    return *static_cast<const void *const *>(face);
}

bool __cdecl cGZLua5::Create(uint32_t iid, void **out)
{
    cRZUnknown *lua5 = new cGZLua5;
    lua5->AddRef();
    const bool found = lua5->QueryInterface(iid, out);
    lua5->Release();
    return found;
}

bool cGZLua5::QueryInterface(uint32_t iid, void **out)
{
    *out = nullptr;
    if (iid == cIGZLua5::kIid)
        *out = static_cast<cIGZLua5 *>(this);
    else if (iid == cIGZLua5Thread::kIid)
        *out = static_cast<cIGZLua5Thread *>(this);
    else
        return cRZUnknown::QueryInterface(iid, out);
    AddRef();
    return true;
}

uint32_t cGZLua5::AddRef()
{
    return cRZUnknown::AddRef();
}

uint32_t cGZLua5::Release()
{
    return cRZUnknown::Release();
}

cIGZLua5Thread *cGZLua5::GetMainThread()
{
    return this;
}

bool cGZLua5::Open(uint32_t flags)
{
    const ScopedLuaPrecision precision;
    if (mState) return false;
    lua_State *state = lua_open();
    if (!state || !mThreadTable.Initialise(this, state)) return false;
    mState = state;

    luaopen_base(mState);
    if (flags & kOpenIo) luaopen_io(mState);
    if (flags & kOpenString) luaopen_string(mState);
    if (flags & kOpenMath) luaopen_math(mState);
    if (flags & kOpenDebug) luaopen_debug(mState);
    if (flags & kOpenTable) luaopen_table(mState);
    if (flags & kOpenLua4Compatibility) nGZLua5::InstallLua4Compatibility(this);
    nGZLua5::InstallCoroutineLibrary(this);
    lua_settop(mState, 0);
    return true;
}

bool cGZLua5::Close()
{
    const ScopedLuaPrecision precision;
    if (mState) {
        if (mDebugServer && mDebugServer->GetLua5() == this) StopDebugging();
        mThreadTable.PrepareClose();
        lua_close(mState);
        mThreadTable.FinishClose();
        mState = nullptr;
    }
    return true;
}

int32_t cGZLua5::CreateThread(cIGZLua5Thread **out, uint32_t flags, uint32_t classId)
{
    const ScopedLuaPrecision precision;
    *out = nullptr;
    const int32_t threadId = mThreadTable.CreateThread(mState, flags, classId);
    if (threadId != -1) {
        *out = nGZLua5::ThreadOf(mThreadTable.FindState(threadId));
        (*out)->AddRef();
    }
    return threadId;
}

bool cGZLua5::DestroyThread(int32_t threadId)
{
    const ScopedLuaPrecision precision;
    return mThreadTable.DestroyThread(mState, threadId);
}

bool cGZLua5::ResumeThread(int32_t threadId, int32_t argumentCount, int32_t *resultCount)
{
    const ScopedLuaPrecision precision;
    const int32_t base = lua_gettop(mState) - argumentCount;
    const int32_t error = mThreadTable.Resume(mState, threadId, argumentCount);
    if (error != LUA_OK && mErrorHandler) {
        cIGZLua5Thread *thread = nGZLua5::ThreadOf(mThreadTable.FindState(threadId));
        const char *message = lua_tostring(mState, -1);
        mErrorHandler(thread, error, message ? message : kNoErrorMessage);
    }
    const int32_t count = lua_gettop(mState) - base;
    if (resultCount)
        *resultCount = count;
    else
        lua_settop(mState, -count - 1);
    return error == LUA_OK;
}

cIGZLua5Thread *cGZLua5::GetThread(int32_t threadId)
{
    const ScopedLuaPrecision precision;
    return nGZLua5::ThreadOf(mThreadTable.FindState(threadId));
}

int32_t cGZLua5::GetGCCount()
{
    const ScopedLuaPrecision precision;
    return lua_getgccount(mState);
}

int32_t cGZLua5::GetGCThreshold()
{
    const ScopedLuaPrecision precision;
    return lua_getgcthreshold(mState);
}

void cGZLua5::SetGCThreshold(int32_t kilobytes)
{
    const ScopedLuaPrecision precision;
    lua_setgcthreshold(mState, kilobytes);
}

void cGZLua5::SetErrorHandler(GZLua5ErrorHandler handler, bool useDefaultForNull)
{
    mErrorHandler = handler || !useDefaultForNull ? handler : nGZLua5::DefaultErrorHandler;
}

GZLua5ErrorHandler cGZLua5::GetErrorHandler()
{
    return mErrorHandler;
}

bool cGZLua5::StartDebugging(uint32_t options, const char *serverLibrary)
{
    if (!mDebugServer) {
        cRZString path(serverLibrary ? serverLibrary : "");
        if (path.IsEmpty()) path.FromChar(kDefaultDebugServer);
        if (!GZCOM()->AddLibrary(path)) return false;
        GZCOM()->GetClassObject(cIGZLua5DebugServer::kClsid, cIGZLua5DebugServer::kIid, mDebugServer.AsPPVoid());
        if (!mDebugServer || !mDebugServer->Init(this, &kLuaAllocator)) return false;
        mThreadTable.ReportThreads(options);
    }
    return mDebugServer->GetLua5() == this;
}

bool cGZLua5::StopDebugging()
{
    if (!mDebugServer || mDebugServer->GetLua5() != this) return false;
    cIGZLua5DebugServer *server = mDebugServer.Get();
    mDebugServer = nullptr;
    server->Shutdown(); // ORIGINAL-BUG: 0xc79810 gives up its count first, so the server must have another holder
    return true;
}

cIGZLua5DebugServer *cGZLua5::GetDebugServer()
{
    return mDebugServer.Get();
}

void cGZLua5::BreakIntoDebugger()
{
    if (mDebugServer) mDebugServer->Break();
}
