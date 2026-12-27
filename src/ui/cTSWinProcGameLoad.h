#pragma once
#include "game/owned.h"
#include "gz/cIGZFile.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinProc.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "sg/cVideoBroadcastChannel.h" // cIGZVideoDecoder
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cITSWinProcTransitionScreen.h"
#include "ui/cITSWinReiaPlayer.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;

#pragma warning(push)
#pragma warning(disable : 4324) // padded for the stopwatches, which the game keeps on 8 bytes

// cTSWinProcGameLoad (COM class 0x0cb52ea2, 0xc8 bytes; RVAs 1.18.0.187): the window procedure of the screens the game
// shows while it starts: a notice (one language only), the logo movie, the intro movie, which a click or a key skips, and
// the loading screen. The loading screen has a picture and an animation (a Reia movie) in front of a background, a
// copyright line and a bar at the bottom through which the tips scroll.
//
// cTSStartupController loads the game meanwhile, in steps. Once the loading screen stands, this posts the message the
// controller waits for before it goes on. While the screen is up the game state controller defers the load steps: each
// comes here as the message kMsgDeferredStep, which carries the message for the step. The procedure keeps that one until
// the next tip has scrolled in, then posts it, so that a tip is never held up by a step.
//   +0x00 cITSWinProcTransitionScreen (the game's vtable 0xdd90a8)
//   +0x04 cIGZWinProc (0xdd90c0)
//   +0x08 cIGZMessageTarget2 (0xdd90d8)
//
// A real class. The game makes one only through the COM factory, which is hooked, so every slot is in effect.
class cTSWinProcGameLoad : public cITSWinProcTransitionScreen, public cIGZWinProc, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0xc8;
    static constexpr uint32_t kClassId = 0x0cb52ea2;
    static constexpr uint32_t kOriginalVTable = 0xdd90a8;
    static constexpr uint32_t kOriginalWinProcVTable = 0xdd90c0;
    static constexpr uint32_t kOriginalMessageTargetVTable = 0xdd90d8;
    static const void *OwnVTable();
    static const void *OwnWinProcVTable();
    static const void *OwnMessageTargetVTable();

    // The deferred load step (cTSStartupController::kMsgDeferredStep): data 1 whether it was the last, and the message
    // to post when the next step may go ahead.
    static constexpr uint32_t kMsgDeferredStep = 0x6da2a629;
    static constexpr uint32_t kMsgMoviesOver = 0xeded3807;       // posted before the loading screen is built
    static constexpr uint32_t kMsgLoadingScreenUp = 0x4ce93d2d;  // cTSStartupController::kMsgRequestAnswered

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;

    enum class State : uint32_t {
        kFirstNotice = 0,
        kSecondNotice = 1,
        kStartLogo = 2,
        kLogo = 3,
        kOpenScript = 4, // nothing goes to this state
        kScript = 5,     // nor, but from it, to this one
        kStartIntro = 6,
        kIntro = 7,
        kBuildLoadingScreen = 8,
        kLoading = 9,
        kFinishAnimation = 10,
        kCloseAnimation = 11,
        kFadeOut = 12,
        kPauseAfterLogo = 13,
    };

    static cITSWinProcTransitionScreen *__cdecl Create(); // 0x5c0777: the COM factory

    cTSWinProcGameLoad();           // 0x5c014a
    ~cTSWinProcGameLoad() noexcept; // 0x5c0240
    cTSWinProcGameLoad(const cTSWinProcGameLoad &) = delete;
    cTSWinProcGameLoad &operator=(const cTSWinProcGameLoad &) = delete;

    // cIGZUnknown, shared by the three faces.
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5bead8 (folded with cTSWinProcLotIntro's)
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x15e520
    uint32_t Release() override;                             // slot 2, 0x5c0864

    // cITSWinProcTransitionScreen
    void SetTransition(uint32_t) override {}                                      // slot 3, folded 0x0300a0
    void UnidentifiedSlot4(uint32_t value) override { mUnidentified14 = value; } // slot 4, folded 0x20daf0

    // cIGZWinProc
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x5c06a6
    bool HandlesMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) override { return false; } // folded

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x5c041c: a load step is due

    // The messages; an argument without a name is not used.
    bool OnAttached(cIGZWin *window, const WindowMessage *); // 0x5c0b82
    bool OnDetached(cIGZWin *window, const WindowMessage *); // 0x5c0c89
    bool OnPainted(cIGZWin *window, const WindowMessage *);  // 0x5c21cf
    bool OnSkip(cIGZWin *, const WindowMessage *);           // 0x5c0d7a: a click or a key
    bool OnTick(cIGZWin *window);                            // 0x5c0d83: runs the state the screen is in
    // 0x5c1f6f: everything placed for the size of the main window, whatever area the window itself was given.
    bool Layout(cIGZWin *, const int32_t *area);

    // 0x5c089b: plays the movie file `name`, of the folders the game's options list, over the whole window, its shape
    // kept. False when there is none or it cannot be opened, though the (empty) movie window is there then.
    bool StartMovie(const cRZString &name, bool searchFirstFolders);
    void CloseMovie(); // 0x5c03a1

    // 0x5c07b2: the colour `fraction` of the way from one to the other.
    static uint32_t BlendColors(uint32_t from, uint32_t to, float fraction);

    uint32_t mRefCount = 0; // +0x0c
    // Unused: nothing of the class writes or reads it after the constructor (0x5c014a).
    bool mUnidentified10 = false;
    bool mSkips = false; // +0x11: the player asked for the movie to be skipped
    // Unused: set by slot 4 of cITSWinProcTransitionScreen, read by nothing in the class.
    uint32_t mUnidentified14 = 0x19;
    // DEVIATION(init): 0x5c014a leaves the window and its size as the memory was; OnAttached sets them.
    cIGZWin *mWindow = nullptr;                               // +0x18: not counted
    uint32_t mBackgroundColor = 0xff000000;                   // +0x1c: nothing is painted while its alpha is 0
    int32_t mWidth = 0;                                       // +0x20: the main window's
    int32_t mHeight = 0;                                      // +0x24
    cRZAutoRefCount<cIGZScriptableControlSet> mScript;        // +0x28
    cRZAutoRefCount<nTSSG::cIGZVideoDecoder> mMovie;          // +0x2c: also a window
    cRZAutoRefCount<cIGZFile> mMovieFile;                     // +0x30
    cRZAutoRefCount<cITSWinReiaPlayer> mAnimation;            // +0x34
    // Never set: a counted object the class only makes null (0x5c014a) and releases (0x5c0240).
    cRZAutoRefCount<cIGZUnknown> mUnidentified38;
    cRZAutoRefCount<cIGZWinBtn> mSkipButton;                  // +0x3c: as large as the window, over the intro movie
    cRZAutoRefCount<cIGZWinBitmap> mPicture;                  // +0x40
    cRZAutoRefCount<cIGZWinBitmap> mBackground;               // +0x44
    cRZAutoRefCount<cIGZWinFlatRect> mTipBar;                 // +0x48
    cRZAutoRefCount<cIGZWinText> mLastTip;                    // +0x4c: the one that scrolls out
    cRZAutoRefCount<cIGZWinText> mTip;                        // +0x50: the one that scrolls in
    cRZAutoRefCount<cIGZWinText> mCopyright;                  // +0x54
    uint32_t mStepCount = 0;                                  // +0x58: load steps deferred so far
    int32_t mTipIndex = 0;                                    // +0x5c
    uint32_t mTickCount = 0;                                  // +0x60: ticks and paints
    alignas(8) cRZStopwatch mScrollWatch;                     // +0x68: milliseconds, as the other two
    alignas(8) cRZStopwatch mTipWatch;                        // +0x80: since the tip, or the movie's fading, began
    alignas(8) cRZStopwatch mStateWatch;                      // +0x98: of the states that last a fixed time
    cRZAutoRefCount<cIGZMessage2> mDeferredStep;              // +0xb0
    int32_t mScrollOffset = 0;                                // +0xb4: pixels
    bool mIsLoaded = false;                                   // +0xb8: the last step came
    State mState = State::kFirstNotice;                       // +0xbc
    MessageIdSet mMessageIds;                                 // +0xc0

private:
    void ShowNotice();
    void OpenScript(cIGZWin *window);
    void StartIntro();
    void AddSkipButton();
    void BuildLoadingScreen();
    void AddImage(uint32_t imageId, cRZAutoRefCount<cIGZWinBitmap> &bitmap, bool isBlended);
    void AddAnimation();
    void AddTips();
    void AddCopyright();
    void AddChild(cIGZWin *child);

    // The two give whether the deferred load step may go ahead.
    bool ScrollTips();   // the tip is in place and the animation has come to its frame
    bool FadeMovieOut(); // the movie is gone
    void CloseAnimation(cIGZWin *window);
    void ShowNextTip();
    void PostDeferredStep();
    bool IsAnimationPlaying() const { return mAnimation && mAnimation->IsPlaying(); }
    bool HasStateLasted(uint32_t milliseconds); // starts to count in the first call
};
#pragma warning(pop)
static_assert(sizeof(cTSWinProcGameLoad) == cTSWinProcGameLoad::kSize, "size");
static_assert(offsetof(cTSWinProcGameLoad, mRefCount) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcGameLoad, mSkips) == 0x11, "layout");
static_assert(offsetof(cTSWinProcGameLoad, mWindow) == 0x18, "layout");
static_assert(offsetof(cTSWinProcGameLoad, mScript) == 0x28, "layout");
static_assert(offsetof(cTSWinProcGameLoad, mCopyright) == 0x54, "layout");
static_assert(offsetof(cTSWinProcGameLoad, mScrollWatch) == 0x68, "layout");
static_assert(offsetof(cTSWinProcGameLoad, mTipWatch) == 0x80, "layout");
static_assert(offsetof(cTSWinProcGameLoad, mStateWatch) == 0x98, "layout");
static_assert(offsetof(cTSWinProcGameLoad, mDeferredStep) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcGameLoad, mIsLoaded) == 0xb8, "layout");
static_assert(offsetof(cTSWinProcGameLoad, mState) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcGameLoad, mMessageIds) == 0xc0, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcGameLoad_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGameLoad_winproc_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGameLoad_target_vftable;
inline const void *cTSWinProcGameLoad::OwnVTable() { return &ts2_cTSWinProcGameLoad_vftable; }
inline const void *cTSWinProcGameLoad::OwnWinProcVTable() { return &ts2_cTSWinProcGameLoad_winproc_vftable; }
inline const void *cTSWinProcGameLoad::OwnMessageTargetVTable() { return &ts2_cTSWinProcGameLoad_target_vftable; }
