#pragma once
// What the full sim editor (ui/cTSUISimEditor.h) asks of the windows and window procedures of Create-a-Sim. Of the panels
// that are not ours yet only the slots it calls are here, the rest padded. RVAs are 1.18.0.187.
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ui/cITSUICASComponentBin.h"
#include "ui/cITSWinProcCASSimChooser.h"
#include "ui/cITSWinProcRequiredText.h"

#include <cstdint>

namespace nTSGenetics {
class cITSSimDNA;
}
namespace nTSUICAS {
class cITSUICASComponent;
}

// The bin of a pet's panels (cTSUICASComponentPetBin).
class cITSUICASPetBin : public padslots::PadAfter<cIGZUnknown, 184> {
public:
    static constexpr uint32_t kIid = 0x91802019;
    static constexpr uint32_t kBreeds = 1;
    virtual void SetBinKind(uint32_t kind) = 0; // slot 187
};

// The panel that makes a child of two of the family's Sims. Each Sim is given by its CAS id.
class cITSUICASBabyMaker : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xec76abc6;
    virtual void SetFirstParent(uint32_t simId) = 0;                             // slot 3
    virtual void SetSecondParent(uint32_t simId) = 0;                            // slot 4
    virtual void SetChild(uint32_t simId, nTSGenetics::cITSSimDNA *dna) = 0;     // slot 5
    virtual void ShowFirstParent(uint32_t simId) = 0;                            // slot 6
    virtual void ShowSecondParent(uint32_t simId) = 0;                           // slot 7
    virtual nTSUICAS::cITSUICASComponent *GetComponent() = 0;                    // slot 8
};
