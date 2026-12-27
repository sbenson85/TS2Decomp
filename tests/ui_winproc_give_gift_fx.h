#pragma once
// The world of the gift dialog (tests/ui_winproc_give_gift.cpp, tests/ui_winproc_give_gift_catalog.cpp): the giver's
// inventory of tests/ui_inventory_fx.h with its objects, pictures and grid, and the receiver's, and the tree that says
// whether they take the gifts.
#include "ui_inventory_fx.h"
#include "ui_winproc_standalone_dialogs_fx.h"

#include "ui/cTSWinProcGiveGift.h"
#include "ui/cTSWinProcGiveGiftCatalog.h"
#include "ui/cTSWinProcGiveGiftThumbnail.h"

namespace vacdlg {

inline const ClassFacts kGiveGiftFacts{0x48, 0x6fdd62, 0x6fded3, {}};
inline const ClassFacts kGiftCatalogFacts{0x18c, 0x6fddd3, 0x6fdf8f, {}};
inline const ClassFacts kGiftThumbnailFacts{0x30, 0x6fde80, 0x6fdfce, {}};
template <> inline const ClassFacts &FactsOf<cTSWinProcGiveGift>() { return kGiveGiftFacts; }
template <> inline const ClassFacts &FactsOf<cTSWinProcGiveGiftCatalog>() { return kGiftCatalogFacts; }
template <> inline const ClassFacts &FactsOf<cTSWinProcGiveGiftThumbnail>() { return kGiftThumbnailFacts; }

// The grid's constructor takes its dialog, which it keeps and does not use. Unlike the others it is made on the heap, so
// that its deleting destructor can be called.
template <> class Subject<cTSWinProcGiveGiftCatalog> {
public:
    using T = cTSWinProcGiveGiftCatalog;

    Subject(difftest::Context &ctx, Route itsRoute) : route(itsRoute), mObject(static_cast<T *>(::operator new(T::kSize)))
    {
        std::memset(static_cast<void *>(mObject), 0, T::kSize);
        auto *const dialog = reinterpret_cast<cITSWinProcGiveGift *>(0x1111);
        if (route == Route::kOriginal) {
            ctx.Original<void *(__thiscall *)(void *, void *)>(FactsOf<T>().constructor)(mObject, dialog);
        } else {
            ::new (static_cast<void *>(mObject)) T(dialog);
        }
    }
    Subject(const Subject &) = delete;
    Subject &operator=(const Subject &) = delete;
    ~Subject()
    {
        if (mObject) End(1);
    }
    // The deleting destructor: what it lets go of, and whether it frees the grid.
    void End(uint32_t flags)
    {
        T *const object = std::exchange(mObject, nullptr);
        gLogReleases = true;
        difftest::FreeRecorder frees;
        void *const result = CallSlot<void *>(object, 5, flags);
        frees.Stop();
        gLogReleases = false;
        const bool freed = frees.Freed(object);
        Log(std::string(result == object ? "itself" : "another") + (freed ? ", freed" : ", kept"));
        if (!freed) ::operator delete(static_cast<void *>(object));
    }
    T *get() { return mObject; }
    T *operator->() { return mObject; }
    template <class R, class... A> R Call(unsigned slot, A... a) { return CallSlot<R>(mObject, slot, a...); }
    template <class R, class... A> R CallFace(uint32_t offset, unsigned slot, A... a)
    {
        return CallSlot<R>(reinterpret_cast<uint8_t *>(mObject) + offset, slot, a...);
    }

    const Route route;

private:
    T *mObject;
};

} // namespace vacdlg

namespace giftfx {

using namespace vacdlg;
using invfx::CellPanel;
using invfx::Item;
using invfx::kChairGuid;
using invfx::kClothesGuid;
using invfx::kLampGuid;
using invfx::kNoItem;
using invfx::kPricedGuid;
using invfx::Low8;
using GiveGift = cTSWinProcGiveGift;
using Catalog = cTSWinProcGiveGiftCatalog;
using Thumbnail = cTSWinProcGiveGiftThumbnail;

constexpr uint32_t kCatalogFace = 0x160;

// The receiver's inventory: what is moved into it. tests/ts_inventory.cpp tests cTSInventory's own way with it.
struct ReceivingInventory : invfx::Inventory {
    bool TransferToken(cITSInventory *from, int16_t index, bool copyProperties, bool moveObject) override
    {
        cITSInventoryToken *const token = (from->TokensBegin() + index)->Get();
        Log("receive " + N(index) + " of " + N(static_cast<int32_t>(from->TokensEnd() - from->TokensBegin())) + ": " +
            X(token->GetGuid()) + "/" + X(token->GetObjectId()) + "," + N(copyProperties) + "," + N(moveObject));
        return true;
    }
};

struct GiftWorld : invfx::InventoryWorld {
    static constexpr int16_t kReceiverId = 41, kBookId = 300;

    ReceivingInventory received;
    std::map<uint32_t, Obj *> behaviors; // of the kinds, by guid
    std::set<uint32_t> prevented;        // the kinds that can't be given
    bool areTaken = true;
    uint32_t treeOwnerId = 0x55550000u + kBookId;
    int32_t ownWords[2] = {kSimId, kReceiverId};
    std::vector<cRZAutoRefCount<cITSInventoryToken>> kept; // every token, so that none ends with the code under test

    explicit GiftWorld(difftest::Context &ctx) : InventoryWorld(ctx)
    {
        difftest::NotCounted quiet;
        Furnish();
        kept.assign(items.list.begin(), items.list.end());
        for (uint32_t guid : {kLampGuid, kChairGuid, kClothesGuid, kPricedGuid}) {
            Obj *&behavior = behaviors[guid];
            behavior = &Make<Obj>(Kind(guid).name + ".behavior");
            Kind(guid).GetObj<18>(behavior);
        }
        AddObject("spare lamp", 102, &Kind(kLampGuid));
        SetPrice(101, 70);
        SetPrice(102, 500);
        objects.on[16] = [this, create = objects.on[16]](const uint32_t *a) {
            const uint32_t id = create(a);
            SetPrice(static_cast<int16_t>(id), 1000 + static_cast<int16_t>(id));
            return id;
        };
        KeepQuiet(thumbnails, 37);
        KeepQuiet(thumbnails, 59);
        controller.On<47, 0>([](const uint32_t *) { return 0x5a5a0042u; });
        controller.On<241, 7>([this](const uint32_t *a) {
            uint16_t args[8];
            std::memcpy(args, reinterpret_cast<const void *>(a[3]), sizeof args);
            std::string line =
                "controller.Run(" + NameOf(a[0]) + "," + N(a[1]) + "," + reinterpret_cast<const char *>(a[2]) + ",[";
            for (uint16_t arg : args) line += N(arg) + ",";
            Log(line + "]," + N(a[4]) + "," + N(a[5]) + "," + N(a[6] & 0xff) + ")");
            for (uint32_t guid : prevented)
                if (a[0] == U(behaviors[guid])) return true;
            return false;
        });

        otherSim.inventory = &received;
        received.AddRef();
        otherSim.row = 61;
        byId[kReceiverId] = &otherSim;
        byId[-5] = &stackObject; // of the tree frame
        sim.On<47, 0>([](const uint32_t *) { return 0x5a5a0000u + kSimId; });
        sim.person.On<10, 2>([this](const uint32_t *a) { return a[0] == 0x50 && a[1] == 1 ? treeOwnerId : 0x66u; });
        stackObject.On<15, 1>([this](const uint32_t *a) {
            return a[0] < 2 ? 0x5a5a0000u | static_cast<uint16_t>(ownWords[a[0]]) : 0x77u;
        });
        Item &book = AddObject("book", kBookId, &Kind(kChairGuid));
        book.treeSim.On<15, 8>([this](const uint32_t *a) {
            uint16_t params[4];
            std::memcpy(params, reinterpret_cast<const void *>(a[5]), sizeof params);
            Log("book.CallTree(" + NameOf(a[0]) + "," + X(a[1]) + "," + X(a[2]) + "," + X(a[3]) + "," + N(a[4]) + ",[" +
                N(params[0]) + "," + N(params[1]) + "," + N(params[2]) + "," + N(params[3]) + "]," + N(a[6]) + "," + N(a[7]) +
                ")");
            return Low8(areTaken);
        });
    }
    ~GiftWorld()
    {
        TakeEverythingOut();
        difftest::NotCounted quiet;
        std::vector<cRZAutoRefCount<cITSInventoryToken>>().swap(kept);
    }
    cITSInventoryToken *AddItem(uint32_t guid, uint16_t flags, uint32_t record, const std::vector<int16_t> &properties = {})
    {
        difftest::NotCounted quiet;
        cITSInventoryToken *const token = InventoryWorld::AddItem(guid, flags, record, properties);
        kept.emplace_back(token);
        return token;
    }
    void SetPrice(int32_t objectId, int32_t price)
    {
        difftest::NotCounted quiet;
        Item &item = ObjectWithId(objectId);
        item.On<51, 0>([price](const uint32_t *) { return static_cast<uint32_t>(price); });
        item.wide[51] = item.table[51];
    }
    // What the fakes make on the way is no block of the code under test.
    static void KeepQuiet(Obj &object, int slot)
    {
        object.on[slot] = [inner = object.on[slot]](const uint32_t *a) {
            difftest::NotCounted quiet;
            return inner(a);
        };
    }
};

// The inventory's COM, for its empty images.
inline cIGZCOM *__cdecl StandGiftCOM()
{
    difftest::NotCounted quiet;
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        difftest::NotCounted quiet;
        return CallSlot<uint32_t>(invfx::StandCOM(), 3, a[0], a[1], a[2]);
    });
    return com.As<cIGZCOM>();
}

// ---- the grid --------------------------------------------------------------------------------------------------------

// The base grid's stand-in for the layout, for the cells of this catalog: the original leaves a new cell's item and place
// unset, and a cell that never had an item is compared with the selected one.
inline void __fastcall StandGiftLayout(cITSWinProcGrid *face, void *edx)
{
    auto *const grid = static_cast<cTSWinProcGrid *>(face);
    while (grid->mWindow && grid->mCells.size() < invfx::Here().cellCount) {
        cTSWinProcGrid::GridCell cell;
        const bool made = CallSlot<bool>(grid, 28, grid->mWindow.Get(), &cell);
        Log("new cell " + invfx::Count(grid->mCells.size()) + ": " + N(made) + " " + NameOf(U(cell.mWindow.Get())) +
            N(static_cast<bool>(cell.mWinProc)));
        if (!made) return;
        cRZAutoRefCount<cITSWinProcGiveGiftThumbnail> thumbnail;
        cell.mWinProc->QueryInterface(cITSWinProcGiveGiftThumbnail::kIID, thumbnail.AsPPVoid());
        thumbnail->SetItemIndex(kNoItem);
        CallSlot<void>(grid, 30, &cell, static_cast<uint32_t>(grid->mCells.size()));
        grid->mCells.push_back(cell);
    }
    invfx::StandUpdateLayout(face, edx);
}

struct GiftStands : invfx::InventoryStands {
    shape::StandIn giftCOM{0x1ae18d, &GZCOM, &StandGiftCOM};
    shape::StandIn giftLayout{0x747151,
                              shape::VirtualMemberCode(&cTSWinProcGrid::UpdateLayout,
                                                       static_cast<void *const *>(const_cast<void *>(cTSWinProcGrid::OwnGridVTable()))),
                              &StandGiftLayout};
};

} // namespace giftfx
