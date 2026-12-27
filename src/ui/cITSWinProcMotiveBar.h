#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

// cITSWinProcMotiveBar (iid 0xcb98319f): the window procedure of one bar of the motives panel, which makes its bars
// through GZCOM (src/ui/cTSWinProcMotiveBar.h).
class cITSWinProcMotiveBar : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xcb98319f;
    static constexpr uint32_t kClassId = 0xcb983199;

    // slot 3: the bar shows the selected Sim's motive `motive`; for a Sim the tooltips are others than for a pet. Does not
    // take back a SetPersonData.
    virtual void SetMotive(uint32_t motive, bool isSim) = 0;
    // slot 4: shows the person data `index` instead, for a need that is no motive.
    virtual void SetPersonData(uint32_t index) = 0;
    virtual void Refresh() = 0; // slot 5: from the selected Sim
};
