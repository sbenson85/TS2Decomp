#include "hook/hooks.h"
#include "sg/cActiveAnimLoco.h"

namespace {

using nGZSceneDBAnim::cActiveAnimLoco;
using A = nGZSceneDBAnim::cActiveAnimLocoAdapters;

// The face, unknown and part bodies run after their vtordisp thunks (the image's, `sub ecx, [ecx - 4]; jmp body`); the
// destructor also calls the face's ClearChannels directly.
const HookSpec kHooks[] = {
    {"cActiveAnimLoco_Construct", 0x9f98b0, 32, 0xbd834594,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimLoco_Constructor)},
    {"cActiveAnimLoco_Destruct", 0x9f9a30, 32, 0xbcfa187c, reinterpret_cast<void *>(&A::Destruct)},
    {"cActiveAnimLoco_DeletingDestructor", 0x9f9b10, 32, 0x54d5cebc, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cActiveAnimLoco_Create", 0x9faad0, 32, 0xa699643d, reinterpret_cast<void *>(&cActiveAnimLoco::Create)},
    {"cActiveAnimLoco_ClearChannels", 0x9fda40, 32, 0x7efa423c, reinterpret_cast<void *>(&A::ClearChannels)},
    {"cActiveAnimLoco_ClearCycles", 0x9fd970, 32, 0x1630ee02, reinterpret_cast<void *>(&A::ClearCycles)},
    {"cActiveAnimLoco_ClearSlots", 0x9fd9c0, 32, 0x5bc983c4, reinterpret_cast<void *>(&A::ClearSlots)},
    {"cActiveAnimLoco_FindCyclePair", 0x9fa9b0, 32, 0x34307f5e, reinterpret_cast<void *>(&A::FindCyclePair)},
    {"cActiveAnimLoco_BlendPlace", 0x9f9dd0, 32, 0xaa2b488d, reinterpret_cast<void *>(&A::BlendPlace)},
    {"cActiveAnimLoco_BlendRates", 0x9f9ef0, 32, 0x0149f13c, reinterpret_cast<void *>(&A::BlendRates)},
    {"cActiveAnimLoco_LengthWeight", 0x9fa050, 32, 0xa7d85d23, reinterpret_cast<void *>(&A::LengthWeight)},
    {"cActiveAnimLoco_MarkCycles", 0x9fd2e0, 32, 0xf3e63acc, reinterpret_cast<void *>(&A::MarkCycles)},
    {"cActiveAnimLoco_AddCycle", 0x9fd460, 32, 0xdeed05f7, reinterpret_cast<void *>(&A::AddCycle)},
    {"cActiveAnimLoco_AddSlotCycles", 0x9fd6b0, 32, 0xc612d879, reinterpret_cast<void *>(&A::AddSlotCycles)},
    {"cActiveAnimLoco_TurnToward", 0x9fa6d0, 32, 0xf571250b, reinterpret_cast<void *>(&A::TurnToward)},
    {"cActiveAnimLoco_BlendFromSource", 0x9fa0e0, 32, 0x57b2b88b, reinterpret_cast<void *>(&A::BlendFromSource)},
    // fused after their vtordisp thunks (the image's): the face's slots 0 and 1, the unknown's QueryInterface, the part's
    // slot 1
    {"cActiveAnimLoco_Update", 0x9f9b80, 32, 0xc73ccae9, reinterpret_cast<void *>(&A::Advance)},
    {"cActiveAnimLoco_AddTime", 0x9feb50, 32, 0x728b8d6e, reinterpret_cast<void *>(&A::AddTime)},
    {"cActiveAnimLoco_QueryInterface", 0x9fd900, 32, 0x14d400d9, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cActiveAnimLoco_PartClear", 0x9fd2c0, 26, 0xf4747a98, reinterpret_cast<void *>(&A::Clear)},
    {"cActiveAnimLoco_PlanFromRequest", 0x9fdaa0, 32, 0xdf511a75, reinterpret_cast<void *>(&A::PlanFromRequest)},
    // the face's slot 10 (the plan from the owner's request), fused after its vtordisp thunk
    {"cActiveAnimLoco_Plan", 0x9fab70, 32, 0xef38c4f8, reinterpret_cast<void *>(&A::Update)},
    {"FUN_a01a7910", 0x1a7910, 32, 0xd9b42a3f, reinterpret_cast<void *>(&nGZSceneDBAnim::HeadingOf)},
};
REGISTER_HOOKS(kHooks);

} // namespace
