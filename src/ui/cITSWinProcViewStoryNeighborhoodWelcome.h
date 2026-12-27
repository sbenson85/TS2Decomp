#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

namespace ifaces {
class cIGZWin;
}

namespace nTSUI {

// The neighbourhood's welcome window (iid 0xed0cf3f1, 11 slots), as the album manager has it. RVAs are 1.18.0.187's
// nTSUI::cTSWinProcViewStoryNeighborhoodWelcome.
class cITSWinProcViewStoryNeighborhoodWelcome : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0x0d0cf3f7;
    static constexpr uint32_t kIid = 0xed0cf3f1;

    virtual bool Init() = 0;                       // slot 3, 0x611fd6: makes the window, hidden
    virtual bool Shutdown() = 0;                   // slot 4, 0x612b61: takes it down
    virtual bool Hide() = 0;                       // slot 5, 0x611fc4: true
    virtual bool Show() = 0;                       // slot 6, 0x6129a2: runs it modally; false while the game changes modes
    virtual bool Refresh() = 0;                    // slot 7, 0x61225c: shows the current album's entry; false while hidden
    virtual bool SelectEntry(int32_t index) = 0;   // slot 8, 0x61298e: the entry the next Refresh shows; true
    virtual ifaces::cIGZWin *GetWindow() = 0;      // slot 9 (folded 0x145520)
    // Slot 10 (0x60f295, a body the album viewer's class shares): takes the window out of its parent.
    virtual bool OnAlbumClosed() = 0;
};

} // namespace nTSUI
