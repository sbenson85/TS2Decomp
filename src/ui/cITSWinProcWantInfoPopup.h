#pragma once
#include "gz/cIGZUnknown.h"

class cITSWantInstance;
class cITSWinProcPopup;

// cITSWinProcWantInfoPopup: the popup that describes one want or fear, beside the wants and fears panel
// (implemented by cTSWinProcWantInfoPopup, 0xc0 bytes, constructor 0x662a86, this face at +0x90).
class cITSWinProcWantInfoPopup : public cIGZUnknown {
public:
    virtual cITSWinProcPopup *GetPopup() = 0;           // slot 3
    // eax-ignored: original 0x5dabb0 tail-jumps to smart-pointer assign; caller 0x66551c overwrites eax immediately
    virtual void SetWant(cITSWantInstance *want) = 0;   // slot 4
    virtual void SetIsPointerBelow(bool on) = 0;        // slot 5: gets the panel's mPopupBesidePanel
    virtual void SetScoreIsEmpty(bool on) = 0;          // slot 6: whether the outing's score is empty
};
