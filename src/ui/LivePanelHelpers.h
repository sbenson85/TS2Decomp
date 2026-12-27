#pragma once
#include "rz/cNotificationHelp1.h"
#include "rz/cRZStopwatch.h"

#include <cstdint>

class cIGZWin;

// The small shared functions the live mode panels call.

// 0x9352b0 (cdecl): the user data of the child `id` anywhere below `window`. A button's messages go to the window its user
// data names. False without such a child.
bool __cdecl SetChildUserData(cIGZWin *window, uint32_t id, uint32_t value);

// 0x1c981d (a method of cRZStopwatch in the game): another mode, and stopped at zero.
void SetStopwatchMode(cRZStopwatch *watch, int32_t mode);

// 0x6225c9 (the constructor of cNotificationHelp1's abstract base in the game): an empty id set. Its callers are the
// constructors that go on to store cNotificationHelp1's own vtable.
nRZSTD::cNotificationHelp1 *ConstructNotificationHelp(void *memory);

// The game's calling convention for those two (src/hook/tables/cTSUIBridgeLivePanelBase.cpp): both are __thiscall.
struct LivePanelHelperAdapters {
    static void __fastcall SetStopwatchMode(cRZStopwatch *watch, void *, int32_t mode);
    static nRZSTD::cNotificationHelp1 *__fastcall ConstructNotificationHelp(void *memory);
};
