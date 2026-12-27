#include "hook/hooks.h"
#include "gz/cVectorEvent.h"

// nGZEvent::cVectorEvent<cVector<2, long>> (gz/cVectorEvent.h): the slots only this class has. Slots 1 and 2 are the
// folded 0x1a8cf0, 4 (0x1a8d4a) and 5 (0x1a9200) are 4-byte constants: not hooked.
namespace {

using nGZEvent::cVectorEventAdapters;

const HookSpec kHooks[] = {
    {"nGZEvent_cVectorEvent_vf0", 0x1a8b92, 32, 0xc401a225, reinterpret_cast<void *>(&cVectorEventAdapters::DeletingDestructor)},
    {"nGZEvent_cVectorEvent_vf3", 0x1a93c2, 6, 0x679fd4ce, reinterpret_cast<void *>(&cVectorEventAdapters::EventType)},
    {"nGZEvent_cVectorEvent_vf6", 0x1a8d31, 25, 0x62864355, reinterpret_cast<void *>(&cVectorEventAdapters::CloneInto)},
};
REGISTER_HOOKS(kHooks);

} // namespace
