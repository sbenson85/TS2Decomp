// cTSTextureRecipeImageData (lane 261129g): the factory; everything else is in effect through it
// (src/sg/cTSTextureRecipeImageData.h).
#include "hook/hooks.h"
#include "sg/cTSTextureRecipeImageData.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSTextureRecipeImageData_Create", 0xcc42f0, 32, 0xe1844257, &cTSTextureRecipeImageData::Create},
    {"cTSTextureRecipeImageData_GetClassId", 0xcc4350, 6, 0x9c178806, &cTSTextureRecipeImageData::GetClassId},
};
REGISTER_HOOKS(kHooks);

} // namespace
