// nTSUICAS::cTSUICASComponentArchetypes, ...Modifiers and ...Overlays (src/ui/cTSUICASComponentArchetypes.h and so on) and
// what they share (src/ui/CASPanelParts.h). The panels are reached through their factories alone; their QueryInterfaces are
// in tables/TSUICAS.cpp. The two helpers have callers in panels that are still the game's.
#include "hook/hooks.h"
#include "ui/CASPanelParts.h"
#include "ui/cTSUICASComponentArchetypes.h"
#include "ui/cTSUICASComponentModifiers.h"
#include "ui/cTSUICASComponentOverlays.h"

using namespace nTSUICAS;

namespace {

const HookSpec kHooks[] = {
    {"nTSUICAS_cTSUICASComponentArchetypes_Create", 0x5f561b, 32, 0x988f8a45,
     reinterpret_cast<void *>(&cTSUICASComponentArchetypes::Create)},
    {"nTSUICAS_cTSUICASComponentModifiers_Create", 0x5f857f, 32, 0x08cb375e,
     reinterpret_cast<void *>(&cTSUICASComponentModifiers::Create)},
    {"nTSUICAS_cTSUICASComponentOverlays_Create", 0x5fa752, 32, 0x4587eae1,
     reinterpret_cast<void *>(&cTSUICASComponentOverlays::Create)},
    {"nTSUICAS_LoadImageByKey", 0x75888d, 32, 0x1c02dfaf, reinterpret_cast<void *>(&CASPanelPartsAdapters::LoadImageByKey)},
    {"nTSUICAS_KeysDiffer", 0x5f97a7, 32, 0xb3d37021, reinterpret_cast<void *>(&CASPanelPartsAdapters::KeysDiffer)},
};
REGISTER_HOOKS(kHooks);

} // namespace
