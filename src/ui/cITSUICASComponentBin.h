#pragma once
// What the window of a sim editor tells a panel of ready-made Sims (cTSUICASComponentBin and those derived from it).
#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace nTSCASCore {
class cITSBinInfo;
} // namespace nTSCASCore

namespace nTSUICAS {

class cITSUICASComponent;

class cITSUICASComponentBin : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2caa06e1;

    virtual void SetShowsWholeSims(bool whole) = 0;        // slot 3: false for heads alone
    virtual void SetBin(nTSCASCore::cITSBinInfo *bin) = 0; // slot 4: null for all that is installed
    virtual cITSUICASComponent *GetComponent() = 0;        // slot 5
};

} // namespace nTSUICAS
