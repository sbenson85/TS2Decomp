// The storytelling album's picture files (src/ui/cAlbumManagerImages.cpp): 0x75f5b3 AddAlbumPicture with 0x75f362
// WriteSnapshot and 0x75f904 WriteThumbnail, 0x75f4d6 LoadPicture, 0x75fdda SaveBitmap, 0x75fd9c CurrentAlbumDirectory, and the
// sketch effect: 0x76160b ApplySketchEffect, 0x760f5d FindEdgeStrengths, 0x7617d5 TraceEdges, 0x760eae FollowEdge, 0x760dc4
// DrawSketch. The files, the image factory and the buffers are recording fakes and stand-ins; the sketch runs on real pixels.
//
// Narrowed:
// - 0x760eae (FollowEdge): the pixel is one of the picture's; for one outside the original's walk (0x760edb) would read
//   outside the planes. TraceEdges passes no other.
// - 0x75f904 (WriteThumbnail), 0x75f362, 0x75f4d6, 0x75fdda: a new cRZFile is always allocated; the original tests for null
//   at 0x75f3c0/0x75f42f (WriteSnapshot), 0x75f52d (LoadPicture), 0x75f968/0x75fa5a (WriteThumbnail), and 0x75fe78 (SaveBitmap).
#include "ui_album_manager_fixture.h"

#include "gz/cIGZBuffer.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cTSUIPaintingService.h"

#include <algorithm>
#include <iterator>
#include <random>
#include <vector>

namespace album_images_test {

using namespace album_fixture;
using nTSUI::PixelPlane;

enum : unsigned {
    kFramework,
    kGlobals,
    kGameState,
    kHoodInfo,
    kSeason,
    kFamily,
    kFamilies,
    kServices,
    kAlbums,
    kAlbum,
    kFactory,
    kPicture,
    kThumbnail,
    kCanvas,
    kCount,
};
static_assert(kCount <= svcfx::kFakes);

struct Draw : Files {
    bool hasFactory = true;
    bool readsPicture = true;
    bool makesThumbnail = true;
    uint32_t writes = 0; // bit i: the i-th picture is written
    bool hasFamily = true;
    bool hasHoodInfo = true;
    bool hasAlbum = true;
    bool dirty = false;
    uint32_t kind = 4;
} gDraw;

unsigned gWrites;
uint32_t gWidth, gHeight;
std::vector<uint32_t> gPixels;
cRZString gUserDirectory("C:/Users/a player/Documents/Storytelling/"), gHoodDirectory("C:/hood/N001/Storytelling/");

uint32_t ClassObject(Obj *, uint32_t *a)
{
    unsigned fake = kCount;
    if (a[0] == 0xa2ffb5d3 && gDraw.hasFactory) fake = kFactory;
    if (a[0] == 0xc470d325 && gDraw.makesThumbnail) fake = kThumbnail;
    if (fake == kCount) return 0xabcd00;
    WriteOut(a[2], fake);
    return 0xabcd01;
}
uint32_t NewGuid(Obj *, uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = 0xfedc0123;
    return 1;
}
uint32_t ReadPicture(Obj *, uint32_t *a)
{
    Ev(a[0] == P(gOpenFile));
    Ev(Tag(vtpair::WordAt(reinterpret_cast<const void *>(uintptr_t(a[2])), 0)));
    if (!gDraw.readsPicture) return 0xabcd00;
    WriteOut(a[2], kPicture);
    return 0xabcd01;
}
uint32_t WritePicture(Obj *, uint32_t *a)
{
    Ev(a[0] == P(gOpenFile));
    return 0xabcd00u | (gDraw.writes >> gWrites++ & 1);
}
uint32_t WritePictureRect(Obj *, uint32_t *a)
{
    Ev(a[0] == P(gOpenFile));
    const auto *const rect = reinterpret_cast<const cGZRect *>(uintptr_t(a[3]));
    for (int32_t side : {rect->left, rect->top, rect->right, rect->bottom}) Ev(uint32_t(side));
    return 0xabcd00u | (gDraw.writes >> gWrites++ & 1);
}
uint32_t ColorType(Obj *, uint32_t *a)
{
    const uint32_t type[] = {8, 32};
    static_assert(sizeof(cGZColorType) == sizeof(type));
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), type, sizeof(type));
    return a[0];
}

// The canvas: gWidth by gHeight pixels, 0xRRGGBB.
uint32_t GetPixel(Obj *, uint32_t *a) { return gPixels.at(a[1] * gWidth + a[0]); }
uint32_t SetPixel(Obj *, uint32_t *a)
{
    gPixels.at(a[1] * gWidth + a[0]) = a[2];
    return 0;
}
uint32_t FromRgb(Obj *, uint32_t *a) { return (a[0] & 0xff) << 16 | (a[1] & 0xff) << 8 | (a[2] & 0xff) | 0x5a000000; }
uint32_t ToRgb(Obj *, uint32_t *a)
{
    for (int i = 0; i < 3; ++i) *reinterpret_cast<uint8_t *>(uintptr_t(a[1 + i])) = uint8_t(a[0] >> (16 - 8 * i));
    return 1;
}

void Configure()
{
    gWrites = 0;
    F(kFramework).Set(3, "ddx", 0, &ClassObject);
    F(kFramework).Set(7, "x", 0, &NewGuid);
    F(kGlobals).Set(9, "", &F(kFamilies));
    F(kGlobals).Set(23, "", &F(kGameState));
    F(kGameState).Set(6, "", If(gDraw.hasHoodInfo, kHoodInfo));
    F(kGameState).Set(7, "", &F(kSeason));
    F(kGameState).Set(16, "", If(gDraw.hasFamily, kFamily));
    F(kHoodInfo).Set(12, "", 0x4321u);
    F(kSeason).Set(18, "", gDraw.kind);
    F(kFamily).Set(41, "", 0x1357u);
    F(kFamily).Set(49, "d", 0x77001122u);
    F(kServices).Set(7, "", &F(kAlbums));
    F(kAlbums).Set(3, "", &gUserDirectory);
    F(kAlbums).Set(4, "", &gHoodDirectory);
    F(kAlbums).Set(5, "d", 1u);
    F(kAlbums).Set(6, "", If(gDraw.hasAlbum, kAlbum));
    F(kAlbum).Set(35, "", 0xabcd00u | uint32_t(gDraw.dirty));
    F(kFactory).Set(6, "xdpd", 0, &WritePicture);
    F(kFactory).Set(7, "xdpxd", 0, &WritePictureRect);
    F(kFactory).Set(12, "xdxd", 0, &ReadPicture);
    F(kPicture).Set(15, "x", 0, &ColorType);
    F(kThumbnail).Set(3, "dddd", 1u);
    F(kCanvas).Set(9, "", gWidth);
    F(kCanvas).Set(10, "", gHeight);
    F(kCanvas).Set(21, "dd", 0, &GetPixel);
    F(kCanvas).Set(22, "ddd", 0, &SetPixel);
    F(kCanvas).Set(30, "xxx", 0, &FromRgb);
    F(kCanvas).Set(31, "dxxx", 0, &ToRgb);
}

void DrawFiles(std::mt19937 &rng)
{
    gDraw = Draw{};
    gDraw.hasFactory = rng() % 8 != 0;
    gDraw.readsPicture = rng() % 6 != 0;
    gDraw.makesThumbnail = rng() % 8 != 0;
    gDraw.writes = rng() % 3 ? 0xffffffffu : uint32_t(rng());
    gDraw.openFails = rng() % 3 ? 0 : uint32_t(rng());
    gDraw.exists = uint32_t(rng());
    gDraw.hasFamily = rng() % 3 != 0;
    gDraw.hasHoodInfo = rng() % 4 != 0;
    gDraw.hasAlbum = rng() % 4 != 0;
    gDraw.dirty = rng() % 2 != 0;
    gDraw.kind = 4 + rng() % 5;
    Configure();
}

bool __cdecl StandResample(cIGZBuffer *target, cIGZBuffer *source, uint8_t mode)
{
    Ev(kMark | 0x60);
    Ev(TagOf(target));
    Ev(TagOf(source));
    Ev(mode);
    return true;
}

struct Image : World {
    shape::StandIn resample{0x74437e, &ui_image::ResampleBuffer, &StandResample};

    Image()
    {
        gFiles = &gDraw;
        svcfx::gFrameworkIndex = kFramework;
        globals.Set(0x10c9378, &F(kFramework));
        globals.Set(svcfx::kAppCell, &F(kGlobals));
        globals.Set(svcfx::kSlot23Cache, &F(kGameState));
        globals.Set(0x10cc2a0, &F(kServices));
    }
};

// A plane with edges: a noisy slope with a bright shape on it, or noise.
PixelPlane DrawPlane(std::mt19937 &rng, uint32_t width, uint32_t height)
{
    PixelPlane plane(width * height);
    const uint32_t noise = 1u << rng() % 9;
    const int32_t slopeX = int32_t(rng() % 13) - 6;
    const int32_t slopeY = int32_t(rng() % 13) - 6;
    const uint32_t edgeX = rng() % (width + 1);
    const uint32_t edgeY = rng() % (height + 1);
    const uint32_t step = rng() % 200;
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            uint32_t value = uint32_t(slopeX * int32_t(x) + slopeY * int32_t(y)) + rng() % noise;
            if (x >= edgeX && y >= edgeY) value += step;
            if ((x + y) % 17 == 0 && step > 150) value += 60;
            plane[y * width + x] = uint8_t(value);
        }
    }
    return plane;
}

void DrawSize(std::mt19937 &rng)
{
    gWidth = rng() % 6 ? 15 + rng() % 24 : 1 + rng() % 15;
    gHeight = rng() % 6 ? 15 + rng() % 24 : 1 + rng() % 15;
}

void CapturePlane(Blob &b, const PixelPlane &plane)
{
    b.push_back(uint32_t(plane.size()));
    b.insert(b.end(), plane.begin(), plane.end());
}

} // namespace album_images_test

DIFF_TEST(AlbumManager_AddAlbumPicture, 0x75f5b3)
{
    using namespace album_images_test;
    Image image;
    RunBoth(ctx, "AlbumManager_AddAlbumPicture", 600, &DrawFiles, [&](bool ours, std::mt19937 &rng, Blob &b) {
        const cGZRect bounds = {0, 0, 600, 450};
        const uint32_t quality = rng() % 101;
        const uint32_t withKind = PushedFlag(rng, rng() % 2 != 0);
        using Fn = bool(__cdecl *)(const char *, const cGZRect *, uint32_t, uint32_t);
        const Fn add = ours ? reinterpret_cast<Fn>(&nTSUI::AddAlbumPicture) : ctx.Original<Fn>(0x75f5b3);
        b.push_back(add("C:/Users/a player/Snapshot.bmp", &bounds, quality, withKind));
    });
}

DIFF_TEST(AlbumManager_PictureFiles, 0x75f362, 0x75f904, 0x75f4d6, 0x75fdda, 0x75fd9c)
{
    using namespace album_images_test;
    Image image;
    RunBoth(ctx, "AlbumManager_PictureFiles", 800, &DrawFiles, [&](bool ours, std::mt19937 &rng, Blob &b) {
        const cGZRect bounds = {1, 2, 300, 200};
        auto *const picture = reinterpret_cast<cIGZBuffer *>(&F(kPicture));
        switch (rng() % 5) {
        case 0: {
            using Fn = bool(__cdecl *)(const char *, const char *, cGZRect, uint32_t);
            const uint32_t quality = rng() % 101;
            b.push_back((ours ? &nTSUI::WriteSnapshot : ctx.Original<Fn>(0x75f362))("from.bmp", "to.jpg", bounds, quality));
            break;
        }
        case 1: {
            using Fn = bool(__cdecl *)(const char *, const char *, cGZRect);
            b.push_back((ours ? &nTSUI::WriteThumbnail : ctx.Original<Fn>(0x75f904))("from.bmp", "to.jpg", bounds));
            break;
        }
        case 2: {
            using Fn = bool(__cdecl *)(const char *, uint32_t, cIGZBuffer **);
            const uint32_t format = rng() % 8;
            cIGZBuffer *out = nullptr;
            b.push_back((ours ? &nTSUI::LoadPicture : ctx.Original<Fn>(0x75f4d6))("from.bmp", format, &out));
            b.push_back(TagOf(out));
            break;
        }
        case 3: {
            using Fn = bool(__cdecl *)(cIGZBuffer *, const char *, cGZRect);
            b.push_back((ours ? &nTSUI::SaveBitmap : ctx.Original<Fn>(0x75fdda))(picture, "to.bmp", bounds));
            break;
        }
        default: {
            using Fn = cRZString *(__cdecl *)();
            const cRZString *const directory = (ours ? &nTSUI::CurrentAlbumDirectory : ctx.Original<Fn>(0x75fd9c))();
            b.push_back(directory == &gUserDirectory ? 1 : directory == &gHoodDirectory ? 2 : 3);
        }
        }
    });
}

DIFF_TEST(AlbumManager_EdgeStrengths, 0x760f5d)
{
    using namespace album_images_test;
    Image image;
    uint32_t found = 0;
    RunBoth(
        ctx, "AlbumManager_EdgeStrengths", 400, [](std::mt19937 &rng) { DrawSize(rng); },
        [&](bool ours, std::mt19937 &rng, Blob &b) {
            const PixelPlane plane = DrawPlane(rng, gWidth, gHeight);
            PixelPlane strengths(plane.size(), 0xee); // the border keeps what was there
            using Fn = void(__cdecl *)(const PixelPlane &, PixelPlane &, int32_t, int32_t);
            (ours ? &nTSUI::FindEdgeStrengths : ctx.Original<Fn>(0x760f5d))(plane, strengths, int32_t(gWidth), int32_t(gHeight));
            for (uint8_t strength : strengths) found += strength != 0 && strength != 0xee;
            CapturePlane(b, strengths);
        });
    if (!found) ctx.Fail("no edge was found");
}

DIFF_TEST(AlbumManager_TraceEdges, 0x7617d5, 0x760eae)
{
    using namespace album_images_test;
    Image image;
    RunBoth(
        ctx, "AlbumManager_TraceEdges", 300, [](std::mt19937 &rng) { DrawSize(rng); },
        [&](bool ours, std::mt19937 &rng, Blob &b) {
            // Behind each plane's end are bytes that a walk one pixel too long would take for a new edge.
            const size_t pixels = gWidth * gHeight;
            PixelPlane strengths(pixels + gHeight, 200), edges(pixels + gHeight);
            strengths.resize(pixels);
            edges.resize(pixels);
            for (uint8_t &strength : strengths) strength = uint8_t(rng() % 2 ? rng() % 9 : rng());
            for (uint8_t &edge : edges) edge = uint8_t(rng() % 4 ? 0 : rng());
            if (rng() % 3) {
                using Fn = void(__cdecl *)(PixelPlane &, const PixelPlane &, uint32_t, uint32_t);
                (ours ? &nTSUI::TraceEdges : ctx.Original<Fn>(0x7617d5))(edges, strengths, gWidth, gHeight);
            } else {
                using Fn = void(__cdecl *)(PixelPlane &, const PixelPlane &, uint32_t, uint32_t, uint32_t, uint32_t);
                const uint32_t row = rng() % gWidth;
                const uint32_t column = rng() % gHeight;
                (ours ? &nTSUI::FollowEdge : ctx.Original<Fn>(0x760eae))(edges, strengths, row, column, gWidth, gHeight);
            }
            CapturePlane(b, edges);
            b.push_back(uint32_t(std::count(edges.data() + pixels, edges.data() + pixels + gHeight, uint8_t(0))));
        });
}

DIFF_TEST(AlbumManager_DrawSketch, 0x760dc4)
{
    using namespace album_images_test;
    Image image;
    RunBoth(
        ctx, "AlbumManager_DrawSketch", 60,
        [](std::mt19937 &rng) {
            DrawSize(rng);
            gPixels.assign(gWidth * gHeight, 0);
            Configure();
        },
        [&](bool ours, std::mt19937 &rng, Blob &b) {
            PixelPlane planes[4];
            for (PixelPlane &plane : planes) {
                plane.resize(gWidth * gHeight);
                for (uint8_t &value : plane) value = uint8_t(rng());
            }
            for (uint8_t &edge : planes[3]) edge = edge % 3 ? 0 : uint8_t(edge / 3); // 0 to 85
            using Fn = void(__cdecl *)(cIGZBuffer *, const PixelPlane &, const PixelPlane &, const PixelPlane &,
                                       const PixelPlane &, uint32_t, uint32_t);
            (ours ? &nTSUI::DrawSketch : ctx.Original<Fn>(0x760dc4))(reinterpret_cast<cIGZBuffer *>(&F(kCanvas)), planes[0],
                                                                    planes[1], planes[2], planes[3], gWidth, gHeight);
            b.insert(b.end(), gPixels.begin(), gPixels.end());
        });
}

DIFF_TEST(AlbumManager_SketchEffect, 0x76160b)
{
    using namespace album_images_test;
    Image image;
    RunBoth(
        ctx, "AlbumManager_SketchEffect", 60,
        [](std::mt19937 &rng) {
            DrawSize(rng);
            const PixelPlane red = DrawPlane(rng, gWidth, gHeight);
            const PixelPlane green = DrawPlane(rng, gWidth, gHeight);
            const PixelPlane blue = DrawPlane(rng, gWidth, gHeight);
            gPixels.resize(red.size());
            for (size_t i = 0; i < red.size(); ++i) gPixels[i] = red[i] << 16 | green[i] << 8 | blue[i];
            Configure();
        },
        [&](bool ours, std::mt19937 &, Blob &b) {
            using Fn = void(__cdecl *)(cIGZBuffer *);
            (ours ? &nTSUI::ApplySketchEffect : ctx.Original<Fn>(0x76160b))(reinterpret_cast<cIGZBuffer *>(&F(kCanvas)));
            b.insert(b.end(), gPixels.begin(), gPixels.end());
        });
}
