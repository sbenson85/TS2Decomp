#include "hook/hooks.h"
#include "ts/cTSEffectsManager.h"

namespace {

using A = cTSEffectsManagerAdapters;

const HookSpec kHooks[] = {
    {"cTSEffectsManager_Create", 0xbc86f0, 32, 0xaddbd5b7, reinterpret_cast<void *>(&cTSEffectsManager::Create)},
    {"cTSEffectsManager_Construct", 0xbc4870, 32, 0xb5c93b6f, reinterpret_cast<void *>(&A::Construct)},
    {"cTSEffectsManager_Destruct", 0xbc5500, 32, 0x95460353, reinterpret_cast<void *>(&A::Destruct)},
    {"cTSEffectsManager_HasEffectName", 0xbc8d90, 32, 0xef2a78f9, reinterpret_cast<void *>(&A::HasEffectName)},
    {"cTSEffectsManager_ReleaseAllEffects", 0xbcb1a0, 32, 0x86625fd4, reinterpret_cast<void *>(&A::ReleaseAllEffects)},
    {"cTSEffectsManager_RefreshDetail", 0xbcb210, 32, 0x1fbc90c1, reinterpret_cast<void *>(&A::RefreshDetail)},
    {"cTSEffectsManager_FlushPending", 0xbc59d0, 32, 0x549fce28, reinterpret_cast<void *>(&A::FlushPending)},
    {"cTSEffectsManager_Reload", 0xbc6670, 32, 0x9074c10f, reinterpret_cast<void *>(&A::Reload)},
    {"cTSEffectsManager_AcquireEffect", 0xbc9ab0, 32, 0x65bd8326, reinterpret_cast<void *>(&A::AcquireEffect)},
    {"cTSEffectsManager_FindEffectIndex", 0xbc8590, 32, 0x83bbca92, reinterpret_cast<void *>(&A::FindEffectIndex)},
    {"cTSEffectsManager_FindAliasIndex", 0xbc8620, 32, 0xc6cadde3, reinterpret_cast<void *>(&A::FindAliasIndex)},
    {"cTSEffectsManager_ApplyParserState", 0xbc9e20, 32, 0x9eae70c3, reinterpret_cast<void *>(&A::ApplyParserState)},
    {"cTSEffectsManager_ApplySettings", 0xbc6e10, 32, 0x6ceb0c79, reinterpret_cast<void *>(&A::ApplySettings)},
    {"cTSEffectsManager_CounterBlend", 0xbcb3f0, 32, 0x6b46ab6a, reinterpret_cast<void *>(&A::CounterBlend)},
    {"cTSEffectsManager_ActivityWalk", 0xbc6560, 32, 0x03628dd2, reinterpret_cast<void *>(&A::ActivityWalk)},
    {"cTSEffectsManager_OnTimer", 0xbc7350, 32, 0xe76932c9, reinterpret_cast<void *>(&cTSEffectsManager::OnTimer)},
    {"cTSEffectsManager_SendText",0xbca590, 32, 0xad59d7c9, reinterpret_cast<void *>(&cTSEffectsManager::SendText)},
    {"FUN_a0bcb4c0", 0xbcb4c0, 32, 0xb0753eb0, MemberAddress<&cTSEffectsManager::ApplyDetail>()},
    {"FUN_a0bc6050", 0xbc6050, 32, 0xe4c753be, MemberAddress<&cTSEffectsManager::MakeChild>()},
    {"FUN_a0bcb260", 0xbcb260, 32, 0x8ac50608, MemberAddress<&cTSEffectsManager::SendChildBlend>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
