// Differential tests for what the grid of the build and buy catalogue shows (docs/subsystems/ui-game/inventory-and-catalogs.md,
// "The build and buy catalogue"):
//   - cTSWinProcCatalog's kinds and sorts          (src/ui/cTSWinProcCatalogFill.size.cpp)
//   - what the catalogue asks of its products      (src/ui/CatalogProducts.h)
//   - the types of roof as the catalogue groups them (src/ui/RoofTypes.h)
// tests/ui_winproc_catalog.cpp has the grid itself. The world is tests/ui_winproc_catalog_fx.h's.
//
// Narrowings:
//   - 0x751633, 0x750751, 0x75058e, 0x751408, 0x750670, 0x751556, 0x75081e, 0x750511: the catalogue never holds a null product
//     of these kinds; they ask each for its variant, use, type or subsort at once (0x751691, 0x75078b, 0x7505f2, 0x751448,
//     0x7506ab, 0x7515aa, 0x750872, 0x75054c).
//   - 0x75174a: never with an inventory of the lot but none of the neighbourhood, which it reads through null (0x7517bb).
//   - 0x549bd0: never with null, which it reads through (0x549c08); its callers have looked.
#include "ui_winproc_catalog_fx.h"

#include "ui/RewardProducts.h"
#include "ui/RoofTypes.h"

#include <random>

using namespace invfx;

namespace {

constexpr uint32_t kKinds = 0x48;
constexpr const char *kSubsorts[] = {"brick", "masonry", "siding", "poured",   "paint", "wallpaper", "tile", "paneling",
                                     "other", "stone",   "wood",   "carpet",   "lino",  "all",       "none", "Brick"};

// What there is to compare: how many products the original listed, and how often it had something.
struct Tally {
    uint64_t shown = 0, had = 0;
};

// A catalogue drawn at random: some of every kind, with values on both sides of each filter.
void FillAtRandom(CatalogParts &parts, uint32_t seed)
{
    using namespace catalog_field;
    std::mt19937 rng(seed);
    const auto pick = [&rng](uint32_t count) { return static_cast<uint32_t>(rng() % count); };
    const auto bits = [&](int count) { // a few of the lowest `count`
        return pick(3) == 0 ? 0 : static_cast<int32_t>(rng() & rng() & ((1u << count) - 1));
    };
    const auto common = [&](Article &article) {
        article.isVisible = pick(8) != 0;
        article.isDeprecated = pick(8) == 0;
        article.sortsFirst = pick(4) == 0;
    };
    const auto add = [&](CatalogParts::Articles &list, const std::string &label, int slot, uint32_t values) {
        for (uint32_t i = pick(6); i != 0; --i) common(parts.Add(list, label + Count(list.size()), slot, pick(values)));
    };
    for (uint32_t i = 4 + pick(24); i != 0; --i) {
        Article &object = parts.AddObject(
            "object" + Count(parts.objects.size()),
            {{kRoomSort, bits(4)}, {kFunctionSort, bits(4)}, {kBuildSort, bits(4)}, {kBuildSubsort, bits(13)},
             {kFunctionSubsort, bits(4)}, {kCommunitySort, bits(4)}, {kExcludedLotTypes, bits(6)},
             {kNeedsInventory, pick(4) == 0 ? 1 : 0}, {kGuid, static_cast<int32_t>(0x7000 + pick(4))}});
        common(object);
        if (pick(12) == 0) parts.SetSelector(object, nullptr);
        else if (pick(12) == 0) static_cast<Selector *>(object.selector)->definitionObj = nullptr;
    }
    if (pick(2)) parts.objects.push_back(nullptr);
    std::shuffle(parts.objects.begin(), parts.objects.end(), rng);
    add(parts.walls, "wall", -1, 5);
    add(parts.fences, "fence", 11, 2);
    add(parts.halfWalls, "halfWall", -1, 1);
    add(parts.arches, "arch", -1, 1);
    add(parts.decks, "deck", 12, 5);
    add(parts.stairs, "stairs", -1, 1);
    add(parts.fireplaces, "fireplace", -1, 1);
    add(parts.awnings, "awning", -1, 1);
    for (int i = 0; i < 3; ++i) add(parts.roofs, "roof", 4, 0x24);
    add(parts.roofPatterns, "tiles", -1, 1);
    add(parts.paints, "paint", -1, 1);
    add(parts.brushes, "brush", -1, 1);
    for (int i = 0; i < 2; ++i) add(parts.extras, "extra", 7, 6);
    for (auto *list : {&parts.patterns[0], &parts.patterns[1]})
        for (int i = 0; i < 3; ++i) add(*list, list == &parts.patterns[0] ? "wallPattern" : "floorPattern", -1, 1);
    for (auto *list : {&parts.patterns[0], &parts.patterns[1]})
        for (Article *pattern : *list) pattern->subsort = kSubsorts[pick(std::size(kSubsorts))];
    for (uint32_t tool : {0x8b71a04cu, 0xaae62c5bu}) {
        CatalogParts::Articles one;
        if (pick(4)) parts.tools[tool] = &parts.Add(one, "tool" + X(tool));
    }

    parts.mode = pick(4) == 0 ? kModeNeighborhood : kModeLot;
    parts.seasonView = pick(2) ? kBusinessView : 0;
    parts.lotType = pick(3) == 0 ? 32 + pick(4) : pick(6);
    if (pick(3) == 0) gOptionsSet = {6};
    else gOptionsSet = {5, 7};
    for (const char *name : {"aptSubLotSpecificToolsDisabled", "aptBaseLotSpecificToolsDisabled"})
        if (const uint32_t draw = pick(4); draw < 2) parts.flags[name] = draw == 0;
    for (uint32_t guid = 0x7000; guid < 0x7004; ++guid) {
        if (pick(3) == 0) CatalogParts::Put(parts.lotInventory, guid, pick(4) == 0 ? 2 : 1);
        if (pick(3) == 0) CatalogParts::Put(parts.neighborhoodInventory, guid, pick(4) == 0 ? 2 : 1);
    }
}

void ShowEverything(Tested<Catalog> &catalog, CatalogParts &parts, uint32_t seed, Tally &tally)
{
    std::mt19937 rng(seed);
    const auto pick = [&rng](uint32_t count) { return static_cast<uint32_t>(rng() % count); };
    const bool isOriginal = catalog.route == Route::kOriginal;
    parts.world.cellCount = 0;
    if (pick(5) != 0) {
        catalog->mNeighborhoodInventory = &parts.neighborhoodInventory;
        if (pick(4) != 0) catalog->mLotInventory = &parts.lotInventory;
    }
    catalog.CallFace<void>(kCatalogFace, 22, Low8(pick(2) != 0));
    catalog->mAllowsCustomContent = pick(3) != 0;
    const auto log = [&](const std::string &what) {
        Log(what + ": " + Products(*catalog.get()) + ", flags " + X(catalog->mFlags) + ", filling " + N(catalog->mIsFilling) +
            ", collection " + NameOf(U(catalog->mCollection.Get())));
        if (isOriginal) tally.shown += catalog->mProducts.size();
    };
    const auto has = [&](const std::string &what, bool answer) {
        Log(what + ": " + N(answer));
        if (isOriginal) tally.had += answer;
    };
    for (uint32_t kind = 0; kind < kKinds; ++kind) {
        catalog->mCollection = pick(2) ? parts.collection.As<cIGZUnknown>() : nullptr;
        catalog.CallFace<void>(kCatalogFace, 3, kind);
        log("kind " + X(kind));
        has("has it", catalog.CallFace<bool>(kCatalogFace, 13, kind));
    }
    for (int i = 0; i < 24; ++i) {
        const uint32_t sort = pick(4) == 0 ? 0 : 1u << pick(5), subsort = pick(2) == 0 ? 0 : 1u << pick(13);
        const std::string name = X(sort) + "/" + X(subsort);
        // Slots 4 to 7 show a function, build, room and community sort; 9, 12, 10 and 11 say whether there is one.
        for (const auto &[show, ask] : {std::pair{4u, 9u}, {5u, 12u}, {6u, 10u}, {7u, 11u}}) {
            catalog->mCollection = pick(2) ? parts.collection.As<cIGZUnknown>() : nullptr;
            catalog.CallFace<void>(kCatalogFace, show, sort, subsort);
            log("sort " + Count(show) + " " + name);
            has("has it", catalog.CallFace<bool>(kCatalogFace, ask, sort, subsort));
        }
    }
    catalog.CallFace<void>(kCatalogFace, 20);
    log("cleared");
}

using AskProduct = bool(__cdecl *)(cITSProduct *);

} // namespace

// and 0x74fa1d, 0x74fae7, 0x750c47, 0x75042b, 0x750d94, 0x750b58, 0x74fc47, 0x74fd51, 0x74fba9, 0x74fb25, 0x74fdef, 0x751633,
// 0x750a9a, 0x750751, 0x7506ef, 0x75058e, 0x750f2c, 0x750af6, 0x7507bc, 0x750359, 0x751408, 0x750670, 0x7513a6, 0x751492,
// 0x7514f4, 0x751556, 0x75081e, 0x750511, 0x7508fb, 0x75174a, 0x7525e6, 0x74ff0b, 0x751f6c
DIFF_TEST(TSWinProcCatalog_Fill, 0x75100e)
{
    CatalogStands stands;
    Tally tally;
    for (uint32_t seed : fuzz::Seeds(60)) {
        CompareCatalogs<Catalog>(
            ctx, "catalogue " + N(static_cast<int32_t>(seed)), "grid.UpdateLayout", [&](CatalogParts &parts) { FillAtRandom(parts, seed); },
            [&](Tested<Catalog> &catalog, CatalogParts &parts) { ShowEverything(catalog, parts, seed, tally); });
    }
    fuzz::RequireOccurred(ctx, "a product shown", tally.shown, 1000);
    fuzz::RequireOccurred(ctx, "a sort with something in it", tally.had, 100);
}

// Without a catalogue, or the globals that have it.
DIFF_TEST(TSWinProcCatalog_FillFromNothing, 0x7508fb)
{
    CatalogStands stands;
    const auto everything = [](Tested<Catalog> &catalog, CatalogParts &parts) {
        Tally tally;
        ShowEverything(catalog, parts, 7, tally);
    };
    CompareCatalogs<Catalog>(ctx, "no catalogue", "cleared", [](CatalogParts &parts) { parts.catalogueObj = nullptr; }, everything);
    CompareCatalogs<Catalog>(ctx, "an empty catalogue", "cleared", kNoChange, everything);
}

// ---- what the catalogue asks of its products -------------------------------------------------------------------------

DIFF_TEST(CatalogProducts_Places, 0x54b0f0) // and 0x54b1a0, 0x54d730, 0x549bd0
{
    CatalogStands stands;
    InventoryWorld world(ctx);
    CatalogParts parts(world);
    using namespace catalog_field;
    for (int32_t build : {0, 8}) {
        for (int32_t community : {0, 0x10000}) {
            for (int32_t room : {0, 2}) {
                for (int32_t business : {0, 1, 0xfffe, 0x10001})
                    parts.AddObject("object" + Count(parts.objects.size()),
                                    {{kBuildSort, build}, {kCommunitySort, community}, {kRoomSort, room}, {kBusinessFlags, business}});
            }
        }
    }
    parts.SetSelector(parts.AddObject("no selector", {}), nullptr);
    static_cast<Selector *>(parts.AddObject("no definition", {}).selector)->definitionObj = nullptr;
    parts.Add(parts.objects, "no object");

    const std::pair<uint32_t, AskProduct> questions[] = {
        {0x54b0f0, &IsForCommunityLots}, {0x54b1a0, &IsForHomes}, {0x54d730, &IsForSaleToBusinesses}};
    uint64_t yes = 0, no = 0;
    for (const auto &[rva, ours] : questions) {
        const auto original = ctx.Original<AskProduct>(rva);
        for (Article *article : parts.objects) {
            const bool expected = original(article->AsProduct());
            ++(expected ? yes : no);
            Expect(ctx, expected, ours(article->AsProduct()), X(rva) + " of " + article->name);
            Expect(ctx, 0, static_cast<uint32_t>(article->unknown.refs), X(rva) + ": references to " + article->name);
        }
    }
    Expect(ctx, ctx.Original<AskProduct>(0x54d730)(nullptr), IsForSaleToBusinesses(nullptr), "whether null is for sale");
    fuzz::RequireOccurred(ctx, "a product with a place", yes);
    fuzz::RequireOccurred(ctx, "a product without one", no);

    // The face of a product as one that sells an object.
    using AsObject = void *(__cdecl *)(void **, cITSProduct *, uint32_t, uint32_t);
    const auto asObject = ctx.Original<AsObject>(0x549bd0);
    for (Article *article : parts.objects) {
        void *face = reinterpret_cast<void *>(0x5a5a5a5a);
        asObject(&face, article->AsProduct(), cIObjectProduct::kInterfaceId, 0);
        {
            const auto ours = ObjectProductOf(article->AsProduct());
            Expect(ctx, U(face), U(ours.Get()), "the object face of " + article->name);
            Expect(ctx, face ? 2 : 0, static_cast<uint32_t>(article->unknown.refs), "its references");
        }
        if (face) --article->unknown.refs;
    }
}

DIFF_TEST(CatalogProducts_References, 0x5dd982)
{
    CatalogStands stands;
    InventoryWorld world(ctx);
    CatalogParts parts(world);
    using Ref = CatalogProductsAdapters::ProductRef;
    using Copy = Ref *(__fastcall *)(Ref *, void *, const Ref &);
    Article &article = parts.AddObject("article", {});
    for (const Ref &from : {Ref(article.AsProduct()), Ref()}) {
        for (const Copy copy : {ctx.Original<Copy>(0x5dd982), &CatalogProductsAdapters::CopyProductRef}) {
            const int32_t before = article.unknown.refs;
            uint32_t place = 0x5a5a5a5a;
            auto *const to = reinterpret_cast<Ref *>(&place);
            Expect(ctx, U(to), U(copy(to, nullptr, from)), "the new reference");
            Expect(ctx, U(from.Get()), place, "its product");
            Expect(ctx, from ? 1 : 0, static_cast<uint32_t>(article.unknown.refs - before), "references taken");
            to->~Ref();
        }
    }
}

DIFF_TEST(CatalogProducts_Prices, 0x54c470) // and 0x54d7e0
{
    CatalogStands stands;
    InventoryWorld world(ctx);
    CatalogParts parts(world);
    Article &article = parts.AddObject("article", {});
    const auto canAfford = ctx.Original<bool(__cdecl *)(cITSProduct *, bool)>(0x54c470);
    const auto usesBusinessPrices = ctx.Original<bool(__cdecl *)()>(0x54d7e0);
    uint64_t yes = 0, no = 0, business = 0;
    const auto check = [&](const std::string &what) {
        for (bool usesBusinessPrice : {false, true}) {
            const bool expected = canAfford(article.AsProduct(), usesBusinessPrice);
            ++(expected ? yes : no);
            Expect(ctx, expected, CanAfford(article.AsProduct(), usesBusinessPrice),
                   what + ", price " + N(static_cast<int32_t>(article.price)) + ", funds " + N(parts.funds));
        }
    };
    Expect(ctx, canAfford(nullptr, false), CanAfford(nullptr, false), "without a product");
    for (uint32_t price : {0u, 1u, 2u, 100u, 105u, 106u, 0x80000000u, 0xffffffffu})
        for (int32_t funds : {-1, 0, 1, 94, 95, 96, 99, 100, 101, 244, 245, 246, 257, 258, 260}) {
            article.price = price, parts.funds = funds;
            check("a family");
        }
    for (uint32_t seed : fuzz::Seeds(400)) {
        std::mt19937 rng(seed);
        article.price = rng() % 3000;
        parts.funds = static_cast<int32_t>(rng() % 6000);
        parts.discount = static_cast<int32_t>(rng() % 50) - 25;
        check("seed " + N(static_cast<int32_t>(seed)));
    }
    gBusiness = nullptr;
    article.price = 100;
    for (int32_t funds : {94, 95}) {
        parts.funds = funds, parts.discount = 5;
        check("without a business");
    }
    gBusiness = &parts.business;
    article.price = 100, parts.funds = 10;
    parts.familyObj = nullptr;
    check("without a family");
    parts.familyObj = &parts.family;
    parts.funds = 98, parts.discount = 5;
    for (Obj *cached : {&parts.states, static_cast<Obj *>(nullptr)}) {
        world.cells.Set(0x10cc2a8, cached);
        parts.statesObj = nullptr; // gone from the globals since it was looked up, or never there
        check("without a game state");
    }
    parts.statesObj = &parts.states;
    world.cells.Set(0x10cc2ac, nullptr);
    world.globals.On<3, 0>([](const uint32_t *) { return 0u; });
    parts.funds = 100000;
    check("without a simulator");

    using Controller = cTSGameStateController;
    for (uint32_t mode : {Controller::kModeStartup, Controller::kModeNeighborhoodChooser, Controller::kModeInstallingTemplate,
                          Controller::kModeEnteringChooser, Controller::kModeEnteringNeighborhood, Controller::kModeNeighborhood,
                          Controller::kModeNeighborhoodInLotTransition, Controller::kModeLeavingNeighborhood,
                          Controller::kModeLoadingLot, Controller::kModeLot, 0u})
        for (int32_t view : {0, 1, 2, 3, -1}) {
            parts.mode = mode, parts.seasonView = view;
            const bool expected = usesBusinessPrices();
            business += expected;
            Expect(ctx, expected, UsesBusinessPrices(), "business prices in mode " + X(mode) + ", view " + N(view));
        }
    parts.statesObj = nullptr;
    world.cells.Set(0x10cc2a8, nullptr);
    parts.seasonView = kBusinessView;
    Expect(ctx, usesBusinessPrices(), UsesBusinessPrices(), "business prices without a game state");
    fuzz::RequireOccurred(ctx, "something the family can pay for", yes);
    fuzz::RequireOccurred(ctx, "something it can't", no);
    fuzz::RequireOccurred(ctx, "a business", business);
}

DIFF_TEST(RoofTypes_Groups, 0x7ffdf0) // and 0x7ffe00
{
    using AskType = bool(__cdecl *)(uint32_t);
    const std::pair<uint32_t, AskType> questions[] = {{0x7ffdf0, &IsApartmentRoofType}, {0x7ffe00, &IsBasicRoofType}};
    for (const auto &[rva, ours] : questions) {
        const auto original = ctx.Original<AskType>(rva);
        uint64_t yes = 0;
        const auto check = [&](uint32_t type) {
            const bool expected = original(type);
            yes += expected;
            Expect(ctx, expected, ours(type), X(rva) + " of " + X(type));
        };
        for (uint32_t type = 0; type < 0x120; ++type) check(type);
        for (uint32_t type : {0x7fffffffu, 0x80000000u, 0xffffffffu, 0xfffffff0u, 0x10017u}) check(type);
        fuzz::RequireOccurred(ctx, "a type of the group", yes, 3);
    }
}
