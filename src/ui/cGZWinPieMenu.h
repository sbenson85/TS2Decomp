#pragma once
#include <bit>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "ui/cIGZLegacyImage.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h" // cGZRect
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

class cIGZFont;
class cIGZWinPieMenu;

// Control interface attached to an individual pie-menu item (slot 3 returns its cIGZWin face).
class cIGZWinPieMenuItemControl : public cIGZUnknown {
public:
    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 3 (+0x0c)
};

// Optional custom-draw / custom-measure delegate attached via cIGZWinPieMenu::SetCustomDraw (slot 56).
class cIGZWinPieMenuCustomDraw : public cIGZUnknown {
public:
    virtual bool MeasureItem(cIGZWinPieMenu *menu, int32_t itemIndex, const cIGZString *itemText,
                             cGZRect *outRect) = 0; // slot 3 (+0x0c)
    virtual bool MeasureTitle(cIGZWinPieMenu *menu, const cIGZString *title,
                              cGZRect *outRect) = 0; // slot 4 (+0x10)
    virtual bool DrawItem(cIGZWinPieMenu *menu, int32_t itemIndex, const cIGZString *title, int32_t x, int32_t y,
                          int32_t width, int32_t height, uint32_t textColor,
                          uint32_t nativeBgColor) = 0; // slot 5 (+0x14)
    virtual void GetItemTextOffset(cIGZWinPieMenu *menu, int32_t itemIndex, const cIGZString *itemText,
                                   int32_t *outOffsetX, int32_t *outOffsetY) = 0; // slot 6 (+0x18)
    virtual void PostDrawItem(cIGZWinPieMenu *menu, int32_t itemIndex, const cIGZString *title, int32_t x, int32_t y,
                              int32_t width, int32_t height, uint32_t textColor,
                              uint32_t nativeBgColor) = 0; // slot 7 (+0x1c)
    virtual bool DrawTitle(cIGZWinPieMenu *menu, const cIGZString *title, int32_t x, int32_t y, int32_t width,
                           int32_t height, uint32_t textColor, uint32_t nativeBgColor) = 0; // slot 8 (+0x20)
    virtual void GetTitleTextOffset(cIGZWinPieMenu *menu, const cIGZString *itemText, int32_t *outOffsetX,
                                    int32_t *outOffsetY) = 0; // slot 9 (+0x24)
    virtual void PostDrawTitle(cIGZWinPieMenu *menu, const cIGZString *title, int32_t x, int32_t y, int32_t width,
                               int32_t height, uint32_t textColor, uint32_t nativeBgColor) = 0; // slot 10 (+0x28)
};

// cIGZWinPieMenu (iid 0x1aad4a4a; cGZWinPieMenu's +0xf8 face, vtable 0xe59a5c, 57 slots).
class cIGZWinPieMenu : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x1aad4a4a;
    static constexpr uint32_t kClassID = 0x86cb8b28;

    virtual cIGZWin *GetWindow() = 0;                                                       // 3 (folded 0x5b8509)
    virtual float GetPi() = 0;                                                              // 4, 0x96af92
    virtual void ClearItems() = 0;                                                          // 5, 0x969d4e
    virtual bool AddItem(const cIGZString *text, cIGZWinPieMenuItemControl *control) = 0;   // 6, 0x96a991
    virtual bool SetSelection(int32_t index, bool confirm) = 0;                             // 7, 0x96b197
    virtual int32_t GetSelection() = 0;                                                     // 8 (folded 0x147a30)
    virtual bool Layout() = 0;                                                              // 9, 0x96a9c6
    virtual bool UpdateLayoutAndArea() = 0;                                                 // 10, 0x96b095
    virtual int32_t GetItemCount() = 0;                                                     // 11, 0x96a861
    virtual int32_t HitTest(int32_t x, int32_t y) = 0;                                      // 12, 0x969b6a
    virtual void SetItemEnabled(int32_t index, bool enabled) = 0;                           // 13, 0x96a043
    virtual float GetLastDistance() = 0;                                                    // 14 (folded 0x23013a)
    virtual float GetLastAngle() = 0;                                                       // 15, 0x96a85a
    virtual int32_t GetInnerRadius() = 0;                                                   // 16 (folded 0x24bda0)
    virtual void SetInnerRadius(int32_t radius) = 0;                                        // 17 (folded 0x479930)
    virtual int32_t GetSelectedIndex() = 0;                                                 // 18 (=slot 8, 0x147a30)
    virtual uint32_t GetOuterRadius() = 0;                                                  // 19 (folded 0x155e40)
    virtual void SetOuterRadius(uint32_t radius) = 0;                                       // 20 (folded 0x470710)
    virtual uint32_t GetCancelOutsideOuterRadius() = 0;                                     // 21 (folded 0x254fd0)
    virtual void SetCancelOutsideOuterRadius(uint32_t enabled) = 0;                         // 22 (folded 0x4a71d0)
    virtual bool IsOpen() = 0;                                                              // 23 (folded 0x6865bc)
    virtual int32_t GetMenuLeft() = 0;                                                      // 24 (folded 0x255730)
    virtual int32_t GetMenuTop() = 0;                                                       // 25 (folded 0x1d3db0)
    virtual int32_t GetAnchorX() = 0;                                                       // 26 (folded 0x229b60)
    virtual int32_t GetAnchorY() = 0;                                                       // 27 (folded 0x230120)
    virtual int32_t GetOriginX() = 0;                                                       // 28 (folded 0x22fca0)
    virtual int32_t GetOriginY() = 0;                                                       // 29 (folded 0x254bb0)
    virtual int32_t GetSelectedCenterX() = 0;                                               // 30, 0x96a7ea
    virtual int32_t GetSelectedCenterY() = 0;                                               // 31, 0x96a822
    virtual void SetTitle(const cIGZString *text) = 0;                                      // 32, 0x96b263
    virtual bool GetTitle(cIGZString *outText) = 0;                                         // 33 (folded 0x96a874)
    virtual void SetCenterImage(cIGZLegacyImage *image) = 0; // 34 (thunk 0x607543 -> 0x142080; eax-ignored: RZUnknownSlot::Assign returns slot address)
    virtual void SetFont(cIGZFont *font) = 0;                // 35 (thunk 0x239787 -> 0x142080; eax-ignored: RZUnknownSlot::Assign returns slot address)
    virtual cIGZFont *GetFont() = 0;                                                        // 36 (folded 0x149d00)
    virtual void SetNormalTextColorRGB(uint8_t r, uint8_t g, uint8_t b) = 0;                // 37, 0x96b10d
    virtual void SetNormalTextColor(uint32_t nativeColor) = 0;                              // 38 (folded 0x14a260)
    virtual void SetHighlightTextColorRGB(uint8_t r, uint8_t g, uint8_t b) = 0;             // 39, 0x96b0e9
    virtual void SetHighlightTextColor(uint32_t nativeColor) = 0;                           // 40 (folded 0x149c60)
    virtual void SetTitleTextColorRGB(uint8_t r, uint8_t g, uint8_t b) = 0;                 // 41, 0x96b173
    virtual void SetTitleTextColor(uint32_t nativeColor) = 0;                               // 42 (folded 0x1eeb80)
    virtual void SetStartSector(int32_t sector) = 0;                                        // 43 (folded 0x230b00)
    virtual void SetCenterPadding(int32_t padding) = 0;                                     // 44 (folded 0x739a30)
    virtual void SetMouseDownConfirms(int32_t confirms) = 0;                                // 45 (folded 0x739b90)
    virtual void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) = 0;     // 46 (thunk 0x96b0de -> cGZWin::SetArea)
    virtual uint32_t DoModalPopup(int32_t x, int32_t y, int32_t clickMode, int32_t autoClose) = 0; // 47, 0x96af99
    virtual void StartPopup(int32_t x, int32_t y, int32_t clickMode, int32_t autoClose) = 0;       // 48, 0x96afd2
    virtual uint32_t RunModal() = 0;                                                               // 49, 0x96b03e
    virtual void FinishPopup() = 0;                                                                // 50, 0x96b02c
    virtual void Popup(int32_t x, int32_t y, int32_t clickMode, int32_t autoClose) = 0;            // 51, 0x9698ef
    virtual void Hide() = 0;                                                                       // 52, 0x96a0b9
    virtual void SetRadii(int32_t cardinalRadius, int32_t diagonalRadius) = 0;                     // 53, 0x96b15c
    virtual void EndModal(int32_t result) = 0;                                                     // 54, 0x96a075
    virtual void Close() = 0;                                                                      // 55, 0x96a0ad
    virtual bool SetCustomDraw(cIGZWinPieMenuCustomDraw *customDraw) = 0;                          // 56, 0x96b131
};

// cGZWinPieMenu: radial pie-menu popup window (RVAs 1.18.0.187).
// Created by COM class 0x86cb8b28 factory 0x92f7f7 (returns the +0xf8 cIGZWinPieMenu face).
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe5979c, 175 slots: cGZWin's 173 plus slots 173..174),
// cIGZWinPieMenu at +0xf8 (vtable 0xe59a5c, 57 slots). Size 0x1c4 (deleting dtor frees 0x1c4 bytes).
class cGZWinPieMenu : public cGZWin, public cIGZWinPieMenu {
public:
    static constexpr uint32_t kVTable = 0xe5979c;        // cGZWin face (+0)
    static constexpr uint32_t kPieMenuVTable = 0xe59a5c; // cIGZWinPieMenu face (+0xf8)
    static constexpr uint32_t kSize = 0x1c4;
    static constexpr uint32_t kClassID = cIGZWinPieMenu::kClassID;

    static constexpr uint32_t kDefaultFontId = 0x68963c4c;
    static constexpr uint32_t kDefaultCenterImageId = 0xa8963ee8;
    static constexpr uint32_t kDefaultShadowColor = 0x8000000u;

    static constexpr uint8_t kDefaultNormalR = 185;
    static constexpr uint8_t kDefaultNormalG = 185;
    static constexpr uint8_t kDefaultNormalB = 208;
    static constexpr uint8_t kDefaultHighlightR = 0;
    static constexpr uint8_t kDefaultHighlightG = 255;
    static constexpr uint8_t kDefaultHighlightB = 255;
    static constexpr uint8_t kDefaultTitleR = 255;
    static constexpr uint8_t kDefaultTitleG = 255;
    static constexpr uint8_t kDefaultTitleB = 255;
    static constexpr uint8_t kDefaultBgR = 118;
    static constexpr uint8_t kDefaultBgG = 118;
    static constexpr uint8_t kDefaultBgB = 118;

    static constexpr uint32_t kNotifyMouseMove = 0x1aad67d4;
    static constexpr uint32_t kNotifySelectionChanged = 0x1aad67d5;
    static constexpr uint32_t kNotifyItemChosen = 0x1aad67d6;
    static constexpr uint32_t kNotifyCancelled = 0x1aad67d7;
    static constexpr uint32_t kNotifyKeyChar = 0x1aad67d8;
    static constexpr uint32_t kNotifyKeyDown = 0x1aad67d9;

    static constexpr uint32_t kKeyEscape = 0x1bu;
    static constexpr uint32_t kEndModalEventType = 0xfu;

    static constexpr float kPi = 3.1415927f;        // 0xa0da77d8
    static constexpr float kTwoPi = 6.2831855f;     // 0xa0da20f0
    static constexpr float kThreePi = 9.424778f;    // 0xa0e59b40
    static constexpr float kQuarterPi = 0.7853982f; // 0xa0db1dcc

    // One entry in mItems (0x3c bytes).
    struct PieMenuItem {
        cRZString mText;                                         // +0x00 (0x20 bytes)
        cRZAutoRefCount<cIGZWinPieMenuItemControl> mControl;     // +0x20
        bool mEnabled;                                           // +0x24
        float mAngle;                                            // +0x28
        int32_t mX;                                              // +0x2c
        int32_t mY;                                              // +0x30
        int32_t mWidth;                                          // +0x34
        int32_t mHeight;                                         // +0x38

        PieMenuItem(const cIGZString *text, cIGZWinPieMenuItemControl *control); // 0x96967a
        ~PieMenuItem();                                                          // 0x9697f0
        PieMenuItem(const PieMenuItem &other) = default;
        PieMenuItem &operator=(const PieMenuItem &other) = default;
    };

    static const void *OwnVTable();
    static const void *OwnPieMenuVTable();

    // 0x92f7f7: COM class 0x86cb8b28 factory (returns the +0xf8 cIGZWinPieMenu face).
    static cIGZWinPieMenu *__cdecl Create();

    cGZWinPieMenu();                    // 0x9696b2
    ~cGZWinPieMenu() noexcept override; // 0x96980e (deleting: slot 170, 0x9698cd)
    cGZWinPieMenu(const cGZWinPieMenu &) = delete;
    cGZWinPieMenu &operator=(const cGZWinPieMenu &) = delete;

    // cIGZUnknown, shared by both faces (compiler emits +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x96b05c (thunk 0x96b08a)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides (+0).
    bool Activate() override;                                                        // 4, 0x96a88a
    bool Teardown() override;                                                        // 5, 0x96b26b
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 64 / +0xf8 slot 46 (0x96b0de)
    bool Draw() override;                                                            // 101, 0x96a38c
    bool OnKeyChar(uint8_t ch) override;                                             // 150, 0x96a135
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                       // 151, 0x96a168
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;                  // 155, 0x96a1ca
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;                    // 157, 0x96a312
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;                  // 159, 0x96a220

    // cGZWinPieMenu's own virtual slots on the +0 face (slots 173..174).
    virtual void DrawRoundedRect(uint32_t fillColor, int32_t x, int32_t y, int32_t width, int32_t height); // 173, 0x969e5d
    virtual void DrawLabelBox(const char *text, int32_t itemIndex, uint32_t textLen, cIGZFont *font,
                              uint32_t textColor, uint32_t bgColor, int32_t x, int32_t y, int32_t width,
                              int32_t height); // 174, 0x969d71

    // cIGZWinPieMenu (+0xf8, 57 slots).
    cIGZWin *GetWindow() override { return static_cast<cGZWin *>(this); }                // 3 (folded 0x5b8509)
    float GetPi() override;                                                              // 4, 0x96af92
    void ClearItems() override;                                                          // 5, 0x969d4e
    bool AddItem(const cIGZString *text, cIGZWinPieMenuItemControl *control) override;   // 6, 0x96a991
    bool SetSelection(int32_t index, bool confirm) override;                             // 7, 0x96b197
    int32_t GetSelection() override { return mSelectedIndex; }                           // 8 (folded 0x147a30)
    bool Layout() override;                                                              // 9, 0x96a9c6
    bool UpdateLayoutAndArea() override;                                                 // 10, 0x96b095
    int32_t GetItemCount() override;                                                     // 11, 0x96a861
    int32_t HitTest(int32_t x, int32_t y) override;                                      // 12, 0x969b6a
    void SetItemEnabled(int32_t index, bool enabled) override;                           // 13, 0x96a043
    float GetLastDistance() override { return mLastDistance; }                           // 14 (folded 0x23013a)
    float GetLastAngle() override;                                                       // 15, 0x96a85a
    int32_t GetInnerRadius() override { return mInnerRadius; }                           // 16 (folded 0x24bda0)
    void SetInnerRadius(int32_t radius) override { mInnerRadius = radius; }              // 17 (folded 0x479930)
    int32_t GetSelectedIndex() override { return mSelectedIndex; }                       // 18 (=slot 8, 0x147a30)
    uint32_t GetOuterRadius() override { return mOuterRadius; }                          // 19 (folded 0x155e40)
    void SetOuterRadius(uint32_t radius) override { mOuterRadius = radius; }             // 20 (folded 0x470710)
    uint32_t GetCancelOutsideOuterRadius() override { return mCancelOutsideOuterRadius; } // 21 (folded 0x254fd0)
    void SetCancelOutsideOuterRadius(uint32_t enabled) override { mCancelOutsideOuterRadius = enabled; } // 22 (folded 0x4a71d0)
    bool IsOpen() override { return mIsOpen; }                                           // 23 (folded 0x6865bc)
    int32_t GetMenuLeft() override { return mMenuLeft; }                                 // 24 (folded 0x255730)
    int32_t GetMenuTop() override { return mMenuTop; }                                   // 25 (folded 0x1d3db0)
    int32_t GetAnchorX() override { return mAnchorX; }                                   // 26 (folded 0x229b60)
    int32_t GetAnchorY() override { return mAnchorY; }                                   // 27 (folded 0x230120)
    int32_t GetOriginX() override { return mOriginX; }                                   // 28 (folded 0x22fca0)
    int32_t GetOriginY() override { return mOriginY; }                                   // 29 (folded 0x254bb0)
    int32_t GetSelectedCenterX() override;                                               // 30, 0x96a7ea
    int32_t GetSelectedCenterY() override;                                               // 31, 0x96a822
    void SetTitle(const cIGZString *text) override;                                      // 32, 0x96b263
    bool GetTitle(cIGZString *outText) override;                                         // 33 (folded 0x96a874)
    void SetCenterImage(cIGZLegacyImage *image) override; // 34 (thunk 0x607543 -> 0x142080; eax-ignored: RZUnknownSlot::Assign returns slot address)
    void SetFont(cIGZFont *font) override;                // 35 (thunk 0x239787 -> 0x142080; eax-ignored: RZUnknownSlot::Assign returns slot address)
    cIGZFont *GetFont() override { return mFont.Get(); }                                 // 36 (folded 0x149d00)
    void SetNormalTextColorRGB(uint8_t r, uint8_t g, uint8_t b) override;                // 37, 0x96b10d
    void SetNormalTextColor(uint32_t nativeColor) override { mNormalTextColor = nativeColor; } // 38 (folded 0x14a260)
    void SetHighlightTextColorRGB(uint8_t r, uint8_t g, uint8_t b) override;             // 39, 0x96b0e9
    void SetHighlightTextColor(uint32_t nativeColor) override { mHighlightTextColor = nativeColor; } // 40 (folded 0x149c60)
    void SetTitleTextColorRGB(uint8_t r, uint8_t g, uint8_t b) override;                 // 41, 0x96b173
    void SetTitleTextColor(uint32_t nativeColor) override { mTitleTextColor = nativeColor; } // 42 (folded 0x1eeb80)
    void SetStartSector(int32_t sector) override { mStartSector = sector; }              // 43 (folded 0x230b00)
    void SetCenterPadding(int32_t padding) override { mCenterPadding = padding; }        // 44 (folded 0x739a30)
    void SetMouseDownConfirms(int32_t confirms) override { mMouseDownConfirms = confirms; } // 45 (folded 0x739b90)
    uint32_t DoModalPopup(int32_t x, int32_t y, int32_t clickMode, int32_t autoClose) override; // 47, 0x96af99
    void StartPopup(int32_t x, int32_t y, int32_t clickMode, int32_t autoClose) override;       // 48, 0x96afd2
    uint32_t RunModal() override;                                                               // 49, 0x96b03e
    void FinishPopup() override;                                                                // 50, 0x96b02c
    void Popup(int32_t x, int32_t y, int32_t clickMode, int32_t autoClose) override;            // 51, 0x9698ef
    void Hide() override;                                                                       // 52, 0x96a0b9
    void SetRadii(int32_t cardinalRadius, int32_t diagonalRadius) override;                     // 53, 0x96b15c
    void EndModal(int32_t result) override;                                                     // 54, 0x96a075
    void Close() override;                                                                      // 55, 0x96a0ad
    bool SetCustomDraw(cIGZWinPieMenuCustomDraw *customDraw) override;                          // 56, 0x96b131

    // Fields past cGZWin (+0..+0xf7) and cIGZWinPieMenu vptr (+0xf8).
    int32_t mSelectedIndex;                       // +0x0fc (-1 = none)
    uint32_t mNormalTextColor;                    // +0x100
    uint32_t mHighlightTextColor;                 // +0x104
    uint32_t mTitleTextColor;                     // +0x108
    cRZAutoRefCount<cIGZFont> mFont;              // +0x10c
    cRZAutoRefCount<cIGZLegacyImage> mCenterImage; // +0x110
    cRZString mTitle;                             // +0x114 (0x20 bytes)
    int32_t mCenterImageX;                        // +0x134
    int32_t mCenterImageY;                        // +0x138
    int32_t mCenterImageWidth;                    // +0x13c
    int32_t mCenterImageHeight;                   // +0x140
    int32_t mTitleX;                              // +0x144
    int32_t mTitleY;                              // +0x148
    int32_t mTitleWidth;                          // +0x14c
    int32_t mTitleHeight;                         // +0x150
    int32_t mAnchorX;                             // +0x154
    int32_t mAnchorY;                             // +0x158
    int32_t mOriginX;                             // +0x15c
    int32_t mOriginY;                             // +0x160
    int32_t mMenuLeft;                            // +0x164
    int32_t mMenuTop;                             // +0x168
    int32_t mMenuWidth;                           // +0x16c
    int32_t mMenuHeight;                          // +0x170
    bool mIsOpen;                                 // +0x174
    bool mTrackingMouse;                          // +0x175
    bool mClickToSelect;                          // +0x176
    // Unused: zeroed by the ctor (0x9696b2); none of the class's 47 functions reads or writes it.
    uint32_t mUnidentified178;                    // +0x178
    bool mWasClamped;                             // +0x17c (untouched by ctor; set in Popup)
    bool mUseTitleColorOnSelect;                  // +0x17d
    int32_t mSectorCount;                         // +0x180
    int32_t mStartSector;                         // +0x184
    int32_t mInnerRadius;                         // +0x188
    float mLastDistance;                          // +0x18c
    float mLastAngle;                             // +0x190
    int32_t mCenterPadding;                       // +0x194 (8 at construction)
    int32_t mMouseDownConfirms;                   // +0x198 (1 at construction)
    uint32_t mOuterRadius;                        // +0x19c
    uint32_t mCancelOutsideOuterRadius;           // +0x1a0
    int32_t mAutoClose;                           // +0x1a4 (1 at construction)
    int32_t mCardinalRadius;                      // +0x1a8 (40 at construction)
    int32_t mDiagonalRadius;                      // +0x1ac (20 at construction)
    bool mIsModal;                                // +0x1b0
    cIGZWinPieMenuCustomDraw *mCustomDraw;        // +0x1b4 (counted manually: release-old, store, addref-new)
    std::vector<PieMenuItem> mItems;              // +0x1b8 (12 bytes)

private:
    ifaces::cIGZWin *NotifyTarget() const { return std::bit_cast<ifaces::cIGZWin *>(mUserData); }
    uint32_t SelfWord() { return std::bit_cast<uint32_t>(static_cast<cGZWin *>(this)); }
};

static_assert(sizeof(cGZWinPieMenu::PieMenuItem) == 0x3c, "cGZWinPieMenu::PieMenuItem size");
static_assert(sizeof(cGZWinPieMenu) == cGZWinPieMenu::kSize, "cGZWinPieMenu size");
static_assert(offsetof(cGZWinPieMenu, mSelectedIndex) == 0x0fc, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mNormalTextColor) == 0x100, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mHighlightTextColor) == 0x104, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mTitleTextColor) == 0x108, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mFont) == 0x10c, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mCenterImage) == 0x110, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mTitle) == 0x114, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mCenterImageX) == 0x134, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mCenterImageY) == 0x138, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mCenterImageWidth) == 0x13c, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mCenterImageHeight) == 0x140, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mTitleX) == 0x144, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mTitleY) == 0x148, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mTitleWidth) == 0x14c, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mTitleHeight) == 0x150, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mAnchorX) == 0x154, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mAnchorY) == 0x158, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mOriginX) == 0x15c, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mOriginY) == 0x160, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mMenuLeft) == 0x164, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mMenuTop) == 0x168, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mMenuWidth) == 0x16c, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mMenuHeight) == 0x170, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mIsOpen) == 0x174, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mTrackingMouse) == 0x175, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mClickToSelect) == 0x176, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mUnidentified178) == 0x178, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mWasClamped) == 0x17c, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mUseTitleColorOnSelect) == 0x17d, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mSectorCount) == 0x180, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mStartSector) == 0x184, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mInnerRadius) == 0x188, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mLastDistance) == 0x18c, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mLastAngle) == 0x190, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mCenterPadding) == 0x194, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mMouseDownConfirms) == 0x198, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mOuterRadius) == 0x19c, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mCancelOutsideOuterRadius) == 0x1a0, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mAutoClose) == 0x1a4, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mCardinalRadius) == 0x1a8, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mDiagonalRadius) == 0x1ac, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mIsModal) == 0x1b0, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mCustomDraw) == 0x1b4, "cGZWinPieMenu layout");
static_assert(offsetof(cGZWinPieMenu, mItems) == 0x1b8, "cGZWinPieMenu layout");

struct cGZWinPieMenuAdapters {
    static cGZWinPieMenu *__fastcall Construct(void *memory, void *);               // 0x9696b2
    static void __fastcall DestroyItem(cGZWinPieMenu::PieMenuItem *item, void *);   // 0x9697f0
};
