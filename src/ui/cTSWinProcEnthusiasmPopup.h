#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;
class cITSInventoryToken;
class cITSPerson;
class cRZString;

// cITSWinProcEnthusiasmPopup (iid 0xb435d6ae, 5 slots): the callout about one of the selected Sim's hobbies.
class cITSWinProcEnthusiasmPopup : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb435d6ae;

    virtual void SetEnthusiasm(uint32_t personData) = 0; // slot 3: the hobby, by the person data that holds the enthusiasm
    virtual cITSWinProcPopup *AsPopup() = 0;             // slot 4
};

// cTSWinProcEnthusiasmPopup (0xe0 bytes; RVAs 1.18.0.187): the callout beside a hobby's thumbnail. It has the hobby's name
// and description, how enthusiastic the selected Sim is in words, what the levels of enthusiasm give (greyed out until they
// are reached), the hobby's meeting place once the Sim knows it, and a picture.
//
// Faces: cTSWinProcPopup (the game's vtables 0xdfda04, and 0xdfda80 at +8) and cITSWinProcEnthusiasmPopup (0xdfdad8 at
// +0x90).
class cTSWinProcEnthusiasmPopup : public cTSWinProcPopup, public cITSWinProcEnthusiasmPopup {
public:
    static constexpr uint32_t kSize = 0xe0;
    static constexpr uint32_t kOriginalVTable = 0xdfda04;
    static constexpr uint32_t kOriginalPopupVTable = 0xdfda80;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfdad8;

    static constexpr uint32_t kDefaultScript = 0x0bb40014;
    static constexpr uint32_t kFirstEnthusiasm = 0xcc; // the person data of the first hobby
    static constexpr int32_t kRewardCount = 10;
    static constexpr int32_t kDescriptionCount = 5; // of how enthusiastic a Sim is

    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    explicit cTSWinProcEnthusiasmPopup(uint32_t unused);  // 0x789fc1
    ~cTSWinProcEnthusiasmPopup() noexcept override;       // 0x78a184 (deleting: slot 5, 0x78a2ff)
    cTSWinProcEnthusiasmPopup(const cTSWinProcEnthusiasmPopup &) = delete;
    cTSWinProcEnthusiasmPopup &operator=(const cTSWinProcEnthusiasmPopup &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x78afec
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cRZWinProc4 and cTSWinProcPopup
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x78b5e3: attached
    uint32_t GetScriptInstance() override;                                        // slot 25, 0x78a4a6
    void OnBeforeShow() override;                                                 // slot 26, 0x78a4e6: fills the texts

    // cITSWinProcEnthusiasmPopup
    void SetEnthusiasm(uint32_t personData) override { mEnthusiasm = personData; } // slot 3, folded 0x1489e0
    cITSWinProcPopup *AsPopup() override { return this; }                          // slot 4, folded 0x5d723b

    // DEVIATION(init): 0x789fc1 leaves mEnthusiasm and mGaps unset.
    uint32_t mEnthusiasm = 0; // +0x94
    // +0x98: how far apart the script puts the texts, and the margins below the description and the picture. Nothing in the
    // class reads them.
    int32_t mGaps[7] = {};
    uint32_t mScript = kDefaultScript; // +0xb4
    // +0xb8: the texts of what the levels give, in two columns, row by row
    uint32_t mRewardTexts[kRewardCount] = {0xb0, 0xb5, 0xb1, 0xb6, 0xb2, 0xb7, 0xb3, 0xb8, 0xb4, 0xb9};

private:
    void ShowDescription(int32_t hobby, uint32_t level);
    void ShowRewards(int32_t hobby, uint32_t level);
    void ShowMeetingPlace(cITSPerson *person, const cRZString &place);
    void ShowPicture(uint32_t image);
    cIGZWin *PopupWindow() { return static_cast<cIGZWin *>(mWindow.mObject); }
};
static_assert(sizeof(cTSWinProcEnthusiasmPopup) == cTSWinProcEnthusiasmPopup::kSize, "size");
static_assert(offsetof(cTSWinProcEnthusiasmPopup, mEnthusiasm) == 0x94, "layout");
static_assert(offsetof(cTSWinProcEnthusiasmPopup, mGaps) == 0x98, "layout");
static_assert(offsetof(cTSWinProcEnthusiasmPopup, mScript) == 0xb4, "layout");
static_assert(offsetof(cTSWinProcEnthusiasmPopup, mRewardTexts) == 0xb8, "layout");

// The Sim's token that lists the hobbies whose meeting place they know, or null; not counted. 0x54a7c0.
cITSInventoryToken *__cdecl FindHobbyToken(cITSPerson *person);
// Whether one of the token's properties is `value`; false without a token. 0x54b450.
bool __cdecl TokenHasProperty(cITSInventoryToken *token, int32_t value);

extern "C" const uint8_t cTSWinProcEnthusiasmPopup_Constructor; // 0x789fc1
extern "C" const uint8_t cTSWinProcEnthusiasmPopup_Destructor;  // 0x78a184

extern "C" const OwnedVTable ts2_cTSWinProcEnthusiasmPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcEnthusiasmPopup_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcEnthusiasmPopup_face_vftable;
inline const void *cTSWinProcEnthusiasmPopup::OwnVTable() { return &ts2_cTSWinProcEnthusiasmPopup_vftable; }
inline const void *cTSWinProcEnthusiasmPopup::OwnPopupVTable() { return &ts2_cTSWinProcEnthusiasmPopup_popup_vftable; }
inline const void *cTSWinProcEnthusiasmPopup::OwnFaceVTable() { return &ts2_cTSWinProcEnthusiasmPopup_face_vftable; }

// The game's slot RVAs (src/hook/tables/cTSWinProcEnthusiasmPopup.cpp): `this` in ecx.
struct cTSWinProcEnthusiasmPopupAdapters {
    using Self = cTSWinProcEnthusiasmPopup;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static void __fastcall OnBeforeShow(Self *self);
};
