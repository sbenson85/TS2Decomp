#include "hook/hooks.h"
#include "sg/cChoreoHandlerIK.h"

namespace {

using nGZSceneDBAnim::cChoreoHandlerIK;
using nGZSceneDBAnim::cChoreoHandlerIKAdapters;

// cChoreoHandlerIK (lane 261124n, row CH-2). QueryInterface is hooked at its body 0xa24630, behind the image's fused
// vtordisp thunk 0xa2461c; Update (0xa24190), Handle (0xa24230) and ResetUnowned (0xa24880) at their bodies behind the
// image's 8-byte thunks.
const HookSpec kHooks[] = {
    {"cChoreoHandlerIK_Construct", 0xa24030, 32, 0x005073b6,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChoreoHandlerIK_Constructor)},
    {"cChoreoHandlerIK_Destruct", 0xa24100, 32, 0x49b1dc39, reinterpret_cast<void *>(&cChoreoHandlerIKAdapters::Destruct)},
    {"cChoreoHandlerIK_DeletingDestructor", 0xa24160, 32, 0x36693691,
     reinterpret_cast<void *>(&cChoreoHandlerIKAdapters::DeletingDestructor)},
    {"cChoreoHandlerIK_Factory", 0xa241b0, 32, 0x30bbcde1, reinterpret_cast<void *>(&cChoreoHandlerIK::Create)},
    {"cChoreoHandlerIK_ClassId", 0xa24220, 6, 0xd0c07db7, reinterpret_cast<void *>(&cChoreoHandlerIK::ClassId)},
    {"cChoreoHandlerIKFace_Update", 0xa24190, 27, 0xf6b74f81, reinterpret_cast<void *>(&cChoreoHandlerIKAdapters::Update)},
    {"cChoreoHandlerIKFace_Handle", 0xa24230, 32, 0x66b64ed2, reinterpret_cast<void *>(&cChoreoHandlerIKAdapters::Handle)},
    {"cChoreoHandlerIK_ReleaseInactive", 0xa24680, 32, 0x5ac11dfe,
     reinterpret_cast<void *>(&cChoreoHandlerIKAdapters::ReleaseInactive)},
    {"cChoreoHandlerIK_ResetUnowned", 0xa24880, 32, 0x0c4a1ecf, reinterpret_cast<void *>(&cChoreoHandlerIKAdapters::ResetUnowned)},
    {"cChoreoHandlerIKUnknown_QueryInterface", 0xa24630, 32, 0xfa5e74de,
     reinterpret_cast<void *>(&cChoreoHandlerIKAdapters::QueryInterface)},
};
REGISTER_HOOKS(kHooks);

} // namespace
