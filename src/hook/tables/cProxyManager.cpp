#include "hook/hooks.h"
#include "world/WorldWallEdits.h"
#include "world/cProxyManager.h"

namespace {

using A = nTSWorld::cProxyManagerAdapters;

// lane 261208o (world-lot WL-3c).
const HookSpec kHooks[] = {
    {"nTSWorld_cProxyManager_QueryInterface", 0x81bbe0, 32, 0xd7565d30, reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSWorld_cProxyManager_Init", 0x81adc0, 32, 0x77377103, reinterpret_cast<void *>(&A::Init)},
    {"nTSWorld_cProxyManager_Shutdown", 0x81d070, 32, 0x0b865102, reinterpret_cast<void *>(&A::Shutdown)},
    {"nTSWorld_cProxyManager_Write", 0x81cfc0, 32, 0x00fa8697, reinterpret_cast<void *>(&A::Write)},
    {"nTSWorld_cProxyManager_Read", 0x81af70, 32, 0xe6c25f4f, reinterpret_cast<void *>(&A::Read)},
    {"nTSWorld_cProxyManager_CollectFrom", 0x81b7e0, 32, 0xc757c6e8, reinterpret_cast<void *>(&A::CollectFrom)},
    {"nTSWorld_cProxyManager_ApplyTo", 0x81c2e0, 32, 0xaee94493, reinterpret_cast<void *>(&A::ApplyTo)},
    {"nTSWorld_cProxyManager_Destruct", 0x81ab60, 32, 0x2a23a548, reinterpret_cast<void *>(&A::Destruct)},
    {"nTSWorld_cProxyManager_DeletingDestruct", 0x81acf0, 32, 0x99cc617d, reinterpret_cast<void *>(&A::Destroy)},
    {"nTSWorld_cProxyManager_NameMapInstance", 0x81d0c0, 32, 0x76a2b015, MemberAddress<&nTSWorld::cProxyManager::NameMapInstance>()},
    {"nTSWorld_cProxyManager_GuidMapInstance", 0x81ad80, 32, 0x781c0b15, MemberAddress<&nTSWorld::cProxyManager::GuidMapInstance>()},
    {"nTSWorld_cProxyManager_Construct", 0x81aad0, 32, 0x6afb71ee, reinterpret_cast<void *>(&A::Construct)},
    {"nTSWorld_cProxyManager_Create", 0x81ad10, 32, 0xe4952e2d, reinterpret_cast<void *>(&nTSWorld::cProxyManager::Create)},
    {"nTSWorld_cProxyManager_ClassId", 0x81ad70, 6, 0x256c4c77, reinterpret_cast<void *>(&nTSWorld::cProxyManager::ClassId)},
    {"nTSWorld_cProxyManager_CollectFloorPatterns", 0x81b030, 32, 0x97fd0c29, MemberAddress<&nTSWorld::cProxyManager::CollectFloorPatterns>()},
    {"nTSWorld_cProxyManager_CollectWallPatterns", 0x81b810, 32, 0x8b9fb6c3, MemberAddress<&nTSWorld::cProxyManager::CollectWallPatterns>()},
    {"nTSWorld_cProxyManager_CollectWallParts", 0x81b3a0, 32, 0x433f66e8, MemberAddress<&nTSWorld::cProxyManager::CollectWallParts>()},
    {"nTSWorld_cProxyManager_CollectRoofPattern", 0x81b750, 32, 0x590772fc, MemberAddress<&nTSWorld::cProxyManager::CollectRoofPattern>()},
    {"nTSWorld_cProxyManager_ApplyWallPatterns", 0x81cc10, 32, 0x48f9e832, MemberAddress<&nTSWorld::cProxyManager::ApplyWallPatterns>()},
    {"nTSWorld_cProxyManager_ApplyFloorPatterns", 0x81c030, 32, 0x2eed57c4, MemberAddress<&nTSWorld::cProxyManager::ApplyFloorPatterns>()},
    {"nTSWorld_cProxyManager_ApplyWallParts", 0x81c350, 32, 0xe91a9cb5, MemberAddress<&nTSWorld::cProxyManager::ApplyWallParts>()},
    {"nTSWorld_cProxyManager_ApplyRoofPattern", 0x81cb40, 32, 0xf67338f9, MemberAddress<&nTSWorld::cProxyManager::ApplyRoofPattern>()},
    // The helper module's wall edits (lane 261208r).
    {"worldwalls_RemoveWall", 0x7f2200, 32, 0x04997f5d, reinterpret_cast<void *>(&worldwalls::RemoveWall)},
    {"worldwalls_RemoveUnnamedWall", 0x7f2010, 32, 0xbacbf1b9, reinterpret_cast<void *>(&worldwalls::RemoveUnnamedWall)},
    {"worldwalls_AddWallOfKind", 0x7f1df0, 32, 0xc7f9aaa7, reinterpret_cast<void *>(&worldwalls::AddWallOfKind)},
};
REGISTER_HOOKS(kHooks);

} // namespace
