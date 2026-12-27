#include "hook/hooks.h"
#include "ui/cTSUINotificationQueue.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUINotificationQueue_Create", 0x6c5dcd, 32, 0xcdc911ea, reinterpret_cast<void *>(&cTSUINotificationQueue::Create)},
    {"cTSUINotificationQueue_Construct", 0x6c5b20, 32, 0x3bab8e08, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::Construct)},
    {"cTSUINotificationQueue_Destruct", 0x6c5c45, 32, 0xc5117cd6, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::Destruct)},
    {"cTSUINotificationQueue_DeletingDestruct", 0x6c5d2f, 32, 0x0a40e3e7, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::DeletingDestruct)},
    {"cTSUINotificationQueue_QueryInterface", 0x6c5ebe, 32, 0x7206b9df, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::QueryInterface)},
    {"cTSUINotificationQueue_Start", 0x6c5e7c, 32, 0xf118dac3, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::Start)},
    {"cTSUINotificationQueue_Update", 0x6c63c4, 32, 0x201f568d, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::Update)},
    {"cTSUINotificationQueue_Stop", 0x6c63b4, 16, 0x050f6a3b, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::Stop)},
    {"cTSUINotificationQueue_AddNotification", 0x6c62cc, 32, 0x5e8a251e, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::AddNotification)},
    {"cTSUINotificationQueue_Dismiss", 0x6c5d64, 31, 0x7a59139a, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::Dismiss)},
    {"cTSUINotificationQueue_FindNotification", 0x6c5e51, 32, 0x733e426a, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::FindNotification)},
    {"cTSUINotificationQueue_Acknowledge", 0x6c5ea2, 28, 0x0a1d519c, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::Acknowledge)},
    {"cTSUINotificationQueue_Clear", 0x6c5f10, 32, 0x003e511c, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::Clear)},
    {"cTSUINotificationQueue_SetVisible", 0x6c61e7, 32, 0xd729992d, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::SetVisible)},
    {"cTSUINotificationQueue_AllocateId", 0x6c5e13, 32, 0xd4490cad, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::AllocateId)},
    {"cTSUINotificationQueue_Relayout", 0x6c604f, 32, 0x0a188890, reinterpret_cast<void *>(&cTSUINotificationQueueAdapters::Relayout)},
    {"LoadUIPropertyTable", 0x74392d, 32, 0x12a595b4, reinterpret_cast<void *>(&LoadUIPropertyTable)},
};
REGISTER_HOOKS(kHooks);

} // namespace
