#include "hook/hooks.h"
#include "sg/cActiveAnimLookAt.h"

namespace {

using nGZSceneDBAnim::cActiveAnimLookAt;
using nGZSceneDBAnim::cActiveAnimLookAtAdapters;

// The unknown, face and look-at face bodies run after the image's vtordisp thunks (`sub ecx, [ecx - 4]; jmp body`),
// which this class's and cActiveAnimLookAtDog's tables hold; the thunk puts `this` at the face's static place in the
// cActiveAnimLookAt part, so the adapters serve both classes. Bodies that follow their thunk inside one record (not
// function starts in db/) carry a hand-computed CRC (tools/hookcrc.py, docs/verification.md). Not hooked: the
// thunks themselves; the folded getters (bodies of at most 6 bytes shared with other classes, shared_vf_*); slot 23
// 0x9eb4d0 and the face's constant-1 slot (shared). SetState 0xa05e00 is its own function start behind its thunk
// 0xa05df0; Advance 0xa021b0 is in db/missed-functions.jsonl (lane 261124d), behind its thunk 0xa021a3.
const HookSpec kHooks[] = {
    {"cActiveAnimLookAt_Advance", 0xa021b0, 32, 0x5ecf2c42, reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::Advance)},
    {"cActiveAnimLookAt_Construct", 0xa01b50, 32, 0x49ea3ca6,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimLookAt_Constructor)},
    {"cActiveAnimLookAt_Destruct", 0xa01ed0, 32, 0x2bfac8b0,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::Destruct)},
    {"cActiveAnimLookAt_DeletingDestructor", 0xa02090, 32, 0x4f673421,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::DeletingDestructor)},
    {"cActiveAnimLookAt_Create", 0xa04dc0, 32, 0xee1e2239, reinterpret_cast<void *>(&cActiveAnimLookAt::Create)},
    {"cActiveAnimLookAt_QueryInterface", 0xa05ac0, 32, 0xb60f4162,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::QueryInterface)},
    {"cActiveAnimLookAt_SetupPositionTargets", 0xa050e0, 32, 0xf3dfc6b0,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::SetupPositionTargets)},
    {"cActiveAnimLookAt_SetupOrientationTarget", 0xa05330, 32, 0xc6f6e859,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::SetupOrientationTarget)},
    {"cActiveAnimLookAt_ResetLook", 0xa05ce0, 32, 0x71b4e748,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::ResetLook)},
    {"cActiveAnimLookAt_DetachNodes", 0xa05c20, 32, 0x01828f1f,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::DetachNodes)},
    {"cActiveAnimLookAt_ChainRootJoint", 0xa04aa0, 32, 0x648bbbee,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::ChainRootJoint)},
    {"cActiveAnimLookAt_ChainEndJoint", 0xa04b80, 32, 0x8e3512aa,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::ChainEndJoint)},
    {"cActiveAnimLookAt_EndJointName", 0xa05a60, 6, 0x190ade57,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::EndJointName)},
    {"cActiveAnimLookAt_AddRequest", 0xa020d0, 32, 0x684a22eb, reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::AddRequest)},
    {"cActiveAnimLookAt_RemoveRequestAt", 0xa05b40, 32, 0x72f999f2,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::RemoveRequestAt)},
    {"cActiveAnimLookAt_SetTarget", 0xa04ec0, 32, 0x0d7cc2dd,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::SetTarget)},
    {"cActiveAnimLookAt_SetState", 0xa05e00, 32, 0xcb12b955, reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::SetState)},
    {"cActiveAnimLookAt_UpdateWithOwner", 0xa05480, 32, 0x18cc5623,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::UpdateWithOwner)},
    {"cActiveAnimLookAt_FindChainIK", 0xa04bc0, 32, 0x46aab940,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::FindChainIK)},
    {"cActiveAnimLookAt_UpdateRequests", 0xa04a10, 32, 0xdca7c96c,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::UpdateRequests)},
    {"cActiveAnimLookAt_LatestRequest", 0xa04cc0, 32, 0xd1c5b317,
     reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::LatestRequest)},
    // Bodies after their thunk inside one record.
    {"cActiveAnimLookAt_AddTime", 0xa05dc0, 32, 0xf8af91ce, reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::AddTime)},
    {"cActiveAnimLookAt_Update", 0xa050d0, 16, 0x25e460f8, reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::Update)},
    {"cActiveAnimLookAt_IsActive", 0xa05a70, 23, 0xa4d1747b, reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::IsActive)},
    {"cActiveAnimLookAt_RequestAt", 0xa04af0, 16, 0xcbbebcca, reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::RequestAt)},
    {"cActiveAnimLookAt_FindRequest", 0xa04e70, 32, 0xe12b57e4, reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::FindRequest)},
    {"cActiveAnimLookAt_RequestCount", 0xa05a90, 16, 0xf66b7069, reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::RequestCount)},
    {"cActiveAnimLookAt_Angles", 0xa04b30, 7, 0x6cb7c29b, reinterpret_cast<void *>(&cActiveAnimLookAtAdapters::Angles)},
};

REGISTER_HOOKS(kHooks);

} // namespace
