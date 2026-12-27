#include "hook/hooks.h"
#include "sg/cAnimEventCB.h"

namespace {

using nTSSG::AN_cAnimEventCB_Constructor;
using nTSSG::cAnimEventCB;
using nTSSG::cAnimEventCBAdapters;

// Lane 261215t: nTSSG::cAnimEventCB (vtable 0xdb3edc, 0x10 bytes).
// Folded cross-family bodies (AddRef 0x15e520, Release 0x1f5100, SetEventId 0x2b7070, SetFlags 0x14a260) are
// overridden natively and never hooked. Destructor body 0x2b6f10 is only called by 0x2b6f20 (in_effect: callers).
const HookSpec kHooks[] = {
    {"nTSSG_cAnimEventCB_Create", 0x2b6f40, 32, 0xe18383e7, reinterpret_cast<void *>(&cAnimEventCB::Create)},
    {"nTSSG_cAnimEventCB_Construct", 0x2b6ef0, 21, 0x54c35613, const_cast<uint8_t *>(&AN_cAnimEventCB_Constructor)},
    {"nTSSG_cAnimEventCB_DeletingDestructor", 0x2b6f20, 32, 0x42fe4101,
     reinterpret_cast<void *>(&cAnimEventCBAdapters::DeletingDestructor)},
    {"nTSSG_cAnimEventCB_QueryInterface", 0x2b7000, 32, 0xa6bab96d,
     reinterpret_cast<void *>(&cAnimEventCBAdapters::QueryInterface)},
    {"nTSSG_cAnimEventCB_Fire", 0x2b6fc0, 32, 0xd136398c, reinterpret_cast<void *>(&cAnimEventCBAdapters::Fire)},
    {"nTSSG_cAnimEventCB_Write", 0x2b7030, 32, 0x2fa0ba59, reinterpret_cast<void *>(&cAnimEventCBAdapters::Write)},
    {"nTSSG_cAnimEventCB_Read", 0x2b6f70, 32, 0x10086881, reinterpret_cast<void *>(&cAnimEventCBAdapters::Read)},
};
REGISTER_HOOKS(kHooks);

} // namespace
