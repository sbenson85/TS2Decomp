#include "hook/hooks.h"
#include "ui/CustomContentService.h"
#include "ui/cITSWinProcProductDescriptionPopup.h"
#include "ui/cTSWinProcMaterialCatalog.h"

#pragma comment(linker, "/include:??0cTSWinProcMaterialCatalog@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcProductDescriptionPopup@@QAE@I@Z")

// The grid of an object's materials and the catalogue's description callout: with their constructors every object carries
// our tables, and the grid makes our thumbnails. The game's own code also calls the helper.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcMaterialCatalog_ctor", 0x7c2132, 32, 0x08018244,
     const_cast<uint8_t *>(&cTSWinProcMaterialCatalog_Constructor)},
    {"cTSWinProcProductDescriptionPopup_ctor", 0x78144e, 32, 0xd8865932,
     const_cast<uint8_t *>(&cTSWinProcProductDescriptionPopup_Constructor)},
    {"AcquireCustomContentSupport", 0x74f804, 32, 0x12b7442f, reinterpret_cast<void *>(&AcquireCustomContentSupport)},
};
REGISTER_HOOKS(kHooks);

} // namespace
