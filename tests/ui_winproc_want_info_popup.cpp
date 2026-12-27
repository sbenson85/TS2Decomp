// Differential tests for the callout of the wants and fears panel (docs/subsystems/ui-game.md, "The rewards catalogs"):
//   - cTSWinProcWantInfoPopup (0xc0 bytes, vtable 0xde68c0, +8 0xde6940, +0x90 0xde6998)
//
// The world is the inventory panel's (tests/ui_inventory_fx.h) with a want, a Sim that may have boundless influence, and
// the callout's window. The layout of the base class (0x74904d) has tests of its own; a line of the log stands for it.
//
// Narrowings:
//   - 0x662a86: a new popup's six measures (+0x98 to +0xac) are not compared: the original leaves them unset (its last
//     store is at 0x662ae0). Where 0x666e44 skips some of them for want of a window (0x666eb1, 0x666eb5, 0x666fc8), both
//     sides start from zeroed memory.
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include "ui/cTSWinProcWantInfoPopup.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace invfx {

using WantPopup = cTSWinProcWantInfoPopup;

template <> const Facts &FactsFor<WantPopup>()
{
    static const Facts facts{WantPopup::kSize, 0x662a86, 0x662c73, true, &cTSWinProcWantInfoPopup_Constructor,
                             {{0, WantPopup::kOriginalVTable, 31},
                              {8, WantPopup::kOriginalPopupVTable, 21},
                              {0x90, WantPopup::kOriginalWantVTable, 7}}};
    return facts;
}

} // namespace invfx

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcWantInfoPopup+0", WantPopup::kOriginalVTable, &WantPopup::OwnVTable},
    {"cTSWinProcWantInfoPopup+8", WantPopup::kOriginalPopupVTable, &WantPopup::OwnPopupVTable},
    {"cTSWinProcWantInfoPopup+144", WantPopup::kOriginalWantVTable, &WantPopup::OwnWantVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPopupFace = 8, kWantFace = 0x90;
constexpr uint32_t kScript = 0x49064904;
constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr int16_t kNeighborId = -7;

// A text of the callout, as high as it is long.
struct Line : TextControl {
    int32_t length = 1;
    Line(const std::string &label, uint32_t id, int32_t top, int32_t height) : TextControl(label, id)
    {
        window.top = top;
        window.height = height;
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
};

struct Want : Obj {
    Obj definition{"definition"};
    std::string description, tip;
    int32_t level = 3, definitionLevel = 1, score = 0, influence = 0;
    Obj *target = nullptr;
    uint32_t icons[2][4] = {{0x856ddbac, 0x11, 0x12, 0x13}, {0x856ddbac, 0x21, 0x22, 0x23}};

    Want(const std::string &label, std::string itsDescription, std::string itsTip)
        : Obj(label), description(std::move(itsDescription)), tip(std::move(itsTip))
    {
        On<6, 4>([this](const uint32_t *a) {
            Log(name + ".FormatDescription(" + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + "," + N(a[3] & 0xff) + ")");
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(description));
            return 0u;
        });
        On<7, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(tip));
            return 0u;
        });
        On<8, 1>([this](const uint32_t *a) { return HandOut(a[0], 0); });
        On<9, 1>([this](const uint32_t *a) { return HandOut(a[0], 1); });
        Get<10>(level);
        On<12, 0>([this](const uint32_t *) { return U(&definition); });
        GetObj<17>(target);
        Get<18>(score);
        Get<19>(influence);
        definition.Get<9>(definitionLevel);
    }
    // A key is returned in the caller's memory.
    uint32_t HandOut(uint32_t out, int icon)
    {
        std::memcpy(reinterpret_cast<void *>(out), icons[icon], sizeof icons[icon]);
        return out;
    }
};

// The callout's window as a script makes it, the want it shows, and the selected Sim.
struct WantParts {
    InventoryWorld &world;
    Win level2Mark{"level2Mark", 0xa001}, tipFrame{"tipFrame", 0xa006}, tipLine{"tipLine", 0xa007},
        footerIcon{"footerIcon", 0xa008}, holder{"holder", 0x77}, body{"body", 0xa0cb}, bodyAlternate{"bodyAlternate", 0xa0ca},
        pointerAbove{"pointerAbove", 0xa01a}, pointerAboveAlternate{"pointerAboveAlternate", 0xa01b},
        pointerBelow{"pointerBelow", 0xa02a};
    Line description{"description", 0xa004, 12, 30}, tip{"tip", 0xa005, 47, 11}, footer{"footer", 0xa009, 71, 9};
    Bitmap picture{"picture", 0xa002}, icon{"icon", 0xa003};
    Buffer pictureShape{"pictureShape", 5, 5}, iconShape{"iconShape", 6, 6}, otherShape{"otherShape", 7, 7};
    Want want{"want", "a want of the Sim that is long enough", "a tip"}, fear{"fear", "short", "another tip, a longer one"};
    Selector thing{"thing", 0x300};
    bool isPortal = false, isPrebuilt = false;
    bool pointsBelow = true, isAlternate = false; // the popup's switches while its window is loaded

    // The selected Sim, whose neighbor's tables may say that it has boundless influence.
    Obj person{"person"}, personObject{"personObject"}, tables{"tables"}, commonSystem{"commonSystem"}, stringPool{"stringPool"};
    Obj *personObj = &person, *tablesObj = &tables, *personInfo = nullptr;
    bool hasEntry = false, isBoundless = false;

    explicit WantParts(InventoryWorld &itsWorld) : world(itsWorld)
    {
        tipFrame.top = 44, tipFrame.height = 40;
        tipLine.top = 63, tipLine.height = 2;
        footerIcon.top = 69;
        body.width = 222, body.height = 111;
        for (Win *window : {&level2Mark, &tipFrame, &tipLine, &footerIcon, &pointerAbove, &pointerAboveAlternate, &pointerBelow,
                            &body, &bodyAlternate}) {
            AddSetSize(*window);
            Place(*window);
        }
        for (Line *line : {&description, &tip, &footer}) {
            world.AddControl(*line);
            world.popup.children.push_back(line);
        }
        Place(holder);
        for (Bitmap *bitmap : {&picture, &icon}) {
            world.AddControl(*bitmap);
            holder.children.push_back(bitmap);
        }
        picture.image = &pictureShape, picture.window.width = 64, picture.window.height = 48;
        icon.image = &iconShape, icon.window.width = 20, icon.window.height = 19;
        world.popup.height = 90;
        AddSetSize(world.popup);
        world.scripts[kScript] = &world.popup;
        world.scripts[WantPopup::kDefaultScript] = &world.popup;

        thing.On<38, 0>([this](const uint32_t *) { return Low8(isPortal); });
        world.thumbnails.On<10, 7>([this](const uint32_t *a) {
            Log("picture of the person " + NameOf(a[0]) + "(" + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," +
                N(a[6] & 0xff) + ")");
            return Picture("person " + NameOf(a[0]), a[1], a[2], a[3], a[4]);
        });
        world.thumbnails.On<29, 8>([this](const uint32_t *a) {
            Log("picture of the object " + NameOf(a[1]) + "(" + N(a[2]) + "," + N(a[3]) + "," + N(a[6] & 0xff) + "," +
                N(static_cast<int32_t>(a[7])) + ")");
            *reinterpret_cast<uint8_t *>(a[0]) = isPrebuilt;
            return Picture("object " + NameOf(a[1]), a[2], a[3], a[4], a[5]);
        });
        SetUpSim();
        world.Text_(kTextGroup, 0x9f, 9, "influence:");
        world.Text_(kTextGroup, 0x9f, 0xc, "points:");
        world.Text_(kTextGroup, 0xd8, 0x3c, "%s times");
        for (const Obj *object :
             {static_cast<Obj *>(&want), static_cast<Obj *>(&fear), &want.definition, static_cast<Obj *>(&thing),
              static_cast<Obj *>(&pictureShape), static_cast<Obj *>(&iconShape), static_cast<Obj *>(&otherShape), &person, &personObject, &tables})
            world.watched.push_back(object);
    }
    uint32_t Picture(const std::string &label, uint32_t width, uint32_t height, uint32_t iid, uint32_t out)
    {
        return world.Picture(world.pictures == InventoryWorld::Pictures::kPackage, label, width, height, iid, out);
    }
    static void AddSetSize(Win &window)
    {
        window.On<62, 2>([&window](const uint32_t *a) {
            window.width = static_cast<int32_t>(a[0]), window.height = static_cast<int32_t>(a[1]);
            Log(window.name + ".SetSize(" + N(window.width) + "," + N(window.height) + ")");
            return 0u;
        });
    }
    void Place(Win &window)
    {
        world.AddWindow(window);
        world.popup.children.push_back(&window);
    }
    void SetUpSim()
    {
        world.objects.On<39, 0>([this](const uint32_t *) { return U(personObj); });
        person.On<10, 2>([](const uint32_t *a) {
            if (a[0] != 0x1f || a[1] != 1) Log("person data " + X(a[0]) + "," + N(a[1]));
            return Low16(static_cast<uint16_t>(kNeighborId));
        });
        person.On<8, 0>([this](const uint32_t *) { return U(&personObject); });
        personObject.GetObj<61>(personInfo);
        InventoryWorld::Record &info = world.Make<InventoryWorld::Record>("personInfo", 0x55u);
        info.values[0xf] = 3;
        personInfo = &info;
        world.AddNeighbor(kNeighborId, 1, "A", "B").On<14, 1>([this](const uint32_t *a) {
            return a[0] == 1 ? U(tablesObj) : 0u;
        });
        tables.On<29, 2>([this](const uint32_t *a) {
            const auto *key = reinterpret_cast<const uint32_t *>(a[1]);
            Log("has entry " + N(a[0]) + ", '" + reinterpret_cast<const char *>(key[1]) + "' of kind " + N(key[0] & 0xff));
            return Low8(hasEntry);
        });
        tables.On<35, 2>([this](const uint32_t *a) {
            Log("entry " + N(a[0]) + ", '" + reinterpret_cast<const char *>(a[1]) + "'");
            return Low8(isBoundless);
        });
        // The pool the key's text is kept in: it answers the text itself.
        commonSystem.On<20, 0>([this](const uint32_t *) { return U(&stringPool); });
        stringPool.On<6, 1>([](const uint32_t *a) { return a[0]; });
        stringPool.On<7, 1>([](const uint32_t *a) {
            return Log("let go of '" + std::string(reinterpret_cast<const char *>(a[0])) + "'"), 0u;
        });
        world.cells.Set(0x10faf64, &commonSystem);
        world.cells.Set(0x10fc59c, &stringPool);
        world.cells.Set(0x10fc5a0, reinterpret_cast<void *>(0x80000000u)); // the original's guard of it: initialised
    }
    InventoryWorld::Record &Info() { return *static_cast<InventoryWorld::Record *>(personInfo); }
    void Remove(const Obj &child)
    {
        for (auto *children : {&world.popup.children, &holder.children})
            children->erase(std::remove(children->begin(), children->end(), &child), children->end());
    }
    void MakeBoundless(int16_t factor)
    {
        hasEntry = isBoundless = true;
        Info().values[0xf] = factor;
    }
};

using WantTweak = std::function<void(WantParts &)>;
struct WantVariant {
    std::string name;
    WantTweak tweak;
};
const WantTweak kNoChange = [](WantParts &) {};

void LogPopup(Tested<WantPopup> &popup)
{
    Log("popup: " + Names({popup->mWindow.mObject, popup->mWant.Get(), popup->mPictureMask.Get(), popup->mIconMask.Get()}) +
        ", switches " + N(popup->mIsPointerBelow) + N(popup->mIsAlternate) + ", height " +
        Count(popup->mMinDescriptionHeight) + ", gaps " + N(popup->mTipGap) + " " + N(popup->mLineGap) + " " +
        N(popup->mFooterGap) + ", margin " + N(popup->mBottomMargin) + ", icon at " + N(popup->mFooterIconOffset) + ", body " +
        X(popup->mBodyControlId) + ", pointer " + X(popup->mPointerControlId) + (popup->mPointerAtBottom ? " below" : " above"));
}
void SetWant(Tested<WantPopup> &popup, Want *want)
{
    popup.CallFace<void>(kWantFace, 4, want);
    LogPopup(popup);
}

// Loads the callout, shows a want and then a fear in it, and lets it go.
void ShowWants(Tested<WantPopup> &popup, WantParts &parts)
{
    popup.Call<void>(30); // no window: nothing to show or to size
    popup.CallFace<void>(kWantFace, 5, Low8(parts.pointsBelow));
    popup.CallFace<void>(kWantFace, 6, Low8(parts.isAlternate));
    Log("loaded " + N(popup.CallFace<bool>(kPopupFace, 3)) + " from " + X(popup.Call<uint32_t>(25)));
    LogPopup(popup);
    popup.Call<void>(26); // no want
    SetWant(popup, &parts.want);
    popup.Call<void>(26);
    popup.CallFace<void>(kPopupFace, 6); // shown, which fills it again
    popup.CallFace<void>(kPopupFace, 5); // hidden, which lets go of the want
    LogPopup(popup);
    parts.picture.image = parts.icon.image = &parts.otherShape; // a shape once found is kept
    SetWant(popup, &parts.fear);
    popup.Call<void>(26);
    for (bool alternate : {true, false}) {
        popup.CallFace<void>(kWantFace, 6, Low8(alternate));
        for (bool below : {false, true}) {
            popup.CallFace<void>(kWantFace, 5, Low8(below));
            Log("-- switches " + N(popup->mIsPointerBelow) + N(popup->mIsAlternate));
            popup.Call<void>(30);
        }
    }
    popup.Call<void>(28);
    Log("gone " + N(popup.CallFace<bool>(kPopupFace, 4)));
    LogPopup(popup);
    SetWant(popup, &parts.want);
    popup.Call<void>(26);
    popup.Call<void>(28);
    popup.Call<void>(27); // told that it is hidden
    LogPopup(popup);
}

void CompareWants(difftest::Context &ctx, const WantVariant &variant, const std::string &expected = "loaded")
{
    std::unique_ptr<WantParts> parts;
    const Tweak build = [&](InventoryWorld &world) {
        parts = std::make_unique<WantParts>(world);
        variant.tweak(*parts);
    };
    CompareRoutes<WantPopup>(
        ctx, "callout " + variant.name, expected, build,
        [&](Tested<WantPopup> &popup, InventoryWorld &) { ShowWants(popup, *parts); }, kScript);
}

} // namespace

DIFF_TEST(TSWinProcWantInfoPopup_Lifetime, 0x662a86) // and 0x662c73, 0x662e36, 0x6646a0, 0x6637e2, 0x46de50
{
    InventoryStands stands;
    CheckInterfaces<WantPopup>(ctx, "WantInfoPopup", {WantPopup::kIID, cITSWinProcPopup::kIID}, kScript);
    const auto fill = [](WantPopup &popup, World &world) {
        Fill(world, popup.mWant, "want");
        Fill(world, popup.mPictureMask, "pictureMask");
        Fill(world, popup.mIconMask, "iconMask");
    };
    CheckDeleting<WantPopup>(ctx, "WantInfoPopup", fill);
    CheckLifetime<WantPopup>(ctx, "WantInfoPopup", fill, [](const WantPopup &popup) {
        Log("script " + X(popup.mScriptInstance) + ", switches " + N(popup.mIsPointerBelow) + N(popup.mIsAlternate) +
            Names({popup.mWant.Get(), popup.mPictureMask.Get(), popup.mIconMask.Get()}));
    }, 0x2468);
    CompareRoutes<WantPopup>(ctx, "WantInfoPopup's own face", "the popup", kAsItIs,
                             [](Tested<WantPopup> &popup, InventoryWorld &) {
        auto *const face = popup.CallFace<uint8_t *>(kWantFace, 3);
        Log(face == reinterpret_cast<uint8_t *>(popup.get()) + kPopupFace ? "the popup" : "another");
        for (uint32_t script : {kScript, 0u, 1u}) {
            popup->mScriptInstance = script;
            Log("script " + X(popup.Call<uint32_t>(25)));
        }
        for (unsigned slot : {5u, 6u}) {
            for (bool value : {true, false}) {
                popup.CallFace<void>(kWantFace, slot, Low8(value));
                Log("switches " + N(popup->mIsPointerBelow) + N(popup->mIsAlternate));
            }
        }
    }, kScript);
}

// What the callout does with its windows, and with the want's pictures.
DIFF_TEST(TSWinProcWantInfoPopup_Windows, 0x666e44) // and 0x663a96, 0x663a88, 0x664738, 0x6658f8, 0x664b77
{
    InventoryStands stands;
    using Pictures = InventoryWorld::Pictures;
    std::vector<WantVariant> variants = {
        {"as it is", kNoChange},
        {"with the pointer above", [](WantParts &p) { p.pointsBelow = false; }},
        {"with the other body", [](WantParts &p) { p.isAlternate = true; }},
        {"with the other body and the pointer above", [](WantParts &p) { p.pointsBelow = false, p.isAlternate = true; }},
        {"of a want of level 2", [](WantParts &p) { p.want.definitionLevel = 2; }},
        {"of a want of level 3", [](WantParts &p) { p.want.definitionLevel = 3; }},
        {"of a want without texts", [](WantParts &p) { p.want.description = p.want.tip = ""; }},
        {"of a want as long as the script's text", [](WantParts &p) { p.want.description = std::string(30, 'x'); }},
        {"of a thing", [](WantParts &p) { p.want.target = &p.thing; }},
        {"of a thing with a picture of its own", [](WantParts &p) {
             p.want.target = &p.thing;
             p.isPrebuilt = true;
         }},
        {"of a person", [](WantParts &p) {
             p.want.target = &p.thing;
             p.isPortal = p.isPrebuilt = true;
         }},
        {"without pictures", [](WantParts &p) { p.world.pictures = Pictures::kNone; }},
        {"of a thing without pictures", [](WantParts &p) {
             p.want.target = &p.thing;
             p.isPrebuilt = true;
             p.world.pictures = Pictures::kNone;
         }},
        {"with an icon it is told it has not", [](WantParts &p) {
             p.world.thumbnails.On<59, 6>([&p](const uint32_t *a) {
                 p.world.Picture(true, "odd icon", a[1], a[2], a[3], a[4]);
                 return Low8(false);
             });
         }},
        {"without the picture service", [](WantParts &p) { p.world.havePictureService = false; }},
        {"without shapes", [](WantParts &p) { p.picture.image = p.icon.image = nullptr; }},
        {"with a high window", [](WantParts &p) { p.world.popup.height = 200; }},
        {"without a window", [](WantParts &p) { p.world.scripts.clear(), p.world.makePanel = nullptr; }},
    };
    const struct {
        const char *name;
        std::function<const Obj &(WantParts &)> window;
    } removed[] = {
        {"level 2 mark", [](WantParts &p) -> const Obj & { return p.level2Mark; }},
        {"description", [](WantParts &p) -> const Obj & { return p.description; }},
        {"tip", [](WantParts &p) -> const Obj & { return p.tip; }},
        {"tip's frame", [](WantParts &p) -> const Obj & { return p.tipFrame; }},
        {"line", [](WantParts &p) -> const Obj & { return p.tipLine; }},
        {"footer", [](WantParts &p) -> const Obj & { return p.footer; }},
        {"footer's icon", [](WantParts &p) -> const Obj & { return p.footerIcon; }},
        {"picture", [](WantParts &p) -> const Obj & { return p.picture; }},
        {"icon", [](WantParts &p) -> const Obj & { return p.icon; }},
        {"body", [](WantParts &p) -> const Obj & { return p.body; }},
        {"other body", [](WantParts &p) -> const Obj & { return p.bodyAlternate; }},
        {"pointer below", [](WantParts &p) -> const Obj & { return p.pointerBelow; }},
        {"pointer above", [](WantParts &p) -> const Obj & { return p.pointerAbove; }},
        {"other pointer above", [](WantParts &p) -> const Obj & { return p.pointerAboveAlternate; }},
        {"holder", [](WantParts &p) -> const Obj & { return p.holder; }},
    };
    for (const auto &one : removed)
        variants.push_back({std::string("without its ") + one.name, [&one](WantParts &p) { p.Remove(one.window(p)); }});
    for (const WantVariant &variant : variants) CompareWants(ctx, variant);
}

// The points and the influence below the description, and what boundless influence adds.
DIFF_TEST(TSWinProcWantInfoPopup_Worth, 0x663a96)
{
    InventoryStands stands;
    for (int32_t score : {0, 1, -1, 500, -2000}) {
        for (int32_t influence : {0, 1, -1, 700}) {
            CompareWants(ctx, {"worth " + N(score) + " and " + N(influence), [=](WantParts &p) {
                                   p.want.score = score, p.want.influence = influence;
                               }}, influence ? "influence:" : score ? "points:" : "description.SetCaption(a want");
        }
    }
    const WantVariant variants[] = {
        {"without boundless influence", kNoChange},
        {"with boundless influence", [](WantParts &p) { p.MakeBoundless(3); }},
        {"with a negative factor", [](WantParts &p) { p.MakeBoundless(-2); }},
        {"with the entry set to no", [](WantParts &p) { p.hasEntry = true; }},
        {"with the entry gone", [](WantParts &p) { p.isBoundless = true; }},
        {"without a selected Sim", [](WantParts &p) { p.MakeBoundless(3), p.personObj = nullptr; }},
        {"without a neighbor", [](WantParts &p) { p.MakeBoundless(3), p.world.neighborById.clear(); }},
        {"without tables", [](WantParts &p) { p.MakeBoundless(3), p.tablesObj = nullptr; }},
        {"without the texts", [](WantParts &p) { p.MakeBoundless(3), p.world.strings.clear(); }},
    };
    for (const WantVariant &variant : variants) {
        for (int32_t influence : {40, -40}) {
            CompareWants(ctx, {variant.name + " " + N(influence), [&](WantParts &p) {
                                   variant.tweak(p);
                                   p.want.influence = influence;
                                   p.want.score = 5;
                               }}, "#" + N(influence));
        }
    }
    CompareWants(ctx, {"with boundless influence and no gain", [](WantParts &p) { p.MakeBoundless(3); }});
    CompareWants(ctx, {"with a boundless gain", [](WantParts &p) {
                           p.MakeBoundless(3);
                           p.want.influence = 40;
                       }}, "+#40(#3 times)");
}
