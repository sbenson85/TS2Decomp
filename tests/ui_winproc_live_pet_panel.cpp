// Differential tests for the live mode panel for a pet (docs/subsystems/ui-game.md, "Live mode panel for a pet"):
//   - cTSWinProcLivePetPanel  (0x118 bytes, vtables 0xde519c, +8 0xde5220, +0x14 0xde5264, +0x18 0xde5278, +0xb8 0xde528c)
//
// Create (0x645383) is hooked; everything else of the class is reached from there through our vtables and members, so a
// scenario runs on an object the original's constructor made and on ours. The world is that of the panel for a Sim
// (tests/ui_winproc_live_panel_fx.h), with the pets' windows, sub-panels and texts. Slots: 0 0x6454c7, 3 0x64531f, 5
// 0x645138, 6 0x645a00, 7 0x6461a7, 13 0x646055, 25 0x645547, 26 0x645ff7, 28 0x646465; at +8 4 0x64552a, 5 0x645870; at
// +0x14 3 0x64515a. Members that are no slots: 0x6451d8 MakePanel, 0x646b43 UpdateDaysLeft, 0x64648e UpdateAge, 0x646308
// UpdateMood, 0x6456ec ShowMoodCallout, 0x6454b0 HideMoodCallout. One table in ours, read for each sub-panel: 0x6453cc,
// 0x645405, 0x645477 and 0x64543e.
//
// Narrowings:
//   - 0x644e56: the original leaves +0x10c, +0x110 and +0x114 unset (0x644f12 is its last store); ours are 0. The heads of
//     the base's two sets (+0x44, +0x50, made by 0x778514) are nodes of their own on each side.
//   - 0x645a00, 0x6461a7: the toolbar is there: 0x645f5d and 0x6461b3 use it unchecked, as ours.
//   - 0x645547: all four sub-panels were made: 0x645615 uses an entry of the row unchecked; ours asks (ours alone in
//     TSWinProcLivePetPanel_MissingSubPanel). It gets kNoPanel or a sub-panel: every caller passes one of these.
//   - 0x645870, 0x646055: the windows of the layout are there, as in the game's one script: 0x645899 and 0x646153, and what
//     follows them, use them unchecked, as ours.
//   - 0x64648e: which text a young pet has goes by its species there (person data 0xba), in ours by its age category, which
//     0x51b480 takes from the same data. The world's pets have both.
//   - 0x64648e: the order in which the parts of the ages are shown and hidden (0x6465c3 to 0x6466b1) is
//     not compared, see SortAgeWindows.
//   - 0x646308: the 1 it leaves in al (0x64645e) is not compared: 0x64535c and 0x646485 go on without it, ours answers
//     nothing.
#include "ui_winproc_live_panel_fx.h"

#include "ui/cTSWinProcLivePetPanel.h"

using namespace simpanel;

namespace petpanel {

using PetPanel = cTSWinProcLivePetPanel;

inline const ClassFacts kPetFacts{PetPanel::kSize,
                                  0x644e56,
                                  0x644f4f,
                                  {{0, PetPanel::kOriginalVTable, 32},
                                   {8, PetPanel::kOriginalFaceVTable, 16},
                                   {0x14, PetPanel::kOriginalToggleVTable, 4},
                                   {0x18, PetPanel::kOriginalTargetVTable, 4},
                                   {0xb8, PetPanel::kOriginalPanelVTable, 3}}};

} // namespace petpanel

namespace vacdlg {
template <> inline const ClassFacts &FactsOf<petpanel::PetPanel>() { return petpanel::kPetFacts; }
} // namespace vacdlg

using namespace petpanel;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcLivePetPanel+0", PetPanel::kOriginalVTable, &PetPanel::OwnVTable},
    {"cTSWinProcLivePetPanel+8", PetPanel::kOriginalFaceVTable, &PetPanel::OwnFaceVTable},
    {"cTSWinProcLivePetPanel+20", PetPanel::kOriginalToggleVTable, &PetPanel::OwnToggleVTable},
    {"cTSWinProcLivePetPanel+24", PetPanel::kOriginalTargetVTable, &PetPanel::OwnTargetVTable},
    {"cTSWinProcLivePetPanel+184", PetPanel::kOriginalPanelVTable, &PetPanel::OwnPanelVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPersonInfoChanged = 0x4c4f2887, kRefreshMood = 0x7ab56431, kPersonSelected = 0x2d1bd953;
constexpr uint32_t kCommand = 3, kClicked = 0x287259f6, kEntered = 0x1000, kLeft = 0x2000, kResized = 0x2c6b2ef8;

// The pets' sub-panels, by their place in the row.
constexpr uint32_t kPetClasses[4] = {0x47e17d13, 0x47e17d0e, 0xf155d4c0, 0xd14a8232};
constexpr uint32_t kPetScripts[4] = {0x49064905, 0x49065002, 0xfeed2006, 0xfeed2008};
constexpr uint32_t kPetWindows[4] = {0x49064905, 0x49065002, 0x49065003, 0xfeed2008};

constexpr uint32_t kPetButtons = 0x31d5ba3a, kPetRightEnd = 0xd152176b, kMoodBarHost = 0x49064803, kMoodAnchor = 0x4906480d,
                   kAges = 0x2e9af844, kFamiliarPart = 0x0ad8a9f0, kClock = 0x37d82a93;
constexpr uint32_t kPetAges[6] = {0xad8a9f0b, 0xad8a9f0e, 0xad8a9f0f, 0xbd8a9f0b, 0xbd8a9f0e, 0xbd8a9f0f};
constexpr uint32_t kSavedClosed = 0x91548a8c, kSavedOpen = 0x91548a7d, kSavedLast = 0x91548a87;

// What cITSPerson::GetAgeCategory answers, and the species (person data 0xba) such a pet has.
struct PetKind {
    const char *name;
    uint32_t category;
    uint16_t species;
};
constexpr PetKind kPetKinds[] = {{"large dog", 5, 1},  {"elder large dog", 6, 1}, {"small dog", 7, 2},
                                 {"elder small dog", 8, 2}, {"cat", 9, 3},        {"elder cat", 10, 3},
                                 {"large puppy", 11, 1}, {"small puppy", 11, 2},  {"kitten", 12, 3}};

struct PetWorld : PanelWorld {
    uint32_t category = 9;
    bool familiar = false;
    static inline PetWorld *sPets = nullptr;
    explicit PetWorld(difftest::Context &ctx) : PanelWorld(ctx)
    {
        sPets = this;
        for (LiveSim *pet : {&sim, &otherSim}) {
            pet->Get<19>(category);
            pet->data[0xba] = 3;
        }
        AddWin(*parts, "petRightEnd", kPetRightEnd);
        AddButtonRow("petButtons", kPetButtons);
        for (const auto &[label, id] : {std::pair{"pause", PetPanel::kPauseButton}, {"normal", PetPanel::kNormalSpeedButton},
                                        {"fast", PetPanel::kFastSpeedButton}, {"fastest", PetPanel::kFastestSpeedButton}})
            AddControl<PanelButton>(*parts, label, id);
        Win &ages = WinAt(kAges);
        for (int i = 3; i < 6; ++i) {
            const std::string label = "agePet" + N(i);
            Win &age = AddWin(ages, label, kPetAges[i]);
            AddWin(age, label + ".barHost", 1);
            for (uint32_t id : {2u, 3u}) AddControl<Picture>(age, label + ".day" + S(id), id);
        }
        AddWin(ages, "ageFamiliar", kFamiliarPart);
        const struct {
            uint16_t table, entry;
            const char *text;
        } texts[] = {{0x83, 0x36, "puppy, %d left"}, {0x83, 0x37, "kitten, %d left"},    {0x83, 0x38, "puppy's last"},
                     {0x83, 0x39, "kitten's last"},  {0x83, 0x3a, "pet, %d left"},       {0x83, 0x3b, "pet's last"},
                     {0x335, 2, "a familiar"},       {0x83, 0x3d, "elder pet, %d days"}};
        for (const auto &text : texts) Text_(kTexts, text.table, text.entry, text.text);
    }
    ~PetWorld() { sPets = nullptr; }
    void Become(const PetKind &kind)
    {
        category = kind.category;
        sim.data[0xba] = kind.species;
    }
    uint32_t MakePetObject(uint32_t classId, uint32_t iid, uint32_t out)
    {
        const auto *const found = std::find(std::begin(kPetClasses), std::end(kPetClasses), classId);
        if (found == std::end(kPetClasses)) return MakeObject(classId, iid, out);
        Log("create " + X(classId) + " " + X(iid));
        Put(out, nullptr);
        if (iid != 0x22e85d8e) std::abort();
        if (noClass.count(classId)) return Al(false);
        SubPanel &panel = Make<SubPanel>("panel" + N(static_cast<int32_t>(found - kPetClasses)));
        panel.Watch(*this);
        difftest::NotCounted quiet;
        if (noFace.count(classId)) panel.faces.erase(0xcbb39432);
        panels[classId] = &panel;
        ++panel.refs;
        Put(out, &panel);
        return Al(true);
    }
    // The window of the career's script has another id than the script.
    bool LoadPetScript(uint32_t script, Win *host, Obj *procedure)
    {
        const size_t before = host->children.size();
        const bool isLoaded = LoadScript(script, host, procedure);
        if (host->children.size() != before && script == kPetScripts[2]) host->children.back()->win->id = kPetWindows[2];
        return isLoaded;
    }
};

cIGZCOM *__cdecl StandPetCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) { return PetWorld::sPets->MakePetObject(a[0], a[1], a[2]); });
    return com.As<cIGZCOM>();
}
bool __cdecl StandLoadPetScript(uint32_t script, cIGZUnknown *host, cIGZWinProc *procedure, cIGZScriptableControlSet **out,
                                bool screenSized)
{
    Log("LoadUIScript(" + X(script) + "," + NameOf(U(host)) + "," + NameOf(U(procedure)) + "," + (out ? "out" : "null") + "," +
        N(screenSized) + ")");
    return PetWorld::sPets->LoadPetScript(script, reinterpret_cast<Win *>(host), reinterpret_cast<Obj *>(procedure));
}
bool __cdecl StandIsFamiliar(cITSPerson *person)
{
    if (!person) std::abort();
    return PetWorld::sPets->familiar;
}

struct PetStands {
    PanelStands panel;
    shape::StandIn com{0x1ae18d, &GZCOM, &StandPetCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadPetScript};
    shape::StandIn familiar{0x54b3e0, &IsFamiliar, &StandIsFamiliar};
};

struct PetCalls {
    difftest::Context &ctx;
    Subject<PetPanel> &subject;
    PetWorld &world;
    PetPanel *operator->() { return subject.get(); }
    // A member that is no slot: the original's at `rva`, or ours.
    template <class R, class... P, class... A> void Do(uint32_t rva, R (PetPanel::*member)(P...), A... a)
    {
        if (subject.route == Route::kOriginal) ctx.Original<void(__thiscall *)(void *, P...)>(rva)(subject.get(), a...);
        else (subject.get()->*member)(a...);
    }
    template <class R, class... A> R Slot(unsigned slot, A... a) { return subject.template Call<R>(slot, a...); }
    template <class R, class... A> R Face(uint32_t offset, unsigned slot, A... a)
    {
        return subject.template CallFace<R>(offset, slot, a...);
    }
    uint32_t Attach(Win *window) { return Slot<uint32_t>(6, static_cast<void *>(window), static_cast<void *>(nullptr)); }
    uint32_t Detach() { return Slot<uint32_t>(7, static_cast<void *>(&world.window), static_cast<void *>(nullptr)); }
    uint32_t Send(uint32_t slot, WindowMessage message)
    {
        return Slot<uint32_t>(slot, static_cast<void *>(&world.window), &message);
    }
    void Select(int32_t index, bool layOut) { Slot<void>(25, index, layOut); }
    void ShowCallout() { Do(0x6456ec, &PetPanel::ShowMoodCallout); }
    void HideCallout() { Do(0x6454b0, &PetPanel::HideMoodCallout); }
    // Attached, with a pet of which nothing has been shown yet.
    void Open()
    {
        Attach(&world.window);
        subject->mPerson = world.sim.As<cITSPerson>();
        subject->mShownDaysLeft = 0;
        ForgetLog();
    }
    void LogHeld()
    {
        std::string line = "held:";
        PetPanel *const panel = subject.get();
        const auto add = [&line](const auto &...held) { ((line += " " + NameOf(U(held.Get()))), ...); };
        add(panel->mMoodBar, panel->mPlatinumMoodMarks[0], panel->mPlatinumMoodMarks[1]);
        for (const auto &bar : panel->mAgeBars) add(bar);
        add(panel->mAgeButton, panel->mSubPanelHost, panel->mPanelButtons, panel->mMoodHost, panel->mAgeParts, panel->mLeftEnd,
            panel->mSubPanelFrame, panel->mRightEnd, panel->mOpenRightEnd, panel->mClosedMark);
        for (const auto &entry : panel->mPanels) add(entry.mWindow, entry.mPanel);
        Log(line + (panel->mMoodCallout ? ", callout" : ""));
    }
    void LogState()
    {
        const PetPanel *const panel = subject.get();
        Log("open " + N(panel->mOpenPanel) + ", last " + N(panel->mLastOpenPanel) + ", closed " + N(panel->mClosedByToggle));
    }
    void LogPlaces()
    {
        std::string line = "places:";
        for (Obj *child : world.parts->children) {
            const Win &w = *child->win;
            line += " " + w.name + "(" + N(w.left) + "," + N(w.top) + "," + N(w.width) + "," + N(w.height) + "," +
                    N(w.flags & 1) + ")";
        }
        for (const cTSWinProcLivePanelBase::PanelEntry &entry : subject->mPanels) {
            const Win &w = *reinterpret_cast<const Win *>(entry.mWindow.Get());
            line += " " + w.name + "(" + N(w.left) + "," + N(w.top) + "," + N(w.flags & 1) + ")";
        }
        Log(line + ", panel " + N(world.window.width));
    }
};

using PetTweak = std::function<void(PetWorld &)>;
const PetTweak kNoTweak = [](PetWorld &) {};

template <class Scenario>
void RunPet(difftest::Context &ctx, const std::string &what, const std::string &expected, const PetTweak &tweak, Scenario scenario)
{
    Compare<PetPanel, PetWorld>(
        ctx, what, expected, tweak,
        [&](Subject<PetPanel> &subject, PetWorld &world) {
            PetCalls call{ctx, subject, world};
            scenario(call);
            SortAgeWindows();
        },
        {Route::kOriginal, Route::kOurs});
}
// The same with the panel attached.
template <class Scenario>
void RunOpenPet(difftest::Context &ctx, const std::string &what, const std::string &expected, const PetTweak &tweak,
                Scenario scenario)
{
    RunPet(ctx, what, expected, tweak, [&](PetCalls &call) {
        call.Open();
        scenario(call);
    });
}

void *Construct(difftest::Context &ctx, Route route, void *memory)
{
    if (route == Route::kOriginal) return ctx.Original<void *(__thiscall *)(void *)>(0x644e56)(memory);
    return ::new (memory) PetPanel;
}
void Destruct(difftest::Context &ctx, Route route, void *memory)
{
    if (route == Route::kOriginal) ctx.Original<void(__thiscall *)(void *)>(0x644f4f)(memory);
    else static_cast<PetPanel *>(memory)->~PetPanel();
}

constexpr bool kBools[] = {false, true};

} // namespace

DIFF_TEST(TSWinProcLivePetPanel_Construct, 0x644e56) // and 0x644f4f
{
    PetStands stands;
    alignas(8) uint8_t memory[2][sizeof(PetPanel)];
    std::memset(memory, 0xcd, sizeof memory);
    for (const Route route : {Route::kOriginal, Route::kOurs}) {
        ++ctx.cases;
        uint8_t *const at = memory[route == Route::kOurs];
        if (Construct(ctx, route, at) != at) ctx.Fail("%s: does not return the object", RouteName(route));
    }
    const std::set<uint32_t> skipped = {0x44, 0x50, 0x10c, 0x110, 0x114};
    for (uint32_t offset = 0; offset < sizeof(PetPanel); offset += 4) {
        if (skipped.count(offset)) continue;
        const uint32_t original = vtpair::WordAt(memory[0], offset), ours = vtpair::WordAt(memory[1], offset);
        ++ctx.cases;
        if (!vtpair::Same(original, ours)) ctx.Fail("+0x%x is %x, ours %x", offset, original, ours);
    }
    ++ctx.cases;
    const auto *const made = reinterpret_cast<const PetPanel *>(memory[1]);
    if (made->mUnidentified10C != 0 || made->mShownDaysLeft != 0 || made->mUnidentified114 != 0)
        ctx.Fail("ours leaves something unset");
    for (const Route route : {Route::kOriginal, Route::kOurs}) Destruct(ctx, route, memory[route == Route::kOurs]);

    RunPet(ctx, "message ids", "window id 0x7ab56431", kNoTweak, [](PetCalls &call) {
        for (const uint32_t id : call->mMessageIds) Log("id " + X(id));
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
        call.LogState();
    });
    // Without a detach the destructor gives back all it holds, the callout too.
    RunPet(ctx, "the destructor lets go", "mood gone", kNoTweak, [](PetCalls &call) {
        call.Open();
        call.ShowCallout();
        call.LogHeld();
    });
}

DIFF_TEST(TSWinProcLivePetPanel_Create, 0x645383) // and 0x645138
{
    PetStands stands;
    for (const Route route : {Route::kOriginal, Route::kHooked}) {
        difftest::AllocationCounter counter;
        void *const face = CallFree<void *>(ctx, route, 0x645383);
        void *out = nullptr;
        ++ctx.cases;
        if (!CallSlot<bool>(face, 0, 0x915335b8u, &out) || out != face) ctx.Fail("%s: not the face it hands out", RouteName(route));
        const auto side = route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
        ++ctx.cases;
        if (!vtpair::IsTableOf(vtpair::WordAt(static_cast<uint8_t *>(face) - 0xb8), side, PetPanel::kOriginalVTable))
            ctx.Fail("%s: no panel", RouteName(route));
        const uint32_t left = CallSlot<uint32_t>(face, 2); // the last reference deletes it
        const int64_t blocks = counter.Blocks();
        ++ctx.cases;
        if (left != 0 || blocks != 0)
            ctx.Fail("%s: %u references, %d blocks left", RouteName(route), left, static_cast<int>(blocks));
    }
    for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
        for (const Route route : {Route::kOriginal, Route::kOurs}) {
            void *const block = ::operator new(sizeof(PetPanel));
            shape::DeleteRecorder deletes;
            Construct(ctx, route, block);
            deletes.Begin();
            void *const result = CallSlot<void *>(block, 5, flags);
            deletes.End();
            const bool isDeleted = deletes.Count() > 0 && deletes.Is(deletes.Count() - 1, block, sizeof(PetPanel));
            ++ctx.cases;
            if (result != block || isDeleted != ((flags & 1) != 0))
                ctx.Fail("deleting destructor (%s, flags %u): deleted %d", RouteName(route), flags, isDeleted);
            deletes.Release();
            if (!isDeleted) ::operator delete(block);
        }
    }
}

DIFF_TEST(TSWinProcLivePetPanel_QueryInterface, 0x6454c7)
{
    PetStands stands;
    RunPet(ctx, "interfaces", " true +0xb8", kNoTweak, [](PetCalls &call) {
        call.Slot<uint32_t>(1); // never down to none: that deletes it
        const uint32_t iids[] = {0x915335b8, 0x9154a270, 0x452294aa, 0xcbb39432, 1, 0x22e85d8e, 0, 0x77d98e47, 0x715335af};
        for (const FaceTable &face : FactsOf<PetPanel>().faces) {
            for (const uint32_t iid : iids) {
                void *out = &call;
                const uint32_t found = call.Face<uint32_t>(face.offset, 0, iid, &out);
                Log(X(face.offset) + ": " + X(iid) + " " + B(found) +
                    ((found & 0xff) ? " +" + X(U(out) - U(call.subject.get())) : "") + ", " +
                    S(call.Face<uint32_t>(face.offset, 1)));
                call.Face<uint32_t>(face.offset, 2);
                if ((found & 0xff) != 0) call.Face<uint32_t>(face.offset, 2);
                Log("none " + B(call.Face<uint32_t>(face.offset, 0, iid, static_cast<void **>(nullptr))));
            }
        }
    });
}

DIFF_TEST(TSWinProcLivePetPanel_Attach, 0x645a00) // and 0x6461a7, 0x6451d8
{
    PetStands stands;
    const std::pair<const char *, PetTweak> variants[] = {
        {"all there", kNoTweak},
        {"no fill bars", [](PetWorld &w) { w.noClass.insert(kFillBarClass); }},
        {"no step bars", [](PetWorld &w) { w.noClass.insert(kStepBarClass); }},
        {"no places for the bars", [](PetWorld &w) { w.Remove(kMoodBarHost), w.Remove(kPetAges[1]), w.Remove(kPetAges[3], 1); }},
        {"no trigger", [](PetWorld &w) { w.Remove(kMoodTrigger); }},
        {"no parts", [](PetWorld &w) { w.window.children.clear(); }},
        {"no host for the sub-panels", [](PetWorld &w) { w.Remove(kSubPanelHost); }},
        {"no class of the motives", [](PetWorld &w) { w.noClass = {kPetClasses[0]}; }},
        {"no script of the relationships", [](PetWorld &w) { w.noScript = {kPetScripts[1]}; }},
        {"no window of the career", [](PetWorld &w) { w.noScriptWindow = {kPetScripts[2]}; }},
        {"another class of the petology", [](PetWorld &w) { w.noFace = {kPetClasses[3]}; }},
        {"no state", [](PetWorld &w) { w.stateObj = nullptr; }},
        {"a saved state", [](PetWorld &w) { w.saved = {{kSavedClosed, 1}, {kSavedOpen, 2}, {kSavedLast, 3}}; }},
        {"another saved state", [](PetWorld &w) { w.saved = {{kSavedClosed, 0}, {kSavedOpen, 0}, {kSavedLast, 1}}; }},
    };
    for (const auto &[what, tweak] : variants) {
        RunPet(ctx, what, "attached true", tweak, [](PetCalls &call) {
            call->mClosedByToggle = true;
            call->mOpenPanel = 1;
            call->mLastOpenPanel = 2;
            Log("attached " + B(call.Attach(&call.world.window)));
            call.LogHeld();
            call.LogState();
            Log("detached " + B(call.Detach()));
            call.LogHeld();
            call.LogState();
        });
    }
    RunPet(ctx, "no window", "attached false", kNoTweak, [](PetCalls &call) {
        Log("attached " + B(call.Attach(nullptr)));
        call.LogHeld();
    });
    RunPet(ctx, "used and detached", "mood.DestroyWindow", kNoTweak, [](PetCalls &call) {
        call.Open();
        call.Select(2, true);
        call.ShowCallout();
        call->mClosedByToggle = true;
        call->mLastOpenPanel = 3;
        Log("detached " + B(call.Detach()));
        call.LogHeld();
        call.LogState();
    });
}

DIFF_TEST(TSWinProcLivePetPanel_WindowMessages, 0x64531f)
{
    PetStands stands;
    constexpr uint32_t kIds[] = {kPersonInfoChanged, kRefreshMood, kPersonSelected, 0x2d924258, 0x12345678};
    const std::pair<const char *, PetTweak> variants[] = {
        {"as it is", kNoTweak},
        {"hidden", [](PetWorld &w) { w.window.flags = 0; }},
        {"in a hidden window", [](PetWorld &w) { w.outer.flags = 0; }},
        {"nobody selected", [](PetWorld &w) { w.selected = nullptr; }},
        {"no bridge", [](PetWorld &w) { w.bridgeObj = nullptr; }},
        {"another one", [](PetWorld &w) { w.selected = &w.otherSim; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const bool isAnimating : kBools) {
            RunOpenPet(ctx, what + std::string(isAnimating ? ", animating" : ""), "answer ", tweak, [&](PetCalls &call) {
                call.world.BarOf(call->mMoodBar).animating = isAnimating;
                for (const uint32_t id : kIds) {
                    for (int i = 0; i < 3; ++i) {
                        Log(X(id));
                        Log("answer " + B(call.Send(3, Message(id, 12))));
                        if (i == 1) call.world.sim.data[0x5b] += 1; // the second repeats the last age, the third has another
                    }
                }
                call.LogState();
            });
        }
    }
    RunPet(ctx, "no window", "answer ", kNoTweak, [&](PetCalls &call) {
        for (const uint32_t id : kIds) Log("answer " + B(call.Send(3, Message(id, 12))));
    });
}

DIFF_TEST(TSWinProcLivePetPanel_Commands, 0x646055) // and 0x645ff7
{
    PetStands stands;
    std::vector<uint32_t> windows = {kMoodTrigger, kMoodTrigger + 1, 0x27d7258f, 0x1234};
    windows.insert(windows.end(), std::begin(kButtonIds), std::end(kButtonIds));
    for (const uint32_t command : {kEntered, kLeft, kClicked, 0x1001u}) {
        RunOpenPet(ctx, "command " + X(command), "answer ", kNoTweak, [&](PetCalls &call) {
            for (int round = 0; round < 2; ++round) {
                for (const uint32_t window : windows) {
                    for (int twice = 0; twice < 2; ++twice) {
                        Log("window " + X(window));
                        Log("answer " + B(call.Send(13, Message(kCommand, command, window))));
                        call.LogState();
                    }
                }
            }
        });
    }
    RunOpenPet(ctx, "the callout goes again", "mood.Hide", kNoTweak, [&](PetCalls &call) {
        for (const uint32_t window : windows) {
            call.Send(13, Message(kCommand, kEntered, window));
            call.Send(13, Message(kCommand, kLeft, window));
        }
    });
    for (const int32_t open : {-1, 0, 2, 3}) {
        RunOpenPet(ctx, "resized with " + N(open), "answer true", kNoTweak, [&](PetCalls &call) {
            call->mOpenPanel = open;
            Log("answer " + B(call.Send(13, Message(kCommand, kResized, 0x1234))));
            call.LogPlaces();
        });
    }
}

DIFF_TEST(TSWinProcLivePetPanel_SelectPanel, 0x645547) // and 0x64552a
{
    PetStands stands;
    const std::pair<const char *, PetTweak> variants[] = {
        {"all there", kNoTweak},
        {"no buttons", [](PetWorld &w) { w.Remove(kPetButtons); }},
        {"one button less", [](PetWorld &w) { w.Remove(kPetButtons, kButtonIds[1]); }},
        {"a high sub-panel", [](PetWorld &w) { w.scriptHeight = 500, w.scriptWidth = 700; }},
        {"no mood bar", [](PetWorld &w) { w.Remove(kFoldedMoodHost); }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const bool layOut : kBools) {
            RunOpenPet(ctx, what + std::string(layOut ? ", laid out" : ""), "panel3.SetShown(true)", tweak, [&](PetCalls &call) {
                call->mClosedByToggle = true;
                for (const int32_t index : {-1, 0, 0, 2, 3, 1, -1, -1, 3}) {
                    Log("select " + N(index));
                    call.Select(index, layOut);
                    call.LogState();
                    call.LogPlaces();
                    call->mClosedByToggle = true;
                }
            });
        }
    }
    RunOpenPet(ctx, "no host", "select", [](PetWorld &w) { w.Remove(kSubPanelHost); }, [](PetCalls &call) {
        for (const int32_t index : {2, -1}) {
            Log("select");
            call.Select(index, false);
            call.LogState();
        }
    });
    RunOpenPet(ctx, "an entry without its panel", "select", kNoTweak, [](PetCalls &call) {
        call->GetPanelEntry(1)->mPanel = nullptr;
        for (const int32_t index : {1, 2, -1}) {
            Log("select");
            call.Select(index, true);
            call.LogPlaces();
        }
    });
    for (const int32_t open : {-1, 0, 1, 3}) { // the control panel shows the panel
        RunOpenPet(ctx, "shown with " + N(open), "clock.SetCaption(", kNoTweak, [&](PetCalls &call) {
            call->mOpenPanel = open;
            call.Face<void>(8, 4);
            call.LogState();
            call.LogPlaces();
        });
    }
}

// Ours alone: 0x645615 uses the entry that is not there.
DIFF_TEST(TSWinProcLivePetPanel_MissingSubPanel, 0x645547)
{
    PetStands stands;
    PetWorld world(ctx);
    world.noClass = {kPetClasses[1]};
    Subject<PetPanel> subject(ctx, Route::kOurs);
    PetCalls call{ctx, subject, world};
    call.Open();
    call.Select(2, false); // the last, one up in the row
    ++ctx.cases;
    if (call->mPanels.size() != 3 || !world.panels.at(kPetClasses[3])->shown) ctx.Fail("the last is not shown");
    call.Select(0, true);
    ++ctx.cases;
    if (!world.panels.at(kPetClasses[0])->shown) ctx.Fail("the first is not shown");
}

DIFF_TEST(TSWinProcLivePetPanel_Toggle, 0x64515a)
{
    PetStands stands;
    for (const int32_t open : {-1, 0, 2}) {
        for (const int32_t last : {-1, 1}) {
            const std::string what = "open " + N(open) + ", last " + N(last);
            RunOpenPet(ctx, what, "closed 1", kNoTweak, [&](PetCalls &call) {
                call.Select(open, false);
                call->mLastOpenPanel = last;
                for (int i = 0; i < 4; ++i) {
                    Log("toggle");
                    call.Face<void>(0x14, 3);
                    call.LogState();
                }
            });
            RunOpenPet(ctx, "closed, " + what, "closed 0", kNoTweak, [&](PetCalls &call) {
                call.Select(open, false);
                call->mLastOpenPanel = last;
                call->mClosedByToggle = true;
                call.Face<void>(0x14, 3);
                call.LogState();
            });
        }
    }
}

DIFF_TEST(TSWinProcLivePetPanel_Layout, 0x645870)
{
    PetStands stands;
    for (const int32_t open : {-1, 0, 3}) {
        RunOpenPet(ctx, "open " + N(open), "panel.SetWidth(", kNoTweak, [&](PetCalls &call) {
            call->mOpenPanel = open;
            for (int i = 0; i < 2; ++i) {
                call.Face<void>(8, 5);
                call.LogPlaces();
            }
            if (open >= 0) call->GetPanelEntry(open)->mPanel = nullptr;
            call.Face<void>(8, 5);
        });
    }
    RunPet(ctx, "no window", "laid out", kNoTweak, [](PetCalls &call) {
        call.Face<void>(8, 5);
        Log("laid out");
    });
}

DIFF_TEST(TSWinProcLivePetPanel_SelectedPerson, 0x646465)
{
    PetStands stands;
    const std::pair<const char *, PetTweak> variants[] = {
        {"as it is", kNoTweak},
        {"another one", [](PetWorld &w) { w.selected = &w.otherSim; }},
        {"nobody", [](PetWorld &w) { w.selected = nullptr; }},
        {"no object information", [](PetWorld &w) { w.sim.infoObj = nullptr; }},
        {"in the mode without panels", [](PetWorld &w) { w.panelMode = 0xb; }},
    };
    for (const auto &[what, tweak] : variants) {
        RunOpenPet(ctx, what, "updated true", tweak, [](PetCalls &call) {
            for (int i = 0; i < 2; ++i) {
                call->mOpenPanel = 1;
                Log("updated " + B(call.Slot<uint32_t>(28)));
                call.LogState();
            }
            Log("person " + NameOf(U(call->mPerson.Get())));
        });
    }
}

DIFF_TEST(TSWinProcLivePetPanel_Mood, 0x646308)
{
    PetStands stands;
    const auto update = [](PetCalls &call, bool force, bool animate) {
        Log("mood " + N(force) + N(animate));
        call.Do(0x646308, &PetPanel::UpdateMood, force, animate);
    };
    for (const int32_t open : {-1, 0, 1, 3}) {
        for (const bool isAnimating : kBools) {
            RunOpenPet(ctx, "open " + N(open) + ", animating " + N(isAnimating), "mood 11", kNoTweak, [&](PetCalls &call) {
                call->mOpenPanel = open;
                call.world.BarOf(call->mMoodBar).animating = isAnimating;
                for (const float mood : {37.9f, -37.9f, 0.0f, 100.0f}) {
                    call.world.sim.mood = mood;
                    for (const bool force : kBools)
                        for (const bool animate : kBools) update(call, force, animate);
                }
                call.LogPlaces();
            });
        }
    }
    RunOpenPet(ctx, "parts that are missing", "mood 11", kNoTweak, [&](PetCalls &call) {
        call->mPlatinumMoodMarks[0] = nullptr;
        update(call, true, true);
        call->mPlatinumMoodMarks[1] = nullptr;
        update(call, true, true);
        const auto bar = call->mMoodBar;
        call->mMoodBar = nullptr;
        update(call, true, true);
        call->mMoodBar = bar;
        call->mMoodHost = nullptr;
        update(call, true, true);
        call->mPerson = nullptr;
        update(call, true, true);
    });
}

DIFF_TEST(TSWinProcLivePetPanel_DaysLeft, 0x646b43)
{
    PetStands stands;
    const auto update = [](PetCalls &call, bool force, bool animate) {
        Log("days " + N(force) + N(animate));
        call.Do(0x646b43, &PetPanel::UpdateDaysLeft, force, animate);
    };
    for (int32_t day = 0; day < 7; ++day) {
        RunOpenPet(ctx, "day " + N(day), "clock.SetCaption(", [day](PetWorld &w) {
            w.globalOf[0x22] = day, w.globalOf[0] = 23 - day, w.globalOf[5] = day * 9;
        }, [&](PetCalls &call) { update(call, true, false); });
    }
    const std::pair<const char *, PetTweak> variants[] = {
        {"no clock", [](PetWorld &w) { w.Remove(kClock); }},
        {"no simulator", [](PetWorld &w) { w.cells.Set(0x10cc2ac, nullptr); }},
        {"no object information", [](PetWorld &w) { w.sim.infoObj = nullptr; }},
        {"no parts of the ages", [](PetWorld &w) { w.Remove(kAges); }},
    };
    for (const auto &[what, tweak] : variants) {
        RunOpenPet(ctx, what, "days 11", tweak, [&](PetCalls &call) {
            for (const bool force : kBools)
                for (const bool animate : kBools) update(call, force, animate);
        });
    }
    RunOpenPet(ctx, "nobody", "clock.SetCaption(", kNoTweak, [&](PetCalls &call) {
        call->mPerson = nullptr;
        update(call, true, true);
    });
}

DIFF_TEST(TSWinProcLivePetPanel_Age, 0x64648e)
{
    PetStands stands;
    const auto update = [](PetCalls &call, bool force, bool animate) {
        Log("age " + N(force) + N(animate));
        call.Do(0x64648e, &PetPanel::UpdateAge, force, animate);
        Log("shown " + N(call->mShownDaysLeft));
    };
    std::vector<PetKind> kinds(std::begin(kPetKinds), std::end(kPetKinds));
    for (const uint32_t category : {3u, 4u, 13u}) kinds.push_back({"no pet", category, 0});
    for (const PetKind &kind : kinds) {
        for (const bool isFamiliar : kBools) {
            RunOpenPet(ctx, kind.name + std::string(isFamiliar ? ", a familiar" : ""), "ageButton.SetTooltip(",
                       [&](PetWorld &w) { w.Become(kind), w.familiar = isFamiliar; }, [&](PetCalls &call) {
                for (const auto &[all, left] :
                     {std::pair{20, 7}, {20, 0}, {20, 1}, {20, 20}, {5, 9}, {0, 0}, {20, -1}, {300, 299}}) {
                    call.world.sim.data[0x9c] = static_cast<uint16_t>(all);
                    call.world.sim.data[0x5b] = static_cast<uint16_t>(left);
                    Log(N(left) + " of " + N(all));
                    for (const bool force : {false, false, true})
                        for (const bool animate : kBools) update(call, force, animate);
                }
            });
        }
    }
    RunOpenPet(ctx, "days before", "ageButton.SetTooltip(", [](PetWorld &w) { w.Become(kPetKinds[5]); }, [&](PetCalls &call) {
        for (const int32_t before : {0, 1, 0x7fff, -5}) {
            call.world.sim.data[0x5c] = static_cast<uint16_t>(before);
            update(call, true, false);
        }
    });
    const std::pair<const char *, PetTweak> variants[] = {
        {"no button", [](PetWorld &w) { w.Remove(kAgeButton); }},
        {"no bars", [](PetWorld &w) { w.noClass.insert(kStepBarClass); }},
        {"no part of the age", [](PetWorld &w) { w.Remove(kPetAges[1]); }},
        {"one picture", [](PetWorld &w) { w.Remove(kPetAges[1], 2); }},
        {"the other picture", [](PetWorld &w) { w.Remove(kPetAges[1], 3); }},
        {"no part of the familiar", [](PetWorld &w) { w.familiar = true, w.Remove(kFamiliarPart); }},
    };
    for (const auto &[what, tweak] : variants) {
        RunOpenPet(ctx, what, "age 11", tweak, [&](PetCalls &call) {
            update(call, true, true);
            update(call, true, false);
        });
    }
    RunOpenPet(ctx, "nobody", "age 11", kNoTweak, [&](PetCalls &call) {
        call->mPerson = nullptr;
        update(call, true, true);
    });
    RunPet(ctx, "no window", "age 11", kNoTweak, [&](PetCalls &call) {
        call->mPerson = call.world.sim.As<cITSPerson>();
        call->mShownDaysLeft = 0;
        update(call, true, true);
    });
}

DIFF_TEST(TSWinProcLivePetPanel_Callout, 0x6456ec) // and 0x6454b0
{
    PetStands stands;
    const std::pair<const char *, PetTweak> variants[] = {
        {"all there", kNoTweak},
        {"no window loads", [](PetWorld &w) { w.calloutsLoad = false; }},
        {"no anchor", [](PetWorld &w) { w.Remove(kMoodAnchor); }},
        {"no trigger", [](PetWorld &w) { w.Remove(kMoodTrigger); }},
    };
    for (const auto &[what, tweak] : variants) {
        RunOpenPet(ctx, what, "new mood callout(", tweak, [&](PetCalls &call) {
            call.HideCallout();
            for (int i = 0; i < 2; ++i) {
                call.ShowCallout();
                Log("hide");
                call.HideCallout();
            }
            call.LogHeld();
        });
    }
    RunPet(ctx, "no window", "shown", kNoTweak, [&](PetCalls &call) {
        call.ShowCallout();
        Log("shown");
        call.LogHeld();
    });
}
