#include "gz/cGZLua5TagMethods.h"

#include "gz/FpuPrecision.h"
#include "gz/cIGZLua5.h"
#include "gz/cRZAutoRefCount.h"

#include <cstring>

namespace nGZLua5 {

namespace {

// Two arbitrary numbers: the registry's key of the tag table, and a tag metatable's key of its own tag.
constexpr lua_Number kTagTableKey = 0x4b3d03d5;
constexpr lua_Number kTagKey = 0x0b2ff8c2;

int32_t TagAt(lua_State *L, int index) { return static_cast<int32_t>(lua_tonumber(L, index)); }

void Pop(lua_State *L, int count) { lua_settop(L, -count - 1); }

} // namespace

bool __cdecl InstallLua4Compatibility(cIGZLua5 *lua5)
{
    const ScopedLuaPrecision precision;
    const cRZAutoRefCount<cIGZLua5Thread> thread(lua5->GetMainThread());
    if (thread->DoString(lua_compat_text) != LUA_OK) return false;
    thread->Register(Tag, "tag");
    thread->Register(SetTag, "settag");
    thread->Register(SetTagMethod, "settagmethod");
    thread->Register(GetTagMethod, "gettagmethod");
    thread->Register(NewTag, "newtag");
    thread->Register(CopyTagMethods, "copytagmethods");
    thread->Register(Globals, "globals");
    return true;
}

const char *__cdecl MetatableField(const char *event)
{
    static constexpr struct {
        const char *event;
        const char *field;
    } kFields[] = {
        {"index", "__index"}, {"gettable", "__index"}, {"newindex", "__newindex"}, {"settable", "__newindex"},
        {"gc", "__gc"}, {"add", "__add"}, {"sub", "__sub"}, {"mul", "__mul"},
        {"div", "__div"}, {"pow", "__pow"}, {"unm", "__unm"}, {"le", "__le"},
        {"concat", "__concat"}, {"function", "__call"},
    };
    if (!event) return nullptr;
    for (const auto &entry : kFields)
        if (std::strcmp(event, entry.event) == 0) return entry.field;
    return nullptr; // ORIGINAL-BUG: "lt", the one comparison event Lua 4 has, is not among them (0xc87560)
}

void __cdecl PushTagTable(lua_State *L)
{
    const ScopedLuaPrecision precision;
    lua_pushnumber(L, kTagTableKey);
    lua_rawget(L, LUA_REGISTRYINDEX);
    if (lua_type(L, -1) == LUA_TTABLE) return;
    Pop(L, 1);
    lua_newtable(L);
    lua_pushnumber(L, kTagTableKey);
    lua_pushvalue(L, -2);
    lua_rawset(L, LUA_REGISTRYINDEX);
}

void __cdecl PushTagMetatable(lua_State *L, int32_t tag)
{
    const ScopedLuaPrecision precision;
    PushTagTable(L);
    const int tagTable = lua_gettop(L);
    lua_pushnumber(L, tag);
    lua_rawget(L, tagTable);
    if (lua_type(L, -1) != LUA_TTABLE) {
        Pop(L, 1);
        lua_newtable(L);
        lua_pushnumber(L, tag);
        lua_pushvalue(L, -2);
        lua_rawset(L, tagTable);
        lua_pushnumber(L, kTagKey);
        lua_pushnumber(L, tag);
        lua_rawset(L, -3);
    }
    lua_replace(L, -2); // the tag table
}

int __cdecl Tag(lua_State *L)
{
    const ScopedLuaPrecision precision;
    lua_settop(L, 1);
    if (lua_getmetatable(L, -1)) {
        lua_pushnumber(L, kTagKey);
        lua_rawget(L, -2);
        lua_replace(L, -2); // the metatable
        if (lua_isnumber(L, -1)) return 1;
    }
    lua_settop(L, 0);
    lua_pushnumber(L, -1);
    return 1;
}

int __cdecl SetTag(lua_State *L)
{
    const ScopedLuaPrecision precision;
    lua_settop(L, 2);
    const int32_t tag = TagAt(L, -1);
    Pop(L, 1);
    PushTagMetatable(L, tag);
    lua_setmetatable(L, -2);
    return 1;
}

int __cdecl SetTagMethod(lua_State *L)
{
    const ScopedLuaPrecision precision;
    lua_settop(L, 3);
    PushTagMetatable(L, TagAt(L, -3));
    const char *field = MetatableField(lua_tostring(L, -3));
    if (field) {
        lua_pushstring(L, field);
        lua_rawget(L, -2);
    } else {
        lua_pushnil(L);
    }
    const int previous = luaL_ref(L, LUA_REGISTRYINDEX);
    // ORIGINAL-BUG: for an unknown event 0xc87be0 goes on with a null name: Lua pushes nil and refuses it as an index.
    lua_pushstring(L, field);
    lua_pushvalue(L, -3);
    lua_rawset(L, -3);
    lua_settop(L, 0);
    lua_rawgeti(L, LUA_REGISTRYINDEX, previous);
    luaL_unref(L, LUA_REGISTRYINDEX, previous);
    return 1;
}

int __cdecl GetTagMethod(lua_State *L)
{
    const ScopedLuaPrecision precision;
    lua_settop(L, 2);
    if (lua_type(L, -1) == LUA_TNIL) return 1;
    const char *event = lua_tostring(L, -1);
    const int32_t tag = TagAt(L, -2);
    PushTagTable(L);
    lua_pushnumber(L, tag);
    lua_rawget(L, -2);
    const char *field = lua_type(L, -1) == LUA_TTABLE ? MetatableField(event) : nullptr;
    if (field) {
        lua_pushstring(L, field);
        lua_rawget(L, -2);
    } else {
        lua_pushnil(L);
    }
    return 1;
}

int __cdecl NewTag(lua_State *L)
{
    const ScopedLuaPrecision precision;
    lua_settop(L, 0);
    lua_pushnumber(L, ++ts2_rva_11032cc);
    return 1;
}

int __cdecl CopyTagMethods(lua_State *L)
{
    const ScopedLuaPrecision precision;
    lua_settop(L, 2);
    const int32_t toTag = TagAt(L, -2);
    PushTagMetatable(L, TagAt(L, -1));
    const int from = lua_gettop(L);
    PushTagMetatable(L, toTag);
    const int to = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, from)) {
        if (lua_type(L, -2) == LUA_TSTRING) { // the methods, not the tag itself
            lua_pushvalue(L, -2);
            lua_pushvalue(L, -2);
            lua_rawset(L, to);
        }
        Pop(L, 1);
    }
    lua_settop(L, 0);
    lua_pushnumber(L, toTag);
    return 1;
}

int __cdecl Globals(lua_State *L)
{
    const ScopedLuaPrecision precision;
    lua_pushvalue(L, LUA_GLOBALSINDEX);
    return 1;
}

void __cdecl SetTagOfTop(lua_State *L, int32_t tag)
{
    const ScopedLuaPrecision precision;
    lua_pushcclosure(L, SetTag, 0);
    lua_pushvalue(L, -2);
    lua_pushnumber(L, tag);
    lua_pcall(L, 2, 0, 0); // (an error's message would stay on the stack; SetTag raises none)
}

void __cdecl PushTaggedPointer(lua_State *L, void *pointer, int32_t tag)
{
    const ScopedLuaPrecision precision;
    lua_newuserdata(L, sizeof(pointer));
    *static_cast<void **>(lua_touserdata(L, -1)) = pointer;
    SetTagOfTop(L, tag);
}

} // namespace nGZLua5
