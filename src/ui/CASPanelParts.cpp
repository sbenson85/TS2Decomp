// What the panels of Create-a-Sim that change faces and bodies share (src/ui/CASPanelParts.h).
#include "ui/CASPanelParts.h"

#include "cas/AgeBits.h"
#include "cas/cTSPartArchetypeEntry.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "ts/cTSSimDNA.h" // SkinKeyToText
#include "ui/SkinThumbnail.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cIGZWinSlider.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcStepFillBar.h" // ScaleBetweenRanges

#include <algorithm>
#include <cstring>

namespace nTSUICAS {

using namespace nTSCASCore;

cITSCASBodyPartSystem *BodyPartSystem()
{
    return CachedService<cITSCASBodyPartSystem, ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>();
}

// ---- the windows of a panel's items ----------------------------------------------------------------------------------

void SliderPosition::Read(cIGZWinSlider *slider)
{
    mValue = slider->GetValue();
    mMinimum = slider->GetMin();
    mMaximum = slider->GetMax();
}

float ItemWindow::WeightAt(const SliderPosition &position, bool reversed) const
{
    const auto value = static_cast<float>(position.mValue);
    const auto low = static_cast<float>(position.mMinimum);
    const auto high = static_cast<float>(position.mMaximum);
    return mIsTwoSided ? ScaleAboutZero(value, low, high, mMinimum, mMaximum, reversed)
                       : ScaleBetweenRanges(value, low, high, mMinimum, mMaximum);
}

void ItemWindows::Add(ifaces::cIGZWin *window, ifaces::cIGZWin *panel, float minimum, float maximum, float weight,
                      bool isTwoSided)
{
    (*this)[window->GetID()] = {window, minimum, maximum, weight, isTwoSided};
    SetUserDataOfTree(window, panel);
}

ItemThumbnail::ItemThumbnail(uint32_t script)
{
    LoadUIScript(script, nullptr, nullptr, mControls.AsOut(), true);
    if (!mControls) return;
    mControls->SetOwnsWindows(false);
    const cRZAutoRefCount<cIGZUnknown> window(mControls->FindWindowById(0));
    if (window) window->QueryInterface(cIGZWinFlatRect::kIID, mFrame.AsPPVoid());
}

uint32_t ThumbnailScript(const cTSUIPropertyTable &properties, const char *setting, uint32_t otherwise)
{
    return properties.Has(setting) ? properties.GetNumber(setting, true) : otherwise;
}

void GridFiller::Add(ifaces::cIGZWin *window)
{
    mGrid->SetColumnWidth(static_cast<int32_t>(mColumn), 1, window->GetWidth());
    mGrid->SetRowHeight(mRow, 1, window->GetHeight());
    mGrid->SetCellWindow(static_cast<int32_t>(mColumn), mRow, As<cIGZWin>(window), true, true, 1);
    if (++mColumn < mColumnCount) return;
    mColumn = 0;
    ++mRow;
}

void SetButtonOn(cIGZWinBtn *button, bool on)
{
    const bool isOn = button->IsOn();
    if (isOn && !on)
        button->SetOff();
    else if (!isOn && on)
        button->SetOn();
}

// ---- items by family -------------------------------------------------------------------------------------------------

void ItemFamilies::Add(const Key &family, const CASItem &item)
{
    const auto [known, isNew] = mIndices.try_emplace(family, mFamilies.size());
    if (isNew) mFamilies.push_back({family, {}});
    mFamilies[known->second].mItems.push_back(item);
}

cRZString KeyText(const cGZPersistResourceKey &key)
{
    GZServiceString text;
    SkinKeyToText(&key, &text);
    return cRZString(text.c_str());
}

// ---- the game's free functions ---------------------------------------------------------------------------------------

float __cdecl ScaleAboutZero(float value, float fromMinimum, float fromMaximum, float toMinimum, float toMaximum,
                             bool reversed)
{
    if (value > 0.0f) {
        const float part = value / fromMaximum;
        return reversed ? std::max(part * toMinimum, toMinimum) : std::min(part * toMaximum, toMaximum);
    }
    if (value < 0.0f) {
        const float part = value / fromMinimum;
        return reversed ? std::min(part * toMaximum, toMaximum) : std::max(part * toMinimum, toMinimum);
    }
    return 0.0f;
}

namespace {

// How much of a head a picture shows for a region's name.
struct RegionFraming {
    const char *mRegion;
    uint32_t mFraming; // caspicture::Framing
};

constexpr RegionFraming kHumanRegions[] = {
    {"brow", caspicture::kBrow}, {"eyes", caspicture::kEyes},    {"nose", caspicture::kNose},    {"mouth", caspicture::kLips},
    {"jaw", caspicture::kChin},  {"ears", caspicture::kPetEars}, {"tail", caspicture::kPetTail}, {"face", caspicture::kFullFace},
};
constexpr RegionFraming kPetRegions[] = {
    {"brow", caspicture::kPetCranium},       {"eyes", caspicture::kPetEyes}, {"snout", caspicture::kPetSnout}, {"face", caspicture::kPetFace},
    {"cranium", caspicture::kPetCraniumToo}, {"ears", caspicture::kPetEars}, {"tail", caspicture::kPetTail},
};

template <size_t Count> const RegionFraming *FindRegion(const RegionFraming (&regions)[Count], const cRZString &text)
{
    const auto *const found = std::find_if(std::begin(regions), std::end(regions), [&](const RegionFraming &region) {
        return text.StartsWith(region.mRegion, static_cast<uint32_t>(std::strlen(region.mRegion)), true);
    });
    return found != std::end(regions) ? found : nullptr;
}

} // namespace

bool __cdecl CreateArchetypeThumbnailContext(const cGZPersistResourceKey *archetype, const cIGZString *region, uint32_t iid,
                                             void **out)
{
    cRZAutoRefCount<cITSPartArchetypeEntry> entry;
    // Whether it was read is the answer's low byte.
    if (!static_cast<uint8_t>(clothing::PersistSystem()->GetResource(&archetype->type, cITSPartArchetypeEntry::kInterfaceId,
                                                                     entry.AsPPVoid(), 0, 0))) {
        return false;
    }
    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
    GZCOM()->GetClassObject(cITSUIThumbnailFactoryCASContext::kClassId, cITSUIThumbnailFactoryCASContext::kIid,
                            context.AsPPVoid());
    const uint32_t age = AgeFlagsToCode(entry->GetSkinEntryBase()->GetAge());
    const uint32_t gender = GenderFlagsToCode(entry->GetSkinEntryBase()->GetGender());
    const uint32_t species = SpeciesFlagsToCode(entry->GetSkinEntryBase()->GetSpecies());

    cRZString shown(*region);
    const bool isHuman = species == caspicture::kHuman;
    const RegionFraming *const found = isHuman ? FindRegion(kHumanRegions, shown) : FindRegion(kPetRegions, shown);
    if (found) shown = found->mRegion;

    // A picture is kept by the kind of Sim, the archetype and the region.
    const cRZString family = KeyText(*entry->GetFamily());
    cRZString name;
    SimKindName(&name, age, gender, species, false);
    name.Append(family);
    name.Append(shown);
    const uint64_t id = static_cast<uint64_t>(StringKeyParser::Crc24(name.ToChar(), true)) << 32 |
                        StringKeyParser::Crc32(name.ToChar(), true);

    const cGZPersistResourceKey skinTone = clothing::DefaultSkinTone();
    context->SetSubject(caspicture::kMorph);
    context->SetFraming(found ? found->mFraming : isHuman ? caspicture::kFullFace : caspicture::kWholePet);
    context->SetMorphName(family.ToChar());
    context->SetSkinTone(&skinTone);
    context->SetHairTone(GetZeroResourceKey());
    context->SetAge(age);
    context->SetGender(gender);
    context->SetSpecies(species);
    context->SetThumbnailId(id);
    context->SetCategory(kCategoryCasual1);
    return context->QueryInterface(iid, out);
}

void ExtendPoints(const PartPointVector &from, const PartPointVector &to, PartPointVector &out, float amount)
{
    if (from.size() != to.size() || from.size() != out.size()) return;
    for (size_t i = 0; i < out.size(); ++i) {
        for (int axis = 0; axis < 3; ++axis)
            out[i].mXyz[axis] = (to[i].mXyz[axis] - from[i].mXyz[axis]) * amount + to[i].mXyz[axis];
    }
}

bool LoadImageByKey(const cGZPersistResourceKey *key, uint32_t iid, void **out)
{
    auto *const resources = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    if (!resources) return false;
    cRZAutoRefCount<cIGZPersistBufferResource> image;
    // Whether it was read is the answer's low byte.
    return static_cast<uint8_t>(resources->GetResource(*key, cIGZPersistBufferResource::kIid, image.AsPPVoid(), 0, 0)) &&
           image->QueryBuffer(iid, out);
}

bool KeysDiffer(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) { return !clothing::SameKey(a, b); }

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

bool __fastcall CASPanelPartsAdapters::LoadImageByKey(void *, void *, const cGZPersistResourceKey *key, uint32_t iid, void **out)
{
    return nTSUICAS::LoadImageByKey(key, iid, out);
}

bool __fastcall CASPanelPartsAdapters::KeysDiffer(const cGZPersistResourceKey *a, void *, const cGZPersistResourceKey *b)
{
    return nTSUICAS::KeysDiffer(*a, *b);
}

} // namespace nTSUICAS
