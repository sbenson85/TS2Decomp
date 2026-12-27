// Differential tests for the secondary aspiration's chooser (docs/subsystems/ui-game.md):
//   - cTSWinProcSecondaryAspirationChooser  (0x90 bytes, vtables 0xe02b18, +0x14 0xe02b98, +0x18 0xe02bac)
//   - the loading and the modal run of its base, cTSWinProcBaseUIDialog (0x7baac4, 0x7baa5c), and that class's deleting
//     destructor (0x7baa3d); tests/ui_game_hub_bases.cpp has the rest of it
//   - SetSecondaryAspiration (0x54b770)
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it (tests/ui_vacation_dialogs_fx.h); functions without a slot are called at their RVA, on our
// side through their hook row. Stood in on both sides: the image functions, the UI scripts' loader, the constructor of
// cTSWinProcWantsCatalog (0x7c0358; tests/ui_winproc_wants_catalog.cpp), which gives a fake, and the expansions' options
// (0xb394b0). The portrait is a real cTSWinProcThumbnail.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - 0x7d74be (at 0x7d76f8), 0x7d6f07 (at 0x7d73e9), 0x7d7d2f (at 0x7d7ed2), 0x7d6c3a (at 0x7d6ce0),
//     0x7d691f (at 0x7d6a4e), 0x7d67f7 (at 0x7d689f): getters without an effect are not compared, neither how often nor
//     in which order they are asked; their answers show in what the code does.
//   - 0x7d74be: the portrait gets SetUseSmallIcon(false) twice (at 0x7d78d2 and 0x7d78da), ours once: a plain store of the
//     same value.
//   - 0x7d659e: the words the constructor leaves as the block had them (+0x50..+0x5b, +0x7c, +0x88, +0x8c; its last store
//     is at 0x7d6624) are not compared. The fixture sets them to ours on the original's side.
//   - 0x7d6c3a (ShowBenefit) without a picture measures a null one at 0x7d6cc6; not run. Ours keeps the icon's last one.
// Preconditions (the original reads through these unchecked): the three benefits' buttons and icons of the script
// (0x7d74be, 0x7d6c3a), a person when the choice is accepted (0x7d6e88), a neighbour with a name when there is a person
// (0x7d74be), a parent of the panel (0x7d6f07, 0x7d7d2f).
#include "ui_winproc_lta_rewards_fx.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZTimerService.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcSecondaryAspirationChooser.h"
#include "ui/cTSWinProcSetAspirationDialog.h"
#include "ui/cTSWinProcThumbnail.h"
#include "ui/cTSWinProcWantsCatalog.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using Chooser = cTSWinProcSecondaryAspirationChooser;

namespace vacdlg {

inline const ClassFacts kChooserFacts{
    0x90, 0x7d659e, 0x7d665a, {{0, 0xe02b18, 31}, {0x14, 0xe02b98, 4}, {0x18, 0xe02bac, 4}}};
template <> inline const ClassFacts &FactsOf<Chooser>() { return kChooserFacts; }

cITSNeighbor *gChosenFor = nullptr; // the neighbour the next chooser is made for

void *MakeChooser(difftest::Context &ctx, Route route, void *memory)
{
    if (route == Route::kOriginal)
        return ctx.Original<void *(__thiscall *)(void *, cITSNeighbor *)>(kChooserFacts.constructor)(memory, gChosenFor);
    return ::new (memory) Chooser(gChosenFor);
}
// What the original's constructor leaves unset.
void SetUnset(Chooser *chooser)
{
    chooser->mAspiration = 0;
    chooser->mSecondaryAspiration = Chooser::kNotChosen;
    chooser->mPanelMargin = 0;
    chooser->mPanelMove = Chooser::kPanelIn;
    chooser->mLastTick = 0;
    chooser->mAutoCancelAfter = 30000;
    chooser->mShownAt = 0;
}

// As the others' subjects, with the constructor's argument.
template <> class Subject<Chooser> {
public:
    Subject(difftest::Context &ctx, Route itsRoute) : route(itsRoute), mCtx(ctx)
    {
        std::memset(mMemory, 0, sizeof mMemory);
        MakeChooser(ctx, route, mMemory);
        if (route == Route::kOriginal) SetUnset(get());
        if (route != Route::kHooked) return;
        for (const FaceTable &face : kChooserFacts.faces) {
            difftest::NotCounted quiet;
            mTables.push_back(std::make_unique<hookedtable::HookedTable>(face.rva, face.slots));
            const uint32_t word = mTables.back()->Word();
            std::memcpy(mMemory + face.offset, &word, sizeof word);
        }
    }
    Subject(const Subject &) = delete;
    Subject &operator=(const Subject &) = delete;
    ~Subject()
    {
        if (route == Route::kOriginal) mCtx.Original<void(__thiscall *)(void *)>(kChooserFacts.destructor)(mMemory);
        else get()->~Chooser();
        difftest::NotCounted quiet;
        std::vector<std::unique_ptr<hookedtable::HookedTable>>().swap(mTables);
    }
    Chooser *get() { return reinterpret_cast<Chooser *>(mMemory); }
    Chooser *operator->() { return get(); }
    template <class R, class... A> R Call(unsigned slot, A... a) { return CallSlot<R>(mMemory, slot, a...); }
    template <class R, class... A> R CallFace(uint32_t offset, unsigned slot, A... a)
    {
        return CallSlot<R>(mMemory + offset, slot, a...);
    }

    const Route route;

private:
    difftest::Context &mCtx;
    alignas(8) uint8_t mMemory[sizeof(Chooser)];
    std::vector<std::unique_ptr<hookedtable::HookedTable>> mTables;
};

} // namespace vacdlg

using namespace ltafx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSecondaryAspirationChooser+0", Chooser::kOriginalVTable, &Chooser::OwnVTable},
    {"cTSWinProcSecondaryAspirationChooser+14", Chooser::kOriginalFaceVTable, &Chooser::OwnFaceVTable},
    {"cTSWinProcSecondaryAspirationChooser+18", Chooser::kOriginalFilterVTable, &Chooser::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPanel = 0x0da39a45, kNameLabel = 0x2d9b8e78, kPortraitWindow = 0x2d9c8c9e, kWantsWindow = 0xcda395bb,
                   kTitle = 0x4d9b8e8f, kDescription = 0xcda394ca, kBackground = 1;
constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint32_t kFace = 0x14, kFilterFace = 0x18;

// ---- the chooser's world ---------------------------------------------------------------------------------------------

struct ChooserWorld : SimWorld {
    Win host{"host", 2}, dialog{"dialog", 1}, name{"name", kNameLabel}, portrait{"portraitWindow", kPortraitWindow},
        wantsHost{"wantsHost", kWantsWindow};
    Button accept{"accept", Chooser::kAcceptId}, cancel{"cancel", Chooser::kCancelId};
    std::vector<Button *> benefitButtons, aspirationButtons;
    std::vector<Bitmap *> benefitIcons;
    Win frame{"panelFrame", 0x55}, panel{"panel", kPanel}, title{"panelTitle", kTitle}, background{"background", kBackground};
    TextControl description{"panelText", kDescription};
    Bitmap thumb{"thumb", cTSWinProcThumbnail::kControlThumbBmp};
    // fakes: cTSWinProcWantsCatalog's own face and its cIGZWinProc
    Obj wants{"wants"}, wantsProc{"wantsProc"};
    Win wantsWindow{"wantsWindow", 0};
    // fakes: cIGZTimerService, cIGZCmdLine
    Obj timer{"timer"}, commandLine{"commandLine"};
    bool hasTimer = true, cheats = false, timeoutSwitch = false, nightlife = true;
    uint32_t now = 5000;
    int32_t area[4] = {};

    explicit ChooserWorld(difftest::Context &ctx) : SimWorld(ctx)
    {
        gLogReleases = false;
        gChosenFor = neighbor->As<cITSNeighbor>();
        scripts[Chooser::kScriptInstance] = &dialog;
        dialog.parent = &host;
        dialog.width = 300, dialog.height = 260;
        for (Win *window : {&host, &dialog, &name, &portrait, &wantsHost, &frame, &panel, &title, &background, &wantsWindow})
            Watch(*window);
        for (Control *control : std::initializer_list<Control *>{&accept, &cancel, &description, &thumb}) Watch(*control);
        for (const Obj *object : std::initializer_list<const Obj *>{&wants, &wantsProc, &timer, &commandLine, &messageServer})
            watched.push_back(object);
        dialog.children = {&accept, &cancel, &name, &portrait, &wantsHost, &frame};
        for (uint32_t i = 0; i < 3; ++i) {
            const uint32_t id = 0x8002 + 0x1000 * i;
            benefitButtons.push_back(&Make<Button>("benefit" + N(i), id));
            Bitmap &icon = Make<Bitmap>("benefitIcon" + N(i), id + 1);
            icon.window.width = icon.window.height = 32;
            icon.window.screen[0] = 40 + static_cast<int32_t>(i);
            benefitButtons.back()->window.screen[0] = 30 + static_cast<int32_t>(i);
            benefitIcons.push_back(&icon);
            Watch(benefitButtons.back()->window);
            Watch(icon.window);
            dialog.children.push_back(benefitButtons.back());
            dialog.children.push_back(&icon);
        }
        for (uint32_t i = 0; i < Chooser::kAspirationButtonCount; ++i) {
            aspirationButtons.push_back(&Make<Button>("aspiration" + N(i), Chooser::kFirstAspirationButton + i));
            Watch(aspirationButtons.back()->window);
            dialog.children.push_back(aspirationButtons.back());
        }

        frame.children = {&panel};
        frame.width = 301, frame.height = 170;
        panel.parent = &frame;
        panel.width = 210, panel.height = 180;
        panel.children = {&title, &description, &background};
        title.left = 3, title.top = 4, title.width = 97, title.height = 33;
        title.On<90, 1>([this, others = title.on[90]](const uint32_t *a) {
            title.height += 5; // it grows with its caption
            return others(a);
        });
        description.window.left = 17, description.window.top = 9;
        description.On<5, 2>([this](const uint32_t *a) {
            Log("panelText.SizeToText(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")");
            description.window.height = 55;
            return 1u;
        });
        // The panel moves for real.
        panel.On<56, 0>([this](const uint32_t *) {
            area[0] = panel.left, area[1] = panel.top, area[2] = panel.left + panel.width, area[3] = panel.top + panel.height;
            return U(area);
        });
        panel.On<63, 1>([this](const uint32_t *a) {
            const auto *to = reinterpret_cast<const int32_t *>(a[0]);
            panel.left = to[0], panel.top = to[1], panel.width = to[2] - to[0], panel.height = to[3] - to[1];
            Log("panel.SetArea(" + N(to[0]) + "," + N(to[1]) + "," + N(to[2]) + "," + N(to[3]) + ")");
            return 0u;
        });
        panel.On<76, 3>([](const uint32_t *a) {
            Log("panel.ConvertPointTo(" + NameOf(a[0]) + ")");
            *reinterpret_cast<int32_t *>(a[1]) += 12;
            *reinterpret_cast<int32_t *>(a[2]) += 7;
            return 1u;
        });

        wants.faces[cIGZWinProc::kIid] = &wantsProc;
        wants.On<3, 0>([this](const uint32_t *) { return U(&wantsWindow); });
        wants.On<4, 1>([this](const uint32_t *a) {
            Log("wants.ShowAspiration(" + X(a[0]) + ")");
            wantsWindow.height = 60 + static_cast<int32_t>(a[0] & 0x1ff); // as many wants as it has
            return 1u;
        });
        wantsProc.On<6, 2>([](const uint32_t *) { return Log("wantsProc attached"), 1u; });
        wantsWindow.left = 31, wantsWindow.top = 5, wantsWindow.width = 169, wantsWindow.height = 100;

        // The portrait: the Sim's person data has the picture.
        portrait.children = {&thumb};
        Obj &data = neighbor->names;
        watched.push_back(&data);
        data.On<38, 0>([](const uint32_t *) { return 1u; }); // a Sim
        thumbnails.On<10, 7>([this](const uint32_t *a) {
            Log("thumbnail of " + NameOf(a[0]) + ", " + N(a[1]) + " x " + N(a[2]) + ", small " + N(a[6] & 0xff));
            return Make<Buffer>("thumbnail", a[1], a[2]).Query(a[3], a[4]);
        });

        framework.On<21, 0>([this](const uint32_t *) { return U(&commandLine); });
        framework.On<5, 3>([this, others = framework.on[5]](const uint32_t *a) {
            if (a[0] == 0x04fa845b && a[1] == 0x652294c7) { // cIGZMessageServer2, for the portrait
                ++messageServer.refs;
                Put(a[2], &messageServer);
                return 1u;
            }
            if (a[0] != cGZTimerService::kServiceId || a[1] != cIGZTimerService::kIid) return others(a);
            if (hasTimer) ++timer.refs;
            Put(a[2], hasTimer ? &timer : nullptr);
            return hasTimer ? 1u : 0u;
        });
        timer.Get<3>(now);
        globals.On<31, 0>([this](const uint32_t *) { return Junk(cheats); });
        commandLine.On<9, 1>([this](const uint32_t *a) {
            Log(std::string("commandLine.IsSwitchPresent(") + Text(a[0]) + ")");
            return Junk(timeoutSwitch);
        });

        for (uint16_t entry = 1; entry < 0x30; ++entry) Text_(kTextGroup, 0x91, entry, "text " + N(entry));
        Text_(kTextGroup, 0xc9, 9, "What %s wants, he says");
        Text_(kTextGroup, 0xc9, 10, "What %s wants, she says");
        properties.clear();
    }
    ~ChooserWorld() { gChosenFor = nullptr; }
    void ForgetBenefits()
    {
        difftest::NotCounted quiet;
        records.clear();
    }
    void ForgetPictures()
    {
        difftest::NotCounted quiet;
        pictures.clear();
    }
};
ChooserWorld &TheWorld() { return *static_cast<ChooserWorld *>(gWorld); }

using Tweak = std::function<void(ChooserWorld &)>;
const Tweak kPlain = [](ChooserWorld &) {};

// The catalog's constructor, on both sides: the block goes back, a fake takes its place.
void *__fastcall StandWantsCatalog(void *block)
{
    ::operator delete(block);
    return reinterpret_cast<uint8_t *>(&TheWorld().wants) - 0x160;
}
uint32_t __cdecl StandIsOptionSet(uint32_t index)
{
    if (index != 2) Log("option " + N(static_cast<int32_t>(index)));
    return Junk(TheWorld().nightlife);
}
struct ChooserStands : SimStands {
    shape::CodePatch wantsCatalog{0x7c0358u, shape::CodeOf(&StandWantsCatalog)};
    shape::CodePatch ourWantsCatalog{const_cast<uint8_t *>(&cTSWinProcWantsCatalog_Constructor),
                                     shape::CodeOf(&StandWantsCatalog)};
    shape::StandIn optionSet{0xb394b0, &appinit::IsOptionSet, &StandIsOptionSet};
};

void LogChooser(Chooser *chooser)
{
    difftest::NotCounted quiet;
    std::string benefits;
    for (int i = 0; i < 3; ++i)
        benefits += " " + NameOf(U(chooser->mBenefitButtons[i].Get())) + "/" + NameOf(U(chooser->mBenefitIcons[i].Get()));
    Log("window " + NameOf(U(chooser->mWindow.mObject)) + "/" + NameOf(U(chooser->mDialog.Get())) + ", buttons " +
        NameOf(U(chooser->mAcceptButton.Get())) + "/" + NameOf(U(chooser->mCancelButton.Get())) + benefits + ", panel " +
        NameOf(U(chooser->mPanel.Get())) + ", of " + NameOf(U(chooser->mNeighbor.Get())) + "/" +
        NameOf(U(chooser->mPerson.Get())));
    Log("aspirations " + X(static_cast<uint16_t>(chooser->mAspiration)) + "/" +
        X(static_cast<uint16_t>(chooser->mSecondaryAspiration)) + ", popup " + N(static_cast<bool>(chooser->mPopup)) +
        ", portrait " + N(static_cast<bool>(chooser->mPortrait)) + ", wants " + NameOf(U(chooser->mWants.Get())) + ", timer " +
        NameOf(U(chooser->mTimer.Get())) + ", controls " + N(static_cast<bool>(chooser->mControls)) + ", running " +
        N(chooser->mIsRunning));
    const cTSCameraSmoothFloat &left = chooser->mPanelLeft;
    const auto bits = [](float value) {
        uint32_t word;
        std::memcpy(&word, &value, sizeof word);
        return X(word);
    };
    Log("panel at " + bits(left.mCurrent) + " to " + bits(left.mTarget) + " by " + N(left.mSteps) + " " +
        bits(left.mMinChangeSq) + " " + bits(left.mMinChange) + " " + N(left.mStarted) + ", move " + N(chooser->mPanelMove) +
        ", margin " + N(chooser->mPanelMargin) + ", tick " + N(chooser->mLastTick) + ", timeout " +
        N(chooser->mAutoCancelAfter) + " from " + N(chooser->mShownAt));
}

void Attach(Subject<Chooser> &chooser, ChooserWorld &world)
{
    WindowMessage message{};
    Log("attached " + N(chooser.Call<bool>(6, &world.dialog, &message)));
}
void Close(Subject<Chooser> &chooser, ChooserWorld &world)
{
    WindowMessage message{};
    Log("detached " + N(chooser.Call<bool>(7, &world.dialog, &message)));
    world.LogInventory();
}

template <class Scenario>
void CompareChooser(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                    Scenario scenario)
{
    Compare<Chooser, ChooserWorld>(ctx, what, expected, tweak, scenario);
}

// The three routes to a function that is neither a slot nor a member of the chooser.
template <class Fn> Fn AtRoute(difftest::Context &ctx, Route route, uint32_t rva)
{
    if (route == Route::kOriginal) return ctx.Original<Fn>(rva);
    const HookSpec *const hook = hookedtable::HookAt(rva);
    if (!hook) std::abort(); // no such row: the test is wrong
    return reinterpret_cast<Fn>(hook->replacement);
}

void FillChooser(Chooser &chooser, World &world)
{
    Fill(world, chooser.mControls, "controls");
    chooser.mWindow.mObject = world.Make<Obj>("window").As<ifaces::cIGZWin>();
    static_cast<cIGZUnknown *>(chooser.mWindow.mObject)->AddRef();
    Fill(world, chooser.mDialog, "dialogWindow");
    Fill(world, chooser.mAcceptButton, "acceptButton");
    Fill(world, chooser.mCancelButton, "cancelButton");
    for (int i = 0; i < 3; ++i) {
        Fill(world, chooser.mBenefitButtons[i], ("button" + N(i)).c_str());
        Fill(world, chooser.mBenefitIcons[i], ("icon" + N(i)).c_str());
    }
    Fill(world, chooser.mPanel, "panelWindow");
    Fill(world, chooser.mPopup, "popup");
    Fill(world, chooser.mTimer, "timerService");
    Fill(world, chooser.mPortrait, "portrait");
    Fill(world, chooser.mWants, "wantsCatalog");
}

} // namespace

DIFF_TEST(TSWinProcSecondaryAspirationChooser_Lifetime, 0x7d659e) // and 0x7d665a, 0x7d67d5, 0x7d6eba, 0x7d6de1
{
    ChooserStands stands;
    // Either side's constructor with either side's destructor.
    const Variant<ChooserWorld> sims[] = {
        {"on the lot", kPlain},
        {"elsewhere", [](ChooserWorld &w) { w.selected = nullptr; }},
        {"nobody", [](ChooserWorld &) { gChosenFor = nullptr; }},
    };
    for (const auto &sim : sims) {
        std::vector<std::string> expected;
        for (int way = 0; way < 4; ++way) {
            ChooserWorld world(ctx);
            sim.tweak(world);
            gLog.clear();
            alignas(8) uint8_t memory[sizeof(Chooser)];
            std::memset(memory, 0xcd, sizeof memory);
            difftest::AllocationCounter counter;
            MakeChooser(ctx, (way & 1) ? Route::kOurs : Route::kOriginal, memory);
            auto *const chooser = reinterpret_cast<Chooser *>(memory);
            if (way & 1) {
                ++ctx.cases;
                if (chooser->mAspiration != 0 || chooser->mSecondaryAspiration != -1 || chooser->mPanelMargin != 0 ||
                    chooser->mPanelMove != Chooser::kPanelIn || chooser->mLastTick != 0 ||
                    chooser->mAutoCancelAfter != 30000 || chooser->mShownAt != 0)
                    ctx.Fail("what the original leaves unset");
            }
            SetUnset(chooser);
            LogChooser(chooser);
            FillChooser(*chooser, world);
            gLogReleases = true;
            if (way & 2) chooser->~Chooser();
            else ctx.Original<void(__thiscall *)(void *)>(kChooserFacts.destructor)(memory);
            gLogReleases = false;
            world.LogReferences();
            ++ctx.cases;
            if (counter.Blocks() != 0) ctx.Fail("%s: blocks left (way %d)", sim.name, way);
            if (way == 0) {
                expected = gLog;
                if (expected.size() < 10) ctx.Fail("%s: nothing let go", sim.name);
            } else {
                SameLogs(ctx, std::string("lifetime, ") + sim.name + ", way " + N(way), expected, gLog);
            }
        }
    }
    // The deleting destructor.
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (Route route : kRoutes) {
            ChooserWorld world(ctx);
            gLog.clear();
            difftest::AllocationCounter counter;
            void *const memory = ::operator new(sizeof(Chooser));
            MakeChooser(ctx, route, memory);
            FillChooser(*static_cast<Chooser *>(memory), world);
            gLogReleases = true;
            bool freed;
            void *result;
            {
                difftest::FreeRecorder frees;
                result = AtRoute<void *(__thiscall *)(void *, uint32_t)>(ctx, route, 0x7d67d5)(memory, flags);
                frees.Stop();
                freed = frees.Freed(memory);
            }
            gLogReleases = false;
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
            ++ctx.cases;
            if (counter.Blocks() != 0) ctx.Fail("deleting: blocks left (%s, flags %u)", RouteName(route), flags);
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, "deleting (" + std::string(RouteName(route)) + ")", original, gLog);
        }
        ++ctx.cases;
        if (original.back() != ((flags & 1) ? "itself, freed" : "itself, kept")) ctx.Fail("flags %u", flags);
    }
    // The interfaces, through every face.
    CompareChooser(ctx, "interfaces", "0x93f25999: 1 +20", kPlain, [](Subject<Chooser> &chooser, ChooserWorld &) {
        Log("script " + X(chooser.Call<uint32_t>(25)));
        chooser.Call<uint32_t>(1);
        for (uint32_t offset : {0u, kFace, kFilterFace}) {
            for (uint32_t iid : {1u, static_cast<uint32_t>(cIGZWinProc::kIid), 0x999u, 0x34a1b5u, 0x93f25999u}) {
                void *out = nullptr;
                const bool known = chooser.CallFace<bool>(offset, 0, iid, &out);
                Log(X(iid) + ": " + N(known) + (out ? " +" + N(static_cast<int32_t>(U(out) - U(chooser.get()))) : ""));
                if (known) Log("references " + N(static_cast<int32_t>(chooser.CallFace<uint32_t>(offset, 2))));
            }
            Log("nowhere to put it: " + N(chooser.CallFace<bool>(offset, 0, 0x93f25999u, static_cast<void *>(nullptr))));
            Log("references " + N(static_cast<int32_t>(chooser.CallFace<uint32_t>(offset, 1))));
        }
    });
}

DIFF_TEST(TSWinProcSecondaryAspirationChooser_Attach, 0x7d74be) // and 0x7d67f7, 0x7d6c3a
{
    ChooserStands stands;
    const auto aspirations = [](uint16_t primary, int16_t secondary) {
        return [=](ChooserWorld &w) {
            w.TokenOf(kSecondaryToken)->SetProperty(0, secondary);
            w.person.data[kDataAspirations] = static_cast<uint16_t>(secondary > 0 ? primary | secondary : primary);
        };
    };
    const auto without = [](uint32_t id) { return [id](ChooserWorld &w) { Remove(w.dialog, id); }; };
    std::vector<Variant<ChooserWorld>> variants = {
        {"as it is", kPlain},
        {"a woman", [](ChooserWorld &w) { w.person.data[0x41] = 1; }},
        {"neither", [](ChooserWorld &w) { w.person.data[0x41] = 2; }},
        {"no aspiration", aspirations(0, -1)},
        {"a secondary one of 0", aspirations(4, 0)},
        {"only a secondary one", aspirations(0, 0x10)},
        {"no inventory token", [](ChooserWorld &w) { w.DropToken(kSecondaryToken); }},
        {"Bigfoot", [](ChooserWorld &w) { w.person.data[0x54] = 0x200; }},
        {"another monster", [](ChooserWorld &w) { w.person.data[0x54] = 0xfdff; }},
        {"no Nightlife", [](ChooserWorld &w) { w.nightlife = false; }},
        {"not on the lot", [](ChooserWorld &w) {
             w.selected = nullptr;
             w.neighbor->On<16, 1>([](const uint32_t *) { return 0x33330000u; });
         }},
        {"Bigfoot, not on the lot", [](ChooserWorld &w) {
             w.selected = nullptr;
             w.neighbor->On<16, 1>([](const uint32_t *a) { return 0x33330000u | (a[0] == 0x54 ? 0x200 : 0); });
         }},
        {"nobody", [](ChooserWorld &) { gChosenFor = nullptr; }},
        {"no timer", [](ChooserWorld &w) { w.hasTimer = false; }},
        {"no benefits' object", [](ChooserWorld &w) { w.records.clear(); }},
        {"no accept button", without(Chooser::kAcceptId)},
        {"no cancel button", without(Chooser::kCancelId)},
        {"no name", without(kNameLabel)},
        {"no portrait", without(kPortraitWindow)},
        {"no place for the wants", without(kWantsWindow)},
        {"wants that are no window procedure", [](ChooserWorld &w) { w.wants.faces.clear(); }},
        {"no panel", [](ChooserWorld &w) { Remove(w.frame, kPanel); }},
        {"no aspiration buttons", [](ChooserWorld &w) {
             for (uint32_t i = 0; i < 9; ++i) Remove(w.dialog, Chooser::kFirstAspirationButton + i);
         }},
    };
    for (uint32_t bit = 0; bit < 11; ++bit) {
        const auto one = static_cast<uint16_t>(1u << bit);
        variants.push_back({"one bit as the primary", aspirations(one, -1)});
        variants.push_back({"one bit as the secondary", aspirations(one == 1 ? 2 : 1, static_cast<int16_t>(one))});
    }
    for (size_t i = 0; i < variants.size(); ++i) {
        CompareChooser(ctx, std::string("attach: ") + variants[i].name + " (" + N(static_cast<int32_t>(i)) + ")",
                       "attached 1", variants[i].tweak, [](Subject<Chooser> &chooser, ChooserWorld &world) {
                           chooser->mAspiration = 4; // whatever it had
                           Attach(chooser, world);
                           LogChooser(chooser.get());
                           Log("again");
                           Attach(chooser, world);
                           gLogReleases = true;
                           Close(chooser, world); // the rest goes with the destructor
                           LogChooser(chooser.get());
                       });
    }
    CompareChooser(ctx, "attach: no window", "attached 0", kPlain, [](Subject<Chooser> &chooser, ChooserWorld &world) {
        WindowMessage message{};
        Log("attached " + N(chooser.Call<bool>(6, static_cast<void *>(nullptr), &message)));
        LogChooser(chooser.get());
        Attach(chooser, world);
        Log("attached " + N(chooser.Call<bool>(6, static_cast<void *>(nullptr), &message)));
        LogChooser(chooser.get());
    });
}

DIFF_TEST(TSWinProcSecondaryAspirationChooser_Commands, 0x7d6de7) // and 0x7d7d0b, 0x7d7462, 0x7d67f7
{
    ChooserStands stands;
    const auto command = [](Subject<Chooser> &chooser, uint32_t kind, uint32_t id) {
        WindowMessage message = Message(WindowMessage::kCommand, kind, id);
        Log("command " + X(id) + ": " + N(chooser.Call<bool>(13, static_cast<void *>(nullptr), &message)));
        LogChooser(chooser.get());
    };
    for (uint32_t first = 0; first < 9; ++first) {
        CompareChooser(ctx, "aspiration buttons from " + N(static_cast<int32_t>(first)), "command 0xcdc0003: 0", kPlain,
                       [&](Subject<Chooser> &chooser, ChooserWorld &world) {
                           Attach(chooser, world);
                           for (uint32_t i = 0; i < 9; ++i) { // each twice: the panel goes back
                               const uint32_t id = Chooser::kFirstAspirationButton + (first + i) % 9;
                               command(chooser, 0x287259f6, id);
                               if (i % 2) command(chooser, 0x287259f6, id);
                               if (i % 3 == 0) command(chooser, 0x287259f6, id);
                           }
                           Close(chooser, world);
                       });
    }
    CompareChooser(ctx, "the primary one's button", "command 0xcdc0003: 0", kPlain,
                   [&](Subject<Chooser> &chooser, ChooserWorld &world) {
                       Attach(chooser, world);
                       for (uint32_t move = 0; move < 4; ++move) {
                           chooser->mPanelMove = move;
                           command(chooser, 0x287259f6, 0xcdc0003);
                       }
                       Close(chooser, world);
                   });
    for (const bool there : {true, false}) {
        CompareChooser(ctx, std::string("other ids") + (there ? "" : ", nobody"), "command 0x5: 0",
                       [there](ChooserWorld &) {
                           if (!there) gChosenFor = nullptr;
                       },
                       [&](Subject<Chooser> &chooser, ChooserWorld &world) {
                           Attach(chooser, world);
                           chooser->mSecondaryAspiration = -1;
                           for (uint32_t id : {0u, 5u, 0xa002u, 0x9fffu, 0x2edc88f8u, 0xcdc0000u, 0xcdc0010u, 0xcdc0011u,
                                               0xcdc0020u, 0xfcdc0001u, 0x4dc0001u, 0x8dc0001u, 0xcd80001u, 0xcdc0001u})
                               command(chooser, 0x287259f6, id);
                           command(chooser, 7, 0xcdc0002);
                           Close(chooser, world);
                       });
    }
    for (int16_t secondary : {-1, 0, 1, 0x40, 0x41, 0x100, -2}) {
        for (int variant = 0; variant < 3; ++variant) {
            CompareChooser(ctx, "accept button for " + N(secondary) + ", " + N(variant), "to accept", kPlain,
                           [&](Subject<Chooser> &chooser, ChooserWorld &world) {
                               Attach(chooser, world);
                               if (variant == 1) chooser->mAcceptButton = nullptr;
                               if (variant == 2) chooser->mCancelButton = nullptr;
                               chooser->mSecondaryAspiration = secondary;
                               Log("to accept " + N(CallAt<bool>(ctx, chooser, 0x7d7462)));
                               Close(chooser, world);
                           });
        }
    }
}

DIFF_TEST(TSWinProcSecondaryAspirationChooser_Accept, 0x7d6e88)
{
    ChooserStands stands;
    for (const bool hasToken : {true, false}) {
        for (int16_t secondary : {1, 0x20, -1}) {
            CompareChooser(ctx, "accept " + N(secondary) + ", " + N(hasToken), "sim.SetPersonData(0x2e",
                           [hasToken](ChooserWorld &w) {
                               if (!hasToken) w.DropToken(kSecondaryToken);
                           },
                           [secondary](Subject<Chooser> &chooser, ChooserWorld &world) {
                               Attach(chooser, world);
                               chooser->mSecondaryAspiration = secondary;
                               WindowMessage message = Message(WindowMessage::kCommand, 0x287259f6, Chooser::kAcceptId);
                               Log("accepted " + N(chooser.Call<bool>(13, &world.dialog, &message)));
                               Log("accepted " + N(chooser.Call<bool>(27)));
                               Close(chooser, world);
                           });
        }
    }
    CompareChooser(ctx, "give up", "winMgr.SendInputEvent(0xf,dialog,0)", kPlain,
                   [](Subject<Chooser> &chooser, ChooserWorld &world) {
                       Attach(chooser, world);
                       chooser->mSecondaryAspiration = 1;
                       Log("given up " + N(chooser.Call<bool>(26, Chooser::kCancelId + 0u)));
                       Close(chooser, world);
                   });
}

// ---- the panel and the benefits --------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcSecondaryAspirationChooser_ShowAspiration, 0x7d6f07)
{
    ChooserStands stands;
    struct Case {
        std::string name;
        int16_t secondary;
        Tweak tweak;
    };
    std::vector<Case> cases = {
        {"none", -1, kPlain},
        {"0", 0, kPlain},
        {"two", 3, kPlain},
        {"no title", 1, [](ChooserWorld &w) { Remove(w.panel, kTitle); }},
        {"no description", 1, [](ChooserWorld &w) { Remove(w.panel, kDescription); }},
        {"no background", 1, [](ChooserWorld &w) { Remove(w.panel, kBackground); }},
        {"a frame that is high enough", 1, [](ChooserWorld &w) { w.frame.height = 1000; }},
        {"a frame as high as the panel", 1, [](ChooserWorld &w) { w.frame.height = 254, w.panel.top = 1; }},
    };
    for (uint32_t bit = 0; bit < 11; ++bit)
        cases.push_back({"bit " + N(static_cast<int32_t>(bit)), static_cast<int16_t>(1 << bit), kPlain});
    for (const Case &c : cases) {
        CompareChooser(ctx, "show aspiration: " + c.name, "panel.SetHeight(", c.tweak,
                       [&ctx, &c](Subject<Chooser> &chooser, ChooserWorld &world) {
                           Attach(chooser, world);
                           chooser->mSecondaryAspiration = c.secondary;
                           for (int time = 0; time < 2; ++time) CallAt<void>(ctx, chooser, 0x7d6f07);
                           Log("without wants");
                           chooser->mWants = nullptr;
                           CallAt<void>(ctx, chooser, 0x7d6f07);
                           Log("without a panel");
                           chooser->mPanel = nullptr;
                           CallAt<void>(ctx, chooser, 0x7d6f07);
                           Close(chooser, world);
                       });
    }
}

DIFF_TEST(TSWinProcSecondaryAspirationChooser_Tick, 0x7d7d2f) // and 0x7d6f07
{
    ChooserStands stands;
    const auto tick = [&](const std::string &what, const std::string &expected,
                          std::function<void(Chooser &, ChooserWorld &)> prepare) {
        CompareChooser(ctx, "tick: " + what, expected, kPlain, [&](Subject<Chooser> &chooser, ChooserWorld &world) {
            Attach(chooser, world);
            chooser->mLastTick = 4980;
            prepare(*chooser.get(), world);
            for (int i = 0; i < 4; ++i) {
                Log("ticked " + N(chooser.Call<bool>(24, &world.dialog)));
                LogChooser(chooser.get());
                world.now += 40;
            }
            Close(chooser, world);
        });
    };
    for (uint32_t move : {0u, 1u, 2u, 3u}) {
        for (int16_t aspiration : {0, 4}) {
            for (float left : {0.0f, 37.5f, 91.0f}) {
                tick("move " + N(move) + " of " + N(aspiration) + " from " + N(static_cast<int32_t>(left)), "ticked 1",
                     [=](Chooser &chooser, ChooserWorld &) {
                         chooser.mPanelMove = move;
                         chooser.mAspiration = aspiration;
                         chooser.mPanelLeft.mCurrent = left;
                     });
            }
            tick("not started, move " + N(move) + " of " + N(aspiration), "ticked 1", [=](Chooser &chooser, ChooserWorld &) {
                chooser.mPanelMove = move;
                chooser.mAspiration = aspiration;
                chooser.mPanelLeft.mStarted = false;
                chooser.mPanelLeft.mCurrent = 12.0f;
            });
        }
    }
    for (int32_t width : {150, 227, 228, 229, 400}) {
        tick("a dialog " + N(width) + " wide", "dialog.SetSize(", [=](Chooser &chooser, ChooserWorld &world) {
            world.dialog.width = width;
            chooser.mPanelLeft.mCurrent = 6.0f;
        });
    }
    tick("no timer", "ticked 1", [](Chooser &chooser, ChooserWorld &) { chooser.mTimer = nullptr; });
    tick("no panel", "ticked 1", [](Chooser &chooser, ChooserWorld &) { chooser.mPanel = nullptr; });
    // The unattended end.
    for (bool cheats : {false, true}) {
        for (bool on : {false, true}) {
            for (uint32_t shownAt : {0u, 1u, 4000u, 5000u}) {
                for (uint32_t after : {999u, 1000u, 1001u, 30000u}) {
                    tick("cheats " + N(cheats) + " switch " + N(on) + " shown at " + N(shownAt) + " for " + N(after), "ticked 1",
                         [=](Chooser &chooser, ChooserWorld &world) {
                             world.cheats = cheats;
                             world.timeoutSwitch = on;
                             chooser.mShownAt = shownAt;
                             chooser.mAutoCancelAfter = after;
                         });
                }
            }
        }
    }
    CompareChooser(ctx, "tick: before the window", "ticked 1", kPlain, [](Subject<Chooser> &chooser, ChooserWorld &world) {
        Log("ticked " + N(chooser.Call<bool>(24, &world.dialog)));
    });
}

DIFF_TEST(TSWinProcSecondaryAspirationChooser_Benefits, 0x7d67f7) // and 0x7d6c02, 0x7d6c3a
{
    ChooserStands stands;
    CompareChooser(ctx, "benefits", "benefitIcon2.SetImage", kPlain, [&ctx](Subject<Chooser> &chooser, ChooserWorld &world) {
        Attach(chooser, world);
        for (int32_t secondary : {-1, 0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x18, -2}) {
            Log("of " + N(secondary));
            chooser->mSecondaryAspiration = static_cast<int16_t>(secondary);
            CallAt<void>(ctx, chooser, 0x7d67f7);
        }
        std::string line = "aspirations:"; // every run of the same answer
        uint32_t last = 0xffffffff;
        for (uint32_t bits = 0; bits < 0x10000; ++bits) {
            const uint32_t index = CallAt<uint16_t>(ctx, chooser, 0x7d6c02, 0x77770000u | bits);
            if (index != last) line += " " + X(bits) + ":" + N(static_cast<int32_t>(index));
            last = index;
        }
        Log(line);
        Log("one by one");
        Bitmap &icon = *world.benefitIcons[1];
        for (uint32_t benefit = 1; benefit < 12; ++benefit)
            Log("shown " + N(CallAt<bool>(ctx, chooser, 0x7d6c3a, &icon, 0x77770000u | benefit, world.benefits)));
        Log("shown " + N(CallAt<bool>(ctx, chooser, 0x7d6c3a, &icon, 3u, static_cast<void *>(nullptr))));
        world.ForgetBenefits();
        CallAt<void>(ctx, chooser, 0x7d67f7);
        Close(chooser, world);
    });

    // Ours alone: without a picture the icon keeps the last one (the original crashes, see above).
    ChooserWorld world(ctx);
    Subject<Chooser> chooser(ctx, Route::kOurs);
    Attach(chooser, world);
    world.ForgetPictures();
    gLog.clear();
    ++ctx.cases;
    if (chooser->ShowBenefit(world.benefitIcons[0]->As<cIGZWinBitmap>(), 3, world.benefits->As<cITSObjectSelector>()))
        ctx.Fail("no picture: shown");
    for (const std::string &line : gLog)
        if (line.find("benefitIcon") != std::string::npos) ctx.Fail("no picture: %s", line.c_str());
    Close(chooser, world);
}

DIFF_TEST(TSWinProcSecondaryAspirationChooser_FilterMessage, 0x7d691f)
{
    ChooserStands stands;
    const auto send = [](Subject<Chooser> &chooser, uint32_t id, void *window) {
        WindowMessage message = Message(id);
        Log("message " + X(id) + ": " + N(chooser.CallFace<bool>(kFilterFace, 3, window, &message)));
        Log(PopupText(chooser->mPopup.Get()));
    };
    for (int32_t secondary : {-1, 0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100}) {
        for (const bool pictures : {true, false}) {
            CompareChooser(ctx, "pointer over the benefits of " + N(secondary) + ", " + N(pictures),
                           secondary < 0 ? "no popup" : "'gives ", kPlain,
                           [&](Subject<Chooser> &chooser, ChooserWorld &world) {
                               Attach(chooser, world);
                               if (!pictures) world.ForgetPictures();
                               chooser->mSecondaryAspiration = static_cast<int16_t>(secondary);
                               send(chooser, WindowMessage::kMouseMove, &world.benefitButtons[0]->window);
                               send(chooser, WindowMessage::kMouseEnter, nullptr);
                               send(chooser, WindowMessage::kMouseEnter, &world.dialog); // no button
                               for (Button *button : world.benefitButtons) {
                                   send(chooser, WindowMessage::kMouseEnter, &button->window);
                                   send(chooser, WindowMessage::kMouseExit, &button->window);
                               }
                               send(chooser, WindowMessage::kMouseEnter, &world.accept.window); // a button of another id
                               Close(chooser, world);
                           });
        }
    }
    CompareChooser(ctx, "leaving first", "message 0x14: 0", kPlain, [&](Subject<Chooser> &chooser, ChooserWorld &world) {
        Attach(chooser, world);
        send(chooser, WindowMessage::kMouseExit, &world.benefitButtons[0]->window);
        world.ForgetBenefits();
        send(chooser, WindowMessage::kMouseEnter, &world.benefitButtons[0]->window); // no benefits to tell of
        Close(chooser, world);
    });
}

// ---- cTSWinProcBaseUIDialog ------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcBaseUIDialog_LoadAndRun, 0x7baac4) // and 0x7baa5c; the folded 0x7d744f
{
    ChooserStands stands;
    const Variant<ChooserWorld> variants[] = {
        {"as it is", kPlain},
        {"no parent", [](ChooserWorld &w) { w.dialog.parent = nullptr; }},
        {"no window procedure to be", [](ChooserWorld &w) { w.dialog.faces.erase(kIidWinGen); }},
        {"no script", [](ChooserWorld &w) { w.scriptsLoad = false; }},
        {"a script that failed halfway", [](ChooserWorld &w) { w.scriptsReport = false; }},
        {"a script without a window", [](ChooserWorld &w) { w.scripts.erase(Chooser::kScriptInstance); }},
        {"no window manager", [](ChooserWorld &w) {
             w.winMgrService = nullptr;
             w.cells.Set(0x10f51ac, nullptr);
         }},
        {"no main window", [](ChooserWorld &w) { w.mainWindow = nullptr; }},
    };
    for (const auto &variant : variants) {
        for (uint32_t answer : {0u, 1u, 0x100u}) {
            CompareChooser(ctx, std::string("load and run: ") + variant.name + ", " + N(answer), "LoadUIScript(0xbb40007",
                           variant.tweak, [&ctx, answer](Subject<Chooser> &chooser, ChooserWorld &world) {
                               {
                                   difftest::NotCounted quiet;
                                   world.dialog.On<70, 4>([](const uint32_t *a) {
                                       Log("dialog.PlaceRelativeTo(" + NameOf(a[0]) + "," + X(a[1]) + "," + N(a[2]) +
                                           "," + N(a[3]) + ")");
                                       return 0u;
                                   });
                                   world.winMgr.On<42, 1>([&](const uint32_t *a) {
                                       Log("winMgr.DoModal(" + NameOf(a[0]) + "), running " + N(chooser->mIsRunning));
                                       return answer;
                                   });
                               }
                               for (int time = 0; time < 2; ++time) {
                                   Log("loaded " + N(CallAt<bool>(ctx, chooser, 0x7baac4)));
                                   Log("shown " + N(chooser.CallFace<bool>(kFace, 3)));
                                   for (uint32_t placement : {0u, 1u, 0x101u})
                                       Log("closed with " + X(CallAt<uint32_t>(ctx, chooser, 0x7baa5c, placement)));
                                   LogChooser(chooser.get());
                               }
                               chooser->mIsRunning = true;
                               Log("running already: " + X(CallAt<uint32_t>(ctx, chooser, 0x7baa5c, 0x100u)));
                               LogChooser(chooser.get());
                               Close(chooser, world);
                           });
        }
    }

    // A derived class's slots 29 and 30 run before the modal loop.
    struct Dialog : cTSWinProcBaseUIDialog {
        uint32_t GetScriptInstance() override { return 0x123; }
        bool LoadWindows() override { return Log("slot 29, running " + N(mIsRunning)), false; }
        void FillDialog() override { Log("slot 30"); }
    };
    std::vector<std::string> original;
    for (Route route : kRoutes) {
        ChooserWorld world(ctx);
        gLog.clear();
        {
            Dialog dialog;
            WindowMessage message{};
            dialog.OnGenMessage5(world.dialog.As<ifaces::cIGZWin>(), &message);
            Log(X(AtRoute<uint32_t(__thiscall *)(void *, uint32_t)>(ctx, route, 0x7baa5c)(&dialog, 0)));
        }
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "slots of a derived class", original, gLog);
    }
    ++ctx.cases;
    if (original.size() != 4) ctx.Fail("slots of a derived class: %zu lines", original.size());
}

DIFF_TEST(TSWinProcBaseUIDialog_DeletingDestructor, 0x7baa3d)
{
    ChooserStands stands;
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (Route route : kRoutes) {
            ChooserWorld world(ctx);
            gLog.clear();
            difftest::AllocationCounter counter;
            // The game's constructor: our class is abstract.
            auto *const memory = static_cast<uint8_t *>(::operator new(cTSWinProcBaseUIDialog::kSize));
            ctx.Original<void *(__thiscall *)(void *)>(0x7baa07)(memory);
            Obj *const controls = &world.Make<Obj>("controls"), *const window = &world.Make<Obj>("window");
            controls->refs = window->refs = 1;
            std::memcpy(memory + 8, &window, 4);
            std::memcpy(memory + 0xc, &controls, 4);
            gLogReleases = true;
            bool freed;
            void *result;
            {
                difftest::FreeRecorder frees;
                result = AtRoute<void *(__thiscall *)(void *, uint32_t)>(ctx, route, 0x7baa3d)(memory, flags);
                frees.Stop();
                freed = frees.Freed(memory);
            }
            gLogReleases = false;
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
            ++ctx.cases;
            if (counter.Blocks() != 0) ctx.Fail("blocks left (%s, flags %u)", RouteName(route), flags);
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, "deleting", original, gLog);
        }
        ++ctx.cases;
        if (original != std::vector<std::string>{"controls released", "window released",
                                                 (flags & 1) ? "itself, freed" : "itself, kept"})
            ctx.Fail("flags %u: another log", flags);
    }
}

// ---- SetSecondaryAspiration ------------------------------------------------------------------------------------------

DIFF_TEST(SetSecondaryAspiration, 0x54b770)
{
    ChooserStands stands;
    using Fn = bool(__cdecl *)(void *, uint32_t);
    for (const bool hasToken : {true, false}) {
        for (const uint32_t bit : {0u, 1u, 0x20u, 0x100u, 0x8000u, 0xffffu}) {
            std::vector<std::string> original;
            for (Route route : kRoutes) {
                ChooserWorld world(ctx);
                if (!hasToken) world.DropToken(kSecondaryToken);
                gLog.clear();
                difftest::AllocationCounter counter;
                Log("set " + N(AtRoute<Fn>(ctx, route, 0x54b770)(&world.person, 0x77770000u | bit)));
                world.LogInventory();
                ++ctx.cases;
                if (counter.Blocks() != 0) ctx.Fail("blocks left (%s)", RouteName(route));
                world.LogReferences();
                if (route == Route::kOriginal) original = gLog;
                else SameLogs(ctx, "set " + X(bit) + ", " + N(hasToken), original, gLog);
            }
        }
    }
    // An inventory that has no room, or whose token does not take the value.
    for (const bool found : {false, true}) {
        for (const bool takes : {false, true}) {
            std::vector<std::string> original;
            for (Route route : kRoutes) {
                ChooserWorld world(ctx);
                Obj inventory("inventory"), token("token");
                void *tokens[] = {&token, nullptr};
                inventory.On<16, 3>([&](const uint32_t *a) {
                    Log("inventory.CreateToken(" + X(a[0]) + "," + X(a[1] & 0xffff) + "," + X(a[2] & 0xffff) + ")");
                    return takes ? 0x12345u : 0xffffffffu;
                });
                inventory.On<25, 7>([&](const uint32_t *a) {
                    Log("inventory.FindToken(" + X(a[1]) + "," + X(a[2] & 0xffff) + "," + X(a[3] & 0xffff) + "," +
                        X(a[4] & 0xffff) + "," + N(a[5] & 0xff) + "," + X(a[6] & 0xffff) + ")");
                    Put(a[0], found ? tokens : tokens + 1);
                    return a[0];
                });
                inventory.On<27, 1>([&](const uint32_t *a) {
                    Log("inventory.GetTokenAt(" + X(a[0] & 0xffff) + ")");
                    return takes ? U(&token) : 0u;
                });
                inventory.On<29, 1>([&](const uint32_t *a) { return Put(a[0], tokens + 1), a[0]; });
                token.On<20, 1>([](const uint32_t *a) { return Log("token.AddProperty(" + X(a[0] & 0xffff) + ")"), 0u; });
                token.On<22, 2>([&](const uint32_t *a) {
                    Log("token.SetProperty(" + X(a[0] & 0xffff) + "," + X(a[1] & 0xffff) + ")");
                    return Junk(takes);
                });
                world.person.On<146, 0>([&](const uint32_t *) { return U(&inventory); });
                gLog.clear();
                Log("set " + N(AtRoute<Fn>(ctx, route, 0x54b770)(&world.person, 0x20)));
                Log("token " + N(token.refs) + ", inventory " + N(inventory.refs));
                if (route == Route::kOriginal) original = gLog;
                else SameLogs(ctx, "set in a fake, " + N(found) + N(takes), original, gLog);
            }
            ++ctx.cases;
            if (original.empty() || original[original.size() - 2] != "set " + N(takes)) ctx.Fail("another answer");
        }
    }
}
