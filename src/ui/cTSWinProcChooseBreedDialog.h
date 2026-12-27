#pragma once
#include "game/owned.h"
#include "ui/PetEditorPanels.h"
#include "ui/cTSWinProcSimEditorDialog.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcChooseBreedDialog (iid 0xd19ebcf2): nothing beyond cIGZUnknown.
class cITSWinProcChooseBreedDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xd19ebcf2;
};

// cTSWinProcChooseBreedDialog (0x370 bytes, class 0xd19ebcfc; RVAs 1.18.0.187): chooses a species and a breed of it. Each
// species has a pet of its own, made when the player first turns to it if the tree that opened the dialog gave none. When
// the player accepts, the target's argument 0 becomes the id of the pet that is shown.
//   +0x000 cTSWinProcSimEditorDialog (vtables 0xdf0aac, 11 slots; +0x008 0xdf0adc, 95; +0x320 0xdf0c5c, 31; +0x32c
//          0xdf0cdc, 13)
//   +0x360 cITSWinProcChooseBreedDialog (vtable 0xdf0d14, 3 slots)
//
// A real class: the COM factory is hooked, which makes every dialog, so the rest is in effect through our vtables.
class cTSWinProcChooseBreedDialog : public cTSWinProcSimEditorDialog, public cITSWinProcChooseBreedDialog {
public:
    static constexpr uint32_t kSize = 0x370;
    static constexpr uint32_t kOriginalVTable = 0xdf0aac;
    static constexpr uint32_t kOriginalEditorVTable = 0xdf0adc;
    static constexpr uint32_t kOriginalDialogVTable = 0xdf0c5c;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf0cdc;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf0d14;

    static constexpr uint32_t kScriptInstance = 0xfeeda015;
    static constexpr uint32_t kSpeciesCount = 3;

    enum Control : uint32_t { kLargeDogButton = 0xecc70000, kSmallDogButton = 0xecc70001, kCatButton = 0xecc70002 };

    static cITSWinProcChooseBreedDialog *__cdecl Create(); // 0x6fc863: a new dialog's +0x360 face, not counted

    cTSWinProcChooseBreedDialog();                    // 0x6fc773
    ~cTSWinProcChooseBreedDialog() noexcept override; // 0x6fc7bc (deleting destructor 0x6fc839)

    // cIGZUnknown (all five faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6fca18
    uint32_t AddRef() override { return cTSWinProcSimEditorDialog::AddRef(); }
    uint32_t Release() override { return cTSWinProcSimEditorDialog::Release(); }

    // cTSWinProcSimEditorDialog: there is one panel.
    uint32_t GetFirstPanelId() override { return pet_editor::kBreedPanel; } // slot 6 (folded 0x6fbc68)
    uint32_t GetLastPanelId() override { return pet_editor::kBreedPanel; }  // slot 7 (the same)

    // cITSUISimEditor (+0x008)
    void NotifyComponentChange(uint32_t what) override; // slot 18, 0x6fcbdd

    // cTSWinProcBaseObjectDialog (+0x320)
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6fcbf5
    uint32_t GetScriptInstance() override { return kScriptInstance; }             // slot 25, 0x6fc8ac
    bool OnCommandId(uint32_t id) override; // slot 26, 0x6fc8b2: the buttons of the species
    bool OnCommandA() override;             // slot 27, 0x6fc9dc: keeps the pet that is shown

    // cITSObjectDialog (+0x32c)
    // slot 6, 0x6fca81: `object` is the frame of the tree that runs the primitive. Four of its locals, from the one the
    // operand names on, are the ids of the three pets (0 or less for one still to be made) and which of them is shown first.
    void Bind(cITSObjectHandle *object, const void *parameters) override;

private:
    uint32_t IndexOfSpecies(uint32_t species) const { return species - kEditorLargeDog; } // 0x6fc85b

    void ChooseSpecies(uint32_t species); // 0x6fc92d: SimEditorSpecies
    void UpdateButtons();                 // 0x6fcb3d: the species' is on; accepting needs a breed that is selected

    // +0x364: the pets' neighbour ids, by IndexOfSpecies. DEVIATION(init): 0x6fc773 leaves them unset.
    int32_t mPets[kSpeciesCount] = {};

    friend struct cTSWinProcChooseBreedDialogLayout;
};
static_assert(sizeof(cTSWinProcChooseBreedDialog) == cTSWinProcChooseBreedDialog::kSize, "size");
struct cTSWinProcChooseBreedDialogLayout {
    static_assert(offsetof(cTSWinProcChooseBreedDialog, mPets) == 0x364, "layout");
};

extern "C" const OwnedVTable ts2_cTSWinProcChooseBreedDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcChooseBreedDialog_editor_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcChooseBreedDialog_dialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcChooseBreedDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcChooseBreedDialog_face_vftable;
