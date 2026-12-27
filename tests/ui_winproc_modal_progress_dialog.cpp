// Differential tests for cTSWinProcModalProgressDialog (lane 261225o; src/ui/cTSWinProcModalProgressDialog.h): every slot of
// its own on every face, the constructor, the destructors and the two functions of the dialog manager that make one.
// tests/ui_sim_dialog_fx.h says how a case runs.
//
// Narrowings (what the original does that is not compared):
//  - Getters are not logged, so neither their number nor their order is compared: ShowModal (0x79af78) asks for the main
//    window twice more (0x79b04b, 0x79b05b; ours once).
// Preconditions (the original reads through these unchecked, at the second address): a window that is told of its
// procedure in ShowModal (0x79af78, 0x79b024), a window in OnTick (0x79b1c6, 0x79b1fb).

#include "ui_nhood_dialogs_fx.h"

#include "gz/cIGZMessageTarget2.h"
#include "ui/cTSWinProcModalProgressDialog.h"

#include <random>

namespace progress_dialog_test {

using namespace nhoodfx;
using Dialog = cTSWinProcModalProgressDialog;
using A = cTSWinProcModalProgressDialogAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcModalProgressDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcModalProgressDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcModalProgressDialog+c", Dialog::kOriginalTargetVTable, &Dialog::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x79af1c, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x79aece, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x79b16b, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x79b198, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnTick{0x79b1c6, 0, 24, Code(&A::OnTick)};
const Entry kShowModal{0x79af78, 8, 4, Code(&A::ShowModal)};
const Entry kDoMessage{0x79aeed, 0xc, 3, Code(&A::DoMessage)};

struct DialogScene : NhoodScene {
    Dialog *d = nullptr;
    Thing message{"message"};
    uint32_t messageType = Dialog::kMessageRequestDone;
    WindowThing *barArea = nullptr, *bar = nullptr;

    DialogScene(difftest::Context &context, int whichSide, bool directRoute) : NhoodScene(context, whichSide, directRoute)
    {
        Know(message);
        message.Answer(4, [this] { return messageType; });
        barArea = &NewWindow("barArea", Dialog::kBarArea, window);
        bar = &NewWindow("bar", Dialog::kBar, window);
        states.resize(2);
        AddWindowSlots(*barArea, states[0]);
        // The shared window answers slots 38 and 39 alike; only the second looks below its own children.
        window.Do(39, 1, [this](const uint32_t *a) {
            WindowThing *const found = FindBelow(window, a[0]);
            return found ? U(found->get()) : 0u;
        });
        BuildWith(Dialog::kSize, 0x79ae17, cTSWinProcModalProgressDialog_Constructor, "dialog", {8, 0xc}, 0x1234u);
        d = static_cast<Dialog *>(object);
    }
    static WindowThing *FindBelow(const WindowThing &parent, uint32_t id)
    {
        for (const auto &[childId, child] : parent.children) {
            if (childId == id) return child;
            if (WindowThing *const found = FindBelow(*child, id)) return found;
        }
        return nullptr;
    }
    // Moves a child of the window into a panel of it, where only the recursive lookup finds it.
    void MoveIntoPanel(uint32_t id)
    {
        WindowThing &panel = NewWindow("panel", 0x7777, window);
        panel.children[id] = window.children.at(id);
        window.children.erase(id);
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    std::string Running() override { return "showing " + N(d->mShowing); }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window " + Tag(d->mWindow) + " showing " + N(d->mShowing) + " script " + Hex(d->mScriptInstance) + " bar " +
            N(d->mBarArea[0]) + "," + N(d->mBarArea[1]) + "," + N(d->mBarArea[2]) + "," + N(d->mBarArea[3]) + " step " +
            Hex(d->mStep) + " controls " + Tag(d->mControls.Get()));
    }
    std::vector<WindowState> states;
};

DIFF_TEST(ModalProgress_Lifetime, 0x79ae17)
{
    Stands stands;
    Both<DialogScene>(ctx, "constructed", [&](DialogScene &s) {
        s.Dump("new");
        Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0),
                                           s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours, Dialog::kOriginalVTable)));
    });
    DestroyedEitherWay<DialogScene>(ctx, 0x79ae84, cTSWinProcModalProgressDialog_Destructor, kDeletingDestructor,
                                    [](DialogScene &s) { s.controls.HandOut(U(&s.d->mControls)); });
}

DIFF_TEST(ModalProgress_QueryInterface, 0x79af1c)
{
    Stands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSWinProcModalProgressDialog::kIID,
                               cIGZMessageTarget2::kMessageTarget2Iid, 0xdeadbeefu}) {
        Both<DialogScene>(ctx, "iid " + Hex(iid), [&](DialogScene &s) {
            void *out = &s;
            const bool found = s.Call<bool>(kQueryInterface, iid, &out);
            Log("found " + N(found) + (out == &s ? " untouched" : " " + Tag(out)));
            Log("no out " + N(s.Call<bool>(kQueryInterface, iid, static_cast<void **>(nullptr))));
        });
    }
}

// What the two factories make, and which script it will load. The address of the manager is not used.
DIFF_TEST(ModalProgress_Create, 0x6c9a3c)
{
    Stands stands;
    const auto make = [&](const std::string &what, uint32_t rva, const void *ours, auto... flags) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            using Fn = void *(__thiscall *)(void *, decltype(flags)...);
            const Fn create = s.side == 0 ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(const_cast<void *>(ours));
            difftest::AllocationCounter counter;
            void *const face = create(nullptr, flags...);
            auto *const made = reinterpret_cast<Dialog *>(static_cast<uint8_t *>(face) - 8);
            {
                difftest::NotCounted notCounted;
                Log("refs " + N(int32_t(vtpair::WordAt(made, 4))) + " script " + Hex(made->mScriptInstance) + " step " +
                    N(int32_t(made->mStep)) + " folded slot 3 " + N(cc_test::CallSlot<bool>(face, 3)));
            }
            cc_test::CallSlot<uint32_t>(face, 1);
            cc_test::CallSlot<uint32_t>(face, 2);
            s.blocks += long(counter.Blocks());
        });
    };
    for (const uint32_t flags : {0u, 1u, 7u, 8u, 9u, 0x10u, 0x18u, 0x30u, 0xffffffe7u, 0xffffffffu, 0x800u, 0x1000u})
        make("request " + Hex(flags), 0x6c9a3c, Code(&Dialog::CreateForRequest), flags);
    make("reset", 0x6ca291, Code(&Dialog::CreateForReset));
}

DIFF_TEST(ModalProgress_WindowMessages, 0x79b16b)
{
    Stands stands;
    Both<DialogScene>(ctx, "taken and let go", [&](DialogScene &s) {
        WindowMessage message = Message(5);
        s.CallBool("take", kOnGenMessage5, s.window.get(), &message);
        s.Dump("taken");
        s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
    });
}

DIFF_TEST(ModalProgress_DoMessage, 0x79aeed)
{
    Stands stands;
    for (const uint32_t type : {Dialog::kMessageRequestDone, Dialog::kMessageRequestDone + 1, 0u}) {
        for (const bool hasWindow : {false, true}) {
            Both<DialogScene>(ctx, "message " + Hex(type) + " window " + N(hasWindow), [&](DialogScene &s) {
                s.messageType = type;
                if (hasWindow) s.d->mWindow = s.window.As<ifaces::cIGZWin>();
                s.CallBool("message", kDoMessage, s.message.get());
            });
        }
    }
}

// The bar's right edge for any area and step, the last ones beyond the whole.
DIFF_TEST(ModalProgress_Tick, 0x79b1c6)
{
    Stands stands;
    uint32_t moved = 0, stopped = 0;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        std::mt19937 rng(seed);
        int32_t area[4];
        for (int32_t &edge : area) edge = int32_t(rng() % 2000) - (seed % 3 == 0 ? 1000 : 0);
        const uint32_t steps[] = {0, 1, 9, 10, 11, 0x80000000u, 0xffffffffu, rng() % 12};
        const uint32_t step = steps[seed % std::size(steps)];
        const bool hasBar = seed % 7 != 6;
        moved += hasBar && step < 10;
        stopped += step > 10;
        Both<DialogScene>(ctx, "seed " + N(int32_t(seed)), [&](DialogScene &s) {
            if (!hasBar) s.window.children.erase(Dialog::kBar);
            s.d->mWindow = s.window.As<ifaces::cIGZWin>();
            std::memcpy(s.d->mBarArea, area, sizeof area);
            s.d->mStep = step;
            for (int i = 0; i < 3; ++i) s.CallBool("tick", kOnTick, s.window.get());
        });
    }
    fuzz::RequireOccurred(ctx, "the bar moved on", moved);
    fuzz::RequireOccurred(ctx, "a step beyond the last", stopped);
}

DIFF_TEST(ModalProgress_ShowModal, 0x79af78)
{
    Stands stands;
    const auto show = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            prepare(s);
            s.CallBool("show", kShowModal);
            s.Dump("shown");
        });
    };
    show("shown", [](DialogScene &) {});
    show("the work goes on and ends", [](DialogScene &s) {
        s.whileModal = [&s] {
            s.CallVirtual("tick", kOnTick, s.window.get());
            s.CallVirtual("shown again", kShowModal);
            s.CallVirtual("done", kDoMessage, s.message.get());
        };
    });
    show("twice", [](DialogScene &s) { s.CallBool("show first", kShowModal); });
    show("already showing", [](DialogScene &s) { s.d->mShowing = true; });
    show("no window manager", [](DialogScene &s) { s.services.clear(); });
    show("no main window", [](DialogScene &s) { s.hasMainWindow = false; });
    show("the script does not load", [](DialogScene &s) { s.scriptLoads = false; });
    show("no control set", [](DialogScene &s) { s.scriptHasSet = false; });
    show("no window in the script", [](DialogScene &s) { s.scriptHasWindow = false; });
    show("no host", [](DialogScene &s) { s.window.faces.clear(); });
    show("no bar area", [](DialogScene &s) { s.window.children.erase(Dialog::kBarArea); });
    show("no bar", [](DialogScene &s) { s.window.children.erase(Dialog::kBar); });
    show("the bar area is not the window's own child", [](DialogScene &s) { s.MoveIntoPanel(Dialog::kBarArea); });
    show("the bar is not the window's own child", [](DialogScene &s) { s.MoveIntoPanel(Dialog::kBar); });
    show("another area", [](DialogScene &s) { s.barArea->area = {-7, 3, 114, 9}; });
    show("an odd window", [](DialogScene &s) { s.window.area = {0, 0, 901, 700}; });
    show("controls from before", [](DialogScene &s) {
        s.scriptHasWindow = false;
        s.controls.HandOut(U(&s.d->mControls));
    });
}

} // namespace progress_dialog_test
