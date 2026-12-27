#include <algorithm>
#include <iterator>
#include <new>
#include <vector>

#include "ui/cGZWinListBox.h"

#include "app/AppInit.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZStopwatch.h"
#include "ui/GZWinHelpers.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinListBox_vftable=??_7cGZWinListBox@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinListBox_cIGZWinListBox_vftable=??_7cGZWinListBox@@6BcIGZWinListBox@@@")
#pragma comment(linker, "/alternatename:_cGZWinListBox_Constructor=??0cGZWinListBox@@QAE@_N@Z")

extern "C" const uint8_t ts2_cGZWinListBox_vftable;
extern "C" const uint8_t ts2_cGZWinListBox_cIGZWinListBox_vftable;

namespace {

// Base offset of cIGZWinListBox face inside cGZWinListBox.
constexpr ptrdiff_t kListBoxFaceOffset = 0xf8;
static_assert(offsetof(cGZWinListBox, mItems) - kListBoxFaceOffset == 4, "cIGZWinListBox face at +0xf8");

constexpr uint32_t kMsgNotify = 3;
constexpr uint32_t kMsgKeyDown = 5;
constexpr uint32_t kMsgKeyUp = 6;
constexpr uint32_t kMsgMouseDown = 7;
constexpr uint32_t kMsgMouseUp = 10;
constexpr uint32_t kMsgMouseMove = 13;

constexpr uint32_t kKeyReturn = 0x0du;
constexpr uint32_t kKeyEscape = 0x1bu;
constexpr uint32_t kKeyPageUp = 0x21u;
constexpr uint32_t kKeyPageDown = 0x22u;
constexpr uint32_t kKeyUp = 0x26u;
constexpr uint32_t kKeyDown = 0x28u;

constexpr uint32_t kInputEventDropSelection = 0x0fu;
constexpr uint32_t kDrawTextFlags = 0x08000000u;
constexpr int32_t kMaxParentHeight = 0x7fffffff;
constexpr int32_t kAppendPosition = -2;

int HexDigitValue(char ch)
{
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return 10 + (ch - 'a');
    }
    if (ch >= 'A' && ch <= 'F') {
        return 10 + (ch - 'A');
    }
    return -1;
}

uint32_t ParseHexColorPrefix(const char *str)
{
    // Matches sscanf("#%02x%02x%02x", &r, &g, &b) with r=g=b=0 defaults.
    uint32_t rgb[3] = {0, 0, 0};
    if (str[0] != '#') {
        return 0xff000000u;
    }
    const char *p = str + 1;
    for (int comp = 0; comp < 3; ++comp) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '\v' || *p == '\f') {
            ++p;
        }
        int d0 = HexDigitValue(*p);
        if (d0 < 0) {
            break;
        }
        ++p;
        uint32_t val = static_cast<uint32_t>(d0);
        int d1 = HexDigitValue(*p);
        if (d1 >= 0) {
            val = (val << 4) | static_cast<uint32_t>(d1);
            ++p;
        }
        rgb[comp] = val;
    }
    return 0xff000000u | ((rgb[0] & 0xffu) << 16) | ((rgb[1] & 0xffu) << 8) | (rgb[2] & 0xffu);
}

bool IsRectEmpty(const cGZRect &rect)
{
    return rect.left >= rect.right || rect.top >= rect.bottom;
}

cIGZWinCtrlMgr *CtrlMgr()
{
    return static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
}

ifaces::cIGZWinMgr *WinMgrService()
{
    return static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
}

} // namespace

const void *cGZWinListBox::OwnVTable()
{
    return &ts2_cGZWinListBox_vftable;
}

const void *cGZWinListBox::OwnListBoxVTable()
{
    return &ts2_cGZWinListBox_cIGZWinListBox_vftable;
}

// ---------------------------------------------------------------------------------------------------------
// Construction, destruction, and COM factory

// 0x92f7c2
cGZWinListBox *__cdecl cGZWinListBox::Create()
{
    return new cGZWinListBox(false);
}

// 0x953f2f
cGZWinListBox *__fastcall cGZWinListBoxAdapters::Construct(void *memory, void *, uint32_t isDrop)
{
    return new (memory) cGZWinListBox((isDrop & 0xffu) != 0);
}

// 0x9541e1
void __fastcall cGZWinListBoxAdapters::UpdateLineMetrics(cGZWinListBox *self, void *)
{
    self->cGZWinListBox::UpdateLineMetrics();
}

// 0x953f2f
cGZWinListBox::cGZWinListBox(bool isDrop)
    : mItems(),
      mAlpha(1.0f),
      mFont(),
      mFontId(0),
      mColors{kUnsetColor, kUnsetColor, kUnsetColor, kUnsetColor, kUnsetColor, kUnsetColor},
      mSelection(-1),
      mVisibleLines(0),
      mTopLine(0),
      mLineHeight(10),
      mMinLineHeight(0),
      mIsSorted(false),
      mOutline(false),
      mSunken(false),
      mIsDrop(isDrop),
      mFitHeight(true),
      mFitWidth(false),
      mDropFrameImage(nullptr),
      mBackgroundImage(nullptr),
      mDoubleClickPending(false),
      mLastClickedLine(-1),
      mScrollbarGutterX(3),
      mScrollbarGutterY(0),
      mGutterX(3),
      mGutterY(1),
      mVScrollbar(true),
      mHScrollbar(false),
      mShowSelection(true),
      mVScrollImage(nullptr),
      mHScrollImage(nullptr),
      mVScrollImageRect{0, 0, 0, 0},
      mHScrollImageRect{0, 0, 0, 0},
      mDoubleClickTimer(new cRZStopwatch(4)),
      mPostNotifications(false),
      mVScrollCaptured(false),
      mElementCount(0)
{
    cIGZWinCtrlMgr *const ctrlMgr = CtrlMgr();
    cGZWin::SetNativeBackgroundColor(ctrlMgr->GetColor(kDefaultBackColorId));
    if (mIsDrop) {
        cGZWinListBox::SetOutline(true);
    } else {
        cGZWinListBox::SetSunken(true);
    }
}

// 0x95407c (deleting: slot 170, 0x9540d5)
cGZWinListBox::~cGZWinListBox() noexcept
{
    delete mDoubleClickTimer;
    cGZWinListBox::Teardown();
}

// ---------------------------------------------------------------------------------------------------------
// Non-virtual helpers

// 0x95655d
cIGZWinScrollbar *cGZWinListBox::GetHScrollbar()
{
    void *raw = nullptr;
    if (GetChildInterface(kHScrollId, cIGZWinScrollbar::kIID, &raw)) {
        auto *const scrollbar = static_cast<cIGZWinScrollbar *>(raw);
        // Borrowed pointer: the child window in mChildren retains the owning reference.
        scrollbar->Release();
        return scrollbar;
    }
    return nullptr;
}

// 0x956590
cIGZWinScrollbar *cGZWinListBox::GetVScrollbar()
{
    void *raw = nullptr;
    if (GetChildInterface(kVScrollId, cIGZWinScrollbar::kIID, &raw)) {
        auto *const scrollbar = static_cast<cIGZWinScrollbar *>(raw);
        // Borrowed pointer: the child window in mChildren retains the owning reference.
        scrollbar->Release();
        return scrollbar;
    }
    return nullptr;
}

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown and cGZWin overrides (+0)

// 0x9555e8 (thunk 0x955622)
bool cGZWinListBox::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinListBox::kIID) {
        if (!ppv) {
            return false;
        }
        *ppv = static_cast<cIGZWinListBox *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// 0x9550f9
bool cGZWinListBox::Activate()
{
    if (IsActivated()) {
        return true;
    }
    cIGZWinCtrlMgr *const ctrlMgr = CtrlMgr();
    if (ctrlMgr) {
        if (!mFont.Get()) {
            const uint32_t fontId = mFontId != 0 ? mFontId : kDefaultFontId;
            SetFontObject(ctrlMgr->GetFont(fontId));
        }
        if (mColors[4] == kUnsetColor) {
            mColors[4] = ctrlMgr->GetColor(kColorIdOutlineTopLeft);
        }
        if (mColors[5] == kUnsetColor) {
            mColors[5] = ctrlMgr->GetColor(kColorIdOutlineBottomRight);
        }
        if (mColors[1] == kUnsetColor) {
            mColors[1] = ctrlMgr->GetColor(kColorIdDisabledText);
        }
        if (mColors[2] == kUnsetColor) {
            mColors[2] = ctrlMgr->GetColor(kColorIdSelectedText);
        }
        if (mColors[3] == kUnsetColor) {
            mColors[3] = ctrlMgr->GetColor(kColorIdHighlight);
        }
    }
    if (mIsDrop) {
        UpdateLineMetrics();
        if (mFitHeight) {
            FitStep2();
        }
        if (mFitWidth) {
            FitStep3();
        }
        SetLineOnTop(0);
        SetLineVisible(mSelection);
        SetCapture();
        if (!mDropFrameImage && ctrlMgr) {
            SetDropFrameImage(static_cast<cIGZLegacyImage *>(ctrlMgr->GetImage(kDropFrameImageId)));
        }
    }
    LayoutVScrollbar();
    UpdateVScrollbarRange();
    UpdateLineMetrics();
    return cGZWin::Activate();
}

// 0x956213
bool cGZWinListBox::Teardown()
{
    Hide();
    if (mDropFrameImage) {
        mDropFrameImage->Release();
        mDropFrameImage = nullptr;
    }
    if (mBackgroundImage) {
        mBackgroundImage->Release();
        mBackgroundImage = nullptr;
    }
    mFont = nullptr;
    if (mVScrollImage) {
        mVScrollImage->Release();
        mVScrollImage = nullptr;
    }
    if (mHScrollImage) {
        mHScrollImage->Release();
        mHScrollImage = nullptr;
    }
    return cGZWin::Teardown();
}

// 0x955b8f
void cGZWinListBox::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    const bool sizeChanged = (right - left != GetWidth()) || (bottom - top != GetHeight());
    cGZWin::SetArea(left, top, right, bottom);
    UpdateLineMetrics();
    if (sizeChanged) {
        LayoutVScrollbar();
        UpdateVScrollbarRange();
    }
    Invalidate();
}

// 0x955c5f
uint32_t cGZWinListBox::SetFlag(uint32_t mask, uint32_t value)
{
    if (mask == kFlagEnabled) {
        if (cIGZWinScrollbar *const vscroll = GetVScrollbar()) {
            static_cast<ifaces::cIGZWin *>(vscroll->GetWindow())->SetFlag(kFlagEnabled, value);
        }
        if (cIGZWinScrollbar *const hscroll = GetHScrollbar()) {
            static_cast<ifaces::cIGZWin *>(hscroll->GetWindow())->SetFlag(kFlagEnabled, value);
        }
    }
    return cGZWin::SetFlag(mask, value);
}

// 0x954840
bool cGZWinListBox::Draw()
{
    cGZRect rect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    if (cIGZWinScrollbar *const vscroll = GetVScrollbar()) {
        const int32_t sbWidth = static_cast<ifaces::cIGZWin *>(vscroll->GetWindow())->GetWidth();
        rect.right -= static_cast<int32_t>(mScrollbarGutterX) + sbWidth;
        mTopLine = vscroll->GetValue();
    }

    if (mBackgroundImage) {
        const auto *const clip = reinterpret_cast<const cGZRect *>(mBackgroundImage->GetRect());
        mDrawContext->DrawTextureClipped(mBackgroundImage, clip, &rect, 0, 0);
    } else {
        mDrawContext->SetColor(GetBackgroundColor());
        mDrawContext->FillRect(&rect);
    }

    if (mIsDrop && mDropFrameImage) {
        const uint32_t imgH = static_cast<uint32_t>(mDropFrameImage->GetHeight());
        const uint32_t imgW = static_cast<uint32_t>(mDropFrameImage->GetWidth());
        cGZRect corner{0, 0, static_cast<int32_t>(imgW / 3), static_cast<int32_t>(imgH / 3)};
        GZWinDraw9SliceImage(mDrawContext, mDropFrameImage, &corner, &rect, false);
    }

    if (mShowSelection && mAlpha != 0.0f && mSelection > -1 && IsLineVisible(mSelection)) {
        cGZRect highlight;
        highlight.left = rect.left + 1;
        highlight.right = rect.right - 1;
        highlight.top = static_cast<int32_t>(mGutterY) + (mSelection - mTopLine) * mLineHeight + rect.top;
        highlight.bottom = highlight.top + mLineHeight;
        if (highlight.bottom > rect.bottom) {
            highlight.bottom = rect.bottom;
        }
        if (mAlpha == 1.0f) {
            mDrawContext->SetColor(mColors[3]);
            mDrawContext->FillRect(&highlight);
        }
    }

    if (cIGZFont *const font = mFont.Get()) {
        auto it = mItems.begin();
        int32_t itemIndex = 0;
        while (itemIndex < mTopLine && it != mItems.end()) {
            ++it;
            ++itemIndex;
        }

        const int32_t textLeft = rect.left + static_cast<int32_t>(mGutterX);
        const int32_t textWidth = (rect.right - static_cast<int32_t>(mGutterX)) - textLeft;
        const int32_t fontHeight = font->GetLineSpacing();
        int32_t textY = rect.top + (mLineHeight - fontHeight) / 2 + static_cast<int32_t>(mGutterY);

        cRZString line;
        uint32_t textColor = 0;
        for (int32_t visibleIndex = 0; it != mItems.end() && visibleIndex < mVisibleLines;
             ++visibleIndex, ++it, ++itemIndex, textY += mLineHeight) {
            line.mString = it->text.mString;
            bool hasColor = false;
            if (IsFlagSet(kFlagEnabled)) {
                const uint32_t rgb = (itemIndex == mSelection && mShowSelection) ? mColors[2] : mColors[0];
                hasColor = (rgb != kUnsetColor);
                if (hasColor) {
                    textColor = ColorFromRGB(rgb);
                }
                if (line.StartsWith("#", 1, true)) {
                    if (line.StartsWith("##", 2, true)) {
                        line.mString = line.mString.substr(1);
                    } else if (line.mString.size() >= 7) {
                        hasColor = true;
                        // Original appends a NUL byte before scanning the #RRGGBB prefix, increasing
                        // line.mString.size() by 1 for the subsequent substr(7) / FitChars length.
                        line.mString.push_back('\0');
                        const uint32_t parsedRgb = ParseHexColorPrefix(line.mString.c_str());
                        textColor = ColorFromRGB(parsedRgb);
                        line.mString = line.mString.substr(7);
                    } else {
                        line.mString.clear();
                    }
                }
            } else {
                const uint32_t rgb = mColors[1];
                hasColor = (rgb != kUnsetColor);
                if (hasColor) {
                    textColor = ColorFromRGB(rgb);
                }
                if (line.StartsWith("#", 1, true)) {
                    if (line.StartsWith("##", 2, true)) {
                        line.mString = line.mString.substr(1);
                    } else if (line.mString.size() >= 7) {
                        line.mString = line.mString.substr(7);
                    } else {
                        line.mString.clear();
                    }
                }
            }

            if (!line.mString.empty()) {
                const uint32_t fitChars = font->FitChars(
                    line.mString.c_str(), static_cast<uint32_t>(line.mString.size()),
                    static_cast<uint32_t>(textWidth), nullptr);
                font->DrawText(mTargetBuffer, textLeft, textY, line.mString.c_str(), fitChars,
                               hasColor ? textColor : 0u, kDrawTextFlags, nullptr, nullptr);
            }
        }

        if (mSunken) {
            GZWinDrawBevelRect(mDrawContext, &rect, mColors[4], mColors[5]);
        } else if (mOutline) {
            GZWinDrawFrame(mDrawContext, &rect.left, mColors[4], 1);
        }
    }
    return true;
}

// 0x9542c2
bool cGZWinListBox::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    const int32_t oldSelection = mSelection;
    if (key == kKeyReturn) {
        SetInitialSelection(oldSelection, true);
        if (!mIsDrop) {
            return NotifyDoubleClick();
        }
        NotifyDropSelection(mSelection);
        return true;
    }
    if (key == kKeyEscape) {
        if (!mIsDrop) {
            return SendWindowMessage(FocusFallback(), kMsgKeyDown, kKeyEscape, modifiers, 0);
        }
        NotifyDropSelection(-1);
        return true;
    }
    if (key == kKeyPageUp) {
        PageUp();
        if (mSelection != oldSelection) {
            SetInitialSelection(mSelection, true);
        }
        return true;
    }
    if (key == kKeyPageDown) {
        PageDown();
    } else if (key == kKeyUp) {
        SelectPrevious();
    } else if (key == kKeyDown) {
        SelectNext();
    } else {
        if (mIsDrop) {
            return true;
        }
        return SendWindowMessage(FocusFallback(), kMsgKeyDown, key, modifiers, 0);
    }
    if (mSelection != oldSelection) {
        SetInitialSelection(mSelection, true);
    }
    return true;
}

// 0x9543d5
bool cGZWinListBox::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    if (!mIsDrop) {
        return SendWindowMessage(FocusFallback(), kMsgKeyUp, key, modifiers, 0);
    }
    return true;
}

// 0x9543fc
bool cGZWinListBox::OnMouseDown(int32_t x, int32_t y, uint32_t keys)
{
    const int32_t hit = HitTestLine(x, y, true);
    if (HasCapture()) {
        if (!ContainsPoint(static_cast<uint32_t>(x), static_cast<uint32_t>(y))) {
            NotifyDropSelection(-1);
            return true;
        }
        if (cIGZWinScrollbar *const vscroll = GetVScrollbar()) {
            auto *const sbWin = static_cast<ifaces::cIGZWin *>(vscroll->GetWindow());
            int32_t sbX = x;
            int32_t sbY = y;
            ConvertPointTo(sbWin, &sbX, &sbY);
            if (sbX >= 0 && sbY >= 0 && sbX < sbWin->GetWidth() && sbY < sbWin->GetHeight()) {
                WindowMessage msg{kMsgMouseDown, sbX, sbY, keys};
                const bool handled = sbWin->DoMessage(&msg);
                mVScrollCaptured = (WinMgrService()->GetCapture() == sbWin);
                SetCapture();
                return handled;
            }
        }
        NotifyDropSelection(hit);
        return true;
    }

    SetCapture();
    if (hit < GetElementCount() && hit != GetInitialSelection()) {
        SetInitialSelection(hit, true);
    }
    if (mLastClickedLine == hit) {
        const uint32_t doubleClickMs = CtrlMgr()->GetUnidentifiedD4();
        if (mDoubleClickTimer->Elapsed() < doubleClickMs) {
            mDoubleClickPending = true;
        }
    } else {
        mLastClickedLine = hit;
    }
    mDoubleClickTimer->Restart();
    return true;
}

// 0x9546e3
bool cGZWinListBox::OnMouseUp(int32_t x, int32_t y, uint32_t keys)
{
    if (!HasCapture()) {
        return true;
    }
    if (mIsDrop) {
        if (mVScrollCaptured || ContainsPoint(static_cast<uint32_t>(x), static_cast<uint32_t>(y))) {
            if (cIGZWinScrollbar *const vscroll = GetVScrollbar()) {
                auto *const sbWin = static_cast<ifaces::cIGZWin *>(vscroll->GetWindow());
                int32_t sbX = x;
                int32_t sbY = y;
                ConvertPointTo(sbWin, &sbX, &sbY);
                if (mVScrollCaptured ||
                    (sbX >= 0 && sbY >= 0 && sbX < sbWin->GetWidth() && sbY < sbWin->GetHeight())) {
                    WindowMessage msg{kMsgMouseUp, sbX, sbY, keys};
                    if (mVScrollCaptured) {
                        WinMgrService()->SetCapture(sbWin);
                    }
                    const bool handled = sbWin->DoMessage(&msg);
                    // ORIGINAL-BUG: 0x95482c uses setne instead of sete (unlike OnMouseDown 0x9544f3 and OnMouseMove 0x954681).
                    mVScrollCaptured = (WinMgrService()->GetCapture() != sbWin);
                    SetCapture();
                    return handled;
                }
            }
        }
    } else {
        ReleaseCapture();
    }

    if (mDoubleClickPending) {
        NotifyDoubleClick();
        mLastClickedLine = -1;
        mDoubleClickPending = false;
    }
    return true;
}

// 0x954585
bool cGZWinListBox::OnMouseMove(int32_t x, int32_t y, uint32_t keys)
{
    if (!HasCapture() || !mIsDrop) {
        return true;
    }
    if (!mVScrollCaptured && !ContainsPoint(static_cast<uint32_t>(x), static_cast<uint32_t>(y))) {
        return true;
    }
    if (cIGZWinScrollbar *const vscroll = GetVScrollbar()) {
        auto *const sbWin = static_cast<ifaces::cIGZWin *>(vscroll->GetWindow());
        int32_t sbX = x;
        int32_t sbY = y;
        ConvertPointTo(sbWin, &sbX, &sbY);
        if (mVScrollCaptured ||
            (sbX >= 0 && sbY >= 0 && sbX < sbWin->GetWidth() && sbY < sbWin->GetHeight())) {
            if (mVScrollCaptured) {
                WinMgrService()->SetCapture(sbWin);
            }
            WindowMessage msg{kMsgMouseMove, sbX, sbY, keys};
            const bool handled = sbWin->DoMessage(&msg);
            mVScrollCaptured = (WinMgrService()->GetCapture() == sbWin);
            SetCapture();
            return handled;
        }
    }
    const int32_t line = (y - static_cast<int32_t>(mGutterY)) / mLineHeight + mTopLine;
    if (mSelection != line && line < GetElementCount()) {
        SetInitialSelection(line, false);
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinListBox own virtuals (+0 slots 173..189)

// 0x9556fe
bool cGZWinListBox::RemoveElementByString(const cRZString *text)
{
    int32_t index = 0;
    if (!FindElementIndex(&index, text)) {
        return false;
    }
    return RemoveElements(index, 1);
}

// 0x9542a1
bool cGZWinListBox::OnKeyCharJump(char ch)
{
    if (!HasCapture()) {
        SelectByFirstChar(ch);
    }
    return false;
}

// 0x955eec
void cGZWinListBox::SetDropFrameImage(cIGZLegacyImage *image)
{
    if (image) {
        image->AddRef();
    }
    if (mDropFrameImage) {
        mDropFrameImage->Release();
    }
    mDropFrameImage = image;
}

// 0x95503d
bool cGZWinListBox::GetElementText(int32_t index, cIGZString *out)
{
    ListBoxItem *const item = GetElementPtr(index);
    if (!item) {
        return false;
    }
    out->Copy(item->text);
    return true;
}

// 0x954e74
bool cGZWinListBox::FindElementIndex(int32_t *outIndex, const cRZString *text)
{
    int32_t index = 0;
    for (const ListBoxItem &item : mItems) {
        if (item.text.mString == text->mString) {
            *outIndex = index;
            return true;
        }
        ++index;
    }
    return false;
}

// 0x9541e1
void cGZWinListBox::UpdateLineMetrics()
{
    int32_t height = mMinLineHeight;
    mLineHeight = height;
    if (mBackgroundImage) {
        const int32_t imgH = mBackgroundImage->GetHeight();
        if (height <= imgH) {
            height = mBackgroundImage->GetHeight();
        }
        mLineHeight = height;
    }
    if (cIGZFont *const font = mFont.Get()) {
        const int32_t fontH = font->GetLineSpacing();
        height = mLineHeight;
        if (height <= fontH) {
            height = font->GetLineSpacing();
        }
        mLineHeight = height;
    }
    if (height == 0) {
        mVisibleLines = 0;
    } else {
        mVisibleLines = (GetHeight() - static_cast<int32_t>(mGutterY) * 2) / mLineHeight;
    }
}

// 0x954dc4
cGZWinListBox::ListBoxItem *cGZWinListBox::GetElementPtr(int32_t index)
{
    if (index < 0 || index > mElementCount - 1) {
        return nullptr;
    }
    auto it = mItems.begin();
    std::advance(it, index);
    return &*it;
}

// 0x955293
bool cGZWinListBox::InsertElementRaw(int32_t position, const ListBoxItem *item)
{
    auto it = mItems.end();
    if (position == 0) {
        it = mItems.begin();
    } else if (position != kAppendPosition && position < GetElementCount()) {
        bool found = false;
        int32_t i = 0;
        for (auto cur = mItems.begin(); cur != mItems.end(); ++cur, ++i) {
            if (i == position) {
                it = cur;
                found = true;
                break;
            }
        }
        if (!found) {
            // ORIGINAL-BUG: 0x955293 position < 0 other than -2 bumps mElementCount without inserting.
            ++mElementCount;
            return true;
        }
    }
    mItems.emplace(it, *item);
    ++mElementCount;
    return true;
}

// 0x956025
void cGZWinListBox::UpdateVScrollbarRange()
{
    cIGZWinScrollbar *const vscroll = GetVScrollbar();
    if (!vscroll || mVisibleLines == 0) {
        return;
    }
    int32_t maxVal = GetElementCount() - mVisibleLines;
    if (maxVal < 0) {
        maxVal = 0;
    }
    vscroll->SetRange(0, maxVal);
    vscroll->SetLinePageCount(maxVal, GetElementCount() / mVisibleLines + 1);
    vscroll->SetValue(GetTopLine());
}

// 0x955f94
void cGZWinListBox::LayoutVScrollbar()
{
    cIGZWinScrollbar *const vscroll = GetVScrollbar();
    if (!vscroll) {
        return;
    }
    const int32_t sbWidth = static_cast<ifaces::cIGZWin *>(vscroll->GetWindow())->GetWidth();
    const int32_t width = GetWidth();
    const int32_t height = GetHeight();
    static_cast<ifaces::cIGZWin *>(vscroll->GetWindow())->SetArea(width - sbWidth, 0, width, height);
}

// 0x9540f7
bool cGZWinListBox::CreateScrollbars(bool vertical, bool /*horizontal*/)
{
    if (vertical && mVScrollbar && !HasChildWithID(kVScrollId)) {
        auto *const vscroll =
            static_cast<cIGZWinScrollbar *>(CtrlMgr()->CreateScrollbar(kVScrollId, cIGZWinScrollbar::kVertical, 0, 0, 0));
        if (vscroll && mVScrollImage) {
            const int32_t *const rect = IsRectEmpty(mVScrollImageRect)
                                            ? mVScrollImage->GetRect()
                                            : reinterpret_cast<const int32_t *>(&mVScrollImageRect);
            vscroll->SetImage(rect, mVScrollImage, 0);
        }
        static_cast<ifaces::cIGZWin *>(vscroll->GetWindow())->SetWidth(16);
        InsertChild(static_cast<ifaces::cIGZWin *>(vscroll->GetWindow()));
        BringChildToFront(static_cast<ifaces::cIGZWin *>(vscroll->GetWindow()));
        LayoutVScrollbar();
        UpdateVScrollbarRange();
        vscroll->Release();
    }
    return true;
}

// 0x955675
void cGZWinListBox::DestroyScrollbars(bool vertical, bool horizontal)
{
    if (vertical) {
        if (ifaces::cIGZWin *const child = GetChildWindowFromID(kVScrollId)) {
            DestroyWindow(child);
        }
    }
    if (horizontal) {
        if (ifaces::cIGZWin *const child = GetChildWindowFromID(kHScrollId)) {
            DestroyWindow(child);
        }
    }
}

// 0x9564c3
bool cGZWinListBox::NotifySelectionChanged()
{
    const uint32_t sel = static_cast<uint32_t>(GetInitialSelection());
    const uint32_t id = GetID();
    if (!mPostNotifications) {
        SendWindowMessage(FocusFallback(), kMsgNotify, kNotifySelectionChanged, id, sel);
    } else {
        PostWindowMessage(FocusFallback(), kMsgNotify, kNotifySelectionChanged, id, sel);
    }
    return true;
}

// 0x956463
bool cGZWinListBox::NotifyDoubleClick()
{
    const uint32_t sel = static_cast<uint32_t>(GetInitialSelection());
    const uint32_t id = GetID();
    if (!mPostNotifications) {
        SendWindowMessage(FocusFallback(), kMsgNotify, kNotifyDoubleClick, id, sel);
    } else {
        PostWindowMessage(FocusFallback(), kMsgNotify, kNotifyDoubleClick, id, sel);
    }
    return true;
}

// 0x956523
bool cGZWinListBox::NotifyDropSelection(int32_t index)
{
    if (!mIsDrop) {
        return false;
    }
    GetWinMgr()->SendInputEvent(kInputEventDropSelection, reinterpret_cast<uintptr_t>(GetWindow()),
                                static_cast<uint32_t>(index));
    return true;
}

// 0x5fc185 (folded)
bool cGZWinListBox::OnSelectionChanged()
{
    return NotifySelectionChanged();
}

// 0x9565c3
bool cGZWinListBox::OnDoubleClick()
{
    return NotifyDoubleClick();
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinListBox (+0xf8)

// 0x955732
bool cGZWinListBox::RemoveElements(int32_t startIndex, uint32_t count)
{
    const int32_t total = GetElementCount();
    if (startIndex < 0) {
        return false;
    }
    uint32_t removeCount = count;
    if (static_cast<uint32_t>(total - startIndex) < count) {
        removeCount = static_cast<uint32_t>(total - startIndex);
    }
    if (total < startIndex + static_cast<int32_t>(removeCount)) {
        return false;
    }
    if (removeCount == 0) {
        return true;
    }

    auto first = mItems.begin();
    std::advance(first, startIndex);
    auto last = first;
    for (uint32_t i = 0; i < removeCount; ++i) {
        ++last;
    }
    mItems.erase(first, last);
    mElementCount -= static_cast<int32_t>(removeCount);

    int32_t newTop = mTopLine;
    if (startIndex < newTop) {
        --newTop;
    }
    SetLineOnTop(newTop);

    const uint32_t curSel = static_cast<uint32_t>(mSelection);
    if (curSel >= static_cast<uint32_t>(startIndex + static_cast<int32_t>(removeCount))) {
        SetInitialSelection(static_cast<int32_t>(curSel - removeCount), true);
    } else if (mSelection >= startIndex) {
        const int32_t clamped = (startIndex < total - 1) ? startIndex : (total - 1);
        SetInitialSelection(clamped, true);
    }

    if (mIsDrop) {
        if (mFitHeight) {
            FitStep2();
        }
        if (mFitWidth) {
            FitStep3();
        }
    }

    if (!GetVScrollbar() || GetElementCount() > mVisibleLines) {
        LayoutVScrollbar();
        UpdateVScrollbarRange();
    } else {
        DestroyScrollbars(true, false);
        SetLineOnTop(0);
    }
    Invalidate();
    return true;
}

// 0x9556be
bool cGZWinListBox::RemoveElement(const cIGZString *text)
{
    cRZString copy(*text);
    return RemoveElementByString(&copy);
}

// 0x95562d
void cGZWinListBox::ClearElements()
{
    mItems.clear();
    mElementCount = 0;
    mSelection = -1;
    mTopLine = 0;
    UpdateLineMetrics();
    DestroyScrollbars(true, true);
    Invalidate();
}

// 0x955307
bool cGZWinListBox::AddElement(const cIGZString *text, int32_t position, uint32_t data)
{
    const int32_t count = GetElementCount();
    int32_t insertPos = count;
    if (position != -2 && position <= count) {
        insertPos = position < 0 ? 0 : position;
    }
    ListBoxItem item;
    item.text.Copy(*text);
    item.data = data;
    InsertElementRaw(insertPos, &item);

    if (count == 0 && mSelection != -1) {
        SetInitialSelection(0, true);
    } else if (insertPos <= mSelection && mSelection != -1) {
        SetInitialSelection(mSelection + 1, true);
    }

    if (mIsDrop) {
        if (mFitHeight) {
            FitStep2();
        }
        if (mFitWidth) {
            FitStep3();
        }
    }

    if (!GetVScrollbar() && GetElementCount() > mVisibleLines) {
        CreateScrollbars(true, false);
    } else {
        LayoutVScrollbar();
        UpdateVScrollbarRange();
    }
    Invalidate();
    return true;
}

// 0x9554c3
bool cGZWinListBox::SetElement(const cIGZString *text, int32_t index, uint32_t data)
{
    const int32_t count = GetElementCount();
    if (count == 0) {
        return false;
    }
    if (index == -2 || index >= count) {
        index = count - 1;
    } else if (index < 0) {
        index = 0;
    }
    ListBoxItem *const item = GetElementPtr(index);
    if (!item) {
        return false;
    }
    item->text.Copy(*text);
    item->data = data;
    if (mIsDrop) {
        if (mFitHeight) {
            FitStep2();
        }
        if (mFitWidth) {
            FitStep3();
        }
    }
    Invalidate();
    return true;
}

// 0x955443
bool cGZWinListBox::SetElementText(const cIGZString *text, int32_t index)
{
    const int32_t count = GetElementCount();
    if (count == 0) {
        return false;
    }
    if (index == -2 || index >= count) {
        index = count - 1;
    } else if (index < 0) {
        index = 0;
    }
    ListBoxItem *const item = GetElementPtr(index);
    if (!item) {
        return false;
    }
    item->text.Copy(*text);
    if (mIsDrop) {
        if (mFitHeight) {
            FitStep2();
        }
        if (mFitWidth) {
            FitStep3();
        }
    }
    Invalidate();
    return true;
}

// 0x955a2a
bool cGZWinListBox::FitStep1()
{
    if (mLineHeight == 0) {
        return false;
    }
    const int32_t height = GetHeight();
    const int32_t gutter2 = static_cast<int32_t>(mGutterY) * 2;
    const int32_t lines = (height - gutter2) / mLineHeight;
    const int32_t snappedHeight = lines * mLineHeight + gutter2;
    if (snappedHeight != height) {
        SetHeight(snappedHeight);
        mVisibleLines = lines;
    }
    LayoutVScrollbar();
    UpdateVScrollbarRange();
    Invalidate();
    return true;
}

// 0x9560ca
bool cGZWinListBox::SetInitialSelection(int32_t index, bool notify)
{
    int32_t clamped = index;
    if (index != -1) {
        if (index < 0 || index >= GetElementCount()) {
            clamped = index < 0 ? 0 : index;
            if (clamped >= GetElementCount()) {
                clamped = GetElementCount() - 1;
            }
        }
    }
    if (clamped != mSelection) {
        mSelection = clamped;
        if (clamped >= 0 && !IsLineVisible(clamped)) {
            SetLineVisible(clamped);
        }
    }
    if (notify && !mIsDrop) {
        NotifySelectionChanged();
    }
    Invalidate();
    return true;
}

// 0x956152
bool cGZWinListBox::SelectByData(uint32_t data, bool notify)
{
    int32_t index = 0;
    auto it = mItems.begin();
    while (true) {
        if (it == mItems.end()) {
            return false;
        }
        if (it->data == data) {
            break;
        }
        ++it;
        ++index;
    }
    if (index != mSelection) {
        mSelection = index;
        if (index >= 0 && !IsLineVisible(index)) {
            SetLineVisible(index);
        }
    }
    if (notify && !mIsDrop) {
        NotifySelectionChanged();
    }
    Invalidate();
    return true;
}

// 0x954fd0
uint32_t cGZWinListBox::GetSelectedData()
{
    if (mSelection >= 0 && mSelection < mElementCount) {
        auto it = mItems.begin();
        std::advance(it, mSelection);
        return it->data;
    }
    return 0;
}

// 0x9561c5
void cGZWinListBox::SortStep1()
{
    if (!mIsSorted) {
        mIsSorted = true;
        SortStep2();
    }
}

// 0x95628a
void cGZWinListBox::SortStep2()
{
    cRZString selectedText;
    cIGZLanguageUtility *const langUtil = appinit::LanguageManager()->GetLanguageUtility(0);
    if (mSelection >= 0) {
        GetElementText(mSelection, &selectedText);
    }

    std::vector<ListBoxItem> sorted(mItems.size());
    std::copy(mItems.begin(), mItems.end(), sorted.begin());
    std::sort(sorted.begin(), sorted.end(), [langUtil](const ListBoxItem &a, const ListBoxItem &b) {
        return langUtil->Compare(&a.text, &b.text, true) < 0;
    });

    auto dst = mItems.begin();
    for (const ListBoxItem &src : sorted) {
        dst->text.mString = src.text.mString;
        dst->data = src.data;
        ++dst;
    }

    if (mSelection != -1) {
        int32_t newIndex = 0;
        FindElementIndex(&newIndex, &selectedText);
        SetInitialSelection(newIndex, true);
    }
}

// 0x955c55
void cGZWinListBox::SetDrop(bool drop)
{
    mIsDrop = drop;
}

// 0x954dc0
bool cGZWinListBox::IsDrop()
{
    return mIsDrop;
}

// 0x955060
void cGZWinListBox::GetContentRect(cGZRect *outRect)
{
    GetArea(reinterpret_cast<int32_t *>(outRect));
    const int32_t width = outRect->right - outRect->left;
    const int32_t height = outRect->bottom - outRect->top;
    outRect->left = static_cast<int32_t>(mGutterX);
    outRect->right = width - static_cast<int32_t>(mGutterX);
    outRect->top = static_cast<int32_t>(mGutterY);
    outRect->bottom = height - static_cast<int32_t>(mGutterY);
    if (cIGZWinScrollbar *const vscroll = GetVScrollbar()) {
        const int32_t sbWidth = static_cast<ifaces::cIGZWin *>(vscroll->GetWindow())->GetWidth();
        outRect->right -= static_cast<int32_t>(mScrollbarGutterX) + sbWidth;
    }
}

// 0x955577
bool cGZWinListBox::SelectPrevious()
{
    if (GetElementCount() != 0 && mSelection > 0) {
        SetInitialSelection(mSelection - 1, false);
        return true;
    }
    return false;
}

// 0x95554e
bool cGZWinListBox::SelectNext()
{
    const int32_t count = GetElementCount();
    if (count > 0 && mSelection < count - 1) {
        SetInitialSelection(mSelection + 1, false);
        return true;
    }
    return false;
}

// 0x955b72
bool cGZWinListBox::ScrollToTop()
{
    if (GetElementCount() > 0) {
        SetLineOnTop(0);
        return true;
    }
    return false;
}

// 0x955b0b
bool cGZWinListBox::ScrollToBottom()
{
    const int32_t count = GetElementCount();
    if (count > 0) {
        SetLineOnTop(count > mVisibleLines ? count - mVisibleLines : 0);
    }
    return true;
}

// 0x955ad9
bool cGZWinListBox::PageUp()
{
    if (GetElementCount() > 0) {
        int32_t target = mTopLine - mVisibleLines + 1;
        if (target < 0) {
            target = 0;
        }
        SetLineOnTop(target);
        SetInitialSelection(target, false);
    }
    return true;
}

// 0x955aa0
bool cGZWinListBox::PageDown()
{
    const int32_t top = mTopLine;
    const int32_t count = GetElementCount();
    if (count > 0 && mTopLine < count - mVisibleLines) {
        const int32_t newTop = top + mVisibleLines - 1;
        SetLineOnTop(newTop);
        SetInitialSelection(newTop + mVisibleLines, false);
    }
    return true;
}

// 0x955427
bool cGZWinListBox::IsLineVisible(int32_t line)
{
    return line >= mTopLine && line < mTopLine + mVisibleLines;
}

// 0x95559d
void cGZWinListBox::SetLineVisible(int32_t line)
{
    if (line < mTopLine) {
        SetLineOnTop(line);
    } else if (line > mTopLine + mVisibleLines - 1) {
        SetLineOnTop(line - mVisibleLines + 1);
    }
    UpdateVScrollbarRange();
    Invalidate();
}

// 0x955b2f
bool cGZWinListBox::SelectByFirstChar(char ch)
{
    int32_t index = 0;
    for (const ListBoxItem &item : mItems) {
        if (item.text.StartsWith(&ch, 1, true)) {
            SetInitialSelection(index, true);
            return true;
        }
        ++index;
    }
    return false;
}

// 0x955de3
void cGZWinListBox::SetLineOnTop(int32_t line)
{
    mTopLine = line;
    if (GetElementCount() > mVisibleLines) {
        if (mTopLine > GetElementCount() - mVisibleLines) {
            mTopLine = GetElementCount() - mVisibleLines;
        }
    }
    if (mTopLine < 0) {
        mTopLine = 0;
    }
    UpdateVScrollbarRange();
    Invalidate();
}

// 0x954ef6
int32_t cGZWinListBox::HitTestLine(int32_t /*x*/, int32_t y, bool clamp)
{
    const int32_t count = GetElementCount();
    if (count == 0) {
        return -1;
    }
    if (y < 0 && clamp) {
        y = 0;
    }
    if (y >= GetHeight() && clamp) {
        y = GetHeight() - 1;
    }
    int32_t line = (y - static_cast<int32_t>(mGutterY)) / mLineHeight + mTopLine;
    if (line >= count) {
        line = clamp ? (count - 1) : -1;
    }
    return line;
}

// 0x95428e
bool cGZWinListBox::SetScrollbars(bool vertical, bool horizontal)
{
    mVScrollbar = vertical;
    mHScrollbar = horizontal;
    return true;
}

// 0x9541ca
bool cGZWinListBox::GetScrollbars(int8_t *vertical, int8_t *horizontal)
{
    *vertical = mVScrollbar ? 1 : 0;
    *horizontal = mHScrollbar ? 1 : 0;
    return true;
}

// 0x955e45
void cGZWinListBox::SetBackgroundImage(cIGZLegacyImage *image)
{
    if (image) {
        image->AddRef();
    }
    if (mBackgroundImage) {
        mBackgroundImage->Release();
    }
    mBackgroundImage = image;
}

// 0x955d22
bool cGZWinListBox::SetFont(uint32_t font)
{
    mFontId = font;
    if (IsActivated() || mFont.Get() != nullptr) {
        const uint32_t id = mFontId != 0 ? mFontId : kDefaultFontId;
        SetFontObject(CtrlMgr()->GetFont(id));
    }
    return true;
}

// 0x954e31
bool cGZWinListBox::GetFont(uint32_t *font)
{
    if (mFontId != 0) {
        *font = mFontId;
        return true;
    }
    return false;
}

// 0x955cbd
void cGZWinListBox::SetFontObject(cIGZUnknown *font)
{
    mFont.Assign(static_cast<cIGZFont *>(font));
    UpdateLineMetrics();
}

// 0x955cde
bool cGZWinListBox::SetColor(uint32_t index, uint32_t color)
{
    if (index >= kColorCount) {
        return false;
    }
    const uint32_t rgb = ColorToRGB(color);
    const uint32_t prev = mColors[index];
    mColors[index] = rgb;
    // ORIGINAL-BUG: 0x955d0a invalidates when unchanged (prev == rgb) instead of when changed.
    if (prev == rgb) {
        Invalidate();
    }
    return true;
}

// 0x954dfe
bool cGZWinListBox::GetColor(uint32_t index, uint32_t *color)
{
    if (index < kColorCount && mColors[index] != kUnsetColor) {
        *color = ColorFromRGB(mColors[index]);
        return true;
    }
    return false;
}

// 0x954276
bool cGZWinListBox::ResetColor(uint32_t index)
{
    return SetColorRGB(index, kUnsetColor);
}

// 0x955d9a
void cGZWinListBox::SetShowSelection(bool show)
{
    mShowSelection = show;
}

// 0x954e70
bool cGZWinListBox::GetShowSelection()
{
    return mShowSelection;
}

// 0x955da4
void cGZWinListBox::SetAlpha(float alpha)
{
    mAlpha = (alpha > 1.0f) ? 1.0f : ((alpha < 0.0f) ? 0.0f : alpha);
    Invalidate();
}

// 0x95586a
bool cGZWinListBox::FitStep2()
{
    if (!mIsDrop) {
        return false;
    }
    const int32_t count = GetElementCount();
    mFitHeight = true;
    if (count < mVisibleLines || count <= 0) {
        return false;
    }
    const int32_t neededHeight = mLineHeight * count + static_cast<int32_t>(mGutterY) * 2;
    const int32_t parentHeight = GetParent() ? GetParent()->GetHeight() : kMaxParentHeight;
    const int32_t maxHeight = parentHeight - GetTop() - 2;
    if (neededHeight <= maxHeight) {
        SetSize(GetWidth(), neededHeight);
        mVisibleLines = count;
        SetLineOnTop(0);
        DestroyScrollbars(true, false);
    } else {
        SetSize(GetWidth(), maxHeight);
        mVisibleLines = (maxHeight - static_cast<int32_t>(mGutterY) * 2) / mLineHeight;
        CreateScrollbars(true, false);
        FitStep1();
    }
    LayoutVScrollbar();
    UpdateVScrollbarRange();
    Invalidate();
    return true;
}

// 0x95598a
bool cGZWinListBox::FitStep3()
{
    if (!mIsDrop) {
        return false;
    }
    uint32_t maxWidth = 1;
    mFitWidth = true;
    if (!mItems.empty()) {
        if (!mFont.Get()) {
            SetFontObject(CtrlMgr()->GetFont(kDefaultFontId));
        }
        cIGZFont *const font = mFont.Get();
        for (const ListBoxItem &item : mItems) {
            uint32_t used = static_cast<uint32_t>(item.text.mString.size());
            const uint32_t width = font->GetTrimmedWidth(item.text.mString.c_str(), used, &used);
            if (maxWidth < width) {
                maxWidth = width;
            }
        }
    }
    SetWidth(static_cast<int32_t>(maxWidth) + static_cast<int32_t>(mGutterX) * 2);
    return true;
}

// 0x955003
bool cGZWinListBox::GetElement(int32_t index, cIGZString *text, uint32_t *outData)
{
    ListBoxItem *const item = GetElementPtr(index);
    if (!item) {
        return false;
    }
    text->Copy(item->text);
    if (outData) {
        *outData = item->data;
    }
    return true;
}

// 0x954eb4
bool cGZWinListBox::FindElement(int32_t *outIndex, const cIGZString *text)
{
    int32_t index = 0;
    for (const ListBoxItem &item : mItems) {
        if (text->IsEqual(&item.text, true)) {
            *outIndex = index;
            return true;
        }
        ++index;
    }
    return false;
}

// 0x955ed0 (eax-ignored: tail-calls void cGZWin::Invalidate; callers ignore eax)
void cGZWinListBox::SetOutline(bool outline)
{
    mOutline = outline;
    mSunken = false;
    Invalidate();
}

// 0x955c39 (eax-ignored: tail-calls void cGZWin::Invalidate; callers ignore eax)
void cGZWinListBox::SetSunken(bool sunken)
{
    mSunken = sunken;
    mOutline = false;
    Invalidate();
}

// 0x954dbc
bool cGZWinListBox::IsSunken()
{
    return mSunken;
}

// 0x95609b
bool cGZWinListBox::SetScrollbarGutters(int32_t x, int32_t y)
{
    mScrollbarGutterX = static_cast<int8_t>(x);
    mScrollbarGutterY = static_cast<int8_t>(y);
    UpdateLineMetrics();
    Invalidate();
    return true;
}

// 0x954fb9
bool cGZWinListBox::GetScrollbarGutters(int8_t *x, int8_t *y)
{
    *x = mScrollbarGutterX;
    *y = mScrollbarGutterY;
    return true;
}

// 0x9561d5
bool cGZWinListBox::SetGutters(int32_t x, int32_t y)
{
    mGutterX = static_cast<int8_t>(x);
    mGutterY = static_cast<int8_t>(y);
    UpdateLineMetrics();
    Invalidate();
    return true;
}

// 0x9550e2
bool cGZWinListBox::GetGutters(int8_t *x, int8_t *y)
{
    *x = mGutterX;
    *y = mGutterY;
    return true;
}

// 0x955e6c
bool cGZWinListBox::SetMinLineHeight(uint32_t height)
{
    mMinLineHeight = static_cast<int32_t>(height & 0xffu);
    UpdateLineMetrics();
    Invalidate();
    return true;
}

// 0x955f19
bool cGZWinListBox::SetVScrollImage(cIGZLegacyImage *image, const cGZRect *rect)
{
    if (image) {
        image->AddRef();
    }
    if (mVScrollImage) {
        mVScrollImage->Release();
    }
    mVScrollImage = image;
    mVScrollImageRect = *rect;
    if (cIGZWinScrollbar *const vscroll = GetVScrollbar()) {
        if (mVScrollImage) {
            const int32_t *const useRect = IsRectEmpty(mVScrollImageRect)
                                               ? mVScrollImage->GetRect()
                                               : reinterpret_cast<const int32_t *>(&mVScrollImageRect);
            vscroll->SetImage(useRect, mVScrollImage, 0);
        }
    }
    return true;
}

// 0x956204
bool cGZWinListBox::SetPostNotifications(bool post)
{
    mPostNotifications = post;
    return true;
}

// 0x955c07
bool cGZWinListBox::SetColorRGB(uint32_t index, uint32_t rgb)
{
    if (index >= kColorCount) {
        return false;
    }
    const uint32_t prev = mColors[index];
    mColors[index] = rgb;
    // ORIGINAL-BUG: 0x955c1f invalidates when unchanged (prev == rgb) instead of when changed.
    if (prev == rgb) {
        Invalidate();
    }
    return true;
}

// 0x954d98
bool cGZWinListBox::GetColorRGB(uint32_t index, uint32_t *rgb)
{
    if (index < kColorCount && mColors[index] != kUnsetColor) {
        *rgb = mColors[index];
        return true;
    }
    return false;
}

// 0x954276 (=slot 44)
bool cGZWinListBox::ResetColorRGB(uint32_t index)
{
    return SetColorRGB(index, kUnsetColor);
}

// 0x955d70
void cGZWinListBox::SetHighlightColor(uint32_t color)
{
    mColors[3] = ColorToRGB(color);
    Invalidate();
}

// 0x954e47
bool cGZWinListBox::GetHighlightColor(uint32_t *color)
{
    if (mColors[3] == kUnsetColor) {
        return false;
    }
    *color = ColorFromRGB(mColors[3]);
    return true;
}

// 0x955e95
void cGZWinListBox::SetOutlineColors(uint32_t first, uint32_t second)
{
    mColors[4] = ColorToRGB(first);
    mColors[5] = ColorToRGB(second);
    Invalidate();
}

// 0x954f6b
bool cGZWinListBox::GetOutlineColors(uint32_t *first, uint32_t *second)
{
    if (mColors[4] == kUnsetColor || mColors[5] == kUnsetColor) {
        return false;
    }
    *first = ColorFromRGB(mColors[4]);
    *second = ColorFromRGB(mColors[5]);
    return true;
}
