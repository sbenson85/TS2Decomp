#include "hook/hooks.h"
#include "ts/cTSUserToolNHoodEyedropper.h"

namespace {

const HookSpec kHooks[] = {
    // cTSUserToolNHoodEyedropper (0xdec65c, 0x84 bytes)
    {"cTSUserToolNHoodEyedropper_ctor", 0x6c0638, 32, 0xd20c02aa,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::Construct)},
    {"cTSUserToolNHoodEyedropper_Create", 0x6c083e, 32, 0xaf616886,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropper::Create)},
    {"cTSUserToolNHoodEyedropper_dtor", 0x6c0675, 32, 0x9fa8e9f9,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::Destruct)},
    {"cTSUserToolNHoodEyedropper_vf16", 0x6c06c7, 32, 0x0435f2db,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::DeletingDestructor)},
    {"cTSUserToolNHoodEyedropper_vf4", 0x6c0879, 32, 0x450917f2,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::Init)},
    {"cTSUserToolNHoodEyedropper_vf5", 0x6c0afc, 32, 0x7f9e3208,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::Shutdown)},
    {"cTSUserToolNHoodEyedropper_vf10", 0x6c08b4, 32, 0x408a7ec5,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::UnidentifiedSlot10)},
    {"cTSUserToolNHoodEyedropper_vf15", 0x6c0873, 6, 0xec952c20,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::UnidentifiedSlot15)},
    {"cTSUserToolNHoodEyedropper_vf17", 0x6c08d8, 32, 0xf6c3b49a,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::OnMouseEventInternal)},

    // Private helpers
    {"cTSUserToolNHoodEyedropper_CancelTool", 0x6c06e9, 32, 0xbf5998a8,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::CancelTool)},
    {"cTSUserToolNHoodEyedropper_UnhighlightTarget", 0x6c079e, 32, 0xbed4f2cc,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::UnhighlightTarget)},
    {"cTSUserToolNHoodEyedropper_HighlightTarget", 0x6c0a48, 32, 0x8cb37196,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::HighlightTarget)},
    {"cTSUserToolNHoodEyedropper_OnMouseDown", 0x6c0913, 32, 0x6cb4b44c,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::OnMouseDown)},
    {"cTSUserToolNHoodEyedropper_OnMouseMove", 0x6c0936, 32, 0x454d63c7,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::OnMouseMove)},
    {"cTSUserToolNHoodEyedropper_OnMouseUp", 0x6c095b, 32, 0xbc626da2,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::OnMouseUp)},
    {"cTSUserToolNHoodEyedropper_UpdateTarget", 0x6c0b3e, 32, 0xc5c2857a,
     reinterpret_cast<void *>(&cTSUserToolNHoodEyedropperAdapters::UpdateTarget)},
};
REGISTER_HOOKS(kHooks);

} // namespace
