#pragma once
// Lua 5.0's C API: the real library's headers. The game's scripts run on Lua 5.0 (MIT License, Copyright (C) 1994-2003 Tecgraf,
// PUC-Rio), linked as third-party code: the target ts2lua50 (CMakeLists.txt, "Lua 5.0") is the original release with the game's four
// bug fixes and settings (cmake/lua50-patch.cmake, gz/lua50/ts2_luauser.h). In the hooked game src/hook/tables/Lua50Redirect.cpp
// sends the image's copy to it.
#include <cstdarg>
#include <cstddef>
#include <cstdio>

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>

// The text of the release's etc/compat.lua as the game carries it (cmake/lua50-patch.cmake).
extern const char lua_compat_text[];
}

constexpr int LUA_OK = 0; // what lua.h of 5.0 has no name for: a call without an error
