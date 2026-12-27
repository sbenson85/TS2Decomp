// cTSWinProcGradientFillBar (src/ui/cTSWinProcGradientFillBar.h). Built /O1 as the game's.
#include "ui/cTSWinProcGradientFillBar.h"

#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/cRZString.h"
#include "ui/FamilyTreeParts.h"  // DeliverNewMessage
#include "ui/LivePanelHelpers.h" // SetStopwatchMode
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h"  // ApplyAlphaMask
#include "ui/cTSUIThumbnailService.h" // CopyBuffer
#include "ui/cTSWinProcStepFillBar.h" // ScaleBetweenRanges

#include <algorithm>
#include <cmath>
#include <limits>

#pragma comment(linker, "/alternatename:_cTSWinProcGradientFillBar_Constructor=??0cTSWinProcGradientFillBar@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcGradientFillBar_Destructor=??1cTSWinProcGradientFillBar@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGradientFillBar_vftable=??_7cTSWinProcGradientFillBar@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGradientFillBar_bar_vftable=??_7cTSWinProcGradientFillBar@@6BcITSWinProcGradientFillBar@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGradientFillBar_filter_vftable=??_7cTSWinProcGradientFillBar@@6BcIGZWinMessageFilter@@@")

namespace {

constexpr int32_t kButtonClicked = 0x287259f6; // WindowMessage::kCommand, param1; param2 is the button
constexpr int32_t kStopwatchMilliseconds = 4;
constexpr uint32_t kPatternPixelTime = 33;
constexpr uint32_t kHoldDelay = 300; // milliseconds a button is held before it starts to repeat
constexpr uint32_t kLockForDrawing = 0x8010;
constexpr char kAnimationDuration[] = "kAnimationDuration";
constexpr char kFillType[] = "kFillType";

// cIGZWin::SetFlag
constexpr uint32_t kFlagVisible = 0x1;
constexpr uint32_t kFlagTimerWindow = 0x2000; // cGZWin::kFlagTimerWindow: the window is ticked

int32_t FloorToInt(float value) { return static_cast<int32_t>(std::floor(value)); }

cIGZWin *WindowOf(const cRZAutoRefCount<cIGZWinBitmap> &bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

ifaces::cIGZWinMgr *ManagerOf(ifaces::cIGZWin *window) { return As<ifaces::cIGZWinMgr>(window->GetWinMgr()); }

} // namespace

cITSWinProcGradientFillBar *__cdecl cTSWinProcGradientFillBar::Create() { return new cTSWinProcGradientFillBar; }

cTSWinProcGradientFillBar::cTSWinProcGradientFillBar()
{
    mHoldWatch.Construct(kStopwatchMilliseconds);
    mAnimationWatch.Construct(kStopwatchMilliseconds);
}

cTSWinProcGradientFillBar::~cTSWinProcGradientFillBar() noexcept {}

bool cTSWinProcGradientFillBar::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid && riid != cITSWinProcFillBar::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcGradientFillBar *>(this);
    AddRef();
    return true;
}

ifaces::cIGZWin *cTSWinProcGradientFillBar::GetWindow() { return As<ifaces::cIGZWin>(mWindow); }

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcGradientFillBar::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;

    LoadProperties();
    if (mProperties.Has(kFillType)) {
        const cRZString fillType(mProperties.GetText(kFillType));
        if (fillType.IsEqual("vertical", false)) mOrientation = kVertical;
        else if (fillType.IsEqual("horizontal", false)) mOrientation = kHorizontal;
    }
    mWindow->SetFlag(kFlagTimerWindow, true);

    if (mWindow->GetChildInterface(kBar, cIGZWinBitmap::kIID, mBar.AsPPVoid()) &&
        mBar->GetImage(cIGZBuffer::kIid, mShape.AsPPVoid())) {
        // The picture of a window, and with it an image of the bar's size to draw it on.
        const auto loadPicture = [this](Control control, cRZAutoRefCount<cIGZBuffer> &picture,
                                        cRZAutoRefCount<cIGZBuffer> &image) {
            cRZAutoRefCount<cIGZWinBitmap> bitmap;
            if (mWindow->GetChildInterface(control, cIGZWinBitmap::kIID, bitmap.AsPPVoid()) &&
                bitmap->GetImage(cIGZBuffer::kIid, picture.AsPPVoid()))
                ui_image::CopyBuffer(mShape.Get(), cIGZBuffer::kIid, image.AsPPVoid());
        };
        loadPicture(kGradient, mGradient, mImage);
        loadPicture(kPattern, mPattern, mAnimationImage);
        SelectImage(mImage.Get());
    }

    HookButton(kMoreButton, mMoreButton);
    HookButton(kLessButton, mLessButton);

    SetStopwatchMode(&mHoldWatch, kStopwatchMilliseconds);
    SetStopwatchMode(&mAnimationWatch, kStopwatchMilliseconds);
    mPatternPixelTime = kPatternPixelTime;
    return true;
}

void cTSWinProcGradientFillBar::HookButton(Control control, cRZAutoRefCount<cIGZWinBtn> &button)
{
    if (!mWindow->GetChildInterface(control, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    button->GetWindow()->AddMessageHook(As<ifaces::cIGZWinMessageFilter>(static_cast<cIGZWinMessageFilter *>(this)));
    button->SetStyle(cIGZWinBtn::kStyleTracking, true);
}

bool cTSWinProcGradientFillBar::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    if (mWindow && mMoreButton && mLessButton) {
        auto *const filter = As<ifaces::cIGZWinMessageFilter>(static_cast<cIGZWinMessageFilter *>(this));
        mMoreButton->GetWindow()->RemoveMessageHook(filter);
        mLessButton->GetWindow()->RemoveMessageHook(filter);
    }
    mWindow = nullptr;
    mBar = nullptr;
    mHostWindow = nullptr;
    mImage = nullptr;
    mAnimationImage = nullptr;
    mGradient = nullptr;
    mShape = nullptr;
    mPattern = nullptr;
    mMoreButton = nullptr;
    mLessButton = nullptr;
    mProperties.mProperties.clear();
    return true;
}

void cTSWinProcGradientFillBar::LoadProperties()
{
    if (mPropertiesLoaded) return;
    if (mWindow) {
        cIGZWin *const properties = As<cIGZWin>(mWindow->GetChildWindowFromID(kProperties));
        if (properties && mProperties.LoadFromWindow(properties) && mProperties.Has(kAnimationDuration))
            mAnimationTime = mProperties.GetNumber(kAnimationDuration, false);
    }
    mPropertiesLoaded = true;
}

// ---- the buttons -----------------------------------------------------------------------------------------------------

bool cTSWinProcGradientFillBar::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kCommand && message->param1 == kButtonClicked) {
        const uint32_t button = message->param2;
        if (button <= kLessButton) StepBy(-1);
        else if (button == kMoreButton) StepBy(1);
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcGradientFillBar::FilterMessage(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->id == WindowMessage::kMouseDown) mHoldWatch.Restart();
    else if (message->id == WindowMessage::kMouseUp) mHoldWatch.Stop();
    return false;
}

// Moves the value by whole pixels of the bar, away from where it is however little the pixels come to.
void cTSWinProcGradientFillBar::StepBy(int32_t pixels)
{
    uint32_t length = 0;
    if (mImage) {
        if (mOrientation == kHorizontal) length = mImage->GetWidth();
        else if (mOrientation == kVertical) length = mImage->GetHeight();
    }

    int32_t value;
    if (length == 0) {
        // DEVIATION(ub-fix): 0x626568 divides by the length and rounds the infinity with arithmetic on the float's bits,
        // which comes to some value far beyond the end of the range.
        value = pixels > 0 ? std::numeric_limits<int32_t>::max() : std::numeric_limits<int32_t>::min();
    } else {
        const float exact = ValueAtPosition(PositionOf(mValue, length) + static_cast<float>(pixels), length);
        value = static_cast<int32_t>(pixels > 0 ? std::ceil(exact) : std::floor(exact));
    }
    SetValue(value, true, false);
}

// ---- the mouse -------------------------------------------------------------------------------------------------------

bool cTSWinProcGradientFillBar::OnMouseDown(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys)
{
    if (!mEditable || !mBar) return true;
    window->ConvertPointTo(mWindow, &x, &y);
    cIGZWin *const bar = WindowOf(mBar);
    if (x > bar->GetLeft() && x < bar->GetRight() && y > bar->GetTop() && y < bar->GetBottom()) {
        ManagerOf(window)->SetCapture(mWindow);
        OnMouseMove(window, x, y, keys);
    }
    return true;
}

bool cTSWinProcGradientFillBar::OnMouseMove(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t)
{
    if (ManagerOf(window)->GetCapture() != mWindow || !mBar) return true;

    cIGZWin *const bar = WindowOf(mBar);
    x = std::min(std::max(x, bar->GetLeft()), bar->GetRight());
    y = std::min(std::max(y, bar->GetTop()), bar->GetBottom());

    int32_t position, length;
    if (mOrientation == kHorizontal) {
        position = x - bar->GetLeft();
        length = bar->GetWidth();
    } else if (mOrientation == kVertical) {
        position = bar->GetHeight() - y + bar->GetTop();
        length = bar->GetHeight();
    } else {
        return true;
    }
    if (position <= length) SetValue(FloorToInt(ValueAtPosition(static_cast<float>(position), length)), true, false);
    return true;
}

bool cTSWinProcGradientFillBar::OnMouseUp(ifaces::cIGZWin *window, int32_t, int32_t, uint32_t)
{
    ManagerOf(window)->ReleaseCapture(mWindow);
    NotifyHost(kDragEnded, 0);
    return true;
}

// ORIGINAL-BUG: 0x626d74 repeats a held button only on the ticks that come an even number of milliseconds after the
// press, so how fast it repeats depends on the frame rate.
bool cTSWinProcGradientFillBar::OnTick(ifaces::cIGZWin *)
{
    if (mHoldWatch.IsRunning() && mHoldWatch.Elapsed() >= kHoldDelay && mHoldWatch.Elapsed() % 2 == 0) {
        if (mMoreButton->IsStyleSet(cIGZWinBtn::kStylePressed)) StepBy(1);
        else if (mLessButton->IsStyleSet(cIGZWinBtn::kStylePressed)) StepBy(-1);
    }

    if (mAnimationWatch.IsRunning()) {
        const uint32_t elapsed = mAnimationWatch.Elapsed();
        if (elapsed > mAnimationTime) {
            mAnimationWatch.Stop();
            DrawGradient(mValue, 0, 0.0f);
            SelectImage(mImage.Get());
        } else {
            DrawGradient(mAnimationStart, mValue, static_cast<float>(elapsed) / static_cast<float>(mAnimationTime));
            DrawPattern(elapsed / mPatternPixelTime, mValue < mAnimationStart);
        }
    }
    return true;
}

// ---- the settings ----------------------------------------------------------------------------------------------------

void cTSWinProcGradientFillBar::SetMin(int32_t value)
{
    if (mMin == value) return;
    mMin = value;
    mLowerLimit = value;
    mRangeChanged = true;
}

void cTSWinProcGradientFillBar::SetMax(int32_t value)
{
    if (mMax == value) return;
    mMax = value;
    mUpperLimit = value;
    mRangeChanged = true;
}

void cTSWinProcGradientFillBar::SetUpperLimit(int32_t value) { mUpperLimit = std::min(value, mMax); }
void cTSWinProcGradientFillBar::SetLowerLimit(int32_t value) { mLowerLimit = std::max(value, mMin); }

void cTSWinProcGradientFillBar::SetFilledImage(cIGZBuffer *image)
{
    if (image) mPattern = image;
}

void cTSWinProcGradientFillBar::CopyFilledImage()
{
    if (mShape && !mAnimationImage)
        ui_image::CopyBuffer(mShape.Get(), cIGZBuffer::kIid, mAnimationImage.AsPPVoid());
}

// ---- the value -------------------------------------------------------------------------------------------------------

void cTSWinProcGradientFillBar::SetValue(int32_t value, bool notify, bool animate)
{
    if (value < mLowerLimit) {
        if (notify) NotifyHost(kValueOutOfLimits, value);
        value = mLowerLimit;
    }
    if (value > mUpperLimit) {
        if (notify) NotifyHost(kValueOutOfLimits, value);
        value = mUpperLimit;
    }

    if (mValue != value || !mDrawn || mRangeChanged) {
        mRangeChanged = false;
        const bool animates = animate && mAnimationTime != 0 && mDrawn;
        if (animates) {
            if (mAnimationWatch.IsRunning()) {
                // Goes on from where the bar is now.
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
            DrawGradient(value, 0, 0.0f);
            SelectImage(mImage.Get());
            mAnimationWatch.Stop();
        }

        mValue = value;
        mDrawn = true;
        mChanged = true;
        if (notify) NotifyHost(kValueChanged, 0);
        if (animates) OnTick(As<ifaces::cIGZWin>(mWindow));
    }

    if (mLessButton) mLessButton->GetWindow()->SetFlag(kFlagVisible, value > mLowerLimit);
    if (mMoreButton) mMoreButton->GetWindow()->SetFlag(kFlagVisible, value < mUpperLimit);
}

void cTSWinProcGradientFillBar::NotifyHost(Notification what, int32_t value)
{
    if (!mHostWindow) return;
    cITSWinProcFillBar *const bar = this;
    family_tree::DeliverNewMessage(mHostWindow, WindowMessage::kCommand, what, reinterpret_cast<uint32_t>(bar),
                                   static_cast<uint32_t>(value));
}

float cTSWinProcGradientFillBar::PositionOf(int32_t value, uint32_t length) const
{
    return ScaleBetweenRanges(static_cast<float>(value), static_cast<float>(mMin), static_cast<float>(mMax), 0.0f,
                              static_cast<float>(length));
}

float cTSWinProcGradientFillBar::ValueAtPosition(float position, uint32_t length) const
{
    return ScaleBetweenRanges(position, 0.0f, static_cast<float>(length), static_cast<float>(mMin),
                              static_cast<float>(mMax));
}

// ---- the picture -----------------------------------------------------------------------------------------------------

void cTSWinProcGradientFillBar::SelectImage(cIGZBuffer *image)
{
    if (mBar) mBar->SetImage(As<cIGZLegacyImage>(image));
}

// A horizontal bar's gradient runs down its picture: the bar is drawn with the picture's row at the value, over and over.
// A vertical bar's runs across and gives it a column.
void cTSWinProcGradientFillBar::DrawGradient(int32_t from, int32_t to, float fraction)
{
    if (!mWindow || !mImage || !mGradient) return;

    if (mOrientation == kHorizontal || mOrientation == kVertical) {
        const int32_t width = static_cast<int32_t>(mGradient->GetWidth());
        const int32_t height = static_cast<int32_t>(mGradient->GetHeight());
        const int32_t length = mOrientation == kHorizontal ? height : width;
        const float start = PositionOf(from, length);
        const float end = PositionOf(to, length);
        int32_t line = FloorToInt(fraction == 1.0f ? end : (end - start) * fraction + start);
        // The maximum is one past the last line; a position below 0 counts as that too.
        if (static_cast<uint32_t>(line) >= static_cast<uint32_t>(length)) line = length - 1;

        if (mImage->Lock(kLockForDrawing)) {
            if (mOrientation == kHorizontal) {
                const cGZRect source = {0, line, width, line + 1};
                const int32_t rows = static_cast<int32_t>(mImage->GetHeight());
                for (int32_t y = 0; y < rows; ++y) {
                    const cGZRect target = {0, y, width, y + 1};
                    mImage->Blt(mGradient.Get(), &source, &target, nullptr);
                }
            } else {
                const cGZRect source = {line, 0, line + 1, height};
                const int32_t columns = static_cast<int32_t>(mImage->GetWidth());
                for (int32_t x = 0; x < columns; ++x) {
                    const cGZRect target = {x, 0, x + 1, height};
                    mImage->Blt(mGradient.Get(), &source, &target, nullptr);
                }
            }
            mImage->Unlock(kLockForDrawing);
        }
    }
    if (mShape) ui_image::ApplyAlphaMask(mShape.Get(), mImage.Get());
    if (mBar) WindowOf(mBar)->Invalidate();
}

// Repeats the pattern's row (or column) `offset` pixels on over the whole animation image, so that the pattern seems to
// run across the bar; then gives the image the shape of the bar again.
void cTSWinProcGradientFillBar::DrawPattern(uint32_t offset, bool falling)
{
    if (!mAnimationImage || !mPattern) return;
    if (mAnimationImage->Lock(kLockForDrawing)) {
        const auto lineOf = [offset, falling](uint32_t count) {
            const uint32_t line = offset % count;
            return static_cast<int32_t>(falling && line != 0 ? count - line : line);
        };
        const int32_t width = static_cast<int32_t>(mPattern->GetWidth());
        const int32_t height = static_cast<int32_t>(mPattern->GetHeight());
        if (mOrientation == kHorizontal) {
            const int32_t row = lineOf(height);
            const cGZRect source = {0, row, width, row + 1};
            const int32_t rows = static_cast<int32_t>(mAnimationImage->GetHeight());
            for (int32_t y = 0; y < rows; ++y) {
                const cGZRect target = {0, y, width, y + 1};
                mAnimationImage->Blt(mPattern.Get(), &source, &target, nullptr);
            }
        } else if (mOrientation == kVertical) {
            const int32_t column = lineOf(width);
            const cGZRect source = {column, 0, column + 1, height};
            const int32_t columns = static_cast<int32_t>(mAnimationImage->GetWidth());
            for (int32_t x = 0; x < columns; ++x) {
                const cGZRect target = {x, 0, x + 1, height};
                mAnimationImage->Blt(mPattern.Get(), &source, &target, nullptr);
            }
        }
        mAnimationImage->Unlock(kLockForDrawing);
    }
    if (mImage) ui_image::ApplyAlphaMask(mImage.Get(), mAnimationImage.Get());
}
