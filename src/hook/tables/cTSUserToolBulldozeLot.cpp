#include "hook/hooks.h"
#include "ts/cTSUserToolBulldozeLot.h"

namespace {

const HookSpec kHooks[] = {
    // cTSUserToolBulldozeLot (0xde8fcc, 0x80 bytes)
    // Slots 5 (0x68682e), 10 (0x686678), and 14 (0x6865bc, 4 B) are folded bodies and are NOT hooked.
    {"cTSUserToolBulldozeLot_ctor", 0x68606f, 28, 0x7cf897c5,
     reinterpret_cast<void *>(&cTSUserToolBulldozeLotAdapters::Construct)},
    {"cTSUserToolBulldozeLot_Create", 0x6865c0, 32, 0xb8b6b372,
     reinterpret_cast<void *>(&cTSUserToolBulldozeLot::Create)},
    {"cTSUserToolBulldozeLot_dtor", 0x68608b, 11, 0x2028cbec,
     reinterpret_cast<void *>(&cTSUserToolBulldozeLotAdapters::Destruct)},
    {"cTSUserToolBulldozeLot_vf16", 0x686096, 32, 0x602c5699,
     reinterpret_cast<void *>(&cTSUserToolBulldozeLotAdapters::DeletingDestructor)},
    {"cTSUserToolBulldozeLot_vf15", 0x6865f5, 6, 0x59c245b4,
     reinterpret_cast<void *>(&cTSUserToolBulldozeLotAdapters::UnidentifiedSlot15)},
    {"cTSUserToolBulldozeLot_vf17", 0x686723, 32, 0xfd406619,
     reinterpret_cast<void *>(&cTSUserToolBulldozeLotAdapters::OnMouseEventInternal)},

    // Helpers
    {"cTSUserToolBulldozeLot_ConfirmAndBulldozeLot", 0x6860b8, 32, 0x652aca67,
     reinterpret_cast<void *>(&cTSUserToolBulldozeLot::ConfirmAndBulldozeLot)},
    {"cTSUserToolBulldozeLot_GetLotHighlightStyle", 0x6865fb, 32, 0xbfaa1d90,
     reinterpret_cast<void *>(&cTSUserToolBulldozeLot::GetLotHighlightStyle)},
};
REGISTER_HOOKS(kHooks);

} // namespace
