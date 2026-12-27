#pragma once
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cIGZSerializable.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cITSSlot.h"

#include <cstdint>
#include <vector>

class cITSObjectFileRef;
class cIGZPersistResource;
class cIGZString;
class cITSSlotDescriptor;

// cITSSlotLoader (interface id 0xfba4da51): the slot resource of an object (resource type 0xfba4da52, one per slot id). It
// reads and writes the object's slot descriptors and builds the object, routing and target slots from them. Slot order is
// the original's (vtable RVA 0xdcd788); the deleting destructor is slot 14.
class cITSSlotLoader : public cIGZSerializable {
public:
    static constexpr uint32_t kIid = 0xfba4da51;

    // mDescriptors is CRT-allocated (destroyed by 0x14c060 -> operator delete); the three BuildSlots output lists are
    // owned by cTSObject as ServiceRefVector (GZServiceAllocator -> GeneralAllocator, freed by ReleaseAndFree).
    using DescriptorList = std::vector<cRZAutoRefCount<cITSSlotDescriptor>>;
    using ObjectSlotList = std::vector<cRZAutoRefCount<cITSObjectSlot>, GZServiceAllocator<cRZAutoRefCount<cITSObjectSlot>>>;
    using RoutingSlotList = std::vector<cRZAutoRefCount<cITSRoutingSlot>, GZServiceAllocator<cRZAutoRefCount<cITSRoutingSlot>>>;
    using TargetSlotList = std::vector<cRZAutoRefCount<cITSTargetSlot>, GZServiceAllocator<cRZAutoRefCount<cITSTargetSlot>>>;
    static_assert(sizeof(ObjectSlotList) == 12 && sizeof(RoutingSlotList) == 12 && sizeof(TargetSlotList) == 12,
                  "slot list layout");

    // 0: QueryInterface, 1: AddRef, 2: Release, 3: Write, 4: Read, 5: GetGZCLSID (cIGZSerializable)

    // 6 (0x4db880): the package the slot resources live in, and the instance of the slot-name string set; drops the
    // cached string set. True.
    virtual bool SetFileRef(cITSObjectFileRef *fileRef, uint16_t stringSetInstance) = 0;
    // 7 (0x4db580): the name of `slot` from the string set (its segment id is the 1-based index); empty when there is none.
    virtual void GetSlotName(cITSSlot *slot, cIGZString *out) = 0;
    // 8 (0x4db980): reads the slot resource `instance` (unless descriptors are already held) and builds a slot for each
    // descriptor into the list of its kind; a null list drops that kind. Slots without a segment id get their 1-based index.
    virtual bool BuildSlots(uint32_t instance, ObjectSlotList *objects, RoutingSlotList *routing, TargetSlotList *targets) = 0;
    // 9 (0x4dbdb0): reads the slot resource `instance` into this loader; true when it was read.
    virtual bool ReadFromFile(uint32_t instance) = 0;
    // 10 (0x4dc580): takes a copy of `descriptors`, writes the slot resource `instance` and drops the cached resource (the
    // cache key holds the instance sign-extended from 16 bits).
    virtual bool WriteToFile(uint32_t instance, const DescriptorList *descriptors) = 0;
    virtual DescriptorList *GetDescriptors() = 0;       // 11 (folded 0x23eec0): the held descriptors
    virtual void ClearDescriptors() = 0;                // 12 (0x4dafe0)
    virtual cIGZPersistResource *GetPersistResource() = 0; // 13 (folded 0x1c04e0): the face at +4
    virtual ~cITSSlotLoader() noexcept(false) = default;               // 14 (deleting destructor 0x4daee0)
};
