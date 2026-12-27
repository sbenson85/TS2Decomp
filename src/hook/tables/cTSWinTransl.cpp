#include "hook/hooks.h"
#include "ui/cTSWinTransl.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinGenTransl_Create", 0x62a328, 32, 0x1d81d560, reinterpret_cast<void *>(&cTSWinGenTransl::Create)},
    {"cTSWinFlatRectTransp_Create", 0x62a53e, 32, 0x6ee2e5b6, reinterpret_cast<void *>(&cTSWinFlatRectTransp::Create)},
    {"ui_image_CoverageOf", 0x742f8d, 32, 0xfcc7fde7, reinterpret_cast<void *>(&ui_image::CoverageOf)},
};
REGISTER_HOOKS(kHooks);

} // namespace
