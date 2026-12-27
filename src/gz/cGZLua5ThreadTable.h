#pragma once
#include "gz/cGZLua5Api.h"
#include "gz/cIGZLua5.h"
#include "gz/cRZAutoRefCount.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

// The threads of one interpreter by id: their states, their owners and whether they run. A member of cGZLua5 (+0x0c, 0x34
// bytes); the script library's functions (cGZLua5Coroutines.h) reach it from any lua_State through FromState.
//
// A thread's object is counted by its state (nGZLua5::UserState) from its creation to its destruction. The main thread is
// in the table too, as id 0, always running.
class cGZLua5ThreadTable {
public:
    cGZLua5ThreadTable() {}  // 0xc7bc10
    ~cGZLua5ThreadTable() {} // 0xc7bd70

    // 0xc7d5b0: the table of the interpreter `state` belongs to.
    static cGZLua5ThreadTable *__cdecl FromState(lua_State *state);

    // 0xc7c890: `lua5` opened `mainState`: its main thread gets that state and the first id.
    bool Initialise(cIGZLua5 *lua5, lua_State *mainState);
    // 0xc7cee0 / 0xc7d190: before and after lua_close. The thread objects outlive the states that count them, so that each
    // is shut down once its state is gone.
    bool PrepareClose();
    bool FinishClose();

    // 0xc7c040: a thread that will run the function on the top of `creator`'s stack (which it takes), with a thread object of
    // class `classId`; `flags` are cIGZLua5::ThreadFlags. Returns its id, or -1.
    int32_t CreateThread(lua_State *creator, uint32_t flags, uint32_t classId);
    // 0xc7c4b0: destroys the thread and those it owns, on behalf of `caller` (null for nobody in particular). False for an
    // unknown id and for a thread that another one owns.
    bool DestroyThread(lua_State *caller, int32_t threadId);
    // 0xc7d030: runs the thread until it yields or returns, moving `argumentCount` values from `caller`'s stack to its own and
    // the results back. LUA_OK or a LUA_ERR... value; an error leaves its message on `caller`'s stack.
    int32_t Resume(lua_State *caller, int32_t threadId, int32_t argumentCount);

    lua_State *FindState(int32_t threadId) const; // 0xc7c6e0: null for an unknown id
    bool IsThread(int32_t threadId) const;        // 0xc7caa0
    int32_t GetStatus(int32_t threadId) const;    // 0xc7c760: a cIGZLua5Thread::Status
    uint32_t GetClassId(int32_t threadId) const;  // (in 0xc7bd90) 0 for an unknown id
    int32_t GetCreatorId(int32_t threadId) const; // (in 0xc7cdb0) -1 for a thread nobody owns

    // 0xc7cb30: tells the debug server of every thread there is.
    void ReportThreads(uint32_t debugOptions);

private:
    static constexpr uint32_t kRunning = 0x10000000; // besides cIGZLua5::ThreadFlags
    static constexpr size_t kInitialBuckets = 1000;

    struct Entry {
        lua_State *state = nullptr;
        lua_State *creator = nullptr;   // only for a thread its creator owns
        std::vector<lua_State *> owned; // the threads this one owns
        uint32_t flags = 0;
        uint32_t classId = 0;
    };

    const Entry *Find(int32_t threadId) const;

    std::unordered_map<int32_t, Entry> mThreads{kInitialBuckets};
    cRZAutoRefCount<cIGZLua5> mLua5;                          // +0x20
    std::vector<cRZAutoRefCount<cIGZLua5Thread>> mClosing;    // +0x24
    int32_t mNextId = 0;                                      // +0x30
};
static_assert(sizeof(cGZLua5ThreadTable) == 0x34);
