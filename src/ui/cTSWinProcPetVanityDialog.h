#pragma once
#include "game/owned.h"
#include "ui/PetEditorPanels.h"
#include "ui/cTSWinProcSimEditorDialog.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcPetVanityDialog (iid 0xd19d2e6c): nothing beyond cIGZUnknown.
class cITSWinProcPetVanityDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xd19d2e6c;
};

// cTSWinProcPetVanityDialog (0x368 bytes, class 0xd19d2e73; RVAs 1.18.0.187): changes the looks of a pet there is already:
// its head, its features, and what it wears of the things its family has bought.
//   +0x000 cTSWinProcSimEditorDialog (vtables 0xdf0814, 11 slots; +0x008 0xdf0844, 95; +0x320 0xdf09c4, 31; +0x32c
//          0xdf0a44, 13)
//   +0x360 cITSWinProcPetVanityDialog (vtable 0xdf0a7c, 3 slots)
//
// A real class: the COM factory is hooked, which makes every dialog, so the rest is in effect through our vtables.
class cTSWinProcPetVanityDialog : public cTSWinProcSimEditorDialog, public cITSWinProcPetVanityDialog {
public:
    static constexpr uint32_t kSize = 0x368;
    static constexpr uint32_t kOriginalVTable = 0xdf0814;
    static constexpr uint32_t kOriginalEditorVTable = 0xdf0844;
    static constexpr uint32_t kOriginalDialogVTable = 0xdf09c4;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf0a44;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf0a7c;

    static constexpr uint32_t kScriptInstance = 0xfeedbaa7;

    static cITSWinProcPetVanityDialog *__cdecl Create(); // 0x6fc4a8: a new dialog's +0x360 face, not counted

    cTSWinProcPetVanityDialog();                    // 0x6fc402
    ~cTSWinProcPetVanityDialog() noexcept override; // 0x6fc44b (deleting destructor 0x6fc486)

    // cIGZUnknown (all five faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6fc59f
    uint32_t AddRef() override { return cTSWinProcSimEditorDialog::AddRef(); }
    uint32_t Release() override { return cTSWinProcSimEditorDialog::Release(); }

    // cTSWinProcSimEditorDialog
    uint32_t GetFirstPanelId() override { return pet_editor::kHeadPanel; }   // slot 6, 0x6fc4f1
    uint32_t GetLastPanelId() override { return pet_editor::kFeaturePanel; } // slot 7, 0x6fc4f7

    // cTSWinProcBaseObjectDialog (+0x320)
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6fc739
    uint32_t GetScriptInstance() override { return kScriptInstance; }             // slot 25, 0x6fc4fd
    bool OnCommandId(uint32_t id) override; // slot 26, 0x6fc527: the panels' buttons
    bool OnCommandA() override;             // slot 27, 0x6fc555: keeps the looks

private:
    void OfferBoughtOverlays();    // 0x6fc608: the overlay panel shows only what the pet's family has bought
    void ChoosePanel(uint32_t id); // 0x6fc503
    void UpdateButtons();          // 0x6fc700: the open panel's is on
};
static_assert(sizeof(cTSWinProcPetVanityDialog) == cTSWinProcPetVanityDialog::kSize, "size");

extern "C" const OwnedVTable ts2_cTSWinProcPetVanityDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPetVanityDialog_editor_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPetVanityDialog_dialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPetVanityDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPetVanityDialog_face_vftable;
