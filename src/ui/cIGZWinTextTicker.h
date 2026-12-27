#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZFont;
class cIGZString;
struct cGZMessage;

// cIGZWinTextTicker (iid 0x032f0b3c, 13 slots): the face of the text ticker window (src/ui/cGZWinTextTicker.h), a line of
// text that scrolls its messages from right to left.
class cIGZWinTextTicker : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x032f0b3c;

    // Called with the message's id and its data when the message is clicked.
    using ClickCallback = void(__cdecl *)(uint32_t messageId, void *data);

    // How a message is drawn (the flags of AddMessage).
    static constexpr uint32_t kUnderline = 1;

    // 3 and 4 queue a message and answer its id (0: the ticker has no font yet). A click on the message posts `notify` (none:
    // null, or an id of 0), or calls `callback`.
    virtual uint32_t AddMessage(cIGZString *text, uint32_t foreColor, uint32_t backColor, uint32_t flags,
                                const cGZMessage *notify) = 0;              // 3
    virtual uint32_t AddMessageWithCallback(cIGZString *text, uint32_t foreColor, uint32_t backColor, uint32_t flags,
                                            ClickCallback callback, void *data) = 0; // 4
    virtual bool RemoveMessage(uint32_t messageId) = 0; // 5: only a message still waiting; whether there was one
    virtual bool Clear() = 0;                           // 6: every message dropped and the line wiped
    virtual bool SetFont(cIGZFont *font) = 0;           // 7
    virtual void SetSpeed(uint32_t speed) = 0;          // 8: pixels a step
    virtual void SetFrequency(uint32_t frequency) = 0;  // 9: milliseconds between steps
    virtual uint32_t GetSpeed() = 0;                    // 10
    virtual uint32_t GetFrequency() = 0;                // 11
    virtual void *GetWindow() = 0;                      // 12
};
