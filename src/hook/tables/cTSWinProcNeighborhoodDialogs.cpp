#include "hook/hooks.h"
#include "ui/cTSWinProcNeighborhoodCreateNeighborhood.h"
#include "ui/cTSWinProcNeighborhoodMainMenu.h"

// The constructor is an alias of the compiler's name (cTSWinProcNeighborhoodMainMenu.size.cpp), so its object has to come
// into the link.
#pragma comment(linker, "/include:??0cTSWinProcNeighborhoodMainMenu@@QAE@XZ")

namespace {

// Lane 261223zh: the neighbourhood chooser and the dialog that adds one. Our constructors give the objects our tables, so
// the rest of the classes needs no hooks; the cells are only made by the chooser.
const HookSpec kHooks[] = {
    {"cTSWinProcNeighborhoodMainMenu_Constructor", 0x766450, 32, 0xfce73a69,
     const_cast<uint8_t *>(&cTSWinProcNeighborhoodMainMenu_Constructor)},
    {"cTSWinProcNeighborhoodMainMenu_ComesBefore", 0x7668ae, 32, 0xbedbce6d,
     reinterpret_cast<void *>(&cTSWinProcNeighborhoodMainMenu::ComesBefore)},
    {"cTSWinProcNeighborhoodCreateNeighborhood_Create", 0x6c9bcb, 32, 0x86922034,
     reinterpret_cast<void *>(&cTSWinProcNeighborhoodCreateNeighborhood::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
