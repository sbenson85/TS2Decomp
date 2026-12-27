#include "gz/cGZLua5Thread.h"

#include "gz/FpuPrecision.h"
#include "gz/cGZLua5Internals.h"
#include "gz/cGZLua5TagMethods.h"
#include "gz/cGZLua5ThreadTable.h"

#include "rz/cRZString.h"

#include <cstring>

namespace {

constexpr char kTraceback[] = "_TRACEBACK";
constexpr char kAlert[] = "_ALERT";
constexpr int32_t kNoTag = -1;

} // namespace

cGZLua5Thread::cGZLua5Thread() {}

cGZLua5Thread::~cGZLua5Thread() noexcept {}

const void *cGZLua5Thread::OwnVTable()
{
    const cGZLua5Thread thread;
    const void *const face = static_cast<const cRZUnknown *>(&thread);
    return *static_cast<const void *const *>(face);
}

const void *cGZLua5Thread::OwnThreadVTable()
{
    const cGZLua5Thread thread;
    const void *const face = static_cast<const cIGZLua5Thread *>(&thread);
    return *static_cast<const void *const *>(face);
}

bool __cdecl cGZLua5Thread::Create(uint32_t iid, void **out)
{
    cRZUnknown *thread = new cGZLua5Thread;
    thread->AddRef();
    const bool found = thread->QueryInterface(iid, out);
    thread->Release();
    return found;
}

bool cGZLua5Thread::QueryInterface(uint32_t iid, void **out)
{
    *out = nullptr;
    if (iid == cIGZLua5Thread::kIid) {
        *out = static_cast<cIGZLua5Thread *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(iid, out);
}

uint32_t cGZLua5Thread::AddRef()
{
    return cRZUnknown::AddRef();
}

uint32_t cGZLua5Thread::Release()
{
    return cRZUnknown::Release();
}

cIGZLua5 *cGZLua5Thread::GetLua5()
{
    return mLua5.Get();
}

lua_State *cGZLua5Thread::GetLuaState()
{
    return mState;
}

void *cGZLua5Thread::GetUserData()
{
    return mUserData;
}

void cGZLua5Thread::SetUserData(void *userData)
{
    mUserData = userData;
}

int32_t cGZLua5Thread::GetThreadId()
{
    return mThreadId;
}

bool cGZLua5Thread::Init(cIGZLua5 *lua5, lua_State *state, int32_t threadId)
{
    const ScopedLuaPrecision precision;
    mThreadId = threadId;
    mState = state;
    mLua5 = lua5;
    PushString(kAlert);
    PushCClosure(nGZLua5::Alert, 0);
    RawSet(LUA_GLOBALSINDEX);
    return true;
}

bool cGZLua5Thread::Shutdown()
{
    const ScopedLuaPrecision precision;
    mState = nullptr;
    mLua5 = nullptr;
    mThreadId = -1;
    return true;
}

void cGZLua5Thread::YieldThread(int32_t resultCount)
{
    const ScopedLuaPrecision precision;
    lua_yield(mState, resultCount);
}

bool cGZLua5Thread::IsValid()
{
    const ScopedLuaPrecision precision;
    return mState && nGZLua5::ThreadOf(mState) == this && mThreadId != -1;
}

bool cGZLua5Thread::Destroy()
{
    const ScopedLuaPrecision precision;
    return mState && cGZLua5ThreadTable::FromState(mState)->DestroyThread(mState, mThreadId);
}

int32_t cGZLua5Thread::GetStatus()
{
    const ScopedLuaPrecision precision;
    if (!mState || mThreadId == -1) return kUnknownThread;
    return cGZLua5ThreadTable::FromState(mState)->GetStatus(mThreadId);
}

// ---- the Lua C API on this thread's state ----

int32_t cGZLua5Thread::GetTop()
{
    const ScopedLuaPrecision precision;
    return lua_gettop(mState);
}

void cGZLua5Thread::SetTop(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_settop(mState, index);
}

void cGZLua5Thread::PushValue(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_pushvalue(mState, index);
}

void cGZLua5Thread::Remove(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_remove(mState, index);
}

void cGZLua5Thread::Insert(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_insert(mState, index);
}

void cGZLua5Thread::Pop(int32_t count)
{
    const ScopedLuaPrecision precision;
    lua_settop(mState, -count - 1);
}

void cGZLua5Thread::Replace(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_replace(mState, index);
}

void cGZLua5Thread::XMove(lua_State *to, int32_t count)
{
    const ScopedLuaPrecision precision;
    lua_xmove(mState, to, count);
}

bool cGZLua5Thread::CheckStack(int32_t size)
{
    const ScopedLuaPrecision precision;
    return lua_checkstack(mState, size) != 0;
}

int32_t cGZLua5Thread::AbsoluteIndex(int32_t index)
{
    const ScopedLuaPrecision precision;
    // ORIGINAL-BUG: 0xc77440 takes 0 for an index from the top too: it answers the first free slot.
    if (index > LUA_REGISTRYINDEX && index <= 0) return index + 1 + GetTop();
    return index;
}

int32_t cGZLua5Thread::Type(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_type(mState, index);
}

const char *cGZLua5Thread::TypeName(int32_t type)
{
    const ScopedLuaPrecision precision;
    return lua_typename(mState, type);
}

bool cGZLua5Thread::IsNumber(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_isnumber(mState, index) != 0;
}

bool cGZLua5Thread::IsString(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_isstring(mState, index) != 0;
}

bool cGZLua5Thread::IsCFunction(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_iscfunction(mState, index) != 0;
}

bool cGZLua5Thread::IsFunction(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_type(mState, index) == LUA_TFUNCTION;
}

bool cGZLua5Thread::IsTable(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_type(mState, index) == LUA_TTABLE;
}

bool cGZLua5Thread::IsUserData(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_isuserdata(mState, index) != 0;
}

bool cGZLua5Thread::IsLightUserData(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_type(mState, index) == LUA_TLIGHTUSERDATA;
}

bool cGZLua5Thread::IsBoolean(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_type(mState, index) == LUA_TBOOLEAN;
}

bool cGZLua5Thread::IsNil(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_type(mState, index) == LUA_TNIL;
}

bool cGZLua5Thread::IsNone(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_type(mState, index) == LUA_TNONE;
}

bool cGZLua5Thread::IsNoneOrNil(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_type(mState, index) <= LUA_TNIL;
}

bool cGZLua5Thread::Equal(int32_t index1, int32_t index2)
{
    const ScopedLuaPrecision precision;
    return lua_equal(mState, index1, index2) != 0;
}

bool cGZLua5Thread::RawEqual(int32_t index1, int32_t index2)
{
    const ScopedLuaPrecision precision;
    return lua_rawequal(mState, index1, index2) != 0;
}

bool cGZLua5Thread::LessThan(int32_t index1, int32_t index2)
{
    const ScopedLuaPrecision precision;
    return lua_lessthan(mState, index1, index2) != 0;
}

int32_t cGZLua5Thread::ToInteger(int32_t index)
{
    const ScopedLuaPrecision precision;
    return static_cast<int32_t>(static_cast<int64_t>(lua_tonumber(mState, index)));
}

uint32_t cGZLua5Thread::ToUnsigned(int32_t index)
{
    const ScopedLuaPrecision precision;
    return static_cast<uint32_t>(static_cast<int64_t>(lua_tonumber(mState, index)));
}

double cGZLua5Thread::ToNumber(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_tonumber(mState, index);
}

bool cGZLua5Thread::ToBoolean(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_toboolean(mState, index) != 0;
}

const char *cGZLua5Thread::ToString(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_tostring(mState, index);
}

uint32_t cGZLua5Thread::StrLen(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_strlen(mState, index);
}

lua_CFunction cGZLua5Thread::ToCFunction(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_tocfunction(mState, index);
}

void *cGZLua5Thread::ToUserData(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_touserdata(mState, index);
}

lua_State *cGZLua5Thread::ToThread(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_tothread(mState, index);
}

const void *cGZLua5Thread::ToPointer(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_topointer(mState, index);
}

void cGZLua5Thread::PushNil()
{
    const ScopedLuaPrecision precision;
    lua_pushnil(mState);
}

void cGZLua5Thread::PushNumber(double number)
{
    const ScopedLuaPrecision precision;
    lua_pushnumber(mState, number);
}

void cGZLua5Thread::PushLString(const char *text, uint32_t length)
{
    const ScopedLuaPrecision precision;
    lua_pushlstring(mState, text, length);
}

void cGZLua5Thread::PushString(const char *text)
{
    const ScopedLuaPrecision precision;
    lua_pushstring(mState, text);
}

void cGZLua5Thread::PushCClosure(lua_CFunction function, int32_t upvalueCount)
{
    const ScopedLuaPrecision precision;
    lua_pushcclosure(mState, function, upvalueCount);
}

void cGZLua5Thread::PushBoolean(bool value)
{
    const ScopedLuaPrecision precision;
    lua_pushboolean(mState, value);
}

void cGZLua5Thread::PushLightUserData(void *pointer)
{
    const ScopedLuaPrecision precision;
    lua_pushlightuserdata(mState, pointer);
}

void *cGZLua5Thread::NewUserData(uint32_t size)
{
    const ScopedLuaPrecision precision;
    return lua_newuserdata(mState, size);
}

void cGZLua5Thread::NewTable()
{
    const ScopedLuaPrecision precision;
    lua_newtable(mState);
}

void cGZLua5Thread::GetTable(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_gettable(mState, index);
}

void cGZLua5Thread::RawGet(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_rawget(mState, index);
}

void cGZLua5Thread::RawGetI(int32_t index, int32_t n)
{
    const ScopedLuaPrecision precision;
    lua_rawgeti(mState, index, n);
}

void cGZLua5Thread::GetFEnv(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_getfenv(mState, index);
}

int32_t cGZLua5Thread::GetMetatable(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_getmetatable(mState, index);
}

void cGZLua5Thread::PushRegistry()
{
    const ScopedLuaPrecision precision;
    lua_pushvalue(mState, LUA_REGISTRYINDEX);
}

void cGZLua5Thread::PushGlobals()
{
    const ScopedLuaPrecision precision;
    lua_pushvalue(mState, LUA_GLOBALSINDEX);
}

void cGZLua5Thread::SetTable(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_settable(mState, index);
}

void cGZLua5Thread::RawSet(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_rawset(mState, index);
}

void cGZLua5Thread::RawSetI(int32_t index, int32_t n)
{
    const ScopedLuaPrecision precision;
    lua_rawseti(mState, index, n);
}

void cGZLua5Thread::SetFEnv(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_setfenv(mState, index);
}

void cGZLua5Thread::SetMetatable(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_setmetatable(mState, index);
}

void cGZLua5Thread::Call(int32_t argumentCount, int32_t resultCount)
{
    const ScopedLuaPrecision precision;
    lua_call(mState, argumentCount, resultCount);
}

int32_t cGZLua5Thread::PCall(int32_t argumentCount, int32_t resultCount, int32_t errorFunction, bool popError)
{
    const ScopedLuaPrecision precision;
    int32_t error;
    if (errorFunction == 0 && mLua5 && mLua5->GetErrorHandler()) {
        // The script function _TRACEBACK (Lua's debug library sets it) goes below the called function, as its error function.
        const int32_t tracebackIndex = GetTop() - argumentCount;
        lua_pushlstring(mState, kTraceback, sizeof(kTraceback) - 1);
        lua_rawget(mState, LUA_GLOBALSINDEX);
        lua_insert(mState, tracebackIndex);
        error = lua_pcall(mState, argumentCount, resultCount, tracebackIndex);
        lua_remove(mState, tracebackIndex);
    } else {
        error = lua_pcall(mState, argumentCount, resultCount, errorFunction);
    }
    if (error != LUA_OK) {
        ReportError(error);
        if (popError) Pop(1);
    }
    return error;
}

int32_t cGZLua5Thread::DoFile(const char *fileName)
{
    const ScopedLuaPrecision precision;
    return lua_dofile(mState, fileName);
}

int32_t cGZLua5Thread::DoString(const char *text)
{
    const ScopedLuaPrecision precision;
    return lua_dostring(mState, text);
}

int32_t cGZLua5Thread::DoBuffer(const char *text, uint32_t size, const char *chunkName)
{
    const ScopedLuaPrecision precision;
    return lua_dobuffer(mState, text, size, chunkName);
}

int32_t cGZLua5Thread::Load(lua_Chunkreader reader, void *data, const char *chunkName)
{
    const ScopedLuaPrecision precision;
    return lua_load(mState, reader, data, chunkName);
}

int32_t cGZLua5Thread::LoadFile(const char *fileName)
{
    const ScopedLuaPrecision precision;
    const int32_t error = luaL_loadfile(mState, fileName);
    if (error != LUA_OK) ReportLoadError(error);
    return error;
}

int32_t cGZLua5Thread::LoadString(const char *text)
{
    const ScopedLuaPrecision precision;
    const int32_t error = luaL_loadbuffer(mState, text, std::strlen(text), text);
    if (error != LUA_OK) ReportLoadError(error);
    return error;
}

int32_t cGZLua5Thread::LoadBuffer(const char *text, uint32_t size, const char *chunkName)
{
    const ScopedLuaPrecision precision;
    const int32_t error = luaL_loadbuffer(mState, text, size, chunkName);
    if (error != LUA_OK) ReportLoadError(error);
    return error;
}

bool cGZLua5Thread::GetFunctionSymbols(int32_t index, GZLua5SymbolList &symbols)
{
    const ScopedLuaPrecision precision;
    if (lua_type(mState, index) != LUA_TFUNCTION) return false;
    // ORIGINAL-BUG: 0xc77b20 takes a C function for a Lua one: its code pointer is read as the Proto.
    const auto *closure = static_cast<const nGZLua5::LuaClosure *>(lua_topointer(mState, index));
    if (!closure || !closure->proto) return false;
    nGZLua5::CollectFunctionSymbols(closure->proto, symbols);
    return true;
}

void cGZLua5Thread::Error(const char *message)
{
    const ScopedLuaPrecision precision;
    luaL_error(mState, message); // ORIGINAL-BUG: 0xc77a80 passes the message as the format, so a '%' in it is one
}

int32_t cGZLua5Thread::Next(int32_t index)
{
    const ScopedLuaPrecision precision;
    return lua_next(mState, index);
}

void cGZLua5Thread::Concat(int32_t count)
{
    const ScopedLuaPrecision precision;
    lua_concat(mState, count);
}

void cGZLua5Thread::Register(lua_CFunction function, const char *name)
{
    const ScopedLuaPrecision precision;
    lua_pushstring(mState, name);
    lua_pushcclosure(mState, function, 0);
    lua_settable(mState, LUA_GLOBALSINDEX);
}

int32_t cGZLua5Thread::UpvalueIndex(int32_t upvalue)
{
    const ScopedLuaPrecision precision;
    return lua_upvalueindex(upvalue);
}

void cGZLua5Thread::SetGlobal(const char *name)
{
    const ScopedLuaPrecision precision;
    lua_pushstring(mState, name);
    lua_insert(mState, -2);
    lua_settable(mState, LUA_GLOBALSINDEX);
}

void cGZLua5Thread::GetGlobal(const char *name)
{
    const ScopedLuaPrecision precision;
    lua_pushstring(mState, name);
    lua_gettable(mState, LUA_GLOBALSINDEX);
}

int32_t cGZLua5Thread::Ref()
{
    const ScopedLuaPrecision precision;
    return luaL_ref(mState, LUA_REGISTRYINDEX);
}

void cGZLua5Thread::GetRef(int32_t reference)
{
    const ScopedLuaPrecision precision;
    lua_rawgeti(mState, LUA_REGISTRYINDEX, reference);
}

void cGZLua5Thread::Unref(int32_t reference)
{
    luaL_unref(mState, LUA_REGISTRYINDEX, reference);
}

// ---- tags: each calls the script function of the same name (cGZLua5TagMethods.cpp) protected ----

int32_t cGZLua5Thread::GetTag(int32_t index)
{
    const ScopedLuaPrecision precision;
    lua_pushvalue(mState, index);
    lua_pushvalue(mState, -1);
    PushCClosure(nGZLua5::Tag, 0);
    lua_replace(mState, -3);
    if (PCall(1, 1, 0, true) != LUA_OK) return kNoTag;
    const auto tag = static_cast<int32_t>(lua_tonumber(mState, -1));
    lua_settop(mState, -2);
    return tag != 0 ? tag : kNoTag;
}

void cGZLua5Thread::GetTagMethod(int32_t tag, const char *event)
{
    const ScopedLuaPrecision precision;
    PushCClosure(nGZLua5::GetTagMethod, 0);
    lua_pushnumber(mState, tag);
    lua_pushstring(mState, event);
    if (PCall(2, 1, 0, true) != LUA_OK) lua_pushnil(mState);
}

void cGZLua5Thread::SetTagMethod(int32_t tag, const char *event)
{
    const ScopedLuaPrecision precision;
    PushCClosure(nGZLua5::SetTagMethod, 0);
    lua_pushnumber(mState, tag);
    lua_pushstring(mState, event);
    lua_pushvalue(mState, -4);
    PCall(3, 0, 0, true);
    lua_settop(mState, -2);
}

int32_t cGZLua5Thread::NewTag()
{
    const ScopedLuaPrecision precision;
    PushCClosure(nGZLua5::NewTag, 0);
    if (PCall(0, 1, 0, true) != LUA_OK) return kNoTag;
    // ORIGINAL-BUG: 0xc78930 reads the result at index 1, the bottom of the stack, not the top: with anything on the stack
    // before the call the answer is that value (or no tag).
    const auto tag = static_cast<int32_t>(lua_tonumber(mState, 1));
    lua_settop(mState, -2);
    return tag > 0 ? tag : kNoTag;
}

void cGZLua5Thread::SetTag(int32_t tag)
{
    const ScopedLuaPrecision precision;
    nGZLua5::SetTagOfTop(mState, tag);
}

int32_t cGZLua5Thread::CopyTagMethods(int32_t toTag, int32_t fromTag)
{
    const ScopedLuaPrecision precision;
    PushCClosure(nGZLua5::CopyTagMethods, 0);
    lua_pushnumber(mState, toTag);
    lua_pushnumber(mState, fromTag);
    PCall(2, 0, 0, true);
    return toTag;
}

int32_t cGZLua5Thread::CloneTag(int32_t tag)
{
    const ScopedLuaPrecision precision;
    return CopyTagMethods(NewTag(), tag);
}

void cGZLua5Thread::PushUserTag(void *pointer, int32_t tag)
{
    const ScopedLuaPrecision precision;
    nGZLua5::PushTaggedPointer(mState, pointer, tag);
}

void *cGZLua5Thread::UnboxUserTag(int32_t index)
{
    const ScopedLuaPrecision precision;
    return *static_cast<void **>(ToUserData(index));
}

// ---- errors ----

void cGZLua5Thread::ReportError(int32_t error)
{
    const char *message = ToString(-1);
    cIGZLua5 *lua5 = GetLua5();
    if (!lua5) return;
    if (const GZLua5ErrorHandler handler = lua5->GetErrorHandler()) handler(this, error, message);
}

void cGZLua5Thread::ReportLoadError(int32_t error)
{
    if (Type(-1) == LUA_TSTRING) ReportError(error);
}

namespace nGZLua5 {

int __cdecl Alert(lua_State *L)
{
    cIGZLua5Thread *thread = ThreadOf(L);
    if (!thread) return 0;
    cIGZLua5 *lua5 = thread->GetLua5();
    if (!lua5) return 0;
    const GZLua5ErrorHandler handler = lua5->GetErrorHandler();
    if (handler && thread->Type(-1) == LUA_TSTRING) handler(thread, LUA_ERRRUN, thread->ToString(-1));
    return 0;
}

// (The list grows through 0xc7a400, 0xc76f20, 0xc77140 and 0xc77190: std::vector, ours by the member that uses it.)
void __cdecl CollectFunctionSymbols(const Proto *function, GZLua5SymbolList &symbols)
{
    for (int i = 0; i < function->instructionCount; ++i) {
        const Instruction instruction = function->code[i];
        int32_t kind;
        switch (OpcodeOf(instruction)) {
        case OP_GETGLOBAL: kind = GZLua5Symbol::kReadsGlobal; break;
        case OP_SETGLOBAL: kind = GZLua5Symbol::kWritesGlobal; break;
        default: continue;
        }
        GZLua5Symbol symbol;
        symbol.kind = kind;
        symbol.line = function->lines ? function->lines[i] : 0;
        symbol.name = new cRZString(function->constants[ConstantIndexOf(instruction)].value.string->Text());
        symbols.push_back(symbol);
    }
    for (int i = 0; i < function->nestedCount; ++i) {
        const Proto *nested = function->nested[i];
        GZLua5Symbol symbol;
        symbol.kind = GZLua5Symbol::kFunction;
        symbol.line = nested->lineDefined;
        symbol.name = new cRZString;
        symbols.push_back(symbol);
        CollectFunctionSymbols(nested, symbols);
    }
}

} // namespace nGZLua5
