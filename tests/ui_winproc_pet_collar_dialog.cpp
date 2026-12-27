// Differential tests for the dialog in which collars are bought and its filter (lane 261226o;
// src/ui/cTSWinProcPurchaseCollarDialog.h). The world, how the sides are run and what is compared:
// tests/ui_clothing_dialogs_fx.h, tests/ui_pet_dialog_scene_fx.h. Its grids and its picture run for real, each side's own
// (their tests: tests/ui_winproc_pet_grids.cpp, tests/ui_winproc_pet_widgets.cpp).
//
// Stand-ins (both sides): cTSMeshOverlayFragmentFilter's Accept (0xb64960, the filter's base), and the number as text
// (0x743d7e).
//
// Narrowings (what the original does that is not compared; the last addresses are the instructions):
//  - Getters, calls without an effect, are not compared: neither their number nor their order.
//  - 0x6fa621 (Bind): with too few locals it throws (0x6fa651, 0x6fa681) through _CxxThrowException, an import the harness
//    traps: only ours is run, and held to the number that the original throws.
// Preconditions (what the original reads through unchecked):
//  - 0x6fa1f7 (SetUpCart): a cart, 0x6fa22f, and a target, 0x6fa21a. The carts' classes can be made.
//  - 0x6fa978 (Refresh): both grids, 0x6fa9bf.
//  - 0x6fa9f7 (ShowSelected): the grid of the page, 0x6faa0b.
//  - 0x6fa389 (AddSelected): the collars' grid, 0x6fa3a7.
//  - 0x6fa507 (RemoveSelected): the cart's grid, 0x6fa531.
//  - 0x6fa4d0 (OnCommandA): a cart and a target that is an object, 0x6fa4f9.
//  - 0x6fa030 (ReadCollars): the services of the skins and of the bins, 0x6fa06a.
//
// Bool arguments are 0 or 1, as the callers pass them.

#include "ui_overlay_fx.h"
#include "ui_pet_dialog_scene_fx.h"
#include "ui_pet_grids_fx.h"

#include "cas/cTSBinCatalog.h"
#include "cas/cTSSimFragment.h"
#include "ts/cTSTradeableRewardsService.h"
#include "ui/ClothingDialogShared.h" // DialogOperand
#include "ui/cTSWinProcPurchaseCollarDialog.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized

namespace clothing_test {
namespace {

using Collars = cTSWinProcPurchaseCollarDialog;
using Cart = jewelry::cITSShoppingCart;
using ShopCart = jewelry::cITSOCLShoppingCart;
using Meter = jewelry::cIProgressBar;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPurchaseCollarDialog+0", Collars::kOriginalVTable, &Collars::OwnVTable},
    {"cTSWinProcPurchaseCollarDialog+c", Collars::kOriginalObjectDialogVTable, &Collars::OwnObjectDialogVTable},
    {"cTSWinProcPurchaseCollarDialog+20", Collars::kOriginalFaceVTable, &Collars::OwnFaceVTable},
    {"cTSCollarFragmentFilter+0", cTSCollarFragmentFilter::kOriginalVTable, &cTSCollarFragmentFilter::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using FA = cTSCollarFragmentFilterAdapters;
using A = cTSWinProcPurchaseCollarDialogAdapters;
const Entry kFilterConstructor{0x6f9cd5, 0, -1, &cTSCollarFragmentFilter_Constructor},
    kFilterAccept{0x6fa298, 0, 3, Code(&FA::Accept)}, kFilterDelete{0x6f9f16, 0, 4, Code(&FA::DeletingDestructor)};
const Entry kConstructor{0x6f9d0e, 0, -1, &cTSWinProcPurchaseCollarDialog_Constructor},
    kQuery{0x6fa5c5, 0, 0, Code(&A::QueryInterface)}, kDelete{0x6f9f35, 0, 5, Code(&A::DeletingDestructor)},
    kMessage{0x6f9fc2, 0, 3, Code(&A::DoWinProcMessage)}, kComes{0x6fab84, 0, 6, Code(&A::OnGenMessage5)},
    kGoes{0x6faec6, 0, 7, Code(&A::OnGenMessage6)}, kScript{0x6fa02a, 0, 25, Code(&A::GetScriptInstance)},
    kCommandId{0x6fa3cc, 0, 26, Code(&A::OnCommandId)}, kAccept{0x6fa4d0, 0, 27, Code(&A::OnCommandA)},
    kBind{0x6fa621, 0xc, 6, Code(&A::Bind)}, kCanAdd{0x6f9f57, 0, -1, Code(&A::CanAddSelected)},
    kCanRemove{0x6f9fa4, 0, -1, Code(&A::CanRemoveSelected)}, kReadCollars{0x6fa030, 0, -1, Code(&A::ReadCollars)},
    kSetUpCart{0x6fa1f7, 0, -1, Code(&A::SetUpCart)}, kHasLimit{0x6fa37e, 0, -1, Code(&A::HasStockLimit)},
    kAdd{0x6fa389, 0, -1, Code(&A::AddSelected)}, kShowSpecies{0x6fa471, 0, -1, Code(&A::ShowSpecies)},
    kShowPage{0x6fa4af, 0, -1, Code(&A::ShowPage)}, kRemove{0x6fa507, 0, -1, Code(&A::RemoveSelected)},
    kSelected{0x6fa5b5, 0, -1, Code(&A::OnCollarSelected)}, kButtons{0x6fa802, 0, -1, Code(&A::UpdateButtons)},
    kReadCart{0x6fa8a7, 0, -1, Code(&A::ReadCart)}, kRefresh{0x6fa978, 0, -1, Code(&A::Refresh)},
    kShowSelected{0x6fa9f7, 0, -1, Code(&A::ShowSelected)}, kTexts{0x6faa1b, 0, -1, Code(&A::ShowTexts)},
    kStock{0x6fab05, 0, -1, Code(&A::ShowStock)}, kSwitch{0x6fab4d, 0, -1, Code(&A::SwitchPageButtons)};

constexpr uint32_t kCellBins = 0x10faf78, kCellRewards = 0x10faf90;

// ---- The collars there are -------------------------------------------------------------------------------------------

// fakes: nTSCASCore::cITSSimFragment
struct FragmentThing : Thing {
    Key object, bin;
    bool isMeshOverlay = true; // what the filter's base answers
    explicit FragmentThing(uint32_t instance)
        : Thing("fragment" + N(instance)), object(SkinKeyOf(instance)), bin{0x6f, 1, instance, 0}
    {
        faces[1] = this;
        Get(&nTSCASCore::cITSSimFragment::GetObjectKey, [this] { return U(&object); });
        Get(&nTSCASCore::cITSSimFragment::GetBinKey, [this] { return U(&bin); });
    }
};

bool __fastcall StandMeshAccept(void *, void *, cIGZUnknown *fragment)
{
    for (Thing *thing : gWorld->all) {
        if (thing->get() != static_cast<void *>(fragment)) continue;
        Log("mesh overlay? " + thing->obj.label);
        return static_cast<FragmentThing *>(thing)->isMeshOverlay;
    }
    return false;
}
cRZString *__cdecl StandFormatInteger(int32_t value)
{
    const InFake inFake;
    static cRZString sText;
    sText.FromChar(("n" + N(value)).c_str()); // short: no allocation
    return &sText;
}
const void *OurMeshAccept()
{
    const nTSCASCore::cTSMeshOverlayFragmentFilter filter;
    const void *const object = &filter;
    return shape::VirtualMemberCode(&nTSCASCore::cITSSimFragmentFilter::Accept, *static_cast<void *const *const *>(object));
}
struct CollarStands : PetStands {
    shape::StandIn accept{0xb64960, OurMeshAccept(), &StandMeshAccept};
    shape::StandIn formatInteger{0x743d7e, &FormatIntegerLocalized, &StandFormatInteger};
};

// The bins' fragments, some of them collars, and the rewards still to be unlocked.
// fakes: nTSCASCore::cITSBinCatalog, cITSTradeableRewardsService
struct Shop {
    World &world;
    Thing &bins, &rewards;
    std::vector<FragmentThing *> fragments;
    std::set<uint32_t> locked;
    explicit Shop(World &w) : world(w), bins(w.New<Thing>("bins")), rewards(w.New<Thing>("rewards"))
    {
        bins.On(SlotOf(&nTSCASCore::cITSBinCatalog::GetFragmentsOfType), 3, [this](void *, const uint32_t *a) {
            Log("bins.GetFragmentsOfType(" + Hex(a[1]) + ")");
            auto *const out = reinterpret_cast<nTSCASCore::BinList *>(a[0]);
            for (FragmentThing *fragment : fragments) {
                if (!cc_test::CallSlot<bool>(reinterpret_cast<void *>(a[2]), 3, fragment->get())) continue;
                Log("accepted " + fragment->obj.label);
                out->emplace_back(fragment->As<cIGZUnknown>());
            }
            return 1u;
        });
        rewards.Get(&cITSTradeableRewardsService::IsMappedKey, [this](const uint32_t *a) {
            return uint32_t(locked.count(reinterpret_cast<const Key *>(a[0])->instance));
        });
        world.cells.Set(kCellBins, bins.get());
        world.cells.Set(kCellRewards, rewards.get());
    }
    OverlayThing &NewCollar(uint32_t instance, uint32_t species)
    {
        OverlayThing &made = NewOverlay(world, instance);
        made.species = species;
        made.subtype = cTSCollarFragmentFilter::kCollarSubtype;
        fragments.push_back(&world.New<FragmentThing>(instance));
        return made;
    }
};

struct Filter : cTSCollarFragmentFilter {
    static constexpr uint32_t kSize = 0x50;
};
struct FilterScene : PetScene<Filter> {
    std::unique_ptr<Shop> shop;
    FilterScene(difftest::Context &context, int whichSide, bool directRoute)
        : PetScene(context, whichSide, directRoute, kFilterDelete)
    {
        {
            const InFake inFake;
            shop = std::make_unique<Shop>(*this);
        }
        Make(kFilterConstructor);
    }
    std::string Fields() override { return "catalog " + Tag(d->mCatalog) + " tests " + Hex(d->mTests); }
};

DIFF_TEST(PetDialogs_CollarFilter, 0x6fa298)
{
    CollarStands stands;
    for (int variant = 0; variant < 12; ++variant) {
        Both<FilterScene>(ctx, "variant " + N(variant), [variant](FilterScene &s) {
            LogTables(s, {{0, Filter::kOriginalVTable}});
            FragmentThing *fragment;
            {
                const InFake inFake;
                OverlayThing &collar = s.shop->NewCollar(0x21, variant == 1 ? 1 : variant == 2 ? 3 : 2);
                fragment = s.shop->fragments[0];
                if (variant == 3) fragment->isMeshOverlay = false;
                if (variant == 4) s.skins.clear();
                if (variant == 5) collar.flags = 1;
                if (variant == 6) collar.flags = 2;
                if (variant == 7) collar.subtype = 4;
                if (variant == 8) s.shop->locked = {0x21};
                if (variant == 9) s.cells.Set(kCellRewards, nullptr);
                if (variant == 10) collar.BeTexture();
            }
            Log("accepts " + N(s.Call<bool>(kFilterAccept, fragment->get())));
        });
    }
    for (const uint32_t flags : {0u, 1u}) {
        EachSide(ctx, "deleted " + N(flags), [&](World &world, Pets &) {
            using Fn = void *(__thiscall *)(void *);
            using Delete = void *(__thiscall *)(void *, uint32_t);
            void *const memory = ::operator new(Filter::kSize);
            void *const made = SideOf(world, kFilterConstructor.rva,
                                      reinterpret_cast<Fn>(const_cast<uint8_t *>(&cTSCollarFragmentFilter_Constructor)))(memory);
            const Delete run = SideOf(world, kFilterDelete.rva, reinterpret_cast<Delete>(const_cast<void *>(kFilterDelete.ours)));
            Log("answers it " + N(run(made, flags) == memory));
            if (flags == 0) ::operator delete(memory);
        });
    }
}

// ---- The dialog ------------------------------------------------------------------------------------------------------

// A cart that takes three at most. fakes: jewelry::cITSShoppingCart, jewelry::cITSOCLShoppingCart
struct CartThing : Thing {
    std::vector<uint32_t> keys;
    bool canCheckOut = true;
    Thing shop;
    explicit CartThing(const std::string &name) : Thing(name), shop(name + ".shop")
    {
        const auto instance = [](const uint32_t *a) { return reinterpret_cast<const Key *>(a[0])->instance; };
        faces[Cart::kIid] = this;
        Do(SlotOf(&Cart::SetPerson), 1, [this](const uint32_t *a) {
            Log(obj.label + ".SetPerson(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });
        Spy(&Cart::SetProductType, "SetProductType");
        Spy(&Cart::SetUnitPrice, "SetUnitPrice");
        Get(&Cart::CanCheckOut, [this] { return uint32_t(canCheckOut); });
        Get(&Cart::Contains, [this, instance](const uint32_t *a) { return uint32_t(Has(instance(a))); });
        Get(&Cart::IsOwned, [] { return 0u; });
        Spy(&Cart::CanAdd, "CanAdd", [this](const uint32_t *) { return uint32_t(keys.size() < 3); });
        Get(&Cart::GetTotal, [this] { return uint32_t(keys.size() * 25); });
        Get(&Cart::GetNewCount, [this] { return uint32_t(keys.size()); });
        On(SlotOf(&Cart::CopyKeys), 1, [this](void *, const uint32_t *a) {
            for (const uint32_t key : keys) reinterpret_cast<Cart::Keys *>(a[0])->push_back(SkinKeyOf(key));
            return 1u;
        });
        Spy(&Cart::Add, "Add", [this, instance](const uint32_t *a) { return keys.push_back(instance(a)), 1u; });
        Spy(&Cart::Remove, "Remove", [this, instance](const uint32_t *a) {
            const auto at = std::find(keys.begin(), keys.end(), instance(a));
            if (at != keys.end()) keys.erase(at);
            return 1u;
        });
        Spy(&Cart::CheckOut, "CheckOut");
        shop.Spy(&ShopCart::LoadBatch, "LoadBatch");
        shop.Spy(&ShopCart::SetProductionLevel, "SetProductionLevel");
        shop.Spy(&ShopCart::SetStock, "SetStock");
    }
    bool Has(uint32_t key) const { return std::find(keys.begin(), keys.end(), key) != keys.end(); }
};

// fakes: jewelry::cIProgressBar
struct MeterThing : Thing {
    MeterThing() : Thing("meter")
    {
        faces[Meter::kIid] = this;
        Get(&Meter::AsWinProc, [this] { return U(get()); });
        Spy(&Meter::SetOrientation, "SetOrientation");
        Spy(&Meter::SetMin, "SetMin");
        Spy(&Meter::SetMax, "SetMax");
        Spy(&Meter::SetProgress, "SetProgress");
        Spy(&Meter::SetPageSize, "SetPageSize");
        Spy(&Meter::SetValue, "SetValue");
        Spy(&Meter::SetLineStep, "SetLineStep");
        Spy(&Meter::SetPageStep, "SetPageStep");
        Spy(&Meter::SetHostWindow, "SetHostWindow");
    }
};

void HaveCarts(World &world)
{
    for (const auto &[classId, name] : {std::pair{Cart::kFamilyCartClass, "familyCart"}, {Cart::kShopCartClass, "shopCart"}}) {
        CartThing &cart = world.New<CartThing>(name);
        world.Know(cart.shop);
        if (classId == Cart::kShopCartClass) cart.faces[ShopCart::kIid] = &cart.shop;
        world.products[classId] = {&cart};
    }
}

struct CollarScene : DialogScene<Collars> {
    std::unique_ptr<Shop> shop;
    CartThing *familyCart, *shopCart;
    clothing::DialogOperand operand{};
    CollarScene(difftest::Context &context, int whichSide, bool directRoute)
        : DialogScene(context, whichSide, directRoute, kConstructor, kDelete, &HaveCarts)
    {
        BindTo(&boundObject, &target);
        const InFake inFake;
        familyCart = static_cast<CartThing *>(products[Cart::kFamilyCartClass][0]);
        shopCart = static_cast<CartThing *>(products[Cart::kShopCartClass][0]);
        shop = std::make_unique<Shop>(*this);
        const std::pair<uint32_t, uint32_t> collars[] = {{0x21, 2}, {0x22, 4}, {0x23, 8}, {0x24, 6}, {0x25, 0xe}, {0x26, 0x10}};
        for (const auto &[instance, species] : collars) shop->NewCollar(instance, species);
        products[Meter::kClassId] = {&New<MeterThing>()};
        window.parts[{Collars::kCollarGridWindow, cIGZWinGen::kIID}] =
            &New<GridWindowThing>(*this, "collarsWindow", uint32_t(Collars::kCollarGridWindow));
        window.parts[{Collars::kCartGridWindow, cIGZWinGen::kIID}] =
            &New<GridWindowThing>(*this, "cartWindow", uint32_t(Collars::kCartGridWindow));
        GenThing &meterWindow = New<GenThing>("meterWindow", uint32_t(Collars::kStockMeterWindow));
        Know(meterWindow.window);
        window.parts[{Collars::kStockMeterWindow, cIGZWinGen::kIID}] = &meterWindow;
        NewWindow("count", Collars::kCountText, window).caption.FromChar("(%s)");
        NewWindow("total", Collars::kTotalText, window).caption.FromChar("[%s]");
        NewWindow("stock", Collars::kStockText, window);
        pets.NewPicture("picture", Collars::kPicture, window);
        pets.NewPicture("shape", Collars::kPictureMask, window).image = &pets.NewImage("mask");
        for (const uint32_t id : {Collars::kCollarsPageButton, Collars::kCartPageButton, Collars::kLargeDogsButton,
                                  Collars::kSmallDogsButton, Collars::kCatsButton}) {
            ButtonThing &button = NewButton("button" + Hex(id), id, window);
            window.parts[{id, cIGZWinBtn::kIID}] = &button;
        }
        target.Spy(&cITSObject::SetArgument, "SetArgument");
        operand.mFirstLocal = 1;
        names[&operand] = "operand";
    }
    std::string Fields() override
    {
        std::string text = DialogText() + " cart " + RefText(d->mCart) + " texts " + RefText(d->mCountText) + " " +
                           d->mCountFormat.ToChar() + " " + RefText(d->mTotalText) + " " + d->mTotalFormat.ToChar() +
                           " meter " + RefText(d->mStockMeter) + " " + RefText(d->mStockText) + " picture " +
                           RefText(d->mPicture.mPicture) + " " + RefText(d->mPicture.mMask) + " page " + N(d->mPage) +
                           " species " + N(d->mSpecies) + " stock " + N(d->mStock) + "/" + N(d->mStockLimit);
        for (const CollarVector &collars : d->mCollars) text += Contents(" collars", collars);
        text += Contents(" in the cart", d->mInCart);
        for (const cTSWinProcCollarGrid *grid : {d->mCollarGrid.Get(), d->mCartGrid.Get()}) {
            text += " grid ";
            if (grid == nullptr) continue;
            text += Hex(grid->mFlags) + " " + Tag(grid->mCart) + " shows ";
            if (grid->mCollars == nullptr) text += "none";
            else if (grid->mCollars == &d->mInCart) text += "the cart";
            else text += N(int32_t(grid->mCollars - d->mCollars));
        }
        return text;
    }
    static std::string Contents(const char *what, const CollarVector &collars)
    {
        std::string text = what;
        for (const auto &collar : collars) text += " " + RefText(collar);
        return text;
    }
    void Bind(std::vector<int16_t> words)
    {
        {
            const InFake inFake;
            locals = std::move(words);
        }
        CallVoid("Bind", kBind, handle.get(), &operand);
        Dump("bound");
    }
    void Select(cTSWinProcCollarGrid *grid, std::initializer_list<uint32_t> ids)
    {
        Counted([&] {
            grid->mSelectedIds.clear();
            for (const uint32_t id : ids) grid->mSelectedIds.insert(id);
        });
    }
    void Press(uint32_t id) { CallBool("button", kCommandId, id); }
    void CanWhat() { Log("can add " + N(Call<bool>(kCanAdd)) + " remove " + N(Call<bool>(kCanRemove))); }
};

DIFF_TEST(PetDialogs_CollarWindow, 0x6fab84)
{
    CollarStands stands;
    Creates<Collars>(ctx, 0x6f9fe4, &Collars::Create, 0x20);
    Both<CollarScene>(ctx, "constructed", [](CollarScene &s) {
        AskDialog(s, kQuery, kScript, cITSWinProcPurchaseCollarDialog::kIid, 0x20);
        Log("limit " + N(s.Call<bool>(kHasLimit)));
        s.CanWhat();
        s.CallVoid("UpdateButtons", kButtons);
        s.CallVoid("ShowStock", kStock);
        s.CallVoid("ShowTexts", kTexts);
        WindowMessage message = Message(0);
        s.CallBool("no window", kComes, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 9; ++variant) {
        Both<CollarScene>(ctx, "variant " + N(variant), [variant](CollarScene &s) {
            const bool forShop = variant != 0;
            if (variant == 2) s.window.parts.erase({Collars::kCountText, ::cIGZWin::kIid});
            if (variant == 3) s.window.parts.erase({Collars::kTotalText, ::cIGZWin::kIid});
            if (variant == 4) s.window.parts.erase({Collars::kStockMeterWindow, cIGZWinGen::kIID});
            if (variant == 5) s.products.erase(Meter::kClassId);
            if (variant == 6) s.window.children.erase(Collars::kStockText);
            if (variant == 7) s.shopCart->faces.erase(ShopCart::kIid);
            if (variant == 8) s.target.faces.erase(cITSPerson::kIid);
            s.Bind({99, int16_t(forShop), 120, 70, 6, 9, 0, 0});
            {
                const InFake inFake;
                s.shopCart->keys = {0x22, 0x77}; // the second is no collar
            }
            s.Comes(kComes);
            s.Dump("came");
            if (variant == 0) {
                Expect(s, s.d->mCollars[0].size() == 3, "three fit a large dog");
                Expect(s, Logged("meterWindow.win.Hide("), "a family has no stock");
            }
            if (variant == 1) {
                Expect(s, Logged("meter.SetMax(0x9)"), "the meter goes to the limit");
                Expect(s, Logged("stock.SetCaption(n4)"), "what is left shows");
                Expect(s, Logged("count.SetCaption((n1))"), "the count shows in its format");
            }
            WindowMessage message = Message(0);
            s.CallBool("goes", kGoes, s.window.get(), &message);
            s.Dump("gone");
        });
    }
    DestroyedByEither<CollarScene, Collars>(ctx, 0x6f9e00, &cTSWinProcPurchaseCollarDialog_Destructor, kDelete,
                                            [](CollarScene &s) {
                                                s.Bind({0, 1, 120, 70, 6, 9, 0, 0});
                                                {
                                                    const InFake inFake;
                                                    s.shopCart->keys = {0x22};
                                                }
                                                s.Comes(kComes);
                                            });
}

DIFF_TEST(PetDialogs_CollarLocals, 0x6fa621)
{
    CollarStands stands;
    const std::vector<int16_t> frames[] = {
        {0, 1, 120, 70, 6, 9, 2, 3}, {0, 1, 120, 70, 6, 9, 2}, {0, 1, 120, 70, 6, 9}, {0, 1, 120, 70, 6}, {0, 0, 120},
        {0, 0},                      {0, 0, 120, 0, 0, 0, 4},  {0, -1, -5, -70, -6, -9, -2, -3},
    };
    for (const auto &frame : frames)
        for (const uint8_t first : {uint8_t(1), uint8_t(0), uint8_t(200)})
            Both<CollarScene>(ctx, "locals " + N(frame.size()) + " first " + N(first), [&](CollarScene &s) {
                s.operand.mFirstLocal = first;
                s.Bind(frame);
            });
    // Too few: ours alone.
    for (const std::vector<int16_t> &frame : {std::vector<int16_t>{}, {0}, {0, 1}, {0, 1, 5, 5}}) {
        gLog.clear();
        CollarScene s(ctx, 1, true);
        s.locals = frame;
        int thrown = 0;
        try {
            A::Bind(static_cast<cITSObjectDialog *>(s.d), nullptr, reinterpret_cast<cITSObjectHandle *>(s.handle.get()),
                    &s.operand);
        } catch (const int code) {
            thrown = code;
        }
        ++ctx.cases;
        if (thrown != 0x7c) ctx.Fail("%zu locals: threw %d", frame.size(), thrown);
        s.Finish();
    }
    gLog.clear();
}

DIFF_TEST(PetDialogs_CollarCart, 0x6fa389)
{
    CollarStands stands;
    for (const bool forShop : {false, true}) {
        Both<CollarScene>(ctx, "shop " + N(forShop), [forShop](CollarScene &s) {
            s.Bind({0, int16_t(forShop), 120, 70, 6, 9, 0, 0});
            s.Comes(kComes);
            CartThing &cart = forShop ? *s.shopCart : *s.familyCart;
            s.CanWhat();
            s.Select(s.d->mCollarGrid.Get(), {1});
            s.CanWhat();
            s.Send("selected", kMessage, cTSWinProcGrid::kMsgSelectionChanged);
            s.Send("another message", kMessage, 0x1234);
            for (uint32_t i = 0; i < 3; ++i) {
                s.Select(s.d->mCollarGrid.Get(), {i});
                s.Press(Collars::kAddButton);
            }
            s.Dump("added");
            Expect(s, cart.keys.size() == 3 && s.d->mInCart.size() == 3, "three are in the cart");
            s.CanWhat(); // full
            s.Press(Collars::kCartPageButton);
            s.CanWhat();
            s.Select(s.d->mCartGrid.Get(), {0, 2});
            s.CanWhat();
            s.CallVoid("OnCollarSelected", kSelected);
            s.Dump("in the cart");
            s.Press(Collars::kRemoveButton);
            Expect(s, cart.keys.size() == 1, "one is left");
            s.Dump("removed");
            s.Select(s.d->mCartGrid.Get(), {0});
            s.CallVoid("RemoveSelected", kRemove);
            s.CallVoid("ReadCart", kReadCart);
            s.Dump("empty");
            for (const uint32_t button : {Collars::kCollarsPageButton, Collars::kCollarsPageButton, Collars::kSmallDogsButton,
                                          Collars::kSmallDogsButton, Collars::kCatsButton, Collars::kLargeDogsButton})
                s.Press(button);
            s.Dump("pressed");
            s.CallVoid("ShowSpecies", kShowSpecies, uint32_t(Collars::kCats));
            s.CallVoid("ShowPage", kShowPage, uint32_t(Collars::kCartPage));
            s.CallVoid("ShowPage", kShowPage, uint32_t(Collars::kCollarsPage));
            s.Select(s.d->mCollarGrid.Get(), {0});
            s.CallVoid("AddSelected", kAdd);
            s.Select(s.d->mCartGrid.Get(), {0}); // on the page that isn't shown
            s.CanWhat();
            s.CallVoid("ShowSelected", kShowSelected);
            s.CallVoid("ShowTexts", kTexts);
            s.CallVoid("ShowStock", kStock);
            s.CallVoid("SwitchPageButtons", kSwitch);
            s.CallVoid("UpdateButtons", kButtons);
            cart.canCheckOut = false;
            s.CallVoid("Refresh", kRefresh);
            s.CallVoid("SetUpCart", kSetUpCart);
            s.CallVoid("ReadCollars", kReadCollars); // once more behind the others
            s.Dump("read again");
            s.CallBool("accept", kAccept);
            Expect(s, Logged("target.SetArgument(0x0,0x1)"), "the tree is told how many");
            s.Press(cTSWinProcBaseDialog::kCommandShown);
            s.Press(0x77);
        });
    }
    // A species none of the collars is for.
    Both<CollarScene>(ctx, "few", [](CollarScene &s) {
        s.shop->fragments.resize(1);
        s.skins[0x21]->species = 0x10;
        s.Comes(kComes);
        s.Dump("came");
        s.CallVoid("ShowSpecies", kShowSpecies, uint32_t(Collars::kCats));
    });
    Both<CollarScene>(ctx, "before the window", [](CollarScene &s) {
        s.d->mPage = Collars::kCartPage;
        s.CanWhat();
        s.CallVoid("SwitchPageButtons", kSwitch);
        s.d->mCart = nullptr;
        s.CallVoid("UpdateButtons", kButtons);
    });
}

} // namespace
} // namespace clothing_test
