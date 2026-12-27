// Differential tests for the control panel's menu of the wall views, cTSWinProcWallChooser. The world it runs in:
// tests/ui_required_controls_fx.h; how the sides are run and what is compared: tests/ui_clothing_dialogs_fx.h. The bodies
// folded with other classes' (0x674378, 0x5d6cc9) are run through the vtables.
//
// The class's private helper, which nothing names by an RVA:
// testselect: src/ui/cTSWinProcWallChooser.size.cpp
#include "ui_required_controls_fx.h"

#include "ui/cGZWinGen.h"
#include "ui/cTSWinProcWallChooser.h"

namespace clothing_test {
namespace {

using Chooser = cTSWinProcWallChooser;
using CA = cTSWinProcWallChooserAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcWallChooser+0", Chooser::kOriginalVTable, &Chooser::OwnVTable},
    {"cTSWinProcWallChooser+8", Chooser::kOriginalFaceVTable, &Chooser::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kConstructor{0x671d27, 0, -1, &cTSWinProcWallChooser_Constructor};
const Entry kDeleting{0x671f9f, 0, 5, Code(&CA::DeletingDestructor)};
const Entry kQueryInterface{0x672ada, 0, 0, Code(&CA::QueryInterface)};
const Entry kDoWinProcMessage{0x67255c, 0, 3, Code(&CA::DoWinProcMessage)};
const Entry kOnGenMessage5{0x673855, 0, 6, Code(&CA::OnGenMessage5)};
const Entry kOnMouseDown{0x6747a9, 0, 17, Code(&CA::OnMouseDown)};
const Entry kOnButtonClick{0x673c74, 0, 25, Code(&CA::OnButtonClick)};
const Entry kChooseView{0x672d65, 8, 3, Code(&CA::ChooseView)};

struct WallScene : Scene<Chooser> {
    ControlServices services{*this};
    WindowThing frame{"frame", 5};
    uint32_t view = 0, modalAnswer = 1;

    WallScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kConstructor, kDeleting)
    {
        const InFake inFake;
        Know(frame);
        services.Extend(*this, window);
        window.Get(&Win::GetChildWindowFromID,
                   [this](const uint32_t *a) { return a[0] == frame.id ? U(frame.get()) : 0u; });
        window.Do(SlotOf(&Win::AddOffset), 2, [](const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) += 100;
            *reinterpret_cast<int32_t *>(a[1]) += 40;
            return 0u;
        });
        frame.left = 90;
        frame.top = 60;
        frame.width = 50;
        frame.height = 20;
        for (uint32_t id = 0; id <= 5; ++id) {
            auto &button = New<ButtonThing>("button" + N(id), id);
            window.parts[{id, cIGZWinBtn::kIID}] = &button;
        }
        toolbar.Get(&cITSMainToolbar::View, [this] { return view; });
        toolbar.Spy(&cITSMainToolbar::SetView, "SetView");
        winMgr.Do(SlotOf(&ifaces::cIGZWinMgr::DoModal), 1, [this](const uint32_t *a) {
            Log("winMgr.DoModal(" + Tag(reinterpret_cast<void *>(a[0])) + ") visible " + N(services.visible[&window]));
            return modalAnswer;
        });
    }
    void Come() { d->mWindow = window.As<Win>(); }
    std::string Fields() override { return "window " + RefText(d->mWindow); }
};

void Run(difftest::Context &ctx, const std::string &what, const std::function<void(WallScene &)> &body)
{
    Both<WallScene>(ctx, what, body);
}

// With the destructor 0x671ef1 and the deleting one 0x671f9f.
DIFF_TEST(WallChooser_Lifetime, 0x671d27)
{
    Stands stands;
    Run(ctx, "constructed", [](WallScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Chooser::kOriginalVTable}, {8, Chooser::kOriginalFaceVTable}});
    });
    DestroyedByEither<WallScene, Chooser>(ctx, 0x671ef1, &cTSWinProcWallChooser_Destructor, kDeleting,
                                          [](WallScene &s) { s.Come(); });
}

DIFF_TEST(WallChooser_QueryInterface, 0x672ada)
{
    Stands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSWinProcWallChooser::kIid, 0xdeadbeefu})
        Run(ctx, "iid " + Hex(iid), [iid](WallScene &s) { AskInterface(s, kQueryInterface, iid, {8}); });
}

DIFF_TEST(WallChooser_Window, 0x673855)
{
    Stands stands;
    for (const bool window : {false, true}) {
        Run(ctx, "window " + N(window), [window](WallScene &s) {
            WindowMessage message = Message(0);
            s.CallBool("OnGenMessage5", kOnGenMessage5, window ? s.window.get() : nullptr, &message);
            s.Dump("up");
            Log("OnGenMessage6 " + N(cc_test::CallSlot<bool>(s.object, 7, s.window.get(), &message))); // 0x674378
        });
    }
}

// The hit test: the point is packed, its x in the high half.
DIFF_TEST(WallChooser_HitTest, 0x67255c)
{
    Stands stands;
    enum { kOpen, kNoWindow, kNoFrame, kHidden, kNoAnswer, kVariants };
    int closed = 0, open = 0;
    for (int variant = 0; variant < kVariants; ++variant) {
        // The frame's edges are x 90..140 and y 60..80 on the screen, and the window is at 100, 40.
        for (const auto &[x, y] : std::initializer_list<std::pair<int, int>>{
                 {10, 30}, {-10, 20}, {-11, 20}, {40, 40}, {41, 40}, {0, 19}, {0, 41}, {-300, 30}, {30, -300}}) {
            Run(ctx, "variant " + N(variant) + " at " + N(x) + "," + N(y), [&, variant, x = x, y = y](WallScene &s) {
                if (variant != kNoWindow) s.Come();
                if (variant == kNoFrame) s.frame.id = 6;
                s.services.visible[&s.window] = variant != kHidden;
                uint8_t hit = 7;
                WindowMessage message = Message(cGZWinGen::kHitTestMessage, uint32_t(x) << 16 | (uint32_t(y) & 0xffff));
                message.object2 = variant == kNoAnswer ? nullptr : &hit;
                s.CallBool("hit test", kDoWinProcMessage, s.window.get(), &message);
                Log("hit " + N(hit));
                (Logged("EndModal") ? closed : open)++;
            });
        }
    }
    if (closed == 0 || open == 0) ctx.Fail("not both: closed %d, open %d", closed, open);
}

// The base's: a command goes on to OnButtonClick (0x5d6cc9, folded), a press to 0x6747a9, anything else nowhere.
DIFF_TEST(WallChooser_OtherMessages, 0x67255c)
{
    Stands stands;
    for (const uint32_t id : {uint32_t(WindowMessage::kCommand), uint32_t(WindowMessage::kMouseDown),
                              uint32_t(WindowMessage::kMouseDownR), uint32_t(WindowMessage::kKeyDown), 0x7777u}) {
        for (const uint32_t command : {kCommandButton, 0x287259f0u}) {
            Run(ctx, "message " + Hex(id) + " command " + Hex(command), [=](WallScene &s) {
                s.Come();
                WindowMessage message = Message(id, command, 2);
                s.CallBool("message", kDoWinProcMessage, s.window.get(), &message);
            });
        }
    }
}

DIFF_TEST(WallChooser_Press, 0x6747a9)
{
    Stands stands;
    for (const bool window : {false, true}) {
        Run(ctx, "window " + N(window), [window](WallScene &s) {
            if (window) s.Come();
            s.CallBool("OnMouseDown", kOnMouseDown, s.window.get(), 3, 4, 5u);
            Log("right " + N(cc_test::CallSlot<bool>(s.object, 18, s.window.get(), 3, 4, 5u)));
        });
    }
}

DIFF_TEST(WallChooser_OnButtonClick, 0x673c74)
{
    Stands stands;
    for (const bool toolbar : {false, true}) {
        for (const uint32_t button : {0u, 1u, 2u, 3u, 4u, 5u, 0x80000000u, 0xffffffffu}) {
            Run(ctx, "toolbar " + N(toolbar) + " button " + Hex(button), [=](WallScene &s) {
                s.Come();
                if (!toolbar) s.cells.Set(kCellToolbar, nullptr);
                WindowMessage message = Message(3, kCommandButton, button);
                s.CallBool("OnButtonClick", kOnButtonClick, s.window.get(), &message);
            });
        }
    }
}

DIFF_TEST(WallChooser_ChooseView, 0x672d65)
{
    Stands stands;
    enum { kWhole, kNoWindow, kAlreadyOpen, kNoToolbar, kNoManager, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (const uint32_t view : {0u, 1u, 2u, 3u, 4u}) {
            for (const uint32_t answer : {0u, 1u, 0x100u}) {
                const std::string what = "variant " + N(variant) + " view " + N(view) + " answer " + Hex(answer);
                Run(ctx, what, [=](WallScene &s) {
                    if (variant != kNoWindow) s.Come();
                    s.services.visible[&s.window] = variant == kAlreadyOpen;
                    if (variant == kNoToolbar) s.cells.Set(kCellToolbar, nullptr);
                    if (variant == kNoManager) s.framework.Do(5, 3, [](const uint32_t *) { return Answered<bool>(0); });
                    s.view = view;
                    s.modalAnswer = answer;
                    s.CallBool("ChooseView", kChooseView);
                    Expect(s, Logged("DoModal") == (variant == kWhole || variant == kNoToolbar), "the menu runs");
                });
            }
        }
    }
}

} // namespace
} // namespace clothing_test
