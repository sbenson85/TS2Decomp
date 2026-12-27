#pragma once
#include "game/owned.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcFileThumbnailGrid.h"

#include <cstddef>
#include <cstdint>

class cITSObject;

// The dialogs in which the player picks a picture file of their own for a Sim to paint or to draft. RVAs are 1.18.0.187.
//
// Standalone shape: every instance comes from the class's COM factory (Create), which is hooked.

// cITSWinProcCustomPaintingDialog (iid 0xd0ecc0f1) and cITSWinProcCustomDraftDialog (0xaaecc0f1), 3 slots each: neither has
// one of its own.
class cITSWinProcCustomPaintingDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xd0ecc0f1;
};
class cITSWinProcCustomDraftDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xaaecc0f1;
};

// What sets the two dialogs apart.
struct CustomPictureKind {
    uint32_t mScriptInstance;
    const char *mNameFormat; // of the picture's texture and material, with the picture's id
    uint32_t mDefaultWidth;  // when the script does not say how big the picture is
    uint32_t mDefaultHeight;
    uint16_t mHelpText;
    bool mIsSketch; // drawn as a sketch
};
inline constexpr CustomPictureKind kCustomPainting{0xfeed1000, "custom_painting_%08lx", 370, 590, 0x30, false};
inline constexpr CustomPictureKind kCustomDraft{0x0bb4001b, "custom_draft_%08lx", 200, 150, 0x56, true};

// Everything the two dialogs do (0xc4 bytes). The game has the code twice, compiled for each class: of two RVAs the first is
// the painting's, the second the draft's.
//   +0x00 cTSWinProcBaseObjectDialog (31 slots; +0x0c cITSObjectDialog, 13 slots)
//   +0x20 Face (3 slots)
//
// The grid lists the pictures in the player's paintings directory. The one chosen is drawn at the size of the painting,
// with the background colour around it if need be, and shown in the preview. To accept it saves it as a texture and a
// material of the lot, and the object the script opened the dialog for (the easel) shows that material.
template <class Face, const CustomPictureKind &kKind>
class CustomPictureDialog : public cTSWinProcBaseObjectDialog, public Face {
public:
    static constexpr uint32_t kSize = 0xc4;

    // How the picture is made to fit the painting, in the order of the buttons.
    enum FitMode : uint32_t { kStretch = 0, kCrop = 1, kWholePicture = 2, kFitModeCount = 3 };

    enum Control : uint32_t {
        kCancelButton = 0xa1,
        kAcceptButton = 0xa2,
        kRefreshButton = 0xa3,
        kTooBigText = 0xa4,
        kFitButtons = 0xb1, // + FitMode
        kPropertyHost = 0x3001,
        kPicturesWindow = 0xa000,
        kPreview = 0xb000,
        kHelpButton = 0x55550001,
    };

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6f8f74, 0x6f9948
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x6f886d, 0x6f959c: a picture was chosen in the grid
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6f929c, 0x6f9bcb: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6f93a6 (both): detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6f9385, 0x6f9cb4

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kKind.mScriptInstance; } // slot 25, 0x6f8915, 0x6f9602
    bool OnCommandA() override;                                             // slot 27, 0x6f8ef4, 0x6f98ea: accepted

    cRZAutoRefCount<cTSWinProcFileThumbnailGrid> mGrid; // +0x24
    cRZAutoRefCount<cIGZBuffer> mPicture;               // +0x28: as it will be on the object
    cRZAutoRefCount<cIGZWinBitmap> mPreview;            // +0x2c
    cRZAutoRefCount<cIGZGimexFactory> mImageLoader;     // +0x30
    uint32_t mBackground = 0;                           // +0x34: a colour
    uint32_t mFitMode = kStretch;                       // +0x38
    uint32_t mPictureId = 0;                            // +0x3c: 0 until the names are chosen
    cRZString mPictureName;                             // +0x40: of the texture and the material
    cRZString mMaterialName;                            // +0x60: the same with the lot's group
    cRZString mTemplateMaterial;                        // +0x80: the object's own material that is copied
    cRZString mSubset;                                  // +0xa0: the part of the object's model that shows the picture
    cRZAutoRefCount<cIGZWinText> mTooBigText;           // +0xc0

protected:
    CustomPictureDialog();
    ~CustomPictureDialog() noexcept override;

private:
    ifaces::cIGZWin *Window() const { return static_cast<ifaces::cIGZWin *>(mWindow.mObject); }
    cITSObject *Object() const { return static_cast<cITSObject *>(mObject); }

    // ---- the window -------------------------------------------------------------------------------------------------
    void FindImageLoader(); // 0x6f8a59 (both)
    void FindPreview();     // 0x6f8dd4 (both): and gives it an image of its size, if it has none
    void CreatePicture();   // 0x6f8c5c, 0x6f9608: in the size the script's properties say
    void CreateGrid();      // 0x6f891b (both)
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // 0x6f931e, 0x6f9c4d
    bool OnPictureChosen();         // 0x6f8f1e, 0x6f9914
    bool SetFitMode(uint32_t mode); // 0x6f8f31, 0x6f9927
    bool ShowHelp();                // 0x6f8edd, 0x6f98d3
    bool RefreshPictures();         // 0x6f8f04, 0x6f98fa: looks for new files
    void UpdateFitButtons();        // 0x6f8fd0 (both)
    void UpdateAcceptButton();      // 0x6f9004 (both): needs exactly one picture, not too big

    // ---- the picture ------------------------------------------------------------------------------------------------
    void ListPictures();   // 0x6f920b, 0x6f9b3a
    bool GetSelectedPicture(cRZString *path, bool *isTooBig) const; // 0x6f88f4 (both)
    uint32_t GetFit() const; // 0x6f88d3 (both): custom_painting::Fit
    void DrawPicture();    // 0x6f9081, 0x6f99a4: only the background without a usable one
    void UpdatePreview();  // 0x6f913e, 0x6f9a6d: draws the picture and shows it
    void HidePreview();    // 0x6f879b (both)

    // ---- the painting -----------------------------------------------------------------------------------------------
    void SavePicture();     // 0x6f8756, 0x6f9574
    void ChooseNames();     // 0x6f8b09, 0x6f9780: once
    bool SaveTexture();     // 0x6f880d (both)
    bool SaveMaterial();    // 0x6f87b2 (both)
    bool ShowOnObject();    // 0x6f86c8 (both)
};

extern template class CustomPictureDialog<cITSWinProcCustomPaintingDialog, kCustomPainting>;
extern template class CustomPictureDialog<cITSWinProcCustomDraftDialog, kCustomDraft>;

// cTSWinProcCustomPaintingDialog (vtables 0xdf001c, +0x0c 0xdf009c, +0x20 0xdf00d4).
class cTSWinProcCustomPaintingDialog : public CustomPictureDialog<cITSWinProcCustomPaintingDialog, kCustomPainting> {
public:
    static constexpr uint32_t kOriginalVTable = 0xdf001c;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf009c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf00d4;

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcCustomPaintingDialog *__cdecl Create(); // 0x6f888d: a new dialog's +0x20 face, not counted

    cTSWinProcCustomPaintingDialog();                    // 0x6f8502
    ~cTSWinProcCustomPaintingDialog() noexcept override; // 0x6f85c0 (deleting: 0x6f86a6)
};
static_assert(sizeof(cTSWinProcCustomPaintingDialog) == cTSWinProcCustomPaintingDialog::kSize, "size");

// cTSWinProcCustomDraftDialog (vtables 0xdf019c, +0x0c 0xdf021c, +0x20 0xdf0254).
class cTSWinProcCustomDraftDialog : public CustomPictureDialog<cITSWinProcCustomDraftDialog, kCustomDraft> {
public:
    static constexpr uint32_t kOriginalVTable = 0xdf019c;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf021c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf0254;

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcCustomDraftDialog *__cdecl Create(); // 0x6f95bc: a new dialog's +0x20 face, not counted

    cTSWinProcCustomDraftDialog();                    // 0x6f93e7
    ~cTSWinProcCustomDraftDialog() noexcept override; // 0x6f946c (deleting: 0x6f9552)
};
static_assert(sizeof(cTSWinProcCustomDraftDialog) == cTSWinProcCustomDraftDialog::kSize, "size");

extern "C" const uint8_t cTSWinProcCustomPaintingDialog_Constructor; // 0x6f8502
extern "C" const uint8_t cTSWinProcCustomPaintingDialog_Destructor;  // 0x6f85c0
extern "C" const OwnedVTable ts2_cTSWinProcCustomPaintingDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomPaintingDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomPaintingDialog_face_vftable;
inline const void *cTSWinProcCustomPaintingDialog::OwnVTable() { return &ts2_cTSWinProcCustomPaintingDialog_vftable; }
inline const void *cTSWinProcCustomPaintingDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcCustomPaintingDialog_objectdialog_vftable;
}
inline const void *cTSWinProcCustomPaintingDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcCustomPaintingDialog_face_vftable;
}

extern "C" const uint8_t cTSWinProcCustomDraftDialog_Constructor; // 0x6f93e7
extern "C" const uint8_t cTSWinProcCustomDraftDialog_Destructor;  // 0x6f946c
extern "C" const OwnedVTable ts2_cTSWinProcCustomDraftDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomDraftDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomDraftDialog_face_vftable;
inline const void *cTSWinProcCustomDraftDialog::OwnVTable() { return &ts2_cTSWinProcCustomDraftDialog_vftable; }
inline const void *cTSWinProcCustomDraftDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcCustomDraftDialog_objectdialog_vftable;
}
inline const void *cTSWinProcCustomDraftDialog::OwnFaceVTable() { return &ts2_cTSWinProcCustomDraftDialog_face_vftable; }
