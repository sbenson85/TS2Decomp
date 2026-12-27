#include "hook/hooks.h"
#include "ui/CASPartFilters.h"
#include "ui/UIWinProcs.h"
#include "ui/cTSUICASComponentAccessories.h"
#include "ui/cTSUICASComponentArchetypes.h"
#include "ui/cTSUICASComponentBabyMaker.h"
#include "ui/cTSUICASComponentBodyOptions.h"
#include "ui/cTSUICASComponentClothing.h"
#include "ui/cTSUICASComponentGenetics.h"
#include "ui/cTSUICASComponentHair.h"
#include "ui/cTSUICASComponentModifiers.h"
#include "ui/cTSUICASComponentOverlays.h"
#include "ui/cTSUICASComponentPersonality.h"
#include "ui/cTSUICASComponentPetBin.h"
#include "ui/cTSUICASComponentPetCoatColors.h"
#include "ui/cTSUICASComponentPetCoatLayers.h"
#include "ui/cTSUICASComponentPetGenetics.h"
#include "ui/cTSUICASComponentSimBin.h"
#include "ui/cTSUICASComponentSkinTone.h"

namespace {

const HookSpec kHooks[] = {
    {"nTSUICAS_cTSUICASComponentPetCoatLayerEntry_QueryInterface", 0x602f64, 32, 0xf104e168,
     reinterpret_cast<void *>(&nTSUICAS::PetCoatLayersAdapters::QueryEntry)},
    {"nTSUICAS_cTSUICASComponentPetCoatLayerThumbnail_QueryInterface", 0x602f92, 32, 0xcc17aaa6,
     reinterpret_cast<void *>(&nTSUICAS::PetCoatLayersAdapters::QueryThumbnail)},
    {"nTSUICAS_cTSFragmentFilterBase_QueryInterface", 0x759042, 32, 0x41638cb0,
     reinterpret_cast<void *>(&nTSUICAS::CASPartFilterAdapters::QueryBaseInterface)},

    // Component chain (QueryInterface, ret 8). The base links, 0x755d3c and 0x75907f, are in
    // tables/cTSUICASComponent.cpp.
    {"nTSUICAS_cTSUICASComponentSimBin_QueryInterface", 0x5f1f44, 32, 0x4847596c,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentSimBinAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentBabyMaker_QueryInterface", 0x5f3570, 32, 0x2ed654ed,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentBabyMakerAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentArchetypes_QueryInterface", 0x5f67bc, 32, 0xa852e3d2,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentArchetypesAdapters::QueryInterface)},
    {"nTSUICAS_cTSHairFilter_QueryInterface", 0x5fe25b, 32, 0xef90a875,
     reinterpret_cast<void *>(&nTSUICAS::CASPartFilterAdapters::QueryHairInterface)},
    {"nTSUICAS_cTSUICASComponentModifiers_QueryInterface", 0x5f8da6, 32, 0xa4c51e5a,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentModifiersAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentOverlays_QueryInterface", 0x5fb48e, 32, 0xe9fa5fd4,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentOverlaysAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentBin_QueryInterface", 0x5fcc7a, 32, 0x4c8442fe,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentBinAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentSkinTone_QueryInterface", 0x5ff548, 32, 0x2ecc5547,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentSkinToneAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentPetCoatColors_QueryInterface", 0x602f00, 32, 0x5af14147,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentPetCoatColorsAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentPetBin_QueryInterface", 0x6051a0, 32, 0x84a7fe02,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentPetBinAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentBodyOptions_QueryInterface", 0x60610f, 32, 0x7b5958cf,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentBodyOptionsAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentClothing_QueryInterface", 0x5ecf40, 32, 0x313e3823,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentClothingAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentPersonality_QueryInterface", 0x5ee467, 32, 0x5406a951,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentPersonalityAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentGenetics_QueryInterface", 0x5efa4c, 32, 0x0e3b794b,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentGeneticsAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentAccessories_QueryInterface", 0x5f1471, 32, 0xadeb6fd8,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentAccessoriesAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentHair_QueryInterface", 0x5fe291, 32, 0x336c868c,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentHairAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponentPetGenetics_QueryInterface", 0x600f33, 32, 0x20baddec,
     reinterpret_cast<void *>(&nTSUICAS::cTSUICASComponentPetGeneticsAdapters::QueryInterface)},
};
REGISTER_HOOKS(kHooks);

} // namespace
