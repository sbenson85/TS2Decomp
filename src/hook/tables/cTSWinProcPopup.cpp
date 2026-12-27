#include "hook/hooks.h"
#include "ui/cTSWinProcPopup.h"

namespace {

// cTSWinProcPopup (RVAs 1.18.0.187): constructor, destructor body, and own virtual slot bodies on both faces.
// QueryInterface (0x749010) stays hooked in src/rz/QueryInterfaces.cpp; deleting destructor (0x748e86) is
// referenced only by cTSWinProcPopup's primary vtable (0xdf6d2c slot 5) and is trapped once ctor/dtor are hooked.
const HookSpec kHooks[] = {
    {"cTSWinProcPopup_Construct", 0x748d50, 32, 0x2ce32f5d, const_cast<uint8_t *>(&cTSWinProcPopup_Constructor)},
    {"cTSWinProcPopup_Destruct", 0x748def, 32, 0x27ed2ab5, const_cast<uint8_t *>(&cTSWinProcPopup_Destructor)},
    {"cTSWinProcPopup_DoWinProcMessage", 0x748f64, 32, 0x2ab87d79,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::DoWinProcMessage)},
    {"cTSWinProcPopup_OnGenMessage5", 0x7496dc, 32, 0x4e37e352,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::OnGenMessage5)},
    {"cTSWinProcPopup_OnGenMessage6", 0x749879, 32, 0xfe97c693,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::OnGenMessage6)},
    {"cTSWinProcPopup_OnTick", 0x7498ce, 32, 0x0c8df6e6,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::OnTick)},
    {"cTSWinProcPopup_UpdateLayout", 0x74904d, 32, 0x0185b6a6,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::UpdateLayout)},
    {"cTSWinProcPopup_GetPointerHeightDelta", 0x748f8d, 27, 0x4d0e935d,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::GetPointerHeightDelta)},
    {"cTSWinProcPopup_LoadWindow", 0x748f02, 32, 0x16d27886,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::LoadWindow)},
    {"cTSWinProcPopup_DestroyWindow", 0x748f39, 32, 0x643ec9ba,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::DestroyWindow)},
    {"cTSWinProcPopup_Hide", 0x748fa8, 32, 0xabae1bb7,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::Hide)},
    {"cTSWinProcPopup_Show", 0x7495da, 32, 0xd053e897,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::Show)},
    {"cTSWinProcPopup_IsShown", 0x748ffe, 18, 0x31d5cc6e,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::IsShown)},
    {"cTSWinProcPopup_SetAnchorPosition", 0x74955a, 32, 0xcd53946f,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::SetAnchorPosition)},
    {"cTSWinProcPopup_SetAvoidRect", 0x7495a7, 18, 0x4faed9da,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::SetAvoidRect)},
    {"cTSWinProcPopup_SetAvoidPlacement", 0x7495b9, 25, 0x5bc3a9e4,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::SetAvoidPlacement)},
    {"cTSWinProcPopup_UnionAvoidRect", 0x748ea8, 32, 0x4b275a09,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::UnionAvoidRect)},
    {"cTSWinProcPopup_RequestShow", 0x74965d, 32, 0x9c81de24,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::RequestShow)},
    {"cTSWinProcPopup_SetPointerHeightDelta", 0x74957a, 28, 0xac53ef03,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::SetPointerHeightDelta)},
    {"cTSWinProcPopup_SetPointerControl", 0x749596, 17, 0xf7209145,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::SetPointerControl)},
    {"cTSWinProcPopup_SnapToAnchor", 0x748eeb, 23, 0x00b3c574,
     reinterpret_cast<void *>(&cTSWinProcPopupAdapters::SnapToAnchor)},
    {"SnapWindowToAnchor", 0x741b8f, 32, 0xcdb2cd82, reinterpret_cast<void *>(&SnapWindowToAnchor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
