#pragma once
#include <cstddef>
#include <cstdint>

// Slot bodies of nGZSceneGraph::cSGResource's virtual base cISGResource (vtable 0xe695dc, 25 slots), written before
// the class itself (src/sg/cSGResource.h) existed. Their `this` is the object + 0x30 (where cSGResource alone puts the
// virtual base), whatever the most-derived class: the vtordisp thunks of that vtable (`sub ecx, [ecx-4]` then a jump to
// the body) deliver it. Each body turns `this` back into its cSGResource (cSGResourceAdapters::Owner) and works on the
// named members there: mSegment (+0x24, counted), mHasKey (+0x28), mFlag (+0x29), the key (+0x0c, primary slot 3
// GetKey) and the virtual base through the vbptr (+0x1c). Only the bodies are hooked; the thunks are original code.
//
// Slot numbers are for the virtual base's vtable. RVAs are 1.18.0.187.
namespace nGZSceneGraph {

class cSGResource;

class cSGResourceSubobject {
public:
    cSGResource *GetOwner();             // slot 7, 0xa3c3c0: the cSGResource (this - 0x30); 4 bytes, not hooked
    int32_t CompareIdentity(void *other); // slot 11, 0xa3c3d0: ret 4; 0 if other and the virtual base agree under one IID
    uint8_t GetFlag();                   // slot 23, 0xa3c4a0: mFlag; 4 bytes, not hooked
    void SetFlag(uint8_t value);         // slot 16, 0xa3c870: ret 4; stores the low byte of its argument in mFlag
    void *GetVirtualBase(void *arg);     // slot 9, 0xa3c720: ret 4; the virtual base if arg is null and the object is not null
    void *CopyKeyTo(void *out);          // slot 22, 0xa3c770: ret 4; the key (GetKey) into out, returns out
    uint32_t ForwardKey();               // slot 24, 0xa3c6d0: the segment's GetRecordSize for the key, or -1
    bool SetResource(void *segment);     // slot 15, 0xa3cdd0: ret 4; swaps mSegment, AddRef new, Release old

    // Never constructed: `this` always points into an existing cSGResource (object + 0x30).
};

} // namespace nGZSceneGraph
