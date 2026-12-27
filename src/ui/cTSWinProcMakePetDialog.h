#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/PetEditorPanels.h"
#include "ui/cITSWinProcRequiredText.h"
#include "ui/cTSWinProcSimEditorDialog.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcMakePetDialog (iid 0xb1911ba0): nothing beyond cIGZUnknown.
class cITSWinProcMakePetDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb1911ba0;
};

// cTSWinProcMakePetDialog (0x368 bytes, class 0xb1911ba9; RVAs 1.18.0.187): makes a pet: its species, age, gender, name and
// looks. The pet is a new Sim, or a copy of the neighbour that the target names in its argument 0. When the player accepts,
// that argument becomes the new pet's id.
//   +0x000 cTSWinProcSimEditorDialog (vtables 0xdf057c, 11 slots; +0x008 0xdf05ac, 95; +0x320 0xdf072c, 31; +0x32c
//          0xdf07ac, 13)
//   +0x360 cITSWinProcMakePetDialog (vtable 0xdf07e4, 3 slots)
//
// A real class: the COM factory is hooked, which makes every dialog, so the rest is in effect through our vtables.
class cTSWinProcMakePetDialog : public cTSWinProcSimEditorDialog, public cITSWinProcMakePetDialog {
public:
    static constexpr uint32_t kSize = 0x368;
    static constexpr uint32_t kOriginalVTable = 0xdf057c;
    static constexpr uint32_t kOriginalEditorVTable = 0xdf05ac;
    static constexpr uint32_t kOriginalDialogVTable = 0xdf072c;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf07ac;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf07e4;

    static constexpr uint32_t kScriptInstance = 0xfeedbaa5;

    // The windows of the script, beside the panels and their buttons (ui/PetEditorPanels.h).
    enum Control : uint32_t {
        kNameWindow = 0x8c6b1eb9,
        kFemaleButton = 0x31371000,
        kMaleButton = 0x31371001,
        kAdultButton = 0x31372000,
        kElderButton = 0x31372001,
        kSmallDogButton = 0x31374000,
        kLargeDogButton = 0x31374001,
        kCatButton = 0x31374002,
    };

    static cITSWinProcMakePetDialog *__cdecl Create(); // 0x6fbc1f: a new dialog's +0x360 face, not counted

    cTSWinProcMakePetDialog();                    // 0x6fbac3
    ~cTSWinProcMakePetDialog() noexcept override; // 0x6fbb26 (deleting destructor 0x6fbbcf)

    // cIGZUnknown (all five faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6fc021
    uint32_t AddRef() override { return cTSWinProcSimEditorDialog::AddRef(); }
    uint32_t Release() override { return cTSWinProcSimEditorDialog::Release(); }

    // cTSWinProcSimEditorDialog
    uint32_t GetFirstPanelId() override { return pet_editor::kBreedPanel; } // slot 6 (folded 0x6fbc68)
    uint32_t GetLastPanelId() override { return pet_editor::kLastPanel; }   // slot 7, 0x6fbc6e
    bool LoadOutfit() override; // slot 8, 0x6fbc7a: edits a copy of the neighbour, or a new large dog without one

    // cITSUISimEditor (+0x008)
    void SaveEditedSim() override { cTSUISimEditorBase::SaveEditedSim(); } // slot 93 (0x7542b4): the new pet itself

    // cTSWinProcBaseObjectDialog (+0x320)
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6fc308
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6fc3e2
    uint32_t GetScriptInstance() override { return kScriptInstance; }             // slot 25, 0x6fbc74
    bool OnCommandId(uint32_t id) override; // slot 26, 0x6fbcda: the buttons
    bool OnCommandA() override;             // slot 27, 0x6fbf3e: keeps the pet; false, and the dialog stays, for a bad name
    bool OnCommandB() override;             // slot 28, 0x6fbd70: throws the pet away

private:
    // Which buttons UpdateButtons sets.
    enum Buttons : uint32_t {
        kSpeciesButtons = 0x1,
        kAgeButtons = 0x2,
        kGenderButtons = 0x4,
        kPanelButtons = 0x8,
        kAllButtons = ~0u,
    };

    // What the buttons do. Asked for what the pet is already, each only sets its buttons again.
    void ChooseSpecies(uint32_t species); // 0x6fbe8c: SimEditorSpecies; another pet, of the same age and gender
    void ChooseAge(uint32_t age);         // 0x6fbdba: SimEditorAge
    void ChooseGender(uint32_t gender);   // 0x6fbe23
    void ChoosePanel(uint32_t id);        // 0x6fbcad

    void UpdateButtons(uint32_t which);                     // 0x6fc0bd: on for what the pet is and the open panel
    void UpdateAllButtons() { UpdateButtons(kAllButtons); } // 0x6fc1cd
    bool CheckName();                                       // 0x6fc1d5: false, after a message, for a name that won't do

    cRZAutoRefCount<cITSWinProcRequiredText> mName; // +0x364: the procedure of the name's window

    friend struct cTSWinProcMakePetDialogLayout;
};
static_assert(sizeof(cTSWinProcMakePetDialog) == cTSWinProcMakePetDialog::kSize, "size");
struct cTSWinProcMakePetDialogLayout {
    static_assert(offsetof(cTSWinProcMakePetDialog, mName) == 0x364, "layout");
};

extern "C" const OwnedVTable ts2_cTSWinProcMakePetDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMakePetDialog_editor_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMakePetDialog_dialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMakePetDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMakePetDialog_face_vftable;
