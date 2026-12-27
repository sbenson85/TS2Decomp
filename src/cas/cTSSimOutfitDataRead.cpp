// nTSCASCore::cTSSimOutfitData::ReadFromPropertySet (0xba0580): the outfit from its stored form, in either of the two
// numberings of the lists of part keys (cTSSimOutfitDataWrite.cpp has a human's and a pet's) and the older one, in which the
// set names the keys itself.
#include "cas/cTSSimOutfitData.h"

#include "gz/cGZAny.h"
#include "misc/HexParse.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff

#include <cstdlib>
#include <optional>
#include <utility>

namespace nTSCASCore {

namespace {

constexpr uint32_t kOldAnyParts = 0xff; // GetValidParts when there were eight of them
constexpr uint32_t kOpaque = 0xff; // a coat layer's mask amount

// What a dog's ears and tails and a cat's tails were called before they were body options (kPartEarsDown and so on in
// "allowedparts"), by family.
constexpr char kDogEarsUp[] = "34d61dc3-9ba3-4671-855b-9d785bd71e0f";
constexpr char kDogEarsDown[] = "ce9532cb-10a8-4cce-8124-a441321e0605";
constexpr char kDogTailLong[] = "6570bf5e-fae0-439c-9b63-955d8c8d70f1";
constexpr char kDogTailShort[] = "d3677473-e143-4708-86fb-b0e47dccf245";
constexpr char kDogBrushTailLong[] = "4d54e0b0-2520-4391-adf2-5c0c8de032e0";
constexpr char kDogBrushTailShort[] = "7106e3cb-c785-43c4-83e5-0a23cad088f6";
constexpr char kCatTailLong[] = "803fdd54-cddb-4246-9b07-93e0f43174fa";
constexpr char kCatTailShort[] = "f5d6518b-f0cc-4cf0-b184-2c15460e4fe0";

cGZPersistResourceKey ParseGuid(const char *text)
{
    cGZPersistResourceKey guid;
    hexparse::ParseGuidText(&guid, text);
    return guid;
}

// "type:group:instance", in hexadecimal.
cGZPersistResourceKey ParseKey(const char *text)
{
    cRZString instance(text), type, group;
    rzini::SplitOff(instance, ":", type);
    rzini::SplitOff(instance, ":", group);
    return {hexparse::ParseHex32(type.ToChar()), hexparse::ParseHex32(group.ToChar()),
            hexparse::ParseHex32(instance.ToChar()), 0};
}

const char *DogTail(uint32_t parts)
{
    if (parts & kPartTailShort) return kDogTailShort;
    if (parts & kPartBrushTailLong) return kDogBrushTailLong;
    if (parts & kPartBrushTailShort) return kDogBrushTailShort;
    return kDogTailLong;
}

} // namespace

// Finds the properties of an outfit by name. `keys`: the list saved beside the set, which the properties of keys index;
// null for a set that names its keys.
class cTSSimOutfitData::PropertyReader {
public:
    PropertyReader(cIGZPropertySetString *props, const ResourceKeyVector *keys) : mProps(props), mKeys(keys) {}

    std::optional<uint32_t> Uint(const char *name)
    {
        if (!Find(name, mUint)) return std::nullopt;
        return mUint.mValue;
    }
    std::optional<float> Float(const char *name)
    {
        gz::AnyFloat32 value(0.0f);
        if (!Find(name, value)) return std::nullopt;
        return value.mValue;
    }
    // The text (valid until the next one is read), or null.
    const char *Text(const char *name) { return Find(name, mText) ? mText.mString->ToChar() : nullptr; }
    // A skin tone, colour, creator...: a key written as text.
    std::optional<cGZPersistResourceKey> KeyText(const char *name)
    {
        const char *const text = Text(name);
        if (!text) return std::nullopt;
        return ParseGuid(text);
    }

    // The names of one entry of a numbered list: "<format of the index>".
    template <class... Index> static cRZString Numbered(const char *format, Index... index)
    {
        cRZString name;
        name.Sprintf(format, index...);
        return name;
    }

    void NameKeysInSet() { mKeys = nullptr; }
    const cGZPersistResourceKey *StoredKey(uint32_t index) const
    {
        return mKeys && index < mKeys->size() ? &(*mKeys)[index] : nullptr;
    }

    // One list of part keys, each a key's index or the key itself, and the number it goes by. An entry the set does not have
    // is what was read last, as in the original.
    std::pair<uint32_t, ResourceKeyVector> PartKeys(const char *countFormat, const char *mapKeyFormat, const char *keyFormat,
                                                    uint32_t index)
    {
        const uint32_t count = ListNumber(Numbered(countFormat, index));
        const uint32_t mapKey = ListNumber(Numbered(mapKeyFormat, index));
        ResourceKeyVector partKeys;
        for (uint32_t i = 0; i < count; ++i) partKeys.push_back(ListKey(Numbered(keyFormat, index, i)));
        return {mapKey, std::move(partKeys)};
    }

    // As many names as `countName` says, or up to the first one missing.
    OutfitNameVector Names(const char *countName, const char *nameFormat)
    {
        OutfitNameVector names;
        const int32_t count = static_cast<int32_t>(Uint(countName).value_or(0));
        for (int32_t i = 0; i < count; ++i) {
            const char *const name = Text(Numbered(nameFormat, i).ToChar());
            if (!name) break;
            names.emplace_back(name);
        }
        return names;
    }

private:
    bool Find(const char *name, cIGZAny &value)
    {
        const GZServiceString key(name);
        return mProps->GetPropertyValue(&key, &value);
    }
    uint32_t ListNumber(const cRZString &name)
    {
        Find(name.ToChar(), mText);
        return static_cast<uint32_t>(std::atoi(mText.mString->ToChar()));
    }
    cGZPersistResourceKey ListKey(const cRZString &name)
    {
        if (mKeys) {
            Find(name.ToChar(), mUint);
            return mKeys->at(mUint.mValue);
        }
        Find(name.ToChar(), mText);
        return ParseKey(mText.mString->ToChar());
    }

    cIGZPropertySetString *mProps;
    const ResourceKeyVector *mKeys;
    gz::AnyUint32 mUint{0};
    gz::AnyString mText;
};

void cTSSimOutfitData::ReadFromPropertySet(cIGZPropertySetString *props, const ResourceKeyVector *keys, cIGZPersistDBSegment *)
{
    PropertyReader reader(props, keys);

    if (const auto product = reader.Uint("product")) SetProduct(static_cast<uint16_t>(*product));
    if (const auto ages = reader.Uint("age")) SetAges(*ages);
    if (const auto genders = reader.Uint("gender")) SetGenders(*genders);
    if (const auto species = reader.Uint("species")) SetSpecies(*species);
    if (const auto stretch = reader.Float("stretch")) SetStretch(*stretch);
    if (const auto fitness = reader.Uint("fitness")) SetFitness(*fitness);
    if (const auto parts = reader.Uint("validparts")) SetValidParts(*parts == kOldAnyParts ? kAllAspects : *parts);
    if (const auto tone = reader.KeyText("skincolor")) SetSkinTone(*tone);
    if (const auto tone = reader.KeyText("haircolor")) SetHairTone(*tone);
    if (const auto color = reader.KeyText("eyecolor")) SetEyeColor(*color);

    if (const auto type = reader.Uint("skeltype")) {
        reader.NameKeysInSet();
        cGZPersistResourceKey key = *GetSkeletonKey();
        key.type = *type;
        SetSkeletonKey(key);
    }
    if (const auto group = reader.Uint("skelgroup")) {
        cGZPersistResourceKey key = *GetSkeletonKey();
        key.group = *group;
        SetSkeletonKey(key);
    }
    if (const auto instance = reader.Uint("skelinst")) {
        cGZPersistResourceKey key = *GetSkeletonKey();
        key.instance = *instance;
        SetSkeletonKey(key);
    }
    if (const auto index = reader.Uint("skeletonkeyidx")) {
        if (const cGZPersistResourceKey *const key = reader.StoredKey(*index)) SetSkeletonKey(*key);
    }
    if (const auto category = reader.Uint("activecat")) SetActiveCategory(*category);

    if (const auto count = reader.Uint("listcntStd")) {
        for (uint32_t i = 0; i < *count; ++i) {
            auto [mapKey, partKeys] = reader.PartKeys("lss%u", "lks%u", "les%u_%u", i);
            mPartKeys[mapKey] = std::move(partKeys);
        }
        const uint32_t overrideCount = reader.Uint("listcntOverride").value_or(0);
        for (uint32_t i = 0; i < overrideCount; ++i) {
            auto [mapKey, partKeys] = reader.PartKeys("lso%u", "lko%u", "leo%u_%u", i);
            mOverridePartKeys[mapKey] = std::move(partKeys);
        }
    } else {
        // A human's parts are the low byte of a list's number, or the byte above it for an override.
        const uint32_t listCount = reader.Uint("listcnt").value_or(0);
        for (uint32_t i = 0; i < listCount; ++i) {
            auto [number, partKeys] = reader.PartKeys("ls%u", "lk%u", "le%u_%u", i);
            const uint32_t category = number >> 16;
            const uint32_t overridden = number >> 8 & 0xff;
            if (number & 0xff) mPartKeys[OutfitPartMapKey(number, category)] = std::move(partKeys);
            else if (overridden) mOverridePartKeys[OutfitPartMapKey(overridden, category)] = std::move(partKeys);
        }
    }

    if (const auto creator = reader.KeyText("creatorid")) SetCreator(*creator);

    if (GetSpecies() == kSpeciesHuman) return;
    if (const auto color = reader.KeyText("alteyecolor")) SetAltEyeColor(*color);
    ReadPetBodyOptions(reader);
    ReadCoat(reader);
}

void cTSSimOutfitData::ReadPetBodyOptions(PropertyReader &reader)
{
    bool hasOptions = false;
    for (uint32_t i = 0; i < kPetBodyOptionCount; ++i) {
        const auto option = reader.KeyText(PropertyReader::Numbered("petbodyoption%d", i).ToChar());
        if (!option) continue;
        SetPetBodyOption(i, *option);
        hasOptions = true;
    }
    if (hasOptions) return;

    const auto parts = reader.Uint("allowedparts");
    if (!parts) return;
    if (GetSpecies() & (kSpeciesLargeDog | kSpeciesSmallDog)) {
        SetPetBodyOption(kPetEars, ParseGuid(*parts & kPartEarsDown ? kDogEarsDown : kDogEarsUp));
        SetPetBodyOption(kPetTail, ParseGuid(DogTail(*parts)));
    } else if (GetSpecies() & kSpeciesCat) {
        SetPetBodyOption(kPetTail, ParseGuid(*parts & kPartTailShort ? kCatTailShort : kCatTailLong));
    }
}

void cTSSimOutfitData::ReadCoat(PropertyReader &reader)
{
    mCoatLayers.clear();
    const int32_t layerCount = static_cast<int32_t>(reader.Uint("coatlayers").value_or(0));
    for (int32_t i = 0; i < layerCount; ++i) {
        const char *const texture = reader.Text(PropertyReader::Numbered("coattex%d", i).ToChar());
        if (!texture) break;
        CoatLayer layer{cRZString(texture)};
        const char *const mask = reader.Text(PropertyReader::Numbered("coatmask%d", i).ToChar());
        if (!mask) break;
        layer.mMask = mask;
        layer.mMaskAmount = reader.Uint(PropertyReader::Numbered("coatmaskamt%d", i).ToChar()).value_or(kOpaque);
        mCoatLayers.push_back(layer);
    }
    mPsdNames = reader.Names("numpsd", "psd%d");
    mPbdNames = reader.Names("numpbd", "pbd%d");
    mPaccNames = reader.Names("numpacc", "pacc%d");
    if (const auto flags = reader.Uint("coatflags")) SetCoatFlags(*flags);

    CoatShapeMod mod;
    if (const char *const name = reader.Text("coatshapemod")) {
        mod.mName = name;
        mod.mAmount = reader.Float("coatshapemodamt").value_or(0.0f);
    }
    SetCoatShapeMod(mod);
}

} // namespace nTSCASCore
