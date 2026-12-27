// cGZWinIMEComposition (lane 261219y): standalone-shape implementation of the IME composition window.
// Built for size (/O1) in the game.
#include "ui/cGZWinIMEComposition.h"

#include "game/vtable.h"
#include "gz/GZCOM.h"
#include "gz/cGZClipboardManagerClipboard.h" // AcquireMessageServer
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZDrawContext.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h" // ServiceQueryHolder
#include "rz/RZTextChars.h"
#include "rz/cRZString.h"

#include <bit>
#include <string>

cGZWinIMEComposition::cGZWinIMEComposition()
    : cGZWinTextEditAligned(kDefaultFlags),
      mIMEFlags(0),
      mCompositionColors{},
      mFocusWindow(),
      mFocusTextEdit(),
      mLanguage(0),
      mAttributes(),
      mUnderlineColors{0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu}
{
}

cGZWinIMEComposition::~cGZWinIMEComposition() noexcept = default;

cIGZWinIMEComposition *__cdecl cGZWinIMEComposition::Create() { return new cGZWinIMEComposition(); }

bool cGZWinIMEComposition::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinIMEComposition::kIid) {
        *ppv = static_cast<cIGZWinIMEComposition *>(this);
        AddRef();
        return true;
    }
    return cGZWinTextEdit::QueryInterface(riid, ppv);
}

bool cGZWinIMEComposition::DoMessage(cGZMessage *message)
{
    const uint32_t id = message->mId;
    if (id == kMsgKeyEvent) {
        if (mFocusWindow) return As<ifaces::cIGZWin>(mFocusWindow.Get())->DoMessage(message);
    } else if (id == cGZWinIMEServerW32::kMsgCompositionChanged) {
        const auto *const comp = std::bit_cast<const cGZIMEComposition *>(message->mData1);
        UpdateComposition(comp);
        if (mLanguage != comp->language) {
            mLanguage = comp->language;
            UpdateColors();
        }
    } else if (id == cGZWinIMEServerW32::kMsgCursorMoved) {
        UpdateCursor(std::bit_cast<const cGZIMEComposition *>(message->mData1));
    } else if (id == cGZWinIMEServerW32::kMsgResult) {
        UpdatePosition();
    }
    return cGZWin::DoMessage(message);
}

bool cGZWinIMEComposition::Activate()
{
    if (IsActivated()) return true;

    SetFlag(0x10000, 1);
    SetID(kWindowId);
    static_cast<cIGZWinTextEdit *>(this)->SetFlagBits(kStyleSingleLine);
    static_cast<cIGZWinTextEdit *>(this)->ClearFlagBits(kStyleOutline);
    static_cast<cIGZWinTextEdit *>(this)->ClearFlagBits(kStyleEditable);
    mCaretVisible = true;
    static_cast<cIGZWinTextEdit *>(this)->ClearFlagBits(kStyleSelectable);
    SetGutterX(0);
    SetGutterY(0);

    if (!mFont) {
        ServiceQueryHolder ctrlMgr{};
        ctrlMgr.QueryWithIdsC();
        if (ctrlMgr.mObject) {
            SetFontObject(static_cast<cIGZWinCtrlMgr *>(ctrlMgr.mObject)->GetFont(kDefaultFontId));
        }
        ctrlMgr.ReleaseObject();
    }

    cGZWinTextEdit::Activate();

    mFocusWindow.Assign(static_cast<cIGZUnknown *>(As<ifaces::cIGZWinMgr>(mWinMgr)->GetFocus()));
    if (mFocusWindow) {
        mFocusWindow->QueryInterface(cIGZWinTextEdit::kIID, mFocusTextEdit.AsPPVoid());
    }

    UpdateColors();
    UpdatePosition();
    cGZWin::SetCapture();

    ScopedRef msgServer{};
    AcquireMessageServer(&msgServer);
    if (msgServer.mObject) {
        auto *const server = As<ifaces::cIGZMessageServer>(msgServer.mObject);
        cGZWin *const target = static_cast<cGZWin *>(this);
        server->AddNotification(target, cGZWinIMEServerW32::kMsgCompositionChanged);
        server->AddNotification(target, cGZWinIMEServerW32::kMsgCursorMoved);
        server->AddNotification(target, cGZWinIMEServerW32::kMsgResult);
    }
    msgServer.ReleaseObject();
    return true;
}

bool cGZWinIMEComposition::Teardown()
{
    if (IsActivated()) {
        if (HasCapture()) ReleaseCapture();
        if (mFocusWindow) {
            As<ifaces::cIGZWinMgr>(mWinMgr)->SetFocus(mFocusWindow.Get());
            mFocusWindow.Assign(nullptr);
        }
        mFocusTextEdit.Assign(nullptr);

        ScopedRef msgServer{};
        AcquireMessageServer(&msgServer);
        if (msgServer.mObject) {
            auto *const server = As<ifaces::cIGZMessageServer>(msgServer.mObject);
            cGZWin *const target = static_cast<cGZWin *>(this);
            server->RemoveNotification(target, cGZWinIMEServerW32::kMsgCompositionChanged);
            server->RemoveNotification(target, cGZWinIMEServerW32::kMsgCursorMoved);
            server->RemoveNotification(target, cGZWinIMEServerW32::kMsgResult);
        }
        msgServer.ReleaseObject();
    }
    return cGZWinTextEdit::Teardown();
}

bool cGZWinIMEComposition::Draw()
{
    cGZWinTextEdit::Draw();
    if (mLanguage == kLangKorean) return true;

    const uint32_t lineHeight = mFont->GetLineHeight(0, 0);
    const int32_t ascent = mFont->GetAscent();
    const int32_t attrCount = static_cast<int32_t>(mAttributes.size());
    uint32_t byteOffset = 0;

    for (int32_t i = 0; i < attrCount; ++i) {
        const uint32_t charLen =
            RZText::CharLength(mText.Data() + byteOffset, mText.Strlen() - byteOffset, -2);
        if (mAttributes[i] != 0) {
            uint32_t line = 0;
            uint32_t col = 0;
            static_cast<cIGZWinTextEdit *>(this)->IndexToLineCol(&line, &col, byteOffset);
            int32_t px = 0;
            int32_t py = 0;
            static_cast<cIGZWinTextEdit *>(this)->LineColToPoint(line, col, &px, &py);

            uint32_t underlineOff = static_cast<uint32_t>(ascent) + lineHeight / 5u;
            const uint32_t localBottom = static_cast<uint32_t>(mLocalArea[3]);
            if (underlineOff >= localBottom) underlineOff = localBottom - 1u;

            int32_t y0 = py + static_cast<int32_t>(underlineOff);
            int32_t y1 = y0;
            const int32_t advance = mFont->GetCharAdvance(mText.Data() + byteOffset, charLen);
            y0 += mLocalArea[1];
            y1 += mLocalArea[1];
            const int32_t x0 = px + mLocalArea[0];
            const int32_t x1 = px + advance + mLocalArea[0];

            const uint8_t attr = mAttributes[i];
            const uint32_t nativeColor = attr < kUnderlineColorCount ? mUnderlineColors[attr] : mUnderlineColors[0];
            auto *const drawCtx = As<ifaces::cIGZDrawContext>(mDrawContext);
            drawCtx->SetColor(ColorToRGB(nativeColor));

            const int32_t strokeCount = attr == 2 ? 2 : 1;
            for (int32_t k = 0; k < strokeCount; ++k) {
                drawCtx->DrawLine(x0, y0, x1, y1);
                ++y0;
                ++y1;
            }
        }
        byteOffset += charLen;
    }
    return true;
}

bool cGZWinIMEComposition::GetCompositionColor(int32_t index, uint32_t *native)
{
    if (index < static_cast<int32_t>(kColorCount)) {
        return cGZWinTextEdit::GetColor(static_cast<uint32_t>(index), native);
    }
    return false;
}

bool cGZWinIMEComposition::SetCompositionColor(int32_t index, uint32_t color)
{
    if (index < static_cast<int32_t>(kColorCount)) {
        cGZWinTextEdit::SetColor(static_cast<uint32_t>(index), color);
        mCompositionColors[index] = color;
        return true;
    }
    return false;
}

void cGZWinIMEComposition::SetCaretColor(uint32_t color)
{
    // ORIGINAL-BUG: calls GetCaretColor(&color) instead of SetCaretColor(color) (0x96de8f).
    cGZWinTextEdit::GetCaretColor(&color);
}

void cGZWinIMEComposition::SetIMEFlagBits(uint32_t mask)
{
    if ((mIMEFlags & mask) == 0) {
        // ORIGINAL-BUG: dispatches to cIGZWinTextEdit::SetFlags instead of cIGZWinIMEComposition::SetIMEFlags (0x96df34).
        static_cast<cIGZWinTextEdit *>(this)->SetFlags(mIMEFlags | mask);
    }
}

void cGZWinIMEComposition::SetIMEFlags(uint32_t flags)
{
    const uint32_t previous = mIMEFlags;
    if (flags != previous) {
        mIMEFlags = flags;
        if (IsActivated() && (((previous ^ flags) & 1u) != 0)) {
            if ((mIMEFlags & 1u) != 0) cGZWinTextEdit::SetFlagBits(kStyleOutline);
            else cGZWinTextEdit::ClearFlagBits(kStyleOutline);
        }
    }
}

void cGZWinIMEComposition::ClearIMEFlagBits(uint32_t mask)
{
    if ((mIMEFlags & mask) != 0) {
        // ORIGINAL-BUG: dispatches to cIGZWinTextEdit::SetFlags instead of cIGZWinIMEComposition::SetIMEFlags (0x96ce71).
        static_cast<cIGZWinTextEdit *>(this)->SetFlags(mIMEFlags & ~mask);
    }
}

bool cGZWinIMEComposition::IsIMEFlagSet(uint32_t mask) { return (mIMEFlags & mask) != 0; }

void cGZWinIMEComposition::UpdatePosition()
{
    int32_t x = 2;
    int32_t y = 2;
    if (mFocusWindow) {
        auto *const focusWin = As<ifaces::cIGZWin>(mFocusWindow.Get());
        if (mFocusTextEdit) {
            if (cIGZFont *const font = mFocusTextEdit->GetFontObject()) SetFontObject(font);
            int32_t line = 0;
            int32_t col = 0;
            mFocusTextEdit->GetInsertPos(&line, &col);
            mFocusTextEdit->LineColToPoint(static_cast<uint32_t>(line), static_cast<uint32_t>(col), &x, &y);
            if (x > focusWin->GetWidth()) x = focusWin->GetWidth();
            if (y > focusWin->GetHeight()) y = focusWin->GetHeight();
            focusWin->ConvertPointTo(mParent, &x, &y);
        } else {
            focusWin->ConvertPointTo(mParent, &x, &y);
        }
    }
    MoveTo(x, y);
    Autofit();
    if (mLanguage != kLangKorean) {
        SetHeight(GetHeight() + 2);
    }
}

void cGZWinIMEComposition::UpdateColors()
{
    SetCompositionColor(0, ConvertRGBToNative(0, 0, 0));
    SetCompositionColor(1, ConvertRGBToNative(255, 255, 255));
    SetCompositionColor(2, ConvertRGBToNative(0, 0, 0));
    SetCompositionColor(3, ConvertRGBToNative(255, 255, 255));
    SetCompositionColor(4, ConvertRGBToNative(0, 0, 0));
    SetCompositionColor(5, ConvertRGBToNative(255, 255, 255));
    SetCompositionColor(6, ConvertRGBToNative(255, 0, 0));
    SetCompositionColor(7, ConvertRGBToNative(128, 128, 128));

    mUnderlineColors[0] = ConvertRGBToNative(255, 255, 255);
    mUnderlineColors[1] = ConvertRGBToNative(0, 0, 0);
    mUnderlineColors[2] = ConvertRGBToNative(0, 0, 0);
    mUnderlineColors[3] = ConvertRGBToNative(192, 0, 0);

    SetNativeBackgroundColor(ConvertRGBToNative(255, 255, 255));

    auto *const edit = static_cast<cIGZWinTextEdit *>(this);
    if (mFocusTextEdit) {
        uint32_t color = 0;
        mFocusTextEdit->GetColor(0, &color);
        edit->SetColor(0, color);
        mUnderlineColors[1] = color;
        mUnderlineColors[2] = color;

        mFocusTextEdit->GetColor(1, &color);
        edit->SetColor(1, color);
        mUnderlineColors[0] = color;

        mFocusTextEdit->GetColor(2, &color);
        edit->SetColor(2, color);

        mFocusTextEdit->GetColor(3, &color);
        edit->SetColor(3, color);

        mFocusTextEdit->GetColor(4, &color);
        edit->SetColor(4, color);

        mFocusTextEdit->GetColor(5, &color);
        edit->SetColor(5, color);

        SetNativeBackgroundColor(As<ifaces::cIGZWin>(mFocusWindow.Get())->GetNativeBackgroundColor());
    }

    if (mLanguage == kLangKorean) {
        uint32_t color = 0;
        edit->GetColor(4, &color);
        edit->SetColor(0, color);
        color = edit->GetHighlightColor();
        edit->SetColor(1, color);
        SetNativeBackgroundColor(color);
    }
}

void cGZWinIMEComposition::UpdateComposition(const cGZIMEComposition *composition)
{
    if (!composition) return;
    if (composition->text) {
        std::u16string wide(composition->text, composition->length);
        cRZString utf8;
        ConvertBytesToString(wide.data(), wide.size(), 0x10, utf8.AsInterface());
        const uint32_t width = mFont->GetWidth(utf8.Data(), utf8.Strlen());
        SetWidth(static_cast<int32_t>(width) + mGutterX * 2 + 4);
        static_cast<cIGZWinTextEdit *>(this)->SetText(utf8.AsInterface(), false);
    }
    if (composition->attributes) {
        mAttributes.resize(composition->length);
        for (uint32_t i = 0; i < composition->length; ++i) {
            const uint8_t attr = composition->attributes[i];
            mAttributes[i] = attr < kUnderlineColorCount ? attr : 0;
        }
    }
    UpdateCursor(composition);
}

void cGZWinIMEComposition::UpdateCursor(const cGZIMEComposition *composition)
{
    if (!composition) return;
    uint32_t byteOffset = 0;
    for (uint32_t i = 0; i < composition->cursor; ++i) {
        byteOffset += RZText::CharLength(mText.Data() + byteOffset, mText.Strlen() - byteOffset, -2);
    }
    static_cast<cIGZWinTextEdit *>(this)->SetInsertIndex(byteOffset);
}
