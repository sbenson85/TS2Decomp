// The window tree (cGZWin): children and their order, ids, areas and coordinates, anchors, placing, and hits.
#include "runtime.h"

namespace golden {

using namespace ui;

namespace {

void ChildrenGoInFront(Test &t)
{
    cGZWin *const parent = AddWindow(Root(), 1, {0, 0, 100, 100});
    cGZWin *const a = AddWindow(*parent, 10, {0, 0, 10, 10});
    cGZWin *const b = AddWindow(*parent, 11, {0, 0, 10, 10});
    AddWindow(*parent, 12, {0, 0, 10, 10});
    t.Equal("order", ChildIds(*parent), "12 11 10");
    t.Equal("count", parent->GetChildCount(), 3u);
    t.Equal("parent", IdOf(a->GetParent()), "1");
    t.True("active", a->IsFlagSet(cGZWin::kFlagActivated));
    t.Equal("a child twice", parent->InsertChild(Arg(b)), false);
    t.Equal("order after it", ChildIds(*parent), "12 11 10");
}

void RemovedAndMovedChildren(Test &t)
{
    cGZWin *const left = AddWindow(Root(), 1, {0, 0, 100, 100});
    cGZWin *const right = AddWindow(Root(), 2, {100, 0, 200, 100});
    cGZWin *const a = AddWindow(*left, 10, {5, 5, 15, 15});
    AddWindow(*left, 11, {0, 0, 10, 10});

    a->AddRef(); // the old parent gives up its reference before the new one takes another
    t.True("inserted elsewhere", right->InsertChild(Arg(a)));
    t.Equal("left", ChildIds(*left), "11");
    t.Equal("right", ChildIds(*right), "10");
    t.Equal("on the screen", ScreenAreaOf(a), "105,5 10x10");

    t.True("removed", right->RemoveChild(Arg(a)));
    t.Equal("right after it", ChildIds(*right), "");
    t.Equal("no parent", IdOf(a->GetParent()), "none");
    t.Equal("removed twice", right->RemoveChild(Arg(a)), false);
    t.True("back", left->InsertChild(Arg(a)));
    a->Release();
    t.Equal("left at the end", ChildIds(*left), "10 11");
}

void OrderOfChildren(Test &t)
{
    cGZWin *const parent = AddWindow(Root(), 1, {0, 0, 100, 100});
    cGZWin *window[5] = {};
    for (uint32_t id = 1; id <= 4; ++id) window[id] = AddWindow(*parent, id, {0, 0, 10, 10});
    t.Equal("start", ChildIds(*parent), "4 3 2 1");

    t.True("to the front", window[2]->BringToFront());
    t.Equal("2 to the front", ChildIds(*parent), "2 4 3 1");
    t.True("to the end", window[4]->MoveToEnd());
    t.Equal("4 to the end", ChildIds(*parent), "2 3 1 4");
    t.True("toward the start", parent->MoveChildTowardStart(Arg(window[1])));
    t.Equal("1 one forward", ChildIds(*parent), "2 1 3 4");
    t.True("toward the end", parent->MoveChildTowardEnd(Arg(window[2])));
    t.Equal("2 one back", ChildIds(*parent), "1 2 3 4");
    t.True("before a sibling", window[4]->MoveNextTo(Arg(window[2]), true));
    t.Equal("4 before 2", ChildIds(*parent), "1 4 2 3");
    t.True("after a sibling", window[1]->MoveNextTo(Arg(window[2]), false));
    t.Equal("1 after 2", ChildIds(*parent), "4 2 1 3");
    t.True("by id", parent->BringChildToFrontByID(3));
    t.Equal("3 to the front", ChildIds(*parent), "3 4 2 1");

    window[1]->SetFlag(cGZWin::kFlagRaisable, 0);
    t.Equal("one that is not raised", window[1]->BringToFront(), false);
    t.Equal("stays", ChildIds(*parent), "3 4 2 1");
}

struct IdRange : cIGZWin::WindowFilter {
    uint32_t first, last;
    IdRange(uint32_t from, uint32_t to) : first(from), last(to) {}
    bool Matches(ifaces::cIGZWin *window) override { return window->GetID() >= first && window->GetID() <= last; }
};

void FindingWindows(Test &t)
{
    cGZWin *const top = AddWindow(Root(), 1, {0, 0, 100, 100});
    cGZWin *const middle = AddWindow(*top, 20, {0, 0, 50, 50});
    cGZWin *const deep = AddWindow(*middle, 30, {0, 0, 20, 20});
    AddWindow(*top, 21, {50, 0, 100, 50});
    AddWindow(*middle, 21, {20, 0, 40, 20});

    t.Equal("child 20", IdOf(top->GetChildWindowFromID(20)), "20");
    t.Equal("30 is no child", IdOf(top->GetChildWindowFromID(30)), "none");
    t.True("30 is below", top->GetChildWindowFromIDRecursive(30) == Arg(deep));
    t.True("has 21", top->HasChildWithID(21));
    t.Equal("children 21", top->CountChildrenWithID(21), 1u);
    t.Equal("all 21", top->CountWithIDInTree(21), 2u);
    t.Equal("descendants", top->GetDescendantCount(), 4u);
    t.True("ancestor", top->IsAncestorOf(Arg(deep)));
    t.True("descendant", deep->IsDescendantOf(Arg(top)));
    t.Equal("not of itself", deep->IsDescendantOf(Arg(deep)), false);

    IdRange twenties(20, 29), thirties(30, 39);
    t.Equal("children in the twenties", top->CountChildrenMatching(&twenties), 2u);
    t.Equal("all in the twenties", top->CountMatchingInTree(&twenties), 3u);
    t.Equal("first in the twenties", IdOf(top->FindChild(&twenties)), "21");
    t.Equal("no child in the thirties", IdOf(top->FindChild(&thirties)), "none");
    t.Equal("below in the thirties", IdOf(top->FindInTree(&thirties)), "30");
}

void AreasAndSizes(Test &t)
{
    cGZWin *const window = AddWindow(Root(), 1, {10, 20, 110, 70});
    t.Equal("area", AreaOf(window), "10,20 100x50");
    window->MoveTo(5, 6);
    t.Equal("moved to", AreaOf(window), "5,6 100x50");
    window->MoveBy(-10, 4);
    t.Equal("moved by", AreaOf(window), "-5,10 100x50");
    window->SetSize(30, 40);
    t.Equal("sized", AreaOf(window), "-5,10 30x40");
    window->SetWidth(7);
    window->SetHeight(8);
    t.Equal("width and height", AreaOf(window), "-5,10 7x8");
    window->SetArea(50, 50, 40, 20);
    t.Equal("less than nothing is nothing", AreaOf(window), "50,50 0x0");

    window->SetSize(31, 20);
    const cGZRect frame = {100, 100, 200, 200};
    window->CenterIn(&frame.left);
    t.Equal("centred", AreaOf(window), "134,140 31x20");
    window->CenterInOptional(nullptr);
    t.Equal("centred nowhere", AreaOf(window), "134,140 31x20");
}

void RectanglesKeptInside(Test &t)
{
    cGZWin *const window = AddWindow(Root(), 1, {300, 300, 400, 350});
    const auto fit = [&](cGZRect rect, int32_t margin) {
        const bool fits = window->FitRect(&rect.left, margin);
        return Text(rect) + (fits ? " fits" : " does not fit");
    };
    t.Equal("inside", fit({10, 10, 30, 30}, 2), "10,10 20x20 fits");
    t.Equal("past the right", fit({90, 10, 120, 30}, 2), "68,10 30x20 fits");
    t.Equal("past the bottom", fit({10, 40, 30, 60}, 5), "10,25 20x20 fits");
    t.Equal("past both", fit({95, 45, 105, 55}, 0), "90,40 10x10 fits");
    t.Equal("left of it, and the right edge stays", fit({-10, 5, 10, 15}, 3), "3,5 7x10 fits");
    t.Equal("too wide", fit({0, 0, 150, 10}, 0), "-50,0 150x10 does not fit");
}

void CoordinatesOnTheScreen(Test &t)
{
    cGZWin *const outer = AddWindow(Root(), 1, {100, 50, 400, 350});
    cGZWin *const inner = AddWindow(*outer, 2, {20, 30, 120, 130});
    cGZWin *const leaf = AddWindow(*inner, 3, {5, 6, 15, 16});
    cGZWin *const other = AddWindow(Root(), 4, {500, 500, 600, 600});

    t.Equal("leaf", ScreenAreaOf(leaf), "125,86 10x10");
    outer->MoveBy(10, -20);
    t.Equal("leaf when its grandparent moves", ScreenAreaOf(leaf), "135,66 10x10");
    t.Equal("its own area stays", AreaOf(leaf), "5,6 10x10");

    int32_t x = 1, y = 2;
    leaf->AddOffset(&x, &y);
    t.Equal("to the screen", Text({0, 0, x, y}), "0,0 136x68");
    leaf->ScreenToWindow(&x, &y);
    t.Equal("and back", Text({0, 0, x, y}), "0,0 1x2");
    t.True("to another window", leaf->ConvertPointTo(Arg(other), &x, &y));
    t.Equal("x there", x, 136 - 500);
    t.Equal("y there", y, 68 - 500);
    t.Equal("to no window", leaf->ConvertPointTo(nullptr, &x, &y), false);
}

void AnchorsFollowTheParent(Test &t)
{
    cGZWin *const parent = AddWindow(Root(), 1, {0, 0, 200, 100});
    const auto anchored = [&](uint32_t id, uint32_t flags) {
        cGZWin *const child = AddWindow(*parent, id, {10, 10, 60, 40});
        child->SetFlag(flags, 1);
        child->UpdateAnchors();
        return child;
    };
    cGZWin *const plain = anchored(10, 0);
    cGZWin *const right = anchored(11, cGZWin::kFlagAnchorRight);
    cGZWin *const bottom = anchored(12, cGZWin::kFlagAnchorBottom);
    cGZWin *const wide = anchored(13, cGZWin::kFlagStretchWidth);
    cGZWin *const both = anchored(14, cGZWin::kFlagStretchWidth | cGZWin::kFlagStretchHeight);

    parent->SetSize(260, 90);
    t.Equal("not anchored", AreaOf(plain), "10,10 50x30");
    t.Equal("to the right", AreaOf(right), "70,10 50x30");
    t.Equal("to the bottom", AreaOf(bottom), "10,0 50x30");
    t.Equal("as wide", AreaOf(wide), "10,10 110x30");
    t.Equal("as wide and high", AreaOf(both), "10,10 110x20");

    parent->SetSize(200, 100);
    t.Equal("to the right, back", AreaOf(right), "10,10 50x30");
    t.Equal("both, back", AreaOf(both), "10,10 50x30");
    parent->MoveBy(40, 40);
    t.Equal("a move changes nothing", AreaOf(right), "10,10 50x30");
}

// The bits of PlaceRelativeTo and GetAlignment (cGZWin.h).
constexpr uint32_t kTop = 1, kBottom = 2, kBelow = 4, kAbove = 8, kLeft = 0x10, kRight = 0x20, kRightOf = 0x40,
                   kLeftOf = 0x80, kCentred = 0x100;

void PlacingNextToAWindow(Test &t)
{
    cGZWin *const frame = AddWindow(Root(), 1, {1000, 1000, 1500, 1500}); // the areas below are inside it
    cGZWin *const other = AddWindow(*frame, 2, {100, 100, 200, 160});
    cGZWin *const window = AddWindow(*frame, 3, {0, 0, 30, 20});
    const auto place = [&](uint32_t placement, int32_t dx, int32_t dy) {
        window->SetArea(0, 0, 30, 20);
        window->PlaceRelativeTo(Arg(other), placement, dx, dy);
        return AreaOf(window);
    };
    t.Equal("top left", place(kTop | kLeft, 0, 0), "100,100 30x20");
    t.Equal("bottom right", place(kBottom | kRight, 0, 0), "170,140 30x20");
    t.Equal("below", place(kBelow, 0, 4), "0,164 30x20");
    t.Equal("above and left", place(kAbove | kLeft, 0, -1), "100,79 30x20");
    t.Equal("right of, level", place(kRightOf | kTop, 5, 0), "205,100 30x20");
    t.Equal("left of", place(kLeftOf, 0, 0), "70,0 30x20");
    t.Equal("both edges stretch", place(kTop | kBottom | kLeft | kRight, 0, 0), "100,100 100x60");
    t.Equal("centred", place(kCentred, 0, 0), "135,120 30x20");
    t.Equal("below, centred across", place(kBelow | kCentred, 0, 0), "135,160 30x20");

    t.Equal("alignment", window->GetAlignment(Arg(other)), kBelow | kCentred);
    t.True("aligned", window->IsAlignedWith(Arg(other), kBelow));
    t.Equal("not aligned", window->IsAlignedWith(Arg(other), kBelow | kLeft), false);
}

void FittingAroundTheChildren(Test &t)
{
    cGZWin *const window = AddWindow(Root(), 1, {100, 100, 150, 150});
    cGZWin *const a = AddWindow(*window, 2, {10, 10, 30, 30});
    cGZWin *const b = AddWindow(*window, 3, {-5, 20, 80, 40});
    window->FitToChildren(false, false);
    t.Equal("grown", AreaOf(window), "95,100 85x50");
    t.Equal("a stays on the screen", ScreenAreaOf(a), "110,110 20x20");
    t.Equal("b stays on the screen", ScreenAreaOf(b), "95,120 85x20");
    window->FitToChildren(false, true);
    t.Equal("shrunk", AreaOf(window), "95,110 85x30");
    t.Equal("a still", ScreenAreaOf(a), "110,110 20x20");
}

void WindowsUnderAPoint(Test &t)
{
    cGZWin *const panel = AddWindow(Root(), 1, {100, 100, 300, 300});
    AddWindow(*panel, 2, {10, 10, 110, 110});
    cGZWin *const front = AddWindow(*panel, 3, {50, 50, 150, 150});
    const auto at = [](int32_t x, int32_t y) { return IdOf(Root().FindVisibleWindowAt(x, y)); };
    const auto activeAt = [](int32_t x, int32_t y) { return IdOf(Root().FindActiveWindowAt(x, y)); };

    t.Equal("the panel", at(105, 105), "1");
    t.Equal("the back child", at(120, 120), "2");
    t.Equal("the front child where both are", at(160, 160), "3");
    t.Equal("right edge is outside", at(300, 200), "0");
    t.Equal("last pixel is inside", at(299, 299), "1");
    t.True("contains", front->ContainsScreenPoint(249, 249));
    t.Equal("does not contain", front->ContainsScreenPoint(250, 249), false);
    t.True("in the parent's coordinates", front->ContainsParentPoint(50, 50));

    front->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
    t.Equal("still visible", at(160, 160), "3");
    t.Equal("but passed over", activeAt(160, 160), "2");
    front->SetVisible(0);
    t.Equal("hidden", at(160, 160), "2");

    panel->SetFlag(cGZWin::kFlagChildrenOnly, 1);
    t.Equal("only the children take hits", at(105, 105), "0");
    t.Equal("a child still does", at(120, 120), "2");
}

void VisibleAndEnabled(Test &t)
{
    cGZWin *const outer = AddWindow(Root(), 1, {0, 0, 100, 100});
    cGZWin *const inner = AddWindow(*outer, 2, {0, 0, 50, 50});
    cGZWin *const leaf = AddWindow(*inner, 3, {0, 0, 20, 20});
    t.Equal("a new window's flags", Hex(leaf->mFlags & ~cGZWin::kFlagActivated), "0x00008903");
    t.True("seen", leaf->IsVisibleInTree());

    outer->SetVisible(0);
    t.Equal("outer", outer->IsVisible(), false);
    t.True("the leaf's own flag stays", leaf->IsVisible());
    t.Equal("but it is not seen", leaf->IsVisibleInTree(), false);
    outer->SetVisible(1);
    t.True("seen again", leaf->IsVisibleInTree());

    inner->SetFlag(cGZWin::kFlagEnabled, 0);
    t.Equal("disabled", inner->IsEnabled(), false);
    t.True("its child is not", leaf->IsEnabled());
    t.True("nor its parent", outer->IsEnabled());
}

void IdsCaptionsAndTags(Test &t)
{
    cGZWin *const window = AddWindow(Root(), 7, {0, 0, 10, 10});
    const cRZString caption("Synthetic");
    t.True("caption set", window->SetCaption(&caption));
    t.Equal("caption", Text(*window->GetCaption()), "Synthetic");
    window->SetID(0x80000001u);
    t.Equal("id", window->GetID(), 0x80000001u);
    window->SetKey(window->PackKey(3, 5));
    t.True("key", window->HasKey(3, 5));
    t.Equal("another key", window->HasKey(5, 3), false);
    t.True("found by its key", Root().FindChildWithKey(3, 5) == Arg(window));

    window->SetBackgroundColor(0x12, 0x34, 0x56);
    t.Equal("colour", Hex(window->GetBackgroundColorRaw()), "0x00123456");
    uint32_t first = 0, second = 0;
    window->GetDelays(&first, &second);
    t.Equal("first delay", first, 500u);
    t.Equal("second delay", second, 500u);
}

} // namespace

Area WindowTests()
{
    return {"windows",
            {{"children go in front", ChildrenGoInFront},
             {"children removed and moved to another window", RemovedAndMovedChildren},
             {"order of the children", OrderOfChildren},
             {"finding windows", FindingWindows},
             {"areas and sizes", AreasAndSizes},
             {"rectangles kept inside", RectanglesKeptInside},
             {"coordinates on the screen", CoordinatesOnTheScreen},
             {"anchors follow the parent", AnchorsFollowTheParent},
             {"placing next to a window", PlacingNextToAWindow},
             {"fitting around the children", FittingAroundTheChildren},
             {"windows under a point", WindowsUnderAPoint},
             {"visible and enabled", VisibleAndEnabled},
             {"ids, captions and tags", IdsCaptionsAndTags}}};
}

} // namespace golden
