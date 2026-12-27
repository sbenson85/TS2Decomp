#pragma once
#include "gz/cGZLua5Api.h"
#include "misc/UtilitiesE.h" // nTSLua::cTSLuaWrapper

#include <bit>
#include <cstdint>
#include <new>
#include <type_traits>

class cIGZLua5Thread;
class cIGZPersistDBSegment;
class cIGZString;
struct cGZPersistResourceKey;

// Makes game code visible to Lua: libraries of functions, and classes whose instances wrap an object of the game. RVAs are
// 1.18.0.187; the functions are __cdecl.
namespace nTSLua {

// What a script holds an instance of: cTSLuaWrapper with the slots its header does not declare (game vtable 0xe88584, 12 slots,
// which has Init and Shutdown pure).
class cTSLuaObject : public cTSLuaWrapper {
public:
    virtual bool Init(lua_State *state) = 0;     // slot 6: the arguments of the script's `new` are on the stack
    virtual bool Shutdown(lua_State *state) = 0; // slot 7: the script's instance was collected
    // UNKNOWN: what slots 8..10 are for: no caller of them was found, and the classes written so far leave them as they are here.
    virtual void UnidentifiedSlot8(void *) {}                                  // slot 8, folded 0x300a0 (ret 4): does nothing
    virtual const char *UnidentifiedText() { return ""; }                      // slot 9, folded 0x3a5990
    virtual const char *UnidentifiedSlot10() { return UnidentifiedText(); }    // slot 10, folded 0xb14b10
    // Pushes a table that describes the object, or nil when its class has none; answers the number of results. No caller was
    // found: it reads as meant for a person at the console or the debugger.
    virtual int PushDescription(lua_State *state); // slot 11, 0xb65da0: nil
};

using ObjectMethod = int(__thiscall *)(cTSLuaObject *object, lua_State *state);

// An entry of a class's table.
struct ClassMember {
    enum Kind : uint8_t { kMethod, kFunction, kUnsigned, kSigned, kFloat, kBoolean };

    ClassMember(const char *name, ObjectMethod method) : kind(kMethod), name(name), method(method) {}
    // A method of the class itself: the methods of a table are called with instances of its class only.
    template <class T>
    ClassMember(const char *name, int (T::*member)(lua_State *)) : ClassMember(name, std::bit_cast<ObjectMethod>(member))
    {
        static_assert(std::is_base_of_v<cTSLuaObject, T>);
    }
    ClassMember(const char *name, lua_CFunction function) : kind(kFunction), name(name), function(function) {}
    ClassMember(const char *name, uint32_t number) : kind(kUnsigned), name(name), unsignedNumber(number) {}
    ClassMember(const char *name, int32_t number) : kind(kSigned), name(name), signedNumber(number) {}
    ClassMember(const char *name, float number) : kind(kFloat), name(name), floatNumber(number) {}
    ClassMember(const char *name, bool boolean) : kind(kBoolean), name(name), boolean(boolean) {}

    Kind kind;
    const char *name;
    union {
        ObjectMethod method;
        lua_CFunction function;
        uint32_t unsignedNumber;
        int32_t signedNumber;
        float floatNumber;
        bool boolean;
    };
};
static_assert(sizeof(ClassMember) == 12);

struct LibraryFunction {
    const char *name;
    lua_CFunction function;
};

// 0xb659c0: makes the global table `className`: its members, `new` (the constructor) and a locked metatable for the
// instances. The methods keep pointers into `members`, which must outlive the interpreter.
void __cdecl RegisterLuaClass(lua_State *state, lua_CFunction constructor, const char *className, const ClassMember *members,
                              uint32_t count);
template <uint32_t N>
void RegisterLuaClass(lua_State *state, lua_CFunction constructor, const char *className, const ClassMember (&members)[N])
{
    RegisterLuaClass(state, constructor, className, members, N);
}

// 0xb658b0: initialises `created` from the arguments of `new` and leaves a script's instance of it, with the metatable of the class
// `className`, on the stack: the one result of a class's constructor function. The instance holds the object.
int __cdecl PushNewObject(cTSLuaObject *created, const char *className, lua_State *state);

// 0xb65c70: makes the global table `name` with these functions.
void __cdecl RegisterLibrary(lua_State *state, const char *name, const LibraryFunction *functions, uint32_t count);
template <uint32_t N> void RegisterLibrary(lua_State *state, const char *name, const LibraryFunction (&functions)[N])
{
    RegisterLibrary(state, name, functions, N);
}

// 0xb64460: removes `name` from the table at `tableIndex`.
void __cdecl LuaUnregister(cIGZLua5Thread *thread, const char *name, int32_t tableIndex);

// 0xb64280: compiles a script resource (an unused word, the script's name, its text) and leaves its function on the thread's
// stack. Without a segment the resource manager finds the record. False when there is no such record, or it does not compile.
bool __cdecl LoadScriptResource(const cGZPersistResourceKey &key, cIGZPersistDBSegment *segment, cIGZLua5Thread *thread,
                                cIGZString *name);

// The functions behind the instances of the classes, called by Lua.
cTSLuaObject *__cdecl ObjectAt(lua_State *state, int32_t index); // 0xb65890: the object of the instance on the stack
int __cdecl CollectObject(lua_State *state);                     // 0xb65970: __gc
int __cdecl DescribeObject(lua_State *state);                    // 0xb659a0: __tostring
int __cdecl CallMethod(lua_State *state);                        // 0xb65d30: upvalue 1 is the ClassMember
const char *__cdecl ReadRecordChunk(lua_State *state, void *data, size_t *size); // 0xb64410: a lua_Chunkreader

} // namespace nTSLua

// What the script classes that are still the original's use of these: the base class's constructor and slot 11.
struct cTSLuaObjectSlotAdapters {
    // 0xb65840
    static nTSLua::cTSLuaWrapper *__fastcall Construct(void *memory, void *) { return ::new (memory) nTSLua::cTSLuaWrapper; }
    // 0xb65da0
    static int __fastcall PushDescription(nTSLua::cTSLuaObject *object, void *, lua_State *state)
    {
        return object->cTSLuaObject::PushDescription(state);
    }
};
