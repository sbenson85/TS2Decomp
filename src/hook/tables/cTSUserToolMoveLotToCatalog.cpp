#include "hook/hooks.h"
#include "ts/cTSUserToolMoveLotToCatalog.h"

namespace {

const HookSpec kHooks[] = {
    // cTSUserToolMoveLotToCatalog (0xde920c, 0x84 bytes)
    // Slots 5 (0x68682e), 10 (0x686678), and 14 (0x6865bc, 4 B) are folded bodies shared with
    // cTSUserToolBulldozeLot and are NOT hooked.
    {"cTSUserToolMoveLotToCatalog_ctor", 0x68ac0d, 32, 0xaa48ef78,
     reinterpret_cast<void *>(&cTSUserToolMoveLotToCatalogAdapters::Construct)},
    {"cTSUserToolMoveLotToCatalog_Create", 0x68aca7, 32, 0xfb2d3788,
     reinterpret_cast<void *>(&cTSUserToolMoveLotToCatalog::Create)},
    {"cTSUserToolMoveLotToCatalog_dtor", 0x68ac46, 32, 0xca27a9e2,
     reinterpret_cast<void *>(&cTSUserToolMoveLotToCatalogAdapters::Destruct)},
    {"cTSUserToolMoveLotToCatalog_vf16", 0x68ac85, 32, 0x2df3af9c,
     reinterpret_cast<void *>(&cTSUserToolMoveLotToCatalogAdapters::DeletingDestructor)},
    {"cTSUserToolMoveLotToCatalog_vf4", 0x68add1, 32, 0x3f27153a,
     reinterpret_cast<void *>(&cTSUserToolMoveLotToCatalogAdapters::Init)},
    {"cTSUserToolMoveLotToCatalog_vf15", 0x68acdc, 6, 0xd368a922,
     reinterpret_cast<void *>(&cTSUserToolMoveLotToCatalogAdapters::UnidentifiedSlot15)},
    {"cTSUserToolMoveLotToCatalog_vf17", 0x68ae38, 32, 0x6b90fea4,
     reinterpret_cast<void *>(&cTSUserToolMoveLotToCatalogAdapters::OnMouseEventInternal)},

    // Helpers
    {"cTSUserToolMoveLotToCatalog_GetLotHighlightStyle", 0x68ace2, 32, 0xa6c9804a,
     reinterpret_cast<void *>(&cTSUserToolMoveLotToCatalog::GetLotHighlightStyle)},
    {"cTSUserToolMoveLotToCatalog_ConfirmAndMoveLotToCatalog", 0x68af29, 32, 0x4ca44d55,
     reinterpret_cast<void *>(&cTSUserToolMoveLotToCatalogAdapters::ConfirmAndMoveLotToCatalog)},
};
REGISTER_HOOKS(kHooks);

} // namespace
