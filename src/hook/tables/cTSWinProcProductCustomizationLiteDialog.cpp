#include "hook/hooks.h"
#include "ui/cTSWinProcProductCustomizationLiteDialog.h"

namespace {

using A = cTSWinProcProductCustomizationLiteDialogAdapters;

// cTSWinProcProductCustomizationLiteDialog whole (standalone shape: ctor, dtor, factory 0x71a43a, and own slots).
// Folded bodies (0x6ebe9f vf7, 0x6ebed0 vf24, 0x22fca0 vf8_7, 0x6d4e3b vf8_9/10, 0x254bb0 vf8_12) are overridden
// on our vtable and never hooked here.
const HookSpec kHooks[] = {
    {"cTSWinProcProductCustomizationLiteDialog_cTSWinProcProductCustomizationLiteDialog", 0x71a0c3, 32, 0x0811eb84,
     const_cast<uint8_t *>(&cTSWinProcProductCustomizationLiteDialog_Constructor)},
    {"cTSWinProcProductCustomizationLiteDialog_Destruct", 0x71a12f, 32, 0xdb0cab51,
     const_cast<uint8_t *>(&cTSWinProcProductCustomizationLiteDialog_Destructor)},
    {"cTSWinProcProductCustomizationLiteDialog_Create", 0x71a43a, 32, 0x60d2bd80,
     reinterpret_cast<void *>(&A::Create)},
    {"cTSWinProcProductCustomizationLiteDialog_QueryInterface", 0x71a7b0, 32, 0xc84b0df9,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcProductCustomizationLiteDialog_vf3", 0x71a233, 32, 0x94a8332f,
     reinterpret_cast<void *>(&A::DoWinProcMessage)},
    {"cTSWinProcProductCustomizationLiteDialog_vf5", 0x71a214, 31, 0x48ba23fe,
     reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcProductCustomizationLiteDialog_vf6", 0x71ac13, 32, 0x49005eaa,
     reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcProductCustomizationLiteDialog_vf13", 0x71ae81, 30, 0x95f69142,
     reinterpret_cast<void *>(&A::OnCommand)},
    {"cTSWinProcProductCustomizationLiteDialog_vf25", 0x71a4d7, 32, 0x73202824,
     reinterpret_cast<void *>(&A::LoadWindows)},
    {"cTSWinProcProductCustomizationLiteDialog_CommitCustomization", 0x71a5c7, 32, 0x6e0c059f,
     reinterpret_cast<void *>(&A::CommitCustomization)},
    {"cTSWinProcProductCustomizationLiteDialog_vf8_5", 0x71a7ff, 12, 0xe457f0b2,
     reinterpret_cast<void *>(&A::SetTarget)},
    {"cTSWinProcProductCustomizationLiteDialog_vf8_6", 0x71a80b, 32, 0x2186bfa7,
     reinterpret_cast<void *>(&A::Bind)},
    {"cTSWinProcProductCustomizationLiteDialog_vf8_8", 0x71aa60, 32, 0xb18e85d9,
     reinterpret_cast<void *>(&A::Show)},
    {"cTSWinProcProductCustomizationLiteDialog_vf8_11", 0x71a47d, 32, 0x0efd87eb,
     reinterpret_cast<void *>(&A::GetName)},
};
REGISTER_HOOKS(kHooks);

} // namespace
