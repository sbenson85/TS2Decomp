// The float parameter events (src/gz/cFloatEvents.h): cScalarEvent<float> 0xdb07f4, cVectorEvent<2> 0xdb2bc8 and
// cVectorEvent<3> 0xdb5e70. The hooked slots against the originals and our classes against the game's tables
// (tests/param_event_slots.h); the four-float one is tests/gz_vector4f_event.cpp.
#include "param_event_slots.h"

#include "gz/cFloatEvents.h"

#include <new>

namespace {

using namespace nGZEvent;

template <class F> void *Adapter(F fn) { return reinterpret_cast<void *>(fn); }

const paramevent::Spec kFloat = {
    "cScalarEvent<float>", cFloatEvent::kGameVTable, sizeof(cFloatEvent),
    {0x154ce0, 0x155080, 0x155080, 0x269b90, 0x1559c0, 0x155a00, 0x25b110},
    {nullptr, nullptr, nullptr, Adapter(&cFloatEventsAdapters::FloatEventType), nullptr, nullptr,
     Adapter(&cFloatEventsAdapters::FloatCloneInto)},
    [](void *memory) -> cIEventHeader * { return ::new (memory) cFloatEvent(0.0f); }};

const paramevent::Spec kVector2 = {
    "cVectorEvent<2>", cVector2fEvent::kGameVTable, sizeof(cVector2fEvent),
    {0x291930, 0x1a8cf0, 0x1a8cf0, 0x293f50, 0x2919e0, 0x1559c0, 0x2919c0},
    {nullptr, nullptr, nullptr, Adapter(&cFloatEventsAdapters::Vector2EventType), nullptr, nullptr,
     Adapter(&cFloatEventsAdapters::Vector2CloneInto)},
    [](void *memory) -> cIEventHeader * { return ::new (memory) cVector2fEvent(0.0f, 0.0f); }};

const paramevent::Spec kVector3 = {
    "cVectorEvent<3>", cVector3fEvent::kGameVTable, sizeof(cVector3fEvent),
    {0x2cbc10, 0x2d1090, 0x2d1090, 0x2e3680, 0x1561d0, 0x2919e0, 0x2d2a50},
    {Adapter(&cFloatEventsAdapters::Vector3DeletingDestructor), Adapter(&cFloatEventsAdapters::Vector3Assign),
     Adapter(&cFloatEventsAdapters::Vector3Assign), Adapter(&cFloatEventsAdapters::Vector3EventType), nullptr, nullptr,
     Adapter(&cFloatEventsAdapters::Vector3CloneInto)},
    [](void *memory) -> cIEventHeader * { return ::new (memory) cVector3fEvent(0.0f, 0.0f, 0.0f); }};

} // namespace

DIFF_TEST(cFloatEvent_GameSlots, 0x269b90) { paramevent::GameSlots(ctx, kFloat, 0x269b90); }
DIFF_TEST(cFloatEvent_OurSlots, 0x25b110) { paramevent::OurSlots(ctx, kFloat, 0x25b110); }
DIFF_TEST(cVector2fEvent_GameSlots, 0x293f50) { paramevent::GameSlots(ctx, kVector2, 0x293f50); }
DIFF_TEST(cVector2fEvent_OurSlots, 0x2919c0) { paramevent::OurSlots(ctx, kVector2, 0x2919c0); }
DIFF_TEST(cVector3fEvent_GameSlots, 0x2e3680) { paramevent::GameSlots(ctx, kVector3, 0x2e3680); }
DIFF_TEST(cVector3fEvent_OurSlots, 0x2cbc10) { paramevent::OurSlots(ctx, kVector3, 0x2cbc10); }
