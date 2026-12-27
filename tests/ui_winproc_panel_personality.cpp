// Differential tests for the live mode panel with the selected Sim's personality (docs/subsystems/ui-game.md, "Personality
// and relationship panels") and what only it uses:
//   - cTSWinProcPanelPersonality  (0x23c bytes, vtables 0xde60ac, +8 0xde6114, +0x14 0xde6158, +0x18 0xde6168)
//   - ZodiacSigns                 (0x1d4 bytes, a member of it)
//   - cTSWinProcSimBioPopup       (0xa0 bytes, 0xdfcc44, +8 0xdfccc0, +0x90 0xdfcd18)
//   - cTSWinProcReputationDialog  (0xb0 bytes, 0xdfcd64, +8 0xdfcde0, +0x90 0xdfce38)
//
// A scenario runs on an object the original's constructor made, on ours, and on ours with the image's tables and the hook
// rows in them (tests/ui_vacation_dialogs_fx.h); functions that are no slots are the original's code or what their hook row
// installs. The popups' base class is stood in on both sides (tests/ui_winproc_panel_fx.h); it has tests of its own.
//
// Folded bodies, reached through the vtables: 0x5d8650 (the biography's slot 6), 0x780674 (its slot 27) and 0x5d723b (slot
// 3 of the +0x90 faces). Slot 26 of the reputation (0x780b4a) is a jump to 0x780bda.
//
// Narrowings:
//   - 0x65d2fe: getters are not logged, so how often and in which order they are asked is not compared (GetPersonData at
//     0x65d32b and 0x65d351, the panel's window at 0x65d30f). Their answers show in what is done.
//   - 0x65d3d1: the same (the sign asked at 0x65d459, the person's data at 0x65d47b).
//   - 0x65c4b3: the heads of the two sets (+0x20, made at 0x65c501, and +0x28, at 0x65c513) are nodes of their own on each
//     side; the ids in them are compared instead.
//   - 0x7809b2: the head of the set at +0x98 (made at 0x7809fc), the same. The nine words of cTSWinProcPopup that its
//     constructor leaves unset (called at 0x7809c6; +0x18..+0x24, +0x50, +0x7c..+0x88) are zero in ours.
//   - 0x780478: those nine words (called at 0x780489), and +0x94, which the original leaves unset (0x7804a5 sets +0x90,
//     0x7804af +0x98) and ours sets to false. It is not compared before slot 26 sets it.
//   - 0x780682: a biography is only shown with a person (0x7807fd asks it unchecked), as the panel's SetPerson does.
//   - 0x780bda: a level's text without a number leaves the value unset in the original (the sscanf at 0x780e9d fails); every
//     text here has one.
#include "ui_winproc_panel_fx.h"

#include "ui/ZodiacSigns.h"
#include "ui/cTSWinProcPanelPersonality.h"
#include "ui/cTSWinProcReputationDialog.h"
#include "ui/cTSWinProcSimBioPopup.h"

#include <cstdint>
#include <random>
#include <string>
#include <utility>

using namespace panelfx;
using Panel = cTSWinProcPanelPersonality;
using Biography = cTSWinProcSimBioPopup;
using Reputation = cTSWinProcReputationDialog;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelPersonality+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelPersonality+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelPersonality+20", Panel::kOriginalPanelVTable, &Panel::OwnPanelVTable},
    {"cTSWinProcPanelPersonality+24", Panel::kOriginalTargetVTable, &Panel::OwnTargetVTable},
    {"cTSWinProcSimBioPopup+0", Biography::kOriginalVTable, &Biography::OwnVTable},
    {"cTSWinProcSimBioPopup+8", Biography::kOriginalPopupVTable, &Biography::OwnPopupVTable},
    {"cTSWinProcSimBioPopup+144", Biography::kOriginalFaceVTable, &Biography::OwnFaceVTable},
    {"cTSWinProcReputationDialog+0", Reputation::kOriginalVTable, &Reputation::OwnVTable},
    {"cTSWinProcReputationDialog+8", Reputation::kOriginalPopupVTable, &Reputation::OwnPopupVTable},
    {"cTSWinProcReputationDialog+144", Reputation::kOriginalFaceVTable, &Reputation::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanelFacts{0x23c,
                             0x65c4b3,
                             0x65c604,
                             {{0, 0xde60ac, 25}, {8, 0xde6114, 16}, {0x14, 0xde6158, 3}, {0x18, 0xde6168, 4}}};
const ClassFacts kBiographyFacts{0xa0, 0x780478, 0x7804cc, {{0, 0xdfcc44, 30}, {8, 0xdfccc0, 21}, {0x90, 0xdfcd18, 5}}};
const ClassFacts kReputationFacts{0xb0, 0x7809b2, 0x780a40, {{0, 0xdfcd64, 30}, {8, 0xdfcde0, 21}, {0x90, 0xdfce38, 5}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanelFacts; }
template <> const ClassFacts &FactsOf<Biography>() { return kBiographyFacts; }
template <> const ClassFacts &FactsOf<Reputation>() { return kReputationFacts; }
} // namespace vacdlg

namespace {

constexpr uint32_t kClicked = 0x287259f6, kBarMoved = 0x2c43a897, kTraitsChanged = 0xbabfaa73, kBodyChanged = 0x4e1797d2;
constexpr uint32_t kTextGroup = 0x7f96c284;

// ---- the star signs --------------------------------------------------------------------------------------------------

struct SignWorld : PanelWorld {
    explicit SignWorld(difftest::Context &ctx) : PanelWorld(ctx)
    {
        for (uint16_t sign = 1; sign <= 12; ++sign) Text_(kTextGroup, 0x90, sign, "sign " + N(sign));
    }
};

// ---- the panel -------------------------------------------------------------------------------------------------------

struct PersonalityWorld : SignWorld {
    explicit PersonalityWorld(difftest::Context &ctx) : SignWorld(ctx)
    {
        for (uint32_t id = 0x1001; id <= 0x1005; ++id) {
            Win &host = AddWin(window, "trait" + X(id), id);
            AddWin(host, "inherited" + X(id), 0xaa);
        }
        AddControl<Bitmap>(window, "signPicture", 0x1006);
        AddControl<Button>(window, "signButton", 0x1007);
        AddWin(window, "fitness", 0x1008);
        for (uint32_t id : {0x1009u, 0x100au, 0x100bu, 0xa001u, 0xa002u}) AddWin(window, "mark" + X(id), id);
        for (uint32_t id : {0x100du, 0x100eu}) {
            Button &button = AddControl<Button>(window, "button" + X(id), id);
            button.window.flags = 3;
            button.window.screen[0] = static_cast<int32_t>(id);
        }
        Text_(0x7fa7dc7c, 0x321, 0x1b, "not here");
        cells.Set(0x10faf94, 0x11000u); // the option bits: with reputations
        const uint16_t data[][2] = {{5, 100},    {2, 200},    {3, 300},    {6, 400},    {7, 500}, {0x33, 110}, {0x30, 210},
                                    {0x31, 310}, {0x32, 410}, {0x2f, 510}, {0x46, 7},   {0x51, 0}, {0x52, 640}};
        for (const auto &[index, value] : data) sim.data[index] = value;
    }
};

using PanelCalls = Calls<Panel>;
using PanelTweak = std::function<void(PersonalityWorld &)>;
const PanelTweak kPlain = [](PersonalityWorld &) {};

void LogPanel(PanelCalls &call)
{
    std::string line = "window " + NameOf(U(call->GetSecond())) + ", fitness " + NameOf(U(call->mFitnessBar.Get())) +
                       ", person " + NameOf(U(call->mPerson.Get())) + ", bars";
    for (int i = 0; i < Panel::kTraits; ++i)
        line += " " + NameOf(U(call->mTraitBars[i].Get())) + "/" + NameOf(U(call->mInheritedBars[i].Get()));
    Log(line + (call->mBiography ? ", biography" : "") + (call->mReputation ? ", reputation" : ""));
}

template <class Scenario>
void ComparePanel(difftest::Context &ctx, const std::string &what, const std::string &expected, const PanelTweak &tweak,
                  Scenario scenario)
{
    Run<Panel, PersonalityWorld>(ctx, what, expected, tweak, scenario);
}

} // namespace

DIFF_TEST(ZodiacSigns_All, 0x780348) // and 0x780297, 0x780328, 0x65c5b4, 0x65c6ec, 0x65c5cc
{
    PanelStands stands;
    for (const uint32_t missing : {0u, 0xab202525u, 0xab202535u, 0xab202500u}) {
        std::vector<std::string> logs[2];
        for (const Route route : {Route::kOriginal, Route::kHooked}) {
            SignWorld world(ctx);
            if (missing) world.missingImages.insert(missing);
            gLog.clear();
            difftest::AllocationCounter counter;
            {
                alignas(4) uint8_t memory[sizeof(ZodiacSigns)];
                std::memset(memory, 0xcd, sizeof memory);
                for (int i = 0; i <= ZodiacSigns::kSigns; ++i) {
                    void *const sign = memory + i * sizeof(ZodiacSigns::Sign);
                    ++ctx.cases;
                    if (CallRva<void *>(ctx, route, 0x65c5b4, sign) != sign) ctx.Fail("0x65c5b4 does not return the sign");
                }
                const auto show = [&](int16_t sign) {
                    const auto *const name = CallRva<const cRZString *>(ctx, route, 0x780328, memory, int32_t{sign});
                    Log(N(sign) + ": " + NameOf(CallRva<uint32_t>(ctx, route, 0x780297, memory, int32_t{sign})) + " '" +
                        name->ToChar() + "' at " + X(U(name) - U(memory)));
                };
                show(3); // before anything is loaded
                Log("load " + B(CallRva<uint32_t>(ctx, route, 0x780348, memory)));
                for (const int16_t sign : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, -1, 300}) show(sign);
                Log("again " + B(CallRva<uint32_t>(ctx, route, 0x780348, memory)));
                show(1);
                gLogReleases = true;
                CallRva<void>(ctx, route, 0x65c6ec, memory + 2 * sizeof(ZodiacSigns::Sign));
                ::new (memory + 2 * sizeof(ZodiacSigns::Sign)) ZodiacSigns::Sign;
                CallRva<void>(ctx, route, 0x65c5cc, memory);
                gLogReleases = false;
            }
            ++ctx.cases;
            if (counter.Blocks() != 0)
                ctx.Fail("signs (%s): %d blocks left", RouteName(route), static_cast<int>(counter.Blocks()));
            world.LogReferences();
            logs[route == Route::kHooked] = gLog;
        }
        SameLogs(ctx, "signs without " + X(missing), logs[0], logs[1]);
    }
}

DIFF_TEST(TSWinProcPanelPersonality_Lifetime, 0x65c4b3) // and 0x65c604, 0x65c737, 0x65cb09, 0x65cb49
{
    PanelStands stands;
    CheckConstructor<Panel>(ctx, 0x65c4b3, 0x65c604, {0x20, 0x28});
    CheckDeleting<Panel>(ctx, 5, [](Panel &panel) { panel.mMessageIds.insert(5); });
    CheckRelease<Panel>(ctx);
    CheckCreate<Panel>(ctx, 0x65cb09, 0x14, 0x67e17d05);
    for (const Route route : {Route::kOriginal, Route::kHooked}) {
        ++ctx.cases;
        if (CallFree<uint32_t>(ctx, route, 0x65cb49) != 0x37e17d03) ctx.Fail("0x65cb49: another class id");
    }
    ComparePanel(ctx, "message ids", "id 0x82", kPlain, [](PanelCalls &call, PersonalityWorld &) {
        for (const uint32_t id : call->mMessageIds) Log("id " + X(id));
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
        LogPanel(call);
    });
    ComparePanel(ctx, "the destructor lets go", "sim", kPlain, [](PanelCalls &call, PersonalityWorld &world) {
        call.Attach(&world.window);
        call.Face<void>(8, 4);
        LogPanel(call);
        gLogReleases = true;
    });
}

DIFF_TEST(TSWinProcPanelPersonality_QueryInterface, 0x65cb63)
{
    PanelStands stands;
    CheckInterfaces<Panel>(ctx, {0x452294aau, 0x67e17d05u, 0xcbb39432u, 1u, 0x22e85d8eu, 0u, 0x37e17d03u});
}

DIFF_TEST(TSWinProcPanelPersonality_Attach, 0x65cfa2) // and 0x65c759, 0x65d215
{
    PanelStands stands;
    const std::pair<const char *, PanelTweak> variants[] = {
        {"as it is", kPlain},
        {"with cheats", [](PersonalityWorld &w) { w.cheats = true; }},
        {"no reputations", [](PersonalityWorld &w) { w.cells.Set(0x10faf94, 0x1000u); }},
        {"no reputations and no button",
         [](PersonalityWorld &w) {
             w.cells.Set(0x10faf94, 0x1000u);
             w.Remove(w.window, 0x100e);
         }},
        {"no fitness", [](PersonalityWorld &w) { w.Remove(w.window, 0x1008); }},
        {"no active and no neat",
         [](PersonalityWorld &w) {
             w.Remove(w.window, 0x1003);
             w.Remove(w.window, 0x1004);
         }},
        {"nothing inherited", [](PersonalityWorld &w) { w.Remove(*w.window.Find(0x1002, false)->win, 0xaa); }},
        {"no bars", [](PersonalityWorld &w) { w.noClass.insert(0xcc30c4fb); }},
        {"refused", [](PersonalityWorld &w) { w.refusing = {0, 3, 7, 9}; }},
        {"no pictures", [](PersonalityWorld &w) { w.missingImages.insert(0xab202515); }},
    };
    for (const auto &[what, tweak] : variants) {
        ComparePanel(ctx, what, "attached", tweak, [](PanelCalls &call, PersonalityWorld &world) {
            Log("attached " + B(call.Attach(&world.window)));
            LogPanel(call);
            Log("sign " + NameOf(U(call->mSigns.GetImage(12))) + " " + call->mSigns.GetName(12)->ToChar());
            Log("again " + B(call.Attach(&world.window)));
            LogPanel(call);
            Log("detached " + B(call.Detach(&world.window)));
            LogPanel(call);
        });
    }
    ComparePanel(ctx, "no window", "attached", kPlain, [](PanelCalls &call, PersonalityWorld &world) {
        Log("attached " + B(call.Attach(nullptr)));
        LogPanel(call);
        for (Win *window : {static_cast<Win *>(nullptr), &world.outer, &world.window})
            Log("bar " + B(call.Rva<uint32_t>(0x65c759, static_cast<void *>(window), 0x1002u, 3u)));
        LogPanel(call);
    });
    // The popups go with the window.
    for (const bool both : {false, true}) {
        ComparePanel(ctx, "detach with popups", "detached", kPlain, [both](PanelCalls &call, PersonalityWorld &world) {
            PopupStands popups;
            call.Attach(&world.window);
            call.Face<void>(8, 4);
            call.Rva<void>(0x65cc1b);
            if (both) call.Rva<void>(0x65cd62);
            LogPanel(call);
            gLogReleases = true;
            Log("detached " + B(call.Detach(&world.window)));
            gLogReleases = false;
            LogPanel(call);
            call.Detach(&world.window);
        });
    }
}

DIFF_TEST(TSWinProcPanelPersonality_Messages, 0x65cab8) // and 0x65d1d4
{
    PanelStands stands;
    for (const uint32_t shown : {3u, 1u, 2u, 0u}) { // bits: the window, the one around it
        ComparePanel(ctx, "messages, shown " + N(static_cast<int32_t>(shown)), "->", kPlain,
                     [shown](PanelCalls &call, PersonalityWorld &world) {
                         call.Attach(&world.window);
                         call.Face<void>(8, 4);
                         world.window.flags = shown & 1;
                         world.outer.flags = shown >> 1;
                         for (const uint32_t id : {kBarMoved, kTraitsChanged, kBodyChanged, 0x82u, 3u, 5u}) {
                             world.sim.data[5] += 7;
                             world.sim.data[0x52] += 9;
                             Log(X(id) + "->" + B(call.Send(3, &world.window, Message(id, kBarMoved))));
                         }
                     });
    }
    ComparePanel(ctx, "commands", "command", kPlain, [](PanelCalls &call, PersonalityWorld &world) {
        PopupStands popups;
        for (const bool withPerson : {false, true}) {
            if (withPerson) {
                call.Attach(&world.window);
                call.Face<void>(8, 4);
            }
            for (const uint32_t command : {kClicked, kBarMoved, 0u}) {
                for (const uint32_t control : {0x100du, 0x100eu, 0x100cu, 0x100fu})
                    Log("command " + X(command) + " " + X(control) + " " +
                        B(call.Send(13, &world.window, Message(3, command, control))));
            }
            LogPanel(call);
        }
    });
}

DIFF_TEST(TSWinProcPanelPersonality_Popups, 0x65cc1b) // and 0x65cd62, 0x65cb4f
{
    PanelStands stands;
    PopupStands popups;
    const std::pair<const char *, PanelTweak> variants[] = {
        {"as it is", kPlain},
        {"no buttons",
         [](PersonalityWorld &w) {
             w.Remove(w.window, 0x100d);
             w.Remove(w.window, 0x100e);
         }},
        {"no scripts", [](PersonalityWorld &w) { w.popupLoads = false; }},
        {"nobody", [](PersonalityWorld &w) { w.selected = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const uint32_t rva : {0x65cc1bu, 0x65cd62u}) {
            ComparePanel(ctx, what, "done", tweak, [rva](PanelCalls &call, PersonalityWorld &world) {
                call.Rva<void>(rva); // without a window
                call.Attach(&world.window);
                call.Rva<void>(rva); // without a person
                call.Face<void>(8, 4);
                call.Rva<void>(0x65cb4f);
                for (int i = 0; i < 2; ++i) {
                    call.Rva<void>(rva);
                    LogPanel(call);
                    if (call->mBiography) {
                        const auto *const popup = static_cast<Biography *>(call->mBiography.Get());
                        Log("biography of " + NameOf(U(popup->mPerson.Get())) + " " + NameOf(U(popup->mPersonInfo.Get())));
                    }
                    if (call->mReputation) {
                        const auto *const popup = static_cast<Reputation *>(call->mReputation.Get());
                        Log("reputation of " + NameOf(U(popup->mPerson.Get())) + " " + NameOf(U(popup->mPersonInfo.Get())));
                    }
                    world.selected = &world.otherSim;
                    call.Face<void>(8, 4); // the biography is hidden
                }
                call.Rva<void>(0x65cb4f);
                Log("done");
            });
        }
    }
}

DIFF_TEST(TSWinProcPanelPersonality_Person, 0x65d2be) // and 0x65d2fe, 0x65d3d1, 0x65ceb7, 0x65cbcf
{
    PanelStands stands;
    const std::pair<const char *, PanelTweak> variants[] = {
        {"as it is", kPlain},
        {"no sign", [](PersonalityWorld &w) { w.sim.data[0x46] = 0; }},
        {"sign 13", [](PersonalityWorld &w) { w.sim.data[0x46] = 13; }},
        {"sign -1", [](PersonalityWorld &w) { w.sim.data[0x46] = 0xffff; }},
        {"no sign controls",
         [](PersonalityWorld &w) {
             w.Remove(w.window, 0x1006);
             w.Remove(w.window, 0x1007);
         }},
        {"no bars", [](PersonalityWorld &w) { w.noClass.insert(0xcc30c4fb); }},
        {"negative data", [](PersonalityWorld &w) { w.sim.data[5] = w.sim.data[0x33] = w.sim.data[0x52] = 0xff00; }},
        {"nobody", [](PersonalityWorld &w) { w.selected = nullptr; }},
        {"no bridge", [](PersonalityWorld &w) { w.RemoveBridge(); }},
    };
    for (const auto &[what, tweak] : variants) {
        ComparePanel(ctx, what, "refreshed", tweak, [](PanelCalls &call, PersonalityWorld &world) {
            Log("before " + B(call.Rva<uint32_t>(0x65d2fe)) + B(call.Rva<uint32_t>(0x65d3d1)) +
                B(call.Rva<uint32_t>(0x65ceb7, 0u, 5u, 0x33u)));
            call.Face<void>(8, 10, 1u); // without a window
            call.Attach(&world.window);
            call.Face<void>(8, 4);
            Log("refreshed");
            LogPanel(call);
            for (const uint32_t flags : {0u, 1u, 0x10u, 0x11u, 0xffeeu, 0x20u}) {
                world.sim.data[0x51] = static_cast<uint16_t>(flags);
                Log("body " + X(flags) + " " + B(call.Rva<uint32_t>(0x65d2fe)));
            }
            // The player moves some of the bars.
            for (size_t moved = 0; moved < world.bars.size(); ++moved) {
                world.bars[moved]->changed = true;
                world.bars[moved]->value = static_cast<int32_t>(90 * moved);
                Log("moved " + N(static_cast<int32_t>(moved)) + " " + B(call.Rva<uint32_t>(0x65d3d1)));
            }
            for (uint32_t index = 0; index < 5; ++index) {
                for (const bool changed : {false, true}) {
                    if (auto *const bar = reinterpret_cast<FillBar *>(call->mTraitBars[index].Get())) bar->changed = changed;
                    Log("one " + B(call.Rva<uint32_t>(0x65ceb7, index, 0x10u + index, 0x20u + index)));
                }
            }
            for (const uint32_t look : {1u, 1u, 0u, 1u}) call.Face<void>(8, 10, look);
            for (const bool other : {true, false}) { // the member itself: the slot is a thunk to it
                if (world.selected) world.selected = other ? &world.otherSim : &world.sim;
                call.Rva<void>(0x65d2be);
                LogPanel(call);
            }
        });
    }
    // The traits decide the sign.
    ComparePanel(ctx, "random traits", "sim", kPlain, [](PanelCalls &call, PersonalityWorld &world) {
        std::mt19937 random(77);
        call.Attach(&world.window);
        for (int i = 0; i < 40; ++i) {
            for (const uint32_t trait : {2u, 3u, 5u, 6u, 7u}) world.sim.data[trait] = static_cast<uint16_t>(random() % 1001);
            world.sim.data[0x46] = static_cast<uint16_t>(random() % 15);
            call.Face<void>(8, 4);
        }
    });
}

DIFF_TEST(TSWinProcPanelPersonality_PersonGone, 0x65c9f1)
{
    PanelStands stands;
    struct Case {
        const char *what;
        uint32_t type, data1, objectId;
        bool shown, person;
    };
    const Case cases[] = {{"the person", 0x82, 40, 40, true, true},
                          {"another", 0x82, 41, 40, true, true},
                          {"negative", 0x82, 0xffffffd8, 0xffd8, true, true},
                          {"not extended", 0x82, 0xffd8, 0xffd8, true, true},
                          {"another message", 0x83, 40, 40, true, true},
                          {"hidden", 0x82, 40, 40, false, true},
                          {"nobody", 0x82, 40, 40, true, false}};
    for (const Case &c : cases) {
        ComparePanel(ctx, c.what, "answer", kPlain, [&c](PanelCalls &call, PersonalityWorld &world) {
            world.sim.objectId = c.objectId;
            call.Attach(&world.window);
            if (c.person) call.Face<void>(8, 4);
            world.window.flags = c.shown;
            GameMessage message(c.type, c.data1);
            Obj other("other");
            Log("answer " + B(call.Face<uint32_t>(0x18, 3, static_cast<void *>(nullptr))) +
                B(call.Face<uint32_t>(0x18, 3, static_cast<void *>(&other))));
            LogPanel(call);
            Log("answer " + B(call.Face<uint32_t>(0x18, 3, static_cast<void *>(&message))) + N(message.refs));
            LogPanel(call);
        });
    }
}

// ---- the biography ---------------------------------------------------------------------------------------------------

namespace {

struct BiographyWorld : PanelWorld {
    TextEdit *edit = nullptr;
    explicit BiographyWorld(difftest::Context &ctx) : PanelWorld(ctx)
    {
        AddControl<TextControl>(window, "title", 0xa1);
        edit = &AddControl<TextEdit>(window, "biography", 0xa2);
        Text_(kTextGroup, 0x83, 0x24, "About %s");
        Text_(kTextGroup, 0x83, 0x25, "write something");
        Text_(0x7f549c7f, 0x97, 5, "bark something");
    }
};
using BiographyCalls = Calls<Biography>;
using BiographyTweak = std::function<void(BiographyWorld &)>;

void SetPerson(BiographyCalls &call, Sim *sim)
{
    call.Face<void>(0x90, 4, static_cast<void *>(sim));
    Log("person " + NameOf(U(call->mPerson.Get())) + " " + NameOf(U(call->mPersonInfo.Get())));
}

} // namespace

DIFF_TEST(TSWinProcSimBioPopup_Lifetime, 0x780478) // and 0x7804cc, 0x780532, 0x780927, 0x78066e, 0x780674, 0x5d723b, 0x5d8650
{
    PanelStands stands;
    PopupStands popups;
    CheckConstructor<Biography>(ctx, 0x780478, 0x7804cc, {0x18, 0x1c, 0x20, 0x24, 0x50, 0x7c, 0x80, 0x84, 0x88, 0x94});
    CheckDeleting<Biography>(ctx, 5);
    CheckRelease<Biography>(ctx);
    CheckInterfaces<Biography>(ctx, {0xcce9b53fu, 0xacc9d81cu, 1u, 0x22e85d8eu, 0u, 0x74cee93bu});
    for (const bool attaches : {true, false}) {
        Run<Biography, BiographyWorld>(
            ctx, "attach and detach", "attached", [attaches](BiographyWorld &w) { w.popupAttaches = attaches; },
            [](BiographyCalls &call, BiographyWorld &world) {
                Log("script " + X(call.Slot<uint32_t>(25)) + ", popup +" +
                    X(call.Face<uint32_t>(0x90, 3) - U(call.subject.get())));
                Log("attached " + B(call.Attach(&world.window)));
                SetPerson(call, &world.sim);
                SetPerson(call, nullptr);
                SetPerson(call, &world.otherSim);
                call.Slot<void>(27);
                Log("hidden: " + NameOf(U(call->mPerson.Get())) + " " + NameOf(U(call->mPersonInfo.Get())));
                Log("detached " + B(call.Detach(&world.window)));
                SetPerson(call, &world.sim);
                gLogReleases = true;
            });
    }
}

DIFF_TEST(TSWinProcSimBioPopup_Show, 0x780682) // and 0x78097a
{
    PanelStands stands;
    PopupStands popups;
    const std::pair<const char *, BiographyTweak> variants[] = {
        {"as it is", [](BiographyWorld &) {}},
        {"no biography", [](BiographyWorld &w) { w.sim.biography.clear(); }},
        {"blank biography", [](BiographyWorld &w) { w.sim.biography = " \t "; }},
        {"a new line", [](BiographyWorld &w) { w.sim.biography = " \t \n"; }}, // stays
        {"a pet's",
         [](BiographyWorld &w) {
             w.sim.biography.clear();
             w.sim.body = 2;
         }},
        {"no body",
         [](BiographyWorld &w) {
             w.sim.biography.clear();
             w.sim.body = 0;
         }},
        {"no title", [](BiographyWorld &w) { w.Remove(w.window, 0xa1); }},
        {"no text", [](BiographyWorld &w) { w.Remove(w.window, 0xa2); }},
        {"no window manager", [](BiographyWorld &w) { w.window.On<6, 0>([](const uint32_t *) { return 0u; }); }},
    };
    for (const auto &[what, tweak] : variants) {
        Run<Biography, BiographyWorld>(ctx, what, "prompt", tweak, [](BiographyCalls &call, BiographyWorld &world) {
            SetPerson(call, &world.sim);
            call.Slot<void>(26); // without a window
            call.Attach(&world.window);
            call.Slot<void>(26);
            Log("prompt " + N(world.window.Find(0xa2, false) ? call->mShowsPrompt : -1));
            call.Slot<void>(27);
            call.Slot<void>(26); // without a person's data
        });
    }
}

DIFF_TEST(TSWinProcSimBioPopup_Edit, 0x780554)
{
    PanelStands stands;
    PopupStands popups;
    struct Case {
        const char *what;
        bool prompt, person, catalog, toolbar;
    };
    for (const Case &c : {Case{"text", false, true, true, true}, Case{"prompt", true, true, true, true},
                          Case{"nobody", false, false, true, true}, Case{"no catalog", false, true, false, true},
                          Case{"no toolbar", false, true, true, false}}) {
        Run<Biography, BiographyWorld>(
            ctx, c.what, "answer",
            [&c](BiographyWorld &w) {
                if (!c.toolbar) w.RemoveToolbar();
            },
            [&c](BiographyCalls &call, BiographyWorld &world) {
                if (!c.catalog) world.sim.catalogObj = nullptr;
                if (c.person) SetPerson(call, &world.sim);
                call->mShowsPrompt = c.prompt;
                world.edit->text.FromChar("  new text\n ");
                for (const uint32_t id : {0x9b1552d8u, 0x9b1552d9u, 0x9b1552dau, 0x9b1552d8u, 0x9b1552dau, 3u}) {
                    for (Obj *const edit : {static_cast<Obj *>(nullptr), static_cast<Obj *>(world.edit)}) {
                        Log(X(id) + " answer " + B(call.Send(3, &world.window, Message(id, U(edit)))) + ", prompt " +
                            N(call->mShowsPrompt));
                    }
                }
            });
    }
}

// ---- the reputation --------------------------------------------------------------------------------------------------

namespace {

struct ReputationWorld : PanelWorld {
    explicit ReputationWorld(difftest::Context &ctx) : PanelWorld(ctx)
    {
        for (uint32_t id : {0xa1u, 0xa3u, 0xa004u, 0xa006u}) AddControl<TextControl>(window, "text" + X(id), id);
        AddWin(window, "good", 0x1001);
        AddWin(window, "bad", 0x1002);
        Text_(kTextGroup, 0x333, 1, "first");
        Text_(kTextGroup, 0x333, 2, "second");
        Text_(kTextGroup, 0x333, 3, "%s is seen as");
        for (uint16_t i = 0; i < 11; ++i)
            Text_(kTextGroup, 0x333, static_cast<uint16_t>(4 + i), "level" + N(i) + "|" + N(20 * i - 100));
    }
};
using ReputationCalls = Calls<Reputation>;
using ReputationTweak = std::function<void(ReputationWorld &)>;
const ReputationTweak kGoodAndBad = [](ReputationWorld &) {};

void LogReputation(ReputationCalls &call)
{
    Log("good " + NameOf(U(call->mGoodBar.Get())) + ", bad " + NameOf(U(call->mBadBar.Get())) + ", person " +
        NameOf(U(call->mPerson.Get())) + " " + NameOf(U(call->mPersonInfo.Get())));
}

} // namespace

DIFF_TEST(TSWinProcReputationDialog_Lifetime, 0x7809b2) // and 0x780a40, 0x780ade, 0x780b4f, 0x781017, 0x7811d3, 0x780b36,
                                                        // 0x780b3c, 0x780ba2
{
    PanelStands stands;
    PopupStands popups;
    CheckConstructor<Reputation>(ctx, 0x7809b2, 0x780a40, {0x18, 0x1c, 0x20, 0x24, 0x50, 0x7c, 0x80, 0x84, 0x88, 0x98});
    CheckDeleting<Reputation>(ctx, 5, [](Reputation &popup) { popup.mWindowMessages.mIds.insert(5); });
    CheckRelease<Reputation>(ctx);
    CheckInterfaces<Reputation>(ctx, {0x74cee93bu, 0xacc9d81cu, 1u, 0x22e85d8eu, 0u, 0xcce9b53fu});
    const std::pair<const char *, ReputationTweak> variants[] = {
        {"as it is", kGoodAndBad},
        {"refused by the base", [](ReputationWorld &w) { w.popupAttaches = false; }},
        {"no good bar", [](ReputationWorld &w) { w.Remove(w.window, 0x1001); }},
        {"no bad bar", [](ReputationWorld &w) { w.Remove(w.window, 0x1002); }},
        {"no class", [](ReputationWorld &w) { w.noClass.insert(0x4bdf049e); }},
        {"a bar refuses", [](ReputationWorld &w) { w.refusing = {0}; }},
    };
    for (const auto &[what, tweak] : variants) {
        Run<Reputation, ReputationWorld>(ctx, what, "attached", tweak, [](ReputationCalls &call, ReputationWorld &world) {
            for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
            Log("script " + X(call.Slot<uint32_t>(25)) + ", popup +" + X(call.Face<uint32_t>(0x90, 3) - U(call.subject.get())));
            Log("attached " + B(call.Attach(&world.window)));
            LogReputation(call);
            for (Sim *const sim : {&world.sim, static_cast<Sim *>(nullptr), &world.otherSim}) {
                call.Face<void>(0x90, 4, static_cast<void *>(sim));
                LogReputation(call);
            }
            call.Slot<void>(27);
            LogReputation(call);
            gLogReleases = true;
            Log("detached " + B(call.Detach(&world.window)));
            gLogReleases = false;
            LogReputation(call);
            call.Attach(&world.window);
            call.Face<void>(0x90, 4, static_cast<void *>(&world.sim));
            gLogReleases = true;
        });
    }
    Run<Reputation, ReputationWorld>(ctx, "no window", "attached", kGoodAndBad, [](ReputationCalls &call, ReputationWorld &) {
        Log("attached " + B(call.Attach(nullptr)));
        LogReputation(call);
    });
}

DIFF_TEST(TSWinProcReputationDialog_Update, 0x780bda) // and 0x780b00, 0x780b4a
{
    PanelStands stands;
    PopupStands popups;
    const std::pair<const char *, ReputationTweak> variants[] = {
        {"as it is", kGoodAndBad},
        {"no texts",
         [](ReputationWorld &w) {
             for (const uint32_t id : {0xa1u, 0xa3u, 0xa004u, 0xa006u}) w.Remove(w.window, id);
         }},
        {"no good bar", [](ReputationWorld &w) { w.Remove(w.window, 0x1001); }},
        {"no bad bar", [](ReputationWorld &w) { w.Remove(w.window, 0x1002); }},
        {"no window manager", [](ReputationWorld &w) { w.window.On<6, 0>([](const uint32_t *) { return 0u; }); }},
        // Levels in another order: which of those that fit is shown.
        {"other levels",
         [](ReputationWorld &w) {
             for (uint16_t i = 0; i < 11; ++i)
                 w.Text_(kTextGroup, 0x333, static_cast<uint16_t>(4 + i), "a word|" + N(-1 - 9 * ((i * 7) % 11)));
         }},
    };
    std::vector<int32_t> reputations;
    for (int32_t level = -120; level <= 120; level += 20)
        for (const int32_t by : {-1, 0, 1, 9}) reputations.push_back(level + by);
    for (const auto &[what, tweak] : variants) {
        Run<Reputation, ReputationWorld>(
            ctx, what, "answer", tweak, [&reputations](ReputationCalls &call, ReputationWorld &world) {
                call.Face<void>(0x90, 4, static_cast<void *>(&world.sim));
                call.Slot<void>(26); // without a window
                call.Attach(&world.window);
                for (const int32_t reputation : reputations) {
                    world.sim.data[0xe4] = static_cast<uint16_t>(reputation);
                    Log("reputation " + N(reputation));
                    call.Slot<void>(26);
                }
                call.Rva<void>(0x780bda); // the member itself: the slot is a jump to it
                for (const uint32_t id : {0xd566030au, 0xd566030bu, 3u}) {
                    for (const uint32_t shown : {1u, 0u}) {
                        world.window.flags = shown;
                        Log(X(id) + " answer " + B(call.Send(3, &world.window, Message(id))));
                    }
                }
                call.Slot<void>(27);
                call.Rva<void>(0x780bda); // without a person's data
            });
    }
}
