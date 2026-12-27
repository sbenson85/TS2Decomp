#pragma once
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSTutorialParser.h" // cITSTutorialEpisodeInfo
#include "ui/cTSWinProcTutorialEpisodeCatalog.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;

// cITSWinProcTutorialDialog (iid 0x4d0aa078, 6 slots): the tutorial picker as the game asks for it.
class cITSWinProcTutorialDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x4d0aa078;

    // slot 3, 0x7ca19a (ret 4): loads the dialog's script into *out, takes its first window out of its parent and makes
    // this its window procedure; false when anything of that fails.
    virtual bool LoadWindow(cIGZScriptableControlSet **out) = 0;
    // slot 4, 0x7ca7a4 (ret 8): shows the dialog modally centred in the main window, writing the modal result to *result;
    // when it ended with zero and an episode is chosen, hands that out through *episode and answers true.
    virtual bool Show(void **episode, uint32_t *result) = 0;
    // slot 5 (the game's shared 0x14a260, ret 4): the group of episodes to list (cITSTutorialEpisodeInfo::GetEpisodeGroup).
    virtual void SetSelected(int32_t selected) = 0;
};

// cTSWinProcTutorialDialog (0x20 bytes; RVAs 1.18.0.187): cRZWinProc4 (game vtable 0xe02198, 26 slots) and
// cITSWinProcTutorialDialog (0xe02204 at +8). The window that lists the tutorial episodes: the title, text and picture of
// the one chosen, the reward for completing it, and two buttons that answer.
//   +0x0c mBusy      a modal run is under way (the face's byte at +4)
//   +0x10 mSelected  the group of episodes listed (the face's slot 5 sets it)
//   +0x14 mWindow    the dialog's window (counted)
//   +0x18 mEpisode   the episode the list last gave (counted)
//   +0x1c mCatalog   the list of episodes (counted)
//
// A real class: every body is hooked to ours.
class cTSWinProcTutorialDialog : public cRZWinProc4, public cITSWinProcTutorialDialog {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kOriginalVTable = 0xe02198;
    static constexpr uint32_t kOriginalFaceVTable = 0xe02204;
    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    static constexpr uint32_t kCommandControl = 0x287259f6; // a button's press (param1); the control's id is param2
    static constexpr uint32_t kSelectionChanged = cTSWinProcTutorialEpisodeCatalog::kCommandEpisodeChosen; // param1
    static constexpr uint32_t kCatalogId = 0xa008;
    static constexpr uint32_t kStartButtonId = 0xa007, kCancelButtonId = 0xa009;
    // What the chosen episode is shown in.
    static constexpr uint32_t kRewardFrameId = 0xa001; // its image has the shape the reward's picture is cut to
    static constexpr uint32_t kRewardPictureId = 0xa002, kRewardButtonId = 0xa003;
    static constexpr uint32_t kTitleId = 0xa004, kDescriptionId = 0xa005, kPictureId = 0xa006;

    cTSWinProcTutorialDialog();           // 0x7ca0c8
    ~cTSWinProcTutorialDialog() noexcept override; // 0x7ca112 (deleting: 0x7ca17b): lets go of the list, the episode and the window, then cRZWinProc4's

    cTSWinProcTutorialDialog(const cTSWinProcTutorialDialog &) = delete;
    cTSWinProcTutorialDialog &operator=(const cTSWinProcTutorialDialog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (0x7ca25c; the face's thunk goes here)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 6, 0x7ca8d4 (ret 8): keeps the window (counted); false without one. Otherwise builds the episode list for the
    // window's list control (child 0xa008) and makes it that control's procedure.
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 7, 0x7caa46 (ret 8): lets go of the window and the list; true.
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 13, 0x7caa01 (ret 8): a button's press goes to OnButton; a changed choice redraws the episode; else false.
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;

    // slot 25, 0x7ca9ce (ret 8): a button's press: the first closes the dialog to start the episode (answer 0), the second
    // to start none (answer 2); false without a window or for another control.
    virtual bool OnButton(ifaces::cIGZWin *window, WindowMessage *message);

    // cITSWinProcTutorialDialog
    bool LoadWindow(cIGZScriptableControlSet **out) override;     // 0x7ca19a
    bool Show(void **episode, uint32_t *result) override;         // 0x7ca7a4
    void SetSelected(int32_t selected) override { mSelected = selected; } // the game's shared 0x14a260

    // 0x7ca2a1: has the list show the group of episodes (when there is a list).
    void SyncList();
    // 0x7ca2b3 (ret 4): keeps `episode` (counted) and shows its title, text and picture and its reward's picture in the
    // window. The start button is enabled for an episode that can be played.
    void ShowEpisode(cITSTutorialEpisodeInfo *episode);

    bool mBusy = false;                                          // +0x0c
    int32_t mSelected = 0;                                       // +0x10. DEVIATION(init): 0x7ca0c8 leaves it unset
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                    // +0x14
    cRZAutoRefCount<cITSTutorialEpisodeInfo> mEpisode;           // +0x18
    cRZAutoRefCount<cITSWinProcTutorialEpisodeCatalog> mCatalog; // +0x1c

private:
    void ShowReward(cIGZWinBitmap *picture);
};
static_assert(sizeof(cTSWinProcTutorialDialog) == cTSWinProcTutorialDialog::kSize, "layout");
static_assert(offsetof(cTSWinProcTutorialDialog, mBusy) == 0xc, "layout");
static_assert(offsetof(cTSWinProcTutorialDialog, mSelected) == 0x10, "layout");
static_assert(offsetof(cTSWinProcTutorialDialog, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcTutorialDialog, mEpisode) == 0x18, "layout");
static_assert(offsetof(cTSWinProcTutorialDialog, mCatalog) == 0x1c, "layout");

extern "C" const uint8_t cTSWinProcTutorialDialog_Constructor; // 0x7ca0c8
extern "C" const uint8_t cTSWinProcTutorialDialog_Destructor;  // 0x7ca112

extern "C" const OwnedVTable ts2_cTSWinProcTutorialDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcTutorialDialog_face_vftable;
inline const void *cTSWinProcTutorialDialog::OwnVTable() { return &ts2_cTSWinProcTutorialDialog_vftable; }
inline const void *cTSWinProcTutorialDialog::OwnFaceVTable() { return &ts2_cTSWinProcTutorialDialog_face_vftable; }

// The game's slot RVAs: `this` in ecx (the face's address for the face bodies), each running the member qualified.
struct cTSWinProcTutorialDialogAdapters {
    using Self = cTSWinProcTutorialDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);                       // 0x7ca25c
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                            // 0x7ca17b
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x7ca8d4
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x7caa46
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);     // 0x7caa01
    static bool __fastcall OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);      // 0x7ca9ce
    static bool __fastcall LoadWindow(cITSWinProcTutorialDialog *face, void *, cIGZScriptableControlSet **out); // 0x7ca19a
    static bool __fastcall Show(cITSWinProcTutorialDialog *face, void *, void **episode, uint32_t *result);    // 0x7ca7a4
    static void __fastcall SyncList(Self *self);                                                               // 0x7ca2a1
    static void __fastcall ShowEpisode(Self *self, void *, cITSTutorialEpisodeInfo *episode);                  // 0x7ca2b3
};
