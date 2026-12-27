// Differential tests for cTSTutorialManager and cTSEdithWinEventListener (src/ui/cTSTutorialManager.*, standalone shape).
// The manager: factory 0x7232a2, constructor 0x722bd3, destructor 0x722cfa (deleting 0x722e0c), the slots of its three faces
// (0x7237ba, 0x723329, 0x7241e6, 0x723541; 0x723807, 0x72354b, 0x724120, 0x723bac, 0x723b4b, 0x723d78, 0x723d8f, 0x722e2e,
// 0x723c33, 0x723af7, 0x723dce, 0x724055, 0x723305, 0x723db1; 0x72319f), the QueryInterface adjustor thunks of the second and
// third faces (0x7237f7, 0x7237ff) and the helpers 0x723345, 0x722fc7 and 0x722e6a.
// The listener: 0x722ba4, 0x722cf3, 0x722ded, 0x723782, 0x723110.
//
// A scenario is written once and played on an object of the game's factory and on one of ours, both through their own
// vtables, in a world built anew at the same addresses (ui_tutorial_manager_fixture.h); the fakes' logs, with what the
// scenario writes into them, have to be equal, and so has the memory that is left.
#include "ui_tutorial_manager_fixture.h"
#include "vt_pairs.h"

#include <initializer_list>
#include <random>

namespace {

using namespace tutorialfx;

const vtpair::Entry kVtPairs[] = {
    {"cTSEdithWinEventListener", cTSEdithWinEventListener::kOriginalVTable, &cTSEdithWinEventListener::OwnVTable},
    {"cTSTutorialManager", cTSTutorialManager::kOriginalVTable, &cTSTutorialManager::OwnVTable},
    {"cTSTutorialManager_8", cTSTutorialManager::kOriginalManagerVTable, &cTSTutorialManager::OwnManagerVTable},
    {"cTSTutorialManager_c", cTSTutorialManager::kOriginalMessageTargetVTable, &cTSTutorialManager::OwnMessageTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kRvaListenerCtor = 0x722ba4, kRvaListenerDtor = 0x722cf3, kRvaListenerDeletingDtor = 0x722ded;
using ListenerCtor = void *(__thiscall *)(void *, int32_t, int32_t, int32_t, int32_t);

uint64_t Lines(const char *start)
{
    uint64_t count = 0;
    for (const std::string &line : gLog) count += line.rfind(start, 0) == 0;
    return count;
}

void LogEpisodes(World &world, const Player &p)
{
    const uint32_t count = p.manager->GetEpisodeCount();
    for (uint32_t i = 0; i <= count; ++i) {
        const cITSTutorialEpisodeInfo *const episode = p.manager->GetEpisode(i);
        std::string name = episode ? "unknown" : "none";
        for (Episode *const e : {&world.first, &world.second, &world.third, &world.cas})
            if (e->get() == episode) name = e->f.obj.label + " " + Num(e->state);
        Log("episode " + Num(i) + ": " + name);
    }
}

void LoadTwice(World &world, const Player &p)
{
    world.SetPersist();
    for (int i = 0; i < 2; ++i) {
        Log("Load: " + Num(p.manager->Load()));
        LogEpisodes(world, p);
    }
}

void Highlight(const Player &p, const char *what, Window *window)
{
    Log(std::string(what) + ": " + Num(p.manager->SetHighlightWindow(window ? window->get() : nullptr)));
}

struct ArrowCounts {
    uint64_t moves = 0, restarts = 0, hidden = 0;
    void Add()
    {
        moves += Lines("arrow.MoveTo");
        restarts += Lines("Restart");
        hidden += Lines(("arrow.SetFlag(" + Hex(cGZWin::kFlagVisible) + ",0)").c_str());
    }
};

} // namespace

DIFF_TEST(TutorialManager_Interfaces, 0x7237ba)
{
    Compare(ctx, "interfaces", 0, [&](World &world, const Player &p) {
        cIGZUnknown *const faces[] = {p.service, p.manager, p.target};
        for (const uint32_t iid : {0u, 1u, cITSUIService::kIid, cITSTutorialManager::kIid, 0x452294aau, 0xdeadbeefu}) {
            for (cIGZUnknown *const face : faces) {
                void *out = nullptr;
                const bool known = face->QueryInterface(iid, &out);
                Log("QueryInterface " + Hex(iid) + ": " + Num(known) + (out ? " +" + Hex(U(out) - U(world.manager)) : " null"));
                if (known) Log("Release: " + Num(face->Release()));
                Log("no answer wanted: " + Num(face->QueryInterface(iid, nullptr)));
            }
        }
        for (cIGZUnknown *const face : faces) Log("AddRef: " + Num(face->AddRef()));
        for (cIGZUnknown *const face : faces) Log("Release: " + Num(face->Release()));
        Log("Init: " + Num(p.service->Init()));
        Log("OnTick: " + Num(p.service->OnTick(9)));
        LogEpisodes(world, p);
        Log(p.manager->GetReturnNeighborhood() ? "a neighbourhood" : "no neighbourhood");
        Log("Shutdown: " + Num(p.service->Shutdown()));
    });
}

DIFF_TEST(TutorialManager_Load, 0x723807)
{
    uint64_t broken = 0, loaded = 0;
    const auto files = [](World &world) {
        world.optionFiles = {"a.txt", "b.txt"};
        world.files["a.txt"].episodes = {&world.first, nullptr, &world.second};
        world.files["b.txt"].episodes = {&world.third};
    };
    Compare(ctx, "no option", 0, [&](World &world, const Player &p) {
        world.haveOption = false;
        LoadTwice(world, p);
        world.haveOption = true; // and then there is one
        files(world);
        LoadTwice(world, p);
    });
    Compare(ctx, "no files", 0, [&](World &world, const Player &p) { LoadTwice(world, p); });
    Compare(ctx, "no episodes", 0, [&](World &world, const Player &p) {
        world.optionFiles = {"empty.txt"};
        LoadTwice(world, p);
    });
    // The parser keeps its episodes, so after the second file the first one's come once more.
    for (const int16_t firstState : {int16_t(0), int16_t(2), int16_t(-3)}) {
        for (const int16_t secondState : {int16_t(1), int16_t(2)}) {
            Compare(ctx, "episodes", uint32_t(firstState * 10 + secondState), [&](World &world, const Player &p) {
                files(world);
                world.lotStates = {{"N001_One", firstState}, {"Tutorial_Two", secondState}, {"Tutorial_Three", int16_t(2)}};
                LoadTwice(world, p);
                loaded += world.loaded;
                Log("Shutdown: " + Num(p.service->Shutdown()));
                LogEpisodes(world, p);
            });
        }
    }
    Compare(ctx, "a broken file", 0, [&](World &world, const Player &p) {
        files(world);
        world.files["a.txt"].broken = true;
        LoadTwice(world, p);
        broken += world.broken;
    });
    Compare(ctx, "no persist system", 0, [&](World &world, const Player &p) {
        files(world);
        world.havePersist = false;
        LoadTwice(world, p);
    });
    for (uint32_t failure = 0; failure < 4; ++failure) {
        Compare(ctx, "a lot that cannot be read", failure, [&](World &world, const Player &p) {
            files(world);
            world.lotStates = {{"N001_One", int16_t(2)}, {"Tutorial_Two", int16_t(2)}, {"Tutorial_Three", int16_t(2)}};
            if (failure == 0) world.bindErrors["Tutorial_Two"] = -1;
            world.haveFileRef = failure != 1;
            world.haveSimulator = failure != 2;
            if (failure == 3) world.readError = 5;
            LoadTwice(world, p);
        });
    }
    fuzz::RequireOccurred(ctx, "an episode loaded", loaded, 40);
    fuzz::RequireOccurred(ctx, "a broken file", broken, 2);
}

DIFF_TEST(TutorialManager_LoadCreateASim, 0x722fc7)
{
    using Families = std::vector<std::pair<int16_t, const char *>>;
    const auto id = [](int32_t value) { return static_cast<int16_t>(value); };
    uint32_t number = 0;
    uint64_t complete = 0;
    for (const Families &families : {
             Families{},
             Families{{id(1), "Made"}},
             Families{{id(1), "Made"}, {id(2), "Too"}},
             Families{{id(1), "sims"}},
             Families{{id(1), "Sims"}, {id(2), "Made"}},
             Families{{id(0), "Zero"}, {id(5), "Made"}},
             Families{{id(0), "Zero"}},
             Families{{id(0x7cff), "The last"}},
             Families{{id(0x7d00), "Not the player's"}},
             Families{{id(0x7fff), "Default"}, {id(1), "Made"}},
             Families{{id(-1), "Negative"}},
             Families{{id(-1), "Negative"}, {id(0), "Zero"}},
         }) {
        Compare(ctx, "families", number++, [&](World &world, const Player &p) {
            for (const auto &family : families) world.AddFamily(family.first, family.second);
            world.optionFiles = {"a.txt"};
            world.files["a.txt"].episodes = {&world.cas, &world.first};
            LoadTwice(world, p);
            complete += world.cas.state == 2;
        });
    }
    fuzz::RequireOccurred(ctx, "Create-A-Sim done", complete, 10);
    fuzz::RequireOccurred(ctx, "Create-A-Sim not done", 2 * number - complete, 6);
}

DIFF_TEST(TutorialManager_Start, 0x72354b)
{
    uint32_t number = 0;
    for (const int32_t neighborhood : {-1, 0, 3}) {
        for (const bool controller : {true, false}) {
            Compare(ctx, "start", number++, [&](World &world, const Player &p) {
                world.haveController = controller;
                world.neighborhoodNumber = neighborhood;
                world.second.autoMoveIn = true;
                Episode noLot("noLot", "N001", ""), noNeighborhood("noNeighborhood", "", "Lot");
                Episode *const episodes[] = {nullptr, &noLot, &noNeighborhood, &world.first, &world.second};
                for (Episode *const episode : episodes) {
                    Log("StartTutorial: " + Num(p.manager->StartTutorial(episode ? episode->get() : nullptr)));
                    Log(p.manager->GetReturnNeighborhood() ? "from a neighbourhood" : "from none");
                }
                world.haveNeighborhood = false;
                Log("StartTutorial: " + Num(p.manager->StartTutorial(world.first.get())));
                Log(p.manager->GetReturnNeighborhood() ? "from a neighbourhood" : "from none");
                Log("Shutdown: " + Num(p.service->Shutdown()));
            });
        }
    }
    Compare(ctx, "forgets it", 0, [&](World &world, const Player &p) {
        p.manager->StartTutorial(world.first.get());
        Log("Shutdown: " + Num(p.service->Shutdown()));
        Log(p.manager->GetReturnNeighborhood() ? "from a neighbourhood" : "from none");
    });
}

DIFF_TEST(TutorialManager_Choose, 0x724120)
{
    uint64_t chosen = 0;
    for (uint32_t bits = 0; bits < 8; ++bits) {
        Compare(ctx, "choose", bits, [&](World &world, const Player &p) {
            world.dialogPicks = (bits & 1) != 0;
            world.dialogMayLoad = (bits & 2) != 0;
            world.picked = (bits & 4) ? &world.second : nullptr;
            uint32_t result = 0xaaaa;
            Log("ChooseTutorial: " + Num(p.manager->ChooseTutorial(3, &result)) + " " + Num(result));
            world.dialogResult = 0;
            Log("ChooseTutorial: " + Num(p.manager->ChooseTutorial(-1, &result)) + " " + Num(result));
            p.manager->SetMessagesEnabled(false);
            result = 0xbbbb;
            Log("ChooseTutorial: " + Num(p.manager->ChooseTutorial(5, &result)) + " " + Num(result));
            p.manager->SetMessagesEnabled(true);
            Log("ChooseTutorial: " + Num(p.manager->ChooseTutorial(6, nullptr)));
            chosen += Lines("posted");
            if (bits & 1) Log("Shutdown: " + Num(p.service->Shutdown()));
        });
    }
    fuzz::RequireOccurred(ctx, "a tutorial chosen", chosen, 8);
}

DIFF_TEST(TutorialManager_WindowStates, 0x723bac)
{
    for (const uint32_t flags : {0u, kEnabled, ~kEnabled, ~0u}) {
        Compare(ctx, "states", flags, [&](World &world, const Player &p) {
            cIGZWin *const window = world.button.get();
            world.button.flags = flags;
            Log("Restore: " + Num(p.manager->RestoreWindowEnabledState(window)));
            Log("Save: " + Num(p.manager->SaveWindowEnabledState(window)));
            for (const bool on : {true, false}) {
                Log("SetEnabled: " + Num(p.manager->SetWindowEnabled(window, on)));
                Log("SetVisible: " + Num(p.manager->SetWindowVisible(window, on)));
            }
            Log("Save: " + Num(p.manager->SaveWindowEnabledState(window))); // keeps the first
            for (int i = 0; i < 2; ++i)
                Log("Restore: " + Num(p.manager->RestoreWindowEnabledState(window)) + " " + Hex(world.button.flags));
            Log("PressButton: " + Num(p.manager->PressButton(window)));
        });
    }
}

DIFF_TEST(TutorialManager_Listeners, 0x723c33)
{
    uint64_t hooked = 0, heard = 0;
    const auto send = [](Window &window, uint32_t id, uint32_t param1, uint32_t param2) {
        WindowMessage message{};
        message.id = id;
        message.param1 = static_cast<decltype(message.param1)>(param1);
        message.param2 = static_cast<decltype(message.param2)>(param2);
        for (cIGZWinMessageFilter *const hook : window.hooks)
            Log("FilterMessage: " + Num(hook->FilterMessage(static_cast<ifaces::cIGZWin *>(window.f.get()), &message)));
    };
    const auto press = [&](World &world) {
        for (Window *const window : {&world.panel, &world.panel2}) {
            hooked += window->hooks.size();
            for (const uint32_t id : {0xa1u, 0xa2u}) send(*window, WindowMessage::kCommand, kButtonCommand, id);
            send(*window, WindowMessage::kCommand, kButtonCommand + 1, 0xa1);
            send(*window, WindowMessage::kKeyUp, kButtonCommand, 0xa1);
        }
    };
    Compare(ctx, "listeners", 0, [&](World &world, const Player &p) {
        const auto listen = [&](Window *button, int32_t objectId, int32_t treeId) {
            Log("Register: " + Num(p.manager->RegisterWindowEventListener(button ? button->get() : nullptr, int16_t(objectId),
                                                                          int16_t(treeId))));
            press(world);
        };
        listen(nullptr, 1, 2);
        listen(&world.button, 0x123, 0x1001);
        listen(&world.button2, -5, -6);
        listen(&world.button, 0x124, 0x1002); // in place of the first
        world.button.registered = false;
        listen(&world.button, 0x125, 0x1003);
        world.button.registered = true;
        world.button.userData = 0;
        listen(&world.button, 0x126, 0x1004);
        world.button.userData = U(world.panel.f.get());
        world.button.isButton = false; // the old one goes, but no new one comes
        listen(&world.button, 0x127, 0x1005);
        world.button.isButton = true;
        listen(&world.button, 0x128, 0x1006);
        p.manager->ClearWindowEventListeners();
        press(world);
        p.manager->ClearWindowEventListeners();

        // A listener alone, by its own table.
        listen(&world.button, 0x129, 0x1007);
        cIGZWinMessageFilter *const listener = world.panel.hooks.at(0);
        for (const uint32_t iid : {0u, 1u, cIGZWinMessageFilter::kIid, 0xdeadbeefu}) {
            void *out = nullptr;
            const bool known = listener->QueryInterface(iid, &out);
            Log("QueryInterface " + Hex(iid) + ": " + Num(known) + (out == listener ? " itself" : out ? " other" : " null"));
            if (known) Log("Release: " + Num(listener->Release()));
        }
        Log("AddRef: " + Num(listener->AddRef()));
        Log("Release: " + Num(listener->Release()));
        heard += Lines("posted");

        // A window that is gone is not asked for its hook, which lives on without the manager.
        listen(&world.button2, 7, 8);
        world.button2.registered = false;
        p.manager->ClearWindowEventListeners();
        press(world);
        for (cIGZWinMessageFilter *const hook : world.panel2.hooks) Log("the last: " + Num(hook->Release()));
        world.panel2.hooks.clear();
    });
    Compare(ctx, "cleared by a message, target gone", 0, [&](World &world, const Player &p) {
        p.manager->RegisterWindowEventListener(world.button.get(), 1, 2);
        p.manager->RegisterWindowEventListener(world.button2.get(), 3, 4);
        world.button.userData = 0;
        Log("DoMessage: " + Num(p.target->DoMessage(Message(cTSTutorialManager::kMsgClearListeners).Get())));
        for (cIGZWinMessageFilter *const hook : world.panel.hooks) Log("the last: " + Num(hook->Release()));
        world.panel.hooks.clear();
    });
    fuzz::RequireOccurred(ctx, "a hook to call", hooked, 20);
    fuzz::RequireOccurred(ctx, "a press heard", heard, 10);
}

DIFF_TEST(TutorialManager_Messages, 0x72319f)
{
    uint64_t trees = 0;
    Compare(ctx, "messages", 0, [&](World &world, const Player &p) {
        Log("none: " + Num(p.target->DoMessage(nullptr)));
        Log("not a message: " + Num(p.target->DoMessage(world.button.f.get())));
        Log("another: " + Num(p.target->DoMessage(Message(0x1234).Get())));
        for (const uint32_t id : {0x123u, 0x124u, 0xffffffffu})
            Log("run: " + Num(p.target->DoMessage(Message(cTSTutorialManager::kMsgRunObjectTree, id, 0x1005).Get())));
        Log("clear: " + Num(p.target->DoMessage(Message(cTSTutorialManager::kMsgClearListeners).Get())));
        trees += Lines("CallTree");
    });
    fuzz::RequireOccurred(ctx, "a tree called", trees, 2);
}

DIFF_TEST(TutorialManager_Panel, 0x724055)
{
    Compare(ctx, "panel", 0, [&](World &world, const Player &p) {
        cRZString title("Title"), body("Body");
        const auto show = [&](uint32_t picture, bool modal) {
            p.manager->ShowMessage(title.AsInterface(), &body, picture, 2, 7, modal);
        };
        p.manager->HideMessage();
        show(0x11, false);
        show(0x12, true);
        p.manager->SetMessagesEnabled(false);
        show(0x13, true);
        p.manager->SetMessagesEnabled(true);
        p.manager->HideMessage();
        p.manager->HideMessage();
        p.manager->SetMessagesEnabled(false);
        show(0x14, false);
        p.manager->SetMessagesEnabled(true);
        p.manager->StartTutorial(world.second.get());
        show(0x15, false);
        Log("Shutdown: " + Num(p.service->Shutdown()));
        Log("Shutdown: " + Num(p.service->Shutdown()));
        show(0x16, false); // left for the destructor
    });
}

DIFF_TEST(TutorialManager_Arrow, 0x723dce)
{
    ArrowCounts counts;
    Compare(ctx, "arrow", 0, [&](World &world, const Player &p) {
        Highlight(p, "none yet", nullptr);
        world.haveBitmap = false;
        Highlight(p, "no arrow to be had", &world.target);
        p.service->OnTick(0);
        world.haveBitmap = true;
        world.havePicture = false;
        Highlight(p, "no picture", &world.target);
        p.service->OnTick(0);
        world.havePicture = true;
        Highlight(p, "with a picture", &world.target);
        Highlight(p, "another window", &world.button);
        world.target.parent = &world.outer;
        Highlight(p, "inside another", &world.target);
        world.outer.visible = false;
        p.service->OnTick(0);
        world.outer.visible = true;
        world.target.visible = false;
        p.service->OnTick(0);
        world.target.visible = true;
        for (const uint32_t time : {0u, 1u, 325u, 650u, 651u, 1299u, 1300u, 1301u, 5000u, 0xffffffffu}) {
            world.elapsed = {time, 10};
            p.service->OnTick(time);
        }
        Highlight(p, "none", nullptr);
        p.service->OnTick(0);
        Highlight(p, "again", &world.target);
        Log("Shutdown: " + Num(p.service->Shutdown()));
        counts.Add();
    });
    // At each side's limits: the screen's right edge less 0x40, and 0x40 from its top.
    uint32_t number = 0;
    for (const int32_t right : {-10, 0, 735, 736, 737, 800, 2000}) {
        for (const int32_t top : {-1, 0, 63, 64, 65, 500}) {
            for (const int32_t screen : {800, 63}) {
                Compare(ctx, "place", number++, [&](World &world, const Player &p) {
                    const int32_t area[4] = {right - 101, top, right, top + 33};
                    std::memcpy(world.target.area, area, sizeof(area));
                    world.mainWindow.right = screen;
                    world.elapsed = {200};
                    Highlight(p, "place", &world.target);
                    counts.Add();
                });
            }
        }
    }
    fuzz::RequireOccurred(ctx, "the arrow moved", counts.moves, 150);
    fuzz::RequireOccurred(ctx, "the bounce started again", counts.restarts, 100);
    fuzz::RequireOccurred(ctx, "the arrow hid", counts.hidden, 4);
}

DIFF_TEST(TutorialManager_ArrowFuzz, 0x722e6a)
{
    ArrowCounts counts;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Compare(ctx, "bounce", seed, [&](World &world, const Player &p) {
            std::mt19937 rng(seed);
            const auto within = [&](int32_t low, int32_t high) { return low + int32_t(rng() % uint32_t(high - low + 1)); };
            for (int round = 0; round < 3; ++round) {
                const int32_t left = within(-300, 900), top = within(-300, 700);
                const int32_t area[4] = {left, top, left + within(0, 400), top + within(0, 400)};
                std::memcpy(world.target.area, area, sizeof(area));
                world.elapsed = {rng() % 1500};
                Highlight(p, "highlight", &world.target);
                for (int tick = 0; tick < 30; ++tick) {
                    world.elapsed = {rng() % 1500, rng() % 1300};
                    world.arrow.width = within(0, 99), world.arrow.height = within(0, 99);
                    p.service->OnTick(0);
                }
            }
            counts.Add();
        });
    }
    fuzz::RequireOccurred(ctx, "the arrow moved", counts.moves, 2000);
}

// Loads, starts, listens, shows, ticks and shuts down in any order.
DIFF_TEST(TutorialManager_Sequences, 0x7241e6)
{
    uint64_t loads = 0, posts = 0, dismissals = 0;
    for (const uint32_t seed : fuzz::Seeds(150)) {
        Compare(ctx, "sequence", seed, [&](World &world, const Player &p) {
            std::mt19937 rng(seed);
            world.SetPersist();
            Episode *const all[] = {&world.first, &world.second, &world.third, &world.cas, nullptr};
            for (const char *const file : {"a.txt", "b.txt", "c.txt"}) {
                if (rng() % 3) world.optionFiles.push_back(file);
                for (uint32_t i = rng() % 3; i; --i) world.files[file].episodes.push_back(all[rng() % 5]);
                world.files[file].broken = rng() % 4 == 0;
            }
            for (const char *const lot : {"N001_One", "Tutorial_Two", "Tutorial_Three"}) {
                world.lotStates[lot] = int16_t(rng() % 3 ? 2 : rng() % 5);
                if (rng() % 6 == 0) world.bindErrors[lot] = 1;
            }
            for (int16_t id = 0; id < 3; ++id)
                if (rng() % 2) world.AddFamily(id, rng() % 3 ? "Made" : "Sims");
            cRZString title("Title"), body("Body");
            Window *const buttons[] = {&world.button, &world.button2, &world.target, nullptr};
            for (int step = 0; step < 25; ++step) {
                Window *const window = buttons[rng() % 4];
                switch (rng() % 13) {
                case 0: Log("Load: " + Num(p.manager->Load())); break;
                case 1: LogEpisodes(world, p); break;
                case 2: {
                    Episode *const episode = all[rng() % 5];
                    Log("Start: " + Num(p.manager->StartTutorial(episode ? episode->get() : nullptr)));
                    break;
                }
                case 3: {
                    world.picked = all[rng() % 5];
                    world.dialogPicks = rng() % 2 != 0;
                    uint32_t result = 0;
                    const bool chose = p.manager->ChooseTutorial(int32_t(rng() % 4), &result);
                    Log("Choose: " + Num(chose) + " " + Num(result));
                    break;
                }
                case 4: Highlight(p, "highlight", window); break;
                case 5: p.service->OnTick(0); break;
                case 6: {
                    const uint32_t picture = rng();
                    const auto step3 = int32_t(rng() % 9);
                    p.manager->ShowMessage(title.AsInterface(), &body, picture, step3, 9, picture % 2 != 0);
                    break;
                }
                case 7: p.manager->HideMessage(); break;
                case 8: p.manager->SetMessagesEnabled(rng() % 3 != 0); break;
                case 9: {
                    const uint32_t ids = rng();
                    Log("Register: " + Num(p.manager->RegisterWindowEventListener(window ? window->get() : nullptr, int16_t(ids),
                                                                                  int16_t(ids >> 16))));
                    break;
                }
                case 10: p.manager->ClearWindowEventListeners(); break;
                case 11: world.button.registered = rng() % 4 != 0; break;
                default:
                    if (rng() % 3 == 0) Log("Shutdown: " + Num(p.service->Shutdown()));
                    break;
                }
            }
            loads += Lines("Load: 1");
            posts += Lines("posted");
            dismissals += Lines("panel.Dismiss");
            // What the windows still hold when the manager has let go.
            p.manager->ClearWindowEventListeners();
            for (Window *const w : world.windows) {
                for (cIGZWinMessageFilter *const hook : w->hooks) Log("hook left: " + Num(hook->Release()));
                w->hooks.clear();
            }
        });
    }
    fuzz::RequireOccurred(ctx, "a load", loads, 50);
    fuzz::RequireOccurred(ctx, "a lot asked for", posts, 100);
    fuzz::RequireOccurred(ctx, "a panel dismissed", dismissals, 100);
}

// Every constructor with every destructor, with something in every member: the memory and the references are the same kinds.
DIFF_TEST(TutorialManager_AcrossSides, 0x722cfa)
{
    std::vector<std::string> logs;
    long long blocks = 0;
    for (const bool originalBuilds : {true, false}) {
        for (const bool originalDestroys : {true, false}) {
            WorldInPlace place(ctx);
            World &world = *place;
            alignas(8) uint8_t memory[cTSTutorialManager::kSize];
            std::memset(memory, 0xcd, sizeof(memory));
            world.manager = memory;
            world.SetPersist();
            world.optionFiles = {"a.txt"};
            world.files["a.txt"].episodes = {&world.first, &world.second};
            std::vector<std::string>().swap(gLog);
            difftest::AllocationCounter heap;
            auto *const manager = reinterpret_cast<cTSTutorialManager *>(memory);
            if (originalBuilds) ctx.Original<void *(__thiscall *)(void *)>(kRvaCtor)(memory);
            else ::new (memory) cTSTutorialManager;
            const Player p(static_cast<cITSTutorialManager *>(manager));
            p.manager->Load();
            p.manager->StartTutorial(world.first.get());
            uint32_t result = 0;
            p.manager->ChooseTutorial(1, &result);
            p.manager->SetHighlightWindow(world.target.get());
            cRZString title("Title"), body("Body");
            p.manager->ShowMessage(title.AsInterface(), &body, 1, 2, 3, false);
            p.manager->RegisterWindowEventListener(world.button.get(), 1, 2);
            Log("destroyed");
            if (originalDestroys) ctx.Original<void(__thiscall *)(void *)>(kRvaDtor)(memory);
            else manager->cTSTutorialManager::~cTSTutorialManager();
            Log("the listener's last: " + Num(world.panel.hooks.at(0)->Release()));
            world.panel.hooks.clear();
            heap.Stop();
            ++ctx.cases;
            if (logs.empty()) {
                logs = gLog;
                blocks = heap.Blocks();
            } else if (logs != gLog || blocks != heap.Blocks()) {
                ctx.Fail("built by %s, destroyed by %s: %s log, blocks %lld for %lld", originalBuilds ? "the game" : "us",
                         originalDestroys ? "the game" : "us", logs == gLog ? "same" : "other", heap.Blocks(), blocks);
            }
        }
    }
}

DIFF_TEST(TutorialManager_DeletingDestructors, 0x722e0c)
{
    shape::DeleteRecorder deletes;
    for (const uint32_t flags : {0u, 1u}) {
        for (const bool original : {true, false}) {
            for (const bool listener : {false, true}) {
                const uint32_t size = listener ? cTSEdithWinEventListener::kSize : cTSTutorialManager::kSize;
                auto *const memory = static_cast<uint8_t *>(::operator new(size));
                void *returned;
                if (original) {
                    if (listener) ctx.Original<ListenerCtor>(kRvaListenerCtor)(memory, 1, 2, 3, 4);
                    else ctx.Original<void *(__thiscall *)(void *)>(kRvaCtor)(memory);
                    const auto destroy = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(
                        listener ? kRvaListenerDeletingDtor : kRvaDeletingDtor);
                    deletes.Begin();
                    returned = destroy(memory, flags);
                } else {
                    if (listener) ::new (memory) cTSEdithWinEventListener(1, 2, 3, 4);
                    else ::new (memory) cTSTutorialManager;
                    deletes.Begin();
                    returned = cc_test::CallSlot<void *>(memory, listener ? 4 : 6, flags);
                }
                deletes.End();
                // The manager's: the two ids' nodes and their head, the listeners' buckets and head. Then the object itself.
                const int members = listener ? 0 : 5;
                ++ctx.cases;
                if (returned != memory || deletes.Count() != members + int(flags) || (flags && !deletes.Is(members, memory, size)))
                    ctx.Fail("%s %s, flags %u: %d deletes", original ? "original" : "our", listener ? "listener" : "manager", flags,
                             deletes.Count());
                deletes.Release();
                if (!flags) ::operator delete(memory);
            }
        }
    }
}

// The listener by its constructor and destructor alone: every field, and the words around it.
DIFF_TEST(TutorialManager_ListenerFields, 0x722ba4)
{
    for (const int32_t salt : {0, 1, -1}) {
        uint32_t ours[7], game[7];
        for (uint32_t *const words : {ours, game}) std::memset(words, 0xcd, sizeof(ours));
        const int32_t command = 0x1234567 * salt, id = 0x7654321 ^ salt;
        const auto objectId = static_cast<int16_t>(0x8001 + salt), treeId = static_cast<int16_t>(0x1001 + salt);
        ::new (ours + 1) cTSEdithWinEventListener(command, id, objectId, treeId);
        ctx.Original<ListenerCtor>(kRvaListenerCtor)(game + 1, command, id, objectId, treeId);
        const auto same = [&](const char *when) {
            ++ctx.cases;
            if (!vtpair::Same(game[1], ours[1])) ctx.Fail("%s: the vtable", when);
            for (const int i : {0, 2, 3, 4, 5, 6})
                if (game[i] != ours[i]) ctx.Fail("%s, salt %d: word %d is %x / %x", when, salt, i - 1, game[i], ours[i]);
        };
        same("built");
        ctx.Original<void(__thiscall *)(void *)>(kRvaListenerDtor)(game + 1);
        reinterpret_cast<cTSEdithWinEventListener *>(ours + 1)->cTSEdithWinEventListener::~cTSEdithWinEventListener();
        same("destroyed");
    }
}
