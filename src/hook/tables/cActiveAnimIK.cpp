#include "hook/hooks.h"
#include "sg/cActiveAnimIK.h"

namespace {

using nGZSceneDBAnim::cActiveAnimIKAdapters;

// The unknown, face and IK face bodies run after their vtordisp thunks (the image's, `sub ecx, [ecx - 4]; jmp body`),
// which this class's and the look-at classes' tables hold (the thunk puts `this` at the face's place in the
// cActiveAnimIK part, so the adapters serve both). Not hooked: SetSolvedJoints 0xa018b0 (reached through
// shared_vf_9f6674, shared with other classes) and the getters (bodies of at most 4 bytes); ours are reached through our
// vtables. The primary slots 13-15 serve this class's and the look-at classes' tables only.
const HookSpec kHooks[] = {
    {"cActiveAnimIK_Construct", 0x9ffb10, 32, 0xc96becb3,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimIK_Constructor)},
    {"cActiveAnimIK_Destruct", 0x9ffcf0, 32, 0xb6596c88, reinterpret_cast<void *>(&cActiveAnimIKAdapters::Destruct)},
    {"cActiveAnimIK_DeletingDestructor", 0x9ffea0, 32, 0x60a3acde,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::DeletingDestructor)},
    {"cActiveAnimIK_Create", 0xa001f0, 32, 0x8dc1c786, reinterpret_cast<void *>(&nGZSceneDBAnim::cActiveAnimIK::Create)},
    {"cActiveAnimIK_QueryInterface", 0xa017d0, 32, 0x4c745b87,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::QueryInterface)},
    {"cActiveAnimIK_AddTime", 0xa01a10, 32, 0x5b22a7f6, reinterpret_cast<void *>(&cActiveAnimIKAdapters::AddTime)},
    {"cActiveAnimIK_Update", 0xa00290, 32, 0x7d607e12, reinterpret_cast<void *>(&cActiveAnimIKAdapters::Update)},
    {"cActiveAnimIK_ClearChannels", 0xa019f0, 15, 0x36c73bc8,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::ClearChannels)},
    {"cActiveAnimIK_Solve", 0xa00060, 32, 0x1c2deac9, reinterpret_cast<void *>(&cActiveAnimIKAdapters::Solve)},
    {"cActiveAnimIK_AlignEnd", 0x9fff10, 32, 0x77736dee, reinterpret_cast<void *>(&cActiveAnimIKAdapters::AlignEnd)},
    {"cActiveAnimIK_SetChain", 0xa01880, 32, 0x26596c61, reinterpret_cast<void *>(&cActiveAnimIKAdapters::SetChain)},
    {"cActiveAnimIK_SetPositionTarget", 0xa01930, 32, 0x4a65c70c,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::SetPositionTarget)},
    {"cActiveAnimIK_SetOrientationTarget", 0xa018d0, 32, 0x589cc3b7,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::SetOrientationTarget)},
    {"cActiveAnimIK_SetPoleTarget", 0xa01990, 32, 0xb3bbf94e,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::SetPoleTarget)},
    {"cActiveAnimIK_ResetTimes", 0xa01850, 15, 0x37baf446, reinterpret_cast<void *>(&cActiveAnimIKAdapters::ResetTimes)},
    {"cActiveAnimIK_ApplyPositionTarget", 0xa01ab0, 32, 0x98c4d782,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::ApplyPositionTarget)},
    {"cActiveAnimIK_ApplyOrientationTarget", 0xa01a60, 32, 0x63799d79,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::ApplyOrientationTarget)},
    {"cActiveAnimIK_ApplyPoleTarget", 0xa01b00, 32, 0xb4cf4435,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::ApplyPoleTarget)},
    {"cActiveAnimIK_UpdateWithOwner", 0xa00b60, 32, 0x9c718db6,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::UpdateWithOwner)},
    {"cActiveAnimIK_SetupChain", 0xa002c0, 32, 0x6a69ece2,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::SetupChain)},
    {"cActiveAnimIK_UpdateWithoutOwner", 0xa012f0, 32, 0x5ae4f6ab,
     reinterpret_cast<void *>(&cActiveAnimIKAdapters::UpdateWithoutOwner)},
};
REGISTER_HOOKS(kHooks);

} // namespace
