#pragma once
// The interfaces of the row of the family's Sims in Create-a-Sim: the row (cTSWinProcCASSimChooser) and each Sim in it
// (cTSWinProcCASSimChooserHead). The game's Sim chooser outside Create-a-Sim (cTSWinProcSimChooser, not ours yet) has the
// two base interfaces. RVAs are 1.18.0.187.
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cITSPerson;
namespace ifaces {
class cIGZWin;
}

// A Sim of a chooser.
class cITSWinProcSimChooserThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6b943be3;

    virtual void SetSim(cITSPerson *person) = 0;   // slot 3: null for the place of a new one
    virtual cITSPerson *GetSim() = 0;              // slot 4
    virtual ifaces::cIGZWin *GetWindow() = 0;      // slot 5
    virtual void SetSelected(bool selected) = 0;   // slot 6
};

// A Sim of the family in Create-a-Sim, with the menu of what can be done with it.
class cITSWinProcCASSimChooserHead : public cITSWinProcSimChooserThumbnail {
public:
    static constexpr uint32_t kIid = 0x6d00efe4;

    virtual void ShowMenu(bool show) = 0; // slot 7
};

// A chooser of Sims.
class cITSWinProcSimChooser : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0b93f5cb;

    // Whether there are Sims in the second skewer (cTSWinProcSimChooser, 0x62fc50); the Create-a-Sim one has none. The
    // control panel makes room for it on the live panel (0x674483).
    virtual bool HasOthers() = 0;
    virtual void Show() = 0;                             // slot 4
    virtual void Hide() = 0;                             // slot 5
    virtual void Layout() = 0;                           // slot 6: puts the window over its anchor, and its parts in it
    virtual void Update() = 0;                           // slot 7: the Sims are read again
    virtual void SetAnchor(ifaces::cIGZWin *anchor) = 0; // slot 8: the window it stands on (eax-ignored: void)
    virtual bool AttachTo(ifaces::cIGZWin *parent) = 0;  // slot 9: puts the window into the parent and lays it out
    virtual bool Detach() = 0;                           // slot 10: takes it out again
    virtual ifaces::cIGZWin *GetWindow() = 0;            // slot 11
};

// The chooser of Create-a-Sim: no slots of its own.
class cITSWinProcCASSimChooser : public cITSWinProcSimChooser {
public:
    static constexpr uint32_t kIid = 0x6d00efd4;
};
