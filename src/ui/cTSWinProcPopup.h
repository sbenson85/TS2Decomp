#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
}

// cITSWinProcPopup (iid 0xacc9d81c, 21 slots): control interface for hover/anchor popup windows
// (cTSWinProcPopup +8 face, game vtable 0xdf6da8).
class cITSWinProcPopup : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xacc9d81c;

    virtual bool LoadWindow() = 0;                                              // slot 3, 0x748f02
    virtual bool DestroyWindow() = 0;                                           // slot 4, 0x748f39
    virtual void Hide() = 0;                                                    // slot 5, 0x748fa8
    virtual void Show() = 0;                                                    // slot 6, 0x7495da
    virtual bool IsShown() = 0;                                                 // slot 7, 0x748ffe
    virtual void SetAnchorPosition(int32_t x, int32_t y, uint32_t width) = 0;   // slot 8, 0x74955a
    virtual RZUnknownSlot *SetParentWindow(cIGZUnknown *window) = 0;            // slot 9, thunk 0x7495d2 -> 0x142080
    virtual void SetAvoidRect(const int32_t *rect) = 0;                         // slot 10, 0x7495a7
    virtual void SetAvoidPlacement(bool enable, uint32_t alignFlags) = 0;       // slot 11, 0x7495b9
    virtual void SetAutoHide(bool autoHide) = 0;                                // slot 12, folded 0x6b7da0
    virtual void SetMinX(int32_t minX) = 0;                                     // slot 13, folded 0x458280
    virtual void SetMaxX(int32_t maxX) = 0;                                     // slot 14, folded 0x2109b0
    virtual void UnionAvoidRect(const int32_t *rect) = 0;                       // slot 15, 0x748ea8
    virtual void RequestShow(ifaces::cIGZWin *triggerWindow, uint32_t delayMs) = 0; // slot 16, 0x74965d
    virtual void SetPointerHeightDelta(int32_t deltaHeight) = 0;                // slot 17, 0x74957a
    virtual void SetBodyControlId(uint32_t id) = 0;                             // slot 18, folded 0x1e5370
    virtual void SetPointerControl(uint32_t id, bool pointerAtBottom) = 0;      // slot 19, 0x749596
    virtual void SnapToAnchor(ifaces::cIGZWin *targetRoot) = 0;                 // slot 20, 0x748eeb
};

// cTSWinProcPopup (0x90 bytes; RVAs 1.18.0.187): cRZWinProc4 (game vtable 0xdf6d2c, 30 slots) and
// cITSWinProcPopup (0xdf6da8, 21 slots at +8). Abstract base of the game's hover/callout popup dialogs
// (slot 25 GetScriptInstance is pure). Handles delayed hover show via a mode-4 stopwatch, auto-hide when
// the cursor leaves mAvoidRect or mParentWindow hides, pointer/body sizing, anchor snapping, and screen
// clamping.
//
// Standalone shape: constructor, destructor body, and own slot bodies are hooked to ours so derived
// game-built popups run our implementations; QueryInterface (0x749010) stays hooked in rz/QueryInterfaces.cpp
// while our vtable carries our real QueryInterface override. The deleting destructor (0x748e86) is referenced
// only by cTSWinProcPopup's primary vtable (0xdf6d2c slot 5) and is trapped.
#pragma warning(push)
#pragma warning(disable : 4324) // structure was padded due to alignas(8) matching original cRZStopwatch alignment
class alignas(8) cTSWinProcPopup : public cRZWinProc4, public cITSWinProcPopup {
public:
    static constexpr uint32_t kSize = 0x90;
    static constexpr uint32_t kOriginalVTable = 0xdf6d2c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf6da8;
    static constexpr uint32_t kMsgHidePopup = 0x0ddefa33;
    static constexpr uint32_t kAnchorControlId = 0xaaaa;
    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcPopup();           // 0x748d50
    ~cTSWinProcPopup() override; // 0x748def (deleting dtor 0x748e86)

    cTSWinProcPopup(const cTSWinProcPopup &) = delete;
    cTSWinProcPopup &operator=(const cTSWinProcPopup &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x749010 (hooked in rz/QueryInterfaces.cpp)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x748f64
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7496dc
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x749879
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24, 0x7498ce

    // cTSWinProcPopup virtuals (slots 25..29)
    virtual uint32_t GetScriptInstance() = 0;    // slot 25 (pure)
    virtual void OnBeforeShow() {}               // slot 26 (shared nop 0x140fe0)
    virtual void OnBeforeHide() {}               // slot 27 (shared nop 0x140fe0)
    virtual void UpdateLayout();                 // slot 28, 0x74904d
    virtual int32_t GetPointerHeightDelta();     // slot 29, 0x748f8d

    // cITSWinProcPopup (+8 face)
    bool LoadWindow() override;                                              // slot 3, 0x748f02
    bool DestroyWindow() override;                                           // slot 4, 0x748f39
    void Hide() override;                                                    // slot 5, 0x748fa8
    void Show() override;                                                    // slot 6, 0x7495da
    bool IsShown() override;                                                 // slot 7, 0x748ffe
    void SetAnchorPosition(int32_t x, int32_t y, uint32_t width) override;   // slot 8, 0x74955a
    RZUnknownSlot *SetParentWindow(cIGZUnknown *window) override;            // slot 9, thunk 0x7495d2
    void SetAvoidRect(const int32_t *rect) override;                         // slot 10, 0x7495a7
    void SetAvoidPlacement(bool enable, uint32_t alignFlags) override;       // slot 11, 0x7495b9
    void SetAutoHide(bool autoHide) override { mAutoHide = autoHide; }       // slot 12, folded 0x6b7da0
    void SetMinX(int32_t minX) override { mMinX = minX; }                    // slot 13, folded 0x458280
    void SetMaxX(int32_t maxX) override { mMaxX = maxX; }                    // slot 14, folded 0x2109b0
    void UnionAvoidRect(const int32_t *rect) override;                       // slot 15, 0x748ea8
    void RequestShow(ifaces::cIGZWin *triggerWindow, uint32_t delayMs) override; // slot 16, 0x74965d
    void SetPointerHeightDelta(int32_t deltaHeight) override;                // slot 17, 0x74957a
    void SetBodyControlId(uint32_t id) override { mBodyControlId = id; }     // slot 18, folded 0x1e5370
    void SetPointerControl(uint32_t id, bool pointerAtBottom) override;      // slot 19, 0x749596
    void SnapToAnchor(ifaces::cIGZWin *targetRoot) override;                 // slot 20, 0x748eeb

    // 4-int axis-aligned screen rectangle (left, top, right, bottom).
    struct Rect {
        int32_t left;
        int32_t top;
        int32_t right;
        int32_t bottom;
    };

    int32_t mAnchorX = 0;               // +0x0c
    int32_t mAnchorY = 0;               // +0x10
    uint32_t mAnchorWidth = 0;          // +0x14
    int32_t mPointerMarginRight = 0;    // +0x18 (not written by original ctor)
    int32_t mPointerInsetX = 0;         // +0x1c (not written by original ctor)
    int32_t mBodyPointerGap = 0;        // +0x20 (not written by original ctor)
    int32_t mInitialPointerHeight = 0;  // +0x24 (not written by original ctor)
    int32_t mMinX = static_cast<int32_t>(0x80000000u); // +0x28
    int32_t mMaxX = 0x7fffffff;         // +0x2c
    uint32_t mAlignFlags = 0;           // +0x30 (0x10 right-of-avoid, 0x800000 below-avoid)
    bool mUseAvoidRect = false;         // +0x34
    alignas(8) cRZStopwatch mStopwatch; // +0x38 (0x18 bytes, mode 4)
    uint32_t mShowDelayMs = 0;          // +0x50 (not written by original ctor)
    uint32_t mPointerControlId = 2;     // +0x54
    uint32_t mBodyControlId = 1;        // +0x58
    bool mAutoHide = true;              // +0x5c
    RZUnknownSlot mParentWindow{};      // +0x60
    RZUnknownSlot mTriggerWindow{};     // +0x64
    RZUnknownSlot mWindow{};            // +0x68
    RZUnknownSlot mBodyWindow{};        // +0x6c
    RZUnknownSlot mPointerWindow{};     // +0x70
    bool mPointerAtBottom = true;       // +0x74
    int32_t mBodyBottomMargin = 0;      // +0x78
    Rect mAvoidRect{};                  // +0x7c..+0x8b (not written by original ctor; 4-byte tail pad to 0x90)
};
#pragma warning(pop)

static_assert(sizeof(cTSWinProcPopup) == cTSWinProcPopup::kSize, "cTSWinProcPopup size");
static_assert(offsetof(cTSWinProcPopup, mAnchorX) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcPopup, mMinX) == 0x28, "layout");
static_assert(offsetof(cTSWinProcPopup, mUseAvoidRect) == 0x34, "layout");
static_assert(offsetof(cTSWinProcPopup, mStopwatch) == 0x38, "layout");
static_assert(offsetof(cTSWinProcPopup, mShowDelayMs) == 0x50, "layout");
static_assert(offsetof(cTSWinProcPopup, mPointerControlId) == 0x54, "layout");
static_assert(offsetof(cTSWinProcPopup, mAutoHide) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcPopup, mParentWindow) == 0x60, "layout");
static_assert(offsetof(cTSWinProcPopup, mWindow) == 0x68, "layout");
static_assert(offsetof(cTSWinProcPopup, mPointerWindow) == 0x70, "layout");
static_assert(offsetof(cTSWinProcPopup, mPointerAtBottom) == 0x74, "layout");
static_assert(offsetof(cTSWinProcPopup, mBodyBottomMargin) == 0x78, "layout");
static_assert(offsetof(cTSWinProcPopup, mAvoidRect) == 0x7c, "layout");

extern "C" const uint8_t cTSWinProcPopup_Constructor; // 0x748d50
extern "C" const uint8_t cTSWinProcPopup_Destructor;  // 0x748def

extern "C" const OwnedVTable ts2_cTSWinProcPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPopup_face_vftable;
inline const void *cTSWinProcPopup::OwnVTable() { return &ts2_cTSWinProcPopup_vftable; }
inline const void *cTSWinProcPopup::OwnFaceVTable() { return &ts2_cTSWinProcPopup_face_vftable; }

// 0x741b8f: aligns `window` so its child `anchorId` coincides with the target window named in that child's caption.
bool __cdecl SnapWindowToAnchor(ifaces::cIGZWin *window, ifaces::cIGZWin *root, uint32_t anchorId);

// Adapters for game RVAs (this in ecx: primary or +8 face, calling member qualified).
struct cTSWinProcPopupAdapters {
    using Self = cTSWinProcPopup;
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x748f64
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);    // 0x7496dc
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);    // 0x749879
    static bool __fastcall OnTick(Self *self, void *, ifaces::cIGZWin *window);                                   // 0x7498ce
    static void __fastcall UpdateLayout(Self *self);                                                              // 0x74904d
    static int32_t __fastcall GetPointerHeightDelta(Self *self);                                                  // 0x748f8d

    static bool __fastcall LoadWindow(cITSWinProcPopup *face);                                                    // 0x748f02
    static bool __fastcall DestroyWindow(cITSWinProcPopup *face);                                                 // 0x748f39
    static void __fastcall Hide(cITSWinProcPopup *face);                                                          // 0x748fa8
    static void __fastcall Show(cITSWinProcPopup *face);                                                          // 0x7495da
    static bool __fastcall IsShown(cITSWinProcPopup *face);                                                       // 0x748ffe
    static void __fastcall SetAnchorPosition(cITSWinProcPopup *face, void *, int32_t x, int32_t y, uint32_t width); // 0x74955a
    static void __fastcall SetAvoidRect(cITSWinProcPopup *face, void *, const int32_t *rect);                     // 0x7495a7
    static void __fastcall SetAvoidPlacement(cITSWinProcPopup *face, void *, bool enable, uint32_t alignFlags);   // 0x7495b9
    static void __fastcall UnionAvoidRect(cITSWinProcPopup *face, void *, const int32_t *rect);                   // 0x748ea8
    static void __fastcall RequestShow(cITSWinProcPopup *face, void *, ifaces::cIGZWin *triggerWindow, uint32_t delayMs); // 0x74965d
    static void __fastcall SetPointerHeightDelta(cITSWinProcPopup *face, void *, int32_t deltaHeight);            // 0x74957a
    static void __fastcall SetPointerControl(cITSWinProcPopup *face, void *, uint32_t id, bool pointerAtBottom);  // 0x749596
    static void __fastcall SnapToAnchor(cITSWinProcPopup *face, void *, ifaces::cIGZWin *targetRoot);             // 0x748eeb
};
