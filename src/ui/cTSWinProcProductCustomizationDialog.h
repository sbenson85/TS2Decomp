#pragma once
#include "cas/cTSModelMaterialEntry.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSObject.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcMaterialCatalog.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The dialog's own face (+8, iid 0x706b65d2, 15 slots): an object dialog that also says which materials the player has
// chosen. It answers cITSObjectDialog's iid too.
class cITSWinProcProductCustomizationDialog : public cITSObjectDialog {
public:
    static constexpr uint32_t kIid = 0x706b65d2;
    static constexpr uint32_t kClassId = 0x506b65ca;

    // Slots 13 and 14: the one selected for the object's first part and for its second; null without a selection, or when
    // the dialog does not show that part's materials.
    virtual cITSModelMaterialEntry *GetFirstMaterial() = 0;
    virtual cITSModelMaterialEntry *GetSecondMaterial() = 0;
};

// cTSWinProcProductCustomizationDialog (0x48 bytes; RVAs 1.18.0.187): the modal dialog in which the player gives an object
// a name, a description and other materials. What is chosen shows on the object at once; Cancel puts the old materials
// back. cTSWinProcProductCustomizationLiteDialog is the same dialog without the materials.
//   +0x00 cRZWinProc4 (game vtable 0xdeefcc, 26 slots)
//   +0x08 cITSWinProcProductCustomizationDialog > cITSObjectDialog (0xdef038, 15 slots)
//
// Standalone shape: every instance comes from the COM factory 0x6eb1aa, which is hooked.
class cTSWinProcProductCustomizationDialog : public cRZWinProc4, public cITSWinProcProductCustomizationDialog {
public:
    static constexpr uint32_t kSize = 0x48;
    static constexpr uint32_t kOriginalVTable = 0xdeefcc;
    static constexpr uint32_t kOriginalFaceVTable = 0xdef038;

    static constexpr uint32_t kScriptId = 0xabba2000;

    enum Control : uint32_t {
        kNameEdit = 0x2002,
        kDescriptionEdit = 0x2003,
        kFirstMaterials = 0xa4000, // in a panel
        kSecondMaterials = 0xa5000,
        kAcceptButton = 0xa6002, // both panels have one
        kCancelButton = 0xa6003,
        kNoMaterialsText = 0x50cf8a61,
        kPanelForOne = 0x7068ec1a, // for the materials of one part
        kPanelForTwo = 0x7068ec1b,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcProductCustomizationDialog *__cdecl Create(); // 0x6eb1aa: a new dialog's own face, not counted

    cTSWinProcProductCustomizationDialog();                    // 0x6eadc7
    ~cTSWinProcProductCustomizationDialog() noexcept override; // 0x6eae2a (deleting: 0x6eaefa)

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6eb553
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x6eaf6a
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6eb783: fills the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7 (folded 0x6ebe9f): detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x6ebe56
    bool OnTick(ifaces::cIGZWin *window) override; // slot 24 (folded 0x6ebed0): moves the window while it is dragged

    virtual bool LoadWindow(); // slot 25, 0x6eb2b3: whether there is a window now

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x6eb5ea
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6eb5f6: the object to change
    uint32_t GetState() override { return mState; }                       // slot 7 (folded 0x147800)
    bool Show() override;                                                 // slot 8, 0x6eb641: runs the dialog modally
    void Accept() override { mState = kClosed; }                          // slot 9, 0x6eaf19
    void MarkClosed() override { mState = kClosed; }                      // slot 10: the same body
    cRZString &GetName() override;                                        // slot 11, 0x6eb1ed: an empty static
    cTSObject *GetTarget() override { return mTarget.Get(); }             // slot 12 (folded 0x1694c0)

    // cITSWinProcProductCustomizationDialog
    cITSModelMaterialEntry *GetFirstMaterial() override;  // slot 13, 0x6eb247
    cITSModelMaterialEntry *GetSecondMaterial() override; // slot 14, 0x6eb27d

    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // 0x6ebe00
    void ApplyMaterials();   // 0x6eaf21: the chosen ones, to the object
    void RestoreMaterials(); // 0x6eb5a2: the ones it had
    void Commit();           // 0x6eb3a8: the materials, the name and the description

    using Catalog = cRZAutoRefCount<cITSWinProcMaterialCatalog>;

    bool mShowing = false;                       // +0x0c
    bool mDragging = false;                      // +0x0d: never set: nothing in the class sets it
    // DEVIATION(init): 0x6eadc7 leaves +0x0e, +0x10 and +0x14 as the memory was.
    // What the dialog closes with when it is accepted: whether every material the object had is still there.
    bool mComplete = false;                      // +0x0e
    int32_t mDragOffsetX = 0;                    // +0x10
    int32_t mDragOffsetY = 0;                    // +0x14
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;    // +0x18
    cRZAutoRefCount<ifaces::cIGZWin> mPanel;     // +0x1c: the one that is shown
    cRZAutoRefCount<cIGZWinTextEdit> mNameEdit;  // +0x20
    cRZAutoRefCount<cIGZWinTextEdit> mDescriptionEdit; // +0x24
    Catalog mFirstCatalog;                       // +0x28
    Catalog mSecondCatalog;                      // +0x2c
    std::vector<cRZAutoRefCount<cITSModelMaterialEntry>> mOriginalMaterials; // +0x30
    uint32_t mState = kIdle;                     // +0x3c
    cRZAutoRefCount<cTSObject> mTarget;          // +0x40
    cRZAutoRefCount<cTSObject> mObject;          // +0x44

private:
    void ForgetMaterial(cIGZUnknown *material);
    bool FocusNextEdit();
    void FillTexts();
    void ListMaterials(bool &hasFirst, bool &hasSecond);
    void ShowPanel(bool forTwo);
    void AttachCatalog(uint32_t hostId, cITSWinProcMaterialCatalog *catalog);
    void SelectOriginalMaterials();
};
static_assert(sizeof(cTSWinProcProductCustomizationDialog) == cTSWinProcProductCustomizationDialog::kSize, "size");
static_assert(offsetof(cTSWinProcProductCustomizationDialog, mShowing) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationDialog, mComplete) == 0x0e, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationDialog, mWindow) == 0x18, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationDialog, mNameEdit) == 0x20, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationDialog, mFirstCatalog) == 0x28, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationDialog, mOriginalMaterials) == 0x30, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationDialog, mState) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationDialog, mObject) == 0x44, "layout");

extern "C" const uint8_t cTSWinProcProductCustomizationDialog_Constructor; // 0x6eadc7
extern "C" const uint8_t cTSWinProcProductCustomizationDialog_Destructor;  // 0x6eae2a
extern "C" const OwnedVTable ts2_cTSWinProcProductCustomizationDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcProductCustomizationDialog_face_vftable;
inline const void *cTSWinProcProductCustomizationDialog::OwnVTable()
{
    return &ts2_cTSWinProcProductCustomizationDialog_vftable;
}
inline const void *cTSWinProcProductCustomizationDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcProductCustomizationDialog_face_vftable;
}
