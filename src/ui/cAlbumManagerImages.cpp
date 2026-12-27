#include "ui/cAlbumManagerImages.h"

#include "gz/Gimex.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cIGZCOM.h"
#include "rz/PathFileOps.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "ts/cTSFamily.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/cAlbumManager.h"
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"

#include <algorithm>
#include <cmath>

namespace nTSUI {
using namespace album;
namespace {

constexpr uint32_t kGimexFactoryClassId = 0xa2ffb5d3;
constexpr uint32_t kBitmapFormat = 5;
constexpr uint32_t kJpegFormat = 2;
constexpr uint32_t kPictureColorFormat = 8; // 32 bits a pixel, with alpha

constexpr uint32_t kThumbnailWidth = 128;
constexpr uint32_t kThumbnailHeight = 96;
constexpr uint32_t kThumbnailQuality = 90;

// Open's access and creation (cRZFile::Open).
constexpr uint32_t kRead = 1, kWrite = 2;
constexpr uint32_t kCreateAlways = 1, kOpenExisting = 2;

using ImageFactory = cRZAutoRefCount<cIGZGimexFactory>;

bool GetImageFactory(ImageFactory &factory)
{
    return static_cast<uint8_t>(
        GZCOM()->GetClassObject(kGimexFactoryClassId, cIGZGimexFactory::kIid, factory.AsPPVoid()));
}

// The file at `path`, open; null when it does not open.
cRZAutoRefCount<cRZFile> OpenFile(const char *path, uint32_t access, uint32_t creation)
{
    cRZAutoRefCount<cRZFile> file(new cRZFile);
    file->SetPath(path);
    if (!file->Open(access, creation, 1)) file = nullptr;
    return file;
}

ifaces::cIGZFile *StreamOf(const cRZAutoRefCount<cRZFile> &file) { return As<ifaces::cIGZFile>(file.Get()); }

bool WriteJpeg(cIGZGimexFactory &factory, cIGZBuffer *picture, const char *path, uint32_t quality)
{
    const cRZAutoRefCount<cRZFile> file = OpenFile(path, kWrite, kCreateAlways);
    return file && factory.WriteStream(StreamOf(file), kJpegFormat, picture, quality);
}

} // namespace

cRZString *__cdecl CurrentAlbumDirectory()
{
    auto *const albums = static_cast<cIAlbumManager *>(GetUIServiceManager()->GetService5());
    if (albums->GetCurrentAlbum() && !albums->GetCurrentAlbum()->IsDirty()) return albums->GetNeighborhoodDirectory();
    return albums->GetUserDirectory();
}

bool __cdecl FormatSnapshotPath(uint32_t id, uint32_t index, const cIGZString *prefix, cIGZString *out)
{
    out->Sprintf("%s%ssnapshot_%08lx_%08lx.jpg", CurrentAlbumDirectory()->ToChar(), prefix->ToChar(), id, index);
    return true;
}

bool __cdecl FormatThumbnailPath(uint32_t id, uint32_t index, const cIGZString *prefix, cIGZString *out)
{
    out->Sprintf("%s%sthumbnail_%08lx_%08lx.jpg", CurrentAlbumDirectory()->ToChar(), prefix->ToChar(), id, index);
    return true;
}

bool __cdecl AddAlbumPicture(const char *path, const cGZRect *bounds, uint32_t quality, bool withKind)
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    TSGlobals()->GetFamilyManager(); // fetched and not used
    cITSGameStateController *const gameState = GlobalGameState();
    auto *const albums = static_cast<cIAlbumManager *>(services->GetService5());

    uint32_t albumId = cAlbumManager::kDefaultAlbumId;
    if (auto *const family = As<cITSFamily>(gameState->GetCurrentFamily())) {
        family->GetFamilyId(); // asked for and not used
        albumId = family->GetUniqueId(1);
        albums->SelectAlbum(albumId);
    } else if (cITSNeighborhoodInfo *const neighborhood = gameState->GetNeighborhoodInfo()) {
        albumId = uint32_t(neighborhood->GetNumber());
    }

    uint32_t index;
    GZCOM()->CreateGuid(&index);
    cRZString thumbnailName;
    FormatThumbnailFilename(albumId, index, &thumbnailName, withKind);
    cRZString snapshotName;
    FormatSnapshotFilename(albumId, index, &snapshotName, withKind);

    const cRZString directory(*CurrentAlbumDirectory());
    const cRZString thumbnail = Joined(directory, thumbnailName);
    const cRZString snapshot = Joined(directory, snapshotName);
    if (WriteThumbnail(path, thumbnail.ToChar(), *bounds)) {
        if (WriteSnapshot(path, snapshot.ToChar(), *bounds, quality)) return true;
        PathDelete(&snapshot);
    }
    PathDelete(&thumbnail);
    return false;
}

bool __cdecl LoadPicture(const char *path, uint32_t format, cIGZBuffer **out)
{
    ImageFactory factory;
    if (!GetImageFactory(factory)) return false;
    const cRZAutoRefCount<cRZFile> file = OpenFile(path, kRead, kOpenExisting);
    return file && factory->NewFromStream(StreamOf(file), format, out, kPictureColorFormat);
}

bool __cdecl WriteSnapshot(const char *source, const char *target, cGZRect, uint32_t quality)
{
    ImageFactory factory;
    if (!GetImageFactory(factory)) return false;
    const cRZAutoRefCount<cRZFile> file = OpenFile(source, kRead, kOpenExisting);
    if (!file) return false;
    cRZAutoRefCount<cIGZBuffer> picture;
    if (!factory->NewFromStream(StreamOf(file), kBitmapFormat, picture.AsOut(), kPictureColorFormat)) return false;
    return WriteJpeg(*factory.Get(), picture.Get(), target, quality);
}

bool __cdecl WriteThumbnail(const char *source, const char *target, cGZRect)
{
    ImageFactory factory;
    if (!GetImageFactory(factory)) return false;
    cRZAutoRefCount<cIGZBuffer> picture;
    const cRZAutoRefCount<cRZFile> file = OpenFile(source, kRead, kOpenExisting);
    if (!file) return false;
    if (!factory->NewFromStream(StreamOf(file), kBitmapFormat, picture.AsOut(), kPictureColorFormat)) return false;

    cRZAutoRefCount<cIGZBuffer> thumbnail;
    GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, thumbnail.AsPPVoid());
    if (!thumbnail) return false;
    const cGZColorType colors = picture->GetNativeColorType();
    thumbnail->Init(kThumbnailWidth, kThumbnailHeight, colors.format, colors.bits);
    ui_image::ResampleBuffer(thumbnail.Get(), picture.Get(), 0);
    return WriteJpeg(*factory.Get(), thumbnail.Get(), target, kThumbnailQuality);
}

bool __cdecl SaveBitmap(cIGZBuffer *picture, const char *path, cGZRect bounds)
{
    const cRZString target(path);
    if (cRZFile::PathExists(target)) {
        PathSetAttributes(&target, 2, true); // writable
        PathDelete(&target);
    }
    ImageFactory factory;
    if (!GetImageFactory(factory)) return false;
    const cRZAutoRefCount<cRZFile> file = OpenFile(path, kWrite, kCreateAlways);
    // ORIGINAL-BUG (0x75fdda): a file that does not open still answers true.
    return !file || factory->WriteStreamRect(StreamOf(file), kBitmapFormat, picture, &bounds, 100);
}

// ---- the sketch effect ----

namespace {

// A Gaussian and its derivative, from their centre outwards.
constexpr int32_t kFilterSize = 7;
constexpr float kSmoothing[kFilterSize] = {0.038972624f,  0.034570705f,  0.024127936f, 0.013246346f,
                                           0.0057184366f, 0.0019402397f, 0.0005171109f};
constexpr float kDerivative[kFilterSize] = {0.0f,         -0.21439362f,  -0.29700625f, -0.24156818f,
                                            -0.13670567f, -0.056765333f, -0.017708112f};
constexpr float kEdgeThreshold = 3.5f;

// The gradient of a plane at each pixel.
struct Gradient {
    std::vector<float> x;
    std::vector<float> y;

    explicit Gradient(size_t pixels) : x(pixels), y(pixels) {}

    float StrengthAt(int32_t at) const { return std::fabs(x[at]) + std::fabs(y[at]); }

    // Whether the strength at `at` is no less than on either side of it along the gradient. The strength there is taken
    // from the two neighbours the gradient's line passes between, weighted by the gradient's two parts.
    bool PeaksAt(int32_t at, int32_t stride) const
    {
        const bool towardX = std::fabs(x[at]) >= std::fabs(y[at]);
        const float major = towardX ? x[at] : y[at];
        const float minor = towardX ? y[at] : x[at];
        const bool opposite = y[at] * x[at] <= 0.0f; // the gradient points up and right, or down and left

        const int32_t straight = towardX ? 1 : opposite ? -stride : stride;
        const int32_t diagonal = opposite ? 1 - stride : 1 + stride;
        const float limit = std::fabs(StrengthAt(at) * major);
        const auto passes = [&](int32_t side) {
            const float corner = StrengthAt(at + side * diagonal) * minor;
            const float edge = StrengthAt(at + side * straight) * (opposite ? major + minor : major - minor);
            return std::fabs(opposite ? corner - edge : edge + corner) <= limit;
        };
        return passes(1) && passes(-1);
    }
};

} // namespace

void __cdecl FindEdgeStrengths(const PixelPlane &plane, PixelPlane &strengths, int32_t width, int32_t height)
{
    const size_t pixels = size_t(width * height);
    std::vector<float> smoothedX(pixels);
    std::vector<float> smoothedY(pixels);
    Gradient gradient(pixels);

    constexpr int32_t kReach = kFilterSize - 1;
    for (int32_t x = kReach; x < width - kReach; ++x) {
        for (int32_t y = kReach; y < height - kReach; ++y) {
            const int32_t at = y * width + x;
            float alongX = float(plane[at]) * kSmoothing[0];
            float alongY = alongX;
            for (int32_t i = 1; i < kFilterSize; ++i) {
                alongY += float(plane[at + i * width] + plane[at - i * width]) * kSmoothing[i];
                alongX += float(plane[at + i] + plane[at - i]) * kSmoothing[i];
            }
            smoothedX[at] = alongX;
            smoothedY[at] = alongY;
        }
    }

    // The derivative along each axis of the plane smoothed along the other.
    for (int32_t x = kReach; x < width - kReach; ++x) {
        for (int32_t y = kReach; y < height - kReach; ++y) {
            const int32_t at = y * width + x;
            for (int32_t i = 1; i < kFilterSize; ++i) {
                gradient.x[at] += (smoothedY[at - i] - smoothedY[at + i]) * kDerivative[i];
                gradient.y[at] += (smoothedX[at - i * width] - smoothedX[at + i * width]) * kDerivative[i];
            }
        }
    }

    for (int32_t x = kFilterSize; x < width - kFilterSize; ++x) {
        for (int32_t y = kFilterSize; y < height - kFilterSize; ++y) {
            const int32_t at = y * width + x;
            strengths[at] = gradient.PeaksAt(at, width) ? uint8_t(int32_t(gradient.StrengthAt(at))) : 0;
        }
    }
}

void __cdecl FollowEdge(PixelPlane &edges, const PixelPlane &strengths, uint32_t row, uint32_t column, uint32_t,
                        uint32_t height)
{
    // ORIGINAL-BUG (0x760eae): meant to go on to the neighbours above a lower threshold (6.0, which is not lower than
    // TraceEdges' 3.5 either), but the test for a neighbour outside the picture is inverted: only such ones are looked at,
    // and the walk around a pixel of the picture reaches none.
    edges[row * height + column] = strengths[row * height + column];
}

void __cdecl TraceEdges(PixelPlane &edges, const PixelPlane &strengths, uint32_t width, uint32_t height)
{
    // ORIGINAL-BUG (0x7617d5): columns and rows are mixed up: the planes' rows are `width` long. Every pixel is visited
    // once all the same.
    for (uint32_t row = 0; row < width; ++row) {
        for (uint32_t column = 0; column < height; ++column) {
            const uint32_t at = row * height + column;
            if (!edges[at] && float(strengths[at]) >= kEdgeThreshold) {
                FollowEdge(edges, strengths, row, column, width, height);
            }
        }
    }
}

void __cdecl DrawSketch(cIGZBuffer *picture, const PixelPlane &red, const PixelPlane &green, const PixelPlane &blue,
                        const PixelPlane &edges, uint32_t width, uint32_t height)
{
    for (uint32_t x = 0; x < width; ++x) {
        for (uint32_t y = 0; y < height; ++y) {
            const uint32_t at = y * width + x;
            const uint32_t average = (uint32_t(red[at]) + green[at] + blue[at]) / 3;
            const uint32_t light = uint32_t(float(average) * 0.6f + 102.4);
            const auto level = uint8_t(std::min(light, edges[at] ? 70u : 255u));
            picture->SetPixel(x, y, picture->ConvertRGBValueToNative(level, level, level));
        }
    }
}

void __cdecl ApplySketchEffect(cIGZBuffer *picture)
{
    const uint32_t width = picture->GetWidth();
    const uint32_t height = picture->GetHeight();
    const size_t pixels = width * height;
    PixelPlane red(pixels), green(pixels), blue(pixels);
    PixelPlane edges(pixels);
    PixelPlane strengths(pixels);
    for (uint32_t x = 0; x < width; ++x) {
        for (uint32_t y = 0; y < height; ++y) {
            const uint32_t at = y * width + x;
            picture->ConvertNativeValueToRGB(picture->GetPixel(x, y), &red[at], &green[at], &blue[at]);
        }
    }
    for (const PixelPlane *const plane : {&red, &green, &blue}) {
        FindEdgeStrengths(*plane, strengths, int32_t(width), int32_t(height));
        TraceEdges(edges, strengths, width, height);
    }
    DrawSketch(picture, red, green, blue, edges, width, height);
}

} // namespace nTSUI
