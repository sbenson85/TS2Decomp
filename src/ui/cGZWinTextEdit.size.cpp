#include "ui/cGZWinTextEdit.h"

#include "gz/cGZClipboardManager.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZFont.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "gz/cRZCursor.h"
#include "gz/cRZKeyboard.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/QueryInterfaces.h"
#include "rz/RZTextBreak.h"
#include "rz/RZTextChars.h"
#include "rz/RZTextConvert.h"
#include "rz/RZTextTrail.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "ui/GZWinHelpers.h"

#include <bit>
#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGZWinTextEdit_vftable=??_7cGZWinTextEdit@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinTextEdit_cIGZWinTextEdit_vftable=??_7cGZWinTextEdit@@6BcIGZWinTextEdit@@@")
#pragma comment(linker, "/alternatename:_cGZWinTextEdit_Constructor=??0cGZWinTextEdit@@QAE@I@Z")

extern "C" const uint8_t ts2_cGZWinTextEdit_vftable;
extern "C" const uint8_t ts2_cGZWinTextEdit_cIGZWinTextEdit_vftable;

int32_t cGZWinTextEdit::sRecalcDepth = 0;

namespace {

constexpr uint32_t kDefaultColorBlack = 0xff000000u;
constexpr uint32_t kDefaultColorGray = 0x40000000u;
constexpr uint32_t kDefaultColorWhite = 0xffffffffu;
constexpr uint32_t kDefaultMaxUndo = 0x4000u;
constexpr uint32_t kDefaultDoubleClickMs = 500u;
constexpr uint32_t kDefaultCaretPeriodMs = 1000u;
constexpr uint32_t kMinCaretPeriodMs = 250u;
constexpr uint32_t kMaxCaretPeriodMs = 10000u;
constexpr uint32_t kDragScrollPeriodMs = 100u;
constexpr uint32_t kCursorIBeam = 3u;
constexpr uint32_t kStopwatchModeMs = 4u;

constexpr uint32_t kMsgNotify = 3u;
constexpr uint32_t kMsgKeyDown = 5u;
constexpr uint32_t kMsgKeyUp = 6u;

constexpr uint32_t kSoundEventType = 5u;
constexpr uint32_t kSoundEventIid = 0x5b523ba4u;
constexpr uint32_t kSoundFilteredChar = 0u;
constexpr uint32_t kSoundEdit = 1u;
constexpr uint32_t kSoundNav = 2u;
constexpr uint32_t kSoundUndoRedo = 3u;
constexpr uintptr_t kHScrollbarTag = 1u;

constexpr uint32_t kKeyBackspace = 0x08u;
constexpr uint32_t kKeyReturn = 0x0du;
constexpr uint32_t kKeyEscape = 0x1bu;
constexpr uint32_t kKeyPageUp = 0x21u;
constexpr uint32_t kKeyPageDown = 0x22u;
constexpr uint32_t kKeyEnd = 0x23u;
constexpr uint32_t kKeyHome = 0x24u;
constexpr uint32_t kKeyLeft = 0x25u;
constexpr uint32_t kKeyUp = 0x26u;
constexpr uint32_t kKeyRight = 0x27u;
constexpr uint32_t kKeyDown = 0x28u;
constexpr uint32_t kKeyInsert = 0x2du;
constexpr uint32_t kKeyDelete = 0x2eu;
constexpr uint32_t kKeyC = 0x43u;
constexpr uint32_t kKeyV = 0x56u;
constexpr uint32_t kKeyX = 0x58u;
constexpr uint32_t kKeyY = 0x59u;
constexpr uint32_t kKeyZ = 0x5au;
constexpr uint32_t kKeyCtrl = 0x11u;
constexpr uint32_t kKeyAlt = 0x12u;

// 0x1b06e5: count characters in `text[0..len)` for `encoding`.
uint32_t CountChars(const uint8_t *text, uint32_t len, int32_t encoding)
{
    if (len == 0) return 0;
    if (encoding == -2)
        encoding = RZText::DefaultEncoding();
    else if (encoding == -1)
        encoding = RZText::SystemCodePage();
    if (encoding == 0 || encoding == 0x10) return len;

    uint32_t count = 0;
    const uint8_t *const end = text + len;
    if (encoding == 8) {
        for (const uint8_t *p = text; p < end; ++p)
            if (*p < 0x80 || *p > 0xbf) ++count;
    } else {
        for (const uint8_t *p = text; p < end; ++p) {
            if (RZText::IsLeadByte(*p, encoding)) ++p;
            ++count;
        }
    }
    return count;
}

// 0x1b0d23: whether `ch` is a multibyte lead byte in `encoding`.
bool IsMultiByteLead(uint8_t ch, int32_t encoding)
{
    if (encoding == -2)
        encoding = RZText::DefaultEncoding();
    else if (encoding == -1)
        encoding = RZText::SystemCodePage();
    if (encoding == 8) return static_cast<uint8_t>(ch + 0x40u) <= 0x3du;
    if (encoding > 99) return RZText::IsLeadByte(ch, encoding);
    return false;
}

// 0x1b07f4: step backward over a Thai grapheme cluster (or one character).
uint32_t PrevCharUnits(const void *end, uint32_t maxUnits, int32_t encoding)
{
    if (maxUnits == 0) return 0;
    if (encoding == 8) {
        const auto *p = static_cast<const uint8_t *>(end);
        if (p[-1] > 0x7f) {
            const uint8_t *cur = p;
            uint32_t rem = maxUnits;
            do {
                const uint32_t n = RZText::PrevCharLength(cur, rem, 8);
                uint32_t outLen = 1;
                uint16_t utf16 = 0;
                cur -= n;
                RZText::Convert(cur, n, 8, &utf16, &outLen, 0x10);
                if (!RZText::IsThaiMark(utf16)) break;
                rem -= n;
            } while (rem != 0);
            return static_cast<uint32_t>(p - cur);
        }
        return 1;
    }
    if (encoding != 0x10) return RZText::PrevCharLength(end, maxUnits, encoding);

    const auto *p = static_cast<const uint16_t *>(end);
    if (p[-1] > 0x7f) {
        const uint16_t *cur = p;
        uint32_t rem = maxUnits;
        do {
            --cur;
            if (!RZText::IsThaiMark(*cur)) break;
            --rem;
        } while (rem != 0);
        return static_cast<uint32_t>(p - cur);
    }
    return 1;
}

// 0x1b08b0: decode the previous UTF-16 code unit ending at `end`, updating `*ioLen` to its byte length.
uint16_t PrevUtf16Char(const void *end, uint32_t *ioLen, int32_t encoding)
{
    if (*ioLen == 0) return 0;
    const auto *p = static_cast<const uint8_t *>(end);
    if (encoding == 0x10 || p[-1] > 0x7e) {
        uint32_t outLen = 1;
        uint16_t utf16 = 0;
        const uint32_t n = RZText::PrevCharLength(end, *ioLen, encoding);
        *ioLen = n;
        *ioLen = RZText::Convert(p - n, n, encoding, &utf16, &outLen, 0x10);
        return utf16;
    }
    return p[-1];
}

// 0x1b090d: decode the next UTF-16 code unit at `src`, updating `*ioLen` to its byte length.
uint16_t NextUtf16Char(const uint8_t *src, uint32_t *ioLen, int32_t encoding)
{
    if (*ioLen == 0) return 0;
    if (encoding == 0x10 || src[0] > 0x7e) {
        uint32_t outLen = 1;
        uint16_t utf16 = 0;
        *ioLen = RZText::Convert(src, *ioLen, encoding, &utf16, &outLen, 0x10);
        return utf16;
    }
    return src[0];
}

// 0x1b1c2f: Thai WTT input sequence validation (returns 0 to reject `ch` after `prevCh`).
int32_t ThaiInputRule(uint32_t ch, uint32_t prevCh, uint32_t nextCh)
{
    const int32_t cls = cGZFont::ThaiClass(ch);
    switch (cls) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 0x10:
    case 0x11:
        if (ch != 0xe33u) return 4;
        {
            const int32_t prevCls = cGZFont::ThaiClass(prevCh);
            if (prevCls == 1 || prevCls == 9) return 4;
        }
        return 0;
    case 6:
    case 7:
    case 8:
        return cGZFont::ThaiClass(prevCh) == 1 ? 5 : 0;
    case 9:
    case 10:
    case 11: {
        const int32_t prevCls = cGZFont::ThaiClass(prevCh);
        if (cls == 9) {
            if (static_cast<uint32_t>(prevCls - 0xd) < 3u) return 2;
            if (prevCls == 1) return nextCh == 0xe33u ? 2 : 3;
            if (prevCls == 6 || prevCls == 7) return 3;
            return 0;
        }
        if (prevCls == 1 || (prevCls > 5 && prevCls < 8)) return 3;
        if (static_cast<uint32_t>(prevCls - 0xd) < 3u) return 2;
        return 0;
    }
    case 12:
    case 13:
    case 14:
    case 15:
        return cGZFont::ThaiClass(prevCh) == 1 ? 3 : 0;
    default:
        return 1;
    }
}

// 0x94f15f: walk character boundaries when `len > maxBytes` (stopping early only if CharLength returns 0; the original
// compares the running byte offset against `len`, not `maxBytes`).
uint32_t ClampBytesToLimit(const char *text, uint32_t len, uint32_t maxBytes, int32_t encoding)
{
    if (len <= maxBytes) return len;
    uint32_t pos = 0;
    while (pos < len) {
        const uint32_t step = RZText::CharLength(text + pos, len - pos, encoding);
        if (step == 0) return pos;
        pos += step;
    }
    return pos;
}

// 0x94f2c8: count Thai/grapheme units in `text[0..len)`.
int32_t CountTextUnits(const char *text, uint32_t len, int32_t encoding)
{
    uint32_t pos = 0;
    int32_t count = 0;
    while (pos < len) {
        const uint32_t step = RZText::CharUnits(text + pos, len - pos, encoding);
        if (step == 0) break;
        pos += step;
        ++count;
    }
    return count;
}

// 0x94f303: byte length of at most `maxUnits` grapheme units in `text[0..len)`.
uint32_t ClampUnitsToLimit(const char *text, uint32_t len, int32_t maxUnits, int32_t encoding)
{
    uint32_t pos = 0;
    while (pos < len) {
        if (maxUnits < 1) return pos;
        const uint32_t step = RZText::CharUnits(text + pos, len - pos, encoding);
        if (step == 0) return pos;
        pos += step;
        --maxUnits;
    }
    return pos;
}

// 0x5c69b3: whether a cGZRect is empty (left >= right or top >= bottom).
bool IsRectEmpty(const cGZRect &rect) { return !(rect.left < rect.right && rect.top < rect.bottom); }

void AssignRef(cIGZLegacyImage *&slot, cIGZLegacyImage *next)
{
    if (next) next->AddRef();
    if (slot) slot->Release();
    slot = next;
}

// 0x94caa2: query clipboard manager service (0x27ebfffd, iid 0x7ec0010).
cIGZClipboardManager *QueryClipboardManager()
{
    void *obj = nullptr;
    if (cIGZFrameWork *const fw = RZFramework())
        fw->GetSystemService(cGZClipboardManager::kServiceId, cIGZClipboardManager::kIid, &obj);
    return static_cast<cIGZClipboardManager *>(obj);
}

bool IsWordBreakChar(char ch) { return ch == ' ' || ch == '\n'; }

uint32_t FaceWord(cIGZWinTextEdit *face) { return std::bit_cast<uint32_t>(face); }

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Vtables, factory, timer callbacks, constructor, destructor

const void *cGZWinTextEdit::OwnVTable() { return &ts2_cGZWinTextEdit_vftable; }
const void *cGZWinTextEdit::OwnTextEditVTable() { return &ts2_cGZWinTextEdit_cIGZWinTextEdit_vftable; }

// 0x92f837
cGZWinTextEdit *__cdecl cGZWinTextEdit::Create() { return new cGZWinTextEdit(kDefaultFlags); }

// 0x94d3a8
void __cdecl cGZWinTextEdit::CaretTimerCallback(void *param)
{
    ServiceQueryHolder holder;
    holder.QueryWithIdsA();
    if (holder.mObject)
        As<ifaces::cIGZWinMgr>(holder.mObject)->PostWinMessage(param, kMsgCaretBlink, 0, 0, 0);
    holder.ReleaseObject();
}

// 0x951179
void __cdecl cGZWinTextEdit::ScrollTimerCallback(void *param)
{
    if (void *const mgr = GetCachedServiceObjectD())
        As<ifaces::cIGZWinMgr>(mgr)->PostWinMessage(param, kMsgDragScroll, 0, 0, 0);
}

// 0x94cb2e
cGZWinTextEdit::cGZWinTextEdit(uint32_t flags)
    : mEditStyle(0)
{
    for (uint32_t &c : mColors) c = kDefaultColorBlack;
    mCaretColor = kDefaultColorBlack;
    mHighlightColor = kDefaultColorBlack;
    mOutlineColor = kDefaultColorBlack;
    mDoubleClickTimer.Construct(kStopwatchModeMs);
    ResetDefaults(flags);
}

// 0x94cc21
cGZWinTextEdit::~cGZWinTextEdit() noexcept { cGZWinTextEdit::Teardown(); }

// 0x94fed0 (slot 173)
void cGZWinTextEdit::ResetDefaults(uint32_t flags)
{
    mPasswordChar = '*';
    mEncoding = RZText::DefaultEncoding();
    mWordDelimiters.mString = "-";
    mMaxText = -1;
    mTargetCaretX = -1;
    mGutterX = 5;
    mGutterY = 0;
    mLineHeight = 1;
    mMaxGlyphs = 0;
    mClientWidth = 0;
    mClientHeight = 0;
    mVisibleLines = 0;
    mTopLine = 0;
    mFirstVisibleChar = 0;
    mScrollX = 0;
    mBackgroundImage = nullptr;
    mNineSliceBackground = true;
    mMaxUndo = kDefaultMaxUndo;
    mCaretVisible = false;
    mCaretColor = kDefaultColorBlack;
    mOutlineColor = kDefaultColorBlack;
    mFont.Assign(nullptr);
    mFontId = 0;
    mVScrollbar = nullptr;
    mHScrollbar = nullptr;
    mVScrollImage = nullptr;
    mHScrollImage = nullptr;
    mExternalVScrollbar.Assign(nullptr);
    mExternalHScrollbar.Assign(nullptr);
    mSavedExternalVScrollbar.Assign(nullptr);
    mSavedExternalHScrollbar.Assign(nullptr);
    mHighlightColor = kDefaultColorBlack;
    mVScrollImageRect = {0, 0, 0, 0};
    mHScrollImageRect = {0, 0, 0, 0};
    mCaretLine = 0;
    mCaretCol = 0;
    mCaretIndex = 0;
    mSelStart = 0;
    mSelEnd = 0;
    cGZWin::SetBackgroundColor(255, 255, 255);
    for (uint32_t i = 0; i < kColorCount; ++i) static_cast<cIGZWinTextEdit *>(this)->ResetColor(i);
    mDoubleClickTimer.mMode = kStopwatchModeMs;
    mDoubleClickTimer.mStart = 0;
    mDoubleClickTimer.mAccumulated = 0;
    mCaretBlinkPeriod = kDefaultCaretPeriodMs;
    mDoubleClickTime = kDefaultDoubleClickMs;
    mCaretTimer.SetCallback(&CaretTimerCallback, this);
    mScrollTimer.SetCallback(&ScrollTimerCallback, this);
    mClipboard = nullptr;
    static_cast<cIGZWinTextEdit *>(this)->SetFlags(flags);
}

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown & cGZWin overrides (+0 face)

// 0x95079a
bool cGZWinTextEdit::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZWinTextEdit::kIID) return qi::GZWinQueryInterface(this, nullptr, riid, ppv);
    *ppv = static_cast<cIGZWinTextEdit *>(this);
    AddRef();
    return true;
}

// 0x94d524
bool cGZWinTextEdit::DoMessage(cGZMessage *message)
{
    const uint32_t type = message->mId;
    if (type == kMsgNotify) {
        if (message->mData1 == kMsgScrollbarValue) {
            if (message->mObject == nullptr) {
                if (!mVScrollbar) return true;
                const int32_t val = mVScrollbar->GetValue();
                if (val == mTopLine) return true;
                mTopLine = val;
                Invalidate();
                return true;
            }
            if (message->mObject == reinterpret_cast<void *>(kHScrollbarTag)) {
                if (!mHScrollbar) return true;
                const int32_t val = mHScrollbar->GetValue();
                if (val == mScrollX) return true;
                mScrollX = val;
                Invalidate();
                return true;
            }
        }
    } else if (type == kMsgScrollbar2Value) {
        if (message->mObject == nullptr) {
            if (!mExternalVScrollbar) return true;
            const int32_t val = mExternalVScrollbar->Value();
            if (val == mTopLine) return true;
            mTopLine = val;
            Invalidate();
            return true;
        }
        if (message->mObject == reinterpret_cast<void *>(kHScrollbarTag)) {
            if (!mExternalHScrollbar) return true;
            const int32_t val = mExternalHScrollbar->Value();
            if (val == mScrollX) return true;
            mScrollX = val;
            Invalidate();
            return true;
        }
    } else if (type == kMsgCaretBlink) {
        OnCaretBlink();
        return true;
    } else if (type == kMsgDragScroll) {
        OnDragScrollTick();
        return true;
    }
    return cGZWin::DoMessage(message);
}

// 0x94fd98
bool cGZWinTextEdit::Activate()
{
    if (IsActivated()) return true;
    cGZWin::Activate();
    if (!mFont) {
        if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())) {
            const uint32_t fontId = mFontId != 0 ? mFontId : kDefaultFontId;
            cIGZUnknown *font = ctrlMgr->GetFont(fontId);
            if (!font) font = ctrlMgr->GetFont(kDefaultFontId);
            static_cast<cIGZWinTextEdit *>(this)->SetFontObject(font);
        }
    }
    mLineStarts.reserve(16);
    mClientWidth = ComputeClientWidth();
    if (mEditStyle & kStyleEditable) {
        cIGZCursorManager *const cursorMgr = GetCursorManager();
        SetCursor(cursorMgr->GetCursor(kCursorIBeam), false);
    }
    if (IsVisible() && (mEditStyle & kCaretStyle) == kCaretStyle) SetCaretBlinking(true);
    mEncoding = RZText::DefaultEncoding();
    if (!mClipboard) {
        cIGZClipboardManager *const clip = QueryClipboardManager();
        mClipboard = clip;
        if (clip) {
            // Match 0x94fd98 temporary holder AddRef/Release pair (observable on clipboard mocks).
            clip->AddRef();
            clip->Release();
        }
    }
    if (static_cast<cIGZWinTextEdit *>(this)->HasPrompt())
        static_cast<cIGZWinTextEdit *>(this)->ShowPrompt();
    RecalculateMetrics();
    return true;
}

// 0x95232f
bool cGZWinTextEdit::Teardown()
{
    mFont.Assign(nullptr);
    if (mCaretTimer.IsActive()) mCaretTimer.Stop();
    if (mScrollTimer.IsActive()) mScrollTimer.Stop();
    if (mVScrollbar) {
        mVScrollbar->Release();
        mVScrollbar = nullptr;
    }
    if (mHScrollbar) {
        mHScrollbar->Release();
        mHScrollbar = nullptr;
    }
    if (mVScrollImage) {
        mVScrollImage->Release();
        mVScrollImage = nullptr;
    }
    if (mHScrollImage) {
        mHScrollImage->Release();
        mHScrollImage = nullptr;
    }
    if (mClipboard) {
        mClipboard->Release();
        mClipboard = nullptr;
    }
    mExternalVScrollbar.Assign(nullptr);
    mExternalHScrollbar.Assign(nullptr);
    mSavedExternalVScrollbar.Assign(nullptr);
    mSavedExternalHScrollbar.Assign(nullptr);
    return cGZWin::Teardown();
}

// 0x951323
void cGZWinTextEdit::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    cGZWin::SetArea(left, top, right, bottom);
    mClientWidth = ComputeClientWidth();
    RecalculateMetrics();
    LayoutScrollbars();
    UpdateScrollbars(true);
    Invalidate();
}

// 0x9514e0
uint32_t cGZWinTextEdit::SetFlag(uint32_t mask, uint32_t value)
{
    if (mask == kFlagVisible) {
        if (!static_cast<uint8_t>(value))
            SetCaretBlinking(false);
        else if ((mEditStyle & kCaretStyle) == kCaretStyle)
            SetCaretBlinking(true);
    }
    return cGZWin::SetFlag(mask, value);
}

// 0x952318
void cGZWinTextEdit::SetVisible(uint32_t visible)
{
    RefreshVisibilityAndScrollbars();
    cGZWin::SetVisible(visible);
}

// 0x9513d7
bool cGZWinTextEdit::SetCaption(const cIGZString *text)
{
    return static_cast<cIGZWinTextEdit *>(this)->SetText(text, false);
}

// 0x95149c
bool cGZWinTextEdit::SetBackgroundColorValue(uint32_t color)
{
    const bool result = cGZWin::SetBackgroundColorValue(color);
    if (mEditStyle & kStyleOpaque) Invalidate();
    return result;
}

// 0x951479
void cGZWinTextEdit::SetNativeBackgroundColor(uint32_t native)
{
    cGZWin::SetNativeBackgroundColor(native);
    if (mEditStyle & kStyleOpaque) Invalidate();
}

// 0x94e741
bool cGZWinTextEdit::OnFocusGained(ifaces::cIGZWin *previous)
{
    cIGZWinTextEdit *const face = this;
    if (mEditStyle & kStylePromptActive) {
        face->SetTextRaw("", 0, false);
        face->ClearFlagBits(kStylePromptActive);
    }
    Invalidate();
    if (mEditStyle & kStyleNotifyFocusGained)
        SendWindowMessage(FocusFallback(), kNotifyFocusGained, FaceWord(face), 0, 0);
    return cGZWin::OnFocusGained(previous);
}

// 0x94e4b6
bool cGZWinTextEdit::OnFocusLost(ifaces::cIGZWin *next)
{
    Invalidate();
    if (mEditStyle & kStyleNotifyFocusLost)
        SendWindowMessage(FocusFallback(), kNotifyFocusLost, FaceWord(this), 0, 0);
    return cGZWin::OnFocusLost(next);
}

// 0x94e501
bool cGZWinTextEdit::OnMouseDown(int32_t x, int32_t y, uint32_t keys)
{
    if ((mEditStyle & (kStyleEditable | kStyleSelectable)) != 0) {
        bool isDoubleClick = false;
        if (mDoubleClickTimer.IsRunning() && mDoubleClickTimer.Elapsed() < mDoubleClickTime) {
            isDoubleClick = true;
            mDoubleClickTimer.mStart = 0;
            mDoubleClickTimer.mAccumulated = 0;
        } else {
            mDoubleClickTimer.Restart();
        }
        SetCapture();
        uint32_t line = 0;
        uint32_t col = 0;
        cIGZWinTextEdit *const face = this;
        face->PointToLineCol(&line, &col, x, y);
        face->SetInsertPos(static_cast<int32_t>(line), static_cast<int32_t>(col));
        StepBackFromNewline();
        if ((keys & 1u) == 0) mSelStart = mCaretIndex;
        mSelEnd = mCaretIndex;
        if (isDoubleClick) SelectWordAtCaret();
        Invalidate();
        mTargetCaretX = -1;
        return true;
    }
    SendWindowMessage(FocusFallback(), kNotifyMouseDown, FaceWord(this), static_cast<uint32_t>(x),
                      static_cast<uint32_t>(y));
    return true;
}

// 0x94e5ef
bool cGZWinTextEdit::OnMouseDownR(int32_t x, int32_t y, uint32_t /*keys*/)
{
    if ((mEditStyle & (kStyleEditable | kStyleSelectable)) == 0)
        SendWindowMessage(FocusFallback(), kNotifyMouseDownR, FaceWord(this), static_cast<uint32_t>(x),
                          static_cast<uint32_t>(y));
    return true;
}

// 0x94e6b0
bool cGZWinTextEdit::OnMouseUp(int32_t /*x*/, int32_t /*y*/, uint32_t /*keys*/)
{
    if ((mEditStyle & (kStyleEditable | kStyleSelectable)) != 0 && HasCapture()) {
        ReleaseCapture();
        StopDragScrollTimer();
    }
    return true;
}

// 0x94e629
bool cGZWinTextEdit::OnMouseMove(int32_t x, int32_t y, uint32_t /*keys*/)
{
    if ((mEditStyle & (kStyleEditable | kStyleSelectable)) != 0) {
        if (HasCapture()) {
            StartDragScrollTimer();
            uint32_t line = 0;
            uint32_t col = 0;
            cIGZWinTextEdit *const face = this;
            face->PointToLineCol(&line, &col, x, y);
            face->SetInsertPos(static_cast<int32_t>(line), static_cast<int32_t>(col));
            StepBackFromNewline();
            if (mSelEnd != mCaretIndex) {
                mSelEnd = mCaretIndex;
                Invalidate();
            }
        } else {
            StopDragScrollTimer();
        }
    }
    return true;
}

// 0x94e6dc
bool cGZWinTextEdit::OnMouseWheel(int32_t /*x*/, int32_t /*y*/, uint32_t /*keys*/, int32_t delta)
{
    if (!HasCapture()) {
        if (delta > 0) {
            for (int32_t steps = delta / 100; steps > 0; --steps)
                static_cast<cIGZWinTextEdit *>(this)->ScrollUp();
        } else if (delta < 0) {
            for (int32_t steps = delta / -100; steps > 0; --steps)
                static_cast<cIGZWinTextEdit *>(this)->ScrollDown();
        }
    }
    return true;
}

// 0x94d795
bool cGZWinTextEdit::OnKeyChar(uint8_t ch)
{
    // Match 0x94d795: queries Ctrl/Alt unconditionally even though the results are discarded.
    mKeyboard->IsKeyDownNow(kKeyCtrl);
    mKeyboard->IsKeyDownNow(kKeyAlt);
    if (mEditStyle & kStyleEditable) {
        const uint8_t c = ch == kKeyReturn ? '\n' : ch;
        if (c < 0x20 && c != '\n') return true;
        if (mEncoding == 8 || mEncoding > 99) {
            if (mPendingLeadBytes.mString.empty() && IsMultiByteLead(c, mEncoding)) {
                mPendingLeadBytes.mString.push_back(static_cast<char>(c));
                return true;
            }
            mPendingLeadBytes.mString.push_back(static_cast<char>(c));
            const uint32_t trail = RZText::TrailCount(static_cast<uint8_t>(mPendingLeadBytes.mString[0]), mEncoding);
            if (mPendingLeadBytes.mString.size() < trail + 1) return true;
        } else {
            mPendingLeadBytes.mString.assign(1, static_cast<char>(c));
        }
        if (!HasCapture()) InsertTypedString(&mPendingLeadBytes);
    }
    mPendingLeadBytes.mString.clear();
    return false;
}

// 0x94e493
bool cGZWinTextEdit::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    if (key == kKeyEscape) return SendWindowMessage(FocusFallback(), kMsgKeyUp, kKeyEscape, modifiers, 0);
    return true;
}

// 0x94d879
bool cGZWinTextEdit::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    const bool shift = (modifiers & 1u) != 0;
    const bool ctrl = (modifiers & 2u) != 0;
    const bool alt = (modifiers & 4u) != 0;
    cIGZWinTextEdit *const face = this;

    switch (key) {
    case kKeyBackspace: {
        if ((mEditStyle & kStyleEditable) == 0) return true;
        if (mSelStart != mSelEnd) {
            const uint32_t lo = mSelStart < mSelEnd ? mSelStart : mSelEnd;
            const uint32_t hi = mSelStart < mSelEnd ? mSelEnd : mSelStart;
            const CaretState before{mCaretLine, mCaretCol, mCaretIndex, mSelStart, mSelEnd};
            cRZString removed;
            const uint32_t count = face->DeleteRange(lo, hi - lo, &removed);
            if (count == 0)
                PlaySound(kSoundEdit);
            else
                RecordUndoDelete(&before, lo, removed.Data(), count);
            face->SetInsertIndex(lo);
        } else if (mCaretIndex == 0) {
            PlaySound(kSoundEdit);
        } else {
            const CaretState before{mCaretLine, mCaretCol, mCaretIndex, mSelStart, mSelEnd};
            cRZString removed;
            const uint32_t prevLen =
                RZText::PrevCharLength(mText.Data() + mCaretIndex, mCaretIndex, mEncoding);
            if (!face->DeleteCharAt(mCaretIndex - prevLen, true, &removed))
                PlaySound(kSoundEdit);
            else
                RecordUndoDelete(&before, before.index - prevLen, removed.Data(), removed.Strlen());
        }
        mTargetCaretX = -1;
        mSelEnd = mCaretIndex;
        mSelStart = mCaretIndex;
        if (mEditStyle & kStyleNotifyChange)
            SendWindowMessage(FocusFallback(), kNotifyTextChanged, FaceWord(face), 0, 0);
        return true;
    }
    case kKeyReturn:
        if (mEditStyle & kStyleNotifyReturn)
            SendWindowMessage(FocusFallback(), kNotifyKey, FaceWord(face), key, 0);
        return true;
    case kKeyEscape:
        if ((mEditStyle & (kStyleEditable | kStyleSelectable)) != 0) {
            if (mSelStart != mSelEnd) {
                mSelEnd = mCaretIndex;
                mSelStart = mCaretIndex;
                Invalidate();
            }
            return SendWindowMessage(FocusFallback(), kMsgKeyDown, kKeyEscape, modifiers, 0);
        }
        // Falls through to copy check in original when non-editable/non-selectable (ctrl required).
        return true;
    case kKeyPageUp: {
        if ((mEditStyle & (kStyleEditable | kStyleSingleLine)) != kStyleEditable) return true;
        if (mCaretLine == 0) {
            if (mSelStart == mSelEnd) {
                PlaySound(kSoundNav);
                return true;
            }
        } else {
            int32_t px = 0;
            int32_t py = 0;
            face->LineColToPoint(mCaretLine, mCaretCol, &px, &py);
            mCaretLine = mCaretLine < static_cast<uint32_t>(mVisibleLines)
                             ? 0u
                             : mCaretLine - static_cast<uint32_t>(mVisibleLines);
            if (mTargetCaretX == -1) mTargetCaretX = px;
            face->XToLineCol(mCaretLine, &mCaretCol, px);
            face->LineColToIndex(mCaretLine, mCaretCol, &mCaretIndex);
            StepBackFromNewline();
        }
        if (!shift) mSelStart = mCaretIndex;
        mSelEnd = mCaretIndex;
        EnsureCaretVisible();
        Invalidate();
        return true;
    }
    case kKeyPageDown: {
        if ((mEditStyle & kStyleEditable) == 0 || (mEditStyle & kStyleSingleLine) != 0) return true;
        const uint32_t lineCount = static_cast<uint32_t>(mLineStarts.size());
        if (lineCount > 0 && mCaretLine < lineCount - 1) {
            int32_t px = 0;
            int32_t py = 0;
            face->LineColToPoint(mCaretLine, mCaretCol, &px, &py);
            uint32_t nextLine = mCaretLine + static_cast<uint32_t>(mVisibleLines);
            if (mCaretLine >= lineCount - static_cast<uint32_t>(mVisibleLines)) nextLine = lineCount - 1;
            mCaretLine = nextLine;
            if (mTargetCaretX == -1) mTargetCaretX = px;
            face->XToLineCol(mCaretLine, &mCaretCol, px);
            face->LineColToIndex(mCaretLine, mCaretCol, &mCaretIndex);
            StepBackFromNewline();
        } else if (mSelStart == mSelEnd) {
            PlaySound(kSoundNav);
            return true;
        }
        if (!shift) mSelStart = mCaretIndex;
        mSelEnd = mCaretIndex;
        EnsureCaretVisible();
        if (mEditStyle & kStyleCaret) ShowCaretIfFocused();
        Invalidate();
        return true;
    }
    case kKeyEnd: {
        if ((mEditStyle & (kStyleEditable | kStyleSelectable)) == 0) return true;
        const uint32_t lineLen = face->GetLineLength(mCaretLine);
        if (mCaretCol == lineLen && mSelStart == mSelEnd) {
            mTargetCaretX = -1;
            return true;
        }
        if (!ctrl) {
            if (mCaretCol != lineLen) {
                mCaretCol = lineLen;
                face->LineColToIndex(mCaretLine, lineLen, &mCaretIndex);
                StepBackFromNewline();
            }
        } else {
            mCaretIndex = mText.Strlen();
            face->IndexToLineCol(&mCaretLine, &mCaretCol, mCaretIndex);
        }
        if (!shift) mSelStart = mCaretIndex;
        mSelEnd = mCaretIndex;
        EnsureCaretVisible();
        ShowCaretIfFocused();
        Invalidate();
        mTargetCaretX = -1;
        return true;
    }
    case kKeyHome: {
        if ((mEditStyle & (kStyleEditable | kStyleSelectable)) == 0) return true;
        if (mCaretCol == 0 && mSelStart == mSelEnd) {
            mTargetCaretX = -1;
            return true;
        }
        if (ctrl) {
            mCaretIndex = 0;
            face->IndexToLineCol(&mCaretLine, &mCaretCol, 0);
        } else if (mCaretCol != 0) {
            mCaretCol = 0;
            face->LineColToIndex(mCaretLine, 0, &mCaretIndex);
        }
        if (!shift) mSelStart = mCaretIndex;
        mSelEnd = mCaretIndex;
        EnsureCaretVisible();
        ShowCaretIfFocused();
        Invalidate();
        mTargetCaretX = -1;
        return true;
    }
    case kKeyLeft: {
        if ((mEditStyle & (kStyleEditable | kStyleSelectable)) == 0) return true;
        if (mCaretIndex == 0) {
            if (mSelStart == mSelEnd) {
                PlaySound(kSoundNav);
                mTargetCaretX = -1;
                return true;
            }
        } else if (alt) {
            if (mCaretCol != 0) {
                mCaretCol = 0;
                face->LineColToIndex(mCaretLine, 0, &mCaretIndex);
            }
        } else if (!ctrl) {
            MoveCaretByUnits(-1);
        } else {
            face->MoveInsertByWords(-1);
        }
        if (!shift) mSelStart = mCaretIndex;
        mSelEnd = mCaretIndex;
        EnsureCaretVisible();
        if (mEditStyle & kStyleCaret) ShowCaretIfFocused();
        Invalidate();
        mTargetCaretX = -1;
        return true;
    }
    case kKeyRight: {
        if ((mEditStyle & (kStyleEditable | kStyleSelectable)) == 0) return true;
        if (mCaretIndex < mText.Strlen()) {
            if (alt) {
                const uint32_t lineLen = face->GetLineLength(mCaretLine);
                if (mCaretCol != lineLen) {
                    mCaretCol = lineLen;
                    face->LineColToIndex(mCaretLine, lineLen, &mCaretIndex);
                    StepBackFromNewline();
                }
            }
            if (!ctrl)
                MoveCaretByUnits(1);
            else
                face->MoveInsertByWords(1);
        } else if (mSelStart == mSelEnd) {
            PlaySound(kSoundNav);
            mTargetCaretX = -1;
            return true;
        }
        if (!shift) mSelStart = mCaretIndex;
        mSelEnd = mCaretIndex;
        EnsureCaretVisible();
        ShowCaretIfFocused();
        Invalidate();
        mTargetCaretX = -1;
        return true;
    }
    case kKeyUp:
    case kKeyDown: {
        if ((mEditStyle & (kStyleEditable | kStyleSelectable)) == 0 || (mEditStyle & kStyleSingleLine) != 0) {
            if (mEditStyle & kStyleNotifyChange)
                SendWindowMessage(FocusFallback(), kNotifyKey, FaceWord(face), key, 0);
            return true;
        }
        const uint32_t lineCount = static_cast<uint32_t>(mLineStarts.size());
        const bool canMove = key == kKeyUp ? (mCaretLine != 0) : (mCaretLine < lineCount - 1);
        if (canMove) {
            int32_t px = 0;
            int32_t py = 0;
            face->LineColToPoint(mCaretLine, mCaretCol, &px, &py);
            mCaretLine = key == kKeyUp ? (mCaretLine - 1) : (mCaretLine + 1);
            if (mTargetCaretX == -1) mTargetCaretX = px;
            face->XToLineCol(mCaretLine, &mCaretCol, mTargetCaretX);
            face->LineColToIndex(mCaretLine, mCaretCol, &mCaretIndex);
            StepBackFromNewline();
        } else if (mSelStart == mSelEnd) {
            PlaySound(kSoundNav);
            return true;
        }
        if (!shift) mSelStart = mCaretIndex;
        mSelEnd = mCaretIndex;
        EnsureCaretVisible();
        Invalidate();
        return true;
    }
    case kKeyInsert:
        if ((mEditStyle & (kStyleEditable | kStyleOverwriteToggle)) == (kStyleEditable | kStyleOverwriteToggle))
            mEditStyle ^= kStyleOverwrite;
        return true;
    case kKeyDelete: {
        if ((mEditStyle & kStyleEditable) == 0) return true;
        if (mSelStart != mSelEnd) {
            const uint32_t lo = mSelStart < mSelEnd ? mSelStart : mSelEnd;
            const uint32_t hi = mSelStart < mSelEnd ? mSelEnd : mSelStart;
            const CaretState before{mCaretLine, mCaretCol, mCaretIndex, mSelStart, mSelEnd};
            cRZString removed;
            const uint32_t count = face->DeleteRange(lo, hi - lo, &removed);
            if (count == 0)
                PlaySound(kSoundEdit);
            else
                RecordUndoDelete(&before, lo, removed.Data(), count);
            face->SetInsertIndex(lo);
        } else if (mCaretIndex < mText.Strlen()) {
            const CaretState before{mCaretLine, mCaretCol, mCaretIndex, mSelStart, mSelEnd};
            cRZString removed;
            if (!face->DeleteCharAt(mCaretIndex, false, &removed))
                PlaySound(kSoundEdit);
            else
                RecordUndoDelete(&before, before.index, removed.Data(), removed.Strlen());
        } else {
            PlaySound(kSoundEdit);
        }
        mTargetCaretX = -1;
        mSelEnd = mCaretIndex;
        mSelStart = mCaretIndex;
        if (mEditStyle & kStyleNotifyChange)
            SendWindowMessage(FocusFallback(), kNotifyTextChanged, FaceWord(face), 0, 0);
        return true;
    }
    case kKeyC:
    case kKeyX: {
        if (!ctrl || shift || alt) return true;
        if ((mEditStyle & kStyleSelectable) == 0 || (mEditStyle & kStylePassword) != 0) return true;
        if (HasCapture()) return true;
        if (mClipboard) {
            uint32_t selA = 0;
            uint32_t selB = 0;
            face->GetSelection(&selA, &selB);
            if (selA != selB) {
                if (selB < selA) {
                    const uint32_t tmp = selA;
                    selA = selB;
                    selB = tmp;
                }
                cRZString clipText(mText.Data() + selA, selB - selA);
                mClipboard->SetText(&clipText, true, 0);
            }
        }
        if (key == kKeyX) OnKeyDown(kKeyDelete, 0);
        return true;
    }
    case kKeyV: {
        if (!ctrl || shift || alt) return true;
        if (HasCapture()) return true;
        if ((mEditStyle & (kStyleEditable | kStyleSelectable)) != (kStyleEditable | kStyleSelectable)) return true;
        if (!mClipboard) return true;
        cRZString clipText;
        if (mClipboard->GetText(&clipText, 0)) InsertTypedString(&clipText);
        return true;
    }
    case kKeyY:
        if (!ctrl || alt) return true;
        if (!mRedoStack.empty()) {
            face->Redo();
            return true;
        }
        PlaySound(kSoundUndoRedo);
        return true;
    case kKeyZ:
        if (!ctrl || alt) return true;
        if (!mUndoStack.empty()) {
            face->Undo();
            return true;
        }
        PlaySound(kSoundUndoRedo);
        return true;
    default:
        return true;
    }
}

// 0x94e7bc
bool cGZWinTextEdit::Draw()
{
    uint32_t line = static_cast<uint32_t>(mTopLine);
    uint32_t endLine = line + static_cast<uint32_t>(mVisibleLines);
    ifaces::cIGZWin *const focused = GetFocus();
    const bool hasFocus = focused == Self();

    const uint32_t color0 = ColorFromRGB(mColors[0]);
    const uint32_t color1 = ColorFromRGB(mColors[1]);
    const uint32_t color4 = ColorFromRGB(mColors[4]);
    const uint32_t color5 = ColorFromRGB(mColors[5]);

    const cRZString *displayText = &mText;
    uint32_t selStart = mSelStart;
    uint32_t selEnd = mSelEnd;
    if (mEditStyle & kStylePassword) {
        const uint32_t charCount =
            CountChars(reinterpret_cast<const uint8_t *>(mText.Data()), mText.Strlen(), mEncoding);
        if (mPasswordMask.mString.size() != charCount) mPasswordMask.mString.resize(charCount, mPasswordChar);
        displayText = &mPasswordMask;
        selStart = CountChars(reinterpret_cast<const uint8_t *>(mText.Data()), mSelStart, mEncoding);
        selEnd = CountChars(reinterpret_cast<const uint8_t *>(mText.Data()), mSelEnd, mEncoding);
    }

    const uint32_t scrollOffsetX = GetScrollOffsetX();
    const uint32_t totalLines = static_cast<uint32_t>(mLineStarts.size());
    if (totalLines < endLine) endLine = totalLines;

    if (mEditStyle & kStyleOpaque) {
        const cGZRect localRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
        if (!mBackgroundImage) {
            mDrawContext->SetColor(GetBackgroundColor());
            mDrawContext->FillRect(&localRect);
        } else {
            const int32_t *const imgRect = mBackgroundImage->GetRect();
            cGZRect srcRect{imgRect[0], imgRect[1], imgRect[2], imgRect[3]};
            if (!mNineSliceBackground) {
                mDrawContext->DrawTextureClipped(mBackgroundImage, &srcRect, &localRect, 0, 0);
            } else {
                srcRect.right /= 3;
                srcRect.bottom /= 3;
                cGZRect destRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
                if (cIGZWinScrollbar *const v = mVScrollbar) {
                    destRect.right -= As<ifaces::cIGZWin>(v->GetWindow())->GetWidth();
                } else if (cIGZWinScrollbar2 *const ev = mExternalVScrollbar.Get()) {
                    destRect.right -= As<ifaces::cIGZWin>(ev->GetWindow())->GetWidth();
                }
                if (cIGZWinScrollbar *const h = mHScrollbar) {
                    destRect.bottom -= As<ifaces::cIGZWin>(h->GetWindow())->GetHeight();
                } else if (cIGZWinScrollbar2 *const eh = mExternalHScrollbar.Get()) {
                    destRect.bottom -= As<ifaces::cIGZWin>(eh->GetWindow())->GetHeight();
                }
                GZWinDraw9SliceImage(mDrawContext, mBackgroundImage, &srcRect, &destRect, true);
            }
        }
    }

    if (mClientWidth != 0) {
        int32_t drawY = mLocalArea[1] + mGutterY;
        const bool isWordWrapNoHScroll = !mHScrollbar && !mExternalHScrollbar &&
                                          (mEditStyle & (kStyleSingleLine | kStyleWordWrap)) == kStyleWordWrap;
        for (; line < endLine; ++line) {
            int32_t drawX = mLocalArea[0] + mGutterX;
            uint32_t spanStart = mLineStarts[line];
            uint32_t spanEnd = 0;
            int32_t drawOffsetX = 0;
            uint32_t spanLen = 0;

            if (isWordWrapNoHScroll) {
                spanLen = static_cast<cIGZWinTextEdit *>(this)->GetLineLength(line);
                spanEnd = spanStart + spanLen;
            } else {
                GetVisibleLineSpan(line, scrollOffsetX, &spanStart, &spanEnd, &drawOffsetX);
                spanLen = spanEnd - spanStart;
                drawX += drawOffsetX;
            }

            if (spanLen != 0) {
                const char *const buf = displayText->Data();
                if (buf[spanEnd] == '\n') --spanLen;

                uint32_t hlStart = 0;
                uint32_t hlEnd = 0;
                if (mSelStart != mSelEnd) {
                    const uint32_t lo = selEnd < selStart ? selEnd : selStart;
                    const uint32_t hi = selStart < selEnd ? selEnd : selStart;
                    const uint32_t lineEnd = spanStart + spanLen;
                    if (spanStart < hi && lo < lineEnd) {
                        hlStart = static_cast<int32_t>(spanStart) < static_cast<int32_t>(lo) ? lo : spanStart;
                        hlEnd = static_cast<int32_t>(hi) < static_cast<int32_t>(lineEnd) ? hi : lineEnd;
                    }
                }

                cGZRect clipRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
                if (cIGZWinScrollbar *const v = mVScrollbar) {
                    clipRect.right -= As<ifaces::cIGZWin>(v->GetWindow())->GetWidth();
                } else if (cIGZWinScrollbar2 *const ev = mExternalVScrollbar.Get()) {
                    clipRect.right -= As<ifaces::cIGZWin>(ev->GetWindow())->GetWidth();
                }
                if (cIGZWinScrollbar *const h = mHScrollbar) {
                    clipRect.bottom -= As<ifaces::cIGZWin>(h->GetWindow())->GetHeight();
                } else if (cIGZWinScrollbar2 *const eh = mExternalHScrollbar.Get()) {
                    clipRect.bottom -= As<ifaces::cIGZWin>(eh->GetWindow())->GetHeight();
                }
                clipRect.left += mGutterX;
                clipRect.right -= mGutterX;

                const bool showSel = (hasFocus || (mEditStyle & kStyleShowSelectionAlways) != 0) &&
                                     hlStart != hlEnd && spanStart < hlEnd && hlStart <= spanEnd;
                if (showSel) {
                    const uint32_t fullWidth = mFont->GetWidth(buf + spanStart, spanLen);
                    if (hlStart <= spanStart && spanStart + spanLen <= hlEnd) {
                        const cGZRect hlRect{drawX, drawY, drawX + static_cast<int32_t>(fullWidth),
                                             drawY + mLineHeight};
                        mDrawContext->SetColor(mHighlightColor);
                        mDrawContext->FillRect(&hlRect);
                        mFont->DrawText(mTargetBuffer, drawX, drawY, buf + spanStart, spanLen, color4, color5,
                                        &clipRect, nullptr);
                    } else {
                        mFont->DrawText(mTargetBuffer, drawX, drawY, buf + spanStart, spanLen, color0, color1,
                                        &clipRect, nullptr);
                        const uint32_t preWidth =
                            hlStart == spanStart ? 0u : mFont->GetWidth(buf + spanStart, hlStart - spanStart);
                        const uint32_t hlLen = hlEnd - hlStart;
                        const uint32_t hlWidth = mFont->GetWidth(buf + hlStart, hlLen);
                        const int32_t hlLeft = drawX + static_cast<int32_t>(preWidth);
                        const cGZRect hlRect{hlLeft, drawY, hlLeft + static_cast<int32_t>(hlWidth),
                                             drawY + mLineHeight};
                        mDrawContext->SetColor(mHighlightColor);
                        mDrawContext->FillRect(&hlRect);
                        mFont->DrawText(mTargetBuffer, hlLeft, drawY, buf + hlStart, hlLen, color4, color5, &clipRect,
                                        nullptr);
                    }
                } else {
                    mFont->DrawText(mTargetBuffer, drawX, drawY, buf + spanStart, spanLen, color0, color1, &clipRect,
                                    nullptr);
                }
            }
            drawY += mLineHeight;
        }

        if (mCaretVisible && hasFocus) {
            if (mCaretLine >= static_cast<uint32_t>(mTopLine) &&
                mCaretLine < static_cast<uint32_t>(mTopLine + mVisibleLines)) {
                const char *linePtr = displayText->Data();
                if (mCaretLine < mLineStarts.size()) linePtr += mLineStarts[mCaretLine];
                const int32_t caretOffset = static_cast<int32_t>(mFont->GetWidth(linePtr, mCaretCol));
                const int32_t leftEdge = mLocalArea[0] + mGutterX;
                int32_t caretX = (caretOffset - static_cast<int32_t>(scrollOffsetX)) + leftEdge;
                if (caretX >= leftEdge) {
                    const uint32_t caretWidth = static_cast<uint32_t>(mLineHeight) < 0x18u ? 1u : 2u;
                    if (caretX >= mLocalArea[2] && (mEditStyle & kStyleWordWrap) != 0)
                        caretX = mLocalArea[2] - static_cast<int32_t>(caretWidth) - mGutterX;
                    if (caretX < mLocalArea[2] - mGutterX) {
                        const int32_t relTop =
                            mGutterY + static_cast<int32_t>(mCaretLine - static_cast<uint32_t>(mTopLine)) * mLineHeight;
                        const int32_t y0 = mLocalArea[1] + relTop;
                        const int32_t y1 = y0 + mLineHeight;
                        const int32_t maxBottom = mLocalArea[3] - 1;
                        const int32_t yBottom = y1 < maxBottom ? y1 : maxBottom;
                        const int32_t yStart = mLocalArea[1] + (y0 >= mLocalArea[1] + 1 ? relTop : 1);
                        mDrawContext->SetColor(mCaretColor);
                        mDrawContext->SetLineWidth(static_cast<float>(caretWidth));
                        mDrawContext->DrawLine(caretX, yStart, caretX, yBottom);
                        mDrawContext->SetLineWidth(1.0f);
                    }
                }
            }
        }
    }

    if ((mEditStyle & kStyleOutline) != 0 && hasFocus)
        GZWinDrawFrame(mDrawContext, mLocalArea, mOutlineColor, 1);
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinTextEdit own virtual slots (+0 face, slots 174..177)

// 0x950f26 (slot 174)
bool cGZWinTextEdit::ScrollLeft()
{
    if ((mEditStyle & kStyleSingleLine) == 0) {
        if (!mHScrollbar && !mExternalHScrollbar && (mEditStyle & kStyleWordWrap) != 0) return true;
        mScrollX = static_cast<uint32_t>(mLineHeight) < static_cast<uint32_t>(mScrollX) ? (mScrollX - mLineHeight) : 0;
        UpdateScrollbars(false);
    } else if (static_cast<int32_t>(mFirstVisibleChar) > 0) {
        const uint32_t step = RZText::PrevCharLength(mText.Data() + mFirstVisibleChar, mFirstVisibleChar, mEncoding);
        mFirstVisibleChar -= step;
    }
    Invalidate();
    return true;
}

// 0x9510cf (slot 175)
bool cGZWinTextEdit::ScrollRight()
{
    if ((mEditStyle & kStyleSingleLine) == 0) {
        if (!mHScrollbar && !mExternalHScrollbar && (mEditStyle & kStyleWordWrap) != 0) return true;
        if (mClientWidth < mScrollX) {
            mScrollX = mClientWidth;
        } else {
            mScrollX += mLineHeight;
            if (mClientWidth < mScrollX) mScrollX = mClientWidth;
        }
        UpdateScrollbars(false);
    } else {
        const uint32_t len = mText.Strlen();
        if (len <= mCaretIndex || len <= mFirstVisibleChar) return true;
        const uint32_t step = RZText::CharLength(mText.Data() + mFirstVisibleChar, len - mFirstVisibleChar, mEncoding);
        mFirstVisibleChar += step;
    }
    Invalidate();
    return true;
}

// 0x94fb5d (slot 176)
void cGZWinTextEdit::MoveCaretByUnits(int32_t delta)
{
    if (mEncoding == 8 || mEncoding > 99) {
        while (delta > 0) {
            const uint32_t step =
                RZText::CharUnits(mText.Data() + mCaretIndex, mText.Strlen() - mCaretIndex, mEncoding);
            mCaretIndex += step;
            --delta;
        }
        while (delta < 0) {
            const uint32_t step = PrevCharUnits(mText.Data() + mCaretIndex, mCaretIndex, mEncoding);
            mCaretIndex -= step;
            ++delta;
        }
    } else {
        mCaretIndex = static_cast<uint32_t>(static_cast<int32_t>(mCaretIndex) + delta);
    }
    if (static_cast<int32_t>(mCaretIndex) < 0)
        mCaretIndex = 0;
    else if (mCaretIndex > mText.Strlen())
        mCaretIndex = mText.Strlen();
    static_cast<cIGZWinTextEdit *>(this)->IndexToLineCol(&mCaretLine, &mCaretCol, mCaretIndex);
}

// 0x94f099 (slot 177)
bool cGZWinTextEdit::PlaySound(uint32_t soundIndex)
{
    const uint32_t soundId = mSoundIds[soundIndex];
    if (soundId == 0) return false;
    auto *const snd = static_cast<cIGZSndSys *>(GetCachedSoundProbe());
    if (!snd) return false;
    void *eventObj = nullptr;
    if (snd->CreateEvent(kSoundEventType, kSoundEventIid, &eventObj, soundId, 0, 0, 0)) {
        const bool ok = snd->QueueEvent(static_cast<cIGZUnknown *>(eventObj));
        if (eventObj) static_cast<cIGZUnknown *>(eventObj)->Release();
        return ok;
    }
    if (eventObj) static_cast<cIGZUnknown *>(eventObj)->Release();
    return false;
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinTextEdit slots (+0xf8 face)

// 0x94fa6c (slot 7)
void cGZWinTextEdit::GetClientRect(cGZRect *out)
{
    out->left = mGutterX;
    out->top = mGutterY;
    out->right = mGutterX + mClientWidth;
    out->bottom = mGutterY + mClientHeight;
}

// 0x95160c (slot 9)
void cGZWinTextEdit::SetFontObject(cIGZUnknown *font)
{
    if (static_cast<cIGZFont *>(font) == mFont.Get()) return;
    mFont.Assign(static_cast<cIGZFont *>(font));
    if (IsActivated()) {
        RecalculateMetrics();
        Invalidate();
    }
}

// 0x951693 (slot 10)
bool cGZWinTextEdit::SetFont(uint32_t font)
{
    mFontId = font;
    if (IsActivated()) {
        const uint32_t fontId = mFontId != 0 ? mFontId : kDefaultFontId;
        auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
        if (cIGZUnknown *const obj = ctrlMgr->GetFont(fontId))
            static_cast<cIGZWinTextEdit *>(this)->SetFontObject(obj);
    }
    return true;
}

// 0x94f385 (slot 11)
bool cGZWinTextEdit::GetFont(uint32_t *font)
{
    if (mFontId == 0) return false;
    *font = mFontId;
    return true;
}

// 0x95166a (slot 12)
bool cGZWinTextEdit::SetColor(uint32_t index, uint32_t color)
{
    const uint32_t rgb = ColorToRGB(color);
    return static_cast<cIGZWinTextEdit *>(this)->SetColorRGB(index, rgb);
}

// 0x951649 (slot 13)
bool cGZWinTextEdit::SetDefaultTextColor(uint32_t color)
{
    mColors[0] = ColorToRGB(color);
    return true;
}

// 0x94f344 (slot 14)
bool cGZWinTextEdit::GetColor(uint32_t index, uint32_t *native)
{
    uint32_t rgb = kDefaultColorBlack;
    if (!static_cast<cIGZWinTextEdit *>(this)->GetColorRGB(index, &rgb)) return false;
    *native = ColorFromRGB(rgb);
    return true;
}

// 0x951465 (slot 15)
bool cGZWinTextEdit::SetColorRGB(uint32_t index, uint32_t rgb)
{
    mColors[index] = rgb;
    return true;
}

// 0x94f1d0 (slot 16)
bool cGZWinTextEdit::GetColorRGB(uint32_t index, uint32_t *rgb)
{
    *rgb = mColors[index];
    return true;
}

// 0x94d3f1 (slot 17)
bool cGZWinTextEdit::ResetColor(uint32_t index)
{
    if (index == 0 || index == 2)
        mColors[index] = kDefaultColorBlack;
    else
        mColors[index] = index == 4 ? kDefaultColorWhite : kDefaultColorGray;
    return true;
}

// 0x9513ee (slot 18)
void cGZWinTextEdit::SetCaretColor(uint32_t color) { mCaretColor = ColorToRGB(color); }

// 0x94f12d (slot 19)
bool cGZWinTextEdit::GetCaretColor(uint32_t *native)
{
    *native = ColorFromRGB(mCaretColor);
    return true;
}

// 0x94f39e (slot 22)
uint32_t cGZWinTextEdit::GetHighlightColor() { return ColorFromRGB(mHighlightColor); }

// 0x9516e0 (slot 23)
void cGZWinTextEdit::SetHighlightColor(uint32_t color) { mHighlightColor = ColorFromRGB(color); }

// 0x94f112 (slot 24)
void cGZWinTextEdit::GetBackgroundImage(cIGZLegacyImage **outImage, bool *outNineSlice)
{
    *outImage = mBackgroundImage;
    *outNineSlice = mNineSliceBackground;
}

// 0x951378 (slot 25)
void cGZWinTextEdit::SetBackgroundImage(cIGZLegacyImage *image, bool nineSlice)
{
    bool changed = false;
    if (mBackgroundImage != image) {
        AssignRef(mBackgroundImage, image);
        changed = true;
    }
    if (mNineSliceBackground != nineSlice) {
        mNineSliceBackground = nineSlice;
        changed = true;
    }
    if (changed) Invalidate();
}

// 0x950ff6 (slot 26)
bool cGZWinTextEdit::ScrollUp()
{
    if (mTopLine <= 0) return false;
    --mTopLine;
    UpdateScrollbars(false);
    Invalidate();
    return true;
}

// 0x950fb1 (slot 27)
bool cGZWinTextEdit::ScrollDown()
{
    const int32_t totalLines = static_cast<int32_t>(mLineStarts.size());
    if (totalLines - mVisibleLines - mTopLine <= 0) return false;
    ++mTopLine;
    UpdateScrollbars(false);
    Invalidate();
    return true;
}

// 0x9511ec (slot 28)
bool cGZWinTextEdit::ScrollToTop()
{
    if (mTopLine == 0 && mFirstVisibleChar == 0) return false;
    mTopLine = 0;
    mScrollX = 0;
    mFirstVisibleChar = 0;
    UpdateScrollbars(false);
    Invalidate();
    return true;
}

// 0x951198 (slot 29)
bool cGZWinTextEdit::ScrollToBottom()
{
    const int32_t totalLines = static_cast<int32_t>(mLineStarts.size());
    if (totalLines - mVisibleLines - mTopLine <= 0) return false;
    mTopLine = totalLines - mVisibleLines;
    mFirstVisibleChar = 0;
    mScrollX = 0;
    UpdateScrollbars(false);
    Invalidate();
    return true;
}

// 0x951083 (slot 30)
bool cGZWinTextEdit::PageUp()
{
    if (mTopLine == 0) return false;
    mTopLine = mTopLine < mVisibleLines ? 0 : (mTopLine - mVisibleLines);
    UpdateScrollbars(false);
    Invalidate();
    return true;
}

// 0x951028 (slot 31)
bool cGZWinTextEdit::PageDown()
{
    const int32_t totalLines = static_cast<int32_t>(mLineStarts.size());
    if (totalLines - mVisibleLines - mTopLine < 1) return false;
    int32_t next = mTopLine + mVisibleLines;
    if (static_cast<uint32_t>(totalLines - mVisibleLines) <= static_cast<uint32_t>(mTopLine)) next = totalLines - 1;
    mTopLine = next;
    UpdateScrollbars(false);
    Invalidate();
    return true;
}

// 0x9517ce (slot 33)
void cGZWinTextEdit::SetMaxText(uint32_t count) { mMaxText = static_cast<int32_t>(count); }

// 0x9517c1 (slot 35)
void cGZWinTextEdit::SetMaxGlyphs(uint32_t count) { mMaxGlyphs = static_cast<int32_t>(count); }

// 0x94f83e (slot 37)
uint32_t cGZWinTextEdit::GetLineCount() { return static_cast<uint32_t>(mLineStarts.size()); }

// 0x9517db (slot 39)
void cGZWinTextEdit::SetOutlineColor(bool outlined, uint32_t color)
{
    if (outlined)
        mEditStyle |= kStyleOutline;
    else
        mEditStyle &= ~kStyleOutline;
    mOutlineColor = ColorToRGB(color);
}

// 0x94f84f (slot 40)
uint32_t cGZWinTextEdit::GetOutlineColor(uint8_t *outlined, uint32_t *native)
{
    *outlined = (mEditStyle & kStyleOutline) != 0 ? 1u : 0u;
    const uint32_t result = ColorFromRGB(mOutlineColor);
    *native = result;
    return result;
}

// 0x95229c (slot 42)
void cGZWinTextEdit::SetGutterX(int32_t x)
{
    if (mGutterX == x) return;
    mGutterX = x;
    mClientWidth = ComputeClientWidth();
    RecalculateMetrics();
    if (IsActivated()) Invalidate();
}

// 0x9522e6 (slot 44)
void cGZWinTextEdit::SetGutterY(int32_t y)
{
    if (mGutterY == y) return;
    mGutterY = y;
    if (IsActivated()) Invalidate();
}

// 0x950ebc (slot 45)
void cGZWinTextEdit::Autofit()
{
    const uint32_t inner = static_cast<uint32_t>(GetHeight() - mGutterY * 2);
    uint32_t lines = inner / static_cast<uint32_t>(mLineHeight);
    if (static_cast<int32_t>(lines) < 1) lines = 1;
    const int32_t targetInner = mLineHeight * static_cast<int32_t>(lines);
    if (targetInner != static_cast<int32_t>(inner)) SetHeight(mGutterY * 2 + targetInner);
    LayoutScrollbars();
    UpdateScrollbars(true);
    Invalidate();
}

// 0x94fa47 (slot 46)
void cGZWinTextEdit::GetTextBuffer(char *outBuf, uint32_t *ioLen)
{
    const uint32_t avail = mText.Strlen();
    uint32_t n = *ioLen;
    if (avail < n) {
        *ioLen = avail;
        n = avail;
    }
    mText.mString.copy(outBuf, n, 0);
}

// 0x9520c0 (slot 50)
bool cGZWinTextEdit::SetText(const cIGZString *text, bool notify)
{
    const uint32_t len = text->Strlen();
    const char *const data = text->Data();
    return static_cast<cIGZWinTextEdit *>(this)->SetTextRaw(data, len, notify);
}

// 0x9520ed (slot 51)
bool cGZWinTextEdit::SetTextRaw(const char *text, uint32_t len, bool notify)
{
    const char *const src = text ? text : "";
    if (len == 0) len = static_cast<uint32_t>(std::strlen(src));
    mText.mString.clear();
    cRZString clean(src, len);
    const int32_t stripped = FilterControlCharsString(&clean);
    const int32_t thaiStripped = FilterThaiSequence(&clean, &mText, 0);
    if (stripped + thaiStripped != 0) PlaySound(kSoundFilteredChar);

    if (clean.mString.empty()) {
        RecalculateMetrics();
        Invalidate();
    } else {
        const uint32_t kept =
            mMaxGlyphs == 0
                ? ClampBytesToLimit(clean.Data(), clean.Strlen(), static_cast<uint32_t>(mMaxText), mEncoding)
                : ClampUnitsToLimit(clean.Data(), clean.Strlen(), mMaxGlyphs, mEncoding);
        if (kept < clean.Strlen()) PlaySound(kSoundEdit);
        mText.mString.assign(clean.Data(), kept);
        ReflowLines(0);
        UpdateScrollbars(true);
        mCaretLine = 0;
        mCaretCol = 0;
        mCaretIndex = 0;
        mSelStart = 0;
        mSelEnd = 0;
        UpdateScrollbarVisibility();
        Invalidate();
    }
    mUndoStack.clear();
    mRedoStack.clear();
    if (notify) SendWindowMessage(FocusFallback(), kNotifyTextChanged, FaceWord(this), 0, 0);
    static_cast<cIGZWinTextEdit *>(this)->ClearFlagBits(kStylePromptActive);
    return true;
}

// 0x9502db (slot 52)
uint32_t cGZWinTextEdit::InsertTextAtPos(const char *text, uint32_t len, uint32_t line, uint32_t col)
{
    uint32_t index = 0;
    cIGZWinTextEdit *const face = this;
    face->LineColToIndex(line, col, &index);
    return face->InsertText(text, len, index);
}

// 0x9500d2 (slot 53)
uint32_t cGZWinTextEdit::InsertText(const char *text, uint32_t len, uint32_t index)
{
    if (index > mText.Strlen()) index = mText.Strlen();
    cRZString clean(text, len);
    const int32_t stripped = FilterControlCharsString(&clean);
    const int32_t thaiStripped = FilterThaiSequence(&clean, &mText, index);
    if (stripped + thaiStripped != 0) PlaySound(kSoundFilteredChar);

    uint32_t inserted = 0;
    if (!clean.mString.empty()) {
        if (mMaxGlyphs == 0) {
            inserted = ClampBytesToLimit(text, clean.Strlen(), static_cast<uint32_t>(mMaxText) - mText.Strlen(),
                                         mEncoding);
        } else {
            int32_t existingUnits = CountTextUnits(mText.Data(), mText.Strlen(), mEncoding);
            uint32_t probeLen = clean.Strlen();
            if (existingUnits != 0) {
                const uint16_t firstCh =
                    NextUtf16Char(reinterpret_cast<const uint8_t *>(text), &probeLen, mEncoding);
                if (RZText::IsThaiMark(firstCh)) --existingUnits;
            }
            inserted = ClampUnitsToLimit(text, clean.Strlen(), mMaxGlyphs - existingUnits, mEncoding);
        }

        if (inserted != 0) {
            if (mLineStarts.empty()) EnsureFirstLineStart();
            mText.mString.insert(index, clean.Data(), inserted);
            cIGZWinTextEdit *const face = this;
            const uint32_t charDelta =
                CountChars(reinterpret_cast<const uint8_t *>(clean.Data()), inserted, mEncoding);
            face->MoveInsertByChars(static_cast<int32_t>(charDelta));
            if (cGZWin::IsFlagSet(kFlagVisible)) {
                bool needsReflow = (mEditStyle & kStyleWordWrap) != 0 || index < mText.Strlen();
                if (!needsReflow) {
                    const char *const data = clean.Data();
                    for (uint32_t i = 0; i < inserted; ++i) {
                        if (data[i] == '\n') {
                            needsReflow = true;
                            break;
                        }
                    }
                }
                if (needsReflow) {
                    uint32_t line = 0;
                    uint32_t col = 0;
                    face->IndexToLineCol(&line, &col, index);
                    ReflowLines(line - 1);
                    face->IndexToLineCol(&mCaretLine, &mCaretCol, mCaretIndex);
                    UpdateScrollbars(true);
                }
                RefreshVisibilityAndScrollbars();
            }
        }
    }
    return inserted;
}

// 0x950af1 (slot 54)
bool cGZWinTextEdit::DeleteCharAt(uint32_t index, bool singleChar, cIGZString *deleted)
{
    const uint32_t len = mText.Strlen();
    // ORIGINAL-BUG: 0x950af1 wraps index to len - 1 without guarding len == 0 (internal callers check non-empty).
    if (index >= len) index = len - 1;
    const uint32_t count =
        singleChar ? RZText::CharLength(mText.Data() + index, len - index, mEncoding)
                   : RZText::CharUnits(mText.Data() + index, len - index, mEncoding);
    if (deleted) deleted->FromChar(mText.Data() + index, count);
    mText.mString.erase(index, count);
    cIGZWinTextEdit *const face = this;
    if (singleChar) face->MoveInsertByChars(-1);
    mCaretIndex = index;
    face->IndexToLineCol(&mCaretLine, &mCaretCol, index);
    ReflowLines(mCaretLine - 1);
    UpdateScrollbars(true);
    face->IndexToLineCol(&mCaretLine, &mCaretCol, mCaretIndex);
    const int32_t excess = (mVisibleLines - static_cast<int32_t>(mLineStarts.size())) + mTopLine;
    if (excess > 0 && mTopLine > 0) {
        mTopLine -= excess < mTopLine ? excess : mTopLine;
        UpdateScrollbars(false);
    }
    EnsureCaretVisible();
    UpdateScrollbarVisibility();
    if (static_cast<uint32_t>(mLineStarts.size()) <= static_cast<uint32_t>(mVisibleLines)) {
        mTopLine = 0;
        UpdateScrollbars(false);
    }
    Invalidate();
    return true;
}

// 0x950cfe (slot 55)
uint32_t cGZWinTextEdit::DeleteRangePos(uint32_t line1, uint32_t col1, uint32_t line2, uint32_t col2,
                                        cIGZString * /*deleted*/)
{
    uint32_t idx1 = 0;
    uint32_t idx2 = 0;
    cIGZWinTextEdit *const face = this;
    face->LineColToIndex(line1, col1, &idx1);
    face->LineColToIndex(line2, col2, &idx2);
    const uint32_t count = idx2 < idx1 ? (idx1 - idx2) : (idx2 - idx1);
    return face->DeleteRange(idx1, count, nullptr);
}

// 0x950d55 (slot 56)
uint32_t cGZWinTextEdit::DeleteAtPos(uint32_t line, uint32_t col, uint32_t count, cIGZString *deleted)
{
    uint32_t index = 0;
    cIGZWinTextEdit *const face = this;
    face->LineColToIndex(line, col, &index);
    return face->DeleteRange(index, count, deleted);
}

// 0x950d88 (slot 57)
uint32_t cGZWinTextEdit::DeleteRange(uint32_t index, uint32_t count, cIGZString *deleted)
{
    const uint32_t len = mText.Strlen();
    if (index >= len) return 0;
    if (index + count > len) count = len - index;
    if (deleted) deleted->FromChar(mText.Data() + index, count);
    mText.mString.erase(index, count);
    mCaretIndex = index;
    static_cast<cIGZWinTextEdit *>(this)->IndexToLineCol(&mCaretLine, &mCaretCol, index);
    ReflowLines(mCaretLine - 1);
    UpdateScrollbars(true);
    const int32_t excess = (mVisibleLines - static_cast<int32_t>(mLineStarts.size())) + mTopLine;
    if (excess > 0 && mTopLine > 0) {
        mTopLine -= excess < mTopLine ? excess : mTopLine;
        UpdateScrollbars(false);
    }
    EnsureCaretVisible();
    UpdateScrollbarVisibility();
    Invalidate();
    return count;
}

// 0x94d75b (slot 58)
uint32_t cGZWinTextEdit::FindText(const char *needle, uint32_t needleLen, uint32_t startPos, bool forward)
{
    const size_t pos =
        forward ? mText.mString.find(needle, startPos, needleLen) : mText.mString.rfind(needle, startPos, needleLen);
    return pos >= mText.mString.size() ? 0xffffffffu : static_cast<uint32_t>(pos);
}

// 0x94fa9e (slot 59)
bool cGZWinTextEdit::HasPrompt() { return !mPromptText.IsEmpty(); }

// 0x94f9b9 (slot 60)
bool cGZWinTextEdit::GetPrompt(cRZString *text)
{
    if (!static_cast<cIGZWinTextEdit *>(this)->HasPrompt()) return false;
    static_cast<cIGZString &>(*text) = mPromptText;
    return true;
}

// 0x951810 (slot 61)
void cGZWinTextEdit::SetPrompt(const cRZString *text, int32_t showNow)
{
    static_cast<cIGZString &>(mPromptText) = *text;
    if (static_cast<uint8_t>(showNow) != 0) static_cast<cIGZWinTextEdit *>(this)->ShowPrompt();
}

// 0x950e5f (slot 62)
void cGZWinTextEdit::ShowPrompt()
{
    cIGZWinTextEdit *const face = this;
    if (!face->HasPrompt()) return;
    const int32_t savedMaxGlyphs = mMaxGlyphs;
    const int32_t savedMaxText = mMaxText;
    mMaxGlyphs = 0;
    mMaxText = -1;
    face->SetText(&mPromptText, false);
    face->SetFlagBits(kStylePromptActive);
    mMaxText = savedMaxText;
    mMaxGlyphs = savedMaxGlyphs;
}

// 0x94f5a3 (slot 63)
void cGZWinTextEdit::PointToIndex(uint32_t *outIndex, int32_t x, int32_t y)
{
    uint32_t index = 0;
    if (!mText.mString.empty()) {
        uint32_t line = 0;
        uint32_t col = 0;
        static_cast<cIGZWinTextEdit *>(this)->PointToLineCol(&line, &col, x, y);
        index = mLineStarts[line] + col;
    }
    *outIndex = index;
}

// 0x94f1e6 (slot 64)
void cGZWinTextEdit::XToLineCol(uint32_t line, uint32_t *outCol, int32_t x)
{
    const int32_t targetX = x + static_cast<int32_t>(GetScrollOffsetX()) - mGutterX;
    if (mLineStarts.empty() || targetX < 1) {
        *outCol = 0;
        return;
    }
    *outCol = 0;
    const uint32_t lineLen = static_cast<cIGZWinTextEdit *>(this)->GetLineLength(line);
    const char *const textBegin = mText.Data();
    const char *const linePtr = textBegin + mLineStarts[line];
    const uint32_t totalLen = mText.Strlen();
    uint32_t col = 0;
    while (col < lineLen) {
        const uint32_t remaining = static_cast<uint32_t>((textBegin + totalLen) - (linePtr + col));
        const uint32_t step = RZText::CharLength(linePtr + col, remaining, mEncoding);
        const int32_t width = static_cast<int32_t>(mFont->GetWidth(linePtr, col + step));
        if (targetX <= width) return;
        col += step;
        *outCol = col;
    }
    *outCol = lineLen;
}

// 0x94f69a (slot 65)
void cGZWinTextEdit::PointToLineCol(uint32_t *outLine, uint32_t *outCol, int32_t x, int32_t y)
{
    const cRZString *displayText = &mText;
    int32_t encoding = mEncoding;
    if (mEditStyle & kStylePassword) {
        const uint32_t charCount =
            CountChars(reinterpret_cast<const uint8_t *>(mText.Data()), mText.Strlen(), mEncoding);
        if (mPasswordMask.mString.size() != charCount) mPasswordMask.mString.resize(charCount, mPasswordChar);
        displayText = &mPasswordMask;
        encoding = 0;
    }

    int32_t clampedX = y >= 0 ? x : 0;
    const int32_t clampedY = y >= 0 ? y : 0;
    if (clampedX < 0) clampedX = 0;
    const int32_t targetX = clampedX - mGutterX + static_cast<int32_t>(GetScrollOffsetX());

    uint32_t line = static_cast<uint32_t>(mTopLine) +
                    static_cast<uint32_t>(clampedY) / static_cast<uint32_t>(mLineHeight);
    const uint32_t lineCount = static_cast<uint32_t>(mLineStarts.size());
    if (line >= lineCount) line = lineCount - 1;
    *outLine = line;

    if (displayText->mString.empty()) {
        *outCol = 0;
        *outLine = 0;
        return;
    }

    const char *const linePtr = displayText->Data() + mLineStarts[line];
    const uint32_t lineLen = static_cast<cIGZWinTextEdit *>(this)->GetLineLength(line);
    *outCol = 0;
    if (lineLen == 0) return;

    uint32_t pos = 0;
    int32_t prevWidth = 0;
    while (pos < lineLen) {
        const uint32_t remaining = displayText->Strlen() - mLineStarts[*outLine] - pos;
        const uint32_t step = RZText::CharLength(linePtr + pos, remaining, encoding);
        *outCol += step;
        const int32_t curWidth = static_cast<int32_t>(mFont->GetWidth(linePtr, *outCol));
        if (targetX < curWidth) {
            if (targetX - prevWidth - 1 < curWidth - targetX) *outCol -= step;
            if (mEditStyle & kStylePassword)
                *outCol = RZText::CharsLength(mText.Data(), *outCol, mEncoding);
            return;
        }
        pos = *outCol;
        prevWidth = curWidth;
    }
    *outCol = lineLen;
}

// 0x94f91b (slot 66)
void cGZWinTextEdit::LineColToPoint(uint32_t line, uint32_t col, int32_t *outX, int32_t *outY)
{
    const uint32_t lineCount = static_cast<uint32_t>(mLineStarts.size());
    if (lineCount == 0) {
        *outX = mGutterX;
        *outY = mGutterY;
    } else {
        if (line >= lineCount) line = lineCount - 1;
        const uint32_t lineStart = mLineStarts[line];
        if (lineStart + col >= mText.Strlen()) col = mText.Strlen() - lineStart;
        const int32_t width = static_cast<int32_t>(mFont->GetWidth(mText.Data() + lineStart, col));
        *outX = mGutterX + width;
        *outY = static_cast<int32_t>(line - static_cast<uint32_t>(mTopLine)) * mLineHeight + mGutterY;
    }
    *outX -= static_cast<int32_t>(GetScrollOffsetX());
}

// 0x94f60e (slot 67)
void cGZWinTextEdit::IndexToLineCol(uint32_t *outLine, uint32_t *outCol, uint32_t index)
{
    const uint32_t lineCount = static_cast<uint32_t>(mLineStarts.size());
    if (lineCount == 0 || mText.mString.empty() || index == 0) {
        *outCol = 0;
        *outLine = 0;
        return;
    }
    const uint32_t lastLine = lineCount - 1;
    uint32_t line = 0;
    while (line < lastLine) {
        if (mLineStarts[line] <= index) {
            if (index < mLineStarts[line + 1]) {
                *outLine = line;
                *outCol = index - mLineStarts[line];
                return;
            }
            ++line;
        }
    }
    if (mText.Data()[index - 1] == '\n') {
        *outLine = line;
        *outCol = 0;
        return;
    }
    *outLine = lastLine;
    *outCol = index - mLineStarts[lastLine];
}

// 0x94f55a (slot 68)
bool cGZWinTextEdit::LineColToIndex(uint32_t line, uint32_t col, uint32_t *outIndex)
{
    const uint32_t lineCount = static_cast<uint32_t>(mLineStarts.size());
    if (lineCount == 0 || mText.mString.empty()) {
        *outIndex = 0;
        return false;
    }
    const uint32_t start = line < lineCount ? mLineStarts[line] : mLineStarts[lineCount - 1];
    const uint32_t index = start + col;
    *outIndex = index;
    if (index <= mText.Strlen()) return true;
    *outIndex = mText.Strlen();
    return false;
}

// 0x94f19f (slot 69)
uint32_t cGZWinTextEdit::GetLineLength(uint32_t line)
{
    const uint32_t len = mText.Strlen();
    if (len == 0) return 0;
    const uint32_t lineCount = static_cast<uint32_t>(mLineStarts.size());
    // ORIGINAL-BUG: 0x94f19f compares line < lineCount - 1 unsigned without guarding lineCount == 0
    // (reachable only if SetTextRaw is called with !mFont, leaving mLineStarts empty).
    if (line < lineCount - 1) return mLineStarts[line + 1] - mLineStarts[line];
    return len - mLineStarts[lineCount - 1];
}

// 0x9516ff (slot 70)
bool cGZWinTextEdit::SetInsertMode(bool insert)
{
    if (insert)
        mEditStyle &= ~kStyleOverwrite;
    else
        mEditStyle |= kStyleOverwrite;
    return true;
}

// 0x94f5de (slot 71)
bool cGZWinTextEdit::GetInsertMode() { return (mEditStyle & kStyleOverwrite) == 0; }

// 0x95171f (slot 72)
bool cGZWinTextEdit::SetInsertIndex(uint32_t index)
{
    if (index > mText.Strlen() || index == 0xffffffffu) index = mText.Strlen();
    mCaretIndex = index;
    static_cast<cIGZWinTextEdit *>(this)->IndexToLineCol(&mCaretLine, &mCaretCol, index);
    Invalidate();
    return true;
}

// 0x95175b (slot 74)
bool cGZWinTextEdit::SetInsertPos(int32_t line, int32_t col)
{
    if (mLineStarts.empty()) {
        mCaretIndex = 0;
        mCaretCol = 0;
        mCaretLine = 0;
        return true;
    }
    uint32_t uLine = static_cast<uint32_t>(line);
    uint32_t uCol = static_cast<uint32_t>(col);
    const uint32_t lineCount = static_cast<uint32_t>(mLineStarts.size());
    if (uLine >= lineCount) uLine = lineCount - 1;
    cIGZWinTextEdit *const face = this;
    const uint32_t lineLen = face->GetLineLength(uLine);
    if (uCol > lineLen) uCol = lineLen;
    mCaretLine = uLine;
    mCaretCol = uCol;
    face->LineColToIndex(uLine, uCol, &mCaretIndex);
    return true;
}

// 0x94f5f7 (slot 75)
bool cGZWinTextEdit::GetInsertPos(int32_t *line, int32_t *col)
{
    *line = static_cast<int32_t>(mCaretLine);
    *col = static_cast<int32_t>(mCaretCol);
    return true;
}

// 0x94fab0 (slot 76)
void cGZWinTextEdit::MoveInsertByChars(int32_t delta)
{
    // Match 0x94fab0 literally: checks == 100 here rather than > 99 as in other helpers.
    if (mEncoding == 8 || mEncoding == 100) {
        if (delta > 0) {
            do {
                const uint32_t step =
                    RZText::CharLength(mText.Data() + mCaretIndex, mText.Strlen() - mCaretIndex, mEncoding);
                mCaretIndex += step;
                --delta;
            } while (delta > 0);
        } else if (delta < 0) {
            for (int32_t steps = -delta; steps != 0; --steps) {
                const uint32_t step = RZText::PrevCharLength(mText.Data() + mCaretIndex, mCaretIndex, mEncoding);
                mCaretIndex -= step;
            }
        }
    } else {
        mCaretIndex = static_cast<uint32_t>(static_cast<int32_t>(mCaretIndex) + delta);
    }
    if (static_cast<int32_t>(mCaretIndex) < 0)
        mCaretIndex = 0;
    else if (mCaretIndex > mText.Strlen())
        mCaretIndex = mText.Strlen();
    static_cast<cIGZWinTextEdit *>(this)->IndexToLineCol(&mCaretLine, &mCaretCol, mCaretIndex);
}

// 0x94fc5f (slot 77)
void cGZWinTextEdit::MoveInsertByWords(int32_t delta)
{
    const uint32_t len = mText.Strlen();
    if (len == 0) return;

    if (delta > 0) {
        const int32_t lastIdx = static_cast<int32_t>(len) - 1;
        for (int32_t moved = 0; moved < delta; ++moved) {
            uint32_t pos = mCaretIndex;
            bool found = false;
            while (static_cast<int32_t>(pos) < lastIdx) {
                const char *const buf = mText.Data();
                if (IsWordBreakChar(buf[pos]) && !IsWordBreakChar(buf[pos + 1])) {
                    mCaretIndex = pos + 1;
                    found = true;
                    break;
                }
                ++pos;
            }
            if (!found) {
                mCaretIndex = len;
                break;
            }
        }
    } else if (delta < 0) {
        for (int32_t moved = 0; moved > delta; --moved) {
            uint32_t pos = mCaretIndex - 1;
            bool found = false;
            while (static_cast<int32_t>(pos) > 0) {
                const char *const buf = mText.Data();
                if (IsWordBreakChar(buf[pos - 1]) && !IsWordBreakChar(buf[pos])) {
                    mCaretIndex = pos;
                    found = true;
                    break;
                }
                --pos;
            }
            if (!found) {
                mCaretIndex = 0;
                break;
            }
        }
    } else {
        return;
    }

    if (static_cast<int32_t>(mCaretIndex) < 0)
        mCaretIndex = 0;
    else if (mCaretIndex > len)
        mCaretIndex = len;
    static_cast<cIGZWinTextEdit *>(this)->IndexToLineCol(&mCaretLine, &mCaretCol, mCaretIndex);
}

// 0x95140d (slot 78)
bool cGZWinTextEdit::SetCaretPeriod(uint32_t period)
{
    mCaretBlinkPeriod = period;
    if (period < kMinCaretPeriodMs)
        mCaretBlinkPeriod = kMinCaretPeriodMs;
    else if (period > kMaxCaretPeriodMs)
        mCaretBlinkPeriod = kMaxCaretPeriodMs;
    if (IsActivated() && (mEditStyle & kStyleCaret) != 0) {
        cIGZWinTextEdit *const face = this;
        face->ClearFlagBits(kStyleCaret);
        face->SetFlagBits(kStyleCaret);
    }
    return true;
}

// 0x94f14e (slot 79)
bool cGZWinTextEdit::GetCaretPeriod(uint32_t *period)
{
    *period = mCaretBlinkPeriod;
    return true;
}

// 0x94fa30 (slot 80)
bool cGZWinTextEdit::GetSelection(uint32_t *outStart, uint32_t *outEnd)
{
    *outStart = mSelStart;
    *outEnd = mSelEnd;
    return true;
}

// 0x95205b (slot 81)
bool cGZWinTextEdit::SetSelection(uint32_t start, uint32_t end)
{
    const uint32_t len = mText.Strlen();
    mSelStart = start > len ? len : start;
    mSelEnd = end > len ? len : end;
    mCaretIndex = mSelEnd;
    static_cast<cIGZWinTextEdit *>(this)->IndexToLineCol(&mCaretLine, &mCaretCol, mCaretIndex);
    Invalidate();
    return true;
}

// 0x95151c (slot 82)
void cGZWinTextEdit::SetFlagBits(uint32_t mask)
{
    if (mask & mEditStyle) return;
    static_cast<cIGZWinTextEdit *>(this)->SetFlags(mEditStyle | mask);
}

// 0x951537 (slot 83)
void cGZWinTextEdit::SetFlags(uint32_t flags)
{
    if (flags == mEditStyle) return;
    const uint32_t diff = mEditStyle ^ flags;
    uint32_t normalized = flags;
    if (normalized & kStylePassword) normalized = (normalized & ~(kStyleWordWrap | kStyleHScroll)) | kStyleSingleLine;
    if (normalized & kStyleSingleLine) normalized &= ~(kStyleWordWrap | kStyleHScroll);
    if (normalized & kStyleWordWrap) normalized &= ~kStyleHScroll;
    mEditStyle = normalized;
    if (!IsActivated()) return;
    if (diff & kCaretStyle) SetCaretBlinking(IsVisible() && (mEditStyle & kCaretStyle) == kCaretStyle);
    if (diff & (kStyleEditable | kStyleWordWrap | kStyleVScroll)) {
        RecalculateMetrics();
        Invalidate();
        if (flags & kStyleEditable) {
            cIGZCursorManager *const cursorMgr = GetCursorManager();
            SetCursor(cursorMgr->GetCursor(kCursorIBeam), false);
        } else {
            SetCursor(nullptr, false);
        }
    }
}

// 0x94d3d7 (slot 84)
void cGZWinTextEdit::ClearFlagBits(uint32_t mask)
{
    if (!(mEditStyle & mask)) return;
    static_cast<cIGZWinTextEdit *>(this)->SetFlags(mEditStyle & ~mask);
}

// 0x9504ec (slot 85)
bool cGZWinTextEdit::IsEditFlagSet(uint32_t mask) { return (mEditStyle & mask) != 0; }

// 0x9517b4 (slot 87)
void cGZWinTextEdit::SetMaxUndo(uint32_t count) { mMaxUndo = count; }

// 0x9525aa (slot 89)
bool cGZWinTextEdit::Undo()
{
    if ((mEditStyle & kStyleUndo) == 0 || mUndoStack.empty()) return false;
    const UndoEntry &top = mUndoStack.back();
    UndoEntry redoEntry;
    if (top.hasDelete) {
        redoEntry.hasInsert = true;
        redoEntry.insertIndex = top.deleteIndex;
        redoEntry.insertLen = top.deletedText.Strlen();
    }
    if (top.hasInsert) {
        redoEntry.hasDelete = true;
        redoEntry.deleteIndex = top.insertIndex;
        redoEntry.deletedText.mString.assign(mText.Data() + top.insertIndex, top.insertLen);
    }
    redoEntry.caret = {mCaretLine, mCaretCol, mCaretIndex, mSelStart, mSelEnd};
    mRedoStack.push_back(redoEntry);

    if (top.hasInsert) mText.mString.erase(top.insertIndex, top.insertLen);
    if (top.hasDelete) mText.mString.insert(top.deleteIndex, top.deletedText.mString);
    mCaretLine = top.caret.line;
    mCaretCol = top.caret.col;
    mCaretIndex = top.caret.index;
    mSelStart = top.caret.selStart;
    mSelEnd = top.caret.selEnd;
    mUndoStack.pop_back();

    RecalculateMetrics();
    EnsureCaretVisible();
    Invalidate();
    if (mEditStyle & kStyleNotifyChange)
        SendWindowMessage(FocusFallback(), kNotifyTextChanged, FaceWord(this), 0, 0);
    return true;
}

// 0x95089f (slot 90)
bool cGZWinTextEdit::Redo()
{
    if ((mEditStyle & kStyleUndo) == 0 || mRedoStack.empty()) return false;
    const UndoEntry &top = mRedoStack.back();
    UndoEntry undoEntry;
    if (top.hasDelete) {
        undoEntry.hasInsert = true;
        undoEntry.insertIndex = top.deleteIndex;
        undoEntry.insertLen = top.deletedText.Strlen();
    }
    if (top.hasInsert) {
        undoEntry.hasDelete = true;
        undoEntry.deleteIndex = top.insertIndex;
        undoEntry.deletedText.mString.assign(mText.Data() + top.insertIndex, top.insertLen);
    }
    undoEntry.caret = {mCaretLine, mCaretCol, mCaretIndex, mSelStart, mSelEnd};
    mUndoStack.push_back(undoEntry);

    if (top.hasInsert) mText.mString.erase(top.insertIndex, top.insertLen);
    if (top.hasDelete) mText.mString.insert(top.deleteIndex, top.deletedText.mString);
    mCaretLine = top.caret.line;
    mCaretCol = top.caret.col;
    mCaretIndex = top.caret.index;
    mSelStart = top.caret.selStart;
    mSelEnd = top.caret.selEnd;
    mRedoStack.pop_back();

    RecalculateMetrics();
    EnsureCaretVisible();
    Invalidate();
    if (mEditStyle & kStyleNotifyChange)
        SendWindowMessage(FocusFallback(), kNotifyTextChanged, FaceWord(this), 0, 0);
    return true;
}

// 0x94fa09 (slot 91)
bool cGZWinTextEdit::GetVScrollImage(cIGZLegacyImage **image, int32_t *rect)
{
    *image = mVScrollImage;
    rect[0] = mVScrollImageRect.left;
    rect[1] = mVScrollImageRect.top;
    rect[2] = mVScrollImageRect.right;
    rect[3] = mVScrollImageRect.bottom;
    return *image != nullptr;
}

// 0x94f9e2 (slot 92)
bool cGZWinTextEdit::GetHScrollImage(cIGZLegacyImage **image, int32_t *rect)
{
    *image = mHScrollImage;
    rect[0] = mHScrollImageRect.left;
    rect[1] = mHScrollImageRect.top;
    rect[2] = mHScrollImageRect.right;
    rect[3] = mHScrollImageRect.bottom;
    return *image != nullptr;
}

// 0x9519bb (slot 93)
bool cGZWinTextEdit::SetVScrollImage(cIGZLegacyImage *image, const int32_t *rect)
{
    AssignRef(mVScrollImage, image);
    mVScrollImageRect = {rect[0], rect[1], rect[2], rect[3]};
    if (image && mVScrollbar) {
        const int32_t *const imgRect =
            IsRectEmpty(mVScrollImageRect) ? image->GetRect() : &mVScrollImageRect.left;
        mVScrollbar->SetImage(imgRect, image, 0);
    }
    return true;
}

// 0x95193f (slot 94)
bool cGZWinTextEdit::SetHScrollImage(cIGZLegacyImage *image, const int32_t *rect)
{
    AssignRef(mHScrollImage, image);
    mHScrollImageRect = {rect[0], rect[1], rect[2], rect[3]};
    if (image && mHScrollbar) {
        const int32_t *const imgRect =
            IsRectEmpty(mHScrollImageRect) ? image->GetRect() : &mHScrollImageRect.left;
        mHScrollbar->SetImage(imgRect, image, 0);
    }
    return true;
}

// 0x951f53 (slot 95)
bool cGZWinTextEdit::SetExternalVScrollbar(cIGZWinScrollbar2 *scrollbar)
{
    if (mSavedExternalVScrollbar) {
        DestroyWindow(As<ifaces::cIGZWin>(mSavedExternalVScrollbar->GetWindow()));
        mSavedExternalVScrollbar.Assign(nullptr);
        mExternalVScrollbar.Assign(nullptr);
    }
    if (!scrollbar) {
        DestroyScrollbars(true, false);
        return true;
    }
    scrollbar->AddRef();
    if (As<ifaces::cIGZWin>(scrollbar->GetWindow())->GetParent() != nullptr) {
        auto *const oldParent = As<ifaces::cIGZWin>(As<ifaces::cIGZWin>(scrollbar->GetWindow())->GetParent());
        oldParent->RemoveChild(As<ifaces::cIGZWin>(scrollbar->GetWindow()));
    }
    if (!InsertChild(As<ifaces::cIGZWin>(scrollbar->GetWindow()))) {
        scrollbar->Release();
        return false;
    }
    mSavedExternalVScrollbar.Assign(scrollbar);
    As<ifaces::cIGZWin>(mSavedExternalVScrollbar->GetWindow())->SetID(0);
    As<ifaces::cIGZWin>(mSavedExternalVScrollbar->GetWindow())->Hide();
    DestroyScrollbars(true, false);
    scrollbar->Release();
    return true;
}

// 0x951837 (slot 96)
bool cGZWinTextEdit::SetExternalHScrollbar(cIGZWinScrollbar2 *scrollbar)
{
    if (mSavedExternalHScrollbar) {
        DestroyWindow(As<ifaces::cIGZWin>(mSavedExternalHScrollbar->GetWindow()));
        mSavedExternalHScrollbar.Assign(nullptr);
        mExternalHScrollbar.Assign(nullptr);
    }
    if (!scrollbar) {
        DestroyScrollbars(false, true);
        return true;
    }
    scrollbar->AddRef();
    if (As<ifaces::cIGZWin>(scrollbar->GetWindow())->GetParent() != nullptr) {
        auto *const oldParent = As<ifaces::cIGZWin>(As<ifaces::cIGZWin>(scrollbar->GetWindow())->GetParent());
        oldParent->RemoveChild(As<ifaces::cIGZWin>(scrollbar->GetWindow()));
    }
    if (!InsertChild(As<ifaces::cIGZWin>(scrollbar->GetWindow()))) {
        scrollbar->Release();
        return false;
    }
    mSavedExternalHScrollbar.Assign(scrollbar);
    As<ifaces::cIGZWin>(mSavedExternalHScrollbar->GetWindow())->SetID(1);
    As<ifaces::cIGZWin>(mSavedExternalHScrollbar->GetWindow())->Hide();
    DestroyScrollbars(false, true);
    scrollbar->Release();
    return true;
}

// 0x950530 (slot 97)
bool cGZWinTextEdit::IsVScrollbarVisible()
{
    if (mVScrollbar) return As<ifaces::cIGZWin>(mVScrollbar->GetWindow())->IsVisible();
    if (mExternalVScrollbar) return As<ifaces::cIGZWin>(mExternalVScrollbar->GetWindow())->IsVisible();
    return false;
}

// 0x9504f9 (slot 98)
bool cGZWinTextEdit::IsHScrollbarVisible()
{
    if (mHScrollbar) return As<ifaces::cIGZWin>(mHScrollbar->GetWindow())->IsVisible();
    if (mExternalHScrollbar) return As<ifaces::cIGZWin>(mExternalHScrollbar->GetWindow())->IsVisible();
    return false;
}

// 0x9520a3 (slot 99)
bool cGZWinTextEdit::SetSound(uint32_t index, uint32_t soundId)
{
    if (index >= kSoundCount) return false;
    mSoundIds[index] = soundId;
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Internal helpers

// 0x952420
bool cGZWinTextEdit::SetCaretBlinking(bool on)
{
    if (on == mCaretTimer.IsActive()) return false;
    if (on)
        mCaretTimer.StartRepeating(mCaretBlinkPeriod / 2, static_cast<cIGZWinTextEdit *>(this));
    else
        mCaretTimer.Stop();
    return true;
}

// 0x952476
void cGZWinTextEdit::StartDragScrollTimer()
{
    if (!mScrollTimer.IsActive()) mScrollTimer.StartRepeating(kDragScrollPeriodMs, nullptr);
}

// 0x952495
void cGZWinTextEdit::StopDragScrollTimer()
{
    if (mScrollTimer.IsActive()) mScrollTimer.Stop();
}

// 0x952581
void cGZWinTextEdit::OnCaretBlink()
{
    if (GetFocus() == Self()) {
        mCaretVisible = !mCaretVisible;
        Invalidate();
    }
}

// 0x950567
void cGZWinTextEdit::ShowCaretIfFocused()
{
    if (GetFocus() == Self() && !mCaretVisible) {
        mCaretVisible = true;
        Invalidate();
    }
}

// 0x950590
void cGZWinTextEdit::StepBackFromNewline()
{
    if (mCaretIndex != 0 && mCaretCol != 0 && mText.Data()[mCaretIndex - 1] == '\n') {
        --mCaretCol;
        --mCaretIndex;
    }
}

// 0x94d427
void cGZWinTextEdit::OnDragScrollTick()
{
    if (!HasCapture()) return;
    const int32_t width = GetWidth();
    const int32_t height = GetHeight();
    int32_t mx = 0;
    int32_t my = 0;
    mWinMgr->GetCursorPosIn(Self(), &mx, &my);
    cIGZWinTextEdit *const face = this;
    if (my < -2) {
        if (face->ScrollUp()) OnMouseMove(mx, static_cast<int32_t>(static_cast<uint32_t>(mLineHeight) >> 1), 0);
    } else if (my >= height + 2) {
        if (face->ScrollDown())
            OnMouseMove(mx, height - static_cast<int32_t>(static_cast<uint32_t>(mLineHeight) >> 1), 0);
    } else if (mx < -2) {
        if (ScrollLeft()) OnMouseMove(0, my, 0);
    } else if (mx >= width + 2) {
        if (ScrollRight()) OnMouseMove(GetWidth(), my, 0);
    }
    EnsureCaretVisible();
}

// 0x94cdd9
void cGZWinTextEdit::EnsureFirstLineStart()
{
    if (mLineStarts.empty()) mLineStarts.push_back(0);
}

// 0x94d16a
void cGZWinTextEdit::SetLineStart(uint32_t lineLen, uint32_t nextLineCount)
{
    if (mLineStarts.size() < nextLineCount) {
        const uint32_t nextStart = mLineStarts[nextLineCount - 2] + lineLen;
        mLineStarts.resize(nextLineCount, nextStart);
    } else if (nextLineCount < 2) {
        mLineStarts[0] = 0;
    } else {
        mLineStarts[nextLineCount - 1] = mLineStarts[nextLineCount - 2] + lineLen;
    }
}

// 0x94d1b5
void cGZWinTextEdit::ReflowLines(uint32_t startLine)
{
    if (!mFont) return;
    const uint32_t len = mText.Strlen();
    // ORIGINAL-BUG: 0x94d1b5 allows startLine <= size + 1 before indexing mLineStarts[fromLine];
    // internal callers only pass 0 or valid line - 1 (which wraps to 0xffffffff -> 0 on line 0).
    const uint32_t fromLine = startLine <= mLineStarts.size() + 1 ? startLine : 0u;
    if (len == 0) {
        mLineStarts.clear();
        mCaretIndex = 0;
        mCaretCol = 0;
        mCaretLine = 0;
        return;
    }

    const char *const textBegin = mText.Data();
    const char *const textEnd = textBegin + len;
    const char *cur = nullptr;
    if (fromLine == 0) {
        if (mLineStarts.empty()) EnsureFirstLineStart();
        cur = textBegin;
    } else {
        cur = textBegin + mLineStarts[fromLine];
    }

    uint32_t count = fromLine + 1;
    while (cur < textEnd) {
        uint32_t lineLen = 0;
        if (mClientWidth == 0 || (mEditStyle & kStyleSingleLine) != 0) {
            lineLen = static_cast<uint32_t>(textEnd - cur);
        } else if ((mEditStyle & kStyleWordWrap) == 0) {
            const char *p = cur;
            while (p < textEnd && *p != '\n') ++p;
            if (p < textEnd && *p == '\n') ++p;
            lineLen = static_cast<uint32_t>(p - cur);
        } else {
            lineLen = mFont->BreakLine(cur, static_cast<uint32_t>(textEnd - cur),
                                       static_cast<uint32_t>(mClientWidth), nullptr, 2);
        }
        cur += lineLen;
        if (cur >= textEnd && cur[-1] != '\n') break;
        ++count;
        SetLineStart(lineLen, count);
    }
    if (count != mLineStarts.size()) mLineStarts.resize(count);
}

// 0x94d306
int32_t cGZWinTextEdit::ComputeClientHeight()
{
    int32_t sbSize = 0;
    if (cIGZWinScrollbar *const h = mHScrollbar)
        sbSize = As<ifaces::cIGZWin>(h->GetWindow())->GetWidth();
    else if (cIGZWinScrollbar2 *const eh = mExternalHScrollbar.Get())
        sbSize = As<ifaces::cIGZWin>(eh->GetWindow())->GetWidth();
    const uint32_t height = static_cast<uint32_t>(GetHeight());
    const uint32_t trim = static_cast<uint32_t>(mGutterY * 2 + sbSize);
    return height < trim ? 0 : static_cast<int32_t>(height - trim);
}

// 0x94d357
int32_t cGZWinTextEdit::ComputeClientWidth()
{
    int32_t sbSize = 0;
    if (cIGZWinScrollbar *const v = mVScrollbar)
        sbSize = As<ifaces::cIGZWin>(v->GetWindow())->GetWidth();
    else if (cIGZWinScrollbar2 *const ev = mExternalVScrollbar.Get())
        sbSize = As<ifaces::cIGZWin>(ev->GetWindow())->GetWidth();
    const uint32_t width = static_cast<uint32_t>(GetWidth());
    const uint32_t trim = static_cast<uint32_t>(mGutterX * 2 + sbSize);
    return width < trim ? 0 : static_cast<int32_t>(width - trim);
}

// 0x94d6ed
void cGZWinTextEdit::ClampCaretAndSelection()
{
    const uint32_t len = mText.Strlen();
    if (len == 0) {
        mSelStart = 0;
        mCaretIndex = 0;
        mCaretCol = 0;
        mCaretLine = 0;
        mSelEnd = 0;
        return;
    }
    if (mCaretIndex > len) mCaretIndex = len;
    static_cast<cIGZWinTextEdit *>(this)->IndexToLineCol(&mCaretLine, &mCaretCol, mCaretIndex);
    if (mSelEnd > len) mSelEnd = len;
}

// 0x9507d2
void cGZWinTextEdit::RecalculateMetrics()
{
    if (!IsActivated()) return;
    mLineHeight = mFont ? mFont->GetLineSpacing() : 16;
    mClientHeight = ComputeClientHeight();
    mVisibleLines = static_cast<int32_t>(static_cast<uint32_t>(mClientHeight) / static_cast<uint32_t>(mLineHeight));
    if (mVisibleLines == 0 && mClientHeight > 0) mVisibleLines = 1;
    mClientWidth = ComputeClientWidth();
    ReflowLines(0);
    UpdateScrollbars(true);
    ClampCaretAndSelection();
    if (mLineStarts.empty()) {
        mTopLine = 0;
    } else if (static_cast<uint32_t>(mTopLine) >= mLineStarts.size()) {
        mTopLine = static_cast<int32_t>(mLineStarts.size()) - 1;
    }
    if (sRecalcDepth < 1) {
        ++sRecalcDepth;
        UpdateScrollbarVisibility();
        --sRecalcDepth;
    }
}

// 0x9505ce
void cGZWinTextEdit::EnsureCaretVisible()
{
    bool changed = false;
    if (mCaretLine < static_cast<uint32_t>(mTopLine)) {
        mTopLine = static_cast<int32_t>(mCaretLine);
        changed = true;
    } else if (mCaretLine >= static_cast<uint32_t>(mTopLine + mVisibleLines)) {
        mTopLine = static_cast<int32_t>(mCaretLine) - mVisibleLines + 1;
        changed = true;
    }

    const bool hasHScroll = mHScrollbar != nullptr || mExternalHScrollbar.Get() != nullptr;
    if (hasHScroll || (mEditStyle & (kStyleSingleLine | kStyleWordWrap)) != kStyleWordWrap) {
        if (mEditStyle & kStyleSingleLine) {
            if (mFirstVisibleChar < mCaretCol) {
                const int32_t caretPx = static_cast<int32_t>(mFont->GetWidth(mText.Data(), mCaretCol));
                int32_t scrollPx = static_cast<int32_t>(GetScrollOffsetX());
                if (mClientWidth < caretPx - scrollPx) {
                    do {
                        if (mFirstVisibleChar >= mText.Strlen()) break;
                        const uint32_t step = RZText::CharLength(mText.Data() + mFirstVisibleChar,
                                                                 mText.Strlen() - mFirstVisibleChar, mEncoding);
                        mFirstVisibleChar += step;
                        scrollPx = static_cast<int32_t>(GetScrollOffsetX());
                    } while ((mClientWidth * 3) / 4 <= caretPx - scrollPx);
                }
            } else {
                const uint32_t totalWidth = mFont->GetWidth(mText.Data(), mText.Strlen());
                uint32_t nextFirst = 0;
                if (static_cast<uint32_t>(mClientWidth) <= totalWidth && static_cast<int32_t>(mCaretCol) - 1 > 0)
                    nextFirst = mCaretCol - 1;
                mFirstVisibleChar = nextFirst;
            }
            UpdateScrollbars(false);
            return;
        }
        if (hasHScroll || (mEditStyle & kStyleWordWrap) == 0) {
            const int32_t caretPx =
                static_cast<int32_t>(mFont->GetWidth(mText.Data() + mLineStarts[mCaretLine], mCaretCol));
            const int32_t rel = caretPx - static_cast<int32_t>(GetScrollOffsetX());
            if (rel < 0 || rel >= mClientWidth) {
                int32_t base = mScrollX;
                if (rel >= 0) base -= mClientWidth;
                mScrollX = base + rel;
                UpdateScrollbars(false);
                return;
            }
        }
    }
    if (changed) UpdateScrollbars(false);
}

// 0x9526fa
void cGZWinTextEdit::RefreshVisibilityAndScrollbars()
{
    if (IsActivated()) {
        EnsureCaretVisible();
        UpdateScrollbarVisibility();
    }
    Invalidate();
}

// 0x9524b1
bool cGZWinTextEdit::UpdateScrollbarVisibility()
{
    if (mEditStyle & kStyleVScroll) {
        if (static_cast<uint32_t>(mVisibleLines) < mLineStarts.size() && mClientWidth != 0 && mClientHeight != 0) {
            if (!mVScrollbar && !mExternalVScrollbar) CreateScrollbars(true, false);
        } else if (mVScrollbar || mExternalVScrollbar) {
            DestroyScrollbars(true, false);
        }
    }
    if ((mEditStyle & kStyleHScroll) != 0 && (mEditStyle & kStyleWordWrap) == 0) {
        const int32_t maxW = static_cast<int32_t>(MeasureMaxLineWidth(true));
        if (mClientWidth < maxW && mClientWidth != 0 && mClientHeight != 0) {
            if (!mHScrollbar && !mExternalHScrollbar) CreateScrollbars(false, true);
        } else if (mHScrollbar || mExternalHScrollbar) {
            DestroyScrollbars(false, true);
        }
    }
    return true;
}

// 0x94cdf9
bool cGZWinTextEdit::CreateScrollbars(bool vertical, bool horizontal)
{
    bool changed = false;
    if (vertical && (mEditStyle & kStyleVScroll) != 0) {
        if (!mSavedExternalVScrollbar) {
            if (!mVScrollbar) {
                changed = true;
                if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB()))
                    mVScrollbar = static_cast<cIGZWinScrollbar *>(ctrlMgr->CreateScrollbar(0, 2, 0, 100, 0));
                if (!mVScrollbar) {
                    static_cast<cIGZWinTextEdit *>(this)->ClearFlagBits(kStyleVScroll);
                } else {
                    if (mVScrollImage) {
                        const int32_t *const rect =
                            IsRectEmpty(mVScrollImageRect) ? mVScrollImage->GetRect() : &mVScrollImageRect.left;
                        mVScrollbar->SetImage(rect, mVScrollImage, 0);
                    }
                    InsertChild(As<ifaces::cIGZWin>(mVScrollbar->GetWindow()));
                }
            }
        } else if (!mExternalVScrollbar) {
            changed = true;
            mExternalVScrollbar.Assign(mSavedExternalVScrollbar.Get());
            As<ifaces::cIGZWin>(mExternalVScrollbar->GetWindow())->SetVisible(1);
        }
    }

    if (horizontal && (mEditStyle & kStyleHScroll) != 0) {
        if (!mSavedExternalHScrollbar) {
            if (!mHScrollbar) {
                changed = true;
                if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB()))
                    mHScrollbar = static_cast<cIGZWinScrollbar *>(ctrlMgr->CreateScrollbar(1, 1, 0, 100, 0));
                if (!mHScrollbar) {
                    static_cast<cIGZWinTextEdit *>(this)->ClearFlagBits(kStyleHScroll);
                } else {
                    if (mHScrollImage) {
                        const int32_t *const rect =
                            IsRectEmpty(mHScrollImageRect) ? mHScrollImage->GetRect() : &mHScrollImageRect.left;
                        mHScrollbar->SetImage(rect, mHScrollImage, 0);
                    }
                    InsertChild(As<ifaces::cIGZWin>(mHScrollbar->GetWindow()));
                }
            }
        } else if (!mExternalHScrollbar) {
            changed = true;
            mExternalHScrollbar.Assign(mSavedExternalHScrollbar.Get());
            As<ifaces::cIGZWin>(mExternalHScrollbar->GetWindow())->SetVisible(1);
        }
    }

    if (changed) {
        RecalculateMetrics();
        LayoutScrollbars();
        UpdateScrollbars(true);
    }
    return true;
}

// 0x950c37
void cGZWinTextEdit::DestroyScrollbars(bool vertical, bool horizontal)
{
    bool changed = false;
    if (vertical) {
        if (mVScrollbar) {
            changed = true;
            DestroyWindow(As<ifaces::cIGZWin>(mVScrollbar->GetWindow()));
            mVScrollbar->Release();
            mVScrollbar = nullptr;
        }
        if (mExternalVScrollbar) {
            changed = true;
            As<ifaces::cIGZWin>(mExternalVScrollbar->GetWindow())->Hide();
            mExternalVScrollbar.Assign(nullptr);
        }
    }
    if (horizontal) {
        if (mHScrollbar) {
            changed = true;
            DestroyWindow(As<ifaces::cIGZWin>(mHScrollbar->GetWindow()));
            mHScrollbar->Release();
            mHScrollbar = nullptr;
        }
        if (mExternalHScrollbar) {
            changed = true;
            As<ifaces::cIGZWin>(mExternalHScrollbar->GetWindow())->Hide();
            mExternalHScrollbar.Assign(nullptr);
        }
    }
    if (changed) RecalculateMetrics();
}

// 0x951a37: along the right and bottom edges, each bar giving way to the other in the corner.
void cGZWinTextEdit::LayoutScrollbars()
{
    // The bars are the edit's own (cIGZWinScrollbar) or the ones it was given (cIGZWinScrollbar2).
    auto windowOf = [](auto &bar) { return As<ifaces::cIGZWin>(bar->GetWindow()); };
    auto placeBoth = [&](auto &vertical, auto &horizontal) {
        auto *const vWin = windowOf(vertical);
        auto *const hWin = windowOf(horizontal);
        auto *const hTarget = windowOf(horizontal);
        const int32_t vw = vWin->GetWidth();
        const int32_t hh = hWin->GetHeight();
        const int32_t selfH = GetHeight();
        const int32_t selfW = GetWidth();
        hTarget->SetArea(0, GetHeight() - hh, selfW - vw, selfH);
        auto *const hWin2 = windowOf(horizontal);
        auto *const vWin2 = windowOf(vertical);
        auto *const vTarget = windowOf(vertical);
        const int32_t hh2 = hWin2->GetHeight();
        const int32_t vw2 = vWin2->GetWidth();
        const int32_t selfH2 = GetHeight();
        const int32_t selfW2 = GetWidth();
        vTarget->SetArea(GetWidth() + 1 - vw2, 0, selfW2, selfH2 - hh2);
    };
    auto placeVertical = [&](auto &bar) {
        auto *const vWin = windowOf(bar);
        auto *const vTarget = windowOf(bar);
        const int32_t vw = vWin->GetWidth();
        const int32_t selfH = GetHeight();
        const int32_t selfW = GetWidth();
        vTarget->SetArea(GetWidth() + 1 - vw, 0, selfW, selfH);
    };
    auto placeHorizontal = [&](auto &bar) {
        auto *const hWin = windowOf(bar);
        auto *const hTarget = windowOf(bar);
        const int32_t hh = hWin->GetHeight();
        const int32_t selfH = GetHeight();
        const int32_t selfW = GetWidth();
        hTarget->SetArea(0, GetHeight() - hh, selfW, selfH);
    };

    // ORIGINAL-BUG: 0x951a37 lays out two bars only when both are its own or both were given. With one of each, only the
    // vertical bar is placed (over the full height); the horizontal one stays where it was.
    if (mVScrollbar && mHScrollbar) placeBoth(mVScrollbar, mHScrollbar);
    else if (mExternalVScrollbar && mExternalHScrollbar) placeBoth(mExternalVScrollbar, mExternalHScrollbar);
    else if (mVScrollbar) placeVertical(mVScrollbar);
    else if (mExternalVScrollbar) placeVertical(mExternalVScrollbar);
    else if (mHScrollbar) placeHorizontal(mHScrollbar);
    else if (mExternalHScrollbar) placeHorizontal(mExternalHScrollbar);
}

// 0x951d68
void cGZWinTextEdit::UpdateScrollbars(bool updateRanges)
{
    cIGZWinTextEdit *const face = this;
    if (mVScrollbar) {
        if (updateRanges && mVisibleLines != 0) {
            const int32_t maxVal = static_cast<int32_t>(face->GetLineCount()) - mVisibleLines;
            const int32_t clamped = maxVal >= 0 ? maxVal : 0;
            mVScrollbar->SetRange(0, clamped);
            const uint32_t pages = face->GetLineCount() / static_cast<uint32_t>(mVisibleLines) + 1;
            mVScrollbar->SetLinePageCount(clamped, static_cast<int32_t>(pages));
        }
        mVScrollbar->SetValue(mTopLine);
    }
    if (mExternalVScrollbar) {
        if (updateRanges && mVisibleLines != 0) {
            (void)face->GetLineCount();
            mExternalVScrollbar->SetMinValue(0, false);
            mExternalVScrollbar->SetMaxValue(static_cast<int32_t>(face->GetLineCount()), false);
            mExternalVScrollbar->SetVisibleRange(mVisibleLines, false);
            mExternalVScrollbar->SetPageOverlap(1);
        }
        mExternalVScrollbar->SetValue(mTopLine, false);
    }
    if (mHScrollbar) {
        if (updateRanges && mVisibleLines != 0) {
            const int32_t maxW = static_cast<int32_t>(MeasureMaxLineWidth(true));
            const int32_t maxVal = maxW - mClientWidth;
            const int32_t clamped = maxVal >= 0 ? maxVal : 0;
            mHScrollbar->SetRange(0, clamped);
            // ORIGINAL-BUG: 0x951d68 guards maxW / mClientWidth with mVisibleLines != 0 instead of mClientWidth != 0.
            mHScrollbar->SetLinePageCount(clamped, maxW / mClientWidth + 1);
        }
        mHScrollbar->SetValue(mScrollX);
    }
    if (mExternalHScrollbar) {
        if (updateRanges && mVisibleLines != 0) {
            const int32_t maxW = static_cast<int32_t>(MeasureMaxLineWidth(true));
            mExternalHScrollbar->SetMinValue(0, false);
            mExternalHScrollbar->SetMaxValue(maxW, false);
            mExternalHScrollbar->SetVisibleRange(mClientWidth, false);
            mExternalHScrollbar->SetPageOverlap(1);
        }
        mExternalHScrollbar->SetValue(mScrollX, false);
    }
}

// 0x94f87f
uint32_t cGZWinTextEdit::MeasureMaxLineWidth(bool allLines)
{
    uint32_t maxWidth = 0;
    uint32_t start = allLines ? 0u : static_cast<uint32_t>(mTopLine);
    const uint32_t end =
        allLines ? static_cast<uint32_t>(mLineStarts.size()) : static_cast<uint32_t>(mTopLine + mVisibleLines);
    cIGZWinTextEdit *const face = this;
    for (; start < end; ++start) {
        const uint32_t lineLen = face->GetLineLength(start);
        const uint32_t w = mFont->GetWidth(mText.Data() + mLineStarts[start], lineLen);
        if (w > maxWidth) maxWidth = w;
    }
    return maxWidth;
}

// 0x94f51f
uint32_t cGZWinTextEdit::GetScrollOffsetX()
{
    if (mEditStyle & kStyleSingleLine) return mFont->GetWidth(mText.Data(), mFirstVisibleChar);
    return static_cast<uint32_t>(mScrollX);
}

// 0x94f3b5
void cGZWinTextEdit::GetVisibleLineSpan(uint32_t line, uint32_t scrollOffsetX, uint32_t *outStart, uint32_t *outEnd,
                                        int32_t *outDrawOffsetX)
{
    const uint32_t lineLen = static_cast<cIGZWinTextEdit *>(this)->GetLineLength(line);
    const uint32_t lineStart = mLineStarts[line];
    const char *const linePtr = mText.Data() + lineStart;

    uint32_t prevWidth = 0;
    uint32_t curWidth = 0;
    uint32_t offset = 0;
    uint32_t step = 0;
    if (scrollOffsetX > 0) {
        step = RZText::CharLength(linePtr, lineLen, mEncoding);
        offset = step;
        while (offset <= lineLen) {
            prevWidth = curWidth;
            curWidth = mFont->GetWidth(linePtr, offset);
            if (curWidth > scrollOffsetX || offset >= lineLen) break;
            step = RZText::CharLength(linePtr + offset, lineLen - offset, mEncoding);
            if (step == 0) break;
            offset += step;
        }
    }

    *outStart = lineStart + offset - step;
    const int32_t drawOff = static_cast<int32_t>(prevWidth - scrollOffsetX);
    *outDrawOffsetX = drawOff;

    uint32_t endIdx = *outStart;
    if (endIdx < lineStart + lineLen) {
        const uint32_t visStart = endIdx - lineStart;
        const uint32_t maxWidth = static_cast<uint32_t>(mClientWidth - drawOff);
        uint32_t visEnd = visStart + RZText::CharLength(linePtr + visStart, lineLen - visStart, mEncoding);
        while (visEnd < lineLen) {
            const uint32_t w = mFont->GetWidth(linePtr + visStart, visEnd - visStart);
            if (w >= maxWidth) break;
            visEnd += RZText::CharLength(linePtr + visEnd, lineLen - visEnd, mEncoding);
        }
        endIdx = lineStart + visEnd;
    }
    *outEnd = endIdx;
}

// 0x9509ef
int32_t cGZWinTextEdit::FilterControlCharsString(cRZString *text)
{
    uint32_t len = text->Strlen();
    const int32_t removed = FilterControlChars(text->mString.data(), &len);
    if (len != text->mString.size()) text->mString.resize(len, '\0');
    return removed;
}

// 0x950a32
int32_t cGZWinTextEdit::FilterControlChars(char *buf, uint32_t *ioLen)
{
    int32_t removed = 0;
    if ((mEditStyle & kStyleSingleLine) == 0) return 0;
    const uint32_t len = *ioLen;
    cRZString kept;
    if (len != 0) {
        uint32_t pos = 0;
        do {
            const uint32_t step = RZText::CharLength(buf + pos, len - pos, mEncoding);
            if (static_cast<uint8_t>(buf[pos]) < 0x20u)
                removed += static_cast<int32_t>(step);
            else
                kept.mString.append(buf + pos, step);
            pos += step;
        } while (pos < len);
        if (removed != 0) {
            const uint32_t keptLen = kept.Strlen();
            if (keptLen != 0) std::memcpy(buf, kept.Data(), keptLen);
            if (keptLen < *ioLen) std::memset(buf + keptLen, 0, *ioLen - keptLen);
            *ioLen = keptLen;
        }
    }
    return removed;
}

// 0x94d604
int32_t cGZWinTextEdit::FilterThaiSequence(cRZString *inserted, cRZString *existing, uint32_t insertPos)
{
    int32_t removed = 0;
    uint32_t prevLen = insertPos;
    uint32_t prevCh = PrevUtf16Char(existing->Data() + insertPos, &prevLen, mEncoding);
    uint32_t pos = 0;
    while (pos < inserted->Strlen()) {
        uint32_t step = inserted->Strlen() - pos;
        const uint16_t ch = NextUtf16Char(reinterpret_cast<const uint8_t *>(inserted->Data()) + pos, &step, mEncoding);
        if (step == 0) {
            const uint32_t rem = inserted->Strlen() - pos;
            removed += static_cast<int32_t>(rem);
            inserted->mString.erase(pos, rem);
        } else if (ThaiInputRule(ch, prevCh, 0) == 0) {
            removed += static_cast<int32_t>(step);
            inserted->mString.erase(pos, step);
        } else {
            pos += step;
            prevCh = ch;
        }
    }
    return removed;
}

// 0x95030e
bool cGZWinTextEdit::InsertTypedString(const cRZString *text)
{
    if ((mEditStyle & kStyleSingleLine) != 0 && text->Data()[0] == '\n') {
        mSelEnd = mCaretIndex;
        mSelStart = mCaretIndex;
        Invalidate();
        return true;
    }

    cRZString deleted;
    const CaretState before{mCaretLine, mCaretCol, mCaretIndex, mSelStart, mSelEnd};
    uint32_t insertAt = mCaretIndex;
    cIGZWinTextEdit *const face = this;

    if (mSelStart != mSelEnd) {
        const uint32_t lo = mSelStart < mSelEnd ? mSelStart : mSelEnd;
        const uint32_t hi = mSelStart < mSelEnd ? mSelEnd : mSelStart;
        face->DeleteRange(lo, hi - lo, &deleted);
        face->SetInsertIndex(lo);
        insertAt = mCaretIndex;
        mSelEnd = insertAt;
        mSelStart = insertAt;
    }

    if ((mEditStyle & kStyleOverwrite) != 0 && deleted.mString.empty() && insertAt < mText.Strlen()) {
        face->DeleteCharAt(insertAt, false, &deleted);
        insertAt = mCaretIndex;
    }

    const uint32_t inserted = face->InsertText(text->Data(), text->Strlen(), insertAt);
    if (inserted == 0) {
        PlaySound(kSoundEdit);
    } else {
        RecordUndoInsert(&before, insertAt, mText.Data() + mCaretIndex, inserted, deleted.Data(), deleted.Strlen());
    }

    mTargetCaretX = -1;
    mSelEnd = mCaretIndex;
    mSelStart = mCaretIndex;
    EnsureCaretVisible();
    if (mEditStyle & kStyleNotifyChange)
        SendWindowMessage(FocusFallback(), kNotifyTextChanged, FaceWord(face), 0, 0);
    return true;
}

// 0x94d004 (inserted parameter is unused in original)
bool cGZWinTextEdit::RecordUndoInsert(const CaretState *caret, uint32_t pos, const char * /*inserted*/,
                                      uint32_t insertLen, const char *deleted, uint32_t deleteLen)
{
    if ((mEditStyle & kStyleUndo) == 0) return false;
    const uint32_t count = static_cast<uint32_t>(mUndoStack.size());
    if (count >= mMaxUndo) mUndoStack.erase(mUndoStack.begin(), mUndoStack.begin() + (count >> 2));

    UndoEntry entry;
    entry.hasInsert = true;
    entry.insertIndex = pos;
    entry.insertLen = insertLen;
    if (deleted && deleteLen != 0) {
        entry.hasDelete = true;
        entry.deleteIndex = pos;
        entry.deletedText.mString.assign(deleted, deleteLen);
    }
    entry.caret = *caret;
    mUndoStack.push_back(entry);
    mRedoStack.clear();
    return true;
}

// 0x94d0e7
bool cGZWinTextEdit::RecordUndoDelete(const CaretState *caret, uint32_t pos, const char *deleted, uint32_t deleteLen)
{
    if ((mEditStyle & kStyleUndo) == 0) return false;
    UndoEntry entry;
    entry.hasDelete = true;
    entry.deleteIndex = pos;
    entry.deletedText.mString.assign(deleted, deleteLen);
    entry.caret = *caret;
    mUndoStack.push_back(entry);
    mRedoStack.clear();
    return true;
}

// 0x95122e
bool cGZWinTextEdit::SelectWordAtCaret()
{
    const uint32_t len = mText.Strlen();
    if (len == 0) return false;
    const char *const buf = mText.Data();
    if (IsWordBreakChar(buf[mCaretIndex])) {
        if (mCaretIndex == 0 || IsWordBreakChar(buf[mCaretIndex - 1])) {
            EnsureCaretVisible();
            return true;
        }
        --mCaretIndex;
        mSelEnd = mCaretIndex;
        mSelStart = mCaretIndex;
    }
    while (mSelStart != 0 && !IsWordBreakChar(buf[mSelStart - 1])) --mSelStart;
    while (mSelEnd < len && !IsWordBreakChar(buf[mSelEnd])) {
        ++mSelEnd;
        mCaretIndex = mSelEnd;
    }
    ClampCaretAndSelection();
    EnsureCaretVisible();
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Hook adapters

cGZWinTextEdit *__fastcall cGZWinTextEditAdapters::Construct(void *memory, void *, uint32_t flags)
{
    return ::new (memory) cGZWinTextEdit(flags);
}

void __fastcall cGZWinTextEditAdapters::Destruct(cGZWinTextEdit *self, void *) { self->cGZWinTextEdit::~cGZWinTextEdit(); }

bool __fastcall cGZWinTextEditAdapters::QueryInterface(cGZWinTextEdit *self, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::QueryInterface(riid, ppv);
}

uint32_t __fastcall cGZWinTextEditAdapters::SetFlag(cGZWinTextEdit *self, void *, uint32_t mask, uint32_t value)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::SetFlag(mask, value);
}

bool __fastcall cGZWinTextEditAdapters::SetBackgroundColorValue(cGZWinTextEdit *self, void *, uint32_t color)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::SetBackgroundColorValue(color);
}

bool __fastcall cGZWinTextEditAdapters::SetCaretBlinking(cGZWinTextEdit *self, void *, uint8_t on)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::SetCaretBlinking(on != 0);
}

void __fastcall cGZWinTextEditAdapters::RecalculateMetrics(cGZWinTextEdit *self, void *)
{
    [[msvc::forceinline_calls]] self->cGZWinTextEdit::RecalculateMetrics();
}

bool __fastcall cGZWinTextEditAdapters::Activate(cGZWinTextEdit *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::Activate();
}

bool __fastcall cGZWinTextEditAdapters::Teardown(cGZWinTextEdit *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::Teardown();
}

void __fastcall cGZWinTextEditAdapters::SetArea(cGZWinTextEdit *self, void *, int32_t l, int32_t t, int32_t r, int32_t b)
{
    [[msvc::forceinline_calls]] self->cGZWinTextEdit::SetArea(l, t, r, b);
}

void __fastcall cGZWinTextEditAdapters::SetVisible(cGZWinTextEdit *self, void *, uint32_t visible)
{
    [[msvc::forceinline_calls]] self->cGZWinTextEdit::SetVisible(visible);
}

bool __fastcall cGZWinTextEditAdapters::SetCaption(cGZWinTextEdit *self, void *, const cIGZString *text)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::SetCaption(text);
}

bool __fastcall cGZWinTextEditAdapters::Draw(cGZWinTextEdit *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::Draw();
}

void __fastcall cGZWinTextEditAdapters::SetNativeBackgroundColor(cGZWinTextEdit *self, void *, uint32_t native)
{
    [[msvc::forceinline_calls]] self->cGZWinTextEdit::SetNativeBackgroundColor(native);
}

bool __fastcall cGZWinTextEditAdapters::OnKeyChar(cGZWinTextEdit *self, void *, uint8_t ch)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::OnKeyChar(ch);
}

bool __fastcall cGZWinTextEditAdapters::OnKeyDown(cGZWinTextEdit *self, void *, uint32_t key, uint32_t modifiers)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::OnKeyDown(key, modifiers);
}

bool __fastcall cGZWinTextEditAdapters::OnKeyUp(cGZWinTextEdit *self, void *, uint32_t key, uint32_t modifiers)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::OnKeyUp(key, modifiers);
}

bool __fastcall cGZWinTextEditAdapters::OnFocusGained(cGZWinTextEdit *self, void *, ifaces::cIGZWin *previous)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::OnFocusGained(previous);
}

bool __fastcall cGZWinTextEditAdapters::OnFocusLost(cGZWinTextEdit *self, void *, ifaces::cIGZWin *next)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::OnFocusLost(next);
}

bool __fastcall cGZWinTextEditAdapters::OnMouseDown(cGZWinTextEdit *self, void *, int32_t x, int32_t y, uint32_t keys)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::OnMouseDown(x, y, keys);
}

bool __fastcall cGZWinTextEditAdapters::OnMouseDownR(cGZWinTextEdit *self, void *, int32_t x, int32_t y, uint32_t keys)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::OnMouseDownR(x, y, keys);
}

bool __fastcall cGZWinTextEditAdapters::OnMouseUp(cGZWinTextEdit *self, void *, int32_t x, int32_t y, uint32_t keys)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::OnMouseUp(x, y, keys);
}

bool __fastcall cGZWinTextEditAdapters::OnMouseMove(cGZWinTextEdit *self, void *, int32_t x, int32_t y, uint32_t keys)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::OnMouseMove(x, y, keys);
}

bool __fastcall cGZWinTextEditAdapters::OnMouseWheel(cGZWinTextEdit *self, void *, int32_t x, int32_t y, uint32_t keys,
                                                     int32_t delta)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::OnMouseWheel(x, y, keys, delta);
}

void __fastcall cGZWinTextEditAdapters::ResetDefaults(cGZWinTextEdit *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cGZWinTextEdit::ResetDefaults(flags);
}

bool __fastcall cGZWinTextEditAdapters::ScrollLeft(cGZWinTextEdit *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::ScrollLeft();
}

bool __fastcall cGZWinTextEditAdapters::ScrollRight(cGZWinTextEdit *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::ScrollRight();
}

void __fastcall cGZWinTextEditAdapters::MoveCaretByUnits(cGZWinTextEdit *self, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] self->cGZWinTextEdit::MoveCaretByUnits(delta);
}

bool __fastcall cGZWinTextEditAdapters::PlaySound(cGZWinTextEdit *self, void *, uint32_t soundIndex)
{
    [[msvc::forceinline_calls]] return self->cGZWinTextEdit::PlaySound(soundIndex);
}

void __fastcall cGZWinTextEditAdapters::GetClientRect(cIGZWinTextEdit *face, void *, cGZRect *out)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetClientRect(out);
}

void __fastcall cGZWinTextEditAdapters::SetFontObject(cIGZWinTextEdit *face, void *, cIGZUnknown *font)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetFontObject(font);
}

bool __fastcall cGZWinTextEditAdapters::SetFont(cIGZWinTextEdit *face, void *, uint32_t font)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetFont(font);
}

bool __fastcall cGZWinTextEditAdapters::GetFont(cIGZWinTextEdit *face, void *, uint32_t *font)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetFont(font);
}

bool __fastcall cGZWinTextEditAdapters::SetColor(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t color)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetColor(index, color);
}

bool __fastcall cGZWinTextEditAdapters::SetDefaultTextColor(cIGZWinTextEdit *face, void *, uint32_t color)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetDefaultTextColor(color);
}

bool __fastcall cGZWinTextEditAdapters::GetColor(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t *native)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetColor(index, native);
}

bool __fastcall cGZWinTextEditAdapters::SetColorRGB(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t rgb)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetColorRGB(index, rgb);
}

bool __fastcall cGZWinTextEditAdapters::GetColorRGB(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t *rgb)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetColorRGB(index, rgb);
}

bool __fastcall cGZWinTextEditAdapters::ResetColor(cIGZWinTextEdit *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::ResetColor(index);
}

bool __fastcall cGZWinTextEditAdapters::GetCaretColor(cIGZWinTextEdit *face, void *, uint32_t *native)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetCaretColor(native);
}

uint32_t __fastcall cGZWinTextEditAdapters::GetHighlightColor(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetHighlightColor();
}

void __fastcall cGZWinTextEditAdapters::SetHighlightColor(cIGZWinTextEdit *face, void *, uint32_t color)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetHighlightColor(color);
}

void __fastcall cGZWinTextEditAdapters::GetBackgroundImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage **outImage,
                                                           bool *outNineSlice)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetBackgroundImage(outImage,
                                                                                                        outNineSlice);
}

void __fastcall cGZWinTextEditAdapters::SetBackgroundImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage *image,
                                                           uint8_t nineSlice)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetBackgroundImage(image,
                                                                                                        nineSlice != 0);
}

bool __fastcall cGZWinTextEditAdapters::ScrollUp(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::ScrollUp();
}

bool __fastcall cGZWinTextEditAdapters::ScrollDown(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::ScrollDown();
}

bool __fastcall cGZWinTextEditAdapters::ScrollToTop(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::ScrollToTop();
}

bool __fastcall cGZWinTextEditAdapters::ScrollToBottom(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::ScrollToBottom();
}

bool __fastcall cGZWinTextEditAdapters::PageUp(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::PageUp();
}

bool __fastcall cGZWinTextEditAdapters::PageDown(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::PageDown();
}

void __fastcall cGZWinTextEditAdapters::SetMaxText(cIGZWinTextEdit *face, void *, uint32_t count)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetMaxText(count);
}

uint32_t __fastcall cGZWinTextEditAdapters::GetLineCount(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetLineCount();
}

void __fastcall cGZWinTextEditAdapters::SetOutlineColor(cIGZWinTextEdit *face, void *, uint8_t outlined, uint32_t color)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetOutlineColor(outlined != 0, color);
}

uint32_t __fastcall cGZWinTextEditAdapters::GetOutlineColor(cIGZWinTextEdit *face, void *, uint8_t *outlined,
                                                            uint32_t *native)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetOutlineColor(outlined,
                                                                                                            native);
}

void __fastcall cGZWinTextEditAdapters::SetGutterX(cIGZWinTextEdit *face, void *, int32_t x)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetGutterX(x);
}

void __fastcall cGZWinTextEditAdapters::SetGutterY(cIGZWinTextEdit *face, void *, int32_t y)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetGutterY(y);
}

void __fastcall cGZWinTextEditAdapters::Autofit(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::Autofit();
}

void __fastcall cGZWinTextEditAdapters::GetTextBuffer(cIGZWinTextEdit *face, void *, char *outBuf, uint32_t *ioLen)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetTextBuffer(outBuf, ioLen);
}

bool __fastcall cGZWinTextEditAdapters::SetText(cIGZWinTextEdit *face, void *, const cIGZString *text, uint8_t notify)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetText(text, notify != 0);
}

bool __fastcall cGZWinTextEditAdapters::SetTextRaw(cIGZWinTextEdit *face, void *, const char *text, uint32_t len,
                                                   uint8_t notify)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetTextRaw(text, len,
                                                                                                       notify != 0);
}

uint32_t __fastcall cGZWinTextEditAdapters::InsertTextAtPos(cIGZWinTextEdit *face, void *, const char *text,
                                                            uint32_t len, uint32_t line, uint32_t col)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::InsertTextAtPos(text, len,
                                                                                                            line, col);
}

uint32_t __fastcall cGZWinTextEditAdapters::InsertText(cIGZWinTextEdit *face, void *, const char *text, uint32_t len,
                                                       uint32_t index)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::InsertText(text, len, index);
}

bool __fastcall cGZWinTextEditAdapters::DeleteCharAt(cIGZWinTextEdit *face, void *, uint32_t index, uint8_t singleChar,
                                                     cIGZString *deleted)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::DeleteCharAt(
        index, singleChar != 0, deleted);
}

uint32_t __fastcall cGZWinTextEditAdapters::DeleteRangePos(cIGZWinTextEdit *face, void *, uint32_t line1,
                                                           uint32_t col1, uint32_t line2, uint32_t col2,
                                                           cIGZString *deleted)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::DeleteRangePos(
        line1, col1, line2, col2, deleted);
}

uint32_t __fastcall cGZWinTextEditAdapters::DeleteAtPos(cIGZWinTextEdit *face, void *, uint32_t line, uint32_t col,
                                                        uint32_t count, cIGZString *deleted)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::DeleteAtPos(line, col, count,
                                                                                                        deleted);
}

uint32_t __fastcall cGZWinTextEditAdapters::DeleteRange(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t count,
                                                        cIGZString *deleted)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::DeleteRange(index, count,
                                                                                                        deleted);
}

uint32_t __fastcall cGZWinTextEditAdapters::FindText(cIGZWinTextEdit *face, void *, const char *needle,
                                                     uint32_t needleLen, uint32_t startPos, uint8_t forward)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::FindText(
        needle, needleLen, startPos, forward != 0);
}

bool __fastcall cGZWinTextEditAdapters::HasPrompt(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::HasPrompt();
}

bool __fastcall cGZWinTextEditAdapters::GetPrompt(cIGZWinTextEdit *face, void *, cRZString *text)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetPrompt(text);
}

void __fastcall cGZWinTextEditAdapters::SetPrompt(cIGZWinTextEdit *face, void *, const cRZString *text, int32_t showNow)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetPrompt(text, showNow);
}

void __fastcall cGZWinTextEditAdapters::ShowPrompt(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::ShowPrompt();
}

void __fastcall cGZWinTextEditAdapters::PointToIndex(cIGZWinTextEdit *face, void *, uint32_t *outIndex, int32_t x,
                                                     int32_t y)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::PointToIndex(outIndex, x, y);
}

void __fastcall cGZWinTextEditAdapters::XToLineCol(cIGZWinTextEdit *face, void *, uint32_t line, uint32_t *outCol,
                                                   int32_t x)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::XToLineCol(line, outCol, x);
}

void __fastcall cGZWinTextEditAdapters::PointToLineCol(cIGZWinTextEdit *face, void *, uint32_t *outLine,
                                                       uint32_t *outCol, int32_t x, int32_t y)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::PointToLineCol(outLine, outCol, x,
                                                                                                    y);
}

void __fastcall cGZWinTextEditAdapters::LineColToPoint(cIGZWinTextEdit *face, void *, uint32_t line, uint32_t col,
                                                       int32_t *outX, int32_t *outY)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::LineColToPoint(line, col, outX,
                                                                                                    outY);
}

void __fastcall cGZWinTextEditAdapters::IndexToLineCol(cIGZWinTextEdit *face, void *, uint32_t *outLine,
                                                       uint32_t *outCol, uint32_t index)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::IndexToLineCol(outLine, outCol,
                                                                                                    index);
}

bool __fastcall cGZWinTextEditAdapters::LineColToIndex(cIGZWinTextEdit *face, void *, uint32_t line, uint32_t col,
                                                       uint32_t *outIndex)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::LineColToIndex(line, col,
                                                                                                           outIndex);
}

uint32_t __fastcall cGZWinTextEditAdapters::GetLineLength(cIGZWinTextEdit *face, void *, uint32_t line)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetLineLength(line);
}

bool __fastcall cGZWinTextEditAdapters::SetInsertMode(cIGZWinTextEdit *face, void *, uint8_t insert)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetInsertMode(insert != 0);
}

bool __fastcall cGZWinTextEditAdapters::GetInsertMode(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetInsertMode();
}

bool __fastcall cGZWinTextEditAdapters::SetInsertIndex(cIGZWinTextEdit *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetInsertIndex(index);
}

bool __fastcall cGZWinTextEditAdapters::SetInsertPos(cIGZWinTextEdit *face, void *, int32_t line, int32_t col)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetInsertPos(line, col);
}

bool __fastcall cGZWinTextEditAdapters::GetInsertPos(cIGZWinTextEdit *face, void *, int32_t *line, int32_t *col)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetInsertPos(line, col);
}

void __fastcall cGZWinTextEditAdapters::MoveInsertByChars(cIGZWinTextEdit *face, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::MoveInsertByChars(delta);
}

void __fastcall cGZWinTextEditAdapters::MoveInsertByWords(cIGZWinTextEdit *face, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::MoveInsertByWords(delta);
}

bool __fastcall cGZWinTextEditAdapters::SetCaretPeriod(cIGZWinTextEdit *face, void *, uint32_t period)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetCaretPeriod(period);
}

bool __fastcall cGZWinTextEditAdapters::GetCaretPeriod(cIGZWinTextEdit *face, void *, uint32_t *period)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetCaretPeriod(period);
}

bool __fastcall cGZWinTextEditAdapters::GetSelection(cIGZWinTextEdit *face, void *, uint32_t *outStart,
                                                     uint32_t *outEnd)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetSelection(outStart,
                                                                                                         outEnd);
}

bool __fastcall cGZWinTextEditAdapters::SetSelection(cIGZWinTextEdit *face, void *, uint32_t start, uint32_t end)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetSelection(start, end);
}

void __fastcall cGZWinTextEditAdapters::SetFlagBits(cIGZWinTextEdit *face, void *, uint32_t mask)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetFlagBits(mask);
}

void __fastcall cGZWinTextEditAdapters::SetFlags(cIGZWinTextEdit *face, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetFlags(flags);
}

void __fastcall cGZWinTextEditAdapters::ClearFlagBits(cIGZWinTextEdit *face, void *, uint32_t mask)
{
    [[msvc::forceinline_calls]] static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::ClearFlagBits(mask);
}

bool __fastcall cGZWinTextEditAdapters::IsEditFlagSet(cIGZWinTextEdit *face, void *, uint32_t mask)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::IsEditFlagSet(mask);
}

bool __fastcall cGZWinTextEditAdapters::Undo(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::Undo();
}

bool __fastcall cGZWinTextEditAdapters::Redo(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::Redo();
}

bool __fastcall cGZWinTextEditAdapters::GetVScrollImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage **image,
                                                        int32_t *rect)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetVScrollImage(image, rect);
}

bool __fastcall cGZWinTextEditAdapters::GetHScrollImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage **image,
                                                        int32_t *rect)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::GetHScrollImage(image, rect);
}

bool __fastcall cGZWinTextEditAdapters::SetVScrollImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage *image,
                                                        const int32_t *rect)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetVScrollImage(image, rect);
}

bool __fastcall cGZWinTextEditAdapters::SetHScrollImage(cIGZWinTextEdit *face, void *, cIGZLegacyImage *image,
                                                        const int32_t *rect)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetHScrollImage(image, rect);
}

bool __fastcall cGZWinTextEditAdapters::SetExternalVScrollbar(cIGZWinTextEdit *face, void *,
                                                              cIGZWinScrollbar2 *scrollbar)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetExternalVScrollbar(
        scrollbar);
}

bool __fastcall cGZWinTextEditAdapters::SetExternalHScrollbar(cIGZWinTextEdit *face, void *,
                                                              cIGZWinScrollbar2 *scrollbar)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetExternalHScrollbar(
        scrollbar);
}

bool __fastcall cGZWinTextEditAdapters::IsVScrollbarVisible(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::IsVScrollbarVisible();
}

bool __fastcall cGZWinTextEditAdapters::IsHScrollbarVisible(cIGZWinTextEdit *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::IsHScrollbarVisible();
}

bool __fastcall cGZWinTextEditAdapters::SetSound(cIGZWinTextEdit *face, void *, uint32_t index, uint32_t soundId)
{
    [[msvc::forceinline_calls]] return static_cast<cGZWinTextEdit *>(face)->cGZWinTextEdit::SetSound(index, soundId);
}
