#pragma once
#include "game/owned.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSLuaBinding.h"

// The Lua class "Window" of the UI commands: a script run by cTSUICommandManager makes instances of it with
// Window.new(...) to hide, show, close, caption and flag windows. RVAs are 1.18.0.187.
namespace nTSUICommand {

// cTSLuaWindow (0xc bytes; vtable 0xdf5a44, 8 slots): the window behind one instance.
//
// The user data of the Lua thread is the command manager's cell with the window its script message names, the current window.
class cTSLuaWindow : public nTSLua::cTSLuaObject {
public:
    static constexpr uint32_t kOriginalVTable = 0xdf5a44;
    static const void *OwnVTable();

    ~cTSLuaWindow() noexcept override; // 0x73ca62 (deleting 0x73cb10)

    // 0x73d6f0: Window.new() is the current window; new("mainWindow"), new("currentWindow") and new("parentWindow") are
    // the ones named; new(id) should be a descendant of the current window (a bug makes it the current window itself). Whatever
    // finds no window gives the current one.
    bool Init(lua_State *state) override;
    bool Shutdown(lua_State *state) override; // 0x73df93

    // The methods scripts call. On an instance without a window they do nothing.
    int GetFlag(lua_State *state);    // 0x73d1b6: getFlag(mask), a boolean (false without a window)
    int SetFlag(lua_State *state);    // 0x73df36: setFlag(mask, on)
    int Hide(lua_State *state);       // 0x73d6dc
    int Show(lua_State *state);       // 0x73df7d
    int Remove(lua_State *state);     // 0x73dd97: has the parent destroy the window
    int SetCaption(lua_State *state); // 0x73de56: setCaption(text), or "0x<any>,0x<group>,0x<instance>" for a string resource

private:
    cRZAutoRefCount<cIGZWin> mWindow; // +0x08
};
static_assert(sizeof(cTSLuaWindow) == 0xc);

// 0x73db4a: gives scripts the class.
void __cdecl RegisterWindowClass(lua_State *state);
int __cdecl NewWindow(lua_State *state); // 0x73cb4e: Window.new

} // namespace nTSUICommand

extern "C" const OwnedVTable ts2_cTSLuaWindow_vftable;
inline const void *nTSUICommand::cTSLuaWindow::OwnVTable() { return &ts2_cTSLuaWindow_vftable; }
