# Makes the pristine Lua 5.0 source the one the game was built from (CMakeLists.txt, "Lua 5.0"): run by FetchContent in the
# unpacked archive, once per download and harmless to run again.
#   cmake -P lua50-patch.cmake
# 1. Lua's official patches for the bugs 5.0-3, 5.0-4, 5.0-5 and 5.0-10 (https://www.lua.org/bugs.html#5.0). The game has these four
#    and none of the others: tools/thirdparty_build.py, prep_lua50p, which compares the result with the game's library.
# 2. etc/compat_text.c: etc/compat.lua as a C string, with the one change the game's copy has (Lua 4's dofile,
#    which the release leaves commented out).

# Replaces the one place that holds `old`; a file that holds `new` instead has been patched before.
function(edit file old new)
    file(READ "${file}" text)
    string(FIND "${text}" "${old}" first)
    string(FIND "${text}" "${old}" last REVERSE)
    string(FIND "${text}" "${new}" patched)
    if(first EQUAL -1 AND NOT patched EQUAL -1)
        return()
    endif()
    if(first EQUAL -1 OR NOT first EQUAL last)
        message(FATAL_ERROR "lua50-patch: ${file} does not hold exactly one\n${old}")
    endif()
    string(REPLACE "${old}" "${new}" text "${text}")
    file(WRITE "${file}" "${text}")
endfunction()

# 5.0-3: file:close() without a file, on a library that has lost its table of files, crashed.
edit(src/lib/liolib.c
    "  if (lua_isnone(L, 1)) {\n    lua_pushstring(L, IO_OUTPUT);"
    "  if (lua_isnone(L, 1) && lua_type(L, lua_upvalueindex(1)) == LUA_TTABLE) {\n    lua_pushstring(L, IO_OUTPUT);")

# 5.0-4: the collector left out the stack that C functions reserved with lua_checkstack.
edit(src/lgc.c
    "    if (!(ci->state & CI_C) && lim < ci->top)"
    "    if (lim < ci->top)")

# 5.0-5: a yield left a function's saved instruction pointer invalid for the line information.
edit(src/lvm.c
    " callentry:  /* entry point when calling new functions */\n  L->ci->u.l.pc = &pc;\n"
    " callentry:  /* entry point when calling new functions */\n")
edit(src/lvm.c
    " retentry:  /* entry point when returning to old functions */\n  lua_assert("
    " retentry:  /* entry point when returning to old functions */\n  L->ci->u.l.pc = &pc;\n  lua_assert(")
edit(src/lvm.c
    "lua_assert(ci->u.l.pc == &pc &&\n                     ttisfunction(ci->base - 1) &&"
    "lua_assert(ttisfunction(ci->base - 1) &&")

# 5.0-10: dofile returned a value too many when it was called without a file name.
edit(src/lib/lbaselib.c
    "  int status = luaL_loadfile(L, fname);\n  if (status != 0) lua_error(L);\n  lua_call(L, 0, LUA_MULTRET);\n  return lua_gettop(L) - 1;"
    "  int n = lua_gettop(L);\n  int status = luaL_loadfile(L, fname);\n  if (status != 0) lua_error(L);\n  lua_call(L, 0, LUA_MULTRET);\n  return lua_gettop(L) - n;")

# The compatibility script.
file(READ etc/compat.lua text)
string(FIND "${text}" "\n-- function dofile(s)" found)
if(found EQUAL -1)
    message(FATAL_ERROR "lua50-patch: etc/compat.lua has no dofile")
endif()
string(REPLACE "\n-- function dofile(s)" "\nfunction dofile(s)" text "${text}")
string(REPLACE "\\" "\\\\" text "${text}")
string(REPLACE "\"" "\\\"" text "${text}")
string(REPLACE "\n" "\\n\"\n\"" text "${text}")
file(WRITE etc/compat_text.c
    "/* etc/compat.lua as a C string: written by cmake/lua50-patch.cmake. */\nconst char lua_compat_text[] =\n\"${text}\";\n")
