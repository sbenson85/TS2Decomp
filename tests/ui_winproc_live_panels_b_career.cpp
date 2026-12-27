// Differential tests for the live mode's job panel of a pet (docs/subsystems/ui-game/live-mode-panels.md) and what it brought
// to the list of learned behaviours:
//   - cTSWinProcPanelPetCareer (0xa4 bytes, vtables 0xde5fb4, +8 0xde601c, +0x14 0xde6060, +0x18 0xde6070)
//   - cTSUILearnedBehaviorsListCtrl::SetPerson (the rest: tests/ui_winproc_pet_widgets.cpp)
//
// How a scenario runs: tests/ui_winproc_live_panels_finish_fx.h. The world is the Sims' job panel's
// (tests/ui_winproc_panel_job_fx.h) with a pet and this panel's window. Stood in on both sides, as they have tests of their
// own: what the grid (0x77fc98) and the list box (0x7d5e5c, 0x7d600c, 0x744e87) do, ElideText, the money's and numbers' text.
//
// Slots: 0 0x65b2c1, 3 0x65ae6f, 5 0x65ad8e, 6 0x65c28a, 7 0x65c462; at +8 4 0x65b325; at +0x18 3 0x65adb0. No slots:
// 0x65aea7 Create, 0x65aee7 GetClassId, 0x65b0a4 (what 0x65b325 jumps to), 0x65b103 ShowPet, 0x65b6e9 ShowJob, 0x65b8b9
// ShowJobPicture, 0x65bad6 ShowJobTitle, 0x65b454 ShowHours, 0x65b86b ShowSalary, 0x65c0bc ShowTimeOff, 0x65bdd7
// ShowPerformance, 0x65b414 ShowWorkDays, 0x65b32d ShowPromotion, 0x65aeed GetPromotionTexts, 0x65beb0 ShowPension, 0x65bf61
// ShowFormerJob, 0x65bf12 ShowPensionAmount.
//
// Narrowings:
//   - 0x65ac46: the heads of the two sets of message ids (+0x20 and +0x28) are nodes of their own on each side; the ids in
//     them are compared instead. The week's mStartsOnSunday (+0x5c) is unset until 0x65c28a attaches the week (0x77f3e4).
//   - 0x65ad00: the list shows nobody when the panel goes: 0x7d5de4 lets go of the pet before the list box, ours after it.
//   - 0x65b325: without a window only when nobody is selected: 0x65b1c5 uses it unchecked, as ours.
#include "ui_winproc_live_panels_b_fx.h"
#include "ui_winproc_panel_job_fx.h"

#include "simantics/ServiceRefVector.h"
#include "ts/cTSLearnedBehavior.h"
#include "ui/cTSWinProcPanelPetCareer.h"

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace livefx;
using jobfx::B;
using jobfx::JobWorld;
using jobfx::S;
using livepb::CallSubPanel;
using livepb::kBools;
using livepb::Play;
using Panel = cTSWinProcPanelPetCareer;
using Grid = cTSWinProcLearnedBehaviorsGrid;

namespace {

using ListOfLearned = cTSWinLearnedBehaviorsListBox;
const void *ListTable()
{
    const ListOfLearned list(nullptr);
    return reinterpret_cast<const void *>(vtpair::WordAt(&list));
}
const void *ListSimTable()
{
    ListOfLearned list(nullptr);
    return reinterpret_cast<const void *>(vtpair::WordAt(static_cast<cTSUISimCtrl *>(&list)));
}

const vtpair::Entry kVtPairs[] = {
    {"cTSWinLearnedBehaviorsListBox+0", ListOfLearned::kVTable, &ListTable},
    {"cTSWinLearnedBehaviorsListBox+8", ListOfLearned::kSimCtrlVTable, &ListSimTable},
    {"cTSWinProcPanelPetCareer+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelPetCareer+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelPetCareer+20", Panel::kOriginalPanelVTable, &Panel::OwnPanelVTable},
    {"cTSWinProcPanelPetCareer+24", Panel::kOriginalTargetVTable, &Panel::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanelFacts{Panel::kSize,
                             0x65ac46,
                             0x65ad00,
                             {{0, Panel::kOriginalVTable, 25},
                              {8, Panel::kOriginalFaceVTable, 16},
                              {0x14, Panel::kOriginalPanelVTable, 3},
                              {0x18, Panel::kOriginalTargetVTable, 4}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanelFacts; }
} // namespace vacdlg

namespace {

constexpr uint32_t kCareerChanged = 0x3abe58e6;
constexpr uint32_t kPensionData = 0x7b, kBreedData = 0x9b, kVacationData = 0xc3;
constexpr uint32_t kSpeciesGroup = 0x7f549c7f;
constexpr uint32_t kFamiliarBreed = 0x42, kApartmentLife = 1u << 16;
constexpr uint32_t kLargeDog = 5, kElderLargeDog = 6, kSmallDog = 7, kElderSmallDog = 8, kCat = 9, kElderCat = 10,
                   kPuppy = 11, kKitten = 12;

// Something a pet can learn (cITSLearnedBehavior).
struct Behavior : Obj {
    std::string title;
    bool hasName = true;
    explicit Behavior(const std::string &itsTitle) : Obj("behavior " + itsTitle), title(itsTitle)
    {
        On<7, 2>([this](const uint32_t *a) {
            if ((a[1] & 0xff) != 0) std::abort(); // never from the table
            jobfx::HandText(a[0], title);
            return jobfx::Al(hasName);
        });
    }
};

struct CareerWorld : JobWorld {
    uint32_t age = kLargeDog, body = 2;
    std::vector<Obj *> required;
    Obj petInfo{"petInfo"};
    ListBox *list = nullptr;
    size_t learned = 0; // rows the list box gets
    std::set<uint32_t> missing;

    explicit CareerWorld(difftest::Context &ctx) : JobWorld(ctx)
    {
        for (Win *w : {static_cast<Win *>(&window), static_cast<Win *>(&outer)}) {
            livepb::Dress(*w);
            w->width = 300;
        }
        cells.Set(0x10faf94, 0x1000u);
        for (jobfx::Sim *pet : {&sim, &otherSim}) {
            pet->Get<19>(age);
            pet->Get<21>(body);
            pet->On<46, 0>([](const uint32_t *) { return jobfx::Al(true); });
            pet->On<163, 1>([this](const uint32_t *a) {
                for (Obj *item : required) reinterpret_cast<ServiceRefVector *>(a[0])->PushBack(item);
                return 0u;
            });
            pet->object.On<61, 0>([this](const uint32_t *) { return U(&petInfo); });
        }
        sim.title = "%s guard";
        sim.salary = 0x5a5a0000 + 180;
        petInfo.On<49, 1>([](const uint32_t *a) { return jobfx::HandText(a[0], "Rex"); });
        watched.push_back(&petInfo);
        const struct {
            uint32_t group;
            uint16_t table, entry;
            const char *text;
        } texts[] = {{kTextGroupOfUI, 0xe6, 0xa, "%s: %s (%s)"},   {kTextGroupOfUI, 0xe6, 0x10, "has to learn %s"},
                     {kTextGroupOfUI, 0xe8, 0x1b, "pet at work"}, {kTextGroupOfUI, 0xe8, 0x27, "nothing to learn"},
                     {kSpeciesGroup, 0x97, 3, "cat"},             {kSpeciesGroup, 0x97, 4, "dog"}};
        for (const auto &text : texts) Text_(text.group, text.table, text.entry, text.text);
    }
    static constexpr uint32_t kTextGroupOfUI = jobfx::kTextGroup;

    // A behaviour the next promotion takes.
    Behavior &Require(const std::string &title)
    {
        Behavior &behavior = Make<Behavior>(title);
        required.push_back(&behavior);
        return behavior;
    }
    bool Has(uint32_t id) const { return missing.count(id) == 0; }
    // The panel's window.
    void AddControls()
    {
        difftest::NotCounted quiet;
        window.children.clear();
        AddWin(window, "tooYoung", 0xa1);
        if (Has(Panel::kJobPage)) AddJobPage(window, "job", Panel::kJobPage);
        Win &noJob = AddWin(window, "noJob", Panel::kNoJob);
        AddWin(noJob, "adult", Panel::kAdultWithoutJob);
        AddWin(noJob, "elder", Panel::kElderWithoutJob);
        AddWin(noJob, "familiar", Panel::kFamiliarWithoutJob);
        if (Has(Panel::kPensionPage)) AddPensionPage(window, "pension", Panel::kPensionPage);
        AddWin(window, "notTooYoung", Panel::kNotTooYoung);
        if (Has(Panel::kPerformanceBar)) {
            Win &bar = AddWin(window, "performance", Panel::kPerformanceBar);
            if (Has(0x0c1fc419)) AddControl<jobfx::PanelButton>(bar, "performanceButton", 0x0c1fc419);
        }
        if (Has(Panel::kBehaviorGrid)) {
            Win &host = AddWin(AddWin(window, "inner", 0x70), "gridHost", Panel::kBehaviorGrid);
            host.gen.On<7, 1>([&host](const uint32_t *a) { return Log(host.name + ".SetWinProc " + B(a[0] != 0)), 1u; });
        }
        if (Has(Panel::kPromotionText)) AddWin(window, "promotion", Panel::kPromotionText);
        if (Has(Panel::kBehaviorList + 1)) {
            static cRZString format("%s has learned nothing");
            Win &nothing = AddWin(window, "nothing", Panel::kBehaviorList + 1);
            nothing.On<89, 0>([](const uint32_t *) { return U(static_cast<cIGZString *>(&format)); });
        }
        if (Has(Panel::kBehaviorList + 2)) {
            list = &AddControl<ListBox>(window, "list", Panel::kBehaviorList + 2);
            jobfx::Equip(list->window);
        }
        if (Has(Panel::kWorkDays) || !Has(Panel::kJobPage)) return;
        Remove({Panel::kJobPage}, Panel::kWorkDays);
    }
    void SetOptions(uint32_t bits) { cells.Set(0x10faf94, bits | 0x1000u); }
};

using Calls = livefin::Calls<Panel, CareerWorld>;
using Tweak = std::function<void(CareerWorld &)>;
const Tweak kAsItIs = [](CareerWorld &) {};
struct Variant {
    const char *what;
    Tweak tweak;
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

void __fastcall StandGridRefresh(cTSUISimCtrl *face) { Log("grid.Refresh for " + NameOf(U(face->mSim.mObject))); }

void __fastcall StandListRefresh(cTSUISimCtrl *face)
{
    const auto *const self = static_cast<ListOfLearned *>(face);
    Log("list.Refresh for " + NameOf(U(face->mSim.mObject)) + " in " + NameOf(U(self->mListBox)));
    difftest::NotCounted quiet;
    auto *const world = static_cast<CareerWorld *>(JobWorld::sWorld);
    if (self->mListBox) world->list->rows.resize(world->learned);
}
bool __fastcall StandListInit(ListOfLearned *self, void *, cTSUIPropertyTable *)
{
    return Log("list.Init of " + NameOf(U(self->mListBox))), true;
}
bool __fastcall StandProperties(cTSUIPropertyTable *, void *, cIGZWin *window, uint32_t id)
{
    return Log("LoadProperties(" + NameOf(U(window)) + "," + X(id) + ")"), true;
}

struct CareerStands {
    jobfx::JobStands job;
    jobfx::BaseStand<decltype(StandGridRefresh)> gridRefresh{0x77fc98, Grid::OwnSimCtrlVTable(), 3, StandGridRefresh};
    jobfx::BaseStand<decltype(StandListRefresh)> listRefresh{
        0x7d5e5c, ListSimTable(), 3, StandListRefresh};
    jobfx::BaseStand<decltype(StandListInit)> listInit{0x7d600c, ListTable(), 0, StandListInit};
    shape::StandIn properties{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandProperties};
};

// ---- scenarios -------------------------------------------------------------------------------------------------------

void LogPanel(Calls &call)
{
    std::string line = "window " + NameOf(U(call->GetSecond())) + ", person " + NameOf(U(call->mPerson.Get())) +
                       ", performance " + NameOf(U(call->mPerformanceBar.Get())) + ", list for " +
                       NameOf(U(call->mBehaviorList.mList.mSim.mObject));
    if (call->mBehaviorGrid) line += ", grid for " + NameOf(U(call->mBehaviorGrid->mSim.mObject));
    Log(line);
}
// The panel, attached and with the pet, of which nothing has been shown.
void Start(Calls &call)
{
    call.world.AddControls();
    call.Attach(&call.world.window);
    call->mPerson = call.world.sim.As<cITSPerson>();
    JobWorld::ShowAll(call.world.window);
    jobfx::ForgetLog();
}
cIGZWin *PageOf(Calls &call, uint32_t id)
{
    Obj *const page = call.world.window.Find(id, false);
    return page ? reinterpret_cast<cIGZWin *>(page->win) : nullptr;
}

using PageMember = void (Panel::*)(cIGZWin *);
// Shows a part of the page `page` for every variant: on the page, on none, and without a pet.
void CheckPart(difftest::Context &ctx, uint32_t rva, PageMember member, uint32_t page, const std::string &expected,
               std::initializer_list<Variant> variants)
{
    bool isPlain = true;
    for (const Variant &variant : variants) {
        Play<Panel, CareerWorld>(ctx, variant.what, isPlain ? expected : "no page", variant.tweak, [=](Calls &call) {
            Start(call);
            call.Do<void>(rva, member, PageOf(call, page));
            Log("no page");
            call.Do<void>(rva, member, static_cast<cIGZWin *>(nullptr));
            Log("nobody");
            call->mPerson = nullptr;
            call.Do<void>(rva, member, PageOf(call, page));
        });
        isPlain = false;
    }
}

} // namespace

// ---- the panel -------------------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelPetCareer_Lifetime, 0x65ac46) // and 0x65ad00, 0x65ad8e, 0x65b2c1, 0x65aea7, 0x65aee7
{
    CareerStands stands;
    livefin::CheckConstructed<Panel>(ctx, {0x20, 0x28, 0x5c});
    livefin::CheckDeleted<Panel>(ctx, 5, [](Panel &panel) { panel.mMessageIds.insert(5); });
    livefin::CheckInterfaces<Panel, CareerWorld>(ctx, {cITSWinProcPanelPetCareer::kIid, livefin::kMessageTarget2Iid,
                                                       livefin::kSubPanelIid, 1u, livefin::kWinProcIid, 0u, 0x0da73b7fu});
    livefin::CheckFactory<Panel>(ctx, 0x65aea7, 0x14, cITSWinProcPanelPetCareer::kIid);
    ++ctx.cases;
    const uint32_t classId = ctx.Original<uint32_t(__cdecl *)()>(0x65aee7)();
    if (classId != Panel::GetClassId()) ctx.Fail("class id %x, ours %x", classId, Panel::GetClassId());
    Play<Panel, CareerWorld>(ctx, "message ids", "window id 0x3abe58e6", kAsItIs, [](Calls &call) {
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
        for (const uint32_t id : call->mMessageIds) Log("id " + X(id));
        LogPanel(call);
    });
    Play<Panel, CareerWorld>(ctx, "the destructor lets go", "bar0 released", kAsItIs, [](Calls &call) {
        call.world.AddControls();
        call.Attach(&call.world.window);
        call.Face<void>(8, 4);
        call->mBehaviorList.SetPerson(nullptr, false);
        gLogReleases = true;
    });
}

DIFF_TEST(TSPanelPetCareer_Attach, 0x65c28a) // and 0x65c462
{
    CareerStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"no bar", [](CareerWorld &w) { w.missing = {Panel::kPerformanceBar}; }},
        {"no class for the bar", [](CareerWorld &w) { w.noClass = {0x4bdf049e}; }},
        {"no days", [](CareerWorld &w) { w.missing = {Panel::kWorkDays}; }},
        {"no grid", [](CareerWorld &w) { w.missing = {Panel::kBehaviorGrid}; }},
        {"no list", [](CareerWorld &w) { w.missing = {Panel::kBehaviorList + 2}; }},
        {"no text for nothing", [](CareerWorld &w) { w.missing = {Panel::kBehaviorList + 1}; }},
        {"something learned", [](CareerWorld &w) { w.learned = 2; }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Panel, CareerWorld>(ctx, what, "remove2 0x82", tweak, [](Calls &call) {
            Log("attached " + B(call.Attach(nullptr)));
            LogPanel(call);
            call.world.AddControls();
            Log("attached " + B(call.Attach(&call.world.window)));
            LogPanel(call);
            call.Face<void>(8, 4);
            LogPanel(call);
            gLogReleases = true;
            Log("detached " + B(call.Detach(&call.world.window)));
            gLogReleases = false;
            LogPanel(call);
        });
    }
}

DIFF_TEST(TSPanelPetCareer_Messages, 0x65ae6f) // and 0x65adb0
{
    CareerStands stands;
    for (const bool shown : kBools) {
        for (const bool outerShown : kBools) {
            Play<Panel, CareerWorld>(ctx, "messages", shown && outerShown ? "job.salary.SetCaption($180)" : "answer", kAsItIs,
                                     [=](Calls &call) {
                Start(call);
                call.world.window.flags = shown, call.world.outer.flags = outerShown;
                for (const uint32_t id : {3u, kCareerChanged + 1, kCareerChanged})
                    Log("answer " + X(id) + " " + B(call.Send(3, &call.world.window, id)));
            });
        }
    }
    const struct {
        const char *what;
        uint32_t type, data1, objectId;
        bool shown, person;
    } cases[] = {{"the pet", 0x82, 40, 40, true, true},
                 {"another", 0x82, 41, 40, true, true},
                 {"negative", 0x82, 0xffffffd8, 0xffd8, true, true},
                 {"not extended", 0x82, 0xffd8, 0xffd8, true, true},
                 {"another message", 0x83, 40, 40, true, true},
                 {"hidden", 0x82, 40, 40, false, true},
                 {"nobody", 0x82, 40, 40, true, false}};
    for (const auto &c : cases) {
        Play<Panel, CareerWorld>(ctx, c.what, "answer", kAsItIs, [&c](Calls &call) {
            Start(call);
            call.world.sim.objectId = c.objectId;
            if (!c.person) call->mPerson = nullptr;
            call.world.window.flags = c.shown;
            jobfx::GameMessage message(c.type, c.data1);
            Obj other("other");
            Log("answer " + B(call.Face<uint32_t>(0x18, 3, static_cast<void *>(nullptr))) +
                B(call.Face<uint32_t>(0x18, 3, static_cast<void *>(&other))));
            LogPanel(call);
            Log("answer " + B(call.Face<uint32_t>(0x18, 3, static_cast<void *>(&message))) + " " + N(message.refs));
            LogPanel(call);
        });
    }
}

DIFF_TEST(TSPanelPetCareer_SubPanel, 0x65b325) // and 0x65b0a4, the folded slots at +8
{
    CareerStands stands;
    Play<Panel, CareerWorld>(ctx, "sub-panel", "shown true", kAsItIs, [](Calls &call) {
        for (const bool attached : {false, true}) {
            Log(attached ? "with a window" : "without one");
            call.world.selected = attached ? &call.world.sim : nullptr;
            if (attached) {
                call.world.AddControls();
                for (const uint32_t id : {0xa2u, 0xb1u, 0xb2u}) {
                    difftest::NotCounted quiet;
                    call.world.AddWin(call.world.window, "look" + X(id), id);
                }
                call.Attach(&call.world.window);
            }
            CallSubPanel(call, 8, [&call] { LogPanel(call); });
        }
    });
    Play<Panel, CareerWorld>(ctx, "pets", "list for otherSim, grid for otherSim", kAsItIs, [](Calls &call) {
        call.world.AddControls();
        call.Attach(&call.world.window);
        for (Obj *pet : {static_cast<Obj *>(&call.world.sim), static_cast<Obj *>(&call.world.otherSim), static_cast<Obj *>(nullptr),
                         static_cast<Obj *>(&call.world.sim)}) {
            call.world.selected = pet;
            call.Face<void>(8, 4);
            LogPanel(call);
        }
        call.world.RemoveBridge();
        call.Face<void>(8, 4);
        LogPanel(call);
        call.world.RemoveGlobals();
        call.Face<void>(8, 4);
        LogPanel(call);
    });
}

DIFF_TEST(TSPanelPetCareer_ShowPet, 0x65b103)
{
    CareerStands stands;
    for (uint32_t age = 0; age <= 14; ++age) {
        for (const int16_t pension : {0, 5, -3}) {
            for (const bool hasJob : kBools) {
                const std::string what = "age " + S(age) + ", pension " + N(pension) + (hasJob ? ", works" : "");
                Play<Panel, CareerWorld>(
                    ctx, what, "SetFlag", [=](CareerWorld &w) {
                        w.age = age;
                        w.sim.data[kPensionData] = static_cast<uint16_t>(pension);
                        if (!hasJob) w.sim.careerObj = nullptr;
                        w.sim.formerObj = &w.sim.formerJob;
                    },
                    [](Calls &call) {
                        Start(call);
                        call.Face<void>(8, 4);
                        jobfx::JobWorld::ShowAll(call.world.window);
                        Log("again");
                        call.Send(3, &call.world.window, kCareerChanged);
                        for (const bool isNewlySelected : kBools) {
                            jobfx::JobWorld::ShowAll(call.world.window);
                            Log("by itself");
                            call.Do<void>(0x65b103, &Panel::ShowPet, isNewlySelected);
                        }
                    });
            }
        }
    }
    for (const uint32_t page : {Panel::kJobPage, Panel::kPensionPage}) {
        Play<Panel, CareerWorld>(
            ctx, "a page is missing", "SetFlag", [=](CareerWorld &w) {
                w.missing = {page};
                w.age = page == Panel::kJobPage ? kCat : kElderCat;
                w.sim.data[kPensionData] = 7;
            },
            [](Calls &call) {
                Start(call);
                call.Face<void>(8, 4);
            });
    }
}

// ---- the job ---------------------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelPetCareer_ShowJob, 0x65b6e9)
{
    CareerStands stands;
    CheckPart(ctx, 0x65b6e9, &Panel::ShowJob, Panel::kJobPage, "job.timeOff.win.SetCaption",
              {{"with a job", kAsItIs}, {"no bar", [](CareerWorld &w) { w.missing = {Panel::kPerformanceBar}; }}});
    const struct {
        const char *what;
        uint32_t body, breed, options;
    } kinds[] = {{"a dog", 2, 0, kApartmentLife},
                 {"a small dog", 4, kFamiliarBreed, kApartmentLife},
                 {"a cat", 8, 0x41, kApartmentLife},
                 {"a familiar", 8, kFamiliarBreed, kApartmentLife},
                 {"a familiar without the pack", 8, kFamiliarBreed, 0}};
    for (const auto &kind : kinds) {
        for (uint32_t age = kLargeDog; age <= kKitten; ++age) {
            Play<Panel, CareerWorld>(
                ctx, std::string("no job: ") + kind.what + " of age " + S(age), "job.SetFlag(0x1,0)", [&](CareerWorld &w) {
                    w.sim.careerObj = nullptr;
                    w.age = age;
                    w.body = kind.body;
                    w.sim.data[kBreedData] = static_cast<uint16_t>(kind.breed);
                    w.SetOptions(kind.options);
                },
                [](Calls &call) {
                    Start(call);
                    call.Do<void>(0x65b6e9, &Panel::ShowJob, PageOf(call, Panel::kJobPage));
                });
        }
    }
}

DIFF_TEST(TSPanelPetCareer_Picture, 0x65b8b9)
{
    CareerStands stands;
    const auto without = [](uint32_t id) {
        return [id](CareerWorld &w) { w.missing = {id}; };
    };
    const auto shown = [&](const char *what, const std::string &expected, const Tweak &tweak, uint32_t removed) {
        Play<Panel, CareerWorld>(ctx, what, expected, tweak, [=](Calls &call) {
            Start(call);
            {
                difftest::NotCounted quiet;
                if (removed != 0) call.world.Remove({Panel::kJobPage}, removed);
            }
            call.Do<void>(0x65b8b9, &Panel::ShowJobPicture, PageOf(call, Panel::kJobPage));
            Log("done");
        });
    };
    shown("as it is", "job.pictureButton.SetTooltip", kAsItIs, 0);
    shown("no picture", "job.picture.win.Hide", [](CareerWorld &w) { w.wholePictureObj = nullptr; }, 0);
    shown("no services", "job.picture.win.Hide", [](CareerWorld &w) { w.RemoveUIServices(); }, 0);
    shown("no thumbnails", "job.picture.win.Hide", [](CareerWorld &w) { w.thumbnailsObj = nullptr; }, 0);
    shown("no career", "done", [](CareerWorld &w) { w.sim.careerObj = nullptr; }, 0);
    shown("no bitmap", "done", kAsItIs, 0x4c2d86df);
    shown("no button", "job.picture.SetImage", kAsItIs, 0xccc728cd);
    CheckPart(ctx, 0x65b8b9, &Panel::ShowJobPicture, Panel::kJobPage, "job.pictureButton.SetTooltip",
              {{"with a page", kAsItIs}, {"no page there", without(Panel::kJobPage)}});
}

DIFF_TEST(TSPanelPetCareer_Title, 0x65bad6) // and 0x65aeed
{
    CareerStands stands;
    CheckPart(ctx, 0x65bad6, &Panel::ShowJobTitle, Panel::kJobPage, "dog guard",
              {{"a large dog", kAsItIs},
               {"a small dog", [](CareerWorld &w) { w.body = 4; }},
               {"a cat", [](CareerWorld &w) { w.body = 8; }},
               {"both", [](CareerWorld &w) { w.body = 0xc; }},
               {"neither", [](CareerWorld &w) { w.body = 1; }},
               {"a title without the species", [](CareerWorld &w) { w.sim.title = "Boss"; }},
               {"a promotion", [](CareerWorld &w) { w.Require("sit"), w.Require("roll over"); }},
               {"no page", [](CareerWorld &w) { w.missing = {Panel::kJobPage}; }}});
    for (const bool hasLabel : kBools) {
        Play<Panel, CareerWorld>(ctx, hasLabel ? "a label that is no button" : "no label", "end",
                                 [](CareerWorld &w) { w.Require("sit"); }, [=](Calls &call) {
            Start(call);
            {
                difftest::NotCounted quiet;
                call.world.Remove({Panel::kJobPage}, 0x77e74b47);
                if (hasLabel) call.world.AddWin(call.world.WinAt({Panel::kJobPage}), "label", 0x77e74b47);
            }
            call.Do<void>(0x65bad6, &Panel::ShowJobTitle, PageOf(call, Panel::kJobPage));
            Log("end");
        });
    }
}

DIFF_TEST(TSPanelPetCareer_Hours, 0x65b454)
{
    CareerStands stands;
    const auto hours = [](int16_t start, int16_t length) {
        return [=](CareerWorld &w) { w.sim.workStart = start, w.sim.workHours = length; };
    };
    CheckPart(ctx, 0x65b454, &Panel::ShowHours, Panel::kJobPage, "9h to 15h",
              {{"by day", kAsItIs},
               {"from midnight", hours(0, 8)},
               {"over midnight", hours(22, 6)},
               {"from one", hours(1, 1)},
               {"negative", hours(-1, 3)},
               {"no language", [](CareerWorld &w) { w.languagesThere = false; }}});
    Play<Panel, CareerWorld>(ctx, "no label", "end", kAsItIs, [](Calls &call) {
        Start(call);
        {
            difftest::NotCounted quiet;
            call.world.Remove({Panel::kJobPage}, 0x27e74b64);
        }
        call.Do<void>(0x65b454, &Panel::ShowHours, PageOf(call, Panel::kJobPage));
        Log("end");
    });
}

DIFF_TEST(TSPanelPetCareer_SalaryAndTimeOff, 0x65c0bc) // and 0x65b86b
{
    CareerStands stands;
    CheckPart(ctx, 0x65b86b, &Panel::ShowSalary, Panel::kJobPage, "$180",
              {{"a salary", kAsItIs}, {"a negative one", [](CareerWorld &w) { w.sim.salary = 0x5a5a0000 + 0xfff0; }}});
    const auto days = [](int16_t hundredths) {
        return [=](CareerWorld &w) { w.sim.timeOff = hundredths; };
    };
    const auto away = [](uint16_t place, bool lotsThere) {
        return [=](CareerWorld &w) {
            w.sim.data[kVacationData] = place;
            if (!lotsThere) w.lotsObj = nullptr;
        };
    };
    CheckPart(ctx, 0x65c0bc, &Panel::ShowTimeOff, Panel::kJobPage, "#2 days off",
              {{"250", kAsItIs},          {"0", days(0)},        {"1", days(1)},           {"99", days(99)},
               {"100", days(100)},        {"101", days(101)},    {"-1", days(-1)},         {"-100", days(-100)},
               {"-250", days(-250)},      {"32767", days(32767)}, {"-32768", days(-32768)}, {"away", away(3, true)},
               {"nowhere", away(4, true)}, {"no lots", away(3, false)}, {"-1 away", away(0xffff, true)}});
    for (const uint32_t id : {0x47e74b6du, 0xec2cfcfdu}) {
        Play<Panel, CareerWorld>(ctx, "a label is missing", "end", kAsItIs, [=](Calls &call) {
            Start(call);
            {
                difftest::NotCounted quiet;
                call.world.Remove({Panel::kJobPage}, id);
            }
            call.Do<void>(0x65b86b, &Panel::ShowSalary, PageOf(call, Panel::kJobPage));
            call.Do<void>(0x65c0bc, &Panel::ShowTimeOff, PageOf(call, Panel::kJobPage));
            Log("end");
        });
    }
}

DIFF_TEST(TSPanelPetCareer_Performance, 0x65bdd7) // and 0x65b414
{
    CareerStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"below zero", [](CareerWorld &w) { w.sim.performance = -20; }},
        {"no button", [](CareerWorld &w) { w.missing = {0x0c1fc419}; }},
        {"no bar", [](CareerWorld &w) { w.missing = {Panel::kPerformanceBar}; }},
    };
    for (const auto &[what, tweak] : variants) {
        const bool isPlain = &what == &variants[0].what;
        Play<Panel, CareerWorld>(ctx, what, isPlain ? "performanceButton.SetTooltip" : "end", tweak, [](Calls &call) {
            Start(call);
            call.Do<void>(0x65bdd7, &Panel::ShowPerformance);
            call->mPerson = nullptr;
            call.Do<void>(0x65bdd7, &Panel::ShowPerformance);
            Log("end");
        });
    }
    for (const int32_t today : {0, 3, 6, 7, -1, 0x10002}) {
        for (const int16_t workDays : {int16_t{0x3e}, int16_t{0}, int16_t{0x55}, int16_t{-1}}) {
            Play<Panel, CareerWorld>(
                ctx, "today " + N(today) + ", work days " + N(workDays), "job.day0.win.SetFlag", [=](CareerWorld &w) {
                    w.today = today;
                    w.sim.workDays = workDays;
                },
                [](Calls &call) {
                    Start(call);
                    call.Do<void>(0x65b414, &Panel::ShowWorkDays);
                    call->mPerson = nullptr;
                    call.Do<void>(0x65b414, &Panel::ShowWorkDays);
                });
        }
    }
    Play<Panel, CareerWorld>(ctx, "no simulator", "job.today.Hide", kAsItIs, [](Calls &call) {
        Start(call);
        call.world.RemoveSimulator();
        call.Do<void>(0x65b414, &Panel::ShowWorkDays);
    });
}

// ---- the promotion ---------------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelPetCareer_Promotion, 0x65b32d) // and 0x65aeed
{
    CareerStands stands;
    const auto require = [](std::vector<const char *> titles) {
        return [titles = std::move(titles)](CareerWorld &w) {
            for (const char *title : titles) {
                if (title) w.Require(title);
                else w.required.push_back(nullptr);
            }
        };
    };
    const Variant variants[] = {
        {"nothing", kAsItIs},
        {"one", require({"sit"})},
        {"three", require({"sit", "roll over", "play dead"})},
        {"an empty name", require({"", "sit", "", "stay"})},
        {"none there", require({nullptr, "sit", nullptr})},
        {"none at all", require({nullptr, nullptr})},
        {"one without a name", [](CareerWorld &w) { w.Require("sit").hasName = false, w.Require("stay"); }},
        {"no label", [](CareerWorld &w) { w.missing = {Panel::kPromotionText}, w.Require("sit"); }},
        {"something learned", [](CareerWorld &w) { w.learned = 3; }},
        {"no list", [](CareerWorld &w) { w.missing = {Panel::kBehaviorList + 2}; }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Panel, CareerWorld>(ctx, what, "texts", tweak, [](Calls &call) {
            const auto texts = [&call] {
                cRZString sentence("untouched"), behaviors("before");
                const uint32_t found = call.subject.route == Route::kOriginal
                                           ? call.ctx.Original<uint32_t(__thiscall *)(void *, cRZString *, cRZString *)>(
                                                 0x65aeed)(call.subject.get(), &sentence, &behaviors)
                                           : call->GetPromotionTexts(sentence, behaviors);
                Log("texts " + B(found) + " '" + sentence.ToChar() + "', '" + behaviors.ToChar() + "'");
            };
            Start(call);
            call.Do<void>(0x65b32d, &Panel::ShowPromotion);
            texts();
            call->mPerson = nullptr;
            call.Do<void>(0x65b32d, &Panel::ShowPromotion);
            texts();
        });
    }
}

DIFF_TEST(TSLearnedBehaviorsList_SetPerson, 0x780274)
{
    CareerStands stands;
    for (const size_t learned : {size_t{0}, size_t{2}}) {
        Play<Panel, CareerWorld>(ctx, "a person", "list.Refresh for otherSim", [=](CareerWorld &w) { w.learned = learned; },
                                 [](Calls &call) {
            Start(call);
            for (const bool refresh : kBools) {
                for (jobfx::Sim *pet : {&call.world.sim, &call.world.otherSim, static_cast<jobfx::Sim *>(nullptr)}) {
                    if (call.subject.route == Route::kOriginal) {
                        call.ctx.Original<void(__thiscall *)(void *, void *, uint32_t)>(0x780274)(
                            &call->mBehaviorList, pet, 0x5500u | (refresh ? 1u : 0u));
                    } else {
                        call->mBehaviorList.SetPerson(reinterpret_cast<cITSPerson *>(pet), refresh);
                    }
                    LogPanel(call);
                }
            }
        });
    }
}

// ---- the pension -----------------------------------------------------------------------------------------------------

DIFF_TEST(TSPanelPetCareer_Pension, 0x65beb0) // and 0x65bf61, 0x65bf12
{
    CareerStands stands;
    const auto was = [](CareerWorld &w) {
        w.sim.data[kPensionData] = 77;
        w.sim.formerObj = &w.sim.formerJob;
    };
    const auto parts = {std::pair<uint32_t, PageMember>{0x65beb0, &Panel::ShowPension},
                        std::pair<uint32_t, PageMember>{0x65bf61, &Panel::ShowFormerJob},
                        std::pair<uint32_t, PageMember>{0x65bf12, &Panel::ShowPensionAmount}};
    for (const auto &[rva, member] : parts) {
        CheckPart(ctx, rva, member, Panel::kPensionPage, rva == 0x65bf61 ? "pension.formerJob" : "pension.amount.SetCaption($77)",
                  {{"with a former job", was},
                   {"without one", [](CareerWorld &w) { w.sim.data[kPensionData] = 0xfff0; }},
                   {"no page", [](CareerWorld &w) { w.missing = {Panel::kPensionPage}; }}});
        for (const uint32_t id : {0x2d0a50a7u, 0x2d0a50a6u}) {
            Play<Panel, CareerWorld>(ctx, "a label is missing", "end", was, [=](Calls &call) {
                Start(call);
                {
                    difftest::NotCounted quiet;
                    call.world.Remove({Panel::kPensionPage}, id);
                }
                call.Do<void>(rva, member, PageOf(call, Panel::kPensionPage));
                Log("end");
            });
        }
    }
}
