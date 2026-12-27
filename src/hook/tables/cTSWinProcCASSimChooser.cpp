#include "hook/hooks.h"
#include "ui/cTSWinProcCASSimChooser.h"
#include "ui/cTSWinProcCASSimChooserHead.h"
#include "ui/cTSWinProcRequiredText.h"

namespace {

using C = cTSWinProcCASSimChooserAdapters;
using H = cTSWinProcCASSimChooserHeadAdapters;
using R = cTSWinProcRequiredTextAdapters;

const HookSpec kHooks[] = {
    {"cTSWinProcCASSimChooser_cTSWinProcCASSimChooser", 0x606888, 32, 0x23c644a9,
     const_cast<uint8_t *>(&cTSWinProcCASSimChooser_Constructor)},
    {"cTSWinProcCASSimChooser_Destruct", 0x6069f7, 32, 0x53920aa5,
     const_cast<uint8_t *>(&cTSWinProcCASSimChooser_Destructor)},
    {"cTSWinProcCASSimChooser_vf5", 0x606b27, 31, 0x4f8c0b6f, reinterpret_cast<void *>(&C::DeletingDestructor)},
    {"cTSWinProcCASSimChooser_Create", 0x606c95, 32, 0x5f2deacc,
     reinterpret_cast<void *>(&cTSWinProcCASSimChooser::Create)},
    {"cTSWinProcCASSimChooser_QueryInterface", 0x606d8f, 32, 0xa450f275, reinterpret_cast<void *>(&C::QueryInterface)},
    {"cTSWinProcCASSimChooser_vf6", 0x607abf, 32, 0x1f84a72a, reinterpret_cast<void *>(&C::OnGenMessage5)},
    {"cTSWinProcCASSimChooser_vf7", 0x608201, 32, 0x5bfa1a59, reinterpret_cast<void *>(&C::OnGenMessage6)},
    {"cTSWinProcCASSimChooser_vf13", 0x60817f, 32, 0x7e8022d2, reinterpret_cast<void *>(&C::OnCommand)},
    {"cTSWinProcCASSimChooser_vf25", 0x6074d5, 32, 0x81b0b90b, reinterpret_cast<void *>(&C::SelectSim)},
    {"cTSWinProcCASSimChooser_vf8_4", 0x6079da, 18, 0x08d02b14, reinterpret_cast<void *>(&C::Show)},
    {"cTSWinProcCASSimChooser_vf8_5", 0x606d1b, 32, 0x1c2b7804, reinterpret_cast<void *>(&C::Hide)},
    {"cTSWinProcCASSimChooser_vf8_6", 0x607376, 32, 0x775a8622, reinterpret_cast<void *>(&C::Layout)},
    {"cTSWinProcCASSimChooser_Update", 0x606e44, 32, 0x7d95e0dc, reinterpret_cast<void *>(&C::Update)},
    {"cTSWinProcCASSimChooser_DestroyHeadCell", 0x6069a8, 32, 0x987ce91c,
     reinterpret_cast<void *>(&C::DestroyHeadCell)},
    {"cTSWinProcCASSimChooserHead_cTSWinProcCASSimChooserHead", 0x6068f5, 32, 0xd791d13c,
     const_cast<uint8_t *>(&cTSWinProcCASSimChooserHead_Constructor)},
    {"cTSWinProcCASSimChooserHead_Destruct", 0x606a8f, 32, 0x53920aa5,
     const_cast<uint8_t *>(&cTSWinProcCASSimChooserHead_Destructor)},
    {"cTSWinProcCASSimChooserHead_vf5", 0x606b46, 31, 0x9341c2ac, reinterpret_cast<void *>(&H::DeletingDestructor)},
    {"cTSWinProcCASSimChooserHead_Create", 0x606cd2, 32, 0x21e714c9,
     reinterpret_cast<void *>(&cTSWinProcCASSimChooserHead::Create)},
    {"cTSWinProcCASSimChooserHead_QueryInterface", 0x606dde, 32, 0xacc6960e,
     reinterpret_cast<void *>(&H::QueryInterface)},
    {"cTSWinProcCASSimChooserHead_vf6", 0x607b89, 32, 0xc1b25155, reinterpret_cast<void *>(&H::OnGenMessage5)},
    {"cTSWinProcCASSimChooserHead_vf7", 0x60822e, 32, 0x4f9c7ff5, reinterpret_cast<void *>(&H::OnGenMessage6)},
    {"cTSWinProcCASSimChooserHead_vf25", 0x607c84, 32, 0x2bf6620a, reinterpret_cast<void *>(&H::OnButtonClick)},
    {"cTSWinProcCASSimChooserHead_vf8_3", 0x60754b, 32, 0x71b1b0c7, reinterpret_cast<void *>(&H::SetSim)},
    {"cTSWinProcCASSimChooserHead_vf8_6", 0x60796c, 32, 0xc646623a, reinterpret_cast<void *>(&H::SetSelected)},
    {"cTSWinProcCASSimChooserHead_vf8_7", 0x6079ec, 32, 0x02bcf0c7, reinterpret_cast<void *>(&H::ShowMenu)},
    {"cTSWinProcCASSimChooserHead_DoMessage", 0x606b65, 32, 0xe1795c62, reinterpret_cast<void *>(&H::DoMessage)},
    {"cTSWinProcRequiredText_cTSWinProcRequiredText", 0x626e90, 32, 0x341d391c,
     const_cast<uint8_t *>(&cTSWinProcRequiredText_Constructor)},
    {"cTSWinProcRequiredText_Destruct", 0x626f0f, 32, 0xb4d9e4e7,
     const_cast<uint8_t *>(&cTSWinProcRequiredText_Destructor)},
    {"cTSWinProcRequiredText_vf5", 0x626f91, 31, 0x555b76ea, reinterpret_cast<void *>(&R::DeletingDestructor)},
    {"cTSWinProcRequiredText_Create", 0x62743a, 32, 0xb0b86f04,
     reinterpret_cast<void *>(&cTSWinProcRequiredText::Create)},
    {"cTSWinProcRequiredText_QueryInterface", 0x6274f5, 32, 0x63c05dfe, reinterpret_cast<void *>(&R::QueryInterface)},
    {"cTSWinProcRequiredText_vf3", 0x6270c2, 32, 0xfffcfb99, reinterpret_cast<void *>(&R::DoWinProcMessage)},
    {"cTSWinProcRequiredText_vf6", 0x627602, 32, 0x66c13545, reinterpret_cast<void *>(&R::OnGenMessage5)},
    {"cTSWinProcRequiredText_vf7", 0x6277e4, 32, 0xb1408a91, reinterpret_cast<void *>(&R::OnGenMessage6)},
    {"cTSWinProcRequiredText_vf8_3", 0x627588, 17, 0x241f2f15, reinterpret_cast<void *>(&R::SetBlinkTimes)},
    {"cTSWinProcRequiredText_vf8_4", 0x627542, 32, 0x0ddaaed6, reinterpret_cast<void *>(&R::ShowHint)},
    {"cTSWinProcRequiredText_vf8_5", 0x62747d, 32, 0x979f192a, reinterpret_cast<void *>(&R::GetText)},
    {"cTSWinProcRequiredText_vf8_6", 0x627599, 32, 0x24cfbe22, reinterpret_cast<void *>(&R::SetText)},
    {"cTSWinProcRequiredText_vf8_7", 0x6274a6, 32, 0xb2cda64c, reinterpret_cast<void *>(&R::QueryEdit)},
    {"cTSWinProcRequiredText_vf8_8", 0x6274c6, 32, 0x70545512, reinterpret_cast<void *>(&R::HasText)},
    {"cTSWinProcRequiredText_vf8_10", 0x6275fd, 5, 0x96ba26cd, reinterpret_cast<void *>(&R::TakeFocus)},
    {"cTSWinProcRequiredText_vf12_3", 0x626fb0, 32, 0x8588dd16, reinterpret_cast<void *>(&R::FilterMessage)},
};
REGISTER_HOOKS(kHooks);

} // namespace
