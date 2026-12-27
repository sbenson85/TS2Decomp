// cTSWinProcStepFillBar (src/ui/cTSWinProcStepFillBar.h). Built /O1 as the game's.
#include "ui/cTSWinProcStepFillBar.h"

#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ui/FamilyTreeParts.h"  // DeliverNewMessage
#include "ui/LivePanelHelpers.h" // SetStopwatchMode
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h" // ApplyAlphaMask
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIThumbnailService.h" // CopyBuffer

#include <algorithm>
#include <cmath>

#pragma comment(linker, "/alternatename:_cTSWinProcStepFillBar_Constructor=??0cTSWinProcStepFillBar@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcStepFillBar_Destructor=??1cTSWinProcStepFillBar@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcStepFillBar_vftable=??_7cTSWinProcStepFillBar@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcStepFillBar_bar_vftable=??_7cTSWinProcStepFillBar@@6BcITSWinProcStepFillBar@@@")

namespace {

constexpr int32_t kButtonClicked = 0x287259f6; // WindowMessage::kCommand, param1; param2 is the button
constexpr int32_t kStopwatchMilliseconds = 4;
constexpr uint32_t kPatternPixelTime = 33;
constexpr uint32_t kLockForDrawing = 0x8010;
constexpr char kAnimationDuration[] = "kAnimationDuration";

// cIGZWin::SetFlag
constexpr uint32_t kFlagVisible = 0x1;
constexpr uint32_t kTimerWindowFlag = 0x2000;      // cGZWin::kFlagTimerWindow, for the bar's own window

int32_t FloorToInt(float value) { return static_cast<int32_t>(std::floor(value)); }

cIGZWin *WindowOf(const cRZAutoRefCount<cIGZWinBitmap> &bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

ifaces::cIGZWinMgr *ManagerOf(ifaces::cIGZWin *window) { return As<ifaces::cIGZWinMgr>(window->GetWinMgr()); }

} // namespace

float __cdecl ScaleBetweenRanges(float value, float fromMin, float fromMax, float toMin, float toMax)
{
    return (toMax - toMin) / (fromMax - fromMin) * (value - fromMin) + toMin;
}

cITSWinProcStepFillBar *__cdecl cTSWinProcStepFillBar::Create() { return new cTSWinProcStepFillBar; }

cTSWinProcStepFillBar::cTSWinProcStepFillBar() { mAnimationWatch.Construct(kStopwatchMilliseconds); }

cTSWinProcStepFillBar::~cTSWinProcStepFillBar() noexcept {}

bool cTSWinProcStepFillBar::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid && riid != cITSWinProcStepFillBar::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcStepFillBar *>(this);
    AddRef();
    return true;
}

ifaces::cIGZWin *cTSWinProcStepFillBar::GetWindow() { return As<ifaces::cIGZWin>(mWindow); }

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcStepFillBar::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->SetFlag(kTimerWindowFlag, true);

    if (mWindow->GetChildInterface(kBar, cIGZWinBitmap::kIID, mBar.AsPPVoid())) {
        // The picture stays in its place in the bar when the filled part doesn't start at the bar's own origin.
        const bool isFromFarEnd = mStyle == kFromBottom || mStyle == kFromRight;
        mBar->SetFlag(isFromFarEnd ? cIGZWinBitmap::kFlagOffsetImageRect : cIGZWinBitmap::kFlagImageRect, true);
        if (mBar->GetImage(cIGZBuffer::kIid, mImage.AsPPVoid())) {
            mBar->GetImageRect(&mFilledArea.left);
            const auto loadPattern = [this](uint32_t control, cRZAutoRefCount<cIGZBuffer> &pattern) {
                cRZAutoRefCount<cIGZWinBitmap> bitmap;
                if (!mWindow->GetChildInterface(control, cIGZWinBitmap::kIID, bitmap.AsPPVoid())) return;
                bitmap->GetImage(cIGZBuffer::kIid, pattern.AsPPVoid());
            };
            loadPattern(kRisingPattern, mRisingPattern);
            loadPattern(kFallingPattern, mFallingPattern);
            CopyImageForAnimation();
        }
    }

    if (mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid())) {
        mButton->GetWindow()->SetFlag(kFlagVisible, mFlags & kShowButton);
        mButtonLeft = mButton->GetWindow()->GetLeft();
        mButtonTop = mButton->GetWindow()->GetTop();
    }

    SetStopwatchMode(&mAnimationWatch, kStopwatchMilliseconds);
    mPatternPixelTime = kPatternPixelTime;
    return true;
}

bool cTSWinProcStepFillBar::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mHostWindow = nullptr;
    mBar = nullptr;
    mButton = nullptr;
    mImage = nullptr;
    mAnimationImage = nullptr;
    mRisingPattern = nullptr;
    mFallingPattern = nullptr;
    return true;
}

// The two buttons beside the bar.
// ORIGINAL-BUG: 0x624391 adds the size of a step to a position in pixels, so that the value of a bar shorter than its
// range goes on by more than a step, and that of a longer one by less.
bool cTSWinProcStepFillBar::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kCommand && message->param1 == kButtonClicked) {
        const uint32_t button = message->param2;
        int32_t distance = 0;
        if (button <= kLessButton) distance = -StepSize();
        else if (button == kMoreButton) distance = StepSize();

        int32_t value = mValue;
        if (mBar && (mOrientation == kHorizontal || mOrientation == kVertical)) {
            const int32_t length = BarLength();
            value = static_cast<int32_t>(ValueAtPosition(PositionOf(mValue, length) + distance, length));
        }
        SetValue(value, true, false);
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcStepFillBar::OnMouseDown(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t)
{
    if (!mEditable || !mBar) return true;
    window->ConvertPointTo(mWindow, &x, &y);
    if (mButton) {
        int32_t value = ValueAtPoint(x, y);
        if ((mFlags & kClickLowers) && value == mValue && mStepCount != mMax) value -= StepSize();
        SetValue(value, true, false);
    }
    ManagerOf(window)->SetCapture(mWindow);
    return true;
}

bool cTSWinProcStepFillBar::OnMouseMove(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t)
{
    window->ConvertPointTo(mWindow, &x, &y);
    const int32_t value = ValueAtPoint(x, y);
    if (ManagerOf(window)->GetCapture() == mWindow) SetValue(value, true, false);
    else MoveButton(value, true);
    return true;
}

bool cTSWinProcStepFillBar::OnMouseUp(ifaces::cIGZWin *window, int32_t, int32_t, uint32_t)
{
    ManagerOf(window)->ReleaseCapture(window);
    NotifyHost(kDragEnded, 0);
    return true;
}

bool cTSWinProcStepFillBar::OnMouseEnter(ifaces::cIGZWin *window, int32_t param1)
{
    if (As<cIGZWin>(window) == mWindow && mButton && mBar) {
        if (ifaces::cIGZWinMgr *const manager = mWindow->GetWinMgr()) {
            int32_t x, y;
            manager->GetCursorPosIn(mWindow, &x, &y);
            MoveButton(ValueAtPoint(x, y), true);
        }
    }
    return cRZWinProc4::OnMouseEnter(window, param1);
}

bool cTSWinProcStepFillBar::OnMouseExit(ifaces::cIGZWin *window, int32_t param1)
{
    if (As<cIGZWin>(window) == mWindow) ResetButton();
    return cRZWinProc4::OnMouseExit(window, param1);
}

bool cTSWinProcStepFillBar::OnTick(ifaces::cIGZWin *)
{
    if (!mAnimationWatch.IsRunning()) return true;

    const uint32_t elapsed = mAnimationWatch.Elapsed();
    if (elapsed > mAnimationTime) {
        mAnimationWatch.Stop();
        ShowFilledPart(mValue, 0, 0.0f);
        SelectImage(mImage.Get());
    } else {
        ShowFilledPart(mAnimationStart, mValue, static_cast<float>(elapsed) / static_cast<float>(mAnimationTime));
        DrawPattern(elapsed / mPatternPixelTime, mValue < mAnimationStart);
    }
    return true;
}

// ---- the settings ----------------------------------------------------------------------------------------------------

void cTSWinProcStepFillBar::SetMin(int32_t value)
{
    mMin = value;
    mLowerLimit = value;
}

void cTSWinProcStepFillBar::SetMax(int32_t value)
{
    mMax = value;
    mUpperLimit = value;
}

void cTSWinProcStepFillBar::SetUpperLimit(int32_t value) { mUpperLimit = std::min(value, mMax); }
void cTSWinProcStepFillBar::SetLowerLimit(int32_t value) { mLowerLimit = std::max(value, mMin); }
void cTSWinProcStepFillBar::SetStep(int32_t step) { mStepCount = std::max(step, 1); }

void cTSWinProcStepFillBar::SetFlags(uint32_t flags)
{
    mFlags = flags;
    if (mButton) mButton->GetWindow()->SetFlag(kFlagVisible, flags & kShowButton);
}

bool cTSWinProcStepFillBar::SetImage(cIGZBuffer *image)
{
    if (!mWindow || !image || !mBar) return false;
    mImage = image;
    mFilledArea = *image->GetBoundsPtr();
    SelectImage(image);

    const int32_t width = mFilledArea.right - mFilledArea.left;
    const int32_t height = mFilledArea.bottom - mFilledArea.top;
    WindowOf(mBar)->SetArea(0, 0, width, height);
    mWindow->SetWidth(width);
    mWindow->SetHeight(height);

    CopyImageForAnimation();
    mDrawn = false;
    return true;
}

void cTSWinProcStepFillBar::LoadProperties()
{
    if (mPropertiesLoaded) return;
    if (mWindow) {
        if (cIGZWin *const properties = As<cIGZWin>(mWindow->GetChildWindowFromID(kProperties))) {
            cTSUIPropertyTable table;
            if (table.LoadFromWindow(properties) && table.Has(kAnimationDuration))
                mAnimationTime = table.GetNumber(kAnimationDuration, false);
        }
    }
    mPropertiesLoaded = true;
}

// ---- the value -------------------------------------------------------------------------------------------------------

void cTSWinProcStepFillBar::SetValue(int32_t value, bool notify, bool animate)
{
    LoadProperties();
    if (value < mLowerLimit) {
        if (notify) NotifyHost(kValueOutOfLimits, value);
        value = mLowerLimit;
    }
    if (value > mUpperLimit) {
        if (notify) NotifyHost(kValueOutOfLimits, value);
        value = mUpperLimit;
    }
    // ORIGINAL-BUG: 0x6250cd rounds towards 0, not towards the minimum: with a minimum above 0 that isn't a whole number of
    // steps the value can end up below it, and such a bar is drawn full (ShowFilledPart).
    if (StepSize() != 0) value -= value % StepSize();

    if (mValue != value || !mDrawn) {
        const bool animates = animate && mAnimationTime != 0 && mDrawn;
        if (animates) {
            if (mAnimationWatch.IsRunning()) {
                // Goes on from where the filled part is now.
                const float fraction =
                    static_cast<float>(mAnimationWatch.Elapsed()) / static_cast<float>(mAnimationTime);
                mAnimationStart += FloorToInt(static_cast<float>(mValue - mAnimationStart) * fraction);
            } else {
                mValue = std::min(std::max(mValue, mLowerLimit), mUpperLimit);
                mAnimationStart = mValue;
                SelectImage(mAnimationImage ? mAnimationImage.Get() : mImage.Get());
            }
            mAnimationWatch.Restart();
        } else {
            ShowFilledPart(value, 0, 0.0f);
            SelectImage(mImage.Get());
            mAnimationWatch.Stop();
        }

        mValue = value;
        mChanged = true;
        mDrawn = true;
        ResetButton();
        if (notify) NotifyHost(kValueChanged, 0);
        if (animates) OnTick(As<ifaces::cIGZWin>(mWindow));
    }

    if (mWindow) {
        if (ifaces::cIGZWin *const less = mWindow->GetChildWindowFromID(kLessButton))
            less->SetFlag(kFlagVisible, mValue > mLowerLimit);
        if (ifaces::cIGZWin *const more = mWindow->GetChildWindowFromID(kMoreButton))
            more->SetFlag(kFlagVisible, mValue < mUpperLimit);
    }
}

void cTSWinProcStepFillBar::NotifyHost(Notification what, int32_t value)
{
    if (!mHostWindow) return;
    cITSWinProcStepFillBar *const bar = this;
    family_tree::DeliverNewMessage(mHostWindow, WindowMessage::kCommand, what, reinterpret_cast<uint32_t>(bar),
                                   static_cast<uint32_t>(value));
}

// ---- values and pixels -----------------------------------------------------------------------------------------------

int32_t cTSWinProcStepFillBar::BarLength() const
{
    return mOrientation == kHorizontal ? WindowOf(mBar)->GetWidth() : WindowOf(mBar)->GetHeight();
}

float cTSWinProcStepFillBar::PositionOf(int32_t value, int32_t length) const
{
    return ScaleBetweenRanges(static_cast<float>(value), static_cast<float>(mMin), static_cast<float>(mMax), 0.0f,
                              static_cast<float>(length));
}

float cTSWinProcStepFillBar::ValueAtPosition(float position, int32_t length) const
{
    return ScaleBetweenRanges(position, 0.0f, static_cast<float>(length), static_cast<float>(mMin),
                              static_cast<float>(mMax));
}

// The value under a point of the bar's window, rounded up to a whole step.
// ORIGINAL-BUG: 0x624100 mirrors the value of a bar that fills from the right but not that of one that fills from the
// bottom.
int32_t cTSWinProcStepFillBar::ValueAtPoint(int32_t x, int32_t y) const
{
    if (!mWindow || !mBar) return 0;
    if (mOrientation != kHorizontal && mOrientation != kVertical) return 0;

    cIGZWin *const bar = WindowOf(mBar);
    const int32_t position = mOrientation == kHorizontal
        ? std::min(std::max(x, bar->GetLeft()), bar->GetRight()) - bar->GetLeft()
        : std::min(std::max(y, bar->GetTop()), bar->GetBottom()) - bar->GetTop();

    int32_t value = static_cast<int32_t>(ValueAtPosition(static_cast<float>(position), BarLength()));
    if (const int32_t rest = value % StepSize()) value += StepSize() - rest;
    return mOrientation == kHorizontal && mStyle == kFromRight ? mMax - value : value;
}

// ---- the picture -----------------------------------------------------------------------------------------------------

void cTSWinProcStepFillBar::SelectImage(cIGZBuffer *image)
{
    if (!mBar) return;
    mBar->SetImage(As<cIGZLegacyImage>(image));
    mBar->SetImageRect(&mFilledArea.left);
}

void cTSWinProcStepFillBar::CopyImageForAnimation()
{
    if (!mRisingPattern && !mFallingPattern) return;
    ui_image::CopyBuffer(mImage.Get(), cIGZBuffer::kIid, mAnimationImage.AsPPVoid());
}

void cTSWinProcStepFillBar::ShowFilledPart(int32_t from, int32_t to, float fraction)
{
    if (!mWindow || !mBar) return;
    mBar->GetImageRect(&mFilledArea.left);
    if (mOrientation == kHorizontal || mOrientation == kVertical) {
        const int32_t length = BarLength();
        const float start = PositionOf(from, length);
        const float end = PositionOf(to, length);
        int32_t filled = FloorToInt(fraction == 1.0f ? end : (end - start) * fraction + start);
        // A full bar leaves its last pixel empty; a position below 0 counts as one past the end.
        if (static_cast<uint32_t>(filled) >= static_cast<uint32_t>(length)) filled = length - 1;

        if (mOrientation == kHorizontal) {
            if (mStyle == kFromRight) mFilledArea.left = mFilledArea.right - filled;
            else mFilledArea.right = mFilledArea.left + filled;
        } else {
            if (mStyle == kFromBottom) mFilledArea.top = mFilledArea.bottom - filled;
            else mFilledArea.bottom = mFilledArea.top + filled;
        }
    }
    mBar->SetImageRect(&mFilledArea.left);
    WindowOf(mBar)->Invalidate();
}

// Repeats the pattern's row (or column) `offset` pixels on over the whole animation image, so that the pattern seems to
// run across the bar; then gives the image the shape of the filled bar again.
void cTSWinProcStepFillBar::DrawPattern(uint32_t offset, bool falling)
{
    if (!mAnimationImage) return;
    cIGZBuffer *const pattern = falling && mFallingPattern ? mFallingPattern.Get() : mRisingPattern.Get();
    if (pattern && mAnimationImage->Lock(kLockForDrawing)) {
        const auto lineOf = [offset, falling](uint32_t count) {
            const uint32_t line = offset % count;
            return static_cast<int32_t>(falling && line != 0 ? count - line : line);
        };
        const int32_t width = static_cast<int32_t>(pattern->GetWidth());
        const int32_t height = static_cast<int32_t>(pattern->GetHeight());
        if (mOrientation == kHorizontal) {
            const int32_t row = lineOf(height);
            const cGZRect source = {0, row, width, row + 1};
            const int32_t rows = static_cast<int32_t>(mAnimationImage->GetHeight());
            for (int32_t y = 0; y < rows; ++y) {
                const cGZRect target = {0, y, width, y + 1};
                mAnimationImage->Blt(pattern, &source, &target, nullptr);
            }
        } else if (mOrientation == kVertical) {
            const int32_t column = lineOf(width);
            const cGZRect source = {column, 0, column + 1, height};
            const int32_t columns = static_cast<int32_t>(mAnimationImage->GetWidth());
            for (int32_t x = 0; x < columns; ++x) {
                const cGZRect target = {x, 0, x + 1, height};
                mAnimationImage->Blt(pattern, &source, &target, nullptr);
            }
        }
        mAnimationImage->Unlock(kLockForDrawing);
    }
    if (mImage) ui_image::ApplyAlphaMask(mImage.Get(), mAnimationImage.Get());
}

// ---- the button ------------------------------------------------------------------------------------------------------

void cTSWinProcStepFillBar::MoveButton(int32_t value, bool pointedAt)
{
    if (!mButton || !mBar) return;
    if (mFlags & kKeepInLimits) value = std::min(std::max(value, mLowerLimit), mUpperLimit);
    NotifyHost(kValuePointedAt, value);

    int32_t x = 0, y = 0;
    if (mOrientation == kHorizontal || mOrientation == kVertical) {
        // DEVIATION(ub-fix): 0x624697 rounds with arithmetic on the float's bits, which puts the button of a bar with an
        // empty range at a place far off; floor puts it at another.
        const int32_t length = BarLength();
        const int32_t position = FloorToInt(PositionOf(value, length));
        if (mOrientation == kHorizontal) {
            if (mStyle == kFromLeft) x = position;
            else if (mStyle == kFromRight) x = length - position;
        } else {
            if (mStyle == kFromBottom) y = length - position;
            else if (mStyle == kFromTop) y = position;
        }
    }
    mButton->GetWindow()->MoveTo(mButtonLeft + x, mButtonTop + y);
    mButton->SetStyle(cIGZWinBtn::kStyleMouseOver, pointedAt);
}

void cTSWinProcStepFillBar::ResetButton() { MoveButton(mValue, false); }
