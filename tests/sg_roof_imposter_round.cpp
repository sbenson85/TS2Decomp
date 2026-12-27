// The lot imposter's round roof shells (scenegraph row LT2a2d, src/sg/RoofImposterMeshRound.cpp): the free __cdecl
// writers 0x3f8bd0 conical, 0x3fdfe0 dome and 0x3ff980 octagonal, called directly on the fixture's roof object and a
// mesh builder face, the original against ours (tests/sg_roof_imposter_fx.h: the fakes, the draws and RunWriter).
#include "sg_roof_imposter_fx.h"

// The round shells call the CRT's cos / sin / sqrt (the original its own static copy, ours the toolchain's); the logs
// compare their results bit for bit, so a last-bit difference between the two copies would show here.
DIFF_TEST(ImposterRoof_DrawConical, 0x3f8bd0)
{
    static const sgroof::WriterCase kCase = {"imposter conical", 0x3f8bd0, &nTSSG::ImposterRoof::DrawConical, sgroof::kConical, 900};
    sgroof::RunWriter(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawDome, 0x3fdfe0)
{
    static const sgroof::WriterCase kCase = {"imposter dome", 0x3fdfe0, &nTSSG::ImposterRoof::DrawDome, sgroof::kDome, 5000};
    sgroof::RunWriter(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawOctogonal, 0x3ff980)
{
    static const sgroof::WriterCase kCase = {"imposter octagonal", 0x3ff980, &nTSSG::ImposterRoof::DrawOctogonal, sgroof::kOctogonal, 200};
    sgroof::RunWriter(ctx, kCase);
}
