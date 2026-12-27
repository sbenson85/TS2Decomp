// Differential tests for cTSUISimEditor as the class it is (src/ui/cTSUISimEditor.h, lane 261226zb): the slots its
// functions have, and the object the factory 0x5e0021 makes, from the constructor to the destructor. Both sides run their own
// object with its own tables. The world: tests/ui_sim_editor_ui_fixture.h.
//
// Narrowings:
//  - What the original's constructor leaves unset (the DEVIATION(init) members of cTSUISimEditor.h) is not compared: 0x5dde59
//    and 0x5dde62, say, set the words beside the active category and pass over it.
//  - The destructor finds the window manager: 0x5e8773 asks it unchecked.
#include "ui_sim_editor_ui_fixture.h"

namespace simedit {
namespace {

constexpr uint32_t kEditor = 0x168; // cTSUISimEditorBase in the object

// ---- the slots ----

struct Slot {
    int slot;     // in the original's table
    uint32_t rva; // what it holds there, past an adjustor thunk
    int ours;     // the slot of our function
};
struct Table {
    const char *face;
    uint32_t rva, base; // the original's tables of the class and of its base, 0 for an interface
    int slots;
    std::vector<Slot> own; // the functions of the class; the others are the base's
};

std::vector<Table> Tables()
{
    using T = cTSUISimEditor;
    using Service = cTSUISimEditorService;
    const int query = SlotNumber(&cIGZUnknown::QueryInterface);
    return {
        {"window",
         0xddb6e8,
         0xdf77d0,
         172,
         {{0, 0x5e4e87, query},
          {3, 0x5df041, SlotNumber(static_cast<bool (T::*)(cGZMessage *)>(&T::DoMessage))},
          {4, 0x5e228c, SlotNumber(&T::Activate)},
          {5, 0x5e8746, SlotNumber(&T::Teardown)},
          {101, 0x5e01e5, SlotNumber(&T::Draw)},
          {157, 0x5e0127, SlotNumber(&T::OnMouseUp)},
          {159, 0x5e00c7, SlotNumber(&T::OnMouseMove)},
          {161, 0x5e006a, SlotNumber(&T::OnCaptureChanged)},
          {170, 0x5de6e2, 170}, // the deleting destructor: SimEditorClass_Made
          {171, 0x5eb0e7, SlotNumber(&T::IsBufferPixelTransparent)}}},
        {"handler", 0xddb9a0, 0xdf7a88, 5, {{0, 0x5e4e87, query}}},
        {"editor",
         0xddb9b8,
         0xdf7634,
         95,
         {{0, 0x5e4e87, query},
          {3, 0x5e9299, SlotNumber(&T::Refresh)},
          {4, 0x5e4102, SlotNumber(&T::DressModel)},
          {5, 0x5e35f9, SlotNumber(&T::MergeOutfit)},
          {6, 0x300a0, SlotNumber(&T::SetValidParts)},
          {7, 0x5e704c, SlotNumber(&T::SetChildDNA)},
          {8, 0x5dfbe0, SlotNumber(&T::OnCoveringPanelClosed)},
          {11, 0x5e6514, SlotNumber(&T::ClearChanged)},
          {12, 0x5e210c, SlotNumber(&T::WearsPart)},
          {13, 0x5e5660, SlotNumber(&T::OnContentDeleted)},
          {14, 0x5e68a9, SlotNumber(&T::QueueEvent)},
          {15, 0x5e3599, SlotNumber(&T::RecordUndoStep)},
          {16, 0x5e91b6, SlotNumber(&T::Undo)},
          {17, 0x5e5499, SlotNumber(&T::Redo)},
          {18, 0x5e92d7, SlotNumber(&T::NotifyComponentChange)},
          {20, 0x300a0, SlotNumber(&T::SetOutfit)},
          {21, 0x300a0, SlotNumber(&T::HoldOutfit)},
          {30, 0x5dec39, SlotNumber(&T::ForgetUndoSteps)},
          {32, 0x5e7613, SlotNumber(&T::SetHairTone)},
          {33, 0x5e067d, SlotNumber(&T::GetHairTone)},
          {34, 0x5e05ce, SlotNumber(&T::GetShownHairTone)},
          {35, 0x5e7aec, SlotNumber(&T::SetSkinTone)},
          {66, 0x5e6974, SlotNumber(&T::WearPart)},
          {67, 0x5e85af, SlotNumber(&T::SetActiveCategory)},
          {77, 0x300a0, SlotNumber(&T::SetWindow)},
          {78, 0x5e0782, SlotNumber(&cITSUISimEditor::GetWindow)},
          {79, 0x5e0583, SlotNumber(&T::GetShownSim)},
          {80, 0x5e0583, SlotNumber(&T::GetEditedSim)},
          {81, 0x5e7512, SlotNumber(&T::ApplyHair)},
          {82, 0x5e77dc, SlotNumber(&T::ApplyOverlay)},
          {83, 0x5e228c, SlotNumber(&cITSUISimEditor::Init)},
          {84, 0x5e8746, SlotNumber(&cITSUISimEditor::Shutdown)},
          {85, 0x5decd4, SlotNumber(&T::CreateSim)},
          {87, 0x5dee9c, SlotNumber(&T::RemoveSim)},
          {88, 0x140fe0, SlotNumber(&T::RemoveEditedSim)},
          {89, 0x5e04b2, SlotNumber(&T::GetAgeCount)},
          {90, 0x5e0489, SlotNumber(&T::GetAgeAt)},
          {93, 0x5e652a, SlotNumber(&T::SaveEditedSim)}}},
        {"service",
         0xddbb38,
         0,
         6,
         {{0, 0x5e4e87, query},
          {3, 0x5e228c, SlotNumber(&cITSUIService::Init)},
          {4, 0x5e8746, SlotNumber(&cITSUIService::Shutdown)},
          {5, 0x5e2fd7, SlotNumber(&Service::OnTick)}}},
        {"filter", 0xddbb54, 0, 4, {{0, 0x5e4e87, query}, {3, 0x5df985, SlotNumber(&T::FilterMessage)}}},
        {"target",
         0xddbb68,
         0,
         4,
         {{0, 0x5e4e87, query}, {3, 0x5df725, SlotNumber(static_cast<bool (T::*)(void *)>(&T::DoMessage))}}},
    };
}

// Where the other faces' functions first go back to the object.
struct Thunk {
    uint32_t table;
    int slot;
    uint32_t rva, target;
};
constexpr Thunk kThunks[] = {
    {0xddb9a0, 0, 0x5e4eeb, 0x5e4e87},                                      // the handler's QueryInterface
    {0xddb9b8, 0, 0x5e4ebf, 0x5e4e87},                                      // the editor's
    {0xddb9b8, 83, 0x5e23de, 0x5e228c}, {0xddb9b8, 84, 0x5e8a23, 0x5e8746}, // its Init and Shutdown
    {0xddbb38, 0, 0x5e4eca, 0x5e4e87},  {0xddbb38, 1, 0x5de7ac, 0x5c51b2},  // the service's five
    {0xddbb38, 2, 0x5e563f, 0x5c6a8c},  {0xddbb38, 3, 0x5e23e9, 0x5e228c},
    {0xddbb38, 4, 0x5e8a2e, 0x5e8746},                                      //
    {0xddbb54, 0, 0x5e4ed5, 0x5e4e87},  {0xddbb54, 1, 0x5de7b7, 0x5c51b2},  // the filter's
    {0xddbb54, 2, 0x5e564a, 0x5c6a8c},                                      //
    {0xddbb68, 0, 0x5e4ee0, 0x5e4e87},  {0xddbb68, 1, 0x5de7c2, 0x5c51b2},  // the target's
    {0xddbb68, 2, 0x5e5655, 0x5c6a8c},
};

// The function a word of the original's tables leads to, past `sub ecx, n; jmp`.
uint32_t Target(const void *word)
{
    const auto *code = static_cast<const uint8_t *>(word);
    if (code[0] == 0x81 && code[1] == 0xe9 && code[6] == 0xe9) code += 11 + *reinterpret_cast<const int32_t *>(code + 7);
    return uint32_t(code - GameAddress<const uint8_t>(0));
}

} // namespace

DIFF_TEST(SimEditorClass_Slots, 0x5ddd05)
{
    for (const Table &table : Tables()) {
        void *const *const game = shape::GameVTable(table.rva);
        size_t found = 0;
        for (int slot = 0; slot < table.slots; ++slot) {
            ++ctx.cases;
            const auto own = std::find_if(table.own.begin(), table.own.end(), [slot](const Slot &s) { return s.slot == slot; });
            if (own == table.own.end()) {
                // AddRef, Release and the handler's GetWindow lead to the window's functions, from any face.
                if (table.base && slot > 3 && game[slot] != shape::GameVTable(table.base)[slot])
                    ctx.Fail("%s slot %d is the class's own: %x", table.face, slot, Target(game[slot]));
                continue;
            }
            ++found;
            if (Target(game[slot]) != own->rva) ctx.Fail("%s slot %d is %x", table.face, slot, Target(game[slot]));
            if (own->ours != slot) ctx.Fail("%s slot %d is ours at %d", table.face, slot, own->ours);
        }
        if (found != table.own.size()) ctx.Fail("%s: %zu slots found", table.face, found);
    }
    for (const Thunk &thunk : kThunks) {
        ++ctx.cases;
        const void *const word = shape::GameVTable(thunk.table)[thunk.slot];
        if (word != GameAddress<const void>(thunk.rva) || Target(word) != thunk.target)
            ctx.Fail("%x slot %d goes to %x", thunk.table, thunk.slot, Target(word));
    }
}

// ---- the object ----

namespace {

constexpr uint32_t kFaces[] = {0, 0xf8, kEditor, 0x198, 0x19c, 0x1a0};

struct MadeScene : UIScene {
    Editor *const tests = e; // the fixture's own

    MadeScene(difftest::Context &context, int whichSide, bool directRoute) : UIScene(context, whichSide, directRoute)
    {
        // What cGZWin asks for its windows; the window is not known by a name.
        using Manager = ifaces::cIGZWinMgr;
        winMgr.Says(&Manager::RegisterWindow, "RegisterWindow", "p", Al(true));
        winMgr.Says(&Manager::UnregisterWindow, "UnregisterWindow", "p", Al(true));
        winMgr.Says(&Manager::OnWindowRemoved, "OnWindowRemoved", "p");
        toolbar.Says(&cITSMainToolbar::SetUnidentifiedD8, "SetUnidentifiedD8", "p");
        winMgr.Answer(&Manager::GetKeyboard, [] { return 0u; });
        winMgr.Answer(&Manager::GetFocus, [] { return 0u; });
        winMgr.Answer(&Manager::GetCapture, [] { return 0u; });
        winMgr.Answer(&Manager::GetMouseOverWindow, [] { return 0u; });
        winMgr.Answer(&Manager::GetMainWindow, [] { return 0u; });
    }

    Full &Make()
    {
        using Create = cITSUISimEditor *(__cdecl *)();
        const Create create = side == 0 ? ctx.Original<Create>(0x5e0021) : &cTSUISimEditor::Create;
        // Editor only to look at it with Dump: the object is the class's own.
        e = static_cast<Editor *>(static_cast<Full *>(create()));
        Access::ActiveCategory(*e) = nTSCASCore::kCategoryCasual1; // unset in the original's
        return *e;
    }
    template <class R, class... Args> R Call(uint32_t face, int slot, Args... args)
    {
        void *const self = reinterpret_cast<uint8_t *>(e) + face;
        return reinterpret_cast<R(__thiscall *)(void *, Args...)>(shape::VTableAt(self, 0)[slot])(self, args...);
    }
    std::string Offset(const void *face) const { return Hex(uint32_t(static_cast<const uint8_t *>(face) - reinterpret_cast<uint8_t *>(e))); }
    void DumpAll(const char *when)
    {
        Dump(when);
        difftest::NotCounted notCounted;
        Full &editor = *e;
        std::string line = "drag speed " + FloatText(Access::DragSpeed(editor)) + " drags " + N(Access::DragsSim(editor)) + " mouse " +
                           N(Access::MouseX(editor)) + "," + N(Access::MouseY(editor)) + " leaves " + N(int32_t(Access::LeaveTime(editor))) +
                           " saving " + N(int32_t(Access::SaveState(editor))) + " windows " + Tag(Access::MainWindow(editor).Get()) + " " +
                           Tag(Access::Chooser(editor).Get()) + " " + Tag(Access::CameraFlash(editor).Get()) + " removed " +
                           N(int32_t(Access::RemovedNeighbors(editor).size())) + " messages";
        for (const uint32_t id : Access::MessageIds(editor)) line += " " + Hex(id);
        const auto &look = Access::SavedLook(editor);
        line += " look " + std::string(look.mFirstName.ToChar()) + "/" + look.mDescription.ToChar() + " " +
                N(int32_t(look.mCoatLayers.size() + look.mPsdNames.size() + look.mPbdNames.size() + look.mPaccNames.size()));
        Log(line);
        for (const auto &[name, tabs] : TabGroups(editor)) Log("tabs " + name + " " + Hex(tabs->GetSelected()));
    }
    void Finish()
    {
        e = tests;
        UIScene::Finish();
    }
};

void EachMade(difftest::Context &ctx, const std::string &what, const std::function<void(MadeScene &)> &body)
{
    Both<MadeScene>(ctx, what, [&body](MadeScene &s) { s.Counted([&] { body(s); }); }, true);
}

} // namespace

DIFF_TEST(SimEditorClass_Made, 0x5e0021) // with 0x5ddd05, 0x5e4e87, 0x5de6e2 and 0x5de206
{
    UIStands stands;
    EachMade(ctx, "made", [](MadeScene &s) {
        s.Make();
        s.DumpAll("new");
        Log("editor face " + s.Offset(static_cast<cITSUISimEditor *>(s.e)));
        s.Call<uint32_t>(0, 1); // the test's
        for (const uint32_t face : kFaces)
            for (const uint32_t riid : {1u, 0u, cITSUISimEditor::kIid, cITSUISimEditor::kIid + 1, cITSUIWinHandler::kIid,
                                        cITSUIService::kIid, cIGZWinMessageFilter::kIid, 0x22ba0121u, 0x452294aau}) {
                void *out = &s;
                const bool has = s.Call<bool>(face, 0, riid, &out);
                Log("face " + Hex(face) + " asked for " + Hex(riid) + ": " + N(has) + (out == &s ? " untouched" : !out ? " null" : " " + s.Offset(out)));
                if (has) s.Call<uint32_t>(0, 2);
                // Each has its own look at the count.
                for (const int slot : {1, 1, 2}) Log("count " + N(int32_t(s.Call<uint32_t>(face, slot))));
            }
        Log("no place for it: " + N(s.Call<bool>(kEditor, 0, cITSUISimEditor::kIid, static_cast<void **>(nullptr))));
        Log("deleted " + s.Offset(s.Call<void *>(0, 170, 1u)));
    });
    // The last reference, given back through any face.
    for (const uint32_t face : kFaces)
        EachMade(ctx, "released " + Hex(face), [face](MadeScene &s) {
            s.Make();
            for (const int slot : {1, 2}) Log("count " + N(int32_t(s.Call<uint32_t>(face, slot))));
        });
    for (const uint32_t flags : {0u, 1u, 2u, 0x100u, 0x101u})
        EachMade(ctx, "deleted " + Hex(flags), [flags](MadeScene &s) {
            Full &made = s.Make();
            void *const answer = s.Call<void *>(0, 170, flags);
            Log(answer == &made ? "answers the object" : "answers something else");
            if (!(flags & 1)) ::operator delete(static_cast<void *>(&made));
        });
}

DIFF_TEST(SimEditorClass_Destroyed, 0x5de206)
{
    UIStands stands;
    // What the destructor gives back: Teardown leaves the saved look, the events, the neighbours when there is no manager, the
    // message ids.
    for (const int kind : {0, 1, 2}) // the window is not active; is; was
        for (const bool hasNeighbors : {false, true})
            EachMade(ctx, "filled, kind " + N(kind) + " neighbors " + N(hasNeighbors), [&](MadeScene &s) {
                Full &made = s.Make();
                s.hasNeighbors = hasNeighbors;
                Access::MainWindow(made) = s.mainWindow.As<ifaces::cIGZWin>();
                Access::PanelTabWindow(made) = s.editorWindow.As<ifaces::cIGZWin>();
                Access::Chooser(made) = s.chooser.As<cITSWinProcSimChooser>();
                Access::CameraFlash(made) = s.flash.As<cITSVisualEffect>();
                Access::Family(made) = s.family.As<cITSFamily>();
                Access::FamilyName(made).FromChar("a family name of more than fifteen");
                Access::Panels(made)[0x8c6b0002] = s.gameWindow.As<ifaces::cIGZWin>();
                Access::RemovedNeighbors(made).emplace_back(s.neighbor.As<cITSNeighbor>());
                for (uint32_t i = 0; i < 3; ++i) Access::Events(made).push_back({i, 2, 3});
                auto &look = Access::SavedLook(made);
                look.mFirstName.FromChar("a first name of more than fifteen");
                look.mDescription.FromChar("a description of more than fifteen");
                look.mCoatLayers.resize(3);
                look.mPsdNames.emplace_back(cRZString("a name of more than fifteen"));
                look.mPbdNames.emplace_back(cRZString("another name of more than fifteen"));
                look.mPaccNames.emplace_back(cRZString("one more name of more than fifteen"));
                Log("changed");
                if (kind != 0) made.SetFlag(cGZWin::kFlagActivated, 1);
                if (kind == 2) {
                    Log("teardown " + N(s.Call<bool>(0, 5)));
                    s.DumpAll("torn");
                }
                s.Call<void *>(0, 170, 1u);
            });
}

} // namespace simedit
