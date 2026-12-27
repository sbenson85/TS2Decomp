// cTSUISimEditorBase (ui/cTSUISimEditorBase.h): what the Sim looks like. Built /O1 as the game's.
#include "ui/cTSUISimEditorBase.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSSkinBase.h" // GetZeroResourceKey
#include "simantics/GscObjectFlags.h" // ResourceKeysDiffer
#include "ts/cTSGeneticsManager.h"    // GenePair
#include "ui/CoatEquality.h"
#include "ui/SimEditorCodes.h"
#include "ui/SimEditorData.h"
#include "ui/cTSWinProcVanityDialogHelpers.h" // AsSkinKey

using namespace nTSCASCore;
using vanity::AsSkinKey;

namespace {
// What cITSSimDNA::CaptureAppearance takes over from an outfit.
enum DNAAppearance : uint32_t {
    kDNAAltEyeColor = 0x2,
    kDNAPetBodyOptions = 0x4,
    kDNACoatShape = 0x10,
    kDNACoatFlags = 0x20,
    kDNACoatLayers = 0x40,
    kDNAPsdNames = 0x80,
    kDNAPbdNames = 0x100,
};
constexpr uint32_t kEyeColorGene = 3;

void CaptureAppearance(SimEditorData &sim, DNAAppearance what)
{
    if (sim.mDNA) sim.mDNA->CaptureAppearance(sim.mOutfit.Get(), what);
}

bool KeysDiffer(const cGZPersistResourceKey *a, const cGZPersistResourceKey *b)
{
    return gscflags::ResourceKeysDiffer(AsSkinKey(a), AsSkinKey(b));
}

// The ears or the tail of an outfit replaced, with what was worn on them.
void ReplacePetBodyOption(cITSSimOutfitData *outfit, uint32_t index, const cGZPersistResourceKey *option)
{
    if (index == 0) outfit->ClearPartKeys(kEarParts, kAllCategories);
    if (index == 1) outfit->ClearPartKeys(kTailParts, kAllCategories);
    outfit->SetPetBodyOption(index, *option);
}
} // namespace

uint32_t cTSUISimEditorBase::GetAllowedParts()
{
    if (Outfit *const outfit = GetOutfit()) return outfit->GetAllowedParts();
    return DefaultAllowedParts(GetSpecies());
}

cTSUISimEditorBase::Outfit *cTSUISimEditorBase::GetOutfit()
{
    const SimEditorData *const sim = GetShownSim();
    return sim ? sim->mOutfit.Get() : nullptr;
}

void cTSUISimEditorBase::CopyLookFrom(Outfit *outfit, uint32_t aspects)
{
    if (aspects & (kAspectCoatFlags | kAspectFace)) SetCoatFlags(outfit->GetCoatFlags(), true);
    if (aspects & (kAspectCoatShape | kAspectFace)) {
        for (uint32_t index = 0; index < kPetBodyOptionCount; ++index)
            SetPetBodyOption(index, outfit->GetPetBodyOption(index), false);
        SetCoatShapeMod(*outfit->GetCoatShapeMod(), true);
        SetPsdNames(*outfit->GetPsdNames());
        SetPbdNames(*outfit->GetPbdNames(), true);
    }
    if (aspects & kAspectAccessories) SetPaccNames(*outfit->GetPaccNames(), true);
    if (aspects & (kAspectCoatLayers | kAspectFace)) SetCoatLayers(*outfit->GetCoatLayers(), true);
    if (aspects & (kAspectEyeColor | kAspectCoatLayers | kAspectFace)) {
        SetEyeColor(outfit->GetEyeColor());
        SetAltEyeColor(outfit->GetAltEyeColor());
    }
    MarkChanged(kChangedLook);
}

// ---- colours ----

void cTSUISimEditorBase::SetSkinTone(const Key *tone)
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim || !sim->mOutfit || !KeysDiffer(sim->mOutfit->GetSkinTone(), tone)) return;
    sim->mOutfit->SetSkinTone(*tone);
    MarkChanged(kChangedSkinTone);
}

const cTSUISimEditorBase::Key *cTSUISimEditorBase::GetSkinTone() { return GetOutfit()->GetSkinTone(); }

void cTSUISimEditorBase::SetEyeColor(const Key *color)
{
    if (IsZeroKey(AsSkinKey(color))) return;
    SimEditorData *const sim = GetEditedSim();
    if (!sim) return;

    GZServiceString text;
    SkinKeyToText(color, &text);
    if (sim->mDNA) {
        nTSGenetics::GenePair alleles(sim->mDNA.Get(), kEyeColorGene);
        alleles.SetFirst(new cRZString(text.c_str()));
        alleles.SetSecond(new cRZString(text.c_str()));
        alleles.StoreIn(sim->mDNA.Get(), kEyeColorGene);
    }

    const Key old = *sim->mOutfit->GetEyeColor();
    if (!KeysDiffer(&old, color)) return;
    sim->mOutfit->SetEyeColor(*color);
    MarkChanged(kChangedEyeColor);
    if (!mBody) return;
    if (!IsZeroKey(AsSkinKey(&old))) {
        SkinKeyToText(&old, &text);
        mBody->ApplyGuidText(text.c_str(), 0, 0);
        SkinKeyToText(color, &text);
    }
    mBody->ApplyGuidText(text.c_str(), 1, 0);
    SetBodyAltEyeColor(mSpecies != kEditorHuman ? sim->mOutfit->GetAltEyeColor() : GetZeroResourceKey(),
                       sim->mOutfit->GetEyeColor());
}

const cTSUISimEditorBase::Key *cTSUISimEditorBase::GetEyeColor() { return GetOutfit()->GetEyeColor(); }

void cTSUISimEditorBase::SetAltEyeColor(const Key *color)
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim || mSpecies == kEditorHuman) return;
    if (!KeysDiffer(sim->mOutfit->GetAltEyeColor(), color)) return;
    sim->mOutfit->SetAltEyeColor(*color);
    CaptureAppearance(*sim, kDNAAltEyeColor);
    MarkChanged(kChangedEyeColor);
    if (mBody) SetBodyAltEyeColor(color, sim->mOutfit->GetEyeColor());
}

// The body has a second eye colour only when it is another one.
void cTSUISimEditorBase::SetBodyAltEyeColor(const Key *alternative, const Key *color)
{
    const bool other = !IsZeroKey(AsSkinKey(alternative)) && KeysDiffer(alternative, color);
    mBody->StoreBlockD8(other ? alternative : GetZeroResourceKey());
}

const cTSUISimEditorBase::Key *cTSUISimEditorBase::GetAltEyeColor() { return GetOutfit()->GetAltEyeColor(); }

// ---- a pet's coat ----

void cTSUISimEditorBase::SetCoatFlags(uint32_t flags, bool force)
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim || (sim->mOutfit->GetCoatFlags() == flags && !force)) return;
    sim->mOutfit->SetCoatFlags(flags);
    MarkChanged(kChangedLook);
    if (mBody) mBody->StoreDword108(flags);
    CaptureAppearance(*sim, kDNACoatFlags);
}

uint32_t cTSUISimEditorBase::GetCoatFlags() { return GetOutfit()->GetCoatFlags(); }

bool cTSUISimEditorBase::SetCoatLayers(const CoatLayers &layers, bool force)
{
    if (layers.empty()) return false;
    SimEditorData *const sim = GetEditedSim();
    if (!sim || (*sim->mOutfit->GetCoatLayers() == layers && !force)) return false;
    sim->mOutfit->SetCoatLayers(layers);
    MarkChanged(kChangedLook);
    if (mBody) mBody->PushKind5(&layers);
    CaptureAppearance(*sim, kDNACoatLayers);
    return true;
}

const cTSUISimEditorBase::CoatLayers *cTSUISimEditorBase::GetCoatLayers() { return GetOutfit()->GetCoatLayers(); }

namespace {
bool SameNames(const cITSUISimEditor::Names &a, const cITSUISimEditor::Names &b)
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](const cRZString &x, const cRZString &y) { return x.mString == y.mString; });
}
} // namespace

void cTSUISimEditorBase::SetPsdNames(const Names &names)
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim) return;
    sim->mOutfit->SetPsdNames(names);
    MarkChanged(kChangedLook);
    if (mBody) mBody->ApplyModifierTexts(&names);
    CaptureAppearance(*sim, kDNAPsdNames);
}

const cTSUISimEditorBase::Names *cTSUISimEditorBase::GetPsdNames() { return GetOutfit()->GetPsdNames(); }

void cTSUISimEditorBase::SetPbdNames(const Names &names, bool force)
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim || (SameNames(*sim->mOutfit->GetPbdNames(), names) && !force)) return;
    sim->mOutfit->SetPbdNames(names);
    MarkChanged(kChangedLook);
    if (mBody) mBody->ApplyNamesValue0B(&names);
    CaptureAppearance(*sim, kDNAPbdNames);
}

const cTSUISimEditorBase::Names *cTSUISimEditorBase::GetPbdNames() { return GetOutfit()->GetPbdNames(); }

void cTSUISimEditorBase::SetPaccNames(const Names &names, bool force)
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim || (SameNames(*sim->mOutfit->GetPaccNames(), names) && !force)) return;
    sim->mOutfit->SetPaccNames(names);
    MarkChanged(kChangedLook);
    if (mBody) mBody->ApplyNamesValue5(&names);
}

const cTSUISimEditorBase::Names *cTSUISimEditorBase::GetPaccNames() { return GetOutfit()->GetPaccNames(); }

void cTSUISimEditorBase::SetPetBodyOption(uint32_t index, const Key *option, bool force)
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim || GetSpecies() == kEditorHuman) return;
    if (index == 0 && GetSpecies() == kEditorCat) return;

    const auto needed = [&](Outfit *outfit) { return KeysDiffer(outfit->GetPetBodyOption(index), option) || force; };
    if (sim->mOutfit && needed(sim->mOutfit.Get())) {
        ReplacePetBodyOption(sim->mOutfit.Get(), index, option);
        CaptureAppearance(*sim, kDNAPetBodyOptions);
    }
    for (uint32_t age = 0; age < GetAgeCount(); ++age) {
        for (uint32_t gender = 0; gender < GetGenderCount(); ++gender) {
            const uint32_t genderCode = GetGenderAt(gender);
            const uint32_t ageCode = GetAgeAt(age);
            Outfit *const outfit = sim->OutfitFor(ageCode, genderCode, true);
            if (outfit && needed(outfit)) ReplacePetBodyOption(outfit, index, option);
        }
    }
    if (mBody) mBody->StoreKey(index, option);
    MarkChanged(kChangedLook);
}

const cTSUISimEditorBase::Key *cTSUISimEditorBase::GetPetBodyOption(uint32_t index)
{
    const SimEditorData *const sim = GetEditedSim();
    return sim && sim->mOutfit ? sim->mOutfit->GetPetBodyOption(index) : GetZeroResourceKey();
}

void cTSUISimEditorBase::SetCoatShapeMod(const CoatShapeMod &mod, bool force)
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim || GetSpecies() == kEditorHuman) return;
    if (*sim->mOutfit->GetCoatShapeMod() == mod && !force) return;
    sim->mOutfit->SetCoatShapeMod(mod);
    MarkChanged(kChangedLook);
    if (mBody) mBody->PushKind6(reinterpret_cast<const NamedWeight *>(&mod)); // the same name and weight
    CaptureAppearance(*sim, kDNACoatShape);
}

const CoatShapeMod *cTSUISimEditorBase::GetCoatShapeMod() { return GetOutfit()->GetCoatShapeMod(); }

// ---- hair and overlays by category ----

void cTSUISimEditorBase::SetHairKey(const Key *key, uint32_t category)
{
    GetEditedSim()->SetHairKey(category, key, SimEditorData::kHairOfOwnGender);
    ApplyHair(key, category);
}

const cTSUISimEditorBase::Key *cTSUISimEditorBase::GetHairKey(uint32_t category) { return GetShownSim()->HairKey(category); }

void cTSUISimEditorBase::LoadHairKeys(Outfit *outfit)
{
    for (uint32_t category = 0; category < kOutfitCategoryCount; ++category) {
        const ResourceKeyVector *const hair = outfit->FindPartKeys(kPartHair, 1u << category);
        if (hair && !hair->empty())
            GetEditedSim()->SetHairKey(category, &hair->front(), SimEditorData::kHairOfOwnGender);
    }
}

void cTSUISimEditorBase::SetOverlayKey(Key key, uint32_t layer, uint32_t category)
{
    GetEditedSim()->SetOverlayKey(category, layer, key);
    ApplyOverlay(key, category, layer);
}

const SimOverlayKeys *cTSUISimEditorBase::GetOverlayKeys(uint32_t category) { return GetShownSim()->OverlayKeys(category); }

SimOverlayKeys cTSUISimEditorBase::CopyOverlayKeys(uint32_t category) { return *GetShownSim()->OverlayKeys(category); }

void cTSUISimEditorBase::LoadOverlayKeys(Outfit *outfit)
{
    // The original looks for each category's accessories, and makes and drops an empty list of overlays when there are any.
    for (uint32_t category = 0; category < kOutfitCategoryCount; ++category)
        outfit->FindPartKeys(kPartAccessory, 1u << category);
}

uint32_t cTSUISimEditorBase::GetCategory() { return GetEditedSim()->mCategory; }
void cTSUISimEditorBase::SetCategory(uint32_t category) { GetEditedSim()->mCategory = category; }
bool cTSUISimEditorBase::GetAllCategories() { return GetEditedSim()->mAllCategories; }
void cTSUISimEditorBase::SetAllCategories(bool all) { GetEditedSim()->mAllCategories = all; }
