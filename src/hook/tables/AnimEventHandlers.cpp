#include "hook/hooks.h"
#include "sg/EffectKeys.h"
#include "sg/cCustomEventHandler.h"
#include "sg/cCustomEventHandler2.h"
#include "sg/cEventHandler.h"
#include "sg/cEventHandlerCinematics.h"
#include "sg/cEventHandlerReach.h"

namespace {

using nGZSceneDBAnim::cEventHandler;
using nGZSceneDBAnim::cEventHandlerAdapters;
using nTSSG::cCustomEventHandler;
using nTSSG::cCustomEventHandlerAdapters;
using nTSSG::cCustomEventHandler2;
using nTSSG::cCustomEventHandler2Adapters;
using nTSSG::cEventHandlerCinematics;
using nTSSG::cEventHandlerCinematicsAdapters;
using nTSSG::cEventHandlerReach;
using nTSSG::cEventHandlerReachAdapters;

#define EH_ADAPTER(name) reinterpret_cast<void *>(&cEventHandlerAdapters::name)
#define CEH2_ADAPTER(name) reinterpret_cast<void *>(&cCustomEventHandler2Adapters::name)
#define CEH_ADAPTER(name) reinterpret_cast<void *>(&cCustomEventHandlerAdapters::name)
#define CIN_ADAPTER(name) reinterpret_cast<void *>(&cEventHandlerCinematicsAdapters::name)
#define RCH_ADAPTER(name) reinterpret_cast<void *>(&cEventHandlerReachAdapters::name)

// The animation event handlers (lanes 261125i, 261125m, 261125p, 261125t and 261126d): nGZSceneDBAnim::cEventHandler,
// nTSSG::cCustomEventHandler2, nTSSG::cEventHandlerCinematics, nTSSG::cEventHandlerReach and nTSSG::cCustomEventHandler.
// The constructors are the compiler's (named by /alternatename in each class's .cpp). The face bodies run after the
// image's vtordisp thunks (this = the cIGZUnknown face +0x10 for QueryInterface, the cIEventHandler face +0x18 for
// HandleEvents). The QueryInterface bodies 0x2b9d40, 0x2bb4d0, 0x2bae40 and 0x2b7ce0 (reached only by their thunks) are
// listed in
// db/missed-functions.jsonl. Unhooked: the shared AddRef 0x204940 and Release 0x9d1420 (and their jmp stubs 0x2b7a60,
// 0x2b7d40) and the thunks.
// PlayKeySound 0x2b97b0 and KeyOffset 0x2b7ed0 are hooked through adapters (their member pointers carry the virtual
// base).
const HookSpec kHooks[] = {
    // nGZSceneDBAnim::cEventHandler.
    {"cEventHandler_Construct", 0x9d1260, 32, 0x0ad64634,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cEventHandler_Constructor)},
    {"cEventHandler_Destruct", 0x9d12e0, 32, 0xfe18fb13, EH_ADAPTER(Destruct)},
    {"cEventHandler_DeletingDestructor", 0x9d1320, 32, 0xa97b6573, EH_ADAPTER(DeletingDestructor)},
    {"cEventHandler_Create", 0x9d1340, 32, 0x89ea54dd, reinterpret_cast<void *>(&cEventHandler::Create)},
    {"cEventHandler_ClassId", 0x9d1370, 6, 0xb538cb24, reinterpret_cast<void *>(&cEventHandler::ClassId)},
    {"cEventHandler_QueryInterface", 0x9d13c0, 32, 0x315581aa, EH_ADAPTER(QueryInterface)},
    {"cEventHandler_HandleEvents", 0x9d1380, 32, 0xfedf27d3, EH_ADAPTER(HandleEvents)},
    // nTSSG::cCustomEventHandler2.
    {"cCustomEventHandler2_Construct", 0x2b7db0, 32, 0xb2740bec,
     const_cast<uint8_t *>(&nTSSG::TS_cCustomEventHandler2_Constructor)},
    {"cCustomEventHandler2_Destruct", 0x2b7e60, 32, 0x384788a0, CEH2_ADAPTER(Destruct)},
    {"cCustomEventHandler2_DeletingDestructor", 0x2b7eb0, 32, 0x3a06668e, CEH2_ADAPTER(DeletingDestructor)},
    {"cCustomEventHandler2_Create", 0x2b7f30, 32, 0xa5687410, reinterpret_cast<void *>(&cCustomEventHandler2::Create)},
    {"cCustomEventHandler2_ClassId", 0x2b7fa0, 6, 0x7a907713, reinterpret_cast<void *>(&cCustomEventHandler2::ClassId)},
    {"cCustomEventHandler2_QueryInterface", 0x2b9d40, 32, 0x2f365ca5, CEH2_ADAPTER(QueryInterface)},
    {"cCustomEventHandler2_PlayKeySound", 0x2b97b0, 32, 0x4fe7e686, CEH2_ADAPTER(PlayKeySound)},
    {"cCustomEventHandler2_HandleEvents", 0x2b83c0, 32, 0x95ee9cd2, CEH2_ADAPTER(HandleEvents)}, // lane 261125p
    // The sound key's footstep effects (lane 261126d). QueryCounted 0x2b7d50 has one byte-identical copy elsewhere
    // (db/families.jsonl), left alone.
    {"cCustomEventHandler2_SoundKeyFollowUp", 0x2b9d90, 32, 0x4a839de4, CEH2_ADAPTER(SoundKeyFollowUp)},
    {"nTSSG_QueryCounted", 0x2b7d50, 32, 0xe9bbb6d9, reinterpret_cast<void *>(&nTSSG::QueryCounted)},
    {"nTSSG_FootstepEffectName", 0x2b7fb0, 32, 0x624a9f12, reinterpret_cast<void *>(&nTSSG::FootstepEffectName)},
    {"nTSSG_FootstepKindOf", 0x2b8210, 32, 0x2fa9661a, reinterpret_cast<void *>(&nTSSG::FootstepKindOf)},
    {"nTSSG_RightFootAhead", 0x2b9ba0, 32, 0xbb7110fb, reinterpret_cast<void *>(&nTSSG::RightFootAhead)},
    // nTSSG::cEventHandlerCinematics.
    {"cEventHandlerCinematics_Construct", 0x2bae90, 32, 0xc3929539,
     const_cast<uint8_t *>(&nTSSG::TS_cEventHandlerCinematics_Constructor)},
    {"cEventHandlerCinematics_Destruct", 0x2baf60, 32, 0x9e58289e, CIN_ADAPTER(Destruct)},
    {"cEventHandlerCinematics_DeletingDestructor", 0x2bafb0, 32, 0x3afaa325, CIN_ADAPTER(DeletingDestructor)},
    {"cEventHandlerCinematics_Create", 0x2bafd0, 32, 0x79fb6392,
     reinterpret_cast<void *>(&cEventHandlerCinematics::Create)},
    {"cEventHandlerCinematics_ClassId", 0x2bb040, 6, 0xe7bc70e5,
     reinterpret_cast<void *>(&cEventHandlerCinematics::ClassId)},
    {"cEventHandlerCinematics_QueryInterface", 0x2bb4d0, 32, 0xc3d385ed, CIN_ADAPTER(QueryInterface)},
    {"cEventHandlerCinematics_HandleEvents", 0x2bb050, 32, 0x392a2ee7, CIN_ADAPTER(HandleEvents)},
    // nTSSG::cEventHandlerReach (lane 261125m).
    {"cEventHandlerReach_Construct", 0x2ba0e0, 32, 0x2ef69bf2,
     const_cast<uint8_t *>(&nTSSG::TS_cEventHandlerReach_Constructor)},
    {"cEventHandlerReach_Destruct", 0x2ba1b0, 32, 0x9c23bc8c, RCH_ADAPTER(Destruct)},
    {"cEventHandlerReach_DeletingDestructor", 0x2ba200, 32, 0xcb623ccf, RCH_ADAPTER(DeletingDestructor)},
    {"cEventHandlerReach_Create", 0x2ba220, 32, 0x46290a73, reinterpret_cast<void *>(&cEventHandlerReach::Create)},
    {"cEventHandlerReach_ClassId", 0x2ba290, 6, 0x207cbc01, reinterpret_cast<void *>(&cEventHandlerReach::ClassId)},
    {"cEventHandlerReach_QueryInterface", 0x2bae40, 32, 0x9ef8d80c, RCH_ADAPTER(QueryInterface)},
    {"cEventHandlerReach_HandleEvents", 0x2ba2a0, 32, 0x74045a66, RCH_ADAPTER(HandleEvents)},
    // cCustomEventHandler2::KeyOffset (lane 261125m; called by cCustomEventHandler2's and the reach handler's
    // HandleEvents).
    {"cCustomEventHandler2_KeyOffset", 0x2b7ed0, 32, 0x7a9596e7, CEH2_ADAPTER(KeyOffset)},
    // The effect keys (lane 261125t, sg/EffectKeys.h): the node's effects extension and the effect key handler.
    {"nTSSG_EffectManagerOf", 0xb3c1d0, 32, 0xc069d33b, reinterpret_cast<void *>(&nTSSG::EffectManagerOf)},
    {"nTSSG_HandleEffectKey", 0xb3c350, 32, 0x7bba5b96, reinterpret_cast<void *>(&nTSSG::HandleEffectKey)},
    // nTSSG::cCustomEventHandler (lane 261125t). The QueryInterface body 0x2b7ce0 is reached only by its thunk 0x2b7cd8.
    {"cCustomEventHandler_Construct", 0x2b7930, 32, 0x85e322ef,
     const_cast<uint8_t *>(&nTSSG::TS_cCustomEventHandler_Constructor)},
    {"cCustomEventHandler_Destruct", 0x2b79e0, 32, 0x013babee, CEH_ADAPTER(Destruct)},
    {"cCustomEventHandler_DeletingDestructor", 0x2b7a30, 32, 0x9f660e18, CEH_ADAPTER(DeletingDestructor)},
    {"cCustomEventHandler_Create", 0x2b7a70, 32, 0x36a4bf7e, reinterpret_cast<void *>(&cCustomEventHandler::Create)},
    {"cCustomEventHandler_ClassId", 0x2b7ae0, 6, 0x33983642, reinterpret_cast<void *>(&cCustomEventHandler::ClassId)},
    {"cCustomEventHandler_QueryInterface", 0x2b7ce0, 32, 0xca7115d7, CEH_ADAPTER(QueryInterface)},
    {"cCustomEventHandler_HandleEvents", 0x2b7af0, 32, 0x41d0f486, CEH_ADAPTER(HandleEvents)},
};

#undef EH_ADAPTER
#undef CEH2_ADAPTER
#undef CEH_ADAPTER
#undef CIN_ADAPTER
#undef RCH_ADAPTER

REGISTER_HOOKS(kHooks);

} // namespace
