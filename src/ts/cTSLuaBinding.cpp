#include "ts/cTSLuaBinding.h"

#include "gz/cGZLua5Internals.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZLua5Thread.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistSystem.h"

#include <algorithm>

namespace nTSLua {

namespace {

constexpr uint32_t kIidStream = 0x051b11bd;

// What ReadRecordChunk reads from, and into.
struct RecordReader {
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    char buffer[0x200];
};
static_assert(sizeof(RecordReader) == 0x204);

cIGZPersistResourceManager *ResourceManager()
{
    auto *const persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    return static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
}

// Makes an empty global table and leaves it on the stack; returns its index.
int32_t PushNewGlobalTable(cIGZLua5Thread *thread, const char *name)
{
    thread->PushString(name);
    thread->NewTable();
    thread->SetTable(LUA_GLOBALSINDEX);
    thread->PushString(name);
    thread->GetTable(LUA_GLOBALSINDEX);
    return thread->GetTop();
}

void PushMember(cIGZLua5Thread *thread, const ClassMember &member)
{
    switch (member.kind) {
    case ClassMember::kMethod:
        thread->PushLightUserData(const_cast<ClassMember *>(&member)); // Lua has no const pointers
        thread->PushCClosure(&CallMethod, 1);
        break;
    case ClassMember::kFunction: thread->PushCClosure(member.function, 0); break;
    case ClassMember::kUnsigned: thread->PushNumber(member.unsignedNumber); break;
    case ClassMember::kSigned: thread->PushNumber(member.signedNumber); break;
    case ClassMember::kFloat: thread->PushNumber(member.floatNumber); break;
    case ClassMember::kBoolean: thread->PushBoolean(member.boolean); break;
    }
}

} // namespace

int cTSLuaObject::PushDescription(lua_State *state)
{
    nGZLua5::ThreadOf(state)->PushNil();
    return 1;
}

int __cdecl PushNewObject(cTSLuaObject *created, const char *className, lua_State *state)
{
    const cRZAutoRefCount<cTSLuaObject> held(created); // lets go of it when Init raises a script error
    cIGZLua5Thread *const thread = nGZLua5::ThreadOf(state);
    created->Init(state);
    *static_cast<cTSLuaObject **>(thread->NewUserData(sizeof created)) = created;
    const int32_t instance = thread->GetTop();
    thread->PushString(className);
    thread->GetTable(LUA_GLOBALSINDEX);
    thread->GetMetatable(-1);
    thread->SetMetatable(instance);
    thread->SetTop(instance);
    created->AddRef(); // CollectObject releases it
    return 1;
}

cTSLuaObject *__cdecl ObjectAt(lua_State *state, int32_t index)
{
    return *static_cast<cTSLuaObject **>(nGZLua5::ThreadOf(state)->ToUserData(index));
}

int __cdecl CollectObject(lua_State *state)
{
    cTSLuaObject *object = ObjectAt(state, 1);
    object->Shutdown(state);
    object->Release();
    return 0;
}

int __cdecl DescribeObject(lua_State *state)
{
    nGZLua5::ThreadOf(state)->PushString("");
    return 1;
}

int __cdecl CallMethod(lua_State *state)
{
    cIGZLua5Thread *thread = nGZLua5::ThreadOf(state);
    if (!thread->IsUserData(1)) {
        // DEVIATION(prose): 0xb65d4c the developer's error text
        thread->Error("A method of a C++ class was called without an instance of it.");
        return 0;
    }
    cTSLuaObject *object = ObjectAt(state, 1);
    thread->Remove(1);
    const auto *const member = static_cast<const ClassMember *>(thread->ToUserData(thread->UpvalueIndex(1)));
    return member->method(object, state);
}

void __cdecl RegisterLuaClass(lua_State *state, lua_CFunction constructor, const char *className, const ClassMember *members,
                              uint32_t count)
{
    cIGZLua5Thread *thread = nGZLua5::ThreadOf(state);
    const int32_t table = PushNewGlobalTable(thread, className);
    thread->NewTable();
    thread->SetMetatable(table);
    thread->GetMetatable(table);
    const int32_t metatable = thread->GetTop();

    thread->PushString("__metatable");
    thread->PushValue(table);
    thread->SetTable(metatable);
    thread->PushString("__index");
    thread->PushValue(table);
    thread->SetTable(metatable);
    thread->PushString("__gc");
    thread->PushCClosure(&CollectObject, 0);
    thread->SetTable(metatable);
    thread->PushString("__tostring");
    thread->PushCClosure(&DescribeObject, 0);
    thread->SetTable(metatable);
    thread->PushString("new");
    thread->PushCClosure(constructor, 0);
    thread->SetTable(table);

    for (uint32_t i = 0; i < count; ++i) {
        if (members[i].kind > ClassMember::kBoolean) continue;
        thread->PushString(members[i].name);
        PushMember(thread, members[i]);
        thread->RawSet(table);
    }
    thread->Pop(2);
}

void __cdecl RegisterLibrary(lua_State *state, const char *name, const LibraryFunction *functions, uint32_t count)
{
    cIGZLua5Thread *thread = nGZLua5::ThreadOf(state);
    const int32_t table = PushNewGlobalTable(thread, name);
    for (uint32_t i = 0; i < count; ++i) {
        thread->PushString(functions[i].name);
        thread->PushCClosure(functions[i].function, 0);
        thread->RawSet(table);
    }
    thread->Pop(1);
}

void __cdecl LuaUnregister(cIGZLua5Thread *thread, const char *name, int32_t tableIndex)
{
    thread->PushString(name);
    thread->PushNil();
    thread->RawSet(tableIndex);
}

const char *__cdecl ReadRecordChunk(lua_State *, void *data, size_t *size)
{
    auto &reader = *static_cast<RecordReader *>(data);
    const uint32_t position = reader.record->GetPosition();
    *size = std::min(reader.record->GetSize() - position, uint32_t(sizeof reader.buffer));
    reader.record->ReadBytes(reader.buffer, *size);
    return *size ? reader.buffer : nullptr;
}

bool __cdecl LoadScriptResource(const cGZPersistResourceKey &key, cIGZPersistDBSegment *segment, cIGZLua5Thread *thread,
                                cIGZString *name)
{
    RecordReader reader;
    const bool opened = segment ? segment->OpenRecord(key, reader.record.AsOut(), 1)
                                : ResourceManager()->OpenRecord(key, reader.record.AsOut(), 0) != 0;
    if (!opened) return false;
    cRZAutoRefCount<cIGZIStream> stream;
    if (!reader.record->QueryInterface(kIidStream, stream.AsPPVoid())) return false;

    uint32_t unused = 0;
    stream->GetUint32(&unused);
    cRZString scriptName;
    stream->GetGZStr(&scriptName);
    const int32_t error = thread->Load(&ReadRecordChunk, &reader, scriptName.ToChar());
    reader.record->Close();
    if (name) *name = scriptName;
    return error == LUA_OK;
}

} // namespace nTSLua
