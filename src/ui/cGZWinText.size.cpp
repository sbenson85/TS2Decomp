#include <new>
#include <string>

#include "ui/cGZWinText.h"

#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "ifaces/cIGZWin.h"
#include "rz/MiscHelpersB.h"
#include "ui/GZWinHelpers.h"

// cGZWinText (src/ui/cGZWinText.h). A body that calls another slot on its own object calls it virtually, as the
// original does, so a derived window's override runs; a call to cGZWin's own body is qualified.

#pragma comment(linker, "/alternatename:_ts2_cGZWinText_vftable=??_7cGZWinText@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinText_cIGZWinText_vftable=??_7cGZWinText@@6BcIGZWinText@@@")
#pragma comment(linker, "/alternatename:_cGZWinText_Constructor=??0cGZWinText@@QAE@XZ")

namespace {

// The control manager service (GetCachedServiceObjectB queries it), which holds the UI's fonts by id.
cIGZWinCtrlMgr *ControlManager() { return static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB()); }

// The manager's font table holds its fonts as cIGZUnknown.
cIGZFont *FindFont(cIGZWinCtrlMgr *manager, uint32_t id) { return static_cast<cIGZFont *>(manager->GetFont(id)); }

const cGZRect *AsRect(const int32_t *rect) { return reinterpret_cast<const cGZRect *>(rect); }

// A colour both faces draw with when the label uses the font's own colours.
constexpr uint32_t kFontColor = 0x8000000;

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Construction and destruction

cGZWinText::cGZWinText()
{
    mFlags &= ~kFlagCanFocus; // a label never takes the focus
    mFormat = 0;
}

cGZWinText::~cGZWinText() noexcept { Teardown(); }

// ---------------------------------------------------------------------------------------------------------
// cIGZWin slots

bool cGZWinText::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZWinText::kIID) return cGZWin::QueryInterface(riid, ppv);
    *ppv = static_cast<cIGZWinText *>(this);
    AddRef();
    return true;
}

bool cGZWinText::DoMessage(cGZMessage *message)
{
    WindowMessage *windowMessage = reinterpret_cast<WindowMessage *>(message); // the same 16 bytes
    if (windowMessage->id == WindowMessage::kKeyDown || windowMessage->id == WindowMessage::kKeyUp)
        return cGZWin::DoMessage(message);
    if (!IsStyleSet(kStyleNotify) || !mParent) return false;
    // A mouse message's point is made relative to the parent.
    if (windowMessage->id - WindowMessage::kMouseDown <= WindowMessage::kMouseWheel - WindowMessage::kMouseDown) {
        windowMessage->param1 += GetLeft();
        windowMessage->param2 += GetTop();
    }
    return mParent->DoMessage(message);
}

bool cGZWinText::Activate()
{
    if (IsActivated()) return true;
    cGZWin::Activate();
    if (mFont) return true;
    cIGZWinCtrlMgr *manager = ControlManager();
    if (!manager) return true;
    cIGZFont *font = FindFont(manager, mFontID ? mFontID : kDefaultFont);
    if (!font) font = FindFont(manager, kDefaultFont);
    SetFont(font);
    return true;
}

bool cGZWinText::Teardown()
{
    if (!IsActivated()) return true;
    mFont.Assign(nullptr);
    return cGZWin::Teardown();
}

void cGZWinText::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    const int32_t oldWidth = GetWidth();
    const int32_t oldHeight = GetHeight();
    cGZWin::SetArea(left, top, right, bottom);
    const int32_t width = right - left >= 0 ? right - left : 0;
    const int32_t height = bottom - top >= 0 ? bottom - top : 0;
    if (width != oldWidth || height != oldHeight) Layout();
}

bool cGZWinText::SetCaption(const cIGZString *caption)
{
    cGZWin::SetCaption(caption);
    Layout();
    Invalidate();
    return true;
}

bool cGZWinText::Draw()
{
    if (mTextStyle & kStyleFill) {
        mDrawContext->SetColor(GetBackgroundColor());
        mDrawContext->FillRect(AsRect(mLocalArea));
    }
    const std::string &text = mCaption.mString;
    if (mFont && text.size()) {
        const cGZRect box = {mTextRect[0] + mLocalArea[0], mTextRect[1] + mLocalArea[1],
                             mTextRect[2] + mLocalArea[0], mTextRect[3] + mLocalArea[1]};
        uint32_t color = kFontColor;
        uint32_t shadow = kFontColor;
        if (!(mTextStyle & kStyleFontColors)) {
            shadow = ColorFromRGB(mColor[1]);
            color = ColorFromRGB(mColor[0]);
        }
        mFont->DrawBox(mTargetBuffer, &box, text.data(), static_cast<uint32_t>(text.size()), mFormat, color, shadow,
                       nullptr, nullptr);
    }
    if (mTextStyle & kStyleFrame) GZWinDrawFrame(mDrawContext, mLocalArea, mFrameColor, 1);
    return true;
}

void cGZWinText::SetNativeBackgroundColor(uint32_t native)
{
    cGZWin::SetNativeBackgroundColor(native);
    Invalidate();
}

bool cGZWinText::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyDown, key, modifiers, 0);
}

bool cGZWinText::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyUp, key, modifiers, 0);
}

// ---------------------------------------------------------------------------------------------------------
// Layout

void cGZWinText::Layout()
{
    if (mCaption.mString.empty() || mAlignment > kAlignMax) return;
    if (mAlignment % 3 == 0) {
        // Top: the whole area, less the margins.
        GetArea(mTextRect);
        const int32_t left = mTextRect[0];
        const int32_t top = mTextRect[1];
        mTextRect[0] = mMarginX;
        mTextRect[1] = mMarginY;
        mTextRect[2] = mTextRect[2] - mMarginX - left;
        mTextRect[3] = mTextRect[3] - mMarginY - top;
        return;
    }
    cGZRect extent;
    Measure(&extent, false, false);
    const int32_t textHeight = extent.bottom - extent.top;
    const int32_t top = mAlignment % 3 == 1 ? (GetHeight() - textHeight) / 2 // centred
                                            : GetHeight() - mMarginY - textHeight; // bottom
    mTextRect[0] = mMarginX;
    mTextRect[1] = top;
    mTextRect[2] = GetWidth() - mMarginX;
    mTextRect[3] = textHeight + top;
}

void cGZWinText::Measure(cGZRect *extent, bool wrapToContent, bool splitLines)
{
    if (!mFont) {
        *extent = {0, 0, 1, 1};
        return;
    }
    const std::string &text = mCaption.mString;
    if (!(mTextStyle & kStyleWrap)) {
        mFont->GetExtent(text.data(), static_cast<uint32_t>(text.size()), extent);
        return;
    }
    int32_t width;
    int32_t height;
    if (!wrapToContent) {
        // Wrapped to the window's width less the margins.
        width = GetWidth() - 2 * mMarginX;
        if (width < 1) width = 1;
        const int32_t lines =
            static_cast<int32_t>(mFont->CountLines(text.data(), static_cast<uint32_t>(text.size()), width));
        height = lines * mFont->GetLineSpacing();
    } else if (splitLines) {
        // As wide as the widest line (a line after the first is measured from its '\n').
        size_t end = text.find('\n');
        if (end >= text.size()) {
            width = static_cast<int32_t>(mFont->GetWidth(text.data(), static_cast<uint32_t>(text.size())));
        } else {
            width = 1;
            size_t start = 0;
            while (true) {
                const size_t stop = end < text.size() ? end : text.size();
                const int32_t lineWidth =
                    static_cast<int32_t>(mFont->GetWidth(text.data() + start, static_cast<uint32_t>(stop - start)));
                if (width < lineWidth) width = lineWidth;
                if (end >= text.size()) break;
                start = end;
                end = text.find('\n', end + 1);
            }
        }
        const int32_t lines =
            static_cast<int32_t>(mFont->CountLines(text.data(), static_cast<uint32_t>(text.size()), width));
        height = mFont->GetLineSpacing() * lines;
    } else {
        // At most 60 line heights wide.
        const int32_t lineHeight = mFont->GetLineSpacing();
        const int32_t limit = lineHeight * 60;
        const int32_t lines =
            static_cast<int32_t>(mFont->CountLines(text.data(), static_cast<uint32_t>(text.size()), limit));
        height = lines * lineHeight;
        const int32_t textWidth = static_cast<int32_t>(mFont->GetWidth(text.data(), static_cast<uint32_t>(text.size())));
        width = lines <= 1 && textWidth < limit ? textWidth : limit;
    }
    *extent = {0, 0, width, height};
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinText

bool cGZWinText::SizeToText(bool wrapToContent, bool splitLines)
{
    cGZRect extent;
    Measure(&extent, wrapToContent, splitLines);
    extent.right += mMarginX * 2;
    extent.bottom += mMarginY * 2;
    SetSize(extent.right - extent.left, extent.bottom - extent.top);
    return true;
}

bool cGZWinText::SetStyle(uint32_t mask, bool on)
{
    mTextStyle = on ? mTextStyle | mask : mTextStyle & ~mask;
    // Exact compares, as in the original: a combined mask only changes the bits, without the relayout or the flags.
    if (mask == kStyleWrap) {
        Layout();
        Invalidate();
    } else if (mask == kStyleFill) {
        // A filled label is opaque: its buffer is drawn without the colour key, and cleared only when keyed.
        SetFlag(kFlagTransparent, !on);
        SetFlag(kFlagClearBuffer, IsFlagSet(kFlagTransparent));
        Invalidate();
    }
    return true;
}

bool cGZWinText::SetColorRGB(uint32_t index, uint32_t rgb)
{
    if (index > 1) return false;
    mColor[index] = rgb;
    // The style remembers whether both colours are the font's own.
    const bool fontColors = mFont && mColor[0] == ColorToRGB(mFont->GetColour()) &&
                            mColor[1] == ColorToRGB(mFont->GetShadowColour());
    SetStyle(kStyleFontColors, fontColors);
    Invalidate();
    return true;
}

bool cGZWinText::SetColor(uint32_t index, uint32_t color) { return SetColorRGB(index, ColorToRGB(color)); }
bool cGZWinText::SetTextColor(uint32_t color) { return SetColor(0, color); }

bool cGZWinText::GetColorRGB(uint32_t index, uint32_t *rgb)
{
    if (index > 1 || mColor[index] == kUnset) return false;
    *rgb = mColor[index];
    return true;
}

bool cGZWinText::GetColor(uint32_t index, uint32_t *color)
{
    if (index > 1 || mColor[index] == kUnset) return false;
    *color = ColorFromRGB(mColor[index]);
    return true;
}

bool cGZWinText::GetTextColor(uint32_t *color) { return GetColor(0, color); }

// The font must be set (the original does not check).
bool cGZWinText::ResetColor(uint32_t index)
{
    if (index == 0) return SetColor(0, mFont->GetColour());
    if (index == 1) return SetColor(1, mFont->GetShadowColour());
    return false;
}

bool cGZWinText::ResetTextColor() { return ResetColor(0); }
bool cGZWinText::SetFill(bool on) { return SetStyle(kStyleFill, on); }
bool cGZWinText::IsFilled() { return IsStyleSet(kStyleFill); }

bool cGZWinText::SetFont(cIGZFont *font)
{
    if (font == mFont.Get()) return true;
    mFont.Assign(font);
    if (mFont) {
        // Unset colours take the font's.
        if (mColor[0] == kUnset) SetColor(0, mFont->GetColour());
        if (mColor[1] == kUnset) SetColor(1, mFont->GetShadowColour());
    }
    SetColorRGB(0, mColor[0]);
    SetColorRGB(1, mColor[1]);
    Layout();
    Invalidate();
    return true;
}

bool cGZWinText::SetFontID(uint32_t id)
{
    mFontID = id;
    if (IsActivated()) {
        const uint32_t wanted = mFontID ? mFontID : kDefaultFont;
        // Unlike Activate, the original assumes the control manager exists here (an activated label implies it).
        if (cIGZFont *font = FindFont(ControlManager(), wanted)) SetFont(font);
    }
    return true;
}

bool cGZWinText::GetFontID(uint32_t *id)
{
    if (!mFontID) return false;
    *id = mFontID;
    return true;
}

bool cGZWinText::SetAlignment(uint32_t alignment)
{
    if (alignment == mAlignment) return true;
    if (alignment > kAlignMax) return false;
    mFormat = alignment / 3;
    mAlignment = alignment;
    Layout();
    Invalidate();
    return true;
}

bool cGZWinText::GetAlignment(uint32_t *alignment)
{
    *alignment = mAlignment;
    return true;
}

bool cGZWinText::SetMargins(int32_t x, int32_t y)
{
    mMarginX = static_cast<int8_t>(x);
    mMarginY = static_cast<int8_t>(y);
    Layout();
    return true;
}

bool cGZWinText::GetMargins(int8_t *x, int8_t *y)
{
    *x = mMarginX;
    *y = mMarginY;
    return true;
}

bool cGZWinText::SetExtra(int32_t a, int32_t b)
{
    mExtra[0] = static_cast<int8_t>(a);
    mExtra[1] = static_cast<int8_t>(b);
    return true;
}

bool cGZWinText::GetExtra(int8_t *a, int8_t *b)
{
    *a = mExtra[0];
    *b = mExtra[1];
    return true;
}

uint32_t cGZWinText::SetFrame(bool on, uint32_t color)
{
    mTextStyle = on ? mTextStyle | kStyleFrame : mTextStyle & ~kStyleFrame;
    mFrameColor = color;
    return color;
}

uint32_t *cGZWinText::GetFrame(uint8_t *on, uint32_t *color)
{
    *on = (mTextStyle & kStyleFrame) != 0;
    *color = mFrameColor;
    return color;
}

// ---------------------------------------------------------------------------------------------------------
// Hook adapters

cGZWinText *__fastcall cGZWinTextAdapters::Construct(void *memory, void *) { return ::new (memory) cGZWinText; }

void __fastcall cGZWinTextAdapters::Destruct(cGZWinText *self, void *)
{
    [[msvc::forceinline_calls]] self->cGZWinText::~cGZWinText();
}

cGZWinText *__fastcall cGZWinTextAdapters::DeletingDestructor(cGZWinText *self, void *, uint32_t flags)
{
    self->cGZWinText::~cGZWinText();
    if (flags & 1u) ::operator delete(self, sizeof(cGZWinText));
    return self;
}

bool __fastcall cGZWinTextAdapters::QueryInterface(cGZWinText *self, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return self->cGZWinText::QueryInterface(riid, ppv);
}

bool __fastcall cGZWinTextAdapters::DoMessage(cGZWinText *self, void *, cGZMessage *message)
{
    [[msvc::forceinline_calls]] return self->cGZWinText::DoMessage(message);
}

bool __fastcall cGZWinTextAdapters::Activate(cGZWinText *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinText::Activate();
}

bool __fastcall cGZWinTextAdapters::Teardown(cGZWinText *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinText::Teardown();
}

void __fastcall cGZWinTextAdapters::SetArea(cGZWinText *self, void *, int32_t left, int32_t top, int32_t right,
                                            int32_t bottom)
{
    [[msvc::forceinline_calls]] self->cGZWinText::SetArea(left, top, right, bottom);
}

bool __fastcall cGZWinTextAdapters::SetCaption(cGZWinText *self, void *, const cIGZString *caption)
{
    [[msvc::forceinline_calls]] return self->cGZWinText::SetCaption(caption);
}

bool __fastcall cGZWinTextAdapters::Draw(cGZWinText *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinText::Draw();
}

void __fastcall cGZWinTextAdapters::SetNativeBackgroundColor(cGZWinText *self, void *, uint32_t native)
{
    [[msvc::forceinline_calls]] self->cGZWinText::SetNativeBackgroundColor(native);
}

void __fastcall cGZWinTextAdapters::Layout(cGZWinText *self, void *)
{
    [[msvc::forceinline_calls]] self->cGZWinText::Layout();
}

void __fastcall cGZWinTextAdapters::Measure(cGZWinText *self, void *, cGZRect *extent, bool wrapToContent,
                                            bool splitLines)
{
    [[msvc::forceinline_calls]] self->cGZWinText::Measure(extent, wrapToContent, splitLines);
}

// The face's slots: `face` is the cIGZWinText at +0xf8.

bool __fastcall cGZWinTextAdapters::SizeToText(cIGZWinText *face, void *, bool wrapToContent, bool splitLines)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SizeToText(wrapToContent,
                                                                                              splitLines);
}

bool __fastcall cGZWinTextAdapters::SetStyle(cIGZWinText *face, void *, uint32_t mask, bool on)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SetStyle(mask, on);
}

bool __fastcall cGZWinTextAdapters::SetColorRGB(cIGZWinText *face, void *, uint32_t index, uint32_t rgb)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SetColorRGB(index, rgb);
}

bool __fastcall cGZWinTextAdapters::SetColor(cIGZWinText *face, void *, uint32_t index, uint32_t color)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SetColor(index, color);
}

bool __fastcall cGZWinTextAdapters::SetTextColor(cIGZWinText *face, void *, uint32_t color)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SetTextColor(color);
}

bool __fastcall cGZWinTextAdapters::GetColorRGB(cIGZWinText *face, void *, uint32_t index, uint32_t *rgb)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::GetColorRGB(index, rgb);
}

bool __fastcall cGZWinTextAdapters::GetColor(cIGZWinText *face, void *, uint32_t index, uint32_t *color)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::GetColor(index, color);
}

bool __fastcall cGZWinTextAdapters::GetTextColor(cIGZWinText *face, void *, uint32_t *color)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::GetTextColor(color);
}

bool __fastcall cGZWinTextAdapters::ResetColor(cIGZWinText *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::ResetColor(index);
}

bool __fastcall cGZWinTextAdapters::ResetTextColor(cIGZWinText *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::ResetTextColor();
}

bool __fastcall cGZWinTextAdapters::SetFill(cIGZWinText *face, void *, bool on)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SetFill(on);
}

bool __fastcall cGZWinTextAdapters::IsFilled(cIGZWinText *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::IsFilled();
}

bool __fastcall cGZWinTextAdapters::SetFont(cIGZWinText *face, void *, cIGZFont *font)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SetFont(font);
}

bool __fastcall cGZWinTextAdapters::SetFontID(cIGZWinText *face, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SetFontID(id);
}

bool __fastcall cGZWinTextAdapters::GetFontID(cIGZWinText *face, void *, uint32_t *id)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::GetFontID(id);
}

bool __fastcall cGZWinTextAdapters::SetAlignment(cIGZWinText *face, void *, uint32_t alignment)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SetAlignment(alignment);
}

bool __fastcall cGZWinTextAdapters::GetAlignment(cIGZWinText *face, void *, uint32_t *alignment)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::GetAlignment(alignment);
}

bool __fastcall cGZWinTextAdapters::SetMargins(cIGZWinText *face, void *, int32_t x, int32_t y)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SetMargins(x, y);
}

bool __fastcall cGZWinTextAdapters::GetMargins(cIGZWinText *face, void *, int8_t *x, int8_t *y)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::GetMargins(x, y);
}

bool __fastcall cGZWinTextAdapters::SetExtra(cIGZWinText *face, void *, int32_t a, int32_t b)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SetExtra(a, b);
}

bool __fastcall cGZWinTextAdapters::GetExtra(cIGZWinText *face, void *, int8_t *a, int8_t *b)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::GetExtra(a, b);
}

uint32_t __fastcall cGZWinTextAdapters::SetFrame(cIGZWinText *face, void *, bool on, uint32_t color)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::SetFrame(on, color);
}

uint32_t *__fastcall cGZWinTextAdapters::GetFrame(cIGZWinText *face, void *, uint8_t *on, uint32_t *color)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinText *>(face)->cGZWinText::GetFrame(on, color);
}
