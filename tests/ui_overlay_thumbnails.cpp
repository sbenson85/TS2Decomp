// Differential tests for the pictures of Create-a-Sim overlays (lane 261223zp; src/ui/OverlayThumbnail.h): the id they are
// kept under and the context they are drawn from. The world: tests/ui_clothing_dialogs_fx.h, tests/ui_overlay_fx.h.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared. The original calls them, for example in
//    CreateOverlayThumbnailContext 0x74e074: 0x74e118, 0x74e125, 0x74e145, 0x74e156, 0x74e167, 0x74e17c;
//    GetOverlayThumbnail 0x74dfc7: 0x74e007. OverlayThumbnailId calls none itself.
// Preconditions (the original reads through these unchecked):
//  - CreateOverlayThumbnailContext: the context the class object service makes (0x74e23d-0x74e240).
//  - GetOverlayThumbnail: the UI's service manager (0x74e005-0x74e007) and its thumbnail service (0x74e023).

#include "ui_overlay_fx.h"

#include "cas/AgeBits.h"
#include "gz/cIGZBuffer.h"
#include "ui/OverlayThumbnail.h"
#include "ui/SkinThumbnail.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

namespace clothing_test {
namespace {

using namespace nTSCASCore;
using Context = cITSUIThumbnailFactoryCASContext;

// Runs a body once for each side in a world without an object, and gives the original's log.
std::vector<std::string> EachSide(difftest::Context &ctx, const std::string &what,
                                  const std::function<void(World &)> &body)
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
    return logs[0];
}
template <class Fn> Fn SideOf(const World &world, uint32_t rva, Fn ours)
{
    return world.side == 0 ? world.ctx.Original<Fn>(rva) : ours;
}
bool Has(const std::vector<std::string> &log, const std::string &text)
{
    return std::any_of(log.begin(), log.end(), [&](const std::string &line) { return line.find(text) != std::string::npos; });
}

using ContextFn = bool(__cdecl *)(const Key *, uint32_t, uint32_t, uint32_t, uint32_t, void **); // 0x74e074, 0x74dfc7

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
        Spy(&Context::SetOverlayFamily, "SetOverlayFamily");
        Spy(&Context::SetCategory, "SetCategory");
        Spy(&Context::SetThumbnailId, "SetThumbnailId");
        obj.table[size_t(SlotOf(&Context::GetThumbnailId))] = reinterpret_cast<void *>(&ThumbnailId);
    }
};

DIFF_TEST(OverlayPicture_AgeFlagsToCode, 0x701b97)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0x701b97);
    for (uint32_t flags = 0; flags < 0x200; ++flags) {
        ++ctx.cases;
        if (original(flags) != AgeFlagsToCode(flags)) ctx.Fail("ages 0x%x", flags);
    }
}

DIFF_TEST(OverlayPicture_Ids, 0x74c991)
{
    Stands stands;
    using Fn = uint64_t(__cdecl *)(uint32_t, uint32_t, uint32_t, const char *, const char *);
    const char *const texts[] = {"", "Family-1", "a longer text than fits in a string", nullptr};
    const auto log = EachSide(ctx, "ids", [&](World &world) {
        const Fn idOf = SideOf<Fn>(world, 0x74c991, &OverlayThumbnailId);
        for (const uint32_t age : {0u, 3u, 9u}) {
            for (const uint32_t gender : {0u, 1u}) {
                for (const uint32_t species : {0u, 2u}) {
                    for (const char *family : texts) {
                        for (const char *hairTone : texts) {
                            const uint64_t id = idOf(age, gender, species, family, hairTone);
                            Log("id " + Hex(uint32_t(id >> 32)) + ":" + Hex(uint32_t(id)));
                        }
                    }
                }
            }
        }
    });
    if (log.size() < 3 || log[0] == log[1] || !Has(log, "id 0x0:0x0")) ctx.Fail("the ids do not tell the texts apart");
}

DIFF_TEST(OverlayPicture_Context, 0x74e074)
{
    OverlayStands stands;
    const auto run = [&](const std::string &what, uint32_t species, const std::function<void(OverlayThing &)> &change) {
        return EachSide(ctx, what + " species " + N(species), [&](World &world) {
            {
                const InFake inFake;
                world.products[Context::kClassId] = {&world.New<ContextThing>()};
                OverlayThing &overlay = NewOverlay(world, 0x11);
                overlay.categories = kCategoryFormal | kCategoryAthletic;
                overlay.hairTone = Key{0, 0, 77, 0};
                change(overlay);
            }
            const Key key = SkinKeyOf(0x11);
            for (const uint32_t iid : {Context::kIid, 0xdeadbeefu}) {
                void *out = nullptr;
                const bool made =
                    SideOf<ContextFn>(world, 0x74e074, &CreateOverlayThumbnailContext)(&key, 3, 1, species, iid, &out);
                Log("made " + N(made) + " " + Tag(out));
            }
        });
    };
    const auto log = run("a mesh", 0, [](OverlayThing &) {});
    if (!Has(log, "context.SetFraming(0x13)") || !Has(log, "context.SetOverlayFamily(") || !Has(log, "made 1 context"))
        ctx.Fail("the original does not describe the overlay");
    for (const uint32_t species : {0u, 2u}) {
        for (uint32_t bin = 0x30; bin <= 0x42; ++bin) run("bin " + Hex(bin), species, [bin](OverlayThing &o) { o.bin = bin; });
        for (const uint32_t subtype : {0u, 1u, 2u, 5u, 9u}) {
            for (const uint32_t bin : {0u, 1u, 0x32u}) {
                run("subtype " + N(subtype) + " bin " + N(bin), species, [&](OverlayThing &o) {
                    o.subtype = subtype;
                    o.bin = bin;
                });
                run("texture, subtype " + N(subtype) + " bin " + N(bin), species, [&](OverlayThing &o) {
                    o.subtype = subtype;
                    o.bin = bin;
                    o.BeTexture();
                });
            }
        }
        run("no category", species, [](OverlayThing &o) { o.categories = 0; });
        run("no category, a texture", species, [](OverlayThing &o) { o.categories = 0, o.BeTexture(); });
        run("no such overlay", species, [](OverlayThing &o) { o.faces.clear(); });
    }
}

DIFF_TEST(OverlayPicture_GetOverlayThumbnail, 0x74dfc7)
{
    OverlayStands stands;
    for (const int variant : {0, 1, 2}) {
        const auto log = EachSide(ctx, "variant " + N(variant), [&](World &world) {
            {
                const InFake inFake;
                NewOverlay(world, 0x11);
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
            const bool got =
                SideOf<ContextFn>(world, 0x74dfc7, &GetOverlayThumbnail)(&key, 4, 1, 2, cIGZBuffer::kIid, &out);
            Log("got " + N(got) + " " + Tag(out));
        });
        if (variant == 0 && !Has(log, "got 1 image")) ctx.Fail("the original gets no picture");
    }
}

} // namespace
} // namespace clothing_test
