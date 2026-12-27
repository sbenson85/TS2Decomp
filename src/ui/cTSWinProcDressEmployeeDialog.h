#pragma once
#include "cas/cTSBinInfo.h"
#include "cas/cTSSimOutfitData.h"
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/CASComponentList.h"
#include "ui/cITSUISimEditor.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUISimViewCtrl.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>
#include <set>

class cITSPerson;

// cITSWinProcDressEmployeeDialog (iid 0x107f4389, 4 slots).
class cITSWinProcDressEmployeeDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x107f4389;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcDressEmployeeDialog (0x9c bytes; RVAs 1.18.0.187): the modal dialog where the owner of a business picks what an
// employee wears at work. Work outfits are kept with the lot, filed in a bin of its own; the Sim keeps the number of its
// one in its person data. The dialog has three panels: the bin with the outfits there are, the clothes and the hair.
//   +0x00 cTSWinProcBaseObjectDialog (vtable 0xdef338, 31 slots; +0x0c cITSObjectDialog 0xdef3b8, 13 slots)
//   +0x20 cITSWinProcDressEmployeeDialog (vtable 0xdef3f0, 4 slots)
//
// Standalone shape: every instance comes from the COM factory 0x6ef5e2, which is hooked.
class cTSWinProcDressEmployeeDialog : public cTSWinProcBaseObjectDialog, public cITSWinProcDressEmployeeDialog {
public:
    static constexpr uint32_t kSize = 0x9c;
    static constexpr uint32_t kOriginalVTable = 0xdef338;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdef3b8;
    static constexpr uint32_t kOriginalFaceVTable = 0xdef3f0;

    static constexpr uint32_t kScriptInstance = 0xabba6500;

    // The panels, in the order the dialog has them.
    enum Panel : int32_t { kOutfitsPanel = 0, kClothesPanel = 1, kHairPanel = 2 };

    enum Control : uint32_t {
        kAcceptButton = 0xa000,
        kCancelButton = 0xa001,
        kSaveButton = 0xa002,
        kDesignButton = 0xa003,  // takes the place of the outfits button while the outfits are shown
        kOutfitsButton = 0xa004,
        // By the script's captions 0x10000 has the clothing and hair and 0x20000 the outfits' bin; UpdateControls
        // (0x6efdf2) shows the first with the outfits panel, the second with the other two.
        kOutfitsControls = 0x10000,
        kDesignControls = 0x20000,
        kClothesButton = 0x200000a,
        kPropertyHost = 0x1089dbfc,
        kClothesControls = 0x2cedf326,
        kClothesPanelWindow = 0x2ced6a8d,
        kHairControls = 0x3086de9b,
        kHairPanelWindow = 0xcb980e84,
        kOutfitsPanelWindow = 0xcb980e86,
    };

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcDressEmployeeDialog *__cdecl Create(); // 0x6ef5e2: a new dialog's +0x20 face, not counted

    cTSWinProcDressEmployeeDialog();                    // 0x6eef34
    ~cTSWinProcDressEmployeeDialog() noexcept override; // 0x6eeff4 (deleting: 0x6ef0ab)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6ef836
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x6ef49c: each tick
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6eff84: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x6f00b5: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x6f004d

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x6ef688
    bool OnCommandA() override; // slot 27, 0x6ef7c4: gives the Sim the outfit, saving it first if it was changed

    // cITSObjectDialog
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6efd83

    // cITSWinProcDressEmployeeDialog
    cITSObjectDialog *AsObjectDialog() override { return this; } // 0x6ef146

    // ---- the window -------------------------------------------------------------------------------------------------
    bool AttachSimView();               // 0x6ef3e3: false without a Sim, a window or a view in it
    bool FindClothesButton();           // 0x6ef34a
    bool CreateSimEditor();             // 0x6ef396
    bool CreatePanels();                // 0x6ef152: false when one of the three is missing
    void OpenFirstPanel();              // 0x6ef68e: the outfits, or the clothes when there are none for this Sim
    void OpenPanel(int32_t panel);      // 0x6ef0cd
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // 0x6effea
    bool ShowClothes();                 // 0x6ef7ba
    bool ShowOutfits();                 // 0x6ef82c
    bool Save();                        // 0x6ef78b: saves the outfit and selects it
    void OnEdited(int32_t changes);     // 0x6efeec: SimEditorChange bits
    void UpdateControls();              // 0x6efdf2
    bool IsChanged() const { return mChanged; } // 0x6ef784

    // ---- the outfits ------------------------------------------------------------------------------------------------
    bool LoadOutfit();                  // 0x6efb5b: what the Sim wears now; false without one
    bool SaveOutfit();                  // 0x6ef89a: as a new work outfit, if it was changed; false when that failed
    const cGZPersistResourceKey &TakeFreeOutfitKey(); // 0x6ef628: mOutfitKey with the first free number
    cGZPersistResourceKey BinKey() const;             // 0x6ef664
    void EnsureBin();                   // 0x6ef41f
    bool FindBin();                     // 0x6ef513
    void FileBin();                     // 0x6efacf: in the catalog, unless it is there

    ifaces::cIGZWin *Window() const { return static_cast<ifaces::cIGZWin *>(mWindow.mObject); }

    cRZAutoRefCount<cITSUISimEditor> mEditor;              // +0x24
    CASComponentList mPanels;                              // +0x28
    cRZAutoRefCount<cIGZWinBtn> mClothesButton;            // +0x34
    cTSUISimViewCtrl mSimView;                             // +0x38
    cRZAutoRefCount<cITSPerson> mPerson;                   // +0x44
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> mOutfit; // +0x48: the one tried on, in kCategoryTryOn
    // What of the outfit the player chose, besides what it is made for. Only ever written.
    uint32_t mChosenAspects = nTSCASCore::kAspectAges | nTSCASCore::kAspectGenders | nTSCASCore::kAspectSpecies; // +0x4c
    std::set<uint32_t> mOutfitNumbers;                     // +0x50: of the lot's work outfits (their keys' instances)
    cRZAutoRefCount<nTSCASCore::cITSBinInfo> mBin;         // +0x58
    bool mIsBinFiled = false;                              // +0x5c
    cTSUIPropertyTable mProperties;                        // +0x60
    bool mIsPanelChosen = false;                           // +0x84
    cGZPersistResourceKey mOutfitKey{0, 0, 0, 0};          // +0x88: a work outfit's; the instance is its number
    bool mChanged = false;                                 // +0x98: since it was loaded or saved
};
static_assert(sizeof(cTSWinProcDressEmployeeDialog) == cTSWinProcDressEmployeeDialog::kSize, "size");
static_assert(offsetof(cTSWinProcDressEmployeeDialog, mEditor) == 0x24, "layout");
static_assert(offsetof(cTSWinProcDressEmployeeDialog, mSimView) == 0x38, "layout");
static_assert(offsetof(cTSWinProcDressEmployeeDialog, mOutfitNumbers) == 0x50, "layout");
static_assert(offsetof(cTSWinProcDressEmployeeDialog, mProperties) == 0x60, "layout");
static_assert(offsetof(cTSWinProcDressEmployeeDialog, mOutfitKey) == 0x88, "layout");
static_assert(offsetof(cTSWinProcDressEmployeeDialog, mChanged) == 0x98, "layout");

extern "C" const uint8_t cTSWinProcDressEmployeeDialog_Constructor; // 0x6eef34
extern "C" const uint8_t cTSWinProcDressEmployeeDialog_Destructor;  // 0x6eeff4
extern "C" const OwnedVTable ts2_cTSWinProcDressEmployeeDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcDressEmployeeDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcDressEmployeeDialog_face_vftable;
inline const void *cTSWinProcDressEmployeeDialog::OwnVTable() { return &ts2_cTSWinProcDressEmployeeDialog_vftable; }
inline const void *cTSWinProcDressEmployeeDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcDressEmployeeDialog_objectdialog_vftable;
}
inline const void *cTSWinProcDressEmployeeDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcDressEmployeeDialog_face_vftable;
}
