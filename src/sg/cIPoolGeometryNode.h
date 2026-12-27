#pragma once
// nTSSG::cIPoolGeometryNode (interface id 0x4f46c330): what the pool manager asks of the straight pools' geometry node
// (sg/cPoolGeometryNode.h). Method names are ours.
#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace nTSSG {

class cIPoolGeometryNode : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4f46c330;

    virtual void Load() = 0;               // 3
    virtual void Update(float seconds) = 0; // 4: the water's waves
    // 5: the water disturbed at (x, y) of the lot's level, by `amount`.
    virtual void Disturb(float x, float y, float amount, int32_t level) = 0;
    virtual void MarkDirty() = 0; // 6: the geometry rebuilt when next asked for
};

} // namespace nTSSG
