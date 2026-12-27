// Differential test for nTSCASCore::cTSSimOutfitData::WriteToPropertySet (0xb95470; the world:
// tests/cas_sim_outfit_data_fixture.h).
//
// Both sides write to a property set of ours that logs each call: the name, the value's type and its content, or a removal.
// Every slot an outfit's own getter could answer is a recorder whose answer differs from the member behind it.
#include "cas_sim_outfit_data_fixture.h"
#include "logging_property_set.h"

namespace {

using namespace outfitfx;

class OutfitPropertySet : public propfx::LoggingPropertySet {
public:
    bool SetProperty(const GZServiceString *key, void *value) override
    {
        const difftest::NotCounted bookkeeping;
        return LoggingPropertySet::SetProperty(key, value);
    }
    bool RemoveProperty(const GZServiceString *key) override
    {
        Ev(0x4e30);
        LogText(key->c_str());
        return true;
    }
};

float gStretch;
float __fastcall GetStretch(Outfit *, void *)
{
    Ev(0x57e7);
    return gStretch;
}

nTSCASCore::OutfitNameVector RandomNames(Rng &rng)
{
    nTSCASCore::OutfitNameVector names(rng() % 4);
    for (cRZString &name : names) name.mString = RandomText(rng);
    return names;
}
nTSCASCore::CoatLayerVector RandomLayers(Rng &rng)
{
    nTSCASCore::CoatLayerVector layers(rng() % 4);
    for (auto &layer : layers) {
        layer.mTexture.mString = RandomText(rng);
        layer.mMask.mString = RandomText(rng);
        layer.mMaskAmount = rng();
    }
    return layers;
}
void RandomPartKeys(OutfitPartKeyMap &map, Rng &rng)
{
    for (uint32_t lists = rng() % 5; lists != 0; --lists)
        map[rng() % 4 ? OutfitPartMapKey(1u << rng() % 14, 1u << rng() % 13) : rng()] = RandomKeys(rng, 4);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_WriteToPropertySet, 0xb95470)
{
    using Fn = void(__thiscall *)(void *, void *, ResourceKeyVector *);
    Check<Fn>(ctx, "WriteToPropertySet", 0xb95470, Body(&Obj::WriteToPropertySet), 1500, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        RandomPartKeys(outfit->mPartKeys, rng);
        RandomPartKeys(outfit->mOverridePartKeys, rng);
        outfit->mCoatShapeMod.mName.mString = RandomText(rng);
        outfit->mCoatShapeMod.mAmount = float(rng() % 1000) / 7;
        outfit->mPsdNames = RandomNames(rng);
        outfit->mPbdNames = RandomNames(rng);
        outfit->mPaccNames = RandomNames(rng);
        outfit->mCoatLayers = RandomLayers(rng);

        // What the slots answer.
        Key keys[7];
        for (Key &key : keys) key = rng() % 3 ? Key{rng(), rng(), rng(), rng()} : RandomKey(rng);
        const auto layers = RandomLayers(rng);
        const nTSCASCore::OutfitNameVector names[3] = {RandomNames(rng), RandomNames(rng), RandomNames(rng)};
        nTSCASCore::CoatShapeMod shapeMod;
        shapeMod.mName.mString = "slot 38";
        const uint32_t species = rng() % 3 == 0 ? 1 : std::array<uint32_t, 4>{0, 2, 4, 8}[rng() % 4];

        outfit.Record(16, "", rng());
        outfit.Record(17, "", &keys[0]);
        for (unsigned slot : {21, 22, 23, 25, 33, 40, 41}) outfit.Record(slot, "", rng());
        outfit.Record(24, "", species);
        gStretch = float(rng() % 1000) / 9;
        outfit.vtable[27] = reinterpret_cast<const void *>(&GetStretch);
        for (unsigned i = 0; i < 4; ++i) outfit.Record(28 + i, "", &keys[1 + i]);
        outfit.Record(32, "d", &keys[5]);
        outfit.Record(34, "", &layers);
        for (unsigned i = 0; i < 3; ++i) outfit.Record(35 + i, "", &names[i]);
        outfit.Record(38, "", &shapeMod);
        outfit.Record(39, "", &keys[6]);

        OutfitPropertySet props;
        ResourceKeyVector saved = RandomKeys(rng, 5);
        call(outfit, static_cast<cIGZPropertySetString *>(&props), &saved);
        LogKeys(saved);
        outfit.Capture();
    });
}
