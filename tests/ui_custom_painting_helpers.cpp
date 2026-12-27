// Differential tests for loading and saving the pictures of custom paintings (src/ui/CustomPaintingHelpers.h). The world is
// tests/ui_business_painting_dialogs_fx.h's, with a scene graph's texture and material manager.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes): getters without an
// effect are not compared. 0xb70680 is asked with rectangles that are not empty, the only ones an image has: it divides by
// their sizes (0xb7071d).
#include "ui_business_painting_dialogs_fx.h"

#include "fuzz_helpers.h"
#include "sg/SGUtilities.h"
#include "sg/cMaterialManager.h"
#include "sg/cTextureImage.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ui/CustomPaintingHelpers.h"

#include <random>

using namespace paintfx;

namespace {

constexpr uint32_t kSaveGroup = 0x7f001234;
constexpr char kTemplateMaterial[] = "##0x1c0532fa!easel_blank";

struct SaveWorld : PictureWorld {
    Obj lot{"lot"}, package{"package"}, texture{"texture"}, image{"image"}, resource{"resource"}, saved{"saved"},
        manager{"manager"}, materials{"materials"}, material{"material"}, clone{"clone"};
    Picture picture{"picture", 32, 16};
    Obj *managerObj = &manager, *materialObj = &material;
    uint32_t saveResult = 1;

    explicit SaveWorld(difftest::Context &ctx) : PictureWorld(ctx)
    {
        for (const Obj *object : {&lot, &package, &texture, &image, &resource, &saved, &manager, &materials, &material, &clone})
            watched.push_back(object);
        lot.faces[cITSPersistDBSegment::kIid] = &package;
        package.On<4, 0>([](const uint32_t *) { return kSaveGroup; });
        texture.faces[nGZSceneGraph::cITextureImage::kIid] = &texture;
        texture.On<11, 0>([this](const uint32_t *) { return U(&image); });
        image.On<5, 0>([this](const uint32_t *) { return U(&resource); });
        clone.On<9, 0>([this](const uint32_t *) { return U(&resource); });
        resource.On<8, 0>([this](const uint32_t *) { return U(&saved); });
        resource.On<12, 2>([](const uint32_t *a) {
            return Log("resource.AssignAndSubmit(" + std::string(reinterpret_cast<const char *>(a[0])) + "," + NameOf(a[1]) + ")"),
                   true;
        });
        saved.On<3, 1>([](const uint32_t *a) {
            const uint32_t key[] = {1, 2, 3, 4};
            std::memcpy(reinterpret_cast<void *>(a[0]), key, sizeof key);
            return a[0];
        });
        persist.GetObj<3>(managerObj);
        manager.On<14, 3>([this](const uint32_t *a) {
            const auto *key = reinterpret_cast<const uint32_t *>(a[1]);
            Log("manager.SaveResourceTo(" + NameOf(a[0]) + "," + X(key[0]) + "/" + X(key[1]) + "/" + X(key[2]) + "/" + X(key[3]) +
                "," + NameOf(a[2]) + ")");
            return saveResult;
        });
        materials.On<19, 1>([](const uint32_t *a) {
            return Log("materials.FindOrLoad(" + std::string(reinterpret_cast<const char *>(a[0])) + ")"), 7u;
        });
        materials.On<20, 1>([](const uint32_t *a) { return Log("materials.AddRefIndex(" + N(a[0]) + ")"), 0u; });
        materials.On<21, 1>([](const uint32_t *a) { return Log("materials.ReleaseIndex(" + N(a[0]) + ")"), 0u; });
        materials.On<23, 2>([](const uint32_t *a) {
            return Log("materials.AddMaterial(" + NameOf(a[0]) + "," + N(a[1]) + ")"), 8u;
        });
        materials.On<33, 2>([this](const uint32_t *a) {
            if (a[1] != 7) Log("asks for material " + N(a[1]));
            const nGZSceneGraph::MaterialInfo info{"its name", materialObj, nullptr, 1, 0};
            std::memcpy(reinterpret_cast<void *>(a[0]), &info, sizeof info);
            return a[0];
        });
        material.On<7, 0>([this](const uint32_t *) { return U(&clone); });
        clone.On<10, 1>([](const uint32_t *a) {
            return Log("clone.SetMaterialName(" + std::string(reinterpret_cast<const char *>(a[0])) + ")"), 0u;
        });
        clone.On<13, 2>([](const uint32_t *a) {
            return Log("clone.SetProperty(" + std::string(reinterpret_cast<const char *>(a[0])) + "," +
                       reinterpret_cast<const char *>(a[1]) + ")"),
                   0u;
        });
        cells.Set(0x10f8fcc, &materials);
    }
};

void __cdecl StandMakeTexture(cIGZBuffer *buffer, void **out, const char *name, uint8_t add)
{
    Log("MakeTextureFromBuffer(" + NameOf(U(buffer)) + "," + name + "," + N(add) + ")");
    auto &texture = static_cast<SaveWorld *>(gPictures)->texture;
    ++texture.refs;
    *out = &texture;
}

struct SaveStands : PictureStands {
    shape::StandIn makeTexture{0xaece50, &nGZSceneGraph::MakeTextureFromBuffer, &StandMakeTexture};
};

} // namespace

DIFF_TEST(CustomPainting_FitRects, 0xb70680) // and 0xb70cf0, 0xb70d20
{
    const auto original = ctx.Original<void(__cdecl *)(uint32_t, cGZRect *, cGZRect *)>(0xb70680);
    for (const uint32_t seed : fuzz::Seeds(40000)) {
        std::mt19937 random(seed);
        const auto size = [&random](uint32_t range) { return static_cast<int32_t>(random() % range) + 1; };
        const uint32_t fit = random() % 64;
        const uint32_t range = seed % 3 == 0 ? 4 : seed % 3 == 1 ? 40 : 4000; // small ones, to have the same sizes often
        const int32_t at[] = {size(50) - 25, size(50) - 25, size(50) - 25, size(50) - 25};
        const cGZRect source{at[0], at[1], at[0] + size(range), at[1] + size(range)};
        const cGZRect target{at[2], at[3], at[2] + size(range), at[3] + size(range)};
        cGZRect rects[2][2] = {{source, target}, {source, target}};
        original(fit, &rects[0][0], &rects[0][1]);
        custom_painting::FitRects(fit, &rects[1][0], &rects[1][1]);
        ++ctx.cases;
        if (std::memcmp(rects[0], rects[1], sizeof rects[0]) == 0) continue;
        ctx.Fail("fit %x of %s in %s: original %s %s, ours %s %s", fit, RectText(&source).c_str(), RectText(&target).c_str(),
                 RectText(&rects[0][0]).c_str(), RectText(&rects[0][1]).c_str(), RectText(&rects[1][0]).c_str(),
                 RectText(&rects[1][1]).c_str());
        return;
    }
}

DIFF_TEST(CustomPainting_LoadPictureFile, 0xb71740) // and 0xb71620, 0xb71870, 0xb71850
{
    PictureStands stands;
    const auto load = [&ctx](SaveWorld &world, bool ours) {
        const auto withFit =
            ours ? &custom_painting::LoadPictureFile
                 : ctx.Original<bool(__cdecl *)(const cIGZString &, cIGZBuffer *, uint32_t, uint32_t)>(0xb71740);
        const auto thumbnail = ours ? &custom_painting::LoadPictureThumbnail
                                    : ctx.Original<bool(__cdecl *)(const cIGZString &, cIGZBuffer *, uint32_t)>(0xb71870);
        for (const char *path : {"C:\\Paint\\barn.png", "C:\\Paint\\notes.txt", "C:\\Paint\\gone.png", ""}) {
            const cRZString text(path);
            for (uint32_t fit : {0x13u, 0xeu, 0x16u, 0u})
                Log("loaded " + N(withFit(text, world.picture.As<cIGZBuffer>(), fit, 0x123456)));
            Log("nowhere " + N(withFit(text, nullptr, 0x13, 0x123456)));
            Log("thumbnail " + N(thumbnail(text, world.picture.As<cIGZBuffer>(), 0xff00ff)));
            Log("nowhere " + N(thumbnail(text, nullptr, 0)));
        }
        const auto draw = ours ? &custom_painting::DrawPictureFile
                               : ctx.Original<bool(__cdecl *)(const cIGZString &, cIGZBuffer *, uint32_t)>(0xb71620);
        const cRZString text("C:\\Paint\\dog.bmp");
        Log("drawn " + N(draw(text, world.picture.As<cIGZBuffer>(), 0x16)) + N(draw(text, nullptr, 0x16)));
    };
    Both<SaveWorld>(ctx, "loaded", "StretchBlit(picture,contents,[0,0,64,48],[0,0,32,16],null)", [](SaveWorld &) {}, load);
    Both<SaveWorld>(ctx, "loaded into one that cannot be filled", "loaded 0", [](SaveWorld &w) { w.picture.fills = false; },
                    load);
    Both<SaveWorld>(ctx, "loaded without a loader", "loaded 0", [](SaveWorld &w) { w.loader.faces.clear(); }, load);
}

DIFF_TEST(CustomPainting_SaveTexture, 0xc251a0) // and 0xc25390, 0xb40c00
{
    SaveStands stands;
    const auto save = [&ctx](SaveWorld &world, bool ours) {
        const auto run = ours ? &custom_painting::SaveTexture
                              : ctx.Original<bool(__cdecl *)(cIGZBuffer *, const cIGZString &, cIGZUnknown *)>(0xc251a0);
        const cRZString name("custom_painting_00001234"), other("##0x7f000009!another");
        Log("saved " + N(run(world.picture.As<cIGZBuffer>(), name, world.lot.As<cIGZUnknown>())));
        Log("saved " + N(run(world.picture.As<cIGZBuffer>(), other, world.lot.As<cIGZUnknown>())));
        Log("nothing saved " + N(run(nullptr, name, world.lot.As<cIGZUnknown>())));
        Log("saved nowhere " + N(run(world.picture.As<cIGZBuffer>(), name, nullptr)));
        Log(std::string("names ") + name.ToChar() + " " + other.ToChar());
    };
    Both<SaveWorld>(ctx, "saved", "manager.SaveResourceTo(saved,0x1/0x2/0x3/0x4,lot)", [](SaveWorld &) {}, save);
    Both<SaveWorld>(ctx, "saved in another's package", "resource.AssignAndSubmit(custom_painting_00001234_txtr,lot)",
                    [](SaveWorld &w) { w.lot.faces.clear(); }, save);
    Both<SaveWorld>(ctx, "not saved", "saved 0", [](SaveWorld &w) { w.saveResult = 0x100; }, save);
    Both<SaveWorld>(ctx, "saved with a texture that is none", "saved 0", [](SaveWorld &w) { w.texture.faces.clear(); }, save);
    Both<SaveWorld>(ctx, "saved without a resource", "saved 0",
                    [](SaveWorld &w) { w.image.On<5, 0>([](const uint32_t *) { return 0u; }); }, save);
}

DIFF_TEST(CustomPainting_SaveMaterial, 0xc24f90) // and 0xc25390, 0xb40c00
{
    SaveStands stands;
    const auto save = [&ctx](SaveWorld &world, bool ours) {
        const auto run = ours ? &custom_painting::SaveMaterial
                              : ctx.Original<bool(__cdecl *)(const cIGZString &, const cIGZString &, cIGZUnknown *)>(0xc24f90);
        const cRZString from(kTemplateMaterial), name("custom_painting_00001234");
        Log("saved " + N(run(from, name, world.lot.As<cIGZUnknown>())));
        Log("saved nowhere " + N(run(from, name, nullptr)));
    };
    Both<SaveWorld>(ctx, "saved", "materials.AddMaterial(clone,2)", [](SaveWorld &) {}, save);
    Both<SaveWorld>(ctx, "saved in another's package",
                    "clone.SetProperty(stdMatBaseTextureName,custom_painting_00001234)",
                    [](SaveWorld &w) { w.lot.faces.clear(); }, save);
    Both<SaveWorld>(ctx, "saved without a template", "saved 0", [](SaveWorld &w) { w.materialObj = nullptr; }, save);
    Both<SaveWorld>(ctx, "not saved", "saved 0", [](SaveWorld &w) { w.saveResult = 0x100; }, save);
}
