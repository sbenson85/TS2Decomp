#include "gz/cGZLua5CommandGenerator.h"

#include "gz/cGZLua5Internals.h"
#include "gz/cIGZLua5.h"
#include "rz/cRZVariant.h"

namespace {

constexpr size_t kInitialCommands = 500;
constexpr int32_t kCommandsPerGrowth = 20;
constexpr double kCallFailed = 2.0; // the only result of a call that could not be passed on

} // namespace

cGZLua5CommandGenerator::cGZLua5CommandGenerator() : mCommands(kInitialCommands) {}

const void *cGZLua5CommandGenerator::OwnVTable()
{
    const cGZLua5CommandGenerator generator;
    const void *const face = static_cast<const cRZUnknown *>(&generator);
    return *static_cast<const void *const *>(face);
}

const void *cGZLua5CommandGenerator::OwnGeneratorVTable()
{
    const cGZLua5CommandGenerator generator;
    const void *const face = static_cast<const cIGZCommandGenerator *>(&generator);
    return *static_cast<const void *const *>(face);
}

const void *cGZLua5CommandGenerator::OwnLuaVTable()
{
    const cGZLua5CommandGenerator generator;
    const void *const face = static_cast<const cIGZLua5CommandGenerator *>(&generator);
    return *static_cast<const void *const *>(face);
}

bool __cdecl cGZLua5CommandGenerator::Create(uint32_t iid, void **out)
{
    cRZUnknown *generator = new cGZLua5CommandGenerator;
    generator->AddRef();
    const bool found = generator->QueryInterface(iid, out);
    generator->Release();
    return found;
}

bool cGZLua5CommandGenerator::QueryInterface(uint32_t iid, void **out)
{
    *out = nullptr;
    if (iid == cIGZCommandGenerator::kIid)
        *out = static_cast<cIGZCommandGenerator *>(this);
    else if (iid == cIGZLua5CommandGenerator::kIid)
        *out = static_cast<cIGZLua5CommandGenerator *>(this);
    else
        return cRZUnknown::QueryInterface(iid, out);
    AddRef();
    return true;
}

bool cGZLua5CommandGenerator::Init()
{
    return false;
}

bool cGZLua5CommandGenerator::Init(cIGZCommandServer *server, cIGZLua5 *lua5, const cIGZString &tableName)
{
    if (tableName.Strlen() == 0 || !lua5 || !server) return false;
    if (!server->AddCommandGenerator(this)) return false;

    cIGZLua5Thread *thread = lua5->GetMainThread();
    const char *name = tableName.ToChar();
    thread->PushString(name);
    thread->RawGet(LUA_GLOBALSINDEX);
    const int32_t type = thread->Type(-1);
    thread->Pop(1);
    if (type == LUA_TNIL) {
        thread->PushString(name);
        thread->NewTable();
        thread->RawSet(LUA_GLOBALSINDEX);
    } else if (type != LUA_TTABLE) {
        server->RemoveCommandGenerator(this);
        return false;
    }

    mThread = thread;
    mServer = server;
    mTableName = tableName;
    mArguments = new cGZCommandParameterSet;
    mResults = new cGZCommandParameterSet;
    ForgetCommands();
    return true;
}

// (The two parameter sets go through their destructor, 0xd181c2.)
bool cGZLua5CommandGenerator::Shutdown()
{
    bool removed = true;
    if (mServer) {
        removed = mServer->RemoveCommandGenerator(this);
        mServer = nullptr;
    }
    mThread = nullptr;
    mArguments = nullptr;
    mResults = nullptr;
    ForgetCommands();
    return removed;
}

// (0xc7a6f0 destroys the entries of mCommands: std::vector.)
void cGZLua5CommandGenerator::ForgetCommands()
{
    mCommands.clear();
    mFreeIndices.clear();
    mIndexById.clear();
}

int32_t cGZLua5CommandGenerator::FindCommand(uint32_t id) const
{
    const auto found = mIndexById.find(id);
    if (found == mIndexById.end()) return kNoCommand;
    const int32_t index = found->second;
    const bool valid = index < int32_t(mCommands.size()) && index >= 0 && mCommands[index].id == id;
    return valid ? index : kNoCommand;
}

// (mCommands grows through 0xc7a7c0, 0xc7a970 and 0xc7aa50: std::vector.)
bool cGZLua5CommandGenerator::RegisterCommand(uint32_t id, const cIGZString &name, const cIGZString &description)
{
    if (mFreeIndices.empty()) {
        const int32_t first = int32_t(mCommands.size());
        const int32_t end = first + kCommandsPerGrowth;
        mCommands.resize(end);
        for (int32_t i = first; i < end; ++i) mFreeIndices.push_back(i);
    }

    const int32_t known = FindCommand(id);
    if (known != kNoCommand) return mCommands[known].name.IsEqual(name, true);

    const int32_t index = mFreeIndices.front();
    mFreeIndices.pop_front();
    mIndexById[id] = index;
    Command &command = mCommands[index];
    command.id = id;
    command.name = name;
    command.description = description;

    bool registered = true;
    const int32_t top = mThread->GetTop();
    mThread->PushString(mTableName.ToChar());
    mThread->RawGet(LUA_GLOBALSINDEX);
    if (mThread->Type(-1) == LUA_TTABLE) {
        mThread->PushString(command.name.ToChar());
        mThread->PushNumber(index);
        mThread->PushLightUserData(this);
        mThread->PushLightUserData(mThread.Get());
        mThread->PushCClosure(&CallCommand, 3);
        mThread->RawSet(-3);
    } else {
        registered = false;
    }
    mThread->SetTop(top);
    return registered;
}

bool cGZLua5CommandGenerator::UnregisterCommand(uint32_t id, uint32_t, uint32_t)
{
    const int32_t index = FindCommand(id);
    if (index == kNoCommand) return false;

    mFreeIndices.push_front(index);
    mIndexById.erase(id);
    mThread->PushString(mTableName.ToChar());
    mThread->RawGet(LUA_GLOBALSINDEX);
    if (mThread->Type(-1) == LUA_TTABLE) {
        mThread->PushString(mCommands[index].name.ToChar());
        mThread->PushNil();
        mThread->RawSet(-3);
    }
    mThread->Pop(1);
    return true;
}

int __cdecl cGZLua5CommandGenerator::CallCommand(lua_State *state)
{
    cIGZLua5Thread *thread = nGZLua5::ThreadOf(state);
    auto *const generator = static_cast<cGZLua5CommandGenerator *>(thread->ToUserData(thread->UpvalueIndex(2)));
    const void *const generatorsThread = thread->ToUserData(thread->UpvalueIndex(3));
    if (generator && generator->mServer && generatorsThread == generator->mThread.Get()) {
        const int32_t index = int32_t(thread->ToNumber(thread->UpvalueIndex(1)));
        if (index < int32_t(generator->mCommands.size()) && index >= 0) {
            generator->mArguments->SetParameterCount(0);
            generator->mResults->SetParameterCount(0);
            generator->TakeArguments(thread);
            const int32_t answer = generator->mServer->ExecuteCommand(generator->mCommands[index].id, generator->mArguments.Get(),
                                                                      generator->mResults.Get());
            return generator->PushResults(thread, answer);
        }
    }
    thread->PushNumber(kCallFailed);
    return 1;
}

void cGZLua5CommandGenerator::TakeArguments(cIGZLua5Thread *thread)
{
    const int32_t count = thread->GetTop();
    for (int32_t i = 1; i <= count; ++i) {
        cRZVariant value;
        switch (thread->Type(i)) {
        case LUA_TBOOLEAN: value.SetValBool(thread->ToBoolean(i)); break;
        case LUA_TNUMBER: value.SetValFloat64(thread->ToNumber(i)); break;
        case LUA_TSTRING: value.SetValString(cRZString(thread->ToString(i))); break;
        default: value.SetValFloat64(0.0); break;
        }
        mArguments->SetParameter(uint32_t(i - 1), &value);
    }
}

int cGZLua5CommandGenerator::PushResults(cIGZLua5Thread *thread, int32_t answer)
{
    thread->PushNumber(answer);
    int pushed = 1;
    cRZString text;
    for (int32_t key = mResults->GetFirstParameterIndex(); key != -1; key = mResults->GetNextParameterIndex(uint32_t(key))) {
        if (key == kUnreturnedResult) continue;
        cRZVariant *value = mResults->FindParameter(uint32_t(key));
        const uint32_t type = value ? value->GetType() : 0;
        if (!value) {
            thread->PushNil();
        } else if (type == cRZVariant::kTypeBool) {
            thread->PushBoolean(value->ValBool() != 0);
        } else if (type >= cRZVariant::kTypeUint8 && type <= cRZVariant::kTypeRZChar) {
            thread->PushNumber(value->ValFloat64());
        } else {
            value->GetValString(text, 0, ' ');
            thread->PushString(text.ToChar());
        }
        ++pushed;
    }
    return pushed;
}
