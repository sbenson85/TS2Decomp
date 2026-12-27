// Differential tests for the dialog in which the player picks objects a script offers (docs/subsystems/ui-game.md):
//   - cTSWinProcSelectItemsDialog  (0x1d0 bytes, vtables 0xded024, +8 0xded0f8, +0xc 0xded10c, +0x160 0xded120, +0x164 0xded13c)
//   - cTSWinProcObjectThumbnail    (0x30 bytes, vtables 0xded174, +8 0xded1dc), one of its cells
//   - GetObjectPrice               (0x6cb047)
//
// The world is the inventory panel's (tests/ui_inventory_fx.h), whose stand-ins for the larger bodies of cTSWinProcGrid this
// shares. A scenario runs on an object the original's constructor made, on ours through our tables, and on ours through the
// image's tables with the hook rows in them (tests/ui_inventory_routes.h). A small class of this file stands in on both sides
// for the product's callout (tests/ui_winproc_product_description_popup.cpp).
//
// Narrowings:
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: 0x6cba81 works the
//     price out twice (0x6cbbcb, 0x6cbc67), and 0x6cb311 looks the object table up again (0x6cb359).
//   - 0x6cba81 without the game state controller (0x6cbba9), and with a price but no catalogue (0x6cb067 in 0x6cb047), reads
//     through null; not run.
//   - 0x6cbfdc is not run without the COM, whose answer 0x6cc09e reads through unchecked.
#include "ui_inventory_routes.h"
#include "ui_winproc_panel_job_parts_fx.h"
#include "vt_pairs.h"

#include "ts/cTSCustomContentSupportProducts.h"
#include "ui/DialogPrimitiveParameters.h"
#include "ui/cITSWinProcProductDescriptionPopup.h"
#include "ui/cTSWinProcObjectThumbnail.h"
#include "ui/cTSWinProcSelectItemsDialog.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

using Dialog = cTSWinProcSelectItemsDialog;
using ObjectCell = cTSWinProcObjectThumbnail;

namespace invfx {

template <> const Facts &FactsFor<Dialog>()
{
    static const Facts facts{Dialog::kSize, 0x6cab36, 0x6caceb, false, &cTSWinProcSelectItemsDialog_Constructor,
                             {{0, Dialog::kOriginalVTable, 52},
                              {8, Dialog::kOriginalGridVTable, 4},
                              {0xc, Dialog::kOriginalMsgTargetVTable, 4},
                              {0x160, Dialog::kOriginalSelectItemsVTable, 6},
                              {0x164, Dialog::kOriginalObjectDialogVTable, 13}}};
    return facts;
}
template <> const Facts &FactsFor<ObjectCell>()
{
    static const Facts facts{ObjectCell::kSize, 0x6caadf, 0x6cac3b, false, &cTSWinProcObjectThumbnail_Constructor,
                             {{0, ObjectCell::kOriginalVTable, 25}, {8, ObjectCell::kOriginalFaceVTable, 14}}};
    return facts;
}

} // namespace invfx

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSelectItemsDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcSelectItemsDialog+8", Dialog::kOriginalGridVTable, &Dialog::OwnGridVTable},
    {"cTSWinProcSelectItemsDialog+12", Dialog::kOriginalMsgTargetVTable, &Dialog::OwnMsgTargetVTable},
    {"cTSWinProcSelectItemsDialog+352", Dialog::kOriginalSelectItemsVTable, &Dialog::OwnSelectItemsVTable},
    {"cTSWinProcSelectItemsDialog+356", Dialog::kOriginalObjectDialogVTable, &Dialog::OwnObjectDialogVTable},
    {"cTSWinProcObjectThumbnail+0", ObjectCell::kOriginalVTable, &ObjectCell::OwnVTable},
    {"cTSWinProcObjectThumbnail+8", ObjectCell::kOriginalFaceVTable, &ObjectCell::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kThumbnailFace = 8, kSelectFace = 0x160, kObjectFace = 0x164;
constexpr uint32_t kClicked = 0x287259f6, kToggled = 0x0cb38ba4;
constexpr uint32_t kAccept = 0xa000, kCancel = 0xa001, kRemainingText = 0x507f4b5e, kRemainingBar = 0x507f4b5f;
constexpr int16_t kOwnerId = 60;

// ---- the world -------------------------------------------------------------------------------------------------------

// A product of the catalogue with a price. The catalogue hands out its face as a product of an object, which leads to the
// product's own by the third entry of its virtual base table.
struct Goods : Product {
    int32_t price;
    struct Entry {
        void **vt = nullptr;
        const int32_t *bases = nullptr;
        int32_t offsets[3] = {};
    } entry;
    Goods(const std::string &label, int32_t itsPrice) : Product(label), price(itsPrice)
    {
        own.table[20] = reinterpret_cast<void *>(&GetPrice);
        entry.bases = entry.offsets;
        entry.offsets[1] = static_cast<int32_t>(U(&unknown) - U(&entry.bases));
        entry.offsets[2] = static_cast<int32_t>(U(&own) - U(&entry.bases));
    }
    static int32_t __fastcall GetPrice(Face *face, void *) { return static_cast<Goods *>(face->product)->price; }
};

struct LimitBar : jobfx::FillBar {
    explicit LimitBar(const std::string &label) : FillBar(label)
    {
        faces[0x8cb60e2d] = this;
        Note<9>("SetUpperLimit");
        Note<10>("SetLowerLimit");
    }
};

// What the inventory's world lacks: the objects a script offers, their catalogue, and the dialog's controls. The dialog's
// window is the inventory's grid.
struct Offer {
    InventoryWorld &world;
    Obj catalog{"catalog"}, states{"states"};
    Obj *catalogObj = &catalog, *statesObj = &states, *simulatorObj = &world.simulator;
    std::map<uint32_t, std::unique_ptr<Goods>> goods; // by the selector of the object
    std::unique_ptr<ObjectIds> ids = std::make_unique<ObjectIds>();
    Item *owner, *target;
    int16_t arguments[4] = {1, 1, 3, 5};
    bool isCommunityLot = false, hasBar = true, hasLanguage = true, calloutLoads = true;
    int32_t funds = 1000;
    Button accept{"accept", kAccept}, cancel{"cancel", kCancel};
    Win remainingText{"remainingText", kRemainingText}, barHost{"barHost", kRemainingBar};
    LimitBar bar{"bar"};
    std::vector<std::unique_ptr<Bitmap>> backgrounds;
    Buffer backgroundImage{"backgroundImage", 66, 17};
    bool hasBackgroundImage = true, renders = true;
    std::set<uint32_t> missingInCell;
    static inline Offer *sOffer = nullptr;

    explicit Offer(InventoryWorld &itsWorld) : world(itsWorld)
    {
        sOffer = this;
        world.cellCount = 4;
        world.globals.GetObj<3>(simulatorObj);
        world.globals.GetObj<16>(catalogObj);
        world.globals.GetObj<23>(statesObj);
        world.simulator.Get<29>(funds);
        states.On<18, 0>([this](const uint32_t *) { return Low8(isCommunityLot); });
        catalog.On<14, 1>([this](const uint32_t *a) {
            const auto found = goods.find(a[0]);
            return found == goods.end() ? 0u : U(&found->second->entry);
        });
        world.services[{0x441e5070, 0x54b7d5}] = &world.languages;
        world.services[{0x0bd09b0b, 0xebd09b07}] = &world.uiServices;
        world.languages.On<38, 1>([this](const uint32_t *) { return hasLanguage ? U(&world.language) : 0u; });
        world.language.On<18, 3>([](const uint32_t *a) {
            int64_t value;
            std::memcpy(&value, a, sizeof value);
            reinterpret_cast<cIGZString *>(a[2])->Copy(cRZString("#" + std::to_string(value)));
            return true;
        });
        world.thumbnails.On<34, 7>([this](const uint32_t *a) {
            Log("object picture(" + NameOf(a[0]) + "," + N(static_cast<int32_t>(a[1])) + "," + N(static_cast<int32_t>(a[2])) +
                "," + N(a[5] & 0xff) + "," + N(static_cast<int32_t>(a[6])) + ")");
            return world.Picture(renders, "picture of " + NameOf(a[0]), a[1], a[2], a[3], a[4]);
        });
        world.tweakPanel = [this](CellPanel &panel) { AddBackground(panel); };
        AddDialog();
        AddObjects();
        for (const Obj *object : std::initializer_list<const Obj *>{&catalog, &states, &bar, &bar.proc, &backgroundImage,
                                                                    &world.simulator, &world.language, &world.languages})
            world.watched.push_back(object);
        world.properties = {{"kFillByRow", "true"}, {"kRowCount", "2"}, {"kMinItemCount", "4"}, {"kItemMarginX", "7"},
                            {"kItemMarginY", "9"}};
    }
    ~Offer() { sOffer = nullptr; }

    void AddDialog()
    {
        for (const uint32_t script : {Dialog::kScript, Dialog::kBusinessScript}) world.scripts[script] = &world.grid;
        for (Button *button : {&accept, &cancel}) world.AddControl(*button);
        for (Win *window : {&remainingText, &barHost}) world.AddWindow(*window);
        for (Obj *part : std::initializer_list<Obj *>{&accept, &cancel, &remainingText, &barHost})
            world.collapsed.children.push_back(part);
        world.grid.On<3, 1>([](const uint32_t *a) {
            const auto &message = *reinterpret_cast<const WindowMessage *>(a[0]);
            Log("told " + X(message.id) + " " + X(message.param1) + "," + N(message.param2) + "," + N(message.param3));
            return true;
        });
        world.grid.width = 410, world.grid.height = 310;
        world.grid.screen[0] = 33, world.grid.screen[1] = 44, world.grid.screen[2] = 443, world.grid.screen[3] = 354;
    }
    void AddBackground(CellPanel &panel)
    {
        difftest::NotCounted quiet;
        backgrounds.push_back(std::make_unique<Bitmap>(panel.window.name + ".background", 1u));
        Bitmap &background = *backgrounds.back();
        background.image = hasBackgroundImage ? &backgroundImage : nullptr;
        background.On<8, 1>([&background](const uint32_t *a) {
            return Log(background.name + ".SetImageRect(" + jobfx::RectText(a[0]) + ")"), true;
        });
        world.AddControl(background);
        panel.window.children.push_back(&background);
        panel.plainPicture.window.On<104, 0>([&panel](const uint32_t *) {
            return Log(panel.plainPicture.window.name + ".SetNeedsRedraw"), 0u;
        });
        for (const uint32_t id : missingInCell) panel.Remove(*panel.window.Find(id, false));
    }
    // An object that costs `value`, or `sale` where it is for sale, and `price` in the catalogue (none for a negative one).
    template <int S> static void AddGetter(Item &item, std::function<uint32_t()> getter)
    {
        item.On<S, 0>([getter](const uint32_t *) { return getter(); });
        item.wide[S] = item.table[S];
    }
    Item &AddOffered(int16_t id, int32_t value, int32_t sale, bool forSale, int32_t price)
    {
        difftest::NotCounted quiet;
        const std::string label = "thing" + N(id);
        Selector &kind = world.AddKind(0x8000u + static_cast<uint16_t>(id), label + "Kind", 0x61);
        kind.On<49, 1>([label](const uint32_t *a) { return jobfx::HandText(a[0], label + "'s name"); });
        Item &item = world.AddObject(label, static_cast<uint16_t>(id), &kind);
        item.price = value;
        AddGetter<52>(item, [sale] { return static_cast<uint32_t>(sale); });
        AddGetter<124>(item, [forSale] { return Low8(forSale); });
        if (price >= 0) {
            goods[U(&kind)] = std::make_unique<Goods>(label + "Goods", price);
            world.watched.push_back(&goods[U(&kind)]->unknown);
        }
        ids->push_back(id);
        return item;
    }
    void AddObjects()
    {
        AddOffered(101, 70, 75, true, 80);
        AddOffered(102, 300, 310, false, 500);
        AddOffered(103, 499, 400, true, -1);
        AddOffered(104, 2000, 1500, true, 1000);
        AddOffered(105, 0, 5, false, 0);
        AddOffered(106, 1000, 1001, true, 999);
        ids->push_back(107); // nothing has that id
        AddOffered(108, 10, 11, true, 12).info = nullptr;
        Selector &kind = world.AddKind(0x9000, "ownerKind", 0x62);
        owner = &world.AddObject("owner", kOwnerId, &kind);
        target = &world.AddObject("dialogTarget", 61, &kind);
        for (Item *item : {owner, target}) {
            AddGetter<12>(*item, [item] { return Low16(item->id); });
            item->On<265, 1>([this, item](const uint32_t *a) {
                if ((a[0] & 0xffff) != 0) Log("list " + N(static_cast<int16_t>(a[0])));
                return item == owner ? U(ids.get()) : 0u;
            });
            item->wide[265] = item->table[265];
        }
        target->On<19, 1>([this](const uint32_t *a) {
            if (a[0] >= std::size(arguments)) std::abort(); // no such argument
            return Low16(static_cast<uint16_t>(arguments[a[0]]));
        });
        target->wide[19] = target->table[19];
    }
};

cIGZCOM *__cdecl StandBarCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        if (a[0] != 0x4bdf049e) return CallSlot<bool>(StandCOM(), 3, a[0], a[1], a[2]); // the inventory's world
        Log("make " + X(a[0]) + " " + X(a[1]));
        if (Offer::sOffer->hasBar) return Offer::sOffer->bar.Query(a[1], a[2]);
        Put(a[2], nullptr);
        return false;
    });
    return com.As<cIGZCOM>();
}

// The callout of a product, as the dialog knows it.
class FakeCallout : public cTSWinProcPopup, public cITSWinProcProductDescriptionPopup {
public:
    explicit FakeCallout(uint32_t script) : mScript(script) { Log("callout from " + X(script)); }
    ~FakeCallout() noexcept override { Log("callout gone"); }
    bool QueryInterface(uint32_t riid, void **ppv) override { return cTSWinProcPopup::QueryInterface(riid, ppv); }
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }
    uint32_t GetScriptInstance() override { return mScript; }
    bool LoadWindow() override { return Log("callout.LoadWindow"), Offer::sOffer->calloutLoads; }
    bool DestroyWindow() override { return Log("callout.DestroyWindow"), true; }
    void Hide() override { Log("callout.Hide"); }
    void Show() override
    {
        Log("callout.Show at " + N(mAnchorX) + "," + N(mAnchorY) + "," + N(static_cast<int32_t>(mAnchorWidth)) + ", beside " +
            N(mAvoidRect.left) + "," + N(mAvoidRect.top) + "," + N(mAvoidRect.right) + "," + N(mAvoidRect.bottom) + " in " +
            NameOf(U(mParentWindow.mObject)));
    }
    cITSWinProcPopup *GetPopup() override { return this; }
    void SetProduct(cITSProduct *product, bool available) override
    {
        Log("callout of " + reinterpret_cast<Product::Face *>(product)->product->name + ", available " + N(available));
    }
    void SetIsForCommunityLot(bool value) override { Log("callout.SetIsForCommunityLot(" + N(value) + ")"); }
    void SetUsesBusinessPrice(bool) override { Log("callout.SetUsesBusinessPrice"); } // the dialog does not call it
    void SetPrice(int32_t price) override { Log("callout.SetPrice(" + N(price) + ")"); }

private:
    uint32_t mScript;
};
static_assert(sizeof(FakeCallout) <= cTSWinProcProductDescriptionPopup::kSize);
void *__fastcall StandNewCallout(void *memory, void *, uint32_t script) { return ::new (memory) FakeCallout(script); }

struct OfferStands : InventoryStands {
    shape::StandIn barCOM{0x1ae18d, &GZCOM, &StandBarCOM};
    shape::StandIn callout{0x78144e, const_cast<uint8_t *>(&cTSWinProcProductDescriptionPopup_Constructor), &StandNewCallout};
};

using OfferTweak = std::function<void(Offer &)>;
const OfferTweak kPlain = [](Offer &) {};

// Runs `scenario(object, offer)` in a world with the objects on offer, changed by `tweak`.
template <class T, class Scenario>
void CompareOffers(difftest::Context &ctx, const std::string &what, const std::string &expected, const OfferTweak &tweak,
                   Scenario scenario)
{
    std::unique_ptr<Offer> offer;
    const Tweak build = [&](InventoryWorld &world) {
        offer.reset();
        offer = std::make_unique<Offer>(world);
        tweak(*offer);
    };
    CompareRoutes<T>(ctx, what, expected, build, [&](Tested<T> &subject, InventoryWorld &) { scenario(subject, *offer); });
}

// ---- the cell --------------------------------------------------------------------------------------------------------

std::string CellText(const ObjectCell &cell)
{
    return Names({cell.mWindow.Get(), cell.mThumbnails.Get(), cell.mObjectDefinitions.Get(), cell.mPicture.Get(),
                  cell.mBackground.Get(), cell.mButton.Get()}) +
           ", prices " + N(cell.mShowsPrice) + N(cell.mBusinessPrice) + ", object " + N(cell.mObjectId) + ", index " +
           N(static_cast<int32_t>(cell.mIndex));
}
void CellLife(Tested<ObjectCell> &cell, Offer &offer)
{
    CellPanel &panel = offer.world.AddPanel();
    const auto face = [&cell]<class... A>(unsigned slot, A... a) { cell.CallFace<void>(kThumbnailFace, slot, a...); };
    const auto uses = [&] {
        for (const int32_t id : {101, 0, 102, 103, 107, 108, -1}) {
            face(3, id);
            Log("object " + N(cell.CallFace<int32_t>(kThumbnailFace, 4)));
        }
        for (uint32_t options = 0; options < 4; ++options) {
            face(11, Low8(options & 1), Low8(options & 2));
            for (const int32_t id : {101, 102, 103, 105}) face(3, id);
        }
        face(12);
        for (const bool selected : {true, true, false, false, true}) {
            face(7, Low8(selected));
            Log("selected " + N(cell.CallFace<uint32_t>(kThumbnailFace, 8) & 0xff));
            for (const bool enabled : {false, true}) face(9, Low8(enabled));
        }
        for (uint32_t frame = 0; frame < 5; ++frame) face(10, frame);
        face(5, 0x71u);
        Log("index " + N(cell.CallFace<int32_t>(kThumbnailFace, 6)));
        Log("window " + NameOf(cell.CallFace<uint32_t>(kThumbnailFace, 13)));
        Log(CellText(*cell.get()));
    };
    const auto attach = [&](Win *window) {
        gLogReleases = true;
        Log("attached " + N(cell.Call<uint32_t>(6, window, static_cast<void *>(nullptr)) & 0xff));
        gLogReleases = false;
        Log(CellText(*cell.get()));
    };
    attach(nullptr);
    uses(); // no window
    attach(&panel.window);
    attach(&panel.window); // again
    uses();
    const uint32_t clicks[][3] = {{kClicked, 3, 1}, {kClicked, 3, 0}, {kClicked, 3, 2}, {kClicked, 2, 1}, {kClicked + 1, 3, 1}};
    for (const auto &click : clicks) {
        WindowMessage message = Message(WindowMessage::kCommand, click[0], click[1]);
        message.param3 = static_cast<int32_t>(click[2]);
        Log("click: " + N(cell.Call<uint32_t>(13, &panel.window, &message) & 0xff) + ", on " + N(panel.plainButton.isOn));
    }
    Log("detached " + N(cell.Call<uint32_t>(7, &panel.window, static_cast<void *>(nullptr)) & 0xff));
    Log(CellText(*cell.get()));
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

void LogDialog(Tested<Dialog> &dialog)
{
    const Dialog &d = *dialog.get();
    std::string line = "picked";
    for (const int32_t id : d.mPicked) line += " " + N(id);
    line += ", cells";
    for (const auto &entry : d.mThumbnails)
        line += " " + N(entry.first) + (entry.second && entry.second->IsSelected() ? "*" : "") +
                (entry.second ? "@" + N(static_cast<int32_t>(entry.second->GetIndex())) : "");
    Log(line + ", spent " + N(d.mSpent) + " of " + N(d.mFunds) + ", state " + N(static_cast<int32_t>(d.mState)) + ", showing " +
        N(d.mShowing) + ", callout " + N(static_cast<bool>(d.mDescription)));
}
void LogSettings(Tested<Dialog> &dialog)
{
    const Dialog &d = *dialog.get();
    Log("script " + X(d.mScriptInstance) + ", many " + N(d.mMultiSelect) + ", spends " + N(d.mSpendsFunds) + ", business " +
        N(d.mBusinessPrices) + ", most " + N(d.mMaxPicked) + " of " + N(d.mBarMaximum) + ", target " + NameOf(U(d.mTarget)) +
        ", list of " + NameOf(U(d.mListOwner)) + ", state " + N(static_cast<int32_t>(d.mState)) + ", flags " + X(d.mFlags) +
        ", rows " + N(static_cast<int32_t>(d.mRows[0])) + ", cells " + N(static_cast<int32_t>(d.mMaxCells[0])) + ", margins " +
        N(d.mThumbMarginX[0]) + "," + N(d.mThumbMarginY[0]) + ", " + N(static_cast<int32_t>(d.mProperties.mProperties.size())) +
        " properties, " + Names({d.mWindow.Get(), d.mAcceptBtn.Get(), d.mCancelBtn.Get(), d.mRemainingBar.Get()}));
}
void Bind(Tested<Dialog> &dialog, Offer &offer, uint8_t type)
{
    DialogPrimitiveParameters parameters{};
    parameters.mType = type;
    dialog.CallFace<void>(kObjectFace, 5, offer.target);
    dialog.CallFace<void>(kObjectFace, 6, offer.owner, &parameters);
}
// The player presses the button of a cell, or lets it go; the cell tells the dialog.
void Toggle(Tested<Dialog> &dialog, Offer &offer, int32_t id, bool on)
{
    const auto found = dialog->mThumbnails.find(id);
    if (found != dialog->mThumbnails.end() && found->second) {
        auto *const cell = static_cast<ObjectCell *>(found->second);
        if (cell->mButton) reinterpret_cast<Button *>(cell->mButton.Get())->isOn = on;
    }
    WindowMessage message = Message(WindowMessage::kCommand, kToggled, static_cast<uint32_t>(id));
    message.param3 = on;
    Log("-- " + N(id) + (on ? " on" : " off"));
    Log("answer " + N(dialog.Call<uint32_t>(13, &offer.world.grid, &message) & 0xff));
    LogDialog(dialog);
}
void Command(Tested<Dialog> &dialog, Win *window, uint32_t control)
{
    WindowMessage message = Message(WindowMessage::kCommand, kClicked, control);
    Log("-- control " + X(control));
    Log("answer " + N(dialog.Call<uint32_t>(39, window, &message) & 0xff));
    LogDialog(dialog);
}
bool ShowDialog(Tested<Dialog> &dialog)
{
    const uint32_t shown = dialog.CallFace<uint32_t>(kObjectFace, 8) & 0xff;
    Log("shown " + N(static_cast<int32_t>(shown)) + ", state " + N(dialog.CallFace<int32_t>(kObjectFace, 7)));
    return shown != 0;
}

struct Rules {
    int16_t spends, many;
    uint8_t type;
};
constexpr Rules kAllRules[] = {{0, 0, 0}, {0, 1, 0}, {1, 0, 0}, {1, 1, 0}, {1, 0, 0x2c}, {1, 1, 0x2b}};

// A dialog shown and closed again, with what `use` does while it is open.
template <class Use>
void CompareOpen(difftest::Context &ctx, const std::string &what, const std::string &expected, const OfferTweak &tweak,
                 uint8_t type, Use use)
{
    CompareOffers<Dialog>(ctx, what, expected, tweak, [&](Tested<Dialog> &dialog, Offer &offer) {
        Bind(dialog, offer, type);
        LogSettings(dialog);
        offer.world.modal = [&] {
            LogSettings(dialog);
            LogDialog(dialog);
            use(dialog, offer);
        };
        ShowDialog(dialog);
        LogSettings(dialog);
        LogDialog(dialog);
        std::string left = "left";
        if (offer.ids)
            for (const int16_t id : *offer.ids) left += " " + N(id);
        Log(left);
    });
}
void CommonUse(Tested<Dialog> &dialog, Offer &offer)
{
    for (const int32_t id : {101, 102, 101, 103, 107, 104}) Toggle(dialog, offer, id, true);
    dialog.Call<void>(26, 1u); // the next page
    LogDialog(dialog);
    for (const int32_t id : {105, 108}) Toggle(dialog, offer, id, true);
    for (const int32_t id : {102, 105, 999, 101, 103, 104, 108, 107}) Toggle(dialog, offer, id, false);
    Toggle(dialog, offer, 106, true);
    dialog.Call<void>(26, 0u);
    Command(dialog, &offer.world.grid, kAccept);
}

} // namespace

DIFF_TEST(TSObjectThumbnail_GetObjectPrice, 0x6cb047)
{
    OfferStands stands;
    int compared = 0;
    for (const Route route : {Route::kOriginal, Route::kHooked}) {
        InventoryWorld world(ctx);
        Offer offer(world);
        for (const int32_t id : {101, 102, 103, 104, 105, 106}) {
            for (const bool business : {false, true}) {
                const auto price = [&](Route on) {
                    return livefx::CallFree<int32_t>(ctx, on, 0x6cb047, world.byId.at(id), Low8(business));
                };
                Expect(ctx, static_cast<uint32_t>(price(Route::kOriginal)), static_cast<uint32_t>(price(route)),
                       "price of " + N(id) + (business ? " in a business" : ""));
                compared += price(route) != 0;
            }
        }
    }
    fuzz::RequireOccurred(ctx, "something cost money", compared);
}

DIFF_TEST(TSWinProcObjectThumbnail_Lifetime, 0x6caadf) // and 0x6cac3b, 0x6cadb1, 0x6cb254
{
    OfferStands stands;
    CheckInterfaces<ObjectCell>(ctx, "cell", {ObjectCell::cITSWinProcObjectThumbnail::kIid});
    const auto fill = [](ObjectCell &cell, World &world) {
        Fill(world, cell.mWindow, "window");
        Fill(world, cell.mThumbnails, "thumbnails");
        Fill(world, cell.mObjectDefinitions, "definitions");
        Fill(world, cell.mPicture, "picture");
        Fill(world, cell.mBackground, "background");
        Fill(world, cell.mButton, "button");
    };
    CheckLifetime<ObjectCell>(ctx, "cell", fill, [](const ObjectCell &cell) { Log(CellText(cell)); });
    CheckDeleting<ObjectCell>(ctx, "cell", fill);
}

DIFF_TEST(TSWinProcObjectThumbnail_Life, 0x6cbee3) // and 0x6cc449, 0x6cc21e, 0x6cb677, 0x6cb773, 0x6cb189, 0x6cb62b,
{                                                  // 0x6cb58e, 0x6cb7b0, 0x6cb311
    OfferStands stands;
    const auto compare = [&](const std::string &what, const std::string &expected, const OfferTweak &tweak) {
        CompareOffers<ObjectCell>(ctx, "cell, " + what, expected, tweak, &CellLife);
    };
    compare("as it is", "cell0.plainButton.SetTooltip(thing101's name: $75)", kPlain);
    compare("a price of the catalogue", "cell0.plainButton.SetTooltip(thing101's name: $80)", kPlain);
    compare("the background's columns", "cell0.background.SetImageRect([32,0,48,17])", kPlain);
    for (const uint32_t id : {1u, 2u, 3u})
        compare("without " + X(id), "attached 1", [id](Offer &offer) { offer.missingInCell = {id}; });
    compare("no image", "attached 1", [](Offer &offer) { offer.hasBackgroundImage = false; });
    compare("no picture", "plainPicture.win.Hide", [](Offer &offer) { offer.renders = false; });
    compare("no picture service", "attached 1", [](Offer &offer) { offer.world.havePictureService = false; });
    compare("no UI services", "attached 1",
            [](Offer &offer) { offer.world.cells.Set(0x10cc2a0, nullptr), offer.world.services.clear(); });
    compare("no definitions", "attached 1", [](Offer &offer) { offer.world.definitionsObj = nullptr; });
    compare("no objects", "attached 1", [](Offer &offer) { offer.world.objectsObj = nullptr; });
    compare("no globals", "attached 1", [](Offer &offer) { offer.world.cells.Set(0x10cc288, nullptr); });
}

DIFF_TEST(TSWinProcSelectItemsDialog_Lifetime, 0x6cab36) // and 0x6caceb, 0x6cadd0, 0x6cb299, 0x6caf7d
{
    OfferStands stands;
    CheckInterfaces<Dialog>(ctx, "dialog", {Dialog::cITSWinProcSelectItemsDialog::kIid, cITSObjectDialog::kIID, cITSWinProcGrid::kIID});
    const auto fill = [](Dialog &dialog, World &world) {
        Fill(world, dialog.mAcceptBtn, "acceptButton");
        Fill(world, dialog.mCancelBtn, "cancelButton");
        Fill(world, dialog.mRemainingBar, "remainingBar");
        Fill(world, dialog.mDescription, "description");
        dialog.mPicked = {1, 2, 3};
        dialog.mThumbnails[4] = nullptr;
        dialog.mProperties.SetProperty("name", "a value that is too long to be kept in its place");
    };
    const auto state = [](const Dialog &dialog) {
        Log("script " + X(dialog.mScriptInstance) + ", " + N(dialog.mMultiSelect) + N(dialog.mSpendsFunds) + N(dialog.mShowing) +
            N(dialog.mBusinessPrices) + ", " + N(dialog.mFunds) + "," + N(dialog.mSpent) + "," + N(dialog.mMaxPicked) + "," +
            N(dialog.mBarMaximum) + ", " + Count(dialog.mPicked.size()) + "," + Count(dialog.mThumbnails.size()) + "," +
            Count(dialog.mProperties.mProperties.size()) + ", state " + N(static_cast<int32_t>(dialog.mState)) + ", " +
            Names({dialog.mAcceptBtn.Get(), dialog.mCancelBtn.Get(), dialog.mRemainingBar.Get(), dialog.mDescription.Get(),
                   dialog.mTarget, dialog.mListOwner}));
    };
    CheckLifetime<Dialog>(ctx, "dialog", fill, state);
    CheckDeleting<Dialog>(ctx, "dialog", fill);

    for (const Route route : {Route::kOriginal, Route::kHooked}) {
        InventoryWorld world(ctx);
        difftest::AllocationCounter counter;
        auto *const face = livefx::CallFree<uint8_t *>(ctx, route, 0x6caf7d);
        const auto side = route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
        ++ctx.cases;
        if (!vtpair::IsTableOf(vtpair::WordAt(face - kSelectFace), side, Dialog::kOriginalVTable))
            ctx.Fail("%s: no dialog", RouteName(route));
        void *out = nullptr;
        ++ctx.cases;
        if (!CallSlot<bool>(face, 0, cITSWinProcSelectItemsDialog::kIid, &out) || out != face)
            ctx.Fail("%s: not the face it hands out", RouteName(route));
        Expect(ctx, 0, CallSlot<uint32_t>(face, 2), "references"); // the last one deletes it
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), std::string("blocks left by ") + RouteName(route));
    }
}

DIFF_TEST(TSWinProcSelectItemsDialog_Bind, 0x6cb6a6) // and 0x6cb580, 0x6cb66d, 0x6cb578, 0x6cafc8, 0x6cb022
{
    OfferStands stands;
    CompareOffers<Dialog>(ctx, "bind", "script 0xabba9100", kPlain, [](Tested<Dialog> &dialog, Offer &offer) {
        DialogPrimitiveParameters parameters{};
        const auto bind = [&](Item *owner) {
            dialog->mState = 9;
            dialog.CallFace<void>(kObjectFace, 6, owner, &parameters);
            LogSettings(dialog);
            Log("items " + N(dialog.Call<int32_t>(25)));
        };
        bind(offer.owner); // no target
        dialog->mState = 9;
        dialog.CallFace<void>(kObjectFace, 5, offer.target);
        LogSettings(dialog);
        Log("target " + NameOf(dialog.CallFace<uint32_t>(kObjectFace, 12)));
        bind(nullptr);
        const int16_t arguments[][4] = {{1, 1, 3, 5}, {0, 1, -1, 0x7fff}, {2, 2, 0, 0}, {1, 0, 4, -6}, {-1, 257, 100, 100}};
        for (const auto &set : arguments) {
            std::copy(std::begin(set), std::end(set), offer.arguments);
            for (const uint8_t type : {0, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0xab, 0xff}) {
                parameters.mType = type;
                bind(offer.owner);
            }
        }
        bind(offer.target); // without a list
        offer.world.objectsObj = nullptr;
        bind(offer.owner);
        dialog.CallFace<void>(kSelectFace, 4, Low8(true));
        dialog.CallFace<void>(kSelectFace, 5, Low8(false));
        LogSettings(dialog);
        dialog.CallFace<void>(kSelectFace, 4, Low8(false));
        dialog.CallFace<void>(kSelectFace, 5, Low8(true));
        LogSettings(dialog);
        Log("object dialog at +" + X(dialog.CallFace<uint32_t>(kSelectFace, 3) - U(dialog.get())));
        dialog.CallFace<void>(kObjectFace, 3, 1u);
        dialog.CallFace<void>(kObjectFace, 4, 1u);
        dialog.CallFace<void>(kObjectFace, 10);
        Log("state " + N(dialog.CallFace<int32_t>(kObjectFace, 7)));
        auto *const name = dialog.CallFace<cRZString *>(kObjectFace, 11);
        Log("name '" + std::string(name->ToChar()) + "', the same " + N(name == dialog.CallFace<cRZString *>(kObjectFace, 11)));
    });
    CompareOffers<Dialog>(ctx, "bind without globals", "script 0x2cb242f6",
                          [](Offer &offer) { offer.world.cells.Set(0x10cc288, nullptr); },
                          [](Tested<Dialog> &dialog, Offer &offer) {
                              Bind(dialog, offer, 0);
                              LogSettings(dialog);
                          });
}

DIFF_TEST(TSWinProcSelectItemsDialog_Show, 0x6cb8d0) // and 0x6cb0be, 0x6cbfdc, 0x6cc48c, 0x6cae2b, 0x6cb7c1, 0x6cb55a
{
    OfferStands stands;
    const auto show = [&](const std::string &what, const std::string &expected, const OfferTweak &tweak) {
        CompareOpen(ctx, "show, " + what, expected, tweak, 0, &CommonUse);
    };
    show("as it is", "grid.MoveTo(307,306)", kPlain);
    show("a picked one", "left -1 -1", kPlain);
    show("no script", "shown 0", [](Offer &offer) { offer.world.scriptsLoad = false; });
    show("no window in the script", "shown 0", [](Offer &offer) { offer.world.scripts[Dialog::kScript] = nullptr, offer.world.makePanel = nullptr; });
    show("no parent", "shown 1", [](Offer &offer) { offer.world.grid.parent = nullptr; });
    show("no host face", "shown 0", [](Offer &offer) { offer.world.grid.faces.erase(kIidWinGen); });
    show("no window manager", "shown 0", [](Offer &offer) { offer.world.services.erase({0xa417445e, 0x5a4}); });
    show("no main window", "shown 1", [](Offer &offer) { offer.world.mainWindow = nullptr; });
    show("no toolbar", "shown 1", [](Offer &offer) { offer.world.cells.Set(0x10cc28c, nullptr); });
    show("no simulator", "of 0", [](Offer &offer) { offer.simulatorObj = nullptr; });
    show("no fill bar", "shown 1", [](Offer &offer) { offer.hasBar = false; });
    show("no properties", "shown 1", [](Offer &offer) { offer.world.haveProperties = false; });
    show("by column", "shown 1", [](Offer &offer) { offer.world.properties["kFillByRow"] = "false"; });
    show("no language", "shown 1", [](Offer &offer) { offer.hasLanguage = false; });
    show("no list", "shown 1", [](Offer &offer) { offer.ids.reset(); });
    show("no callout", "callout gone", [](Offer &offer) { offer.calloutLoads = false; });
    show("a community lot", "callout.SetIsForCommunityLot(1)", [](Offer &offer) { offer.isCommunityLot = true; });
    for (const uint32_t id : {kAccept, kCancel, kRemainingText, kRemainingBar})
        show("without " + X(id), "shown 1", [id](Offer &offer) {
            std::erase_if(offer.world.collapsed.children, [id](const Obj *child) { return child->win->id == id; });
        });
    for (const uint32_t id : {1u, 2u, 3u})
        show("cells without " + X(id), "shown 1", [id](Offer &offer) { offer.missingInCell = {id}; });
    show("no window for a cell", "shown 1", [](Offer &offer) { offer.world.makePanel = nullptr; });

    // Shown while it is open, and again after it was closed.
    CompareOffers<Dialog>(ctx, "shown twice", "shown 0", kPlain, [](Tested<Dialog> &dialog, Offer &offer) {
        Bind(dialog, offer, 0);
        offer.world.modal = [&] { Log("inside"), ShowDialog(dialog), LogDialog(dialog); };
        ShowDialog(dialog);
        LogDialog(dialog);
        Log("load " + N(dialog.Call<uint32_t>(46) & 0xff));
    });
    CompareOffers<Dialog>(ctx, "closed before it opens", "state 5", kPlain, [](Tested<Dialog> &dialog, Offer &offer) {
        Bind(dialog, offer, 0);
        dialog.CallFace<void>(kObjectFace, 9);
        LogDialog(dialog);
        for (const unsigned slot : {49u, 50u}) Log("answer " + N(dialog.Call<uint32_t>(slot) & 0xff));
        dialog.Call<void>(51, Low8(true));
        dialog.Call<void>(48, 101, Low8(false));
        LogDialog(dialog);
    });
    CompareOffers<Dialog>(ctx, "attached to nothing", "attached 0", kPlain, [](Tested<Dialog> &dialog, Offer &) {
        Log("attached " + N(dialog.Call<uint32_t>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr)) & 0xff));
        LogSettings(dialog);
    });
}

DIFF_TEST(TSWinProcSelectItemsDialog_Choose, 0x6cc271) // and 0x6cbcc0, 0x6cae0c, 0x6cbdc1, 0x6cba81, 0x6caf5b, 0x6cb1bf,
{                                                      // 0x6cb198, 0x6cadf2, 0x6cc1e3
    OfferStands stands;
    for (const Rules &rules : kAllRules) {
        const std::string what = "spends " + N(rules.spends) + ", many " + N(rules.many) + ", type " + X(rules.type);
        const OfferTweak tweak = [&](Offer &offer) { offer.arguments[0] = rules.spends, offer.arguments[1] = rules.many; };
        CompareOpen(ctx, what, "callout.Show at 33,44,410", tweak, rules.type, &CommonUse);
        CompareOpen(ctx, what + ", cancelled", "winMgr.SendInputEvent(0xf,grid,0)", tweak, rules.type,
                    [](Tested<Dialog> &dialog, Offer &offer) {
                        Toggle(dialog, offer, 101, true);
                        Command(dialog, nullptr, kAccept);
                        Command(dialog, nullptr, kCancel);
                        Command(dialog, &offer.world.grid, kCancel);
                    });
        CompareOpen(ctx, what + ", closed by the script", "winMgr.SendInputEvent(0xf,grid,0)", tweak, rules.type,
                    [](Tested<Dialog> &dialog, Offer &offer) {
                        Toggle(dialog, offer, 102, true);
                        dialog.CallFace<void>(kObjectFace, 9);
                        Log("state " + N(dialog.CallFace<int32_t>(kObjectFace, 7)));
                    });
    }
    // The dialog's functions by themselves, some of which only its own code calls.
    CompareOpen(ctx, "parts", "afford 1", kPlain, 0, [&ctx](Tested<Dialog> &dialog, Offer &offer) {
        for (const bool picked : {false, true}) {
            if (picked) Toggle(dialog, offer, 101, true);
            WindowMessage neither = Message(WindowMessage::kCommand, kToggled, 101);
            neither.param3 = 2; // not on, so off
            Log("answer " + N(dialog.Call<uint32_t>(13, &offer.world.grid, &neither) & 0xff));
            LogDialog(dialog);
        }
        for (const bool many : {false, true}) {
            dialog->mMultiSelect = many;
            for (const int32_t spent : {0, 400, 1000, 1200, -5}) {
                dialog->mSpent = spent;
                for (const int32_t price : {0, 1, 600, 601, 1000, 1001})
                    Log("afford " + N(livefx::CallRva<uint32_t>(ctx, dialog.route, 0x6cae0c, dialog.get(), price) & 0xff));
                for (const int32_t id : {-1, 101, 102, 107}) {
                    dialog.Call<void>(47, id, Low8(id == 102));
                    LogDialog(dialog);
                }
            }
        }
        livefx::CallRva<void>(ctx, dialog.route, 0x6cbdc1, dialog.get());
        cITSObject *const target = dialog->mTarget;
        dialog->mTarget = nullptr;
        livefx::CallRva<void>(ctx, dialog.route, 0x6cbdc1, dialog.get());
        dialog->mTarget = target;
        for (const bool enabled : {true, false}) dialog.Call<void>(51, Low8(enabled));
        for (const int32_t id : {101, 103, 107, 108, 102}) dialog.Call<void>(48, id, Low8(true));
        dialog.Call<void>(48, 0, Low8(false));
        dialog.Call<void>(48, 0, Low8(false));
        offer.world.objectsObj = nullptr;
        dialog.Call<void>(47, 101, Low8(true));
        dialog.Call<void>(48, 101, Low8(true));
        LogDialog(dialog);
        offer.world.cells.Set(0x10cc288, nullptr), offer.world.services.clear();
        dialog.Call<void>(47, 101, Low8(true));
        dialog.Call<void>(48, 101, Low8(true));
        LogDialog(dialog);
        cTSWinProcGrid::GridCell empty;
        Log("filled " + N(dialog.Call<uint32_t>(27, &empty, 0u) & 0xff));
        Log("filled " + N(dialog.Call<uint32_t>(27, &dialog->mCells[0], 8u) & 0xff));
        Log("filled " + N(dialog.Call<uint32_t>(27, &dialog->mCells[0], 5u) & 0xff));
        empty.mWinProc = &offer.bar.proc.faces.try_emplace(cIGZWinProc::kIid, &offer.bar.proc).first->second->As<cIGZWinProc>()[0];
        Log("filled " + N(dialog.Call<uint32_t>(27, &empty, 0u) & 0xff)); // no cell of its own
        Command(dialog, &offer.world.grid, 0x1234);
        WindowMessage message = Message(WindowMessage::kCommand, 0x1234, 101);
        Log("answer " + N(dialog.Call<uint32_t>(13, &offer.world.grid, &message) & 0xff));
    });

    int accepted = 0, refused = 0;
    for (const uint32_t seed : fuzz::Seeds(150)) {
        uint8_t type = 0;
        const OfferTweak tweak = [&, seed](Offer &offer) {
            std::mt19937 rng(seed);
            const Rules &rules = kAllRules[rng() % std::size(kAllRules)];
            offer.arguments[0] = rules.spends, offer.arguments[1] = rules.many;
            offer.arguments[2] = static_cast<int16_t>(rng() % 5);
            offer.arguments[3] = static_cast<int16_t>(rng() % 9);
            offer.funds = static_cast<int32_t>(rng() % 2500);
            offer.hasBar = rng() % 4 != 0;
            if (rng() % 4 == 0) offer.ids->push_back(101); // twice in the list
        };
        type = kAllRules[std::mt19937(seed)() % std::size(kAllRules)].type;
        CompareOpen(ctx, "drawn choices " + Count(seed), "inside", tweak, type, [&, seed](Tested<Dialog> &dialog, Offer &offer) {
            Log("inside");
            std::mt19937 rng(seed + 77);
            for (int i = 0; i < 25; ++i) {
                const size_t before = dialog->mPicked.size();
                const uint32_t what = rng() % 12;
                if (what == 0) {
                    dialog.Call<void>(26, rng() % 3);
                    LogDialog(dialog);
                } else {
                    Toggle(dialog, offer, 101 + static_cast<int32_t>(rng() % 8), what > 4);
                    refused += what > 4 && dialog->mPicked.size() == before && dialog->mMultiSelect;
                }
            }
            accepted += !dialog->mPicked.empty();
            Command(dialog, &offer.world.grid, rng() % 5 ? kAccept : kCancel);
        });
    }
    fuzz::RequireOccurred(ctx, "something was picked", accepted);
    fuzz::RequireOccurred(ctx, "one too many was refused", refused);
}
