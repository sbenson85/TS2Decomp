#include "gz/cGZLua5ThreadTable.h"

#include "gz/cGZLua5.h"
#include "gz/cGZLua5Internals.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZLua5DebugServer.h"
#include "rz/StaticGetters.h"

#include <algorithm>

using nGZLua5::ThreadOf;
using nGZLua5::UserStateOf;

cGZLua5ThreadTable *__cdecl cGZLua5ThreadTable::FromState(lua_State *state)
{
    // The interpreter is its own main thread's object.
    cRZAutoRefCount<cIGZLua5> lua5;
    ThreadOf(state->global->mainThread)->QueryInterface(cIGZLua5::kIid, lua5.AsPPVoid());
    return &static_cast<cGZLua5 *>(lua5.Get())->GetThreadTable();
}

const cGZLua5ThreadTable::Entry *cGZLua5ThreadTable::Find(int32_t threadId) const
{
    const auto it = mThreads.find(threadId);
    return it != mThreads.end() ? &it->second : nullptr;
}

bool cGZLua5ThreadTable::Initialise(cIGZLua5 *lua5, lua_State *mainState)
{
    mLua5 = lua5;
    cIGZLua5Thread *thread = mLua5->GetMainThread();
    if (!thread->Init(lua5, mainState, mNextId)) return false;

    thread->PushLightUserData(mainState);
    thread->PushLightUserData(this);
    thread->RawSet(LUA_REGISTRYINDEX);
    UserStateOf(mainState).thread = thread;
    thread->AddRef();
    mThreads[mNextId++] = Entry{mainState, nullptr, {}, kRunning, 0};
    return true;
}

bool cGZLua5ThreadTable::PrepareClose()
{
    for (const auto &[id, entry] : mThreads) mClosing.push_back(cRZAutoRefCount<cIGZLua5Thread>(ThreadOf(entry.state)));
    return true;
}

bool cGZLua5ThreadTable::FinishClose()
{
    mThreads.clear();
    while (!mClosing.empty()) {
        cIGZLua5Thread *thread = mClosing.back().Get();
        thread->Shutdown();
        thread->Release(); // the state's count
        mClosing.pop_back();
    }
    mLua5 = nullptr;
    return true;
}

// (0xc7b9f0 is the table's operator[].)
int32_t cGZLua5ThreadTable::CreateThread(lua_State *creator, uint32_t flags, uint32_t classId)
{
    lua_State *state = lua_newthread(creator);
    lua_xmove(creator, state, 2); // the function, and the Lua value of the thread itself

    cRZAutoRefCount<cIGZLua5Thread> thread;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(classId, cIGZLua5Thread::kIid, thread.AsPPVoid()))) return -1;
    if (!thread->Init(mLua5.Get(), state, mNextId)) return -1;

    lua_State *owner = nullptr;
    if (flags & cIGZLua5::kOwnedByCreator) {
        cIGZLua5Thread *creatorThread = ThreadOf(creator);
        if (!creatorThread) return -1;
        const auto it = mThreads.find(creatorThread->GetThreadId());
        if (it == mThreads.end()) return -1;
        it->second.owned.push_back(state);
        owner = creator;
    }

    const int32_t threadId = mNextId++;
    mThreads[threadId] = Entry{state, owner, {}, flags, classId};
    UserStateOf(state).thread = thread.Get();
    thread->AddRef();

    // The registry keeps the thread's Lua value alive; its function stays on its stack.
    lua_pushlightuserdata(state, state);
    lua_pushvalue(state, -2);
    lua_rawset(state, LUA_REGISTRYINDEX);
    lua_settop(state, 1);

    if (mLua5->GetDebugServer()) mLua5->GetDebugServer()->OnThreadCreated(ThreadOf(state), ThreadOf(creator));
    return threadId;
}

// (0xc7d3b0 and 0xc7bbb0 are the table's erase.)
bool cGZLua5ThreadTable::DestroyThread(lua_State *caller, int32_t threadId)
{
    const auto it = mThreads.find(threadId);
    if (it == mThreads.end()) return false;
    Entry &entry = it->second;
    const bool isOwned = (entry.flags & cIGZLua5::kOwnedByCreator) != 0;
    if (isOwned && caller != entry.state && caller != entry.creator && caller != nullptr) return false;

    // Each destruction takes its thread out of `owned`.
    while (!entry.owned.empty()) {
        if (cIGZLua5Thread *owned = ThreadOf(entry.owned.back())) DestroyThread(entry.state, owned->GetThreadId());
    }

    lua_State *state = entry.state;
    cIGZLua5Thread *thread = ThreadOf(state);
    if (!thread || !thread->Shutdown()) return false;

    if (isOwned) {
        if (cIGZLua5Thread *creatorThread = ThreadOf(entry.creator)) {
            const auto creatorEntry = mThreads.find(creatorThread->GetThreadId());
            if (creatorEntry != mThreads.end()) {
                std::vector<lua_State *> &siblings = creatorEntry->second.owned;
                const auto self = std::find(siblings.begin(), siblings.end(), state);
                if (self != siblings.end()) {
                    *self = siblings.back();
                    siblings.pop_back();
                }
            }
        }
    }

    lua_pushlightuserdata(state, state);
    lua_pushnil(state);
    lua_rawset(state, LUA_REGISTRYINDEX);
    thread->Release();
    UserStateOf(state).thread = nullptr;
    mThreads.erase(threadId);
    return true;
}

int32_t cGZLua5ThreadTable::Resume(lua_State *caller, int32_t threadId, int32_t argumentCount)
{
    const auto it = mThreads.find(threadId);
    if (it == mThreads.end()) {
        lua_pushfstring(caller, "Resuming Lua thread with invalid ID: %d.", threadId);
        return LUA_ERRRUN;
    }
    Entry &entry = it->second;
    if (entry.flags & kRunning) {
        lua_pushfstring(caller, "Lua thread %d is already running.", threadId);
        return LUA_ERRRUN;
    }
    if ((entry.flags & cIGZLua5::kResumableByCreatorOnly) && caller != entry.creator) {
        lua_pushfstring(caller, "Lua thread %d is only resumable by its parent.", threadId);
        return LUA_ERRRUN;
    }

    lua_State *state = entry.state;
    const bool keepWhenFinished = (entry.flags & cIGZLua5::kKeepWhenFinished) != 0;
    lua_xmove(caller, state, argumentCount);
    entry.flags |= kRunning;
    const int32_t status = lua_resume(state, argumentCount);
    if (mThreads.find(threadId) != mThreads.end()) entry.flags &= ~kRunning; // else it destroyed itself
    lua_xmove(state, caller, lua_gettop(state));
    if (!keepWhenFinished && GetStatus(threadId) == cIGZLua5Thread::kDead) DestroyThread(state, threadId);
    return status;
}

lua_State *cGZLua5ThreadTable::FindState(int32_t threadId) const
{
    const Entry *entry = Find(threadId);
    return entry ? entry->state : nullptr;
}

bool cGZLua5ThreadTable::IsThread(int32_t threadId) const
{
    const Entry *entry = Find(threadId);
    if (!entry) return false;
    cIGZLua5Thread *thread = ThreadOf(entry->state);
    return thread && thread->GetThreadId() == threadId;
}

int32_t cGZLua5ThreadTable::GetStatus(int32_t threadId) const
{
    const Entry *entry = Find(threadId);
    if (!entry) return cIGZLua5Thread::kUnknownThread;
    if (entry->flags & kRunning) return cIGZLua5Thread::kRunning;
    // Suspended: inside a call that yielded, or not started yet (its function waits on its stack).
    lua_Debug record;
    if (lua_getstack(entry->state, 0, &record) != 0 || lua_gettop(entry->state) != 0) return cIGZLua5Thread::kSuspended;
    return cIGZLua5Thread::kDead;
}

uint32_t cGZLua5ThreadTable::GetClassId(int32_t threadId) const
{
    const Entry *entry = Find(threadId);
    return entry ? entry->classId : 0;
}

int32_t cGZLua5ThreadTable::GetCreatorId(int32_t threadId) const
{
    const Entry *entry = Find(threadId);
    if (!entry) return -1;
    cIGZLua5Thread *creator = ThreadOf(entry->creator);
    if (!creator || !Find(creator->GetThreadId())) return -1;
    return creator->GetThreadId();
}

void cGZLua5ThreadTable::ReportThreads(uint32_t debugOptions)
{
    cIGZLua5DebugServer *server = mLua5->GetDebugServer();
    for (auto it = mThreads.begin(); it != mThreads.end();) {
        const Entry &entry = (it++)->second; // the server may end the thread it is told of
        if (entry.state == mLua5->GetMainThread()->GetLuaState())
            server->OnDebuggingStarted(mLua5->GetMainThread(), debugOptions);
        else
            server->OnThreadCreated(ThreadOf(entry.state), ThreadOf(entry.creator));
    }
}
