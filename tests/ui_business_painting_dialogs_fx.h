#pragma once
// The world of the dialogs for a picture of the player's own (tests/ui_winproc_custom_painting_dialogs.cpp) and of their
// grid of picture files (tests/ui_winproc_file_thumbnail_grid.cpp): on top of the grids' world
// (tests/ui_winproc_business_rewards_fx.h) a file system in memory, the image loader and images that say what is done to
// them.
#include "ui_winproc_business_rewards_fx.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/IniFile.h"
#include "gz/StretchBlit.h"
#include "gz/cGZBuffer.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "ui/cTSWinProcFileThumbnailGrid.h"

#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace paintfx {

using namespace rewfx;

constexpr uint32_t kGimexFactoryClass = 0xa2ffb5d3;

inline std::string RectText(const cGZRect *rect)
{
    return "[" + N(rect->left) + "," + N(rect->top) + "," + N(rect->right) + "," + N(rect->bottom) + "]";
}

// An image.
struct Picture : Buffer {
    cGZRect bounds;
    bool fills = true;
    Picture(const std::string &label, uint32_t w, uint32_t h) : Buffer(label, w, h), bounds{0, 0, int32_t(w), int32_t(h)}
    {
        On<3, 4>([this](const uint32_t *a) {
            width = a[0], height = a[1];
            bounds = {0, 0, int32_t(width), int32_t(height)};
            Log(name + ".Init(" + N(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[3]) + ")");
            return true;
        });
        On<12, 0>([this](const uint32_t *) { return U(&bounds); });
        On<18, 2>([this](const uint32_t *a) {
            Log(name + ".Fill(" + X(a[0]) + "," + (a[1] ? RectText(reinterpret_cast<const cGZRect *>(a[1])) : "all") + ")");
            return bool(fills);
        });
    }
};

struct PictureOnDisk {
    std::string path;
    uint32_t time = 1000, bytes = 2048, width = 64, height = 48;
    bool readable = true;
};

struct PictureWorld;
inline PictureWorld *gPictures = nullptr;

struct PictureWorld : FxWorld {
    std::vector<PictureOnDisk> files;
    std::vector<std::string> directories;
    Obj loader{"loader"};
    int images = 0;
    std::map<uint32_t, std::map<std::string, std::string>> propertiesById;

    explicit PictureWorld(difftest::Context &ctx) : FxWorld(ctx)
    {
        gPictures = this;
        directories = {"C:\\Paint\\", "C:\\Other\\", "C:\\Empty\\"};
        files = {{"C:\\Paint\\barn.png"},
                 {"C:\\Paint\\a cow with a very long name of its own.jpg", 1001, 4096, 640, 480},
                 {"C:\\Paint\\notes.txt", 1002, 10, 0, 0, false},
                 {"C:\\Paint\\dog.bmp", 1003, 1025, 30, 90},
                 {"C:\\Other\\elk.png", 1004, 1024, 200, 100}};
        watched.push_back(&loader);
        loader.faces[cIGZGimexFactory::kIid] = &loader;
        loader.On<4, 3>([this](const uint32_t *a) {
            const PictureOnDisk *const file = FileAt(Text(a[0]));
            Log("loader.NewFromFile(" + std::string(Text(a[0])) + "," + N(a[2]) + ")");
            if (!file || !file->readable) return Put(a[1], nullptr), false;
            return Make<Picture>("contents", file->width, file->height).Query(kIidBuffer, a[1]);
        });
        loader.On<10, 1>([this](const uint32_t *a) {
            const PictureOnDisk *const file = FileAt(Text(a[0]));
            return file && file->readable;
        });
        loader.On<11, 2>([this](const uint32_t *a) {
            Log("loader.GetImageSize(" + std::string(Text(a[0])) + ")");
            const PictureOnDisk *const file = FileAt(Text(a[0]));
            if (!file || !file->readable) return false;
            const uint32_t size[] = {file->width, file->height};
            std::memcpy(reinterpret_cast<void *>(a[1]), size, sizeof size);
            return true;
        });
    }
    ~PictureWorld() { gPictures = nullptr; }

    PictureOnDisk *FileAt(const char *path)
    {
        for (PictureOnDisk &file : files)
            if (file.path == path) return &file;
        return nullptr;
    }
    void Delete(const char *path)
    {
        difftest::NotCounted quiet;
        std::erase_if(files, [&](const PictureOnDisk &file) { return file.path == path; });
    }
    void AddFile(const PictureOnDisk &file)
    {
        difftest::NotCounted quiet;
        files.push_back(file);
    }
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline bool __cdecl StandPathExists(const cIGZString &path) { return gPictures->FileAt(path.ToChar()) != nullptr; }
inline uint32_t __cdecl StandPathFileTime(const cIGZString *path, int32_t which)
{
    if (which != 2) Log("asks for time " + N(which));
    const PictureOnDisk *const file = gPictures->FileAt(path->ToChar());
    return file ? file->time : 0;
}
inline uint32_t __cdecl StandLengthOfPath(const cIGZString &path)
{
    const PictureOnDisk *const file = gPictures->FileAt(path.ToChar());
    return file ? file->bytes : 0xffffffffu;
}
inline bool __cdecl StandDirectoryExists(cRZString *path)
{
    for (const std::string &directory : gPictures->directories)
        if (directory == path->ToChar()) return true;
    return false;
}
// Every path here is a whole one already, but for the empty text.
inline bool __cdecl StandResolvePath(cRZString *out, const cRZString *in, const cRZString *base)
{
    if (base) Log("resolves with a base");
    *out = static_cast<const cIGZString &>(*in);
    if (out->mString.empty()) out->mString = "C:\\Current\\";
    return true;
}
inline bool __fastcall StandListFiles(DirectoryScan *scan, void *, dscan::PathList *out)
{
    const std::string &directory = scan->mDirectory.mString;
    for (const PictureOnDisk &file : gPictures->files) {
        if (file.path.compare(0, directory.size(), directory) != 0) continue;
        out->emplace_back(cRZString(file.path.substr(directory.size())));
    }
    return !out->empty();
}
inline bool __cdecl StandStretchBlit(cIGZBuffer *destination, cIGZBuffer *source, const cGZRect *sourceRect,
                                     const cGZRect *destinationRect, const cGZRect *clip)
{
    Log("StretchBlit(" + NameOf(U(destination)) + "," + NameOf(U(source)) + "," + RectText(sourceRect) + "," +
        RectText(destinationRect) + "," + (clip ? "clip" : "null") + ")");
    return true;
}
inline cIGZCOM *__cdecl StandPictureCOM()
{
    difftest::NotCounted quiet;
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        if (a[0] == cGZBuffer::kClassId)
            return gPictures->Make<Picture>("image" + N(gPictures->images++), 0u, 0u).Query(a[1], a[2]);
        if (a[0] == kGimexFactoryClass) return gPictures->loader.Query(a[1], a[2]);
        Log("no class " + X(a[0]));
        return Put(a[2], nullptr), false;
    });
    com.On<7, 1>([](const uint32_t *a) {
        const uint32_t guid = 0x00abcdefu;
        std::memcpy(reinterpret_cast<void *>(a[0]), &guid, sizeof guid);
        return Log("com.CreateGuid"), true;
    });
    return com.As<cIGZCOM>();
}
// A window's property child, by the id its class asks for.
inline bool __fastcall StandReadProperties(cTSUIPropertyTable *table, void *, cIGZWin *window, uint32_t id)
{
    if (!window) return false;
    const auto found = gPictures->propertiesById.find(id);
    if (found == gPictures->propertiesById.end()) return false;
    for (const auto &property : found->second) CallSlot<void>(table, 1, property.first.c_str(), property.second.c_str());
    return true;
}

struct PictureStands : Stands {
    shape::StandIn pathExists{0x1c1242, &cRZFile::PathExists, &StandPathExists};
    shape::StandIn fileTime{0x1c2068, &PathFileTime, &StandPathFileTime};
    shape::StandIn length{0x1c1b8b, &cRZFile::LengthOfPath, &StandLengthOfPath};
    shape::StandIn directoryExists{0x1c4f94, &as2::DirectoryExists, &StandDirectoryExists};
    shape::StandIn resolvePath{0x1c33df, &inifile::ResolvePathString, &StandResolvePath};
    shape::StandIn listFiles{0x1c5bbd, &DirectoryScan::ListFiles, &StandListFiles};
    shape::StandIn stretch{0x92c6b0, &StretchBlit, &StandStretchBlit};
    shape::StandIn pictureCom{0x1ae18d, &GZCOM, &StandPictureCOM};
    shape::StandIn readProperties{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandReadProperties};
};

// ---- the grid's windows ---------------------------------------------------------------------------------------------

// What the script of a grid's cell makes.
struct Cell {
    Win window;
    Bitmap mask, picture, sign;
    Button button;
    Picture maskImage;
    explicit Cell(const std::string &name)
        : window(name, 0x99), mask(name + ".mask", cTSWinProcFileThumbnail::kMask), picture(name + ".picture", 2),
          sign(name + ".sign", cTSWinProcFileThumbnail::kTooBigSign), button(name + ".button", 3), maskImage(name + ".maskImage", 40, 30)
    {
        window.width = 60, window.height = 50;
        window.children = {&mask, &picture, &button, &sign};
        button.window.parent = &window;
        picture.window.width = 40, picture.window.height = 30;
        mask.image = &maskImage;
    }
};

// With a window for a grid that has room for two cells.
struct GridWorld : PictureWorld {
    Win grid{"grid", 1}, container{"container", 0x1000}, header{"header", 0x1007}, area{"area", 0x1006}, prev{"prev", 0x1004},
        next{"next", 0x1005};
    std::vector<std::unique_ptr<Cell>> cells_;
    std::function<void(Cell &)> tweakCell = [](Cell &) {};
    cTSImgFileFilter readable{};

    explicit GridWorld(difftest::Context &ctx) : PictureWorld(ctx)
    {
        makePanel = [this] { return MakeCell(); };
        for (Win *window : {&grid, &container, &header, &area, &prev, &next}) Watch(*window);
        grid.children = {&container};
        container.children = {&header, &area, &prev, &next};
        header.parent = &container;
        container.width = grid.width = 200;
        container.height = grid.height = 80;
        area.left = 5, area.top = 6, area.width = 140, area.height = 60; // room for two cells
        readable.mInner = loader.As<ifaces::cTSImgFileFilterInner>();
    }
    Win *MakeCell()
    {
        difftest::NotCounted quiet;
        cells_.push_back(std::make_unique<Cell>("cell" + N(static_cast<int32_t>(cells_.size() + 1))));
        Cell &cell = *cells_.back();
        Watch(cell.window);
        for (Control *control : std::initializer_list<Control *>{&cell.mask, &cell.picture, &cell.sign, &cell.button})
            Watch(*control);
        watched.push_back(&cell.maskImage);
        cell.window.parent = &grid;
        tweakCell(cell);
        return &cell.window;
    }
};

// ---- running ---------------------------------------------------------------------------------------------------------

// Runs `scenario(world, ours)` for each side and compares the logs; the original's must hold `expected`.
template <class Place, class Tweak, class Scenario>
void Both(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak, Scenario scenario)
{
    std::vector<std::string> original;
    for (const bool ours : {false, true}) {
        Place world(ctx);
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

template <class R, class... A> R CallOriginal(difftest::Context &ctx, uint32_t rva, void *self, A... a)
{
    return ctx.Original<R(__thiscall *)(void *, A...)>(rva)(self, a...);
}

} // namespace paintfx
