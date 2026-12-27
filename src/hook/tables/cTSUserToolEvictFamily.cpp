#include "hook/hooks.h"
#include "ts/cTSUserToolEvictFamily.h"

namespace {

const HookSpec kHooks[] = {
    // cTSUserToolEvictFamily (0xde9154, 0x8c bytes)
    // Slot 14 (0x6865bc, 4 B) is a folded body shared with cTSUserToolBulldozeLot and is NOT hooked.
    {"cTSUserToolEvictFamily_ctor", 0x689fda, 32, 0x72e489be,
     reinterpret_cast<void *>(&cTSUserToolEvictFamilyAdapters::Construct)},
    {"cTSUserToolEvictFamily_Create", 0x68a803, 32, 0x1654e033,
     reinterpret_cast<void *>(&cTSUserToolEvictFamily::Create)},
    {"cTSUserToolEvictFamily_dtor", 0x68a020, 32, 0x73084306,
     reinterpret_cast<void *>(&cTSUserToolEvictFamilyAdapters::Destruct)},
    {"cTSUserToolEvictFamily_vf16", 0x68a08b, 32, 0xbabc9941,
     reinterpret_cast<void *>(&cTSUserToolEvictFamilyAdapters::DeletingDestructor)},
    {"cTSUserToolEvictFamily_vf4", 0x68a971, 32, 0x186a083e,
     reinterpret_cast<void *>(&cTSUserToolEvictFamilyAdapters::Init)},
    {"cTSUserToolEvictFamily_vf5", 0x68abbc, 32, 0xa14cd59a,
     reinterpret_cast<void *>(&cTSUserToolEvictFamilyAdapters::Shutdown)},
    {"cTSUserToolEvictFamily_vf10", 0x68a9f1, 32, 0xa9956c96,
     reinterpret_cast<void *>(&cTSUserToolEvictFamilyAdapters::UnidentifiedSlot10)},
    {"cTSUserToolEvictFamily_vf15", 0x68a838, 6, 0xa9045f8a,
     reinterpret_cast<void *>(&cTSUserToolEvictFamilyAdapters::UnidentifiedSlot15)},
    {"cTSUserToolEvictFamily_vf17", 0x68aab1, 32, 0xcd3369c9,
     reinterpret_cast<void *>(&cTSUserToolEvictFamilyAdapters::OnMouseEventInternal)},

    // Helpers
    {"cTSUserToolEvictFamily_ConfirmAndEvictFamily", 0x68a0ad, 32, 0x68c8e20c,
     reinterpret_cast<void *>(&cTSUserToolEvictFamilyAdapters::ConfirmAndEvictFamily)},
    {"cTSUserToolEvictFamily_GetLotHighlightStyle", 0x68a83e, 32, 0x7cc19a79,
     reinterpret_cast<void *>(&cTSUserToolEvictFamilyAdapters::GetLotHighlightStyle)},
};
REGISTER_HOOKS(kHooks);

} // namespace
