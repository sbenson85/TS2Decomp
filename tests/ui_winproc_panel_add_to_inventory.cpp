// Differential tests for the rewards panel's panel for an object in hand (docs/subsystems/ui-game.md, "Motives, wants and
// rewards panels"):
//   - cTSWinProcAddToInventoryPanel (0x34 bytes, vtable 0xde71cc)
//   - AttachChildWinProc (0x741f4e) and IsChildVisible (0x935195)
//
// A scenario runs on an object the original's constructor made, on ours, and on ours with the image's table and the hook
// rows in it (tests/ui_vacation_dialogs_fx.h). Only calls with an effect are logged.
//
// Slots: 5 0x6682ad, 6 0x66ecf6, 7 0x66fcbf, 13 0x5d6cc9 (folded), 25 0x66f4dc, 27 0x66e523.
#include "ui_winproc_panel_rewards_fx.h"

#include "gz/cIGZWinProc.h"
#include "misc/UtilitiesE.h"
#include "ui/ChildWindows.h"
#include "ui/cTSWinProcAddToInventoryPanel.h"

#include <cstdint>
#include <string>
#include <utility>

using namespace ucpfx;
using Panel = cTSWinProcAddToInventoryPanel;

namespace {

const vtpair::Entry kVtPairs[] = {{"cTSWinProcAddToInventoryPanel+0", Panel::kOriginalVTable, &Panel::OwnVTable}};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanel{0x34, 0x6676ea, 0x667d3e, {{0, 0xde71cc, 28}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanel; }
} // namespace vacdlg

namespace {

using Calls = PanelCalls<Panel, RewardsWorld>;
using Tweak = std::function<void(RewardsWorld &)>;
const Tweak kAsItIs = [](RewardsWorld &world) { world.AddObject(-5); };

template <class Scenario>
void CompareAdd(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                Scenario scenario)
{
    ComparePanel<Panel, RewardsWorld>(ctx, what, expected, tweak, scenario);
}

void LogState(Calls &call)
{
    Log("window " + NameOf(U(call.subject->mWindow.Get())) + ", picture " + NameOf(U(call.subject->mPicture.Get())) +
        ", object " + N(call.subject->mObjectId) + ", format '" + call.subject->mTextFormat.ToChar() + "'");
}

bool Command(Calls &call, uint32_t slot, uint32_t command, uint32_t control)
{
    WindowMessage message{};
    message.id = WindowMessage::kCommand;
    message.param1 = static_cast<int32_t>(command);
    message.param2 = static_cast<int32_t>(control);
    return call.Slot<bool>(slot, static_cast<void *>(&call.world.addPanel.window), &message);
}

bool __cdecl StandPost(cIGZWin *window, uint32_t id, uint32_t a, uint32_t b, uint32_t c)
{
    Log("post to " + NameOf(U(window)) + " " + X(id) + " " + X(a) + " " + N(static_cast<int32_t>(b)) + " " + N(c));
    return true;
}

} // namespace

DIFF_TEST(TSAddToInventory_Construct, 0x6676ea)
{
    RewardsStands stands;
    CheckConstructor<Panel>(ctx, 0x6676ea, 0x667d3e, {});
    CheckDeleting<Panel>(ctx, 5, [](Panel &panel) { panel.mTextFormat.FromChar("a format that does not fit in the string itself"); });
    CompareAdd(ctx, "the destructor lets go", "picture released", kAsItIs, [](Calls &call) {
        call.Attach(&call.world.addPanel.window);
        gLogReleases = true;
    });
}

DIFF_TEST(TSAddToInventory_Attach, 0x66ecf6)
{
    RewardsStands stands;
    const Tweak noPicture = [](RewardsWorld &world) { world.addPanel.window.children.clear(); };
    for (const auto &[what, tweak] : {std::pair<const char *, Tweak>{"attach", kAsItIs}, {"attach without a picture", noPicture}}) {
        CompareAdd(ctx, what, "attached 1", tweak, [](Calls &call) {
            Log("attached " + N(call.Attach(nullptr)));
            LogState(call);
            Log("attached " + N(call.Attach(&call.world.addPanel.window)));
            LogState(call);
            Log("again " + N(call.Attach(&call.world.addPanel.window)));
            Log("detached " + N(call.Detach(&call.world.addPanel.window)));
            LogState(call);
        });
    }
}

DIFF_TEST(TSAddToInventory_Button, 0x66f4dc)
{
    RewardsStands stands;
    shape::StandIn post{0xb6dfe0, &PostWindowMessageWords, &StandPost};
    CompareAdd(ctx, "button", "post to panel 0x3 0x2f726bad -5 0", kAsItIs, [](Calls &call) {
        call.Attach(&call.world.addPanel.window);
        call.subject->mObjectId = -5;
        for (uint32_t slot : {25u, 13u})
            for (uint32_t command : {0x287259f6u, 0x287259f0u})
                for (uint32_t control : {0x16001000u, 0x16001001u})
                    Log(N(slot) + " " + X(command) + " " + X(control) + ": " + N(Command(call, slot, command, control)));
    });
}

DIFF_TEST(TSAddToInventory_ShowObject, 0x66e523)
{
    RewardsStands stands;
    const auto with = [](void (*change)(RewardsWorld &)) {
        return Tweak([change](RewardsWorld &world) { world.AddObject(-5), change(world); });
    };
    const std::pair<const char *, Tweak> variants[] = {
        {"object", kAsItIs},
        {"with an image already", with([](RewardsWorld &w) { w.addPanel.picture.image = &w.Make<Buffer>("old", 1, 1); })},
        {"no thumbnail", with([](RewardsWorld &w) { w.thumbnailWorks = false; })},
        {"no services", with([](RewardsWorld &w) { w.cells.Set(0x10cc2a0, nullptr), w.framework.On<5, 3>([](const uint32_t *a) { return Put(a[2], nullptr), 0u; }); })},
        {"no picture", with([](RewardsWorld &w) { w.addPanel.window.children.erase(w.addPanel.window.children.begin() + 2); })},
        {"no text", with([](RewardsWorld &w) { w.addPanel.window.children.erase(w.addPanel.window.children.begin() + 1); })},
    };
    for (const auto &[what, tweak] : variants) {
        CompareAdd(ctx, what, "answer 0", tweak, [](Calls &call) {
            const auto show = [&](int16_t id) {
                Log("answer " + N(call.Slot<bool>(27, vacdlg::Find(call.world.objectById, id), static_cast<void *>(nullptr))));
                LogState(call);
            };
            show(-5); // without a window it only keeps the id
            call.Attach(&call.world.addPanel.window);
            show(0);
            show(-5);
            call.world.addPanel.format.FromChar("another %s");
            show(-5); // the format is read once
            show(0);
        });
    }
}

DIFF_TEST(TSChildWindows_AttachWinProc, 0x741f4e)
{
    RewardsStands stands;
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        RewardsWorld world(ctx);
        Obj object{"object"}, winProc{"winProc"};
        bool takes = true;
        world.addPanel.window.gen.On<7, 1>([&](const uint32_t *a) {
            return Log("SetWinProc(" + NameOf(a[0]) + ")"), takes ? 0x5a5a5a01u : 0xabcdef00u;
        });
        gLog.clear();
        const auto attach = [&](const char *what, uint32_t id) {
            const uint32_t result = CallFree<uint32_t>(ctx, route, 0x741f4e, static_cast<void *>(&world.window), id,
                                                       static_cast<void *>(&object));
            Log(std::string(what) + ": " + N(result & 0xff) + ", references " + N(object.refs + winProc.refs) + " " +
                N(world.addPanel.window.gen.refs));
        };
        attach("no window", 0x16000001);
        attach("no window procedure", kAddPanelId);
        attach("not a direct child", 0x16001000);
        object.faces[cIGZWinProc::kIid] = &winProc;
        attach("attached", kAddPanelId);
        takes = false;
        attach("refused", kAddPanelId);
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "AttachChildWinProc", original, gLog);
        ++ctx.cases;
        if (original.size() != 7) ctx.Fail("AttachChildWinProc: %d lines", static_cast<int>(original.size()));
    }
}

DIFF_TEST(TSChildWindows_IsVisible, 0x935195)
{
    RewardsStands stands;
    RewardsWorld world(ctx);
    for (uint32_t id : {kAddPanelId, 0x16001000u, 0x16000001u}) {
        for (uint32_t flags : {0u, 1u, 2u, 3u}) {
            world.addPanel.window.flags = world.addPanel.button.flags = flags;
            const uint32_t original = CallFree<uint32_t>(ctx, Route::kOriginal, 0x935195, static_cast<void *>(&world.window), id);
            const uint32_t ours = CallFree<uint32_t>(ctx, Route::kOurs, 0x935195, static_cast<void *>(&world.window), id);
            ++ctx.cases;
            if ((original & 0xff) != (ours & 0xff)) ctx.Fail("IsChildVisible(%x) with %u: %u, ours %u", id, flags, original, ours);
        }
    }
}
