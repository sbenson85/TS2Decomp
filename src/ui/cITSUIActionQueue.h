#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cITSInteraction;

// cITSUIActionQueue (iid 0x6d3c7223): the +8 face of the live mode's action queue on the screen (src/ui/cTSUIActionQueue.h),
// the UI service manager's service 9 (class 0x6d3c721e).
class cITSUIActionQueue : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6d3c7223;

    // Slot 3: an interaction the player has just picked: its icon starts under the mouse, and the next tick sends it to its
    // place in the queue. False when there is no icon for it.
    virtual bool Add(cITSInteraction *interaction) = 0;
    virtual void SetVisible(bool visible) = 0; // slot 4: the live and CAS modes show and hide the queue
    virtual bool IsVisible() = 0;              // slot 5
    // Slot 6: the right edge of the panel beside the queue (0x631389): the queue starts right of it.
    virtual void KeepRightOf(int32_t x) = 0;
};
