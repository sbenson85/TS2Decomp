#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;
class cIGZWinTextEdit;

// cITSWinProcSimBioPopup (iid 0xcce9b53f, 5 slots): the +0x90 face, through which the personality panel shows a Sim's
// biography.
class cITSWinProcSimBioPopup : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcce9b53f;

    virtual cITSWinProcPopup *AsPopup() = 0;         // slot 3
    virtual void SetPerson(cITSPerson *person) = 0;  // slot 4: shown the next time the popup is
};

// cTSWinProcSimBioPopup (0xa0 bytes; RVAs 1.18.0.187): the popup with a Sim's biography, which the player can edit. A Sim
// without one gets a prompt in its place, and that goes away when the player clicks into the text.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfcc44, 30 slots)
//   +0x08 cITSWinProcPopup (0xdfccc0, 21 slots)
//   +0x90 cITSWinProcSimBioPopup (0xdfcd18, 5 slots)
//
// The text is stored in the person's catalog resource at each change; nothing is stored when the popup closes.
class cTSWinProcSimBioPopup : public cTSWinProcPopup, public cITSWinProcSimBioPopup {
public:
    static constexpr uint32_t kSize = 0xa0;
    static constexpr uint32_t kOriginalVTable = 0xdfcc44;
    static constexpr uint32_t kOriginalPopupVTable = 0xdfccc0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfcd18;

    static constexpr uint32_t kScript = 0x4906502c;
    enum Control : uint32_t {
        kTitle = 0xa1,
        kBiography = 0xa2,
    };
    // The messages the text edit window sends about itself (cGZWinTextEdit), param1 its interface.
    static constexpr uint32_t kMsgTextChanged = 0x9b1552d8;
    static constexpr uint32_t kMsgTextFocused = 0x9b1552da;

    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    cTSWinProcSimBioPopup();                    // 0x780478
    ~cTSWinProcSimBioPopup() noexcept override; // 0x7804cc (deleting: 0x780532)
    cTSWinProcSimBioPopup(const cTSWinProcSimBioPopup &) = delete;
    cTSWinProcSimBioPopup &operator=(const cTSWinProcSimBioPopup &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x780927
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x780554
    // The game's slots 6 (folded 0x5d8650) and 7 (0x5d8ecb) only forward to cTSWinProcPopup's: inherited here.

    // cTSWinProcPopup
    uint32_t GetScriptInstance() override { return kScript; }       // slot 25, 0x78066e
    void OnBeforeShow() override;                                   // slot 26, 0x780682: the Sim's name and biography
    void OnBeforeHide() override { mPersonInfo = nullptr; }         // slot 27 (folded 0x780674)

    // cITSWinProcSimBioPopup
    cITSWinProcPopup *AsPopup() override { return this; }           // slot 3 (folded 0x5d723b)
    void SetPerson(cITSPerson *person) override;                    // slot 4, 0x78097a

    bool mShowsPrompt = false;                       // +0x94: not a text of the player's. DEVIATION(init): not set by 0x780478
    cRZAutoRefCount<cITSObjectSelector> mPersonInfo; // +0x98: the person's, while shown
    cRZAutoRefCount<cITSPerson> mPerson;             // +0x9c

private:
    cIGZWin *PopupWindow() { return static_cast<cIGZWin *>(mWindow.mObject); }
    void ShowTitle();
    void ShowBiography();
};
static_assert(sizeof(cTSWinProcSimBioPopup) == cTSWinProcSimBioPopup::kSize, "size");
static_assert(offsetof(cTSWinProcSimBioPopup, mShowsPrompt) == 0x94, "layout");
static_assert(offsetof(cTSWinProcSimBioPopup, mPersonInfo) == 0x98, "layout");
static_assert(offsetof(cTSWinProcSimBioPopup, mPerson) == 0x9c, "layout");

extern "C" const uint8_t cTSWinProcSimBioPopup_Constructor; // 0x780478
extern "C" const uint8_t cTSWinProcSimBioPopup_Destructor;  // 0x7804cc

extern "C" const OwnedVTable ts2_cTSWinProcSimBioPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimBioPopup_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimBioPopup_face_vftable;
inline const void *cTSWinProcSimBioPopup::OwnVTable() { return &ts2_cTSWinProcSimBioPopup_vftable; }
inline const void *cTSWinProcSimBioPopup::OwnPopupVTable() { return &ts2_cTSWinProcSimBioPopup_popup_vftable; }
inline const void *cTSWinProcSimBioPopup::OwnFaceVTable() { return &ts2_cTSWinProcSimBioPopup_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcPanelsPersonalityRelationships.cpp): each runs the member qualified.
struct cTSWinProcSimBioPopupAdapters {
    using Self = cTSWinProcSimBioPopup;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static void __fastcall OnBeforeShow(Self *self);
    static void __fastcall SetPerson(cITSWinProcSimBioPopup *face, void *, cITSPerson *person);
};
