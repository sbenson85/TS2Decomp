// Differential tests for the rewards panel (docs/subsystems/ui-game.md, "Motives, wants and rewards panels"):
//   - cTSWinProcPanelRewards (0x50 bytes, vtables 0xde6a1c, +8 0xde6a88, +0x14 0xde6acc, +0x18 0xde6aec)
//
// A scenario runs on an object the original's constructor made, on ours, and on ours with the image's tables and the hook
// rows in them (tests/ui_vacation_dialogs_fx.h); functions that are no slots are the original's code or what their hook row
// installs. The four grids are the tests' own (Grid), made where the game's constructors would make theirs. Only calls with
// an effect are logged.
//
// Slots: 0 0x66b790, 3 0x669a45, 5 0x6683f2, 6 0x66f27d, 7 0x66feb7, 13 0x66fbaa, 25 0x66f68f; at +8 slots 4 0x66bbd1,
// 7 0x66e409, 9 0x66b456, 10 0x66d107; at +0x14 slots 3 0x66d291 (a jump to 0x66d107), 4 0x66d09d, 5 0x66c239, 6 0x668ac4;
// at +0x18 slot 3 0x66964e.
//
// Narrowings:
//   - 0x667b4e: the heads of the two message sets (+0x28, made at 0x667ba9, and +0x34, made at 0x667bc3) are nodes of their
//     own on each side; the ids in them are compared instead.
//
// Not compared:
//   - 0x669b39: the aspiration rewards without a simulation bridge: the original asks the missing bridge for the selected
//     Sim (0x669c0d) and crashes. The live mode panel is only there with a lot, so with a bridge.
#include "ui_winproc_panel_rewards_fx.h"

#include "gz/cIGZWinProc.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cTSWinProcAddToInventoryPanel.h"
#include "ui/cTSWinProcAspirationRewardsCatalog.h"
#include "ui/cTSWinProcCareerRewardsCatalog.h"
#include "ui/cTSWinProcInventoryNew.h"
#include "ui/cTSWinProcPanelRewards.h"
#include "ui/cTSWinProcShoppingCart.h"

#include <cstdint>
#include <malloc.h>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace ucpfx;
using Panel = cTSWinProcPanelRewards;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelRewards+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelRewards+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelRewards+20", Panel::kOriginalRewardsVTable, &Panel::OwnRewardsVTable},
    {"cTSWinProcPanelRewards+24", Panel::kOriginalTargetVTable, &Panel::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanel{0x50,
                        0x667b4e,
                        0x6681bd,
                        {{0, 0xde6a1c, 26}, {8, 0xde6a88, 16}, {0x14, 0xde6acc, 7}, {0x18, 0xde6aec, 4}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanel; }
} // namespace vacdlg

namespace {

constexpr uint32_t kIidInventoryNew = 0xd25193b6, kIidInventory = 0x4f5ea653, kIidCart = 0x5089e376;
constexpr uint32_t kCareerCtor = 0x667862, kAspirationCtor = 0x667775, kInventoryCtor = 0x66799a, kCartCtor = 0x667c4e;

// What a grid tells and what is done to it.
struct GridFacts : Obj {
    Obj winProc;
    bool hasAvailableItem = true, isExpanded = false;
    bool isEmpty = false, hasNoItems = false, canUndo = true, canRedo = false;
    explicit GridFacts(const std::string &label) : Obj(label), winProc(label + ".winProc")
    {
        faces[cIGZWinProc::kIid] = &winProc;
        winProc.On<6, 2>([this](const uint32_t *a) { return Log(name + " attached to " + NameOf(a[0])), 1u; });
        // The two inventories' own functions, asked for by their interfaces.
        On<47, 1>([this](const uint32_t *a) { return Log(name + ".SetItemsEnabled(" + N(a[0] & 0xff) + ")"), 0u; });
        On<48, 0>([this](const uint32_t *) { return 0xabcdef00u | (isEmpty ? 1u : 0u); });
        On<68, 1>([this](const uint32_t *a) {
            Log(name + ".HasNoItemsOf(" + N(static_cast<int16_t>(a[0])) + ")");
            return 0xabcdef00u | (hasNoItems ? 1u : 0u);
        });
        On<69, 0>([this](const uint32_t *) { return Log(name + ".Undo"), 0u; });
        On<70, 0>([this](const uint32_t *) { return Log(name + ".Redo"), 0u; });
        On<71, 0>([this](const uint32_t *) { return 0xabcdef00u | (canUndo ? 1u : 0u); });
        On<72, 0>([this](const uint32_t *) { return 0xabcdef00u | (canRedo ? 1u : 0u); });
    }
};

// The face a grid shows the panel, at +0x160 of the block the panel allocated for it.
class Grid : public cITSWinProcRewardsCatalog {
public:
    Grid(GridFacts &facts, void *block) : mFacts(facts), mBlock(block) {}
    bool QueryInterface(uint32_t iid, void **out) override { return mFacts.Query(iid, U(out)) != 0; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override
    {
        const uint32_t left = --mRefs;
        if (gLogReleases) Log(mFacts.name + " released");
        if (left == 0) ::operator delete(mBlock);
        return left;
    }
    void UpdateLayout() override { Log(mFacts.name + ".UpdateLayout"); }
    void SetWantsShown(uint32_t value) override { Log(mFacts.name + ".4(" + X(value) + ")"); }
    void SetVisible(bool visible) override { Log(mFacts.name + ".SetVisible(" + N(visible) + ")"); }
    void SelectItem(int32_t itemId) override { Log(mFacts.name + ".SelectItem(" + N(itemId) + ")"); }
    bool HasAvailableItem() override { return mFacts.hasAvailableItem; }
    bool IsExpanded() override { return mFacts.isExpanded; }

private:
    GridFacts &mFacts;
    void *mBlock;
    uint32_t mRefs = 0;
};

struct PanelWorld : RewardsWorld {
    std::vector<std::unique_ptr<Win>> parts;
    std::vector<std::unique_ptr<Button>> buttons;
    Obj undo{"undo"}, state{"state"};
    Obj *undoObj = &undo, *stateObj = &state;
    bool canUndo = true, canRedo = true;
    uint32_t savedMode = 0; // 0: none
    GridFacts career{"career"}, aspiration{"aspiration"}, bag{"bag"}, cart{"cart"};
    void *gridOwner = nullptr;
    int16_t secondAspiration = -1;
    static inline PanelWorld *sPanels = nullptr;

    explicit PanelWorld(difftest::Context &ctx) : RewardsWorld(ctx)
    {
        for (uint32_t id : {0x10000000u, 0x20000000u, 0x30000000u, 0x40000000u, 0x11000000u, 0x12000000u, 0x17000000u,
                            0x18000000u, 0x1b000000u, 0x1c000000u, 0x1d000000u, 0x1e000000u, 0x50000000u, 0x60000000u,
                            0x13000000u, 0x19000000u})
            window.children.push_back(&AddPart(id));
        for (uint32_t id : {0x14000000u, 0x1a000000u, 0x70000000u, 0x80000000u, 0x90000000u, 0xa0000000u, 0xb0000000u})
            window.children.push_back(&AddButton(id, X(id)));
        for (uint32_t id : {0xc0000000u, 0xd0000000u}) {
            Win &group = AddPart(id);
            window.children.push_back(&group);
            for (uint32_t button = 1; button <= 8; ++button)
                group.children.push_back(&AddButton(button, X(id) + "." + N(button)));
        }
        bag.faces[kIidInventoryNew] = &bag;
        bag.On<58, 2>([](const uint32_t *a) {
            return Log("bag.SetItemTaken(" + N(static_cast<int16_t>(a[0])) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        cart.On<58, 2>([this](const uint32_t *a) {
            cart.canUndo = cart.canRedo = false; // other items
            return Log("cart.SetOpen(" + N(a[0] & 0xff) + "," + N(static_cast<int16_t>(a[1])) + ")"), 0u;
        });
        cart.faces[kIidInventory] = &cart, cart.faces[kIidCart] = &cart;
        toolbar.GetObj<14>(stateObj);
        toolbar.GetObj<47>(undoObj);
        toolbar.On<48, 1>([](const uint32_t *a) { return Log("toolbar.48(" + N(a[0] & 0xff) + ")"), 0u; });
        toolbar.On<49, 2>([](const uint32_t *a) { return Log("toolbar.49(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), 0u; });
        undo.On<5, 0>([](const uint32_t *) { return Log("undo.Undo"), 0u; });
        undo.On<6, 0>([](const uint32_t *) { return Log("undo.Redo"), 0u; });
        undo.On<7, 0>([this](const uint32_t *) { return Log("undo.ClearAll"), canUndo = canRedo = false, 0u; });
        undo.On<8, 0>([this](const uint32_t *) { return 0xabcdef00u | (canUndo ? 1u : 0u); });
        undo.On<9, 0>([this](const uint32_t *) { return 0xabcdef00u | (canRedo ? 1u : 0u); });
        state.On<4, 2>([](const uint32_t *a) { return Log("state " + X(a[0]) + " = " + N(a[1])), 1u; });
        state.On<7, 2>([this](const uint32_t *a) {
            Log("state " + X(a[0]) + "?");
            if (!savedMode) return 0u;
            std::memcpy(reinterpret_cast<void *>(a[1]), &savedMode, 4);
            return 1u;
        });
        sim.object.On<47, 0>([](const uint32_t *) { return 0x5a5a0011u; });
        sim.On<153, 1>([](const uint32_t *a) {
            Log("CanPutInPersonalInventory(" + N(static_cast<int16_t>(a[0])) + ")");
            return static_cast<int16_t>(a[0]) == -5 ? 1u : 0xabcdef00u;
        });
        sim.is[44] = true;
        sim.data[0x2e] = 0x10;
        AddObject(-5), AddObject(6);
        for (const Obj *object : std::initializer_list<const Obj *>{&undo, &state, &career, &career.winProc, &aspiration,
                                                                    &aspiration.winProc, &bag, &bag.winProc, &cart,
                                                                    &cart.winProc})
            watched.push_back(object);
        sPanels = this;
    }
    ~PanelWorld() { sPanels = nullptr; }
    Win &AddPart(uint32_t id)
    {
        parts.push_back(std::make_unique<Win>(X(id), id));
        watched.push_back(parts.back().get());
        watched.push_back(&parts.back()->gen);
        parts.back()->flags = 3;
        return *parts.back();
    }
    Button &AddButton(uint32_t id, const std::string &label)
    {
        buttons.push_back(std::make_unique<Button>(label, id));
        watched.push_back(buttons.back().get());
        watched.push_back(&buttons.back()->window);
        buttons.back()->window.flags = 3;
        return *buttons.back();
    }
};

void *MakeGrid(GridFacts &facts, void *block)
{
    Log("new " + facts.name + " of " + X(static_cast<uint32_t>(_msize(block))));
    new (static_cast<uint8_t *>(block) + 0x160) Grid(facts, block);
    return block;
}
void *__fastcall MakeCareer(void *block) { return MakeGrid(PanelWorld::sPanels->career, block); }
void *__fastcall MakeAspiration(void *block) { return MakeGrid(PanelWorld::sPanels->aspiration, block); }
void *__fastcall MakeInventory(void *block, void *, void *panel)
{
    PanelWorld::sPanels->gridOwner = panel;
    return MakeGrid(PanelWorld::sPanels->bag, block);
}
void *__fastcall MakeCart(void *block, void *, void *panel)
{
    Log(panel == PanelWorld::sPanels->gridOwner ? "the same owner" : "another owner");
    return MakeGrid(PanelWorld::sPanels->cart, block);
}
void __fastcall StandOpenInventory(Obj *inventory, void *, uint32_t open, uint32_t personId)
{
    Log(inventory->name + ".Open(" + N(open & 0xff) + "," + N(static_cast<int16_t>(personId)) + ")");
}
void __fastcall StandPutObject(Obj *inventory, void *, uint32_t objectId)
{
    Log(inventory->name + ".PutObject(" + N(static_cast<int16_t>(objectId)) + ")");
}
int16_t __cdecl StandSecondAspiration(ifaces::cITSPerson *) { return PanelWorld::sPanels->secondAspiration; }

struct PanelStands {
    RewardsStands stands;
    shape::StandIn career{kCareerCtor, &cTSWinProcCareerRewardsCatalog_Constructor, &MakeCareer};
    shape::StandIn aspiration{kAspirationCtor, &cTSWinProcAspirationRewardsCatalog_Constructor, &MakeAspiration};
    shape::StandIn inventory{kInventoryCtor, &cTSWinProcInventoryNew_Constructor, &MakeInventory};
    shape::StandIn cart{kCartCtor, &cTSWinProcShoppingCart_Constructor, &MakeCart};
    shape::StandIn open{0x66d76a, &cTSWinProcInventoryNew::SetOpen, &StandOpenInventory};
    shape::StandIn put{0x6688b7, &cTSWinProcInventoryNew::PutObject, &StandPutObject};
    shape::StandIn second{0x54add0, &WantGetSecondaryAspiration, &StandSecondAspiration};
};

using Calls = PanelCalls<Panel, PanelWorld>;
using Tweak = std::function<void(PanelWorld &)>;
using Variant = std::pair<const char *, Tweak>;
const Tweak kAsItIs = [](PanelWorld &) {};

template <class Scenario>
void CompareRewards(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                    Scenario scenario)
{
    ComparePanel<Panel, PanelWorld>(ctx, what, expected, tweak, scenario);
}

void LogState(Calls &call)
{
    const Panel &panel = *call.subject.get();
    Log("mode " + N(static_cast<int32_t>(panel.mMode)) + ", enabled " + N(panel.mEnabled) + ", first " +
        N(panel.mWantsShown) + ", person " + N(panel.mPersonId) + ", grids " +
            N(panel.mCareerCatalog.Get() != nullptr) +
        N(panel.mAspirationCatalog.Get() != nullptr) + N(panel.mInventoryGrid.Get() != nullptr) +
        N(panel.mCartGrid.Get() != nullptr) + N(panel.mAddToInventory.Get() != nullptr));
}

// Attached, in a mode, with everything before that out of the log.
void Start(Calls &call, uint32_t mode = 3)
{
    call.Attach(&call.world.window);
    call.subject->mMode = mode;
    call.subject->mPersonId = 0x11;
    difftest::NotCounted quiet;
    gLog.clear();
}
void Forget(Calls &call)
{
    call.subject->mCareerCatalog = nullptr;
    call.subject->mAspirationCatalog = nullptr;
    call.subject->mInventoryGrid = nullptr;
    call.subject->mCartGrid = nullptr;
    call.subject->mAddToInventory = nullptr;
}

const Tweak kNoUndo = [](PanelWorld &w) { w.undoObj = nullptr; };
const Tweak kNoPerson = [](PanelWorld &w) { w.selected = nullptr; };
const Tweak kNoFaces = [](PanelWorld &w) {
    w.bag.faces.erase(kIidInventoryNew);
    w.cart.faces.erase(kIidInventory), w.cart.faces.erase(kIidCart);
};

struct FakeMessage : Obj {
    Obj text{"message.text"};
    uint32_t type, data1, data2, data3;
    FakeMessage(uint32_t itsType, uint32_t a, uint32_t b, uint32_t c)
        : Obj("message"), type(itsType), data1(a), data2(b), data3(c)
    {
        faces[0x65297976] = this;
        Get<4>(type);
        Get<9>(data1);
        Get<14>(data2);
        Get<19>(data3);
        On<29, 2>([this](const uint32_t *a) {
            Log("text asked as " + X(a[0]));
            ++text.refs;
            Put(a[1], &text);
            return 1u;
        });
    }
};

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelRewards_Construct, 0x667b4e)
{
    PanelStands stands;
    CheckConstructor<Panel>(ctx, 0x667b4e, 0x6681bd, {0x28, 0x34}); // the heads of the sets
    CheckDeleting<Panel>(ctx, 5, [](Panel &) {});
    CompareRewards(ctx, "message ids", "id 0xac76f61e", kAsItIs, [](Calls &call) {
        for (uint32_t id : call.subject->mNotifications.mIds) Log("notification " + X(id));
        for (uint32_t id : call.subject->mMessageIds) Log("id " + X(id));
        LogState(call);
    });
    CompareRewards(ctx, "the destructor lets go", "cart released", kAsItIs, [](Calls &call) {
        call.Attach(&call.world.window);
        gLogReleases = true;
    });
}

DIFF_TEST(TSPanelRewards_Create, 0x669ce1)
{
    PanelStands stands;
    PanelWorld world(ctx);
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        shape::DeleteRecorder deletes;
        auto *const face = static_cast<uint8_t *>(CallFree<void *>(ctx, route, 0x669ce1));
        ++ctx.cases;
        const vtpair::Side side = route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
        if (!face || !vtpair::IsTableOf(vtpair::WordAt(face, 0), side, 0xde6acc) ||
            !vtpair::IsTableOf(vtpair::WordAt(face - 0x14, 0), side, 0xde6a1c)) {
            ctx.Fail("Create (%s): not a panel's face", RouteName(route));
            continue;
        }
        const uint32_t added = CallSlot<uint32_t>(face, 1);
        deletes.Begin();
        const uint32_t left = CallSlot<uint32_t>(face, 2);
        deletes.End();
        ++ctx.cases;
        if (added != 1 || left != 0 || deletes.Count() == 0 || !deletes.Is(deletes.Count() - 1, face - 0x14, 0x50))
            ctx.Fail("Create (%s): %u references, then %u, %zu blocks deleted", RouteName(route), added, left,
                     static_cast<size_t>(deletes.Count()));
        deletes.Release();
    }
}

DIFF_TEST(TSPanelRewards_QueryInterface, 0x66b790)
{
    PanelStands stands;
    CompareRewards(ctx, "interfaces", "0xd98cf28 1 +0x14", kAsItIs, [](Calls &call) {
        call.Interfaces({0u, 8u, 0x14u, 0x18u}, {0x0d98cf28u, 0xcbb39432u, 1u, 0x22e85d8eu, 0x37e17d16u, 0u});
    });
}

DIFF_TEST(TSPanelRewards_Attach, 0x66f27d)
{
    PanelStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"a mode is remembered", [](PanelWorld &w) { w.savedMode = 4; }},
        {"no state", [](PanelWorld &w) { w.stateObj = nullptr; }},
        {"no places", [](PanelWorld &w) { w.window.children.clear(); }},
        {"not attachable", [](PanelWorld &w) { w.career.faces.clear(), w.bag.faces.clear(); }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareRewards(ctx, what, "attached 1", tweak, [](Calls &call) {
            Log("attached " + N(call.Attach(&call.world.window)));
            Log("owner +" + X(U(call.world.gridOwner) - U(call.subject.get())));
            LogState(call);
            gLogReleases = true;
            Log("detached " + N(call.Detach(&call.world.window)));
            LogState(call);
        });
    }
    CompareRewards(ctx, "no window", "attached 0", kAsItIs, [](Calls &call) {
        call.subject->mMode = 2;
        Log("attached " + N(call.Attach(nullptr)));
        LogState(call);
    });
}

// ---- messages and commands -------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelRewards_Messages, 0x669a45)
{
    PanelStands stands;
    CompareRewards(ctx, "messages", "0xd0000000.SetFlag(0x1,0)", kAsItIs, [](Calls &call) {
        Start(call);
        const auto send = [&](const char *what) {
            for (uint32_t id : {0x8dac8cfcu, 0xcdb87338u, 0x2f5d1d55u, 3u, 0u})
                Log(std::string(what) + " " + X(id) + ": " + N(call.Message(&call.world.window, id)));
        };
        send("available");
        call.world.aspiration.hasAvailableItem = call.world.career.hasAvailableItem = false;
        send("not available");
        call.subject->mEnabled = false;
        send("disabled");
        call.subject->mEnabled = true;
        call.world.window.flags = 0;
        send("hidden");
        call.world.window.flags = 1;
        Forget(call);
        send("no grids");
    });
}

DIFF_TEST(TSPanelRewards_GameMessages, 0x66964e)
{
    PanelStands stands;
    struct Case {
        const char *what;
        Tweak tweak;
        void (*change)(Calls &);
    };
    const auto nothing = [](Calls &) {};
    const Case cases[] = {
        {"as it is", kAsItIs, nothing},
        {"an object in hand", [](PanelWorld &w) { w.bag.isEmpty = true; },
         [](Calls &call) { call.world.addPanel.window.flags = 1; }},
        {"not in hand", kAsItIs, [](Calls &call) { call.world.addPanel.window.flags = 0; }},
        {"in the cart", kAsItIs, [](Calls &call) { call.subject->mMode = 4; }},
        {"no person", kNoPerson, nothing},
        {"no inventory", kNoFaces, nothing},
        {"no grids", kAsItIs, [](Calls &call) { Forget(call); }},
        {"disabled", kAsItIs, [](Calls &call) { call.subject->mEnabled = false; }},
        {"hidden", kAsItIs, [](Calls &call) { call.world.window.flags = 0; }},
    };
    struct Sent {
        uint32_t type;
        int32_t data1;
        uint32_t data2, data3;
    };
    const Sent messages[] = {
        {0x98, 1, 1, 0xfffffffb}, {0x98, 2, 1, 6},       {0x98, 3, 1, 6}, {0x98, 4, 1, 6},
        {0x98, 0, 1, 6},          {0x98, 1, 0, 6},       {0x98, 1, 2, 6}, {0xac4dffc4, 0x492def1c, 0, 0},
        {0xac4dffc4, 0x492def1c, 1, 0},                  {0xac4dffc4, 5, 0, 0},
        {0xac76f61e, -5, 0, 0},   {0xac76f61e, 6, 0, 0}, {0xac76f625, 0, 0, 0},
        {0xb18c57ae, -5, 0, 0},   {0x1234, 0, 0, 0},     {0, 0, 0, 0},
    };
    for (const Case &c : cases) {
        for (const Sent &sent : messages) {
            const std::string name = X(sent.type) + " " + N(sent.data1);
            CompareRewards(ctx, std::string(c.what) + ", " + name + " " + N(sent.data2), name + ": ", c.tweak, [&](Calls &call) {
                Start(call);
                c.change(call);
                FakeMessage *message;
                {
                    difftest::NotCounted quiet;
                    message = &call.world.Make<FakeMessage>(sent.type, static_cast<uint32_t>(sent.data1), sent.data2, sent.data3);
                    call.world.watched.push_back(&message->text);
                }
                Log(name + ": " + N(call.Face<bool>(0x18, 3, static_cast<void *>(message))));
                LogState(call);
            });
        }
    }
    CompareRewards(ctx, "no message", "null 0", kAsItIs, [](Calls &call) {
        Start(call);
        Log("null " + N(call.Face<bool>(0x18, 3, static_cast<void *>(nullptr))));
        FakeMessage *other;
        {
            difftest::NotCounted quiet;
            other = &call.world.Make<FakeMessage>(0x98u, 1u, 1u, 6u);
            other->faces.clear();
        }
        Log("no standard message " + N(call.Face<bool>(0x18, 3, static_cast<void *>(other))));
    });
}

DIFF_TEST(TSPanelRewards_Commands, 0x66fbaa)
{
    PanelStands stands;
    struct Command {
        uint32_t command, param2, param3;
    };
    const Command commands[] = {
        {0x287259f6, 0x70000000, 0}, {0x287259f6, 0x99, 0}, {0x287259f0, 0x70000000, 0}, {0x2f726bad, 0xfffffffb, 0},
        {0x708d9e24, 0, 0},          {0x8dacdcaf, 6, 1},    {0x8dacdcaf, 6, 0},          {0x8dacdcaf, 0, 0x100},
        {0xef792723, 0, 0},          {0x1234, 0, 0},
    };
    struct Case {
        const char *what;
        Tweak tweak;
        uint32_t mode, handFlags;
    };
    const Case cases[] = {
        {"in the inventory", kAsItIs, 3, 1}, {"nothing in hand", kAsItIs, 3, 0}, {"in the cart", kAsItIs, 4, 1},
        {"in the rewards", kAsItIs, 1, 1},   {"no inventory", kNoFaces, 3, 1},
    };
    for (const Case &c : cases) {
        for (const Command &command : commands) {
            const std::string name = X(command.command) + " " + X(command.param2) + " " + X(command.param3);
            CompareRewards(ctx, std::string(c.what) + ", " + name, "answer", c.tweak, [&](Calls &call) {
                Start(call, c.mode);
                call.world.addPanel.window.flags = c.handFlags;
                WindowMessage message{};
                message.id = WindowMessage::kCommand;
                message.param1 = static_cast<int32_t>(command.command);
                message.param2 = static_cast<int32_t>(command.param2);
                message.param3 = static_cast<int32_t>(command.param3);
                Log("answer " + N(call.Slot<bool>(13, static_cast<void *>(&call.world.window), &message)));
                LogState(call);
            });
        }
    }
}

DIFF_TEST(TSPanelRewards_Buttons, 0x66f68f)
{
    PanelStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"nothing to undo", [](PanelWorld &w) { w.canUndo = false; }},
        {"nothing to redo", [](PanelWorld &w) { w.canRedo = false; }},
        {"no undo manager", kNoUndo},
        {"no cart", kNoFaces},
    };
    for (const auto &[what, tweak] : variants) {
        for (uint32_t mode : {1u, 2u, 3u, 4u}) {
            CompareRewards(ctx, std::string(what) + ", mode " + N(mode), "0x90000000: 1", tweak, [&](Calls &call) {
                Start(call, mode);
                PanelWorld &world = call.world;
                const bool canUndo = world.canUndo, canRedo = world.canRedo;
                for (uint32_t button : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 0xa0000000u, 0xb0000000u, 0x14000000u,
                                        0x1a000000u, 0x70000000u, 0x80000000u, 0x90000000u, 0xc0000000u, 0x15000000u}) {
                    call.subject->mMode = mode;
                    world.canUndo = canUndo, world.canRedo = canRedo;
                    world.cart.canUndo = true, world.cart.canRedo = false;
                    WindowMessage message{};
                    message.param1 = 0x287259f6;
                    message.param2 = static_cast<int32_t>(button);
                    Log(X(button) + ": " + N(call.Slot<bool>(25, static_cast<void *>(&call.world.window), &message)));
                    LogState(call);
                }
            });
        }
    }
}

// ---- the controls ----------------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelRewards_ModeControls, 0x66c239)
{
    PanelStands stands;
    CompareRewards(ctx, "controls", "0x1e000000.SetFlag(0x1,1)", kAsItIs, [](Calls &call) {
        call.Face<void>(0x14, 5, 1u, 1u); // no window
        call.Face<void>(0x14, 6);
        Start(call);
        for (bool hasGrids : {true, false}) {
            if (!hasGrids) Forget(call);
            for (uint32_t mode : {1u, 2u, 3u, 4u}) {
                call.subject->mMode = mode;
                for (int expanded : {0, 1, 2}) {
                    call.world.bag.isExpanded = expanded == 1;
                    call.world.cart.isExpanded = expanded == 2;
                    for (uint32_t first : {0u, 1u}) {
                        for (uint32_t ask : {0u, 1u}) {
                            Log("mode " + N(mode) + ", first " + N(first) + ", ask " + N(ask));
                            call.Face<void>(0x14, 5, first, ask);
                        }
                        Log("refresh");
                        call.subject->mWantsShown = first == 0; // the other controls than those shown now
                        call.Face<void>(0x14, 6);
                    }
                }
            }
        }
    });
}

DIFF_TEST(TSPanelRewards_UndoButtons, 0x66c11e)
{
    PanelStands stands;
    const Variant variants[] = {{"undo", kAsItIs},
                                {"no undo manager", kNoUndo},
                                {"no toolbar", [](PanelWorld &w) { w.toolbarObj = nullptr; }},
                                {"no cart", kNoFaces}};
    for (const auto &[what, tweak] : variants) {
        CompareRewards(ctx, what, "SetFlag(0x2,", tweak, [](Calls &call) {
            Start(call);
            for (int pass = 0; pass < 2; ++pass) {
                for (uint32_t mode : {1u, 3u, 4u}) {
                    for (uint32_t can : {0u, 1u, 2u, 3u}) {
                        for (bool enabled : {true, false}) {
                            call.subject->mMode = mode;
                            call.subject->mEnabled = enabled;
                            call.world.canUndo = call.world.cart.canUndo = (can & 1) != 0;
                            call.world.canRedo = call.world.cart.canRedo = (can & 2) != 0;
                            Log("mode " + N(mode) + ", can " + N(can) + ", enabled " + N(enabled));
                            call.Rva<void>(0x66c11e);
                        }
                    }
                }
                call.subject->mCartGrid = nullptr;
            }
        });
    }
}

DIFF_TEST(TSPanelRewards_SetSelectedObject, 0x66c662)
{
    PanelStands stands;
    CompareRewards(ctx, "select", "toolbar.49(0x6,1)", kAsItIs, [](Calls &call) {
        Start(call);
        for (bool hasGrids : {true, false}) {
            if (!hasGrids) Forget(call);
            for (bool enabled : {true, false}) {
                for (uint32_t mode : {2u, 3u}) {
                    call.subject->mEnabled = enabled;
                    call.subject->mMode = mode;
                    for (uint32_t object : {0u, 6u, 0xfffffffbu}) {
                        for (uint32_t clear : {0u, 1u}) {
                            Log("object " + X(object) + ", clear " + N(clear));
                            call.Rva<void>(0x66c662, object, clear);
                        }
                    }
                }
            }
        }
    });
}

DIFF_TEST(TSPanelRewards_EnableAspirationButtons, 0x66c6f0)
{
    PanelStands stands;
    CompareRewards(ctx, "enable", "0xd0000000.8", kAsItIs, [](Calls &call) {
        call.Rva<void>(0x66c6f0, 1u); // no window
        Start(call);
        for (uint32_t enabled : {0u, 0u, 1u, 1u}) {
            Log("enabled " + N(enabled));
            call.Rva<void>(0x66c6f0, enabled);
        }
    });
}

// ---- the modes -------------------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelRewards_IsModeAvailable, 0x669b39)
{
    PanelStands stands;
    const auto who = [](int slot) {
        return Tweak([slot](PanelWorld &w) { w.sim.is.clear(), w.sim.is[slot] = true; });
    };
    const Variant variants[] = {
        {"nobody", kNoPerson},
        {"no bridge", [](PanelWorld &w) { w.bridgeObj = nullptr; }},
        {"a baby", who(39)},
        {"a toddler", who(40)},
        {"a child", who(41)},
        {"a teen", who(42)},
        {"a young adult", who(43)},
        {"an adult", who(44)},
        {"an elder", who(45)},
        {"a pet", who(46)},
        {"nothing in the cart", [](PanelWorld &w) { w.cart.hasNoItems = true; }},
        {"no cart", kNoFaces},
    };
    for (const auto &[what, tweak] : variants) {
        CompareRewards(ctx, what, "3: 1", tweak, [&](Calls &call) {
            Start(call);
            for (bool enabled : {true, false}) {
                call.subject->mEnabled = enabled;
                for (uint32_t mode : {0u, 1u, 2u, 3u, 4u, 5u}) {
                    if (mode == Panel::kAspirationRewards && !call.world.bridgeObj) continue; // not compared
                    Log(N(mode) + ": " + N(call.Rva<bool>(0x669b39, mode)));
                }
            }
            call.subject->mCartGrid = nullptr;
            Log("without a grid " + N(call.Rva<bool>(0x669b39, 4u)) + ", enabled " + N(call.Rva<bool>(0x66a378)));
            call.subject->mEnabled = true;
            Log("enabled " + N(call.Rva<bool>(0x66a378)));
        });
    }
}

DIFF_TEST(TSPanelRewards_ShowMode, 0x66c91f)
{
    PanelStands stands;
    const Variant variants[] = {{"as it is", kAsItIs},
                                {"expanded", [](PanelWorld &w) { w.bag.isExpanded = w.cart.isExpanded = true; }},
                                {"no undo manager", kNoUndo},
                                {"no inventories", kNoFaces}};
    for (const auto &[what, tweak] : variants) {
        for (uint32_t from : {1u, 2u, 3u, 4u}) {
            CompareRewards(ctx, std::string(what) + ", from " + N(from), "to 4, refresh 1", tweak, [&](Calls &call) {
                Start(call, from);
                for (bool hasGrids : {true, false}) {
                    if (!hasGrids) Forget(call);
                    for (bool enabled : {true, false}) {
                        for (uint32_t to : {1u, 2u, 3u, 4u}) {
                            for (uint32_t refresh : {0u, 1u}) {
                                call.subject->mMode = from;
                                call.subject->mEnabled = enabled;
                                call.subject->mWantsShown = enabled;
                                Log("to " + N(to) + ", refresh " + N(refresh) + ", enabled " + N(enabled));
                                call.Rva<void>(0x66c91f, to, refresh);
                                LogState(call);
                            }
                        }
                    }
                }
            });
        }
    }
    CompareRewards(ctx, "without a window", "mode 3", kNoUndo, [](Calls &call) {
        call.Rva<void>(0x66c91f, 1u, 0u);
        LogState(call);
        call.Rva<void>(0x66c91f, 3u, 1u);
        LogState(call);
    });
}

DIFF_TEST(TSPanelRewards_ShowAddToInventory, 0x66e8c5)
{
    PanelStands stands;
    CompareRewards(ctx, "an object in hand", "again", kAsItIs, [](Calls &call) {
        const auto show = [&](const char *what, uint32_t mode, bool enabled, int16_t id) {
            Log(what);
            call.subject->mMode = mode;
            call.subject->mEnabled = enabled;
            call.Rva<void>(0x66e8c5, static_cast<void *>(vacdlg::Find(call.world.objectById, id)), static_cast<void *>(nullptr));
            LogState(call);
        };
        call.world.bag.isExpanded = true;
        Start(call);
        show("another mode", 4, true, -5);
        show("disabled", 3, false, -5);
        show("nothing", 3, true, 0);
        show("an object", 3, true, -5);
        call.subject->mWantsShown = true;
        show("again", 3, true, -5);
        call.world.addPanel.window.flags = 0;
        call.subject->mAddToInventory = nullptr;
        show("no panel for it", 3, true, -5);
        Forget(call);
        show("no grids", 3, true, -5);
    });
}

// ---- showing and hiding ----------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelRewards_Refresh, 0x66bbd1)
{
    PanelStands stands;
    const auto aspires = [](uint32_t both, int16_t second) {
        return Tweak([both, second](PanelWorld &w) { w.sim.data[0x2e] = both, w.secondAspiration = second; });
    };
    const Variant variants[] = {
        {"popularity", kAsItIs},
        {"romance", aspires(1, -1)},
        {"family", aspires(2, -1)},
        {"fortune", aspires(4, 0)},
        {"knowledge", aspires(0x20, -1)},
        {"growing up", aspires(0x40, -1)},
        {"pleasure", aspires(0x80, -1)},
        {"cheese", aspires(0x100, -1)},
        {"none", aspires(0, -1)},
        {"family, then fortune", aspires(6, 4)},
        {"pleasure, then cheese", aspires(0x180, 0x100)},
        {"family, then romance", aspires(3, 1)},
        {"nobody", kNoPerson},
        {"a baby", [](PanelWorld &w) { w.sim.is.clear(), w.sim.is[39] = true; }},
        {"no rewards", [](PanelWorld &w) { w.career.hasAvailableItem = w.aspiration.hasAvailableItem = false; }},
        {"nothing in the cart", [](PanelWorld &w) { w.cart.hasNoItems = true; }},
        {"nobody, nothing in the cart", [](PanelWorld &w) { w.selected = nullptr, w.cart.hasNoItems = true; }},
        {"no undo manager", kNoUndo},
        {"no inventories", kNoFaces},
    };
    for (const auto &[what, tweak] : variants) {
        for (uint32_t mode : {1u, 2u, 3u, 4u}) {
            CompareRewards(ctx, std::string(what) + ", mode " + N(mode), "refreshed", tweak, [&](Calls &call) {
                call.Face<void>(8, 4); // no window
                Start(call, mode);
                for (bool enabled : {true, false}) {
                    call.subject->mEnabled = enabled;
                    call.subject->mMode = mode;
                    call.subject->mPersonId = enabled ? 0x22 : 0x11;
                    call.Face<void>(8, 4);
                    Log("refreshed");
                    LogState(call);
                }
                Forget(call);
                call.subject->mEnabled = true;
                call.subject->mMode = mode;
                call.Face<void>(8, 4);
                LogState(call);
            });
        }
    }
}

DIFF_TEST(TSPanelRewards_SetPersonId, 0x66cf89)
{
    PanelStands stands;
    const Variant variants[] = {{"person", kAsItIs}, {"no inventories", kNoFaces}};
    for (const auto &[what, tweak] : variants) {
        CompareRewards(ctx, what, "person -7", tweak, [](Calls &call) {
            Start(call);
            for (uint32_t mode : {1u, 2u, 3u, 4u}) {
                for (int32_t person : {0x11, 0x11, -7, 0, 0x11}) {
                    call.subject->mMode = mode;
                    call.Rva<void>(0x66cf89, person);
                    LogState(call);
                }
            }
            Forget(call);
            for (uint32_t mode : {3u, 4u}) {
                call.subject->mMode = mode;
                call.Rva<void>(0x66cf89, static_cast<int32_t>(mode));
                LogState(call);
            }
        });
    }
}

DIFF_TEST(TSPanelRewards_SetShown, 0x66e409)
{
    PanelStands stands;
    const Variant variants[] = {{"shown", kAsItIs}, {"no inventories", kNoFaces}};
    for (const auto &[what, tweak] : variants) {
        CompareRewards(ctx, what, "shown 0", tweak, [](Calls &call) {
            Start(call);
            for (uint32_t mode : {1u, 3u, 4u}) {
                for (uint32_t shown : {1u, 0u, 0u, 1u, 0u, 1u}) {
                    call.subject->mMode = mode;
                    Log("shown " + N(shown) + ", mode " + N(mode));
                    call.Face<void>(8, 7, shown);
                }
            }
        });
    }
}

DIFF_TEST(TSPanelRewards_Slot9, 0x66b456)
{
    PanelStands stands;
    const Variant variants[] = {{"hidden", kAsItIs}, {"no inventories", kNoFaces}};
    for (const auto &[what, tweak] : variants) {
        CompareRewards(ctx, what, "shown 0", tweak, [](Calls &call) {
            Start(call);
            for (int pass = 0; pass < 2; ++pass) {
                for (uint32_t mode : {1u, 3u, 4u}) {
                    for (uint32_t shown : {1u, 0u}) {
                        call.subject->mMode = mode;
                        call.subject->mEnabled = mode == 3;
                        Log("shown " + N(shown) + ", mode " + N(mode));
                        call.Face<void>(8, 9, shown);
                    }
                }
                Forget(call);
            }
        });
    }
}

DIFF_TEST(TSPanelRewards_Slot10, 0x66d107)
{
    PanelStands stands;
    const Variant variants[] = {{"controls", kAsItIs},
                                {"expanded", [](PanelWorld &w) { w.bag.isExpanded = w.cart.isExpanded = true; }},
                                {"no inventories", kNoFaces}};
    for (const auto &[what, tweak] : variants) {
        CompareRewards(ctx, what, "first 1", tweak, [](Calls &call) {
            call.Face<void>(8, 10, 1u); // no window
            LogState(call);
            Start(call);
            for (int pass = 0; pass < 2; ++pass) {
                for (uint32_t face : {8u, 0x14u}) {
                    for (uint32_t mode : {1u, 3u, 4u}) {
                        for (uint32_t first : {1u, 0u}) {
                            call.subject->mMode = mode;
                            call.world.window.flags = mode == 4 || first ? 1 : 0;
                            call.Face<void>(face, face == 8 ? 10 : 3, first);
                            LogState(call);
                        }
                    }
                }
                Forget(call);
            }
        });
    }
    CompareRewards(ctx, "detached with its cart", "mode 4", kAsItIs, [](Calls &call) {
        Start(call);
        call.Detach(&call.world.window);
        call.subject->mMode = Panel::kShoppingCart;
        call.Face<void>(8, 10, 1u);
        LogState(call);
    });
}

DIFF_TEST(TSPanelRewards_SetEnabled, 0x66d09d)
{
    PanelStands stands;
    CompareRewards(ctx, "enabled", "toolbar.48(0)", kAsItIs, [](Calls &call) {
        call.Face<void>(0x14, 4, 0u); // no window
        call.Face<void>(0x14, 4, 1u);
        LogState(call);
        Start(call);
        for (uint32_t mode : {1u, 3u, 4u}) {
            for (uint32_t flags : {1u, 0u}) {
                for (uint32_t enabled : {0u, 0u, 1u, 1u}) {
                    call.subject->mMode = mode;
                    call.world.window.flags = flags;
                    Log("enabled " + N(enabled) + ", mode " + N(mode) + ", window " + N(flags));
                    call.Face<void>(0x14, 4, enabled);
                    LogState(call);
                }
            }
        }
    });
}
