// Differential tests for the pictures in a directory, to choose one for a custom painting
// (src/ui/cTSWinProcFileThumbnailGrid.h): cPictureFile (0x30 bytes), cTSWinProcFileThumbnail (0x24 bytes, vtable 0xe011e0)
// and cTSWinProcFileThumbnailGrid (0x1a0 bytes, vtables 0xe010f8, +8 0xe011b8, +0xc 0xe011cc).
//
// Each scenario runs on an object of the original's and on ours, in a world of its own
// (tests/ui_business_painting_dialogs_fx.h), and the logs must be the same. cTSWinProcGrid2 and cTSWinProcGrid run too.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. This
//     includes what is asked of the file system.
//   - 0x7c460e (the grid's constructor) leaves +0x198 as the block had it (it goes on from +0x194 to +0x19c at 0x7c466f),
//     and nothing reads it; ours makes it 0. The test builds over zeros.
//   - 0x7c52d8 reads past the end of its list of paths when a selected id is no file's (0x7c54eb, as often as there are
//     ids); a selection goes with its files here (DEVIATION(ub-fix) in the source).
//   - 0x7c4dbe reads through a null picture (0x7c4f16, hiding it) or sign (0x7c4e95) unchecked: a cell here has both.
#include "ui_business_painting_dialogs_fx.h"
#include "vt_pairs.h"

#include "misc/ClassesRound3.h"

using namespace paintfx;
using Grid = cTSWinProcFileThumbnailGrid;
using Thumbnail = cTSWinProcFileThumbnail;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcFileThumbnailGrid+0", Grid::kOriginalVTable, &Grid::OwnVTable},
    {"cTSWinProcFileThumbnailGrid+8", Grid::kOriginalGridVTable, &Grid::OwnGridVTable},
    {"cTSWinProcFileThumbnailGrid+12", Grid::kOriginalMsgTargetVTable, &Grid::OwnMsgTargetVTable},
    {"cTSWinProcFileThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const std::function<void(GridWorld &)> kPlain = [](GridWorld &) {};

std::string FileText(const cPictureFile &file)
{
    struct Fields { // cPictureFile's own are private
        cRZString path;
        uint32_t time;
        Obj *thumbnail;
        int32_t width, height;
    };
    static_assert(sizeof(Fields) == sizeof(cPictureFile));
    const Fields &fields = reinterpret_cast<const Fields &>(file);
    return std::string("'") + fields.path.ToChar() + "' " + N(static_cast<int32_t>(fields.time)) + " " +
           NameOf(U(fields.thumbnail)) + " " + N(fields.width) + "x" + N(fields.height);
}

// A grid on one of the two sides, in a block of its own.
class Side {
public:
    Side(difftest::Context &ctx, bool ours) : mCtx(ctx), mOurs(ours)
    {
        mMemory = static_cast<uint8_t *>(::operator new(sizeof(Grid)));
        std::memset(mMemory, 0, sizeof(Grid));
        if (ours) {
            ::new (static_cast<void *>(mMemory)) Grid;
        } else if (CallOriginal<void *>(ctx, 0x7c460e, mMemory) != mMemory) {
            Log("the constructor returns something else");
        }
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

    void Attach(Win &window)
    {
        WindowMessage message{};
        Log("attached " + N(Call<bool>(6, &window, &message)));
    }
    void SetDirectory(const char *directory, bool append, cTSImgFileFilter *filter)
    {
        Log(std::string("--- ") + directory + (append ? ", appended" : ""));
        const cRZString text(directory);
        if (mOurs) operator->()->SetDirectory(text, append, filter);
        else CallOriginal<void>(mCtx, 0x7c51ff, mMemory, static_cast<const cIGZString *>(&text), Junk(append), filter);
        LogState();
    }
    void SetLimits(cIGZGimexFactory *loader, uint32_t bytes, int32_t width, int32_t height)
    {
        Grid *const grid = operator->();
        if (mOurs) {
            grid->SetImageLoader(loader);
            grid->SetMaxFileSize(bytes);
            grid->SetMaxWidth(width);
            grid->SetMaxHeight(height);
            return;
        }
        CallOriginal<void>(mCtx, 0x7c4fda, mMemory, loader);
        CallOriginal<void>(mCtx, 0x7c4ff0, mMemory, bytes);
        CallOriginal<void>(mCtx, 0x7c4ffd, mMemory, width);
        CallOriginal<void>(mCtx, 0x53d980, mMemory, height);
    }
    void LogSelected()
    {
        for (bool isTooBig : {false, true}) { // left as it is without a file
            cRZString path("none");
            const bool found = mOurs ? operator->()->GetSelectedFile(&path, &isTooBig)
                                     : CallOriginal<bool>(mCtx, 0x7c4b82, mMemory, static_cast<cIGZString *>(&path), &isTooBig);
            Log("selected file " + N(found) + " '" + path.ToChar() + "' too big " + N(isTooBig));
        }
    }
    void LogState()
    {
        Grid *const grid = operator->();
        std::string selected;
        for (uint32_t id : grid->mSelectedIds) selected += " " + X(id);
        Log("directory '" + std::string(grid->mDirectory.ToChar()) + "', items " + N(static_cast<int32_t>(Call<uint32_t>(25))) +
            ", page " + N(static_cast<int32_t>(grid->mCurrentPage)) + ", cells " + N(static_cast<int32_t>(grid->mCells.size())) +
            " of " + N(static_cast<int32_t>(grid->mVisibleCellCount)) + ", selected" + selected);
        for (const cPictureFile &file : grid->mFiles) Log("  " + FileText(file));
        LogSelected();
    }
    uint8_t *memory() { return mMemory; }

private:
    difftest::Context &mCtx;
    const bool mOurs;
    uint8_t *mMemory;
};

template <class Scenario>
void CompareGrid(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(GridWorld &)> &tweak, Scenario scenario)
{
    Both<GridWorld>(ctx, what, expected, tweak, scenario);
}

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

constexpr char kPaint[] = "C:\\Paint\\", kOther[] = "C:\\Other\\", kBarn[] = "C:\\Paint\\barn.png",
               kDog[] = "C:\\Paint\\dog.bmp", kNotes[] = "C:\\Paint\\notes.txt", kElk[] = "C:\\Other\\elk.png";

// A cPictureFile on one of the two sides.
class FileSide {
public:
    FileSide(difftest::Context &ctx, bool ours, const char *path) : mCtx(ctx), mOurs(ours)
    {
        std::memset(mMemory, 0xcd, sizeof mMemory);
        if (path) {
            const cRZString text(path);
            if (ours) ::new (static_cast<void *>(mMemory)) cPictureFile(text);
            else CallOriginal<void *>(ctx, 0x7c455b, mMemory, &text);
        } else {
            if (ours) ::new (static_cast<void *>(mMemory)) cPictureFile;
            else CallOriginal<void *>(ctx, 0x7c45a1, mMemory);
        }
        LogState("new");
    }
    FileSide(const FileSide &other) : mCtx(other.mCtx), mOurs(other.mOurs)
    {
        std::memset(mMemory, 0xcd, sizeof mMemory);
        if (mOurs) ::new (static_cast<void *>(mMemory)) cPictureFile(other.file());
        else CallOriginal<void *>(mCtx, 0x7c44ee, mMemory, &other.file());
        LogState("copy");
    }
    FileSide &operator=(const FileSide &) = delete;
    ~FileSide()
    {
        if (mOurs) file().~cPictureFile();
        else CallOriginal<void>(mCtx, 0x7c4696, mMemory);
    }
    void Update(const char *path)
    {
        const cRZString text(path);
        if (mOurs) file().Update(text);
        else CallOriginal<void>(mCtx, 0x7c5104, mMemory, &text);
        LogState("updated");
    }
    void Read(Obj *loader)
    {
        if (mOurs) file().ReadSize(loader ? loader->As<cIGZGimexFactory>() : nullptr);
        else CallOriginal<void>(mCtx, 0x7c5561, mMemory, loader);
        Log("bytes " + N(mOurs ? file().GetFileSize() : CallOriginal<int32_t>(mCtx, 0x7c4b67, mMemory)));
        LogState("read");
    }
    void Draw(int32_t width, int32_t height)
    {
        void *const drawn = mOurs ? file().GetThumbnail(width, height)
                                  : CallOriginal<void *>(mCtx, 0x7c4bc9, mMemory, width, height);
        LogState(("drawn " + NameOf(U(drawn))).c_str());
    }
    void LogState(const char *what) { Log(std::string(what) + ": " + FileText(file())); }

private:
    cPictureFile &file() { return *reinterpret_cast<cPictureFile *>(mMemory); }
    const cPictureFile &file() const { return *reinterpret_cast<const cPictureFile *>(mMemory); }

    difftest::Context &mCtx;
    const bool mOurs;
    alignas(8) uint8_t mMemory[sizeof(cPictureFile)];
};

} // namespace

// ---- a file ----------------------------------------------------------------------------------------------------------

DIFF_TEST(PictureFile, 0x7c5104) // and 0x7c44ee, 0x7c455b, 0x7c45a1, 0x7c4696, 0x7c4c43, 0x7c4a0b, 0x7c4a66, 0x7c4ca0,
                                 // 0x7c5561, 0x7c4b67, 0x7c4bc9, 0x7c4f38, 0xb71870, 0xb71850, 0xb71620
{
    PictureStands stands;
    CompareGrid(ctx, "no file", "drawn null", kPlain, [&](GridWorld &world, bool ours) {
        FileSide empty(ctx, ours, nullptr), gone(ctx, ours, "C:\\Paint\\gone.png");
        for (FileSide *file : {&empty, &gone}) {
            file->Draw(40, 30);
            file->Read(&world.loader);
        }
    });
    CompareGrid(ctx, "a file", "image1.Init(20,30,9,32)", kPlain, [&](GridWorld &world, bool ours) {
        FileSide file(ctx, ours, kBarn);
        file.Read(nullptr);
        file.Read(&world.loader);
        file.Read(&world.loader); // known
        file.Draw(40, 30);
        file.Draw(40, 30); // kept
        file.Draw(20, 30);
        file.Draw(20, 10);
        { FileSide copy(file); }
        file.Update(kBarn);
        world.FileAt(kBarn)->time = 2000;
        file.Draw(20, 10); // drawn again; its size is not known any more
        file.Read(&world.loader);
        world.FileAt(kBarn)->time = 3000;
        file.Update(kBarn);
        file.Read(&world.loader);
        file.Draw(20, 10);
        world.AddFile({kDog + std::string("2"), 3000, 5, 6, 7});
        file.Update((kDog + std::string("2")).c_str()); // changed at the same time
        file.Update(kDog);
        file.Read(&world.loader);
        file.Update(kNotes); // no picture
        file.Read(&world.loader);
        file.Draw(20, 10);
        file.Update(kBarn);
        file.Read(&world.loader);
        file.Draw(20, 10);
        world.Delete(kBarn);
        file.Read(&world.loader);
        file.Draw(20, 10);
        file.Update(kDog);
        file.Read(&world.loader);
        file.Draw(20, 10);
        world.Delete(kDog);
        file.Update(kDog);
    });
    // One of the two alone counts as unknown.
    CompareGrid(ctx, "a flat picture", "loader.GetImageSize", [](GridWorld &w) { w.files[0].height = 0; },
                [&](GridWorld &world, bool ours) {
                    FileSide file(ctx, ours, kBarn);
                    file.Read(&world.loader);
                    file.Read(&world.loader);
                    world.files[0].width = 0, world.files[0].height = 7;
                    file.Read(&world.loader);
                    file.Read(&world.loader);
                    world.Delete(kBarn);
                    file.Read(&world.loader); // the one it had is forgotten
                });
}

// ---- the grid --------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcFileThumbnailGrid_Lifetime, 0x7c460e) // and 0x7c4751, 0x7c4806, 0x7c4d80, 0x7c47cc
{
    PictureStands stands;
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        CompareGrid(ctx, "deleted with flags " + N(flags), (flags & 1) ? "freed 1" : "freed 0", kPlain,
                    [&](GridWorld &world, bool ours) {
                        Side grid(ctx, ours);
                        grid.LogState();
                        Log("limits " + N(grid->mMaxFileSize) + " " + N(grid->mMaxWidth) + " " + N(grid->mMaxHeight) + " " +
                            X(U(grid->mLoader.Get())));
                        grid.SetDirectory(kPaint, false, nullptr);
                        grid.SetLimits(world.loader.As<cIGZGimexFactory>(), 1, 2, 3);
                        Fill(world, grid->mWindow, "window");
                        uint8_t *const memory = grid.memory();
                        difftest::FreeRecorder frees;
                        gLogReleases = true;
                        const bool itself = grid.Delete(flags) == memory;
                        gLogReleases = false;
                        frees.Stop();
                        Log("itself " + N(itself) + ", freed " + N(frees.Freed(memory)));
                        if (!(flags & 1)) ::new (static_cast<void *>(memory)) Grid; // a grid again, for its end
                    });
    }
    CompareGrid(ctx, "interfaces", "0x70ecc699: 1 +0", kPlain, [&](GridWorld &, bool ours) {
        Side grid(ctx, ours);
        LogInterfaces(grid.memory(), true, {0, 8, 0xc},
                      {Grid::kIID, cITSWinProcGrid::kIID, cIGZWinProc::kIid, cIGZMessageTarget::kIid, 1u, 0x999u});
    });
}

DIFF_TEST(TSWinProcFileThumbnailGrid_Directory, 0x7c51ff) // and 0x7c4828, 0x7c52d8, 0x7c4aa1, 0x7c500a, 0x7c4b82, 0x7c4a34,
                                                          // 0x7c4b6f, 0x7c4a6f, 0x7c503d, 0x7c5104
{
    PictureStands stands;
    const Variant<GridWorld> variants[] = {
        {"as it is", kPlain},
        {"room for all", [](GridWorld &w) { w.area.width = w.container.width = w.grid.width = 900; }},
        {"cells without a mask",
         [](GridWorld &w) { w.tweakCell = [](Cell &cell) { Remove(cell.window, Thumbnail::kMask); }; }},
        {"cells without a button", [](GridWorld &w) { w.tweakCell = [](Cell &cell) { Remove(cell.window, 3); }; }},
    };
    for (const auto &variant : variants) {
        CompareGrid(ctx, std::string("directories: ") + variant.name, "items 3", variant.tweak,
                    [&](GridWorld &world, bool ours) {
                        Side grid(ctx, ours);
                        grid.Attach(world.grid);
                        grid.SetDirectory(kPaint, false, &world.readable);
                        grid.SetDirectory(kPaint, false, &world.readable); // nothing new
                        Log("select " + N(grid->SetItemSelected(2, true, false, true)));
                        grid.LogState();
                        // The selected file moves up, another one is new, and one has changed.
                        world.Delete(kBarn);
                        world.AddFile({"C:\\Paint\\fox.png", 1005, 9, 10, 10});
                        world.FileAt(kDog)->time = 2000;
                        grid.SetDirectory(kPaint, true, &world.readable); // the same one is looked through, not appended
                        world.Delete(kDog);
                        grid.SetDirectory(kPaint, false, &world.readable); // the selected file is gone
                        Log("select " + N(grid->SetItemSelected(0, true, false, true)));
                        grid.SetDirectory(kOther, true, nullptr);
                        world.AddFile({"C:\\Nowhere\\gnu.png"});
                        grid.SetDirectory("C:\\Nowhere\\", true, nullptr); // it does not exist, whatever is listed in it
                        grid.SetDirectory("C:\\Empty\\", true, nullptr);
                        grid.SetDirectory(kOther, false, &world.readable);
                        Log("select " + N(grid->SetItemSelected(0, true, false, true)));
                        grid.SetDirectory("C:\\Empty\\", false, nullptr);
                        grid.SetDirectory(kPaint, false, nullptr);
                        grid.SetDirectory("C:\\Nowhere\\", false, nullptr);
                        grid.SetDirectory(kPaint, false, nullptr);
                        grid.SetDirectory("", true, nullptr);
                        grid.SetDirectory("", false, nullptr);
                        grid.SetDirectory(kPaint, false, nullptr);
                        grid->mCurrentPage = 1;
                        grid.SetDirectory(kPaint, false, nullptr); // back to the first page
                        Log("select " + N(grid->SetItemSelected(1, true, false, true)));
                        grid.Call<void>(38, Junk(true));
                        grid.LogState();
                        WindowMessage message{};
                        Log("detached " + N(grid.Call<bool>(7, &world.grid, &message)));
                    });
    }
    CompareGrid(ctx, "from a later page, and back again", "page 1", kPlain, [&](GridWorld &world, bool ours) {
        Side grid(ctx, ours);
        world.AddFile({"C:\\Paint\\fox.png", 1005, 9, 10, 10});
        grid.Attach(world.grid);
        grid.SetDirectory(kPaint, false, nullptr);
        grid->SetFlags(Grid::kFlagAllowHorizontalResizing, false); // or it grows until there is one page
        grid.SetDirectory(kPaint, false, nullptr);
        grid->SetPage(1);
        grid.LogState();
        grid.SetDirectory(kPaint, false, nullptr);
        Log("select " + N(grid->SetItemSelected(0, true, false, false)));
        grid.SetDirectory(kOther, true, nullptr);
        grid.SetDirectory(kPaint, false, nullptr); // the same files as before, but nothing of them is kept
    });
    CompareGrid(ctx, "several selected", "selected 0x0 0x2", kPlain, [&](GridWorld &world, bool ours) {
        Side grid(ctx, ours);
        grid->SetSelectionMode(2);
        grid.SetDirectory(kPaint, false, nullptr);
        for (uint32_t id : {1u, 3u}) Log("select " + N(grid->SetItemSelected(id, true, true, false)));
        grid.LogState();
        world.Delete(kBarn);
        grid.SetDirectory(kPaint, false, nullptr);
        world.Delete(kNotes);
        world.Delete(kDog);
        grid.SetDirectory(kPaint, false, nullptr);
        grid.SetDirectory(kPaint, false, &world.readable);
    });
    CompareGrid(ctx, "nothing accepted", "items 0",
                [](GridWorld &w) {
                    for (PictureOnDisk &file : w.files) file.readable = false;
                },
                [&](GridWorld &world, bool ours) {
                    Side grid(ctx, ours);
                    grid.SetDirectory(kPaint, false, &world.readable);
                    grid.SetDirectory(kPaint, false, nullptr);
                    grid.SetDirectory(kPaint, false, &world.readable); // all of them go
                });
}

DIFF_TEST(TSWinProcFileThumbnailGrid_Limits, 0x7c4caf) // and 0x7c4b82, 0x7c4fda, 0x7c4ffd
{
    PictureStands stands;
    struct Limits {
        bool loader;
        uint32_t bytes;
        int32_t width, height;
    };
    for (const Limits &limits : {Limits{true, 0, 0, 0}, Limits{false, 1024, 0, 0}, Limits{true, 1025, 0, 0},
                                 Limits{true, 2047, 0, 0}, Limits{true, 0, 64, 0}, Limits{true, 0, 63, 0},
                                 Limits{true, 0, 0, 48}, Limits{true, 0, 0, 47}, Limits{true, 0, 100, 60},
                                 Limits{false, 0, 10, 10}, Limits{true, 0, -1, -1}, Limits{true, 4096, 640, 480},
                                 Limits{true, 0xffffffffu, 0, 0}}) {
        CompareGrid(ctx,
                    "limits " + N(limits.loader) + " " + X(limits.bytes) + " " + N(limits.width) + " " + N(limits.height),
                    "selected file 1", [](GridWorld &w) { w.area.width = w.container.width = w.grid.width = 900; },
                    [&](GridWorld &world, bool ours) {
                        Side grid(ctx, ours);
                        grid.SetLimits(limits.loader ? world.loader.As<cIGZGimexFactory>() : nullptr, limits.bytes, limits.width,
                                       limits.height);
                        grid.Attach(world.grid);
                        grid.SetDirectory(kPaint, false, nullptr);
                        for (uint32_t id = 0; id < 4; ++id) {
                            grid->SetItemSelected(id, true, false, false);
                            grid.LogSelected();
                        }
                        world.Delete(kDog); // a file that is gone has no size
                        grid.LogSelected();
                        grid->ClearSelection();
                        grid.LogSelected();
                    });
    }
}

// ---- a cell ----------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcFileThumbnail, 0x7c4dbe) // and 0x7c503d, 0x7c563f, 0x7c56d0, 0x7c4d56, 0x7c45d4, 0x7c46e1, 0x7c47e7, 0x7c4a6f
{
    PictureStands stands;
    CompareGrid(ctx, "a cell", "ApplyAlphaMask(cell1.maskImage,image0)", kPlain, [&](GridWorld &world, bool ours) {
        Side grid(ctx, ours);
        auto *const loader = world.loader.As<cIGZGimexFactory>();
        grid.SetLimits(loader, 4000, 0, 0);
        grid.SetDirectory(kPaint, false, nullptr);
        Grid::GridCell cell;
        const auto populate = [&](const char *what, uint32_t index) {
            Log(std::string(what) + " " + N(index) + ": " + N(grid.Call<bool>(27, &cell, index)));
        };
        populate("an empty cell", 0);
        Log("made " + N(grid.Call<bool>(28, &world.grid, &cell)));
        LogInterfaces(cell.mWinProc.Get(), false, {0},
                      {Thumbnail::kIID, Thumbnail::kIID + 1, cTSWinProcGridThumbnail::kIID, cIGZWinProc::kIid, 1u});
        cell.mWinProc->Release();
        auto *const thumbnail = reinterpret_cast<Thumbnail *>(cell.mWinProc.Get());
        const auto state = [&] {
            Log("item " + X(CallSlot<uint32_t>(thumbnail, 25)) + ", mask " + NameOf(U(thumbnail->mMask.Get())) + " " +
                NameOf(U(thumbnail->mMaskImage.Get())) + ", sign " + NameOf(U(thumbnail->mTooBigSign.Get())));
        };
        state();
        for (uint32_t index : {0u, 1u, 2u, 3u, 0u, 4u, 5u}) { // 1 is too big, 4 no file
            populate("file", index);
            state();
        }
        grid.SetLimits(loader, 0, 100, 0);
        for (uint32_t index : {0u, 1u}) populate("file", index); // its width is read first
        grid.SetLimits(loader, 0, 0, 80);
        for (uint32_t index : {0u, 3u}) populate("file", index);
        grid.SetLimits(nullptr, 0, 0, 0);
        world.cells_[0]->picture.window.width = 24; // drawn in its new size
        populate("file", 0);
        world.FileAt(kBarn)->time = 5000;
        populate("a changed file", 0);
        world.Delete(kBarn);
        populate("a file that is gone", 0);
        CallSlot<void>(thumbnail, 30, static_cast<void *>(nullptr), Thumbnail::kNoItem, Junk(false));
        state();
        // Another window's procedure is no thumbnail.
        Obj &other = world.Make<Obj>("other");
        cRZAutoRefCount<cIGZWinProc> kept(cell.mWinProc);
        cell.mWinProc = other.As<cIGZWinProc>();
        populate("another's cell", 3);
        cell.mWinProc = kept;
        populate("file", 3);
        WindowMessage message{};
        gLogReleases = true;
        Log("detached " + N(CallSlot<bool>(thumbnail, 7, &world.cells_[0]->window, &message)));
        gLogReleases = false;
        state();
        Log("attached to nothing " + N(CallSlot<bool>(thumbnail, 6, static_cast<void *>(nullptr), &message)));
        world.cells_[0]->window.proc = nullptr;
        cell.mWinProc = nullptr;
        kept = nullptr;
    });
    CompareGrid(ctx, "a cell without a picture", "shown: item 0x1", kPlain, [&](GridWorld &world, bool ours) {
        Side grid(ctx, ours);
        grid.SetDirectory(kPaint, false, nullptr);
        auto *const thumbnail = grid.Call<Thumbnail *>(46);
        Fill(world, thumbnail->mWindow, "window");
        CallSlot<void>(thumbnail, 30, &grid->mFiles[1], 1u, Junk(false));
        Log("shown: item " + X(CallSlot<uint32_t>(thumbnail, 25)));
        CallSlot<void *>(thumbnail, 5, 1u);
    });
    for (uint32_t flags : {0u, 1u}) {
        CompareGrid(ctx, "a cell deleted with flags " + N(flags), "maskImage released", kPlain,
                    [&](GridWorld &world, bool ours) {
                        Side grid(ctx, ours);
                        void *const thumbnail = grid.Call<void *>(46);
                        auto *const fields = static_cast<Thumbnail *>(thumbnail);
                        Log("new: item " + X(CallSlot<uint32_t>(thumbnail, 25)) + ", fields " +
                            N(fields->mWindow.Get() || fields->mPicture.Get() || fields->mButton.Get() || fields->mMask.Get() ||
                              fields->mTooBigSign.Get() || fields->mMaskImage.Get()));
                        Fill(world, fields->mWindow, "window");
                        Fill(world, fields->mPicture, "picture");
                        Fill(world, fields->mButton, "button");
                        Fill(world, fields->mMask, "mask");
                        Fill(world, fields->mTooBigSign, "sign");
                        Fill(world, fields->mMaskImage, "maskImage");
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
