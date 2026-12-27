// Differential tests for Create-a-Sim's panel of the aspiration, the personality and the attractions
// (src/ui/cTSUICASComponentPersonality.h, 0x2bc bytes) and the matches of the star signs (src/ui/ZodiacMatches.h). The
// scenarios and their three routes: tests/ui_ts_uicas_panels_c6b_fx.h.
//
// The bars are fakes with the values of real ones. The dialog of the attractions and the aspiration's callout are the real
// objects with stand-ins for what they show (cTSWinProcSelectTurnOnOffDialog::Run; LoadWindow, Show and DestroyWindow of
// cTSWinProcPopup), which log what they were given; both have tests of their own.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here). So
//     0x5eddd3 may ask the Sim for six words it does not use (0x5ede1e) and ours does not.
//   - 0x5ee892 (TakeTraits) and 0x5ed5a0 (Open) read through a null bar (0x5ee8e3, 0x5ed70f); the director makes the bars,
//     so they are not run without them.
//   - 0x5edb67 reads the panel's editor unchecked (0x5edb82), as do Open, the signs, Update and 0x5eddd3 (0x5eddf6); not run
//     without one. So 0x5ee4c0, which only 0x5eddd3 calls, looks for one in vain (0x5ee4e0), and ours does not.
#include "ui_ts_uicas_panels_c6b_fx.h"

#include "gz/cGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "ts/cTSAttractionManager.h"
#include "ui/ZodiacMatches.h"
#include "ui/cTSUICASComponentPersonality.h"
#include "ui/cTSWinProcSelectTurnOnOffDialog.h"

#include <algorithm>
#include <array>
#include <random>

using namespace c6bfx;
using Personality = nTSUICAS::cTSUICASComponentPersonality;
using PersonalitySubject = TestSubject<Personality>;
using TurnOnDialog = cTSWinProcSelectTurnOnOffDialog;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentPersonality+0", Personality::kOriginalVTable, &Personality::OwnVTable},
    {"cTSUICASComponentPersonality+248", Personality::kOriginalHandlerVTable, &Personality::OwnHandlerVTable},
    {"cTSUICASComponentPersonality+360", Personality::kOriginalComponentVTable, &Personality::OwnComponentVTable},
    {"cTSUICASComponentPersonality+364", Personality::kOriginalFilterVTable, &Personality::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kGrowUpAge = 1; // a child
constexpr uint32_t kAdultAge = 3;
constexpr uint32_t kTextGroup = 0x6789;

// A bar as the panel knows it. It takes any value and limit as it is told.
struct Bar : Obj {
    Obj proc;
    int32_t value = 0, max = 0, upper = 0;
    uint32_t flags = 0x10;
    bool changed = false;

    explicit Bar(const std::string &label) : Obj(label), proc(label + ".proc")
    {
        faces[cITSWinProcStepFillBar::kIid] = this;
        proc.On<6, 2>([this](const uint32_t *a) { return Log(proc.name + " attached to " + NameOf(a[0])), true; });
        On<3, 0>([this](const uint32_t *) { return U(&proc); });
        Tells<4>("SetOrientation");
        Tells<5>("SetStyle");
        Tells<6>("SetMin");
        On<7, 1>([this](const uint32_t *a) { return max = static_cast<int32_t>(a[0]), Note("SetMax", a[0]); });
        On<8, 3>([this](const uint32_t *a) {
            value = static_cast<int32_t>(a[0]);
            return Log(name + ".SetValue(" + N(value) + "," + B(a[1]) + "," + B(a[2]) + ")"), 0u;
        });
        On<9, 1>([this](const uint32_t *a) { return upper = static_cast<int32_t>(a[0]), Note("SetUpperLimit", a[0]); });
        On<11, 1>([this](const uint32_t *a) { return changed = (a[0] & 0xff) != 0, Note("SetChanged", a[0] & 0xff); });
        On<12, 1>([this](const uint32_t *a) { return Note("SetEditable", a[0] & 0xff); });
        On<14, 1>([this](const uint32_t *a) { return Note("SetHostWindow, the panel", a[0] == ThisPanel()); });
        Get<15>(value);
        Get<17>(max);
        On<22, 0>([this](const uint32_t *) { return bool(changed); });
        Tells<25>("SetStep");
        On<27, 1>([this](const uint32_t *a) { return flags = a[0], Note("SetFlags", a[0]); });
        Get<28>(flags);
    }
    uint32_t Note(const char *what, uint32_t a)
    {
        Log(name + "." + what + "(" + N(static_cast<int32_t>(a)) + ")");
        return 0;
    }
    template <int S> void Tells(const char *what)
    {
        On<S, 1>([this, what](const uint32_t *a) { return Note(what, a[0]); });
    }
};

// A picture with a colour type, or the empty one the panel scales another into.
struct PictureBuffer : Buffer {
    cGZColorType colors{7, 32};
    bool takes = true;
    PictureBuffer(const std::string &label, uint32_t itsWidth, uint32_t itsHeight) : Buffer(label, itsWidth, itsHeight)
    {
        On<3, 4>([this](const uint32_t *a) {
            return Log(name + ".Init(" + N(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[3]) + ")"), bool(takes);
        });
        On<15, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &colors, sizeof colors);
            return a[0];
        });
    }
};

// Changes of the scene in the middle of a run: not the code's allocations.
template <class Fn> void Quietly(Fn change)
{
    difftest::NotCounted quiet;
    change();
}

struct Scene;
Scene *gScene = nullptr;

bool __cdecl StandLoadPicture(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    Log("LoadUIImage(" + X(instance) + "," + X(group) + ")");
    if (gWorld->missingImages.count(instance)) return Put(U(out), nullptr), false;
    return gWorld->Make<PictureBuffer>("image" + X(instance), 16u, 16u).Query(iid, U(out));
}
bool __cdecl StandResample(cIGZBuffer *to, cIGZBuffer *from, uint8_t zero)
{
    Log("resample " + NameOf(U(from)) + " into " + NameOf(U(to)) + "," + N(zero));
    return true;
}
cIGZCOM *__cdecl StandCOM();
bool __fastcall StandRun(TurnOnDialog *dialog, void *, int32_t current, const TurnOnDialog::Taken *taken);
bool __fastcall StandLoadWindow(cITSWinProcPopup *face, void *);
void __fastcall StandShow(cITSWinProcPopup *face, void *);
bool __fastcall StandDestroyWindow(cITSWinProcPopup *, void *) { return Log("callout.DestroyWindow"), true; }

template <class M> const void *PopupBody(M member)
{
    return shape::VirtualMemberCode(member, static_cast<void *const *>(const_cast<void *>(cTSWinProcPopup::OwnFaceVTable())));
}

// Those of the panel's own stand-ins that lie over PanelStands' (so the scene makes them).
struct PersonalityStands {
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCOM};
    shape::StandIn loadPicture{0x743877, &ui_image::LoadUIImageResource, &StandLoadPicture};
    shape::StandIn resample{0x74437e, &ui_image::ResampleBuffer, &StandResample};
    shape::StandIn run{0x75d931,
                       shape::VirtualMemberCode(&TurnOnDialog::Run,
                                                static_cast<void *const *>(const_cast<void *>(TurnOnDialog::OwnVTable()))),
                       &StandRun};
    shape::StandIn loadWindow{0x748f02, PopupBody(&cITSWinProcPopup::LoadWindow), &StandLoadWindow};
    shape::StandIn show{0x7495da, PopupBody(&cITSWinProcPopup::Show), &StandShow};
    shape::StandIn destroyWindow{0x748f39, PopupBody(&cITSWinProcPopup::DestroyWindow), &StandDestroyWindow};
};

struct Scene : PanelScene {
    static constexpr int16_t kOnData[] = {0xb6, 0xb7, 0xc9}, kOffData[] = {0xb8, 0xb9, 0xca};
    static constexpr uint32_t kAttractionCount = 26;

    std::vector<Bar *> bars; // in the order they are made: the traits', then the points left
    std::set<int> failedMakes;
    int makes = 0;
    bool makesBuffers = true, buffersTake = true;
    Obj manager{"attractions"}, sound{"sound"};
    Obj *managerObj = &manager;
    std::array<cTSAttraction, kAttractionCount> attractions{};
    int32_t choice = -1;       // what the dialog of the attractions is left with
    bool calloutLoads = true;
    Window *anchor, *aspirations, *growUp;
    std::map<uint32_t, TabButton *> buttons;
    std::map<uint32_t, Window *> windows;
    PersonalityStands stands;

    explicit Scene(PanelWorld &itsWorld) : PanelScene(itsWorld)
    {
        gScene = this;
        world.partKind = kAdultAge;
        world.properties = {{"kMaxPersonalityTraitValue", "1000"}, {"kMaxPersonalityTraitsValue", "2500"}};
        const char *const signs[] = {"Aries", "Taurus", "Gemini", "Cancer", "Leo", "Virgo",
                                     "Libra", "Scorpio", "Sagitarius", "Capricorn", "Aquarius", "Pisces"};
        for (uint32_t i = 0; i < std::size(signs); ++i)
            world.properties[std::string("kZodiac") + signs[i] + "BMP"] = X(0x5160 + i);

        for (uint32_t i = 0; i < Personality::kTraits; ++i)
            AddWindow("traitWindow" + N(i), Personality::kTraitBars | i);
        AddWindow("leftWindow", Personality::kPointsLeftBar);
        aspirations = &AddWindow("aspirations", Personality::kAspirationControls);
        growUp = &AddWindow("growUp", Personality::kGrowUpControls);
        anchor = &AddWindow("anchor", Personality::kDescriptionAnchor);
        aspirations->screen[0] = 31, growUp->screen[0] = 41, anchor->screen[0] = 51;
        anchor->width = 77;
        for (uint32_t i = 1; i <= 9; ++i) AddButton("aspiration" + N(i), Personality::kAspirationButtons | i);
        for (uint32_t i = 1; i <= 12; ++i) {
            AddButton("sign" + N(i), Personality::kSignButtons | i);
            AddWindow("signPicture" + N(i), Personality::kSignPictures | i);
        }
        AddWindow("signName", Personality::kSignName);
        AddButton("traitsPageButton", Personality::kTraitsPageButton);
        AddButton("attractionsPageButton", Personality::kAttractionsPageButton);
        AddWindow("traitsPage", 0x2fa06310);
        AddWindow("attractionsPage", 0x2fa06311);
        for (uint32_t place : {0x8000u, 0x9000u, 0xa000u}) {
            AddButton("empty" + X(place), place | 2);
            AddButton("filled" + X(place), place | 4);
            Picture &picture = AddChild<Picture>(nullptr, "picture" + X(place), place | 3);
            picture.window.width = static_cast<int32_t>(place >> 12) + 40;
            picture.window.height = static_cast<int32_t>(place >> 12) + 60;
        }
        for (uint32_t id : {0x4cdc59f0u, 0x4cdc59f1u, 0xecdc5980u, 0xecdc5981u}) AddChild<Picture>(nullptr, "match" + X(id), id);

        SetUpAttractions();
        world.globals.GetObj<19>(managerObj);
        sound.On<11, 5>([](const uint32_t *a) {
            return Log("sound " + N(a[0]) + "," + X(a[1]) + "," + N(a[2]) + "," + N(a[3]) + "," + N(a[4])), true;
        });
        world.cells.Set(0x10f51b4, &sound);
        for (uint32_t i = 0; i < 10; ++i) world.cells.Set(0x10de5ac + 4 * i, 0x50000 + i);
        for (uint32_t i = 0; i < Personality::kTraits; ++i) sim.personality[i] = static_cast<int16_t>(100 * i + 100);
    }
    ~Scene() { gScene = nullptr; }
    static std::vector<cTSUITabGroup *> TabGroups(Personality &panel) { return {&panel.mTabs}; }

    Window &AddWindow(const std::string &label, uint32_t id) { return *(windows[id] = &AddChild<Window>(nullptr, label, id)); }
    void AddButton(const std::string &label, uint32_t id) { buttons[id] = &AddChild<TabButton>(nullptr, label, id); }
    void RemoveChild(uint32_t id)
    {
        std::erase_if(world.root.children, [id](const Obj *child) { return child->win->id == id; });
    }

    // Attractions 0 to 23 have the 8 low bits of the three words, 24 and 25 the highest of the first and the last.
    void SetUpAttractions()
    {
        for (uint32_t i = 0; i < kAttractionCount; ++i) {
            const uint32_t word = i < 24 ? i / 8 : 2 * (i - 24);
            attractions[i] = {i, static_cast<uint16_t>(i < 24 ? i % 8 + 1 : 16), kOnData[word], kOffData[word],
                              static_cast<uint16_t>(0x30 + word), static_cast<uint16_t>(i + 1), kTextGroup, 0x1c000 + i, 0, ""};
            world.Text_(kTextGroup, static_cast<uint16_t>(0x30 + word), static_cast<uint16_t>(i + 1), "attraction " + N(i));
        }
        manager.On<7, 3>([this](const uint32_t *a) {
            Log("flagged(" + X(a[0]) + "," + X(a[1]) + ")");
            for (const cTSAttraction &one : attractions) {
                if ((one.mTurnOnData == static_cast<int32_t>(a[0]) || one.mTurnOffData == static_cast<int32_t>(a[0])) && (a[1] & one.FlagBit()))
                    reinterpret_cast<cTSAttractionPtrVector *>(a[2])->push_back(&one);
            }
            return 0u;
        });
        manager.On<9, 1>([this](const uint32_t *a) { return a[0] < kAttractionCount ? U(&attractions[a[0]]) : 0u; });
        manager.On<10, 5>([this](const uint32_t *a) {
            const auto &one = *reinterpret_cast<const cTSAttraction *>(a[0]);
            const bool isOn = (a[1] & 0xff) != 0;
            Log("SetFlag(" + N(one.mIndex) + "," + N(isOn) + ")");
            for (uint32_t i = 0; i < 3; ++i)
                if ((isOn ? kOnData : kOffData)[i] == (isOn ? one.mTurnOnData : one.mTurnOffData))
                    *reinterpret_cast<uint16_t *>(a[2 + i]) |= static_cast<uint16_t>(one.FlagBit());
            return 0u;
        });
    }
    void Flag(bool isOn, std::initializer_list<uint32_t> list)
    {
        difftest::NotCounted quiet;
        for (uint32_t i : list) {
            int16_t &word = sim.data[static_cast<uint32_t>(isOn ? attractions[i].mTurnOnData : attractions[i].mTurnOffData)];
            word = static_cast<int16_t>(static_cast<uint32_t>(word) | attractions[i].FlagBit());
        }
    }
};

cIGZCOM *__cdecl StandCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        Log("make " + X(a[0]));
        difftest::NotCounted quiet;
        if (a[0] == cITSWinProcStepFillBar::kClassId && !gScene->failedMakes.count(gScene->makes++)) {
            Bar &bar = gScene->Add<Bar>("bar" + N(static_cast<int32_t>(gScene->bars.size())));
            gScene->bars.push_back(&bar);
            return bar.Query(a[1], a[2]);
        }
        if (a[0] == cGZBuffer::kClassId && gScene->makesBuffers) {
            PictureBuffer &buffer = gScene->Add<PictureBuffer>("scaled" + N(gScene->makes++), 0u, 0u);
            buffer.takes = gScene->buffersTake;
            return buffer.Query(a[1], a[2]);
        }
        return Put(a[2], nullptr), false;
    });
    return com.As<cIGZCOM>();
}
bool __fastcall StandRun(TurnOnDialog *dialog, void *, int32_t current, const TurnOnDialog::Taken *taken)
{
    std::string text = "choose, now " + N(current) + ", taken";
    for (int32_t one : *taken) text += " " + N(one);
    Log(text);
    dialog->mSelected = gScene->choice;
    return false; // nobody looks
}
bool __fastcall StandLoadWindow(cITSWinProcPopup *face, void *)
{
    Log("callout.LoadWindow of " + X(static_cast<cTSWinProcAspirationDescription *>(face)->mScriptInstance));
    return gScene->calloutLoads;
}
void __fastcall StandShow(cITSWinProcPopup *face, void *)
{
    const auto &callout = *static_cast<cTSWinProcAspirationDescription *>(face);
    const uint32_t parent = U(callout.mParentWindow.mObject);
    Log("callout.Show: at " + N(callout.mAnchorX) + "," + N(callout.mAnchorY) + "," + N(static_cast<int32_t>(callout.mAnchorWidth)) + " in " +
        (parent == ThisPanel() ? "the panel" : NameOf(parent)) + ", beside " + N(callout.mAvoidRect.left) + "," + N(callout.mAvoidRect.top) +
        "," + N(callout.mAvoidRect.right) + "," + N(callout.mAvoidRect.bottom) + ", aspiration " + X(callout.mAspiration) + ", alone " +
        N(callout.mDescribesAspiration));
}

void LogPersonality(const Personality &panel)
{
    difftest::NotCounted quiet;
    std::string text = "personality: callout " + N(static_cast<bool>(panel.mDescription)) + ", bars";
    for (const auto &bar : panel.mTraitBars) text += " " + NameOf(U(bar.Get()));
    text += ", left " + NameOf(U(panel.mPointsLeftBar.Get())) + ", attractions";
    for (int32_t attraction : panel.mAttractions) text += " " + N(attraction);
    Log(text + ", changed " + N(panel.mTraitsChanged) + ", items " + N(panel.mItemsChanged));
}
// The panel after Init, without what Init logs, and the bars at the Sim's points.
void SetUp(PersonalitySubject &panel, Scene &scene)
{
    panel.CallFace<bool>(kFace, 3, &scene.world.editor);
    difftest::NotCounted quiet;
    for (uint32_t i = 0; i < Personality::kTraits; ++i) scene.bars[i]->value = scene.sim.personality[i];
    gLog.clear();
}
void Press(PersonalitySubject &panel, uint32_t button)
{
    Log("button " + X(button) + ": " + N(panel.Fn<bool>(0x755c58, button)));
    LogPersonality(*panel.get());
}
void Send(PersonalitySubject &panel, uint32_t id, uint32_t param1, uint32_t param2, uint32_t param3 = 0)
{
    WindowMessage message = Message(id, param1, param2, param3);
    Log("message " + X(id) + "," + X(param1) + ": " + N(panel.Call<bool>(3, &message)));
    LogPersonality(*panel.get());
}

template <class Scenario>
void ComparePersonality(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    ComparePanel<Personality, Scene>(ctx, what, expected, [&](PersonalitySubject &panel, Scene &scene) {
        scenario(panel, scene);
        if (!panel->mDescription) return;
        // The callout holds the window it is in.
        Log("closed " + N(panel.CallFace<bool>(kFace, 7)));
        LogPersonality(*panel.get());
    });
}

constexpr uint32_t kAges[] = {0, 1, 2, 3, 4, 5, 6, 7};

} // namespace

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Personality>()
{
    static const PanelClass facts = FactsOf<Personality>(0x5ed441, 0x5ed4e0);
    return facts;
}
} // namespace uipanelfx

DIFF_TEST(cTSUICASComponentPersonality_Create, 0x5eda66)
{
    CheckFactory<Personality>(ctx, 0x5eda66, [](const Personality &panel) {
        LogPersonality(panel);
    });
}
// The constructor, the destructor (0x5ed4e0), the deleting one (0x5ed57e) and QueryInterface (0x5ee467).
DIFF_TEST(cTSUICASComponentPersonality_Lifetime, 0x5ed441)
{
    CheckInterfacesAndDeleting<Personality, Scene>(ctx, nTSUICAS::cITSUICASComponentPersonality::kIid, 0x290, true);
    // An end without Close or Shutdown lets go of the callout and the bars.
    ComparePersonality(ctx, "destructor", "ended", [](PersonalitySubject &panel, Scene &scene) {
        SetUp(panel, scene);
        Press(panel, Personality::kAspirationButtons | 2);
        panel.Run<void>(0x745f39, &panel->mTabs);
        panel.Fn<void>(0x5ed4e0);
        Log("ended");
        scene.CheckReferences();
        panel.Rebuild();
        PlacePanel(panel, scene.world);
    });
}

// Init, and Shutdown (0x5ee60e).
DIFF_TEST(cTSUICASComponentPersonality_Init, 0x5ee0ea)
{
    for (int i = 0; i < 6; ++i)
        ComparePersonality(ctx, "init " + N(i), "init 1", [&](PersonalitySubject &panel, Scene &scene) {
            Quietly([&] {
                if (i == 1) scene.failedMakes = {0, 3, 5};
                if (i == 2) scene.failedMakes = {4, 5, 7};
                if (i == 3)
                    for (uint32_t id : {0u, 4u, 5u}) scene.RemoveChild(Personality::kTraitBars | id);
                if (i == 4) scene.world.properties.clear();
            });
            // The windows of the script inside have no more of it: what Init says of a panel in it is not passed on.
            auto inner = Quiet<InnerPanel>("inner");
            inner->ok = i != 5;
            panel->mPanels.emplace_back(inner->get());
            for (int32_t &attraction : panel->mAttractions) attraction = 7;
            // Again: the bars that are there are kept, the others made.
            for (int round = 0; round < 2; ++round) {
                Log("init " + N(panel.CallFace<bool>(kFace, 3, &scene.world.editor)));
                LogPersonality(*panel.get());
                LogPanel(*panel.get());
            }
            panel->mPanels.clear();
            QuietReset(inner);
        });
}

// What Open shows, for every age and aspiration, on a panel that is open and one that is not (with 0x5ee892, 0x5eefbc,
// 0x5eec20 and 0x5edd77).
DIFF_TEST(cTSUICASComponentPersonality_Open, 0x5ed5a0)
{
    for (uint32_t age : kAges)
        for (int32_t aspiration : {0, 1, 2, 4, 0x10, 0x40, 0x80, 0x100, 0x3, 0x102, 0x4000, -0x8000}) {
            if (age != kAdultAge && age != kGrowUpAge && aspiration != 2) continue;
            for (int state = 0; state < 4; ++state)
                ComparePersonality(ctx, "open " + N(static_cast<int32_t>(age)) + "," + X(static_cast<uint32_t>(aspiration)) + "," + N(state), "opened 1",
                                   [&](PersonalitySubject &panel, Scene &scene) {
                                       scene.world.partKind = age;
                                       scene.sim.aspiration = static_cast<int16_t>(aspiration);
                                       scene.Flag(true, {3, 9});
                                       scene.Flag(false, {20});
                                       SetUp(panel, scene);
                                       panel->mIsActive = (state & 1) != 0;
                                       panel->mItemsChanged = (state & 2) != 0;
                                       panel->mTraitsChanged = true;
                                       for (int32_t &attraction : panel->mAttractions) attraction = 5;
                                       for (Bar *bar : scene.bars) bar->changed = true, bar->value = 0;
                                       Log("opened " + N(panel.CallFace<bool>(kFace, 6)));
                                       LogPersonality(*panel.get());
                                   });
        }
    // Each age's controls in the place of the other's.
    for (uint32_t age : {kAdultAge, kGrowUpAge})
        ComparePersonality(ctx, "open other controls " + N(static_cast<int32_t>(age)), "opened 1", [&](PersonalitySubject &panel, Scene &scene) {
            scene.world.partKind = age;
            SetUp(panel, scene);
            scene.aspirations->flags = age == kAdultAge ? 0 : 1;
            scene.growUp->flags = age == kAdultAge ? 1 : 0;
            Log("opened " + N(panel.CallFace<bool>(kFace, 6)));
            LogPersonality(*panel.get());
        });
    // Without the windows it shows and hides.
    ComparePersonality(ctx, "open nothing", "opened 1", [&](PersonalitySubject &panel, Scene &scene) {
        SetUp(panel, scene);
        scene.world.root.children.clear();
        Log("opened " + N(panel.CallFace<bool>(kFace, 6)));
        LogPersonality(*panel.get());
    });
}
DIFF_TEST(cTSUICASComponentPersonality_NotifyPanels, 0x5eef91)
{
    for (uint32_t event : {0u, 1u, 0x400u, 0x80000000u})
        ComparePersonality(ctx, "notify " + X(event), event ? "Open: items 1" : "notified", [&](PersonalitySubject &panel, Scene &scene) {
            SetUp(panel, scene);
            panel->mIsActive = true;
            auto inner = Quiet<InnerPanel>("inner");
            panel->mPanels.emplace_back(inner->get());
            panel.On<0x168, 6, 0>([&panel](const uint32_t *) { return Log("Open: items " + N(panel->mItemsChanged)), Al(true); });
            panel.CallFace<void>(kFace, 8, event);
            Log("notified");
            panel->mPanels.clear();
            QuietReset(inner);
        });
}
DIFF_TEST(cTSUICASComponentPersonality_OnPageButton, 0x5edd77)
{
    ComparePersonality(ctx, "pages", "attractionsPage.SetFlag(0x1,1)", [](PersonalitySubject &panel, Scene &scene) {
        SetUp(panel, scene);
        for (uint32_t button : {Personality::kAttractionsPageButton, Personality::kTraitsPageButton}) Press(panel, button);
        for (uint32_t page : {5u, 3u, 5u, 4u, 2u, 6u, 0u}) Send(panel, WindowMessage::kCommand, Personality::kShowPage, page);
    });
}

// ---- the aspiration --------------------------------------------------------------------------------------------------

// Close too (0x5ed77d).
DIFF_TEST(cTSUICASComponentPersonality_OnAspirationButton, 0x5edb67)
{
    for (uint32_t age : kAges)
        ComparePersonality(ctx, "aspiration of age " + N(static_cast<int32_t>(age)), "callout.Show", [&](PersonalitySubject &panel, Scene &scene) {
            scene.world.partKind = age;
            SetUp(panel, scene);
            for (uint32_t i = 1; i <= 9; ++i) Press(panel, Personality::kAspirationButtons | i);
        });
    for (int i = 0; i < 6; ++i)
        ComparePersonality(ctx, "aspiration without " + N(i), i == 0 ? "callout.LoadWindow" : "callout.Show", [&](PersonalitySubject &panel, Scene &scene) {
            scene.calloutLoads = i != 0;
            if (i == 1) scene.RemoveChild(Personality::kDescriptionAnchor);
            if (i == 2 || i == 3) scene.RemoveChild(Personality::kAspirationControls);
            if (i >= 3) scene.world.partKind = kGrowUpAge;
            if (i == 5) scene.RemoveChild(Personality::kGrowUpControls);
            SetUp(panel, scene);
            for (uint32_t button : {2u, 3u}) Press(panel, Personality::kAspirationButtons | button);
        });
}

// ---- the traits and the star sign ------------------------------------------------------------------------------------

// The signs that go with it and that do not are shown (0x5ee643, whose pictures 0x5edaaf names).
DIFF_TEST(cTSUICASComponentPersonality_OnSignButton, 0x5edfbb)
{
    for (int16_t from : {1, 7, 12})
        ComparePersonality(ctx, "signs from " + N(from), "editor.QueueEvent(0x16,0)", [&](PersonalitySubject &panel, Scene &scene) {
            SetUp(panel, scene);
            scene.sim.sign = from;
            for (uint32_t sign = 1; sign <= 12; ++sign) {
                scene.sim.changes = sign % 2 ? 0x491 : 0x11;
                Press(panel, Personality::kSignButtons | sign);
            }
        });
    // Before there are bars.
    ComparePersonality(ctx, "sign without bars", "editor.QueueEvent(0x16,0)", [&](PersonalitySubject &panel, Scene &scene) {
        Quietly([&] { scene.failedMakes = {1, 4}; });
        panel.CallFace<bool>(kFace, 3, &scene.world.editor);
        Press(panel, Personality::kSignButtons | 8);
    });
    // Without the windows, and with a picture there is no image for.
    ComparePersonality(ctx, "sign without images", "LoadUIImage(0x5167", [&](PersonalitySubject &panel, Scene &scene) {
        SetUp(panel, scene);
        Quietly([&] { scene.world.missingImages = {0x5167}; });
        Press(panel, Personality::kSignButtons | 4);
        Press(panel, Personality::kSignButtons | 7);
        scene.RemoveChild(Personality::kSignName);
        for (uint32_t id : {0x4cdc59f1u, 0xecdc5980u}) scene.RemoveChild(id);
        Press(panel, Personality::kSignButtons | 4);
    });
}
// The bars' values are the Sim's from now on, within the points there are (0x5ee892).
DIFF_TEST(cTSUICASComponentPersonality_Update, 0x5ee444)
{
    int changed = 0, over = 0, reset = 0;
    for (uint32_t seed : fuzz::Seeds(150)) {
        ComparePersonality(ctx, "update " + N(static_cast<int32_t>(seed)), "updated 1", [&](PersonalitySubject &panel, Scene &scene) {
            std::mt19937 rng(seed * 7919u + 3u);
            const int32_t total = rng() % 4 ? 2500 : 0;
            if (total == 0) Quietly([&] { scene.world.properties.erase("kMaxPersonalityTraitsValue"); });
            SetUp(panel, scene);
            const int moves = static_cast<int>(rng() % 3);
            for (int i = 0; i < moves; ++i) {
                Bar &bar = *scene.bars[rng() % Personality::kTraits];
                bar.value = static_cast<int32_t>(rng() % 101) * 10;
                bar.changed = rng() % 4 != 0;
            }
            if (rng() % 4 == 0)
                for (uint32_t i = 0; i < Personality::kTraits; ++i) scene.bars[i]->value = static_cast<int32_t>(rng() % 10) * 100 + 100;
            if (rng() % 8 == 0) scene.bars[rng() % Personality::kTraits]->value = 0x18003; // more than the Sim's words hold
            scene.sim.sign = static_cast<int16_t>(rng() % 13);
            panel->mTraitsChanged = rng() % 4 == 0;
            panel->mIsActive = rng() % 2 != 0;
            auto inner = Quiet<InnerPanel>("inner");
            inner->ok = false;
            panel->mPanels.emplace_back(inner->get());
            for (int round = 0; round < 2; ++round) {
                Log("updated " + N(panel.CallFace<bool>(kFace, 5, 40 + round)));
                LogPersonality(*panel.get());
            }
            panel->mPanels.clear();
            QuietReset(inner);
        });
        for (const std::string &line : gLog) {
            changed += line.find("editor.personality") == 0;
            over += line.find(".SetValue(") != std::string::npos && line.find("bar5") != 0;
            reset += line.find("editor.sign") == 0;
        }
    }
    fuzz::RequireOccurred(ctx, "a trait changed", static_cast<uint64_t>(changed), 20);
    fuzz::RequireOccurred(ctx, "a trait had to give points back", static_cast<uint64_t>(over), 10);
    fuzz::RequireOccurred(ctx, "the sign changed", static_cast<uint64_t>(reset), 20);
}
DIFF_TEST(cTSUICASComponentPersonality_DoMessage, 0x5ed7ab)
{
    ComparePersonality(ctx, "messages", "sound 1,0x50009,0,0,0", [](PersonalitySubject &panel, Scene &scene) {
        SetUp(panel, scene);
        panel->mCatalog.Assign(scene.world.catalog.As<cITSWinProcCollectionsCatalog>());
        panel.On<0, 178, 1>([](const uint32_t *a) { return Log("OnCollectionSelected(" + N(a[0]) + ")"), 0u; });
        Bar &bar = *scene.bars[2];
        for (int32_t value : {0, 50, 99, 100, 101, 200, 300, 400, 500, 600, 700, 800, 900, 1000, 1100, -100}) {
            bar.value = value;
            Log("value " + N(value));
            Send(panel, WindowMessage::kCommand, cITSWinProcFillBar::kValueChanged, U(&bar));
        }
        bar.value = 100;
        Send(panel, WindowMessage::kCommand, cITSWinProcFillBar::kValueChanged, 0);
        for (bool changed : {true, false}) {
            panel->mTraitsChanged = changed;
            Send(panel, WindowMessage::kCommand, cITSWinProcFillBar::kDragEnded, U(&bar));
        }
        for (uint32_t value : {0u, 1u, 0x100u, 0u})
            for (uint32_t flags : {0x10u, 0x17u}) {
                bar.flags = flags;
                Send(panel, WindowMessage::kCommand, cITSWinProcFillBar::kValuePointedAt, U(&bar), value);
            }
        Send(panel, WindowMessage::kCommand, cITSWinProcFillBar::kValuePointedAt, 0, 1);
        Send(panel, WindowMessage::kCommand, cITSWinProcFillBar::kValuePointedAt, U(&scene.sound), 1); // no bar
        // The base class's, and commands that are not commands.
        Send(panel, WindowMessage::kCommand, Component::kCollectionSelected, 3);
        Send(panel, WindowMessage::kCommand + 1, Personality::kShowPage, 5);
        Send(panel, 0x7777, cITSWinProcFillBar::kDragEnded, 0);
    });
    ComparePersonality(ctx, "messages without sound", "message 0x3", [](PersonalitySubject &panel, Scene &scene) {
        SetUp(panel, scene);
        scene.world.cells.Set(0x10f51b4, nullptr);
        Send(panel, WindowMessage::kCommand, cITSWinProcFillBar::kValueChanged, U(scene.bars[0]));
    });
}

// ---- the attractions -------------------------------------------------------------------------------------------------

// The dialog's answer for every place, what is stored (0x5ee4c0) and shown (0x5eec20, 0x5eea78).
DIFF_TEST(cTSUICASComponentPersonality_OnAttractionButton, 0x5eddd3)
{
    const std::initializer_list<uint32_t> buttons = {0x8002, 0x8004, 0x9002, 0x9004, 0xa002, 0xa004};
    ComparePersonality(ctx, "attractions", "choose, now 24, taken 24 9 25", [&](PersonalitySubject &panel, Scene &scene) {
        SetUp(panel, scene);
        int32_t next = 0;
        for (int32_t choice : {-1, 3, 24, 25, 9, 100}) {
            for (uint32_t button : buttons) {
                scene.choice = choice < 0 || choice > 24 ? choice : (choice + 7 * next++) % 26;
                Press(panel, button);
            }
        }
        const int32_t order[] = {24, 9, 25};
        for (int i = 0; i < 3; ++i) scene.choice = order[i], Press(panel, buttons.begin()[2 * i]);
        for (uint32_t button : buttons) Press(panel, button);
    });
    for (int i = 0; i < 5; ++i)
        ComparePersonality(ctx, "attractions without " + N(i), "button 0x8002", [&](PersonalitySubject &panel, Scene &scene) {
            SetUp(panel, scene);
            scene.choice = 11;
            if (i == 0) scene.managerObj = nullptr;
            if (i == 1) scene.makesBuffers = false;
            if (i == 2) scene.buffersTake = false;
            if (i == 3) Quietly([&] { scene.world.missingImages = {0x1c00b}; });
            if (i == 4) scene.RemoveChild(0x8003), scene.RemoveChild(0x9004);
            for (uint32_t button : {0x8002u, 0x9004u}) Press(panel, button);
        });
    // An attraction whose number the catalogue does not have (any more), and an id of no place.
    ComparePersonality(ctx, "attractions gone", "SetFlag(4,1)", [&](PersonalitySubject &panel, Scene &scene) {
        SetUp(panel, scene);
        panel->mAttractions[0] = 77;
        panel->mAttractions[2] = 26;
        scene.choice = 4;
        Press(panel, 0x9002);
        panel.Fn<void>(0x755c58, 0x8003u);
    });
}
// Which of the Sim's attractions go to which place (0x5eec20).
DIFF_TEST(cTSUICASComponentPersonality_ShowAttractions, 0x5eec20)
{
    const std::initializer_list<uint32_t> ons[] = {{}, {0}, {5}, {5, 17}, {2, 5, 24}, {25}}, offs[] = {{}, {1}, {12, 25}};
    const std::array<int32_t, 3> places[] = {{-1, -1, -1}, {5, -1, -1}, {-1, 5, -1}, {-1, 17, 3}, {8, 9, 10}, {-2, -2, -2}, {99, -1, 99}};
    for (const auto &on : ons)
        for (const auto &off : offs)
            ComparePersonality(ctx, "show attractions", "flagged(0xb6,", [&](PersonalitySubject &panel, Scene &scene) {
                scene.Flag(true, on);
                scene.Flag(false, off);
                SetUp(panel, scene);
                panel->mIsActive = true; // so the places keep what they have
                for (const auto &place : places) {
                    std::copy(place.begin(), place.end(), panel->mAttractions);
                    panel->mItemsChanged = false;
                    panel.CallFace<bool>(kFace, 6);
                    LogPersonality(*panel.get());
                }
            });
}

// No manager: what is shown stays.
DIFF_TEST(cTSUICASComponentPersonality_NoAttractionManager, 0x5eec20)
{
    ComparePersonality(ctx, "no manager", "opened 1", [&](PersonalitySubject &panel, Scene &scene) {
        scene.Flag(true, {3, 9});
        SetUp(panel, scene);
        scene.managerObj = nullptr;
        Log("opened " + N(panel.CallFace<bool>(kFace, 6)));
        LogPersonality(*panel.get());
    });
}

// ---- the matches of the signs ----------------------------------------------------------------------------------------

DIFF_TEST(ZodiacMatches, 0xc0c3b2) // and 0xc0c3f0
{
    using Fn = void(__cdecl *)(int16_t, int16_t *, int16_t *);
    const PanelStands stands;
    PanelWorld world(ctx);
    const PanelScene scene(world); // the signs' names are there
    for (const auto &[rva, ours] : {std::pair<uint32_t, Fn>{0xc0c3b2, &GetAttractedSigns}, {0xc0c3f0, &GetRepelledSigns}})
        for (int sign : {-0x8000, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0x7fff}) {
            int16_t expected[4] = {77, 77, 77, 77}, got[4] = {77, 77, 77, 77};
            ctx.Original<Fn>(rva)(static_cast<int16_t>(sign), &expected[1], &expected[2]);
            ours(static_cast<int16_t>(sign), &got[1], &got[2]);
            ++ctx.cases;
            if (std::memcmp(expected, got, sizeof got) != 0)
                ctx.Fail("%x of sign %d: original %d,%d ours %d,%d", rva, sign, expected[1], expected[2], got[1], got[2]);
        }
}
