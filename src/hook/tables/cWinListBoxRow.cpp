#include "hook/hooks.h"
#include "ui/cWinListBoxRow.h"

#include <cstdint>
#include <new>

namespace {

struct cWinListBoxRowAdapters {
    static cWinListBoxRow *__fastcall Construct(void *memory, void *, uint32_t rowParam)
    {
        return ::new (memory) cWinListBoxRow(rowParam);
    }
    static void __fastcall CellDestruct(cWinListBoxRow::Cell *self, void *) { self->~Cell(); }
};

// cTSWinListBox (still original) directly calls cWinListBoxRow::cWinListBoxRow (0xb670a0) and
// cWinListBoxRow::Cell::~Cell (0xb675e0). Hooking Construct ensures no live object carries the
// original vtable (0xe88ae8), so the destructor, GetVisualState, and all own virtuals are in
// effect through Construct and trapped in src/hook/trap_table.cpp.
const HookSpec kHooks[] = {
    {"cWinListBoxRow_Construct", 0xb670a0, 32, 0xff7c0346, reinterpret_cast<void *>(&cWinListBoxRowAdapters::Construct)},
    {"cWinListBoxRow_Cell_Destruct", 0xb675e0, 32, 0x8b9f4e28,
     reinterpret_cast<void *>(&cWinListBoxRowAdapters::CellDestruct)},
};

REGISTER_HOOKS(kHooks);

} // namespace
