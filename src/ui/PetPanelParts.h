#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUIBridge.h"

#include <cstdint>

class cIGZWin;

// What the live mode panels for pets share: each shows the selected Sim until the game deletes it. The game has these
// inlined in each panel.
namespace pet_panel {

constexpr uint32_t kMessageTargetIid = 0x452294aa; // cIGZMessageTarget2's, by which the panels answer
constexpr uint32_t kMsgObjectDeleted = 0x82;       // a game message; data 1: its object id

cITSUIBridge *UIBridge(); // null while there is no game

// The panels' DoMessage: true for kMsgObjectDeleted while the panel can be seen, and `person` is let go of when it is the
// object that goes.
bool ForgetDeletedPerson(cIGZWin *panelWindow, void *message, cRZAutoRefCount<cITSPerson> &person);

} // namespace pet_panel
