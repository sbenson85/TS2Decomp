#include "hook/hooks.h"
#include "ui/CASComponentList.h"
#include "ui/cTSWinProcClothingTryOnDialog.h"
#include "ui/cTSWinProcSimEditorDialog.h"

// The dialog for what a sim wears, and the base of the dialogs that dress a pet and choose a breed.
//
// The COM factory makes every try-on dialog (which makes its grid, which makes its thumbnails), so all of their own bodies
// are in effect through it and trapped. The sim editor dialog's constructor and slots run under the two dialogs that are
// not ours yet; only its own vtables' deleting destructor and what the slots call are trapped.
namespace {

using A = cTSWinProcSimEditorDialogAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcClothingTryOnDialog_Create", 0x6d3fab, 32, 0xc6bd3736,
     reinterpret_cast<void *>(&cTSWinProcClothingTryOnDialog::Create)},
    {"cTSWinProcSimEditorDialog_ctor", 0x7c70b5, 32, 0x109d4086,
     const_cast<uint8_t *>(&cTSWinProcSimEditorDialog_Constructor)},
    {"cTSWinProcSimEditorDialog_dtor", 0x6fbb98, 32, 0xbb087164,
     const_cast<uint8_t *>(&cTSWinProcSimEditorDialog_Destructor)},
    {"cTSWinProcSimEditorDialog_LoadOutfit", 0x7c7361, 32, 0x01dfa551, reinterpret_cast<void *>(&A::LoadOutfit)},
    {"cTSWinProcSimEditorDialog_SetNeighborId", 0x7c7527, 32, 0x4694afeb, reinterpret_cast<void *>(&A::SetNeighborId)},
    {"cTSWinProcSimEditorDialog_GetNeighborId", 0x7c735a, 7, 0xda2a1ee5, reinterpret_cast<void *>(&A::GetNeighborId)},
    {"cTSWinProcSimEditorDialog_NotifyComponentChange", 0x7c75b6, 25, 0x71d47dbc,
     reinterpret_cast<void *>(&A::NotifyComponentChange)},
    {"cTSWinProcSimEditorDialog_ApplyBodyToModel", 0x7c75a2, 20, 0xd46038f9,
     reinterpret_cast<void *>(&A::ApplyBodyToModel)},
    {"cTSWinProcSimEditorDialog_CreateSim", 0x7c7297, 26, 0xb6f69bc7, reinterpret_cast<void *>(&A::CreateSim)},
    {"cTSWinProcSimEditorDialog_CopySim", 0x7c7281, 22, 0x275bad60, reinterpret_cast<void *>(&A::CopySim)},
    {"cTSWinProcSimEditorDialog_SaveEditedSim", 0x7c7471, 32, 0x5e65f559, reinterpret_cast<void *>(&A::SaveEditedSim)},
    {"cTSWinProcSimEditorDialog_DoWinProcMessage", 0x7c72b1, 32, 0xb83b071f,
     reinterpret_cast<void *>(&A::DoWinProcMessage)},
    {"cTSWinProcSimEditorDialog_OnGenMessage5", 0x7c75cf, 32, 0x42fb5a43, reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcSimEditorDialog_OnGenMessage6", 0x7c763a, 32, 0x38fadbd2, reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcSimEditorDialog_Bind", 0x7c7548, 32, 0x371ab56c, reinterpret_cast<void *>(&A::Bind)},
    {"CASComponentList_GetActive", 0x7c3dee, 32, 0xcc5b84be,
     reinterpret_cast<void *>(&CASComponentListAdapters::GetActive)},
};
REGISTER_HOOKS(kHooks);

} // namespace
