#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cITSUICollegeMajorInfo;

// cITSUICollegeSupport (iid 0x4ea0b488, 5 slots at +8 of cTSUICollegeSupport): the UI's service with what the game knows
// about the college majors. The class is not ours yet.
class cITSUICollegeSupport : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4ea0b488;

    // Not counted; null for one it does not know. The majors are read at the first question.
    virtual cITSUICollegeMajorInfo *GetMajorById(uint32_t majorId) = 0;  // slot 3, 0x72262f
    virtual cITSUICollegeMajorInfo *GetMajorByGuid(uint32_t guid) = 0;   // slot 4, 0x722603
};
