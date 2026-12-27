// cTSLuaWindow, the Lua class "Window" of the UI commands (src/ui/cTSLuaWindow.h). Built /O1 as the game's.
#include "ui/cTSLuaWindow.h"

#include "game/vtable.h"
#include "gz/cGZLua5Internals.h"
#include "gz/cIGZLua5Thread.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/cRZString.h"
#include "ts/cTSString.h"

#include <cstdio>

#pragma comment(linker, "/alternatename:_ts2_cTSLuaWindow_vftable=??_7cTSLuaWindow@nTSUICommand@@6B@")

namespace nTSUICommand {

namespace {

constexpr char kClassName[] = "Window";

cIGZWin *MainWindow()
{
    ServiceQueryHolder windows{};
    windows.QueryWithIdsA();
    void *const window = static_cast<ifaces::cIGZWinMgr *>(windows.mObject)->GetMainWindow();
    windows.ReleaseObject();
    return As<cIGZWin>(window);
}

template <int (cTSLuaWindow::*Method)(lua_State *)> int __fastcall CallMethod(nTSLua::cTSLuaObject *object, void *, lua_State *state)
{
    return (static_cast<cTSLuaWindow *>(object)->*Method)(state);
}

template <int (cTSLuaWindow::*Method)(lua_State *)> nTSLua::ClassMember MethodEntry(const char *name)
{
    return {name, reinterpret_cast<nTSLua::ObjectMethod>(&CallMethod<Method>)};
}

} // namespace

cTSLuaWindow::~cTSLuaWindow() noexcept {}

bool cTSLuaWindow::Init(lua_State *state)
{
    cIGZLua5Thread *const thread = nGZLua5::ThreadOf(state);
    const auto &current = *static_cast<const cRZAutoRefCount<cIGZWin> *>(thread->GetUserData());
    if (thread->GetTop() == 0) {
        mWindow = current;
    } else if (thread->IsString(1)) {
        // ORIGINAL-BUG: to Lua a number is a string too, so Window.new(id) ends here, as a name nobody has.
        const cRZString name(thread->ToString(1));
        if (name.IsEqual("mainWindow", true)) mWindow = MainWindow();
        else if (name.IsEqual("currentWindow", true)) mWindow = current;
        else if (name.IsEqual("parentWindow", true)) mWindow = As<cIGZWin>(current->GetParent());
    } else if (thread->IsNumber(1)) {
        mWindow = As<cIGZWin>(current->GetChildWindowFromIDRecursive(thread->ToInteger(1)));
    }
    if (!mWindow) mWindow = current;
    return true;
}

bool cTSLuaWindow::Shutdown(lua_State *)
{
    mWindow = nullptr;
    return true;
}

int cTSLuaWindow::GetFlag(lua_State *state)
{
    cIGZLua5Thread *const thread = nGZLua5::ThreadOf(state);
    const uint32_t mask = thread->ToInteger(1);
    thread->PushBoolean(mWindow && mWindow->IsFlagSet(mask));
    return 1;
}

int cTSLuaWindow::SetFlag(lua_State *state)
{
    cIGZLua5Thread *const thread = nGZLua5::ThreadOf(state);
    const uint32_t mask = thread->ToInteger(1);
    const bool on = thread->ToBoolean(2);
    if (mWindow) mWindow->SetFlag(mask, on);
    return 0;
}

int cTSLuaWindow::Hide(lua_State *)
{
    if (mWindow) mWindow->Hide();
    return 0;
}

int cTSLuaWindow::Show(lua_State *)
{
    if (mWindow) mWindow->SetVisible(true);
    return 0;
}

int cTSLuaWindow::Remove(lua_State *)
{
    if (!mWindow) return 0;
    if (auto *const parent = As<cIGZWin>(mWindow->GetParent())) parent->DestroyWindow(As<ifaces::cIGZWin>(mWindow.Get()));
    return 0;
}

int cTSLuaWindow::SetCaption(lua_State *state)
{
    if (!mWindow) return 0;
    const cRZString text(nGZLua5::ThreadOf(state)->ToString(1));
    uint32_t type = 0, group = 0, instance = 0; // a resource key; only string resources are read, whatever its type says
    std::sscanf(text.ToChar(), "0x%x,0x%x,0x%x", &type, &group, &instance);
    if (type && group && instance) {
        cTSString resource;
        resource.Construct(uint16_t(instance >> 16), uint16_t(instance), group, cTSString::kStringTableType);
        mWindow->SetCaption(resource.AsInterface());
    } else {
        mWindow->SetCaption(&text);
    }
    return 0;
}

int __cdecl NewWindow(lua_State *state) { return nTSLua::PushNewObject(new cTSLuaWindow, kClassName, state); }

void __cdecl RegisterWindowClass(lua_State *state)
{
    static const nTSLua::ClassMember kMembers[] = {
        MethodEntry<&cTSLuaWindow::GetFlag>("getFlag"),
        MethodEntry<&cTSLuaWindow::SetFlag>("setFlag"),
        MethodEntry<&cTSLuaWindow::Hide>("hide"),
        MethodEntry<&cTSLuaWindow::Show>("show"),
        MethodEntry<&cTSLuaWindow::Remove>("remove"),
        MethodEntry<&cTSLuaWindow::SetCaption>("setCaption"),
    };
    nTSLua::RegisterLuaClass(state, &NewWindow, kClassName, kMembers);
}

} // namespace nTSUICommand
