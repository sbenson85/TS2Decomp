#include "hook/hooks.h"
#include "rz/ServiceGetters.h"
#include "ui/cTSWinNotification.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinNotification_Construct", 0x7acdd4, 32, 0x38c920f2, reinterpret_cast<void *>(&cTSWinNotificationAdapters::Construct)},
    {"cTSWinNotification_Destruct", 0x7acea7, 32, 0x111f21cb, reinterpret_cast<void *>(&cTSWinNotificationAdapters::Destruct)},
    {"cTSWinNotification_QueryInterface", 0x7ad0af, 32, 0x31393f74, reinterpret_cast<void *>(&cTSWinNotificationAdapters::QueryInterface)},
    {"cTSWinNotification_Activate", 0x7ad01d, 32, 0xf40f0c54, reinterpret_cast<void *>(&cTSWinNotificationAdapters::Activate)},
    {"cTSWinNotification_Teardown", 0x7ad1bb, 24, 0xba64a10b, reinterpret_cast<void *>(&cTSWinNotificationAdapters::Teardown)},
    {"cTSWinNotification_OnTick", 0x7ad013, 10, 0x5c14a02c, reinterpret_cast<void *>(&cTSWinNotificationAdapters::OnTick)},
    {"cTSWinNotification_StartNext", 0x7ad1d3, 32, 0x19af6a37, reinterpret_cast<void *>(&cTSWinNotificationAdapters::StartNext)},
    {"cTSWinNotification_Enqueue", 0x7acefa, 32, 0x72464f7d, reinterpret_cast<void *>(&cTSWinNotificationAdapters::Enqueue)},
    {"cTSWinNotification_CheckTimeout", 0x7ad098, 23, 0xfd9e6020, reinterpret_cast<void *>(&cTSWinNotificationAdapters::CheckTimeout)},
    {"cTSWinNotification_SetPair", 0x7ad1a6, 21, 0xe85ecc69, reinterpret_cast<void *>(&cTSWinNotificationAdapters::SetPair)},
    {"QueryTimerServiceInto", 0x5c222a, 32, 0x4377ea94, reinterpret_cast<void *>(&QueryServiceInto<0x68e9565a, 0x48e9562e>)},
};
REGISTER_HOOKS(kHooks);

} // namespace
