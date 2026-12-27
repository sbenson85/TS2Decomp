#pragma once
#include "game/owned.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ui/cGZWinBMP.h"
#include "ui/cITSWinAnimatedBMP.h"

#include <cstddef>
#include <cstdint>

class cTSUIPropertyTable;

#pragma warning(push)
#pragma warning(disable : 4324) // padded for the stopwatch, which the game keeps on 8 bytes

// cTSWinAnimatedBMP (COM class 0x4d9ccdb1, 0x1e8 bytes; RVAs 1.18.0.187): a bitmap window that plays its image as an
// animation, with a sound at the start, one while it plays and one at the end. The UI script gives the parameters, either
// as properties of the window or in a child window of captions; they are read when they are first needed, and the image
// has to be there by then.
//   +0x000 cGZWinBMP: cGZWin (the game's vtable 0xde32cc), cIGZWinBitmap at +0xf8 (0xde3584)
//   +0x11c cITSWinAnimatedBMP (0xde35b8)
//
// Time runs in steps of one frame. A script may hold the first and the last frame for longer, so there are more steps than
// frames: mFirstHold steps, one for each frame, then the last frame's hold.
//
// A real class. The game makes one only through the COM factory, which is hooked, so every slot is in effect.
class cTSWinAnimatedBMP : public cGZWinBMP, public cITSWinAnimatedBMP {
public:
    static constexpr uint32_t kSize = 0x1e8;
    static constexpr uint32_t kOriginalVTable = 0xde32cc;
    static constexpr uint32_t kOriginalBitmapVTable = 0xde3584;
    static constexpr uint32_t kOriginalAnimationVTable = 0xde35b8;
    static const void *OwnVTable();
    static const void *OwnBitmapVTable();
    static const void *OwnAnimationVTable();

    static cITSWinAnimatedBMP *__cdecl Create(); // 0x62963d: the COM factory

    cTSWinAnimatedBMP();                    // 0x62948c
    ~cTSWinAnimatedBMP() noexcept override; // 0x62958f (deleting: slot 170, 0x6295f9)
    cTSWinAnimatedBMP(const cTSWinAnimatedBMP &) = delete;
    cTSWinAnimatedBMP &operator=(const cTSWinAnimatedBMP &) = delete;

    // cIGZUnknown, shared by the three faces.
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x629f5e
    uint32_t AddRef() override { return cGZWin::AddRef(); }
    uint32_t Release() override { return cGZWin::Release(); }

    // cGZWin
    bool Activate() override;                // slot 4, 0x629958
    bool OnTick(uint32_t interval) override; // slot 164, 0x629686

    // cITSWinAnimatedBMP
    void *GetWindow() override { return static_cast<cGZWin *>(this); }
    cIGZWinBitmap *GetBitmapFace() override { return this; }
    void SetFaceFlag(uint32_t mask, bool on) override;
    bool IsFaceFlagSet(uint32_t mask) override { return (mAnimationFlags & mask) != 0; }
    void SetMode(uint32_t mode) override;
    void SetFPS(uint32_t fps) override;
    uint32_t SetDuration(uint32_t duration) override { return mDuration = duration; }
    void SetDelayMs(uint32_t delay) override { mDelay = delay; }
    void SetFirstFrameHold(uint32_t time) override { mFirstFrameHold = time; }
    void SetLastFrameHold(uint32_t time) override { mLastFrameHold = time; }
    void SetStartFrameOffset(uint32_t frame) override { mStartFrameOffset = frame; }
    void SetLoopCount(uint32_t loops) override { mLoopCount = loops; }
    void SetFrameCount(uint32_t frames) override { mStepCount = frames; }
    void Start() override;
    void Stop() override;
    void SetStartSound(const char *name) override { mStartSound.FromChar(name); }
    void SetAnimationSound(const char *name) override { mAnimationSound.FromChar(name); }
    void SetEndSound(const char *name) override { mEndSound.FromChar(name); }
    bool IsRunning() override { return mWatch.IsRunning(); }
    uint32_t GetCurrentFrame() override { return mShownFrame; }
    uint32_t GetFrameCount() override { return mStepCount; }
    uint32_t GetAnimationDuration() override;

    uint32_t mMode = kStrip;                   // +0x120
    uint32_t mAnimationFlags = 0;              // +0x124: Flags
    uint32_t mShownFrame = 0xffffffff;         // +0x128: none yet
    uint32_t mFrameTime = 1000;                // +0x12c: milliseconds
    uint32_t mStartFrameOffset = 0;            // +0x130
    uint32_t mStartStep = 0;                   // +0x134
    uint32_t mStepCount = 0;                   // +0x138: the number of frames until the parameters are read
    uint32_t mFPS = 30;                        // +0x13c
    uint32_t mDuration = 0;                    // +0x140: 0 for no limit
    uint32_t mDelay = 0;                       // +0x144
    uint32_t mUnread = 0;                      // +0x148: unused: only the constructor (0x62951b) touches it
    uint32_t mLoopCount = 0;                   // +0x14c: 0 for no limit
    uint32_t mFirstFrameHold = 0;              // +0x150: milliseconds
    uint32_t mLastFrameHold = 0;               // +0x154
    cTSWinAnimatedBMP *mSoundPlayer = nullptr; // +0x158: this window, for StopUISounds
    uint32_t mFirstHold = 0;                   // +0x15c: steps the first frame is held for
    uint32_t mLastHoldStep = 0;                // +0x160: where the last frame's hold starts
    uint32_t mFrameCount = 0;                  // +0x164: the image's
    bool mParametersRead = false;              // +0x168
    bool mIsDelayed = false;                   // +0x169: the delay is not over
    alignas(8) cRZStopwatch mWatch;            // +0x170
    cRZString mStartSound;                     // +0x188
    cRZString mAnimationSound;                 // +0x1a8
    cRZString mEndSound;                       // +0x1c8

private:
    static uint32_t FrameTime(uint32_t fps);
    static uint32_t ParseMode(const cRZString &name); // 0x629923

    bool ReadAnimationParameters(); // 0x629970
    void ReadWindowProperties();
    void ReadPropertyTable(const cTSUIPropertyTable &table);
    void ShowStep(uint32_t step); // 0x62a03a

    uint32_t SoundPlayerId() const;
    void PlayStartSounds();
    void NotifyOwner(uint32_t message);
};
#pragma warning(pop)
static_assert(sizeof(cTSWinAnimatedBMP) == cTSWinAnimatedBMP::kSize, "size");
static_assert(offsetof(cTSWinAnimatedBMP, mMode) == 0x120, "layout");
static_assert(offsetof(cTSWinAnimatedBMP, mStepCount) == 0x138, "layout");
static_assert(offsetof(cTSWinAnimatedBMP, mLoopCount) == 0x14c, "layout");
static_assert(offsetof(cTSWinAnimatedBMP, mFrameCount) == 0x164, "layout");
static_assert(offsetof(cTSWinAnimatedBMP, mIsDelayed) == 0x169, "layout");
static_assert(offsetof(cTSWinAnimatedBMP, mWatch) == 0x170, "layout");
static_assert(offsetof(cTSWinAnimatedBMP, mStartSound) == 0x188, "layout");
static_assert(offsetof(cTSWinAnimatedBMP, mEndSound) == 0x1c8, "layout");

extern "C" const OwnedVTable ts2_cTSWinAnimatedBMP_vftable;
extern "C" const OwnedVTable ts2_cTSWinAnimatedBMP_bitmap_vftable;
extern "C" const OwnedVTable ts2_cTSWinAnimatedBMP_animation_vftable;
inline const void *cTSWinAnimatedBMP::OwnVTable() { return &ts2_cTSWinAnimatedBMP_vftable; }
inline const void *cTSWinAnimatedBMP::OwnBitmapVTable() { return &ts2_cTSWinAnimatedBMP_bitmap_vftable; }
inline const void *cTSWinAnimatedBMP::OwnAnimationVTable() { return &ts2_cTSWinAnimatedBMP_animation_vftable; }
