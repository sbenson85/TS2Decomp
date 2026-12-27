// The list box (cGZWinListBox) and the tree view (cGZWinTreeView).
#include "runtime.h"

#include "ui/cGZWinListBox.h"
#include "ui/cGZWinTreeView.h"

namespace golden {

using namespace ui;

namespace {

Recorder *AddPanel() { return Add(Root(), new Recorder, 900, {0, 0, 600, 600}); }

constexpr int32_t kAtTheEnd = -2; // AddElement's position

// ---- the list box ----

// Four lines of 12 pixels high, with the gutter of a pixel above and below; the texts' data are 100, 101...
cGZWinListBox *AddList(Recorder *panel, std::initializer_list<const char *> texts)
{
    auto *const list = Add(*panel, new cGZWinListBox, 5, {0, 0, 200, 50});
    uint32_t data = 100;
    for (const char *text : texts) {
        const cRZString element(text);
        list->AddElement(&element, kAtTheEnd, data++);
    }
    panel->TakeNotes();
    return list;
}

std::string Elements(cGZWinListBox *list)
{
    std::string texts;
    for (int32_t i = 0; i < list->GetElementCount(); ++i) {
        cRZString text;
        uint32_t data = 0;
        list->GetElement(i, &text, &data);
        texts += Text(text) + ":" + std::to_string(data) + " ";
    }
    return texts;
}

void ListElements(Test &t)
{
    Recorder *const panel = AddPanel();
    cGZWinListBox *const list = AddList(panel, {"pear", "fig", "plum"});
    t.Equal("in order", Elements(list), "pear:100 fig:101 plum:102 ");
    const cRZString lime("lime"), quince("quince"), fig("fig");
    list->AddElement(&lime, 1, 7);
    t.Equal("lime second", Elements(list), "pear:100 lime:7 fig:101 plum:102 ");
    t.True("another text", list->SetElementText(&quince, 0));
    t.Equal("quince first", Elements(list), "quince:100 lime:7 fig:101 plum:102 ");
    int32_t index = -1;
    t.True("found", list->FindElement(&index, &fig));
    t.Equal("fig is third", index, 2);
    t.True("fig removed", list->RemoveElement(&fig));
    t.True("the first two removed", list->RemoveElements(0, 2));
    t.Equal("plum is left", Elements(list), "plum:102 ");
    list->ClearElements();
    t.Equal("none", list->GetElementCount(), 0);
}

void ListSelection(Test &t)
{
    Recorder *const panel = AddPanel();
    cGZWinListBox *const list = AddList(panel, {"a", "b", "c", "d"});
    list->SetInitialSelection(2, true);
    t.Equal("c", list->GetInitialSelection(), 2);
    t.Equal("told", panel->TakeNotes(), "list-selected(5,2)");
    t.Equal("its data", list->GetSelectedData(), 102u);
    t.True("the next", list->SelectNext());
    t.Equal("d", list->GetInitialSelection(), 3);
    t.Equal("none after it", list->SelectNext(), false);
    t.True("the one before", list->SelectPrevious());
    t.Equal("c again", list->GetInitialSelection(), 2);
    t.Equal("not told of those", panel->TakeNotes(), "");
    list->SetInitialSelection(50, false);
    t.Equal("past the end is the last", list->GetInitialSelection(), 3);
    t.True("by data", list->SelectByData(101, true));
    t.Equal("b", list->GetInitialSelection(), 1);
    t.True("by first letter", list->SelectByFirstChar('d'));
    t.Equal("d by its letter", list->GetInitialSelection(), 3);
    t.Equal("of the same case", list->SelectByFirstChar('A'), false);
    panel->TakeNotes();

    // An element put in or taken out before the selected one moves the selection with it.
    list->SetInitialSelection(1, false);
    const cRZString first("first");
    list->AddElement(&first, 0, 0);
    t.Equal("b is third", list->GetInitialSelection(), 2);
    list->RemoveElements(0, 1);
    t.Equal("b is second again", list->GetInitialSelection(), 1);
    t.Equal("its data stays", list->GetSelectedData(), 101u);
}

void ListScrolling(Test &t)
{
    Recorder *const panel = AddPanel();
    cGZWinListBox *const list = AddList(panel, {"0", "1", "2", "3"});
    t.Equal("line height", list->GetLineHeight(), 12);
    t.Equal("lines that fit", list->GetVisibleLineCount(), 4);
    int8_t vertical = -1, horizontal = -1;
    t.Equal("no scrollbar for four", IdOf(list->GetChildWindowFromID(cGZWinListBox::kVScrollId)), "none");
    for (const char *text : {"4", "5", "6", "7", "8", "9"}) {
        const cRZString element(text);
        list->AddElement(&element, kAtTheEnd, 0);
    }
    list->GetScrollbars(&vertical, &horizontal);
    t.True("one for ten", list->GetChildWindowFromID(cGZWinListBox::kVScrollId) != nullptr);
    t.Equal("vertical only", vertical * 10 + horizontal, 10);
    t.Equal("top", list->GetTopLine(), 0);
    list->SetInitialSelection(7, false);
    t.Equal("7 comes into view last", list->GetTopLine(), 4);
    t.True("7 is seen", list->IsLineVisible(7));
    t.Equal("3 is not", list->IsLineVisible(3), false);
    list->SetInitialSelection(2, false);
    t.Equal("2 comes into view first", list->GetTopLine(), 2);
    t.Equal("the line at a point", list->HitTestLine(5, 1 + 12 + 6, false), 3);
    list->ScrollToBottom();
    t.Equal("the last four", list->GetTopLine(), 6);
    list->ScrollToTop();
    t.Equal("the first four", list->GetTopLine(), 0);
    list->PageDown();
    t.Equal("a page down selects the line below the page", list->GetInitialSelection(), 7);
    t.Equal("and shows it", list->GetTopLine(), 4);
    list->SetLineOnTop(5);
    t.Equal("line on top", list->GetTopLine(), 5);
    list->RemoveElements(3, 7);
    t.Equal("no scrollbar for three", IdOf(list->GetChildWindowFromID(cGZWinListBox::kVScrollId)), "none");
    t.Equal("from the top", list->GetTopLine(), 0);
}

void ListByMouse(Test &t)
{
    Recorder *const panel = AddPanel();
    cGZWinListBox *const list = AddList(panel, {"a", "b", "c"});
    Click(20, 1 + 12 + 3);
    t.Equal("b", list->GetInitialSelection(), 1);
    t.Equal("told", panel->TakeNotes(), "list-selected(5,1)");
    Click(20, 1 + 24 + 3);
    t.Equal("c", list->GetInitialSelection(), 2);
    t.Equal("the mouse is let go", IdOf(Windows().GetCapture()), "none");
}

void ListSorting(Test &t)
{
    Recorder *const panel = AddPanel();
    cGZWinListBox *const list = AddList(panel, {"pear", "fig", "plum", "apple"});
    list->SetInitialSelection(1, false);
    t.Equal("not sorted", list->IsSorted(), false);
    list->SortStep1();
    t.True("sorted", list->IsSorted());
    t.Equal("by text, each with its data", Elements(list), "apple:103 fig:101 pear:100 plum:102 ");
    t.Equal("fig is still selected", list->GetInitialSelection(), 1);
}

// ---- the tree view ----

constexpr int32_t kFirst = -2, kLast = -3, kSorted = -4; // AddNode's positions

struct Tree {
    cGZWinTreeView *view;
    uint32_t fruit, apple, pear, tools, saw;

    explicit Tree(Recorder *panel) : view(Add(*panel, new cGZWinTreeView, 30, {0, 0, 200, 200}))
    {
        fruit = Node(0, kLast, "fruit", 1);
        apple = Node(fruit, kLast, "apple", 2);
        pear = Node(fruit, kLast, "pear", 3);
        tools = Node(0, kLast, "tools", 4);
        saw = Node(tools, kLast, "saw", 5);
        view->SetNodeExpanded(0, true);
        panel->TakeNotes();
    }
    uint32_t Node(uint32_t parent, int32_t position, const char *text, uint32_t data = 0)
    {
        const cRZString label(text);
        return view->AddNode(parent, position, &label, data);
    }
    // The texts of a node's children, in order.
    std::string Children(uint32_t node)
    {
        std::vector<uint32_t> ids(view->GetNodeChildCount(node));
        view->GetNodeChildren(node, ids.data());
        std::string texts;
        for (const uint32_t id : ids) texts += Text(*view->GetNodeText(id)) + " ";
        return texts;
    }
};

void TreeNodes(Test &t)
{
    Tree tree(AddPanel());
    t.Equal("top nodes", tree.Children(0), "fruit tools ");
    t.Equal("fruit", tree.Children(tree.fruit), "apple pear ");
    t.Equal("the pear's parent", tree.view->GetNodeParent(tree.pear), tree.fruit);
    t.Equal("the pear's data", tree.view->GetNodeData(tree.pear), 3u);

    tree.Node(tree.fruit, kFirst, "zucchini");
    t.Equal("first", tree.Children(tree.fruit), "zucchini apple pear ");
    tree.Node(tree.tools, kSorted, "axe");
    tree.Node(tree.tools, kSorted, "vice");
    tree.Node(tree.tools, kSorted, "pliers");
    t.Equal("sorted", tree.Children(tree.tools), "axe pliers saw vice ");
    tree.Node(tree.tools, static_cast<int32_t>(tree.saw), "rasp");
    t.Equal("before the saw", tree.Children(tree.tools), "axe pliers rasp saw vice ");

    tree.view->MoveNode(tree.apple, tree.tools, kLast);
    t.Equal("without the apple", tree.Children(tree.fruit), "zucchini pear ");
    t.Equal("the apple among the tools", tree.Children(tree.tools), "axe pliers rasp saw vice apple ");
    const cRZString cherry("cherry");
    t.True("another text", tree.view->SetNodeText(tree.pear, &cherry));
    t.Equal("the cherry", tree.Children(tree.fruit), "zucchini cherry ");

    t.True("tools removed", tree.view->RemoveNode(tree.tools));
    t.Equal("the fruit is left", tree.Children(0), "fruit ");
    t.Equal("the saw went with them", Text(*tree.view->GetNodeText(tree.saw)), "");
    t.Equal("removed twice", tree.view->RemoveNode(tree.tools), false);
    t.Equal("a node of no parent", tree.Node(12345, kLast, "lost"), 0xffffffffu);
}

void TreeExpanding(Test &t)
{
    Recorder *const panel = AddPanel();
    Tree tree(panel);
    t.Equal("fruit is closed", tree.view->IsNodeExpanded(tree.fruit) != 0, false);
    t.Equal("the pear is not seen", tree.view->IsNodeVisible(tree.pear), false);
    t.True("the fruit is", tree.view->IsNodeVisible(tree.fruit));
    tree.view->SetNodeExpanded(tree.fruit, true);
    t.Equal("told", panel->TakeNotes(), "node-expanded(" + std::to_string(tree.fruit) + ",0)");
    t.True("the pear is seen", tree.view->IsNodeVisible(tree.pear));
    tree.view->SetNodeExpanded(tree.fruit, true);
    t.Equal("again: not told", panel->TakeNotes(), "");
    tree.view->SetNodeExpanded(tree.fruit, false);
    t.Equal("told of the collapse", panel->TakeNotes(), "node-collapsed(" + std::to_string(tree.fruit) + ",0)");
    t.Equal("gone from view", tree.view->IsNodeVisible(tree.pear), false);
    t.True("brought into view", tree.view->EnsureNodeVisible(tree.saw));
    t.True("by opening the tools", tree.view->IsNodeExpanded(tree.tools) != 0);
    t.True("the saw is seen", tree.view->IsNodeVisible(tree.saw));
}

void TreeSelection(Test &t)
{
    Recorder *const panel = AddPanel();
    Tree tree(panel);
    t.Equal("none", tree.view->GetSelectedCount(), 0u);
    tree.view->SetNodeSelected(tree.fruit, 0);
    t.Equal("told", panel->TakeNotes(), "node-selected(0,0)");
    tree.view->SetNodeSelected(tree.tools, 0);
    t.Equal("one at a time", tree.view->GetSelectedCount(), 1u);
    t.Equal("the tools", tree.view->GetFirstSelectedNode(), tree.tools);
    t.Equal("not the fruit", tree.view->IsNodeSelected(tree.fruit) != 0, false);

    static_cast<cIGZWinTreeView *>(tree.view)->SetFlag(cIGZWinTreeView::kFlagMultiSelect, true);
    tree.view->SetNodeSelected(tree.fruit, 0);
    t.Equal("both", tree.view->GetSelectedCount(), 2u);
    t.True("the tools let go", tree.view->DeselectNode(tree.tools));
    t.Equal("the fruit is left", tree.view->GetFirstSelectedNode(), tree.fruit);
    t.Equal("the tools twice", tree.view->DeselectNode(tree.tools), false);
    tree.view->SetNodeSelected(tree.tools, 1);
    t.Equal("alone", tree.view->GetSelectedCount(), 1u);
    panel->TakeNotes();
    tree.view->ClearSelection();
    t.Equal("none again", tree.view->GetSelectedCount(), 0u);
    t.Equal("told of that", panel->TakeNotes(), "node-selected(0,0)");
}

} // namespace

Area ListTests()
{
    return {"lists and trees",
            {{"list elements", ListElements},
             {"list selection", ListSelection},
             {"list scrolling", ListScrolling},
             {"list by mouse", ListByMouse},
             {"list sorting", ListSorting},
             {"tree nodes", TreeNodes},
             {"tree expanding", TreeExpanding},
             {"tree selection", TreeSelection}}};
}

} // namespace golden
