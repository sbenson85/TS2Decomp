#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cITSWinProcRequiredText.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcRequiredText (0x78 bytes, class id 0xecc9de13; RVAs are 1.18.0.187): a text field that has to be filled in,
// such as a Sim's first name. While it is empty it shows a hint and its mark blinks; a click or a key takes the hint
// away. A filter on the text edit's messages (the third face) hears of those.
//   +0x00 cRZWinProc4 (game vtable 0xde26bc, 25 slots)
//   +0x08 cITSWinProcRequiredText (game vtable 0xde2724, 12 slots)
//   +0x0c cIGZWinMessageFilter (game vtable 0xde2758, 4 slots)
class cTSWinProcRequiredText : public cRZWinProc4, public cITSWinProcRequiredText, public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x78;
    static constexpr uint32_t kClassId = 0xecc9de13;
    static constexpr uint32_t kOriginalVTable = 0xde26bc;
    static constexpr uint32_t kOriginalFaceVTable = 0xde2724;
    static constexpr uint32_t kOriginalFilterVTable = 0xde2758;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnFilterVTable();

    cTSWinProcRequiredText();                    // 0x626e90
    ~cTSWinProcRequiredText() noexcept override; // 0x626f0f (deleting destructor 0x626f91)
    cTSWinProcRequiredText(const cTSWinProcRequiredText &) = delete;
    cTSWinProcRequiredText &operator=(const cTSWinProcRequiredText &) = delete;

    static cITSWinProcRequiredText *__cdecl Create(); // 0x62743a: the class factory; not counted

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6274f5 (nothing answers with the filter)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x6270c2
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x627602
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x6277e4

    // cITSWinProcRequiredText (+0x08)
    void SetBlinkTimes(uint32_t onTime, uint32_t offTime) override;               // slot 3, 0x627588
    void ShowHint() override;                                                     // slot 4, 0x627542
    void GetText(cIGZString *text) override;                                      // slot 5, 0x62747d
    void SetText(const cIGZString *text) override;                                // slot 6, 0x627599
    bool QueryEdit(uint32_t riid, void **ppv) override;                           // slot 7, 0x6274a6
    bool HasText() override;                                                      // slot 8, 0x6274c6
    void SetTarget(cIGZMessageTarget *target) override { mTarget = target; }      // slot 9 (folded 0x435260)
    void TakeFocus() override;                                                    // slot 10, 0x6275fd
    cIGZUnknown *AsWinProc() override { return static_cast<cRZWinProc4 *>(this); } // slot 11 (folded 0x5bde30)

    // cIGZWinMessageFilter (+0x0c)
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x626fb0

    bool mTakesFocus = false;                  // +0x10: at the next message to draw
    bool mHasText = false;                     // +0x11: the edit holds a text, not the hint
    uint32_t mOnTime = 0;                      // +0x14: how long the mark is lit, in milliseconds
    uint32_t mOffTime = 0;                     // +0x18: and how long not
    uint32_t mLastBlink = 0;                   // +0x1c: when it last changed; 0 before the first time
    uint32_t mMaxText = uint32_t(-1);          // +0x20: the script's limits, which the hint is free of
    uint32_t mMaxGlyphs = 0;                   // +0x24
    cRZString mHint;                           // +0x28
    cTSUIPropertyTable mProperties;            // +0x48: the script's
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;  // +0x6c
    cRZAutoRefCount<cIGZWinTextEdit> mEdit;    // +0x70
    cIGZMessageTarget *mTarget = nullptr;      // +0x74: not counted

private:
    ifaces::cIGZWin *EditWindow() const;
    void LimitText(uint32_t maxText, uint32_t maxGlyphs);
    void PostTakeFocus();
    void FocusEdit();
    void Blink();
    void ShowMark(uint32_t windowId, bool shown);
    void TellTarget(const WindowMessage &notice, uint32_t command);
};

static_assert(sizeof(cTSWinProcRequiredText) == cTSWinProcRequiredText::kSize, "size");
static_assert(offsetof(cTSWinProcRequiredText, mTakesFocus) == 0x10 && offsetof(cTSWinProcRequiredText, mHasText) == 0x11 &&
                  offsetof(cTSWinProcRequiredText, mOnTime) == 0x14 && offsetof(cTSWinProcRequiredText, mOffTime) == 0x18 &&
                  offsetof(cTSWinProcRequiredText, mLastBlink) == 0x1c &&
                  offsetof(cTSWinProcRequiredText, mMaxText) == 0x20 &&
                  offsetof(cTSWinProcRequiredText, mMaxGlyphs) == 0x24 && offsetof(cTSWinProcRequiredText, mHint) == 0x28 &&
                  offsetof(cTSWinProcRequiredText, mProperties) == 0x48 &&
                  offsetof(cTSWinProcRequiredText, mWindow) == 0x6c && offsetof(cTSWinProcRequiredText, mEdit) == 0x70 &&
                  offsetof(cTSWinProcRequiredText, mTarget) == 0x74,
              "layout");

extern "C" const uint8_t cTSWinProcRequiredText_Constructor; // 0x626e90
extern "C" const uint8_t cTSWinProcRequiredText_Destructor;  // 0x626f0f
extern "C" const OwnedVTable ts2_cTSWinProcRequiredText_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcRequiredText_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcRequiredText_filter_vftable;
inline const void *cTSWinProcRequiredText::OwnVTable() { return &ts2_cTSWinProcRequiredText_vftable; }
inline const void *cTSWinProcRequiredText::OwnFaceVTable() { return &ts2_cTSWinProcRequiredText_face_vftable; }
inline const void *cTSWinProcRequiredText::OwnFilterVTable() { return &ts2_cTSWinProcRequiredText_filter_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcCASSimChooser.cpp).
struct cTSWinProcRequiredTextAdapters {
    using Self = cTSWinProcRequiredText;
    using Face = cITSWinProcRequiredText;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message);
    static void __fastcall SetBlinkTimes(Face *face, void *, uint32_t onTime, uint32_t offTime);
    static void __fastcall ShowHint(Face *face);
    static void __fastcall GetText(Face *face, void *, cIGZString *text);
    static void __fastcall SetText(Face *face, void *, const cIGZString *text);
    static bool __fastcall QueryEdit(Face *face, void *, uint32_t riid, void **ppv);
    static bool __fastcall HasText(Face *face);
    static void __fastcall TakeFocus(Face *face);
    static bool __fastcall FilterMessage(cIGZWinMessageFilter *face, void *, Window *window, WindowMessage *message);
};
