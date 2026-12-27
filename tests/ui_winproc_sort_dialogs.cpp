// Differential tests for the dialogs in which the player orders the collections or the products of one:
//   - cTSWinProcSortDialog            (0x50 bytes, vtable 0xe02e5c), their base, through the two dialogs
//   - cTSWinProcProductSortDialog     (0x78 bytes, vtable 0xe0010c, +0x50 0xe001ac)
//   - cTSWinProcCollectionsSortDialog (0x78 bytes, vtable 0xe001f8, +0x50 0xe00298)
//   - cTSWinProcProductGrid           (0x164 bytes, vtable 0xe02d64, +8 0xe02e24, +0xc 0xe02e38), the first one's grid
//   - cTSWinProcCollectionsGrid       (0x168 bytes, vtable 0xe02f00, +8 0xe02fbc, +0xc 0xe02fd0), the second one's
//
// The world is tests/ui_winproc_collection_dialogs_fx.h.
//
// Narrowings:
//   - 0x7d9186: not run without the window for the item's name: with no name to show the original reads through it
//     unchecked, at 0x7d91e5.
//   - 0x7baf90: what LoadWindows answers is not compared: the original leaves al as it is (0x7bb053), and its only caller
//     does not read it (0x7baa9f).
//   - 0x7bb4d4: the same (0x7bb586).
#include "ui_winproc_collection_dialogs_fx.h"
#include "vt_pairs.h"

#include "ui/cTSWinProcCollectionsGrid.h"
#include "ui/cTSWinProcCollectionsSortDialog.h"
#include "ui/cTSWinProcProductGrid.h"
#include "ui/cTSWinProcProductSortDialog.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include <windows.h> // VK_

using Sort = cTSWinProcSortDialog;
using ProductSort = cTSWinProcProductSortDialog;
using CollectionsSort = cTSWinProcCollectionsSortDialog;
using ProductGrid = cTSWinProcProductGrid;
using CollectionsGrid = cTSWinProcCollectionsGrid;

namespace invfx {

template <> const Facts &FactsFor<ProductSort>()
{
    static const Facts facts{ProductSort::kSize, 0x7bac31, 0x7bac87, false, &cTSWinProcProductSortDialog_Constructor,
                             {{0, ProductSort::kOriginalVTable, 39}, {0x50, ProductSort::kOriginalFaceVTable, 5}}};
    return facts;
}
template <> const Facts &FactsFor<CollectionsSort>()
{
    static const Facts facts{CollectionsSort::kSize, 0x7bb274, 0x7bb2ca, false, &cTSWinProcCollectionsSortDialog_Constructor,
                             {{0, CollectionsSort::kOriginalVTable, 39}, {0x50, CollectionsSort::kOriginalFaceVTable, 8}}};
    return facts;
}
template <> const Facts &FactsFor<ProductGrid>()
{
    static const Facts facts{ProductGrid::kSize, 0x7d8c50, 0x7d8c9e, false, nullptr,
                             {{0, ProductGrid::kOriginalVTable, 47},
                              {8, ProductGrid::kOriginalGridVTable, 4},
                              {0xc, ProductGrid::kOriginalMsgTargetVTable, 4}}};
    return facts;
}
template <> const Facts &FactsFor<CollectionsGrid>()
{
    static const Facts facts{CollectionsGrid::kSize, 0x7d9422, 0x7d9456, false, nullptr,
                             {{0, CollectionsGrid::kOriginalVTable, 46},
                              {8, CollectionsGrid::kOriginalGridVTable, 4},
                              {0xc, CollectionsGrid::kOriginalMsgTargetVTable, 4}}};
    return facts;
}

} // namespace invfx

using namespace colldlg;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSortDialog+0", Sort::kOriginalVTable, &Sort::OwnVTable},
    {"cTSWinProcProductSortDialog+0", ProductSort::kOriginalVTable, &ProductSort::OwnVTable},
    {"cTSWinProcProductSortDialog+80", ProductSort::kOriginalFaceVTable, &ProductSort::OwnFaceVTable},
    {"cTSWinProcCollectionsSortDialog+0", CollectionsSort::kOriginalVTable, &CollectionsSort::OwnVTable},
    {"cTSWinProcCollectionsSortDialog+80", CollectionsSort::kOriginalFaceVTable, &CollectionsSort::OwnFaceVTable},
    {"cTSWinProcProductGrid+0", ProductGrid::kOriginalVTable, &ProductGrid::OwnVTable},
    {"cTSWinProcProductGrid+8", ProductGrid::kOriginalGridVTable, &ProductGrid::OwnGridVTable},
    {"cTSWinProcProductGrid+12", ProductGrid::kOriginalMsgTargetVTable, &ProductGrid::OwnMsgTargetVTable},
    {"cTSWinProcCollectionsGrid+0", CollectionsGrid::kOriginalVTable, &CollectionsGrid::OwnVTable},
    {"cTSWinProcCollectionsGrid+8", CollectionsGrid::kOriginalGridVTable, &CollectionsGrid::OwnGridVTable},
    {"cTSWinProcCollectionsGrid+12", CollectionsGrid::kOriginalMsgTargetVTable, &CollectionsGrid::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFace = 0x50;
constexpr uint32_t kNone = UINT32_MAX;
constexpr uint32_t kObjects = 0x100;
constexpr uint32_t kPanel = 0x55;

// ---- the dialog's window ---------------------------------------------------------------------------------------------

struct Caption : Win {
    cRZString text;
    Caption(const std::string &label, uint32_t id, const char *itsText) : Win(label, id), text(itsText)
    {
        On<89, 0>([this](const uint32_t *) { return U(&text); });
    }
};
// One level down, so that a search that stays on the window's own children finds none.
void AddControls(DialogParts &parts)
{
    InventoryWorld &world = parts.world;
    Win &panel = parts.AddChild("panel", kPanel);
    const auto put = [&](Win &win) {
        world.AddWindow(win);
        win.parent = &panel;
        panel.children.push_back(&win);
    };
    put(world.Make<Caption>("productsTitle", static_cast<uint32_t>(Sort::kProductsTitle), "Products of"));
    for (const auto &[label, id] : std::initializer_list<std::pair<const char *, uint32_t>>{
             {"collectionsTitle", Sort::kCollectionsTitle},
             {"itemName", Sort::kItemName},
             {"back", Sort::kBackButton},
             {"on", Sort::kOnButton},
             {"toFront", Sort::kToFrontButton},
             {"toEnd", Sort::kToEndButton}})
        put(world.Make<Win>(label, id));
    world.grid.id = Sort::kGrid;
    world.grid.parent = &parts.window;
    panel.children.push_back(&world.grid);
    world.scripts[ProductSort::kScriptInstance] = &parts.window;
}
void Remove(DialogParts &parts, uint32_t id)
{
    Win &panel = *parts.window.Find(kPanel, false)->win;
    std::erase_if(panel.children, [id](const Obj *child) { return child->win->id == id; });
}
// One script has a title for each of the dialogs: at first the wrong one shows.
void ShowTitles(DialogParts &parts, bool products, bool collections)
{
    parts.window.Find(Sort::kProductsTitle, true)->win->flags = products;
    parts.window.Find(Sort::kCollectionsTitle, true)->win->flags = collections;
}
void AddCollections(DialogParts &parts)
{
    AddControls(parts);
    ShowTitles(parts, true, false);
    for (const char *name : {"chairs", "lamps", "tables", "beds", "rugs"}) parts.AddBin(name, kObjects);
    parts.bins[3]->hasName = false;
}
void AddProducts(DialogParts &parts)
{
    AddCollections(parts);
    ShowTitles(parts, false, true);
    parts.AddItem("stool"), parts.AddItem("gone", false), parts.AddItem("bench");
    parts.AddItem("sofa"), parts.AddItem("alsoGone", false), parts.AddItem("armchair");
}
void AddProductsAllKnown(DialogParts &parts)
{
    AddCollections(parts);
    for (const char *name : {"stool", "bench", "sofa", "armchair"}) parts.AddItem(name);
}

// ---- driving a dialog ------------------------------------------------------------------------------------------------

template <class T> void LogDialog(Tested<T> &dialog)
{
    const T &d = *dialog.get();
    std::string line = "selected";
    if (d.mGrid) {
        for (const uint32_t id : d.mGrid->mSelectedIds) line += " " + N(static_cast<int32_t>(id));
        line += " of " + N(CallSlot<int32_t>(d.mGrid.Get(), 25));
    }
    Log(line);
    Log(Names({d.mTitleWindow.Get(), d.mItemName.Get(), d.mBackButton.Get(), d.mOnButton.Get(), d.mToFrontButton.Get(),
               d.mToEndButton.Get(), d.mWindow.mObject}) +
        ", title " + d.mScriptTitle.ToChar());
}
void LogLists(Tested<ProductSort> &dialog)
{
    std::string line = "products";
    for (const auto &product : dialog->mProducts)
        line += " " + reinterpret_cast<Product::Face *>(product.Get())->product->name;
    line += "; items";
    for (const uint32_t index : dialog->mItemIndices) line += " " + N(static_cast<int32_t>(index));
    Log(line + "; of " + NameOf(U(dialog->mCollection.Get())) + ", kept by " + NameOf(U(dialog->mCollections.Get())) +
        (dialog->mItems ? ", list" : ", no list"));
}
void LogLists(Tested<CollectionsSort> &dialog)
{
    std::string line = "collections";
    for (const nTSCASCore::BinRef &bin : dialog->mListed) line += " " + NameOf(U(bin.Get()));
    Log(line + "; first " + KeyText(&dialog->mFirstSelection) + ", filter " + NameOf(U(dialog->mFilter.Get())) + ", kept by " +
        NameOf(U(dialog->mCollections.Get())));
}
template <class T> void LogAll(Tested<T> &dialog)
{
    LogDialog(dialog);
    LogLists(dialog);
}
template <class T> void Select(Tested<T> &dialog, uint32_t index)
{
    dialog->mGrid->mSelectedIds.clear();
    if (index != kNone) dialog->mGrid->mSelectedIds.insert(index);
}
template <class T> void LogName(Tested<T> &dialog)
{
    cRZString name("as it was");
    const bool has = dialog.template Call<bool>(31, static_cast<cIGZString *>(&name));
    Log("name " + N(has) + " " + name.ToChar());
    cRZString title("as it was");
    const bool hasTitle = dialog.template Call<bool>(33, static_cast<cIGZString *>(&title));
    Log("title " + N(hasTitle) + " " + title.ToChar());
}
void LogKey(Tested<CollectionsSort> &dialog)
{
    KeyWords key{{1, 2, 3, 4}};
    const bool has = dialog.CallFace<bool>(kFace, 7, &key);
    Log("key " + N(has) + " " + KeyText(&key));
}
void LogKey(Tested<ProductSort> &) {}

// The grid's window goes before the dialog's, or never tells the grid.
template <class T> void Close(Tested<T> &dialog, DialogParts &parts, bool gridFirst)
{
    if (gridFirst) CallSlot<bool>(&parts.world.grid, 5);
    else parts.world.grid.proc = nullptr;
    Detach(dialog, &parts.window);
    LogAll(dialog);
}
void Choose(Tested<ProductSort> &dialog, DialogParts &parts) { dialog.CallFace<void>(kFace, 3, parts.bins[0]); }
void Choose(Tested<CollectionsSort> &dialog, DialogParts &parts)
{
    Obj &filter = parts.world.Make<Obj>("filter");
    dialog.CallFace<void>(kFace, 4, &filter);
    dialog.CallFace<void>(kFace, 5, &parts.bins[2]->key);
}
template <class T> void Fill(Tested<T> &dialog) { dialog.template Call<bool>(29); } // LoadWindows: nobody looks at the answer
template <class T> void Open(Tested<T> &dialog, DialogParts &parts)
{
    Choose(dialog, parts);
    Attach(dialog, &parts.window);
    Log("script " + X(dialog.template Call<uint32_t>(25)));
    Fill(dialog);
    LogAll(dialog);
}
template <class T> bool Run(Tested<T> &dialog)
{
    return dialog.template CallFace<bool>(kFace, std::is_same_v<T, ProductSort> ? 4 : 6);
}

// Every way to move every item, by the slot, the buttons and the keys.
template <class T> void MoveThem(Tested<T> &dialog, DialogParts &parts)
{
    Open(dialog, parts);
    const uint32_t count = CallSlot<uint32_t>(dialog->mGrid.Get(), 25);
    for (uint32_t index = 0; index <= count; ++index) {
        Select(dialog, index == count ? kNone : index);
        LogName(dialog), LogKey(dialog);
        for (const unsigned slot : {30u, 34u, 35u, 36u}) {
            Log("slot " + N(static_cast<int32_t>(slot)));
            dialog.template Call<void>(slot);
        }
        Tell(dialog, 3, &parts.window, cTSWinProcGrid::kMsgSelectionChanged, index);
        for (const uint32_t key : {VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_SPACE}) {
            Tell(dialog, 15, &parts.window, 1, key);
            LogAll(dialog);
        }
    }
    for (uint32_t index = 0; index < count; ++index) {
        for (const uint32_t button : {Sort::kBackButton, Sort::kOnButton, Sort::kToFrontButton, Sort::kToEndButton}) {
            Select(dialog, index);
            Log("button " + X(button) + ": " + N(dialog.template Call<bool>(26, button)));
            LogAll(dialog);
        }
        for (uint32_t direction = 0; direction < 4; ++direction)
            Log("moved " + N(static_cast<int32_t>(index)) + " to " + N(dialog.template Call<int32_t>(32, index, direction)));
        LogLists(dialog);
    }
    Close(dialog, parts, true);
}

template <class T> void CheckSortDialog(difftest::Context &ctx, const std::string &name, const Build &build)
{
    CompareDialogs<T>(ctx, name + " moves", "move ", build, &MoveThem<T>);
    CompareDialogs<T>(ctx, name + " other messages", "answer", build, [](Tested<T> &dialog, DialogParts &parts) {
        Open(dialog, parts);
        for (const uint32_t button : {static_cast<uint32_t>(Sort::kAcceptButton), static_cast<uint32_t>(Sort::kCancelButton), 0u,
                                      0xa1u, 0xa2u, static_cast<uint32_t>(Sort::kGrid)})
            Log("button " + X(button) + ": " + N(dialog.template Call<bool>(26, button)));
        Tell(dialog, 3, &parts.window, 0x7777);
        Close(dialog, parts, false);
    });
    for (const bool gridFirst : {false, true}) {
        CompareDialogs<T>(ctx, name + " opened twice", "attached 1", build, [gridFirst](Tested<T> &dialog, DialogParts &parts) {
            for (int i = 0; i < 2; ++i) {
                Open(dialog, parts);
                Select(dialog, 1);
                Fill(dialog);
                LogAll(dialog);
                Close(dialog, parts, gridFirst);
            }
        });
    }
    for (const uint32_t missing : {Sort::kProductsTitle, Sort::kCollectionsTitle}) {
        CompareDialogs<T>(ctx, name + " without " + X(missing), "attached 1",
                          [&](DialogParts &parts) { build(parts), Remove(parts, missing); },
                          [](Tested<T> &dialog, DialogParts &parts) {
                              Open(dialog, parts);
                              dialog.template Call<void>(36);
                              Close(dialog, parts, true);
                          });
    }
    CompareDialogs<T>(ctx, name + " without its grid", "attached 0",
                      [&](DialogParts &parts) { build(parts), Remove(parts, Sort::kGrid); },
                      [](Tested<T> &dialog, DialogParts &parts) {
                          Open(dialog, parts);
                          LogName(dialog), LogKey(dialog);
                          dialog.template Call<void>(30);
                          for (const uint32_t key : {VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN}) Tell(dialog, 15, &parts.window, 1, key);
                          Close(dialog, parts, true);
                      });
    CompareDialogs<T>(ctx, name + " without the service", "attached 1",
                      [&](DialogParts &parts) { build(parts), parts.supportObj = nullptr; },
                      [](Tested<T> &dialog, DialogParts &parts) {
                          Open(dialog, parts);
                          LogName(dialog), LogKey(dialog);
                          Close(dialog, parts, true);
                      });
    CompareDialogs<T>(ctx, name + " attached to nothing", "attached 0", build, [](Tested<T> &dialog, DialogParts &) {
        Attach(dialog, nullptr);
        Log(Names({dialog->mGrid.Get()}));
    });
    // The run: the script's window, the lists and the modal loop, in which the player moves something.
    for (const uint32_t answer : {0u, 1u, 0x100u, 0xffffffffu}) {
        CompareDialogs<T>(ctx, name + " runs, answer " + X(answer), "runs window",
                          [&](DialogParts &parts) { build(parts), parts.answer = answer; },
                          [](Tested<T> &dialog, DialogParts &parts) {
                              Choose(dialog, parts);
                              Log("not loaded " + N(Run(dialog)));
                              Log("load " + N(dialog->LoadWindow()));
                              parts.world.modal = [&] {
                                  Select(dialog, 1);
                                  Log("button " + N(dialog.template Call<bool>(26, static_cast<uint32_t>(Sort::kOnButton))));
                                  LogAll(dialog);
                                  Log("again " + N(Run(dialog)));
                              };
                              Log("ran " + N(Run(dialog)));
                              LogAll(dialog);
                              Close(dialog, parts, true);
                          });
    }
}

// ---- the dialogs -----------------------------------------------------------------------------------------------------

void FillBase(Sort &dialog, World &world)
{
    invfx::Fill(world, dialog.mTitleWindow, "title"), invfx::Fill(world, dialog.mItemName, "name");
    invfx::Fill(world, dialog.mBackButton, "back"), invfx::Fill(world, dialog.mOnButton, "on");
    invfx::Fill(world, dialog.mToFrontButton, "front"), invfx::Fill(world, dialog.mToEndButton, "end");
    invfx::Fill(world, dialog.mGrid, "grid");
    dialog.mScriptTitle.mString = "a title that is long enough to be on the heap";
}
template <class T> void FillSort(T &dialog, World &world)
{
    FillBase(dialog, world);
    invfx::Fill(world, dialog.mCollections, "collections");
}
template <class T> std::string SortState(const T &dialog)
{
    return Names({dialog.mGrid.Get(), dialog.mTitleWindow.Get(), dialog.mItemName.Get(), dialog.mBackButton.Get(),
                  dialog.mOnButton.Get(), dialog.mToFrontButton.Get(), dialog.mToEndButton.Get(), dialog.mCollections.Get()}) +
           " title '" + dialog.mScriptTitle.ToChar() + "'";
}

// The abstract class's own deleting destructor, which only its own table has: an object that has nothing of a derived
// class's, with that table in it.
struct BareSort : Sort {
    uint32_t GetScriptInstance() override { return 0; }
    bool LoadWindows() override { return true; }
    bool GetSelectedName(cIGZString *) override { return false; }
    uint32_t MoveItem(uint32_t index, uint32_t) override { return index; }
};
static_assert(sizeof(BareSort) == Sort::kSize);

DIFF_TEST(cTSWinProcSortDialog_Deleting, 0x7d8f77)
{
    DialogStands stands;
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (const bool isOriginal : {true, false}) {
            invfx::InventoryWorld world(ctx);
            gLog.clear();
            difftest::AllocationCounter counter;
            void *const memory = ::operator new(Sort::kSize);
            std::memset(memory, 0, Sort::kSize);
            if (isOriginal) {
                ctx.Original<void *(__thiscall *)(void *)>(0x7d8e62)(memory);
            } else {
                ::new (memory) BareSort;
                const void *const table = Sort::OwnVTable();
                std::memcpy(memory, &table, sizeof table);
            }
            FillBase(*static_cast<Sort *>(memory), world);
            bool freed;
            void *result;
            gLogReleases = true;
            {
                difftest::FreeRecorder frees;
                result = CallSlot<void *>(memory, 5, flags);
                frees.Stop();
                freed = frees.Freed(memory);
            }
            gLogReleases = false;
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
            const int64_t blocks = counter.Blocks();
            world.LogReferences();
            invfx::Expect(ctx, 0, static_cast<uint32_t>(blocks), "sort dialog deleting: blocks left");
            if (isOriginal) {
                original = gLog;
            } else {
                invfx::SameLogs(ctx, "sort dialog deleting", original, gLog);
            }
        }
    }
}

DIFF_TEST(cTSWinProcProductSortDialog_Object, 0x7bac31) // and 0x7bac87, 0x7bacfb, 0x7baf30, 0x7d8e62, 0x7d8eac
{
    DialogStands stands;
    CheckInterfaces<ProductSort>(ctx, "product sort", {cITSWinProcProductSortDialog::kIid});
    const std::function<void(ProductSort &, World &)> fill = [](ProductSort &dialog, World &world) {
        FillSort(dialog, world);
        invfx::Fill(world, dialog.mCollection, "collection");
        dialog.mProducts.reserve(4);
        dialog.mProducts.emplace_back(reinterpret_cast<cITSProduct *>(&Here().AddProduct("product").own));
        dialog.mItemIndices.assign(5, 3);
    };
    CheckDeleting<ProductSort>(ctx, "product sort", fill);
    CheckLifetime<ProductSort>(ctx, "product sort", fill, [](const ProductSort &dialog) {
        Log("new:" + SortState(dialog) + Names({dialog.mCollection.Get()}) + (dialog.mItems ? " list " : " no list ") +
            Count(dialog.mProducts.size()) + " " + Count(dialog.mItemIndices.size()));
    });
}

DIFF_TEST(cTSWinProcCollectionsSortDialog_Object, 0x7bb274) // and 0x7bb2ca, 0x7bb336, 0x7bb45a, 0x7d8e62, 0x7d8eac
{
    DialogStands stands;
    CheckInterfaces<CollectionsSort>(ctx, "collections sort", {cITSWinProcCollectionsSortDialog::kIid});
    const std::function<void(CollectionsSort &, World &)> fill = [](CollectionsSort &dialog, World &world) {
        FillSort(dialog, world);
        invfx::Fill(world, dialog.mFilter, "filter");
        for (const char *name : {"first", "second"})
            dialog.mListed.push_back(nTSCASCore::BinRef(world.Make<Obj>(name).As<cIGZUnknown>()));
    };
    CheckDeleting<CollectionsSort>(ctx, "collections sort", fill);
    CheckLifetime<CollectionsSort>(ctx, "collections sort", fill, [](const CollectionsSort &dialog) {
        Log("new:" + SortState(dialog) + Names({dialog.mFilter.Get()}) + " " + Count(dialog.mListed.size()) + " " +
            KeyText(&dialog.mFirstSelection));
    });
}

// 0x7bad22, 0x7bad72, 0x7bad90, 0x7bae0a, 0x7baea9, 0x7baeca, 0x7baf2a, 0x7baf7d, 0x7baf90, 0x7bb054, 0x7bb13f, 0x7bb1e7 and
// the base's 0x7d8f96, 0x7d8fb4, 0x7d8fe0, 0x7d9005, 0x7d9014, 0x7d906d, 0x7d90b0, 0x7d90b5, 0x7d9111, 0x7d9170, 0x7d9186,
// 0x7d921b, 0x7d9349, 0x7d93a2
DIFF_TEST(cTSWinProcProductSortDialog_Use, 0x7baf90)
{
    DialogStands stands;
    CheckSortDialog<ProductSort>(ctx, "product sort", &AddProducts);
    CheckSortDialog<ProductSort>(ctx, "product sort, all in the catalogue", &AddProductsAllKnown);
    CompareDialogs<ProductSort>(ctx, "nothing in it", "products;", &AddCollections, &MoveThem<ProductSort>);
    CompareDialogs<ProductSort>(ctx, "without its list", "no list",
                                [](DialogParts &parts) { AddProducts(parts), parts.hasItems = false; }, &MoveThem<ProductSort>);
    CompareDialogs<ProductSort>(ctx, "a hole in it", "products stool",
                                [](DialogParts &parts) {
                                    AddProductsAllKnown(parts);
                                    parts.fragments.insert(parts.fragments.begin() + 1, nullptr);
                                },
                                &MoveThem<ProductSort>);
    CompareDialogs<ProductSort>(ctx, "of no collection", "title 0", &AddProducts,
                                [](Tested<ProductSort> &dialog, DialogParts &parts) {
                                    Attach(dialog, &parts.window);
                                    LogName(dialog);
                                    dialog.Call<void>(36);
                                    LogDialog(dialog);
                                    Close(dialog, parts, true);
                                });
    CompareDialogs<ProductSort>(ctx, "of a collection without a name", "title 0", &AddProducts,
                                [](Tested<ProductSort> &dialog, DialogParts &parts) {
                                    Open(dialog, parts);
                                    dialog.CallFace<void>(kFace, 3, parts.bins[3]);
                                    LogName(dialog);
                                    dialog.Call<void>(36);
                                    dialog.CallFace<void>(kFace, 3, static_cast<void *>(nullptr));
                                    LogAll(dialog);
                                    Close(dialog, parts, true);
                                });
    // The grid's selection can be one past what is left of the lists.
    CompareDialogs<ProductSort>(ctx, "lists shorter than the grid's", "move item -1", &AddProducts,
                                [](Tested<ProductSort> &dialog, DialogParts &parts) {
                                    Open(dialog, parts);
                                    const auto last = static_cast<uint32_t>(dialog->mProducts.size()) - 1;
                                    Select(dialog, last);
                                    dialog->mProducts.pop_back();
                                    LogName(dialog);
                                    dialog->mItemIndices.pop_back();
                                    Log("moved to " + N(dialog.Call<int32_t>(32, last, 0u)));
                                    LogAll(dialog);
                                    Close(dialog, parts, true);
                                });
    CompareDialogs<ProductSort>(ctx, "an item past the end", "moved to -1", &AddProductsAllKnown,
                                [](Tested<ProductSort> &dialog, DialogParts &parts) {
                                    Open(dialog, parts);
                                    const auto count = static_cast<uint32_t>(parts.items->size());
                                    parts.support.On<11, 3>([count](const uint32_t *) { return count; });
                                    Log("moved to " + N(dialog.Call<int32_t>(32, 0u, 1u)));
                                    LogLists(dialog);
                                    Close(dialog, parts, true);
                                });
}

// 0x7bb355, 0x7bb370, 0x7bb404, 0x7bb438, 0x7bb49f, 0x7bb4a7, 0x7bb4b9, 0x7bb587, 0x7bb655 and the base's, as above
DIFF_TEST(cTSWinProcCollectionsSortDialog_Use, 0x7bb4d4)
{
    DialogStands stands;
    CheckSortDialog<CollectionsSort>(ctx, "collections sort", &AddCollections);
    CompareDialogs<CollectionsSort>(ctx, "no collections", "collections;", &AddControls,
                                    [](Tested<CollectionsSort> &dialog, DialogParts &parts) {
                                        Attach(dialog, &parts.window);
                                        Fill(dialog);
                                        LogAll(dialog), LogName(dialog), LogKey(dialog);
                                        Close(dialog, parts, true);
                                    });
    CompareDialogs<CollectionsSort>(ctx, "a hole among them", "selected 3 of", // the one with the key
                                    [](DialogParts &parts) {
                                        AddCollections(parts);
                                        parts.bins.insert(parts.bins.begin() + 1, nullptr);
                                    },
                                    [](Tested<CollectionsSort> &dialog, DialogParts &parts) {
                                        Attach(dialog, &parts.window);
                                        dialog.CallFace<void>(kFace, 5, &parts.bins[3]->key);
                                        Fill(dialog);
                                        LogAll(dialog);
                                        Select(dialog, 1);
                                        LogName(dialog), LogKey(dialog);
                                        Close(dialog, parts, true);
                                    });
    CompareDialogs<CollectionsSort>(ctx, "emptied", "collections;", &AddCollections,
                                    [](Tested<CollectionsSort> &dialog, DialogParts &parts) {
                                        Open(dialog, parts);
                                        dialog.CallFace<void>(kFace, 3);
                                        LogAll(dialog);
                                        Fill(dialog);
                                        dialog.CallFace<void>(kFace, 4, static_cast<void *>(nullptr));
                                        LogAll(dialog);
                                        Close(dialog, parts, false);
                                    });
    CompareDialogs<CollectionsSort>(ctx, "another filter while the first is selected", "key 0", &AddCollections,
                                    [](Tested<CollectionsSort> &dialog, DialogParts &parts) {
                                        Open(dialog, parts);
                                        Select(dialog, 0);
                                        dialog.CallFace<void>(kFace, 4, static_cast<void *>(nullptr));
                                        LogName(dialog), LogKey(dialog);
                                        Close(dialog, parts, false);
                                    });
}

// ---- the grids -------------------------------------------------------------------------------------------------------

template <class Grid> void LogGrid(Tested<Grid> &grid)
{
    std::string line = "selected";
    for (const uint32_t id : grid->mSelectedIds) line += " " + N(static_cast<int32_t>(id));
    Log(line + " of " + N(grid.template Call<int32_t>(25)) + ", flags " + X(grid->mFlags));
}
// The cells that are not there, or hold something else, and the items there are.
template <class Grid> void PopulateCells(Tested<Grid> &grid, World &world, uint32_t past)
{
    cTSWinProcGrid::GridCell empty, other;
    other.mWinProc = world.Make<Obj>("no thumbnail").template As<cIGZWinProc>();
    for (uint32_t index = 0; index < past; ++index) {
        Log("in no cell " + N(grid.template Call<bool>(27, &empty, index)));
        Log("in another's " + N(grid.template Call<bool>(27, &other, index)));
        Log("in a cell " + N(grid.template Call<bool>(27, &grid->mCells[0], index)));
    }
}

DIFF_TEST(cTSWinProcProductGrid_Use, 0x7d8d5b) // and 0x7d8c50, 0x7d8c9e, 0x7d8cb7, 0x7d8d10, 0x7d8cd9, 0x7d8cde
{
    DialogStands stands;
    CheckInterfaces<ProductGrid>(ctx, "product grid", {ProductGrid::kIID, cITSWinProcGrid::kIID});
    const std::function<void(ProductGrid &, World &)> fill = [](ProductGrid &grid, World &world) {
        invfx::Fill(world, grid.mWindow, "window");
        grid.mSelectedIds.insert(1);
    };
    CheckDeleting<ProductGrid>(ctx, "product grid", fill);
    CheckLifetime<ProductGrid>(ctx, "product grid", fill, [](const ProductGrid &grid) {
        Log("new: flags " + X(grid.mFlags) + ", " + (grid.mProducts ? "list" : "no list"));
    });
    CompareDialogs<ProductGrid>(
        ctx, "product grid", "cell shows secondProduct as 1, available 1", kPlain,
        [](Tested<ProductGrid> &grid, DialogParts &parts) {
            InventoryWorld &world = parts.world;
            ProductGrid::Products products;
            for (const char *name : {"firstProduct", "secondProduct"})
                products.emplace_back(reinterpret_cast<cITSProduct *>(&world.AddProduct(name).own));
            Attach(grid, &world.grid);
            LogGrid(grid);
            grid->UpdateLayout();
            grid->mProducts = &products;
            grid->UpdateLayout();
            PopulateCells(grid, world, 4);
            for (const bool rebuild : {false, true}) {
                grid->mSelectedIds.insert(1);
                grid.Call<void>(38, rebuild);
                LogGrid(grid);
            }
            Log("detached " + N(grid.Call<bool>(7, &world.grid, static_cast<void *>(nullptr))));
            Log(grid->mProducts ? "list" : "no list");
            LogGrid(grid);
        });
}

using CollectionList = nTSCASCore::BinList;
CollectionList *NewList(DialogParts &parts)
{
    auto *const list = new CollectionList;
    for (Bin *bin : parts.bins) list->push_back(nTSCASCore::BinRef(bin ? bin->As<cIGZUnknown>() : nullptr));
    return list;
}
void AddThree(DialogParts &parts)
{
    for (const char *name : {"chairs", "lamps", "tables"}) parts.AddBin(name, kObjects);
    parts.bins.insert(parts.bins.begin() + 1, nullptr);
}
void LogOwner(Tested<CollectionsGrid> &grid)
{
    LogGrid(grid);
    Log(std::string(grid->mCollections ? "list" : "no list") + ", owns " + N(grid->mOwnsCollections));
}
void Give(Tested<CollectionsGrid> &grid, CollectionList *list)
{
    grid.Member(0x7d95d0, &CollectionsGrid::SetCollections, list);
    LogOwner(grid);
}
void SelectByKey(Tested<CollectionsGrid> &grid, const KeyWords &key)
{
    const auto &wanted = reinterpret_cast<const cGZPersistResourceKey &>(key);
    Log("select " + KeyText(&key) + ": " + N(grid.Member(0x7d964c, &CollectionsGrid::SelectCollection, wanted)));
    LogGrid(grid);
}

DIFF_TEST(cTSWinProcCollectionsGrid_Object, 0x7d9422) // and 0x7d9456, 0x7d94a2, 0x7d960e
{
    DialogStands stands;
    CheckInterfaces<CollectionsGrid>(ctx, "collections grid", {CollectionsGrid::kIID, cITSWinProcGrid::kIID});
    for (const bool owns : {true, false}) {
        const std::function<void(CollectionsGrid &, World &)> fill = [owns](CollectionsGrid &grid, World &world) {
            invfx::Fill(world, grid.mWindow, "window");
            static CollectionList others;
            grid.mCollections = owns ? new CollectionList : &others;
            grid.mOwnsCollections = owns;
            if (!owns) return;
            for (const char *name : {"first", "second"})
                grid.mCollections->push_back(nTSCASCore::BinRef(world.Make<Obj>(name).As<cIGZUnknown>()));
        };
        CheckDeleting<CollectionsGrid>(ctx, "collections grid", fill); // its own list goes with it
        CheckLifetime<CollectionsGrid>(ctx, "collections grid", fill, [](const CollectionsGrid &grid) {
            Log("new: flags " + X(grid.mFlags) + ", " + (grid.mCollections ? "list" : "no list") + ", owns " +
                N(grid.mOwnsCollections));
        });
    }
}

DIFF_TEST(cTSWinProcCollectionsGrid_Use, 0x7d96bc) // and 0x7d9740, 0x7d94e5, 0x7d94c4, 0x7d95d0, 0x7d964c
{
    DialogStands stands;
    CompareDialogs<CollectionsGrid>(
        ctx, "collections grid", "cell shows lamps as 2", &AddThree, [](Tested<CollectionsGrid> &grid, DialogParts &parts) {
            InventoryWorld &world = parts.world;
            std::unique_ptr<CollectionList> list(NewList(parts));
            Attach(grid, &world.grid);
            SelectByKey(grid, parts.bins[0]->key); // no list
            grid->UpdateLayout();
            Give(grid, list.get());
            grid->UpdateLayout();
            for (const uint32_t at : {3u, 0u, 2u}) SelectByKey(grid, parts.bins[at]->key);
            for (int word = 0; word < 4; ++word) { // every part of the key counts
                KeyWords key = parts.bins[3]->key;
                key.words[word] ^= 0x40;
                SelectByKey(grid, key);
            }
            PopulateCells(grid, world, 6);
            for (const bool rebuild : {true, false}) {
                grid.Call<void>(38, rebuild);
                LogOwner(grid);
                Log("left " + Count(list->size()));
                list.reset(NewList(parts));
                Give(grid, list.get());
            }
            Log("detached " + N(grid.Call<bool>(7, &world.grid, static_cast<void *>(nullptr))));
            Log("left " + Count(list->size()));
            LogOwner(grid);
            Give(grid, list.get());
            Give(grid, nullptr);
        });
    // Its own list goes with the window, and when it is given another.
    for (const bool given : {false, true}) {
        CompareDialogs<CollectionsGrid>(ctx, "collections grid with its own", "owns 1", &AddThree,
                                        [given](Tested<CollectionsGrid> &grid, DialogParts &parts) {
                                            Attach(grid, &parts.world.grid);
                                            grid->mCollections = NewList(parts);
                                            grid.Call<void>(38, true);
                                            LogOwner(grid);
                                            if (given) Give(grid, nullptr);
                                            else grid.Call<bool>(7, &parts.world.grid, static_cast<void *>(nullptr));
                                            LogOwner(grid);
                                        });
    }
}

DIFF_TEST(cTSWinProcCollectionsGrid_CreateCell, 0x7d94e5)
{
    DialogStands stands;
    for (const bool loads : {true, false}) {
        for (const bool reports : {true, false}) {
            CompareDialogs<CollectionsGrid>(
                ctx, "collections grid's cell", "cell ",
                [&](DialogParts &parts) { parts.world.scriptsLoad = loads, parts.world.scriptsReport = reports; },
                [](Tested<CollectionsGrid> &grid, DialogParts &parts) {
                    cTSWinProcGrid::GridCell cell;
                    grid->mThumbnailScriptId = 0x4321;
                    const bool made = grid.Call<bool>(28, &parts.world.grid, &cell);
                    Log("cell " + N(made) + " " + NameOf(U(cell.mWindow.Get())) + " " + N(static_cast<bool>(cell.mWinProc)));
                });
        }
    }
}

} // namespace
