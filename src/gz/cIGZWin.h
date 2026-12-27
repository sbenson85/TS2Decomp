#pragma once
#include <cstdint>

#include "gz/cIGZMessageTarget.h"

class cIGZCursor;   // gz/cRZCursor.h
class cIGZKeyboard; // gz/cRZKeyboard.h

namespace ifaces {
class cIGZWin;
class cIGZWinMgr;
class cIGZWinMessageFilter;
class cIGZVariant;
} // namespace ifaces
class cIGZBuffer;
class cIGZDrawContext;
class cIGZString;

// cIGZWin (iid 0x22ba0121): a window of the GZ UI framework, one interface on top of cIGZMessageTarget (whose
// DoMessage, slot 3, takes the window messages). cGZWin (src/gz/cGZWin.h) is its implementation; the game's
// windows derive from cGZWin. The slot order is ABI and matches cGZWin's vtable 0xe52f54 (173 slots, the deleting
// destructor at 170). Window arguments are other windows seen through their generated views; the message
// arguments of slots 96, 147..149 and 167/169 are a WindowMessage.
// A window message: the id and three parameters, the same 16 bytes as the cGZMessage that DoMessage (slot 3)
// receives. A mouse message carries x and y as 16-bit values in param1 and param2, and the wheel delta and the
// keys held in the low and high halves of param3.
struct WindowMessage {
    // The ids cGZWin::HandleMessage (0x930a99) gives a handler slot; the mouse ids run from kMouseDown to
    // kMouseWheel, and the window classes that pass mouse messages on (cGZWinText) test that range.
    enum Id : uint32_t {
        kDestroy = 0x1,     // param1 the window
        kCommand = 0x3,     // slot 165
        kKeyChar = 0x4,     // slot 150: param1's low byte
        kKeyDown = 0x5,     // slot 151 (key, modifiers)
        kKeyUp = 0x6,       // slot 152 (key, modifiers)
        kMouseDown = 0x7,   // slot 155
        kMouseDownR = 0x8,  // slot 156
        kMouseDownM = 0x9,  // the middle button, by the 7/8 and 0xa/0xb pairs: no handler slot, and the
                            // window manager's event map (0x970fad) never produces it; RouteMouseMessage
                            // still treats it as a press
        kMouseUp = 0xa,     // slot 157
        kMouseUpR = 0xb,    // slot 158
        kMouseMove = 0xd,   // slot 159
        kMouseWheel = 0xe,  // slot 160
        kFocusLost = 0x10,  // slot 154: param1 the next window
        kFocusGained = 0x11, // slot 153: param1 the previous window
        kCaptureChanged = 0x12, // slot 161: the old and the new capture (cGZWinMgrBase::SetCapture)
        kMouseEnter = 0x13, // slot 162
        kMouseExit = 0x14,  // slot 163
        kTick = 0x1c,       // slot 164
    };

    uint32_t id;
    union {
        int32_t param1;
        void *object; // param1 as an object: the window of kDestroy, kFocusLost and kFocusGained; the draw state of
                      // the draw message (0x16)
    };
    union {
        int32_t param2;
        void *object2; // param2 as an object: the new capture window of kCaptureChanged
    };
    uint32_t param3;

    int16_t MouseX() const { return static_cast<int16_t>(param1); }
    int16_t MouseY() const { return static_cast<int16_t>(param2); }
    int16_t WheelDelta() const { return static_cast<int16_t>(param3); }
    uint16_t Keys() const { return static_cast<uint16_t>(param3 >> 16); }
};

static_assert(sizeof(WindowMessage) == sizeof(cGZMessage), "a window message is a cGZMessage");

// A window message travelling through cIGZMessageTarget::DoMessage under the target interface's type, and the window's
// view of what DoMessage receives. Only the pointer crosses: the window code reads and writes a message through
// WindowMessage alone, never through cGZMessage's fields. Tracked debt, deferred to a window-message lane: these 16
// bytes still go by several names (cGZMessage, WindowMessage, cIGZWinMgr::WinMessage, KeyEvent), and
// cGZWinText.size.cpp and cGZWinScrollbar2.size.cpp still cast between them directly; one shared type for all of
// them is a window-manager-wide change.
inline WindowMessage *AsWindowMessage(cGZMessage *message) { return reinterpret_cast<WindowMessage *>(message); }
inline cGZMessage *AsTargetMessage(WindowMessage *message) { return reinterpret_cast<cGZMessage *>(message); }

class cIGZWin : public cIGZMessageTarget {
public:
    static constexpr uint32_t kIid = 0x22ba0121;

    // What the child searches (slots 13, 16, 40, 41, 42, 44) are given: an object whose first virtual
    // method says whether a window matches.
    class WindowFilter {
    public:
        virtual bool Matches(ifaces::cIGZWin *window) = 0;
    };

    // Slot 128's callback: called with each property (in id order) and the caller's context; false stops.
    using PropertyVisitor = bool (*)(cIGZWin *window, uint32_t id, ifaces::cIGZVariant *value, void *context);

    // Slot 37's callback (cdecl): called with this window, the child's id, the child (or the child's interface
    // `iid`) and the caller's context; false counts as a failure but does not stop the walk.
    using ChildVisitor = bool (*)(cIGZWin *window, uint32_t id, void *child, void *context);

    // The state a draw of the tree carries (slots 102, 136..138). It is defined in src/gz/cGZWin.h, next to the
    // class that builds it: its members (a counted draw-context reference and a queue on the allocator service's
    // heap) need headers this interface does not, and the interface only passes it by pointer.
    struct WinDrawState;

    virtual bool Activate() = 0; // slot 4
    virtual bool Teardown() = 0; // slot 5
    virtual ifaces::cIGZWinMgr *GetWinMgr() = 0; // slot 6
    virtual bool AttachWinMgr(ifaces::cIGZWinMgr *winMgr) = 0; // slot 7
    virtual cIGZKeyboard *GetKeyboard() = 0; // slot 8
    virtual bool SetKeyboard(cIGZKeyboard *keyboard) = 0; // slot 9
    virtual ifaces::cIGZWin *GetMainWindow() = 0; // slot 10
    virtual ifaces::cIGZWin *GetParent() = 0; // slot 11
    virtual bool SetParent(ifaces::cIGZWin *parent) = 0; // slot 12
    virtual uint32_t CountChildrenMatching(WindowFilter *filter) = 0; // slot 13
    virtual uint32_t CountChildrenWithID(uint32_t id) = 0; // slot 14
    virtual uint32_t GetChildCount() = 0; // slot 15
    virtual uint32_t CountMatchingInTree(WindowFilter *filter) = 0; // slot 16
    virtual uint32_t CountWithIDInTree(uint32_t id) = 0; // slot 17
    virtual uint32_t GetDescendantCount() = 0; // slot 18
    virtual bool InsertChild(ifaces::cIGZWin *child) = 0; // slot 19
    virtual bool RemoveChild(ifaces::cIGZWin *child) = 0; // slot 20
    virtual bool DestroyWindow(ifaces::cIGZWin *window) = 0; // slot 21
    virtual bool RemoveAndDestroyChild(ifaces::cIGZWin *child) = 0; // slot 22
    virtual bool DestroyChildren() = 0; // slot 23
    virtual bool HasChildWithID(uint32_t id) = 0; // slot 24
    virtual bool HasChild(ifaces::cIGZWin *child) = 0; // slot 25
    virtual bool IsDescendantOf(ifaces::cIGZWin *ancestor) = 0; // slot 26
    virtual bool IsAncestorOf(ifaces::cIGZWin *window) = 0; // slot 27
    virtual bool BringToFront() = 0; // slot 28
    virtual bool MoveToEnd() = 0; // slot 29
    virtual bool BringChildToFrontByID(uint32_t id) = 0; // slot 30
    virtual bool BringChildToFront(ifaces::cIGZWin *child) = 0; // slot 31
    virtual bool MoveChildToEnd(ifaces::cIGZWin *child) = 0; // slot 32
    virtual bool MoveChildTowardStart(ifaces::cIGZWin *child) = 0; // slot 33
    virtual bool MoveChildTowardEnd(ifaces::cIGZWin *child) = 0; // slot 34
    virtual bool MoveNextTo(ifaces::cIGZWin *sibling, bool before) = 0; // slot 35
    virtual bool MoveChildNextTo(ifaces::cIGZWin *child, ifaces::cIGZWin *sibling, bool before) = 0; // slot 36
    virtual bool VisitChildren(uint32_t iid, ChildVisitor visitor, void *context) = 0; // slot 37
    virtual ifaces::cIGZWin *GetChildWindowFromID(uint32_t id) = 0; // slot 38
    virtual ifaces::cIGZWin *GetChildWindowFromIDRecursive(uint32_t id) = 0; // slot 39
    virtual ifaces::cIGZWin *FindChild(WindowFilter *filter) = 0; // slot 40
    virtual ifaces::cIGZWin *FindInTree(WindowFilter *filter) = 0; // slot 41
    virtual bool GetMatchingChildInterface(WindowFilter *filter, uint32_t iid, void **out) = 0; // slot 42
    virtual bool GetChildInterface(uint32_t id, uint32_t iid, void **out) = 0; // slot 43
    virtual bool GetMatchingInterfaceInTree(WindowFilter *filter, uint32_t iid, void **out) = 0; // slot 44
    virtual bool GetChildInterfaceRecursive(uint32_t id, uint32_t iid, void **out) = 0; // slot 45
    virtual ifaces::cIGZWin *WindowAtPoint(int32_t x, int32_t y) = 0; // slot 46
    virtual ifaces::cIGZWin *FindVisibleWindowAt(int32_t x, int32_t y) = 0; // slot 47
    virtual ifaces::cIGZWin *FindActiveWindowAt(int32_t x, int32_t y) = 0; // slot 48
    virtual int32_t GetWidth() = 0; // slot 49
    virtual int32_t GetHeight() = 0; // slot 50
    virtual int32_t GetLeft() = 0; // slot 51
    virtual int32_t GetTop() = 0; // slot 52
    virtual int32_t GetRight() = 0; // slot 53
    virtual int32_t GetBottom() = 0; // slot 54
    virtual void GetArea(int32_t *out) = 0; // slot 55
    virtual int32_t *GetAreaPtr() = 0; // slot 56
    virtual int32_t *GetAnchorAreaPtr() = 0; // slot 57
    virtual void GetScreenArea(int32_t *out) = 0; // slot 58
    virtual int32_t *GetScreenAreaPtr() = 0; // slot 59
    virtual void SetWidth(int32_t width) = 0; // slot 60
    virtual void SetHeight(int32_t height) = 0; // slot 61
    virtual void SetSize(int32_t width, int32_t height) = 0; // slot 62
    virtual void SetAreaRect(const int32_t *rect) = 0; // slot 63
    virtual void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) = 0; // slot 64
    virtual void SetAnchorArea(const int32_t *rect) = 0; // slot 65
    virtual void MoveTo(int32_t x, int32_t y) = 0; // slot 66
    virtual void MoveBy(int32_t dx, int32_t dy) = 0; // slot 67
    virtual bool FitRect(int32_t *rect, int32_t margin) = 0; // slot 68
    virtual void UpdateAnchors() = 0; // slot 69
    virtual void PlaceRelativeTo(ifaces::cIGZWin *other, uint32_t placement, int32_t dx, int32_t dy) = 0; // slot 70
    virtual bool IsAlignedWith(ifaces::cIGZWin *other, uint32_t mask) = 0; // slot 71
    virtual uint32_t GetAlignment(ifaces::cIGZWin *other) = 0; // slot 72
    virtual void FitToChildren(bool recurse, bool allowShrink) = 0; // slot 73
    virtual void ScreenToWindow(int32_t *x, int32_t *y) = 0; // slot 74
    virtual void AddOffset(int32_t *x, int32_t *y) = 0; // slot 75
    virtual bool ConvertPointTo(ifaces::cIGZWin *other, int32_t *x, int32_t *y) = 0; // slot 76
    virtual bool ContainsScreenPoint(int32_t x, int32_t y) = 0; // slot 77
    virtual uint32_t GetID() = 0; // slot 78
    virtual void SetID(uint32_t id) = 0; // slot 79
    virtual uint32_t GetStyle() = 0; // slot 80
    virtual bool SetStyle(uint32_t style) = 0; // slot 81
    virtual bool IsFlagSet(uint32_t mask) = 0; // slot 82
    virtual uint32_t SetFlag(uint32_t mask, uint32_t value) = 0; // slot 83
    virtual void SetVisible(uint32_t visible) = 0; // slot 84
    virtual void Hide() = 0; // slot 85
    virtual bool IsVisible() = 0; // slot 86
    virtual bool IsVisibleInTree() = 0; // slot 87
    virtual bool IsEnabled() = 0; // slot 88
    virtual cIGZString *GetCaption() = 0; // slot 89
    virtual bool SetCaption(const cIGZString *text) = 0; // slot 90
    virtual uint32_t GetKey() = 0; // slot 91
    virtual void SetKey(uint32_t key) = 0; // slot 92
    virtual bool HasKey(uint32_t lo, uint32_t hi) = 0; // slot 93
    virtual uint32_t PackKey(uint32_t lo, uint32_t hi) = 0; // slot 94
    virtual ifaces::cIGZWin *FindChildWithKey(uint32_t lo, uint32_t hi) = 0; // slot 95
    virtual bool RouteMouseMessage(WindowMessage *message) = 0; // slot 96
    virtual void UpdateCursor() = 0; // slot 97
    virtual void SetCursor(cIGZCursor *cursor, bool apply) = 0; // slot 98
    virtual void SetUserData(uint32_t value) = 0; // slot 99
    virtual uint32_t GetUserData() = 0; // slot 100
    virtual bool Draw() = 0; // slot 101
    virtual bool DrawTree() = 0; // slot 102
    virtual void UpdateScreenArea() = 0; // slot 103
    virtual void SetNeedsRedraw() = 0; // slot 104
    virtual void Invalidate() = 0; // slot 105
    virtual cIGZDrawContext *GetDrawContext() = 0; // slot 106
    virtual cIGZBuffer *GetTargetBuffer() = 0; // slot 107
    virtual void UpdateClip() = 0; // slot 108
    virtual void UpdateClipInTree() = 0; // slot 109
    virtual void UpdateLocalArea() = 0; // slot 110
    virtual void UpdateLocalAreaInTree() = 0; // slot 111
    virtual int32_t *GetLocalAreaPtr() = 0; // slot 112
    virtual bool SetActiveChain(bool on) = 0; // slot 113
    virtual cIGZBuffer *GetBuffer() = 0; // slot 114
    virtual bool GetBackgroundColorValue(uint32_t *out) = 0; // slot 115
    virtual uint32_t GetNativeBackgroundColor() = 0; // slot 116
    virtual void GetBackgroundRGB(uint8_t *red, uint8_t *green, uint8_t *blue) = 0; // slot 117
    virtual bool SetBackgroundColorValue(uint32_t color) = 0; // slot 118
    virtual void SetNativeBackgroundColor(uint32_t native) = 0; // slot 119
    virtual void SetBackgroundColor(uint8_t red, uint8_t green, uint8_t blue) = 0; // slot 120
    virtual uint32_t ConvertRGBToNative(uint8_t red, uint8_t green, uint8_t blue) = 0; // slot 121
    virtual void SetDelays(uint32_t first, uint32_t second) = 0; // slot 122
    virtual void GetDelays(uint32_t *first, uint32_t *second) = 0; // slot 123
    virtual void SetTag(uint32_t tag) = 0; // slot 124
    virtual void GetTag(uint32_t *out) = 0; // slot 125
    virtual bool GetProperty(uint32_t id, ifaces::cIGZVariant **out) = 0; // slot 126
    virtual bool SetProperty(uint32_t id, ifaces::cIGZVariant *value) = 0; // slot 127
    virtual bool VisitProperties(PropertyVisitor visitor, void *context) = 0; // slot 128
    virtual bool AddMessageHook(ifaces::cIGZWinMessageFilter *hook) = 0; // slot 129
    virtual bool RemoveMessageHook(ifaces::cIGZWinMessageFilter *hook) = 0; // slot 130
    virtual void SetSizeFrom(const int32_t *size) = 0; // slot 131
    virtual void CenterIn(const int32_t *rect) = 0; // slot 132
    virtual void CenterInOptional(const int32_t *rect) = 0; // slot 133
    virtual bool ContainsPoint(uint32_t x, uint32_t y) = 0; // slot 134
    virtual bool ContainsParentPoint(int32_t x, int32_t y) = 0; // slot 135
    virtual bool DrawWindow(WinDrawState *state) = 0; // slot 136
    virtual bool DrawBuffer(WinDrawState *state) = 0; // slot 137
    virtual bool DrawTreeInto(WinDrawState *state) = 0; // slot 138
    virtual bool NeedsRedraw() = 0; // slot 139
    virtual void SetBackgroundColorRaw(uint32_t color) = 0; // slot 140
    virtual uint32_t GetBackgroundColorRaw() = 0; // slot 141
    virtual uint32_t GetBackgroundColor() = 0; // slot 142
    virtual uint32_t ColorFromRGB(uint32_t color) = 0; // slot 143
    virtual uint32_t ColorToRGB(uint32_t native) = 0; // slot 144
    virtual cIGZUnknown *GetOwner() = 0; // slot 145
    virtual void SetOwner(cIGZUnknown *owner) = 0; // slot 146
    virtual bool OwnerHandles(WindowMessage *message) = 0; // slot 147
    virtual bool CallMessageHooks(WindowMessage *message) = 0; // slot 148
    virtual bool HandleMessage(WindowMessage *message) = 0; // slot 149
    virtual bool OnKeyChar(uint8_t ch) = 0; // slot 150
    virtual bool OnKeyDown(uint32_t key, uint32_t modifiers) = 0; // slot 151
    virtual bool OnKeyUp(uint32_t key, uint32_t modifiers) = 0; // slot 152
    virtual bool OnFocusGained(ifaces::cIGZWin *previous) = 0; // slot 153
    virtual bool OnFocusLost(ifaces::cIGZWin *next) = 0; // slot 154
    virtual bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) = 0; // slot 155
    virtual bool OnMouseDownR(int32_t x, int32_t y, uint32_t keys) = 0; // slot 156
    virtual bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) = 0; // slot 157
    virtual bool OnMouseUpR(int32_t x, int32_t y, uint32_t keys) = 0; // slot 158
    virtual bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) = 0; // slot 159
    virtual bool OnMouseWheel(int32_t x, int32_t y, uint32_t keys, int32_t delta) = 0; // slot 160
    virtual bool OnCaptureChanged(ifaces::cIGZWin *oldCapture, ifaces::cIGZWin *newCapture) = 0; // slot 161
    virtual bool OnMouseEnter(uint32_t keys) = 0; // slot 162
    virtual bool OnMouseExit(uint32_t keys) = 0; // slot 163
    virtual bool OnTick(uint32_t param1) = 0; // slot 164
    virtual bool OnCommand(uint32_t param1, uint32_t param2) = 0; // slot 165
    virtual bool SendWindowMessage(ifaces::cIGZWin *target, uint32_t message, uint32_t param1, uint32_t param2, uint32_t param3) = 0; // slot 166
    virtual bool SendMessageStruct(ifaces::cIGZWin *target, WindowMessage *message) = 0; // slot 167
    virtual bool PostWindowMessage(ifaces::cIGZWin *target, uint32_t message, uint32_t param1, uint32_t param2, uint32_t param3) = 0; // slot 168
    virtual bool PostMessageStruct(ifaces::cIGZWin *target, WindowMessage *message) = 0; // slot 169
    virtual ~cIGZWin() = default; // slot 170 (the deleting destructor)
    virtual bool IsBufferPixelTransparent(int32_t x, int32_t y) = 0; // slot 171
    virtual bool CreateBuffer(int32_t width, int32_t height) = 0; // slot 172
};
