// Differential tests for three modal dialogs of UI scripts: cTSWinProcModalSelectionDialog (0x14 bytes, vtables 0xde4ca0,
// +8 0xde4d18), cTSWinProcFillDialog (0x58 bytes, 0xded278, +8 0xded304, +0xc 0xded318) and
// cTSWinProcMakeABabyProgressDialog (0x24 bytes, 0xdedef8, +8 0xdedf60, +0xc 0xdedf78). The world is
// tests/ui_winproc_dialogs_d4d_fx.h's.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. Their
//     answers show in what the code does.
//   - 0x6ccbef (Fill's UpdateTexts) writes the two numbers of units with the language manager's formatter itself, and needs a
//     manager (0x6ccd27); ours asks FormatIntegerLocalized, which uses the same one. There is always one here.
//   - 0x6cc8df (Fill's Bind) throws when the frame has no such local (0x6ccab6); the harness cannot catch the game's
//     exceptions, so that is run for ours alone.
// Preconditions (the original reads through these unchecked):
//   - 0x632311 (MoveWindow): a position (0x632322), which 0x6321ec (Choose) hands on.
//   - 0x6cd380 (Fill's OnCommand): a slider when it is told that one moved (0x6cd3a7).
//   - 0x6da7ef (ShowModal): a cursor manager (0x6da9b9).
#include "ui_winproc_dialogs_d4d_fx.h"

#include "gz/cGZScriptableControlSet.h"
#include "ui/cTSWinProcFillDialog.h"
#include "ui/cTSWinProcMakeABabyProgressDialog.h"
#include "ui/cTSWinProcModalSelectionDialog.h"

#include <random>

using namespace vacdlg;
using Choice = cTSWinProcModalSelectionDialog;
using Fill_ = cTSWinProcFillDialog;
using Baby = cTSWinProcMakeABabyProgressDialog;

namespace vacdlg {
// The choice dialog has no destructor of its own: the deleting one runs cRZWinProc4's.
inline const ClassFacts kChoice{Choice::kSize, 0x632018, 0xb6d930, {}};
inline const ClassFacts kFillFacts{Fill_::kSize, 0x6cc500, 0x6cc58b, {}};
inline const ClassFacts kBaby{Baby::kSize, 0x6da64c, 0x6da6a5, {}};
template <> inline const ClassFacts &FactsOf<Choice>() { return kChoice; }
template <> inline const ClassFacts &FactsOf<Fill_>() { return kFillFacts; }
template <> inline const ClassFacts &FactsOf<Baby>() { return kBaby; }
} // namespace vacdlg

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcModalSelectionDialog+0", Choice::kOriginalVTable, &Choice::OwnVTable},
    {"cTSWinProcModalSelectionDialog+8", Choice::kOriginalFaceVTable, &Choice::OwnFaceVTable},
    {"cTSWinProcFillDialog+0", Fill_::kOriginalVTable, &Fill_::OwnVTable},
    {"cTSWinProcFillDialog+8", Fill_::kOriginalFaceVTable, &Fill_::OwnFaceVTable},
    {"cTSWinProcFillDialog+12", Fill_::kOriginalObjectVTable, &Fill_::OwnObjectVTable},
    {"cTSWinProcMakeABabyProgressDialog+0", Baby::kOriginalVTable, &Baby::OwnVTable},
    {"cTSWinProcMakeABabyProgressDialog+8", Baby::kOriginalFaceVTable, &Baby::OwnFaceVTable},
    {"cTSWinProcMakeABabyProgressDialog+12", Baby::kOriginalTargetVTable, &Baby::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

template <class T> bool Send(Subject<T> &subject, Win *window, WindowMessage message, unsigned slot = 13)
{
    const bool handled = subject.template Call<bool>(slot, window, &message);
    const uint32_t what = static_cast<uint32_t>(message.param2); // a slider's is the slider
    Log("message " + X(message.id) + " " + X(message.param1) + " " +
        (message.param1 == cITSWinProcFillBar::kValueChanged ? NameOf(what) : X(what)) + ": " + N(handled));
    return handled;
}

// ---- cTSWinProcModalSelectionDialog ----------------------------------------------------------------------------------

constexpr uint32_t kChoiceScript = 0x4321;
constexpr uint32_t kHitTest = 0xa2bf8ad4;

struct ChoiceWorld : DialogWorld {
    Win host{"host", 2};
    DialogWin dialog{"dialog", 1};
    StyledButton first{"first", 1}, second{"second", 2}, third{"third", 3};
    explicit ChoiceWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        dialog.parent = &host;
        dialog.width = 101;
        dialog.height = 53;
        dialog.children = {&first, &second, &third};
        scripts[kChoiceScript] = &dialog;
        for (const Win *window : std::initializer_list<const Win *>{&host, &dialog}) WatchWindow(*window);
        for (const Control *control : {&first, &second, &third}) WatchControl(*control);
    }
};
using ChoiceSubject = Subject<Choice>;

void LogState(ChoiceSubject &choice) { Log("window " + NameOf(U(choice->mWindow)) + (choice->mBusy ? ", busy" : "")); }

template <class Scenario>
void CompareChoice(difftest::Context &ctx, const std::string &what, const std::string &expected,
                   const std::function<void(ChoiceWorld &)> &tweak, Scenario scenario)
{
    CompareDialog<Choice, ChoiceWorld>(ctx, "ModalSelection: " + what, expected, tweak, scenario);
}

// ---- cTSWinProcFillDialog --------------------------------------------------------------------------------------------

struct FillWorld : DialogWorld {
    Win host{"host", 2};
    DialogWin dialog{"dialog", 1};
    Win units{"units", Fill_::kUnitsText}, unitPrice{"unitPrice", Fill_::kUnitPriceText},
        baseCost{"baseCost", Fill_::kBaseCostText}, unitsCost{"unitsCost", Fill_::kUnitsCostText},
        total{"total", Fill_::kTotalCostText}, stock{"stock", Fill_::kStockText}, sliderHost{"sliderHost", Fill_::kSliderHost},
        stockHost{"stockHost", Fill_::kStockSliderHost}, portraitHost{"portraitHost", Fill_::kPortraitHost};
    CaptionWin simName{"simName", Fill_::kSimNameText, "for %s"};
    StyledButton accept{"accept", Fill_::kAcceptButton}, cancel{"cancel", Fill_::kCancelButton};
    uint8_t operand[16] = {9, 9, 9, 9, 9, 9, 9, 9, 9, Fill_::kFill, 9, 9, 9, 9, 9, 2};

    explicit FillWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        dialog.parent = &host;
        dialog.width = 401;
        dialog.height = 300;
        dialog.children = {&units,     &unitPrice, &baseCost,     &unitsCost, &total,  &stock,
                           &sliderHost, &stockHost, &portraitHost, &simName,   &accept, &cancel};
        for (const uint32_t script : {Fill_::kFillScript, Fill_::kFillForSimScript, Fill_::kFillForSim2Script,
                                      Fill_::kFillWithStockScript})
            scripts[script] = &dialog;
        for (const Win *window : std::initializer_list<const Win *>{&host, &dialog, &units, &unitPrice, &baseCost, &unitsCost,
                                                                    &total, &stock, &sliderHost, &stockHost, &portraitHost,
                                                                    &simName})
            WatchWindow(*window);
        for (const Control *control : {&accept, &cancel}) WatchControl(*control);
        AddSim(11, "Al", "Dee");
        AddSim(-13, "Cy", "Cox");
        locals = {{0, 0x111}, {1, 0x222}, {2, 10}, {3, 120}, {4, 25}, {5, 90}, {6, 55}, {7, 80}, {8, 2}, {9, 0x333}};
        localCount = 9;
        target.On<20, 2>([](const uint32_t *a) {
            return Log("target.SetArgument(" + N(a[0]) + "," + N(static_cast<int16_t>(a[1])) + ")"), 0u;
        });
    }
};
using FillSubject = Subject<Fill_>;

void LogState(FillSubject &fill)
{
    Log("state " + N(static_cast<int32_t>(fill->mState)) + (fill->mShowing ? ", showing" : "") + ", script " +
        X(fill->mScriptId) + ", values " + N(fill->mFirstValue) + ".." + N(fill->mLastValue) + ", price " + N(fill->mPrice) + "/" +
        N(fill->mPriceUnits) + "+" + N(fill->mBaseCost) + ", stock " + N(fill->mStock) + "/" + N(fill->mStockCapacity) +
        ", sim " + N(fill->mNeighborId) + ", target " + NameOf(U(fill->mTarget)) + ", stack " + NameOf(U(fill->mStackObject)));
    Log("window " + NameOf(U(fill->mWindow.Get())) + ", buttons " + NameOf(U(fill->mAcceptButton.Get())) + " " +
        NameOf(U(fill->mCancelButton.Get())) + ", sliders " + NameOf(U(fill->mSlider.Get())) + " " +
        NameOf(U(fill->mStockSlider.Get())));
}

template <class Scenario>
void CompareFill(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(FillWorld &)> &tweak, Scenario scenario)
{
    CompareDialog<Fill_, FillWorld>(ctx, "Fill: " + what, expected, tweak, scenario);
}
const std::function<void(FillWorld &)> kFillAsItIs = [](FillWorld &) {};

void BindFill(FillSubject &fill, FillWorld &world, uint8_t kind)
{
    world.operand[9] = kind;
    fill.CallFace<void>(0xc, 5, &world.target);
    fill.CallFace<void>(0xc, 6, &world.frame, static_cast<const void *>(world.operand));
}
void AttachFill(FillSubject &fill, FillWorld &world)
{
    Log("attached " + N(fill.Call<bool>(6, &world.dialog, nullptr)));
    LogState(fill);
}
void MoveSlider(FillSubject &fill, FillWorld &world, int32_t value)
{
    Log("moved to " + N(value));
    world.MadeSlider(0)->value = value;
    Send(fill, &world.dialog, Message(WindowMessage::kCommand, cITSWinProcFillBar::kValueChanged, U(world.MadeSlider(0))));
}
void ClickFill(FillSubject &fill, FillWorld &world, uint32_t id)
{
    Send(fill, &world.dialog, Message(WindowMessage::kCommand, kCommandButtonClick, id));
    LogState(fill);
}

// ---- cTSWinProcMakeABabyProgressDialog -------------------------------------------------------------------------------

struct BabyWorld : DialogWorld {
    Win host{"host", 2};
    DialogWin dialog{"dialog", 1};
    Win first{"first", Baby::kFirstPicture}, second{"second", Baby::kSecondPicture};
    Control animation{"animation", Baby::kAnimation, 0x4d9ccdad};
    explicit BabyWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        dialog.parent = &host;
        dialog.width = 401;
        dialog.height = 300;
        dialog.children = {&first, &second, &animation};
        animation.On<16, 0>([](const uint32_t *) { return Log("animation.Start"), 0u; });
        scripts[kChoiceScript] = &dialog;
        for (const Win *window : std::initializer_list<const Win *>{&host, &dialog, &first, &second}) WatchWindow(*window);
        WatchControl(animation);
    }
};
using BabySubject = Subject<Baby>;

void LogState(BabySubject &baby)
{
    Log("window " + NameOf(U(baby->mWindow)) + (baby->mFinished ? ", finished" : "") + (baby->mShowing ? ", showing" : "") +
        ", value " + N(static_cast<int32_t>(baby->mValue)) + ", script " + X(baby->mScriptId) + ", controls " +
        NameOf(U(baby->mControls.Get())));
}

template <class Scenario>
void CompareBaby(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(BabyWorld &)> &tweak, Scenario scenario)
{
    CompareDialog<Baby, BabyWorld>(ctx, "MakeABaby: " + what, expected, tweak, scenario);
}

} // namespace

// ---- cTSWinProcModalSelectionDialog ----------------------------------------------------------------------------------

DIFF_TEST(TSWinProcModalSelectionDialog_Lifetime, 0x6320a4) // and 0x632018, 0x632046, 0x6321a7
{
    DialogStands stands;
    CheckCreate(ctx, 0x6320a4, &Choice::Create, 8, {cITSWinProcModalSelectionDialog::kIid, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Choice>(ctx, "ModalSelection");
    CheckLifetime<Choice>(
        ctx, "ModalSelection", [](Choice &, BusinessWorld &) {},
        [](const Choice &choice) { Log("window " + X(U(choice.mWindow)) + " busy " + N(choice.mBusy)); });
}

DIFF_TEST(TSWinProcModalSelectionDialog_Window, 0x6320e7) // and 0x63227a, 0x6322b6
{
    DialogStands stands;
    const auto load = [](ChoiceSubject &choice, ChoiceWorld &world) {
        cIGZScriptableControlSet *controls = nullptr;
        Log("loaded " + N(choice.CallFace<bool>(8, 3, kChoiceScript, &controls)) + " with " + NameOf(U(controls)));
        LogState(choice);
        Log("loaded " + N(choice.CallFace<bool>(8, 3, kChoiceScript, static_cast<cIGZScriptableControlSet **>(nullptr))));
        if (controls) CallSlot<uint32_t>(controls, 2);
        Log("detached " + N(choice.Call<bool>(7, &world.dialog, nullptr)));
        LogState(choice);
        Log("attached to nothing " + N(choice.Call<bool>(6, nullptr, nullptr)));
        LogState(choice);
    };
    for (const Variant<ChoiceWorld> &variant : MissingParts<ChoiceWorld>())
        CompareChoice(ctx, std::string("loaded ") + variant.name, "LoadUIScript(0x4321", variant.tweak, load);
}

DIFF_TEST(TSWinProcModalSelectionDialog_Choose, 0x6321ec) // and 0x632311, 0x6323a3, 0x632393
{
    DialogStands stands;
    const auto choose = [](uint32_t selected, uint32_t count, uint32_t anchor) {
        return [=](ChoiceSubject &choice, ChoiceWorld &world) {
            const cGZPoint position{ -7, 211};
            const auto ask = [&](const char *when) {
                Log(std::string(when) + ": chosen " +
                    N(static_cast<int32_t>(choice.CallFace<uint32_t>(8, 4, selected, count, &position, anchor))));
                LogState(choice);
            };
            ask("without a window");
            // Busy before the buttons change, and no longer when it hides.
            Watch<5, 2>(world.first, [&choice] { LogState(choice); });
            Watch<85, 0>(world.dialog, [&choice] { LogState(choice); });
            choice.Call<bool>(6, &world.dialog, nullptr);
            world.modal = [&] {
                LogState(choice);
                ask("while it is open");
                Send(choice, &world.dialog, Message(WindowMessage::kCommand, kCommandButtonClick, 3));
            };
            ask("asked");
            world.modal = [] {};
            ask("asked again");
        };
    };
    const std::function<void(ChoiceWorld &)> asItIs = [](ChoiceWorld &) {};
    for (uint32_t anchor = 0; anchor < 9; ++anchor)
        CompareChoice(ctx, "anchor " + N(anchor), "asked: chosen 3", asItIs, choose(2, 3, anchor));
    CompareChoice(ctx, "no selection", "third.SetStyle(0x1,0)", asItIs, choose(0, 3, 0));
    CompareChoice(ctx, "more than there are", "second.SetStyle(0x1,0)", asItIs, choose(1, 5, 0));
    CompareChoice(ctx, "no buttons", "asked: chosen 3", asItIs, choose(1, 0, 0));
    // A slot is asked without a window, and an odd size of either sign.
    CompareChoice(ctx, "the parts without a window", "hidden", asItIs, [](ChoiceSubject &choice, ChoiceWorld &world) {
        const cGZPoint position{3, 4};
        for (int round = 0; round < 2; ++round) {
            choice.Call<void>(26, &position, 7u);
            choice.Call<void>(27, 1u, 2u);
            choice.Call<void>(28);
            Log("hidden");
            choice.Call<bool>(6, &world.dialog, nullptr);
        }
    });
    CompareChoice(ctx, "without a window manager", "chosen 0", [](ChoiceWorld &w) { w.winMgrService = nullptr; },
                  [](ChoiceSubject &choice, ChoiceWorld &world) {
                      const cGZPoint position{3, 4};
                      choice.Call<bool>(6, &world.dialog, nullptr);
                      for (int round = 0; round < 2; ++round) {
                          Log("chosen " + N(choice.CallFace<uint32_t>(8, 4, 1u, 3u, &position, 0u)));
                          LogState(choice);
                      }
                  });
}

DIFF_TEST(TSWinProcModalSelectionDialog_Messages, 0x632065) // and 0x6322bf, 0x63229a, 0x5d6cc9
{
    DialogStands stands;
    const std::function<void(ChoiceWorld &)> asItIs = [](ChoiceWorld &) {};
    CompareChoice(ctx, "hit tests", "hit 1", asItIs, [](ChoiceSubject &choice, ChoiceWorld &world) {
        for (const uint32_t flags : {0u, 1u, 3u}) {
            world.dialog.flags = flags;
            bool isHit[4] = {false, false, false, false};
            Send(choice, &world.dialog, Message(kHitTest, 5, 0), 3);
            WindowMessage message = Message(kHitTest, 5, U(isHit));
            Log("answered " + N(choice.Call<bool>(3, &world.dialog, &message)));
            Log("hit " + N(isHit[0]) + N(isHit[1]));
        }
    });
    CompareChoice(ctx, "clicks", "winMgr.SendInputEvent(0xf,dialog,-7)", asItIs, [](ChoiceSubject &choice, ChoiceWorld &world) {
        for (int round = 0; round < 2; ++round) {
            for (const uint32_t button : {3u, 0xfffffff9u}) {
                Send(choice, &world.dialog, Message(WindowMessage::kCommand, kCommandButtonClick, button), 3); // by way of the base
                Send(choice, &world.dialog, Message(WindowMessage::kCommand, kCommandButtonClick + 1, button));
                Send(choice, &world.dialog, Message(WindowMessage::kCommand, kCommandButtonClick, button), 25);
            }
            choice.Call<bool>(6, &world.dialog, nullptr);
        }
    });
    CompareChoice(ctx, "clicks inside and outside", "winMgr.SendInputEvent(0xf,dialog,0)", asItIs,
                  [](ChoiceSubject &choice, ChoiceWorld &world) {
                      Win other("other", 9);
                      const auto press = [&](Win *window, int32_t x, int32_t y) {
                          for (const unsigned slot : {17u, 18u})
                              Log("pressed at " + N(x) + "," + N(y) + ": " + N(choice.Call<bool>(slot, window, x, y, 7u)));
                      };
                      press(&world.dialog, -5, -5); // there is no window to close yet
                      choice.Call<bool>(6, &world.dialog, nullptr);
                      press(nullptr, -5, -5);
                      for (const int32_t x : {-1, 0, 50, 101, 102})
                          for (const int32_t y : {-1, 0, 20, 53, 54}) press(&world.dialog, x, y);
                      press(&other, 101, 20); // the size is the window's that was pressed
                  });
}

// ---- cTSWinProcFillDialog --------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcFillDialog_Lifetime, 0x6cc699) // and 0x6cc500, 0x6cc58b, 0x6cc621, 0x6cc86d
{
    DialogStands stands;
    CheckCreate(ctx, 0x6cc699, &Fill_::Create, 8,
                {cITSObjectDialog::kIID, cITSWinProcFillDialog::kIid, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Fill_>(ctx, "Fill");
    CheckLifetime<Fill_>(
        ctx, "Fill",
        [](Fill_ &dialog, BusinessWorld &world) {
            Fill(world, dialog.mWindow, "window");
            Fill(world, dialog.mAcceptButton, "acceptButton");
            Fill(world, dialog.mCancelButton, "cancelButton");
            Fill(world, dialog.mSlider, "slider");
            Fill(world, dialog.mStockSlider, "stockSlider");
        },
        [](const Fill_ &d) {
            Log("state " + N(static_cast<int32_t>(d.mState)) + N(d.mShowing) + " script " + X(d.mScriptId) + " values " +
                N(d.mFirstValue) + " " + N(d.mBaseCost) + " " + N(d.mPrice) + " " + N(d.mPriceUnits) + " " + N(d.mLastValue) +
                " " + N(d.mStock) + " " + N(d.mStockCapacity) + " sim " + N(d.mNeighborId) + " objects " + X(U(d.mTarget)) + " " +
                X(U(d.mStackObject)) + " parts " + N(d.mWindow || d.mAcceptButton || d.mCancelButton || d.mSlider || d.mStockSlider));
        });
}

DIFF_TEST(TSWinProcFillDialog_ObjectDialog, 0x6cc8df) // and 0x6cc8d1, 0x6cc8c9, 0x6cc6dc, 0x6cc640
{
    DialogStands stands;
    const auto bind = [](uint8_t kind, bool withTarget, bool withFrame) {
        return [=](FillSubject &fill, FillWorld &world) {
            fill->mState = 9;
            fill->mPriceUnits = 7;
            fill->mScriptId = 5;
            fill->mStock = fill->mStockCapacity = 6;
            fill.CallFace<void>(0xc, 3, 5u);
            fill.CallFace<void>(0xc, 4, 5u);
            if (withTarget) fill.CallFace<void>(0xc, 5, &world.target);
            LogState(fill);
            fill->mState = 9;
            world.operand[9] = kind;
            fill.CallFace<void>(0xc, 6, withFrame ? &world.frame : nullptr, static_cast<const void *>(world.operand));
            LogState(fill);
            Log("target " + NameOf(fill.CallFace<uint32_t>(0xc, 12)) + ", name '" + Text(fill.CallFace<uint32_t>(0xc, 11)) +
                "', face " + N(fill.CallFace<uint32_t>(8, 3) - U(fill.get())) + ", unused slot " +
                N(fill.Call<bool>(26, nullptr, nullptr)));
            fill.CallFace<void>(0xc, 10);
            Log("state " + N(fill.CallFace<uint32_t>(0xc, 7)));
        };
    };
    for (const uint8_t kind : {0x0e, 0x2a, 0x1b, 0x1f, 0x00, 0xff})
        CompareFill(ctx, "bound as " + X(kind), "stack stackObject", kFillAsItIs, bind(kind, true, true));
    CompareFill(ctx, "bound without a target", "target null", kFillAsItIs, bind(0x0e, false, true));
    CompareFill(ctx, "bound without a frame", "target target", kFillAsItIs, bind(0x0e, true, false));
    CompareFill(ctx, "bound without objects", "stack null", [](FillWorld &w) { w.objectsObj = nullptr; }, bind(0x0e, true, true));
    CompareFill(ctx, "bound without globals", "stack null", [](FillWorld &w) { w.cells.Set(0x10cc288, nullptr); },
                bind(0x0e, true, true));
    CompareFill(ctx, "bound with a low price only", "price 120/50", [](FillWorld &w) { w.localCount = 8; }, bind(0x2a, true, true));
    CompareFill(ctx, "bound to a Sim with a negative id", "sim -13", [](FillWorld &w) { w.locals[6] = 0xfff3; },
                bind(0x1b, true, true));
    CompareFill(ctx, "bound with prices past the high one's unit", "price 24321/50",
                [](FillWorld &w) {
                    w.locals[3] = 14321;
                    w.locals[2] = static_cast<uint16_t>(-3);
                },
                bind(0x2a, true, true));
    CompareFill(ctx, "closed by the script", "winMgr.SendInputEvent(0xf,dialog,0)", kFillAsItIs,
                [](FillSubject &fill, FillWorld &world) {
                    fill.CallFace<void>(0xc, 9);
                    LogState(fill);
                    fill->mWindow = world.dialog.As<ifaces::cIGZWin>();
                    fill.CallFace<void>(0xc, 9);
                    LogState(fill);
                });
}

// What 0x6ccab6 throws, and how many locals each kind asks for, are read from the original: its exceptions can't be caught.
DIFF_TEST(TSWinProcFillDialog_MissingLocals, 0x6cc8df)
{
    DialogStands stands;
    const auto bind = [&](uint8_t kind, uint32_t locals) {
        FillWorld world(ctx);
        world.operand[9] = kind;
        world.localCount = world.operand[15] + locals;
        const uint32_t count = world.localCount;
        world.frame.On<31, 1>([&ctx, count, kind](const uint32_t *a) { // it asks before it reads
            if (a[0] >= count) ctx.Fail("kind %#x read local %u of %u", kind, a[0], count);
            return 0u;
        });
        Fill_ dialog;
        dialog.SetTarget(world.target.As<cTSObject>());
        ++ctx.cases;
        try {
            dialog.Bind(reinterpret_cast<cITSObjectHandle *>(&world.frame), world.operand);
        } catch (int code) {
            // One that lacks only the Sim's local has its script by then (0x6cca33, 0x6cca55).
            const uint32_t script = kind == Fill_::kFillForSim ? Fill_::kFillForSimScript : Fill_::kFillForSim2Script;
            if (locals == 4 && dialog.mScriptId != script) ctx.Fail("kind %#x: script %#x", kind, dialog.mScriptId);
            return code;
        }
        return 0;
    };
    for (const uint8_t kind : {Fill_::kFill, Fill_::kFillForSim, Fill_::kFillForSim2}) {
        const uint32_t needed = kind == Fill_::kFill ? 4 : 5;
        for (uint32_t locals = 0; locals < 7; ++locals) {
            const int thrown = bind(kind, locals);
            const int expected = locals < needed ? 0x7c : 0;
            if (thrown != expected) ctx.Fail("kind %#x with %u locals: threw %#x, not %#x", kind, locals, thrown, expected);
        }
    }
}

DIFF_TEST(TSWinProcFillDialog_Show, 0x6ccabc) // and 0x6cc736
{
    DialogStands stands;
    const auto show = [](FillSubject &fill, FillWorld &world) {
        world.modal = [&] {
            LogState(fill);
            MoveSlider(fill, world, 30);
            ClickFill(fill, world, Fill_::kAcceptButton);
        };
        BindFill(fill, world, Fill_::kFill);
        for (int round = 0; round < 2; ++round) {
            Log("shown " + N(fill.CallFace<bool>(0xc, 8)));
            LogState(fill);
        }
    };
    for (const Variant<FillWorld> &variant : MissingParts<FillWorld>())
        CompareFill(ctx, std::string("shown ") + variant.name, "LoadUIScript(0x2cb242f8", variant.tweak, show);
    CompareFill(ctx, "shown without a window manager", "shown 0", [](FillWorld &w) { w.winMgrService = nullptr; },
                [](FillSubject &fill, FillWorld &) {
                    Log("shown " + N(fill.CallFace<bool>(0xc, 8)));
                    LogState(fill);
                });
    CompareFill(ctx, "shown while it shows", "shown 0", kFillAsItIs, [](FillSubject &fill, FillWorld &) {
        fill->mShowing = true;
        Log("shown " + N(fill.CallFace<bool>(0xc, 8)));
        LogState(fill);
    });
    CompareFill(ctx, "loaded twice", "loaded 1", kFillAsItIs, [](FillSubject &fill, FillWorld &) {
        for (int round = 0; round < 2; ++round) Log("loaded " + N(fill.Call<bool>(27)));
    });
}

DIFF_TEST(TSWinProcFillDialog_Attach, 0x6ccefa) // and 0x6cd470, 0x6ccbef, 0x6cc67a
{
    DialogStands stands;
    const auto attach = [](uint8_t kind) {
        return [kind](FillSubject &fill, FillWorld &world) {
            BindFill(fill, world, kind);
            AttachFill(fill, world);
            gLogReleases = true;
            Log("detached " + N(fill.Call<bool>(7, &world.dialog, nullptr)));
            gLogReleases = false;
            LogState(fill);
            Log("attached to nothing " + N(fill.Call<bool>(6, nullptr, nullptr)));
        };
    };
    const auto drop = [](FillWorld &world, Obj *child) { std::erase(world.dialog.children, child); };
    for (const uint8_t kind : {Fill_::kFill, Fill_::kFillWithStock, Fill_::kFillForSim, Fill_::kFillForSim2})
        CompareFill(ctx, "attached as " + X(kind), "attached 1", kFillAsItIs, attach(kind));
    const std::function<void(FillWorld &)> cy = [](FillWorld &w) { w.locals[6] = 0xfff3; };
    CompareFill(ctx, "attached for a Sim", "simName.SetCaption(for Cy+Cox)", cy, attach(Fill_::kFillForSim));
    const Variant<FillWorld> variants[] = {
        {"without buttons", [&](FillWorld &w) { drop(w, &w.accept), drop(w, &w.cancel); }},
        {"without a place for the slider", [&](FillWorld &w) { drop(w, &w.sliderHost); }},
        {"without a place for the stock", [&](FillWorld &w) { drop(w, &w.stockHost); }},
        {"without sliders", [](FillWorld &w) { w.classes.erase(cITSWinProcFillBar::kClassId); }},
        {"without texts", [&](FillWorld &w) { drop(w, &w.units), drop(w, &w.total), drop(w, &w.stock); }},
        {"without a place for the name", [&](FillWorld &w) { drop(w, &w.simName); }},
        {"without a place for the picture", [&](FillWorld &w) { drop(w, &w.portraitHost); }},
        {"without neighbours", [](FillWorld &w) { w.neighborsObj = nullptr; }},
        {"with a first value of 0", [](FillWorld &w) { w.locals[2] = 0, w.locals[4] = 0; }},
    };
    for (const Variant<FillWorld> &variant : variants)
        CompareFill(ctx, std::string("attached ") + variant.name, "attached 1", [&](FillWorld &world) {
            cy(world);
            variant.tweak(world);
        }, attach(Fill_::kFillForSim));
    CompareFill(ctx, "attached without globals", "attached 1", kFillAsItIs, [](FillSubject &fill, FillWorld &world) {
        world.cells.Set(0x10cc288, nullptr);
        fill->mNeighborId = 11;
        AttachFill(fill, world);
    });
    CompareFill(ctx, "the accept button", "accept.win.SetFlag(0x2,1)", kFillAsItIs, [](FillSubject &fill, FillWorld &world) {
        for (int round = 0; round < 2; ++round) {
            fill.Call<void>(30, 1u);
            fill.Call<void>(30, 0u);
            fill.Call<void>(31);
            fill->mAcceptButton = world.accept.As<cIGZWinBtn>();
            fill->mWindow = world.dialog.As<ifaces::cIGZWin>();
        }
    });
}

DIFF_TEST(TSWinProcFillDialog_Prices, 0x6cc654) // and 0x6cc66c
{
    DialogStands stands;
    uint64_t rounded = 0, unprofitable = 0;
    CompareFill(ctx, "prices", "price ", kFillAsItIs, [&](FillSubject &fill, FillWorld &) {
        for (const uint32_t seed : fuzz::Seeds(200)) {
            std::mt19937 rng(seed);
            fill->mPrice = static_cast<int32_t>(rng() % 700) - 100;
            fill->mPriceUnits = rng() % 3 ? 50 : 1;
            fill->mBaseCost = static_cast<int32_t>(rng() % 90) - 20;
            const int32_t units = static_cast<int32_t>(rng() % 300) - 30;
            rounded += fill->mPrice % fill->mPriceUnits != 0;
            unprofitable += fill->mPrice * units < 0;
            Log("price " + N(fill.Call<int32_t>(32)) + ", " + N(units) + " for " + N(fill.Call<int32_t>(33, units)));
        }
    });
    fuzz::RequireOccurred(ctx, "a price was rounded", rounded, 100);
    fuzz::RequireOccurred(ctx, "a total was below the base cost", unprofitable, 20);
}

DIFF_TEST(TSWinProcFillDialog_Commands, 0x6cd380) // and 0x6cd350, 0x6cc822, 0x6cc7fe
{
    DialogStands stands;
    const auto walk = [](uint8_t kind) {
        return [kind](FillSubject &fill, FillWorld &world) {
            BindFill(fill, world, kind);
            AttachFill(fill, world);
            for (const int32_t value : {20, 12, 9, 10, 40, 64, 65, 66, 90, 120}) MoveSlider(fill, world, value);
            Send(fill, &world.dialog, Message(WindowMessage::kCommand, 0x5555, Fill_::kAcceptButton));
            Send(fill, nullptr, Message(WindowMessage::kCommand, kCommandButtonClick, Fill_::kAcceptButton));
            for (const uint32_t button : {0x1234u, uint32_t{Fill_::kCancelButton}, uint32_t{Fill_::kAcceptButton}})
                ClickFill(fill, world, button);
        };
    };
    for (const uint8_t kind : {Fill_::kFill, Fill_::kFillWithStock, Fill_::kFillForSim}) {
        CompareFill(ctx, "a walk as " + X(kind), "target.SetArgument(0,", kFillAsItIs, walk(kind));
        for (const int32_t funds : {0, 25, 80, 119, 120, 121, 1500})
            CompareFill(ctx, "a walk as " + X(kind) + " with " + N(funds), "target.SetArgument(0,",
                        [funds](FillWorld &w) { w.funds = funds; }, walk(kind));
        CompareFill(ctx, "a walk as " + X(kind) + " without globals", "target.SetArgument(0,", kFillAsItIs,
                    [kind, walk](FillSubject &fill, FillWorld &world) {
                        BindFill(fill, world, kind);
                        AttachFill(fill, world);
                        world.cells.Set(0x10cc288, nullptr);
                        for (const int32_t value : {120, 9}) MoveSlider(fill, world, value);
                        ClickFill(fill, world, Fill_::kAcceptButton);
                    });
    }
    CompareFill(ctx, "without a simulator", "slider0.SetValue(10,0,0)", [](FillWorld &w) { w.globals.On<3, 0>([](const uint32_t *) { return 0u; }); },
                walk(Fill_::kFill));
    CompareFill(ctx, "answers", "winMgr.SendInputEvent(0xf,dialog,1)", kFillAsItIs, [](FillSubject &fill, FillWorld &world) {
        for (int round = 0; round < 4; ++round) {
            Log("accepted " + N(fill.Call<bool>(28)));
            LogState(fill);
            Log("cancelled " + N(fill.Call<bool>(29)));
            LogState(fill);
            if (round == 0) fill->mWindow = world.dialog.As<ifaces::cIGZWin>();
            if (round == 1) fill->mTarget = world.target.As<cTSObject>();
            if (round == 2) {
                fill->mSlider = world.Make<Slider>("aSlider").As<cITSWinProcFillBar>();
                fill->mFirstValue = 5;
            }
        }
    });
}

// ---- cTSWinProcMakeABabyProgressDialog -------------------------------------------------------------------------------

DIFF_TEST(TSWinProcMakeABabyProgressDialog_Lifetime, 0x6da73d) // and 0x6da64c, 0x6da6a5, 0x6da6ef, 0x6da793
{
    DialogStands stands;
    CheckCreate(ctx, 0x6da73d, &Baby::Create, 8,
                {cITSWinProcMakeABabyProgressDialog::kIid, cIGZMessageTarget2::kMessageTarget2Iid, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Baby>(ctx, "MakeABaby");
    CheckLifetime<Baby>(
        ctx, "MakeABaby", [](Baby &baby, BusinessWorld &world) { Fill(world, baby.mControls, "controls"); },
        [](const Baby &baby) {
            Log("window " + X(U(baby.mWindow)) + " flags " + N(baby.mFinished) + N(baby.mShowing) + " value " +
                N(static_cast<int32_t>(baby.mValue)) + " script " + X(baby.mScriptId) + " controls " +
                N(static_cast<bool>(baby.mControls)));
        });
}

DIFF_TEST(TSWinProcMakeABabyProgressDialog_Show, 0x6da7ef) // and 0x6da780, 0x6daa48, 0x6daa75
{
    DialogStands stands;
    const auto show = [](uint32_t value) {
        return [value](BabySubject &baby, BabyWorld &world) {
            Log("loaded " + N(baby.CallFace<bool>(8, 3, kChoiceScript, value)));
            LogState(baby);
            world.modal = [&] {
                LogState(baby);
                Log("ticked " + N(baby.Call<bool>(24, &world.dialog)));
                world.isIdle = true;
                Log("ticked " + N(baby.Call<bool>(24, &world.dialog)));
            };
            world.posted = [&](void *message) { Log("taken " + N(baby.CallFace<bool>(0xc, 3, message))); };
            for (int round = 0; round < 2; ++round) {
                Log("shown " + N(baby.CallFace<bool>(8, 4)));
                LogState(baby);
            }
            if (baby->mWindow) Log("detached " + N(baby.Call<bool>(7, &world.dialog, nullptr)));
            LogState(baby);
        };
    };
    for (const uint32_t value : {0u, 1u, 2u, 0x55u})
        CompareBaby(ctx, "shown for " + N(value), "shown 1", [](BabyWorld &) {}, show(value));
    for (const Variant<BabyWorld> &variant : MissingParts<BabyWorld>())
        CompareBaby(ctx, std::string("shown ") + variant.name, "LoadUIScript(0x4321", variant.tweak, show(1));
    CompareBaby(ctx, "shown without its pictures", "shown 1", [](BabyWorld &w) { w.dialog.children.clear(); }, show(1));
    CompareBaby(ctx, "shown with nothing to do", "taken 1", [](BabyWorld &w) { w.isIdle = true; }, show(1));
    CompareBaby(ctx, "shown without a window manager", "shown 0", [](BabyWorld &w) { w.winMgrService = nullptr; },
                [](BabySubject &baby, BabyWorld &) {
                    Log("shown " + N(baby.CallFace<bool>(8, 4)));
                    LogState(baby);
                });
    CompareBaby(ctx, "shown while it shows", "shown 0", [](BabyWorld &) {}, [](BabySubject &baby, BabyWorld &) {
        baby->mShowing = true;
        Log("shown " + N(baby.CallFace<bool>(8, 4)));
        LogState(baby);
    });
}

DIFF_TEST(TSWinProcMakeABabyProgressDialog_Messages, 0x6daaa3) // and 0x6da70e
{
    DialogStands stands;
    CompareBaby(ctx, "messages", "messages.Post(0xed90eff5,0)", [](BabyWorld &) {}, [](BabySubject &baby, BabyWorld &world) {
        uint32_t type = 0;
        Obj message("message");
        message.Get<4>(type);
        for (int round = 0; round < 2; ++round) {
            for (const uint32_t each : {0u, uint32_t{Baby::kMsgFinished}, 0xed90eff4u}) {
                type = each;
                Log("taken " + N(baby.CallFace<bool>(0xc, 3, &message)));
            }
            baby->mWindow = world.dialog.As<ifaces::cIGZWin>();
        }
        for (const bool idle : {false, true, true, false}) {
            world.isIdle = idle;
            Log("ticked " + N(baby.Call<bool>(24, nullptr)));
            LogState(baby);
        }
    });
}
