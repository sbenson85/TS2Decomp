#include "rz/cRZThreadSignal.h"

#include "game/import_slots.h"

#include <new>
#define NOMINMAX
#include <windows.h>

// Our vtable under a C name (cRZThreadSignal::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cRZThreadSignal_vftable=??_7cRZThreadSignal@@6B@")
// The constructors and destructors under C names, for their hook rows (the header).
#pragma comment(linker, "/alternatename:_cRZThreadSignalState_Constructor=??0cRZThreadSignalState@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZThreadSignalState_Destructor=??1cRZThreadSignalState@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZThreadSignal_Constructor=??0cRZThreadSignal@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cRZThreadSignal_Destructor=??1cRZThreadSignal@@UAE@XZ")

namespace {
// The game's own import slots, so a harness that fakes imports sees the same call on both sides.
constexpr IatSlot kCreateEventSlot = &ts2_rva_d9a244, kCloseHandleSlot = &ts2_rva_d9a17c;
} // namespace

cRZThreadSignalState::cRZThreadSignalState() : mManualReset(0)
{
    mEvent = nullptr;
}

cRZThreadSignalState::~cRZThreadSignalState() = default;

cRZThreadSignal::cRZThreadSignal(uint32_t manualReset) : mState(nullptr)
{
    mState = new cRZThreadSignalState;
    mState->mManualReset = manualReset;
    mState->mEvent = ImportSlot<decltype(&::CreateEventA), kCreateEventSlot>()(nullptr, manualReset != 0, FALSE, nullptr);
}

cRZThreadSignal::~cRZThreadSignal()
{
    ImportSlot<decltype(&::CloseHandle), kCloseHandleSlot>()(mState->mEvent);
    delete mState;
}

cRZThreadSignal *__fastcall cRZThreadSignalAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cRZThreadSignal::~cRZThreadSignal();
    if (flags & 1) ::operator delete(self, sizeof(cRZThreadSignal));
    return self;
}
