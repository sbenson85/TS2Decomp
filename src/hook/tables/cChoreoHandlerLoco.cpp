#include "hook/hooks.h"
#include "sg/cChoreoHandlerLoco.h"

namespace {

using nGZSceneDBAnim::cChoreoHandlerLoco;
using nGZSceneDBAnim::cChoreoHandlerLocoAdapters;

// cChoreoHandlerLoco (lane 261124n, row CH-2). QueryInterface and SetLocoSet are hooked at their bodies (0xa23e80,
// 0xa23fe0), behind the image's fused vtordisp thunks 0xa23e69 and 0xa23fd7. LocoSet, EntryAt and EntryCount are bodies
// folded across unrelated classes and stay unhooked.
const HookSpec kHooks[] = {
    {"cChoreoHandlerLoco_Construct", 0xa23880, 32, 0x636cbf13,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChoreoHandlerLoco_Constructor)},
    {"cChoreoHandlerLoco_Destruct", 0xa23990, 32, 0x8e49e2b9, reinterpret_cast<void *>(&cChoreoHandlerLocoAdapters::Destruct)},
    {"cChoreoHandlerLoco_DeletingDestructor", 0xa23a90, 32, 0x3e767ab9,
     reinterpret_cast<void *>(&cChoreoHandlerLocoAdapters::DeletingDestructor)},
    {"cChoreoHandlerLoco_Factory", 0xa23bb0, 32, 0xdb499e0f, reinterpret_cast<void *>(&cChoreoHandlerLoco::Create)},
    {"cChoreoHandlerLoco_ClassId", 0xa23c20, 6, 0xd53cb7f8, reinterpret_cast<void *>(&cChoreoHandlerLoco::ClassId)},
    {"cChoreoHandlerLocoFace_Handle", 0xa23c30, 32, 0x90ad693a, reinterpret_cast<void *>(&cChoreoHandlerLocoAdapters::Handle)},
    {"cChoreoHandlerLoco_PushEntry", 0xa23ae0, 32, 0x684a22eb, reinterpret_cast<void *>(&cChoreoHandlerLocoAdapters::PushEntry)},
    {"cChoreoHandlerLoco_RemoveEntryAt", 0xa23f00, 32, 0x72f999f2,
     reinterpret_cast<void *>(&cChoreoHandlerLocoAdapters::RemoveEntryAt)},
    {"cChoreoHandlerLoco_FindEntry", 0xa23e00, 32, 0xd83fa93d, reinterpret_cast<void *>(&cChoreoHandlerLocoAdapters::FindEntry)},
    {"cChoreoHandlerLoco_IndexOfEntry", 0xa23da0, 32, 0x0de2572d,
     reinterpret_cast<void *>(&cChoreoHandlerLocoAdapters::IndexOfEntry)},
    {"cChoreoHandlerLocoUnknown_QueryInterface", 0xa23e80, 32, 0x23010115,
     reinterpret_cast<void *>(&cChoreoHandlerLocoAdapters::QueryInterface)},
    {"cChoreoHandlerLoco_SetLocoSet", 0xa23fe0, 32, 0xbe848afd, reinterpret_cast<void *>(&cChoreoHandlerLocoAdapters::SetLocoSet)},
};
REGISTER_HOOKS(kHooks);

} // namespace
