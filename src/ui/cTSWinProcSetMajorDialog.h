#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "sg/cTSCameraSmoothValue.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

class cIGZTimerService;
class cITSNeighbor;
class cITSUICollegeMajorInfo;
class cITSUICollegeSupport;
class cITSWinProcThumbnail;

namespace ifaces {
class cIGZWin;
class cITSPerson;
}

// The dialog in which a student's college major is declared or changed. RVAs are 1.18.0.187.

// The dialog's own face (+8, iid 0x0e9f557c, 4 slots).
class cITSWinProcSetMajorDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0e9f557c;
    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcSetMajorDialog (0x5c bytes): the dialog.
//   +0x00 cRZWinProc4 (game vtable 0xdee228, 32 slots)
//   +0x08 cITSWinProcSetMajorDialog (0xdee2ac, 4 slots)
//   +0x0c cITSObjectDialog (0xdee2c0, 13 slots)
//
// A panel with the chosen major's description, courses and skills slides out from under the major buttons; a second click
// on the chosen major slides it back.
class cTSWinProcSetMajorDialog : public cRZWinProc4, public cITSWinProcSetMajorDialog, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x5c;
    static constexpr uint32_t kOriginalVTable = 0xdee228;
    static constexpr uint32_t kOriginalFaceVTable = 0xdee2ac;
    static constexpr uint32_t kOriginalObjectVTable = 0xdee2c0;

    static constexpr uint32_t kScriptInstance = 0xcc16a50a;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kButtonAccept = 0xd000;
    static constexpr uint32_t kButtonCancel = 0x10000;
    // The button of a major is this plus the major's id.
    static constexpr uint32_t kMajorButtons = 0xc000;
    static constexpr uint32_t kFirstMajor = 1;
    static constexpr uint32_t kLastMajor = 11;
    static constexpr uint32_t kNoMajor = 0;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectVTable();

    static cITSWinProcSetMajorDialog *__cdecl Create(); // 0x6de1b3: a new one's own face, not counted

    cTSWinProcSetMajorDialog();                    // 0x6de055
    ~cTSWinProcSetMajorDialog() noexcept override; // 0x6de0d0 (deleting destructor 0x6de166)
    cTSWinProcSetMajorDialog(const cTSWinProcSetMajorDialog &) = delete;
    cTSWinProcSetMajorDialog &operator=(const cTSWinProcSetMajorDialog &) = delete;

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6de896
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3 (folded 0x6de199)
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6df04d: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x6df1cd: lets go of it all
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13 (folded 0x5d6cc9)
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24, 0x6df207: slides the panel

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6df183
    virtual bool AcceptMajor();                 // slot 26, 0x6de340: writes the major to the Sim and closes with 1
    virtual bool CancelChoice();                // slot 27, 0x6de31c: closes with 0
    virtual bool FillWindow();                  // slot 28, 0x6de446: the Sim's name, portrait and major, before it is shown
    virtual bool TeardownWindow();              // slot 29, 0x6de437
    virtual bool LoadWindow();                  // slot 30, 0x6de250: whether there is a window now
    virtual void ShowMajor(uint32_t majorId);   // slot 31, 0x6de8fa: chooses it; the panel shows it or slides back

    // cITSWinProcSetMajorDialog (+8)
    cITSObjectDialog *AsObjectDialog() override { return this; } // slot 3 (folded 0x1f9910)

    // cITSObjectDialog (+0xc)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                          // slot 5, 0x6deea2
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6deeb0: the Sim to ask about
    uint32_t GetState() override { return mState; }                      // slot 7 (folded 0x145520)
    bool Show() override;                                                // slot 8, 0x6def01: runs the dialog modally
    void Accept() override;                                              // slot 9, 0x6de185: cancels
    void MarkClosed() override { mState = kClosed; }                     // slot 10, 0x6de8f2
    cRZString &GetName() override;                                       // slot 11, 0x6de1f6: an empty static
    cTSObject *GetTarget() override { return mTarget; }                  // slot 12 (folded 0x169f60)

    bool mBusy = false;                           // +0x10: Show is running
    bool mPanelOut = false;                       // +0x11: or on its way there
    bool mPanelMoving = false;                    // +0x12
    cTSCameraSmoothFloat mPanelLeft;              // +0x14
    uint32_t mLastTick = 0;                       // +0x30: the timer's time
    uint32_t mMinimumWidth = 0;                   // +0x34: the window's before the panel slides out
    uint32_t mMajorId = kNoMajor;                 // +0x38: the one chosen
    uint32_t mMajorGuid = 0;                      // +0x3c: its object's
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;     // +0x40
    cRZAutoRefCount<ifaces::cIGZWin> mPanel;      // +0x44: the panel that slides
    cRZAutoRefCount<cITSNeighbor> mNeighbor;      // +0x48
    cRZAutoRefCount<cITSWinProcThumbnail> mPortrait; // +0x4c
    cRZAutoRefCount<cIGZTimerService> mTimer;     // +0x50
    uint32_t mState = kIdle;                      // +0x54
    cTSObject *mTarget = nullptr;                 // +0x58

private:
    ifaces::cITSPerson *FindPerson();
    void LoadMajor(cITSUICollegeSupport &college);
    void FillButtons(cITSUICollegeSupport &college);
    void ShowPrompt();
    void ShowMajorInfo();
    void ShowCourses(cITSUICollegeMajorInfo &major);
    void ShowSkills(cITSUICollegeMajorInfo &major);
    void StartPanel(bool out);
};

static_assert(sizeof(cTSWinProcSetMajorDialog) == cTSWinProcSetMajorDialog::kSize, "size");
static_assert(offsetof(cTSWinProcSetMajorDialog, mBusy) == 0x10, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mPanelOut) == 0x11, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mPanelMoving) == 0x12, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mPanelLeft) == 0x14, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mLastTick) == 0x30, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mMinimumWidth) == 0x34, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mMajorId) == 0x38, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mMajorGuid) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mWindow) == 0x40, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mPanel) == 0x44, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mNeighbor) == 0x48, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mPortrait) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mTimer) == 0x50, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mState) == 0x54, "layout");
static_assert(offsetof(cTSWinProcSetMajorDialog, mTarget) == 0x58, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcSetMajorDialog_Constructor; // 0x6de055
extern "C" const uint8_t cTSWinProcSetMajorDialog_Destructor;  // 0x6de0d0

extern "C" const OwnedVTable ts2_cTSWinProcSetMajorDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSetMajorDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSetMajorDialog_object_vftable;
inline const void *cTSWinProcSetMajorDialog::OwnVTable() { return &ts2_cTSWinProcSetMajorDialog_vftable; }
inline const void *cTSWinProcSetMajorDialog::OwnFaceVTable() { return &ts2_cTSWinProcSetMajorDialog_face_vftable; }
inline const void *cTSWinProcSetMajorDialog::OwnObjectVTable() { return &ts2_cTSWinProcSetMajorDialog_object_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcSetMajorDialog.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcSetMajorDialogAdapters {
    using Self = cTSWinProcSetMajorDialog;
    using Face = cITSObjectDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnTick(Self *self, void *, ifaces::cIGZWin *window);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall AcceptMajor(Self *self);
    static bool __fastcall CancelChoice(Self *self);
    static bool __fastcall FillWindow(Self *self);
    static bool __fastcall TeardownWindow(Self *self);
    static bool __fastcall LoadWindow(Self *self);
    static void __fastcall ShowMajor(Self *self, void *, uint32_t majorId);
    static void __fastcall SetTarget(Face *face, void *, cTSObject *target);
    static void __fastcall Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(Face *face);
    static void __fastcall Accept(Face *face);
    static void __fastcall MarkClosed(Face *face);
    static cRZString *__fastcall GetName(Face *face);
};
