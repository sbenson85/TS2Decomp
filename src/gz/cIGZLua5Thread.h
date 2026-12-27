#pragma once
#include "gz/cGZLua5Api.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZLua5;
class cIGZLua5Thread;

// Told of a script error: the thread it happened on (null when it can't be found), a LUA_ERR... value and Lua's message.
using GZLua5ErrorHandler = void(__cdecl *)(cIGZLua5Thread *thread, int32_t errorCode, const char *message);

// One use of a global, or one nested function, in a compiled Lua function (GetFunctionSymbols).
struct GZLua5Symbol {
    enum Kind : int32_t { kReadsGlobal = 1, kWritesGlobal = 2, kFunction = 3 };

    int32_t kind;
    int32_t line; // 0 when the function carries no line information
    cRZAutoRefCount<cIGZString> name; // an empty string for a nested function
};
static_assert(sizeof(GZLua5Symbol) == 12);
using GZLua5SymbolList = std::vector<GZLua5Symbol, GZServiceAllocator<GZLua5Symbol>>;

// cIGZLua5Thread (iid 0xeb2810f1, 100 slots): one Lua thread (a lua_State) as an object. Most slots are the Lua C API's
// function of the same name on this thread's state, run at double x87 precision (gz/FpuPrecision.h). Implemented by
// cGZLua5Thread; RVAs are its bodies'.
class cIGZLua5Thread : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xeb2810f1;

    // GetStatus' answers.
    enum Status : int32_t { kUnknownThread = -1, kDead = 0, kSuspended = 1, kRunning = 2 };

    virtual cIGZLua5 *GetLua5() = 0;                                              // slot 3 (0x145770)
    virtual lua_State *GetLuaState() = 0;                                         // slot 4 (0x46390)
    virtual void *GetUserData() = 0;                                              // slot 5 (0x149cf0): the client's pointer
    virtual void SetUserData(void *userData) = 0;                                 // slot 6 (0x1eeb80)
    virtual bool Init(cIGZLua5 *lua5, lua_State *state, int32_t threadId) = 0;    // slot 7 (0xc78a10)
    virtual bool Shutdown() = 0;                                                  // slot 8 (0xc78ab0)
    virtual void YieldThread(int32_t resultCount) = 0;                                  // slot 9 (0xc78c40)
    virtual int32_t GetThreadId() = 0;                                            // slot 10 (0x147a30): -1 when it has none
    virtual bool IsValid() = 0;                                                   // slot 11 (0xc78610)
    virtual bool Destroy() = 0;                                                   // slot 12 (0xc77870)
    virtual int32_t GetStatus() = 0;                                              // slot 13 (0xc79860): a Status

    // The stack.
    virtual int32_t GetTop() = 0;                                                 // slot 14 (0xc77ee0)
    virtual void SetTop(int32_t index) = 0;                                       // slot 15 (0xc797c0)
    virtual void PushValue(int32_t index) = 0;                                    // slot 16 (0xc78ff0)
    virtual void Remove(int32_t index) = 0;                                       // slot 17 (0xc79390)
    virtual void Insert(int32_t index) = 0;                                       // slot 18 (0xc781a0)
    virtual void Pop(int32_t count) = 0;                                          // slot 19 (0xc78c90)
    virtual void Replace(int32_t index) = 0;                                      // slot 20 (0xc793e0)
    virtual void XMove(lua_State *to, int32_t count) = 0;                         // slot 21 (0xc788e0)
    virtual bool CheckStack(int32_t size) = 0;                                    // slot 22 (0xc77f50)
    // An index from the top as one from the bottom; pseudo-indices and positive ones as they are.
    virtual int32_t AbsoluteIndex(int32_t index) = 0;                             // slot 23 (0xc77440)

    // The values on it.
    virtual int32_t Type(int32_t index) = 0;                                      // slot 24 (0xc79cf0): a LUA_T... value
    virtual const char *TypeName(int32_t type) = 0;                               // slot 25 (0xc79d40)
    virtual bool IsNumber(int32_t index) = 0;                                     // slot 26 (0xc78490)
    virtual bool IsString(int32_t index) = 0;                                     // slot 27 (0xc784f0)
    virtual bool IsCFunction(int32_t index) = 0;                                  // slot 28 (0xc78250)
    virtual bool IsFunction(int32_t index) = 0;                                   // slot 29 (0xc782b0)
    virtual bool IsTable(int32_t index) = 0;                                      // slot 30 (0xc78550)
    virtual bool IsUserData(int32_t index) = 0;                                   // slot 31 (0xc785b0)
    virtual bool IsLightUserData(int32_t index) = 0;                              // slot 32 (0xc78310)
    virtual bool IsBoolean(int32_t index) = 0;                                    // slot 33 (0xc781f0)
    virtual bool IsNil(int32_t index) = 0;                                        // slot 34 (0xc78370)
    virtual bool IsNone(int32_t index) = 0;                                       // slot 35 (0xc783d0)
    virtual bool IsNoneOrNil(int32_t index) = 0;                                  // slot 36 (0xc78430)
    virtual bool Equal(int32_t index1, int32_t index2) = 0;                       // slot 37 (0xc77a20)
    virtual bool RawEqual(int32_t index1, int32_t index2) = 0;                    // slot 38 (0xc79110)
    virtual bool LessThan(int32_t index1, int32_t index2) = 0;                    // slot 39 (0xc78660)
    virtual int32_t ToInteger(int32_t index) = 0;                                 // slot 40 (0xc79b30)
    virtual uint32_t ToUnsigned(int32_t index) = 0;                               // slot 41 (0xc79b30, the same body)
    virtual double ToNumber(int32_t index) = 0;                                   // slot 42 (0xc79a70)
    virtual bool ToBoolean(int32_t index) = 0;                                    // slot 43 (0xc799c0)
    virtual const char *ToString(int32_t index) = 0;                              // slot 44 (0xc79bb0)
    virtual uint32_t StrLen(int32_t index) = 0;                                   // slot 45 (0xc798c0)
    virtual lua_CFunction ToCFunction(int32_t index) = 0;                         // slot 46 (0xc79a20)
    virtual void *ToUserData(int32_t index) = 0;                                  // slot 47 (0xc79c50)
    virtual lua_State *ToThread(int32_t index) = 0;                               // slot 48 (0xc79c00)
    virtual const void *ToPointer(int32_t index) = 0;                             // slot 49 (0xc79ae0)

    // Pushing.
    virtual void PushNil() = 0;                                                   // slot 50 (0xc78eb0)
    virtual void PushNumber(double number) = 0;                                   // slot 51 (0xc78ef0)
    virtual void PushLString(const char *text, uint32_t length) = 0;              // slot 52 (0xc78d80)
    virtual void PushString(const char *text) = 0;                                // slot 53 (0xc78f50)
    virtual void PushCClosure(lua_CFunction function, int32_t upvalueCount) = 0;  // slot 54 (0xc78d30)
    virtual void PushBoolean(bool value) = 0;                                     // slot 55 (0xc78ce0)
    virtual void PushLightUserData(void *pointer) = 0;                            // slot 56 (0xc78dd0)
    virtual void *NewUserData(uint32_t size) = 0;                                 // slot 57 (0xc78e60)
    virtual void NewTable() = 0;                                                  // slot 58 (0xc78e20)

    // Tables.
    virtual void GetTable(int32_t index) = 0;                                     // slot 59 (0xc77db0)
    virtual void RawGet(int32_t index) = 0;                                       // slot 60 (0xc79170)
    virtual void RawGetI(int32_t index, int32_t n) = 0;                           // slot 61 (0xc791c0)
    virtual void GetFEnv(int32_t index) = 0;                                      // slot 62 (0xc77ad0)
    virtual int32_t GetMetatable(int32_t index) = 0;                              // slot 63 (0xc77cc0)
    virtual void PushRegistry() = 0;                                              // slot 64 (0xc77d60)
    virtual void PushGlobals() = 0;                                               // slot 65 (0xc77c70)
    virtual void SetTable(int32_t index) = 0;                                     // slot 66 (0xc79690)
    virtual void RawSet(int32_t index) = 0;                                       // slot 67 (0xc79210)
    virtual void RawSetI(int32_t index, int32_t n) = 0;                           // slot 68 (0xc79260)
    virtual void SetFEnv(int32_t index) = 0;                                      // slot 69 (0xc79540)
    virtual void SetMetatable(int32_t index) = 0;                                 // slot 70 (0xc79640)

    // Running code. The four Do / PCall forms and the Load forms return LUA_OK or a LUA_ERR... value.
    virtual void Call(int32_t argumentCount, int32_t resultCount) = 0;            // slot 71 (0xc774e0)
    // Reports an error to the error handler; without an error function of the caller's, that report has a traceback.
    virtual int32_t PCall(int32_t argumentCount, int32_t resultCount, int32_t errorFunction, bool popError) = 0; // 72 (0xc77530)
    virtual int32_t DoFile(const char *fileName) = 0;                             // slot 73 (0xc77980)
    virtual int32_t DoString(const char *text) = 0;                               // slot 74 (0xc779d0)
    virtual int32_t DoBuffer(const char *text, uint32_t size, const char *chunkName) = 0; // slot 75 (0xc77920)
    virtual int32_t Load(lua_Chunkreader reader, void *data, const char *chunkName) = 0;  // slot 76 (0xc786c0)
    virtual int32_t LoadFile(const char *fileName) = 0;                           // slot 77 (0xc787b0): reports errors
    virtual int32_t LoadString(const char *text) = 0;                             // slot 78 (0xc78840): reports errors
    virtual int32_t LoadBuffer(const char *text, uint32_t size, const char *chunkName) = 0; // slot 79 (0xc78720): the same
    // The globals the Lua function at `index` (and the functions in it) uses; false when it is not a function.
    virtual bool GetFunctionSymbols(int32_t index, GZLua5SymbolList &symbols) = 0; // slot 80 (0xc77b20)
    virtual void Error(const char *message) = 0;                                  // slot 81 (0xc77a80): does not return
    virtual int32_t Next(int32_t index) = 0;                                      // slot 82 (0xc789c0)
    virtual void Concat(int32_t count) = 0;                                       // slot 83 (0xc77720)

    // Conveniences.
    virtual void Register(lua_CFunction function, const char *name) = 0;          // slot 84 (0xc79300): as a global
    virtual int32_t UpvalueIndex(int32_t upvalue) = 0;                            // slot 85 (0xc77f20)
    virtual void SetGlobal(const char *name) = 0;                                 // slot 86 (0xc795e0)
    virtual void GetGlobal(const char *name) = 0;                                 // slot 87 (0xc77c20)
    virtual int32_t Ref() = 0;                                                    // slot 88 (0xc792b0): in the registry
    virtual void GetRef(int32_t reference) = 0;                                   // slot 89 (0xc77d10)
    virtual void Unref(int32_t reference) = 0;                                    // slot 90 (0xc79d90)

    // Lua 4's tag methods on Lua 5's metatables (cGZLua5TagMethods.h). A tag is a number above 0; -1 is none.
    virtual int32_t GetTag(int32_t index) = 0;                                    // slot 91 (0xc79910)
    virtual void GetTagMethod(int32_t tag, const char *event) = 0;                // slot 92 (0xc77e00): pushes it
    virtual void SetTagMethod(int32_t tag, const char *event) = 0;                // slot 93 (0xc79730): the value on the top
    virtual int32_t NewTag() = 0;                                                 // slot 94 (0xc78930)
    virtual void SetTag(int32_t tag) = 0;                                         // slot 95 (0xc796e0): of the table on the top
    virtual int32_t CopyTagMethods(int32_t toTag, int32_t fromTag) = 0;           // slot 96 (0xc77770): returns toTag
    virtual int32_t CloneTag(int32_t tag) = 0;                                    // slot 97 (0xc77640): a new tag with its methods
    virtual void PushUserTag(void *pointer, int32_t tag) = 0;                     // slot 98 (0xc78fa0): `pointer`, boxed and tagged
    virtual void *UnboxUserTag(int32_t index) = 0;                                // slot 99 (0xc79ca0): the pointer PushUserTag boxed
};
