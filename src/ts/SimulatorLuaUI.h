#pragma once
#include "gz/cGZLua5Api.h"

// The library nUI of the simulator's scripts: notifications, the progress dialog and what the screen shows of the household. A script
// calls these by their names (`nUI.CloseProgressDialog()`). Each takes its arguments from the stack, in the order given here (those in
// brackets may be left out), and gives one result. RVAs are 1.18.0.187.
namespace nTSSimulatorLua::nUI {

// Shows a text, in which the tokens stand for what the running tree knows. `sim` is the definition of the one whose picture goes with
// it, or else the person a token names. Always -1.
int __cdecl ShowTextNotification(lua_State *state); // 0x572720: layout, text[, sim, object id, timeout, priority]
int __cdecl DebugTNS(lua_State *state);             // 0x560c30: does nothing in the shipped game; -1

int __cdecl InvalidateSimThumbnail(lua_State *state); // 0x56b0e0: sim's definition; whether there was a picture to drop

// The progress dialog; whether the request was taken.
int __cdecl OpenProgressDialog(lua_State *state);        // 0x56cb80: UI script[, whether the game stops meanwhile]
int __cdecl CloseProgressDialog(lua_State *state);       // 0x55f500
int __cdecl ShowProgressDialogControl(lua_State *state); // 0x572600: control, whether it shows

int __cdecl UpdateSimChooserUI(lua_State *state);      // 0x5737d0: always true
int __cdecl UpdateSkewerAndPortrait(lua_State *state); // 0x5738a0: always true

// Offers an interaction from the check tree of one, as the primitive MakeActionString does (simantics/ActionStringInteraction.h).
// False outside a check or without a selected person.
int __cdecl AddActionString(lua_State *state); // 0x55e9a0: name, four tree arguments

} // namespace nTSSimulatorLua::nUI
