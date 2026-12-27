// Differential tests for the tabs and pages of the buy mode's panel (docs/subsystems/ui-game/inventory-and-catalogs.md, "The
// buy mode's panel"): cTSWinProcBuyPanel's functions that are no slots, called with sorts and windows by chance.
// tests/ui_winproc_buy_panel.cpp has the rest of the class, tests/ui_winproc_buy_panel_fx.h says what is compared.
//
// Narrowings:
//   - 0x63b9ea: the start of the rooms' home background is there when that of the business is; 0x63bbc6 dereferences it
//     after checking the other. Both come from one script.
//   - 0x63c17d: with a catalogue, which 0x63c29f asks unchecked. A panel has one from when it is attached until it is
//     detached. So do its callers 0x639d6d and 0x63ad5f.
//   - 0x63ca62: the same, at 0x63ca74; its caller is 0x63b9ea.
//   - 0x63c021: the same, at 0x63c033; its caller is 0x63a6c0.
//   - 0x639768: the two sorts are compared only when the object was found; 0x6387d6 drops them otherwise.
//   - 0x6396ad: the same, at 0x63882f.
#include "ui_winproc_buy_panel_fx.h"

using namespace buyfx;

namespace {

enum class Grids { kThere, kSometimesMissing };

// Runs `scenario` on panels by chance.
template <class Scenario> void Fuzz(difftest::Context &ctx, uint32_t seeds, Grids grids, Scenario scenario)
{
    for (uint32_t seed : fuzz::Seeds(seeds)) {
        CompareBuy(
            ctx, "seed " + N(seed), "tab ",
            [&](BuyWorld &w) {
                w.Randomize(seed);
                w.AddProduct(0x11), w.AddProduct(1, 0x1234), w.AddProduct(0), w.AddProduct(0x22), w.AddProduct(0x33);
                {
                    difftest::NotCounted quiet;
                    w.products.push_back(nullptr);
                }
                w.AddProduct(0x44);
                Definition &tips = w.AddDefinition(0xd4b48aa2);
                static Obj sBehavior("tips");
                static Obj *sBehaviorObj = &sBehavior;
                tips.GetObj<18>(sBehaviorObj);
                if (w.OneIn(4)) {
                    difftest::NotCounted quiet;
                    w.records.erase(0xd4b48aa2);
                }
            },
            [&](Calls &call) {
                Start(call);
                if (grids == Grids::kSometimesMissing && call.world.OneIn(12)) Forget(call);
                scenario(call);
                LogState(call);
            });
    }
}

int32_t AnySort(BuyWorld &w) { return w.OneIn(8) ? -1 : w.OneIn(20) ? 3 : kFunctionSorts[w.Chance(9)]; }
int32_t AnySubsort(BuyWorld &w) { return w.OneIn(6) ? 0 : w.OneIn(4) ? 1 : AnySort(w); }
uint32_t AnyGuid(BuyWorld &w)
{
    constexpr uint32_t kGuids[] = {0, 0x11, 0x22, 0x44, 0x55};
    return kGuids[w.Chance(5)];
}

} // namespace

DIFF_TEST(TSBuyPanel_SelectTab, 0x639d6d)
{
    BuyStands stands;
    uint32_t dormitories = 0;
    Fuzz(ctx, 240, Grids::kThere, [&](Calls &call) {
        constexpr uint32_t kTabIds[] = {0xa000, 0xc000, 0xe000, 0xf000, 0xb000};
        BuyWorld &w = call.world;
        dormitories += Find(w.flags, std::string("dormSpecificToolsDisabled"));
        const uint32_t tab = kTabIds[w.Chance(5)], resets = w.Chance(2), top = w.Chance(2);
        Log("select " + X(tab) + " " + N(resets) + N(top));
        call.Rva<void>(0x639d6d, tab, resets, top);
    });
    fuzz::RequireOccurred(ctx, "tools disabled in a dormitory", dormitories, 60);
}

DIFF_TEST(TSBuyPanel_ShowFunctionSort, 0x63ad5f)
{
    BuyStands stands;
    Fuzz(ctx, 240, Grids::kThere, [](Calls &call) {
        const int32_t sort = AnySort(call.world), subsort = AnySubsort(call.world);
        const uint32_t guid = AnyGuid(call.world);
        Log("show " + N(sort) + " " + N(subsort) + " " + X(guid));
        call.Rva<void>(0x63ad5f, sort, subsort, guid);
    });
}

DIFF_TEST(TSBuyPanel_ShowFunctionSubsort, 0x63b215)
{
    BuyStands stands;
    uint32_t tips = 0, selected = 0;
    Fuzz(ctx, 300, Grids::kSometimesMissing, [&](Calls &call) {
        const int32_t subsort = AnySubsort(call.world);
        const uint32_t guid = AnyGuid(call.world);
        Log("show " + N(subsort) + " " + X(guid));
        call.Rva<void>(0x63b215, subsort, guid);
        for (const std::string &line : gLog) {
            tips += line.find("Gametips - Paintings") != std::string::npos;
            selected += line.find("catalog selects") == 0;
        }
    });
    fuzz::RequireOccurred(ctx, "a tip", tips, 9);
    fuzz::RequireOccurred(ctx, "an object selected", selected, 60);
}

DIFF_TEST(TSBuyPanel_ShowRoomSort, 0x63b9ea) // and 0x63bca2
{
    BuyStands stands;
    Fuzz(ctx, 200, Grids::kThere, [](Calls &call) {
        const int32_t room = AnySort(call.world);
        Log("room " + N(room));
        call.Rva<void>(0x63b9ea, room);
    });
}

DIFF_TEST(TSBuyPanel_ShowRoomFunction, 0x63bca2)
{
    BuyStands stands;
    Fuzz(ctx, 160, Grids::kSometimesMissing, [](Calls &call) {
        const int32_t function = AnySubsort(call.world);
        Log("function " + N(function));
        call.Rva<void>(0x63bca2, function);
    });
}

DIFF_TEST(TSBuyPanel_ShowCommunitySort, 0x63a6c0) // and 0x63a987
{
    BuyStands stands;
    Fuzz(ctx, 200, Grids::kThere, [](Calls &call) {
        BuyWorld &w = call.world;
        const int32_t sort = w.OneIn(5) ? -1 : kCommunitySorts[w.Chance(5)], function = AnySubsort(w);
        const uint32_t guid = AnyGuid(w);
        Log("community " + N(sort) + " " + N(function) + " " + X(guid));
        call.Rva<void>(0x63a6c0, sort, function, guid);
    });
}

DIFF_TEST(TSBuyPanel_ShowCommunityFunction, 0x63a987)
{
    BuyStands stands;
    uint32_t selected = 0;
    Fuzz(ctx, 200, Grids::kSometimesMissing, [&](Calls &call) {
        const int32_t function = AnySubsort(call.world);
        const uint32_t guid = AnyGuid(call.world);
        Log("function " + N(function) + " " + X(guid));
        call.Rva<void>(0x63a987, function, guid);
        for (const std::string &line : gLog) selected += line.find("catalog selects") == 0;
    });
    fuzz::RequireOccurred(ctx, "an object selected", selected, 30);
}

DIFF_TEST(TSBuyPanel_ShowCollections, 0x63a4ca) // and 0x63bf29
{
    BuyStands stands;
    Fuzz(ctx, 160, Grids::kSometimesMissing, [](Calls &call) { call.Rva<void>(0x63a4ca); });
}

DIFF_TEST(TSBuyPanel_ShowSelectedCollection, 0x63bf29)
{
    BuyStands stands;
    Fuzz(ctx, 60, Grids::kSometimesMissing, [](Calls &call) {
        if (call.world.OneIn(6)) call.subject->mCollections = nullptr;
        call.Rva<void>(0x63bf29);
    });
}

DIFF_TEST(TSBuyPanel_Layout, 0x639b6a)
{
    BuyStands stands;
    Fuzz(ctx, 200, Grids::kSometimesMissing, [](Calls &call) { call.Rva<void>(0x639b6a); });
    CompareBuy(ctx, "no window", "tab ", kAsItIs, [](Calls &call) {
        call.Rva<void>(0x639b6a);
        call.subject->mIsToolIdle = false;
        LogState(call);
    });
}

// ---- the buttons -----------------------------------------------------------------------------------------------------

DIFF_TEST(TSBuyPanel_UpdateButtons, 0x638a59) // and 0x63c17d, 0x63ca62, 0x63c021
{
    BuyStands stands;
    Fuzz(ctx, 60, Grids::kThere, [](Calls &call) {
        call.Rva<void>(0x638a59);
        LogState(call);
        for (uint32_t rva : {0x63c17du, 0x63ca62u, 0x63c021u}) {
            for (int pass = 0; pass < 4; ++pass) {
                for (Win *win : call.world.all) win->flags = call.world.Chance(4);
                call.world.DumpWindows();
                const int32_t sort = AnySort(call.world);
                Log("update " + X(rva) + " " + N(sort));
                call.Rva<void>(rva, sort);
                call.world.DumpWindows();
            }
        }
    });
}

DIFF_TEST(TSBuyPanel_SelectButton, 0x63bf80)
{
    BuyStands stands;
    Fuzz(ctx, 40, Grids::kThere, [](Calls &call) {
        for (uint32_t button : {0xb120u, 0xc100u, 0xe100u, 0x7777u}) {
            for (uint32_t on : {1u, 0u, 1u}) {
                call.Rva<void>(0x63bf80, button, on);
                call.world.DumpWindows();
            }
        }
    });
    CompareBuy(ctx, "no window", "done", kAsItIs, [](Calls &call) {
        call.Rva<void>(0x63bf80, 0xb120u, 1u);
        Log("done");
    });
}

// ---- where an object is listed ---------------------------------------------------------------------------------------

DIFF_TEST(TSBuyPanel_FindSorts, 0x639768) // and 0x6396ad
{
    BuyStands stands;
    uint32_t found = 0, notFound = 0;
    for (uint32_t seed : fuzz::Seeds(400)) {
        CompareBuy(
            ctx, "seed " + N(seed), "listed ",
            [seed](BuyWorld &w) {
                w.Randomize(seed);
                Definition &definition = w.AddDefinition(0x11);
                difftest::NotCounted quiet;
                for (uint32_t field : {0x28u, 0x5eu, 0x64u})
                    if (!w.OneIn(8))
                        definition.values[field] = w.OneIn(8) ? -static_cast<int32_t>(w.Chance(2)) : 1 << w.Chance(9);
                if (w.OneIn(2)) definition.values[0x64] = static_cast<int32_t>(w.Chance(0x200));
                if (w.OneIn(12)) definition.fieldsObj = nullptr;
                if (w.OneIn(12)) w.definitionsObj = nullptr;
                if (w.OneIn(12)) w.cells.Set(0x10cc288, nullptr);
            },
            [&](Calls &call) {
                Start(call);
                for (uint32_t rva : {0x639768u, 0x6396adu}) {
                    for (uint32_t guid : {0x11u, 0u, 0x12u}) {
                        int32_t sorts[2] = {-5, -6};
                        const bool isListed = call.Rva<bool>(rva, guid, &sorts[0], &sorts[1]);
                        Log("listed " + N(isListed) + (isListed ? ": " + N(sorts[0]) + "/" + N(sorts[1]) : ""));
                        ++(isListed ? found : notFound);
                    }
                }
            });
    }
    fuzz::RequireOccurred(ctx, "an object that is listed", found, 300);
    fuzz::RequireOccurred(ctx, "an object that isn't", notFound, 300);
}
