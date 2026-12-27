#include "hook/hooks.h"
#include "ui/cTSWinProcThumbnail.h"

namespace {

using A = cTSWinProcThumbnailAdapters;

// cTSWinProcThumbnail whole (standalone shape: ctor, dtor, helper, and own virtual slots).
// Adjustor thunks 0x75eaff (+8 QueryInterface) and 0x75eb07 (+12 QueryInterface) are compiler-emitted.
// Folded slots 0x5bde30 (AsWinProc, 4 B), 0x149cf0 (GetWindow), and 0x44cfc0 (SetUseSmallIcon) are overridden on our
// vtable and never hooked here.
const HookSpec kHooks[] = {
    {"cTSWinProcThumbnail_cTSWinProcThumbnail", 0x75e6d8, 32, 0xa2e54122,
     const_cast<uint8_t *>(&cTSWinProcThumbnail_Constructor)},
    {"cTSWinProcThumbnail_Destruct", 0x75e7ea, 32, 0xc7a1b153,
     const_cast<uint8_t *>(&cTSWinProcThumbnail_Destructor)},
    {"cTSWinProcThumbnail_DeletingDestructor", 0x75e8e2, 31, 0x3f5d82c6,
     reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcThumbnail_QueryInterface", 0x75eac2, 32, 0x1b498b93,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcThumbnail_DoWinProcMessage", 0x75ea4b, 32, 0xd905c135,
     reinterpret_cast<void *>(&A::DoWinProcMessage)},
    {"cTSWinProcThumbnail_OnGenMessage5", 0x75efa3, 32, 0xa7908c1c,
     reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcThumbnail_OnGenMessage6", 0x75f29a, 32, 0x17033370,
     reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcThumbnail_RefreshThumbnail", 0x75eb0f, 32, 0x58081ac6,
     reinterpret_cast<void *>(&A::RefreshThumbnail)},
    {"cTSWinProcThumbnail_AttachToChild", 0x75e901, 32, 0x9b767271,
     reinterpret_cast<void *>(&A::AttachToChild)},
    {"cTSWinProcThumbnail_SetObject", 0x75eedb, 32, 0xdffb83f2,
     reinterpret_cast<void *>(&A::SetObject)},
    {"cTSWinProcThumbnail_SetObjectInfo", 0x75ef1e, 32, 0xdadf751b,
     reinterpret_cast<void *>(&A::SetObjectInfo)},
    {"cTSWinProcThumbnail_SetImageKey", 0x75ef43, 32, 0xca9b3b57,
     reinterpret_cast<void *>(&A::SetImageKey)},
    {"cTSWinProcThumbnail_UpdateThumbnail", 0x75ee1f, 32, 0x2213df19,
     reinterpret_cast<void *>(&A::UpdateThumbnail)},
    {"cTSWinProcThumbnail_SetUnidentifiedFlag", 0x75eed1, 10, 0x5a3fb434,
     reinterpret_cast<void *>(&A::SetUsesCache)},
    {"cTSWinProcThumbnail_SetCaption", 0x75ef8e, 18, 0x5eef28b5,
     reinterpret_cast<void *>(&A::SetCaption)},
    {"cTSWinProcThumbnail_DoMessage", 0x75e980, 32, 0xeb4e5b25,
     reinterpret_cast<void *>(&A::DoMessage)},
};
REGISTER_HOOKS(kHooks);

} // namespace
