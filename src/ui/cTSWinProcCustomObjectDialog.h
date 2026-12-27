#pragma once
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSObjectFolder.h" // FolderPackageInfos
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinListBox.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;

// cTSWinProcCustomObjectDialog (0x84 bytes; RVAs 1.18.0.187): cRZWinProc4 (game vtable 0xdf95c4, 29 slots). The dialog
// behind the game options' "custom content" button: it lists the custom content packages the object folder knows of,
// marks the ones that change more than they add, shows a package's details, writes the whole list to a text file and
// turns custom content off and on.
//
// A real class: the constructor, destructor, slots, helpers and the list's row comparator are hooked to ours, and the
// gameplay options panel builds it directly. 0x76b181 is the package list's std::vector destructor (library code).
class cTSWinProcCustomObjectDialog : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x84;
    static constexpr uint32_t kOriginalVTable = 0xdf95c4;
    static const void *OwnVTable();

    // Commands (param1); param2 is the control's id.
    static constexpr uint32_t kCommandControl = 0x287259f6;
    static constexpr uint32_t kCommandListSelection = 0x1949781a;
    // Children of the dialog's window.
    static constexpr uint32_t kBtnDisableCustom = 1, kBtnEnableCustom = 2, kBtnClose = 10;
    static constexpr uint32_t kListId = 0x4000;
    static constexpr uint32_t kDetailsTextId = 0xc001;
    static constexpr uint32_t kPropertiesId = 0xcccc; // its children carry the kListBox* properties
    static constexpr uint32_t kDetailsExtraId = 0xc002; // hidden with the list and the details when there is nothing
    // Two pairs of controls: one of each pair shows while custom content is on, the other while it is off.
    static constexpr uint32_t kShownWhenOnId = 0xd001, kShownWhenOffId = 0xd000;
    static constexpr uint32_t kShownWhenOnId2 = 0xa1, kShownWhenOffId2 = 0xa2;

    static constexpr uint32_t kScriptInstance = 0xfffffff2; // the dialog's UI script
    static constexpr uint32_t kImageGroupId = 0x499db772;
    static constexpr uint32_t kDefaultFontId = 0x6c17c8f0;
    static constexpr uint32_t kListFileOptionId = 0x4d4896ba; // the app option giving the list file's folder

    cTSWinProcCustomObjectDialog();           // 0x769d5b
    ~cTSWinProcCustomObjectDialog() noexcept override; // 0x769dd7 (deleting destructor 0x769edc)

    cTSWinProcCustomObjectDialog(const cTSWinProcCustomObjectDialog &) = delete;
    cTSWinProcCustomObjectDialog &operator=(const cTSWinProcCustomObjectDialog &) = delete;

    // cRZWinProc4
    // slot 6, 0x76b1e0 (ret 8): keeps the window, reads the list's look from the window's properties and builds the
    // list; false only without a window.
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 7, 0x76b6bf (ret 8): lets go of the window, the script, the list, the font and the images; true.
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 13, 0x76b64a (ret 8): a list selection shows that package's details; a control command goes to OnButton.
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;

    // slot 25, 0x76b531 (ret 8): the disable / enable buttons write the setting, the close button ends the dialog.
    virtual bool OnButton(ifaces::cIGZWin *window, WindowMessage *message);
    // slot 26, 0x76adbc: loads the dialog's script and makes this its window's procedure.
    virtual bool LoadDialog();
    // slot 27, 0x76b05c (ret 4): runs the dialog modally when there is custom content (or `forceShow`); the modal
    // result, 0 when it did not run. The window is torn down either way.
    virtual uint32_t ShowModal(bool forceShow);
    // slot 28, 0x76acbf (ret 0xc): package `index`'s file name, and whether it is marked (see HasIssues).
    virtual void GetEntryName(uint32_t index, cRZString *name, bool *hasIssues);

    // 0x769efe: brings the window's controls up to the settings, fills the list from the object folder and writes the
    // list file; true when there is any custom content.
    bool ReadCustomObjectSettings();
    // 0x76a37d (ret 0xc): finds the list box child, dresses it in the loaded look and hands it out as `riid`.
    bool SetUpListBox(uint32_t childId, uint32_t riid, void **out);
    // 0x76a4c3 (ret 0x10): the text describing package `index`. `verbose` adds each object's kind and definition and
    // the names behind each warning.
    void BuildEntryDetails(uint32_t index, cRZString *outText, bool verbose, bool *hasIssues);
    // 0x76af47 (ret 4): puts package `index`'s description in the details text.
    void ShowEntryDetails(uint32_t index);

    // 0x76ae88 (cdecl): the list's order on the name column: marked packages first, then by name without case. A row's
    // cell data is the dialog and its key the package's index.
    static int8_t __cdecl CompareRows(uint32_t cellDataA, uint32_t cellDataB, uint32_t rowKeyA, uint32_t rowKeyB,
                                      bool ascending);

    // A package is marked when it replaces neighbourhoods' or shipped resources, or holds behaviour, tables or constants
    // without any object of its own.
    static bool HasIssues(const FolderPackageInfo &info);

    bool mShowingModal = false;                                  // +0x08
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                    // +0x0c
    cRZAutoRefCount<cIGZScriptableControlSet> mScript;           // +0x10
    FolderPackageInfos mPackageInfos;                            // +0x14
    cRZAutoRefCount<cITSWinListBox> mList;                       // +0x20
    uint32_t mRowHeight = 0;                                     // +0x24 (DEVIATION(init): not set by the original's)
    uint32_t mColumnWidth = 0;                                   // +0x28 (DEVIATION(init): likewise) the icon column's
    uint32_t mSelectedRowColor = 0xff000000;                     // +0x2c
    uint32_t mTextColors[4] = {0xff000000, 0xff000000, 0xff000000, 0xff000000}; // +0x30 normal, selected, hover, disabled
    uint32_t mBgColorNormal = 0xff000000;                        // +0x40
    uint32_t mBgColorHighlighted = 0xff000000;                   // +0x44
    uint32_t mBgColorDisabled = 0xff000000;                      // +0x48
    cRZAutoRefCount<cIGZBuffer> mWarningIcon;                    // +0x4c scaled to the row height
    cRZAutoRefCount<cIGZFont> mFont;                             // +0x50
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer;        // +0x54
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;           // +0x58
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;            // +0x5c
    cTSUIPropertyTable mProperties;                              // +0x60
};
static_assert(sizeof(cTSWinProcCustomObjectDialog) == cTSWinProcCustomObjectDialog::kSize, "layout");
static_assert(offsetof(cTSWinProcCustomObjectDialog, mShowingModal) == 0x8, "layout");
static_assert(offsetof(cTSWinProcCustomObjectDialog, mWindow) == 0xc, "layout");
static_assert(offsetof(cTSWinProcCustomObjectDialog, mPackageInfos) == 0x14, "layout");
static_assert(offsetof(cTSWinProcCustomObjectDialog, mList) == 0x20, "layout");
static_assert(offsetof(cTSWinProcCustomObjectDialog, mTextColors) == 0x30, "layout");
static_assert(offsetof(cTSWinProcCustomObjectDialog, mWarningIcon) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcCustomObjectDialog, mProperties) == 0x60, "layout");

extern "C" const uint8_t cTSWinProcCustomObjectDialog_Constructor; // 0x769d5b
extern "C" const uint8_t cTSWinProcCustomObjectDialog_Destructor;  // 0x769dd7

extern "C" const OwnedVTable ts2_cTSWinProcCustomObjectDialog_vftable;
inline const void *cTSWinProcCustomObjectDialog::OwnVTable() { return &ts2_cTSWinProcCustomObjectDialog_vftable; }

// The game's slot and helper RVAs: `this` in ecx, each running the member qualified.
struct cTSWinProcCustomObjectDialogAdapters {
    using Self = cTSWinProcCustomObjectDialog;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                             // 0x769edc
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x76b1e0
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x76b6bf
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);     // 0x76b64a
    static bool __fastcall OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);      // 0x76b531
    static bool __fastcall LoadDialog(Self *self);                                                             // 0x76adbc
    static uint32_t __fastcall ShowModal(Self *self, void *, uint32_t forceShow);                              // 0x76b05c
    static void __fastcall GetEntryName(Self *self, void *, uint32_t index, cRZString *name,
                                        bool *hasIssues);                                                      // 0x76acbf
    static bool __fastcall ReadCustomObjectSettings(Self *self);                                               // 0x769efe
    static bool __fastcall SetUpListBox(Self *self, void *, uint32_t childId, uint32_t riid, void **out);      // 0x76a37d
    static void __fastcall BuildEntryDetails(Self *self, void *, uint32_t index, cRZString *outText,
                                             uint32_t verbose, bool *hasIssues);                               // 0x76a4c3
    static void __fastcall ShowEntryDetails(Self *self, void *, uint32_t index);                               // 0x76af47
};
