#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace ifaces {
class cIGZWin;
}

// cITSWinProcNeighborhoodSubPanel (iid 0x8c0450d8, 8 slots): a page of the neighbourhood view's panel, such as the family
// catalog (cTSWinProcFamilyCatalog). The panel attaches it to its window and shows one page at a time.
class cITSWinProcNeighborhoodSubPanel : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8c0450d8;

    virtual void Refresh() = 0;                          // slot 3
    virtual void SetWindow(ifaces::cIGZWin *window) = 0; // slot 4: counted (eax-ignored: 0x749faa, the caller)
    virtual ifaces::cIGZWin *GetWindow() = 0;            // slot 5: not AddRef'd
    virtual void SetShown(bool shown) = 0;               // slot 6: brought up to date when shown
    virtual bool IsShown() = 0;                          // slot 7
};
