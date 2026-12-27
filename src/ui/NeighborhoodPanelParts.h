#pragma once
// What the neighbourhood view's panel (cTSWinProcNeighborhoodUCP) and its pages share.
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZWinProc.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters2.h" // GetCachedSingletonB
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbar.h"

#include <cstdint>

namespace nhood_panel {

// The commands (WindowMessage::param1) the panel's buttons send; param2 is the button's id.
constexpr int32_t kCommandButtonClick = 0x287259f6;
constexpr int32_t kCommandButtonToggled = 0x287259f7;
constexpr int32_t kCommandButtonHeld = 0x287259f8; // param3 whether it is down now

// A user tool was picked, or wants to be: data 1 its class.
constexpr uint32_t kMsgPickTool = 0xac4dffc4;

// The tool the neighbourhood view has while no other was picked: it moves families into lots (its argument is the family's
// id), and without one selects lots. cTSUserToolNeighborhoodMoveIn, only partly written yet.
constexpr uint32_t kMoveInTool = 0x89628273;

inline cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

// The button, the window anywhere below `window`; nothing happens without one.
inline void SetButtonOn(ifaces::cIGZWin *window, uint32_t button, bool on) { FindChildAndSetEnabled(window, button, on); }
inline void EnableChild(ifaces::cIGZWin *window, uint32_t child, bool enabled) { SetWindowEnabled(window, child, enabled); }
inline void ShowChild(ifaces::cIGZWin *window, uint32_t child, bool shown)
{
    SetChildFlagNotify(window, child, shown, false);
}

// Makes `object` the window's procedure, when it is one.
inline void GiveWinProc(cIGZWinGen *window, cIGZUnknown *object)
{
    cRZAutoRefCount<cIGZWinProc> procedure;
    object->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid());
    if (procedure) window->SetWinProc(procedure.Get());
}

} // namespace nhood_panel
