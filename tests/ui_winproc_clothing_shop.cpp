// Differential tests for cTSWinProcClothingPurchaseDialog (lane 261222zzi; src/ui/cTSWinProcClothingPurchaseDialog.h):
// every slot of its own on its three faces, its helpers, and its factory. The world, how the sides are run and what is
// compared: tests/ui_clothing_dialogs_fx.h. The rack and the cart's grid are fakes except where the window's arrival makes
// them (ClothingShop_WindowComesAndGoes, ClothingShop_Show); the cart and the meter always are.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared. The original calls them, or reads a
//    property, for example in Dress 0x6d004c: 0x6d00df; PickDefaultKey 0x6d05a8: 0x6d05fd, 0x6d0605; IsInCart 0x6d0a18:
//    0x6d0a20; GetPrice 0x6d0a4e: 0x6d0a56; GetTotal 0x6d0a8d: 0x6d0a99; LoadWindows 0x6d0aff: 0x6d0b5a, 0x6d0b65;
//    LoadPlan 0x6d0bd8: 0x6d0c44; AddToCart 0x6d0ca1: 0x6d0cea, 0x6d0d03, 0x6d0d31; RemoveFromCart 0x6d0e3d: 0x6d0e6d;
//    AgeOrGenderChanged 0x6d0eef: 0x6d0f6f, 0x6d0f77, 0x6d0f84; SelectionChanged 0x6d1419: 0x6d1473; StorePlan
//    0x6d18c4: 0x6d18e6; Buy 0x6d1907: 0x6d194e, 0x6d195d; Bind 0x6d1d4f: 0x6d1df8, 0x6d1e02; Show 0x6d24bc: 0x6d2510,
//    0x6d2540; LayoutCurrentGrid 0x6d2695: 0x6d26db, 0x6d26f1; UpdateControls 0x6d27cf: 0x6d2826, 0x6d282e; UpdateStock
//    0x6d2d04: 0x6d2d51, 0x6d2d73; OnGenMessage5 0x6d2e9f: 0x6d2efe. The other functions call none themselves.
//  - mPart (+0x74), mSpecies, mAges and mGenders (+0xc0 to +0xc8) are not compared before something sets them: the
//    original's constructor (0x6cfc16) never writes them: it goes from +0x70 at 0x6cfc85 to +0x78 at 0x6cfc8c and from
//    +0xbc at 0x6cfcd1 to +0xcc at 0x6cfcd7. DEVIATION(init) in the source.
//  - A shopper whose hair list is there but empty: the original's Bind takes the list's length less one as 16 bits, so
//    it reads element 0xffff, about 1 MiB past the start (0x6d218c-0x6d2196); ours leaves the hair unset.
//    cTSSimOutfitData keeps no empty list for a part it is asked for.
//  - The room left on the rack (UpdateStock) is written by the language service the original asks the framework for
//    each time (0x6d2d86-0x6d2d89); ours uses the cached one, the same service (0x441e5070). The tests offer it in both
//    places.
// Preconditions (the original reads through these unchecked):
//  - The cart, once the dialog is bound: IsInCart (0x6d0a1e, 0x6d0a20), GetPrice (0x6d0a54, 0x6d0a56), AddToCart
//    (0x6d0cfa-0x6d0d03), RemoveFromCart (0x6d0e86-0x6d0e8c), Buy (0x6d19e7-0x6d19f7), UpdateControls
//    (0x6d2a20-0x6d2a28, 0x6d2b8c-0x6d2ba8), UpdateStock (0x6d2d67-0x6d2d73) and OnGenMessage6 (0x6d39ae-0x6d39b6).
//  - Bind: the class object service makes the cart (0x6d1dbd-0x6d1dca) and both outfits (0x6d2070-0x6d207d,
//    0x6d215b-0x6d2169), and the shopper has a sim object (0x6d20f4, 0x6d2113-0x6d2125).
//  - UpdateStock: the language service, while there are a plan, room and a count window (0x6d2d8e-0x6d2d99). A service
//    without a language is tested: the caption then stays (0x6d2da4-0x6d2da6).
//  - UpdateControls: the sim view, while there is a zoom to set (0x6d2a03-0x6d2a0e).
//  - Dress: the shopper's outfit, while there are an outfit and a view (0x6d00d5-0x6d00df).
//  - PickDefaultKey: the outfit, while there is a rack (0x6d05ed-0x6d05fd).
//  - Buy: the main toolbar, for the question (0x6d1c1e-0x6d1c2f).
//  - SelectionChanged and AgeOrGenderChanged: mPart is the tops, the bottoms or the whole body. With another part the
//    original leaves the lists of selected clothes alone (0x6d1476-0x6d14c9, 0x6d1018-0x6d1031; the second calls the
//    first at 0x6d1042-0x6d1046); ours takes it for the tops.
//  - Bool arguments are 0 or 1: SelectionChanged tests the low byte (0x6d1426), EnableAccept passes the whole stack
//    word on (0x6d086f).

#include "ui_clothing_dialogs_fx.h"

#include "ui/ProgressMeterView.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cTSWinProcClothingPurchaseDialog.h"

#include <algorithm>

namespace clothing_test {
namespace {

using Dialog = cTSWinProcClothingPurchaseDialog;
using A = cTSWinProcClothingPurchaseDialogAdapters;
using namespace nTSCASCore;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcClothingPurchaseDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcClothingPurchaseDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcClothingPurchaseDialog+c", Dialog::kOriginalObjectDialogVTable, &Dialog::OwnObjectDialogVTable},
};
REGISTER_VT_PAIRS(kVtPairs);
constexpr std::pair<uint32_t, uint32_t> kFaces[] = {{0, Dialog::kOriginalVTable},
                                                    {8, Dialog::kOriginalFaceVTable},
                                                    {0xc, Dialog::kOriginalObjectDialogVTable}};

const Entry kConstructor{0x6cfc16, 0, -1, &cTSWinProcClothingPurchaseDialog_Constructor};
const Entry kDeletingDestructor{0x6cffc8, 0, 5, Code(&A::DeletingDestructor)};
const Entry kQueryInterface{0x6d10b3, 0, 0, Code(&A::QueryInterface)};
const Entry kOnGenMessage5{0x6d2e9f, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x6d3967, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnButtonClick{0x6d34f8, 0, 25, Code(&A::OnButtonClick)};
const Entry kLoadWindows{0x6d0aff, 0, 27, Code(&A::LoadWindows)};
const Entry kAcceptChanges{0x6d0e01, 0, 28, Code(&A::AcceptChanges)};
const Entry kCancelChanges{0x6d0dda, 0, 29, Code(&A::CancelChanges)};
const Entry kAddToCart{0x6d0ca1, 0, 30, Code(&A::AddToCart)};
const Entry kRemoveFromCart{0x6d0e3d, 0, 31, Code(&A::RemoveFromCart)};
const Entry kAgeOrGenderChanged{0x6d0eef, 0, 32, Code(&A::AgeOrGenderChanged)};
const Entry kShowTab{0x6d263e, 0, 33, Code(&A::ShowTab)};
const Entry kPickDefaultKey{0x6d05a8, 0, 35, Code(&A::PickDefaultKey)};
const Entry kDress{0x6d004c, 0, 36, Code(&A::Dress)};
const Entry kUpdateControls{0x6d27cf, 0, 37, Code(&A::UpdateControls)};
const Entry kLayoutCurrentGrid{0x6d2695, 0, 38, Code(&A::LayoutCurrentGrid)};
const Entry kGetPrice{0x6d0a4e, 8, 5, Code(&A::GetPrice)};
const Entry kIsInCart{0x6d0a18, 8, 6, Code(&A::IsInCart)};
const Entry kIsOwned{0x6d0a23, 8, 7, Code(&A::IsOwned)};
const Entry kSelectionChanged{0x6d1419, 8, 8, Code(&A::SelectionChanged)};
const Entry kSetTarget{0x6d1cb2, 0xc, 5, Code(&A::SetTarget)};
const Entry kBind{0x6d1d4f, 0xc, 6, Code(&A::Bind)};
const Entry kShow{0x6d24bc, 0xc, 8, Code(&A::Show)};
const Entry kAccept{0x6d0009, 0xc, 9, Code(&A::Accept)};
const Entry kMarkClosed{0x6d18b9, 0xc, 10, Code(&A::MarkClosed)};
const Entry kGetName{0x6d09be, 0xc, 11, Code(&A::GetName)};
const Entry kGetTotal{0x6d0a8d, 0, -1, Code(&A::GetTotal)};
const Entry kLoadPlan{0x6d0bd8, 0, -1, Code(&A::LoadPlan)};
const Entry kStorePlan{0x6d18c4, 0, -1, Code(&A::StorePlan)};
const Entry kBuy{0x6d1907, 0, -1, Code(&A::Buy)};
const Entry kUpdateStock{0x6d2d04, 0, -1, Code(&A::UpdateStock)};

constexpr uint32_t kSimViewWindow = 0x2cc7315a, kTotalWindow = 0xaccdf819, kCountWindow = 0xcccdf42d,
                   kStockCountWindow = 0x507f4b5e, kStockMeterWindow = 0x507f4b5f;

// The cart of either kind. fakes: cITSShoppingCart, cITSOCLShoppingCart
struct CartThing : Thing {
    std::vector<Key> keys, planned;
    std::set<uint32_t> refused; // the instances CanAdd says no to
    int32_t price = 45, total = 300, changed = 2;
    bool canCheckOut = true;
    Thing plan;

    CartThing() : Thing("cart"), plan("planCart")
    {
        using C = cITSShoppingCart;
        using P = cITSOCLShoppingCart;
        faces[C::kIid] = this;
        faces[P::kIid] = &plan;
        Spy(&C::SetPerson, "SetPerson");
        Spy(&C::SetCategoryIndex, "SetCategoryIndex");
        Spy(&C::SetCategory, "SetCategory");
        Spy(&C::SetPrice, "SetPrice");
        Spy(&C::SetFlags, "SetFlags");
        Get(&C::IsEmpty, [this] { return keys.empty(); });
        Get(&C::CanCheckOut, [this] { return canCheckOut; });
        Get(&C::Contains, [this](const uint32_t *a) { return uint32_t(Find(a[0]) != keys.end()); });
        Get(&C::CanAdd, [this](const uint32_t *a) {
            return uint32_t(refused.count(reinterpret_cast<const Key *>(a[0])->instance) == 0);
        });
        Get(&C::GetPrice, [this] { return price; });
        Get(&C::GetTotal, [this] { return total; });
        Get(&C::GetCount, [this] { return int32_t(keys.size()); });
        Get(&C::GetChangedCount, [this] { return changed; });
        Get(&C::GetKeys, [this](const uint32_t *a) {
            auto *out = reinterpret_cast<KeyVector *>(a[0]);
            out->clear();
            for (const Key &key : keys) out->push_back(key);
            return 0u;
        });
        Spy(&C::AddKey, "AddKey", [this](const uint32_t *a) {
            keys.push_back(*reinterpret_cast<const Key *>(a[0]));
            return uint32_t(++changed);
        });
        Spy(&C::RemoveKey, "RemoveKey");
        Spy(&C::Clear, "Clear", [this](const uint32_t *) { return keys.clear(), 1u; });
        Spy(&C::CheckOut, "CheckOut", [this](const uint32_t *) { return uint32_t(changed = 0); });
        plan.Spy(&P::LoadPlan, "LoadPlan", [this](const uint32_t *) { return keys = planned, 1u; });
        plan.Spy(&P::SetSecondPrice, "SetSecondPrice");
        plan.Spy(&P::SetCapacity, "SetCapacity");
    }
    std::vector<Key>::iterator Find(uint32_t address)
    {
        const Key &key = *reinterpret_cast<const Key *>(address);
        return std::find_if(keys.begin(), keys.end(), [&key](const Key &other) { return clothing::SameKey(key, other); });
    }
};

// The rack or the cart's grid. Its clothes are skins of the world's. fakes: cITSWinProcClothingGrid
struct GridThing : Thing {
    std::vector<uint32_t> clothes, selected; // instances

    explicit GridThing(const std::string &name) : Thing(name)
    {
        using G = cITSWinProcClothingGrid;
        Get(&G::GetKeys, [this](const uint32_t *a) {
            auto *out = reinterpret_cast<KeyVector *>(a[0]);
            out->clear();
            for (const uint32_t instance : clothes) {
                const SkinThing &skin = *gWorld->skins.at(instance);
                if ((skin.parts & a[1]) != 0 && (skin.ages & a[2]) != 0 && (skin.genders & a[3]) != 0)
                    out->push_back(skin.key);
            }
            return 0u;
        });
        Spy(&G::AddKey, "AddKey", [this](const uint32_t *a) {
            clothes.push_back(reinterpret_cast<const Key *>(a[0])->instance);
            return 1u;
        });
        Spy(&G::RemoveKey, "RemoveKey", [this](const uint32_t *a) {
            const uint32_t gone = reinterpret_cast<const Key *>(a[0])->instance;
            clothes.erase(std::remove(clothes.begin(), clothes.end(), gone), clothes.end());
            return 1u;
        });
        Get(&G::GetSelected, [this](const uint32_t *a) {
            for (const uint32_t instance : selected) reinterpret_cast<KeyVector *>(a[0])->push_back(SkinKeyOf(instance));
            return 0u;
        });
        Spy(&G::SelectKeys, "SelectKeys");
        Spy(&G::SetPart, "SetPart");
        Spy(&G::SetThumbnailScript, "SetThumbnailScript");
        Spy(&G::SetLayout, "SetLayout");
        Spy(&G::Refresh, "Refresh");
        Spy(&G::LayoutCells, "LayoutCells");
    }
};

// fakes: cIProgressMeterView
struct MeterThing : Thing {
    Thing procedure{"meterProc"};
    WindowThing window{"meterWindow", 0};
    MeterThing() : Thing("meter")
    {
        using M = cIProgressMeterView;
        Get(&M::GetWinProc, [this] { return U(procedure.get()); });
        Spy(&M::SetOrientation, "SetOrientation");
        Spy(&M::SetMin, "SetMin");
        Spy(&M::SetMax, "SetMax");
        Spy(&M::SetProgress, "SetProgress");
        Spy(&M::SetPageSize, "SetPageSize");
        Spy(&M::SetValue, "SetValue");
        Spy(&M::SetLineStep, "SetLineStep");
        Spy(&M::SetPageStep, "SetPageStep");
        Spy(&M::SetHostWindow, "SetHostWindow");
        Get(&M::GetWindow, [this] { return U(window.get()); });
    }
};

struct ShopScene : Scene<Dialog> {
    CartThing cart;
    GridThing rack{"rack"}, cartGrid{"cartGrid"};
    MeterThing meter;
    OutfitThing simOutfit{"simOutfit"}, modelOutfit{"modelOutfit"};
    WindowThing rackWindow{"rackWindow", Dialog::kRackWindow}, cartWindow{"cartWindow", Dialog::kCartWindow};
    Thing rackHost{"rackHost"}, cartHost{"cartHost"}, meterHost{"meterHost"};
    uint8_t operand[16] = {}; // what the primitive hands Bind: the dialog's kind at +9, the first local at +0xf

    ShopScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kConstructor, kDeletingDestructor)
    {
        const InFake inFake;
        for (Thing *t : {static_cast<Thing *>(&cart), &cart.plan, static_cast<Thing *>(&rack),
                         static_cast<Thing *>(&cartGrid), static_cast<Thing *>(&meter), &meter.procedure,
                         static_cast<Thing *>(&meter.window), static_cast<Thing *>(&simOutfit),
                         static_cast<Thing *>(&modelOutfit), static_cast<Thing *>(&rackWindow),
                         static_cast<Thing *>(&cartWindow), &rackHost, &cartHost, &meterHost}) {
            Know(*t);
        }
        names[Face(8)] = "self+8";
        names[Face(0xc)] = "self+c";
        model.outfit = modelOutfit.get();
        // Left as the memory was by the original's constructor.
        d->mPart = kPartTop;
        d->mSpecies = d->mGenders = 1;
        d->mAges = 8;
        HostWindow(rackHost, rackWindow);
        HostWindow(cartHost, cartWindow);
        meterHost.Spy(&cIGZWinProcHost::SetWinProc, "SetWinProc");
        int number = 1;
        for (const char *key :
             {"kShoppingCartThumbnail", "kClothingBinTopsThumbnail", "kClothingBinBodyThumbnail",
              "kClothingBinBottomsThumbnail", "kShoppingCartNumRows", "kShoppingCartNumColumns", "kClothingBinNumTopRows",
              "kClothingBinNumTopColumns", "kClothingBinNumBodyRows", "kClothingBinNumBodyColumns",
              "kClothingBinNumBottomRows", "kClothingBinNumBottomColumns"})
            gNumbers[key] = number++;
        gFloats = {{"kUpAxisRotationSpeed", 0.75f},
                   {"kFOV", 35.0f},
                   {"kZAxisRotation", 0.5f},
                   {"kToddlerCameraTranslationFactor", 1.5f},
                   {"kChildCameraTranslationFactor", 2.5f},
                   {"kAdultCameraTranslationFactor", 3.5f}};
        // Two of each part; the second of a part is worn by default, 0x23 is a man's.
        for (const auto &[instance, parts] : {std::pair{0x11, kPartTop}, {0x12, kPartTop}, {0x21, kPartBottom},
                                              {0x22, kPartBottom}, {0x23, kPartBottom}, {0x31, kPartBody},
                                              {0x32, kPartBody}, {0x41, kPartHair}})
            NewSkin(uint32_t(instance), parts).flags = (instance & 0xf) == 2 ? 4u : 0u;
        skins[0x23]->genders = 2;
    }

    static std::string ListText(const Dialog::KeyList &keys)
    {
        std::string text = "{";
        for (const Key &key : keys) text += KeyText(&key) + " ";
        return text + "}";
    }
    // A grid the window's arrival made: its settings and clothes. A fake's name else.
    std::string GridText(const cRZAutoRefCount<cITSWinProcClothingGrid> &ref) const
    {
        if (ref.Get() == nullptr || names.count(ref.Get()) != 0) return RefText(ref);
        const auto &grid = static_cast<const cTSWinProcClothingGrid &>(*ref.Get());
        return "made: part=" + Hex(grid.mPart) + " script=" + Hex(grid.mThumbnailScript) + " flags=" +
               N(grid.mAllowDeselect) + N(grid.mShowAll) + N(grid.mMultiSelect) + N(grid.mSelectWorn) + " owner=" +
               Tag(grid.mOwner) + " layout=" + N(grid.mRows[0]) + "," + N(grid.mMaxCells[0]) + " window=" +
               RefText(grid.mWindow) + " keys=" + KeysText(&grid.mKeys) + " shown=" + KeysText(&grid.mShown) +
               " selected=" + N(int32_t(grid.mSelected.size()));
    }
    std::string Fields() override
    {
        std::string text =
            "view=" + RefText(d->mSimView) + " window=" + RefText(d->mWindow) + " outfits=" + RefText(d->mOutfit) + "," +
            RefText(d->mSimOutfit) + " meter=" + RefText(d->mMeter) + " cart=" + RefText(d->mCart) + " formats='" +
            d->mCountFormat.ToChar() + "','" + d->mTotalFormat.ToChar() + "' busy=" + N(d->mBusy) + " category=" +
            Hex(d->mCategory) + " part=" + Hex(d->mPart) + " tab=" + Hex(d->mTab) + " flags=" + N(d->mHasSeparates) +
            N(d->mIsPlan) + N(d->mRebuildSim) + " sim=" + Hex(d->mSpecies) + "," + Hex(d->mAges) + "," + Hex(d->mGenders) +
            " funds=" + N(d->mFunds) + " stock=" + N(d->mStockLeft) + "/" + N(d->mStockMax) + " hair=" +
            KeyText(&d->mHair) + " f8=" + KeyText(&d->mUnidentifiedF8) + " state=" + Hex(d->mState) + " target=" +
            Tag(d->mTarget) + " bound=" + Tag(d->mBoundObject) + " properties=" +
            N(int32_t(d->mProperties.mProperties.size()));
        text += "\n  tops=" + ListText(d->mSelectedTops) + " bottoms=" + ListText(d->mSelectedBottoms) + " bodies=" +
                ListText(d->mSelectedBodies) + " owned={";
        for (const Key &key : d->mOwned) text += KeyText(&key) + " ";
        return text + "}\n  rack " + GridText(d->mRack) + "\n  cart " + GridText(d->mCartGrid);
    }
    std::string AtModal() override
    {
        return "busy=" + N(d->mBusy) + " state=" + Hex(d->mState) + " funds=" + N(d->mFunds);
    }

    void TakeWindow() { d->mWindow = window.As<Win>(); }
    void TakeCart() { d->mCart = cart.As<cITSShoppingCart>(); }
    void TakeOutfits()
    {
        d->mOutfit = outfit.As<cITSSimOutfitData>();
        d->mSimOutfit = simOutfit.As<cITSSimOutfitData>();
    }
    void TakeView() { d->mSimView = simView.As<cITSWinSimView>(); }
    void TakeGrids()
    {
        d->mRack = rack.As<cITSWinProcClothingGrid>();
        d->mCartGrid = cartGrid.As<cITSWinProcClothingGrid>();
        rack.clothes = {0x11, 0x12, 0x21, 0x22, 0x31, 0x32};
        cartGrid.clothes = {0x11, 0x21};
    }
    void TakeMeter() { d->mMeter = meter.As<cIProgressMeterView>(); }
    void TakeTarget() { d->mTarget = target.As<cTSObject>(); }
    void TakeAll()
    {
        TakeWindow();
        TakeCart();
        TakeOutfits();
        TakeView();
        TakeGrids();
        TakeMeter();
        TakeTarget();
        d->mHair = SkinKeyOf(0x41);
    }
    void OwnIt(uint32_t instance)
    {
        Counted([&] { d->mOwned.insert(SkinKeyOf(instance)); });
    }
    void Select(Dialog::KeyList &list, uint32_t instance)
    {
        Counted([&] { list.push_back(SkinKeyOf(instance)); });
    }
    void AddProperty()
    {
        Counted([this] { d->mProperties.mProperties["a property with a long name"].FromChar("and a value longer than sixteen"); });
    }
    // The dialog's windows: the view, some of the buttons, the texts, the hosts.
    void FillWindow()
    {
        window.directParts[{kSimViewWindow, cITSWinSimView::kIID}] = &simView;
        window.directParts[{Dialog::kRackWindow, cIGZWinProcHost::kIID}] = &rackHost;
        window.directParts[{Dialog::kCartWindow, cIGZWinProcHost::kIID}] = &cartHost;
        window.parts[{kStockMeterWindow, cIGZWinProcHost::kIID}] = &meterHost;
        for (const uint32_t id : {Dialog::kButtonAdd, Dialog::kButtonBottoms, 0x205u, 0x401u, 0x402u})
            NewWindow("button" + Hex(id), id, window);
        NewTexts();
        products[cIProgressMeterView::kClassId] = {&meter};
    }
    void NewTexts()
    {
        const auto text = [this](const char *name, uint32_t id, const char *caption) {
            const InFake inFake;
            NewWindow(name, id, window).caption.FromChar(caption);
        };
        text("total", kTotalWindow, "all: %s");
        text("count", kCountWindow, "%s pieces");
        text("stockCount", kStockCountWindow, "");
    }
    void Bind(char kind, uint8_t firstLocal = 2)
    {
        operand[9] = static_cast<uint8_t>(kind);
        operand[0xf] = firstLocal;
        CallVoid("Bind", kBind, U(handle.get()), U(operand));
    }
};

void Run(difftest::Context &ctx, const std::string &what, const std::function<void(ShopScene &)> &body)
{
    Both<ShopScene>(ctx, what, body);
}

// ---- Lifetime and the faces -----------------------------------------------------------------------------------------

DIFF_TEST(ClothingShop_Lifetime, 0x6cfc16)
{
    Stands stands;
    Run(ctx, "constructed", [](ShopScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        for (const auto &[offset, table] : kFaces)
            Log("table " + Hex(table) + " " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, offset), side, table)));
    });
    const auto fill = [](ShopScene &s) {
        s.TakeAll();
        s.OwnIt(1);
        s.OwnIt(2);
        s.Select(s.d->mSelectedTops, 3);
        s.Select(s.d->mSelectedBottoms, 4);
        s.Select(s.d->mSelectedBodies, 5);
        s.Counted([&s] {
            s.d->mCountFormat.FromChar("a count's text of more than fifteen");
            s.d->mTotalFormat.FromChar("a total's text of more than fifteen");
        });
    };
    DestroyedByEither<ShopScene, Dialog>(ctx, 0x6cfe0b, &cTSWinProcClothingPurchaseDialog_Destructor, kDeletingDestructor,
                                         fill);
    Run(ctx, "destroyed with properties", [&](ShopScene &s) {
        fill(s);
        s.AddProperty();
    });
}

DIFF_TEST(ClothingShop_Create, 0x6d0886)
{
    Stands stands;
    Run(ctx, "created", [](ShopScene &s) {
        using Fn = cITSWinProcClothingPurchaseDialog *(__cdecl *)();
        const Fn create = s.side == 0 ? s.ctx.Original<Fn>(0x6d0886) : &CreateClothingPurchaseDialog;
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        void *made = nullptr;
        s.Counted([&] { made = create(); });
        Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(made, 0), side, Dialog::kOriginalFaceVTable)));
        Log("refs " + N(int32_t(vtpair::WordAt(static_cast<uint8_t *>(made) - 8, 4))));
        s.Counted([made] {
            cc_test::CallSlot<uint32_t>(made, 1);
            cc_test::CallSlot<uint32_t>(made, 2); // the last reference
        });
    });
}

DIFF_TEST(ClothingShop_QueryInterface, 0x6d10b3)
{
    Stands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSObjectDialog::kIID, cITSWinProcClothingPurchaseDialog::kIid,
                               cIGZWinProc::kIid, 0xdeadbeefu}) {
        Run(ctx, "iid " + Hex(iid), [&](ShopScene &s) {
            const auto where = [&s](const void *out) {
                return out == &s ? std::string("untouched") : Hex(U(out) - U(s.object));
            };
            void *out = &s;
            s.CallBool("QueryInterface", kQueryInterface, iid, &out);
            Log(where(out));
            s.CallBool("no out", kQueryInterface, iid, static_cast<void **>(nullptr));
            for (const int face : {8, 0xc}) {
                out = &s;
                const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                std::string counts;
                for (const int slot : {1, 1, 2}) counts += Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)) + " ";
                Log("face " + N(found) + where(out) + " counts " + counts);
            }
        });
    }
}

DIFF_TEST(ClothingShop_ObjectDialogFace, 0x6d1cb2)
{
    Stands stands;
    Run(ctx, "states", [](ShopScene &s) {
        const auto face = [&s] {
            Log("state " + Hex(cc_test::CallSlot<uint32_t>(s.Face(0xc), 7)) + " target " +
                Tag(reinterpret_cast<void *>(cc_test::CallSlot<uint32_t>(s.Face(0xc), 12))));
        };
        cc_test::CallSlot<void>(s.Face(0xc), 3, 7u); // two nops
        cc_test::CallSlot<void>(s.Face(0xc), 4, 7u);
        Log("slot 26 " + N(cc_test::CallSlot<bool>(s.object, 26, 1u, 2u)));
        s.d->mState = 3;
        s.CallVoid("SetTarget", kSetTarget, U(s.target.get()));
        face();
        s.CallVoid("MarkClosed", kMarkClosed);
        face();
        s.d->mState = 3;
        s.CallVoid("Accept without a window", kAccept);
        face();
        s.TakeWindow();
        s.d->mState = 3;
        s.CallVoid("Accept", kAccept);
        face();
        s.d->mState = 3;
        s.CallBool("CancelChanges", kCancelChanges);
        face();
        s.d->mWindow = nullptr;
        s.CallBool("CancelChanges without a window", kCancelChanges);
    });
}

DIFF_TEST(ClothingShop_Face, 0x6d0a4e)
{
    Stands stands;
    Run(ctx, "face", [](ShopScene &s) {
        Log("total without a cart " + N(s.Call<int32_t>(kGetTotal)));
        s.TakeCart();
        s.TakeOutfits();
        s.d->mCategory = kCategoryFormal;
        s.cart.keys = {SkinKeyOf(0x11)};
        for (const uint32_t instance : {0x21u, 0x11u, 0x31u}) s.OwnIt(instance);
        Log("total " + N(s.Call<int32_t>(kGetTotal)) + " price " + N(s.Call<int32_t>(kGetPrice)));
        for (const uint32_t instance : {0x11u, 0x21u, 0x22u, 0x30u, 0x32u}) {
            for (int word = 0; word < 4; ++word) {
                uint32_t words[4];
                const Key exact = SkinKeyOf(instance);
                std::memcpy(words, &exact, 16);
                if (word != 2) words[word] ^= 1; // instances are varied above
                Log("key " + KeyText(words) + " " + N(s.Call<bool>(kIsInCart, words)) + N(s.Call<bool>(kIsOwned, words)));
            }
        }
        Log("outfit " + Tag(cc_test::CallSlot<void *>(s.Face(8), 3)) + " category " +
            Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 4)) + " dialog " + Tag(cc_test::CallSlot<void *>(s.Face(8), 9)));
        for (const uint32_t enabled : {0u, 1u}) cc_test::CallSlot<void>(s.object, 34, enabled); // EnableAccept
        s.TakeWindow();
        for (const uint32_t enabled : {0u, 1u}) cc_test::CallSlot<void>(s.object, 34, enabled);
    });
}

DIFF_TEST(ClothingShop_GetName, 0x6d09be)
{
    Stands stands;
    // The function's static and its guard, put back afterwards (never destroyed: its text is the empty one inside it).
    uint8_t savedObject[0x20], savedGuard[4];
    std::memcpy(savedObject, ctx.image.At<uint8_t>(0x10dd7dc), sizeof savedObject);
    std::memcpy(savedGuard, ctx.image.At<uint8_t>(0x10dd7fc), sizeof savedGuard);
    Run(ctx, "name", [](ShopScene &s) {
        cRZString *first = s.Call<cRZString *>(kGetName);
        cRZString *second = s.Call<cRZString *>(kGetName);
        Log("same " + N(first == second) + " text '" + first->ToChar() + "'");
    });
    std::memcpy(ctx.image.At<uint8_t>(0x10dd7dc), savedObject, sizeof savedObject);
    std::memcpy(ctx.image.At<uint8_t>(0x10dd7fc), savedGuard, sizeof savedGuard);
}

// ---- The window -----------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingShop_WindowComesAndGoes, 0x6d2e9f)
{
    Stands stands;
    WindowMessage message = Message(0);
    Run(ctx, "no window", [&](ShopScene &s) {
        s.CallBool("comes", kOnGenMessage5, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 10; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            s.TakeCart();
            s.TakeTarget();
            s.TakeOutfits();
            s.d->mCategory = kCategoryFormal;
            s.d->mPart = variant == 1 ? kPartBody : kPartBottom;
            s.d->mStockLeft = 7;
            s.d->mStockMax = 9;
            s.d->mIsPlan = variant != 2;
            for (const uint32_t instance : {0x11u, 0x21u, 0x31u, 0x11u}) s.offered.push_back(s.skins.at(instance));
            s.offered.insert(s.offered.begin() + 1, nullptr);
            if (variant != 3) s.FillWindow();
            if (variant == 4) s.d->mOutfit = nullptr;
            if (variant == 5) gFloats.clear();
            if (variant == 6) s.products.clear(); // no meter
            if (variant == 7) s.d->mStockMax = 0;
            if (variant == 8) s.agesInStock = {4, 0x10};
            if (variant == 9) s.d->mSpecies = 2;
            s.OwnIt(1);
            s.AddProperty();
            s.CallBool("comes", kOnGenMessage5, s.window.get(), &message);
            s.Dump("came");
            s.CallBool("goes", kOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(ClothingShop_LoadWindows, 0x6d0aff)
{
    Stands stands;
    for (const int variant : {0, 1, 2, 3, 4, 5, 6}) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            s.TakeCart();
            if (variant == 1) s.TakeWindow();
            if (variant == 2) s.scriptLoads = false;
            if (variant == 3) s.scriptHasSet = false;
            if (variant == 4) s.scriptHasWindow = false;
            if (variant == 5) s.window.faces.erase(cIGZWinProcHost::kIID);
            if (variant == 6) s.hostAnswer = false;
            if (variant != 0) s.window.parent = &s.oldParent;
            s.CallBool("LoadWindows", kLoadWindows);
        });
    }
}

DIFF_TEST(ClothingShop_Show, 0x6d24bc)
{
    Stands stands;
    for (int variant = 0; variant < 10; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            s.TakeCart();
            s.TakeTarget();
            s.TakeOutfits();
            s.FillWindow();
            s.cart.planned = {SkinKeyOf(0x12), SkinKeyOf(0x31)};
            for (const auto &[instance, skin] : s.skins) s.offered.push_back(skin);
            if (variant == 1) s.scriptLoads = false;
            if (variant == 2) s.d->mBusy = true;
            if (variant == 3) s.cells.Set(kCellWinMgr, 0u);
            if (variant == 4) s.hasMainWindow = false;
            if (variant == 5) s.d->mIsPlan = true, s.d->mStockMax = 9, s.d->mStockLeft = 7;
            if (variant == 6) s.cells.Set(kCellGlobals, 0u);
            if (variant == 7) s.hasSimulator = false;
            if (variant == 8) s.d->mPart = kPartBody;
            if (variant == 9) { // the grids need one
                s.cells.Set(kCellToolbar, 0u);
                s.window.directParts.erase({Dialog::kRackWindow, cIGZWinProcHost::kIID});
                s.window.directParts.erase({Dialog::kCartWindow, cIGZWinProcHost::kIID});
            }
            s.CallBool("Show", kShow);
        });
    }
}

// ---- Commands -------------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingShop_OnButtonClick, 0x6d34f8)
{
    Stands stands;
    std::vector<uint32_t> buttons{Dialog::kButtonAccept,  Dialog::kButtonCancel, Dialog::kButtonAdd, Dialog::kButtonRemove,
                                  Dialog::kButtonTops,    Dialog::kButtonBottoms, Dialog::kButtonBodies, Dialog::kTabRack,
                                  Dialog::kTabCart,       0x1ff,                  0x206,                 0x3ff,
                                  0x400,                  0x401,                  0x402,                 0xecc70003};
    for (uint32_t age = 0x200; age < 0x206; ++age) buttons.push_back(age);
    for (const uint32_t button : buttons) {
        for (const bool hasWindow : {true, false}) {
            Run(ctx, "button " + Hex(button) + N(hasWindow), [&](ShopScene &s) {
                s.TakeAll();
                s.NewTexts();
                s.d->mIsPlan = true;
                WindowMessage message = Message(0, kCommandButton, button);
                s.CallBool("OnButtonClick", kOnButtonClick, hasWindow ? s.window.get() : nullptr, &message);
                // And through the window procedure's slot (0x62d007), which is folded with other classes'.
                Log("OnCommand " + N(cc_test::CallSlot<bool>(s.object, 13, hasWindow ? s.window.get() : nullptr, &message)));
            });
        }
    }
    Run(ctx, "another command", [](ShopScene &s) {
        s.TakeAll();
        WindowMessage message = Message(0, 0x1234, Dialog::kButtonCancel);
        Log("OnCommand " + N(cc_test::CallSlot<bool>(s.object, 13, s.window.get(), &message)));
    });
}

DIFF_TEST(ClothingShop_Tabs, 0x6d263e)
{
    Stands stands;
    for (const uint32_t host : {Dialog::kRackWindow, Dialog::kCartWindow, 0x1234u}) {
        for (const int variant : {0, 1, 2, 3}) {
            Run(ctx, "tab " + Hex(host) + N(variant), [&](ShopScene &s) {
                s.TakeAll();
                if (variant == 1) s.d->mWindow = nullptr;
                if (variant == 2) s.d->mRack = nullptr;
                if (variant == 3) s.d->mCartGrid = nullptr;
                s.CallBool("ShowTab", kShowTab, uint32_t(host));
            });
        }
    }
    for (const uint32_t tab : {Dialog::kTabRack, Dialog::kTabCart, 0u}) {
        for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartHair}) {
            for (const bool hasGrids : {true, false}) {
                Run(ctx, "layout " + Hex(tab) + Hex(part) + N(hasGrids), [&](ShopScene &s) {
                    s.TakeAll();
                    if (!hasGrids) s.d->mRack = nullptr, s.d->mCartGrid = nullptr;
                    s.d->mTab = tab;
                    s.d->mPart = part;
                    s.CallVoid("LayoutCurrentGrid", kLayoutCurrentGrid);
                });
            }
        }
    }
}

// ---- The controls ---------------------------------------------------------------------------------------------------

// It enables the accept button through its own slot 34 (0x6d0869, folded with other classes').
DIFF_TEST(ClothingShop_UpdateControls, 0x6d27cf)
{
    Stands stands;
    for (int variant = 0; variant < 21; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            s.TakeAll();
            s.NewTexts();
            s.d->mFunds = 301;
            s.d->mHasSeparates = true;
            s.rack.selected = {0x11, 0x12};
            s.cartGrid.selected = {0x21};
            s.cart.keys = {SkinKeyOf(0x11), SkinKeyOf(0x21), SkinKeyOf(0x22)};
            if (variant == 1) s.d->mWindow = nullptr;
            if (variant == 2) s.d->mRack = nullptr;
            if (variant == 3) s.d->mCartGrid = nullptr;
            if (variant == 4) s.d->mOutfit = nullptr;
            if (variant == 5) s.d->mFunds = 300;
            if (variant == 6) s.cart.canCheckOut = false;
            if (variant == 7) s.rack.clothes = {0x11, 0x31};
            if (variant == 8) s.rack.clothes = {0x23}, s.d->mPart = kPartBottom; // another gender's
            if (variant == 9) s.d->mHasSeparates = false;
            if (variant == 10) s.rack.selected.clear(), s.cartGrid.selected.clear();
            if (variant == 11) s.cart.refused = {0x12};
            if (variant == 12) s.window.children.clear();
            if (variant == 13) gFloats.clear(), s.d->mSimView = nullptr;
            if (variant == 14) s.cells.Set(kCellLanguages, 0u);
            if (variant == 15) s.d->mTab = Dialog::kTabCart, s.d->mPart = kPartBody, s.d->mGenders = 2;
            if (variant >= 16 && variant < 20) s.d->mAges = 1u << (variant - 16);
            if (variant == 20) s.hasLanguage = false; // the count's caption has no number
            s.CallVoid("UpdateControls", kUpdateControls);
            // The captions the windows came with are kept.
            s.cart.total = -20;
            s.cart.keys.clear();
            for (WindowThing *text : s.window.inside) {
                const InFake inFake;
                text->caption.FromChar("not this");
            }
            s.CallVoid("again", kUpdateControls);
        });
    }
    for (const uint32_t age : {0x10u, 0x20u, 0x40u, 0u}) {
        Run(ctx, "age " + Hex(age), [&](ShopScene &s) {
            s.TakeAll();
            s.d->mAges = age;
            s.d->mGenders = 3;
            s.CallVoid("UpdateControls", kUpdateControls);
        });
    }
}

DIFF_TEST(ClothingShop_UpdateStock, 0x6d2d04)
{
    Stands stands;
    for (int variant = 0; variant < 10; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            s.TakeAll();
            s.NewTexts();
            s.d->mIsPlan = true;
            s.d->mStockMax = 9;
            s.d->mStockLeft = 7;
            if (variant == 1) s.d->mTarget = nullptr;
            if (variant == 2) s.d->mMeter = nullptr;
            if (variant == 3) s.d->mStockMax = 0;
            if (variant == 4) s.d->mStockMax = -1;
            if (variant == 5) s.d->mIsPlan = false;
            if (variant == 6) s.window.children.clear();
            if (variant == 7) s.cart.changed = 12, s.d->mStockMax = 1;
            if (variant >= 8) s.hasLanguage = false; // the count keeps its caption, the meter moves
            if (variant == 9) s.window.children.clear();
            s.CallVoid("UpdateStock", kUpdateStock);
        });
    }
}

// ---- Trying on ------------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingShop_PickDefaultKey, 0x6d05a8)
{
    Stands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartHair}) {
        for (const int variant : {0, 1, 2, 3, 4}) {
            Run(ctx, "part " + Hex(part) + N(variant), [&](ShopScene &s) {
                s.TakeAll();
                if (variant == 1) s.d->mRack = nullptr;
                if (variant == 2) {
                    for (const uint32_t instance : {0x12u, 0x22u, 0x32u}) s.skins.at(instance)->flags = 0xfffb;
                }
                if (variant == 3) s.skins.at(0x11)->faces.clear(), s.skins.at(0x21)->flags = 0xff; // unknown; the first
                if (variant == 4) s.outfit.ages = 0x80;
                Key picked{1, 2, 3, 4};
                Log("returns out " + N(s.Call<Key *>(kPickDefaultKey, &picked, uint32_t(part)) == &picked));
                Log("picked " + KeyText(&picked));
            });
        }
    }
}

DIFF_TEST(ClothingShop_Dress, 0x6d004c)
{
    Stands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartHair}) {
        for (int variant = 0; variant < 11; ++variant) {
            Run(ctx, "part " + Hex(part) + " variant " + N(variant), [&](ShopScene &s) {
                s.TakeAll();
                s.fittingHair = s.skins.at(0x41);
                s.d->mRebuildSim = false;
                if (variant == 1) s.d->mOutfit = nullptr;
                if (variant == 2) s.d->mSimView = nullptr;
                if (variant == 3) s.d->mRebuildSim = true;
                if (variant == 4) {
                    s.Select(s.d->mSelectedTops, 0x12);
                    s.Select(s.d->mSelectedTops, 0x11);
                    s.Select(s.d->mSelectedBodies, 0x32);
                }
                if (variant == 5) s.Select(s.d->mSelectedBottoms, 0x22);
                if (variant == 6) s.d->mRack = nullptr, s.d->mRebuildSim = true;
                if (variant == 7) s.d->mHair = SkinKeyOf(0x99); // not in the resources
                if (variant == 8) s.fittingHair = nullptr;
                if (variant == 9) gFloats["kZAxisRotation"] = -2.0f;
                if (variant == 10) gFloats.erase("kZAxisRotation");
                s.CallVoid("Dress", kDress, uint32_t(part));
            });
        }
    }
}

DIFF_TEST(ClothingShop_SelectionChanged, 0x6d1419)
{
    Stands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody}) {
        for (const bool forget : {false, true}) {
            for (const int variant : {0, 1, 2}) {
                Run(ctx, "part " + Hex(part) + N(forget) + N(variant), [&](ShopScene &s) {
                    s.TakeAll();
                    s.d->mPart = part;
                    s.Select(s.d->mSelectedTops, 0x11);
                    s.Select(s.d->mSelectedBottoms, 0x21);
                    s.Select(s.d->mSelectedBottoms, 0x22);
                    s.Select(s.d->mSelectedBodies, 0x31);
                    s.rack.selected = {0x12, 0x32};
                    if (variant == 1) s.d->mRack = nullptr;
                    if (variant == 2) s.rack.selected.clear();
                    s.CallVoid("SelectionChanged", kSelectionChanged, uint32_t(forget));
                });
            }
        }
    }
}

DIFF_TEST(ClothingShop_AgeOrGenderChanged, 0x6d0eef)
{
    Stands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody}) {
        for (const int variant : {0, 1, 2, 3}) {
            Run(ctx, "part " + Hex(part) + N(variant), [&](ShopScene &s) {
                s.TakeAll();
                s.d->mPart = part;
                s.d->mRebuildSim = false;
                s.d->mSpecies = 2;
                s.d->mAges = 0x40;
                s.d->mGenders = 2;
                s.Select(s.d->mSelectedTops, 0x11);
                if (variant == 1) s.rack.clothes = {0x31}; // neither tops nor bottoms
                if (variant == 2) s.d->mOutfit = nullptr;
                if (variant == 3) s.d->mRack = nullptr;
                s.CallBool("AgeOrGenderChanged", kAgeOrGenderChanged);
            });
        }
    }
}

// ---- The cart -------------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingShop_AddToCart, 0x6d0ca1)
{
    Stands stands;
    for (int variant = 0; variant < 9; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            s.TakeAll();
            s.rack.selected = {0x11, 0x12, 0x21, 0x99}; // 0x99 is no skin
            s.NewSkin(0x13, kPartTop);
            s.NewSkin(0x14, kPartTop | kPartBottom);
            if (variant == 1) s.d->mRack = nullptr;
            if (variant == 2) s.d->mCartGrid = nullptr;
            if (variant == 3) s.cart.keys = {SkinKeyOf(0x11)};
            if (variant == 4) s.OwnIt(0x12);
            if (variant == 5) s.d->mPart = kPartBottom;
            if (variant >= 6) {
                s.rack.selected = {0x11, 0x14, 0x12, 0x13};
                s.d->mStockMax = variant == 6 ? 0 : 1;
                s.d->mStockLeft = variant == 8 ? 2 : 4;
            }
            s.CallBool("AddToCart", kAddToCart);
        });
    }
}

DIFF_TEST(ClothingShop_RemoveFromCart, 0x6d0e3d)
{
    Stands stands;
    for (const int variant : {0, 1, 2, 3}) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            s.TakeAll();
            s.cartGrid.clothes = {0x11, 0x21, 0x32, 0x41};
            s.cartGrid.selected = {0x21, 0x41};
            s.cart.keys = {SkinKeyOf(0x11)};
            if (variant == 1) s.d->mCartGrid = nullptr;
            if (variant == 2) s.cartGrid.selected.clear();
            if (variant == 3) s.cartGrid.selected = s.cartGrid.clothes, s.d->mTab = Dialog::kTabCart;
            s.CallBool("RemoveFromCart", kRemoveFromCart);
        });
    }
}

DIFF_TEST(ClothingShop_Plan, 0x6d0bd8)
{
    Stands stands;
    for (int variant = 0; variant < 7; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            s.TakeAll();
            s.d->mIsPlan = true;
            s.d->mStockMax = 9;
            s.d->mStockLeft = 7;
            s.cart.keys = {SkinKeyOf(0x11)};
            s.cart.planned = {SkinKeyOf(0x12), SkinKeyOf(0x31)};
            if (variant == 1) s.d->mIsPlan = false;
            if (variant == 2) s.d->mCart = nullptr;
            if (variant == 3) s.cart.faces.erase(cITSOCLShoppingCart::kIid);
            if (variant == 4) s.d->mCartGrid = nullptr;
            if (variant == 5) s.d->mTarget = nullptr;
            if (variant == 6) s.cart.planned.clear();
            s.CallVoid("LoadPlan", kLoadPlan);
            s.CallVoid("StorePlan", kStorePlan);
        });
    }
}

DIFF_TEST(ClothingShop_Buy, 0x6d1907)
{
    Stands stands;
    for (int variant = 0; variant < 20; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            s.TakeAll();
            s.d->mCategory = kCategoryFormal;
            s.Own(0x51);
            s.skins.at(0x11)->ages = 0x41;
            s.skins.at(0x11)->genders = 1;
            s.skins.at(0x21)->ages = 8;
            s.skins.at(0x21)->genders = 2;
            s.cart.keys = {SkinKeyOf(0x11), SkinKeyOf(0x21), SkinKeyOf(0x31), SkinKeyOf(0x99)};
            s.combinations = {{{1, 1}, 6}, {{0x40, 1}, 7}, {{8, 2}, 6}};
            if (variant == 1) s.d->mWindow = nullptr;
            if (variant == 2) s.cells.Set(kCellGlobals, 0u);
            if (variant == 3) s.hasFamilies = false;
            if (variant == 4) s.hasSimulator = false;
            if (variant == 5) s.d->mTarget = nullptr;
            if (variant == 6) s.target.faces.clear();
            if (variant == 7) s.hasFamily = false;
            if (variant == 8) s.combinations[{1, 1}] = 5; // no new outfit
            if (variant == 9) s.combinations[{0x40, 1}] = 5, s.dialogAnswer = cGZWinMsgBox::kButtonYes;
            if (variant == 10) s.combinations[{8, 2}] = 4, s.dialogAnswer = cGZWinMsgBox::kButtonYes + 1;
            if (variant == 11) s.combinations[{8, 2}] = -1;
            if (variant == 12) s.cart.keys.clear();
            if (variant == 13) s.cart.keys = {SkinKeyOf(0x31)}, s.combinations.clear();
            if (variant == 14) s.skins.at(0x11)->parts = kPartTop | kPartBody;
            if (variant == 15) s.skins.at(0x21)->faces.erase(cITSSkinEntry::kInterfaceId); // no skin
            if (variant == 16) s.skins.at(0x21)->genders = 3;
            if (variant == 17) s.skins.at(0x21)->ages = 0x80; // of no age asked for
            if (variant == 18) s.skins.at(0x11)->ages = 0x3f;
            if (variant == 19) s.cells.Set(kCellToolbar, 0u);
            s.CallVoid("Buy", kBuy);
        });
    }
}

DIFF_TEST(ClothingShop_AcceptChanges, 0x6d0e01)
{
    Stands stands;
    for (const int variant : {0, 1, 2}) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            s.TakeAll();
            s.cart.keys = {SkinKeyOf(0x31)};
            if (variant == 1) s.d->mWindow = nullptr;
            if (variant == 2) s.d->mIsPlan = true;
            s.CallBool("AcceptChanges", kAcceptChanges);
        });
    }
}

// ---- Bind -----------------------------------------------------------------------------------------------------------

void PutNewThings(ShopScene &s) // what the class object service makes for Bind
{
    s.products[cITSShoppingCart::kSimCartClassId] = {&s.cart};
    s.products[cITSShoppingCart::kBusinessCartClassId] = {&s.cart};
    s.products[clothing::kOutfitTypeId] = {&s.outfit, &s.simOutfit};
}

DIFF_TEST(ClothingShop_BindShopper, 0x6d1d4f)
{
    Stands stands;
    for (int variant = 0; variant < 16; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            PutNewThings(s);
            s.TakeTarget();
            s.d->mState = 3;
            s.d->mStockLeft = 5;
            s.d->mStockMax = 6;
            s.arguments[0] = 4;
            s.simOutfit.Put(kPartHair, kCategorySwimwear, {0x42, 0x41});
            for (const uint32_t instance : {0x31u, 0x11u, 0x31u}) s.Own(instance);
            s.Own(0x51, false);
            s.bodyKind = 3;
            s.ageFlag = 0x40;
            s.genderFlag = 2;
            if (variant == 1) s.d->mTarget = nullptr;
            if (variant == 2) s.cells.Set(kCellGlobals, 0u);
            if (variant == 3) s.hasObjects = false;
            if (variant == 4) s.objectFound = false;
            if (variant == 5) s.hasFamilies = false;
            if (variant == 6) s.target.faces.clear();
            if (variant == 7) s.hasModel = false;
            if (variant == 8) s.simOutfit.keys.clear();
            if (variant == 9) s.hasFamily = false;
            if (variant == 10) s.arguments[0] = 6; // the try-on category
            if (variant == 11) s.arguments[0] = 0;
            if (variant == 12) s.arguments[0] = 9, s.arguments[1] = -3;
            if (variant == 13) s.arguments[0] = 10;
            if (variant == 14) s.arguments[0] = -1;
            if (variant == 15) s.TakeCart(), s.TakeOutfits(); // of the last time
            s.Bind('0');
        });
    }
    Run(ctx, "no object", [](ShopScene &s) {
        PutNewThings(s);
        s.TakeTarget();
        s.operand[9] = '.';
        s.CallVoid("Bind", kBind, 0u, U(s.operand));
    });
}

DIFF_TEST(ClothingShop_BindPlan, 0x6d1d4f)
{
    Stands stands;
    for (int variant = 0; variant < 12; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ShopScene &s) {
            PutNewThings(s);
            s.TakeTarget();
            s.d->mStockLeft = 5;
            s.d->mStockMax = 6;
            // After two locals of the tree's: the category, the prices' units, the room left and in all, the ten thousands.
            s.locals = {90, 91, 3, 1234, 10567, 21, 22, 2, 3, 92};
            if (variant >= 1 && variant <= 8) s.locals.resize(1 + variant);
            if (variant == 9) s.locals[2] = 6;
            if (variant == 10) s.locals[3] = -1234, s.locals[7] = -1;
            if (variant == 11) s.cart.faces.erase(cITSOCLShoppingCart::kIid);
            s.Bind('.');
        });
    }
}

} // namespace
} // namespace clothing_test
