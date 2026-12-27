#include "hook/hooks.h"
#include "ui/cTSWinProcModalProgressDialog.h"

namespace {

using A = cTSWinProcModalProgressDialogAdapters;

// The class whole: constructor, destructor, every slot body of its own on all faces, and the two functions that make one.
// Not hooked: the bodies folded with other classes' that our tables override, and the STL's.
const HookSpec kHooks[] = {
    {"cTSWinProcModalProgressDialog_Constructor", 0x79ae17, 32, 0x79554c2f,
     const_cast<uint8_t *>(&cTSWinProcModalProgressDialog_Constructor)},
    {"cTSWinProcModalProgressDialog_Destructor", 0x79ae84, 32, 0x5eaa2446,
     const_cast<uint8_t *>(&cTSWinProcModalProgressDialog_Destructor)},
    {"cTSWinProcModalProgressDialog_vf5", 0x79aece, 31, 0xef7f1b6c, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcModalProgressDialog_QueryInterface", 0x79af1c, 32, 0xf56fffa2,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcModalProgressDialog_vf6", 0x79b16b, 32, 0x183fc1c6, reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcModalProgressDialog_vf7", 0x79b198, 32, 0x64e734bc, reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcModalProgressDialog_vf24", 0x79b1c6, 32, 0xe7e5cf5a, reinterpret_cast<void *>(&A::OnTick)},
    {"cTSWinProcModalProgressDialog_vf8_4", 0x79af78, 32, 0x232c269a, reinterpret_cast<void *>(&A::ShowModal)},
    {"cTSWinProcModalProgressDialog_DoMessage", 0x79aeed, 32, 0x02cfd53a, reinterpret_cast<void *>(&A::DoMessage)},
    {"cTSWinProcModalProgressDialog_CreateForRequest", 0x6c9a3c, 32, 0x1460aead,
     reinterpret_cast<void *>(&cTSWinProcModalProgressDialog::CreateForRequest)},
    {"cTSWinProcModalProgressDialog_CreateForReset", 0x6ca291, 32, 0xb46bf6ea,
     reinterpret_cast<void *>(&cTSWinProcModalProgressDialog::CreateForReset)},
};
REGISTER_HOOKS(kHooks);

} // namespace
