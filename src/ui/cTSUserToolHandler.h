#pragma once
// cTSUserToolHandler (0x6c bytes; RVAs 1.18.0.187): hands the lot view's mouse, keyboard and game messages to the user
// tool in charge. Tools are registered per key: a mouse button and the modifier keys held. The tool found for the keys
// held now is the current one; a second one, under the same keys with kAlwaysKey, runs beside it. Mouse events and game
// messages are queued and given to the tools once per frame (DispatchQueued).
//
// Faces (RTTI order): cRZRefCount (the game's vtable 0xdf9790), cITSUserToolHandler (0xdf97a8 at +8), cIGZMessageTarget2
// (0xdf97dc at +0xc). The main toolbar makes the only one (its message 0xd1) and keeps it at +0x90.
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZRefCount.h"
#include "ts/UserTools.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <list>
#include <map>

struct WindowMessage;

TS2_OWNED_STATIC(bool, 10de924); // removed tools are being taken out (DropRemovedTools is not re-entered)

// cITSUserToolHandler (iid 0x092dcf93, 12 slots). A key is a combination of the bits below.
class cITSUserToolHandler : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x092dcf93;

    enum Key : uint32_t {
        kLeftButtonKey = 1,
        kRightButtonKey = 2,
        kMiddleButtonKey = 4,
        kControlKey = 0x1000000,
        kShiftKey = 0x2000000,
        kAltKey = 0x4000000, // not together with both others: Shift and Control hide it
        kAlwaysKey = 0x80000000,
    };

    virtual bool Start(cIGZUnknown *window) = 0;  // slot 3, 0x76c5eb: takes the window's events; every tool is dropped
    virtual bool Stop() = 0;                      // slot 4, 0x76cabe: every tool shut down and dropped
    virtual cITSUserTool *GetCurrentTool() = 0;   // slot 5, folded 0x15e550 (not counted)
    // slot 6, 0x76bc91: a new tool of `toolClass`, initialised with `argument`, on `key` with `view`; false when there is no
    // window or no such tool.
    virtual bool RegisterTool(uint32_t key, uint32_t toolClass, cIGZUnknown *argument, uint32_t view) = 0;
    // slot 7, 0x76bb96: the tool on `key` on `otherKey` too, with `view` (0: the view it has on `key`).
    virtual bool SetToolView(uint32_t key, uint32_t otherKey, uint32_t view) = 0;
    // slot 8, 0x76c8fe: the tool on `key` shut down and dropped, when it is of `toolClass` (0: whatever it is).
    virtual bool UnregisterTool(uint32_t key, uint32_t toolClass) = 0;
    virtual void UpdateCurrentTool() = 0;         // slot 9, 0x76cb76: the current tool's slot 12
    virtual void DispatchQueued() = 0;            // slot 10, 0x76c6a8: the queues, then the current tool's slot 13
    // slot 11, 0x76bde1: a window message; true when a tool took the key.
    virtual bool DoWinMessage(const WindowMessage *message) = 0;
};

class cTSUserToolHandler : public cRZRefCount, public cITSUserToolHandler, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x6c;
    static constexpr uint32_t kOriginalVTable = 0xdf9790;
    static constexpr uint32_t kOriginalHandlerVTable = 0xdf97a8;
    static constexpr uint32_t kOriginalTargetVTable = 0xdf97dc;

    // What a tool's OnMouseEvent is told.
    enum MouseEventType : uint32_t {
        kMouseMoved = 3,
        kButtonPressed = 4,
        kButtonReleased = 5,
        kMouseLeft = 6,
        kFrame = 7, // each time the window draws, with the pointer's place
        kPointerRefresh = 10,
        kMouseEntered = 11,
    };
    enum KeyEventType : uint32_t { kKeyPressed = 1, kKeyReleased = 2 };

    cTSUserToolHandler();           // 0x76b963
    ~cTSUserToolHandler() override; // 0x76bade; deleting, slot 0: 0x76bb77
    cTSUserToolHandler(const cTSUserToolHandler &) = delete;
    cTSUserToolHandler &operator=(const cTSUserToolHandler &) = delete;

    // cIGZUnknown: ids 1 and cITSUserToolHandler::kIid, both the +8 face (from every face); anything else clears `out`.
    bool QueryInterface(uint32_t riid, void **out) override; // 0x76c707 (+0xc thunk 0x76c73f)
    uint32_t AddRef() override { return cRZRefCount::AddRef(); }
    uint32_t Release() override { return cRZRefCount::Release(); }

    bool Start(cIGZUnknown *window) override;
    bool Stop() override;
    cITSUserTool *GetCurrentTool() override { return mCurrentTool; }
    bool RegisterTool(uint32_t key, uint32_t toolClass, cIGZUnknown *argument, uint32_t view) override;
    bool SetToolView(uint32_t key, uint32_t otherKey, uint32_t view) override;
    bool UnregisterTool(uint32_t key, uint32_t toolClass) override;
    void UpdateCurrentTool() override;
    void DispatchQueued() override;
    bool DoWinMessage(const WindowMessage *message) override;

    // Tells `tool` of a game message at once; true when it took it. `handled`: another tool has already.
    static bool TellTool(cITSUserTool *tool, cIGZUnknown *message, bool handled = false);

    // cIGZMessageTarget2, slot 3, 0x76c00c: queued for the tools with the modifier keys held now; true.
    bool DoMessage(void *message) override;

private:
    friend struct cTSUserToolHandlerLayout;

    struct ToolEntry {
        cRZAutoRefCount<cITSUserTool> mTool;
        uint32_t mView = 0;
    };
    using ToolMap = std::map<uint32_t, ToolEntry>;
    struct MouseEvent {
        uint32_t mType;
        uint32_t mKey;
        int32_t mPosition[2];
    };
    struct QueuedMessage {
        uint32_t mKey;
        cIGZUnknown *mMessage; // counted by hand while it is queued
    };

    // cITSUserTool's Init and slot 10 take their object as a word (ts/UserTools.h).
    static uint32_t ToolWord(cIGZUnknown *object);
    static uint32_t GetModifierKeys(); // 0x76ccb8
    static uint32_t GetButtonKeys();   // 0x76c65c

    void PressButton(uint32_t button, const WindowMessage *message);   // 0x76c03e
    void ReleaseButton(uint32_t button, const WindowMessage *message); // 0x76c07d
    ToolEntry *FindEntry(uint32_t key);                                // 0x76c1d7: null when there is none
    // 0x76c0b8: the tool for `key` with the left, the right or the middle button, else for `key` itself; `view` is left
    // alone when there is none.
    cITSUserTool *FindTool(uint32_t key, uint32_t *view);
    void ChooseTools(); // 0x76c85a: the tools for the keys held now become the active ones
    // Gives `event` to the tool on `key`, then to the one that always runs; true when one of them took it.
    template <class Event> bool GiveToTools(uint32_t key, Event event);
    bool GiveMessage(uint32_t key, cIGZUnknown *message);                                // 0x76c1f7
    bool GiveKeyEvent(uint32_t key, uint32_t type, uint32_t virtualKey);                 // 0x76c31d
    bool GiveMouseEvent(uint32_t key, uint32_t type, const int32_t *position);           // 0x76c453
    void GiveMouseEventPerButton(uint32_t type, int16_t x, int16_t y);                   // 0x76c589
    void QueueMouseEvent(uint32_t type, uint32_t key, int16_t x, int16_t y);             // 0x76c747
    void QueueMouseEventPerButton(uint32_t type, int16_t x, int16_t y);                  // 0x76c804
    void DispatchMouseEvents(); // 0x76c179
    void DispatchMessages();    // 0x76c117
    void DropRemovedTools();    // 0x76c9ab

    ToolMap mTools;                         // +0x10
    std::list<cITSUserTool *> mRemovedTools; // +0x18 finished or unregistered, still in mTools; not counted
    bool mStarted = false;                  // +0x20
    cIGZUnknown *mWindow = nullptr;         // +0x24 not counted
    cITSUserTool *mCurrentTool = nullptr;   // +0x28 not counted: in mTools
    cITSUserTool *mAlwaysTool = nullptr;    // +0x2c the same, the one beside it
    uint32_t mCurrentView = 0;              // +0x30
    uint32_t mButtons = 0;                  // +0x34 the button keys held
    bool mInWinMessage = false;             // +0x38 tools unregistered now go later
    std::deque<MouseEvent> mMouseEvents;    // +0x3c
    MessageIdSet mMessageIds;               // +0x50
    std::deque<QueuedMessage> mMessages;    // +0x58
};
static_assert(sizeof(cTSUserToolHandler) == cTSUserToolHandler::kSize, "cTSUserToolHandler size");

// The members' places, and the tests' way to them.
struct cTSUserToolHandlerLayout {
    using Self = cTSUserToolHandler;
    using ToolEntry = Self::ToolEntry;
    using MouseEvent = Self::MouseEvent;
    using QueuedMessage = Self::QueuedMessage;
    static auto &Tools(Self &handler) { return handler.mTools; }
    static auto &RemovedTools(Self &handler) { return handler.mRemovedTools; }
    static auto &MouseEvents(Self &handler) { return handler.mMouseEvents; }
    static auto &MessageIds(Self &handler) { return handler.mMessageIds; }
    static auto &Messages(Self &handler) { return handler.mMessages; }

    static_assert(offsetof(Self, mTools) == 0x10 && offsetof(Self, mRemovedTools) == 0x18, "tools");
    static_assert(offsetof(Self, mStarted) == 0x20 && offsetof(Self, mWindow) == 0x24, "window");
    static_assert(offsetof(Self, mCurrentTool) == 0x28 && offsetof(Self, mAlwaysTool) == 0x2c, "active tools");
    static_assert(offsetof(Self, mCurrentView) == 0x30 && offsetof(Self, mButtons) == 0x34, "keys");
    static_assert(offsetof(Self, mInWinMessage) == 0x38 && offsetof(Self, mMouseEvents) == 0x3c, "mouse");
    static_assert(offsetof(Self, mMessageIds) == 0x50 && offsetof(Self, mMessages) == 0x58, "messages");
};
