#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSTradeableRewardsService.h" // TradeableRewardList
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWinProcGridThumbnail.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;

// The list of the player's rewards in the kissing points' dialog, each with the code to tell to another player. RVAs are
// 1.18.0.187.

// cTSKissingPointsCodeThumbnail (0x48 bytes; the game's vtable 0xe030d0, 30 slots): one reward: its picture, its text and
// name, its code, and a button that changes the text.
class cTSKissingPointsCodeThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kSize = 0x48;
    static constexpr uint32_t kOriginalVTable = 0xe030d0;
    static constexpr uint32_t kIID = 0xd19bb1a7;

    static constexpr uint32_t kNameText = 0x100a;
    static constexpr uint32_t kCodeText = 0x100b; // the script's caption is a format for the code
    static constexpr uint32_t kIcon = 0x55550001;
    static constexpr uint32_t kChangeButton = 0x55551112;

    static const void *OwnVTable();

    cTSKissingPointsCodeThumbnail();                    // 0x7d9792
    ~cTSKissingPointsCodeThumbnail() noexcept override; // 0x7d9845 (deleting: slot 5, 0x7d9937)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x7d9a39
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d9d8b: attached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7d9e50
    uint32_t GetItemId() override { return mIndex; }                              // slot 25, folded 0x149d00

    void SetReward(uint32_t index, cITSTradeableRewardInfo *reward); // 0x7d9ce9: and shows it
    void Update();                                                   // 0x7d9aa1: shows the reward again
    bool ChangeText();                                               // 0x7d99aa: asks the player for the text; true

    uint32_t mIndex = UINT32_MAX;                     // +0x14: in the grid
    cRZAutoRefCount<cITSTradeableRewardInfo> mReward; // +0x18
    cRZAutoRefCount<cIGZWin> mNameText;               // +0x1c
    cRZAutoRefCount<cIGZWin> mCodeText;               // +0x20
    cRZString mCodeFormat;                            // +0x24
    cRZAutoRefCount<cIGZWinBitmap> mIcon;             // +0x44

private:
    // The parts of Update.
    void ShowIcon();
    void ShowName();
    void ShowCode();
};
static_assert(sizeof(cTSKissingPointsCodeThumbnail) == cTSKissingPointsCodeThumbnail::kSize, "size");
static_assert(offsetof(cTSKissingPointsCodeThumbnail, mIndex) == 0x14, "layout");
static_assert(offsetof(cTSKissingPointsCodeThumbnail, mCodeFormat) == 0x24, "layout");
static_assert(offsetof(cTSKissingPointsCodeThumbnail, mIcon) == 0x44, "layout");

// cTSKissingPointsCodesGrid (0x170 bytes): the list.
//   +0x00 cTSWinProcGrid2 (the game's vtables 0xe02fe8, 47 slots; +0x08 0xe030a8; +0x0c 0xe030bc)
class cTSKissingPointsCodesGrid : public cTSWinProcGrid2 {
public:
    static constexpr uint32_t kSize = 0x170;
    static constexpr uint32_t kOriginalVTable = 0xe02fe8;
    static constexpr uint32_t kOriginalGridVTable = 0xe030a8;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe030bc;
    static constexpr uint32_t kIID = 0xd19badc3;

    static constexpr uint32_t kNoRewardsText = 0x55551002; // shown when the list is empty

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    explicit cTSKissingPointsCodesGrid(ifaces::cIGZWinGen *window); // 0x7d97d9: and becomes the window's procedure
    ~cTSKissingPointsCodesGrid() noexcept override;                 // 0x7d98d1 (deleting: slot 5, 0x7d9956)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7d9a63

    // cTSWinProcGrid2
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d9e1d: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7d9e7c: detached
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mRewards.size()); } // slot 25, folded 0x669e54
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x7d9d0a
    cTSWinProcGridThumbnail *CreateThumbnail() override;                          // slot 46, 0x7d9978

    // cITSWinProcGrid
    void UpdateLayout() override; // slot 3, 0x7d9c49: lists the rewards again

    cRZAutoRefCount<cITSTradeableRewardsService> mService; // +0x160
    TradeableRewardList mRewards;                          // +0x164: the unlocked ones
};
static_assert(sizeof(cTSKissingPointsCodesGrid) == cTSKissingPointsCodesGrid::kSize, "size");
static_assert(offsetof(cTSKissingPointsCodesGrid, mService) == 0x160, "layout");
static_assert(offsetof(cTSKissingPointsCodesGrid, mRewards) == 0x164, "layout");

extern "C" const uint8_t cTSKissingPointsCodeThumbnail_Constructor; // 0x7d9792
extern "C" const OwnedVTable ts2_cTSKissingPointsCodeThumbnail_vftable;
inline const void *cTSKissingPointsCodeThumbnail::OwnVTable() { return &ts2_cTSKissingPointsCodeThumbnail_vftable; }

extern "C" const uint8_t cTSKissingPointsCodesGrid_Constructor; // 0x7d97d9
extern "C" const OwnedVTable ts2_cTSKissingPointsCodesGrid_vftable;
extern "C" const OwnedVTable ts2_cTSKissingPointsCodesGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSKissingPointsCodesGrid_msgtarget_vftable;
inline const void *cTSKissingPointsCodesGrid::OwnVTable() { return &ts2_cTSKissingPointsCodesGrid_vftable; }
inline const void *cTSKissingPointsCodesGrid::OwnGridVTable() { return &ts2_cTSKissingPointsCodesGrid_grid_vftable; }
inline const void *cTSKissingPointsCodesGrid::OwnMsgTargetVTable()
{
    return &ts2_cTSKissingPointsCodesGrid_msgtarget_vftable;
}
