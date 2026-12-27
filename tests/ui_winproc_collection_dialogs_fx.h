#pragma once
// The world of the dialogs about the player's collections (tests/ui_winproc_collection_dialog.cpp,
// tests/ui_winproc_select_collection_dialog.cpp, tests/ui_winproc_sort_dialogs.cpp): the inventory panel's
// (tests/ui_inventory_fx.h), whose stand-ins for the larger bodies of cTSWinProcGrid this shares, with collections, the
// service that keeps them, their products, and the dialogs' window with its controls.
//
// The logs hold the calls with an effect, not how often or in which order a getter is asked.
#include "code_patch.h"
#include "ui_inventory_routes.h"

#include "cas/CollectionNames.h"
#include "cas/cTSBinCatalog.h"
#include "fuzz_helpers.h"
#include "gz/cGZPersistResourceManager.h"
#include "ui/cITSWinProcRequiredText.h"
#include "ui/cTSUICollectionsSupport.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcCatalogThumbnail.h"
#include "ui/cTSWinProcCollectionThumbnail.h"
#include "ui/cTSWinProcRequiredText.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace colldlg {

using namespace invfx;

constexpr uint32_t kButtonClicked = 0x287259f6;
constexpr uint32_t kAcceptCommand = 0xa2, kCancelCommand = 0xa1;

struct KeyWords { // a cGZPersistResourceKey, a BinKey or a CollectionItemId
    uint32_t words[4];
};
inline std::string KeyText(const void *key)
{
    KeyWords value;
    std::memcpy(&value, key, sizeof value);
    return X(value.words[0]) + "/" + X(value.words[1]) + "/" + X(value.words[2]) + "/" + X(value.words[3]);
}
inline const void *At(uint32_t address) { return reinterpret_cast<const void *>(address); }

// A collection.
struct Bin : Obj {
    uint32_t type;
    KeyWords key, icon;
    bool hasName = true;
    Bin(const std::string &label, uint32_t itsType, uint32_t instance)
        : Obj(label), type(itsType), key{{0x6c4f359d, 0x10, instance, 1}}, icon{{0x856ddbac, 0x20, instance, 2}}
    {
        On<3, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, sizeof key);
            return a[0];
        });
        Get<12>(type);
        On<14, 0>([this](const uint32_t *) { return U(&icon); });
    }
};

// An item of a collection, and the product it stands for: none when the catalogue has it no more.
struct Fragment : Obj {
    KeyWords item;
    Product *product;
    Fragment(const std::string &label, uint32_t id, Product *itsProduct)
        : Obj(label), item{{0x69da3f9f, 0, id, 0}}, product(itsProduct)
    {
        On<21, 0>([this](const uint32_t *) { return U(&item); });
    }
};

struct DialogParts {
    InventoryWorld &world;
    static inline DialogParts *sParts = nullptr;

    Obj support{"support"}, messageServer2{"messageServer2"};
    Obj *supportObj = &support, *toolbarObj;
    Win window{"window", 0x900}, owner{"owner", 0x901};
    Obj text{"text"}, textProc{"textProc"}; // the window procedure of a field that has to be filled in
    int32_t panelMode = 0;
    uint32_t answer = 1; // what the modal run ends with
    bool hasTextClass = true, hasBlank = true, blankInits = true, resamples = true, initsCollections = true;
    bool hasText = true;
    std::string fieldText = "field text";
    uint32_t iconCount = 5;
    std::vector<uint32_t> missingIcons;
    std::vector<Bin *> bins;
    std::vector<Fragment *> fragments;
    // The list the support keeps of a collection's items.
    std::unique_ptr<nTSCASCore::BinList> items;
    bool hasItems = true;

    explicit DialogParts(InventoryWorld &itsWorld) : world(itsWorld), toolbarObj(&itsWorld.toolbar)
    {
        sParts = this;
        world.uiServices.GetObj<9>(supportObj);
        world.services[{0x0bd09b0b, 0xebd09b07}] = &world.uiServices;
        world.services[{0x4fa845b, 0x652294c7}] = &messageServer2;
        world.toolbar.Get<23>(panelMode);
        world.winMgr.On<42, 1>([this](const uint32_t *a) {
            Log("runs " + NameOf(a[0]));
            world.modal();
            return answer;
        });
        for (const Obj *object : {&support, &messageServer2, &text, &textProc}) world.watched.push_back(object);
        SetUpSupport();
        SetUpText();
        for (Win *win : {&window, &owner}) world.AddWindow(*win);
        window.parent = &owner;
        window.width = 300, window.height = 201;
        AddPlacement(window);
        world.tweakPanel = [this](CellPanel &panel) {
            Button &button = world.Make<Button>(panel.window.name + ".button1", 1u);
            world.AddControl(button);
            button.window.parent = &panel.window;
            panel.window.children.push_back(&button);
        };
    }
    ~DialogParts() { sParts = nullptr; }

    static void AddPlacement(Win &win)
    {
        win.On<70, 4>([&win](const uint32_t *a) {
            Log(win.name + ".PlaceRelativeTo(" + NameOf(a[0]) + "," + X(a[1]) + "," + N(static_cast<int32_t>(a[2])) + "," +
                N(static_cast<int32_t>(a[3])) + ")");
            return 0u;
        });
    }
    Win &AddChild(const std::string &label, uint32_t id)
    {
        Win &child = world.Make<Win>(label, id);
        world.AddWindow(child);
        child.parent = &window;
        window.children.push_back(&child);
        return child;
    }
    Button &AddButton(const std::string &label, uint32_t id)
    {
        Button &button = world.Make<Button>(label, id);
        button.Get<10>(button.isOn);
        world.AddControl(button);
        button.window.parent = &window;
        window.children.push_back(&button);
        return button;
    }
    void RemoveChild(uint32_t id)
    {
        std::erase_if(window.children, [id](const Obj *child) { return child->win->id == id; });
    }

    // ---- the collections ----
    Bin &AddBin(const std::string &label, uint32_t type)
    {
        Bin &bin = world.Make<Bin>(label, type, static_cast<uint32_t>(bins.size()) + 0x100);
        bins.push_back(&bin);
        return bin;
    }
    Fragment &AddItem(const std::string &label, bool isInCatalogue = true)
    {
        Product *const product = isInCatalogue ? &world.AddProduct(label + "Product") : nullptr;
        if (product) {
            product->objectName = product->name.c_str();
            product->own.table[18] = reinterpret_cast<void *>(&Product::GetObjectName);
        }
        Fragment &fragment = world.Make<Fragment>(label, static_cast<uint32_t>(fragments.size()) + 0x700, product);
        fragments.push_back(&fragment);
        return fragment;
    }
    void SetUpSupport()
    {
        support.On<3, 0>([this](const uint32_t *) { return Log("InitCollections"), initsCollections; });
        support.Get<4>(iconCount);
        support.On<5, 1>([this](const uint32_t *a) {
            if (std::ranges::find(missingIcons, a[0]) != missingIcons.end()) return 0u;
            return U(&world.Make<Buffer>("icon" + N(static_cast<int32_t>(a[0])), 64u, 64u));
        });
        support.On<6, 2>([this](const uint32_t *a) {
            Log("key of icon " + N(static_cast<int32_t>(a[0])));
            if (a[0] >= iconCount) return false;
            const KeyWords key{{0x856ddbac, 0x77, a[0], 9}};
            std::memcpy(reinterpret_cast<void *>(a[1]), &key, sizeof key);
            return true;
        });
        support.On<7, 3>([this](const uint32_t *a) {
            auto &out = *reinterpret_cast<nTSCASCore::BinList *>(a[0]);
            Log("list for " + NameOf(a[1]) + ", renumber " + N(a[2] & 0xff) + ", over " + Count(out.size()));
            for (Bin *bin : bins) out.push_back(nTSCASCore::BinRef(bin ? bin->As<cIGZUnknown>() : nullptr));
            return !out.empty();
        });
        support.On<9, 1>([this](const uint32_t *a) {
            Log("items of " + NameOf(a[0]));
            if (!hasItems) return 0u;
            difftest::NotCounted quiet;
            if (!items) {
                items = std::make_unique<nTSCASCore::BinList>();
                for (Fragment *fragment : fragments)
                    items->push_back(nTSCASCore::BinRef(fragment ? fragment->As<cIGZUnknown>() : nullptr));
            }
            return U(items.get());
        });
        support.On<11, 3>([this](const uint32_t *a) {
            Log("move item " + N(static_cast<int32_t>(a[0])) + " " + N(static_cast<int32_t>(a[1])) + " of " + KeyText(At(a[2])));
            return Move(*items, a[0], a[1]);
        });
        support.On<21, 3>([](const uint32_t *a) {
            Log("move collection " + N(static_cast<int32_t>(a[0])) + " " + N(static_cast<int32_t>(a[1])));
            return Move(*reinterpret_cast<nTSCASCore::BinList *>(a[2]), a[0], a[1]);
        });
        support.On<23, 1>([this](const uint32_t *a) {
            Log("find " + KeyText(At(a[0])));
            for (Fragment *fragment : fragments)
                if (fragment && std::memcmp(&fragment->item, At(a[0]), sizeof(KeyWords)) == 0)
                    return fragment->product ? U(&fragment->product->own) : 0u;
            Log("no item " + KeyText(At(a[0])));
            return 0u;
        });
    }
    // The item's new index: `index` when it can't go there.
    static uint32_t Move(nTSCASCore::BinList &list, uint32_t index, uint32_t direction)
    {
        const uint32_t count = static_cast<uint32_t>(list.size());
        if (index >= count) return index;
        const uint32_t to = direction == 0 ? index - 1 : direction == 1 ? index + 1 : direction == 2 ? 0 : count - 1;
        if (to >= count) return index;
        const auto from = list.begin() + index, place = list.begin() + to;
        if (to < index) std::rotate(place, from, from + 1);
        else std::rotate(from, from + 1, place + 1);
        return to;
    }

    // ---- the text field ----
    void SetUpText()
    {
        text.faces[cITSWinProcRequiredText::kIid] = &text;
        text.On<4, 0>([](const uint32_t *) { return Log("text.ShowHint"), 0u; });
        text.On<5, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(fieldText));
            return 0u;
        });
        text.On<6, 1>([this](const uint32_t *a) {
            Log("text.SetText(" + std::string(Text(a[0])) + ")");
            difftest::NotCounted quiet;
            fieldText = Text(a[0]);
            hasText = !fieldText.empty();
            return 0u;
        });
        text.Get<8>(hasText);
        text.On<9, 1>([](const uint32_t *a) { return Log("text.SetTarget(" + NameOf(a[0]) + ")"), 0u; });
        text.On<10, 0>([](const uint32_t *) { return Log("text.TakeFocus"), 0u; });
        text.On<11, 0>([this](const uint32_t *) { return U(&textProc); });
        textProc.On<6, 2>([](const uint32_t *a) { return Log("text attached to " + NameOf(a[0])), true; });
        textProc.On<7, 2>([](const uint32_t *a) { return Log("text detached from " + NameOf(a[0])), true; });
    }
};

inline DialogParts &Parts() { return *DialogParts::sParts; }

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline cIGZCOM *__cdecl StandDialogCOM()
{
    static Obj com("dialogCom");
    com.On<3, 3>([](const uint32_t *a) {
        DialogParts &parts = Parts();
        if (a[0] == cTSWinProcRequiredText::kClassId) {
            if (parts.hasTextClass) return parts.text.Query(a[1], a[2]);
            return Put(a[2], nullptr), false;
        }
        if (a[0] != cGZBuffer::kClassId) return CallSlot<bool>(StandCOM(), 3, a[0], a[1], a[2]);
        if (!parts.hasBlank) return Put(a[2], nullptr), false;
        Buffer &blank = gWorld->Make<Buffer>("blank", 0u, 0u);
        blank.On<3, 4>([&parts](const uint32_t *init) {
            Log("blank.Init(" + N(init[0]) + "," + N(init[1]) + "," + N(init[2]) + "," + N(init[3]) + ")");
            return parts.blankInits;
        });
        return blank.Query(a[1], a[2]);
    });
    return com.As<cIGZCOM>();
}
inline bool __cdecl StandResample(cIGZBuffer *target, cIGZBuffer *source, uint8_t zeroTransparent)
{
    Log("ResampleBuffer(" + NameOf(U(target)) + "," + NameOf(U(source)) + "," + N(zeroTransparent) + ")");
    return Parts().resamples;
}
inline bool __cdecl StandCollectionName(nTSCASCore::cITSBinInfo *collection, cIGZString *name)
{
    const Bin &bin = *reinterpret_cast<Bin *>(collection);
    if (bin.hasName) name->Copy(cRZString("name of " + bin.name));
    return bin.hasName;
}

// The cells of the dialogs' grids have tests of their own: here they keep their window and say what they are given.
inline bool __fastcall StandCellAttached(cTSWinProcGridThumbnail *cell, void *, ifaces::cIGZWin *window, WindowMessage *)
{
    Log("cell attached to " + NameOf(U(window)));
    cell->mWindow = window;
    return window != nullptr;
}
inline bool __fastcall StandSetProduct(cTSWinProcCatalogThumbnail *cell, void *, cITSProduct *product, uint32_t index,
                                       bool available)
{
    Log("cell shows " + (product ? reinterpret_cast<Product::Face *>(product)->product->name : "none") + " as " +
        N(static_cast<int32_t>(index)) + ", available " + N(available));
    cell->mItemIndex = index;
    return true;
}
inline void __fastcall StandSetCollection(cTSWinProcCollectionThumbnail *cell, void *, nTSCASCore::cITSBinInfo *collection,
                                          uint32_t index)
{
    Log("cell shows " + NameOf(U(collection)) + " as " + N(static_cast<int32_t>(index)));
    cell->mIndex = index;
}
// The grid's, which writes over the script it was given.
inline bool __fastcall StandScriptedGridAttached(cTSWinProcGrid *grid, void *edx, ifaces::cIGZWin *window,
                                                 WindowMessage *message)
{
    Log("the grid's script " + X(grid->mThumbnailScriptId));
    return StandGridAttached(grid, edx, window, message);
}

template <class T, class M> void *BodyOf(M member)
{
    return shape::VirtualMemberCode(member, static_cast<void *const *>(const_cast<void *>(T::OwnVTable())));
}

struct DialogStands : InventoryStands {
    shape::StandIn dialogCOM{0x1ae18d, &GZCOM, &StandDialogCOM};
    shape::StandIn resample{0x74437e, &ui_image::ResampleBuffer, &StandResample};
    shape::StandIn collectionName{0xb60b80, &nTSCASCore::GetCollectionName, &StandCollectionName};
    shape::StandIn productCell{0x7ce9c3, BodyOf<cTSWinProcCatalogThumbnail>(&cTSWinProcCatalogThumbnail::OnGenMessage5),
                               &StandCellAttached};
    shape::StandIn setProduct{0x7ce733, &cTSWinProcCatalogThumbnail::SetProduct, &StandSetProduct};
    shape::StandIn collectionCell{
        0x7d43d1, BodyOf<cTSWinProcCollectionThumbnail>(&cTSWinProcCollectionThumbnail::OnGenMessage5), &StandCellAttached};
    shape::StandIn setCollection{0x7d4392, &cTSWinProcCollectionThumbnail::SetCollection, &StandSetCollection};
    shape::StandIn scriptedGrid{0x74892f, GridBody(&cTSWinProcGrid::OnGenMessage5), &StandScriptedGridAttached};
};

// ---- running a scenario ----------------------------------------------------------------------------------------------

using Build = std::function<void(DialogParts &)>;
const Build kPlain = [](DialogParts &) {};

template <class T, class Scenario>
void CompareDialogs(difftest::Context &ctx, const std::string &what, const std::string &expected, const Build &build,
                    Scenario scenario)
{
    std::unique_ptr<DialogParts> parts;
    CompareRoutes<T>(
        ctx, what, expected,
        [&](InventoryWorld &world) {
            difftest::NotCounted quiet;
            parts.reset();
            parts = std::make_unique<DialogParts>(world);
            build(*parts);
        },
        [&](Tested<T> &subject, InventoryWorld &) {
            scenario(subject, *parts);
            difftest::NotCounted quiet;
            parts->items.reset(); // it holds objects of the world
        });
}

template <class T> void Attach(Tested<T> &dialog, Win *window)
{
    Log("attached " + N(dialog.template Call<bool>(6, window, static_cast<void *>(nullptr))));
}
template <class T> void Detach(Tested<T> &dialog, Win *window)
{
    gLogReleases = true;
    Log("detached " + N(dialog.template Call<bool>(7, window, static_cast<void *>(nullptr))));
    gLogReleases = false;
}
// A message to one of the dialog's slots.
template <class T>
void Tell(Tested<T> &dialog, unsigned slot, Win *window, uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
{
    WindowMessage message = Message(id, param1, param2);
    Log("-- " + X(id) + " " + X(param1) + "," + X(param2));
    Log("answer " + N(dialog.template Call<bool>(slot, window, &message)));
}

} // namespace colldlg
