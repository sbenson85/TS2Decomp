#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cNotificationHelp1.h"
#include "rz/cRZString.h"
#include "ui/cTSWinProcGrid.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSWinProcInterestThumbnail;

// cITSWinProcPanelInterests (iid 0x2c4484bf): no slots of its own.
class cITSWinProcPanelInterests : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2c4484bf;
};

// cTSWinProcPanelInterests (0x188 bytes; RVAs 1.18.0.187): the live mode panel with the selected Sim's interests, or a
// pet's, a grid of cTSWinProcInterestThumbnail.
//   +0x000 cRZWinProc4 (the game's vtable 0xde64f0, 46 slots)
//   +0x008 cITSWinProcGrid (0xde65ac, 4 slots)
//   +0x00c cIGZMessageTarget (0xde65c0, 4 slots)
//   +0x160 cITSWinProcUCPSubPanel (0xde65d4, 16 slots)
//   +0x164 cITSWinProcPanelInterests (0xde6618, 3 slots)
// The bodies marked as folded are the game's for other panels made of a grid too, and are never hooked.
class cTSWinProcPanelInterests : public cTSWinProcGrid, public cITSWinProcUCPSubPanel, public cITSWinProcPanelInterests {
public:
    static constexpr uint32_t kSize = 0x188;
    static constexpr uint32_t kClassId = 0x0c4484b2;
    static constexpr uint32_t kOriginalVTable = 0xde64f0;
    static constexpr uint32_t kOriginalGridVTable = 0xde65ac;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde65c0;
    static constexpr uint32_t kOriginalFaceVTable = 0xde65d4;
    static constexpr uint32_t kOriginalPanelVTable = 0xde6618;

    static constexpr uint32_t kCellScript = 0x4906500e;

    enum Control : uint32_t { // two frames: the first of each pair while the wants are shown beside it (slot 10)
        kWantsShownFrameA = 0xa1,
        kWantsHiddenFrameA = 0xa2,
        kWantsShownFrameB = 0xb1,
        kWantsHiddenFrameB = 0xb2,
    };

    struct Interest {
        uint32_t mPersonData = 0; // where a person's data keeps it
        cRZString mName;
        cRZString mDescription;
    };
    static_assert(sizeof(Interest) == 0x44, "layout");

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();

    static cITSWinProcPanelInterests *__cdecl Create(); // 0x661eb4: the +0x164 face of a new panel for humans

    explicit cTSWinProcPanelInterests(bool forHumans); // 0x661a9d; false: for pets
    ~cTSWinProcPanelInterests() noexcept override;     // 0x661c88 (deleting: 0x661d4e)
    cTSWinProcPanelInterests(const cTSWinProcPanelInterests &) = delete;
    cTSWinProcPanelInterests &operator=(const cTSWinProcPanelInterests &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // folded 0x661fd3
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x661e7e
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6626f3: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x6627b1: detached

    // cTSWinProcGrid
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mInterests.size()); } // slot 25 (folded 0x661eff)
    bool PopulateCell(GridCell *cell, uint32_t index) override;                           // slot 27 (folded 0x66235f)
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;                    // slot 28, 0x661d70
    void HideCell(GridCell *cell) override;                                               // slot 35 (folded 0x661f12)
    void OnSizeChanged() override;                                                        // slot 41 (folded 0x6627f0)

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel3() override {}
    void UnidentifiedPanel4() override { cTSWinProcPanelInterests::UpdateLayout(); } // slot 4 (folded 0x660a04)
    void UnidentifiedPanel5() override { cTSWinProcPanelInterests::UpdateLayout(); } // slot 5 (the same)
    RZUnknownSlot *SetFirst(void *object) override;                                  // slot 6: who hears of a new size
    void SetShown(bool shown) override;                                              // slot 7 (folded 0x662417)
    bool IsShown() override;                                                         // slot 8 (folded 0x661f79)
    void UnidentifiedPanel9(uint32_t) override {}
    void SetWantsShown(uint32_t look) override;       // slot 10 (folded 0x662264)
    uint32_t UnidentifiedPanel11(uint32_t) override { return 0; }
    void UnidentifiedPanel12(uint32_t) override {}
    void UnidentifiedPanel13(cITSPerson *) override {}
    RZUnknownSlot *SetSecond(void *window) override; // slot 14: the grid's window
    void *GetSecond() override { return mWindow.Get(); }

    void ListInterests(); // 0x66213b
    void RefreshCells();  // 0x6620ce: the values of the interests that are on the page

    cRZAutoRefCount<ifaces::cIGZWin> mSizeListener; // +0x168: told when the panel's size changes
    std::vector<Interest> mInterests;               // +0x16c
    nRZSTD::cNotificationHelp1 mWindowMessages;     // +0x178
    bool mForHumans;                                // +0x184

private:
    // The thumbnail in a cell that is shown; null for a cell without one.
    static cRZAutoRefCount<cITSWinProcInterestThumbnail> ThumbnailOf(const GridCell &cell);
};
static_assert(sizeof(cTSWinProcPanelInterests) == cTSWinProcPanelInterests::kSize, "size");
static_assert(offsetof(cTSWinProcPanelInterests, mSizeListener) == 0x168, "layout");
static_assert(offsetof(cTSWinProcPanelInterests, mInterests) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcPanelInterests, mWindowMessages) == 0x178, "layout");
static_assert(offsetof(cTSWinProcPanelInterests, mForHumans) == 0x184, "layout");

extern "C" const uint8_t cTSWinProcPanelInterests_Constructor; // 0x661a9d
extern "C" const uint8_t cTSWinProcPanelInterests_Destructor;  // 0x661c88

extern "C" const OwnedVTable ts2_cTSWinProcPanelInterests_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelInterests_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelInterests_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelInterests_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelInterests_panel_vftable;
inline const void *cTSWinProcPanelInterests::OwnVTable() { return &ts2_cTSWinProcPanelInterests_vftable; }
inline const void *cTSWinProcPanelInterests::OwnGridVTable() { return &ts2_cTSWinProcPanelInterests_grid_vftable; }
inline const void *cTSWinProcPanelInterests::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcPanelInterests_msgtarget_vftable;
}
inline const void *cTSWinProcPanelInterests::OwnFaceVTable() { return &ts2_cTSWinProcPanelInterests_face_vftable; }
inline const void *cTSWinProcPanelInterests::OwnPanelVTable() { return &ts2_cTSWinProcPanelInterests_panel_vftable; }
