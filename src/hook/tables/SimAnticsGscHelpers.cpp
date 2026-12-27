#include "hook/hooks.h"
#include "simantics/PrimGenericSimCallHelpers.h"

namespace {

const HookSpec kHooks[] = {
    {"GscCheckStackObject", 0x54b2d0, 32, 0x68fc8045, reinterpret_cast<void *>(&gschelpers::GscHelperAdapters::CheckStackObject)},
    {"GscConstructRectList", 0x57c6d0, 32, 0xdee01577, reinterpret_cast<void *>(&gschelpers::GscHelperAdapters::ConstructRectList)},
    {"GscDestructRectList", 0x1d20f0, 32, 0x4ff9eaf1, reinterpret_cast<void *>(&gschelpers::GscHelperAdapters::DestructRectList)},
    {"GscCheckAttribute", 0x57ee10, 32, 0xc6d8618b, reinterpret_cast<void *>(&gschelpers::GscHelperAdapters::CheckAttribute)},
};
REGISTER_HOOKS(kHooks);

} // namespace
