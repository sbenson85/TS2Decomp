#include "hook/hooks.h"
#include "ts/cTSEffectsCollection.h"

namespace {

using A = cTSEffectsCollectionAdapters;

const HookSpec kHooks[] = {
    {"cTSEffectsCollection_Construct", 0xbd7210, 32, 0x57624182, reinterpret_cast<void *>(&A::Construct)},
    {"cTSEffectsCollection_Destruct", 0xbd7670, 32, 0xef371bec, reinterpret_cast<void *>(&A::Destruct)},
    {"cTSEffectsCollection_Create", 0xbd8820, 32, 0xe828012d, reinterpret_cast<void *>(&cTSEffectsCollection::Create)},
    {"cTSEffectsCollection_Clear", 0xbd8680, 32, 0x5d46290b, reinterpret_cast<void *>(&A::Clear)},
    {"cTSEffectsCollection_FindEffectIndex", 0xbd87b0, 32, 0x73534135, reinterpret_cast<void *>(&A::FindEffectIndex)},
    {"cTSEffectsCollection_MergeInto", 0xbd7f30, 32, 0x479d3602, reinterpret_cast<void *>(&A::MergeInto)},
    {"cTSEffectsCollection_AddAllTo", 0xbd8080, 32, 0x89965a61, reinterpret_cast<void *>(&A::AddAllTo)},
    {"cTSEffectsCollection_AppendTo", 0xbd8160, 32, 0x68fb2320, reinterpret_cast<void *>(&A::AppendTo)},
};
REGISTER_HOOKS(kHooks);

} // namespace
