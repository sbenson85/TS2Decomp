#pragma once
#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>

#include "game/owned.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSUIPropertyTable.h"

class cIGZWinBitmap;
class cITSInteraction;
struct cGZRect;

// Pie-menu sound keys (StaticInit.cpp slots 388-389) and default text colors (StaticInitValues.cpp slots 320-322).
// All five are uninitialised .data in Sims2EP9.exe (zero in the image, written at startup).
TS2_OWNED_STATIC(uint32_t, 10de530); // ui_piemenu_primary
TS2_OWNED_STATIC(uint32_t, 10de534); // ui_piemenu_secondary
TS2_OWNED_STATIC(uint32_t, 10dc100); // kPieMenuTextColorNormal default
TS2_OWNED_STATIC(uint32_t, 10dc104); // kPieMenuTextColorDisabled default
TS2_OWNED_STATIC(uint32_t, 10dc108); // kPieMenuTextColorHighlited default

inline uint32_t &PieMenuPrimarySoundKey() { return ts2_rva_10de530; }
inline uint32_t &PieMenuSecondarySoundKey() { return ts2_rva_10de534; }
inline uint32_t &PieMenuDefaultNormalColor() { return ts2_rva_10dc100; }
inline uint32_t &PieMenuDefaultDisabledColor() { return ts2_rva_10dc104; }
inline uint32_t &PieMenuDefaultHighlightedColor() { return ts2_rva_10dc108; }

// cITSWinPieMenu (IID 0x27d04a0d, 13 slots, +0xf8 face; vtable 0xdda504).
class cITSWinPieMenu : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x27d04a0d;

    virtual int32_t DoModal(int32_t targetObjectId, int32_t x, int32_t y, int32_t *outSelectedId) = 0; // 3, 0x5c7ccf
    virtual bool SetCenter(int32_t x, int32_t y) = 0;                                                  // 4, 0x5c8bed
    virtual bool AddItem(int32_t itemId, const cIGZString *path, uint32_t imagePrefix,
                         cITSInteraction *interaction) = 0;                                            // 5, 0x5c79a8
    virtual bool SetPerson(cIGZUnknown *person) = 0;                                                   // 6, 0x5c8c00
    virtual bool SetHeadSize(int32_t width, int32_t height) = 0;                                       // 7, 0x5c8f93
    virtual bool SetHeadCenter(int32_t x, int32_t y) = 0;                                              // 8, 0x5c8f7a
    virtual bool SetCenterItem(const cIGZString *title, uint32_t imagePrefix,
                               cITSInteraction *interaction, uint16_t iconMask) = 0;                   // 9, 0x5c8fbb
    virtual bool SetAnimateHead(bool animate) = 0;                                                     // 10, 0x5c80f0
    virtual bool SetIsMoreSubMenu(bool isMore) = 0;                                                    // 11, 0x5c8fac
    virtual void SetNestDepth(uint32_t depth) = 0;                                                     // 12, folded 0x5c8be0
};

// cPieMenuItemWinProc (vtable 0xdda548, 8 bytes): forwards item window messages to the parent cTSWinPieMenu.
class cPieMenuItemWinProc : public cRZWinProc4 {
public:
    static constexpr uint32_t kVTable = 0xdda548;
    static const void *OwnVTable();

    cPieMenuItemWinProc() = default;
    ~cPieMenuItemWinProc() override = default; // deleting: slot 5, 0x5c7967

    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x5c80d9
    bool HandlesMessage(ifaces::cIGZWin *window, uint32_t id, uint32_t p1, uint32_t p2, uint32_t p3) override; // slot 4, 0x5c80a4
};
static_assert(sizeof(cPieMenuItemWinProc) == 8, "cPieMenuItemWinProc layout");

// One entry in cTSWinPieMenu's item lists (0x94 bytes, CRT allocator).
struct PieMenuItem {
    cRZString mLabel;                   // +0x00 (0x20)
    cRZString mRemainingPath;           // +0x20 (0x20)
    cRZString mFullPath;                // +0x40 (0x20)
    int32_t mId = -1;                   // +0x60
    cIGZWin *mWindow = nullptr;         // +0x64 (not counted; owned as child of cTSWinPieMenu)
    uint32_t mImagePrefix = 0;          // +0x68
    int32_t mWindowX = 0;               // +0x6c
    int32_t mWindowY = 0;               // +0x70
    int32_t mPosX = 0;                  // +0x74
    int32_t mPosY = 0;                  // +0x78
    uint32_t mPlacement = 0;            // +0x7c (0=center, 1..8=radial sectors)
    uint32_t mEmoteType = 3;            // +0x80 (0=disgust, 1=surprise, 3=idle)
    cITSInteraction *mInteraction = nullptr; // +0x84 (not counted)
    uint16_t mIconMask = 0;             // +0x88
    std::list<PieMenuItem> mChildren;   // +0x8c (8 bytes)

    PieMenuItem() = default; // 0x5c7620
    PieMenuItem(const cIGZString &label, const cIGZString &remainingPath, const cIGZString &fullPath,
                uint32_t imagePrefix, uint32_t emoteType, int32_t id, uint16_t iconMask,
                cITSInteraction *interaction); // 0x5c7595
    PieMenuItem(const PieMenuItem &) = default; // 0x5c7489
    PieMenuItem &operator=(const PieMenuItem &) = default;
    ~PieMenuItem() = default; // 0x5c7841
};
static_assert(offsetof(PieMenuItem, mLabel) == 0x00, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mRemainingPath) == 0x20, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mFullPath) == 0x40, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mId) == 0x60, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mWindow) == 0x64, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mImagePrefix) == 0x68, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mWindowX) == 0x6c, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mWindowY) == 0x70, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mPosX) == 0x74, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mPosY) == 0x78, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mPlacement) == 0x7c, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mEmoteType) == 0x80, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mInteraction) == 0x84, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mIconMask) == 0x88, "PieMenuItem layout");
static_assert(offsetof(PieMenuItem, mChildren) == 0x8c, "PieMenuItem layout");
static_assert(sizeof(PieMenuItem) == 0x94, "PieMenuItem is 0x94 bytes");

// cTSWinPieMenu (CLSID 0x77d04a0d; RVAs 1.18.0.187): radial interaction pie menu with animated Sim head.
// Faces (RTTI order): cGZWin at +0 (vtable 0xdda24c, 173 slots), cITSWinPieMenu at +0xf8 (vtable 0xdda504, 13 slots).
// Size 0x288. Created only by COM factory 0x5c80ff (registered by cTSUICOMDirector).
class cTSWinPieMenu : public cGZWin, public cITSWinPieMenu {
public:
    static constexpr uint32_t kClassId = 0x77d04a0d;
    static constexpr uint32_t kVTable = 0xdda24c;     // cGZWin face (+0)
    static constexpr uint32_t kFaceVTable = 0xdda504; // cITSWinPieMenu face (+0xf8)
    static constexpr uint32_t kSize = 0x288;

    static constexpr uint32_t kModalCancel = 0x16cce0e5u;
    static constexpr uint32_t kModalSelect = 0x16cce0e6u;
    static constexpr uint32_t kModalMore = 0x16cce0e7u;
    static constexpr uint32_t kModalBack = 0x16cce0e8u;
    static constexpr uint32_t kModalMoreWrap = 0x16cce0e9u;

    static constexpr int32_t kItemNone = -1;
    static constexpr int32_t kItemCenter = -2;
    static constexpr int32_t kItemMore = -3;
    static constexpr int32_t kItemDisabledFlag12 = -4;
    static constexpr int32_t kItemDisabledFlag13 = -5;

    static constexpr uint32_t kPrefixPrimary = 0x98000000u;
    static constexpr uint32_t kPrefixSecondary = 0x96000000u;
    static constexpr uint32_t kPrefixDisabled = 0x76000000u;
    static constexpr uint32_t kSubQueueIconId = 0x99100200u;

    static constexpr uint32_t kDefaultFontId = 0x2966548bu;
    static constexpr uint32_t kHeadChildId = 0x17f02f06u;
    static constexpr uint32_t kPropBagChildId = 0x0bd726b1u;
    static constexpr uint32_t kItemTextChildId = 0xcb93e6fcu;
    static constexpr uint32_t kModalPropId = 0x030053d7u;
    static constexpr uint32_t kPersonHeadIid = 0x7c4db521u;
    static constexpr uint32_t kSceneDBShapeIid = 0xfc4f8bf7u;
    static constexpr uint32_t kPersonIid = 0x5a69d3d5u;
    static constexpr uint32_t kImageGroupId = 0x499db772u;

    static constexpr uint32_t kSoundPrimaryRva = 0x10de530u;   // ui_piemenu_primary
    static constexpr uint32_t kSoundSecondaryRva = 0x10de534u; // ui_piemenu_secondary
    static constexpr uint32_t kColorNormalRva = 0x10dc100u;
    static constexpr uint32_t kColorDisabledRva = 0x10dc104u;
    static constexpr uint32_t kColorHighlightedRva = 0x10dc108u;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    static cITSWinPieMenu *__cdecl Create(); // 0x5c80ff: COM factory (returns +0xf8 cITSWinPieMenu face)

    cTSWinPieMenu();                    // 0x5c7668
    ~cTSWinPieMenu() noexcept override; // 0x5c7877 (deleting: slot 170, 0x5c7986)
    cTSWinPieMenu(const cTSWinPieMenu &) = delete;
    cTSWinPieMenu &operator=(const cTSWinPieMenu &) = delete;

    // cIGZUnknown (shared by both faces; compiler emits +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x5c8b96 (thunk 0x5c8bce)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides (+0 face).
    bool DoMessage(cGZMessage *message) override;                                  // 3, 0x5c8058
    bool Activate() override;                                                      // 4, 0x5c8434
    bool Teardown() override;                                                      // 5, 0x5c9023
    bool ContainsScreenPoint(int32_t x, int32_t y) override;                       // 77, folded 0x1477b0 (returns true)
    bool RouteMouseMessage(WindowMessage *message) override;                       // 96, 0x5c88c0
    bool Draw() override;                                                          // 101, 0x5c83ce
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                     // 151, 0x5c8148
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;                // 155, 0x5c816c
    bool OnMouseDownR(int32_t x, int32_t y, uint32_t keys) override;               // 156, 0x5c818d
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;                  // 157, 0x5c819c
    bool OnTick(uint32_t counter) override;                                        // 164, 0x5c82af

    // cITSWinPieMenu (+0xf8 face).
    int32_t DoModal(int32_t targetObjectId, int32_t x, int32_t y, int32_t *outSelectedId) override; // 3, 0x5c7ccf
    bool SetCenter(int32_t x, int32_t y) override;                                                  // 4, 0x5c8bed
    bool AddItem(int32_t itemId, const cIGZString *path, uint32_t imagePrefix,
                 cITSInteraction *interaction) override;                                            // 5, 0x5c79a8
    bool SetPerson(cIGZUnknown *person) override;                                                   // 6, 0x5c8c00
    bool SetHeadSize(int32_t width, int32_t height) override;                                       // 7, 0x5c8f93
    bool SetHeadCenter(int32_t x, int32_t y) override;                                              // 8, 0x5c8f7a
    bool SetCenterItem(const cIGZString *title, uint32_t imagePrefix,
                       cITSInteraction *interaction, uint16_t iconMask) override;                   // 9, 0x5c8fbb
    bool SetAnimateHead(bool animate) override;                                                     // 10, 0x5c80f0
    bool SetIsMoreSubMenu(bool isMore) override;                                                    // 11, 0x5c8fac
    void SetNestDepth(uint32_t depth) override;                                                     // 12, folded 0x5c8be0

    // Internal helpers (0x5c....).
    static bool IsDisabledItemId(int32_t itemId);                                                   // 0x5c88ac
    void CollectLeafItems(const PieMenuItem &item, std::list<PieMenuItem> &out);                    // 0x5c7c8a
    void PlayIdleAnim();                                                                            // 0x5c9108
    bool IsPointInItemWindow(int32_t itemId, int32_t x, int32_t y);                                 // 0x5c929e
    void CreateCenterItemWindow(const cGZRect &bounds);                                             // 0x5c92e7
    bool SetItemPartImage(uint32_t imageId, cIGZWinBitmap **outBitmap);                             // 0x5c944c
    bool CreateItemWindow(PieMenuItem *item);                                                       // 0x5c9547
    float ComputeAngleStep(int32_t count);                                                          // 0x5ca267
    bool PositionItem(PieMenuItem *item, int32_t x, int32_t y, int32_t dx, int32_t dy, float angle); // 0x5ca29e
    void EndModalWithMessage(uint32_t msgId);                                                       // 0x5ca38a
    void FitOnScreen(cGZRect *bounds);                                                              // 0x5ca399
    cIGZWin *GetHeadWindow();                                                                       // 0x5ca4b1
    void UnhighlightItem(int32_t itemId);                                                           // 0x5ca4d6
    bool LayoutItems(std::list<PieMenuItem> *items);                                                // 0x5ca658
    bool LayoutItemWindow(PieMenuItem *item);                                                       // 0x5caaec
    void HighlightItem(int32_t itemId);                                                             // 0x5cac80
    int32_t CreateSubMenu(int32_t targetObjectId, std::list<PieMenuItem> items, int32_t x, int32_t y,
                          int32_t *outSelectedId, const PieMenuItem *centerItem, bool isMoreSubMenu); // 0x5cae56

    int32_t mSelectedItemId = kItemNone;              // +0x0fc
    int32_t mCancelBoundary = 30;                     // +0x100
    int32_t mGesturePickBoundary = 35;                // +0x104
    int32_t mCenterX = 0;                             // +0x108
    int32_t mCenterY = 0;                             // +0x10c
    int32_t mOrigCenterX = 0;                         // +0x110
    int32_t mOrigCenterY = 0;                         // +0x114
    int32_t mMarginX = 1;                             // +0x118
    int32_t mMarginY = 1;                             // +0x11c
    cRZString mTitle;                                 // +0x120 (0x20)
    PieMenuItem mCenterItem;                          // +0x140 (0x94)
    cRZAutoRefCount<cIGZUnknown> mPerson;             // +0x1d4
    int32_t mHeadWidth = 0;                           // +0x1d8
    int32_t mHeadHeight = 0;                          // +0x1dc
    int32_t mHeadCenterX = 0;                         // +0x1e0
    int32_t mHeadCenterY = 0;                         // +0x1e4
    bool mIsMoreSubMenu = false;                      // +0x1e8
    uint32_t mNestDepth = 0;                          // +0x1ec
    cRZAutoRefCount<cIGZWin> mHeadWin;                // +0x1f0
    cRZAutoRefCount<cIGZScriptableControlSet> mScriptSet; // +0x1f4
    cTSUIPropertyTable mProps;                        // +0x1f8 (0x24)
    // Unused 4 bytes: none of the class's 42 functions touches +0x21c..+0x21f.
    uint32_t mUnidentified21C = 0;                    // +0x21c
    cRZRandom mRandom{};                              // +0x220 (0x0c)
    // Unused 12 bytes: none of the class's 42 functions touches +0x22c..+0x237. The other owners of a cRZRandom have
    // them too.
    uint8_t mUnidentified22C[12]{};                   // +0x22c
    bool mAnimateHead = true;                         // +0x238
    int16_t mTargetObjectId = 0;                      // +0x23a
    bool mGestureDragActive = false;                  // +0x23c
    bool mMouseDownInItem = false;                    // +0x23d
    int32_t mItemRadius = 68;                         // +0x240
    uint32_t mFontId = 0;                             // +0x244
    uint32_t mTextColorNormal = 0;                    // +0x248
    uint32_t mTextColorDisabled = 0;                  // +0x24c
    uint32_t mTextColorHighlighted = 0;               // +0x250
    std::list<PieMenuItem> mItems;                    // +0x254 (0x08)
    std::list<PieMenuItem> mOverflowItems;            // +0x25c (0x08)
    std::unordered_map<int32_t, PieMenuItem *> mItemMap; // +0x264 (0x20)
    cRZAutoRefCount<cIGZFont> mFont;                  // +0x284
};

static_assert(offsetof(cTSWinPieMenu, mSelectedItemId) == 0x0fc, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mCancelBoundary) == 0x100, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mGesturePickBoundary) == 0x104, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mCenterX) == 0x108, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mCenterY) == 0x10c, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mOrigCenterX) == 0x110, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mOrigCenterY) == 0x114, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mMarginX) == 0x118, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mMarginY) == 0x11c, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mTitle) == 0x120, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mCenterItem) == 0x140, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mPerson) == 0x1d4, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mHeadWidth) == 0x1d8, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mHeadHeight) == 0x1dc, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mHeadCenterX) == 0x1e0, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mHeadCenterY) == 0x1e4, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mIsMoreSubMenu) == 0x1e8, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mNestDepth) == 0x1ec, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mHeadWin) == 0x1f0, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mScriptSet) == 0x1f4, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mProps) == 0x1f8, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mRandom) == 0x220, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mAnimateHead) == 0x238, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mTargetObjectId) == 0x23a, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mGestureDragActive) == 0x23c, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mMouseDownInItem) == 0x23d, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mItemRadius) == 0x240, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mFontId) == 0x244, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mTextColorNormal) == 0x248, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mTextColorDisabled) == 0x24c, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mTextColorHighlighted) == 0x250, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mItems) == 0x254, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mOverflowItems) == 0x25c, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mItemMap) == 0x264, "cTSWinPieMenu layout");
static_assert(offsetof(cTSWinPieMenu, mFont) == 0x284, "cTSWinPieMenu layout");
static_assert(sizeof(cTSWinPieMenu) == cTSWinPieMenu::kSize, "cTSWinPieMenu is 0x288 bytes");
