#include "hook/hooks.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "misc/ClassesRound4.h"

namespace {

using A = ClassesRound4Adapters;

const HookSpec kHooks[] = {
    {"cIGZDBPFIndex_vf0", 0x9a7ca0, 32, 0x58410460, reinterpret_cast<void *>(&A::DBPFIndexDeletingDestructor)},
    {"FUN_a075f31a", 0x75f31a, 7, 0x457ce2fa, reinterpret_cast<void *>(&A::TSUIServiceDestruct)},
    {"cTSUIService_vf6", 0x75f321, 31, 0x789a4441, reinterpret_cast<void *>(&A::TSUIServiceDeletingDestructor)},
    {"FUN_a0988ba0", 0x988ba0, 32, 0x5db7c706, reinterpret_cast<void *>(&A::HTMLLinkDestruct)},
    {"cHTMLLink_vf0", 0x988df3, 32, 0x63023b69, reinterpret_cast<void *>(&A::HTMLLinkDeletingDestructor)},
    {"cGZClipboardManagerClipboardData_QueryInterface", 0xc6dd75, 32, 0x1f22c8c7, reinterpret_cast<void *>(&cGZClipboardManagerClipboardAdapters::DataQueryInterface)},
    {"cGZClipboardManagerClipboardData_vf4", 0xc6daf4, 16, 0x01d79961, reinterpret_cast<void *>(&cGZClipboardManagerClipboardAdapters::DataQueryData)},
    {"FUN_a0c6d3dd", 0xc6d3dd, 19, 0xa2bb604c, reinterpret_cast<void *>(&cGZClipboardManagerClipboardAdapters::DataDestructor)},
    {"cGZClipboardManagerClipboardData_vf6", 0xc6d456, 31, 0x646e4770, reinterpret_cast<void *>(&cGZClipboardManagerClipboardAdapters::DataDeletingDestructor)},
    {"FUN_a0b39370", 0xb39370, 12, 0xdd305926, reinterpret_cast<void *>(&BitMask)},
    {"AVcTSUninstalledNeighborhoodTemplatesFilter_A0xa7ce8a4d_vf0", 0xc2f165, 32, 0x2b19fb01, reinterpret_cast<void *>(&A::UninstalledTemplatesAccept)},
    {"cGZBufferFontRenderer_Create", 0x909fa3, 22, 0xb67e31f0, reinterpret_cast<void *>(&cGZBufferFontRenderer::Create)},
    {"cGZBufferFontRenderer_QueryInterface", 0x90e210, 32, 0x6ee6949f, reinterpret_cast<void *>(&A::BufferFontQueryInterface)},
    {"cGZBufferFontRenderer_Release", 0x90e41f, 26, 0x97208a0a, reinterpret_cast<void *>(&A::BufferFontRelease)},
    {"cGZBufferFontRenderer_vf5", 0x90bba9, 17, 0xe2419997, reinterpret_cast<void *>(&A::BufferFontBeginDraw)},
    {"cGZBufferFontRenderer_vf6", 0x90c118, 17, 0x6d230ec0, reinterpret_cast<void *>(&A::BufferFontEndDraw)},
    {"cGZBufferFontRenderer_vf7", 0x90c0af, 32, 0xa89caea1, reinterpret_cast<void *>(&A::BufferFontDrawGlyphs)},
    {"FUN_a074537f", 0x74537f, 32, 0xebe16ab6, MemberAddress(&cTSWinDragAndDropMessageFilter::Dispatch)},
    {"cTSWinDragAndDropMessageFilter_vf3", 0x7452a6, 32, 0x35b69906, reinterpret_cast<void *>(&A::DragFilterFilterMessage)},
    {"FUN_a074526d", 0x74526d, 26, 0xa5431025, reinterpret_cast<void *>(&A::DragFilterDestruct)},
    {"cTSWinDragAndDropMessageFilter_vf4", 0x745287, 31, 0x41b536a6, reinterpret_cast<void *>(&A::DragFilterDeletingDestructor)},
    {"cTSWinDragAndDropMessageFilter_vf5", 0x7453d9, 32, 0xea52ea86, reinterpret_cast<void *>(&A::DragFilterSetHandler)},
    {"cTSWinDragAndDropMessageFilter_QueryInterface", 0x7453bb, 30, 0x73f3bc64, reinterpret_cast<void *>(&A::DragFilterQueryInterface)},
    {"cTSWinDragAndDropMessageFilter_Release", 0x745404, 23, 0xa1fdf88b, reinterpret_cast<void *>(&A::DragFilterRelease)},
};
REGISTER_HOOKS(kHooks);

} // namespace
