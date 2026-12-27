#pragma once
// What the inventory's world (tests/ui_inventory_fx.h) lacks for the grid of the build and buy catalogue: the catalogue with
// products of every kind, a lot and its family, the player's collections, custom content, and the windows around the grid.
// tests/ui_winproc_catalog.cpp and tests/ui_winproc_catalog_fill.cpp share it.
#include "ui_inventory_routes.h"

#include "app/AppInit.h"
#include "cas/cTSBinCatalog.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZKeyboard.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/cTSBusinessInfo.h"
#include "ts/cTSCustomContentSupport.h"
#include "ts/cTSCustomContentSupportProducts.h"
#include "ts/cTSGameStateController.h"
#include "ui/CatalogProducts.h"
#include "ui/cITSWinProcProductDescriptionPopup.h"
#include "ui/cTSUICollectionsSupport.h"
#include "ui/cTSWinProcCatalog.h"
#include "ui/cTSWinProcCatalogThumbnail.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace invfx {

using Catalog = cTSWinProcCatalog;
using CatalogThumbnail = cTSWinProcCatalogThumbnail;

template <> inline const Facts &FactsFor<Catalog>()
{
    static const Facts facts{Catalog::kSize, 0x74f829, 0x74f936, false, &cTSWinProcCatalog_Constructor,
                             {{0, Catalog::kOriginalVTable, 46},
                              {8, Catalog::kOriginalGridVTable, 4},
                              {0xc, Catalog::kOriginalMsgTargetVTable, 4},
                              {0x160, Catalog::kOriginalFaceVTable, 24},
                              {0x164, Catalog::kOriginalMsgTarget2VTable, 4}}};
    return facts;
}
template <> inline const Facts &FactsFor<CatalogThumbnail>()
{
    static const Facts facts{CatalogThumbnail::kSize, 0x7ce1f2, 0x7ce241, false, &cTSWinProcCatalogThumbnail_Constructor,
                             {{0, CatalogThumbnail::kOriginalVTable, 30}}};
    return facts;
}

constexpr uint32_t kGridFace = 8, kMsgTargetFace = 0xc, kCatalogFace = 0x160, kMsgTarget2Face = 0x164;

// ---- products --------------------------------------------------------------------------------------------------------

// A product as the catalogue hands it out: by the face of its kind, whose virtual base table leads to its other faces.
struct Article : Product {
    struct KindFace {
        void **vt;
        const int32_t *bases;
        int32_t offsets[5];
        void *table[44];
        Article *article;
    };
    KindFace kind, partition; // its kind's own slots, and those a wall shares with other partitions
    uint32_t value = 0;       // what its kind's getter answers: the variant, the roof's type, whether a fence divides rooms
    uint32_t price = 100;
    std::string text, subsort = "none";
    bool isVisible = true, isDeprecated = false, sortsFirst = false;

    // `slot`: the one of its kind's getter, -1 for a kind without.
    Article(const std::string &label, int slot, uint32_t itsValue) : Product(label), value(itsValue), text(label + "'s key")
    {
        for (KindFace *face : {&kind, &partition}) {
            face->vt = face->table;
            face->bases = face->offsets;
            face->article = this;
            for (void *&each : face->table) each = reinterpret_cast<void *>(&UnaskedKind);
            const auto to = [face](const void *base) { return static_cast<int32_t>(U(base) - U(&face->bases)); };
            face->offsets[0] = -4;
            face->offsets[1] = to(&unknown);
            face->offsets[2] = to(&own);
            face->offsets[3] = to(&fireplace); // its id's face, which nobody asks
            face->offsets[4] = to(&partition);
        }
        if (slot >= 0) kind.table[slot] = reinterpret_cast<void *>(&GetValue);
        partition.table[41] = reinterpret_cast<void *>(&GetValue);
        own.table[17] = reinterpret_cast<void *>(&GetKeyText);
        own.table[20] = reinterpret_cast<void *>(&GetPrice);
        own.table[23] = reinterpret_cast<void *>(&IsVisible);
        own.table[24] = reinterpret_cast<void *>(&GetSubsort);
        own.table[27] = reinterpret_cast<void *>(&IsDeprecated);
        own.table[29] = reinterpret_cast<void *>(&SortsFirst);
    }
    static Article &Of(Face *face) { return *static_cast<Article *>(face->product); }
    static uint32_t __fastcall UnaskedKind(KindFace *face, void *)
    {
        std::fprintf(stderr, "catfx: a slot of the kind of %s\n", face->article->name.c_str());
        std::abort();
    }
    static uint32_t __fastcall GetValue(KindFace *face, void *) { return face->article->value; }
    static const char *__fastcall GetKeyText(Face *face, void *) { return Of(face).text.c_str(); }
    static uint32_t __fastcall GetPrice(Face *face, void *) { return Of(face).price; }
    static uint32_t __fastcall IsVisible(Face *face, void *) { return Low8(Of(face).isVisible); }
    static const char *__fastcall GetSubsort(Face *face, void *) { return Of(face).subsort.c_str(); }
    static uint32_t __fastcall IsDeprecated(Face *face, void *) { return Low8(Of(face).isDeprecated); }
    static uint32_t __fastcall SortsFirst(Face *face, void *) { return Low8(Of(face).sortsFirst); }
    cITSProduct *AsProduct() { return reinterpret_cast<cITSProduct *>(&own); }
};
inline std::string NameOfProduct(const void *product)
{
    return product ? static_cast<const Product::Face *>(product)->product->name : std::string("none");
}

// ---- the window of a cell --------------------------------------------------------------------------------------------

struct CatalogCell {
    Win window, mark;
    Button button;
    Bitmap picture, frame, businessFrame, notForSaleFrame, mask;
    Buffer frames, shape;
    explicit CatalogCell(const std::string &label)
        : window(label, 0x500), mark(label + ".mark", CatalogThumbnail::kSortsFirstMark), button(label + ".button", 3),
          picture(label + ".picture", 2), frame(label + ".frame", CatalogThumbnail::kFrame),
          businessFrame(label + ".businessFrame", CatalogThumbnail::kBusinessFrame),
          notForSaleFrame(label + ".notForSaleFrame", CatalogThumbnail::kNotForSaleFrame),
          mask(label + ".mask", CatalogThumbnail::kUnavailableMask), frames(label + ".frames", 86, 23),
          shape(label + ".shape", 8, 8)
    {
        window.children = {&button, &picture, &frame, &businessFrame, &notForSaleFrame, &mark, &mask};
        button.window.parent = &window;
        button.window.On<37, 3>([](const uint32_t *) { return Low8(true); }); // it has no windows in it
        button.Get<10>(button.isOn);
        const auto note = [this](const char *what) {
            return [this, what](const uint32_t *a) {
                Log(button.name + "." + what + " " + X(a[0]));
                return Low8(true);
            };
        };
        button.On<5, 2>([this](const uint32_t *a) {
            Log(button.name + ".SetStyle(" + X(a[0]) + "," + N(a[1] & 0xff) + ")");
            return Low8(true);
        });
        button.On<13, 1>(note("SetType"));
        button.On<kSetCaption, 1>([this](const uint32_t *a) {
            Log(button.name + ".SetCaption(" + Text(a[0]) + ")");
            return Low8(true);
        });
        picture.window.width = 44, picture.window.height = 33;
        frame.image = &frames;
        mask.image = &shape;
        frame.On<8, 1>([this](const uint32_t *a) {
            const auto *rect = reinterpret_cast<const int32_t *>(a[0]);
            Log(frame.name + ".SetImageRect(" + N(rect[0]) + "," + N(rect[1]) + "," + N(rect[2]) + "," + N(rect[3]) + ")");
            return 0u;
        });
    }
    static constexpr int kSetCaption = 49;
    void Remove(uint32_t id)
    {
        window.children.erase(std::remove(window.children.begin(), window.children.end(), window.Find(id, false)),
                              window.children.end());
    }
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline std::set<uint32_t> gKeysDown;
inline bool __cdecl StandKeyDown(uint32_t key) { return gKeysDown.count(key) != 0; }
// The business of the lot, if it has one.
constexpr uint32_t kLotNumber = 0x1f;
inline Obj *gBusiness = nullptr;
inline bool __cdecl StandLotBusinessInfo(cITSBusinessInfo **out, uint32_t lotNumber)
{
    if (lotNumber != kLotNumber || !gBusiness) return false;
    ++gBusiness->refs;
    *out = reinterpret_cast<cITSBusinessInfo *>(gBusiness);
    return true;
}
inline std::set<uint32_t> gOptionsSet;
inline uint32_t __cdecl StandIsOptionSet(uint32_t option) { return Low8(gOptionsSet.count(option) != 0); }

// The callout of a product, as the catalog knows it: a popup that keeps nothing.
inline bool gDescriptionLoads = true, gDescriptionIsShown = false;
class FakeDescription : public cTSWinProcPopup, public cITSWinProcProductDescriptionPopup {
public:
    explicit FakeDescription(uint32_t script) : mScript(script) {}
    bool QueryInterface(uint32_t riid, void **ppv) override { return cTSWinProcPopup::QueryInterface(riid, ppv); }
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }
    uint32_t GetScriptInstance() override { return mScript; }
    bool LoadWindow() override
    {
        Log("description loads from " + X(mScript) + ": " + N(gDescriptionLoads));
        return gDescriptionLoads;
    }
    void Show() override { Log("description.Show" + Place()); }
    void Hide() override { Log("description.Hide"); }
    bool IsShown() override { return gDescriptionIsShown; }
    bool DestroyWindow() override { return Log("description.DestroyWindow"), true; }
    void SetAvoidRect(const int32_t *rect) override
    {
        cTSWinProcPopup::SetAvoidRect(rect);
        Log("description.SetAvoidRect" + Place());
    }
    void SetAnchorPosition(int32_t x, int32_t y, uint32_t width) override
    {
        cTSWinProcPopup::SetAnchorPosition(x, y, width);
        Log("description.SetAnchorPosition" + Place());
    }
    void RequestShow(ifaces::cIGZWin *trigger, uint32_t delay) override
    {
        Log("description asked for by " + NameOf(U(trigger)) + " in " + N(static_cast<int32_t>(delay)) + Place());
    }
    cITSWinProcPopup *GetPopup() override { return this; }
    void SetProduct(cITSProduct *product, bool available) override
    {
        Log("description of " + NameOfProduct(product) + ", available " + N(available));
    }
    void SetIsForCommunityLot(bool value) override { Log("description.SetIsForCommunityLot(" + N(value) + ")"); }
    void SetUsesBusinessPrice(bool value) override { Log("description.SetUsesBusinessPrice(" + N(value) + ")"); }
    void SetPrice(int32_t) override { Log("description.SetPrice"); }

private:
    std::string Place() const
    {
        return " at " + N(mAnchorX) + "," + N(mAnchorY) + "," + N(static_cast<int32_t>(mAnchorWidth)) + ", beside " +
               N(mAvoidRect.left) + "," + N(mAvoidRect.top) + "," + N(mAvoidRect.right) + "," + N(mAvoidRect.bottom) +
               " in " + NameOf(U(mParentWindow.mObject));
    }
    uint32_t mScript;
};
static_assert(sizeof(FakeDescription) <= cTSWinProcProductDescriptionPopup::kSize);
inline void *__fastcall StandNewDescription(void *memory, void *, uint32_t script)
{
    return ::new (memory) FakeDescription(script);
}

struct CatalogStands : InventoryStands {
    shape::StandIn keyboard{0x9d0006, &cRZKeyboard::AsyncKeyDown, &StandKeyDown};
    shape::StandIn business{0x54c930, &GetLotBusinessInfo, &StandLotBusinessInfo};
    shape::StandIn option{0xb394b0, &appinit::IsOptionSet, &StandIsOptionSet};
    shape::StandIn description{0x78144e, const_cast<uint8_t *>(&cTSWinProcProductDescriptionPopup_Constructor),
                               &StandNewDescription};
    CatalogStands()
    {
        gKeysDown.clear();
        gOptionsSet.clear();
        gDescriptionLoads = true;
        gDescriptionIsShown = false;
    }
};

// ---- the world -------------------------------------------------------------------------------------------------------

constexpr uint32_t kThumbnailScript = 0x49063002;
constexpr uint32_t kTextGroup = 0x7fa7dc7c, kCollectionTexts = 0xaa, kContentTexts = 0x16;
constexpr uint32_t kAnswerYes = 0x5301814c;
constexpr uint32_t kModeLot = cTSGameStateController::kModeLot, kModeNeighborhood = cTSGameStateController::kModeNeighborhood;
constexpr int32_t kBusinessView = 2;

struct CatalogParts {
    using Articles = std::vector<Article *>;

    InventoryWorld &world;
    Obj catalogue{"catalogue"}, states{"states"}, family{"family"}, undo{"undo"}, customContent{"customContent"},
        properties{"properties"}, collections{"collections"}, dialogs{"dialogs"}, sortDialog{"sortDialog"},
        messageServer2{"messageServer2"}, collection{"collection"}, lotInfo{"lotInfo"}, business{"business"};
    BusinessSummary summary;
    Obj *catalogueObj = &catalogue, *statesObj = &states, *familyObj = &family, *undoObj = &undo,
        *collectionsObj = &collections, *dialogsObj = &dialogs, *sortDialogObj = &sortDialog;
    uint8_t *subject = nullptr; // the object under test, for the faces of it that are handed out

    // What the catalogue holds. An object's selector has its definition.
    Articles objects, walls, fences, halfWalls, arches, decks, stairs, fireplaces, awnings, roofs, roofPatterns, paints,
        brushes, extras, patterns[2];
    std::map<uint32_t, Article *> tools;

    uint32_t mode = kModeLot, lotType = 0;
    int32_t seasonView = 0, panelMode = 3, funds = 1000;
    int32_t discount = 5;
    std::map<std::string, bool> flags; // the settings there are
    Inventory lotInventory, neighborhoodInventory;
    cITSInventory *lotInventoryObj = &lotInventory, *neighborhoodInventoryObj = &neighborhoodInventory;

    nTSCASCore::BinList items; // the collection's; empty again before the world ends
    std::vector<std::unique_ptr<CollectionItemId>> itemIds;
    std::map<uint32_t, Article *> byItem;
    bool hasItems = true, isRemovedFromCollection = true, hasItemId = true;
    bool canRemove = true, isRemoved = true;
    Articles removed;

    Win owner{"owner", 0x600}, *ownerObj = &owner;
    Win corner[2] = {{"corner0", 0x100a}, {"corner1", 0x200a}}, container[2] = {{"container0", 0x1000}, {"container1", 0x2000}};
    Win overlay{"overlay", 0x4000};
    Win takeOut[2] = {{"takeOut0", Catalog::kRemoveFromCollectionButton}, {"takeOut1", Catalog::kRemoveFromCollectionButton}};
    Win uninstall[2] = {{"uninstall0", Catalog::kRemoveCustomContentButton},
                        {"uninstall1", Catalog::kRemoveCustomContentButton}};
    Win sort[2] = {{"sort0", Catalog::kSortCollectionButton}, {"sort1", Catalog::kSortCollectionButton}};
    std::vector<std::unique_ptr<CatalogCell>> cells;
    std::function<void(CatalogCell &)> tweakCell = [](CatalogCell &) {};

    explicit CatalogParts(InventoryWorld &itsWorld) : world(itsWorld)
    {
        SetUpCatalogue();
        SetUpLot();
        SetUpServices();
        SetUpWindows();
        for (const Obj *object : {&catalogue, &states, &family, &undo, &customContent, &properties, &collections, &dialogs,
                                  &sortDialog, &messageServer2, &collection, &lotInfo, &business})
            world.watched.push_back(object);
        for (uint16_t entry : {uint16_t{1}, uint16_t{10}, uint16_t{0xc}})
            world.Text_(kTextGroup, kCollectionTexts, entry, "collection text " + N(entry));
        for (uint16_t entry : {uint16_t{0xf}, uint16_t{0x10}, uint16_t{0x11}})
            world.Text_(kTextGroup, kContentTexts, entry, "content text " + N(entry));
        world.Text_(0x7f606c7a, 0x91, 0x1f, "not for sale");
    }
    ~CatalogParts()
    {
        difftest::NotCounted quiet;
        nTSCASCore::BinList().swap(items);
    }

    // Which face of the object under test it is; or the name of another object.
    std::string At(uint32_t object) const
    {
        const uint32_t offset = object - U(subject);
        return offset < Catalog::kSize ? "+" + X(offset) : NameOf(object);
    }

    template <int CountSlot, int AtSlot> void List(Articles &list)
    {
        catalogue.On<CountSlot, 0>([&list](const uint32_t *) { return static_cast<uint32_t>(list.size()); });
        catalogue.On<AtSlot, 1>([&list](const uint32_t *a) {
            Article *const article = list.at(a[0]);
            return article ? U(&article->kind) : 0u;
        });
    }
    void SetUpCatalogue()
    {
        world.globals.GetObj<16>(catalogueObj);
        List<11, 13>(objects);
        List<20, 21>(walls);
        List<24, 25>(fences);
        List<29, 30>(halfWalls);
        List<32, 33>(arches);
        List<36, 37>(decks);
        List<45, 46>(brushes);
        List<48, 49>(paints);
        List<52, 53>(stairs);
        List<55, 56>(fireplaces);
        List<58, 59>(awnings);
        List<62, 63>(roofs);
        List<65, 66>(roofPatterns);
        List<70, 71>(extras);
        catalogue.On<40, 1>([this](const uint32_t *a) { return static_cast<uint32_t>(patterns[a[0]].size()); });
        catalogue.On<41, 2>([this](const uint32_t *a) { return U(&patterns[a[0]].at(a[1])->kind); });
        catalogue.On<77, 1>([this](const uint32_t *a) {
            Log("tool " + X(a[0]));
            Article *const tool = Find(tools, a[0]);
            return tool ? U(&tool->kind) : 0u;
        });
    }
    void SetUpLot()
    {
        world.globals.GetObj<23>(statesObj);
        world.cells.Set(0x10cc2a8, nullptr); // looked up once, from the globals
        states.Get<5>(mode);
        states.On<9, 0>([this](const uint32_t *) { return U(&world.lot); });
        states.On<10, 0>([this](const uint32_t *) { return U(&lotInfo); });
        states.GetObj<14>(familyObj);
        lotInfo.On<18, 0>([](const uint32_t *) { return kLotNumber; });
        summary.mWholesaleMultiplier = 2.5f;
        business.On<17, 0>([this](const uint32_t *) { return U(&summary); });
        gBusiness = &business;
        world.lot.Get<32>(lotType);
        family.On<74, 1>([this](const uint32_t *a) { return a[0] - static_cast<uint32_t>(discount); });
        world.simulator.Get<29>(funds);
        world.toolbar.Get<23>(panelMode);
        world.toolbar.GetObj<47>(undoObj);
        world.toolbar.On<50, 2>([](const uint32_t *a) { return Log("build tool " + X(a[0]) + " " + X(a[1])), 0u; });
        world.toolbar.On<61, 2>([](const uint32_t *a) { return Log("buy tool " + X(a[0]) + " " + X(a[1])), 0u; });
        world.toolbar.Get<64>(seasonView);
        undo.On<7, 0>([](const uint32_t *) { return Log("undo.ClearAll"), 0u; });
        world.neighborhood.On<36, 0>([this](const uint32_t *) { return U(neighborhoodInventoryObj); });
        world.neighborhood.On<37, 1>([this](const uint32_t *a) {
            Log("inventory of the lot " + N(static_cast<int32_t>(a[0])));
            return U(lotInventoryObj);
        });
        lotInventory.AddRef();
        neighborhoodInventory.AddRef();
    }
    void SetUpServices()
    {
        const auto listen = [this](Obj &server) {
            server.On<5, 2>([this](const uint32_t *a) { return Log("notify " + At(a[0]) + " of " + X(a[1])), Low8(true); });
            server.On<6, 2>([this](const uint32_t *a) { return Log("forget " + At(a[0]) + " of " + X(a[1])), Low8(true); });
        };
        listen(world.messageServer);
        listen(messageServer2);
        world.services[{cGZMessageServer2::kServiceId, cIGZMessageServer2::kIid}] = &messageServer2;
        world.services[{cGZPropertyManagerString::kServiceId, cIGZPropertyManagerString::kIid}] = &properties;
        world.services[{cTSCustomContentSupport::kServiceId, cTSCustomContentSupport::kIid}] = &customContent;
        properties.On<4, 4>([this](const uint32_t *a) {
            Log("watch " + std::string(reinterpret_cast<const GZServiceString *>(a[2])->c_str()) + " for " + At(a[0]) +
                " by " + X(a[1]) + " " + X(a[3]));
            return Low8(true);
        });
        properties.On<6, 1>([this](const uint32_t *a) { return Log("watch nothing for " + At(a[0])), Low8(true); });
        world.settings.On<9, 2>([this](const uint32_t *a) {
            const auto found = flags.find(reinterpret_cast<const GZServiceString *>(a[0])->c_str());
            if (found == flags.end()) return Low8(false);
            reinterpret_cast<gz::AnyBoolean *>(a[1])->mValue = found->second;
            return Low8(true);
        });
        world.thumbnails.On<42, 1>([this](const uint32_t *a) {
            Log("remove picture(" + NameOfProduct(reinterpret_cast<void *>(a[0])) + ")");
            return Low8(world.pictures == InventoryWorld::Pictures::kPackage);
        });
        SetUpCollections();
        customContent.On<22, 1>([this](const uint32_t *a) {
            Log("can remove " + NameOfProduct(reinterpret_cast<void *>(a[0])) + "?");
            return Low8(canRemove);
        });
        customContent.On<24, 2>([this](const uint32_t *a) {
            Log("remove " + NameOfProduct(reinterpret_cast<void *>(a[0])));
            auto *const out = reinterpret_cast<ContentProductSet *>(a[1]);
            for (Article *article : removed) out->insert(ContentProductRef(reinterpret_cast<cIContentProduct *>(&article->own)));
            return Low8(isRemoved);
        });
    }
    void SetUpCollections()
    {
        world.services[{0x0bd09b0b, 0xebd09b07}] = &world.uiServices;
        world.uiServices.GetObj<5>(dialogsObj);
        world.uiServices.GetObj<9>(collectionsObj);
        collections.On<9, 1>([this](const uint32_t *a) {
            Log("items of " + NameOf(a[0]));
            return hasItems ? U(&items) : 0u;
        });
        collections.On<19, 2>([this](const uint32_t *a) {
            Log("take " + X(reinterpret_cast<const CollectionItemId *>(a[1])->mId) + " out of " + NameOf(a[0]));
            return Low8(isRemovedFromCollection);
        });
        collections.On<22, 2>([this](const uint32_t *a) {
            CollectionItemId id{1, 2, 0, 0};
            for (const auto &item : byItem)
                if (U(&item.second->own) == a[0]) id.mId = item.first;
            *reinterpret_cast<CollectionItemId *>(a[1]) = id;
            return Low8(hasItemId);
        });
        collections.On<23, 1>([this](const uint32_t *a) {
            Article *const article = Find(byItem, reinterpret_cast<const CollectionItemId *>(a[0])->mId);
            return article ? U(&article->own) : 0u;
        });
        dialogs.GetObj<16>(sortDialogObj);
        sortDialog.On<3, 1>([](const uint32_t *a) { return Log("sort " + NameOf(a[0])), 0u; });
        sortDialog.On<4, 0>([](const uint32_t *) { return Log("sorted"), Low8(true); });
    }
    void SetUpWindows()
    {
        world.makePanel = [this] { return &AddCell().window; };
        world.grid.On<100, 0>([this](const uint32_t *) { return U(ownerObj); });
        world.winMgr.On<10, 5>([](const uint32_t *a) {
            Log("send to " + NameOf(a[0]) + ": " + X(a[1]) + " " + X(a[2]) + " " + NameOfProduct(reinterpret_cast<void *>(a[3])) +
                " " + X(a[4]));
            return Low8(true);
        });
        world.AddWindow(owner);
        world.AddWindow(overlay);
        owner.On<3, 1>([](const uint32_t *a) {
            const auto *message = reinterpret_cast<const WindowMessage *>(a[0]);
            Log("owner told " + X(message->id) + " " + X(message->param1) + " " + X(message->param2) + " " + X(message->param3));
            return 1u;
        });
        for (int i = 0; i < 2; ++i) {
            for (Win *window : {&corner[i], &container[i], &takeOut[i], &uninstall[i], &sort[i]}) world.AddWindow(*window);
            corner[i].children = {&takeOut[i], &uninstall[i]};
            container[i].children = {&sort[i]};
        }
    }
    CatalogCell &AddCell()
    {
        difftest::NotCounted quiet;
        cells.push_back(std::make_unique<CatalogCell>("cell" + Count(cells.size())));
        CatalogCell &cell = *cells.back();
        world.AddWindow(cell.window);
        world.AddWindow(cell.mark);
        world.AddControl(cell.button);
        for (Bitmap *bitmap : {&cell.picture, &cell.frame, &cell.businessFrame, &cell.notForSaleFrame, &cell.mask})
            world.AddControl(*bitmap);
        world.watched.push_back(&cell.frames);
        world.watched.push_back(&cell.shape);
        cell.window.parent = &world.grid;
        tweakCell(cell);
        return cell;
    }

    // ---- products ----
    Article &Add(Articles &list, const std::string &label, int slot = -1, uint32_t value = 0)
    {
        difftest::NotCounted quiet;
        auto made = std::make_unique<Article>(label, slot, value);
        Article &article = *made;
        world.products.push_back(std::move(made));
        world.watched.push_back(&article.unknown);
        list.push_back(&article);
        return article;
    }
    // An object with these fields in its definition.
    Article &AddObject(const std::string &label, std::map<uint32_t, int32_t> fields)
    {
        Article &article = Add(objects, label, 1);
        Selector &selector = world.Make<Selector>(label + "Kind", 0u);
        selector.definition.fields = std::move(fields);
        article.selector = &selector;
        article.value = U(&selector);
        article.interfaces[cIObjectProduct::kInterfaceId] = &article.object;
        selector.definition.On<5, 1>([&selector](const uint32_t *a) { return Low16(Find(selector.definition.fields, a[0])); });
        return article;
    }
    static Definition &DefinitionOf(Article &article) { return static_cast<Selector *>(article.selector)->definition; }
    void SetSelector(Article &article, Selector *selector)
    {
        article.selector = selector;
        article.value = U(selector);
    }
    static void Put(Inventory &inventory, uint32_t guid, uint16_t key)
    {
        difftest::NotCounted quiet;
        inventory.AddEntryCount(guid, key, 0, 1);
    }
    // Puts the product, or a place without one, into the collection.
    void Collect(Article *article, uint32_t id)
    {
        difftest::NotCounted quiet;
        if (article) byItem[id] = article;
        itemIds.push_back(std::make_unique<CollectionItemId>(CollectionItemId{1, 2, id, 0}));
        Obj &item = world.Make<Obj>("item" + X(id));
        item.On<21, 0>([itemId = itemIds.back().get()](const uint32_t *) { return U(itemId); });
        items.emplace_back(item.As<cIGZUnknown>());
        item.refs = 0; // the collection's own is not counted
    }
};

using CatalogTweak = std::function<void(CatalogParts &)>;
struct CatalogVariant {
    std::string name;
    CatalogTweak tweak;
    std::string expected = "attached 1"; // in the log
};
inline const CatalogTweak kNoChange = [](CatalogParts &) {};

// Runs `scenario(object, parts)` in a world with a catalogue, filled by `tweak`.
template <class T, class Scenario>
void CompareCatalogs(difftest::Context &ctx, const std::string &what, const std::string &expected, const CatalogTweak &tweak,
                     Scenario scenario)
{
    std::unique_ptr<CatalogParts> parts;
    const Tweak build = [&](InventoryWorld &world) {
        parts.reset();
        parts = std::make_unique<CatalogParts>(world);
        tweak(*parts);
    };
    CompareRoutes<T>(ctx, what, expected, build, [&](Tested<T> &subject, InventoryWorld &) {
        parts->subject = reinterpret_cast<uint8_t *>(subject.get());
        scenario(subject, *parts);
    });
}

inline std::string Products(const Catalog &catalog)
{
    std::string line = Count(catalog.mProducts.size()) + " products:";
    for (const auto &product : catalog.mProducts) line += " " + NameOfProduct(product.Get());
    return line;
}

} // namespace invfx
