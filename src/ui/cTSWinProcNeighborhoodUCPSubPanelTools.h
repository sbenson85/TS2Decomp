#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcLotCatalog.h"
#include "ui/cTSWinProcNeighborhoodSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcNeighborhoodUCPSubPanelTools (iid 0x0c8ffd4e): nothing but cIGZUnknown's slots.
class cITSWinProcNeighborhoodUCPSubPanelTools : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0c8ffd4e;
};

// cTSWinProcNeighborhoodUCPSubPanelTools (0x2c bytes; class id 0x0c8ffd4a; RVAs 1.18.0.187): the page of the lots: the tools
// that move a lot, bulldoze it and put it into the catalogue, and beside them one of four parts: the catalogue's lots, the
// sizes of new empty lots and of new beach lots, and the catalogue's permanent lots.
//   +0x00 cTSWinProcNeighborhoodSubPanel (the game's vtables 0xddb1dc, 26 slots; +0x08 0xddb248)
//   +0x10 cITSWinProcNeighborhoodUCPSubPanelTools (0xddb26c, 3 slots)
//   +0x14 cIGZMessageTarget2 (0xddb27c, 4 slots)
class cTSWinProcNeighborhoodUCPSubPanelTools : public cTSWinProcNeighborhoodSubPanel,
                                               public cITSWinProcNeighborhoodUCPSubPanelTools,
                                               public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kClassId = 0x0c8ffd4a;
    static constexpr uint32_t kOriginalVTable = 0xddb1dc;
    static constexpr uint32_t kOriginalPanelVTable = 0xddb248;
    static constexpr uint32_t kOriginalFaceVTable = 0xddb26c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xddb27c;

    using List = cITSWinProcLotCatalog::List;

    // The messages it listens to, with nhood_panel::kMsgPickTool.
    static constexpr uint32_t kMsgLotCatalogChanged = 0xec06fdd1;
    static constexpr uint32_t kMsgNewLotToolDone = 0x2d790fbd; // cTSUserToolPlaceNewLot stopped

    enum Part : uint32_t {
        kLots = 0,
        kNewLots = 1,
        kNewBeachLots = 2,
        kPermanentLots = 3,
    };

    enum Control : uint32_t {
        kMoveLotButton = 0xa000,
        kBulldozeButton = 0xb000,
        kLotToCatalogButton = 0xe000,

        // For each part (kNewLots and kNewBeachLots share theirs): its button, its controls and its window.
        kLotsButton = 0xc100,
        kLotsControls = 0xc200,
        kLotsWindow = 0xc000,
        kNewLotsButton = 0xd100,
        kNewLotsControls = 0xd200,
        kNewLotsWindow = 0xd000,
        kPermanentLotsButton = 0xf100,
        kPermanentLotsControls = 0xf200,
        kPermanentLotsWindow = 0xf000,

        kGridWindow = 0xc300, // in kLotsWindow and in kPermanentLotsWindow: takes the grid

        kOccupiedLotsButton = 0xc400, // which lots kLots lists
        kEmptyLotsButton = 0xc500,
        kAllLotsButton = 0xc600,

        kPlainSizesButton = 0xd600, // kNewLots and kNewBeachLots, and the sizes each shows
        kPlainSizes = 0xd400,
        kBeachSizesButton = 0xd700,
        kBeachSizes = 0xd500,
        kFirstSizeButton = 0xd001, // one for each preset of cTSUserToolPlaceNewLot
        kSizeButtonsEnd = 0xd015,
    };

    static const void *OwnVTable();
    static const void *OwnPanelVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcNeighborhoodUCPSubPanelTools();                    // 0x5d9201
    ~cTSWinProcNeighborhoodUCPSubPanelTools() noexcept override; // 0x5d940b (deleting: 0x5d94e5)

    static cITSWinProcNeighborhoodUCPSubPanelTools *__cdecl Create(); // 0x5da101: the class factory; not counted

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5da60d
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x5db5cc: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x5dbd68: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x5dbc8c

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x5dba7e

    // cITSWinProcNeighborhoodSubPanel
    void Refresh() override; // slot 3, 0x5da82e: which lots there are, and the part shown again

    // cIGZMessageTarget2 (+0x14)
    bool DoMessage(void *message) override; // slot 3, 0x5d9f91

    void ShowPart(Part part);                                   // 0x5dad95
    void ShowList(List list);                                   // 0x5dab25
    void FitWidth();                                            // 0x5da9cf: the page's width, to the part shown
    void SelectTool(uint32_t toolClass, cIGZUnknown *argument); // 0x5daaac: and its button

    // DEVIATION(init): the original's constructor (0x5d9201) leaves these two unset; OnGenMessage5 sets them.
    Part mPart = kLots;                                       // +0x18
    List mList = cITSWinProcLotCatalog::kAllLots;             // +0x1c
    cRZAutoRefCount<cITSWinProcLotCatalog> mShownCatalog;     // +0x20: one of the next two
    cRZAutoRefCount<cITSWinProcLotCatalog> mCatalog;          // +0x24: the grid in kLotsWindow
    cRZAutoRefCount<cITSWinProcLotCatalog> mPermanentCatalog; // +0x28: the grid in kPermanentLotsWindow

private:
    void CheckToolButton(uint32_t toolClass);
    void CheckSizeButton(uint32_t button); // the others off
    void ClearSizeButtons() { CheckSizeButton(0); }
};
static_assert(sizeof(cTSWinProcNeighborhoodUCPSubPanelTools) == cTSWinProcNeighborhoodUCPSubPanelTools::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborhoodUCPSubPanelTools, mPart) == 0x18, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodUCPSubPanelTools, mShownCatalog) == 0x20, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodUCPSubPanelTools, mPermanentCatalog) == 0x28, "layout");

extern "C" const uint8_t cTSWinProcNeighborhoodUCPSubPanelTools_Constructor; // 0x5d9201
extern "C" const uint8_t cTSWinProcNeighborhoodUCPSubPanelTools_Destructor;  // 0x5d940b

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelTools_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelTools_panel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelTools_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelTools_msgtarget_vftable;
inline const void *cTSWinProcNeighborhoodUCPSubPanelTools::OwnVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelTools_vftable;
}
inline const void *cTSWinProcNeighborhoodUCPSubPanelTools::OwnPanelVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelTools_panel_vftable;
}
inline const void *cTSWinProcNeighborhoodUCPSubPanelTools::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelTools_face_vftable;
}
inline const void *cTSWinProcNeighborhoodUCPSubPanelTools::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelTools_msgtarget_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcNeighborhoodUCPSubPanels.cpp): each runs the member qualified.
struct cTSWinProcNeighborhoodUCPSubPanelToolsAdapters {
    using Self = cTSWinProcNeighborhoodUCPSubPanelTools;
    using Panel = cITSWinProcNeighborhoodSubPanel;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall Refresh(Panel *face);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
