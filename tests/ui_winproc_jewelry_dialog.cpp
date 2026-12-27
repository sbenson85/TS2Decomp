// Differential tests for cTSWinProcJewelryPurchaseDialog (lane 261222zzj; src/ui/cTSWinProcJewelryPurchaseDialog.h): every
// slot of its own on every face, the constructor, the destructors, the factory and its helpers (0x7447d3 / 0x744802 are
// shared with ClothingDialogShared and tested by ClothingDialog_SetUserDataOfTree). tests/ui_sim_dialog_fx.h says how a case runs.
//
// Stand-ins (both sides): functions of other classes that are ours and tested elsewhere (JewelryStands), and the
// constructor of cTSWinProcJewelryGrid (0x700fc1, ours on our side; tests/ui_winproc_jewelry_grid.cpp), which gives a fake.
//
// Narrowings (what the original does that is not compared):
//  - Getters are not logged, so neither their number nor their order is compared. The original asks for these and uses
//    them for nothing: a bin in OnGenMessage5 (0x704a73, at 0x704e94), the selected items in OnSelectionChanged
//    (0x702f37, at 0x702f62), the shown ones in ChangeMannequin (0x702a18, at 0x702aa4) and UpdateControls (0x704125,
//    at 0x70417f), a service in IsOwned (0x701e8e, at 0x701ea4), BuyForFamily (0x7033b8, at 0x7033dc) and AddToCart
//    (0x7027ca, at 0x7027f1), whose cells it so fills. It asks GetMainWindow three times in Show (0x703e13, at
//    0x703e61, 0x703e70 and 0x703e7e; ours once), and for the language twice in UpdateControls (0x704125, at 0x70445b
//    and 0x704472; ours once).
//  - BuyForFamily (0x7033b8) also loads each piece's resource from the persist service (0x7034b5) and collects the
//    family's objects (0x703475), and throws both away; the fakes answer (persist, family slot 21) without logging.
//  - AddRef and Release are compared as net counts (in order only by the lifetime test): the original brackets what it
//    borrows in a pair that cancels out, as the label in UpdateStockMeter (0x704937, 0x7049fa).
//  - UpdateStockMeter (0x7048d7) asks the framework for the language service each time (0x70495c), ours the cached one
//    (cell 0x10cc2dc): the same service.
//  - AttachFace (0x7045c8) answers whether it got to the end (0x7048ca), which its only caller ignores (0x701b84);
//    ours answers nothing.
//  - The members the constructor (0x70109e) leaves as the block had them, which ours sets to 0: mSpecies, mAges and
//    mGenders (+0xa4 to +0xac) and mTab (+0xdc). Bind, SetTarget and LoadWindow set them before anything reads them; the
//    fixture clears them on the original's side, and JewelryPurchase_Lifetime checks ours. +0xfc is written by neither.
// ORIGINAL-BUG (kept, marked in the source): CheckOut once for each key (0x7033b8); the vacation bin asked without age and
// gender, and the first mesh overlay deciding (0x7024f4); a category given for a button (0x702a18); a child's swimwear
// becoming everyday wear (0x702168).
// DEVIATION: ours does without a cart in 0x705608, without the cart's grid in 0x7040ae, without a language service in
// 0x7048d7 and without the mesh overlay face in 0x704a73, where the original reads through null; the members of the
// constructor above start at 0.
// Preconditions (the original reads through these unchecked, at the second address): a cart in Bind (0x703749,
// 0x7037c2: class creation does not fail), GetUnitPrice (0x702057, 0x70205d), IsInCart (0x701e83, 0x701e89), AddToCart
// (0x7027ca, 0x70282a), RemoveFromCart (0x702968, 0x7029b7), UpdateControls (0x704125, 0x704302), OnGenMessage6
// (0x705608, 0x705643; ours does without) and in UpdateStockMeter for a shop (0x7048d7, 0x704944); a cart's grid when
// it is the one shown (0x7040ae, 0x70411d, whose own check at 0x7040cf covers only half; ours does without); the
// buyer's outfit and its list of hair keys when the clothes are stale (0x7014cf, 0x70157d and 0x7019e9), and keys in
// that list in Bind (0x703b2c); the skin catalog in 0x7014cf (0x7017b1) and 0x7027ca (0x702876); the jewelry grid in
// AttachFace (0x7045c8, 0x7046bf); a game state controller with a neighbourhood in LoadBins (0x703551, 0x703576 and
// 0x70357d); an overlay in each cosmetic of HasJewelry (0x7024f4, 0x7025c3); the mesh overlay face of every entry of
// that type in OnGenMessage5 (0x704a73, 0x704e85; HasJewelry checks it, and ours in both); a target that is an object
// in Bind (0x703a36) and BuyForShop (0x703375, 0x7033b0); the language service in 0x7048d7 (0x70496a; ours does
// without); labels with a caption in 0x704125 (0x704360, 0x704435); a window in the message functions. Bool arguments
// are 0 or 1.

#include "ui_sim_dialog_fx.h"

#include "app/AppInit.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"
#include "gz/cGZWin.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesD.h"
#include "rz/StaticGetters2.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSObject.h"
#include "ui/cTSWinProcJewelryPurchaseDialog.h"
#include "ui/cTSWinSceneDBShape.h"
#include "ui/cTSWinSceneGraph.h"
#include "ui/cTSWinSimView.h"

#include <set>

namespace jewelry_test {

using namespace simdlg;
using Dialog = cTSWinProcJewelryPurchaseDialog;
using A = cTSWinProcJewelryPurchaseDialogAdapters;
using Key = cGZPersistResourceKey;
using Keys = nTSCASCore::ResourceKeyVector;
using nTSCASCore::SkinKey;
using Cart = jewelry::cITSShoppingCart;
using Grid = jewelry::cITSWinProcJewelryGrid;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcJewelryPurchaseDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcJewelryPurchaseDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcJewelryPurchaseDialog+c", Dialog::kOriginalObjectVTable, &Dialog::OwnObjectVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x702b4f, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x70144b, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x704a73, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x705608, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnButtonClick{0x7050c8, 0, 25, Code(&A::OnButtonClick)};
const Entry kLoadWindow{0x70262d, 0, 27, Code(&A::LoadWindow)};
const Entry kAcceptCart{0x70292c, 0, 28, Code(&A::AcceptCart)};
const Entry kCancelCart{0x702905, 0, 29, Code(&A::CancelCart)};
const Entry kAddToCart{0x7027ca, 0, 30, Code(&A::AddToCart)};
const Entry kRemoveFromCart{0x702968, 0, 31, Code(&A::RemoveFromCart)};
const Entry kChangeMannequin{0x702a18, 0, 32, Code(&A::ChangeMannequin)};
const Entry kShowGrid{0x70404c, 0, 33, Code(&A::ShowGrid)};
const Entry kRefreshMannequin{0x7014cf, 0, 35, Code(&A::RefreshMannequin)};
const Entry kUpdateControls{0x704125, 0, 36, Code(&A::UpdateControls)};
const Entry kRefillGrid{0x7040ae, 0, 37, Code(&A::RefillGrid)};
const Entry kGetUnitPrice{0x702057, 8, 5, Code(&A::GetUnitPrice)};
const Entry kIsInCart{0x701e83, 8, 6, Code(&A::IsInCart)};
const Entry kIsOwned{0x701e8e, 8, 7, Code(&A::IsOwned)};
const Entry kOnSelectionChanged{0x702f37, 8, 8, Code(&A::OnSelectionChanged)};
const Entry kGetAgeCode{0x701d82, 8, 10, Code(&A::GetAgeCode)};
const Entry kGetGenderCode{0x701e71, 8, 11, Code(&A::GetGenderCode)};
const Entry kGetBins{0x7020fb, 8, 12, Code(&A::GetBins)};
const Entry kSetTarget{0x70353d, 0xc, 5, Code(&A::SetTarget)};
const Entry kBind{0x703749, 0xc, 6, Code(&A::Bind)};
const Entry kShow{0x703e13, 0xc, 8, Code(&A::Show)};
const Entry kAccept{0x70148c, 0xc, 9, Code(&A::Accept)};
const Entry kMarkClosed{0x70336a, 0xc, 10, Code(&A::MarkClosed)};
const Entry kGetName{0x701e17, 0xc, 11, Code(&A::GetName)};
const Entry kAttachFace{0x7045c8, 0, -1, Code(&A::AttachFace)};
const Entry kSelectCategory{0x702168, 0, -1, Code(&A::SelectCategory)};
const Entry kBuyForFamily{0x7033b8, 0, -1, Code(&A::BuyForFamily)};
const Entry kBuyForShop{0x703375, 0, -1, Code(&A::BuyForShop)};
const Entry kSelectBins{0x702348, 0, -1, Code(&A::SelectBins)};
const Entry kRefillJewelryGrid{0x703f8a, 0, -1, Code(&A::RefillJewelryGrid)};
const Entry kUpdateStockMeter{0x7048d7, 0, -1, Code(&A::UpdateStockMeter)};
const Entry kHasJewelry{0x7024f4, 0, -1, Code(&A::HasJewelry)};
const Entry kLoadShopCart{0x702701, 0, -1, Code(&A::LoadShopCart)};
const Entry kGetCartTotal{0x7020e9, 0, -1, Code(&A::GetCartTotal)};
const Entry kLoadBins{0x703551, 0, -1, Code(&A::LoadBins)};
const Entry kUpdateCategoryButtons{0x70362f, 0, -1, Code(&A::UpdateCategoryButtons)};

constexpr uint32_t kPersonIid = 0x5a69d3d5, kOutfitClass = 0xac598eac, kMeterClass = 0x4bdf049e;
constexpr uint32_t kMannequinWindow = 0x2cc7315a, kStockText = 0x507f4b5e, kStockMeterWindow = 0x507f4b5f,
                   kTabWindow = 0x10006601, kTotalText = 0xaccdf819, kCountText = 0xcccdf42d;
constexpr uint32_t kAges[] = {1, 2, 4, 8, 0x10, 0x40, 0, 0x20, 3};
constexpr uint32_t kCategoryButtons[] = {0x921bfda1, 0x921bfda2, 0x921bfda3, 0x921bfda4, 0x921bfda5, 0x921bfda6, 0x921bfda7};
constexpr uint32_t kHair = 1, kTop = 4, kBody = 8, kBottom = 0x10; // outfit parts

struct Words4 {
    uint32_t w[4];
};
std::string KeyText(const void *key)
{
    if (key == nullptr) return "null";
    Words4 k;
    std::memcpy(&k, key, 16);
    return Hex(k.w[0]) + "/" + Hex(k.w[1]) + "/" + Hex(k.w[2]) + "/" + Hex(k.w[3]);
}
std::string KeyText(uint32_t key) { return KeyText(reinterpret_cast<const void *>(key)); }
Key MakeKey(uint32_t type, uint32_t group, uint32_t instance, uint32_t resource)
{
    const Words4 words{{type, group, instance, resource}};
    Key key;
    std::memcpy(&key, &words, 16);
    return key;
}
uint32_t InstanceOf(uint32_t key) { return reinterpret_cast<const Words4 *>(key)->w[2]; }
Key Piece(uint32_t instance) { return MakeKey(0x0c1fe246, 5, instance, 0); }
std::string KeysText(uint32_t keys)
{
    if (keys == 0) return "null";
    std::string text = "{";
    for (const Key &key : *reinterpret_cast<const Keys *>(keys)) text += KeyText(&key) + " ";
    return text + "}";
}

// ---- Fakes ----------------------------------------------------------------------------------------------------------

// fakes: nTSCASCore::cITSSimOutfitData
struct OutfitThing : Thing {
    Key skinTone = MakeKey(5, 6, 7, 8), hairTone = MakeKey(9, 10, 11, 12);
    uint32_t ages = 8, genders = 2, species = 1;
    std::map<std::pair<uint32_t, uint32_t>, Keys> partKeys;
    std::set<std::pair<uint32_t, uint32_t>> has;

    explicit OutfitThing(const std::string &name) : Thing(name)
    {
        Say(12, "CopyFrom", "px");
        Say(15, "Slot15", "b");
        Answer(22, [this] { return ages; });
        Answer(23, [this] { return genders; });
        Answer(24, [this] { return species; });
        Answer(28, [this] { return U(&skinTone); });
        Answer(29, [this] { return U(&hairTone); });
        Do(42, 2, [this](const uint32_t *a) {
            const auto it = partKeys.find({a[0], a[1]});
            return it == partKeys.end() ? 0u : U(&it->second);
        });
        Do(44, 3, [this](const uint32_t *a) {
            if ((a[2] & 0xff) != 0) Log(obj.label + ".HasPartKeys with overrides");
            return Al(has.count({a[0], a[1]}) != 0);
        });
        Say(50, "SetAges", "x");
        Say(51, "SetGenders", "x");
        Say(52, "SetSpecies", "x");
        SayKey(55, "SetSkinTone");
        SayKey(56, "SetHairTone");
        Say(67, "Slot67", "x");
        Say(68, "SetValidParts", "x");
        Do(73, 3, [this](const uint32_t *a) {
            Log(obj.label + ".SetPartKey(" + Hex(a[0]) + "," + Hex(a[1]) + "," + KeyText(a[2]) + ")");
            return 1u;
        });
        Do(75, 3, [this](const uint32_t *a) {
            Log(obj.label + ".SetPartKeys(" + Hex(a[0]) + "," + Hex(a[1]) + "," + KeysText(a[2]) + ")");
            return 1u;
        });
        Say(82, "ClearPartKeys", "xx");
        Say(84, "Slot84");
        Say(89, "SelectDefaultSkeleton");
        Say(96, "Slot96");
        DoWide<97, 6>([this](const uint32_t *a) {
            Log(obj.label + ".AttachSkin(" + Tag(a[0]) + "," + Tag(a[1]) + "," + Tag(a[2]) + "," + Hex(a[3]) + "," +
                reinterpret_cast<const char *>(a[4]) + "," + Hex(a[5] & 0xff) + ")");
            return 1u;
        });
        Say(103, "Slot103", "x");
        Say(110, "SetPartValues", "xx");
    }
    void SayKey(int slot, const char *name)
    {
        Do(slot, 1, [this, name](const uint32_t *a) {
            Log(obj.label + "." + name + "(" + KeyText(a[0]) + ")");
            return 1u;
        });
    }
    void Put(uint32_t part, uint32_t category, uint32_t count)
    {
        has.insert({part, category});
        Keys &keys = partKeys[{part, category}];
        for (uint32_t i = 0; i < count; ++i) keys.push_back(MakeKey(part, category, 0x300 + i, i));
    }
};

// A mesh overlay (type 5) or another cosmetic of the catalog, and a skin. fakes: nTSCASCore::cITSSkinEntryBase
struct EntryThing : Thing {
    Key key;
    uint32_t type = 5, subtype = 8, parts = 0x20;
    Thing mesh, skin; // cITSMeshOverlayEntry, cITSSkinEntry
    EntryThing(const std::string &name, uint32_t instance)
        : Thing(name), key(Piece(instance)), mesh(name + ".mesh"), skin(name + ".skin")
    {
        Do(3, 1, [this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, 16);
            return a[0];
        });
        Answer(12, [this] { return type; });
        Answer(22, [this] { return parts; });
        mesh.Answer(3, [this] { return U(get()); });
        mesh.Answer(4, [this] { return subtype; });
        mesh.Answer(6, [] { return 0x32u; });
        skin.Answer(3, [this] { return U(get()); });
        faces[nTSCASCore::cITSMeshOverlayEntry::kInterfaceId] = &mesh;
    }
};

// fakes: jewelry::cITSShoppingCart
struct CartThing : Thing {
    std::vector<Key> keys;
    std::set<uint32_t> refused; // CanAdd says no to these instances
    int32_t before = 0, unitPrice = 11;
    bool canCheckOut = true;
    explicit CartThing(const std::string &name) : Thing(name)
    {
        Say(4, "SetPerson", "p");
        Say(6, "Slot6", "d");
        Say(7, "SetGoodsKind", "x");
        Say(8, "SetUnitPrice", "d");
        Say(9, "SetFlag", "xb");
        Answer(11, [this] { return Al(canCheckOut); });
        Do(12, 1, [this](const uint32_t *a) { return Al(Holds(InstanceOf(a[0]))); });
        Do(14, 1, [this](const uint32_t *a) { return Al(refused.count(InstanceOf(a[0])) == 0); });
        Answer(17, [this] { return static_cast<uint32_t>(unitPrice); });
        Answer(18, [this] { return 100 * static_cast<uint32_t>(keys.size()); });
        Answer(19, [this] { return static_cast<uint32_t>(keys.size()); });
        Answer(20, [this] { return static_cast<uint32_t>(int32_t(keys.size()) - before); });
        Do(21, 1, [this](const uint32_t *a) {
            for (const Key &key : keys) reinterpret_cast<Keys *>(a[0])->push_back(key);
            return 1u;
        });
        Do(24, 1, [this](const uint32_t *a) {
            Log(obj.label + ".Add(" + KeyText(a[0]) + ")");
            keys.push_back(*reinterpret_cast<const Key *>(a[0]));
            return 1u;
        });
        Do(26, 0, [this](const uint32_t *) {
            Log(obj.label + ".Clear()");
            keys.clear();
            return 1u;
        });
        Do(27, 0, [this](const uint32_t *) {
            Log(obj.label + ".CheckOut() of " + N(int32_t(keys.size())));
            keys.clear();
            return Al(true);
        });
    }
    bool Holds(uint32_t instance) const
    {
        for (const Key &key : keys)
            if (InstanceOf(U(&key)) == instance) return true;
        return false;
    }
};

// fakes: jewelry::cITSWinProcJewelryGrid
struct GridThing : Thing {
    std::vector<Key> items, selected;
    Thing proc;
    explicit GridThing(const std::string &name) : Thing(name), proc(name + ".proc")
    {
        Do(3, 3, [this](const uint32_t *a) {
            // The original also asks for lists it does not use, so the call is not logged: the keys say who was asked for.
            auto &list = *reinterpret_cast<Keys *>(a[0]);
            list.clear();
            for (const Key &key : items) list.push_back(MakeKey(0x0c1fe246, a[1], InstanceOf(U(&key)), a[2]));
            return 1u;
        });
        SayKey(4, "AddItem");
        Do(5, 1, [this](const uint32_t *a) {
            Log(obj.label + ".RemoveItem(" + KeyText(a[0]) + ")");
            std::erase_if(items, [&](const Key &key) { return InstanceOf(U(&key)) == InstanceOf(a[0]); });
            return 1u;
        });
        Do(6, 1, [this](const uint32_t *a) {
            for (const Key &key : selected) reinterpret_cast<Keys *>(a[0])->push_back(key);
            return 1u;
        });
        Say(8, "SetThumbnailScript", "x");
        Say(9, "SetPageSize", "dd");
        Say(10, "SetAllowDeselect", "b");
        Say(11, "SetShowAll", "b");
        Say(12, "SetMultiSelect", "b");
        Say(13, "SetSelectWorn", "b");
        Say(14, "SetDialog", "p");
        Say(15, "Refill", "b");
        Say(16, "LayoutCells");
        Answer(17, [this] { return U(proc.get()); });
        Do(18, 1, [](const uint32_t *a) {
            new (reinterpret_cast<void *>(a[0])) GZServiceString("names"); // short: no allocation
            return a[0];
        });
    }
    void SayKey(int slot, const char *name)
    {
        Do(slot, 1, [this, name](const uint32_t *a) {
            Log(obj.label + "." + name + "(" + KeyText(a[0]) + ")");
            return 1u;
        });
    }
};

// The person's model component: cIGZUnknown is a virtual base, so it is a real class here (slot 16 its outfit).
class ModelInterface : public virtual cIGZUnknown {
public:
#define UNUSED_SLOT(n) virtual void Unused##n() = 0;
    UNUSED_SLOT(0) UNUSED_SLOT(1) UNUSED_SLOT(2) UNUSED_SLOT(3) UNUSED_SLOT(4) UNUSED_SLOT(5) UNUSED_SLOT(6) UNUSED_SLOT(7)
    UNUSED_SLOT(8) UNUSED_SLOT(9) UNUSED_SLOT(10) UNUSED_SLOT(11) UNUSED_SLOT(12) UNUSED_SLOT(13) UNUSED_SLOT(14)
    UNUSED_SLOT(15)
#undef UNUSED_SLOT
    virtual void *GetOutfit() = 0;
};
class Model final : public ModelInterface {
public:
    int net = 0;
    void *outfit = nullptr;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++net, 2; }
    uint32_t Release() override { return --net, 1; }
#define UNUSED_SLOT(n) void Unused##n() override { std::abort(); }
    UNUSED_SLOT(0) UNUSED_SLOT(1) UNUSED_SLOT(2) UNUSED_SLOT(3) UNUSED_SLOT(4) UNUSED_SLOT(5) UNUSED_SLOT(6) UNUSED_SLOT(7)
    UNUSED_SLOT(8) UNUSED_SLOT(9) UNUSED_SLOT(10) UNUSED_SLOT(11) UNUSED_SLOT(12) UNUSED_SLOT(13) UNUSED_SLOT(14)
    UNUSED_SLOT(15)
#undef UNUSED_SLOT
    void *GetOutfit() override { return outfit; }
};

// ---- The scene ------------------------------------------------------------------------------------------------------

struct JewelryScene : Scene {
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)
    static const Entry &DeletingEntry() { return kDeletingDestructor; }

    // fakes: cITSFamilyManager, cITSFamily, cTSSimulator, cITSGameStateController, cITSNeighborhoodInfo,
    // TokenLanguageService, TokenLanguage, cITSCASBodyPartSystem, cITSCASSystem, cITSPersistSystem, cITSSkinCatalog
    Thing families{"families"}, family{"family"}, simulator{"simulator"}, states{"states"}, neighborhood{"neighborhood"},
        languages{"languages"}, language{"language"}, bodyParts{"bodyParts"}, cas{"cas"}, persist{"persist"},
        catalog{"catalog"};
    bool hasFamilies = true, hasFamily = true, hasSimulator = true, hasLanguage = true;
    uint32_t neighborhoodKind = 1;
    std::set<uint32_t> familyOwns;
    std::vector<Thing *> familyObjects;
    // The Sim that buys. fakes: cTSObject, cITSPerson, cTSTreeStackElem (or a cITSObjectHandle)
    Thing target{"target"}, person{"person"}, simObject{"simObject"}, frame{"frame"};
    std::map<uint32_t, uint32_t> personData{{0x3d, 0x21}};
    std::vector<uint16_t> locals;
    bool hasModel = true;
    Model model;
    // The look. fakes: cITSWinSimView, cITSWinSceneDBShape, the scene graph's nodes
    OutfitThing outfit{"outfit"}, buyerOutfit{"buyerOutfit"}, simOutfit{"simOutfit"};
    Thing mannequin{"mannequin"}, shape{"shape"}, root{"root"}, skeleton{"skeleton"}, modelNode{"modelNode"},
        faceNode{"faceNode"}, faceCopy{"faceCopy"};
    bool hasRoot = true, hasSkeleton = true;
    std::vector<Thing *> linkedParts;
    int outfitsMade = 0;
    // Buying. fakes: jewelry::cITSOCLShoppingCart, jewelry::cIProgressBar
    CartThing familyCart{"familyCart"}, shopCart{"shopCart"};
    Thing shopFace{"shopFace"}, meter{"meter"}, meterProc{"meterProc"};
    WindowThing meterWindow{"meterWindow", 0};
    bool makesMeter = true;
    GridThing grids[2]{GridThing("grid0"), GridThing("grid1")};
    int gridsMade = 0;
    // The bins and what is in them. fakes: cTSBinInfo
    Thing bin{"bin"}, vacationBin{"vacationBin"};
    std::map<const void *, std::vector<EntryThing *>> cosmetics;
    std::map<uint32_t, EntryThing *> entries; // by instance
    std::map<uint32_t, std::vector<EntryThing *>> skins; // what the catalog finds for the parts of a filter
    bool picksRandom = true, hairLoads = true;
    EntryThing *loadedHair = nullptr;
    std::map<uint32_t, EntryThing *> fittingHair; // by category
    std::map<std::string, std::string> texts;
    std::map<std::string, float> floats;

    JewelryScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        for (Thing *t : std::initializer_list<Thing *>{
                 &families, &family, &simulator, &states, &neighborhood, &languages, &language, &bodyParts, &cas, &persist,
                 &catalog, &target, &person, &simObject, &frame, &outfit, &buyerOutfit, &simOutfit, &mannequin, &shape,
                 &root, &skeleton, &modelNode, &faceNode, &faceCopy, &familyCart, &shopCart, &shopFace, &meter, &meterProc,
                 &meterWindow, &grids[0], &grids[1], &grids[0].proc, &grids[1].proc, &bin, &vacationBin})
            Know(*t);
        SetServices();
        SetLookServices();
        SetSim();
        SetBuying();
        Build(Dialog::kSize, 0x70109e, cTSWinProcJewelryPurchaseDialog_Constructor, "dialog", {8, 0xc});
        d = static_cast<Dialog *>(object);
        if (side == 0) d->mSpecies = d->mAges = d->mGenders = d->mTab = 0; // what the original's constructor leaves unset
        names[&d->mProperties] = "properties";
    }

    void SetServices()
    {
        services[{appinit::kLanguageServiceFirstId, appinit::kLanguageServiceSecondId}] = &languages;
        services[{0x056b906e, 0x9af5e924}] = &persist;
        services[{0x4bcf1bb0, 0x0bcf1b58}] = &catalog;
        cells.Set(0x10cc2dc, languages.get());
        cells.Set(0x10cc2e4, winMgr.get());
        cells.Set(0x10cc2a8, states.get());
        cells.Set(0x10faf70, bodyParts.get());
        cells.Set(0x10cc8ec, cas.get());
        cells.Set(0x10faf6c, persist.get());
        cells.Set(0x10faf74, catalog.get());
        languages.Do(38, 1, [this](const uint32_t *a) {
            if (a[0] != 0) Log("languages.GetLanguage(" + Hex(a[0]) + ")");
            return hasLanguage ? U(language.get()) : 0u;
        });
        language.Do(18, 3, [](const uint32_t *a) {
            Log("language.FormatInteger(" + N(int32_t(a[0])) + "," + Hex(a[1]) + ")");
            reinterpret_cast<cIGZString *>(a[2])->FromChar(("n" + N(int32_t(a[0]))).c_str());
            return Al(true);
        });
        states.Answer(6, [this] { return U(neighborhood.get()); });
        neighborhood.Answer(18, [this] { return neighborhoodKind; });
        globals.Answer(3, [this] { return hasSimulator ? U(simulator.get()) : 0u; });
        globals.Answer(9, [this] { return hasFamilies ? U(families.get()) : 0u; });
        simulator.Answer(29, [] { return 250u; });
        families.Do(11, 1, [this](const uint32_t *a) {
            if (static_cast<int16_t>(a[0]) != static_cast<int16_t>(personData[0x3d])) Log("GetFamily(" + Hex(a[0]) + ")");
            return hasFamily ? U(family.get()) : 0u;
        });
        family.Do(12, 1, [this](const uint32_t *a) { return Al(familyOwns.count(InstanceOf(a[0])) != 0); });
        family.Do(21, 1, [this](const uint32_t *a) {
            for (Thing *owned : familyObjects)
                reinterpret_cast<ServiceRefVector *>(a[0])->PushBack(owned == nullptr ? nullptr : owned->get());
            return 1u;
        });
        persist.Do(5, 5, [](const uint32_t *) { return Al(false); }); // what 0x7033b8 loads and throws away
    }

    void SetLookServices()
    {
        cas.Do(19, 3, [this](const uint32_t *a) {
            const std::string name = reinterpret_cast<const char *>(a[0]);
            Log("cas.FindBinByName(" + name + "," + Hex(a[1]) + ")");
            (name == "primary.bin" ? bin : vacationBin).HandOut(a[2]);
            return Al(true);
        });
        cas.Do(24, 3, [this](const uint32_t *a) {
            Log("cas.LoadResource(" + KeyText(a[0]) + "," + Hex(a[1]) + ")");
            if (!hairLoads) return Al(false);
            loadedHair->skin.HandOut(a[2]);
            return Al(true);
        });
        cas.DoWide<26, 10>([this](const uint32_t *a) {
            Log("cas.GetCosmetics(" + Tag(a[0]) + "," + Hex(a[2]) + "," + Hex(a[3]) + "," + Hex(a[4]) + "," + KeyText(a[5]) +
                "," + KeyText(a[6]) + "," + KeyText(a[7]) + "," + Hex(a[8]) + "," + Hex(a[9]) + ")");
            auto *out = reinterpret_cast<nTSCASCore::CASItemVector *>(a[1]);
            for (EntryThing *entry : cosmetics[reinterpret_cast<const void *>(a[0])]) {
                nTSCASCore::CASItem item{};
                if (entry != nullptr) item.refs[nTSCASCore::CASItem::kRefOverlay] = entry->As<cIGZUnknown>();
                out->push_back(item);
            }
            return Al(true);
        });
        cas.DoWide<32, 7>([this](const uint32_t *a) {
            Log("cas.FindSkinPart(" + Hex(a[0]) + "," + Tag(a[1]) + "," + Hex(a[2]) + "," + Hex(a[3]) + "," + KeyText(a[4]) +
                "," + KeyText(a[5]) + "," + Hex(a[6]) + ")");
            const auto it = fittingHair.find(a[0]);
            return it == fittingHair.end() ? 0u : U(it->second->skin.get());
        });

        catalog.Do(12, 4, [this](const uint32_t *a) {
            const auto *filter = static_cast<const nTSCASCore::cTSOutfitMatchSkinFilter *>(FilterOf(a[1]));
            Log("catalog.FindType1Matching(" + FilterText(*filter) + " flag4 " + N(filter->mRequireFlag4) + "," +
                Hex(a[2] & 0xff) + "," + N(int32_t(a[3])) + ")");
            if ((a[2] & 0xff) == 0) reinterpret_cast<nTSCASCore::SkinPtrVector *>(a[0])->clear();
            for (EntryThing *entry : skins[filter->mParts])
                reinterpret_cast<nTSCASCore::SkinPtrVector *>(a[0])->push_back(entry->skin.get());
            return 1u;
        });
        catalog.Do(37, 3, [this](const uint32_t *a) {
            Log("catalog.ApplyEntry(" + KeyText(a[0]) + "," + Hex(a[1]) + ")");
            const auto it = entries.find(InstanceOf(a[0]));
            if (it == entries.end()) return Al(false);
            it->second->mesh.HandOut(a[2]);
            return Al(true);
        });
        catalog.Do(38, 2, [this](const uint32_t *a) {
            Log("catalog.PickRandomType1(" + FilterText(*FilterOf(a[1])) + ")");
            if (!picksRandom) return Al(false);
            const Key picked = MakeKey(0xaa, 0xbb, 0xcc, 0xdd);
            std::memcpy(reinterpret_cast<void *>(a[0]), &picked, 16);
            return Al(true);
        });

        bodyParts.Do(38, 3, [](const uint32_t *a) {
            Log("bodyParts.ApplyGuidText(" + std::string(reinterpret_cast<const char *>(a[0])) + "," + Hex(a[1]) + "," +
                Hex(a[2]) + ")");
            return 1u;
        });
        for (const auto &[slot, name] : {std::pair{54, "bodyParts.StoreBlockB8("}, std::pair{74, "bodyParts.StoreBlockC8("}}) {
            bodyParts.Do(slot, 1, [name = name](const uint32_t *a) {
                Log(name + KeyText(a[0]) + ")");
                return 1u;
            });
        }
        bodyParts.DoWide<22, 6>([](const uint32_t *a) {
            std::string line = "bodyParts.ApplyAll(";
            for (int i = 0; i < 6; ++i) line += Hex(a[i]) + ",";
            Log(line + ")");
            return 1u;
        });
        bodyParts.Do(52, 3, [this](const uint32_t *a) {
            Log("bodyParts.GetPart(" + Hex(a[0]) + "," + Hex(a[1]) + "," + Hex(a[2]) + ")");
            return U(faceNode.get());
        });
        bodyParts.DoWide<53, 6>([this](const uint32_t *a) {
            Log("bodyParts.CollectLinkedParts(" + Hex(a[0]) + "," + Hex(a[1]) + "," + Hex(a[2]) + "," + Hex(a[4]) + "," +
                Hex(a[5]) + ")");
            for (Thing *part : linkedParts) reinterpret_cast<ServiceRefVector *>(a[3])->PushBack(part->get());
            return 1u;
        });

        mannequin.Answer(4, [this] { return U(shape.get()); });
        mannequin.Say(7, "SetOutfit", "pxxb");
        mannequin.Say(11, "SetCameraAngle", "x");
        mannequin.Say(13, "SetCameraTilt", "xxb");
        shape.Do(6, 2, [this](const uint32_t *a) {
            Log("shape.QueryShapeInterface(" + Hex(a[0]) + ")");
            if (!hasRoot) return Al(false);
            root.HandOut(a[1]);
            return Al(true);
        });
        shape.Say(14, "LoadLighting", "z");
        shape.Say(15, "InitAnimation", "x");
        shape.Say(25, "SetRotationControl", "bbxx");
        skeleton.Answer(34, [this] { return U(modelNode.get()); });
        faceNode.Do(15, 4, [this](const uint32_t *a) {
            Log("faceNode.Clone(" + Hex(a[0]) + "," + Hex(a[1]) + "," + Hex(a[3]) + ")");
            faceCopy.HandOut(a[2]);
            return 1u;
        });
    }
    static const nTSCASCore::cTSSkinFilter *FilterOf(uint32_t face)
    {
        return static_cast<const nTSCASCore::cTSSkinFilter *>(reinterpret_cast<const nTSCASCore::cITSSkinFilter *>(face));
    }
    // Only what the criteria say is set: the rest is as the block had it.
    static std::string FilterText(const nTSCASCore::cTSSkinFilter &f)
    {
        using F = nTSCASCore::cTSCommonSkinFilterBase;
        std::string text = "criteria " + Hex(f.mCriteria);
        for (const auto &[bit, value] : {std::pair{F::kSpecies, f.mSpecies}, std::pair{F::kAges, f.mAges},
                                         std::pair{F::kGenders, f.mGenders}, std::pair{F::kParts, f.mParts},
                                         std::pair{F::kRequiredFlags, f.mRequiredFlags},
                                         std::pair{F::kExcludedFlags, f.mExcludedFlags},
                                         std::pair{F::kCategory, f.mCategory}})
            if ((f.mCriteria & bit) != 0) text += " " + Hex(value);
        if ((f.mCriteria & F::kSkinTone) != 0) text += " " + KeyText(&f.mSkinTone);
        if ((f.mCriteria & F::kHairTone) != 0) text += " " + KeyText(&f.mHairTone);
        return text;
    }

    void SetSim()
    {
        target.faces[kPersonIid] = &person;
        target.Do(19, 1, [](const uint32_t *a) { return 0x55550000u | (a[0] == 0 ? 0xfff0u : 0x70u + a[0]); });
        target.Do(20, 2, [](const uint32_t *a) {
            Log("target.SetArgument(" + Hex(a[0]) + "," + Hex(a[1] & 0xffff) + ")");
            return 1u;
        });
        person.Answer(8, [this] { return U(simObject.get()); });
        person.Do(10, 2, [this](const uint32_t *a) {
            if (personData.count(a[0]) == 0 || a[1] != 1) Log("person.GetPersonData(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return 0x33330000u | personData[a[0]];
        });
        person.Answer(21, [] { return 1u; });
        person.Answer(22, [] { return 8u; });
        person.Answer(23, [] { return 2u; });
        model.outfit = simOutfit.get();
        names[static_cast<ModelInterface *>(&model)] = "model";
        simObject.Do(9, 3, [this](const uint32_t *a) {
            Log("simObject.QueryComponent(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (!hasModel) return Al(false);
            ++model.net;
            Out(a[2], static_cast<ModelInterface *>(&model));
            return Al(true);
        });
        frame.Answer(27, [this] { return 0x77777700u | static_cast<uint32_t>(locals.size()); });
        frame.Do(31, 1, [this](const uint32_t *a) {
            if (a[0] >= locals.size()) Log("frame.GetLocal(" + N(int32_t(a[0])) + ")");
            return 0x33330000u | (a[0] < locals.size() ? locals[a[0]] : 0u);
        });
    }

    void SetBuying()
    {
        com.Do(3, 3, [this](const uint32_t *a) {
            Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            Thing *made = nullptr;
            switch (a[0]) {
            case Cart::kFamilyCartClass: made = &familyCart; break;
            case Cart::kShopCartClass: made = &shopCart; break;
            case kOutfitClass: made = outfitsMade++ == 0 ? &outfit : &buyerOutfit; break;
            case kMeterClass: made = makesMeter ? &meter : nullptr; break;
            default: break;
            }
            if (made == nullptr) return Al(false);
            made->HandOut(a[2]);
            return Al(true);
        });
        shopCart.faces[jewelry::cITSOCLShoppingCart::kIid] = &shopFace;
        shopFace.Do(4, 0, [this](const uint32_t *) {
            Log("shopFace.LoadBatch()");
            shopCart.keys = {Piece(0x51), Piece(0x52)};
            shopCart.before = 2;
            return 1u;
        });
        shopFace.Say(5, "SetProductionLevel", "d");
        shopFace.Say(6, "SetStock", "d");
        meter.Answer(3, [this] { return U(meterProc.get()); });
        meter.Say(4, "SetOrientation", "x");
        meter.Say(6, "SetMin", "d");
        meter.Say(7, "SetMax", "d");
        meter.Say(8, "SetProgress", "dxx");
        meter.Say(9, "SetPageSize", "d");
        meter.Say(10, "SetValue", "d");
        meter.Say(11, "SetLineStep", "d");
        meter.Say(12, "SetPageStep", "d");
        meter.Say(14, "SetHostWindow", "p");
        meter.Answer(24, [this] { return U(meterWindow.get()); });
    }

    std::string Running() override { return "busy=" + N(d->mBusy) + " state=" + N(int32_t(d->mState)); }
    void DumpFields(const std::string &at) override
    {
        Log(at + "mannequin=" + Tag(d->mMannequin.Get()) + " window=" + Tag(d->mWindow.Get()) + " grids=" +
            Tag(d->mJewelryGrid.Get()) + "/" + Tag(d->mCartGrid.Get()) + " bins=" + Tag(d->mBin.Get()) + "/" +
            Tag(d->mVacationBin.Get()) + " outfits=" + Tag(d->mOutfit.Get()) + "/" + Tag(d->mBuyerOutfit.Get()) + " meter=" +
            Tag(d->mStockMeter.Get()) + " cart=" + Tag(d->mCart.Get()));
        Log(at + "formats '" + d->mCountFormat.ToChar() + "' '" + d->mTotalFormat.ToChar() + "' busy=" + N(d->mBusy) + N(d->mUnidentified75) +
            " props=" + N(int32_t(d->mProperties.mProperties.size())) + " gridButton=" + Hex(d->mGridButton) + " shop=" +
            N(d->mForShop) + " mannequin " + Hex(d->mSpecies) + "/" + Hex(d->mAges) + "/" + Hex(d->mGenders) + " funds=" +
            N(d->mFunds) + " stale=" + N(d->mClothesStale));
        std::string pieces, bins;
        for (const SkinKey &key : d->mFamilyJewelry) pieces += KeyText(&key) + " ";
        for (const uint32_t value : d->mBins) bins += Hex(value) + " ";
        Log(at + "stock " + N(d->mStock) + "/" + N(d->mStockLimit) + " hair=" + KeyText(&d->mBuyerHair) + " tab=" +
            Hex(d->mTab) + " goods=" + Hex(d->mGoodsKind) + " state=" + Hex(d->mState) + " target=" + Tag(d->mTarget) +
            " category=" + Hex(d->mCategory) + "/" + Hex(d->mPreviousCategory) + " owned {" + pieces + "} bins {" + bins +
            "} model:" + N(model.net));
    }

    // ---- common set-ups

    EntryThing &NewEntry(const std::string &name, uint32_t instance)
    {
        EntryThing &made = New<EntryThing>(name, instance);
        Know(made.mesh);
        Know(made.skin);
        entries[instance] = &made;
        return made;
    }
    void TakeWindow() { d->mWindow = window.As<ifaces::cIGZWin>(); }
    void TakeGrids()
    {
        d->mJewelryGrid = grids[0].As<Grid>();
        d->mCartGrid = grids[1].As<Grid>();
    }
    void TakeCart(CartThing &cart) { d->mCart = cart.As<Cart>(); }
    void TakeShop()
    {
        d->mForShop = true;
        TakeCart(shopCart);
    }
    void TakeTarget() { d->mTarget = reinterpret_cast<cTSObject *>(target.get()); }
    void TakeLook()
    {
        d->mMannequin = mannequin.As<cITSWinSimView>();
        d->mOutfit = outfit.As<nTSCASCore::cITSSimOutfitData>();
        d->mBuyerOutfit = buyerOutfit.As<nTSCASCore::cITSSimOutfitData>();
        d->mSpecies = 1;
        d->mAges = 8;
        d->mGenders = 2;
        // The Sim that buys has a body and hair of its own for every category.
        for (uint32_t category = 0; category < 13; ++category) {
            buyerOutfit.Put(kBody, 1u << category, 2);
            buyerOutfit.Put(kHair, 1u << category, 2);
        }
        loadedHair = &NewEntry("loadedHair", 0x900);
        fittingHair[1] = &NewEntry("everydayHair", 0x901);
    }
    void TakeMeter() { d->mStockMeter = meter.As<jewelry::cIProgressBar>(); }
    void TakeAll()
    {
        TakeWindow();
        TakeGrids();
        TakeCart(familyCart);
        TakeTarget();
        TakeLook();
        TakeMeter();
        AddWindows();
        d->mTab = Dialog::kFirstTab;
        d->mFunds = 250;
        d->mStock = 3;
        d->mStockLimit = 9;
    }
    void OwnJewelry(uint32_t instance)
    {
        difftest::AllocationCounter counter;
        const Key key = Piece(instance);
        d->mFamilyJewelry.insert(reinterpret_cast<const SkinKey &>(key));
        blocks += long(counter.Blocks());
    }
    // The windows of the script.
    void AddWindows()
    {
        WindowThing &panel = NewWindow("jewelryWindow", Dialog::kJewelryWindow, window);
        NewWindow("cartWindow", Dialog::kCartWindow, window);
        NewWindow("tabWindow", kTabWindow, window);
        NewWindow("stockText", kStockText, window);
        NewWindow("totalText", kTotalText, window).caption.FromChar("total: %s of the script's");
        NewWindow("countText", kCountText, window).caption.FromChar("count: %s of the script's");
        for (uint32_t i = 0; i < 5; ++i) NewWindow("tab" + N(int32_t(i)), Dialog::kFirstTab + i, panel);
        NewWindow("nearlyATab", 0x402, panel); // has one bit of the tabs' ids
        for (uint32_t i = 0; i < 7; ++i) NewWindow("category" + N(int32_t(i)), kCategoryButtons[i], panel);
    }
    void AddHosts()
    {
        for (const auto &[id, name] : {std::pair{Dialog::kJewelryWindow, "jewelryHost"}, std::pair{Dialog::kCartWindow, "cartHost"}})
            window.directParts[{id, cIGZWinProcHost::kIID}] = &NewHost(name);
        window.parts[{kStockMeterWindow, cIGZWinProcHost::kIID}] = &NewHost("meterHost");
        window.parts[{kMannequinWindow, cITSWinSimView::kIID}] = &mannequin;
        for (const uint32_t id : {0xeccdf663u, 0x6ccdf7d7u, 0x200u, 0x201u, 0x202u, 0x203u, 0x204u, 0x205u, 0x400u, 0x401u,
                                  0x6600u, 0x6601u, 0x6602u, 0x6603u, 0x6604u, 0x921bfda1u, 0x921bfda2u, 0x921bfda3u,
                                  0x921bfda4u, 0x921bfda5u, 0x921bfda6u, 0x921bfda7u}) {
            NewWindow("button" + Hex(id), id, window);
        }
    }
    Thing &NewHost(const char *name)
    {
        Thing &made = New<Thing>(name);
        made.Say(7, "SetWinProc", "p");
        return made;
    }
    void AddCosmetics()
    {
        EntryThing &ring = NewEntry("ring", 0x11), &hat = NewEntry("hat", 0x12), &paint = NewEntry("paint", 0x13),
                   &watch = NewEntry("watch", 0x21);
        hat.subtype = 7;
        paint.type = 4;
        cosmetics[bin.get()] = {&paint, &ring, &hat};
        cosmetics[vacationBin.get()] = {&watch};
    }
    // What is selected in a grid.
    void Select(int grid, std::initializer_list<uint32_t> instances)
    {
        for (const uint32_t instance : instances) grids[grid].selected.push_back(Piece(instance));
    }
};

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

JewelryScene &TheScene() { return static_cast<JewelryScene &>(*gScene); }

// The constructor of the grids, on both sides: the block goes back, a fake takes its place.
void *__fastcall StandGrid(void *block)
{
    GridThing &grid = TheScene().grids[TheScene().gridsMade++];
    {
        difftest::NotCounted notCounted;
        Log("cTSWinProcJewelryGrid(" + N(int32_t(_msize(block))) + " bytes)");
    }
    ::operator delete(block);
    return static_cast<uint8_t *>(grid.get()) - 0x160;
}

const char *__fastcall StandGetText(const cTSUIPropertyTable *self, void *, const char *key)
{
    difftest::NotCounted notCounted;
    if (Tag(self) != "properties") Log("GetText of another table");
    const auto it = TheScene().texts.find(key);
    return it == TheScene().texts.end() ? nullptr : it->second.c_str();
}
uint32_t __fastcall StandGetNumber(const cTSUIPropertyTable *, void *, const char *key, uint32_t hex)
{
    difftest::NotCounted notCounted;
    uint32_t value = (hex & 0xff) != 0 ? 0x1000 : 1; // a number of the key
    for (const char *c = key; *c != 0; ++c) value = value * 31 + static_cast<uint8_t>(*c);
    return value;
}
float __fastcall StandGetFloat(const cTSUIPropertyTable *, void *, const char *key)
{
    difftest::NotCounted notCounted;
    const auto it = TheScene().floats.find(key);
    return it == TheScene().floats.end() ? 0.0f : it->second;
}
bool __fastcall StandLoadFromChild(cTSUIPropertyTable *self, void *, void *window, uint32_t id)
{
    difftest::NotCounted notCounted;
    Log("LoadFromChild(" + Tag(self) + "," + Tag(window) + "," + Hex(id) + ")");
    return true;
}
uint8_t __cdecl StandFindChildAndSetEnabled(void *window, uint32_t id, uint32_t enabled)
{
    difftest::NotCounted notCounted;
    Log("FindChildAndSetEnabled(" + Tag(window) + "," + Hex(id) + "," + Hex(enabled & 0xff) + ")");
    return 1;
}
uint8_t __cdecl StandSetWindowEnabled(ifaces::cIGZWin *window, uint32_t id, uint32_t enabled)
{
    difftest::NotCounted notCounted;
    Log("SetWindowEnabled(" + Tag(window) + "," + Hex(id) + "," + Hex(enabled & 0xff) + ")");
    return 1;
}
bool StandSetChildFlagNotify(ifaces::cIGZWin *window, uint32_t id, uint32_t value, uint32_t notify)
{
    difftest::NotCounted notCounted;
    Log("SetChildFlagNotify(" + Tag(window) + "," + Hex(id) + "," + Hex(value & 0xff) + "," + Hex(notify & 0xff) + ")");
    return true;
}
void *__cdecl StandParseGuidText(void *out, const char *text)
{
    difftest::NotCounted notCounted;
    Log(std::string("ParseGuidText(") + text + ")");
    const Words4 key{{0xc0, 0xc1, 0xc2, 0xc3}};
    std::memcpy(out, &key, 16);
    return out;
}
cRZString *__cdecl StandMoney(int32_t amount)
{
    difftest::NotCounted notCounted;
    static cRZString text;
    text.FromChar(("$" + N(amount)).c_str());
    return &text;
}
bool StandFindNode(const char *name, void *node, int32_t skip, uint32_t iid, void **out)
{
    difftest::NotCounted notCounted;
    Log("FindNodeOfKindByName(" + std::string(name) + "," + Tag(node) + "," + N(skip) + "," + Hex(iid) + ")");
    if (!TheScene().hasSkeleton) return false;
    TheScene().skeleton.HandOut(U(out));
    return true;
}
void StandUndoSkins(void *node, uint32_t word)
{
    difftest::NotCounted notCounted;
    Log("UndoSkinsWithWord(" + Tag(node) + "," + Hex(word) + ")");
}

struct JewelryStands : Stands {
    shape::CodePatch grid{0x700fc1u, Code(&StandGrid)};
    shape::CodePatch ourGrid{const_cast<uint8_t *>(&cTSWinProcJewelryGrid_Constructor), Code(&StandGrid)};
    shape::StandIn getText{0x744cd6, &cTSUIPropertyTable::GetText, &StandGetText};
    shape::StandIn getNumber{0x744e3c, &cTSUIPropertyTable::GetNumber, &StandGetNumber};
    shape::StandIn getFloat{0x744c97, &cTSUIPropertyTable::GetFloat, &StandGetFloat};
    shape::StandIn loadFromChild{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadFromChild};
    shape::StandIn childEnabled{0x9351fd, &FindChildAndSetEnabled, &StandFindChildAndSetEnabled};
    shape::StandIn windowEnabled{0x93526f, &SetWindowEnabled, &StandSetWindowEnabled};
    shape::StandIn childFlag{0x9352d8, &SetChildFlagNotify, &StandSetChildFlagNotify};
    shape::StandIn parseGuid{0x4f8eb0, &hexparse::ParseGuidText, &StandParseGuidText};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
    shape::StandIn findNode{0xae7820, &nGZSceneGraph::FindNodeOfKindByName, &StandFindNode};
    shape::StandIn undoSkins{0xaea4b0, &nGZSceneGraph::UndoSkinsWithWord, &StandUndoSkins};
};

using Prepare = std::function<void(JewelryScene &)>;

// ---- Lifetime and the object dialog face ----------------------------------------------------------------------------

DIFF_TEST(JewelryPurchase_Lifetime, 0x70109e)
{
    JewelryStands stands;
    Both<JewelryScene>(ctx, "constructed", [&](JewelryScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0xc), side, Dialog::kOriginalObjectVTable)));
        if ((s.d->mSpecies | s.d->mAges | s.d->mGenders | s.d->mTab) != 0) ctx.Fail("ours leaves a member unset");
    });
    const Prepare fill = [](JewelryScene &s) {
        s.TakeAll();
        s.d->mBin = s.bin.As<cIGZUnknown>();
        s.d->mVacationBin = s.vacationBin.As<cIGZUnknown>();
    };
    Both<JewelryScene>(ctx, "destroyed with lists", [&](JewelryScene &s) {
        fill(s);
        s.AddProperties(s.d->mProperties);
        s.OwnJewelry(1);
        s.OwnJewelry(2);
        s.CallVoid("bins", kSelectBins);
    });
    DestroyedEitherWay<JewelryScene>(ctx, 0x70127e, cTSWinProcJewelryPurchaseDialog_Destructor, kDeletingDestructor, fill);
}

DIFF_TEST(JewelryPurchase_Create, 0x701d3c)
{
    JewelryStands stands;
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        JewelryScene s(ctx, side, false);
        jewelry::cITSJewelryBuyer *face =
            side == 0 ? ctx.Original<jewelry::cITSJewelryBuyer *(__cdecl *)()>(0x701d3c)() : Dialog::Create();
        void *made = reinterpret_cast<uint8_t *>(face) - 8;
        Log(N(int32_t(_msize(made))) + " bytes, refs " + N(int32_t(vtpair::WordAt(made, 4))) + " table " +
            N(vtpair::IsTableOf(vtpair::WordAt(made, 8), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours,
                                Dialog::kOriginalFaceVTable)));
        cITSObjectDialog *objectFace = face->AsObjectDialog();
        Log("object face +" + N(int32_t(U(objectFace) - U(made))));
        Log("face count " + N(int32_t(face->AddRef())));
        Log("object face count " + N(int32_t(objectFace->AddRef())));
        Log("face count " + N(int32_t(face->Release())));
        objectFace->Release(); // the last: the object goes
        s.Finish(kDeletingDestructor);
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, "create", logs[0], logs[1]);
}

DIFF_TEST(JewelryPurchase_QueryInterface, 0x702b4f)
{
    JewelryStands stands;
    for (const uint32_t iid :
         {1u, cIGZWinProc::kIid, cITSObjectDialog::kIID, jewelry::cITSJewelryBuyer::kIid, 0xdeadbeefu}) {
        Both<JewelryScene>(ctx, "iid " + Hex(iid), [&](JewelryScene &s) {
            void *out = &s;
            s.CallBool("QueryInterface", kQueryInterface, iid, &out);
            Log(out == &s ? "untouched" : Tag(out));
            s.CallBool("no out", kQueryInterface, iid, static_cast<void **>(nullptr));
            // The other faces' own slots 0 to 2.
            for (const int face : {8, 0xc}) {
                out = &s;
                const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                Log("face " + N(found) + (out == &s ? "untouched" : Tag(out)));
                for (const unsigned slot : {1u, 1u, 2u})
                    Log("face count " + Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)));
            }
        });
    }
}

// The bodies the class shares with others (0x15e550, 0x22e983, 0x1f9910, 0x418b80, 0x300a0, 0x1474b0), through the
// vtables, with the states of the object dialog face.
DIFF_TEST(JewelryPurchase_ObjectDialogFace, 0x70353d)
{
    JewelryStands stands;
    const auto face = [](JewelryScene &s) {
        Log("state " + Hex(cc_test::CallSlot<uint32_t>(s.Face(0xc), 7)) + " target " +
            Hex(cc_test::CallSlot<uint32_t>(s.Face(0xc), 12)));
    };
    for (const bool open : {false, true}) {
        Both<JewelryScene>(ctx, open ? "with a window" : "without one", [&](JewelryScene &s) {
            if (open) s.TakeWindow();
            cc_test::CallSlot<void>(s.Face(0xc), 3, 7u); // two nops
            cc_test::CallSlot<void>(s.Face(0xc), 4, 7u);
            Log("object face " + Tag(cc_test::CallSlot<void *>(s.Face(8), 9)));
            Log("slot 26 " + N(cc_test::CallSlot<bool>(s.object, 26, s.window.get(), &s)));
            s.TakeLook();
            s.d->mGoodsKind = 0x1234;
            Log("outfit " + Tag(cc_test::CallSlot<void *>(s.Face(8), 3)) + " goods " +
                Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 4)));
            s.d->mState = 3;
            s.CallVoid("SetTarget", kSetTarget, 0x1234u);
            face(s);
            s.CallVoid("SetTarget", kSetTarget, 0u);
            s.CallVoid("Accept", kAccept);
            face(s);
            s.d->mState = 1;
            s.CallVoid("MarkClosed", kMarkClosed);
            face(s);
            s.CallBool("cancel", kCancelCart);
            face(s);
        });
    }
}

DIFF_TEST(JewelryPurchase_GetName, 0x701e17)
{
    JewelryStands stands;
    SameName<JewelryScene>(ctx, kGetName, 0x10dddc8, 0x10ddde8);
}

DIFF_TEST(JewelryPurchase_Bind, 0x703749)
{
    JewelryStands stands;
    const auto bind = [&](const std::string &what, uint8_t kind, bool hasObject, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            uint8_t parameters[16];
            std::memset(parameters, 0x2c, sizeof parameters);
            parameters[9] = kind;
            parameters[0xf] = 2;
            s.d->mState = 3;
            s.d->mStock = 77;
            s.d->mStockLimit = 78;
            s.d->mUnidentified75 = true;
            s.TakeTarget();
            s.simOutfit.partKeys.clear();
            prepare(s);
            s.CallVoid("Bind", kBind, hasObject ? s.frame.get() : nullptr, &parameters);
        });
    };
    const Prepare nothing = [](JewelryScene &) {};
    constexpr uint8_t kShop = 0x2c, kFamily = 0x2b;
    bind("a family", kFamily, true, nothing);
    bind("without an object", kFamily, false, nothing);
    bind("a shop without an object", kShop, false, nothing);
    bind("without a target", kFamily, true, [](JewelryScene &s) { s.d->mTarget = nullptr; });
    bind("without globals", kFamily, true, [](JewelryScene &s) { s.cells.Set(kCellGlobals, 0u); });
    bind("without families", kFamily, true, [](JewelryScene &s) { s.hasFamilies = false; });
    bind("not a person", kFamily, true, [](JewelryScene &s) { s.target.faces.clear(); });
    bind("without a family", kFamily, true, [](JewelryScene &s) { s.hasFamily = false; });
    bind("without a model", kFamily, true, [](JewelryScene &s) { s.hasModel = false; });
    for (const uint32_t count : {1u, 3u})
        bind(N(int32_t(count)) + " hairs", kFamily, true, [=](JewelryScene &s) { s.buyerOutfit.Put(kHair, 1, count); });
    bind("hair for another category", kFamily, true, [=](JewelryScene &s) { s.buyerOutfit.Put(kHair, 2, 1); });
    bind("a family with jewelry", kFamily, true, [](JewelryScene &s) {
        static const Key kOwned[] = {Piece(9), Piece(3), Piece(9)};
        for (int i = 0; i < 3; ++i) {
            Thing &owned = s.New<Thing>("owned" + N(i)), &fragment = s.New<Thing>("fragment" + N(i));
            owned.faces[0x0c560f33] = &fragment;
            fragment.Answer(21, [i] { return U(&kOwned[i]); });
            s.familyObjects.push_back(&owned);
        }
        s.familyObjects.push_back(&s.New<Thing>("something else"));
        s.familyObjects.push_back(nullptr);
        s.OwnJewelry(4);
    });
    // A shop: the locals from the third on.
    const std::vector<uint16_t> locals = {7, 8, 0xfffe, 12345, 23456, 6, 40, 3, 0xffff, 99};
    for (size_t count = 0; count <= locals.size(); ++count) {
        bind("a shop with " + N(int32_t(count)) + " locals", kShop, true, [&](JewelryScene &s) {
            s.locals.assign(locals.begin(), locals.begin() + static_cast<ptrdiff_t>(count));
        });
    }
    bind("a shop's cart without its face", kShop, true, [&](JewelryScene &s) {
        s.shopCart.faces.clear();
        s.locals = locals;
    });
    bind("a shop with negative prices", kShop, true, [&](JewelryScene &s) {
        s.locals = {0, 0, 1, 0x8001, 0xd8f0, 0, 0, 0xffff, 2};
    });
}

// ---- Showing the dialog ---------------------------------------------------------------------------------------------

DIFF_TEST(JewelryPurchase_LoadWindow, 0x70262d)
{
    JewelryStands stands;
    const auto load = [&](const char *what, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            prepare(s);
            s.CallBool("LoadWindow", kLoadWindow);
        });
    };
    load("loaded", [](JewelryScene &) {});
    load("in another window", [](JewelryScene &s) { s.window.parent = &s.oldParent; });
    load("already there", [](JewelryScene &s) { s.TakeWindow(); });
    load("no script", [](JewelryScene &s) { s.scriptLoads = false; });
    load("no set", [](JewelryScene &s) { s.scriptHasSet = false; });
    load("no window", [](JewelryScene &s) { s.scriptHasWindow = false; });
    load("no host", [](JewelryScene &s) { s.window.faces.clear(); });
    load("refused", [](JewelryScene &s) { s.hostAnswer = false; });
}

DIFF_TEST(JewelryPurchase_Show, 0x703e13)
{
    JewelryStands stands;
    const auto show = [&](const char *what, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.TakeCart(s.familyCart);
            s.TakeLook();
            s.AddWindows();
            s.AddHosts();
            s.AddCosmetics();
            prepare(s);
            s.CallBool("Show", kShow);
        });
    };
    show("shown", [](JewelryScene &) {});
    show("for a shop", [](JewelryScene &s) {
        s.TakeShop();
        s.TakeTarget();
        s.d->mStockLimit = 5;
        s.d->mStock = 4;
    });
    show("no main window", [](JewelryScene &s) { s.hasMainWindow = false; });
    show("no toolbar", [](JewelryScene &s) { s.cells.Set(kCellToolbar, 0u); });
    show("no simulator", [](JewelryScene &s) { s.hasSimulator = false; });
    show("no globals", [](JewelryScene &s) { s.cells.Set(kCellGlobals, 0u); });
    show("no window manager", [](JewelryScene &s) {
        s.cells.Set(0x10cc2e4, 0u);
        s.services.erase({0xa417445e, 0x5a4});
    });
    show("no script", [](JewelryScene &s) { s.scriptHasSet = false; });
    show("busy", [](JewelryScene &s) { s.d->mBusy = true; });
    show("odd sizes", [](JewelryScene &s) {
        s.mainWindow.area = {0, 0, 100, 151};
        s.window.area = {0, 0, 301, 200};
    });
}

DIFF_TEST(JewelryPurchase_FillWindow, 0x704a73)
{
    JewelryStands stands;
    const auto fill = [&](const std::string &what, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.AddWindows();
            s.AddHosts();
            s.AddCosmetics();
            s.TakeCart(s.familyCart);
            s.TakeLook();
            s.d->mMannequin = nullptr;
            s.texts["kJewelryBinFilePrimary"] = "primary.bin";
            s.floats["kUpAxisRotationSpeed"] = 0.25f;
            s.floats["kFOV"] = 31.0f;
            s.d->mStock = 6;
            s.d->mStockLimit = 20;
            prepare(s);
            s.AddProperties(s.d->mProperties);
            WindowMessage message = Message(5);
            s.CallBool("fill", kOnGenMessage5, s.window.get(), &message);
            s.Dump("filled");
            s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        });
    };
    fill("everything", [](JewelryScene &) {});
    fill("on a vacation", [](JewelryScene &s) {
        s.neighborhoodKind = 6;
        s.texts["kJewelryBinFileMountains"] = "mountains.bin";
    });
    fill("for a shop", [](JewelryScene &s) {
        s.TakeShop();
        s.TakeTarget();
    });
    fill("no field of view", [](JewelryScene &s) { s.floats.clear(); });
    fill("no outfit", [](JewelryScene &s) { s.d->mOutfit = nullptr; });
    fill("no mannequin", [](JewelryScene &s) { s.window.parts.erase({kMannequinWindow, cITSWinSimView::kIID}); });
    fill("no jewelry window", [](JewelryScene &s) { s.window.directParts.erase({Dialog::kJewelryWindow, cIGZWinProcHost::kIID}); });
    fill("no cart window", [](JewelryScene &s) { s.window.directParts.erase({Dialog::kCartWindow, cIGZWinProcHost::kIID}); });
    fill("no meter window", [](JewelryScene &s) { s.window.parts.erase({kStockMeterWindow, cIGZWinProcHost::kIID}); });
    fill("no meter", [](JewelryScene &s) { s.makesMeter = false; });
    fill("a button missing", [](JewelryScene &s) { s.window.children.erase(0x202); });
    fill("a cosmetic without an overlay", [](JewelryScene &s) { s.cosmetics[s.bin.get()].push_back(nullptr); });
    fill("filled before", [](JewelryScene &s) {
        s.d->mJewelryGrid = s.oldParent.As<Grid>();
        s.d->mStockMeter = s.persist.As<jewelry::cIProgressBar>();
        s.d->mCategory = 5;
        s.OwnJewelry(3);
    });
    Both<JewelryScene>(ctx, "no window", [&](JewelryScene &s) {
        s.TakeWindow();
        WindowMessage message = Message(5);
        s.CallBool("fill", kOnGenMessage5, static_cast<void *>(nullptr), &message);
    });
}

DIFF_TEST(JewelryPurchase_LetGo, 0x705608)
{
    JewelryStands stands;
    Both<JewelryScene>(ctx, "all", [&](JewelryScene &s) {
        s.TakeAll();
        s.AddProperties(s.d->mProperties);
        s.OwnJewelry(1);
        s.familyCart.keys = {Piece(1)};
        s.CallVoid("bins", kSelectBins);
        WindowMessage message = Message(6);
        s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        s.CallBool("again", kOnGenMessage6, s.window.get(), &message);
    });
}

DIFF_TEST(JewelryPurchase_LoadBins, 0x703551)
{
    JewelryStands stands;
    for (const bool named : {true, false}) {
        for (const uint32_t kind : {0u, 1u, 4u, 5u, 6u, 7u, 8u}) {
            Both<JewelryScene>(ctx, "kind " + N(int32_t(kind)) + (named ? " named" : " unnamed"), [&](JewelryScene &s) {
                s.neighborhoodKind = kind;
                if (named) {
                    s.texts = {{"kJewelryBinFilePrimary", "primary.bin"},
                               {"kJewelryBinFileAsia", "asia.bin"},
                               {"kJewelryBinFileMountains", "mountains.bin"},
                               {"kJewelryBinFileTropics", "tropics.bin"}};
                }
                s.d->mBin = s.persist.As<cIGZUnknown>();
                s.d->mVacationBin = s.persist.As<cIGZUnknown>();
                s.CallVoid("LoadBins", kLoadBins);
            });
        }
    }
}

DIFF_TEST(JewelryPurchase_HasJewelry, 0x7024f4)
{
    JewelryStands stands;
    const auto has = [&](const std::string &what, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.AddCosmetics();
            s.d->mBin = s.bin.As<cIGZUnknown>();
            s.d->mSpecies = 0x31;
            prepare(s);
            s.CallBool("HasJewelry", kHasJewelry, 4u, 2u);
        });
    };
    const auto vacation = [](JewelryScene &s) { s.d->mVacationBin = s.vacationBin.As<cIGZUnknown>(); };
    has("first a ring", [](JewelryScene &) {});
    has("on a vacation", vacation);
    has("first a hat", [](JewelryScene &s) { std::swap(s.cosmetics[s.bin.get()][1], s.cosmetics[s.bin.get()][2]); });
    has("no face of a mesh overlay", [](JewelryScene &s) { s.entries[0x11]->faces.clear(); });
    has("nothing", [](JewelryScene &s) { s.cosmetics.clear(); });
    has("no mesh overlay", [](JewelryScene &s) { s.cosmetics[s.bin.get()].resize(1); });
    has("only on a vacation", [&](JewelryScene &s) {
        vacation(s);
        s.cosmetics[s.bin.get()].resize(1);
    });
    has("nothing on a vacation either", [&](JewelryScene &s) {
        vacation(s);
        s.cosmetics.clear();
    });
}

// ---- The buttons ----------------------------------------------------------------------------------------------------

DIFF_TEST(JewelryPurchase_Buttons, 0x7050c8)
{
    JewelryStands stands;
    // Slot 13 is 0x62d007, shared with other dialogs: through the vtable on both routes.
    const Entry onCommand{0x62d007, 0, 13, nullptr};
    const auto click = [&](const std::string &what, uint32_t command, uint32_t id, bool byCommand, Prepare prepare,
                           bool hasWindow = true) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.TakeAll();
            s.Select(0, {0x31});
            s.NewEntry("selected", 0x31);
            prepare(s);
            WindowMessage message = Message(WindowMessage::kCommand, command, id);
            void *window = hasWindow ? s.window.get() : nullptr;
            if (byCommand) Log("command " + N(cc_test::CallSlot<bool>(s.object, onCommand.slot, window, &message)));
            else s.CallBool("click", kOnButtonClick, window, &message);
        });
    };
    const Prepare nothing = [](JewelryScene &) {};
    std::vector<uint32_t> ids = {Dialog::kButtonAccept, Dialog::kButtonCancel, Dialog::kButtonAddToCart,
                                 Dialog::kButtonRemoveFromCart, Dialog::kButtonFemale, Dialog::kButtonMale,
                                 Dialog::kButtonJewelry, Dialog::kButtonCart, 0, 0x206, 0x402, 0x6605, 0x99ff,
                                 0x921bfda0, 0x921bfda8, 0x8ccd0002};
    for (uint32_t i = 0; i < 6; ++i) ids.push_back(Dialog::kFirstAgeButton + i);
    for (uint32_t i = 0; i < 5; ++i) ids.push_back(Dialog::kFirstTab + i);
    for (const uint32_t id : kCategoryButtons) ids.push_back(id);
    for (const uint32_t id : ids) {
        click("button " + Hex(id), Dialog::kCommandButtonClick, id, false, nothing);
        click("button, cart shown, " + Hex(id), Dialog::kCommandButtonClick, id, false, [](JewelryScene &s) {
            s.d->mGridButton = Dialog::kButtonCart;
            s.d->mCategory = 3;
        });
    }
    click("a tab without a panel", Dialog::kCommandButtonClick, 0x6602, false,
          [](JewelryScene &s) { s.window.children.erase(Dialog::kJewelryWindow); });
    click("no window", Dialog::kCommandButtonClick, Dialog::kButtonCancel, false, nothing, false);
    click("a click", Dialog::kCommandButtonClick, Dialog::kButtonCancel, true, nothing);
    click("another command", 0x1234, Dialog::kButtonCancel, true, nothing);
}

DIFF_TEST(JewelryPurchase_AddToCart, 0x7027ca)
{
    JewelryStands stands;
    const auto add = [&](const std::string &what, Prepare prepare, bool hasGrid = true) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.TakeAll();
            s.d->mStockLimit = 0;
            for (const uint32_t instance : {0x31u, 0x32u, 0x33u, 0x34u}) s.NewEntry("piece" + Hex(instance), instance);
            s.Select(0, {0x31, 0x32, 0x33, 0x34});
            prepare(s);
            s.CallBool("add", kAddToCart, hasGrid ? s.grids[0].get() : nullptr);
        });
    };
    const Prepare nothing = [](JewelryScene &) {};
    add("all", nothing);
    add("no grid", nothing, false);
    add("no cart grid", [](JewelryScene &s) { s.d->mCartGrid = nullptr; });
    add("nothing selected", [](JewelryScene &s) { s.grids[0].selected.clear(); });
    add("one is in the cart", [](JewelryScene &s) { s.familyCart.keys = {Piece(0x32)}; });
    add("the family has one", [](JewelryScene &s) { s.OwnJewelry(0x33); });
    add("one is not in the catalog", [](JewelryScene &s) { s.entries.erase(0x31); });
    add("one is not an accessory", [](JewelryScene &s) { s.entries[0x32]->parts = 0x21; });
    for (const int32_t stock : {0, 1, 2, 3, 9}) {
        for (const int32_t limit : {-1, 0, 1, 20}) {
            add("stock " + N(stock) + " of " + N(limit), [=](JewelryScene &s) {
                s.d->mStock = stock;
                s.d->mStockLimit = limit;
                s.familyCart.keys = {Piece(0x41)};
            });
        }
    }
}

DIFF_TEST(JewelryPurchase_RemoveFromCart, 0x702968)
{
    JewelryStands stands;
    const auto remove = [&](const std::string &what, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.TakeAll();
            s.d->mGridButton = Dialog::kButtonCart;
            s.grids[1].items = {Piece(0x31), Piece(0x32), Piece(0x33)};
            s.familyCart.keys = s.grids[1].items;
            prepare(s);
            s.CallBool("remove", kRemoveFromCart);
        });
    };
    remove("nothing", [](JewelryScene &) {});
    remove("one", [](JewelryScene &s) { s.Select(1, {0x32}); });
    remove("all", [](JewelryScene &s) { s.Select(1, {0x31, 0x32, 0x33}); });
    remove("no cart grid", [](JewelryScene &s) { s.d->mCartGrid = nullptr; });
}

DIFF_TEST(JewelryPurchase_ChangeMannequin, 0x702a18)
{
    JewelryStands stands;
    for (const uint32_t category : {0u, 3u, 5u, 9u}) {
        for (const bool hasOutfit : {true, false}) {
            Both<JewelryScene>(ctx, "category " + N(int32_t(category)) + " outfit " + N(hasOutfit), [&](JewelryScene &s) {
                s.TakeAll();
                if (!hasOutfit) s.d->mOutfit = nullptr;
                s.d->mClothesStale = false;
                s.d->mCategory = 6;
                s.d->mPreviousCategory = category;
                s.d->mSpecies = 0x11;
                s.CallBool("change", kChangeMannequin);
            });
        }
    }
}

DIFF_TEST(JewelryPurchase_ShowGrid, 0x70404c)
{
    JewelryStands stands;
    for (const uint32_t id : {Dialog::kJewelryWindow, Dialog::kCartWindow, 5u}) {
        for (int missing = 0; missing < 4; ++missing) {
            Both<JewelryScene>(ctx, "window " + Hex(id) + " without " + N(missing), [&](JewelryScene &s) {
                if (missing != 1) s.TakeWindow();
                s.TakeGrids();
                if (missing == 2) s.d->mCartGrid = nullptr;
                if (missing == 3) s.d->mJewelryGrid = nullptr;
                s.CallBool("show", kShowGrid, id);
                // Slot 34 (0x6d0869, a body shared with cTSWinProcClothingPurchaseDialog).
                cc_test::CallSlot<void>(s.object, 34, id == 5u);
            });
        }
    }
}

DIFF_TEST(JewelryPurchase_Categories, 0x702062)
{
    using Fn = uint32_t(__stdcall *)(uint32_t);
    const Fn category = ctx.Original<Fn>(0x702062);
    const Fn button = ctx.Original<Fn>(0x701dbe);
    for (uint32_t id = 0x921bfd9e; id < 0x921bfdac; ++id) {
        ++ctx.cases;
        if (category(id) != Dialog::CategoryOfButton(id)) ctx.Fail("button 0x%x", id);
    }
    for (uint32_t index = 0; index < 20; ++index) {
        ++ctx.cases;
        if (button(index) != Dialog::ButtonOfCategory(index)) ctx.Fail("category %u", index);
    }
}

DIFF_TEST(JewelryPurchase_ButtonOfCategory, 0x701dbe)
{
    using Fn = uint32_t(__stdcall *)(uint32_t);
    const Fn button = ctx.Original<Fn>(0x701dbe);
    for (uint32_t index = 0; index < 20; ++index) {
        ++ctx.cases;
        if (button(index) != Dialog::ButtonOfCategory(index)) ctx.Fail("category %u", index);
    }
}

DIFF_TEST(JewelryPurchase_SelectCategory, 0x702168)
{
    JewelryStands stands;
    for (const uint32_t ages : {1u, 2u, 8u}) {
        for (const uint32_t button : {0x921bfda1u, 0x921bfda2u, 0x921bfda3u, 0x921bfda4u, 0x921bfda5u, 0x921bfda6u,
                                      0x921bfda7u, 5u}) {
            Both<JewelryScene>(ctx, "button " + Hex(button) + " ages " + Hex(ages), [&](JewelryScene &s) {
                s.TakeAll();
                s.d->mAges = ages;
                s.d->mCategory = 4;
                s.d->mClothesStale = false;
                s.d->mMannequin = nullptr;
                s.CallVoid("select", kSelectCategory, button);
            });
        }
    }
    Both<JewelryScene>(ctx, "no panel", [&](JewelryScene &s) {
        s.TakeAll();
        s.d->mAges = 1;
        s.window.parts.erase({Dialog::kJewelryWindow, ::cIGZWin::kIid});
        s.CallVoid("select", kSelectCategory, 0x921bfda2u);
    });
}

DIFF_TEST(JewelryPurchase_UpdateCategoryButtons, 0x70362f)
{
    JewelryStands stands;
    for (const uint32_t category : {0u, 3u, 4u, 5u, 6u, 9u, 12u, 7u}) {
        for (const bool hasPanel : {true, false}) {
            Both<JewelryScene>(ctx, "category " + N(int32_t(category)) + " panel " + N(hasPanel), [&](JewelryScene &s) {
                s.TakeWindow();
                if (hasPanel) s.AddWindows();
                s.d->mCategory = category;
                s.CallVoid("update", kUpdateCategoryButtons);
            });
        }
    }
}

// ---- The grids and the texts ----------------------------------------------------------------------------------------

DIFF_TEST(JewelryPurchase_SelectBins, 0x702348)
{
    JewelryStands stands;
    for (const uint32_t tab : {0x6600u, 0x6601u, 0x6602u, 0x6603u, 0x6604u, 0x6605u, 0x65ffu, 0u}) {
        for (const bool refill : {false, true}) {
            Both<JewelryScene>(ctx, "tab " + Hex(tab) + " refill " + N(refill), [&](JewelryScene &s) {
                s.TakeAll();
                s.d->mTab = 0x6603;
                s.CallVoid("before", kSelectBins);
                s.d->mTab = tab;
                if (refill) s.CallVoid("refill", kRefillGrid);
                else s.CallVoid("select", kSelectBins);
                alignas(4) uint8_t memory[sizeof(jewelry::cITSJewelryBuyer::BinSet)];
                auto *bins = s.Call<jewelry::cITSJewelryBuyer::BinSet *>(kGetBins, static_cast<void *>(memory));
                std::string text = bins == static_cast<void *>(memory) ? "bins " : "elsewhere ";
                for (const uint32_t bin : *bins) text += Hex(bin) + " ";
                Log(text);
                difftest::AllocationCounter counter;
                bins->~set();
                s.blocks += long(counter.Blocks());
            });
        }
    }
}

DIFF_TEST(JewelryPurchase_GetBins, 0x7020fb)
{
    JewelryStands stands;
    for (const std::initializer_list<uint32_t> values : {std::initializer_list<uint32_t>{}, {3}, {5, 1, 5, 9, 2, 1}}) {
        Both<JewelryScene>(ctx, N(int32_t(values.size())) + " bins", [&](JewelryScene &s) {
            {
                difftest::AllocationCounter counter;
                s.d->mBins.assign(values);
                s.blocks += long(counter.Blocks());
            }
            alignas(4) uint8_t memory[sizeof(jewelry::cITSJewelryBuyer::BinSet)];
            auto *bins = s.Call<jewelry::cITSJewelryBuyer::BinSet *>(kGetBins, static_cast<void *>(memory));
            std::string text = "bins ";
            for (const uint32_t bin : *bins) text += Hex(bin) + " ";
            Log(text + N(int32_t(bins->size())));
            difftest::AllocationCounter counter;
            bins->~set();
            s.blocks += long(counter.Blocks());
        });
    }
}

DIFF_TEST(JewelryPurchase_RefillGrid, 0x7040ae)
{
    JewelryStands stands;
    for (const uint32_t button : {Dialog::kButtonJewelry, Dialog::kButtonCart, 0u}) {
        Both<JewelryScene>(ctx, "button " + Hex(button), [&](JewelryScene &s) {
            s.TakeAll();
            s.d->mGridButton = button;
            s.CallVoid("refill", kRefillGrid);
        });
    }
}

DIFF_TEST(JewelryPurchase_RefillJewelryGrid, 0x703f8a)
{
    JewelryStands stands;
    for (const int missing : {0, 1, 2}) {
        Both<JewelryScene>(ctx, "without " + N(missing), [&](JewelryScene &s) {
            s.TakeAll();
            if (missing == 1) s.d->mJewelryGrid = nullptr;
            if (missing == 2) s.window.parts.erase({kTabWindow, ::cIGZWin::kIid});
            s.CallVoid("refill", kRefillJewelryGrid);
        });
    }
}

DIFF_TEST(JewelryPurchase_UpdateControls, 0x704125)
{
    JewelryStands stands;
    const auto update = [&](const std::string &what, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.TakeAll();
            prepare(s);
            s.CallVoid("update", kUpdateControls);
            s.CallVoid("again", kUpdateControls);
        });
    };
    for (const uint32_t ages : kAges) {
        for (const bool cameras : {false, true}) {
            update("ages " + Hex(ages) + " cameras " + N(cameras), [=](JewelryScene &s) {
                s.d->mAges = ages;
                if (!cameras) return;
                float value = 0.5f;
                for (const char *age : {"Toddler", "Child", "Teen", "YoungAdult", "Adult", "Elder"}) {
                    s.floats["k" + std::string(age) + "CameraTranslationFactor"] = value;
                    s.floats["k" + std::string(age) + "CameraZoomFactor"] = value + 0.25f;
                    value += 1.0f;
                }
            });
        }
    }
    update("a camera without a mannequin", [](JewelryScene &s) {
        s.floats["kAdultCameraTranslationFactor"] = 1.0f;
        s.d->mMannequin = nullptr;
    });
    for (const uint32_t genders : {0u, 1u, 2u, 3u})
        update("genders " + Hex(genders), [=](JewelryScene &s) { s.d->mGenders = genders; });
    for (const uint32_t category : {0u, 3u, 4u, 5u, 6u, 9u, 12u}) {
        update("category " + N(int32_t(category)), [=](JewelryScene &s) {
            s.d->mCategory = category;
            s.d->mTab = 0x6602;
            s.d->mGridButton = Dialog::kButtonCart;
        });
    }
    // The total against the funds.
    for (const int32_t funds : {199, 200, 201}) {
        for (const bool canCheckOut : {false, true}) {
            update("funds " + N(funds) + " can " + N(canCheckOut), [=](JewelryScene &s) {
                s.familyCart.keys = {Piece(1), Piece(2)};
                s.familyCart.canCheckOut = canCheckOut;
                s.d->mFunds = funds;
            });
        }
    }
    update("no window", [](JewelryScene &s) { s.d->mWindow = nullptr; });
    update("no texts", [](JewelryScene &s) {
        s.window.children.erase(kTotalText);
        s.window.children.erase(kCountText);
    });
    update("no grids", [](JewelryScene &s) { s.d->mJewelryGrid = s.d->mCartGrid = nullptr; });
    update("no language", [](JewelryScene &s) { s.hasLanguage = false; });
    update("formats kept", [](JewelryScene &s) {
        s.d->mCountFormat.FromChar("%s!");
        s.d->mTotalFormat.FromChar("%s?");
    });
    for (const uint32_t refused : {0u, 0x31u, 0x32u}) {
        update("selected, refused " + Hex(refused), [=](JewelryScene &s) {
            s.Select(0, {0x31, 0x32});
            s.Select(1, {0x33});
            s.familyCart.refused = {refused};
        });
    }
}

DIFF_TEST(JewelryPurchase_UpdateStockMeter, 0x7048d7)
{
    JewelryStands stands;
    const auto update = [&](const std::string &what, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.TakeAll();
            s.TakeShop();
            s.shopCart.keys = {Piece(1), Piece(2), Piece(3)};
            s.shopCart.before = 1;
            prepare(s);
            s.CallVoid("update", kUpdateStockMeter);
        });
    };
    update("a shop", [](JewelryScene &) {});
    update("more than there is", [](JewelryScene &s) { s.d->mStock = 1; });
    update("a family", [](JewelryScene &s) { s.d->mForShop = false; });
    for (const int32_t limit : {-1, 0, 1})
        update("limit " + N(limit), [=](JewelryScene &s) { s.d->mStockLimit = limit; });
    update("no target", [](JewelryScene &s) { s.d->mTarget = nullptr; });
    update("no meter", [](JewelryScene &s) { s.d->mStockMeter = nullptr; });
    update("no text", [](JewelryScene &s) { s.window.children.erase(kStockText); });
    update("no language", [](JewelryScene &s) { s.hasLanguage = false; });
}

DIFF_TEST(JewelryPurchase_CartTotal, 0x7020e9)
{
    JewelryStands stands;
    for (const bool hasCart : {false, true}) {
        Both<JewelryScene>(ctx, "cart " + N(hasCart), [&](JewelryScene &s) {
            if (hasCart) s.TakeCart(s.familyCart);
            s.familyCart.keys = {Piece(1)};
            Log("total " + N(s.Call<int32_t>(kGetCartTotal)));
        });
    }
}

// ---- What the grids ask ---------------------------------------------------------------------------------------------

DIFF_TEST(JewelryPurchase_CartQuestions, 0x702057)
{
    JewelryStands stands;
    for (const uint32_t instance : {1u, 2u}) {
        Both<JewelryScene>(ctx, "piece " + N(int32_t(instance)), [&](JewelryScene &s) {
            s.TakeCart(s.familyCart);
            s.familyCart.keys = {Piece(1)};
            const Key key = Piece(instance);
            Log("price " + N(s.Call<int32_t>(kGetUnitPrice)));
            s.CallBool("in the cart", kIsInCart, &key);
        });
    }
}

DIFF_TEST(JewelryPurchase_IsInCart, 0x701e83)
{
    JewelryStands stands;
    for (const uint32_t instance : {1u, 2u}) {
        Both<JewelryScene>(ctx, "piece " + N(int32_t(instance)), [&](JewelryScene &s) {
            s.TakeCart(s.familyCart);
            s.familyCart.keys = {Piece(2)};
            const Key key = Piece(instance);
            s.CallBool("in the cart", kIsInCart, &key);
        });
    }
}

DIFF_TEST(JewelryPurchase_IsOwned, 0x701e8e)
{
    JewelryStands stands;
    const auto owned = [&](const std::string &what, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.TakeTarget();
            s.familyOwns = {7};
            prepare(s);
            for (const uint32_t instance : {7u, 8u}) {
                const Key key = Piece(instance);
                s.CallBool("owned", kIsOwned, &key);
            }
        });
    };
    owned("a family", [](JewelryScene &) {});
    owned("no family", [](JewelryScene &s) { s.hasFamily = false; });
    owned("not a person", [](JewelryScene &s) { s.target.faces.clear(); });
    owned("no target", [](JewelryScene &s) { s.d->mTarget = nullptr; });
    owned("no families", [](JewelryScene &s) { s.hasFamilies = false; });
    owned("no simulator", [](JewelryScene &s) { s.hasSimulator = false; });
    owned("no globals", [](JewelryScene &s) { s.cells.Set(kCellGlobals, 0u); });
}

DIFF_TEST(JewelryPurchase_AgeCode, 0x701d82)
{
    JewelryStands stands;
    for (const uint32_t ages : kAges) {
        Both<JewelryScene>(ctx, "ages " + Hex(ages), [&](JewelryScene &s) {
            s.d->mAges = ages;
            Log("code " + N(int32_t(s.Call<uint32_t>(kGetAgeCode))));
        });
    }
}

DIFF_TEST(JewelryPurchase_GenderCode, 0x701e71)
{
    JewelryStands stands;
    for (const uint32_t genders : {0u, 1u, 2u, 3u}) {
        Both<JewelryScene>(ctx, "genders " + Hex(genders), [&](JewelryScene &s) {
            s.d->mGenders = genders;
            Log("code " + N(int32_t(s.Call<uint32_t>(kGetGenderCode))));
        });
    }
}

DIFF_TEST(JewelryPurchase_SelectionChanged, 0x702f37)
{
    JewelryStands stands;
    for (const bool hasGrid : {true, false}) {
        Both<JewelryScene>(ctx, "grid " + N(hasGrid), [&](JewelryScene &s) {
            s.TakeAll();
            if (!hasGrid) s.d->mJewelryGrid = nullptr;
            s.Select(0, {0x31});
            s.CallVoid("changed", kOnSelectionChanged);
        });
    }
}

// ---- The mannequin --------------------------------------------------------------------------------------------------

DIFF_TEST(JewelryPurchase_RefreshMannequin, 0x7014cf)
{
    JewelryStands stands;
    const auto refresh = [&](const std::string &what, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.TakeAll();
            s.grids[0].items = {Piece(0x31), Piece(0x32)};
            prepare(s);
            s.CallVoid("refresh", kRefreshMannequin);
        });
    };
    const auto undressed = [](JewelryScene &s) {
        s.buyerOutfit.partKeys.clear();
        s.buyerOutfit.has.clear();
        s.buyerOutfit.Put(kHair, 1, 1);
    };
    refresh("dressed", [](JewelryScene &) {});
    refresh("clothes are fine", [](JewelryScene &s) { s.d->mClothesStale = false; });
    refresh("no outfit", [](JewelryScene &s) { s.d->mOutfit = nullptr; });
    refresh("no mannequin", [](JewelryScene &s) { s.d->mMannequin = nullptr; });
    refresh("no grid", [](JewelryScene &s) {
        s.d->mJewelryGrid = nullptr;
        s.hasRoot = false; // AttachFace needs the grid
    });
    refresh("formal", [](JewelryScene &s) { s.d->mCategory = 5; });
    // What the Sim that buys wears: bits for the body, the top and the bottom having keys, and for having the parts.
    for (int keys = 0; keys < 8; ++keys) {
        for (int has = 0; has < 8; ++has) {
            refresh("keys " + N(keys) + " has " + N(has), [&, keys, has](JewelryScene &s) {
                undressed(s);
                const uint32_t parts[] = {kBody, kTop, kBottom};
                for (int i = 0; i < 3; ++i) {
                    if ((keys >> i & 1) != 0) s.buyerOutfit.Put(parts[i], 1, 2);
                    s.buyerOutfit.has.erase({parts[i], 1});
                    if ((has >> i & 1) != 0) s.buyerOutfit.has.insert({parts[i], 1});
                }
            });
        }
    }
    refresh("empty lists", [&](JewelryScene &s) {
        undressed(s);
        for (const uint32_t part : {kBody, kTop, kBottom}) s.buyerOutfit.Put(part, 1, 0);
    });
    // Another age or gender: the catalog's clothes.
    for (int found = 0; found < 8; ++found) {
        refresh("the catalog has " + N(found), [&, found](JewelryScene &s) {
            s.d->mAges = 4;
            s.d->mCategory = 3;
            if ((found & 1) != 0) s.skins[kBody] = {&s.NewEntry("body", 0x71), &s.NewEntry("body2", 0x72)};
            if ((found & 2) != 0) s.skins[kTop] = {&s.NewEntry("top", 0x73)};
            if ((found & 4) != 0) s.skins[kBottom] = {&s.NewEntry("bottom", 0x74)};
        });
    }
    refresh("another gender", [](JewelryScene &s) { s.d->mGenders = 1; });
    refresh("nothing at all", [](JewelryScene &s) {
        s.d->mGenders = 1;
        s.picksRandom = false;
    });
    // Hair.
    refresh("no hair", [&](JewelryScene &s) {
        undressed(s);
        s.buyerOutfit.partKeys[{kHair, 1}].clear();
    });
    refresh("hair does not load", [](JewelryScene &s) { s.hairLoads = false; });
    refresh("hair for the category", [](JewelryScene &s) {
        s.d->mCategory = 5;
        s.fittingHair[0x20] = &s.NewEntry("formalHair", 0x902);
    });
    refresh("no hair fits", [](JewelryScene &s) { s.fittingHair.clear(); });
}

DIFF_TEST(JewelryPurchase_AttachFace, 0x7045c8)
{
    JewelryStands stands;
    const auto attach = [&](const std::string &what, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.TakeAll();
            prepare(s);
            s.CallVoid("attach", kAttachFace);
        });
    };
    for (const uint32_t ages : kAges) {
        for (const uint32_t genders : {1u, 2u}) {
            attach("ages " + Hex(ages) + " genders " + Hex(genders), [=](JewelryScene &s) {
                s.d->mAges = ages;
                s.d->mGenders = genders;
            });
        }
    }
    for (const int parts : {1, 3}) {
        attach(N(parts) + " linked parts", [=](JewelryScene &s) {
            for (int i = 0; i < parts; ++i) s.linkedParts.push_back(&s.faceNode);
        });
    }
    attach("no mannequin", [](JewelryScene &s) { s.d->mMannequin = nullptr; });
    attach("no shape", [](JewelryScene &s) { s.mannequin.Answer(4, [] { return 0u; }); });
    attach("no outfit", [](JewelryScene &s) { s.d->mOutfit = nullptr; });
    attach("no root", [](JewelryScene &s) { s.hasRoot = false; });
    attach("no skeleton", [](JewelryScene &s) { s.hasSkeleton = false; });
}

// ---- Buying ---------------------------------------------------------------------------------------------------------

DIFF_TEST(JewelryPurchase_AcceptCart, 0x70292c)
{
    JewelryStands stands;
    for (const bool shop : {false, true}) {
        for (const bool open : {false, true}) {
            Both<JewelryScene>(ctx, "shop " + N(shop) + " open " + N(open), [&](JewelryScene &s) {
                if (open) s.TakeWindow();
                s.TakeTarget();
                s.TakeCart(s.familyCart);
                if (shop) s.TakeShop();
                s.familyCart.keys = s.shopCart.keys = {Piece(1), Piece(2)};
                s.CallBool("accept", kAcceptCart);
                s.CallBool("cancel", kCancelCart);
            });
        }
    }
}

DIFF_TEST(JewelryPurchase_CancelCart, 0x702905)
{
    JewelryStands stands;
    for (const bool open : {false, true}) {
        Both<JewelryScene>(ctx, "open " + N(open), [&](JewelryScene &s) {
            if (open) s.TakeWindow();
            s.CallBool("cancel", kCancelCart);
        });
    }
}

DIFF_TEST(JewelryPurchase_BuyForFamily, 0x7033b8)
{
    JewelryStands stands;
    const auto buy = [&](const std::string &what, Prepare prepare) {
        Both<JewelryScene>(ctx, what, [&](JewelryScene &s) {
            s.TakeWindow();
            s.TakeTarget();
            s.TakeCart(s.familyCart);
            s.familyCart.keys = {Piece(1), Piece(2), Piece(3)};
            prepare(s);
            s.CallVoid("buy", kBuyForFamily);
        });
    };
    buy("three", [](JewelryScene &) {});
    buy("nothing", [](JewelryScene &s) { s.familyCart.keys.clear(); });
    buy("no window", [](JewelryScene &s) { s.d->mWindow = nullptr; });
    buy("no target", [](JewelryScene &s) { s.d->mTarget = nullptr; });
    buy("not a person", [](JewelryScene &s) { s.target.faces.clear(); });
    buy("no family", [](JewelryScene &s) { s.hasFamily = false; });
    buy("no families", [](JewelryScene &s) { s.hasFamilies = false; });
    buy("no simulator", [](JewelryScene &s) { s.hasSimulator = false; });
    buy("no globals", [](JewelryScene &s) { s.cells.Set(kCellGlobals, 0u); });
}

DIFF_TEST(JewelryPurchase_BuyForShop, 0x703375)
{
    JewelryStands stands;
    for (int missing = 0; missing < 4; ++missing) {
        Both<JewelryScene>(ctx, "without " + N(missing), [&](JewelryScene &s) {
            if (missing != 1) s.TakeTarget();
            s.TakeShop();
            if (missing == 2) s.d->mForShop = false;
            if (missing == 3) s.d->mCart = nullptr;
            s.shopCart.keys = {Piece(1), Piece(2), Piece(3)};
            s.shopCart.before = 1;
            s.CallVoid("buy", kBuyForShop);
        });
    }
}

DIFF_TEST(JewelryPurchase_LoadShopCart, 0x702701)
{
    JewelryStands stands;
    for (int missing = 0; missing < 5; ++missing) {
        Both<JewelryScene>(ctx, "without " + N(missing), [&](JewelryScene &s) {
            s.TakeAll();
            s.TakeShop();
            s.shopCart.keys = {Piece(1)};
            if (missing == 1) s.d->mForShop = false;
            if (missing == 2) s.d->mCart = nullptr;
            if (missing == 3) s.shopCart.faces.clear();
            if (missing == 4) s.d->mCartGrid = nullptr;
            s.CallVoid("load", kLoadShopCart);
        });
    }
}

} // namespace jewelry_test
