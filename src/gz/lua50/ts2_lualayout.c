/* Compile-time checks that the parts of Lua's private structures gz/cGZLua5Internals.h spells out are where the library we link
 * has them. No code. */
#include <stddef.h>

#include "lua.h"

#include "lobject.h"
#include "lopcodes.h"
#include "lstate.h"

#define AT(type, member, offset) static_assert(offsetof(type, member) == (offset), #type "." #member)

#include <assert.h>

AT(TString, tsv.tt, 4);
AT(TString, tsv.len, 0x0c);
static_assert(sizeof(TString) == 0x10, "the characters follow a TString");

AT(TObject, tt, 0);
AT(TObject, value, 8);
static_assert(sizeof(TObject) == 0x10, "TObject");

static_assert(OP_GETGLOBAL == 5 && OP_SETGLOBAL == 7, "opcodes");
static_assert(SIZE_OP == 6 && POS_Bx == 6 && SIZE_Bx == 18, "the opcode and Bx fields of an instruction");

AT(Proto, k, 0x08);
AT(Proto, code, 0x0c);
AT(Proto, p, 0x10);
AT(Proto, lineinfo, 0x14);
AT(Proto, locvars, 0x18);
AT(Proto, upvalues, 0x1c);
AT(Proto, source, 0x20);
AT(Proto, sizeupvalues, 0x24);
AT(Proto, sizek, 0x28);
AT(Proto, sizecode, 0x2c);
AT(Proto, sizelineinfo, 0x30);
AT(Proto, sizep, 0x34);
AT(Proto, sizelocvars, 0x38);
AT(Proto, lineDefined, 0x3c);

AT(Closure, l.p, 0x0c);

AT(global_State, _registry, 0x30);
AT(global_State, _defaultmeta, 0x40);
AT(global_State, mainthread, 0x50);

AT(lua_State, top, 0x08);
AT(lua_State, base, 0x0c);
AT(lua_State, l_G, 0x10);
AT(lua_State, ci, 0x14);
AT(lua_State, stack_last, 0x18);
AT(lua_State, stack, 0x1c);
AT(lua_State, stacksize, 0x20);
AT(lua_State, end_ci, 0x24);
AT(lua_State, base_ci, 0x28);
AT(lua_State, size_ci, 0x2c);
AT(lua_State, nCcalls, 0x2e);

static_assert(sizeof(union { L_Umaxalign align; LUA_USERSTATE state; }) == 8, "the words in front of a lua_State");
