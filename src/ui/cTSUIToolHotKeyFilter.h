#pragma once
#include "game/owned.h"
#include "rz/cRZRefCount.h"
#include "ui/cIGZWinMessageFilter.h"

#include <cstddef>
#include <cstdint>

// Tracks whether Alt+Enter is currently held down so key auto-repeat does not re-emit the display toggle message.
// Original zero-fill tail of .data byte at 0x10dbfd8 (only referenced by cTSUIToolHotKeyFilter::FilterMessage).
TS2_OWNED_STATIC(bool, 10dbfd8);

// cTSUIToolHotKeyFilter (.?AVcTSUIToolHotKeyFilter@?A0xe8d1e97d@@): global window message hook installed by
// cTSUICOMDirector::PreFrameWorkInit (via RegisterUIToolHotKeyFilter, 0x5b7a9c). Watches Alt+Enter keydown events
// and sends the display-change message (0x6ca03a36) once per press to the cached message server; consumes the
// Alt+Enter keydown and clears the held flag on Enter keyup.
//
// Layout (0xc bytes):
//   +0x00: cIGZWinMessageFilter vptr (game 0xdd87d8, 4 slots)
//   +0x04: cRZRefCount vptr (game 0xdd87ec, 5 slots)
//   +0x08: cRZRefCount::mRefCount
//
// Sole creator: RegisterUIToolHotKeyFilter (0x5b7a9c), called only from cTSUICOMDirector::PreFrameWorkInit
// (0x5b7722). Once the TSUI COM director is ours, no object carries the game's vtables, so all five virtual/thunk
// bodies (0x5b794a, 0x5b639f, 0x5b61c3, 0x5b61e5, 0x5b7988) are in effect through their callers and trapped under
// Hooks.COMDirectors_TSUI_Construct=1&Hooks.COMDirectors_TSUI_DestructorBody=1.
class cTSUIToolHotKeyFilter : public cIGZWinMessageFilter, public cRZRefCount {
public:
    static constexpr uint32_t kFilterVTable = 0xdd87d8u;
    static constexpr uint32_t kRefCountVTable = 0xdd87ecu;
    static constexpr uint32_t kSize = 0xcu;

    static constexpr uint32_t kMsgKey = 0x1au;                 // cGZWinMgrBase::DispatchKeyEvent key message
    static constexpr uint32_t kKeyDown = 5u;                   // KeyEvent::type for key press
    static constexpr uint32_t kKeyUp = 6u;                     // KeyEvent::type for key release
    static constexpr uint32_t kKeyReturn = 0xdu;               // VK_RETURN
    static constexpr uint32_t kModifierAlt = 4u;               // Alt modifier bit in KeyEvent::a
    static constexpr uint32_t kMsgDisplayChange = 0x6ca03a36u; // display-mode toggle (Alt+Enter)

    cTSUIToolHotKeyFilter() = default;
    ~cTSUIToolHotKeyFilter() override = default; // 0x5b61c3 (deleting); +4 thunk 0x5b61e5
    cTSUIToolHotKeyFilter(const cTSUIToolHotKeyFilter &) = delete;
    cTSUIToolHotKeyFilter &operator=(const cTSUIToolHotKeyFilter &) = delete;

    // +0 slot 0, 0x5b794a (ret 8): answers cIGZUnknown (1) and cIGZWinMessageFilter (0xc6ae7085), AddRef'd;
    // clears *out and returns false otherwise.
    bool QueryInterface(uint32_t riid, void **out) override;
    // +0 slot 1 (0x1dab20 -> 0x148fb0); +4 slot 2 thunk (0x3545d3).
    uint32_t AddRef() override { return cRZRefCount::AddRef(); }
    // +0 slot 2 (0x5b7980 -> 0x1b94af); +4 slot 1 thunk (0x5b7988).
    uint32_t Release() override { return cRZRefCount::Release(); }
    // +0 slot 3, 0x5b639f (ret 8): consumes Alt+Enter keydown and sends kMsgDisplayChange on press transition.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
};
static_assert(sizeof(cTSUIToolHotKeyFilter) == cTSUIToolHotKeyFilter::kSize, "cTSUIToolHotKeyFilter size");
static_assert(offsetof(cTSUIToolHotKeyFilter, mRefCount) == 0x8, "cTSUIToolHotKeyFilter layout");

// 0x5b7a9c (__cdecl, no args): allocates cTSUIToolHotKeyFilter, queries cIGZWinMgr (ServiceQueryHolder::QueryWithIdsA),
// registers the filter via AddMessageHook (slot 40), and releases both local references.
void __cdecl RegisterUIToolHotKeyFilter();
