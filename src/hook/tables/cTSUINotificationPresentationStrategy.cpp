#include "hook/hooks.h"
#include "ui/cTSUINotificationPresentationStrategy.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUINotificationPresentationStrategy_Construct", 0x7acd01, 24, 0x1f83d7c0, reinterpret_cast<void *>(&cTSUINotificationPresentationStrategyAdapters::Construct)},
    {"cTSUINotificationPresentationStrategy_Destruct", 0x7acd19, 7, 0x1d25fb8d, reinterpret_cast<void *>(&cTSUINotificationPresentationStrategyAdapters::Destruct)},
    {"cTSUINotificationPresentationStrategy_QueryInterface", 0x7acd3f, 32, 0x7765f31d, reinterpret_cast<void *>(&cTSUINotificationPresentationStrategyAdapters::QueryInterface)},
};
REGISTER_HOOKS(kHooks);

} // namespace
