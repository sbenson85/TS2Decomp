#pragma once
// Scenes for the difftests of the pet dialogs' grids and their thumbnails (lane 261226o): a grid that has a window of two
// rows of three cells, and a thumbnail that comes into one.
#include "ui_pet_dialogs_fx.h"

#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWinProcGridThumbnail.h"

#include <initializer_list>
#include <string>

namespace clothing_test {

using GridCell = cTSWinProcGrid::GridCell;

// A thumbnail's window and its own three controls.
inline std::string CellText(const cTSWinProcGridThumbnail &thumbnail)
{
    return "window " + RefText(thumbnail.mWindow) + " picture " + RefText(thumbnail.mPicture) + " button " +
           RefText(thumbnail.mButton);
}
inline std::string GridText(const cTSWinProcGrid &grid)
{
    std::string text = "script " + Hex(grid.mThumbnailScriptId) + " window " + RefText(grid.mWindow) + " flags " +
                       Hex(grid.mFlags) + " page " + N(grid.mCurrentPage) + " cells " + N(grid.mCells.size()) + "/" +
                       N(grid.mVisibleCellCount) + " size " + N(grid.mCellWidth) + "x" + N(grid.mCellHeight) + " selected";
    for (const uint32_t id : grid.mSelectedIds) text += " " + N(id);
    return text;
}

// A scene with a thumbnail and the window it shows itself in.
template <class T> struct ThumbnailScene : PetScene<T> {
    WindowThing *cell = nullptr;
    using PetScene<T>::PetScene;
    // The thumbnail that a grid's CreateThumbnail makes, instead of one from the class's constructor.
    void MakeByGrid(const Entry &create)
    {
        using Fn = void *(__thiscall *)(void *);
        const Fn make =
            this->side == 0 ? this->ctx.template Original<Fn>(create.rva) : reinterpret_cast<Fn>(const_cast<void *>(create.ours));
        this->Counted([&] { this->object = make(nullptr); }); // it does not look at the grid
        --this->blocks;                                       // the object's own, as with one made by a constructor
        this->d = static_cast<T *>(this->object);
        this->names[this->object] = "self";
    }
    void Attach(const Entry &onGenMessage5)
    {
        if (cell == nullptr) {
            const InFake inFake;
            cell = &this->NewCell(nullptr);
        }
        WindowMessage message = Message(0);
        this->CallBool("comes", onGenMessage5, cell->get(), &message);
    }
    void Detach(const Entry &onGenMessage6)
    {
        WindowMessage message = Message(0);
        this->CallBool("goes", onGenMessage6, cell->get(), &message);
    }
};

// Writes what cTSWinProcGrid's constructor leaves unwritten.
inline void ZeroUnwritten(cTSWinProcGrid &grid)
{
    grid.mCellWidth = grid.mCellHeight = 0;
    for (const int i : {0, 1}) {
        grid.mGridMargins[i] = grid.mNavButtonOffsets[i] = grid.mExpandBtnOffsets[i] = grid.mHeaderOffsets[i] = {};
        grid.mGridOrigin[i] = grid.mScrollbarMargins[i] = grid.mCornerOffsets[i] = {};
    }
}

// A window whose procedure is a grid, that it tells at once that the window is there, as the game's does. Its cells are 40
// wide in a row of three.
struct GridWindowThing : GenThing {
    GridWindowThing(World &world, const std::string &name, uint32_t id) : GenThing(name, id)
    {
        world.Know(window);
        world.NewWindow(name + ".thumbArea", 0x1006, window).width = 140;
        window.width = 140;
        world.mainWindow.width = window.left + 140;
        On(SlotOf(&cIGZWinGen::SetWinProc), 1, [this](void *, const uint32_t *a) {
            Log(obj.label + ".SetWinProc(" + N(a[0] != 0) + ")");
            procedure = reinterpret_cast<void *>(a[0]);
            auto &grid = *static_cast<cTSWinProcGrid *>(reinterpret_cast<cIGZWinProc *>(a[0]));
            ZeroUnwritten(grid);
            grid.mThumbnailScriptId = 0x71;
            WindowMessage message = Message(0);
            Log("grid comes " + N(cc_test::CallSlot<bool>(procedure, 6, window.get(), &message)));
            return 1u;
        });
    }
};

// A scene with a grid; TakeWindow gives it one of two rows and three columns.
template <class T> struct GridScene : PetScene<T> {
    using PetScene<T>::PetScene;
    void MadeGrid() { ZeroUnwritten(*this->d); }
    void HaveThumbArea()
    {
        const InFake inFake;
        this->NewWindow("thumbArea", 0x1006, this->window).width = 140;
    }
    void TakeWindow()
    {
        HaveThumbArea();
        // Three cells of 40 with 5 between them, by the grid's own width and by what is left of the main window's.
        this->window.width = 140;
        this->mainWindow.width = this->window.left + 140;
        this->d->mCellWidth = 40;
        this->d->mCellHeight = 31;
        this->d->mWindow = this->window.template As<Win>();
        this->d->mThumbnailScriptId = 0x71;
        this->d->mRows[0] = 2;
        this->d->mMaxCells[0] = 6;
    }
    void LayOut()
    {
        Log("layout begins");
        this->Counted([this] { cc_test::CallSlot<void>(this->Face(8), 3); });
        this->Dump("laid out");
    }
    void Select(uint32_t id)
    {
        Log("selects");
        this->Counted([&] { this->d->mSelectedIds.insert(id); });
    }
    // Everything PopulateCell is asked: an empty cell, one of another kind, one of the grid's own at each index.
    void Populate(const Entry &populateCell, std::initializer_list<uint32_t> indices)
    {
        GridCell cell;
        this->CallBool("an empty cell", populateCell, &cell, 0u);
        cell.mWinProc = this->host.template As<cIGZWinProc>();
        this->CallBool("another's cell", populateCell, &cell, 0u);
        cell = GridCell{};
        const Entry createCell{0x746c48, 0, 28, Code(&cTSWinProcGrid2Adapters::CreateCell)};
        this->CallBool("CreateCell", createCell, this->window.get(), &cell);
        Log("made " + RefText(cell.mWindow) + " " + N(static_cast<bool>(cell.mWinProc)));
        for (const uint32_t index : indices) this->CallBool("PopulateCell", populateCell, &cell, index);
        this->Counted([&cell] { cell = GridCell{}; });
    }
};

} // namespace clothing_test
