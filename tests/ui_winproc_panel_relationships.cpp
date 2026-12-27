// Differential tests for the live mode panel with the selected Sim's relationships (docs/subsystems/ui-game.md,
// "Personality and relationship panels") and what only it uses:
//   - cTSWinProcPanelRelationships       (0x198 bytes, vtables 0xde61ec, +8 0xde62a8, +0xc 0xde62bc, +0x160 0xde62d0,
//                                         +0x164 0xde6314), with the two orders of its list
//   - cTSWinProcRelationshipThumbnail    (0x94 bytes, 0xde6348, +8 0xde63b0)
//   - cTSWinProcRelationshipDescription  (0xa0 bytes, 0xde63e8, +8 0xde6464, +0x90 0xde64bc)
//   - relationship_ui and hover_proxies  (free functions)
//
// A scenario runs on an object the original's constructor made, on ours, and on ours with the image's tables and the hook
// rows in them (tests/ui_vacation_dialogs_fx.h); functions that are no slots are the original's code or what their hook row
// installs. The grid and the popup, the base classes, are stood in on both sides (tests/ui_winproc_panel_fx.h); they have
// tests of their own. The panel makes real thumbnails and descriptions.
//
// Folded bodies, reached through the vtables: 0x65ef9e (the panel's slot 25), 0x660a04 (slot 5 of its +0x160 face), 0x660f2d
// (the description's slot 6), 0x5da4c4 (its slot 27), 0x5d723b (slot 3 of its +0x90 face).
//
// Narrowings:
//   - 0x65f443: getters are not logged, so how often and in which order they are asked is not compared (the relationship's,
//     from 0x65f678 to 0x65f6fe). Their answers show in the list.
//   - 0x65e3f4: what cTSWinProcGrid's constructor leaves unset (called at 0x65e408: the cell size at +0x2c, the margins at
//     +0xac..+0x118) is zero in ours, and so are +0x184 and +0x188 (0x65e480 sets +0x18c, nothing those two). The heads of
//     the containers are nodes of their own on each side (the last made at 0x65e459, +0x16c).
//   - 0x65e4b4: the nine words that cTSWinProcPopup's constructor leaves unset (called at 0x65e4c5), and +0x98 (0x65e4f0 sets
//     +0x94, nothing that one), are zero in ours. +0x98 is compared once slot 6 has set it.
#include "ui_winproc_panel_fx.h"

#include "ui/cITSWinProcPOVFamilyTree.h"
#include "ui/cTSWinProcPanelRelationships.h"
#include "ui/cTSWinProcRelationshipDescription.h"
#include "ui/cTSWinProcRelationshipThumbnail.h"

#include <cstdint>
#include <random>
#include <string>
#include <utility>

using namespace panelfx;
using Panel = cTSWinProcPanelRelationships;
using Thumbnail = cTSWinProcRelationshipThumbnail;
using Description = cTSWinProcRelationshipDescription;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelRelationships+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelRelationships+8", Panel::kOriginalGridVTable, &Panel::OwnGridVTable},
    {"cTSWinProcPanelRelationships+12", Panel::kOriginalMsgTargetVTable, &Panel::OwnMsgTargetVTable},
    {"cTSWinProcPanelRelationships+352", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelRelationships+356", Panel::kOriginalPanelVTable, &Panel::OwnPanelVTable},
    {"cTSWinProcRelationshipThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcRelationshipThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
    {"cTSWinProcRelationshipDescription+0", Description::kOriginalVTable, &Description::OwnVTable},
    {"cTSWinProcRelationshipDescription+8", Description::kOriginalPopupVTable, &Description::OwnPopupVTable},
    {"cTSWinProcRelationshipDescription+144", Description::kOriginalFaceVTable, &Description::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanelFacts{
    0x198,
    0x65e3f4,
    0x65e5c0,
    {{0, 0xde61ec, 46}, {8, 0xde62a8, 4}, {0xc, 0xde62bc, 4}, {0x160, 0xde62d0, 16}, {0x164, 0xde6314, 4}}};
const ClassFacts kThumbnailFacts{0x94, 0x65e501, 0x65e66e, {{0, 0xde6348, 25}, {8, 0xde63b0, 7}}};
const ClassFacts kDescriptionFacts{0xa0, 0x65e4b4, 0x65e61e, {{0, 0xde63e8, 30}, {8, 0xde6464, 21}, {0x90, 0xde64bc, 5}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanelFacts; }
template <> const ClassFacts &FactsOf<Thumbnail>() { return kThumbnailFacts; }
template <> const ClassFacts &FactsOf<Description>() { return kDescriptionFacts; }
} // namespace vacdlg

namespace {

constexpr uint32_t kClicked = 0x287259f6, kBarMoved = 0x2c43a897, kDescribe = 0x6d59a395, kListChanged = 0x3abe8f7f;
constexpr uint32_t kTextGroup = 0x7f96c284, kHumanTexts = 0x84, kPetTexts = 0xe9;
constexpr uint32_t kProxyProperty = 0x030092ac, kFamilyTree = 0xecd9b4e6, kTreeScript = 0x49065190;

// ---- the fakes -------------------------------------------------------------------------------------------------------

// What the selected Sim thinks of another (cITSUIBridgeRelationshipInfo).
struct Relation : Obj {
    bool is[35] = {}; // the answers of the bool slots
    uint32_t personDataId;
    int32_t species = 0, daily = 0, lifetime = 0, level0 = 0, level1 = 0;
    float ratioA = 0, ratioB = 0;
    cRZString first, catalogText, display;

    explicit Relation(uint32_t id)
        : Obj("relation" + N(static_cast<int32_t>(id))), personDataId(id), first("first"), catalogText("text"),
          display("name of " + N(static_cast<int32_t>(id)))
    {
        faces[cITSUIBridgeRelationshipInfo::kIid] = this;
        Bools<3, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 34>();
        Get<4>(species);
        Get<5>(personDataId);
        On<6, 0>([this](const uint32_t *) { return U(&first); });
        On<7, 0>([this](const uint32_t *) { return U(&catalogText); });
        On<8, 0>([this](const uint32_t *) { return U(&display); });
        Get<9>(daily);
        Get<10>(lifetime);
        Get<30>(level1);
        Get<31>(level0);
        table[32] = reinterpret_cast<void *>(&RatioA);
        table[33] = reinterpret_cast<void *>(&RatioB);
    }
    template <int... S> void Bools() { (On<S, 0>([this](const uint32_t *) { return 0xabcdef00u | (is[S] ? 1u : 0u); }), ...); }
    static float __fastcall RatioA(Relation *self) { return self->ratioA; }
    static float __fastcall RatioB(Relation *self) { return self->ratioB; }
};
// The bool slots of a relation.
enum : int {
    kGender1 = 3, kFriend = 11, kFlag12 = 12, kEnemy = 13, kBestFriend = 14, kFlag13 = 15, kLove = 16, kValue3 = 17,
    kNeighborQuery1 = 18, kEngaged = 19, kMarried = 20, kCrush = 21, kSteady = 22, kScoreMarked = 23, kFlag33 = 24,
    kAttribute44 = 25, kUnknown = 26, kFlag11 = 27, kFlag10 = 28, kFlag9 = 29, kValue9 = 34
};

// A bitmap with a part of its image shown.
struct Icon : Bitmap {
    int32_t rect[4] = {0, 3, 40, 23};
    Icon(const std::string &label, uint32_t id) : Bitmap(label, id)
    {
        On<8, 1>([this](const uint32_t *a) {
            std::memcpy(rect, reinterpret_cast<const void *>(a[0]), sizeof rect);
            return Log(name + ".SetImageRect(" + RectText(rect) + ")"), 1u;
        });
        On<9, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), rect, sizeof rect);
            return 1u;
        });
    }
};

struct RelationWorld : PanelWorld {
    Win listener{"listener", 0x700};
    Obj variant{"variant"}, table{"relationships"}, foreign{"foreign"};
    Obj *tableObj = &table;
    std::set<const Win *> proxies; // windows with the hover proxy property
    std::vector<Relation *> relations;
    bool lists = true;             // the bridge's answer
    uint32_t valueCount = 10;
    Neighbor *self = nullptr, *them = nullptr;
    int cellsMade = 0;

    explicit RelationWorld(difftest::Context &ctx) : PanelWorld(ctx)
    {
        for (Win *w : {&window, &outer, &listener}) Dress(*w);
        Watch(listener);
        for (const Obj *object : {&variant, &table, &foreign}) watched.push_back(object);
        bridge.On<12, 2>([this](const uint32_t *a) {
            Log("bridge.ListRelationships(" + NameOf(a[0]) + ")");
            auto *const list = reinterpret_cast<void *>(a[1]);
            for (size_t i = 0; i < relations.size(); ++i) {
                if (i == 1) CallSlot<bool>(list, 9, static_cast<Obj *>(&foreign)); // no relationship
                CallSlot<bool>(list, 9, static_cast<Obj *>(relations[i]));
            }
            return 0xabcdef00u | (lists ? 1u : 0u);
        });
        objects.On<43, 1>([this](const uint32_t *a) {
            return a[0] == sim.guid ? U(&sim) : a[0] == otherSim.guid ? U(&otherSim) : 0u;
        });
        self = &AddNeighbor(static_cast<int16_t>(sim.row), sim.guid, "Ada", "A");
        them = &AddNeighbor(-3, otherSim.guid, "Cy", "C");
        for (Neighbor *neighbor : {self, them}) neighbor->GetObj<12>(tableObj);
        neighbors.On<17, 1>([this](const uint32_t *a) { return a[0] == them->personDataId ? U(them) : 0u; });
        table.On<5, 1>([this](const uint32_t *a) { return static_cast<int32_t>(a[0]) == -3 ? valueCount : 0u; });
        table.On<10, 3>([](const uint32_t *a) {
            return Log("SetValue(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1]) + "," + N(static_cast<int32_t>(a[2])) + ")"),
                   1u;
        });
        for (uint16_t entry = 0; entry <= 0x2a; ++entry) {
            Text_(kTextGroup, kHumanTexts, entry, "human text " + N(entry));
            Text_(kTextGroup, kPetTexts, entry, "pet text " + N(entry));
        }
    }
    // The parts of a window that only these classes use.
    void Dress(Win &w)
    {
        w.On<3, 1>([&w](const uint32_t *a) {
            const auto *const message = reinterpret_cast<const WindowMessage *>(a[0]);
            return Log(w.name + ".DoMessage(" + X(message->id) + "," + X(message->param1) + "," + X(message->param2) + "," +
                       X(message->param3) + ")"),
                   1u;
        });
        w.On<37, 3>([&w](const uint32_t *a) {
            if (a[0] != kIidWin) std::abort();
            using Visitor = bool(__cdecl *)(void *, uint32_t, void *, void *);
            const auto visitor = reinterpret_cast<Visitor>(a[1]);
            for (Obj *const child : w.children) {
                const bool answer = visitor(&w, child->win->id, child->win, reinterpret_cast<void *>(a[2]));
                Log("visited " + child->win->name + " " + N(answer));
            }
            return 1u;
        });
        w.Get<100>(userData);
        w.On<104, 0>([&w](const uint32_t *) { return Log(w.name + ".SetNeedsRedraw"), 0u; });
        w.On<126, 2>([this, &w](const uint32_t *a) {
            if (a[0] != kProxyProperty) std::abort();
            const bool has = proxies.count(&w) != 0;
            if (has) ++variant.refs;
            Put(a[1], has ? &variant : nullptr);
            return 0xabcdef00u | (has ? 1u : 0u);
        });
        // The filter is asked for a reference, as a window does, which goes at once.
        w.On<129, 1>([&w](const uint32_t *a) {
            auto *const filter = reinterpret_cast<uint32_t *>(a[0]);
            const uint32_t refs = CallSlot<uint32_t>(filter, 1);
            Log(w.name + ".AddMessageHook(for " + NameOf(filter[1]) + ", " + N(static_cast<int32_t>(refs)) + ")");
            CallSlot<uint32_t>(filter, 2);
            return 1u;
        });
    }
    Win &AddPart(Win &parent, const std::string &label, uint32_t id)
    {
        Win &part = AddWin(parent, label, id);
        Dress(part);
        return part;
    }
    template <class T> T &AddDressed(Win &parent, const std::string &label, uint32_t id)
    {
        T &part = AddControl<T>(parent, label, id);
        Dress(part.window);
        return part;
    }
    // A thumbnail's window: the marks and the clocks are in a frame of their own.
    void FillCell(Win &cell, const std::string &label)
    {
        AddPart(cell, label + "dailyBar", Thumbnail::kDailyBar);
        AddPart(cell, label + "lifetimeBar", Thumbnail::kLifetimeBar);
        AddDressed<Icon>(cell, label + "portrait", Thumbnail::kPortrait).image = &Make<Buffer>(label + "shape", 50u, 50u);
        AddDressed<Button>(cell, label + "button", Thumbnail::kButton);
        Win &marks = AddPart(cell, label + "frame", 0x10);
        proxies.insert(&marks);
        const std::pair<const char *, uint32_t> icons[] = {{"crush", Thumbnail::kCrushIcon},
                                                           {"friend", Thumbnail::kFriendIcon},
                                                           {"romance", Thumbnail::kRomanceIcon},
                                                           {"bestFriend", Thumbnail::kBestFriendIcon}};
        for (const auto &[part, id] : icons)
            AddDressed<Icon>(marks, label + part, id).image = &Make<Buffer>(label + part + "Image", 245u, 18u);
        AddDressed<TextControl>(cell, label + "dailyText", Thumbnail::kDailyText);
        AddDressed<TextControl>(cell, label + "lifetimeText", Thumbnail::kLifetimeText);
        AddPart(cell, label + "value3", Thumbnail::kFamilyMark);
        for (uint32_t i = 0; i < 5; ++i) AddDressed<Icon>(marks, label + "level" + N(i), Thumbnail::kFirstLevelMark + i);
        for (uint32_t i = 0; i < 9; ++i) AddDressed<Icon>(marks, label + "pet" + N(i), Thumbnail::kFirstPetMark + i);
        AddDressed<Icon>(marks, label + "clockA", Thumbnail::kRatioAClock);
        AddDressed<Icon>(marks, label + "clockB", Thumbnail::kRatioBClock);
        cell.On<84, 1>([&cell](const uint32_t *a) {
            cell.flags = a[0] & 0xff;
            return Log(cell.name + ".SetVisible(" + N(a[0] & 0xff) + ")"), 0u;
        });
    }
    Relation &AddRelation(uint32_t id)
    {
        Relation &relation = Make<Relation>(id);
        difftest::NotCounted quiet;
        relations.push_back(&relation);
        return relation;
    }
    static void RemoveAnywhere(Win &parent, uint32_t id) // wherever it is
    {
        Remove(parent, id);
        for (Obj *const child : parent.children) RemoveAnywhere(*child->win, id);
    }

    uint32_t userData = 0; // of every window
};

// Runs `scenario(route, world)` of a function that belongs to no class on the original's code and on the hook rows'.
void CompareFree(difftest::Context &ctx, const std::string &what, const std::function<void(RelationWorld &)> &tweak,
                 const std::function<void(Route, RelationWorld &)> &scenario)
{
    std::vector<std::string> logs[2];
    for (const Route route : {Route::kOriginal, Route::kHooked}) {
        RelationWorld world(ctx);
        tweak(world);
        gLog.clear();
        difftest::AllocationCounter counter;
        scenario(route, world);
        const int64_t blocks = counter.Blocks();
        ++ctx.cases;
        if (blocks != 0) ctx.Fail("%s (%s): %d blocks left", what.c_str(), RouteName(route), static_cast<int>(blocks));
        world.LogReferences();
        logs[route == Route::kHooked] = gLog;
    }
    ++ctx.cases;
    if (logs[0].empty()) ctx.Fail("%s: the original does nothing", what.c_str());
    SameLogs(ctx, what, logs[0], logs[1]);
}

void Randomize(Relation &relation, std::mt19937 &random)
{
    // One of three flags is set, so that the later answers get their turn.
    for (bool &flag : relation.is) flag = random() % 3 == 0;
    relation.species = static_cast<int32_t>(random() % 4);
    relation.daily = static_cast<int32_t>(random() % 201) - 100;
    relation.lifetime = static_cast<int32_t>(random() % 201) - 100;
    relation.level0 = static_cast<int32_t>(random() % 6);
    relation.level1 = static_cast<int32_t>(random() % 10) - 1;
    const float ratios[] = {0.0f, -1.0f, 0.001f, 0.0011f, 0.25f, 0.5f, 0.96f, 1.0f, 1.5f};
    relation.ratioA = ratios[random() % 9];
    relation.ratioB = ratios[random() % 9];
}

} // namespace

// ---- the shared functions --------------------------------------------------------------------------------------------

DIFF_TEST(RelationshipUi_Selected, 0x65efe1) // and 0x65efae
{
    const std::pair<const char *, std::function<void(RelationWorld &)>> variants[] = {
        {"a Sim", [](RelationWorld &w) { w.sim.data[0xba] = 2; }},
        {"a negative species", [](RelationWorld &w) { w.sim.data[0xba] = 0xfffe; }},
        {"nobody", [](RelationWorld &w) { w.selected = nullptr; }},
        {"no bridge", [](RelationWorld &w) { w.RemoveBridge(); }},
        {"no globals", [](RelationWorld &w) { w.RemoveGlobals(); }},
    };
    PanelStands stands;
    for (const auto &[what, tweak] : variants) {
        CompareFree(ctx, what, tweak, [&ctx](Route route, RelationWorld &) {
            Log("person " + NameOf(CallFree<uint32_t>(ctx, route, 0x65efe1)));
            Log("species " + N(CallFree<int32_t>(ctx, route, 0x65efae)));
        });
    }
}

DIFF_TEST(RelationshipUi_Icon, 0x65fe1f)
{
    PanelStands stands;
    for (const uint32_t width : {240u, 245u, 7u, 0x80000000u, 0u}) { // 0: no image
        CompareFree(ctx, "image " + X(width), [width](RelationWorld &w) {
            Icon &icon = w.AddDressed<Icon>(w.window, "icon", 1);
            if (width) icon.image = &w.Make<Buffer>("picture", width, 18u);
        }, [&](Route route, RelationWorld &world) {
            Icon &icon = *reinterpret_cast<Icon *>(world.window.Find(1, false));
            for (uint32_t picture = 0; picture <= 13; ++picture) {
                using Fn = void(__stdcall *)(void *, uint32_t);
                const Fn show = route == Route::kOriginal
                                    ? ctx.Original<Fn>(0x65fe1f)
                                    : reinterpret_cast<Fn>(hookedtable::HookAt(0x65fe1f)->replacement);
                Log("picture " + N(static_cast<int32_t>(picture)));
                show(nullptr, picture);
                show(&icon, picture);
            }
        });
    }
}

DIFF_TEST(HoverProxies_Install, 0x744829) // and 0x74226b, 0x741ed0
{
    PanelStands stands;
    CompareFree(ctx, "a tree of windows", [](RelationWorld &w) {
        // Two proxies with things in them, one of them below a window without the property, and a proxy in a proxy.
        Win &proxy = w.AddPart(w.window, "proxy", 1);
        Win &inner = w.AddPart(proxy, "inner", 2);
        w.AddPart(inner, "deep", 3);
        w.AddPart(w.window, "plain", 4);
        Win &group = w.AddPart(w.window, "group", 5);
        w.AddPart(group, "member", 6);
        Win &second = w.AddPart(group, "second", 7);
        w.AddPart(second, "part", 8);
        w.proxies = {&w.window, &proxy, &inner, &second};
    }, [&](Route route, RelationWorld &world) {
        Log("installed " + B(CallFree<uint32_t>(ctx, route, 0x744829, static_cast<void *>(&world.window))));
        void *const none = nullptr;
        for (Obj *const child : world.window.children)
            Log("on it " + B(CallFree<uint32_t>(ctx, route, 0x74226b, static_cast<void *>(&world.window), 1u,
                                                static_cast<void *>(child), none)));
    });
}

// ---- the thumbnail ---------------------------------------------------------------------------------------------------

namespace {

struct CellWorld : RelationWorld {
    Relation *relation, *second;
    explicit CellWorld(difftest::Context &ctx) : RelationWorld(ctx)
    {
        FillCell(window, "");
        relation = &AddRelation(otherSim.guid);
        second = &AddRelation(0x77);
        portraitWidth = 40;
        window.proc = nullptr;
    }
};
using CellCalls = Calls<Thumbnail>;
using CellTweak = std::function<void(CellWorld &)>;

void Show(CellCalls &call, Relation *relation, bool showLevel)
{
    call.Face<void>(8, 3, static_cast<void *>(relation), showLevel);
}

void LogCell(CellCalls &call)
{
    std::string line = "id " + X(call.Face<uint32_t>(8, 5)) + ", window " + NameOf(call.Face<uint32_t>(8, 6)) + ", frames " +
                       N(call->mRatioAFrame) + " " + N(call->mRatioBFrame) + ", relation " +
                       NameOf(U(call->mRelationship.Get())) + ", parts";
    const auto *const parts = reinterpret_cast<const uint32_t *>(&call->mFamilyMark);
    for (const uint32_t *part = parts; part < reinterpret_cast<const uint32_t *>(&call->mRatioAFrame); ++part)
        line += " " + NameOf(*part);
    Log(line + " " + NameOf(U(call->mDailyBar.Get())) + " " + NameOf(U(call->mLifetimeBar.Get())));
}

template <class Scenario>
void CompareCell(difftest::Context &ctx, const std::string &what, const std::string &expected, const CellTweak &tweak,
                 Scenario scenario)
{
    Run<Thumbnail, CellWorld>(ctx, what, expected, tweak, scenario);
}
const CellTweak kWholeCell = [](CellWorld &) {};

} // namespace

DIFF_TEST(TSWinProcRelationshipThumbnail_Lifetime, 0x65e501) // and 0x65e66e, 0x65eaee, 0x65fbff
{
    PanelStands stands;
    CheckConstructor<Thumbnail>(ctx, 0x65e501, 0x65e66e, {});
    CheckDeleting<Thumbnail>(ctx, 5);
    CheckRelease<Thumbnail>(ctx);
    CheckInterfaces<Thumbnail>(ctx, {0x6ba17dc8u, 1u, 0x22e85d8eu, 0u, 0x37f2931fu});
    CompareCell(ctx, "the destructor lets go", "released", kWholeCell, [](CellCalls &call, CellWorld &world) {
        call.Attach(&world.window);
        Show(call, world.relation, true);
        gLogReleases = true;
    });
}

DIFF_TEST(TSWinProcRelationshipThumbnail_Attach, 0x660f5c) // and 0x6616c1
{
    PanelStands stands;
    const std::pair<const char *, CellTweak> variants[] = {
        {"all of it", kWholeCell},
        {"with cheats", [](CellWorld &w) { w.cheats = true; }},
        {"no bars", [](CellWorld &w) { w.noClass.insert(0xcc30c4fb); }},
        {"no daily bar", [](CellWorld &w) { w.RemoveAnywhere(w.window, 0xa1); }},
        {"no lifetime bar", [](CellWorld &w) { w.RemoveAnywhere(w.window, 0xa2); }},
        {"no portrait", [](CellWorld &w) { w.RemoveAnywhere(w.window, 0xa3); }},
        {"no shape", [](CellWorld &w) { reinterpret_cast<Icon *>(w.window.Find(0xa3, true))->image = nullptr; }},
        {"nothing", [](CellWorld &w) { w.window.children.clear(); }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareCell(ctx, what, "attached", tweak, [](CellCalls &call, CellWorld &world) {
            Log("attached " + B(call.Attach(nullptr)));
            LogCell(call);
            Log("attached " + B(call.Attach(&world.window)));
            LogCell(call);
            Show(call, world.relation, false);
            call.Face<void>(8, 4, 1u);
            gLogReleases = true;
            Log("detached " + B(call.Detach(&world.window)));
            gLogReleases = false;
            LogCell(call);
            call.Face<void>(8, 4, 1u); // no button
            Show(call, world.second, true);
            LogCell(call);
        });
    }
}

DIFF_TEST(TSWinProcRelationshipThumbnail_Command, 0x66147f) // and 0x660088
{
    PanelStands stands;
    const std::pair<const char *, CellTweak> variants[] = {
        {"all of it", kWholeCell},
        {"few values", [](CellWorld &w) { w.valueCount = 2; }},
        {"one value", [](CellWorld &w) { w.valueCount = 1; }},
        {"no values", [](CellWorld &w) { w.valueCount = 0; }},
        {"three values", [](CellWorld &w) { w.valueCount = 3; }},
        {"no table", [](CellWorld &w) { w.tableObj = nullptr; }},
        {"nobody", [](CellWorld &w) { w.selected = nullptr; }},
        {"no neighbors", [](CellWorld &w) { w.neighborsObj = nullptr; }},
        {"no neighbor", [](CellWorld &w) { w.neighborById.clear(); }},
        {"a stranger", [](CellWorld &w) { w.relation->personDataId = 0x99; }},
        {"the other is nobody",
         [](CellWorld &w) {
             w.relation->personDataId = 0;
             w.them->personDataId = 0;
         }},
        {"no bars", [](CellWorld &w) { w.noClass.insert(0xcc30c4fb); }},
        {"no button", [](CellWorld &w) { w.RemoveAnywhere(w.window, 0xa4); }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareCell(ctx, what, "command", tweak, [](CellCalls &call, CellWorld &world) {
            const auto send = [&](uint32_t command) {
                Log("command " + X(command) + " " + B(call.Send(13, &world.window, Message(3, command, 0xa4))));
            };
            for (const uint32_t command : {kClicked, kBarMoved, 5u}) send(command);
            call.Attach(&world.window);
            send(kBarMoved); // without a relationship
            Show(call, world.relation, true);
            send(kClicked);
            world.userData = U(&world.listener);
            send(kClicked);
            for (int changed = 0; changed < 4; ++changed) {
                for (size_t i = 0; i < world.bars.size(); ++i) {
                    world.bars[i]->changed = (changed >> i & 1) != 0;
                    world.bars[i]->value = static_cast<int32_t>(17 * i) - 30;
                }
                send(kBarMoved);
            }
            call.Face<void>(8, 4, 0u);
            call.Face<void>(8, 4, 0x100u); // only the low byte counts
        });
    }
}

DIFF_TEST(TSWinProcRelationshipThumbnail_Show, 0x65fd7e) // and 0x65f40c, 0x660e92, 0x660c9f, 0x6608bf, 0x6607b0, 0x6605d8,
                                                         // 0x6607eb, 0x6606b4, 0x660a0f, 0x660d93
{
    PanelStands stands;
    const std::pair<const char *, CellTweak> variants[] = {
        {"all of it", kWholeCell},
        {"nothing", [](CellWorld &w) { w.window.children.clear(); }},
        {"no portraits", [](CellWorld &w) { w.portraitWidth = 0; }},
        {"no shape", [](CellWorld &w) { reinterpret_cast<Icon *>(w.window.Find(0xa3, true))->image = nullptr; }},
        {"no thumbnails", [](CellWorld &w) { w.uiServices.On<4, 0>([](const uint32_t *) { return 0u; }); }},
        {"no services", [](CellWorld &w) { w.cells.Set(0x10cc2a0, nullptr), w.cells.Set(0x10c9378, nullptr); }},
        {"nobody", [](CellWorld &w) { w.selected = nullptr; }},
    };
    constexpr uint32_t kParts[] = {0x660e92, 0x660c9f, 0x6608bf, 0x6607b0, 0x6605d8,
                                   0x6607eb, 0x6606b4, 0x660a0f, 0x660d93};
    for (const auto &[what, tweak] : variants) {
        CompareCell(ctx, what, "SetVisible", tweak, [&](CellCalls &call, CellWorld &world) {
            Show(call, world.relation, true);
            Show(call, nullptr, true);
            call.Attach(&world.window);
            Show(call, nullptr, false);
            Show(call, world.relation, true);
            Show(call, world.relation, false); // the same again: no new portrait
            for (const uint32_t part : kParts) call.Rva<void>(part);
            Log("a pet " + B(call.Rva<uint32_t>(0x65f40c)));
            Show(call, world.second, true);
            Show(call, nullptr, false);
            LogCell(call);
        });
    }
    // The marks and the icons, in every kind of relationship.
    CompareCell(ctx, "one tie at a time", "SetVisible(1)", kWholeCell, [](CellCalls &call, CellWorld &world) {
        call.Attach(&world.window);
        for (const int32_t species : {0, 1, 2, 3}) {
            for (const int32_t otherSpecies : {0, 1, 3}) {
                world.sim.data[0xba] = static_cast<uint16_t>(species);
                world.relation->species = otherSpecies;
                for (bool &flag : world.relation->is) {
                    flag = true;
                    Log("tie " + N(static_cast<int32_t>(&flag - world.relation->is)));
                    Show(call, world.relation, true);
                    flag = false;
                }
            }
        }
    });
    CompareCell(ctx, "levels and clocks", "SetImageRect", kWholeCell, [](CellCalls &call, CellWorld &world) {
        call.Attach(&world.window);
        for (int32_t level = -1; level <= 9; ++level) {
            world.relation->level1 = level;
            Show(call, world.relation, true);
            Show(call, world.relation, false);
        }
        for (int step = -4; step <= 52; ++step) {
            const float ratio = static_cast<float>(step) / 48.0f;
            for (const bool both : {false, true}) {
                world.relation->ratioA = both ? ratio : 0.0f;
                world.relation->ratioB = ratio;
                Log("ratio " + N(step));
                Show(call, world.relation, false);
                Log("frames " + N(call->mRatioAFrame) + " " + N(call->mRatioBFrame));
            }
        }
    });
    CompareCell(ctx, "random", "SetVisible(1)", kWholeCell, [&](CellCalls &call, CellWorld &world) {
        std::mt19937 random(261223);
        call.Attach(&world.window);
        for (int i = 0; i < 150; ++i) {
            world.sim.data[0xba] = static_cast<uint16_t>(random() % 5 == 4 ? 0xffff : random() % 4);
            Relation *const relation = random() % 2 ? world.relation : world.second;
            Randomize(*relation, random);
            Log("round " + N(i));
            Show(call, relation, random() % 2 != 0);
            Log("a pet " + B(call.Rva<uint32_t>(0x65f40c)));
            call.Rva<void>(kParts[random() % 9]);
        }
    });
}

// ---- the description -------------------------------------------------------------------------------------------------

namespace {

struct DescriptionWorld : RelationWorld {
    Relation *relation;
    explicit DescriptionWorld(difftest::Context &ctx) : RelationWorld(ctx)
    {
        const int32_t places[][4] = {{5, 2, 60, 12}, {5, 16, 70, 12}, {6, 30, 80, 12}, {40, 31, 50, 9}}; // left, top, size
        for (uint32_t i = 0; i < 4; ++i) {
            TextControl &text = AddDressed<TextControl>(window, "text" + N(i), 0xa1 + i);
            text.window.left = places[i][0];
            text.window.top = places[i][1];
            text.window.width = places[i][2];
            text.window.height = places[i][3];
            text.bottomAfterSizing = 40 + 13 * static_cast<int32_t>(i);
        }
        window.height = 60;
        relation = &AddRelation(otherSim.guid);
    }
};
using DescriptionCalls = Calls<Description>;
using DescriptionTweak = std::function<void(DescriptionWorld &)>;
const DescriptionTweak kWholePopup = [](DescriptionWorld &) {};

std::string TextOf(DescriptionCalls &call, uint32_t rva)
{
    alignas(cRZString) uint8_t memory[sizeof(cRZString)];
    auto *const text = reinterpret_cast<cRZString *>(memory);
    const bool returnsIt = call.Rva<void *>(rva, static_cast<void *>(memory)) == memory;
    std::string answer = (returnsIt ? "'" : "elsewhere '") + std::string(text->ToChar()) + "'";
    text->~cRZString();
    return answer;
}

} // namespace

DIFF_TEST(TSWinProcRelationshipDescription_Lifetime, 0x65e4b4) // and 0x65e61e, 0x65eacc, 0x65fbac, 0x65f312, 0x66169e,
                                                               // 0x660f2d, 0x5da4c4, 0x5d723b
{
    PanelStands stands;
    PopupStands popups;
    CheckConstructor<Description>(ctx, 0x65e4b4, 0x65e61e, {0x18, 0x1c, 0x20, 0x24, 0x50, 0x7c, 0x80, 0x84, 0x88, 0x98});
    CheckDeleting<Description>(ctx, 5);
    CheckRelease<Description>(ctx);
    CheckInterfaces<Description>(ctx, {cITSWinProcRelationshipDescription::kIid, 0xacc9d81cu, 1u, 0x22e85d8eu, 0u, 0x6ba17dc8u});
    for (const bool attaches : {true, false}) {
        Run<Description, DescriptionWorld>(
            ctx, "attach and detach", "attached", [attaches](DescriptionWorld &w) { w.popupAttaches = attaches; },
            [attaches](DescriptionCalls &call, DescriptionWorld &world) {
                Log("script " + X(call.Slot<uint32_t>(25)) + ", popup +" +
                    X(call.Face<uint32_t>(0x90, 3) - U(call.subject.get())));
                Log("attached " + B(call.Attach(&world.window)));
                if (attaches) Log("least height " + N(static_cast<int32_t>(call->mLeastHeight)));
                const auto show = [&call] { Log("shows " + NameOf(U(call->mRelationship.Get()))); };
                call.Face<void>(0x90, 4, static_cast<void *>(world.relation));
                show();
                call.Slot<void>(27);
                show();
                call.Face<void>(0x90, 4, static_cast<void *>(world.relation));
                Log("detached " + B(call.Detach(&world.window)));
                show();
                call.Face<void>(0x90, 4, static_cast<void *>(world.relation));
                gLogReleases = true;
            });
    }
}

DIFF_TEST(TSWinProcRelationshipDescription_Texts, 0x65eca6) // and 0x65f012, 0x65efff
{
    PanelStands stands;
    PopupStands popups;
    Run<Description, DescriptionWorld>(
        ctx, "texts", "human text 3", kWholePopup, [](DescriptionCalls &call, DescriptionWorld &world) {
            const auto show = [&call](const std::string &what) {
                Log(what + ": species " + N(call.Rva<int32_t>(0x65efff)) + ", " + TextOf(call, 0x65eca6) + ", " +
                    TextOf(call, 0x65f012));
            };
            show("no relationship");
            call.Face<void>(0x90, 4, static_cast<void *>(world.relation));
            for (const int32_t species : {0, 1, 2, 3, 4, -1}) {
                for (const int32_t otherSpecies : {0, 1, 2, 3, 4, -1}) {
                    world.sim.data[0xba] = static_cast<uint16_t>(species);
                    world.relation->species = otherSpecies;
                    const std::string pair = N(species) + " to " + N(otherSpecies);
                    show(pair);
                    for (bool &flag : world.relation->is) {
                        flag = true;
                        show(pair + ", tie " + N(static_cast<int32_t>(&flag - world.relation->is)));
                        flag = false;
                    }
                    for (const float ratio : {0.001f, 0.0011f}) {
                        world.relation->ratioB = ratio;
                        show(pair + ", ratio");
                    }
                    world.relation->ratioB = 0;
                }
            }
            std::mt19937 random(5);
            for (int i = 0; i < 500; ++i) {
                Randomize(*world.relation, random);
                world.sim.data[0xba] = static_cast<uint16_t>(random() % 2 ? 0 : random() % 4);
                if (random() % 2) world.relation->species = 0;
                show("round " + N(i));
            }
            world.selected = nullptr;
            show("nobody");
        });
}

DIFF_TEST(TSWinProcRelationshipDescription_Show, 0x65f80c)
{
    PanelStands stands;
    PopupStands popups;
    const std::pair<const char *, DescriptionTweak> variants[] = {
        {"as it is", kWholePopup},
        {"no name", [](DescriptionWorld &w) { w.Remove(w.window, 0xa1); }},
        {"no title", [](DescriptionWorld &w) { w.Remove(w.window, 0xa2); }},
        {"no text", [](DescriptionWorld &w) { w.Remove(w.window, 0xa3); }},
        {"no ratio text", [](DescriptionWorld &w) { w.Remove(w.window, 0xa4); }},
        {"no texts", [](DescriptionWorld &w) { w.window.children.clear(); }},
        {"a large window", [](DescriptionWorld &w) { w.window.height = 300; }},
        {"a long text", [](DescriptionWorld &w) {
             reinterpret_cast<TextControl *>(w.window.Find(0xa3, false))->bottomAfterSizing = 400;
         }},
        {"a text above the window", [](DescriptionWorld &w) {
             reinterpret_cast<TextControl *>(w.window.Find(0xa3, false))->bottomAfterSizing = -200;
             w.Remove(w.window, 0xa4);
         }},
    };
    for (const auto &[what, tweak] : variants) {
        Run<Description, DescriptionWorld>(
            ctx, what, "popup.UpdateLayout", tweak, [](DescriptionCalls &call, DescriptionWorld &world) {
                call.Face<void>(0x90, 4, static_cast<void *>(world.relation));
                call.Slot<void>(26); // without a window
                call.Attach(&world.window);
                for (const float ratio : {0.0f, 0.001f, 0.0011f, 1.0f}) {
                    world.relation->ratioA = ratio;
                    world.relation->is[kMarried] = ratio == 1.0f;
                    call.Slot<void>(26);
                }
                call.Slot<void>(27);
                call.Slot<void>(26); // without a relationship
            });
    }
}

// ---- the panel -------------------------------------------------------------------------------------------------------

namespace {

struct ListWorld : RelationWorld {
    Obj treeProc{"treeProc"}, tree{"tree"};
    Win treeWindow{"treeWindow", 0x600};
    Win *containers[2], *areas[2], *headers[2];
    bool canMakeTree = true;

    explicit ListWorld(difftest::Context &ctx) : RelationWorld(ctx)
    {
        for (uint32_t i = 0; i < 2; ++i) {
            containers[i] = &AddPart(window, "container" + N(i), 0x1000 * (i + 1));
            areas[i] = &AddPart(*containers[i], "area" + N(i), 6);
            headers[i] = &AddPart(*containers[i], "header" + N(i), 7);
            areas[i]->screen[0] = 100 + static_cast<int32_t>(i);
            areas[i]->width = 333;
            headers[i]->screen[3] = 200 + static_cast<int32_t>(i);
            for (uint32_t id : {0xba16775u, 0xba16776u, 0xba16777u, 0xba16778u, 0xba16779u, 0xba1677fu})
                AddDressed<Button>(*containers[i], "button" + X(id) + "." + N(i), id);
        }
        for (uint32_t id : {0x10a1u, 0x10a3u, 0x20a1u, 0x20a3u, 0x1001u, 0x1003u, 0x2001u, 0x2003u})
            AddPart(window, "look" + X(id), id);
        portraitWidth = 40;
        makePanel = [this] {
            const std::string label = "cell" + N(cellsMade++);
            Win &cell = Make<Win>(label, 0x800u);
            difftest::NotCounted quiet;
            Watch(cell);
            Dress(cell);
            FillCell(cell, label + ".");
            return &cell;
        };
        treeProc.On<6, 2>([](const uint32_t *a) { return Log("tree attached to " + NameOf(a[0])), 1u; });
        treeProc.On<7, 2>([](const uint32_t *a) { return Log("tree detached from " + NameOf(a[0])), 1u; });
        tree.On<3, 0>([this](const uint32_t *) { return U(&treeProc); });
        tree.On<5, 2>([](const uint32_t *a) { return Log("tree.SetView(" + NameOf(a[0]) + "," + X(a[1]) + ")"), 0u; });
        AddPart(treeWindow, "treeView", 0x2000);
        makeOther = [this](uint32_t classId, uint32_t iid) {
            return classId == kFamilyTree && iid == cITSWinProcPOVFamilyTree::kIid ? &tree : nullptr;
        };
        scripts[kTreeScript] = &treeWindow;
        Dress(treeWindow);
        Watch(treeWindow);
        for (const Obj *object : {&treeProc, &tree}) watched.push_back(object);

        for (uint32_t i = 0; i < 9; ++i) {
            Relation &relation = AddRelation(0x100 + i);
            relation.lifetime = static_cast<int32_t>(i * 7 % 9) * 10;
            relation.level0 = static_cast<int32_t>(i * 5 % 9);
            relation.level1 = static_cast<int32_t>(i);
            relation.is[kNeighborQuery1] = i % 2 == 0;
            relation.is[kValue3] = i % 3 == 0;
            relation.is[kFriend] = i == 1 || i == 4;
            relation.is[kBestFriend] = i == 2;
            relation.ratioB = i == 6 ? 0.5f : i == 7 ? 0.001f : 0.0f;
            relation.is[kAttribute44] = i == 5;
            relation.is[kUnknown] = i == 8;
        }
        relations[3]->personDataId = otherSim.guid;
    }
};
using ListCalls = Calls<Panel>;
using ListTweak = std::function<void(ListWorld &)>;
const ListTweak kWholePanel = [](ListWorld &) {};

void LogList(ListCalls &call)
{
    std::string line = "filter " + N(call->mFilter) + ", selected " + X(call->mSelectedId) +
                       (call->mDescription ? ", description" : "") + (call->mLevelsAvailable ? ", levels" : "") + ", list";
    for (const auto &relation : call->mRelationships) line += " " + NameOf(U(relation.Get()));
    Log(line);
    for (const auto &relation : call->mRelationships)
        if (!relation) Log("a null in the list");
}

// Attached, with the parts the grid would have found, and `count` cells of the panel's own.
void Open(ListCalls &call, ListWorld &world, uint32_t count)
{
    call.Attach(&world.window);
    for (int i = 0; i < 2; ++i) {
        call->mContainerWin[i] = world.containers[i]->As<ifaces::cIGZWin>();
        call->mThumbArea[i] = world.areas[i]->As<ifaces::cIGZWin>();
        call->mHeaderWin[i] = world.headers[i]->As<ifaces::cIGZWin>();
    }
    for (uint32_t i = 0; i < count; ++i) {
        Panel::GridCell cell;
        Log("made " + B(call.Slot<uint32_t>(28, static_cast<void *>(world.areas[0]), &cell)) + " " + NameOf(U(cell.mWindow.Get())));
        call->mCells.push_back(cell);
    }
    call->mVisibleCellCount = count;
}

template <class Scenario>
void ComparePanel(difftest::Context &ctx, const std::string &what, const std::string &expected, const ListTweak &tweak,
                  Scenario scenario)
{
    Run<Panel, ListWorld>(ctx, what, expected, tweak, scenario);
}

} // namespace

DIFF_TEST(TSWinProcPanelRelationships_Lifetime, 0x65e3f4) // and 0x65e5c0, 0x65eaaa, 0x65ec5d, 0x65eca0, 0x65fb34
{
    PanelStands stands;
    CheckConstructor<Panel>(ctx, 0x65e3f4, 0x65e5c0,
                            {0x2c, 0x30, 0x80, 0x88, 0x8c, 0x90, 0xa0,                            // the grid's
                             0xac, 0xb0, 0xb4, 0xb8, 0xbc, 0xc0, 0xc4, 0xc8, 0xcc, 0xd0, 0xd4, 0xd8, 0xdc, 0xe0,
                             0xe4, 0xe8, 0xec, 0xf0, 0xf4, 0xf8, 0xfc, 0x100, 0x104, 0x108, 0x10c, 0x110, 0x114, 0x118,
                             0x16c, 0x184, 0x188});
    CheckDeleting<Panel>(ctx, 5, [](Panel &panel) { panel.mWindowMessages.mIds.insert(5); });
    CheckRelease<Panel>(ctx);
    CheckCreate<Panel>(ctx, 0x65ec5d, 0x164, 0x47e17d0f);
    for (const Route route : {Route::kOriginal, Route::kHooked}) {
        ++ctx.cases;
        if (CallFree<uint32_t>(ctx, route, 0x65eca0) != 0x47e17d0e) ctx.Fail("0x65eca0: another class id");
    }
    GridStands grids;
    CheckInterfaces<Panel>(ctx, {0x47e17d0fu, 0xcbb39432u, 0x452294aau, 0x2c69749du, 1u, 0x22e85d8eu, 0u, 0x67e17d05u});
    ComparePanel(ctx, "the destructor lets go", "released", kWholePanel, [](ListCalls &call, ListWorld &world) {
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
        LogList(call);
        PopupStands popups;
        Open(call, world, 2);
        call.Rva<void>(0x65f443, 5);
        call.Rva<void>(0x660349, world.otherSim.guid);
        LogList(call);
        gLogReleases = true;
    });
}

DIFF_TEST(TSWinProcPanelRelationships_Attach, 0x660eb4) // and 0x661649
{
    PanelStands stands;
    GridStands grids;
    PopupStands popups;
    const std::pair<const char *, ListTweak> variants[] = {
        {"as it is", kWholePanel},
        {"refused by the grid", [](ListWorld &w) { w.gridAttaches = false; }},
        {"no bridge", [](ListWorld &w) { w.RemoveBridge(); }},
        {"no globals", [](ListWorld &w) { w.RemoveGlobals(); }},
    };
    for (const auto &[what, tweak] : variants) {
        ComparePanel(ctx, what, "attached", tweak, [](ListCalls &call, ListWorld &world) {
            call->mFlags = 0xffffffff;
            for (auto *margins : {&call->mThumbMarginX, &call->mThumbMarginY})
                for (auto &margin : *margins) margin = 9;
            for (int i = 0; i < 2; ++i) call->mRows[i] = call->mMaxCells[i] = 9;
            Log("attached " + B(call.Attach(&world.window)));
            Log("bridge " + NameOf(U(call->mBridge)));
            LogList(call);
            Log("detached " + B(call.Detach(&world.window)));
            LogList(call);
        });
    }
    for (const bool described : {false, true}) {
        ComparePanel(ctx, "detach", "detached", kWholePanel, [described](ListCalls &call, ListWorld &world) {
            Open(call, world, 1);
            call.Rva<void>(0x65f443, 5);
            if (described) call.Rva<void>(0x660349, 0x101u);
            gLogReleases = true;
            Log("detached " + B(call.Detach(&world.window)));
            gLogReleases = false;
            LogList(call);
            call.Rva<void>(0x65f443, 5); // the bridge stays, the window does not
            call.Rva<void>(0x660349, 0x101u);
            LogList(call);
        });
    }
}

DIFF_TEST(TSWinProcPanelRelationships_List, 0x65f443) // and 0x65fc44, 0x65fd1d, 0x65ef9e, 0x660a04
{
    PanelStands stands;
    GridStands grids;
    PopupStands popups;
    const std::pair<const char *, ListTweak> variants[] = {
        {"as it is", kWholePanel},
        {"nobody", [](ListWorld &w) { w.selected = nullptr; }},
        {"nobody known", [](ListWorld &w) { w.relations.clear(); }},
        {"no list", [](ListWorld &w) { w.lists = false; }},
        {"no bridge", [](ListWorld &w) { w.RemoveBridge(); }},
        {"no buttons",
         [](ListWorld &w) {
             for (Win *container : w.containers) container->children.clear();
         }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const uint32_t count : {0u, 2u}) {
            ComparePanel(ctx, what, "filter 3", tweak, [count](ListCalls &call, ListWorld &world) {
                call.Rva<void>(0x65f443, 5); // without a window
                Open(call, world, count);
                call->mCurrentPage = 3;
                for (const int32_t filter : {0, 1, 2, 3, 4, 5, 6, 5}) {
                    call.Rva<void>(0x65f443, filter);
                    LogList(call);
                    Log("items " + N(static_cast<int32_t>(call.Slot<uint32_t>(25))));
                }
                call.Rva<void>(0x660349, 0x101u); // described from now on
                for (const bool shown : {false, true}) {
                    world.popupShown = shown;
                    for (const int32_t filter : {5, 3, 2}) {
                        call.Rva<void>(0x65f443, filter);
                        LogList(call);
                    }
                }
                call.Rva<void>(0x660349, world.otherSim.guid);
                call.Face<void>(0x160, 4);
                LogList(call);
                call.Face<void>(0x160, 5);
            });
        }
    }
    // Only some Sims have the levels.
    ComparePanel(ctx, "another person", "filter 4", kWholePanel, [](ListCalls &call, ListWorld &world) {
        Open(call, world, 0);
        for (const int32_t filter : {4, 1}) {
            for (int kind = 0; kind < 16; ++kind) {
                world.otherSim.human = (kind & 1) != 0;
                world.otherSim.toddler = (kind & 2) != 0;
                world.otherSim.child = (kind & 4) != 0;
                call.Rva<void>(0x65f443, filter);
                call.Face<void>(0x160, 13, static_cast<void *>(kind & 8 ? nullptr : &world.otherSim));
                LogList(call);
                world.otherSim.human = true;
                world.otherSim.toddler = world.otherSim.child = false;
                call.Face<void>(0x160, 13, static_cast<void *>(&world.otherSim));
                LogList(call);
            }
        }
    });
    // Longer lists, with ties.
    ComparePanel(ctx, "random lists", "filter 5", kWholePanel, [](ListCalls &call, ListWorld &world) {
        std::mt19937 random(11);
        Open(call, world, 0);
        for (int i = 0; i < 30; ++i) {
            {
                difftest::NotCounted quiet;
                world.relations.clear();
                for (uint32_t k = 0; k < random() % 60; ++k) {
                    Relation &relation = world.AddRelation(0x200 + k);
                    Randomize(relation, random);
                    relation.is[kAttribute44] = relation.is[kUnknown] = false;
                    relation.lifetime /= 25;
                    const char *const names[] = {"Al", "al", "Bo", "bea", "Cy"};
                    relation.first.FromChar(names[random() % 5]);
                    relation.catalogText.FromChar(names[random() % 5]);
                }
            }
            call.Rva<void>(0x65f443, static_cast<int32_t>(4 + i % 2));
            LogList(call);
        }
    });
}

DIFF_TEST(TSWinProcPanelRelationships_Orders, 0x65e82a) // and 0x65e7fc
{
    PanelStands stands;
    struct Interaction : Obj {
        Obj object, info;
        Obj *objectObj = &object, *infoObj = &info;
        uint32_t guid = 0;
        bool isPerson = true;
        explicit Interaction(const std::string &label) : Obj(label), object(label + ".object"), info(label + ".info")
        {
            GetObj<63>(objectObj);
            object.GetObj<61>(infoObj);
            info.Get<28>(guid);
            info.On<38, 0>([this](const uint32_t *) { return 0xabcdef00u | (isPerson ? 1u : 0u); });
        }
    };
    for (const bool haveObjects : {true, false}) {
        CompareFree(ctx, "orders", [haveObjects](RelationWorld &w) { if (!haveObjects) w.objectsObj = nullptr; },
                    [&ctx](Route route, RelationWorld &world) {
            std::mt19937 random(3);
            std::vector<Relation *> &all = world.relations;
            const char *const names[] = {"Amy", "amy", "Bob", "\xe9z", "a", ""};
            {
                difftest::NotCounted quiet;
                for (uint32_t i = 0; i < 24; ++i) {
                    Relation &relation = world.AddRelation(i == 3    ? world.sim.guid
                                                           : i == 7  ? world.otherSim.guid
                                                           : i == 22 ? 0 // as an interaction with nobody has it
                                                                     : 0x300 + i);
                    relation.lifetime = static_cast<int32_t>(random() % 2);
                    relation.level0 = static_cast<int32_t>(random() % 3) - 1;
                    relation.catalogText.FromChar(names[random() % 6]);
                    relation.first.FromChar(names[random() % 6]);
                }
                all.push_back(nullptr);
            }
            Interaction &current = world.Make<Interaction>("current"), &chosen = world.Make<Interaction>("chosen");
            struct Order {
                void *person;
            };
            for (int round = 0; round < 14; ++round) {
                world.sim.onLot = (round & 1) != 0;
                world.otherSim.onLot = round % 3 != 0;
                world.sim.currentInteraction = round >= 2 ? &current : nullptr;
                world.sim.selectedInteraction = round >= 4 ? &chosen : nullptr;
                current.guid = all[static_cast<size_t>(round)]->personDataId;
                chosen.guid = all[static_cast<size_t>(round) + 5]->personDataId;
                current.isPerson = round != 6;
                current.objectObj = round == 7 ? nullptr : &current.object;
                current.infoObj = round == 8 ? nullptr : &current.info;
                chosen.objectObj = round == 9 ? nullptr : &chosen.object;
                chosen.isPerson = round != 10;
                const Order order{round == 11 ? nullptr : &world.sim};
                std::string line = "round " + N(round) + ": ", levels;
                for (Relation *const a : all) {
                    for (Relation *const b : all) {
                        line += CallRva<bool>(ctx, route, 0x65e82a, const_cast<Order *>(&order), static_cast<void *>(a),
                                              static_cast<void *>(b)) ? '1' : '0';
                        if (round == 0)
                            levels += CallRva<bool>(ctx, route, 0x65e7fc, const_cast<Order *>(&order), static_cast<void *>(a),
                                                    static_cast<void *>(b)) ? '1' : '0';
                    }
                    line += ' ';
                    levels += ' ';
                }
                Log(line);
                Log(levels);
            }
        });
    }
}

DIFF_TEST(TSWinProcPanelRelationships_Cells, 0x65eb10) // and 0x6600a3, 0x65f3a4
{
    PanelStands stands;
    GridStands grids;
    PopupStands popups;
    ComparePanel(ctx, "cells", "made true", kWholePanel, [](ListCalls &call, ListWorld &world) {
        Open(call, world, 3);
        for (const int32_t filter : {5, 4, 3}) {
            call.Rva<void>(0x65f443, filter);
            call->mSelectedId = call->mRelationships.empty() ? 0 : call->mRelationships[0]->GetPersonDataId();
            for (uint32_t index = 0; index < 8; ++index)
                Log("filled " + B(call.Slot<uint32_t>(27, &call->mCells[index % 3], index)));
        }
        Panel::GridCell empty;
        Log("filled " + B(call.Slot<uint32_t>(27, &empty, 0u)));
        call.Slot<void>(35, &empty);
        call.Slot<void>(35, &call->mCells[1]);
        // A cell with something else in it.
        Obj foreign("other");
        empty.mWinProc = foreign.As<cIGZWinProc>();
        empty.mWindow = world.listener.As<ifaces::cIGZWin>();
        Log("filled " + B(call.Slot<uint32_t>(27, &empty, 0u)));
        call.Slot<void>(35, &empty);
        empty.mWinProc = nullptr;
        Log("foreign " + N(foreign.refs));
    });
    const std::pair<const char *, ListTweak> variants[] = {
        {"no script", [](ListWorld &w) { w.scriptsLoad = false; }},
        {"no report", [](ListWorld &w) { w.scriptsReport = false; }},
        {"no window", [](ListWorld &w) { w.makePanel = [] { return nullptr; }; }},
    };
    for (const auto &[what, tweak] : variants) {
        ComparePanel(ctx, what, "made false", tweak, [](ListCalls &call, ListWorld &world) {
            Panel::GridCell cell;
            Log("made " + B(call.Slot<uint32_t>(28, static_cast<void *>(world.areas[0]), &cell)));
            Log("window " + NameOf(U(cell.mWindow.Get())) + (cell.mWinProc ? ", procedure" : ""));
        });
    }
}

DIFF_TEST(TSWinProcPanelRelationships_Description, 0x660349) // and 0x65f318, 0x661797
{
    PanelStands stands;
    GridStands grids;
    PopupStands popups;
    const std::pair<const char *, ListTweak> variants[] = {
        {"as it is", kWholePanel},
        {"no popup", [](ListWorld &w) { w.popupLoads = false; }},
        {"shown already", [](ListWorld &w) { w.popupShown = true; }},
    };
    for (const auto &[what, tweak] : variants) {
        ComparePanel(ctx, what, "popup.LoadWindow", tweak, [](ListCalls &call, ListWorld &world) {
            call.Rva<void>(0x660349, 0x101u); // without a window
            call.Rva<void>(0x65f318);
            Open(call, world, 3);
            call.Rva<void>(0x660349, 0x101u); // without a list
            call.Rva<void>(0x65f443, 5);
            for (uint32_t i = 0; i < 3; ++i) call.Slot<uint32_t>(27, &call->mCells[i], i);
            for (const uint32_t expanded : {0u, 1u}) {
                call->mExpanded = expanded;
                for (const uint32_t id : {0x100u, 0x106u, 0x101u, 0x999u, world.otherSim.guid}) {
                    Log("describe " + X(id));
                    call.Rva<void>(0x660349, id);
                    LogList(call);
                    if (call->mDescription) {
                        const auto *const popup = static_cast<Description *>(call->mDescription.Get());
                        Log("described " + NameOf(U(popup->mRelationship.Get())));
                    }
                }
                call.Slot<void>(41);
            }
            call.Rva<void>(0x65f318);
            LogList(call);
            world.popupShown = true;
            call.Slot<void>(41);
            call->mHeaderWin[1] = nullptr;
            call.Slot<void>(41);
            call->mThumbArea[1] = nullptr;
            call.Slot<void>(41);
            call->mHeaderWin[1] = world.headers[1]->As<ifaces::cIGZWin>();
            call.Slot<void>(41);
            world.popupShown = false;
            call.Rva<void>(0x660349, 0x100u);
            call->mCells[0].mWinProc = nullptr; // a cell without a thumbnail
            call.Rva<void>(0x660349, 0x101u);
            call.Rva<void>(0x65f318);
            call.Face<void>(0x160, 6, static_cast<void *>(&world.listener));
            Log("listener " + NameOf(U(call->mSizeListener)));
            call.Slot<void>(41);
        });
    }
}

DIFF_TEST(TSWinProcPanelRelationships_Messages, 0x65ec21) // and 0x661459, 0x6613d6
{
    PanelStands stands;
    GridStands grids;
    PopupStands popups;
    ComparePanel(ctx, "messages", "grid.DoWinProcMessage", kWholePanel, [](ListCalls &call, ListWorld &world) {
        Open(call, world, 1);
        for (const uint32_t shown : {3u, 1u, 2u, 0u}) {
            world.window.flags = shown & 1;
            world.outer.flags = shown >> 1;
            for (const uint32_t id : {kListChanged, 3u, 0u})
                Log(X(id) + " answer " + B(call.Send(3, &world.window, Message(id))));
        }
        LogList(call);
        for (const uint32_t command : {kDescribe, kClicked, 0u}) {
            for (const uint32_t id : {world.otherSim.guid, 0x999u})
                Log("command " + X(command) + " " + B(call.Send(13, &world.window, Message(3, command, id))));
            LogList(call);
        }
        for (uint32_t button = 0xba16770; button <= 0xba16780; ++button) {
            call.Rva<void>(0x660349, world.otherSim.guid);
            Log("button " + X(button) + " " + B(call.Send(39, &world.window, Message(3, kClicked, button))));
            LogList(call);
        }
        Log("button " + B(call.Send(39, &world.window, Message(3, kClicked, 0x1004))));
    });
}

DIFF_TEST(TSWinProcPanelRelationships_FamilyTree, 0x660178)
{
    PanelStands stands;
    GridStands grids;
    const std::pair<const char *, ListTweak> variants[] = {
        {"as it is", kWholePanel},
        {"nobody", [](ListWorld &w) { w.selected = nullptr; }},
        {"no bridge", [](ListWorld &w) { w.RemoveBridge(); }},
        {"no tree", [](ListWorld &w) { w.noClass.insert(kFamilyTree); }},
        {"no script", [](ListWorld &w) { w.scriptsLoad = false; }},
        {"no window",
         [](ListWorld &w) {
             w.scripts.clear();
             w.makePanel = nullptr;
         }},
        {"no view", [](ListWorld &w) { w.treeWindow.children.clear(); }},
        {"another window", [](ListWorld &w) { w.treeWindow.faces.erase(kIidWinGen); }},
        {"no toolbar", [](ListWorld &w) { w.RemoveToolbar(); }},
        {"no window manager", [](ListWorld &w) { w.cells.Set(0x10f51ac, nullptr), w.winMgrService = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        ComparePanel(ctx, what, "done", tweak, [](ListCalls &call, ListWorld &world) {
            call.Rva<void>(0x660178); // without a window
            call.Attach(&world.window);
            call.Rva<void>(0x660178);
            Log("done");
        });
    }
}

DIFF_TEST(TSWinProcPanelRelationships_Faces, 0x65fc62)
{
    PanelStands stands;
    GridStands grids;
    ComparePanel(ctx, "looks", "SetFlag", kWholePanel, [](ListCalls &call, ListWorld &world) {
        call.Face<void>(0x160, 10, 1u);
        call.Attach(&world.window);
        for (const uint32_t look : {1u, 1u, 0u, 1u}) call.Face<void>(0x160, 10, look);
        for (const uint32_t look : {0u, 1u, 0u}) call.Face<void>(0x164, 3, look);
        // What the panel does not have.
        call.Face<void>(0x160, 3);
        call.Face<void>(0x160, 7, 1u);
        Log("shown " + B(call.Face<uint32_t>(0x160, 8)));
        call.Face<void>(0x160, 9, 1u);
        Log("answers " + B(call.Face<uint32_t>(0x160, 11, 1u))); // only al
        call.Face<void>(0x160, 12, 1u);
        call.Face<void>(0x160, 14, static_cast<void *>(&world.listener));
        Log("window " + NameOf(call.Face<uint32_t>(0x160, 15)));
        LogList(call);
    });
}
