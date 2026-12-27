#pragma once
#include "gz/cIGZUnknown.h"
#include "ts/CountedRef.h"

#include <vector>

// An interface face held where the animation code does not yet name its type: a vtable at +0 and a vbptr at +4 whose
// word 1 leads to its virtual cIGZUnknown (cIActiveAnim, cIChoreoRequest, cIChoreoQueue, cILocoCycle and the blend
// functions all have this shape). A counted UntypedFaceRef AddRefs and Releases through that virtual base, as the
// image's range destroy 0x245790 releases them. Straggler: cActiveAnimLoco and cActiveAnimLookAtAdvance still hold their
// requests, nodes, cycles and blends this way; each should become a counted pointer to its real interface type.
namespace nGZSceneDBAnim {

class cIUntypedFace : public virtual cIGZUnknown {
    virtual void Slot0() = 0; // never called: gives the face its vtable at +0, ahead of the vbptr
};

using UntypedFaceRef = fx::CountedRef<cIUntypedFace>;
using UntypedFaceVector = std::vector<UntypedFaceRef>;

} // namespace nGZSceneDBAnim
