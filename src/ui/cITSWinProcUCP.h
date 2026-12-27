#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZWinProc;
namespace ifaces {
class cIGZWin;
}

// cITSWinProcUCP (iid 0x17d5d3d7, 7 slots): the control panel of a lot (cTSWinProcUCP), as the lot view and the main toolbar
// use it.
class cITSWinProcUCP : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x17d5d3d7;

    virtual cIGZWinProc *AsWinProc() = 0;                      // slot 3
    virtual ifaces::cIGZWin *GetWindow() = 0;                  // slot 4: not counted
    virtual bool RefreshPanels() = 0;                          // slot 5: everything on the panel read anew; true
    virtual cIGZUnknown *GetPanelWindow(uint32_t panelId) = 0; // slot 6: of what the panel has in the lot view, or null
};
