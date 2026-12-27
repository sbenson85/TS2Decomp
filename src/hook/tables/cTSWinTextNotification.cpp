#include "hook/hooks.h"
#include "ui/cTSWinTextNotification.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinTextNotification_Create", 0x6c7633, 32, 0x1d2c112a, reinterpret_cast<void *>(&cTSWinTextNotification::Create)},
    {"cTSWinTextNotification_Construct", 0x6c72e8, 32, 0x290ae225, const_cast<uint8_t *>(&cTSWinTextNotification_Constructor)},
    {"cTSWinTextNotification_Destruct", 0x6c7393, 32, 0x70f08f43, const_cast<uint8_t *>(&cTSWinTextNotification_Destructor)},
    {"cTSWinTextNotification_DeletingDestruct", 0x6c7530, 32, 0x0938065a, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::DeletingDestruct)},
    {"cTSWinTextNotification_QueryInterface", 0x6c7ce8, 32, 0x54412805, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::QueryInterface)},
    {"cTSWinTextNotification_Teardown", 0x6c8654, 32, 0xbcf0232c, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::Teardown)},
    {"cTSWinTextNotification_OnMouseDown", 0x6c76ca, 10, 0xf693054d, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::OnMouseDown)},
    {"cTSWinTextNotification_OnCommand", 0x6c767c, 32, 0xa7e9a805, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::OnCommand)},
    {"cTSWinTextNotification_AsNotification", 0x6c755d, 15, 0xc77e6680, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::AsNotification)},
    {"cTSWinTextNotification_LoadLayout", 0x6c777b, 32, 0x0c1cbd02, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::LoadLayout)},
    {"cTSWinTextNotification_GetText", 0x6c772b, 32, 0x5f83e92b, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::GetText)},
    {"cTSWinTextNotification_SetContent", 0x6c7d49, 32, 0x93cddba0, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::SetContent)},
    {"cTSWinTextNotification_FocusObject", 0x6c756c, 32, 0x8613fa0b, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::FocusObject)},
    {"cTSWinTextNotification_TriggerActionTree", 0x7ad0fa, 32, 0x5bc7949d, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::TriggerActionTree)},
    {"cTSWinTextNotification_ConfigureThumbnail", 0x6c8556, 32, 0x24d6128e, reinterpret_cast<void *>(&cTSWinTextNotificationAdapters::ConfigureThumbnail)},
    {"ui_text_MeasureCharsFittingLines", 0x6c76d9, 32, 0x34f57802, reinterpret_cast<void *>(&ui_text::MeasureCharsFittingLines)},
};
REGISTER_HOOKS(kHooks);

} // namespace
