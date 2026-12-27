// nTSCASCore::cTSSimOutfitData::WriteToPropertySet (0xb95470): the outfit as a package stores it.
#include "cas/cTSSimOutfitData.h"

#include "gz/cGZAny.h"
#include "ts/cTSSimDNA.h" // SkinKeyToText

#include <cstring>

namespace nTSCASCore {

namespace {

bool IsZero(const cGZPersistResourceKey &key) { return std::memcmp(&key, GetZeroResourceKey(), sizeof(key)) == 0; }

// Names and stores the properties of an outfit. Resource keys go to the list saved beside the set; a property holds the
// key's index there.
class PropertyWriter {
public:
    PropertyWriter(cIGZPropertySetString *props, ResourceKeyVector *keys) : mProps(props), mKeys(keys) {}

    void Uint(const char *name, uint32_t value)
    {
        const GZServiceString key(name);
        gz::AnyUint32 any(value);
        mProps->SetProperty(&key, &any);
    }
    void Float(const char *name, float value)
    {
        const GZServiceString key(name);
        gz::AnyFloat32 any(value);
        mProps->SetProperty(&key, &any);
    }
    void String(const char *name, const char *value)
    {
        const GZServiceString key(name);
        gz::AnyString any(value);
        mProps->SetProperty(&key, &any);
    }
    // A skin tone, colour, creator...: a key written as text.
    void KeyText(const char *name, const cGZPersistResourceKey &value)
    {
        GZServiceString text;
        SkinKeyToText(&value, &text);
        String(name, text.c_str());
    }
    void KeyIndex(const char *name, const cGZPersistResourceKey &value) { Uint(name, FindOrAddResourceKey(&value, mKeys)); }
    void Remove(const char *name)
    {
        const GZServiceString key(name);
        mProps->RemoveProperty(&key);
    }

    // The names of one entry of a numbered list: "<format of the index>".
    static cRZString Numbered(const char *format, uint32_t index)
    {
        cRZString name;
        name.Sprintf(format, index);
        return name;
    }
    void UintAsText(const cRZString &name, uint32_t value) { String(name.ToChar(), Numbered("%u", value).ToChar()); }

    // One list of part keys: its length, its map key, and each key's index.
    void PartKeys(const char *countFormat, const char *mapKeyFormat, const char *keyFormat, uint32_t index, uint32_t mapKey,
                  const ResourceKeyVector &partKeys)
    {
        UintAsText(Numbered(countFormat, index), static_cast<uint32_t>(partKeys.size()));
        UintAsText(Numbered(mapKeyFormat, index), mapKey);
        uint32_t entry = 0;
        for (const cGZPersistResourceKey &key : partKeys) {
            cRZString name;
            name.Sprintf(keyFormat, index, entry++);
            KeyIndex(name.ToChar(), key);
        }
    }
    void Names(const char *countName, const char *nameFormat, const OutfitNameVector &names)
    {
        Uint(countName, static_cast<uint32_t>(names.size()));
        for (uint32_t i = 0; i < names.size(); ++i) String(Numbered(nameFormat, i).ToChar(), names[i].ToChar());
    }

private:
    cIGZPropertySetString *mProps;
    ResourceKeyVector *mKeys;
};

// A human's override list is told from the standard ones by where its part is: a byte higher.
uint32_t HumanOverrideKey(uint32_t mapKey) { return (mapKey & 0xffff) << 8 | (mapKey & 0xffff0000); }

} // namespace

void cTSSimOutfitData::WriteToPropertySet(cIGZPropertySetString *props, ResourceKeyVector *keys)
{
    PropertyWriter writer(props, keys);

    writer.Uint("product", GetProduct());
    writer.Uint("age", GetAges());
    writer.Uint("gender", GetGenders());
    writer.Uint("species", GetSpecies());
    writer.Uint("allowedparts", GetAllowedParts());
    writer.Float("stretch", GetStretch());
    writer.KeyText("skincolor", *GetSkinTone());
    writer.KeyText("haircolor", *GetHairTone());
    writer.KeyText("eyecolor", *GetEyeColor());
    writer.KeyIndex("skeletonkeyidx", *GetSkeletonKey());
    writer.Uint("fitness", GetFitness());
    writer.Uint("validparts", GetValidParts());
    writer.Uint("activecat", GetActiveCategory());
    writer.KeyText("creatorid", *GetCreator());

    // A human's lists share one numbering, the standard ones first; a pet's overrides are numbered on their own.
    if (GetSpecies() == kSpeciesHuman) {
        writer.Uint("listcnt", static_cast<uint32_t>(mOverridePartKeys.size() + mPartKeys.size()));
        uint32_t index = 0;
        for (const auto &[mapKey, partKeys] : mPartKeys)
            writer.PartKeys("ls%d", "lk%d", "le%d_%d", index++, mapKey, partKeys);
        for (const auto &[mapKey, partKeys] : mOverridePartKeys)
            writer.PartKeys("ls%d", "lk%d", "le%d_%d", index++, HumanOverrideKey(mapKey), partKeys);
        return;
    }

    writer.Uint("listcntStd", static_cast<uint32_t>(mPartKeys.size()));
    uint32_t index = 0;
    for (const auto &[mapKey, partKeys] : mPartKeys)
        writer.PartKeys("lss%d", "lks%d", "les%d_%d", index++, mapKey, partKeys);
    writer.Uint("listcntOverride", static_cast<uint32_t>(mOverridePartKeys.size()));
    index = 0;
    for (const auto &[mapKey, partKeys] : mOverridePartKeys)
        writer.PartKeys("lso%d", "lko%d", "leo%d_%d", index++, mapKey, partKeys);

    if (IsZero(*GetAltEyeColor())) writer.Remove("alteyecolor");
    else writer.KeyText("alteyecolor", *GetAltEyeColor());
    for (uint32_t i = 0; i < kPetBodyOptionCount; ++i) {
        const cRZString name = PropertyWriter::Numbered("petbodyoption%d", i);
        if (IsZero(mPetBodyOptions[i])) writer.Remove(name.ToChar());
        else writer.KeyText(name.ToChar(), mPetBodyOptions[i]);
    }

    const CoatLayerVector &layers = *GetCoatLayers();
    writer.Uint("coatlayers", static_cast<uint32_t>(layers.size()));
    for (uint32_t i = 0; i < layers.size(); ++i) {
        writer.String(PropertyWriter::Numbered("coattex%d", i).ToChar(), layers[i].mTexture.ToChar());
        writer.String(PropertyWriter::Numbered("coatmask%d", i).ToChar(), layers[i].mMask.ToChar());
        writer.Uint(PropertyWriter::Numbered("coatmaskamt%d", i).ToChar(), layers[i].mMaskAmount);
    }
    writer.Names("numpsd", "psd%d", *GetPsdNames());
    writer.Names("numpbd", "pbd%d", *GetPbdNames());
    writer.Names("numpacc", "pacc%d", *GetPaccNames());
    writer.Uint("coatflags", GetCoatFlags());
    writer.String("coatshapemod", mCoatShapeMod.mName.ToChar());
    writer.Float("coatshapemodamt", mCoatShapeMod.mAmount);
}

} // namespace nTSCASCore
