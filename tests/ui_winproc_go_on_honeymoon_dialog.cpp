// Differential tests for cTSWinProcGoOnHoneymoonDialog (src/ui/cTSWinProcGoOnHoneymoonDialog.h), in the world of
// tests/ui_winproc_standalone_dialogs_fx.h.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. Their
//     answers show in what the code does.
// testselect: src/ui/StandaloneDialogParts.size.cpp, src/ui/StandaloneDialogParts.h
#include "ui_winproc_standalone_dialogs_fx.h"

#include "ui/DialogPrimitiveParameters.h"
#include "ui/cTSWinProcGoOnHoneymoonDialog.h"

using namespace alonefx;
using Honeymoon = cTSWinProcGoOnHoneymoonDialog;

namespace vacdlg {
inline const ClassFacts kHoneymoonFacts{0x100, 0x70eb8f, 0x70ec5c, {}};
template <> inline const ClassFacts &FactsOf<Honeymoon>() { return kHoneymoonFacts; }
} // namespace vacdlg

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcGoOnHoneymoonDialog+0", Honeymoon::kOriginalVTable, &Honeymoon::OwnVTable},
    {"cTSWinProcGoOnHoneymoonDialog+8", Honeymoon::kOriginalFaceVTable, &Honeymoon::OwnFaceVTable},
    {"cTSWinProcGoOnHoneymoonDialog+12", Honeymoon::kOriginalObjectDialogVTable, &Honeymoon::OwnObjectDialogVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint16_t kVacationTexts = 0x258, kDialogPrimitiveTexts = 0x12d;

struct HoneymoonWorld : DialogWorld {
    Win inner{"inner", 5};
    Button accept{"accept", Honeymoon::kAcceptButton}, cancel{"cancel", Honeymoon::kCancelButton};
    AlignedListBox durations{"durations", Honeymoon::kDurationList};
    DialogPrimitiveParameters parameters{};

    explicit HoneymoonWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        difftest::NotCounted quiet;
        scripts[Honeymoon::kScript] = &dialog;
        Place(inner, dialog);
        Place(accept, inner); // the buttons are found at any depth
        Place(cancel, inner);
        Place(durations, dialog);
        propertyHost = Honeymoon::kPropertyHost;
        properties = kListProperties;
        Text_(kDialogTexts, kVacationTexts, 10, "%d d %d n");
        Text_(kDialogTexts, kVacationTexts, 11, "3,4,0x7");
        for (uint32_t group : {kSourceGroup, kObjectFileGroup, kGlobalsGroup})
            for (uint16_t entry = 1; entry <= 300; ++entry)
                if (entry < 8 || entry > 298) Text_(group, kDialogPrimitiveTexts, entry, "text " + N(entry) + " of " + X(group));
        parameters.mTitle = 1;
        parameters.mMessage = 299;
        parameters.mFirstLabel = 3;
        parameters.mSecondLabel = 4;
    }
};

void LogState(Subject<Honeymoon> &trip)
{
    Log(StateOf(trip) + ", target " + NameOf(U(trip->mTarget)) + ", stack object " + NameOf(U(trip->mStackObject)) +
        ", row height " + N(static_cast<int32_t>(trip->mRowHeight)) + ", font " + NameOf(U(trip->mFont.Get())) + ", list " +
        NameOf(U(trip->mDurationList.Get())));
    for (const cRZString &text : trip->mTexts) Log("text '" + text.mString + "'");
}
void Bind(Subject<Honeymoon> &trip, HoneymoonWorld &world, Obj *target, Obj *frame)
{
    trip.CallFace<void>(kObjectFace, 5, target);
    trip->mState = 0x33;
    trip.CallFace<void>(kObjectFace, 6, frame, &world.parameters);
    LogState(trip);
}

template <class Scenario>
void CompareTrip(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(HoneymoonWorld &)> &tweak, Scenario scenario)
{
    CompareBoth<Honeymoon, HoneymoonWorld>(ctx, what, expected, tweak, scenario);
}

} // namespace

DIFF_TEST(TSWinProcGoOnHoneymoonDialog_Lifetime, 0x70edb4) // and 0x70eb8f, 0x70ec5c, 0x70ed7b, 0x70efd2
{
    BusinessStands stands;
    CheckNew(ctx, "Honeymoon", 0x70edb4, &Honeymoon::Create, 8, true,
             {cITSObjectDialog::kIID, cITSWinProcGoOnHoneymoonDialog::kIID, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Honeymoon>(ctx, "Honeymoon");
    CheckLifetime<Honeymoon>(
        ctx, "Honeymoon",
        [](Honeymoon &trip, BusinessWorld &world) {
            Fill(world, trip.mWindow, "window");
            Fill(world, trip.mAcceptBtn, "accept");
            Fill(world, trip.mCancelBtn, "cancel");
            Fill(world, trip.mFont, "font");
            Fill(world, trip.mScrollbarContainer, "container");
            Fill(world, trip.mScrollbarArrows, "arrows");
            Fill(world, trip.mScrollbarThumb, "thumb");
            Fill(world, trip.mDurationList, "durations");
            for (cRZString &text : trip.mTexts) text.mString = kLongText;
        },
        [](const Honeymoon &trip) {
            Log("script " + X(trip.mScriptInstance) + ", showing " + N(trip.mShowing) + ", state " +
                N(static_cast<int32_t>(trip.mState)) + ", target " + X(U(trip.mTarget)) + ", stack object " +
                X(U(trip.mStackObject)) + ", colors " + X(trip.mColors.mText[0]) + " " + X(trip.mColors.mText[1]) + " " +
                X(trip.mColors.mText[2]) + " " + X(trip.mColors.mText[3]) + " " + X(trip.mColors.mSelectedRow));
        });
}

DIFF_TEST(TSWinProcGoOnHoneymoonDialog_Bind, 0x70f04d) // and 0x70f039
{
    BusinessStands stands;
    const auto bind = [](Subject<Honeymoon> &trip, HoneymoonWorld &world) {
        for (cRZString &text : trip->mTexts) text.mString = "old";
        Bind(trip, world, &world.target, &world.frame);
        Log("object dialog +" + N(static_cast<int32_t>(trip.CallFace<uint32_t>(8, 3) - U(trip.get()))));
    };
    using P = DialogPrimitiveParameters;
    for (int flags : {0, int(P::kTextsFromObjectFile), int(P::kTextsFromGlobals), P::kTextsFromObjectFile | P::kTextsFromGlobals,
                      P::kMessageFromArgument | P::kTitleFromArgument | P::kFirstLabelFromArgument | P::kSecondLabelFromArgument})
        CompareTrip(ctx, "bound with flags " + X(static_cast<uint32_t>(flags)), "target.Expand(text 299 of",
                    [flags](HoneymoonWorld &w) { w.parameters.mFlags = static_cast<uint8_t>(flags); }, bind);
    CompareTrip(ctx, "bound without a text", "no text", [](HoneymoonWorld &w) { w.parameters.mTitle = 9; }, bind);

    const Variant<HoneymoonWorld> without[] = {
        {"a world", [](HoneymoonWorld &w) { w.cells.Set(0x10cc288, nullptr); }},
        {"definitions", [](HoneymoonWorld &w) { w.definitionsObj = nullptr; }},
        {"objects or definitions", [](HoneymoonWorld &w) { w.objectsObj = w.definitionsObj = nullptr; }},
        {"the script's record", [](HoneymoonWorld &w) { w.records.clear(); }},
        {"the script's file",
         [](HoneymoonWorld &w) { static_cast<World::Record *>(w.records.at(0x4000))->sourceObj = nullptr; }},
    };
    for (const Variant<HoneymoonWorld> &variant : without)
        CompareTrip(ctx, std::string("bound without ") + variant.name, "stack object", variant.tweak, bind);
    CompareTrip(ctx, "bound to nothing", "text 'old'", kAsItIs<HoneymoonWorld>,
                [](Subject<Honeymoon> &trip, HoneymoonWorld &world) {
                    for (cRZString &text : trip->mTexts) text.mString = "old";
                    Bind(trip, world, nullptr, &world.frame);
                    Bind(trip, world, &world.target, nullptr);
                });
}

DIFF_TEST(TSWinProcGoOnHoneymoonDialog_Window, 0x70f6b9) // and 0x70f958, 0x70edfa, 0x70f3d9
{
    BusinessStands stands;
    const auto open = [](Subject<Honeymoon> &trip, HoneymoonWorld &world) {
        Attach(trip, &world.dialog);
        LogState(trip);
        for (const ListBox::Row &row : world.durations.rows) Log("days " + N(static_cast<int32_t>(row.key)));
        trip.Call<void>(31, Junk(false));
        trip.Call<void>(31, 1u);
        Detach(trip, world.dialog);
        trip.Call<void>(31, 1u);
        LogState(trip);
    };
    for (const char *counts : {"3,4,0x7", "5", "3,,4", "1,2,3,4,5,6,7,8", "x,010,0x10,-2,"})
        CompareTrip(ctx, std::string("attached with durations ") + counts, "durations.SelectRow(0,1,1,0)",
                    [counts](HoneymoonWorld &w) { w.Text_(kDialogTexts, kVacationTexts, 11, counts); }, open);
    const Variant<HoneymoonWorld> variants[] = {
        {"without images", [](HoneymoonWorld &w) { w.missingImages = {0x101, 0x102, 0x103}; }},
        {"with only a row height", [](HoneymoonWorld &w) { w.properties = {{"kListBoxRowHeight", "31"}}; }},
        {"without the font", [](HoneymoonWorld &w) { w.missingFonts[0x5005] = true; }},
        {"without its buttons",
         [](HoneymoonWorld &w) {
             DialogWorld::Remove(w.inner, w.accept);
             DialogWorld::Remove(w.inner, w.cancel);
         }},
    };
    for (const Variant<HoneymoonWorld> &variant : variants)
        CompareTrip(ctx, std::string("attached ") + variant.name, "durations.SelectRow(0,1,1,0)", variant.tweak, open);
    CompareTrip(ctx, "attached without properties", "attached 1", [](HoneymoonWorld &w) { w.haveProperties = false; }, open);
    CompareTrip(ctx, "attached to nothing", "attached 0", kAsItIs<HoneymoonWorld>,
                [](Subject<Honeymoon> &trip, HoneymoonWorld &) { Attach(trip, nullptr); });
}

DIFF_TEST(TSWinProcGoOnHoneymoonDialog_Buttons, 0x70ef87) // and 0x70ef60, 0x70ed9d, 0x70f02e, 0x70ef06
{
    BusinessStands stands;
    CompareTrip(ctx, "answered", "target.SetArgument(0,4)", kAsItIs<HoneymoonWorld>,
                [](Subject<Honeymoon> &trip, HoneymoonWorld &world) {
                    trip.CallFace<void>(kObjectFace, 5, &world.target);
                    Click(trip, world.dialog, Honeymoon::kAcceptButton); // without a window
                    Click(trip, world.dialog, Honeymoon::kCancelButton);
                    PressKeys(trip, world.dialog);
                    Attach(trip, &world.dialog);
                    PressKeys(trip, world.dialog);
                    for (int32_t row : {1, 2, -1}) {
                        world.durations.selected = row;
                        trip->mState = 0x33;
                        Click(trip, world.dialog, Honeymoon::kAcceptButton);
                    }
                    trip->mState = 0x33;
                    Click(trip, world.dialog, Honeymoon::kCancelButton);
                    Click(trip, world.dialog, Honeymoon::kCancelButton + 1);
                    Command(trip, &world.dialog, 0x5555, Honeymoon::kAcceptButton);
                    Command(trip, nullptr, kCommandButtonClick, Honeymoon::kAcceptButton);
                    Log("before " + N(trip.Call<bool>(28)));
                });
    CompareTrip(ctx, "object dialog", "accepted: state", kAsItIs<HoneymoonWorld>,
                [](Subject<Honeymoon> &trip, HoneymoonWorld &world) { UseObjectFace(trip, world, world.dialog); });
}

DIFF_TEST(TSWinProcGoOnHoneymoonDialog_Show, 0x70f56a)
{
    BusinessStands stands;
    const auto show = [](Subject<Honeymoon> &trip, HoneymoonWorld &world) {
        Bind(trip, world, &world.target, &world.frame);
        Show(trip, world, [&] {
            Log("again " + N(trip.CallFace<bool>(kObjectFace, 8)));
            Log(StateOf(trip));
            Click(trip, world.dialog, Honeymoon::kAcceptButton);
        });
        LogState(trip);
        Show(trip, world);
    };
    const Variant<HoneymoonWorld> variants[] = {
        {"as it is", kAsItIs<HoneymoonWorld>},
        {"without a toolbar", [](HoneymoonWorld &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"without a main window", [](HoneymoonWorld &w) { w.mainWindow = nullptr; }},
    };
    for (const Variant<HoneymoonWorld> &variant : variants)
        CompareTrip(ctx, std::string("shown ") + variant.name, "winMgr.DoModal(dialog)", variant.tweak, show);
    CompareTrip(ctx, "shown without a window manager", "shown 0", [](HoneymoonWorld &w) { w.winMgrService = nullptr; }, show);
    CompareTrip(ctx, "shown without a script", "shown 0", [](HoneymoonWorld &w) { w.scriptsLoad = false; }, show);
    CompareTrip(ctx, "closed while it is modal", "winMgr.DoModal(dialog)", kAsItIs<HoneymoonWorld>,
                [](Subject<Honeymoon> &trip, HoneymoonWorld &world) {
                    Show(trip, world, [&] { CallSlot<bool>(&world.dialog, 5); });
                });
}
