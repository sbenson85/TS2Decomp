// Looks for a pet in Create-a-Sim (cas/PetLooks.h).
#include "cas/PetLooks.h"

#include "cas/ModifierText.h"
#include "cas/OutfitHelpers.h" // AsKey16
#include "cas/cTSBinCatalog.h"
#include "cas/cTSSimFragment.h"
#include "cas/cTSSimOutfitDataBreeds.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZRandom.h"

#include <cstring>
#include <span>

namespace nTSCASCore {

namespace {

// The two versions of a part of a dog's look, by GUID. The game's tables have the parts that are the same for both, too.
struct DogPart {
    const char *mLarge;
    const char *mSmall;
};

constexpr DogPart kModifiers[] = { // 0xe8622c
    {"eb0b5da8-b7f5-41df-b32f-ee0b88160ef6", "84634ae7-1646-43c8-b988-abc9055bd2ee"},
    {"883814d0-ee7c-47de-9361-67e2c0ca4796", "d5159c21-a010-4d8f-9bc0-49b3f37f5b01"},
    {"23cb1c2d-527a-4e94-ad88-95048fe3702b", "9c743242-9a4b-48e0-8801-56d3ac6e1822"},
    {"93886a9f-082c-48ad-ae75-eea9a045fa5d", "ed2536e1-368f-4cfa-81b5-957eeabd2912"},
    {"b158f335-9aaa-4c46-aa77-9c5d47d5d662", "5019f5bc-e315-4b6a-9057-42b5cca4d655"},
    {"e5416d43-1e80-43a5-9fa3-0f52bc3c290a", "9c0bcc2a-f877-414c-86e7-1f442f453b7e"},
    {"a525ac4d-15dd-4ee5-b840-81ed77bebf0b", "d8a14332-4904-467b-b136-93d9fad3a896"},
    {"d275bfc7-d2ae-420d-9a54-20aa6d8ae4a8", "13c3b209-5cf1-4587-88b7-b1eec843a4bb"},
    {"2485c9fb-f925-406e-ab2f-684b931f35c8", "e997e5f1-0451-479c-8cd5-f7212506782b"},
    // ORIGINAL-BUG: a collar, among the modifiers (0xe863b8). Its second name is that of the tail's thickness in either
    // size, so a small dog's look loses that modifier in a large dog.
    {"dcbaa3ba-79a5-4867-bcd9-20567d3a9db5", "16738386-34dc-4569-bd9b-beb66390abd8"},
};
constexpr DogPart kCollars[] = { // 0xe863c4
    {"a7ac10e6-aba2-4f3a-bd53-69fc1741733a", "efc1c896-43d3-4d23-b17f-3d6f36fd2aea"},
    {"14117aa2-52ba-4f58-9c38-597b5faed85e", "33dec421-c164-48b6-8be4-450a30e77b0e"},
    {"d91fc039-0579-45c6-8eee-44bc91d861a0", "d411b562-3042-4513-8a8b-e9c70979eeae"},
    {"ad3ea3c4-62ca-404a-b88d-98c7f5f68331", "d09c4283-7867-41b7-b923-f63c26d4370d"},
    {"9a76e3ca-4d56-4868-8a39-d81ad30a7de2", "957c34a3-6de3-4a79-a008-d8ccca5b73db"},
    {"631731d0-2266-4beb-9f7d-c0cb53e8cd5b", "c25d8bb5-f407-4c70-89ac-37772177f2c4"},
    {"fe18329a-1329-4d6a-a739-2928fb06beb1", "e3444743-50c1-4150-9ce6-59cc30b3e252"},
    {"b8e02748-3e2a-4ea0-b8d5-74af29a17de5", "b695886a-a9f9-4ce2-9fbb-63d7f6950f78"},
    {"1451f1d8-9c06-4beb-9e64-31e83eff34a5", "06bd9a9b-b11e-40fd-8936-c2ba0e558ee7"},
    {"c1569bbd-b67a-4c39-9d7c-d64e438d4836", "5eaaddaf-eced-4c02-bb2e-345ec6584454"},
    {"b436082c-3c22-455b-8f33-134ffab144df", "d46de8d5-55ad-4ec2-a710-c90ae27c7b1a"},
    {"9514afcb-e6a1-44b0-a155-e23374718edc", "f8563ce8-ff82-4c59-af3e-6a00767d4aa9"},
    {"3c731d47-3414-4325-98f2-7038ad3938ba", "268d7ec9-f2b9-4803-874c-0c64e7a78a3c"},
    {"59ec01ed-4718-4415-b3fc-a9eee50a582e", "904e707d-a21b-4a27-9f79-6a0983227b5e"},
    {"318e541c-9976-4b14-b237-36f2c9ccdf86", "e9561abf-b629-4cba-a9f5-ce7e01eafb0f"},
    {"1b92ca5e-cc4e-47d0-bf31-d05f1259f25c", "eb504964-2e01-4273-9b1a-5ff674008f5f"},
    {"fae4b98a-bd34-444b-8394-4123de05eb63", "f25ebfbb-9561-4452-9c2c-e6e9ddd3321f"},
    {"d1f14fea-6acd-4de0-8055-4e1d72fa9458", "c4424112-0168-4321-bd33-ef1aa419d024"},
    {"223ecd0b-10a6-49b0-be37-783209134c86", "e5000728-d449-4167-9f85-1d5eba512658"},
    {"7d6a88ad-076d-4108-a6a8-dce95fc3a948", "3d58803d-f932-4c6f-a600-bb6128675589"},
    {"bf4ef9d3-80bc-49af-9474-97ba6b8c1e42", "7f530b03-eb2b-4d6e-895b-b30d89c9f882"},
    {"b4d27bc1-ec01-4134-9f56-079328cba983", "7645b8d2-671e-4da7-8191-d61b3290b5b7"},
    {"f5e92264-c357-45b8-bce2-51b72310fc16", "aef56b6d-0b31-4b60-b982-2e39a83ceaee"},
    {"f2d5c672-c468-4d64-b1eb-34561fd97ba4", "6c509865-c871-4c41-b7cf-418af89c2db4"},
    {"e77cbcef-a143-40bb-875f-25c03e669296", "e3d0ed90-ecda-4de0-ba7a-9a42fb61034e"},
    {"4bbec291-7c7f-48e5-afe1-b10e7a220101", "e021187c-d952-43ad-a739-b99f7f6a5604"},
    {"d3943019-f1d1-40d9-8c2b-01d3a8d71969", "9b319ae0-a33c-460c-8b20-8a01893a53cd"},
    {"e240f02e-a997-461d-9188-cf536542a28c", "230a4d5f-599c-4730-aa0b-cda3d653e761"},
    {"aabf12e2-5aca-4ef3-86cd-a3be5c3663e1", "6cfd1ae4-c99a-44ad-a654-83f199da28b5"},
    {"6211951c-44d5-445a-8c51-1fbf80b47fce", "cb9c0f7e-9572-4acf-8851-020347e457c1"},
    {"e9b77c26-211f-4dcb-9efb-98581c1b9d0d", "9804537e-b5d6-4e11-a20c-07c9be5ee6f5"},
};
constexpr DogPart kFurPieces[] = { // 0xe8653c
    {"34fd472a-6023-4451-84e6-bf75c5ece48c", "38069ec2-083f-4d46-a1c8-a63ded220c4e"},
    {"ad74f551-514d-41c3-966f-0fe49cfbf840", "c085f88a-630a-4419-857c-9d100f638453"},
    {"1591369a-dea8-40ce-a0c9-b04eb2c266f1", "05a706fb-b8b6-4ee2-9ddc-cddc15ee3846"},
    {"7e964832-6a1c-4053-a96c-734c96fd24db", "79734697-b097-4246-a60d-05857b71d11f"},
    {"0abddcc2-1a9a-4a50-88c6-0ef019ad5b16", "0dedcd15-e5e7-472f-8558-4db2d9400e5e"},
    {"fb4b2990-f6b7-491e-a805-6acfca4f9327", "28f8c232-ede6-4176-b453-81fcfd5191d2"},
    {"1135f33b-2c13-4395-acd7-ae11ddefbbdb", "c59331d2-a1c2-48e9-a380-30f33f0979a6"},
    {"762ff16d-5c03-4110-8e36-9097b3e83ea3", "1bbd8f77-c724-4fac-9161-06e2c54a0389"},
};

// The other size's version of a part, or null when there is one for both.
const char *ForOtherSize(std::span<const DogPart> parts, DogSize from, const char *name)
{
    for (const DogPart &part : parts) {
        if (std::strcmp(name, from == DogSize::kLarge ? part.mLarge : part.mSmall) == 0)
            return from == DogSize::kLarge ? part.mSmall : part.mLarge;
    }
    return nullptr;
}

void NamesForOtherDogSize(std::span<const DogPart> parts, DogSize from, const OutfitNameVector &names, OutfitNameVector *out)
{
    out->clear();
    for (const cRZString &name : names) {
        const char *const other = ForOtherSize(parts, from, name.ToChar());
        out->push_back(other ? cRZString(other) : name);
    }
}

} // namespace

void __cdecl ModifiersForOtherDogSize(DogSize from, const OutfitNameVector &names, OutfitNameVector *out)
{
    // The kinds that weigh a modifier, 2 merged and 4 on its own; a change of shape (1) or a group (3) has no versions
    // (0xb5c300).
    constexpr int32_t kVersionedKinds[] = {2, 4};

    out->clear();
    for (const cRZString &text : names) {
        cRZString name;
        int32_t kind = 0;
        float weight = 0.0f;
        const char *other = nullptr;
        if (ParseModifierText(&text, &name, &kind, &weight) && (kind == kVersionedKinds[0] || kind == kVersionedKinds[1]))
            other = ForOtherSize(kModifiers, from, name.ToChar());
        if (!other) {
            out->push_back(text);
            continue;
        }
        const cRZString otherName(other);
        cRZString otherText;
        FormatModifierText(&otherName, &kind, &weight, &otherText);
        out->push_back(otherText);
    }
}

void __cdecl CollarsForOtherDogSize(DogSize from, const OutfitNameVector &names, OutfitNameVector *out)
{
    NamesForOtherDogSize(kCollars, from, names, out);
}

void __cdecl FurPiecesForOtherDogSize(DogSize from, const OutfitNameVector &names, OutfitNameVector *out)
{
    NamesForOtherDogSize(kFurPieces, from, names, out);
}

bool __cdecl PickRandomBreed(uint32_t ages, uint32_t genders, uint32_t species, cITSSimOutfitData **out)
{
    static cRZRandom random = [] {
        cRZRandom seeded;
        seeded.Construct(ClockSeedAt(0xb5e2d9)); // clock(), as the original (seed control keys it by that site)
        return seeded;
    }();

    cRZAutoRefCount<cITSBinInfo> bin;
    if (!GetBreedBin(bin.AsOut())) return false;
    BinList fragments;
    cBreedFilter filter(ages, genders, species);
    CachedService<cITSBinCatalog, ts2_rva_10faf78, cTSBinCatalog::kServiceId, cTSBinCatalog::kIid>()
        ->GetBinFragments(bin.Get(), &fragments, &filter);
    if (fragments.empty()) return false;

    // The catalogue hands its fragments out as cIGZUnknown.
    auto *const picked = static_cast<cITSSimFragment *>(fragments[random.RandomUint32Uniform(fragments.size())].Get());
    void *breed = *out;
    const bool found = CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>()
                           ->GetResource(AsKey16(&picked->GetObjectKey()), cITSSimOutfitData::kInterfaceId, &breed, 0, 0);
    *out = static_cast<cITSSimOutfitData *>(breed);
    return found;
}

} // namespace nTSCASCore
