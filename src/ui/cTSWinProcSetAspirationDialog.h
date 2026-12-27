#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "sg/cTSCameraSmoothValue.h"
#include "ts/cTSAttractionManager.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

class cIGZBuffer;
class cIGZTimerService;
class cIGZWinBitmap;
class cIGZWinBtn;
class cITSNeighbor;
class cITSObjectSelector;
class cITSWinProcThumbnail;
class cITSWinProcWantsCatalog;

namespace ifaces {
class cIGZWin;
class cITSPerson;
}

// The dialog in which a Sim's aspiration, turn-ons and turn-off are chosen: a teen's or adult's first aspiration, or a
// change of it. RVAs are 1.18.0.187.

// cTSWinProcTurnOnOffThumbnail (0x28 bytes, game vtable 0xdee17c, 31 slots, iid 0xcfa2d174: the object itself): one of the
// dialog's three attraction boxes, two turn-ons and the turn-off. Its window has the icon and the button over it as
// children, by the window's id plus 2 and plus 1. A click asks the parent window to let the player pick another
// attraction for the box.
class cTSWinProcTurnOnOffThumbnail : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kOriginalVTable = 0xdee17c;
    static constexpr uint32_t kIid = 0xcfa2d174;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    // What the parent window is told of a click: param2 the box's index, param3 its window's id.
    static constexpr uint32_t kCommandPickAttraction = 0xafa46eb4;
    static constexpr int32_t kNoAttraction = -1;

    static const void *OwnVTable();

    cTSWinProcTurnOnOffThumbnail();                    // 0x6dc015
    ~cTSWinProcTurnOnOffThumbnail() noexcept override; // 0x6dc19c (deleting destructor 0x6dc23b)
    cTSWinProcTurnOnOffThumbnail(const cTSWinProcTurnOnOffThumbnail &) = delete;
    cTSWinProcTurnOnOffThumbnail &operator=(const cTSWinProcTurnOnOffThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (folded 0x6dca26)

    // slot 6, 0x6dda14: takes the window, finds the icon and the button, and gives the icon an image of its own.
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6ddd78: lets go of it all
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6ddcc9

    virtual void SetAttraction(const cTSAttraction *attraction); // slot 25, 0x6dd042: null hides the icon
    virtual void SetButtonOn(bool on);                           // slot 26, 0x6dd027
    virtual void SetIndex(uint32_t index) { mIndex = index; }    // slot 27 (folded 0x1eeb80)
    virtual uint32_t GetIndex() { return mIndex; }               // slot 28 (folded 0x149cf0)
    virtual int32_t GetAttraction() { return mAttraction; }      // slot 29 (folded 0x149d00): below 0 for none
    virtual ifaces::cIGZWin *GetWindow() { return mWindow.Get(); } // slot 30 (folded 0x148ba0)

    // UNKNOWN to the original until OnGenMessage5: its constructor leaves these two as the block had them.
    uint32_t mIconId = 0;                        // +0x08
    uint32_t mButtonId = 0;                      // +0x0c
    uint32_t mIndex = 0;                         // +0x10
    int32_t mAttraction = kNoAttraction;         // +0x14: cTSAttraction::mIndex
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;    // +0x18
    cRZAutoRefCount<cIGZWinBtn> mButton;         // +0x1c
    cRZAutoRefCount<cIGZWinBitmap> mIcon;        // +0x20
    cRZAutoRefCount<cIGZBuffer> mIconImage;      // +0x24
};

static_assert(sizeof(cTSWinProcTurnOnOffThumbnail) == cTSWinProcTurnOnOffThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcTurnOnOffThumbnail, mIconId) == 0x08, "layout");
static_assert(offsetof(cTSWinProcTurnOnOffThumbnail, mButtonId) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcTurnOnOffThumbnail, mIndex) == 0x10, "layout");
static_assert(offsetof(cTSWinProcTurnOnOffThumbnail, mAttraction) == 0x14, "layout");
static_assert(offsetof(cTSWinProcTurnOnOffThumbnail, mWindow) == 0x18, "layout");
static_assert(offsetof(cTSWinProcTurnOnOffThumbnail, mButton) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcTurnOnOffThumbnail, mIcon) == 0x20, "layout");
static_assert(offsetof(cTSWinProcTurnOnOffThumbnail, mIconImage) == 0x24, "layout");

// The aspirations as person data 0x2e keeps them, one bit each.
namespace aspiration {
enum Bits : uint32_t {
    kNone = 0,
    kRomance = 0x1,
    kFamily = 0x2,
    kFortune = 0x4,
    kPopularity = 0x10,
    kKnowledge = 0x20,
    kGrowUp = 0x40,
    kPleasure = 0x80,
    kGrilledCheese = 0x100,
};
} // namespace aspiration

// 0x549eb0 (__cdecl): takes the person's secondary aspiration away: its bit leaves person data 0x2e and the token that
// keeps it (0x53d08989) is set to -1. Nothing without the token.
void __cdecl RemoveSecondaryAspiration(ifaces::cITSPerson *person);

// 0x54b770 (__cdecl): keeps `bit` as the person's secondary aspiration in that token, made when the person has none;
// false when it cannot be. Person data 0x2e is the caller's.
bool __cdecl SetSecondaryAspiration(ifaces::cITSPerson *person, uint16_t bit);

// The dialog's own face (+8, iid 0x6d9ba4a8, 4 slots).
class cITSWinProcSetAspirationDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6d9ba4a8;
    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcSetAspirationDialog (0xa4 bytes): the dialog.
//   +0x00 cRZWinProc4 (game vtable 0xdee0a8, 33 slots)
//   +0x08 cITSWinProcSetAspirationDialog (0xdee130, 4 slots)
//   +0x0c cITSObjectDialog (0xdee144, 13 slots)
//
// A panel with the chosen aspiration's description and wants slides out from under the aspiration buttons; a second click
// on the chosen aspiration slides it back and out again.
class cTSWinProcSetAspirationDialog : public cRZWinProc4,
                                      public cITSWinProcSetAspirationDialog,
                                      public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0xa4;
    static constexpr uint32_t kOriginalVTable = 0xdee0a8;
    static constexpr uint32_t kOriginalFaceVTable = 0xdee130;
    static constexpr uint32_t kOriginalObjectVTable = 0xdee144;

    static constexpr uint32_t kScriptInstance = 0xcc16a49e;
    static constexpr uint32_t kAttractionsScriptInstance = 0xcafe0045; // turn-ons and turn-off alone

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kButtonAccept = 0xa000;
    static constexpr uint32_t kButtonCancel = 0xa001;
    static constexpr uint32_t kButtonFirstTurnOn = 0x8002;
    static constexpr uint32_t kButtonSecondTurnOn = 0x9002;
    static constexpr uint32_t kButtonTurnOff = 0xa002;
    // The aspiration buttons: this and the eight after it, one per bit of person data 0x2e.
    static constexpr uint32_t kFirstAspirationButton = 0xcdc0001;
    static constexpr uint32_t kAspirationButtonCount = 9;

    static constexpr int kTurnOnCount = 2;
    static constexpr int kAttractionCount = 3; // the turn-ons, then the turn-off

    // What the tick does with the panel.
    enum PanelMove : uint32_t { kPanelNewAspiration = 0, kPanelIn = 1, kPanelOut = 2 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectVTable();

    static cITSWinProcSetAspirationDialog *__cdecl Create(); // 0x6dc271: a new one's own face, not counted

    cTSWinProcSetAspirationDialog();                    // 0x6dbf24
    ~cTSWinProcSetAspirationDialog() noexcept override; // 0x6dc055 (deleting destructor 0x6dc219)
    cTSWinProcSetAspirationDialog(const cTSWinProcSetAspirationDialog &) = delete;
    cTSWinProcSetAspirationDialog &operator=(const cTSWinProcSetAspirationDialog &) = delete;

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6dc9ca
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6dd364: fills the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6ddd14: lets go of it all
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6ddc90
    bool OnTick(ifaces::cIGZWin *window) override;                                // slot 24, 0x6ddda9: slides the panel

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6ddbc4
    virtual bool LoadWindow();                  // slot 26, 0x6dc4e2: whether the script's window took this as its procedure
    virtual bool AcceptChoices();               // slot 27, 0x6dc735: writes them to the Sim and closes with 1
    virtual bool CancelChoices();               // slot 28, 0x6dc5ad: closes with 0
    virtual bool PickAttraction(int32_t index); // slot 29, 0x6dc5d4: runs the picker for one of the three boxes
    virtual bool UpdateAcceptButton();          // slot 30, 0x6dd2e6: enabled, and true, once everything is chosen
    virtual void ShowAspiration();              // slot 31, 0x6dca54: the chosen one's title, description and wants
    virtual void LoadAttractions();             // slot 32, 0x6dc311: the Sim's into the three boxes

    // cITSWinProcSetAspirationDialog (+8)
    cITSObjectDialog *AsObjectDialog() override { return this; } // slot 3 (folded 0x1f9910)

    // cITSObjectDialog (+0xc)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                              // slot 5, 0x6dcf6a
    void Bind(cITSObjectHandle *object, const void *parameters) override;     // slot 6, 0x6dcf7e: the Sim to ask about
    uint32_t GetState() override { return mState; }                        // slot 7 (folded 0x231570)
    bool Show() override;                                                  // slot 8, 0x6dd194: runs the dialog modally
    void Accept() override;                                                // slot 9, 0x6dc25a: cancels
    void MarkClosed() override { mState = kClosed; }                       // slot 10, 0x6dcf5f
    cRZString &GetName() override;                                         // slot 11, 0x6dc2b7: an empty static
    cTSObject *GetTarget() override { return mTarget; }                      // slot 12 (folded 0x22fa70)

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;       // +0x10
    cRZAutoRefCount<cIGZWinBtn> mAcceptButton;      // +0x14
    cRZAutoRefCount<ifaces::cIGZWin> mPanel;        // +0x18: the panel that slides
    bool mBusy = false;                             // +0x1c: Show is running
    cRZAutoRefCount<cIGZTimerService> mTimer;       // +0x20
    cTSCameraSmoothFloat mPanelLeft;                // +0x24
    uint32_t mLastTick = 0;                         // +0x40: the timer's time
    uint32_t mPanelMove = kPanelIn;                 // +0x44: PanelMove
    int32_t mPanelMargin = 0;                       // +0x48: from the bottom of the wants to the panel's
    cRZAutoRefCount<cITSNeighbor> mNeighbor;         // +0x4c
    uint32_t mAspiration = aspiration::kNone;       // +0x50: the one chosen
    uint32_t mSecondaryAspiration = aspiration::kNone; // +0x54: kept beside it
    cRZAutoRefCount<cITSWinProcThumbnail> mPortrait;   // +0x58
    cRZAutoRefCount<cITSWinProcWantsCatalog> mWants;   // +0x5c
    cRZAutoRefCount<cTSWinProcTurnOnOffThumbnail> mAttractions[kAttractionCount]; // +0x60
    // Never set: only the constructor (0x6dbf24: null) and the destructor (0x6dc055) touch these.
    cRZAutoRefCount<cIGZUnknown> mUnidentified6C[6]; // +0x6c
    uint32_t mAutoAcceptAfter = 30000;               // +0x84: ms, with the autoTimeoutDialogs switch
    uint32_t mShownAt = 0;                           // +0x88: the timer's time
    uint32_t mScriptInstance = kScriptInstance;      // +0x8c
    bool mAsksAspiration = false;                    // +0x90: not only the attractions
    uint32_t mState = kIdle;                         // +0x94
    cTSObject *mTarget = nullptr;                            // +0x98
    uint32_t mUnidentified9C = 0;                    // +0x9c: UNKNOWN, only the constructor touches it
    cITSObjectSelector *mPersonData = nullptr;       // +0xa0: the neighbour's, not counted

private:
    ifaces::cITSPerson *FindPerson();
    void ShowName();
    void CreateAttractionBoxes(WindowMessage *message);
    void LoadAspiration();
    void CreatePortrait();
    void CreateWants();
    void SelectAspirationButton();
    void MovePanel(uint32_t now);
    void PlacePanel();
    bool TimedOut(uint32_t now);
    void SaveAttractions(ifaces::cITSPerson *person);
};

static_assert(sizeof(cTSWinProcSetAspirationDialog) == cTSWinProcSetAspirationDialog::kSize, "size");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mAcceptButton) == 0x14, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mPanel) == 0x18, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mBusy) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mTimer) == 0x20, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mPanelLeft) == 0x24, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mLastTick) == 0x40, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mPanelMove) == 0x44, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mPanelMargin) == 0x48, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mNeighbor) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mAspiration) == 0x50, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mSecondaryAspiration) == 0x54, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mPortrait) == 0x58, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mWants) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mAttractions) == 0x60, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mUnidentified6C) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mAutoAcceptAfter) == 0x84, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mShownAt) == 0x88, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mScriptInstance) == 0x8c, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mAsksAspiration) == 0x90, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mState) == 0x94, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mTarget) == 0x98, "layout");
static_assert(offsetof(cTSWinProcSetAspirationDialog, mPersonData) == 0xa0, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcSetAspirationDialog_Constructor; // 0x6dbf24
extern "C" const uint8_t cTSWinProcSetAspirationDialog_Destructor;  // 0x6dc055
extern "C" const uint8_t cTSWinProcTurnOnOffThumbnail_Constructor;  // 0x6dc015
extern "C" const uint8_t cTSWinProcTurnOnOffThumbnail_Destructor;   // 0x6dc19c

extern "C" const OwnedVTable ts2_cTSWinProcSetAspirationDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSetAspirationDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSetAspirationDialog_object_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcTurnOnOffThumbnail_vftable;
inline const void *cTSWinProcSetAspirationDialog::OwnVTable() { return &ts2_cTSWinProcSetAspirationDialog_vftable; }
inline const void *cTSWinProcSetAspirationDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcSetAspirationDialog_face_vftable;
}
inline const void *cTSWinProcSetAspirationDialog::OwnObjectVTable()
{
    return &ts2_cTSWinProcSetAspirationDialog_object_vftable;
}
inline const void *cTSWinProcTurnOnOffThumbnail::OwnVTable() { return &ts2_cTSWinProcTurnOnOffThumbnail_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcJewelryAspirationDialogs.cpp): each runs the member qualified; the calls
// inside stay virtual, as the original's.
struct cTSWinProcTurnOnOffThumbnailAdapters {
    using Self = cTSWinProcTurnOnOffThumbnail;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetAttraction(Self *self, void *, const cTSAttraction *attraction);
    static void __fastcall SetButtonOn(Self *self, void *, bool on);
};

struct cTSWinProcSetAspirationDialogAdapters {
    using Self = cTSWinProcSetAspirationDialog;
    using Face = cITSObjectDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnTick(Self *self, void *, ifaces::cIGZWin *window);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadWindow(Self *self);
    static bool __fastcall AcceptChoices(Self *self);
    static bool __fastcall CancelChoices(Self *self);
    static bool __fastcall PickAttraction(Self *self, void *, int32_t index);
    static bool __fastcall UpdateAcceptButton(Self *self);
    static void __fastcall ShowAspiration(Self *self);
    static void __fastcall LoadAttractions(Self *self);
    static void __fastcall SetTarget(Face *face, void *, cTSObject *target);
    static void __fastcall Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(Face *face);
    static void __fastcall Accept(Face *face);
    static void __fastcall MarkClosed(Face *face);
    static cRZString *__fastcall GetName(Face *face);
};
