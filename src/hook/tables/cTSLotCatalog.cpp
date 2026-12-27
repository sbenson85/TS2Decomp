#include "hook/hooks.h"
#include "ts/cTSLotCatalog.h"

// cTSLotCatalogEntry. Its other slots, SetSortRank (0x229fb0) among them, are bodies the linker folded with unrelated
// classes (not hooked). Entries are built only in AddEntry (0x4c46b0), ours now, with our vtables; these rows keep the
// game's own slot bodies ours as well.
namespace {

using A = cTSLotCatalogEntryAdapters;

const HookSpec kHooks[] = {
    {"cTSLotCatalogEntry_vf3", 0x4c1190, 32, 0xb2a6b32c, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSLotCatalogEntry_QueryInterface", 0x4c66f0, 32, 0x0ac59bbf, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSLotCatalogEntry_GetName", 0x4c3d20, 8, 0xf82282d5, reinterpret_cast<void *>(&A::GetName)},
};
REGISTER_HOOKS(kHooks);

} // namespace

namespace {

// The catalogue's factory, slots and methods.
const HookSpec kCatalogHooks[] = {
    {"cTSLotCatalog_Create", 0x4c3680, 32, 0x71917e25,
     reinterpret_cast<void *>(&cTSLotCatalog::Create)},
    {"cTSLotCatalog_DeletingDestructor", 0x4c1150, 32, 0xf4376e21,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::DeletingDestructor)},
    {"cTSLotCatalog_QueryInterface", 0x4c66a0, 32, 0xd237bca3,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::QueryInterface)},
    {"cTSLotCatalog_GetClassID", 0x4c3720, 6, 0x910ae098,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::GetClassID)},
    {"cTSLotCatalog_Init", 0x4c4520, 32, 0x086cefc1,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::Init)},
    {"cTSLotCatalog_Shutdown", 0x4c7e60, 23, 0x644bdc3c,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::Shutdown)},
    {"cTSLotCatalog_GetLotCount", 0x4c3cd0, 31, 0x01ef24af,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::GetLotCount)},
    {"cTSLotCatalog_GetLot", 0x4c3cf0, 32, 0xdbeacaee,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::GetLot)},
    {"cTSLotCatalog_RemoveEntry", 0x4c71d0, 27, 0x678d923b,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::RemoveEntry)},
    {"cTSLotCatalog_GetFreePackageName", 0x4c3d30, 19, 0x47f3dd17,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::GetFreePackageName)},
    {"cTSLotCatalog_GetCharacterName", 0x4c3c60, 32, 0x2149e8bb,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::GetCharacterName)},
    {"cTSLotCatalog_CopyLotToPackage", 0x4c31e0, 32, 0x5acab927,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::CopyLotToPackage)},
    {"cTSLotCatalog_CopyFamilyToPackage", 0x4c2c40, 32, 0xbdd5a0bc,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::CopyFamilyToPackage)},
    {"cTSLotCatalog_ImportLotPackages", 0x4c2c30, 15, 0x2721958a,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::ImportLotPackages)},
    {"cTSLotCatalog_PlaceLot", 0x4c7a60, 32, 0x7e4a5d77,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::PlaceLot)},
    {"cTSLotCatalog_CopyPackageToLot", 0x4c4020, 32, 0x1e6e45ab,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::CopyPackageToLot)},
    {"cTSLotCatalog_AddNeighborhoodLot", 0x4c1240, 32, 0x5aa38fde,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::AddNeighborhoodLot)},
    {"cTSLotCatalog_WriteLotPackage", 0x4c20e0, 32, 0x3dda4225,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::WriteLotPackage)},
    {"cTSLotCatalog_HasLot", 0x4c45e0, 32, 0x074d51fc,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::HasLot)},
    {"cTSLotCatalog_SortLists", 0x4c7e80, 32, 0x076a1b2b,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::SortLists)},
    {"cTSLotCatalog_RemoveLot", 0x4c71f0, 32, 0xfeec48cb,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::RemoveLot)},
    {"cTSLotCatalog_FindFreePackageName", 0x4c3d50, 32, 0x9215e9cc,
     reinterpret_cast<void *>(&cTSLotCatalog::FindFreePackageName)},
    {"cTSLotCatalog_PostCatalogMessage", 0x4c6600, 32, 0x6e8083a8,
     reinterpret_cast<void *>(&cTSLotCatalog::PostCatalogMessage)},
    {"cTSLotCatalog_AddEntry", 0x4c46b0, 32, 0x6b735010,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::AddEntry)},
    {"cTSLotCatalog_AddLotPackage", 0x4c4cd0, 32, 0x62c46559,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::AddLotPackage)},
    {"cTSLotCatalog_DeleteLotData", 0x4c73b0, 32, 0xbc4d15fa,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::DeleteLotData)},
    {"cTSLotCatalog_ScanLotPackages", 0x4c6750, 32, 0x2aac20cf,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::ScanLotPackages)},
    {"cTSLotCatalog_ImportLotFamily", 0x4c4ed0, 32, 0xfc556ac5,
     reinterpret_cast<void *>(&cTSLotCatalogAdapters::ImportLotFamily)},
    {"cTSLotResourceFilter_IsKeyIncluded", 0x4c4660, 32, 0x699bdc1b,
     reinterpret_cast<void *>(&cTSLotResourceFilterAdapters::IsKeyIncluded)},
};
REGISTER_HOOKS(kCatalogHooks);

} // namespace
