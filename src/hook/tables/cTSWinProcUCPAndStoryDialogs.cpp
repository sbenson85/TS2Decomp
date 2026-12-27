#include "hook/hooks.h"
#include "ui/cTSWinProcNameSongDialog.h"
#include "ui/cTSWinProcUCP.h"
#include "ui/cTSWinProcWriteNovelDialog.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcUCP_Create", 0x672620, 32, 0x5292481c, reinterpret_cast<void *>(&cTSWinProcUCP::Create)},
    {"cTSWinProcNameSongDialog_Create", 0x716210, 32, 0x4c824db4,
     reinterpret_cast<void *>(&cTSWinProcNameSongDialog::Create)},
    {"cTSWinProcWriteNovelDialog_Create", 0x716faf, 32, 0xb52fb002,
     reinterpret_cast<void *>(&cTSWinProcWriteNovelDialog::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
