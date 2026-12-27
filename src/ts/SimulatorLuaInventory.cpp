#include "ts/SimulatorLuaInventory.h"

#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "gz/cGZLua5Internals.h" // ThreadOf
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectTable.h"
#include "rz/GameAllocator.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ts/SimulatorLuaHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObject.h"

#include <vector>

using nGZLua5::ThreadOf;

namespace nTSSimulatorLua {

namespace {

// 0x5630a0 (__cdecl). Null when there is no such inventory, or no neighbourhood.
cITSInventory *__cdecl FindInventory(uint32_t kind, uint32_t ownerId)
{
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    if (!neighborhood) return nullptr;
    switch (kind) {
    case kGlobalInventory: return static_cast<cITSInventory *>(neighborhood->GetStateHelperOrDelegated());
    case kLotInventory: return As<cITSInventory>(neighborhood->GetLotInventory(static_cast<int32_t>(ownerId)));
    case kFamilyInventory: return As<cITSInventory>(neighborhood->GetFamilyInventory(ownerId));
    case kNeighborInventory: return As<cITSInventory>(neighborhood->GetSimInventory(ownerId));
    case kGameWideInventory: return As<cITSInventory>(TSGlobals()->GetGlobalInventory());
    default: return nullptr;
    }
}

int PushToken(lua_State *state, cITSInventoryToken *token)
{
    using InventoryToken = cTSLuaInventory::cTSLuaInventoryToken;
    return nTSLua::PushNewObject(new InventoryToken(token), InventoryToken::kClassName, state);
}

// The accepted tokens from `begin` to `end`, each under its number there.
template <class Accept> int PushTokenTable(lua_State *state, cITSInventory::Iterator begin, cITSInventory::Iterator end, Accept accept)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    int32_t index = 1;
    for (auto token = begin; token != end; ++token, ++index) {
        if (!accept(token->Get())) continue;
        thread->PushNumber(index);
        PushToken(state, token->Get());
        thread->RawSet(table);
    }
    return 1;
}

TokenFilter FlagsArgument(lua_State *state)
{
    TokenFilter filter;
    filter.flags = static_cast<int32_t>(ThreadOf(state)->ToUnsigned(1));
    return filter;
}

TokenFilter GuidArguments(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    TokenFilter filter;
    filter.guid = static_cast<int32_t>(thread->ToUnsigned(1));
    filter.flags = thread->GetTop() > 1 ? static_cast<int32_t>(thread->ToUnsigned(2)) : 0;
    return filter;
}

// A token as `addToken` makes it: its GUID is the first argument.
cRZAutoRefCount<cITSInventoryToken> NewToken(cIGZLua5Thread *thread)
{
    cRZAutoRefCount<cITSInventoryToken> token;
    GZCOM()->GetClassObject(cTSInventoryToken::kClassId, cITSInventoryToken::kInterfaceId, token.AsPPVoid());
    token->SetGuid(thread->ToUnsigned(1));
    return token;
}

void AddPropertyTable(cIGZLua5Thread *thread, int32_t table, cITSInventoryToken *token)
{
    thread->PushNil();
    while (thread->Next(table) != 0) {
        token->AddProperty(static_cast<int16_t>(static_cast<int32_t>(thread->ToNumber(-1))));
        thread->Pop(1);
    }
}

void AddPropertyArguments(cIGZLua5Thread *thread, int32_t first, int32_t last, cITSInventoryToken *token)
{
    for (int32_t argument = first; argument <= last; ++argument) token->AddProperty(static_cast<int16_t>(thread->ToUnsigned(argument)));
}

// The properties of a new token: the arguments from `first` on, or the values of the table that is the only one.
void AddProperties(cIGZLua5Thread *thread, int32_t first, cITSInventoryToken *token)
{
    const int32_t last = thread->GetTop();
    if (last == first && thread->IsTable(first))
        AddPropertyTable(thread, first, token);
    else
        AddPropertyArguments(thread, first, last, token);
}

} // namespace

bool TokenFilter::Accepts(cITSInventoryToken *token) const
{
    return token && (guid == kAny || static_cast<int32_t>(token->GetGuid()) == guid) &&
           (flags == kAny || static_cast<int16_t>(token->GetFlags()) == flags);
}

bool cTSLuaInventory::Init(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t kind = thread->ToUnsigned(1);
    if (!TSGlobals()->GetNeighborhood()) thread->Error("No neighborhood loaded for inventory access.");
    if (kind > kGameWideInventory) RaiseScriptError(thread, kErrorBadInventoryKind);
    mInventory = FindInventory(kind, thread->ToUnsigned(2));
    if (!mInventory) RaiseScriptError(thread, kErrorNoInventory);
    mObjects = new cTSInventoryManager(true);
    mObjects->SetInventory(mInventory.Get());
    return true;
}

int cTSLuaInventory::PushAddedToken(cIGZLua5Thread *thread, cITSInventoryToken *token) const
{
    thread->PushBoolean(mInventory->AddToken(token) >= 0);
    return 1;
}

int cTSLuaInventory::AddToken(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const cRZAutoRefCount<cITSInventoryToken> token = NewToken(thread);
    AddProperties(thread, 2, token.Get());
    return PushAddedToken(thread, token.Get());
}

int cTSLuaInventory::AddTokenWithCategory(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const cRZAutoRefCount<cITSInventoryToken> token = NewToken(thread);
    token->SetCategory(static_cast<int16_t>(thread->ToInteger(2)));
    AddProperties(thread, 3, token.Get());
    return PushAddedToken(thread, token.Get());
}

int cTSLuaInventory::RemoveTokensOfGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t guid = thread->ToUnsigned(1);
    const auto flags = static_cast<int16_t>(thread->ToUnsigned(2));
    int16_t mask = -1;
    if (thread->GetTop() == 3 || thread->GetTop() == 4) mask = static_cast<int16_t>(thread->ToUnsigned(3));
    // ORIGINAL-BUG: the fourth argument, a category, is read (0x56ff0a) and not used: only tokens of category 0 go.
    thread->PushBoolean(mInventory->RemoveTokens(guid, flags, mask, 0));
    return 1;
}

int cTSLuaInventory::RemoveMarkedTokens(lua_State *)
{
    mInventory->PurgeMarkedTokens();
    return 0;
}

int cTSLuaInventory::FindToken(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t count = thread->GetTop();
    const uint32_t guid = thread->ToUnsigned(1);
    uint16_t flags = 0;
    uint16_t mask = 0;
    if (count > 1) {
        flags = static_cast<uint16_t>(thread->ToUnsigned(2));
        mask = 0xffff;
    }
    if (count > 2) mask = static_cast<uint16_t>(thread->ToUnsigned(3));
    const bool backwards = thread->ToBoolean(4);
    const cITSInventory::Iterator found = mInventory->FindToken(guid, 0, flags, mask, backwards, 0);
    if (found != mInventory->TokensEnd()) return PushToken(state, found->Get());
    thread->PushNil();
    return 1;
}

int cTSLuaInventory::GetTokenAtIndex(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const cITSInventory::Iterator found = mInventory->TokenAt(static_cast<int16_t>(thread->ToUnsigned(1) - 1));
    if (found != mInventory->TokensEnd()) return PushToken(state, found->Get());
    thread->PushNil();
    return 1;
}

cITSInventory *cTSLuaInventory::CopySource(cIGZLua5Thread *thread) const
{
    const auto ownKind = static_cast<int16_t>(mInventory->GetOwnerKind());
    const auto ownOwner = static_cast<int16_t>(mInventory->GetOwnerId());
    const int32_t count = thread->GetTop();
    int32_t kind = ownKind;
    int32_t owner = ownOwner;
    if (count > 1) {
        kind = static_cast<int32_t>(thread->ToUnsigned(2));
        owner = 0;
    }
    if (count > 2) owner = static_cast<int32_t>(thread->ToUnsigned(3));
    if (kind == ownKind && owner == ownOwner) return mInventory.Get();
    cITSInventory *const source = FindInventory(static_cast<uint32_t>(kind), static_cast<uint32_t>(owner));
    if (!source) RaiseScriptError(thread, kErrorNoInventory);
    return source;
}

int cTSLuaInventory::CopyToken(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto place = static_cast<int16_t>(thread->ToUnsigned(1));
    thread->PushBoolean(mInventory->TransferToken(CopySource(thread), place, true, true));
    return 1;
}

int cTSLuaInventory::CopyCountedToken(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto place = static_cast<int16_t>(thread->ToUnsigned(1));
    thread->PushBoolean(mInventory->MergeEntryFrom(CopySource(thread), place));
    return 1;
}

int cTSLuaInventory::PushTokens(lua_State *state, const TokenFilter &filter) const
{
    return PushTokenTable(state, mInventory->TokensBegin(), mInventory->TokensEnd(), [&filter](cITSInventoryToken *token) {
        return filter.Accepts(token) && token->GetCategory() == filter.category;
    });
}

int cTSLuaInventory::PushCountedTokens(lua_State *state, const TokenFilter &filter) const
{
    return PushTokenTable(state, mInventory->EntriesBegin(), mInventory->EntriesEnd(),
                          [&filter](cITSInventoryToken *token) { return filter.Accepts(token); });
}

int32_t cTSLuaInventory::CountTokens(lua_State *, const TokenFilter &filter) const
{
    int32_t count = 0;
    const cITSInventory::Iterator end = mInventory->TokensEnd();
    for (auto token = mInventory->TokensBegin(); token != end; ++token)
        if (filter.Accepts(token->Get())) ++count;
    return count;
}

int cTSLuaInventory::GetTokens(lua_State *state) { return PushTokens(state, TokenFilter{}); }

int cTSLuaInventory::GetTokensByCategory(lua_State *state)
{
    TokenFilter filter;
    filter.category = static_cast<int16_t>(ThreadOf(state)->ToUnsigned(1));
    return PushTokens(state, filter);
}

int cTSLuaInventory::GetTokensByFlags(lua_State *state) { return PushTokens(state, FlagsArgument(state)); }

int cTSLuaInventory::GetTokensByGuid(lua_State *state) { return PushTokens(state, GuidArguments(state)); }

int cTSLuaInventory::GetCountedTokens(lua_State *state) { return PushCountedTokens(state, TokenFilter{}); }

int cTSLuaInventory::GetCountedTokensByFlags(lua_State *state) { return PushCountedTokens(state, FlagsArgument(state)); }

int cTSLuaInventory::GetCountedTokensByGuid(lua_State *state) { return PushCountedTokens(state, GuidArguments(state)); }

int cTSLuaInventory::CountAllTokens(lua_State *state)
{
    ThreadOf(state)->PushNumber(CountTokens(state, TokenFilter{}));
    return 1;
}

int cTSLuaInventory::CountTokensByFlags(lua_State *state)
{
    ThreadOf(state)->PushNumber(CountTokens(state, FlagsArgument(state)));
    return 1;
}

int cTSLuaInventory::CountTokensByGuid(lua_State *state)
{
    ThreadOf(state)->PushNumber(CountTokens(state, GuidArguments(state)));
    return 1;
}

int cTSLuaInventory::GetTokenArchiveGuids(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const auto place = static_cast<int16_t>(thread->ToUnsigned(1) - 1);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    const cITSInventory::Iterator found = mInventory->TokenAt(place);
    if (found == mInventory->TokensEnd()) return 1;
    const cRZAutoRefCount<cITSInventoryToken> token = *found;
    if (!token || token->GetObjectId() == 0) return 1;
    ifaces::GscObjectTable *const objects = ObjectTable();
    if (!objects) return 1;
    std::vector<uint32_t, GZServiceAllocator<uint32_t>> guids;
    objects->ReadObjectRecordIds(static_cast<int32_t>(token->GetObjectId()), &guids, mInventory->GetOwnerGroup(), nullptr);
    int32_t key = 0;
    for (const uint32_t guid : guids) SetNumber(thread, table, ++key, static_cast<int32_t>(guid));
    return 1;
}

int cTSLuaInventory::CreateTokenFromObject(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    auto *const object = static_cast<cITSObject *>(ObjectTable()->FindObject(static_cast<int32_t>(thread->ToUnsigned(1))));
    thread->PushNumber(mObjects->StoreObject(object));
    return 1;
}

int cTSLuaInventory::CreateObjectFromToken(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSObject *const object = mObjects->LoadObject(static_cast<int16_t>(thread->ToUnsigned(1)));
    thread->PushNumber(object ? static_cast<int16_t>(object->GetObjectId()) : 0);
    return 1;
}

int __cdecl cTSLuaInventory::cTSLuaInventoryToken::RefuseNew(lua_State *state)
{
    ThreadOf(state)->Error("Cannot directly create an InventoryToken--use Inventory class to access this wrapped class.");
    return 0;
}

int cTSLuaInventory::cTSLuaInventoryToken::PushDescription(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    SetNumber(thread, table, "GUID", static_cast<int32_t>(mToken->GetGuid()));
    SetNumber(thread, table, "Flags", static_cast<int16_t>(mToken->GetFlags()));
    // ORIGINAL-BUG: 0x573318 leaves out the last property.
    const auto count = static_cast<int16_t>(mToken->GetPropertyCount());
    for (int32_t index = 1; index < count; ++index)
        SetNumber(thread, table, index, static_cast<int16_t>(mToken->GetProperty(static_cast<int16_t>(index - 1))));
    return 1;
}

int cTSLuaInventory::cTSLuaInventoryToken::GetGuid(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int32_t>(mToken->GetGuid()));
    return 1;
}

int cTSLuaInventory::cTSLuaInventoryToken::GetFlags(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int16_t>(mToken->GetFlags()));
    return 1;
}

int cTSLuaInventory::cTSLuaInventoryToken::SetFlag(lua_State *state)
{
    mToken->AddFlags(static_cast<uint16_t>(ThreadOf(state)->ToUnsigned(1)));
    return 0;
}

int cTSLuaInventory::cTSLuaInventoryToken::TestFlag(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushBoolean(mToken->TestFlags(static_cast<uint16_t>(thread->ToUnsigned(1))));
    return 1;
}

int cTSLuaInventory::cTSLuaInventoryToken::ClearFlag(lua_State *state)
{
    mToken->ClearFlags(static_cast<uint16_t>(ThreadOf(state)->ToUnsigned(1)));
    return 0;
}

int cTSLuaInventory::cTSLuaInventoryToken::GetCategory(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<uint16_t>(mToken->GetCategory())); // the one number of 16 bits without a sign
    return 1;
}

int cTSLuaInventory::cTSLuaInventoryToken::SetCategory(lua_State *state)
{
    mToken->SetCategory(static_cast<int16_t>(ThreadOf(state)->ToUnsigned(1)));
    return 0;
}

int cTSLuaInventory::cTSLuaInventoryToken::CountProperties(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int16_t>(mToken->GetPropertyCount()));
    return 1;
}

int cTSLuaInventory::cTSLuaInventoryToken::ClearProperties(lua_State *)
{
    mToken->ClearProperties();
    return 0;
}

int16_t cTSLuaInventory::cTSLuaInventoryToken::PropertyArgument(cIGZLua5Thread *thread) const
{
    const auto place = static_cast<int32_t>(thread->ToUnsigned(1) - 1);
    if (place < 0 || place >= static_cast<int16_t>(mToken->GetPropertyCount())) RaiseScriptError(thread, kErrorBadPropertyIndex);
    return static_cast<int16_t>(place);
}

int cTSLuaInventory::cTSLuaInventoryToken::SetProperty(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t place = PropertyArgument(thread);
    thread->PushBoolean(mToken->SetProperty(place, static_cast<int16_t>(thread->ToUnsigned(2))));
    return 1;
}

int cTSLuaInventory::cTSLuaInventoryToken::GetProperty(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->PushNumber(static_cast<int16_t>(mToken->GetProperty(PropertyArgument(thread))));
    return 1;
}

int cTSLuaInventory::cTSLuaInventoryToken::PushProperty(lua_State *state)
{
    mToken->AddProperty(static_cast<int16_t>(ThreadOf(state)->ToUnsigned(1)));
    return 0;
}

int cTSLuaInventory::cTSLuaInventoryToken::PopProperty(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    int16_t value = 0;
    thread->PushBoolean(mToken->PopProperty(&value));
    thread->PushNumber(value);
    return 2;
}

int cTSLuaInventory::cTSLuaInventoryToken::GetProperties(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    thread->NewTable();
    const int32_t table = thread->GetTop();
    int32_t key = 0;
    const InventoryPropertyList::iterator end = mToken->PropertiesEnd();
    for (auto value = mToken->PropertiesBegin(); value != end; ++value) SetNumber(thread, table, ++key, *value);
    return 1;
}

int cTSLuaInventory::cTSLuaInventoryToken::SetProperties(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t count = thread->GetTop();
    mToken->ClearProperties();
    if (count <= 0) return 0;
    if (thread->IsTable(1))
        AddPropertyTable(thread, 1, mToken.Get());
    else
        AddPropertyArguments(thread, 1, count, mToken.Get());
    return 0;
}

} // namespace nTSSimulatorLua
