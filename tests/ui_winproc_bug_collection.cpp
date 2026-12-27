// Differential tests for cTSWinProcBugCollection (src/ui/cTSWinProcBugCollection.h), in the world of
// tests/ui_winproc_standalone_dialogs_fx.h.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. Their
//     answers show in what the code does.
//   - 0x715e7c (a click on a page button) and 0x715994 (attached): which of the two page buttons is enabled or disabled first
//     is not compared, as it differs from page to page (0x715f29 has the previous one first, 0x715f5c the next one, 0x715b67
//     the previous one); how both are after each step is.
//   - 0x715994 without the script's own controls, whose null 0x715b33 follows.
// testselect: src/ui/StandaloneDialogParts.size.cpp, src/ui/StandaloneDialogParts.h
#include "ui_winproc_standalone_dialogs_fx.h"

#include "ui/cTSWinProcBugCollection.h"

using namespace alonefx;
using Bugs = cTSWinProcBugCollection;

namespace vacdlg {
inline const ClassFacts kBugCollectionFacts{0x5c, 0x715271, 0x7152e5, {}};
template <> inline const ClassFacts &FactsOf<Bugs>() { return kBugCollectionFacts; }
} // namespace vacdlg

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcBugCollection+0", Bugs::kOriginalVTable, &Bugs::OwnVTable},
    {"cTSWinProcBugCollection+8", Bugs::kOriginalFaceVTable, &Bugs::OwnFaceVTable},
    {"cTSWinProcBugCollection+12", Bugs::kOriginalObjectDialogVTable, &Bugs::OwnObjectDialogVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFirstWord = 0xe2, kSecondWord = 0xe3; // of the person data

struct BugWorld : DialogWorld {
    Win inner{"inner", 5}, pages[3] = {{"page0", 0xa001}, {"page1", 0xa002}, {"page2", 0xa003}},
                           countBar{"countBar", Bugs::kCountBar};
    Button accept{"accept", Bugs::kAcceptButton}, previous{"previous", Bugs::kPreviousButton},
        next{"next", Bugs::kNextButton};
    TextControl nameText{"nameText", Bugs::kNameText}, countText{"countText", Bugs::kCountText};
    Sim *al;

    explicit BugWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        difftest::NotCounted quiet;
        scripts[Bugs::kScript] = &dialog;
        Place(inner, dialog); // the controls are found at any depth
        for (Win &page : pages) {
            Place(page, inner);
            page.On<24, 1>([&page](const uint32_t *a) { return page.Find(a[0], false) != nullptr; });
        }
        Place(countBar, inner);
        for (Control *control : std::initializer_list<Control *>{&accept, &previous, &next, &nameText, &countText})
            Place(*control, inner);
        for (Win *button : {&previous.window, &next.window})
            button->On<83, 2>([button](const uint32_t *a) {
                button->flags = (a[1] & 0xff) != 0 ? button->flags | a[0] : button->flags & ~a[0];
                return 1u;
            });
        // Bugs 0 to 11, 12 to 20 and the rest, each with its empty place and its picture.
        for (int32_t bug = 0; bug < Bugs::kBugCount; ++bug) {
            Win &page = pages[bug < 12 ? 0 : bug < 21 ? 1 : 2];
            Place(Make<Button>("place" + N(bug), 2 * bug + 1), page);
            Place(Make<Button>("picture" + N(bug), 2 * bug + 2), page);
        }
        Text_(kDialogTexts, 0xc0, 1, "%d of %d");
        Text_(kDialogTexts, 0xc0, 2, "The bugs of %s");
        al = &AddSim(11, "Al", "Dee");
        al->onLot = true;
        arguments = {{0, 11}, {1, 99}};
        SetBugs(0x1234, 0xabcd);
    }
    void SetBugs(uint16_t first, uint16_t second)
    {
        al->personData = {{kFirstWord, first}, {kSecondWord, second}};
        al->neighbor.attributes = {{kFirstWord, static_cast<uint16_t>(~first)}, {kSecondWord, static_cast<uint16_t>(~second)}};
    }
};

void LogState(Subject<Bugs> &bugs)
{
    std::string line = StateOf(bugs) + ", found " + N(bugs->mFoundCount) + ", neighbor " + N(bugs->mNeighborId) + ", bits " +
                       X(bugs->mFoundBits[0]) + " " + X(bugs->mFoundBits[1]) + ", target " + NameOf(U(bugs->mTarget)) +
                       ", bar " + N(static_cast<bool>(bugs->mCountBar)) + ", pages";
    for (const auto &page : bugs->mPages) line += " " + NameOf(U(page.Get()));
    Log(line);
}
void Bind(Subject<Bugs> &bugs, Obj *target, Obj *frame)
{
    bugs.CallFace<void>(kObjectFace, 5, target);
    bugs->mState = 0x33;
    bugs.CallFace<void>(kObjectFace, 6, frame, nullptr);
    LogState(bugs);
}

void LogPageButtons(BugWorld &world)
{
    Log("previous " + X(world.previous.window.flags) + ", next " + X(world.next.window.flags));
}

template <class Scenario>
void CompareBugs(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(BugWorld &)> &tweak, Scenario scenario)
{
    CompareBoth<Bugs, BugWorld>(ctx, what, expected, tweak, scenario);
}

} // namespace

DIFF_TEST(TSWinProcBugCollection_Lifetime, 0x71544c) // and 0x715271, 0x7152e5, 0x7153ed, 0x7155fb
{
    BusinessStands stands;
    CheckNew(ctx, "BugCollection", 0x71544c, &Bugs::Create, 8, false,
             {cITSObjectDialog::kIID, cITSWinProcBugCollection::kIID, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Bugs>(ctx, "BugCollection");
    CheckLifetime<Bugs>(
        ctx, "BugCollection",
        [](Bugs &bugs, BusinessWorld &world) {
            Fill(world, bugs.mWindow, "window");
            Fill(world, bugs.mAcceptBtn, "accept");
            Fill(world, bugs.mPreviousBtn, "previous");
            Fill(world, bugs.mNextBtn, "next");
            Fill(world, bugs.mNameText, "name");
            Fill(world, bugs.mCountText, "count");
            Fill(world, bugs.mUnidentified28, "unidentified");
            Fill(world, bugs.mCountBar, "bar");
            for (auto &page : bugs.mPages) Fill(world, page, ("page" + N(static_cast<int32_t>(&page - bugs.mPages))).c_str());
        },
        [](const Bugs &bugs) { Log("script " + X(bugs.mScriptInstance) + ", showing " + N(bugs.mShowing)); });
}

DIFF_TEST(TSWinProcBugCollection_Bind, 0x715674)
{
    BusinessStands stands;
    const Variant<BugWorld> variants[] = {
        {"on the lot", kAsItIs<BugWorld>},
        {"away", [](BugWorld &w) { w.al->onLot = false; }},
        {"unknown", [](BugWorld &w) { w.arguments[0] = 0xfff0; }},
        {"without neighbors", [](BugWorld &w) { w.neighborsObj = nullptr; }},
    };
    for (const Variant<BugWorld> &variant : variants)
        CompareBugs(ctx, std::string("bound: ") + variant.name, "target.SetArgument(0,0)", variant.tweak,
                    [](Subject<Bugs> &bugs, BugWorld &world) {
                        bugs->mFoundBits[0] = 0x5151;
                        bugs->mFoundBits[1] = 0x6161;
                        Bind(bugs, &world.target, &world.frame);
                    });
    CompareBugs(ctx, "bound to nothing", "neighbor 0", kAsItIs<BugWorld>, [](Subject<Bugs> &bugs, BugWorld &world) {
        Bind(bugs, nullptr, &world.frame);
        Bind(bugs, &world.target, nullptr);
    });
    CompareBugs(ctx, "bound without objects", "neighbor 0", [](BugWorld &w) { w.objectsObj = nullptr; },
                [](Subject<Bugs> &bugs, BugWorld &world) { Bind(bugs, &world.target, &world.frame); });
    CompareBugs(ctx, "bound without a world", "neighbor 0", [](BugWorld &w) { w.cells.Set(0x10cc288, nullptr); },
                [](Subject<Bugs> &bugs, BugWorld &world) { Bind(bugs, &world.target, &world.frame); });
}

DIFF_TEST(TSWinProcBugCollection_Window, 0x715994) // and 0x71602c, 0x715731
{
    BusinessStands stands;
    const auto open = [](Subject<Bugs> &bugs, BugWorld &world) {
        Bind(bugs, &world.target, &world.frame);
        Attach(bugs, &world.dialog);
        LogState(bugs);
        LogPageButtons(world);
        bugs.Call<void>(30); // the texts once more
        Detach(bugs, world.dialog);
        LogState(bugs);
    };
    const Variant<BugWorld> variants[] = {
        {"as it is", kAsItIs<BugWorld>},
        {"away", [](BugWorld &w) { w.al->onLot = false; }},
        {"unknown", [](BugWorld &w) { w.arguments[0] = 77; }},
        {"without a place for the bar", [](BugWorld &w) { DialogWorld::Remove(w.inner, w.countBar); }},
        {"without the bar's class", [](BugWorld &w) { w.hasBarClass = false; }},
        // A page with only one of a bug's two buttons is not the bug's.
        {"with half a bug on other pages",
         [](BugWorld &w) {
             w.Place(w.Make<Button>("lonePlace", 41u), w.pages[0]);
             w.Place(w.Make<Button>("lonePicture", 42u), w.pages[1]);
             w.Place(w.Make<Button>("lonePicture2", 56u), w.pages[0]);
         }},
    };
    for (const Variant<BugWorld> &variant : variants)
        CompareBugs(ctx, std::string("attached ") + variant.name, "countText.SetCaption(", variant.tweak, open);
    // Each bit alone, so that each has its bug.
    for (int bit = 0; bit < 32; ++bit)
        CompareBugs(ctx, "attached with bit " + N(bit), "countText.SetCaption(" + std::string(bit == 31 || bit == 15 ? "0" : "1"),
                    [bit](BugWorld &w) {
                        w.SetBugs(static_cast<uint16_t>(bit < 16 ? 1 << bit : 0), static_cast<uint16_t>(bit < 16 ? 0 : 1 << (bit - 16)));
                    },
                    open);
    CompareBugs(ctx, "attached to nothing", "attached 0", kAsItIs<BugWorld>, [](Subject<Bugs> &bugs, BugWorld &) {
        Attach(bugs, nullptr);
        LogState(bugs);
    });
}

// 0x715e7c and 0x715420, 0x7155b3, 0x7155d7, 0x71540c, 0x71548f, 0x71565e, 0x715666
DIFF_TEST(TSWinProcBugCollection_Buttons, 0x715e7c)
{
    BusinessStands stands;
    CompareBugs(ctx, "paged", "page2.SetFlag(0x1,1)", kAsItIs<BugWorld>, [](Subject<Bugs> &bugs, BugWorld &world) {
        Attach(bugs, &world.dialog);
        for (uint32_t id : {Bugs::kNextButton, Bugs::kNextButton, Bugs::kNextButton, Bugs::kPreviousButton,
                            Bugs::kPreviousButton, Bugs::kPreviousButton, Bugs::kNextButton, Bugs::kPreviousButton}) {
            Click(bugs, world.dialog, id);
            LogPageButtons(world);
        }
    });
    CompareBugs(ctx, "answered", "winMgr.SendInputEvent(0xf,dialog,1)", kAsItIs<BugWorld>,
                [](Subject<Bugs> &bugs, BugWorld &world) {
                    Click(bugs, world.dialog, Bugs::kAcceptButton); // without a window
                    Log("slot 28: " + N(bugs.Call<bool>(28)));
                    Log(StateOf(bugs));
                    PressKeys(bugs, world.dialog);
                    Attach(bugs, &world.dialog);
                    PressKeys(bugs, world.dialog);
                    Click(bugs, world.dialog, Bugs::kAcceptButton);
                    Click(bugs, world.dialog, Bugs::kAcceptButton + 1);
                    Command(bugs, &world.dialog, 0x5555, Bugs::kAcceptButton);
                    Command(bugs, nullptr, kCommandButtonClick, Bugs::kAcceptButton);
                    WindowMessage message = Message(WindowMessage::kCommand, kCommandButtonClick, Bugs::kAcceptButton);
                    Log("slot 26: " + N(bugs.Call<bool>(26, &world.dialog, &message)));
                });
    CompareBugs(ctx, "object dialog", "accepted: state", kAsItIs<BugWorld>, [](Subject<Bugs> &bugs, BugWorld &world) {
        UseObjectFace(bugs, world, world.dialog);
    });
}

DIFF_TEST(TSWinProcBugCollection_Show, 0x71585e) // and 0x7154e9
{
    BusinessStands stands;
    const auto show = [](Subject<Bugs> &bugs, BugWorld &world) {
        Bind(bugs, &world.target, &world.frame);
        Show(bugs, world, [&] { Click(bugs, world.dialog, Bugs::kAcceptButton); });
        LogState(bugs);
        Show(bugs, world); // not a second time
        LogState(bugs);
    };
    const Variant<BugWorld> variants[] = {
        {"as it is", kAsItIs<BugWorld>},
        {"without a toolbar", [](BugWorld &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"without a main window", [](BugWorld &w) { w.mainWindow = nullptr; }},
        {"without a host", [](BugWorld &w) { w.dialog.parent = nullptr; }},
    };
    for (const Variant<BugWorld> &variant : variants)
        CompareBugs(ctx, std::string("shown ") + variant.name, "winMgr.DoModal(dialog)", variant.tweak, show);
    CompareBugs(ctx, "shown without a window manager", "shown 0", [](BugWorld &w) { w.winMgrService = nullptr; }, show);
    CompareBugs(ctx, "shown without a script", "shown 0", [](BugWorld &w) { w.scriptsLoad = false; }, show);
    CompareBugs(ctx, "shown with a script without windows", "shown 0", [](BugWorld &w) { w.scripts.clear(); }, show);
    CompareBugs(ctx, "closed while it is modal", "winMgr.DoModal(dialog)", kAsItIs<BugWorld>,
                [](Subject<Bugs> &bugs, BugWorld &world) {
                    Show(bugs, world, [&] { CallSlot<bool>(&world.dialog, 5); });
                    LogState(bugs);
                });
    CompareBugs(ctx, "shown in its window", "winMgr.DoModal(dialog)", kAsItIs<BugWorld>,
                [](Subject<Bugs> &bugs, BugWorld &world) {
                    Attach(bugs, &world.dialog);
                    Show(bugs, world);
                });
}
