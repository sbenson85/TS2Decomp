// Differential tests for the callout that describes a product of the catalogue (docs/subsystems/ui-game.md, "The product
// description"):
//   - cTSWinProcProductDescriptionPopup (0x3a8 bytes, vtable 0xdfcf28, +8 0xdfcfa8, +0x90 0xdfd000)
//   - PriceForLotBusiness               (0x54ccb0, src/ts/TSNeighborhoodHelpers.cpp)
//
// The world is the one of the material catalogs (tests/ui_material_catalog_fx.h), of which the callout has two: each side
// makes its own, with the same stand-ins for the larger bodies of cTSWinProcGrid and cTSWinProcPopup under them.
//
// Narrowings:
//   - 0x78144e: a new callout's least height (+0x98), the space below its button (+0x9c) and whether the product can be had
//     (+0xa1) are not compared: the original leaves them unset. 0x7834e6 sets the first before anything reads it, 0x783287
//     the last. The second stays unset when the script has no collection button, and then nothing reads it.
//   - 0x54ccb0: prices whose scaled value is 2^22 or more are not drawn: 0x54cd6d rounds by adding 1.5 * 2^23, which loses
//     their last bits. No product costs that much.
//   - Which of two ways leads to a service is not compared: 0x7815c5, 0x7832ae and 0x7818d9 look the UI's services up
//     where ours asks for the one looked up before, and the message for 0x7832ae comes from the COM's class object where
//     ours makes one of the same class.
#include "ui_material_catalog_fx.h"
#include "vt_pairs.h"

#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/DesignMode.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/cTSBusinessInfo.h"
#include "ui/cITSWinProcProductDescriptionPopup.h"

#include <random>

namespace invfx {

using Description = cTSWinProcProductDescriptionPopup;
template <> const Facts &FactsFor<Description>()
{
    static const Facts facts{Description::kSize, 0x78144e, 0x781503, true, &cTSWinProcProductDescriptionPopup_Constructor,
                             {{0, Description::kOriginalVTable, 31},
                              {8, Description::kOriginalPopupVTable, 21},
                              {0x90, Description::kOriginalDescriptionVTable, 8}}};
    return facts;
}

} // namespace invfx

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcProductDescriptionPopup+0", Description::kOriginalVTable, &Description::OwnVTable},
    {"cTSWinProcProductDescriptionPopup+8", Description::kOriginalPopupVTable, &Description::OwnPopupVTable},
    {"cTSWinProcProductDescriptionPopup+144", Description::kOriginalDescriptionVTable, &Description::OwnDescriptionVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPopupFace = 8, kDescriptionFace = 0x90;
constexpr uint32_t kScript = 0x49064815;
constexpr uint32_t kButtonClicked = 0x287259f6, kSelectionChanged = 0xec58ba86, kPictureRemoved = 0x0fb2d407,
                   kThumbnailClicked = 0x0c58bb8c;
constexpr uint32_t kObject = 0x69da3f9f, kFireplace = 0x4b5f3733;
constexpr uint32_t kUITextGroup = 0x7f96c284;
constexpr uint16_t kRatingEntries[] = {1,   2,   3,   4,   5,    6,    0x23, 0x25, 7,    8,    9,   0xa,
                                       0xb, 0xc, 0xd, 0xe, 0x11, 0x10, 0xf,  0x12, 0x13, 0x14, 0x15};

// ---- the world -------------------------------------------------------------------------------------------------------

// A text of the callout: as high as it is long, and three wide for each letter where it may change its width.
struct FlowText : TextControl {
    int32_t length = 0;
    FlowText(const std::string &label, uint32_t id) : TextControl(label, id)
    {
        On<4, 1>([this](const uint32_t *a) {
            length = static_cast<int32_t>(std::strlen(Text(a[0])));
            return Log(name + ".SetCaption(" + Text(a[0]) + ")"), 1u;
        });
        On<5, 2>([this](const uint32_t *a) {
            if (a[0] & 0xff) window.width = 3 * length;
            window.height = length;
            return Log(name + ".SizeToText(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")"), 1u;
        });
        On<10, 1>([this](const uint32_t *a) { return Log(name + ".SetTextColor(" + X(a[0]) + ")"), 1u; });
    }
};

// A product with the texts and the price of the catalogue.
struct Article : Product {
    const char *text = "a sofa", *description = "it is a sofa";
    uint32_t price = 120;
    explicit Article(const std::string &label) : Product(label)
    {
        own.table[18] = reinterpret_cast<void *>(&GetNameText);
        own.table[19] = reinterpret_cast<void *>(&GetDescription);
        own.table[20] = reinterpret_cast<void *>(&GetPrice);
    }
    static Article &Of(Face *face) { return *static_cast<Article *>(face->product); }
    static const char *__fastcall GetNameText(Face *face, void *) { return Of(face).text; }
    static const char *__fastcall GetDescription(Face *face, void *) { return Of(face).description; }
    static uint32_t __fastcall GetPrice(Face *face, void *) { return Of(face).price; }
};

struct CalloutParts : MaterialParts {
    Win body{"body", 1}, pointer{"pointer", 2}, oneFrame{"oneFrame", 0x1000}, twoFrame{"twoFrame", 0x2000},
        priceIcon{"priceIcon", 0xb000}, pictureFrame{"pictureFrame", 0x8000}, first{"first", 0x9000}, second{"second", 0xa000},
        unavailable{"unavailable", 0x3001}, available{"available", 0x3002}, holder{"holder", 0x2300};
    FlowText name{"name", 0x3000}, description{"description", 0x4000}, ratings{"ratings", 0x5000}, path{"path", 0x6000},
        price{"price", 0xc000}, packs{"packs", 0x7122a8b5};
    Button collect{"collect", 0x7000};
    Bitmap picture{"picture", 0x8001}, background{"background", 0x2323};
    Obj collections{"collections"}, dialogs{"dialogs"}, dialog{"dialog"}, collection{"collection"}, controller{"controller"},
        family{"family"};
    Obj *collectionsObj = &collections, *dialogsObj = &dialogs, *dialogObj = &dialog, *collectionObj = &collection,
        *controllerObj = &controller, *familyObj = &family;
    Article article{"article"};
    uint32_t colors[2] = {0xff0000, 0x00ff00};
    int32_t ratingValues[23] = {};
    // The parts of the object that can be recoloured: their names and their models', and the materials it wears when new.
    std::string partNames[4] = {"frame", "sofaModel", "cushion", "sofaModel"};
    std::map<std::string, Material *> worn;
    bool isCollectable = true, agrees = true, makesObjects = true;
    std::function<void()> duringDialog = [] {};
    std::function<void(Tested<Description> &)> configure = [](Tested<Description> &) {};

    explicit CalloutParts(InventoryWorld &itsWorld) : MaterialParts(itsWorld)
    {
        world.services[{0x0bd09b0b, 0xebd09b07}] = &world.uiServices;
        world.scripts[kScript] = &world.popup;
        SetUpWindows();
        SetUpServices();
        SetUpTexts();
        article.interfaces[kObject] = &article.object;
        article.selector = &world.Kind(kSofaGuid);
        worn = {{"frame", &Named("lace")}, {"cushion", &Named("wool")}};
        world.watched.push_back(&article.unknown);
    }

    void Place(Win &parent, Win &window, int32_t left, int32_t top, int32_t width, int32_t height, uint32_t shown = 1)
    {
        world.AddWindow(window);
        parent.children.push_back(&window);
        Size(window, left, top, width, height, shown);
    }
    void Place(Win &parent, Control &control, int32_t left, int32_t top, int32_t width, int32_t height, uint32_t shown = 1)
    {
        world.AddControl(control);
        parent.children.push_back(&control);
        Size(control.window, left, top, width, height, shown);
    }
    static void Size(Win &window, int32_t left, int32_t top, int32_t width, int32_t height, uint32_t shown)
    {
        window.left = left, window.top = top, window.width = width, window.height = height, window.flags = shown;
        const int32_t screen[] = {left + 1000, top + 1000, left + width + 1000, top + height + 1000};
        std::copy(screen, screen + 4, window.screen);
        KeepState(window);
    }
    void SetUpWindows()
    {
        Win &popup = world.popup;
        KeepState(popup);
        popup.height = 90;
        popup.width = 320;
        Place(popup, body, 0, 0, 300, 80);
        Place(popup, pointer, 100, 80, 20, 12);
        Place(popup, oneFrame, 250, 3, 30, 27);
        Place(popup, twoFrame, 250, 4, 30, 71);
        Place(popup, name, 9, 7, 180, 10);
        Place(name.window, unavailable, 0, 0, 1, 1);
        Place(name.window, available, 0, 0, 1, 1);
        Place(popup, description, 9, 20, 180, 10);
        Place(popup, packs, 9, 30, 180, 10);
        Place(popup, ratings, 9, 40, 180, 10);
        Place(popup, path, 9, 60, 180, 10);
        Place(popup, price, 230, 7, 60, 11, 0);
        Place(popup, priceIcon, 215, 8, 10, 10, 0);
        Place(popup, collect, 270, 50, 25, 24);
        Place(popup, pictureFrame, 330, 5, 90, 31);
        Place(pictureFrame, picture, 2, 2, 64, 48);
        Place(popup, first, 9, 40, 180, 46, 0);
        Place(popup, second, 9, 60, 180, 47, 0);
        Place(second, holder, 0, 0, 180, 47);
        Place(holder, background, 0, 0, 180, 47);
        unavailable.Get<116>(colors[0]);
        available.Get<116>(colors[1]);
        for (Win *window : {&first, &second}) window->On<100, 0>([this](const uint32_t *) { return U(&world.popup); });
        // The catalogs' news reach the callout.
        popup.On<3, 1>([this](const uint32_t *a) {
            Log("popup told " + X(reinterpret_cast<const uint32_t *>(a[0])[1]));
            return CallSlot<bool>(world.popup.proc, 3, &world.popup, a[0]) ? 1u : 0u;
        });
    }
    void SetUpServices()
    {
        world.uiServices.GetObj<5>(dialogsObj);
        world.uiServices.GetObj<9>(collectionsObj);
        dialogs.GetObj<18>(dialogObj);
        dialog.On<4, 1>([this](const uint32_t *a) {
            Log("dialog.Run(" + ItemText(a[0]) + ")");
            duringDialog();
            return Low8(agrees);
        });
        dialog.On<5, 1>([](const uint32_t *a) { return Log("dialog.SetTypeMask(" + X(a[0]) + ")"), 0u; });
        dialog.GetObj<7>(collectionObj);
        collections.On<18, 2>([](const uint32_t *a) {
            return Log("AddItemToCollection(" + NameOf(a[0]) + "," + ItemText(a[1]) + ")"), Low8(true);
        });
        collections.On<22, 2>([this](const uint32_t *a) {
            const uint32_t item[] = {kObject, 1, 0x1234, 0};
            Log("item of " + reinterpret_cast<Product::Face *>(a[0])->product->name);
            if (isCollectable) std::memcpy(reinterpret_cast<void *>(a[1]), item, sizeof item);
            return Low8(isCollectable);
        });
        world.globals.GetObj<23>(controllerObj);
        controller.GetObj<14>(familyObj);
        family.On<74, 1>([](const uint32_t *a) { return a[0] - 7; });
        world.objects.On<16, 4>([this](const uint32_t *a) { return CreateObject(a); });
        world.objects.On<17, 1>([](const uint32_t *a) { return Log("DeleteObject(" + N(a[0] & 0xffff) + ")"), 0u; });
        world.messages.On<4, 2>([](const uint32_t *a) {
            auto *const message = reinterpret_cast<cRZMessage2Standard *>(a[0]);
            Log("posted " + X(message->GetType()) + " " + NameOf(U(message->GetVoid1())) + " " +
                NameOf(U(message->GetVoid2())) + " " + N(a[1] & 0xff));
            return 1u;
        });
        for (const Obj *object : {&collections, &dialogs, &dialog, &collection, &controller, &family})
            world.watched.push_back(object);

        Selector &sofa = world.Kind(kSofaGuid);
        sofa.On<56, 1>([this](const uint32_t *a) {
            if (a[0] >= std::size(ratingValues)) std::abort();
            return static_cast<uint32_t>(ratingValues[a[0]]);
        });
    }
    static std::string ItemText(uint32_t item)
    {
        const auto *word = reinterpret_cast<const uint32_t *>(item);
        return X(word[0]) + " " + X(word[1]) + " " + X(word[2]) + " " + X(word[3]);
    }
    uint32_t CreateObject(const uint32_t *a)
    {
        Log("CreateObject(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[3]) + ")");
        if (!makesObjects) return Low16(0);
        difftest::NotCounted quiet;
        Item &item = world.AddObject("new " + NameOf(a[0]), world.nextId++, reinterpret_cast<Selector *>(a[0]));
        item.wide[292] = reinterpret_cast<void *>(&Obj::Entry<292, std::make_index_sequence<1>>::F);
        item.on[292] = [this](const uint32_t *words) { return U(Find(worn, std::string(Text(words[0])))); };
        return Low16(item.id);
    }
    void SetUpTexts()
    {
        for (uint32_t i = 0; i < std::size(kRatingEntries); ++i) {
            const uint16_t entry = kRatingEntries[i];
            if (i == 6 || i == 7) world.Text_(kUITextGroup, 0x82, entry, "value " + N(entry));
            else world.Text_(kTextGroup, 0xa0, entry, "the rating " + N(entry) + " is %d");
        }
        world.Text_(kUITextGroup, 0x91, 0x24, "a note on rewards");
        for (uint16_t pack = 1; pack <= 32; ++pack) world.Text_(kTextGroup, 1, pack, "pack" + N(pack));
    }
    static void Remove(Win &parent, const Obj &child)
    {
        auto &children = parent.children;
        children.erase(std::remove(children.begin(), children.end(), &child), children.end());
    }
    void Remove(const Obj &child) { Remove(world.popup, child); }
    Selector &Sofa() { return world.Kind(kSofaGuid); }
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

CalloutParts *gParts = nullptr;

void __cdecl StandPartNames(cIGZUnknown *object, cRZString *first, cRZString *firstModel, cRZString *second,
                            cRZString *secondModel)
{
    Log("parts of " + NameOf(U(object)));
    cRZString *const texts[] = {first, firstModel, second, secondModel};
    for (int i = 0; i < 4; ++i) reinterpret_cast<cIGZString *>(texts[i])->Copy(cRZString(gParts->partNames[i]));
}
int32_t __cdecl StandBusinessPrice(int32_t price)
{
    Log("business price of " + N(price));
    return price * 10;
}
cIGZCOM *__cdecl StandCalloutCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        if (a[0] != 0x46df45e7) return CallSlot<uint32_t>(StandCOM(), 3, a[0], a[1], a[2]);
        auto *const message = new cRZMessage2Standard;
        void *face = nullptr;
        const bool found = message->QueryInterface(a[1], &face);
        *reinterpret_cast<uint32_t *>(a[2]) = U(face);
        return Low8(found);
    });
    return com.As<cIGZCOM>();
}

struct CalloutStands : MaterialStands {
    shape::StandIn partNames{0x3aaec0, &DesignMode::GetPortalDesignModeNames, &StandPartNames};
    shape::StandIn calloutCOM{0x1ae18d, &GZCOM, &StandCalloutCOM};
};
struct ShownCalloutStands : CalloutStands {
    shape::StandIn businessPrice{0x54ccb0, &PriceForLotBusiness, &StandBusinessPrice};
};

// ---- the scenarios ---------------------------------------------------------------------------------------------------

using CalloutTweak = std::function<void(CalloutParts &)>;
struct CalloutVariant {
    std::string name;
    CalloutTweak tweak;
};
const CalloutTweak kAsScripted = [](CalloutParts &) {};

void LogCallout(Tested<Description> &callout)
{
    const auto &avoid = callout->mAvoidRect;
    Log("callout: " + Names({callout->mWindow.mObject, callout->mSelector.Get()}) + ", product " +
        N(callout->mProduct.Get() != nullptr) + ", available " + N(callout->mAvailable) + ", item " +
        CalloutParts::ItemText(U(&callout->mCollectionItem)) + ", beside " + N(avoid.left) + "," + N(avoid.top) + "," +
        N(avoid.right) + "," + N(avoid.bottom) + ", hides itself " + N(callout->mAutoHide));
}
void SetProduct(Tested<Description> &callout, CalloutParts &parts, bool available)
{
    callout.CallFace<void>(kDescriptionFace, 4, &parts.article.own, Low8(available));
    LogCallout(callout);
}
void Send(Tested<Description> &callout, CalloutParts &parts, uint32_t param1, uint32_t param2)
{
    Log("-- command " + X(param1) + " " + X(param2));
    WindowMessage message = Message(WindowMessage::kCommand, param1, param2);
    Log("answer " + N(callout.Call<bool>(3, &parts.world.popup, &message)));
    LogCallout(callout);
}
// The player clicks a material of a catalog.
void ClickMaterial(Tested<Description> &callout, uint32_t catalog, uint32_t index)
{
    if (!callout->mCatalogs[catalog]) return;
    auto *const grid = static_cast<MaterialCatalog *>(callout->mCatalogs[catalog].Get());
    Log("-- material " + N(static_cast<int32_t>(index)) + " of the catalog " + N(static_cast<int32_t>(catalog)));
    WindowMessage message = Message(WindowMessage::kCommand, kThumbnailClicked, index);
    CallSlot<bool>(grid, 3, grid->mWindow.Get(), &message);
}

// Loads the callout, describes the product in it, uses it and lets it go.
void ShowProduct(Tested<Description> &callout, CalloutParts &parts)
{
    Log("loaded " + N(callout.CallFace<bool>(kPopupFace, 3)) + " from " + X(callout.Call<uint32_t>(25)));
    if (callout->mWindow.mObject) Log("least height " + N(static_cast<int32_t>(callout->mMinHeight)));
    callout.Call<void>(26); // nothing to show
    parts.configure(callout);
    SetProduct(callout, parts, true);
    callout.Call<void>(26);
    LogCallout(callout);
    if (callout->mWindow.mObject) {
        callout.Call<void>(28);
        LogCallout(callout);
        ClickMaterial(callout, 0, 0);
        ClickMaterial(callout, 1, 1);
        ClickMaterial(callout, 0, 99);
        Send(callout, parts, kSelectionChanged, 0);
        Send(callout, parts, kPictureRemoved, 0);
    }
    SetProduct(callout, parts, false);
    callout.CallFace<void>(kPopupFace, 6); // shown, which fills it again
    callout.CallFace<void>(kPopupFace, 5); // hidden
    LogCallout(callout);
    SetProduct(callout, parts, true);
    gLogReleases = true;
    Log("gone " + N(callout.CallFace<bool>(kPopupFace, 4)));
    gLogReleases = false;
    LogCallout(callout);
    callout.Call<void>(26); // no window
}

template <class Scenario>
void CompareCallouts(difftest::Context &ctx, const std::string &what, const std::string &expected, const CalloutTweak &tweak,
                     Scenario scenario)
{
    std::unique_ptr<CalloutParts> parts;
    const Tweak build = [&](InventoryWorld &world) {
        parts = std::make_unique<CalloutParts>(world);
        gParts = parts.get();
        tweak(*parts);
    };
    CompareRoutes<Description>(ctx, what, expected, build,
                               [&](Tested<Description> &callout, InventoryWorld &) { scenario(callout, *parts); }, kScript);
}
void CompareShown(difftest::Context &ctx, const std::string &group, const std::vector<CalloutVariant> &variants)
{
    for (const CalloutVariant &variant : variants)
        CompareCallouts(ctx, group + ", " + variant.name, "loaded", variant.tweak, &ShowProduct);
}

} // namespace

DIFF_TEST(TSWinProcProductDescriptionPopup_Lifetime, 0x78144e) // and 0x781503, 0x7815a3, 0x783110
{
    CalloutStands stands;
    CheckInterfaces<Description>(ctx, "description", {cITSWinProcProductDescriptionPopup::kIID, cITSWinProcPopup::kIID}, kScript);
    const auto fill = [](Description &callout, World &world) {
        Fill(world, callout.mCatalogs[0], "catalog0");
        Fill(world, callout.mCatalogs[1], "catalog1");
        Fill(world, callout.mSelector, "selector");
        callout.mProduct.Assign(&static_cast<InventoryWorld &>(world).AddProduct("product").own);
        for (cRZString &text : callout.mRatingTexts) text = "a text too long for the string's own buffer";
    };
    CheckDeleting<Description>(ctx, "description", fill);
    CheckLifetime<Description>(ctx, "description", fill, [](const Description &callout) {
        Log("script " + X(callout.mScriptInstance) + ", " + N(callout.mIsForCommunityLot) +
            N(callout.mUsesBusinessPrice) +
            N(callout.mHasPrice) + ", price " + N(callout.mPrice) + ", item " +
            CalloutParts::ItemText(U(&callout.mCollectionItem)) + ", " +
            Names({callout.mCatalogs[0].Get(), callout.mCatalogs[1].Get(), callout.mSelector.Get()}) + ", product " +
            N(callout.mProduct.Get() != nullptr));
        for (const cRZString &text : callout.mRatingTexts) Log("text '" + std::string(text.ToChar()) + "'");
    }, 0x2468);
}

// 0x783287, 0x7832a4, 0x783279, 0x7818cb, and the bodies shared with other classes: 0x5d723b, 0x1520c0, 0x24bde0
DIFF_TEST(TSWinProcProductDescriptionPopup_Setters, 0x783287)
{
    CalloutStands stands;
    CompareCallouts(ctx, "the callout's own face", "the popup", kAsScripted, [](Tested<Description> &callout, CalloutParts &parts) {
        auto *const face = callout.CallFace<uint8_t *>(kDescriptionFace, 3);
        Log(face == reinterpret_cast<uint8_t *>(callout.get()) + kPopupFace ? "the popup" : "another");
        const auto fields = [&] {
            Log("flags " + N(callout->mIsForCommunityLot) + N(callout->mAvailable) + N(callout->mUsesBusinessPrice) +
                N(callout->mHasPrice) + ", price " + N(callout->mPrice) + ", refs " + N(parts.article.unknown.refs));
        };
        for (bool value : {true, false}) {
            callout.CallFace<void>(kDescriptionFace, 5, Low8(value));
            fields();
            callout.CallFace<void>(kDescriptionFace, 6, Low8(value));
            fields();
            callout.CallFace<void>(kDescriptionFace, 4, &parts.article.own, Low8(value));
            fields();
        }
        for (int32_t price : {5, -6}) {
            callout.CallFace<void>(kDescriptionFace, 7, price);
            fields();
        }
        callout.Call<void>(27); // hidden: the product is let go
        fields();
        callout.CallFace<void>(kDescriptionFace, 4, static_cast<void *>(nullptr), Low8(true));
        fields();
    });
}

DIFF_TEST(TSWinProcProductDescriptionPopup_Object, 0x7818d9) // and 0x7834e6, 0x783d27, 0x783163, 0x7832ae, 0x781692
{
    ShownCalloutStands stands;
    using Pictures = InventoryWorld::Pictures;
    CompareShown(ctx, "callout of an object",
                 {
                     {"as scripted", kAsScripted},
                     {"with pictures of scenes", [](CalloutParts &p) { p.world.pictures = Pictures::kScene; }},
                     {"without pictures", [](CalloutParts &p) { p.world.pictures = Pictures::kNone; }},
                     {"without the picture service", [](CalloutParts &p) { p.world.havePictureService = false; }},
                     {"without the UI's services", [](CalloutParts &p) {
                          p.world.services.erase({0x0bd09b0b, 0xebd09b07});
                          p.world.cells.Set(0x10cc2a0, nullptr);
                      }},
                     {"without a stored picture", [](CalloutParts &p) { p.haveStoredPicture = false; }},
                     {"without the message server", [](CalloutParts &p) { p.world.cells.Set(0x10f519c, nullptr); }},
                     {"without texts", [](CalloutParts &p) { p.article.text = p.article.description = nullptr; }},
                     {"with empty texts", [](CalloutParts &p) { p.article.text = p.article.description = ""; }},
                     {"without the script", [](CalloutParts &p) { p.world.scriptsLoad = false; }},
                 });
    // Without each of its windows, alone and with others that the code asks about together.
    using Window = std::function<const Obj &(CalloutParts &)>;
    const std::pair<const char *, Window> windows[] = {
        {"one frame", [](CalloutParts &p) -> const Obj & { return p.oneFrame; }},
        {"two frames", [](CalloutParts &p) -> const Obj & { return p.twoFrame; }},
        {"name", [](CalloutParts &p) -> const Obj & { return p.name; }},
        {"description", [](CalloutParts &p) -> const Obj & { return p.description; }},
        {"packs", [](CalloutParts &p) -> const Obj & { return p.packs; }},
        {"ratings", [](CalloutParts &p) -> const Obj & { return p.ratings; }},
        {"path", [](CalloutParts &p) -> const Obj & { return p.path; }},
        {"price", [](CalloutParts &p) -> const Obj & { return p.price; }},
        {"price icon", [](CalloutParts &p) -> const Obj & { return p.priceIcon; }},
        {"collection button", [](CalloutParts &p) -> const Obj & { return p.collect; }},
        {"picture frame", [](CalloutParts &p) -> const Obj & { return p.pictureFrame; }},
        {"first materials", [](CalloutParts &p) -> const Obj & { return p.first; }},
        {"second materials", [](CalloutParts &p) -> const Obj & { return p.second; }},
        {"pointer", [](CalloutParts &p) -> const Obj & { return p.pointer; }},
    };
    for (const auto &window : windows) {
        CompareShown(ctx, std::string("callout without the ") + window.first,
                     {{"alone", [&](CalloutParts &p) { p.Remove(window.second(p)); }},
                      {"and without a name", [&](CalloutParts &p) { p.Remove(window.second(p)), p.Remove(p.name); }},
                      {"and without materials", [&](CalloutParts &p) {
                           p.Remove(window.second(p));
                           p.partNames[0] = p.partNames[2] = "";
                       }}});
    }
    CompareShown(ctx, "callout",
                 {{"without a picture", [](CalloutParts &p) { p.Remove(p.pictureFrame, p.picture); }},
                  {"without the name's colours", [](CalloutParts &p) { p.name.window.children.clear(); }},
                  {"without a background", [](CalloutParts &p) { p.Remove(p.holder, p.background); }},
                  {"without a price or an icon", [](CalloutParts &p) { p.Remove(p.price), p.Remove(p.priceIcon); }}});
}

DIFF_TEST(TSWinProcProductDescriptionPopup_Prices, 0x7818d9) // and 0x7832a4, 0x783279
{
    ShownCalloutStands stands;
    const auto set = [](uint32_t price, bool business, bool own, int32_t ownPrice) {
        return [=](CalloutParts &p) {
            p.article.price = price;
            p.configure = [=](Tested<Description> &callout) {
                callout.CallFace<void>(kDescriptionFace, 6, Low8(business));
                if (own) callout.CallFace<void>(kDescriptionFace, 7, ownPrice);
            };
        };
    };
    // The family takes 7 off.
    const CalloutVariant prices[] = {
        {"a price", set(120, false, false, 0)},
        {"no price", set(7, false, false, 0)},
        {"a price of one", set(8, false, false, 0)},
        {"a negative price", set(6, false, false, 0)},
        {"a business", set(120, true, false, 0)},
        {"a business and a price of one", set(1, true, false, 0)},
        {"a business and no price", set(0, true, false, 0)},
        {"a business and a negative price", set(0xfffffffb, true, false, 0)},
        {"a price of its own", set(120, false, true, 33)},
        {"a price of its own in a business", set(120, true, true, 33)},
        {"no price of its own", set(120, true, true, 0)},
    };
    const CalloutVariant places[] = {
        {"as scripted", kAsScripted},
        {"without a price window", [](CalloutParts &p) { p.Remove(p.price); }},
        {"without an icon", [](CalloutParts &p) { p.Remove(p.priceIcon); }},
        {"for a career reward", [](CalloutParts &p) { p.Sofa().definition.fields[0x28] = 0x800; }},
        {"for a career reward without a price window", [](CalloutParts &p) {
             p.Sofa().definition.fields[0x28] = 0x800;
             p.Remove(p.price);
         }},
        {"for a career reward without an icon", [](CalloutParts &p) {
             p.Sofa().definition.fields[0x28] = 0x800;
             p.Remove(p.priceIcon);
         }},
        {"without a family", [](CalloutParts &p) { p.familyObj = nullptr; }},
        {"without a controller", [](CalloutParts &p) { p.controllerObj = nullptr; }},
    };
    for (const CalloutVariant &price : prices) {
        for (const CalloutVariant &place : places) {
            CompareCallouts(ctx, "callout with " + price.name + " " + place.name, "loaded",
                            [&](CalloutParts &p) { price.tweak(p), place.tweak(p); }, &ShowProduct);
        }
    }
}

DIFF_TEST(TSWinProcProductDescriptionPopup_Ratings, 0x7818d9) // and 0x781692
{
    ShownCalloutStands stands;
    const auto rate = [](std::map<int, int32_t> values, int32_t sorts) {
        return [=](CalloutParts &p) {
            for (const auto &value : values) p.ratingValues[value.first] = value.second;
            p.Sofa().definition.fields[0x28] = sorts;
        };
    };
    CompareShown(ctx, "callout with",
                 {{"no ratings", kAsScripted},
                  {"the first", rate({{0, 3}}, 0)},
                  {"the last", rate({{22, 3}}, 0)},
                  {"those with a value", rate({{6, 40}, {7, -41}}, 0)},
                  {"those beside them", rate({{5, 1}, {8, 2}}, 0)},
                  {"an aspiration reward", rate({}, 0x400)},
                  {"an aspiration reward with ratings", rate({{0, 1}, {6, 2}, {9, 3}}, 0xc00)},
                  {"all of them", [](CalloutParts &p) {
                       for (int32_t i = 0; i < 23; ++i) p.ratingValues[i] = i + 1;
                   }}});

    const auto packs = [](int32_t mask, bool shown) {
        return [=](CalloutParts &p) {
            p.flags["showCatalogEPFlags"] = shown;
            p.Sofa().definition.fields[0xd2] = mask;
        };
    };
    CompareShown(ctx, "callout with the packs",
                 {{"none", packs(0, true)},
                  {"the first", packs(1, true)},
                  {"some", packs(0x2a, true)},
                  {"all", packs(-1, true)},
                  {"the last", packs(static_cast<int32_t>(0x80000000), true)},
                  {"not shown", packs(3, false)},
                  {"without an object", [=](CalloutParts &p) {
                       packs(3, true)(p);
                       p.article.selector = nullptr;
                   }}});
}

DIFF_TEST(TSWinProcProductDescriptionPopup_Materials, 0x7818d9) // and 0x783163, 0x7832ae, 0x783c05
{
    ShownCalloutStands stands;
    const auto named = [](std::string first, std::string firstModel, std::string second, std::string secondModel) {
        return [=](CalloutParts &p) {
            const std::string names[] = {first, firstModel, second, secondModel};
            std::copy(names, names + 4, p.partNames);
        };
    };
    const auto many = [](int count) {
        return [count](CalloutParts &p) {
            for (int i = 0; i < count; ++i) p.AddMaterial("extra" + N(i), "sofaModel", i % 5 == 4 ? "cushion" : "frame");
        };
    };
    CompareShown(ctx, "callout with materials",
                 {
                     {"of both parts", kAsScripted},
                     {"of the first part", named("frame", "sofaModel", "", "")},
                     {"of the second part", named("", "", "cushion", "sofaModel")},
                     {"of the second part alone", named("legs", "sofaModel", "cushion", "sofaModel")},
                     {"of neither part", named("", "", "", "")},
                     {"by the object's id", named("frame", "", "cushion", "")},
                     {"the longer list second", named("cushion", "sofaModel", "frame", "sofaModel")},
                     {"of a part with one", named("frame", "bedModel", "frame", "bedModel")},
                     {"and one more", many(1)},
                     {"and two more", many(2)},
                     {"and three more", many(3)},
                     {"and four more", many(4)},
                     {"and many more", many(20)},
                     {"that it doesn't wear", [](CalloutParts &p) { p.worn.clear(); }},
                     {"and wears the first ones", [](CalloutParts &p) {
                          p.worn = {{"frame", &p.Named("oak")}, {"cushion", &p.Named("felt")}};
                      }},
                     {"without the object", [](CalloutParts &p) { p.makesObjects = false; }},
                     {"without the simulation", [](CalloutParts &p) { p.world.cells.Set(0x10cc290, nullptr); }},
                     {"without objects", [](CalloutParts &p) { p.world.objectsObj = nullptr; }},
                     {"with the windows shown before", [](CalloutParts &p) { p.first.flags = p.second.flags = 1; }},
                     {"without texts above", [](CalloutParts &p) {
                          p.Remove(p.name), p.Remove(p.description);
                          p.article.price = 3;
                      }},
                     {"without cells", [](CalloutParts &p) { p.world.cellCount = 0; }},
                 });
}

DIFF_TEST(TSWinProcProductDescriptionPopup_Collections, 0x7815c5) // and 0x783bc5, 0x783c05, 0x7818d9
{
    ShownCalloutStands stands;
    const auto plain = [](int32_t height) {
        return [height](CalloutParts &p) {
            p.partNames[0] = p.partNames[2] = "";
            p.world.popup.height = height;
        };
    };
    std::vector<CalloutVariant> variants = {
        {"as scripted", kAsScripted},
        {"for a product that is not collected", [](CalloutParts &p) { p.isCollectable = false; }},
        {"when cancelled", [](CalloutParts &p) { p.agrees = false; }},
        {"without a collection", [](CalloutParts &p) { p.collectionObj = nullptr; }},
        {"without the collections", [](CalloutParts &p) { p.collectionsObj = nullptr; }},
        {"without the dialog", [](CalloutParts &p) { p.dialogObj = nullptr; }},
        {"without the dialogs", [](CalloutParts &p) { p.dialogsObj = nullptr; }},
        {"without the UI's services", [](CalloutParts &p) {
             p.world.services.erase({0x0bd09b0b, 0xebd09b07});
             p.world.cells.Set(0x10cc2a0, nullptr);
         }},
        {"without the button", [](CalloutParts &p) { p.Remove(p.collect); }},
        {"without materials or a description", [=](CalloutParts &p) { plain(90)(p), p.Remove(p.description); }},
    };
    // From too little space below the description to enough.
    for (int32_t height : {60, 80, 85, 90, 95, 96, 97, 98, 99, 100, 120, 400})
        variants.push_back({"without materials, " + N(height) + " high", plain(height)});
    static const std::string longText(90, 'd');
    for (size_t length : {30, 31, 32, 33, 34, 60, 90}) {
        variants.push_back({"without materials, with a description of " + N(static_cast<int32_t>(length)), [=](CalloutParts &p) {
                                plain(90)(p);
                                p.article.description = longText.c_str() + longText.size() - length;
                            }});
    }
    for (bool flag : {false, true}) {
        for (const CalloutVariant &variant : variants) {
            CompareCallouts(ctx, "collections " + variant.name + ", flag " + N(flag), "loaded", variant.tweak,
                            [flag](Tested<Description> &callout, CalloutParts &parts) {
                                Log("loaded " + N(callout.CallFace<bool>(kPopupFace, 3)));
                                parts.duringDialog = [&] { LogCallout(callout); };
                                callout.CallFace<void>(kDescriptionFace, 5, Low8(flag));
                                SetProduct(callout, parts, true);
                                callout.Call<void>(26);
                                LogCallout(callout);
                                for (uint32_t button : {0x7000u, 0x7001u, 0u}) Send(callout, parts, kButtonClicked, button);
                                Send(callout, parts, kButtonClicked + 1, 0x7000);
                                callout.CallFace<bool>(kPopupFace, 4);
                            });
        }
    }
}

// Products that sell something else than an object, and where they come from.
DIFF_TEST(TSWinProcProductDescriptionPopup_Products, 0x7818d9)
{
    ShownCalloutStands stands;
    const auto path = [](const char *text) {
        return [text](CalloutParts &p) { static_cast<FileRef *>(p.Sofa().file)->path = text; };
    };
    const auto noObject = [](CalloutParts &p) { p.article.interfaces.erase(kObject); };
    const auto fireplace = [=](const char *object) {
        return [=](CalloutParts &p) {
            noObject(p);
            p.article.interfaces[kFireplace] = &p.article.fireplace;
            p.article.objectName = object;
            p.article.fileName = "fireplaces.txt";
        };
    };
    std::vector<CalloutVariant> variants = {
        {"a plain product", noObject},
        {"a plain product with a file", [=](CalloutParts &p) { noObject(p), p.article.fileName = "walls.txt"; }},
        {"a plain product with an empty file name", [=](CalloutParts &p) { noObject(p), p.article.fileName = ""; }},
        {"an object's without the object", [](CalloutParts &p) { p.article.selector = nullptr, p.article.fileName = "a"; }},
        {"a product that gives no fireplace's face", [=](CalloutParts &p) {
             fireplace("sofa")(p);
             p.article.interfaces.erase(kFireplace);
             p.article.claimed = kFireplace;
         }},
        {"a fireplace", fireplace("sofa")},
        {"a fireplace nobody knows", fireplace("tableKind")},
        {"a fireplace without a name", fireplace(nullptr)},
        {"a fireplace with an empty name", [=](CalloutParts &p) {
             fireplace("")(p);
             p.world.byName[""] = &p.Sofa();
         }},
        {"a fireplace without definitions", [=](CalloutParts &p) { fireplace("sofa")(p), p.world.definitionsObj = nullptr; }},
        {"an object without a package", [](CalloutParts &p) { p.Sofa().file = nullptr; }},
    };
    for (const char *text : {"", "one", "one+", "+", "one+two", "one+two+three", "one+two+", "one++", "one++two", "+one+two+three",
                             "one+two++three+four", "+++", "a very long folder name+another very long folder name+file.package"})
        variants.push_back({"path '" + std::string(text) + "'", path(text)});
    for (bool isShown : {true, false}) {
        for (const CalloutVariant &variant : variants) {
            CompareCallouts(ctx, "callout of " + variant.name + ", path shown " + N(isShown), "loaded", [&](CalloutParts &p) {
                p.flags["showObjectPath"] = isShown;
                variant.tweak(p);
            }, &ShowProduct);
        }
    }
}

// ---- the price -------------------------------------------------------------------------------------------------------

namespace {

struct Business : Obj {
    BusinessSummary summary;
    Business() : Obj("business")
    {
        On<17, 0>([this](const uint32_t *) { return U(&summary); });
    }
};
Business *gBusiness = nullptr;
bool __cdecl StandLotBusiness(cITSBusinessInfo **out, uint32_t lotNumber)
{
    Log("business of " + N(static_cast<int32_t>(lotNumber)));
    if (gBusiness) {
        ++gBusiness->refs;
        *out = gBusiness->As<cITSBusinessInfo>();
    }
    return gBusiness != nullptr;
}

} // namespace

DIFF_TEST(GetPriceAtCurrentBusiness, 0x54ccb0)
{
    MaterialStands stands;
    shape::StandIn lotBusiness{0x54c930, &GetLotBusinessInfo, &StandLotBusiness};
    const auto original = ctx.Original<int32_t(__cdecl *)(int32_t)>(0x54ccb0);
    InventoryWorld world(ctx);
    Obj controller("controller"), lotInfo("lotInfo");
    int32_t lotNumber = 31;
    controller.On<10, 0>([&](const uint32_t *) { return U(&lotInfo); });
    lotInfo.Get<18>(lotNumber);
    Obj *controllerObj = &controller;
    world.globals.GetObj<23>(controllerObj);
    Business business;
    const auto check = [&](int32_t price, const std::string &what) {
        gLog.clear();
        world.cells.Set(0x10cc2a8, nullptr); // the controller, looked up once
        const int32_t expected = original(price);
        const auto expectedLog = gLog;
        gLog.clear();
        world.cells.Set(0x10cc2a8, nullptr);
        Expect(ctx, static_cast<uint32_t>(expected), static_cast<uint32_t>(PriceForLotBusiness(price)),
               "price " + N(price) + ", " + what);
        SameLogs(ctx, "price " + N(price) + ", " + what, expectedLog, gLog);
        Expect(ctx, 0, static_cast<uint32_t>(business.refs), what + ": references to the business");
        return expected;
    };
    const int32_t prices[] = {1, 2, 3, 5, 10, 99, 100, 101, 1001, 60000, 0, -4};
    for (int32_t price : prices) check(price, "no business");
    controllerObj = nullptr;
    for (int32_t price : prices) check(price, "no controller");
    controllerObj = &controller;
    gBusiness = &business;
    for (float factor : {1.f, 0.5f, 1.5f, 0.75f, 2.f, 0.1f, 0.f, 0.005f, 1.35f}) {
        business.summary.mWholesaleMultiplier = factor;
        for (int32_t price : prices) check(price, "factor " + std::to_string(factor));
    }
    std::mt19937 random(0x54ccb0);
    for (int i = 0; i < 4000; ++i) {
        business.summary.mWholesaleMultiplier = std::uniform_real_distribution<float>(0.f, 4.f)(random);
        check(std::uniform_int_distribution<int32_t>(0, 1000000)(random),
              "factor " + std::to_string(business.summary.mWholesaleMultiplier));
    }
    business.summary.mWholesaleMultiplier = 0.5f; // a half goes to the even neighbour
    Expect(ctx, 2, static_cast<uint32_t>(check(5, "half")), "2.5");
    Expect(ctx, 4, static_cast<uint32_t>(check(7, "half")), "3.5");
    gBusiness = nullptr;
}
