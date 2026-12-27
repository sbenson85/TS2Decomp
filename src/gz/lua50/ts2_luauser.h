/* What the game's build of Lua 5.0 changes in the library, through the library's own switches (LUA_USER_H in lua.h; CMakeLists.txt,
 * "Lua 5.0"). Only the library's sources see it. */
#pragma once

/* The host's word in front of every lua_State: the thread object (nGZLua5::UserState, gz/cGZLua5Internals.h). */
#define LUA_USERSTATE int

/* Numbers in scripts and in strings are read by EA's own function (gz/cGZLua5Numbers.cpp), not by strtod. */
#include "gz/cGZLua5Numbers.h"
#define lua_str2number(text, end) GZLua5_StringToNumber((text), (end))
