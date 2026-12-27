#pragma once
#include "gz/cRZAutoRefCount.h"

#include <cstdint>

class cIGZWin;
class cITSTradeableRewardsService;
namespace ifaces {
class cIGZWin;
}

// What the dialogs of the kissing points' rewards share. "Kissing points" is the game's name for the rewards that are
// unlocked by a code, and traded by telling the code to another player (cITSTradeableRewardsService).
namespace kissing_points {

constexpr uint32_t kTexts = 0x7f96c284;       // the group of their string tables
constexpr uint32_t kCentered = 0x100;         // cTSWinProcBaseUIDialog::RunModal's placement
constexpr uint32_t kCodeEdit = 1;             // the line of text of the two dialogs that ask for one

// The window's child, at any depth; null without it.
cIGZWin *FindChild(ifaces::cIGZWin *window, uint32_t id);

// The service that keeps the rewards; null without.
cRZAutoRefCount<cITSTradeableRewardsService> Rewards();

// 0x7b255d (thiscall in the game, a method of the dialog that asks for it, which is not used: hence __stdcall): shows two
// texts of the game's string tables in the toolbar's message dialog. A title of 0, 0, 0 is empty. False without a toolbar.
bool __stdcall ShowMessage(uint32_t bodyTable, uint32_t bodyEntry, uint32_t bodyGroup, uint32_t titleTable,
                           uint32_t titleEntry, uint32_t titleGroup);

} // namespace kissing_points
