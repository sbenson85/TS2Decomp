#include "hook/hooks.h"
#include "ts/cTSMotiveCurveSet.h"

namespace {

// Slot 1 (0x146a40 AddRef) is a cross-family folded body already verified elsewhere.
// Internal std::vector<cTSMotiveCurve> helpers (0x47eb80, 0x47e260, 0x47dd60, 0x47df80) are in_effect: "callers".
const HookSpec kHooks[] = {
    {"cTSMotiveCurveSet_ConstructWithCount", 0x47e000, 32, 0x7e9b9c1b, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::ConstructWithCount)},
    {"cTSMotiveCurveSet_Destruct", 0x47e2e0, 14, 0x6cd44cfd, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::Destruct)},
    {"cTSMotiveCurveSet_Create", 0x47e390, 32, 0x01f325fe, reinterpret_cast<void *>(&cTSMotiveCurveSet::Create)},
    {"cTSMotiveCurveSet_QueryInterface", 0x47eae0, 32, 0xc16ebdb5, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::QueryInterface)},
    {"cTSMotiveCurveSet_Release", 0x47eb20, 21, 0x0bd1af7b, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::Release)},
    {"cTSMotiveCurveSet_DumpToFile", 0x47e8a0, 32, 0x8bfcb3ce, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::DumpToFile)},
    {"cTSMotiveCurveSet_LoadFromStringTable", 0x47e490, 32, 0xb2ff012b, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::LoadFromStringTable)},
    {"cTSMotiveCurveSet_LoadFromObject", 0x47e710, 32, 0x573dc9d4, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::LoadFromObject)},
    {"cTSMotiveCurveSet_LoadForAgeCategory", 0x47e740, 32, 0x672109a8, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::LoadForAgeCategory)},
    {"cTSMotiveCurveSet_LoadFromGlobalStringTable", 0x47e470, 22, 0xe0ddc0d2, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::LoadFromGlobalStringTable)},
    {"cTSMotiveCurveSet_GetCurveCount", 0x47e430, 24, 0x5f22fe77, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::GetCurveCount)},
    {"cTSMotiveCurveSet_GetCurve", 0x47e3e0, 32, 0x3c0fd45d, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::GetCurve)},
    {"cTSMotiveCurveSet_DeletingDestructor", 0x47e320, 32, 0x800ba379, reinterpret_cast<void *>(&cTSMotiveCurveSetAdapters::DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
