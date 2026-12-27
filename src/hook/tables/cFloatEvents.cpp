#include "hook/hooks.h"
#include "gz/cFloatEvents.h"

// The float, float2 and float3 parameter events (lane 261128d; gz/cFloatEvents.h): the slots only one of these classes
// has; the game's code still builds the events with the game's tables. The folded slots (0x154ce0, 0x155080, 0x1559c0,
// 0x155a00, 0x291930, 0x1a8cf0, 0x2919e0, 0x1561d0) are not hooked.
namespace {

using nGZEvent::cFloatEventsAdapters;

const HookSpec kHooks[] = {
    {"nGZEvent_cFloatEvent_vf3", 0x269b90, 6, 0x7f306c9a, reinterpret_cast<void *>(&cFloatEventsAdapters::FloatEventType)},
    {"nGZEvent_cFloatEvent_vf6", 0x25b110, 19, 0xbea9f1bc, reinterpret_cast<void *>(&cFloatEventsAdapters::FloatCloneInto)},
    {"nGZEvent_cVector2fEvent_vf3", 0x293f50, 6, 0x55f4667e, reinterpret_cast<void *>(&cFloatEventsAdapters::Vector2EventType)},
    {"nGZEvent_cVector2fEvent_vf6", 0x2919c0, 25, 0x48de335d, reinterpret_cast<void *>(&cFloatEventsAdapters::Vector2CloneInto)},
    {"nGZEvent_cVector3fEvent_vf0", 0x2cbc10, 32, 0x27f1517d, reinterpret_cast<void *>(&cFloatEventsAdapters::Vector3DeletingDestructor)},
    {"nGZEvent_cVector3fEvent_vf1", 0x2d1090, 23, 0x707c359a, reinterpret_cast<void *>(&cFloatEventsAdapters::Vector3Assign)},
    {"nGZEvent_cVector3fEvent_vf3", 0x2e3680, 6, 0xce7a7893, reinterpret_cast<void *>(&cFloatEventsAdapters::Vector3EventType)},
    {"nGZEvent_cVector3fEvent_vf6", 0x2d2a50, 29, 0xf9e33416, reinterpret_cast<void *>(&cFloatEventsAdapters::Vector3CloneInto)},
};
REGISTER_HOOKS(kHooks);

} // namespace
