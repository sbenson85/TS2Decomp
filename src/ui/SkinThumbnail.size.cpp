// The pictures of Create-a-Sim skins (src/ui/SkinThumbnail.h). Built /O1 as the game's.
#include "ui/SkinThumbnail.h"

#include "cas/AgeBits.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinEntry.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/HexParse.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimDNA.h" // SkinKeyToText
#include "ui/ClothingDialogShared.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

using namespace nTSCASCore;

namespace {

constexpr uint32_t kCategoryBits = 13;

const char *AgeName(uint32_t age)
{
    switch (age) {
    case 0: return "toddler";
    case 1: return "child";
    case 2: return "teen";
    case 3: return "adult";
    case 4: return "elder";
    case 7: return "youngadult";
    default: return "";
    }
}

const char *GenderName(uint32_t gender)
{
    switch (gender) {
    case 0: return "male";
    case 1: return "female";
    default: return "";
    }
}

const char *SpeciesName(uint32_t species)
{
    switch (species) {
    case 1: return "dog";
    case 2: return "smalldog";
    case 3: return "cat";
    default: return ""; // people
    }
}

SkinPictureKind PictureKind(cITSSkinEntryBase *skin)
{
    switch (skin->GetParts()) {
    case kPartHair: return kPictureHair;
    case kPartFace: return kPictureFace;
    case kPartTop: return kPictureTop;
    case kPartBottom: return kPictureBottom;
    default: return kPictureBody;
    }
}

uint64_t ThumbnailId(const cRZString &name, const cGZPersistResourceKey &key)
{
    return static_cast<uint64_t>(key.instance) << 32 | StringKeyParser::Crc32(name.ToChar(), true);
}

} // namespace

void __cdecl SimKindName(cIGZString *out, uint32_t age, uint32_t gender, uint32_t species, bool unique)
{
    cRZString name(AgeName(age));
    name += GenderName(gender);
    name += SpeciesName(species);
    if (!unique) {
        out->Sprintf("%s", name.ToChar());
        return;
    }
    uint32_t number = 0;
    GZCOM()->CreateGuid(&number);
    out->Sprintf("%s_0x%x", name.ToChar(), number);
}

uint64_t __cdecl SkinThumbnailId(uint32_t age, uint32_t gender, uint32_t species, const cGZPersistResourceKey *key)
{
    cRZString skin;
    skin.Sprintf("%d-%d-%d", key->group, key->type, key->instance);
    cRZString kind;
    SimKindName(&kind, age, gender, species, false);
    cRZString name;
    name.Sprintf("%s_%s", kind.ToChar(), skin.ToChar());
    return ThumbnailId(name, *key);
}

uint64_t __cdecl TonedSkinThumbnailId(uint32_t age, uint32_t gender, uint32_t, const cGZPersistResourceKey *key,
                                      const char *hairTone)
{
    if (hairTone == nullptr) return 0;
    cRZString skin;
    skin.Sprintf("%d-%d-%d", key->group, key->type, key->instance);
    cRZString kind;
    SimKindName(&kind, age, gender, 0, false);
    cRZString name;
    name.Sprintf("%s_%s_%s", kind.ToChar(), skin.ToChar(), hairTone);
    return ThumbnailId(name, *key);
}

uint32_t __cdecl FirstOutfitCategory(uint32_t categories)
{
    for (uint32_t i = 0; i < kCategoryBits; ++i) {
        if ((categories & 1u << i) != 0) return 1u << i;
    }
    return 0;
}

bool __cdecl CreateSkinThumbnailContext(const cGZPersistResourceKey *key, uint32_t iid, void **out)
{
    cRZAutoRefCount<cITSSkinEntry> skin;
    if (!clothing::LoadSkin(*key, skin)) return false;

    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
    GZCOM()->GetClassObject(cITSUIThumbnailFactoryCASContext::kClassId, cITSUIThumbnailFactoryCASContext::kIid,
                            context.AsPPVoid());
    cITSSkinEntryBase *entry = skin->GetSkinEntryBase();
    const uint32_t age = AgeFlagsToCode(entry->GetAge());
    const uint32_t gender = GenderFlagsToCode(entry->GetGender());
    const uint32_t species = SpeciesFlagsToCode(entry->GetSpecies());
    const cGZPersistResourceKey *hairTone = skin->GetHairTone();
    uint64_t id;
    if (clothing::SameKey(*hairTone, *GetZeroResourceKey())) {
        id = SkinThumbnailId(age, gender, species, key);
    } else {
        GZServiceString hairToneText;
        SkinKeyToText(hairTone, &hairToneText);
        id = TonedSkinThumbnailId(age, gender, species, key, hairToneText.c_str());
    }

    const cGZPersistResourceKey skinTone = clothing::DefaultSkinTone();
    context->SetSubject(caspicture::kSkin);
    context->SetFraming(species != 0 ? kPicturePet : PictureKind(entry));
    context->SetSkin(key);
    context->SetSkinTone(&skinTone);
    context->SetHairTone(skin->GetHairTone());
    context->SetAge(age);
    context->SetGender(gender);
    context->SetSpecies(species);
    context->SetThumbnailId(id);
    context->SetCategory(FirstOutfitCategory(skin->GetCategory()));
    context->SetParts(entry->GetParts());
    return context->QueryInterface(iid, out);
}

bool __cdecl GetSkinThumbnail(const cGZPersistResourceKey *key, uint32_t iid, void **out)
{
    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
    if (!CreateSkinThumbnailContext(key, cITSUIThumbnailFactoryCASContext::kIid, context.AsPPVoid())) return false;
    const cRZAutoRefCount<cITSUIThumbnailService> thumbnails(
        static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3()));
    const uint64_t id = context->GetThumbnailId();
    return thumbnails->GetDefaultThumbnail(context.Get(), static_cast<uint32_t>(id), static_cast<uint32_t>(id >> 32), iid,
                                           out);
}
