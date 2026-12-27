#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSNeighborhoodInfo.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

class cIGZLegacyImage;
class cIGZScriptableControlSet;
class cIGZWinBitmap;
class cIGZWinBtn;
class cIGZWinText;
class cIGZWinTextEdit;
class cITSNeighborhoodManager;

namespace ifaces {
class cIGZWin;
}

// cITSWinProcNeighborhoodPreview (9 slots), which the neighbourhood chooser uses.
class cITSWinProcNeighborhoodPreview : public cIGZUnknown {
public:
    enum Choice : uint32_t { kCancelled = 0, kLoad = 1, kDelete = 2 };

    // slot 3: loads the dialog's window; the script's controls go to *controls.
    virtual bool Init(cIGZScriptableControlSet **controls) = 0;
    virtual uint32_t Run() = 0;                                              // slot 4: a Choice
    virtual void SetNeighborhood(cITSNeighborhoodInfo *neighborhood) = 0;    // slot 5: before Run (eax-ignored: 0x7690f7)
    virtual cITSNeighborhoodInfo *GetNeighborhood() = 0; // slot 6: after kLoad, the one to load, maybe a sub-neighbourhood
    virtual ifaces::cIGZWin *GetWindow() = 0;                                // slot 7
    virtual void Center() = 0;                                               // slot 8: again, in the middle of the screen
};

// The dialog that shows a neighbourhood's picture and story before it is loaded. The story can be edited; the
// neighbourhood can be deleted; a button for each kind of sub-neighbourhood it has lets the player choose one of those
// instead (cTSWinProcSubNeighborhoodPreview). RVAs are 1.18.0.187.
//   +0x00 cRZWinProc4 (game vtable 0xe024a4, 26 slots)
//   +0x08 cITSWinProcNeighborhoodPreview (game vtable 0xe02510, 9 slots)
class cTSWinProcNeighborhoodPreview : public cRZWinProc4, public cITSWinProcNeighborhoodPreview {
public:
    static constexpr uint32_t kSize = 0x54;
    static constexpr uint32_t kOriginalVTable = 0xe024a4;
    static constexpr uint32_t kOriginalFaceVTable = 0xe02510;
    static constexpr uint32_t kIID = 0xad98fa6a; // the sub-neighbourhood dialog's too

    static constexpr uint32_t kScript = 0x49001021;
    static constexpr uint32_t kButtonsWindow = 0x70881521; // of the index script: which button is for what

    // The controls of the script.
    static constexpr uint32_t kDeleteButton = 0xb1;
    static constexpr uint32_t kLoadButton = 0xb2;
    static constexpr uint32_t kCancelButton = 0xb3;
    static constexpr uint32_t kPicture = 0x2001;
    static constexpr uint32_t kDescription = 0x2002;
    static constexpr uint32_t kTitle = 0x2003;

    // The button that lists the sub-neighbourhoods of a kind and category.
    struct SubNeighborhoodButton {
        uint32_t mId = 0;                    // +0x00
        uint32_t mKind = 0;                  // +0x04 cITSNeighborhoodInfo::GetKind
        uint32_t mCategory = 0;              // +0x08 also the bit of the option mask that has it
        cRZAutoRefCount<cIGZWinBtn> mButton; // +0x0c
        cRZString mTooltipFormat;            // +0x10 the script's tooltip, with a place for the neighbourhood's name

        SubNeighborhoodButton() = default;
        ~SubNeighborhoodButton() noexcept;                                    // 0x7cf274
        SubNeighborhoodButton(const SubNeighborhoodButton &) = delete;
        SubNeighborhoodButton &operator=(const SubNeighborhoodButton &other); // 0x7cf3ab
    };
    static_assert(sizeof(SubNeighborhoodButton) == 0x30, "layout");

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcNeighborhoodPreview();                    // 0x7cf1ac
    ~cTSWinProcNeighborhoodPreview() noexcept override; // 0x7cf2c0 (deleting destructor 0x7cf3e7)
    cTSWinProcNeighborhoodPreview(const cTSWinProcNeighborhoodPreview &) = delete;
    cTSWinProcNeighborhoodPreview &operator=(const cTSWinProcNeighborhoodPreview &) = delete;

    // cIGZUnknown, on both faces
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (folded 0x7cf578)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x7cf406: Escape cancels, Enter loads, and Enter in the story goes back to the dialog.
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d0043: finds the controls
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7d0508: lets go of them
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);  // slot 25, 0x7d02c0

    // cITSWinProcNeighborhoodPreview (face +8)
    bool Init(cIGZScriptableControlSet **controls) override;                  // slot 3, 0x7cf4b6
    uint32_t Run() override;                                                  // slot 4, 0x7cf774
    void SetNeighborhood(cITSNeighborhoodInfo *neighborhood) override;        // slot 5, 0x7cf67f
    cITSNeighborhoodInfo *GetNeighborhood() override { return mNeighborhood.Get(); } // slot 6 (folded 0x1674d0)
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }           // slot 7 (folded 0x15e970)
    void Center() override;                                                   // slot 8, 0x7cf5bd

    bool AddButton(uint32_t id, uint32_t category, uint32_t kind); // 0x7cf687: false when the window has no such button
    void CommitDescription();                                      // 0x7cf887: the edited story goes to the neighbourhood
    void ShowNeighborhood();                                       // 0x7cf944 (eax-ignored: always true, 0x7cfe36)

    std::unordered_map<uint32_t, SubNeighborhoodButton> mButtons; // +0x0c by their window ids
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                     // +0x2c
    cRZAutoRefCount<cIGZWinText> mTitle;                          // +0x30
    cRZAutoRefCount<cIGZWinTextEdit> mDescription;                // +0x34
    cRZAutoRefCount<cIGZWinBitmap> mPicture;                      // +0x38
    // Never set: two references that are only cleared (0x7cf200, 0x7cf203) and released (0x7cf310, 0x7cf323).
    cRZAutoRefCount<cIGZUnknown> mUnidentified3C;                 // +0x3c
    cRZAutoRefCount<cIGZUnknown> mUnidentified40;                 // +0x40
    cRZAutoRefCount<cIGZWinBtn> mDeleteButton;                    // +0x44
    cRZAutoRefCount<cIGZLegacyImage> mDefaultImage;               // +0x48 for a neighbourhood without a picture
    cRZAutoRefCount<cITSNeighborhoodInfo> mNeighborhood;          // +0x4c
    bool mRunning = false;                                        // +0x50

private:
    bool ConfirmDelete();
    void ChooseSubNeighborhood(ifaces::cIGZWin *window, const SubNeighborhoodButton &button);
    void SetTooltip(const SubNeighborhoodButton &button, const cRZString &name);
    bool CanDelete();
    void ShowPicture();
    void ShowButtons(uint32_t optionMask, const cRZString &name);
    bool HasSubNeighborhood(cITSNeighborhoodManager *manager, const SubNeighborhoodButton &button);
};

static_assert(sizeof(cTSWinProcNeighborhoodPreview) == cTSWinProcNeighborhoodPreview::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborhoodPreview, mButtons) == 0x0c &&
                  offsetof(cTSWinProcNeighborhoodPreview, mWindow) == 0x2c &&
                  offsetof(cTSWinProcNeighborhoodPreview, mTitle) == 0x30 &&
                  offsetof(cTSWinProcNeighborhoodPreview, mDescription) == 0x34 &&
                  offsetof(cTSWinProcNeighborhoodPreview, mPicture) == 0x38 &&
                  offsetof(cTSWinProcNeighborhoodPreview, mDeleteButton) == 0x44 &&
                  offsetof(cTSWinProcNeighborhoodPreview, mDefaultImage) == 0x48 &&
                  offsetof(cTSWinProcNeighborhoodPreview, mNeighborhood) == 0x4c &&
                  offsetof(cTSWinProcNeighborhoodPreview, mRunning) == 0x50,
              "layout");

extern "C" const uint8_t cTSWinProcNeighborhoodPreview_Constructor; // 0x7cf1ac

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodPreview_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodPreview_face_vftable;
inline const void *cTSWinProcNeighborhoodPreview::OwnVTable() { return &ts2_cTSWinProcNeighborhoodPreview_vftable; }
inline const void *cTSWinProcNeighborhoodPreview::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborhoodPreview_face_vftable;
}
