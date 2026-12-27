#include "hook/hooks.h"
#include "ui/cTSWinProcNeighborhoodSubPanel.h"

namespace {

using A = cTSWinProcNeighborhoodSubPanelAdapters;

// The base of the neighbourhood panel's pages. The game's pages have its constructor and destructor inlined; the rest of its
// slots are folded bodies, overridden in our table and not hooked.
const HookSpec kHooks[] = {
    {"cTSWinProcNeighborhoodSubPanel_QueryInterface", 0x74b235, 32, 0x1e1b5289,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcNeighborhoodSubPanel_SetShown", 0x74b5d7, 32, 0xd5a501dc, reinterpret_cast<void *>(&A::SetShown)},
    {"cTSWinProcNeighborhoodSubPanel_IsShown", 0x74a71f, 18, 0xdca50d6e, reinterpret_cast<void *>(&A::IsShown)},
};
REGISTER_HOOKS(kHooks);

} // namespace
