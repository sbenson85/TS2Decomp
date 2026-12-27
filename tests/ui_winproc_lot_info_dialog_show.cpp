// Differential tests for how cTSWinProcLotInfoDialog opens, closes and follows the camera (lane 261225zl): Show with every
// kind of lot, Close, Refresh, and the two messages it listens to. tests/ui_winproc_lot_info_dialog_fx.h has the scene and
// the narrowings.
//
// Preconditions: the message filter is given a window (0x7b55a8 asks it for its main window when it is the cone, and both
// can be null).

#include "ui_winproc_lot_info_dialog_fx.h"

namespace lot_info_show_test {

using namespace lotinfo;

const Entry kDoMessage{0x7b54c1, 0x10, 3, Code(&A::DoMessage)};
const Entry kFilterMessage{0x7b557a, 0x14, 3, Code(&A::FilterMessage)};

// A lot of any kind, with a family or without, or an apartment building.
LotThing &SomeLot(InfoScene &s, std::mt19937 &rng)
{
    const uint32_t type = rng() % 12; // one past the kinds too
    if (type == nhood_ui::kApartmentBuilding) {
        const int homes = int(rng() % 5);
        LotThing &building = s.AddBuilding(homes == 0 ? 0 : int(rng() % uint32_t(homes + 1)), homes);
        MixLot(building, rng);
        if (OneIn(rng, 4) && !building.tenants.empty()) s.lots.erase(uint32_t(building.tenants.back()));
        return building;
    }
    LotThing &lot = s.AddLot(kLot, type);
    MixLot(lot, rng);
    if (OneIn(rng, 2)) MixFamily(s.AddFamily(rng() % 100 + 1, kLot), rng);
    return lot;
}
void PlaceSomewhere(InfoScene &s, std::mt19937 &rng)
{
    const int32_t width = int32_t(rng() % 1200) + 1;
    s.mainWindow.area = {0, 0, width, int32_t(rng() % 900) + 1};
    s.screen[0] = float(int32_t(rng() % 1600) - 200) + 0.75f;
    s.screen[1] = float(int32_t(rng() % 1200) - 200) - 0.25f;
}

DIFF_TEST(LotInfoDialog_Show, 0x7b7b27)
{
    InfoStands stands;
    const Wanted wanted(ctx, {"winMgr.DoModal(window)", "InsertChild(cone)", "winMgr.DestroyWindow(cone)", "window.BringToFront()",
                              "(window,0xa000,0x1", "(window,0xb000,0x1", "(window,0xc000,0x1", "(window,0xd000,0x1",
                              "(window,0xe000,0x1", "(window,0xf000,0x1", "(window,0xa0000,0x1", "(window,0xb0000,0x1",
                              "(window,0xc0000,0x1", "(window,0xd0000,0x1", "window.MoveTo(0,"});
    for (const uint32_t seed : fuzz::Seeds(400)) {
        Both<InfoScene>(ctx, "show, seed " + N(int32_t(seed)), [&](InfoScene &s) {
            std::mt19937 rng(seed);
            FillSome(s, rng);
            MixWorld(s, rng);
            SomeLot(s, rng);
            PlaceSomewhere(s, rng);
            s.MakeLoaded();
            s.d->mFromBuilding = OneIn(rng, 3);
            s.d->mPanelMode = 17;
            const uint32_t familyId = OneIn(rng, 2) ? 0 : 6, mode = rng() % 4;
            s.whileModal = [&s] { s.Dump("while modal"); };
            s.ShowLot(kLot, familyId, mode);
            s.centerIsSet = true;
            s.Dump("shown");
            // Again: the first cone goes.
            if (OneIn(rng, 2)) s.ShowLot(kLot, familyId, rng() % 4);
        });
    }
}

DIFF_TEST(LotInfoDialog_ShowNothing, 0x7b7b27)
{
    InfoStands stands;
    for (int without = 0; without < 8; ++without) {
        Both<InfoScene>(ctx, "without " + N(without), [without](InfoScene &s) {
            s.FillPages();
            LotThing &lot = s.AddLot(kLot, nhood_ui::kHomeLot);
            if (without != 0) s.MakeLoaded();
            else s.Make();
            s.d->mMode = 2;
            if (without == 1) s.cells.Set(kCellGlobals, nullptr);
            if (without == 2) s.hasNeighborhood = false;
            if (without == 3) s.hasFamilies = false;
            if (without == 4) s.lots.clear();
            if (without == 5) s.cells.Set(kCellMessageServer, nullptr);
            if (without == 6) s.window.parent = nullptr, s.pages[0xd000]->children.clear(); // nor an outline: no cone
            if (without == 7) s.cells.Set(kCellToolbar, nullptr);
            s.d->mLot = lot.As<cITSLotInfo>();
            s.ShowLot(kLot, 3, without % 4);
        });
    }
}

// The cone of the last lot goes also when the page of the next has nothing to point at.
DIFF_TEST(LotInfoDialog_ShowWithoutOutline, 0x7b7b27)
{
    InfoStands stands;
    const Wanted wanted(ctx, {"InsertChild(cone)", "winMgr.DestroyWindow(cone)"});
    Both<InfoScene>(ctx, "a page without an outline after one with", [](InfoScene &s) {
        s.FillPages();
        s.AddLot(kLot, nhood_ui::kHomeLot);
        s.MakeLoaded();
        s.ShowLot();
        s.centerIsSet = true;
        s.Dump("with a cone");
        for (const auto &page : s.pages) page.second->children.clear();
        s.ShowLot();
        s.Dump("without a cone");
    });
}

// The families and the lot that an open dialog has, over what showing it left.
DIFF_TEST(LotInfoDialog_Close, 0x7b6484)
{
    InfoStands stands;
    const Wanted wanted(ctx, {"window.Hide()", "details0.SetFamily(null)", "package dialog.Cancel()", "winMgr.DestroyWindow(cone)",
                              "NoArches", "close = false"});
    for (const uint32_t seed : fuzz::Seeds(120)) {
        Both<InfoScene>(ctx, "close, seed " + N(int32_t(seed)), [&](InfoScene &s) {
            std::mt19937 rng(seed);
            FillSome(s, rng);
            MixWorld(s, rng);
            SomeLot(s, rng);
            const bool isLoaded = !OneIn(rng, 10);
            if (isLoaded) s.MakeLoaded();
            else s.Make();
            s.ShowLot(kLot, 0, rng() % 3);
            s.centerIsSet = isLoaded;
            if (OneIn(rng, 5)) s.windowShown.isShown = false;
            if (OneIn(rng, 3)) s.d->mShowsRelations = true;
            if (OneIn(rng, 3)) s.CallBool("asks", kOnCommandId, 0xd006u);
            if (OneIn(rng, 6)) s.cells.Set(kCellToolbar, nullptr);
            s.CallBool("close", kClose);
            s.Dump("closed");
            s.CallBool("close again", kClose);
        });
    }
}

DIFF_TEST(LotInfoDialog_Refresh, 0x7b6f59)
{
    InfoStands stands;
    const Wanted wanted(ctx, {"window.Hide()", "winMgr.DestroyWindow(cone)"});
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Both<InfoScene>(ctx, "refresh, seed " + N(int32_t(seed)), [&](InfoScene &s) {
            std::mt19937 rng(seed);
            FillSome(s, rng);
            MixWorld(s, rng);
            SomeLot(s, rng);
            const bool isLoaded = !OneIn(rng, 10);
            if (isLoaded) s.MakeLoaded();
            else s.Make();
            s.ShowLot(kLot, 8, rng() % 3);
            s.centerIsSet = isLoaded;
            if (OneIn(rng, 5)) s.windowShown.isShown = false;
            if (OneIn(rng, 5)) s.d->mLot = nullptr;
            s.CallBool("refresh", kRefresh);
        });
    }
}

DIFF_TEST(LotInfoDialog_DoMessage, 0x7b54c1)
{
    InfoStands stands;
    const auto tell = [&](const std::string &what, uint32_t type, std::function<void(InfoScene &, cRZMessage2Standard &)> fill) {
        Both<InfoScene>(ctx, what, [&](InfoScene &s) {
            s.MakeLoaded();
            s.d->mPanelMode = 5;
            s.d->mSelected = 3;
            cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
            message->SetType(type);
            fill(s, *message.Get());
            s.CallBool("message", kDoMessage, static_cast<void *>(message.Get()));
        });
    };
    constexpr uint32_t kChanged = Dialog::kMsgNeighborhoodChanged;
    for (const uint32_t data : {0u, 1u, 0x100u})
        for (const uint32_t type : {kChanged, kChanged + 1})
            tell("data " + Hex(data) + " " + Hex(type), type, [data](InfoScene &, cRZMessage2Standard &m) { m.SetData1(data); });
    tell("no data", kChanged, [](InfoScene &, cRZMessage2Standard &) {});
    tell("no panel", kChanged, [](InfoScene &s, cRZMessage2Standard &m) { m.SetData1(0), s.hasPanel = false; });
    tell("no toolbar", kChanged,
         [](InfoScene &s, cRZMessage2Standard &m) { m.SetData1(0), s.cells.Set(kCellToolbar, nullptr); });
    Both<InfoScene>(ctx, "nothing and not a message", [&](InfoScene &s) {
        s.MakeLoaded();
        s.CallBool("nothing", kDoMessage, static_cast<void *>(nullptr));
        s.CallBool("not a message", kDoMessage, static_cast<void *>(s.panel.get()));
    });
}

DIFF_TEST(LotInfoDialog_FilterMessage, 0x7b557a)
{
    InfoStands stands;
    const Wanted wanted(ctx, {"filtered: cone"});
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Both<InfoScene>(ctx, "filter, seed " + N(int32_t(seed)), [&](InfoScene &s) {
            std::mt19937 rng(seed);
            s.FillPages();
            s.AddLot(kLot, nhood_ui::kHomeLot);
            s.MakeLoaded();
            const bool hasCone = !OneIn(rng, 8);
            if (hasCone) s.ShowLot();
            s.centerIsSet = hasCone;
            PlaceSomewhere(s, rng);
            s.scaleX = int32_t(rng() % 100);
            s.scaleY = int32_t(rng() % 100);
            WindowMessage message{};
            message.id = OneIn(rng, 4) ? 0x15 + rng() % 3 : 0x16;
            void *const window = OneIn(rng, 5) || !hasCone ? s.window.get() : static_cast<void *>(s.d->mCone.Get());
            if (OneIn(rng, 6)) {
                // Destroying the cone needs the window manager, so it goes first.
                s.services.erase({0xa417445e, 0x5a4});
            }
            for (int i = 0; i < 2; ++i) {
                s.CallBool("filter", kFilterMessage, static_cast<ifaces::cIGZWin *>(window), &message);
                s.Dump("filtered");
            }
            s.services[{0xa417445e, 0x5a4}] = &s.winMgr;
        });
    }
}

} // namespace lot_info_show_test
