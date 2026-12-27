#pragma once
// The world of the rewards panel's inventory (tests/ui_inventory_panel.cpp, tests/ui_inventory_popup.cpp): what
// tests/ui_vacation_dialogs_fx.h has (windows, controls, services), and a sim with an inventory of tokens, the objects and
// definitions those stand for, pictures, the wants, and a grid's window with its cells.
//
// tests/ui_inventory_routes.h runs a scenario in it on the original's object and on ours.
#include "ui_vacation_dialogs_fx.h"

#include "gz/cGZAny.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZMessageServer.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZPropertySet.h"
#include "ts/cITSProduct.h"
#include "ts/cTSPerson.h"
#include "ts/cTSStringSet.h"
#include "ui/UIImageGray.h"
#include "ui/cTSWinProcGrid.h"
#include "ui/cTSWinProcInventoryThumbnail.h"
#include "ui/cTSWinProcPopup.h"
#include "ui/cTSWinSceneGraph.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace invfx {

using namespace vacdlg;

inline uint32_t Low16(uint32_t value) { return 0x5a5a0000u | (value & 0xffff); } // only ax is the answer
inline uint32_t Low8(bool value) { return 0xabcdef00u | (value ? 1u : 0u); }     // only al is
inline std::string Count(size_t value) { return N(static_cast<int32_t>(value)); }

// ---- the objects in the inventory ------------------------------------------------------------------------------------

struct Definition : Obj {
    std::map<uint32_t, int32_t> fields;
    explicit Definition(const std::string &label) : Obj(label)
    {
        On<3, 1>([this](const uint32_t *a) { return static_cast<uint32_t>(Find(fields, a[0])); });
    }
};

struct FileRef : Obj {
    uint32_t group;
    std::string path;
    FileRef(const std::string &label, uint32_t itsGroup, std::string itsPath)
        : Obj(label), group(itsGroup), path(std::move(itsPath))
    {
        Get<11>(group);
        On<12, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(path));
            return 1u;
        });
    }
};

// An object selector: the record of a kind of object.
struct Selector : Obj {
    uint32_t guid, group = 0;
    Definition definition;
    Obj *definitionObj = &definition, *master = this, *file = nullptr;
    Selector(const std::string &label, uint32_t itsGuid) : Obj(label), guid(itsGuid), definition(label + ".definition")
    {
        GetObj<4>(definitionObj);
        GetObj<27>(master);
        Get<28>(guid);
        Get<66>(group);
        GetObj<67>(file);
    }
};

// An object of the world; its last slots are past vacdlg's table.
struct Item : Obj {
    static constexpr size_t kWideSlots = 301;
    void *wide[kWideSlots];
    uint16_t id;
    Obj *info;
    bool available = false;
    uint32_t deleteTree = 0;
    int32_t price = 0;
    std::map<uint32_t, uint16_t> attributes;
    Obj behavior, treeSim;

    Item(const std::string &label, uint16_t objectId, Selector *itsInfo)
        : Obj(label), id(objectId), info(itsInfo), behavior(label + ".behavior"), treeSim(label + ".treeSim")
    {
        On<6, 0>([this](const uint32_t *) { return U(&treeSim); });
        On<13, 1>([this](const uint32_t *a) { return Low16(Find(attributes, a[0])); });
        On<47, 0>([this](const uint32_t *) { return Low16(id); });
        GetObj<61>(info);
        On<89, 0>([this](const uint32_t *) { return U(&behavior); });
        Get<110>(price);
        On<175, 2>([this](const uint32_t *a) {
            Log(name + ".RemoveFromContainerSlot(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")");
            return 0u;
        });
        On<188, 0>([this](const uint32_t *) { return Low8(available); });
        behavior.On<31, 3>([this](const uint32_t *a) {
            Log(behavior.name + ".FindTree(" + Text(a[0]) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + ")");
            return Low16(deleteTree);
        });
        treeSim.On<15, 8>([this](const uint32_t *a) {
            uint16_t params[4];
            std::memcpy(params, reinterpret_cast<const void *>(a[5]), sizeof params);
            Log(treeSim.name + ".CallTree(" + NameOf(a[0]) + "," + X(a[1]) + "," + X(a[2]) + "," + X(a[3]) + "," + N(a[4]) +
                ",[" + N(params[0]) + "," + N(params[1]) + "," + N(params[2]) + "," + N(params[3]) + "]," + N(a[6]) + "," +
                N(a[7]) + ")");
            return 1u;
        });
        std::copy(table, table + kSlots, wide);
        for (size_t slot = kSlots; slot < kWideSlots; ++slot) wide[slot] = reinterpret_cast<void *>(&Unasked<kSlots>);
        AddText<299>(".name");
        AddText<300>(".description");
        vt = wide;
    }
    template <int S> void AddText(const char *what)
    {
        wide[S] = reinterpret_cast<void *>(&Entry<S, std::make_index_sequence<2>>::F);
        on[S] = [this, what](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(name + what + ((a[1] & 0xff) ? "+" : "")));
            return 0u;
        };
    }
};

// The sim's inventory: a list of tokens (tests/ts_inventory.cpp tests the real class).
struct Inventory : cTSInventory {
    InventoryTokenList list;
    bool isFull = false;

    Iterator TokensBegin() override { return list.begin(); }
    Iterator TokensEnd() override { return list.end(); }
    int16_t AddToken(cITSInventoryToken *token) override
    {
        Log("inventory.AddToken(" + X(token->GetGuid()) + "," + X(token->GetFlags()) + "," + X(token->GetObjectId()) + ")");
        if (isFull) return -1;
        difftest::NotCounted quiet;
        list.emplace_back(token);
        return static_cast<int16_t>(list.size() - 1);
    }
    bool PurgeMarkedTokens() override
    {
        Log("inventory.PurgeMarkedTokens");
        difftest::NotCounted quiet;
        const auto isTaken = [](const cRZAutoRefCount<cITSInventoryToken> &token) { return token && token->TestFlags(4); };
        list.erase(std::remove_if(list.begin(), list.end(), isTaken), list.end());
        return true;
    }
};

// The sim: an object with a person's face.
struct Sim : Obj {
    Obj person;
    uint16_t row = 7;
    Inventory *inventory = nullptr;
    std::map<uint32_t, uint16_t> records; // the object a record loads
    int32_t newRecord = 0x12345;
    explicit Sim(const std::string &label) : Obj(label), person(label + ".person")
    {
        faces[cITSPerson::kIid] = &person;
        person.On<57, 0>([this](const uint32_t *) { return Low16(row); });
        person.On<146, 0>([this](const uint32_t *) { return U(inventory); });
        person.On<154, 1>([this](const uint32_t *a) {
            Log(person.name + ".StoreObjectRecords(" + N(static_cast<int32_t>(a[0])) + ")");
            return static_cast<uint32_t>(newRecord);
        });
        person.On<155, 1>([this](const uint32_t *a) {
            Log(person.name + ".LoadFromSimInventory(" + X(a[0]) + ")");
            return Low16(Find(records, a[0]));
        });
        person.On<158, 1>([this](const uint32_t *a) {
            Log(person.name + ".DeleteObjectRecords(" + X(a[0]) + ")");
            return 1u;
        });
    }
};

// ---- a product of the catalogue --------------------------------------------------------------------------------------

// A product and two of the interfaces a product may have. Each has slots of its own and a virtual base table that leads to
// the counted face they share.
struct Product {
    struct Face {
        void **vt;
        const int32_t *bases;
        int32_t offsets[2];
        void *table[36];
        Product *product;
    };
    std::string name;
    Obj unknown;
    Face own, object, fireplace;
    std::map<uint32_t, Face *> interfaces;
    const char *fileName = nullptr, *objectName = nullptr;
    uint32_t claimed = 0; // an interface it says it has, but gives none
    Obj *selector = nullptr;

    explicit Product(const std::string &label) : name(label), unknown(label)
    {
        for (Face *face : {&own, &object, &fireplace}) {
            face->vt = face->table;
            face->bases = face->offsets;
            face->offsets[0] = -4;
            face->offsets[1] = static_cast<int32_t>(U(&unknown) - U(&face->bases));
            face->product = this;
            for (void *&slot : face->table) slot = reinterpret_cast<void *>(&Unasked);
        }
        own.table[33] = reinterpret_cast<void *>(&GetFileName);
        object.table[1] = reinterpret_cast<void *>(&GetSelector);
        fireplace.table[7] = reinterpret_cast<void *>(&GetObjectName);
        interfaces[cITSProduct::kIid] = &own;
        unknown.On<0, 2>([this](const uint32_t *a) {
            Face *const face = Find(interfaces, a[0]);
            Put(a[1], face);
            if (face) ++unknown.refs;
            return Low8(face != nullptr || a[0] == claimed);
        });
    }

    static uint32_t __fastcall Unasked(Face *face, void *)
    {
        std::fprintf(stderr, "invfx: a slot of %s\n", face->product->name.c_str());
        std::abort();
    }
    static const char *__fastcall GetFileName(Face *face, void *) { return face->product->fileName; }
    static uint32_t __fastcall GetSelector(Face *face, void *) { return U(face->product->selector); }
    static const char *__fastcall GetObjectName(Face *face, void *) { return face->product->objectName; }
};

// ---- the windows -----------------------------------------------------------------------------------------------------

// The window of a cell, as the grid's thumbnail script makes it, with the plain thumbnail's controls as well.
struct CellPanel {
    Win window, frame;
    Bitmap picture, plainPicture;
    Button button, plainButton;
    Bitmap enabledMask, disabledMask;
    Buffer enabledImage, disabledImage;
    explicit CellPanel(const std::string &label)
        : window(label, 0x500), frame(label + ".frame", 0xa001), picture(label + ".picture", 0xa002),
          plainPicture(label + ".plainPicture", 2), button(label + ".button", 0xa003), plainButton(label + ".plainButton", 3),
          enabledMask(label + ".enabledMask", 0xa004), disabledMask(label + ".disabledMask", 0xa005),
          enabledImage(label + ".enabledImage", 8, 8), disabledImage(label + ".disabledImage", 8, 8)
    {
        window.children = {&frame, &picture, &plainPicture, &button, &plainButton, &enabledMask, &disabledMask};
        button.window.parent = &window;
        plainButton.window.parent = &window;
        picture.window.width = 40;
        picture.window.height = 30;
        enabledMask.image = &enabledImage;
        disabledMask.image = &disabledImage;
    }
    void Remove(const Obj &control)
    {
        window.children.erase(std::remove(window.children.begin(), window.children.end(), &control), window.children.end());
    }
};

constexpr uint32_t kLampGuid = 0x100, kChairGuid = 0x200, kClothesGuid = 0x1085f757, kPricedGuid = 0x708f26ed;

struct InventoryWorld : World {
    static constexpr uint32_t kPopupScript = 0x49064817, kCellScript = 0x7e110001;
    static constexpr int16_t kSimId = 40;

    Obj messages{"messages"}, simSystem{"simSystem"}, wants{"wants"}, texts{"texts"}, settings{"settings"},
        keyboard{"keyboard"}, rewardsPanel{"rewardsPanel"};
    Obj *wantsObj = &wants, *keyboardObj = &keyboard, *textsObj = &texts;
    Sim sim{"sim"}, otherSim{"otherSim"};
    Inventory items;
    std::map<int32_t, Obj *> byId;
    std::map<std::string, Obj *> byName;
    std::map<std::pair<uint32_t, uint32_t>, Obj *> services;
    uint16_t nextId = 200;
    std::vector<Obj *> persons;
    uint32_t modifiers = 6;

    enum class Pictures { kPackage, kScene, kNone };
    Pictures pictures = Pictures::kPackage;
    bool havePictureService = true, isPathShown = false, isPathSet = true;

    // The rewards panel's window, the grid's in it, and the grid's halves.
    Win root{"root", 1}, grid{"grid", 0x77}, collapsed{"collapsed", 0x1000}, expanded{"expanded", 0x2000};
    Win header0{"header0", 0x1007}, header1{"header1", 0x2007}, thumbs0{"thumbs0", 0x1006}, thumbs1{"thumbs1", 0x2006};
    Win *headerOf[2] = {&header0, &header1}, *thumbsOf[2] = {&thumbs0, &thumbs1};
    Button useButton{"useButton", 0x100a}, expandedButton{"expandedButton", 0x200a};
    Win popup{"popup", 0x600};
    std::vector<std::unique_ptr<CellPanel>> panels;
    std::function<void(CellPanel &)> tweakPanel = [](CellPanel &) {};
    std::vector<std::unique_ptr<Product>> products;
    size_t cellCount = 3;

    explicit InventoryWorld(difftest::Context &ctx) : World(ctx)
    {
        services[{0xa417445e, 0x5a4}] = &winMgr;
        services[{0x0ac1887e, 0x4bb0d269}] = &settings;
        services[{cGZMessageServer::kServiceId, cIGZMessageServer::kIid}] = &messageServer;
        framework.On<5, 3>([this](const uint32_t *a) {
            Obj *const service = Find(services, std::pair<uint32_t, uint32_t>(a[0], a[1]));
            if (service) ++service->refs;
            Put(a[2], service);
            return Low8(service != nullptr);
        });
        // When it is let go shows, so that nothing is sent through a reference already given back.
        messageServer.On<2, 0>([this](const uint32_t *) {
            Log("messageServer released");
            return static_cast<uint32_t>(--messageServer.refs);
        });
        SetUpMessages();
        SetUpWorld();
        SetUpPictures();
        SetUpWindows();

        cells.Set(0x10cc290, &simSystem);
        cells.Set(0x10cc2e4, &winMgr);
        cells.Set(0x10f519c, &messages);
        for (const Obj *object : {&messages, &simSystem, &wants, &texts, &settings, &keyboard, &rewardsPanel, &definitions,
                                  &objects, &messageServer, static_cast<Obj *>(&sim), &sim.person, &otherSim.person})
            watched.push_back(object);
        gLog.clear();
    }

    void SetUpMessages()
    {
        winMgr.On<13, 2>([](const uint32_t *a) {
            const auto *message = reinterpret_cast<const uint32_t *>(a[1]);
            Log("post to " + NameOf(a[0]) + ": " + X(message[0]) + " " + X(message[1]) + " " + X(message[2]) + " " +
                X(message[3]));
            return 0u;
        });
        winMgr.GetObj<39>(keyboardObj);
        keyboard.Get<5>(modifiers);
        messageServer.faces[cIGZMessageServer::kIid] = &messageServer;
        messageServer.On<3, 1>([](const uint32_t *a) {
            const auto *message = reinterpret_cast<const cGZMessage *>(a[0]);
            Log("message " + X(message->mId) + " " + (message->mData1 ? "request" : "0") + " " + X(message->mNumber) + " " +
                X(message->mData3));
            return 1u;
        });
        messageServer.On<5, 2>([](const uint32_t *a) { return Log("notify " + NameOf(a[0]) + " of " + X(a[1])), 1u; });
        messageServer.On<6, 2>([](const uint32_t *a) { return Log("forget " + NameOf(a[0]) + " of " + X(a[1])), 1u; });
        messages.On<3, 1>([](const uint32_t *a) {
            return Log("sent " + X(CallSlot<uint32_t>(reinterpret_cast<void *>(a[0]), 4))), 1u;
        });
        messages.On<4, 2>([](const uint32_t *a) {
            return Log("posted " + X(CallSlot<uint32_t>(reinterpret_cast<void *>(a[0]), 4)) + " " + N(a[1] & 0xff)), 1u;
        });
    }

    void SetUpWorld()
    {
        simSystem.On<20, 0>([](const uint32_t *) { return Log("simulation off"), 0u; });
        simSystem.On<21, 0>([](const uint32_t *) { return Log("simulation on"), 0u; });
        wants.On<36, 1>([](const uint32_t *a) { return Log("wants of " + N(static_cast<int16_t>(a[0]))), 0u; });
        globals.GetObj<4>(wantsObj);
        objects.On<16, 4>([this](const uint32_t *a) {
            Log("CreateObject(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[3]) + ")");
            difftest::NotCounted quiet;
            return Low16(AddObject("new " + NameOf(a[0]), nextId++, reinterpret_cast<Selector *>(a[0])).id);
        });
        objects.On<18, 2>([](const uint32_t *a) {
            return Log("DeleteObjectDeferred(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        objects.On<21, 0>([](const uint32_t *) { return Log("FlushPendingDeletes"), 0u; });
        objects.On<29, 1>([this](const uint32_t *a) { return U(Find(byId, a[0])); });
        objects.On<45, 0>([this](const uint32_t *) { return U(&persons); });
        definitions.On<16, 1>([this](const uint32_t *a) {
            const auto found = byName.find(reinterpret_cast<const char *>(a[0]));
            return found != byName.end() ? U(found->second) : 0u;
        });
        persist.On<5, 5>([this](const uint32_t *a) {
            const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
            Log("persist.Get(" + X(key[0]) + "," + X(key[1]) + "," + X(key[2]) + "," + X(key[3]) + "," + X(a[1]) + "," +
                N(a[3]) + "," + N(a[4]) + ")");
            Put(a[2], textsObj);
            if (textsObj) ++textsObj->refs;
            return Low8(textsObj != nullptr);
        });
        texts.On<7, 3>([](const uint32_t *a) {
            const std::string text = "text " + N(static_cast<int32_t>(a[1])) + " in " + N(static_cast<int32_t>(a[2]));
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(a[1] == 2 ? text : text + " <%s|%s|%s>"));
            return 1u;
        });
        settings.On<9, 2>([this](const uint32_t *a) {
            const auto &key = *reinterpret_cast<const GZServiceString *>(a[0]);
            if (std::strcmp(key.c_str(), "showObjectPath") != 0) Log("setting " + std::string(key.c_str()));
            reinterpret_cast<gz::AnyBoolean *>(a[1])->mValue = isPathShown;
            return Low8(isPathSet);
        });
        rewardsPanel.On<6, 0>([](const uint32_t *) { return Log("RefreshModeControls"), 0u; });

        sim.inventory = &items;
        items.AddRef();
        otherSim.row = 0xfff8;
        byId[kSimId] = &sim;
        persons = {&sim.person, nullptr, &otherSim.person};
    }

    void SetUpPictures()
    {
        uiServices.On<4, 0>([this](const uint32_t *) { return havePictureService ? U(&thumbnails) : 0u; });
        thumbnails.On<37, 5>([this](const uint32_t *a) {
            Log("scene picture(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + ")");
            return Picture(pictures != Pictures::kNone, "scene of " + NameOf(a[0]), a[1], a[2], a[3], a[4]);
        });
        thumbnails.On<40, 6>([this](const uint32_t *a) {
            const std::string product = reinterpret_cast<Product::Face *>(a[0])->product->name;
            Log("product picture(" + product + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + ")");
            return Picture(pictures != Pictures::kNone, "picture of " + product, a[1], a[2], a[3], a[4]);
        });
        thumbnails.On<59, 6>([this](const uint32_t *a) {
            const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
            Log("package picture(" + X(key[0]) + "," + X(key[1]) + "," + X(key[2]) + "," + X(key[3]) + "," + N(a[1]) + "," +
                N(a[2]) + "," + N(a[5] & 0xff) + ")");
            return Picture(pictures == Pictures::kPackage, "picture in " + X(key[1]), a[1], a[2], a[3], a[4]);
        });
    }
    uint32_t Picture(bool found, const std::string &label, uint32_t width, uint32_t height, uint32_t iid, uint32_t out)
    {
        if (!found) return Put(out, nullptr), Low8(false);
        Buffer &picture = Make<Buffer>(label, width, height);
        picture.faces[1] = &picture;
        return picture.Query(iid, out) ? Low8(true) : Low8(false);
    }

    void SetUpWindows()
    {
        for (Win *window : {&root, &grid, &main, &collapsed, &expanded, &header0, &header1, &thumbs0, &thumbs1, &popup})
            AddWindow(*window);
        AddControl(useButton);
        AddControl(expandedButton);
        grid.parent = &root;
        root.flags = grid.flags = 1;
        grid.children = {&collapsed, &expanded};
        collapsed.children = {&useButton};
        expanded.children = {&expandedButton};
        header0.screen[3] = 71, header1.screen[3] = 72;
        thumbs0.screen[0] = 11, thumbs1.screen[0] = 12;
        thumbs0.width = 301, thumbs1.width = 302;
        makePanel = [this] { return &AddPanel().window; };
        popup.parent = &main;
        scripts[kPopupScript] = &popup;
    }
    void AddWindow(Win &window)
    {
        watched.push_back(&window);
        window.faces[cIGZMessageTarget::kIid] = &window;
        window.GetObj<6>(winMgrService);
        window.On<21, 1>([&window](const uint32_t *a) {
            Log(window.name + ".DestroyWindow(" + NameOf(a[0]) + ")");
            CallSlot<uint32_t>(reinterpret_cast<void *>(a[0]), 5); // its procedure is told
            return 1u;
        });
    }
    void AddControl(Control &control)
    {
        watched.push_back(&control);
        AddWindow(control.window);
    }
    CellPanel &AddPanel()
    {
        difftest::NotCounted quiet;
        panels.push_back(std::make_unique<CellPanel>("cell" + Count(panels.size())));
        CellPanel &panel = *panels.back();
        AddWindow(panel.window);
        AddWindow(panel.frame);
        for (Bitmap *bitmap : {&panel.picture, &panel.plainPicture, &panel.enabledMask, &panel.disabledMask}) AddControl(*bitmap);
        for (Button *button : {&panel.button, &panel.plainButton}) AddControl(*button);
        watched.push_back(&panel.enabledImage);
        watched.push_back(&panel.disabledImage);
        panel.window.parent = &grid;
        tweakPanel(panel);
        return panel;
    }

    // ---- what there is to carry ----
    Selector &AddKind(uint32_t guid, const std::string &label, uint32_t group)
    {
        Selector &kind = Make<Selector>(label, guid);
        kind.group = group;
        kind.definition.fields[9] = 4;
        kind.file = &Make<FileRef>(label + ".file", group + 0x100, "C:\\Mods+" + label + "+part.package");
        records[guid] = &kind;
        byName[label] = &kind;
        return kind;
    }
    Selector &Kind(uint32_t guid) { return *static_cast<Selector *>(records.at(guid)); }
    Item &AddObject(const std::string &label, uint16_t id, Selector *kind)
    {
        Item &item = Make<Item>(label, id, kind);
        watched.push_back(&item.behavior);
        watched.push_back(&item.treeSim);
        byId[static_cast<int16_t>(id)] = &item;
        return item;
    }
    Item &ObjectWithId(int32_t id) { return *static_cast<Item *>(byId.at(id)); }
    Product &AddProduct(const std::string &label)
    {
        difftest::NotCounted quiet;
        products.push_back(std::make_unique<Product>(label));
        watched.push_back(&products.back()->unknown);
        return *products.back();
    }
    cITSInventoryToken *AddItem(uint32_t guid, uint16_t flags, uint32_t record, std::vector<int16_t> properties = {})
    {
        difftest::NotCounted quiet;
        cITSInventoryToken *const token = cTSInventoryToken::Create();
        items.list.emplace_back(token);
        token->SetGuid(guid);
        token->SetFlags(flags);
        token->SetObjectId(record);
        for (int16_t value : properties) token->AddProperty(value);
        return token;
    }
    // A lamp with records, a chair without, clothes and a priced thing, a chair whose records are gone and the lamp again;
    // among them tokens that are not shown.
    void Furnish()
    {
        AddKind(kLampGuid, "lampKind", 0x51);
        AddKind(kChairGuid, "chairKind", 0x52);
        AddKind(kClothesGuid, "clothesKind", 0x53);
        AddKind(kPricedGuid, "pricedKind", 0x54);
        AddObject("lamp", 101, &Kind(kLampGuid)).price = 70;
        sim.records[0x2001] = 101;
        AddItem(kLampGuid, 1, 0x2001);
        AddItem(kLampGuid, 3, 0x2002);
        AddItem(kLampGuid, 5, 0x2003);
        AddItem(kLampGuid, 0, 0x2004);
        {
            difftest::NotCounted quiet;
            items.list.emplace_back(nullptr);
        }
        AddItem(kChairGuid, 1, 0);
        std::vector<int16_t> clothes(13 + 16, 1);
        clothes[1] = 2, clothes[2] = 345, clothes[10] = 4;
        AddItem(kClothesGuid, 9, 0, clothes);
        AddItem(kPricedGuid, 1, 0, {0, 0, 99});
        AddItem(kChairGuid, 1, 0x2005);
        AddItem(kLampGuid, 1, 0x2001);
    }
    void TakeEverythingOut()
    {
        difftest::NotCounted quiet;
        InventoryTokenList().swap(items.list);
    }
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

constexpr uint32_t kNoItem = 0xffffffff;

inline InventoryWorld &Here() { return *static_cast<InventoryWorld *>(gWorld); }

// cTSWinProcGrid has tests of its own (tests/ui_win_proc_grid_popup.cpp). These stand in for its larger bodies on both
// sides and do what counts for a grid on top of it: keep the window, make the cells, fill a page of them.
inline void __fastcall StandUpdateLayout(cITSWinProcGrid *face, void *)
{
    auto *const grid = static_cast<cTSWinProcGrid *>(face);
    Log("grid.UpdateLayout for " + Count(CallSlot<uint32_t>(grid, 25)));
    while (grid->mCells.size() < Here().cellCount) {
        cTSWinProcGrid::GridCell cell;
        const bool made = CallSlot<bool>(grid, 28, grid->mWindow.Get(), &cell);
        Log("cell " + Count(grid->mCells.size()) + ": " + N(made) + " " + NameOf(U(cell.mWindow.Get())) +
            N(static_cast<bool>(cell.mWinProc)));
        if (!made) break;
        // The original's constructor leaves a new thumbnail's item unset (0x667b05 sets the fields after it).
        cRZAutoRefCount<cTSWinProcInventoryThumbnail> thumbnail;
        if (cell.mWinProc->QueryInterface(cTSWinProcInventoryThumbnail::kIID, thumbnail.AsPPVoid()))
            thumbnail->SetItemIndex(kNoItem);
        grid->mCells.push_back(cell);
    }
    grid->mVisibleCellCount = static_cast<uint32_t>(grid->mCells.size());
    CallSlot<void>(grid, 26, grid->mCurrentPage);
}
inline void __fastcall StandSetPage(cTSWinProcGrid *grid, void *, uint32_t page)
{
    Log("grid.SetPage(" + N(static_cast<int32_t>(page)) + ")");
    grid->mCurrentPage = page;
    uint32_t item = page * grid->mVisibleCellCount;
    const uint32_t count = CallSlot<uint32_t>(grid, 25);
    for (cTSWinProcGrid::GridCell &cell : grid->mCells) {
        const bool filled = item < count && CallSlot<bool>(grid, 27, &cell, item);
        Log("item " + N(static_cast<int32_t>(item)) + ": " + N(filled));
        if (filled) {
            grid->SyncCellSelection(&cell);
        } else {
            CallSlot<void>(grid, 35, &cell);
        }
        ++item;
    }
}
inline bool __fastcall StandGridAttached(cTSWinProcGrid *grid, void *, ifaces::cIGZWin *window, WindowMessage *)
{
    Log("grid attached to " + NameOf(U(window)) + ", flags " + X(grid->mFlags));
    grid->mWindow = window;
    if (!window) return false;
    grid->mThumbnailScriptId = InventoryWorld::kCellScript;
    for (int i = 0; i < 2; ++i) {
        grid->mHeaderWin[i] = reinterpret_cast<ifaces::cIGZWin *>(Here().headerOf[i]);
        grid->mThumbArea[i] = reinterpret_cast<ifaces::cIGZWin *>(Here().thumbsOf[i]);
    }
    return true;
}
inline bool __fastcall StandGridDetached(cTSWinProcGrid *grid, void *, ifaces::cIGZWin *window, WindowMessage *)
{
    Log("grid detached from " + NameOf(U(window)) + " with " + Count(CallSlot<uint32_t>(grid, 25)));
    for (cTSWinProcGrid::GridCell &cell : grid->mCells) {
        if (cell.mWinProc) CallSlot<bool>(cell.mWinProc.Get(), 7, cell.mWindow.Get(), static_cast<void *>(nullptr));
    }
    std::vector<cTSWinProcGrid::GridCell>().swap(grid->mCells);
    for (int i = 0; i < 2; ++i) grid->mHeaderWin[i] = nullptr, grid->mThumbArea[i] = nullptr;
    grid->mWindow = nullptr;
    return true;
}
inline void __fastcall StandPopupLayout(cTSWinProcPopup *popup, void *)
{
    Log("popup.UpdateLayout at " + N(popup->mAnchorX) + "," + N(popup->mAnchorY) + "," +
        N(static_cast<int32_t>(popup->mAnchorWidth)));
}

inline bool __cdecl StandConvertToGray(cIGZBuffer *image, float red, float green, float blue)
{
    Log("ConvertToGray(" + NameOf(U(image)) + "," + std::to_string(red) + "," + std::to_string(green) + "," +
        std::to_string(blue) + ")");
    return true;
}
inline cRZString *__cdecl StandMakeMoneyString(int32_t amount)
{
    difftest::NotCounted quiet;
    static cRZString text;
    text.mString = "$" + N(amount);
    return &text;
}

// The COM: it makes inventory tokens and empty images.
inline cIGZCOM *__cdecl StandCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        if (a[0] != cGZBuffer::kClassId) return CallSlot<bool>(StandTokenCOM(), 3, a[0], a[1], a[2]);
        Buffer &blank = gWorld->Make<Buffer>("blank", 0u, 0u);
        blank.On<3, 4>([&blank](const uint32_t *init) {
            Log("blank.Init(" + N(init[0]) + "," + N(init[1]) + "," + N(init[2]) + "," + N(init[3]) + ")");
            return 1u;
        });
        blank.faces[1] = &blank;
        return blank.Query(a[1], a[2]);
    });
    return com.As<cIGZCOM>();
}

template <class M> void *GridBody(M member)
{
    return shape::VirtualMemberCode(member, static_cast<void *const *>(const_cast<void *>(cTSWinProcGrid::OwnVTable())));
}

struct InventoryStands : Stands {
    shape::StandIn imageCOM{0x1ae18d, &GZCOM, &StandCOM};
    shape::StandIn gray{0x742865, &ui_image::ConvertToGray, &StandConvertToGray};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMakeMoneyString};
    shape::StandIn layout{0x747151,
                          shape::VirtualMemberCode(&cTSWinProcGrid::UpdateLayout, static_cast<void *const *>(const_cast<void *>(
                                                                                      cTSWinProcGrid::OwnGridVTable()))),
                          &StandUpdateLayout};
    shape::StandIn page{0x7479f0, GridBody(&cTSWinProcGrid::SetPage), &StandSetPage};
    shape::StandIn attached{0x74892f, GridBody(&cTSWinProcGrid::OnGenMessage5), &StandGridAttached};
    shape::StandIn detached{0x748c31, GridBody(&cTSWinProcGrid::OnGenMessage6), &StandGridDetached};
    shape::StandIn popupLayout{0x74904d,
                               shape::VirtualMemberCode(&cTSWinProcPopup::UpdateLayout, static_cast<void *const *>(
                                                            const_cast<void *>(cTSWinProcPopup::OwnVTable()))),
                               &StandPopupLayout};
};

} // namespace invfx
