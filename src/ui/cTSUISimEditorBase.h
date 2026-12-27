#pragma once
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRandom.h"
#include "ui/cITSUISimEditor.h"

#include <cstddef>
#include <cstdint>

namespace nTSCASCore {
class cITSCASBodyPartSystem;
class cITSCASSystem;
}
namespace nTSGenetics {
class GenePair;
}

// cTSUISimEditorBase (0x30 bytes, game vtable 0xdf7634, 95 slots; RVAs 1.18.0.187): what the sim editors share. It has
// neither a Sim (GetShownSim, GetEditedSim) nor a window; cTSUISimEditorLite and the full editor cTSUISimEditor add them.
//
// A setter changes the Sim's outfit, its genes and the body the CAS body part system shows, and notes what changed
// (MarkChanged); Refresh shows it.
//
// A real class: the constructor, the destructor and every slot body of its own are hooked to ours, because editors that
// are not ours yet derive from it. The bodies folded with other classes' are ours in our tables and are not hooked.
class cTSUISimEditorBase : public cITSUISimEditor {
public:
    static constexpr uint32_t kOriginalVTable = 0xdf7634;

    explicit cTSUISimEditorBase(uint32_t features); // 0x752fdb: SimEditorFeature bits
    ~cTSUISimEditorBase();                          // 0x753054
    cTSUISimEditorBase(const cTSUISimEditorBase &) = delete;
    cTSUISimEditorBase &operator=(const cTSUISimEditorBase &) = delete;

    void Refresh(bool rebuild, bool repaint) override;                                  // slot 3, 0x755627
    void DressModel() override {}                                                       // slot 4 (folded 0x140fe0)
    void SetChildDNA(nTSGenetics::cITSSimDNA *) override {}                             // slot 7 (folded 0x300a0)
    void OnCoveringPanelClosed(uint32_t, uint32_t) override {}                          // slot 8 (folded 0x1b9a50)
    int32_t GetChanges() override { return mChanges; }                                  // slot 9 (folded 0x149cf0)
    void MarkChanged(int32_t changes) override;                                         // slot 10, 0x754187
    void ClearChanged() override;                                                       // slot 11, 0x754191
    void OnContentDeleted(const Key *) override {}                                      // slot 13 (folded 0x300a0)
    bool QueueEvent(uint32_t, uint32_t) override { return true; }                       // slot 14 (folded 0x1477b0)
    bool RecordUndoStep(uint32_t) override { return true; }                             // slot 15 (folded 0x148260)
    bool Undo(uint32_t, uint32_t, uint32_t) override { return false; }                  // slot 16 (folded 0x1474a0)
    bool Redo() override { return false; }                                              // slot 17 (folded 0x147480)
    void ApplyBodyToModel() override;                                                   // slot 19, 0x7558bd
    void CopyLookFrom(Outfit *outfit, uint32_t aspects) override;                       // slot 22, 0x753acd
    void SetAgeCode(uint32_t age) override;                                             // slot 23, 0x7545f7
    uint32_t GetAgeCode() override;                                                     // slot 24, 0x753cb8
    void SetGenderCode(uint32_t gender) override;                                       // slot 25, 0x754d8e
    uint32_t GetGenderCode() override;                                                  // slot 26, 0x753e6e
    void SetSpecies(uint32_t species) override;                                         // slot 27, 0x7555a6
    uint32_t GetSpecies() override { return mSpecies; }                                 // slot 28 (folded 0x145770)
    uint32_t GetAllowedParts() override;                                                // slot 29, 0x753ccf
    void ForgetUndoSteps() override {}                                                  // slot 30 (folded 0x140fe0)
    Outfit *GetOutfit() override;                                                       // slot 31, 0x753dae
    void SetSkinTone(const Key *tone) override;                                         // slot 35, 0x755523
    const Key *GetSkinTone() override;                                                  // slot 36, 0x7540f2
    void SetEyeColor(const Key *color) override;                                        // slot 37, 0x754836
    const Key *GetEyeColor() override;                                                  // slot 38, 0x753e62
    void SetAltEyeColor(const Key *color) override;                                     // slot 39, 0x7550e1
    const Key *GetAltEyeColor() override;                                               // slot 40, 0x75403d
    void SetCoatFlags(uint32_t flags, bool force) override;                             // slot 41, 0x75528f
    uint32_t GetCoatFlags() override;                                                   // slot 42, 0x754058
    bool SetCoatLayers(const CoatLayers &layers, bool force) override;                  // slot 43, 0x755301
    const CoatLayers *GetCoatLayers() override;                                         // slot 44, 0x754067
    void SetPsdNames(const Names &names) override;                                      // slot 45, 0x755448
    const Names *GetPsdNames() override;                                                // slot 46, 0x754085
    void SetPbdNames(const Names &names, bool force) override;                          // slot 47, 0x755211
    const Names *GetPbdNames() override;                                                // slot 48, 0x754049
    void SetPaccNames(const Names &names, bool force) override;                         // slot 49, 0x755077
    const Names *GetPaccNames() override;                                               // slot 50, 0x75402e
    void SetPetBodyOption(uint32_t index, const Key *option, bool force) override;      // slot 51, 0x754633
    const Key *GetPetBodyOption(uint32_t index) override;                               // slot 52, 0x753d7c
    void SetCoatShapeMod(const nTSCASCore::CoatShapeMod &mod, bool force) override;     // slot 53, 0x755386
    const nTSCASCore::CoatShapeMod *GetCoatShapeMod() override;                         // slot 54, 0x754076
    void SetHairKey(const Key *key, uint32_t category) override;                        // slot 55, 0x7554a5
    const Key *GetHairKey(uint32_t category) override;                                  // slot 56, 0x75409c
    void LoadHairKeys(Outfit *outfit) override;                                         // slot 57, 0x754e3d
    void SetOverlayKey(Key key, uint32_t layer, uint32_t category) override;            // slot 58, 0x7554d7
    const SimOverlayKeys *GetOverlayKeys(uint32_t category) override;                   // slot 59, 0x7540b2
    SimOverlayKeys CopyOverlayKeys(uint32_t category) override;                         // slot 60, 0x7540c8
    void LoadOverlayKeys(Outfit *outfit) override;                                      // slot 61, 0x754f26
    uint32_t GetCategory() override;                                                    // slot 62, 0x753e38
    void SetCategory(uint32_t category) override;                                       // slot 63, 0x754813
    bool GetAllCategories() override;                                                   // slot 64, 0x753d9f
    void SetAllCategories(bool all) override;                                           // slot 65, 0x7547fe
    void SetPersonality(uint16_t trait, int16_t value) override;                        // slot 68, 0x755053
    int16_t GetPersonality(uint16_t trait) override;                                    // slot 69, 0x754009
    void SetPersonData(int16_t field, int16_t value) override;                          // slot 70, 0x754f9a
    int16_t GetPersonData(int16_t field) override;                                      // slot 71, 0x753fde
    void SetAspiration(int16_t aspiration) override;                                    // slot 72, 0x754622
    int16_t GetAspiration() override;                                                   // slot 73, 0x753cf3
    void SetStarSign(int16_t sign) override;                                            // slot 74, 0x7555df
    int16_t GetStarSign() override;                                                     // slot 75, 0x754120
    bool ShowsHiddenContent() override;                                                 // slot 76, 0x753edd
    bool Init() override;                                                               // slot 83, 0x75412b
    bool Shutdown() override;                                                           // slot 84, 0x755601
    int32_t CreateSim(uint32_t age, uint32_t gender) override;                          // slot 85, 0x753be3
    int32_t CopySim(int32_t neighborId) override;                                       // slot 86, 0x753363
    uint32_t GetAgeCount() override;                                                    // slot 89, 0x753d40
    uint32_t GetAgeAt(uint32_t index) override;                                         // slot 90, 0x753cfe
    uint32_t GetGenderCount() override;                                                 // slot 91, 0x753d6f
    uint32_t GetGenderAt(uint32_t index) override;                                      // slot 92, 0x753d50
    void SaveEditedSim() override;                                                      // slot 93, 0x7542b4
    void SaveSim(SimEditorData *sim, uint32_t outfitJob) override;                      // slot 94, 0x7542ce

    // 0x753123: whether the editor has the features of a mask: all of them, or any.
    bool HasFeature(uint32_t features, bool all) const;

protected:
    // 0x754094: a number below `count`.
    uint32_t Random(uint32_t count) { return mRandom.RandomUint32Uniform(count); }
    // 0x754b32: SimEditorFeature bits on or off.
    void SetFeatures(uint32_t features, bool on) { mFeatures = on ? mFeatures | features : mFeatures & ~features; }
    void SetShowsHiddenContent(bool shows) { SetFeatures(kFeatureHiddenContent, shows); } // 0x754828

private:
    friend struct cTSUISimEditorBaseAdapters;

    void SetBodyAltEyeColor(const Key *alternative, const Key *color);

protected:
    cRZAutoRefCount<nTSCASCore::cITSCASSystem> mCAS;           // +0x04: between Init and Shutdown
    cRZAutoRefCount<nTSCASCore::cITSCASBodyPartSystem> mBody;  // +0x08: the same, with kFeatureBodyParts

private:
    uint32_t mSpecies = kEditorHuman;                          // +0x0c
    int32_t mChanges = kChangedEverything;                     // +0x10
    uint32_t mFeatures;                                        // +0x14
    cRZRandom mRandom;                                         // +0x18
    // +0x24 is unused here: the constructor (0x752fdb to 0x753051) leaves it unset and nothing in this class reads it;
    // the derived classes' own members start after it.
    uint32_t mUnidentified24[3];
};
static_assert(sizeof(cTSUISimEditorBase) == 0x30, "cTSUISimEditorBase size");

// The constructor's own code, hooked as it stands: the class is abstract, so no adapter can make one.
extern "C" const uint8_t cTSUISimEditorBase_Constructor; // 0x752fdb

// The RVA hooks' entry points: `this` in ecx, our bodies run without virtual dispatch.
struct cTSUISimEditorBaseAdapters {
    using Self = cTSUISimEditorBase;
    using Key = cITSUISimEditor::Key;
    using Outfit = cITSUISimEditor::Outfit;
    using CoatLayers = cITSUISimEditor::CoatLayers;
    using Names = cITSUISimEditor::Names;

    static void __fastcall Destroy(Self *self, void *); // 0x753054
    static bool __fastcall HasFeature(const Self *self, void *, uint32_t features, uint32_t all); // 0x753123
    static uint32_t __fastcall Random(Self *self, void *, uint32_t count); // 0x754094
    static void __fastcall Refresh(Self *self, void *, uint32_t rebuild, uint32_t repaint); // 0x755627
    static void __fastcall MarkChanged(Self *self, void *, int32_t changes); // 0x754187
    static void __fastcall ClearChanged(Self *self, void *); // 0x754191
    static void __fastcall ApplyBodyToModel(Self *self, void *); // 0x7558bd
    static void __fastcall CopyLookFrom(Self *self, void *, Outfit *outfit, uint32_t aspects); // 0x753acd
    static void __fastcall SetAgeCode(Self *self, void *, uint32_t age); // 0x7545f7
    static uint32_t __fastcall GetAgeCode(Self *self, void *); // 0x753cb8
    static void __fastcall SetGenderCode(Self *self, void *, uint32_t gender); // 0x754d8e
    static uint32_t __fastcall GetGenderCode(Self *self, void *); // 0x753e6e
    static void __fastcall SetSpecies(Self *self, void *, uint32_t species); // 0x7555a6
    static uint32_t __fastcall GetAllowedParts(Self *self, void *); // 0x753ccf
    static Outfit *__fastcall GetOutfit(Self *self, void *); // 0x753dae
    static void __fastcall SetSkinTone(Self *self, void *, const Key *tone); // 0x755523
    static const Key *__fastcall GetSkinTone(Self *self, void *); // 0x7540f2
    static void __fastcall SetEyeColor(Self *self, void *, const Key *color); // 0x754836
    static const Key *__fastcall GetEyeColor(Self *self, void *); // 0x753e62
    static void __fastcall SetAltEyeColor(Self *self, void *, const Key *color); // 0x7550e1
    static const Key *__fastcall GetAltEyeColor(Self *self, void *); // 0x75403d
    static void __fastcall SetCoatFlags(Self *self, void *, uint32_t flags, uint32_t force); // 0x75528f
    static uint32_t __fastcall GetCoatFlags(Self *self, void *); // 0x754058
    static bool __fastcall SetCoatLayers(Self *self, void *, const CoatLayers &layers, uint32_t force); // 0x755301
    static const CoatLayers *__fastcall GetCoatLayers(Self *self, void *); // 0x754067
    static void __fastcall SetPsdNames(Self *self, void *, const Names &names); // 0x755448
    static const Names *__fastcall GetPsdNames(Self *self, void *); // 0x754085
    static void __fastcall SetPbdNames(Self *self, void *, const Names &names, uint32_t force); // 0x755211
    static const Names *__fastcall GetPbdNames(Self *self, void *); // 0x754049
    static void __fastcall SetPaccNames(Self *self, void *, const Names &names, uint32_t force); // 0x755077
    static const Names *__fastcall GetPaccNames(Self *self, void *); // 0x75402e
    // 0x754633
    static void __fastcall SetPetBodyOption(Self *self, void *, uint32_t index, const Key *option, uint32_t force);
    static const Key *__fastcall GetPetBodyOption(Self *self, void *, uint32_t index); // 0x753d7c
    // 0x755386
    static void __fastcall SetCoatShapeMod(Self *self, void *, const nTSCASCore::CoatShapeMod &mod, uint32_t force);
    static const nTSCASCore::CoatShapeMod *__fastcall GetCoatShapeMod(Self *self, void *); // 0x754076
    static void __fastcall SetHairKey(Self *self, void *, const Key *key, uint32_t category); // 0x7554a5
    static const Key *__fastcall GetHairKey(Self *self, void *, uint32_t category); // 0x75409c
    static void __fastcall LoadHairKeys(Self *self, void *, Outfit *outfit); // 0x754e3d
    static void __fastcall SetOverlayKey(Self *self, void *, Key key, uint32_t layer, uint32_t category); // 0x7554d7
    static const SimOverlayKeys *__fastcall GetOverlayKeys(Self *self, void *, uint32_t category); // 0x7540b2
    // 0x7540c8
    static SimOverlayKeys *__fastcall CopyOverlayKeys(Self *self, void *, SimOverlayKeys *out, uint32_t category);
    static void __fastcall LoadOverlayKeys(Self *self, void *, Outfit *outfit); // 0x754f26
    static uint32_t __fastcall GetCategory(Self *self, void *); // 0x753e38
    static void __fastcall SetCategory(Self *self, void *, uint32_t category); // 0x754813
    static bool __fastcall GetAllCategories(Self *self, void *); // 0x753d9f
    static void __fastcall SetAllCategories(Self *self, void *, uint32_t all); // 0x7547fe
    static void __fastcall SetPersonality(Self *self, void *, uint16_t trait, int16_t value); // 0x755053
    static int16_t __fastcall GetPersonality(Self *self, void *, uint16_t trait); // 0x754009 (eax-width: 0x753fde sets ax)
    static void __fastcall SetPersonData(Self *self, void *, int16_t field, int16_t value); // 0x754f9a
    static int16_t __fastcall GetPersonData(Self *self, void *, int16_t field); // 0x753fde
    static void __fastcall SetAspiration(Self *self, void *, int16_t aspiration); // 0x754622
    static int16_t __fastcall GetAspiration(Self *self, void *); // 0x753cf3
    static void __fastcall SetStarSign(Self *self, void *, int16_t sign); // 0x7555df
    static int16_t __fastcall GetStarSign(Self *self, void *); // 0x754120
    static bool __fastcall ShowsHiddenContent(Self *self, void *); // 0x753edd
    static bool __fastcall Init(Self *self, void *); // 0x75412b
    static bool __fastcall Shutdown(Self *self, void *); // 0x755601
    static int32_t __fastcall CreateSim(Self *self, void *, uint32_t age, uint32_t gender); // 0x753be3
    static int32_t __fastcall CopySim(Self *self, void *, int32_t neighborId); // 0x753363
    static uint32_t __fastcall GetAgeCount(Self *self, void *); // 0x753d40
    static uint32_t __fastcall GetAgeAt(Self *self, void *, uint32_t index); // 0x753cfe
    static uint32_t __fastcall GetGenderCount(Self *self, void *); // 0x753d6f
    static uint32_t __fastcall GetGenderAt(Self *self, void *, uint32_t index); // 0x753d50
    static void __fastcall SaveEditedSim(Self *self, void *); // 0x7542b4
    static void __fastcall SaveSim(Self *self, void *, SimEditorData *sim, uint32_t outfitJob); // 0x7542ce
    static void __fastcall DestroyGenePair(nTSGenetics::GenePair *pair, void *); // 0x2cbb50: 127 callers not ours yet
};
