#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSLotCatalog.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;
class cIGZWinBitmap;

namespace nhood_ui {

// What a lot is for (cITSBaseLotInfo::GetLotType and cITSLotInfo's).
enum LotType : uint32_t {
    kHomeLot = 0,
    kCommunityLot = 1,
    kDormitory = 2,
    kGreekHouse = 3,
    kSecretSociety = 4,
    kHotel = 5,
    kHiddenVacationLot = 6,
    kHobbyLot = 7,
    kApartmentBuilding = 8,
    kApartment = 9, // one of a building's
    kWitchesLot = 10,
};

} // namespace nhood_ui

// cITSWinProcLotDescription (iid 0xaccf29a9, 5 slots): the +0x90 face, through which the lot catalog shows what a lot is.
class cITSWinProcLotDescription : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xaccf29a9;

    virtual cITSWinProcPopup *AsPopup() = 0;           // slot 3
    virtual void SetEntry(cITSLotCatalogEntry *lot) = 0; // slot 4: shown the next time the popup is (eax-ignored: 0x5db0b9)
};

// cTSWinProcLotDescription (0xa0 bytes; RVAs 1.18.0.187): the popup of the lot catalog with a lot's name, size, value, picture
// and description, on one of four pages by what the lot is: with a family, for a community, a secret society's or a home.
//   +0x00 cRZWinProc4 (the game's vtable 0xddb488, 31 slots)
//   +0x08 cITSWinProcPopup (0xddb508, 21 slots)
//   +0x90 cITSWinProcLotDescription (0xddb560, 5 slots)
class cTSWinProcLotDescription : public cTSWinProcPopup, public cITSWinProcLotDescription {
public:
    static constexpr uint32_t kSize = 0xa0;
    static constexpr uint32_t kOriginalVTable = 0xddb488;
    static constexpr uint32_t kOriginalPopupVTable = 0xddb508;
    static constexpr uint32_t kOriginalFaceVTable = 0xddb560;

    static constexpr uint32_t kScript = 0x49001011;
    static constexpr uint32_t kButtonClicked = 0x287259f6; // WindowMessage::kCommand, param1

    enum Control : uint32_t {
        kFamilyPage = 0xa000,
        kFamilyName = 0xa001,
        kFamilyLotName = 0xa002,
        kFamilyWorth = 0xa003, // its funds and the lot's value
        kFamilyLotSize = 0xa005,
        kFamilyStory = 0xa006,
        kFamilyPicture = 0xa007,

        kHomePage = 0xb000,
        kHomeName = 0xb001,
        kHomeValue = 0xb002,
        kHomeSize = 0xb003,
        kHomePicture = 0xb004, // its image has the shape the pictures are cut to

        kCommunityPage = 0xc000,
        kCommunityName = 0xc001,
        kCommunityValue = 0xc002, // always hidden
        kCommunitySize = 0xc003,
        kCommunityPicture = 0xc004,
        kCommunityDescription = 0xc005,

        kSocietyPage = 0xd000,
        kSocietyName = 0xd001,
        kSocietySize = 0xd003,
        kSocietyPicture = 0xd004,
    };
    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    cTSWinProcLotDescription();                    // 0x5d915d
    ~cTSWinProcLotDescription() noexcept override; // 0x5d92e2 (deleting: 0x5d94a4)
    cTSWinProcLotDescription(const cTSWinProcLotDescription &) = delete;
    cTSWinProcLotDescription &operator=(const cTSWinProcLotDescription &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5da5ba
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x5db431
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d8cf7)

    // cTSWinProcPopup
    uint32_t GetScriptInstance() override { return kScript; } // slot 25, 0x5da15b
    void OnBeforeShow() override;                             // slot 26, 0x5da4d2: the page of the lot
    void OnBeforeHide() override { mLot = nullptr; }          // slot 27 (folded 0x5da4c4)

    // Slot 30 (folded 0x1474b0): a button of the popup was clicked; this one has none.
    virtual bool OnButtonClick(ifaces::cIGZWin *, WindowMessage *) { return false; }

    // cITSWinProcLotDescription
    cITSWinProcPopup *AsPopup() override { return this; }            // slot 3 (folded 0x5d723b)
    void SetEntry(cITSLotCatalogEntry *lot) override { mLot = lot; } // slot 4 (folded 0x1aa15e; eax-ignored: 0x5db0b9)

    void ShowCommunityLot(cITSLotCatalogEntry *lot); // 0x5d962c
    void ShowFamilyLot(cITSLotCatalogEntry *lot);    // 0x5d97dd
    void ShowSocietyLot(cITSLotCatalogEntry *lot);   // 0x5d9aec
    void ShowHomeLot(cITSLotCatalogEntry *lot);      // 0x5d9bea
    void ShowSize(cIGZWin *text, cITSBaseLotInfo *lot);          // 0x5dabb8
    void ShowPicture(cIGZWin *control, cIGZUnknown *thumbnail); // 0x5dac93: cut to the home page's shape

    cRZAutoRefCount<cITSLotCatalogEntry> mLot; // +0x94: the one to show
    cRZAutoRefCount<cIGZBuffer> mMask;         // +0x98: the image of kHomePicture

private:
    cIGZWin *PopupWindow() { return static_cast<cIGZWin *>(mWindow.mObject); }
    cIGZWin *ShowPage(Control page);
    void ShowScrolledText(cIGZWin *page, uint32_t control, const cIGZString *text);
};
static_assert(sizeof(cTSWinProcLotDescription) == cTSWinProcLotDescription::kSize, "size");
static_assert(offsetof(cTSWinProcLotDescription, mLot) == 0x94, "layout");
static_assert(offsetof(cTSWinProcLotDescription, mMask) == 0x98, "layout");

extern "C" const uint8_t cTSWinProcLotDescription_Constructor; // 0x5d915d
extern "C" const uint8_t cTSWinProcLotDescription_Destructor;  // 0x5d92e2

extern "C" const OwnedVTable ts2_cTSWinProcLotDescription_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotDescription_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotDescription_face_vftable;
inline const void *cTSWinProcLotDescription::OwnVTable() { return &ts2_cTSWinProcLotDescription_vftable; }
inline const void *cTSWinProcLotDescription::OwnPopupVTable() { return &ts2_cTSWinProcLotDescription_popup_vftable; }
inline const void *cTSWinProcLotDescription::OwnFaceVTable() { return &ts2_cTSWinProcLotDescription_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcLotCatalog.cpp): each runs the member qualified.
struct cTSWinProcLotDescriptionAdapters {
    using Self = cTSWinProcLotDescription;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static void __fastcall OnBeforeShow(Self *self);
};
