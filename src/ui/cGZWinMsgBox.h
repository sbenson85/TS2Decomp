#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "rz/cRZString.h"
#include "ui/cGZWinDlg.h"

// cIGZWinMsgBox (iid 0x57c, 13 slots): the message-box face of cGZWinMsgBox (+0xfc, vtable 0xe56b34).
class cIGZWinMsgBox : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x57c;

    virtual cIGZWin *GetWindow() = 0;                                                         // slot 3, 0x95296f
    virtual bool InitText(const cIGZString *text, uint32_t style) = 0;                        // slot 4, 0x9529b5
    virtual bool InitTextAndCaption(const cIGZString *text, const cIGZString *caption,
                                    uint32_t style) = 0;                                      // slot 5, 0x952976
    virtual bool ShutdownBox() = 0;                                                           // slot 6, 0x9529e5
    virtual void SetCaptionBackgroundColorRGB(uint8_t red, uint8_t green, uint8_t blue) = 0;  // slot 7, 0x9533ed
    virtual void SetCaptionBackgroundColorNative(uint32_t nativeColor) = 0;                   // slot 8 (folded 0x1f9ac0)
    virtual cIGZWinBtn *GetFirstButton() = 0;                                                 // slot 9 (folded 0x147770)
    virtual cIGZWinBtn *GetLastButton() = 0;                                                  // slot 10 (folded 0x1457d0)
    virtual cIGZWinText *GetCaptionLabel() = 0;                                               // slot 11 (folded 0x147800)
    virtual cIGZWinText *GetMessageLabel() = 0;                                               // slot 12 (folded 0x1694c0)
};

// cGZWinMsgBox: modal message box dialog with optional caption bar, wrapped message text, 1-3 standard buttons,
// draggable client area, and bevel border (RVAs 1.18.0.187).
//
// Faces (RTTI order): cGZWinDlg / cGZWin at +0 (vtable 0xe56868, 173 slots), cIGZWinDlg at +0xf8 (vtable 0xe56b20,
// 4 slots), cIGZWinMsgBox at +0xfc (vtable 0xe56b34, 13 slots). Size 0x144 (deleting destructor 0x95294d frees 0x144).
class cGZWinMsgBox : public cGZWinDlg, public cIGZWinMsgBox {
public:
    static constexpr uint32_t kVTable = 0xe56868;       // cGZWin face (+0)
    static constexpr uint32_t kDlgVTable = 0xe56b20;    // cIGZWinDlg face (+0xf8)
    static constexpr uint32_t kMsgBoxVTable = 0xe56b34; // cIGZWinMsgBox face (+0xfc)
    static constexpr uint32_t kSize = 0x144;
    static const void *OwnVTable();
    static const void *OwnDlgVTable();
    static const void *OwnMsgBoxVTable();

    // Button window IDs and the button-click command message ID.
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kWindowId = 0xa999b756;
    static constexpr uint32_t kButtonAbort = 0x53018146;
    static constexpr uint32_t kButtonCancel = 0x53018147;
    static constexpr uint32_t kButtonIgnore = 0x53018148;
    static constexpr uint32_t kButtonNo = 0x53018149;
    static constexpr uint32_t kButtonOK = 0x5301814a;
    static constexpr uint32_t kButtonRetry = 0x5301814b;
    static constexpr uint32_t kButtonYes = 0x5301814c;

    // Message box styles (low 16 bits of mBoxStyle).
    enum Style : uint16_t {
        kStyleOK = 0,
        kStyleOKCancel = 1,
        kStyleRetryCancel = 2,
        kStyleYesNo = 3,
        kStyleYesNoCancel = 4,
        kStyleAbortRetryIgnore = 5,
    };

    // 0x92f7de: the COM class factory (cGZWinCOMDirector's class table); null when the allocation fails.
    static cGZWinMsgBox *__cdecl Create();

    cGZWinMsgBox();                     // 0x952874
    ~cGZWinMsgBox() noexcept override;  // 0x9528ea (deleting: slot 170, 0x95294d)
    cGZWinMsgBox(const cGZWinMsgBox &) = delete;
    cGZWinMsgBox &operator=(const cGZWinMsgBox &) = delete;

    // cIGZUnknown, shared across all three faces (compiler emits the +0xf8 and +0xfc adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x9533a9 (thunks 0x9533d7, 0x9533e2)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // slot 1 (folded 0x15e520)
    uint32_t Release() override { return cGZWin::Release(); } // slot 2 (0x932619)

    // cGZWin / cGZWinDlg overrides (+0).
    bool Activate() override;                                              // slot 4, 0x952b74
    bool Teardown() override;                                              // slot 5, 0x953411
    bool Draw() override;                                                  // slot 101, 0x952af1
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;             // slot 151, 0x952a1a
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;        // slot 155, 0x952a54
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;          // slot 157, 0x952abc
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;        // slot 159, 0x952a82
    bool OnCommand(uint32_t commandId, uint32_t buttonId) override;        // slot 165, 0x9529f0

    // cIGZWinMsgBox overrides (+0xfc).
    cIGZWin *GetWindow() override { return this; }                         // slot 3, 0x95296f
    bool InitText(const cIGZString *text, uint32_t style) override;        // slot 4, 0x9529b5
    bool InitTextAndCaption(const cIGZString *text, const cIGZString *caption,
                            uint32_t style) override;                      // slot 5, 0x952976
    bool ShutdownBox() override { return Teardown(); }                     // slot 6, 0x9529e5
    void SetCaptionBackgroundColorRGB(uint8_t red, uint8_t green, uint8_t blue) override; // slot 7, 0x9533ed
    void SetCaptionBackgroundColorNative(uint32_t nativeColor) override { mCaptionBgColor = nativeColor; } // slot 8 (0x1f9ac0)
    cIGZWinBtn *GetFirstButton() override { return mFirstButton; }         // slot 9 (0x147770)
    cIGZWinBtn *GetLastButton() override { return mLastButton; }           // slot 10 (0x1457d0)
    cIGZWinText *GetCaptionLabel() override { return mCaptionLabel; }      // slot 11 (0x147800)
    cIGZWinText *GetMessageLabel() override { return mMessageLabel; }      // slot 12 (0x1694c0)

    // 0x95348c (703 bytes): creates, styles, labels, and inserts a standard message-box button.
    __declspec(noinline) cIGZWinBtn *CreateButton(uint32_t buttonId);

    cRZString mMessageText;            // +0x100
    uint32_t mBoxStyle;                // +0x120 (low 16 bits select Style)
    uint32_t mCaptionBgColor;          // +0x124 native colour for the caption bar
    cIGZWinBtn *mFirstButton;          // +0x128 counted
    cIGZWinBtn *mLastButton;           // +0x12c counted
    cIGZWinText *mCaptionLabel;        // +0x130 counted
    cIGZWinText *mMessageLabel;        // +0x134 counted
    cIGZBuffer *mBackgroundBuffer;     // +0x138 optional background texture buffer
    uint32_t mBevelLightColor;         // +0x13c top-left bevel colour (0xffffffff in Activate)
    uint32_t mBevelShadowColor;        // +0x140 bottom-right bevel colour (0xff808080 in Activate)
};

static_assert(offsetof(cGZWinMsgBox, mMessageText) == 0x100, "cGZWinMsgBox layout");
static_assert(offsetof(cGZWinMsgBox, mBoxStyle) == 0x120, "cGZWinMsgBox layout");
static_assert(offsetof(cGZWinMsgBox, mCaptionBgColor) == 0x124, "cGZWinMsgBox layout");
static_assert(offsetof(cGZWinMsgBox, mFirstButton) == 0x128, "cGZWinMsgBox layout");
static_assert(offsetof(cGZWinMsgBox, mLastButton) == 0x12c, "cGZWinMsgBox layout");
static_assert(offsetof(cGZWinMsgBox, mCaptionLabel) == 0x130, "cGZWinMsgBox layout");
static_assert(offsetof(cGZWinMsgBox, mMessageLabel) == 0x134, "cGZWinMsgBox layout");
static_assert(offsetof(cGZWinMsgBox, mBackgroundBuffer) == 0x138, "cGZWinMsgBox layout");
static_assert(offsetof(cGZWinMsgBox, mBevelLightColor) == 0x13c, "cGZWinMsgBox layout");
static_assert(offsetof(cGZWinMsgBox, mBevelShadowColor) == 0x140, "cGZWinMsgBox layout");
static_assert(sizeof(cGZWinMsgBox) == cGZWinMsgBox::kSize, "cGZWinMsgBox is 0x144 bytes");

extern "C" const OwnedVTable ts2_cGZWinMsgBox_vftable;
extern "C" const OwnedVTable ts2_cGZWinMsgBox_cIGZWinDlg_vftable;
extern "C" const OwnedVTable ts2_cGZWinMsgBox_cIGZWinMsgBox_vftable;
inline const void *cGZWinMsgBox::OwnVTable() { return &ts2_cGZWinMsgBox_vftable; }
inline const void *cGZWinMsgBox::OwnDlgVTable() { return &ts2_cGZWinMsgBox_cIGZWinDlg_vftable; }
inline const void *cGZWinMsgBox::OwnMsgBoxVTable() { return &ts2_cGZWinMsgBox_cIGZWinMsgBox_vftable; }
// The constructor under a C name, for test stand-ins over callers that build a message box with `new`.
extern "C" void cGZWinMsgBox_Constructor();

struct cGZWinMsgBoxAdapters {
    static cGZWinMsgBox *__fastcall Construct(void *memory, void *edx); // 0x952874
};
