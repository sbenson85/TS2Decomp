#include "hook/hooks.h"
#include "sg/cSceneDBAnimSystem.h"

namespace {

using Sys = nGZSceneDBAnim::cSceneDBAnimSystem;
using Adapters = nGZSceneDBAnim::cSceneDBAnimSystemAdapters;

// The creator makes our class, so every slot below 0x9dae50 runs from our vtables (in effect through callers); the
// slots our compiler reproduces byte for byte are also hooked at their own bodies, through the adapters.
const HookSpec kHooks[] = {
    {"cSceneDBAnimSystem_Create", 0x9dae50, 32, 0xdfcce36f, reinterpret_cast<void *>(&Sys::Create)},
    {"cSceneDBAnimSystem_GetTimer", 0x9dac40, 13, 0x553c226d, reinterpret_cast<void *>(&Adapters::GetTimer)},
    {"cSceneDBAnimSystem_GetManager", 0x9dabe0, 13, 0x5f26b0aa, reinterpret_cast<void *>(&Adapters::GetManager)},
    {"cSceneDBAnimSystem_SetCacheLimit", 0x9dba10, 32, 0x75df88e9, reinterpret_cast<void *>(&Adapters::SetCacheLimit)},
    {"cSceneDBAnimSystem_FlushCached", 0x9dada0, 32, 0x284bcafb, reinterpret_cast<void *>(&Adapters::FlushCached)},
    {"cSceneDBAnimSystem_FlushResident", 0x9dadd0, 32, 0xfdadec40, reinterpret_cast<void *>(&Adapters::FlushResident)},
    {"cSceneDBAnimSystem_ResetPredictiveStats", 0x9db870, 21, 0x6b399b6f,
     reinterpret_cast<void *>(&Adapters::ResetPredictiveStats)},
    {"cSceneDBAnimSystem_ManagerCount", 0x9db270, 10, 0xf9b9f290, reinterpret_cast<void *>(&Adapters::ManagerCount)},
    {"cSceneDBAnimSystem_RandomUint32", 0x9db390, 8, 0xfee46ecc, reinterpret_cast<void *>(&Adapters::RandomUint32)},
    {"cSceneDBAnimSystem_RandomFloat", 0x9db370, 17, 0x91420ef8, reinterpret_cast<void *>(&Adapters::RandomFloat)},
};
REGISTER_HOOKS(kHooks);

} // namespace
