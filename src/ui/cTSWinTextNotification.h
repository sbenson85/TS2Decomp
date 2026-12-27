#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZFrameworkHelpers.h"
#include "ui/cTSWinNotification.h"
#include "ui/cTSWinProcThumbnail.h"

class cIGZFont;
class cIGZString;
class cIGZWin;
class cIGZWinBtn;
class cITSObjectSelector;

namespace ui_text {

// 0x6c76d9 (82 bytes, __cdecl): sums the byte lengths returned by font->BreakLine(..., width, nullptr, 2) across up to
// `maxLines` lines (stopping early if BreakLine returns 0). Shared by cTSWinTextNotification::SetContent (0x6c7d49) and
// cTSWinProcTutorialProgressDialog::Show (0x7c8947).
int32_t __cdecl MeasureCharsFittingLines(cIGZFont *font, const cIGZString *text, int32_t width, int32_t maxLines);

} // namespace ui_text

// Typed face for cTSWinTextNotification (iid 0x6bc5f56d, class 0x6bc5f568, vtable 0xdecd10, 7 slots).
class cITSWinTextNotification : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6bc5f56d;
    static constexpr uint32_t kClassId = 0x6bc5f568;

    virtual cITSWinNotification *AsNotification() = 0;                                  // 3 (0x6c755d)
    virtual bool LoadLayout(uint32_t layoutId) = 0;                                     // 4 (0x6c777b)
    virtual void GetText(cIGZString *out) = 0;                                          // 5 (0x6c772b)
    virtual bool SetContent(const cIGZString *text, void *info, uint32_t objectId) = 0; // 6 (0x6c7d49)
};


// cTSWinTextNotification (0x1d0 bytes; RVAs 1.18.0.187): text notification popup window built on cTSWinNotification.
// Loads one of three UI script layout branches (0xa0000000 / 0xb0000000 / 0xc0000000), attaches thumbnail procedures
// to the primary/secondary portrait buttons, lays out single- or two-column wrapped notification text, and handles
// dismiss / focus-object / action-tree commands.
// Faces (RTTI order): cTSWinNotification (cGZWin at +0 vtable 0xdeca1c, cITSWinNotification at +0xf8 vtable 0xdeccd4),
// cITSWinTextNotification at +0x14c (vtable 0xdecd10, 7 slots).
class cTSWinTextNotification : public cTSWinNotification, public cITSWinTextNotification {
public:
    static constexpr uint32_t kSize = 0x1d0;
    static constexpr uint32_t kTextFaceOffset = 0x14c;
    static constexpr uint32_t kOriginalVTable = 0xdeca1c;
    static constexpr uint32_t kOriginalNotifVTable = 0xdeccd4;
    static constexpr uint32_t kOriginalTextVTable = 0xdecd10;

    static const void *OwnVTable();      // +0 (0xdeca1c)
    static const void *OwnNotifVTable(); // +0xf8 (0xdeccd4)
    static const void *OwnTextVTable();  // +0x14c (0xdecd10)

    static cITSWinTextNotification *__cdecl Create(); // 0x6c7633 (COM factory)

    cTSWinTextNotification();           // 0x6c72e8
    ~cTSWinTextNotification() noexcept override; // 0x6c7393 (deleting: slot 170, 0x6c7530)
    cTSWinTextNotification(const cTSWinTextNotification &) = delete;
    cTSWinTextNotification &operator=(const cTSWinTextNotification &) = delete;

    // cIGZUnknown / cGZWin overrides
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x6c7ce8 (thunks 0x6c7d33, 0x6c7d28)
    uint32_t AddRef() override { return cTSWinNotification::AddRef(); }   // 1
    uint32_t Release() override { return cTSWinNotification::Release(); } // 2
    bool Teardown() override;                                             // 5, 0x6c8654
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;       // 155, 0x6c76ca
    bool OnMouseDownR(int32_t x, int32_t y, uint32_t keys) override;      // 156, 0x6c76ca
    bool OnCommand(uint32_t command, uint32_t controlId) override;        // 165, 0x6c767c

    // cITSWinTextNotification (+0x14c)
    cITSWinNotification *AsNotification() override // 3, 0x6c755d
    {
        return static_cast<cITSWinNotification *>(this);
    }
    bool LoadLayout(uint32_t layoutId) override;                                     // 4, 0x6c777b
    void GetText(cIGZString *out) override;                                          // 5, 0x6c772b
    bool SetContent(const cIGZString *text, void *info, uint32_t objectId) override; // 6, 0x6c7d49

    // Internal helpers (also hooked at their original RVAs)
    void FocusObject();         // 0x6c756c: selects/focuses the subject Sim or lot object on the main toolbar
    bool TriggerActionTree();   // 0x7ad0fa: runs the notification's action tree (mPairFirst/mPairSecond)
    bool ConfigureThumbnail(cITSWinProcThumbnail *proc, cIGZWinBtn *btn, void *object, cITSObjectSelector *info,
                            bool useSmallIcon); // 0x6c8556

    int32_t mInitialWidth;              // +0x150 (face +0x04)
    int32_t mMaxWidth;                  // +0x154 (face +0x08)
    int32_t mInitialHeight;             // +0x158 (face +0x0c)
    int32_t mTextMarginLeft;            // +0x15c (face +0x10)
    int32_t mTextMarginTop;             // +0x160 (face +0x14)
    int32_t mTextMarginRight;           // +0x164 (face +0x18)
    int32_t mTextMarginBottom;          // +0x168 (face +0x1c)
    int32_t mFrameDeltaLeft;            // +0x16c (face +0x20)
    int32_t mFrameDeltaTop;             // +0x170 (face +0x24)
    int32_t mFrameDeltaRight;           // +0x174 (face +0x28)
    int32_t mFrameDeltaBottom;          // +0x178 (face +0x2c)
    int32_t mMinTextHeight;             // +0x17c (face +0x30)
    int32_t mMinTextWidth;              // +0x180 (face +0x34)
    int32_t mMaxTextWidth;              // +0x184 (face +0x38)
    uint32_t mLayoutType;               // +0x188 (face +0x3c)
    int16_t mObjectId;                  // +0x18c (face +0x40)
    RZUnknownSlot mTokenInfo;           // +0x190 (face +0x44) cITSObjectSelector
    RZUnknownSlot mControlSet;          // +0x194 (face +0x48) cIGZScriptableControlSet
    RZUnknownSlot mPrimaryThumbBtn;     // +0x198 (face +0x4c) cIGZWinBtn (child 0x3000)
    RZUnknownSlot mPrimaryThumbProc;    // +0x19c (face +0x50) cITSWinProcThumbnail (attached to 0x3001)
    RZUnknownSlot mSecondaryThumbBtn;   // +0x1a0 (face +0x54) cIGZWinBtn (child 0x3100)
    RZUnknownSlot mSecondaryThumbProc;  // +0x1a4 (face +0x58) cITSWinProcThumbnail (attached to 0x3101)
    RZUnknownSlot mPrimaryText;         // +0x1a8 (face +0x5c) cIGZWinText (child 0x6000)
    RZUnknownSlot mOverflowText;        // +0x1ac (face +0x60) cIGZWinText (child 0x6001)
    RZUnknownSlot mTextFrame;           // +0x1b0 (face +0x64) cIGZWin (child 0x4000)
    RZUnknownSlot mFooterA;             // +0x1b4 (face +0x68) cIGZWin (child 0x5000)
    RZUnknownSlot mFooterB;             // +0x1b8 (face +0x6c) cIGZWin (child 0x7000)
    RZUnknownSlot mLayoutRoot;          // +0x1bc (face +0x70) cIGZWin (0xa0000000 / 0xb0000000 / 0xc0000000)
    RZUnknownSlot mBottomBar;           // +0x1c0 (face +0x74) cIGZWin (child 0x1000)
    RZUnknownSlot mCloseBtn;            // +0x1c4 (face +0x78) cIGZWin (child 0x2000)
    RZUnknownSlot mDismissBtn;          // +0x1c8 (face +0x7c) cIGZWin (child 0x8000)
    RZUnknownSlot mActionBtn;           // +0x1cc (face +0x80) cIGZWin (child 0x9000)
};
static_assert(sizeof(cTSWinTextNotification) == cTSWinTextNotification::kSize, "layout");
static_assert(offsetof(cTSWinTextNotification, mInitialWidth) == 0x150, "layout");
static_assert(offsetof(cTSWinTextNotification, mObjectId) == 0x18c, "layout");
static_assert(offsetof(cTSWinTextNotification, mTokenInfo) == 0x190, "layout");
static_assert(offsetof(cTSWinTextNotification, mActionBtn) == 0x1cc, "layout");

extern "C" const uint8_t cTSWinTextNotification_Constructor; // 0x6c72e8
extern "C" const uint8_t cTSWinTextNotification_Destructor;  // 0x6c7393

extern "C" const OwnedVTable ts2_cTSWinTextNotification_vftable;
extern "C" const OwnedVTable ts2_cTSWinTextNotification_notif_vftable;
extern "C" const OwnedVTable ts2_cTSWinTextNotification_text_vftable;
inline const void *cTSWinTextNotification::OwnVTable() { return &ts2_cTSWinTextNotification_vftable; }
inline const void *cTSWinTextNotification::OwnNotifVTable() { return &ts2_cTSWinTextNotification_notif_vftable; }
inline const void *cTSWinTextNotification::OwnTextVTable() { return &ts2_cTSWinTextNotification_text_vftable; }

namespace cTSWinTextNotificationAdapters {
cTSWinTextNotification *__fastcall DeletingDestruct(void *self, void *, uint32_t flags);                // 0x6c7530
bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv);                          // 0x6c7ce8
bool __fastcall Teardown(void *self, void *);                                                           // 0x6c8654
bool __fastcall OnMouseDown(void *self, void *, int32_t x, int32_t y, uint32_t keys);                   // 0x6c76ca
bool __fastcall OnCommand(void *self, void *, uint32_t command, uint32_t controlId);                    // 0x6c767c
cITSWinNotification *__fastcall AsNotification(void *face, void *);                                     // 0x6c755d
bool __fastcall LoadLayout(void *face, void *, uint32_t layoutId);                                      // 0x6c777b
void __fastcall GetText(void *face, void *, cIGZString *out);                                           // 0x6c772b
bool __fastcall SetContent(void *face, void *, const cIGZString *text, void *info, uint32_t objectId);  // 0x6c7d49
void __fastcall FocusObject(void *self, void *);                                                        // 0x6c756c
bool __fastcall TriggerActionTree(void *self, void *);                                                  // 0x7ad0fa
bool __fastcall ConfigureThumbnail(void *self, void *, cITSWinProcThumbnail *proc, cIGZWinBtn *btn, void *object,
                                   cITSObjectSelector *info, uint32_t useSmallIcon);                    // 0x6c8556
} // namespace cTSWinTextNotificationAdapters
