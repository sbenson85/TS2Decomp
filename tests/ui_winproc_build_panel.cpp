// Differential tests for the build mode's panel (docs/subsystems/ui-game/inventory-and-catalogs.md, "The build panel"):
//   - cTSWinProcBuildPanel (0xb0 bytes, vtable 0xde4d5c, +8 0xde4dc4, +0x14 0xde4e08, +0x18 0xde4e18)
//
// The world is the catalogue's (tests/ui_winproc_catalog_fx.h) with the panel's own windows: every button and window has its
// place in a tree and keeps its size and flags. The two grids in the panel are fakes that take the place of the real ones
// when the panel makes them. "steps" attaches a panel in a random world and sends it random commands, messages and calls
// of its members; the rest are single cases. The logs hold the calls with an effect, not how often or in which order a
// getter is asked.
//
// Narrowings:
//   - 0x632f64: what is written to the out parameters is compared only when the answer is true: 0x632aa5 drops them otherwise.
//   - 0x634fc3: the backdrop's parts are there for both views or for neither: 0x635247 reads the start of the one for the
//     middle of the other, and 0x635156 hides the business view's middle, both without a look.
//   - 0x6357af: never with the kind -1, which no button and no category has (0x635589 checks before it calls).
//   - 0x6357af, 0x633b0d: there is a catalogue: 0x63580a asks it for the half walls without a look.
//   - 0x634291: an object product always has a selector: 0x6344b0 asks it for the guid without a look. Only the search in
//     0x6357af (0x636700) sees one without.
//   - 0x633b0d, and 0x6334d0 by it: the panel has a window: 0x935278 reads it without a look.
//   - 0x6380a6: the slider is there: 0x6380d8 reads it without a look. A panel without one is only attached and detached.
#include "ui_winproc_catalog_fx.h"
#include "vt_pairs.h"

#include "rz/cRZMessage2Standard.h"
#include "rz/cRZVariant.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cITSProductCatalogObjects.h"
#include "ts/cITSProductPartition.h"
#include "ts/cITSProductPatternTerrain.h"
#include "ts/cTSObject.h"
#include "ui/cGZWinScrollbar2.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cTSWinProcBuildPanel.h"
#include "ui/cTSWinProcCollectionsCatalog.h"
#include "world/WorldCatalog.h"

#include <array>
#include <cctype>
#include <clocale>
#include <initializer_list>
#include <random>

using Build = cTSWinProcBuildPanel;
using Kind = CatalogKind;

namespace invfx {
template <> inline const Facts &FactsFor<Build>()
{
    static const Facts facts{Build::kSize, 0x63243d, 0x6325cb, false, &cTSWinProcBuildPanel_Constructor,
                             {{0, Build::kOriginalVTable, 25},
                              {8, Build::kOriginalFaceVTable, 16},
                              {0x14, Build::kOriginalBuildVTable, 3},
                              {0x18, Build::kOriginalTargetVTable, 4}}};
    return facts;
}
} // namespace invfx

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcBuildPanel+0", Build::kOriginalVTable, &Build::OwnVTable},
    {"cTSWinProcBuildPanel+8", Build::kOriginalFaceVTable, &Build::OwnFaceVTable},
    {"cTSWinProcBuildPanel+20", Build::kOriginalBuildVTable, &Build::OwnBuildVTable},
    {"cTSWinProcBuildPanel+24", Build::kOriginalTargetVTable, &Build::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPanelFace = 8, kTargetFace = 0x18;
constexpr uint32_t kButtonClickedCommand = 0x287259f6, kButtonToggledCommand = 0x287259f7, kGridResized = 0x8c73179e;
constexpr uint32_t kSlider = 0x1008, kAngleText = 0x2002, kAnglePlace = 5;
constexpr uint32_t kAnswerNo = 0x53018149;
constexpr uint32_t kGardenPlot = 0xd216baae;

struct Dice {
    std::mt19937 rng;
    explicit Dice(uint32_t seed) : rng(seed) {}
    uint32_t Below(uint32_t count) { return rng() % count; }
    bool OneIn(uint32_t count) { return Below(count) == 0; }
    bool Coin() { return OneIn(2); }
    template <class T> T Pick(std::initializer_list<T> list) { return list.begin()[Below(static_cast<uint32_t>(list.size()))]; }
    template <class List> auto &Of(List &list) { return list[Below(static_cast<uint32_t>(std::size(list)))]; }
};

// ---- products --------------------------------------------------------------------------------------------------------

const char *const kNames[] = {"brick", "tile", "paint", "stone"};

// A product with the interfaces of any number of kinds, each with the answers of the getters the panel asks.
struct Goods : Product {
    struct Side {
        void **vt;
        const int32_t *bases;
        int32_t offsets[4];
        void *table[44];
        uint32_t answers[44] = {};
    };
    std::map<uint32_t, std::unique_ptr<Side>> sides;
    Side id;

    explicit Goods(const std::string &label, uint32_t guid) : Product(label)
    {
        Prepare(id);
        id.table[2] = reinterpret_cast<void *>(&Answer<2>);
        id.answers[2] = guid;
    }
    static uint32_t __fastcall UnaskedSide(Side *, void *)
    {
        std::fprintf(stderr, "buildpanel: a slot of a product's kind\n");
        std::abort();
    }
    template <int S> static uint32_t __fastcall Answer(Side *side, void *) { return side->answers[S]; }
    static uint32_t __fastcall Piece(Side *side, void *, uint32_t piece) { return side->answers[piece]; }
    void Prepare(Side &side)
    {
        side.vt = side.table;
        side.bases = side.offsets;
        for (void *&slot : side.table) slot = reinterpret_cast<void *>(&UnaskedSide);
        const auto to = [&side](const void *base) { return static_cast<int32_t>(U(base) - U(&side.bases)); };
        side.offsets[0] = -4;
        side.offsets[1] = to(&unknown);
        side.offsets[2] = to(&own);
        side.offsets[3] = to(&id); // the guid's face, or the string id's, which nobody asks
    }
    Side &Be(uint32_t iid)
    {
        auto &side = sides[iid];
        side = std::make_unique<Side>();
        Prepare(*side);
        interfaces[iid] = reinterpret_cast<Face *>(side.get());
        return *side;
    }
    template <int S> static void Tell(Side &side, uint32_t answer)
    {
        side.table[S] = reinterpret_cast<void *>(&Answer<S>);
        side.answers[S] = answer;
    }
    cITSProduct *AsProduct() { return reinterpret_cast<cITSProduct *>(&own); }
};

// ---- the grids in the panel ------------------------------------------------------------------------------------------

struct BuildParts;
BuildParts *gParts = nullptr;

// Between the two faces of a grid. The virtual keeps the compiler from moving the second face in front of it.
struct GridFields {
    virtual void Unasked() { std::abort(); }
    char bytes[0x154];
};

class FakeCatalog final : public cRZWinProc4, public GridFields, public cITSWinProcCatalog {
public:
    bool QueryInterface(uint32_t riid, void **ppv) override { return cRZWinProc4::QueryInterface(riid, ppv); }
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *) override
    {
        return Log("catalog attached to " + NameOf(U(window))), true;
    }
    void ShowKind(CatalogKind kind) override;
    void ShowFunctionSort(uint32_t, uint32_t) override { std::abort(); }
    void ShowBuildSort(uint32_t, uint32_t) override { std::abort(); }
    void ShowRoomSort(uint32_t, uint32_t) override { std::abort(); }
    void ShowCommunitySort(uint32_t, uint32_t) override { std::abort(); }
    void ShowCollection(cIGZUnknown *collection) override { Log("catalog.ShowCollection(" + NameOf(U(collection)) + ")"); }
    bool HasFunctionSort(uint32_t, uint32_t) override { std::abort(); }
    bool HasRoomSort(uint32_t, uint32_t) override { std::abort(); }
    bool HasCommunitySort(uint32_t, uint32_t) override { std::abort(); }
    bool HasBuildSort(uint32_t sort, uint32_t subsort) override;
    bool HasKind(CatalogKind kind) override;
    void Show() override;
    void Hide() override;
    bool IsVisible() override;
    ifaces::cIGZWin *GetWindow() override;
    cITSProduct *GetProductAt(uint32_t index) override;
    uint32_t GetProductCount() override;
    void Clear() override { std::abort(); }
    void SelectProduct(cITSProduct *product) override { Log("catalog.SelectProduct(" + NameOfProduct(product) + ")"); }
    void SetIsForCommunityLot(bool is) override { Log("catalog.SetIsForCommunityLot(" + N(is) + ")"); }
    void SetExpandable(bool expandable) override { Log("catalog.SetExpandable(" + N(expandable) + ")"); }
};
static_assert(sizeof(FakeCatalog) <= cTSWinProcCatalog::kSize);

class FakeCollections final : public cRZWinProc4, public GridFields, public cITSWinProcCollectionsCatalog {
public:
    bool QueryInterface(uint32_t riid, void **ppv) override { return cRZWinProc4::QueryInterface(riid, ppv); }
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *) override
    {
        return Log("collections attached to " + NameOf(U(window))), true;
    }
    ifaces::cIGZWin *GetWindow() override;
    void Refresh() override { Log("collections.Refresh"); }
    void SetGridSize(uint32_t, uint32_t) override { std::abort(); }
    void SetTypeMask(uint32_t types) override { Log("collections.SetTypeMask(" + X(types) + ")"); }
    void SetItem(const CollectionItemId *) override { std::abort(); }
    void SetShowsHidden(bool) override { std::abort(); }
    void SelectFirstWithoutItem(bool) override { std::abort(); }
    void Deselect(bool) override { std::abort(); }
    void SetResizable(bool) override { std::abort(); }
    void SetThumbnailMargins(int32_t, int32_t) override { std::abort(); }
    void SetThumbnailScript(uint32_t) override { std::abort(); }
    uint32_t GetSelectedTypeMask() override { std::abort(); }
    uint32_t GetTypeMask() override { std::abort(); }
    nTSCASCore::cITSBinInfo *GetSelectedBin() override { return GetSelectedCollection(); }
    nTSCASCore::cITSBinInfo *GetSelectedCollection() override;
    uint32_t GetCollectionCount() override { std::abort(); }
};
static_assert(sizeof(FakeCollections) <= cTSWinProcCollectionsCatalog::kSize);

template <class Fake> void *__fastcall StandNewGrid(void *memory, void *)
{
    auto *const grid = ::new (memory) Fake;
    using Face = std::conditional_t<std::is_same_v<Fake, FakeCatalog>, cITSWinProcCatalog, cITSWinProcCollectionsCatalog>;
    if (U(static_cast<Face *>(grid)) - U(memory) != kCatalogFace) std::abort(); // where the panel looks for it
    return grid;
}

// ---- stand-ins -------------------------------------------------------------------------------------------------------

struct Offers {
    bool canAfford = true, isForCommunity = true, isForHomes = true;
};
Offers gOffers;
bool __cdecl StandCanAfford(cITSProduct *product, bool usesBusinessPrice)
{
    Log("can afford " + NameOfProduct(product) + "? " + N(usesBusinessPrice));
    return gOffers.canAfford;
}
bool __cdecl StandForCommunity(cITSProduct *product)
{
    return Log("for community lots: " + NameOfProduct(product)), gOffers.isForCommunity;
}
bool __cdecl StandForHomes(cITSProduct *product) { return Log("for homes: " + NameOfProduct(product)), gOffers.isForHomes; }
// Of the partitions with the ids 1 to 4 the first is a half wall, and the second divides rooms.
uint32_t __cdecl StandIsHalfWall(const uint32_t *id) { return Low8(*id == 1); }
uint32_t __cdecl StandDividesRooms(const uint32_t *id) { return Low8(*id == 2); }

bool gMakesMessages = true;

cIGZCOM *__cdecl StandMessageCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        if (a[0] != cGZMessageServer2::kStandardMessageClsid) return CallSlot<uint32_t>(StandCOM(), 3, a[0], a[1], a[2]);
        if (a[1] != cIGZMessage2Standard::kIid) std::abort();
        if (!gMakesMessages) return Low8(false);
        auto *const message = new cRZMessage2Standard;
        message->AddRef();
        Put(a[2], static_cast<cIGZMessage2Standard *>(message));
        return Low8(true);
    });
    return com.As<cIGZCOM>();
}

struct BuildStands : CatalogStands {
    shape::StandIn messageCOM{0x1ae18d, &GZCOM, &StandMessageCOM};
    shape::StandIn catalog{0x74f829, const_cast<uint8_t *>(&cTSWinProcCatalog_Constructor), &StandNewGrid<FakeCatalog>};
    shape::StandIn collections{0x776d7e, const_cast<uint8_t *>(&cTSWinProcCollectionsCatalog_Constructor),
                               &StandNewGrid<FakeCollections>};
    shape::StandIn afford{0x54c470, &CanAfford, &StandCanAfford};
    shape::StandIn community{0x54b0f0, &IsForCommunityLots, &StandForCommunity};
    shape::StandIn homes{0x54b1a0, &IsForHomes, &StandForHomes};
    shape::StandIn halfWall{0x7ef7b0, &worldcatalog::IsKind3, &StandIsHalfWall};
    shape::StandIn divides{0x7ef430, &worldcatalog::FenceDividesRoomKind1, &StandDividesRooms};
};

// ---- the panel's windows ---------------------------------------------------------------------------------------------

// Makes a window keep its place, size and visibility.
void Settle(Win &window)
{
    window.On<60, 1>([&window](const uint32_t *a) {
        window.width = static_cast<int32_t>(a[0]);
        return Log(window.name + ".SetWidth(" + N(window.width) + ")"), 0u;
    });
    window.On<67, 2>([&window](const uint32_t *a) {
        window.left += static_cast<int32_t>(a[0]);
        window.top += static_cast<int32_t>(a[1]);
        return Log(window.name + ".MoveBy(" + N(static_cast<int32_t>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + ")"), 0u;
    });
    window.On<84, 1>([&window](const uint32_t *a) {
        const bool shown = (a[0] & 0xff) != 0;
        window.flags = shown ? window.flags | 1 : window.flags & ~1u;
        return Log(window.name + ".SetVisible(" + N(shown) + ")"), 0u;
    });
    window.On<88, 0>([&window](const uint32_t *) { return Low8((window.flags & 2) != 0); });
    window.On<85, 0>([&window](const uint32_t *) {
        window.flags &= ~1u;
        return Log(window.name + ".Hide"), 0u;
    });
}

// Any part of the panel. One control number is a button's and a window's, so all are buttons.
struct Part : Button {
    uint32_t type = 1;
    Part(const std::string &label, uint32_t id) : Button(label, id)
    {
        faces[kIidWinGen] = &window.gen;
        Settle(window);
        Get<11>(type);
        On<13, 1>([this](const uint32_t *a) {
            type = a[0];
            return Log(name + ".SetType(" + N(static_cast<int32_t>(type)) + ")"), Low8(true);
        });
    }
};

struct Slider : Control {
    int32_t value = 0;
    explicit Slider() : Control("slider", kSlider, cIGZWinScrollbar2::kIID)
    {
        Settle(window);
        On<4, 1>([this](const uint32_t *a) { return Log(name + ".SetVertical(" + N(a[0] & 0xff) + ")"), Low8(true); });
        On<6, 2>([this](const uint32_t *a) {
            value = static_cast<int32_t>(a[0]);
            return Note("SetValue", a);
        });
        Get<8>(value);
        On<9, 2>([this](const uint32_t *a) { return Note("SetMinValue", a); });
        On<11, 2>([this](const uint32_t *a) { return Note("SetMaxValue", a); });
        On<13, 2>([this](const uint32_t *a) { return Note("SetVisibleRange", a); });
        On<17, 1>([this](const uint32_t *a) {
            return Log(name + ".SetIncrement(" + N(static_cast<int32_t>(a[0])) + ")"), Low8(true);
        });
        On<21, 1>([this](const uint32_t *a) { return Log(name + ".SetContainerImage(" + NameOf(a[0]) + ")"), Low8(true); });
        On<23, 1>([this](const uint32_t *a) { return Log(name + ".SetThumbImage(" + NameOf(a[0]) + ")"), Low8(true); });
    }
    uint32_t Note(const char *what, const uint32_t *a)
    {
        Log(name + "." + what + "(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1] & 0xff) + ")");
        return Low8(true);
    }
};

struct Edit : Control {
    std::string text;
    cRZString caption;
    Edit() : Control("angle", kAngleText, cIGZWinTextEdit::kIID)
    {
        Settle(window);
        window.width = 31;
        On<5, 0>([this](const uint32_t *) { return U(&window); });
        On<35, 1>([this](const uint32_t *a) { return Log(name + ".SetMaxGlyphs(" + N(a[0]) + ")"), 0u; });
        On<47, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(text));
            return 0u;
        });
        On<48, 0>([this](const uint32_t *) { return U(text.c_str()); });
        On<50, 2>([this](const uint32_t *a) { return Write("SetText", Text(a[0]), a[1]); });
        On<51, 3>([this](const uint32_t *a) {
            Log("length " + N(a[1]));
            return Write("SetTextRaw", reinterpret_cast<const char *>(a[0]), a[2]);
        });
        On<71, 0>([](const uint32_t *) { return Low8(true); }); // asked by 0x632e07, which drops the answer
        On<72, 1>([this](const uint32_t *a) { return Log(name + ".SetInsertIndex(" + N(a[0]) + ")"), Low8(true); });
        On<82, 1>([this](const uint32_t *a) { return Log(name + ".SetFlagBits(" + X(a[0]) + ")"), 0u; });
        window.On<89, 0>([this](const uint32_t *) {
            difftest::NotCounted quiet;
            caption.mString = text;
            return U(static_cast<cIGZString *>(&caption));
        });
    }
    uint32_t Write(const char *what, const char *value, uint32_t notify)
    {
        difftest::NotCounted quiet;
        text = value;
        Log(name + "." + what + "('" + text + "'," + N(notify & 0xff) + ")");
        return Low8(true);
    }
};

// The object the player pointed at, with materials of its own.
struct Pointed : Item {
    std::array<Obj *, 2> materials{};
    uint32_t materialCount = 1;
    Pointed() : Item("pointed", 9, nullptr)
    {
        faces[cTSObject::kIidITSObject] = this;
        wide[291] = reinterpret_cast<void *>(&Entry<291, std::make_index_sequence<0>>::F);
        on[291] = [this](const uint32_t *) { return materialCount; };
        wide[293] = reinterpret_cast<void *>(&Entry<293, std::make_index_sequence<1>>::F);
        on[293] = [this](const uint32_t *a) { return U(materials.at(a[0])); };
    }
};

// The kinds that each category has, and the categories' window and buttons.
struct CategoryFacts {
    int32_t category;
    uint32_t number; // the digit in 0xa?00, 0xb?00 and 0xb?10
    std::vector<uint32_t> kinds;
    std::vector<uint32_t> buttons; // the last digits of 0xb???
};
const std::vector<CategoryFacts> &Categories()
{
    static const std::vector<CategoryFacts> list = {
        {1, 1, {0, 0x34}, {0x20, 0x30}},
        {2, 2, {8}, {}},
        {3, 3, {4, 0x13, 0x14, 0x16, 0x17, 0x33}, {0x20, 0x30, 0x40, 0x50, 0x60, 0x70}},
        {4, 4, {3, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x2b, 0x2c}, {0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa0}},
        {5, 5, {1, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24},
         {0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa0, 0xa1}},
        {6, 6, {0xe, 0x10}, {0x20, 0x30, 0x40}},
        {7, 7, {9, 0xa, 0xb}, {0x20, 0x30, 0x40, 0x50, 0x51, 0x52, 0x53}},
        {8, 8, {0x18, 0x19, 0x1a, 0x1b, 0x3c}, {0x20, 0x30, 0x40, 0x50, 0x60}},
        {9, 9, {6, 0xc, 0xd, 0x30, 0x3e}, {0x20, 0x30, 0x40, 0x50, 0x60}},
        {0xa, 0xa, {2, 0x11, 0x12, 0x15, 0x2e, 0x31, 0x32, 0x36, 0x37},
         {0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa0}},
        {0xb, 0xb, {0x35}, {}},
        {0xd, 0xc, {0x3d}, {}},
    };
    return list;
}

// ---- the world -------------------------------------------------------------------------------------------------------

std::map<std::string, uint64_t> gSeen; // what happened in the original's runs

struct BuildParts : CatalogParts {
    std::map<uint32_t, std::unique_ptr<Part>> parts;
    Part root{"panel", 1}, catalogWin{"catalogWin", Build::kCatalogWindow};
    Slider slider;
    Edit edit;
    Bitmap place{"place", kAnglePlace};
    Obj controlState{"controlState"}, sound{"sound"}, chosen{"chosen"}, materialA{"materialA"}, materialB{"materialB"};
    Obj *controlStateObj = &controlState, *chosenObj = &chosen;
    Pointed pointed;
    std::map<uint32_t, int32_t> remembered;
    std::vector<std::unique_ptr<Goods>> pool;
    std::vector<Goods *> lists[4];
    size_t shownList = 0;
    std::function<void()> whenFilled; // after the catalogue's ShowKind
    std::vector<Selector *> selectors;
    std::set<uint32_t> sortsThere; // sort << 16 | subsort
    std::set<uint32_t> kindsThere;
    bool isCatalogVisible = true, hasCatalogWindow = true, hasCollectionsWindow = true;
    bool canUndo = true, canRedo = true, isTopDown = false, isCeiling = false, isCommunityLot = false, isHotelLot = false;
    int32_t view = 1;

    explicit BuildParts(InventoryWorld &itsWorld) : CatalogParts(itsWorld)
    {
        gParts = this;
        gOffers = {};
        MakeWindows();
        SetUpToolbar();
        for (const Obj *object : {&controlState, &sound, &chosen, &materialA, &materialB, static_cast<Obj *>(&pointed)})
            world.watched.push_back(object);
        states.faces[cITSGameStateController::kIid] = &states;
        states.On<18, 0>([this](const uint32_t *) { return Low8(isCommunityLot); });
        states.On<21, 0>([this](const uint32_t *) { return Low8(isHotelLot); });
        sound.On<11, 5>([](const uint32_t *a) {
            return Log("sound " + X(a[0]) + " " + X(a[1]) + " " + X(a[2]) + " " + X(a[3]) + " " + X(a[4])), Low8(true);
        });
        world.cells.Set(0x10f51b4, &sound);
        world.cells.Set(0x10de540, reinterpret_cast<void *>(0x5a5a01));
        world.messages.On<4, 2>([](const uint32_t *a) {
            auto *const message = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
            const bool isOfMaterials = message->GetType() == cTSWinProcProductDescriptionPopup::kMsgMaterialsShown;
            Log("posted " + X(message->GetType()) + " " +
                (isOfMaterials ? NameOf(message->GetData1()) : X(message->GetData1())) + " " +
                (message->HasData2() ? NameOf(message->GetData2()) : "-") + " " + N(a[1] & 0xff));
            return Low8(true);
        });
        world.Text_(kTextGroup, 0x99, 0xc, "flatten the lot?");
        pointed.materials = {&materialA, &materialB};
    }
    ~BuildParts() { gParts = nullptr; }

    Part &Add(uint32_t id, Part &parent)
    {
        auto made = std::make_unique<Part>(X(id), id);
        Part &part = *made;
        world.AddControl(part);
        parent.window.children.push_back(&part);
        parts[id] = std::move(made);
        return part;
    }
    void MakeWindows()
    {
        world.AddControl(root);
        world.AddControl(catalogWin);
        world.AddControl(slider);
        world.AddControl(edit);
        world.AddControl(place);
        root.window.children.push_back(&catalogWin);
        for (uint32_t id : {0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf, 0xb1, 0xb2,
                            0xb3, 0xb4, 0xb5, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5})
            Add(id, root);
        Add(0x1001, catalogWin);
        Add(0xb7, catalogWin);
        Part &tools = *parts[0xa8];
        Part &menu = Add(0xa000, tools);
        for (const CategoryFacts &category : Categories()) {
            Add(0xa000 | category.number << 8, menu);
            Part &window = Add(0xb000 | category.number << 8, tools);
            Add(0xb010 | category.number << 8, window);
            for (uint32_t button : category.buttons) Add(0xb000 | category.number << 8 | button, window);
        }
        Add(0xb6, *parts[0xb600]);
        for (uint32_t id : {0xc100, 0xc200, 0xc300, 0xc400, 0xc500, 0xc600, 0xc700}) Add(id, *parts[0xac]);
        parts[0xad]->window.children = {&slider, &edit, &place};
        place.window.left = 200;
    }
    void SetUpToolbar()
    {
        Obj &toolbar = world.toolbar;
        toolbar.GetObj<14>(controlStateObj);
        controlState.On<5, 2>([this](const uint32_t *a) {
            Log("remember " + X(a[0]) + " = " + N(static_cast<int32_t>(a[1])));
            return Low8(true);
        });
        controlState.On<8, 2>([this](const uint32_t *a) {
            const auto found = remembered.find(a[0]);
            Log("recall " + X(a[0]));
            if (found == remembered.end()) return Low8(false);
            std::memcpy(reinterpret_cast<void *>(a[1]), &found->second, 4);
            return Low8(true);
        });
        toolbar.On<25, 2>([this](const uint32_t *a) {
            panelMode = static_cast<int32_t>(a[0]);
            return Log("toolbar.SetPanelMode(" + N(panelMode) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        toolbar.Get<28>(view);
        toolbar.On<29, 1>([this](const uint32_t *a) {
            view = static_cast<int32_t>(a[0]);
            return Log("toolbar.SetView(" + N(view) + ")"), 0u;
        });
        toolbar.On<50, 2>([](const uint32_t *a) { return Log("tool " + X(a[0]) + " for " + Argument(a[1])), 0u; });
        toolbar.On<69, 0>([](const uint32_t *) { return Log("toolbar.SwitchDayAndNight"), 0u; });
        toolbar.On<70, 1>([this](const uint32_t *a) {
            isTopDown = (a[0] & 0xff) != 0;
            return Log("toolbar.SetBuildMode(" + N(isTopDown) + ")"), 0u;
        });
        toolbar.Get<71>(isTopDown);
        toolbar.On<72, 1>([this](const uint32_t *a) {
            isCeiling = (a[0] & 0xff) != 0;
            return Log("toolbar.SetCeilingMode(" + N(isCeiling) + ")"), 0u;
        });
        toolbar.Get<73>(isCeiling);
        undo.On<5, 0>([](const uint32_t *) { return Log("undo.Undo"), 0u; });
        undo.On<6, 0>([](const uint32_t *) { return Log("undo.Redo"), 0u; });
        undo.Get<8>(canUndo);
        undo.Get<9>(canRedo);
    }
    static std::string Argument(uint32_t word)
    {
        if (!word) return "nothing";
        auto *const variant = reinterpret_cast<cIGZVariant *>(word);
        switch (variant->GetType()) {
        case cRZVariant::kTypeUint32: {
            uint32_t value = 0;
            variant->GetValUint32(&value);
            return "id " + X(value);
        }
        case cRZVariant::kTypeVoidPtr: {
            void *value = nullptr;
            variant->GetValVoidPtr(&value);
            return std::string("name ") + static_cast<const char *>(value);
        }
        case cRZVariant::kTypeFloat32: {
            float value = 0;
            variant->GetValFloat32(&value);
            uint32_t bits;
            std::memcpy(&bits, &value, 4);
            return "slope " + X(bits);
        }
        default: return "type " + X(variant->GetType());
        }
    }

    // A window with the button that goes with it, gone from the tree.
    void Remove(uint32_t id)
    {
        const std::function<void(Win &)> visit = [&](Win &window) {
            auto &children = window.children;
            children.erase(std::remove_if(children.begin(), children.end(), [id](Obj *child) { return child->win->id == id; }),
                           children.end());
            for (Obj *child : children) visit(*child->win);
        };
        visit(root.window);
    }

    // ---- a random world ----
    void Randomize(Dice &dice)
    {
        difftest::NotCounted quiet;
        for (auto &part : parts) {
            Win &window = part.second->window;
            window.left = static_cast<int32_t>(dice.Below(200));
            window.top = static_cast<int32_t>(dice.Below(50));
            window.width = 1 + static_cast<int32_t>(dice.Below(300));
            window.flags = dice.Below(4);
            part.second->isOn = dice.Coin();
            part.second->type = dice.Pick({1u, 3u});
        }
        // One of the category windows, or of what stands next to them, may be missing.
        if (dice.OneIn(6)) Remove(dice.Pick({0xa8u, 0xa000u, 0xb100u, 0xb300u, 0xb6u, 0xacu, 0xc400u, 0xb200u, 0xba00u}));
        if (dice.OneIn(8)) {
            for (uint32_t id : {0xb4u, 0xb5u, 0xf4u, 0xf5u}) Remove(id);
        } else if (dice.OneIn(8)) {
            for (uint32_t id : {0xb1u, 0xb2u, 0xb3u, 0xf1u, 0xf2u, 0xf3u}) Remove(id);
        }
        MakeSelectors(dice);
        for (uint32_t i = 0; i < 14; ++i) MakeGoods(dice, i);
        for (auto &list : lists) {
            const uint32_t count = dice.Below(8);
            for (uint32_t i = 0; i < count; ++i) list.push_back(dice.Of(pool).get());
        }
        Goods &bare = *pool.emplace_back(std::make_unique<Goods>("bare", 0u)); // an object that has no selector
        world.watched.push_back(&bare.unknown);
        Goods::Tell<1>(bare.Be(cITSProductObject::kIid), 0);
        if (lists[0].size() > 5) lists[0].push_back(&bare);

        if (dice.OneIn(4)) controlStateObj = nullptr;
        Remember(dice);
        ChangeSurroundings(dice);
    }
    void MakeSelectors(Dice &dice)
    {
        for (uint32_t i = 0; i < 8; ++i) {
            const uint32_t guid = i == 7 ? kGardenPlot : 0x100 + i;
            Selector &selector = world.Make<Selector>("kind" + N(static_cast<int32_t>(i)), guid);
            selectors.push_back(&selector);
            selector.definition.On<4, 2>([&selector](const uint32_t *a) {
                const auto found = selector.definition.fields.find(a[0]);
                if (found == selector.definition.fields.end()) return Low8(false);
                std::memcpy(reinterpret_cast<void *>(a[1]), &found->second, 4);
                return Low8(true);
            });
            if (!dice.OneIn(8)) selector.definition.fields[catalog_field::kBuildSort] = dice.Pick({1, 4, 8, 1, 4, 8, 2});
            if (!dice.OneIn(8)) {
                selector.definition.fields[catalog_field::kBuildSubsort] =
                    dice.Pick({1, 2, 4, 8, 0x10, 0x20, 0x40, 0x100, 0x200, 0x400, 0x1000, 0x800});
            }
            if (dice.OneIn(10)) selector.definitionObj = nullptr;
            world.records[guid] = &selector;
        }
        for (Selector *selector : selectors) selector->master = dice.Of(selectors);
        world.byName["mantle"] = dice.Of(selectors);
        world.byName["hearth"] = dice.Of(selectors);
    }
    void MakeGoods(Dice &dice, uint32_t number)
    {
        const uint32_t guid = dice.Pick({0xau, 0xau, 0x51u, 0x52u});
        Goods &goods = *pool.emplace_back(std::make_unique<Goods>("goods" + N(static_cast<int32_t>(number)), guid));
        world.watched.push_back(&goods.unknown);
        const uint32_t often = dice.Pick({1u, 2u, 4u}); // the first are of all kinds at once, the last of one or two
        const auto is = [&dice, often] { return dice.OneIn(often); };
        const auto name = [&dice] { return U(dice.Of(kNames)); };
        const auto id = [&dice] { return 1 + dice.Below(4); };
        if (is()) Goods::Tell<1>(goods.Be(cITSProductObject::kIid), U(dice.Of(selectors)));
        if (is()) Goods::Tell<23>(goods.Be(cITSProductPartition::kIid), id());
        if (is()) {
            Goods::Side &pattern = goods.Be(cITSProductPattern::kIid);
            Goods::Tell<6>(pattern, dice.Below(3));
            Goods::Tell<7>(pattern, name());
        }
        if (is()) {
            Goods::Side &fireplace = goods.Be(cITSProductFireplace::kIid);
            Goods::Tell<6>(fireplace, 0x70 + id());
            Goods::Tell<7>(fireplace, U(dice.Pick<const char *>({"mantle", "hearth", "unknown", nullptr})));
        }
        if (is()) Goods::Tell<4>(goods.Be(cITSProductRoof::kIid), 0x80 + id());
        if (is()) goods.Be(cITSProductDeckFoundation::kIid);
        if (is()) Goods::Tell<4>(goods.Be(nTSCatalogProducts::cITSProductTerrainPaint::kIid), name());
        if (is()) Goods::Tell<6>(goods.Be(cITSProductTerrainSculptBrush::kIid), name());
        if (is()) Goods::Tell<1>(goods.Be(cITSProductUserToolProxy::kIid), 0x90 + id());
        if (is()) Goods::Tell<7>(goods.Be(cITSProductRoofPattern::kIid), 0xa0 + id());
        if (is()) Goods::Tell<13>(goods.Be(cITSProductAwning::kIid), id());
        if (is()) {
            Goods::Side &stairs = goods.Be(cITSProductModularStairs::kIid);
            stairs.table[1] = reinterpret_cast<void *>(&Goods::Piece);
            for (uint32_t piece = 0; piece < kStairPieceCount; ++piece) stairs.answers[piece] = 0x100 + dice.Below(12);
        }
    }
    void Remember(Dice &dice)
    {
        const auto kind = [&dice](size_t category) {
            return static_cast<int32_t>(dice.Of(Categories()[category].kinds));
        };
        const std::pair<uint32_t, int32_t> all[] = {
            {0x8db06c6a, dice.Pick<int32_t>({Build::kToolsPage, Build::kToolsPage, Build::kCollectionsPage})},
            {0x8db06c6b, dice.OneIn(4) ? -1 : dice.Of(Categories()).category},
            {0x8db06c6c, kind(dice.Below(12))},
            {0x8db06c6d, kind(6)},
            {0x8db06c6e, kind(7)},
            {0x8db06c6f, kind(2)},
            {0x8db06c61, kind(4)},
            {0x8db06c62, kind(3)},
            {0x8db06c63, kind(8)},
            {0x8db06c64, kind(9)},
            {0x8db06c65, kind(5)},
            {0x8db06c66, static_cast<int32_t>(dice.Below(3))},
            {0x8db06c67, static_cast<int32_t>(dice.Below(3))},
            {0x8db06c68, static_cast<int32_t>(dice.Below(3))},
            {0x8db06c69, kind(0)},
        };
        for (const auto &each : all)
            if (!dice.OneIn(10)) remembered.insert(each);
    }
    // What can change while the panel is there.
    void ChangeSurroundings(Dice &dice)
    {
        difftest::NotCounted quiet;
        seasonView = dice.Pick({0, 0, 1, 2, 2});
        panelMode = dice.OneIn(5) ? 3 : 4;
        view = static_cast<int32_t>(dice.Below(4));
        flags.clear();
        for (const char *name :
             {"dormSpecificToolsDisabled", "aptSubLotSpecificToolsDisabled", "aptBaseLotSpecificToolsDisabled"})
            if (dice.Coin()) flags[name] = dice.OneIn(3);
        halfWalls.assign(dice.Below(2), nullptr);
        awnings.assign(dice.Below(2), nullptr);
        sortsThere.clear();
        for (uint32_t sort : {0x10008u, 0x10200u, 0x10800u, 0x80100u, 0xb0400u})
            if (!dice.OneIn(3)) sortsThere.insert(sort);
        kindsThere.clear();
        if (dice.Coin()) kindsThere.insert(0x24);
        isCatalogVisible = dice.Coin();
        hasCatalogWindow = !dice.OneIn(8);
        hasCollectionsWindow = !dice.OneIn(8);
        chosenObj = dice.Coin() ? &chosen : nullptr;
        canUndo = dice.Coin(), canRedo = dice.Coin();
        isTopDown = dice.Coin(), isCeiling = dice.Coin();
        isCommunityLot = dice.OneIn(3), isHotelLot = dice.OneIn(3);
        statesObj = dice.OneIn(8) ? nullptr : &states;
        world.definitionsObj = dice.OneIn(10) ? nullptr : &world.definitions;
        world.dialogAnswer = dice.Coin() ? kAnswerNo : kAnswerYes;
        gOffers = {!dice.OneIn(4), dice.Coin(), dice.Coin()};
        slider.value = static_cast<int32_t>(dice.Below(61));
        edit.text = dice.Pick<const char *>({"45", " 80 ", "5", "a1bb2", "", "99", "15", "75", "x", "\t16"});
        root.window.flags = dice.OneIn(5) ? 0 : 1;
        pointed.materialCount = dice.Below(3);
        pointed.materials = {dice.Coin() ? &materialA : nullptr, dice.Coin() ? &materialB : nullptr};
    }
    std::vector<Goods *> &Shown() { return lists[shownList]; }
};

void FakeCatalog::ShowKind(CatalogKind kind)
{
    gParts->shownList = static_cast<uint32_t>(kind) % 4;
    Log("catalog.ShowKind(" + X(static_cast<uint32_t>(kind)) + ")");
    if (gParts->whenFilled) gParts->whenFilled();
}
bool FakeCatalog::HasBuildSort(uint32_t sort, uint32_t subsort) { return gParts->sortsThere.count(sort << 16 | subsort) != 0; }
bool FakeCatalog::HasKind(CatalogKind kind) { return gParts->kindsThere.count(static_cast<uint32_t>(kind)) != 0; }
void FakeCatalog::Show()
{
    gParts->isCatalogVisible = true;
    Log("catalog.Show");
}
void FakeCatalog::Hide()
{
    gParts->isCatalogVisible = false;
    Log("catalog.Hide");
}
bool FakeCatalog::IsVisible() { return gParts->isCatalogVisible; }
ifaces::cIGZWin *FakeCatalog::GetWindow()
{
    return gParts->hasCatalogWindow ? gParts->catalogWin.window.As<ifaces::cIGZWin>() : nullptr;
}
cITSProduct *FakeCatalog::GetProductAt(uint32_t index)
{
    return index < gParts->Shown().size() ? gParts->Shown()[index]->AsProduct() : nullptr;
}
uint32_t FakeCatalog::GetProductCount() { return static_cast<uint32_t>(gParts->Shown().size()); }
ifaces::cIGZWin *FakeCollections::GetWindow()
{
    return gParts->hasCollectionsWindow ? gParts->parts[0xa9]->window.As<ifaces::cIGZWin>() : nullptr;
}
nTSCASCore::cITSBinInfo *FakeCollections::GetSelectedCollection()
{
    return reinterpret_cast<nTSCASCore::cITSBinInfo *>(gParts->chosenObj);
}

using TestedPanel = Tested<Build>;
using Scenario = std::function<void(TestedPanel &, BuildParts &)>;

void ComparePanels(difftest::Context &ctx, const std::string &what, const std::string &expected,
                   const std::function<void(BuildParts &)> &tweak, const Scenario &scenario)
{
    std::unique_ptr<BuildParts> parts;
    const Tweak build = [&](InventoryWorld &world) {
        parts.reset();
        parts = std::make_unique<BuildParts>(world);
        tweak(*parts);
    };
    CompareRoutes<Build>(ctx, what, expected, build, [&](TestedPanel &panel, InventoryWorld &) {
        parts->subject = reinterpret_cast<uint8_t *>(panel.get());
        scenario(panel, *parts);
    });
}

std::string State(const Build &panel)
{
    std::string line = "page " + X(panel.mPage) + ", category " + N(panel.mCategory) + ", kinds";
    for (Kind kind : {panel.mKind, panel.mWallKind, panel.mTerrainKind, panel.mGardenKind, panel.mDoorKind,
                      panel.mWallCoveringKind, panel.mFloorKind, panel.mRoofKind, panel.mMiscellaneousKind, panel.mStairsKind,
                      panel.mUnidentifiedA4})
        line += " " + X(static_cast<uint32_t>(kind));
    return line + ", brushes " + N(panel.mTerrainBrushSize) + N(panel.mTerrainPaintSize) + N(panel.mWaterBrushSize) +
           ", community " + N(panel.mIsForCommunityLot) + ", view " + N(panel.mViewBeforeRoof);
}
std::string Held(const Build &panel)
{
    return Names({panel.mMiddle.Get(), panel.mEnd.Get(), panel.mToolsStart.Get(), panel.mPlainStart.Get(),
                  panel.mCollectionsStart.Get(), panel.mUndoButton.Get(), panel.mRedoButton.Get(), panel.mBusinessEnd.Get(),
                  panel.mBusinessMiddle.Get(), panel.mBusinessToolsStart.Get(), panel.mBusinessPlainStart.Get(),
                  panel.mBusinessCollectionsStart.Get(), panel.mAngleSlider.Get(), panel.mAngleEdit.Get(),
                  panel.mUndoManager}) +
           ", grids " + N(static_cast<bool>(panel.mCatalog)) + N(static_cast<bool>(panel.mCollections));
}
// 0x636da8, with the roof angle's controls that it makes (0x636ac0).
bool Attach(TestedPanel &panel, BuildParts &parts)
{
    const bool attached = panel.Call<bool>(6, &parts.root.window, static_cast<void *>(nullptr));
    Log("attached " + N(attached) + ", " + State(*panel.get()) + ", " + Held(*panel.get()));
    return attached;
}
// 0x637f4a.
void Detach(TestedPanel &panel, BuildParts &parts)
{
    Log("detached " + N(panel.Call<bool>(7, &parts.root.window, static_cast<void *>(nullptr))) + ", " + Held(*panel.get()));
}
// 0x637ee7, and what it leads to: a button (0x63726f), a toggle (0x637e4b), a product (0x637ed0), a collection (0x636d61), or
// the layout (0x6335ae).
void Command(TestedPanel &panel, uint32_t command, uint32_t param2, int32_t param3 = 0)
{
    Log("-- command " + X(command) + " " + (command == cTSWinProcCatalog::kCommandProductSelected
                                                ? NameOfProduct(reinterpret_cast<void *>(param2))
                                                : X(param2)) + " " + N(param3));
    WindowMessage message = Message(WindowMessage::kCommand, command, param2);
    message.param3 = param3;
    Log("answer " + N(panel.Call<bool>(13, static_cast<void *>(nullptr), &message)));
}
// A message whose second pointer isn't its second number, as only another class of message could have it: which of the two is
// asked for shows.
struct SplitMessage : cRZMessage2Standard {
    void *second = nullptr;
    void *GetVoid2() override { return second; }
};

// 0x6327e5.
void Tell(TestedPanel &panel, uint32_t type, uint32_t data1 = 0, uint32_t data2 = 0, Obj *object = nullptr,
          const uint32_t *second = nullptr)
{
    Log("-- message " + X(type) + " " + X(data1) + (object ? " with an object" : ""));
    SplitMessage message;
    message.second = reinterpret_cast<void *>(second ? *second : data2);
    message.AddRef();
    message.SetType(type);
    message.SetData1(data1);
    message.SetData2(data2);
    if (object) message.SetIGZUnknown(object->As<cIGZUnknown>());
    void *const face = static_cast<cIGZMessage2 *>(&message);
    Log("answer " + N(panel.CallFace<bool>(kTargetFace, 3, face)));
    message.SetIGZUnknown(nullptr);
}

Build::ProductKey KeyOf(uint32_t word) { return {reinterpret_cast<void *>(word)}; }

// ---- random steps ----------------------------------------------------------------------------------------------------

constexpr uint32_t kTools[] = {Build::kObjectTool,        Build::kWallTool,        Build::kWallpaperTool,
                               Build::kFloorPatternTool,  Build::kFireplaceTool,   Build::kGardenPlotTool,
                               Build::kModularStairsTool, Build::kElevatorTool,    Build::kAwningTool,
                               Build::kObjectTool,        Build::kObjectTool,      Build::kRoofTool};
constexpr uint32_t kKeyMessages[] = {0x98,       0x2cede590, 0x0cede592, 0x91a3ecc5, 0xccede8da,
                                     0x109a8d0e, 0x2cee011e, 0x2cee0269, 0x2cee0270, 0x1234};

// What a user tool places, by a key of the kind that it uses.
uint32_t KeyFor(uint32_t tool, Dice &dice)
{
    if (tool == Build::kWallpaperTool || tool == Build::kFloorPatternTool) return U(dice.Of(kNames));
    return dice.Below(5);
}
bool IsPlacedByGuid(uint32_t tool)
{
    return tool != Build::kWallTool && tool != Build::kWallpaperTool && tool != Build::kFloorPatternTool &&
           tool != Build::kAwningTool;
}
uint32_t SomeGuid(Dice &dice) { return dice.OneIn(5) ? 0 : dice.OneIn(5) ? kGardenPlot : 0x100 + dice.Below(10); }

void StepByMember(TestedPanel &panel, BuildParts &parts, Dice &dice)
{
    const CategoryFacts &category = dice.Of(Categories());
    const auto kind = static_cast<Kind>(dice.Of(category.kinds));
    switch (dice.Below(10)) {
    case 0: {
        const int32_t page = dice.Pick<int32_t>({Build::kToolsPage, Build::kCollectionsPage});
        const bool select = dice.Coin(), menu = dice.Coin();
        Log("-- ShowPage(" + X(page) + "," + N(select) + "," + N(menu) + ")");
        panel.Member(0x633b0d, &Build::ShowPage, page, select, menu);
        break;
    }
    case 1: {
        const bool isPattern = category.category == 4 || category.category == 5;
        const uint32_t key = dice.Coin() ? 0 : isPattern ? U(dice.Of(kNames)) : 1 + dice.Below(4);
        const uint32_t guid = dice.Coin() ? 0 : SomeGuid(dice);
        const Kind asked = dice.OneIn(4) ? Build::kNoKind : kind;
        Log("-- ShowCategory(" + N(category.category) + "," + X(static_cast<uint32_t>(asked)) + ")");
        panel.Member(0x634fc3, &Build::ShowCategory, category.category, asked, KeyOf(key), guid);
        break;
    }
    case 2: Log("-- ShowCollections"), panel.Member(0x634db7, &Build::ShowCollections); break;
    case 3: {
        const auto asked = static_cast<Kind>(
            dice.Pick({2u, 7u, 0xfu, 0x2du, 0x2fu, 0x36u, 0x38u, 0x39u, 0x3au, 0x3eu, 0x30u, 0xffffffffu}));
        Log("-- SelectTool(" + X(static_cast<uint32_t>(asked)) + ")");
        panel.Member(0x634c1f, &Build::SelectTool, asked);
        break;
    }
    case 4: {
        cITSProduct *const product = parts.pool[dice.Below(14)]->AsProduct();
        Log("-- SelectApartmentTool(" + NameOfProduct(product) + ")");
        panel.Member(0x6337e5, &Build::SelectApartmentTool, product);
        break;
    }
    case 5: {
        const auto size = static_cast<int32_t>(dice.Below(3));
        Log("-- SetBrushSize(" + N(size) + ")");
        panel.Member(0x6339bc, &Build::SetBrushSize, size);
        break;
    }
    case 6: {
        const uint32_t tool = dice.Of(kTools);
        uint32_t guid = SomeGuid(dice);
        Build::ProductKey key = KeyOf(KeyFor(tool, dice));
        int32_t foundCategory = 0;
        Kind foundKind{};
        const bool found = panel.Member(0x632f64, &Build::FindProductKind, tool, &guid, &key, &foundCategory, &foundKind);
        Log("-- FindProductKind(" + X(tool) + "): " + N(found) +
            (found ? " " + X(guid) + " " + N(key.mId != 0) + " " + N(foundCategory) + " " + X(static_cast<uint32_t>(foundKind)) : ""));
        break;
    }
    case 7: Log("-- EnterRoofView"), panel.Member(0x633448, &Build::EnterRoofView); break;
    case 8: Log("-- LeaveRoofView"), panel.Member(0x63341c, &Build::LeaveRoofView); break;
    default: Log("-- UpdateLayout"), panel.Member(0x6335ae, &Build::UpdateLayout); break;
    }
}

// 0x632cc3.
void StepInWindow(TestedPanel &panel, BuildParts &parts, Dice &dice)
{
    const uint32_t id = dice.Pick<uint32_t>({cGZWinScrollbar2::kNotifyValue, cGZWinScrollbar2::kNotifyRelease,
                                             cGZWinTextEdit::kNotifyTextChanged, cGZWinTextEdit::kNotifyKey,
                                             cGZWinTextEdit::kNotifyKey, WindowMessage::kCommand, 0x7777u});
    WindowMessage message = Message(id, kButtonToggledCommand, dice.Pick({0xdu, 0xdu, 0xdu, 0x20u, 0xa3u}));
    message.param3 = static_cast<int32_t>(dice.Below(61));
    Log("-- window message " + X(id) + " " + X(message.param2) + " " + N(message.param3) + ", text '" + parts.edit.text + "'");
    Log("answer " + N(panel.Call<bool>(3, static_cast<void *>(nullptr), &message)) + ", text '" + parts.edit.text + "'");
}

void StepByCommand(TestedPanel &panel, BuildParts &parts, Dice &dice)
{
    if (dice.OneIn(5)) {
        switch (dice.Below(4)) {
        case 0: return Command(panel, cTSWinProcCollectionsCatalog::kSelectionChanged, 0);
        case 1: return Command(panel, kGridResized, 0);
        case 2: return Command(panel, 0x55, 0xa5);
        default:
            return Command(panel, kButtonToggledCommand, dice.Pick({0xa3u, 0xafu, 0xa5u}), dice.Coin() ? 1 : 0);
        }
    }
    if (dice.OneIn(4)) {
        Goods *const goods = dice.OneIn(10) ? nullptr : parts.pool[dice.Below(14)].get();
        return Command(panel, cTSWinProcCatalog::kCommandProductSelected, goods ? U(goods->AsProduct()) : 0);
    }
    auto part = parts.parts.begin();
    std::advance(part, dice.Below(static_cast<uint32_t>(parts.parts.size())));
    Command(panel, kButtonClickedCommand, dice.OneIn(20) ? 0x4321 : part->first);
}

void Step(TestedPanel &panel, BuildParts &parts, Dice &dice)
{
    if (dice.OneIn(3)) parts.ChangeSurroundings(dice);
    switch (dice.Below(8)) {
    case 0:
        Tell(panel, dice.Of(kKeyMessages));
        break;
    case 1: {
        const uint32_t tool = dice.Of(kTools);
        Tell(panel, 0xac4dffc4, tool, IsPlacedByGuid(tool) ? SomeGuid(dice) : KeyFor(tool, dice),
             dice.Coin() ? nullptr : dice.OneIn(4) ? &parts.materialA : &parts.pointed);
        break;
    }
    case 2:
        Log("-- slot 3 of the panel's face"); // 0x63276b
        panel.CallFace<void>(kPanelFace, 3);
        break;
    case 3:
        Log("-- slot 4 of the panel's face"); // 0x6334d0
        panel.CallFace<void>(kPanelFace, 4);
        break;
    case 4: StepInWindow(panel, parts, dice); break;
    case 5: StepByMember(panel, parts, dice); break;
    default: StepByCommand(panel, parts, dice); break;
    }
    Log(State(*panel.get()));
}

void CountWhatHappened()
{
    difftest::NotCounted quiet;
    for (const std::string &line : gLog) {
        const size_t end = line.find_first_of("(,'");
        std::string key = line.substr(0, end);
        if (line.rfind("tool ", 0) == 0) key = line.substr(0, line.find(' ', 5));
        ++gSeen[key];
    }
}

DIFF_TEST(cTSWinProcBuildPanel_Steps, 0x63726f)
{
    BuildStands stands;
    gSeen.clear();
    for (uint32_t seed : fuzz::Seeds(700)) {
        const auto tweak = [seed](BuildParts &parts) {
            Dice dice(seed);
            parts.Randomize(dice);
        };
        ComparePanels(ctx, "steps, seed " + N(static_cast<int32_t>(seed)), "attached 1", tweak,
                      [seed](TestedPanel &panel, BuildParts &parts) {
                          Dice dice(seed ^ 0x9e3779b9u);
                          Attach(panel, parts);
                          if (dice.OneIn(12)) panel->mCollections = nullptr;
                          for (int i = 0; i < 8; ++i) Step(panel, parts, dice);
                          Detach(panel, parts);
                          if (panel.route == Route::kOriginal) CountWhatHappened();
                      });
    }
    // Every tool was picked, and what the steps are for was reached.
    for (uint32_t tool :
         {Build::kObjectTool, Build::kWallTool, Build::kWallpaperTool, Build::kFloorPatternTool, Build::kFireplaceTool,
          Build::kGardenPlotTool, Build::kModularStairsTool, Build::kStairsRailingTool, Build::kElevatorTool,
          Build::kAwningTool, Build::kDeckFoundationTool, Build::kCurvedPoolTool, Build::kRoofTool, Build::kAutoRoofTool,
          Build::kRoofPatternTool, Build::kRoofAngleTool, Build::kTerrainSculptTool, Build::kTerrainPaintTool,
          Build::kWaterTool, Build::kFlattenLotTool, Build::kEyedropperTool, Build::kSledgehammerTool,
          Build::kObjectDesignTool, Build::kObjectForSaleTool})
        fuzz::RequireOccurred(ctx, ("tool " + X(tool)).c_str(), gSeen["tool " + X(tool)]);
    for (const char *what : {"catalog.SelectProduct", "catalog.ShowCollection", "undo.Undo", "undo.Redo", "sound 0x1 0x5a5a01 0x0 0x0 0x0",
                             "toolbar.SetView", "toolbar.SetPanelMode", "toolbar.ShowDialog", "collections.Refresh",
                             "0xb4.win.MoveBy", "angle.SetInsertIndex"})
        fuzz::RequireOccurred(ctx, what, gSeen[what]);
}

// ---- single cases ----------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcBuildPanel_Life, 0x63243d)
{
    BuildStands stands;
    FactsFor<Build>(); // made now, so that its list isn't counted
    const auto fill = [](Build &panel, World &world) {
        Fill(world, panel.mMiddle, "middle");
        Fill(world, panel.mEnd, "end");
        Fill(world, panel.mToolsStart, "toolsStart");
        Fill(world, panel.mPlainStart, "plainStart");
        Fill(world, panel.mCollectionsStart, "collectionsStart");
        Fill(world, panel.mCatalog, "catalog");
        Fill(world, panel.mCollections, "collections");
        Fill(world, panel.mUndoButton, "undoButton");
        Fill(world, panel.mRedoButton, "redoButton");
        Fill(world, panel.mBusinessEnd, "businessEnd");
        Fill(world, panel.mBusinessMiddle, "businessMiddle");
        Fill(world, panel.mBusinessToolsStart, "businessToolsStart");
        Fill(world, panel.mBusinessPlainStart, "businessPlainStart");
        Fill(world, panel.mBusinessCollectionsStart, "businessCollectionsStart");
        Fill(world, panel.mAngleSlider, "slider");
        Fill(world, panel.mAngleEdit, "edit");
    };
    // The kind (+0x70) and the undo manager (+0x1c) are left unset by 0x63243d and set before anything reads them.
    const auto state = [](const Build &panel) {
        Log("page " + X(panel.mPage) + ", category " + N(panel.mCategory) + ", kinds");
        for (Kind kind : {panel.mWallKind, panel.mTerrainKind, panel.mGardenKind, panel.mDoorKind, panel.mWallCoveringKind,
                          panel.mFloorKind, panel.mRoofKind, panel.mMiscellaneousKind, panel.mStairsKind, panel.mUnidentifiedA4})
            Log(X(static_cast<uint32_t>(kind)));
        Log(N(panel.mTerrainBrushSize) + N(panel.mTerrainPaintSize) + N(panel.mWaterBrushSize) + N(panel.mIsForCommunityLot) +
            N(panel.mViewBeforeRoof) + ", references " + N(static_cast<int32_t>(panel.mRefCount)));
        for (uint32_t id : panel.mMessageIds) Log("listens to " + X(id));
    };
    CheckLifetime<Build>(ctx, "panel", fill, state);
    CheckDeleting<Build>(ctx, "panel", fill); // 0x632741
    // 0x63346c.
    CheckInterfaces<Build>(ctx, "panel", {cITSWinProcBuildPanel::kIID, cITSWinProcUCPSubPanel::kIID, 0x452294aa});
}

DIFF_TEST(cTSWinProcBuildPanel_Create, 0x6333a1)
{
    BuildStands stands;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        InventoryWorld world(ctx);
        using CreateFn = cITSWinProcBuildPanel *(__cdecl *)();
        cITSWinProcBuildPanel *const made =
            route == Route::kOriginal ? ctx.Original<CreateFn>(0x6333a1)() : cTSWinProcBuildPanel::Create();
        ++ctx.cases;
        auto *const panel = reinterpret_cast<Build *>(reinterpret_cast<uint8_t *>(made) - 0x14);
        const uint32_t *const words = reinterpret_cast<const uint32_t *>(panel);
        const uint32_t table = route == Route::kOriginal ? U(ctx.image.At<void>(Build::kOriginalVTable)) : U(Build::OwnVTable());
        if (words[0] != table || panel->mRefCount != 0 || panel->mPage != Build::kToolsPage)
            ctx.Fail("Create (%s): not a new panel's third face", RouteName(route));
        CallSlot<uint32_t>(made, 1);
        ++ctx.cases;
        if (CallSlot<uint32_t>(made, 2) != 0) ctx.Fail("Create (%s): still referenced", RouteName(route));
    }
}

DIFF_TEST(cTSWinProcBuildPanel_Attach, 0x636da8)
{
    BuildStands stands;
    struct Case {
        const char *name;
        std::function<void(BuildParts &)> tweak;
        const char *expected = "attached 1";
    };
    const Case cases[] = {
        {"everything there", [](BuildParts &) {}, "slider.SetContainerImage(image0xe9261550)"},
        {"no window of the roof angle", [](BuildParts &parts) { parts.Remove(0xad); }},
        {"no slider", [](BuildParts &parts) { parts.Remove(kSlider); }},
        {"no text", [](BuildParts &parts) { parts.Remove(kAngleText); }},
        {"no place for the text", [](BuildParts &parts) { parts.Remove(kAnglePlace); }},
        {"no undo buttons", [](BuildParts &parts) { parts.Remove(0xa1), parts.Remove(0xa2); }},
        {"no picture of the track", [](BuildParts &parts) { parts.world.missingImages = {0xe9261550}; }},
        {"no picture of the thumb", [](BuildParts &parts) { parts.world.missingImages = {0xe9261555}; }},
        {"no windows for the grids", [](BuildParts &parts) { parts.Remove(0xa9), parts.Remove(Build::kCatalogWindow); }},
        {"nothing remembered", [](BuildParts &parts) { parts.controlStateObj = nullptr; }},
    };
    for (const Case &each : cases) {
        ComparePanels(ctx, each.name, each.expected, each.tweak, [](TestedPanel &panel, BuildParts &parts) {
            Attach(panel, parts);
            Detach(panel, parts);
        });
    }
    ComparePanels(ctx, "no window", "attached 0", [](BuildParts &) {}, [](TestedPanel &panel, BuildParts &) {
        Log("attached " + N(panel.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
    });
}

DIFF_TEST(cTSWinProcBuildPanel_Undo, 0x63354a)
{
    BuildStands stands;
    for (int which = 0; which < 4; ++which) {
        ComparePanels(ctx, "undo buttons " + N(which), "attached 1", [which](BuildParts &parts) {
            parts.canUndo = (which & 1) != 0, parts.canRedo = (which & 2) != 0;
        }, [](TestedPanel &panel, BuildParts &parts) {
            Attach(panel, parts);
            panel.Member(0x63354a, &Build::UpdateUndoButtons);
            Command(panel, kButtonClickedCommand, 0xa1);
            Command(panel, kButtonClickedCommand, 0xa2);
            panel->mUndoButton = nullptr;
            panel->mRedoButton = nullptr;
            panel.Member(0x63354a, &Build::UpdateUndoButtons);
            panel->mUndoManager = nullptr;
            panel.Member(0x63354a, &Build::UpdateUndoButtons);
            Command(panel, kButtonClickedCommand, 0xa1);
            Command(panel, kButtonClickedCommand, 0xa2);
            Detach(panel, parts);
        });
    }
}

// Before it is attached and after, a panel without its grids; and messages that aren't messages.
DIFF_TEST(cTSWinProcBuildPanel_Bare, 0x6327e5)
{
    BuildStands stands;
    ComparePanels(ctx, "bare", "answer 0", [](BuildParts &) {}, [](TestedPanel &panel, BuildParts &parts) {
        Log("answer " + N(panel.CallFace<bool>(kTargetFace, 3, static_cast<void *>(nullptr))));
        Log("answer " + N(panel.CallFace<bool>(kTargetFace, 3, static_cast<void *>(&parts.materialA))));
        Tell(panel, 0x1234); // answered without a look at the window, which isn't there yet
        panel.CallFace<void>(kPanelFace, 3);
        panel.Member(0x6335ae, &Build::UpdateLayout);
        Attach(panel, parts);
        panel->mCatalog = nullptr;
        for (int32_t category : {-1, 1, 3, 10}) {
            panel.Member(0x634fc3, &Build::ShowCategory, category, Build::kNoKind, KeyOf(0), 0u);
            Log(State(*panel.get()));
        }
        panel.CallFace<void>(kPanelFace, 3);
        panel.Member(0x634db7, &Build::ShowCollections);
        panel.Member(0x634291, &Build::SelectProduct, static_cast<cITSProduct *>(nullptr));
        parts.world.cells.Set(0x10f519c, nullptr); // no message server
        Detach(panel, parts);
    });
}

// What the panel needs of the game but looks whether it is there.
DIFF_TEST(cTSWinProcBuildPanel_Without, 0x6380a6)
{
    BuildStands stands;
    constexpr uint32_t kToolbarCell = 0x10cc28c, kFrameworkCell = 0x10c9378, kServerCell = 0x10f519c;
    ComparePanels(ctx, "no toolbar", "-- message 0x2cee0269", [](BuildParts &parts) { parts.root.window.flags |= 1; }, [&ctx](TestedPanel &panel, BuildParts &parts) {
        Attach(panel, parts);
        const uint32_t toolbar = *ctx.image.At<uint32_t>(kToolbarCell), framework = *ctx.image.At<uint32_t>(kFrameworkCell);
        parts.world.cells.Set(kToolbarCell, 0u);
        parts.world.cells.Set(kFrameworkCell, 0u);
        for (uint32_t key : {0x2cee011eu, 0x2cee0269u, 0x2cee0270u, 0x2cede590u}) Tell(panel, key);
        panel.Member(0x6380a6, &Build::UpdateRoofAngle);
        panel.Member(0x634c1f, &Build::SelectTool, Build::kSelectObject);
        for (uint32_t button : {0xa3u, 0xafu, 0xa5u})
            for (int32_t isOn : {0, 1}) Command(panel, kButtonToggledCommand, button, isOn);
        Command(panel, kButtonClickedCommand, Build::kDayAndNightButton);
        Log(State(*panel.get()));
        parts.world.cells.Set(kToolbarCell, toolbar);
        parts.world.cells.Set(kFrameworkCell, framework);
        Detach(panel, parts);
    });
    for (const bool hasServer : {true, false}) {
        gMakesMessages = !hasServer;
        ComparePanels(ctx, hasServer ? "no messages" : "no message server", "-- message 0xac4dffc4", [](BuildParts &) {},
                      [hasServer, &ctx](TestedPanel &panel, BuildParts &parts) {
            Attach(panel, parts);
            const uint32_t server = *ctx.image.At<uint32_t>(kServerCell), framework = *ctx.image.At<uint32_t>(kFrameworkCell);
            if (!hasServer) parts.world.cells.Set(kServerCell, 0u), parts.world.cells.Set(kFrameworkCell, 0u);
            panel.Member(0x6339bc, &Build::SetBrushSize, 1);
            for (uint32_t guid = 0x100; guid < 0x10a; ++guid) Tell(panel, 0xac4dffc4, Build::kFireplaceTool, guid, &parts.pointed);
            parts.world.cells.Set(kServerCell, server);
            parts.world.cells.Set(kFrameworkCell, framework);
            Detach(panel, parts);
        });
    }
    gMakesMessages = true;
}

// The toolbar is asked for again each time it wasn't there. Without it no tool is picked for the roof patterns, but the one
// that selects (0x636808), and then the layout (which reads the toolbar without a look: 0x6335d7) follows.
DIFF_TEST(cTSWinProcBuildPanel_LateToolbar, 0x6357af)
{
    BuildStands stands;
    for (int missing = 0; missing < 3; ++missing) {
        ComparePanels(ctx, "toolbar missing " + N(missing), "asked for the toolbar", [](BuildParts &parts) { parts.panelMode = 4; },
                      [missing](TestedPanel &panel, BuildParts &parts) {
            Attach(panel, parts);
            int left = missing;
            parts.world.framework.On<5, 3>([&parts, &left](const uint32_t *a) {
                if (a[0] != 0xe92db716) return Put(a[2], nullptr), Low8(false);
                Log("asked for the toolbar");
                const bool isThere = left-- <= 0;
                if (isThere) ++parts.world.toolbar.refs;
                Put(a[2], isThere ? &parts.world.toolbar : nullptr);
                return Low8(isThere);
            });
            parts.whenFilled = [&parts] { parts.world.cells.Set(0x10cc28c, 0u); };
            panel->mCategory = Build::kRoofs;
            panel.Member(0x6357af, &Build::ShowKind, Kind::RoofPatterns, KeyOf(0), 0u);
            Log(State(*panel.get()));
            parts.whenFilled = nullptr;
            Detach(panel, parts);
        });
    }
}

// The number of a wanted object and the key of a wanted wall are read separately.
DIFF_TEST(cTSWinProcBuildPanel_WantedKey, 0x6327e5)
{
    BuildStands stands;
    for (uint32_t number = 0; number < 4; ++number) {
        for (uint32_t key = 0; key < 4; ++key) {
            ComparePanels(ctx, "wall " + N(static_cast<int32_t>(number)) + ", key " + N(static_cast<int32_t>(key)), "answer 1",
                          [](BuildParts &) {}, [number, key](TestedPanel &panel, BuildParts &parts) {
                Attach(panel, parts);
                Tell(panel, 0xac4dffc4, Build::kWallTool, number, nullptr, &key);
                Log(State(*panel.get()));
                Tell(panel, 0xac4dffc4, Build::kFireplaceTool, number, nullptr, &key);
                Log(State(*panel.get()));
                Detach(panel, parts);
            });
        }
    }
}

// The angle's text is trimmed before the rest is looked at. A byte above 0x7f is no digit (0x632d68), also where the locale has
// more of them (0xb2 and 0xb3 of code page 1252).
DIFF_TEST(cTSWinProcBuildPanel_AngleTexts, 0x632cc3)
{
    BuildStands stands;
    struct WesternLocale {
        std::string before = std::setlocale(LC_CTYPE, nullptr);
        WesternLocale() { std::setlocale(LC_CTYPE, ".1252"); }
        ~WesternLocale() { std::setlocale(LC_CTYPE, before.c_str()); }
    } locale;
    if (!std::isdigit(0xb2)) ctx.Fail("the locale has no digit above ASCII");
    for (const char *text : {"4\xb2", "\xb3" "5", "4\xe9" "5", "\xb2\xb3\xb9", "4\x7f", "   80   ", "    "}) {
        ComparePanels(ctx, "angle text", "answer", [](BuildParts &) {}, [text](TestedPanel &panel, BuildParts &parts) {
            Attach(panel, parts);
            parts.edit.text = text;
            for (uint32_t id : {cGZWinTextEdit::kNotifyTextChanged, cGZWinTextEdit::kNotifyKey}) {
                WindowMessage message = Message(id, 0, 0xd);
                Log("answer " + N(panel.Call<bool>(3, static_cast<void *>(nullptr), &message)) + ", text '" + parts.edit.text + "'");
            }
            Detach(panel, parts);
        });
    }
}

// Each terrain tool keeps a size of its own.
DIFF_TEST(cTSWinProcBuildPanel_BrushSizes, 0x6339bc)
{
    BuildStands stands;
    for (uint32_t seed : fuzz::Seeds(20)) {
        ComparePanels(ctx, "brush sizes, seed " + N(static_cast<int32_t>(seed)), "-- size 2", [seed](BuildParts &parts) {
            Dice dice(seed);
            parts.Randomize(dice);
        }, [seed](TestedPanel &panel, BuildParts &parts) {
            Dice dice(seed);
            Attach(panel, parts);
            for (Kind kind : {Kind::TerrainPaints, Kind::TerrainBrushes, Build::kWater, Kind::Trees}) {
                panel->mKind = kind;
                for (int32_t size : {2, 0, 1, static_cast<int32_t>(dice.Below(3))}) {
                    Log("-- size " + N(size));
                    panel.Member(0x6339bc, &Build::SetBrushSize, size);
                    Log(State(*panel.get()));
                }
                panel.Member(0x634fc3, &Build::ShowCategory, static_cast<int32_t>(Build::kTerrain), kind, KeyOf(0), 0u);
                Log(State(*panel.get()));
            }
            Detach(panel, parts);
        });
    }
}

// The first of the products is found as any other, also where the first choice is another one.
DIFF_TEST(cTSWinProcBuildPanel_FirstProduct, 0x6357af)
{
    BuildStands stands;
    uint32_t objects = 0;
    for (size_t place = 0; place < 14; ++place) {
        ComparePanels(ctx, "first product " + N(static_cast<int32_t>(place)), "attached 1", [place](BuildParts &parts) {
            Dice dice(static_cast<uint32_t>(place));
            parts.Randomize(dice);
            for (auto &list : parts.lists) {
                list.clear();
                for (size_t i = 0; i < 6; ++i) list.push_back(parts.pool[(place + i) % 14].get());
            }
        }, [&objects](TestedPanel &panel, BuildParts &parts) {
            Attach(panel, parts);
            for (Kind kind : {Kind::Roofs, Kind::RoofPatterns}) {
                for (uint32_t guid = 0x100; guid < 0x10a; ++guid) {
                    Log("-- ShowKind(" + X(static_cast<uint32_t>(kind)) + ", " + X(guid) + ")");
                    panel.Member(0x6357af, &Build::ShowKind, kind, KeyOf(0), guid);
                    ++objects;
                }
            }
            Detach(panel, parts);
        });
    }
    fuzz::RequireOccurred(ctx, "a guid", objects);
}

DIFF_TEST(cTSWinProcBuildPanel_BusinessViewKinds, 0x6333f3)
{
    const auto original = ctx.Original<bool(__cdecl *)(Kind)>(0x6333f3);
    uint32_t hidden = 0;
    for (uint32_t kind = 0; kind < 0x50; ++kind) {
        const bool answer = original(static_cast<Kind>(kind));
        hidden += answer;
        Expect(ctx, answer, Build::IsHiddenInBusinessView(static_cast<Kind>(kind)), "kind " + X(kind));
    }
    fuzz::RequireOccurred(ctx, "a hidden kind", hidden, 6);
}

DIFF_TEST(cTSWinProcBuildPanel_SliderImages, 0x6333e7)
{
    Expect(ctx, ctx.Original<uint32_t(__cdecl *)()>(0x6333e7)(), Build::SliderTrackImage(), "track");
    Expect(ctx, ctx.Original<uint32_t(__cdecl *)()>(0x6333ed)(), Build::SliderThumbImage(), "thumb");
}

} // namespace
