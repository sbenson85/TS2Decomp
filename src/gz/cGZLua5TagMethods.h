#pragma once
#include "game/owned.h"
#include "gz/cGZLua5Api.h"

#include <cstdint>

class cIGZLua5;

// The last tag handed out (0x11032cc; zero at start): NewTag counts it up, for all interpreters together.
TS2_OWNED_STATIC(int32_t, 11032cc);

// Lua 4's tags and tag methods on Lua 5's metatables. A tag is a number; its methods are the fields of a metatable that the
// registry keeps for it, so a value has the tag whose metatable it carries.
namespace nGZLua5 {

// 0xc878f0: runs Lua's own compatibility script (etc/compat.lua: Lua 4's names for the libraries' functions) and registers
// the script functions below as globals. False when the script fails.
bool __cdecl InstallLua4Compatibility(cIGZLua5 *lua5);

// The script functions (lua_CFunction).
int __cdecl Tag(lua_State *L);            // 0xc87cc0: tag(value) -> its tag, or -1
int __cdecl SetTag(lua_State *L);         // 0xc87b70: settag(value, tag) -> value
int __cdecl SetTagMethod(lua_State *L);   // 0xc87be0: settagmethod(tag, event, function) -> the one it replaces
int __cdecl GetTagMethod(lua_State *L);   // 0xc87440: gettagmethod(tag, event) -> function
int __cdecl NewTag(lua_State *L);         // 0xc87890: newtag() -> an unused tag
int __cdecl CopyTagMethods(lua_State *L); // 0xc87320: copytagmethods(to, from) -> to
int __cdecl Globals(lua_State *L);        // 0xc87510: globals() -> the table of globals

void __cdecl SetTagOfTop(lua_State *L, int32_t tag);                        // 0xc87e10: the table on the top of the stack
void __cdecl PushTaggedPointer(lua_State *L, void *pointer, int32_t tag);   // 0xc87d60: a userdata holding `pointer`

// 0xc87560: the metatable field for one of Lua 4's events ("gettable" -> "__index"); null for an event Lua 5 has none for.
const char *__cdecl MetatableField(const char *event);
void __cdecl PushTagTable(lua_State *L);                  // 0xc87ad0: the registry's table of metatables by tag
void __cdecl PushTagMetatable(lua_State *L, int32_t tag); // 0xc879f0: the tag's metatable, made on first use

} // namespace nGZLua5
