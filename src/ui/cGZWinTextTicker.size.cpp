// cGZWinTextTicker and its messages. Layout and behaviour: src/ui/cGZWinTextTicker.h. Built for size (/O1) in the game.
#include "ui/cGZWinTextTicker.h"

#include "gz/cGZClipboardManagerClipboard.h" // GetMessageServer
#include "gz/cGZDrawContext.h"
#include "gz/cGZMessageServer.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZString.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZGraphicSystem.h"
#include "rz/MiscHelpersB.h" // GetCachedServiceObjectB
#include "rz/RZTextChars.h"
#include "rz/RZTextConvert.h"

#include <iterator>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_TickerMessage_vftable=??_7TickerMessage@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinTextTicker_vftable=??_7cGZWinTextTicker@@6BcIGZWinTextTicker@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinTextTicker_cGZWin_vftable=??_7cGZWinTextTicker@@6BcGZWin@@@")

namespace {

constexpr int32_t kStopwatchMilliseconds = 4;   // cRZStopwatch's mode
constexpr uint32_t kDisplayFormat = 3;          // cGZColorType: whatever the display's is
constexpr uint32_t kTransparentColorId = 0x8963f6c;
constexpr uint32_t kCursorId = 0x12;
constexpr int32_t kEdgeGap = 20;                // a message starts this far outside the right edge

// cIGZBuffer::Lock's flags, by what is about to be done to the buffer.
constexpr uint32_t kLockFill = 0x8001;
constexpr uint32_t kLockLine = 0x8004;
constexpr uint32_t kLockBlt = 0x8010;

void DeleteFront(std::list<TickerMessage *> *messages)
{
    delete messages->front();
    messages->pop_front();
}

} // namespace

// ---- TickerMessage ----

// 0x95ff56
TickerMessage::TickerMessage(uint32_t id, cIGZString *text, cIGZFont *font, uint32_t foreColor, uint32_t backColor,
                             uint32_t flags, const cGZMessage *notify, cIGZWinTextTicker::ClickCallback callback,
                             void *callbackData)
    : mId(id),
      mFlags(flags),
      mText(text),
      mFont(font),
      mExtent{0xfffe, 0, 0xffff, 0}, // far to the right until it is placed
      mForeColor(foreColor),
      mBackColor(backColor),
      mNotify{},
      mCallback(callback),
      mCallbackData(callbackData)
{
    if (mFont) mFont->AddRef();
    if (mText) mText->AddRef();
    if (notify) mNotify = *notify;
}

// 0x9600ac (deleting: 0x960123)
TickerMessage::~TickerMessage()
{
    if (mText) mText->Release();
    if (mFont) mFont->Release();
}

// ---- cGZWinTextTicker ----

// 0x92f6c0
cIGZWinTextTicker *__cdecl cGZWinTextTicker::Create() { return new (std::nothrow) cGZWinTextTicker; }

// 0x95fffe
cGZWinTextTicker::cGZWinTextTicker()
    : mCharacterOffset(0),
      mScrollBuffer(nullptr),
      mMessageFlags(0),
      mEncoding(0),
      mCurrent(),
      mNextCharacter(nullptr),
      mLastId(0),
      mFont(nullptr),
      mCurrentFont(nullptr),
      mForeColor(0),
      mBackColor(0),
      mSpeed(2),
      mFrequency(50)
{
    mTimer.Construct(kStopwatchMilliseconds);
    GetGraphicSystem()->CreateBuffer(&mScrollBuffer);
}

// 0x9600d7
cGZWinTextTicker::~cGZWinTextTicker() noexcept { cGZWinTextTicker::Teardown(); }

// 0x9608b2
bool cGZWinTextTicker::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZWinTextTicker::kIID) return cGZWin::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cIGZWinTextTicker *>(this);
    AddRef();
    return true;
}

// 0x9601d5
uint32_t cGZWinTextTicker::AddMessage(cIGZString *text, uint32_t foreColor, uint32_t backColor, uint32_t flags,
                                      const cGZMessage *notify)
{
    if (!mFont) return 0;
    return Queue(new TickerMessage(NextId(), text, mFont, foreColor, backColor, flags, notify, nullptr, nullptr));
}

// 0x960164
uint32_t cGZWinTextTicker::AddMessageWithCallback(cIGZString *text, uint32_t foreColor, uint32_t backColor, uint32_t flags,
                                                  ClickCallback callback, void *data)
{
    if (!mFont) return 0;
    return Queue(new TickerMessage(NextId(), text, mFont, foreColor, backColor, flags, nullptr, callback, data));
}

uint32_t cGZWinTextTicker::Queue(TickerMessage *message)
{
    mPending.push_back(message);
    return message->mId;
}

// 0x9608e4
bool cGZWinTextTicker::RemoveMessage(uint32_t messageId)
{
    for (auto it = mPending.begin(); it != mPending.end(); ++it) {
        TickerMessage *const message = *it;
        if (message->mId == messageId) {
            mPending.erase(it);
            delete message;
            return true;
        }
    }
    return false;
}

// 0x9602f2
bool cGZWinTextTicker::Clear()
{
    while (!mPending.empty()) DeleteFront(&mPending);
    while (!mActive.empty()) DeleteFront(&mActive);
    if (mScrollBuffer) ClearScrollBuffer();
    return true;
}

void cGZWinTextTicker::ClearScrollBuffer()
{
    if (!mScrollBuffer->Lock(kLockFill)) return;
    mScrollBuffer->Fill(GetNativeBackgroundColor(), nullptr);
    mScrollBuffer->Unlock(kLockFill);
}

// 0x960928
bool cGZWinTextTicker::SetFont(cIGZFont *font)
{
    if (font) font->AddRef();
    if (mFont) mFont->Release();
    mFont = font;
    return true;
}

// 0x960769
void cGZWinTextTicker::StartNextPending()
{
    if (mPending.empty()) return;
    TickerMessage *const message = mPending.front();
    mPending.pop_front();
    StartMessage(message);
}

// 0x960244
void cGZWinTextTicker::StartMessage(TickerMessage *message)
{
    if (!message) return;
    PlaceAtRightEdge(message, mFont);
    mActive.push_back(message);
    if (!mCurrentFont) SetCurrent(message);
}

void cGZWinTextTicker::SetCurrent(TickerMessage *message)
{
    mCurrentFont = message->mFont;
    mMessageFlags = message->mFlags;
    mForeColor = message->mForeColor;
    mBackColor = message->mBackColor;
}

void cGZWinTextTicker::PlaceAtRightEdge(TickerMessage *message, cIGZFont *font)
{
    message->mExtent.left = GetWidth() + kEdgeGap;
    const int32_t textWidth = font->GetWidth(message->mText->Data(), message->mText->Strlen());
    message->mExtent.right = GetWidth() + kEdgeGap + textWidth;
}

// 0x96079b
bool cGZWinTextTicker::Activate()
{
    if (IsActivated()) return true;

    mCharacterOffset = 0;
    mTimer.Restart();
    SetHeight(mFont->GetLineHeight(0, 0));
    if (!mScrollBuffer->Init(mLocalArea[2] - mLocalArea[0], mLocalArea[3] - mLocalArea[1], kDisplayFormat,
                             ColorFormatBits(kDisplayFormat)))
        return false;
    mScrollBuffer->SetTransparency(static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())->GetColor(kTransparentColorId));
    ClearScrollBuffer();
    mCurrent = mActive.end();
    SetCursor(GetCursorManager()->GetCursor(kCursorId), false);
    mEncoding = RZText::DefaultEncoding();
    return cGZWin::Activate();
}

// 0x96096d
bool cGZWinTextTicker::Teardown()
{
    Clear();
    while (!mActive.empty()) DeleteFront(&mActive);
    if (mFont) {
        mFont->Release();
        mFont = nullptr;
    }
    if (mScrollBuffer) {
        mScrollBuffer->Release();
        mScrollBuffer = nullptr;
    }
    return cGZWin::Teardown();
}

// 0x9606fa
bool cGZWinTextTicker::Draw()
{
    if (mTimer.Elapsed() > mFrequency) {
        Scroll();
        mTimer.Restart();
    }
    const cGZRect localRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    mDrawContext->DrawTextureStretched(mScrollBuffer, mScrollBuffer->GetBoundsPtr(), &localRect);
    SetNeedsRedraw();
    return true;
}

// 0x937545 (folded)
bool cGZWinTextTicker::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyDown, key, modifiers, 0);
}

// 0x93755f (folded)
bool cGZWinTextTicker::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyUp, key, modifiers, 0);
}

// 0x9606b9
bool cGZWinTextTicker::OnMouseDown(int32_t x, int32_t /*y*/, uint32_t /*keys*/)
{
    if (TickerMessage *const message = MessageAt(x)) {
        if (message->mCallback) message->mCallback(message->mId, message->mCallbackData);
        if (message->mNotify.mId) GetMessageServer()->MessagePost(&message->mNotify, false);
    }
    return true;
}

// 0x960682
TickerMessage *cGZWinTextTicker::MessageAt(int32_t x)
{
    for (TickerMessage *const message : mActive) {
        if (x >= message->mExtent.left && x < message->mExtent.right) return message;
    }
    return nullptr;
}

// 0x9603a8: the line moved left by mSpeed, the space that leaves on the right filled, and the next character of the current
// message written there. A character is written again at every step until it is wholly inside.
void cGZWinTextTicker::Scroll()
{
    const int32_t width = mScrollBuffer->GetWidth();
    const int32_t height = mScrollBuffer->GetHeight();
    const int32_t step = mSpeed;

    const cGZRect from{step, 0, width, height};
    const cGZRect to{0, 0, width - step, height};
    if (mScrollBuffer->Lock(kLockBlt)) {
        mScrollBuffer->Blt(mScrollBuffer, &from, &to, nullptr);
        mScrollBuffer->Unlock(kLockBlt);
    }
    if (mScrollBuffer->Lock(kLockFill)) {
        const cGZRect uncovered{width - step, 0, width, height};
        mScrollBuffer->FillRect(GetNativeBackgroundColor(), &uncovered, nullptr);
        mScrollBuffer->Unlock(kLockFill);
    }

    mCharacterOffset += step;
    MoveMessages();
    if (mActive.empty()) WriteNextMessage();
    // DEVIATION(ub-fix): with no message at all, 0x9604ba reads one from the list's end.
    if (mActive.empty()) return;

    const TickerMessage *const message = *mCurrent;
    const char *const text = message->mText->Data();
    const char *const textEnd = text + message->mText->Strlen();
    if (!mNextCharacter || mNextCharacter >= textEnd) {
        WriteNextMessage();
        return;
    }

    const int32_t x = width - mCharacterOffset;
    uint32_t transparent;
    mScrollBuffer->GetTransparentColor(&transparent);
    if (message->mBackColor != transparent && mScrollBuffer->Lock(kLockFill)) {
        const cGZRect behind{x, 0, width, height};
        mScrollBuffer->FillRect(message->mBackColor, &behind, nullptr);
        mScrollBuffer->Unlock(kLockFill);
    }
    if ((mMessageFlags & kUnderline) && mScrollBuffer->Lock(kLockLine)) {
        mScrollBuffer->DrawLine(x, height - 1, width, height - 1, mForeColor, 1);
        mScrollBuffer->Unlock(kLockLine);
    }

    if (mCharacterOffset <= 0) return;
    (void)mCurrentFont->GetColour(); // the answer is not used
    const uint32_t units = RZText::CharLength(mNextCharacter, textEnd - mNextCharacter, mEncoding);
    if (mCurrentFont->BeginDraw(mScrollBuffer)) {
        mCurrentFont->DrawText(mScrollBuffer, x, 0, mNextCharacter, units, mForeColor, mBackColor, nullptr, nullptr);
        mCurrentFont->EndDraw(mScrollBuffer);
    }
    // ORIGINAL-BUG: measured with the ticker's font, not the message's: they differ when SetFont came after AddMessage.
    const int32_t advance = mFont->GetCharAdvance(mNextCharacter, units);
    if (mCharacterOffset >= advance) {
        mNextCharacter += units;
        mCharacterOffset -= advance;
    }
}

// 0x960ac2
void cGZWinTextTicker::MoveMessages()
{
    for (auto it = mActive.begin(); it != mActive.end();) {
        const auto moved = it++;
        TickerMessage *const message = *moved;
        message->mExtent.left -= mSpeed;
        message->mExtent.right -= mSpeed;
        if (message->mExtent.right < 0) {
            // DEVIATION(ub-fix): 0x960ac2 takes it off the list last, so the next message to write may be this one again.
            const bool wasCurrent = moved == mCurrent;
            mActive.erase(moved);
            if (wasCurrent) WriteNextMessage();
            delete message;
        }
    }
}

// 0x9609e2: the next waiting message, or the last active one again, written from its first character.
void cGZWinTextTicker::WriteNextMessage()
{
    StartNextPending();
    if (mActive.empty()) {
        mNextCharacter = nullptr;
        mCurrent = mActive.begin();
        return;
    }
    mCurrent = std::prev(mActive.end());
    TickerMessage *const message = *mCurrent;
    SetCurrent(message);
    mNextCharacter = message->mText->Data();
    PlaceAtRightEdge(message, mCurrentFont);
    mCharacterOffset = -kEdgeGap;
}
