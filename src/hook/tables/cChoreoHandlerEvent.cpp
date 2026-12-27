#include "hook/hooks.h"
#include "sg/cChoreoHandlerEvent.h"

namespace {

using nGZSceneDBAnim::cChoreoHandlerEvent;
using nGZSceneDBAnim::cChoreoHandlerEventAdapters;

// nGZSceneDBAnim::cChoreoHandlerEvent (lane 261215p). QueryInterface is hooked at its body 0xa24ca0 behind the
// image's fused vtordisp thunk 0xa24c89; Handle's vtordisp thunk 0xa24b16 stays unhooked in our vtable; SetOwner
// (0xa232a0) is folded across unrelated classes and stays unhooked.
const HookSpec kHooks[] = {
    {"cChoreoHandlerEvent_Construct", 0xa24980, 32, 0x8885d13d,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChoreoHandlerEvent_Constructor)},
    {"cChoreoHandlerEvent_Destruct", 0xa24a30, 32, 0x04d3142a,
     reinterpret_cast<void *>(&cChoreoHandlerEventAdapters::Destruct)},
    {"cChoreoHandlerEvent_DeletingDestructor", 0xa24a80, 32, 0x566f5ee4,
     reinterpret_cast<void *>(&cChoreoHandlerEventAdapters::DeletingDestructor)},
    {"cChoreoHandlerEvent_Create", 0xa24aa0, 32, 0x89ed8a6f, reinterpret_cast<void *>(&cChoreoHandlerEvent::Create)},
    {"cChoreoHandlerEventUnknown_QueryInterface", 0xa24ca0, 32, 0x3944d423,
     reinterpret_cast<void *>(&cChoreoHandlerEventAdapters::QueryInterface)},
    {"cChoreoHandlerEventFace_Handle", 0xa24b20, 32, 0xd6845260,
     reinterpret_cast<void *>(&cChoreoHandlerEventAdapters::Handle)},
};
REGISTER_HOOKS(kHooks);

} // namespace
