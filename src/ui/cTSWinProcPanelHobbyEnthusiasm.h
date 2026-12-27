#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cNotificationHelp1.h"
#include "rz/cRZString.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSWinProcGrid.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSWinProcEnthusiasmThumbnail;

// cITSWinProcPanelHobbyEnthusiasm: no slots of its own. It answers to the id of cITSWinProcPanelInterests, which the game
// made it from.
class cITSWinProcPanelHobbyEnthusiasm : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2c4484bf;
};

// cTSWinProcPanelHobbyEnthusiasm (0x18c bytes; RVAs 1.18.0.187): the live mode panel with the selected Sim's enthusiasm for
// the ten hobbies, a grid of cTSWinProcEnthusiasmThumbnail.
//   +0x000 cRZWinProc4 (the game's vtable 0xdfd8b4, 46 slots)
//   +0x008 cITSWinProcGrid (0xdfd970, 4 slots)
//   +0x00c cIGZMessageTarget (0xdfd984, 4 slots)
//   +0x160 cITSWinProcUCPSubPanel (0xdfd998, 16 slots)
//   +0x164 cITSWinProcPanelHobbyEnthusiasm (0xdfd9dc, 3 slots)
// The bodies marked as folded are the game's for other panels made of a grid too, and are never hooked.
class cTSWinProcPanelHobbyEnthusiasm : public cTSWinProcGrid,
                                       public cITSWinProcUCPSubPanel,
                                       public cITSWinProcPanelHobbyEnthusiasm {
public:
    static constexpr uint32_t kSize = 0x18c;
    static constexpr uint32_t kOriginalVTable = 0xdfd8b4;
    static constexpr uint32_t kOriginalGridVTable = 0xdfd970;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdfd984;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfd998;
    static constexpr uint32_t kOriginalPanelVTable = 0xdfd9dc;

    static constexpr uint32_t kCellScript = 0x0bb40013;
    static constexpr uint32_t kHobbyCount = 10;

    enum Control : uint32_t { // two frames: the first of each pair while the wants are shown beside it (slot 10)
        kWantsShownFrameA = 0xa1,
        kWantsHiddenFrameA = 0xa2,
        kWantsShownFrameB = 0xb1,
        kWantsHiddenFrameB = 0xb2,
    };

    struct Hobby {
        uint32_t mPersonData = 0; // where a person's data has the enthusiasm
        cRZString mName;
        cRZString mDescription; // the thumbnail is given it but does not show it
    };
    static_assert(sizeof(Hobby) == 0x44, "layout");

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();

    explicit cTSWinProcPanelHobbyEnthusiasm(bool forHumans); // 0x78a0b7
    ~cTSWinProcPanelHobbyEnthusiasm() noexcept override;     // 0x78a263 (deleting: 0x78a340)
    cTSWinProcPanelHobbyEnthusiasm(const cTSWinProcPanelHobbyEnthusiasm &) = delete;
    cTSWinProcPanelHobbyEnthusiasm &operator=(const cTSWinProcPanelHobbyEnthusiasm &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // folded 0x661fd3
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x78a470
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x78bab2: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x78bc1b: detached

    // cTSWinProcGrid
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mHobbies.size()); } // slot 25 (folded 0x661eff)
    bool PopulateCell(GridCell *cell, uint32_t index) override;                         // slot 27 (folded 0x66235f)
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;                  // slot 28, 0x78a362
    void HideCell(GridCell *cell) override;                                             // slot 35 (folded 0x661f12)
    void OnSizeChanged() override;                                                      // slot 41 (folded 0x6627f0)

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel3() override {}
    void UnidentifiedPanel4() override { cTSWinProcPanelHobbyEnthusiasm::UpdateLayout(); } // slot 4 (folded 0x660a04)
    void UnidentifiedPanel5() override { cTSWinProcPanelHobbyEnthusiasm::UpdateLayout(); } // slot 5 (the same)
    RZUnknownSlot *SetFirst(void *object) override;                                        // slot 6: who hears of a new size
    void SetShown(bool shown) override;                                                    // slot 7 (folded 0x662417)
    bool IsShown() override;                                                               // slot 8 (folded 0x661f79)
    void UnidentifiedPanel9(uint32_t) override {}
    void SetWantsShown(uint32_t look) override;       // slot 10 (folded 0x662264)
    uint32_t UnidentifiedPanel11(uint32_t) override { return 0; }
    void UnidentifiedPanel12(uint32_t) override {}
    void UnidentifiedPanel13(cITSPerson *) override {}
    RZUnknownSlot *SetSecond(void *window) override; // slot 14: the grid's window
    void *GetSecond() override { return mWindow.Get(); }

    void ListHobbies();  // 0x78b277
    void RefreshCells(); // 0x78b19e: the enthusiasm for the hobbies that are on the page

    cRZAutoRefCount<ifaces::cIGZWin> mSizeListener; // +0x168: told when the panel's size changes
    std::vector<Hobby> mHobbies;                    // +0x16c
    nRZSTD::cNotificationHelp1 mWindowMessages;     // +0x178
    cRZAutoRefCount<cITSUIBridge> mBridge;          // +0x184
    bool mForHumans;                                // +0x188: as in cTSWinProcPanelInterests; nothing reads it here

private:
    // The thumbnail in a cell; null for a cell without one.
    static cRZAutoRefCount<cITSWinProcEnthusiasmThumbnail> ThumbnailOf(const GridCell &cell);
};
static_assert(sizeof(cTSWinProcPanelHobbyEnthusiasm) == cTSWinProcPanelHobbyEnthusiasm::kSize, "size");
static_assert(offsetof(cTSWinProcPanelHobbyEnthusiasm, mSizeListener) == 0x168, "layout");
static_assert(offsetof(cTSWinProcPanelHobbyEnthusiasm, mHobbies) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcPanelHobbyEnthusiasm, mWindowMessages) == 0x178, "layout");
static_assert(offsetof(cTSWinProcPanelHobbyEnthusiasm, mBridge) == 0x184, "layout");
static_assert(offsetof(cTSWinProcPanelHobbyEnthusiasm, mForHumans) == 0x188, "layout");

extern "C" const uint8_t cTSWinProcPanelHobbyEnthusiasm_Constructor; // 0x78a0b7
extern "C" const uint8_t cTSWinProcPanelHobbyEnthusiasm_Destructor;  // 0x78a263

extern "C" const OwnedVTable ts2_cTSWinProcPanelHobbyEnthusiasm_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelHobbyEnthusiasm_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelHobbyEnthusiasm_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelHobbyEnthusiasm_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelHobbyEnthusiasm_panel_vftable;
inline const void *cTSWinProcPanelHobbyEnthusiasm::OwnVTable() { return &ts2_cTSWinProcPanelHobbyEnthusiasm_vftable; }
inline const void *cTSWinProcPanelHobbyEnthusiasm::OwnGridVTable()
{
    return &ts2_cTSWinProcPanelHobbyEnthusiasm_grid_vftable;
}
inline const void *cTSWinProcPanelHobbyEnthusiasm::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcPanelHobbyEnthusiasm_msgtarget_vftable;
}
inline const void *cTSWinProcPanelHobbyEnthusiasm::OwnFaceVTable()
{
    return &ts2_cTSWinProcPanelHobbyEnthusiasm_face_vftable;
}
inline const void *cTSWinProcPanelHobbyEnthusiasm::OwnPanelVTable()
{
    return &ts2_cTSWinProcPanelHobbyEnthusiasm_panel_vftable;
}
