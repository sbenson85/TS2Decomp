#include "ts/SimulatorLuaCommands.h"

#include "game/vtable.h"         // As: views what the globals give as the hand-written interfaces
#include "gz/cGZLua5Internals.h" // ThreadOf
#include "ifaces/TreeOwner.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h" // GetCachedSingletonC
#include "rz/cRZString.h"
#include "simantics/SimAnticsParams.h" // XPrimParam
#include "simantics/TreeFrame.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/SimulatorLuaObjects.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSSimulatorLuaScriptParser.h" // ScriptContext
#include "ts/cTSTradeableRewardsService.h"

#include <algorithm>
#include <array>

using nGZLua5::ThreadOf;

namespace nTSSimulatorLua::nCommands {

namespace {

constexpr uint16_t kTempCount = 8;
constexpr uint32_t kAnyMotive = 0xffffffff;   // cITSTreeTableEntry::ScaleAds
constexpr uint8_t kPassesParameters = 1 << 3; // of the script node's flags
constexpr uint32_t kFlagsOperand = 4;         // where the node has them

cITSSimSystem *SimSystem() { return static_cast<cITSSimSystem *>(GetCachedSingletonC()); }

// 0xb39160: the service, looked for until there is one. Null without.
cRZAutoRefCount<cITSTradeableRewardsService> Rewards()
{
    using Service = cTSTradeableRewardsService;
    return cRZAutoRefCount<cITSTradeableRewardsService>(
        CachedService<cITSTradeableRewardsService, ts2_rva_10faf90, Service::kServiceId, Service::kIid>());
}

} // namespace

// ---- the answer ----

int __cdecl SetScriptReturnValue(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    ContextOf(thread).answer = thread->ToBoolean(1);
    return 0;
}

int __cdecl SetCacheable(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    ContextOf(thread).cacheable = thread->ToBoolean(1);
    return 0;
}

int __cdecl SetCacheableTemps(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t top = thread->GetTop();
    uint8_t temps = 0;
    for (int32_t argument = 1; argument <= top; ++argument) {
        const auto index = static_cast<uint16_t>(thread->ToUnsigned(argument));
        if (index >= kTempCount) RaiseScriptError(thread, kErrorBadTemp);
        temps |= static_cast<uint8_t>(1 << index);
    }
    ContextOf(thread).cachedTemps = temps;
    return 0;
}

// ---- who runs the script ----

namespace {

// One of the ids the tree's frame has.
int PushFrameId(lua_State *state, uint16_t (cITSTreeStackElem::*get)())
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    cITSTreeStackElem *const frame = ContextOf(thread).frame.Get();
    // DEVIATION(ub-fix): 0x567732, 0x567772 the original asks for the running object of a script no tree runs too.
    thread->PushNumber(frame ? static_cast<int16_t>((frame->*get)()) : 0);
    return 1;
}

} // namespace

int __cdecl GetStackObjectId(lua_State *state) { return PushFrameId(state, &cITSTreeStackElem::GetStackObjectId); }
int __cdecl GetRunningObjectId(lua_State *state) { return PushFrameId(state, &cITSTreeStackElem::GetWord18); }
int __cdecl GetRunningOnObjectId(lua_State *state) { return PushFrameId(state, &cITSTreeStackElem::GetWord1a); }

// ---- trees and rewards ----

namespace {

// What a script says of the tree it runs, after the tree's name: the stack object and the arguments.
struct TreeCall {
    uint32_t stackObject = 0;
    std::array<uint16_t, 8> arguments{};
};

TreeCall TreeCallArgument(cIGZLua5Thread *thread, int32_t first, int32_t top)
{
    TreeCall call;
    if (top < first) {
        cITSTreeStackElem *const frame = ContextOf(thread).frame.Get();
        // DEVIATION(ub-fix): 0x5701b9, 0x5702c1 the original asks for the stack object of a script no tree runs too.
        if (frame) call.stackObject = static_cast<uint32_t>(static_cast<int16_t>(frame->GetStackObjectId()));
        return call;
    }
    call.stackObject = thread->ToUnsigned(first);
    const int32_t count = std::min(top - first, static_cast<int32_t>(call.arguments.size()));
    for (int32_t i = 0; i < count; ++i) call.arguments[i] = static_cast<uint16_t>(thread->ToUnsigned(first + 1 + i));
    return call;
}

int PushTreeAnswer(cIGZLua5Thread *thread, cITSObject *object, cITSBehavior *behavior, const char *name, TreeCall &call)
{
    thread->PushBoolean(object->RunTreeByName(As<ifaces::TreeOwner>(behavior), call.stackObject, name, call.arguments.data(), 0, 0, 0));
    return 1;
}

} // namespace

int __cdecl RunTree(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t top = thread->GetTop();
    const char *const name = thread->ToString(1);
    TreeCall call = TreeCallArgument(thread, 2, top);
    cITSObject *const object = ContextOf(thread).object.Get();
    // DEVIATION(ub-fix): 0x5701c8 the original runs the tree of a script no object runs too.
    if (object && !IsBeingDeleted(object)) return PushTreeAnswer(thread, object, object->GetTreeOwner(), name, call);
    thread->PushBoolean(false);
    return 1;
}

int __cdecl RunTreeWithGuid(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t top = thread->GetTop();
    cITSObjectSelector *const definition = FindRequiredDefinition(thread, thread->ToUnsigned(1));
    const char *const name = thread->ToString(2);
    TreeCall call = TreeCallArgument(thread, 3, top);
    cITSObject *const object = ContextOf(thread).object.Get();
    // DEVIATION(ub-fix): 0x570317 the original runs the tree of a script no object runs too.
    if (object) return PushTreeAnswer(thread, object, definition->GetBehavior(), name, call);
    thread->PushBoolean(false);
    return 1;
}

int __cdecl MultiplyAdValues(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t top = thread->GetTop();
    if (top < 1 || top > 2) RaiseScriptError(thread, kErrorBadArgumentCount);
    const auto factor = static_cast<float>(thread->ToNumber(1));
    const uint32_t motive = top > 1 ? static_cast<uint32_t>(static_cast<int32_t>(thread->ToNumber(2))) : kAnyMotive;
    cITSPerson *const person = RunningPerson(thread);
    if (!person) RaiseScriptError(thread, kErrorNotAPerson);
    auto *const interaction = static_cast<cITSTreeTableEntry *>(SimSystem()->GetRef120());
    if (!interaction) RaiseScriptError(thread, kErrorNoInteraction);
    interaction->ScaleAds(person, factor, motive);
    thread->PushNumber(0);
    return 1;
}

int __cdecl KissingPointsUnlock(lua_State *state)
{
    const cRZAutoRefCount<cITSTradeableRewardsService> rewards = Rewards();
    ThreadOf(state)->PushNumber(rewards ? rewards->UnlockRandomReward() : -1);
    return 1;
}

int __cdecl KissingPointsNumLeft(lua_State *state)
{
    const cRZAutoRefCount<cITSTradeableRewardsService> rewards = Rewards();
    TradeableRewardList locked;
    if (rewards) rewards->GetRewards(&locked, TradeableRewardEntry::kLocked);
    ThreadOf(state)->PushNumber(static_cast<int32_t>(locked.size()));
    return 1;
}

// ---- locals, temps and parameters ----

namespace {

void RequireLocal(cIGZLua5Thread *thread, int16_t index)
{
    if (index < 0 || index >= static_cast<int32_t>(ContextOf(thread).localCount)) RaiseScriptError(thread, kErrorBadLocal);
}

void RequireTemp(cIGZLua5Thread *thread, uint32_t index)
{
    if (static_cast<uint16_t>(index) >= kTempCount) RaiseScriptError(thread, kErrorBadTemp);
}

void RequireTreeParameter(cIGZLua5Thread *thread, cITSTreeStackElem *frame, int16_t index)
{
    if (index < 0 || index >= frame->GetArgCount()) RaiseScriptError(thread, kErrorBadTreeParameter);
}

} // namespace

int __cdecl SetLocal(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t index = ShortArgument(thread, 1);
    const uint32_t value = thread->ToUnsigned(2);
    RequireLocal(thread, index);
    if (cITSTreeStackElem *const frame = ContextOf(thread).frame.Get()) frame->SetLocal(index, value);
    return 0;
}

int __cdecl GetLocal(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t index = ShortArgument(thread, 1);
    RequireLocal(thread, index);
    cITSTreeStackElem *const frame = ContextOf(thread).frame.Get();
    thread->PushNumber(frame ? static_cast<int16_t>(frame->GetLocal(index)) : 0);
    return 1;
}

int __cdecl SetTemp(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t index = thread->ToUnsigned(1);
    const uint32_t value = thread->ToUnsigned(2);
    RequireTemp(thread, index);
    if (cITSObject *const object = ContextOf(thread).object.Get()) object->SetArgument(static_cast<uint16_t>(index), value);
    return 0;
}

int __cdecl GetTemp(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t index = thread->ToUnsigned(1);
    RequireTemp(thread, index);
    cITSObject *const object = ContextOf(thread).object.Get();
    thread->PushNumber(object ? object->GetArgument(index) : 0);
    return 1;
}

int __cdecl SetTreeParameter(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t index = ShortArgument(thread, 1);
    const uint32_t value = thread->ToUnsigned(2);
    if (cITSTreeStackElem *const frame = ContextOf(thread).frame.Get()) {
        RequireTreeParameter(thread, frame, index);
        frame->SetArg(index, value);
    }
    return 0;
}

int __cdecl GetTreeParameter(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int16_t index = ShortArgument(thread, 1);
    int16_t value = 0;
    if (cITSTreeStackElem *const frame = ContextOf(thread).frame.Get()) {
        RequireTreeParameter(thread, frame, index);
        value = static_cast<int16_t>(frame->GetArg(index));
    }
    thread->PushNumber(value);
    return 1;
}

int __cdecl GetPrimitiveParameter(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const ScriptContext &context = ContextOf(thread);
    const int16_t index = ShortArgument(thread, 1);
    const auto count = static_cast<int32_t>(context.arguments.size());
    LuaAssert(thread, index >= 0 && index < count, "Tried to access primitive parameter outside of range [0,%d]! Index %d invalid.", count,
              index);
    // DEVIATION(ub-fix): 0x574242 the original looks at the node of a script no node runs too.
    LuaAssert(thread, context.param && (context.param->mData[kFlagsOperand] & kPassesParameters),
              "Did not specify any parameters to pass in primitive!");
    thread->PushNumber(static_cast<int16_t>(context.arguments[index]));
    return 1;
}

// ---- errors ----

bool __cdecl AppendArguments(lua_State *state, cRZString &text, int32_t first)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t top = thread->GetTop();
    thread->GetGlobal("tostring");
    for (int32_t argument = first; argument <= top; ++argument) {
        if (argument > first) text += "\t";
        thread->PushValue(-1);
        thread->PushValue(argument);
        thread->Call(1, 1);
        const char *const shown = thread->ToString(-1);
        text += shown ? shown : "<unknown>";
        thread->Pop(1);
    }
    return true;
}

namespace {

void ReportErrorText(lua_State *state, int32_t firstArgument)
{
    cRZString text;
    AppendArguments(state, text, firstArgument);
    SimSystem()->SetStringD4(&text);
}

} // namespace

int __cdecl ObjectError(lua_State *state)
{
    ReportErrorText(state, 1);
    RaiseScriptError(ThreadOf(state), kErrorAssertion);
    return 0;
}

int __cdecl ObjectAssert(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    if (thread->ToBoolean(1)) return 0;
    ReportErrorText(state, 2);
    RaiseScriptError(thread, kErrorAssertion);
    return 0;
}

} // namespace nTSSimulatorLua::nCommands
