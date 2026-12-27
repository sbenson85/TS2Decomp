#include "hook/hooks.h"
#include "sg/cActiveAnimEvent.h"

namespace {

using nGZSceneDBAnim::cActiveAnimEvent;
using nGZSceneDBAnim::cActiveAnimEventAdapters;

// The face bodies run after the image's vtordisp thunks (face slot 1's body is 0xa0a6f0, after its thunk). The
// constructor is the compiler's (named by /alternatename in src/sg/cActiveAnimEvent.cpp).
const HookSpec kHooks[] = {
    {"cActiveAnimEvent_Create", 0xa0a560, 32, 0x2af0815b, reinterpret_cast<void *>(&cActiveAnimEvent::Create)},
    {"cActiveAnimEvent_Construct", 0xa09030, 32, 0x5f0afd20, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimEvent_Constructor)},
    {"cActiveAnimEvent_Destruct", 0xa092b0, 32, 0x9c724336, reinterpret_cast<void *>(&cActiveAnimEventAdapters::Destruct)},
    {"cActiveAnimEvent_DeletingDestructor", 0xa093e0, 32, 0xf1dbb4f7,
     reinterpret_cast<void *>(&cActiveAnimEventAdapters::DeletingDestructor)},
    {"cActiveAnimEvent_Advance", 0xa09440, 32, 0x1a4740c9, reinterpret_cast<void *>(&cActiveAnimEventAdapters::Advance)},
    {"cActiveAnimEvent_Shift", 0xa0a6f0, 32, 0x088d43a2, reinterpret_cast<void *>(&cActiveAnimEventAdapters::AddTime)},
    {"cActiveAnimEvent_Update", 0xa0a5f0, 32, 0x9504dbe5, reinterpret_cast<void *>(&cActiveAnimEventAdapters::Update)},
    {"cActiveAnimEvent_QueryInterface", 0xa0a650, 32, 0x036b6eea,
     reinterpret_cast<void *>(&cActiveAnimEventAdapters::QueryInterface)},
    {"cActiveAnimEvent_UpdateFromRequest", 0xa0a150, 32, 0xe2e03188,
     reinterpret_cast<void *>(&cActiveAnimEventAdapters::UpdateFromRequest)},
    {"cActiveAnimEvent_UpdateWithoutRequest", 0xa09540, 32, 0x9f08843a,
     reinterpret_cast<void *>(&cActiveAnimEventAdapters::UpdateWithoutRequest)},
};
REGISTER_HOOKS(kHooks);

} // namespace
