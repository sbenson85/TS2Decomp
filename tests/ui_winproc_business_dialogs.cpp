// Differential tests for the dialogs of a business that the scripts open (src/ui/cTSWinProcBusinessDialogs.h):
// cTSWinProcManageBusinessDialog, cTSWinProcSetWageDialog and cTSWinProcOfferJobDialog. The world is
// tests/ui_business_fx.h's.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. Their
//     answers show in what the code does.
//   - 0x6f5209 (Bind of the business's window) throws 0x7c when the tree has too few locals (0x6f5237), and its base
//     (0x7c3a16) throws 10 without a target; the harness cannot catch the game's exceptions, so only ours throws here.
#include "ui_business_fx.h"
#include "vt_pairs.h"

#include "ts/BusinessLotQueries.h"
#include "ts/cTSPerson.h"
#include "ui/cTSWinProcBusinessDialogs.h"

using namespace vacdlg;
using Manage = cTSWinProcManageBusinessDialog;
using Wage = cTSWinProcSetWageDialog;
using Offer = cTSWinProcOfferJobDialog;

namespace vacdlg {
inline const ClassFacts kManageBusinessDialogFacts{0x2c, 0x6f5022, 0x6f506e, {}};
template <> inline const ClassFacts &FactsOf<Manage>() { return kManageBusinessDialogFacts; }
inline const ClassFacts kSetWageDialogFacts{0x68, 0x6f52bb, 0x6f5308, {}};
template <> inline const ClassFacts &FactsOf<Wage>() { return kSetWageDialogFacts; }
inline const ClassFacts kOfferJobDialogFacts{0x58, 0x6f55e4, 0x6f563c, {}};
template <> inline const ClassFacts &FactsOf<Offer>() { return kOfferJobDialogFacts; }
} // namespace vacdlg

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcManageBusinessDialog+0", Manage::kOriginalFaceVTable, &Manage::OwnFaceVTable},
    {"cTSWinProcManageBusinessDialog+4", Manage::kOriginalVTable, &Manage::OwnVTable},
    {"cTSWinProcManageBusinessDialog+16", Manage::kOriginalObjectDialogVTable, &Manage::OwnObjectDialogVTable},
    {"cTSWinProcSetWageDialog+0", Wage::kOriginalVTable, &Wage::OwnVTable},
    {"cTSWinProcSetWageDialog+8", Wage::kOriginalPriceFaceVTable, &Wage::OwnPriceFaceVTable},
    {"cTSWinProcSetWageDialog+100", Wage::kOriginalFaceVTable, &Wage::OwnFaceVTable},
    {"cTSWinProcOfferJobDialog+0", Offer::kOriginalVTable, &Offer::OwnVTable},
    {"cTSWinProcOfferJobDialog+12", Offer::kOriginalObjectDialogVTable, &Offer::OwnObjectDialogVTable},
    {"cTSWinProcOfferJobDialog+32", Offer::kOriginalFaceVTable, &Offer::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kHiddenCommand = 0x22222222, kShownCommand = 0x11111111; // cTSWinProcBaseDialog's two ids

// The window of a dialog, and the frame of the tree that opened it.
struct DialogWorld : BusinessWorld {
    Win host{"host", 2}, dialog{"dialog", 1};
    std::vector<uint16_t> locals{70, 71, 72, 0xfffd};
    uint8_t parameters[16] = {};

    explicit DialogWorld(difftest::Context &ctx) : BusinessWorld(ctx)
    {
        dialog.parent = &host;
        WatchWindow(host);
        WatchWindow(dialog);
        frame.On<27, 0>([this](const uint32_t *) { return 0x5a5a5a00u | static_cast<uint32_t>(locals.size()); });
        frame.On<31, 1>([this](const uint32_t *a) { return a[0] < locals.size() ? 0x5a5a0000u | locals[a[0]] : 0x66u; });
    }
};

template <class T> bool Command(Subject<T> &dialog, uint32_t face, Win *window, uint32_t command, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, command, id);
    const bool handled = dialog.CallFace<bool>(face, 13, window, &message);
    Log("command " + X(command) + " " + X(id) + ": " + N(handled) + ", state " + N(static_cast<int32_t>(dialog->mState)));
    return handled;
}

// ---- the window of a business ----------------------------------------------------------------------------------------

constexpr uint32_t kBusinessWindowClass = 0x70889d37;
constexpr uint32_t kDialogFace = 4, kManageObjectFace = 0x10;

struct ManageWorld : DialogWorld {
    Win place{"place", Manage::kBusinessWindow}, inner{"inner", 5};
    Obj shown{"shown"};
    bool hasClass = true;

    explicit ManageWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        scripts[Manage::kScriptInstance] = &dialog;
        dialog.children = {&inner};
        inner.children = {&place}; // found at any depth
        WatchWindow(place);
        WatchWindow(inner);
        watched.push_back(&shown);
        shown.faces[cITSWinProcManageBusiness::kIid] = &shown;
        shown.On<3, 3>([](const uint32_t *a) {
            Log("shown.Attach(" + NameOf(a[0]) + "," + N(static_cast<int32_t>(a[1])) + "," + N(a[2] & 0xff) + ")");
            return true;
        });
        classes[kBusinessWindowClass] = [this] { return hasClass ? &shown : &Make<Obj>("another"); };
    }
};

void LogState(Subject<Manage> &dialog)
{
    Log("lot " + N(dialog->mLotNumber) + ", business " + NameOf(U(dialog->mBusiness.Get())) + ", window " +
        NameOf(U(dialog->mWindow.mObject)) + ", state " + N(static_cast<int32_t>(dialog->mState)) + ", object " +
        NameOf(U(dialog->mObject)));
}
void Bind(Subject<Manage> &dialog, ManageWorld &world, uint8_t local)
{
    std::memset(world.parameters, 0x3c, sizeof world.parameters);
    world.parameters[15] = local;
    dialog.CallFace<void>(kManageObjectFace, 5, &world.target);
    dialog.CallFace<void>(kManageObjectFace, 6, &world.frame, world.parameters);
    LogState(dialog);
}

// ---- the wage --------------------------------------------------------------------------------------------------------

using Multipliers = std::vector<float, GZServiceAllocator<float>>;

// 0x54d4b0 (another lane's): the wage levels' multipliers, out of the behaviour constants.
struct WageLevels {
    static inline std::vector<float> values;
    static inline bool found;
    static bool __cdecl Read(Multipliers *out)
    {
        Log("ReadWageLevels(" + N(static_cast<int32_t>(out->size())) + ")");
        if (found) out->assign(values.begin(), values.end());
        return fuzz::DirtyBool(found, 1) & 0xff;
    }
};

struct WageButton : Button {
    uint32_t type;
    WageButton(const std::string &label, uint32_t id, uint32_t itsType) : Button(label, id), type(itsType)
    {
        Get<11>(type);
        On<13, 1>([this](const uint32_t *a) {
            type = a[0];
            Log(name + ".SetType(" + N(type) + ")");
            return true;
        });
    }
};

struct WageWorld : DialogWorld {
    Win wagePage{"wagePage", Wage::kWagePage}, levelsPage{"levelsPage", Wage::kPageLevelsOnly},
        accept{"accept", Wage::kAcceptButton};
    TextControl priceText{"priceText", Wage::kPriceText};
    std::map<uint32_t, uint16_t> arguments{{0, 2}, {1, 40}};

    explicit WageWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        WageLevels::values = {0.5f, 0.75f, 0.9f, 1.0f, 1.25f, 1.5f, 2.0f};
        WageLevels::found = true;
        scripts[Wage::kScriptInstance] = &dialog;
        dialog.children = {&wagePage, &levelsPage, &accept};
        levelsPage.flags = 1;
        wagePage.children = {&priceText};
        for (Win *window : {&wagePage, &levelsPage, &accept}) WatchWindow(*window);
        WatchControl(priceText);
        for (uint32_t level = 0; level <= 8; ++level) {
            const std::string number = N(static_cast<int32_t>(level));
            for (const auto &[name, id] : {std::pair{"label", Wage::kLevelLabels}, std::pair{"marker", Wage::kLevelMarkers}}) {
                Win &window = Make<Win>(name + number, id + level);
                window.flags = level % 2;
                wagePage.children.push_back(&window);
            }
            wagePage.children.push_back(&Make<WageButton>("level" + number, Wage::kLevelButtons + level, 2 + level % 2));
        }
        target.On<19, 1>([this](const uint32_t *a) { return 0x7e570000u | vacdlg::Find(arguments, a[0]); });
    }
};

void LogState(Subject<Wage> &dialog)
{
    std::string line = "selection " + N(static_cast<int32_t>(dialog->mSelection)) + "/" +
                       N(static_cast<int32_t>(dialog->mLastLevel)) + ", base " + N(dialog->mBasePrice) + ", price " +
                       N(dialog->mPrice) + ", state " + N(static_cast<int32_t>(dialog->mState)) + ", custom " +
                       N(dialog->mAllowsCustomPrice) + ", page " + NameOf(U(dialog->mPage.Get())) + ", object " +
                       NameOf(U(dialog->mObject.Get())) + ", levels";
    for (float multiplier : dialog->mMultipliers) line += " " + N(static_cast<int32_t>(multiplier * 1000.0f));
    Log(line);
}
void Bind(Subject<Wage> &dialog, WageWorld &world, SimObject *target)
{
    dialog.CallFace<void>(8, 5, target);
    dialog.CallFace<void>(8, 6, &world.frame, world.parameters);
    LogState(dialog);
}
bool Attach(Subject<Wage> &dialog, Win *window)
{
    const bool attached = dialog.Call<bool>(6, window, nullptr);
    Log("attached " + N(attached));
    LogState(dialog);
    return attached;
}

// ---- the job offer ---------------------------------------------------------------------------------------------------

// The object of a Sim with its name: slot 299, past the end of an Obj's table.
struct NamedObject {
    static constexpr int kNameSlot = 299;
    void *table[kNameSlot + 1];
    explicit NamedObject(Obj &object)
    {
        std::copy(std::begin(object.table), std::end(object.table), table);
        std::fill(table + kSlots, table + kNameSlot, nullptr);
        table[kNameSlot] = reinterpret_cast<void *>(&GetNameInto);
        object.vt = table;
    }
    static void __fastcall GetNameInto(Obj *self, void *, cIGZString *text, uint32_t skipOwner)
    {
        Log(self->name + ".GetNameInto(" + N(skipOwner & 0xff) + ")");
        text->Copy(cRZString("the name of " + self->name));
    }
};

struct OfferWorld : DialogWorld {
    CaptionWin nameText{"nameText", Offer::kNameText}, wageText{"wageText", Offer::kWageText},
        jobText{"jobText", Offer::kJobText};
    Win badgesWindow{"badgesWindow", Offer::kBadgesWindow}, cooking{"cooking", Offer::kFirstSkillBar + 9},
        cleaning{"cleaning", Offer::kFirstSkillBar + 15}, inner{"inner", 5};
    Sim *al;
    std::unique_ptr<NamedObject> named;

    explicit OfferWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        difftest::NotCounted quiet;
        scripts[Offer::kScriptInstance] = &dialog;
        dialog.children = {&inner};
        inner.children = {&nameText, &wageText, &jobText, &badgesWindow, &cooking, &cleaning};
        for (Win *window : std::initializer_list<Win *>{&nameText, &wageText, &jobText, &badgesWindow, &cooking, &cleaning, &inner})
            WatchWindow(*window);
        Text_(kTextGroup, 0x88, 8, "Unemployed");
        al = &AddSim(11, "Al", "Dee");
        al->onLot = true;
        al->title = "Grand Poobah of the longest title";
        al->Set(9, 300);
        al->Set(15, 700);
        al->treeAnswer = 41;
        al->object.script = [](const std::string &, int16_t) { return true; };
        stackObject.faces[SimObject::kIidPerson] = &al->person;
        named = std::make_unique<NamedObject>(al->object);
        badgeCount = 2;
    }
};

void __cdecl StandCollectRowBadges(uint32_t neighborId, BadgeList *out, bool earnedOnly)
{
    Log("CollectBadges(" + X(neighborId & 0xffff) + "," + N(earnedOnly) + ")");
    for (int i = 0; i < gBusiness->badgeCount; ++i) {
        cRZAutoRefCount<cITSBadge> badge;
        Fill(*gBusiness, badge, "badge");
        out->push_back(badge);
    }
}

struct OfferStands : BusinessStands {
    shape::StandIn rowBadges{0x54c610, &CollectBadges, &StandCollectRowBadges};
};

void LogState(Subject<Offer> &dialog)
{
    std::string line = "person " + NameOf(U(dialog->mPerson.Get())) + ", state " + N(static_cast<int32_t>(dialog->mState)) +
                       ", badges " + N(static_cast<bool>(dialog->mBadges)) + ", bars";
    for (const auto &bar : dialog->mSkills.mBars) line += " " + NameOf(U(bar.Get()));
    Log(line);
}
void Bind(Subject<Offer> &dialog, OfferWorld &world, Obj *frame)
{
    dialog.CallFace<void>(0xc, 5, &world.target);
    dialog.CallFace<void>(0xc, 6, frame, nullptr);
    LogState(dialog);
}
bool Attach(Subject<Offer> &dialog, Win *window)
{
    const bool attached = dialog.template Call<bool>(6, window, nullptr);
    Log("attached " + N(attached));
    LogState(dialog);
    return attached;
}
template <class T> void Detach(Subject<T> &dialog, uint32_t face, Win &window)
{
    gLogReleases = true; // what goes first
    const bool taken = dialog.template CallFace<bool>(face, 7, &window, nullptr);
    gLogReleases = false;
    Log("detached " + N(taken));
    LogState(dialog);
}

template <class Place> const std::function<void(Place &)> kAsItIs = [](Place &) {};

} // namespace

// ---- cTSWinProcManageBusinessDialog ----------------------------------------------------------------------------------

DIFF_TEST(TSWinProcManageBusinessDialog_Lifetime, 0x6f510f) // and 0x6f5022, 0x6f506e, 0x6f50ce, 0x6f51b0
{
    BusinessStands stands;
    CheckCreate(ctx, 0x6f510f, &Manage::Create, 0,
                {cITSObjectDialog::kIID, cITSWinProcManageBusinessDialog::kIid, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Manage>(ctx, "ManageBusinessDialog", 5, kDialogFace);
    CheckLifetime<Manage>(
        ctx, "ManageBusinessDialog",
        [](Manage &dialog, BusinessWorld &world) { Fill(world, dialog.mBusiness, "business"); },
        [](const Manage &dialog) {
            Log("lot " + N(dialog.mLotNumber) + " business " + X(U(dialog.mBusiness.Get())) + " state " +
                N(static_cast<int32_t>(dialog.mState)));
        });
}

DIFF_TEST(TSWinProcManageBusinessDialog_Bind, 0x6f5209) // and 0x6f5147, 0x6f51b0
{
    BusinessStands stands;
    CompareBoth<Manage, ManageWorld>(ctx, "bound", "lot 71,", kAsItIs<ManageWorld>, [](Subject<Manage> &dialog, ManageWorld &world) {
        for (uint8_t local : {uint8_t(1), uint8_t(0), uint8_t(3)}) Bind(dialog, world, local); // the last is negative
        Log("script " + X(dialog.CallFace<uint32_t>(kDialogFace, 25)) + ", object dialog +" +
            N(static_cast<int32_t>(dialog.Call<uint32_t>(3) - U(dialog.get()))));
    });

    ManageWorld world(ctx);
    Subject<Manage> dialog(ctx, Route::kOurs);
    int thrown = 0;
    try {
        Bind(dialog, world, 4);
    } catch (int code) {
        thrown = code;
    }
    ++ctx.cases;
    if (thrown != 0x7c) ctx.Fail("a tree without the local: %d thrown", thrown);
}

DIFF_TEST(TSWinProcManageBusinessDialog_Window, 0x6f5157) // and 0x6f529b, 0x6f5264
{
    BusinessStands stands;
    const auto fill = [](Subject<Manage> &dialog, ManageWorld &world) {
        dialog.CallFace<void>(kDialogFace, 30); // before there is a window
        LogState(dialog);
        Bind(dialog, world, 2);
        dialog.CallFace<bool>(kDialogFace, 6, &world.dialog, nullptr);
        dialog.CallFace<void>(kDialogFace, 30);
        LogState(dialog);
        Detach(dialog, kDialogFace, world.dialog);
    };
    CompareBoth<Manage, ManageWorld>(ctx, "filled", "shown.Attach(place,72,0)", kAsItIs<ManageWorld>, fill);
    CompareBoth<Manage, ManageWorld>(ctx, "filled without a place", "shown.Attach(null,72,0)",
                                     [](ManageWorld &w) { w.inner.children.clear(); }, fill);
    CompareBoth<Manage, ManageWorld>(ctx, "filled without the class", "business null, window dialog",
                                     [](ManageWorld &w) { w.hasClass = false; }, fill);
    CompareBoth<Manage, ManageWorld>(ctx, "shown", "winMgr.DoModal(dialog)", kAsItIs<ManageWorld>,
                                     [](Subject<Manage> &dialog, ManageWorld &world) {
                                         world.modal = [&] {
                                             Command(dialog, kDialogFace, &world.dialog, kCommandButtonClick, Manage::kAcceptButton);
                                         };
                                         Bind(dialog, world, 0);
                                         Log("shown " + N(dialog.CallFace<bool>(kManageObjectFace, 8)));
                                         LogState(dialog);
                                     });
    CompareBoth<Manage, ManageWorld>(
        ctx, "commands", "state 4", kAsItIs<ManageWorld>, [](Subject<Manage> &dialog, ManageWorld &world) {
            dialog.CallFace<bool>(kDialogFace, 6, &world.dialog, nullptr);
            for (uint32_t id : {uint32_t(Manage::kAcceptButton), uint32_t(Manage::kCancelButton), kShownCommand, kHiddenCommand,
                                0xa6001u, 0xa6004u}) {
                Command(dialog, kDialogFace, &world.dialog, kCommandButtonClick, id);
                Command(dialog, kDialogFace, &world.dialog, 0x5555, id);
                dialog->mState = 0;
            }
        });
}

// ---- cTSWinProcSetWageDialog -----------------------------------------------------------------------------------------

namespace {

struct WageStands : BusinessStands {
    shape::StandIn levels{0x54d4b0, &GetWageFactors, &WageLevels::Read};
};

} // namespace

DIFF_TEST(TSWinProcSetWageDialog_Lifetime, 0x6f5350) // and 0x6f52bb, 0x6f5308, 0x6f5321, 0x6f5348, 0x6f54bf
{
    WageStands stands;
    CheckCreate(ctx, 0x6f5350, &Wage::Create, 0x64,
                {cITSObjectDialog::kIID, cITSWinProcSetPriceDialog::kIID, cITSWinProcSetWageDialog::kIid, cIGZWinProc::kIid, 1u,
                 0x999u});
    CheckDeleting<Wage>(ctx, "SetWageDialog");
    CheckLifetime<Wage>(
        ctx, "SetWageDialog", [](Wage &dialog, BusinessWorld &world) { Fill(world, dialog.mPage, "page"); },
        [](const Wage &dialog) {
            Log("custom " + N(dialog.mAllowsCustomPrice) + " stores " + N(dialog.mStoresPrice) + " selection " +
                N(static_cast<int32_t>(dialog.mSelection)));
        });
}

DIFF_TEST(TSWinProcSetWageDialog_LoadPrice, 0x6f5393) // and 0x6ee88e
{
    WageStands stands;
    const auto bind = [](Subject<Wage> &dialog, WageWorld &world) {
        Bind(dialog, world, &world.target);
        Log("faces " + N(static_cast<int32_t>(dialog.CallFace<uint32_t>(0x64, 3) - U(dialog.get()))) + " " +
            N(static_cast<int32_t>(dialog.CallFace<uint32_t>(8, 13) - U(dialog.get()))));
    };
    CompareBoth<Wage, WageWorld>(ctx, "bound", "base 40,", kAsItIs<WageWorld>, bind);
    const Variant<WageWorld> variants[] = {
        {"for a negative wage", [](WageWorld &w) { w.arguments[1] = 0xfff0; }},
        {"for one who is no person", [](WageWorld &w) { w.stackObject.faces.clear(); }},
        {"without the levels", [](WageWorld &) { WageLevels::found = false; }},
        {"with three levels", [](WageWorld &) { WageLevels::values.resize(3); }},
        {"with too many levels",
         [](WageWorld &) {
             for (int i = 0; i < 4; ++i) WageLevels::values.push_back(9.0f + static_cast<float>(i));
         }},
    };
    for (const Variant<WageWorld> &variant : variants)
        CompareBoth<Wage, WageWorld>(ctx, std::string("bound ") + variant.name, "object stackObject", variant.tweak, bind);
    CompareBoth<Wage, WageWorld>(ctx, "loaded without a target", "base 0,", kAsItIs<WageWorld>,
                                 [](Subject<Wage> &dialog, WageWorld &world) {
                                     dialog.Call<void>(25);
                                     dialog.CallFace<void>(8, 5, &world.target);
                                     dialog.Call<void>(25); // without an object
                                     LogState(dialog);
                                 });
}

DIFF_TEST(TSWinProcSetWageDialog_Window, 0x6f559f) // and 0x6f547f, 0x6f5523, 0x6f5599, 0x6f548a, 0x6f54b9
{
    WageStands stands;
    const auto choose = [](Subject<Wage> &dialog, WageWorld &world) {
        Bind(dialog, world, &world.target);
        Attach(dialog, &world.dialog);
        for (uint32_t level = 0; level <= 8; ++level) {
            Command(dialog, 0, &world.dialog, kCommandButtonClick, Wage::kLevelButtons + level);
            LogState(dialog);
        }
        Command(dialog, 0, &world.dialog, kCommandButtonClick, Wage::kLevelButtons + 5);
        Command(dialog, 0, &world.dialog, kCommandButtonClick, Wage::kAcceptButton);
        Command(dialog, 0, &world.dialog, kCommandButtonClick, Wage::kCancelButton);
    };
    CompareBoth<Wage, WageWorld>(ctx, "chosen", "target.SetArgument(0,4)", kAsItIs<WageWorld>, choose);
    for (uint16_t level : {uint16_t(0), uint16_t(6), uint16_t(7), uint16_t(8), uint16_t(0xffff)}) {
        CompareBoth<Wage, WageWorld>(ctx, "opened at " + N(level), "attached 1",
                                     [level](WageWorld &w) { w.arguments[0] = level; },
                                     [](Subject<Wage> &dialog, WageWorld &world) {
                                         Bind(dialog, world, &world.target);
                                         Attach(dialog, &world.dialog);
                                     });
    }
    CompareBoth<Wage, WageWorld>(ctx, "attached to nothing or for nobody", "attached 0", kAsItIs<WageWorld>,
                                 [](Subject<Wage> &dialog, WageWorld &world) {
                                     Attach(dialog, nullptr);
                                     Attach(dialog, &world.dialog); // no target
                                     dialog.Call<void>(28);
                                     Bind(dialog, world, &world.target);
                                     Attach(dialog, nullptr);
                                 });
    CompareBoth<Wage, WageWorld>(ctx, "shown", "winMgr.DoModal(dialog)", kAsItIs<WageWorld>,
                                 [](Subject<Wage> &dialog, WageWorld &world) {
                                     Bind(dialog, world, &world.target);
                                     Log("shown " + N(dialog.CallFace<bool>(8, 8)));
                                     LogState(dialog);
                                 });
}

// ---- cTSWinProcOfferJobDialog ----------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcOfferJobDialog_Lifetime, 0x6f56ce) // and 0x6f55e4, 0x6f563c, 0x6f56af, 0x6f57fa
{
    OfferStands stands;
    CheckCreate(ctx, 0x6f56ce, &Offer::Create, 0x20,
                {cITSObjectDialog::kIID, cITSWinProcOfferJobDialog::kIid, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Offer>(ctx, "OfferJobDialog");
    CheckLifetime<Offer>(
        ctx, "OfferJobDialog",
        [](Offer &dialog, BusinessWorld &world) {
            Fill(world, dialog.mPerson, "person");
            Fill(world, dialog.mSkills.mBars[0], "bar");
            Fill(world, dialog.mBadges, "badges");
        },
        [](const Offer &dialog) {
            Log("person " + X(U(dialog.mPerson.Get())) + " badges " + X(U(dialog.mBadges.Get())) + " bar " +
                X(U(dialog.mSkills.mBars[9].Get())));
        });
}

DIFF_TEST(TSWinProcOfferJobDialog_Bind, 0x6f5856) // and 0x6f57f4, 0x6ef146
{
    OfferStands stands;
    CompareBoth<Offer, OfferWorld>(ctx, "bound", "person Al.person", kAsItIs<OfferWorld>,
                                   [](Subject<Offer> &dialog, OfferWorld &world) {
                                       Bind(dialog, world, &world.frame);
                                       Log("script " + X(dialog.Call<uint32_t>(25)) + ", face " +
                                           N(static_cast<int32_t>(dialog.CallFace<uint32_t>(0x20, 3) - U(dialog.get()))));
                                       world.stackObject.faces[SimObject::kIidPerson] = nullptr;
                                       Bind(dialog, world, &world.frame); // one who is no person
                                   });
    CompareBoth<Offer, OfferWorld>(ctx, "bound to nothing", "person null", kAsItIs<OfferWorld>,
                                   [](Subject<Offer> &dialog, OfferWorld &world) { Bind(dialog, world, nullptr); });
}

DIFF_TEST(TSWinProcOfferJobDialog_Attach, 0x6f5890) // and 0x6f5711, 0x6f5763, 0x7b24d6, 0x6f5afd
{
    OfferStands stands;
    const auto open = [](Subject<Offer> &dialog, OfferWorld &world) {
        Bind(dialog, world, &world.frame);
        Attach(dialog, &world.dialog);
        Detach(dialog, 0, world.dialog);
    };
    CompareBoth<Offer, OfferWorld>(ctx, "attached", "badges.SetBadges(2)", kAsItIs<OfferWorld>, open);
    CompareBoth<Offer, OfferWorld>(ctx, "attached for one without a job", "jobText.SetCaption(Unemployed)",
                                   [](OfferWorld &w) { w.al->title = nullptr; }, open);
    CompareBoth<Offer, OfferWorld>(ctx, "attached for one without a wage", "wageText.SetCaption($0)",
                                   [](OfferWorld &w) { w.al->object.script = [](const std::string &, int16_t) { return false; }; },
                                   open);
    CompareBoth<Offer, OfferWorld>(ctx, "attached without controls", "attached 1",
                                   [](OfferWorld &w) { w.inner.children.clear(); }, open);
    CompareBoth<Offer, OfferWorld>(ctx, "attached to nothing or for nobody", "attached 0", kAsItIs<OfferWorld>,
                                   [](Subject<Offer> &dialog, OfferWorld &world) {
                                       Attach(dialog, &world.dialog);
                                       Attach(dialog, nullptr);
                                       Bind(dialog, world, &world.frame);
                                       Attach(dialog, nullptr);
                                   });
}

DIFF_TEST(TSWinProcOfferJobDialog_Commands, 0x6f5adc) // and 0x6f5aac
{
    OfferStands stands;
    CompareBoth<Offer, OfferWorld>(
        ctx, "commands", "state 4", kAsItIs<OfferWorld>, [](Subject<Offer> &dialog, OfferWorld &world) {
            Bind(dialog, world, &world.frame);
            Attach(dialog, &world.dialog);
            for (uint32_t id : {uint32_t(Offer::kAcceptButton), uint32_t(Offer::kCancelButton), kShownCommand, kHiddenCommand,
                                0xaaabu}) {
                for (Win *window : {&world.dialog, static_cast<Win *>(nullptr)})
                    Command(dialog, 0, window, kCommandButtonClick, id);
                Command(dialog, 0, &world.dialog, 0x5555, id);
                dialog->mState = 0;
            }
        });
    CompareBoth<Offer, OfferWorld>(ctx, "shown", "winMgr.DoModal(dialog)", kAsItIs<OfferWorld>,
                                   [](Subject<Offer> &dialog, OfferWorld &world) {
                                       world.modal = [&] {
                                           Command(dialog, 0, &world.dialog, kCommandButtonClick, Offer::kAcceptButton);
                                       };
                                       Bind(dialog, world, &world.frame);
                                       Log("shown " + N(dialog.CallFace<bool>(0xc, 8)));
                                       LogState(dialog);
                                   });
}
