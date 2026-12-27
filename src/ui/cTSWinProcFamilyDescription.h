#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSFamily.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;

// cITSWinProcFamilyDescription (iid 0x8cc9ecec, 5 slots): the +0x90 face, through which the family catalog shows what a
// family is.
class cITSWinProcFamilyDescription : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8cc9ecec;

    virtual cITSWinProcPopup *AsPopup() = 0;        // slot 3
    virtual void SetFamily(cITSFamily *family) = 0; // slot 4: shown the next time the popup is (eax-ignored: 0x5d84de)
};

// cTSWinProcFamilyDescription (0xb0 bytes; RVAs 1.18.0.187): the popup of the family catalog with a family's name, funds, related
// members, picture and story. The player can edit the story; each change goes to the family at once. While the story has
// the focus, the popup stays wherever the mouse goes on the screen.
//   +0x00 cRZWinProc4 (the game's vtable 0xddb07c, 31 slots)
//   +0x08 cITSWinProcPopup (0xddb0fc, 21 slots)
//   +0x90 cITSWinProcFamilyDescription (0xddb154, 5 slots)
class cTSWinProcFamilyDescription : public cTSWinProcPopup, public cITSWinProcFamilyDescription {
public:
    static constexpr uint32_t kSize = 0xb0;
    static constexpr uint32_t kOriginalVTable = 0xddb07c;
    static constexpr uint32_t kOriginalPopupVTable = 0xddb0fc;
    static constexpr uint32_t kOriginalFaceVTable = 0xddb154;

    static constexpr uint32_t kScript = 0x49001010;
    static constexpr uint32_t kButtonClicked = 0x287259f6; // WindowMessage::kCommand, param1
    enum Control : uint32_t {
        kName = 0xa1,
        kFunds = 0xa2,
        kRelatedCount = 0xa3, // how many Sims outside the family are related to it
        kStory = 0xa4,
        kPicture = 0xa5,
    };

    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    cTSWinProcFamilyDescription();                    // 0x5d6e1c
    ~cTSWinProcFamilyDescription() noexcept override; // 0x5d6fb0 (deleting: 0x5d7190)
    cTSWinProcFamilyDescription(const cTSWinProcFamilyDescription &) = delete;
    cTSWinProcFamilyDescription &operator=(const cTSWinProcFamilyDescription &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5d7b51
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x5d7622
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6 (folded 0x5d8650)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13 (folded 0x5d8cf7)

    // cTSWinProcPopup
    uint32_t GetScriptInstance() override { return kScript; } // slot 25, 0x5d77b6
    void OnBeforeShow() override;                             // slot 26, 0x5d7802: the family's texts and picture
    void OnBeforeHide() override;                             // slot 27, 0x5d77de

    // Slot 30 (folded 0x1474b0): a button of the popup was clicked; this one has none.
    virtual bool OnButtonClick(ifaces::cIGZWin *, WindowMessage *) { return false; }

    // cITSWinProcFamilyDescription
    cITSWinProcPopup *AsPopup() override { return this; }               // slot 3 (folded 0x5d723b)
    void SetFamily(cITSFamily *family) override { mFamily = family; }   // slot 4 (0x5d800d, eax-ignored: 0x5d84de)

    cRZAutoRefCount<cITSFamily> mFamily;     // +0x94: the one to show
    cRZAutoRefCount<cIGZWinTextEdit> mStory; // +0x98
    // +0x9c: the avoid rectangle while the story has the focus. DEVIATION(init): not set by 0x5d6e1c.
    Rect mSavedAvoidRect{};

private:
    cIGZWin *PopupWindow() { return static_cast<cIGZWin *>(mWindow.mObject); }
    void ShowText(uint32_t control, const cIGZString *text);
    void ShowPicture();
    void ShowStory();
};
static_assert(sizeof(cTSWinProcFamilyDescription) == cTSWinProcFamilyDescription::kSize, "size");
static_assert(offsetof(cTSWinProcFamilyDescription, mFamily) == 0x94, "layout");
static_assert(offsetof(cTSWinProcFamilyDescription, mStory) == 0x98, "layout");
static_assert(offsetof(cTSWinProcFamilyDescription, mSavedAvoidRect) == 0x9c, "layout");

extern "C" const uint8_t cTSWinProcFamilyDescription_Constructor; // 0x5d6e1c
extern "C" const uint8_t cTSWinProcFamilyDescription_Destructor;  // 0x5d6fb0

extern "C" const OwnedVTable ts2_cTSWinProcFamilyDescription_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFamilyDescription_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFamilyDescription_face_vftable;
inline const void *cTSWinProcFamilyDescription::OwnVTable() { return &ts2_cTSWinProcFamilyDescription_vftable; }
inline const void *cTSWinProcFamilyDescription::OwnPopupVTable()
{
    return &ts2_cTSWinProcFamilyDescription_popup_vftable;
}
inline const void *cTSWinProcFamilyDescription::OwnFaceVTable() { return &ts2_cTSWinProcFamilyDescription_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcFamilyCatalog.cpp): each runs the member qualified.
struct cTSWinProcFamilyDescriptionAdapters {
    using Self = cTSWinProcFamilyDescription;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static void __fastcall OnBeforeShow(Self *self);
    static void __fastcall OnBeforeHide(Self *self);
};
