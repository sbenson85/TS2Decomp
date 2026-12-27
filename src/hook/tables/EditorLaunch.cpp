#include "hook/hooks.h"
#include "ts/EditorLaunch.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSEffectCheat_OpenInEditor", 0xbc9c00, 32, 0x9a44127d, reinterpret_cast<void *>(&editor::OpenInEditor)},
    {"ShowFile", 0x1b14c5, 32, 0xaf1bb827, reinterpret_cast<void *>(&editor::ShowFile)},
    {"FindOnPath", 0x1b184b, 32, 0x662132a1, reinterpret_cast<void *>(&editor::FindOnPath)},
    {"SpawnProgram", 0x1b18c4, 32, 0x0743654e, reinterpret_cast<void *>(&editor::SpawnProgram)},
};
REGISTER_HOOKS(kHooks);

} // namespace
