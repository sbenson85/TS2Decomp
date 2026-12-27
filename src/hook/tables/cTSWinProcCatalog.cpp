#include "hook/hooks.h"
#include "ui/CatalogProducts.h"
#include "ui/RoofTypes.h"
#include "ui/cTSWinProcCatalog.h"
#include "ui/cTSWinProcCatalogThumbnail.h"

#pragma comment(linker, "/include:??0cTSWinProcCatalog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcCatalogThumbnail@@QAE@XZ")

// The grid of the build and buy catalogue and its thumbnails: with their constructors every object carries our tables, and
// what those reach is in effect through them. The game's own code also makes a thumbnail and gives it its product, and
// asks the same questions of the products. Neither class has a COM factory: the panels construct their grid themselves.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcCatalog_ctor", 0x74f829, 32, 0xd55952d7, const_cast<uint8_t *>(&cTSWinProcCatalog_Constructor)},
    {"cTSWinProcCatalogThumbnail_ctor", 0x7ce1f2, 32, 0xe150d21c,
     const_cast<uint8_t *>(&cTSWinProcCatalogThumbnail_Constructor)},
    {"cTSWinProcCatalogThumbnail_SetProduct", 0x7ce733, 32, 0x9cf16e2e,
     reinterpret_cast<void *>(&cTSWinProcCatalogThumbnailAdapters::SetProduct)},
    {"IsForCommunityLots", 0x54b0f0, 32, 0x4c7dda61, reinterpret_cast<void *>(&IsForCommunityLots)},
    {"IsForHomes", 0x54b1a0, 32, 0x4c7dda61, reinterpret_cast<void *>(&IsForHomes)},
    {"CanAfford", 0x54c470, 32, 0x066a5440, reinterpret_cast<void *>(&CanAfford)},
    {"CatalogProducts_CopyProductRef", 0x5dd982, 32, 0xbc2a7541,
     reinterpret_cast<void *>(&CatalogProductsAdapters::CopyProductRef)},
    {"IsApartmentRoofType", 0x7ffdf0, 14, 0xb0d5e2db, reinterpret_cast<void *>(&IsApartmentRoofType)},
};
REGISTER_HOOKS(kHooks);

} // namespace
