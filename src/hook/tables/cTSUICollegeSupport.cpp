#include "hook/hooks.h"
#include "ui/cTSUICollegeSupport.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUICollegeSupport_Create", 0x722549, 32, 0x21d48bbd, reinterpret_cast<void *>(&cTSUICollegeSupport::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
