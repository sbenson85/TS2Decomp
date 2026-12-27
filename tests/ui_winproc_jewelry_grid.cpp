// Differential tests for cTSWinProcJewelryGrid and cTSWinProcJewelryThumbnail (lane 261223zp; src/ui/), the grids of the
// jewelry shop's dialog and what their cells show. The world, how the sides are run and what is compared:
// tests/ui_clothing_dialogs_fx.h; the overlays: tests/ui_overlay_fx.h. The bodies folded with other classes' are run
// through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared. The original calls them, for example in
//    IsWorn 0x70249c: 0x7024ae, 0x7024bd; Select 0x703c49: 0x703c8a, 0x703c9c; PopulateCell 0x703cde: 0x703cfe, 0x703d5d;
//    OnCommand 0x705350: 0x70551f, 0x705531; Refill 0x702bf0: 0x702c6b, 0x702cda; thumbnail Refresh 0x702f92: 0x702ff0.
//  - The grid's cell size (+0x2c, +0x30) is not compared before something sets it: cTSWinProcGrid's constructor never
//    writes it (+0x28 at 0x7464a0, +0x34 at 0x74664c, nothing between).
//  - Refill asks an overlay it shows for its key twice and throws the first answer away (0x702e61); ours asks once. A
//    getter, so not compared.
// Preconditions (the original reads through these unchecked):
//  - The grid's Refill, with a window: thumbnails that load (the layout leaves out a cell that does not at
//    0x74729c-0x7472a1 but counts it at 0x747311, and walks as many as it counted at 0x747533-0x74753c); and the main
//    toolbar (0x746d1a-0x746d25).
//  - Refill for the dialog's bins: a dialog (it is asked at 0x702cda; without one nothing is chosen, 0x702c63).
//  - Bool arguments are 0 or 1: the grid's slots 10 to 13 keep a byte that is tested later (0x7054d4, 0x702d18, 0x705439,
//    0x703d78).

#include "ui_overlay_fx.h"
#include "ui_widget_checks.h"

#include "gz/cIGZBuffer.h"
#include "misc/UtilitiesE.h"
#include "ui/OverlayThumbnail.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcJewelryGrid.h"
#include "ui/cTSWinProcJewelryThumbnail.h"

namespace clothing_test {
namespace {

using Grid = cTSWinProcJewelryGrid;
using Thumbnail = cTSWinProcJewelryThumbnail;
using GA = cTSWinProcJewelryGridAdapters;
using TA = cTSWinProcJewelryThumbnailAdapters;
using GridCell = cTSWinProcGrid::GridCell;
using namespace nTSCASCore;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcJewelryGrid+0", Grid::kOriginalVTable, &Grid::OwnVTable},
    {"cTSWinProcJewelryGrid+8", Grid::kOriginalGridVTable, &Grid::OwnGridVTable},
    {"cTSWinProcJewelryGrid+c", Grid::kOriginalMsgTargetVTable, &Grid::OwnMsgTargetVTable},
    {"cTSWinProcJewelryGrid+160", Grid::kOriginalFaceVTable, &Grid::OwnFaceVTable},
    {"cTSWinProcJewelryThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcJewelryThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// The shop's dialog. fakes: jewelry::cITSJewelryBuyer
struct OwnerThing : Thing {
    using Buyer = jewelry::cITSJewelryBuyer;
    OutfitThing *outfit = nullptr;
    bool inCart = false, owned = false;
    std::set<uint32_t> bins{0x32, 0x40};
    OwnerThing() : Thing("owner")
    {
        Get(&Buyer::GetOutfit, [this] { return outfit != nullptr ? U(outfit->get()) : 0u; });
        Get(&Buyer::GetUnitPrice, [] { return 45; });
        Spy(&Buyer::IsInCart, "IsInCart", [this](const uint32_t *) { return uint32_t(inCart); });
        Spy(&Buyer::IsOwned, "IsOwned", [this](const uint32_t *) { return uint32_t(owned); });
        Spy(&Buyer::OnSelectionChanged, "OnSelectionChanged");
        // A set through a hidden pointer, which the caller frees: not a fake's body, so its blocks are counted.
        On(SlotOf(&Buyer::GetBins), 1, [this](void *, const uint32_t *a) {
            new (reinterpret_cast<void *>(a[0])) Buyer::BinSet(bins);
            return a[0];
        });
    }
};

// ---- cTSWinProcJewelryGrid -----------------------------------------------------------------------------------------

const Entry kGridConstructor{0x700fc1, 0, -1, &cTSWinProcJewelryGrid_Constructor};
const Entry kGridDeletingDestructor{0x701429, 0, 5, Code(&GA::DeletingDestructor)};
const Entry kGridQueryInterface{0x702af4, 0, 0, Code(&GA::QueryInterface)};
const Entry kGridOnCommand{0x705350, 0, 13, Code(&GA::OnCommand)};
const Entry kGridPopulateCell{0x703cde, 0, 27, Code(&GA::PopulateCell)};
const Entry kGridCreateCell{0x701be9, 0, 28, Code(&GA::CreateCell)};
const Entry kGridOnGenMessage6{0x70559f, 0, 7, Code(&GA::OnGenMessage6)};
const Entry kGridGetItemCount{0x701f5a, 0, 25, Code(&GA::GetItemCount)};
const Entry kGridIsWorn{0x70249c, 0, 46, Code(&GA::IsWorn)};

constexpr int kJewelryFace = 0x160;
const Entry kGridGetItems{0x701f6a, kJewelryFace, 3, Code(&GA::GetItems)};
const Entry kGridAddItem{0x7014a3, kJewelryFace, 4, Code(&GA::AddItem)};
const Entry kGridRemoveItem{0x703320, kJewelryFace, 5, Code(&GA::RemoveItem)};
const Entry kGridGetSelected{0x7020b5, kJewelryFace, 6, Code(&GA::GetSelected)};
const Entry kGridSelect{0x703c49, kJewelryFace, 7, Code(&GA::Select)};
const Entry kGridSetMultiSelect{0x4dfa80, kJewelryFace, 12, Code(&GA::SetMultiSelect)};
const Entry kGridRefill{0x702bf0, kJewelryFace, 15, Code(&GA::Refill)};
const Entry kGridGetSelectedNames{0x702040, kJewelryFace, 18, Code(&GA::GetSelectedNames)};

struct GridScene : Scene<Grid> {
    OwnerThing owner;
    std::map<uint32_t, OverlayThing *> overlays;

    GridScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kGridConstructor, kGridDeletingDestructor)
    {
        const InFake inFake;
        Know(owner);
        owner.outfit = &outfit;
        d->mCellWidth = d->mCellHeight = 0;
        // Of the bins of the dialog: plain ones, a man's, an elder's, a dog's, one of another part as well and one of another
        // part only. Of others: two.
        for (const uint32_t instance : {0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u, 0x21u, 0x22u, 0x31u})
            overlays[instance] = &NewOverlay(*this, instance);
        overlays[0x13]->genders = 1;
        overlays[0x14]->ages = 0x10;
        overlays[0x15]->species = 2;
        overlays[0x16]->parts = kPartAccessory | kPartHair;
        overlays[0x17]->parts = kPartFace;
        overlays[0x21]->bin = 0x33;
        overlays[0x22]->bin = 0x34;
        overlays[0x31]->bin = 0x40;
    }
    std::string Fields() override
    {
        std::string text = "script=" + Hex(d->mThumbnailScript) + " settings=" +
                           N(d->mAllowDeselect) + N(d->mShowAll) + N(d->mMultiSelect) + N(d->mSelectWorn) + " owner=" +
                           Tag(d->mDialog) + " window=" + RefText(d->mWindow) + " flags=" + Hex(d->mFlags) + " page=" +
                           N(d->mCurrentPage) + " rows=" + N(d->mRows[0]) + " cells=" + N(d->mMaxCells[0]) + "/" +
                           N(d->mCells.size()) + "/" + N(d->mVisibleCellCount) + " margins=" + N(d->mThumbMarginX[0]) +
                           "," + N(d->mThumbMarginY[0]) + " size=" + N(d->mCellWidth) + "," + N(d->mCellHeight) +
                           "\n  keys=" + KeysText(&d->mKeys) + "\n  shown=" + KeysText(&d->mShown) + "\n  names=" +
                           d->mSelectedNames.c_str() + "\n  selected=";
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
    void *Jewelry() const { return Face(kJewelryFace); }
    void Add(std::initializer_list<uint32_t> instances)
    {
        Counted([&] {
            for (const uint32_t instance : instances) {
                const Key key = SkinKeyOf(instance);
                cc_test::CallSlot<void>(Jewelry(), 4, &key);
            }
        });
    }
    void AddAll() { Add({0x11, 0x21, 0x12, 0x31, 0x13, 0x14, 0x15, 0x16, 0x17, 0x22}); }
    void Select(std::initializer_list<uint32_t> instances)
    {
        KeyVector keys;
        for (const uint32_t instance : instances) keys.push_back(SkinKeyOf(instance));
        Counted([&] { cc_test::CallSlot<void>(Jewelry(), 7, &keys); });
    }
    void Fill(bool allBins)
    {
        Log("Refill begins");
        Counted([this, allBins] { cc_test::CallSlot<void>(Jewelry(), 15, uint32_t(allBins)); });
    }
    // The grid with its window, two rows and three columns.
    void TakeWindow()
    {
        NewWindow("thumbArea", Grid::kThumbArea, window).width = 130;
        d->mWindow = window.As<Win>();
        d->mDialog = owner.As<jewelry::cITSJewelryBuyer>();
        d->mThumbnailScript = 0x71;
        d->mRows[0] = 2;
        d->mMaxCells[0] = 6;
    }
};

void RunGrid(difftest::Context &ctx, const std::string &what, const std::function<void(GridScene &)> &body)
{
    Both<GridScene>(ctx, what, body);
}

DIFF_TEST(JewelryGrid_Lifetime, 0x700fc1)
{
    OverlayStands stands;
    RunGrid(ctx, "constructed", [](GridScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Grid::kOriginalVTable},
                      {8, Grid::kOriginalGridVTable},
                      {0xc, Grid::kOriginalMsgTargetVTable},
                      {0x160, Grid::kOriginalFaceVTable}});
    });
    DestroyedByEither<GridScene, Grid>(ctx, 0x70121c, &cTSWinProcJewelryGrid_Destructor, kGridDeletingDestructor,
                                       [](GridScene &s) {
                                           s.TakeWindow();
                                           s.AddAll();
                                           s.Select({0x11, 0x99});
                                           s.Fill(true);
                                           s.Select({0x12});
                                       });
}

DIFF_TEST(JewelryGrid_QueryInterface, 0x702af4)
{
    OverlayStands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, jewelry::cITSWinProcJewelryGrid::kIid, cITSWinProcGrid::kIID, 0xdeadbeefu})
        RunGrid(ctx, "iid " + Hex(iid),
                [&](GridScene &s) { AskInterface(s, kGridQueryInterface, iid, {8, 0xc, kJewelryFace}); });
}

// Through the jewelry face: GetItems 0x701f6a (3), AddItem 0x7014a3 (4), RemoveItem 0x703320 (5), GetSelected 0x7020b5 (6),
// Select 0x703c49 (7), the settings (8..14, SetPageSize 0x6d1d29 being 9, SetMultiSelect 0x4dfa80 12 and SetSelectWorn
// 0x5275b0 13), AsWinProc 0x6d070f (17) and GetItemCount 0x701f5a.
DIFF_TEST(JewelryGrid_Jewelry, 0x7014a3)
{
    OverlayStands stands;
    RunGrid(ctx, "settings", [](GridScene &s) {
        cc_test::CallSlot<void>(s.Jewelry(), 8, 0x7777u);
        cc_test::CallSlot<void>(s.Jewelry(), 9, 3u, 5u);
        cc_test::CallSlot<void>(s.Jewelry(), 14, s.owner.get());
        for (const int slot : {10, 11, 12, 13}) {
            cc_test::CallSlot<void>(s.Jewelry(), slot, 1u);
            s.Dump("set");
        }
        for (const int slot : {10, 12}) cc_test::CallSlot<void>(s.Jewelry(), slot, 0u);
        s.CallVoid("SetMultiSelect", kGridSetMultiSelect, 1u);
        Log("procedure " + Tag(cc_test::CallSlot<void *>(s.Jewelry(), 17)));
    });
    RunGrid(ctx, "jewelry", [](GridScene &s) {
        const auto keys = [&s](uint32_t ages, uint32_t genders) {
            KeyVector out(1, SkinKeyOf(0x77));
            s.CallVoid("GetItems", kGridGetItems, &out, ages, genders);
            Log("keys " + Hex(ages) + "," + Hex(genders) + " " + KeysText(&out));
        };
        s.AddAll();
        s.Add({0x12, 0x99, 0x31}); // twice; 0x99 is no overlay
        Key other = SkinKeyOf(0x11);
        other.resource ^= 1;
        s.CallVoid("AddItem", kGridAddItem, &other);
        s.CallVoid("AddItem", kGridAddItem, &other);
        s.Select({0x12, 0x21, 0x55});
        const KeyVector more{SkinKeyOf(0x21), SkinKeyOf(0x11)};
        s.CallVoid("Select", kGridSelect, &more);
        s.Dump("added");
        keys(0xffffffff, 0xffffffff);
        keys(8, 2);
        keys(0x10, 1);
        keys(0, 1);
        keys(8, 0);
        for (const uint32_t instance : {0x12u, 0x31u, 0x44u}) {
            const Key key = SkinKeyOf(instance);
            s.CallVoid("RemoveItem", kGridRemoveItem, &key);
        }
        KeyVector selected(1, SkinKeyOf(0x77));
        s.CallVoid("GetSelected", kGridGetSelected, &selected);
        Log("selected " + KeysText(&selected));
        s.Dump("removed");
        s.Add({0x12, 0x99, 0x11});
        s.d->mShown.push_back(SkinKeyOf(0x11));
        Log("count " + N(s.Call<uint32_t>(kGridGetItemCount)));
    });
}

// OnGenMessage5 0x704a40 and OnGenMessage6 0x70559f, by their slots.
DIFF_TEST(JewelryGrid_WindowComesAndGoes, 0x704a40)
{
    OverlayStands stands;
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
            s.Fill(true);
            s.Select({0x21}); // Fill keeps none
            s.d->mSelectedNames = "t1";
            s.Dump("came");
            s.CallBool("goes", kGridOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(JewelryGrid_CreateCell, 0x701be9)
{
    OverlayStands stands;
    for (const int variant : {0, 1, 2, 3}) {
        RunGrid(ctx, "variant " + N(variant), [&](GridScene &s) {
            s.TakeWindow();
            if (variant == 1) s.cellLoads = false;
            if (variant == 2) s.d->mThumbnailScript = 0;
            if (variant == 3) s.d->mDialog = nullptr;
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

// It asks GetItemCount 0x701f5a and IsWorn 0x70249c of the grid, each side of its own.
DIFF_TEST(JewelryGrid_PopulateCell, 0x703cde)
{
    OverlayStands stands;
    for (const int variant : {0, 1, 2, 3, 4}) {
        RunGrid(ctx, "variant " + N(variant), [&](GridScene &s) {
            s.TakeWindow();
            for (const uint32_t instance : {0x11u, 0x12u, 0x21u}) s.d->mShown.push_back(SkinKeyOf(instance));
            s.d->mSelectWorn = variant != 1;
            s.outfit.Put(kPartAccessory, 0, {0x31, 0x12});
            s.Select({0x21});
            if (variant == 2) s.d->mDialog = nullptr;
            if (variant == 3) s.owner.outfit = nullptr;
            if (variant == 4) s.outfit.keys.clear(); // nothing is worn
            GridCell cell;
            s.CallBool("PopulateCell, an empty cell", kGridPopulateCell, &cell, 0u);
            s.CallBool("CreateCell", kGridCreateCell, s.window.get(), &cell);
            for (const uint32_t index : {0u, 1u, 2u, 3u}) {
                s.CallBool("PopulateCell", kGridPopulateCell, &cell, index);
                s.Dump("populated");
            }
            for (const uint32_t instance : {0x11u, 0x12u}) {
                const Key key = SkinKeyOf(instance);
                Log("worn " + N(s.Call<bool>(kGridIsWorn, &key)));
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

DIFF_TEST(JewelryGrid_Refill, 0x702bf0)
{
    OverlayStands stands;
    const Key anotherTone{5, 6, 7, 9};
    for (int variant = 0; variant < 18; ++variant) {
        for (const bool allBins : {false, true}) {
            RunGrid(ctx, "variant " + N(variant) + " all bins " + N(allBins), [&](GridScene &s) {
                s.TakeWindow();
                s.AddAll();
                s.Add({0x99});
                s.Select({0x11, 0x21});
                s.d->mCurrentPage = 1;
                if (variant == 1) s.d->mShowAll = true;
                if (variant == 2) s.d->mWindow = nullptr;
                if (variant == 3) s.outfit.genders = 1;
                if (variant == 4) s.outfit.ages = 0x10;
                if (variant == 5) s.outfit.species = 2;
                if (variant == 6) s.outfit.species = 2, s.d->mShowAll = true;
                if (variant == 7) s.overlays[0x11]->skinTone = s.outfit.skinTone, s.overlays[0x12]->skinTone = anotherTone;
                if (variant == 8) s.overlays[0x11]->hairTone = s.outfit.hairTone, s.overlays[0x12]->hairTone = anotherTone;
                if (variant == 9) s.d->mDialog = nullptr;
                if (variant == 10) s.owner.outfit = nullptr;
                if (variant == 11) s.owner.bins.clear();
                if (variant == 12) s.overlays[0x11]->key.resource ^= 1; // it is shown under the key it says it has
                if (variant == 13) s.overlays[0x11]->hairTone.instance = 1, s.d->mShowAll = true;
                if (variant == 14) s.overlays[0x11]->skinTone.instance = 1, s.d->mShowAll = true;
                if (variant == 15) s.d->mSelectWorn = true, s.outfit.Put(kPartAccessory, 0, {0x12});
                if (variant == 16) s.d->mShowAll = true, s.outfit.genders = 0;
                if (variant == 17) s.d->mShowAll = true, s.outfit.ages = 0;
                s.CallVoid("Refill", kGridRefill, uint32_t(allBins));
                s.Dump("refilled");
                if (variant < 3) {
                    cc_test::CallSlot<void>(s.Face(kJewelryFace), 16); // LayoutCells (0x660a04, a folded body)
                    s.Dump("laid out");
                }
                if (variant == 0) {
                    Expect(s, s.d->mShown.size() == (allBins ? 5u : 3u), "the overlays that fit are shown");
                    Expect(s, s.d->mThumbnails.size() == s.d->mShown.size(), "each has a thumbnail");
                    Expect(s, s.d->mCellWidth == 40, "the cell is measured");
                }
                s.Select({0x11});
                s.d->mMaxCells[0] = 2;
                s.window.width = s.mainWindow.width = 130; // few enough cells for a second page when much is shown
                s.d->mCurrentPage = 1;
                s.CallVoid("Refill", kGridRefill, uint32_t(allBins));
                s.Dump("refilled again");
            });
        }
    }
}

DIFF_TEST(JewelryGrid_OnCommand, 0x705350)
{
    OverlayStands stands;
    for (int variant = 0; variant < 14; ++variant) {
        for (const uint32_t state : {0u, 1u, 2u}) {
            RunGrid(ctx, "variant " + N(variant) + " state " + N(state), [&](GridScene &s) {
                s.TakeWindow();
                s.AddAll();
                s.d->mShowAll = variant >= 4;
                s.Fill(true);
                s.Select({0x11, 0x12});
                uint32_t command = Thumbnail::kCommandThumbnailClick, index = 1; // 0x21
                if (variant == 1) s.d->mAllowDeselect = true;
                if (variant == 2) s.d->mMultiSelect = true;
                if (variant == 3) s.d->mDialog = nullptr;
                if (variant == 5) s.Select({0x16, 0x17, 0x31}); // 0x17 is no accessory: stays
                if (variant == 6) s.d->mSelectedNames = "t1", s.skins.erase(0x21); // not read: kept
                if (variant == 7) s.d->mShown.push_back(SkinKeyOf(0x99)), s.Select({0x99}); // no overlay: stays
                if (variant == 8) index = uint32_t(s.d->mShown.size());
                if (variant == 9) command = 0x1234;
                if (variant == 10) command = kCommandButton, index = 0x1234;
                if (variant == 11) s.d->mAllowDeselect = true, index = 0;
                if (variant == 12) s.Counted([&s] { s.d->mThumbnails[SkinKeyOf(0x31)] = nullptr; });
                if (variant == 13) index = 0;
                WindowMessage message = Message(0, command, index, state);
                s.CallBool("OnCommand", kGridOnCommand, s.window.get(), &message);
                s.Dump("clicked");
                if (variant == 0 && state == 1) {
                    Expect(s, s.d->mSelected.size() == 1 && s.d->mSelected.count(SkinKeyOf(0x21)) == 1, "one is left selected");
                    Expect(s, std::string(s.d->mSelectedNames.c_str()) == "t33", "its family is remembered");
                    Expect(s, Logged("owner.OnSelectionChanged()"), "the dialog hears of it");
                }
                alignas(GZServiceString) uint8_t bytes[sizeof(GZServiceString)];
                auto *names = reinterpret_cast<GZServiceString *>(bytes);
                const void *answered = s.Call<void *>(kGridGetSelectedNames, names);
                Log("names " + std::string(names->c_str()) + " " + N(answered == names));
                names->~GZServiceString();
            });
        }
    }
}

// ---- cTSWinProcJewelryThumbnail ------------------------------------------------------------------------------------

const Entry kThumbnailConstructor{0x7011c6, 0, -1, &cTSWinProcJewelryThumbnail_Constructor};
const Entry kThumbnailDeletingDestructor{0x70146d, 0, 5, Code(&TA::DeletingDestructor)};
const Entry kThumbnailQueryInterface{0x702bab, 0, 0, Code(&TA::QueryInterface)};
const Entry kThumbnailRefresh{0x702f92, 8, 10, Code(&TA::Refresh)};

struct ThumbnailScene;
ThumbnailScene *gThumbnailScene = nullptr;

struct ThumbnailScene : Scene<Thumbnail> {
    OwnerThing owner;
    ButtonThing button{"button", Thumbnail::kButtonWindow};
    BitmapThing picture{"picture", Thumbnail::kPictureWindow}, frame{"frame", Thumbnail::kFrameWindow},
        badge{"badge", Thumbnail::kProductBadgeWindow};
    Thing drawn{"drawn"}, fitted{"fitted"}, mask{"mask"}, badgeImage{"badgeImage"};
    bool pictureDrawn = true, badgeLoads = true;
    OverlayThing *overlay;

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
        overlay = &NewOverlay(*this, 0x11);
        overlay->ages = 0x10;
        overlay->genders = 1;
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
        d->mOwner = owner.As<jewelry::cITSJewelryBuyer>();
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
bool __cdecl StandOverlayThumbnail(const cGZPersistResourceKey *key, uint32_t age, uint32_t gender, uint32_t species,
                                   uint32_t iid, void **out)
{
    Log("GetOverlayThumbnail(" + KeyText(key) + "," + N(age) + "," + N(gender) + "," + N(species) + "," + Hex(iid) + ")");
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
    shape::StandIn overlayThumbnail{0x74dfc7, &GetOverlayThumbnail, &StandOverlayThumbnail};
    shape::StandIn post{0xb6dfe0, &PostWindowMessageWords, &StandPostWords};
};

void RunThumbnail(difftest::Context &ctx, const std::string &what, const std::function<void(ThumbnailScene &)> &body)
{
    Both<ThumbnailScene>(ctx, what, body);
}

DIFF_TEST(JewelryThumbnail_Lifetime, 0x7011c6)
{
    ThumbnailStands stands;
    RunThumbnail(ctx, "constructed", [](ThumbnailScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Thumbnail::kOriginalVTable}, {8, Thumbnail::kOriginalFaceVTable}});
    });
    DestroyedByEither<ThumbnailScene, Thumbnail>(ctx, 0x7013b2, &cTSWinProcJewelryThumbnail_Destructor,
                                                 kThumbnailDeletingDestructor, [](ThumbnailScene &s) { s.TakeAll(); });
}

DIFF_TEST(JewelryThumbnail_QueryInterface, 0x702bab)
{
    ThumbnailStands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSWinProcJewelryThumbnail::kIid, cIGZWinProc::kIid, 0xdeadbeefu})
        RunThumbnail(ctx, "iid " + Hex(iid),
                     [&](ThumbnailScene &s) { AskInterface(s, kThumbnailQueryInterface, iid, {8}); });
}

// By their slots: OnGenMessage5 0x6d3488 (6), OnGenMessage6 0x6d39c8 (7) and OnCommand 0x6d38c0 (13); through the face
// SetKey 0x6d1cda (3), SetSelected 0x6d234a (7), IsSelected 0x6d0bc9 (8) and SetEnabled 0x6d1d0a (9).
DIFF_TEST(JewelryThumbnail_Face, 0x6d1cda)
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

DIFF_TEST(JewelryThumbnail_Refresh, 0x702f92)
{
    ThumbnailStands stands;
    const std::pair<uint32_t, uint32_t> badgeWindow{Thumbnail::kProductBadgeWindow, cIGZWinBitmap::kIID};
    const std::pair<uint32_t, uint32_t> frameWindow{Thumbnail::kFrameWindow, cIGZWinBitmap::kIID};
    for (int variant = 0; variant < 19; ++variant) {
        RunThumbnail(ctx, "variant " + N(variant), [&](ThumbnailScene &s) {
            s.TakeAll();
            uint16_t &product = s.overlay->product;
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
            if (variant == 18) s.overlay->ages = 0x20, s.overlay->genders = 2;
            s.CallVoid("Refresh", kThumbnailRefresh);
            if (variant == 0) {
                Expect(s, Logged("GetOverlayThumbnail(" + KeyText(&s.d->mKey) + ",4,1,0,"), "the overlay's picture is asked for");
                Expect(s, Logged("picture.SetImage(") && Logged("button.SetTooltip(\"$45\")"), "it and the price are shown");
            }
        });
    }
}

} // namespace
} // namespace clothing_test
