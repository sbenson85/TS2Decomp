// The entry points of cTSUISimEditorBase's hooks (ui/cTSUISimEditorBase.h).
#include "ui/cTSUISimEditorBase.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASSystem.h"
#include "ts/cTSGeneticsManager.h" // GenePair

// The constructor under the name its hook uses.
#pragma comment(linker, "/alternatename:_cTSUISimEditorBase_Constructor=??0cTSUISimEditorBase@@QAE@I@Z")

void __fastcall cTSUISimEditorBaseAdapters::Destroy(Self *self, void *) { self->cTSUISimEditorBase::~cTSUISimEditorBase(); }
bool __fastcall cTSUISimEditorBaseAdapters::HasFeature(const Self *self, void *, uint32_t features, uint32_t all)
{
    return self->HasFeature(features, (all & 0xff) != 0);
}
uint32_t __fastcall cTSUISimEditorBaseAdapters::Random(Self *self, void *, uint32_t count) { return self->Random(count); }
void __fastcall cTSUISimEditorBaseAdapters::Refresh(Self *self, void *, uint32_t rebuild, uint32_t repaint)
{
    self->Self::Refresh((rebuild & 0xff) != 0, (repaint & 0xff) != 0);
}
void __fastcall cTSUISimEditorBaseAdapters::MarkChanged(Self *self, void *, int32_t changes)
{
    self->Self::MarkChanged(changes);
}
void __fastcall cTSUISimEditorBaseAdapters::ClearChanged(Self *self, void *) { self->Self::ClearChanged(); }
void __fastcall cTSUISimEditorBaseAdapters::ApplyBodyToModel(Self *self, void *) { self->Self::ApplyBodyToModel(); }
void __fastcall cTSUISimEditorBaseAdapters::CopyLookFrom(Self *self, void *, Outfit *outfit, uint32_t aspects)
{
    self->Self::CopyLookFrom(outfit, aspects);
}
void __fastcall cTSUISimEditorBaseAdapters::SetAgeCode(Self *self, void *, uint32_t age)
{
    self->Self::SetAgeCode(age);
}
uint32_t __fastcall cTSUISimEditorBaseAdapters::GetAgeCode(Self *self, void *) { return self->Self::GetAgeCode(); }
void __fastcall cTSUISimEditorBaseAdapters::SetGenderCode(Self *self, void *, uint32_t gender)
{
    self->Self::SetGenderCode(gender);
}
uint32_t __fastcall cTSUISimEditorBaseAdapters::GetGenderCode(Self *self, void *)
{
    return self->Self::GetGenderCode();
}
void __fastcall cTSUISimEditorBaseAdapters::SetSpecies(Self *self, void *, uint32_t species)
{
    self->Self::SetSpecies(species);
}
uint32_t __fastcall cTSUISimEditorBaseAdapters::GetAllowedParts(Self *self, void *)
{
    return self->Self::GetAllowedParts();
}
cTSUISimEditorBaseAdapters::Outfit *__fastcall cTSUISimEditorBaseAdapters::GetOutfit(Self *self, void *)
{
    return self->Self::GetOutfit();
}
void __fastcall cTSUISimEditorBaseAdapters::SetSkinTone(Self *self, void *, const Key *tone)
{
    self->Self::SetSkinTone(tone);
}
const cTSUISimEditorBaseAdapters::Key *__fastcall cTSUISimEditorBaseAdapters::GetSkinTone(Self *self, void *)
{
    return self->Self::GetSkinTone();
}
void __fastcall cTSUISimEditorBaseAdapters::SetEyeColor(Self *self, void *, const Key *color)
{
    self->Self::SetEyeColor(color);
}
const cTSUISimEditorBaseAdapters::Key *__fastcall cTSUISimEditorBaseAdapters::GetEyeColor(Self *self, void *)
{
    return self->Self::GetEyeColor();
}
void __fastcall cTSUISimEditorBaseAdapters::SetAltEyeColor(Self *self, void *, const Key *color)
{
    self->Self::SetAltEyeColor(color);
}
const cTSUISimEditorBaseAdapters::Key *__fastcall cTSUISimEditorBaseAdapters::GetAltEyeColor(Self *self, void *)
{
    return self->Self::GetAltEyeColor();
}
void __fastcall cTSUISimEditorBaseAdapters::SetCoatFlags(Self *self, void *, uint32_t flags, uint32_t force)
{
    self->Self::SetCoatFlags(flags, (force & 0xff) != 0);
}
uint32_t __fastcall cTSUISimEditorBaseAdapters::GetCoatFlags(Self *self, void *)
{
    return self->Self::GetCoatFlags();
}
bool __fastcall cTSUISimEditorBaseAdapters::SetCoatLayers(Self *self, void *, const CoatLayers &layers,
    uint32_t force)
{
    return self->Self::SetCoatLayers(layers, (force & 0xff) != 0);
}
const cTSUISimEditorBaseAdapters::CoatLayers *__fastcall cTSUISimEditorBaseAdapters::GetCoatLayers(Self *self, void *)
{
    return self->Self::GetCoatLayers();
}
void __fastcall cTSUISimEditorBaseAdapters::SetPsdNames(Self *self, void *, const Names &names)
{
    self->Self::SetPsdNames(names);
}
const cTSUISimEditorBaseAdapters::Names *__fastcall cTSUISimEditorBaseAdapters::GetPsdNames(Self *self, void *)
{
    return self->Self::GetPsdNames();
}
void __fastcall cTSUISimEditorBaseAdapters::SetPbdNames(Self *self, void *, const Names &names, uint32_t force)
{
    self->Self::SetPbdNames(names, (force & 0xff) != 0);
}
const cTSUISimEditorBaseAdapters::Names *__fastcall cTSUISimEditorBaseAdapters::GetPbdNames(Self *self, void *)
{
    return self->Self::GetPbdNames();
}
void __fastcall cTSUISimEditorBaseAdapters::SetPaccNames(Self *self, void *, const Names &names, uint32_t force)
{
    self->Self::SetPaccNames(names, (force & 0xff) != 0);
}
const cTSUISimEditorBaseAdapters::Names *__fastcall cTSUISimEditorBaseAdapters::GetPaccNames(Self *self, void *)
{
    return self->Self::GetPaccNames();
}
void __fastcall cTSUISimEditorBaseAdapters::SetPetBodyOption(Self *self, void *, uint32_t index, const Key *option,
    uint32_t force)
{
    self->Self::SetPetBodyOption(index, option, (force & 0xff) != 0);
}
const cTSUISimEditorBaseAdapters::Key *__fastcall cTSUISimEditorBaseAdapters::GetPetBodyOption(Self *self, void *,
    uint32_t index)
{
    return self->Self::GetPetBodyOption(index);
}
void __fastcall cTSUISimEditorBaseAdapters::SetCoatShapeMod(Self *self, void *, const nTSCASCore::CoatShapeMod &mod,
    uint32_t force)
{
    self->Self::SetCoatShapeMod(mod, (force & 0xff) != 0);
}
const nTSCASCore::CoatShapeMod *__fastcall cTSUISimEditorBaseAdapters::GetCoatShapeMod(Self *self, void *)
{
    return self->Self::GetCoatShapeMod();
}
void __fastcall cTSUISimEditorBaseAdapters::SetHairKey(Self *self, void *, const Key *key, uint32_t category)
{
    self->Self::SetHairKey(key, category);
}
const cTSUISimEditorBaseAdapters::Key *__fastcall cTSUISimEditorBaseAdapters::GetHairKey(Self *self, void *,
    uint32_t category)
{
    return self->Self::GetHairKey(category);
}
void __fastcall cTSUISimEditorBaseAdapters::LoadHairKeys(Self *self, void *, Outfit *outfit)
{
    self->Self::LoadHairKeys(outfit);
}
void __fastcall cTSUISimEditorBaseAdapters::SetOverlayKey(Self *self, void *, Key key, uint32_t layer,
    uint32_t category)
{
    self->Self::SetOverlayKey(key, layer, category);
}
const SimOverlayKeys *__fastcall cTSUISimEditorBaseAdapters::GetOverlayKeys(Self *self, void *, uint32_t category)
{
    return self->Self::GetOverlayKeys(category);
}
SimOverlayKeys *__fastcall cTSUISimEditorBaseAdapters::CopyOverlayKeys(Self *self, void *, SimOverlayKeys *out,
                                                                        uint32_t category)
{
    return ::new (out) SimOverlayKeys(self->Self::CopyOverlayKeys(category));
}
void __fastcall cTSUISimEditorBaseAdapters::LoadOverlayKeys(Self *self, void *, Outfit *outfit)
{
    self->Self::LoadOverlayKeys(outfit);
}
uint32_t __fastcall cTSUISimEditorBaseAdapters::GetCategory(Self *self, void *) { return self->Self::GetCategory(); }
void __fastcall cTSUISimEditorBaseAdapters::SetCategory(Self *self, void *, uint32_t category)
{
    self->Self::SetCategory(category);
}
bool __fastcall cTSUISimEditorBaseAdapters::GetAllCategories(Self *self, void *)
{
    return self->Self::GetAllCategories();
}
void __fastcall cTSUISimEditorBaseAdapters::SetAllCategories(Self *self, void *, uint32_t all)
{
    self->Self::SetAllCategories((all & 0xff) != 0);
}
void __fastcall cTSUISimEditorBaseAdapters::SetPersonality(Self *self, void *, uint16_t trait, int16_t value)
{
    self->Self::SetPersonality(trait, value);
}
int16_t __fastcall cTSUISimEditorBaseAdapters::GetPersonality(Self *self, void *, uint16_t trait)
{
    return self->Self::GetPersonality(trait);
}
void __fastcall cTSUISimEditorBaseAdapters::SetPersonData(Self *self, void *, int16_t field, int16_t value)
{
    self->Self::SetPersonData(field, value);
}
int16_t __fastcall cTSUISimEditorBaseAdapters::GetPersonData(Self *self, void *, int16_t field)
{
    return self->Self::GetPersonData(field);
}
void __fastcall cTSUISimEditorBaseAdapters::SetAspiration(Self *self, void *, int16_t aspiration)
{
    self->Self::SetAspiration(aspiration);
}
int16_t __fastcall cTSUISimEditorBaseAdapters::GetAspiration(Self *self, void *)
{
    return self->Self::GetAspiration();
}
void __fastcall cTSUISimEditorBaseAdapters::SetStarSign(Self *self, void *, int16_t sign)
{
    self->Self::SetStarSign(sign);
}
int16_t __fastcall cTSUISimEditorBaseAdapters::GetStarSign(Self *self, void *) { return self->Self::GetStarSign(); }
bool __fastcall cTSUISimEditorBaseAdapters::ShowsHiddenContent(Self *self, void *)
{
    return self->Self::ShowsHiddenContent();
}
bool __fastcall cTSUISimEditorBaseAdapters::Init(Self *self, void *) { return self->Self::Init(); }
bool __fastcall cTSUISimEditorBaseAdapters::Shutdown(Self *self, void *) { return self->Self::Shutdown(); }
int32_t __fastcall cTSUISimEditorBaseAdapters::CreateSim(Self *self, void *, uint32_t age, uint32_t gender)
{
    return self->Self::CreateSim(age, gender);
}
int32_t __fastcall cTSUISimEditorBaseAdapters::CopySim(Self *self, void *, int32_t neighborId)
{
    return self->Self::CopySim(neighborId);
}
uint32_t __fastcall cTSUISimEditorBaseAdapters::GetAgeCount(Self *self, void *) { return self->Self::GetAgeCount(); }
uint32_t __fastcall cTSUISimEditorBaseAdapters::GetAgeAt(Self *self, void *, uint32_t index)
{
    return self->Self::GetAgeAt(index);
}
uint32_t __fastcall cTSUISimEditorBaseAdapters::GetGenderCount(Self *self, void *)
{
    return self->Self::GetGenderCount();
}
uint32_t __fastcall cTSUISimEditorBaseAdapters::GetGenderAt(Self *self, void *, uint32_t index)
{
    return self->Self::GetGenderAt(index);
}
void __fastcall cTSUISimEditorBaseAdapters::SaveEditedSim(Self *self, void *) { self->Self::SaveEditedSim(); }
void __fastcall cTSUISimEditorBaseAdapters::SaveSim(Self *self, void *, SimEditorData *sim, uint32_t outfitJob)
{
    self->Self::SaveSim(sim, outfitJob);
}
void __fastcall cTSUISimEditorBaseAdapters::DestroyGenePair(nTSGenetics::GenePair *pair, void *)
{
    pair->nTSGenetics::GenePair::~GenePair();
}
