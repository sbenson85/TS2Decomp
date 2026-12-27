#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZWin;
class cITSInteraction;

// cITSWinActionQueueIcon (iid 0x4d3c7a05): the +0xf8 face of an icon in the live mode's action queue
// (src/ui/cTSWinActionQueueIcon.h), as the queue (cTSUIActionQueue) handles it.
class cITSWinActionQueueIcon : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4d3c7a05;

    virtual cIGZWin *AsIGZWin() = 0; // slot 3
    virtual bool Init() = 0;         // slot 4: loads the icon's script, once; false when it can't
    virtual bool Show() = 0;         // slot 5: in the main window when it has no parent; whether it is visible then
    virtual bool Remove() = 0;       // slot 6: hides it and takes it out of its parent
    // Slot 7: the interaction the icon shows; it is placed anew after that. False without one or before Init.
    virtual bool SetInteraction(cITSInteraction *interaction) = 0;
    // Slot 8: the first call after SetInteraction puts the icon there, the later ones make it slide there.
    virtual void SlideTo(int32_t x, int32_t y) = 0;
    virtual bool ShowsInteraction(cITSInteraction *interaction) = 0; // slot 9: by the interactions' serials
    virtual bool IsSubQueued() = 0; // slot 10: an interaction of the sub queue, whose icons stand in a column
    virtual int32_t GetSubQueueGap() = 0; // slot 11: how far the column starts from the queue's row
    virtual void SetLinked(bool linked) = 0; // slot 12: the frame that joins the next icon of the column
};
