#pragma once
// The world of the phone's dialogs (tests/ui_phonebook_dialogs.cpp): what tests/ui_vacation_dialogs_fx.h has, whose dialogs
// use the same services, and the parts only the phone asks for: list boxes that sort and keep their cells, the
// neighbours' species, services with catalogue names and pictures, and a grid's window with its cells.
//
// A list box tells its dialog when its selection changes, a window passes its messages to its procedure, and a list box
// sorts with the comparators it was given, so a scenario runs through the dialogs as the game would.
#include "ui_vacation_dialogs_fx.h"

#include "ui/ElideText.h"
#include "ui/NeighborLookup.h"
#include "ui/cTSUIPhoneBookEntryNeighbor.h"
#include "ui/cTSWinProcGrid.h"
#include "ui/cTSWinProcNeighborsPhoneBookGrid.h"
#include "ui/cTSWinProcPhoneBookDialog.h"
#include "ui/cTSWinProcPhoneBookNeighbors.h"
#include "ui/cTSWinProcPhoneBookParty.h"
#include "ui/cTSWinProcPhoneBookServices.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace vacdlg {

inline const ClassFacts kPhoneDialog{0x124, 0x7c0d80, 0x7c0ecd, {{0, 0xe00bd0, 38}, {8, 0xe00c6c, 4}, {0xc, 0xe00c80, 13}}};
inline const ClassFacts kPhoneNeighbors{
    0x138, 0x6dfd24, 0x6dfe61, {{0, 0xdee458, 38}, {8, 0xdee4f4, 4}, {0xc, 0xdee508, 13}, {0x124, 0xdee540, 4}}};
inline const ClassFacts kPhoneParty{
    0x14c, 0x6e1619, 0x6e169f, {{0, 0xdee748, 38}, {8, 0xdee7e4, 4}, {0xc, 0xdee7f8, 13}, {0x124, 0xdee830, 4}}};
inline const ClassFacts kPhoneBookServices{
    0x13c, 0x6df30c, 0x6df380, {{0, 0xdee328, 39}, {8, 0xdee3c8, 4}, {0xc, 0xdee3dc, 13}, {0x124, 0xdee414, 4}}};
inline const ClassFacts kPhoneServices{0x140,
                                       0x6e2882,
                                       0x6e28c6,
                                       {{0, 0xdee870, 39},
                                        {8, 0xdee910, 4},
                                        {0xc, 0xdee924, 13},
                                        {0x124, 0xdee95c, 4},
                                        {0x13c, 0xdee970, 4}}};
inline const ClassFacts kPhoneGrid{
    0x17c, 0x6dfc7f, 0x6dfd90, {{0, 0xdee570, 46}, {8, 0xdee62c, 4}, {0xc, 0xdee640, 4}, {0x160, 0xdee654, 6}}};
inline const ClassFacts kPhoneThumbnail{0x24, 0x6dfcda, 0x6dfdc4, {{0, 0xdee690, 25}, {8, 0xdee6f8, 7}}};

template <> inline const ClassFacts &FactsOf<cTSWinProcPhoneBookDialog>() { return kPhoneDialog; }
template <> inline const ClassFacts &FactsOf<cTSWinProcPhoneBookNeighbors>() { return kPhoneNeighbors; }
template <> inline const ClassFacts &FactsOf<cTSWinProcPhoneBookParty>() { return kPhoneParty; }
template <> inline const ClassFacts &FactsOf<cTSWinProcPhoneBookServices>() { return kPhoneBookServices; }
template <> inline const ClassFacts &FactsOf<cTSWinProcPhoneServices>() { return kPhoneServices; }
template <> inline const ClassFacts &FactsOf<cTSWinProcNeighborsPhoneBookGrid>() { return kPhoneGrid; }
template <> inline const ClassFacts &FactsOf<cTSWinProcNeighborsPhoneBookGridThumbnail>() { return kPhoneThumbnail; }

} // namespace vacdlg

namespace phonedlg {

using namespace vacdlg;
using Party = cTSWinProcPhoneBookParty;

// A list cell's data: null, the dialog under test, or one of the world's objects.
inline const void *gDialog = nullptr;
inline std::string DataName(uint32_t data)
{
    if (data == 0) return "0";
    return data == U(gDialog) ? "dialog" : NameOf(data);
}

// The comparator a sort criterion has, whichever side's.
inline std::string CriterionName(uint32_t compare)
{
    if (compare == 0) return "text";
    const struct {
        const char *name;
        uint32_t rva;
        cITSWinListBox::SortCompareFn ours;
    } known[] = {{"CompareByName", 0x6e1b0f, &Party::CompareByName},
                 {"CompareByRelationship", 0x6e1b55, &Party::CompareByRelationship},
                 {"CompareBySortValue", 0x6e1ac9, &Party::CompareBySortValue}};
    for (const auto &fn : known)
        if (compare == U(GameAddress<void>(fn.rva)) || compare == U(reinterpret_cast<const void *>(fn.ours))) return fn.name;
    return "an unknown comparator";
}

// The command a list box sends its dialog when the selection changes.
inline void SendSelection(Win *dialog, uint32_t listId)
{
    if (!dialog || !dialog->proc) return;
    WindowMessage message{};
    message.id = WindowMessage::kCommand;
    message.param1 = static_cast<int32_t>(cTSWinProcPhoneBookDialog::kCommandListSelection);
    message.param2 = static_cast<int32_t>(listId);
    CallSlot<bool>(dialog->proc, 3, dialog, &message);
}

struct PhoneList : ListBox {
    struct Cell {
        std::string text;
        uint32_t data;
    };
    std::vector<std::vector<Cell>> cells; // by row
    Win *dialog = nullptr;                // told of a new selection
    bool keysKnown = true, textsKnown = true;
    struct Criterion {
        uint32_t column, compare;
        bool ascending;
    };
    std::vector<Criterion> criteria;

    PhoneList(const std::string &label, uint32_t id) : ListBox(label, id)
    {
        On<22, 4>([this](const uint32_t *a) {
            Log(name + ".AddTextRow('" + Text(a[0]) + "'," + NameOf(a[1]) + "," + DataName(a[2]) + "," +
                N(static_cast<int32_t>(a[3])) + ")");
            difftest::NotCounted quiet;
            rows.push_back({a[3], a[2]});
            cells.push_back({{Text(a[0]), a[2]}});
            return 1u;
        });
        On<23, 4>([this](const uint32_t *a) {
            Log(name + ".AddImageCell(" + N(static_cast<int32_t>(a[0])) + "," + NameOf(a[1]) + "," + DataName(a[2]) + "," +
                N(a[3] & 0xff) + ")");
            AddCell(a[0], "", a[2]);
            return 1u;
        });
        On<24, 5>([this](const uint32_t *a) {
            const auto *colors = reinterpret_cast<const uint32_t *>(a[2]);
            Log(name + ".AddTextCell(" + N(static_cast<int32_t>(a[0])) + ",'" + Text(a[1]) + "'," + X(colors[0]) + "," +
                X(colors[1]) + "," + X(colors[2]) + "," + X(colors[3]) + "," + NameOf(a[3]) + "," + DataName(a[4]) + ")");
            AddCell(a[0], Text(a[1]), a[4]);
            return 1u;
        });
        On<25, 4>([this](const uint32_t *a) {
            Log(name + ".AddTextCell(" + N(static_cast<int32_t>(a[0])) + ",'" + Text(a[1]) + "'," + NameOf(a[2]) + "," +
                DataName(a[3]) + ")");
            AddCell(a[0], Text(a[1]), a[3]);
            return 1u;
        });
        On<26, 1>([this](const uint32_t *a) {
            Log(name + ".ClearRows(" + N(a[0] & 0xff) + ")");
            difftest::NotCounted quiet;
            rows.clear();
            cells.clear();
            selected = -1;
            return 1u;
        });
        On<27, 1>([this](const uint32_t *a) {
            Log(name + ".RemoveRow(" + N(static_cast<int32_t>(a[0])) + ")");
            difftest::NotCounted quiet;
            rows.erase(rows.begin() + static_cast<int32_t>(a[0]));
            cells.erase(cells.begin() + static_cast<int32_t>(a[0]));
            selected = -1;
            return 1u;
        });
        On<30, 2>([this](const uint32_t *a) {
            if (!keysKnown || a[0] >= rows.size()) return 0xabcdef00u; // only al is the answer
            Put(a[1], reinterpret_cast<const void *>(rows[a[0]].key));
            return 1u;
        });
        On<32, 3>([this](const uint32_t *a) {
            if (!textsKnown) return 0xabcdef00u;
            reinterpret_cast<cIGZString *>(a[2])->Copy(cRZString(CellAt(a[0], a[1]).text));
            return 1u;
        });
        On<34, 3>([this](const uint32_t *a) {
            Put(a[2], reinterpret_cast<const void *>(CellAt(a[0], a[1]).data));
            return 1u;
        });
        On<41, 4>([this](const uint32_t *a) {
            selected = static_cast<int32_t>(a[0]);
            if (selected >= static_cast<int32_t>(rows.size())) selected = -1;
            Log(name + ".SelectRow(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + "," +
                N(a[3] & 0xff) + ")");
            if (a[2] & 0xff) SendSelection(dialog, window.id);
            return 1u;
        });
        On<60, 0>([this](const uint32_t *) {
            Log(name + ".ClearSortCriteria");
            criteria.clear();
            return 0u;
        });
        On<61, 0>([this](const uint32_t *) {
            Log(name + ".Sort");
            Sort();
            return 0u;
        });
        On<62, 3>([this](const uint32_t *a) {
            Log(name + ".AddSortCriterion(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1] & 0xff) + "," +
                CriterionName(a[2]) + ")");
            difftest::NotCounted quiet;
            criteria.push_back({a[0], a[2], (a[1] & 0xff) != 0});
            return 0u;
        });
    }
    void AddCell(uint32_t row, const char *text, uint32_t data)
    {
        difftest::NotCounted quiet;
        if (row >= cells.size()) std::abort(); // a cell for no row
        cells[row].push_back({text, data});
    }
    const Cell &CellAt(uint32_t row, uint32_t column) const
    {
        if (row >= cells.size() || column >= cells[row].size()) std::abort(); // no such cell
        return cells[row][column];
    }
    int CompareRows(size_t a, size_t b) const
    {
        for (const Criterion &by : criteria) {
            const Cell &cellA = CellAt(static_cast<uint32_t>(a), by.column), &cellB = CellAt(static_cast<uint32_t>(b), by.column);
            const auto compare = reinterpret_cast<cITSWinListBox::SortCompareFn>(by.compare);
            const int order = compare ? compare(cellA.data, cellB.data, rows[a].key, rows[b].key, by.ascending)
                                      : cellA.text.compare(cellB.text);
            if (order != 0) return order;
        }
        return 0;
    }
    void Sort()
    {
        difftest::NotCounted quiet;
        std::vector<size_t> order(rows.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort(order.begin(), order.end(), [this](size_t a, size_t b) { return CompareRows(a, b) < 0; });
        std::vector<Row> sortedRows;
        std::vector<std::vector<Cell>> sortedCells;
        for (size_t row : order) {
            sortedRows.push_back(rows[row]);
            sortedCells.push_back(cells[row]);
        }
        rows = sortedRows;
        cells = sortedCells;
    }
    void LogRows() const
    {
        std::string line = name + " rows";
        for (const Row &row : rows) line += " " + N(static_cast<int32_t>(row.key));
        Log(line + ", selected " + N(selected));
    }
};

// A text control that says which font it has.
struct FontText : TextControl {
    uint32_t fontId = 0x5006; // 0: none
    FontText(const std::string &label, uint32_t id) : TextControl(label, id)
    {
        window.width = 120 + static_cast<int32_t>(id >> 12);
        On<20, 1>([this](const uint32_t *a) {
            if (!fontId) return 0xabcdef00u;
            Put(a[0], reinterpret_cast<const void *>(fontId));
            return 1u;
        });
    }
};

// A service: what the lists take its catalogue name and picture from.
struct Service : Obj {
    std::string catalogName;
    bool isSim = false;
    Service(const std::string &label, std::string itsName, bool sim)
        : Obj(label), catalogName(std::move(itsName)), isSim(sim)
    {
        On<38, 0>([this](const uint32_t *) { return 0xabcdef00u | (isSim ? 1u : 0u); });
        On<49, 1>([this](const uint32_t *a) {
            if (catalogName.empty()) return 0xabcdef00u;
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(catalogName));
            return 1u;
        });
    }
};
// An object on the lot that stands for a service.
struct ServiceObject : Obj {
    Obj *service;
    ServiceObject(const std::string &label, Obj *its) : Obj(label), service(its) { GetObj<61>(service); }
};

// What the base grid's stand-ins do.
struct GridStage {
    uint32_t cellCount = 3; // the grid makes this many
    bool baseHandles = false;
};
inline GridStage gGridStage;

struct PhoneWorld : World {
    static constexpr uint32_t kBaseScript = 0x1234;

    Win host{"host", 2}, dialog{"dialog", 1};
    Button accept{"accept", 0xaaaa}, cancel{"cancel", 0xbbbb};
    Family home{"home", {111, 112, 113}, 7}, homeless{"homeless", {114}, 0}, elsewhere{"elsewhere", {115}, 8};
    std::map<uint32_t, Obj *> neighborByPersonData;
    std::map<int32_t, Obj *> lotObjectById;
    int16_t maxGuests = 4;
    enum class Picture { kNone, kFound, kPrebuilt, kFailedWithOne };
    Picture catalogPicture = Picture::kFound;
    bool havePictureService = true;

    explicit PhoneWorld(difftest::Context &ctx) : World(ctx)
    {
        dialog.parent = &host;
        dialog.width = 401;
        dialog.height = 300;
        portraitWidth = 64;
        properties = {{"kListBoxScrollbarThumb", "0x101"},       {"kListBoxScrollbarArrows", "0x102"},
                      {"kListBoxScrollbarContainer", "0x103"},   {"kListBoxIconEnemy", "0x104"},
                      {"kListBoxIconFriend", "0x105"},           {"kListBoxIconLove", "0x106"},
                      {"kListBoxIconCrush", "0x107"},            {"kListBoxIconPetFriend", "0x108"},
                      {"kListBoxTextColorNormal", "(1,2,3)"},    {"kListBoxTextColorSelected", "(4,5,6)"},
                      {"kListBoxTextColorHighlited", "(7,8,9)"}, {"kListBoxTextColorDisabled", "(10,11,12)"},
                      {"kListBoxSelectedRowColor", "(13,14,15)"}, {"kListBoxFont", "0x5005"},
                      {"kListBoxRowHeight", "20"}};
        AddWindow(host);
        AddWindow(dialog);
        Place(accept);
        Place(cancel);
        accept.window.flags = 2;
        scripts[kBaseScript] = &dialog;

        for (const auto &text : {std::pair<uint16_t, const char *>{1, "instruction"}, {2, "invited"}, {3, "available"},
                                 {9, "pick a service"}, {10, "call %s"}, {16, "name %s"}})
            Text_(kTripGroup, 0xab, text.first, text.second);

        AddSim(11, 111, "Cy", "Dee");
        AddSim(12, 112, "Al", "Dee");
        AddSim(13, 113, "Bo", "Dee");
        AddSim(14, 114, "Di", "Ash");
        AddSim(15, 115, "Ed", "Ash");
        AddPet(-16, 116, "Flo", "Cox");
        AddPet(17, 117, "Gus", "Cox");
        familyById = {{1, nullptr}, {2, &homeless}, {3, &home}, {4, &elsewhere}};
        KnownSim &friendly = AddKnown(111);
        friendly.friend11 = true, friendly.scoreA = 40, friendly.scoreB = 30, friendly.sortValue = 5;
        KnownSim &enemy = AddKnown(112);
        enemy.enemy = true, enemy.scoreA = -40, enemy.scoreB = -10, enemy.sortValue = 9;
        KnownSim &lover = AddKnown(113);
        lover.love = true, lover.friend14 = true, lover.scoreA = 90, lover.scoreB = 80, lover.sortValue = 1;
        KnownSim &crush = AddKnown(114);
        crush.crush = true, crush.enemy = true, crush.scoreA = 10, crush.scoreB = 5, crush.sortValue = 7;
        KnownSim &pet = AddKnown(116);
        pet.friend11 = true, pet.scoreA = 60, pet.scoreB = 1;
        AddKnown(999);
        stackObject.SetIds({11, 12, 13, 99, 14, 15, 11, -16, 17});

        neighbors.On<17, 1>([this](const uint32_t *a) { return U(Find(neighborByPersonData, a[0])); });
        target.On<19, 1>([this](const uint32_t *a) {
            if (a[0] != 5) Log("argument " + N(a[0]));
            return 0x7b7b0000u | static_cast<uint16_t>(maxGuests); // only ax is the answer
        });
        objects.On<29, 1>([this](const uint32_t *a) {
            if (a[0] == 0xfffffffbu) return U(&stackObject);
            return U(Find(lotObjectById, a[0]));
        });
        thumbnails.On<10, 7>([this](const uint32_t *a) {
            Log("Sim picture(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," + N(a[6] & 0xff) +
                ")");
            if (!portraitWidth) return Put(a[4], nullptr), false;
            return Make<Buffer>("picture of " + NameOf(a[0]), portraitWidth, portraitWidth).Query(a[3], a[4]);
        });
        thumbnails.On<29, 8>([this](const uint32_t *a) {
            Log("catalogue picture(" + NameOf(a[1]) + "," + N(a[2]) + "," + N(a[3]) + "," + N(a[6] & 0xff) + "," + N(a[7]) +
                ")");
            if (catalogPicture == Picture::kNone) return Put(a[5], nullptr), false;
            *reinterpret_cast<bool *>(a[0]) = catalogPicture == Picture::kPrebuilt;
            const bool found = Make<Buffer>("picture of " + NameOf(a[1]), a[2], a[3]).Query(a[4], a[5]);
            return catalogPicture != Picture::kFailedWithOne && found;
        });
        neighborhood.On<57, 1>([this](const uint32_t *a) { return a[0] == 8 ? 0u : U(lotObj); }); // lot 0 would show
        uiServices.On<4, 0>([this](const uint32_t *) { return havePictureService ? U(&thumbnails) : 0u; });
        cells.Set(0x10f51b0, &controls);
        gGridStage = {};
        gLog.clear();
    }

    // Without properties a list's rows have no height, and the original's 0x7076a7 divides by it: the row height stays.
    void KeepOnlyRowHeight() { properties = {{"kListBoxRowHeight", "20"}}; }

    // ---- what the dialog's window has ----
    void AddWindow(Win &window)
    {
        watched.push_back(&window);
        watched.push_back(&window.gen);
        window.On<3, 1>([this, &window](const uint32_t *a) {
            auto *const message = reinterpret_cast<WindowMessage *>(a[0]);
            Log(window.name + ".DoMessage(" + X(message->id) + "," + X(static_cast<uint32_t>(message->param1)) + "," +
                N(message->param2) + "," + N(message->param3) + ")");
            return window.proc && CallSlot<bool>(window.proc, 3, &window, message) ? 1u : 0u;
        });
    }
    void PlaceIn(Win &parent, Control &control)
    {
        parent.children.push_back(&control);
        watched.push_back(&control);
        AddWindow(control.window);
    }
    void Place(Control &control) { PlaceIn(dialog, control); }
    void Place(Win &window)
    {
        dialog.children.push_back(&window);
        AddWindow(window);
    }
    void Remove(const Obj &child)
    {
        auto &children = dialog.children;
        children.erase(std::remove(children.begin(), children.end(), &child), children.end());
    }

    // The stack object has no id list from now on.
    void DropIds()
    {
        difftest::NotCounted quiet;
        stackObject.ids.reset();
    }

    // ---- who there is ----
    Neighbor &AddSim(int16_t id, uint32_t personDataId, const std::string &first, const std::string &last)
    {
        Neighbor &neighbor = AddNeighbor(id, personDataId, first, last);
        neighbor.On<22, 0>([](const uint32_t *) { return 0xabcdef01u; });
        neighbor.On<23, 0>([](const uint32_t *) { return 0xabcdef00u; });
        neighborByPersonData[personDataId] = &neighbor;
        return neighbor;
    }
    Neighbor &AddPet(int16_t id, uint32_t personDataId, const std::string &first, const std::string &last)
    {
        Neighbor &neighbor = AddSim(id, personDataId, first, last);
        neighbor.On<22, 0>([](const uint32_t *) { return 0xabcdef00u; });
        neighbor.On<23, 0>([](const uint32_t *) { return 0xabcdef01u; });
        return neighbor;
    }
    Service &AddServiceObject(int16_t id, const std::string &catalogName, bool isSim)
    {
        Service &service = Make<Service>("service" + N(id), catalogName, isSim);
        lotObjectById[id] = &Make<ServiceObject>("object" + N(id), &service);
        return service;
    }
};

// The frame a dialog shows a Sim's portrait in: the mask and the picture follow it in their ids.
struct PhonePortrait {
    Win frame;
    Bitmap mask, picture;
    Buffer maskImage{"portraitMaskImage", 64, 72};
    explicit PhonePortrait(uint32_t id) : frame("frame", id), mask("portraitMask", id + 1), picture("portrait", id + 2)
    {
        mask.image = &maskImage;
    }
    void AddTo(PhoneWorld &world)
    {
        world.Place(frame);
        world.PlaceIn(frame, mask);
        world.PlaceIn(frame, picture);
        world.watched.push_back(&maskImage);
    }
};

// ---- the base grid -----------------------------------------------------------------------------------------------------

// cTSWinProcGrid has tests of its own. These stand in for its bodies on both sides and do what counts for a grid on top of
// it: make the cells, fill a page of them, keep the window.
using PhoneGrid = cTSWinProcNeighborsPhoneBookGrid;

inline void __fastcall StandUpdateLayout(cITSWinProcGrid *face, void *)
{
    auto *const grid = static_cast<PhoneGrid *>(reinterpret_cast<cTSWinProcGrid *>(U(face) - 8));
    Log("grid.UpdateLayout for " + N(static_cast<int32_t>(CallSlot<uint32_t>(grid, 25))));
    while (grid->mCells.size() < gGridStage.cellCount) {
        PhoneGrid::GridCell cell;
        const bool made = CallSlot<bool>(grid, 28, grid->mWindow.Get(), &cell);
        Log("cell " + N(static_cast<int32_t>(grid->mCells.size())) + ": " + N(made) + " " + NameOf(U(cell.mWindow.Get())) +
            N(static_cast<bool>(cell.mWinProc)));
        if (!made) break;
        grid->mCells.push_back(cell);
    }
    for (PhoneGrid::GridCell &cell : grid->mCells) CallSlot<void>(grid, 35, &cell);
    grid->mVisibleCellCount = static_cast<uint32_t>(grid->mCells.size());
}
inline void __fastcall StandSetPage(PhoneGrid *grid, void *, uint32_t page)
{
    Log("grid.SetPage(" + N(static_cast<int32_t>(page)) + ")");
    uint32_t item = page * grid->mVisibleCellCount;
    for (PhoneGrid::GridCell &cell : grid->mCells) {
        const bool filled = CallSlot<bool>(grid, 27, &cell, item);
        Log("item " + N(static_cast<int32_t>(item)) + ": " + N(filled));
        ++item;
    }
}
inline void LogGridSetup(const PhoneGrid &grid)
{
    std::string line = "grid flags " + X(grid.mFlags) + ", layouts";
    for (int i = 0; i < 2; ++i)
        line += " " + N(static_cast<int32_t>(grid.mRows[i])) + "/" + N(static_cast<int32_t>(grid.mMaxCells[i])) + "/" +
                N(grid.mThumbMarginX[i]) + "/" + N(grid.mThumbMarginY[i]);
    Log(line);
}
inline bool __fastcall StandGridAttached(PhoneGrid *grid, void *, ifaces::cIGZWin *window, WindowMessage *)
{
    Log("grid attached to " + NameOf(U(window)));
    LogGridSetup(*grid);
    grid->mWindow = window;
    return window != nullptr;
}
inline bool __fastcall StandGridDetached(PhoneGrid *grid, void *, ifaces::cIGZWin *window, WindowMessage *)
{
    Log("grid detached from " + NameOf(U(window)) + " with " + N(static_cast<int32_t>(CallSlot<uint32_t>(grid, 25))));
    std::vector<PhoneGrid::GridCell>().swap(grid->mCells);
    grid->mWindow = nullptr;
    return true;
}
inline bool __fastcall StandGridCommand(PhoneGrid *, void *, ifaces::cIGZWin *, WindowMessage *message)
{
    Log("grid.OnCommand(" + X(static_cast<uint32_t>(message->param1)) + ")");
    return gGridStage.baseHandles;
}

// A caption cut to its window: seen by the mark it leaves.
inline void __cdecl StandElideText(cRZString *text, uint32_t fontId, int32_t width, int32_t height, bool wrap)
{
    Log("ElideText(" + text->mString + "," + X(fontId) + "," + N(width) + "," + N(height) + "," + N(wrap) + ")");
    text->mString += "~";
}

template <class M> void *GridBody(M member)
{
    return shape::VirtualMemberCode(member, static_cast<void *const *>(const_cast<void *>(cTSWinProcGrid::OwnVTable())));
}

struct PhoneStands : Stands {
    shape::StandIn elide{0x74190e, &ui_text::ElideText, &StandElideText};
    shape::StandIn layout{0x747151,
                          shape::VirtualMemberCode(&cTSWinProcGrid::UpdateLayout, static_cast<void *const *>(const_cast<void *>(
                                                                                      cTSWinProcGrid::OwnGridVTable()))),
                          &StandUpdateLayout};
    shape::StandIn page{0x7479f0, GridBody(&cTSWinProcGrid::SetPage), &StandSetPage};
    shape::StandIn attached{0x74892f, GridBody(&cTSWinProcGrid::OnGenMessage5), &StandGridAttached};
    shape::StandIn detached{0x748c31, GridBody(&cTSWinProcGrid::OnGenMessage6), &StandGridDetached};
    shape::StandIn command{0x748b8a, GridBody(&cTSWinProcGrid::OnCommand), &StandGridCommand};
};

// ---- the scenarios' tools --------------------------------------------------------------------------------------------

using Dialog = cTSWinProcPhoneBookDialog;

template <class World_> struct Variant {
    std::string name;
    std::function<void(World_ &)> tweak;
};
inline const std::function<void(PhoneWorld &)> kAsItIs = [](PhoneWorld &) {};

inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    return message;
}

// A narrow argument as the game may push it: only the low byte counts.
inline uint32_t Junk(bool value) { return 0xabcdef00u | (value ? 1u : 0u); }

// A non-virtual member of the class on the subject's side: the original's at `rva`, or ours.
template <class T, class C, class R, class... A>
R Member(difftest::Context &ctx, Subject<T> &subject, uint32_t rva, R (C::*ours)(A...), std::type_identity_t<A>... args)
{
    if (subject.route == Route::kOriginal) return ctx.Original<R(__thiscall *)(void *, A...)>(rva)(subject.get(), args...);
    return (subject.get()->*ours)(args...);
}

inline void Expect(difftest::Context &ctx, uint32_t original, uint32_t ours, const std::string &what)
{
    ++ctx.cases;
    if (original != ours) ctx.Fail("%s: original %x, ours %x", what.c_str(), original, ours);
}

// Runs Create (0 `rva`) on both sides: the new object's size, script and first face, and its end through slot 5.
template <class Face>
void CheckCreate(difftest::Context &ctx, uint32_t rva, Face *(__cdecl *ours)(), uint32_t faceOffset, size_t size)
{
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        PhoneWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        Face *const face = side == 0 ? ctx.Original<Face *(__cdecl *)()>(rva)() : ours();
        auto *const dialog = reinterpret_cast<Dialog *>(U(face) - faceOffset);
        Expect(ctx, static_cast<uint32_t>(size), static_cast<uint32_t>(_msize(dialog)), "the size Create makes");
        Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 1))) + ", script " + X(dialog->mScriptInstance));
        void *out = nullptr;
        const bool ok = CallSlot<bool>(face, 0, cITSObjectDialog::kIID, &out);
        Log("object dialog " + N(ok) + " at +" + N(static_cast<int32_t>(U(out) - U(dialog))));
        CallSlot<uint32_t>(face, 2);
        CallSlot<uint32_t>(face, 2); // the last reference: gone
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), "blocks left by what Create made");
        logs[side] = gLog;
    }
    SameLogs(ctx, "Create " + X(rva), logs[0], logs[1]);
}

// QueryInterface through every face: what is known, where it is, and that it is counted.
template <class T> void CheckInterfaces(difftest::Context &ctx, const std::string &name, std::vector<uint32_t> iids)
{
    iids.push_back(cIGZWinProc::kIid);
    iids.push_back(1);
    iids.push_back(0x999);
    Compare<T, PhoneWorld>(ctx, name + " interfaces", "known 1", kAsItIs, [&](Subject<T> &subject, PhoneWorld &) {
        for (const FaceTable &face : FactsOf<T>().faces) {
            const std::string at = "+" + N(static_cast<int32_t>(face.offset)) + " ";
            for (uint32_t iid : iids) {
                void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                const bool known = subject.template CallFace<bool>(face.offset, 0, iid, &out);
                Log(at + X(iid) + " known " + N(known) +
                    (known ? " at +" + N(static_cast<int32_t>(U(out) - U(subject.get()))) : " " + X(U(out))));
                Log("without out: " + N(subject.template CallFace<bool>(face.offset, 0, iid, static_cast<void **>(nullptr))));
            }
            Log("references " + N(static_cast<int32_t>(subject.template CallFace<uint32_t>(face.offset, 1))));
        }
    });
}

// The deleting destructor (slot 5) on every route: what it returns, that it frees the block for an odd flag only, and that
// it lets go of what `fill` gave the object.
template <class T>
void CheckDeleting(difftest::Context &ctx, const std::string &name, const std::function<void(T &, World &)> &fill = {})
{
    const ClassFacts &facts = FactsOf<T>();
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (Route route : kRoutes) {
            PhoneWorld world(ctx);
            gLog.clear();
            std::vector<std::unique_ptr<hookedtable::HookedTable>> tables;
            difftest::AllocationCounter counter;
            auto *const memory = static_cast<uint8_t *>(::operator new(facts.size));
            std::memset(memory, 0, facts.size);
            if (route == Route::kOriginal) {
                ctx.Original<void *(__thiscall *)(void *)>(facts.constructor)(memory);
            } else {
                ::new (static_cast<void *>(memory)) T;
            }
            if (route == Route::kHooked) {
                difftest::NotCounted quiet;
                for (const FaceTable &face : facts.faces) {
                    tables.push_back(std::make_unique<hookedtable::HookedTable>(face.rva, face.slots));
                    const uint32_t word = tables.back()->Word();
                    std::memcpy(memory + face.offset, &word, sizeof word);
                }
            }
            if (fill) fill(*reinterpret_cast<T *>(memory), world);
            bool freed;
            void *result;
            {
                difftest::FreeRecorder frees;
                result = CallSlot<void *>(memory, 5, flags);
                frees.Stop();
                freed = frees.Freed(memory);
            }
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
            world.LogReferences();
            const int64_t blocks = counter.Blocks();
            Expect(ctx, 0, static_cast<uint32_t>(blocks), name + ": blocks left (" + RouteName(route) + ")");
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, name + " deleting (" + RouteName(route) + ")", original, gLog);
        }
    }
}

// Either side's constructor with either side's destructor, on an object `fill` gave references to: what is let go, and
// in which order. `state` logs the new object.
template <class T>
void CheckLifetime(difftest::Context &ctx, const std::string &name, const std::function<void(T &, World &)> &fill,
                   const std::function<void(const T &)> &state)
{
    const ClassFacts &facts = FactsOf<T>();
    std::vector<std::string> expected;
    for (int way = 0; way < 4; ++way) {
        PhoneWorld world(ctx);
        gLog.clear();
        alignas(8) uint8_t memory[sizeof(T)];
        std::memset(memory, 0xcd, sizeof memory);
        difftest::AllocationCounter counter;
        if (way & 1) {
            ::new (static_cast<void *>(memory)) T;
        } else {
            ctx.Original<void *(__thiscall *)(void *)>(facts.constructor)(memory);
        }
        T &object = *reinterpret_cast<T *>(memory);
        state(object);
        fill(object, world);
        gLogReleases = true;
        if (way & 2) {
            object.T::~T();
        } else {
            ctx.Original<void(__thiscall *)(void *)>(facts.destructor)(memory);
        }
        gLogReleases = false;
        world.LogReferences();
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), name + ": blocks left, way " + N(way));
        if (way == 0) {
            expected = gLog;
        } else {
            SameLogs(ctx, name + " lifetime, way " + N(way), expected, gLog);
        }
    }
}

// Gives a reference member an object of its own, named after it.
template <class I> void Fill(World &world, cRZAutoRefCount<I> &member, const char *name)
{
    member = world.Make<Obj>(name).template As<I>();
}

inline void FillDialog(Dialog &dialog, World &world)
{
    Fill(world, dialog.mWindow, "window");
    Fill(world, dialog.mAcceptBtn, "accept");
    Fill(world, dialog.mCancelBtn, "cancel");
    Fill(world, dialog.mFont, "font");
    Fill(world, dialog.mScrollbarContainer, "container");
    Fill(world, dialog.mScrollbarArrows, "arrows");
    Fill(world, dialog.mScrollbarThumb, "thumb");
    Fill(world, dialog.mEnemyIcon, "enemy");
    Fill(world, dialog.mFriendIcon, "friend");
    Fill(world, dialog.mLoveIcon, "love");
    Fill(world, dialog.mCrushIcon, "crush");
    Fill(world, dialog.mPetFriendIcon, "petFriend");
    Dialog::EntryRef entry;
    for (const char *name : {"entryA", "entryB"}) {
        Fill(world, entry, name);
        dialog.mEntries.push_back(entry);
    }
    Fill(world, entry, "entryC");
    dialog.mEntriesById.emplace(1u, entry);
    for (cRZString &text : dialog.mTexts) text.mString = "a text too long for the string's own buffer";
}

// A new dialog's fields, but the ones the original leaves unset: the row height, and the base class's script.
inline void LogNewDialog(const Dialog &dialog, bool script)
{
    Log("state " + N(static_cast<int32_t>(dialog.mState)) + N(dialog.mShowing) +
        (script ? " script " + X(dialog.mScriptInstance) : "") + " window " + N(static_cast<bool>(dialog.mWindow)) +
        N(static_cast<bool>(dialog.mAcceptBtn)) + " target " + X(U(dialog.mTarget)) + " stack " +
        X(U(dialog.mStackObject)) + " entries " +
        N(static_cast<int32_t>(dialog.mEntries.size() + dialog.mEntriesById.size() + dialog.mProperties.mProperties.size())));
    for (uint32_t color : dialog.mColors.mText) Log("colour " + X(color));
    Log("selected row " + X(dialog.mColors.mSelectedRow));
    for (const cRZString &text : dialog.mTexts) Log("text '" + text.mString + "'");
}

inline void LogEntry(const std::string &name, cITSUIPhoneBookEntryNeighbor *e)
{
    if (!e) return Log(name + ": no entry");
    Log(name + ": " + N(static_cast<int32_t>(e->GetNeighborId())) + "/" + N(static_cast<int32_t>(e->GetFamilyId())) + " '" +
        e->GetFirstName()->ToChar() + "' '" + e->GetLastName()->ToChar() + "' '" + e->GetHouseholdName()->ToChar() + "' '" +
        e->GetExtraText()->ToChar() + "' " + N(e->GetUnidentified8C()) + N(e->GetUnidentified8D()) +
        N(e->GetUnidentified8E()) + N(e->GetUnidentified8F()) + " " + N(e->GetRelationshipScore()) + " " +
        N(e->GetSortValue()));
}

inline std::string Names(std::initializer_list<const void *> objects)
{
    std::string line = "has";
    for (const void *object : objects) line += " " + NameOf(U(object));
    return line;
}

inline void LogDialog(Dialog *dialog)
{
    Log("state " + N(static_cast<int32_t>(dialog->mState)) + (dialog->mShowing ? ", showing" : "") + ", script " +
        X(dialog->mScriptInstance) + ", target " + NameOf(U(dialog->mTarget)) + ", stack " + NameOf(U(dialog->mStackObject)));
    std::string line = "row height " + N(static_cast<int32_t>(dialog->mRowHeight)) + ", colours";
    for (uint32_t color : dialog->mColors.mText) line += " " + X(color);
    Log(line + " " + X(dialog->mColors.mSelectedRow));
    Log(Names({dialog->mWindow.Get(), dialog->mAcceptBtn.Get(), dialog->mCancelBtn.Get(), dialog->mFont.Get(),
               dialog->mScrollbarContainer.Get(), dialog->mScrollbarArrows.Get(), dialog->mScrollbarThumb.Get(),
               dialog->mEnemyIcon.Get(), dialog->mFriendIcon.Get(), dialog->mLoveIcon.Get(), dialog->mCrushIcon.Get(),
               dialog->mPetFriendIcon.Get()}));
    for (const Dialog::EntryRef &entry : dialog->mEntries) LogEntry("entry", entry.Get());
    line = "ids";
    for (const auto &entry : dialog->mEntriesById) line += " " + N(static_cast<int32_t>(entry.first));
    Log(line);
    for (const cRZString &text : dialog->mTexts) Log("text '" + text.mString + "'");
}

// The dialog bound to its objects and attached to its window.
template <class T> void Open(Subject<T> &dialog, PhoneWorld &world)
{
    gDialog = dialog.get();
    dialog->mTarget = world.target.template As<ifaces::cTSObject>();
    dialog->mStackObject = world.stackObject.template As<ifaces::cTSObject>();
    if (std::is_same_v<T, Dialog>) dialog->mScriptInstance = PhoneWorld::kBaseScript;
    Log("loaded " + N(dialog.template Call<bool>(30)));
}
template <class T> void OpenBeforeModal(Subject<T> &dialog, PhoneWorld &world)
{
    Open(dialog, world);
    Log("before modal " + N(dialog.template Call<bool>(28)));
}
template <class T> void Close(Subject<T> &dialog, PhoneWorld &world)
{
    WindowMessage message{};
    gLogReleases = true;
    Log("detached " + N(dialog.template Call<bool>(7, &world.dialog, &message)));
    gLogReleases = false;
}
template <class T> void AttachToNoWindow(Subject<T> &dialog, PhoneWorld &)
{
    WindowMessage message{};
    Log("attached " + N(dialog.template Call<bool>(6, static_cast<void *>(nullptr), &message)));
}

template <class T> void Command(Subject<T> &dialog, PhoneWorld &world, uint32_t command, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, command, id);
    const bool handled = dialog.template Call<bool>(13, &world.dialog, &message);
    Log("command " + X(command) + " " + X(id) + ": " + N(handled));
}
template <class T> void Click(Subject<T> &dialog, PhoneWorld &world, uint32_t id)
{
    Command(dialog, world, Dialog::kCommandButtonClick, id);
}
template <class T> void Select(Subject<T> &dialog, PhoneWorld &world, ListBox &list, int32_t row)
{
    list.selected = row;
    Command(dialog, world, Dialog::kCommandListSelection, list.window.id);
}
// Slot 25 with a window that is not there.
template <class T> void ClickWithoutWindow(Subject<T> &dialog, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, id);
    Log("without a window: " + N(dialog.template Call<bool>(25, static_cast<void *>(nullptr), &message)));
}

} // namespace phonedlg
