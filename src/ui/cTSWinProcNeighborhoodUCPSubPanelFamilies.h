#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcFamilyCatalog.h"
#include "ui/cTSWinProcNeighborhoodSubPanel.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcNeighborhoodUCPSubPanelFamilies (iid 0x8c8d456a, 4 slots): the +0x10 face.
class cITSWinProcNeighborhoodUCPSubPanelFamilies : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8c8d456a;

    virtual void SetFamilyToSelect(uint32_t familyId) = 0; // slot 3: cITSWinProcFamilyCatalog's
};

// cTSWinProcNeighborhoodUCPSubPanelFamilies (0x1c bytes; class id 0x8c8d4566; RVAs 1.18.0.187): the page of the families
// without a home: their grid, and the buttons that make a new one, move one out of its lot and send Sims to a university. A
// university has buttons of its own in the place of the first two.
//   +0x00 cTSWinProcNeighborhoodSubPanel (the game's vtables 0xddada8, 26 slots; +0x08 0xddae14)
//   +0x10 cITSWinProcNeighborhoodUCPSubPanelFamilies (0xddae38, 4 slots)
//   +0x14 cIGZMessageTarget2 (0xddae4c, 4 slots)
class cTSWinProcNeighborhoodUCPSubPanelFamilies : public cTSWinProcNeighborhoodSubPanel,
                                                  public cITSWinProcNeighborhoodUCPSubPanelFamilies,
                                                  public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x1c;
    static constexpr uint32_t kClassId = 0x8c8d4566;
    static constexpr uint32_t kOriginalVTable = 0xddada8;
    static constexpr uint32_t kOriginalPanelVTable = 0xddae14;
    static constexpr uint32_t kOriginalFaceVTable = 0xddae38;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xddae4c;

    // The messages it listens to, with nhood_panel::kMsgPickTool, cTSWinProcFamilyThumbnail::kFamilyClicked and
    // gsc::kMsgPutLotIntoCatalog.
    static constexpr uint32_t kMsgFamilyRemoved = 0xa6;

    enum Control : uint32_t {
        kGridWindow = 0xb, // the window that takes the grid
        kNewFamilyButton = 0xa,
        kNewStudentsButton = 0x0e97e343, // in a university
        kMoveOutButton = 0x6d13dda1,
        kMoveStudentsOutButton = 0x4ea5f9e3, // in a university
        kSendToCollegeButton = 0x8ea600a9,
    };

    static const void *OwnVTable();
    static const void *OwnPanelVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcNeighborhoodUCPSubPanelFamilies();                    // 0x5d6ec0
    ~cTSWinProcNeighborhoodUCPSubPanelFamilies() noexcept override; // 0x5d711d (deleting: 0x5d71d1)

    static cITSWinProcNeighborhoodUCPSubPanelFamilies *__cdecl Create(); // 0x5d7751: the class factory; not counted

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5d7bf1
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x5d8788: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x5d8f1c: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x5d8dff

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x5d8ad3

    // cITSWinProcNeighborhoodSubPanel
    void Refresh() override;            // slot 3, 0x5d7e05: the grid's
    void SetShown(bool shown) override; // slot 6, 0x5d825a

    void SetFamilyToSelect(uint32_t familyId) override; // slot 3 of the +0x10 face, 0x5d8163

    // cIGZMessageTarget2 (+0x14)
    bool DoMessage(void *message) override; // slot 3, 0x5d74d6

    cRZAutoRefCount<cITSWinProcFamilyCatalog> mCatalog; // +0x18: the grid

private:
    void SetMoveOutButtonsOn(bool on);
    void GoToCreateASim();
};
static_assert(sizeof(cTSWinProcNeighborhoodUCPSubPanelFamilies) == cTSWinProcNeighborhoodUCPSubPanelFamilies::kSize,
              "size");
static_assert(offsetof(cTSWinProcNeighborhoodUCPSubPanelFamilies, mCatalog) == 0x18, "layout");

extern "C" const uint8_t cTSWinProcNeighborhoodUCPSubPanelFamilies_Constructor; // 0x5d6ec0
extern "C" const uint8_t cTSWinProcNeighborhoodUCPSubPanelFamilies_Destructor;  // 0x5d711d

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_panel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_msgtarget_vftable;
inline const void *cTSWinProcNeighborhoodUCPSubPanelFamilies::OwnVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_vftable;
}
inline const void *cTSWinProcNeighborhoodUCPSubPanelFamilies::OwnPanelVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_panel_vftable;
}
inline const void *cTSWinProcNeighborhoodUCPSubPanelFamilies::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_face_vftable;
}
inline const void *cTSWinProcNeighborhoodUCPSubPanelFamilies::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelFamilies_msgtarget_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcNeighborhoodUCPSubPanels.cpp): each runs the member qualified.
struct cTSWinProcNeighborhoodUCPSubPanelFamiliesAdapters {
    using Self = cTSWinProcNeighborhoodUCPSubPanelFamilies;
    using Panel = cITSWinProcNeighborhoodSubPanel;
    using Face = cITSWinProcNeighborhoodUCPSubPanelFamilies;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall Refresh(Panel *face);
    static void __fastcall SetShown(Panel *face, void *, bool shown);
    static void __fastcall SetFamilyToSelect(Face *face, void *, uint32_t familyId);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
