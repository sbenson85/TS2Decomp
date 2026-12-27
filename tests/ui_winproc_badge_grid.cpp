// Differential tests for the grid of talent badges (docs/subsystems/ui-game.md):
//   - cTSWinProcBadgeGrid       (0x174 bytes, vtables 0xdfc774, +8 0xdfc830, +0xc 0xdfc844, +0x160 0xdfc858)
//   - cTSWinProcBadgeThumbnail  (0x24 bytes, 0xdfc96c, +8 0xdfc9d4), a cell of the grid
//   - cTSWinProcBadgePopup      (0xd8 bytes, 0xdfc878, +8 0xdfc8f8)
// and the badges' helpers GetBadgeGuid, GetBadgeTitle and SameBadges.
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it (tests/ui_vacation_dialogs_fx.h); functions without a slot are called at their RVA, on our
// side through their hook row. The image functions (0x7444d5, 0x74206a, 0x741d03) and the UI scripts' loader (0xb41b50)
// are stood in on both sides; everything else runs, cTSWinProcGrid included, down to the fakes of the game's interfaces.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - 0x77e9c9 (at 0x77ea33), 0x77eefc (at 0x77efd0), 0x77ee77 (at 0x77ee92),
//     0x77f187 (at 0x77f1c6), 0x77f0ce (at 0x77f0d9):
//     getters without an effect are not compared, neither how often nor in which order they are asked; their answers
//     show in what the code does.
//   - 0x77e9c9 (Update) without a window or a badge hides the icon at 0x77eb29 without a check; run with an icon only.
//     Ours does nothing without one.
#include "ui_winproc_business_rewards_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using namespace rewfx;
using Grid = cTSWinProcBadgeGrid;
using Thumbnail = cTSWinProcBadgeThumbnail;
using BadgePopup = cTSWinProcBadgePopup;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcBadgeGrid+0", Grid::kOriginalVTable, &Grid::OwnVTable},
    {"cTSWinProcBadgeGrid+8", Grid::kOriginalGridVTable, &Grid::OwnGridVTable},
    {"cTSWinProcBadgeGrid+12", Grid::kOriginalMsgTargetVTable, &Grid::OwnMsgTargetVTable},
    {"cTSWinProcBadgeGrid+352", Grid::kOriginalFaceVTable, &Grid::OwnFaceVTable},
    {"cTSWinProcBadgeThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcBadgeThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
    {"cTSWinProcBadgePopup+0", BadgePopup::kOriginalVTable, &BadgePopup::OwnVTable},
    {"cTSWinProcBadgePopup+8", BadgePopup::kOriginalFaceVTable, &BadgePopup::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kGuids[] = {0x505fdc28, 0x705fdc8f, 0x905fdbb5, 0x505fdbc6, 0xb05fdc1b, 0x105fdc52,
                               0xd05fdb91, 0x1215a8c1, 0x12297157, 0xf3d9b8da, 0xd3db2a27};
constexpr uint32_t kGridScript = 0x5150;

// fakes: cITSBadge
struct Badge : Obj {
    uint32_t guid, level;
    Obj *object;
    Badge(const std::string &label, uint32_t itsGuid, uint32_t itsLevel, Obj *itsObject)
        : Obj(label), guid(itsGuid), level(itsLevel), object(itsObject)
    {
        Get<3>(guid);
        Get<4>(level);
        On<5, 1>([this](const uint32_t *a) { return Neighbor::Hand(a[0], name + " name"); });
        On<6, 1>([this](const uint32_t *a) { return Neighbor::Hand(a[0], name + " text"); });
        On<8, 1>([this](const uint32_t *a) { return Junk(Same(a[0])); });
        On<9, 1>([this](const uint32_t *a) { return Junk(!Same(a[0])); });
        GetObj<10>(object);
    }
    bool Same(uint32_t other) const
    {
        const auto *badge = reinterpret_cast<const Badge *>(other);
        return badge->guid == guid && badge->level == level;
    }
};

// The parts of a cell's window.
struct Cell {
    Win window;
    Bitmap mask, icon;
    Button button;
    Cell(const std::string &name, uint32_t id)
        : window(name, id), mask(name + ".mask", Thumbnail::kMask), icon(name + ".icon", Thumbnail::kIcon),
          button(name + ".button", Thumbnail::kButton)
    {
        window.width = 40, window.height = 44;
        icon.window.width = 32, icon.window.height = 36;
        window.children = {&mask, &icon, &button};
    }
};

struct BadgeWorld : FxWorld {
    Win grid{"grid", 1}, container{"container", 0x1000}, header{"header", 0x1007}, area{"area", 0x1006}, prev{"prev", 0x1004},
        next{"next", 0x1005};
    PopupParts popup{BadgePopup::kPicture, BadgePopup::kTitle, BadgePopup::kDescription};
    Buffer cellMask{"cellMask", 32, 36};
    Cell single{"cell", 0x99}; // for a thumbnail by itself
    std::vector<std::unique_ptr<Cell>> gridCells;
    std::function<void(Cell &)> tweakCell = [](Cell &) {};
    bool pictures = true;
    Badge *bronze, *silver, *gold, *sameAsBronze, *better, *none, *unknown, *bare;

    explicit BadgeWorld(difftest::Context &ctx) : FxWorld(ctx)
    {
        scripts[BadgePopup::kScriptInstance] = &popup.window;
        popup.window.children.insert(popup.window.children.begin(), {&popup.body, &popup.pointer});
        popup.pointer.top = 80, popup.pointer.width = 20, popup.pointer.height = 10;
        popup.Watch(*this);
        makePanel = [this] { return MakeCell(); };
        for (Win *window : {&grid, &container, &header, &area, &prev, &next}) Watch(*window);
        grid.children = {&container};
        container.children = {&header, &area, &prev, &next};
        header.parent = &container;
        container.width = grid.width = 100;
        area.left = 5, area.top = 6, area.width = 90, area.height = 60;
        header.screen[0] = 300, header.screen[1] = 200, header.screen[2] = 340, header.screen[3] = 220;
        main.width = 110; // room for two cells
        WatchCell(single);
        single.window.parent = &grid;
        watched.push_back(&cellMask);

        Obj *const object = &Make<Obj>("object"), *const otherObject = &Make<Obj>("otherObject");
        bronze = &Make<Badge>("bronze", kGuids[0], 1u, object);
        silver = &Make<Badge>("silver", kGuids[4], 2u, otherObject);
        gold = &Make<Badge>("gold", kGuids[10], 3u, object);
        sameAsBronze = &Make<Badge>("sameAsBronze", kGuids[0], 1u, object);
        better = &Make<Badge>("better", kGuids[0], 2u, object);
        none = &Make<Badge>("none", kGuids[1], 0u, object);
        unknown = &Make<Badge>("unknown", 0x1234u, 1u, object);
        bare = &Make<Badge>("bare", kGuids[2], 1u, nullptr);
        for (uint16_t entry = 0; entry < 40; ++entry) Text_(kTripGroup, 0x12f, entry, "badge text " + N(entry));

        thumbnails.On<32, 4>([this](const uint32_t *a) {
            Log("render(" + NameOf(a[0]) + "," + N(static_cast<int32_t>(a[3])) + ")");
            if (!pictures) return Put(a[2], nullptr), false;
            return Make<Buffer>("rendered " + NameOf(a[0]), 64, 48).Query(a[1], a[2]);
        });
        thumbnails.On<61, 7>([this](const uint32_t *a) {
            Log("scaled picture(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(static_cast<int32_t>(a[5])) + "," +
                N(a[6] & 0xff) + ")");
            if (!pictures) return Put(a[4], nullptr), false;
            return Make<Buffer>("picture of " + NameOf(a[0]) + N(a[5]), a[1], a[2]).Query(a[3], a[4]);
        });
    }
    void WatchCell(Cell &cell)
    {
        cell.mask.image = &cellMask;
        Watch(cell.window);
        for (Control *control : std::initializer_list<Control *>{&cell.mask, &cell.icon, &cell.button}) Watch(*control);
    }
    Win *MakeCell()
    {
        difftest::NotCounted quiet;
        gridCells.push_back(std::make_unique<Cell>("cell" + N(static_cast<int32_t>(gridCells.size() + 1)), 0x99));
        Cell &cell = *gridCells.back();
        WatchCell(cell);
        cell.window.parent = &grid;
        cell.window.screen[0] += static_cast<int32_t>(gridCells.size());
        cell.button.window.screen[0] += 100 * static_cast<int32_t>(gridCells.size());
        tweakCell(cell);
        return &cell.window;
    }
    BadgeList List(std::initializer_list<Badge *> badges)
    {
        BadgeList list;
        for (Badge *badge : badges) list.emplace_back(badge ? badge->As<cITSBadge>() : nullptr);
        return list;
    }
};

// The grid's window has no property child (0x3000), which cTSWinProcGrid would read (tests/ui_win_proc_grid_popup.cpp does).
bool __fastcall NoProperties(cTSUIPropertyTable *, void *, cIGZWin *, uint32_t) { return false; }
struct GridStands : Stands {
    shape::StandIn noProperties{0x744e87, &cTSUIPropertyTable::LoadFromChild, &NoProperties};
};

using Tweak = std::function<void(BadgeWorld &)>;
const Tweak kPlain = [](BadgeWorld &) {};

template <class T, class Scenario>
void CompareBadges(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                   Scenario scenario)
{
    Compare<T, BadgeWorld>(ctx, what, expected, tweak, scenario);
}

// The interfaces each face answers for, on an object that has a reference of its own.
template <class T> void LogInterfaces(Subject<T> &object, std::initializer_list<uint32_t> iids)
{
    object.template Call<uint32_t>(1);
    for (const FaceTable &face : FactsOf<T>().faces) {
        for (uint32_t iid : iids) {
            void *out = nullptr;
            const bool known = object.template CallFace<bool>(face.offset, 0, iid, &out);
            Log("+" + N(static_cast<int32_t>(face.offset)) + " " + X(iid) + ": " + N(known) +
                (out ? " +" + N(static_cast<int32_t>(U(out) - U(object.get()))) : ""));
            Log("without out: " + N(object.template CallFace<bool>(face.offset, 0, iid, static_cast<void **>(nullptr))));
            if (known) Log("references " + N(static_cast<int32_t>(object.template CallFace<uint32_t>(face.offset, 2))));
        }
        Log("references " + N(static_cast<int32_t>(object.template CallFace<uint32_t>(face.offset, 1))));
    }
}

void LogGrid(Grid *grid)
{
    std::string badges;
    for (const auto &badge : grid->mBadges) badges += " " + NameOf(U(badge.Get()));
    Log("badges" + badges + ", page " + N(static_cast<int32_t>(grid->mCurrentPage)) + ", cells " +
        N(static_cast<int32_t>(grid->mCells.size())) + " of " + N(static_cast<int32_t>(grid->mVisibleCellCount)) +
        ", script " + X(grid->mThumbnailScriptId) + ", popup " + N(static_cast<bool>(grid->mPopup)));
}
void Attach(Subject<Grid> &grid, BadgeWorld &world)
{
    Log("attached " + N(grid.CallFace<bool>(0x160, 3, &world.grid.gen, kGridScript)));
}
void SetBadges(Subject<Grid> &grid, const BadgeList &badges)
{
    grid.CallFace<void>(0x160, 4, &badges);
    LogGrid(grid.get());
}
void Detach(Subject<Grid> &grid, BadgeWorld &world)
{
    WindowMessage message{};
    Log("detached " + N(grid.Call<bool>(7, &world.grid, &message)));
    LogGrid(grid.get());
}
// The player clicks a cell's button; the message it posts then reaches the grid.
void ClickCell(Subject<Grid> &grid, BadgeWorld &world, size_t cell)
{
    Win &window = world.gridCells[cell]->button.window;
    WindowMessage click = Message(WindowMessage::kCommand, Thumbnail::kCommandButtonClick, Thumbnail::kButton);
    Log("clicked " + N(CallSlot<bool>(world.gridCells[cell]->window.proc, 3, &window, &click)));
    for (WindowMessage &message : world.posted) Log("told " + N(grid.Call<bool>(3, &world.grid, &message)));
    difftest::NotCounted quiet;
    world.posted.clear();
    world.posted.shrink_to_fit();
}

} // namespace

// ---- the badges ------------------------------------------------------------------------------------------------------

DIFF_TEST(TSBadgeHelpers_Guid, 0x77e871)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0x77e871);
    for (uint32_t kind : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 100u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
        const uint32_t a = original(kind), b = GetBadgeGuid(kind);
        ++ctx.cases;
        if (a != b || b != (kind < std::size(kGuids) ? kGuids[kind] : 0)) ctx.Fail("kind %u: %08x, ours %08x", kind, a, b);
    }
}

DIFF_TEST(TSBadgeHelpers_Title, 0x77e7b6)
{
    Stands stands;
    using Fn = cRZString(__cdecl *)(cITSBadge *);
    const Fn original = ctx.Original<Fn>(0x77e7b6);
    BadgeWorld world(ctx);
    for (uint32_t kind = 0; kind <= std::size(kGuids) + 1; ++kind) {
        const uint32_t unknown = kind == std::size(kGuids) ? 0x1234 : 0; // 0 is what GetBadgeGuid gives past the last
        for (uint32_t level = 0; level <= 3; ++level) {
            Badge badge("badge", kind < std::size(kGuids) ? kGuids[kind] : unknown, level, nullptr);
            std::string titles[2];
            for (int side = 0; side < 2; ++side) {
                difftest::AllocationCounter counter;
                {
                    const cRZString title = (side == 0 ? original : &GetBadgeTitle)(badge.As<cITSBadge>());
                    difftest::NotCounted quiet;
                    titles[side] = title.mString;
                }
                ++ctx.cases;
                if (counter.Blocks() != 0) ctx.Fail("kind %u: blocks left (side %d)", kind, side);
            }
            const bool named = kind < std::size(kGuids) && level != 0;
            const std::string expected = named ? "badge text " + N(static_cast<int32_t>(kind * 3 + level)) : "";
            ++ctx.cases;
            if (titles[0] != titles[1] || titles[1] != expected)
                ctx.Fail("kind %u, level %u: '%s', ours '%s'", kind, level, titles[0].c_str(), titles[1].c_str());
        }
    }
    ++ctx.cases;
    if (!original(nullptr).IsEmpty() || !GetBadgeTitle(nullptr).IsEmpty()) ctx.Fail("no badge has a title");
}

DIFF_TEST(TSBadgeHelpers_Same, 0x77e5cc)
{
    Stands stands; // the lists' allocator
    BadgeWorld w(ctx);
    const BadgeList lists[] = {
        w.List({}),
        w.List({w.bronze}),
        w.List({w.sameAsBronze}),
        w.List({w.better}),
        w.List({nullptr}),
        w.List({w.bronze, w.silver}),
        w.List({w.sameAsBronze, w.silver}),
        w.List({w.silver, w.bronze}),
        w.List({w.bronze, nullptr}),
        w.List({nullptr, w.silver}),
        w.List({w.bronze, w.silver, w.gold}),
    };
    using Fn = bool(__thiscall *)(const BadgeList *, const BadgeList *);
    const Fn functions[] = {ctx.Original<Fn>(0x77e5cc), reinterpret_cast<Fn>(hookedtable::HookAt(0x77e5cc)->replacement)};
    int same = 0;
    for (size_t i = 0; i < std::size(lists); ++i) {
        for (size_t j = 0; j < std::size(lists); ++j) {
            const bool a = functions[0](&lists[i], &lists[j]), b = functions[1](&lists[i], &lists[j]);
            ++ctx.cases;
            if (a != b || b != SameBadges(lists[i], lists[j])) ctx.Fail("lists %zu and %zu: %d, ours %d", i, j, a, b);
            same += a;
        }
    }
    ++ctx.cases;
    if (same != static_cast<int>(std::size(lists)) + 4) ctx.Fail("%d pairs are the same", same);
}

// ---- a cell ----------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcBadgeThumbnail_Lifetime, 0x77e3b7) // and 0x77e4f9, 0x77e67b, 0x77e984
{
    Stands stands;
    const auto fill = [](Thumbnail &thumbnail, World &world) {
        Fill(world, thumbnail.mWindow, "window");
        Fill(world, thumbnail.mIcon, "icon");
        Fill(world, thumbnail.mMaskPicture, "maskPicture");
        Fill(world, thumbnail.mMask, "mask");
        Fill(world, thumbnail.mButton, "button");
        Fill(world, thumbnail.mBadge, "badge");
    };
    CheckDeleting<Thumbnail>(ctx, "BadgeThumbnail", fill);
    CheckLifetime<Thumbnail>(
        ctx, "BadgeThumbnail", fill,
        [](const Thumbnail &thumbnail) {
            Log("state " + N(static_cast<bool>(thumbnail.mWindow)) + N(static_cast<bool>(thumbnail.mIcon)) +
                N(static_cast<bool>(thumbnail.mMaskPicture)) + N(static_cast<bool>(thumbnail.mMask)) +
                N(static_cast<bool>(thumbnail.mButton)) + N(static_cast<bool>(thumbnail.mBadge)));
        });
    CompareBadges<Thumbnail>(ctx, "thumbnail: interfaces", "0x3071b94f: 1 +8", kPlain,
                             [](Subject<Thumbnail> &thumbnail, BadgeWorld &) {
                                 LogInterfaces(thumbnail, {cITSWinProcBadgeThumbnail::kIid, cIGZWinProc::kIid, 1u, 0x999u});
                             });
}

DIFF_TEST(TSWinProcBadgeThumbnail_Update, 0x77e9c9) // and 0x77f187, 0x77f2e4; the folded 0x607543, 0x147a30
{
    Stands stands;
    const Variant<BadgeWorld> variants[] = {
        {"as it is", kPlain},
        {"no mask", [](BadgeWorld &w) { Remove(w.single.window, Thumbnail::kMask); }},
        {"a mask without a picture", [](BadgeWorld &w) { w.single.mask.image = nullptr; }},
        {"no button", [](BadgeWorld &w) { Remove(w.single.window, Thumbnail::kButton); }},
        {"no icon", [](BadgeWorld &w) { Remove(w.single.window, Thumbnail::kIcon); }},
        {"no pictures", [](BadgeWorld &w) { w.pictures = false; }},
    };
    for (const auto &variant : variants) {
        CompareBadges<Thumbnail>(
            ctx, std::string("thumbnail: ") + variant.name, "attached 1", variant.tweak,
            [](Subject<Thumbnail> &thumbnail, BadgeWorld &world) {
                WindowMessage message{};
                Log("attached " + N(thumbnail.Call<bool>(6, &world.single.window, &message)));
                Log("window " + NameOf(thumbnail.CallFace<uint32_t>(8, 5)));
                for (Badge *badge : {world.bronze, world.silver, world.none, world.unknown, world.bare, world.gold}) {
                    Log("badge " + badge->name);
                    thumbnail.CallFace<void>(8, 3, badge);
                    thumbnail.CallFace<void>(8, 4);
                }
                if (thumbnail->mIcon) {
                    Log("no badge");
                    thumbnail.CallFace<void>(8, 3, static_cast<void *>(nullptr));
                    thumbnail.CallFace<void>(8, 4);
                    Log("no window");
                    thumbnail.CallFace<void>(8, 3, world.bronze);
                    thumbnail->mWindow = nullptr;
                    thumbnail.CallFace<void>(8, 4);
                }
                gLogReleases = true;
                Log("detached " + N(thumbnail.Call<bool>(7, &world.single.window, &message)));
                gLogReleases = false;
                Log("window " + NameOf(thumbnail.CallFace<uint32_t>(8, 5)));
                Log("attached " + N(thumbnail.Call<bool>(6, static_cast<void *>(nullptr), &message)));
            });
    }

    // Ours alone: nothing to hide without an icon (the original crashes, see above).
    BadgeWorld world(ctx);
    Subject<Thumbnail> thumbnail(ctx, Route::kOurs);
    gLog.clear();
    thumbnail->Update();
    ++ctx.cases;
    if (!gLog.empty()) ctx.Fail("no icon: %s", gLog[0].c_str());
}

DIFF_TEST(TSWinProcBadgeThumbnail_Click, 0x77f26e)
{
    Stands stands;
    CompareBadges<Thumbnail>(
        ctx, "thumbnail: clicks", "winMgr.Post(grid,0x3,0x108d4a6f,silver,cell.button.win)", kPlain,
        [](Subject<Thumbnail> &thumbnail, BadgeWorld &world) {
            WindowMessage message{};
            Win *const button = &world.single.button.window;
            thumbnail.Call<bool>(6, &world.single.window, &message);
            thumbnail.CallFace<void>(8, 3, world.silver);
            for (uint32_t command : {Thumbnail::kCommandButtonClick + 0u, 7u}) {
                WindowMessage click = Message(WindowMessage::kCommand, command, Thumbnail::kButton);
                Log("clicked " + N(thumbnail.Call<bool>(13, button, &click)));
                Log("clicked " + N(thumbnail.Call<bool>(3, button, &click)));
            }
            world.single.window.parent = nullptr; // nobody to tell
            WindowMessage click = Message(WindowMessage::kCommand, Thumbnail::kCommandButtonClick, Thumbnail::kButton);
            Log("clicked " + N(thumbnail.Call<bool>(13, button, &click)));
            thumbnail.Call<bool>(7, &world.single.window, &message);
        });
}

// ---- the grid --------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcBadgeGrid_Lifetime, 0x77e2fa) // and 0x77e404, 0x77e637, 0x77e929
{
    GridStands stands;
    const auto fill = [](Grid &grid, World &world) {
        grid.mBadges.resize(3);
        Fill(world, grid.mBadges[0], "badge0");
        Fill(world, grid.mBadges[2], "badge2");
        Fill(world, grid.mPopup, "popup");
        Fill(world, grid.mWindow, "window");
    };
    CheckDeleting<Grid>(ctx, "BadgeGrid", fill);
    CheckLifetime<Grid>(
        ctx, "BadgeGrid", fill,
        [](const Grid &grid) {
            Log("badges " + N(static_cast<int32_t>(grid.mBadges.size())) + ", popup " + N(static_cast<bool>(grid.mPopup)) +
                ", window " + N(static_cast<bool>(grid.mWindow)) + ", flags " + X(grid.mFlags));
        });
    CompareBadges<Grid>(ctx, "grid: interfaces", "0x307220f9: 1 +352", kPlain, [](Subject<Grid> &grid, BadgeWorld &) {
        LogInterfaces(grid, {cITSWinProcBadgeGrid::kIid, cITSWinProcGrid::kIID, cIGZWinProc::kIid, 1u, 0x999u});
    });
}

DIFF_TEST(TSWinProcBadgeGrid_Badges, 0x77f0ce) // and 0x77e8fb, 0x77e69a, 0x77ee77, 0x77e6bf, 0x77f2af; the folded 0x669e54,
                                               // 0x5db0a4
{
    GridStands stands;
    const Variant<BadgeWorld> variants[] = {
        {"as it is", kPlain},
        {"room for all", [](BadgeWorld &w) { w.main.width = 1024; }},
        {"no pictures", [](BadgeWorld &w) { w.pictures = false; }},
        {"no controls", [](BadgeWorld &w) { w.grid.children.clear(); }},
        {"no script for the cells", [](BadgeWorld &w) { w.scriptsLoad = false; }},
        {"cells without masks", [](BadgeWorld &w) {
             w.tweakCell = [](Cell &cell) { Remove(cell.window, Thumbnail::kMask); };
         }},
    };
    for (const auto &variant : variants) {
        CompareBadges<Grid>(ctx, std::string("grid: ") + variant.name, "attached 1", variant.tweak,
                            [](Subject<Grid> &grid, BadgeWorld &world) {
                                Attach(grid, world);
                                LogGrid(grid.get());
                                Log("items " + N(static_cast<int32_t>(grid.Call<uint32_t>(25))));
                                if (!world.scriptsLoad) { // no cells, so no badges to put in them
                                    SetBadges(grid, {});
                                    Detach(grid, world);
                                    return;
                                }
                                SetBadges(grid, world.List({world.bronze, world.silver, world.gold}));
                                Log("items " + N(static_cast<int32_t>(grid.Call<uint32_t>(25))));
                                WindowMessage nextPage = Message(WindowMessage::kCommand, Grid::kCommandGrid, 0x1005);
                                Log("next " + N(grid.Call<bool>(3, &world.next, &nextPage)));
                                LogGrid(grid.get());
                                Log("the same: the page stays");
                                SetBadges(grid, world.List({world.sameAsBronze, world.silver, world.gold}));
                                Log("another level: from the start");
                                SetBadges(grid, world.List({world.better, world.silver, world.gold}));
                                Log("fewer");
                                SetBadges(grid, world.List({world.better}));
                                grid.CallFace<void>(0x160, 5);
                                Log("none");
                                grid.CallFace<void>(0x160, 6);
                                LogGrid(grid.get());
                                Detach(grid, world);
                            });
    }
    CompareBadges<Grid>(ctx, "grid: cleared on its second page", "cleared", kPlain, [](Subject<Grid> &grid, BadgeWorld &world) {
        Attach(grid, world);
        SetBadges(grid, world.List({world.bronze, world.silver, world.gold}));
        WindowMessage nextPage = Message(WindowMessage::kCommand, Grid::kCommandGrid, 0x1005);
        grid.Call<bool>(3, &world.next, &nextPage);
        LogGrid(grid.get());
        Log("cleared");
        grid.CallFace<void>(0x160, 6);
        LogGrid(grid.get());
        Detach(grid, world);
    });
    CompareBadges<Grid>(ctx, "grid: no window", "attached 0", kPlain, [](Subject<Grid> &grid, BadgeWorld &world) {
        Log("attached " + N(grid.CallFace<bool>(0x160, 3, static_cast<void *>(nullptr), kGridScript)));
        LogGrid(grid.get());
        grid.CallFace<void>(0x160, 5);
        SetBadges(grid, world.List({world.bronze}));
        grid->mCurrentPage = 3; // back to the first page, though there is no layout to update
        grid.CallFace<void>(0x160, 6);
        LogGrid(grid.get());
        Detach(grid, world);
    });
}

DIFF_TEST(TSWinProcBadgeGrid_Cells, 0x77ee77) // and 0x77e6bf by themselves
{
    GridStands stands;
    CompareBadges<Grid>(ctx, "grid: a cell", "the same 1", kPlain, [](Subject<Grid> &grid, BadgeWorld &world) {
        Attach(grid, world);
        {
            const BadgeList badges = world.List({world.bronze, world.silver});
            SetBadges(grid, badges);
        }
        Grid::GridCell cell;
        const auto fill = [&](const char *what) {
            for (uint32_t index : {0u, 1u, 2u, 0xffffffffu})
                Log(std::string(what) + " " + N(static_cast<int32_t>(index)) + ": " + N(grid.Call<bool>(27, &cell, index)));
        };
        fill("empty");
        const auto make = [&](Grid::GridCell &made) {
            Log("made " + N(grid.Call<bool>(28, &world.grid, &made)));
            Log(NameOf(U(made.mWindow.Get())) + N(static_cast<bool>(made.mWinProc)));
        };
        make(cell);
        void *procedure = nullptr; // the cell keeps the thumbnail by its first face
        Log("a procedure " + N(cell.mWinProc->QueryInterface(cIGZWinProc::kIid, &procedure)));
        Log("the same " + N(procedure == static_cast<void *>(cell.mWinProc.Get())));
        cell.mWinProc->Release();
        fill("filled");
        // Another window's procedure: not a thumbnail.
        Obj &other = world.Make<Obj>("other");
        cell.mWinProc = other.As<cIGZWinProc>();
        fill("another's");
        cell.mWinProc = nullptr;
        for (int variant = 0; variant < 3; ++variant) {
            Grid::GridCell failed;
            world.scriptsLoad = variant != 0;
            world.scriptsReport = variant != 1;
            if (variant == 2) world.makePanel = nullptr; // loaded, but without a window
            make(failed);
        }
        Detach(grid, world);
    });
}

DIFF_TEST(TSWinProcBadgeGrid_Popup, 0x77eefc) // and 0x77f245, 0x77f2af, 0x77f26e
{
    GridStands stands;
    const auto logPopup = [](Grid *grid) {
        BadgePopup *const popup = grid->mPopup.Get();
        if (!popup) return Log("no popup");
        Log("'" + popup->mTitle.mString + "' '" + popup->mDescription.mString + "' " + NameOf(U(popup->mImage.Get())) + " " +
            N(popup->mAnchorX) + "," + N(popup->mAnchorY) + "," + N(static_cast<int32_t>(popup->mAnchorWidth)) + " " +
            N(popup->mAvoidRect.left) + "," + N(popup->mAvoidRect.top) + "," + N(popup->mAvoidRect.right) + "," +
            N(popup->mAvoidRect.bottom));
    };
    CompareBadges<Grid>(ctx, "grid: clicks", "popupPicture.SetImage", kPlain, [&](Subject<Grid> &grid, BadgeWorld &world) {
        Attach(grid, world);
        SetBadges(grid, world.List({world.bronze, world.silver, world.gold}));
        // The first cell was made to be measured, the others are the grid's.
        for (size_t cell : {1u, 2u, 1u}) {
            ClickCell(grid, world, cell);
            logPopup(grid.get());
        }
        WindowMessage other = Message(WindowMessage::kCommand, 7, 9);
        Log("other " + N(grid.Call<bool>(13, &world.grid, &other)));
        Detach(grid, world); // and the popup's window with it
    });
    const Variant<BadgeWorld> variants[] = {
        {"as it is", kPlain},
        {"no script", [](BadgeWorld &w) {
             w.scripts.erase(BadgePopup::kScriptInstance);
             w.scriptsReport = false;
         }},
        {"no main window", [](BadgeWorld &w) { w.winMgr.On<3, 0>([](const uint32_t *) { return 0u; }); }},
        {"no window manager", [](BadgeWorld &w) { w.cells.Set(0x10f51ac, nullptr); }},
        {"no header", [](BadgeWorld &w) { Remove(w.container, Grid::kHeader); }},
        {"no pictures", [](BadgeWorld &w) { w.pictures = false; }},
    };
    for (const auto &variant : variants) {
        CompareBadges<Grid>(ctx, std::string("popup: ") + variant.name, "shown", variant.tweak,
                            [&](Subject<Grid> &grid, BadgeWorld &world) {
                                grid->mWindow = world.grid.As<ifaces::cIGZWin>();
                                const auto show = [&](Badge *badge, Win *window) {
                                    CallAt<void>(ctx, grid, 0x77eefc, badge, window);
                                    Log("shown " + (badge ? badge->name : "none"));
                                    logPopup(grid.get());
                                };
                                show(nullptr, &world.single.window); // no popup to hide yet
                                show(world.bronze, &world.single.window);
                                show(world.silver, nullptr); // beside the grid
                                show(nullptr, nullptr);      // hidden
                                show(world.bare, &world.single.window);
                                world.header.id = 5;
                                show(world.gold, &world.single.window); // hidden without the header
                                Detach(grid, world);
                            });
    }
}

DIFF_TEST(TSWinProcBadgePopup_LifetimeAndContent, 0x77eb52) // and 0x77e361, 0x77e474, 0x77e659; the folded 0x70eb5f,
                                                           // 0x77e8f5
{
    GridStands stands;
    CheckPopup<BadgePopup>(ctx, "BadgePopup", false);
}
