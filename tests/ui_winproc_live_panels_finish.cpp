// Differential tests for the sell panel and the days of the week (docs/subsystems/ui-game/live-mode-panels.md):
//   - cTSWinProcSellPanel  (0x18 bytes, vtables 0xde4f78, +8 0xde4fe4, +0x14 0xde5028)
//   - cTSUIDaysOfWeekCtrl  (0x2c bytes, vtable 0xdfc9f4)
//
// How a scenario runs: tests/ui_winproc_live_panels_finish_fx.h. Only calls with an effect are logged.
//
// Slots of the sell panel: 0 0x63d9f1, 5 0x63d98f, 13 0x5d6cc9 (folded), 25 0x63dde4; at +0x14 3 0x63da3e.
//
// Narrowings:
//   - 0x77f327: +0x28 is false in ours; the original leaves it unset (0x77f35d sets +0x24, nothing the byte after it).
//     0x77f3e4 sets it before 0x77f57a reads it.
//   - 0x77f57a: work days have no bit above Sunday's (GetLinkedConstant101A at 0x65b414 answers a career's seven): for a week
//     that starts on Sunday, 0x77f598 also moves bits from 7 up into Monday's and later places.
//   - 0x77f57a: the button the mark goes over is there: 0x77f639 uses it unchecked, as ours.
#include "ui_winproc_live_panels_finish_fx.h"
#include "ui_winproc_panel_rewards_fx.h"

#include "ui/ObjectRewards.h"
#include "ui/RewardProducts.h"
#include "ui/UINameText.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIDaysOfWeekCtrl.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString
#include "ui/cTSWinProcSellPanel.h"

#include <cstdint>
#include <string>
#include <utility>

using livefin::B;
using namespace livefx;
using ucpfx::GameObject;
using SellPanel = cTSWinProcSellPanel;
using Days = cTSUIDaysOfWeekCtrl;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSellPanel+0", SellPanel::kOriginalVTable, &SellPanel::OwnVTable},
    {"cTSWinProcSellPanel+8", SellPanel::kOriginalFaceVTable, &SellPanel::OwnFaceVTable},
    {"cTSWinProcSellPanel+20", SellPanel::kOriginalPanelVTable, &SellPanel::OwnPanelVTable},
    {"cTSUIDaysOfWeekCtrl+0", Days::kOriginalVTable, &Days::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kSellFacts{SellPanel::kSize,
                            0x63d949,
                            0x63d976,
                            {{0, SellPanel::kOriginalVTable, 26},
                             {8, SellPanel::kOriginalFaceVTable, 16},
                             {0x14, SellPanel::kOriginalPanelVTable, 4}}};
const ClassFacts kDaysFacts{Days::kSize, 0x77f327, 0x77f370, {{0, Days::kOriginalVTable, 1}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<SellPanel>() { return kSellFacts; }
template <> const ClassFacts &FactsOf<Days>() { return kDaysFacts; }
} // namespace vacdlg

// ---- the sell panel --------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kSell = 0x8c759441, kClicked = 0x287259f6;

struct SellWorld : ucpfx::PanelsWorld {
    // One view for each of the two modes, with a text, a button and a picture.
    struct View {
        Win window, button;
        TextControl text;
        Bitmap picture;
        View(const std::string &label, uint32_t id)
            : window(label, id), button(label + ".button", SellPanel::kSellButton), text(label + ".text", SellPanel::kText),
              picture(label + ".picture", SellPanel::kPicture)
        {
            window.children = {&text, &button, &picture};
        }
    };
    View buy{"buy", SellPanel::kBuyModeView}, build{"build", SellPanel::kBuildModeView};
    GameObject object{"sofa", 40, 0x4711};
    int32_t mode = cITSMainToolbar::kBuyMode;
    uint32_t price = 0x5a5a0123; // only the low half is a price
    bool isAspirationReward = false, isCareerReward = false, thumbnailWorks = true;
    cRZString refusal{"it is in use"};
    static inline SellWorld *sWorld = nullptr;

    explicit SellWorld(difftest::Context &ctx) : PanelsWorld(ctx)
    {
        for (View *view : {&buy, &build}) {
            for (Win *w : {&view->window, &view->button, &view->text.window, &view->picture.window}) Shown(*w);
            for (const Obj *part : std::initializer_list<const Obj *>{&view->text, &view->picture}) watched.push_back(part);
            view->picture.window.width = view == &buy ? 64 : 80;
            window.children.push_back(&view->window);
        }
        toolbar.Get<23>(mode);
        object.On<110, 0>([this](const uint32_t *) { return price; });
        object.slots[110] = object.table[110]; // GameObject has a longer table of its own
        thumbnails.On<37, 5>([this](const uint32_t *a) {
            Log("thumbnail(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + ")");
            if (!thumbnailWorks) return Put(a[4], nullptr), false;
            return Make<Buffer>("thumbnail", a[1], a[2]).Query(a[3], a[4]);
        });
        Text_(0x7fa7dc7c, 0x88, 5, "sells for %s");
        messageServer2.On<4, 2>([](const uint32_t *a) {
            auto *const message = reinterpret_cast<void *>(a[0]);
            return Log("post " + X(CallSlot<uint32_t>(message, 4)) + " " + N(a[1] & 0xff)), true;
        });
        for (const Obj *part : std::initializer_list<const Obj *>{&object, &object.selector, &object.master})
            watched.push_back(part);
        sWorld = this;
    }
    ~SellWorld() { sWorld = nullptr; }
};

bool __cdecl StandIsAspirationReward(cITSObject *object)
{
    return U(object) == U(&SellWorld::sWorld->object) && SellWorld::sWorld->isAspirationReward;
}
bool __cdecl StandIsCareerReward(cITSObject *object)
{
    return U(object) == U(&SellWorld::sWorld->object) && SellWorld::sWorld->isCareerReward;
}

cRZString *__cdecl StandMoney(int32_t amount)
{
    difftest::NotCounted quiet;
    static cRZString text;
    text.FromChar(("$" + N(amount)).c_str());
    return &text;
}

struct SellStands {
    Stands stands;
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
    shape::StandIn aspiration{0x777e55, static_cast<bool (*)(cITSObject *)>(&IsAspirationReward), &StandIsAspirationReward};
    shape::StandIn career{0x777f30, static_cast<bool(__cdecl *)(cITSObject *)>(&IsCareerReward), &StandIsCareerReward};
};

using SellCalls = livefin::Calls<SellPanel, SellWorld>;
using SellTweak = std::function<void(SellWorld &)>;
const SellTweak kAsItIs = [](SellWorld &) {};

template <class Scenario>
void RunSell(difftest::Context &ctx, const std::string &what, const std::string &expected, const SellTweak &tweak,
             Scenario scenario)
{
    livefin::Run<SellPanel, SellWorld>(ctx, what, expected, tweak, scenario);
}

void Show(SellCalls &call, GameObject *object, const cIGZString *refusal)
{
    Log("shown " + B(call.Face<uint32_t>(0x14, 3, static_cast<void *>(object), refusal)));
}

} // namespace

DIFF_TEST(TSWinProcSellPanel_Lifetime, 0x63d949) // and 0x63d976, 0x63d98f, 0x63d9ae, 0x63d9f1
{
    SellStands stands;
    livefin::CheckConstructed<SellPanel>(ctx, {});
    livefin::CheckDeleted<SellPanel>(ctx, 5, nullptr);
    livefin::CheckFactory<SellPanel>(ctx, 0x63d9ae, 0x14, kSell);
    livefin::CheckInterfaces<SellPanel, SellWorld>(ctx, {kSell, livefin::kSubPanelIid, 1u, livefin::kWinProcIid, 0u, 0x8810u});
    RunSell(ctx, "the destructor lets go", "panel released", kAsItIs, [](SellCalls &call) {
        call.Attach(&call.world.window);
        gLogReleases = true;
    });
}

DIFF_TEST(TSWinProcSellPanel_Button, 0x63dde4) // and slot 13, folded 0x5d6cc9
{
    SellStands stands;
    RunSell(ctx, "button", "post 0xcc7ab5ae 0", kAsItIs, [](SellCalls &call) {
        call.Attach(&call.world.window);
        for (const uint32_t slot : {25u, 13u})
            for (const uint32_t command : {kClicked, 0x287259f7u})
                for (const uint32_t control : {1u, 2u, 3u, 0u})
                    Log(N(slot) + " " + X(command) + " " + N(control) + ": " +
                        B(call.Send(slot, &call.world.window, WindowMessage::kCommand, command, control)));
    });
}

DIFF_TEST(TSWinProcSellPanel_ShowObject, 0x63da3e)
{
    SellStands stands;
    const SellTweak noServices = [](SellWorld &w) {
        const Handler services = w.framework.on[5];
        w.cells.Set(0x10cc2a0, nullptr);
        w.framework.On<5, 3>([services](const uint32_t *a) {
            return a[0] == 0x0bd09b0b ? (Put(a[2], nullptr), 0u) : services(a);
        });
    };
    const std::pair<const char *, SellTweak> variants[] = {
        {"in buy mode", kAsItIs},
        {"in build mode", [](SellWorld &w) { w.mode = cITSMainToolbar::kBuildMode; }},
        {"in another mode", [](SellWorld &w) { w.mode = 1; }},
        {"a negative price", [](SellWorld &w) { w.price = 0xfff0; }},
        {"an aspiration reward", [](SellWorld &w) { w.isAspirationReward = true; }},
        {"a career reward", [](SellWorld &w) { w.isCareerReward = true; }},
        {"no thumbnail", [](SellWorld &w) { w.thumbnailWorks = false; }},
        {"no interface services", noServices},
        {"no thumbnail service", [](SellWorld &w) { w.uiServices.On<4, 0>([](const uint32_t *) { return 0u; }); }},
        {"no picture", [](SellWorld &w) { w.buy.window.children.pop_back(); }},
        {"no text", [](SellWorld &w) { w.buy.window.children.erase(w.buy.window.children.begin()); }},
    };
    for (const auto &[what, tweak] : variants) {
        RunSell(ctx, what, "shown true", tweak, [](SellCalls &call) {
            call.Attach(&call.world.window);
            Show(call, &call.world.object, nullptr);
            Show(call, &call.world.object, &call.world.refusal);
        });
    }
    const std::pair<const char *, SellTweak> refused[] = {
        {"without definitions", [](SellWorld &w) { w.object.selectorObj = nullptr; }},
        {"without a master", [](SellWorld &w) { w.object.selector.On<27, 0>([](const uint32_t *) { return 0u; }); }},
        {"without a toolbar", [](SellWorld &w) { w.cells.Set(0x10cc28c, nullptr), w.cells.Set(0x10c9378, nullptr); }},
        {"without a view", [](SellWorld &w) { w.window.children.clear(); }},
    };
    for (const auto &[what, tweak] : refused) {
        RunSell(ctx, what, "shown false", [](SellWorld &) {}, [&](SellCalls &call) {
            call.Attach(&call.world.window);
            Show(call, nullptr, nullptr);
            tweak(call.world);
            Show(call, &call.world.object, nullptr);
        });
    }
}

// ---- the days of the week --------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kButtons = 0xc1fc410, kMark = 0xc1fc421;

struct DaysWorld : ucpfx::PanelsWorld {
    struct DayButton : Button {
        int32_t fitted;
        DayButton(const std::string &label, uint32_t id, int32_t width) : Button(label, id), fitted(width)
        {
            window.width = 1;
            On<33, 0>([this](const uint32_t *) {
                window.width = fitted;
                return Log(name + ".SizeToFit"), true;
            });
            On<49, 1>([this](const uint32_t *a) { return Log(name + ".SetCaption(" + Text(a[0]) + ")"), true; });
        }
    };
    std::vector<DayButton *> buttons;
    Win mark{"mark", kMark};
    uint32_t languageId = 3;

    explicit DaysWorld(difftest::Context &ctx) : PanelsWorld(ctx)
    {
        languages.Get<7>(languageId);
        window.On<60, 1>([this](const uint32_t *a) { return Log("panel.SetWidth(" + N(static_cast<int32_t>(a[0])) + ")"), 0u; });
        mark.width = 5, mark.top = 17;
        Shown(mark);
        window.children.push_back(&mark);
        for (int32_t day = 1; day <= 7; ++day) {
            DayButton &button = Make<DayButton>("day" + N(day) + "Button", kButtons + day, 10 + 3 * day);
            difftest::NotCounted quiet;
            buttons.push_back(&button);
            watched.push_back(&button.window);
            window.children.push_back(&button);
        }
    }
    void RemoveButton(uint32_t day)
    {
        std::erase_if(window.children, [&](const Obj *child) { return child->win->id == kButtons + day; });
    }
};

bool __cdecl StandLetter(uint8_t day, cIGZString *out)
{
    difftest::NotCounted quiet;
    out->FromChar(("letter " + N(day)).c_str());
    return true;
}
bool __cdecl StandName(uint8_t day, cIGZString *out)
{
    difftest::NotCounted quiet;
    out->FromChar(("name " + N(day)).c_str());
    return true;
}

struct DaysStands {
    Stands stands;
    shape::StandIn letter{0x74311f, &ui_text::GetWeekdayLetter, &StandLetter};
    shape::StandIn name{0x7431f3, &ui_text::GetWeekdayName, &StandName};
};

using DaysCalls = livefin::Calls<Days, DaysWorld>;
using DaysTweak = std::function<void(DaysWorld &)>;

template <class Scenario>
void RunDays(difftest::Context &ctx, const std::string &what, const std::string &expected, const DaysTweak &tweak,
             Scenario scenario)
{
    livefin::Run<Days, DaysWorld>(ctx, what, expected, tweak, scenario);
}

void Attach(DaysCalls &call, Win *window)
{
    Log("buttons " + N(call.Do<int32_t>(0x77f3e4, &Days::Attach, window ? window->As<::cIGZWin>() : nullptr, kButtons,
                                        kMark)));
    std::string line = "mark " + NameOf(U(call->mTodayMark.Get())) + ", from Sunday " + N(call->mStartsOnSunday) + ", width " +
                       N(call->mWidth);
    for (const auto &button : call->mButtons) line += " " + NameOf(U(button.Get()));
    Log(line);
}
void SetDays(DaysCalls &call, uint32_t workDays, uint32_t today)
{
    Log("days " + X(workDays) + ", today " + X(today));
    call.Do<void>(0x77f57a, &Days::SetDays, workDays, today);
}

} // namespace

DIFF_TEST(TSUIDaysOfWeekCtrl_Lifetime, 0x77f327) // and 0x77f370, 0x77f3c5
{
    DaysStands stands;
    livefin::CheckConstructed<Days>(ctx, {0x28});
    livefin::CheckDeleted<Days>(ctx, 0, nullptr);
    RunDays(ctx, "the destructor lets go", "day7Button released", [](DaysWorld &) {}, [](DaysCalls &call) {
        Attach(call, &call.world.window);
        gLogReleases = true;
    });
}

DIFF_TEST(TSUIDaysOfWeekCtrl_Attach, 0x77f3e4)
{
    DaysStands stands;
    for (const uint32_t language : {1u, 2u, 0x13u, 0u, 3u, 0x12u, 0x14u}) {
        RunDays(ctx, "language " + N(language), "buttons 7", [language](DaysWorld &w) { w.languageId = language; },
                [](DaysCalls &call) {
                    Attach(call, nullptr);
                    Attach(call, &call.world.window);
                    Attach(call, &call.world.window); // again: the buttons it had go first
                });
    }
    const std::pair<const char *, DaysTweak> variants[] = {
        {"no language manager", [](DaysWorld &w) { w.cells.Set(0x10f51c8, nullptr), w.cells.Set(0x10c9378, nullptr); }},
        {"no mark", [](DaysWorld &w) { w.window.children.erase(w.window.children.begin()); }},
        {"some buttons", [](DaysWorld &w) { w.languageId = 1, w.RemoveButton(1), w.RemoveButton(4); }},
        {"no buttons", [](DaysWorld &w) { w.window.children.resize(1); }},
        {"buttons without a width",
         [](DaysWorld &w) { for (DaysWorld::DayButton *button : w.buttons) button->fitted = 0; }},
    };
    for (const auto &[what, tweak] : variants)
        RunDays(ctx, what, "buttons ", tweak, [](DaysCalls &call) { Attach(call, &call.world.window); });
}

DIFF_TEST(TSUIDaysOfWeekCtrl_SetDays, 0x77f57a)
{
    DaysStands stands;
    for (const uint32_t language : {1u, 3u}) {
        RunDays(ctx, "language " + N(language), "mark.MoveTo", [language](DaysWorld &w) { w.languageId = language; },
                [](DaysCalls &call) {
                    SetDays(call, 0x1f, 2); // without a window
                    Attach(call, &call.world.window);
                    for (const uint32_t days : {0u, 0x1fu, 0x7fu, 0x40u, 1u, 0x2au}) SetDays(call, days, 0xffff);
                    // Only the low half is the day.
                    for (const uint32_t today : {0u, 1u, 5u, 6u, 7u, 0xffffu, 0x8000u, 0x5a5a0003u}) SetDays(call, 0x15, today);
                });
        RunDays(ctx, "some buttons, language " + N(language), "mark.Hide",
                [language](DaysWorld &w) { w.languageId = language, w.RemoveButton(4); }, [](DaysCalls &call) {
                    Attach(call, &call.world.window);
                    for (const uint32_t today : {3u, 4u, 0u, 6u}) SetDays(call, 0x7f, today);
                });
        RunDays(ctx, "no mark, language " + N(language), "day2Button.win.SetFlag",
                [language](DaysWorld &w) { w.languageId = language, w.window.children.erase(w.window.children.begin()); },
                [](DaysCalls &call) {
                    Attach(call, &call.world.window);
                    SetDays(call, 0x1f, 2);
                });
    }
}
