#include "hook/hooks.h"
#include "ui/cTSWinProcMotiveBar.h"

#pragma comment(linker, "/include:??0cTSWinProcMotiveBar@@QAE@XZ")

// A bar of the motives panel: with its constructor and factory every object carries our tables.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcMotiveBar_ctor", 0x6225f6, 32, 0xd80bcc2c, const_cast<uint8_t *>(&cTSWinProcMotiveBar_Constructor)},
    {"cTSWinProcMotiveBar_Create", 0x622bae, 32, 0xe3dd593d, reinterpret_cast<void *>(&cTSWinProcMotiveBar::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
