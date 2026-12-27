// Differential tests for what the sim editors' panels tell testers about an outfit (src/ui/cTSUICASComponent.h):
// DescribeOutfit (0x74cb15) and DescribeOutfitParts (0x74cb2f). The rest of the panel is tests/ui_ts_uicas_component.cpp's.
//
// The two are also the tests of the functions only 0x74cb2f reaches, which are part of ours: the names of a fitness 0x74ecb2,
// of an age 0x74e9f1, of a gender 0x74ed6f, of a part 0x74e92e, of the valid parts 0x74f0d3 and 0x74ca6f, and the
// resources of a part 0x74eb68, 0x74f190, 0x74f44c.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked.
//   - 0x74f44c asks for the material manager (0x20de7c, a cached getter) and does nothing with it; ours does not ask.
//   - A category bit without a name (0x2000 and up) hands a null text to the string (0x74ca54); not run.
#include "ui_ts_uicas_component_panel_fx.h"

#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinMaterialOverride.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cSGResource.h"

using namespace uipanelfx;

namespace {

constexpr uint32_t kSharedGroup = 0x1c0532fa;

// A resource of the skin catalog, and with an entry face what an entry of it holds.
struct Resource : Obj {
    Key key;
    int32_t priority = -3;
    Obj entry;
    Key meshKey{};
    std::vector<Obj *> materials;
    Resource(const std::string &label, const Key &itsKey, bool isEntry) : Obj(label), key(itsKey), entry(label + ".entry")
    {
        faces[nTSCASCore::cITSSkinEntryBase::kInterfaceId] = this;
        if (isEntry) faces[nTSCASCore::cITSSkinEntry::kInterfaceId] = &entry;
        On<3, 1>([this](const uint32_t *a) { return PutKey(a[0], key); });
        On<26, 0>([this](const uint32_t *) { return 0xabcd0000u | (static_cast<uint32_t>(priority) & 0xffff); }); // ax
        entry.On<3, 0>([this](const uint32_t *) { return U(this); });
        entry.On<10, 1>([this](const uint32_t *a) { return PutKey(a[0], meshKey); });
        entry.On<12, 1>([this](const uint32_t *a) {
            for (Obj *material : materials)
                reinterpret_cast<nTSCASCore::MaterialOverrideList *>(a[0])->push_back(
                    material->As<nTSCASCore::cITSSkinMaterialOverride>());
            return 0u;
        });
    }
    static uint32_t PutKey(uint32_t out, const Key &key)
    {
        std::memcpy(reinterpret_cast<void *>(out), &key, sizeof key);
        return out;
    }
};
struct Named : Obj { // a mesh or a material
    std::string text;
    Named(const std::string &label, uint32_t iid, const char *itsText) : Obj(label), text(itsText ? itsText : "")
    {
        faces[iid] = this;
        const bool hasName = itsText != nullptr;
        const auto name = [this, hasName](const uint32_t *) { return hasName ? U(text.c_str()) : 0u; };
        On<17, 0>(name);
        On<19, 0>(name);
    }
};
struct Override : Obj {
    Key key;
    explicit Override(const Key &itsKey) : Obj("override"), key(itsKey)
    {
        On<5, 1>([this](const uint32_t *a) { return Resource::PutKey(a[0], key); });
    }
};

// Resources by their instance, one of them only in the group shared by all.
struct Wardrobe {
    Resource plain{"plain", MakeKey(1, 2, 0x10, 4), false}, noMesh{"noMesh", MakeKey(1, 2, 0x11, 4), true},
        bare{"bare", MakeKey(1, 2, 0x12, 4), true}, dressed{"dressed", MakeKey(1, 2, 0x13, 4), true},
        shortMesh{"shortMesh", MakeKey(1, 2, 0x14, 4), true}, upperMesh{"upperMesh", MakeKey(1, 2, 0x15, 4), true},
        onlySuffix{"onlySuffix", MakeKey(1, 2, 0x16, 4), true};
    Named mesh{"mesh", nGZSceneGraph::cISGResource::kIid, "body_cres_cres"}, tiny{"tiny", nGZSceneGraph::cISGResource::kIid, "res"},
        upper{"upper", nGZSceneGraph::cISGResource::kIid, "BODY_CRES"}, suffix{"suffix", nGZSceneGraph::cISGResource::kIid, "_cres"};
    Named material{"material", nGZSceneGraph::cIMaterialDefinition::kIid, "skin_txmt"},
        shared{"shared", nGZSceneGraph::cIMaterialDefinition::kIid, "shared_txmt"},
        nameless{"nameless", nGZSceneGraph::cIMaterialDefinition::kIid, nullptr},
        otherKind{"otherKind", 0x4242, "never shown"};
    Override first{MakeKey(9, 5, 0x30, 0)}, second{MakeKey(9, 5, 0x31, 0)}, third{MakeKey(9, 5, 0x32, 0)},
        missing{MakeKey(9, 5, 0x33, 0)}, missingShared{MakeKey(9, kSharedGroup, 0x33, 0)}, wrong{MakeKey(9, 5, 0x34, 0)};

    Wardrobe()
    {
        noMesh.meshKey = MakeKey(8, 5, 0x99, 0);
        bare.meshKey = dressed.meshKey = MakeKey(8, 5, 0x20, 0);
        shortMesh.meshKey = MakeKey(8, 5, 0x21, 0);
        upperMesh.meshKey = MakeKey(8, 5, 0x22, 0);
        onlySuffix.meshKey = MakeKey(8, 5, 0x23, 0);
        dressed.priority = 7;
        dressed.materials = {&first, &second, &third, &missing, &missingShared, &wrong, &first};
        shortMesh.materials = {&missing};
    }
    Obj *Find(const Key &key)
    {
        for (Resource *resource : {&plain, &noMesh, &bare, &dressed, &shortMesh, &upperMesh, &onlySuffix})
            if (SameKeys(resource->key, key)) return resource;
        switch (key.instance) {
        case 0x20: return &mesh;
        case 0x21: return &tiny;
        case 0x22: return &upper;
        case 0x23: return &suffix;
        case 0x30: return &material;
        case 0x31: return key.group == kSharedGroup ? &shared : nullptr;
        case 0x32: return &nameless;
        case 0x34: return &otherKind;
        default: return nullptr;
        }
    }
    static bool SameKeys(const Key &a, const Key &b) { return std::memcmp(&a, &b, sizeof a) == 0; }
    void LogReferences() const
    {
        for (const Obj *object : std::initializer_list<const Obj *>{
                 &plain, &noMesh, &noMesh.entry, &bare, &bare.entry, &dressed, &dressed.entry, &shortMesh, &shortMesh.entry,
                 &upperMesh, &upperMesh.entry, &onlySuffix, &onlySuffix.entry, &mesh, &tiny, &upper, &suffix, &material, &shared,
                 &nameless, &otherKind, &first, &second, &third, &missing, &missingShared, &wrong})
            if (object->refs != 0) Log(object->name + " has " + N(object->refs) + " references");
    }
};

// Calls the function at `rva` of the subject's route.
template <class... A> void RunFree(difftest::Context &ctx, PanelSubject &panel, uint32_t rva, A... a)
{
    using Fn = void(__cdecl *)(A...);
    if (panel.route == Route::kOriginal)
        ctx.Original<Fn>(rva)(a...);
    else
        reinterpret_cast<Fn>(hookedtable::HookAt(rva)->replacement)(a...);
}
void DescribeParts(difftest::Context &ctx, PanelSubject &panel, Outfit *outfit, uint32_t parts, uint32_t categories)
{
    cRZString text("before:");
    RunFree(ctx, panel, 0x74cb2f, outfit, parts, categories, &text);
    Log("parts " + X(parts) + " in " + X(categories) + ": " + text.ToChar());
}

} // namespace

DIFF_TEST(cTSUICASComponent_DescribeOutfit, 0x74cb15)
{
    Compare<Component>(ctx, "describe outfit", "Brush Spitz Tail", [&ctx](PanelSubject &panel, PanelWorld &world) {
        auto outfit = Quiet<Outfit>();
        auto wardrobe = Quiet<Wardrobe>();
        auto keys = Quiet<nTSCASCore::ResourceKeyVector>();
        {
            difftest::NotCounted quiet;
            world.findResource = [&](const Key &key) { return wardrobe->Find(key); };
            keys->push_back(wardrobe->plain.key);
            for (uint32_t part : {0x1u, 0x2000u, 0x4000u}) outfit->partKeys[0x40u << 16 | part] = keys.get();
        }
        for (Outfit *described : {outfit.get(), static_cast<Outfit *>(nullptr)}) {
            cRZString text("before:");
            RunFree(ctx, panel, 0x74cb15, described, 0x40u, &text);
            Log(std::string("outfit: ") + text.ToChar());
        }
        wardrobe->LogReferences();
        QuietReset(outfit);
        difftest::NotCounted quiet;
        world.findResource = nullptr;
        keys.reset();
        wardrobe.reset();
    });
}

DIFF_TEST(cTSUICASComponent_DescribeOutfitParts, 0x74cb2f)
{
    // The tones and the eye colour: with a name, without one, custom content, not in the catalog.
    for (int state = 0; state < 5; ++state)
        Compare<Component>(ctx, "outfit tones " + N(state), state == 0 ? "Skintone: tan" : "Outfit Skintone: ",
                           [&](PanelSubject &panel, PanelWorld &world) {
            auto outfit = Quiet<Outfit>();
            auto other = Quiet<Tone>("other", kItem), skin = Quiet<Tone>("tan", outfit->skinTone),
                 again = Quiet<Tone>("again", outfit->skinTone), hair = Quiet<Tone>("black", outfit->hairTone),
                 eyes = Quiet<Tone>("green", outfit->eyeColor);
            {
                difftest::NotCounted quiet;
                for (Tone *tone : {skin.get(), hair.get(), eyes.get()}) {
                    if (state == 1) tone->label = "";
                    if (state == 2) tone->custom = true;
                }
                if (state != 4) {
                    world.skinTones = {other.get()};
                    world.hairTones = {other.get()};
                }
                if (state < 3) {
                    world.skinTones.insert(world.skinTones.end(), {skin.get(), again.get()});
                    world.hairTones.push_back(hair.get());
                    world.overlays = {eyes.get(), other.get()};
                }
            }
            DescribeParts(ctx, panel, outfit.get(), 0x3fff, 0);
            for (auto *tone : {&other, &skin, &again, &hair, &eyes}) QuietReset(*tone);
            QuietReset(outfit);
        });

    Compare<Component>(ctx, "outfit masks", "Young Adult", [&ctx](PanelSubject &panel, PanelWorld &) {
        auto outfit = Quiet<Outfit>();
        for (uint32_t fitness : {0u, 1u, 2u, 3u, 0xffffffffu}) {
            outfit->fitness = fitness;
            DescribeParts(ctx, panel, outfit.get(), 0, 0);
        }
        for (uint32_t ages : {0u, 1u, 2u, 3u, 4u, 8u, 0x10u, 0x20u, 0x40u, 0x80u, 0x108u}) {
            outfit->ages = ages;
            DescribeParts(ctx, panel, outfit.get(), 0, 0);
        }
        for (uint32_t genders : {0u, 1u, 2u, 3u, 0x102u}) {
            outfit->genders = genders;
            DescribeParts(ctx, panel, outfit.get(), 0, 0);
        }
        for (uint32_t valid : {0u, 0x1u, 0x2u, 0x4u, 0x8u, 0x10u, 0x20u, 0x40u, 0x80u, 0x100u, 0x200u, 0x1ffu, 0x1feu, 0xffu, 0xffffffffu}) {
            outfit->validParts = valid;
            DescribeParts(ctx, panel, outfit.get(), 0, 0);
        }
        outfit->species = 0x104;
        DescribeParts(ctx, panel, outfit.get(), 0, 0);
        DescribeParts(ctx, panel, nullptr, 0x3fff, 0x1fff);
        QuietReset(outfit);
    });

    Compare<Component>(ctx, "outfit parts", "shared_txmt", [&ctx](PanelSubject &panel, PanelWorld &world) {
        auto outfit = Quiet<Outfit>();
        auto wardrobe = Quiet<Wardrobe>();
        auto one = Quiet<nTSCASCore::ResourceKeyVector>(), all = Quiet<nTSCASCore::ResourceKeyVector>(),
             none = Quiet<nTSCASCore::ResourceKeyVector>();
        {
            difftest::NotCounted quiet;
            world.findResource = [&](const Key &key) { return wardrobe->Find(key); };
            world.cells.Set(0x10cc2cc, &world.collection); // asked for by the original and not used
            one->push_back(MakeKey(0xa, 0xb, 0xc, 0xd)); // no such resource
            for (Resource *resource : {&wardrobe->plain, &wardrobe->noMesh, &wardrobe->bare, &wardrobe->dressed,
                                       &wardrobe->shortMesh, &wardrobe->upperMesh, &wardrobe->onlySuffix})
                all->push_back(resource->key);
            all->push_back(one->front());
            for (uint32_t bit = 0; bit < 16; ++bit) outfit->partKeys[1u << 16 | 1u << bit] = one.get();
            outfit->partKeys[0x20u << 16 | 0x8] = all.get();
            outfit->partKeys[0x20u << 16 | 0x10] = none.get();
            outfit->partKeys[0x1000u << 16 | 0x10] = one.get();
        }
        for (auto [parts, categories] : {std::pair{0xffffu, 1u}, {0x3fffu, 0x1fffu}, {0x18u, 0x20u}, {0x10u, 0x1020u}, {0u, 0x21u}})
            DescribeParts(ctx, panel, outfit.get(), parts, categories);
        wardrobe->LogReferences();
        QuietReset(outfit);
        difftest::NotCounted quiet;
        world.findResource = nullptr;
        one.reset();
        all.reset();
        none.reset();
        wardrobe.reset();
    });
}
