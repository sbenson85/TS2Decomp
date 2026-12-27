#include "hook/hooks.h"
#include "ui/cGZWinFolders.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinFolders_Create", 0x92f640, 25, 0xbabe75d1, reinterpret_cast<void *>(&cGZWinFolders::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
