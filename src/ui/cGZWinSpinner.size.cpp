#include <bit>
#include <new>

#include "ui/cGZWinSpinner.h"

#include "app/AppInit.h"
#include "gz/WrapInt.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "ui/GZWinHelpers.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinSpinner_vftable=??_7cGZWinSpinner@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinSpinner_cIGZWinSpinner_vftable=??_7cGZWinSpinner@@6BcIGZWinSpinner@@@")
#pragma comment(linker, "/alternatename:_cGZWinSpinner_Constructor=??0cGZWinSpinner@@QAE@XZ")

namespace {

constexpr uint32_t kKeyEnd = 0x23;
constexpr uint32_t kKeyHome = 0x24;
constexpr uint32_t kKeyUp = 0x26;
constexpr uint32_t kKeyDown = 0x28;

template <class T>
void AssignRef(T **slot, T *value)
{
    reinterpret_cast<RZUnknownSlot *>(slot)->Assign(value);
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Construction, destruction, and COM factory

// 0x95c851
cIGZWinSpinner *__cdecl cGZWinSpinner::Create()
{
    cGZWinSpinner *const spinner = new cGZWinSpinner();
    return spinner ? static_cast<cIGZWinSpinner *>(spinner) : nullptr;
}

// 0x95c6d1
cGZWinSpinner::cGZWinSpinner()
    : mSpinnerFlags(kFlagAutoNumber),
      mDigitsSide(kDigitsNone),
      mRepeatDelayMs(kInitialRepeatDelayMs),
      mPressedButton(0),
      mHoverButton(0),
      mMinValue(0),
      mMaxValue(0),
      mValue(0),
      mStepSize(1),
      mFont(nullptr),
      mFontId(kDefaultFontId),
      mFontLineHeight(0),
      mAlignment(2),
      mTextColors{kUnsetColor, kUnsetColor, kUnsetColor},
      mImage(nullptr),
      mImageRect{0, 0, 0, 0},
      mImageOriginX(0),
      mImageOriginY(0),
      mButtonWidth(0),
      mButtonHeight(0),
      mGutterX(4),
      mGutterY(1),
      mOutlineColors{0, 0, 0, 0},
      mMaxButtonWidth(16),
      mMinButtonWidth(8),
      mBevelColor(0)
{
    mRepeatTimer.timer.Construct(4);
}

// 0x95c7d3 (deleting: slot 170, 0x95c81c)
cGZWinSpinner::~cGZWinSpinner() noexcept
{
    cGZWinSpinner::Teardown();
    // Teardown() already nulls mImage and mFont; these checks mirror the original's cRZAutoRefCount member dtors.
    if (mImage) {
        mImage->Release();
    }
    if (mFont) {
        mFont->Release();
    }
}

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown and cGZWin overrides

// 0x95d021 (thunk 0x95d04e)
bool cGZWinSpinner::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinSpinner::kIID) {
        *ppv = static_cast<cIGZWinSpinner *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// 0x95cf42 (tail 0x95cf5e)
bool cGZWinSpinner::Activate()
{
    if (mDigitsSide != kDigitsNone && mDigitsSide != kDigitsLeft && mDigitsSide != kDigitsRight) {
        return false;
    }
    auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    if (ctrlMgr) {
        if (!mImage) {
            auto *const defaultImage = static_cast<cIGZLegacyImage *>(ctrlMgr->GetImage(kDefaultImageId));
            SetImage(defaultImage, nullptr);
        }
        if (!mFont && mDigitsSide != kDigitsNone) {
            cIGZUnknown *font = ctrlMgr->GetFont(mFontId);
            if (!font) {
                font = ctrlMgr->GetFont(kDefaultFontId);
            }
            SetFont(static_cast<cIGZFont *>(font));
        }
    }
    if (GetWidth() < 1) {
        SetWidth(1);
    }
    if (GetHeight() < 1) {
        SetHeight(1);
    }
    FormatCaption();
    return cGZWin::Activate();
}

// 0x95d4c8
bool cGZWinSpinner::Teardown()
{
    Hide();
    AssignRef(&mImage, static_cast<cIGZLegacyImage *>(nullptr));
    AssignRef(&mFont, static_cast<cIGZFont *>(nullptr));
    return cGZWin::Teardown();
}

// 0x95d059
void cGZWinSpinner::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    const int32_t height = wrapint::Sub(bottom, top);
    const int32_t width = wrapint::Sub(right, left);
    int32_t newW = 0;
    int32_t newH = 0;

    if (mImage) {
        newW = mButtonWidth;
        newH = wrapint::Add(mButtonHeight, mButtonHeight);
        if (mDigitsSide != kDigitsNone) {
            newW = wrapint::Add(newW, static_cast<int32_t>(mGutterX) * 2);
            const int32_t textH = wrapint::Add(static_cast<int32_t>(mFontLineHeight), static_cast<int32_t>(mGutterY) * 2);
            if (textH > newH) {
                newH = textH;
            }
        }
        if (width >= newW) {
            newW = width;
        }
        if (height >= newH) {
            newH = height;
        }
    } else {
        const int32_t minBtnW = static_cast<int32_t>(mMinButtonWidth);
        if (mDigitsSide == kDigitsNone) {
            newW = width >= minBtnW ? width : minBtnW;
            mButtonWidth = newW;
            newH = height >= minBtnW ? height : minBtnW;
            mButtonHeight = newH / 2;
        } else {
            const int32_t textH = wrapint::Add(static_cast<int32_t>(mFontLineHeight), static_cast<int32_t>(mGutterY) * 2);
            newH = height >= textH ? height : textH;
            const int32_t minTotalW = wrapint::Add(minBtnW, static_cast<int32_t>(mGutterX) * 2);
            newW = width >= minTotalW ? width : minTotalW;
            const int32_t halfH = newH / 2;
            mButtonHeight = halfH;
            mButtonWidth = halfH;
            if (halfH < static_cast<int32_t>(mMinButtonWidth)) {
                mButtonWidth = static_cast<int32_t>(mMinButtonWidth);
            } else if (halfH > static_cast<int32_t>(mMaxButtonWidth)) {
                mButtonWidth = static_cast<int32_t>(mMaxButtonWidth);
            }
        }
    }

    const cGZRect target{left, top, wrapint::Add(left, newW), wrapint::Add(top, newH)};
    const auto *const current = reinterpret_cast<const cGZRect *>(GetAreaPtr());
    if (!(*current == target)) {
        cGZWin::SetArea(left, top, target.right, target.bottom);
        Invalidate();
    }
}

// 0x95ca14
bool cGZWinSpinner::Draw()
{
    int32_t buttonOffsetX = 0;
    cGZRect boxRect{};
    cGZRect textRect{};
    bool drawText = false;
    bool drawFill = false;

    if (mDigitsSide == kDigitsLeft) {
        const int32_t w = GetWidth();
        buttonOffsetX = wrapint::Sub(w, mButtonWidth);
        const int32_t gutterX = static_cast<int32_t>(mGutterX);
        const int32_t lineH = static_cast<int32_t>(mFontLineHeight);
        boxRect.left = mLocalArea[0];
        boxRect.top = mLocalArea[1];
        boxRect.right = wrapint::Add(wrapint::Sub(mLocalArea[0], gutterX), buttonOffsetX);
        boxRect.bottom = mLocalArea[3];
        textRect.left = wrapint::Add(mLocalArea[0], gutterX);
        const int32_t h = GetHeight();
        textRect.top = wrapint::Add(mLocalArea[1], wrapint::Sub(h, lineH) / 2);
        textRect.right = wrapint::Sub(boxRect.right, static_cast<int32_t>(mGutterX));
        textRect.bottom = wrapint::Add(textRect.top, lineH);
    } else if (mDigitsSide == kDigitsRight) {
        const int32_t gutterX = static_cast<int32_t>(mGutterX);
        const int32_t lineH = static_cast<int32_t>(mFontLineHeight);
        boxRect.left = wrapint::Add(wrapint::Add(mButtonWidth, mLocalArea[0]), gutterX);
        boxRect.top = mLocalArea[1];
        boxRect.right = mLocalArea[2];
        boxRect.bottom = mLocalArea[3];
        textRect.left = wrapint::Add(boxRect.left, gutterX);
        const int32_t h = GetHeight();
        textRect.top = wrapint::Add(mLocalArea[1], wrapint::Sub(h, lineH) / 2);
        textRect.right = wrapint::Sub(mLocalArea[2], static_cast<int32_t>(mGutterX));
        textRect.bottom = wrapint::Add(textRect.top, lineH);
    }

    if (mDigitsSide == kDigitsLeft || mDigitsSide == kDigitsRight) {
        drawText = (mFont != nullptr);
        drawFill = (mSpinnerFlags & kFlagFill) != 0;
        if ((mSpinnerFlags & kFlagOutline) != 0) {
            const int32_t x0 = boxRect.left;
            const int32_t y0 = boxRect.top;
            const int32_t x1 = wrapint::Sub(boxRect.right, 1);
            const int32_t y1 = wrapint::Sub(boxRect.bottom, 1);
            mDrawContext->SetColor(mOutlineColors[0]);
            mDrawContext->DrawLine(x0, y0, x0, y1);
            mDrawContext->SetColor(mOutlineColors[1]);
            mDrawContext->DrawLine(x0, y0, x1, y0);
            mDrawContext->SetColor(mOutlineColors[2]);
            mDrawContext->DrawLine(x1, y0, x1, y1);
            mDrawContext->SetColor(mOutlineColors[3]);
            mDrawContext->DrawLine(x0, y1, x1, y1);
            boxRect.left = wrapint::Add(boxRect.left, 1);
            boxRect.top = wrapint::Add(boxRect.top, 1);
            boxRect.right = wrapint::Sub(boxRect.right, 1);
            boxRect.bottom = wrapint::Sub(boxRect.bottom, 1);
        }
    }

    if (drawFill) {
        mDrawContext->SetColor(GetBackgroundColor());
        mDrawContext->FillRect(&boxRect);
    }

    if (!mImage) {
        DrawDefault(buttonOffsetX);
    } else {
        DrawImage(buttonOffsetX);
    }

    if (drawText) {
        uint32_t rgb = 0;
        if (IsFlagSet(kFlagEnabled)) {
            rgb = (mHoverButton == 0) ? mTextColors[0] : mTextColors[1];
        } else {
            rgb = mTextColors[2];
        }
        if (mFont) {
            const char *const text = mCaption.Data();
            const uint32_t length = mCaption.Strlen();
            const uint32_t color = (rgb == kUnsetColor) ? kFontDefaultColor : ColorFromRGB(rgb);
            mFont->DrawBox(mTargetBuffer, &textRect, text, length, mAlignment, color, kFontDefaultColor, nullptr,
                           nullptr);
        }
    }

    int32_t dir = 0;
    if (mPressedButton == 2 && mHoverButton == 2) {
        dir = -1;
    } else if (mPressedButton == 1 && mHoverButton == 1) {
        dir = 1;
    }
    if (dir != 0) {
        if (mRepeatTimer.timer.Elapsed() > mRepeatDelayMs) {
            const int32_t nextValue =
                dir > 0 ? wrapint::Add(mValue, mStepSize) : wrapint::Sub(mValue, mStepSize);
            SetValue(nextValue);
            if (mRepeatDelayMs > kMinRepeatDelayMs) {
                mRepeatDelayMs -= kRepeatDelayStepMs;
            }
            mRepeatTimer.timer.Restart();
        }
        Invalidate();
    }
    return true;
}

// 0x95c892
bool cGZWinSpinner::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    int32_t nextValue = 0;
    if (key == kKeyEnd) {
        nextValue = mMaxValue;
    } else if (key == kKeyHome) {
        nextValue = mMinValue;
    } else if (key == kKeyUp) {
        nextValue = wrapint::Add(mValue, mStepSize);
    } else if (key == kKeyDown) {
        nextValue = wrapint::Sub(mValue, mStepSize);
    } else {
        return SendWindowMessage(FocusFallback(), WindowMessage::kKeyDown, key, modifiers, 0);
    }
    SetValue(nextValue);
    return true;
}

// 0x93755f (folded)
bool cGZWinSpinner::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyUp, key, modifiers, 0);
}

// 0x95c90f
bool cGZWinSpinner::OnMouseDown(int32_t x, int32_t y, uint32_t /*keys*/)
{
    HitTest(&mPressedButton, x, y);
    mRepeatDelayMs = kInitialRepeatDelayMs;
    mRepeatTimer.timer.Restart();
    if (mPressedButton == 1) {
        SetValue(wrapint::Add(mValue, mStepSize));
    } else if (mPressedButton == 2) {
        SetValue(wrapint::Sub(mValue, mStepSize));
    }
    Invalidate();
    return true;
}

// 0x95c9e2
bool cGZWinSpinner::OnMouseUp(int32_t /*x*/, int32_t /*y*/, uint32_t /*keys*/)
{
    mRepeatDelayMs = kInitialRepeatDelayMs;
    if (mHoverButton == 0) {
        ReleaseCapture();
    }
    mPressedButton = 0;
    Invalidate();
    return true;
}

// 0x95c989
bool cGZWinSpinner::OnMouseMove(int32_t x, int32_t y, uint32_t /*keys*/)
{
    const int32_t prevHover = mHoverButton;
    HitTest(&mHoverButton, x, y);
    if (mHoverButton != prevHover) {
        if (mPressedButton == 0) {
            if (mHoverButton == 0) {
                ReleaseCapture();
            } else {
                SetCapture();
            }
        } else {
            mRepeatDelayMs = kInitialRepeatDelayMs;
        }
        Invalidate();
    }
    return true;
}

// 0x95c878
bool cGZWinSpinner::OnCaptureChanged(ifaces::cIGZWin * /*oldCapture*/, ifaces::cIGZWin *newCapture)
{
    if (newCapture != Self()) {
        mPressedButton = 0;
        Invalidate();
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinSpinner (the face at +0xf8)

// 0x95d3f4
bool cGZWinSpinner::SetDigits(uint32_t side)
{
    if (side != kDigitsNone) {
        if (side != kDigitsLeft && side != kDigitsRight) {
            return false;
        }
        if (!mFont) {
            SetFontId(mFontId);
        }
    }
    mDigitsSide = side;
    UpdateArea();
    return true;
}

// 0x95d94f (thunk 0x95d3e9)
bool cGZWinSpinner::SetFlag(uint32_t mask, bool on)
{
    if (on) {
        mSpinnerFlags |= mask;
    } else {
        mSpinnerFlags &= ~mask;
    }
    if (mask == kFlagOutline || mask == kFlagFill) {
        Invalidate();
        return true;
    }
    if (mask == kFlagAutoNumberComma) {
        if (on) {
            mSpinnerFlags &= ~kFlagAutoNumberCurrency;
        }
        FormatCaption();
        return true;
    }
    if (mask == kFlagAutoNumberCurrency) {
        if (on) {
            mSpinnerFlags &= ~kFlagAutoNumberComma;
        }
        FormatCaption();
        return true;
    }
    if (mask == kFlagUseImageRect) {
        UpdateImageMetrics();
        UpdateArea();
        return true;
    }
    return true;
}

// 0x95d46e
bool cGZWinSpinner::SetValue(int32_t value)
{
    if (value < mMinValue) {
        value = mMinValue;
    }
    const int32_t clamped = value <= mMaxValue ? value : mMaxValue;
    const int32_t prev = mValue;
    mValue = clamped;
    if (prev != clamped) {
        FormatCaption();
        SendWindowMessage(FocusFallback(), kNotifyValueChanged, GetID(), static_cast<uint32_t>(mValue), 0);
    }
    return true;
}

// 0x95d347
bool cGZWinSpinner::SetRange(int32_t low, int32_t high)
{
    mMinValue = low;
    mMaxValue = high;
    return true;
}

// 0x95ce64
bool cGZWinSpinner::GetRange(int32_t *low, int32_t *high)
{
    *low = mMinValue;
    *high = mMaxValue;
    return true;
}

// 0x95cefa
bool cGZWinSpinner::GetStepSize(int32_t *step)
{
    *step = mStepSize;
    return true;
}

// 0x95d2e6
bool cGZWinSpinner::SetImage(cIGZLegacyImage *image, const int32_t *rect)
{
    AssignRef(&mImage, image);
    if (!rect) {
        mSpinnerFlags &= ~kFlagUseImageRect;
    } else {
        mSpinnerFlags |= kFlagUseImageRect;
        mImageRect[0] = rect[0];
        mImageRect[1] = rect[1];
        mImageRect[2] = rect[2];
        mImageRect[3] = rect[3];
    }
    UpdateImageMetrics();
    UpdateArea();
    return true;
}

// 0x95d1a0
bool cGZWinSpinner::SetImageOnly(cIGZLegacyImage *image)
{
    AssignRef(&mImage, image);
    UpdateImageMetrics();
    UpdateArea();
    return true;
}

// 0x95d1cb
bool cGZWinSpinner::SetImageRect(const int32_t *rect)
{
    mImageRect[0] = rect[0];
    mImageRect[1] = rect[1];
    mImageRect[2] = rect[2];
    mImageRect[3] = rect[3];
    UpdateImageMetrics();
    UpdateArea();
    return true;
}

// 0x95cdde
bool cGZWinSpinner::GetImageRect(int32_t *rect)
{
    rect[0] = mImageRect[0];
    rect[1] = mImageRect[1];
    rect[2] = mImageRect[2];
    rect[3] = mImageRect[3];
    return true;
}

// 0x95d1f3
bool cGZWinSpinner::SetFont(cIGZFont *font)
{
    if (font != mFont) {
        AssignRef(&mFont, font);
        if (mFont) {
            mFontLineHeight = static_cast<int16_t>(mFont->GetLineHeight(0, 0));
        }
        UpdateArea();
    }
    return true;
}

// 0x95d28e
bool cGZWinSpinner::SetFontId(uint32_t fontId)
{
    mFontId = fontId;
    if (IsActivated()) {
        auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
        cIGZUnknown *const font = ctrlMgr->GetFont(mFontId);
        if (font) {
            SetFont(static_cast<cIGZFont *>(font));
        }
    }
    return true;
}

// 0x95ce3f
bool cGZWinSpinner::GetFontId(uint32_t *fontId)
{
    *fontId = mFontId;
    return true;
}

// 0x95d269
bool cGZWinSpinner::SetColorRGB(uint32_t index, uint32_t rgb)
{
    if (mTextColors[index] != rgb) {
        mTextColors[index] = rgb;
        Invalidate();
    }
    return true;
}

// 0x95d232
bool cGZWinSpinner::SetColor(uint32_t index, uint32_t color)
{
    const uint32_t rgb = ColorToRGB(color);
    if (mTextColors[index] != rgb) {
        mTextColors[index] = rgb;
        Invalidate();
    }
    return true;
}

// 0x95ce20
bool cGZWinSpinner::GetColorRGB(uint32_t index, uint32_t *rgb)
{
    const uint32_t color = mTextColors[index];
    if (color != kUnsetColor) {
        *rgb = color;
    }
    return color != kUnsetColor;
}

// 0x95cdf2
bool cGZWinSpinner::GetColor(uint32_t index, uint32_t *color)
{
    const uint32_t rgb = mTextColors[index];
    if (rgb != kUnsetColor) {
        *color = ColorFromRGB(rgb);
    }
    return rgb != kUnsetColor;
}

// 0x95c83e
bool cGZWinSpinner::ClearColor(uint32_t index)
{
    SetColor(index, kUnsetColor);
    return true;
}

// 0x95d434
bool cGZWinSpinner::SetAlign(uint32_t align)
{
    if (align > 2) {
        return false;
    }
    mAlignment = static_cast<uint8_t>(align);
    Invalidate();
    return true;
}

// 0x95cf08
bool cGZWinSpinner::GetAlign(uint32_t *align)
{
    if (mAlignment > 2) {
        return false;
    }
    *align = mAlignment;
    return true;
}

// 0x95d2c8
bool cGZWinSpinner::SetGutters(int32_t x, int32_t y)
{
    mGutterX = static_cast<uint8_t>(x);
    mGutterY = static_cast<uint8_t>(y);
    UpdateArea();
    return true;
}

// 0x95ce4d
bool cGZWinSpinner::GetGutters(uint8_t *x, uint8_t *y)
{
    *x = mGutterX;
    *y = mGutterY;
    return true;
}

// 0x95d37e
bool cGZWinSpinner::SetOutlineColors(uint32_t left, uint32_t top, uint32_t right, uint32_t bottom)
{
    mOutlineColors[0] = ColorToRGB(left);
    mOutlineColors[1] = ColorToRGB(top);
    mOutlineColors[2] = ColorToRGB(right);
    mOutlineColors[3] = ColorToRGB(bottom);
    Invalidate();
    return true;
}

// 0x95ce91
bool cGZWinSpinner::GetOutlineColors(uint32_t *left, uint32_t *top, uint32_t *right, uint32_t *bottom)
{
    *left = ColorFromRGB(mOutlineColors[0]);
    *top = ColorFromRGB(mOutlineColors[1]);
    *right = ColorFromRGB(mOutlineColors[2]);
    *bottom = ColorFromRGB(mOutlineColors[3]);
    return true;
}

// 0x95d35a
bool cGZWinSpinner::SetOutlineColorRGB(uint32_t side, const uint32_t *rgb)
{
    mOutlineColors[side] = *rgb;
    Invalidate();
    return true;
}

// 0x95ce7b
bool cGZWinSpinner::GetOutlineColorRGB(uint32_t side, uint32_t *rgb)
{
    *rgb = mOutlineColors[side];
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Internal helpers

// 0x95d4f5
void cGZWinSpinner::UpdateImageMetrics()
{
    if (!mImage) {
        return;
    }
    int32_t rect[4] = {};
    if ((mSpinnerFlags & kFlagUseImageRect) == 0) {
        mImage->GetImageRect(rect);
    } else {
        rect[0] = mImageRect[0];
        rect[1] = mImageRect[1];
        rect[2] = mImageRect[2];
        rect[3] = mImageRect[3];
    }
    mImageOriginX = static_cast<uint16_t>(rect[0]);
    mImageOriginY = static_cast<uint16_t>(rect[1]);
    mButtonWidth = wrapint::Sub(rect[2], rect[0]) / 4;
    mButtonHeight = wrapint::Sub(rect[3], rect[1]) / 2;
}

// 0x95d56b
bool cGZWinSpinner::HitTest(int32_t *outButton, int32_t x, int32_t y)
{
    if (!ContainsPoint(static_cast<uint32_t>(x), static_cast<uint32_t>(y))) {
        *outButton = 0;
        return false;
    }
    const int32_t halfH = GetHeight() / 2;
    bool inButtons = false;
    if (mDigitsSide == kDigitsNone) {
        inButtons = true;
    } else if (mDigitsSide == kDigitsLeft) {
        inButtons = (x >= wrapint::Sub(GetWidth(), mButtonWidth));
    } else {
        inButtons = (x <= mButtonWidth);
    }
    *outButton = inButtons ? (y >= halfH ? 2 : 1) : 0;
    return true;
}

// 0x95d5ea
void cGZWinSpinner::DrawDefault(int32_t offsetX)
{
    int32_t rect[4];
    rect[0] = wrapint::Add(mLocalArea[0], offsetX);
    rect[1] = mLocalArea[1];
    rect[2] = wrapint::Add(rect[0], mButtonWidth);
    rect[3] = wrapint::Add(rect[1], mButtonHeight);
    const bool upRaised = !(mPressedButton == 1 && mHoverButton == 1);
    GZWinDrawBevel(mDrawContext, rect, mBevelColor, upRaised ? 1u : 0u);

    rect[1] = wrapint::Add(rect[1], mButtonHeight);
    rect[3] = mLocalArea[3];
    const bool downRaised = !(mPressedButton == 2 && mHoverButton == 2);
    GZWinDrawBevel(mDrawContext, rect, mBevelColor, downRaised ? 1u : 0u);
}

// 0x95d69a
void cGZWinSpinner::DrawImage(int32_t offsetX)
{
    const int32_t halfH = GetHeight() / 2;
    const bool enabled = IsFlagSet(kFlagEnabled);
    const int32_t btnW = mButtonWidth;
    const int32_t btnH = mButtonHeight;

    cGZRect dst{
        wrapint::Add(mLocalArea[0], offsetX),
        wrapint::Add(mLocalArea[1], wrapint::Sub(halfH, btnH) / 2),
        0,
        0,
    };
    dst.right = wrapint::Add(dst.left, btnW);
    dst.bottom = wrapint::Add(dst.top, btnH);

    cGZRect src{
        0,
        static_cast<int32_t>(mImageOriginY),
        0,
        wrapint::Add(static_cast<int32_t>(mImageOriginY), btnH),
    };

    if (!enabled) {
        src.left = static_cast<int32_t>(mImageOriginX);
        src.right = wrapint::Add(src.left, btnW);
        mDrawContext->DrawTextureStretched(mImage, &src, &dst);
        src.top = wrapint::Add(src.top, btnH);
        src.bottom = wrapint::Add(src.bottom, btnH);
        dst.top = wrapint::Add(dst.top, halfH);
        dst.bottom = wrapint::Add(dst.bottom, halfH);
        mDrawContext->DrawTextureStretched(mImage, &src, &dst);
        return;
    }

    int32_t upCol = 1;
    if (mPressedButton == 0 && mHoverButton == 1) {
        upCol = 3;
    } else if (mPressedButton == 1 && mHoverButton == 1) {
        upCol = 2;
    }
    src.left = wrapint::Add(static_cast<int32_t>(mImageOriginX), wrapint::Mul(btnW, upCol));
    src.right = wrapint::Add(src.left, btnW);
    mDrawContext->DrawTextureStretched(mImage, &src, &dst);

    src.top = wrapint::Add(src.top, btnH);
    src.bottom = wrapint::Add(src.bottom, btnH);
    dst.top = wrapint::Add(dst.top, halfH);
    dst.bottom = wrapint::Add(dst.bottom, halfH);

    int32_t downCol = 1;
    if (mPressedButton == 0 && mHoverButton == 2) {
        downCol = 3;
    } else if (mPressedButton == 2 && mHoverButton == 2) {
        downCol = 2;
    }
    src.left = wrapint::Add(static_cast<int32_t>(mImageOriginX), wrapint::Mul(btnW, downCol));
    src.right = wrapint::Add(src.left, btnW);
    mDrawContext->DrawTextureStretched(mImage, &src, &dst);
}

// 0x95d869
void cGZWinSpinner::UpdateArea()
{
    const int32_t *const area = GetAreaPtr();
    const int32_t left = area[0];
    const int32_t top = area[1];
    const int32_t right = area[2];
    const int32_t bottom = area[3];
    SetArea(left, top, right, bottom);
}

// 0x95d8a0
bool cGZWinSpinner::FormatCaption()
{
    if ((mSpinnerFlags & kFlagAutoNumber) != 0) {
        bool formatted = false;
        if ((mSpinnerFlags & kFlagAutoNumberComma) != 0) {
            if (cIGZLanguageManager *const langMgr = appinit::LanguageManager()) {
                if (cIGZLanguageUtility *const util = langMgr->GetLanguageUtility(0)) {
                    util->FormatInteger(static_cast<int64_t>(mValue), mCaption.AsInterface());
                    formatted = true;
                }
            }
        } else if ((mSpinnerFlags & kFlagAutoNumberCurrency) != 0) {
            if (cIGZLanguageManager *const langMgr = appinit::LanguageManager()) {
                if (cIGZLanguageUtility *const util = langMgr->GetLanguageUtility(0)) {
                    util->FormatMoney(static_cast<int64_t>(mValue), mCaption.AsInterface(), nullptr);
                    formatted = true;
                }
            }
        }
        if (!formatted) {
            mCaption.AsInterface()->Sprintf("%d", mValue);
        }
    }
    Invalidate();
    return true;
}
