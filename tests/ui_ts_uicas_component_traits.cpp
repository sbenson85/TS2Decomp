// Differential tests for Create-a-Pet's panel of the personality (src/ui/cTSUICASComponentTraits.h, 0x298 bytes) and the
// window procedures it makes for its windows:
//   - cTSWinProcRadioGroup (0x18 bytes): the buttons of a trait
//   - cTSWinProcTraitsCtrl (0x20 bytes): the five traits
//   - cTSWinProcZodiacCtrl (0x1c bytes): the star sign
// The scenarios and their three routes: tests/ui_ts_uicas_panels_c6b_fx.h.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x7cec68 (IndexOf) reads the button at the place an id has among all without asking whether there are that many
//     (0x7cec98); ours asks. Not run with an id past the last button.
//   - 0x75e2d2 reads through the null window of a procedure that a window took without telling it (0x75e31f); the panel's
//     windows tell theirs. Not run.
//   - 0x75e614 hands such a null window on (0x75e63b) to SetChildFlagNotify, which reads it. Not run.
#include "ui_ts_uicas_panels_c6b_fx.h"

#include "ui/cTSUICASComponentTraits.h"

using namespace c6bfx;
using Traits = nTSUICAS::cTSUICASComponentTraits;
using TraitsSubject = TestSubject<Traits>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentTraits+0", Traits::kOriginalVTable, &Traits::OwnVTable},
    {"cTSUICASComponentTraits+248", Traits::kOriginalHandlerVTable, &Traits::OwnHandlerVTable},
    {"cTSUICASComponentTraits+360", Traits::kOriginalComponentVTable, &Traits::OwnComponentVTable},
    {"cTSUICASComponentTraits+364", Traits::kOriginalFilterVTable, &Traits::OwnFilterVTable},
    {"cTSWinProcRadioGroup+0", cTSWinProcRadioGroup::kOriginalVTable, &cTSWinProcRadioGroup::OwnVTable},
    {"cTSWinProcTraitsCtrl+0", cTSWinProcTraitsCtrl::kOriginalVTable, &cTSWinProcTraitsCtrl::OwnVTable},
    {"cTSWinProcZodiacCtrl+0", cTSWinProcZodiacCtrl::kOriginalVTable, &cTSWinProcZodiacCtrl::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kTraitsData = 0xc7;
constexpr uint32_t kSigns = 12;

// The panel's windows: five traits with three buttons each, and a sign's button and picture for each sign, and its name.
struct Scene : PanelScene {
    Window *traits, *sign;
    std::vector<Window *> trait, picture;
    std::map<uint32_t, TabButton *> buttons; // the traits' as (trait << 8 | id), the signs' by id
    TextWindow *name = nullptr;

    explicit Scene(PanelWorld &itsWorld) : PanelScene(itsWorld)
    {
        traits = &AddChild<Window>(nullptr, "traits", Traits::kTraitsWindow);
        sign = &AddChild<Window>(nullptr, "sign", Traits::kSignWindow);
        for (Window *window : {traits, sign}) window->parent = &world.parent;
        for (uint32_t i = 0; i < cTSWinProcTraitsCtrl::kTraits; ++i) {
            trait.push_back(&AddChild<Window>(traits, "trait" + N(i), Traits::kFirstTraitWindow + i));
            for (uint32_t id : {cTSWinProcTraitsCtrl::kFirstEnd, cTSWinProcTraitsCtrl::kNeither, cTSWinProcTraitsCtrl::kSecondEnd})
                buttons[i << 8 | id] = &AddChild<TabButton>(trait.back(), "button" + N(i) + "." + N(id), id);
        }
        for (uint32_t i = 1; i <= kSigns; ++i) {
            const uint32_t id = cTSWinProcZodiacCtrl::kSignButtons | i;
            buttons[id] = &AddChild<TabButton>(sign, "sign" + N(i), id);
            picture.push_back(&AddChild<Window>(sign, "picture" + N(i), cTSWinProcZodiacCtrl::kSignPictures | i));
        }
        name = &AddChild<TextWindow>(sign, "name", cTSWinProcZodiacCtrl::kSignName);
        sim.data[kTraitsData] = 0x249;
        sim.sign = 5;
    }
    static std::vector<cTSUITabGroup *> TabGroups(Traits &panel) { return {&panel.mTabs}; }

    // The player clicks a button, which turns itself on or off and tells the procedure of its window.
    void Click(TabButton &button)
    {
        button.isOn = !button.isOn;
        Win &window = *static_cast<Win *>(button.window.parent);
        Log("click " + button.name);
        Tell(window, WindowMessage::kCommand, cTSUIWinHandler::kButtonClicked, button.window.id);
    }
    static void Tell(Win &window, uint32_t id, uint32_t param1, uint32_t param2)
    {
        WindowMessage message = Message(id, param1, param2);
        Log("told " + window.name + ": " + N(CallSlot<bool>(window.proc, 3, &window, &message)));
    }
};

template <class T> void Send(TestSubject<T> &panel, uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0, uint32_t param3 = 0)
{
    WindowMessage message = Message(id, param1, param2, param3);
    Log("message " + X(id) + ": " + N(panel.template Call<bool>(3, &message)));
}

void LogControls(Traits &panel)
{
    difftest::NotCounted quiet;
    if (const cTSWinProcTraitsCtrl *const traits = panel.mTraits.Get()) {
        std::string text = "traits in " + NameOf(U(traits->mWindow.Get())) + ":";
        for (const auto &trait : traits->mTraits)
            text += trait ? " " + NameOf(U(trait->mWindow.Get())) + "/" + N(static_cast<int32_t>(trait->mButtons.size())) : " none";
        Log(text);
    } else {
        Log("no traits");
    }
    if (const cTSWinProcZodiacCtrl *const sign = panel.mSign.Get()) {
        Log("sign in " + NameOf(U(sign->mWindow.Get())) + ", " + N(static_cast<int32_t>(sign->mButtons.size())) + " buttons, name " +
            NameOf(U(sign->mName.Get())));
    } else {
        Log("no sign");
    }
}
void Init(TraitsSubject &panel, Scene &scene)
{
    Log("init " + N(panel.CallFace<bool>(kFace, 3, &scene.world.editor)));
    LogControls(*panel.get());
}

using Change = std::function<void(Scene &)>;
struct Variant {
    const char *name;
    Change change;
};
// What a script may leave out.
const Variant kScripts[] = {
    {"as it is", [](Scene &) {}},
    {"without traits", [](Scene &s) { s.Remove(s.world.root, *s.traits); }},
    {"without a sign", [](Scene &s) { s.Remove(s.world.root, *s.sign); }},
    {"without anything", [](Scene &s) { s.world.root.children.clear(); }},
    {"without the third trait", [](Scene &s) { s.Remove(*s.traits, *s.trait[2]); }},
    {"without any trait", [](Scene &s) { s.traits->children.clear(); }},
    {"without a trait's first button", [](Scene &s) { s.Remove(*s.trait[1], *s.buttons[1 << 8 | 10]); }},
    {"without a trait's buttons", [](Scene &s) { s.trait[4]->children.clear(); }},
    {"without the first sign", [](Scene &s) { s.Remove(*s.sign, *s.buttons[cTSWinProcZodiacCtrl::kSignButtons | 1]); }},
    {"without any sign", [](Scene &s) { s.sign->children.clear(); }},
    {"without a picture", [](Scene &s) { s.Remove(*s.sign, *s.picture[4]); }},
    {"without a name", [](Scene &s) { s.Remove(*s.sign, *s.name); }},
};

} // namespace

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Traits>()
{
    static const PanelClass facts = FactsOf<Traits>(0x606333, 0x60638a);
    return facts;
}
} // namespace uipanelfx

DIFF_TEST(cTSUICASComponentTraits_Create, 0x60647b)
{
    CheckFactory<Traits>(ctx, 0x60647b, [](const Traits &panel) { LogControls(const_cast<Traits &>(panel)); });
}
// The constructor, the destructor (0x60638a), the deleting one (0x60640b) and QueryInterface (0x60665d).
DIFF_TEST(cTSUICASComponentTraits_Lifetime, 0x606333)
{
    CheckInterfacesAndDeleting<Traits, Scene>(ctx, nTSUICAS::cITSUICASComponentTraits::kIid, 0x290, true);
    // An end without Shutdown lets go of the procedures.
    ComparePanel<Traits, Scene>(ctx, "destructor", "ended", [](TraitsSubject &panel, Scene &scene) {
        Init(panel, scene);
        for (cTSUITabGroup *group : scene.TabGroups(*panel.get())) panel.Run<void>(0x745f39, group);
        panel.Fn<void>(0x60638a);
        Log("ended");
        scene.CheckReferences();
        panel.Rebuild();
        PlacePanel(panel, scene.world);
    });
}

// Init (0x6064c4), Open (0x60642d), what they show (0x6066e3, 0x606736) and Shutdown (0x6066be). The controls: 0x75e140,
// 0x75e2d2, 0x7ced3e, 0x75e4b0, 0x75e56f, 0x75e467, 0x7cef19; and their ends: 0x75e1d6, 0x75e255, 0x75e18a, 0x75e236,
// 0x75e4ec, 0x75e536, 0x75e483, 0x7cef5e, 0x75e6b8.
DIFF_TEST(cTSUICASComponentTraits_InitAndOpen, 0x6064c4)
{
    for (const Variant &script : kScripts)
        for (bool detach : {false, true})
            ComparePanel<Traits, Scene>(ctx, std::string("init ") + script.name + N(detach), "opened 1", [&](TraitsSubject &panel, Scene &scene) {
                script.change(scene);
                Init(panel, scene);
                Log("opened " + N(panel.CallFace<bool>(kFace, 6)));
                // The windows go before the panel, or after it.
                if (!detach) return;
                for (Window *window : {scene.trait[0], scene.traits, scene.sign}) CallSlot<bool>(window, 5);
                LogControls(*panel.get());
            });
}
// A window that does not take its procedure: the control is there without one.
DIFF_TEST(cTSUICASComponentTraits_WindowsRefuse, 0x6064c4)
{
    for (int refused = 1; refused < 4; ++refused)
        ComparePanel<Traits, Scene>(ctx, "refused " + N(refused), "sign in", [&](TraitsSubject &panel, Scene &scene) {
            // The trait's own window: the control's other traits are there.
            Win &window = *scene.trait[static_cast<size_t>(refused)];
            window.gen.On<7, 1>([&window](const uint32_t *) { return Log(window.name + " refuses"), false; });
            Init(panel, scene);
            Log("opened " + N(panel.CallFace<bool>(kFace, 6)));
        });
}

// The player's choices: 0x60644e, 0x6065d9 and 0x60661c; 0x75e274, 0x75e296, 0x75e41d, 0x75e3e0; 0x7cee30, 0x7ceec6,
// 0x7cecf1, 0x7cec68, 0x7cef35; 0x75e555, 0x75e567, 0x75e5d1, 0x75e5ef, 0x75e614, 0x75e653.
DIFF_TEST(cTSUICASComponentTraits_ChooseTraits, 0x6065d9)
{
    ComparePanel<Traits, Scene>(ctx, "choose traits", "editor.data 0xc7 = 1", [](TraitsSubject &panel, Scene &scene) {
        scene.sim.data[kTraitsData] = 0;
        Init(panel, scene);
        panel.CallFace<bool>(kFace, 6);
        for (uint32_t trait : {0u, 1u, 4u, 0u, 3u, 2u, 0u})
            for (uint32_t id : {10u, 12u, 12u, 11u}) {
                if (trait != 0 && id == 11) continue;
                scene.Click(*scene.buttons[trait << 8 | id]);
                scene.Tell(*scene.traits, cTSWinProcRadioGroup::kChoiceChanged, id, 0);
                scene.sim.sign = static_cast<int16_t>(1 + (trait * 5 + id) % kSigns); // the traits make another sign
                Send(panel, cTSWinProcTraitsCtrl::kTraitsChanged, 0x77);
            }
    });
}
// The bits of the traits there are.
DIFF_TEST(cTSUICASComponentTraits_ChooseWithoutATrait, 0x6065d9)
{
    ComparePanel<Traits, Scene>(ctx, "choose without a trait", "editor.data 0xc7 = ", [](TraitsSubject &panel, Scene &scene) {
        scene.Remove(*scene.traits, *scene.trait[2]);
        Init(panel, scene);
        for (uint32_t trait : {0u, 4u}) {
            scene.Click(*scene.buttons[trait << 8 | 12]);
            Send(panel, cTSWinProcTraitsCtrl::kTraitsChanged, 0x77);
        }
    });
}
DIFF_TEST(cTSUICASComponentTraits_ChooseSign, 0x60661c)
{
    ComparePanel<Traits, Scene>(ctx, "choose sign", "editor.sign = 12", [](TraitsSubject &panel, Scene &scene) {
        Init(panel, scene);
        panel.CallFace<bool>(kFace, 6);
        for (uint32_t sign : {1u, 12u, 12u, 7u, 5u}) {
            scene.Click(*scene.buttons[cTSWinProcZodiacCtrl::kSignButtons | sign]);
            // Every pair of bits, both of a trait at once too.
            scene.sim.data[kTraitsData] = static_cast<int16_t>(0x1b1 * sign);
            Send(panel, cTSWinProcRadioGroup::kChoiceChanged, 0x77);
        }
        // Clicks of what is no button of the group.
        for (uint32_t id : {cTSWinProcZodiacCtrl::kSignButtons, 0u}) scene.Tell(*scene.sign, WindowMessage::kCommand, cTSUIWinHandler::kButtonClicked, id);
        // Other commands, and a command without a window.
        scene.Tell(*scene.sign, WindowMessage::kCommand, cTSUIWinHandler::kButtonClicked + 1, cTSWinProcZodiacCtrl::kSignButtons | 1);
        WindowMessage message = Message(WindowMessage::kCommand, cTSUIWinHandler::kButtonClicked, cTSWinProcZodiacCtrl::kSignButtons | 1);
        Log("without a window " + N(CallSlot<bool>(scene.sign->proc, 13, static_cast<void *>(nullptr), &message)));
        for (Window *window : {scene.sign, scene.traits, scene.trait[1]})
            Log(window->name + " attached to nothing " + N(CallSlot<bool>(window->proc, 6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
    });
}
// The groups' answers, for what the panel does not look at: 0x7ced3e, 0x7ceec6, 0x7cecf1, 0x7cec68, 0x75e2d2, 0x75e56f.
DIFF_TEST(cTSWinProcRadioGroup_Members, 0x7ceec6)
{
    const auto member = [&](TraitsSubject &panel, uint32_t rva, auto ours, auto *object, auto... args) {
        using Result = decltype((object->*ours)(args...));
        if (panel.route != Route::kOriginal) return (object->*ours)(args...);
        return ctx.Original<Result(__thiscall *)(const void *, decltype(args)...)>(rva)(object, args...);
    };
    for (bool isFull : {true, false})
        ComparePanel<Traits, Scene>(ctx, "group " + N(isFull), "selected 12 1", [&](TraitsSubject &panel, Scene &scene) {
            if (!isFull) scene.Remove(*scene.trait[0], *scene.buttons[10]);
            Init(panel, scene);
            cTSWinProcRadioGroup *const group = panel->mTraits->mTraits[0].Get();
            for (uint32_t id : {12u, 10u, 11u, 9u, 0u, 12u}) {
                if (isFull || id != 10) Log("index of " + N(id) + ": " + N(member(panel, 0x7cec68, &cTSWinProcRadioGroup::IndexOf, group, id)));
                Log("selected " + N(id) + " " + N(member(panel, 0x7ceec6, &cTSWinProcRadioGroup::Select, group, id)));
                Log("now " + N(member(panel, 0x7cecf1, &cTSWinProcRadioGroup::GetSelected, group)));
            }
            for (TabButton *button : {scene.buttons[10], scene.buttons[11], scene.buttons[12]}) button->isOn = false;
            Log("none " + N(member(panel, 0x7cecf1, &cTSWinProcRadioGroup::GetSelected, group)));

            // Attached once more, each time without the buttons it had.
            const auto attach = [&](cIGZUnknown *window, uint32_t first, uint32_t last, uint32_t selected) {
                CallSlot<bool>(group, 7, scene.trait[0], nullptr);
                Log("attach " + N(first) + "-" + N(last) + ", " + N(selected) + ": " +
                    N(member(panel, 0x7ced3e, &cTSWinProcRadioGroup::Attach, group, window, first, last, selected)) + ", " +
                    N(static_cast<int32_t>(group->mButtons.size())));
            };
            auto *const window = scene.trait[0]->gen.As<cIGZUnknown>();
            attach(window, 10, 12, 0);
            attach(window, 11, 12, 12);
            attach(window, 11, 11, 10);
            attach(window, 20, 22, 0);
            attach(window, 12, 11, 0);
            attach(nullptr, 10, 12, 11);

            cTSWinProcTraitsCtrl *const traits = panel->mTraits.Get();
            const auto attachTraits = [&](cIGZUnknown *itsWindow, uint32_t first) {
                CallSlot<bool>(traits, 7, scene.traits, nullptr);
                Log("traits from " + X(first) + ": " + N(member(panel, 0x75e2d2, &cTSWinProcTraitsCtrl::Attach, traits, itsWindow, first)));
                LogControls(*panel.get());
            };
            attachTraits(scene.traits->gen.As<cIGZUnknown>(), Traits::kFirstTraitWindow);
            attachTraits(scene.traits->gen.As<cIGZUnknown>(), Traits::kFirstTraitWindow + 3);
            attachTraits(nullptr, Traits::kFirstTraitWindow);

            cTSWinProcZodiacCtrl *const sign = panel->mSign.Get();
            const auto attachSign = [&](cIGZUnknown *itsWindow) {
                CallSlot<bool>(sign, 7, scene.sign, nullptr);
                Log("sign: " + N(member(panel, 0x75e56f, &cTSWinProcZodiacCtrl::Attach, sign, itsWindow)));
                LogControls(*panel.get());
            };
            attachSign(scene.sign->gen.As<cIGZUnknown>());
            attachSign(nullptr);
        });
}
// A window without one of its signs: the buttons after it are not where their ids would have them (0x7cec68).
DIFF_TEST(cTSWinProcRadioGroup_MissingButton, 0x7cec68)
{
    ComparePanel<Traits, Scene>(ctx, "missing button", "index of 3: 1", [&](TraitsSubject &panel, Scene &scene) {
        const uint32_t first = cTSWinProcZodiacCtrl::kSignButtons;
        scene.Remove(*scene.sign, *scene.buttons[first | 2]);
        scene.sim.sign = 3;
        Init(panel, scene);
        cTSWinProcRadioGroup *const group = panel->mSign.Get();
        // The last sign would be one past the last button.
        for (uint32_t sign = 0; sign < kSigns; ++sign) {
            const uint32_t id = first | sign;
            const int32_t index = panel.route == Route::kOriginal ? ctx.Original<int32_t(__thiscall *)(const void *, uint32_t)>(0x7cec68)(group, id)
                                                                  : group->IndexOf(id);
            Log("index of " + N(sign) + ": " + N(index));
        }
    });
}

// Changes of others: the panel shows them again (0x606715), and every other message goes to the base class.
DIFF_TEST(cTSUICASComponentTraits_NotifyPanels, 0x606715)
{
    for (uint32_t event : {0u, 0x400u, 0x401u, 0x3ffu, 0xfffffbffu, 0xffffffffu})
        ComparePanel<Traits, Scene>(ctx, "notify " + X(event), "traits in", [&](TraitsSubject &panel, Scene &scene) {
            Init(panel, scene);
            panel.On<0x168, 6, 0>([](const uint32_t *) { return Log("Open"), Al(true); });
            panel.CallFace<void>(kFace, 8, event);
        });
}
DIFF_TEST(cTSUICASComponentTraits_WithoutEditorOrControls, 0x60644e)
{
    for (int i = 0; i < 4; ++i)
        ComparePanel<Traits, Scene>(ctx, "without " + N(i), "message 0x319fa578: 1", [&](TraitsSubject &panel, Scene &scene) {
            if (i & 1) scene.world.root.children.clear();
            Init(panel, scene);
            if (i & 2) panel->mSimEditor = nullptr;
            for (uint32_t id : {cTSWinProcRadioGroup::kChoiceChanged, cTSWinProcTraitsCtrl::kTraitsChanged}) Send(panel, id);
            if (i & 2) return;
            Log("opened " + N(panel.CallFace<bool>(kFace, 6)));
            panel->mCatalog.Assign(scene.world.catalog.As<cITSWinProcCollectionsCatalog>());
            panel.On<0, 178, 1>([](const uint32_t *a) { return Log("OnCollectionSelected(" + N(a[0]) + ")"), 0u; });
            Send(panel, WindowMessage::kCommand, Component::kCollectionSelected, 3);
        });
}
