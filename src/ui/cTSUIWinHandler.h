#pragma once
#include "game/owned.h"
#include "gz/PadSlots.h"
#include "gz/cGZWin.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>

// The base of the game's UI windows that handle their own controls (RVAs 1.18.0.187): cTSUIWinHandler, the group of
// tab buttons it can hold, and the wait cursors shown while a handler runs.

// The face at +0xf8 of a cTSUIWinHandler.
class cITSUIWinHandler : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8bd4f230;

    virtual ifaces::cIGZWin *GetWindow() = 0;                             // slot 3: the handler itself, as a window
    virtual void SetProperty(const char *key, const char *value) = 0;     // slot 4
};

// A window's user data (cIGZWin slots 99 and 100) as the UI's scripted windows use it: the window that handles it.
class cITSUIHandledWindow : public padslots::PadAfter<cIGZUnknown, 96> {
public:
    virtual void SetHandler(cGZWin *handler) = 0; // slot 99
    virtual cGZWin *GetHandler() = 0;             // slot 100
};

// Handlers are kept as pointers to members of the window class, one word each: every handler window has cGZWin at its
// start.
using cTSUIButtonHandler = void (cGZWin::*)(uint32_t buttonId);
using cTSUISliderHandler = void (cGZWin::*)(uint32_t sliderId, bool released);
static_assert(sizeof(cTSUIButtonHandler) == 4 && sizeof(cTSUISliderHandler) == 4, "one-word member pointers");

// The wait cursor for a scope, on the cursor manager's stack. Nothing without a window manager or a cursor manager.
class cTSUIWaitCursor {
public:
    cTSUIWaitCursor();           // 0x741842
    ~cTSUIWaitCursor() noexcept; // 0x7418a8
    cTSUIWaitCursor(const cTSUIWaitCursor &) = delete;
    cTSUIWaitCursor &operator=(const cTSUIWaitCursor &) = delete;
};

// A row of buttons of which one is selected (0x78 bytes, no vtable; our name). The buttons' ids are the base id with the
// button's index or'ed in. Selecting one lets the old and the new button's handler run and swaps the windows shown.
class cTSUITabGroup {
public:
    static constexpr uint32_t kSize = 0x78;

    struct Tab {
        cRZAutoRefCount<cIGZWinBtn> mButton;
        std::list<uint32_t> mWindowsToShow; // +0x04 ids, shown when the tab is entered
        std::list<uint32_t> mWindowsToHide; // +0x0c ids, hidden when it is left
    };
    static_assert(sizeof(Tab) == 0x14, "layout");

    cTSUITabGroup();           // 0x745730
    ~cTSUITabGroup() noexcept; // 0x7458dc
    cTSUITabGroup(const cTSUITabGroup &) = delete;
    cTSUITabGroup &operator=(const cTSUITabGroup &) = delete;

    // 0x745cdc: takes up the `count` buttons in `window`, tells them who handles them, and selects one without running
    // handlers.
    void Init(ifaces::cIGZWin *window, cGZWin *handler, uint32_t baseId, uint32_t count, uint32_t selectedId);
    void Reset();    // 0x7459fe: no buttons, nothing selected; the windows are kept
    void Shutdown(); // 0x745f39: and lets the windows go

    // 0x745a28: selects a button; false when the id is not one of the group's. `clicked`: the button was clicked, so it
    // has turned itself on. Without `runHandlers` the tabs' handlers do not run and no window is shown or hidden.
    bool Select(uint32_t id, bool clicked, bool runHandlers);

    // 0x5dce79: what the handler window runs when the button's tab is entered and left; null for nothing.
    void SetHandlers(uint32_t id, cTSUIButtonHandler enter, cTSUIButtonHandler leave);
    // One more window (its id) to show when the button's tab is entered, and to hide when it is left.
    void AddWindowToShow(uint32_t id, uint32_t windowId); // 0x7459ac
    void AddWindowToHide(uint32_t id, uint32_t windowId); // 0x7459d5

    uint32_t GetSelected() const { return mSelected; } // folded 0x46390
    uint32_t GetBaseId() const { return mBaseId; }     // folded 0x145770
    bool IsSwitching() const { return mIsSwitching; }  // folded 0x1fc030

    void SwitchTabs(uint32_t id, uint32_t oldId); // 0x745bcd: leaves the old tab, enters the new one
    void LeaveTab(uint32_t id);                   // 0x745f56
    void EnterTab(uint32_t id);                   // 0x745dfe
    void HideTabWindows(uint32_t id);             // 0x745c26
    void ShowTabWindows(uint32_t id);             // 0x745e7d

    cRZAutoRefCount<cGZWin> mHandler;                                 // +0x00 the window the handlers are members of
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                         // +0x04 the window that holds the buttons
    uint32_t mSelected = 0;                                           // +0x08
    uint32_t mBaseId = 0;                                             // +0x0c
    std::unordered_map<uint32_t, cTSUIButtonHandler> mEnterHandlers;  // +0x10 by button id
    std::unordered_map<uint32_t, cTSUIButtonHandler> mLeaveHandlers;  // +0x30
    std::unordered_map<uint32_t, Tab> mTabs;                          // +0x50
    bool mIsSwitching = false;                                        // +0x70 while the handlers of a switch run
    uint32_t mTabCount = 0;                                           // +0x74
};
static_assert(sizeof(cTSUITabGroup) == cTSUITabGroup::kSize, "layout");
static_assert(offsetof(cTSUITabGroup, mEnterHandlers) == 0x10, "layout");
static_assert(offsetof(cTSUITabGroup, mTabs) == 0x50, "layout");
static_assert(offsetof(cTSUITabGroup, mIsSwitching) == 0x70, "layout");
static_assert(offsetof(cTSUITabGroup, mTabCount) == 0x74, "layout");

// cTSUIWinHandler (0x168 bytes; vtables +0 0xdf77d0, +0xf8 0xdf7a88): a window that runs a member function of its own for
// each button and slider, by the control's id, and reads its settings from the captions of its script.
class cTSUIWinHandler : public cGZWin, public cITSUIWinHandler {
public:
    static constexpr uint32_t kSize = 0x168;
    static constexpr uint32_t kOriginalVTable = 0xdf77d0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf7a88;
    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    // The commands (WindowMessage::kCommand) the controls send: param2 is the control's id.
    static constexpr int32_t kButtonClicked = 0x287259f6;
    static constexpr int32_t kSliderChanged = static_cast<int32_t>(0x887113a3u);
    static constexpr int32_t kSliderReleased = static_cast<int32_t>(0x887113a4u);

    cTSUIWinHandler();                    // 0x7559ea
    ~cTSUIWinHandler() noexcept override; // 0x755a85 (deleting: slot 170, 0x755ae2)
    cTSUIWinHandler(const cTSUIWinHandler &) = delete;
    cTSUIWinHandler &operator=(const cTSUIWinHandler &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override;  // slot 0, 0x755d3c (+0xf8 thunk 0x755d74)
    uint32_t AddRef() override { return cGZWin::AddRef(); }   // slot 1 (folded 0x15e520)
    uint32_t Release() override { return cGZWin::Release(); } // slot 2 (0x932619)

    bool DoMessage(cGZMessage *message) override; // slot 3, 0x755b04
    bool Activate() override;                     // slot 4, 0x755d11: once
    bool Teardown() override;                     // slot 5, 0x755de8: the handlers and the tab groups dropped too

    // cITSUIWinHandler
    ifaces::cIGZWin *GetWindow() override { return Self(); } // slot 3 (folded 0x5b8509)
    using cGZWin::SetProperty;
    void SetProperty(const char *key, const char *value) override; // slot 4, 0x755de0

    bool HandleButton(uint32_t buttonId);                // 0x755c58: false when no handler has the id
    bool HandleSlider(uint32_t sliderId, bool released); // 0x755cd6
    void LoadProperties(uint32_t childId);               // 0x755d29: from the captions of the child's children
    void SetButtonHandler(uint32_t buttonId, cTSUIButtonHandler handler); // 0x5ebba6
    void AddTabGroup(cTSUITabGroup *group);              // 0x755da3: once; null is none

    std::unordered_map<uint32_t, cTSUIButtonHandler> mButtonHandlers; // +0xfc
    std::unordered_map<uint32_t, cTSUISliderHandler> mSliderHandlers; // +0x11c
    std::list<cTSUITabGroup *> mTabGroups;                            // +0x13c not owned; asked for buttons without a handler
    cTSUIPropertyTable mProperties;                                   // +0x144
};
static_assert(sizeof(cTSUIWinHandler) == cTSUIWinHandler::kSize, "layout");
static_assert(offsetof(cTSUIWinHandler, mButtonHandlers) == 0xfc, "layout");
static_assert(offsetof(cTSUIWinHandler, mSliderHandlers) == 0x11c, "layout");
static_assert(offsetof(cTSUIWinHandler, mTabGroups) == 0x13c, "layout");
static_assert(offsetof(cTSUIWinHandler, mProperties) == 0x144, "layout");

// Shows a cursor (cRZCursorManager's ids) until the next one is set. The window manager and its cursor manager must be
// there.
void ShowUICursor(uint32_t cursorId);

// The constructors and destructors as C names for their hook rows (cTSUIWinHandler.cpp, /alternatename).
extern "C" const uint8_t cTSUIWinHandler_Constructor; // 0x7559ea
extern "C" const uint8_t cTSUIWinHandler_Destructor;  // 0x755a85
extern "C" const uint8_t cTSUITabGroup_Constructor;   // 0x745730
extern "C" const uint8_t cTSUITabGroup_Destructor;    // 0x7458dc
extern "C" const uint8_t cTSUIWaitCursor_Constructor; // 0x741842
extern "C" const uint8_t cTSUIWaitCursor_Destructor;  // 0x7418a8

extern "C" const OwnedVTable ts2_cTSUIWinHandler_vftable;
extern "C" const OwnedVTable ts2_cTSUIWinHandler_face_vftable;
inline const void *cTSUIWinHandler::OwnVTable() { return &ts2_cTSUIWinHandler_vftable; }
inline const void *cTSUIWinHandler::OwnFaceVTable() { return &ts2_cTSUIWinHandler_face_vftable; }

// The game's RVAs (src/hook/tables/cTSUICASComponent.cpp): the window, or for SetProperty the +0xf8 face, in ecx.
struct cTSUIWinHandlerAdapters {
    using Self = cTSUIWinHandler;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoMessage(Self *self, void *, cGZMessage *message);
    static bool __fastcall Activate(Self *self);
    static bool __fastcall Teardown(Self *self);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall SetProperty(cITSUIWinHandler *face, void *, const char *key, const char *value);
    static bool __fastcall HandleButton(Self *self, void *, uint32_t buttonId);
    static bool __fastcall HandleSlider(Self *self, void *, uint32_t sliderId, bool released);
    static void __fastcall LoadProperties(Self *self, void *, uint32_t childId);
    static void __fastcall SetButtonHandler(Self *self, void *, uint32_t buttonId, cTSUIButtonHandler handler);
    static void __fastcall AddTabGroup(Self *self, void *, cTSUITabGroup *group);
};
struct cTSUITabGroupAdapters {
    using Self = cTSUITabGroup;
    static void __fastcall Init(Self *self, void *, ifaces::cIGZWin *window, cGZWin *handler, uint32_t baseId,
                                uint32_t count, uint32_t selectedId);
    static void __fastcall Reset(Self *self);
    static void __fastcall Shutdown(Self *self);
    static bool __fastcall Select(Self *self, void *, uint32_t id, bool clicked, bool runHandlers);
    static void __fastcall SetHandlers(Self *self, void *, uint32_t id, cTSUIButtonHandler enter, cTSUIButtonHandler leave);
    static void __fastcall AddWindowToShow(Self *self, void *, uint32_t id, uint32_t windowId);
    static void __fastcall AddWindowToHide(Self *self, void *, uint32_t id, uint32_t windowId);
    static void __fastcall SwitchTabs(Self *self, void *, uint32_t id, uint32_t oldId);
    static void __fastcall LeaveTab(Self *self, void *, uint32_t id);
    static void __fastcall EnterTab(Self *self, void *, uint32_t id);
    static void __fastcall HideTabWindows(Self *self, void *, uint32_t id);
    static void __fastcall ShowTabWindows(Self *self, void *, uint32_t id);
};
