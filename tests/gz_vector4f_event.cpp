// nGZEvent::cVectorEvent<cVector<4, float>> (src/gz/cVector4fEvent.h): the hooked slots (1/2 0x258ca0, 3 0x269ba0,
// 6 0x25b130) against the originals and our class against the game's table 0xdb07d4, the folded slots 0x154eb0,
// 0x1559e0 and 0x1561d0 included (tests/param_event_slots.h).
#include "param_event_slots.h"

#include "gz/cVector4fEvent.h"

#include <new>

namespace {

using namespace nGZEvent;

template <class F> void *Adapter(F fn) { return reinterpret_cast<void *>(fn); }

const paramevent::Spec kVector4 = {
    "cVectorEvent<4>", cVector4fEvent::kGameVTable, sizeof(cVector4fEvent),
    {0x154eb0, 0x258ca0, 0x258ca0, 0x269ba0, 0x1559e0, 0x1561d0, 0x25b130},
    {nullptr, Adapter(&cVector4fEventAdapters::Assign), Adapter(&cVector4fEventAdapters::Assign),
     Adapter(&cVector4fEventAdapters::GetEventType), nullptr, nullptr, Adapter(&cVector4fEventAdapters::CloneInto)},
    [](void *memory) -> cIEventHeader * { return ::new (memory) cVector4fEvent(0.0f, 0.0f, 0.0f, 0.0f); }};

} // namespace

DIFF_TEST(cVector4fEvent_GameSlots, 0x258ca0) { paramevent::GameSlots(ctx, kVector4, 0x258ca0); }
DIFF_TEST(cVector4fEvent_OurSlots, 0x25b130) { paramevent::OurSlots(ctx, kVector4, 0x25b130); }
