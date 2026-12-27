#include "hook/hooks.h"
#include "ui/cTSUIMultiButton.h"
#include "ui/cTSWinProcBaseDialog.h"
#include "ui/cTSWinProcSeasonSequenceUIDialog.h"
#include "ui/cTSWinProcNeighborhoodName.h"

namespace {

using NameAdapters = cTSWinProcNeighborhoodNameAdapters;
using SeasonAdapters = cTSWinProcSeasonSequenceUIDialogAdapters;

// The name bar (its slot 13 is a body folded with cITSWinProcFamilyUCP's, 0x5d6cc9: only our table's), the season dialog
// (slot 5 of its +0x18 face, 0x7d8120, is 4 bytes: only our table's too), and the two functions of that one's base and of
// its buttons that no other class of ours calls yet.
const HookSpec kHooks[] = {
    {"cTSWinProcNeighborhoodName_Constructor", 0x78c7f0, 32, 0xf694f1b3,
     const_cast<uint8_t *>(&cTSWinProcNeighborhoodName_Constructor)},
    {"cTSWinProcNeighborhoodName_Destructor", 0x78c8b2, 32, 0x6393946b,
     const_cast<uint8_t *>(&cTSWinProcNeighborhoodName_Destructor)},
    {"cTSWinProcNeighborhoodName_DeletingDestructor", 0x78c914, 31, 0xd886717c,
     reinterpret_cast<void *>(&NameAdapters::DeletingDestructor)},
    {"cTSWinProcNeighborhoodName_QueryInterface", 0x78caf2, 32, 0x1bcf0242,
     reinterpret_cast<void *>(&NameAdapters::QueryInterface)},
    {"cTSWinProcNeighborhoodName_OnGenMessage5", 0x78d1f7, 32, 0x406f973c,
     reinterpret_cast<void *>(&NameAdapters::OnGenMessage5)},
    {"cTSWinProcNeighborhoodName_OnGenMessage6", 0x78d516, 32, 0x99b415f7,
     reinterpret_cast<void *>(&NameAdapters::OnGenMessage6)},
    {"cTSWinProcNeighborhoodName_OnButtonClick", 0x78d3c4, 32, 0x4b3d876d,
     reinterpret_cast<void *>(&NameAdapters::OnButtonClick)},
    {"cTSWinProcNeighborhoodName_OpenChooser", 0x78ce89, 32, 0xc2db2e8c,
     reinterpret_cast<void *>(&NameAdapters::OpenChooser)},
    {"cTSWinProcNeighborhoodName_DoMessage", 0x78c9dd, 32, 0xf7a47231,
     reinterpret_cast<void *>(&NameAdapters::DoMessage)},
    {"cTSWinProcNeighborhoodName_MeasureSpace", 0x78c933, 32, 0x135c92c3,
     MemberAddress<&cTSWinProcNeighborhoodName::MeasureSpace>()},
    {"cTSWinProcNeighborhoodName_ShowName", 0x78cb3f, 32, 0xab0e5c4a,
     MemberAddress<&cTSWinProcNeighborhoodName::ShowName>()},
    {"cTSWinProcSeasonSequenceUIDialog_Constructor", 0x7d7fb6, 32, 0x80bc4261,
     const_cast<uint8_t *>(&cTSWinProcSeasonSequenceUIDialog_Constructor)},
    {"cTSWinProcSeasonSequenceUIDialog_Destructor", 0x7d8033, 32, 0x8b3b735e,
     const_cast<uint8_t *>(&cTSWinProcSeasonSequenceUIDialog_Destructor)},
    {"cTSWinProcSeasonSequenceUIDialog_DeletingDestructor", 0x7d809f, 31, 0x52aec1f9,
     reinterpret_cast<void *>(&SeasonAdapters::DeletingDestructor)},
    {"cTSWinProcSeasonSequenceUIDialog_QueryInterface", 0x7d8448, 32, 0xb0c716e0,
     reinterpret_cast<void *>(&SeasonAdapters::QueryInterface)},
    {"cTSWinProcSeasonSequenceUIDialog_OnGenMessage5", 0x7d8517, 32, 0xefbade59,
     reinterpret_cast<void *>(&SeasonAdapters::OnGenMessage5)},
    {"cTSWinProcSeasonSequenceUIDialog_OnGenMessage6", 0x7d8687, 32, 0x483be264,
     reinterpret_cast<void *>(&SeasonAdapters::OnGenMessage6)},
    {"cTSWinProcSeasonSequenceUIDialog_GetScriptInstance", 0x7d818a, 6, 0xb9a81f35,
     reinterpret_cast<void *>(&SeasonAdapters::GetScriptInstance)},
    {"cTSWinProcSeasonSequenceUIDialog_OnCommandId", 0x7d8261, 32, 0x9ba79da9,
     reinterpret_cast<void *>(&SeasonAdapters::OnCommandId)},
    {"cTSWinProcSeasonSequenceUIDialog_OnCommandA", 0x7d8291, 32, 0xaaf15132,
     reinterpret_cast<void *>(&SeasonAdapters::OnCommandA)},
    {"cTSWinProcSeasonSequenceUIDialog_Init", 0x7d8256, 11, 0xd72481a1,
     reinterpret_cast<void *>(&SeasonAdapters::Init)},
    {"cTSWinProcSeasonSequenceUIDialog_Show", 0x7d84fc, 27, 0x2512678a,
     reinterpret_cast<void *>(&SeasonAdapters::Show)},
    {"cTSWinProcSeasonSequenceUIDialog_CurrentNeighborhood", 0x7d80be, 32, 0x67809c8a,
     reinterpret_cast<void *>(&cTSWinProcSeasonSequenceUIDialog::CurrentNeighborhood)},
    {"cTSWinProcSeasonSequenceUIDialog_ShowStoredOrder", 0x7d8190, 32, 0x1f947064,
     MemberAddress<&cTSWinProcSeasonSequenceUIDialog::ShowStoredOrder>()},
    {"cTSWinProcSeasonSequenceUIDialog_SetSeason", 0x7d84cd, 32, 0x5462db9f,
     MemberAddress<&cTSWinProcSeasonSequenceUIDialog::SetSeason>()},
    {"cTSWinProcSeasonSequenceUIDialog_ShowChoice", 0x7d84a4, 32, 0x66f1bee9,
     MemberAddress<&cTSWinProcSeasonSequenceUIDialog::ShowChoice>()},
    {"cTSWinProcSeasonSequenceUIDialog_OnPlaceButton", 0x7d838e, 32, 0x50d0e86d,
     MemberAddress<&cTSWinProcSeasonSequenceUIDialog::OnPlaceButton>()},
    {"cTSWinProcSeasonSequenceUIDialog_OnChoiceButton", 0x7d8320, 32, 0x5d1a499d,
     MemberAddress<&cTSWinProcSeasonSequenceUIDialog::OnChoiceButton>()},
    {"cTSWinProcSeasonSequenceUIDialog_PlaceOfButton", 0x7d8124, 32, 0x40142a65,
     MemberAddress<&cTSWinProcSeasonSequenceUIDialog::PlaceOfButton>()},
    {"cTSWinProcSeasonSequenceUIDialog_SeasonOfButton", 0x7d8154, 32, 0x68bb03bc,
     MemberAddress<&cTSWinProcSeasonSequenceUIDialog::SeasonOfButton>()},
    {"cTSUISeasonMultiButton_AttachRange", 0x7dc8df, 22, 0x0fb90f7d,
     MemberAddress<&cTSUISeasonMultiButton::AttachRange>()},
    {"cTSWinProcBaseDialog_SetChildEnabled", 0x7b24b0, 32, 0x8c37bc19,
     MemberAddress<&cTSWinProcBaseDialog::SetChildEnabled>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
