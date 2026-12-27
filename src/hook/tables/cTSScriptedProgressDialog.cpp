#include "hook/hooks.h"
#include "ui/cTSScriptedProgressDialog.h"

namespace {

using A = cTSScriptedProgressDialogAdapters;

// cTSScriptedProgressDialog whole (real class with compiler-emitted vtables). cTSUIDialogManager::vf8_24 (0x6c9722)
// is out of scope; folded/inherited slots (0x255140, 0x46390, 0x147a30, etc.) are overridden cleanly and not hooked.
const HookSpec kHooks[] = {
    {"cTSScriptedProgressDialog_Construct", 0x7c00bc, 32, 0x4d87a4ef, reinterpret_cast<void *>(&A::Construct)},
    {"cTSScriptedProgressDialog_Destruct", 0x7c0115, 32, 0x49c6252b, reinterpret_cast<void *>(&A::Destruct)},
    {"cTSScriptedProgressDialog_vf170", 0x7c0171, 32, 0xf77a4889, reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"cTSScriptedProgressDialog_QueryInterface", 0x7c02f1, 32, 0x5ad49080, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSScriptedProgressDialog_Load", 0x7c01fc, 32, 0xb8cfcbd7, reinterpret_cast<void *>(&A::Load)},
    {"cTSScriptedProgressDialog_vf248_5", 0x7c0268, 32, 0xd4c80716, reinterpret_cast<void *>(&A::Show)},
    {"cTSScriptedProgressDialog_vf248_6", 0x7c0193, 32, 0xf83b5594, reinterpret_cast<void *>(&A::HideDialog)},
    {"cTSScriptedProgressDialog_vf248_7", 0x7c033c, 28, 0x0d3314f3, reinterpret_cast<void *>(&A::SetChildProperty)},
};
REGISTER_HOOKS(kHooks);

} // namespace
