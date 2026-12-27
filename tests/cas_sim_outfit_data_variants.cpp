// Differential test for nTSCASCore::cTSSimOutfitData slot 113, GetPartVariant 0xb99960 (the world:
// tests/cas_sim_outfit_data_fixture.h).
//
// The services, the skins and models of the Sim's face, its material and the catalog's overlays are fakes; the outfit's tones,
// eye colour, key and "pacc" names are its real members, answered by the game's own bodies on both sides. The answers it
// remembers (mVariantCache) are compared with every other member.
//
// Narrowed:
// - The material manager always has the material of the name it was given: the original uses it unchecked (0xb99f6f-0xb99f7a).
//   (cMaterialManager::FindOrLoad 0xacb7b0 makes one of that name when there is none.)
// - How often the objects are counted up and down while held is not compared, only what is left at the end.
// - The result is compared by ax, the part of eax the original sets (every exit loads ax from the map's 16-bit value).
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"

#include "cas/OutfitHelpers.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "misc/HexParse.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"

namespace {

using namespace outfitfx;
using namespace nGZSceneGraph;
using nTSCASCore::SkinPtrVector;
using Fake = svcfx::Obj;

constexpr uint32_t kPersistCell = 0x10faf6c, kCatalogCell = 0x10faf74, kMaterialManagerCell = 0x10f8fcc;

constexpr unsigned kPersist = 1, kCatalog = 2, kMaterials = 3, kManager = 4, kSegment = 5, kMaterial = 6;
constexpr unsigned kSkin = 7, kEntry = 8, kModel = 9, kShapes = 10, kShapeCount = 3, kOverlays = 13, kOverlayCount = 6;

constexpr const char *kIds[] = {
    "00000001-0000-0000-0000-000000000000", "00000002-0000-0000-0000-000000000000", "00000003-0000-0000-0000-000000000000",
    "00000004-0000-0000-0000-000000000000", "00000005-0000-0000-0000-000000000000", "00000006-0000-0000-0000-000000000000",
    "00000007-0000-0000-0000-000000000000", "6baf064a-85ad-4e37-8d81-a987e9f8da46", "b6ee1dbc-5bb3-4146-8315-02bd64eda707",
    "51c4a750-c9f4-4cfe-801c-898efc360cb7", "32dee745-b6ce-419f-9e86-ae93802d2682", "e43f3360-3a08-4755-8b83-a0d37a6c424b",
    "2d6839c5-0b7c-48a1-9c55-4bd9cc873b0f", "0758508c-7111-40f9-b33b-706464626ac9", "12d4f3e1-fdbe-4fe7-ace3-46dd9ff52b51",
};
Key KnownId(Rng &rng, uint32_t first, uint32_t count)
{
    Key id{};
    const uint32_t wanted = rng() % 5 ? first + rng() % count : rng() % uint32_t(std::size(kIds));
    hexparse::ParseGuidText(&id, kIds[wanted]);
    if (rng() % 6 == 0) (&id.type)[rng() % 4] ^= 1;
    return id;
}

ShapeNode *gNode; // the model's shape node, or null
cIGZUnknown *__cdecl StandShapeRef(cICompositionTreeNode *node)
{
    Ev(0x5a9e);
    Ev(svcfx::Norm(Word(node)));
    return gNode && !OneIn(6) ? gNode->Get() : nullptr;
}

// FindOverlayProps (slot 20) takes eight words, more than the fakes' generic slots.
void __fastcall FindOverlayProps(Fake *, void *, SkinPtrVector *out, uint32_t ages, uint32_t genders, uint32_t species,
                                 const Key *skinTone, const Key *hairTone, const Key *family, uint32_t category)
{
    Ev(0xf1dd);
    for (uint32_t word : {uint32_t(out->size()), ages & 0xff, genders & 0xff, species & 0xff, category & 0xffff}) Ev(word);
    for (const Key *key : {skinTone, hairTone, family}) LogKey(key);
    for (uint32_t n = gRng() % 4; n != 0; --n) out->push_back(&F(kOverlays + gRng() % kOverlayCount));
}

const char *gCount;      // the text of "cafNumOverlays"
std::string gValues[4];  // of "cafOverlay0" and on; the last: none
uint32_t PropertyOfMaterial(Fake *, uint32_t *args)
{
    const auto *const name = Pointer<const char>(args[0]);
    LogText(name);
    if (std::strcmp(name, "cafNumOverlays") == 0) return Word(gCount);
    for (uint32_t i = 0; i < 3; ++i)
        if (name == "cafOverlay" + std::to_string(i) && !gValues[i].empty()) return Word(gValues[i].c_str());
    return 0;
}

} // namespace

DIFF_TEST(cTSSimOutfitData_GetPartVariant, 0xb99960)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    globals.Set(kCatalogCell, &F(kCatalog));
    globals.Set(kMaterialManagerCell, &F(kMaterials));
    shape::StandIn findShapeRef{0xaeba70, &ShapeRefOfNodeOrSubtree, &StandShapeRef};
    using Fn = uint16_t(__thiscall *)(void *, uint32_t, uint32_t);
    Check<Fn>(ctx, "GetPartVariant", 0xb99960, Body(&Obj::GetPartVariant), 12000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        F(kPersist).Set(3, "", &F(kManager));
        static uint32_t missing; // one resource in so many is missing
        missing = rng() % 2 ? 5 : 1000;
        F(kPersist).Set(5, "xdxdd", 0, [](Fake *, uint32_t *args) -> uint32_t {
            LogKey(Pointer<const Key>(args[0]));
            Ev(*Pointer<uint32_t>(args[2]));
            if (OneIn(missing)) return Al(false);
            return GiveFake(args[2], args[1] == nTSCASCore::cITSSkinEntry::kInterfaceId ? kSkin : kModel), Al(true);
        });
        F(kManager).Set(34, "xx", 0, [](Fake *, uint32_t *args) -> uint32_t {
            LogKey(Pointer<const Key>(args[0]));
            Ev(*Pointer<uint32_t>(args[1]));
            return OneIn(12) ? Al(false) : (GiveFake(args[1], kSegment), Al(true));
        });
        F(kSkin).Set(10, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { return *Pointer<Key>(args[0]) = RandomKey(gRng), args[0]; });
        F(kSkin).Set(3, "", &F(kEntry));
        F(kEntry).Set(25, "", rng());

        ShapeNode node;
        node.Fill(kShapes, rng() % (kShapeCount + 1));
        gNode = &node;
        for (unsigned i = 0; i < kShapeCount; ++i) {
            F(kShapes + i).Set(53, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
                static const char *const kNames[] = {"face-material", "another", "a third one", "", nullptr};
                LogText(Pointer<const char>(args[0]));
                return Word(kNames[gRng() % (OneIn(3) ? 5 : 3)]);
            });
            F(kShapes + i).Set(0, "dx", 0, [](Fake *self, uint32_t *args) -> uint32_t { return GiveFake(args[1], self->id - 200); });
        }

        F(kMaterials).Set(19, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { return LogText(Pointer<const char>(args[0])), 0x77; });
        F(kMaterials).Set(33, "xd", 0, [](Fake *, uint32_t *args) -> uint32_t {
            *Pointer<MaterialInfo>(args[0]) = {"a name", &F(kMaterial), nullptr, int32_t(gRng()), gRng()};
            return args[0];
        });
        F(kMaterial).Set(24, "x", 0, &PropertyOfMaterial);
        static const char *const kCounts[] = {"0", "1", "2", "3", "3", "4", "", "two", "-1", nullptr};
        gCount = kCounts[rng() % 10];
        for (std::string &value : gValues) {
            value = kIds[rng() % std::size(kIds)];
            static const char *const kEnds[] = {",0", ",one,two", "", ","};
            value += kEnds[rng() % 4];
            if (rng() % 8 == 0) value.clear();
        }

        // An overlay entry shows one interface or the other, or neither; the slots are each interface's own.
        F(kCatalog).table[20] = reinterpret_cast<void *>(&FindOverlayProps);
        const uint32_t category = rng() % 5 ? 1u << rng() % 13 : rng();
        for (unsigned i = 0; i < kOverlayCount; ++i) {
            Fake &overlay = F(kOverlays + i);
            overlay.value[0] = std::array<uint32_t, 4>{nTSCASCore::cITSTextureOverlayEntry::kInterfaceId,
                                                       nTSCASCore::cITSTextureOverlayEntry::kInterfaceId,
                                                       nTSCASCore::cITSMeshOverlayEntry::kInterfaceId, 0}[rng() % 4];
            overlay.Set(0, "dx", 0, [](Fake *self, uint32_t *args) -> uint32_t {
                Ev(*Pointer<uint32_t>(args[1]));
                return args[0] == self->value[0] ? (GiveFake(args[1], self->id - 200), Al(true)) : Al(false);
            });
            overlay.Set(4, "", rng() % 10);
            const uint32_t bin = rng() % 4 ? 15 + rng() % 2 : rng();
            const uint32_t worn = rng() % 3 ? (rng() << 16 | category) : rng() % 2 ? rng() << 16 : rng();
            const bool texture = overlay.value[0] == nTSCASCore::cITSTextureOverlayEntry::kInterfaceId;
            overlay.Set(texture ? 7 : 6, "", bin);
            overlay.Set(texture ? 13 : 10, "", worn);
        }

        Outfit outfit(1, rng);
        const uint32_t kind = rng() % 16 ? rng() % 12 : rng() % 2 ? rng() % 16 : rng();
        outfit->mHairTone = KnownId(rng, 0, 7);
        outfit->mSkinTone = KnownId(rng, rng() % 2 ? 0 : 5, 4);
        outfit->mEyeColor = KnownId(rng, 9, 6);
        if (rng() % 2) outfit->mPaccNames.emplace_back("a");
        outfit.Record(24, "", rng() % 6 ? 1 : 1u << rng() % 4);
        static ResourceKeyVector keys[2];
        for (ResourceKeyVector &list : keys) list = RandomKeys(rng, 3);
        for (unsigned slot : {42u, 43u}) {
            outfit.Record(slot, "dd", 0, [](Outfit &, const uint32_t *) -> uint32_t {
                return OneIn(6) ? 0 : Word(&keys[gRng() % 2]);
            });
        }
        for (uint32_t n = rng() % 4; n != 0; --n)
            outfit->mVariantCache[(rng() % 2 ? category : 1u << rng() % 13) << 16 | rng() % 12] = uint16_t(rng());
        if (rng() % 2) outfit->mVariantCache.erase(category << 16 | kind);

        Ev(call(outfit, category, kind));
        Ev(call(outfit, category, kind == 11 ? 4 : 11)); // another question: often answered already
        LogRefs();
        Ev(node.refs);
        outfit.Capture();
        for (ResourceKeyVector &list : keys) ResourceKeyVector().swap(list);
    });
}
