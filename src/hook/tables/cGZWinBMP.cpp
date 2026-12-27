#include "hook/hooks.h"
#include "ui/cGZWinBMP.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinBMP_Create", 0x92f6fd, 25, 0x7a8e8dd4, reinterpret_cast<void *>(&cGZWinBMP::Create)},
    {"cGZWinBMP_Construct", 0x93741a, 32, 0x490310bf, reinterpret_cast<void *>(&cGZWinBMPAdapters::Construct)},
    {"cGZWinBMP_Destruct", 0x937470, 32, 0xae8cdafd, reinterpret_cast<void *>(&cGZWinBMPAdapters::Destruct)},
    {"cGZWinBMP_DeletingDestructor", 0x937490, 32, 0xe42100c4,
     reinterpret_cast<void *>(&cGZWinBMPAdapters::DeletingDestructor)},
    {"cGZWinBMP_QueryInterface", 0x937837, 32, 0xc706eed1,
     reinterpret_cast<void *>(&cGZWinBMPAdapters::QueryInterface)},
    {"cGZWinBMP_DoMessage", 0x9374b2, 32, 0x6c2af36f, reinterpret_cast<void *>(&cGZWinBMPAdapters::DoMessage)},
    {"cGZWinBMP_Activate", 0x9377bb, 32, 0xc602b486, reinterpret_cast<void *>(&cGZWinBMPAdapters::Activate)},
    {"cGZWinBMP_Teardown", 0x9379de, 32, 0x90023bed, reinterpret_cast<void *>(&cGZWinBMPAdapters::Teardown)},
    {"cGZWinBMP_ContainsScreenPoint", 0x93780c, 32, 0x31c8d30a,
     reinterpret_cast<void *>(&cGZWinBMPAdapters::ContainsScreenPoint)},
    {"cGZWinBMP_Draw", 0x9375f7, 32, 0x33b6f731, reinterpret_cast<void *>(&cGZWinBMPAdapters::Draw)},
    {"cGZWinBMP_OnMouseDown", 0x937579, 32, 0xb0ea2941, reinterpret_cast<void *>(&cGZWinBMPAdapters::OnMouseDown)},
    {"cGZWinBMP_OnMouseUp", 0x9375cd, 32, 0x99b21042, reinterpret_cast<void *>(&cGZWinBMPAdapters::OnMouseUp)},
    {"cGZWinBMP_OnMouseMove", 0x9375a3, 32, 0xc821b187, reinterpret_cast<void *>(&cGZWinBMPAdapters::OnMouseMove)},
    {"cGZWinBMP_ClampImageRectToBounds", 0x937942, 32, 0x9459c013,
     reinterpret_cast<void *>(&cGZWinBMPAdapters::ClampImageRectToBounds)},
    {"cGZWinBMP_SetImage", 0x937898, 32, 0x601de794, reinterpret_cast<void *>(&cGZWinBMPAdapters::SetImage)},
    {"cGZWinBMP_GetImage", 0x93779e, 16, 0x328e8757, reinterpret_cast<void *>(&cGZWinBMPAdapters::GetImage)},
    {"cGZWinBMP_SetAlpha", 0x937870, 32, 0x78508c16, reinterpret_cast<void *>(&cGZWinBMPAdapters::SetAlpha)},
    {"cGZWinBMP_GetAlpha", 0x937789, 21, 0xb6251989, reinterpret_cast<void *>(&cGZWinBMPAdapters::GetAlpha)},
    {"cGZWinBMP_SetImageRect", 0x9378e6, 32, 0x6daed3d8, reinterpret_cast<void *>(&cGZWinBMPAdapters::SetImageRect)},
    {"cGZWinBMP_SetFlag", 0x9379c0, 30, 0x852f8815, reinterpret_cast<void *>(&cGZWinBMPAdapters::SetFlag)},
};
REGISTER_HOOKS(kHooks);

} // namespace
