#include "hook/hooks.h"
#include "ui/cTSWinProcGradientFillBar.h"

#pragma comment(linker, "/include:??0cTSWinProcGradientFillBar@@QAE@XZ")

// The bar that shows its value by its colour: with its constructor and factory every object carries our tables.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcGradientFillBar_ctor", 0x625889, 32, 0x1a888752, const_cast<uint8_t *>(&cTSWinProcGradientFillBar_Constructor)},
    {"cTSWinProcGradientFillBar_Create", 0x625aeb, 32, 0x7cda39a2,
     reinterpret_cast<void *>(&cTSWinProcGradientFillBar::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
