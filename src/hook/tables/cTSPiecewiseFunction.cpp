#include "hook/hooks.h"
#include "ts/cTSPiecewiseFunction.h"

namespace {

// Slot 1 (0x148fb0 AddRef) and slot 2 (0x1f0210 Release) are cross-family folded bodies already verified elsewhere.
const HookSpec kHooks[] = {
    {"cTSPiecewiseFunction_Construct", 0x54b890, 32, 0x15b3bdec, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::Construct)},
    {"cTSPiecewiseFunction_Destruct", 0x54b8e0, 32, 0x8fcbe9e0, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::Destruct)},
    {"cTSPiecewiseFunction_CopyConstruct", 0x47e070, 32, 0x09beb4c7, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::CopyConstruct)},
    {"cTSPiecewiseFunction_AddPointSorted", 0x54b990, 32, 0x73e8773d, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::AddPointSorted)},
    {"cTSPiecewiseFunction_Simplify", 0x54be60, 32, 0x8a05e0e3, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::Simplify)},
    {"cTSPiecewiseFunction_RecomputeInvDx", 0x54c2f0, 32, 0x488dad6c, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::RecomputeInvDx)},
    {"cTSPiecewiseFunction_QueryInterface", 0x54c220, 32, 0x7485eed7, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::QueryInterface)},
    {"cTSPiecewiseFunction_Clear", 0x54c260, 23, 0x7af20010, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::Clear)},
    {"cTSPiecewiseFunction_Reset", 0x54c280, 32, 0x35ab79b2, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::Reset)},
    {"cTSPiecewiseFunction_AddPoint", 0x54ba70, 14, 0xb47ac470, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::AddPoint)},
    {"cTSPiecewiseFunction_ParsePoints", 0x54ba80, 32, 0xda333350, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::ParsePoints)},
    {"cTSPiecewiseFunction_GetMonotonicity", 0x54bd40, 32, 0xe7c2b955, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::GetMonotonicity)},
    {"cTSPiecewiseFunction_Evaluate", 0x54bdb0, 32, 0x64c4d3b8, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::Evaluate)},
    {"cTSPiecewiseFunction_GetPointCount", 0x54be50, 10, 0x06810c27, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::GetPointCount)},
    {"cTSPiecewiseFunction_GetPoint", 0x54c1e0, 32, 0x4898e686, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::GetPoint)},
    {"cTSPiecewiseFunction_GetXRange", 0x54bb50, 32, 0x520b9b5a, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::GetXRange)},
    {"cTSPiecewiseFunction_GetYRangeInXInterval", 0x54bba0, 32, 0x7e4e9f50, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::GetYRangeInXInterval)},
    {"cTSPiecewiseFunction_GetYRange", 0x54bcd0, 32, 0x193f5c14, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::GetYRange)},
    {"cTSPiecewiseFunction_DeletingDestructor", 0x47e350, 32, 0xe6624ec0, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::DeletingDestructor)},
    {"cTSPiecewiseFunction_ReleaseNoDelete", 0x54c250, 16, 0x8c2ef28a, reinterpret_cast<void *>(&cTSPiecewiseFunctionAdapters::ReleaseNoDelete)},
};
REGISTER_HOOKS(kHooks);

} // namespace
