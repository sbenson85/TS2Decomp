#include "gz/cRZAutoRefCount.h"
#include "hook/hooks.h"
#include "ui/cTSWinProcVanityDialog.h"

namespace {

using A = cTSWinProcVanityDialogAdapters;
using Counted = cRZAutoRefCount<cIGZUnknown>;

// cTSWinProcVanityDialog whole: COM factory, constructor, destructor, every slot body of its own on both faces, its
// helpers. The bodies folded with other classes' (GetState 0x155e40, GetTarget 0x254fd0, the face's nops) are
// overridden in our tables and not hooked; the STL instantiations it calls (0x26b820, 0x6d5c85, 0x6d5be5, 0x22589e) are
// the library's.
//
// 0x4365a0 and 0x57ca80 are two more out-of-line copies of cRZAutoRefCount<T>::operator=(T *) (src/gz/cRZAutoRefCount.h).
const HookSpec kHooks[] = {
    {"cTSWinProcVanityDialog_Create", 0x6d63bb, 32, 0x7a643953,
     reinterpret_cast<void *>(&cTSWinProcVanityDialog::Create)},
    {"cTSWinProcVanityDialog_cTSWinProcVanityDialog", 0x6d5caf, 32, 0x910a87da,
     const_cast<uint8_t *>(&cTSWinProcVanityDialog_Constructor)},
    {"cTSWinProcVanityDialog_Destruct", 0x6d5e06, 32, 0xa001240c,
     const_cast<uint8_t *>(&cTSWinProcVanityDialog_Destructor)},
    {"cTSWinProcVanityDialog_vf5", 0x6d5f46, 32, 0xdac0553e, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcVanityDialog_QueryInterface", 0x6d8f99, 32, 0xfb9c6273, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcVanityDialog_vf3", 0x6d61d4, 32, 0x4dec2667, reinterpret_cast<void *>(&A::DoWinProcMessage)},
    {"cTSWinProcVanityDialog_vf6", 0x6da02d, 32, 0xb1ae9d18, reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcVanityDialog_vf7", 0x6da604, 32, 0xd87c6f73, reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcVanityDialog_vf13", 0x6da486, 32, 0xe7cfa3c4, reinterpret_cast<void *>(&A::OnCommand)},
    {"cTSWinProcVanityDialog_vf25", 0x6da19f, 32, 0x05a746b1, reinterpret_cast<void *>(&A::OnButtonClick)},
    {"cTSWinProcVanityDialog_vf26", 0x6d60b2, 32, 0x0d600789, reinterpret_cast<void *>(&A::AddMakeupComponent)},
    {"cTSWinProcVanityDialog_vf27", 0x6d783e, 32, 0x93ddaae1, reinterpret_cast<void *>(&A::LoadWindows)},
    {"cTSWinProcVanityDialog_vf28", 0x6d8cc1, 32, 0x26edd09c, reinterpret_cast<void *>(&A::AcceptChanges)},
    {"cTSWinProcVanityDialog_vf29", 0x6d8c66, 32, 0x84777a40, reinterpret_cast<void *>(&A::CancelChanges)},
    {"cTSWinProcVanityDialog_vf30", 0x6d8f5f, 32, 0x6d7d2655, reinterpret_cast<void *>(&A::SelectTab)},
    {"cTSWinProcVanityDialog_vf31", 0x6d6cbb, 32, 0xcf20cc74, reinterpret_cast<void *>(&A::ShowTab)},
    // TS2-Extender patches 0x6d6933, inside this function (UnknownMirrorUITabChange); its patch then has no effect.
    {"cTSWinProcVanityDialog_vf32", 0x6d666c, 32, 0xff21e313, reinterpret_cast<void *>(&A::HideTab)},
    {"cTSWinProcVanityDialog_vf33", 0x6d9a89, 32, 0xe8ad6679, reinterpret_cast<void *>(&A::RefreshHead)},
    {"cTSWinProcVanityDialog_vf34", 0x6d724d, 32, 0x0758373a, reinterpret_cast<void *>(&A::HasCosmetics)},
    {"cTSWinProcVanityDialog_vf35", 0x6d7740, 32, 0x2fe85a3f, reinterpret_cast<void *>(&A::SetUpCompactPanel)},
    {"cTSWinProcVanityDialog_vf36", 0x6d5f73, 32, 0x6a860a9c, reinterpret_cast<void *>(&A::ShowCompactPanel)},
    {"cTSWinProcVanityDialog_vf37", 0x6d7557, 32, 0x14e20241, reinterpret_cast<void *>(&A::HasFamilyJewelry)},
    {"cTSWinProcVanityDialog_vf8_5", 0x6d8fde, 20, 0x5d839473, reinterpret_cast<void *>(&A::SetTarget)},
    {"cTSWinProcVanityDialog_vf8_6", 0x6d936b, 32, 0x0f2dbc34, reinterpret_cast<void *>(&A::Bind)},
    {"cTSWinProcVanityDialog_vf8_8", 0x6d9502, 32, 0x7fb45588, reinterpret_cast<void *>(&A::Show)},
    {"cTSWinProcVanityDialog_vf8_9", 0x6d5f68, 11, 0x991725ba, reinterpret_cast<void *>(&A::MarkClosed)},
    {"cTSWinProcVanityDialog_vf8_11", 0x6d645a, 32, 0x4dfbdcc8, reinterpret_cast<void *>(&A::GetName)},
    {"cTSWinProcVanityDialog_AddJewelryComponent", 0x6d6143, 32, 0x02882d49,
     reinterpret_cast<void *>(&A::AddJewelryComponent)},
    {"cTSWinProcVanityDialog_SelectCategory", 0x6d64b4, 32, 0x358c5114, reinterpret_cast<void *>(&A::SelectCategory)},
    {"cTSWinProcVanityDialog_ToggleAllCategories", 0x6d662d, 32, 0x26cd8808,
     reinterpret_cast<void *>(&A::ToggleAllCategories)},
    {"cTSWinProcVanityDialog_UpdateCategoryButtons", 0x6d8ff2, 32, 0x3f85d8c7,
     reinterpret_cast<void *>(&A::UpdateCategoryButtons)},
    {"cTSWinProcVanityDialog_ShowJewelry", 0x6d6968, 32, 0x67ea75c5, reinterpret_cast<void *>(&A::ShowJewelry)},
    {"cTSWinProcVanityDialog_ShowJewelryList", 0x6d9669, 32, 0xf1b06ea8, reinterpret_cast<void *>(&A::ShowJewelryList)},
    {"cTSWinProcVanityDialog_ShowJewelryPair", 0x6d9806, 32, 0xb9133af8, reinterpret_cast<void *>(&A::ShowJewelryPair)},
    {"cTSWinProcVanityDialog_HasSkinsForLaterAges", 0x6d741b, 32, 0x04c69442,
     reinterpret_cast<void *>(&A::HasSkinsForLaterAges)},
    {"cTSWinProcVanityDialog_CategoryOfButton", 0x5f05af, 32, 0xff58825a,
     reinterpret_cast<void *>(&cTSWinProcVanityDialog::CategoryOfButton)},
    {"cTSWinProcVanityDialog_ButtonOfCategory", 0x6d6401, 32, 0x8969b775,
     reinterpret_cast<void *>(&cTSWinProcVanityDialog::ButtonOfCategory)},
    {"VanityTabSelector_SelectButton", 0x6d5f18, 32, 0xdac27b4b, reinterpret_cast<void *>(&A::SelectButton)},
    {"HasFixedHair", 0x54b0d0, 27, 0x20225241, reinterpret_cast<void *>(&HasFixedHair)},
    {"cRZAutoRefCount_AssignPointer_4365a0", 0x4365a0, 32, 0x0bebbfa7,
     MemberAddress(static_cast<Counted &(Counted::*)(cIGZUnknown *)>(&Counted::operator=))},
    {"cRZAutoRefCount_AssignPointer_57ca80", 0x57ca80, 32, 0x39a2410a,
     MemberAddress(static_cast<Counted &(Counted::*)(cIGZUnknown *)>(&Counted::operator=))},
};
REGISTER_HOOKS(kHooks);

} // namespace
