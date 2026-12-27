#include "hook/hooks.h"
#include "ui/cGZWinSlider.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinSlider_Create", 0x957de9, 25, 0x2eff2ea9, reinterpret_cast<void *>(&cGZWinSlider::Create)},
    {"cGZWinSlider_Construct", 0x957b0e, 32, 0x8c9ef69c, reinterpret_cast<void *>(&cGZWinSliderAdapters::Construct)},
    {"cGZWinSlider_Destruct", 0x957b85, 21, 0xfc1cda97, reinterpret_cast<void *>(&cGZWinSliderAdapters::Destruct)},
    {"cGZWinSlider_DeletingDestructor", 0x957b9a, 32, 0x06688148,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::DeletingDestructor)},
    {"cGZWinSlider_QueryInterface", 0x957fe3, 32, 0x8f7139ef,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::QueryInterface)},
    {"cGZWinSlider_Activate", 0x957fc5, 30, 0xbbf59c38, reinterpret_cast<void *>(&cGZWinSliderAdapters::Activate)},
    {"cGZWinSlider_Teardown", 0x958308, 32, 0x5a7a904a, reinterpret_cast<void *>(&cGZWinSliderAdapters::Teardown)},
    {"cGZWinSlider_SetArea", 0x95801c, 32, 0xdb5d1a3f, reinterpret_cast<void *>(&cGZWinSliderAdapters::SetArea)},
    {"cGZWinSlider_Draw", 0x957f00, 24, 0x64f695af, reinterpret_cast<void *>(&cGZWinSliderAdapters::Draw)},
    {"cGZWinSlider_DrawImage", 0x958329, 32, 0x1dad7c78, reinterpret_cast<void *>(&cGZWinSliderAdapters::DrawImage)},
    {"cGZWinSlider_DrawDefault", 0x958556, 32, 0xfa3fe758,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::DrawDefault)},
    {"cGZWinSlider_OnMouseDown", 0x957e02, 32, 0x80930d08,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::OnMouseDown)},
    {"cGZWinSlider_OnMouseUp", 0x957e90, 32, 0xaaf22e6a, reinterpret_cast<void *>(&cGZWinSliderAdapters::OnMouseUp)},
    {"cGZWinSlider_OnMouseMove", 0x957e49, 32, 0x7a4b5358,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::OnMouseMove)},
    {"cGZWinSlider_PointToPosition", 0x957d4c, 32, 0xf3ca5029,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::PointToPosition)},
    {"cGZWinSlider_UpdateThumb", 0x957c35, 32, 0x04f41f87,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::UpdateThumb)},
    {"cGZWinSlider_UpdateTrack", 0x957bbc, 32, 0x6505ed5a,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::UpdateTrack)},
    {"cGZWinSlider_GetThumbWidth", 0x957f76, 32, 0xd8873d6e,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::GetThumbWidth)},
    {"cGZWinSlider_GetThumbHeight", 0x957f49, 32, 0x82b4e382,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::GetThumbHeight)},
    {"cGZWinSlider_SetPosition", 0x9581da, 32, 0xc9910549,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::SetPosition)},
    {"cGZWinSliderFace_GetValue", 0x957fa3, 32, 0x1fa9c992,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::GetValue)},
    {"cGZWinSliderFace_SetValue", 0x958268, 32, 0xfe4bb6e8,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::SetValue)},
    {"cGZWinSliderFace_SetMin", 0x9581b4, 32, 0xa55cffe9, reinterpret_cast<void *>(&cGZWinSliderAdapters::SetMin)},
    {"cGZWinSliderFace_SetMax", 0x95818e, 32, 0x4c34f20b, reinterpret_cast<void *>(&cGZWinSliderAdapters::SetMax)},
    {"cGZWinSliderFace_SetImage", 0x958082, 32, 0x2eb9854e,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::SetImage)},
    {"cGZWinSliderFace_GetImage", 0x957f2c, 29, 0x72b553f8,
     reinterpret_cast<void *>(&cGZWinSliderAdapters::GetImage)},
};
REGISTER_HOOKS(kHooks);

} // namespace
