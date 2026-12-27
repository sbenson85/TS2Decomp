#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/MessageIdSet.h"
#include "ui/cTSWinProcCatalog.h"
#include "ui/cTSWinProcNeighborhoodSubPanel.h"

#include <cstddef>
#include <cstdint>

class cITSProduct;
class cITSUserToolUndoManager;

// cITSWinProcNeighborhoodUCPSubPanelCANHObjects (iid 0xad51adc6): nothing but cIGZUnknown's slots.
class cITSWinProcNeighborhoodUCPSubPanelCANHObjects : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xad51adc6;
};

// cTSWinProcNeighborhoodUCPSubPanelCANHObjects (0x40 bytes; class id 0xad51adc0; RVAs 1.18.0.187): the page of the
// neighbourhood's decorations: a button for each kind, the grid of that kind's products beside them, the tools that place a
// decoration and copy one, and undo and redo.
//   +0x00 cTSWinProcNeighborhoodSubPanel (the game's vtables 0xddb5b4, 26 slots; +0x08 0xddb620)
//   +0x10 cITSWinProcNeighborhoodUCPSubPanelCANHObjects (0xddb644, 3 slots)
//   +0x14 cIGZMessageTarget2 (0xddb654, 4 slots; QueryInterface does not answer it)
class cTSWinProcNeighborhoodUCPSubPanelCANHObjects : public cTSWinProcNeighborhoodSubPanel,
                                                     public cITSWinProcNeighborhoodUCPSubPanelCANHObjects,
                                                     public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x40;
    static constexpr uint32_t kClassId = 0xad51adc0;
    static constexpr uint32_t kOriginalVTable = 0xddb5b4;
    static constexpr uint32_t kOriginalPanelVTable = 0xddb620;
    static constexpr uint32_t kOriginalFaceVTable = 0xddb644;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xddb654;

    // The messages it listens to (mMessageIds), with nhood_panel::kMsgPickTool, which it does nothing about.
    static constexpr uint32_t kMsgUndoChanged = 0x98;
    static constexpr uint32_t kMsgPlacingToolKey = 0x2cede590;
    static constexpr uint32_t kMsgEyedropperKey = 0x0cede592;

    enum Control : uint32_t {
        kUndoButton = 0xa1,
        kRedoButton = 0xa2,
        kEyedropperButton = 0xa4,
        kPlacingToolButton = 0xa5,
        kControls = 0xb1, // the part with the buttons; to its right the filler, the grid and, without the grid, the end cap
        kFiller = 0xb4,
        kEndCap = 0xb5,
        kGridPlace = 0xa000, // the grid starts at its right edge
        kFloraButton = 0xa100, // a button for each kind of decoration, 0x100 apart
        kStoneButton = 0xa200,
        kLandmarksButton = 0xa300,
        kEffectsButton = 0xa400,
        kMiscButton = 0xa500,
        kGridWindow = 0x2d51756d, // the window that takes the grid
        kGridContents = 0x1001,   // in the grid
    };

    enum DecorationTool {
        kPlacingTool = 0x3f,
        kEyedropper = 0x40,
    };

    static constexpr CatalogKind kNoKind = static_cast<CatalogKind>(0xffffffff);

    static const void *OwnVTable();
    static const void *OwnPanelVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcNeighborhoodUCPSubPanelCANHObjects();                    // 0x5dbfeb
    ~cTSWinProcNeighborhoodUCPSubPanelCANHObjects() noexcept override; // 0x5dc0ab (deleting: 0x5dc163)

    static cITSWinProcNeighborhoodUCPSubPanelCANHObjects *__cdecl Create(); // 0x5dc23e: the class factory; not counted

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5dc3ec
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x5dc8dc: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x5dcbc3: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x5dcb6e

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x5dca8c

    // cITSWinProcNeighborhoodSubPanel
    void Refresh() override;            // slot 3, 0x5dc449: whether there is anything to undo and redo
    void SetShown(bool shown) override; // slot 6, 0x5dc795: the camera stays where it is meanwhile

    // cIGZMessageTarget2 (+0x14)
    bool DoMessage(void *message) override; // slot 3, 0x5dc182

    void LayOut();                          // 0x5dc281: shows the page without the grid
    void FitWidth();                        // 0x5dc4a5: the end cap, when the grid is hidden, and the page's width
    void PickProduct(cITSProduct *product); // 0x5dc588: hands it to the tool that places decorations
    void SelectTool(DecorationTool tool);   // 0x5dc6c4: only in the neighbourhood view
    void ShowKind(CatalogKind kind);        // 0x5dc73f: kNoKind hides the grid
    void CheckKindButton(uint32_t button);  // 0x5dc8a8: one of the kinds' buttons on, the others off
    bool OnProductSelected(ifaces::cIGZWin *window, WindowMessage *message); // 0x5dcb48: true

    cRZAutoRefCount<cITSWinProcCatalog> mCatalog;    // +0x18: the grid
    cITSUserToolUndoManager *mUndoManager = nullptr; // +0x1c: the toolbar's, not counted. DEVIATION(init): see mKind
    MessageIdSet mMessageIds;                        // +0x20
    CatalogKind mKind = kNoKind;                     // +0x28. DEVIATION(init): not set by 0x5dbfeb, but by OnGenMessage5
    cRZAutoRefCount<cIGZWinBtn> mUndoButton;         // +0x2c
    cRZAutoRefCount<cIGZWinBtn> mRedoButton;         // +0x30
    cRZAutoRefCount<ifaces::cIGZWin> mFiller;        // +0x34
    cRZAutoRefCount<ifaces::cIGZWin> mEndCap;        // +0x38
    cRZAutoRefCount<ifaces::cIGZWin> mControls;      // +0x3c

private:
    ifaces::cIGZWin *GridWindow() const { return mCatalog ? mCatalog->GetWindow() : nullptr; }
};
static_assert(sizeof(cTSWinProcNeighborhoodUCPSubPanelCANHObjects) == cTSWinProcNeighborhoodUCPSubPanelCANHObjects::kSize,
              "size");
static_assert(offsetof(cTSWinProcNeighborhoodUCPSubPanelCANHObjects, mCatalog) == 0x18, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodUCPSubPanelCANHObjects, mMessageIds) == 0x20, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodUCPSubPanelCANHObjects, mUndoButton) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodUCPSubPanelCANHObjects, mControls) == 0x3c, "layout");

extern "C" const uint8_t cTSWinProcNeighborhoodUCPSubPanelCANHObjects_Constructor; // 0x5dbfeb
extern "C" const uint8_t cTSWinProcNeighborhoodUCPSubPanelCANHObjects_Destructor;  // 0x5dc0ab

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_panel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_msgtarget_vftable;
inline const void *cTSWinProcNeighborhoodUCPSubPanelCANHObjects::OwnVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_vftable;
}
inline const void *cTSWinProcNeighborhoodUCPSubPanelCANHObjects::OwnPanelVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_panel_vftable;
}
inline const void *cTSWinProcNeighborhoodUCPSubPanelCANHObjects::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_face_vftable;
}
inline const void *cTSWinProcNeighborhoodUCPSubPanelCANHObjects::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCPSubPanelCANHObjects_msgtarget_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcNeighborhoodUCPSubPanels.cpp): each runs the member qualified.
struct cTSWinProcNeighborhoodUCPSubPanelCANHObjectsAdapters {
    using Self = cTSWinProcNeighborhoodUCPSubPanelCANHObjects;
    using Panel = cITSWinProcNeighborhoodSubPanel;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    // 0x5dc449: the body, whose `this` is the object's (the slot's thunk is 0x5dc441).
    static void __fastcall Refresh(Self *self);
    static void __fastcall SetShown(Panel *face, void *, bool shown);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
