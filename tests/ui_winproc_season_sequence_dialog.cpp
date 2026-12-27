// Differential tests for cTSWinProcSeasonSequenceUIDialog (lane 261225zl; src/ui/cTSWinProcSeasonSequenceUIDialog.h):
// every slot of its own on every face, the constructor, the destructors and the functions without a slot; and for the two
// it calls first of its base and of its buttons, cTSWinProcBaseDialog::SetChildEnabled (0x7b24b0) and
// cTSUISeasonMultiButton::AttachRange (0x7dc8df). The rest of those classes is ours on both sides' windows.
// tests/ui_sim_dialog_fx.h says how a case runs.
//
// Narrowings: getters are not logged, so neither their number nor their order is compared.
// Precondition (0x7d8190 reads through it unchecked at 0x7d81fa, 0x7d84a4 at 0x7d84ba): the windows of the four choices.
// The window comes to the dialog only when they are there (0x7d8517 fails without one).

#include "ui_nhood_lot_fx.h"

#include "hook/hooks.h"
#include "ui/cTSWinProcSeasonSequenceUIDialog.h"

#include <memory>
#include <random>

namespace season_dialog_test {

using namespace nhoodlot;
using Dialog = cTSWinProcSeasonSequenceUIDialog;
using A = cTSWinProcSeasonSequenceUIDialogAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSeasonSequenceUIDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcSeasonSequenceUIDialog+14", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcSeasonSequenceUIDialog+18", Dialog::kOriginalMenuVTable, &Dialog::OwnMenuVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x7d8448, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x7d809f, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x7d8517, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x7d8687, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x7b2630, 0, 13, nullptr}; // cTSWinProcBaseDialog's
const Entry kGetScriptInstance{0x7d818a, 0, 25, Code(&A::GetScriptInstance)};
const Entry kOnCommandId{0x7d8261, 0, 26, Code(&A::OnCommandId)};
const Entry kOnCommandA{0x7d8291, 0, 27, Code(&A::OnCommandA)};
const Entry kInit{0x7d8256, 0x18, 3, Code(&A::Init)};
const Entry kShow{0x7d84fc, 0x18, 4, Code(&A::Show)};
const Entry kGetWindow{0x7d8120, 0x18, 5, nullptr}; // 4 bytes
const Entry kShowStoredOrder{0x7d8190, 0, -1, MemberAddress<&Dialog::ShowStoredOrder>()};
const Entry kSetSeason{0x7d84cd, 0, -1, MemberAddress<&Dialog::SetSeason>()};
const Entry kShowChoice{0x7d84a4, 0, -1, MemberAddress<&Dialog::ShowChoice>()};
const Entry kOnPlaceButton{0x7d838e, 0, -1, MemberAddress<&Dialog::OnPlaceButton>()};
const Entry kOnChoiceButton{0x7d8320, 0, -1, MemberAddress<&Dialog::OnChoiceButton>()};
const Entry kPlaceOfButton{0x7d8124, 0, -1, MemberAddress<&Dialog::PlaceOfButton>()};
const Entry kSeasonOfButton{0x7d8154, 0, -1, MemberAddress<&Dialog::SeasonOfButton>()};
const Entry kSetChildEnabled{0x7b24b0, 0, -1, MemberAddress<&cTSWinProcBaseDialog::SetChildEnabled>()};

struct DialogScene : LotScene {
    Dialog *d = nullptr;
    std::unique_ptr<OnOffButton> buttons[4][4]; // by place and season
    std::unique_ptr<FullWindow> places[4], choices[4];
    uint32_t order[4] = {1, 2, 3, 0};

    DialogScene(difftest::Context &context, int whichSide, bool directRoute) : LotScene(context, whichSide, directRoute)
    {
        for (uint32_t place = 0; place < 4; ++place) {
            const std::string at = N(int32_t(place));
            places[place] = std::make_unique<FullWindow>("place" + at, 0x40000 + (1 << place));
            choices[place] = std::make_unique<FullWindow>("choice" + at, 0x80000 + (1 << place));
            for (FullWindow *const w : {places[place].get(), choices[place].get()}) {
                Know(*w);
                window.children[w->id] = w;
            }
            for (uint32_t season = 0; season < 4; ++season) {
                const uint32_t id = 0x10000 + (1u << (4 * place + season));
                auto &button = buttons[place][season];
                button = std::make_unique<OnOffButton>("b" + at + N(int32_t(season)), id);
                Know(*button);
                Know(button->window);
                places[place]->directParts[{id, cIGZWinBtn::kIID}] = button.get();
            }
        }
        info.Do(29, 1, [this](const uint32_t *a) { return a[0] < 4 ? order[a[0]] : 0xbad; });
        info.Say(30, "SetSlotValue", "dd");
    }
    void Make()
    {
        Build(Dialog::kSize, 0x7d7fb6, cTSWinProcSeasonSequenceUIDialog_Constructor, "dialog", {0x14, 0x18});
        d = static_cast<Dialog *>(static_cast<cTSWinProcBaseUIDialog *>(object));
    }
    void MakeLoaded()
    {
        Make();
        CallSlotBool("load", kInit, 0u, 7u, 7u);
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    std::string Running() override { return "running " + N(d->mIsRunning); }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window " + Tag(d->mWindow.mObject) + " controls " + Tag(d->mControls.Get()) + " " + Running());
        for (int place = 0; place < 4; ++place) {
            std::string line = at + "place " + N(place) + ":";
            for (const auto &button : d->mPlaceButtons[place].mButtons) line += " " + Tag(button.Get());
            line += " on";
            for (const auto &button : buttons[place]) line += " " + N(button->isOn) + N(button->window.shown.isShown);
            Log(line + ", choice " + Tag(d->mChoiceWindows[place].Get()) + N(choices[place]->shown.isShown));
        }
    }
};

DIFF_TEST(SeasonSequence_Lifetime, 0x7d7fb6)
{
    LotStands stands;
    Both<DialogScene>(ctx, "constructed", [&](DialogScene &s) {
        s.Make();
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        for (const auto &[face, table] : {std::pair{0, Dialog::kOriginalVTable}, {0x14, Dialog::kOriginalFaceVTable},
                                          {0x18, Dialog::kOriginalMenuVTable}})
            Log("table " + N(face) + " " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, face), side, table)));
        for (const auto &buttons : s.d->mPlaceButtons)
            Log("buttons' table " + N(vtpair::IsTableOf(vtpair::WordAt(&buttons, 0), side, cTSUISeasonMultiButton::kOriginalVTable)));
        Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(0x18), 5)));
        Log("script " + Hex(s.Call<uint32_t>(kGetScriptInstance)));
        Log("face counts " + N(int32_t(cc_test::CallSlot<uint32_t>(s.Face(0x14), 1))) + N(int32_t(cc_test::CallSlot<uint32_t>(s.Face(0x18), 1))));
        Log("face counts " + N(int32_t(cc_test::CallSlot<uint32_t>(s.Face(0x14), 2))) + N(int32_t(cc_test::CallSlot<uint32_t>(s.Face(0x18), 1))));
        cc_test::CallSlot<uint32_t>(s.Face(0x18), 2);
    });
    DestroyedEitherWay<DialogScene>(ctx, 0x7d8033, cTSWinProcSeasonSequenceUIDialog_Destructor, kDeletingDestructor,
                                    [](DialogScene &s) {
                                        s.Make();
                                        for (int place = 0; place < 4; ++place)
                                            s.choices[place]->HandOut(U(&s.d->mChoiceWindows[place]));
                                        s.window.HandOut(U(&s.d->mWindow));
                                        s.controls.HandOut(U(&s.d->mControls));
                                    });
}

DIFF_TEST(SeasonSequence_QueryInterface, 0x7d8448)
{
    LotStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSWinProcSeasonSequenceUIDialog::kIID,
                               cITSWinProcNeighborhoodMainMenu::kIID, 0xdeadbeefu}) {
        for (const int face : {0, 0x14, 0x18}) {
            Both<DialogScene>(ctx, "iid " + Hex(iid) + " face " + N(face), [&](DialogScene &s) {
                s.Make();
                void *out = &s;
                const bool found = face == 0 ? s.Call<bool>(kQueryInterface, iid, &out)
                                             : cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                Log("found " + N(found) + (out == &s ? " untouched" : " " + Tag(out)));
                Log("no out " + N(s.Call<bool>(kQueryInterface, iid, static_cast<void **>(nullptr))));
            });
        }
    }
}

DIFF_TEST(SeasonSequence_Load, 0x7d8517)
{
    LotStands stands;
    const auto load = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.Make();
            for (auto &place : s.buttons)
                for (auto &button : place) button->isOn = button->window.shown.isShown = true;
            for (auto &choice : s.choices) choice->shown.isShown = true;
            prepare(s);
            s.CallBool("load", kInit, 0u, 0u, 0u);
            s.Dump("loaded");
            Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(0x18), 5)));
        });
    };
    load("loaded", [](DialogScene &) {});
    load("the script does not load", [](DialogScene &s) { s.scriptLoads = false; });
    load("no window in the script", [](DialogScene &s) { s.scriptHasWindow = false; });
    load("no neighbourhood", [](DialogScene &s) { s.hasNeighborhood = false; });
    load("no info", [](DialogScene &s) { s.hasInfo = false; });
    for (const uint32_t id : {0x40001u, 0x40004u, 0x40008u, 0x80001u, 0x80002u, 0x80008u})
        load("without " + Hex(id), [id](DialogScene &s) { s.window.children.erase(id); });
    load("a place without its last season", [](DialogScene &s) {
        s.places[2]->directParts.erase({0x10800, cIGZWinBtn::kIID});
    });
    for (int32_t place = 0; place < 4; ++place)
        load("an unknown season, " + N(place), [place](DialogScene &s) { s.order[place] = 4; });
    // Straight to slot 6, without a window; and slot 7.
    Both<DialogScene>(ctx, "taken and let go", [&](DialogScene &s) {
        s.Make();
        WindowMessage message = Message(5);
        s.CallBool("take nothing", kOnGenMessage5, static_cast<void *>(nullptr), &message);
        s.CallBool("take", kOnGenMessage5, s.window.get(), &message);
        s.Dump("taken");
        s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        s.Dump("let go");
        s.CallBool("take again", kOnGenMessage5, s.window.get(), &message);
    });
}

DIFF_TEST(SeasonSequence_Show, 0x7d84fc)
{
    LotStands stands;
    const auto show = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.MakeLoaded();
            s.buttons[1][2]->isOn = true;
            s.choices[1]->shown.isShown = true;
            s.order[0] = 3;
            prepare(s);
            s.CallVoid("show", kShow, true, false);
            s.Dump("shown");
        });
    };
    show("shown", [](DialogScene &) {});
    show("accepted meanwhile", [](DialogScene &s) {
        s.whileModal = [&s] { s.CallVirtual("accept", kOnCommandId, 0x11111111u); };
    });
    show("without a neighbourhood", [](DialogScene &s) { s.hasNeighborhood = false; });
    show("no window manager", [](DialogScene &s) { s.services.clear(); });
}

// The helpers on their own.
DIFF_TEST(SeasonSequence_Helpers, 0x7d8190)
{
    LotStands stands;
    for (const int has : {0, 1, 2}) {
        Both<DialogScene>(ctx, "current neighbourhood " + N(has), [&](DialogScene &s) {
            s.Make();
            s.hasNeighborhood = has != 0;
            s.hasInfo = has == 2;
            const auto current = s.side == 0 ? ctx.Original<cITSNeighborhoodInfo *(__cdecl *)()>(0x7d80be)
                                             : &Dialog::CurrentNeighborhood;
            Log("info " + Tag(static_cast<void *>(current())));
        });
    }
    for (const uint32_t bad : {0u, 1u, 2u, 3u, 4u}) {
        Both<DialogScene>(ctx, "the stored order, bad " + N(int32_t(bad)), [&](DialogScene &s) {
            s.MakeLoaded();
            for (uint32_t place = 0; place < 4; ++place) s.order[place] = place == bad ? 9 : 3 - place;
            s.CallBool("show the order", kShowStoredOrder);
            s.Dump("shown");
        });
    }
    for (const uint32_t place : {0u, 1u, 3u, 4u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
        for (const uint32_t season : {0u, 2u, 3u, 4u, 0xffffffffu}) {
            Both<DialogScene>(ctx, "place " + Hex(place) + " season " + Hex(season), [&](DialogScene &s) {
                s.MakeLoaded();
                s.CallBool("set", kSetSeason, place, season);
                s.CallBool("open", kShowChoice, place, true);
                s.Dump("open");
                s.CallBool("close", kShowChoice, place, false);
            });
        }
    }
    for (const bool answer : {false, true}) {
        for (const bool loaded : {false, true}) {
            Both<DialogScene>(ctx, "enable, answer " + N(answer) + " loaded " + N(loaded), [&](DialogScene &s) {
                if (loaded) s.MakeLoaded();
                else s.Make();
                s.childAnswer = answer;
                s.CallBool("enable", kSetChildEnabled, 0x1234u, true);
                s.CallBool("disable", kSetChildEnabled, 0x4321u, false);
            });
        }
    }
}

DIFF_TEST(SeasonSequence_ButtonIds, 0x7d8124)
{
    LotStands stands;
    std::vector<uint32_t> ids{0, 0x10000, 0x20000, 0xffffffff, 0xffff0000, 0x11, 0x8001, 0x8800, 0x4400, 0x2140};
    for (int bit = 0; bit < 32; ++bit) ids.push_back(1u << bit);
    std::mt19937 rng(7);
    for (int i = 0; i < 40; ++i) ids.push_back(rng() & rng() & rng());
    Both<DialogScene>(ctx, "ids", [&](DialogScene &s) {
        s.Make();
        for (const uint32_t id : ids)
            Log(Hex(id) + ": place " + N(int32_t(s.Call<uint32_t>(kPlaceOfButton, id))) + " season " +
                N(int32_t(s.Call<uint32_t>(kSeasonOfButton, id))));
    });
}

// cTSUISeasonMultiButton::AttachRange on buttons of its own.
DIFF_TEST(SeasonSequence_AttachRange, 0x7dc8df)
{
    LotStands stands;
    using Fn = int32_t(__thiscall *)(cTSUISeasonMultiButton *, void *, uint32_t, uint32_t, uint32_t);
    for (const uint32_t shown : {0u, 0x10002u}) {
        for (const bool hasWindow : {false, true}) {
            Both<DialogScene>(ctx, "shown " + Hex(shown) + " window " + N(hasWindow), [&](DialogScene &s) {
                s.Make();
                const Fn attach = s.side == 0 ? ctx.Original<Fn>(0x7dc8df)
                                              : reinterpret_cast<Fn>(MemberAddress<&cTSUISeasonMultiButton::AttachRange>());
                cTSUISeasonMultiButton buttons;
                Log("found " + N(attach(&buttons, hasWindow ? s.places[0]->get() : nullptr, 0x10002, 0x10004, shown)));
                for (const auto &button : buttons.mButtons) Log(Tag(button.Get()));
            });
        }
    }
}

// Every button in every state, through the command (slot 13), slot 26 and the functions behind it.
DIFF_TEST(SeasonSequence_Buttons, 0x7d8261)
{
    LotStands stands;
    const auto press = [&](const std::string &what, std::function<void(DialogScene &)> prepare, const Entry &entry, uint32_t id) {
        Both<DialogScene>(ctx, what + ", id " + Hex(id), [&](DialogScene &s) {
            s.MakeLoaded();
            prepare(s);
            s.CallBool("press", entry, id);
            s.Dump("pressed");
        });
    };
    std::vector<uint32_t> ids{0, 0x10000, 0x20000, 0x30001, 0x11111111, 0x22222222, 0x33333333, 0x18421, 0x28421};
    for (uint32_t place = 0; place < 4; ++place)
        for (const uint32_t season : {0u, 1u, 3u})
            for (const uint32_t kind : {0x10000u, 0x20000u}) ids.push_back(kind + (1u << (4 * place + season)));
    for (const uint32_t id : ids) {
        const uint32_t place = (id & 0xf) ? 0 : (id & 0xf0) ? 1 : (id & 0xf00) ? 2 : 3;
        const auto on = [place](DialogScene &s) { s.buttons[place][s.order[place]]->isOn = true; };
        press("off", [](DialogScene &) {}, kOnCommandId, id);
        press("on", on, kOnCommandId, id);
        press("another open", [&](DialogScene &s) {
            on(s);
            const int other = (place + 1) % 4;
            s.buttons[other][s.order[other]]->isOn = true;
            s.choices[other]->shown.isShown = true;
        }, kOnCommandId, id);
        press("nothing shown at the place", [&](DialogScene &s) {
            on(s);
            for (auto &button : s.buttons[place]) button->window.shown.isShown = false;
        }, kOnCommandId, id);
        press("nothing shown at another", [&](DialogScene &s) {
            on(s);
            for (auto &button : s.buttons[(place + 3) % 4]) button->window.shown.isShown = false;
        }, kOnCommandId, id);
        press("not enabled", [&](DialogScene &s) { s.childAnswer = false; }, kOnCommandId, id);
        press("place button", on, kOnPlaceButton, id);
        press("choice button", on, kOnChoiceButton, id);
    }
    for (const uint32_t command : {0x287259f6u, 0x287259f7u}) {
        Both<DialogScene>(ctx, "command " + Hex(command), [&](DialogScene &s) {
            s.MakeLoaded();
            WindowMessage message = Message(3, command, 0x10001);
            s.CallSlotBool("command", kOnCommand, s.window.get(), &message);
        });
    }
}

DIFF_TEST(SeasonSequence_Accept, 0x7d8291)
{
    LotStands stands;
    const auto accept = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.MakeLoaded();
            prepare(s);
            s.CallBool("accept", kOnCommandA);
        });
    };
    accept("accepted", [](DialogScene &) {});
    accept("a season not known", [](DialogScene &s) { for (auto &b : s.buttons[2]) b->window.shown.isShown = false; });
    accept("no neighbourhood", [](DialogScene &s) { s.hasNeighborhood = false; });
    accept("no info", [](DialogScene &s) { s.hasInfo = false; });
}

// Random presses on one dialog, as the game sends them: a place's button is on when it is pressed.
DIFF_TEST(SeasonSequence_Sequences, 0x7d838e)
{
    LotStands stands;
    uint32_t chosen = 0;
    for (const uint32_t seed : fuzz::Seeds(20)) {
        Both<DialogScene>(ctx, "seed " + N(int32_t(seed)), [&](DialogScene &s) {
            std::mt19937 rng(seed);
            s.MakeLoaded();
            for (int i = 0; i < 10; ++i) {
                const uint32_t place = rng() % 4, season = rng() % 4;
                if (rng() % 2 == 0) {
                    for (auto &button : s.buttons[place])
                        if (button->window.shown.isShown) button->isOn = !button->isOn;
                    s.CallSlotBool("place", kOnCommandId, 0x10000u + (1u << (4 * place)));
                } else {
                    s.CallSlotBool("season", kOnCommandId, 0x20000u + (1u << (4 * place + season)));
                    ++chosen;
                }
            }
            s.CallSlotBool("accept", kOnCommandA);
        });
    }
    fuzz::RequireOccurred(ctx, "a season was chosen", chosen);
}

} // namespace season_dialog_test
