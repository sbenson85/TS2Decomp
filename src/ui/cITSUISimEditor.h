#pragma once
#include "cas/cTSSimOutfitData.h" // CoatLayer, CoatShapeMod
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <map>
#include <vector>

class cITSNeighbor;
struct SimEditorData;
namespace nTSGenetics {
class cITSSimDNA;
}
namespace ifaces {
class cIGZWin;
}

// The sim editor: the Sim that Create-a-Sim, the mirrors and the clothes dialogs change, shown while it is changed. RVAs
// are 1.18.0.187.
//
// The editor numbers things its own way ("codes"); the outfits and the CAS system use bits (cas/cTSSimOutfitData.h), and a
// neighbour's attributes a third numbering. PartKindBit, PartSubKindCode and AgeIndexBit turn an age, a gender and a
// species code into its bit.
enum SimEditorAge : uint32_t {
    kEditorToddler = 0,
    kEditorChild = 1,
    kEditorTeen = 2,
    kEditorAdult = 3,
    kEditorElder = 4,
    kEditorBaby = 5,
    kEditorYoungAdult = 7,
};
enum SimEditorSpecies : uint32_t {
    kEditorHuman = 0,
    kEditorLargeDog = 1,
    kEditorSmallDog = 2,
    kEditorCat = 3,
};

// An outfit category's place among the category bits; the index past the last stands for all of them.
constexpr uint32_t kEveryCategoryIndex = nTSCASCore::kOutfitCategoryCount;

// What changed since the editor's window was last told (GetChanges, MarkChanged). -1: everything.
enum SimEditorChange : int32_t {
    kChangedLook = 0x1, // what is painted on the body: it only needs painting again
    kChangedAge = 0x2,
    kChangedGender = 0x4,
    kChangedHairTone = 0x8,
    kChangedSkinTone = 0x10,
    kChangedClothes = 0x20,
    kChangedPersonData = 0x80,
    kChangedShownOutfit = 0x100,     // the outfit shown: the model is dressed from head to foot
    kChangedCategory = 0x200, // or what is worn in it
    kChangedPersonality = 0x400,
    kChangedEyeColor = 0x800,
    kChangedEverything = -1,
};

// What an editor can do, chosen by its maker (HasFeature).
enum SimEditorFeature : uint32_t {
    kFeatureBodyParts = 0x1,     // faces and bodies are changed through the body part system
    kFeatureHiddenContent = 0x2, // the panels list what they otherwise leave out
};

// The overlays (make-up, a beard, glasses, ...) worn in one outfit category, by layer.
using SimOverlayKeys = std::map<uint32_t, cGZPersistResourceKey>;

// cITSUISimEditor (iid 0x4bb92320, class id 0xaceca13c): 95 slots.
// The editor base's slots 4, 7, 8, 14 to 17 and 30 do nothing; only the full editor (ui/cTSUISimEditor.h) has events and
// undo steps. Slot 7 takes the baby maker's child and slot 8 hears that a panel over the human panels closed.
class cITSUISimEditor : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4bb92320;
    static constexpr uint32_t kClassId = 0xaceca13c;

    using Key = cGZPersistResourceKey;
    using Outfit = nTSCASCore::cITSSimOutfitData;
    using CoatLayers = nTSCASCore::CoatLayerVector;
    using Names = nTSCASCore::OutfitNameVector;

    // Shows the changes. `rebuild`: the body's parts are put together again; `repaint`: only painted again.
    virtual void Refresh(bool rebuild, bool repaint) = 0;                                  // slot 3
    virtual void DressModel() = 0;                                                         // slot 4: the end of Refresh
    virtual void MergeOutfit(Outfit *outfit) = 0;                                          // slot 5
    virtual void SetValidParts(uint32_t parts) = 0;                                        // slot 6: of merged outfits
    virtual void SetChildDNA(nTSGenetics::cITSSimDNA *dna) = 0;                            // slot 7: the baby maker's child
    virtual void OnCoveringPanelClosed(uint32_t accepted, uint32_t cancelled) = 0; // slot 8
    virtual int32_t GetChanges() = 0;                                                      // slot 9: SimEditorChange bits
    virtual void MarkChanged(int32_t changes) = 0;                                         // slot 10
    virtual void ClearChanged() = 0;                                                       // slot 11
    virtual bool WearsPart(const Key &key, uint32_t parts, uint32_t category) = 0;         // slot 12
    virtual void OnContentDeleted(const Key *key) = 0;                                     // slot 13
    // Has the lot act the event out when its turn comes (cTSUISimEditor::Event, and a number that goes with it).
    virtual bool QueueEvent(uint32_t event, uint32_t value) = 0;                           // slot 14
    // Undo steps of the edited Sim. `changes`: SimEditorChange bits.
    virtual bool RecordUndoStep(uint32_t changes) = 0;                                     // slot 15
    virtual bool Undo(uint32_t keepForRedo, uint32_t apply, uint32_t changes) = 0;         // slot 16
    virtual bool Redo() = 0;                                                               // slot 17
    virtual void NotifyComponentChange(uint32_t what) = 0;                                 // slot 18
    virtual void ApplyBodyToModel() = 0;                                                   // slot 19: pets only
    virtual void SetOutfit(Outfit *outfit) = 0;                                            // slot 20: edits a copy
    virtual void HoldOutfit(Outfit *outfit) = 0;                                           // slot 21: edits it itself
    virtual void CopyLookFrom(Outfit *outfit, uint32_t aspects) = 0;                       // slot 22: OutfitAspect bits
    virtual void SetAgeCode(uint32_t age) = 0;                                             // slot 23
    virtual uint32_t GetAgeCode() = 0;                                                     // slot 24
    virtual void SetGenderCode(uint32_t gender) = 0;                                       // slot 25
    virtual uint32_t GetGenderCode() = 0;                                                  // slot 26
    virtual void SetSpecies(uint32_t species) = 0;                                         // slot 27
    virtual uint32_t GetSpecies() = 0;                                                     // slot 28
    virtual uint32_t GetAllowedParts() = 0;                                                // slot 29: OutfitPart bits
    virtual void ForgetUndoSteps() = 0;                                                    // slot 30
    virtual Outfit *GetOutfit() = 0;                                                       // slot 31
    virtual void SetHairTone(const Key *tone) = 0;                                         // slot 32
    virtual const Key *GetHairTone() = 0;                                                  // slot 33
    virtual const Key *GetShownHairTone() = 0;                                             // slot 34
    virtual void SetSkinTone(const Key *tone) = 0;                                         // slot 35
    virtual const Key *GetSkinTone() = 0;                                                  // slot 36
    virtual void SetEyeColor(const Key *color) = 0;                                        // slot 37
    virtual const Key *GetEyeColor() = 0;                                                  // slot 38
    virtual void SetAltEyeColor(const Key *color) = 0;                                     // slot 39: a pet's other eye
    virtual const Key *GetAltEyeColor() = 0;                                               // slot 40
    // Setters of a pet's coat. `force`: also when nothing differs.
    virtual void SetCoatFlags(uint32_t flags, bool force) = 0;                             // slot 41
    virtual uint32_t GetCoatFlags() = 0;                                                   // slot 42
    virtual bool SetCoatLayers(const CoatLayers &layers, bool force) = 0;                  // slot 43
    virtual const CoatLayers *GetCoatLayers() = 0;                                         // slot 44
    virtual void SetPsdNames(const Names &names) = 0;                                      // slot 45
    virtual const Names *GetPsdNames() = 0;                                                // slot 46
    virtual void SetPbdNames(const Names &names, bool force) = 0;                          // slot 47
    virtual const Names *GetPbdNames() = 0;                                                // slot 48
    virtual void SetPaccNames(const Names &names, bool force) = 0;                         // slot 49
    virtual const Names *GetPaccNames() = 0;                                               // slot 50
    virtual void SetPetBodyOption(uint32_t index, const Key *option, bool force) = 0;      // slot 51: 0 ears, 1 tail
    virtual const Key *GetPetBodyOption(uint32_t index) = 0;                               // slot 52
    virtual void SetCoatShapeMod(const nTSCASCore::CoatShapeMod &mod, bool force) = 0;     // slot 53
    virtual const nTSCASCore::CoatShapeMod *GetCoatShapeMod() = 0;                         // slot 54
    // What is worn over the outfit's own, by category index.
    virtual void SetHairKey(const Key *key, uint32_t category) = 0;                        // slot 55
    virtual const Key *GetHairKey(uint32_t category) = 0;                                  // slot 56
    virtual void LoadHairKeys(Outfit *outfit) = 0;                                         // slot 57
    virtual void SetOverlayKey(Key key, uint32_t layer, uint32_t category) = 0;            // slot 58
    virtual const SimOverlayKeys *GetOverlayKeys(uint32_t category) = 0;                   // slot 59
    virtual SimOverlayKeys CopyOverlayKeys(uint32_t category) = 0;                         // slot 60
    virtual void LoadOverlayKeys(Outfit *outfit) = 0;                                      // slot 61
    virtual uint32_t GetCategory() = 0;                                                    // slot 62: category index
    virtual void SetCategory(uint32_t category) = 0;                                       // slot 63
    virtual bool GetAllCategories() = 0;                                                   // slot 64
    virtual void SetAllCategories(bool all) = 0;                                           // slot 65
    virtual void WearPart(const Key &key, uint32_t category, uint32_t parts) = 0;          // slot 66
    virtual void SetActiveCategory(uint32_t category) = 0;                                 // slot 67: OutfitCategory bit
    virtual void SetPersonality(uint16_t trait, int16_t value) = 0;                        // slot 68
    virtual int16_t GetPersonality(uint16_t trait) = 0;                                    // slot 69
    virtual void SetPersonData(int16_t field, int16_t value) = 0;                          // slot 70
    virtual int16_t GetPersonData(int16_t field) = 0;                                      // slot 71
    virtual void SetAspiration(int16_t aspiration) = 0;                                    // slot 72
    virtual int16_t GetAspiration() = 0;                                                   // slot 73
    virtual void SetStarSign(int16_t sign) = 0;                                            // slot 74
    virtual int16_t GetStarSign() = 0;                                                     // slot 75
    virtual bool ShowsHiddenContent() = 0;                                                 // slot 76
    virtual void SetWindow(ifaces::cIGZWin *window) = 0;                                   // slot 77
    virtual ifaces::cIGZWin *GetWindow() = 0;                                              // slot 78
    // The Sim edited and the one shown: the same but in the full editor. Null when there is none.
    virtual SimEditorData *GetShownSim() = 0;                                              // slot 79
    virtual SimEditorData *GetEditedSim() = 0;                                             // slot 80
    virtual void ApplyHair(const Key *key, uint32_t category) = 0;                         // slot 81
    virtual void ApplyOverlay(Key key, uint32_t category, uint32_t layer) = 0;             // slot 82
    virtual bool Init() = 0;                                                               // slot 83
    virtual bool Shutdown() = 0;                                                           // slot 84
    virtual int32_t CreateSim(uint32_t age, uint32_t gender) = 0;                          // slot 85: the neighbour id
    virtual int32_t CopySim(int32_t neighborId) = 0;                                       // slot 86: the copy's id
    virtual void RemoveSim(int32_t neighborId) = 0;                                        // slot 87
    virtual void RemoveEditedSim() = 0;                                                    // slot 88
    // The ages and genders a species comes in, counted; what is past the count is an adult (89, 90) or gender 0.
    virtual uint32_t GetAgeCount() = 0;                                                    // slot 89
    virtual uint32_t GetAgeAt(uint32_t index) = 0;                                         // slot 90
    virtual uint32_t GetGenderCount() = 0;                                                 // slot 91
    virtual uint32_t GetGenderAt(uint32_t index) = 0;                                      // slot 92
    virtual void SaveEditedSim() = 0;                                                      // slot 93
    virtual void SaveSim(SimEditorData *sim, uint32_t outfitJob) = 0;                      // slot 94
};
