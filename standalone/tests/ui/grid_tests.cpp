// The grid (cGZWinGrid): what its cells hold, sorted, moved and deleted rows, the selection, and where the cells are.
#include "runtime.h"

#include "gz/cGZWinGrid.h"

#include <cstring>

namespace golden {

using namespace ui;

namespace {

constexpr int32_t kAppend = cIGZWinGrid::kAppend;

// Columns 100 wide and rows 20 high, no headers, margins or scrollbars: cell (column, row) is at (100 column, 20 row).
struct Grid {
    cGZWinGrid *window = Add(Root(), new cGZWinGrid, 5, {0, 0, 350, 110});
    cIGZWinGrid *grid = window;

    Grid()
    {
        grid->SetGridFlags(0);
        grid->SetMargins(0, 0, 0, 0);
    }
    void Set(int32_t column, int32_t row, const char *text) { grid->SetCellText(column, row, text, 0, 0, false); }
    void SetRows(std::initializer_list<std::pair<const char *, const char *>> rows)
    {
        int32_t row = 0;
        for (const auto &[first, second] : rows) {
            Set(0, row, first);
            Set(1, row++, second);
        }
    }
    std::string Cell(int32_t column, int32_t row)
    {
        cRZString text;
        return grid->GetCellText(column, row, &text) ? Text(text) : "-";
    }
    std::string Rows()
    {
        cGZRect bounds = {};
        std::string rows;
        if (!grid->GetCellBounds(&bounds)) return "none";
        for (int32_t row = 0; row <= bounds.bottom; ++row) rows += Cell(0, row) + "=" + Cell(1, row) + " ";
        return rows;
    }
};

void GridCells(Test &t)
{
    Grid grid;
    t.Equal("empty", grid.Rows(), "none");
    grid.Set(0, 0, "a");
    grid.Set(2, 3, "b");
    t.Equal("a", grid.Cell(0, 0), "a");
    t.Equal("a cell never set", grid.Cell(1, 1), "-");
    cGZRect bounds = {};
    grid.grid->GetCellBounds(&bounds);
    t.Equal("the last column", bounds.right, 2);
    t.Equal("the last row", bounds.bottom, 3);
    grid.Set(0, kAppend, "c");
    t.Equal("below the last of the column", grid.Cell(0, 1), "c");
    grid.Set(kAppend, 3, "d");
    t.Equal("right of the last of the row", grid.Cell(3, 3), "d");
    int32_t column = 0, row = 0;
    grid.grid->GetLastSetCell(&column, &row);
    t.Equal("the last one set", column * 10 + row, 33);
    grid.Set(0, 0, "z");
    t.Equal("another text", grid.Cell(0, 0), "z");
    grid.grid->ClearCell(0, 0);
    t.Equal("cleared", grid.Cell(0, 0), "-");

    t.True("found", grid.grid->FindText("d", 0, 0, kAppend, 0, kAppend, &column, &row, true));
    t.Equal("where it is", column * 10 + row, 33);
    t.Equal("not in the first column", grid.grid->FindText("d", 0, 0, 1, 0, kAppend, &column, &row, true), false);
    grid.grid->ClearAllCells();
    t.Equal("all cleared", grid.Rows(), "none");
}

void GridRows(Test &t)
{
    Grid grid;
    grid.SetRows({{"pear", "3"}, {"fig", "1"}, {"plum", "4"}, {"apple", "2"}});
    grid.grid->SortRows(0, 0, true, nullptr);
    t.Equal("sorted by the first column", grid.Rows(), "apple=2 fig=1 pear=3 plum=4 ");
    grid.grid->SortRows(1, 1, true, nullptr);
    t.Equal("by the second, downward", grid.Rows(), "plum=4 pear=3 apple=2 fig=1 ");
    t.True("two rows deleted", grid.grid->DeleteRows(1, 2, cGZWinGrid::kDeleteUp));
    t.Equal("the last moves up", grid.Rows(), "plum=4 fig=1 ");
    t.True("a row copied", grid.grid->MoveRows(0, 2, 1, false));
    t.Equal("both", grid.Rows(), "plum=4 fig=1 plum=4 ");
    t.True("a row moved", grid.grid->MoveRows(1, 3, 1, true));
    t.Equal("a gap is left", grid.Rows(), "plum=4 -=- plum=4 fig=1 ");
}

void GridSelection(Test &t)
{
    Grid grid;
    grid.SetRows({{"a", "b"}, {"c", "d"}, {"e", "f"}});
    grid.grid->SetSelectionRules(cGZWinGrid::kSelectsCell, 2);
    t.True("a cell", grid.grid->SetCellSelected(0, 1, true));
    t.True("another", grid.grid->SetCellSelected(1, 2, true));
    t.Equal("no third", grid.grid->SetCellSelected(0, 0, true), false);
    t.Equal("two", grid.grid->GetSelectionCount(), 2u);
    t.Equal("the one beside it is not", grid.grid->IsCellSelected(1, 1), false);
    t.True("alone", grid.grid->SelectCell(1, 0));
    int32_t column = 0, row = 0;
    grid.grid->GetFirstSelectedCell(&column, &row);
    t.Equal("that one", column * 10 + row, 10);

    grid.grid->SetSelectionRules(cGZWinGrid::kSelectsRow, 1);
    t.Equal("new rules select nothing", grid.grid->GetSelectionCount(), 0u);
    grid.grid->SelectCell(0, 2);
    t.True("the whole row", grid.grid->IsCellSelected(1, 2));
    t.Equal("no other row", grid.grid->IsCellSelected(0, 1), false);
    grid.grid->ClearSelection();
    t.Equal("none", grid.grid->GetSelectionCount(), 0u);
}

void GridPlaces(Test &t)
{
    Grid grid;
    grid.SetRows({{"a", "b"}, {"c", "d"}, {"e", "f"}, {"g", "h"}, {"i", "j"}, {"k", "l"}, {"m", "n"}, {"o", "p"}});
    const auto rect = [&](int32_t column, int32_t row) {
        cGZRect area = {};
        grid.grid->GetCellRect(column, row, &area);
        return Text(area);
    };
    // The place (of cGZWinGrid's) and the cell there.
    const auto hit = [&](int32_t x, int32_t y) {
        int32_t place = -1;
        wingrid::CellIndex cell = {-1, -1};
        grid.grid->HitTest(x, y, &place, &cell);
        return std::to_string(place) + ":" + std::to_string(cell.column) + "," + std::to_string(cell.row);
    };
    grid.grid->SetDefaultColumnWidth(100);
    grid.grid->SetDefaultRowHeight(20);
    t.True("laid out", grid.grid->LayOutNow());
    t.Equal("a cell", rect(1, 2), "100,40 100x20");
    grid.grid->SetColumnWidth(0, 1, 30);
    grid.grid->SetRowHeight(1, 1, 35);
    t.Equal("after a narrow column and a high row", rect(1, 2), "30,55 100x20");
    t.Equal("the first two columns", grid.grid->GetColumnsWidth(0, 2), 130);
    t.Equal("the first three rows", grid.grid->GetRowsHeight(0, 3), 75);
    grid.grid->LayOutNow();
    t.Equal("a hit in it", hit(35, 60), "5:1,2");

    grid.grid->SetFirstVisibleCell(1, 1);
    t.Equal("scrolled", rect(1, 2), "0,35 100x20");
    grid.grid->LayOutNow();
    t.Equal("a hit when scrolled", hit(5, 40), "5:1,2");
    t.Equal("a cell above is not seen", grid.grid->IsCellVisible(1, 0), false);
    t.True("one in view is", grid.grid->IsCellVisible(1, 2));
}

} // namespace

Area GridTests()
{
    return {"grid",
            {{"cells", GridCells}, {"rows", GridRows}, {"selection", GridSelection}, {"places", GridPlaces}}};
}

} // namespace golden
