// The int2 parameter event (src/gz/cVectorEvent.h): cVectorEvent<cVector<2, long>> 0xda226c. The hooked slots against the
// originals and our class against the game's table (tests/param_event_slots.h; the floats' are tests/gz_float_events.cpp).
#include "param_event_slots.h"

#include "gz/cVectorEvent.h"

#include <new>

namespace {

using namespace nGZEvent;

template <class F> void *Adapter(F fn) { return reinterpret_cast<void *>(fn); }

const paramevent::Spec kVector = {
    "cVectorEvent<cVector<2, long>>", cVectorEvent::kGameVTable, sizeof(cVectorEvent),
    {0x1a8b92, 0x1a8cf0, 0x1a8cf0, 0x1a93c2, 0x1a8d4a, 0x1a9200, 0x1a8d31},
    {Adapter(&cVectorEventAdapters::DeletingDestructor), nullptr, nullptr, Adapter(&cVectorEventAdapters::EventType),
     nullptr, nullptr, Adapter(&cVectorEventAdapters::CloneInto)},
    [](void *memory) -> cIEventHeader * { return ::new (memory) cVectorEvent(0, 0); }};

} // namespace

DIFF_TEST(cVectorEvent_GameSlots, 0x1a93c2) { paramevent::GameSlots(ctx, kVector, 0x1a93c2); }
DIFF_TEST(cVectorEvent_OurSlots, 0x1a8b92) { paramevent::OurSlots(ctx, kVector, 0x1a8b92); }
