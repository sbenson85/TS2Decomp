#include "hook/hooks.h"
#include "world/CurvePoints.h"

namespace {

const HookSpec kHooks[] = {
    {"GetCurvePoints", 0xc0a727, 32, 0x2ff286cc, reinterpret_cast<void *>(&CurvePointsAdapters::GetCurvePoints)},
};
REGISTER_HOOKS(kHooks);

} // namespace
