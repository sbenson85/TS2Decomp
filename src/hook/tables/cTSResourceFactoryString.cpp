#include "hook/hooks.h"
#include "ts/cTSResourceFactoryString.h"

namespace {

using A = cTSResourceFactoryStringAdapters;

const HookSpec kHooks[] = {
    {"cTSResourceFactoryString_Create", 0x1eb9e0, 32, 0x7a59c1d5, reinterpret_cast<void *>(&cTSResourceFactoryString::Create)},
    {"cTSResourceFactoryStringDescription_Create", 0x1eba10, 32, 0x8068c6ec, reinterpret_cast<void *>(&cTSResourceFactoryStringDescription::Create)},
    {"cTSResourceFactoryString_vf8", 0x1ebc00, 32, 0x86ccd278, reinterpret_cast<void *>(&A::StringGetPrivateResource)},
    {"cTSResourceFactoryString_vf9", 0x1eb1a0, 32, 0x506dfada, reinterpret_cast<void *>(&A::StringDeletingDestructor)},
    {"cTSResourceFactoryStringDescription_vf8", 0x1ebd90, 32, 0x4216b55b, reinterpret_cast<void *>(&A::DescriptionGetPrivateResource)},
    {"cTSResourceFactoryStringDescription_vf9", 0x1eb1d0, 32, 0x1b126683, reinterpret_cast<void *>(&A::DescriptionDeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
