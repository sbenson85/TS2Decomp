#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cNotificationHelp1.h"
#include "ts/cTSAttractionManager.h"
#include "ui/cTSWinProcChemistryThumbnail.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cITSWinProcPanelChemistry (iid 0x4fa2cfe0): no slots of its own.
class cITSWinProcPanelChemistry : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4fa2cfe0;
};

// cTSWinProcPanelChemistry (0x38 bytes; RVAs 1.18.0.187): the live mode panel with what the selected Sim is attracted to:
// two turn-ons and a turn-off.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfd750, 25 slots)
//   +0x08 cITSWinProcUCPSubPanel (0xdfd7b8, 16 slots)
//   +0x14 cITSWinProcPanelChemistry (0xdfd7fc, 3 slots)
class cTSWinProcPanelChemistry : public cTSWinProcUCPSubPanel, public cITSWinProcPanelChemistry {
public:
    static constexpr uint32_t kSize = 0x38;
    static constexpr uint32_t kOriginalVTable = 0xdfd750;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfd7b8;
    static constexpr uint32_t kOriginalPanelVTable = 0xdfd7fc;

    static constexpr uint32_t kTurnOnCount = 2;
    static constexpr uint32_t kThumbnailCount = 3; // the turn-ons, then the turn-off

    enum Control : uint32_t {
        kFirstThumbnail = 0x1001,
        // Two frames: the first of each pair while the wants and fears are shown beside the panel, else the second
        // (slot 10).
        kWantsShownFrameA = 0xa1,
        kWantsHiddenFrameA = 0xa2,
        kWantsShownFrameB = 0xb1,
        kWantsHiddenFrameB = 0xb2,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();

    cTSWinProcPanelChemistry();                    // 0x7895ec
    ~cTSWinProcPanelChemistry() noexcept override; // 0x7896ea (deleting: 0x78975e)
    cTSWinProcPanelChemistry(const cTSWinProcPanelChemistry &) = delete;
    cTSWinProcPanelChemistry &operator=(const cTSWinProcPanelChemistry &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x789a11
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x78977d
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x789df0: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x789f76: detached

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override { ShowAttractions(); }     // slot 4 (thunk 0x789a7d)
    void UnidentifiedPanel5() override { Redraw(); }              // slot 5 (thunk 0x789c57)
    RZUnknownSlot *SetFirst(void *) override { return nullptr; }  // slot 6: nothing (folded 0x300a0)
    void SetShown(bool shown) override;                           // slot 7, 0x789c20
    bool IsShown() override;                                      // slot 8 (folded 0x77a218)
    void SetWantsShown(uint32_t look) override;                   // slot 10, 0x789bb9
    void *GetSecond() override { return mWindow.Get(); }          // slot 15 (folded 0x149cf0)

    void ShowAttractions(); // 0x7897b3: the selected Sim's
    void Redraw();          // 0x789a6d

    cRZAutoRefCount<cIGZWin> mWindow;                                       // +0x18
    nRZSTD::cNotificationHelp1 mWindowMessages;                             // +0x1c
    std::vector<cRZAutoRefCount<cTSWinProcChemistryThumbnail>> mThumbnails; // +0x28
    // +0x34: unused: set by the ctor (0x789648), read by nothing
    int32_t mUnidentified34 = -1;

private:
    // Shows `attractions` in `count` thumbnails from `first` on; a thumbnail left over shows nothing.
    void ShowInThumbnails(uint32_t first, uint32_t count, const cTSAttractionPtrVector &attractions);
};
static_assert(sizeof(cTSWinProcPanelChemistry) == cTSWinProcPanelChemistry::kSize, "size");
static_assert(offsetof(cTSWinProcPanelChemistry, mWindow) == 0x18, "layout");
static_assert(offsetof(cTSWinProcPanelChemistry, mWindowMessages) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcPanelChemistry, mThumbnails) == 0x28, "layout");
static_assert(offsetof(cTSWinProcPanelChemistry, mUnidentified34) == 0x34, "layout");

extern "C" const uint8_t cTSWinProcPanelChemistry_Constructor; // 0x7895ec
extern "C" const uint8_t cTSWinProcPanelChemistry_Destructor;  // 0x7896ea

extern "C" const OwnedVTable ts2_cTSWinProcPanelChemistry_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelChemistry_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelChemistry_panel_vftable;
inline const void *cTSWinProcPanelChemistry::OwnVTable() { return &ts2_cTSWinProcPanelChemistry_vftable; }
inline const void *cTSWinProcPanelChemistry::OwnFaceVTable() { return &ts2_cTSWinProcPanelChemistry_face_vftable; }
inline const void *cTSWinProcPanelChemistry::OwnPanelVTable() { return &ts2_cTSWinProcPanelChemistry_panel_vftable; }
