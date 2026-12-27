// nTSUICAS::cTSUICASComponentPetGenetics, ...PetCoatColors, ...PetBin and ...BabyMaker (src/ui/cTSUICASComponentPetGenetics.h
// and so on) and what they share (src/ui/CASPetPanelParts.h). The panels are reached through their factories alone; their
// QueryInterfaces are in tables/TSUICAS.cpp. The two helpers and SavePetBreed have callers in panels that are still the game's.
#include "hook/hooks.h"
#include "ui/CASPetPanelParts.h"
#include "ui/PetBinOutfits.h"
#include "ui/cTSUICASComponentBabyMaker.h"
#include "ui/cTSUICASComponentPetBin.h"
#include "ui/cTSUICASComponentPetCoatColors.h"
#include "ui/cTSUICASComponentPetGenetics.h"

using namespace nTSUICAS;

namespace {

const HookSpec kHooks[] = {
    {"nTSUICAS_cTSUICASComponentBabyMaker_Create", 0x5f2c59, 32, 0x93c700f4,
     reinterpret_cast<void *>(&cTSUICASComponentBabyMaker::Create)},
    {"nTSUICAS_cTSUICASComponentPetGenetics_Create", 0x5ffc27, 32, 0x4ac8244c,
     reinterpret_cast<void *>(&cTSUICASComponentPetGenetics::Create)},
    {"nTSUICAS_cTSUICASComponentPetCoatColors_Create", 0x60219e, 32, 0x6a145d8a,
     reinterpret_cast<void *>(&cTSUICASComponentPetCoatColors::Create)},
    {"nTSUICAS_cTSUICASComponentPetBin_Create", 0x604718, 32, 0xb57f9f75,
     reinterpret_cast<void *>(&cTSUICASComponentPetBin::Create)},
    {"nTSUICAS_AddPanel", 0x7569dd, 32, 0x64134251, reinterpret_cast<void *>(&CASPetPanelPartsAdapters::AddPanel)},
    {"nTSUICAS_SetSliderHandler", 0x755d7f, 32, 0xcad6401a,
     reinterpret_cast<void *>(&CASPetPanelPartsAdapters::SetSliderHandler)},
    {"pet_bin_SavePetBreed", 0xb5fb10, 32, 0xba7a9d11, reinterpret_cast<void *>(&pet_bin::SavePetBreed)},
};
REGISTER_HOOKS(kHooks);

} // namespace
