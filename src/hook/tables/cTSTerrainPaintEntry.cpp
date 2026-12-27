#include "hook/hooks.h"
#include "world/cTSTerrainPaintEntry.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSTerrainPaintEntry_cTSTerrainPaintEntry", 0xc9fd20, 32, 0x5993063e, reinterpret_cast<void *>(&cTSTerrainPaintEntryAdapters::Constructor)},
    {"cTSTerrainPaintEntry_dtor", 0xca0460, 32, 0x1d759d57, reinterpret_cast<void *>(&cTSTerrainPaintEntryAdapters::Destructor)},
    {"cTSTerrainPaintEntry_DeletingDestructor", 0xca0660, 32, 0xd30bfd8f, reinterpret_cast<void *>(&cTSTerrainPaintEntryAdapters::DeletingDestructor)},
    {"cTSTerrainPaintEntry_QueryInterface", 0xca3130, 32, 0x6d74f61f, reinterpret_cast<void *>(&cTSTerrainPaintEntryAdapters::QueryInterface)},
    {"cTSTerrainPaintEntry_SaveToPropertySet", 0xca2680, 32, 0xb1b79a3d, reinterpret_cast<void *>(&cTSTerrainPaintEntryAdapters::SaveToPropertySet)},
    {"cTSTerrainPaintEntry_LoadFromPropertySet", 0xca4480, 32, 0x9091689c, reinterpret_cast<void *>(&cTSTerrainPaintEntryAdapters::LoadFromPropertySet)},
    {"cTSTerrainPaintEntry_CopyFrom", 0xca11e0, 32, 0x4a24cd1e, reinterpret_cast<void *>(&cTSTerrainPaintEntryAdapters::CopyFrom)},
    {"cTSTerrainPaintEntry_SetTextureName", 0xca48d0, 32, 0xc9c3b816, reinterpret_cast<void *>(&cTSTerrainPaintEntryAdapters::SetTextureName)},
    // Folded (shared_vf_ca1430), but in one family only: the product, roof, fence, canh and terrain paint entries all derive
    // from cTSPatternBase and have their sound suffix, a std::string, at +0x94.
    {"cTSTerrainPaintEntry_GetSoundSuffix", 0xca1430, 12, 0x3369cc49, reinterpret_cast<void *>(&cTSTerrainPaintEntryAdapters::GetSoundSuffix)},
};
REGISTER_HOOKS(kHooks);

} // namespace
