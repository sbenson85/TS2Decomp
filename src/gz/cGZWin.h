#pragma once
#include <bit>
#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <vector>

#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"

class cIGZCursorManager;

// The state a draw of the tree carries (slots 102, 136..138; 0x14 bytes, all zero to start): the draw context
// being drawn into (counted, its transform and state pushed while it is the target) and the self-drawing
// windows queued to be drawn after the tree they sit in.
struct cIGZWin::WinDrawState {
    WinDrawState() = default;
    ~WinDrawState(); // 0x930121: the target let go, then the queue freed
    WinDrawState(const WinDrawState &) = delete;
    WinDrawState &operator=(const WinDrawState &) = delete;

    // Not inlined into their callers (as the original's are not): tests stand in for them there.
    __declspec(noinline) void SetTarget(cIGZDrawContext *context); // 0x93285b
    __declspec(noinline) void Queue(ifaces::cIGZWin *window);      // 0x9301dc
    __declspec(noinline) void DrawQueuedFrom(uint32_t first);      // 0x930e20 (speed-built): draws the windows from `first` on, drops them

    cRZAutoRefCount<cIGZDrawContext> target;
    std::vector<ifaces::cIGZWin *, GZServiceAllocator<ifaces::cIGZWin *>> queued; // on the allocator service's heap
    uint32_t queuedCount = 0;
};

// cGZWin: the base class of the game's UI windows and widgets (a tree of windows with flags, rectangles,
// children and message handling). It implements cIGZWin (src/gz/cIGZWin.h), and through it cIGZMessageTarget and
// cIGZUnknown, all at +0; its vtable is 0xe52f54 (173 slots). The object is 0xf8 bytes.
//
// A slot body that calls another slot on its own window calls it virtually, as the original does, so a derived
// window's override runs; where the original calls cGZWin's own body directly, the call is qualified.
//
// Slot numbers are for the vtable 0xe52f54. RVAs are 1.18.0.187.
class cGZWin : public cIGZWin {
public:
    static constexpr uint32_t kVTable = 0xe52f54;
    static const void *OwnVTable(); // ours: the word our constructor stores

    // Bits of mFlags whose meaning is known (slots 82 and 83 read and write them).
    static constexpr uint32_t kFlagVisible = 0x1;          // slots 84, 85
    static constexpr uint32_t kFlagEnabled = 0x2;          // slot 88: takes input; controls draw greyed without it
    static constexpr uint32_t kFlagBlended = 0x4;          // drawn blended into what is under it
    static constexpr uint32_t kFlagTinted = 0x8;           // drawn tinted by mTag's colour
    static constexpr uint32_t kFlagAnchorRight = 0x10;     // keeps its distance from the parent's right edge
    static constexpr uint32_t kFlagFades = 0x20;           // shown and hidden by fading (its own buffer)
    static constexpr uint32_t kFlagBufferAlpha = 0x40;     // its buffer's alpha is premultiplied; hit tests read it
    static constexpr uint32_t kFlagChildrenOnly = 0x80;    // draws nothing itself; only its children take hits
    static constexpr uint32_t kFlagDragging = 0x400;       // window is being dragged by the mouse (cGZWinMsgBox)
    static constexpr uint32_t kFlagRaisable = 0x800;       // may be brought to the front of its siblings
    static constexpr uint32_t kFlagTimerWindow = 0x2000;   // registered with the manager's timer (Teardown removes it)
    static constexpr uint32_t kFlagActivated = 0x4000;     // set by Activate, cleared by Teardown
    static constexpr uint32_t kFlagCanFocus = 0x8000;      // the manager gives it the focus (0x9734cb); labels clear it
    static constexpr uint32_t kFlagOwnBuffer = 0x10000;    // draws into a buffer of its own (slot 113)
    static constexpr uint32_t kFlagTransparent = 0x20000;  // its own buffer is drawn with a transparent colour key
    static constexpr uint32_t kFlagClearBuffer = 0x40000;  // its own buffer is cleared before each draw
    static constexpr uint32_t kFlagHitOpaqueOnly = 0x80000; // only the buffer's opaque pixels take hits
    static constexpr uint32_t kFlagCutOut = 0x100000;      // drawn unblended, pixels under half alpha dropped
    static constexpr uint32_t kFlagIgnoresMouse = 0x200000; // passed over when finding the window under the mouse
    static constexpr uint32_t kFlagBufferDrawn = 0x400000; // its own buffer holds a drawn frame (cleared when shown or hidden)
    static constexpr uint32_t kFlagAnchorBottom = 0x800000; // keeps its distance from the parent's bottom edge
    static constexpr uint32_t kFlagStretchHeight = 0x1000000; // its bottom edge alone keeps to the parent's bottom
    static constexpr uint32_t kFlagStretchWidth = 0x2000000;  // its right edge alone keeps to the parent's right
    static constexpr uint32_t kFlagDrawsItself = 0x8000000; // drawn on its own, not composited into its parent
    static constexpr uint32_t kAnchorFlags = kFlagAnchorRight | kFlagAnchorBottom | kFlagStretchHeight | kFlagStretchWidth;
    // The flags a new window starts with: visible, enabled, raisable, can focus, and 0x100 (meaning not known yet).
    static constexpr uint32_t kInitialFlags = kFlagVisible | kFlagEnabled | 0x100 | kFlagRaisable | kFlagCanFocus;
    static constexpr uint32_t kNoTag = 0xffffffffu;        // mTag of a window that has none (slots 124, 125)

    // The fade properties (slot 127; FadeTo sets them, StepFade reads them): the alpha faded from, the clock() at
    // the start and the duration in clock ticks (negative: fading out; 0 once done). kNoFadeOutProperty marks a
    // window that hides without fading out (SetActiveChain; the fade window carries it).
    static constexpr uint32_t kFadeAlphaProperty = 0xe6e998fb;
    static constexpr uint32_t kFadeStartProperty = 0xe6e998fc;
    static constexpr uint32_t kFadeDurationProperty = 0xe6e998fd;
    static constexpr uint32_t kNoFadeOutProperty = 0xe6e998fe;

    // The child windows (0xc bytes, created by the constructor). While a walk of the children holds it
    // (LockChildren/UnlockChildren), a change to the child list builds a new block and leaves this one to the
    // walkers; the last walker to unlock a block that is no longer current releases its windows and frees it.
    struct ChildList {
        std::list<ifaces::cIGZWin *> windows;
        uint32_t lockCount;
    };

    using MessageHook = cRZAutoRefCount<ifaces::cIGZWinMessageFilter>;

    // ---- life cycle ----
    // 0x92f60e: the COM class factory (cGZWinCOMDirector's class table); null when the allocation fails.
    static cGZWin *__cdecl Create();

    cGZWin();                                                               // 0x92ff2a: registered with the cached window manager
    cGZWin(ifaces::cIGZWinMgr *winMgr, cIGZKeyboard *keyboard);             // 0x92fded: registered with the given window manager
    ~cGZWin() override; // 0x930094 (deleting: slot 170, 0x93016d): the children, Teardown, then unregistered
    cGZWin(const cGZWin &) = delete;
    cGZWin &operator=(const cGZWin &) = delete;

    ifaces::cIGZWinMgr *mWinMgr;                           // +0x04 the window manager (slot 6; set by slot 7)
    cIGZKeyboard *mKeyboard;                               // +0x08 the manager's keyboard (slots 8 and 9)
    uint32_t mRefCount;                                    // +0x0c
    uint32_t mID;                                          // +0x10 slots 78 and 79
    int32_t mAnchorArea[4];                                // +0x14 left, top, right, bottom (slots 57 and 65)
    int32_t mScreenArea[4];                                // +0x24 the area in screen coordinates (slots 58, 59, 75)
    int32_t mLocalArea[4];                                 // +0x34 {0, 0, width, height} (slot 112)
    int32_t mClipArea[4];                                  // +0x44 the visible part, kept by slot 110 (not set by the constructor)
    ChildList *mChildren;                                  // +0x54
    ifaces::cIGZWin *mParent;                              // +0x58 slot 11
    uint32_t mUserData;                                    // +0x5c slots 99 and 100
    cRZString mCaption;                                    // +0x60 slots 89 and 90
    cIGZBuffer *mBuffer;                                   // +0x80 the offscreen drawing buffer (slots 114, 172)
    cIGZBuffer *mTargetBuffer;                             // +0x84 the buffer drawn into (slots 107, 108); null: the screen's
    cIGZDrawContext *mDrawContext;                         // +0x88 that buffer's draw context (slots 106, 108)
    bool mNeedsRedraw;                                     // +0x8c true at construction (slots 104, 139)
    bool mDrawsIntoWindowBuffer;                           // +0x8d a window's buffer rather than the screen's (slot 108)
    bool mDescendantRootChanged;                           // +0x8e true at construction: a self-drawing descendant changed (MarkTreeDirty)
    cIGZCursor *mCursor;                                   // +0x90 the cursor manager's cursor (slots 97 and 98)
    cIGZUnknown *mOwner;                                   // +0x94 a counted object (slots 145, 146, 147)
    std::map<uint32_t, ifaces::cIGZVariant *> mProperties; // +0x98 slots 126, 127, 128; each value counted
    std::list<MessageHook> mMessageHooks;                  // +0xa0 slots 129, 130, 148
    std::list<MessageHook> mRemovedHooks;                  // +0xa8 hooks removed while they are being called
    bool mCallingHooks;                                    // +0xb0
    uint32_t mDelays[2];                                   // +0xb4 two times in milliseconds, 500 each (slots 122, 123)
    uint32_t mKey;                                         // +0xbc PackKey of two values (slots 91, 92, 93)
    int32_t mDragOrigin[2];                                // +0xc0 drag anchor point (SetDragOrigin, 0x933f49)
    int32_t mArea[4];                                      // +0xc8 left, top, right, bottom in the parent
    int32_t mBufferArea[4];                                // +0xd8 the area drawn from the buffer
    uint32_t mFlags;                                       // +0xe8 0x8903 at construction (slots 82, 83)
    uint32_t mStyle;                                       // +0xec slots 80 and 81
    uint32_t mTag;                                         // +0xf0 -1 at construction (slots 124, 125)
    uint32_t mBackgroundColor;                             // +0xf4 0x00rrggbb (slots 115..120, 140..142)

    // ---- reference counting ----
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x9325d8: cIGZUnknown, cIGZWin, cIGZMessageTarget
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1 (folded, 0x15e520)
    uint32_t Release() override;                             // slot 2, 0x932619

    // ---- life cycle ----
    bool Activate() override;                          // slot 4, 0x9317d9: sets flag 0x4000 and updates the tree once
    bool Teardown() override;                          // slot 5, 0x9330c1: undoes Activate and drops hooks, owner and properties
    ifaces::cIGZWinMgr *GetWinMgr() override { return mWinMgr; } // slot 6 (folded, 0x147a30)
    bool AttachWinMgr(ifaces::cIGZWinMgr *winMgr) override; // slot 7 (0x9330ab jumps to 0x933fb1)
    void SetActivated(uint32_t value); // 0x933f35: flag 0x4000 through slot 83
    bool IsActivated();                // 0x933b29: flag 0x4000 through slot 82
    void SetDragOrigin(int32_t x, int32_t y); // 0x933f49: stores the mouse drag anchor point (+0xc0/+0xc4)

    // ---- the manager and its services ----
    cIGZKeyboard *GetKeyboard() override { return mKeyboard; }         // slot 8 (folded, 0x46390)
    bool SetKeyboard(cIGZKeyboard *keyboard) override;                 // slot 9, 0x932f42
    ifaces::cIGZWin *GetMainWindow() override;                                  // slot 10, 0x93175b
    bool DestroyWindow(ifaces::cIGZWin *window) override;              // slot 21, 0x93061f
    ifaces::cIGZWin *WindowAtPoint(int32_t x, int32_t y) override;     // slot 46, 0x9317c4
    bool PostMessageStruct(ifaces::cIGZWin *target, WindowMessage *message) override; // slot 169, 0x9321eb
    bool PostWindowMessage(ifaces::cIGZWin *target, uint32_t message, uint32_t param1, uint32_t param2,
                           uint32_t param3) override;                   // slot 168, 0x932200
    bool SendWindowMessage(ifaces::cIGZWin *target, uint32_t message, uint32_t param1, uint32_t param2,
                           uint32_t param3) override;                   // slot 166, 0x9328cd: slot 167's bool
    bool SendMessageStruct(ifaces::cIGZWin *target, WindowMessage *message) override; // slot 167, 0x9328ab
    bool HasCapture();                                        // 0x930f07
    bool ReleaseCapture();                                    // 0x930f61
    bool SetCapture();                                        // 0x930f6d
    ifaces::cIGZWin *GetFocus();                              // 0x931743
    cIGZCursorManager *GetCursorManager();                    // 0x93169b
    void TakeFocus();                                         // 0x932ee3
    bool SetFocusTo(ifaces::cIGZWin *window);                 // 0x932ef2: only a registered window
    bool DestroyFromMessage(ifaces::cIGZWin *window, uint32_t unused); // 0x930f19: message 1

    // ---- messages ----
    bool DoMessage(cGZMessage *message) override;             // slot 3, 0x930c91: the hooks, then HandleMessage
    bool RouteMouseMessage(WindowMessage *message) override;           // slot 96, 0x932462
    bool OwnerHandles(WindowMessage *message) override;                // slot 147, 0x93018f
    bool HandleMessage(WindowMessage *message) override;               // slot 149, 0x930a99
    // The handlers HandleMessage calls (slots 150..165): none handles its message here.
    bool OnKeyChar(uint8_t) override { return false; }                              // slot 150 (folded, 0x18a7a0)
    bool OnKeyDown(uint32_t, uint32_t) override { return false; }                   // slot 151 (folded, 0x1474b0)
    bool OnKeyUp(uint32_t, uint32_t) override { return false; }                     // slot 152 (folded, 0x1474b0)
    bool OnFocusGained(ifaces::cIGZWin *previous) override;                         // slot 153, 0x930f25
    bool OnFocusLost(ifaces::cIGZWin *) override { return false; }                  // slot 154 (folded, 0x18a7a0)
    bool OnMouseDown(int32_t, int32_t, uint32_t) override { return false; }         // slot 155 (folded, 0x1474a0)
    bool OnMouseDownR(int32_t, int32_t, uint32_t) override { return false; }        // slot 156 (folded, 0x1474a0)
    bool OnMouseUp(int32_t, int32_t, uint32_t) override { return false; }           // slot 157 (folded, 0x1474a0)
    bool OnMouseUpR(int32_t, int32_t, uint32_t) override { return false; }          // slot 158 (folded, 0x1474a0)
    bool OnMouseMove(int32_t, int32_t, uint32_t) override { return false; }         // slot 159 (folded, 0x1474a0)
    bool OnMouseWheel(int32_t, int32_t, uint32_t, int32_t) override { return false; } // slot 160 (folded, 0x147110)
    bool OnCaptureChanged(ifaces::cIGZWin *, ifaces::cIGZWin *) override { return false; } // slot 161 (folded, 0x1474b0)
    bool OnMouseEnter(uint32_t) override { return false; }                          // slot 162 (folded, 0x18a7a0)
    bool OnMouseExit(uint32_t) override { return false; }                           // slot 163 (folded, 0x18a7a0)
    bool OnTick(uint32_t) override { return false; }                                // slot 164 (folded, 0x18a7a0)
    bool OnCommand(uint32_t, uint32_t) override { return false; }                   // slot 165 (folded, 0x1474b0)

    // ---- children ----
    ChildList *LockChildren();               // 0x933c35
    void UnlockChildren(ChildList *block);   // 0x933fea
    bool IsWindowRegistered(ifaces::cIGZWin *window); // 0x931c2c
    ifaces::cIGZWin *GetParent() override { return mParent; }         // slot 11 (folded, 0x1dff70)
    uint32_t CountChildrenMatching(WindowFilter *filter) override;    // slot 13, 0x931252
    uint32_t CountChildrenWithID(uint32_t id) override;               // slot 14, 0x9312aa
    uint32_t GetChildCount() override;                                // slot 15, 0x9312f7
    uint32_t CountMatchingInTree(WindowFilter *filter) override;      // slot 16, 0x931310
    uint32_t CountWithIDInTree(uint32_t id) override;                 // slot 17, 0x931370
    uint32_t GetDescendantCount() override;                           // slot 18, 0x9313c7
    bool DestroyChildren() override;                                  // slot 23, 0x930676
    bool HasChildWithID(uint32_t id) override;                        // slot 24, 0x9306ba
    bool HasChild(ifaces::cIGZWin *child) override;                   // slot 25, 0x930704
    bool IsDescendantOf(ifaces::cIGZWin *ancestor) override;          // slot 26, 0x931c10 (0x931c18): `ancestor` among the parents
    bool IsAncestorOf(ifaces::cIGZWin *window) override;              // slot 27, 0x931bbf
    bool BringChildToFrontByID(uint32_t id) override;                 // slot 30, 0x9308de
    ifaces::cIGZWin *GetChildWindowFromID(uint32_t id) override;      // slot 38, 0x9314f0
    ifaces::cIGZWin *GetChildWindowFromIDRecursive(uint32_t id) override; // slot 39, 0x931546
    ifaces::cIGZWin *FindChild(WindowFilter *filter) override;        // slot 40, 0x931405
    ifaces::cIGZWin *FindInTree(WindowFilter *filter) override;       // slot 41, 0x93162a
    bool GetMatchingChildInterface(WindowFilter *filter, uint32_t iid, void **out) override;  // slot 42, 0x9311be
    bool GetMatchingInterfaceInTree(WindowFilter *filter, uint32_t iid, void **out) override; // slot 44, 0x931208
    ifaces::cIGZWin *FindVisibleWindowAt(int32_t x, int32_t y) override; // slot 47, 0x9315a7
    ifaces::cIGZWin *FindActiveWindowAt(int32_t x, int32_t y) override;  // slot 48, 0x931458
    ifaces::cIGZWin *FindChildWithKey(uint32_t lo, uint32_t hi) override; // slot 95, 0x9319f9
    ChildList *WritableChildren();                           // 0x933c3c: the list, copied first while it is locked
    bool InsertChild(ifaces::cIGZWin *child) override;       // slot 19 (0x93061a jumps to 0x9334c2): at the front
    bool RemoveChild(ifaces::cIGZWin *child) override;       // slot 20 (0x9307cc jumps to 0x93369f)
    bool SetParent(ifaces::cIGZWin *parent) override;        // slot 12, 0x932ff7
    bool RemoveAndDestroyChild(ifaces::cIGZWin *child) override; // slot 22, 0x930627
    bool BringToFront() override;                            // slot 28, 0x9325c5
    bool MoveToEnd() override;                               // slot 29, 0x9328fe
    bool BringChildToFront(ifaces::cIGZWin *child) override; // slot 31, 0x9308f9
    bool MoveChildToEnd(ifaces::cIGZWin *child) override;    // slot 32, 0x93087e
    bool MoveChildTowardStart(ifaces::cIGZWin *child) override; // slot 33, 0x930828
    bool MoveChildTowardEnd(ifaces::cIGZWin *child) override;   // slot 34, 0x9307d1
    bool MoveNextTo(ifaces::cIGZWin *sibling, bool before) override; // slot 35, 0x931c72
    bool MoveChildNextTo(ifaces::cIGZWin *child, ifaces::cIGZWin *sibling, bool before) override; // slot 36, 0x930753
    bool VisitChildren(uint32_t iid, ChildVisitor visitor, void *context) override; // slot 37, 0x930cff
    bool GetChildInterface(uint32_t id, uint32_t iid, void **out) override;          // slot 43, 0x9311e3
    bool GetChildInterfaceRecursive(uint32_t id, uint32_t iid, void **out) override; // slot 45, 0x93122d

    // ---- geometry ----
    int32_t GetWidth() override;                         // slot 49, 0x9317b7
    int32_t GetHeight() override;                        // slot 50, 0x93174e
    int32_t GetLeft() override { return mArea[0]; }      // slot 51 (folded, 0x7108a0)
    int32_t GetTop() override { return mArea[1]; }       // slot 52 (folded, 0x9317b0)
    int32_t GetRight() override { return mArea[2]; }     // slot 53 (folded, 0x142860)
    int32_t GetBottom() override { return mArea[3]; }    // slot 54 (folded, 0x4e5d90)
    void GetArea(int32_t *out) override;                 // slot 55, 0x931197
    int32_t *GetAreaPtr() override { return mArea; }     // slot 56 (folded, 0x931190)
    int32_t *GetAnchorAreaPtr() override { return mAnchorArea; } // slot 57 (folded, 0x23e5c0)
    void GetScreenArea(int32_t *out) override;           // slot 58, 0x9311ac
    int32_t *GetScreenAreaPtr() override { return mScreenArea; } // slot 59 (folded, 0x2441e0)
    void SetWidth(int32_t width) override;               // slot 60, 0x933084
    void SetHeight(int32_t height) override;             // slot 61, 0x932f1b
    void SetSize(int32_t width, int32_t height) override; // slot 62, 0x933059
    void SetAreaRect(const int32_t *rect) override;      // slot 63, 0x62ab36
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // slot 64, 0x932914
    void SetAnchorArea(const int32_t *rect) override;    // slot 65, 0x932f82
    void ApplyAnchors();                                 // 0x933d91: the anchor area against the parent's size
    void MoveTo(int32_t x, int32_t y) override;          // slot 66, 0x930f79
    void MoveBy(int32_t dx, int32_t dy) override;        // slot 67, 0x930fae
    bool FitRect(int32_t *rect, int32_t margin) override; // slot 68, 0x930e70
    void UpdateAnchors() override;                       // slot 69, 0x9332bd
    // Slots 70..72: `placement` / `mask` bits against the other window's screen area: 1 top to top, 2 bottom to
    // bottom, 4 top to bottom, 8 bottom to top, 0x10 left to left, 0x20 right to right, 0x40 left to right, 0x80
    // right to left; 0x100 centred (on the axes no edge bit names, or both when none does).
    void PlaceRelativeTo(ifaces::cIGZWin *other, uint32_t placement, int32_t dx, int32_t dy) override; // slot 70, 0x9301f3
    bool IsAlignedWith(ifaces::cIGZWin *other, uint32_t mask) override; // slot 71, 0x931892
    uint32_t GetAlignment(ifaces::cIGZWin *other) override;             // slot 72, 0x930fe5
    void FitToChildren(bool recurse, bool allowShrink) override; // slot 73, 0x9326b9
    void ScreenToWindow(int32_t *x, int32_t *y) override; // slot 74, 0x93282a
    void AddOffset(int32_t *x, int32_t *y) override;     // slot 75, 0x933327
    bool ConvertPointTo(ifaces::cIGZWin *other, int32_t *x, int32_t *y) override; // slot 76, 0x93333c
    bool ContainsScreenPoint(int32_t x, int32_t y) override; // slot 77, 0x931a81
    void UpdateScreenArea() override;                    // slot 103, 0x930463
    void UpdateLocalArea() override;                     // slot 110, 0x932a20
    void UpdateLocalAreaInTree() override;               // slot 111, 0x932a6d
    int32_t *GetLocalAreaPtr() override { return mLocalArea; } // slot 112 (folded, 0x49d5c0)
    bool UpdateBufferArea();                             // 0x933c9e: the area in the coordinates of the buffer drawn into
    void SetSizeFrom(const int32_t *size) override;      // slot 131, 0x933045
    void CenterIn(const int32_t *rect) override;         // slot 132, 0x93050e
    void CenterInOptional(const int32_t *rect) override; // slot 133, 0x93057f: CenterIn, nothing for null
    bool ContainsPoint(uint32_t x, uint32_t y) override; // slot 134, 0x931a9c
    bool ContainsParentPoint(int32_t x, int32_t y) override; // slot 135, 0x931a60

    // ---- identity, flags and state ----
    uint32_t GetID() override { return mID; }            // slot 78 (folded, 0x149cf0)
    void SetID(uint32_t id) override { mID = id; }       // slot 79 (folded, 0x1eeb80)
    uint32_t GetStyle() override { return mStyle; }      // slot 80 (folded, 0x249080)
    bool SetStyle(uint32_t style) override;              // slot 81 (folded, 0x4799d0)
    bool IsFlagSet(uint32_t mask) override;              // slot 82, 0x931733
    uint32_t SetFlag(uint32_t mask, uint32_t value) override; // slot 83, 0x932c88
    void SetVisible(uint32_t visible) override;          // slot 84, 0x9330b0
    void Hide() override;                                // slot 85, 0x9317cc
    bool IsVisible() override;                           // slot 86, 0x931b8c
    bool IsVisibleInTree() override;                     // slot 87, 0x931b97
    bool IsEnabled() override;                           // slot 88, 0x931a55
    cIGZString *GetCaption() override;                   // slot 89 (folded, 0x208280)
    bool SetCaption(const cIGZString *text) override;          // slot 90, 0x932bdd
    uint32_t GetKey() override { return mKey; }          // slot 91 (folded, 0x24bdb0)
    void SetKey(uint32_t key) override { mKey = key; }   // slot 92 (folded, 0x3af6b0)
    bool HasKey(uint32_t lo, uint32_t hi) override;      // slot 93, 0x9305fa
    uint32_t PackKey(uint32_t lo, uint32_t hi) override; // slot 94, 0x931c61: the low half of `lo` under `hi`
    void UpdateCursor() override;                        // slot 97, 0x93328a
    void SetCursor(cIGZCursor *cursor, bool apply) override; // slot 98, 0x932be5
    void SetUserData(uint32_t value) override { mUserData = value; } // slot 99 (folded, 0x230ec0)
    uint32_t GetUserData() override { return mUserData; }            // slot 100 (folded, 0x229b60)
    // The same word is the focus fallback: the window that takes the focus when this one gives it up (SetParent seeds
    // it with the parent) and that the controls pass their key messages on to. Scripts store an integer there.
    ifaces::cIGZWin *FocusFallback() const
    {
        return std::bit_cast<ifaces::cIGZWin *>(mUserData); // the word is the address (Win32: 32 bits)
    }
    void SetFocusFallback(ifaces::cIGZWin *window)
    {
        mUserData = std::bit_cast<uint32_t>(window);
    }
    void SetDelays(uint32_t first, uint32_t second) override;   // slot 122, 0x932c01
    void GetDelays(uint32_t *first, uint32_t *second) override; // slot 123, 0x9316a6
    void SetTag(uint32_t tag) override;                  // slot 124, 0x933038
    void GetTag(uint32_t *out) override;                 // slot 125, 0x931792
    cIGZUnknown *GetOwner() override { return mOwner; }  // slot 145 (folded, 0x24bde0)
    void SetOwner(cIGZUnknown *owner) override;          // slot 146, 0x932f51
    // The helpers below are not inlined into their callers (as the original's are not): tests stand in for them there.
    __declspec(noinline) bool SetActiveInChildren(bool on); // 0x9335b5: the children's active chains (flag 0x10000) on or off
    bool ApplyBufferTransparency(bool on);      // 0x933f60 (speed-built): the UI defaults' transparent colour

    // ---- fades (flag 0x20; the alpha, start clock and duration in properties 0xe6e998fb..fd) ----
    __declspec(noinline) bool IsFading();       // 0x9339e8
    __declspec(noinline) void StepFade();       // 0x933806: the buffer's alpha for the time since the start
    __declspec(noinline) void FadeTo(uint8_t alpha, int32_t duration); // 0x933e31: from `alpha`, over `duration` ms (negative: down)
    __declspec(noinline) bool BeginFadeFrom(ifaces::cIGZWin *source); // 0x933184: takes the source's place and buffer, fades out

    // ---- drawing ----
    bool Draw() override { return true; }                // slot 101 (folded, 0x144910): nothing of its own to draw
    bool DrawTree() override;                            // slot 102, 0x931cfc
    void SetNeedsRedraw() override;                      // slot 104, 0x931862
    void Invalidate() override;                          // slot 105, 0x93186a
    void InvalidateParents();                            // 0x931819: up to the first hidden or self-drawing parent
    static void MarkTreeDirty(ifaces::cIGZWin *window);  // 0x933c85 (cdecl): mDescendantRootChanged up the parents
    cIGZDrawContext *GetDrawContext() override { return mDrawContext; } // slot 106 (folded, 0x231570)
    cIGZBuffer *GetTargetBuffer() override { return mTargetBuffer; }    // slot 107 (folded, 0x238f10)
    void UpdateClip() override;                          // slot 108, 0x932aa9
    void UpdateClipInTree() override;                    // slot 109, 0x932ba1
    bool SetActiveChain(bool on) override;               // slot 113, 0x932231: an own buffer (flag 0x10000) made or dropped
    cIGZBuffer *GetBuffer() override { return mBuffer; } // slot 114 (folded, 0x239670)
    bool DrawWindow(WinDrawState *state) override;       // slot 136, 0x931d2c
    bool DrawBuffer(WinDrawState *state) override;       // slot 137, 0x932041: the own buffer into the parent's context
    bool DrawTreeInto(WinDrawState *state) override;     // slot 138, 0x931ca0 (cGZWinSlots.cpp, speed-built)
    bool NeedsRedraw() override { return mNeedsRedraw; } // slot 139 (folded, 0x418b70)
    __declspec(noinline) bool QueueDirtyDescendants(WinDrawState *state); // 0x9333ca: queues the self-drawing windows below
    __declspec(noinline) bool ClearBuffer();    // 0x933a37: the own buffer cleared (transparent or colour 0)
    bool IsBufferPixelTransparent(int32_t x, int32_t y) override; // slot 171, 0x933b37
    bool CreateBuffer(int32_t width, int32_t height) override;    // slot 172, 0x933728

    // ---- colours ----
    bool GetBackgroundColorValue(uint32_t *out) override; // slot 115, 0x931716
    uint32_t GetNativeBackgroundColor() override;         // slot 116, 0x9316c1
    void GetBackgroundRGB(uint8_t *red, uint8_t *green, uint8_t *blue) override; // slot 117, 0x9316ef
    bool SetBackgroundColorValue(uint32_t color) override; // slot 118, 0x932c79
    void SetNativeBackgroundColor(uint32_t native) override; // slot 119, 0x932c3a
    void SetBackgroundColor(uint8_t red, uint8_t green, uint8_t blue) override; // slot 120, 0x932c18
    uint32_t ConvertRGBToNative(uint8_t red, uint8_t green, uint8_t blue) override; // slot 121, 0x931c34
    void SetBackgroundColorRaw(uint32_t color) override;  // slot 140, 0x5c8be0
    uint32_t GetBackgroundColorRaw() override { return mBackgroundColor; } // slot 141 (folded, 0x254bc0)
    uint32_t GetBackgroundColor() override;               // slot 142, 0x931727: opaque (alpha 0xff)
    uint32_t ColorFromRGB(uint32_t color) override;       // slot 143, 0x930a40: 0x??rrggbb to native
    uint32_t ColorToRGB(uint32_t native) override;        // slot 144, 0x9309db: native to 0xffrrggbb

    // ---- properties and message hooks ----
    bool GetProperty(uint32_t id, ifaces::cIGZVariant **out) override;      // slot 126, 0x931763
    bool SetProperty(uint32_t id, ifaces::cIGZVariant *value) override;     // slot 127, 0x932f99
    bool VisitProperties(PropertyVisitor visitor, void *context) override;  // slot 128, 0x930dd8
    bool AddMessageHook(ifaces::cIGZWinMessageFilter *hook) override;       // slot 129, 0x9301a3
    bool RemoveMessageHook(ifaces::cIGZWinMessageFilter *hook) override;    // slot 130, 0x932637
    bool CallMessageHooks(WindowMessage *message) override;                          // slot 148, 0x930cba

protected:
    // This window as other windows see it (the generated view of cIGZWin), to pass or compare, never to call.
    ifaces::cIGZWin *Self() { return As<ifaces::cIGZWin>(static_cast<cIGZWin *>(this)); }
};

static_assert(offsetof(cGZWin, mWinMgr) == 0x04, "cGZWin layout");
static_assert(offsetof(cGZWin, mKeyboard) == 0x08, "cGZWin layout");
static_assert(offsetof(cGZWin, mRefCount) == 0x0c, "cGZWin layout");
static_assert(offsetof(cGZWin, mID) == 0x10, "cGZWin layout");
static_assert(offsetof(cGZWin, mAnchorArea) == 0x14, "cGZWin layout");
static_assert(offsetof(cGZWin, mScreenArea) == 0x24, "cGZWin layout");
static_assert(offsetof(cGZWin, mLocalArea) == 0x34, "cGZWin layout");
static_assert(offsetof(cGZWin, mClipArea) == 0x44, "cGZWin layout");
static_assert(offsetof(cGZWin, mChildren) == 0x54, "cGZWin layout");
static_assert(offsetof(cGZWin, mParent) == 0x58, "cGZWin layout");
static_assert(offsetof(cGZWin, mUserData) == 0x5c, "cGZWin layout");
static_assert(offsetof(cGZWin, mCaption) == 0x60, "cGZWin layout");
static_assert(offsetof(cGZWin, mBuffer) == 0x80, "cGZWin layout");
static_assert(offsetof(cGZWin, mTargetBuffer) == 0x84, "cGZWin layout");
static_assert(offsetof(cGZWin, mDrawContext) == 0x88, "cGZWin layout");
static_assert(offsetof(cGZWin, mNeedsRedraw) == 0x8c, "cGZWin layout");
static_assert(offsetof(cGZWin, mDrawsIntoWindowBuffer) == 0x8d, "cGZWin layout");
static_assert(offsetof(cGZWin, mDescendantRootChanged) == 0x8e, "cGZWin layout");
static_assert(offsetof(cGZWin, mCursor) == 0x90, "cGZWin layout");
static_assert(offsetof(cGZWin, mOwner) == 0x94, "cGZWin layout");
static_assert(offsetof(cGZWin, mProperties) == 0x98, "cGZWin layout");
static_assert(offsetof(cGZWin, mMessageHooks) == 0xa0, "cGZWin layout");
static_assert(offsetof(cGZWin, mRemovedHooks) == 0xa8, "cGZWin layout");
static_assert(offsetof(cGZWin, mCallingHooks) == 0xb0, "cGZWin layout");
static_assert(offsetof(cGZWin, mDelays) == 0xb4, "cGZWin layout");
static_assert(offsetof(cGZWin, mKey) == 0xbc, "cGZWin layout");
static_assert(offsetof(cGZWin, mDragOrigin) == 0xc0, "cGZWin layout");
static_assert(offsetof(cGZWin, mArea) == 0xc8, "cGZWin layout");
static_assert(offsetof(cGZWin, mBufferArea) == 0xd8, "cGZWin layout");
static_assert(offsetof(cGZWin, mFlags) == 0xe8, "cGZWin layout");
static_assert(offsetof(cGZWin, mStyle) == 0xec, "cGZWin layout");
static_assert(offsetof(cGZWin, mTag) == 0xf0, "cGZWin layout");
static_assert(offsetof(cGZWin, mBackgroundColor) == 0xf4, "cGZWin layout");
// Our vtable's address as a link-time constant: a name for `??_7cGZWin@@6B@` (cGZWin.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cGZWin_vftable;
inline const void *cGZWin::OwnVTable() { return &ts2_cGZWin_vftable; }
// The 2-arg constructor under a C name, for test stand-ins over callers that construct a root window with `new`.
extern "C" void cGZWin_ConstructWithMgr();

static_assert(sizeof(cGZWin) == 0xf8, "cGZWin is 0xf8 bytes (constructor 0x92ff2a)");
static_assert(sizeof(cGZWin::ChildList) == 0xc, "the child block the constructor allocates");
static_assert(sizeof(cGZWin::WinDrawState) == 0x14, "the draw state slot 102 builds on its stack");
static_assert(offsetof(cGZWin::WinDrawState, queued) == 4 && offsetof(cGZWin::WinDrawState, queuedCount) == 0x10,
              "the draw state's layout (0x9301dc, 0x930e20)");

// 0x9352d8 (81 bytes, cdecl, not a cGZWin member): shows or hides the child window `key` (found anywhere under
// `window`). When the child's visible flag differs from the low byte of `value` it is set (with the whole word) and,
// when the low byte of `notify` is set, the child is invalidated. Returns false when there is no such child, true
// otherwise. The original returns al only.
bool SetChildFlagNotify(ifaces::cIGZWin *window, uint32_t key, uint32_t value, uint32_t notify);

// The hook entry points of cGZWin's bodies (src/hook/tables/cGZWin.cpp and the tests): each runs the body named,
// qualified, so the game reaches our body and not a dispatch through the window's vtable.
struct cGZWinAdapters {
    static cGZWin *__fastcall Construct(void *memory, void *edx);                     // 0x92ff2a
    static cGZWin *__fastcall ConstructWithMgr(void *memory, void *edx, ifaces::cIGZWinMgr *winMgr,
                                               cIGZKeyboard *keyboard);               // 0x92fded
    static void __fastcall Destruct(cGZWin *self, void *edx);                         // 0x930094
    static cGZWin *__fastcall DeletingDestructor(cGZWin *self, void *edx, uint32_t flags); // 0x93016d
    static void __fastcall SetNeedsRedraw(cGZWin *self, void *edx);
    static uint32_t __fastcall GetBackgroundColor(cGZWin *self, void *edx);
    static int32_t __fastcall GetWidth(cGZWin *self, void *edx);
    static int32_t __fastcall GetHeight(cGZWin *self, void *edx);
    static void __fastcall SetTag(cGZWin *self, void *edx, uint32_t tag);
    static void __fastcall GetTag(cGZWin *self, void *edx, uint32_t *out);
    static bool __fastcall IsFlagSet(cGZWin *self, void *edx, uint32_t mask);
    static bool __fastcall IsDescendantOf(cGZWin *self, void *edx, ifaces::cIGZWin *ancestor); // 0x931c18
    static bool __fastcall GetBackgroundColorValue(cGZWin *self, void *edx, uint32_t *out);
    static void __fastcall GetScreenArea(cGZWin *self, void *edx, int32_t *out);
    static void __fastcall GetArea(cGZWin *self, void *edx, int32_t *out);
    static void __fastcall AddOffset(cGZWin *self, void *edx, int32_t *x, int32_t *y);
    static bool __fastcall Teardown(cGZWin *self, void *edx);
    static bool __fastcall Activate(cGZWin *self, void *edx);
    static void __fastcall SetVisible(cGZWin *self, void *edx, uint32_t visible);
    static void __fastcall Hide(cGZWin *self, void *edx);
    static void __fastcall SetCursor(cGZWin *self, void *edx, cIGZCursor *cursor, bool apply);
    static void __fastcall SetBackgroundColorRaw(cGZWin *self, void *edx, uint32_t color);
    static bool __fastcall SetBackgroundColorValue(cGZWin *self, void *edx, uint32_t color);
    static void __fastcall GetBackgroundRGB(cGZWin *self, void *edx, uint8_t *red, uint8_t *green, uint8_t *blue);
    static void __fastcall SetBackgroundColor(cGZWin *self, void *edx, uint8_t red, uint8_t green, uint8_t blue);
    static uint32_t __fastcall Release(cGZWin *self, void *edx);
    static bool __fastcall AttachWinMgr(cGZWin *self, void *edx, ifaces::cIGZWinMgr *winMgr);
    static bool __fastcall SetKeyboard(cGZWin *self, void *edx, cIGZKeyboard *keyboard);
    static ifaces::cIGZWin * __fastcall GetMainWindow(cGZWin *self, void *edx);
    static bool __fastcall DestroyWindow(cGZWin *self, void *edx, ifaces::cIGZWin *window);
    static ifaces::cIGZWin * __fastcall WindowAtPoint(cGZWin *self, void *edx, int32_t x, int32_t y);
    static bool __fastcall PostMessageStruct(cGZWin *self, void *edx, ifaces::cIGZWin *target, WindowMessage *message);
    static bool __fastcall PostWindowMessage(cGZWin *self, void *edx, ifaces::cIGZWin *target, uint32_t message, uint32_t param1, uint32_t param2, uint32_t param3);
    static uint32_t __fastcall CountChildrenMatching(cGZWin *self, void *edx, cGZWin::WindowFilter *filter);
    static uint32_t __fastcall CountChildrenWithID(cGZWin *self, void *edx, uint32_t id);
    static uint32_t __fastcall GetChildCount(cGZWin *self, void *edx);
    static uint32_t __fastcall CountMatchingInTree(cGZWin *self, void *edx, cGZWin::WindowFilter *filter);
    static uint32_t __fastcall CountWithIDInTree(cGZWin *self, void *edx, uint32_t id);
    static uint32_t __fastcall GetDescendantCount(cGZWin *self, void *edx);
    static bool __fastcall DestroyChildren(cGZWin *self, void *edx);
    static bool __fastcall HasChildWithID(cGZWin *self, void *edx, uint32_t id);
    static bool __fastcall HasChild(cGZWin *self, void *edx, ifaces::cIGZWin *child);
    static bool __fastcall IsAncestorOf(cGZWin *self, void *edx, ifaces::cIGZWin *window);
    static bool __fastcall BringChildToFrontByID(cGZWin *self, void *edx, uint32_t id);
    static ifaces::cIGZWin * __fastcall GetChildWindowFromID(cGZWin *self, void *edx, uint32_t id);
    static ifaces::cIGZWin * __fastcall GetChildWindowFromIDRecursive(cGZWin *self, void *edx, uint32_t id);
    static ifaces::cIGZWin * __fastcall FindChild(cGZWin *self, void *edx, cGZWin::WindowFilter *filter);
    static ifaces::cIGZWin * __fastcall FindInTree(cGZWin *self, void *edx, cGZWin::WindowFilter *filter);
    static bool __fastcall GetMatchingChildInterface(cGZWin *self, void *edx, cGZWin::WindowFilter *filter, uint32_t iid, void **out);
    static bool __fastcall GetMatchingInterfaceInTree(cGZWin *self, void *edx, cGZWin::WindowFilter *filter, uint32_t iid, void **out);
    static ifaces::cIGZWin * __fastcall FindVisibleWindowAt(cGZWin *self, void *edx, int32_t x, int32_t y);
    static ifaces::cIGZWin * __fastcall FindActiveWindowAt(cGZWin *self, void *edx, int32_t x, int32_t y);
    static ifaces::cIGZWin * __fastcall FindChildWithKey(cGZWin *self, void *edx, uint32_t lo, uint32_t hi);
    static void __fastcall SetWidth(cGZWin *self, void *edx, int32_t width);
    static void __fastcall SetHeight(cGZWin *self, void *edx, int32_t height);
    static void __fastcall SetSize(cGZWin *self, void *edx, int32_t width, int32_t height);
    static void __fastcall SetSizeFrom(cGZWin *self, void *edx, const int32_t *size);
    static void __fastcall MoveTo(cGZWin *self, void *edx, int32_t x, int32_t y);
    static void __fastcall MoveBy(cGZWin *self, void *edx, int32_t dx, int32_t dy);
    static void __fastcall UpdateAnchors(cGZWin *self, void *edx);
    static void __fastcall ScreenToWindow(cGZWin *self, void *edx, int32_t *x, int32_t *y);
    static bool __fastcall ConvertPointTo(cGZWin *self, void *edx, ifaces::cIGZWin *other, int32_t *x, int32_t *y);
    static void __fastcall UpdateScreenArea(cGZWin *self, void *edx);
    static void __fastcall UpdateLocalArea(cGZWin *self, void *edx);
    static void __fastcall CenterIn(cGZWin *self, void *edx, const int32_t *rect);
    static void __fastcall CenterInOptional(cGZWin *self, void *edx, const int32_t *rect);
    static bool __fastcall ContainsParentPoint(cGZWin *self, void *edx, int32_t x, int32_t y);
    static bool __fastcall IsVisible(cGZWin *self, void *edx);
    static bool __fastcall IsVisibleInTree(cGZWin *self, void *edx);
    static bool __fastcall IsEnabled(cGZWin *self, void *edx);
    static bool __fastcall SetCaption(cGZWin *self, void *edx, const cIGZString *text);
    static bool __fastcall HasKey(cGZWin *self, void *edx, uint32_t lo, uint32_t hi);
    static void __fastcall UpdateCursor(cGZWin *self, void *edx);
    static void __fastcall SetDelays(cGZWin *self, void *edx, uint32_t first, uint32_t second);
    static void __fastcall GetDelays(cGZWin *self, void *edx, uint32_t *first, uint32_t *second);
    static void __fastcall SetOwner(cGZWin *self, void *edx, cIGZUnknown *owner);
    static uint32_t __fastcall GetNativeBackgroundColor(cGZWin *self, void *edx);
    static void __fastcall SetNativeBackgroundColor(cGZWin *self, void *edx, uint32_t native);
    static uint32_t __fastcall ConvertRGBToNative(cGZWin *self, void *edx, uint8_t red, uint8_t green, uint8_t blue);
    static uint32_t __fastcall ColorFromRGB(cGZWin *self, void *edx, uint32_t color);
    static uint32_t __fastcall ColorToRGB(cGZWin *self, void *edx, uint32_t native);
    static bool __fastcall GetProperty(cGZWin *self, void *edx, uint32_t id, ifaces::cIGZVariant **out);
    static bool __fastcall SetProperty(cGZWin *self, void *edx, uint32_t id, ifaces::cIGZVariant *value);
    static bool __fastcall VisitProperties(cGZWin *self, void *edx, cGZWin::PropertyVisitor visitor, void *context);
    static bool __fastcall AddMessageHook(cGZWin *self, void *edx, ifaces::cIGZWinMessageFilter *hook);
    static bool __fastcall RemoveMessageHook(cGZWin *self, void *edx, ifaces::cIGZWinMessageFilter *hook);
    static bool __fastcall CallMessageHooks(cGZWin *self, void *edx, WindowMessage *message);
    static bool __fastcall FitRect(cGZWin *self, void *edx, int32_t *rect, int32_t margin);
    static bool __fastcall SendWindowMessage(cGZWin *self, void *edx, ifaces::cIGZWin *target, uint32_t message, uint32_t param1, uint32_t param2, uint32_t param3);
    static bool __fastcall SendMessageStruct(cGZWin *self, void *edx, ifaces::cIGZWin *target, WindowMessage *message);
    static bool __fastcall DoMessage(cGZWin *self, void *edx, cGZMessage *message);
    static bool __fastcall OwnerHandles(cGZWin *self, void *edx, WindowMessage *message);
    static bool __fastcall HandleMessage(cGZWin *self, void *edx, WindowMessage *message);
    static bool __fastcall OnFocusGained(cGZWin *self, void *edx, ifaces::cIGZWin *previous);
    static bool __fastcall RouteMouseMessage(cGZWin *self, void *edx, WindowMessage *message);
    static bool __fastcall InsertChild(cGZWin *self, void *edx, ifaces::cIGZWin *child);
    static bool __fastcall RemoveChild(cGZWin *self, void *edx, ifaces::cIGZWin *child);
    static bool __fastcall SetParent(cGZWin *self, void *edx, ifaces::cIGZWin *parent);
    static bool __fastcall RemoveAndDestroyChild(cGZWin *self, void *edx, ifaces::cIGZWin *child);
    static bool __fastcall BringToFront(cGZWin *self, void *edx);
    static bool __fastcall MoveToEnd(cGZWin *self, void *edx);
    static bool __fastcall BringChildToFront(cGZWin *self, void *edx, ifaces::cIGZWin *child);
    static bool __fastcall MoveChildToEnd(cGZWin *self, void *edx, ifaces::cIGZWin *child);
    static bool __fastcall MoveChildTowardStart(cGZWin *self, void *edx, ifaces::cIGZWin *child);
    static bool __fastcall MoveChildTowardEnd(cGZWin *self, void *edx, ifaces::cIGZWin *child);
    static bool __fastcall MoveNextTo(cGZWin *self, void *edx, ifaces::cIGZWin *sibling, bool before);
    static bool __fastcall MoveChildNextTo(cGZWin *self, void *edx, ifaces::cIGZWin *child, ifaces::cIGZWin *sibling, bool before);
    static bool __fastcall VisitChildren(cGZWin *self, void *edx, uint32_t iid, cGZWin::ChildVisitor visitor, void *context);
    static bool __fastcall GetChildInterface(cGZWin *self, void *edx, uint32_t id, uint32_t iid, void **out);
    static bool __fastcall GetChildInterfaceRecursive(cGZWin *self, void *edx, uint32_t id, uint32_t iid, void **out);
    static void __fastcall SetAreaRect(cGZWin *self, void *edx, const int32_t *rect);
    static void __fastcall SetArea(cGZWin *self, void *edx, int32_t left, int32_t top, int32_t right, int32_t bottom);
    static void __fastcall SetAnchorArea(cGZWin *self, void *edx, const int32_t *rect);
    static void __fastcall FitToChildren(cGZWin *self, void *edx, bool recurse, bool allowShrink);
    static bool __fastcall ContainsScreenPoint(cGZWin *self, void *edx, int32_t x, int32_t y);
    static void __fastcall UpdateLocalAreaInTree(cGZWin *self, void *edx);
    static bool __fastcall ContainsPoint(cGZWin *self, void *edx, uint32_t x, uint32_t y);
    static void __fastcall Invalidate(cGZWin *self, void *edx);
    static uint32_t __fastcall SetFlag(cGZWin *self, void *edx, uint32_t mask, uint32_t value);
    static bool __fastcall DrawTree(cGZWin *self, void *edx);
    static bool __fastcall DrawTreeInto(cGZWin *self, void *edx, cGZWin::WinDrawState *state);
    static void __fastcall UpdateClip(cGZWin *self, void *edx);
    static void __fastcall UpdateClipInTree(cGZWin *self, void *edx);
    static bool __fastcall IsBufferPixelTransparent(cGZWin *self, void *edx, int32_t x, int32_t y);
    static bool __fastcall CreateBuffer(cGZWin *self, void *edx, int32_t width, int32_t height);
    static void __fastcall PlaceRelativeTo(cGZWin *self, void *edx, ifaces::cIGZWin *other, uint32_t placement, int32_t dx, int32_t dy);
    static bool __fastcall IsAlignedWith(cGZWin *self, void *edx, ifaces::cIGZWin *other, uint32_t mask);
    static uint32_t __fastcall GetAlignment(cGZWin *self, void *edx, ifaces::cIGZWin *other);
    static bool __fastcall SetActiveChain(cGZWin *self, void *edx, bool on);
    static bool __fastcall DrawWindow(cGZWin *self, void *edx, cGZWin::WinDrawState *state);
    static bool __fastcall DrawBuffer(cGZWin *self, void *edx, cGZWin::WinDrawState *state);
    static uint32_t __fastcall PackKey(cGZWin *self, void *edx, uint32_t lo, uint32_t hi);
    // 0x92fd87: copies the child window list and resets the lock count to 0.
    static cGZWin::ChildList *__fastcall ConstructChildListCopy(cGZWin::ChildList *self, void *edx,
                                                                const cGZWin::ChildList &other)
    {
        return ::new (self) cGZWin::ChildList{other.windows, 0};
    }
};
