#include "hook/hooks.h"
#include "ui/cTSWinProcStepFillBar.h"

#pragma comment(linker, "/include:??0cTSWinProcStepFillBar@@QAE@XZ")

// The bar that shows a value in steps: with its constructor and factory every object carries our tables. The scaling of a
// value from one range to another is a free function that the game's other bars, sliders and preview dialogs call.
namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcStepFillBar_ctor", 0x623f89, 32, 0x2305d436, const_cast<uint8_t *>(&cTSWinProcStepFillBar_Constructor)},
    {"cTSWinProcStepFillBar_Create", 0x6245b8, 32, 0x8728e001, reinterpret_cast<void *>(&cTSWinProcStepFillBar::Create)},
    {"ScaleBetweenRanges", 0x624359, 32, 0x0eb16dc7, reinterpret_cast<void *>(&ScaleBetweenRanges)},
};
REGISTER_HOOKS(kHooks);

} // namespace
