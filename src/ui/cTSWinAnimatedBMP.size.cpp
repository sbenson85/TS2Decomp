#include "ui/cTSWinAnimatedBMP.h"

#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "ui/FamilyTreeParts.h" // GetWindowUint32
#include "ui/UIPropertyReaders.h"
#include "ui/UIQueries.h"
#include "ui/UISounds.h"
#include "ui/cTSUICommandManager.h" // IsWindowVisibleInHierarchy
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIWinListBox.h" // GetNumericProperty

#include <bit>
#include <cstdlib>

#pragma comment(linker, "/alternatename:_ts2_cTSWinAnimatedBMP_vftable=??_7cTSWinAnimatedBMP@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinAnimatedBMP_bitmap_vftable=??_7cTSWinAnimatedBMP@@6BcGZWinBMPFaceBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinAnimatedBMP_animation_vftable=??_7cTSWinAnimatedBMP@@6B@")

namespace {

constexpr int32_t kStopwatchMilliseconds = 4;
constexpr float kMillisecondsPerSecond = 1000.0f;

constexpr uint32_t kWhite = 0xffffff; // a tint: the image's own colours
constexpr float kOpaque = 255.0f;

constexpr uint32_t kNobody = 0; // for a sound that nothing stops

// The parameters as properties of the window.
constexpr uint32_t kTypeProperty = 0x3004597;
constexpr uint32_t kFrameRateProperty = 0x300f9a4;
constexpr uint32_t kDurationProperty = 0x300f9a9;
constexpr uint32_t kLoopCountProperty = 0x300f9ac;
constexpr uint32_t kDelayProperty = 0x3004589;
constexpr uint32_t kFirstFrameHoldProperty = 0x300458d;
constexpr uint32_t kLastFrameHoldProperty = 0x3004590;
constexpr uint32_t kStartSoundProperty = 0x3004594;
constexpr uint32_t kAnimationSoundProperty = 0x3004595;
constexpr uint32_t kEndSoundProperty = 0x3004596;
constexpr uint32_t kFrameCountProperty = 0x300459a;
constexpr uint32_t kStartFrameOffsetProperty = 0x300459b;
constexpr uint32_t kRandomStartProperty = 0x300ec32;
constexpr uint32_t kPingPongProperty = 0x3004593;
constexpr uint32_t kHideWhenDoneProperty = 0x3004598;
constexpr uint32_t kReversedProperty = 0x3004599;

// The child window whose own children's captions hold the parameters.
constexpr uint32_t kPropertyTableWindow = 0x8d9df6d4;

void ReadNumber(const cTSUIPropertyTable &table, const char *key, uint32_t *value)
{
    cTSUIWinListBoxAdapters::GetNumericProperty(const_cast<cTSUIPropertyTable *>(&table), nullptr, key, value);
}

void PlayIfNamed(const cRZString &sound, uint32_t player)
{
    if (sound.Strlen() != 0) PlayUISound(sound.ToChar(), player);
}

} // namespace

// ---- life cycle ----

// 0x62963d
cITSWinAnimatedBMP *__cdecl cTSWinAnimatedBMP::Create() { return new cTSWinAnimatedBMP; }

// 0x62948c (DEVIATION(init): the original leaves mSoundPlayer unset until the parameters are read)
cTSWinAnimatedBMP::cTSWinAnimatedBMP() { mWatch.Construct(kStopwatchMilliseconds); }

// 0x62958f
cTSWinAnimatedBMP::~cTSWinAnimatedBMP() noexcept {}

// 0x629f5e
bool cTSWinAnimatedBMP::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinAnimatedBMP::kIid) return cGZWinBMP::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinAnimatedBMP *>(this);
    AddRef();
    return true;
}

// 0x629958
bool cTSWinAnimatedBMP::Activate() { return IsActivated() || cGZWinBMP::Activate(); }

// ---- parameters ----

// The frames of a rate of more than 1000 would last no time.
uint32_t cTSWinAnimatedBMP::FrameTime(uint32_t fps)
{
    return static_cast<uint32_t>(kMillisecondsPerSecond / static_cast<float>(fps));
}

// 0x629923
uint32_t cTSWinAnimatedBMP::ParseMode(const cRZString &name)
{
    if (name.IsEqual("kAlphaFade", false)) return kAlphaFade;
    return name.IsEqual("kPixelStrip", false) ? kPixelStrip : kStrip;
}

// 0x629fbf
void cTSWinAnimatedBMP::SetFaceFlag(uint32_t mask, bool on)
{
    mAnimationFlags = on ? mAnimationFlags | mask : mAnimationFlags & ~mask;
}

// 0x629fe8
void cTSWinAnimatedBMP::SetMode(uint32_t mode)
{
    mMode = mode;
    if (mode == kAlphaFade) {
        SetFlag(kFlagTinted, 1u);
        SetFlag(kFlagBlended, 1u);
    } else if (mode == kStrip) {
        cIGZWinBitmap *const bitmap = this;
        bitmap->SetFlag(cIGZWinBitmap::kFlagEdgeImage, false);
        bitmap->SetFlag(cIGZWinBitmap::kFlagImageRect, true);
    }
}

// 0x62a180
void cTSWinAnimatedBMP::SetFPS(uint32_t fps)
{
    mFPS = fps;
    if (fps != 0) mFrameTime = FrameTime(fps);
}

// 0x629970: reads the parameters once; false while there is nothing to animate.
// ORIGINAL-BUG: a rate of more than 1000 frames a second makes the frame time 0, by which this then divides.
bool cTSWinAnimatedBMP::ReadAnimationParameters()
{
    if (mParametersRead || !mImage || GetWidth() == 0) return mParametersRead;

    ReadWindowProperties();
    for (cIGZWin *window = this; window; window = As<cIGZWin>(window->GetParent())) {
        if (ifaces::cIGZWin *const parameters = window->GetChildWindowFromID(kPropertyTableWindow)) {
            cTSUIPropertyTable table;
            if (table.LoadFromWindow(As<cIGZWin>(parameters))) ReadPropertyTable(table);
            break;
        }
    }

    if (mFPS != 0) mFrameTime = FrameTime(mFPS);
    mFrameCount = mStepCount;
    uint32_t firstHold = mFirstFrameHold / mFrameTime;
    uint32_t lastHold = mLastFrameHold / mFrameTime;
    if (IsFaceFlagSet(kPingPong)) { // which comes by each end twice
        firstHold /= 2;
        lastHold /= 2;
    }
    mFirstHold = firstHold;
    mStepCount += firstHold + lastHold;
    mLastHoldStep = mStepCount - lastHold;
    mParametersRead = true;
    return true;
}

__forceinline void cTSWinAnimatedBMP::ReadWindowProperties()
{
    ifaces::cIGZWin *const window = As<ifaces::cIGZWin>(static_cast<cIGZWin *>(this));

    cRZString type;
    GetWindowTextProperty(window, kTypeProperty, type);
    SetMode(ParseMode(type));
    if (mMode == kStrip) {
        mStepCount = static_cast<uint32_t>(mImage->GetWidth()) / static_cast<uint32_t>(GetWidth());
    } else if (mMode == kAlphaFade) {
        mFPS = 2;
        mStepCount = 2;
        mLoopCount = 1;
    }
    mSoundPlayer = this;

    using family_tree::GetWindowUint32;
    GetWindowUint32(window, kFrameRateProperty, &mFPS);
    GetWindowUint32(window, kDurationProperty, &mDuration);
    GetWindowUint32(window, kLoopCountProperty, &mLoopCount);
    GetWindowUint32(window, kDelayProperty, &mDelay);
    GetWindowUint32(window, kFirstFrameHoldProperty, &mFirstFrameHold);
    GetWindowUint32(window, kLastFrameHoldProperty, &mLastFrameHold);
    GetWindowTextProperty(window, kStartSoundProperty, mStartSound);
    GetWindowTextProperty(window, kAnimationSoundProperty, mAnimationSound);
    GetWindowTextProperty(window, kEndSoundProperty, mEndSound);
    GetWindowUint32(window, kFrameCountProperty, &mStepCount);
    GetWindowUint32(window, kStartFrameOffsetProperty, &mStartFrameOffset);

    bool on;
    if (GetWindowFlagProperty(window, kRandomStartProperty, &on)) SetFaceFlag(kRandomStart, on);
    if (GetWindowFlagProperty(window, kPingPongProperty, &on)) SetFaceFlag(kPingPong, on);
    if (GetWindowFlagProperty(window, kHideWhenDoneProperty, &on)) SetFaceFlag(kHideWhenDone, on);
    if (GetWindowFlagProperty(window, kReversedProperty, &on)) SetFaceFlag(kReversed, on);
}

__forceinline void cTSWinAnimatedBMP::ReadPropertyTable(const cTSUIPropertyTable &table)
{
    ReadNumber(table, "kFrameRate", &mFPS);
    ReadNumber(table, "kDuration", &mDuration);
    ReadNumber(table, "kLoopCount", &mLoopCount);
    ReadNumber(table, "kDelay", &mDelay);
    ReadNumber(table, "kFirstFrameHold", &mFirstFrameHold);
    ReadNumber(table, "kLastFrameHold", &mLastFrameHold);
    GetTextProperty(table, "kStartSound", mStartSound);
    GetTextProperty(table, "kAnimationSound", mAnimationSound);
    GetTextProperty(table, "kEndSound", mEndSound);
    ReadNumber(table, "kFrameCount", &mStepCount);
    ReadNumber(table, "kStartFrameOffset", &mStartFrameOffset);

    bool on;
    if (GetFlagProperty(table, "kRandomStartFrame", on)) SetFaceFlag(kRandomStart, on);
    if (GetFlagProperty(table, "kPingPong", on)) SetFaceFlag(kPingPong, on);
    if (GetFlagProperty(table, "kHideWhenDone", on)) SetFaceFlag(kHideWhenDone, on);

    cRZString type;
    if (GetTextProperty(table, "kType", type)) SetMode(ParseMode(type));
}

// 0x62990c
uint32_t cTSWinAnimatedBMP::GetAnimationDuration()
{
    ReadAnimationParameters();
    return mFrameCount * mFrameTime;
}

// ---- playing ----

uint32_t cTSWinAnimatedBMP::SoundPlayerId() const { return std::bit_cast<uint32_t>(mSoundPlayer); }

__forceinline void cTSWinAnimatedBMP::NotifyOwner(uint32_t message)
{
    PostWindowMessageWords(reinterpret_cast<cIGZWin *>(mUserData), message, GetID(), 0, 0);
}

__forceinline void cTSWinAnimatedBMP::PlayStartSounds()
{
    PlayIfNamed(mStartSound, kNobody);
    PlayIfNamed(mAnimationSound, SoundPlayerId());
    NotifyOwner(kMsgStarted);
}

// 0x62a03a: shows the frame that `step` falls on.
void cTSWinAnimatedBMP::ShowStep(uint32_t step)
{
    uint32_t frame = 0;
    if (step > mFirstHold) frame = step < mLastHoldStep ? step - mFirstHold : mFrameCount - 1;
    if (frame == mShownFrame) return;
    mShownFrame = frame;

    if (IsFaceFlagSet(kReversed)) frame = mFrameCount - frame - 1;
    if (mMode == kStrip) {
        mImageRect.left = GetWidth() * static_cast<int32_t>(frame);
        mImageRect.right = GetWidth() + mImageRect.left;
    } else if (mMode == kAlphaFade) {
        const float alpha = static_cast<float>(frame) / static_cast<float>(mFrameCount - 1) * kOpaque;
        SetTag(static_cast<uint32_t>(alpha) << 24 | kWhite);
    }
    Invalidate();
}

// 0x629e6e
void cTSWinAnimatedBMP::Start()
{
    if (!ReadAnimationParameters() || mFrameCount <= 1) return;

    const uint32_t firstStep =
        IsFaceFlagSet(kRandomStart) ? mFirstHold + static_cast<uint32_t>(std::rand()) % mFrameCount : mFirstHold;
    mStartStep = firstStep + mStartFrameOffset;
    ShowStep(mStartStep);
    mWatch.Restart();
    SetVisible(1);
    if (mDelay == 0) {
        mIsDelayed = false;
        PlayStartSounds();
    } else {
        mIsDelayed = true;
    }
    SetFlag(kFlagTimerWindow, 1u);
}

// 0x62a1fc
void cTSWinAnimatedBMP::Stop()
{
    if (!ReadAnimationParameters()) return;
    if (mWatch.IsRunning()) {
        mWatch.Stop();
        ShowStep(mStartStep);
        if (mAnimationSound.Strlen() != 0) StopUISounds(SoundPlayerId());
        SetFlag(kFlagTimerWindow, 0u);
    }
    if (IsFaceFlagSet(kHideWhenDone)) Hide();
}

// 0x629686
bool cTSWinAnimatedBMP::OnTick(uint32_t)
{
    if (!mWatch.IsRunning()) return true;
    if (!IsWindowVisibleInHierarchy(this)) {
        Stop();
        return true;
    }

    uint32_t elapsed = mWatch.Elapsed();
    if (mIsDelayed) {
        if (elapsed <= mDelay) return true;
        mIsDelayed = false;
        PlayStartSounds();
    }
    elapsed -= mDelay;

    bool done = false;
    if (mDuration != 0 && elapsed >= mDuration) {
        elapsed = mDuration;
        done = true;
    }

    const uint32_t steps = elapsed / mFrameTime + mStartStep;
    uint32_t step = steps % mStepCount;
    uint32_t loops = steps / mStepCount;
    uint32_t leg = 0; // of a ping-pong animation: the odd ones run backward
    uint32_t shownLeg = 0;
    if (IsFaceFlagSet(kPingPong)) {
        const uint32_t legLength = mStepCount - 1;
        shownLeg = mShownFrame / legLength;
        leg = steps / legLength;
        step = steps % legLength;
        if (leg & 1) step = mStepCount - step - 1;
        loops = leg / 2;
    }
    if (mLoopCount != 0 && loops >= mLoopCount) {
        step = IsFaceFlagSet(kPingPong) ? mStartStep : mLastHoldStep;
        done = true;
    }
    ShowStep(step);

    if (!done) {
        // ORIGINAL-BUG: meant to tell when the animation turns around, but the frame shown last is always within the first
        // leg or at its end, so from the second leg on this goes out at almost every tick.
        if (shownLeg != leg) NotifyOwner(kMsgNextFrame);
        return true;
    }
    NotifyOwner(kMsgFinished);
    mWatch.Stop();
    PlayIfNamed(mEndSound, kNobody);
    if (mAnimationSound.Strlen() != 0) StopUISounds(SoundPlayerId());
    if (IsFaceFlagSet(kHideWhenDone)) Hide();
    SetFlag(kFlagTimerWindow, 0u);
    return true;
}
