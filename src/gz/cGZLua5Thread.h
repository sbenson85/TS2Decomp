#pragma once
#include "gz/cIGZLua5.h"
#include "gz/cIGZLua5Thread.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>

// cGZLua5Thread (class id 0x2b2810f7, 0x1c bytes; game vtables 0xea065c at +0 and 0xea0678 at +8): the thread object scripts
// get when they name no class of their own. RVAs are 1.18.0.187; the slots' are in cIGZLua5Thread.h.
//
// The game's bodies all begin and end with the x87 precision switch (ScopedLuaPrecision) except the accessors and Unref. An
// error Lua raises through one of these calls leaves by longjmp, past the switch back in the game's code as well.
class cGZLua5Thread : public cRZUnknown, public cIGZLua5Thread {
public:
    static constexpr uint32_t kClsid = 0x2b2810f7;
    static constexpr uint32_t kOriginalVTable = 0xea065c;
    static constexpr uint32_t kOriginalThreadVTable = 0xea0678;
    static const void *OwnVTable();       // our vtables (tests)
    static const void *OwnThreadVTable();

    cGZLua5Thread();                    // 0xc77270
    ~cGZLua5Thread() noexcept override;          // primary slot 3, the deleting destructor 0xc77400

    // 0xc76de0: the COM director's factory. A new object queried for `iid`.
    static bool __cdecl Create(uint32_t iid, void **out);

    // cIGZUnknown, on both faces.
    bool QueryInterface(uint32_t iid, void **out) override; // 0xc790c0
    uint32_t AddRef() override;                             // folded (cRZUnknown's)
    uint32_t Release() override;                            // folded (cRZUnknown's)

    // cIGZLua5Thread.
    cIGZLua5 *GetLua5() override;
    lua_State *GetLuaState() override;
    void *GetUserData() override;
    void SetUserData(void *userData) override;
    bool Init(cIGZLua5 *lua5, lua_State *state, int32_t threadId) override;
    bool Shutdown() override;
    void YieldThread(int32_t resultCount) override;
    int32_t GetThreadId() override;
    bool IsValid() override;
    bool Destroy() override;
    int32_t GetStatus() override;

    int32_t GetTop() override;
    void SetTop(int32_t index) override;
    void PushValue(int32_t index) override;
    void Remove(int32_t index) override;
    void Insert(int32_t index) override;
    void Pop(int32_t count) override;
    void Replace(int32_t index) override;
    void XMove(lua_State *to, int32_t count) override;
    bool CheckStack(int32_t size) override;
    int32_t AbsoluteIndex(int32_t index) override;

    int32_t Type(int32_t index) override;
    const char *TypeName(int32_t type) override;
    bool IsNumber(int32_t index) override;
    bool IsString(int32_t index) override;
    bool IsCFunction(int32_t index) override;
    bool IsFunction(int32_t index) override;
    bool IsTable(int32_t index) override;
    bool IsUserData(int32_t index) override;
    bool IsLightUserData(int32_t index) override;
    bool IsBoolean(int32_t index) override;
    bool IsNil(int32_t index) override;
    bool IsNone(int32_t index) override;
    bool IsNoneOrNil(int32_t index) override;
    bool Equal(int32_t index1, int32_t index2) override;
    bool RawEqual(int32_t index1, int32_t index2) override;
    bool LessThan(int32_t index1, int32_t index2) override;
    int32_t ToInteger(int32_t index) override;
    uint32_t ToUnsigned(int32_t index) override;
    double ToNumber(int32_t index) override;
    bool ToBoolean(int32_t index) override;
    const char *ToString(int32_t index) override;
    uint32_t StrLen(int32_t index) override;
    lua_CFunction ToCFunction(int32_t index) override;
    void *ToUserData(int32_t index) override;
    lua_State *ToThread(int32_t index) override;
    const void *ToPointer(int32_t index) override;

    void PushNil() override;
    void PushNumber(double number) override;
    void PushLString(const char *text, uint32_t length) override;
    void PushString(const char *text) override;
    void PushCClosure(lua_CFunction function, int32_t upvalueCount) override;
    void PushBoolean(bool value) override;
    void PushLightUserData(void *pointer) override;
    void *NewUserData(uint32_t size) override;
    void NewTable() override;

    void GetTable(int32_t index) override;
    void RawGet(int32_t index) override;
    void RawGetI(int32_t index, int32_t n) override;
    void GetFEnv(int32_t index) override;
    int32_t GetMetatable(int32_t index) override;
    void PushRegistry() override;
    void PushGlobals() override;
    void SetTable(int32_t index) override;
    void RawSet(int32_t index) override;
    void RawSetI(int32_t index, int32_t n) override;
    void SetFEnv(int32_t index) override;
    void SetMetatable(int32_t index) override;

    void Call(int32_t argumentCount, int32_t resultCount) override;
    int32_t PCall(int32_t argumentCount, int32_t resultCount, int32_t errorFunction, bool popError) override;
    int32_t DoFile(const char *fileName) override;
    int32_t DoString(const char *text) override;
    int32_t DoBuffer(const char *text, uint32_t size, const char *chunkName) override;
    int32_t Load(lua_Chunkreader reader, void *data, const char *chunkName) override;
    int32_t LoadFile(const char *fileName) override;
    int32_t LoadString(const char *text) override;
    int32_t LoadBuffer(const char *text, uint32_t size, const char *chunkName) override;
    bool GetFunctionSymbols(int32_t index, GZLua5SymbolList &symbols) override;
    void Error(const char *message) override;
    int32_t Next(int32_t index) override;
    void Concat(int32_t count) override;

    void Register(lua_CFunction function, const char *name) override;
    int32_t UpvalueIndex(int32_t upvalue) override;
    void SetGlobal(const char *name) override;
    void GetGlobal(const char *name) override;
    int32_t Ref() override;
    void GetRef(int32_t reference) override;
    void Unref(int32_t reference) override;

    int32_t GetTag(int32_t index) override;
    void GetTagMethod(int32_t tag, const char *event) override;
    void SetTagMethod(int32_t tag, const char *event) override;
    int32_t NewTag() override;
    void SetTag(int32_t tag) override;
    int32_t CopyTagMethods(int32_t toTag, int32_t fromTag) override;
    int32_t CloneTag(int32_t tag) override;
    void PushUserTag(void *pointer, int32_t tag) override;
    void *UnboxUserTag(int32_t index) override;

protected:
    // The error on the top of the stack, to the interpreter's error handler.
    void ReportError(int32_t error);
    void ReportLoadError(int32_t error); // the same for a load, whose error is reported only when it is a string

    int32_t mThreadId = -1;            // +0x0c
    lua_State *mState = nullptr;       // +0x10
    cRZAutoRefCount<cIGZLua5> mLua5;   // +0x14
    void *mUserData = nullptr;         // +0x18: the client's, never touched here
};
static_assert(sizeof(cGZLua5Thread) == 0x1c);

namespace nGZLua5 {

// 0xc79db0: the script function _ALERT (Lua's own error output): its argument, a string, goes to the error handler as a
// run-time error.
int __cdecl Alert(lua_State *L);

// 0xc7a440: appends the globals `function` reads and writes, then each nested function followed by its own symbols.
struct Proto;
void __cdecl CollectFunctionSymbols(const Proto *function, GZLua5SymbolList &symbols);

} // namespace nGZLua5
