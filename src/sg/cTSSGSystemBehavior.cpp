// nTSSG::cTSSGSystem: the event behaviour type's registry of attribute ids (lane JD). See src/sg/cTSSGSystem.h.
//
// cTSSGSystem's primary base is nGZEvent::cAbstractBehaviorTypeT<cITSSGSystem, cRefMultiThreaded>, whose slots 12-14
// (the template's GetEventCount, GetEventIds and GetEventAttribute, gz/cAbstractBehaviorTypeMT.h) read the type's
// registry: a function-local static std::map from id to a 24-byte entry (0x253de0, which with a non-zero id first
// stores the entry). The base's own vtable (0xdae0fc, constructor and destructor only) shares those three bodies.
#include "sg/SGEventRecords.h"
#include "sg/cTSSGSystem.h"

#include "gz/cAbstractBehaviorTypeMT.h"

#include <optional>

namespace {

std::optional<nGZEvent::cEventAttributeMap> gTSSGRegistry;

} // namespace

namespace nTSSG {

// Built on first use. The original runs its holder 0x2455e0 first (on every call, a once byte skipping it after the first):
// the base events, then 0xca7ccbbc (record 0xff7890) and 0x2b5745f8 (record 0xff78a8), each with its last word 4, through
// this function, whose map is made by the first of those calls as a copy of the base registry (0x1485f0). (The holder's
// 4-byte object, kept in the static 0x10cc8b0, is read by nothing.)
nGZEvent::cEventAttributeMap *__cdecl cTSSGSystemBehaviorTraits::RegistryFor(uint32_t id,
                                                                           const nGZEvent::cEventAttribute *attribute)
{
    if (!gTSSGRegistry) {
        nGZEvent::cAbstractBehaviorType::RegisterBaseEvents();
        const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
        gTSSGRegistry.emplace(*nGZEvent::cAbstractBehaviorType::RegistryFor(0, &defaults));
        nGZEvent::cEventAttribute record = sgevents::kCurrentDeviceEvent;
        record.mDataSize = 4;
        (*gTSSGRegistry)[0xca7ccbbc] = record;
        record = sgevents::kCurrentDeviceRenderSceneEvent;
        record.mDataSize = 4;
        (*gTSSGRegistry)[0x2b5745f8] = record;
    }
    if (id != 0) (*gTSSGRegistry)[id] = *attribute;
    return &*gTSSGRegistry;
}

// The readers' call: with id 0 nothing is stored (every reader passes an empty entry).
nGZEvent::cEventAttributeMap *cTSSGSystemBehaviorTraits::Registry()
{
    const nGZEvent::cEventAttribute probe = nGZEvent::behavior_mt::DefaultAttribute();
    return RegistryFor(0, &probe);
}

void cTSSGSystemBehaviorTraits::ResetRegistryForTest() { gTSSGRegistry.reset(); }

} // namespace nTSSG
