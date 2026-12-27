#include "hook/hooks.h"
#include "ui/cTSUINotificationService.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUINotificationService_Construct", 0x6c22cc, 32, 0xc8cffd47, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::Construct)},
    {"cTSUINotificationService_Destruct", 0x6c235f, 32, 0xf41f19c7, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::Destruct)},
    {"cTSUINotificationService_DeletingDestruct", 0x6c23b1, 31, 0x22c6e29d, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::DeletingDestruct)},
    {"cTSUINotificationService_QueryInterface", 0x6c262e, 32, 0xbc2aad6e, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::QueryInterface)},
    {"cTSUINotificationService_Init", 0x6c24de, 32, 0x5acbff18, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::Init)},
    {"cTSUINotificationService_Shutdown", 0x6c281e, 32, 0x552e5eb2, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::Shutdown)},
    {"cTSUINotificationService_OnTick", 0x6c261d, 17, 0xebdd8312, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::OnTick)},
    {"cTSUINotificationService_CreateTextNotification", 0x6c2755, 32, 0x620203d9,
     reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::CreateTextNotification)},
    {"cTSUINotificationService_UpdateTextNotification", 0x6c2534, 32, 0x21b2dee4, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::UpdateTextNotification)},
    {"cTSUINotificationService_SetNotificationPair", 0x6c2688, 32, 0xa5687224, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::SetNotificationPair)},
    {"cTSUINotificationService_SetNotificationTimeout", 0x6c26fd, 32, 0xc69abf1e, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::SetNotificationTimeout)},
    {"cTSUINotificationService_SetNotificationPriority", 0x6c26b4, 32, 0xc69abf1e, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::SetNotificationPriority)},
    {"cTSUINotificationService_DismissNotification", 0x6c248a, 17, 0x52695aa2, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::DismissNotification)},
    {"cTSUINotificationService_ClearNotifications", 0x6c267b, 13, 0x335ad20a, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::ClearNotifications)},
    {"cTSUINotificationService_SetNotificationsVisible", 0x6c2746, 15, 0x392742b3, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::SetNotificationsVisible)},
    {"cTSUINotificationService_DoMessage", 0x6c23d0, 32, 0xfa9d17fc, reinterpret_cast<void *>(&cTSUINotificationServiceAdapters::DoMessage)},
    {"cTSUINotificationService_Create", 0x6c249b, 32, 0x4b2221f3,
     reinterpret_cast<void *>(&cTSUINotificationService::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
