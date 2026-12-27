#include "hook/hooks.h"
#include "ts/cTSUserToolPlaceLotBase.h"

namespace {

const HookSpec kHooks[] = {
    // PlaceLotPreview subobject (0x30 bytes)
    {"PlaceLotPreview_ctor", 0x7aa18f, 32, 0x2f5dffd3,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::PreviewConstruct)},
    {"PlaceLotPreview_dtor", 0x7aa27e, 32, 0xf0b0f2ea,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::PreviewDestruct)},

    // cTSUserToolPlaceLotBase (0xdfeca8, 0xe8 bytes)
    {"cTSUserToolPlaceLotBase_ctor", 0x7aa103, 32, 0x8f41ee0b,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::Construct)},
    {"cTSUserToolPlaceLotBase_dtor", 0x7aa1dd, 32, 0x24c9dd7e,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::Destruct)},
    {"cTSUserToolPlaceLotBase_vf4", 0x7ab479, 32, 0x43d3250b,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::Init)},
    {"cTSUserToolPlaceLotBase_vf5", 0x7ac8a2, 32, 0xe324943d,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::Shutdown)},
    {"cTSUserToolPlaceLotBase_vf14", 0x7aaeb5, 7, 0x7f6d96d5,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::UnidentifiedSlot14)},
    {"cTSUserToolPlaceLotBase_vf16", 0x7aa2cd, 32, 0x0a3452a6,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::DeletingDestructor)},
    {"cTSUserToolPlaceLotBase_vf38", 0x7ab070, 32, 0x7d93a6e7,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::AlignLotEdges)},
    {"cTSUserToolPlaceLotBase_vf39", 0x7ab440, 32, 0x5bee3482,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::CollectEdgeOccupants)},
    {"cTSUserToolPlaceLotBase_vf40", 0x7abcb8, 32, 0x269e4fa9,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::MergeOccupants)},
    {"cTSUserToolPlaceLotBase_vf41", 0x7aacbe, 32, 0xb03c18d5,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::FindCompatibleEdgeHeight)},
    {"cTSUserToolPlaceLotBase_vf42", 0x7ab309, 32, 0xb85993f9,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::SetOccupantRectHeights)},
    {"cTSUserToolPlaceLotBase_vf43", 0x7aa5d7, 32, 0x1f9b9376,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::AddUniqueOccupant)},

    // Static / private helpers
    {"cTSUserToolPlaceLotBase_LoadLotPlopTunables", 0x7ac206, 32, 0xf9775bb1,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBase::LoadLotPlopTunables)},
    {"cTSUserToolPlaceLotBase_PostNeighborhoodMessage", 0x79a97c, 32, 0x8434e262,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::PostNeighborhoodMessage)},
    {"cTSUserToolPlaceLotBase_ComputeEdgeRect", 0x7ab38c, 32, 0x88846fd3,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBase::ComputeEdgeRect)},
    {"cTSUserToolPlaceLotBase_ClearPreviewScene", 0x7ac554, 32, 0x5d1c7e3c,
     reinterpret_cast<void *>(&cTSUserToolPlaceLotBaseAdapters::ClearPreviewScene)},
};
REGISTER_HOOKS(kHooks);

} // namespace
