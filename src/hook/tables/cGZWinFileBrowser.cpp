#include "gz/GZBufferShapes.h"
#include "gz/cGZWinFileBrowser.h"
#include "hook/hooks.h"

// cGZWinFileBrowser (src/gz/cGZWinFileBrowser.h) and the shapes its CD drive icon is drawn with. With the factory and the
// constructor ours, every browser has our tables, so the slots and the destructors need no hooks (they are trapped); the sort
// 0x962203 and the string sum 0x1c09f7 are library code (std::sort, std::operator+).
namespace {

const HookSpec kHooks[] = {
    {"cGZWinFileBrowser_ConstructDrive", 0x962224, 23, 0xfc01d661, reinterpret_cast<void *>(&cGZWinFileBrowserAdapters::ConstructDrive)},
    // Folded deleting destructor also called by 0x998e7d / 0x998fa7 for the 0x10f4fe8 container's 0x2c-byte nodes
    // (identical layout: one cRZString at +0, sized delete 0x2c). Do not change DriveEntry's layout/dtor without
    // updating or unhooking 0x9626b2 (coordinator sign-off, lane 261223j).
    {"cGZWinFileBrowser_DeletingDestructDrive", 0x9626b2, 32, 0x33798a40, reinterpret_cast<void *>(&cGZWinFileBrowserAdapters::DeletingDestructDrive)},
    {"cGZWinFileBrowser_ConstructFile", 0x96223b, 32, 0xc02cf43f, reinterpret_cast<void *>(&cGZWinFileBrowserAdapters::ConstructFile)},
    {"cGZWinFileBrowser_DestructFile", 0x962593, 32, 0xa8cca876, reinterpret_cast<void *>(&cGZWinFileBrowserAdapters::DestructFile)},
    {"cGZWinFileBrowser_ConstructSelection", 0x962264, 31, 0x9e95c374, reinterpret_cast<void *>(&cGZWinFileBrowserAdapters::ConstructSelection)},
    {"cGZWinFileBrowser_DestructSelection", 0x9625bf, 32, 0xda3e5408, reinterpret_cast<void *>(&cGZWinFileBrowserAdapters::DestructSelection)},
    {"cGZWinFileBrowser_FitText", 0x965acf, 32, 0xe32da4e4, reinterpret_cast<void *>(&winfilebrowser::FitText)},
    {"cGZWinFileBrowser_SplitPathParts", 0x1c3847, 32, 0x13d51afe, reinterpret_cast<void *>(&winfilebrowser::SplitPathParts)},
    {"cGZWinFileBrowser_ListDrives", 0x1c5736, 32, 0xeaf08a08, reinterpret_cast<void *>(&winfilebrowser::ListDrives)},
    {"cGZWinFileBrowser_CreateListIcon", 0x966e6d, 32, 0x1ab9c6de, MemberAddress<&cGZWinFileBrowser::CreateListIcon>()},
    {"cGZWinFileBrowser_DrawListIcon", 0x96428b, 32, 0x4bc2d4f0, MemberAddress<&cGZWinFileBrowser::DrawListIcon>()},
    {"cGZWinFileBrowser_CreateButtonStrip", 0x9639d8, 32, 0x6a128904, MemberAddress<&cGZWinFileBrowser::CreateButtonStrip>()},
    {"cGZWinFileBrowser_CreateArrowStrip", 0x963877, 32, 0xa47a9930, MemberAddress<&cGZWinFileBrowser::CreateArrowStrip>()},
    {"cGZWinFileBrowser_FindFileRow", 0x966094, 32, 0x9f0dabc7, MemberAddress<&cGZWinFileBrowser::FindFileRow>()},
    {"cGZWinFileBrowser_ApplyTypedFilter", 0x969316, 32, 0x5b891f70, MemberAddress<&cGZWinFileBrowser::ApplyTypedFilter>()},
    {"GZBuffer_DrawCircle", 0x92cdb0, 32, 0x0281cabf, reinterpret_cast<void *>(&DrawCircle)},
    {"GZBuffer_FillEllipse", 0x9ce250, 32, 0x6e3b501e, reinterpret_cast<void *>(&FillEllipse)},
    {"GZBuffer_ScanConvertEllipse", 0x9ce840, 32, 0xd9a4ef97, reinterpret_cast<void *>(&GZBufferShapesAdapters::ScanConvertEllipse)},
    {"GZBuffer_FillSpans", 0x9ce080, 32, 0xd11ee3c1, reinterpret_cast<void *>(&GZBufferShapesAdapters::FillSpans)},
    {"cGZWinFileBrowser_Create", 0x92f76f, 32, 0x6f0ab3cd, reinterpret_cast<void *>(&cGZWinFileBrowser::Create)},
    {"cGZWinFileBrowser_Construct", 0x962283, 32, 0x69bb3488, reinterpret_cast<void *>(&cGZWinFileBrowserAdapters::Construct)},
    {"cGZWinFileBrowser_CompareFiles", 0x9658d0, 32, 0x47b2f885, reinterpret_cast<void *>(&winfilebrowser::CompareFiles)},
};
REGISTER_HOOKS(kHooks);

} // namespace
