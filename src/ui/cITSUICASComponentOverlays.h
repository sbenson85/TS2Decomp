#pragma once
// What another panel, or a window, asks of a panel of overlays (cTSUICASComponentOverlays): make-up, facial hair, eye
// colours, glasses, jewelry. RVAs are 1.18.0.187.
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"

#include <cstdint>
#include <list>

class cITSFamily;

namespace nTSUICAS {

class cITSUICASComponent;

// Which overlays the panel lists, and the choice it makes for another panel.
class cITSUICASComponentOverlays : public cIGZUnknown {
public:
    using Key = cGZPersistResourceKey;
    static constexpr uint32_t kIid = 0x6ca51def;
    // Commands to the target's window: param2 is the panel's id.
    static constexpr int32_t kFamilyChosen = static_cast<int32_t>(0x91621637);
    static constexpr int32_t kStrengthChanged = static_cast<int32_t>(0xb1affb50); // param3: the strength

    virtual void SetSubtypes(const std::list<uint32_t> *subtypes) = 0; // slot 3
    virtual void SetLayers(const std::list<uint32_t> *layers) = 0;     // slot 4: the bins they are painted in; empty for all
    // The slider for how strong the chosen overlay is, shown or not. False without a target or a slider.
    virtual bool SetStrength(int32_t strength, bool isShown) = 0;      // slot 5
    virtual int32_t GetStrength() = 0;                                 // slot 6: 0 to 255, which it is without a slider
    // With a target the panel changes no Sim: it tells the target's window what was chosen.
    virtual void SetTarget(cITSUICASComponent *target) = 0;            // slot 7 (eax-ignored: left by the reference's Assign)
    virtual void SetChosenFamily(const Key *family) = 0;               // slot 8: of overlays; zero for none
    virtual const Key *GetChosenFamily() = 0;                          // slot 9
    // The household whose bought jewelry alone is offered; null offers all.
    virtual void SetHousehold(cITSFamily *household) = 0;              // slot 10 (eax-ignored: as SetTarget)
    virtual cITSUICASComponent *GetComponent() = 0;                    // slot 11: this panel, not counted
    virtual void SetCategory(uint32_t category) = 0;                   // slot 12: the outfits' whose jewelry it changes
};

} // namespace nTSUICAS
