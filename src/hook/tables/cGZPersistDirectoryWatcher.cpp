// cGZPersistDirectoryWatcher (COM class 0xe953da68, vtable 0xe61184).
// Folded cross-family slots (0x148fb0 AddRef, 0x151920 Release, 0x147770 GetWatchFlags, 0x144910 Init,
// 0x3bdc80 SetUserData, 0x15f390 GetNotifyFilter) are implemented natively in cGZPersistDirectoryWatcher's
// compiler-emitted vtable and never hooked here.
#include "gz/cGZPersistDirectoryWatcher.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZPersistDirectoryWatcher_Create", 0x9c15c0, 32, 0xbec582e6,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcherAdapters::Create)},
    {"cGZPersistDirectoryWatcher_QueryInterface", 0x9c16a0, 32, 0x7817bd42,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcherAdapters::QueryInterface)},
    {"cGZPersistDirectoryWatcher_Shutdown", 0x9c1930, 32, 0xba9eaf60,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcherAdapters::Shutdown)},
    {"cGZPersistDirectoryWatcher_Start", 0x9c1970, 32, 0x4f5c8cb5,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcherAdapters::Start)},
    {"cGZPersistDirectoryWatcher_Stop", 0x9c19f0, 32, 0xe0e0bab1,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcherAdapters::Stop)},
    {"cGZPersistDirectoryWatcher_SetTarget", 0x9c1900, 32, 0x4faa251d,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcherAdapters::SetTarget)},
    {"cGZPersistDirectoryWatcher_SetDirectory", 0x9c18b0, 32, 0xe3367413,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcherAdapters::SetDirectory)},
    {"cGZPersistDirectoryWatcher_IsRunning", 0x9c1690, 6, 0x7b76e953,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcherAdapters::IsRunning)},
    {"cGZPersistDirectoryWatcher_GetDirectory", 0x9c15a0, 22, 0xdaa7290b,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcherAdapters::GetDirectory)},
    {"cGZPersistDirectoryWatcher_DeletingDestruct", 0x9c14b0, 32, 0x0d17a564,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcherAdapters::DeletingDestruct)},
    {"cGZPersistDirectoryWatcher_PostChangeNotification", 0x9c16d0, 32, 0x04f881df,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcherAdapters::PostChangeNotification)}, // eax-ignored: the thread, its only caller, reads no answer
    {"cGZPersistDirectoryWatcher_WatchThreadProc", 0x9c1a90, 32, 0x6dc48509,
     reinterpret_cast<void *>(&cGZPersistDirectoryWatcher::WatchThreadProc)},
};
REGISTER_HOOKS(kHooks);

} // namespace
