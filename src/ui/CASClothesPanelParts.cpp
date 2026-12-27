// What Create-a-Sim's panels of hair, clothes, accessories and pets' ears and tails share (src/ui/CASClothesPanelParts.h).
#include "ui/CASClothesPanelParts.h"

#include "cas/AgeBits.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSPartBodyOptionEntry.h"
#include "cas/cTSSimFragment.h"
#include "cas/cTSSimOutfitData.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWinBtn.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StringKeyParser.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "ts/cTSSimDNA.h" // SkinKeyToText
#include "ui/CASPartFilters.h"
#include "ui/ClothingDialogShared.h"
#include "ui/SkinThumbnail.h"
#include "ui/cTSUICASComponentBin.h" // GetFragmentTooltip
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcVanityDialog.h" // CategoryOfButton

namespace nTSUICAS::clothespanel {

using namespace nTSCASCore;

// ---- the buttons of the outfit categories ----------------------------------------------------------------------------

namespace {

using Vanity = cTSWinProcVanityDialog;

constexpr uint32_t kCategoryButtons[] = {
    Vanity::kButtonEveryday, Vanity::kButtonFormal,   Vanity::kButtonUnderwear, Vanity::kButtonSleepwear,
    Vanity::kButtonSwimwear, Vanity::kButtonAthletic, Vanity::kButtonOuterwear,
};

constexpr uint32_t kClothes = kPartTop | kPartBody | kPartBottom;
constexpr uint32_t kButtonEnabledFlag = 0x1; // cIGZWin::SetFlag

} // namespace

void SetCategoryHandlers(cTSUIWinHandler &panel, cTSUIButtonHandler pick, cTSUIButtonHandler toggle)
{
    for (const uint32_t button : kCategoryButtons) panel.SetButtonHandler(button, pick);
    panel.SetButtonHandler(Vanity::kButtonAllCategories, toggle);
    panel.SetButtonHandler(Vanity::kButtonOneCategory, toggle);
}

void PressCategoryButton(cTSUICASComponent &panel, uint32_t button)
{
    for (const uint32_t other : kCategoryButtons) FindChildAndSetEnabled(panel.GetWindow(), other, other == button);
}

void UpdateCategoryButtons(cTSUICASComponent &panel, uint32_t category, bool allCategories)
{
    for (const uint32_t button : kCategoryButtons)
        FindChildAndSetEnabled(panel.GetWindow(), button, Vanity::CategoryOfButton(button) == category);
    for (const uint32_t button : kCategoryButtons) {
        // Everyday clothes can be a top and a bottom; those of the other categories cover all of the body.
        const uint32_t parts = button == Vanity::kButtonEveryday ? kClothes : kPartBody;
        const bool hasParts = HasParts(panel, parts, 1u << Vanity::CategoryOfButton(button));
        SetWindowEnabled(panel.GetWindow(), button, !allCategories && hasParts);
    }
}

// ---- the tabs --------------------------------------------------------------------------------------------------------

bool IsEmpty(const cTSUITabGroup &tabs) { return tabs.mTabs.empty(); }

void Deselect(cTSUITabGroup &tabs)
{
    const uint32_t selected = tabs.mSelected;
    if (selected == 0) return;
    const auto tab = tabs.mTabs.find(selected);
    if (tab != tabs.mTabs.end() && tab->second.mButton) SetPressed(tab->second.mButton.Get(), false);
    tabs.mSelected = 0;
    tabs.LeaveTab(selected);
}

void SetEnabled(cTSUITabGroup &tabs, bool enabled)
{
    for (auto &[id, tab] : tabs.mTabs) {
        if (tab.mButton) tab.mButton->GetWindow()->SetFlag(kButtonEnabledFlag, enabled);
    }
}

// ---- the items a Sim can wear ----------------------------------------------------------------------------------------

const Key *GetHairTone(const cTSUICASComponent &panel) { return panel.mSimEditor->GetHairTone(); }

bool HasParts(cTSUICASComponent &panel, uint32_t parts, uint32_t categories)
{
    if (!panel.mCASSystem) return false;
    return panel.mCASSystem->HasFragments(PartKindBit(panel.GetEditedPartKind()), PartSubKindCode(panel.GetEditedPartSubKind()),
                                          parts, categories, clothing::AsSkinKey(panel.GetEditedSkinTone()),
                                          clothing::AsSkinKey(GetHairTone(panel)),
                                          AgeIndexBit(panel.GetEditedAgeIndex()));
}

int32_t QueryFragments(cTSUICASComponent &panel, cITSBinInfo *bin, CASItemVector *out, uint32_t ages, uint32_t genders,
                       const Key *skinTone, const Key *hairTone, uint32_t ageBit, uint32_t parts, uint32_t categories,
                       uint32_t flags, uint32_t unused)
{
    if (!panel.mCASSystem || !out) return 0;
    const auto query = [&](CASItemVector *found) {
        return panel.mCASSystem->QueryFragments(bin, found, ages, genders, clothing::AsSkinKey(skinTone),
                                                clothing::AsSkinKey(hairTone), ageBit, parts, categories, flags, unused);
    };
    auto *const filter = static_cast<cITSFragmentFilter *>(panel.mHeldObject.Get());
    if (!filter || !filter->IsEnabled()) return query(out);

    CASItemVector found;
    const size_t oldCount = out->size();
    out->reserve(oldCount + query(&found));
    for (const CASItem &item : found) {
        if (filter->Accept(&item)) out->push_back(item);
    }
    return static_cast<int32_t>(out->size() - oldCount);
}

int32_t FindParts(cTSUICASComponent &panel, cITSBinInfo *bin, CASItemVector &out, const Key *hairTone, uint32_t parts,
                  uint32_t categories)
{
    return QueryFragments(panel, bin, &out, PartKindBit(panel.GetEditedPartKind()),
                          PartSubKindCode(panel.GetEditedPartSubKind()), panel.mSimEditor->GetSkinTone(), hairTone,
                          AgeIndexBit(panel.GetEditedAgeIndex()), parts, categories, panel.GetListedPartFlags(), 0);
}

cITSSkinEntry *SkinOf(const CASItem &item) { return static_cast<cITSSkinEntry *>(item.refs[CASItem::kRefBinSkin].Get()); }

Key KeyOf(cITSSkinEntry *skin) { return skin->GetSkinEntryBase()->GetKey(); }

cRZString SkinText(const char *format, cITSSkinEntry *skin)
{
    cITSSkinEntryBase *const entry = skin->GetSkinEntryBase();
    cRZString text;
    text.Sprintf(format, entry->GetGroup(), entry->GetInstance());
    return text;
}

// ---- a page of thumbnails --------------------------------------------------------------------------------------------

void ItemCells::Add(ifaces::cIGZWin *window)
{
    const auto column = static_cast<int32_t>(mColumn);
    const auto row = static_cast<int32_t>(mRow);
    mGrid->SetColumnWidth(column, 1, window->GetWidth());
    mGrid->SetRowHeight(row, 1, window->GetHeight());
    mGrid->SetCellWindow(column, row, As<cIGZWin>(window), true, true, 1);
    if (++mColumn < mColumnCount) return;
    mColumn = 0;
    ++mRow;
}

void ApplyKeepsBody(const cTSUIWinHandler &panel, cITSUIThumbnailFactoryCASContext *context)
{
    if (panel.mProperties.Has(kKeepsBody)) context->SetKeepBody(panel.mProperties.GetBool(kKeepsBody));
}

cRZAutoRefCount<ifaces::cIGZWin> AddSkinThumbnail(cTSUICASComponent &panel, const cRZString &name, uint32_t id, const CASItem &item,
                                                  bool isWorn, uint32_t script, bool namesUnbadged)
{
    cITSSkinEntry *const skin = SkinOf(item);
    const Key key = KeyOf(skin);
    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
    CreateSkinThumbnailContext(&key, cITSUIThumbnailFactoryCASContext::kIid, context.AsPPVoid());
    ApplyKeepsBody(panel, context.Get());

    const bool showsHidden = panel.mSimEditor->ShowsHiddenContent();
    const uint16_t product = skin->GetSkinEntryBase()->GetProduct();
    cRZString tooltip;
    if (showsHidden || (namesUnbadged && product == 0))
        GetFragmentTooltip(static_cast<cITSSimFragment *>(item.refs[CASItem::kRefFragment].Get()), &tooltip, showsHidden);

    cRZAutoRefCount<ifaces::cIGZWin> window;
    panel.AddThumbnail(&name, id, true, isWorn, script, window.AsPPVoid(), context.Get(), &tooltip, product, nullptr, false);
    return window;
}

cRZAutoRefCount<cIGZWinBtn> FindItemButton(cIGZWinGrid *grid, uint32_t id)
{
    // The item's window and the button in it have the same id.
    cRZAutoRefCount<cIGZWinBtn> button;
    if (ifaces::cIGZWin *const window = clothing::FindChild(grid->GetWindow(), id))
        window->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid());
    return button;
}

void SetPressed(cIGZWinBtn *button, bool pressed)
{
    const bool isPressed = button->IsOn();
    if (isPressed && !pressed)
        button->SetOff();
    else if (!isPressed && pressed)
        button->SetOn();
}

bool __cdecl CreateBodyOptionThumbnailContext(const cGZPersistResourceKey *option, uint32_t iid, void **out)
{
    enum Subtype : uint32_t { kEars = 0, kTail = 1 };
    cRZAutoRefCount<cITSPartBodyOptionEntry> entry;
    // Whether it was read is the answer's low byte.
    if (!static_cast<uint8_t>(clothing::PersistSystem()->GetResource(&option->type, cITSPartBodyOptionEntry::kInterfaceId,
                                                                     entry.AsPPVoid(), 0, 0))) {
        return false;
    }
    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
    GZCOM()->GetClassObject(cITSUIThumbnailFactoryCASContext::kClassId, cITSUIThumbnailFactoryCASContext::kIid,
                            context.AsPPVoid());
    const uint32_t age = AgeFlagsToCode(entry->GetSkinEntryBase()->GetAge());
    const uint32_t gender = GenderFlagsToCode(entry->GetSkinEntryBase()->GetGender());
    const uint32_t species = SpeciesFlagsToCode(entry->GetSkinEntryBase()->GetSpecies());

    const char *region = "entiresim";
    uint32_t framing = caspicture::kWholePet;
    if (species == caspicture::kHuman) {
        region = "face";
        framing = caspicture::kFullFace;
    } else if (const uint32_t subtype = entry->GetSubtype(); subtype == kEars) {
        region = "ears";
        framing = caspicture::kPetEars;
    } else if (subtype == kTail) {
        region = "tail";
        framing = caspicture::kPetTail;
    }

    // A picture is kept by the kind of Sim, the option's family and the region.
    GZServiceString family;
    SkinKeyToText(entry->GetFamily(), &family);
    cRZString name;
    SimKindName(&name, age, gender, species, false);
    name.Append(cRZString(family.c_str()));
    name.Append(cRZString(region));
    const uint64_t id = static_cast<uint64_t>(StringKeyParser::Crc24(name.ToChar(), true)) << 32 |
                        StringKeyParser::Crc32(name.ToChar(), true);

    const Key skinTone = clothing::DefaultSkinTone();
    context->SetSubject(caspicture::kPetBodyOption);
    context->SetFraming(framing);
    context->SetPetBodyOption(entry->GetFamily());
    context->SetSkinTone(&skinTone);
    context->SetHairTone(GetZeroResourceKey());
    context->SetAge(age);
    context->SetGender(gender);
    context->SetSpecies(species);
    context->SetThumbnailId(id);
    context->SetCategory(kCategoryCasual1);
    return context->QueryInterface(iid, out);
}

} // namespace nTSUICAS::clothespanel
