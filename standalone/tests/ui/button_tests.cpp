// Buttons (cGZWinBtn), the option group that keeps one of its buttons on (cGZWinOptGrp), and labels (cGZWinText).
#include "runtime.h"

#include "ui/cGZWinBtn.h"
#include "ui/cGZWinOptGrp.h"
#include "ui/cGZWinText.h"

namespace golden {

using namespace ui;

namespace {

constexpr uint32_t kSpace = 0x20;

// A panel at 100,100 that hears its controls' notifications.
Recorder *AddPanel() { return Add(Root(), new Recorder, 900, {100, 100, 500, 500}); }

// A click of the left mouse button turns a button on or off and says so; the panels treat it as a plain click.
void LeftClicks(Test &t)
{
    Recorder *const panel = AddPanel();
    auto *const button = Add(*panel, new cGZWinBtn, 7, {10, 10, 60, 30});
    static_cast<cIGZWinBtn *>(button)->SetStyle(cIGZWinBtn::kStyleTracking, 1);
    t.Equal("off", button->IsOn(), false);
    panel->TakeNotes();
    Click(120, 120);
    t.Equal("on", panel->TakeNotes(), "toggled(7,1)");
    t.True("is on", button->IsOn());
    t.Equal("the capture is released", IdOf(Windows().GetCapture()), "none");
    Click(120, 120);
    t.Equal("off again", panel->TakeNotes(), "toggled(7,0)");

    Mouse(WindowMessage::kMouseDown, 120, 120);
    t.Equal("held by the button", IdOf(Windows().GetCapture()), "7");
    t.True("pressed", button->IsStyleSet(cIGZWinBtn::kStylePressed));
    Mouse(WindowMessage::kMouseMove, 300, 300);
    t.Equal("not pressed when the mouse leaves it", button->IsStyleSet(cIGZWinBtn::kStylePressed), false);
    Mouse(WindowMessage::kMouseMove, 120, 120);
    t.True("pressed when it is back", button->IsStyleSet(cIGZWinBtn::kStylePressed));
    Mouse(WindowMessage::kMouseMove, 300, 300);
    Mouse(WindowMessage::kMouseUp, 300, 300);
    Windows().DispatchPostedMessages();
    t.Equal("released outside", panel->TakeNotes(), "");

    static_cast<cIGZWinBtn *>(button)->SetStyle(cIGZWinBtn::kStyleToggleOnPress, 1);
    Mouse(WindowMessage::kMouseDown, 120, 120);
    Windows().DispatchPostedMessages();
    t.Equal("on the press", panel->TakeNotes(), "toggled(7,1)");
    Mouse(WindowMessage::kMouseUp, 120, 120);
    Windows().DispatchPostedMessages();
    t.Equal("not again on the release", panel->TakeNotes(), "");

    button->SetFlag(cGZWin::kFlagEnabled, 0);
    Click(120, 120);
    t.Equal("disabled", panel->TakeNotes(), "");
}

// The right mouse button turns only a button of that style on or off; it clicks any other.
void RightClicks(Test &t)
{
    Recorder *const panel = AddPanel();
    auto *const button = Add(*panel, new cGZWinBtn, 7, {10, 10, 60, 30});
    const auto click = [&] {
        Mouse(WindowMessage::kMouseDownR, 120, 120);
        Mouse(WindowMessage::kMouseUpR, 120, 120);
        Windows().DispatchPostedMessages();
        return panel->TakeNotes();
    };
    t.Equal("a click", click(), "clicked(7,0)");
    t.Equal("still off", button->IsOn(), false);
    static_cast<cIGZWinBtn *>(button)->SetStyle(cIGZWinBtn::kStyleToggles, 1);
    t.Equal("on", click(), "toggled(7,1)");
    t.True("is on", button->IsOn());
    t.Equal("off", click(), "toggled(7,0)");

    button->SetOn();
    t.True("set on", button->IsOn());
    button->SetOnState(0);
    t.Equal("set off", button->IsOn(), false);
    Windows().DispatchPostedMessages();
    t.Equal("set by the program: not told", panel->TakeNotes(), "");
}

void ButtonsByKey(Test &t)
{
    Recorder *const panel = AddPanel();
    auto *const button = Add(*panel, new cGZWinBtn, 7, {10, 10, 60, 30});
    button->TakeFocus();
    Windows().DispatchPostedMessages();
    panel->TakeNotes();
    Key(WindowMessage::kKeyDown, kSpace);
    t.True("pressed by the space bar", button->IsStyleSet(cIGZWinBtn::kStylePressed));
    Key(WindowMessage::kKeyUp, kSpace);
    Windows().DispatchPostedMessages();
    t.Equal("released as the left mouse button", panel->TakeNotes(), "toggled(7,1)");
    panel->TakeIds();
    Key(WindowMessage::kKeyDown, 'Q');
    t.True("another key goes to the panel", panel->TakeIds().find('5') != std::string::npos);
    Key(WindowMessage::kKeyUp, 'Q');
}

void ButtonSettings(Test &t)
{
    auto *const button = Add(Root(), new cGZWinBtn, 7, {0, 0, 60, 30});
    const cRZString caption("Accept"), tip("Keeps it");
    static_cast<cIGZWinBtn *>(button)->SetCaption(&caption);
    t.Equal("caption", Text(*button->GetButtonCaption()), "Accept");
    t.Equal("the window's too", Text(*button->GetCaption()), "Accept");
    button->SetTooltip(&tip);
    cRZString held;
    t.True("tooltip", button->GetTooltip(&held));
    t.Equal("its text", Text(held), "Keeps it");
    button->ClearTooltip();
    button->GetTooltip(&held);
    t.Equal("no tooltip", Text(held), "");

    uint32_t left = 0, top = 0, right = 0, bottom = 0;
    static_cast<cIGZWinBtn *>(button)->SetMargins(1, 2, 3, 4);
    button->GetMargins(&left, &top, &right, &bottom);
    t.Equal("margins", left * 1000 + top * 100 + right * 10 + bottom, 1234u);
    t.True("alignment", static_cast<cIGZWinBtn *>(button)->SetAlignment(2));
    uint32_t alignment = 0;
    static_cast<cIGZWinBtn *>(button)->GetAlignment(&alignment);
    t.Equal("to the right", alignment, 2u);
    t.Equal("renamed", button->SetButtonID(9), 9u);
    t.Equal("the window's id", button->GetID(), 9u);
    uint32_t colour = 0;
    t.Equal("a colour not set", static_cast<cIGZWinBtn *>(button)->GetColorRGB(0, &colour), false);
}

std::string OnOptions(cGZWinOptGrp &group, std::initializer_list<int32_t> ids)
{
    std::string on;
    for (const int32_t id : ids) {
        cIGZWin *const window = Win(group.GetChildWindowFromID(static_cast<uint32_t>(id)));
        void *face = nullptr;
        if (!window || !window->QueryInterface(cIGZWinBtn::kIID, &face)) return "no button " + std::to_string(id);
        auto *const button = static_cast<cIGZWinBtn *>(face);
        if (button->IsOn()) on += std::to_string(id) + " ";
        button->Release();
    }
    return on;
}

void OptionGroups(Test &t)
{
    Recorder *const panel = AddPanel();
    auto *const group = Add(*panel, new cGZWinOptGrp, 40, {0, 0, 200, 200});
    const cRZString red("Red"), green("Green"), blue("Blue");
    t.True("red", group->AddOption(1, &red, 0, nullptr, nullptr));
    t.True("green", group->AddOption(2, &green, 0, nullptr, nullptr));
    t.True("blue", group->AddOption(3, &blue, 0, nullptr, nullptr));
    t.Equal("an id twice", group->AddOption(2, &blue, 0, nullptr, nullptr), false);
    t.Equal("no id", group->AddOption(0, &blue, 0, nullptr, nullptr), false);
    // A new group has the size of no options; the buttons go below each other when there is room.
    const auto areas = [&] {
        std::string text;
        for (const uint32_t id : {1u, 2u, 3u}) text += AreaOf(Win(group->GetChildWindowFromID(id))) + " ";
        return text;
    };
    t.Equal("beside each other", areas(), "8,24 44x16 56,24 60x16 120,24 52x16 ");
    group->SetArea(0, 0, 200, 200);
    t.Equal("below each other", areas(), "4,24 44x16 4,40 60x16 4,56 52x16 ");
    Windows().DispatchPostedMessages();
    panel->TakeNotes();

    group->SetInitialSelection(2);
    Windows().DispatchPostedMessages();
    t.Equal("green", OnOptions(*group, {1, 2, 3}), "2 ");
    t.Equal("selection", group->GetInitialSelection(), 2);
    t.Equal("told", panel->TakeNotes(), "option-selected(40,2)");

    // A press on the first button turns the second off.
    const int32_t *const area = group->GetChildWindowFromID(1) ? Win(group->GetChildWindowFromID(1))->GetScreenAreaPtr()
                                                                : nullptr;
    if (!area) return t.Fail("no button for the first option");
    Click((area[0] + area[2]) / 2, (area[1] + area[3]) / 2);
    Windows().DispatchPostedMessages();
    t.Equal("red", OnOptions(*group, {1, 2, 3}), "1 ");
    t.Equal("selected by the mouse", group->GetInitialSelection(), 1);
    t.Equal("told again", panel->TakeNotes(), "option-selected(40,1)");

    t.True("removed", group->RemoveOption(3));
    t.Equal("its button is gone", IdOf(group->GetChildWindowFromID(3)), "none");
    t.Equal("removed twice", group->RemoveOption(3), false);
}

void Labels(Test &t)
{
    auto *const label = Add(Root(), new cGZWinText, 5, {20, 20, 30, 30});
    cIGZWinText *const face = label;
    const cRZString caption("Twelve chars");
    face->SetCaption(&caption);
    t.Equal("caption", Text(*label->GetCaption()), "Twelve chars");
    face->SetMargins(0, 0);
    t.True("sized", face->SizeToText(true, false));
    t.Equal("around the text", AreaOf(label), "20,20 96x12");
    face->SetMargins(3, 2);
    face->SizeToText(true, false);
    t.Equal("and its margins", AreaOf(label), "20,20 102x16");
    int8_t x = 0, y = 0;
    face->GetMargins(&x, &y);
    t.Equal("margins", x * 10 + y, 32);

    t.Equal("a label takes no focus", label->IsFlagSet(cGZWin::kFlagCanFocus), false);
    t.True("aligned", face->SetAlignment(cIGZWinText::kAlignCenter));
    t.Equal("no such alignment", face->SetAlignment(cIGZWinText::kAlignMax + 1), false);
    uint32_t alignment = 0;
    face->GetAlignment(&alignment);
    t.Equal("the alignment stays", alignment, cIGZWinText::kAlignCenter);
    t.True("filled", face->SetFill(true) && face->IsFilled());

    uint32_t rgb = 0;
    t.True("coloured", face->SetColorRGB(0, 0x102030));
    t.True("its colour", face->GetColorRGB(0, &rgb));
    t.Equal("rgb", Hex(rgb & 0xffffff), "0x00102030");
    t.Equal("no third colour", face->SetColorRGB(2, 0), false);
}

} // namespace

Area ButtonTests()
{
    return {"buttons and labels",
            {{"left clicks", LeftClicks},
             {"right clicks", RightClicks},
             {"buttons by key", ButtonsByKey},
             {"button settings", ButtonSettings},
             {"option groups", OptionGroups},
             {"labels", Labels}}};
}

} // namespace golden
