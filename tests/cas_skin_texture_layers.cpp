// Differential tests for the textures of a part's composite materials (src/cas/SkinTextureLayers.cpp, lane 261224s).
//
// The persist system, the skin catalog, the materials and the overlays are fakes that log what is asked of them, found through the
// original's cached services or, when those are empty, the framework. The original's functions call each other and the parser of
// GUID texts, ours call ours. The original writes three lists of counted strings and numbers, ours one of layers: they are compared as layers
// (tests/cas_part_textures.h), and both must have let go of everything but them.
#include "cas_part_textures.h"
#include "fuzz_helpers.h"
#include "hook/hooks.h"

#include <new>

using namespace partmesh;
using namespace partmesh::textures;

namespace {

constexpr const char *kGuids[] = {"4d7b1f8e-0d23-4f13-b5d3-343f2dc9f1ee", "00000002-0000-0000-0000-000000000000",
                                  "00000000-0000-0000-0000-000000000000", "815e9f4a", "not a GUID", ""};
constexpr uint32_t kSpecies[] = {1, 2, 4, 8, 0x10, 0};

BodyPartItem SomeGene(Rng &rng)
{
    BodyPartItem gene;
    gene.mFirst.mString = kGuids[rng() % std::size(kGuids)];
    gene.mSecond.mString = kGuids[rng() % std::size(kGuids)];
    gene.mValue = rng() % 256;
    return gene;
}
TextureWearer SomeWearer(Rng &rng)
{
    const uint32_t ages = rng() % 0x80, genders = rng() % 4;
    return {ages, genders, kSpecies[rng() % std::size(kSpecies)], SomeCoats(rng)};
}

void AddFlag(Dump &dump, uint32_t added)
{
    const difftest::NotCounted quiet;
    dump.Part("added") = {added};
}

// Runs both functions on the same layers; each says whether it added one. `count` is told what came of ours.
template <class Theirs, class Ours, class Count>
bool SameLayers(difftest::Context &ctx, World &world, const char *what, const TextureLayers &start, Theirs &&theirs, Ours &&ours, Count &&count)
{
    Dump dumps[2];
    RunTextures(world, dumps[0], [&] {
        Lists lists(start);
        const uint32_t added = theirs(lists) & 0xff;
        AddLayers(dumps[0], lists);
        AddFlag(dumps[0], added);
    });
    RunTextures(world, dumps[1], [&] {
        TextureLayers layers = start;
        const bool added = ours(layers);
        AddLayers(dumps[1], layers);
        AddFlag(dumps[1], added);
        count(added, layers);
    });
    return Same(ctx, what, dumps[0], dumps[1]);
}

} // namespace

DIFF_TEST(CASTextures_FindMaterialName, 0xb5d170)
{
    const auto original = ctx.Original<uint8_t(__cdecl *)(const Key *, cRZString *)>(0xb5d170);
    LoggedAllocator allocator(ctx);
    TextureWorld world;
    Rng rng(0xb5d170);
    int none = 0, elsewhere = 0, plain = 0, suffixed = 0;
    for (int run = 0; run < 6000; ++run) {
        world.Build(rng);
        const Key key = SomeKey(rng);
        const cRZString before(rng() % 2 ? "a name from before that is long" : "");
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            RunTextures(world, dumps[side], [&] {
                cRZString name(before);
                const bool found = side == 0 ? original(&key, &name) != 0 : FindMaterialName(key, name);
                const difftest::NotCounted quiet;
                dumps[side].Part("found") = {found};
                dumps[side].Part("name").assign(name.mString.begin(), name.mString.end());
                if (side == 0) return;
                none += !found;
                elsewhere += found && gQueries == 0 && std::count(gLog.begin(), gLog.end(), 0x05u) >= 2;
                (name.mString.ends_with("_txmt") ? suffixed : plain) += found;
            });
        }
        if (!Same(ctx, "FindMaterialName", dumps[0], dumps[1])) break;
    }
    if (none < 500 || elsewhere < 200 || plain < 300 || suffixed < 100)
        ctx.Fail("%d not found, %d in the other group, %d plain, %d with a suffix", none, elsewhere, plain, suffixed);
}

DIFF_TEST(CASTextures_PickOverlayByCoats, 0xb5d0f0)
{
    using Pick = cITSTextureOverlayEntry *(__cdecl *)(const SkinPtrVector *, uint32_t, uint32_t);
    const Pick functions[2] = {ctx.Original<Pick>(0xb5d0f0), &PickOverlayByCoats};
    LoggedAllocator allocator(ctx);
    TextureWorld world;
    Rng rng(0xb5d0f0);
    for (int run = 0; run < 6000; ++run) {
        BuildOverlays(rng());
        const uint32_t species = kSpecies[rng() % std::size(kSpecies)], coats = SomeCoats(rng);
        SkinPtrVector found;
        for (uint32_t i = rng() % 6; i > 0; --i) found.push_back(gOverlays[rng() % 8].get());
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            const void *overlay = nullptr;
            RunTextures(world, dumps[side], [&] { overlay = functions[side](&found, species, coats); });
            dumps[side].Part("overlay") = {overlay != nullptr ? static_cast<const Overlay *>(overlay)->id : 0};
        }
        if (!Same(ctx, "PickOverlayByCoats", dumps[0], dumps[1])) return;
    }
}

DIFF_TEST(CASTextures_AppendOverlayLayer, 0xb5d2c0)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(Overlay *, NameList *, NameList *, AmountList *, uint32_t)>(0xb5d2c0);
    LoggedAllocator allocator(ctx);
    TextureWorld world;
    Rng rng(0xb5d2c0);
    int none = 0, masked = 0, plain = 0;
    for (int run = 0; run < 10000; ++run) {
        world.Build(rng);
        Overlay *const overlay = rng() % 20 ? gOverlays[rng() % 8].get() : nullptr;
        const uint32_t withMask = rng() << 8 | (rng() % 4 != 0);
        const TextureLayers start = SomeLayers(rng);
        const bool same = SameLayers(
            ctx, world, "AppendOverlayLayer", start,
            [&](Lists &lists) { return original(overlay, &lists.names, &lists.masks, &lists.amounts, withMask); },
            [&](TextureLayers &layers) {
                return AppendOverlayLayer(static_cast<cITSTextureOverlayEntry *>(static_cast<void *>(overlay)), layers, (withMask & 1) != 0);
            },
            [&](bool added, const TextureLayers &layers) { ++(!added ? none : layers.back().mMask ? masked : plain); });
        if (!same) break;
    }
    if (none < 1000 || masked < 1000 || plain < 1000) ctx.Fail("%d without a layer, %d with a mask, %d without", none, masked, plain);
}

DIFF_TEST(CASTextures_AppendEyeLayer, 0xb5dd30)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(const Key *, uint32_t, uint32_t, uint32_t, uint32_t, NameList *, NameList *,
                                                           AmountList *)>(0xb5dd30);
    LoggedAllocator allocator(ctx);
    TextureWorld world;
    Rng rng(0xb5dd30);
    int none = 0, found = 0;
    for (int run = 0; run < 8000; ++run) {
        world.Build(rng);
        const Key family = SomeKey(rng);
        const TextureWearer wearer = SomeWearer(rng);
        const bool same = SameLayers(
            ctx, world, "AppendEyeLayer", SomeLayers(rng),
            [&](Lists &lists) {
                return original(&family, wearer.mAges, wearer.mGenders, wearer.mSpecies, 0, &lists.names, &lists.masks, &lists.amounts);
            },
            [&](TextureLayers &layers) { return AppendEyeLayer(family, wearer, layers); },
            [&](bool added, const TextureLayers &) { ++(added ? found : none); });
        if (!same) break;
    }
    if (none < 1000 || found < 1000) ctx.Fail("%d without a layer, %d with one", none, found);
}

DIFF_TEST(CASTextures_AppendGeneLayer, 0xb5d850)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(const BodyPartItem *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                                           NameList *, NameList *, AmountList *)>(0xb5d850);
    LoggedAllocator allocator(ctx);
    TextureWorld world;
    Rng rng(0xb5d850);
    int none = 0, masked = 0, plain = 0;
    for (int run = 0; run < 10000; ++run) {
        world.Build(rng);
        const BodyPartItem gene = SomeGene(rng);
        const uint32_t withMask = rng() << 8 | rng() % 2, parts = Pick(rng, {2, 8, 0x200, 0x3d40, uint32_t(rng())});
        const TextureWearer wearer = SomeWearer(rng);
        const bool same = SameLayers(
            ctx, world, "AppendGeneLayer", SomeLayers(rng),
            [&](Lists &lists) {
                return original(&gene, withMask, wearer.mAges, wearer.mGenders, wearer.mSpecies, parts, wearer.mCoats, &lists.names, &lists.masks,
                                &lists.amounts);
            },
            [&](TextureLayers &layers) { return AppendGeneLayer(gene, (withMask & 1) != 0, wearer, parts, layers); },
            [&](bool added, const TextureLayers &layers) { ++(!added ? none : layers.back().mMask ? masked : plain); });
        if (!same) break;
    }
    if (none < 1000 || masked < 500 || plain < 1000) ctx.Fail("%d without a layer, %d with a mask, %d without", none, masked, plain);
}

DIFF_TEST(CASTextures_AppendGeneLayers, 0xb5d6f0)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(const BodyPartItemVector *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                                           NameList *, NameList *, AmountList *)>(0xb5d6f0);
    LoggedAllocator allocator(ctx);
    TextureWorld world;
    Rng rng(0xb5d6f0);
    int byGroup[6] = {};
    for (int run = 0; run < 10000; ++run) {
        world.Build(rng);
        BodyPartItemVector genes(rng() % 4);
        for (BodyPartItem &gene : genes) gene = SomeGene(rng);
        const uint32_t categories = rng() % 3 ? 1u << rng() % 16 | 1u << rng() % 16 : rng(), group = rng() % 6;
        const TextureWearer wearer = SomeWearer(rng);
        const bool same = SameLayers(
            ctx, world, "AppendGeneLayers", SomeLayers(rng),
            [&](Lists &lists) {
                original(&genes, wearer.mSpecies, wearer.mAges, wearer.mGenders, categories, wearer.mCoats, group, &lists.names, &lists.masks,
                         &lists.amounts);
                return 0u;
            },
            [&](TextureLayers &layers) {
                AppendGeneLayers(genes, wearer, categories, group, layers);
                return false;
            },
            [&](bool, const TextureLayers &) { byGroup[group] += gQueries != 0; });
        if (!same) break;
    }
    if (byGroup[1] < 200 || byGroup[2] < 200 || byGroup[3] < 200)
        ctx.Fail("%d of the face, %d of the body, %d of the tail", byGroup[1], byGroup[2], byGroup[3]);
}

DIFF_TEST(CASTextures_CoatColorOfGenes, 0xb5cf50)
{
    const auto original =
        ctx.Original<uint32_t(__cdecl *)(const BodyPartItemVector *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)>(0xb5cf50);
    LoggedAllocator allocator(ctx);
    TextureWorld world;
    uint32_t withoutGenes = 0, withoutOverlay = 0, colored = 0;
    for (const uint32_t seed : fuzz::Seeds(6000)) {
        Rng rng(seed);
        world.Build(rng);
        BodyPartItemVector genes(rng() % 4);
        for (BodyPartItem &gene : genes) gene = SomeGene(rng);
        const uint32_t parts = Pick(rng, {2, 8, 0x200, 0x3d40, uint32_t(rng())});
        const TextureWearer wearer = SomeWearer(rng);
        Dump dumps[2];
        uint32_t color = 0;
        for (int side = 0; side < 2; ++side) {
            RunTextures(world, dumps[side], [&] {
                color = side == 0 ? original(&genes, wearer.mSpecies, wearer.mAges, wearer.mGenders, parts, wearer.mCoats)
                                  : CoatColorOfGenes(genes, wearer, parts);
            });
            dumps[side].Part("coat colour") = {color};
        }
        if (!Same(ctx, "CoatColorOfGenes, seed " + std::to_string(seed), dumps[0], dumps[1])) return;
        ++(genes.empty() ? withoutGenes : gFinds[0].empty() ? withoutOverlay : colored);
    }
    fuzz::RequireOccurred(ctx, "no genes", withoutGenes, 100);
    fuzz::RequireOccurred(ctx, "no overlay found", withoutOverlay, 100);
    fuzz::RequireOccurred(ctx, "an overlay's coat colour", colored, 1000);
}

DIFF_TEST(CASTextures_DefaultGeneGuid, 0xb5e990)
{
    using Get = SkinKey(__cdecl *)(uint32_t, uint32_t);
    const Get functions[2] = {ctx.Original<Get>(0xb5e990), &DefaultGeneGuid};
    for (uint32_t species = 0; species < 20; ++species) {
        for (uint32_t which : {0u, 1u, 2u, 3u, 0xffffffffu}) {
            ++ctx.cases;
            const SkinKey expected = functions[0](species, which), actual = functions[1](species, which);
            if (std::memcmp(&expected, &actual, sizeof expected) != 0) ctx.Fail("species %u, %u: %x, ours %x", species, which, expected.type, actual.type);
        }
    }
}

DIFF_TEST(CASTextures_ElderGene, 0xb5ea60)
{
    const auto original = ctx.Original<BodyPartItem *(__cdecl *)(void *, uint32_t)>(0xb5ea60);
    LoggedAllocator allocator(ctx);
    TextureWorld world;
    for (uint32_t species = 0; species < 20; ++species) {
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            alignas(BodyPartItem) uint8_t block[sizeof(BodyPartItem)];
            std::memset(block, 0xcd, sizeof block);
            auto *const gene = reinterpret_cast<BodyPartItem *>(block);
            RunTextures(world, dumps[side], [&] {
                if (side == 0) original(block, species);
                else new (block) BodyPartItem(ElderGene(species));
                const difftest::NotCounted quiet;
                dumps[side].Part("first").assign(gene->mFirst.mString.begin(), gene->mFirst.mString.end());
                dumps[side].Part("second").assign(gene->mSecond.mString.begin(), gene->mSecond.mString.end());
                dumps[side].Part("amount") = {gene->mValue};
            });
            gene->~BodyPartItem();
        }
        if (!Same(ctx, "ElderGene", dumps[0], dumps[1])) return;
    }
}
