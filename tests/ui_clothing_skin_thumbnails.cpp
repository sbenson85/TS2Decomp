// Differential tests for the pictures of Create-a-Sim skins (lane 261222zzi; src/ui/SkinThumbnail.h): the names and ids
// they are kept under and the context they are drawn from. The world: tests/ui_clothing_dialogs_fx.h.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared. The original calls them, or reads a
//    property, for example in GetSkinThumbnail 0x74e41b: 0x74e452; CreateSkinThumbnailContext 0x74e4bf: 0x74e530,
//    0x74e537. The other functions call none themselves.
// Preconditions (the original reads through these unchecked):
//  - CreateSkinThumbnailContext: the context the class object service makes (0x74e6a3-0x74e6aa).
//  - GetSkinThumbnail: the UI's service manager (0x74e44e-0x74e452) and its thumbnail service (0x74e46e).
//  - Bool arguments are 0 or 1: SimKindName tests the low byte (0x74c4d0).

#include "ui_clothing_dialogs_fx.h"

#include "gz/cIGZBuffer.h"
#include "ts/cTSSimDNA.h"
#include "ui/SkinThumbnail.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

namespace clothing_test {
namespace {

using namespace nTSCASCore;
using Context = cITSUIThumbnailFactoryCASContext;

// Runs a body once for each side in a world without an object.
void EachSide(difftest::Context &ctx, const std::string &what, const std::function<void(World &)> &body)
{
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        World world(ctx, side, true);
        long blocks;
        {
            difftest::AllocationCounter counter;
            body(world);
            blocks = long(counter.Blocks());
        }
        Log("counts " + world.CountsText() + " blocks " + N(blocks) + "/" + N(ServiceBlocks()));
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, what, logs[0], logs[1]);
    if (logs[1].back().find("blocks 0/0") == std::string::npos)
        ctx.Fail("%s: ours leaks: %s", what.c_str(), logs[1].back().c_str());
}
template <class Fn> Fn SideOf(const World &world, uint32_t rva, Fn ours)
{
    return world.side == 0 ? world.ctx.Original<Fn>(rva) : ours;
}

using ContextFn = bool(__cdecl *)(const Key *, uint32_t, void **); // 0x74e4bf and 0x74e41b

// The hair tone's text: a member of the key in the game, a function of ours.
void KeyTextInto(const void *key, GZServiceString *out)
{
    const InFake inFake;
    *out = ("t" + N(static_cast<const Key *>(key)->instance)).c_str(); // short: no allocation
}
void __fastcall StandGameKeyText(const void *key, void *, GZServiceString *out) { KeyTextInto(key, out); }
void __cdecl StandOurKeyText(const void *key, GZServiceString *out) { KeyTextInto(key, out); }
struct KeyTextStands : Stands {
    shape::CodePatch game{0x4fdd30u, Code(&StandGameKeyText)};
    shape::CodePatch ours{const_cast<void *>(Code(&SkinKeyToText)), Code(&StandOurKeyText)};
};

// fakes: cITSUIThumbnailFactoryCASContext
struct ContextThing : Thing {
    static uint64_t __fastcall ThumbnailId(void *, void *) { return 0x123456789abcdef0u; }
    ContextThing() : Thing("context")
    {
        faces[Context::kIid] = this;
        Spy(&Context::SetFraming, "SetFraming");
        Spy(&Context::SetSubject, "SetSubject");
        Spy(&Context::SetAge, "SetAge");
        Spy(&Context::SetGender, "SetGender");
        Spy(&Context::SetSpecies, "SetSpecies");
        Spy(&Context::SetSkinTone, "SetSkinTone");
        Spy(&Context::SetHairTone, "SetHairTone");
        Spy(&Context::SetSkin, "SetSkin");
        Spy(&Context::SetCategory, "SetCategory");
        Spy(&Context::SetParts, "SetParts");
        Spy(&Context::SetThumbnailId, "SetThumbnailId");
        obj.table[size_t(SlotOf(&Context::GetThumbnailId))] = reinterpret_cast<void *>(&ThumbnailId);
    }
};

DIFF_TEST(ClothingPicture_SimKindName, 0x74c3f1)
{
    Stands stands;
    using Fn = void(__cdecl *)(cIGZString *, uint32_t, uint32_t, uint32_t, bool);
    EachSide(ctx, "names", [&](World &world) {
        const Fn nameOf = SideOf<Fn>(world, 0x74c3f1, &SimKindName);
        for (uint32_t code = 0; code < 2 * 9 * 3 * 5; ++code) {
            const uint32_t age = code / 2 % 9, gender = code / 18 % 3, species = code / 54;
            cRZString name;
            nameOf(&name, age, gender, species, code % 2 != 0);
            Log(N(age) + "," + N(gender) + "," + N(species) + " '" + name.ToChar() + "'");
        }
    });
}

DIFF_TEST(ClothingPicture_Ids, 0x74c53e)
{
    Stands stands;
    using Fn = uint64_t(__cdecl *)(uint32_t, uint32_t, uint32_t, const Key *);
    using TonedFn = uint64_t(__cdecl *)(uint32_t, uint32_t, uint32_t, const Key *, const char *);
    for (const Key &key : {SkinKeyOf(0x11), Key{1, 0xfffffff0, 0x80000000, 7}, Key{}}) {
        EachSide(ctx, "ids of " + KeyText(&key), [&](World &world) {
            const Fn idOf = SideOf<Fn>(world, 0x74c53e, &SkinThumbnailId);
            const TonedFn tonedIdOf = SideOf<TonedFn>(world, 0x74c609, &TonedSkinThumbnailId);
            const auto text = [](uint64_t id) { return Hex(uint32_t(id >> 32)) + ":" + Hex(uint32_t(id)); };
            for (const uint32_t age : {0u, 3u, 9u}) {
                for (const uint32_t gender : {0u, 1u}) {
                    for (const uint32_t species : {0u, 2u}) {
                        Log("id " + text(idOf(age, gender, species, &key)));
                        for (const char *tone :
                             {"", "Tone-1", "another tone, longer", static_cast<const char *>(nullptr)})
                            Log("toned " + text(tonedIdOf(age, gender, species, &key, tone)));
                    }
                }
            }
        });
    }
}

DIFF_TEST(ClothingPicture_FirstOutfitCategory, 0x74d599)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0x74d599);
    for (uint32_t bits = 0; bits < 0x8000; ++bits) {
        for (const uint32_t value : {bits, bits << 9}) {
            ++ctx.cases;
            if (original(value) != FirstOutfitCategory(value)) ctx.Fail("categories 0x%x", value);
        }
    }
}

DIFF_TEST(ClothingPicture_Context, 0x74e4bf)
{
    KeyTextStands stands;
    for (int variant = 0; variant < 16; ++variant) {
        EachSide(ctx, "variant " + N(variant), [&](World &world) {
            Key key = SkinKeyOf(0x11);
            {
                const InFake inFake;
                world.products[Context::kClassId] = {&world.New<ContextThing>()};
                SkinThing &skin = world.NewSkin(0x11, kPartTop);
                skin.ages = 8;
                skin.genders = 2;
                skin.categories = kCategoryFormal | kCategoryAthletic;
                if (variant == 1) key = SkinKeyOf(0x99);
                if (variant == 2) skin.hairTone = Key{0, 0, 77, 0};
                if (variant == 3) skin.parts = kPartHair;
                if (variant == 4) skin.parts = kPartFace;
                if (variant == 5) skin.parts = kPartBottom;
                if (variant == 6) skin.parts = kPartBody;
                if (variant == 7) skin.parts = kPartTop | kPartBottom;
                if (variant == 8) skin.species = 2;
                if (variant == 9) skin.species = 4, skin.hairTone = Key{1, 0, 0, 0};
                if (variant == 10) skin.ages = 0x40;
                if (variant == 11) skin.ages = 1, skin.genders = 1;
                if (variant == 12) skin.categories = 0;
                if (variant == 13) skin.skinTone = Key{1, 2, 3, 4};
                if (variant == 14) skin.hairTone = Key{0, 0, 0, 1};
                if (variant == 15) skin.genders = 3, skin.ages = 0x7f;
            }
            for (const uint32_t iid : {Context::kIid, 0xdeadbeefu}) {
                void *out = nullptr;
                const bool made = SideOf<ContextFn>(world, 0x74e4bf, &CreateSkinThumbnailContext)(&key, iid, &out);
                Log("made " + N(made) + " " + Tag(out));
            }
        });
    }
}

DIFF_TEST(ClothingPicture_GetSkinThumbnail, 0x74e41b)
{
    KeyTextStands stands;
    for (const int variant : {0, 1, 2}) {
        EachSide(ctx, "variant " + N(variant), [&](World &world) {
            {
                const InFake inFake;
                world.NewSkin(0x11, kPartTop);
                world.products[Context::kClassId] = {&world.New<ContextThing>()};
                Thing &services = world.New<Thing>("uiServices");
                Thing &thumbnails = world.New<Thing>("thumbnails");
                Thing &image = world.New<Thing>("image");
                services.Get(&cITSUIServiceManager::GetService3, [&thumbnails] { return U(thumbnails.get()); });
                thumbnails.Spy(&cITSUIThumbnailService::GetDefaultThumbnail, "GetDefaultThumbnail",
                               [&image, variant](const uint32_t *a) {
                                   if (variant == 1) return 0u;
                                   image.HandOut(a[4]);
                                   return 1u;
                               });
                world.cells.Set(kCellUIServices, services.get());
            }
            const Key key = SkinKeyOf(variant == 2 ? 0x99 : 0x11);
            void *out = nullptr;
            const bool got = SideOf<ContextFn>(world, 0x74e41b, &GetSkinThumbnail)(&key, cIGZBuffer::kIid, &out);
            Log("got " + N(got) + " " + Tag(out));
        });
    }
}

} // namespace
} // namespace clothing_test
