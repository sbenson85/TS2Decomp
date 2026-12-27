#pragma once
#include <cstddef>
#include <cstdint>
#include <list>

#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZStopwatch.h"
#include "ui/cIGZWinTextTicker.h"

// A message of a text ticker (vtable 0xe58aa4, only the destructor; 0x4c bytes).
class TickerMessage {
public:
    static constexpr uint32_t kVTable = 0xe58aa4;
    static const void *OwnVTable();

    // 0x95ff56, which also takes two words the ticker always gives as 0 (+0x2c and +0x30). `notify` may be null.
    TickerMessage(uint32_t id, cIGZString *text, cIGZFont *font, uint32_t foreColor, uint32_t backColor, uint32_t flags,
                  const cGZMessage *notify, cIGZWinTextTicker::ClickCallback callback, void *callbackData);
    virtual ~TickerMessage(); // slot 0, deleting 0x960123 (destructor 0x9600ac)
    TickerMessage(const TickerMessage &) = delete;
    TickerMessage &operator=(const TickerMessage &) = delete;

    uint32_t mId;       // +0x4
    uint32_t mFlags;    // +0x8 cIGZWinTextTicker::kUnderline
    cIGZString *mText;  // +0xc counted
    cIGZFont *mFont;    // +0x10 counted: the ticker's when the message was added
    // Where the message is in the window, moving left (only the two sides are kept).
    cGZRect mExtent;    // +0x14
    uint32_t mForeColor; // +0x24
    uint32_t mBackColor; // +0x28
    uint32_t mUnidentified2c = 0; // +0x2c: unused: none of the class's 23 functions touches it
    uint32_t mUnidentified30 = 0; // +0x30: unused, likewise
    cGZMessage mNotify;  // +0x34 posted when the message is clicked, unless its id is 0
    cIGZWinTextTicker::ClickCallback mCallback; // +0x44
    void *mCallbackData; // +0x48
};
static_assert(offsetof(TickerMessage, mText) == 0xc, "TickerMessage layout");
static_assert(offsetof(TickerMessage, mExtent) == 0x14, "TickerMessage layout");
static_assert(offsetof(TickerMessage, mForeColor) == 0x24, "TickerMessage layout");
static_assert(offsetof(TickerMessage, mNotify) == 0x34, "TickerMessage layout");
static_assert(offsetof(TickerMessage, mCallback) == 0x44, "TickerMessage layout");
static_assert(sizeof(TickerMessage) == 0x4c, "TickerMessage: 0x4c bytes");

// cGZWinTextTicker (class id 0xe32f0b31; RVAs 1.18.0.187): a line of text that runs through the window from right to left.
//
// Messages wait in mPending until the line has come to the end of the text it is writing; then the next one joins mActive
// and is written from the right edge, a character at a time as the buffer scrolls. With none waiting, the last message is
// written again. A message leaves mActive when its end has gone out on the left. The scrolling is done by Draw, a step of
// mSpeed pixels whenever mFrequency milliseconds have gone by.
//
// Faces (RTTI order): cIGZWinTextTicker at +0 (vtable 0xe58aac, 15 slots: the interface's 13 and two of its own), cGZWin at
// +4 (vtable 0xe58aec, 173 slots). Size 0x160 (the deleting destructor 0x960142).
class cGZWinTextTicker : public cIGZWinTextTicker, public cGZWin {
public:
    static constexpr uint32_t kVTable = 0xe58aac;    // cIGZWinTextTicker face (+0)
    static constexpr uint32_t kWinVTable = 0xe58aec; // cGZWin face (+4)
    static constexpr uint32_t kSize = 0x160;
    static const void *OwnVTable();
    static const void *OwnWinVTable();

    // 0x92f6c0: the COM class factory (cGZWinCOMDirector's class table); null when the allocation fails.
    static cIGZWinTextTicker *__cdecl Create();

    cGZWinTextTicker();                    // 0x95fffe
    ~cGZWinTextTicker() noexcept override; // 0x9600d7 (deleting: slot 170 of the +4 face, 0x960142)
    cGZWinTextTicker(const cGZWinTextTicker &) = delete;
    cGZWinTextTicker &operator=(const cGZWinTextTicker &) = delete;

    // cIGZUnknown, shared by both faces.
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x9608b2
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1
    uint32_t Release() override { return cGZWin::Release(); } // 2

    // cIGZWinTextTicker (+0).
    uint32_t AddMessage(cIGZString *text, uint32_t foreColor, uint32_t backColor, uint32_t flags,
                        const cGZMessage *notify) override;               // 3, 0x9601d5
    uint32_t AddMessageWithCallback(cIGZString *text, uint32_t foreColor, uint32_t backColor, uint32_t flags,
                                    ClickCallback callback, void *data) override; // 4, 0x960164
    bool RemoveMessage(uint32_t messageId) override;                      // 5, 0x9608e4
    bool Clear() override;                                                // 6, 0x9602f2
    bool SetFont(cIGZFont *font) override;                                // 7, 0x960928
    void SetSpeed(uint32_t speed) override { mSpeed = speed; }            // 8 (folded 0x1436cc)
    void SetFrequency(uint32_t frequency) override { mFrequency = frequency; } // 9 (folded 0x960960)
    uint32_t GetSpeed() override { return mSpeed; }                       // 10 (folded 0x142850)
    uint32_t GetFrequency() override { return mFrequency; }               // 11 (folded 0x5b1920)
    void *GetWindow() override { return static_cast<cGZWin *>(this); }    // 12 (folded 0x1c04e0)
    virtual void StartNextPending();                                      // 13, 0x960769: StartMessage of the first waiting
    virtual void StartMessage(TickerMessage *message);                    // 14, 0x960244: placed at the right edge, active

    // cGZWin (+4).
    bool Activate() override;                                       // 4, 0x96079b
    bool Teardown() override;                                       // 5, 0x96096d
    bool SetCaption(const cIGZString *) override { return true; }   // 90 (folded 0x300a0, which leaves al alone)
    bool Draw() override;                                           // 101, 0x9606fa
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;      // 151 (folded 0x937545)
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;        // 152 (folded 0x93755f)
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override; // 155, 0x9606b9

    alignas(8) cRZStopwatch mTimer; // +0x100 milliseconds since the last step (hook-shaped: built by its Construct)
    int32_t mCharacterOffset;       // +0x118 how far the next character's left edge is from the right edge; <= 0: not in yet
    cIGZBuffer *mScrollBuffer;      // +0x11c counted: the line, the window's size
    uint32_t mMessageFlags;         // +0x120 the current message's
    int32_t mEncoding;              // +0x124 of the texts
    std::list<TickerMessage *>::iterator mCurrent; // +0x128 in mActive: the message being written
    const char *mNextCharacter;     // +0x12c in its text; null: none
    uint32_t mLastId;               // +0x130 given to a message
    cIGZFont *mFont;                // +0x134 counted
    cIGZFont *mCurrentFont;         // +0x138 the current message's
    uint32_t mForeColor;            // +0x13c the current message's
    uint32_t mBackColor;            // +0x140 the current message's
    std::list<TickerMessage *> mActive;  // +0x144 owned: those in the line
    std::list<TickerMessage *> mPending; // +0x14c owned: those waiting
    uint32_t mSpeed;                // +0x154 pixels a step
    uint32_t mFrequency;            // +0x158 milliseconds between steps

private:
    uint32_t NextId() { return ++mLastId; }     // 0x96075b
    uint32_t Queue(TickerMessage *message);     // the end of the two AddMessage slots
    void ClearScrollBuffer();                   // the line filled with the background
    void SetCurrent(TickerMessage *message);    // the drawing attributes taken from a message
    void PlaceAtRightEdge(TickerMessage *message, cIGZFont *font);
    TickerMessage *MessageAt(int32_t x);        // 0x960682: null when none is there
    void Scroll();                              // 0x9603a8: one step
    void MoveMessages();                        // 0x960ac2: the active messages with it, those gone out deleted
    void WriteNextMessage();                    // 0x9609e2
};
static_assert(offsetof(cGZWinTextTicker, mTimer) == 0x100, "cGZWinTextTicker layout");
static_assert(offsetof(cGZWinTextTicker, mCharacterOffset) == 0x118, "cGZWinTextTicker layout");
static_assert(offsetof(cGZWinTextTicker, mCurrent) == 0x128, "cGZWinTextTicker layout");
static_assert(offsetof(cGZWinTextTicker, mFont) == 0x134, "cGZWinTextTicker layout");
static_assert(offsetof(cGZWinTextTicker, mActive) == 0x144, "cGZWinTextTicker layout");
static_assert(offsetof(cGZWinTextTicker, mPending) == 0x14c, "cGZWinTextTicker layout");
static_assert(offsetof(cGZWinTextTicker, mFrequency) == 0x158, "cGZWinTextTicker layout");
static_assert(sizeof(cGZWinTextTicker) == cGZWinTextTicker::kSize, "cGZWinTextTicker: 0x160 bytes");

extern "C" const OwnedVTable ts2_TickerMessage_vftable;
extern "C" const OwnedVTable ts2_cGZWinTextTicker_vftable;
extern "C" const OwnedVTable ts2_cGZWinTextTicker_cGZWin_vftable;
inline const void *TickerMessage::OwnVTable() { return &ts2_TickerMessage_vftable; }
inline const void *cGZWinTextTicker::OwnVTable() { return &ts2_cGZWinTextTicker_vftable; }
inline const void *cGZWinTextTicker::OwnWinVTable() { return &ts2_cGZWinTextTicker_cGZWin_vftable; }
