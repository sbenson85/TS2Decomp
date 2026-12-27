// Hooks for cTSUIPaintingService and the ui_image helpers (src/ui/cTSUIPaintingService.size.cpp), lanes KS / 261219r.
// The creator 0x6c1e61 (the cTSUICOMDirector's factory for the service) is the only caller of the constructor 0x6c0f3d,
// and the vtables are stored only by that constructor and the destructor 0x6c0ff9: with this hook every service carries
// our vtables, and every slot, the constructor and the destructors are in effect through callers (trapped by
// tools/callers.py --write-traps). The five ui_image hooks replace 0x743877, 0x741d03, 0x7444d5, 0x74437e and 0x743fad.
#include "hook/hooks.h"
#include "ui/cTSUIPaintingService.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUIPaintingService_Create", 0x6c1e61, 32, 0xbea92ad5, reinterpret_cast<void *>(&cTSUIPaintingService::Create)},
    {"ui_image_LoadUIImageResource", 0x743877, 32, 0x85f1757a, reinterpret_cast<void *>(&ui_image::LoadUIImageResource)},
    {"ui_image_ApplyAlphaMask", 0x741d03, 32, 0x832ef6c0, reinterpret_cast<void *>(&ui_image::ApplyAlphaMask)},
    {"ui_image_ScaleBuffer", 0x7444d5, 32, 0x3e65eb2c, reinterpret_cast<void *>(&ui_image::ScaleBuffer)},
    {"ui_image_ResampleBuffer", 0x74437e, 32, 0xd99a9c19, reinterpret_cast<void *>(&ui_image::ResampleBuffer)},
    {"ui_image_BicubicResample", 0x743fad, 32, 0x2ac751c0, reinterpret_cast<void *>(&ui_image::BicubicResample)},
};
REGISTER_HOOKS(kHooks);

} // namespace
