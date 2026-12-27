#include "gz/cGZWinDebugDisplay.h"
#include "hook/hooks.h"
#include "ui/cTSGenericDialogWinProc.h"
#include "ui/cTSWinProcNeighborhood.h"
#include "ui/cTSWinProcNeighborhoodUCP.h"

namespace {

using Debug = cGZWinDebugDisplayAdapters;
using Dialog = cTSGenericDialogWinProcAdapters;
using Panel = cTSWinProcNeighborhoodUCPAdapters;
using View = cTSWinProcNeighborhoodAdapters;

// The neighbourhood view, its control panel, the procedure of the panel's dialogs, and what the view sets of the debug
// display's window. The slots the game folds with other classes' bodies are overridden in our tables and not hooked.
const HookSpec kHooks[] = {
    {"cTSWinProcNeighborhood_Constructor", 0x674b8d, 32, 0x6cea35a3,
     const_cast<uint8_t *>(&cTSWinProcNeighborhood_Constructor)},
    {"cTSWinProcNeighborhood_Destructor", 0x674c0a, 32, 0x6d0a0c5a,
     const_cast<uint8_t *>(&cTSWinProcNeighborhood_Destructor)},
    {"cTSWinProcNeighborhood_DeletingDestructor", 0x674c8d, 31, 0xda9cacdb,
     reinterpret_cast<void *>(&View::DeletingDestructor)},
    {"cTSWinProcNeighborhood_Create", 0x67505e, 32, 0xf4e58862, reinterpret_cast<void *>(&cTSWinProcNeighborhood::Create)},
    {"cTSWinProcNeighborhood_DoWinProcMessage", 0x674f93, 32, 0xee5845dc,
     reinterpret_cast<void *>(&View::DoWinProcMessage)},
    {"cTSWinProcNeighborhood_DoMessage", 0x674ddf, 32, 0x9a882ca9, reinterpret_cast<void *>(&View::DoMessage)},
    {"cTSWinProcNeighborhood_OnAttached", 0x675096, 32, 0x9dfa3d35, MemberAddress<&cTSWinProcNeighborhood::OnAttached>()},
    {"cTSWinProcNeighborhood_OnDetached", 0x6753e7, 32, 0xdbf16392, MemberAddress<&cTSWinProcNeighborhood::OnDetached>()},
    {"cTSWinProcNeighborhood_ShowDebugDisplay", 0x674cac, 32, 0xacd6bc5d,
     MemberAddress<&cTSWinProcNeighborhood::ShowDebugDisplay>()},
    {"cTSWinProcNeighborhoodUCP_Constructor", 0x749a7c, 32, 0xd2ec2b64,
     const_cast<uint8_t *>(&cTSWinProcNeighborhoodUCP_Constructor)},
    {"cTSWinProcNeighborhoodUCP_Destructor", 0x749b5f, 32, 0x57a090b2,
     const_cast<uint8_t *>(&cTSWinProcNeighborhoodUCP_Destructor)},
    {"cTSWinProcNeighborhoodUCP_DeletingDestructor", 0x749c10, 31, 0xe3a796a2,
     reinterpret_cast<void *>(&Panel::DeletingDestructor)},
    {"cTSWinProcNeighborhoodUCP_QueryInterface", 0x74b272, 32, 0x7da8cbcf,
     reinterpret_cast<void *>(&Panel::QueryInterface)},
    {"cTSWinProcNeighborhoodUCP_OnGenMessage5", 0x74b9f8, 32, 0x39f61e82, reinterpret_cast<void *>(&Panel::OnGenMessage5)},
    {"cTSWinProcNeighborhoodUCP_OnGenMessage6", 0x74c0b2, 32, 0x968ecca6, reinterpret_cast<void *>(&Panel::OnGenMessage6)},
    {"cTSWinProcNeighborhoodUCP_OnGenMessage3", 0x74c1e6, 32, 0x660827f6, reinterpret_cast<void *>(&Panel::OnGenMessage3)},
    {"cTSWinProcNeighborhoodUCP_OnCommand", 0x74c071, 32, 0xbefdb910, reinterpret_cast<void *>(&Panel::OnCommand)},
    {"cTSWinProcNeighborhoodUCP_OnButtonClick", 0x74bbf2, 32, 0x240d39e7, reinterpret_cast<void *>(&Panel::OnButtonClick)},
    {"cTSWinProcNeighborhoodUCP_OnButtonHeld", 0x74beb7, 32, 0x07e00342, reinterpret_cast<void *>(&Panel::OnButtonHeld)},
    {"cTSWinProcNeighborhoodUCP_SetMode", 0x74b2bf, 32, 0x29ac7d58, reinterpret_cast<void *>(&Panel::SetMode)},
    {"cTSWinProcNeighborhoodUCP_Show", 0x74b8a6, 18, 0x49d5c642, reinterpret_cast<void *>(&Panel::Show)},
    {"cTSWinProcNeighborhoodUCP_Hide", 0x74a545, 16, 0x9cebb28e, reinterpret_cast<void *>(&Panel::Hide)},
    {"cTSWinProcNeighborhoodUCP_DoMessage", 0x74a029, 32, 0x9ac9e0bd, reinterpret_cast<void *>(&Panel::DoMessage)},
    {"cTSWinProcNeighborhoodUCP_LoadPage", 0x749ea0, 32, 0xd57ea0a4, MemberAddress<&cTSWinProcNeighborhoodUCP::LoadPage>()},
    {"cTSWinProcNeighborhoodUCP_TellDecorating", 0x74b545, 32, 0x934dffb0,
     MemberAddress<&cTSWinProcNeighborhoodUCP::TellDecorating>()},
    {"cTSWinProcNeighborhoodUCP_OnNeighborhoodEntered", 0x74a7f9, 32, 0x2a1e7290,
     MemberAddress<&cTSWinProcNeighborhoodUCP::OnNeighborhoodEntered>()},
    {"cTSWinProcNeighborhoodUCP_OfferNeighborhood", 0x749c2f, 32, 0xf52cd5a5,
     MemberAddress<&cTSWinProcNeighborhoodUCP::OfferNeighborhood>()},
    {"cTSWinProcNeighborhoodUCP_AskToAdd", 0x74b003, 32, 0x3167f313, MemberAddress<&cTSWinProcNeighborhoodUCP::AskToAdd>()},
    {"cTSWinProcNeighborhoodUCP_AnnounceInstalledPack", 0x74b601, 32, 0x69955b53,
     MemberAddress<&cTSWinProcNeighborhoodUCP::AnnounceInstalledPack>()},
    {"cTSWinProcNeighborhoodUCP_RemindOfUnusedPacks", 0x74a555, 32, 0xc8e3b725,
     MemberAddress<&cTSWinProcNeighborhoodUCP::RemindOfUnusedPacks>()},
    {"visited_neighborhoods_Change", 0x74a731, 32, 0xb74eb7c7, reinterpret_cast<void *>(&visited_neighborhoods::Change)},
    {"visited_neighborhoods_Has", 0x74b8b8, 32, 0x0b1aa811, reinterpret_cast<void *>(&visited_neighborhoods::Has)},
    {"cTSGenericDialogWinProc_Create", 0x742995, 32, 0x527c5439,
     reinterpret_cast<void *>(&nTSUI::cTSGenericDialogWinProc::Create)},
    {"cTSGenericDialogWinProc_Release", 0x743f73, 26, 0x1c706656, reinterpret_cast<void *>(&Dialog::Release)},
    {"cTSGenericDialogWinProc_DoWinProcMessage", 0x742bea, 32, 0x8b26f9ff,
     reinterpret_cast<void *>(&Dialog::DoWinProcMessage)},
    {"cGZWinDebugDisplay_SetGrowsUp", 0x934f3f, 13, 0xdc370a20, reinterpret_cast<void *>(&Debug::SetGrowsUp)},
    {"cGZWinDebugDisplay_SetGraphWidth", 0x934f4c, 13, 0xe3dd52d5, reinterpret_cast<void *>(&Debug::SetGraphWidth)},
    {"cGZWinDebugDisplay_SetFontName", 0x934f13, 22, 0x418abf4a, reinterpret_cast<void *>(&Debug::SetFontName)},
};
REGISTER_HOOKS(kHooks);

} // namespace
