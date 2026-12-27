// nTSSG::cTerrain (lanes 261112n, 261112o, 261209l, 261211p; src/sg/cTerrain.h): the factory 0x295800 (standalone shape:
// the constructor, destructors and slots are reached only through it), the water render parameters and cliff tunables
// readers, their Load / Unload, the pair that loads and unloads both, and the water subsets (0x295d30, 0x298710,
// 0x297ad0, and the gene order 0x294b90).
#include "hook/hooks.h"
#include "sg/cTerrain.h"
#include "sg/cTerrainCliff.h"
#include "sg/cTerrainWater.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSSG_cTerrain_ReadWaterRenderParameters", 0x3b7c40, 32, 0xc58031e6, &nTSSG::cTerrain::ReadWaterRenderParameters},
    {"nTSSG_cTerrain_LoadWaterRenderParameters", 0x3b9360, 24, 0xd167a7df, &nTSSG::cTerrain::LoadWaterRenderParameters},
    {"nTSSG_cTerrain_UnloadWaterRenderParameters", 0x3b9380, 19, 0xde6e4ad9, &nTSSG::cTerrain::UnloadWaterRenderParameters},
    {"nTSSG_cTerrain_ReadCliffTunables", 0x3b4380, 32, 0xa7b43f9c, &nTSSG::cTerrain::ReadCliffTunables},
    {"nTSSG_cTerrain_LoadCliffTunables", 0x3b55b0, 24, 0x8d149065, &nTSSG::cTerrain::LoadCliffTunables},
    {"nTSSG_cTerrain_UnloadCliffTunables", 0x3b55d0, 19, 0xc0d59fa8, &nTSSG::cTerrain::UnloadCliffTunables},
    {"nTSSG_cTerrain_LoadTunables", 0x298050, 29, 0x584b053c, &nTSSG::cTerrain::LoadTunables},
    {"nTSSG_cTerrain_UnloadTunables", 0x298070, 29, 0xdf3a6b19, &nTSSG::cTerrain::UnloadTunables},
    {"nTSSG_cTerrain_IsTriangleDry", 0x295d30, 32, 0xa120223c, MemberAddress<&nTSSG::cTerrain::IsTriangleDry>()},
    {"nTSSG_cTerrain_GetLotSubsetBaseName", 0x298710, 22, 0xc014f165, MemberAddress<&nTSSG::cTerrain::GetLotSubsetBaseName>()},
    {"nTSSG_cTerrain_AssignLotSubset", 0x297ad0, 32, 0xa8d0d371, MemberAddress<&nTSSG::cTerrain::AssignLotSubset>()},
    {"nTSSG_cTerrain_Create", 0x295800, 32, 0x80405491, &nTSSG::cTerrain::Create},
    {"nTSSG_TerrainGene_Less", 0x294b90, 32, 0x0622c55b, &nTSSG::TerrainGene::Less},
};
REGISTER_HOOKS(kHooks);

} // namespace
