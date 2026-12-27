#include <algorithm>
#include <bit>
#include <new>

#include "ui/cGZWinLineInput.h"

#include "gz/cGZDrawContext.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZTextChars.h"
#include "rz/RZTextConvert.h"
#include "rz/ServiceGetters.h"
#include "ui/GZWinHelpers.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinLineInput_vftable=??_7cGZWinLineInput@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinLineInput_cIGZWinLineInput_vftable=??_7cGZWinLineInput@@6BcIGZWinLineInput@@@")
#pragma comment(linker, "/alternatename:_cGZWinLineInput_Constructor=??0cGZWinLineInput@@QAE@_N@Z")

namespace {

constexpr uint32_t kKeyBack = 0x08;
constexpr uint32_t kKeyTab = 0x09;
constexpr uint32_t kKeyReturn = 0x0d;
constexpr uint32_t kKeyEscape = 0x1b;
constexpr uint32_t kKeyEnd = 0x23;
constexpr uint32_t kKeyHome = 0x24;
constexpr uint32_t kKeyLeft = 0x25;
constexpr uint32_t kKeyRight = 0x27;
constexpr uint32_t kKeyDelete = 0x2e;

constexpr uint32_t kModifierShift = 1;
constexpr uint32_t kComboIid = 0x412ce496; // cIGZWinCombo
constexpr uint32_t kCaretBlack = 0xff000000;
constexpr int32_t kNoLimit = 0x7fffffff;

cIGZWinCtrlMgr *ControlManager() { return static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB()); }
cIGZSndSys *SoundSystem() { return static_cast<cIGZSndSys *>(GetCachedSoundProbe()); }
const cGZRect *AsRect(const int32_t *rect) { return reinterpret_cast<const cGZRect *>(rect); }

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Construction, destruction, and COM factory

// 0x95db2d
cIGZWinLineInput *__cdecl cGZWinLineInput::Create()
{
    return new cGZWinLineInput(true);
}

// 0x95d9dd
cGZWinLineInput::cGZWinLineInput(bool editable)
    : mEncoding(0),
      mCaretPos(0),
      mSelAnchor(0),
      mSelCaret(0),
      mScrollOffset(0),
      mText(),
      mSuppressChangeNotify(false),
      mFont(nullptr),
      mLineHeight(1),
      mTextColors{0, 0, 0xffffffffu},
      mOutlineStyle(kOutlineFlat),
      mBorderColors{0, 0, 0, 0},
      mHighlightFillColor(kUnsetColor),
      mHighlightFillAlpha(1.0f),
      mFilled(true),
      mEditable(editable),
      mCharLimit(0xffffffffu),
      mGutterLeft(2),
      mGutterTop(0),
      mGutterRight(2),
      mGutterBottom(0),
      mSoundIds{0, 0, 0}
{
    cGZWinLineInput::SetArea(0, 0, 0x80, 0x40);
    cGZWin::SetNativeBackgroundColor(ControlManager()->GetColor(kDefaultBackgroundColorId));
}

// 0x95dac5 (deleting: slot 170, 0x95dafa)
cGZWinLineInput::~cGZWinLineInput() noexcept
{
    cGZWinLineInput::Teardown();
}

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown and cGZWin overrides

// 0x95e9e7 (thunk 0x95ea15)
bool cGZWinLineInput::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinLineInput::kIID) {
        *ppv = static_cast<cIGZWinLineInput *>(this);
        AddRef();
        return true;
    }
    if (riid == 0x1u || riid == 0x22ba0121u || riid == 0xe98b2f57u) {
        *ppv = static_cast<cGZWin *>(this);
        AddRef();
        return true;
    }
    return false;
}

// 0x95e843
bool cGZWinLineInput::Activate()
{
    if (IsActivated()) return true;
    mScrollOffset = 0;
    if (cIGZWinCtrlMgr *const ctrlMgr = ControlManager()) {
        if (mFont == nullptr) SetFont(static_cast<cIGZFont *>(ctrlMgr->GetFont(kDefaultFontId)));
        if (mTextColors[1] == kUnsetColor) SetColor(1, ctrlMgr->GetColor(kDefaultDisabledColorId));
        if (mTextColors[2] == kUnsetColor) SetColor(2, ctrlMgr->GetColor(kDefaultHilitedColorId));
        if (GetNativeBackgroundColor() == kUnsetColor)
            SetNativeBackgroundColor(ctrlMgr->GetColor(kDefaultBackgroundColorId));
        if (mHighlightFillColor == kUnsetColor)
            SetHighlightFillColor(ctrlMgr->GetColor(kDefaultHighlightFillColorId));
    }
    if (mEditable) SetCursor(GetCursorManager()->GetCursor(cRZCursorManager::kIBeam), false);
    mEncoding = RZText::DefaultEncoding();
    const int32_t height = GetHeight();
    const int32_t width = GetWidth();
    SetSize(width, height);
    return cGZWin::Activate();
}

// 0x95ee1d
bool cGZWinLineInput::Teardown()
{
    Hide();
    SetFont(nullptr);
    return cGZWin::Teardown();
}

// 0x95ea20
void cGZWinLineInput::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    int32_t limits[4]{};
    GetSizeLimits(limits);
    int32_t width = right - left;
    if (width < limits[0]) width = limits[0];
    int32_t height = bottom - top;
    if (height < limits[1]) height = limits[1];
    cGZWin::SetArea(left, top, left + width, top + height);
}

// 0x95eb14
uint32_t cGZWinLineInput::SetFlag(uint32_t mask, uint32_t value)
{
    if (mask == kFlagEnabled) {
        if (static_cast<uint8_t>(value) == 0)
            GetWindow()->SetCursor(nullptr, true);
        else if (mEditable)
            SetCursor(GetCursorManager()->GetCursor(cRZCursorManager::kIBeam), false);
    }
    return cGZWin::SetFlag(mask, value);
}

// 0x95e1fb
bool cGZWinLineInput::Draw()
{
    if (mFilled) {
        mDrawContext->SetColor(GetBackgroundColor());
        mDrawContext->FillRect(AsRect(mLocalArea));
    }
    if (mFont == nullptr) return false;

    const int32_t innerLeft = mLocalArea[0] + mGutterLeft;
    const int32_t innerTop = mLocalArea[1] + mGutterTop;
    const int32_t innerRight = mLocalArea[2] - mGutterRight;
    const int32_t innerBottom = mLocalArea[3] - mGutterBottom;
    const int32_t textY = ((innerBottom - static_cast<int32_t>(mLineHeight)) - innerTop) / 2 + innerTop;

    const char *const text = mText.ToChar();
    const uint32_t textLen = mText.Strlen();

    if (GetFocus() == Self()) {
        if (mSelAnchor != mSelCaret) {
            const uint32_t visibleCount =
                mFont->FitChars(text + mScrollOffset, textLen - mScrollOffset,
                                static_cast<uint32_t>(innerRight - innerLeft), nullptr);

            int32_t selStart = std::min(static_cast<int32_t>(mSelAnchor), static_cast<int32_t>(mSelCaret));
            if (selStart < 0) selStart = 0;
            if (selStart < static_cast<int32_t>(mScrollOffset)) selStart = static_cast<int32_t>(mScrollOffset);

            int32_t selEnd = std::max(static_cast<int32_t>(mSelAnchor), static_cast<int32_t>(mSelCaret));
            if (selEnd > static_cast<int32_t>(textLen)) selEnd = static_cast<int32_t>(textLen);
            const int32_t visibleEnd = static_cast<int32_t>(visibleCount + mScrollOffset);
            if (selEnd > visibleEnd) selEnd = visibleEnd;

            int32_t xStart = selStart != 0 ? static_cast<int32_t>(mFont->GetWidth(text, static_cast<uint32_t>(selStart))) : 0;
            int32_t xEnd = static_cast<int32_t>(mFont->GetWidth(text, static_cast<uint32_t>(selEnd)));
            if (mScrollOffset != 0) {
                const int32_t scrollWidth = static_cast<int32_t>(mFont->GetWidth(text, mScrollOffset));
                xStart -= scrollWidth;
                xEnd -= scrollWidth;
            }

            if (mHighlightFillAlpha != 0.0f && mHighlightFillAlpha == 1.0f) {
                const cGZRect hiRect{innerLeft + xStart, innerTop, innerLeft + xEnd, innerBottom};
                mDrawContext->SetColor(mHighlightFillColor);
                mDrawContext->FillRect(&hiRect);
            }

            if (visibleCount != 0) DrawTextSegment(innerLeft, textY, mScrollOffset, visibleCount, 0);

            const int32_t selCount = selEnd - selStart;
            if (selCount > 0) {
                DrawTextSegment(innerLeft + xStart, textY, static_cast<uint32_t>(selStart),
                                static_cast<uint32_t>(selCount), 2);
            }
        } else {
            if (textLen != 0) {
                const uint32_t visibleCount =
                    mFont->FitChars(text + mScrollOffset, textLen - mScrollOffset,
                                    static_cast<uint32_t>(innerRight - innerLeft), nullptr);
                const int32_t colorIndex = IsFlagSet(kFlagEnabled) ? 0 : 1;
                DrawTextSegment(innerLeft, textY, mScrollOffset, visibleCount, colorIndex);
            }
            if (mEditable && mCaretPos >= mScrollOffset) {
                const uint32_t caretWidth = static_cast<int32_t>(mLineHeight) >= 0x18 ? 2u : 1u;
                int32_t caretX = innerLeft;
                if (mCaretPos != 0) {
                    const int32_t prefixWidth =
                        static_cast<int32_t>(mFont->GetWidth(text + mScrollOffset, mCaretPos - mScrollOffset));
                    caretX = (innerLeft - static_cast<int32_t>(caretWidth >> 1)) - 1 + prefixWidth;
                }
                const int32_t caretOff = static_cast<int32_t>(caretWidth);
                mDrawContext->SetColor(kCaretBlack);
                mDrawContext->SetLineWidth(static_cast<float>(caretWidth));
                mDrawContext->DrawLine(caretX, textY + caretOff, caretX,
                                       textY + static_cast<int32_t>(mLineHeight) - caretOff);
                mDrawContext->SetLineWidth(1.0f);
            }
        }
    } else if (textLen != 0) {
        const uint32_t visibleCount =
            mFont->FitChars(text + mScrollOffset, textLen - mScrollOffset,
                            static_cast<uint32_t>(innerRight - innerLeft), nullptr);
        if (visibleCount != 0) {
            const int32_t colorIndex = IsFlagSet(kFlagEnabled) ? 0 : 1;
            DrawTextSegment(innerLeft, textY, mScrollOffset, visibleCount, colorIndex);
        }
    }

    if (mOutlineStyle != kOutlineNone) DrawOutline();
    return true;
}

// 0x95dc65
bool cGZWinLineInput::OnKeyChar(uint8_t ch)
{
    if (!mEditable) return false;
    if (ch < 0x20u) {
        PlaySound(0);
        return false;
    }
    if (mCharLimit != 0xffffffffu) {
        uint32_t effectiveLen = mText.Strlen();
        if (mSelAnchor != mSelCaret) {
            const int32_t diff = static_cast<int32_t>(mSelCaret) - static_cast<int32_t>(mSelAnchor);
            effectiveLen -= static_cast<uint32_t>(diff < 0 ? -diff : diff);
        }
        if (effectiveLen >= mCharLimit) {
            PlaySound(1);
            return false;
        }
    }
    if (mSelAnchor != mSelCaret) OnKeyDown(kKeyBack, 0);
    InsertChar(static_cast<char>(ch), mCaretPos);
    ++mCaretPos;
    mSelAnchor = mCaretPos;
    mSelCaret = mCaretPos;
    EnsureCaretVisible();
    Invalidate();
    return true;
}

// 0x95dd27
bool cGZWinLineInput::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    const bool shift = (modifiers & kModifierShift) != 0;
    bool changed = false;

    switch (key) {
    case kKeyTab:
    case kKeyEscape:
        return SendWindowMessage(FocusFallback(), WindowMessage::kKeyDown, key, modifiers, 0);

    case kKeyReturn:
        if (mEditable) NotifyEnterPressed();
        if (mSelAnchor == mSelCaret) return true;
        mSelAnchor = mCaretPos;
        mSelCaret = mCaretPos;
        EnsureCaretVisible();
        Invalidate();
        return true;

    case kKeyBack:
        if (mSelAnchor != mSelCaret) {
            const int32_t selMin = std::min(static_cast<int32_t>(mSelAnchor), static_cast<int32_t>(mSelCaret));
            const int32_t selMax = std::max(static_cast<int32_t>(mSelAnchor), static_cast<int32_t>(mSelCaret));
            if (mEditable) EraseChars(static_cast<uint32_t>(selMin + 1), static_cast<uint32_t>(selMax - selMin));
            SetCaretPosition(static_cast<uint32_t>(selMin));
            changed = true;
        } else if (mCaretPos != 0 && mEditable) {
            // Fixes OOB UB in original 0x95ddfa (which passed mText.ToChar() instead of + mCaretPos); difftest runs
            // encodings 0 and 16 where PrevCharLength does not dereference arg0.
            const uint32_t prevLen = RZText::PrevCharLength(mText.ToChar() + mCaretPos, mCaretPos, mEncoding);
            // ORIGINAL-BUG: 0x95de0c passes 0-based (mCaretPos - prevLen) to 1-based EraseChars.
            EraseChars(mCaretPos - prevLen, prevLen);
            changed = true;
            mCaretPos -= prevLen;
            mSelAnchor = mCaretPos;
            mSelCaret = mCaretPos;
            if (mScrollOffset == mCaretPos) {
                const int32_t nextScroll = static_cast<int32_t>(mScrollOffset) - 10;
                mScrollOffset = nextScroll < 0 ? 0u : static_cast<uint32_t>(nextScroll);
            }
        }
        if (!changed) return true;
        EnsureCaretVisible();
        Invalidate();
        return true;

    case kKeyEnd: {
        const uint32_t len = mText.Strlen();
        if (mCaretPos == len) return true;
        mCaretPos = len;
        mSelAnchor = len;
        mSelCaret = len;
        EnsureCaretVisible();
        Invalidate();
        return true;
    }

    case kKeyHome:
        if (mCaretPos == 0) return true;
        mCaretPos = 0;
        mSelAnchor = 0;
        mSelCaret = 0;
        EnsureCaretVisible();
        Invalidate();
        return true;

    case kKeyLeft:
        if (mCaretPos == 0) {
            if (shift) return true;
            SetCaretPosition(0);
            mSelAnchor = 0;
            mSelCaret = 0;
        } else {
            // Fixes OOB UB in original 0x95e01b (which passed mText.ToChar() instead of + mCaretPos); difftest runs
            // encodings 0 and 16 where PrevCharLength does not dereference arg0.
            const uint32_t prevLen = RZText::PrevCharLength(mText.ToChar() + mCaretPos, mCaretPos, mEncoding);
            if (!shift) {
                SetCaretPosition(mCaretPos - prevLen);
                mSelAnchor = mCaretPos;
                mSelCaret = mCaretPos;
            } else {
                mCaretPos -= prevLen;
                if (static_cast<int32_t>(mSelCaret) > 0) mSelCaret -= prevLen;
            }
        }
        EnsureCaretVisible();
        Invalidate();
        return true;

    case kKeyRight: {
        const uint32_t len = mText.Strlen();
        if (mCaretPos < len) {
            const uint32_t charLen = RZText::CharLength(mText.ToChar() + mCaretPos, len - mCaretPos, mEncoding);
            if (!shift) {
                SetCaretPosition(mCaretPos + charLen);
                mSelAnchor = mCaretPos;
                mSelCaret = mCaretPos;
            } else {
                const uint32_t curLen = mText.Strlen();
                if (mCaretPos < curLen) mCaretPos += charLen;
                if (static_cast<int32_t>(mSelCaret) < static_cast<int32_t>(curLen)) mSelCaret += charLen;
            }
        } else {
            if (shift) return true;
            SetCaretPosition(len);
            const uint32_t curLen = mText.Strlen();
            mSelAnchor = curLen;
            mSelCaret = curLen;
        }
        EnsureCaretVisible();
        Invalidate();
        return true;
    }

    case kKeyDelete:
        if (mSelAnchor != mSelCaret) {
            const int32_t selMin = std::min(static_cast<int32_t>(mSelAnchor), static_cast<int32_t>(mSelCaret));
            const int32_t selMax = std::max(static_cast<int32_t>(mSelAnchor), static_cast<int32_t>(mSelCaret));
            if (mEditable) EraseChars(static_cast<uint32_t>(selMin + 1), static_cast<uint32_t>(selMax - selMin));
            SetCaretPosition(static_cast<uint32_t>(selMin));
            changed = true;
        } else {
            if (mEditable && mText.Strlen() != 0) {
                const uint32_t charLen =
                    RZText::CharLength(mText.ToChar() + mCaretPos, mText.Strlen() - mCaretPos, mEncoding);
                EraseChars(mCaretPos + 1, charLen);
                changed = true;
            }
        }
        if (!changed) return true;
        EnsureCaretVisible();
        Invalidate();
        return true;

    default:
        return true;
    }
}

// 0x95e1e1
bool cGZWinLineInput::OnFocusGained(ifaces::cIGZWin * /*previous*/)
{
    if (!mEditable) return false;
    Invalidate();
    return true;
}

// 0x95e0bf
bool cGZWinLineInput::OnFocusLost(ifaces::cIGZWin * /*next*/)
{
    Invalidate();
    return true;
}

// 0x95e0cc
bool cGZWinLineInput::OnMouseDown(int32_t x, int32_t y, uint32_t keys)
{
    if (!mEditable) {
        bool handled = true;
        void *comboRaw = nullptr;
        if (mParent->QueryInterface(kComboIid, &comboRaw)) {
            handled = SendWindowMessage(FocusFallback(), WindowMessage::kMouseDown,
                                        static_cast<uint32_t>(x), static_cast<uint32_t>(y), keys);
            static_cast<cIGZUnknown *>(comboRaw)->Release();
        }
        return handled;
    }

    if (SetCapture()) {
        if ((keys & kModifierShift) == 0) {
            SetCaretPosition(HitTestCharIndex(x));
            mSelAnchor = mCaretPos;
            mSelCaret = mCaretPos;
        } else {
            mCaretPos = HitTestCharIndex(x);
            mSelCaret = mCaretPos;
        }
        EnsureCaretVisible();
        Invalidate();
    }
    return true;
}

// 0x95e1b7
bool cGZWinLineInput::OnMouseUp(int32_t x, int32_t /*y*/, uint32_t /*keys*/)
{
    if (HasCapture()) {
        ReleaseCapture();
        mSelCaret = HitTestCharIndex(x);
    }
    return true;
}

// 0x95e182
bool cGZWinLineInput::OnMouseMove(int32_t x, int32_t /*y*/, uint32_t /*keys*/)
{
    if (HasCapture()) {
        const uint32_t pos = HitTestCharIndex(x);
        if (mSelCaret != pos) {
            mSelCaret = pos;
            Invalidate();
        }
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinLineInput overrides (face at +0xf8)

// 0x95eb79
bool cGZWinLineInput::SetFont(cIGZFont *font)
{
    if (font != nullptr) font->AddRef();
    if (mFont != nullptr) mFont->Release();
    mFont = font;
    mLineHeight = font != nullptr ? font->GetLineHeight(0, 0) : 1u;
    return true;
}

// 0x95ebcc
bool cGZWinLineInput::SetColor(uint32_t index, uint32_t color)
{
    if (static_cast<int32_t>(index) >= static_cast<int32_t>(kTextColorCount)) return false;
    const uint32_t prev = mTextColors[index];
    mTextColors[index] = color;
    if (prev != color) Invalidate();
    return true;
}

// 0x95ebbc
bool cGZWinLineInput::SetNormalColor(uint32_t color)
{
    SetColor(0, color);
    return true;
}

// 0x95e704
bool cGZWinLineInput::GetColor(uint32_t index, uint32_t *color)
{
    if (static_cast<int32_t>(index) >= static_cast<int32_t>(kTextColorCount)) return false;
    if (mTextColors[index] == kUnsetColor) return false;
    *color = mTextColors[index];
    return true;
}

// 0x95db1c
bool cGZWinLineInput::ResetColor(uint32_t index)
{
    return SetColor(index, kUnsetColor);
}

// 0x95eafa
bool cGZWinLineInput::SetFilled(bool filled)
{
    mFilled = filled;
    Invalidate();
    return true;
}

// 0x95e804
bool cGZWinLineInput::GetOutlineStyle(uint32_t *style)
{
    *style = mOutlineStyle;
    return true;
}

// 0x95ecab
bool cGZWinLineInput::SetPrimaryBorderColor(uint32_t color)
{
    return SetBorderColor(0, color);
}

// 0x95ecb9
bool cGZWinLineInput::SetBorderColor(uint32_t index, uint32_t color)
{
    const uint32_t rgb = ColorToRGB(color);
    if (static_cast<int32_t>(index) >= static_cast<int32_t>(kBorderColorCount)) return false;
    const uint32_t prev = mBorderColors[index];
    mBorderColors[index] = rgb;
    if (prev != rgb) Invalidate();
    return true;
}

// 0x95e7d6
bool cGZWinLineInput::GetBorderColor(uint32_t index, uint32_t *color)
{
    if (static_cast<int32_t>(index) >= static_cast<int32_t>(kBorderColorCount)) return false;
    *color = ColorFromRGB(mBorderColors[index]);
    return true;
}

// 0x95ec96
bool cGZWinLineInput::SetOutlined(bool outlined)
{
    return SetOutlineStyle(outlined ? kOutlineFlat : kOutlineNone);
}

// 0x95ec6a
bool cGZWinLineInput::SetHighlightFillColor(uint32_t color)
{
    mHighlightFillColor = ColorToRGB(color);
    Invalidate();
    return true;
}

// 0x95e75f
bool cGZWinLineInput::GetHighlightFillColor(uint32_t *color)
{
    *color = ColorFromRGB(mHighlightFillColor);
    return true;
}

// 0x95ec2d
bool cGZWinLineInput::SetHighlightFillAlpha(float alpha)
{
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    mHighlightFillAlpha = alpha;
    Invalidate();
    return true;
}

// 0x95e751
bool cGZWinLineInput::GetHighlightFillAlpha(float *alpha)
{
    *alpha = mHighlightFillAlpha;
    return true;
}

// 0x95e82c
uint32_t cGZWinLineInput::GetText(cIGZString *out)
{
    out->Copy(mText);
    return mText.Strlen();
}

// 0x95ed6d
bool cGZWinLineInput::SetTextFromChars(const char *text)
{
    const cRZString str(text);
    return SetText(&str);
}

// 0x95edb0
bool cGZWinLineInput::SetText(const cIGZString *text)
{
    if (text == nullptr) {
        mText.mString.erase(0);
    } else {
        mText.Copy(*text);
        if (mText.Strlen() > mCharLimit) mText.mString.resize(mCharLimit, '\0');
    }
    if (!mSuppressChangeNotify) {
        mSuppressChangeNotify = true;
        NotifyTextChanged();
    }
    mCaretPos = 0;
    mSelAnchor = 0;
    mSelCaret = 0;
    mScrollOffset = 0;
    mSuppressChangeNotify = false;
    Invalidate();
    return true;
}

// 0x95ed68
bool cGZWinLineInput::SetTextRef(const cIGZString &text)
{
    return SetText(&text);
}

// 0x95ea9c
bool cGZWinLineInput::SetCaretPosition(uint32_t position)
{
    if (position > mText.Strlen()) position = mText.Strlen();
    mCaretPos = position;
    mSelAnchor = position;
    mSelCaret = position;
    return true;
}

// 0x95eab5 (reads only the low byte of the uint32_t argument, as the original does)
bool cGZWinLineInput::SetEditable(uint32_t editable)
{
    const bool on = static_cast<uint8_t>(editable) != 0;
    mEditable = on;
    if (on)
        SetCursor(GetCursorManager()->GetCursor(cRZCursorManager::kIBeam), false);
    else
        SetCursor(nullptr, true);
    return true;
}

// 0x95e6f6
bool cGZWinLineInput::GetCharLimit(int32_t *limit)
{
    *limit = static_cast<int32_t>(mCharLimit);
    return true;
}

// 0x95ecfb
bool cGZWinLineInput::SetSelection(int32_t start, int32_t length)
{
    const uint32_t textLen = mText.Strlen();
    uint32_t selStart = static_cast<uint32_t>(start);
    if (selStart >= textLen) selStart = textLen == 0 ? 0u : textLen - 1u;
    uint32_t selLen = static_cast<uint32_t>(length);
    if (selStart + selLen > textLen) selLen = textLen - selStart;
    mSelAnchor = selStart;
    mSelCaret = selStart + selLen;
    mCaretPos = selStart + selLen;
    EnsureCaretVisible();
    Invalidate();
    return true;
}

// 0x95e812
bool cGZWinLineInput::GetSelection(int32_t *start, int32_t *length)
{
    *start = static_cast<int32_t>(mSelAnchor);
    *length = static_cast<int32_t>(mSelCaret) - static_cast<int32_t>(mSelAnchor);
    return true;
}

// 0x95ebfe
bool cGZWinLineInput::SetGutterRect(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    mGutterLeft = static_cast<int8_t>(left);
    mGutterTop = static_cast<int8_t>(top);
    mGutterRight = static_cast<int8_t>(right);
    mGutterBottom = static_cast<int8_t>(bottom);
    Invalidate();
    return true;
}

// 0x95e728
bool cGZWinLineInput::GetGutterRect(int8_t *left, int8_t *top, int8_t *right, int8_t *bottom)
{
    *left = mGutterLeft;
    *top = mGutterTop;
    *right = mGutterRight;
    *bottom = mGutterBottom;
    return true;
}

// 0x95e77d
bool cGZWinLineInput::GetSizeLimits(int32_t *limits)
{
    int32_t border = 0;
    if (mOutlineStyle == kOutlineFlat || mOutlineStyle == kOutline3d)
        border = 2;
    else if (mOutlineStyle == kOutline3dEx)
        border = 4;
    limits[0] = mGutterLeft + mGutterRight + border;
    limits[1] = mGutterTop + mGutterBottom + static_cast<int32_t>(mLineHeight) + border;
    limits[2] = kNoLimit;
    limits[3] = kNoLimit;
    return true;
}

// 0x95ed4e
bool cGZWinLineInput::SetSound(int32_t index, uint32_t soundId)
{
    if (index >= static_cast<int32_t>(kSoundCount)) return false;
    mSoundIds[index] = soundId;
    return true;
}

// 0x95e68b
bool cGZWinLineInput::PlaySound(int32_t index)
{
    const uint32_t soundId = mSoundIds[index];
    if (soundId == 0) return false;
    cIGZSndSys *const sndSys = SoundSystem();
    if (sndSys == nullptr) return false;

    void *eventRaw = nullptr;
    bool played = false;
    if (sndSys->CreateEvent(kSoundEventType, kSoundEventIid, &eventRaw, soundId, 0, 0, 0)) {
        if (eventRaw == nullptr) return false;
        played = sndSys->QueueEvent(static_cast<cIGZUnknown *>(eventRaw));
    }
    if (eventRaw != nullptr) static_cast<cIGZUnknown *>(eventRaw)->Release();
    return played;
}

// ---------------------------------------------------------------------------------------------------------
// Internal helpers

// 0x95e99c
bool cGZWinLineInput::InsertChar(char ch, uint32_t pos)
{
    if (mText.Strlen() >= mCharLimit) {
        PlaySound(1);
        return false;
    }
    mText.mString.insert(pos, 1, ch);
    NotifyTextChanged();
    return true;
}

// 0x95db56
bool cGZWinLineInput::EraseChars(uint32_t oneBasedPos, uint32_t count)
{
    if (oneBasedPos == 0 || oneBasedPos > mText.Strlen() || count == 0) return false;
    mText.mString.erase(oneBasedPos - 1, count);
    NotifyTextChanged();
    return true;
}

// 0x95db92
uint32_t cGZWinLineInput::HitTestCharIndex(int32_t x)
{
    const int32_t relX = x - mGutterLeft;
    if (relX <= 0) return mScrollOffset;

    const int32_t visibleLen = static_cast<int32_t>(mText.Strlen()) - static_cast<int32_t>(mScrollOffset);
    int32_t offset = 0;
    int32_t prevWidth = 0;
    uint32_t lastCharLen = 0;

    while (offset < visibleLen) {
        const char *const text = mText.ToChar();
        const int32_t width =
            static_cast<int32_t>(mFont->GetWidth(text + mScrollOffset, static_cast<uint32_t>(offset)));
        if (relX < width) {
            uint32_t base = mScrollOffset;
            if (relX - prevWidth <= width - relX) base -= lastCharLen;
            return base + static_cast<uint32_t>(offset);
        }
        lastCharLen = RZText::CharLength(text + mScrollOffset + offset,
                                         mText.Strlen() - mScrollOffset - static_cast<uint32_t>(offset), mEncoding);
        offset += static_cast<int32_t>(lastCharLen);
        prevWidth = width;
    }
    return mText.Strlen();
}

// 0x95ee3d
bool cGZWinLineInput::EnsureCaretVisible()
{
    const uint32_t textLen = mText.Strlen();
    if (textLen == 0) {
        mCaretPos = 0;
        mScrollOffset = 0;
        return true;
    }
    if (mScrollOffset < mCaretPos) {
        // Matches original 0x95ee3d (valid controls always have non-negative inner width).
        const int32_t maxWidth = (mLocalArea[2] - mGutterRight) - mGutterLeft - mLocalArea[0];
        for (;;) {
            const char *const text = mText.ToChar();
            const int32_t width =
                static_cast<int32_t>(mFont->GetWidth(text + mScrollOffset, mCaretPos - mScrollOffset));
            if (width <= maxWidth) break;
            const uint32_t step = RZText::CharLength(text + mScrollOffset, textLen - mScrollOffset, mEncoding);
            mScrollOffset += step;
        }
    } else {
        const int32_t lastIdx = static_cast<int32_t>(textLen) - 1;
        mScrollOffset =
            static_cast<int32_t>(mCaretPos) > lastIdx ? static_cast<uint32_t>(lastIdx) : mCaretPos;
    }
    return true;
}

// 0x95ef0e
void cGZWinLineInput::DrawTextSegment(int32_t x, int32_t y, uint32_t start, uint32_t count, int32_t colorIndex)
{
    const uint32_t color = mTextColors[colorIndex];
    const char *const text = mText.ToChar();
    if (color == kUnsetColor) {
        mFont->DrawText(mTargetBuffer, x, y, text + start, count, kFontDefaultColor, kFontDefaultColor, nullptr,
                        nullptr);
    } else {
        const cRZString segment(text + start, count);
        mFont->DrawText(mTargetBuffer, x, y, segment.ToChar(), segment.Strlen(), color, kFontDefaultColor, nullptr,
                        nullptr);
    }
}

// 0x95efe4
void cGZWinLineInput::DrawOutline()
{
    if (mOutlineStyle == kOutline3d) {
        GZWinDrawBevelRect(mDrawContext, AsRect(mLocalArea), mBorderColors[0], mBorderColors[1]);
    } else if (mOutlineStyle == kOutline3dEx) {
        cGZRect rect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
        GZWinDrawBevelRect(mDrawContext, &rect, mBorderColors[0], mBorderColors[1]);
        ++rect.left;
        ++rect.top;
        --rect.right;
        --rect.bottom;
        GZWinDrawBevelRect(mDrawContext, &rect, mBorderColors[2], mBorderColors[3]);
    } else if (mOutlineStyle == kOutlineFlat) {
        GZWinDrawFrame(mDrawContext, mLocalArea, ColorToRGB(mBorderColors[0]), 1);
    }
}

// 0x95f099
void cGZWinLineInput::NotifyTextChanged()
{
    SendWindowMessage(FocusFallback(), WindowMessage::kCommand, kNotifyTextChanged, GetID(), 0);
}

// 0x95f0bd
void cGZWinLineInput::NotifyEnterPressed()
{
    SendWindowMessage(FocusFallback(), WindowMessage::kCommand, kNotifyEnterPressed, GetID(), 0);
}
