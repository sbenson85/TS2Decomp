#include "hook/hooks.h"
#include "sg/RoofImposterMesh.h"

namespace {

const HookSpec kHooks[] = {
    {"FUN_a03fc400", 0x3fc400, 32, 0x8fa87d92, nTSSG::ImposterRoof::DrawGable},
    {"FUN_a03fc930", 0x3fc930, 32, 0x6e163681, nTSSG::ImposterRoof::DrawHalfGable},
    {"FUN_a03fe400", 0x3fe400, 32, 0x877cbfbd, nTSSG::ImposterRoof::DrawHipped},
    {"FUN_a03ff530", 0x3ff530, 32, 0xa22d7703, nTSSG::ImposterRoof::DrawMansard},
    {"nTSSG_ImposterRoof_DrawFlatBox", 0x3feac0, 32, 0xe7306516, nTSSG::ImposterRoof::DrawFlatBox},
    {"nTSSG_ImposterRoof_DrawFlat", 0x3fc8b0, 32, 0x4f51043a, nTSSG::ImposterRoof::DrawFlat},
    {"nTSSG_ImposterRoof_DrawConical", 0x3f8bd0, 32, 0xec98c572, nTSSG::ImposterRoof::DrawConical},
    {"nTSSG_ImposterRoof_DrawDome", 0x3fdfe0, 32, 0x92a257cf, nTSSG::ImposterRoof::DrawDome},
    {"nTSSG_ImposterRoof_DrawOctogonal", 0x3ff980, 32, 0x624514e1, nTSSG::ImposterRoof::DrawOctogonal},
    {"nTSSG_ImposterRoof_DrawHalfHipped", 0x3fcda0, 32, 0xabc16d6e, nTSSG::ImposterRoof::DrawHalfHipped},
    {"nTSSG_ImposterRoof_DrawDiagonalHalfGable", 0x3f94a0, 32, 0xbab154b3, nTSSG::ImposterRoof::DrawDiagonalHalfGable},
    {"nTSSG_ImposterRoof_DrawDiagonalGable", 0x3f8f50, 32, 0xbab154b3, nTSSG::ImposterRoof::DrawDiagonalGable},
    {"nTSSG_ImposterRoof_DrawDiagonalHipped", 0x3faa20, 32, 0x25fd715f, nTSSG::ImposterRoof::DrawDiagonalHipped},
    {"nTSSG_ImposterRoof_DrawDiagonalHalfHipped", 0x3f98e0, 32, 0x16cfce29, nTSSG::ImposterRoof::DrawDiagonalHalfHipped},
    {"nTSSG_ImposterRoof_DrawPagodaHipped", 0x400880, 32, 0xce3a8811, nTSSG::ImposterRoof::DrawPagodaHipped},
    {"nTSSG_ImposterRoof_DrawPagodaGable", 0x3ffe20, 32, 0xb128a2c2, nTSSG::ImposterRoof::DrawPagodaGable},
    {"nTSSG_ImposterRoof_DrawPagodaHalfGable", 0x400350, 32, 0x4aad26b3, nTSSG::ImposterRoof::DrawPagodaHalfGable},
    {"nTSSG_ImposterRoof_DrawDiagPagodaHipped", 0x3fbeb0, 32, 0x1803488c, nTSSG::ImposterRoof::DrawDiagPagodaHipped},
    {"nTSSG_ImposterRoof_DrawDiagPagodaGable", 0x3fb1b0, 32, 0x6a75ce65, nTSSG::ImposterRoof::DrawDiagPagodaGable},
    {"nTSSG_ImposterRoof_DrawDiagPagodaHalfGable", 0x3fb7f0, 32, 0x33eb9567, nTSSG::ImposterRoof::DrawDiagPagodaHalfGable},
};
REGISTER_HOOKS(kHooks);

} // namespace
