// Differential tests for cTSWinProcClothingGrid and cTSWinProcClothingThumbnail (lane 261222zzi; src/ui/), the grids of the
// clothing dialogs and what their cells show. The world, how the sides are run and what is compared:
// tests/ui_clothing_dialogs_fx.h. The bodies folded with other classes' are run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared. The original calls them, or reads a
//    property, for example in CreateCell 0x6d0716: 0x6d07c6, 0x6d07dc, 0x6d07ec; GetKeys 0x6d08cc: 0x6d0944, 0x6d094b,
//    0x6d095f, 0x6d0973; IsWorn 0x6d0a9f: 0x6d0ab1, 0x6d0ac0, 0x6d0ad2; thumbnail IsSelected 0x6d0bc9: 0x6d0bd4;
//    Refresh 0x6d1154: 0x6d11cf; thumbnail Refresh 0x6d151f: 0x6d157d; thumbnail SetEnabled 0x6d1d0a: 0x6d1d13;
//    SelectKeys 0x6d22b5: 0x6d22f6, 0x6d2308; thumbnail SetSelected 0x6d234a: 0x6d2356; PopulateCell 0x6d2387:
//    0x6d23a7, 0x6d2406; thumbnail OnGenMessage5 0x6d3488: 0x6d34c0, 0x6d34e6; OnCommand 0x6d36b7: 0x6d379b, 0x6d37a2,
//    0x6d383e; thumbnail OnCommand 0x6d38c0: 0x6d3900. The other functions call none themselves.
//  - The grid's cell size (+0x2c, +0x30) is not compared before something sets it: cTSWinProcGrid's constructor never
//    writes it (+0x28 at 0x7464a0, +0x34 at 0x74664c, nothing between).
// Preconditions (the original reads through these unchecked):
//  - The grid's Refresh: a window (0x6d13ee-0x6d13f6 hands it to 0x74689f, which reads it at 0x7468af-0x7468b6);
//    thumbnails that load (the layout, called at 0x6d13fb-0x6d13ff, leaves out a cell that does not at
//    0x74729c-0x7472a1 but counts it at 0x747311, and walks as many as it counted at 0x747533-0x74753c); and the main
//    toolbar (0x746d1a-0x746d25).
//  - The thumbnail's OnCommand: a window, when it is pressed (0x6d38f1-0x6d3900).
//  - Bool arguments are 0 or 1: the thumbnail's SetSelected tests the low byte (0x6d2359), its SetEnabled passes the
//    whole stack word on (0x6d1d16). The grid's slots 11 to 14 keep a byte that is tested later (0x6d37f3, 0x6d122f,
//    0x6d3724, 0x6d2421).

#include "ui_clothing_dialogs_fx.h"

#include "gz/cIGZBuffer.h"
#include "misc/UtilitiesE.h"
#include "ui/SkinThumbnail.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcClothingGrid.h"
#include "ui/cTSWinProcClothingThumbnail.h"

namespace clothing_test {
namespace {

using Grid = cTSWinProcClothingGrid;
using Thumbnail = cTSWinProcClothingThumbnail;
using GA = cTSWinProcClothingGridAdapters;
using TA = cTSWinProcClothingThumbnailAdapters;
using GridCell = cTSWinProcGrid::GridCell;
using namespace nTSCASCore;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcClothingGrid+0", Grid::kOriginalVTable, &Grid::OwnVTable},
    {"cTSWinProcClothingGrid+8", Grid::kOriginalGridVTable, &Grid::OwnGridVTable},
    {"cTSWinProcClothingGrid+c", Grid::kOriginalMsgTargetVTable, &Grid::OwnMsgTargetVTable},
    {"cTSWinProcClothingGrid+160", Grid::kOriginalFaceVTable, &Grid::OwnFaceVTable},
    {"cTSWinProcClothingThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcClothingThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

template <class S> void LogTables(S &s, std::initializer_list<std::pair<uint32_t, uint32_t>> faces)
{
    const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
    for (const auto &[offset, table] : faces)
        Log("table " + Hex(table) + " " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, offset), side, table)));
}

// QueryInterface on the object and through its other faces.
template <class S> void AskInterface(S &s, const Entry &entry, uint32_t iid, std::initializer_list<int> faces)
{
    const auto where = [&s](const void *out) {
        return out == &s ? std::string("untouched") : Hex(U(out) - U(s.object));
    };
    void *out = &s;
    s.CallBool("QueryInterface", entry, iid, &out);
    Log(where(out));
    s.CallBool("no out", entry, iid, static_cast<void **>(nullptr));
    for (const int face : faces) {
        out = &s;
        const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
        std::string counts;
        for (const int slot : {1, 1, 2}) counts += Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)) + " ";
        Log("face " + N(found) + where(out) + " counts " + counts);
    }
}

// The shop's dialog. fakes: cITSWinProcClothingPurchaseDialog
struct OwnerThing : Thing {
    OutfitThing *outfit = nullptr;
    bool inCart = false, owned = false;
    OwnerThing() : Thing("owner")
    {
        using O = cITSWinProcClothingPurchaseDialog;
        Get(&O::GetOutfit, [this] { return outfit != nullptr ? U(outfit->get()) : 0u; });
        Get(&O::GetPrice, [] { return 45; });
        Spy(&O::IsInCart, "IsInCart", [this](const uint32_t *) { return uint32_t(inCart); });
        Spy(&O::IsOwned, "IsOwned", [this](const uint32_t *) { return uint32_t(owned); });
        Spy(&O::SelectionChanged, "SelectionChanged");
    }
};

// ---- cTSWinProcClothingGrid -----------------------------------------------------------------------------------------

const Entry kGridConstructor{0x6cfb4d, 0, -1, &cTSWinProcClothingGrid_Constructor};
const Entry kGridDeletingDestructor{0x6cffa6, 0, 5, Code(&GA::DeletingDestructor)};
const Entry kGridQueryInterface{0x6d1058, 0, 0, Code(&GA::QueryInterface)};
const Entry kGridOnCommand{0x6d36b7, 0, 13, Code(&GA::OnCommand)};
const Entry kGridPopulateCell{0x6d2387, 0, 27, Code(&GA::PopulateCell)};
const Entry kGridCreateCell{0x6d0716, 0, 28, Code(&GA::CreateCell)};

constexpr int kClothesFace = 0x160;

struct GridScene : Scene<Grid> {
    OwnerThing owner;

    GridScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kGridConstructor, kGridDeletingDestructor)
    {
        const InFake inFake;
        Know(owner);
        owner.outfit = &outfit;
        d->mCellWidth = d->mCellHeight = 0;
        // Two of each kind of clothes, then a man's, an elder's, a dog's and one that is a top and a bottom.
        for (const uint32_t instance : {0x11u, 0x12u, 0x13u, 0x14u, 0x15u}) NewSkin(instance, kPartTop);
        for (const uint32_t instance : {0x21u, 0x22u}) NewSkin(instance, kPartBottom);
        for (const uint32_t instance : {0x31u, 0x32u}) NewSkin(instance, kPartBody);
        NewSkin(0x16, kPartTop | kPartBottom);
        skins[0x13]->genders = 1;
        skins[0x14]->ages = 0x10;
        skins[0x15]->species = 2;
    }
    std::string Fields() override
    {
        std::string text = "part=" + Hex(d->mPart) + " script=" + Hex(d->mThumbnailScript) + " settings=" +
                           N(d->mAllowDeselect) + N(d->mShowAll) + N(d->mMultiSelect) + N(d->mSelectWorn) + " owner=" +
                           Tag(d->mOwner) + " window=" + RefText(d->mWindow) + " flags=" + Hex(d->mFlags) + " page=" +
                           N(d->mCurrentPage) + " rows=" + N(d->mRows[0]) + " cells=" + N(d->mMaxCells[0]) + "/" +
                           N(d->mCells.size()) + "/" + N(d->mVisibleCellCount) + " margins=" + N(d->mThumbMarginX[0]) +
                           "," + N(d->mThumbMarginY[0]) + " size=" + N(d->mCellWidth) + "," + N(d->mCellHeight) +
                           "\n  keys=" + KeysText(&d->mKeys) + "\n  shown=" + KeysText(&d->mShown) + "\n  selected=";
        for (const Key &key : d->mSelected) text += KeyText(&key) + " ";
        text += "\n  thumbnails=";
        for (const auto &[key, thumbnail] : d->mThumbnails) {
            text += KeyText(&key) + ":";
            if (thumbnail != nullptr)
                text += N(thumbnail->GetIndex()) + "," + KeyText(thumbnail->GetKey()) + "," + N(thumbnail->IsSelected());
            text += " ";
        }
        return text;
    }
    void *Clothes() const { return Face(kClothesFace); }
    void Add(std::initializer_list<uint32_t> instances)
    {
        Counted([&] {
            for (const uint32_t instance : instances) {
                const Key key = SkinKeyOf(instance);
                cc_test::CallSlot<void>(Clothes(), 4, &key);
            }
        });
    }
    void AddAll() { Add({0x11, 0x21, 0x12, 0x31, 0x13, 0x14, 0x15, 0x16, 0x22, 0x32}); }
    void Select(std::initializer_list<uint32_t> instances)
    {
        KeyVector keys;
        for (const uint32_t instance : instances) keys.push_back(SkinKeyOf(instance));
        Counted([&] { cc_test::CallSlot<void>(Clothes(), 7, &keys); });
    }
    // The grid with its window, two rows and three columns.
    void TakeWindow()
    {
        NewWindow("thumbArea", Grid::kThumbArea, window).width = 130;
        d->mWindow = window.As<Win>();
        d->mOwner = owner.As<cITSWinProcClothingPurchaseDialog>();
        d->mThumbnailScript = 0x71;
        d->mRows[0] = 2;
        d->mMaxCells[0] = 6;
    }
    void Refresh()
    {
        Log("Refresh begins");
        Counted([this] { cc_test::CallSlot<void>(Clothes(), 16); });
    }
};

void RunGrid(difftest::Context &ctx, const std::string &what, const std::function<void(GridScene &)> &body)
{
    Both<GridScene>(ctx, what, body);
}

DIFF_TEST(ClothingGrid_Lifetime, 0x6cfb4d)
{
    Stands stands;
    RunGrid(ctx, "constructed", [](GridScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Grid::kOriginalVTable},
                      {8, Grid::kOriginalGridVTable},
                      {0xc, Grid::kOriginalMsgTargetVTable},
                      {0x160, Grid::kOriginalFaceVTable}});
    });
    DestroyedByEither<GridScene, Grid>(ctx, 0x6cfdb4, &cTSWinProcClothingGrid_Destructor, kGridDeletingDestructor,
                                       [](GridScene &s) {
                                           s.TakeWindow();
                                           s.AddAll();
                                           s.Select({0x11, 0x99});
                                           s.Refresh();
                                           s.Select({0x12});
                                       });
}

DIFF_TEST(ClothingGrid_QueryInterface, 0x6d1058)
{
    Stands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSWinProcClothingGrid::kIid, cITSWinProcGrid::kIID, 0xdeadbeefu})
        RunGrid(ctx, "iid " + Hex(iid),
                [&](GridScene &s) { AskInterface(s, kGridQueryInterface, iid, {8, 0xc, kClothesFace}); });
}

// Through the clothes face: GetKeys 0x6d08cc (3), AddKey 0x6d0020 (4), RemoveKey 0x6d186f (5), GetSelected 0x6d0a59 (6),
// SelectKeys 0x6d22b5 (7), the settings (8..15, SetLayout 0x6d1d29 being 10) and GetWinProc (18).
DIFF_TEST(ClothingGrid_Clothes, 0x6d0020)
{
    Stands stands;
    RunGrid(ctx, "settings", [](GridScene &s) {
        cc_test::CallSlot<void>(s.Clothes(), 8, uint32_t(kPartBody));
        cc_test::CallSlot<void>(s.Clothes(), 9, 0x7777u);
        cc_test::CallSlot<void>(s.Clothes(), 10, 3u, 5u);
        cc_test::CallSlot<void>(s.Clothes(), 15, s.owner.get());
        for (const int slot : {11, 12, 13, 14}) {
            cc_test::CallSlot<void>(s.Clothes(), slot, 1u);
            s.Dump("set");
        }
        for (const int slot : {11, 13}) cc_test::CallSlot<void>(s.Clothes(), slot, 0u);
        Log("procedure " + Tag(cc_test::CallSlot<void *>(s.Clothes(), 18)));
    });
    RunGrid(ctx, "clothes", [](GridScene &s) {
        const auto remove = [&s](uint32_t instance) {
            const Key key = SkinKeyOf(instance);
            s.Counted([&] { cc_test::CallSlot<void>(s.Clothes(), 5, &key); });
        };
        const auto keys = [&s](uint32_t parts, uint32_t ages, uint32_t genders) {
            KeyVector out(1, SkinKeyOf(0x77));
            cc_test::CallSlot<void>(s.Clothes(), 3, &out, parts, ages, genders);
            Log("keys " + Hex(parts) + "," + Hex(ages) + "," + Hex(genders) + " " + KeysText(&out));
        };
        s.AddAll();
        s.Add({0x12, 0x99, 0x31}); // twice; 0x99 is no skin
        Key other = SkinKeyOf(0x11);
        other.resource ^= 1;
        s.Counted([&] { cc_test::CallSlot<void>(s.Clothes(), 4, &other); });
        s.Select({0x12, 0x21, 0x55});
        s.Select({0x21, 0x11});
        s.Dump("added");
        keys(0xffffffff, 0xffffffff, 0xffffffff);
        keys(kPartTop, 0xffffffff, 0xffffffff);
        keys(kPartTop | kPartBody, 8, 2);
        keys(0xffffffff, 0x10, 1);
        keys(0, 8, 1);
        for (const uint32_t instance : {0x12u, 0x32u, 0x44u}) remove(instance);
        KeyVector selected(1, SkinKeyOf(0x77));
        cc_test::CallSlot<void>(s.Clothes(), 6, &selected);
        Log("selected " + KeysText(&selected));
        s.Dump("removed");
        s.Add({0x12, 0x99, 0x11});
    });
}

// OnGenMessage5 0x6d2e7a and OnGenMessage6 0x6d3913, by their slots.
DIFF_TEST(ClothingGrid_WindowComesAndGoes, 0x6d2e7a)
{
    Stands stands;
    for (const bool hasWindow : {true, false}) {
        RunGrid(ctx, "window " + N(hasWindow), [&](GridScene &s) {
            WindowMessage message = Message(0);
            s.d->mFlags = 0xffffffff;
            s.Counted([&] {
                Log("comes " + N(cc_test::CallSlot<bool>(s.object, 6, hasWindow ? s.window.get() : nullptr, &message)));
            });
            s.AddAll();
            s.Select({0x11});
            s.TakeWindow();
            s.Refresh();
            s.Dump("came");
            s.Counted([&] { Log("goes " + N(cc_test::CallSlot<bool>(s.object, 7, s.window.get(), &message))); });
        });
    }
}

DIFF_TEST(ClothingGrid_CreateCell, 0x6d0716)
{
    Stands stands;
    for (const int variant : {0, 1, 2, 3}) {
        RunGrid(ctx, "variant " + N(variant), [&](GridScene &s) {
            s.TakeWindow();
            if (variant == 1) s.cellLoads = false;
            if (variant == 2) s.d->mThumbnailScript = 0;
            if (variant == 3) s.d->mOwner = nullptr;
            GridCell cell;
            s.CallBool("CreateCell", kGridCreateCell, variant == 3 ? nullptr : s.window.get(), &cell);
            Log("cell " + RefText(cell.mWindow) + " " + N(cell.mWinProc.Get() != nullptr));
            if (cell.mWinProc) {
                const auto *thumbnail = static_cast<const Thumbnail *>(cell.mWinProc.Get());
                Log("thumbnail of " + Tag(thumbnail->mOwner) + " refs " + N(int32_t(vtpair::WordAt(thumbnail, 4))));
            }
            s.Counted([&cell] { cell = GridCell{}; });
        });
    }
}

// It asks GetItemCount 0x6d0a3e and IsWorn 0x6d0a9f of the grid, each side of its own.
DIFF_TEST(ClothingGrid_PopulateCell, 0x6d2387)
{
    Stands stands;
    for (const int variant : {0, 1, 2, 3, 4}) {
        RunGrid(ctx, "variant " + N(variant), [&](GridScene &s) {
            s.TakeWindow();
            for (const uint32_t instance : {0x11u, 0x12u, 0x21u}) s.d->mShown.push_back(SkinKeyOf(instance));
            s.d->mSelectWorn = variant != 1;
            s.outfit.Put(kPartTop, kCategoryTryOn, {0x31, 0x12});
            s.Select({0x21});
            if (variant == 2) s.d->mOwner = nullptr;
            if (variant == 3) s.owner.outfit = nullptr;
            if (variant == 4) s.d->mPart = kPartBottom; // of which nothing is worn
            GridCell cell;
            s.CallBool("PopulateCell, an empty cell", kGridPopulateCell, &cell, 0u);
            s.CallBool("CreateCell", kGridCreateCell, s.window.get(), &cell);
            for (const uint32_t index : {0u, 1u, 2u, 3u}) {
                s.CallBool("PopulateCell", kGridPopulateCell, &cell, index);
                s.Dump("populated");
            }
            for (const uint32_t instance : {0x11u, 0x12u}) {
                const Key key = SkinKeyOf(instance);
                Log("worn " + N(cc_test::CallSlot<bool>(s.object, 46, &key)));
            }
            s.Counted([&] {
                s.d->mThumbnails.clear(); // of a cell the grid does not hold
                cell = GridCell{};
            });
        });
    }
    RunGrid(ctx, "a cell of another kind", [](GridScene &s) {
        s.d->mShown.push_back(SkinKeyOf(0x11));
        GridCell cell;
        cell.mWinProc = s.host.As<cIGZWinProc>();
        s.CallBool("PopulateCell", kGridPopulateCell, &cell, 0u);
    });
}

DIFF_TEST(ClothingGrid_Refresh, 0x6d1154)
{
    Stands stands;
    for (int variant = 0; variant < 16; ++variant) {
        RunGrid(ctx, "variant " + N(variant), [&](GridScene &s) {
            s.TakeWindow();
            s.AddAll();
            s.Add({0x99});
            s.Select({0x11, 0x21});
            s.d->mCurrentPage = 1;
            if (variant == 1) s.d->mShowAll = true;
            if (variant == 2) s.d->mPart = kPartBody;
            if (variant == 3) s.outfit.genders = 1;
            if (variant == 4) s.outfit.ages = 0x10;
            if (variant == 5) s.outfit.species = 2;
            if (variant == 6) s.outfit.species = 2, s.d->mShowAll = true;
            if (variant == 7) s.skins[0x11]->skinTone = s.outfit.skinTone, s.skins[0x12]->skinTone = Key{5, 6, 7, 9};
            if (variant == 8) s.skins[0x11]->hairTone = s.outfit.hairTone, s.skins[0x12]->hairTone = Key{9, 10, 1, 12};
            if (variant == 9) s.d->mOwner = nullptr;
            if (variant == 10) s.owner.outfit = nullptr;
            if (variant == 11) s.d->mPart = kPartBottom;
            if (variant == 12) s.d->mPart = kPartTop | kPartBottom;
            if (variant == 13) s.skins[0x11]->hairTone.instance = 1, s.d->mShowAll = true;
            if (variant == 14) s.skins[0x11]->skinTone.instance = 1, s.d->mShowAll = true;
            if (variant == 15) s.d->mSelectWorn = true, s.outfit.Put(kPartTop, kCategoryTryOn, {0x12});
            s.Refresh();
            s.Dump("refreshed");
            s.Select({0x11});
            s.d->mMaxCells[0] = 2;
            s.window.width = s.mainWindow.width = 130; // few enough cells for a second page when much is shown
            s.d->mCurrentPage = 1;
            s.Refresh();
            s.Dump("refreshed again");
        });
    }
}

DIFF_TEST(ClothingGrid_OnCommand, 0x6d36b7)
{
    Stands stands;
    for (int variant = 0; variant < 15; ++variant) {
        for (const uint32_t state : {0u, 1u, 2u}) {
            RunGrid(ctx, "variant " + N(variant) + " state " + N(state), [&](GridScene &s) {
                s.TakeWindow();
                s.AddAll();
                s.d->mShowAll = variant >= 4;
                s.Refresh();
                s.Select({0x11, 0x12});
                uint32_t command = Thumbnail::kCommandThumbnailClick, index = 1; // 0x12, or 0x21 of all
                if (variant == 1) s.d->mAllowDeselect = true;
                if (variant == 2) s.d->mMultiSelect = true;
                if (variant == 3) s.d->mOwner = nullptr;
                if (variant == 5) s.Select({0x16, 0x31, 0x22}); // a top and a bottom in one, and other parts
                if (variant == 6) s.Select({0x16, 0x31, 0x22}), s.d->mPart = kPartBottom;
                if (variant == 7) s.d->mShown.push_back(SkinKeyOf(0x99)), s.Select({0x99}); // no skin: stays
                if (variant == 8) index = uint32_t(s.d->mShown.size());
                if (variant == 9) command = 0x1234;
                if (variant == 10) command = kCommandButton, index = 0x1234;
                if (variant == 11) s.d->mAllowDeselect = true, index = 0;
                if (variant == 12) s.Counted([&s] { s.d->mThumbnails[SkinKeyOf(0x31)] = nullptr; });
                if (variant == 13) index = 0;
                if (variant == 14) s.Select({0x16}), s.d->mPart = kPartTop | kPartBottom; // 0x11 covers half: stays
                WindowMessage message = Message(0, command, index, state);
                s.CallBool("OnCommand", kGridOnCommand, s.window.get(), &message);
            });
        }
    }
}

// ---- cTSWinProcClothingThumbnail ------------------------------------------------------------------------------------

const Entry kThumbnailConstructor{0x6cfd5e, 0, -1, &cTSWinProcClothingThumbnail_Constructor};
const Entry kThumbnailDeletingDestructor{0x6cffea, 0, 5, Code(&TA::DeletingDestructor)};
const Entry kThumbnailQueryInterface{0x6d110f, 0, 0, Code(&TA::QueryInterface)};
const Entry kThumbnailRefresh{0x6d151f, 8, 10, Code(&TA::Refresh)};

struct ThumbnailScene;
ThumbnailScene *gThumbnailScene = nullptr;

struct ThumbnailScene : Scene<Thumbnail> {
    OwnerThing owner;
    ButtonThing button{"button", Thumbnail::kButtonWindow};
    BitmapThing picture{"picture", Thumbnail::kPictureWindow}, frame{"frame", Thumbnail::kFrameWindow},
        badge{"badge", Thumbnail::kProductBadgeWindow};
    Thing drawn{"drawn"}, fitted{"fitted"}, mask{"mask"}, badgeImage{"badgeImage"};
    bool pictureDrawn = true, badgeLoads = true;

    ThumbnailScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kThumbnailConstructor, kThumbnailDeletingDestructor)
    {
        const InFake inFake;
        gThumbnailScene = this;
        for (Thing *t : {static_cast<Thing *>(&owner), static_cast<Thing *>(&button), static_cast<Thing *>(&button.window),
                         static_cast<Thing *>(&picture), static_cast<Thing *>(&picture.window),
                         static_cast<Thing *>(&frame), static_cast<Thing *>(&frame.window), static_cast<Thing *>(&badge),
                         static_cast<Thing *>(&badge.window), &drawn, &fitted, &mask, &badgeImage}) {
            Know(*t);
        }
        window.directParts[{Thumbnail::kButtonWindow, cIGZWinBtn::kIID}] = &button;
        window.directParts[{Thumbnail::kPictureWindow, cIGZWinBitmap::kIID}] = &picture;
        window.directParts[{Thumbnail::kFrameWindow, cIGZWinBitmap::kIID}] = &frame;
        window.directParts[{Thumbnail::kProductBadgeWindow, cIGZWinBitmap::kIID}] = &badge;
        window.parent = &oldParent;
        picture.window.width = 40;
        picture.window.height = 31;
        frame.image = &mask;
        NewSkin(0x11, kPartTop);
    }
    ~ThumbnailScene() override { gThumbnailScene = nullptr; }

    std::string Fields() override
    {
        return "owner=" + Tag(d->mOwner) + " window=" + RefText(d->mWindow) + " picture=" + RefText(d->mPicture) +
               " button=" + RefText(d->mButton) + " key=" + KeyText(&d->mKey) + " index=" + N(int32_t(d->mIndex));
    }
    void TakeAll()
    {
        d->mWindow = window.As<Win>();
        d->mPicture = picture.As<cIGZWinBitmap>();
        d->mButton = button.As<cIGZWinBtn>();
        d->mOwner = owner.As<cITSWinProcClothingPurchaseDialog>();
        d->mKey = SkinKeyOf(0x11);
        d->mIndex = 6;
    }
};

bool __cdecl StandLoadImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    Log("LoadUIImageResource(" + Hex(instance) + "," + Hex(iid) + "," + Hex(group) + ")");
    if (gThumbnailScene->badgeLoads) gThumbnailScene->badgeImage.HandOut(U(out));
    return gThumbnailScene->badgeLoads;
}
bool __cdecl StandFitBuffer(cIGZBuffer *source, uint32_t width, uint32_t height, uint32_t iid, void **out)
{
    Log("FitBuffer(" + Tag(source) + "," + N(width) + "," + N(height) + "," + Hex(iid) + ")");
    gThumbnailScene->fitted.HandOut(U(out));
    return true;
}
bool __cdecl StandApplyMask(cIGZBuffer *mask, cIGZBuffer *target)
{
    Log("ApplyAlphaMask(" + Tag(mask) + "," + Tag(target) + ")");
    return true;
}
bool __cdecl StandSkinThumbnail(const cGZPersistResourceKey *key, uint32_t iid, void **out)
{
    Log("GetSkinThumbnail(" + KeyText(key) + "," + Hex(iid) + ")");
    if (gThumbnailScene->pictureDrawn) gThumbnailScene->drawn.HandOut(U(out));
    return gThumbnailScene->pictureDrawn;
}
bool __cdecl StandPostWords(cIGZWin *window, uint32_t id, uint32_t a, uint32_t b, uint32_t c)
{
    Log("PostWindowMessageWords(" + Tag(window) + "," + Hex(id) + "," + Hex(a) + "," + Hex(b) + "," + Hex(c) + ")");
    return true;
}
struct ThumbnailStands : Stands {
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadImage};
    shape::StandIn fit{0x74206a, &ui_image::FitBuffer, &StandFitBuffer};
    shape::StandIn applyMask{0x741d03, &ui_image::ApplyAlphaMask, &StandApplyMask};
    shape::StandIn skinThumbnail{0x74e41b, &GetSkinThumbnail, &StandSkinThumbnail};
    shape::StandIn post{0xb6dfe0, &PostWindowMessageWords, &StandPostWords};
};

void RunThumbnail(difftest::Context &ctx, const std::string &what, const std::function<void(ThumbnailScene &)> &body)
{
    Both<ThumbnailScene>(ctx, what, body);
}

DIFF_TEST(ClothingThumbnail_Lifetime, 0x6cfd5e)
{
    ThumbnailStands stands;
    RunThumbnail(ctx, "constructed", [](ThumbnailScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Thumbnail::kOriginalVTable}, {8, Thumbnail::kOriginalFaceVTable}});
    });
    DestroyedByEither<ThumbnailScene, Thumbnail>(ctx, 0x6cff2f, &cTSWinProcClothingThumbnail_Destructor,
                                                 kThumbnailDeletingDestructor, [](ThumbnailScene &s) { s.TakeAll(); });
}

DIFF_TEST(ClothingThumbnail_QueryInterface, 0x6d110f)
{
    ThumbnailStands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSWinProcClothingThumbnail::kIid, cIGZWinProc::kIid, 0xdeadbeefu})
        RunThumbnail(ctx, "iid " + Hex(iid),
                     [&](ThumbnailScene &s) { AskInterface(s, kThumbnailQueryInterface, iid, {8}); });
}

// By their slots: OnGenMessage5 0x6d3488 (6), OnGenMessage6 0x6d39c8 (7) and OnCommand 0x6d38c0 (13); through the face
// SetKey 0x6d1cda (3), SetSelected 0x6d234a (7), IsSelected 0x6d0bc9 (8) and SetEnabled 0x6d1d0a (9).
DIFF_TEST(ClothingThumbnail_Face, 0x6d1cda)
{
    ThumbnailStands stands;
    WindowMessage message = Message(0);
    RunThumbnail(ctx, "without a window", [&](ThumbnailScene &s) {
        Log("comes " + N(cc_test::CallSlot<bool>(s.object, 6, static_cast<void *>(nullptr), &message)));
        const Key key = SkinKeyOf(0x11);
        cc_test::CallSlot<void>(s.Face(8), 3, &key);
        cc_test::CallSlot<void>(s.Face(8), 5, 9u);
        for (const uint32_t on : {1u, 0u}) {
            cc_test::CallSlot<void>(s.Face(8), 7, on);
            cc_test::CallSlot<void>(s.Face(8), 9, on);
        }
        Log("key " + KeyText(cc_test::CallSlot<void *>(s.Face(8), 4)) + " index " +
            N(cc_test::CallSlot<uint32_t>(s.Face(8), 6)) + " selected " + N(cc_test::CallSlot<bool>(s.Face(8), 8)) +
            " window " + Tag(cc_test::CallSlot<void *>(s.Face(8), 11)));
    });
    RunThumbnail(ctx, "with one", [&](ThumbnailScene &s) {
        cc_test::CallSlot<void>(s.Face(8), 12, s.owner.get());
        Log("comes " + N(cc_test::CallSlot<bool>(s.object, 6, s.window.get(), &message)));
        s.Dump("came");
        const Key key = SkinKeyOf(0x11);
        s.Counted([&] { cc_test::CallSlot<void>(s.Face(8), 3, &key); });
        for (const uint32_t on : {0u, 1u, 1u, 0u}) {
            Log("on " + N(on));
            cc_test::CallSlot<void>(s.Face(8), 7, on);
            Log("selected " + N(cc_test::CallSlot<bool>(s.Face(8), 8)));
        }
        cc_test::CallSlot<void>(s.Face(8), 9, 0u);
        Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(8), 11)));
        Log("goes " + N(cc_test::CallSlot<bool>(s.object, 7, s.window.get(), &message)));
    });
    for (const uint32_t command : {kCommandButton, 0x1234u}) {
        for (const uint32_t id : {Thumbnail::kButtonWindow, Thumbnail::kPictureWindow}) {
            for (const uint32_t state : {0u, 1u, 2u}) {
                RunThumbnail(ctx, "command " + Hex(command) + "," + N(id) + "," + N(state), [&](ThumbnailScene &s) {
                    s.TakeAll();
                    WindowMessage click = Message(0, command, id, state);
                    Log("OnCommand " + N(cc_test::CallSlot<bool>(s.object, 13, s.window.get(), &click)));
                });
            }
        }
    }
}

DIFF_TEST(ClothingThumbnail_Refresh, 0x6d151f)
{
    ThumbnailStands stands;
    const std::pair<uint32_t, uint32_t> badgeWindow{Thumbnail::kProductBadgeWindow, cIGZWinBitmap::kIID};
    const std::pair<uint32_t, uint32_t> frameWindow{Thumbnail::kFrameWindow, cIGZWinBitmap::kIID};
    for (int variant = 0; variant < 18; ++variant) {
        RunThumbnail(ctx, "variant " + N(variant), [&](ThumbnailScene &s) {
            s.TakeAll();
            uint16_t &product = s.skins[0x11]->product;
            if (variant == 1) s.d->mWindow = nullptr;
            if (variant == 2) s.d->mKey = SkinKeyOf(0x99);
            if (variant == 3) s.d->mButton = nullptr;
            if (variant == 4) s.d->mOwner = nullptr;
            if (variant == 5) s.d->mPicture = nullptr;
            if (variant == 6) s.owner.inCart = true;
            if (variant == 7) s.owner.owned = true;
            if (variant == 8) product = 0;
            if (variant == 9) product = 2;
            if (variant == 10) product = 0x11;
            if (variant == 11) product = 0xffff;
            if (variant == 12) product = 0xfffe;
            if (variant == 13) product = 3, s.badgeLoads = false;
            if (variant == 14) product = 3, s.window.directParts.erase(badgeWindow);
            if (variant == 15) s.pictureDrawn = false;
            if (variant == 16) s.window.directParts.erase(frameWindow);
            if (variant == 17) s.frame.image = nullptr;
            s.CallVoid("Refresh", kThumbnailRefresh);
        });
    }
}

} // namespace
} // namespace clothing_test
