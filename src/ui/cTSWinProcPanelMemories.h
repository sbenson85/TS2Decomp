#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cNotificationHelp1.h"
#include "ts/cTSMemoryInstance.h"
#include "ui/cTSWinProcGrid.h"
#include "ui/cTSWinProcMemoryDescription.h"
#include "ui/cTSWinProcUCPSubPanel.h"
#include "ui/cTSWinProcVacationCollection.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSWinProcMemoryThumbnail;

// cITSWinProcPanelMemories (iid 0x0c703ab5): no slots of its own.
class cITSWinProcPanelMemories : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0c703ab5;
};

// cTSWinProcPanelMemories (0x18c bytes; RVAs 1.18.0.187): the live mode panel with the selected Sim's or pet's memories, a
// grid of cTSWinProcMemoryThumbnail. A click on one shows its description in a callout; a button opens the collection of
// vacation mementos.
//   +0x000 cRZWinProc4 (the game's vtable 0xdfd448, 46 slots)
//   +0x008 cITSWinProcGrid (0xdfd504, 4 slots)
//   +0x00c cIGZMessageTarget (0xdfd518, 4 slots)
//   +0x160 cITSWinProcUCPSubPanel (0xdfd52c, 16 slots)
//   +0x164 cITSWinProcPanelMemories (0xdfd570, 3 slots)
// The bodies marked as folded are the game's for other panels made of a grid too, and are never hooked.
class cTSWinProcPanelMemories : public cTSWinProcGrid, public cITSWinProcUCPSubPanel, public cITSWinProcPanelMemories {
public:
    static constexpr uint32_t kSize = 0x18c;
    static constexpr uint32_t kOriginalVTable = 0xdfd448;
    static constexpr uint32_t kOriginalGridVTable = 0xdfd504;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdfd518;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfd52c;
    static constexpr uint32_t kOriginalPanelVTable = 0xdfd570;

    static constexpr uint32_t kCellScript = 0x4906500a;
    static constexpr uint32_t kNoMemory = 0xffffffff;

    enum Control : uint32_t {
        kMementosButton = 0x100d,
        // Two frames: the first of each pair while the wants and fears are shown beside the panel, else the second
        // (slot 10).
        kWantsShownFrameA = 0xa1,
        kWantsHiddenFrameA = 0xa2,
        kWantsShownFrameB = 0xb1,
        kWantsHiddenFrameB = 0xb2,
    };

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();

    cTSWinProcPanelMemories();                    // 0x788126
    ~cTSWinProcPanelMemories() noexcept override; // 0x7882bf (deleting: 0x788374)
    cTSWinProcPanelMemories(const cTSWinProcPanelMemories &) = delete;
    cTSWinProcPanelMemories &operator=(const cTSWinProcPanelMemories &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x788d8e
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7884a4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7893a6: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x78955e: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x789476

    // cTSWinProcGrid
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mMemories.size()); } // slot 25 (folded 0x77f9e3)
    bool PopulateCell(GridCell *cell, uint32_t index) override;                          // slot 27, 0x788fe5
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;                   // slot 28, 0x788396
    void HideCell(GridCell *cell) override;                                              // slot 35, 0x78856d

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel3() override {}
    void UnidentifiedPanel4() override; // slot 4, 0x788e06: shows the memories of the Sim that is selected now
    void UnidentifiedPanel5() override { cTSWinProcPanelMemories::UpdateLayout(); } // slot 5 (folded 0x660a04)
    RZUnknownSlot *SetFirst(void *) override { return nullptr; }                    // slot 6: nothing
    void SetShown(bool shown) override;                                             // slot 7 (folded 0x662417)
    bool IsShown() override;                                                        // slot 8 (folded 0x661f79)
    void UnidentifiedPanel9(uint32_t) override {}
    void SetWantsShown(uint32_t look) override;       // slot 10 (folded 0x662264)
    uint32_t UnidentifiedPanel11(uint32_t) override { return 0; }
    void UnidentifiedPanel12(uint32_t) override {}
    void UnidentifiedPanel13(cITSPerson *) override {}
    RZUnknownSlot *SetSecond(void *window) override; // slot 14: the grid's window
    void *GetSecond() override { return mWindow.Get(); }

    void ListMemories();                      // 0x7885d4: the selected Sim's, and the cells for them
    void ShowDescription(uint32_t index);     // 0x78909b: the callout for a memory of the list
    void HideDescription();                   // 0x7884e0: and no memory is selected

    nRZSTD::cNotificationHelp1 mWindowMessages;                      // +0x168
    std::vector<cRZAutoRefCount<cITSMemoryInstance>> mMemories;      // +0x174
    uint32_t mSelected = kNoMemory;                                  // +0x180: the memory the callout is about
    cRZAutoRefCount<cITSWinProcMemoryDescription> mDescription;      // +0x184: made when first shown
    cRZAutoRefCount<cTSWinProcVacationCollection> mMementos;         // +0x188: made anew each time it is opened

private:
    // The thumbnail in a cell that is shown; null for a cell without one.
    static cRZAutoRefCount<cITSWinProcMemoryThumbnail> ThumbnailOf(const GridCell &cell);
    bool EnsureDescription();
    void PlaceDescription();
};
static_assert(sizeof(cTSWinProcPanelMemories) == cTSWinProcPanelMemories::kSize, "size");
static_assert(offsetof(cTSWinProcPanelMemories, mWindowMessages) == 0x168, "layout");
static_assert(offsetof(cTSWinProcPanelMemories, mMemories) == 0x174, "layout");
static_assert(offsetof(cTSWinProcPanelMemories, mSelected) == 0x180, "layout");
static_assert(offsetof(cTSWinProcPanelMemories, mDescription) == 0x184, "layout");
static_assert(offsetof(cTSWinProcPanelMemories, mMementos) == 0x188, "layout");

extern "C" const uint8_t cTSWinProcPanelMemories_Constructor; // 0x788126
extern "C" const uint8_t cTSWinProcPanelMemories_Destructor;  // 0x7882bf

extern "C" const OwnedVTable ts2_cTSWinProcPanelMemories_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelMemories_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelMemories_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelMemories_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelMemories_panel_vftable;
inline const void *cTSWinProcPanelMemories::OwnVTable() { return &ts2_cTSWinProcPanelMemories_vftable; }
inline const void *cTSWinProcPanelMemories::OwnGridVTable() { return &ts2_cTSWinProcPanelMemories_grid_vftable; }
inline const void *cTSWinProcPanelMemories::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcPanelMemories_msgtarget_vftable;
}
inline const void *cTSWinProcPanelMemories::OwnFaceVTable() { return &ts2_cTSWinProcPanelMemories_face_vftable; }
inline const void *cTSWinProcPanelMemories::OwnPanelVTable() { return &ts2_cTSWinProcPanelMemories_panel_vftable; }
