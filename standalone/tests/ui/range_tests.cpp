// The controls with a value in a range: scrollbar (cGZWinScrollbar2), slider (cGZWinSlider), spinner (cGZWinSpinner).
#include "runtime.h"

#include "ui/cGZWinScrollbar2.h"
#include "ui/cGZWinSlider.h"
#include "ui/cGZWinSpinner.h"

namespace golden {

using namespace ui;

namespace {

// At 0,0, so that points are the same in it and on the screen.
Recorder *AddPanel() { return Add(Root(), new Recorder, 900, {0, 0, 600, 600}); }

// A horizontal scrollbar at the top, 236 wide: two arrows of 18 pixels and a track of 200 for 0 to 100, 20 at a time.
cGZWinScrollbar2 *AddScrollbar(Recorder *panel)
{
    auto *const bar = Add(*panel, new cGZWinScrollbar2, 5, {0, 0, 236, 18});
    bar->SetVertical(0);
    bar->SetArea(0, 0, 236, 18);
    bar->SetMinValue(0, false);
    bar->SetMaxValue(100, false);
    bar->SetVisibleRange(20, false);
    bar->SetIncrement(3);
    bar->SetPageOverlap(5);
    bar->SetValue(0, false);
    panel->TakeNotes();
    return bar;
}

void ScrollbarValues(Test &t)
{
    Recorder *const panel = AddPanel();
    cGZWinScrollbar2 *const bar = AddScrollbar(panel);
    bar->SetValue(30, true);
    t.Equal("30", bar->Value(), 30);
    t.Equal("told", panel->TakeNotes(), "scrolled(5,30)");
    bar->SetValue(30, true);
    t.Equal("the same value is not told", panel->TakeNotes(), "");
    bar->SetValue(95, true);
    t.Equal("the last page starts at 80", bar->Value(), 80);
    bar->SetValue(-4, false);
    t.Equal("not below the range", bar->Value(), 0);
    t.Equal("told only when asked to", panel->TakeNotes(), "scrolled(5,80)");

    bar->SetValue(50, false);
    bar->SetMaxValue(60, false);
    t.Equal("a shorter range moves it", bar->Value(), 40);
    bar->SetMinValue(45, false);
    t.Equal("a page larger than the range", bar->Value(), 45);
    bar->SetVisibleRange(-3, false);
    int32_t page = -1;
    bar->GetVisibleRange(&page);
    t.Equal("no negative page", page, 0);
}

void ScrollbarByMouse(Test &t)
{
    Recorder *const panel = AddPanel();
    cGZWinScrollbar2 *const bar = AddScrollbar(panel);
    Click(230, 9);
    t.Equal("forward arrow", bar->Value(), 3);
    t.Equal("told", panel->TakeNotes(), "scrolled(5,3) scroll-released(5,3)");
    Click(200, 9);
    t.Equal("a page forward, less the overlap", bar->Value(), 18);
    Click(5, 9);
    t.Equal("back arrow", bar->Value(), 15);
    Click(20, 9);
    t.Equal("a page back", bar->Value(), 0);
    panel->TakeNotes();

    // The thumb is a fifth of the track: 40 pixels, with 160 to move in for 80 values.
    t.Equal("on the thumb", static_cast<int>(bar->HitTest(18, 9)), static_cast<int>(cGZWinScrollbar2::kThumb));
    t.Equal("its last pixel", static_cast<int>(bar->HitTest(57, 9)), static_cast<int>(cGZWinScrollbar2::kThumb));
    t.Equal("behind it", static_cast<int>(bar->HitTest(58, 9)), static_cast<int>(cGZWinScrollbar2::kPageForward));
    Mouse(WindowMessage::kMouseDown, 30, 9);
    Mouse(WindowMessage::kMouseMove, 110, 9);
    t.Equal("dragged half way", bar->Value(), 40);
    Mouse(WindowMessage::kMouseMove, 590, 9);
    t.Equal("dragged past the end", bar->Value(), 80);
    Mouse(WindowMessage::kMouseUp, 590, 9);
    t.Equal("told", panel->TakeNotes(), "scrolled(5,40) scrolled(5,80) scroll-released(5,80)");
}

void SliderValues(Test &t)
{
    Recorder *const panel = AddPanel();
    auto *const slider = Add(*panel, new cGZWinSlider, 6, {0, 100, 32, 196});
    t.Equal("from", slider->GetMin(), 0);
    t.Equal("to", slider->GetMax(), 32);
    slider->SetMax(110);
    slider->SetMin(10);
    panel->TakeNotes();
    t.True("set", slider->SetValue(60));
    t.Equal("60", slider->GetValue(), 60);
    t.Equal("told", panel->TakeNotes(), "slid(6,0)");
    t.Equal("the same again", slider->SetValue(60), false);
    t.Equal("not told", panel->TakeNotes(), "");
    slider->SetValue(500);
    t.Equal("not above", slider->GetValue(), 110);
    slider->SetValue(-500);
    t.Equal("not below", slider->GetValue(), 10);
    int32_t wrong = 0;
    for (int32_t value = 10; value <= 110; ++value) {
        slider->SetValue(value);
        wrong += slider->GetValue() != value;
    }
    t.Equal("every value is kept", wrong, 0);
}

void SliderByMouse(Test &t)
{
    Recorder *const panel = AddPanel();
    // 200 wide and 20 high: the thumb is a square of 20 pixels, and its left edge moves over 180.
    auto *const slider = Add(*panel, new cGZWinSlider, 6, {0, 0, 200, 20});
    slider->SetDirection(cGZWinSlider::kHorizontal);
    slider->SetArea(0, 0, 200, 20);
    slider->SetMin(0);
    slider->SetMax(180);
    panel->TakeNotes();
    Mouse(WindowMessage::kMouseDown, 100, 10);
    t.Equal("half way", slider->GetValue(), 90);
    t.True("holds the mouse", slider->HasCapture());
    Mouse(WindowMessage::kMouseMove, 60, 300);
    t.Equal("dragged", slider->GetValue(), 50);
    Mouse(WindowMessage::kMouseMove, 400, 10);
    t.Equal("past the end", slider->GetValue(), 180);
    Mouse(WindowMessage::kMouseUp, 0, 10);
    t.Equal("released before the start", slider->GetValue(), 0);
    t.Equal("told", panel->TakeNotes(), "slid(6,0) slid(6,0) slid(6,0) slid(6,0) slide-released(6,0)");
    Mouse(WindowMessage::kMouseMove, 100, 10);
    t.Equal("let go", slider->GetValue(), 0);
}

void SpinnerValues(Test &t)
{
    Recorder *const panel = AddPanel();
    auto *const spinner = Add(*panel, new cGZWinSpinner, 8, {0, 0, 40, 20});
    t.True("range", spinner->SetRange(-10, 10));
    t.True("step", spinner->SetStepSize(4));
    int32_t low = 0, high = 0, step = 0;
    spinner->GetRange(&low, &high);
    spinner->GetStepSize(&step);
    t.Equal("low", low, -10);
    t.Equal("high", high, 10);
    t.Equal("by", step, 4);
    panel->TakeNotes();
    spinner->SetValue(7);
    t.Equal("7", spinner->GetValue(), 7);
    t.Equal("told", panel->TakeNotes(), "spun(7,0)");
    spinner->SetValue(11);
    t.Equal("not above", spinner->GetValue(), 10);
    spinner->SetValue(-99);
    t.Equal("not below", spinner->GetValue(), -10);
}

} // namespace

Area RangeTests()
{
    return {"scrollbars, sliders and spinners",
            {{"scrollbar values", ScrollbarValues},
             {"scrollbar by mouse", ScrollbarByMouse},
             {"slider values", SliderValues},
             {"slider by mouse", SliderByMouse},
             {"spinner values", SpinnerValues}}};
}

} // namespace golden
