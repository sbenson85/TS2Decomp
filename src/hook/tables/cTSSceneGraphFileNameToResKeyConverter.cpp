#include "hook/hooks.h"
#include "ts/cTSSceneGraphFileNameToResKeyConverter.h"

namespace {

// Lane 261213n: cTSSceneGraphFileNameToResKeyConverter (slots 1, 2, 3 are shared_vf_* folded across unrelated
// classes and never hooked).
const HookSpec kHooks[] = {
    {"cTSSceneGraphFileNameToResKeyConverter_Construct", 0x1f5f80, 16, 0x390c75aa,
     reinterpret_cast<void *>(&cTSSceneGraphFileNameToResKeyConverterAdapters::Construct)},
    {"cTSSceneGraphFileNameToResKeyConverter_QueryInterface", 0x1f6ba0, 32, 0x3f9fb843,
     reinterpret_cast<void *>(&cTSSceneGraphFileNameToResKeyConverterAdapters::QueryInterface)},
    {"cTSSceneGraphFileNameToResKeyConverter_KeyFromFileName", 0x1f65d0, 32, 0xd624aab3,
     reinterpret_cast<void *>(&cTSSceneGraphFileNameToResKeyConverterAdapters::KeyFromFileName)},
    {"cTSSceneGraphFileNameToResKeyConverter_FileNameFromKey", 0x1f61f0, 32, 0x45238068,
     reinterpret_cast<void *>(&cTSSceneGraphFileNameToResKeyConverterAdapters::FileNameFromKey)},
    {"cTSSceneGraphFileNameToResKeyConverter_DeletingDestructor", 0x1f61b0, 32, 0xec74b11a,
     reinterpret_cast<void *>(&cTSSceneGraphFileNameToResKeyConverterAdapters::DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
