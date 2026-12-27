#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcMaterialCatalog.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZScriptableControlSet;
class cITSModelMaterialEntry;
class cITSObject;
class cITSObjectSelector;
namespace ifaces {
class cIGZWin;
}

// The dialog of the design tool: it changes the colours and materials of an object on the lot, for a price. RVAs are
// 1.18.0.187.

// cITSWinProcObjectDesignDialog (iid 0xec606348, 7 slots): the dialog's face (+8).
class cITSWinProcObjectDesignDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xec606348;

    virtual bool Create(cIGZScriptableControlSet **controls) = 0; // slot 3, 0x7b8f72: loads the window
    // slot 4, 0x7b90c1: runs the dialog about the object, with its corner at this point of the screen when it fits there.
    // Whether the player accepted a new design; false too for an object without parts to design.
    virtual bool Show(cITSObject *object, int32_t price, int32_t x, int32_t y) = 0;
    virtual cITSModelMaterialEntry *GetFirstMaterial() = 0;  // slot 5, 0x7b8f06: the one picked for each part of the
    virtual cITSModelMaterialEntry *GetSecondMaterial() = 0; // slot 6, 0x7b8f3c: object, or null
};

// cTSWinProcObjectDesignDialog (0x34 bytes): the dialog.
//   +0x00 cRZWinProc4 (game vtable 0xdffddc, 25 slots)
//   +0x08 cITSWinProcObjectDesignDialog (0xdffe44, 7 slots)
//
// An object has one or two parts to design, each with a catalog of materials; the window has a page for either case. What is
// picked shows on the object at once, and closing the dialog without accepting puts the first materials back.
class cTSWinProcObjectDesignDialog : public cRZWinProc4, public cITSWinProcObjectDesignDialog {
public:
    static constexpr uint32_t kSize = 0x34;
    static constexpr uint32_t kOriginalVTable = 0xdffddc;
    static constexpr uint32_t kOriginalFaceVTable = 0xdffe44;

    static constexpr uint32_t kScriptInstance = 0x3c605f85;

    enum Control : uint32_t { // children of the window
        kTwoPartsPage = 0xa1000,
        kOnePartPage = 0xa2000,
        kObjectName = 0xa3000,
        kFirstCatalog = 0xa4000,
        kSecondCatalog = 0xa5000,
        kButtonBar = 0xa6000,
        kPriceText = 0xa6001,
        kOkButton = 0xa6002,
        kCancelButton = 0xa6003,
        kDragHandle = 0xa7000,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcObjectDesignDialog();                    // 0x7b8d27
    ~cTSWinProcObjectDesignDialog() noexcept override; // 0x7b8d7b (deleting destructor 0x7b8dff)
    cTSWinProcObjectDesignDialog(const cTSWinProcObjectDesignDialog &) = delete;
    cTSWinProcObjectDesignDialog &operator=(const cTSWinProcObjectDesignDialog &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7b9034
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7b8e67: removed materials
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7b9691: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x7b9b03: lets go of it
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x7b9918
    bool OnTick(ifaces::cIGZWin *window) override; // slot 24 (folded 0x6ebed0): the window follows a drag

    // cITSWinProcObjectDesignDialog (+8)
    bool Create(cIGZScriptableControlSet **controls) override;
    bool Show(cITSObject *object, int32_t price, int32_t x, int32_t y) override;
    cITSModelMaterialEntry *GetFirstMaterial() override;
    cITSModelMaterialEntry *GetSecondMaterial() override;

    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // 0x7b98d0
    void ApplyPickedMaterials();                                         // 0x7b8e1e
    void RestoreMaterials();                                             // 0x7b9079

    bool mShowing = false;  // +0x0c
    bool mDragging = false; // +0x0d
    // DEVIATION(init): 0x7b8d27 leaves these three as the block had them. Show sets the first before anything reads it, and
    // the start of a drag the other two.
    bool mAllOriginalsLeft = true;                                            // +0x0e: none was removed from the game since
    int32_t mDragX = 0, mDragY = 0;                                           // +0x10: where in the window it is held
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                                 // +0x18
    cRZAutoRefCount<cITSObject> mObject;                                      // +0x1c
    cRZAutoRefCount<cITSWinProcMaterialCatalog> mFirstCatalog;                // +0x20
    cRZAutoRefCount<cITSWinProcMaterialCatalog> mSecondCatalog;               // +0x24
    std::vector<cRZAutoRefCount<cITSModelMaterialEntry>> mOriginalMaterials;  // +0x28: what the object wore

private:
    void CreateCatalog(uint32_t child, cRZAutoRefCount<cITSWinProcMaterialCatalog> &catalog);
    void SetHandleCursor(uint32_t cursor);
    void StartDrag();
    bool FillWindow(cITSObject *object, int32_t price);
    void ShowTexts(cITSObjectSelector *kind, int32_t price);
    bool ShowCatalogs(cITSObject *object);
    void ShowPage();
    void ReadMaterials();
    bool RunModal(int32_t x, int32_t y);
};

static_assert(sizeof(cTSWinProcObjectDesignDialog) == cTSWinProcObjectDesignDialog::kSize, "size");
static_assert(offsetof(cTSWinProcObjectDesignDialog, mShowing) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcObjectDesignDialog, mDragging) == 0x0d, "layout");
static_assert(offsetof(cTSWinProcObjectDesignDialog, mAllOriginalsLeft) == 0x0e, "layout");
static_assert(offsetof(cTSWinProcObjectDesignDialog, mDragX) == 0x10, "layout");
static_assert(offsetof(cTSWinProcObjectDesignDialog, mDragY) == 0x14, "layout");
static_assert(offsetof(cTSWinProcObjectDesignDialog, mWindow) == 0x18, "layout");
static_assert(offsetof(cTSWinProcObjectDesignDialog, mObject) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcObjectDesignDialog, mFirstCatalog) == 0x20, "layout");
static_assert(offsetof(cTSWinProcObjectDesignDialog, mSecondCatalog) == 0x24, "layout");
static_assert(offsetof(cTSWinProcObjectDesignDialog, mOriginalMaterials) == 0x28, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcObjectDesignDialog_Constructor; // 0x7b8d27
extern "C" const uint8_t cTSWinProcObjectDesignDialog_Destructor;  // 0x7b8d7b

extern "C" const OwnedVTable ts2_cTSWinProcObjectDesignDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcObjectDesignDialog_face_vftable;
inline const void *cTSWinProcObjectDesignDialog::OwnVTable() { return &ts2_cTSWinProcObjectDesignDialog_vftable; }
inline const void *cTSWinProcObjectDesignDialog::OwnFaceVTable() { return &ts2_cTSWinProcObjectDesignDialog_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcDialogManagerDialogsA.cpp): each runs the member qualified; the calls inside
// stay virtual, as the original's.
struct cTSWinProcObjectDesignDialogAdapters {
    using Self = cTSWinProcObjectDesignDialog;
    using Face = cITSWinProcObjectDesignDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall Create(Face *face, void *, cIGZScriptableControlSet **controls);
    static bool __fastcall Show(Face *face, void *, cITSObject *object, int32_t price, int32_t x, int32_t y);
    static cITSModelMaterialEntry *__fastcall GetFirstMaterial(Face *face);
    static cITSModelMaterialEntry *__fastcall GetSecondMaterial(Face *face);
};
