// Differential tests for the callout of the inventory panels (docs/subsystems/ui-game.md, "The inventory panel"):
//   - cTSWinProcInventoryPopup (0x100 bytes, vtable 0xdfd098, +8 0xdfd114, +0x90 0xdfd16c)
//   - ui_image::ConvertToGray (0x742865) and IsAspirationReward (0x777e55, 0x777e7b)
// tests/ui_inventory_panel.cpp has the panel itself, and says how the logs compare.
//
// Narrowings:
//   - 0x783d64: a new popup's least height (+0x98) is not compared: the original sets the fields on either side of it
//     (0x783d87, 0x783da6) and leaves it unset. 0x660f2d sets it before anything reads it.
//
// MakeObjectPicture is no function of the game (inline in 0x783ee5, OnBeforeShow), so it is declared as reached:
// testselect: src/ui/ObjectPicture.size.cpp
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include "ui/ObjectRewards.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcInventoryPopup+0", Popup::kOriginalVTable, &Popup::OwnVTable},
    {"cTSWinProcInventoryPopup+8", Popup::kOriginalPopupVTable, &Popup::OwnPopupVTable},
    {"cTSWinProcInventoryPopup+144", Popup::kOriginalInventoryVTable, &Popup::OwnInventoryVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPopupFace = 8, kItemFace = 0x90;
constexpr uint32_t kScript = InventoryWorld::kPopupScript;

// A text of the callout, as high as it is long.
struct Line : TextControl {
    Line(const std::string &label, uint32_t id) : TextControl(label, id)
    {
        On<4, 1>([this](const uint32_t *a) {
            Log(name + ".SetCaption(" + Text(a[0]) + ")");
            length = static_cast<int32_t>(std::strlen(Text(a[0])));
            return 1u;
        });
        On<5, 2>([this](const uint32_t *a) {
            Log(name + ".SizeToText(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")");
            window.height = length;
            return 1u;
        });
    }
    int32_t length = 1;
};

// The callout's window as its script makes it.
struct PopupWorldParts {
    Win unused1{"unused1", 0x1000}, unused2{"unused2", 0x2000}, body{"body", 1}, pointer{"pointer", 2}, frame{"frame", 0x8000};
    Line name{"name", 0x3000}, description{"description", 0x4000}, maker{"maker", 0x5000}, path{"path", 0x6000};
    Bitmap picture{"picture", 0x8001};
    Buffer image{"image", 5, 5};

    explicit PopupWorldParts(InventoryWorld &world)
    {
        for (Win *window : {&unused1, &unused2, &body, &pointer, &frame}) Place(world, *window);
        for (Line *line : {&name, &description, &maker, &path}) {
            world.AddControl(*line);
            world.popup.children.push_back(line);
        }
        world.AddControl(picture);
        frame.children = {&picture};
        world.watched.push_back(&image);
        world.popup.height = 77;
        name.window.top = 6;
        pointer.height = 12;
        frame.height = 21, frame.left = 9;
        picture.window.width = 64, picture.window.height = 48;
    }
    static void Place(InventoryWorld &world, Win &window)
    {
        world.AddWindow(window);
        world.popup.children.push_back(&window);
    }
};

struct PopupVariant {
    std::string name;
    std::function<void(InventoryWorld &, PopupWorldParts &)> tweak;
};
void Remove(InventoryWorld &world, const Obj &child)
{
    auto &children = world.popup.children;
    children.erase(std::remove(children.begin(), children.end(), &child), children.end());
}

void LogPopup(Tested<Popup> &popup)
{
    Log("popup: " + Names({popup->mWindow.mObject, popup->mObjectInfo.Get(), popup->mObject.Get()}) + ", product " +
        N(popup->mProduct.Get() != nullptr) + ", name '" + popup->mName.ToChar() + "', description '" +
        popup->mDescription.ToChar() + "', height " + N(popup->mMinHeight));
}
void SetItem(Tested<Popup> &popup, Product *product, Item *item, const char *name, const char *description)
{
    const cRZString nameText(name), descriptionText(description);
    popup.CallFace<void>(kItemFace, 4, product ? &product->own : nullptr, item, &nameText, &descriptionText);
    LogPopup(popup);
}

// Loads the callout, shows `item` or `product` in it, and lets it go.
void ShowItem(Tested<Popup> &popup, InventoryWorld &world, Product *product, Item *item)
{
    Log("loaded " + N(popup.CallFace<bool>(kPopupFace, 3)) + " from " + X(popup.Call<uint32_t>(25)));
    popup.Call<void>(26); // nothing to show
    SetItem(popup, product, item, "a name", "a longer description");
    popup.Call<void>(26);
    LogPopup(popup);
    popup.CallFace<void>(kPopupFace, 6); // shown, which fills it again
    popup.CallFace<void>(kPopupFace, 5); // hidden
    LogPopup(popup);
    SetItem(popup, product, item, "a second name", "");
    Log("gone " + N(popup.CallFace<bool>(kPopupFace, 4)));
    (void)world;
    LogPopup(popup);
    SetItem(popup, product, item, "", "a text");
    popup.Call<void>(26); // no window
}

} // namespace

DIFF_TEST(TSWinProcInventoryPopup_Lifetime, 0x783d64) // and 0x783dfd, 0x783e97, 0x784b58
{
    InventoryStands stands;
    CheckInterfaces<Popup>(ctx, "InventoryPopup", {cITSWinProcInventoryPopup::kIID, cITSWinProcPopup::kIID}, kScript);
    const auto fill = [](Popup &popup, World &world) {
        Fill(world, popup.mObjectInfo, "objectInfo");
        Fill(world, popup.mObject, "object");
        popup.mProduct.Assign(&static_cast<InventoryWorld &>(world).AddProduct("product").own);
        popup.mName = "a text too long for the string's own buffer";
        popup.mDescription = "another text too long for the string's own buffer";
    };
    CheckDeleting<Popup>(ctx, "InventoryPopup", fill);
    CheckLifetime<Popup>(ctx, "InventoryPopup", fill, [](const Popup &popup) {
        Log("script " + X(popup.mScriptInstance) + ", " + N(popup.mUnidentified9c) +
            Names({popup.mObjectInfo.Get(), popup.mObject.Get()}) + ", product " + N(popup.mProduct.Get() != nullptr) +
            ", name '" + popup.mName.ToChar() + "', description '" + popup.mDescription.ToChar() + "'");
        for (uint32_t word : popup.mUnidentifiedA0) Log("word " + X(word));
    }, 0x2468);
    CompareRoutes<Popup>(ctx, "InventoryPopup's own face", "the popup", kAsItIs, [](Tested<Popup> &popup, InventoryWorld &) {
        auto *const face = popup.CallFace<uint8_t *>(kItemFace, 3);
        Log(face == reinterpret_cast<uint8_t *>(popup.get()) + kPopupFace ? "the popup" : "another");
        for (bool value : {true, false}) {
            popup.CallFace<void>(kItemFace, 5, Low8(value));
            Log("flag " + N(popup->mUnidentified9c));
        }
    }, kScript);
}

DIFF_TEST(TSWinProcInventoryPopup_Object, 0x783ee5) // and 0x660f2d, 0x784c87, 0x783eb9, 0x784bab
{
    InventoryStands stands;
    using Pictures = InventoryWorld::Pictures;
    const auto lamp = [](InventoryWorld &w) -> Item & { return w.ObjectWithId(101); };
    const auto pathOf = [](const char *path) {
        return [path](InventoryWorld &w, PopupWorldParts &) {
            w.isPathShown = true;
            static_cast<FileRef *>(w.Kind(kLampGuid).file)->path = path;
        };
    };
    std::vector<PopupVariant> variants = {
        {"as it is", [](InventoryWorld &, PopupWorldParts &) {}},
        {"a reward", [](InventoryWorld &w, PopupWorldParts &) { w.Kind(kLampGuid).definition.fields[0x28] = 0x480; }},
        {"not a reward", [](InventoryWorld &w, PopupWorldParts &) { w.Kind(kLampGuid).definition.fields[0x28] = 0x380; }},
        {"no price", [=](InventoryWorld &w, PopupWorldParts &) { lamp(w).price = 0; }},
        {"a price of one", [=](InventoryWorld &w, PopupWorldParts &) { lamp(w).price = 1; }},
        {"a negative price", [=](InventoryWorld &w, PopupWorldParts &) { lamp(w).price = 0x1ffff; }},
        {"crafted", [=](InventoryWorld &w, PopupWorldParts &) {
             lamp(w).attributes[99] = 12;
             w.AddNeighbor(12, 112, "Ann", "Cox");
         }},
        {"crafted by nobody", [=](InventoryWorld &w, PopupWorldParts &) { lamp(w).attributes[99] = 0xfff0; }},
        {"the object has no kind", [=](InventoryWorld &w, PopupWorldParts &) {
             lamp(w).info = nullptr;
             w.isPathShown = true;
             w.havePictureService = false;
         }},
        {"no path is set", [](InventoryWorld &w, PopupWorldParts &) {
             w.isPathShown = true;
             w.isPathSet = false;
         }},
        {"no settings", [](InventoryWorld &w, PopupWorldParts &) {
             w.isPathShown = true;
             w.services.erase({0x0ac1887e, 0x4bb0d269});
         }},
        {"no package", [](InventoryWorld &w, PopupWorldParts &) {
             w.isPathShown = true;
             w.Kind(kLampGuid).file = nullptr;
         }},
        {"a scene", [](InventoryWorld &w, PopupWorldParts &) { w.pictures = Pictures::kScene; }},
        {"no pictures", [](InventoryWorld &w, PopupWorldParts &) { w.pictures = Pictures::kNone; }},
        {"no picture service", [](InventoryWorld &w, PopupWorldParts &) { w.havePictureService = false; }},
        {"an image already", [](InventoryWorld &, PopupWorldParts &p) { p.picture.image = &p.image; }},
        {"no picture", [](InventoryWorld &, PopupWorldParts &p) { p.frame.children.clear(); }},
        {"no frame", [](InventoryWorld &w, PopupWorldParts &p) { Remove(w, p.frame); }},
        {"no pointer", [](InventoryWorld &w, PopupWorldParts &p) { Remove(w, p.pointer); }},
        {"no unused windows", [](InventoryWorld &w, PopupWorldParts &p) { Remove(w, p.unused1), Remove(w, p.unused2); }},
        {"no name", [](InventoryWorld &w, PopupWorldParts &p) { Remove(w, p.name); }},
        {"no description", [](InventoryWorld &w, PopupWorldParts &p) { Remove(w, p.description); }},
        {"no maker", [](InventoryWorld &w, PopupWorldParts &p) { Remove(w, p.maker); }},
        {"no path", [](InventoryWorld &w, PopupWorldParts &p) { Remove(w, p.path); }},
        {"a low window", [](InventoryWorld &w, PopupWorldParts &) { w.popup.height = 1; }},
        {"no window", [](InventoryWorld &w, PopupWorldParts &) { w.scripts.clear(), w.makePanel = nullptr; }},
    };
    for (const char *path : {"", "one", "one+", "+", "one+two", "one+two+three", "one+two+", "one++", "one++two", "+one+two+three",
                             "one+two++three+four", "+++", "a very long folder name+another very long folder name+file.package"})
        variants.push_back({"path '" + std::string(path) + "'", pathOf(path)});
    for (const PopupVariant &variant : variants) {
        std::unique_ptr<PopupWorldParts> parts;
        const Tweak build = [&](InventoryWorld &world) {
            world.Furnish();
            parts = std::make_unique<PopupWorldParts>(world);
            variant.tweak(world, *parts);
        };
        CompareRoutes<Popup>(ctx, "callout of an object, " + variant.name, "loaded", build,
                       [&](Tested<Popup> &popup, InventoryWorld &world) { ShowItem(popup, world, nullptr, &lamp(world)); },
                       kScript);
    }
}

DIFF_TEST(TSWinProcInventoryPopup_Product, 0x783ee5)
{
    InventoryStands stands;
    using Tweaked = std::function<void(InventoryWorld &, Product &)>;
    constexpr uint32_t kObject = 0x69da3f9f, kFireplace = 0x4b5f3733;
    const struct {
        const char *name;
        Tweaked tweak;
    } variants[] = {
        {"a plain product", [](InventoryWorld &, Product &) {}},
        {"with a file", [](InventoryWorld &, Product &p) { p.fileName = "walls.txt"; }},
        {"with an empty file name", [](InventoryWorld &, Product &p) { p.fileName = ""; }},
        {"without pictures", [](InventoryWorld &w, Product &) { w.pictures = InventoryWorld::Pictures::kNone; }},
        {"an object's", [](InventoryWorld &w, Product &p) {
             p.interfaces[kObject] = &p.object;
             p.selector = &w.Kind(kChairGuid);
         }},
        {"an object's without the object", [](InventoryWorld &, Product &p) {
             p.interfaces[kObject] = &p.object;
             p.fileName = "objects.txt";
         }},
        {"a fireplace", [](InventoryWorld &, Product &p) {
             p.interfaces[kFireplace] = &p.fireplace;
             p.objectName = "chairKind";
         }},
        {"a product that gives no object's face", [](InventoryWorld &, Product &p) {
             p.claimed = kObject;
             p.fileName = "products.txt";
         }},
        {"a product that gives no fireplace's face", [](InventoryWorld &, Product &p) {
             p.claimed = kFireplace;
             p.objectName = "chairKind";
             p.fileName = "products.txt";
         }},
        {"a fireplace nobody knows", [](InventoryWorld &, Product &p) {
             p.interfaces[kFireplace] = &p.fireplace;
             p.objectName = "tableKind";
             p.fileName = "fireplaces.txt";
         }},
        {"a fireplace without a name", [](InventoryWorld &w, Product &p) {
             p.interfaces[kFireplace] = &p.fireplace;
             p.objectName = "";
             w.byName[""] = &w.Kind(kChairGuid);
         }},
        {"a fireplace with no name", [](InventoryWorld &, Product &p) { p.interfaces[kFireplace] = &p.fireplace; }},
        {"a fireplace without definitions", [](InventoryWorld &w, Product &p) {
             p.interfaces[kFireplace] = &p.fireplace;
             p.objectName = "chairKind";
             w.definitionsObj = nullptr;
         }},
        {"a fireplace without globals", [](InventoryWorld &w, Product &p) {
             p.interfaces[kFireplace] = &p.fireplace;
             p.objectName = "chairKind";
             w.cells.Set(0x10cc288, nullptr);
         }},
    };
    for (const auto &variant : variants) {
        std::unique_ptr<PopupWorldParts> parts;
        Product *product = nullptr;
        const Tweak build = [&](InventoryWorld &world) {
            world.Furnish();
            world.isPathShown = true;
            parts = std::make_unique<PopupWorldParts>(world);
            product = &world.AddProduct("product");
            variant.tweak(world, *product);
        };
        CompareRoutes<Popup>(ctx, std::string("callout of ") + variant.name, "product picture", build,
                       [&](Tested<Popup> &popup, InventoryWorld &world) { ShowItem(popup, world, product, nullptr); }, kScript);
    }
}

// ---- the helpers -----------------------------------------------------------------------------------------------------

DIFF_TEST(IsAspirationReward, 0x777e55) // and 0x777e7b
{
    InventoryStands stands;
    const auto ofObject = ctx.Original<bool(__cdecl *)(cITSObject *)>(0x777e55);
    const auto ofSelector = ctx.Original<bool(__cdecl *)(cITSObjectSelector *)>(0x777e7b);
    InventoryWorld world(ctx);
    world.Furnish();
    Selector &kind = world.Kind(kLampGuid), &other = world.Kind(kChairGuid);
    Item &lamp = world.ObjectWithId(101);
    uint32_t rewards = 0;
    const auto check = [&](const std::string &what, Item *item, Selector *selector) {
        const bool expected = ofObject(item ? item->As<cITSObject>() : nullptr);
        rewards += expected;
        Expect(ctx, expected, IsAspirationReward(item ? item->As<cITSObject>() : nullptr), what);
        Expect(ctx, ofSelector(selector ? selector->As<cITSObjectSelector>() : nullptr),
               IsAspirationReward(selector ? selector->As<cITSObjectSelector>() : nullptr), what + ", its kind");
    };
    check("nothing", nullptr, nullptr);
    for (int32_t flags : {0, 0x400, 0x800, 0x200, 0xc00, -1, ~0x400, 4}) {
        kind.definition.fields[0x28] = flags;
        check("flags " + X(static_cast<uint32_t>(flags)), &lamp, &kind);
    }
    kind.definition.fields[0x28] = 0x400;
    kind.master = &other; // the object's flags are its master's
    check("another master", &lamp, &kind);
    kind.master = nullptr;
    check("no master", &lamp, &kind);
    kind.master = &kind, kind.definitionObj = nullptr;
    check("no definition", &lamp, &kind);
    lamp.info = nullptr;
    check("no kind", &lamp, nullptr);
    Expect(ctx, 3, rewards, "the rewards seen");
}

namespace {

// An image that keeps its pixels in a format of its own.
struct PixelImage : Buffer {
    std::vector<uint32_t> pixels;
    bool locks = true, unlocks = true;
    PixelImage(uint32_t w, uint32_t h, std::mt19937 &random) : Buffer("image", w, h), pixels(w * h)
    {
        for (uint32_t &pixel : pixels) {
            pixel = random();
            if (pixel % 5 == 0) pixel &= 0x00ffffff; // clear
        }
        On<6, 1>([this](const uint32_t *a) { return Log("Lock(" + X(a[0]) + ")"), Low8(locks); });
        On<7, 1>([this](const uint32_t *a) { return Log("Unlock(" + X(a[0]) + ")"), Low8(unlocks); });
        On<21, 2>([this](const uint32_t *a) { return At(a); });
        On<22, 3>([this](const uint32_t *a) {
            At(a) = a[2];
            Log("SetPixel(" + Count(a[0]) + "," + Count(a[1]) + "," + X(a[2]) + ")");
            return 0u;
        });
        On<32, 4>([](const uint32_t *a) {
            return (a[0] & 0xff) << 8 | (a[1] & 0xff) << 16 | (a[2] & 0xff) | (a[3] & 0xff) << 24;
        });
        On<33, 5>([](const uint32_t *a) {
            *reinterpret_cast<uint8_t *>(a[1]) = static_cast<uint8_t>(a[0] >> 8);
            *reinterpret_cast<uint8_t *>(a[2]) = static_cast<uint8_t>(a[0] >> 16);
            *reinterpret_cast<uint8_t *>(a[3]) = static_cast<uint8_t>(a[0]);
            *reinterpret_cast<uint8_t *>(a[4]) = static_cast<uint8_t>(a[0] >> 24);
            return Low8(true);
        });
    }
    uint32_t &At(const uint32_t *a)
    {
        if (a[0] >= width || a[1] >= height) std::abort();
        return pixels[a[1] * width + a[0]];
    }
};

} // namespace

DIFF_TEST(UIImageConvertToGray, 0x742865)
{
    const auto original = ctx.Original<bool(__cdecl *)(cIGZBuffer *, float, float, float)>(0x742865);
    const float weights[][3] = {{0.3f, 0.6f, 0.1f}, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {0.33f, 0.33f, 0.33f}};
    const uint32_t sizes[][2] = {{7, 5}, {1, 9}, {16, 1}, {0, 3}, {3, 0}};
    std::vector<std::string> logs[2];
    uint32_t seed = 1;
    for (const auto &weight : weights) {
        for (const auto &size : sizes) {
            for (int answers = 0; answers < 4; ++answers, ++seed) {
                for (int side = 0; side < 2; ++side) {
                    std::mt19937 random(seed);
                    PixelImage image(size[0], size[1], random);
                    image.locks = (answers & 1) == 0, image.unlocks = (answers & 2) == 0;
                    gLog.clear();
                    auto *const buffer = image.As<cIGZBuffer>();
                    const bool done = side == 0 ? original(buffer, weight[0], weight[1], weight[2])
                                                : ui_image::ConvertToGray(buffer, weight[0], weight[1], weight[2]);
                    Log("done " + N(done));
                    logs[side] = gLog;
                }
                SameLogs(ctx, "ConvertToGray " + N(static_cast<int32_t>(seed)), logs[0], logs[1]);
            }
        }
    }
    Expect(ctx, original(nullptr, 1.f, 1.f, 1.f), ui_image::ConvertToGray(nullptr, 1.f, 1.f, 1.f), "no image");
}
