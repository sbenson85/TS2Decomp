// Differential tests for the grids of the pet dialogs and what their cells show (lane 261226o; src/ui/): the neighbours
// (cTSWinProcSimGrid), the collars (cTSWinProcCollarGrid) and the looks of a contained pet
// (cTSWinProcPurchaseContainedPetGrid). What a pet has learned: tests/ui_winproc_pet_learned_grid.cpp. The world, how the
// sides are run and what is compared: tests/ui_clothing_dialogs_fx.h, tests/ui_pet_grids_fx.h, tests/ui_pet_looks_fx.h. The bodies folded with
// other classes' are run through the vtables; the grids run on cTSWinProcGrid, each side's own.
//
// Narrowings (what the original does that is not compared; the last addresses are the instructions):
//  - Getters, calls without an effect, are not compared: neither their number nor their order.
//  - 0x7c6d56, 0x7c5733, 0x7c766e (the grids' constructors): a grid's cell size (+0x2c, +0x30) and the distances its window
//    tells it (+0xac to +0x11b), which cTSWinProcGrid's constructor leaves unwritten (it writes +0x28 at 0x7464a0, then
//    +0x34), start at zero on both sides.
//  - 0x7c582d (cTSWinProcCollarGrid::CreateThumbnail): the thumbnail's cart (+0x20), unwritten until PopulateCell gives it
//    one, starts at zero on both sides: the fields end with +0x1c, 0x7c5863.
// Preconditions (what the original reads through unchecked):
//  - 0x7c587a (cTSWinProcCollarGrid::GetSelectedCollar): a selection is among the collars, 0x7c5892 throws past the end.
//  - 0x7c589b (cTSWinProcCollarGrid::GetSelectedKey): a selection is among the collars, 0x7c58ba throws past the end.
//  - 0x7c7a61 (cTSWinProcPurchaseContainedPetGrid::GetItemCount): the catalogue, which LoadMaterials makes, 0x7c7a67.
//  - 0x7da8b6 (cTSWinProcSimGridThumbnail::Refresh): with a mark, a neighbour the manager knows, 0x7da9cf.
//
// Bool arguments are 0 or 1, as the callers pass them.

#include "ui_overlay_fx.h"
#include "ui_pet_grids_fx.h"
#include "ui_pet_looks_fx.h"

#include "ui/cTSWinProcCollarGrid.h"
#include "ui/cTSWinProcJewelryPurchaseDialog.h"
#include "ui/cTSWinProcPurchaseContainedPetGrid.h"
#include "ui/cTSWinProcSimGrid.h"

namespace clothing_test {
namespace {

using SimGrid = cTSWinProcSimGrid;
using SimThumbnail = cTSWinProcSimGridThumbnail;
using CollarGrid = cTSWinProcCollarGrid;
using CollarThumbnail = cTSWinProcCollarThumbnail;
using PetGrid = cTSWinProcPurchaseContainedPetGrid;
using PetThumbnail = cTSWinProcPetThumbnail;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSimGridThumbnail+0", SimThumbnail::kOriginalVTable, &SimThumbnail::OwnVTable},
    {"cTSWinProcSimGrid+0", SimGrid::kOriginalVTable, &SimGrid::OwnVTable},
    {"cTSWinProcSimGrid+8", SimGrid::kOriginalGridVTable, &SimGrid::OwnGridVTable},
    {"cTSWinProcSimGrid+c", SimGrid::kOriginalMsgTargetVTable, &SimGrid::OwnMsgTargetVTable},
    {"cTSWinProcCollarThumbnail+0", CollarThumbnail::kOriginalVTable, &CollarThumbnail::OwnVTable},
    {"cTSWinProcCollarGrid+0", CollarGrid::kOriginalVTable, &CollarGrid::OwnVTable},
    {"cTSWinProcCollarGrid+8", CollarGrid::kOriginalGridVTable, &CollarGrid::OwnGridVTable},
    {"cTSWinProcCollarGrid+c", CollarGrid::kOriginalMsgTargetVTable, &CollarGrid::OwnMsgTargetVTable},
    {"cTSWinProcPetThumbnail+0", PetThumbnail::kOriginalVTable, &PetThumbnail::OwnVTable},
    {"cTSWinProcPurchaseContainedPetGrid+0", PetGrid::kOriginalVTable, &PetGrid::OwnVTable},
    {"cTSWinProcPurchaseContainedPetGrid+8", PetGrid::kOriginalGridVTable, &PetGrid::OwnGridVTable},
    {"cTSWinProcPurchaseContainedPetGrid+c", PetGrid::kOriginalMsgTargetVTable, &PetGrid::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- cTSWinProcSimGridThumbnail --------------------------------------------------------------------------------------

using STA = cTSWinProcSimGridThumbnailAdapters;
const Entry kSimThumbQuery{0x7da88c, 0, 0, Code(&STA::QueryInterface)}, kSimThumbComes{0x7daa57, 0, 6, Code(&STA::OnGenMessage5)},
    kSimThumbGoes{0x7daaf6, 0, 7, Code(&STA::OnGenMessage6)}, kSimThumbSet{0x7daa41, 0, -1, Code(&STA::SetNeighbor)},
    kSimThumbRefresh{0x7da8b6, 0, -1, Code(&STA::Refresh)}, kSimThumbFindMark{0x7da813, 0, -1, Code(&STA::FindMark)},
    kSimThumbDelete{0x7c6e88, 0, 5, Code(&STA::DeletingDestructor)};

template <bool ByGrid> struct SimThumbSceneOf : ThumbnailScene<SimThumbnail> {
    NeighborThing *rex, *lola;
    SimThumbSceneOf(difftest::Context &context, int whichSide, bool directRoute)
        : ThumbnailScene(context, whichSide, directRoute, kSimThumbDelete)
    {
        const InFake inFake;
        rex = &pets.New(7, "Rex");
        lola = &pets.New(8, "Lola");
        lola->gender = 0;
        if (ByGrid)
            MakeByGrid({0x7c6ed3, 0, -1, Code(&cTSWinProcSimGridAdapters::CreateThumbnail)});
        else
            Make({0x7c6d96, 0, -1, &cTSWinProcSimGridThumbnail_Constructor});
    }
    std::string Fields() override
    {
        std::string text = CellText(*d) + " mask " + RefText(d->mMask) + " neighbor " + N(d->mNeighborId) + " id " +
                           N(cc_test::CallSlot<uint32_t>(object, 25)) + " marks";
        for (const auto &[id, mark] : d->mMarks) text += " " + Hex(id) + ":" + RefText(mark);
        return text;
    }
};

using SimThumbScene = SimThumbSceneOf<false>;

DIFF_TEST(PetGrids_SimThumbnail, 0x7da8b6)
{
    PetStands stands;
    Both<SimThumbSceneOf<true>>(ctx, "made by a grid", [](SimThumbSceneOf<true> &s) {
        s.Dump("made");
        s.Attach(kSimThumbComes);
        s.CallVoid("SetNeighbor", kSimThumbSet, 7u, 1u);
        s.Dump("shown");
    });
    Both<SimThumbScene>(ctx, "constructed", [](SimThumbScene &s) {
        LogTables(s, {{0, SimThumbnail::kOriginalVTable}});
        for (const uint32_t iid : {1u, SimThumbnail::kIID, cTSWinProcGridThumbnail::kIID, 0xdeadbeefu})
            AskInterface(s, kSimThumbQuery, iid, {}, iid != 1);
        s.CallVoid("before a window", kSimThumbSet, 7u, 1u);
        WindowMessage message = Message(0);
        s.CallBool("no window", kSimThumbComes, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 9; ++variant) {
        Both<SimThumbScene>(ctx, "variant " + N(variant), [&](SimThumbScene &s) {
            if (variant == 1) s.without = {1};
            if (variant == 2) s.without = {2};
            if (variant == 3) s.without = {3, 0xdd, 0xee};
            if (variant == 4) s.without = {0xee};
            if (variant == 5) s.pets.hasThumbnails = false;
            if (variant == 6) s.pets.draws = false;
            if (variant == 7) s.rex->gender = 2; // of neither
            if (variant == 8) s.pets.hasManager = false, s.without = {0xdd, 0xee};
            s.Attach(kSimThumbComes);
            s.Dump("came");
            s.CallVoid("SetNeighbor", kSimThumbSet, 7u, 0u);
            s.Dump("not refreshed");
            s.CallVoid("Refresh", kSimThumbRefresh);
            s.CallVoid("SetNeighbor", kSimThumbSet, 8u, 1u);
            if (s.d->mMarks.empty()) s.CallVoid("nobody", kSimThumbSet, 9u, 1u);
            s.CallVoid("FindMark, another child", kSimThumbFindMark, 7u);
            s.CallVoid("FindMark, again", kSimThumbFindMark, 0xddu);
            if (variant == 0) {
                Expect(s, Logged("SetTooltip(\"Rex!\")"), "the tooltip is the name");
                Expect(s, Logged("ApplyAlphaMask("), "the picture is cut");
                Expect(s, s.d->mMarks.size() >= 2, "both marks are found");
            }
            s.Dump("shown");
            s.Detach(kSimThumbGoes);
            s.Dump("gone");
            s.Attach(kSimThumbComes);
        });
    }
    DestroyedByEither<SimThumbScene, SimThumbnail>(ctx, 0x7c6e13, &cTSWinProcSimGridThumbnail_Destructor, kSimThumbDelete,
                                                   [](SimThumbScene &s) {
                                                       s.Attach(kSimThumbComes);
                                                       s.CallVoid("SetNeighbor", kSimThumbSet, 7u, 1u);
                                                   });
}

// ---- cTSWinProcSimGrid -----------------------------------------------------------------------------------------------

using SGA = cTSWinProcSimGridAdapters;
const Entry kSimGridQuery{0x7c6f80, 0, 0, Code(&SGA::QueryInterface)}, kSimGridGoes{0x7c7095, 0, 7, Code(&SGA::OnGenMessage6)},
    kSimGridCount{0x7c6f3a, 0, 25, Code(&SGA::GetItemCount)}, kSimGridPopulate{0x7c7015, 0, 27, Code(&SGA::PopulateCell)},
    kSimGridIndex{0x7c6f05, 0, 31, Code(&SGA::GetItemIndex)}, kSimGridValid{0x7c6ea7, 0, 32, Code(&SGA::IsValidItemId)},
    kSimGridSet{0x7c6fd0, 0, -1, Code(&SGA::SetIds)}, kSimGridCopy{0x7c6d11, 0, -1, Code(&SGA::CopyIds)},
    kSimGridNeighbor{0x7c6f53, 0, -1, Code(&SGA::GetNeighborId)},
    kSimGridSelect{0x7c6fbe, 0, -1, Code(&SGA::SelectNeighbor)},
    kSimGridDelete{0x7c6e66, 0, 5, Code(&SGA::DeletingDestructor)};

struct SimGridScene : GridScene<SimGrid> {
    SimGrid::IdVector ids{7, 8, 9, 10, 11, 12, 13};
    SimGridScene(difftest::Context &context, int whichSide, bool directRoute)
        : GridScene(context, whichSide, directRoute, kSimGridDelete)
    {
        const InFake inFake;
        for (uint16_t id = 7; id < 14; ++id) pets.New(id, "pet" + N(id));
        names[&ids] = "ids";
        Make({0x7c6d56, 0, -1, &cTSWinProcSimGrid_Constructor});
        MadeGrid();
    }
    std::string Fields() override
    {
        std::string text = GridText(*d) + " shared " + Tag(d->mSharedIds) + " own";
        for (const int32_t id : d->mOwnIds) text += " " + N(id);
        return text;
    }
    void Ask()
    {
        Log("count " + N(Call<uint32_t>(kSimGridCount)));
        for (const uint32_t index : {0u, 1u, 6u, 7u}) Log("neighbor " + N(Call<int32_t>(kSimGridNeighbor, index)));
        for (const uint32_t id : {7u, 13u, 14u, 0u})
            Log("item " + N(id) + " " + Hex(Call<uint32_t>(kSimGridIndex, id)) + " " + N(Call<bool>(kSimGridValid, id)));
    }
};

DIFF_TEST(PetGrids_SimGrid, 0x7c6fd0)
{
    PetStands stands;
    Both<SimGridScene>(ctx, "constructed", [](SimGridScene &s) {
        LogTables(s, {{0, SimGrid::kOriginalVTable}, {8, SimGrid::kOriginalGridVTable}, {0xc, SimGrid::kOriginalMsgTargetVTable}});
        for (const uint32_t iid : {1u, SimGrid::kIID, cITSWinProcGrid::kIID, 0xdeadbeefu})
            AskInterface(s, kSimGridQuery, iid, {8, 0xc}, iid != 1);
        s.Ask();
    });
    for (const bool copies : {false, true}) {
        for (const bool refreshes : {false, true}) {
            Both<SimGridScene>(ctx, "copies " + N(copies) + " refreshes " + N(refreshes), [&](SimGridScene &s) {
                s.TakeWindow();
                s.CallVoid("SetIds", kSimGridSet, &s.ids, uint32_t(copies), uint32_t(refreshes));
                s.Dump("set");
                if (refreshes) Expect(s, s.d->mVisibleCellCount == 6, "a page is full");
                s.Ask();
                s.CallVoid("SelectNeighbor", kSimGridSelect, 13u);
                s.CallVoid("SelectNeighbor, none", kSimGridSelect, 99u);
                s.Dump("selected");
                s.CallVoid("SelectNeighbor", kSimGridSelect, 8u);
                s.CallVoid("CopyIds", kSimGridCopy, &s.ids, uint32_t(refreshes));
                s.Dump("copied");
                s.CallVoid("SetIds", kSimGridSet, &s.ids, 0u, uint32_t(refreshes));
                s.Dump("shared");
                s.CallVoid("SetIds, none", kSimGridSet, static_cast<void *>(nullptr), uint32_t(copies), uint32_t(refreshes));
                s.Dump("none");
                s.CallVoid("CopyIds", kSimGridCopy, &s.ids, 1u);
                s.CallVoid("CopyIds, none", kSimGridCopy, static_cast<void *>(nullptr), 1u);
                s.Ask();
            });
        }
    }
    Both<SimGridScene>(ctx, "cells", [](SimGridScene &s) {
        s.TakeWindow();
        s.CallVoid("SetIds", kSimGridSet, &s.ids, 0u, 0u);
        s.Populate(kSimGridPopulate, {0, 5, 6, 7});
        Expect(s, Logged("SetTooltip(\"pet7!\")"), "a cell shows its neighbour");
        s.LayOut();
        WindowMessage message = Message(0);
        s.CallBool("goes", kSimGridGoes, s.window.get(), &message);
        s.Dump("gone");
        s.CallVoid("CopyIds", kSimGridCopy, &s.ids, 0u);
        s.CallBool("goes", kSimGridGoes, s.window.get(), &message);
    });
    DestroyedByEither<SimGridScene, SimGrid>(ctx, 0x7c6de9, &cTSWinProcSimGrid_Destructor, kSimGridDelete, [](SimGridScene &s) {
        s.TakeWindow();
        s.CallVoid("CopyIds", kSimGridCopy, &s.ids, 1u);
    });
}

// ---- cTSWinProcCollarThumbnail ---------------------------------------------------------------------------------------

using CTA = cTSWinProcCollarThumbnailAdapters;
const Entry kCollarThumbQuery{0x7c59cb, 0, 0, Code(&CTA::QueryInterface)},
    kCollarThumbComes{0x7c5bcf, 0, 6, Code(&CTA::OnGenMessage5)}, kCollarThumbGoes{0x7c5c56, 0, 7, Code(&CTA::OnGenMessage6)},
    kCollarThumbSet{0x7c5b01, 0, -1, Code(&CTA::SetCollar)}, kCollarThumbRefresh{0x7c59f5, 0, -1, Code(&CTA::Refresh)},
    kCollarThumbDelete{0x7c580e, 0, 5, Code(&CTA::DeletingDestructor)};

// fakes: jewelry::cITSShoppingCart
struct CartThing : Thing {
    using Cart = jewelry::cITSShoppingCart;
    std::set<uint32_t> inside, owned;
    CartThing() : Thing("cart")
    {
        Spy(&Cart::Contains, "Contains", [this](const uint32_t *a) { return Has(inside, a); });
        Spy(&Cart::IsOwned, "IsOwned", [this](const uint32_t *a) { return Has(owned, a); });
    }
    static uint32_t Has(const std::set<uint32_t> &keys, const uint32_t *a)
    {
        return uint32_t(keys.count(reinterpret_cast<const Key *>(a[0])->instance));
    }
};

// A thumbnail that the grid's CreateThumbnail made: the class has no constructor of its own in the game.
struct CollarThumbScene : ThumbnailScene<CollarThumbnail> {
    CartThing *cart;
    OverlayThing *collar, *other;
    CollarThumbScene(difftest::Context &context, int whichSide, bool directRoute)
        : ThumbnailScene(context, whichSide, directRoute, kCollarThumbDelete)
    {
        {
            const InFake inFake;
            cart = &New<CartThing>();
            collar = &NewOverlay(*this, 0x11);
            other = &NewOverlay(*this, 0x12);
            cart->inside = {0x11};
            cart->owned = {0x12};
        }
        MakeByGrid({0x7c582d, 0, -1, Code(&cTSWinProcCollarGridAdapters::CreateThumbnail)});
        d->mCart = nullptr; // see the narrowings
    }
    std::string Fields() override
    {
        return CellText(*d) + " index " + N(d->mIndex) + "=" + N(cc_test::CallSlot<uint32_t>(object, 25)) + " collar " +
               Tag(d->mCollar) + " mask " + RefText(d->mMask) + " cart " + Tag(d->mCart);
    }
};

DIFF_TEST(PetGrids_CollarThumbnail, 0x7c59f5)
{
    PetStands stands;
    Both<CollarThumbScene>(ctx, "constructed", [](CollarThumbScene &s) {
        LogTables(s, {{0, CollarThumbnail::kOriginalVTable}});
        for (const uint32_t iid : {1u, CollarThumbnail::kIID, cTSWinProcGridThumbnail::kIID, 0xdeadbeefu})
            AskInterface(s, kCollarThumbQuery, iid, {}, iid != 1);
        s.CallVoid("before a window", kCollarThumbSet, 1u, s.collar->mesh.get());
        WindowMessage message = Message(0);
        s.CallBool("no window", kCollarThumbComes, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 7; ++variant) {
        Both<CollarThumbScene>(ctx, "variant " + N(variant), [&](CollarThumbScene &s) {
            if (variant == 1) s.without = {1};
            if (variant == 2) s.without = {2};
            if (variant == 3) s.pets.draws = false;
            if (variant == 4) s.cart->owned = {0x11};
            if (variant != 5) s.d->mCart = s.cart->As<jewelry::cITSShoppingCart>();
            s.Attach(kCollarThumbComes);
            s.Dump("came");
            s.CallVoid("Refresh", kCollarThumbRefresh);
            s.CallVoid("SetCollar", kCollarThumbSet, 3u, s.collar->mesh.get());
            if (variant == 0) {
                Expect(s, Logged("cart.Contains("), "the cart is asked");
                Expect(s, Logged("ApplyAlphaMask("), "the picture is cut");
            }
            s.Dump("shown");
            s.CallVoid("SetCollar", kCollarThumbSet, 4u, s.other->mesh.get());
            s.CallVoid("Refresh", kCollarThumbRefresh);
            s.CallVoid("SetCollar, none", kCollarThumbSet, 5u, static_cast<void *>(nullptr));
            s.CallVoid("SetCollar", kCollarThumbSet, 4u, s.other->mesh.get());
            s.Detach(kCollarThumbGoes);
            s.Dump("gone");
        });
    }
    DestroyedByEither<CollarThumbScene, CollarThumbnail>(ctx, 0x7c57a8, &cTSWinProcCollarThumbnail_Destructor,
                                                         kCollarThumbDelete, [](CollarThumbScene &s) {
                                                             s.Attach(kCollarThumbComes);
                                                             s.CallVoid("SetCollar", kCollarThumbSet, 3u, s.collar->mesh.get());
                                                         });
}

// ---- cTSWinProcCollarGrid --------------------------------------------------------------------------------------------

using CGA = cTSWinProcCollarGridAdapters;
const Entry kCollarGridConstructor{0x7c5733, 0, -1, &cTSWinProcCollarGrid_Constructor},
    kCollarGridQuery{0x7c598d, 0, 0, Code(&CGA::QueryInterface)},
    kCollarGridPopulate{0x7c5b3d, 0, 27, Code(&CGA::PopulateCell)}, kCollarGridSet{0x7c5b17, 0, -1, Code(&CGA::SetCollars)},
    kCollarGridCollar{0x7c587a, 0, -1, Code(&CGA::GetSelectedCollar)}, kCollarGridKey{0x7c589b, 0, -1, Code(&CGA::GetSelectedKey)},
    kCollarGridSelected{0x7c58e2, 0, -1, Code(&CGA::GetSelectedCollars)},
    kCollarGridDelete{0x7c57ec, 0, 5, Code(&CGA::DeletingDestructor)};

struct CollarGridScene : GridScene<CollarGrid> {
    CartThing *cart;
    CollarVector collars;
    CollarGridScene(difftest::Context &context, int whichSide, bool directRoute, bool hasWindow = false)
        : GridScene(context, whichSide, directRoute, kCollarGridDelete)
    {
        {
            const InFake inFake;
            cart = &New<CartThing>();
            cart->inside = {0x12};
            for (uint32_t instance = 0x11; instance < 0x19; ++instance)
                collars.emplace_back(NewOverlay(*this, instance).mesh.As<nTSCASCore::cITSMeshOverlayEntry>());
            names[&collars] = "collars";
        }
        GenThing *gen;
        {
            const InFake inFake;
            gen = &New<GenThing>("gen", 0x55u);
        }
        Make(kCollarGridConstructor, hasWindow ? gen->get() : nullptr);
        MadeGrid();
    }
    ~CollarGridScene()
    {
        const InFake inFake;
        collars.clear();
        collars.shrink_to_fit();
    }
    std::string Fields() override
    {
        return GridText(*d) + " collars " + Tag(d->mCollars) + " cart " + Tag(d->mCart) + " count " +
               N(cc_test::CallSlot<uint32_t>(object, 25));
    }
    void AskSelected()
    {
        Log("collar " + Tag(Call<void *>(kCollarGridCollar)));
        Key key{1, 2, 3, 4};
        CallBool("key", kCollarGridKey, &key);
        Log(KeyText(&key));
        CollarVector chosen;
        CallVoid("GetSelectedCollars", kCollarGridSelected, &chosen);
        for (const auto &collar : chosen) Log("chosen " + RefText(collar));
        Counted([&chosen] { CollarVector().swap(chosen); });
    }
};
struct CollarGridOnWindow : CollarGridScene {
    CollarGridOnWindow(difftest::Context &context, int whichSide, bool directRoute)
        : CollarGridScene(context, whichSide, directRoute, true)
    {
    }
};

DIFF_TEST(PetGrids_CollarGrid, 0x7c5b17)
{
    PetStands stands;
    Both<CollarGridScene>(ctx, "constructed", [](CollarGridScene &s) {
        LogTables(s, {{0, CollarGrid::kOriginalVTable},
                      {8, CollarGrid::kOriginalGridVTable},
                      {0xc, CollarGrid::kOriginalMsgTargetVTable}});
        for (const uint32_t iid : {1u, CollarGrid::kIID, cITSWinProcGrid::kIID, 0xdeadbeefu})
            AskInterface(s, kCollarGridQuery, iid, {8, 0xc}, iid != 1);
        s.AskSelected();
    });
    Both<CollarGridOnWindow>(ctx, "on a window", [](CollarGridScene &s) {
        Expect(s, Logged("gen.SetWinProc("), "the window has its procedure");
        s.Dump("made");
    });
    for (const bool hasCart : {true, false}) {
        Both<CollarGridScene>(ctx, "cart " + N(hasCart), [&](CollarGridScene &s) {
            s.TakeWindow();
            if (hasCart) s.d->mCart = s.cart->As<jewelry::cITSShoppingCart>();
            s.CallVoid("SetCollars", kCollarGridSet, &s.collars);
            s.Dump("set");
            s.AskSelected();
            s.Select(1);
            s.AskSelected();
            s.Select(0);
            s.Select(7);
            s.AskSelected();
            s.Populate(kCollarGridPopulate, {0, 1, 7, 8});
            s.LayOut();
            s.Select(8); // past the end: GetSelectedCollars leaves it out
            CollarVector chosen;
            s.CallVoid("GetSelectedCollars", kCollarGridSelected, &chosen);
            Log("chosen " + N(chosen.size()));
            s.Counted([&chosen] { CollarVector().swap(chosen); });
            s.CallVoid("SetCollars, none", kCollarGridSet, static_cast<void *>(nullptr));
            s.CallVoid("GetSelectedCollars", kCollarGridSelected, &chosen);
            s.Dump("none");
        });
    }
    DestroyedByEither<CollarGridScene, CollarGrid>(ctx, 0x7c578f, &cTSWinProcCollarGrid_Destructor, kCollarGridDelete,
                                                   [](CollarGridScene &s) {
                                                       s.TakeWindow();
                                                       s.CallVoid("SetCollars", kCollarGridSet, &s.collars);
                                                   });
}

// ---- cTSWinProcPetThumbnail and cTSWinProcPurchaseContainedPetGrid ---------------------------------------------------

using PTA = cTSWinProcPetThumbnailAdapters;
const Entry kPetThumbQuery{0x7c7a95, 0, 0, Code(&PTA::QueryInterface)}, kPetThumbComes{0x7c7d86, 0, 6, Code(&PTA::OnGenMessage5)},
    kPetThumbCommand{0x7c7dc4, 0, 13, Code(&PTA::OnCommand)}, kPetThumbSet{0x7c7b24, 0, -1, Code(&PTA::SetMaterial)},
    kPetThumbDelete{0x7c7792, 0, 5, Code(&PTA::DeletingDestructor)};

struct PetThumbScene : ThumbnailScene<PetThumbnail> {
    std::unique_ptr<Contained> contained;
    PetThumbScene(difftest::Context &context, int whichSide, bool directRoute)
        : ThumbnailScene(context, whichSide, directRoute, kPetThumbDelete)
    {
        {
            const InFake inFake;
            contained = std::make_unique<Contained>(*this);
        }
        MakeByGrid({0x7c7a1c, 0, -1, Code(&cTSWinProcPurchaseContainedPetGridAdapters::CreateThumbnail)});
    }
    std::string Fields() override
    {
        return CellText(*d) + " index " + N(d->mIndex) + "=" + N(cc_test::CallSlot<uint32_t>(object, 25));
    }
};

DIFF_TEST(PetGrids_PetThumbnail, 0x7c7b24)
{
    PetStands stands;
    Both<PetThumbScene>(ctx, "constructed", [](PetThumbScene &s) {
        LogTables(s, {{0, PetThumbnail::kOriginalVTable}});
        for (const uint32_t iid : {1u, PetThumbnail::kIID, cTSWinProcGridThumbnail::kIID, 0xdeadbeefu})
            AskInterface(s, kPetThumbQuery, iid, {}, iid != 1);
        WindowMessage message = Message(0);
        s.CallBool("no window", kPetThumbComes, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 6; ++variant) {
        Both<PetThumbScene>(ctx, "variant " + N(variant), [&](PetThumbScene &s) {
            void *const material = gLooks.materials[0]->get();
            s.contained->cheats = variant == 1;
            if (variant == 2) s.without = {2};
            if (variant == 3) s.pets.hasThumbnails = false;
            if (variant == 4) s.pets.draws = false;
            if (variant != 5) s.Attach(kPetThumbComes);
            s.CallVoid("SetMaterial", kPetThumbSet, 4u, s.contained->selector.get(), material);
            s.Dump("set");
            if (variant == 0) Expect(s, Logged("SetImage(image0)"), "the look is shown");
            if (variant == 1) Expect(s, Logged("0x9001"), "the tooltip has the object's number");
            s.CallVoid("no pet", kPetThumbSet, 5u, static_cast<void *>(nullptr), material);
            s.CallVoid("no look", kPetThumbSet, 6u, s.contained->selector.get(), static_cast<void *>(nullptr));
            // The button is no grid's: its window has no parent for the click to go to.
            for (const uint32_t command : {cTSWinProcGridThumbnail::kCommandButtonClick, 1u}) {
                WindowMessage message = Message(0, command, 3);
                s.CallBool("OnCommand", kPetThumbCommand, s.window.get(), &message);
            }
        });
    }
    DestroyedByEither<PetThumbScene, PetThumbnail>(ctx, 0x601da0, &cTSWinProcGridThumbnail_Destructor, kPetThumbDelete,
                                                   [](PetThumbScene &s) { s.Attach(kPetThumbComes); });
}

using PGA = cTSWinProcPurchaseContainedPetGridAdapters;
const Entry kPetGridConstructor{0x7c766e, 0, -1, &cTSWinProcPurchaseContainedPetGrid_Constructor},
    kPetGridQuery{0x7c7abf, 0, 0, Code(&PGA::QueryInterface)}, kPetGridComes{0x7c7d9b, 0, 6, Code(&PGA::OnGenMessage5)},
    kPetGridCount{0x7c7a61, 0, 25, Code(&PGA::GetItemCount)}, kPetGridPopulate{0x7c7cea, 0, 27, Code(&PGA::PopulateCell)},
    kPetGridLayout{0x7c7afd, 8, 3, Code(&PGA::UpdateLayout)}, kPetGridLoad{0x7c77d3, 0, -1, Code(&PGA::LoadMaterials)},
    kPetGridSelected{0x7c7a6c, 0, -1, Code(&PGA::GetSelectedMaterial)},
    kPetGridDelete{0x7c77b1, 0, 5, Code(&PGA::DeletingDestructor)};

struct PetGridScene : GridScene<PetGrid> {
    std::unique_ptr<Contained> contained;
    PetGridScene(difftest::Context &context, int whichSide, bool directRoute, int lacks = 0)
        : GridScene(context, whichSide, directRoute, kPetGridDelete)
    {
        GenThing *gen;
        {
            const InFake inFake;
            contained = std::make_unique<Contained>(*this);
            gen = &New<GenThing>("gen", 0x55u);
        }
        Make(kPetGridConstructor, lacks == 1 ? nullptr : contained->buyer.get(),
             lacks == 2 ? nullptr : contained->pet.get(), lacks == 3 ? gen->get() : nullptr);
        MadeGrid();
    }
    std::string Fields() override
    {
        std::string text = GridText(*d) + " buyer " + RefText(d->mBuyer) + " pet " + RefText(d->mPet) + " catalogue " +
                           N(static_cast<bool>(d->mCatalog)) + " own";
        for (const auto &material : d->mPetsOwn) text += " " + RefText(material);
        return text;
    }
};
template <int Lacks> struct PetGridWithout : PetGridScene {
    PetGridWithout(difftest::Context &context, int whichSide, bool directRoute)
        : PetGridScene(context, whichSide, directRoute, Lacks)
    {
    }
};

DIFF_TEST(PetGrids_PetGrid, 0x7c77d3)
{
    LooksStands stands;
    Both<PetGridScene>(ctx, "constructed", [](PetGridScene &s) {
        LogTables(s, {{0, PetGrid::kOriginalVTable}, {8, PetGrid::kOriginalGridVTable}, {0xc, PetGrid::kOriginalMsgTargetVTable}});
        for (const uint32_t iid : {1u, PetGrid::kIID, cITSWinProcGrid::kIID, 0xdeadbeefu})
            AskInterface(s, kPetGridQuery, iid, {8, 0xc}, iid != 1);
        Log("selected " + Tag(s.Call<void *>(kPetGridSelected)));
    });
    const auto cannotLoad = [](PetGridScene &s) {
        s.CallBool("LoadMaterials", kPetGridLoad);
        s.Counted([&s] { s.d->mSelectedIds = {2}; }); // of no catalogue
        Log("selected " + Tag(s.Call<void *>(kPetGridSelected)));
    };
    Both<PetGridWithout<1>>(ctx, "no buyer", cannotLoad);
    Both<PetGridWithout<2>>(ctx, "no pet", cannotLoad);
    Both<PetGridWithout<3>>(ctx, "on a window", [](PetGridScene &s) {
        Expect(s, Logged("gen.SetWinProc("), "the window has its procedure");
    });
    for (int variant = 0; variant < 8; ++variant) {
        Both<PetGridScene>(ctx, "variant " + N(variant), [&](PetGridScene &s) {
            if (variant == 1) gLooks.foundInPart = 2;
            if (variant == 2) gLooks.foundInPart = 0;
            if (variant == 3) s.contained->hasSelector = false;
            if (variant == 4) s.contained->hasMaster = false;
            if (variant == 5) s.cells.Set(kCellDesignMode, nullptr);
            if (variant == 6) s.contained->worn.clear();
            if (variant == 7) gLooks.materials[1] = nullptr, gLooks.materials.erase(gLooks.materials.begin() + 1);
            s.CallBool("LoadMaterials", kPetGridLoad);
            s.Dump("loaded");
            s.CallBool("LoadMaterials, again", kPetGridLoad);
            Log("count " + N(s.Call<uint32_t>(kPetGridCount)));
            if (variant == 0) Expect(s, s.Call<uint32_t>(kPetGridCount) == 3, "there are three looks");
            s.TakeWindow();
            s.Populate(kPetGridPopulate, {0, 2, 3});
            s.CallVoid("UpdateLayout", kPetGridLayout);
            s.Dump("laid out");
            Log("selected " + Tag(s.Call<void *>(kPetGridSelected)));
            s.Counted([&s] { s.d->mSelectedIds = {2}; });
            Log("selected " + Tag(s.Call<void *>(kPetGridSelected)));
        });
    }
    for (const bool hasWindow : {true, false}) {
        Both<PetGridScene>(ctx, "window " + N(hasWindow), [&](PetGridScene &s) {
            s.HaveThumbArea();
            s.d->mThumbnailScriptId = 0x71;
            WindowMessage message = Message(0);
            s.CallBool("comes", kPetGridComes, hasWindow ? s.window.get() : nullptr, &message);
            s.Dump("came");
            if (hasWindow) Expect(s, s.d->mSelectedIds.count(0) == 1, "the first look is selected");
        });
    }
    DestroyedByEither<PetGridScene, PetGrid>(ctx, 0x7c7700, &cTSWinProcPurchaseContainedPetGrid_Destructor, kPetGridDelete,
                                             [](PetGridScene &s) {
                                                 s.CallBool("LoadMaterials", kPetGridLoad);
                                                 s.TakeWindow();
                                                 s.CallVoid("UpdateLayout", kPetGridLayout);
                                             });
}

} // namespace
} // namespace clothing_test
