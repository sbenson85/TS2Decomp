// nTSSG::cSeasonManager (lane 261113i, scenegraph LT3b). See the header.
#include "sg/cSeasonManager.h"
#include "sg/SGLightingReceivers.h" // the typed weather and object faces

#include "app/AppInit.h"            // HasOptionBits
#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/cIMaterialManager.h" // slot 32 IsAvailable (uint8_t)
#include "rz/Singleton_20ddfb.h"    // TSGlobals
#include "gz/cIGZString.h"
#include "misc/UtilitiesE.h"        // GetCachedQueriedObject: the material manager (cell 0x10f8fcc)
#include "rz/cRZString.h"
#include "sg/cMaterialManager.h"    // nGZSceneGraph::cIMaterialManager
#include "sg/cMaterialNameParts.h"
#include "sg/SgSystemService.h"     // GetCachedStateService
#include "sg/cLotImposterDesignModes.h" // cDesignModes (LoadFromObject, SetName, RewriteForLod: cLotImposter's)
#include "ts/cTSEffectsManager.h"   // cITSEffectsManager
#include "ts/cTSGlobals.h"          // cITSGlobals

#include <new>
#include "ifaces/cITSSGSystem.h"
#include "rz/ServiceGetters.h" // GetCachedEffectsManager (0xb39000)
#include "ifaces/cITSWeatherInfo.h"

namespace nTSSG {

namespace {

// 0xb39000 (ours, GetCachedEffectsManager): the effects manager (cell 0x10faf84).
cITSEffectsManager *EffectsManager()
{
    return static_cast<cITSEffectsManager *>(GetCachedEffectsManager());
}

// The weather (the game's globals' slot 33) and a scene object, through their typed faces (sg/SGLightingReceivers.h).
using WeatherSeasons = cITSWeatherInfoOvercast;

constexpr char kSnowTag[] = "SWX";           // 0xdb3944: a texture name's season tag (5 characters with the digits)
constexpr char kLodTag[] = "lod90";          // 0xdb9424: tags go before the level-of-detail suffix
constexpr char kSeasonTagFormat[] = "SWX0%d"; // 0xdb941c
constexpr char kHeavySnowTag[] = "SWX06";     // 0xdb9414
constexpr char kSnowTag5[] = "SWX05";         // 0xdb940c
constexpr char kSwx00Tag[] = "SWX00";         // built inline by 0x336fc0 (no image constant)

// Whether the scene graph has the model `variant` names: the system is fetched before the name is read.
bool ModelExists(cIGZString *variant)
{
    void *const system = GetCachedStateService();
    const char *const name = variant->ToChar();
    // HasModel 0x249fd0: the name, no group
    return As<ifaces::cITSSGSystem>(system)->HasModel(const_cast<char *>(name), nullptr);
}

// The table's key for a texture name (SelectSeasonVariant's and SelectSwx00Variant's): its text (length read before
// the data) without its first "SWX" tag (case-insensitive; the five characters from there erased, through the key's
// own slot 26).
void MakeVariantKey(cIGZString *base, nGZLog::LogString &key)
{
    const uint32_t length = base->Strlen();
    const char *const data = base->Data();
    cRZString text;
    text.mString.assign(data, length);
    const int32_t at = text.Find(kSnowTag, 0, false);
    key.mString = text.mString;
    if (at >= 0) key.AsInterface()->Erase(static_cast<uint32_t>(at), 5); // -1 (not found) is negative too
}

} // namespace

bool cSeasonManager::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) return false;
    if (iid == cISeasonManager::kIid) {
        cISeasonManager *const face = this;
        *out = face;
        AddRef();
        return true;
    }
    return rz::cRZUnknown::QueryInterface(iid, out);
}

// 0x337400: the table emptied (only when it has entries); true.
bool cSeasonManager::Shutdown()
{
    if (!mVariants.empty()) mVariants.clear();
    return true;
}

// 0x336130: the object's model name (its slot 124; an empty name without an object) handed to slot 5.
bool cSeasonManager::ApplySeasonToObject(void *object, void *weather)
{
    cRZString name;
    if (object != nullptr) {
        name.FromChar(As<cITSObjectModelNameText>(object)->GetModelName());
    }
    const bool applied = ApplySeason(object, name.AsInterface(), weather);
    return applied;
}

// 0x335e50: the season's variant chosen (slot 7, its answer unused; the object's slot 113 byte as `apply`). When it
// differs from the object's model name (case-insensitive), the object's design modes are read, the model swapped (slot
// 78, its answer the result) and the modes applied to the new model. Then the "SWX00" texture: in winter with heavy
// snow (weather slots 17 == 3, 31 == 1, 29 == 2) through slot 79, otherwise through slot 80 unless the model was
// swapped successfully.
bool cSeasonManager::ApplySeason(void *object, cIGZString *name, void *weather)
{
    if (object == nullptr) return false;
    if (weather == nullptr) {
        // ORIGINAL-BUG: the globals are used without the null test UpdateSeasonEffects makes.
        weather = TSGlobals()->GetWeatherInfo();
        if (weather == nullptr) return false;
    }
    if (As<cITSObjectModelName>(object)->GetModel() == nullptr) return false;
    if (name->IsEmpty()) return false;

    cRZString variant;
    const uint8_t apply = static_cast<uint8_t>(As<cITSObjectModelKind>(object)->GetApplySeasonFlag());
    SelectSeasonVariant(name, variant.AsInterface(), weather, apply);
    bool swapped = false;
    bool result = true;
    {
        cDesignModes modes;
        cRZString current;
        current.FromChar(As<cITSObjectModelNameText>(object)->GetModelName());
        if (!variant.IsEqual(*current.AsInterface(), false)) {
            modes.LoadFromObject(static_cast<cIGZUnknown *>(object));
            swapped = As<cITSObjectModelFace>(object)->SwapModel(variant.ToChar(), 1);
            result = swapped;
            ApplyDesignModes(object, &modes);
        }
        cRZString texture;
        if (SelectSwx00Variant(name, texture.AsInterface())) {
            if (As<WeatherSeasons>(weather)->GetSeason() == 3 && As<WeatherSeasons>(weather)->GetPrecipitationKind() == 1 && As<WeatherSeasons>(weather)->GetPrecipitationIntensity() == 2) {
                As<cITSObjectModelFace>(object)->SetSnowTexture(texture.ToChar());
            } else if (!swapped) {
                As<cITSObjectModelFace>(object)->SetSeasonTexture(texture.ToChar());
            }
        }
    } // modes (0x335a60)
    return result;
}

// 0x335ce0
void cSeasonManager::ApplyDesignModes(void *object, const cDesignModes *modes)
{
    if (modes->mModes.size() == 0) return;
    cRZString name;
    name.FromChar(As<cITSObjectModelNameText>(object)->GetModelName());
    if (!name.IsEmpty()) {
        alignas(cDesignModes) unsigned char memory[sizeof(cDesignModes)];
        cDesignModes *const copy = CopyDesignModes(memory, *modes);
        copy->SetName(name.ToChar(), false);
        copy->RewriteForLod();
        for (const auto &mode : copy->mModes) {
            As<cITSObjectModelBinding>(object)->BindSubsetMaterial(mode.second.mString.c_str(), mode.first.mString.c_str(), 1);
        }
        copy->~cDesignModes();
    }
}

// 0x335740: each member copied in order (a string's copy: the cRZString vtable, count 0).
cDesignModes *cSeasonManager::CopyDesignModes(void *memory, const cDesignModes &modes)
{
    auto *const copy = static_cast<cDesignModes *>(memory);
    new (&copy->mTag) cMapString(modes.mTag);
    new (&copy->mName) cMapString(modes.mName);
    new (&copy->mModes) cDesignModeMap(modes.mModes);
    return copy;
}

// 0x336fc0
bool cSeasonManager::SelectSwx00Variant(cIGZString *name, cIGZString *out)
{
    constexpr uint16_t kBit = 0x40;
    nGZLog::LogString key;
    MakeVariantKey(name, key);
    SeasonFlags &flags = mVariants[key];
    *out = *key.AsInterface();
    if ((flags.known & kBit) == 0) {
        {
            nGZLog::LogString tag(kSwx00Tag);
            out->Append(*tag.AsInterface());
        }
        if (ModelExists(out)) {
            flags.on = static_cast<uint16_t>(flags.on | kBit);
            flags.known = static_cast<uint16_t>(flags.known | kBit);
            return true;
        }
        out->Erase(0, 0xffffffffu);
        flags.on = static_cast<uint16_t>(flags.on & ~kBit);
        flags.known = static_cast<uint16_t>(flags.known | kBit);
        return false;
    }
    if ((flags.on & kBit) == 0) return false;
    nGZLog::LogString tag(kSwx00Tag);
    out->Append(*tag.AsInterface());
    return true;
}

// 0x336330
int cSeasonManager::TestSeason(const SeasonFlags &flags, uint16_t mask)
{
    if ((flags.known & mask) == 0) return 2;
    return (flags.on & mask) != 0 ? 1 : 0;
}

// 0x337380
void cSeasonManager::AddSeasonTag(cIGZString *variant, const cIGZString &tag)
{
    const int32_t at = variant->Find(kLodTag, 0, false);
    if (at == -1) variant->Append(tag);
    else variant->Insert(static_cast<uint32_t>(at), tag);
}

// 0x337290: the position comes from the key (the variant is its copy here).
void cSeasonManager::AddSeasonNumberTag(const cIGZString *key, uint32_t season, cIGZString *variant)
{
    *variant = *key;
    cRZString tag;
    tag.Sprintf(kSeasonTagFormat, static_cast<int>(season + 1));
    const int32_t at = key->Find(kLodTag, 0, false);
    if (at == -1) variant->Append(*tag.AsInterface());
    else variant->Insert(static_cast<uint32_t>(at), *tag.AsInterface());
}

// 0x336ad0: the key is `base` without its first "SWX" tag (case-insensitive; the five characters from there erased).
// The variant starts as the key. In winter with snow (weather slot 31 == 1, slot 29 not 0; slot 29 == 2 tries the
// heavy-snow "SWX06" first) the snow variants are tried, then the season's "SWX0<season + 1>". An unknown variant is
// looked up in the scene graph once and the answer kept (known bit set, on bit when found); a known missing one puts
// the key back in `variant`.
bool cSeasonManager::SelectSeasonVariant(cIGZString *base, cIGZString *variant, void *weather, uint8_t apply)
{
    if (weather == nullptr) {
        // ORIGINAL-BUG: the globals are used without the null test UpdateSeasonEffects makes.
        weather = TSGlobals()->GetWeatherInfo();
        if (weather == nullptr) return false;
    }
    nGZLog::LogString key;
    MakeVariantKey(base, key);
    SeasonFlags &flags = mVariants[key];
    const uint32_t season = As<WeatherSeasons>(weather)->GetSeason();
    *variant = *key.AsInterface();

    // One snow variant: true when it is chosen, false to go on.
    auto trySnow = [&](uint16_t bit, const char *name) {
        const int state = TestSeason(flags, bit);
        if (state == 0) return false;
        {
            nGZLog::LogString tag(name);
            AddSeasonTag(variant, *tag.AsInterface());
        }
        if (state == 1) return true;
        if (ModelExists(variant)) {
            flags.on = static_cast<uint16_t>(flags.on | bit);
            flags.known = static_cast<uint16_t>(flags.known | bit);
            return true;
        }
        *variant = *key.AsInterface();
        flags.on = static_cast<uint16_t>(flags.on & ~bit);
        flags.known = static_cast<uint16_t>(flags.known | bit);
        return false;
    };
    if (apply != 0 && season == 3 && As<WeatherSeasons>(weather)->GetPrecipitationKind() == 1 && As<WeatherSeasons>(weather)->GetPrecipitationIntensity() != 0) {
        if (As<WeatherSeasons>(weather)->GetPrecipitationIntensity() == 2 && trySnow(0x20, kHeavySnowTag)) return true;
        if (trySnow(0x10, kSnowTag5)) return true;
    }

    const uint16_t bit = static_cast<uint16_t>(1u << (season & 0x1f)); // shl ax, cl: 0 from 16 to 31
    if ((flags.known & bit) == 0) {
        AddSeasonNumberTag(key.AsInterface(), season, variant);
        if (ModelExists(variant)) {
            flags.on = static_cast<uint16_t>(flags.on | bit);
            flags.known = static_cast<uint16_t>(flags.known | bit);
            return true;
        }
        *variant = *key.AsInterface();
        flags.on = static_cast<uint16_t>(flags.on & ~bit);
        flags.known = static_cast<uint16_t>(flags.known | bit);
        return false;
    }
    if ((flags.on & bit) == 0) return false;
    AddSeasonNumberTag(key.AsInterface(), season, variant);
    return true;
}

namespace {

// Whether the material manager has the material the parts name (joined; false without a manager, the joined name not
// built then).
bool MaterialAvailable(cMaterialNameParts &parts)
{
    auto *const materials = static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
    if (materials == nullptr) return false;
    StringLocal joined([&](cRZString *raw) { parts.Join(raw); }, 0);
    // Slot 32 IsAvailable: its byte tested (al != 0 -> 1). Through the generated interface's uint8_t slot, not
    // nGZSceneGraph::cIMaterialManager's `bool IsAvailable`, which would pass al through unnormalised.
    return As<ifaces::cIMaterialManager>(materials)->IsAvailable(const_cast<char *>(joined.I()->ToChar())) != 0;
}

// `out` made the parts' joined name (through its slot 16).
void AssignJoined(cMaterialNameParts &parts, cIGZString *out)
{
    StringLocal joined([&](cRZString *raw) { parts.Join(raw); }, 0);
    *out = *joined.I();
}

} // namespace

// 0x336360: the parts of `name` (season tags "SWX??" stripped) key the table. The tags go on through AppendSuffix, which only acts
// on invalid parts (see its ORIGINAL-BUG): for a valid name `out` is the stripped name whatever the season.
bool cSeasonManager::SelectMaterialVariant(cIGZString *name, cIGZString *out, void *weather)
{
    if (weather == nullptr) {
        // ORIGINAL-BUG: the globals are used without the null test UpdateSeasonEffects makes.
        weather = TSGlobals()->GetWeatherInfo();
        if (weather == nullptr) return false;
    }
    MaterialNameLocal partsLocal(name);
    cMaterialNameParts &parts = *partsLocal;
    if (!parts.IsValid()) return false;
    parts.StripLods();
    SeasonFlags *flags;
    {
        StringLocal key([&](cRZString *raw) { parts.Join(raw); }, 0);
        flags = &mVariants[static_cast<const nGZLog::LogString &>(key.s)];
    }
    const uint32_t season = As<WeatherSeasons>(weather)->GetSeason();

    // One snow variant: true when it is chosen, false to go on.
    auto trySnow = [&](uint16_t bit, const char *text) {
        const int state = TestSeason(*flags, bit);
        if (state == 0) return false;
        {
            StringLocal tag(text);
            parts.AppendSuffix(tag.I());
        }
        if (state == 1) {
            AssignJoined(parts, out);
            return true;
        }
        if (MaterialAvailable(parts)) {
            flags->on = static_cast<uint16_t>(flags->on | bit);
            flags->known = static_cast<uint16_t>(flags->known | bit);
            AssignJoined(parts, out);
            return true;
        }
        parts.StripLods();
        flags->on = static_cast<uint16_t>(flags->on & ~bit);
        flags->known = static_cast<uint16_t>(flags->known | bit);
        return false;
    };
    if (season == 3 && As<WeatherSeasons>(weather)->GetPrecipitationKind() == 1 && As<WeatherSeasons>(weather)->GetPrecipitationIntensity() != 0) {
        if (As<WeatherSeasons>(weather)->GetPrecipitationIntensity() == 2 && trySnow(0x20, kHeavySnowTag)) return true;
        if (trySnow(0x10, kSnowTag5)) return true;
    }

    const uint16_t bit = static_cast<uint16_t>(1u << (season & 0x1f)); // shl ax, cl: 0 from 16 to 31
    StringLocal tag;
    tag->Sprintf(kSeasonTagFormat, static_cast<int>(season + 1));
    bool chosen;
    if ((flags->known & bit) == 0) {
        parts.AppendSuffix(tag.I());
        chosen = MaterialAvailable(parts);
        flags->known = static_cast<uint16_t>(flags->known | bit);
        if (chosen) {
            flags->on = static_cast<uint16_t>(flags->on | bit);
        } else {
            flags->on = static_cast<uint16_t>(flags->on & ~bit);
            parts.StripLods();
        }
    } else if ((flags->on & bit) != 0) {
        parts.AppendSuffix(tag.I());
        chosen = true;
    } else {
        parts.StripLods();
        chosen = false;
    }
    AssignJoined(parts, out);
    return chosen;
}

// 0x336200: with an effects manager, bits 0xb, 4-10 and 0xc-0x12 off but 0xd (summer) on.
void cSeasonManager::ClearSeasonEffects()
{
    cITSEffectsManager *const effects = EffectsManager();
    if (effects == nullptr) return;
    effects->SetDebugBit(0xb, false);
    effects->SetDebugBit(4, false);
    effects->SetDebugBit(5, false);
    effects->SetDebugBit(6, false);
    effects->SetDebugBit(7, false);
    effects->SetDebugBit(8, false);
    effects->SetDebugBit(9, false);
    effects->SetDebugBit(10, false);
    effects->SetDebugBit(0xc, false);
    effects->SetDebugBit(0xd, true);
    effects->SetDebugBit(0xe, false);
    effects->SetDebugBit(0xf, false);
    effects->SetDebugBit(0x10, false);
    effects->SetDebugBit(0x11, false);
    effects->SetDebugBit(0x12, false);
}

// 0x337450: without option bit 0x80, the season bits cleared (0x336200). Otherwise, given the globals, their weather
// and the effects manager: bit 0xb on, then each weather and season bit from the weather's slots, each slot read again
// for each bit.
void cSeasonManager::UpdateSeasonEffects()
{
    if (static_cast<uint8_t>(appinit::HasOptionBits(0x80)) == 0) {
        ClearSeasonEffects();
        return;
    }
    cITSGlobals *const globals = TSGlobals();
    if (globals == nullptr) return;
    void *const weather = globals->GetWeatherInfo();
    if (weather == nullptr) return;
    cITSEffectsManager *const effects = EffectsManager();
    if (effects == nullptr) return;
    effects->SetDebugBit(0xb, true);
    effects->SetDebugBit(4, As<WeatherSeasons>(weather)->GetWeatherKindA() == 1);
    effects->SetDebugBit(5, As<WeatherSeasons>(weather)->GetWeatherKindA() == 2);
    effects->SetDebugBit(6, As<WeatherSeasons>(weather)->GetWeatherKindA() == 3);
    effects->SetDebugBit(7, As<WeatherSeasons>(weather)->GetWeatherKindB() == 1);
    effects->SetDebugBit(8, As<WeatherSeasons>(weather)->GetWeatherKindB() == 2);
    effects->SetDebugBit(9, As<WeatherSeasons>(weather)->GetWeatherKindB() == 3);
    effects->SetDebugBit(10, As<WeatherSeasons>(weather)->GetOvercast() == 1);
    effects->SetDebugBit(0xc, As<WeatherSeasons>(weather)->GetSeason() == 0);
    effects->SetDebugBit(0xd, As<WeatherSeasons>(weather)->GetSeason() == 1);
    effects->SetDebugBit(0xe, As<WeatherSeasons>(weather)->GetSeason() == 2);
    effects->SetDebugBit(0xf, As<WeatherSeasons>(weather)->GetSeason() == 3);
    effects->SetDebugBit(0x10, As<WeatherSeasons>(weather)->GetPrecipitationIntensity() == 1);
    effects->SetDebugBit(0x11, As<WeatherSeasons>(weather)->GetPrecipitationIntensity() == 2);
    effects->SetDebugBit(0x12, As<WeatherSeasons>(weather)->GetPrecipitationKind() == 1);
}

cSeasonManager *__fastcall cSeasonManagerAdapters::Construct(Self *memory, void *)
{
    return new (memory) cSeasonManager;
}

cISeasonManager *__cdecl cSeasonManagerAdapters::Create()
{
    cSeasonManager *const made = new cSeasonManager;
    return made;
}

int __fastcall cSeasonManagerAdapters::TestSeason(const SeasonFlags *flags, void *, uint16_t mask)
{
    return Self::TestSeason(*flags, mask);
}

} // namespace nTSSG
