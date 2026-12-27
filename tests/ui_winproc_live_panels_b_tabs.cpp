// Differential tests for the two live mode panels with tabs (docs/subsystems/ui-game/live-mode-panels.md):
//   - cTSWinProcPanelSimology  (0x38 bytes, vtables 0xde75a4, +8 0xde760c, +0x14 0xde7650)
//   - cTSWinProcPanelPetology  (0x2c bytes, vtables 0xde7684, +8 0xde76ec, +0x14 0xde7730)
//
// How a scenario runs: tests/ui_winproc_live_panels_finish_fx.h. The pages are real where the panel makes them: the window
// each is given to tells which it is. Where the panel uses them they are fakes. Only calls with an effect are logged.
//
// Slots of the simology panel: 0 0x6707f8, 5 0x6706f9, 6 0x670a2c, 7 0x670c97, 13 0x670c4e; at +8 4 0x670845, 10 0x67084e, 12
// 0x6708d8, 13 0x670877. No slots: 0x670718 Create, 0x670755 GetClassId, 0x67075b ButtonOf, 0x670768 PanelOf, 0x6707f0 PageOf
// (the other's, too). Of the petology panel: 0 0x670e99, 5 0x670da3, 6 0x670f82, 7 0x671193, 13 0x67114a; at +8 4 0x670ee6,
// 10 0x670eef, 12 0x670f18. No slots: 0x670dc2 Create, 0x670dff GetClassId, 0x670e05 ButtonOf, 0x670e11 PanelOf.
//
// Narrowings:
//   - 0x670a2c, 0x670c97, 0x670f82 and 0x671193: the main toolbar is there: 0x670c19, 0x670ca1, 0x671115 and 0x67119d use it
//     unchecked, as ours.
#include "ui_winproc_live_panels_b_fx.h"

#include "ui/cTSWinProcPanelChemistry.h"
#include "ui/cTSWinProcPanelHobbyEnthusiasm.h"
#include "ui/cTSWinProcPanelInterests.h"
#include "ui/cTSWinProcPanelLearnedBehaviors.h"
#include "ui/cTSWinProcPanelMemories.h"
#include "ui/cTSWinProcPanelPersonality.h"
#include "ui/cTSWinProcPanelPetology.h"
#include "ui/cTSWinProcPanelSimology.h"
#include "ui/cTSWinProcPanelTraits.h"

#include <cstdint>
#include <set>
#include <string>
#include <type_traits>
#include <utility>

using namespace livepb;
using Simology = cTSWinProcPanelSimology;
using Petology = cTSWinProcPanelPetology;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelSimology+0", Simology::kOriginalVTable, &Simology::OwnVTable},
    {"cTSWinProcPanelSimology+8", Simology::kOriginalFaceVTable, &Simology::OwnFaceVTable},
    {"cTSWinProcPanelSimology+20", Simology::kOriginalPanelVTable, &Simology::OwnPanelVTable},
    {"cTSWinProcPanelPetology+0", Petology::kOriginalVTable, &Petology::OwnVTable},
    {"cTSWinProcPanelPetology+8", Petology::kOriginalFaceVTable, &Petology::OwnFaceVTable},
    {"cTSWinProcPanelPetology+20", Petology::kOriginalPanelVTable, &Petology::OwnPanelVTable},
    // The pages.
    {"cTSWinProcPanelPersonality+0", cTSWinProcPanelPersonality::kOriginalVTable, &cTSWinProcPanelPersonality::OwnVTable},
    {"cTSWinProcPanelInterests+0", cTSWinProcPanelInterests::kOriginalVTable, &cTSWinProcPanelInterests::OwnVTable},
    {"cTSWinProcPanelMemories+0", cTSWinProcPanelMemories::kOriginalVTable, &cTSWinProcPanelMemories::OwnVTable},
    {"cTSWinProcPanelChemistry+0", cTSWinProcPanelChemistry::kOriginalVTable, &cTSWinProcPanelChemistry::OwnVTable},
    {"cTSWinProcPanelHobbyEnthusiasm+0", cTSWinProcPanelHobbyEnthusiasm::kOriginalVTable,
     &cTSWinProcPanelHobbyEnthusiasm::OwnVTable},
    {"cTSWinProcPanelTraits+0", cTSWinProcPanelTraits::kOriginalVTable, &cTSWinProcPanelTraits::OwnVTable},
    {"cTSWinProcPanelLearnedBehaviors+0", cTSWinProcPanelLearnedBehaviors::kOriginalVTable,
     &cTSWinProcPanelLearnedBehaviors::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kSimologyFacts{Simology::kSize,
                                0x670632,
                                0x67069f,
                                {{0, Simology::kOriginalVTable, 25},
                                 {8, Simology::kOriginalFaceVTable, 16},
                                 {0x14, Simology::kOriginalPanelVTable, 3}}};
const ClassFacts kPetologyFacts{Petology::kSize,
                                0x670ce7,
                                0x670d49,
                                {{0, Petology::kOriginalVTable, 25},
                                 {8, Petology::kOriginalFaceVTable, 16},
                                 {0x14, Petology::kOriginalPanelVTable, 3}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Simology>() { return kSimologyFacts; }
template <> const ClassFacts &FactsOf<Petology>() { return kPetologyFacts; }
} // namespace vacdlg

namespace {

constexpr uint32_t kPackOptions = 0x10faf94, kHobbiesOption = 0x2000, kMonsterData = 0x54;

// What tells the two panels apart.
template <class Panel> struct TabsOf;
template <> struct TabsOf<Simology> {
    static constexpr uint32_t kState = 0x8db06169, kPanelOf = 0x670768;
    static constexpr uint32_t kButtons[] = {0x40000000, 0x50000000, 0x60000000, 0x70000000, 0x80000000};
    static constexpr uint32_t kHosts[] = {0x10000000, 0x20000000, 0x30000000, 0xa0000000, 0xb0000000};
};
template <> struct TabsOf<Petology> {
    static constexpr uint32_t kState = 0xb1548ab0, kPanelOf = 0x670e11;
    static constexpr uint32_t kButtons[] = {0xb1, 0xb2, 0xb3, 0xb4};
    static constexpr uint32_t kHosts[] = {0x10000000, 0x20000000, 0x30000000, 0x40000000};
};

// Which page this is, and what its constructor was told.
std::string PageName(uint32_t proc)
{
    const uint32_t table = vtpair::WordAt(reinterpret_cast<const void *>(proc));
    if (vtpair::IsTable(table, cTSWinProcPanelPersonality::kOriginalVTable)) return "personality";
    if (vtpair::IsTable(table, cTSWinProcPanelInterests::kOriginalVTable))
        return "interests of " + std::string(reinterpret_cast<cTSWinProcPanelInterests *>(proc)->mForHumans ? "Sims" : "pets");
    if (vtpair::IsTable(table, cTSWinProcPanelMemories::kOriginalVTable)) return "memories";
    if (vtpair::IsTable(table, cTSWinProcPanelChemistry::kOriginalVTable)) return "chemistry";
    if (vtpair::IsTable(table, cTSWinProcPanelHobbyEnthusiasm::kOriginalVTable))
        return "hobbies of " + std::string(reinterpret_cast<cTSWinProcPanelHobbyEnthusiasm *>(proc)->mForHumans ? "Sims" : "pets");
    if (vtpair::IsTable(table, cTSWinProcPanelTraits::kOriginalVTable)) return "traits";
    if (vtpair::IsTable(table, cTSWinProcPanelLearnedBehaviors::kOriginalVTable)) return "learned behaviors";
    return "another";
}

// A page as the panel uses it: its cITSWinProcUCPSubPanel.
struct Page : Obj {
    explicit Page(const std::string &label) : Obj(label)
    {
        On<7, 1>([this](const uint32_t *a) { return Log(name + ".SetShown(" + B(a[0]) + ")"), 0u; });
        On<10, 1>([this](const uint32_t *a) { return Log(name + ".10(" + N(a[0] & 0xff) + ")"), 0u; });
    }
};

template <class Panel> struct TabsWorld : LivePanelWorld {
    using Tabs = TabsOf<Panel>;
    Obj state{"state"};
    Obj *stateObj = &state;
    bool hasShownPage = false; // the state has the page that was open
    std::set<uint32_t> missing;

    explicit TabsWorld(difftest::Context &ctx) : LivePanelWorld(ctx)
    {
        cells.Set(kPackOptions, kHobbiesOption);
        Text_(0x7fa7dc7c, 0xbb41, 0x4e, "no hobbies");
        toolbar.GetObj<14>(stateObj);
        state.On<4, 2>([](const uint32_t *a) { return Log("state " + X(a[0]) + " = " + N(a[1])), 1u; });
        state.On<7, 2>([this](const uint32_t *a) {
            Log("state " + X(a[0]) + "?");
            if (hasShownPage) *reinterpret_cast<uint32_t *>(a[1]) = 3;
            return hasShownPage;
        });
        watched.push_back(&state);
    }
    void AddControls()
    {
        difftest::NotCounted quiet;
        for (const uint32_t id : Tabs::kHosts) {
            if (missing.count(id)) continue;
            Win &host = AddWin(window, "host" + X(id), id);
            host.gen.On<7, 1>([&host](const uint32_t *a) { return Log(host.name + " has the " + PageName(a[0])), 1u; });
        }
        for (const uint32_t id : Tabs::kButtons)
            if (missing.count(id) == 0) AddControl<Button>(window, "tab" + X(id), id).window.flags = 1;
    }
};

template <class Panel> using TabCalls = Calls<Panel, TabsWorld<Panel>>;
template <class Panel> using Variant = std::pair<const char *, std::function<void(TabsWorld<Panel> &)>>;

template <class Panel> void LogPanel(TabCalls<Panel> &call)
{
    std::string line = "window " + NameOf(U(call->GetSecond())) + ", page " + N(call->mShownPage) + ", pages";
    for (const auto &page : call->mPanels) line += page ? " +" : " -";
    if constexpr (std::is_same_v<Panel, Simology>) {
        line += ", available";
        for (const bool available : call->mAvailable) line += available ? " 1" : " 0";
    }
    Log(line);
}

// Puts fakes in the pages' places, the third left empty.
template <class Panel> void UseFakePages(TabCalls<Panel> &call)
{
    for (auto &page : call->mPanels) page = nullptr;
    difftest::NotCounted quiet;
    for (uint32_t tab = 0; tab < Panel::kTabCount; ++tab) {
        Page *const page = tab == 2 ? nullptr : &call.world.template Make<Page>("page" + N(tab));
        if (page) call.world.watched.push_back(page);
        call->mPanels[tab] = reinterpret_cast<cITSWinProcUCPSubPanel *>(page);
    }
}

template <class Panel> const Variant<Panel> kAsItIs{"as it is", [](TabsWorld<Panel> &) {}};

template <class Panel> void CheckLifetime(difftest::Context &ctx, uint32_t iid, uint32_t otherIid)
{
    livefin::CheckConstructed<Panel>(ctx, {});
    livefin::CheckDeleted<Panel>(ctx, 5, nullptr);
    livefin::CheckInterfaces<Panel, TabsWorld<Panel>>(
        ctx, {iid, livefin::kSubPanelIid, 1u, livefin::kWinProcIid, livefin::kMessageTarget2Iid, 0u, otherIid});
    Play<Panel, TabsWorld<Panel>>(ctx, "the destructor lets go", "page1 released", kAsItIs<Panel>.second,
                                  [](TabCalls<Panel> &call) {
        UseFakePages(call);
        gLogReleases = true;
    });
}

template <class Panel>
void CheckTabsAttach(difftest::Context &ctx, const std::string &expected)
{
    const Variant<Panel> variants[] = {
        kAsItIs<Panel>,
        {"a page was open", [](TabsWorld<Panel> &w) { w.hasShownPage = true; }},
        {"no state", [](TabsWorld<Panel> &w) { w.stateObj = nullptr; }},
        {"a host is missing", [](TabsWorld<Panel> &w) { w.missing = {0x30000000}; }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Panel, TabsWorld<Panel>>(ctx, what, expected, tweak, [](TabCalls<Panel> &call) {
            Log("attached " + B(call.Attach(nullptr)));
            LogPanel(call);
            call.world.AddControls();
            Log("attached " + B(call.Attach(&call.world.window)));
            LogPanel(call);
            Log("detached " + B(call.Detach(&call.world.window)));
            LogPanel(call);
        });
    }
}

template <class Panel> const Variant<Panel> kTabVariants[] = {
    kAsItIs<Panel>,
    {"no hobbies", [](TabsWorld<Panel> &w) { w.cells.Set(kPackOptions, 0x1fffu); }},
    {"no hobbies, no button",
     [](TabsWorld<Panel> &w) {
         w.cells.Set(kPackOptions, 0x1fffu);
         w.missing = {0x80000000, 0xb4};
     }},
    {"a button is missing", [](TabsWorld<Panel> &w) { w.missing = {TabsOf<Panel>::kButtons[1]}; }},
};

template <class Panel> void CheckTabs(difftest::Context &ctx)
{
    using Tabs = TabsOf<Panel>;
    const std::string second = "tab" + X(Tabs::kButtons[1]);
    for (const auto &variant : kTabVariants<Panel>) {
        const bool isPlain = &variant == kTabVariants<Panel>;
        Play<Panel, TabsWorld<Panel>>(ctx, variant.first, isPlain ? second + ".SetOn" : "again", variant.second,
                                      [](TabCalls<Panel> &call) {
            const auto open = [&call](uint32_t page) {
                Log("open " + N(static_cast<int32_t>(page)));
                call.template Face<void>(8, 12, page);
                LogPanel(call);
            };
            open(2); // without a window
            call.world.AddControls();
            call.Attach(&call.world.window);
            UseFakePages(call);
            for (const uint32_t page : {0u, 1u, 2u, 3u, 4u, 5u, 6u, ~0u}) open(page);
            open(2);
            Log("again");
            call.template Face<void>(8, 4);
            for (const uint32_t look : {1u, 0u}) call.template Face<void>(8, 10, look);
            for (uint32_t tab = 0; tab < 7; ++tab) {
                const auto *const page =
                    call.subject.route == Route::kOriginal
                        ? call.ctx.Original<void *(__thiscall *)(void *, uint32_t)>(Tabs::kPanelOf)(call.subject.get(), tab)
                        : call->PanelOf(tab);
                Log("panel of " + N(tab) + " " + NameOf(U(page)));
            }
        });
    }
    Play<Panel, TabsWorld<Panel>>(ctx, "commands", second + ".SetOn", kAsItIs<Panel>.second, [](TabCalls<Panel> &call) {
        call.world.AddControls();
        call.Attach(&call.world.window);
        UseFakePages(call);
        for (const uint32_t command : {kClicked, kClicked + 1}) {
            for (const uint32_t control : Tabs::kButtons) {
                for (const uint32_t offset : {0u, 0xfu}) {
                    Log("command " + X(command) + " " + X(control + offset));
                    Log("answer " + B(call.Send(13, &call.world.window, WindowMessage::kCommand, command, control + offset)));
                    LogPanel(call);
                }
            }
        }
        Log("before the first " + B(call.Send(13, &call.world.window, WindowMessage::kCommand, kClicked, Tabs::kButtons[0] - 1)));
        for (const uint32_t control : {0x30000000u, 0x90000000u, 0u})
            Log("answer " + X(control) + " " + B(call.Send(13, &call.world.window, WindowMessage::kCommand, kClicked, control)));
    });
}

template <class Panel> void CheckTabsSubPanel(difftest::Context &ctx)
{
    Play<Panel, TabsWorld<Panel>>(ctx, "sub-panel", "shown true", kAsItIs<Panel>.second, [](TabCalls<Panel> &call) {
        // The other panel's slot 13 takes a Sim.
        if constexpr (std::is_same_v<Panel, Petology>) CallSubPanel(call, 8, [&call] { LogPanel(call); });
        call.world.AddControls();
        call.Attach(&call.world.window);
        UseFakePages(call);
        Log("window " + NameOf(call.template Face<uint32_t>(8, 15)));
        for (const uint32_t shown : {0u, 1u}) {
            call.template Face<void>(8, 7, shown);
            Log("shown " + B(call.template Face<uint32_t>(8, 8)));
        }
        for (const uint32_t slot : {3u, 4u, 5u}) call.template Face<void>(8, slot);
    });
}

void CheckClassId(difftest::Context &ctx, uint32_t rva, uint32_t(__cdecl *ours)(), uint32_t expected)
{
    ++ctx.cases;
    const uint32_t original = ctx.Original<uint32_t(__cdecl *)()>(rva)();
    if (original != expected || ours() != expected) ctx.Fail("0x%x: %x, ours %x", rva, original, ours());
}

} // namespace

// ---- simology --------------------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelSimology_Lifetime, 0x670632) // and 0x67069f, 0x6706f9, 0x670718, 0x670755, 0x6707f8
{
    panelfx::PanelStands stands;
    CheckLifetime<Simology>(ctx, cITSWinProcPanelSimology::kIid, cITSWinProcPanelPetology::kIid);
    livefin::CheckFactory<Simology>(ctx, 0x670718, 0x14, cITSWinProcPanelSimology::kIid);
    CheckClassId(ctx, 0x670755, &Simology::GetClassId, Simology::kClassId);
}

DIFF_TEST(TSPanelSimology_Attach, 0x670a2c) // and 0x670c97
{
    panelfx::PanelStands stands;
    CheckTabsAttach<Simology>(ctx, "host0xb0000000 has the hobbies of Sims");
}

DIFF_TEST(TSPanelSimology_Tabs, 0x6708d8) // and 0x670c4e, 0x670845, 0x67084e, 0x67075b, 0x670768, 0x6707f0
{
    panelfx::PanelStands stands;
    CheckTabs<Simology>(ctx);
}

DIFF_TEST(TSPanelSimology_Person, 0x670877)
{
    panelfx::PanelStands stands;
    struct Case {
        const char *what;
        bool toddler, child, isBigfoot;
        uint32_t page;
    };
    const Case cases[] = {{"adult", false, false, false, 4}, {"toddler", true, false, false, 4}, {"child", false, true, false, 4},
                          {"bigfoot", false, false, true, 4}, {"child, another page", false, true, false, 2}};
    for (const Case &c : cases) {
        Play<Simology, TabsWorld<Simology>>(ctx, c.what, "nobody", kAsItIs<Simology>.second, [&c](TabCalls<Simology> &call) {
            call.world.sim.toddler = c.toddler;
            call.world.sim.child = c.child;
            call.world.sim.data[kMonsterData] = c.isBigfoot ? 0x200 : 0xfdff;
            call.world.AddControls();
            call.Attach(&call.world.window);
            UseFakePages(call);
            call.Face<void>(8, 12, c.page);
            for (panelfx::Sim *person : {&call.world.sim, &call.world.sim, &call.world.otherSim, &call.world.sim,
                                         static_cast<panelfx::Sim *>(nullptr)}) {
                Log(person ? person->name : "nobody");
                call.Face<void>(8, 13, static_cast<void *>(person));
                LogPanel(call);
            }
        });
    }
}

DIFF_TEST(TSPanelSimology_SubPanel, 0x670845) // and the folded slots at +8
{
    panelfx::PanelStands stands;
    Play<Simology, TabsWorld<Simology>>(ctx, "a Sim without a window", "window", kAsItIs<Simology>.second,
                                        [](TabCalls<Simology> &call) {
        call.Face<void>(8, 13, static_cast<void *>(&call.world.sim)); // without a window
        LogPanel(call);
    });
    CheckTabsSubPanel<Simology>(ctx);
}

// ---- petology --------------------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelPetology_Lifetime, 0x670ce7) // and 0x670d49, 0x670da3, 0x670dc2, 0x670dff, 0x670e99
{
    panelfx::PanelStands stands;
    CheckLifetime<Petology>(ctx, cITSWinProcPanelPetology::kIid, cITSWinProcPanelSimology::kIid);
    livefin::CheckFactory<Petology>(ctx, 0x670dc2, 0x14, cITSWinProcPanelPetology::kIid);
    CheckClassId(ctx, 0x670dff, &Petology::GetClassId, Petology::kClassId);
}

DIFF_TEST(TSPanelPetology_Attach, 0x670f82) // and 0x671193
{
    panelfx::PanelStands stands;
    CheckTabsAttach<Petology>(ctx, "host0x20000000 has the interests of pets");
}

DIFF_TEST(TSPanelPetology_Tabs, 0x670f18) // and 0x67114a, 0x670ee6, 0x670eef, 0x670e05, 0x670e11, 0x6707f0
{
    panelfx::PanelStands stands;
    CheckTabs<Petology>(ctx);
}

DIFF_TEST(TSPanelPetology_SubPanel, 0x670ee6) // and the folded slots at +8
{
    panelfx::PanelStands stands;
    CheckTabsSubPanel<Petology>(ctx);
}
