#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

class cITSObjectSelector;

namespace ifaces {
class cIGZWin;
}

// The dialog in which new Sims get their names: a baby or more born at once, a litter, or one that joins the family, such
// as a pet, a servo or a familiar. RVAs are 1.18.0.187.

// The dialog's own face (+8, iid 0x2d910704, 4 slots).
class cITSWinProcNameObjectDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2d910704;
    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcNameObjectDialog (0x9c bytes, class 0x2d910709): the dialog.
//   +0x00 cRZWinProc4 (game vtable 0xdedfb0, 30 slots)
//   +0x08 cITSWinProcNameObjectDialog (0xdee02c, 4 slots)
//   +0x0c cITSObjectDialog (0xdee040, 13 slots)
//
// Its window has a panel for each kind of Sim and size of litter; one of them is shown. Up to four Sims are named at once.
class cTSWinProcNameObjectDialog : public cRZWinProc4, public cITSWinProcNameObjectDialog, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x9c;
    static constexpr uint32_t kOriginalVTable = 0xdedfb0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdee02c;
    static constexpr uint32_t kOriginalObjectVTable = 0xdee040;
    static constexpr uint32_t kClassId = 0x2d910709;

    static constexpr uint32_t kScriptInstance = 0x2d91050a;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kMessageEditKey = 0x9b1552d5;     // param2 the key pressed in a text edit
    static constexpr uint32_t kMessageEditChanged = 0x9b1552d8; // the text of one changed
    static constexpr uint32_t kButtonAccept = 0xa000;
    static constexpr uint32_t kButtonCancel = 0xa001;
    static constexpr uint32_t kMaxNames = 4;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectVTable();

    static cITSWinProcNameObjectDialog *__cdecl Create(); // 0x6dae44: a new one's own face, not counted

    cTSWinProcNameObjectDialog();                    // 0x6dab42
    ~cTSWinProcNameObjectDialog() noexcept override; // 0x6dabec (deleting destructor 0x6dacd8)
    cTSWinProcNameObjectDialog(const cTSWinProcNameObjectDialog &) = delete;
    cTSWinProcNameObjectDialog &operator=(const cTSWinProcNameObjectDialog &) = delete;

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6db266
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x6dad11: the text edits'
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6db797: fills the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6dbde1: drops buttons and edits
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x62d007)
    bool OnTick(ifaces::cIGZWin *window) override;                                // slot 24, 0x6dbe24

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6dbdb4
    virtual bool LoadWindow();  // slot 26, 0x6daee4: whether the script's window took this as its procedure
    virtual bool AcceptNames(); // slot 27, 0x6dafd5: saves them and closes with 1
    virtual bool CancelNames(); // slot 28, 0x6dafae: closes with 0
    virtual void SetAcceptEnabled(uint32_t enabled); // slot 29 (folded 0x6dae25)

    // cITSWinProcNameObjectDialog (+8)
    cITSObjectDialog *AsObjectDialog() override { return this; } // slot 3 (folded 0x1f9910)

    // cITSObjectDialog (+0xc)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x6db2cd
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6db392: the Sims to name
    uint32_t GetState() override { return mState; }                       // slot 7 (folded 0x231570)
    bool Show() override;                                                 // slot 8, 0x6db594: runs the dialog modally
    void Accept() override;                                               // slot 9, 0x6dacfa: cancels
    void MarkClosed() override { mState = kClosed; }                      // slot 10, 0x6db2c2
    cRZString &GetName() override;                                        // slot 11, 0x6dae8a: an empty static
    cTSObject *GetTarget() override { return mTarget; }                   // slot 12 (folded 0x22fa70)

    // What a text edit shows and what becomes of it.
    void SuggestName(cIGZWinTextEdit *edit);                                                  // 0x6db108: the first Sim's
    static void __stdcall ShowCurrentName(cIGZWinTextEdit *edit, cITSObjectSelector *person); // 0x6db2e1
    static void __stdcall SaveName(cIGZWinTextEdit *edit, cITSObjectSelector *person);        // 0x6db162
    static bool __stdcall IsNameValid(cIGZWinTextEdit *edit);                                 // 0x6db72e: true without one

    cRZAutoRefCount<ifaces::cIGZWin> mPanel;           // +0x10: the one shown
    cRZAutoRefCount<cIGZWinBtn> mAcceptButton;         // +0x14
    cRZAutoRefCount<cIGZWinBtn> mCancelButton;         // +0x18
    cRZAutoRefCount<cIGZWinTextEdit> mEdits[kMaxNames]; // +0x1c: one for each of mPersons
    bool mBusy = false;                                // +0x2c: Show is running
    bool mIsOneGrownSim = true;                        // +0x2d: one Sim that is no baby; else newborns
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;          // +0x30
    cITSObjectSelector *mPersons[kMaxNames] = {};      // +0x34: the Sims' person data, theirs; null past the last
    cRZString mFamilyName;                             // +0x44: the first Sim's
    bool mIsFemale[kMaxNames] = {};                    // +0x64
    cRZString mSuggestedName;                          // +0x68
    uint32_t mAutoAcceptAfter = 30000;                 // +0x88: ms, with the autoTimeoutDialogs switch
    uint32_t mShownAt = 0;                             // +0x8c: the timer's time
    uint32_t mState = kIdle;                           // +0x90
    cTSObject *mTarget = nullptr;                      // +0x94
    uint32_t mUnidentified98 = 0;                      // +0x98: UNKNOWN, only the constructor touches it

private:
    uint32_t ChooseGrownSimPanel(bool *suggestsName);
    uint32_t ChooseNewbornPanel();
    void FillPanel();
    bool AreNamesValid();
    bool TimedOut();
};

static_assert(sizeof(cTSWinProcNameObjectDialog) == cTSWinProcNameObjectDialog::kSize, "size");
static_assert(offsetof(cTSWinProcNameObjectDialog, mPanel) == 0x10, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mAcceptButton) == 0x14, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mCancelButton) == 0x18, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mEdits) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mBusy) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mIsOneGrownSim) == 0x2d, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mWindow) == 0x30, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mPersons) == 0x34, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mFamilyName) == 0x44, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mIsFemale) == 0x64, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mSuggestedName) == 0x68, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mAutoAcceptAfter) == 0x88, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mShownAt) == 0x8c, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mState) == 0x90, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mTarget) == 0x94, "layout");
static_assert(offsetof(cTSWinProcNameObjectDialog, mUnidentified98) == 0x98, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcNameObjectDialog_Constructor; // 0x6dab42
extern "C" const uint8_t cTSWinProcNameObjectDialog_Destructor;  // 0x6dabec

extern "C" const OwnedVTable ts2_cTSWinProcNameObjectDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNameObjectDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNameObjectDialog_object_vftable;
inline const void *cTSWinProcNameObjectDialog::OwnVTable() { return &ts2_cTSWinProcNameObjectDialog_vftable; }
inline const void *cTSWinProcNameObjectDialog::OwnFaceVTable() { return &ts2_cTSWinProcNameObjectDialog_face_vftable; }
inline const void *cTSWinProcNameObjectDialog::OwnObjectVTable()
{
    return &ts2_cTSWinProcNameObjectDialog_object_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcNameObjectDialog.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcNameObjectDialogAdapters {
    using Self = cTSWinProcNameObjectDialog;
    using Face = cITSObjectDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnTick(Self *self, void *, ifaces::cIGZWin *window);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadWindow(Self *self);
    static bool __fastcall AcceptNames(Self *self);
    static bool __fastcall CancelNames(Self *self);
    static void __fastcall SetTarget(Face *face, void *, cTSObject *target);
    static void __fastcall Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(Face *face);
    static void __fastcall Accept(Face *face);
    static void __fastcall MarkClosed(Face *face);
    static cRZString *__fastcall GetName(Face *face);
    static void __fastcall SuggestName(Self *self, void *, cIGZWinTextEdit *edit);
};
