#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cITSWinProcRequiredText.h"
#include "ui/cTSUILearnedBehaviorsListCtrl.h"
#include "ui/cTSUITraitsCtrl.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcLearnedBehaviorsGrid.h"
#include "ui/cTSWinProcSimGrid.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSNeighbor;

// cITSWinProcAdoptPetDialog (iid 0x71701e91): nothing beyond cIGZUnknown.
class cITSWinProcAdoptPetDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x71701e91;
};

// cTSWinProcAdoptPetDialog (0xe0 bytes; RVAs 1.18.0.187): the pets there are to adopt, by species, with what each is like
// and costs. The player can rename the one to take. The pets are in object array 0 of the object the dialog is bound to;
// the one taken goes into argument 0 of the object it is for.
//   +0x00 cTSWinProcBaseObjectDialog (vtable 0xdf048c, 31 slots; +0x0c cITSObjectDialog 0xdf050c, 13 slots)
//   +0x20 cITSWinProcAdoptPetDialog (vtable 0xdf0544, 3 slots)
class cTSWinProcAdoptPetDialog : public cTSWinProcBaseObjectDialog, public cITSWinProcAdoptPetDialog {
public:
    static constexpr uint32_t kSize = 0xe0;
    static constexpr uint32_t kOriginalVTable = 0xdf048c;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf050c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf0544;

    static constexpr uint32_t kScriptInstance = 0xfeed8005;

    enum Species : uint32_t { kLargeDogs = 0, kSmallDogs = 1, kCats = 2, kSpeciesCount = 3 };
    // The learned behaviors and the learned commands (ShowPage, 0x6fb5df).
    enum Page : uint32_t { kBehaviorsPage = 0, kCommandsPage = 1 };

    enum Control : uint32_t {
        kFirstTrait = 0x1000,
        kPetGrid = 0xa000,
        kLargeDogsButton = 0xb001,
        kSmallDogsButton = 0xb002,
        kCatsButton = 0xb003,
        kBehaviorsPageButton = 0xb004,
        kCommandsPageButton = 0xb005,
        kNameEdit = 0xc001,
        kPriceText = 0xc002, // its caption is the format the price goes in
        kBehaviorsPageWindow = 0xd001,
        kCommandsPageWindow = 0xd002,
        kBehaviorsList = 0xd0a0,
    };

    static constexpr int16_t kPetsArray = 0;    // of the bound object: the pets' neighbour ids
    static constexpr uint32_t kPetArgument = 0; // of the target: the pet taken

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcAdoptPetDialog *__cdecl Create(); // 0x6fb22a: a new dialog's +0x20 face, not counted

    cTSWinProcAdoptPetDialog();                    // 0x6fb070
    ~cTSWinProcAdoptPetDialog() noexcept override; // 0x6fb11b (deleting: 0x6fb1e6)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6fb4bb
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x6fb208: a pet was chosen in the grid.
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 6, 0x6fb8a1: false without the pets' grid in the window.
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 13, 0x6fba9b

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x6fb290
    bool OnCommandId(uint32_t id) override;                           // slot 26, 0x6fb3c1
    bool OnCommandA() override;                                       // slot 27, 0x6fb405: takes the pet
    void FillDialog() override;               // slot 30, 0x6fb462: fills the window before the dialog runs

    uint32_t ButtonOfSpecies(uint32_t species) const; // 0x6fb270
    cITSNeighbor *GetSelectedPet();     // 0x6fb27c
    void ReadPets();                    // 0x6fb296: the first of each species selected
    void ChooseFirstSpecies();          // 0x6fb398: the first with a pet
    void OnPetSelected();               // 0x6fb439
    bool RenameSelectedPet();           // 0x6fb508: false without a pet, or when it could not take the name
    void ShowSpecies(uint32_t species); // 0x6fb5b3
    void ShowPage(uint32_t page);       // 0x6fb5df
    void UpdateButtons();               // 0x6fb659
    void RefreshGrid();                 // 0x6fb6e3
    void UpdateAcceptButton();          // 0x6fb71c: a pet and a name are needed
    void ShowSelectedPet();             // 0x6fb7a9

    cRZAutoRefCount<cTSWinProcSimGrid> mPetGrid;                  // +0x24
    cRZAutoRefCount<cTSWinProcLearnedBehaviorsGrid> mBehaviorGrid; // +0x28
    cRZAutoRefCount<ifaces::cIGZWin> mPriceText;                  // +0x2c
    cRZAutoRefCount<cITSWinProcRequiredText> mNameEdit;           // +0x30
    cTSUITraitsCtrl mTraits;                                      // +0x34
    cTSUILearnedBehaviorsListCtrl mBehaviorList;                  // +0x4c
    cRZString mPriceFormat;                                       // +0x88
    uint32_t mSpecies = kLargeDogs;                               // +0xa8: the one shown
    cTSWinProcSimGrid::IdVector mPets[kSpeciesCount];             // +0xac: neighbour ids
    int32_t mSelected[kSpeciesCount] = {};                        // +0xd0: one of each, 0 for none
    uint32_t mPage = kBehaviorsPage;                              // +0xdc

private:
    cRZString TypedName();
    void SwitchPageButtons();
};
static_assert(sizeof(cTSWinProcAdoptPetDialog) == cTSWinProcAdoptPetDialog::kSize, "size");
static_assert(offsetof(cTSWinProcAdoptPetDialog, mPetGrid) == 0x24, "layout");
static_assert(offsetof(cTSWinProcAdoptPetDialog, mBehaviorGrid) == 0x28, "layout");
static_assert(offsetof(cTSWinProcAdoptPetDialog, mPriceText) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcAdoptPetDialog, mNameEdit) == 0x30, "layout");
static_assert(offsetof(cTSWinProcAdoptPetDialog, mTraits) == 0x34, "layout");
static_assert(offsetof(cTSWinProcAdoptPetDialog, mBehaviorList) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcAdoptPetDialog, mPriceFormat) == 0x88, "layout");
static_assert(offsetof(cTSWinProcAdoptPetDialog, mSpecies) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcAdoptPetDialog, mPets) == 0xac, "layout");
static_assert(offsetof(cTSWinProcAdoptPetDialog, mSelected) == 0xd0, "layout");
static_assert(offsetof(cTSWinProcAdoptPetDialog, mPage) == 0xdc, "layout");

extern "C" const uint8_t cTSWinProcAdoptPetDialog_Constructor; // 0x6fb070
extern "C" const uint8_t cTSWinProcAdoptPetDialog_Destructor;  // 0x6fb11b
extern "C" const OwnedVTable ts2_cTSWinProcAdoptPetDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAdoptPetDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAdoptPetDialog_face_vftable;
inline const void *cTSWinProcAdoptPetDialog::OwnVTable() { return &ts2_cTSWinProcAdoptPetDialog_vftable; }
inline const void *cTSWinProcAdoptPetDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcAdoptPetDialog_objectdialog_vftable;
}
inline const void *cTSWinProcAdoptPetDialog::OwnFaceVTable() { return &ts2_cTSWinProcAdoptPetDialog_face_vftable; }

struct cTSWinProcAdoptPetDialogAdapters {
    using Self = cTSWinProcAdoptPetDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static bool __fastcall OnCommandId(Self *self, void *, uint32_t id);
    static bool __fastcall OnCommandA(Self *self);
    static void __fastcall FillDialog(Self *self);
    static uint32_t __fastcall ButtonOfSpecies(const Self *self, void *, uint32_t species);
    static cITSNeighbor *__fastcall GetSelectedPet(Self *self);
    static void __fastcall ReadPets(Self *self);
    static void __fastcall ChooseFirstSpecies(Self *self);
    static void __fastcall OnPetSelected(Self *self);
    static bool __fastcall RenameSelectedPet(Self *self);
    static void __fastcall ShowSpecies(Self *self, void *, uint32_t species);
    static void __fastcall ShowPage(Self *self, void *, uint32_t page);
    static void __fastcall UpdateButtons(Self *self);
    static void __fastcall RefreshGrid(Self *self);
    static void __fastcall UpdateAcceptButton(Self *self);
    static void __fastcall ShowSelectedPet(Self *self);
};
