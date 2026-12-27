// Differential tests for what comes to cTSUISimEditor's window (src/ui/cTSUISimEditorMessages.size.cpp, lane 261226zb): the
// controls' commands, the mouse and the keyboard, the framework's messages and the ticks. The world:
// tests/ui_sim_editor_ui_fixture.h. What the base classes do with a message and how the window is made are stood in for.
//
// Narrowings:
//  - 0x5df041 runs with a scene, 0x5df985 with a message, 0x5e2fd7 with a timer: 0x5df059, 0x5df9bf and 0x5e3459 read them
//    unchecked. The game has them as long as it has windows.
//  - 0x5df3b0 shows the pets' panels only for a panel of theirs, and 0x5df5dc names a family only while there is one.
//  - The two sentences about the debug mode (0x5df16f and on) are ours; which of the two it is, is compared by the state.
#include "ui_sim_editor_ui_fixture.h"

#include "gz/cGZSndSys.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSSGSystem.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cTSUICASComponentPetCoatColors.h"
#include "ui/cTSWinProcCASSimChooserHead.h"

#include <type_traits>

namespace simedit {
namespace {

constexpr uint32_t kSim = 0x31, kOther = 0x42;
constexpr uint32_t kRotationWindow = 0x4d097b6d, kFirstTab = 0x8c6b0000;

struct MessageScene : UIScene {
    Thing scene{"scene"}, cameras{"cameras"}, sounds{"sounds"}, field{"field"}, darkScreen{"darkScreen"};
    WinThing darkWindow{"darkWindow"}, rotation{"rotation"};
    cGZWin::ChildList children{};
    std::set<uint32_t> disabled;
    std::string typed = "  Bella ";
    bool hasCameras = true, turnsCamera = false, cheats = true, captured = true, baseAnswer = false;
    WinThing *focus = nullptr;

    MessageScene(difftest::Context &context, int whichSide, bool directRoute);

    SimEditorData &Edit(uint32_t species = kEditorHuman)
    {
        SimEditorData &sim = AddSim(kSim, kEditorAdult, 1, 1u << (species ? species - 1 : 0));
        e->SpeciesIs(species);
        e->SetChangesTo(0);
        Access::SelectedSim(*e) = kSim;
        Access::ShowsFamily(*e) = false;
        ClearLog();
        return sim;
    }
    void SetSaving(uint32_t state)
    {
        auto &saving = Access::SaveState(*e);
        saving = static_cast<std::remove_reference_t<decltype(saving)>>(state);
    }
    bool Tell(WindowMessage message)
    {
        const bool answer = Face<bool>(static_cast<cTSUISimEditor *>(e), 0x5df041,
                                       [](Full &editor, WindowMessage *m) { return editor.Full::DoMessage(AsTargetMessage(m)); }, &message);
        Log("answers " + N(answer));
        return answer;
    }
    bool Command(uint32_t command, uint32_t sender, uint32_t value = 0)
    {
        WindowMessage message{WindowMessage::kCommand, int32_t(command), int32_t(sender), value};
        return Tell(message);
    }
};
MessageScene &Now() { return static_cast<MessageScene &>(*gFull); }

MessageScene::MessageScene(difftest::Context &context, int whichSide, bool directRoute) : UIScene(context, whichSide, directRoute)
{
    for (Thing *thing : std::initializer_list<Thing *>{&scene, &cameras, &sounds, &field, &darkScreen, &darkWindow, &rotation}) Know(*thing);
    cells.Set(0x10cc458, scene.get()); // GetCachedStateService
    cells.Set(uiworld::kCellSoundSys, sounds.get());
    // The sounds, which the image's initializers have not set here.
    for (const uint32_t sound : {0x10de560u, 0x10de564u, 0x10de5a4u}) cells.Set(sound, reinterpret_cast<void *>(uintptr_t(sound + 1)));
    scene.Answer(&nTSSG::cITSSGSystem::GetViewService, [this] { return hasCameras ? U(cameras.get()) : 0u; });
    cameras.On(&cITSCameraControllerManager::TranslateInput, [this](const uint32_t *a) {
        Log("cameras.TranslateInput(" + Hex(*reinterpret_cast<const uint32_t *>(uintptr_t(a[0]))) + ")");
        return Al(turnsCamera);
    });
    sounds.Says(&cIGZSndSys::PostEvent, "PostEvent", "xxxxx", Al(true));
    globals.Answer(&cITSGlobals::TestingCheatsEnabled, [this] { return Al(cheats); });
    notifications.On(&cITSUINotificationService::CreateTextNotification, [](const uint32_t *a) {
        const bool empty = reinterpret_cast<const cIGZString *>(uintptr_t(a[1]))->Strlen() == 0;
        Log("notifications.CreateTextNotification(" + Hex(a[0]) + ", empty " + N(empty) + "," + Tag(a[2]) + "," + Hex(a[3]) + ")");
        return Ax(1);
    });
    field.On(&cITSWinProcRequiredText::GetText, [this](const uint32_t *a) {
        Log("field.GetText");
        SetText(a[0], typed);
        return 1u;
    });
    winMgr.Answer(&ifaces::cIGZWinMgr::GetFocus, [this] { return focus ? U(focus->get()) : 0u; });
    winMgr.Answer(&ifaces::cIGZWinMgr::GetMainWindow, [this] { return U(gameWindow.get()); });
    winMgr.Says(&ifaces::cIGZWinMgr::SetCursorPos, "SetCursorPos", "xx");
    winMgr.On(&ifaces::cIGZWinMgr::ScaleUp, [](const uint32_t *a) {
        for (int i = 0; i < 2; ++i) *reinterpret_cast<int32_t *>(uintptr_t(a[i])) *= 3 + i;
        return 1u;
    });
    thumbnails.Says(&cITSUIThumbnailService::RemoveFamilyThumbnail, "RemoveFamilyThumbnail", "x", Al(true));
    thumbnails.On(&cITSUIThumbnailService::GetFamilyThumbnail, [this](const uint32_t *a) {
        Log("thumbnails.GetFamilyThumbnail(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        stored.HandOut(a[2]); // any counted object
        return Al(true);
    });
    flash.Says(&cITSVisualEffect::Slot3, "StartEffect", "x");
    flash.Answer(&cITSVisualEffect::Slot5, [this] { return Al(active); });
    darkScreen.Answer(&cIGZWinFlatRect::GetWindow, [this] { return U(darkWindow.get()); });
    darkScreen.Says(&cIGZWinFlatRect::SetBackgroundColor, "SetBackgroundColor", "bbb");
    classes[cIGZWinFlatRect::kClassID] = &darkScreen;
    rotation.id = kRotationWindow;
    gameWindow.width = 1024;
    gameWindow.height = 768;
}

bool __fastcall StandHasCapture(cGZWin *, void *) { return Now().captured; }
bool __fastcall StandSetCapture(cGZWin *, void *) { return Log("SetCapture()"), true; }
bool __fastcall StandReleaseCapture(cGZWin *, void *) { return Log("ReleaseCapture()"), true; }
cGZWin::ChildList *__fastcall StandLockChildren(cGZWin *, void *)
{
    Log("LockChildren()");
    return &Now().children;
}
void __fastcall StandUnlockChildren(cGZWin *, void *, cGZWin::ChildList *list) { Log("UnlockChildren(" + N(list == &Now().children) + ")"); }
bool __fastcall StandHandlerMessage(cTSUIWinHandler *, void *, cGZMessage *message)
{
    Log("cTSUIWinHandler::DoMessage(" + Hex(AsWindowMessage(message)->id) + ")");
    return Now().baseAnswer;
}
bool __fastcall StandSetUp(Full *, void *) { return Log("SetUp()"), true; }
bool __cdecl StandChildEnabled(ifaces::cIGZWin *window, uint32_t id)
{
    if (window != AsWindow(*gFull->e)) Log("IsChildEnabled(" + Tag(window) + ")");
    return Now().disabled.count(id) == 0;
}

struct MessageStands : UIStands {
    shape::StandIn hasCapture{0x930f07, &cGZWin::HasCapture, &StandHasCapture}, setCapture{0x930f6d, &cGZWin::SetCapture, &StandSetCapture},
        releaseCapture{0x930f61, &cGZWin::ReleaseCapture, &StandReleaseCapture};
    shape::StandIn lock{0x933c35, &cGZWin::LockChildren, &StandLockChildren}, unlock{0x933fea, &cGZWin::UnlockChildren, &StandUnlockChildren};
    shape::StandIn childEnabled{0x935174, &nhood_preview::IsChildEnabled, &StandChildEnabled};
    shape::CodePatch handlerImage{0x755b04u, Code(&StandHandlerMessage)},
        handlerOurs{shape::OurVirtualBody<cTSUIWinHandler>(static_cast<bool (cTSUIWinHandler::*)(cGZMessage *)>(&cTSUIWinHandler::DoMessage)),
                    Code(&StandHandlerMessage)};
    shape::CodePatch setUpImage{0x5e8a39u, Code(&StandSetUp)}, setUpOurs{const_cast<void *>(Access::SetUp()), Code(&StandSetUp)};
};

void EachMessage(difftest::Context &ctx, const std::string &what, const std::function<void(MessageScene &)> &body)
{
    const auto whole = [&body](MessageScene &s) {
        s.Counted([&] {
            body(s);
            s.Dump("end");
            Log("mouse " + N(Access::MouseX(*s.e)) + "," + N(Access::MouseY(*s.e)) + " drags " + N(Access::DragsSim(*s.e)) + " from " +
                N(Access::DragStartX(*s.e)) + "," + N(Access::DragStartY(*s.e)) + " saving " + Hex(Access::SaveState(*s.e)) + " leaves " +
                Hex(Access::LeaveTime(*s.e)));
        });
    };
    Both<MessageScene>(ctx, what, whole, true);
}
// Where the constructor of the original leaves the drag's start unset (0x5ddd05).
void SetMouse(MessageScene &s)
{
    Access::MouseX(*s.e) = 10;
    Access::MouseY(*s.e) = 20;
    Access::DragStartX(*s.e) = 30;
    Access::DragStartY(*s.e) = 40;
}

} // namespace

// ---- the window's messages ----

DIFF_TEST(SimEditorMessages_Commands, 0x5df041)
{
    MessageStands stands;
    using Head = cTSWinProcCASSimChooserHead;
    constexpr uint32_t kPetHeadPanel = 0xfeedca03, kPetFeaturePanel = 0xfeedca05;
    const std::pair<uint32_t, uint32_t> commands[] = {
        {0x287259f6, 0x105},
        {nTSUICAS::cTSUICASComponent::kPanelClosed, kPetHeadPanel},
        {nTSUICAS::cTSUICASComponent::kPanelClosed, kPetFeaturePanel},
        {nTSUICAS::cTSUICASComponentPetCoatColors::kCloseRequested, kPetFeaturePanel},
        {nTSUICAS::cTSUICASComponentPetCoatColors::kCloseRequested, kPetHeadPanel},
        {Head::kCommandEditSim, 0},
        {Head::kCommandEditSim, kOther},
        {Head::kCommandDeleteSim, 0},
        {Head::kCommandDeleteSim, kOther},
        {Head::kCommandNewSim, 0},
        {Head::kCommandMakeBaby, 0},
        {Head::kCommandNewDog, 0},
        {Head::kCommandNewCat, 0},
        {cTSWinProcFamilyTree::kTiesAccepted, 5},
        {cITSWinProcRequiredText::kCommandFocusLost, 0x8c6b1eb9},
        {cITSWinProcRequiredText::kCommandTextChanged, 0x8c6b1eb9}, // without a field
    };
    for (const auto &[command, sender] : commands)
        for (const bool family : {false, true})
            for (const bool answer : {false, true})
                EachMessage(ctx, "command " + Hex(command) + " of " + Hex(sender) + " family " + N(family) + " base " + N(answer),
                            [&](MessageScene &s) {
                                s.Edit();
                                s.AddSim(kOther);
                                s.AddStep(kSim, 1, 5);
                                Access::ShowsFamily(*s.e) = family;
                                s.baseAnswer = answer;
                                s.Command(command, sender);
                            });

    // The texts.
    for (const uint32_t field : {0x4cd0fdd9u, 0x8c6b1eb9u, 0x4e9701edu, 0x6c6ae0bdu, 0x1234u})
        for (int kind = 0; kind < 5; ++kind)
            EachMessage(ctx, "text of " + Hex(field) + " kind " + N(kind), [&](MessageScene &s) {
                s.Edit();
                SimEditorData &other = s.AddSim(kOther);
                if (kind == 1) s.typed = "   ";
                if (kind == 2) s.validName = false;
                if (kind == 3) Access::Mode(*s.e) = 1, Access::Chooser(*s.e) = nullptr;
                if (kind == 4) other.mNeighbor = nullptr, s.Of(kSim).neighbor.hasPersonData = field != 0x6c6ae0bd;
                s.Command(cITSWinProcRequiredText::kCommandTextChanged, field, U(s.field.get()));
            });

    // The buttons that act for as long as they are held.
    for (const uint32_t button : {0x2cafb772u, 0x4cafb7aau, 0x2d486ac2u, 0x2d486acdu, 0x1234u})
        for (const uint32_t down : {0u, 1u, 0x100u})
            for (const bool server : {false, true})
                EachMessage(ctx, "button " + Hex(button) + " down " + Hex(down) + " server " + N(server), [&](MessageScene &s) {
                    s.Edit();
                    if (!server) s.cells.Set(0x10f519c, nullptr);
                    s.Command(0x287259f8, button, down);
                });
}

DIFF_TEST(SimEditorMessages_Input, 0x5df041)
{
    MessageStands stands;
    // The camera takes what is neither a command nor a key.
    for (const uint32_t id : {uint32_t(WindowMessage::kMouseDown), uint32_t(WindowMessage::kMouseWheel), 0x16u, 0x1bu})
        for (int kind = 0; kind < 4; ++kind)
            EachMessage(ctx, "input " + Hex(id) + " kind " + N(kind), [&](MessageScene &s) {
                s.Edit();
                s.turnsCamera = kind == 1;
                s.hasCameras = kind != 2;
                Access::ShowsFamily(*s.e) = kind == 3;
                s.Tell({id, 1, 2, 3});
            });

    const auto key = [&](const std::string &what, uint32_t id, int32_t code, int32_t modifiers,
                         const std::function<void(MessageScene &)> &prepare) {
        EachMessage(ctx, what + " key " + Hex(uint32_t(code)) + " with " + Hex(uint32_t(modifiers)) + " as " + Hex(id), [&](MessageScene &s) {
            s.Edit();
            prepare(s);
            WindowMessage pressed{id, code, modifiers, 0};
            s.Tell({0x1a, 0, 0, U(&pressed)});
            s.Tell({0x1a, 0, 0, U(&pressed)});
            Log("hidden content " + N(s.e->ShowsHiddenContent()));
        });
    };
    const auto nothing = [](MessageScene &) {};
    EachMessage(ctx, "no key", [](MessageScene &s) {
        s.Edit();
        s.Tell({0x1a, 0, 0, 0});
    });
    for (const int32_t code : {0x4d, 0x4e, 0x4f, 9})
        for (const int32_t modifiers : {0, 1, 2, 3, 4, 5, 8, 9})
            for (const uint32_t id : {uint32_t(WindowMessage::kKeyDown), uint32_t(WindowMessage::kKeyUp)}) key("a", id, code, modifiers, nothing);
    key("on and off", WindowMessage::kKeyDown, 0x4d, 1, [](MessageScene &s) {
        WindowMessage pressed{WindowMessage::kKeyDown, 0x4e, 1, 0};
        s.Tell({0x1a, 0, 0, U(&pressed)});
    });
    key("no cheats", WindowMessage::kKeyDown, 0x4e, 1, [](MessageScene &s) { s.cheats = false; });
    key("no notifications", WindowMessage::kKeyDown, 0x4e, 1, [](MessageScene &s) { s.hasNotifications = false; });

    // The Tab key: from each of the text fields.
    constexpr uint32_t kFields[] = {0x8c6b1eb9, 0x4e9701ed, 0x4cd0fdd9};
    for (int place = -1; place < 3; ++place)
        for (const bool editable : {true, false})
            key("from " + N(place) + " editable " + N(editable), WindowMessage::kKeyDown, 9, 0, [&](MessageScene &s) {
                difftest::NotCounted notCounted;
                for (const uint32_t id : kFields) {
                    WinThing *const child = s.Child(s.editorWindow, id);
                    child->Answer(&ifaces::cIGZWin::IsFlagSet, [] { return Al(true); });
                    child->Says(&ifaces::cIGZWin::VisitChildren, "VisitChildren", "xxx", Al(true));
                    child->On(&ifaces::cIGZWin::VisitChildren, [](const uint32_t *) { return Al(true); });
                    s.visited.push_back(child);
                    // The field and its window are one object, and 0x5dff9c gives the one back through the other.
                    child->On(&ifaces::cIGZWin::QueryInterface, [child](const uint32_t *a) {
                        Thing *const face = gFull->Face(*child, a[0]);
                        if (!face) return Al(false);
                        face->Answer(&cIGZWinTextEdit::Release, [child] { return --child->net, 1u; });
                        ++child->net;
                        Out(a[1], face->get());
                        return Al(true);
                    });
                }
                if (place >= 0) s.focus = s.visited[size_t(place)];
                if (!editable) s.Lack(cIGZWinTextEdit::kIID);
            });
}

// ---- the mouse ----

DIFF_TEST(SimEditorMessages_Features, 0x754b32) // and 0x754828, which has it do one of them
{
    MessageStands stands;
    const auto log = [](MessageScene &s) {
        for (const uint32_t feature : {1u, 2u, 4u, 0x80000000u}) Log(Hex(feature) + " " + N(s.e->HasFeature(feature, true)));
    };
    for (const uint32_t before : {0u, 1u, 2u, 0x80000005u})
        for (const bool on : {false, true}) {
            for (const uint32_t features : {0u, 1u, 2u, 6u, ~0u})
                EachMessage(ctx, "features " + Hex(features) + " to " + N(on) + " over " + Hex(before), [&](MessageScene &s) {
                    s.e->TurnFeatures(~0u, false);
                    s.e->TurnFeatures(before, true);
                    s.Face<void>(static_cast<cTSUISimEditorBase *>(s.e), 0x754b32,
                                 [&s](Full &, uint32_t which, bool to) { s.e->TurnFeatures(which, to); }, features, on);
                    log(s);
                });
            EachMessage(ctx, "hidden content to " + N(on) + " over " + Hex(before), [&](MessageScene &s) {
                s.e->TurnFeatures(~0u, false);
                s.e->TurnFeatures(before, true);
                s.Face<void>(static_cast<cTSUISimEditorBase *>(s.e), 0x754828, [&s](Full &, bool shows) { s.e->ShowHidden(shows); }, on);
                log(s);
            });
        }
}

DIFF_TEST(SimEditorMessages_Filter, 0x5df985)
{
    MessageStands stands;
    for (const uint32_t id : {uint32_t(WindowMessage::kMouseEnter), uint32_t(WindowMessage::kMouseDown), uint32_t(WindowMessage::kMouseUp)})
        for (int kind = 0; kind < 5; ++kind)
            EachMessage(ctx, "message " + Hex(id) + " kind " + N(kind), [&](MessageScene &s) {
                s.Edit();
                SetMouse(s);
                if (kind == 1) Access::ShowsFamily(*s.e) = true;
                if (kind == 2) Access::RotatesSim(*s.e) = true;
                if (kind == 3) s.rotation.id = 0x4d097b6e;
                WindowMessage message{id, 3, 5, 0};
                Log("answers " + N(s.Face<bool>(static_cast<cIGZWinMessageFilter *>(s.e), 0x5df985,
                                                [](Full &e, ifaces::cIGZWin *w, WindowMessage *m) { return e.Full::FilterMessage(w, m); },
                                                kind == 4 ? nullptr : s.rotation.As<ifaces::cIGZWin>(), &message)));
            });
}

DIFF_TEST(SimEditorMessages_Mouse, 0x5e0127) // with 0x5e00c7 and 0x5e006a
{
    MessageStands stands;
    for (const bool captured : {false, true})
        for (const bool family : {false, true})
            for (const bool drags : {false, true})
                EachMessage(ctx, "captured " + N(captured) + " family " + N(family) + " drags " + N(drags), [&](MessageScene &s) {
                    SimEditorData &sim = s.Edit();
                    HoldModel(sim, s.model);
                    s.model.parent = s.holder.get();
                    SetMouse(s);
                    s.captured = captured;
                    Access::ShowsFamily(*s.e) = family;
                    Access::DragsSim(*s.e) = Access::RotatesSim(*s.e) = drags;
                    Access::DragSpeed(*s.e) = 0.25f;
                    auto *const window = static_cast<cTSUISimEditor *>(s.e);
                    for (const int32_t x : {14, 14, -3})
                        Log("moved " + N(s.Face<bool>(window, 0x5e00c7,
                                                      [](Full &e, int32_t a, int32_t b, uint32_t c) { return e.Full::OnMouseMove(a, b, c); }, x,
                                                      25, 0u)));
                    const auto rotates = [&] { Log("rotates " + N(Access::RotatesSim(*s.e))); };
                    const auto changed = [&](ifaces::cIGZWin *from) {
                        Log("capture " + N(s.Face<bool>(window, 0x5e006a,
                                                        [](Full &e, ifaces::cIGZWin *a, ifaces::cIGZWin *b) {
                                                            return e.Full::OnCaptureChanged(a, b);
                                                        },
                                                        from, s.gameWindow.As<ifaces::cIGZWin>())));
                        rotates();
                    };
                    changed(s.gameWindow.As<ifaces::cIGZWin>());
                    Access::RotatesSim(*s.e) = drags;
                    Log("up " + N(s.Face<bool>(window, 0x5e0127,
                                               [](Full &e, int32_t a, int32_t b, uint32_t c) { return e.Full::OnMouseUp(a, b, c); }, 50, 60, 0u)));
                    rotates();
                    Access::RotatesSim(*s.e) = true;
                    changed(AsWindow(*s.e));
                });
}

DIFF_TEST(SimEditorMessages_IsTransparent, 0x5eb0e7)
{
    MessageStands stands;
    // What each of the children finds at the place: 0 nothing, 1 a window, 2 the script's window, 3 the editor, 4 it is hidden.
    for (int first = -1; first < 5; ++first)
        for (int second = -1; second < 5; ++second)
            EachMessage(ctx, "children " + N(first) + "," + N(second), [&](MessageScene &s) {
                {
                    difftest::NotCounted notCounted;
                    uint32_t id = 0x10;
                    for (const int kind : {first, second}) {
                        if (kind < 0) continue;
                        WinThing *const child = s.Child(s.editorWindow, id++);
                        child->On(&ifaces::cIGZWin::IsFlagSet, [kind](const uint32_t *a) { return Al(a[0] == 1 && kind != 4); });
                        child->On(&ifaces::cIGZWin::FindVisibleWindowAt, [&s, child, kind](const uint32_t *a) {
                            Log(child->Text("FindVisibleWindowAt", "xx", a));
                            switch (kind) {
                            case 1: return U(s.gameWindow.get());
                            case 2: return U(s.mainWindow.get());
                            case 3: return U(AsWindow(*s.e));
                            default: return 0u;
                            }
                        });
                        s.children.windows.push_back(child->As<ifaces::cIGZWin>());
                    }
                }
                Log("transparent " + N(s.Face<bool>(static_cast<cTSUISimEditor *>(s.e), 0x5eb0e7,
                                                    [](Full &e, int32_t x, int32_t y) { return e.Full::IsBufferPixelTransparent(x, y); }, 5, 6)));
                difftest::NotCounted notCounted;
                s.children.windows.clear();
            });
}

DIFF_TEST(SimEditorMessages_Draw, 0x5e01e5)
{
    MessageStands stands;
    for (int kind = 0; kind < 9; ++kind)
        EachMessage(ctx, "kind " + N(kind), [&](MessageScene &s) {
            if (kind == 1) s.e->width = 600;
            if (kind == 2) s.e->height = 400;
            if (kind == 3) s.e->screenArea[0] = 2;
            if (kind == 4) s.e->screenArea[3] = 590;
            if (kind == 5) Access::MainWindow(*s.e) = nullptr;
            if (kind == 6) Access::Family(*s.e) = nullptr;
            if (kind == 7) s.hasGame = false;
            if (kind == 8) s.SetSaving(2);
            if (kind > 4) s.e->width = 600, s.e->screenArea[0] = 1;
            Log("draws " + N(s.Face<bool>(static_cast<cTSUISimEditor *>(s.e), 0x5e01e5, [](Full &e) { return e.Full::Draw(); })));
        });
}

// ---- the framework's messages ----

DIFF_TEST(SimEditorMessages_Framework, 0x5df725)
{
    MessageStands stands;
    for (const uint32_t type : {0x4d12e5f6u, 0xad12e657u, 0xcd3c5a8fu, 0xcd3c5a97u, 0x0dab45a0u, 0x1234u})
        for (const uint32_t data : {1u, 0xffffffffu, 0u})
            for (int kind = 0; kind < 8; ++kind)
                EachMessage(ctx, "message " + Hex(type) + " data " + Hex(data) + " kind " + N(kind), [&](MessageScene &s) {
                    s.Edit();
                    s.AddStep(kSim, 1, 5);
                    if (kind == 1) Access::ShowsFamily(*s.e) = true;
                    if (kind == 2) Access::DragsSim(*s.e) = true;
                    if (kind == 3) Access::RotatesSim(*s.e) = true;
                    if (kind == 4) Access::Sims(*s.e).clear();
                    if (kind == 5) s.e->enabled = false;
                    if (kind == 6) Access::MainWindow(*s.e) = nullptr;
                    if (kind == 7) s.Lack(kRotationWindow);
                    Access::CameraFlash(*s.e) = s.flash.As<cITSVisualEffect>();
                    Access::PanelTabWindow(*s.e) = s.mainWindow.As<ifaces::cIGZWin>();
                    ClearLog();
                    cRZAutoRefCount<cIGZMessage2Standard> message(new cRZMessage2Standard);
                    message->SetType(type);
                    message->SetData1(data);
                    Log("answers " + N(s.Face<bool>(static_cast<cIGZMessageTarget2 *>(s.e), 0x5df725,
                                                    [](Full &e, void *m) { return e.Full::DoMessage(m); }, static_cast<void *>(message.Get()))));
                    Log("holds " + Tag(Access::MainWindow(*s.e).Get()) + "," + Tag(Access::PanelTabWindow(*s.e).Get()) + "," +
                        Tag(Access::CameraFlash(*s.e).Get()) + "," + Tag(Access::Chooser(*s.e).Get()));
                });
    EachMessage(ctx, "no message", [](MessageScene &s) {
        {
            difftest::NotCounted notCounted;
            s.darkScreen.Answer(&cIGZWinFlatRect::QueryInterface, [] { return Al(false); });
        }
        Log("answers " + N(s.Face<bool>(static_cast<cIGZMessageTarget2 *>(s.e), 0x5df725,
                                        [](Full &e, void *m) { return e.Full::DoMessage(m); }, static_cast<void *>(s.darkScreen.get()))));
    });
}

// ---- the ticks ----

DIFF_TEST(SimEditorMessages_Tick, 0x5e2fd7)
{
    MessageStands stands;
    const auto tick = [](MessageScene &s) {
        Log("ticks " + N(s.Face<bool>(static_cast<cITSUIService *>(s.e), 0x5e2fd7,
                                      [](Full &e, uint32_t counter) { return e.Full::TickEditor(counter); }, 0x777u)));
    };
    EachMessage(ctx, "no family", [&](MessageScene &s) {
        Access::Family(*s.e) = nullptr;
        tick(s);
    });
    constexpr uint32_t kButtons[] = {0x8d24d87a, 0x8d24d88d, 0x91df373e, 0x91df3747};
    // The undo buttons follow what can be undone.
    for (int undo = 0; undo < 3; ++undo)
        for (const bool redo : {false, true})
            for (const bool family : {false, true})
                for (const bool enabled : {false, true})
                    EachMessage(ctx, "undo " + N(undo) + " redo " + N(redo) + " family " + N(family) + " enabled " + N(enabled),
                                [&](MessageScene &s) {
                                    s.Edit();
                                    for (int i = 0; i < undo; ++i) s.AddStep(kSim, i, 5);
                                    if (redo) Access::Histories(*s.e)[kSim].mRedo.resize(1);
                                    Access::ShowsFamily(*s.e) = family;
                                    if (!enabled) {
                                        difftest::NotCounted notCounted;
                                        s.disabled.insert(std::begin(kButtons), std::end(kButtons));
                                    }
                                    tick(s);
                                });
    // The changes are shown.
    for (const int32_t changes : {-1, 1, 2, 4, 8, 0x10, 0x20, 0x80, 0x100, 0x200, 0x400, 0x88, 0x30})
        EachMessage(ctx, "changes " + Hex(uint32_t(changes)), [&](MessageScene &s) {
            s.Edit();
            s.e->SetChangesTo(changes);
            tick(s);
        });
    // The panels that are open tick, too.
    for (const uint32_t species : {uint32_t(kEditorHuman), uint32_t(kEditorCat)})
        for (const uint32_t missing : {0u, uint32_t(nTSUICAS::cITSUICASComponent::kIid), 0xcb980e87u, 0xcb980e86u, 0xcb980e92u, 0xfeedca03u})
            for (const bool active : {false, true})
                EachMessage(ctx, "species " + Hex(species) + " missing " + Hex(missing) + " active " + N(active), [&](MessageScene &s) {
                    s.Edit(species);
                    Access::Panels(*s.e)[kFirstTab] = s.Child(s.mainWindow, 0xcb980e81)->As<ifaces::cIGZWin>();
                    Access::PanelTabs(*s.e).mSelected = kFirstTab;
                    s.active = active;
                    if (active) s.e->SetChangesTo(kChangedClothes); // which are shown before the panels tick
                    if (missing) s.Lack(missing);
                    tick(s);
                });
}

DIFF_TEST(SimEditorMessages_Saving, 0x5e2fd7)
{
    MessageStands stands;
    enum Kind { kPlain, kFlashRuns, kNoFlash, kNoWindow, kNoServices, kNoThumbnails, kDelay, kNoScreen, kLater, kKinds };
    for (uint32_t state = 0; state < 7; ++state)
        for (int kind = 0; kind < kKinds; ++kind)
            EachMessage(ctx, "state " + Hex(state) + " kind " + N(kind), [&](MessageScene &s) {
                s.Edit();
                if (kind != kNoFlash) Access::CameraFlash(*s.e) = s.flash.As<cITSVisualEffect>();
                if (kind == kNoWindow) Access::MainWindow(*s.e) = nullptr, Access::ShowsFamily(*s.e) = true;
                s.active = kind == kFlashRuns;
                s.hasServices = kind != kNoServices;
                s.hasThumbnails = kind != kNoThumbnails;
                if (kind == kDelay) s.e->SetProperty("kNumMillisecondsAfterSnapshotSaveDelay", "250");
                if (kind == kNoScreen) s.classes[cIGZWinFlatRect::kClassID] = nullptr;
                Access::LeaveTime(*s.e) = kind == kLater ? 0x12346 : 0x12345; // the timer says 0x12345
                // An event waits, too: it is run first.
                if (kind == kPlain) {
                    s.e->mProperties.SetProperty("CASTreeId_Main", "69632");
                    s.e->mProperties.SetProperty("CASRunObjGUID", "0x1234");
                    Access::Events(*s.e).push_back({Full::kSimDeleted, 0x77, 0});
                }
                s.SetSaving(state);
                Log("ticks " + N(s.Face<bool>(static_cast<cITSUIService *>(s.e), 0x5e2fd7,
                                              [](Full &e, uint32_t counter) { return e.Full::TickEditor(counter); }, 0x777u)));
            });
}

} // namespace simedit
