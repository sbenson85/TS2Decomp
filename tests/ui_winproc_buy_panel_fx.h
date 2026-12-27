#pragma once
// What the two tests of the buy mode's panel share (tests/ui_winproc_buy_panel.cpp, ui_winproc_buy_panel_sorts.cpp), on top
// of the live mode panels' world (tests/ui_winproc_panels_fx.h): the window with every control the panel names, the
// catalogue and the collections it makes, the toolbar with its tools, the undo manager, the control panel's state, the
// settings, products and object definitions.
//
// A seed sets where the windows are, what is shown, enabled and pressed, what the catalogue has, and which windows and
// objects are missing. The panel's windows log nothing: DumpWindows says which of them changed and how, so neither the
// order in which they are set nor how often counts. The buttons of the tools and cameras are the exception (a camera's tells
// the panel when it changes), as is what is done to the catalogue and the toolbar: all that is logged in order.
//
// fakes: cITSWinProcCatalog, cITSWinProcCollectionsCatalog, cITSMainToolbar, cITSUCPState, cITSUserToolUndoManager,
// fakes: cITSProductPattern, cITSObjectDefinition, cITSGameStateController, cIGZSndSys, cIGZMessage2Standard
#include "ui_inventory_fx.h"
#include "ui_winproc_panels_fx.h"

#include "gz/cIGZWinProc.h"
#include "rz/cRZVariant.h"
#include "ui/CatalogProducts.h"
#include "ui/cTSWinProcBuyPanel.h"
#include "ui/cTSWinProcCollectionsCatalog.h"

#include <cstdint>
#include <malloc.h>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

using BuyPanel = cTSWinProcBuyPanel;

namespace vacdlg {
inline const ClassFacts kBuyPanel{
    0xa0, 0x6381cd, 0x638329, {{0, 0xde4e5c, 25}, {8, 0xde4ec4, 16}, {0x14, 0xde4f08, 3}, {0x18, 0xde4f18, 4}}};
template <> inline const ClassFacts &FactsOf<BuyPanel>() { return kBuyPanel; }
} // namespace vacdlg

namespace buyfx {

using namespace ucpfx;

constexpr uint32_t kIidPattern = 0xe9da450e, kIidObjectProduct = 0x69da3f9f, kIidStandardMessage = 0x65297976,
                   kIidObject = 0x9b25d761;
constexpr uint32_t kPlace = 0x492def1c, kFireplace = 0x2b607fe7, kElevator = 0xf02c1336, kEyedropper = 0x4c4dc78f,
                   kSledgehammer = 0x7117f903, kDesign = 0xec606749, kForSale = 0xf07476b1;
constexpr uint32_t kTools[] = {kPlace,  kFireplace, kElevator,  kEyedropper, kSledgehammer,
                               kDesign, kForSale,   0x897ccf8f, 0x1234};
constexpr uint32_t kErrorSound = 0x5a5a01;

constexpr uint32_t kButtonIds[] = {
    0xae, 0xcc607030, 0xcc607031, 0xcc607032, 0xcc607033, 0xcc607034, 0xcc607035, 0xcc607036, 0xcc6070af, 0x2c584e6c,
    0x4c578f23, 0x2cace0cd, 0x0d87dcf9,
    // The top pages: function sorts, rooms, community sorts.
    0xa100, 0xa200, 0xa300, 0xa400, 0xa500, 0xa600, 0xa700, 0xa800, 0xa900, 0xc100, 0xc200, 0xc300, 0xc400, 0xc500, 0xc600,
    0xc700, 0xc800, 0xc900, 0xf100, 0xf200, 0xf300, 0xf400, 0xf500,
    // The functions of a room and of a community sort.
    0xd100, 0xd200, 0xd300, 0xd400, 0xd500, 0xd600, 0xd700, 0xd800, 0xd900, 0xa1000, 0xa2000, 0xa3000, 0xa4000, 0xa5000,
    0xa6000, 0xa7000, 0xa8000, 0xa9000,
    // The subsorts.
    0xb120, 0xb130, 0xb140, 0xb150, 0xb160, 0xb170, 0xb180, 0xb190, 0xb220, 0xb230, 0xb240, 0xb250, 0xb260, 0xb270, 0xb280,
    0xb290, 0xb320, 0xb330, 0xb340, 0xb350, 0xb360, 0xb370, 0xb420, 0xb430, 0xb440, 0xb450, 0xb460, 0xb470, 0xb520, 0xb530,
    0xb540, 0xb550, 0xb560, 0xb570, 0xb620, 0xb630, 0xb640, 0xb650, 0xb660, 0xb670, 0xb680, 0xb690, 0xb740, 0xb750, 0xb760,
    0xb770, 0xb780, 0xb790, 0xb7a0, 0xb820, 0xb830, 0xb840, 0xb850, 0xb860, 0xb870, 0xb880, 0xb920, 0xb940, 0xb950, 0xb960,
    0xb970, 0xb980,
    // The ways back.
    0xb110, 0xb210, 0xb310, 0xb410, 0xb510, 0xb610, 0xb710, 0xb810, 0xb910, 0xda00, 0xb1000, 0xb2000, 0xb3000, 0xb4000,
    0xb5000};
constexpr uint32_t kTitleIds[] = {0xe100, 0xe200, 0xe300, 0xe400,  0xe500,  0xe600,  0xe700,
                                  0xe800, 0xe900, 0xb1001, 0xb2001, 0xb3001, 0xb4001, 0xb5001};
constexpr uint32_t kBackgroundIds[] = {0x4cc48aa1, 0x4cc48aa2, 0x4cc48aa3, 0x4cc48aa4, 0x4cc48aa5, 0x4cc48aa6,
                                       0x5cc48aa1, 0x5cc48aa2, 0x5cc48aa3, 0x5cc48aa4, 0x5cc48aa5, 0x5cc48aa6};
constexpr int32_t kFunctionSorts[] = {1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100};
constexpr int32_t kCommunitySorts[] = {1, 2, 4, 8, 0x80};

inline uint32_t Low(bool value) { return fuzz::DirtyBool(value); }

struct BuyWorld;
inline BuyWorld *gBuy = nullptr;

// What the two grids share: the window procedure they answer with, and their references.
struct GridParts : Obj {
    Obj winProc;
    uint32_t references = 0;
    explicit GridParts(const std::string &label) : Obj(label), winProc(label + ".winProc")
    {
        faces[cIGZWinProc::kIid] = &winProc;
        winProc.On<6, 2>([this](const uint32_t *a) { return Log(name + " attached to " + NameOf(a[0])), true; });
    }
};
inline uint32_t LetGo(GridParts &parts, void *block)
{
    if (gLogReleases) Log(parts.name + " released");
    const uint32_t left = --parts.references;
    if (left == 0) ::operator delete(block);
    return left;
}

class FakeCatalog : public cITSWinProcCatalog {
public:
    explicit FakeCatalog(void *block) : mBlock(block) {}
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;
    void ShowKind(CatalogKind) override { std::abort(); }
    void ShowFunctionSort(uint32_t sort, uint32_t subsort) override { Shows("function", sort, subsort); }
    void ShowBuildSort(uint32_t, uint32_t) override { std::abort(); }
    void ShowRoomSort(uint32_t room, uint32_t function) override { Shows("room", room, function); }
    void ShowCommunitySort(uint32_t sort, uint32_t function) override { Shows("community", sort, function); }
    void ShowCollection(cIGZUnknown *collection) override { Log("catalog shows " + NameOf(U(collection))); }
    bool HasFunctionSort(uint32_t sort, uint32_t subsort) override { return Has(9, sort, subsort); }
    bool HasRoomSort(uint32_t room, uint32_t function) override { return Has(10, room, function); }
    bool HasCommunitySort(uint32_t sort, uint32_t function) override { return Has(11, sort, function); }
    bool HasBuildSort(uint32_t, uint32_t) override { std::abort(); }
    bool HasKind(CatalogKind) override { std::abort(); }
    void Show() override;
    void Hide() override;
    bool IsVisible() override;
    ifaces::cIGZWin *GetWindow() override;
    cITSProduct *GetProductAt(uint32_t index) override;
    uint32_t GetProductCount() override;
    void Clear() override { std::abort(); }
    void SelectProduct(cITSProduct *product) override;
    void SetIsForCommunityLot(bool value) override { Log("catalog for a community lot: " + N(value)); }
    void SetExpandable(bool) override { std::abort(); }

private:
    static void Shows(const char *what, uint32_t sort, uint32_t subsort)
    {
        Log("catalog shows " + std::string(what) + " " + N(static_cast<int32_t>(sort)) + "/" +
            N(static_cast<int32_t>(subsort)));
    }
    static bool Has(uint32_t kind, uint32_t sort, uint32_t subsort);
    void *mBlock;
};

class FakeCollections : public cITSWinProcCollectionsCatalog {
public:
    explicit FakeCollections(void *block) : mBlock(block) {}
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;
    ifaces::cIGZWin *GetWindow() override;
    void Refresh() override { Log("collections.Refresh"); }
    void SetGridSize(uint32_t, uint32_t) override { std::abort(); }
    void SetTypeMask(uint32_t types) override { Log("collections of type " + X(types)); }
    void SetItem(const CollectionItemId *) override { std::abort(); }
    void SetShowsHidden(bool) override { std::abort(); }
    void SelectFirstWithoutItem(bool) override { std::abort(); }
    void Deselect(bool) override { std::abort(); }
    void SetResizable(bool) override { std::abort(); }
    void SetThumbnailMargins(int32_t, int32_t) override { std::abort(); }
    void SetThumbnailScript(uint32_t) override { std::abort(); }
    uint32_t GetSelectedTypeMask() override { std::abort(); }
    uint32_t GetTypeMask() override { std::abort(); }
    nTSCASCore::cITSBinInfo *GetSelectedBin() override { std::abort(); }
    nTSCASCore::cITSBinInfo *GetSelectedCollection() override;
    uint32_t GetCollectionCount() override { std::abort(); }

private:
    void *mBlock;
};

// An object of the lot with materials put over its own.
struct PickedObject : Obj {
    static constexpr int kLastSlot = 293;
    void *slots[kLastSlot + 1];
    uint32_t count = 0;
    Obj first{"material0"}, second{"material1"};
    Obj *materials[2] = {&first, &second};
    PickedObject() : Obj("pickedObject")
    {
        faces[kIidObject] = this;
        std::memcpy(slots, table, sizeof table);
        for (int slot = kSlots; slot <= kLastSlot; ++slot) slots[slot] = nullptr;
        slots[291] = reinterpret_cast<void *>(&Count);
        slots[293] = reinterpret_cast<void *>(&At);
        vt = slots;
    }
    static uint32_t __fastcall Count(PickedObject *self, void *) { return self->count; }
    static uint32_t __fastcall At(PickedObject *self, void *, uint32_t index)
    {
        return index < 2 ? U(self->materials[index]) : 0xbad0bad0u;
    }
};

struct FakeMessage : Obj {
    uint32_t type, data1, data2;
    Obj *object = nullptr;
    FakeMessage(uint32_t itsType, uint32_t a, uint32_t b) : Obj("message"), type(itsType), data1(a), data2(b)
    {
        faces[kIidStandardMessage] = this;
        Get<4>(type);
        Get<9>(data1);
        Get<14>(data2);
        On<31, 0>([this](const uint32_t *) { return object != nullptr; });
        On<32, 0>([this](const uint32_t *) { return U(object); });
    }
};

// The definition of an object for sale.
struct Definition : Obj {
    Obj fields;
    Obj *fieldsObj = &fields;
    std::map<uint32_t, int32_t> values;
    explicit Definition(const std::string &label) : Obj(label), fields(label + ".fields")
    {
        GetObj<4>(fieldsObj);
        fields.On<4, 2>([this](const uint32_t *a) {
            const auto found = values.find(a[0]);
            if (found == values.end()) return false;
            std::memcpy(reinterpret_cast<void *>(a[1]), &found->second, 4);
            return true;
        });
    }
};

struct BuyWorld : PanelsWorld {
    std::mt19937 rng;
    uint32_t seed = 0;
    std::vector<std::unique_ptr<Win>> parts;
    std::vector<std::unique_ptr<Button>> buttons;
    std::map<uint32_t, uint32_t> buttonTypes;
    std::map<std::string, std::string> lastState;
    std::vector<Win *> all;

    GridParts catalog{"catalog"}, collections{"collections"};
    Win catalogWindow{"catalogWindow", 1}, collectionsWindow{"collectionsWindow", 2};
    Win *catalogWindowObj = &catalogWindow, *collectionsWindowObj = &collectionsWindow;
    bool isCatalogShown = true;
    Obj collection{"collection"}, *selectedCollection = &collection;
    std::vector<invfx::Product *> products;

    Obj undo{"undo"}, state{"state"}, states{"states"}, settings{"settings"}, sound{"sound"}, com{"com"};
    Obj *undoObj = &undo, *stateObj = &state, *statesObj = &states;
    bool canUndo = true, canRedo = false, hasMessageServer2 = true;
    std::map<uint32_t, uint32_t> remembered;
    std::map<std::string, bool> flags; // the settings there are
    int32_t panelMode = 3, seasonView = 0;
    bool isBuildMode = false, isCeilingMode = true, isCommunityLot = false, isHotelLot = false;
    bool canAfford = true, isForHomes = true, isForCommunityLots = true;
    cRZVariant argument{0x77u};

    explicit BuyWorld(difftest::Context &ctx) : PanelsWorld(ctx)
    {
        MakeWindows();
        MakeServices();
        for (const Obj *object :
             std::initializer_list<const Obj *>{&catalog, &catalog.winProc, &collections, &collections.winProc, &collection,
                                                &undo, &state, &states, &settings, &sound, &com})
            watched.push_back(object);
        gBuy = this;
    }
    ~BuyWorld() { gBuy = nullptr; }

    // ---- windows

    // Remembers what is done to it, and logs nothing.
    void Quiet(Win &win)
    {
        win.On<60, 1>([&win](const uint32_t *a) { return win.width = static_cast<int32_t>(a[0]), 0u; });
        win.On<66, 2>([&win](const uint32_t *a) {
            win.left = static_cast<int32_t>(a[0]), win.top = static_cast<int32_t>(a[1]);
            return 0u;
        });
        win.On<83, 2>([&win](const uint32_t *a) {
            win.flags = (a[1] & 0xff) != 0 ? win.flags | a[0] : win.flags & ~a[0];
            return 1u;
        });
        win.On<84, 1>([&win](const uint32_t *a) {
            win.flags = (a[0] & 0xff) != 0 ? win.flags | 1 : win.flags & ~1u;
            return 0u;
        });
        win.On<85, 0>([&win](const uint32_t *) { return win.flags &= ~1u, 0u; });
        win.On<88, 0>([&win](const uint32_t *) { return (win.flags & 2) != 0; });
        all.push_back(&win);
        watched.push_back(&win);
        watched.push_back(&win.gen);
    }
    Win &AddPart(uint32_t id, Win &parent)
    {
        parts.push_back(std::make_unique<Win>(X(id), id));
        Win &part = *parts.back();
        Quiet(part);
        parent.children.push_back(&part);
        return part;
    }
    void MakeWindows()
    {
        Quiet(window), Quiet(catalogWindow), Quiet(collectionsWindow);
        for (uint32_t id : kButtonIds) {
            buttons.push_back(std::make_unique<Button>(X(id), id));
            Button &button = *buttons.back();
            Quiet(button.window);
            const bool isTool = id == BuyPanel::kPlaceButton || id == BuyPanel::kDesignButton ||
                                id == BuyPanel::kEyedropperButton || id == BuyPanel::kSledgehammerButton ||
                                id == BuyPanel::kBuildCameraButton || id == BuyPanel::kCeilingCameraButton;
            const auto press = [&button, isTool](bool on) {
                return [&button, isTool, on](const uint32_t *) {
                    if (isTool) Log(button.name + (on ? " pressed" : " let up"));
                    button.isOn = on;
                    return true;
                };
            };
            button.On<6, 0>(press(true));
            button.On<7, 0>(press(false));
            buttonTypes[id] = 3;
            button.On<11, 0>([this, id](const uint32_t *) { return buttonTypes[id]; });
            button.On<13, 1>([this, id](const uint32_t *a) { return buttonTypes[id] = a[0], true; });
            watched.push_back(&button);
            window.children.push_back(&button);
        }
        for (uint32_t id : kTitleIds) AddPart(id, window);
        for (uint32_t id : kBackgroundIds) AddPart(id, window);
        Win &functions = AddPart(0xa00, window), &rooms = AddPart(0xc00, window), &community = AddPart(0xf00, window);
        for (uint32_t page : {0xa000u, 0xb100u, 0xb200u, 0xb300u, 0xb400u, 0xb500u, 0xb600u, 0xb700u, 0xb800u, 0xb900u})
            AddPart(page, functions);
        for (uint32_t page : {0xc000u, 0xd000u}) AddPart(page, rooms);
        for (uint32_t page : {0xf000u, 0xa0000u}) AddPart(page, community);
        AddPart(BuyPanel::kCatalogGrid, window), AddPart(BuyPanel::kCollectionsGrid, window);
        window.width = 700;
    }
    void Remove(uint32_t id)
    {
        for (Win *parent : all)
            for (size_t i = 0; i < parent->children.size(); ++i)
                if (parent->children[i]->win->id == id) return void(parent->children.erase(parent->children.begin() + i));
    }
    std::string StateOf(Win &win) const
    {
        std::string text = ((win.flags & 1) ? " shown" : " hidden") + std::string((win.flags & 2) ? " enabled" : " disabled") +
                           " " + N(win.left) + "," + N(win.top) + " w" + N(win.width);
        for (const auto &button : buttons)
            if (&button->window == &win)
                text += (button->isOn ? " on" : " off") + std::string(" type ") + N(Find(buttonTypes, win.id));
        return text;
    }
    // The windows that changed since the last call.
    void DumpWindows()
    {
        difftest::NotCounted quiet;
        for (Win *win : all) {
            const std::string text = StateOf(*win);
            std::string &last = lastState[win->name];
            if (text != last && !last.empty()) Log(win->name + ":" + text);
            last = text;
        }
    }

    // ---- services

    void MakeServices()
    {
        const Handler services = framework.on[5];
        framework.On<5, 3>([this, services](const uint32_t *a) {
            if (a[0] == kMessageServer2Service && !hasMessageServer2) return Put(a[2], nullptr), 0u;
            if (a[0] != 0x0ac1887e || a[1] != 0x4bb0d269) return services(a);
            ++settings.refs;
            Put(a[2], &settings);
            return 1u;
        });
        settings.On<9, 2>([this](const uint32_t *a) {
            const auto found = flags.find(reinterpret_cast<const GZServiceString *>(a[0])->c_str());
            if (found == flags.end()) return false;
            reinterpret_cast<gz::AnyBoolean *>(a[1])->mValue = found->second;
            return true;
        });
        messageServer2.On<4, 2>(
            [](const uint32_t *a) { return Log("post " + NameOf(a[0]) + ", urgent " + N(a[1] & 0xff)), true; });
        com.On<3, 3>([this](const uint32_t *a) {
            Log("make " + X(a[0]));
            Obj &message = Make<Obj>("newMessage");
            difftest::NotCounted quiet;
            message.faces[kIidStandardMessage] = &message;
            message.On<5, 1>([](const uint32_t *b) { return Log("newMessage type " + X(b[0])), b[0]; });
            message.On<12, 1>([](const uint32_t *b) { return Log("newMessage 1: " + NameOf(b[0])), 0u; });
            message.On<17, 1>([](const uint32_t *b) { return Log("newMessage 2: " + NameOf(b[0])), 0u; });
            return message.Query(a[1], a[2]);
        });
        cells.Set(0x10f51b4, &sound);
        cells.Set(0x10de540, reinterpret_cast<void *>(uintptr_t(kErrorSound)));
        sound.On<11, 5>([](const uint32_t *a) {
            return Log("sound " + N(a[0]) + " " + X(a[1]) + " " + N(a[2]) + " " + N(a[3]) + " " + N(a[4])), 1u;
        });
        globals.GetObj<23>(statesObj);
        states.Get<18>(isCommunityLot);
        states.Get<21>(isHotelLot);

        toolbar.GetObj<14>(stateObj);
        toolbar.GetObj<47>(undoObj);
        toolbar.On<23, 0>([this](const uint32_t *) { return static_cast<uint32_t>(panelMode); });
        toolbar.On<25, 2>([this](const uint32_t *a) {
            panelMode = static_cast<int32_t>(a[0]);
            return Log("toolbar.SetPanelMode(" + N(panelMode) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        toolbar.On<61, 2>([this](const uint32_t *a) { return Log("tool " + X(a[0]) + " " + ArgumentText(a[1])), 0u; });
        toolbar.On<64, 0>([this](const uint32_t *) { return static_cast<uint32_t>(seasonView); });
        toolbar.On<69, 0>([](const uint32_t *) { return Log("toolbar.SwitchDayAndNight"), 0u; });
        toolbar.On<70, 1>([this](const uint32_t *a) {
            isBuildMode = (a[0] & 0xff) != 0;
            return Log("toolbar.SetBuildMode(" + N(a[0] & 0xff) + ")"), 0u;
        });
        toolbar.On<72, 1>([this](const uint32_t *a) {
            isCeilingMode = (a[0] & 0xff) != 0;
            return Log("toolbar.SetCeilingMode(" + N(a[0] & 0xff) + ")"), 0u;
        });
        toolbar.Get<71>(isBuildMode);
        toolbar.Get<73>(isCeilingMode);

        undo.On<5, 0>([](const uint32_t *) { return Log("undo.Undo"), 0u; });
        undo.On<6, 0>([](const uint32_t *) { return Log("undo.Redo"), 0u; });
        undo.Get<8>(canUndo);
        undo.Get<9>(canRedo);
        const auto set = [](const char *kind) {
            return [kind](const uint32_t *a) {
                return Log(std::string("state.Set") + kind + "(" + X(a[0]) + "," + N(static_cast<int32_t>(a[1])) + ")"), true;
            };
        };
        const auto get = [this](const char *kind) {
            return [this, kind](const uint32_t *a) {
                Log(std::string("state.Get") + kind + "(" + X(a[0]) + ")");
                const auto found = remembered.find(a[0]);
                if (found == remembered.end()) return false;
                std::memcpy(reinterpret_cast<void *>(a[1]), &found->second, 4);
                return true;
            };
        };
        state.On<4, 2>(set("Uint32"));
        state.On<5, 2>(set("Sint32"));
        state.On<7, 2>(get("Uint32"));
        state.On<8, 2>(get("Sint32"));
    }
    std::string ArgumentText(uint32_t object) const
    {
        if (!object) return "null";
        if (object == U(&argument)) return "with the argument";
        const auto &variant = *reinterpret_cast<const cRZVariant *>(object);
        if (variant.mType == cRZVariant::kTypeVoidPtr) return std::string("'") + static_cast<const char *>(variant.mVoidPtr) + "'";
        return "type " + N(variant.mType) + " " + X(variant.mUint32);
    }

    // ---- products and definitions

    invfx::Product &AddProduct(uint32_t guid, uint32_t iid = kIidObjectProduct)
    {
        invfx::Product &product = MakeProduct("product" + X(guid));
        difftest::NotCounted quiet;
        if (iid == kIidObjectProduct) {
            Obj &selector = Make<Obj>("selector" + X(guid));
            selector.On<28, 0>([guid](const uint32_t *) { return guid; });
            product.selector = guid ? &selector : nullptr;
            product.interfaces[iid] = &product.object;
        }
        products.push_back(&product);
        return product;
    }
    invfx::Product &AddPattern(uint32_t kind, const char *name)
    {
        invfx::Product &product = AddProduct(kind, kIidPattern);
        static uint32_t sKind;
        static const char *sName;
        sKind = kind, sName = name;
        struct Slots {
            static uint32_t __fastcall Kind(void *) { return sKind; }
            static const char *__fastcall Name(void *) { return sName; }
        };
        difftest::NotCounted quiet;
        product.fireplace.table[6] = reinterpret_cast<void *>(&Slots::Kind);
        product.fireplace.table[7] = reinterpret_cast<void *>(&Slots::Name);
        product.interfaces[kIidPattern] = &product.fireplace;
        return product;
    }
    Definition &AddDefinition(uint32_t guid)
    {
        Definition &definition = Make<Definition>("definition" + X(guid));
        difftest::NotCounted quiet;
        records[guid] = &definition;
        return definition;
    }

    // ---- chance

    uint32_t Chance(uint32_t count) { return static_cast<uint32_t>(rng() % count); }
    bool OneIn(uint32_t count) { return Chance(count) == 0; }
    void Randomize(uint32_t itsSeed)
    {
        difftest::NotCounted quiet;
        seed = itsSeed;
        rng.seed(itsSeed);
        for (Win *win : all) {
            win->flags = Chance(4);
            win->left = static_cast<int32_t>(Chance(12)) * 10;
            win->top = static_cast<int32_t>(Chance(100));
            win->width = static_cast<int32_t>(Chance(12)) * 10;
        }
        for (const auto &button : buttons) {
            button->isOn = OneIn(2);
            buttonTypes[button->window.id] = 1 + Chance(4);
        }
        if (OneIn(2)) window.flags |= 1;
        for (uint32_t id : kBackgroundIds)
            if (OneIn(12)) {
                // 0x63bbc6 reads the start of the rooms' home background when only that of the business is there.
                Remove(id);
                if (id == 0x4cc48aa2) Remove(0x5cc48aa2);
            }
        for (uint32_t id : {0xa00u, 0xc00u, 0xf00u, 0xa000u, 0xb100u, 0xb900u, 0xc000u, 0xd000u, 0xf000u, 0xa0000u})
            if (OneIn(15)) Remove(id);
        if (OneIn(8)) catalogWindowObj = nullptr;
        if (OneIn(8)) collectionsWindowObj = nullptr;
        if (OneIn(3)) selectedCollection = nullptr;
        isCatalogShown = OneIn(2);
        seasonView = static_cast<int32_t>(Chance(3));
        if (OneIn(6)) panelMode = 4;
        if (OneIn(3)) flags["dormSpecificToolsDisabled"] = !OneIn(3);
        if (OneIn(3)) flags["aptSubLotSpecificToolsDisabled"] = true;
        if (OneIn(3)) flags["aptBaseLotSpecificToolsDisabled"] = true;
        SetOptions(OneIn(3) ? 0x11000u : 0x1000u);
    }

private:
    invfx::Product &MakeProduct(const std::string &label)
    {
        difftest::NotCounted quiet;
        mProducts.push_back(std::make_unique<invfx::Product>(label));
        watched.push_back(&mProducts.back()->unknown);
        return *mProducts.back();
    }
    std::vector<std::unique_ptr<invfx::Product>> mProducts;
};

inline bool FakeCatalog::QueryInterface(uint32_t iid, void **out) { return gBuy->catalog.Query(iid, U(out)); }
inline uint32_t FakeCatalog::AddRef() { return ++gBuy->catalog.references; }
inline uint32_t FakeCatalog::Release() { return LetGo(gBuy->catalog, mBlock); }
inline void FakeCatalog::Show() { gBuy->isCatalogShown = true, Log("catalog.Show"); }
inline void FakeCatalog::Hide() { gBuy->isCatalogShown = false, Log("catalog.Hide"); }
inline bool FakeCatalog::IsVisible() { return gBuy->isCatalogShown; }
inline ifaces::cIGZWin *FakeCatalog::GetWindow() { return reinterpret_cast<ifaces::cIGZWin *>(gBuy->catalogWindowObj); }
inline cITSProduct *FakeCatalog::GetProductAt(uint32_t index)
{
    if (index >= gBuy->products.size() || !gBuy->products[index]) return nullptr;
    return reinterpret_cast<cITSProduct *>(&gBuy->products[index]->own);
}
inline uint32_t FakeCatalog::GetProductCount() { return static_cast<uint32_t>(gBuy->products.size()); }
inline void FakeCatalog::SelectProduct(cITSProduct *product)
{
    Log("catalog selects " + reinterpret_cast<invfx::Product::Face *>(product)->product->name);
}
// Two of three have something, by chance but the same whenever they are asked.
inline bool FakeCatalog::Has(uint32_t kind, uint32_t sort, uint32_t subsort)
{
    uint32_t mixed = gBuy->seed * 0x9e3779b1u ^ kind * 0x85ebca6bu ^ sort * 0xc2b2ae35u ^ (subsort + 7) * 0x27d4eb2fu;
    mixed ^= mixed >> 15;
    mixed *= 0x2c1b3c6du;
    return (mixed ^ mixed >> 13) % 3 != 0;
}
inline bool FakeCollections::QueryInterface(uint32_t iid, void **out) { return gBuy->collections.Query(iid, U(out)); }
inline uint32_t FakeCollections::AddRef() { return ++gBuy->collections.references; }
inline uint32_t FakeCollections::Release() { return LetGo(gBuy->collections, mBlock); }
inline ifaces::cIGZWin *FakeCollections::GetWindow()
{
    return reinterpret_cast<ifaces::cIGZWin *>(gBuy->collectionsWindowObj);
}
inline nTSCASCore::cITSBinInfo *FakeCollections::GetSelectedCollection()
{
    return reinterpret_cast<nTSCASCore::cITSBinInfo *>(gBuy->selectedCollection);
}

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline void *__fastcall MakeCatalog(void *block)
{
    Log("new catalog of " + X(static_cast<uint32_t>(_msize(block))));
    ::new (static_cast<uint8_t *>(block) + 0x160) FakeCatalog(block);
    return block;
}
inline void *__fastcall MakeCollections(void *block)
{
    Log("new collections of " + X(static_cast<uint32_t>(_msize(block))));
    ::new (static_cast<uint8_t *>(block) + 0x160) FakeCollections(block);
    return block;
}
inline cIGZCOM *__cdecl StandBuyCOM() { return gBuy->com.As<cIGZCOM>(); }
inline uint32_t __cdecl StandCanAfford(cITSProduct *, uint32_t usesBusinessPrice)
{
    return Low(gBuy->canAfford && ((usesBusinessPrice & 0xff) != 0) == (gBuy->seasonView == 2));
}
inline uint32_t __cdecl StandForCommunityLots(cITSProduct *) { return Low(gBuy->isForCommunityLots); }
inline uint32_t __cdecl StandForHomes(cITSProduct *) { return Low(gBuy->isForHomes); }

struct BuyStands {
    Stands stands;
    shape::StandIn com{0x1ae18d, &GZCOM, &StandBuyCOM};
    shape::StandIn catalog{0x74f829, const_cast<uint8_t *>(&cTSWinProcCatalog_Constructor), &MakeCatalog};
    shape::StandIn collections{0x776d7e, const_cast<uint8_t *>(&cTSWinProcCollectionsCatalog_Constructor), &MakeCollections};
    shape::StandIn canAfford{0x54c470, &CanAfford, &StandCanAfford};
    shape::StandIn forCommunityLots{0x54b0f0, &IsForCommunityLots, &StandForCommunityLots};
    shape::StandIn forHomes{0x54b1a0, &IsForHomes, &StandForHomes};
};

// ---- scenarios -------------------------------------------------------------------------------------------------------

using Calls = PanelCalls<BuyPanel, BuyWorld>;
using Tweak = std::function<void(BuyWorld &)>;
inline const Tweak kAsItIs = [](BuyWorld &) {};

template <class Scenario>
void CompareBuy(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                Scenario scenario)
{
    ComparePanel<BuyPanel, BuyWorld>(ctx, what, expected, tweak, scenario);
}

inline void LogState(Calls &call)
{
    const BuyPanel &panel = *call.subject.get();
    std::string subsorts;
    for (int32_t subsort : panel.mFunctionSubsorts) subsorts += " " + N(subsort);
    Log("tab " + X(panel.mTab) + ", function " + N(panel.mFunctionSort) + " (" + subsorts + " ), room " + N(panel.mRoomSort) +
        "/" + N(panel.mRoomFunction) + ", community " + N(panel.mCommunitySort) + "/" + N(panel.mCommunityFunction) +
        ", idle " + N(panel.mIsToolIdle) + ", community lot " + N(panel.mIsCommunityLot));
    call.world.DumpWindows();
}

// Attached, in a state by chance, with everything before that out of the log.
inline void Start(Calls &call)
{
    call.Attach(&call.world.window);
    BuyWorld &world = call.world;
    BuyPanel &panel = *call.subject.get();
    const auto sort = [&] { return world.OneIn(6) ? -1 : kFunctionSorts[world.Chance(9)]; };
    panel.mFunctionSort = sort();
    panel.mRoomSort = sort();
    panel.mRoomFunction = world.OneIn(6) ? 0 : sort();
    panel.mCommunitySort = world.OneIn(6) ? -1 : kCommunitySorts[world.Chance(5)];
    panel.mCommunityFunction = sort();
    for (int32_t &subsort : panel.mFunctionSubsorts) subsort = world.OneIn(5) ? 0 : sort();
    constexpr uint32_t kTabIds[] = {0xa000, 0xc000, 0xe000, 0xf000};
    panel.mTab = kTabIds[world.Chance(4)];
    panel.mIsToolIdle = world.OneIn(2);
    panel.mIsCommunityLot = world.OneIn(2);
    difftest::NotCounted quiet;
    world.DumpWindows();
    gLog.clear();
}
inline void Forget(Calls &call)
{
    call.subject->mCatalog = nullptr;
    call.subject->mCollections = nullptr;
}

} // namespace buyfx
