#pragma once
#include "audio/cTSAudioCustomPlaylistManager.h"
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/VacationDialogParts.h" // vacation_ui::ListColors
#include "ui/cTSUIPropertyTable.h"

#include <cstddef>
#include <cstdint>

class cIGZLegacyImage;
class cIGZScriptableControlSet;
class cIGZWinBtn;
class cITSWinListBox;

namespace ifaces {
class cIGZWin;
}

// The dialog's own face (iid 0x340cc6fd): no slots of its own.
class cITSWinProcCustomPlaylistDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x340cc6fd;
};

// cTSWinProcCustomPlaylistDialog (0x7c bytes; RVAs 1.18.0.187): the dialog the sound options open for the player's own
// radio stations: it lists them, and makes, edits (both in cTSWinProcEditCustomPlaylistDialog) and deletes them.
//   +0x00 cRZWinProc4 (game vtable 0xdfc364, 27 slots)
//   +0x08 cITSWinProcCustomPlaylistDialog (0xdfc3d4, 3 slots)
//   +0x0c cIGZMessageTarget2 (0xdfc3e4, 4 slots)
//
// LoadWindow builds the window and Show runs it: the caller holds the control set between the two.
class cTSWinProcCustomPlaylistDialog : public cRZWinProc4,
                                       public cITSWinProcCustomPlaylistDialog,
                                       public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x7c;
    static constexpr uint32_t kOriginalVTable = 0xdfc364;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfc3d4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdfc3e4;

    static constexpr uint32_t kScriptInstance = 0x0bb40025;
    static constexpr uint32_t kPlaylistList = 0x200;
    static constexpr uint32_t kEditButton = 0x211;
    static constexpr uint32_t kNewButton = 0x212;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcCustomPlaylistDialog();                    // 0x77b254
    ~cTSWinProcCustomPlaylistDialog() noexcept override; // 0x77b2e2 (deleting 0x77b3ed)
    cTSWinProcCustomPlaylistDialog(const cTSWinProcCustomPlaylistDialog &) = delete;
    cTSWinProcCustomPlaylistDialog &operator=(const cTSWinProcCustomPlaylistDialog &) = delete;

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x77ba56: the +8 face only
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x77bc1a: finds the controls
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x6eef25)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x77bf47

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x77bec7
    virtual bool LoadWindow(cIGZScriptableControlSet **controls);                // slot 26, 0x77b8f6

    // cIGZMessageTarget2 (+0xc)
    bool DoMessage(void *message) override; // slot 3, 0x77b60e

    bool Show(); // 0x77ba97: runs the dialog modally

    bool SetUpListBox(uint32_t id, uint32_t iid, void **out);              // 0x77b739
    bool OnRowSelected(ifaces::cIGZWin *window, WindowMessage *message);   // 0x77b886
    void FetchPlaylists();                                                 // 0x77b845
    void FillList();                                                       // 0x77b9b6
    void UpdateButtons();                                                  // 0x77bba2: edit and delete need a row
    void MakePlaylist();                                                   // 0x77b422
    void EditPlaylist();                                                   // 0x77b677: the selected one
    void DeletePlaylist();                                                 // 0x77b4bf: the same, once the player agrees
    bool HideWindow();                                                     // 0x77b8dc
    void Close();                                                          // 0x77b40c

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;              // +0x10
    cRZAutoRefCount<cITSWinListBox> mList;                 // +0x14
    cRZAutoRefCount<cIGZUnknown> mFont;                    // +0x18
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer;  // +0x1c
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;     // +0x20
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;      // +0x24
    // +0x28: never set: only the ctor (null) and the destructor touch it
    cRZAutoRefCount<cIGZUnknown> mUnidentified28;
    cRZAutoRefCount<cIGZWinBtn> mEditButton;               // +0x2c
    cRZAutoRefCount<cIGZWinBtn> mNewButton;                // +0x30
    cRZAutoRefCount<cIGZWinBtn> mDeleteButton;             // +0x34
    cTSUIPropertyTable mProperties;                        // +0x38
    vacation_ui::ListColors mColors;                       // +0x5c
    // DEVIATION(init): 0x77b254 leaves the row height as it was; without properties the list box gets it like that.
    uint32_t mRowHeight = 0;                               // +0x70
    bool mShowing = false;                                 // +0x74
    // DEVIATION(init): 0x77b254 leaves it as it was. The playlist manager's own list.
    cITSAudioCustomPlaylistManager::PlaylistVector *mPlaylists = nullptr; // +0x78
};

static_assert(sizeof(cTSWinProcCustomPlaylistDialog) == cTSWinProcCustomPlaylistDialog::kSize, "size");
static_assert(offsetof(cTSWinProcCustomPlaylistDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcCustomPlaylistDialog, mEditButton) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcCustomPlaylistDialog, mProperties) == 0x38, "layout");
static_assert(offsetof(cTSWinProcCustomPlaylistDialog, mColors) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcCustomPlaylistDialog, mShowing) == 0x74, "layout");
static_assert(offsetof(cTSWinProcCustomPlaylistDialog, mPlaylists) == 0x78, "layout");

extern "C" const uint8_t cTSWinProcCustomPlaylistDialog_Constructor; // 0x77b254
extern "C" const uint8_t cTSWinProcCustomPlaylistDialog_Destructor;  // 0x77b2e2

extern "C" const OwnedVTable ts2_cTSWinProcCustomPlaylistDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomPlaylistDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomPlaylistDialog_msgtarget_vftable;
inline const void *cTSWinProcCustomPlaylistDialog::OwnVTable()
{
    return &ts2_cTSWinProcCustomPlaylistDialog_vftable;
}
inline const void *cTSWinProcCustomPlaylistDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcCustomPlaylistDialog_face_vftable;
}
inline const void *cTSWinProcCustomPlaylistDialog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcCustomPlaylistDialog_msgtarget_vftable;
}

struct cTSWinProcCustomPlaylistDialogAdapters {
    using Self = cTSWinProcCustomPlaylistDialog;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall LoadWindow(Self *self, void *, cIGZScriptableControlSet **controls);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static bool __fastcall Show(Self *self);
    static bool __fastcall SetUpListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out);
    static bool __fastcall OnRowSelected(Self *self, void *, Window *window, WindowMessage *message);
    static void __fastcall FetchPlaylists(Self *self);
    static void __fastcall FillList(Self *self);
    static void __fastcall UpdateButtons(Self *self);
    static void __fastcall MakePlaylist(Self *self);
    static void __fastcall EditPlaylist(Self *self);
    static void __fastcall DeletePlaylist(Self *self);
    static bool __fastcall HideWindow(Self *self);
    static void __fastcall Close(Self *self);
};
