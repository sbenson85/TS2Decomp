#pragma once
#include "sg/cIChoreoRequestAnim.h"

#include <cstdint>

// nTSSG::cIChoreoRequestAnimFromCamera (lane 261124s): the marker view of a cChoreoRequestAnimFromCamera, on the
// virtual cIChoreoRequestAnim. It adds no slots: only its vbptr (words: the cIGZUnknown, the cIChoreoRequest, the
// cIChoreoRequestAnim). QueryInterface answers its id with it. RVAs are 1.18.0.187.
namespace nTSSG {

class cIChoreoRequestAnimFromCamera : public virtual nGZSceneDBAnim::cIChoreoRequestAnim {
public:
    static constexpr uint32_t kIid = 0xa9d81ba1;
};

} // namespace nTSSG
