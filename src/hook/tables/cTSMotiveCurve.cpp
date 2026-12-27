#include "hook/hooks.h"
#include "ts/cTSMotiveCurve.h"

namespace {

// Adjustor thunks (0x47ead1, 0x47e370, 0x47eb15, 0x47e464, 0x47eb10), <5 B 0x47e380, and cross-family folded bodies
// (0x148fb0, 0x1489e0, 0x147a30) are not hooked; they are emitted by the compiler in our vtables and verified there.
const HookSpec kHooks[] = {
    {"cTSMotiveCurve_QueryInterface", 0x47eaa0, 32, 0x6e0aa0eb, reinterpret_cast<void *>(&cTSMotiveCurveAdapters::QueryInterface)},
    {"cTSMotiveCurve_Evaluate", 0x47e450, 20, 0x3cf5e3b6, reinterpret_cast<void *>(&cTSMotiveCurveAdapters::Evaluate)},
    {"cTSMotiveCurve_DeletingDestructor", 0x47e2f0, 32, 0x0285d918, reinterpret_cast<void *>(&cTSMotiveCurveAdapters::DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
