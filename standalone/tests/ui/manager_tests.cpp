// The window manager (cGZWinMgrBase): registered windows, focus, capture, the window under the mouse, the routes of mouse
// and key events, posted messages, windows destroyed later, a modal window, and the tooltips' waiting.
#include "runtime.h"

#include "gz/cIGZMessageTarget.h"
#include "rz/cRZString.h"
#include "ui/GZWinHelpers.h"
#include "ui/cGZWinBtn.h"
#include "ui/cGZWinToolTip.h"
#include "ui/cGZWinToolTipMgr.h"

namespace golden {

using namespace ui;

namespace {

constexpr uint32_t kDown = WindowMessage::kMouseDown, kUp = WindowMessage::kMouseUp, kMove = WindowMessage::kMouseMove,
                   kLeave = WindowMessage::kMouseExit;

void WindowsAreRegistered(Test &t)
{
    cGZWinMgrW32 &windows = Windows();
    const size_t before = windows.mWindows.size();
    auto *const window = new cGZWin;
    t.True("a new window is registered", windows.IsWindowRegistered(window));
    t.Equal("once", windows.RegisterWindow(window), false);
    t.Equal("no window is not", windows.IsWindowRegistered(nullptr), false);
    AddWindow(*Add(Root(), window, 1, {0, 0, 10, 10}), 2, {0, 0, 5, 5});
    t.Equal("with a child", windows.mWindows.size() - before, size_t{2});
    t.True("destroyed", windows.DestroyWindow(window));
    t.Equal("both gone", windows.mWindows.size() - before, size_t{0});
    t.Equal("root", ChildIds(Root()), "");
    t.True("the root window", windows.GetMainWindow() == static_cast<cIGZUnknown *>(&Root()));
}

void FocusMoves(Test &t)
{
    auto *const parent = Add(Root(), new Recorder, 1, {0, 0, 100, 100});
    auto *const a = Add(*parent, new Recorder, 2, {0, 0, 50, 50});
    auto *const b = Add(*parent, new Recorder, 3, {50, 0, 100, 50});
    const auto focus = [] { return IdOf(Windows().GetFocus()); };

    a->TakeFocus();
    t.Equal("a", focus(), "2");
    t.Equal("a is told", a->TakeIds(), "11");
    b->TakeFocus();
    t.Equal("b", focus(), "3");
    t.Equal("a is told it lost it", a->TakeIds(), "10");
    t.Equal("b is told it has it", b->TakeIds(), "11");

    a->SetFlag(cGZWin::kFlagCanFocus, 0);
    a->TakeFocus();
    t.Equal("a cannot have it", focus(), "3");
    b->SetVisible(0);
    t.Equal("hidden: the parent", focus(), "1");
    b->SetVisible(1);
    b->TakeFocus();
    b->SetFlag(cGZWin::kFlagEnabled, 0);
    t.Equal("disabled: the parent", focus(), "1");
    Windows().DestroyWindow(parent);
    t.Equal("destroyed: the root window", focus(), "0");
}

void CaptureTakesTheMouse(Test &t)
{
    auto *const a = Add(Root(), new Recorder, 1, {0, 0, 50, 50});
    auto *const b = Add(Root(), new Recorder, 2, {100, 0, 150, 50});
    const auto capture = [] { return IdOf(Windows().GetCapture()); };

    t.True("captured", a->SetCapture());
    t.True("has it", a->HasCapture());
    t.Equal("a is told", a->TakeIds(), "12");
    Mouse(kMove, 120, 20);
    t.Equal("b hears nothing", b->TakeIds(), "");
    t.Equal("a gets the move outside it", a->TakeIds(), "13 d");
    t.Equal("release by another", b->ReleaseCapture(), false);
    t.Equal("still a's", capture(), "1");
    b->SetCapture();
    t.Equal("b's now", capture(), "2");
    t.Equal("both are told", a->TakeIds() + "/" + b->TakeIds(), "12/12");
    b->SetFlag(cGZWin::kFlagEnabled, 0);
    t.Equal("lost when disabled", capture(), "none");
}

void MouseGoesToTheFrontWindow(Test &t)
{
    auto *const back = Add(Root(), new Recorder, 1, {0, 0, 100, 100});
    auto *const front = Add(Root(), new Recorder, 2, {50, 50, 150, 150});
    const auto over = [] { return IdOf(Windows().GetMouseOverWindow()); };

    Mouse(kMove, 60, 60);
    t.Equal("over the front one", over(), "2");
    t.Equal("entered and moved", front->TakeIds(), "13 d");
    Mouse(kDown, 10, 10);
    t.Equal("the back one", over(), "1");
    t.Equal("left", front->TakeIds(), "14");
    t.Equal("comes to the front", ChildIds(Root()), "1 2");
    t.Equal("and takes the focus", IdOf(Windows().GetFocus()), "1");
    t.Equal("focus, enter, down", back->TakeIds(), "11 13 7");

    back->SetFlag(cGZWin::kFlagEnabled, 0);
    back->TakeIds();
    Mouse(kDown, 60, 60);
    t.Equal("the disabled one gets no press", back->TakeIds().find('7'), std::string::npos);
    t.Equal("the one behind it does", front->TakeIds(), "11 13 7");
    Mouse(kMove, 60, 70);
    t.Equal("in front of the disabled one", over(), "2");

    front->SetVisible(0);
    t.Equal("hidden: over nothing", over(), "none");
    Mouse(kMove, 500, 500);
    t.Equal("over the root window", over(), "0");
    Mouse(kLeave, 0, 0);
    t.Equal("the mouse left", over(), "none");
}

// Writes down where the mouse was.
class MousePlaces : public cGZWin {
public:
    std::string places;
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override
    {
        places += Text({x, y, x, y}) + " " + std::to_string(keys) + ";";
        return true;
    }
};

void MouseCoordinatesAreTheWindows(Test &t)
{
    cGZWin *const panel = AddWindow(Root(), 1, {100, 200, 300, 400});
    auto *const window = Add(*panel, new MousePlaces, 2, {10, 20, 60, 70});
    t.True("handled", Mouse(kDown, 115, 226, 4));
    t.Equal("seen as", window->places, "5,6 0x0 4;");
    window->places.clear();
    window->SetCapture();
    Mouse(kDown, 90, 190);
    t.Equal("outside, captured", window->places, "-20,-30 0x0 0;");
    int32_t x = 0, y = 0;
    Windows().GetCursorPosIn(window, &x, &y);
    t.Equal("the cursor's x in it", x, -20);
    t.Equal("the cursor's y in it", y, -30);
}

void KeysGoToTheFocus(Test &t)
{
    auto *const parent = Add(Root(), new Recorder, 1, {0, 0, 100, 100});
    auto *const a = Add(*parent, new Recorder, 2, {0, 0, 50, 50});
    a->TakeFocus();
    a->TakeIds();
    parent->TakeIds();
    Key(WindowMessage::kKeyDown, 'A');
    t.Equal("the window with the focus", a->TakeIds().find('5') != std::string::npos, true);
    t.True("the keyboard knows", Windows().GetKeyboard()->IsKeyDown('A'));
    Key(WindowMessage::kKeyUp, 'A');
    t.Equal("and the release", Windows().GetKeyboard()->IsKeyDown('A'), false);
    parent->TakeIds();
    a->SetFlag(cGZWin::kFlagEnabled, 0); // the focus goes to the parent
    a->TakeIds();
    Key(WindowMessage::kKeyDown, 'B');
    t.Equal("the disabled one hears nothing", a->TakeIds(), "");
    t.Equal("the parent does", parent->TakeIds().find('5') != std::string::npos, true);
    Key(WindowMessage::kKeyUp, 'B');
}

void PostedMessagesWait(Test &t)
{
    auto *const a = Add(Root(), new Recorder, 1, {0, 0, 10, 10});
    auto *const b = Add(Root(), new Recorder, 2, {0, 0, 10, 10});
    cGZWinMgrW32 &windows = Windows();
    windows.PostWinMessage(a, 0x1000, 1, 2, 3);
    windows.PostWinMessage(b, 0x1001, 0, 0, 0);
    windows.PostWinMessage(a, 0x1002, 0, 0, 0);
    t.Equal("not yet", a->TakeIds(), "");
    windows.DispatchPostedMessages();
    t.Equal("a's, in order", a->TakeIds(), "1000 1002");
    t.Equal("b's", b->TakeIds(), "1001");
    windows.PostWinMessage(nullptr, 0x1003, 0, 0, 0);
    windows.DispatchPostedMessages();
    t.Equal("to every window", a->TakeIds() + "/" + b->TakeIds(), "1003/1003");
    windows.PostWinMessage(b, 0x1004, 0, 0, 0);
    windows.DestroyWindow(b);
    windows.DispatchPostedMessages();
    t.Equal("to a window that is gone", a->TakeIds(), "");
    t.True("sent at once", windows.SendWinMessage(a, WindowMessage::kCommand, 0, 0, 0) == false);
    t.Equal("a heard it", a->TakeIds(), "3");
}

void DestroyedLater(Test &t)
{
    cGZWin *const a = AddWindow(Root(), 1, {0, 0, 10, 10});
    cGZWin *const child = AddWindow(*a, 2, {0, 0, 10, 10});
    AddWindow(Root(), 3, {0, 0, 10, 10});
    cGZWinMgrW32 &windows = Windows();
    t.Equal("one deferral", windows.BeginDeferDestroy(), 1);
    t.Equal("inside another", windows.BeginDeferDestroy(), 2);
    t.True("destroy", windows.DestroyWindow(a));
    t.True("waits", windows.IsDestroyDeferred(a));
    t.True("its child too", windows.IsDestroyDeferred(child));
    t.Equal("still there", ChildIds(Root()), "3 1");
    t.Equal("the inner end", windows.EndDeferDestroy(), 1);
    t.Equal("still there after it", ChildIds(Root()), "3 1");
    t.Equal("the outer end", windows.EndDeferDestroy(), 0);
    t.Equal("gone", ChildIds(Root()), "3");
    t.Equal("one end too many", windows.EndDeferDestroy(), 0);
}

void AModalWindowKeepsTheMouse(Test &t)
{
    auto *const other = Add(Root(), new Recorder, 1, {0, 0, 50, 50});
    auto *const modal = Add(Root(), new Recorder, 2, {100, 100, 200, 200});
    cGZWinMgrW32 &windows = Windows();
    t.Equal("none", windows.IsModal(), false);
    // As DoModal sets it for its loop, which waits for the system's messages.
    windows.mModal.Assign(modal);
    ++windows.mModalDepth;
    t.True("modal", windows.IsModal());
    t.Equal("a press elsewhere", Mouse(kDown, 10, 10), false);
    t.Equal("is not heard", other->TakeIds().find('7'), std::string::npos);
    Mouse(kDown, 150, 150);
    t.Equal("one in it is", modal->TakeIds(), "11 13 7");
    windows.mModal.Assign(nullptr);
    --windows.mModalDepth;
    Mouse(kDown, 10, 10);
    t.Equal("heard again", other->TakeIds().find('7') != std::string::npos, true);
}

void TimerWindowsTick(Test &t)
{
    auto *const a = Add(Root(), new Recorder, 1, {0, 0, 10, 10});
    cGZWinMgrW32 &windows = Windows();
    windows.SendTimerMessages();
    t.Equal("no timer", a->TakeIds(), "");
    a->SetFlag(cGZWin::kFlagTimerWindow, 1);
    windows.SendTimerMessages();
    windows.SendTimerMessages();
    t.Equal("two ticks", a->TakeIds(), "1c 1c");
    a->SetFlag(cGZWin::kFlagTimerWindow, 0);
    windows.SendTimerMessages();
    t.Equal("no more", a->TakeIds(), "");
}

// The helpers' "enabled" is a button that is on.
void ChildrenByListOfIds(Test &t)
{
    cGZWin *const panel = AddWindow(Root(), 1, {0, 0, 100, 100});
    cGZWinBtn *pages[4];
    for (uint32_t i = 0; i < 4; ++i) pages[i] = Add(*panel, new cGZWinBtn, 10 + i, {0, 0, 10, 10});
    const auto on = [&] {
        std::string flags;
        for (cGZWinBtn *page : pages) flags += page->IsOn() ? '1' : '0';
        return flags;
    };
    GZWinEnableOnlyInRange(Arg(panel), 10, 4, 12);
    t.Equal("only 12", on(), "0010");
    const uint32_t ids[] = {10, 13};
    GZWinEnableOnlyFromList(Arg(panel), ids, 2, 13);
    t.Equal("13 of 10 and 13", on(), "0011");

    pages[0]->mFlags |= cGZWin::kFlagFades;
    GZWinHideQuiet(Arg(pages[0]));
    t.Equal("hidden at once", pages[0]->IsVisible(), false);
    t.True("still fades", pages[0]->IsFlagSet(cGZWin::kFlagFades));
    GZWinShowQuiet(Arg(pages[0]));
    t.True("shown at once", pages[0]->IsVisible());
    pages[0]->mFlags &= ~cGZWin::kFlagFades;
}

// The tooltip manager: a tooltip appears a tick after it is asked for, goes two ticks later, and is placed by its anchor.
void TooltipsWait(Test &t)
{
    auto *const tips = new cGZWinToolTipMgr;
    tips->AddRef();
    t.True("started", tips->Init(As<cIGZFont>(Controls().GetFont(cGZWinCtrlMgr::kDefaultFont)), 3, 2));
    cIGZWin *const tip = Win(Root().GetChildWindowFromID(cGZWinToolTipMgr::kToolTipWindowId));
    if (!tip) return t.Fail("no tooltip window");
    const auto send = [&](uint32_t id, void *data) {
        cGZMessage message{id, 0, 0, 0};
        message.mData1Ptr = data;
        tips->DoMessage(&message);
        Windows().DispatchPostedMessages();
    };
    const auto tick = [&] { send(cGZWinToolTipMgr::kMsgTimerTick, nullptr); };
    const auto show = [&](GZWinTooltipRequest &request) { send(cGZWinToolTipMgr::kMsgShow, &request); };

    cRZString text("Short\na longer one");
    GZWinTooltipRequest request;
    request.text = &text;
    const cGZRect anchor = {200, 200, 240, 220};
    request.area[0] = anchor.left, request.area[1] = anchor.top;
    request.area[2] = anchor.right, request.area[3] = anchor.bottom;
    request.flags = 0;
    show(request);
    t.Equal("the first request", request.id, 1u);
    t.Equal("waits", tip->IsVisible(), false);
    tick();
    t.True("shown after a tick", tip->IsVisible());
    t.Equal("below the anchor, around both lines", AreaOf(tip), "169,222 102x28");
    tick();
    t.True("still shown", tip->IsVisible());
    tick();
    t.Equal("gone after the third", tip->IsVisible(), false);

    request.flags = 1 | cGZWinToolTip::kPlaceAboveCenter;
    show(request);
    t.True("shown at once", tip->IsVisible());
    t.Equal("above", AreaOf(tip), "169,170 102x28");
    uint32_t other = request.id + 1;
    send(cGZWinToolTipMgr::kMsgHide, reinterpret_cast<void *>(static_cast<uintptr_t>(other)));
    t.True("another one's end", tip->IsVisible());
    send(cGZWinToolTipMgr::kMsgHide, reinterpret_cast<void *>(static_cast<uintptr_t>(request.id)));
    t.Equal("its own", tip->IsVisible(), false);

    request.area[0] = 1000, request.area[2] = 1020;
    request.area[1] = 750, request.area[3] = 760;
    request.flags = 2;
    show(request);
    t.Equal("kept on the screen", AreaOf(tip), "920,738 102x28");
    for (int i = 0; i < 2; ++i) tick();
    t.True("shown for two ticks", tip->IsVisible());
    send(cGZWinToolTipMgr::kMsgHideAll, nullptr);
    t.Equal("all hidden", tip->IsVisible(), false);

    tips->Shutdown();
    tips->Release();
    t.Equal("no window left", IdOf(Root().GetChildWindowFromID(cGZWinToolTipMgr::kToolTipWindowId)), "none");
}

} // namespace

Area ManagerTests()
{
    return {"window manager",
            {{"windows are registered", WindowsAreRegistered},
             {"focus", FocusMoves},
             {"capture", CaptureTakesTheMouse},
             {"the mouse goes to the front window", MouseGoesToTheFrontWindow},
             {"mouse coordinates are the window's own", MouseCoordinatesAreTheWindows},
             {"keys go to the focus", KeysGoToTheFocus},
             {"posted messages wait", PostedMessagesWait},
             {"windows destroyed later", DestroyedLater},
             {"a modal window keeps the mouse", AModalWindowKeepsTheMouse},
             {"timer windows tick", TimerWindowsTick},
             {"tooltips wait", TooltipsWait},
             {"buttons on by id, windows hidden at once", ChildrenByListOfIds}}};
}

} // namespace golden
