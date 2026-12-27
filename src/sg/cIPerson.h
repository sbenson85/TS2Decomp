#pragma once
// nTSSG::cIPerson (iid 0x1a34f3f4): a sim's body as the simulator, the CAS screens and the camera see it, the fifth
// virtual base of nTSSG::cPerson (sg/cPerson.h; the face at +0x3b4, vtable 0xdb2868, 21 slots). What it wears, whether
// its body is under physics, and what the player sees of the lot while it is the selected sim.
//
// The vbtable the game gives this face (0xdb28f8: aggregate, cIObject, cIAnimatable, cILocomotable) makes it a virtual
// cILocomotable. RVAs are 1.18.0.187.
#include "sg/cILocomotable.h"

#include <cstdint>

struct cGZPersistResourceKey;
namespace ifaces {
class cITSPerson;
} // namespace ifaces
namespace nTSCASCore {
class cITSSimOutfitData;
} // namespace nTSCASCore

namespace nTSSG {

class cIPerson : public virtual cILocomotable {
public:
    static constexpr uint32_t kIid = 0x1a34f3f4;

    // ---- the sim's looks (sg/cPersonOutfit.cpp) ----
    // 0 (0x28ee10): the hair of `family` worn over the outfit's own in every category the family has one for.
    virtual void WearOverrideHair(const cGZPersistResourceKey *family) = 0;
    virtual void ClearOverrideHair() = 0; // 1 (0x28e230): and off again, in every category
    virtual void UpdateFitness() = 0;     // 2 (0x290cb0): the body follows the person's fitness (person data 0x51)
    // 3 (0x28e720): the face overlay `guid` (make-up, a mask) put on or taken off.
    virtual void ToggleFaceOverlay(const cGZPersistResourceKey *guid, bool on) = 0;
    virtual void SaveOutfit() = 0;    // 4 (0x28b9a0): what is worn becomes the outfit stored with the character
    virtual void DropKeptSkins() = 0; // 5 (0x28b950): the skins kept for a quick change are let go
    // 6 (0x28bb20): the outfit the sim will wear at `age` (person data 0x3a) made ready in the background.
    virtual void PrepareForAge(int32_t age) = 0;
    virtual void PreloadOutfit(uint32_t index) = 0; // 7 (0x28dee0): the skins of outfit `index` loaded ahead
    // 8 (0x28b160): outfit `index` put on (0 as saved, 1 everyday, ...). With `useSpecial` a non-zero `specialId` is worn
    // over it: a character's outfit by its id, or one of the lot's own by a 15-bit number. `parts` limits the change to
    // those OutfitPart bits (0 and -1: all of them); `reset` starts again from the stored outfit.
    virtual void ChangeOutfit(uint32_t index, bool useSpecial, uint32_t specialId, int16_t parts, bool reset) = 0;

    // ---- animation (sg/cPersonAnimation.cpp) ----
    virtual void ApplyMorphs() = 0;   // 9 (0x28bf50): the morphs of the person's age and fitness on the skeleton
    virtual void RestartQueue() = 0;  // 10 (0x28be70): the choreography queue brought up to now, every outlet on again
    virtual void StartDynamics() = 0; // 11 (0x28e060): the skeleton's physics (hair, breasts, tails) started
    virtual void StopDynamics() = 0;  // 12 (0x28f890): and stopped, the bones back at rest

    // ---- the player's view (sg/cPersonScene.cpp) ----
    virtual void SetSelected(bool selected) = 0; // 13 (0x28f720)
    // 14 (0x28e450): with `follow` the level shown is the one the selected sim is on; its walls up, cut away or down.
    virtual void SetLevelView(bool follow, bool wallsUp, bool wallsCutaway) = 0;
    // 15 (0x28e410): objects indoors are drawn only on the selected sim's level; off, they are all shown again.
    virtual void SetInsideObjectOnlyOnSelectedSimLevel(bool on) = 0;

    virtual nTSCASCore::cITSSimOutfitData *GetOutfit() = 0; // 16 (folded): what the sim wears, uncounted
    virtual int32_t GetOutfitIndex() = 0;                   // 17 (folded): -1 before the first ChangeOutfit
    virtual int32_t GetSpecialOutfitId() = 0;               // 18 (folded)
    virtual ifaces::cITSPerson *GetSimPerson() = 0;         // 19 (0x28fa60): the simulator's person, uncounted
    virtual bool IsRendered() = 0; // 20 (0x28cdf0): the body was drawn in the frame before this one
};

} // namespace nTSSG
