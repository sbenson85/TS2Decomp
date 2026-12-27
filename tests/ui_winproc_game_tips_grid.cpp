// Differential tests for the list of game tips in the options (docs/subsystems/ui-game.md, "Options and sub-panels"):
//   - cTSWinProcGameTipsGrid      (0x164 bytes, vtables 0xdfc3fc, +8 0xdfc4bc, +0xc 0xdfc4d0)
//   - cTSWinProcGameTipThumbnail  (0x18 bytes, 0xdfc4e4), a cell of the grid
//
// Each scenario runs on a grid that the original built and on ours, in a world of its own (tests/ui_vacation_dialogs_fx.h),
// and the logs must be the same. The slots are called through the object's tables, the constructor (0x77bf7a), SetTips
// (0x77c326) and GetSelectedTip (0x77c143) at their RVA, on our side through their hook rows. cTSWinProcGrid runs too; the
// scripts' loader and the cutting of a caption to its button (0x7446ac) are stood in on both sides.
//
// Getters without an effect are not compared, neither how often nor in which order they are asked: their answers show in
// what the code does. Not run: a selection without a list of tips (0x77c163 reads through null; the list is only dropped
// together with the selection).
//
// 0x77c1d8 narrowed: a null result pointer is not asked with, the base's 0xb6e041 writes through it unchecked.
#include "ui_winproc_business_rewards_fx.h"
#include "vt_pairs.h"

#include "ui/ElideText.h"
#include "ui/cTSWinProcGameTipsGrid.h"

#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using namespace rewfx;
using Grid = cTSWinProcGameTipsGrid;
using Thumbnail = cTSWinProcGameTipThumbnail;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcGameTipsGrid+0", Grid::kOriginalVTable, &Grid::OwnVTable},
    {"cTSWinProcGameTipsGrid+8", Grid::kOriginalGridVTable, &Grid::OwnGridVTable},
    {"cTSWinProcGameTipsGrid+12", Grid::kOriginalMsgTargetVTable, &Grid::OwnMsgTargetVTable},
    {"cTSWinProcGameTipThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPictureId = 2, kButtonId = 3; // cTSWinProcGridThumbnail's
constexpr uint32_t kNextButton = 0x1005;
constexpr int32_t kNone = -1;

void __cdecl StandElidedCaption(cIGZWin *window, const cIGZString *text, int32_t margin)
{
    Log("caption of " + NameOf(U(window)) + ": '" + text->ToChar() + "', margin " + N(margin));
}
// The grid's window has no property child (0x3000), which cTSWinProcGrid would read.
bool __fastcall NoProperties(cTSUIPropertyTable *, void *, cIGZWin *, uint32_t) { return false; }

struct TipStands : Stands {
    shape::StandIn noProperties{0x744e87, &cTSUIPropertyTable::LoadFromChild, &NoProperties};
    shape::StandIn caption{0x7446ac, &ui_text::SetElidedCaption, &StandElidedCaption};
};

// fakes: cITSGameTip
struct Tip : Obj {
    uint32_t id;
    std::string shortName, title;
    Tip(const std::string &label, uint32_t itsId, const std::string &itsShortName, const std::string &itsTitle)
        : Obj(label), id(itsId), shortName(itsShortName), title(itsTitle)
    {
        Get<3>(id);
        On<9, 1>([this](const uint32_t *a) { return Hand(a[0], shortName); });
        On<10, 1>([this](const uint32_t *a) { return Hand(a[0], title); });
    }
    // Also puts a text there when it answers no, which must not show.
    static uint32_t Hand(uint32_t out, const std::string &text)
    {
        reinterpret_cast<cIGZString *>(out)->FromChar(text.empty() ? "nothing" : text.c_str());
        return Junk(!text.empty());
    }
};

struct Cell {
    Win window;
    Bitmap picture;
    Button button;
    explicit Cell(const std::string &name)
        : window(name, 0x99), picture(name + ".picture", kPictureId), button(name + ".button", kButtonId)
    {
        window.width = 80, window.height = 20;
        window.children = {&picture, &button};
        button.window.parent = &window;
    }
};

struct TipsWorld : FxWorld {
    Win grid{"grid", 1}, container{"container", 0x1000}, header{"header", 0x1007}, area{"area", 0x1006}, prev{"prev", 0x1004},
        next{"next", kNextButton};
    Obj keyboard{"keyboard"};
    std::vector<std::unique_ptr<Cell>> cells_;
    std::function<void(Cell &)> tweakCell = [](Cell &) {};
    Tip *food, *fun, *sleep, *untitled;

    explicit TipsWorld(difftest::Context &ctx) : FxWorld(ctx)
    {
        makePanel = [this] { return MakeCell(); };
        for (Win *window : {&grid, &container, &header, &area, &prev, &next}) Watch(*window);
        grid.children = {&container};
        container.children = {&header, &area, &prev, &next};
        header.parent = &container;
        container.width = grid.width = 100;
        container.height = grid.height = 70;
        area.left = 5, area.top = 6, area.width = 90, area.height = 50; // room for two cells
        main.width = 110;
        winMgr.On<39, 0>([this](const uint32_t *) { return U(&keyboard); });
        keyboard.On<5, 0>([](const uint32_t *) { return 0u; });
        food = &Make<Tip>("food", 0x101u, "Food", "All about food");
        fun = &Make<Tip>("fun", 0x102u, "", "All about fun, a title too long for the string's own buffer");
        sleep = &Make<Tip>("sleep", 0x103u, "A short name that is too long for the string's own buffer", "");
        untitled = &Make<Tip>("untitled", 0x104u, "", "");
    }
    Win *MakeCell()
    {
        difftest::NotCounted quiet;
        cells_.push_back(std::make_unique<Cell>("cell" + N(static_cast<int32_t>(cells_.size() + 1))));
        Cell &cell = *cells_.back();
        Watch(cell.window);
        Watch(cell.picture);
        Watch(cell.button);
        cell.window.parent = &grid;
        tweakCell(cell);
        return &cell.window;
    }
    GameTipList List(std::initializer_list<Tip *> tips)
    {
        difftest::NotCounted quiet;
        GameTipList list;
        for (Tip *tip : tips) list.emplace_back(tip ? tip->As<cITSGameTip>() : nullptr);
        return list;
    }
};

// A grid on one of the two sides, in a block of its own.
class Side {
public:
    Side(difftest::Context &ctx, bool ours, Win *window) : mCtx(ctx), mOurs(ours)
    {
        mMemory = static_cast<uint8_t *>(::operator new(sizeof(Grid)));
        std::memset(mMemory, 0, sizeof(Grid));
        Obj *const gen = window ? &window->gen : nullptr;
        void *const made = reinterpret_cast<void *(__thiscall *)(void *, void *)>(At(0x77bf7a))(mMemory, gen);
        if (made != mMemory) Log("the constructor returns something else");
    }
    ~Side() { Delete(1); }
    Side(const Side &) = delete;
    Side &operator=(const Side &) = delete;

    void *Delete(uint32_t flags)
    {
        if (!mMemory) return nullptr;
        void *const result = CallSlot<void *>(mMemory, 5, flags);
        if (flags & 1) mMemory = nullptr;
        return result;
    }
    Grid *operator->() { return reinterpret_cast<Grid *>(mMemory); }
    template <class R, class... A> R Call(unsigned slot, A... a) { return CallSlot<R>(mMemory, slot, a...); }
    void UpdateLayout() { CallSlot<void>(mMemory + 8, 3); }

    void SetTips(GameTipList *tips, bool update)
    {
        reinterpret_cast<void(__thiscall *)(void *, void *, uint32_t)>(At(0x77c326))(mMemory, tips, Junk(update));
        LogState();
    }
    void LogSelected()
    {
        Log("selected tip " + NameOf(U(reinterpret_cast<void *(__thiscall *)(void *)>(At(0x77c143))(mMemory))));
    }
    void LogState()
    {
        Grid *const grid = operator->();
        std::string selected;
        for (uint32_t id : grid->mSelectedIds) selected += " " + X(id);
        Log("list " + N(grid->mTips != nullptr) + ", items " + N(static_cast<int32_t>(Call<uint32_t>(25))) + ", page " +
            N(static_cast<int32_t>(grid->mCurrentPage)) + ", cells " + N(static_cast<int32_t>(grid->mCells.size())) + " of " +
            N(static_cast<int32_t>(grid->mVisibleCellCount)) + ", flags " + X(grid->mFlags) + ", selected" + selected +
            ", window " + NameOf(U(grid->mWindow.Get())));
        LogSelected();
    }
    uint8_t *memory() { return mMemory; }

private:
    void *At(uint32_t rva)
    {
        if (!mOurs) return mCtx.image.At<void>(rva);
        const HookSpec *const hook = hookedtable::HookAt(rva);
        if (!hook) std::abort(); // no such row: the test is wrong
        return hook->replacement;
    }

    difftest::Context &mCtx;
    const bool mOurs;
    uint8_t *mMemory;
};

using Tweak = std::function<void(TipsWorld &)>;
const Tweak kPlain = [](TipsWorld &) {};

// Runs `scenario(world, ours)` for each side and compares the logs; the original's must hold `expected`.
template <class Scenario>
void CompareTips(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                 Scenario scenario)
{
    std::vector<std::string> original;
    for (const bool ours : {false, true}) {
        TipsWorld world(ctx);
        tweak(world);
        gLog.clear();
        difftest::AllocationCounter counter;
        scenario(world, ours);
        const int blocks = static_cast<int>(counter.Blocks());
        world.LogReferences();
        ++ctx.cases;
        if (blocks != 0) ctx.Fail("%s: %d blocks left (ours %d)", what.c_str(), blocks, ours);
        if (ours) {
            SameLogs(ctx, what, original, gLog);
            continue;
        }
        original = gLog;
        bool found = false;
        for (const std::string &line : original) found = found || line.find(expected) != std::string::npos;
        ++ctx.cases;
        if (!found) ctx.Fail("%s: the original's log has no '%s'", what.c_str(), expected.c_str());
    }
}

// `mayOmitOut`: whether the original checks for a null out pointer (a cell doesn't).
void LogInterfaces(void *object, bool mayOmitOut, std::initializer_list<uint32_t> faces, std::initializer_list<uint32_t> iids)
{
    CallSlot<uint32_t>(object, 1);
    for (uint32_t offset : faces) {
        void *const face = static_cast<uint8_t *>(object) + offset;
        for (uint32_t iid : iids) {
            void *out = nullptr;
            const bool known = CallSlot<bool>(face, 0, iid, &out);
            Log("+" + N(static_cast<int32_t>(offset)) + " " + X(iid) + ": " + N(known) +
                (out ? " +" + N(static_cast<int32_t>(U(out) - U(object))) : ""));
            if (mayOmitOut) Log("without out: " + N(CallSlot<bool>(face, 0, iid, static_cast<void **>(nullptr))));
            if (known) Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 2))));
        }
    }
}

WindowMessage Click(uint32_t control) { return Message(WindowMessage::kCommand, Grid::kCommandGrid, control); }

} // namespace

DIFF_TEST(TSWinProcGameTipsGrid_Lifetime, 0x77bf7a) // and 0x77c021, 0x77c059, 0x77c202
{
    TipStands stands;
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        CompareTips(ctx, "deleted with flags " + N(static_cast<int32_t>(flags)), (flags & 1) ? "freed 1" : "freed 0", kPlain,
                    [&](TipsWorld &world, bool ours) {
                        Side grid(ctx, ours, nullptr);
                        grid.LogState();
                        Fill(world, grid->mWindow, "window");
                        grid->mSelectedIds.insert(5);
                        uint8_t *const memory = grid.memory();
                        difftest::FreeRecorder frees;
                        gLogReleases = true;
                        const bool itself = grid.Delete(flags) == memory;
                        gLogReleases = false;
                        frees.Stop();
                        Log("itself " + N(itself) + ", freed " + N(frees.Freed(memory)));
                        if (flags & 1) return;
                        // What is left is a block; make it a grid again for its end.
                        ::new (static_cast<void *>(memory)) Grid(nullptr);
                    });
    }
    CompareTips(ctx, "interfaces", "0xf18ac7cd: 1 +0", kPlain, [&](TipsWorld &, bool ours) {
        Side grid(ctx, ours, nullptr);
        LogInterfaces(grid.memory(), true, {0, 8, 0xc},
                      {Grid::kIID, cITSWinProcGrid::kIID, cIGZWinProc::kIid, cIGZMessageTarget::kIid, 1u, 0x999u});
    });
}

DIFF_TEST(TSWinProcGameTipsGrid_Tips, 0x77c326) // and 0x77c143, 0x77c2c0, 0x77c342, 0x77c0dd, 0x77c07b; the folded
                                                // 0x77c12d, 0x77c3c5, 0x77c3da
{
    TipStands stands;
    const Variant<TipsWorld> variants[] = {
        {"as it is", kPlain},
        {"room for all", [](TipsWorld &w) { w.area.height = w.container.height = w.grid.height = 400; }},
        {"no controls", [](TipsWorld &w) { w.grid.children.clear(); }},
        {"cells without a button", [](TipsWorld &w) {
             w.tweakCell = [](Cell &cell) { Remove(cell.window, kButtonId); };
         }},
    };
    for (const auto &variant : variants) {
        CompareTips(ctx, std::string("tips: ") + variant.name, "selected 0x101", variant.tweak,
                    [&](TipsWorld &world, bool ours) {
                        Side grid(ctx, ours, &world.grid);
                        grid.LogState();
                        GameTipList tips = world.List({world.food, world.fun, world.sleep, world.untitled});
                        GameTipList others = world.List({world.sleep, world.fun}), none, empty = world.List({nullptr});
                        Log("not yet laid out");
                        grid.SetTips(&tips, false);
                        Log("laid out");
                        grid.UpdateLayout();
                        grid.LogState();
                        Log("the next page");
                        WindowMessage next = Click(kNextButton);
                        Log("next " + N(grid.Call<bool>(3, &world.next, &next)));
                        grid.LogState();
                        Log("the last one selected: it stays so");
                        Log("select " + N(grid->SetItemSelected(0x103, true, false, true)));
                        grid.SetTips(&tips, true);
                        Log("others");
                        grid.SetTips(&others, true);
                        Log("without the selected one");
                        Log("select " + N(grid->SetItemSelected(0x102, true, false, true)));
                        GameTipList rest = world.List({world.untitled, world.food});
                        grid.SetTips(&rest, true);
                        Log("none");
                        grid.SetTips(&none, true);
                        grid.SetTips(&tips, true);
                        Log("no list");
                        grid->mSelectedIds.clear();
                        grid.SetTips(nullptr, true);
                        grid.SetTips(&tips, true);
                        WindowMessage message{};
                        Log("detached " + N(grid.Call<bool>(7, &world.grid, &message)));
                        grid.LogState();
                        Log("attached " + N(grid.Call<bool>(6, static_cast<void *>(nullptr), &message) ? 1 : 0));
                        for (GameTipList *list : {&tips, &others, &none, &empty, &rest}) {
                            difftest::NotCounted quiet;
                            GameTipList().swap(*list);
                        }
                    });
    }
    // An empty place in the list is passed over by the search.
    CompareTips(ctx, "a list with a gap", "index of 0x101: 1", kPlain, [&](TipsWorld &world, bool ours) {
        Side grid(ctx, ours, nullptr);
        GameTipList tips = world.List({nullptr, world.food, world.fun, world.food});
        grid.SetTips(&tips, false);
        for (uint32_t id : {0x101u, 0x102u, 0x103u, 0u, 0xffffffffu}) {
            Log("index of " + X(id) + ": " + N(static_cast<int32_t>(grid.Call<uint32_t>(31, id))));
            Log("valid " + N(grid.Call<bool>(32, id)));
        }
        grid.SetTips(nullptr, false);
        Log("index " + N(static_cast<int32_t>(grid.Call<uint32_t>(31, 0x101u))) + ", valid " +
            N(grid.Call<bool>(32, 0x101u)));
        difftest::NotCounted quiet;
        GameTipList().swap(tips);
    });
}

DIFF_TEST(TSWinProcGameTipsGrid_Click, 0x77c11e)
{
    TipStands stands;
    CompareTips(ctx, "a click", "post to grid: 0x71671814 0x10", kPlain, [&](TipsWorld &world, bool ours) {
        Side grid(ctx, ours, &world.grid);
        GameTipList tips = world.List({world.food, world.fun, world.sleep});
        grid.SetTips(&tips, true);
        Log("select " + N(grid->SetItemSelected(0x102, true, false, true)));
        grid.LogSelected(); // the cell shows another
        for (size_t i = 0; i < world.cells_.size(); ++i) {
            Cell &cell = *world.cells_[i];
            if (!cell.window.proc) continue;
            Log("cell " + N(static_cast<int32_t>(i)));
            // The thumbnail tells the grid's window which item was chosen: by the tip's id.
            WindowMessage click = Message(WindowMessage::kCommand, Grid::kCommandGrid, kButtonId);
            world.winMgr.On<13, 2>([&](const uint32_t *a) {
                auto *const words = reinterpret_cast<const WindowMessage *>(a[1]);
                Log("post to " + NameOf(a[0]) + ": " + X(words->id) + " " + X(uint32_t(words->param1)) + " " +
                    X(uint32_t(words->param2)) + " " + X(uint32_t(words->param3)));
                difftest::NotCounted quiet;
                world.posted.push_back(*words);
                return 1u;
            });
            Log("clicked " + N(CallSlot<bool>(cell.window.proc, 3, &cell.button.window, &click)));
            for (size_t next = 0; next < world.posted.size(); ++next) { // (the grid posts more while it is told)
                WindowMessage message = world.posted[next];
                if (message.id == Grid::kMsgSelectionChanged) continue;
                Log("told " + N(grid.Call<bool>(3, &world.grid, &message)));
            }
            world.posted.clear();
            grid.LogState();
        }
        difftest::NotCounted quiet;
        std::vector<WindowMessage>().swap(world.posted);
        GameTipList().swap(tips);
    });
}

DIFF_TEST(TSWinProcGameTipThumbnail, 0x77c240) // and 0x77c305, 0x77c342, 0x77c08d, 0x77c1d8, 0x77bfdd, 0x77c03a, 0x77c11e
{
    TipStands stands;
    CompareTips(ctx, "a cell", "caption of cell1.button.win: 'Food', margin 20", kPlain, [&](TipsWorld &world, bool ours) {
        Side grid(ctx, ours, nullptr);
        GameTipList tips = world.List({world.food, world.fun, nullptr, world.untitled, world.sleep});
        grid.SetTips(&tips, false);
        Grid::GridCell cell;
        const auto populate = [&](const char *what) {
            for (uint32_t index = 0; index < 7; ++index)
                Log(std::string(what) + " " + N(static_cast<int32_t>(index)) + ": " + N(grid.Call<bool>(27, &cell, index)));
        };
        populate("an empty cell");
        Log("made " + N(grid.Call<bool>(28, &world.grid, &cell)));
        LogInterfaces(cell.mWinProc.Get(), false, {0}, {Thumbnail::kIID, Thumbnail::kIID + 1, 0x11670ab9u, cIGZWinProc::kIid, 1u});
        cell.mWinProc->Release();
        auto *const thumbnail = reinterpret_cast<Thumbnail *>(cell.mWinProc.Get());
        for (uint32_t index : {2u, 0u, 1u, 3u, 4u, 5u, 2u}) {
            Log("tip " + N(static_cast<int32_t>(index)) + ": " + N(grid.Call<bool>(27, &cell, index)));
            Log("item " + X(CallSlot<uint32_t>(thumbnail, 25)) + " " + X(CallSlot<uint32_t>(thumbnail, 26)) + " " +
                NameOf(U(thumbnail->mTip.Get())));
        }
        Log("without a button");
        thumbnail->mButton = nullptr;
        Log("tip: " + N(grid.Call<bool>(27, &cell, 0u)));
        // Not refreshed: only the tip changes (0x77c305 by itself).
        if (ours) thumbnail->SetTip(world.fun->As<cITSGameTip>(), false);
        else ctx.Original<void(__thiscall *)(void *, void *, uint32_t)>(0x77c305)(thumbnail, world.fun, Junk(false));
        Log("now " + NameOf(U(thumbnail->mTip.Get())));
        // Another window's procedure is no thumbnail.
        Obj &other = world.Make<Obj>("other");
        cRZAutoRefCount<cIGZWinProc> kept(cell.mWinProc);
        cell.mWinProc = other.As<cIGZWinProc>();
        populate("another's cell");
        cell.mWinProc = nullptr;
        gLogReleases = true;
        kept = nullptr; // the last reference: the cell's window doesn't count one here
        gLogReleases = false;
        difftest::NotCounted quiet;
        GameTipList().swap(tips);
    });
    for (uint32_t flags : {0u, 1u}) {
        CompareTips(ctx, "a cell deleted with flags " + N(static_cast<int32_t>(flags)), "tip released", kPlain,
                    [&](TipsWorld &world, bool ours) {
                        Side grid(ctx, ours, nullptr);
                        void *const thumbnail = grid.Call<void *>(46);
                        auto *const fields = static_cast<Thumbnail *>(thumbnail);
                        Log("new: item " + X(CallSlot<uint32_t>(thumbnail, 25)) + ", fields " +
                            N(fields->mWindow.Get() || fields->mPicture.Get() || fields->mButton.Get() || fields->mTip.Get()));
                        Fill(world, fields->mWindow, "window");
                        Fill(world, fields->mPicture, "picture");
                        Fill(world, fields->mButton, "button");
                        Fill(world, fields->mTip, "tip");
                        difftest::FreeRecorder frees;
                        gLogReleases = true;
                        const bool itself = CallSlot<void *>(thumbnail, 5, flags) == thumbnail;
                        gLogReleases = false;
                        frees.Stop();
                        Log("itself " + N(itself) + ", freed " + N(frees.Freed(thumbnail)));
                        if (!(flags & 1)) ::operator delete(thumbnail);
                    });
    }
}
