#include "hook/hooks.h"
#include "ui/cTSWinProcNameObjectDialog.h"

namespace {

using A = cTSWinProcNameObjectDialogAdapters;

// The class whole: constructor, destructor, factory, every slot body of its own on all faces, and its helpers. Not hooked:
// the bodies folded with other classes' that our tables override (0x62d007, 0x6dae25, 0x1f9910, 0x231570, 0x22fa70 and the
// empty ones), and the STL's.
const HookSpec kHooks[] = {
    {"cTSWinProcNameObjectDialog_Constructor", 0x6dab42, 32, 0x6e0cb363,
     const_cast<uint8_t *>(&cTSWinProcNameObjectDialog_Constructor)},
    {"cTSWinProcNameObjectDialog_Destructor", 0x6dabec, 32, 0x9ddd41af,
     const_cast<uint8_t *>(&cTSWinProcNameObjectDialog_Destructor)},
    {"cTSWinProcNameObjectDialog_vf5", 0x6dacd8, 32, 0xbf947e45, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcNameObjectDialog_Create", 0x6dae44, 32, 0x4e36cb07,
     reinterpret_cast<void *>(&cTSWinProcNameObjectDialog::Create)},
    {"cTSWinProcNameObjectDialog_QueryInterface", 0x6db266, 32, 0x7752e7c3,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcNameObjectDialog_vf3", 0x6dad11, 32, 0x580e1877, reinterpret_cast<void *>(&A::DoWinProcMessage)},
    {"cTSWinProcNameObjectDialog_vf6", 0x6db797, 32, 0x7173e827, reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcNameObjectDialog_vf7", 0x6dbde1, 32, 0xdae0837e, reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcNameObjectDialog_vf24", 0x6dbe24, 32, 0xf241b61a, reinterpret_cast<void *>(&A::OnTick)},
    {"cTSWinProcNameObjectDialog_vf25", 0x6dbdb4, 32, 0x9e1f7896, reinterpret_cast<void *>(&A::OnButtonClick)},
    {"cTSWinProcNameObjectDialog_vf26", 0x6daee4, 32, 0x0e476265, reinterpret_cast<void *>(&A::LoadWindow)},
    {"cTSWinProcNameObjectDialog_vf27", 0x6dafd5, 32, 0x382f6bb3, reinterpret_cast<void *>(&A::AcceptNames)},
    {"cTSWinProcNameObjectDialog_vf28", 0x6dafae, 32, 0x8cfda560, reinterpret_cast<void *>(&A::CancelNames)},
    {"cTSWinProcNameObjectDialog_vf12_5", 0x6db2cd, 20, 0x5f5ad537, reinterpret_cast<void *>(&A::SetTarget)},
    {"cTSWinProcNameObjectDialog_vf12_6", 0x6db392, 32, 0x7449eeb3, reinterpret_cast<void *>(&A::Bind)},
    {"cTSWinProcNameObjectDialog_vf12_8", 0x6db594, 32, 0x0a79b48e, reinterpret_cast<void *>(&A::Show)},
    {"cTSWinProcNameObjectDialog_vf12_9", 0x6dacfa, 23, 0xbb027b6e, reinterpret_cast<void *>(&A::Accept)},
    {"cTSWinProcNameObjectDialog_vf12_10", 0x6db2c2, 11, 0x1be6a719, reinterpret_cast<void *>(&A::MarkClosed)},
    {"cTSWinProcNameObjectDialog_vf12_11", 0x6dae8a, 32, 0x6d4a45f0, reinterpret_cast<void *>(&A::GetName)},
    {"cTSWinProcNameObjectDialog_SuggestName", 0x6db108, 32, 0xdaa95de8, reinterpret_cast<void *>(&A::SuggestName)},
    {"cTSWinProcNameObjectDialog_SaveName", 0x6db162, 32, 0x43f4ae60,
     reinterpret_cast<void *>(&cTSWinProcNameObjectDialog::SaveName)},
    {"cTSWinProcNameObjectDialog_ShowCurrentName", 0x6db2e1, 32, 0x960383f1,
     reinterpret_cast<void *>(&cTSWinProcNameObjectDialog::ShowCurrentName)},
    {"cTSWinProcNameObjectDialog_IsNameValid", 0x6db72e, 32, 0xb9b0fecb,
     reinterpret_cast<void *>(&cTSWinProcNameObjectDialog::IsNameValid)},
};
REGISTER_HOOKS(kHooks);

} // namespace
