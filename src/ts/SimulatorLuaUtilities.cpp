#include "ts/SimulatorLuaUtilities.h"

#include "app/AppInit.h" // GetOptionMask, HasOptionBits
#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "gz/cGZAny.h"
#include "gz/cGZLua5Internals.h" // ThreadOf
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZLua5Thread.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSLotInfo.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/SimulatorLuaHelpers.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSPersistContext.h"
#include "ts/cTSBusinessInfo.h"
#include "ts/cTSGameStateController.h" // kBusinessPersistContextId
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimulator.h" // MakeBusinessInfoKey
#include "ts/cTSString.h"

#include <algorithm>
#include <bit>
#include <iterator>

using appinit::GetOptionMask;
using appinit::HasOptionBits;
using nGZLua5::ThreadOf;

namespace nTSSimulatorLua {

namespace {

int PushUnsigned(cIGZLua5Thread *thread, uint32_t value)
{
    thread->PushNumber(value);
    return 1;
}

int PushBoolean(cIGZLua5Thread *thread, bool value)
{
    thread->PushBoolean(value);
    return 1;
}

uint32_t ToUint32(cIGZLua5Thread *thread, int32_t argument) { return static_cast<uint32_t>(thread->ToInteger(argument)); }

// The mask of the bit a script means by its second argument.
uint32_t BitArgument(cIGZLua5Thread *thread) { return 1u << ((ToUint32(thread, 2) - 1) & 31); }

uint32_t ShiftArgument(cIGZLua5Thread *thread) { return ToUint32(thread, 2) & 31; }

int PushTableString(cIGZLua5Thread *thread, uint32_t table, uint32_t entry, uint32_t group)
{
    cTSString text;
    text.Construct(static_cast<uint16_t>(table), static_cast<uint16_t>(entry), group, cTSString::kStringTableType);
    thread->PushString(text.mString.ToChar());
    return 1;
}

} // namespace

// ---- Global functions ----

int __cdecl GetString(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t table = thread->ToUnsigned(1);
    const uint32_t entry = thread->ToUnsigned(2);
    return PushTableString(thread, table, entry, ToUint32(thread, 3));
}

int __cdecl GetStringBySelector(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t table = thread->ToUnsigned(1);
    const uint32_t entry = thread->ToUnsigned(2);
    const uint32_t guid = thread->ToUnsigned(3);
    auto *const selector = static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
    return PushTableString(thread, table, entry, selector->GetGroup());
}

int __cdecl CreateObjectGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t high = ToUint32(thread, 1);
    const uint32_t low = ToUint32(thread, 2);
    return PushUnsigned(thread, high << 16 | (low & 0xffff));
}

int __cdecl SplitObjectGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t guid = ToUint32(thread, 1);
    thread->PushNumber(guid >> 16);
    thread->PushNumber(guid & 0xffff);
    return 2;
}

int __cdecl RoundFloat(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    // Added to 1.5 * 2^23 a float has no bits left for a fraction: the integer is in the low bits of the sum, for numbers below 2^22.
    constexpr float kIntegerBias = 12582912.0f;
    const float biased = static_cast<float>(thread->ToNumber(1)) + kIntegerBias;
    thread->PushNumber(static_cast<int32_t>(std::bit_cast<uint32_t>(biased) - std::bit_cast<uint32_t>(kIntegerBias)));
    return 1;
}

int __cdecl IsBitSet(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t number = ToUint32(thread, 1);
    return PushBoolean(thread, (number & BitArgument(thread)) != 0);
}

int __cdecl SetBit(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t number = ToUint32(thread, 1);
    return PushUnsigned(thread, number | BitArgument(thread));
}

int __cdecl ClearBit(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t number = ToUint32(thread, 1);
    return PushUnsigned(thread, number & ~BitArgument(thread));
}

int __cdecl BitwiseAnd(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t number = ToUint32(thread, 1);
    return PushUnsigned(thread, number & ToUint32(thread, 2));
}

int __cdecl BitwiseOr(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t number = ToUint32(thread, 1);
    return PushUnsigned(thread, number | ToUint32(thread, 2));
}

int __cdecl BitwiseXOr(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t number = ToUint32(thread, 1);
    return PushUnsigned(thread, number ^ ToUint32(thread, 2));
}

int __cdecl ShiftLeft(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t number = ToUint32(thread, 1);
    return PushUnsigned(thread, number << ShiftArgument(thread));
}

int __cdecl ShiftRight(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t number = ToUint32(thread, 1);
    return PushUnsigned(thread, number >> ShiftArgument(thread));
}

// ---- nMessaging ----

namespace {

using MessageRef = cRZAutoRefCount<cRZMessage2Standard>;

MessageRef NewMessage(uint32_t type)
{
    MessageRef message(new cRZMessage2Standard);
    message->SetType(type);
    return message;
}

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

} // namespace

int __cdecl SubscribeMessage(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t objectId = thread->ToUnsigned(1);
    const uint32_t message = thread->ToUnsigned(2);
    const char *const treeName = thread->ToString(3);
    ifaces::cTSObject *const object = ObjectTable()->GetObjectById(static_cast<int32_t>(objectId));
    LuaAssert(thread, object != nullptr, kNoSuchObject, objectId);
    cRZString name(treeName);
    As<cIEdithObjectModule>(ObjectTable())->RegisterMessageHandler(object, message, &name);
    return 0;
}

int __cdecl PostScriptMessage(lua_State *state)
{
    using SetData = void (cRZMessage2Standard::*)(uint32_t);
    static constexpr SetData kSetData[] = {&cRZMessage2Standard::SetData1, &cRZMessage2Standard::SetData2,
                                           &cRZMessage2Standard::SetData3, &cRZMessage2Standard::SetData4};
    constexpr int32_t kFirstData = 2; // the argument
    constexpr int32_t kLastData = kFirstData + static_cast<int32_t>(std::size(kSetData)) - 1;

    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t last = std::min(thread->GetTop(), kLastData);
    const MessageRef message = NewMessage(ToUint32(thread, 1));
    for (int32_t argument = kFirstData; argument <= last; ++argument) {
        const SetData setData = kSetData[argument - kFirstData];
        switch (thread->Type(argument)) {
        case LUA_TBOOLEAN: (message.Get()->*setData)(thread->ToBoolean(argument) ? 1 : 0); break;
        case LUA_TNUMBER: (message.Get()->*setData)(ToUint32(thread, argument)); break;
        case LUA_TSTRING: { // its data word stays unset
            const char *const text = thread->ToString(argument);
            LuaAssert(thread, !message->HasString(), "Trying to set more than one string value in message!");
            message->SetString(new cRZString(text));
            break;
        }
        }
    }
    MessageServer()->MessagePost(message.Get(), false);
    return 0;
}

// ---- nGameState ----

namespace {

cRZAutoRefCount<cIGZPropertySetString> GameSettings()
{
    constexpr uint32_t kSettingsService = 0x0ac1887e, kPropertySetIid = 0x4bb0d269;
    cRZAutoRefCount<cIGZPropertySetString> settings;
    if (cIGZFrameWork *const framework = RZFramework()) {
        framework->GetSystemService(kSettingsService, kPropertySetIid, settings.AsPPVoid());
    }
    return settings;
}

// The script's number as a value of the type the setting has now; a new one is a signed integer.
void SetNumberProperty(cIGZLua5Thread *thread, cIGZPropertySetString *settings, const GZServiceString &name)
{
    const auto *const current = static_cast<const cIGZAny *>(settings->GetProperty(&name));
    const uint32_t type = current ? current->GetType() : gzany::kTypeSint32;
    if (type == gzany::kTypeFloat32) {
        gz::AnyFloat32 value(static_cast<float>(thread->ToNumber(2)));
        settings->SetProperty(&name, &value);
    } else if (type == gzany::kTypeUint32) {
        gz::AnyUint32 value(ToUint32(thread, 2));
        settings->SetProperty(&name, &value);
    } else {
        gz::AnySint32 value(static_cast<int32_t>(thread->ToUnsigned(2)));
        settings->SetProperty(&name, &value);
    }
}

} // namespace

int __cdecl GetLotTripInfo(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    LotTransitionInfo info{};
    GameState()->GetLotTransitionInfo(&info);
    thread->PushBoolean(info.mActive);
    thread->PushNumber(static_cast<int32_t>(info.mUnidentified04));
    thread->PushNumber(info.mLotNumber);
    return 3;
}

int __cdecl GetTransitionsEnabled(lua_State *state) { return PushBoolean(ThreadOf(state), GameState()->HasPendingSaveTransition()); }

int __cdecl GetSaveLotEnabled(lua_State *state) { return PushBoolean(ThreadOf(state), GameState()->CanResetNeighborhood()); }

int __cdecl GetCurrentState(lua_State *state)
{
    ThreadOf(state)->PushNumber(static_cast<int32_t>(GameState()->GetModeId()));
    return 1;
}

int __cdecl GetInstalledEps(lua_State *state) { return PushUnsigned(ThreadOf(state), GetOptionMask()); }

int __cdecl IsEpInstalled(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t pack = 1u << (ToUint32(thread, 1) & 31);
    return PushBoolean(thread, static_cast<uint8_t>(HasOptionBits(pack)) != 0);
}

int __cdecl GetGameProperty(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const GZServiceString name(thread->ToString(1));
    const cRZAutoRefCount<cIGZPropertySetString> settings = GameSettings();
    const auto *const value = static_cast<const cIGZAny *>(settings->GetProperty(&name));
    if (!value) {
        thread->PushNil();
        return 1;
    }
    switch (value->GetType()) {
    case gzany::kTypeSint32: thread->PushNumber(static_cast<const gz::AnySint32 *>(value)->mValue); break;
    case gzany::kTypeUint32: thread->PushNumber(static_cast<const gz::AnyUint32 *>(value)->mValue); break;
    case gzany::kTypeFloat32: thread->PushNumber(static_cast<const gz::AnyFloat32 *>(value)->mValue); break;
    case gzany::kTypeBoolean: thread->PushBoolean(static_cast<const gz::AnyBoolean *>(value)->mValue != 0); break;
    case gzany::kTypeString: thread->PushString(static_cast<const gz::AnyString *>(value)->mString->ToChar()); break;
    default: LuaAssert(thread, false, "Return type not supported!");
    }
    return 1;
}

int __cdecl SetGameProperty(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t count = thread->GetTop();
    LuaAssert(thread, count == 2, "Invalid number of parameters (%d) to nGameState.SetProperty()!", count);
    const GZServiceString name(thread->ToString(1));
    const cRZAutoRefCount<cIGZPropertySetString> settings = GameSettings();
    switch (thread->Type(2)) {
    case LUA_TBOOLEAN: {
        gz::AnyBoolean value(thread->ToBoolean(2));
        settings->SetProperty(&name, &value);
        break;
    }
    case LUA_TNUMBER: SetNumberProperty(thread, settings.Get(), name); break;
    case LUA_TSTRING: {
        gz::AnyString value(thread->ToString(2));
        settings->SetProperty(&name, &value);
        break;
    }
    default: LuaAssert(thread, false, "Could not retrieve valid type for value!");
    }
    return 0;
}

// ---- nBusiness ----

namespace {

constexpr uint32_t kBusinessOpened = 0xf0597bec, kBusinessClosed = 0xf0597bf3; // messages: data 1 the lot
constexpr uint32_t kOpenForBusiness = 8;                                       // the expansion pack's bit (GetOptionMask)

PersistKey BusinessKeyOf(cIGZLua5Thread *thread, uint32_t lotId)
{
    auto *const lot = static_cast<cITSLotInfo *>(NeighborhoodGroup()->QueryByKey(static_cast<int32_t>(lotId)));
    LuaAssert(thread, lot != nullptr, kNoSuchLot, lotId);
    return MakeBusinessInfoKey(As<ifaces::cITSLotInfo>(lot));
}

// The businesses of all lots, by key.
cITSPersistContext *Businesses(cIGZLua5Thread *thread)
{
    cITSPersistContext *const context = GameState()->GetPersistContext(cTSGameStateController::kBusinessPersistContextId);
    LuaAssert(thread, context != nullptr, "Persist context does not exist. Contact an SE.");
    return context;
}

void SendBusinessMessage(uint32_t type, uint32_t lotId)
{
    const MessageRef message = NewMessage(type);
    message->SetData1(lotId);
    MessageServer()->MessageSend(message.Get());
}

} // namespace

int __cdecl LotHasBusiness(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    if (!static_cast<uint8_t>(HasOptionBits(kOpenForBusiness))) return PushBoolean(thread, false);
    const PersistKey key = BusinessKeyOf(thread, thread->ToUnsigned(1));
    cITSPersistContext *const businesses = Businesses(thread);
    cRZAutoRefCount<cITSBusinessInfo> business;
    businesses->GetResource(&key, cITSBusinessInfo::kInterfaceId, business.AsPPVoid());
    return PushBoolean(thread, static_cast<bool>(business));
}

int __cdecl CreateBusiness(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t lotId = thread->ToUnsigned(1);
    const PersistKey key = BusinessKeyOf(thread, lotId);
    cITSPersistContext *const businesses = Businesses(thread);
    cRZAutoRefCount<cITSBusinessInfo> business;
    businesses->GetResource(&key, cITSBusinessInfo::kInterfaceId, business.AsPPVoid());
    LuaAssert(thread, !business, "A BusinessInfo is already created for lot %d!", lotId);

    GZCOM()->GetClassObject(cTSBusinessInfo::kClassId, cITSBusinessInfo::kInterfaceId, business.AsPPVoid());
    business->SetKey(std::bit_cast<cGZPersistResourceKey>(key));
    constexpr uint32_t kEveryRelease = 0xffffffff; // the mask of ReleaseResources
    businesses->AddResource(business.Get(), false, 0, kEveryRelease);
    SendBusinessMessage(kBusinessOpened, lotId);
    return PushBoolean(thread, static_cast<bool>(business));
}

int __cdecl RemoveBusiness(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t lotId = thread->ToUnsigned(1);
    const PersistKey key = BusinessKeyOf(thread, lotId);
    const bool removed = Businesses(thread)->DeleteResource(&key) != 0;
    if (removed) SendBusinessMessage(kBusinessClosed, lotId);
    return PushBoolean(thread, removed);
}

} // namespace nTSSimulatorLua
