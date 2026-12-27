#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZRefCount.h"
#include "ui/SimEditorData.h"
#include "ui/cTSUISimEditorBase.h"

#include <cstddef>
#include <cstdint>

// cTSUISimEditorLite (0x320 bytes; RVAs 1.18.0.187): the sim editor the game's dialogs use (mirrors, clothes, presents):
// one Sim, whose changes are put on at once. Class id 0xaceca13c makes one, without features. cTSWinProcSimEditorDialog
// derives from it.
//   +0x00 cRZUnknown (game vtable 0xddc0ac, 6 slots)
//   +0x08 cTSUISimEditorBase (game vtable 0xddc0c8, 95 slots)
//
// A real class: the constructor, the destructor and every slot body of its own are hooked to ours.
class cTSUISimEditorLite : public cRZUnknown, public cTSUISimEditorBase {
public:
    static constexpr uint32_t kSize = 0x320;
    static constexpr uint32_t kOriginalUnknownVTable = 0xddc0ac;
    static constexpr uint32_t kOriginalEditorVTable = 0xddc0c8;

    // What the window is told (WindowMessage::kCommand, param1).
    static constexpr uint32_t kCommandRefreshed = 0x4ea5bac5;       // param2, param3: Refresh's
    static constexpr uint32_t kCommandComponentChange = 0xaea5b721; // param2: what

    explicit cTSUISimEditorLite(uint32_t features); // 0x5eb16c: SimEditorFeature bits
    ~cTSUISimEditorLite() noexcept override;        // 0x5eb234 (deleting destructor 0x5eb2b0)
    cTSUISimEditorLite(const cTSUISimEditorLite &) = delete;
    cTSUISimEditorLite &operator=(const cTSUISimEditorLite &) = delete;

    // 0x5eb4cb (__cdecl): the class's factory: a new editor without features, not counted; null without memory.
    static cITSUISimEditor *__cdecl Create();

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x5eb60f (the editor face's thunk 0x5eb645)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // cITSUISimEditor (+0x08)
    void Refresh(bool rebuild, bool repaint) override;                          // slot 3, 0x5ebad9
    void MergeOutfit(Outfit *outfit) override;                                  // slot 5, 0x5eb58b
    void SetValidParts(uint32_t parts) override;                                // slot 6, 0x5eba0e
    bool WearsPart(const Key &key, uint32_t parts, uint32_t category) override; // slot 12, 0x5eb529
    void NotifyComponentChange(uint32_t what) override;                         // slot 18, 0x5ebb25
    void SetOutfit(Outfit *outfit) override;                                    // slot 20, 0x5eb88f
    void HoldOutfit(Outfit *outfit) override;                                   // slot 21, 0x5eb98a
    void SetSpecies(uint32_t species) override;                                 // slot 27, 0x5eba1b
    void SetHairTone(const Key *tone) override;                                 // slot 32, 0x5eb729
    const Key *GetHairTone() override;                                          // slot 33, 0x5eb51a
    const Key *GetShownHairTone() override;                                     // slot 34, 0x5eb512
    void WearPart(const Key &key, uint32_t category, uint32_t parts) override;  // slot 66, 0x5eb64d
    void SetActiveCategory(uint32_t category) override;                         // slot 67, 0x5eba4d
    void SetWindow(ifaces::cIGZWin *window) override;                           // slot 77, 0x5eba42
    ifaces::cIGZWin *GetWindow() override;                                      // slot 78, 0x5eb522
    SimEditorData *GetShownSim() override { return &mSim; }                     // slot 79 (folded 0x1c6e40)
    SimEditorData *GetEditedSim() override { return &mSim; }                    // slot 80 (the same)
    void ApplyHair(const Key *key, uint32_t category) override;                 // slot 81, 0x5eb6a6
    void ApplyOverlay(Key key, uint32_t category, uint32_t layer) override;     // slot 82, 0x5eb862
    int32_t CreateSim(uint32_t age, uint32_t gender) override;                  // slot 85, 0x5eb2f1: and edits it
    int32_t CopySim(int32_t neighborId) override;                               // slot 86, 0x5eb2d2: and edits it
    void RemoveSim(int32_t neighborId) override;                                // slot 87, 0x5eb346
    void RemoveEditedSim() override;                                            // slot 88, 0x5eb314

protected:
    SimEditorData mSim; // +0x038

private:
    friend struct cTSUISimEditorLiteAdapters;

    void LoadWornHair(Outfit *outfit); // 0x5eb6db
    void EditOutfitOf(Outfit *source); // the species, age and gender of SetOutfit and HoldOutfit

    cRZAutoRefCount<Outfit> mMerged;                  // +0x310: MergeOutfit's
    uint32_t mValidParts = ~0u;                       // +0x314: OutfitAspect bits of it
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;         // +0x318
    uint16_t mActiveCategory = nTSCASCore::kCategoryCasual1; // +0x31c
};
static_assert(sizeof(cTSUISimEditorLite) == cTSUISimEditorLite::kSize, "cTSUISimEditorLite size");

// 0x5eb569 (__cdecl): whether a hair tone is one of the game's own five, a key of a number from 1 to 5 alone.
bool __cdecl IsStandardHairTone(const cGZPersistResourceKey *tone);

// 0x5eb3cd (__cdecl): when the outfit has nothing on `part` in a category, puts on the first piece of clothing the CAS
// system finds for it.
void __cdecl FillMissingPart(nTSCASCore::cITSSimOutfitData *outfit, uint32_t category, uint32_t part);

// The RVA hooks' entry points: `this` in ecx (the face each slot belongs to), our bodies run without virtual dispatch.
struct cTSUISimEditorLiteAdapters {
    using Self = cTSUISimEditorLite;
    using Face = cTSUISimEditorBase;
    using Key = cITSUISimEditor::Key;
    using Outfit = cITSUISimEditor::Outfit;

    static Self *__fastcall Construct(Self *self, void *, uint32_t features);                               // 0x5eb16c
    static void __fastcall Destroy(Self *self, void *);                                                     // 0x5eb234
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                         // 0x5eb2b0
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);                   // 0x5eb60f
    static void __fastcall LoadWornHair(Self *self, void *, Outfit *outfit);                                // 0x5eb6db
    static void __fastcall Refresh(Face *face, void *, uint32_t rebuild, uint32_t repaint);                 // 0x5ebad9
    static void __fastcall MergeOutfit(Face *face, void *, Outfit *outfit);                                 // 0x5eb58b
    static void __fastcall SetValidParts(Face *face, void *, uint32_t parts);                               // 0x5eba0e
    static bool __fastcall WearsPart(Face *face, void *, const Key &key, uint32_t parts, uint32_t category); // 0x5eb529
    static void __fastcall NotifyComponentChange(Face *face, void *, uint32_t what);                        // 0x5ebb25
    static void __fastcall SetOutfit(Face *face, void *, Outfit *outfit);                                   // 0x5eb88f
    static void __fastcall HoldOutfit(Face *face, void *, Outfit *outfit);                                  // 0x5eb98a
    static void __fastcall SetSpecies(Face *face, void *, uint32_t species);                                // 0x5eba1b
    static void __fastcall SetHairTone(Face *face, void *, const Key *tone);                                // 0x5eb729
    static const Key *__fastcall GetHairTone(Face *face);                                                   // 0x5eb51a
    static const Key *__fastcall GetShownHairTone(Face *face);                                              // 0x5eb512
    static void __fastcall WearPart(Face *face, void *, const Key &key, uint32_t category, uint32_t parts); // 0x5eb64d
    static void __fastcall SetActiveCategory(Face *face, void *, uint32_t category);                        // 0x5eba4d
    static void __fastcall SetWindow(Face *face, void *, ifaces::cIGZWin *window); // 0x5eba42 (eax-ignored: &mWindow)
    static ifaces::cIGZWin *__fastcall GetWindow(Face *face);                                               // 0x5eb522
    static void __fastcall ApplyHair(Face *face, void *, const Key *key, uint32_t category);                // 0x5eb6a6
    static void __fastcall ApplyOverlay(Face *face, void *, Key key, uint32_t category, uint32_t layer);    // 0x5eb862
    static int32_t __fastcall CreateSim(Face *face, void *, uint32_t age, uint32_t gender);                 // 0x5eb2f1
    static int32_t __fastcall CopySim(Face *face, void *, int32_t neighborId);                              // 0x5eb2d2
    static void __fastcall RemoveSim(Face *face, void *, int32_t neighborId);                               // 0x5eb346
    static void __fastcall RemoveEditedSim(Face *face);                                                     // 0x5eb314
};
