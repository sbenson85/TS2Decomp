// cTSUISimEditorLite (ui/cTSUISimEditorLite.h). Built /O1 as the game's.
#include "ui/cTSUISimEditorLite.h"

#include "cas/AgeBits.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSCASSystem.h"
#include "cas/cTSSkinEntry.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h" // WindowMessage
#include "ifaces/cITSNeighborManager.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "simantics/GscObjectFlags.h" // ResourceKeysDiffer
#include "ts/cITSGlobals.h"
#include "ui/NeighborLookup.h"
#include "ui/cTSWinProcVanityDialogHelpers.h"

#include <algorithm>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSUISimEditorLite_vftable=??_7cTSUISimEditorLite@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUISimEditorLite_editor_vftable=??_7cTSUISimEditorLite@@6BcTSUISimEditorBase@@@")

using namespace nTSCASCore;
using vanity::AsSkinKey;
using vanity::CASSystem;

namespace {
constexpr uint32_t kOutfitClass = 0xac598eac;
constexpr uint32_t kSkinEntryIid = 0xebcf3e20;
constexpr uint32_t kEverything = ~0u; // CopyFrom's and SetValidParts' aspects

void MakeOutfit(cRZAutoRefCount<cITSSimOutfitData> &outfit)
{
    GZCOM()->GetClassObject(kOutfitClass, cITSSimOutfitData::kInterfaceId, outfit.AsPPVoid());
}

void ForgetNeighbor(cITSNeighbor *neighbor)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    if (ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager())
        neighbors->RemoveNeighbor(reinterpret_cast<ifaces::cITSNeighbor *>(neighbor));
}

void SendCommand(ifaces::cIGZWin *window, int32_t command, int32_t param2, uint32_t param3)
{
    WindowMessage message{WindowMessage::kCommand, command, param2, param3};
    window->DoMessage(&message);
}
} // namespace

bool __cdecl IsStandardHairTone(const cGZPersistResourceKey *tone)
{
    return tone->group == 0 && tone->instance == 0 && tone->resource == 0 && tone->type >= 1 && tone->type <= 5;
}

void __cdecl FillMissingPart(cITSSimOutfitData *outfit, uint32_t category, uint32_t part)
{
    if (outfit->HasPartKeys(part, category, false)) return;
    constexpr uint32_t kSkinFragments = 4;
    CASItemVector items;
    cITSCASSystem *const cas = CASSystem();
    const uint32_t species = outfit->GetSpecies();
    const cGZPersistResourceKey *const hairTone = outfit->GetHairTone();
    const cGZPersistResourceKey *const skinTone = outfit->GetSkinTone();
    const uint32_t genders = outfit->GetGenders();
    const uint32_t ages = outfit->GetAges();
    if (!cas->QueryFragments(nullptr, &items, ages, genders, AsSkinKey(skinTone), AsSkinKey(hairTone), species, part,
                             category, kSkinFragments, 0))
        return;
    for (const CASItem &item : items) {
        const CASRef held(item.refs[CASItem::kRefBinSkin]);
        if (!held) continue;
        outfit->AddPartKey(part, category, static_cast<cITSSkinEntry *>(held.Get())->GetSkinEntryBase()->GetKey());
        return;
    }
}

cTSUISimEditorLite::cTSUISimEditorLite(uint32_t features) : cTSUISimEditorBase(features)
{
    MakeOutfit(mSim.mOutfit);
    cTSUISimEditorBase::ClearChanged();
    cTSUISimEditorBase::SetAgeCode(kEditorAdult);
    cTSUISimEditorBase::SetGenderCode(0);
    cTSUISimEditorLite::SetSpecies(kEditorHuman);
}

cTSUISimEditorLite::~cTSUISimEditorLite() noexcept {}

cITSUISimEditor *__cdecl cTSUISimEditorLite::Create() { return new cTSUISimEditorLite(0); }

bool cTSUISimEditorLite::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cITSUISimEditor::kIid) return cRZUnknown::QueryInterface(riid, out);
    static_cast<cRZUnknown *>(this)->AddRef();
    *out = static_cast<cITSUISimEditor *>(this);
    return true;
}

// ---- telling the window ----

void cTSUISimEditorLite::Refresh(bool rebuild, bool repaint)
{
    cTSUISimEditorBase::Refresh(rebuild, repaint);
    if (mWindow) SendCommand(mWindow.Get(), static_cast<int32_t>(kCommandRefreshed), rebuild, repaint);
}

void cTSUISimEditorLite::NotifyComponentChange(uint32_t what)
{
    if (mWindow) SendCommand(mWindow.Get(), static_cast<int32_t>(kCommandComponentChange), static_cast<int32_t>(what), 0);
}

void cTSUISimEditorLite::SetWindow(ifaces::cIGZWin *window) { mWindow = window; }
ifaces::cIGZWin *cTSUISimEditorLite::GetWindow() { return mWindow.Get(); }

// ---- the outfit edited ----

void cTSUISimEditorLite::SetValidParts(uint32_t parts) { mValidParts = parts; }

void cTSUISimEditorLite::MergeOutfit(Outfit *outfit)
{
    if (!outfit) return;
    if (!mMerged) MakeOutfit(mMerged);
    mMerged->MergeFrom(outfit);
    mMerged->SetValidParts(mValidParts);
    mSim.mOutfit->MergeFrom(mMerged.Get());
    MarkChanged(kChangedClothes);
    MarkChanged(kChangedCategory);
}

void cTSUISimEditorLite::EditOutfitOf(Outfit *source)
{
    SetSpecies(SpeciesFlagsToCode(source->GetSpecies()));
    SetAgeCode(AgeFlagsToCode(source->GetAges()));
    SetGenderCode(GenderFlagsToCode(source->GetGenders()));
}

void cTSUISimEditorLite::SetOutfit(Outfit *outfit)
{
    if (!outfit) return;
    MakeOutfit(mSim.mOutfit);
    mSim.mOutfit->CopyFrom(outfit, kEverything);
    EditOutfitOf(outfit);
    SetHairTone(outfit->GetHairTone());
    SetSkinTone(outfit->GetSkinTone());
    SetEyeColor(outfit->GetEyeColor());
    LoadWornHair(outfit);
    if (mBody) mBody->CopyFrom(mSim.mOutfit.Get(), 1, 1, 1, 1, 1, 1);
    MarkChanged(kChangedEverything);
}

void cTSUISimEditorLite::HoldOutfit(Outfit *outfit)
{
    if (!outfit) return;
    mSim.mOutfit = outfit;
    EditOutfitOf(outfit);
    LoadWornHair(outfit);
    if (mBody) mBody->CopyFrom(outfit, 1, 1, 1, 1, 1, 1);
}

void cTSUISimEditorLite::LoadWornHair(Outfit *outfit)
{
    for (uint32_t category = 0; category < kOutfitCategoryCount; ++category) {
        const ResourceKeyVector *const hair = outfit->FindPartKeys(kPartHair, 1u << category);
        if (hair && !hair->empty()) mSim.SetHairKey(category, &hair->back(), SimEditorData::kHairOfOwnGender);
    }
}

bool cTSUISimEditorLite::WearsPart(const Key &key, uint32_t parts, uint32_t category)
{
    const ResourceKeyVector *const worn = mSim.mOutfit->FindPartKeys(parts, category);
    return worn && std::any_of(worn->begin(), worn->end(), [&key](const Key &each) {
        return !gscflags::ResourceKeysDiffer(AsSkinKey(&each), AsSkinKey(&key));
    });
}

void cTSUISimEditorLite::WearPart(const Key &key, uint32_t category, uint32_t parts)
{
    mSim.mOutfit->SetPartKey(parts, category, key);
    mSim.mOutfit->SetActiveCategory(category);
    // A top goes with a bottom, and the other way round.
    if (parts == kPartTop) FillMissingPart(mSim.mOutfit.Get(), category, kPartBottom);
    else if (parts == kPartBottom) FillMissingPart(mSim.mOutfit.Get(), category, kPartTop);
    MarkChanged(kChangedCategory);
}

void cTSUISimEditorLite::SetActiveCategory(uint32_t category)
{
    if (mActiveCategory == category) return;
    mActiveCategory = static_cast<uint16_t>(category);
    mSim.mOutfit->SetActiveCategory(category);
    MarkChanged(kChangedCategory);
    if (!mSim.mOutfit || !mSim.mOutfit->ApplyMeshOverlays(mActiveCategory)) return;
    cITSCASBodyPartSystem *const body = vanity::BodyPartSystem(); // not mBody: only an editor with the feature has that
    const uint32_t gender = GetGenderCode();
    const uint32_t age = GetAgeCode();
    body->ApplyAll(age, gender, 1, 0, 0, 0);
    MarkChanged(kChangedLook);
}

// ---- species, hair and overlays ----

void cTSUISimEditorLite::SetSpecies(uint32_t species)
{
    cTSUISimEditorBase::SetSpecies(species);
    if (GetChanges()) mSim.SetSpecies(species);
}

void cTSUISimEditorLite::SetHairTone(const Key *tone)
{
    if (IsStandardHairTone(tone)) mSim.mOutfit->SetHairTone(*tone);
    MarkChanged(kChangedHairTone);

    // The hair worn, in the outfit's new tone.
    const Key hair = *GetHairKey(0);
    cRZAutoRefCount<cITSSkinEntry> entry;
    if (!CASSystem()->LoadResource(AsSkinKey(&hair), kSkinEntryIid, entry.AsPPVoid())) return;
    const Key skinTone = *GetSkinTone();
    cITSCASSystem *const cas = CASSystem();
    const Key *const hairTone = mSim.mOutfit->GetHairTone();
    const uint32_t genders = PartSubKindCode(GetGenderCode());
    const uint32_t ages = PartKindBit(GetAgeCode());
    auto *const match = static_cast<cITSSkinEntry *>(
        cas->FindSkinPart(kPartHair, entry.Get(), ages, genders, AsSkinKey(&skinTone), AsSkinKey(hairTone), 0));
    if (!match) return;
    const Key matchKey = match->GetSkinEntryBase()->GetKey();
    mSim.SetHairKey(1, &matchKey, SimEditorData::kHairOfOwnGender);
}

const cTSUISimEditorLite::Key *cTSUISimEditorLite::GetHairTone() { return mSim.mOutfit->GetHairTone(); }
const cTSUISimEditorLite::Key *cTSUISimEditorLite::GetShownHairTone() { return GetHairTone(); }

void cTSUISimEditorLite::ApplyHair(const Key *key, uint32_t category)
{
    MarkChanged(kChangedClothes);
    CASSystem()->ApplyParts(mSim.mOutfit.Get(), AsSkinKey(key), category);
}

void cTSUISimEditorLite::ApplyOverlay(Key key, uint32_t category, uint32_t layer)
{
    MarkChanged(kChangedLook);
    CASSystem()->ApplyMeshOverlay(mSim.mOutfit.Get(), AsSkinKey(&key), category, layer);
}

// ---- making and removing the Sim ----

int32_t cTSUISimEditorLite::CreateSim(uint32_t age, uint32_t gender)
{
    const int32_t id = cTSUISimEditorBase::CreateSim(age, gender);
    mSim.SetNeighborById(id);
    return id;
}

int32_t cTSUISimEditorLite::CopySim(int32_t neighborId)
{
    const int32_t id = cTSUISimEditorBase::CopySim(neighborId);
    mSim.SetNeighborById(id);
    return id;
}

void cTSUISimEditorLite::RemoveSim(int32_t neighborId)
{
    const cRZAutoRefCount<cITSNeighbor> neighbor(NeighborById(neighborId));
    if (!neighbor) return;
    // ORIGINAL-BUG: 0x5eb37f compares the person data id with a neighbour id, so the Sim being edited stays when it is the
    // one removed (unless the two numbers happen to agree).
    if (mSim.mNeighbor && mSim.mNeighbor->GetPersonDataId() == static_cast<uint32_t>(neighborId)) mSim.Clear();
    ForgetNeighbor(neighbor.Get());
}

void cTSUISimEditorLite::RemoveEditedSim()
{
    if (!mSim.mNeighbor) return;
    ForgetNeighbor(mSim.mNeighbor.Get());
    mSim.Clear();
}

// ---- hooks' entry points ----

namespace {
cTSUISimEditorLite *Lite(cTSUISimEditorBase *face) { return static_cast<cTSUISimEditorLite *>(face); }
} // namespace

using LiteAdapters = cTSUISimEditorLiteAdapters;
cTSUISimEditorLite *__fastcall LiteAdapters::Construct(Self *self, void *, uint32_t features)
{
    return ::new (self) Self(features);
}
void __fastcall LiteAdapters::Destroy(Self *self, void *) { self->cTSUISimEditorLite::~cTSUISimEditorLite(); }
cTSUISimEditorLite *__fastcall LiteAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSUISimEditorLite::~cTSUISimEditorLite();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall LiteAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->Self::QueryInterface(riid, out);
}
void __fastcall LiteAdapters::LoadWornHair(Self *self, void *, Outfit *outfit) { self->LoadWornHair(outfit); }
void __fastcall LiteAdapters::Refresh(Face *face, void *, uint32_t rebuild, uint32_t repaint)
{
    Lite(face)->Self::Refresh((rebuild & 0xff) != 0, (repaint & 0xff) != 0);
}
void __fastcall LiteAdapters::MergeOutfit(Face *face, void *, Outfit *outfit) { Lite(face)->Self::MergeOutfit(outfit); }
void __fastcall LiteAdapters::SetValidParts(Face *face, void *, uint32_t parts) { Lite(face)->Self::SetValidParts(parts); }
bool __fastcall LiteAdapters::WearsPart(Face *face, void *, const Key &key, uint32_t parts, uint32_t category)
{
    return Lite(face)->Self::WearsPart(key, parts, category);
}
void __fastcall LiteAdapters::NotifyComponentChange(Face *face, void *, uint32_t what)
{
    Lite(face)->Self::NotifyComponentChange(what);
}
void __fastcall LiteAdapters::SetOutfit(Face *face, void *, Outfit *outfit) { Lite(face)->Self::SetOutfit(outfit); }
void __fastcall LiteAdapters::HoldOutfit(Face *face, void *, Outfit *outfit) { Lite(face)->Self::HoldOutfit(outfit); }
void __fastcall LiteAdapters::SetSpecies(Face *face, void *, uint32_t species) { Lite(face)->Self::SetSpecies(species); }
void __fastcall LiteAdapters::SetHairTone(Face *face, void *, const Key *tone) { Lite(face)->Self::SetHairTone(tone); }
const LiteAdapters::Key *__fastcall LiteAdapters::GetHairTone(Face *face) { return Lite(face)->Self::GetHairTone(); }
const LiteAdapters::Key *__fastcall LiteAdapters::GetShownHairTone(Face *face)
{
    return Lite(face)->Self::GetShownHairTone();
}
void __fastcall LiteAdapters::WearPart(Face *face, void *, const Key &key, uint32_t category, uint32_t parts)
{
    Lite(face)->Self::WearPart(key, category, parts);
}
void __fastcall LiteAdapters::SetActiveCategory(Face *face, void *, uint32_t category)
{
    Lite(face)->Self::SetActiveCategory(category);
}
void __fastcall LiteAdapters::SetWindow(Face *face, void *, ifaces::cIGZWin *window) { Lite(face)->Self::SetWindow(window); }
ifaces::cIGZWin *__fastcall LiteAdapters::GetWindow(Face *face) { return Lite(face)->Self::GetWindow(); }
void __fastcall LiteAdapters::ApplyHair(Face *face, void *, const Key *key, uint32_t category)
{
    Lite(face)->Self::ApplyHair(key, category);
}
void __fastcall LiteAdapters::ApplyOverlay(Face *face, void *, Key key, uint32_t category, uint32_t layer)
{
    Lite(face)->Self::ApplyOverlay(key, category, layer);
}
int32_t __fastcall LiteAdapters::CreateSim(Face *face, void *, uint32_t age, uint32_t gender)
{
    return Lite(face)->Self::CreateSim(age, gender);
}
int32_t __fastcall LiteAdapters::CopySim(Face *face, void *, int32_t neighborId)
{
    return Lite(face)->Self::CopySim(neighborId);
}
void __fastcall LiteAdapters::RemoveSim(Face *face, void *, int32_t neighborId) { Lite(face)->Self::RemoveSim(neighborId); }
void __fastcall LiteAdapters::RemoveEditedSim(Face *face) { Lite(face)->Self::RemoveEditedSim(); }
