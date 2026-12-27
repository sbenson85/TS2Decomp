// Differential tests for cTSWinProcClothingTryOnGrid and cTSWinProcClothingTryOnThumbnail (lane 261226z; src/ui/), the grid
// of the try-on dialog and what its cells show. The world, how the sides are run and what is compared:
// tests/ui_clothing_dialogs_fx.h; the testing options: tests/ui_winproc_clothing_tryon_grid_fx.h. The classes have no
// adapters: "directly" is the body in our vtable. The bodies folded with the clothing shop's
// (tests/ui_winproc_clothing_grid.cpp) and others' are run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared. The original calls them, or reads a
//    property, for example in CreateCell 0x6d3e3b: 0x6d3eeb, 0x6d3f01, 0x6d3f11; GetKeys 0x6d3fee: 0x6d405b,
//    0x6d406f, 0x6d4083; Refresh 0x6d436c: 0x6d43e7; PopulateCell 0x6d5109: 0x6d5129, 0x6d5188; OnCommand 0x6d5952: 0x6d5a36, 0x6d5a3d, 0x6d5ad9; thumbnail
//    Refresh 0x6d4a30: 0x6d4b18, 0x6d4b51, 0x6d4d0c. The other functions call none themselves.
//  - 0x6d4a30 (the thumbnail's Refresh) also holds the UI service manager's third service from 0x6d4ab9 to 0x6d4e16 and
//    asks it nothing. Ours does not; references are compared as net counts. DEVIATION(dead-call) in the source.
//  - The grid's cell size (+0x2c, +0x30) is not compared before something sets it: cTSWinProcGrid's constructor never
//    writes it (+0x28 at 0x7464a0, +0x34 at 0x74664c, nothing between).
// Preconditions (the original reads through these unchecked):
//  - The grid's Refresh: a window (0x6d4608-0x6d460f hands it to 0x74689f, which reads it at 0x7468af-0x7468b6),
//    thumbnails that load (the layout, called at 0x6d4618, counts a cell that does not at 0x747311) and the main toolbar
//    (0x746d1a-0x746d25).
//  - The thumbnail's OnCommand: a window, when it is pressed (0x6d5b8c-0x6d5b9b). Its Refresh: a button, when the testing
//    option is there (0x6d4bd2-0x6d4bd7), and the property manager, with the testing cheats (0x6d4b3d-0x6d4b46).
//  - Bool arguments are 0 or 1: the thumbnail's SetSelected tests the low byte (0x6d2359), its SetEnabled passes the
//    whole stack word on (0x6d1d16). The grid's slots 11 to 14 keep a byte that is tested later (0x6d5a8e, 0x6d4471,
//    0x6d59bf, 0x6d51a3).

#include "ui_winproc_clothing_tryon_grid_fx.h"

#include "gz/cIGZBuffer.h"
#include "misc/UtilitiesE.h"
#include "ui/SkinThumbnail.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcClothingTryOnGrid.h"
#include "ui/cTSWinProcClothingTryOnThumbnail.h"

namespace clothing_test {
namespace {

using Grid = cTSWinProcClothingTryOnGrid;
using Thumbnail = cTSWinProcClothingTryOnThumbnail;
using GridCell = cTSWinProcGrid::GridCell;
using namespace nTSCASCore;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcClothingTryOnGrid+0", Grid::kOriginalVTable, &Grid::OwnVTable},
    {"cTSWinProcClothingTryOnGrid+8", Grid::kOriginalGridVTable, &Grid::OwnGridVTable},
    {"cTSWinProcClothingTryOnGrid+c", Grid::kOriginalMsgTargetVTable, &Grid::OwnMsgTargetVTable},
    {"cTSWinProcClothingTryOnGrid+160", Grid::kOriginalFaceVTable, &Grid::OwnFaceVTable},
    {"cTSWinProcClothingTryOnThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcClothingTryOnThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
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

// The try-on dialog. fakes: cITSWinProcClothingTryOnDialog
struct OwnerThing : Thing {
    OutfitThing *outfit = nullptr;
    bool owned = false;
    OwnerThing() : Thing("owner")
    {
        using O = cITSWinProcClothingTryOnDialog;
        Get(&O::GetOutfit, [this] { return outfit != nullptr ? U(outfit->get()) : 0u; });
        Spy(&O::IsOwned, "IsOwned", [this](const uint32_t *) { return uint32_t(owned); });
        Spy(&O::SelectionChanged, "SelectionChanged");
    }
};

// ---- cTSWinProcClothingTryOnGrid -----------------------------------------------------------------------------------------

const Entry kGridConstructor{0x6d3b41, 0, -1, &cTSWinProcClothingTryOnGrid_Constructor};
const Entry kGridDeletingDestructor = InTable(0x6d3de6, 0, 5, Grid::OwnVTable());
const Entry kGridQueryInterface = InTable(0x6d42cc, 0, 0, Grid::OwnVTable());
const Entry kGridOnGenMessage5 = InTable(0x6d2e7a, 0, 6, Grid::OwnVTable());
const Entry kGridOnCommand = InTable(0x6d5952, 0, 13, Grid::OwnVTable());
const Entry kGridPopulateCell = InTable(0x6d5109, 0, 27, Grid::OwnVTable());
const Entry kGridCreateCell = InTable(0x6d3e3b, 0, 28, Grid::OwnVTable());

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
        d->mOwner = owner.As<cITSWinProcClothingTryOnDialog>();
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

DIFF_TEST(ClothingTryOnGrid_Lifetime, 0x6d3b41)
{
    Stands stands;
    RunGrid(ctx, "constructed", [](GridScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Grid::kOriginalVTable},
                      {8, Grid::kOriginalGridVTable},
                      {0xc, Grid::kOriginalMsgTargetVTable},
                      {0x160, Grid::kOriginalFaceVTable}});
    });
    DestroyedByEither<GridScene, Grid>(ctx, 0x6d3cf9, &cTSWinProcClothingTryOnGrid_Destructor, kGridDeletingDestructor,
                                       [](GridScene &s) {
                                           s.TakeWindow();
                                           s.AddAll();
                                           s.Select({0x11, 0x99});
                                           s.Refresh();
                                           s.Select({0x12});
                                       });
}

DIFF_TEST(ClothingTryOnGrid_QueryInterface, 0x6d42cc) // and the other faces' thunks 0x6d430c, 0x6d431f and 0x6d4314
{
    Stands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSWinProcClothingTryOnGrid::kIid, cITSWinProcGrid::kIID, 0xdeadbeefu})
        RunGrid(ctx, "iid " + Hex(iid),
                [&](GridScene &s) { AskInterface(s, kGridQueryInterface, iid, {8, 0xc, kClothesFace}); });
}

// Through the clothes face: GetKeys 0x6d3fee (3), AddKey 0x6d0020 (4), RemoveKey 0x6d186f (5), GetSelected 0x6d0a59 (6),
// SelectKeys 0x6d22b5 (7), the settings (8..15, SetLayout 0x6d1d29 being 10) and GetWinProc (18).
DIFF_TEST(ClothingTryOnGrid_Clothes, 0x6d0020)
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

// OnGenMessage6 (0x6d3913, folded) by its slot.
DIFF_TEST(ClothingTryOnGrid_WindowComesAndGoes, 0x6d2e7a)
{
    Stands stands;
    for (const bool hasWindow : {true, false}) {
        RunGrid(ctx, "window " + N(hasWindow), [&](GridScene &s) {
            WindowMessage message = Message(0);
            s.d->mFlags = 0xffffffff;
            s.CallBool("comes", kGridOnGenMessage5, hasWindow ? s.window.get() : nullptr, &message);
            s.AddAll();
            s.Select({0x11});
            s.TakeWindow();
            s.Refresh();
            s.Dump("came");
            s.Counted([&] { Log("goes " + N(cc_test::CallSlot<bool>(s.object, 7, s.window.get(), &message))); });
        });
    }
}

DIFF_TEST(ClothingTryOnGrid_CreateCell, 0x6d3e3b)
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
DIFF_TEST(ClothingTryOnGrid_PopulateCell, 0x6d5109)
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

DIFF_TEST(ClothingTryOnGrid_Refresh, 0x6d436c)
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

DIFF_TEST(ClothingTryOnGrid_OnCommand, 0x6d5952)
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

// ---- cTSWinProcClothingTryOnThumbnail ------------------------------------------------------------------------------------

const Entry kThumbnailConstructor{0x6d3c0a, 0, -1, &cTSWinProcClothingTryOnThumbnail_Constructor};
const Entry kThumbnailDeletingDestructor = InTable(0x6d3e08, 0, 5, Thumbnail::OwnVTable());
const Entry kThumbnailQueryInterface = InTable(0x6d4327, 0, 0, Thumbnail::OwnVTable());
const Entry kThumbnailRefresh = InTable(0x6d4a30, 8, 10, Thumbnail::OwnFaceVTable());

struct ThumbnailScene;
ThumbnailScene *gThumbnailScene = nullptr;

struct ThumbnailScene : Scene<Thumbnail> {
    TestingOptions testing{*this};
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
        NewSkin(0x11, kPartTop).Get(&cITSSkinEntryBase::GetName, [] { return U("CASIE_tshirt_long_name"); });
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
        d->mOwner = owner.As<cITSWinProcClothingTryOnDialog>();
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

DIFF_TEST(ClothingTryOnThumbnail_Lifetime, 0x6d3c0a)
{
    ThumbnailStands stands;
    RunThumbnail(ctx, "constructed", [](ThumbnailScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Thumbnail::kOriginalVTable}, {8, Thumbnail::kOriginalFaceVTable}});
    });
    DestroyedByEither<ThumbnailScene, Thumbnail>(ctx, 0x6d3d50, &cTSWinProcClothingTryOnThumbnail_Destructor,
                                                 kThumbnailDeletingDestructor, [](ThumbnailScene &s) { s.TakeAll(); });
}

DIFF_TEST(ClothingTryOnThumbnail_QueryInterface, 0x6d4327) // and the other face's thunk 0x6d4364
{
    ThumbnailStands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSWinProcClothingTryOnThumbnail::kIid, cIGZWinProc::kIid, 0xdeadbeefu})
        RunThumbnail(ctx, "iid " + Hex(iid),
                     [&](ThumbnailScene &s) { AskInterface(s, kThumbnailQueryInterface, iid, {8}); });
}

// By their slots: OnGenMessage5 0x6d3488 (6), OnGenMessage6 0x6d39c8 (7) and OnCommand 0x6d5b5b (13); through the face
// SetKey 0x6d1cda (3), SetSelected 0x6d234a (7), IsSelected 0x6d0bc9 (8) and SetEnabled 0x6d1d0a (9).
DIFF_TEST(ClothingTryOnThumbnail_Face, 0x6d1cda)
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
    for (const uint32_t command : {Thumbnail::kCommandButtonClick, kCommandButton, 0x1234u}) {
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

DIFF_TEST(ClothingTryOnThumbnail_Refresh, 0x6d4a30)
{
    ThumbnailStands stands;
    const std::pair<uint32_t, uint32_t> badgeWindow{Thumbnail::kProductBadgeWindow, cIGZWinBitmap::kIID};
    const std::pair<uint32_t, uint32_t> frameWindow{Thumbnail::kFrameWindow, cIGZWinBitmap::kIID};
    for (int variant = 0; variant < 21; ++variant) {
        RunThumbnail(ctx, "variant " + N(variant), [&](ThumbnailScene &s) {
            s.TakeAll();
            uint16_t &product = s.skins[0x11]->product;
            if (variant == 1) s.d->mWindow = nullptr;
            if (variant == 2) s.d->mKey = SkinKeyOf(0x99);
            if (variant == 3) s.d->mButton = nullptr;
            if (variant == 4) s.d->mOwner = nullptr;
            if (variant == 5) s.d->mPicture = nullptr;
            if (variant == 6) s.owner.owned = true;
            if (variant == 7) product = 0;
            if (variant == 8) product = 2;
            if (variant == 9) product = 0x11;
            if (variant == 10) product = 0xffff;
            if (variant == 11) product = 0xfffe;
            if (variant == 12) product = 3, s.badgeLoads = false;
            if (variant == 13) product = 3, s.window.directParts.erase(badgeWindow);
            if (variant == 14) s.pictureDrawn = false;
            if (variant == 15) s.window.directParts.erase(frameWindow);
            if (variant == 16) s.frame.image = nullptr;
            if (variant >= 17) s.testing.cheats = variant != 20, s.testing.hasOption = variant != 17;
            if (variant >= 18) s.testing.value = variant != 19;
            s.CallVoid("Refresh", kThumbnailRefresh);
        });
    }
}

} // namespace
} // namespace clothing_test
