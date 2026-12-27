#include "ts/SimulatorLuaUI.h"

#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "gz/cGZLua5Internals.h" // ThreadOf
#include "gz/cGZMessageServer2.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSUIDialogManager.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "simantics/ActionStringInteraction.h"
#include "simantics/AutonomyHelpers.h" // SetActionStringShown
#include "ts/SimulatorLuaHelpers.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimulatorLuaScriptParser.h" // ScriptContext
#include "ui/cTSScriptedProgressDialog.h"
#include "ui/cTSUINotificationService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

using nGZLua5::ThreadOf;

namespace nTSSimulatorLua::nUI {

namespace {

enum MessageType : uint32_t {
    kSelectedPersonChanged = 0x93,          // data 1: the person's object id; data 2: by the player; data 3: the person's row
    kSelectablePersonsChanged = 0x95,
    kOpenProgressDialog = 0xb1e593e6,       // data 1: the UI script; data 2: whether the game stops meanwhile
    kCloseProgressDialog = 0xb1e593ed,
    kShowProgressDialogControl = 0xd1e593f4, // data 1: the control; data 2: whether it shows
};

constexpr double kNoNotification = -1.0;

using MessageRef = cRZAutoRefCount<cRZMessage2Standard>;

MessageRef NewMessage(MessageType type)
{
    MessageRef message(new cRZMessage2Standard);
    message->SetType(type);
    return message;
}

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

bool Post(const MessageRef &message) { return MessageServer()->MessagePost(message.Get(), false); }

cITSObjectSelector *FindDefinition(uint32_t guid) { return As<cITSObjectSelector>(TSGlobals()->GetObjectDefTable()->FindRecord(guid)); }

} // namespace

int __cdecl ShowTextNotification(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    auto *const context = static_cast<ScriptContext *>(thread->GetUserData());
    cITSUINotificationService *const service = GetCachedNotificationService();
    const int32_t count = thread->GetTop();
    const int32_t layout = thread->ToInteger(1);
    const char *const text = thread->ToString(2);
    if (text && service) {
        cRZString message(text);
        void *person = nullptr;
        if (context && context->frame)
            context->object->ExpandStringTokens(&message, 0, As<ifaces::cTSTreeStackElem>(context->frame.Get()), nullptr, &person);
        void *sim = count > 2 ? FindDefinition(thread->ToUnsigned(3)) : nullptr;
        if (!sim) sim = person;
        const uint32_t objectId = count > 3 ? thread->ToUnsigned(4) : 0;
        const uint32_t timeout = count > 4 ? thread->ToUnsigned(5) : 0;
        const uint32_t priority = count > 5 ? thread->ToUnsigned(6) : 0;
        const int16_t id = service->CreateTextNotification(layout, &message, sim, objectId);
        if (id != -1) {
            service->SetNotificationTimeout(id, timeout);
            service->SetNotificationPriority(id, priority);
        }
    }
    thread->PushNumber(kNoNotification);
    return 1;
}

int __cdecl DebugTNS(lua_State *state)
{
    ThreadOf(state)->PushNumber(kNoNotification);
    return 1;
}

int __cdecl InvalidateSimThumbnail(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const uint32_t guid = thread->ToUnsigned(1);
    cITSObjectSelector *const sim = FindDefinition(guid);
    thread->PushBoolean(sim && sim->IsPlacementFlagSet() &&
                        static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3())->RemoveSimThumbnail(guid));
    return 1;
}

int __cdecl OpenProgressDialog(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t script = thread->ToInteger(1);
    const bool pause = thread->GetTop() >= 2 && thread->ToBoolean(2);
    const MessageRef message = NewMessage(kOpenProgressDialog);
    message->SetData1(script);
    message->SetData2(pause);
    thread->PushBoolean(Post(message));
    return 1;
}

int __cdecl CloseProgressDialog(lua_State *state)
{
    ThreadOf(state)->PushBoolean(Post(NewMessage(kCloseProgressDialog)));
    return 1;
}

int __cdecl ShowProgressDialogControl(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const int32_t control = thread->ToInteger(1);
    const bool show = thread->ToBoolean(2);
    ifaces::cITSUIDialogManager *const manager = GetCachedDialogManager();
    auto *const dialog = manager ? As<cITSScriptedProgressDialog>(manager->GetScriptedProgressDialog()) : nullptr;
    bool done;
    if (dialog) {
        done = dialog->SetChildProperty(control, show);
    } else { // it may have been asked for and not be there yet
        const MessageRef message = NewMessage(kShowProgressDialogControl);
        message->SetData1(control);
        message->SetData2(show);
        done = Post(message);
    }
    thread->PushBoolean(done);
    return 1;
}

int __cdecl UpdateSimChooserUI(lua_State *state)
{
    if (cIGZMessageServer2 *const server = MessageServer()) server->MessageSend(NewMessage(kSelectablePersonsChanged).Get());
    ThreadOf(state)->PushBoolean(true);
    return 1;
}

int __cdecl UpdateSkewerAndPortrait(lua_State *state)
{
    if (cIGZMessageServer2 *const server = MessageServer()) {
        const MessageRef message = NewMessage(kSelectedPersonChanged);
        auto *const person = As<cITSPerson>(ObjectTable()->GetSelectedPerson());
        message->SetData1(person ? static_cast<int16_t>(person->GetSimObject()->GetObjectId()) : 0);
        message->SetData2(true);
        message->SetData3(person ? static_cast<int16_t>(person->GetSimRow()) : 0);
        server->MessageSend(message.Get());
    }
    ThreadOf(state)->PushBoolean(true);
    return 1;
}

int __cdecl AddActionString(lua_State *state)
{
    cIGZLua5Thread *const thread = ThreadOf(state);
    const char *const name = thread->ToString(1);
    uint16_t arguments[4];
    for (int32_t i = 0; i < 4; ++i) arguments[i] = static_cast<uint16_t>(thread->ToInteger(2 + i));
    auto *const person = CheckRunning() ? ObjectTable()->GetSelectedPerson() : nullptr;
    if (person) {
        AddActionStringInteraction(name, arguments, person, false, false);
        SetActionStringShown(1);
    }
    thread->PushBoolean(person != nullptr);
    return 1;
}

} // namespace nTSSimulatorLua::nUI
