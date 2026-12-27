#pragma once
#include "game/owned.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinProc.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "ts/cTSFamily.h"
#include "ts/cTSLotInfo.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cITSWinProcTransitionScreen.h"
#include "ui/cITSWinReiaPlayer.h"

#include <cstddef>
#include <cstdint>

class cIGZLegacyImage;
class cRZString;

// cTSWinProcLotIntro (COM class 0x2ca3dcdb, 0x74 bytes; RVAs 1.18.0.187): the window procedure of the screens the game
// shows on the way from one of its parts to another: to a lot, to Create-a-Sim and back, to a neighbourhood and to the
// neighbourhood chooser. An animation (a Reia movie) with a title under it, a line of text above or below the title, and
// over it a picture: the family's, or one of how it travels (its car, a walk, a shuttle, a broom).
//
// As with cTSWinProcGameLoad, the game state controller defers the load steps while the screen is up: each comes here as
// kMsgDeferredStep with the message to post when the step may go ahead, which is once the animation has played as far as
// the steps so far allow.
//   +0x00 cITSWinProcTransitionScreen (the game's vtable 0xdd9044)
//   +0x04 cIGZWinProc (0xdd905c)
//   +0x08 cIGZMessageTarget2 (0xdd9074)
//
// A real class. The game makes one only through the COM factory, which is hooked, so every slot is in effect.
class cTSWinProcLotIntro : public cITSWinProcTransitionScreen, public cIGZWinProc, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x74;
    static constexpr uint32_t kClassId = 0x2ca3dcdb;
    static constexpr uint32_t kOriginalVTable = 0xdd9044;
    static constexpr uint32_t kOriginalWinProcVTable = 0xdd905c;
    static constexpr uint32_t kOriginalMessageTargetVTable = 0xdd9074;
    static const void *OwnVTable();
    static const void *OwnWinProcVTable();
    static const void *OwnMessageTargetVTable();

    static constexpr uint32_t kMsgDeferredStep = 0x6da2a629; // cTSWinProcGameLoad's: carries the message for the step
    static constexpr uint32_t kMsgSelectSomebody = 0x9a;     // the object module's: the lot runs
    // Ends the deferring as kMsgSelectSomebody does (0x5be704). Nothing in the program sends it.
    static constexpr uint32_t kMsgUnidentifiedReady = 0xecac2837;
    static constexpr uint32_t kMsgShowScript = 0x4dd5c36c; // generic Sim call 51's; data 1 is 1: a UI script over the animation

    // Where the game is going, as cTSWinProcMain tells the screen before it attaches it. 2 is the loading screen's.
    // UNKNOWN: what 4 is; 0x5bef0d shows nothing for either.
    enum class Transition : uint32_t {
        kToLot = 0,
        kToCas = 1,
        kToNeighborhood = 3,
        kMakingNeighborhood = 5,
        kFromCas = 6,
        kToChooser = 7,
    };

    static cITSWinProcTransitionScreen *__cdecl Create(); // 0x5be7e4: the COM factory

    cTSWinProcLotIntro();           // 0x5be26a
    ~cTSWinProcLotIntro() noexcept; // 0x5be349
    cTSWinProcLotIntro(const cTSWinProcLotIntro &) = delete;
    cTSWinProcLotIntro &operator=(const cTSWinProcLotIntro &) = delete;

    // cIGZUnknown, shared by the three faces.
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5bead8 (folded with cTSWinProcGameLoad's)
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x15e520
    uint32_t Release() override;                             // slot 2, 0x5beb35

    // cITSWinProcTransitionScreen
    // slot 3, folded 0x20daf0
    void SetTransition(uint32_t transition) override { mTransition = static_cast<Transition>(transition); }
    void UnidentifiedSlot4(uint32_t value) override { mUnidentified18 = value; } // slot 4, folded 0x47fc80

    // cIGZWinProc
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x5be74d
    bool HandlesMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) override { return false; } // folded 0x18a5a0

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x5be5b5

    // The window's messages; an argument without a name is not used.
    bool OnAttached(cIGZWin *window, const WindowMessage *); // 0x5bef0d: the screen for mTransition
    bool OnDetached(cIGZWin *window, const WindowMessage *); // 0x5bfc6e
    bool OnPainted(cIGZWin *window, const WindowMessage *);  // 0x5c00b3
    // 0x5bfd86: the pictures and texts placed for the size of the main window, around the animation in its middle.
    bool Layout(cIGZWin *window, const int32_t *area);

    // 0x5beb69: the captions of the title and of the lines above and below it.
    void ShowTexts(const cRZString &title, const cRZString &above, const cRZString &below);
    void AddFamilyPicture(); // 0x5be460: of mFamily
    // 0x5bece8: the animation (a movie's id), and over it `image`, or without one the image resource `imageId` (0: none).
    void ShowPicture(uint32_t animationId, uint32_t imageId, cIGZLegacyImage *image);
    // 0x5be81c: the picture of the vehicle the family travels in, from the neighbourhood's inventory; also notes how it
    // travels. False without a vehicle that has a picture.
    bool GetVehiclePicture(uint32_t iid, void **out);
    static uint32_t GetNeighborhoodKind(); // 0x5beaaf: the current neighbourhood's; 0 without one

    uint32_t mRefCount = 0; // +0x0c
    // Unused: nothing of the class writes or reads it after the constructor (0x5be26a).
    bool mUnidentified10 = false;
    Transition mTransition = Transition::kToLot; // +0x14
    // Unused: set by slot 4 of cITSWinProcTransitionScreen (cTSWinProcMain: 0x19 again), read by nothing in the class.
    uint32_t mUnidentified18 = 0x19;
    // DEVIATION(init): 0x5be26a leaves the window and its size as the memory was; OnAttached sets them.
    cIGZWin *mWindow = nullptr;                     // +0x1c: not counted
    cRZAutoRefCount<cIGZFont> mTitleFont;           // +0x20
    cRZAutoRefCount<cIGZFont> mTextFont;            // +0x24: the smaller one, also for a title that is too wide
    uint32_t mBackgroundColor = 0xff01233e;         // +0x28
    cRZAutoRefCount<cITSFamily> mFamily;            // +0x2c
    cRZAutoRefCount<cITSLotInfo> mLot;              // +0x30
    cRZAutoRefCount<cIGZWinText> mTextAbove;        // +0x34
    cRZAutoRefCount<cIGZWinText> mTitle;            // +0x38
    cRZAutoRefCount<cIGZWinText> mTextBelow;        // +0x3c
    cRZAutoRefCount<cIGZWinBitmap> mFamilyPicture;  // +0x40
    cRZAutoRefCount<cIGZWinBitmap> mPicture;        // +0x44
    int32_t mWidth = 0;                             // +0x48: the main window's
    int32_t mHeight = 0;                            // +0x4c
    cRZAutoRefCount<cITSWinReiaPlayer> mAnimation;  // +0x50
    uint32_t mStepCount = 0;                        // +0x54: load steps deferred so far
    uint32_t mAnimationPart = 0;                    // +0x58: how many parts of kFramesPerPart have been played
    uint32_t mTickCount = 0;                        // +0x5c: paints
    const uint32_t *mStepsOfParts;                  // +0x60: the step count each part waits for to be passed
    cRZAutoRefCount<cIGZMessage2> mDeferredStep;    // +0x64
    MessageIdSet mMessageIds;                       // +0x68
    // How the family travels, as GetVehiclePicture found it.
    bool mIsWalking = false;   // +0x70
    bool mIsByShuttle = false; // +0x71: the airport's
    bool mIsFlying = false;    // +0x72: a witch

private:
    // One for each transition.
    void ShowToLot();
    void ShowToCas();
    void ShowFromCas();
    void ShowToNeighborhood(bool isNew);
    void ShowToChooser();

    void AddText(cRZAutoRefCount<cIGZWinText> &text, cIGZFont *font);
    void AddChild(cIGZWin *child);
    void ShowWalk(uint32_t animationId, cIGZLegacyImage *image);
    void ShowJourney(uint32_t animationId); // by whatever the family travels
    void PostDeferredStep();
};
static_assert(sizeof(cTSWinProcLotIntro) == cTSWinProcLotIntro::kSize, "size");
static_assert(offsetof(cTSWinProcLotIntro, mRefCount) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcLotIntro, mTransition) == 0x14, "layout");
static_assert(offsetof(cTSWinProcLotIntro, mWindow) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcLotIntro, mBackgroundColor) == 0x28, "layout");
static_assert(offsetof(cTSWinProcLotIntro, mTextAbove) == 0x34, "layout");
static_assert(offsetof(cTSWinProcLotIntro, mPicture) == 0x44, "layout");
static_assert(offsetof(cTSWinProcLotIntro, mAnimation) == 0x50, "layout");
static_assert(offsetof(cTSWinProcLotIntro, mStepsOfParts) == 0x60, "layout");
static_assert(offsetof(cTSWinProcLotIntro, mDeferredStep) == 0x64, "layout");
static_assert(offsetof(cTSWinProcLotIntro, mMessageIds) == 0x68, "layout");
static_assert(offsetof(cTSWinProcLotIntro, mIsWalking) == 0x70, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcLotIntro_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotIntro_winproc_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotIntro_target_vftable;
inline const void *cTSWinProcLotIntro::OwnVTable() { return &ts2_cTSWinProcLotIntro_vftable; }
inline const void *cTSWinProcLotIntro::OwnWinProcVTable() { return &ts2_cTSWinProcLotIntro_winproc_vftable; }
inline const void *cTSWinProcLotIntro::OwnMessageTargetVTable() { return &ts2_cTSWinProcLotIntro_target_vftable; }
