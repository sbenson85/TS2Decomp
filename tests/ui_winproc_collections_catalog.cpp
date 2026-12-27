// Differential tests for the grid of the player's collections:
//   - cTSWinProcCollectionsCatalog  (0x1a4 bytes, vtable 0xdfbe8c, +8 0xdfbf4c, +0xc 0xdfbf60, +0x160 0xdfbf74,
//                                    +0x164 0xdfbfc4) and the two bin filters of its file
//   - cTSWinProcCollectionThumbnail (0x24 bytes, vtable 0xe02920), a collection in it
//   - nTSCASCore::GetCollectionName (0xb60b80)
//
// The world is the inventory panel's (tests/ui_inventory_fx.h), whose stand-ins for the larger bodies of cTSWinProcGrid
// this shares, with collections, the service that keeps them and its dialogs (CollectionParts). The logs hold the calls
// with an effect, not how often or in which order a getter is asked. ResampleBuffer has tests of its own and stands in on
// both sides.
//
// Narrowings:
//   - 0x7776ce: a catalog is never refreshed without its window: at 0x777800 the original tells the parent through it. The
//     panels attach a catalog before they use it.
//   - 0x776f81: the service that makes a collection always hands one out when it says so; the original asks it for its
//     key at 0x7770b3.
#include "code_patch.h"
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include "cas/CollectionNames.h"
#include "cas/cTSBinCatalog.h"
#include "fuzz_helpers.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistBufferResource.h"
#include "ui/cTSUICollectionsSupport.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcCollectionThumbnail.h"
#include "ui/cTSWinProcCollectionsCatalog.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <iterator>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace invfx {

using Catalog = cTSWinProcCollectionsCatalog;
using Picture = cTSWinProcCollectionThumbnail;

template <> const Facts &FactsFor<Catalog>()
{
    static const Facts facts{Catalog::kSize, 0x776d7e, 0x776eb0, false, &cTSWinProcCollectionsCatalog_Constructor,
                             {{0, Catalog::kOriginalVTable, 47},
                              {8, Catalog::kOriginalGridVTable, 4},
                              {0xc, Catalog::kOriginalMsgTargetVTable, 4},
                              {0x160, Catalog::kOriginalCatalogVTable, 19},
                              {0x164, Catalog::kOriginalMsgTarget2VTable, 4}}};
    return facts;
}
template <> const Facts &FactsFor<Picture>()
{
    static const Facts facts{Picture::kSize, 0x7d40d9, 0x7d4117, false, &cTSWinProcCollectionThumbnail_Constructor,
                             {{0, Picture::kOriginalVTable, 30}}};
    return facts;
}

} // namespace invfx

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcCollectionsCatalog+0", Catalog::kOriginalVTable, &Catalog::OwnVTable},
    {"cTSWinProcCollectionsCatalog+8", Catalog::kOriginalGridVTable, &Catalog::OwnGridVTable},
    {"cTSWinProcCollectionsCatalog+12", Catalog::kOriginalMsgTargetVTable, &Catalog::OwnMsgTargetVTable},
    {"cTSWinProcCollectionsCatalog+352", Catalog::kOriginalCatalogVTable, &Catalog::OwnCatalogVTable},
    {"cTSWinProcCollectionsCatalog+356", Catalog::kOriginalMsgTarget2VTable, &Catalog::OwnMsgTarget2VTable},
    {"cTSWinProcCollectionThumbnail+0", Picture::kOriginalVTable, &Picture::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kCatalogFace = 0x160, kTargetFace = 0x164;
constexpr uint32_t kButtonClicked = 0x287259f6;
constexpr uint32_t kObjects = 0x100, kCommunityLots = 0x400, kLots = 0x500;
constexpr uint32_t kNew = 0xf001, kDelete = 0xf002, kSort = 0xf003, kEdit = 0xf004;
constexpr uint32_t kCreatedMessage = cTSUICollectionsSupport::kMsgCollectionCreated;
constexpr uint32_t kDeletedMessage = cTSUICollectionsSupport::kMsgCollectionDeleted;
constexpr uint32_t kEditMessage = 0x9162ed11;
constexpr uint32_t kYes = 0x5301814c;

constexpr uint32_t kIconType = 0x856ddbac;

struct KeyWords { // a cGZPersistResourceKey, or a CollectionItemId
    uint32_t words[4];
};
std::string KeyText(uint32_t key)
{
    KeyWords value;
    std::memcpy(&value, reinterpret_cast<const void *>(key), sizeof value);
    return X(value.words[0]) + "/" + X(value.words[1]) + "/" + X(value.words[2]) + "/" + X(value.words[3]);
}

// ---- the collections -------------------------------------------------------------------------------------------------

struct Bin : Obj {
    uint32_t type, flags;
    uint16_t stringIndex;
    KeyWords key, icon, strings;
    bool hasItem = false;
    Bin(const std::string &label, uint32_t itsType, uint32_t itsFlags, uint32_t instance)
        : Obj(label), type(itsType), flags(itsFlags), stringIndex(static_cast<uint16_t>(instance)),
          key{{0x6c4f359d, 0x10, instance, 1}}, icon{{kIconType, 0x20, instance, 2}}, strings{{0x53545223, 0x30, instance, 3}}
    {
        On<3, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, sizeof key);
            return a[0];
        });
        Get<12>(type);
        On<14, 0>([this](const uint32_t *) { return U(&icon); });
        On<16, 0>([this](const uint32_t *) { return U(&strings); });
        Get<27>(flags);
        On<29, 0>([this](const uint32_t *) { return Low16(stringIndex); });
    }
};

struct CollectionParts {
    InventoryWorld &world;
    Obj support{"support"}, dialogs{"dialogs"}, dialog{"dialog"}, sortDialog{"sortDialog"}, icon{"icon"};
    Obj messageServer2{"messageServer2"};
    Obj *supportObj = &support, *dialogsObj = &dialogs, *dialogObj = &dialog, *sortDialogObj = &sortDialog;
    Buffer iconImage{"iconImage", 64, 64};
    bool hasIconImage = true, iconFound = true;
    std::vector<Bin *> bins;
    std::vector<Bin *> added; // what the next creation adds
    bool lists = true, creates = true, runs = true, hasName = true, hasIcon = true;
    bool renames = true, changesIcon = true, changesFlags = true;
    uint32_t dialogTypes = kCommunityLots;
    std::function<void()> during = [] {}; // while a dialog runs
    Button newButton{"newButton", kNew}, deleteButton{"deleteButton", kDelete}, sortButton{"sortButton", kSort},
        editButton{"editButton", kEdit};
    uint32_t parent = 0;

    explicit CollectionParts(InventoryWorld &itsWorld) : world(itsWorld)
    {
        world.uiServices.GetObj<5>(dialogsObj);
        world.uiServices.GetObj<9>(supportObj);
        for (const Obj *object : {&support, &dialogs, &dialog, &sortDialog, &icon, &messageServer2, static_cast<Obj *>(&iconImage)})
            world.watched.push_back(object);
        for (Button *button : {&newButton, &deleteButton, &sortButton, &editButton}) {
            world.AddControl(*button);
            world.grid.children.push_back(button);
        }
        parent = U(&world.root);
        world.grid.Get<100>(parent);
        world.winMgr.On<10, 5>([](const uint32_t *a) {
            return Log("told " + NameOf(a[0]) + ": " + X(a[1]) + " " + X(a[2]) + " " + X(a[3]) + " " + X(a[4])), true;
        });
        world.tweakPanel = [this](CellPanel &panel) {
            for (uint32_t id : {1u, 0xa1u, 0xb1u}) {
                Button &button = world.Make<Button>(panel.window.name + ".button" + X(id), id);
                world.AddControl(button);
                button.window.parent = &panel.window;
                button.window.flags = 1;
                panel.window.children.push_back(&button);
            }
        };
        SetUpService();
        SetUpDialogs();
        // The original asks the framework for the UI's services now and then, where ours uses the cached ones.
        world.services[{0x0bd09b0b, 0xebd09b07}] = &world.uiServices;
        world.services[{0x4fa845b, 0x652294c7}] = &messageServer2;
        messageServer2.On<5, 2>([](const uint32_t *a) { return Log("notify of " + X(a[1])), true; });
        messageServer2.On<6, 2>([](const uint32_t *a) { return Log("forget " + X(a[1])), true; });
        // The resource manager also has the texts of the interface.
        world.resources.On<3, 5>([this, texts = world.resources.on[3]](const uint32_t *a) {
            if (*reinterpret_cast<const uint32_t *>(a[0]) != kIconType) return (texts(a) & 0xff) != 0;
            Log("icon " + KeyText(a[0]) + " " + N(a[3]) + "," + N(a[4]));
            if (iconFound) return icon.Query(a[1], a[2]);
            Put(a[2], nullptr);
            return false;
        });
        icon.faces[cIGZPersistBufferResource::kIid] = &icon;
        icon.On<4, 2>([this](const uint32_t *a) {
            if (hasIconImage) return iconImage.Query(a[0], a[1]);
            Put(a[1], nullptr);
            return false;
        });
    }

    Bin &Add(const std::string &label, uint32_t type, uint32_t flags)
    {
        Bin &bin = world.Make<Bin>(label, type, flags, static_cast<uint32_t>(world.made.size()) + 0x100);
        bins.push_back(&bin);
        return bin;
    }
    void AddSome()
    {
        Add("chairs", kObjects, 2);
        Add("houses", kLots, 0);
        Add("shops", kCommunityLots, 2);
        Add("lamps", kObjects, 0);
        Add("secret", kObjects, 3);
        Add("hiddenShops", kCommunityLots, 0);
        Add("tables", kObjects, 2);
        Add("beds", kObjects, 0xa);
        Add("broken", kObjects, 6);
    }

    void SetUpService()
    {
        support.On<7, 3>([this](const uint32_t *a) {
            Log("list, renumber " + N(a[2] & 0xff));
            if (!lists) return false;
            auto &out = *reinterpret_cast<nTSCASCore::BinList *>(a[0]);
            std::string accepted = N(CallSlot<bool>(reinterpret_cast<void *>(a[1]), 3, static_cast<void *>(nullptr)));
            for (Bin *bin : bins) {
                const bool wanted = CallSlot<bool>(reinterpret_cast<void *>(a[1]), 3, bin);
                accepted += wanted ? "1" : "0";
                if (wanted) out.push_back(nTSCASCore::BinRef(bin->As<cIGZUnknown>()));
            }
            Log("accepted " + accepted);
            return !out.empty();
        });
        support.On<13, 4>([this](const uint32_t *a) {
            Log("create '" + std::string(Text(a[0])) + "' " + KeyText(a[1]) + " " + X(a[2]));
            if (!creates) return false;
            Bin &bin = Add("made", kObjects, 2);
            Put(a[3], &bin);
            return true;
        });
        support.On<14, 2>([this](const uint32_t *a) { return Log("rename " + NameOf(a[0]) + " " + Text(a[1])), renames; });
        support.On<15, 2>([this](const uint32_t *a) { return Log("icon of " + NameOf(a[0]) + " " + KeyText(a[1])), changesIcon; });
        support.On<16, 2>([this](const uint32_t *a) { return Log("flags of " + NameOf(a[0]) + " " + X(a[1])), changesFlags; });
        support.On<17, 1>([](const uint32_t *a) { return Log("delete " + NameOf(a[0])), true; });
        support.On<20, 2>([this](const uint32_t *a) {
            Log("has " + NameOf(a[0]) + " " + KeyText(a[1]));
            return reinterpret_cast<Bin *>(a[0])->hasItem;
        });
    }

    void SetUpDialogs()
    {
        dialogs.On<15, 1>([this](const uint32_t *a) { return Log("dialog for lots " + N(a[0] & 0xff)), U(dialogObj); });
        dialogs.On<17, 0>([this](const uint32_t *) { return Log("sort dialog"), U(sortDialogObj); });
        dialog.On<4, 1>([](const uint32_t *a) { return Log("dialog.SetCollection " + NameOf(a[0])), 0u; });
        dialog.On<5, 1>([](const uint32_t *a) { return Log("dialog.SetTypeMask " + X(a[0])), 0u; });
        dialog.On<6, 0>([this](const uint32_t *) { return Log("dialog runs"), during(), runs; });
        dialog.On<7, 1>([this](const uint32_t *a) {
            if (hasName) reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("a name that is quite long"));
            return hasName;
        });
        dialog.On<8, 1>([this](const uint32_t *a) {
            const KeyWords chosen{{0x11, 0x22, 0x33, 0x44}};
            if (hasIcon) std::memcpy(reinterpret_cast<void *>(a[0]), &chosen, sizeof chosen);
            return hasIcon;
        });
        dialog.Get<9>(dialogTypes);
        sortDialog.On<3, 0>([](const uint32_t *) { return Log("sort.Reset"), 0u; });
        sortDialog.On<4, 1>([this](const uint32_t *a) {
            auto *const filter = reinterpret_cast<void *>(a[0]);
            CallSlot<uint32_t>(filter, 1);
            std::string accepted = N(CallSlot<bool>(filter, 3, static_cast<void *>(nullptr)));
            for (Bin *bin : bins) accepted += CallSlot<bool>(filter, 3, bin) ? "1" : "0";
            Log("sort.SetFilter accepts " + accepted);
            CallSlot<uint32_t>(filter, 2);
            return 0u;
        });
        sortDialog.On<5, 1>([](const uint32_t *a) { return Log("sort.SelectCollection " + KeyText(a[0])), 0u; });
        sortDialog.On<6, 0>([this](const uint32_t *) { return Log("sort dialog runs"), during(), true; });
    }
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

bool gResamples = true, gHasBlank = true, gBlankInits = true;

bool __cdecl StandResample(cIGZBuffer *target, cIGZBuffer *source, uint8_t zeroTransparent)
{
    return Log("ResampleBuffer(" + NameOf(U(target)) + "," + NameOf(U(source)) + "," + N(zeroTransparent) + ")"), gResamples;
}
cIGZCOM *__cdecl StandBlankCOM()
{
    static Obj com("blankCom");
    com.On<3, 3>([](const uint32_t *a) {
        if (a[0] != cGZBuffer::kClassId) return CallSlot<bool>(StandCOM(), 3, a[0], a[1], a[2]);
        if (!gHasBlank) return Put(a[2], nullptr), false;
        Buffer &blank = gWorld->Make<Buffer>("blank", 0u, 0u);
        blank.On<3, 4>([](const uint32_t *init) {
            Log("blank.Init(" + N(init[0]) + "," + N(init[1]) + "," + N(init[2]) + "," + N(init[3]) + ")");
            return gBlankInits;
        });
        return blank.Query(a[1], a[2]);
    });
    return com.As<cIGZCOM>();
}

struct CatalogStands : InventoryStands {
    shape::StandIn resample{0x74437e, &ui_image::ResampleBuffer, &StandResample};
    shape::StandIn blankCOM{0x1ae18d, &GZCOM, &StandBlankCOM};
    CatalogStands() { gResamples = gHasBlank = gBlankInits = true; }
};

// ---- running a scenario ----------------------------------------------------------------------------------------------

using Build = std::function<void(CollectionParts &)>;
using CatalogScenario = std::function<void(Tested<Catalog> &, CollectionParts &)>;
const Build kSome = [](CollectionParts &parts) { parts.AddSome(); };

void LogCatalog(Catalog &catalog)
{
    std::string line = "lists";
    for (const nTSCASCore::BinRef &bin : catalog.mCollections) line += " " + NameOf(U(bin.Get()));
    line += "; selected";
    for (uint32_t id : catalog.mSelectedIds) line += " " + N(static_cast<int32_t>(id));
    Log(line + "; page " + Count(catalog.mCurrentPage) + " of " + Count(catalog.mVisibleCellCount) + ", flags " +
        X(catalog.mFlags));
}

void CompareCatalogs(difftest::Context &ctx, const std::string &what, const std::string &expected, const Build &build,
                     const CatalogScenario &scenario)
{
    std::unique_ptr<CollectionParts> parts;
    CompareRoutes<Catalog>(
        ctx, what, expected,
        [&](InventoryWorld &world) {
            difftest::NotCounted quiet;
            parts = std::make_unique<CollectionParts>(world);
            build(*parts);
        },
        [&](Tested<Catalog> &subject, InventoryWorld &) { scenario(subject, *parts); });
}

void Attach(Tested<Catalog> &catalog, CollectionParts &parts)
{
    Log("attached " + N(catalog.Call<bool>(6, &parts.world.grid, static_cast<void *>(nullptr))));
}
void Detach(Tested<Catalog> &catalog, CollectionParts &parts)
{
    Log("detached " + N(catalog.Call<bool>(7, &parts.world.grid, static_cast<void *>(nullptr))));
    Log(Names({catalog->mDeleteButton.Get(), catalog->mEditButton.Get(), catalog->mWindow.Get()}));
}
void Refresh(Tested<Catalog> &catalog)
{
    catalog.CallFace<void>(kCatalogFace, 4);
    LogCatalog(*catalog.get());
}
void SetItem(Tested<Catalog> &catalog, KeyWords item) { catalog.CallFace<void>(kCatalogFace, 7, &item); }
void Pick(Tested<Catalog> &catalog, CollectionParts &parts, uint32_t index)
{
    WindowMessage message = Message(cTSWinProcGrid::kMsgItemSelected, index);
    Log("picked " + N(catalog.Call<bool>(40, &parts.world.grid, &message)));
    LogCatalog(*catalog.get());
}
void Press(Tested<Catalog> &catalog, CollectionParts &parts, uint32_t button)
{
    WindowMessage message = Message(3, kButtonClicked, button);
    Log("pressed " + X(button) + ": " + N(catalog.Call<bool>(39, &parts.world.grid, &message)));
    LogCatalog(*catalog.get());
}
void Hear(Tested<Catalog> &catalog, uint32_t type, uint32_t types)
{
    Obj message("message");
    message.faces[cIGZMessage2Standard::kIid] = &message;
    message.Get<4>(type);
    message.Get<9>(types);
    Log("heard " + X(type) + " " + X(types) + ": " + N(catalog.CallFace<bool>(kTargetFace, 3, &message)) + ", references " +
        N(message.refs));
    LogCatalog(*catalog.get());
}

// ---- the catalog's object --------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcCollectionsCatalog_Object, 0x776d7e) // and 0x776eb0, 0x776f4b, 0x77783b, 0x777121
{
    CatalogStands stands;
    CheckInterfaces<Catalog>(ctx, "catalog", {cITSWinProcCollectionsCatalog::kIID, cITSWinProcGrid::kIID, Picture::kIID});
    const std::function<void(Catalog &, World &)> fill = [](Catalog &catalog, World &world) {
        for (const char *name : {"first", "second"})
            catalog.mCollections.push_back(nTSCASCore::BinRef(world.Make<Obj>(name).As<cIGZUnknown>()));
        Fill(world, catalog.mDeleteButton, "delete"), Fill(world, catalog.mEditButton, "edit");
        Fill(world, catalog.mWindow, "window");
        catalog.mSelectedIds.insert(1);
    };
    CheckDeleting<Catalog>(ctx, "catalog", fill);
    CheckLifetime<Catalog>(ctx, "catalog", fill, [](const Catalog &catalog) {
        const CollectionItemId &item = catalog.mItem;
        std::string line = "new: " + X(catalog.mFlags) + " " + X(catalog.mThumbnailScriptId) + " margins";
        for (int i = 0; i < 2; ++i) line += " " + N(catalog.mThumbMarginX[i]) + "," + N(catalog.mThumbMarginY[i]);
        line += ", " + N(static_cast<int32_t>(catalog.mGridRows)) + "x" + N(static_cast<int32_t>(catalog.mGridColumns)) +
            ", types " + X(catalog.mTypeMask) + ", hidden " + N(catalog.mShowsHidden) + ", item " + X(item.mProductType) + "/" +
            X(item.mSubType) + "/" + X(item.mId) + "/" + X(item.mReserved) + ", " + Count(catalog.mCollections.size()) +
            " listed, hears";
        for (uint32_t id : catalog.mMessageIds) line += " " + X(id);
        Log(line);
        Log(Names({catalog.mDeleteButton.Get(), catalog.mEditButton.Get(), catalog.mWindow.Get()}));
    });
}

DIFF_TEST(cTSWinProcCollectionsCatalog_Settings, 0x777aec) // and 0x777ad8, 0x777afd, 0x777b20, 0x777c53
{
    // The folded slots too: 0x6fea16 (GetItemCount) and the other getters and setters of a field.
    CatalogStands stands;
    CompareCatalogs(ctx, "settings", "script 0x1234", kSome, [](Tested<Catalog> &catalog, CollectionParts &parts) {
        const auto log = [&] {
            const Catalog &now = *catalog.get();
            Log(N(static_cast<int32_t>(now.mGridRows)) + "x" + N(static_cast<int32_t>(now.mGridColumns)) + " types " +
                X(now.mTypeMask) + " hidden " + N(now.mShowsHidden) + " script " + X(now.mThumbnailScriptId) + " margins " +
                N(now.mThumbMarginX[0]) + "," + N(now.mThumbMarginY[0]) + " " + N(now.mThumbMarginX[1]) + "," +
                N(now.mThumbMarginY[1]) + " flags " + X(now.mFlags) + " item " + KeyText(U(&now.mItem)) + " window " +
                NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 3)) + " answers " +
                X(catalog.CallFace<uint32_t>(kCatalogFace, 15)) + " " + X(catalog.CallFace<uint32_t>(kCatalogFace, 14)) + " " +
                NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 16)) + " " + NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 17)) +
                " " + N(catalog.CallFace<int32_t>(kCatalogFace, 18)) + " " + N(catalog.Call<int32_t>(25)));
        };
        log();
        catalog.CallFace<void>(kCatalogFace, 5, 7u, 9u);
        catalog.CallFace<void>(kCatalogFace, 6, kLots);
        catalog.CallFace<void>(kCatalogFace, 12, 11, -4);
        catalog.CallFace<void>(kCatalogFace, 13, 0x1234u);
        SetItem(catalog, {{1, 2, 3, 4}});
        for (bool on : {true, true, false}) {
            catalog.CallFace<void>(kCatalogFace, 8, fuzz::DirtyBool(on, 8));
            catalog.CallFace<void>(kCatalogFace, 11, fuzz::DirtyBool(on, 11));
            log();
        }
        Attach(catalog, parts);
        log();
        Refresh(catalog);
        Pick(catalog, parts, 1);
        log();
        // The type mask of the third face's messages and the grid's own target do nothing.
        Log("other message " + N(catalog.CallFace<bool>(0xc, 3, static_cast<void *>(nullptr))));
        Detach(catalog, parts);
    });
}

DIFF_TEST(cTSWinProcCollectionsCatalog_Attach, 0x777ca1) // and 0x777db7
{
    CatalogStands stands;
    const auto attach = [](Tested<Catalog> &catalog, CollectionParts &parts) {
        catalog.CallFace<void>(kCatalogFace, 5, 3u, 5u);
        Attach(catalog, parts);
        for (int i = 0; i < 2; ++i)
            Log("rows " + N(static_cast<int32_t>(catalog->mRows[i])) + " cells " + N(static_cast<int32_t>(catalog->mMaxCells[i])));
        Log(Names({catalog->mDeleteButton.Get(), catalog->mEditButton.Get(), catalog->mWindow.Get()}));
        Detach(catalog, parts);
    };
    CompareCatalogs(ctx, "attach", "notify", kSome, attach);
    CompareCatalogs(ctx, "attach without buttons", "notify", [](CollectionParts &parts) { parts.world.grid.children.clear(); },
                    attach);
    CompareCatalogs(ctx, "attach to nothing", "attached 0", kSome, [](Tested<Catalog> &catalog, CollectionParts &) {
        Log("attached " + N(catalog.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
        Log("rows " + N(static_cast<int32_t>(catalog->mRows[1])) + Names({catalog->mDeleteButton.Get()}));
        // The catalog without its window: nobody is told.
        catalog.CallFace<void>(kCatalogFace, 9, 1u);
        catalog.CallFace<void>(kCatalogFace, 10, 1u);
        LogCatalog(*catalog.get());
    });
}

// ---- what it lists ---------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcCollectionsCatalog_Refresh, 0x7776ce) // and 0x777667, 0x777501, 0x777b32, 0x777601, 0x7779c6
{
    CatalogStands stands;
    for (uint32_t types : {kObjects, kLots, kCommunityLots, 0u, 0x80u, 0xffffffffu}) {
        for (bool hidden : {false, true}) {
            CompareCatalogs(ctx, "refresh for " + X(types) + ", hidden " + N(hidden), "accepted ", kSome,
                            [&](Tested<Catalog> &catalog, CollectionParts &parts) {
                                catalog.CallFace<void>(kCatalogFace, 6, types);
                                catalog.CallFace<void>(kCatalogFace, 8, fuzz::DirtyBool(hidden));
                                Attach(catalog, parts);
                                Refresh(catalog);
                                Refresh(catalog);
                                Detach(catalog, parts);
                            });
        }
    }
    CompareCatalogs(ctx, "refresh with a selection", "told root: 0x3 0x2cb0dc32", kSome,
                    [](Tested<Catalog> &catalog, CollectionParts &parts) {
                        catalog.CallFace<void>(kCatalogFace, 8, 1u);
                        parts.world.cellCount = 2;
                        Attach(catalog, parts);
                        Refresh(catalog);
                        Pick(catalog, parts, 3);
                        Refresh(catalog); // stays
                        std::swap(parts.bins[0], parts.bins[7]);
                        Refresh(catalog); // the same one, elsewhere
                        parts.bins.erase(parts.bins.begin() + 6);
                        Refresh(catalog);
                        parts.bins.erase(parts.bins.begin());
                        Refresh(catalog); // gone
                        Refresh(catalog);
                        Pick(catalog, parts, 1);
                        parts.lists = false;
                        Refresh(catalog); // no list at all
                        parts.lists = true;
                        Refresh(catalog);
                        Pick(catalog, parts, 1);
                        parts.supportObj = nullptr;
                        Refresh(catalog);
                        Refresh(catalog);
                    });
    // Keys that differ in one word only.
    for (int word = 0; word < 4; ++word) {
        CompareCatalogs(ctx, "refresh with near keys, word " + N(word), "selected 1", [](CollectionParts &parts) {
            for (const char *name : {"a", "b", "c"}) parts.Add(name, kObjects, 2).key = {{1, 2, 3, 4}};
        }, [word](Tested<Catalog> &catalog, CollectionParts &parts) {
            for (Bin *bin : {parts.bins[0], parts.bins[2]}) bin->key.words[word] += 0x10;
            Attach(catalog, parts);
            Refresh(catalog);
            Pick(catalog, parts, 1);
            Refresh(catalog);
        });
    }
    CompareCatalogs(ctx, "cells", "has chairs", kSome, [](Tested<Catalog> &catalog, CollectionParts &parts) {
        parts.bins[0]->hasItem = true;
        parts.world.cellCount = 4;
        SetItem(catalog, {{0, 0, 9, 0}});
        Attach(catalog, parts);
        Refresh(catalog);
        SetItem(catalog, {{0, 0, 0, 0}});
        Refresh(catalog);
        parts.supportObj = nullptr;
        cTSWinProcGrid::GridCell &cell = catalog->mCells[0], empty;
        for (int word = 0; word < 4; ++word) {
            KeyWords item{};
            item.words[word] = 1;
            SetItem(catalog, item);
            Log("filled " + N(catalog.Call<bool>(27, &cell, 0u)));
        }
        catalog->mCollections.clear();
        Log("filled " + N(catalog.Call<bool>(27, &cell, 0u)));
        Log("filled " + N(catalog.Call<bool>(27, &empty, 0u)));
        catalog.Call<void>(35, &cell);
        catalog.Call<void>(35, &empty);
    });
    CompareCatalogs(ctx, "an empty cell", "filled 0", kSome, [](Tested<Catalog> &catalog, CollectionParts &parts) {
        Attach(catalog, parts);
        Refresh(catalog);
        cTSWinProcGrid::GridCell empty;
        Log("filled " + N(catalog.Call<bool>(27, &empty, 0u)));
        Log("filled " + N(catalog.Call<bool>(27, &empty, 3u)));
    });
}

DIFF_TEST(cTSWinProcCollectionsCatalog_Selection, 0x777a3e) // and 0x776f6d, 0x777e03, 0x777c5e, 0x777554, 0x777567
{
    CatalogStands stands;
    for (uint32_t has : {0u, 1u, 3u, 0xffu}) {
        for (bool notify : {false, true}) {
            for (bool hasItem : {false, true}) {
                CompareCatalogs(ctx, "select, has " + X(has) + ", notify " + N(notify) + ", item " + N(hasItem), "selected", kSome,
                                [&](Tested<Catalog> &catalog, CollectionParts &parts) {
                                    parts.world.cellCount = 2;
                                    Attach(catalog, parts);
                                    Refresh(catalog);
                                    for (size_t i = 0; i < catalog->mCollections.size(); ++i)
                                        reinterpret_cast<Bin *>(catalog->mCollections[i].Get())->hasItem = has >> i & 1;
                                    if (hasItem) SetItem(catalog, {{0, 1, 0, 0}});
                                    const auto log = [&] {
                                        LogCatalog(*catalog.get());
                                        Log(X(catalog.CallFace<uint32_t>(kCatalogFace, 14)) + " " +
                                            NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 16)) + " " +
                                            NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 17)));
                                    };
                                    catalog.CallFace<void>(kCatalogFace, 9, fuzz::DirtyBool(notify, 9)), log();
                                    catalog.CallFace<void>(kCatalogFace, 10, fuzz::DirtyBool(notify, 10)), log();
                                    for (uint32_t index : {2u, 0u, 0u, 99u}) Pick(catalog, parts, index), log();
                                    catalog.CallFace<void>(kCatalogFace, 9, fuzz::DirtyBool(!notify, 9)), log();
                                    parts.supportObj = nullptr;
                                    catalog.CallFace<void>(kCatalogFace, 9, fuzz::DirtyBool(notify, 9)), log();
                                    catalog->mCollections.clear();
                                    log();
                                    catalog.CallFace<void>(kCatalogFace, 9, fuzz::DirtyBool(notify, 9)), log();
                                });
            }
        }
    }
    CompareCatalogs(ctx, "pick unattached", "picked 0", kSome, [](Tested<Catalog> &catalog, CollectionParts &parts) {
        Pick(catalog, parts, 0);
        catalog->mCollections.push_back(nTSCASCore::BinRef(parts.bins[0]->As<cIGZUnknown>()));
        Pick(catalog, parts, 0);
        catalog.CallFace<void>(kCatalogFace, 10, 1u);
        LogCatalog(*catalog.get());
    });
}

// ---- its buttons -----------------------------------------------------------------------------------------------------

struct Answers {
    const char *name;
    void (*change)(CollectionParts &);
};
const Answers kAnswers[] = {
    {"yes", [](CollectionParts &) {}},
    {"no", [](CollectionParts &p) { p.world.dialogAnswer = 1; }},
    {"cancelled", [](CollectionParts &p) { p.runs = false; }},
    {"no name", [](CollectionParts &p) { p.hasName = false; }},
    {"no icon", [](CollectionParts &p) { p.hasIcon = false; }},
    {"neither", [](CollectionParts &p) { p.hasName = p.hasIcon = false; }},
    {"nothing changes", [](CollectionParts &p) { p.renames = p.changesIcon = p.changesFlags = false; }},
    {"name changes", [](CollectionParts &p) { p.changesIcon = p.changesFlags = false; }},
    {"icon changes", [](CollectionParts &p) { p.renames = p.changesFlags = false; }},
    {"flags change", [](CollectionParts &p) { p.renames = p.changesIcon = false; }},
    {"not made", [](CollectionParts &p) { p.creates = false; }},
    {"no dialogs", [](CollectionParts &p) { p.dialogsObj = nullptr; }},
    {"no dialog", [](CollectionParts &p) { p.dialogObj = p.sortDialogObj = nullptr; }},
    {"no support", [](CollectionParts &p) { p.supportObj = nullptr; }},
    {"no services", [](CollectionParts &p) {
         p.world.services.erase({0x0bd09b0b, 0xebd09b07});
         p.world.cells.Set(0x10cc2a0, nullptr);
     }},
    {"support goes", [](CollectionParts &p) { p.during = [&p] { p.supportObj = nullptr; }; }},
};

DIFF_TEST(cTSWinProcCollectionsCatalog_Buttons, 0x777d2e) // and 0x776f81, 0x777153, 0x777385, 0x7778a1, 0x7776b1, 0x7779a3
{
    CatalogStands stands;
    for (uint32_t types : {kObjects, kLots, kCommunityLots, 0u, 0x700u}) {
        for (const Answers &answers : kAnswers) {
            for (int selected : {-1, 0, 1}) {
                CompareCatalogs(ctx, "buttons for " + X(types) + ", " + answers.name + ", selected " + N(selected), "pressed", kSome,
                                [&](Tested<Catalog> &catalog, CollectionParts &parts) {
                                    parts.world.Text_(0x7fa7dc7c, 0xaa, 8, "title");
                                    parts.world.Text_(0x7fa7dc7c, 0xaa, 0xb, "question");
                                    parts.world.dialogAnswer = kYes;
                                    catalog.CallFace<void>(kCatalogFace, 6, types);
                                    Attach(catalog, parts);
                                    Refresh(catalog);
                                    if (selected >= 0) Pick(catalog, parts, static_cast<uint32_t>(selected));
                                    answers.change(parts);
                                    Obj *const support = parts.supportObj;
                                    for (uint32_t button : {kEdit, kDelete, kNew, kSort, kDelete, kEdit, 0xf005u, 0u}) {
                                        parts.supportObj = support;
                                        Press(catalog, parts, button);
                                    }
                                    Detach(catalog, parts);
                                });
            }
        }
    }
    CompareCatalogs(ctx, "delete without a toolbar", "pressed 0xf002: 1", kSome, [](Tested<Catalog> &catalog, CollectionParts &parts) {
        Attach(catalog, parts);
        Refresh(catalog);
        Pick(catalog, parts, 1);
        parts.world.cells.Set(0x10cc28c, nullptr);
        Press(catalog, parts, kDelete);
    });
    CompareCatalogs(ctx, "delete null entry", "pressed 0xf002: 1", kSome, [](Tested<Catalog> &catalog, CollectionParts &parts) {
        parts.world.Text_(0x7fa7dc7c, 0xaa, 8, "title");
        parts.world.Text_(0x7fa7dc7c, 0xaa, 0xb, "question");
        parts.world.dialogAnswer = kYes;
        Attach(catalog, parts);
        Refresh(catalog);
        Pick(catalog, parts, 0);
        catalog->mCollections[0] = nTSCASCore::BinRef();
        Press(catalog, parts, kDelete);
    });
}

DIFF_TEST(cTSWinProcCollectionsCatalog_Messages, 0x7772c6)
{
    CatalogStands stands;
    for (uint32_t types : {kObjects, kLots}) {
        CompareCatalogs(ctx, "messages for " + X(types), "heard 0x9162ed11", kSome, [&](Tested<Catalog> &catalog, CollectionParts &parts) {
            catalog.CallFace<void>(kCatalogFace, 6, types);
            Attach(catalog, parts);
            Refresh(catalog);
            Pick(catalog, parts, 0);
            for (uint32_t id : {kCreatedMessage, kDeletedMessage, kEditMessage, kEditMessage + 1, 0u})
                for (uint32_t data : {kObjects, kCommunityLots, 0u}) Hear(catalog, id, data);
            Obj other("other message"); // no message of the framework
            Log("heard " + N(catalog.CallFace<bool>(kTargetFace, 3, &other)));
            Log("heard " + N(catalog.CallFace<bool>(kTargetFace, 3, static_cast<void *>(nullptr))));
            parts.world.root.flags = 0;
            Hear(catalog, kCreatedMessage, 0xffffffff);
            parts.world.root.flags = 1, parts.world.grid.flags = 0;
            Hear(catalog, kEditMessage, 0xffffffff);
            Detach(catalog, parts);
            Log("heard " + N(catalog.CallFace<bool>(kTargetFace, 3, static_cast<void *>(nullptr))));
            Hear(catalog, 0, 0);
        });
    }
}

// ---- whatever may happen to a catalog --------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcCollectionsCatalog_Random, 0x7776ce) // and the rest of the catalog
{
    CatalogStands stands;
    uint64_t kept = 0, lost = 0, disabled = 0;
    for (uint32_t seed : fuzz::Seeds(250)) {
        CompareCatalogs(ctx, "random " + N(static_cast<int32_t>(seed)), "lists", [](CollectionParts &) {},
                        [&](Tested<Catalog> &catalog, CollectionParts &parts) {
            std::mt19937 rng(seed);
            const auto pick = [&rng](uint32_t count) { return static_cast<uint32_t>(rng() % count); };
            constexpr uint32_t kTypes[] = {kObjects, kLots, kCommunityLots, 0x80, 0};
            const auto add = [&] {
                difftest::NotCounted quiet;
                Bin &bin = parts.Add("bin" + Count(parts.world.made.size()), kTypes[pick(4)], pick(16));
                bin.hasItem = pick(2) != 0;
                if (pick(3) == 0 && parts.bins.size() > 1) bin.key = parts.bins[0]->key; // twice in the list
            };
            for (uint32_t i = pick(12); i; --i) add();
            parts.world.cellCount = pick(5);
            parts.world.Text_(0x7fa7dc7c, 0xaa, 8, "title");
            parts.world.Text_(0x7fa7dc7c, 0xaa, 0xb, "question");
            Attach(catalog, parts);
            for (int step = 0; step < 25; ++step) {
                switch (pick(12)) {
                case 0: catalog.CallFace<void>(kCatalogFace, 6, kTypes[pick(5)]); break;
                case 1: catalog.CallFace<void>(kCatalogFace, 8, fuzz::DirtyBool(pick(2) != 0, step)); break;
                case 2: SetItem(catalog, {{0, 0, pick(2), 0}}); break;
                case 3: catalog.CallFace<void>(kCatalogFace, 9, fuzz::DirtyBool(pick(2) != 0, step)); break;
                case 4: catalog.CallFace<void>(kCatalogFace, 10, fuzz::DirtyBool(pick(2) != 0, step)); break;
                case 5: case 6: Pick(catalog, parts, pick(8)); break;
                case 7: add(); break;
                case 8:
                    if (!parts.bins.empty()) parts.bins.erase(parts.bins.begin() + pick(static_cast<uint32_t>(parts.bins.size())));
                    break;
                case 9: {
                    const bool had = !catalog->mSelectedIds.empty();
                    Refresh(catalog);
                    if (had) ++(catalog->mSelectedIds.empty() ? lost : kept);
                    break;
                }
                case 10:
                    parts.world.dialogAnswer = pick(2) ? kYes : 0;
                    parts.runs = pick(4) != 0, parts.hasName = pick(4) != 0, parts.hasIcon = pick(4) != 0;
                    parts.renames = pick(2) != 0, parts.changesIcon = pick(2) != 0, parts.changesFlags = pick(2) != 0;
                    Press(catalog, parts, kNew + pick(5));
                    break;
                case 11: Hear(catalog, pick(2) ? kCreatedMessage : kEditMessage, kTypes[pick(5)]); break;
                }
                LogCatalog(*catalog.get());
            }
            for (Bin *bin : parts.bins) disabled += bin->hasItem;
            Detach(catalog, parts);
        });
    }
    fuzz::RequireOccurred(ctx, "a selection was kept", kept, 20);
    fuzz::RequireOccurred(ctx, "a selection was lost", lost, 20);
    fuzz::RequireOccurred(ctx, "a collection had the item", disabled, 50);
}

// ---- a collection in the grid ----------------------------------------------------------------------------------------

using PictureScenario = std::function<void(Tested<Picture> &, CollectionParts &, CellPanel &)>;

void ComparePictures(difftest::Context &ctx, const std::string &what, const std::string &expected,
                     const std::function<void(CollectionParts &, CellPanel &)> &build, const PictureScenario &scenario)
{
    std::unique_ptr<CollectionParts> parts;
    CellPanel *panel = nullptr;
    CompareRoutes<Picture>(
        ctx, what, expected,
        [&](InventoryWorld &world) {
            difftest::NotCounted quiet;
            parts = std::make_unique<CollectionParts>(world);
            parts->AddSome();
            panel = &world.AddPanel();
            build(*parts, *panel);
        },
        [&](Tested<Picture> &subject, InventoryWorld &) { scenario(subject, *parts, *panel); });
}
void SetCollection(Tested<Picture> &picture, Bin *bin, uint32_t index)
{
    picture.Member(0x7d4392, &Picture::SetCollection, reinterpret_cast<nTSCASCore::cITSBinInfo *>(bin), index);
    Log("shows " + NameOf(U(picture->mCollection.Get())) + " at " + N(picture.Call<int32_t>(25)) + " with button " +
        X(picture.Call<uint32_t>(29)) + ", " + Names({picture->mButton.Get(), picture->mPicture.Get(), picture->mPictureImage.Get()}));
}

DIFF_TEST(cTSWinProcCollectionThumbnail_Object, 0x7d40d9) // and 0x7d4117, 0x7d4174, 0x7d419d
{
    CatalogStands stands;
    CheckInterfaces<Picture>(ctx, "thumbnail", {Picture::kIID, cITSWinProcCollectionsCatalog::kIID});
    const std::function<void(Picture &, World &)> fill = [](Picture &picture, World &world) {
        Fill(world, picture.mPictureImage, "image"), Fill(world, picture.mCollection, "collection");
        Fill(world, picture.mButton, "button"), Fill(world, picture.mPicture, "picture");
    };
    CheckDeleting<Picture>(ctx, "thumbnail", fill);
    CheckLifetime<Picture>(ctx, "thumbnail", fill, [](const Picture &picture) {
        Log("index " + X(picture.mIndex) + " button " + X(picture.mButtonId) + " " +
            Names({picture.mPictureImage.Get(), picture.mCollection.Get(), picture.mButton.Get(), picture.mPicture.Get()}));
    });
}

DIFF_TEST(cTSWinProcCollectionThumbnail_Collection, 0x7d41cb) // and 0x7d4392, 0x7d4193, 0x7d43d1, 0x7d44e1, 0x7d4495, 0x75dc85
{
    CatalogStands stands;
    struct Variant {
        const char *name;
        std::function<void(CollectionParts &, CellPanel &)> change;
    };
    const Variant variants[] = {
        {"all there", [](CollectionParts &, CellPanel &) {}},
        {"no picture window", [](CollectionParts &, CellPanel &panel) { panel.Remove(panel.plainPicture), panel.Remove(panel.picture); }},
        {"no lot button", [](CollectionParts &, CellPanel &panel) {
             panel.window.children.erase(std::prev(panel.window.children.end(), 3));
         }},
        {"no object button", [](CollectionParts &, CellPanel &panel) { panel.window.children.pop_back(); }},
        {"buttons hidden", [](CollectionParts &, CellPanel &panel) {
             for (Obj *child : panel.window.children) child->win->flags = 0;
         }},
        {"no icon", [](CollectionParts &parts, CellPanel &) { parts.iconFound = false; }},
        {"an icon without an image", [](CollectionParts &parts, CellPanel &) { parts.hasIconImage = false; }},
        {"no resources", [](CollectionParts &parts, CellPanel &) { parts.world.cells.Set(0x10f51a8, nullptr); }},
        {"no names", [](CollectionParts &parts, CellPanel &) { parts.world.textsObj = nullptr; }},
        {"no resampling", [](CollectionParts &, CellPanel &) { gResamples = false; }},
        {"no blank", [](CollectionParts &, CellPanel &) { gHasBlank = false; }},
        {"a blank that fails", [](CollectionParts &, CellPanel &) { gBlankInits = false; }},
    };
    for (const Variant &variant : variants) {
        gResamples = gHasBlank = gBlankInits = true;
        ComparePictures(ctx, variant.name, "shows chairs", variant.change, [](Tested<Picture> &picture, CollectionParts &parts, CellPanel &panel) {
            Log("attached " + N(picture.Call<bool>(6, &panel.window, static_cast<void *>(nullptr))));
            Log(Names({picture->mWindow.Get(), picture->mButton.Get(), picture->mPicture.Get(), picture->mPictureImage.Get()}));
            for (size_t i = 0; i < parts.bins.size(); ++i) {
                SetCollection(picture, parts.bins[i], static_cast<uint32_t>(i) + 40);
                for (uint32_t button : {1u, 0xa1u, 0xb1u, 0u}) {
                    WindowMessage message = Message(3, kButtonClicked, button);
                    Log("clicked " + X(button) + ": " + N(picture.Call<bool>(13, &panel.window, &message)));
                }
            }
            WindowMessage other = Message(3, kButtonClicked + 1, 0xb1);
            Log("other command " + N(picture.Call<bool>(13, &panel.window, &other)));
            picture.Member(0x7d4193, &Picture::Clear);
            Log("cleared " + X(picture->mIndex) + " " + Names({picture->mCollection.Get()}));
            SetCollection(picture, parts.bins[2], 1);
            Log("detached " + N(picture.Call<bool>(7, &panel.window, static_cast<void *>(nullptr))));
            // The window and its controls stay the thumbnail's.
            Log(Names({picture->mWindow.Get(), picture->mButton.Get(), picture->mPicture.Get(), picture->mPictureImage.Get(),
                       picture->mCollection.Get()}));
        });
    }
    gResamples = gHasBlank = gBlankInits = true;
    ComparePictures(ctx, "without a window", "attached 0", [](CollectionParts &, CellPanel &) {},
                    [](Tested<Picture> &picture, CollectionParts &, CellPanel &) {
                        Log("attached " + N(picture.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
                        SetCollection(picture, nullptr, 5);
                        picture.Member(0x7d4193, &Picture::Clear);
                        Log("index " + X(picture->mIndex));
                    });
}

DIFF_TEST(GetCollectionName_Names, 0xb60b80)
{
    CatalogStands stands;
    const auto original = ctx.Original<bool(__cdecl *)(nTSCASCore::cITSBinInfo *, cIGZString *)>(0xb60b80);
    for (const bool hasTexts : {true, false}) {
        for (const uint32_t index : {0u, 1u, 7u, 0x7fffu, 0xfffeu, 0xffffu}) {
            std::vector<std::string> expected;
            for (const bool isOriginal : {true, false}) {
                InventoryWorld world(ctx);
                gLog.clear();
                if (!hasTexts) world.textsObj = nullptr;
                Bin bin("bin", kObjects, 2, index);
                auto *const collection = bin.As<nTSCASCore::cITSBinInfo>();
                for (nTSCASCore::cITSBinInfo *each : {collection, static_cast<nTSCASCore::cITSBinInfo *>(nullptr)}) {
                    cRZString name("as it was");
                    const bool found = isOriginal ? original(each, &name) : nTSCASCore::GetCollectionName(each, &name);
                    Log(N(found) + " '" + name.ToChar() + "'");
                }
                world.LogReferences();
                if (isOriginal) expected = gLog;
                else SameLogs(ctx, "name " + N(static_cast<int32_t>(index)), expected, gLog);
            }
        }
    }
}

} // namespace
