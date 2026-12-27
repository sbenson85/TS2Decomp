// The sim editors' panels: cTSUIWinHandler with its tab groups and wait cursors (src/ui/cTSUIWinHandler.h), and
// nTSUICAS::cTSUICASComponent (src/ui/cTSUICASComponent.h). The slots without a row are bodies too short to hook or folded
// with other classes' (docs/subsystems/ui-game.md).
#include "hook/hooks.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSUIWinHandler.h"

using namespace nTSUICAS;

#pragma comment(linker, "/include:??0cTSUIWinHandler@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSUIWinHandler@@UAE@XZ")
#pragma comment(linker, "/include:??0cTSUITabGroup@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSUITabGroup@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSUIWaitCursor@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSUIWaitCursor@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSUICASComponent@nTSUICAS@@QAE@XZ")
#pragma comment(linker, "/include:??1cTSUICASComponent@nTSUICAS@@UAE@XZ")

namespace {

const HookSpec kHooks[] = {
    // ---- cTSUIWinHandler ----
    {"cTSUIWinHandler_cTSUIWinHandler", 0x7559ea, 32, 0xd0689b71, const_cast<uint8_t *>(&cTSUIWinHandler_Constructor)},
    {"cTSUIWinHandler_dtor", 0x755a85, 32, 0xb2af6c75, const_cast<uint8_t *>(&cTSUIWinHandler_Destructor)},
    {"cTSUIWinHandler_QueryInterface", 0x755d3c, 32, 0x8c80b6fb,
     reinterpret_cast<void *>(&cTSUIWinHandlerAdapters::QueryInterface)},
    {"cTSUIWinHandler_DoMessage", 0x755b04, 32, 0x2997d662,
     reinterpret_cast<void *>(&cTSUIWinHandlerAdapters::DoMessage)},
    {"cTSUIWinHandler_Activate", 0x755d11, 24, 0x9a39cd1b,
     reinterpret_cast<void *>(&cTSUIWinHandlerAdapters::Activate)},
    {"cTSUIWinHandler_Teardown", 0x755de8, 32, 0x22fccde0,
     reinterpret_cast<void *>(&cTSUIWinHandlerAdapters::Teardown)},
    {"cTSUIWinHandler_DeletingDestructor", 0x755ae2, 32, 0xd5eacb28,
     reinterpret_cast<void *>(&cTSUIWinHandlerAdapters::DeletingDestructor)},
    {"cTSUIWinHandler_SetProperty", 0x755de0, 8, 0x08e47ecd,
     reinterpret_cast<void *>(&cTSUIWinHandlerAdapters::SetProperty)},
    {"cTSUIWinHandler_HandleButton", 0x755c58, 32, 0x066e90a4,
     reinterpret_cast<void *>(&cTSUIWinHandlerAdapters::HandleButton)},
    {"cTSUIWinHandler_HandleSlider", 0x755cd6, 32, 0xa442ed75,
     reinterpret_cast<void *>(&cTSUIWinHandlerAdapters::HandleSlider)},
    {"cTSUIWinHandler_LoadProperties", 0x755d29, 19, 0x6e1fa6a8,
     reinterpret_cast<void *>(&cTSUIWinHandlerAdapters::LoadProperties)},

    // ---- cTSUITabGroup and cTSUIWaitCursor ----
    {"cTSUITabGroup_cTSUITabGroup", 0x745730, 32, 0x4a8f13ab, const_cast<uint8_t *>(&cTSUITabGroup_Constructor)},
    {"cTSUITabGroup_dtor", 0x7458dc, 32, 0xba1e24a3, const_cast<uint8_t *>(&cTSUITabGroup_Destructor)},
    {"cTSUITabGroup_Init", 0x745cdc, 32, 0xb2aa7b91, reinterpret_cast<void *>(&cTSUITabGroupAdapters::Init)},
    {"cTSUITabGroup_Reset", 0x7459fe, 32, 0x48d245a7, reinterpret_cast<void *>(&cTSUITabGroupAdapters::Reset)},
    {"cTSUITabGroup_Shutdown", 0x745f39, 29, 0x9d3ca6f0, reinterpret_cast<void *>(&cTSUITabGroupAdapters::Shutdown)},
    {"cTSUITabGroup_Select", 0x745a28, 32, 0x06726630, reinterpret_cast<void *>(&cTSUITabGroupAdapters::Select)},
    {"cTSUITabGroup_SwitchTabs", 0x745bcd, 32, 0x647848ac,
     reinterpret_cast<void *>(&cTSUITabGroupAdapters::SwitchTabs)},
    {"cTSUITabGroup_LeaveTab", 0x745f56, 32, 0x6eee857d, reinterpret_cast<void *>(&cTSUITabGroupAdapters::LeaveTab)},
    {"cTSUITabGroup_EnterTab", 0x745dfe, 32, 0xc862df37, reinterpret_cast<void *>(&cTSUITabGroupAdapters::EnterTab)},
    {"cTSUITabGroup_HideTabWindows", 0x745c26, 32, 0x3113a05b,
     reinterpret_cast<void *>(&cTSUITabGroupAdapters::HideTabWindows)},
    {"cTSUITabGroup_ShowTabWindows", 0x745e7d, 32, 0xcd55987d,
     reinterpret_cast<void *>(&cTSUITabGroupAdapters::ShowTabWindows)},
    {"cTSUIWaitCursor_cTSUIWaitCursor", 0x741842, 32, 0xeac8a54b, const_cast<uint8_t *>(&cTSUIWaitCursor_Constructor)},
    {"cTSUIWaitCursor_dtor", 0x7418a8, 32, 0xa3e6abc2, const_cast<uint8_t *>(&cTSUIWaitCursor_Destructor)},

    // ---- nTSUICAS::cTSUICASComponent ----
    {"nTSUICAS_cTSUICASComponent_cTSUICASComponent", 0x756444, 32, 0xf77feda3,
     const_cast<uint8_t *>(&cTSUICASComponent_Constructor)},
    {"nTSUICAS_cTSUICASComponent_dtor", 0x756765, 32, 0x24e4158c, const_cast<uint8_t *>(&cTSUICASComponent_Destructor)},
    {"nTSUICAS_cTSUICASComponent_QueryInterface", 0x75907f, 32, 0x9d92a4c2,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::QueryInterface)},
    {"nTSUICAS_cTSUICASComponent_DoMessage", 0x756fd2, 32, 0x8fdbde99,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::DoMessage)},
    {"nTSUICAS_cTSUICASComponent_Teardown", 0x75931a, 32, 0x46b639e8,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::Teardown)},
    {"nTSUICAS_cTSUICASComponent_DeletingDestructor", 0x7568d0, 32, 0x3a004ca1,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::DeletingDestructor)},
    {"nTSUICAS_cTSUICASComponent_GetCollectionTypes", 0x757dfc, 18, 0xeca11aed,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::GetCollectionTypes)},
    {"nTSUICAS_cTSUICASComponent_IsCollectionTabSelected", 0x756ac3, 32, 0x3a06671f,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::IsCollectionTabSelected)},
    {"nTSUICAS_cTSUICASComponent_UpdateButtons", 0x7590e3, 32, 0xcbd28ae3,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::UpdateButtons)},
    {"nTSUICAS_cTSUICASComponent_OnTabEntered", 0x758472, 32, 0x114d7e1e,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::OnTabEntered)},
    {"nTSUICAS_cTSUICASComponent_OnCollectionSelected", 0x75843e, 32, 0xeb281ad3,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::OnCollectionSelected)},
    {"nTSUICAS_cTSUICASComponent_AddToCollection", 0x757f12, 32, 0x19f1d52f,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::AddToCollection)},
    {"nTSUICAS_cTSUICASComponent_RemoveFromCollection", 0x758281, 32, 0x03636e1f,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::RemoveFromCollection)},
    {"nTSUICAS_cTSUICASComponent_DeleteCustomContent", 0x7580a7, 32, 0x2794f17c,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::DeleteCustomContent)},
    {"nTSUICAS_cTSUICASComponent_AddThumbnail", 0x756ae6, 32, 0xa5d932d2,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::AddThumbnail)},
    {"nTSUICAS_cTSUICASComponent_Init", 0x75878d, 32, 0x9f88c205,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::Init)},
    {"nTSUICAS_cTSUICASComponent_Shutdown", 0x75935c, 32, 0x344a349b,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::Shutdown)},
    {"nTSUICAS_cTSUICASComponent_Update", 0x7588f7, 32, 0x7f630f40,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::Update)},
    {"nTSUICAS_cTSUICASComponent_Open", 0x7568f2, 32, 0x6c1f4ed7,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::Open)},
    {"nTSUICAS_cTSUICASComponent_Close", 0x756ed0, 32, 0x3c96bce5,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::Close)},
    {"nTSUICAS_cTSUICASComponent_NotifyPanels", 0x7594a3, 32, 0xd163a68c,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::NotifyPanels)},
    {"nTSUICAS_cTSUICASComponent_SetFlags", 0x75928c, 30, 0x51c29415,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::SetFlags)},
    {"nTSUICAS_cTSUICASComponent_AreFlagsSet", 0x756a9c, 17, 0xe92fa94a,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::AreFlagsSet)},
    {"nTSUICAS_cTSUICASComponent_GetText", 0x757ee4, 32, 0x8de18c0b,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::GetText)},
    {"nTSUICAS_cTSUICASComponent_SetText", 0x7592f1, 32, 0xbf27dd05,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::SetText)},
    {"nTSUICAS_cTSUICASComponent_SetHeldObject", 0x7592aa, 11, 0xab6bb072,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::SetHeldObject)},
    {"nTSUICAS_cTSUICASComponent_ChangeListedPartFlags", 0x7592cd, 32, 0xf2245127,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::ChangeListedPartFlags)},
    {"nTSUICAS_cTSUICASComponent_GetListedPartFlags", 0x7576d8, 31, 0x20410af5,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::GetListedPartFlags)},
    {"nTSUICAS_cTSUICASComponent_FilterMessage", 0x75739a, 32, 0x4c602d82,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::FilterMessage)},
    {"nTSUICAS_cTSUICASComponent_SetItemsChanged", 0x7592b5, 24, 0x7562f059,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::SetItemsChanged)},
    {"nTSUICAS_cTSUICASComponent_SetContext", 0x75947a, 32, 0x0dde0d9b,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::SetContext)},
    {"nTSUICAS_cTSUICASComponent_IsDeletable", 0x756a88, 20, 0x6249f811,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::IsDeletable)},
    {"nTSUICAS_cTSUICASComponent_GetConfirmationText", 0x757e0e, 32, 0x15f7fd08,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::GetConfirmationText)},
    {"nTSUICAS_cTSUICASComponent_TakeThumbnailWindows", 0x757420, 32, 0x6ee39994,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::TakeThumbnailWindows)},
    {"nTSUICAS_cTSUICASComponent_DescribeContext", 0x757836, 32, 0x2585b6e5,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::DescribeContext)},
    {"nTSUICAS_cTSUICASComponent_GetEditedPartKind", 0x7573fc, 11, 0x3a19a8d5,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::GetEditedPartKind)},
    {"nTSUICAS_cTSUICASComponent_GetEditedPartSubKind", 0x757407, 11, 0x34c220e7,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::GetEditedPartSubKind)},
    {"nTSUICAS_cTSUICASComponent_GetEditedAgeIndex", 0x75782b, 11, 0x27aeb8b1,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::GetEditedAgeIndex)},
    {"nTSUICAS_cTSUICASComponent_UpdatePager", 0x758e51, 32, 0x5b59eacf,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::UpdatePager)},
    {"nTSUICAS_cTSUICASComponent_Scroll", 0x7593d6, 32, 0x3d813a17,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::Scroll)},
    {"nTSUICAS_cTSUICASComponent_OnScrollbarMoved", 0x756f75, 32, 0xe64d2fe3,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::OnScrollbarMoved)},
    {"nTSUICAS_cTSUICASComponent_HashImageKey", 0x75688d, 32, 0x26b56651,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::HashImageKey)},
    {"nTSUICAS_cTSUICASComponent_ConstructPending", 0x5f43e0, 32, 0x847878d5,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::ConstructPending)},
    {"nTSUICAS_cTSUICASComponent_CopyPending", 0x7565bc, 32, 0x5a04e7d3,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::CopyPending)},
    {"nTSUICAS_cTSUICASComponent_DestroyPending", 0x5f45b0, 32, 0x53920aa5,
     reinterpret_cast<void *>(&cTSUICASComponentAdapters::DestroyPending)},

    // ---- the panels' free helpers ----
    {"CurrentLotGroup", 0x54a380, 17, 0x569644db, reinterpret_cast<void *>(&CurrentLotGroup)},
    {"IsLotOutfitKey", 0x54d600, 32, 0x1bb72ef8, reinterpret_cast<void *>(&IsLotOutfitKey)},
    {"ProductBadgeImage", 0x74e919, 21, 0x3986ba55, reinterpret_cast<void *>(&ProductBadgeImage)},
    {"CategoryName", 0x74e78f, 32, 0x639f5f1b, reinterpret_cast<void *>(&CategoryName)},
    {"CategoryNameToText", 0x74ca54, 27, 0xb94d35bd, reinterpret_cast<void *>(&CategoryNameToText)},
    {"DescribeOutfit", 0x74cb15, 26, 0xe06553a4, reinterpret_cast<void *>(&DescribeOutfit)},
    {"DescribeOutfitParts", 0x74cb2f, 32, 0xd86b8751, reinterpret_cast<void *>(&DescribeOutfitParts)},
};
REGISTER_HOOKS(kHooks);

} // namespace
