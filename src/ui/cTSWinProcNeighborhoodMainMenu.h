#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSWinProcNeighborhoodImport;
class cITSWinProcNeighborhoodLearn;
class cITSWinProcNeighborhoodPreview;

namespace ifaces {
class cIGZWin;
}

// cITSWinProcNeighborhoodMainMenu (iid 0x6c04110f, 6 slots): the neighbourhood chooser.
class cITSWinProcNeighborhoodMainMenu : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x6c04110f;

    // slot 3: builds the window that chooses between neighbourhoods of this kind and category. *controls gets what its
    // script made.
    virtual bool Init(cIGZScriptableControlSet **controls, uint32_t kind, uint32_t category) = 0;
    // slot 4: shows it: modally, or over whatever else is on the screen; with the choice of tutorials open or not.
    virtual void Show(bool modal, bool openLearn) = 0;
    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 5
};

// cTSWinProcNeighborhoodMainMenu (0x268 bytes; RVAs 1.18.0.187): the neighbourhood chooser, a paged grid of neighbourhoods
// whose last cell makes a new one. The chooser of the main neighbourhoods is the game's first screen; the others list what
// belongs to the current main neighbourhood: its universities, downtowns or vacation places. A click on a cell opens the
// dialog that shows the neighbourhood (cTSWinProcNeighborhoodPreview), a double click goes there at once. Buttons open the
// choice of tutorials (cTSWinProcNeighborhoodLearn), close the chooser and quit the game.
//   +0x000 cTSWinProcGrid (vtable 0xdf9358, 46 slots; +0x08 0xdf9414, +0x0c 0xdf9428)
//   +0x160 cITSWinProcNeighborhoodMainMenu (0xdf943c, 6 slots)
//   +0x164 cIGZMessageTarget2 (0xdf9458, 4 slots)
class cTSWinProcNeighborhoodMainMenu : public cTSWinProcGrid,
                                       public cITSWinProcNeighborhoodMainMenu,
                                       public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x268;
    static constexpr uint32_t kOriginalVTable = 0xdf9358;
    static constexpr uint32_t kOriginalGridVTable = 0xdf9414;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf9428;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf943c;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xdf9458;

    // The messages it listens for.
    static constexpr uint32_t kMsgOpenLearn = 0xedb4547b;
    // Nothing in the program sends it; 0x766bfc would show a message box with texts of table 0x82.
    static constexpr uint32_t kMsgShowNotice = 0x8db6079d;
    static constexpr uint32_t kMsgRecenter = 0x8dde6e6f;   // the main window has another size

    // What the player decided: also what the modal chooser ends with.
    enum Action : uint32_t {
        kGo = 0, // to the selected neighbourhood
        kDelete = 1,
        kClose = 2,
        kCreate = 3,
        kStartTutorial = 4,
        kQuit = 5,
    };

    enum Control : uint32_t {
        kLearnButton = 0xa2,
        kCloseButton = 0xa3,
        kQuitButton = 0xa4,
        kOtherQuitButton = 0xa5,
        kUpperLeftPicture = 0xe1,
        kLowerRightPicture = 0xe3,
        kAnimation = 0xabc,
        kBackground = 0xabcde, // with it, the window's size is remembered
        kShade = 0x100a,      // over the chooser while a dialog is open
        kCaption = 0x100b,
        kFrame = 0x0da36c7d,
        kPictureProperties = 0x4dc1dce2,
        kStartScreenPart = 0x8dc06b6a, // shown while no neighbourhood is loaded, and
        kInGamePart = 0x3000,          // the other one while one is
    };

    static constexpr int32_t kNoSelection = -1;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTarget2VTable();

    cTSWinProcNeighborhoodMainMenu();                    // 0x766450
    ~cTSWinProcNeighborhoodMainMenu() noexcept override; // 0x76662a (deleting: 0x766934)

    cTSWinProcNeighborhoodMainMenu(const cTSWinProcNeighborhoodMainMenu &) = delete;
    cTSWinProcNeighborhoodMainMenu &operator=(const cTSWinProcNeighborhoodMainMenu &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x76821a
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x766d6a
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x769278: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x769b01: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x7698b9: a cell clicked
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24, 0x769cd6

    uint32_t GetItemCount() override { return static_cast<uint32_t>(mNeighborhoods.size()); } // slot 25, 0x767175
    bool PopulateCell(GridCell *cell, uint32_t index) override;                               // slot 27, 0x7687e7
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;                        // slot 28, 0x766975
    void HideCell(GridCell *cell) override;                                                   // slot 35, 0x76774d
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override;       // slot 39, 0x769847

    bool Init(cIGZScriptableControlSet **controls, uint32_t kind, uint32_t category) override; // slot 3, 0x7677b4
    void Show(bool modal, bool openLearn) override;                                            // slot 4, 0x768a31
    ifaces::cIGZWin *GetWindow() override { return mMenuWindow.Get(); }                        // slot 5, folded 0x1694c0

    using cTSWinProcGrid::DoMessage;
    bool DoMessage(void *message) override; // the +0x164 face's slot 3, 0x766bfc

    void DoAction(uint32_t action); // 0x767c5c: a modal chooser first ends with it
    void RefreshList();             // 0x76794d
    void ShowRandomPictures();      // 0x766a92: one of each corner's, which the window's properties list
    void Recenter();                // 0x7682c5: this and the dialogs
    void Shade(bool on);            // 0x7689af: covers the chooser while a dialog is open
    void RunPreview(uint32_t selectedIndex); // 0x769055: of the selected one (it reads mSelectedIndex, not its argument)
    void RunLearn();                // 0x7691a7
    void RunImport();               // 0x768dd0: a new main neighbourhood from a terrain file

    // 0x7676e1: the selected neighbourhood's `iid`.
    bool GetSelectedNeighborhood(uint32_t iid, void **out);
    // 0x76770d: what the dialogs left to make neighbourhood `index` from.
    bool GetSpecification(cITSNewNeighborhoodSpecification **out, uint32_t index);
    cITSTutorialEpisodeInfo *GetSelectedTutorial(); // 0x76773b

    // 0x7668ae: the order of the grid, by file prefix. Not for a null one.
    static bool __stdcall ComesBefore(cITSNeighborhoodInfo *a, cITSNeighborhoodInfo *b);

    // The dialogs, made when first needed, and what their scripts made.
    cRZAutoRefCount<cITSWinProcNeighborhoodPreview> mPreview;         // +0x168
    cRZAutoRefCount<cITSWinProcNeighborhoodLearn> mLearn;             // +0x16c
    cRZAutoRefCount<cITSWinProcNeighborhoodImport> mImport;           // +0x170
    cRZAutoRefCount<cIGZScriptableControlSet> mPreviewControls;       // +0x174
    cRZAutoRefCount<cIGZScriptableControlSet> mLearnControls;         // +0x178
    cRZAutoRefCount<cIGZScriptableControlSet> mImportControls;        // +0x17c
    nhood_ui::NeighborhoodList mNeighborhoods;                        // +0x180: the last one stands for a new one
    cRZAutoRefCount<cIGZWinBitmap> mShade;                            // +0x18c
    cRZAutoRefCount<cIGZWinBitmap> mUpperLeft;                        // +0x190
    cRZAutoRefCount<cIGZWinBitmap> mLowerRight;                       // +0x194
    cRZAutoRefCount<ifaces::cIGZWin> mMenuWindow;                     // +0x198
    cTSUIPropertyTable mProperties;                                   // +0x19c
    cRZStopwatch mSinceClick;                                         // +0x1c0: runs between a click and what it does
    // Unused: no function of the class touches these, not even the constructor 0x766450. 64-bit, as the object's size
    // is a multiple of 8.
    uint64_t mUnidentified1d8[2];                                     // +0x1d8
    cRZString mCaptionFormat;                                         // +0x1e8: has a place for the main one's name
    bool mShown = false;                                              // +0x208
    bool mModal = false;                                              // +0x209
    int32_t mSelectedNumber = kNoSelection;                           // +0x20c
    uint32_t mSelectedIndex = static_cast<uint32_t>(kNoSelection);    // +0x210: in mNeighborhoods
    uint32_t mOriginalWidth = 0;                                      // +0x214
    uint32_t mOriginalHeight = 0;                                     // +0x218
    bool mGoPending = false;                                          // +0x21c: a double click, acted on at the next tick
    // DEVIATION(init): 0x766450 leaves mKind and mCategory unset.
    uint32_t mKind = 0;                                               // +0x220
    uint32_t mCategory = 0;                                           // +0x224
    std::vector<uint32_t> mUpperLeftImages;                           // +0x228
    std::vector<uint32_t> mLowerRightImages;                          // +0x234
    uint32_t mNewCount = 0;                                           // +0x240: how many neighbourhoods to make
    bool mHasSpecifications = false;                                  // +0x244
    // Never filled: a list that is only ever cleared (0x768ca6) and a reference that is only ever let go (0x766663).
    std::vector<cRZAutoRefCount<cIGZUnknown>, GZServiceAllocator<cRZAutoRefCount<cIGZUnknown>>> mUnidentified248; // +0x248
    nhood_ui::SpecificationList mSpecifications;                      // +0x254: what to make them from
    cRZAutoRefCount<cIGZUnknown> mUnidentified260;                    // +0x260

private:
    void ListNeighborhoods();
    void ShowMainNeighborhoodName(cITSGameStateController *controller);
    void AskForNewNeighborhood();
    void GoTo(cITSNeighborhoodInfo *info);
    void Delete(cITSNeighborhoodInfo *info);
    void CreateNeighborhoods();
    void CreateImported();
    void MoveToMiddle(ifaces::cIGZWin *mainWindow);
};

static_assert(sizeof(cTSWinProcNeighborhoodMainMenu) == cTSWinProcNeighborhoodMainMenu::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mPreview) == 0x168, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mPreviewControls) == 0x174, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mNeighborhoods) == 0x180, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mShade) == 0x18c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mMenuWindow) == 0x198, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mProperties) == 0x19c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mSinceClick) == 0x1c0, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mCaptionFormat) == 0x1e8, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mShown) == 0x208, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mSelectedNumber) == 0x20c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mOriginalWidth) == 0x214, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mGoPending) == 0x21c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mKind) == 0x220, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mUpperLeftImages) == 0x228, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mNewCount) == 0x240, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mUnidentified248) == 0x248, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mSpecifications) == 0x254, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodMainMenu, mUnidentified260) == 0x260, "layout");

extern "C" const uint8_t cTSWinProcNeighborhoodMainMenu_Constructor; // 0x766450
extern "C" const uint8_t cTSWinProcNeighborhoodMainMenu_Destructor;  // 0x76662a

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodMainMenu_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodMainMenu_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodMainMenu_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodMainMenu_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodMainMenu_msgtarget2_vftable;
inline const void *cTSWinProcNeighborhoodMainMenu::OwnVTable() { return &ts2_cTSWinProcNeighborhoodMainMenu_vftable; }
inline const void *cTSWinProcNeighborhoodMainMenu::OwnGridVTable()
{
    return &ts2_cTSWinProcNeighborhoodMainMenu_grid_vftable;
}
inline const void *cTSWinProcNeighborhoodMainMenu::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcNeighborhoodMainMenu_msgtarget_vftable;
}
inline const void *cTSWinProcNeighborhoodMainMenu::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborhoodMainMenu_face_vftable;
}
inline const void *cTSWinProcNeighborhoodMainMenu::OwnMsgTarget2VTable()
{
    return &ts2_cTSWinProcNeighborhoodMainMenu_msgtarget2_vftable;
}
