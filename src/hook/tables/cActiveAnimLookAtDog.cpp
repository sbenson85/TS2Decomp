#include "hook/hooks.h"
#include "sg/cActiveAnimLookAtDog.h"

namespace {

using nGZSceneDBAnim::cActiveAnimLookAtDog;
using nGZSceneDBAnim::cActiveAnimLookAtDogAdapters;

// The unknown and look-at face bodies run after the image's vtordisp thunks (`sub ecx, [ecx - 4]; jmp body`), which
// put `this` at the face's static place; bodies that follow their thunk inside one record carry a hand-computed CRC
// (tools/hookcrc.py, docs/verification.md). Not hooked: the thunks; the base slots this class's tables inherit
// (cActiveAnimLookAt's table serves them). Slot 23 0x9ec1b0 is 6 bytes and only this class's primary table holds it.
const HookSpec kHooks[] = {
    {"cActiveAnimLookAtDog_Construct", 0xa06110, 32, 0x6f3cc85a,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimLookAtDog_Constructor)},
    {"cActiveAnimLookAtDog_Destruct", 0xa06300, 32, 0x6e3270b0,
     reinterpret_cast<void *>(&cActiveAnimLookAtDogAdapters::Destruct)},
    {"cActiveAnimLookAtDog_DeletingDestructor", 0xa06390, 32, 0xd1d39c15,
     reinterpret_cast<void *>(&cActiveAnimLookAtDogAdapters::DeletingDestructor)},
    {"cActiveAnimLookAtDog_Create", 0xa08c30, 32, 0x273528a5, reinterpret_cast<void *>(&cActiveAnimLookAtDog::Create)},
    {"cActiveAnimLookAtDog_ChainRootJoint", 0xa08b70, 32, 0xee48d477,
     reinterpret_cast<void *>(&cActiveAnimLookAtDogAdapters::ChainRootJoint)},
    {"cActiveAnimLookAtDog_ChainEndJoint", 0xa08ba0, 32, 0xc1687c6d,
     reinterpret_cast<void *>(&cActiveAnimLookAtDogAdapters::ChainEndJoint)},
    {"cActiveAnimLookAtDog_EndJointName", 0xa08cc0, 6, 0x7216b429,
     reinterpret_cast<void *>(&cActiveAnimLookAtDogAdapters::EndJointName)},
    {"cActiveAnimLookAtDog_StrategyClassId", 0x9ec1b0, 6, 0x744a4c5e,
     reinterpret_cast<void *>(&cActiveAnimLookAtDogAdapters::StrategyClassId)},
    {"cActiveAnimLookAtDog_ToLimitFrame", 0xa08bd0, 32, 0x0937341b,
     reinterpret_cast<void *>(&cActiveAnimLookAtDog::ToLimitFrame)},
    {"cActiveAnimLookAtDog_FromLimitFrame", 0xa08c00, 32, 0xaaf15f71,
     reinterpret_cast<void *>(&cActiveAnimLookAtDog::FromLimitFrame)},
    // Bodies after their thunk inside one record (Advance 0xa063c0, behind 0xa063b3, is in db/missed-functions.jsonl).
    {"cActiveAnimLookAtDog_Advance", 0xa063c0, 32, 0xe2301b8d,
     reinterpret_cast<void *>(&cActiveAnimLookAtDogAdapters::Advance)},
    {"cActiveAnimLookAtDog_QueryInterface", 0xa08cd0, 32, 0xe5eb9415,
     reinterpret_cast<void *>(&cActiveAnimLookAtDogAdapters::QueryInterface)},
    {"cActiveAnimLookAtDog_SetState", 0xa08d40, 32, 0xcb12b955,
     reinterpret_cast<void *>(&cActiveAnimLookAtDogAdapters::SetState)},
};

REGISTER_HOOKS(kHooks);

} // namespace
