#pragma once
#include "gz/cGZLua5Api.h"

#include <cstdint>

class cIGZLua5;

// EA's coroutine library: Lua's own, changed to work with thread ids and thread objects (cGZLua5ThreadTable) instead of
// Lua thread values. Scripts reach the functions through the global table `coroutine` (its `yield` stays Lua's).
namespace nGZLua5 {

// 0xc7cbb0: puts the functions below in the interpreter's `coroutine` table; false when it has none.
bool __cdecl InstallCoroutineLibrary(cIGZLua5 *lua5);

// 0xc7d5f0: the thread id a function was given (the value on the top of the stack; anything but a number is an error), or
// the calling thread's own id when it was given nothing.
int32_t __cdecl ThreadIdArgument(lua_State *L);

// The script functions (lua_CFunction).
int __cdecl CoroutineCreate(lua_State *L);  // 0xc7be80: create(function [, flags [, classId]]) -> id, or -1
int __cdecl CoroutineWrap(lua_State *L);    // 0xc7d350: wrap(...) as create -> a function that resumes the thread
int __cdecl CoroutineResume(lua_State *L);  // 0xc7cf50: resume(id, ...) -> true, results... or false, message
int __cdecl CoroutineDestroy(lua_State *L); // 0xc7c390: destroy([id]) -> true, or false, message
int __cdecl CoroutineValid(lua_State *L);   // 0xc7d2b0: valid([id]) -> whether there is such a thread
int __cdecl CoroutineId(lua_State *L);      // 0xc7c830: id() -> the calling thread's
int __cdecl CoroutineStatus(lua_State *L);  // 0xc7d1f0: status([id]) -> "running", "suspended", "dead" or "invalid"
int __cdecl CoroutineClass(lua_State *L);   // 0xc7bd90: class([id]) -> its class id (0 for the main thread)
int __cdecl CoroutineParent(lua_State *L);  // 0xc7cdb0: parent([id]) -> the id of the thread that owns it, or -1

int __cdecl ResumeWrapped(lua_State *L);    // 0xc7d660: what wrap returns; its upvalue is the thread id

} // namespace nGZLua5
