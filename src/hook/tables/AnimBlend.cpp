#include "hook/hooks.h"
#include "sg/cBlendFunction2.h"
#include "sg/cBlendInterval.h"

namespace {

using nGZSceneDBAnim::cBlendFunction2;
using nGZSceneDBAnim::cBlendFunction2Adapters;
using nGZSceneDBAnim::cBlendInterval;
using nGZSceneDBAnim::cBlendIntervalAdapters;

// cBlendInterval (lane 261119a, row AN-3e; real C++ inheritance since lane 261123a): the face bodies behind their
// vtordisp thunks (the thunks stay the image's), each through its adapter; the constructor ours by its C name.
const HookSpec kHooks[] = {
    {"cBlendInterval_Construct", 0xa1f9b0, 32, 0x4d89833d, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cBlendInterval_Constructor)},
    {"cBlendInterval_Destruct", 0xa1fa50, 32, 0xf01ebed9, reinterpret_cast<void *>(&cBlendIntervalAdapters::Destruct)},
    {"cBlendInterval_DeletingDestructor", 0xa1fb30, 32, 0x899cbbef, reinterpret_cast<void *>(&cBlendIntervalAdapters::DeletingDestructor)},
    {"cBlendInterval_Create", 0xa1fb70, 32, 0xfe4a8a6f, reinterpret_cast<void *>(&cBlendInterval::Create)},
    {"cBlendInterval_PoolAlloc", 0xa1fa90, 32, 0x720abe2a, reinterpret_cast<void *>(&cBlendInterval::PoolAlloc)},
    {"cBlendInterval_PoolFree", 0xa1fb10, 22, 0x4a786e75, reinterpret_cast<void *>(&cBlendInterval::PoolFree)},
    {"cBlendInterval_QueryInterface", 0xa1fc80, 32, 0xbc73ca0f, reinterpret_cast<void *>(&cBlendIntervalAdapters::QueryInterface)},
    {"cBlendInterval_SetStart", 0xa1fce0, 14, 0x5d5c8dc3, reinterpret_cast<void *>(&cBlendIntervalAdapters::SetStart)},
    {"cBlendInterval_IsConstant", 0xa1fc40, 21, 0x1a933af8, reinterpret_cast<void *>(&cBlendIntervalAdapters::IsConstant)},
    {"cBlendInterval_AnyNegative", 0xa1fc60, 21, 0xfcbd5038, reinterpret_cast<void *>(&cBlendIntervalAdapters::AnyNegative)},
    {"cBlendInterval_Evaluate", 0xa1fed0, 32, 0x62e5120c, reinterpret_cast<void *>(&cBlendIntervalAdapters::Evaluate)},
    {"cBlendInterval_Integral", 0xa1fbc0, 32, 0xf9b23cd6, reinterpret_cast<void *>(&cBlendIntervalAdapters::Integral)},
    {"cBlendInterval_Solve", 0xa1fd00, 32, 0x5c9d8162, reinterpret_cast<void *>(&cBlendIntervalAdapters::Solve)},
    // cBlendFunction2 (lane 261119b, row AN-3e; real C++ inheritance since lane 261123c): likewise, the face bodies
    // behind the image's vtordisp thunks, each through its adapter; the constructor ours by its C name.
    {"cBlendFunction2_Construct", 0xa1e270, 32, 0x1dd0cb85, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cBlendFunction2_Constructor)},
    {"cBlendFunction2_Destruct", 0xa1e320, 32, 0x4a647396, reinterpret_cast<void *>(&cBlendFunction2Adapters::Destruct)},
    {"cBlendFunction2_DeletingDestructor", 0xa1e370, 32, 0x77ea4c70, reinterpret_cast<void *>(&cBlendFunction2Adapters::DeletingDestructor)},
    {"cBlendFunction2_Create", 0xa1e850, 32, 0x65e7844d, reinterpret_cast<void *>(&cBlendFunction2::Create)},
    {"cBlendFunction2_QueryInterface", 0xa1f250, 32, 0x74254be5, reinterpret_cast<void *>(&cBlendFunction2Adapters::QueryInterface)},
    {"cBlendFunction2_PushBack", 0xa1e3a0, 32, 0x684a22eb, reinterpret_cast<void *>(&cBlendFunction2Adapters::PushBack)},
    {"cBlendFunction2_Insert", 0xa1ee50, 32, 0x684a22eb, reinterpret_cast<void *>(&cBlendFunction2Adapters::Insert)},
    {"cBlendFunction2_Erase", 0xa1f3c0, 32, 0x72f999f2, reinterpret_cast<void *>(&cBlendFunction2Adapters::Erase)},
    {"cBlendFunction2_Clear", 0xa1f370, 32, 0x92de5773, reinterpret_cast<void *>(&cBlendFunction2Adapters::Clear)},
    {"cBlendFunction2_SetWord", 0xa1f5c0, 10, 0xc1a0cd77, reinterpret_cast<void *>(&cBlendFunction2Adapters::SetWord)},
    {"cBlendFunction2_Read", 0xa1f060, 32, 0x8f35bc26, reinterpret_cast<void *>(&cBlendFunction2Adapters::Read)},
    {"cBlendFunction2_Write", 0xa1f4a0, 32, 0xc0335a6c, reinterpret_cast<void *>(&cBlendFunction2Adapters::Write)},
    {"cBlendFunction2_FadeIn", 0xa1e450, 32, 0xb2ed9061, reinterpret_cast<void *>(&cBlendFunction2Adapters::FadeIn)},
    {"cBlendFunction2_FadeInEnd", 0xa1e4f0, 32, 0xf9b3e985, reinterpret_cast<void *>(&cBlendFunction2Adapters::FadeInEnd)},
    {"cBlendFunction2_FindMode", 0xa1e520, 32, 0xf09ab4bb, reinterpret_cast<void *>(&cBlendFunction2Adapters::FindMode)},
    {"cBlendFunction2_FadeOut", 0xa1e580, 32, 0x0e256429, reinterpret_cast<void *>(&cBlendFunction2Adapters::FadeOut)},
    {"cBlendFunction2_FadeOutStart", 0xa1e630, 32, 0x92878b06, reinterpret_cast<void *>(&cBlendFunction2Adapters::FadeOutStart)},
    {"cBlendFunction2_Length", 0xa1e710, 32, 0x2f0e514c, reinterpret_cast<void *>(&cBlendFunction2Adapters::Length)},
    {"cBlendFunction2_End", 0xa1e7a0, 32, 0x78c20a55, reinterpret_cast<void *>(&cBlendFunction2Adapters::End)},
    {"cBlendFunction2_LastEnd", 0xa1e800, 32, 0x79adda68, reinterpret_cast<void *>(&cBlendFunction2Adapters::LastEnd)},
    {"cBlendFunction2_IndexAt", 0xa1e8b0, 32, 0x4e9557db, reinterpret_cast<void *>(&cBlendFunction2Adapters::IndexAt)},
    {"cBlendFunction2_IndexOf", 0xa1e920, 32, 0xb9c06b85, reinterpret_cast<void *>(&cBlendFunction2Adapters::IndexOf)},
    {"cBlendFunction2_Mode4Duration", 0xa1f1f0, 32, 0x0278e622, reinterpret_cast<void *>(&cBlendFunction2Adapters::Mode4Duration)},
    {"cBlendFunction2_Mode5Duration", 0xa1f2b0, 32, 0x0278e622, reinterpret_cast<void *>(&cBlendFunction2Adapters::Mode5Duration)},
    {"cBlendFunction2_Mode5Start", 0xa1f310, 32, 0x0278e622, reinterpret_cast<void *>(&cBlendFunction2Adapters::Mode5Start)},
    {"cBlendFunction2_FirstStart", 0xa1f600, 32, 0x18cbb23e, reinterpret_cast<void *>(&cBlendFunction2Adapters::FirstStart)},
    {"cBlendFunction2_Peak", 0xa1f650, 32, 0xe117e7b7, reinterpret_cast<void *>(&cBlendFunction2Adapters::Peak)},
    {"cBlendFunction2_Evaluate", 0xa1f8f0, 32, 0x9c161907, reinterpret_cast<void *>(&cBlendFunction2Adapters::Evaluate)},
    {"cBlendFunction2_Integral", 0xa1eee0, 32, 0x9a0d5a30, reinterpret_cast<void *>(&cBlendFunction2Adapters::Integral)},
    {"cBlendFunction2_Solve", 0xa1f710, 32, 0xd2a06fc3, reinterpret_cast<void *>(&cBlendFunction2Adapters::Solve)},
    {"cBlendFunction2_Build", 0xa1e960, 32, 0xa52b1973, reinterpret_cast<void *>(&cBlendFunction2Adapters::Build)},
};
REGISTER_HOOKS(kHooks);

} // namespace
