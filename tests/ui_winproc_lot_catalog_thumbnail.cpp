// Differential tests for a cell of the lot catalog (docs/subsystems/ui-game/neighbourhood-dialogs.md, "The lot info dialog, ..."):
//   - cTSWinProcLotThumbnail (0x30 bytes, vtables 0xddb3dc, +8 0xddb444)
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it, in the world of tests/ui_winproc_lot_catalog_fx.h.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked. All functions here.
//   - 0x5d91b1 leaves +0xc and +0x10 (whether it is selected, and the index) unset (its stores start at +0x14, 0x5d91dd), ours
//     clears them: compared from zeroed memory, and once SetSelected and SetIndex set them.
#include "ui_winproc_lot_catalog_fx.h"
#include "vt_pairs.h"

using namespace lotfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcLotThumbnail+0", LotCell::kOriginalVTable, &LotCell::OwnVTable},
    {"cTSWinProcLotThumbnail+8", LotCell::kOriginalFaceVTable, &LotCell::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFace = 8, kShowBadges = 0x5db24d;

struct CellWorld : LotWorld {
    Win grid{"grid", 0x55}, cell{"cell", 7}, unidentifiedBadge{"unidentified badge", LotCell::kCustomContentBadge};
    Bitmap frame{"frame", LotCell::kFrame}, picture{"picture", LotCell::kPicture}, badge{"badge", LotCell::kPackBadge};
    Button button{"button", LotCell::kButton};
    Buffer shape{"shape", 5, 6};

    explicit CellWorld(difftest::Context &ctx) : LotWorld(ctx)
    {
        AddWindow(grid), AddWindow(cell), AddWindow(unidentifiedBadge);
        cell.parent = &grid;
        cell.children.push_back(&unidentifiedBadge);
        for (Control *control : std::initializer_list<Control *>{&frame, &picture, &badge, &button}) {
            Place(cell, *control);
            AddWindow(control->window);
        }
        frame.image = &shape;
        picture.window.width = 61, picture.window.height = 47;
        unidentifiedBadge.flags = badge.window.flags = 1;
        watched.push_back(&shape);
        userData[&cell] = U(&grid);
        CatFamily &smiths = AddFamily(5, 1);
        for (uint32_t rank : {0u, 1u, 2u, 6u, 7u, 8u, 12u, 0xffffu}) AddLot(0, nhood_ui::kHomeLot).rank = rank;
        lots[0][1]->family = &smiths;
        lots[0][2]->thumbnail = nullptr;
        gLog.clear();
    }
    void Drop(Obj &control) { std::erase(cell.children, &control); }
};

void LogCell(LotCell *cell)
{
    Log(Names({cell->mWindow.Get(), cell->mThumbnails.Get(), cell->mPicture.Get(), cell->mFrame.Get(), cell->mMask.Get(),
               cell->mButton.Get(), cell->mLot.Get()}) +
        ", index " + N(cell->mIndex) + ", selected " + N(cell->mSelected));
}

const std::function<void(LotCell &, World &)> kFillCell = [](LotCell &cell, World &world) {
    Fill(world, cell.mWindow, "window"), Fill(world, cell.mThumbnails, "service"), Fill(world, cell.mPicture, "picture");
    Fill(world, cell.mFrame, "frame"), Fill(world, cell.mMask, "mask"), Fill(world, cell.mButton, "button");
    Fill(world, cell.mLot, "lot");
};

} // namespace

DIFF_TEST(TSWinProcLotThumbnail_Lifetime, 0x5d91b1) // and 0x5d9348, 0x5d94c6; folded: 0x5d7ba4
{
    CatStands stands;
    CheckInterfaces<LotCell>(ctx, "thumbnail", {cITSWinProcLotThumbnail::kIid});
    CheckDeleting<LotCell>(ctx, "thumbnail", kFillCell);
    CheckDeletingBody<LotCell>(ctx, 0x5d94c6, kFillCell);
    CheckLifetime<LotCell>(ctx, "thumbnail", kFillCell, [](const LotCell &cell) {
        Log(Names({cell.mWindow.Get(), cell.mThumbnails.Get(), cell.mPicture.Get(), cell.mFrame.Get(), cell.mMask.Get(),
                   cell.mButton.Get(), cell.mLot.Get()}));
    });
}

DIFF_TEST(TSWinProcLotThumbnail_Show, 0x5db4c2) // and 0x5dbd1c, 0x5da671, 0x5daf2f, 0x5dbc2c, 0x5db24d
{
    CatStands stands;
    const std::vector<Variant<CellWorld>> variants = {
        {"as it is", [](CellWorld &) {}},
        {"no button", [](CellWorld &w) { w.Drop(w.button); }},
        {"no frame", [](CellWorld &w) { w.Drop(w.frame); }},
        {"an empty frame", [](CellWorld &w) { w.frame.image = nullptr; }},
        {"no picture", [](CellWorld &w) { w.Drop(w.picture); }},
        {"no badges", [](CellWorld &w) { w.Drop(w.badge), w.Drop(w.unidentifiedBadge); }},
        {"no badge images", [](CellWorld &w) { for (uint32_t id = 0; id < 0x100; ++id) w.missingImages.insert(id); }},
        {"no thumbnails", [](CellWorld &w) { w.thumbnailsObj = nullptr; }},
        {"no UI services", [](CellWorld &w) { w.haveServices = false; }},
        {"nobody to tell", [](CellWorld &w) { w.userData.clear(); }},
        {"a picture that cannot be scaled", [](CellWorld &) {}},
    };
    for (const auto &variant : variants) {
        std::optional<CannotScale> cannotScale;
        if (variant.name == "a picture that cannot be scaled") cannotScale.emplace();
        Compare<LotCell, CellWorld>(
            ctx, "thumbnail: " + variant.name, "attached 1", variant.tweak, [&](Subject<LotCell> &cell, CellWorld &world) {
                Lot *const first = world.lots[0][0];
                cell.CallFace<void>(kFace, 5, first); // no window yet
                cell.CallFace<void>(kFace, 6, 5);
                cell.CallFace<void>(kFace, 3, Junk(true));
                cell.CallFace<void>(kFace, 8);
                famtree::Member<void>(ctx, cell.route, kShowBadges, cell.get());
                LogCell(cell.get());
                Log("attached " + N(cell.Call<bool>(6, &world.cell, nullptr)));
                cell.CallFace<void>(kFace, 5, static_cast<void *>(nullptr));
                cell.CallFace<void>(kFace, 8); // no lot
                famtree::Member<void>(ctx, cell.route, kShowBadges, cell.get());
                LogCell(cell.get());
                for (Lot *lot : world.lots[0]) {
                    cell.CallFace<void>(kFace, 5, lot);
                    cell.CallFace<void>(kFace, 6, lot->index * 3 - 4);
                    for (int again = 0; again < 2; ++again) cell.CallFace<void>(kFace, 8);
                    for (bool selected : {true, false}) {
                        cell.CallFace<void>(kFace, 3, Junk(selected));
                        Log("index " + N(cell.CallFace<int32_t>(kFace, 7)) + ", selected " + N(cell.CallFace<bool>(kFace, 4)) +
                            ", in " + NameOf(cell.CallFace<uint32_t>(kFace, 9)));
                    }
                    for (WindowMessage click : {Clicked(LotCell::kButtonClicked, LotCell::kButton, 9),
                                                Clicked(LotCell::kButtonClicked, LotCell::kPicture),
                                                Clicked(0x287259f7, LotCell::kButton)}) {
                        Log("clicked " + N(cell.Call<bool>(13, &world.cell, &click)));
                    }
                }
                gLogReleases = true;
                Log("detached " + N(cell.Call<bool>(7, &world.cell, nullptr)));
                gLogReleases = false;
                LogCell(cell.get());
                WindowMessage click = Clicked(LotCell::kButtonClicked, LotCell::kButton);
                Log("clicked " + N(cell.Call<bool>(13, &world.cell, &click)));
            });
    }
    Compare<LotCell, CellWorld>(ctx, "thumbnail: no window", "attached 0", [](CellWorld &) {},
                                [](Subject<LotCell> &cell, CellWorld &) {
                                    Log("attached " + N(cell.Call<bool>(6, static_cast<void *>(nullptr), nullptr)));
                                    LogCell(cell.get());
                                });
}
