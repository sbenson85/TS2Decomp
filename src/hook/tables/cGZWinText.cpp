#include "hook/hooks.h"
#include "ui/cGZWinText.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinText_Construct", 0x949ed1, 32, 0x52db2775, reinterpret_cast<void *>(&cGZWinTextAdapters::Construct)},
    {"cGZWinText_Destruct", 0x949f68, 32, 0x5eac6a61, reinterpret_cast<void *>(&cGZWinTextAdapters::Destruct)},
    {"cGZWinText_DeletingDestructor", 0x949f97, 32, 0x7cbf4a0e, reinterpret_cast<void *>(&cGZWinTextAdapters::DeletingDestructor)},
    {"cGZWinText_QueryInterface", 0x94a382, 32, 0xe1510d54, reinterpret_cast<void *>(&cGZWinTextAdapters::QueryInterface)},
    {"cGZWinText_DoMessage", 0x949ffd, 32, 0x9cc3707b, reinterpret_cast<void *>(&cGZWinTextAdapters::DoMessage)},
    {"cGZWinText_Activate", 0x94a315, 32, 0x781d2ebf, reinterpret_cast<void *>(&cGZWinTextAdapters::Activate)},
    {"cGZWinText_Teardown", 0x94a784, 32, 0xcd28d3d2, reinterpret_cast<void *>(&cGZWinTextAdapters::Teardown)},
    {"cGZWinText_SetArea", 0x94a428, 32, 0xf611a169, reinterpret_cast<void *>(&cGZWinTextAdapters::SetArea)},
    {"cGZWinText_SetCaption", 0x94a4a0, 32, 0xb83a56d8, reinterpret_cast<void *>(&cGZWinTextAdapters::SetCaption)},
    {"cGZWinText_Draw", 0x94a0bb, 32, 0x2574234e, reinterpret_cast<void *>(&cGZWinTextAdapters::Draw)},
    {"cGZWinText_SetBackgroundColor", 0x94a4cc, 26, 0xf52deeb1, reinterpret_cast<void *>(&cGZWinTextAdapters::SetNativeBackgroundColor)},
    {"cGZWinText_Layout", 0x94a7a9, 32, 0xc20eaf37, reinterpret_cast<void *>(&cGZWinTextAdapters::Layout)},
    {"cGZWinText_Measure", 0x94a916, 32, 0xbcea9db8, reinterpret_cast<void *>(&cGZWinTextAdapters::Measure)},
    {"cGZWinTextFace_SizeToText", 0x94a064, 32, 0xbe07ed81, reinterpret_cast<void *>(&cGZWinTextAdapters::SizeToText)},
    {"cGZWinTextFace_SetStyle", 0x94a6ed, 32, 0x02d57655, reinterpret_cast<void *>(&cGZWinTextAdapters::SetStyle)},
    {"cGZWinTextFace_SetColorRGB", 0x94a632, 32, 0x4b18abb4, reinterpret_cast<void *>(&cGZWinTextAdapters::SetColorRGB)},
    {"cGZWinTextFace_SetColor", 0x94a609, 32, 0x3020db76, reinterpret_cast<void *>(&cGZWinTextAdapters::SetColor)},
    {"cGZWinTextFace_SetTextColor", 0x94a5fb, 14, 0x72e59503, reinterpret_cast<void *>(&cGZWinTextAdapters::SetTextColor)},
    {"cGZWinTextFace_GetColorRGB", 0x94a2d1, 32, 0x551b4538, reinterpret_cast<void *>(&cGZWinTextAdapters::GetColorRGB)},
    {"cGZWinTextFace_GetColor", 0x94a292, 32, 0x9a253e02, reinterpret_cast<void *>(&cGZWinTextAdapters::GetColor)},
    {"cGZWinTextFace_GetTextColor", 0x94a284, 14, 0xad9e55cb, reinterpret_cast<void *>(&cGZWinTextAdapters::GetTextColor)},
    {"cGZWinTextFace_ResetColor", 0x949fb9, 32, 0x30e9b0c1, reinterpret_cast<void *>(&cGZWinTextAdapters::ResetColor)},
    {"cGZWinTextFace_ResetTextColor", 0x949ff5, 8, 0xc32066dd, reinterpret_cast<void *>(&cGZWinTextAdapters::ResetTextColor)},
    {"cGZWinTextFace_SetFill", 0x94a492, 14, 0xb335615e, reinterpret_cast<void *>(&cGZWinTextAdapters::SetFill)},
    {"cGZWinTextFace_IsFilled", 0x94a37a, 8, 0xa324e4bf, reinterpret_cast<void *>(&cGZWinTextAdapters::IsFilled)},
    {"cGZWinTextFace_SetFont", 0x94a4e6, 32, 0xcf7c9f36, reinterpret_cast<void *>(&cGZWinTextAdapters::SetFont)},
    {"cGZWinTextFace_SetFontID", 0x94a576, 32, 0x282e6c25, reinterpret_cast<void *>(&cGZWinTextAdapters::SetFontID)},
    {"cGZWinTextFace_GetFontID", 0x94a23c, 22, 0x2b0a8cc0, reinterpret_cast<void *>(&cGZWinTextAdapters::GetFontID)},
    {"cGZWinTextFace_SetAlignment", 0x94a3bb, 32, 0xd09fb802, reinterpret_cast<void *>(&cGZWinTextAdapters::SetAlignment)},
    {"cGZWinTextFace_GetAlignment", 0x94a22e, 14, 0xa6c63054, reinterpret_cast<void *>(&cGZWinTextAdapters::GetAlignment)},
    {"cGZWinTextFace_SetMargins", 0x94a5bd, 30, 0xc5f3a857, reinterpret_cast<void *>(&cGZWinTextAdapters::SetMargins)},
    {"cGZWinTextFace_GetMargins", 0x94a252, 23, 0x9d0c5cc0, reinterpret_cast<void *>(&cGZWinTextAdapters::GetMargins)},
    {"cGZWinTextFace_SetExtra", 0x94a6da, 19, 0xd29fcbea, reinterpret_cast<void *>(&cGZWinTextAdapters::SetExtra)},
    {"cGZWinTextFace_GetExtra", 0x94a2fe, 23, 0x0b15cb7a, reinterpret_cast<void *>(&cGZWinTextAdapters::GetExtra)},
    {"cGZWinTextFace_SetFrame", 0x94a5db, 32, 0xaa575f14, reinterpret_cast<void *>(&cGZWinTextAdapters::SetFrame)},
    {"cGZWinTextFace_GetFrame", 0x94a269, 27, 0x9ad9d1a3, reinterpret_cast<void *>(&cGZWinTextAdapters::GetFrame)},
};
REGISTER_HOOKS(kHooks);

} // namespace
