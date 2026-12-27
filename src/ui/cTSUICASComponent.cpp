// cTSUICASComponent (src/ui/cTSUICASComponent.h).
#include "ui/cTSUICASComponent.h"

#include "cas/AgeBits.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinToneEntry.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cRZCursor.h"
#include "gz/cRZKeyboard.h"
#include "ifaces/cIGZWin.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cSGResource.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimDNA.h"
#include "ts/cTSString.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cITSWinProcSelectCollectionDialog.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICollectionsSupport.h"
#include "ui/cTSUINotificationService.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcCollectionsCatalog.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <new>
#include <string>
#include <string_view>

#pragma comment(linker, "/alternatename:_cTSUICASComponent_Constructor=??0cTSUICASComponent@nTSUICAS@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUICASComponent_Destructor=??1cTSUICASComponent@nTSUICAS@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponent_vftable=??_7cTSUICASComponent@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponent_handler_vftable=??_7cTSUICASComponent@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponent_component_vftable=??_7cTSUICASComponent@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponent_filter_vftable=??_7cTSUICASComponent@nTSUICAS@@6BcIGZWinMessageFilter@@@")

namespace nTSUICAS {
namespace {

using nTSCASCore::cITSSimOutfitData;
using nTSCASCore::SkinKey;
using nTSCASCore::SkinPtrVector;

// The controls of a thumbnail's UI script.
constexpr uint32_t kThumbnailButton = 5; // when the window has no id of its own
constexpr uint32_t kThumbnailPicture = 6;
constexpr uint32_t kBaseGameBadge = 0x100;
constexpr uint32_t kPackBadge = 0x102;
constexpr uint32_t kCustomContentBadge = 0x222;

constexpr uint16_t kUnknownProduct = 0xffff;
constexpr uint16_t kBaseGameProduct = 1;
constexpr uint32_t kFirstPackBadgeImage = 0xabbb0000;
constexpr uint32_t kUIImageGroup = 0x499db772;

// ---- texts ----

// The panels' string table.
struct PanelText : cTSString {
    enum Entry : uint16_t {
        kNoticeTitle = 4,
        kNothingToAdd = 0xe,
        kNothingSelected = 0xf,
        kRemoveTitle = 0x15,
        kRemoveQuestion = 0x16,
        kDeleteTitle = 0x17,
        kDeleteQuestion = 0x18,
    };
    static constexpr uint16_t kTable = 0x8c;
    static constexpr uint32_t kGroup = 0x7f549c7f;

    explicit PanelText(Entry entry) { Construct(kTable, entry, kGroup, kStringTableType); }
};

// the high word is ignored: 0x5c529a and cGZWinMsgBox read only the low one
constexpr uint32_t kYesNoBox = 0x30000 | cGZWinMsgBox::kStyleYesNo;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

void ShowNotice(PanelText::Entry text)
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (!toolbar) return;
    const PanelText title(PanelText::kNoticeTitle);
    const PanelText body(text);
    toolbar->ShowDialog(body.AsInterface(), title.AsInterface(), 0, 0, nullptr);
}

// ---- services ----

// The thumbnail service's slots for the editor's pictures (cITSUIThumbnailService has the others).
class cIThumbnailRenderer : public padslots::PadAfter<cIGZUnknown, 51> {
public:
    virtual bool GetContextThumbnail(cITSUIThumbnailFactoryCASContext *context, const cGZPersistResourceKey *key,
                                     uint32_t iid, void **out, uint32_t) = 0; // slot 54
};
class cITSUICASThumbnailService : public padslots::PadAfter<cIThumbnailRenderer, 1> {
public:
    virtual bool HasThumbnail(const cGZPersistResourceKey *key) = 0;    // slot 56
    virtual void RemoveThumbnail(const cGZPersistResourceKey *key) = 0; // slot 57
};

cITSUICASThumbnailService *ThumbnailService()
{
    return static_cast<cITSUICASThumbnailService *>(GetUIServiceManager()->GetService3());
}
cITSPersistSystem *PersistSystem() { return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>(); }
nTSCASCore::cITSSkinCatalog *SkinCatalog()
{
    return CachedService<nTSCASCore::cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
}

// ---- keys ----

bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return std::memcmp(&a, &b, sizeof a) == 0;
}
bool IsZeroKey(const cGZPersistResourceKey &key) { return SameKey(key, cGZPersistResourceKey{}); }

// The path of the file that has the resource; `path` stays as it is without one.
void GetFilePath(const cGZPersistResourceKey &key, cIGZString &path)
{
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    auto *const resources = static_cast<cIGZPersistResourceManager *>(PersistSystem()->GetResourceManager());
    if (resources->FindSegmentWithKey(key, segment.AsOut())) segment->GetPath(path);
}

// ---- what the testers read ----

std::string KeyText(const cGZPersistResourceKey &key)
{
    GZServiceString text;
    nTSCASCore::SkinKeyToText(&key, &text);
    return text.c_str();
}

template <class T> bool LoadResource(const cGZPersistResourceKey &key, uint32_t iid, cRZAutoRefCount<T> &resource)
{
    return static_cast<uint8_t>(PersistSystem()->GetResource(&key.type, iid, resource.AsPPVoid(), 0, 0)) != 0;
}

// The first of the hair colours or skin tones `tones` with this family.
template <class Tone> Tone *FindTone(const SkinPtrVector &tones, const cGZPersistResourceKey &family)
{
    const auto found = std::find_if(tones.begin(), tones.end(),
                                    [&](void *tone) { return SameKey(family, *static_cast<Tone *>(tone)->GetFamily()); });
    return found != tones.end() ? static_cast<Tone *>(*found) : nullptr;
}

// The tone's name, or its family when it has none.
template <class Tone> void AppendToneName(const SkinPtrVector &tones, const cGZPersistResourceKey &family, std::string &out)
{
    Tone *const tone = FindTone<Tone>(tones, family);
    if (!tone) return;
    const std::string name = tone->GetSkinEntryBase()->GetName();
    out += name.empty() ? KeyText(family) : name;
}

void DescribeSkinEntry(nTSCASCore::cITSSkinEntry &entry, std::string &out)
{
    constexpr uint32_t kCategoryCount = 13;
    constexpr uint8_t kAnySpecies = 0xff;
    constexpr uint32_t kAnyFlags = 0xffffffffu;

    out = entry.GetSkinEntryBase()->GetName();
    out += "\nCategories: (";
    std::string names;
    bool isInAll = true;
    for (uint32_t i = 0; i < kCategoryCount; ++i) {
        const uint32_t category = 1u << i;
        if (!(entry.GetCategory() & category)) {
            isInAll = false;
            continue;
        }
        cRZString name;
        CategoryNameToText(category, &name);
        names += name.mString + " ";
    }
    out += isInAll ? " *All* " : names;
    out += ")\n";

    nTSCASCore::cITSSkinCatalog *const catalog = SkinCatalog();
    const auto age = static_cast<uint8_t>(entry.GetSkinEntryBase()->GetAge());
    const auto gender = static_cast<uint8_t>(entry.GetSkinEntryBase()->GetGender());
    out += "Haircolor: ";
    if (SameKey(*entry.GetHairTone(), *nTSCASCore::GetZeroResourceKey())) {
        out += "*ALL*";
    } else {
        SkinPtrVector tones;
        catalog->FindType3(&tones, age, gender, kAnySpecies, kAnyFlags, nullptr);
        AppendToneName<nTSCASCore::cITSHairToneEntry>(tones, *entry.GetHairTone(), out);
    }
    out += "\n";
    out += "Skintone: ";
    if (SameKey(*entry.GetSkinTone(), *nTSCASCore::GetZeroResourceKey())) {
        out += "*ALL*";
    } else {
        SkinPtrVector tones;
        catalog->FindType2(&tones, age, gender, kAnySpecies, kAnyFlags, nullptr);
        AppendToneName<nTSCASCore::cITSSkinToneEntry>(tones, *entry.GetSkinTone(), out);
    }
}

// ---- an outfit's description ----

std::string HexText(uint32_t value)
{
    cRZString text;
    text.Sprintf("0x%08x", value);
    return text.mString;
}

std::string FitnessText(uint32_t fitness)
{
    switch (fitness) {
    case 0: return "All";
    case 1: return "Fit";
    case 2: return "Fat";
    default: return HexText(fitness);
    }
}

std::string AgeText(uint32_t age)
{
    switch (age) {
    case 0x1: return "Toddler";
    case 0x2: return "Child";
    case 0x4: return "Teen";
    case 0x8: return "Adult";
    case 0x10: return "Elder";
    case 0x20: return "Baby";
    case 0x40: return "Young Adult";
    default: return HexText(age);
    }
}

std::string GenderText(uint32_t gender)
{
    switch (gender) {
    case 1: return "Female";
    case 2: return "Male";
    default: return HexText(gender);
    }
}

const char *PartName(uint32_t part)
{
    switch (part) {
    case 0x1: return "Hair";
    case 0x2: return "Face";
    case 0x4: return "Top";
    case 0x8: return "Body";
    case 0x10: return "Bottom";
    case 0x20: return "Accessory";
    case 0x40: return "Tail Long";
    case 0x80: return "Ears Up";
    case 0x100: return "Tail Short";
    case 0x200: return "Ears Down";
    case 0x400: return "Brush Tail Long";
    case 0x800: return "Brush Tail Short";
    case 0x1000: return "Spitz Tail";
    case 0x2000: return "Brush Spitz Tail";
    default: return "Invalid outfit part";
    }
}

// What an outfit says of itself (cITSSimOutfitData::GetValidParts), a bit each.
std::string ValidPartsText(uint32_t valid)
{
    static constexpr const char *kNames[] = {"SkinColor", "HairColor", "HairStyle", "FaceMesh", "Accessories",
                                             "Clothing",  "Fitness",   "Age",       "Gender"};
    std::string text;
    bool isAll = true;
    for (uint32_t i = 0; i < std::size(kNames); ++i) {
        if (valid & (1u << i))
            text += std::string(kNames[i]) + " ";
        else
            isAll = false;
    }
    return isAll ? "*All*" : text;
}

// The name of the outfit's tone when the catalog has it and it is not custom content, else its key.
template <class Tone> std::string OutfitToneText(const SkinPtrVector &tones, const cGZPersistResourceKey &family)
{
    Tone *const tone = FindTone<Tone>(tones, family);
    if (!tone) return KeyText(family) + " (not found!)";
    const std::string name = tone->GetSkinEntryBase()->GetName();
    return name.empty() || tone->GetSkinEntryBase()->IsCustomContent() ? KeyText(family) : name;
}

std::string OutfitEyeColorText(const SkinPtrVector &overlays, const cGZPersistResourceKey &eyeColor)
{
    if (overlays.empty()) return KeyText(eyeColor) + " (not found!)";
    auto *const overlay = static_cast<nTSCASCore::cITSSkinEntryBase *>(overlays.front());
    return overlay->IsCustomContent() ? KeyText(eyeColor) : overlay->GetName() + (" = " + KeyText(eyeColor));
}

void AppendResource(nTSCASCore::cITSSkinEntryBase &resource, std::string &out)
{
    const cGZPersistResourceKey key = resource.GetKey();
    cRZString text;
    text.Sprintf("\nKey: 0x%08x - 0x%08x - 0x%08x - 0x%08x\nPriority: %d", key.type, key.group, key.instance, key.resource,
                 resource.GetPriority());
    out += text.mString;
}

// The material of a part of an entry's mesh, looked up in the group shared by all when its own has none.
bool LoadMaterial(cGZPersistResourceKey key, cRZAutoRefCount<nGZSceneGraph::cIMaterialDefinition> &material)
{
    constexpr uint32_t kIid = nGZSceneGraph::cIMaterialDefinition::kIid;
    constexpr uint32_t kSharedGroup = 0x1c0532fa;
    if (LoadResource(key, kIid, material)) return true;
    if (key.group == kSharedGroup) return false;
    key.group = kSharedGroup;
    return LoadResource(key, kIid, material);
}

void AppendSkinEntry(nTSCASCore::cITSSkinEntry &entry, std::string &out)
{
    constexpr std::string_view kMeshSuffix = "_cres";

    AppendResource(*entry.GetSkinEntryBase(), out);
    cRZAutoRefCount<nGZSceneGraph::cISGResource> mesh;
    if (!LoadResource(entry.GetResourceKey(), nGZSceneGraph::cISGResource::kIid, mesh)) {
        out += "*** Could not load resource! ***";
        return;
    }
    std::string_view meshName = mesh->GetName();
    if (meshName.size() >= kMeshSuffix.size() && meshName.substr(meshName.size() - kMeshSuffix.size()) == kMeshSuffix)
        meshName.remove_suffix(kMeshSuffix.size());
    out += "\nResource: ";
    out += meshName;

    nTSCASCore::MaterialOverrideList overrides;
    entry.GetMaterialOverrides(overrides);
    if (!overrides.empty()) out += "\nMaterials:";
    for (nTSCASCore::cITSSkinMaterialOverride *const materialOverride : overrides) {
        cRZAutoRefCount<nGZSceneGraph::cIMaterialDefinition> material;
        if (!LoadMaterial(materialOverride->GetResourceKey(), material)) continue;
        const char *const name = material->GetMaterialName();
        out += name ? std::string("\n\t") + name : "\n\t*** bad material! ***";
    }
}

void AppendParts(const nTSCASCore::ResourceKeyVector &keys, std::string &out)
{
    for (const cGZPersistResourceKey &key : keys) {
        cRZAutoRefCount<nTSCASCore::cITSSkinEntryBase> resource;
        cRZAutoRefCount<nTSCASCore::cITSSkinEntry> entry;
        if (!LoadResource(key, nTSCASCore::cITSSkinEntryBase::kInterfaceId, resource)) {
            cRZString text;
            text.Sprintf("(could not find resource: %08x:%08x:%08x) ", key.type, key.group, key.instance);
            out += text.mString;
        } else if (resource->QueryInterface(nTSCASCore::cITSSkinEntry::kInterfaceId, entry.AsPPVoid())) {
            AppendSkinEntry(*entry.Get(), out);
        } else {
            AppendResource(*resource.Get(), out);
        }
    }
}

void ShowOutfitNotification(cITSSimOutfitData *outfit)
{
    cRZString description;
    DescribeOutfit(outfit, outfit->GetActiveCategory(), &description);
    cRZString text("Sim Bin Sim Info:\n");
    cRZString path;
    GetFilePath(outfit->GetKey(), path);
    cRZString category;
    CategoryNameToText(outfit->GetActiveCategory(), &category);
    text.mString += path.mString + "\n" + "Outfit Active Category: " + category.mString + "\n" + description.mString;
    static_cast<cITSUINotificationService *>(GetUIServiceManager()->GetService0())
        ->CreateTextNotification(1, &text, nullptr, 0);
}

// ---- a thumbnail's windows ----

cIGZWin *FindWindow(cIGZScriptableControlSet *controls, uint32_t id) { return As<cIGZWin>(controls->FindWindowById(id)); }

void SetPicture(cIGZWinBitmap *bitmap, cIGZBuffer *image) { bitmap->SetImage(As<cIGZLegacyImage>(image)); }

// Shows the badges that say where an item comes from: custom content, the base game or a pack.
void ShowBadges(cIGZScriptableControlSet *controls, uint16_t productVersion, bool custom)
{
    if (const cRZAutoRefCount<cIGZWin> badge(FindWindow(controls, kCustomContentBadge)); badge) badge->SetVisible(custom);
    if (const cRZAutoRefCount<cIGZWin> badge(FindWindow(controls, kBaseGameBadge)); badge)
        badge->SetVisible(!custom && productVersion == 0);

    const cRZAutoRefCount<cIGZWin> badge(FindWindow(controls, kPackBadge));
    if (!badge) return;
    const bool isFromPack = !custom && productVersion != kUnknownProduct && productVersion > kBaseGameProduct;
    badge->SetVisible(isFromPack);
    if (!isFromPack) return;
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (!badge->QueryInterface(cIGZWinBitmap::kIID, bitmap.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> image;
    if (ui_image::LoadUIImageResource(ProductBadgeImage(productVersion), cIGZBuffer::kIid, image.AsPPVoid(), kUIImageGroup))
        SetPicture(bitmap.Get(), image.Get());
    else
        badge->SetVisible(false);
}

// Adds `description` to a button's tooltip, once.
void AddToTooltip(cIGZWinBtn *button, const cRZString &description)
{
    cRZString tooltip;
    button->GetTooltip(&tooltip);
    if (tooltip.IsEmpty()) {
        button->SetTooltip(&description);
    } else if (!rzstring::EndsWith(tooltip, description.ToChar(), description.Strlen(), true)) {
        cRZString both;
        both.Sprintf("%s\n%s", tooltip.ToChar(), description.ToChar());
        button->SetTooltip(&both);
    }
}

// `image` in the bitmap's size and cut to the picture the bitmap has now.
void FitToBitmap(cIGZBuffer *image, cIGZWinBitmap *bitmap, cRZAutoRefCount<cIGZBuffer> &fitted)
{
    const auto width = static_cast<uint32_t>(As<cIGZWin>(bitmap->GetWindow())->GetWidth());
    const auto height = static_cast<uint32_t>(As<cIGZWin>(bitmap->GetWindow())->GetHeight());
    if (image->GetWidth() == width && image->GetHeight() == height)
        fitted.Assign(image);
    else
        ui_image::FitBuffer(image, width, height, cIGZBuffer::kIid, fitted.AsPPVoid());
    cRZAutoRefCount<cIGZBuffer> mask;
    bitmap->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());
    ui_image::ApplyAlphaMask(mask.Get(), fitted.Get());
}

// Tells the window that handles the panel's parent that the panel opened or closed.
void TellParentHandler(cTSUICASComponent &panel, uint32_t command)
{
    if (!panel.GetParent() || !As<cITSUIHandledWindow>(panel.GetParent())->GetHandler()) return;
    panel.PostWindowMessage(As<ifaces::cIGZWin>(As<cITSUIHandledWindow>(panel.GetParent())->GetHandler()),
                            WindowMessage::kCommand, command, panel.GetID(), 0);
}

} // namespace

// ---- free helpers of the panels --------------------------------------------------------------------------------------

uint32_t __cdecl CurrentLotGroup()
{
    auto *const controller = static_cast<cITSGameStateController *>(GetGameStateController());
    return controller ? controller->GetCurrentLotGroupId() : 0;
}

bool __cdecl IsLotOutfitKey(const cGZPersistResourceKey *key)
{
    constexpr uint32_t kOutfitType = 0xac598eac;
    constexpr uint32_t kLotOutfitResource = 0xb0858c5f;
    return key->type == kOutfitType && key->resource == kLotOutfitResource && key->group == CurrentLotGroup();
}

uint32_t __cdecl ProductBadgeImage(uint16_t productVersion)
{
    return productVersion == kBaseGameProduct ? 0 : kFirstPackBadgeImage + (productVersion - 1);
}

const char *__cdecl CategoryName(uint32_t category)
{
    switch (category) {
    case 0x1: return "Casual1";
    case 0x2: return "Casual2";
    case 0x4: return "Casual3";
    case 0x8: return "Swim";
    case 0x10: return "Sleep";
    case 0x20: return "Formal";
    case 0x40: return "Underwear";
    case 0x80: return "Naked";
    case 0x100: return "Maternity";
    case 0x200: return "Gym";
    case 0x400: return "TryOn";
    case 0x800: return "NakedOverlay";
    case 0x1000: return "Outerwear";
    default: return nullptr;
    }
}

void __cdecl CategoryNameToText(uint32_t category, cRZString *out) { out->FromChar(CategoryName(category)); }

void __cdecl DescribeOutfitParts(nTSCASCore::cITSSimOutfitData *outfit, uint32_t parts, uint32_t categories, cIGZString *out)
{
    constexpr uint8_t kAny = 0xff;
    constexpr uint32_t kAnyFlags = 0xffffffffu;
    constexpr uint16_t kAnyCategory = 0xffff;

    if (!outfit) return;
    nTSCASCore::cITSSkinCatalog *const catalog = SkinCatalog();
    const auto ages = static_cast<uint8_t>(outfit->GetAges());
    const auto genders = static_cast<uint8_t>(outfit->GetGenders());
    SkinPtrVector skinTones;
    catalog->FindType2(&skinTones, ages, genders, kAny, kAnyFlags, nullptr);
    SkinPtrVector hairTones;
    catalog->FindType3(&hairTones, ages, genders, kAny, kAnyFlags, nullptr);
    SkinPtrVector eyeColors;
    catalog->FindOverlayProps(&eyeColors, kAny, kAny, static_cast<uint8_t>(outfit->GetSpecies()), nullptr, nullptr,
                              As<SkinKey>(outfit->GetEyeColor()), kAnyCategory);

    cRZString text;
    std::string &description = text.mString;
    description = "\nOutfit Skintone: " + OutfitToneText<nTSCASCore::cITSSkinToneEntry>(skinTones, *outfit->GetSkinTone()) + "\n";
    description += "Outfit Haircolor: " + OutfitToneText<nTSCASCore::cITSHairToneEntry>(hairTones, *outfit->GetHairTone()) + "\n";
    description += "Outfit Eyecolor: " + OutfitEyeColorText(eyeColors, *outfit->GetEyeColor()) + "\n";
    description += "Outfit Fitness: " + FitnessText(outfit->GetFitness()) + "\n";
    description += "Outfit Age: " + AgeText(outfit->GetAges()) + "\n";
    description += "Outfit Gender: " + GenderText(outfit->GetGenders()) + "\n";
    description += "Valid flags: (" + ValidPartsText(outfit->GetValidParts()) + ")\n";
    for (uint32_t category = 1; category != 0; category <<= 1) {
        if (!(categories & category)) continue;
        cRZString name;
        CategoryNameToText(category, &name);
        description += "\n*************************************************\nCategory: " + name.mString;
        for (uint32_t part = 1; part != 0; part <<= 1) {
            const nTSCASCore::ResourceKeyVector *const keys = (parts & part) ? outfit->FindPartKeys(part, category) : nullptr;
            if (!keys || keys->empty()) continue;
            description += std::string("\n------------------------------\n") + PartName(part) + ":";
            AppendParts(*keys, description);
        }
    }
    out->Append(text);
}

void __cdecl DescribeOutfit(nTSCASCore::cITSSimOutfitData *outfit, uint32_t categories, cIGZString *out)
{
    constexpr uint32_t kAllParts = 0x3fff;
    DescribeOutfitParts(outfit, kAllParts, categories, out);
}

// ---- the parts of a panel --------------------------------------------------------------------------------------------

cTSUICASComponent::PendingThumbnail::PendingThumbnail(cITSUIThumbnailFactoryCASContext *context, ifaces::cIGZWin *window,
                                                      cIGZWinBtn *button, cIGZWinBitmap *bitmap, cIGZBuffer *image)
    : mContext(context), mWindow(window), mButton(button), mBitmap(bitmap), mImage(image)
{
}
cTSUICASComponent::PendingThumbnail::PendingThumbnail(const PendingThumbnail &other) = default;
cTSUICASComponent::PendingThumbnail::~PendingThumbnail() noexcept {}

// 0x75688d
bool cTSUICASComponent::ImageKeyHash::operator()(const cGZPersistResourceKey &key) const
{
    return ((static_cast<uint64_t>(key.resource) << 32) | key.instance) + key.group != 0;
}
bool cTSUICASComponent::ImageKeyEqual::operator()(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const
{
    return SameKey(a, b);
}

// ---- cTSUICASComponent ----------------------------------------------------------------------------------------------

cTSUICASComponent::cTSUICASComponent() {}

cTSUICASComponent::~cTSUICASComponent() noexcept {}

bool cTSUICASComponent::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponent::kIid) return cTSUIWinHandler::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponent *>(this);
    cTSUICASComponent::AddRef();
    return true;
}

bool cTSUICASComponent::Teardown()
{
    mSimEditor = nullptr;
    mCASSystem = nullptr;
    mCatalog.Assign(nullptr);
    mThumbnailWindows.clear();
    const bool ok = Shutdown();
    return cTSUIWinHandler::Teardown() && ok;
}

bool cTSUICASComponent::Init(cITSUISimEditor *editor)
{
    mSimEditor = editor;
    mCASSystem = CachedService<nTSCASCore::cITSCASSystem, ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>();
    LoadProperties(kSharedProperties);
    LoadProperties(GetID());
    mButtonHandlers[kDeleteButton] = static_cast<cTSUIButtonHandler>(&cTSUICASComponent::DeleteCustomContent);
    bool ok = true;
    for (const cRZAutoRefCount<cITSUICASComponent> &panel : mPanels) {
        if (panel) ok &= panel->Init(editor);
    }
    return ok;
}

bool cTSUICASComponent::Shutdown()
{
    mSimEditor = nullptr;
    mCatalog.Assign(nullptr);
    mPageNames.clear();
    mItemNames.clear();
    mImages.clear();
    mPendingThumbnails.clear();
    mContexts.clear();
    bool ok = true;
    for (const cRZAutoRefCount<cITSUICASComponent> &panel : mPanels) {
        if (panel) ok &= panel->Shutdown();
    }
    mPanels.clear();
    mHeldObject.Assign(nullptr);
    return ok;
}

bool cTSUICASComponent::Open()
{
    if (mCatalog) mTabs.Select(mIsActive ? mTabs.GetSelected() : kAllItemsTab, true, true);
    const bool wasActive = mIsActive;
    mIsActive = true;
    bool ok = true;
    for (const cRZAutoRefCount<cITSUICASComponent> &panel : mPanels) {
        if (panel && As<cIGZWin>(panel->GetWindow())->IsVisible()) ok &= panel->Open();
    }
    UpdateButtons();
    if (!wasActive) TellParentHandler(*this, kPanelOpened);
    return ok;
}

bool cTSUICASComponent::Close()
{
    const bool wasActive = mIsActive;
    mIsActive = false;
    bool ok = true;
    for (const cRZAutoRefCount<cITSUICASComponent> &panel : mPanels) {
        if (panel) ok &= panel->Close();
    }
    mPendingThumbnails.clear();
    mContexts.clear();
    if (wasActive) TellParentHandler(*this, kPanelClosed);
    return ok;
}

void cTSUICASComponent::NotifyPanels(uint32_t event)
{
    if (!mIsActive || !IsVisible()) return;
    for (const cRZAutoRefCount<cITSUICASComponent> &panel : mPanels) {
        if (panel && panel->IsActive() && As<cIGZWin>(panel->GetWindow())->IsVisible()) panel->NotifyPanels(event);
    }
}

void cTSUICASComponent::SetFlags(uint32_t mask, bool on) { mPanelFlags = on ? mPanelFlags | mask : mPanelFlags & ~mask; }

bool cTSUICASComponent::AreFlagsSet(uint32_t mask) { return (mPanelFlags & mask) == mask; }

bool cTSUICASComponent::GetText(uint32_t id, cIGZString *out)
{
    const auto text = mTexts.find(id);
    if (text == mTexts.end()) return false;
    *out = *text->second.AsInterface();
    return true;
}

void cTSUICASComponent::SetText(uint32_t id, const cIGZString *text) { mTexts[id] = *text; }

void cTSUICASComponent::SetHeldObject(cIGZUnknown *object) { mHeldObject.Assign(object); }

void cTSUICASComponent::ChangeListedPartFlags(uint32_t mask, bool on)
{
    mListedPartFlags = on ? mListedPartFlags | mask : mListedPartFlags & ~mask;
}

uint32_t cTSUICASComponent::GetListedPartFlags()
{
    return mSimEditor->ShowsHiddenContent() ? 0xffffffffu : mListedPartFlags;
}

bool cTSUICASComponent::FilterMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kKeyDown && message->id != WindowMessage::kMouseWheel) return false;
    cRZAutoRefCount<cIGZUnknown> grid;
    return window && window->QueryInterface(cIGZWinGrid::kIID, grid.AsPPVoid());
}

// ---- what a derived panel's Init sets up ----

bool cTSUICASComponent::SetUpGrid(cIGZWinGrid *grid)
{
    constexpr int32_t kDefault = -1; // of all columns and rows
    if (!grid) return false;
    wingrid::CellStyle style;
    grid->GetCellStyle(0, 0, &style);
    style.mBackColor = wingrid::kColorNone;
    style.mSelectedBackColor = wingrid::kColorNone;
    grid->SetCellStyle(kDefault, kDefault, &style);
    grid->GetWindow()->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    return true;
}

bool cTSUICASComponent::SetUpCatalog()
{
    cRZAutoRefCount<cIGZWinGen> window;
    if (!GetChildInterfaceRecursive(kCatalogWindow, cIGZWinGen::kIID, window.AsPPVoid())) return false;
    mCatalog.Assign(new cTSWinProcCollectionsCatalog);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!mCatalog->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;

    mCatalog->SetThumbnailMargins(0, 0);
    mCatalog->SetResizable(false);
    mCatalog->SetGridSize(mProperties.GetNumber("kNumCollectionsRows", false),
                          mProperties.GetNumber("kNumCollectionsColumns", false));
    if (mProperties.Has("kCollectionThumbnailScript"))
        mCatalog->SetThumbnailScript(mProperties.GetNumber("kCollectionThumbnailScript", true));
    window->SetWinProc(procedure.Get());
    As<cITSUIHandledWindow>(window->GetWindow())->SetHandler(this);

    constexpr auto kOnTab = static_cast<cTSUIButtonHandler>(&cTSUICASComponent::OnTabEntered);
    AddTabGroup(&mTabs);
    mTabs.Init(Self(), this, kAllItemsTab, 2, kAllItemsTab);
    mTabs.SetHandlers(kAllItemsTab, kOnTab, kOnTab);
    mTabs.AddWindowToShow(kAllItemsTab, kAllItemsWindow);
    mTabs.AddWindowToHide(kAllItemsTab, kAllItemsWindow);
    mTabs.SetHandlers(kCollectionTab, kOnTab, kOnTab);
    mTabs.AddWindowToShow(kCollectionTab, kCatalogWindow);
    mTabs.AddWindowToHide(kCollectionTab, kCatalogWindow);
    SetButtonHandler(kAddToCollectionButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponent::AddToCollection));
    SetButtonHandler(kRemoveFromCollectionButton,
                     static_cast<cTSUIButtonHandler>(&cTSUICASComponent::RemoveFromCollection));
    return true;
}

// ---- messages ----

bool cTSUICASComponent::DoMessage(cGZMessage *message)
{
    const WindowMessage &command = *AsWindowMessage(message);
    const uint32_t controlId = static_cast<uint32_t>(command.param2);
    if (command.id == kScrollbarMoved) {
        OnScrollbarMoved(controlId, command.param3);
        return true;
    }
    if (command.id != WindowMessage::kCommand) return cTSUIWinHandler::DoMessage(message);

    if (command.param1 == kCollectionSelected && mCatalog) {
        OnCollectionSelected(controlId);
        return true;
    }
    if (command.param1 == kThumbnailClicked) {
        // For testers: shift tells about the sim shown, control has the picture drawn again.
        if (cRZKeyboard::AsyncKeyDown(cRZKeyboard::kShift)) {
            if (mSimEditor->ShowsHiddenContent() && TSGlobals()->TestingCheatsEnabled()) {
                const auto context = mContexts.find(controlId);
                if (context != mContexts.end() && context->second && context->second->GetOutfit())
                    ShowOutfitNotification(context->second->GetOutfit());
            }
        } else if (cRZKeyboard::AsyncKeyDown(cRZKeyboard::kControl)) {
            const auto context = mContexts.find(controlId);
            if (context != mContexts.end() && context->second && !IsZeroKey(*context->second->GetCacheKey())) {
                const cGZPersistResourceKey key = *context->second->GetCacheKey();
                ThumbnailService()->RemoveThumbnail(&key);
                mImages.erase(key);
                RefreshItems();
                return true;
            }
        }
    }
    return cTSUIWinHandler::DoMessage(message);
}

// ---- collections and custom content ----

uint32_t cTSUICASComponent::GetCollectionTypes() { return mCatalog ? mCatalog->GetTypeMask() : 0; }

bool cTSUICASComponent::IsCollectionTabSelected() { return mCatalog && mTabs.GetSelected() == kCollectionTab; }

bool cTSUICASComponent::IsDeletable(const cGZPersistResourceKey *key)
{
    return mCASSystem && mCASSystem->IsCustomOrNotDefault(As<SkinKey>(key));
}

void cTSUICASComponent::UpdateButtons()
{
    if (!mPanels.empty()) return; // the panels inside have the buttons
    const bool isCollectionTab = IsCollectionTabSelected();
    bool canAdd = false;
    bool canRemove = false;
    bool canDelete = false;
    cGZPersistResourceKey key{};
    if (GetSelectedKey(&key)) {
        canAdd = mCatalog && mCatalog->GetCollectionCount() != 0;
        if (IsCollectionTabSelected())
            canRemove = !mItemNames.empty() && !mPageNames.empty() && mCatalog && mCatalog->GetCollectionCount() != 0;
        else
            canDelete = IsDeletable(&key);
    }

    cRZAutoRefCount<cIGZWinBtn> deleteButton;
    if (GetChildInterfaceRecursive(kDeleteButton, cIGZWinBtn::kIID, deleteButton.AsPPVoid())) {
        deleteButton->GetWindow()->SetFlag(kFlagEnabled, canDelete);
        deleteButton->GetWindow()->SetFlag(kFlagVisible, canDelete);
    }
    cRZAutoRefCount<cIGZWinBtn> removeButton;
    if (GetChildInterfaceRecursive(kRemoveFromCollectionButton, cIGZWinBtn::kIID, removeButton.AsPPVoid())) {
        removeButton->GetWindow()->SetFlag(kFlagEnabled, canRemove);
        removeButton->GetWindow()->SetFlag(kFlagVisible, isCollectionTab);
    }
    if (ifaces::cIGZWin *const addButton = GetChildWindowFromIDRecursive(kAddToCollectionButton))
        addButton->SetFlag(kFlagEnabled, canAdd);
}

void cTSUICASComponent::OnTabEntered(uint32_t tabId)
{
    if (!mCatalog || mTabs.GetSelected() != tabId || !mTabs.IsSwitching()) return;
    if (tabId == kAllItemsTab) {
        mCatalog->Deselect(false);
    } else if (tabId == kCollectionTab) {
        mCatalog->Refresh();
        mCatalog->SelectFirstWithoutItem(false);
    } else {
        return;
    }
    SetItemsChanged(true);
    RefreshItems();
}

void cTSUICASComponent::OnCollectionSelected(uint32_t)
{
    SetItemsChanged(true);
    if (!mCatalog->GetSelectedCollection()) mCatalog->SelectFirstWithoutItem(false);
    RefreshItems();
}

void cTSUICASComponent::AddToCollection(uint32_t)
{
    cGZPersistResourceKey key{};
    if (!mCatalog || !GetSelectedKey(&key)) {
        ShowNotice(PanelText::kNothingToAdd);
        return;
    }
    cITSUIServiceManager *const services = GetUIServiceManager();
    if (!services || !services->GetService2()) return;
    auto *const dialog = static_cast<cITSUIDialogService *>(services->GetService2())->GetSelectCollectionDialog();
    if (!dialog) return;
    dialog->SetTypeMask(GetCollectionTypes());
    dialog->SetShowsHidden(mSimEditor->ShowsHiddenContent());
    CollectionItemId none;
    if (dialog->Run(&none)) {
        cIGZUnknown *const collection = dialog->GetSelectedCollection();
        if (collection && services->GetService7()) {
            const CollectionItemId item{key.type, key.group, key.instance, key.resource};
            static_cast<cITSUICollectionsSupport *>(services->GetService7())->AddItemToCollection(collection, &item);
        }
    }
    dialog->SetTypeMask(cITSWinProcSelectCollectionDialog::kAllTypes);
    dialog->SetShowsHidden(false);
}

void cTSUICASComponent::RemoveFromCollection(uint32_t)
{
    cITSMainToolbar *const toolbar = Toolbar();
    cGZPersistResourceKey key{};
    if (!GetSelectedKey(&key)) {
        ShowNotice(PanelText::kNothingSelected);
        return;
    }
    if (!mCatalog || !IsCollectionTabSelected()) return;
    const PanelText title(PanelText::kRemoveTitle);
    const PanelText question(PanelText::kRemoveQuestion);
    if (toolbar->ShowDialog(question.AsInterface(), title.AsInterface(), kYesNoBox, 0, nullptr) == cGZWinMsgBox::kButtonNo)
        return;
    nTSCASCore::cITSBinInfo *const collection = mCatalog->GetSelectedCollection();
    cITSUIServiceManager *const services = GetUIServiceManager();
    if (!collection || !services || !services->GetService7()) return;
    const CollectionItemId item{key.type, key.group, key.instance, key.resource};
    if (static_cast<cITSUICollectionsSupport *>(services->GetService7())->RemoveItemFromCollection(collection, &item)) {
        SetItemsChanged(true);
        RefreshItems();
    }
}

void cTSUICASComponent::DeleteCustomContent(uint32_t)
{
    constexpr uint32_t kLotOutfitThumbnailType = 0x0c7e9a76;

    cITSMainToolbar *const toolbar = Toolbar();
    cGZPersistResourceKey key{};
    if (!GetSelectedKey(&key)) {
        ShowNotice(PanelText::kNothingSelected);
        return;
    }
    if (!IsDeletable(&key) || (mCatalog && mTabs.GetSelected() != kAllItemsTab)) return;
    const cRZString title = GetConfirmationText(kDeleteTitleText);
    const cRZString question = GetConfirmationText(kDeleteQuestionText);
    if (toolbar->ShowDialog(&question, &title, kYesNoBox, 0, nullptr) == cGZWinMsgBox::kButtonNo) return;

    const cTSUIWaitCursor waitCursor;
    mSimEditor->OnContentDeleted(&key);
    mCASSystem->DeleteContent(As<SkinKey>(&key));
    if (IsLotOutfitKey(&key)) {
        cGZPersistResourceKey thumbnailKey = key;
        thumbnailKey.type = kLotOutfitThumbnailType;
        ThumbnailService()->RemoveThumbnail(&thumbnailKey);
    }
    mSimEditor->MarkChanged(-1);
}

cRZString cTSUICASComponent::GetConfirmationText(uint32_t id)
{
    cRZString text;
    if (GetText(id, &text)) return text;
    if (id == kDeleteTitleText)
        text.mString = PanelText(PanelText::kDeleteTitle).mString.mString;
    else if (id == kDeleteQuestionText)
        text.mString = PanelText(PanelText::kDeleteQuestion).mString.mString;
    if (!text.IsEmpty()) SetText(id, &text);
    return text;
}

void cTSUICASComponent::SetItemsChanged(bool changed)
{
    mItemsChanged = changed;
    if (!changed) mFirstItem = 0;
}

void cTSUICASComponent::SetContext(uint32_t buttonId, cITSUIThumbnailFactoryCASContext *context)
{
    mContexts[buttonId].Assign(context);
}

// ---- thumbnails ----

bool cTSUICASComponent::TakeThumbnailWindows(uint32_t scriptId, uint32_t riid, void **ppv)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    std::list<ThumbnailWindows> &made = mThumbnailWindows[scriptId];
    for (const ThumbnailWindows &windows : made) {
        auto *const window = As<cIGZWin>(windows.mControls->GetWindowAt(0));
        if (!window || window->GetParent()) continue; // still shown
        controls = windows.mControls;
        window->SetAreaRect(&windows.mArea.left);
        if (cIGZWin *const picture = FindWindow(controls.Get(), kThumbnailPicture)) {
            cRZAutoRefCount<cIGZWinBitmap> bitmap;
            if (picture->QueryInterface(cIGZWinBitmap::kIID, bitmap.AsPPVoid())) {
                cRZAutoRefCount<cIGZBuffer> frame;
                ui_image::CopyBuffer(windows.mFrame.Get(), cIGZBuffer::kIid, frame.AsPPVoid());
                SetPicture(bitmap.Get(), frame.Get());
            }
        }
        break;
    }

    if (!controls) {
        LoadUIScript(scriptId, nullptr, nullptr, controls.AsOut(), true);
        if (!controls) return false;
        ThumbnailWindows windows;
        windows.mControls = controls;
        if (auto *const window = As<cIGZWin>(controls->GetWindowAt(0))) windows.mArea = *As<cGZRect>(window->GetAreaPtr());
        if (cIGZWin *const picture = FindWindow(controls.Get(), kThumbnailPicture)) {
            cRZAutoRefCount<cIGZWinBitmap> bitmap;
            cRZAutoRefCount<cIGZBuffer> frame;
            if (picture->QueryInterface(cIGZWinBitmap::kIID, bitmap.AsPPVoid()) &&
                bitmap->GetImage(cIGZBuffer::kIid, frame.AsPPVoid()))
                ui_image::CopyBuffer(frame.Get(), cIGZBuffer::kIid, windows.mFrame.AsPPVoid());
        }
        made.push_back(windows);
    }
    controls->SetOwnsWindows(false);
    return controls->QueryInterface(riid, ppv);
}

void cTSUICASComponent::AddThumbnail(const cIGZString *name, uint32_t id, bool toggles, bool isOn, uint32_t scriptId,
                                     void **out, cITSUIThumbnailFactoryCASContext *context, const cIGZString *tooltip,
                                     uint16_t productVersion, cIGZBuffer *image, bool custom)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!TakeThumbnailWindows(scriptId, cIGZScriptableControlSet::kIID, controls.AsPPVoid())) return;
    const cRZAutoRefCount<cIGZWin> window(As<cIGZWin>(controls->GetWindowAt(0)));
    if (!window) return;
    cRZAutoRefCount<cIGZWinFlatRect> frame;
    if (!window->QueryInterface(cIGZWinFlatRect::kIID, frame.AsPPVoid())) return;
    frame->QueryInterface(cIGZWin::kIid, out);
    window->SetCaption(name);
    uint32_t buttonId = window->GetID(); // the script gives the window its button's id
    window->SetID(id);
    if (buttonId == 0) buttonId = kThumbnailButton;

    cRZAutoRefCount<cIGZWinBtn> button;
    const cRZAutoRefCount<ifaces::cIGZWin> buttonWindow(frame->GetWindow()->GetChildWindowFromIDRecursive(buttonId));
    if (buttonWindow && buttonWindow->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) {
        SetContext(id, context);
        button->GetWindow()->SetID(id);
        button->GetWindow()->SetCaption(name);
        button->SetStyle(cIGZWinBtn::kStyleCaption, false);
        button->SetTooltip(tooltip);
        cIGZLegacyImage *states = nullptr;
        button->GetImage(&states);
        if (toggles) {
            button->SetImage(3, states, nullptr);
            if (isOn)
                button->SetOn();
            else
                button->SetOff();
        } else {
            button->SetImage(2, states, nullptr);
        }
    }

    ShowBadges(controls.Get(), productVersion, custom);

    const cRZAutoRefCount<cIGZWin> picture(FindWindow(controls.Get(), kThumbnailPicture));
    if (!picture) return;
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    picture->QueryInterface(cIGZWinBitmap::kIID, bitmap.AsPPVoid());
    if (bitmap)
        mPendingThumbnails.push_back(
            PendingThumbnail(context, As<ifaces::cIGZWin>(frame->GetWindow()), button.Get(), bitmap.Get(), image));
}

bool cTSUICASComponent::Update(uint32_t time)
{
    bool ok = true;
    if (!IsActive() || !IsVisible()) return ok;
    for (const cRZAutoRefCount<cITSUICASComponent> &panel : mPanels) {
        if (panel) ok &= panel->Update(time);
    }
    UpdateButtons();

    cITSUICASThumbnailService *const service = ThumbnailService();
    const bool isTesting = TSGlobals()->TestingCheatsEnabled();
    bool madeNewPicture = false;
    for (uint32_t drawn = 0; drawn < mThumbnailsPerUpdate && !mPendingThumbnails.empty();) {
        const PendingThumbnail pending = mPendingThumbnails.front();
        cITSUIThumbnailFactoryCASContext *const context = pending.mContext.Get();
        cIGZWinBitmap *const bitmap = pending.mBitmap.Get();
        const cGZPersistResourceKey key = context ? *context->GetCacheKey() : cGZPersistResourceKey{};
        bool isDrawn = true;
        if (bitmap) {
            if (isTesting && context && mSimEditor->ShowsHiddenContent() && pending.mButton) {
                cRZString description;
                DescribeContext(context, &description);
                if (!description.IsEmpty()) AddToTooltip(pending.mButton.Get(), description);
            }
            cRZAutoRefCount<cIGZBuffer> shown;
            const auto kept = mImages.find(key);
            if (!IsZeroKey(key) && kept != mImages.end()) {
                shown = kept->second;
                isDrawn = false;
            } else {
                cRZAutoRefCount<cIGZBuffer> image = pending.mImage;
                if (!image && context) {
                    madeNewPicture |= !service->HasThumbnail(&key);
                    service->GetContextThumbnail(context, &key, cIGZBuffer::kIid, image.AsPPVoid(), 0);
                }
                if (image) {
                    FitToBitmap(image.Get(), bitmap, shown);
                    if (!IsZeroKey(key)) mImages[key] = shown;
                }
            }
            if (shown) {
                SetPicture(bitmap, shown.Get());
                As<cIGZWin>(bitmap->GetWindow())->SetVisible(true);
                As<cIGZWin>(bitmap->GetWindow())->Invalidate();
            } else {
                As<cIGZWin>(bitmap->GetWindow())->Hide();
            }
        }
        if (isDrawn) ++drawn;
        mPendingThumbnails.pop_front();
    }
    if (madeNewPicture) {
        mSimEditor->MarkChanged(1);
        mSimEditor->Refresh(true, true);
    }
    return ok;
}

uint32_t cTSUICASComponent::GetEditedPartKind() { return mSimEditor->GetAgeCode(); }
uint32_t cTSUICASComponent::GetEditedPartSubKind() { return mSimEditor->GetGenderCode(); }
uint32_t cTSUICASComponent::GetEditedAgeIndex() { return mSimEditor->GetSpecies(); }
const cGZPersistResourceKey *cTSUICASComponent::GetEditedSkinTone() { return mSimEditor->GetSkinTone(); }

void cTSUICASComponent::DescribeContext(cITSUIThumbnailFactoryCASContext *context, cRZString *out)
{
    constexpr uint16_t kAnyCategory = 0xffff;

    switch (context->GetSubject()) {
    case caspicture::kOverlay: {
        SkinPtrVector overlays;
        SkinCatalog()->FindOverlayProps(&overlays, static_cast<uint8_t>(nTSCASCore::PartKindBit(GetEditedPartKind())),
                                        static_cast<uint8_t>(nTSCASCore::PartSubKindCode(GetEditedPartSubKind())),
                                        static_cast<uint8_t>(AgeIndexBit(GetEditedAgeIndex())), nullptr, nullptr,
                                        As<SkinKey>(context->GetOverlayFamily()), kAnyCategory);
        if (!overlays.empty()) out->mString = static_cast<nTSCASCore::cITSSkinEntryBase *>(overlays.front())->GetName();
        break;
    }
    case caspicture::kOutfit:
        if (cITSSimOutfitData *const outfit = context->GetOutfit()) GetFilePath(outfit->GetKey(), *out);
        break;
    case caspicture::kSkin: {
        cRZAutoRefCount<nTSCASCore::cITSSkinEntry> entry;
        if (LoadResource(*context->GetSkin(), nTSCASCore::cITSSkinEntry::kInterfaceId, entry))
            DescribeSkinEntry(*entry.Get(), out->mString);
        break;
    }
    default: break;
    }
}

// ---- pages ----

void cTSUICASComponent::UpdatePager(int32_t itemCount, int32_t itemsPerStep, uint32_t nextButtonId,
                                    uint32_t previousButtonId, uint32_t scrollbarId)
{
    mPendingThumbnails.clear();
    mItemCount = itemCount;
    mItemsPerStep = itemsPerStep;
    mNextButtonId = nextButtonId;
    mPreviousButtonId = previousButtonId;
    mPageNames.clear();
    auto name = mItemNames.begin();
    for (int32_t i = 0; i - mFirstItem < itemsPerStep && i < itemCount && name != mItemNames.end(); ++i, ++name) {
        if (i >= mFirstItem) mPageNames.push_back(*name);
    }

    const int32_t remaining = itemCount - mFirstItem;
    int32_t pageCount = 0;
    int32_t page = 0;
    if (itemsPerStep != 0) {
        pageCount = itemCount / itemsPerStep;
        page = pageCount - remaining / itemsPerStep;
        if (itemCount % itemsPerStep != 0) ++pageCount;
    }

    if (nextButtonId != 0) SetChildFlagNotify(GetWindow(), nextButtonId, remaining > itemsPerStep, true);
    if (previousButtonId != 0) SetChildFlagNotify(GetWindow(), previousButtonId, mFirstItem != 0, true);
    if (scrollbarId == 0) return;
    cRZAutoRefCount<cIGZWinScrollbar2> scrollbar;
    if (!GetChildInterfaceRecursive(scrollbarId, cIGZWinScrollbar2::kIID, scrollbar.AsPPVoid())) return;
    const bool scrolls = pageCount > 1;
    scrollbar->SetMinValue(0, true);
    scrollbar->SetMaxValue(scrolls ? pageCount : 0, false);
    scrollbar->SetVisibleRange(scrolls ? 1 : 0, true);
    scrollbar->SetValue(scrolls ? page : 0, false);
    scrollbar->GetWindow()->SetFlag(kFlagVisible, scrolls);
}

void cTSUICASComponent::Scroll(int32_t itemsPerStep, bool forward, uint32_t nextButtonId, uint32_t previousButtonId,
                               uint32_t scrollbarId)
{
    const auto itemCount = static_cast<int32_t>(mItemNames.size());
    if (!forward)
        mFirstItem = (std::max)(0, mFirstItem - itemsPerStep);
    else if (itemCount - mFirstItem > itemsPerStep)
        mFirstItem += itemsPerStep;
    UpdatePager(itemCount, itemsPerStep, nextButtonId, previousButtonId, scrollbarId);
    ShowUICursor(cRZCursorManager::kWait);
    RefreshItems();
    ShowUICursor(cRZCursorManager::kArrow);
}

void cTSUICASComponent::OnScrollbarMoved(uint32_t scrollbarId, int32_t page)
{
    const int32_t shownPage =
        mItemsPerStep != 0 ? mItemCount / mItemsPerStep - (mItemCount - mFirstItem) / mItemsPerStep : 0;
    if (page != shownPage) Scroll(mItemsPerStep, shownPage < page, mNextButtonId, mPreviousButtonId, scrollbarId);
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

namespace {
cTSUICASComponent *PanelOf(cITSUICASComponent *face) { return static_cast<cTSUICASComponent *>(face); }
} // namespace

bool __fastcall cTSUICASComponentAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSUICASComponent::QueryInterface(riid, ppv);
}
bool __fastcall cTSUICASComponentAdapters::DoMessage(Self *self, void *, cGZMessage *message)
{
    return self->cTSUICASComponent::DoMessage(message);
}
bool __fastcall cTSUICASComponentAdapters::Teardown(Self *self) { return self->cTSUICASComponent::Teardown(); }
cTSUICASComponent *__fastcall cTSUICASComponentAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSUICASComponent::~cTSUICASComponent();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
uint32_t __fastcall cTSUICASComponentAdapters::GetCollectionTypes(Self *self)
{
    return self->cTSUICASComponent::GetCollectionTypes();
}
bool __fastcall cTSUICASComponentAdapters::IsCollectionTabSelected(Self *self)
{
    return self->cTSUICASComponent::IsCollectionTabSelected();
}
void __fastcall cTSUICASComponentAdapters::UpdateButtons(Self *self) { self->cTSUICASComponent::UpdateButtons(); }
void __fastcall cTSUICASComponentAdapters::OnTabEntered(Self *self, void *, uint32_t tabId)
{
    self->cTSUICASComponent::OnTabEntered(tabId);
}
void __fastcall cTSUICASComponentAdapters::OnCollectionSelected(Self *self, void *, uint32_t catalogId)
{
    self->cTSUICASComponent::OnCollectionSelected(catalogId);
}
void __fastcall cTSUICASComponentAdapters::AddToCollection(Self *self, void *, uint32_t buttonId)
{
    self->cTSUICASComponent::AddToCollection(buttonId);
}
void __fastcall cTSUICASComponentAdapters::RemoveFromCollection(Self *self, void *, uint32_t buttonId)
{
    self->cTSUICASComponent::RemoveFromCollection(buttonId);
}
void __fastcall cTSUICASComponentAdapters::DeleteCustomContent(Self *self, void *, uint32_t buttonId)
{
    self->cTSUICASComponent::DeleteCustomContent(buttonId);
}
void __fastcall cTSUICASComponentAdapters::AddThumbnail(Self *self, void *, const cIGZString *name, uint32_t id, bool toggles,
                                                        bool isOn, uint32_t scriptId, void **out, Context *context,
                                                        const cIGZString *tooltip, uint16_t productVersion, cIGZBuffer *image,
                                                        bool custom)
{
    self->cTSUICASComponent::AddThumbnail(name, id, toggles, isOn, scriptId, out, context, tooltip, productVersion, image,
                                          custom);
}
bool __fastcall cTSUICASComponentAdapters::Init(Face *face, void *, cITSUISimEditor *editor)
{
    return PanelOf(face)->cTSUICASComponent::Init(editor);
}
bool __fastcall cTSUICASComponentAdapters::Shutdown(Face *face) { return PanelOf(face)->cTSUICASComponent::Shutdown(); }
bool __fastcall cTSUICASComponentAdapters::Update(Face *face, void *, uint32_t time)
{
    return PanelOf(face)->cTSUICASComponent::Update(time);
}
bool __fastcall cTSUICASComponentAdapters::Open(Face *face) { return PanelOf(face)->cTSUICASComponent::Open(); }
bool __fastcall cTSUICASComponentAdapters::Close(Face *face) { return PanelOf(face)->cTSUICASComponent::Close(); }
void __fastcall cTSUICASComponentAdapters::NotifyPanels(Face *face, void *, uint32_t event)
{
    PanelOf(face)->cTSUICASComponent::NotifyPanels(event);
}
void __fastcall cTSUICASComponentAdapters::SetFlags(Face *face, void *, uint32_t mask, bool on)
{
    PanelOf(face)->cTSUICASComponent::SetFlags(mask, on);
}
bool __fastcall cTSUICASComponentAdapters::AreFlagsSet(Face *face, void *, uint32_t mask)
{
    return PanelOf(face)->cTSUICASComponent::AreFlagsSet(mask);
}
bool __fastcall cTSUICASComponentAdapters::GetText(Face *face, void *, uint32_t id, cIGZString *out)
{
    return PanelOf(face)->cTSUICASComponent::GetText(id, out);
}
void __fastcall cTSUICASComponentAdapters::SetText(Face *face, void *, uint32_t id, const cIGZString *text)
{
    PanelOf(face)->cTSUICASComponent::SetText(id, text);
}
void __fastcall cTSUICASComponentAdapters::SetHeldObject(Face *face, void *, cIGZUnknown *object)
{
    PanelOf(face)->cTSUICASComponent::SetHeldObject(object);
}
void __fastcall cTSUICASComponentAdapters::ChangeListedPartFlags(Face *face, void *, uint32_t mask, bool on)
{
    PanelOf(face)->cTSUICASComponent::ChangeListedPartFlags(mask, on);
}
uint32_t __fastcall cTSUICASComponentAdapters::GetListedPartFlags(Face *face)
{
    return PanelOf(face)->cTSUICASComponent::GetListedPartFlags();
}
bool __fastcall cTSUICASComponentAdapters::FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window,
                                                         WindowMessage *message)
{
    return static_cast<Self *>(face)->cTSUICASComponent::FilterMessage(window, message);
}
void __fastcall cTSUICASComponentAdapters::SetItemsChanged(Self *self, void *, bool changed) { self->SetItemsChanged(changed); }
void __fastcall cTSUICASComponentAdapters::SetContext(Self *self, void *, uint32_t buttonId, Context *context)
{
    self->SetContext(buttonId, context);
}
bool __fastcall cTSUICASComponentAdapters::IsDeletable(Self *self, void *, const cGZPersistResourceKey *key)
{
    return self->IsDeletable(key);
}
cRZString *__fastcall cTSUICASComponentAdapters::GetConfirmationText(Self *self, void *, cRZString *out, uint32_t id)
{
    return ::new (out) cRZString(self->GetConfirmationText(id));
}
bool __fastcall cTSUICASComponentAdapters::TakeThumbnailWindows(Self *self, void *, uint32_t scriptId, uint32_t riid,
                                                                void **ppv)
{
    return self->TakeThumbnailWindows(scriptId, riid, ppv);
}
void __fastcall cTSUICASComponentAdapters::DescribeContext(Self *self, void *, Context *context, cRZString *out)
{
    self->DescribeContext(context, out);
}
uint32_t __fastcall cTSUICASComponentAdapters::GetEditedPartKind(Self *self) { return self->GetEditedPartKind(); }
uint32_t __fastcall cTSUICASComponentAdapters::GetEditedPartSubKind(Self *self) { return self->GetEditedPartSubKind(); }
uint32_t __fastcall cTSUICASComponentAdapters::GetEditedAgeIndex(Self *self) { return self->GetEditedAgeIndex(); }
const cGZPersistResourceKey *__fastcall cTSUICASComponentAdapters::GetEditedSkinTone(Self *self)
{
    return self->GetEditedSkinTone();
}
bool __fastcall cTSUICASComponentAdapters::SetUpGrid(Self *self, void *, cIGZWinGrid *grid) { return self->SetUpGrid(grid); }
bool __fastcall cTSUICASComponentAdapters::SetUpCatalog(Self *self) { return self->SetUpCatalog(); }
void __fastcall cTSUICASComponentAdapters::UpdatePager(Self *self, void *, int32_t itemCount, int32_t itemsPerStep,
                                                       uint32_t nextButtonId, uint32_t previousButtonId, uint32_t scrollbarId)
{
    self->UpdatePager(itemCount, itemsPerStep, nextButtonId, previousButtonId, scrollbarId);
}
void __fastcall cTSUICASComponentAdapters::Scroll(Self *self, void *, int32_t itemsPerStep, bool forward,
                                                  uint32_t nextButtonId, uint32_t previousButtonId, uint32_t scrollbarId)
{
    self->Scroll(itemsPerStep, forward, nextButtonId, previousButtonId, scrollbarId);
}
void __fastcall cTSUICASComponentAdapters::OnScrollbarMoved(Self *self, void *, uint32_t scrollbarId, int32_t page)
{
    self->OnScrollbarMoved(scrollbarId, page);
}
bool __fastcall cTSUICASComponentAdapters::HashImageKey(const cTSUICASComponent::ImageKeyHash *self, void *,
                                                        const cGZPersistResourceKey *key)
{
    return (*self)(*key);
}
cTSUICASComponent::PendingThumbnail *__fastcall cTSUICASComponentAdapters::ConstructPending(
    void *memory, void *, Context *context, ifaces::cIGZWin *window, cIGZWinBtn *button, cIGZWinBitmap *bitmap,
    cIGZBuffer *image)
{
    return ::new (memory) cTSUICASComponent::PendingThumbnail(context, window, button, bitmap, image);
}
cTSUICASComponent::PendingThumbnail *__fastcall cTSUICASComponentAdapters::CopyPending(
    void *memory, void *, const cTSUICASComponent::PendingThumbnail &other)
{
    return ::new (memory) cTSUICASComponent::PendingThumbnail(other);
}
void __fastcall cTSUICASComponentAdapters::DestroyPending(cTSUICASComponent::PendingThumbnail *self)
{
    self->cTSUICASComponent::PendingThumbnail::~PendingThumbnail();
}

} // namespace nTSUICAS
