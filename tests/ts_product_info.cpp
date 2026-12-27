// Differential tests for cTSProductInfo (src/ts/cTSProductInfo.*): the two getters take nothing and read nothing.
#include "difftest.h"
#include "ts/cTSProductInfo.h"

DIFF_TEST(cTSProductInfo_RunningProduct, 0xb39350)
{
    const uint32_t theirs = ctx.Original<uint32_t(__cdecl *)()>(0xb39350)();
    const uint32_t ours = cTSProductInfo::RunningProduct();
    ++ctx.cases;
    if (theirs != ours) ctx.Fail("%u, original %u", ours, theirs);
}

DIFF_TEST(cTSProductInfo_RunningProductMask, 0xb39360)
{
    const uint32_t theirs = ctx.Original<uint32_t(__cdecl *)()>(0xb39360)();
    const uint32_t ours = cTSProductInfo::RunningProductMask();
    ++ctx.cases;
    if (theirs != ours) ctx.Fail("%x, original %x", ours, theirs);
}
